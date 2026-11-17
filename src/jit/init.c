
#include "cc.h"

mx_jit_bit_t mx_jit_probe(const void *zeroed, size_t size) {
    const uint8_t *bytes = zeroed;
    mx_jit_bit_t bit = {};
    for (size_t i = 0; i < size; i++) {
        if (bytes[i] != 0) {
            bit = (mx_jit_bit_t) { .off = (uint32_t)i, .mask = bytes[i] };
        }
    }
    return bit;
}

mx_jit_bit_t mx_jit_probe_hooked(mx_t *vm) {
    const uint8_t *bytes = (const uint8_t *)vm;
    bool was = vm->is_hooked;
    mx_jit_bit_t bit = {};
    for (size_t i = 0; i < sizeof(mx_t); i++) {
        vm->is_hooked = false;
        uint8_t off = bytes[i];
        vm->is_hooked = true;
        uint8_t on = bytes[i];
        if (off != on) {
            bit = (mx_jit_bit_t) { .off = (uint32_t)i, .mask = (uint8_t)(off ^ on) };
        }
    }
    vm->is_hooked = was;
    return bit;
}

mx_jit_layout_t mx_jit_layout(mx_t *vm) {
    mx_jit_bit_t vm_hooked = mx_jit_probe_hooked(vm);
    return (mx_jit_layout_t) {
        .table_plain = mx_jit_probe(&(mx_obj_table_t) { .is_plain = true }, sizeof(mx_obj_table_t)),
        .table_size = mx_jit_probe(&(mx_obj_table_t) { .size = 0x3f }, sizeof(mx_obj_table_t)),
        .table_int_hash = mx_jit_probe(&(mx_obj_table_t) { .has_int_hash = true }, sizeof(mx_obj_table_t)),
        .head_barrier = mx_jit_probe(&(mx_obj_head_t) { .is_old = true, .is_black = true }, sizeof(mx_obj_head_t)),
        .head_black = mx_jit_probe(&(mx_obj_head_t) { .is_black = true }, sizeof(mx_obj_head_t)),
        .rec_cell_out = mx_jit_probe(&(mx_resume_t) { .has_cell_out = true }, sizeof(mx_resume_t)),
        .str_rope = mx_jit_probe(&(mx_str_t) { .is_rope = true }, sizeof(mx_str_t)),
        .str_interned = mx_jit_probe(&(mx_str_t) { .is_interned = true }, sizeof(mx_str_t)),
        .pending_ok = mx_jit_probe(&(mx_pending_t) { .is_ok = true }, sizeof(mx_pending_t)),
        .pending_set = mx_jit_probe(&(mx_pending_t) { .is_set = true }, sizeof(mx_pending_t)),
        .vm_hooked = vm_hooked,
    };
}

mx_jit_isa_t mx_jit_isa(void) {
    if (__builtin_cpu_supports("avx")) {
        return MX_JIT_ISA_AVX;
    } else {
        return MX_JIT_ISA_SSE2;
    }
}

static uint32_t mx_jit_hop_home(uintptr_t word) {
    return (uint32_t)((word >> 4) * MX_VM_HASH_MULT >> 40) & 511;
}

void mx_jit_hop_map(mx_t *vm) {
    mx_jit_t *jit = &vm->jit;
    for (mx_hop_t hop = 0; hop < MX_HOP_COUNT; hop++) {
        uintptr_t word = (uintptr_t)vm->hops[hop];
        uint32_t at = mx_jit_hop_home(word);
        while (jit->hop_keys[at] != 0) {
            at = (at + 1) & 511;
        }
        jit->hop_keys[at] = word;
        jit->hop_vals[at] = (uint8_t)hop;
    }
}

mx_hop_t mx_jit_hop_of(const mx_t *vm, uintptr_t word) {
    const mx_jit_t *jit = &vm->jit;
    uint32_t at = mx_jit_hop_home(word);
    while (jit->hop_keys[at] != word) {
        at = (at + 1) & 511;
    }
    return jit->hop_vals[at];
}

void mx_jit_init(mx_t *vm) {
#if MX_JIT_SUPPORTED
    const char *mode = getenv("MX_JIT");
    if (mode == NULL || strcmp(mode, "0") != 0) {
        void *mem = mmap(NULL, MX_JIT_REGION_BYTES, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (mem != MAP_FAILED) {
            vm->jit.mem = mem;
            const char *threshold = getenv("MX_JIT_THRESHOLD");
            if (threshold != NULL) {
                vm->jit.threshold = (uint32_t)strtoul(threshold, NULL, 10);
            } else {
                vm->jit.threshold = MX_JIT_THRESHOLD_DEFAULT;
            }
            vm->jit.layout = mx_jit_layout(vm);
            vm->jit.labels = mx_mem_alloc(sizeof(mx_jit_label_t) * (MX_JIT_STITCH_MAX + 2));
            vm->jit.pend = mx_mem_alloc(sizeof(mx_jit_pend_t) * (MX_JIT_STITCH_MAX + 2));
            for (uint64_t s = 0; s < 64; s++) {
                uint64_t cap = MX_TABLE_HASH_MIN_CAP << (s & 31);
                if (cap <= MX_TABLE_HASH_MIN_CAP) {
                    vm->jit.room[s] = UINT32_MAX;
                } else {
                    vm->jit.room[s] = cap * MX_TABLE_LOAD_NUM / MX_TABLE_LOAD_DEN;
                }
            }
            mx_jit_hop_map(vm);
            mx_jit_stubs(vm);
        }
    }
#else
    (void)vm;
#endif
}

void mx_jit_free(mx_t *vm) {
#if MX_JIT_SUPPORTED
#if MX_GC_STAT
    const char *dump = getenv("MX_JIT_DUMP");
    if (dump != NULL && vm->jit.mem != NULL) {
        FILE *out = fopen(dump, "wb");
        if (out != NULL) {
            fwrite(vm->jit.mem, 1, (size_t)(vm->jit.hot - vm->jit.mem), out);
            fclose(out);
        }
    }
#endif
    if (vm->jit.mem != NULL) {
        mx_mem_free(vm->jit.labels);
        mx_mem_free(vm->jit.pend);
        munmap(vm->jit.mem, MX_JIT_REGION_BYTES);
    }
#else
    (void)vm;
#endif
}

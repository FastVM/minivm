
#include "opt.h"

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
    for (size_t i = offsetof(mx_t, interrupt); i < sizeof(mx_t); i++) {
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
        .hash_room = mx_jit_probe(&(mx_obj_table_t) { .has_entries = true }, sizeof(mx_obj_table_t)),
        .hash_size = mx_jit_probe(&(mx_obj_table_t) { .size = 0x3f }, sizeof(mx_obj_table_t)),
        .table_int_hash = mx_jit_probe(&(mx_obj_table_t) { .has_int_hash = true }, sizeof(mx_obj_table_t)),
        .table_index_hash = mx_jit_probe(&(mx_obj_table_t) { .has_index_hash = true }, sizeof(mx_obj_table_t)),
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

bool mx_jit_has_avx2(void) {
    return __builtin_cpu_supports("avx2");
}

bool mx_jit_has_fma(void) {
    return __builtin_cpu_supports("fma");
}

bool mx_jit_has_bmi(void) {
    return __builtin_cpu_supports("bmi") && __builtin_cpu_supports("bmi2");
}

mx_jit_fpu_t mx_jit_fpu(void) {
    if (__builtin_cpu_is("amd")) {
        return MX_JIT_FPU_SPLIT;
    } else {
        return MX_JIT_FPU_UNIFIED;
    }
}

uint32_t mx_jit_hop_home(uintptr_t word) {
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
        if (hop >= MX_HOP_ADD_I64_RI_BR_LT_RR && hop <= MX_HOP_ADD_I64_RI_GOTO) {
            jit->hop_vals[at] = MX_HOP_ADD_I64_RI;
        } else if (hop >= MX_HOP_TO_F64_ADD_F64_RR && hop <= MX_HOP_TO_F64_DIV_F64_IR) {
            jit->hop_vals[at] = MX_HOP_TO_F64;
        } else if (hop >= MX_HOP_MUL_ADD_F64_A && hop <= MX_HOP_MUL_SUB_F64_B) {
            jit->hop_vals[at] = MX_HOP_MUL_F64_RR;
        } else if (hop == MX_HOP_SHL_BOR_I64 || hop == MX_HOP_SHL_BXOR_I64) {
            jit->hop_vals[at] = MX_HOP_SHL_I64_RI;
        } else if (hop == MX_HOP_SHR_BOR_I64 || hop == MX_HOP_SHR_BXOR_I64) {
            jit->hop_vals[at] = MX_HOP_SHR_I64_RI;
        } else if (hop == MX_HOP_CALL_NEXT || hop == MX_HOP_CALL_INEXT || hop == MX_HOP_CALL_TYPE) {
            jit->hop_vals[at] = MX_HOP_CALL_FAST;
        } else if (hop == MX_HOP_CALL_YIELD || hop == MX_HOP_CALL_RESUME) {
            jit->hop_vals[at] = MX_HOP_CALL;
        } else {
            jit->hop_vals[at] = (uint8_t)hop;
        }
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

void mx_jit_init(mx_t *vm, mx_vm_opts_t opts) {
#if MX_JIT_SUPPORTED
    if (!opts.is_jit_off) {
        void *mem = mmap(NULL, MX_JIT_REGION_BYTES, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (mem != MAP_FAILED) {
            vm->jit.mem = mem;
            vm->jit.threshold = opts.jit_threshold;
            vm->jit.wait = opts.jit_threshold;
            vm->jit.heat = 1;
            vm->jit.far = MX_OPT_FAR;
            vm->jit.layout = mx_jit_layout(vm);
            vm->jit.labels = mx_mem_alloc(sizeof(mx_jit_label_t) * (MX_JIT_STITCH_MAX + 2));
            vm->jit.pend = mx_mem_alloc(sizeof(mx_jit_pend_t) * (MX_JIT_STITCH_MAX + 2));
            for (uint64_t s = 0; s < 64; s++) {
                uint64_t cap = MX_TABLE_HASH_MIN_CAP << (s & 31);
                if (cap <= MX_TABLE_HASH_MIN_CAP) {
                    vm->jit.room[s] = UINT32_MAX;
                } else {
                    vm->jit.room[s] = mx_table_hash_str_room(cap);
                }
            }
            mx_jit_hop_map(vm);
            mx_jit_stubs(vm);
        }
    }
#else
    (void)vm;
    (void)opts;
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
        mx_opt_free(vm);
        mx_mem_free(vm->jit.labels);
        mx_mem_free(vm->jit.pend);
        mx_mem_free(vm->jit.refs.ptr);
        mx_mem_free(vm->jit.chunks);
        munmap(vm->jit.mem, MX_JIT_REGION_BYTES);
    }
#else
    (void)vm;
#endif
}

void mx_jit_chunk_enter(mx_jit_t *jit, uint32_t at) {
    jit->cur = at;
    jit->hot = jit->hot_base + at * MX_JIT_CHUNK_BYTES;
    jit->cold = jit->cold_base + at * MX_JIT_CHUNK_BYTES;
    jit->hot_end = jit->hot + MX_JIT_CHUNK_BYTES;
    jit->cold_end = jit->cold + MX_JIT_CHUNK_BYTES;
}

bool mx_jit_room(mx_t *vm) {
    mx_jit_t *jit = &vm->jit;
    if (jit->hot + MX_JIT_MARGIN <= jit->hot_end && jit->cold + MX_JIT_MARGIN <= jit->cold_end) {
        return true;
    } else if (jit->free != MX_JIT_CHUNK_NONE) {
        uint32_t at = jit->free;
        jit->free = jit->chunks[at].next;
        mx_jit_chunk_enter(jit, at);
        return true;
    } else if (jit->nfresh < jit->nchunks) {
        mx_jit_chunk_enter(jit, jit->nfresh);
        jit->nfresh += 1;
        return true;
    } else {
        return false;
    }
}

void mx_jit_chunk_own(mx_t *vm, mx_unit_t *unit) {
    mx_unit_chunks_t *list = &unit->jit_chunks;
    if (list->len == 0 || list->ptr[list->len - 1] != vm->jit.cur) {
        if (list->len == list->cap) {
            list->cap = list->cap * 2 + 4;
            list->ptr = mx_mem_realloc(list->ptr, sizeof(uint32_t) * list->cap);
        }
        list->ptr[list->len] = vm->jit.cur;
        list->len += 1;
        vm->jit.chunks[vm->jit.cur].owners += 1;
    }
}

void mx_jit_chunk_drop(mx_jit_t *jit, uint32_t at) {
    uint8_t *hot = jit->hot_base + at * MX_JIT_CHUNK_BYTES;
    uint8_t *cold = jit->cold_base + at * MX_JIT_CHUNK_BYTES;
    if (at == jit->cur) {
        jit->hot = hot;
        jit->cold = cold;
    } else {
        madvise(hot, MX_JIT_CHUNK_BYTES, MADV_DONTNEED);
        madvise(cold, MX_JIT_CHUNK_BYTES, MADV_DONTNEED);
        jit->chunks[at].next = jit->free;
        jit->free = at;
    }
}

void mx_jit_release(mx_t *vm, mx_unit_t *unit) {
    for (size_t i = 0; i < unit->jit_chunks.len; i++) {
        uint32_t at = unit->jit_chunks.ptr[i];
        vm->jit.chunks[at].owners -= 1;
        if (vm->jit.chunks[at].owners == 0) {
            mx_jit_chunk_drop(&vm->jit, at);
        }
    }
    unit->jit_chunks.len = 0;
}

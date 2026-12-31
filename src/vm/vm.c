
#include "vm.h"
#include "gc.h"
#include "../ir/ir.h"
#include "../ir/scratch.h"
#include "../jit/jit.h"
#include "../run/run.h"
#include "../run/thread.h"
#include "../run/unit.h"
#include "../value/kind.h"
#include "../version/version.h"

typedef struct mx_mem_state_t mx_mem_state_t;

struct mx_mem_state_t {
    void *reserve[MX_MEM_RESERVE_CHUNKS];
    mx_t *vms;
};

static _Thread_local mx_mem_state_t mx_mem_state;

bool mx_mem_refill(void) {
    bool is_full = true;
    for (size_t i = 0; i < MX_MEM_RESERVE_CHUNKS; i++) {
        if (mx_mem_state.reserve[i] == NULL) {
            void *chunk = mmap(NULL, MX_MEM_RESERVE_BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (chunk != MAP_FAILED) {
                mx_mem_state.reserve[i] = chunk;
            }
        }
        is_full = is_full && mx_mem_state.reserve[i] != NULL;
    }
    return is_full;
}

bool mx_mem_yield(void) {
    size_t i = 0;
    while (i < MX_MEM_RESERVE_CHUNKS && mx_mem_state.reserve[i] == NULL) {
        i += 1;
    }
    if (i == MX_MEM_RESERVE_CHUNKS) {
        return false;
    } else {
        munmap(mx_mem_state.reserve[i], MX_MEM_RESERVE_BYTES);
        mx_mem_state.reserve[i] = NULL;
        mx_mem_flag_low();
        return true;
    }
}

void mx_mem_release(void) {
    for (size_t i = 0; i < MX_MEM_RESERVE_CHUNKS; i++) {
        if (mx_mem_state.reserve[i] != NULL) {
            munmap(mx_mem_state.reserve[i], MX_MEM_RESERVE_BYTES);
            mx_mem_state.reserve[i] = NULL;
        }
    }
}

void mx_mem_attach(mx_t *vm) {
    vm->mem_next = mx_mem_state.vms;
    mx_mem_state.vms = vm;
    mx_mem_refill();
}

void mx_mem_detach(mx_t *vm) {
    mx_t **link = &mx_mem_state.vms;
    while (*link != NULL && *link != vm) {
        link = &(*link)->mem_next;
    }
    if (*link == vm) {
        *link = vm->mem_next;
    }
    vm->mem_next = NULL;
    if (mx_mem_state.vms == NULL) {
        mx_mem_release();
    }
}

void mx_mem_flag_low(void) {
    for (mx_t *vm = mx_mem_state.vms; vm != NULL; vm = vm->mem_next) {
        vm->is_mem_low = true;
        vm->interrupt |= 1;
    }
}

void mx_mem_exhausted(void) {
    fputs("minivm: not enough memory\n", stderr);
    abort();
}

void *mx_mem_recover(void *ptr, size_t size, bool is_zeroed) {
    void *out = NULL;
    while (out == NULL && mx_mem_yield()) {
        if (is_zeroed) {
            out = calloc(1, size);
        } else {
            out = realloc(ptr, size);
        }
    }
    if (out == NULL) {
        mx_mem_exhausted();
    }
    return out;
}

void *mx_mem_alloc(size_t size) {
    void *ptr = malloc(size);
    if (ptr == NULL && size != 0) {
        return mx_mem_recover(NULL, size, false);
    } else {
        return ptr;
    }
}

void *mx_mem_calloc(size_t size) {
    void *ptr = calloc(1, size);
    if (ptr == NULL && size != 0) {
        return mx_mem_recover(NULL, size, true);
    } else {
        return ptr;
    }
}

void *mx_mem_realloc(void *ptr, size_t size) {
    void *out = realloc(ptr, size);
    if (out == NULL && size != 0) {
        return mx_mem_recover(ptr, size, false);
    } else {
        return out;
    }
}

bool mx_mem_fits(size_t size) {
    if (size < ((size_t)1 << 20)) {
        return true;
    } else {
        void *ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (ptr == MAP_FAILED) {
            return false;
        } else {
            munmap(ptr, size);
            return true;
        }
    }
}

void mx_mem_free(void *ptr) {
    free(ptr);
}

char *mx_mem_strdup(const char *str) {
    size_t len = strlen(str);
    char *out = mx_mem_alloc(len + 1);
    memcpy(out, str, len + 1);
    return out;
}

mx_arena_t mx_arena_new(bool is_tracking, size_t first_bytes) {
    return (mx_arena_t) {
        .next_bytes = first_bytes,
        .is_tracking = is_tracking,
    };
}

size_t mx_arena_pool_class(const mx_arena_t *arena, size_t bytes) {
    if (arena->pool == NULL) {
        return MX_ARENA_POOL_CLASSES;
    } else {
        size_t cls = 0;
        while (cls < MX_ARENA_POOL_CLASSES && (MX_UNIT_ARENA_FIRST << cls) != bytes) {
            cls += 1;
        }
        return cls;
    }
}

mx_arena_chunk_t *mx_arena_chunk_new(mx_arena_t *arena, size_t bytes) {
    size_t cls = mx_arena_pool_class(arena, bytes);
    if (arena->pool != NULL) {
        arena->pool->live += bytes;
    }
    if (cls < MX_ARENA_POOL_CLASSES && arena->pool->free[cls] != NULL) {
        mx_arena_chunk_t *chunk = arena->pool->free[cls];
        arena->pool->free[cls] = chunk->next;
        arena->pool->bytes -= bytes;
        if (arena->pool->bytes < arena->pool->idle) {
            arena->pool->idle = arena->pool->bytes;
        }
        return chunk;
    } else {
        mx_arena_chunk_t *chunk;
        if (mx_arena_is_huge(arena, bytes)) {
            chunk = (mx_arena_chunk_t *)(void *)mx_gc_map_huge(bytes);
        } else {
            chunk = mx_mem_alloc(bytes);
        }
        chunk->size = bytes;
        return chunk;
    }
}

bool mx_arena_is_huge(const mx_arena_t *arena, size_t bytes) {
    return arena->pool != NULL && bytes >= MX_GC_SLAB_BYTES;
}

void mx_arena_chunk_free(mx_arena_chunk_t *chunk, bool is_huge) {
    if (is_huge) {
        mx_gc_unmap_huge((uint8_t *)chunk, chunk->size);
    } else {
        mx_mem_free(chunk);
    }
}

void mx_arena_chunk_drop(mx_arena_t *arena, mx_arena_chunk_t *chunk) {
    size_t cls = mx_arena_pool_class(arena, chunk->size);
    if (arena->pool != NULL) {
        arena->pool->live -= chunk->size;
    }
    if (cls < MX_ARENA_POOL_CLASSES && arena->pool->bytes + chunk->size <= mx_arena_pool_max(arena->pool)) {
        chunk->next = arena->pool->free[cls];
        arena->pool->free[cls] = chunk;
        arena->pool->bytes += chunk->size;
    } else {
        mx_arena_chunk_free(chunk, mx_arena_is_huge(arena, chunk->size));
    }
}

size_t mx_arena_pool_max(const mx_arena_pool_t *pool) {
    if (pool->live > MX_ARENA_POOL_BYTES) {
        return pool->live;
    } else {
        return MX_ARENA_POOL_BYTES;
    }
}

void mx_arena_pool_trim(mx_arena_pool_t *pool) {
    for (size_t cls = MX_ARENA_POOL_CLASSES; cls > 0; cls--) {
        size_t size = MX_UNIT_ARENA_FIRST << (cls - 1);
        while (pool->free[cls - 1] != NULL && pool->idle >= size && pool->bytes > MX_ARENA_POOL_BYTES) {
            mx_arena_chunk_t *chunk = pool->free[cls - 1];
            pool->free[cls - 1] = chunk->next;
            pool->bytes -= size;
            pool->idle -= size;
            mx_arena_chunk_free(chunk, size >= MX_GC_SLAB_BYTES);
        }
    }
    pool->idle = pool->bytes;
}

void mx_arena_pool_free(mx_arena_pool_t *pool) {
    for (size_t cls = 0; cls < MX_ARENA_POOL_CLASSES; cls++) {
        mx_arena_chunk_t *chunk = pool->free[cls];
        while (chunk != NULL) {
            mx_arena_chunk_t *next = chunk->next;
            mx_arena_chunk_free(chunk, chunk->size >= MX_GC_SLAB_BYTES);
            chunk = next;
        }
        pool->free[cls] = NULL;
    }
    pool->bytes = 0;
}

void *mx_arena_take_slow(mx_arena_t *arena, size_t size, size_t align) {
    size_t header = MX_ARENA_HEADER;
    mx_arena_chunk_t *cur = arena->chunks;
    size_t aligned;
    if (cur != NULL) {
        aligned = mx_arena_aligned(cur, align);
    } else {
        aligned = 0;
    }
    mx_arena_chunk_t *chunk;
    size_t at;
    if (cur == NULL || aligned + size > cur->limit) {
        mx_arena_chunk_t *fresh;
        if (arena->spare != NULL && arena->spare->size >= size + header) {
            fresh = arena->spare;
            arena->spare = fresh->next;
        } else {
            size_t bytes = arena->next_bytes;
            while (bytes < size + header) {
                bytes *= 2;
            }
            fresh = mx_arena_chunk_new(arena, bytes);
            arena->held_bytes += bytes;
            if (arena->next_bytes < MX_ARENA_CHUNK_BYTES) {
                arena->next_bytes *= 2;
            }
            if (arena->pool != NULL && arena->next_bytes == MX_ARENA_CHUNK_BYTES) {
                arena->next_bytes = MX_GC_SLAB_BYTES;
            }
        }
        fresh->next = arena->chunks;
        fresh->used = header;
        fresh->limit = fresh->size & ~(MX_ARENA_ALIGN - 1);
        arena->chunks = fresh;
        chunk = fresh;
        at = header;
    } else {
        chunk = cur;
        at = aligned;
    }
    if (arena->is_tracking) {
        arena->total += (uint32_t)(at + size - chunk->used);
        arena->pad += (uint32_t)(at - chunk->used);
        arena->allocs += 1;
    }
    chunk->used = at + size;
    return (uint8_t *)chunk + at;
}

const char *mx_arena_strdup(mx_arena_t *arena, const char *str) {
    size_t len = strlen(str);
    char *out = mx_arena_alloc(arena, len + 1);
    memcpy(out, str, len + 1);
    return out;
}

mx_arena_mark_t mx_arena_mark(const mx_arena_t *arena) {
    if (arena->chunks == NULL) {
        return (mx_arena_mark_t) {};
    } else {
        return (mx_arena_mark_t) { .chunk = arena->chunks, .used = arena->chunks->used };
    }
}

void mx_arena_release(mx_arena_t *arena, mx_arena_mark_t mark) {
    while (arena->chunks != mark.chunk) {
        mx_arena_chunk_t *chunk = arena->chunks;
        arena->chunks = chunk->next;
        chunk->next = arena->spare;
        arena->spare = chunk;
    }
    if (mark.chunk != NULL) {
        mark.chunk->used = mark.used;
    }
}

void mx_arena_free(mx_arena_t *arena) {
    mx_arena_release(arena, (mx_arena_mark_t) {});
    mx_arena_chunk_t *chunk = arena->spare;
    while (chunk != NULL) {
        mx_arena_chunk_t *next = chunk->next;
        mx_arena_chunk_drop(arena, chunk);
        chunk = next;
    }
    arena->spare = NULL;
    arena->held_bytes = 0;
}

void mx_arena_reset(mx_arena_t *arena) {
    mx_arena_chunk_t *only = arena->chunks;
    if (only != NULL && only->next == NULL && arena->spare == NULL && only->size == MX_ARENA_CHUNK_BYTES) {
        only->used = MX_ARENA_HEADER;
        only->limit = only->size;
    } else {
        mx_arena_reset_slow(arena);
    }
}

void mx_arena_reset_slow(mx_arena_t *arena) {
    mx_arena_release(arena, (mx_arena_mark_t) {});
    mx_arena_chunk_t *keep = NULL;
    mx_arena_chunk_t *chunk = arena->spare;
    while (chunk != NULL) {
        mx_arena_chunk_t *next = chunk->next;
        if (keep == NULL && chunk->size == MX_ARENA_CHUNK_BYTES) {
            keep = chunk;
            keep->next = NULL;
        } else {
            mx_mem_free(chunk);
        }
        chunk = next;
    }
    arena->spare = keep;
    arena->held_bytes = 0;
    if (keep != NULL) {
        arena->held_bytes = keep->size;
    }
}

void mx_arena_trim(mx_arena_t *arena) {
    uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
    mx_arena_chunk_t *empty;
    if (arena->chunks == NULL) {
        empty = arena->spare;
    } else if (arena->chunks->next == NULL && arena->chunks->used == MX_ARENA_HEADER) {
        empty = arena->chunks;
    } else {
        empty = NULL;
    }
    if (empty != NULL) {
        uintptr_t from = ((uintptr_t)empty + sizeof(mx_arena_chunk_t) + page - 1) & ~(page - 1);
        uintptr_t to = ((uintptr_t)empty + empty->size) & ~(page - 1);
        madvise((void *)from, to - from, MADV_DONTNEED);
    }
}

bool mx_gc_verify_failed(const mx_t *vm) {
    return vm->gc->stats.verify_failures != 0;
}

mx_t *mx_vm_new(mx_vm_opts_t opts) {
    mx_t *vm = mx_mem_calloc(sizeof(mx_t));
    mx_mem_attach(vm);
    vm->arenas.ir = mx_arena_new(MX_GC_STAT, MX_ARENA_CHUNK_BYTES);
    vm->arenas.code = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
    vm->arenas.scratch = mx_arena_new(MX_GC_STAT, MX_ARENA_CHUNK_BYTES);
    mx_scratch_init(vm);
    vm->gc = mx_gc_new();
    vm->gc->vm = vm;
    mx_kind_init(vm);
    mx_run_body(vm, &(mx_run_entry_t) { .start = MX_RUN_START_INIT });
    mx_jit_init(vm, opts);
    vm->main = mx_thread_new(vm, mx_obj_of_raw(MX_KIND_NIL, (mx_val_t) {}));
    vm->main->status = MX_THREAD_RUNNING;
    vm->thread = vm->main;
    mx_vm_rets_reserve(vm, 1);
    mx_vm_pending_args(vm, 1);
    return vm;
}

void mx_vm_free(mx_t *vm) {
    mx_kind_free(vm);
    mx_gc_free(vm, vm->gc);
    mx_thread_pool_free(vm);
    for (size_t i = 0; i < MX_VM_INT_STRS; i++) {
        mx_mem_free(vm->int_strs[i]);
    }
    mx_unit_free_all(vm);
    mx_arena_pool_free(&vm->unit_pool);
    mx_version_kinds_free(vm);
    mx_mem_free(vm->interns.slots);
    mx_mem_free(vm->interns.young.ptr);
    mx_mem_free(vm->code_scratch.ptr);
    mx_mem_free(vm->lower_scratch.state);
    mx_mem_free(vm->lower_scratch.types);
    mx_mem_free(vm->lower_scratch.fresh);
    mx_mem_free(vm->tbcs.ptr);
    mx_mem_free(vm->pending.args);
    mx_mem_free(vm->rets.vals);
    for (uint32_t i = 0; i < vm->rets_saved.len; i++) {
        mx_mem_free(vm->rets_saved.ptr[i].vals);
    }
    mx_mem_free(vm->rets_saved.ptr);
    mx_mem_free(vm->tmp.vals);
    mx_mem_free(vm->holds.ptr);
    mx_mem_free(vm->consts.ptr);
    mx_scratch_free(vm);
    mx_jit_free(vm);
    mx_arena_free(&vm->arenas.scratch);
    mx_arena_free(&vm->arenas.code);
    mx_arena_free(&vm->arenas.ir);
    mx_mem_detach(vm);
    mx_mem_free(vm);
}

uint32_t mx_vm_grown_cap(uint32_t cap, uint32_t n) {
    if (cap * 2 + 16 < n) {
        return n;
    } else {
        return cap * 2 + 16;
    }
}

mx_obj_t *mx_vm_rets_reserve_slow(mx_t *vm, uint32_t n) {
    uint32_t cap = mx_vm_grown_cap(vm->rets.cap, n);
    vm->rets.vals = mx_mem_realloc(vm->rets.vals, sizeof(mx_obj_t) * cap);
    vm->rets.cap = cap;
    return vm->rets.vals;
}

void mx_vm_rets_set(mx_t *vm, const mx_obj_t *vals, uint32_t n) {
    if (vals != vm->rets.vals && n != 0) {
        mx_obj_t *out = mx_vm_rets_reserve(vm, n);
        memcpy(out, vals, sizeof(mx_obj_t) * n);
    }
    vm->rets.len = n;
}

void mx_vm_rets_prepend(mx_t *vm, mx_obj_t first, const mx_obj_t *vals, uint32_t n) {
    if (vals == vm->rets.vals) {
        mx_obj_t *out = mx_vm_rets_reserve(vm, n + 1);
        memmove(out + 1, out, sizeof(mx_obj_t) * n);
        out[0] = first;
    } else {
        mx_obj_t *out = mx_vm_rets_reserve(vm, n + 1);
        if (n != 0) {
            memcpy(out + 1, vals, sizeof(mx_obj_t) * n);
        }
        out[0] = first;
    }
    vm->rets.len = n + 1;
}

void mx_vm_rets_push(mx_t *vm) {
    if (vm->rets_saved.len == vm->rets_saved.cap) {
        vm->rets_saved.cap = vm->rets_saved.cap * 2 + 4;
        vm->rets_saved.ptr = mx_mem_realloc(vm->rets_saved.ptr, sizeof(mx_rets_t) * vm->rets_saved.cap);
    }
    vm->rets_saved.ptr[vm->rets_saved.len] = vm->rets;
    vm->rets_saved.len += 1;
    vm->rets = (mx_rets_t) {};
    mx_vm_rets_reserve(vm, 1);
}

void mx_vm_rets_pop(mx_t *vm) {
    mx_mem_free(vm->rets.vals);
    vm->rets_saved.len -= 1;
    vm->rets = vm->rets_saved.ptr[vm->rets_saved.len];
}

mx_obj_t *mx_vm_tmp_reserve(mx_t *vm, uint32_t n) {
    if (n > vm->tmp.cap) {
        uint32_t cap = mx_vm_grown_cap(vm->tmp.cap, n);
        vm->tmp.vals = mx_mem_realloc(vm->tmp.vals, sizeof(mx_obj_t) * cap);
        vm->tmp.cap = cap;
    }
    vm->tmp.len = n;
    return vm->tmp.vals;
}

void mx_vm_hold(mx_t *vm, mx_obj_t v) {
    if (vm->holds.len == vm->holds.cap) {
        vm->holds.cap = vm->holds.cap * 2 + 8;
        vm->holds.ptr = mx_mem_realloc(vm->holds.ptr, sizeof(mx_obj_t) * vm->holds.cap);
    }
    vm->holds.ptr[vm->holds.len] = v;
    vm->holds.len += 1;
}

mx_obj_t mx_vm_release(mx_t *vm) {
    vm->holds.len -= 1;
    return vm->holds.ptr[vm->holds.len];
}

void mx_vm_keep(mx_t *vm, mx_obj_t v) {
    mx_str_t *str;
    if (v.kind == MX_KIND_STRING) {
        str = mx_ref_obj(v.val.ref);
    } else {
        str = NULL;
    }
    if (str == NULL || !str->is_kept) {
        if (str != NULL) {
            str->is_kept = true;
        }
        if (vm->consts.len == vm->consts.cap) {
            vm->consts.cap = vm->consts.cap * 2 + 64;
            vm->consts.ptr = mx_mem_realloc(vm->consts.ptr, sizeof(mx_obj_t) * vm->consts.cap);
        }
        vm->consts.ptr[vm->consts.len] = v;
        vm->consts.len += 1;
    }
}

mx_obj_t *mx_vm_pending_args(mx_t *vm, uint32_t n) {
    if (n > vm->pending.cap) {
        uint32_t cap = mx_vm_grown_cap(vm->pending.cap, n);
        vm->pending.args = mx_mem_realloc(vm->pending.args, sizeof(mx_obj_t) * cap);
        vm->pending.cap = cap;
    }
    return vm->pending.args;
}

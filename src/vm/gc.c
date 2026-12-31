
#define _GNU_SOURCE

#include "gc.h"
#include "../ir/ir.h"
#include "../ir/scratch.h"
#include "../jit/jit.h"
#include "../run/thread.h"
#include "../run/unit.h"
#include "../value/error.h"
#include "../value/kind.h"
#include "../value/obj.h"
#include "../value/string.h"
#include "../value/table.h"
#include "../version/version.h"

mx_gc_t *mx_gc_new(void) {
    mx_gc_t *gc = mx_mem_alloc(sizeof(mx_gc_t));
    *gc = (mx_gc_t) {
        .cycle = (mx_gc_cycle_t) {
            .major_growth_factor = 2,
            .threshold = MX_GC_NURSERY_MIN,
        },
        .params = {
            [MX_GC_PARAM_PAUSE] = 250,
            [MX_GC_PARAM_STEPMUL] = 200,
            [MX_GC_PARAM_STEPSIZE] = 9600,
            [MX_GC_PARAM_MINORMUL] = 45,
            [MX_GC_PARAM_MAJORMINOR] = 50,
            [MX_GC_PARAM_MINORMAJOR] = 50,
        },
        .mark_value = 1,
        .is_generational = MX_GC_INCREMENTAL == 0,
    };
    return gc;
}

#if MX_GC_STAT

size_t mx_gc_stat_arena_bytes(const mx_arena_t *arena) {
    size_t bytes = 0;
    for (const mx_arena_chunk_t *c = arena->chunks; c != NULL; c = c->next) {
        bytes += c->size;
    }
    for (const mx_arena_chunk_t *c = arena->spare; c != NULL; c = c->next) {
        bytes += c->size;
    }
    return bytes;
}

void mx_gc_stat_dump(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    size_t pool_slabs = gc->pool.nslabs;
    fprintf(
        stderr,
        "mem: arena_ir=%zu arena_code=%zu arena_scratch=%zu gc_slabs=%zu pool_slabs=%zu\n",
        mx_gc_stat_arena_bytes(&vm->arenas.ir),
        mx_gc_stat_arena_bytes(&vm->arenas.code),
        mx_gc_stat_arena_bytes(&vm->arenas.scratch),
        gc->slabs.len * MX_GC_SLAB_BYTES,
        pool_slabs * MX_GC_POOL_SLAB_BYTES
    );
    size_t ncaches = 0;
    size_t list_bytes = 0;
    size_t table_bytes = 0;
    size_t nunits = 0;
    size_t unit_bytes = 0;
    for (const mx_unit_t *u = vm->units; u != NULL; u = u->next) {
        nunits += 1;
        unit_bytes += mx_gc_stat_arena_bytes(&u->arena);
        for (const mx_version_cache_t *c = u->caches; c != NULL; c = c->next) {
            ncaches += 1;
            list_bytes += sizeof(mx_version_t *) * c->list.cap;
            table_bytes += sizeof(mx_version_t *) * c->table.cap;
        }
    }
    fprintf(stderr, "units: count=%zu bytes=%zu\n", nunits, unit_bytes);
    size_t kind_bytes = 0;
    for (uint32_t i = 0; i < vm->kind_vecs.cap; i++) {
        kind_bytes += sizeof(mx_kind_t) * vm->kind_vecs.ptr[i].len;
    }
    size_t nrecs = 0;
    for (size_t k = 0; k < 8; k++) {
        nrecs += vm->stats.recs[k];
    }
    fprintf(
        stderr,
        "compiler: blocks=%u*%zu versions=%u*%zu recs=%zu*%zu (values=%u branch=%u at=%u void=%u entry=%u return=%u) stream=%u caches=%zu*%zu lists=%zu tables=%zu kinds=%zu\n",
        vm->next_block_id,
        sizeof(mx_ir_block_t),
        vm->stats.versions,
        sizeof(mx_version_t),
        nrecs,
        sizeof(mx_resume_t),
        vm->stats.recs[MX_RESUME_VALUES],
        vm->stats.recs[MX_RESUME_BRANCH],
        vm->stats.recs[MX_RESUME_AT],
        vm->stats.recs[MX_RESUME_VOID],
        vm->stats.recs[MX_RESUME_ENTRY],
        vm->stats.recs[MX_RESUME_RETURN],
        vm->arenas.code.hops,
        ncaches,
        sizeof(mx_version_cache_t),
        list_bytes,
        table_bytes,
        kind_bytes
    );
    size_t nlarge = 0;
    size_t nfree = 0;
    for (mx_gc_large_t *l = gc->larges.list; l != NULL; l = l->next) {
        nlarge += 1;
    }
    for (mx_gc_block_t *b = gc->blocks.free; b != NULL; b = b->next) {
        nfree += 1;
    }
    fprintf(
        stderr,
        "gc: collections=%zu blocks=%zu free=%zu large=%zu peak_blocks=%zu peak_live=%zu pool=%zu threshold=%zu threads=%zu code=%u ir_total=%u ir_pad=%u ir_allocs=%u ir_blocks=%zu versions=%zu version_bytes=%zu block_structs=%u sealed=%u branches=%u sources=%u names=%u block_struct=%zu scratch=%u consts=%u\n",
        gc->stats.collections,
        gc->blocks.count,
        nfree,
        nlarge,
        gc->stats.peak_blocks,
        gc->stats.peak_live_bytes,
        gc->pool.bytes,
        gc->cycle.threshold,
        gc->threads.len,
        vm->arenas.code.hops,
        vm->arenas.ir.total,
        vm->arenas.ir.pad,
        vm->arenas.ir.allocs,
        (size_t)vm->next_block_id,
        (size_t)vm->stats.versions,
        (size_t)vm->stats.version_bytes,
        vm->arenas.ir.blocks,
        vm->arenas.ir.sealed,
        vm->arenas.ir.branches,
        vm->arenas.ir.sources,
        vm->arenas.ir.names,
        sizeof(mx_ir_block_t),
        vm->arenas.scratch.total,
        vm->consts.len
    );
    fprintf(
        stderr,
        "run: deliver_fast=%" PRIu64 " deliver_resumed_fast=%" PRIu64 " deliver_found=%" PRIu64 " deliver_new=%" PRIu64 " deliver_void=%" PRIu64 " sk_hit=%" PRIu64 " sk_miss=%" PRIu64 " call_lua=%" PRIu64 " call_ffi=%" PRIu64 " call_fast=%" PRIu64 "\n",
        vm->stats.deliver_fast,
        vm->stats.deliver_resumed_fast,
        vm->stats.deliver_found,
        vm->stats.deliver_new,
        vm->stats.deliver_void,
        vm->stats.sk_hit,
        vm->stats.sk_miss,
        vm->stats.call_lua,
        vm->stats.call_ffi,
        vm->stats.call_fast
    );
    if (vm->jit.mem != NULL) {
        fprintf(
            stderr,
            "jit: versions=%u hot=%zu cold=%zu enters=%" PRIu64 " exits:",
            vm->stats.jit_versions,
            (size_t)(vm->jit.hot - vm->jit.mem),
            (size_t)(vm->jit.cold - (vm->jit.mem + MX_JIT_COLD_OFFSET)),
            vm->stats.jit_enters
        );
        for (uint32_t hop = 0; hop < MX_STATS_HOPS; hop++) {
            if (vm->stats.jit_exits[hop] != 0) {
                fprintf(stderr, " %u=%" PRIu64, hop, vm->stats.jit_exits[hop]);
            }
        }
        fprintf(stderr, "\n");
    }
    size_t hist[6] = {vm->stats.versions};
    const mx_version_cache_t *top[8] = {NULL};
    for (const mx_unit_t *u = vm->units; u != NULL; u = u->next) {
        for (const mx_version_cache_t *c = u->caches; c != NULL; c = c->next) {
            uint32_t n = c->list.len;
            hist[0] -= n;
            size_t at;
            if (n <= 2) {
                at = n - 1;
            } else if (n <= 4) {
                at = 2;
            } else if (n <= 8) {
                at = 3;
            } else if (n <= 16) {
                at = 4;
            } else {
                at = 5;
            }
            if (n != 0) {
                hist[at] += 1;
            }
            bool is_placed = n == 0;
            for (size_t i = 0; i < 8 && !is_placed; i++) {
                if (top[i] == NULL || top[i]->list.len < n) {
                    memmove(&top[i + 1], &top[i], sizeof(top[0]) * (7 - i));
                    top[i] = c;
                    is_placed = true;
                }
            }
        }
    }
    fprintf(stderr, "versions: per-block 1=%zu 2=%zu 3-4=%zu 5-8=%zu 9-16=%zu 17+=%zu\n", hist[0], hist[1], hist[2], hist[3], hist[4], hist[5]);
    for (size_t i = 0; i < 8 && top[i] != NULL; i++) {
        const mx_versions_t *list = &top[i]->list;
        const mx_ir_block_t *block = list->ptr[0]->block;
        uint32_t nregs = block->func->nregs;
        uint32_t varying = 0;
        for (uint32_t r = 0; r < nregs; r++) {
            mx_kind_t first;
            if (r < list->ptr[0]->nkinds) {
                first = list->ptr[0]->kinds[r];
            } else {
                first = MX_KIND_NIL;
            }
            bool is_varying = false;
            for (uint32_t v = 1; v < list->len && !is_varying; v++) {
                mx_kind_t k;
                if (r < list->ptr[v]->nkinds) {
                    k = list->ptr[v]->kinds[r];
                } else {
                    k = MX_KIND_NIL;
                }
                is_varying = k != first;
            }
            if (is_varying) {
                varying += 1;
            }
        }
        mx_location_range_t range = mx_ir_block_range(block, 0);
        fprintf(stderr, "  %s:%u block %u: %u versions, %u of %u registers vary\n", block->func->source->file, mx_source_line(block->func->source, range.start), block->id, list->len, varying, nregs);
    }
}

#endif

void mx_gc_release_exit(mx_t *vm, mx_obj_head_t *head) {
    if (head->kind >= MX_KIND_FIRST_DATA && head->is_container) {
        mx_obj_table_t *table = (mx_obj_table_t *)head;
        if (head->kind == vm->kinds.udata) {
            mx_table_udata_free(vm, table);
        }
        size_t hash_bytes = sizeof(mx_table_entry_t) * mx_table_hash_cap(table);
        size_t array_bytes = mx_table_width(table->akind) * table->array_cap;
        if (table->entries != NULL && mx_gc_pool_class_of(hash_bytes) >= MX_GC_POOL_SLAB_CLASSES) {
            mx_gc_pool_drop(table->entries, hash_bytes);
        }
        if (table->slots != NULL && table->slots != table->inline_array && mx_gc_pool_class_of(array_bytes) >= MX_GC_POOL_SLAB_CLASSES) {
            mx_gc_pool_drop(table->slots, array_bytes);
        }
    } else {
        if (head->kind == MX_KIND_STRING) {
            mx_str_t *buf = (mx_str_t *)head;
            buf->is_interned = false;
            buf->is_pooled = false;
        }
        mx_gc_finalize(vm, head);
    }
}

void mx_gc_finalize_all(mx_t *vm, mx_gc_t *gc) {
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        for (size_t line = 0; line < MX_GC_LINES_PER_BLOCK; line++) {
            uint32_t bits = b->starts[line];
            while (bits != 0) {
                uint32_t k = (uint32_t)__builtin_ctz(bits);
                bits &= bits - 1;
                mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)b + line * MX_GC_LINE_SIZE + k * 8);
                if (h->is_final && !h->is_forwarded) {
                    mx_gc_release_exit(vm, h);
                }
            }
        }
    }
    size_t header = MX_GC_LARGE_HEADER;
    for (mx_gc_large_t *lg = gc->larges.list; lg != NULL; lg = lg->next) {
        mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)lg + header);
        if (h->kind == MX_KIND_STRING) {
            mx_str_t *buf = (mx_str_t *)h;
            buf->is_interned = false;
            buf->is_pooled = false;
        }
        mx_gc_finalize(vm, h);
    }
    void *slab = gc->pool.slabs;
    while (slab != NULL) {
        void *next = *(void **)slab;
        mx_mem_free(slab);
        slab = next;
    }
    gc->pool.slabs = NULL;
    for (size_t i = 0; i < gc->pool.chunks.len; i++) {
        mx_gc_unmap_huge(gc->pool.chunks.ptr[i], MX_GC_SLAB_BYTES);
    }
    mx_mem_free(gc->pool.chunks.ptr);
    gc->pool.chunks = (mx_gc_slabs_t) {};
    gc->pool.nslabs = 0;
    for (mx_gc_pool_class_t c = 0; c < MX_GC_POOL_SLAB_CLASSES; c++) {
        gc->pool.free[c] = NULL;
        gc->pool.bump[c] = NULL;
        gc->pool.bump_end[c] = NULL;
    }
}

void mx_gc_free(mx_t *vm, mx_gc_t *gc) {
#if MX_GC_STAT
    mx_gc_stat_dump(vm);
#endif
    mx_gc_finalize_all(vm, gc);
    mx_gc_large_t *lg = gc->larges.list;
    while (lg != NULL) {
        mx_gc_large_t *next = lg->next;
        mx_mem_free(lg);
        lg = next;
    }
    for (size_t i = 0; i < gc->slabs.len; i++) {
        if (mx_gc_slab_is_huge(i)) {
            mx_gc_unmap_huge(gc->slabs.ptr[i], MX_GC_SLAB_BYTES);
        } else {
            mx_mem_free(gc->slabs.ptr[i]);
        }
    }
    mx_mem_free(gc->slabs.ptr);
    mx_mem_free(gc->block_index.ptr);
    mx_mem_free(gc->larges.index.ptr);
    mx_mem_free(gc->gray.ptr);
    mx_mem_free(gc->gray_again.ptr);
    mx_mem_free(gc->dirty.ptr);
    mx_mem_free(gc->dirty.scan);
    mx_mem_free(gc->finobjs.ptr);
    mx_mem_free(gc->tobefnz.ptr);
    mx_mem_free(gc->weaks.ptr);
    mx_mem_free(gc->threads.ptr);
    mx_mem_free(gc->ident_keys.ptr);
    mx_mem_free(gc->pinned.ptr);
    mx_mem_free(gc->roots.ptr);
    mx_mem_free(gc);
}

size_t mx_gc_block_index_slot(mx_gc_t *gc, uintptr_t base) {
    return mx_vm_hash_slot(base / MX_GC_BLOCK_SIZE, gc->block_index.len);
}

void mx_gc_block_index_rebuild(mx_gc_t *gc) {
    size_t cap = 64;
    while (cap < gc->blocks.count * 2) {
        cap *= 2;
    }
    if (cap > gc->block_index.cap) {
        gc->block_index.cap = cap;
        gc->block_index.ptr = mx_mem_realloc(gc->block_index.ptr, sizeof(uintptr_t) * gc->block_index.cap);
    }
    gc->block_index.len = cap;
    memset(gc->block_index.ptr, 0, sizeof(uintptr_t) * cap);
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        size_t i = mx_gc_block_index_slot(gc, (uintptr_t)b);
        while (gc->block_index.ptr[i] != 0) {
            i = (i + 1) & (cap - 1);
        }
        gc->block_index.ptr[i] = (uintptr_t)b;
    }
    gc->block_index.is_dirty = false;
    for (size_t i = 0; i < MX_GC_OWNED_CACHE_SLOTS; i++) {
        gc->owned_cache[i] = 0;
    }
}

bool mx_gc_block_owned_slow(mx_gc_t *gc, void *ptr) {
    uintptr_t base = (uintptr_t)ptr & ~(MX_GC_BLOCK_SIZE - 1);
    if (gc->block_index.is_dirty) {
        mx_gc_block_index_rebuild(gc);
    }
    size_t slot = (base / MX_GC_BLOCK_SIZE) & (MX_GC_OWNED_CACHE_SLOTS - 1);
    if (base != 0 && gc->owned_cache[slot] == base) {
        return true;
    } else if (base == 0 || gc->block_index.len == 0) {
        return false;
    } else {
        size_t mask = gc->block_index.len - 1;
        size_t i = mx_gc_block_index_slot(gc, base);
        while (gc->block_index.ptr[i] != 0 && gc->block_index.ptr[i] != base) {
            i = (i + 1) & mask;
        }
        if (gc->block_index.ptr[i] == base) {
            gc->owned_cache[slot] = base;
            return true;
        } else {
            return false;
        }
    }
}

bool mx_gc_obj_start_test(mx_gc_block_t *block, void *ptr) {
    size_t slot = ((uintptr_t)ptr - (uintptr_t)block) / 8;
    return (block->starts[slot >> 4] & (1u << (slot & 15))) != 0;
}

uint8_t *mx_gc_block_data(mx_gc_block_t *block) {
    return (uint8_t *)block + MX_GC_BLOCK_HEADER_LINES * MX_GC_LINE_SIZE;
}

size_t mx_gc_line_of(mx_gc_block_t *block, void *ptr) {
    return ((uint8_t *)ptr - (uint8_t *)block) / MX_GC_LINE_SIZE;
}

#if MX_JIT_SUPPORTED

bool mx_gc_slab_is_huge(size_t index) {
    return index >= MX_GC_HUGE_AFTER;
}

uint8_t *mx_gc_map_huge(size_t bytes) {
    size_t slab = MX_GC_SLAB_BYTES;
    uint8_t *raw = mmap(NULL, bytes + slab, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    while (raw == MAP_FAILED && mx_mem_yield()) {
        raw = mmap(NULL, bytes + slab, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    }
    if (raw == MAP_FAILED) {
        mx_mem_exhausted();
    }
    uintptr_t aligned = ((uintptr_t)raw + (slab - 1)) & ~(uintptr_t)(slab - 1);
    size_t head = aligned - (uintptr_t)raw;
    if (head != 0) {
        munmap(raw, head);
    }
    if (head != slab) {
        munmap((uint8_t *)aligned + bytes, slab - head);
    }
    madvise((void *)aligned, bytes, MADV_HUGEPAGE);
    return (uint8_t *)aligned;
}

uint8_t *mx_gc_remap_huge(uint8_t *ptr, size_t old_bytes, size_t bytes) {
    if (mremap(ptr, old_bytes, bytes, 0) != MAP_FAILED) {
        return ptr;
    } else {
        uint8_t *to = mx_gc_map_huge(bytes);
        while (mremap(ptr, old_bytes, bytes, MREMAP_MAYMOVE | MREMAP_FIXED, to) == MAP_FAILED) {
            if (!mx_mem_yield()) {
                mx_mem_exhausted();
            }
        }
        return to;
    }
}

void mx_gc_unmap_huge(uint8_t *ptr, size_t bytes) {
    munmap(ptr, bytes);
}

void mx_gc_advise_huge(void *ptr, size_t bytes) {
    if (bytes >= MX_GC_HUGE_MIN) {
        uintptr_t mask = MX_GC_SLAB_BYTES - 1;
        uintptr_t from = ((uintptr_t)ptr + mask) & ~mask;
        uintptr_t to = ((uintptr_t)ptr + bytes) & ~mask;
        if (to > from) {
            madvise((void *)from, to - from, MADV_HUGEPAGE);
        }
    }
}

#else

void mx_gc_advise_huge(void *ptr, size_t bytes) {
}

bool mx_gc_slab_is_huge(size_t index) {
    return false;
}

uint8_t *mx_gc_map_huge(size_t bytes) {
    return mx_mem_calloc(bytes);
}

uint8_t *mx_gc_remap_huge(uint8_t *ptr, size_t old_bytes, size_t bytes) {
    return mx_mem_realloc(ptr, bytes);
}

void mx_gc_unmap_huge(uint8_t *ptr, size_t bytes) {
    mx_mem_free(ptr);
}

#endif

size_t mx_gc_huge_bytes(size_t bytes) {
    return (bytes + MX_GC_SLAB_BYTES - 1) & ~(MX_GC_SLAB_BYTES - 1);
}

mx_gc_block_t *mx_gc_map_aligned_block(mx_gc_t *gc) {
    size_t bs = MX_GC_BLOCK_SIZE;
    if (gc->slabs.cursor == NULL || gc->slabs.cursor + bs > gc->slabs.end) {
        size_t slab = MX_GC_SLAB_BYTES;
        uint8_t *raw;
        uintptr_t aligned;
        if (mx_gc_slab_is_huge(gc->slabs.len)) {
            raw = mx_gc_map_huge(slab);
            aligned = (uintptr_t)raw;
        } else {
            raw = mx_mem_calloc(slab + bs + sizeof(void *));
            uintptr_t at = (uintptr_t)raw + sizeof(void *);
            aligned = (at + (bs - 1)) & ~(uintptr_t)(bs - 1);
        }
        if (gc->slabs.len >= gc->slabs.cap) {
            gc->slabs.cap = (gc->slabs.len + 1) * 2;
            gc->slabs.ptr = mx_mem_realloc(gc->slabs.ptr, sizeof(void *) * gc->slabs.cap);
        }
        gc->slabs.ptr[gc->slabs.len] = raw;
        gc->slabs.len += 1;
        gc->slabs.cursor = (uint8_t *)aligned;
        gc->slabs.end = (uint8_t *)aligned + slab;
    }
    mx_gc_block_t *block = (mx_gc_block_t *)gc->slabs.cursor;
    gc->slabs.cursor += bs;
    return block;
}

mx_gc_block_t *mx_gc_new_block(mx_gc_t *gc) {
    mx_gc_block_t *block;
    if (gc->blocks.free != NULL) {
        block = gc->blocks.free;
        gc->blocks.free = block->next;
    } else {
        block = mx_gc_map_aligned_block(gc);
    }
    *block = (mx_gc_block_t) {
        .magic = MX_GC_BLOCK_MAGIC,
        .next = gc->blocks.live,
        .has_young = true,
    };
    gc->blocks.live = block;
    gc->blocks.count += 1;
    if (gc->blocks.count > gc->stats.peak_blocks) {
        gc->stats.peak_blocks = gc->blocks.count;
    }
    if (!gc->block_index.is_dirty && gc->block_index.len != 0 && gc->block_index.len >= gc->blocks.count * 2) {
        size_t mask = gc->block_index.len - 1;
        size_t i = mx_gc_block_index_slot(gc, (uintptr_t)block);
        while (gc->block_index.ptr[i] != 0) {
            i = (i + 1) & mask;
        }
        gc->block_index.ptr[i] = (uintptr_t)block;
    } else {
        gc->block_index.is_dirty = true;
    }
    return block;
}

bool mx_gc_next_hole_in_block(mx_gc_t *gc, mx_gc_block_t *block, size_t from_line) {
    size_t first;
    if (from_line < MX_GC_BLOCK_HEADER_LINES) {
        first = MX_GC_BLOCK_HEADER_LINES;
    } else {
        first = from_line;
    }
    for (size_t i = first; i < MX_GC_LINES_PER_BLOCK; i++) {
        if (block->line_mark[i] == 0) {
            size_t end = i + 1;
            while (end < MX_GC_LINES_PER_BLOCK && block->line_mark[end] == 0) {
                end += 1;
            }
            block->has_young = true;
            gc->small = (mx_gc_bump_t) {
                .cursor = (uint8_t *)block + i * MX_GC_LINE_SIZE,
                .limit = (uint8_t *)block + end * MX_GC_LINE_SIZE,
                .block = block,
            };
            return true;
        }
    }
    return false;
}

void mx_gc_find_hole(mx_gc_t *gc) {
    bool found;
    if (gc->small.block != NULL && gc->small.limit != NULL) {
        found = mx_gc_next_hole_in_block(gc, gc->small.block, mx_gc_line_of(gc->small.block, gc->small.limit));
    } else {
        found = false;
    }
    while (!found && gc->blocks.recycle != NULL) {
        mx_gc_block_t *block = gc->blocks.recycle;
        gc->blocks.recycle = block->recycle_next;
        found = mx_gc_next_hole_in_block(gc, block, MX_GC_BLOCK_HEADER_LINES);
    }
    if (!found) {
        mx_gc_block_t *block = mx_gc_new_block(gc);
        gc->small = (mx_gc_bump_t) {
            .cursor = mx_gc_block_data(block),
            .limit = (uint8_t *)block + MX_GC_BLOCK_SIZE,
            .block = block,
        };
    }
}

void mx_gc_note_alloc(mx_t *vm, size_t bytes) {
    mx_gc_t *gc = vm->gc;
    gc->cycle.bytes_since_gc += bytes;
#if MX_GC_STRESS
    vm->is_gc_pending = true;
    vm->interrupt = 1;
#else
    if (gc->cycle.bytes_since_gc >= gc->cycle.threshold) {
        vm->is_gc_pending = true;
        vm->interrupt = 1;
    }
#endif
}

void *mx_gc_alloc_large(mx_t *vm, size_t size) {
    mx_gc_t *gc = vm->gc;
    size_t header = MX_GC_LARGE_HEADER;
    size_t total = header + size;
    mx_gc_large_t *lg = mx_mem_calloc(total);
    *lg = (mx_gc_large_t) {
        .next = gc->larges.list,
        .size = total,
    };
    gc->larges.list = lg;
    gc->larges.index.is_dirty = true;
    gc->larges.bytes += total;
    void *payload = (uint8_t *)lg + header;
    mx_gc_note_alloc(vm, total);
    return payload;
}

mx_gc_large_t *mx_gc_large_of(void *payload) {
    size_t header = MX_GC_LARGE_HEADER;
    return (mx_gc_large_t *)((uint8_t *)payload - header);
}

void *mx_gc_alloc_slow(mx_t *vm, size_t size) {
    mx_gc_t *gc = vm->gc;
    if (size > MX_GC_MEDIUM_MAX) {
        return mx_gc_alloc_large(vm, size);
    } else if (size > MX_GC_SMALL_MAX) {
        while (gc->overflow.cursor == NULL || gc->overflow.cursor + size > gc->overflow.limit) {
            mx_gc_block_t *block = mx_gc_new_block(gc);
            gc->overflow = (mx_gc_bump_t) {
                .cursor = mx_gc_block_data(block),
                .limit = (uint8_t *)block + MX_GC_BLOCK_SIZE,
                .block = block,
            };
        }
        void *ret = gc->overflow.cursor;
        gc->overflow.cursor += size;
        mx_gc_obj_start_set(gc->overflow.block, ret);
        mx_gc_head_clear_flags(ret);
        mx_gc_note_alloc(vm, size);
        return ret;
    } else {
        while (gc->small.cursor == NULL || gc->small.cursor + size > gc->small.limit) {
            mx_gc_find_hole(gc);
        }
        void *ret = gc->small.cursor;
        gc->small.cursor += size;
        mx_gc_obj_start_set(gc->small.block, ret);
        mx_gc_head_clear_flags(ret);
        mx_gc_note_alloc(vm, size);
        return ret;
    }
}

void mx_gc_note_bytes(mx_t *vm, size_t bytes) {
    mx_gc_t *gc = vm->gc;
    gc->cycle.bytes_since_gc += bytes;
    if (gc->cycle.bytes_since_gc >= gc->cycle.threshold) {
        vm->is_gc_pending = true;
        vm->interrupt = 1;
    }
}

void mx_gc_note_pressure(mx_t *vm, size_t bytes) {
    vm->gc->cycle.pressure_since_gc += bytes;
    mx_gc_note_bytes(vm, bytes);
}

void mx_gc_note_final(mx_t *vm, mx_obj_head_t *head) {
    if (!head->is_final && mx_gc_block_owned(vm->gc, head)) {
        mx_gc_note_final_owned(head);
    } else {
        head->is_final = true;
    }
}

void mx_gc_note_final_owned(mx_obj_head_t *head) {
    if (!head->is_final) {
        head->is_final = true;
        mx_gc_block_t *b = (mx_gc_block_t *)((uintptr_t)head & ~(MX_GC_BLOCK_SIZE - 1));
        b->final_count += 1;
        mx_gc_final_line_set(b, head);
    }
}

void mx_gc_final_line_set(mx_gc_block_t *b, void *ptr) {
    size_t line = mx_gc_line_of(b, ptr);
    b->final_lines[line >> 3] |= (uint8_t)(1u << (line & 7));
}

void mx_gc_note_thread(mx_t *vm, mx_thread_t *th) {
    mx_gc_t *gc = vm->gc;
    if (gc->threads.len >= gc->threads.cap) {
        gc->threads.cap = gc->threads.cap * 2 + 8;
        gc->threads.ptr = mx_mem_realloc(gc->threads.ptr, sizeof(mx_thread_t *) * gc->threads.cap);
    }
    gc->threads.ptr[gc->threads.len] = th;
    gc->threads.len += 1;
}

bool mx_gc_is_heap(mx_gc_t *gc, void *ptr) {
    return mx_gc_block_owned(gc, ptr) || mx_gc_large_owns(gc, ptr);
}

void mx_gc_dirty_block(mx_gc_t *gc, mx_gc_block_t *b) {
    if (!b->is_dirty) {
        b->is_dirty = true;
        if (gc->dirty.len >= gc->dirty.cap) {
            gc->dirty.cap = (gc->dirty.len + 1) * 2;
            gc->dirty.ptr = mx_mem_realloc(gc->dirty.ptr, sizeof(void *) * gc->dirty.cap);
        }
        gc->dirty.ptr[gc->dirty.len] = b;
        gc->dirty.len += 1;
    }
}

void mx_gc_card_set(mx_gc_block_t *b, void *ptr) {
    size_t line = mx_gc_line_of(b, ptr);
    b->card[line >> 3] |= (uint8_t)(1u << (line & 7));
}

bool mx_gc_card_test(const uint8_t *cards, mx_gc_block_t *b, void *ptr) {
    size_t line = mx_gc_line_of(b, ptr);
    return (cards[line >> 3] & (1u << (line & 7))) != 0;
}

void mx_gc_write_barrier_slow(mx_t *vm, void *container) {
    mx_gc_t *gc = vm->gc;
    mx_obj_head_t *ch = container;
    if (ch->is_black) {
        ch->is_black = false;
        if (gc->is_marking && ch->mark == gc->mark_value) {
            mx_gc_gray_put(&gc->gray_again, ch);
        }
    }
    if (ch->is_old) {
        uintptr_t base = (uintptr_t)container & ~(MX_GC_BLOCK_SIZE - 1);
        if (base == gc->dirty.last_base) {
            mx_gc_card_set((mx_gc_block_t *)base, container);
        } else if (mx_gc_block_owned(gc, container)) {
            mx_gc_card_set((mx_gc_block_t *)base, container);
            mx_gc_dirty_block(gc, (mx_gc_block_t *)base);
            gc->dirty.last_base = base;
        }
    }
}

mx_gc_pool_class_t mx_gc_pool_class_of(size_t bytes) {
    if (bytes <= ((size_t)1 << MX_GC_POOL_MIN_SHIFT)) {
        return 0;
    } else {
        uint32_t top = 63 - (uint32_t)__builtin_clzll((uint64_t)(bytes - 1));
        uint32_t cls = (top - MX_GC_POOL_MIN_SHIFT) * 2 + 1;
        if (bytes > ((size_t)3 << (top - 1))) {
            cls += 1;
        }
        if (cls >= MX_GC_POOL_CLASSES) {
            return MX_GC_POOL_CLASSES;
        } else {
            return (mx_gc_pool_class_t)cls;
        }
    }
}

size_t mx_gc_pool_class_bytes(mx_gc_pool_class_t cls) {
    if (cls % 2 == 0) {
        return ((size_t)1 << MX_GC_POOL_MIN_SHIFT) << (cls / 2);
    } else {
        return ((size_t)3 << (MX_GC_POOL_MIN_SHIFT - 1)) << (cls / 2);
    }
}

uint8_t *mx_gc_pool_slab_new(mx_gc_t *gc) {
    mx_gc_pool_t *pool = &gc->pool;
    uint8_t *slab;
    if (pool->nslabs < MX_GC_POOL_HUGE_AFTER) {
        slab = mx_mem_alloc(MX_GC_POOL_SLAB_BYTES);
        *(void **)slab = pool->slabs;
        pool->slabs = slab;
    } else {
        if (pool->chunks.cursor == NULL || pool->chunks.cursor + MX_GC_POOL_SLAB_BYTES > pool->chunks.end) {
            uint8_t *raw = mx_gc_map_huge(MX_GC_SLAB_BYTES);
            if (pool->chunks.len >= pool->chunks.cap) {
                pool->chunks.cap = pool->chunks.cap * 2 + 8;
                pool->chunks.ptr = mx_mem_realloc(pool->chunks.ptr, sizeof(void *) * pool->chunks.cap);
            }
            pool->chunks.ptr[pool->chunks.len] = raw;
            pool->chunks.len += 1;
            pool->chunks.cursor = raw;
            pool->chunks.end = raw + MX_GC_SLAB_BYTES;
        }
        slab = pool->chunks.cursor;
        pool->chunks.cursor += MX_GC_POOL_SLAB_BYTES;
    }
    pool->nslabs += 1;
    return slab;
}

void *mx_gc_pool_slab_take(mx_gc_t *gc, mx_gc_pool_class_t cls) {
    size_t chunk = mx_gc_pool_class_bytes(cls);
    if (gc->pool.bump[cls] == NULL || gc->pool.bump[cls] + chunk > gc->pool.bump_end[cls]) {
        uint8_t *slab = mx_gc_pool_slab_new(gc);
        gc->pool.bump[cls] = slab + MX_GC_POOL_SLAB_HEADER;
        gc->pool.bump_end[cls] = slab + MX_GC_POOL_SLAB_BYTES;
    }
    void *ret = gc->pool.bump[cls];
    gc->pool.bump[cls] += chunk;
    return ret;
}

size_t mx_gc_pool_want(size_t bytes) {
    mx_gc_pool_class_t cls = mx_gc_pool_class_of(bytes);
    if (cls == MX_GC_POOL_CLASSES) {
        return bytes;
    } else {
        return mx_gc_pool_class_bytes(cls);
    }
}

void mx_gc_pool_drop(void *ptr, size_t bytes) {
    size_t want = mx_gc_pool_want(bytes);
    if (want >= MX_GC_HUGE_MIN) {
        mx_gc_unmap_huge(ptr, mx_gc_huge_bytes(want));
    } else {
        mx_mem_free(ptr);
    }
}

void *mx_gc_pool_alloc(mx_t *vm, size_t bytes) {
    mx_gc_t *gc = vm->gc;
    gc->pool.bytes += bytes;
    mx_gc_pool_class_t cls = mx_gc_pool_class_of(bytes);
    size_t want = mx_gc_pool_want(bytes);
    if (want >= MX_GC_HUGE_MIN) {
        return mx_gc_map_huge(mx_gc_huge_bytes(want));
    } else if (cls >= MX_GC_POOL_SLAB_CLASSES) {
        return mx_mem_alloc(want);
    } else if (gc->pool.free[cls] != NULL) {
        void *ret = gc->pool.free[cls];
        gc->pool.free[cls] = *(void **)ret;
        return ret;
    } else {
        return mx_gc_pool_slab_take(gc, cls);
    }
}

void *mx_gc_pool_realloc(mx_t *vm, void *ptr, size_t old_bytes, size_t bytes) {
    mx_gc_t *gc = vm->gc;
    size_t old_want = mx_gc_pool_want(old_bytes);
    size_t want = mx_gc_pool_want(bytes);
    bool old_is_slab = mx_gc_pool_class_of(old_bytes) < MX_GC_POOL_SLAB_CLASSES;
    bool is_slab = mx_gc_pool_class_of(bytes) < MX_GC_POOL_SLAB_CLASSES;
    bool is_moved = (old_want >= MX_GC_HUGE_MIN) != (want >= MX_GC_HUGE_MIN);
    if (ptr == NULL || old_is_slab || is_slab || is_moved) {
        void *ret = mx_gc_pool_alloc(vm, bytes);
        if (ptr != NULL) {
            memcpy(ret, ptr, old_bytes);
            mx_gc_pool_free(vm, ptr, old_bytes);
        }
        return ret;
    } else {
        gc->pool.bytes = gc->pool.bytes - old_bytes + bytes;
        if (old_want == want) {
            return ptr;
        } else if (want >= MX_GC_HUGE_MIN) {
            return mx_gc_remap_huge(ptr, mx_gc_huge_bytes(old_want), mx_gc_huge_bytes(want));
        } else {
            return mx_mem_realloc(ptr, want);
        }
    }
}

void mx_gc_pool_free(mx_t *vm, void *ptr, size_t bytes) {
    mx_gc_t *gc = vm->gc;
    if (ptr != NULL) {
        gc->pool.bytes -= bytes;
        mx_gc_pool_class_t cls = mx_gc_pool_class_of(bytes);
        if (cls >= MX_GC_POOL_SLAB_CLASSES) {
            mx_gc_pool_drop(ptr, bytes);
        } else {
            *(void **)ptr = gc->pool.free[cls];
            gc->pool.free[cls] = ptr;
        }
    }
}

size_t mx_gc_bytes(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    return gc->cycle.live_bytes + gc->cycle.bytes_since_gc - gc->cycle.pressure_since_gc + gc->pool.bytes;
}

size_t mx_gc_budget(const mx_gc_t *gc, size_t live_bytes) {
    size_t budget;
    if (gc->is_generational) {
        size_t want = live_bytes * 2 + gc->pool.bytes / 4;
        size_t nursery;
        if (want < MX_GC_NURSERY_MIN) {
            nursery = MX_GC_NURSERY_MIN;
        } else if (want > MX_GC_NURSERY) {
            nursery = MX_GC_NURSERY;
        } else {
            nursery = want;
        }
        budget = (live_bytes + nursery + gc->cycle.old_live_after_major / 16) / 20 * gc->params[MX_GC_PARAM_MINORMUL];
    } else {
        budget = mx_gc_pause_budget(gc, live_bytes);
    }
    if (budget < MX_GC_NURSERY_MIN) {
        return MX_GC_NURSERY_MIN;
    } else {
        return budget;
    }
}

size_t mx_gc_pause_budget(const mx_gc_t *gc, size_t live_bytes) {
    if (gc->params[MX_GC_PARAM_PAUSE] > 100) {
        return live_bytes / 100 * (gc->params[MX_GC_PARAM_PAUSE] - 100);
    } else {
        return 0;
    }
}

bool mx_gc_step(mx_t *vm, size_t kilobytes) {
    mx_gc_t *gc = vm->gc;
    gc->cycle.bytes_since_gc += kilobytes * 1024;
    gc->cycle.pressure_since_gc += kilobytes * 1024;
    if (gc->is_generational && (kilobytes == 0 || mx_gc_over_budget(gc))) {
        mx_gc_collect(vm);
        return false;
    } else if (gc->is_generational) {
        return false;
    } else {
        if (!gc->is_marking) {
            mx_gc_mark_start(vm);
        }
        size_t budget;
        if (kilobytes == 0) {
            budget = mx_gc_step_budget(gc);
        } else {
            budget = kilobytes * 1024;
        }
        if (mx_gc_mark_step(gc, budget)) {
            mx_gc_mark_atomic(vm);
            return true;
        } else {
            return false;
        }
    }
}

size_t mx_gc_large_index_slot(mx_gc_t *gc, uintptr_t payload) {
    return mx_vm_hash_slot(payload >> 4, gc->larges.index.len);
}

void mx_gc_large_index_rebuild(mx_gc_t *gc) {
    size_t header = MX_GC_LARGE_HEADER;
    size_t n = 0;
    for (mx_gc_large_t *lg = gc->larges.list; lg != NULL; lg = lg->next) {
        n += 1;
    }
    size_t cap = 64;
    while (cap < n * 2) {
        cap *= 2;
    }
    if (cap > gc->larges.index.cap) {
        gc->larges.index.cap = cap;
        gc->larges.index.ptr = mx_mem_realloc(gc->larges.index.ptr, sizeof(uintptr_t) * gc->larges.index.cap);
    }
    gc->larges.index.len = cap;
    memset(gc->larges.index.ptr, 0, sizeof(uintptr_t) * cap);
    for (mx_gc_large_t *lg = gc->larges.list; lg != NULL; lg = lg->next) {
        uintptr_t payload = (uintptr_t)((uint8_t *)lg + header);
        size_t i = mx_gc_large_index_slot(gc, payload);
        while (gc->larges.index.ptr[i] != 0) {
            i = (i + 1) & (cap - 1);
        }
        gc->larges.index.ptr[i] = payload;
    }
    gc->larges.index.is_dirty = false;
}

bool mx_gc_large_owns(mx_gc_t *gc, void *ptr) {
    if (gc->larges.index.is_dirty || gc->larges.index.len == 0) {
        mx_gc_large_index_rebuild(gc);
    }
    uintptr_t want = (uintptr_t)ptr;
    size_t mask = gc->larges.index.len - 1;
    size_t i = mx_gc_large_index_slot(gc, want);
    while (gc->larges.index.ptr[i] != 0 && gc->larges.index.ptr[i] != want) {
        i = (i + 1) & mask;
    }
    return gc->larges.index.ptr[i] == want;
}

size_t mx_gc_obj_size(mx_t *vm, mx_obj_head_t *head) {
    if (head->kind >= MX_KIND_FIRST_DATA && head->is_container && ((mx_obj_table_t *)head)->hcap != 0) {
        return mx_table_snug_bytes(((mx_obj_table_t *)head)->hcap - 1) + sizeof(mx_obj_t) * ((mx_obj_table_t *)head)->icap;
    } else if (head->kind >= MX_KIND_FIRST_DATA && head->is_container) {
        return mx_table_bytes(((mx_obj_table_t *)head)->icap);
    } else if (head->kind == MX_KIND_STRING) {
        mx_str_t *buf = (mx_str_t *)head;
        if (buf->is_tail) {
            return mx_str_tail_bytes(buf->len);
        } else {
            return sizeof(mx_str_t);
        }
    } else if (head->kind == MX_KIND_CLOSURE) {
        mx_obj_closure_t *c = (mx_obj_closure_t *)head;
        return sizeof(mx_obj_closure_t) + sizeof(mx_obj_upval_t *) * c->len;
    } else if (head->kind == MX_KIND_ERROR) {
        return sizeof(mx_error_t);
    } else if (head->kind == vm->kinds.cfn) {
        mx_obj_cfn_t *f = (mx_obj_cfn_t *)head;
        return sizeof(mx_obj_cfn_t) + sizeof(mx_obj_t) * f->len;
    } else if (head->kind == vm->kinds.upval) {
        return sizeof(mx_obj_upval_t);
    } else if (head->kind == vm->kinds.thread) {
        return sizeof(mx_thread_t);
    } else {
        return 0;
    }
}

size_t mx_gc_obj_payload_size(mx_obj_head_t *head) {
    if (head->kind == MX_KIND_STRING) {
        mx_str_t *buf = (mx_str_t *)head;
        if (buf->is_rope || buf->is_sso || buf->is_tail) {
            return 0;
        } else {
            return buf->cap;
        }
    } else if (head->kind >= MX_KIND_FIRST_DATA && head->is_container) {
        mx_obj_table_t *table = (mx_obj_table_t *)head;
        size_t bytes = 0;
        if (table->entries != NULL && table->entries != mx_table_own_entries(table)) {
            bytes += mx_table_hash_cap(table) * sizeof(mx_table_entry_t);
        }
        if (table->slots != NULL && table->slots != table->inline_array) {
            bytes += table->array_cap * mx_table_width(table->akind);
        }
        return bytes;
    } else {
        return 0;
    }
}

void *mx_gc_forward_get(mx_obj_head_t *head) {
    return *(void **)((uint8_t *)head + 8);
}

void mx_gc_forward_set(mx_obj_head_t *head, void *to) {
    *(void **)((uint8_t *)head + 8) = to;
}

void *mx_gc_evac_alloc(mx_gc_t *gc, size_t size) {
    while (gc->evac.cursor == NULL || gc->evac.cursor + size > gc->evac.limit) {
        mx_gc_block_t *block = mx_gc_new_block(gc);
        gc->evac = (mx_gc_bump_t) {
            .cursor = mx_gc_block_data(block),
            .limit = (uint8_t *)block + MX_GC_BLOCK_SIZE,
            .block = block,
        };
    }
    void *ret = gc->evac.cursor;
    gc->evac.cursor += size;
    mx_gc_obj_start_set(gc->evac.block, ret);
    gc->evac_bytes += size;
    return ret;
}

size_t mx_gc_ident_key_slot(const mx_gc_t *gc, uintptr_t p) {
    return mx_vm_hash_slot(p >> 4, gc->ident_keys.cap);
}

bool mx_gc_ident_key_has(const mx_gc_t *gc, void *obj) {
    if (gc->ident_keys.len == 0) {
        return false;
    } else {
        size_t i = mx_gc_ident_key_slot(gc, (uintptr_t)obj);
        while (gc->ident_keys.ptr[i] != 0 && gc->ident_keys.ptr[i] != (uintptr_t)obj) {
            i = (i + 1) & (gc->ident_keys.cap - 1);
        }
        return gc->ident_keys.ptr[i] != 0;
    }
}

void mx_gc_note_ident_key(mx_t *vm, void *obj) {
    mx_gc_t *gc = vm->gc;
    if ((uintptr_t)obj != gc->ident_keys.last) {
        gc->ident_keys.last = (uintptr_t)obj;
        if (gc->ident_keys.len * 2 >= gc->ident_keys.cap) {
            size_t ocap = gc->ident_keys.cap;
            uintptr_t *old = gc->ident_keys.ptr;
            if (ocap == 0) {
                gc->ident_keys.cap = MX_GC_IDENT_KEYS_INITIAL;
            } else {
                gc->ident_keys.cap = ocap * 2;
            }
            gc->ident_keys.ptr = mx_mem_calloc(sizeof(uintptr_t) * gc->ident_keys.cap);
            gc->ident_keys.len = 0;
            for (size_t i = 0; i < ocap; i++) {
                if (old[i] != 0) {
                    size_t at = mx_gc_ident_key_slot(gc, old[i]);
                    while (gc->ident_keys.ptr[at] != 0) {
                        at = (at + 1) & (gc->ident_keys.cap - 1);
                    }
                    gc->ident_keys.ptr[at] = old[i];
                    gc->ident_keys.len += 1;
                }
            }
            mx_mem_free(old);
        }
        size_t i = mx_gc_ident_key_slot(gc, (uintptr_t)obj);
        bool present = false;
        while (gc->ident_keys.ptr[i] != 0 && !present) {
            present = gc->ident_keys.ptr[i] == (uintptr_t)obj;
            if (!present) {
                i = (i + 1) & (gc->ident_keys.cap - 1);
            }
        }
        if (!present) {
            gc->ident_keys.ptr[i] = (uintptr_t)obj;
            gc->ident_keys.len += 1;
        }
    }
}

void *mx_gc_address(mx_t *vm, mx_obj_t v) {
    void *ptr = mx_ref_obj(v.val.ref);
    if (v.kind == vm->kinds.udata) {
        return mx_table_udata(ptr) + 1;
    } else {
        if (v.kind == MX_KIND_CLOSURE || v.kind >= MX_KIND_FIRST_DATA) {
            mx_gc_note_ident_key(vm, ptr);
        }
        return ptr;
    }
}

void mx_gc_ident_keys_prune(mx_gc_t *gc) {
    if (gc->ident_keys.len != 0) {
        size_t cap = gc->ident_keys.cap;
        uintptr_t *old = gc->ident_keys.ptr;
        gc->ident_keys.ptr = mx_mem_calloc(sizeof(uintptr_t) * cap);
        gc->ident_keys.len = 0;
        gc->ident_keys.last = 0;
        for (size_t i = 0; i < cap; i++) {
            mx_obj_head_t *head = (mx_obj_head_t *)old[i];
            if (head != NULL && mx_gc_block_owned(gc, head) && head->mark == gc->mark_value) {
                size_t at = mx_gc_ident_key_slot(gc, old[i]);
                while (gc->ident_keys.ptr[at] != 0) {
                    at = (at + 1) & (cap - 1);
                }
                gc->ident_keys.ptr[at] = old[i];
                gc->ident_keys.len += 1;
            }
        }
        mx_mem_free(old);
    }
}

void *mx_gc_maybe_evacuate(mx_t *vm, mx_gc_t *gc, void *obj) {
    mx_obj_head_t *head = obj;
    mx_gc_block_t *block = (mx_gc_block_t *)((uintptr_t)obj & ~(MX_GC_BLOCK_SIZE - 1));
    if (!gc->is_evacuating || !mx_gc_block_owned(gc, obj)) {
        return obj;
    } else if (head->is_forwarded) {
        return mx_gc_forward_get(head);
    } else if (head->kind >= MX_KIND_FIRST_DATA && !head->is_container) {
        return obj;
    } else if (!block->is_evac || head->is_pinned || mx_gc_ident_key_has(gc, obj) || head->mark == gc->mark_value) {
        return obj;
    } else {
        size_t size = mx_gc_obj_size(vm, head);
        void *to = mx_gc_evac_alloc(gc, size);
        memcpy(to, obj, size);
        if (head->is_final) {
            gc->evac.block->final_count += 1;
            mx_gc_final_line_set(gc->evac.block, to);
            block->final_count -= 1;
        }
        if (head->kind >= MX_KIND_FIRST_DATA && head->is_container) {
            mx_obj_table_t *from_table = obj;
            mx_obj_table_t *to_table = to;
            if (from_table->slots == from_table->inline_array) {
                to_table->slots = to_table->inline_array;
            }
            if (from_table->entries == mx_table_own_entries(from_table)) {
                to_table->entries = mx_table_own_entries(to_table);
            }
        }
        head->is_forwarded = true;
        mx_gc_forward_set(head, to);
        mx_gc_mark_lines_block(block, obj, size, gc->mark_value);
        return to;
    }
}

void mx_gc_promote_block(mx_gc_t *gc, mx_obj_head_t *head, mx_gc_block_t *block) {
    if (head->is_old) {
        if (!gc->is_minor && block != NULL) {
            block->is_old = true;
        }
    } else if (head->age < MX_GC_TENURE_AGE) {
        head->age += 1;
    } else if (gc->is_generational) {
        head->is_old = true;
        if (block != NULL) {
            block->is_old = true;
        }
        if (block != NULL && gc->is_minor) {
            mx_gc_card_set(block, head);
            mx_gc_dirty_block(gc, block);
        }
        gc->cycle.promoted_bytes += mx_gc_obj_size(gc->vm, head) + mx_gc_obj_payload_size(head);
    }
}

void mx_gc_gray_push(mx_gc_t *gc, mx_obj_head_t *head) {
    mx_gc_gray_put(&gc->gray, head);
}

void mx_gc_gray_put(mx_gc_gray_t *gray, mx_obj_head_t *head) {
    if (gray->len >= gray->cap) {
        gray->cap = (gray->len + 1) * 2;
        gray->ptr = mx_mem_realloc(gray->ptr, sizeof(mx_obj_head_t *) * gray->cap);
    }
    gray->ptr[gray->len] = head;
    gray->len += 1;
}

void mx_gc_pin(mx_gc_t *gc, mx_obj_head_t *head) {
    if (!head->is_pinned) {
        head->is_pinned = true;
        if (gc->pinned.len >= gc->pinned.cap) {
            gc->pinned.cap = (gc->pinned.len + 1) * 2;
            gc->pinned.ptr = mx_mem_realloc(gc->pinned.ptr, sizeof(mx_obj_head_t *) * gc->pinned.cap);
        }
        gc->pinned.ptr[gc->pinned.len] = head;
        gc->pinned.len += 1;
    }
}

void mx_gc_mark_obj(mx_gc_t *gc, mx_obj_head_t *head) {
    bool is_seen = head->mark == gc->mark_value;
    head->mark = gc->mark_value;
    if (!is_seen && !(gc->is_minor && head->is_old)) {
        size_t size = mx_gc_obj_size(gc->vm, head);
        mx_gc_block_t *block;
        if (mx_gc_block_owned(gc, head)) {
            block = (mx_gc_block_t *)((uintptr_t)head & ~(MX_GC_BLOCK_SIZE - 1));
#if MX_GC_VERIFY
            if (!mx_gc_obj_start_test(block, head)) {
                fprintf(stderr, "gc: marking %p kind=%u which is not an object start, collection=%zu\n", (void *)head, head->kind, gc->stats.collections);
                gc->stats.verify_failures += 1;
            }
#endif
        } else if (mx_gc_large_owns(gc, head)) {
            mx_gc_large_of(head)->mark = gc->mark_value;
            block = NULL;
        } else {
            block = NULL;
        }
        if (head->kind == MX_KIND_STRING) {
            if (block != NULL) {
                if (head->is_old) {
                    block->is_old = true;
                } else if (head->age < MX_GC_TENURE_AGE) {
                    head->age += 1;
                } else if (gc->is_generational && !((mx_str_t *)head)->is_rope) {
                    head->is_old = true;
                    block->is_old = true;
                    gc->cycle.promoted_bytes += size + mx_gc_obj_payload_size(head);
                }
            }
            if (((mx_str_t *)head)->is_rope) {
                mx_gc_gray_push(gc, head);
            }
        } else {
            mx_gc_promote_block(gc, head, block);
            mx_gc_gray_push(gc, head);
        }
        if (block != NULL && head->is_old) {
            mx_gc_mark_lines_block(block, head, size, MX_GC_MARK_OLD);
        } else if (block != NULL) {
            block->has_young = true;
            mx_gc_mark_lines_block(block, head, size, gc->mark_value);
        }
    }
}

void mx_gc_drain(mx_gc_t *gc) {
    if (!gc->is_tracing) {
        gc->is_tracing = true;
        while (gc->gray.len > 0) {
            gc->gray.len -= 1;
            mx_gc_scan_gray(gc, gc->gray.ptr[gc->gray.len]);
        }
        gc->is_tracing = false;
    }
}

void mx_gc_scan_gray(mx_gc_t *gc, mx_obj_head_t *head) {
    if (gc->is_minor || !head->is_old || !mx_gc_block_owned(gc, head)) {
        mx_gc_scan_obj(gc, head, false);
    } else {
        gc->is_scanning_dirty = true;
        gc->has_found_young = false;
        mx_gc_scan_obj(gc, head, false);
        gc->is_scanning_dirty = false;
        if (gc->has_found_young) {
            mx_gc_block_t *block = (mx_gc_block_t *)((uintptr_t)head & ~(uintptr_t)(MX_GC_BLOCK_SIZE - 1));
            mx_gc_card_set(block, head);
            mx_gc_dirty_block(gc, block);
        }
    }
}

void *mx_gc_visit_obj(mx_gc_t *gc, mx_kind_t kind, void *ptr, bool is_old_scan) {
    if (ptr != NULL) {
        mx_obj_t slot = mx_obj_of_raw(kind, mx_val_ref(mx_ref_pin(ptr)));
        mx_obj_t moved = mx_gc_visit_slot(gc, slot, is_old_scan);
        return mx_ref_obj(moved.val.ref);
    } else {
        return NULL;
    }
}

mx_val_t mx_gc_stack_val(mx_gc_t *gc, mx_kind_t kind, mx_val_t val, bool is_pin) {
    if (!is_pin) {
        return mx_gc_mark_val(gc, kind, val);
    } else {
        mx_obj_head_t *head = mx_gc_heap_head(gc->vm, mx_obj_of_raw(kind, val));
        if (head != NULL) {
            mx_gc_pin(gc, head);
        }
        return val;
    }
}

void mx_gc_stack_objs(mx_gc_t *gc, mx_val_t *from, mx_val_t *to, bool is_pin) {
    for (mx_val_t *at = from; at + 1 < to; at += 2) {
        mx_obj_t *o = (mx_obj_t *)at;
        o->val = mx_gc_stack_val(gc, o->kind, o->val, is_pin);
    }
}

void mx_gc_scan_lua_frame(mx_gc_t *gc, mx_val_t *base, const mx_kind_t *kinds, uint32_t nkinds, const mx_version_t *rb, bool is_pin) {
    base[0] = mx_gc_stack_val(gc, MX_KIND_CLOSURE, base[0], is_pin);
    const mx_ir_func_t *func = ((mx_obj_closure_t *)mx_ref_obj(base[0].ref))->block->func;
    for (uint32_t r = 1; r < nkinds && r < func->nregs; r++) {
        mx_kind_t kind;
        if (mx_kind_is_cell(kinds[r])) {
            kind = (mx_kind_t)base[func->nregs + r].bits;
        } else {
            kind = kinds[r];
        }
        if (mx_gc_kind_is_ref(gc->vm, kind)) {
            base[r] = mx_gc_stack_val(gc, kind, base[r], is_pin);
        }
    }
    if (rb != NULL && func->is_vararg && rb->block->is_func && rb->start_at == 0) {
        uint32_t frame = mx_ir_func_frame(func);
        mx_val_t *spill = base + frame + 2;
        mx_gc_stack_objs(gc, spill, spill + 2 * base[frame].bits, is_pin);
    }
}

void mx_gc_scan_stack(mx_gc_t *gc, mx_thread_t *th, bool is_pin) {
    mx_val_t *slots = th->slots;
    uint32_t upper = th->top;
    uint32_t p = th->frame;
    const mx_kind_t *kinds = NULL;
    uint32_t nkinds = 0;
    const mx_version_t *rb = NULL;
    while (p != MX_THREAD_NONE && slots != NULL) {
        uintptr_t link = slots[p].bits;
        mx_link_tag_t tag = mx_link_tag(link);
        if (tag == MX_LINK_SAFEPOINT) {
            rb = (const mx_version_t *)slots[p + 1].bits;
            kinds = rb->kinds;
            nkinds = rb->nkinds;
        } else {
            if (mx_link_is_lua(tag)) {
#if MX_GC_VERIFY
                if (kinds == NULL) {
                    fprintf(stderr, "gc: Lua frame %u has no kinds, collection=%zu\n", p, gc->stats.collections);
                    gc->stats.verify_failures += 1;
                }
#endif
                mx_gc_scan_lua_frame(gc, slots + p + 2, kinds, nkinds, rb, is_pin);
                if (tag == MX_LINK_ENTRY) {
                    mx_gc_stack_objs(gc, slots + p - 2, slots + p, is_pin);
                }
            } else {
                mx_gc_stack_objs(gc, slots + p + 2, slots + upper, is_pin);
            }
            const mx_resume_t *rec = (const mx_resume_t *)slots[p + 1].bits;
            if (rec != NULL) {
                kinds = rec->kinds;
                nkinds = rec->nkinds;
            } else {
                kinds = NULL;
                nkinds = 0;
            }
            rb = NULL;
        }
        upper = p;
        p = mx_link_caller(link);
    }
    if (slots != NULL) {
        mx_gc_stack_objs(gc, slots, slots + upper, is_pin);
    }
    mx_gc_scan_kept(gc, th, is_pin);
}

void mx_gc_scan_kept(mx_gc_t *gc, mx_thread_t *th, bool is_pin) {
    uint32_t p = th->frame;
    uint32_t at = th->kept.len;
    while (at != 0) {
        mx_obj_t *tail = &th->kept.ptr[at - 1];
        mx_thread_varargs_t kept = mx_thread_varargs_at(th, at - 1);
        uint32_t frame = (uint32_t)tail->val.bits;
        while (p != MX_THREAD_NONE && p > frame) {
            p = mx_link_caller(th->slots[p].bits);
        }
        if (p != MX_THREAD_NONE && p == frame && mx_link_is_lua(mx_link_tag(th->slots[p].bits)) && ((const mx_obj_closure_t *)mx_ref_obj(th->slots[p + 2].ref))->block->func->keeps_varargs) {
            mx_gc_stack_objs(gc, (mx_val_t *)kept.vals, (mx_val_t *)tail, is_pin);
        } else {
            tail->val.bits |= MX_THREAD_NONE;
        }
        at -= kept.n + 1;
    }
}

void mx_gc_scan_obj(mx_gc_t *gc, mx_obj_head_t *head, bool is_old_scan) {
    mx_t *vm = gc->vm;
    if (head->kind == MX_KIND_STRING) {
        mx_str_t *buf = (mx_str_t *)head;
        if (buf->is_rope) {
            buf->rope.left = mx_gc_visit_obj(gc, MX_KIND_STRING, buf->rope.left, is_old_scan);
            buf->rope.right = mx_gc_visit_obj(gc, MX_KIND_STRING, buf->rope.right, is_old_scan);
        }
    } else if (head->kind == MX_KIND_CLOSURE) {
        mx_obj_closure_t *c = (mx_obj_closure_t *)head;
        mx_unit_t *unit = c->block->func->unit;
        unit->mark = gc->mark_value;
        if (head->is_old) {
            unit->old_mark = gc->mark_value;
            unit->has_old = true;
        }
        for (uint32_t i = 0; i < c->len; i++) {
            c->upvals[i] = mx_gc_visit_obj(gc, vm->kinds.upval, c->upvals[i], is_old_scan);
        }
    } else if (head->kind == MX_KIND_ERROR) {
        mx_error_t *e = (mx_error_t *)head;
        e->payload = mx_gc_mark_val(gc, e->payload_kind, e->payload);
    } else if (head->kind >= MX_KIND_FIRST_DATA && head->is_container) {
        mx_gc_scan_table(gc, (mx_obj_table_t *)head, is_old_scan);
    } else if (head->kind == vm->kinds.cfn) {
        mx_obj_cfn_t *c = (mx_obj_cfn_t *)head;
        for (uint32_t i = 0; i < c->len; i++) {
            c->values[i] = mx_gc_visit_slot(gc, c->values[i], is_old_scan);
        }
    } else if (head->kind == vm->kinds.upval) {
        mx_obj_upval_t *uv = (mx_obj_upval_t *)head;
        if (uv->thread != NULL) {
            uv->thread = mx_gc_visit_obj(gc, vm->kinds.thread, uv->thread, is_old_scan);
        } else {
            uv->val = mx_gc_visit_slot(gc, mx_upval_get(uv), is_old_scan).val;
        }
    } else if (head->kind == vm->kinds.thread) {
        mx_thread_t *th = (mx_thread_t *)head;
        mx_gc_scan_stack(gc, th, false);
        th->entry_fn = mx_gc_visit_slot(gc, th->entry_fn, is_old_scan);
        th->failure = mx_gc_visit_slot(gc, th->failure, is_old_scan);
        th->resumer = mx_gc_visit_obj(gc, vm->kinds.thread, th->resumer, is_old_scan);
        for (mx_obj_upval_t *uv = th->open; uv != NULL; uv = uv->next) {
            mx_gc_mark_obj(gc, &uv->head);
        }
    }
}

mx_val_t mx_gc_mark_val(mx_gc_t *gc, mx_kind_t kind, mx_val_t val) {
    return mx_gc_mark_slot(gc, mx_obj_of_raw(kind, val)).val;
}

mx_obj_t mx_gc_mark_slot_slow(mx_gc_t *gc, mx_obj_t slot) {
    mx_kind_t kind = slot.kind;
    void *ptr = mx_ref_obj(slot.val.ref);
    if (mx_gc_is_heap(gc, ptr)) {
        void *live;
        if (gc->is_evacuating && (kind == MX_KIND_CLOSURE || kind >= MX_KIND_FIRST_DATA)) {
            live = mx_gc_maybe_evacuate(gc->vm, gc, ptr);
        } else if (((mx_obj_head_t *)ptr)->is_forwarded) {
            live = mx_gc_forward_get(ptr);
        } else {
            live = ptr;
        }
        if (gc->is_scanning_dirty && !((mx_obj_head_t *)live)->is_old) {
            gc->has_found_young = true;
        }
        mx_gc_mark_obj(gc, live);
        mx_gc_drain(gc);
        if (live != ptr) {
            return mx_obj_of_raw(kind, mx_val_ref(mx_ref_pin(live)));
        } else {
            return slot;
        }
    } else {
        return slot;
    }
}

void mx_gc_add_root(mx_t *vm, mx_obj_t *slot) {
    mx_gc_t *gc = vm->gc;
    if (gc->roots.len >= gc->roots.cap) {
        gc->roots.cap = (gc->roots.len + 1) * 2;
        gc->roots.ptr = mx_mem_realloc(gc->roots.ptr, sizeof(mx_obj_t *) * gc->roots.cap);
    }
    gc->roots.ptr[gc->roots.len] = slot;
    gc->roots.len += 1;
}

void mx_gc_mark_holds(mx_gc_t *gc, mx_holds_t *holds) {
    for (uint32_t i = 0; i < holds->len; i++) {
        holds->ptr[i] = mx_gc_mark_slot(gc, holds->ptr[i]);
    }
}

void mx_gc_mark_rets(mx_gc_t *gc, mx_rets_t *rets) {
    for (uint32_t i = 0; i < rets->cap; i++) {
        if (i < rets->len) {
            rets->vals[i] = mx_gc_mark_slot(gc, rets->vals[i]);
        } else {
            rets->vals[i] = mx_obj_of_nil();
        }
    }
}

mx_obj_head_t *mx_gc_heap_head(mx_t *vm, mx_obj_t v) {
    void *ptr = mx_ref_obj(v.val.ref);
    if (mx_gc_kind_is_ref(vm, v.kind) && ptr != NULL && mx_gc_is_heap(vm->gc, ptr)) {
        return ptr;
    } else {
        return NULL;
    }
}

void mx_gc_pin_roots(mx_t *vm, mx_gc_t *gc, bool is_evac) {
    for (size_t t = 0; t < gc->threads.len && is_evac; t++) {
        mx_gc_scan_stack(gc, gc->threads.ptr[t], true);
    }
    uint32_t from;
    if (gc->is_minor) {
        from = gc->consts_old;
    } else {
        from = 0;
    }
    for (uint32_t i = from; i < vm->consts.len; i++) {
        mx_obj_head_t *head = mx_gc_heap_head(vm, vm->consts.ptr[i]);
        if (head != NULL) {
            mx_gc_pin(gc, head);
            mx_gc_mark_obj(gc, head);
        }
    }
    bool is_old_prefix = true;
    while (gc->consts_old < vm->consts.len && is_old_prefix) {
        mx_obj_head_t *head = mx_gc_heap_head(vm, vm->consts.ptr[gc->consts_old]);
        if (head != NULL && !head->is_old) {
            is_old_prefix = false;
        } else {
            gc->consts_old += 1;
        }
    }
}

void mx_gc_mark_threads(mx_t *vm, mx_gc_t *gc) {
    if (gc->is_minor) {
        for (size_t t = 0; t < gc->threads.len; t++) {
            mx_thread_t *th = gc->threads.ptr[t];
            if (th->head.is_old) {
                mx_gc_scan_obj(gc, &th->head, false);
            }
        }
    }
    mx_gc_mark_obj(gc, &vm->main->head);
    for (mx_thread_t *th = vm->thread; th != NULL; th = th->resumer) {
        mx_gc_mark_obj(gc, &th->head);
    }
    mx_gc_drain(gc);
}

void mx_gc_mark_precise_roots(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    for (size_t i = 0; i < gc->roots.len; i++) {
        *gc->roots.ptr[i] = mx_gc_mark_slot(gc, *gc->roots.ptr[i]);
    }
    if (gc->is_minor) {
        uint32_t w = 0;
        for (uint32_t i = 0; i < vm->interns.young.len; i++) {
            mx_str_t *buf = vm->interns.young.ptr[i];
            mx_gc_mark_obj(gc, &buf->head);
            if (!buf->head.is_old) {
                vm->interns.young.ptr[w] = buf;
                w += 1;
            }
        }
        vm->interns.young.len = w;
        for (size_t i = 0; i < sizeof(vm->str_cache) / sizeof(vm->str_cache[0]); i++) {
            vm->str_cache[i] = 0;
        }
        for (size_t i = 0; i < sizeof(vm->rep_cache) / sizeof(vm->rep_cache[0]); i++) {
            vm->rep_cache[i] = (mx_rep_cache_t) {};
        }
    }
    for (uint32_t i = 0; i < vm->kinds.len; i++) {
        for (mx_op_t op = 0; op < MX_OP_COUNT; op++) {
            vm->kinds.ptr[i].ops[op] = mx_gc_mark_slot(gc, vm->kinds.ptr[i].ops[op]);
        }
        vm->kinds.ptr[i].get_methods = mx_gc_mark_slot(gc, vm->kinds.ptr[i].get_methods);
    }
    for (uint32_t i = 0; i < 256; i++) {
        vm->char_strs[i] = mx_gc_mark_slot(gc, vm->char_strs[i]);
    }
    vm->meta_call.key = mx_gc_mark_slot(gc, vm->meta_call.key);
    vm->meta_get.key = mx_gc_mark_slot(gc, vm->meta_get.key);
    vm->meta_set.key = mx_gc_mark_slot(gc, vm->meta_set.key);
    vm->meta_eq.key = mx_gc_mark_slot(gc, vm->meta_eq.key);
    vm->weak_mode_key = mx_gc_mark_slot(gc, vm->weak_mode_key);
    vm->std_error.value = mx_gc_mark_slot(gc, vm->std_error.value);
    for (size_t i = 0; i < gc->tobefnz.len; i++) {
        gc->tobefnz.ptr[i] = mx_gc_mark_slot(gc, gc->tobefnz.ptr[i]);
    }
    mx_gc_mark_rets(gc, &vm->rets);
    for (uint32_t i = 0; i < vm->rets_saved.len; i++) {
        mx_gc_mark_rets(gc, &vm->rets_saved.ptr[i]);
    }
    mx_gc_mark_holds(gc, &vm->holds);
    mx_unit_mark_sources(vm);
    for (uint32_t i = 0; i < vm->pending.cap && vm->pending.is_set && i < vm->pending.call.nargs; i++) {
        vm->pending.args[i] = mx_gc_mark_slot(gc, vm->pending.args[i]);
    }
}

mx_obj_t mx_gc_scan_old_slot(mx_gc_t *gc, mx_obj_t slot) {
    mx_kind_t kind = slot.kind;
    void *ptr = mx_ref_obj(slot.val.ref);
    mx_gc_block_t *cb = (mx_gc_block_t *)((uintptr_t)ptr & ~(MX_GC_BLOCK_SIZE - 1));
    if (!mx_gc_kind_is_ref(gc->vm, kind)) {
        return slot;
    } else if ((uintptr_t)cb == gc->dirty.old_base) {
        return slot;
    } else if (ptr == NULL || !mx_gc_block_owned(gc, ptr)) {
        return mx_gc_mark_slot(gc, slot);
    } else if (!cb->has_young) {
        gc->dirty.old_base = (uintptr_t)cb;
        return slot;
    } else {
#if MX_GC_VERIFY
        if (!mx_gc_obj_start_test(cb, ptr)) {
            fprintf(stderr, "gc: dirty scan child=%p kind=%u is not an object start collection=%zu\n", ptr, kind, gc->stats.collections);
            gc->stats.verify_failures += 1;
        }
#endif
        if (mx_gc_obj_start_test(cb, ptr)) {
            return mx_gc_mark_slot(gc, slot);
        } else {
            return slot;
        }
    }
}

void mx_gc_scan_dirty_cards(mx_gc_t *gc) {
    if (gc->dirty.len != 0) {
        gc->is_scanning_dirty = true;
        size_t n = gc->dirty.len;
        mx_gc_block_t **pending = gc->dirty.ptr;
        size_t apending = gc->dirty.cap;
        gc->dirty.ptr = gc->dirty.scan;
        gc->dirty.cap = gc->dirty.scan_cap;
        gc->dirty.scan = pending;
        gc->dirty.scan_cap = apending;
        gc->dirty.len = 0;
        gc->dirty.last_base = 0;
        for (size_t bi = 0; bi < n; bi++) {
            mx_gc_block_t *b = pending[bi];
            if (b->is_old && b->is_dirty) {
                b->is_dirty = false;
                uint8_t cards[sizeof(b->card)];
                for (size_t c = 0; c < sizeof(cards); c++) {
                    cards[c] = b->card[c];
                    b->card[c] = 0;
                }
                bool is_kept = false;
                for (size_t line = MX_GC_BLOCK_HEADER_LINES; line < MX_GC_LINES_PER_BLOCK; line++) {
                    uint32_t bits = 0;
                    if ((cards[line >> 3] & (1u << (line & 7))) != 0) {
                        bits = b->starts[line];
                    }
                    while (bits != 0) {
                        uint32_t k = (uint32_t)__builtin_ctz(bits);
                        bits &= bits - 1;
                        mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)b + line * MX_GC_LINE_SIZE + k * 8);
                        if (h->is_old && !h->is_forwarded && h->kind != MX_KIND_STRING && h->kind != gc->vm->kinds.thread) {
                            gc->has_found_young = false;
                            mx_gc_scan_obj(gc, h, true);
                            if (gc->has_found_young) {
                                mx_gc_card_set(b, h);
                                is_kept = true;
                            }
                        }
                    }
                }
                if (is_kept) {
                    mx_gc_dirty_block(gc, b);
                }
            }
        }
        size_t header = MX_GC_LARGE_HEADER;
        for (mx_gc_large_t *lg = gc->larges.list; lg != NULL; lg = lg->next) {
            mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)lg + header);
            if (h->is_old && !h->is_forwarded && h->kind != gc->vm->kinds.thread) {
                mx_gc_scan_obj(gc, h, true);
            }
        }
        gc->is_scanning_dirty = false;
    }
}

void mx_gc_interns_sweep(mx_t *vm, mx_gc_t *gc) {
    if (vm->interns.slots != NULL) {
        for (uint32_t i = 0; i < vm->interns.cap; i++) {
            mx_str_t *b = vm->interns.slots[i];
            if (b != NULL && b != mx_intern_tomb()) {
                if (b->head.is_forwarded) {
                    vm->interns.slots[i] = mx_gc_forward_get(&b->head);
                } else if (b->head.mark != gc->mark_value && !(gc->is_minor && b->head.is_old)) {
                    b->is_interned = false;
                    vm->interns.slots[i] = mx_intern_tomb();
                    vm->interns.used -= 1;
                    vm->interns.tombs += 1;
                }
            }
        }
        uint32_t w = 0;
        for (uint32_t i = 0; i < vm->interns.young.len; i++) {
            mx_str_t *b = vm->interns.young.ptr[i];
            mx_str_t *live;
            if (b->head.is_forwarded) {
                live = mx_gc_forward_get(&b->head);
            } else if (b->head.mark != gc->mark_value) {
                live = NULL;
            } else {
                live = b;
            }
            if (live != NULL) {
                vm->interns.young.ptr[w] = live;
                w += 1;
            }
        }
        vm->interns.young.len = w;
    }
}

void mx_gc_mark_roots(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    bool want_evac = gc->is_evacuating;
    gc->is_evacuating = false;
    gc->pinned.len = 0;
    mx_gc_pin_roots(vm, gc, want_evac);
    mx_gc_drain(gc);
    gc->is_evacuating = want_evac;
    if (gc->is_minor) {
        mx_gc_scan_dirty_cards(gc);
    }
    mx_gc_mark_threads(vm, gc);
    mx_gc_mark_precise_roots(vm);
    for (size_t i = 0; i < gc->pinned.len; i++) {
        gc->pinned.ptr[i]->is_pinned = false;
    }
}

mx_gc_weak_t mx_gc_table_weak_mode(mx_gc_t *gc, mx_obj_table_t *table) {
    mx_gc_weak_t got = (mx_gc_weak_t) {};
    if (table->meta != NULL && !mx_obj_is_nil(gc->vm->weak_mode_key)) {
        mx_obj_t mode = mx_table_get(table->meta, gc->vm->weak_mode_key);
        if (mx_obj_is_string(mode)) {
            mx_str_t *buf = mx_obj_get_string(mode);
            for (uint32_t i = 0; i < buf->len; i++) {
                if (buf->buf[i] == 'k') {
                    got.is_weak_keys = true;
                } else if (buf->buf[i] == 'v') {
                    got.is_weak_vals = true;
                }
            }
        }
    }
    return got;
}

void mx_gc_weak_note(mx_gc_t *gc, mx_obj_table_t *table) {
    if (!table->is_weak) {
        table->is_weak = true;
        if (gc->weaks.len >= gc->weaks.cap) {
            gc->weaks.cap = (gc->weaks.len + 1) * 2;
            gc->weaks.ptr = mx_mem_realloc(gc->weaks.ptr, sizeof(mx_obj_table_t *) * gc->weaks.cap);
        }
        gc->weaks.ptr[gc->weaks.len] = table;
        gc->weaks.len += 1;
    }
}

bool mx_gc_mark_flat(mx_gc_t *gc, mx_obj_t slot) {
    mx_str_t *str = mx_ref_obj(slot.val.ref);
    mx_gc_block_t *block = (mx_gc_block_t *)((uintptr_t)str & ~(uintptr_t)(MX_GC_BLOCK_SIZE - 1));
    if (slot.kind != MX_KIND_STRING || !mx_gc_block_owned(gc, str)) {
        return false;
    } else if (gc->is_minor && !block->has_young) {
        return true;
    } else if (!str->is_tail) {
        return false;
    } else if (gc->is_minor && str->head.is_old) {
        return true;
    } else {
#if MX_GC_VERIFY
        if (!mx_gc_obj_start_test(block, str)) {
            fprintf(stderr, "gc: marking string %p which is not an object start, collection=%zu\n", (void *)str, gc->stats.collections);
            gc->stats.verify_failures += 1;
        }
#endif
        if (gc->is_scanning_dirty && !str->head.is_old) {
            gc->has_found_young = true;
        }
        if (str->head.mark != gc->mark_value) {
            size_t size = mx_str_tail_bytes(str->len);
            str->head.mark = gc->mark_value;
            if (str->head.is_old) {
                block->is_old = true;
            } else if (str->head.age < MX_GC_TENURE_AGE) {
                str->head.age += 1;
            } else if (gc->is_generational) {
                str->head.is_old = true;
                block->is_old = true;
                gc->cycle.promoted_bytes += size;
            }
            if (str->head.is_old) {
                mx_gc_mark_lines_block(block, str, size, MX_GC_MARK_OLD);
            } else {
                block->has_young = true;
                mx_gc_mark_lines_block(block, str, size, gc->mark_value);
            }
        }
        return true;
    }
}

void mx_gc_scan_table(mx_gc_t *gc, mx_obj_table_t *table, bool is_old_scan) {
    mx_gc_weak_t weak;
    if (table->meta != NULL) {
        table->meta = mx_gc_visit_obj(gc, table->meta->head.kind, table->meta, is_old_scan);
        weak = mx_gc_table_weak_mode(gc, table);
    } else {
        weak = (mx_gc_weak_t) {};
    }
    bool weak_keys = weak.is_weak_keys;
    bool weak_vals = weak.is_weak_vals;
    if (weak_keys || weak_vals) {
        mx_gc_weak_note(gc, table);
    }
    if (weak_vals && !mx_table_is_mixed(table)) {
        mx_table_make_mixed(gc->vm, table, MX_KIND_NIL);
    }
    if (table->slots != NULL && mx_table_is_mixed(table)) {
        mx_t *vm = gc->vm;
        mx_obj_t *array = mx_table_objs(table);
        uint32_t len = table->array_len;
        for (uint32_t i = 0; i < len; i++) {
            if (mx_gc_kind_is_ref(vm, array[i].kind) && (!weak_vals || !mx_gc_slot_collectable(gc, array[i]))) {
                array[i] = mx_gc_visit_slot(gc, array[i], is_old_scan);
            }
        }
    } else if (table->slots != NULL && mx_gc_kind_is_ref(gc->vm, table->akind)) {
        mx_kind_t kind = table->akind;
        mx_val_t *vals = mx_table_vals(table);
        uint32_t len = table->array_len;
        for (uint32_t i = 0; i < len; i++) {
            if (!mx_gc_mark_flat(gc, mx_obj_of_raw(kind, vals[i]))) {
                vals[i] = mx_gc_visit_slot(gc, mx_obj_of_raw(kind, vals[i]), is_old_scan).val;
            }
        }
    }
    if (table->entries != NULL) {
        mx_table_entry_t *entries = table->entries;
        size_t len = mx_table_hash_cap(table);
        uint32_t nkinds = gc->vm->kinds.len;
        for (size_t i = 0; i < len; i++) {
            mx_table_entry_t *e = &entries[i];
            if (i + MX_GC_SCAN_AHEAD < len) {
                __builtin_prefetch(mx_ref_obj(entries[i + MX_GC_SCAN_AHEAD].key.ref), 1);
            }
            bool is_key_ref = mx_gc_kind_is_ref_below(e->key_kind, nkinds);
            if (e->key_kind != MX_KIND_NIL && e->val_kind == MX_KIND_NIL && is_key_ref) {
                e->key_kind = MX_KIND_DEAD_KEY;
            } else if (e->key_kind != MX_KIND_NIL) {
                mx_obj_t key = mx_table_entry_key(e);
                bool is_key_live;
                if (!weak_keys || !mx_gc_slot_collectable(gc, key)) {
                    if (is_key_ref && !mx_gc_mark_key(gc, key)) {
                        e->key = mx_gc_visit_slot(gc, key, is_old_scan).val;
                    }
                    is_key_live = true;
                } else {
                    mx_gc_fate_t fate = mx_gc_slot_fate(gc, key);
                    is_key_live = !fate.is_dead;
                    e->key = fate.slot.val;
                }
                mx_obj_t val = mx_table_entry_val(e);
                if (is_key_live && mx_gc_kind_is_ref_below(val.kind, nkinds) && (!weak_vals || !mx_gc_slot_collectable(gc, val)) && !mx_gc_mark_flat(gc, val)) {
                    e->val = mx_gc_visit_slot(gc, val, is_old_scan).val;
                }
            }
        }
    }
}

bool mx_gc_ephemeron_pass(mx_gc_t *gc) {
    bool is_changed = false;
    for (size_t i = 0; i < gc->weaks.len; i++) {
        mx_obj_table_t *table;
        if (gc->weaks.ptr[i]->head.is_forwarded) {
            table = mx_gc_forward_get(&gc->weaks.ptr[i]->head);
        } else {
            table = gc->weaks.ptr[i];
        }
        mx_gc_weak_t weak = mx_gc_table_weak_mode(gc, table);
        if (weak.is_weak_keys && !weak.is_weak_vals && table->entries != NULL) {
            bool is_old_scan = gc->is_minor && table->head.is_old;
            size_t len = mx_table_hash_cap(table);
            for (size_t j = 0; j < len; j++) {
                mx_table_entry_t *e = &table->entries[j];
                mx_obj_t key = mx_table_entry_key(e);
                mx_obj_t val = mx_table_entry_val(e);
                mx_obj_head_t *h = mx_gc_heap_head(gc->vm, val);
                bool is_key_dead = mx_gc_slot_collectable(gc, key) && mx_gc_slot_fate(gc, key).is_dead;
                if (!is_key_dead && h != NULL && !h->is_forwarded && h->mark != gc->mark_value && !(gc->is_minor && h->is_old)) {
                    e->val = mx_gc_visit_slot(gc, val, is_old_scan).val;
                    is_changed = true;
                }
            }
        }
    }
    if (is_changed) {
        mx_gc_drain(gc);
    }
    return is_changed;
}

bool mx_gc_tbc_pass(mx_gc_t *gc) {
    mx_t *vm = gc->vm;
    bool is_changed = false;
    for (uint32_t i = 0; i < vm->tbcs.len; i++) {
        mx_tbc_t *tbc = &vm->tbcs.ptr[i];
        if (mx_gc_thread_is_live(gc, tbc->thread)) {
            mx_obj_head_t *h = mx_gc_heap_head(vm, tbc->value);
            if (h != NULL && !h->is_forwarded && h->mark != gc->mark_value && !(gc->is_minor && h->is_old)) {
                is_changed = true;
            }
            tbc->value = mx_gc_mark_slot(gc, tbc->value);
        }
    }
    return is_changed;
}

void mx_gc_tbc_prune(mx_gc_t *gc) {
    mx_t *vm = gc->vm;
    uint32_t w = 0;
    for (uint32_t i = 0; i < vm->tbcs.len; i++) {
        if (mx_gc_thread_is_live(gc, vm->tbcs.ptr[i].thread)) {
            vm->tbcs.ptr[w] = vm->tbcs.ptr[i];
            w += 1;
        }
    }
    vm->tbcs.len = w;
}

bool mx_gc_slot_collectable(mx_gc_t *gc, mx_obj_t slot) {
    mx_kind_t kind = slot.kind;
    if (kind != MX_KIND_CLOSURE && (kind < MX_KIND_FIRST_DATA || kind >= gc->vm->kinds.len)) {
        return false;
    } else {
        void *ptr = mx_ref_obj(slot.val.ref);
        return ptr != NULL && mx_gc_is_heap(gc, ptr);
    }
}

mx_gc_fate_t mx_gc_slot_fate(const mx_gc_t *gc, mx_obj_t slot) {
    mx_obj_head_t *head = mx_ref_obj(slot.val.ref);
    mx_obj_head_t *live;
    mx_obj_t moved;
    if (head->is_forwarded) {
        live = mx_gc_forward_get(head);
        moved = mx_obj_of_raw(slot.kind, mx_val_ref(mx_ref_pin(live)));
    } else {
        live = head;
        moved = slot;
    }
    return (mx_gc_fate_t) {
        .slot = moved,
        .is_dead = !(gc->is_minor && live->is_old) && live->mark != gc->mark_value,
    };
}

void mx_gc_weak_clear_table(mx_gc_t *gc, mx_obj_table_t *table, bool weak_keys, bool weak_vals) {
    if (weak_vals && !mx_table_is_mixed(table)) {
        mx_table_make_mixed(gc->vm, table, MX_KIND_NIL);
    }
    if (weak_vals && table->slots != NULL) {
        mx_obj_t *array = mx_table_objs(table);
        for (uint32_t i = 0; i < table->array_len; i++) {
            if (mx_gc_slot_collectable(gc, array[i])) {
                mx_gc_fate_t fate = mx_gc_slot_fate(gc, array[i]);
                if (fate.is_dead) {
                    array[i] = mx_obj_of_nil();
                    if (i < table->len) {
                        table->len = i;
                    }
                } else {
                    array[i] = fate.slot;
                }
            }
        }
    }
    if (table->entries != NULL) {
        size_t len = mx_table_hash_cap(table);
        for (size_t i = 0; i < len; i++) {
            mx_table_entry_t *e = &table->entries[i];
            mx_obj_t key = mx_table_entry_key(e);
            bool is_key_dead;
            if (!mx_obj_is_nil(key) && weak_keys && mx_gc_slot_collectable(gc, key)) {
                mx_gc_fate_t fate = mx_gc_slot_fate(gc, key);
                is_key_dead = fate.is_dead;
                e->key = fate.slot.val;
            } else {
                is_key_dead = false;
            }
            mx_obj_t val = mx_table_entry_val(e);
            if (is_key_dead) {
                e->key_kind = MX_KIND_DEAD_KEY;
                mx_table_entry_set_val(e, mx_obj_of_nil());
            } else if (!mx_obj_is_nil(key) && weak_vals && mx_gc_slot_collectable(gc, val)) {
                mx_gc_fate_t fate = mx_gc_slot_fate(gc, val);
                e->val = fate.slot.val;
                if (fate.is_dead) {
                    mx_table_entry_set_val(e, mx_obj_of_nil());
                }
            }
        }
    }
}

void mx_gc_weak_clear_vals(mx_gc_t *gc) {
    for (size_t i = 0; i < gc->weaks.len; i++) {
        mx_obj_table_t *table;
        if (gc->weaks.ptr[i]->head.is_forwarded) {
            table = mx_gc_forward_get(&gc->weaks.ptr[i]->head);
        } else {
            table = gc->weaks.ptr[i];
        }
        bool is_live = (gc->is_minor && table->head.is_old) || table->head.mark == gc->mark_value;
        if (is_live && mx_gc_table_weak_mode(gc, table).is_weak_vals) {
            mx_gc_weak_clear_table(gc, table, false, true);
        }
    }
}

void mx_gc_weak_clear(mx_gc_t *gc) {
    size_t w = 0;
    for (size_t i = 0; i < gc->weaks.len; i++) {
        mx_obj_table_t *table;
        if (gc->weaks.ptr[i]->head.is_forwarded) {
            table = mx_gc_forward_get(&gc->weaks.ptr[i]->head);
        } else {
            table = gc->weaks.ptr[i];
        }
        bool is_live = (gc->is_minor && table->head.is_old) || table->head.mark == gc->mark_value;
        mx_gc_weak_t weak;
        if (is_live) {
            weak = mx_gc_table_weak_mode(gc, table);
        } else {
            weak = (mx_gc_weak_t) {};
        }
        if (is_live && !weak.is_weak_keys && !weak.is_weak_vals) {
            table->is_weak = false;
        } else if (is_live) {
            mx_gc_weak_clear_table(gc, table, weak.is_weak_keys, weak.is_weak_vals);
            gc->weaks.ptr[w] = table;
            w += 1;
        }
    }
    gc->weaks.len = w;
}

bool mx_gc_thread_is_live(const mx_gc_t *gc, const mx_thread_t *th) {
    return (gc->is_minor && th->head.is_old) || th->head.mark == gc->mark_value;
}

void mx_gc_threads_sweep(mx_gc_t *gc) {
    size_t w = 0;
    for (size_t i = 0; i < gc->threads.len; i++) {
        mx_thread_t *th = gc->threads.ptr[i];
        if (mx_gc_thread_is_live(gc, th)) {
            gc->threads.ptr[w] = th;
            w += 1;
        }
    }
    gc->threads.len = w;
}

void mx_gc_note_finalizer(mx_t *vm, mx_obj_table_t *table) {
    mx_gc_t *gc = vm->gc;
    if (!table->is_finalizable && !gc->is_closing) {
        table->is_finalizable = true;
        if (gc->finobjs.len >= gc->finobjs.cap) {
            gc->finobjs.cap = (gc->finobjs.len + 1) * 2;
            gc->finobjs.ptr = mx_mem_realloc(gc->finobjs.ptr, sizeof(mx_obj_t) * gc->finobjs.cap);
        }
        gc->finobjs.ptr[gc->finobjs.len] = mx_obj_of_table(table);
        gc->finobjs.len += 1;
    }
}

void mx_gc_tobefnz_push(mx_gc_t *gc, mx_obj_t obj) {
    mx_obj_get_table(obj)->is_finalizable = false;
    if (gc->tobefnz.len >= gc->tobefnz.cap) {
        gc->tobefnz.cap = (gc->tobefnz.len + 1) * 2;
        gc->tobefnz.ptr = mx_mem_realloc(gc->tobefnz.ptr, sizeof(mx_obj_t) * gc->tobefnz.cap);
    }
    gc->tobefnz.ptr[gc->tobefnz.len] = obj;
    gc->tobefnz.len += 1;
}

void mx_gc_finalizers_separate(mx_gc_t *gc) {
    size_t w = 0;
    size_t first = gc->tobefnz.len;
    for (size_t i = 0; i < gc->finobjs.len; i++) {
        mx_gc_fate_t fate = mx_gc_slot_fate(gc, gc->finobjs.ptr[i]);
        if (!fate.is_dead) {
            gc->finobjs.ptr[w] = fate.slot;
            w += 1;
        } else {
            mx_gc_tobefnz_push(gc, fate.slot);
        }
    }
    gc->finobjs.len = w;
    if (gc->tobefnz.len != first) {
        mx_gc_weak_clear_vals(gc);
    }
    for (size_t i = first; i < gc->tobefnz.len; i++) {
        gc->tobefnz.ptr[i] = mx_gc_mark_slot(gc, gc->tobefnz.ptr[i]);
    }
}

void mx_gc_finalize_on_close(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    gc->is_closing = true;
    for (size_t i = 0; i < gc->finobjs.len; i++) {
        mx_gc_tobefnz_push(gc, gc->finobjs.ptr[i]);
    }
    gc->finobjs.len = 0;
    gc->is_finalizing = false;
    mx_gc_run_finalizers(vm);
}

bool mx_gc_run_finalizers(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    if (gc->tobefnz.len != 0 && !gc->is_finalizing && vm->hooks.gc_finalizer != NULL) {
        gc->is_finalizing = true;
        bool ran = vm->hooks.gc_finalizer(vm);
        gc->is_finalizing = false;
        return ran;
    } else {
        return false;
    }
}

void mx_gc_finalize(mx_t *vm, mx_obj_head_t *head) {
    if (head->kind == MX_KIND_STRING) {
        mx_str_t *buf = (mx_str_t *)head;
        if (!buf->is_rope && !buf->is_interned && !buf->is_pooled && !buf->is_sso && !buf->is_tail && buf->buf != NULL) {
            mx_str_payload_free(buf->buf);
            buf->buf = NULL;
        }
    } else if (head->kind >= MX_KIND_FIRST_DATA && head->is_container) {
        mx_obj_table_t *table = (mx_obj_table_t *)head;
        if (head->kind == vm->kinds.udata) {
            mx_table_udata_free(vm, table);
        }
        if (table->entries != NULL) {
            mx_table_entries_free(vm, table);
            mx_table_adopt(table, NULL, 0);
        }
        if (table->slots != NULL && table->slots != table->inline_array) {
            mx_table_array_free(vm, table);
            table->slots = NULL;
        }
    } else if (head->kind == vm->kinds.thread) {
        mx_thread_finalize(vm, (mx_thread_t *)head);
    }
}

bool mx_gc_retire_obj_starts(mx_gc_t *gc, mx_gc_block_t *block, size_t line) {
    uint32_t bits = block->starts[line];
    uint32_t keep = bits;
    uint8_t mark = gc->mark_value;
    bool is_minor = gc->is_minor;
    bool has_young = false;
    uint8_t *first = (uint8_t *)block + line * MX_GC_LINE_SIZE;
    while (bits != 0) {
        uint32_t k = (uint32_t)__builtin_ctz(bits);
        bits &= bits - 1;
        mx_obj_head_t *head = (mx_obj_head_t *)(first + k * 8);
        if (head->mark != mark && !(is_minor && head->is_old)) {
            if (head->is_final && !head->is_forwarded) {
                head->is_final = false;
                block->final_count -= 1;
                mx_gc_finalize(gc->vm, head);
            }
            keep &= ~(UINT32_C(1) << k);
        } else {
            head->is_black = false;
            has_young = has_young || !head->is_old;
        }
    }
    block->starts[line] = (uint16_t)keep;
    return has_young;
}

void mx_gc_finalize_dead_line(mx_gc_t *gc, mx_gc_block_t *block, size_t line) {
    uint32_t bits = block->starts[line];
    uint8_t *first = (uint8_t *)block + line * MX_GC_LINE_SIZE;
    while (bits != 0) {
        uint32_t k = (uint32_t)__builtin_ctz(bits);
        bits &= bits - 1;
        mx_obj_head_t *head = (mx_obj_head_t *)(first + k * 8);
        if (head->is_final && !head->is_forwarded) {
            head->is_final = false;
            block->final_count -= 1;
            mx_gc_finalize(gc->vm, head);
        }
    }
}

void mx_gc_sweep(mx_gc_t *gc) {
    gc->blocks.recycle = NULL;
    mx_gc_block_t **prev = &gc->blocks.live;
    mx_gc_block_t *block = gc->blocks.live;
    bool freed_any = false;
    size_t total_live_lines = 0;
    size_t young_lines = 0;
    while (block != NULL) {
        mx_gc_block_t *next = block->next;
        if (gc->is_minor && block->is_old && !block->has_young) {
            total_live_lines += block->live_lines;
            if (block->live_lines < MX_GC_USABLE_LINES) {
                block->recycle_next = gc->blocks.recycle;
                gc->blocks.recycle = block;
            }
            prev = &block->next;
        } else {
            size_t live_lines = 0;
            size_t block_young = 0;
            for (size_t g = MX_GC_BLOCK_HEADER_LINES / 8; g < MX_GC_LINES_PER_BLOCK / 8; g++) {
                uint64_t marks = block->line_marks8[g];
                bool is_dead = marks == 0 || (!mx_gc_has_byte(marks, gc->mark_value) && !mx_gc_has_byte(marks, MX_GC_MARK_OLD));
                if (MX_GC_VERIFY == 0 && is_dead && (block->final_count == 0 || block->final_lines[g] == 0)) {
                    for (size_t i = g * 8; i < g * 8 + 8; i++) {
                        block->starts[i] = 0;
                    }
                    block->line_marks8[g] = 0;
                    block->old_only[g] = 0;
                    block->final_lines[g] = 0;
                } else if (gc->is_minor && marks == UINT64_C(0x0101010101010101) * MX_GC_MARK_OLD && block->old_only[g] == 0xff) {
                    live_lines += 8;
                } else {
                    for (size_t i = g * 8; i < g * 8 + 8; i++) {
                        uint8_t bit = (uint8_t)(1u << (i & 7));
                        if (mx_gc_line_is_live(gc, block->line_mark[i])) {
                            live_lines += 1;
                            if (block->line_mark[i] == gc->mark_value) {
                                block_young += 1;
                            }
                            bool is_old_line = block->line_mark[i] == MX_GC_MARK_OLD;
                            if (!(gc->is_minor && is_old_line && (block->old_only[g] & bit) != 0)) {
                                bool has_young = mx_gc_retire_obj_starts(gc, block, i);
                                if (is_old_line && !has_young) {
                                    block->old_only[g] |= bit;
                                } else if (is_old_line) {
                                    block_young += 1;
                                }
                            }
                        } else {
                            block->old_only[g] &= (uint8_t)~bit;
#if MX_GC_VERIFY
                            for (size_t k = 0; k < 16; k++) {
                                mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)block + i * MX_GC_LINE_SIZE + k * 8);
                                if ((block->starts[i] & (1u << k)) != 0 && gc->is_minor && h->is_old && !h->is_forwarded) {
                                    fprintf(stderr, "gc: old object %p kind=%u on dead line %zu mark=%u collection=%zu\n", (void *)h, h->kind, i, block->line_mark[i], gc->stats.collections);
                                    gc->stats.verify_failures += 1;
                                }
                            }
#endif
                            if (block->final_count != 0 && (block->final_lines[g] & bit) != 0) {
                                mx_gc_finalize_dead_line(gc, block, i);
                            }
                            block->final_lines[g] &= (uint8_t)~bit;
                            block->line_mark[i] = 0;
                            block->starts[i] = 0;
                        }
                    }
                }
            }
            total_live_lines += live_lines;
            young_lines += block_young;
            block->live_lines = (uint32_t)live_lines;
            block->has_young = block_young != 0;
            if (live_lines == 0) {
                *prev = next;
                gc->blocks.count -= 1;
                block->next = gc->blocks.free;
                gc->blocks.free = block;
                freed_any = true;
            } else {
                *prev = block;
                prev = &block->next;
                if (live_lines < MX_GC_USABLE_LINES) {
                    block->recycle_next = gc->blocks.recycle;
                    gc->blocks.recycle = block;
                }
            }
        }
        block = next;
    }
    gc->cycle.live_line_bytes = total_live_lines * MX_GC_LINE_SIZE;
    gc->cycle.young_line_bytes = young_lines * MX_GC_LINE_SIZE;
#if MX_GC_FRAG
    size_t live_blocks = 0;
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        live_blocks += 1;
    }
    fprintf(stderr, "gc: live_lines=%zu cap_lines=%zu live_blocks=%zu\n", total_live_lines, live_blocks * (size_t)MX_GC_USABLE_LINES, live_blocks);
#endif
    if (freed_any) {
        gc->block_index.is_dirty = true;
    }
}

void mx_gc_sweep_large(mx_gc_t *gc) {
    size_t header = MX_GC_LARGE_HEADER;
    mx_gc_large_t **prev = &gc->larges.list;
    mx_gc_large_t *lg = gc->larges.list;
    while (lg != NULL) {
        mx_gc_large_t *next = lg->next;
        mx_obj_head_t *payload = (mx_obj_head_t *)((uint8_t *)lg + header);
        if (lg->mark == gc->mark_value || (gc->is_minor && payload->is_old)) {
            payload->is_black = false;
            prev = &lg->next;
        } else {
            *prev = next;
            if (!payload->is_forwarded) {
                mx_gc_finalize(gc->vm, payload);
            }
            gc->larges.bytes -= lg->size;
            mx_mem_free(lg);
            gc->larges.index.is_dirty = true;
        }
        lg = next;
    }
}

void mx_gc_release_free(mx_gc_t *gc) {
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    size_t skip = (MX_GC_BLOCK_HEADER_LINES * MX_GC_LINE_SIZE + page - 1) / page * page;
    size_t keep = gc->cycle.threshold / MX_GC_BLOCK_SIZE * 2 + 64;
    size_t seen = 0;
    for (mx_gc_block_t *b = gc->blocks.free; b != NULL && skip < MX_GC_BLOCK_SIZE; b = b->next) {
        seen += 1;
        if (seen > keep && !b->is_released) {
            madvise((uint8_t *)b + skip, MX_GC_BLOCK_SIZE - skip, MADV_DONTNEED);
            b->is_released = true;
        }
    }
}

void mx_gc_select_evac(mx_gc_t *gc) {
    gc->is_evacuating = false;
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        size_t live = 0;
        for (size_t i = MX_GC_BLOCK_HEADER_LINES; i < MX_GC_LINES_PER_BLOCK; i++) {
            if (b->line_mark[i] != 0) {
                live += 1;
            }
        }
        bool is_evac = MX_GC_EVAC_ENABLED != 0 && !gc->is_emergency && live > 0 && live * 2 < MX_GC_USABLE_LINES;
        b->is_evac = is_evac;
        if (is_evac) {
            gc->is_evacuating = true;
        }
    }
}

void mx_gc_verify_child(mx_gc_t *gc, mx_obj_head_t *parent, const char *what, size_t index, mx_obj_t child) {
    void *ptr = mx_ref_obj(child.val.ref);
    mx_gc_block_t *b = (mx_gc_block_t *)((uintptr_t)ptr & ~(MX_GC_BLOCK_SIZE - 1));
    if (mx_gc_kind_is_ref(gc->vm, child.kind) && ptr != NULL && mx_gc_block_owned(gc, ptr) && !mx_gc_obj_start_test(b, ptr)) {
        fprintf(
            stderr,
            "gc: parent=%p kind=%u old=%u age=%u mark=%u field=%s index=%zu child=%p child_kind=%u collection=%zu minor=%u\n",
            (void *)parent,
            parent->kind,
            (unsigned)parent->is_old,
            (unsigned)parent->age,
            (unsigned)parent->mark,
            what,
            index,
            ptr,
            child.kind,
            gc->stats.collections,
            (unsigned)gc->is_minor
        );
        gc->stats.verify_failures += 1;
    }
}

void mx_gc_verify_obj(mx_gc_t *gc, mx_obj_head_t *h) {
    mx_t *vm = gc->vm;
    if (h->kind == MX_KIND_CLOSURE) {
        mx_obj_closure_t *c = (mx_obj_closure_t *)h;
        for (uint32_t i = 0; i < c->len; i++) {
            if (c->upvals[i] != NULL) {
                mx_gc_verify_child(gc, h, "upv", i, mx_obj_of_raw(vm->kinds.upval, mx_val_ref(mx_ref_pin(c->upvals[i]))));
            }
        }
    } else if (h->kind >= MX_KIND_FIRST_DATA && h->is_container) {
        mx_obj_table_t *t = (mx_obj_table_t *)h;
        if (t->meta != NULL) {
            mx_gc_verify_child(gc, h, "meta", 0, mx_obj_of_raw(vm->kinds.table, mx_val_ref(mx_ref_pin(t->meta))));
        }
        if (t->slots != NULL) {
            for (uint32_t i = 0; i < t->array_len; i++) {
                mx_gc_verify_child(gc, h, "arr", i, mx_table_at(t, i));
            }
        }
        if (t->entries != NULL) {
            size_t len = mx_table_hash_cap(t);
            for (size_t i = 0; i < len; i++) {
                mx_gc_verify_child(gc, h, "ent", i, mx_table_entry_key(&t->entries[i]));
                mx_gc_verify_child(gc, h, "ent", i, mx_table_entry_val(&t->entries[i]));
            }
        }
    } else if (h->kind == vm->kinds.cfn) {
        mx_obj_cfn_t *c = (mx_obj_cfn_t *)h;
        for (uint32_t i = 0; i < c->len; i++) {
            mx_gc_verify_child(gc, h, "cfn", i, c->values[i]);
        }
    } else if (h->kind == vm->kinds.upval) {
        mx_obj_upval_t *uv = (mx_obj_upval_t *)h;
        if (uv->thread == NULL) {
            mx_gc_verify_child(gc, h, "val", 0, mx_upval_get(uv));
        }
    } else if (h->kind == MX_KIND_ERROR) {
        mx_error_t *e = (mx_error_t *)h;
        mx_gc_verify_child(gc, h, "err", 0, mx_obj_of_raw(e->payload_kind, e->payload));
    }
}

void mx_gc_verify(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        for (size_t line = 0; line < MX_GC_LINES_PER_BLOCK; line++) {
            uint32_t bits = b->starts[line];
            for (size_t k = 0; k < 16; k++) {
                if ((bits & (1u << k)) != 0) {
                    mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)b + line * MX_GC_LINE_SIZE + k * 8);
                    if ((h->mark == gc->mark_value || (gc->is_minor && h->is_old)) && !h->is_forwarded) {
                        mx_gc_verify_obj(gc, h);
                    }
                }
            }
        }
    }
}

void mx_gc_prepare_major(mx_gc_t *gc, bool is_incremental) {
    gc->cycle.blocks_after_major = gc->blocks.count;
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        b->is_old = false;
        b->is_dirty = false;
        for (size_t g = 0; g < MX_GC_LINES_PER_BLOCK / 8; g++) {
            b->card[g] = 0;
            b->old_only[g] = 0;
        }
    }
    gc->dirty.len = 0;
    gc->dirty.last_base = 0;
    uint8_t released;
    if (is_incremental) {
        gc->is_evacuating = false;
        released = MX_GC_MARK_STALE;
    } else {
        mx_gc_select_evac(gc);
        released = 0;
    }
    for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
        for (size_t i = MX_GC_BLOCK_HEADER_LINES; i < MX_GC_LINES_PER_BLOCK; i++) {
            if (b->line_mark[i] == MX_GC_MARK_OLD) {
                b->line_mark[i] = released;
            }
        }
    }
}

void mx_gc_abort_marking(mx_gc_t *gc) {
    if (gc->is_marking) {
        gc->is_marking = false;
        gc->gray.len = 0;
        gc->gray_again.len = 0;
        gc->is_major_forced = true;
    }
}

void mx_gc_mark_start(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    gc->is_minor = false;
    gc->is_major_forced = false;
    mx_gc_prepare_major(gc, true);
    mx_gc_next_mark(gc);
    gc->is_marking = true;
    gc->is_tracing = true;
    mx_gc_mark_roots(vm);
    gc->is_tracing = false;
}

bool mx_gc_mark_step(mx_gc_t *gc, size_t budget) {
    size_t work = 0;
    gc->is_tracing = true;
    while (gc->gray.len > 0 && work < budget) {
        gc->gray.len -= 1;
        mx_obj_head_t *head = gc->gray.ptr[gc->gray.len];
        if (head->kind != gc->vm->kinds.thread) {
            head->is_black = true;
        }
        mx_gc_scan_obj(gc, head, false);
        work += mx_gc_obj_size(gc->vm, head) + mx_gc_obj_payload_size(head);
    }
    gc->is_tracing = false;
    return gc->gray.len == 0;
}

bool mx_gc_mark_atomic(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    gc->is_marking = false;
    mx_gc_caches_clear(vm);
    for (size_t i = 0; i < gc->gray_again.len; i++) {
        mx_gc_gray_push(gc, gc->gray_again.ptr[i]);
    }
    gc->gray_again.len = 0;
    mx_gc_drain(gc);
    for (size_t i = 0; i < gc->threads.len; i++) {
        mx_thread_t *th = gc->threads.ptr[i];
        if (th->head.mark == gc->mark_value) {
            mx_gc_scan_obj(gc, &th->head, false);
            mx_gc_drain(gc);
        }
    }
    mx_gc_mark_roots(vm);
    return mx_gc_finish(vm);
}

void mx_gc_caches_clear(mx_t *vm) {
    for (size_t i = 0; i < sizeof(vm->str_cache) / sizeof(vm->str_cache[0]); i++) {
        vm->str_cache[i] = 0;
    }
    for (size_t i = 0; i < sizeof(vm->rep_cache) / sizeof(vm->rep_cache[0]); i++) {
        vm->rep_cache[i] = (mx_rep_cache_t) {};
    }
}

size_t mx_gc_step_budget(const mx_gc_t *gc) {
    if (MX_GC_STRESS != 0) {
        return 64;
    } else {
        return (size_t)gc->params[MX_GC_PARAM_STEPSIZE] * gc->params[MX_GC_PARAM_STEPMUL] / 100;
    }
}

bool mx_gc_tick(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    if (gc->is_generational || gc->is_major_forced) {
        return mx_gc_collect(vm);
    } else {
        if (!gc->is_marking) {
            mx_gc_mark_start(vm);
        }
        if (mx_gc_mark_step(gc, mx_gc_step_budget(gc))) {
            return mx_gc_mark_atomic(vm);
        } else {
            gc->cycle.threshold = gc->cycle.bytes_since_gc + gc->params[MX_GC_PARAM_STEPSIZE];
            vm->is_gc_pending = false;
            return false;
        }
    }
}

void mx_gc_next_mark(mx_gc_t *gc) {
    gc->dirty.old_base = 0;
    memset(gc->seen_keys, 0, sizeof(gc->seen_keys));
    gc->evac = (mx_gc_bump_t) {};
    gc->evac_bytes = 0;
    if (gc->mark_value >= MX_GC_MARK_WRAP) {
        for (mx_gc_block_t *b = gc->blocks.live; b != NULL; b = b->next) {
            for (size_t i = MX_GC_BLOCK_HEADER_LINES; i < MX_GC_LINES_PER_BLOCK; i++) {
                if (b->line_mark[i] != 0 && b->line_mark[i] != MX_GC_MARK_OLD) {
                    b->line_mark[i] = MX_GC_MARK_STALE;
                }
            }
            for (size_t line = 0; line < MX_GC_LINES_PER_BLOCK; line++) {
                uint32_t bits = b->starts[line];
                while (bits != 0) {
                    uint32_t k = (uint32_t)__builtin_ctz(bits);
                    bits &= bits - 1;
                    mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)b + line * MX_GC_LINE_SIZE + k * 8);
                    h->mark = MX_GC_MARK_STALE;
                }
            }
        }
        size_t header = MX_GC_LARGE_HEADER;
        for (mx_gc_large_t *lg = gc->larges.list; lg != NULL; lg = lg->next) {
            lg->mark = MX_GC_MARK_STALE;
            mx_obj_head_t *h = (mx_obj_head_t *)((uint8_t *)lg + header);
            h->mark = MX_GC_MARK_STALE;
        }
        gc->mark_value = 1;
    } else {
        gc->mark_value += 1;
    }
    if (gc->block_index.is_dirty) {
        mx_gc_block_index_rebuild(gc);
    }
}

bool mx_gc_collect(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    mx_gc_abort_marking(gc);
    size_t old_live;
    if (gc->cycle.old_live_after_major < MX_GC_INITIAL_THRESHOLD) {
        old_live = MX_GC_INITIAL_THRESHOLD;
    } else {
        old_live = gc->cycle.old_live_after_major;
    }
    size_t grow_limit = old_live / 100 * gc->params[MX_GC_PARAM_MINORMAJOR];
    bool need_major = MX_GC_MINOR_ENABLED == 0
        || gc->is_major_forced
        || !gc->is_generational
        || gc->is_major_mode
        || gc->cycle.promoted_bytes > grow_limit
        || gc->cycle.minors_since_major >= MX_GC_MINORS_PER_MAJOR
        || gc->cycle.old_live_after_major == 0
        || gc->blocks.count > gc->cycle.blocks_after_major * gc->cycle.major_growth_factor + gc->cycle.threshold / MX_GC_BLOCK_SIZE + 64
        || vm->unit_pool.live > gc->cycle.code_after_major + old_live;
    gc->is_major_forced = false;
    gc->is_minor = !need_major;
    if (need_major) {
        mx_gc_caches_clear(vm);
        mx_gc_prepare_major(gc, false);
    } else {
        gc->is_evacuating = false;
    }
    mx_gc_next_mark(gc);
    mx_gc_mark_roots(vm);
    return mx_gc_finish(vm);
}

bool mx_gc_finish(mx_t *vm) {
    mx_gc_t *gc = vm->gc;
    while (mx_gc_ephemeron_pass(gc) || mx_gc_tbc_pass(gc)) {
    }
    mx_gc_finalizers_separate(gc);
    while (mx_gc_ephemeron_pass(gc) || mx_gc_tbc_pass(gc)) {
    }
    mx_gc_tbc_prune(gc);
    gc->is_evacuating = false;
    mx_gc_weak_clear(gc);
    mx_gc_threads_sweep(gc);
    if (!gc->is_minor) {
        mx_gc_interns_sweep(vm, gc);
        mx_gc_ident_keys_prune(gc);
    }
    mx_unit_sweep(vm, gc->mark_value, gc->is_minor);
    mx_gc_sweep(gc);
    if (gc->cycle.live_line_bytes > gc->evac_bytes) {
        gc->cycle.live_line_bytes -= gc->evac_bytes;
    } else {
        gc->cycle.live_line_bytes = 0;
    }
    mx_gc_sweep_large(gc);
    if (!gc->is_minor) {
        mx_gc_release_free(gc);
        mx_scratch_trim(vm);
    }
    gc->small = (mx_gc_bump_t) {};
    gc->overflow = (mx_gc_bump_t) {};
    gc->cycle.bytes_since_major += gc->cycle.bytes_since_gc;
    gc->cycle.bytes_since_gc = 0;
    gc->cycle.pressure_since_gc = 0;
    vm->is_gc_pending = false;
    gc->stats.collections += 1;
    if (gc->is_minor) {
        gc->cycle.minors_since_major += 1;
    } else {
        size_t before = gc->cycle.old_live_after_major + gc->cycle.bytes_since_major;
        size_t freed;
        if (before > gc->cycle.live_line_bytes) {
            freed = before - gc->cycle.live_line_bytes;
        } else {
            freed = 0;
        }
        gc->is_major_mode = gc->is_generational
            && freed * 100 < gc->cycle.bytes_since_major * gc->params[MX_GC_PARAM_MAJORMINOR];
        gc->cycle.bytes_since_major = 0;
        gc->cycle.old_live_after_major = gc->cycle.live_line_bytes;
        gc->cycle.promoted_bytes = 0;
        gc->cycle.minors_since_major = 0;
        gc->cycle.code_after_major = vm->unit_pool.live;
        if (gc->blocks.count * 4 > gc->cycle.blocks_after_major * 3) {
            if (gc->cycle.major_growth_factor < MX_GC_MAJOR_GROWTH_MAX) {
                gc->cycle.major_growth_factor *= 2;
            }
        } else {
            gc->cycle.major_growth_factor = 2;
        }
    }
    size_t large_bytes = gc->larges.bytes;
    size_t live_bytes = gc->cycle.live_line_bytes + large_bytes;
    if (live_bytes > gc->stats.peak_live_bytes) {
        gc->stats.peak_live_bytes = live_bytes;
    }
    gc->cycle.live_bytes = live_bytes;
    if (gc->is_minor) {
        gc->cycle.threshold = mx_gc_budget(gc, gc->cycle.young_line_bytes + large_bytes);
    } else if (gc->is_generational) {
        gc->cycle.threshold = mx_gc_budget(gc, live_bytes / 8);
    } else {
        gc->cycle.threshold = mx_gc_budget(gc, live_bytes + gc->pool.bytes);
    }
#if MX_GC_VERIFY
    if (gc->stats.verify_failures == 0) {
        mx_gc_verify(vm);
    }
#endif
    return mx_gc_run_finalizers(vm);
}

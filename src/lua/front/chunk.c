
#include "chunk.h"
#include "parse.h"
#include "../../ir/ir.h"
#include "../../ir/scratch.h"
#include "../../run/unit.h"
#include "../../vm/gc.h"

uint32_t mx_chunk_hash(const char *src, uint32_t len) {
    uint32_t h = (MX_VM_FNV_OFFSET ^ len) * MX_VM_FNV_PRIME;
    uint32_t stride = len / 1024 + 1;
    for (uint32_t i = 0; i < len; i += stride) {
        h = (h ^ (uint8_t)src[i]) * MX_VM_FNV_PRIME;
    }
    return h;
}

mx_chunk_compiled_t mx_chunk_compile(mx_t *vm, const char *src, uint32_t len, const char *file) {
    uint32_t hash = mx_chunk_hash(src, len);
    mx_chunk_cache_t *slot = &vm->chunk_cache[hash & (MX_VM_CHUNK_CACHE - 1)];
    if (slot->entry != NULL && slot->hash == hash && slot->len == len && memcmp(slot->src, src, len) == 0 && strcmp(slot->file, file) == 0) {
        return (mx_chunk_compiled_t) { .entry = slot->entry, .error = NULL };
    } else {
        char *text = mx_mem_alloc((size_t)len + 1);
        memcpy(text, src, len);
        text[len] = '\0';
        mx_unit_t *outer = vm->unit;
        vm->unit = mx_unit_new(vm);
        const char *file_copy = mx_ir_strdup(vm, file);
        mx_scratch_push(vm, &vm->arenas.scratch);
        mx_parse_compiled_t got = mx_parse_chunk(vm, text, len, file_copy);
        mx_scratch_pop(vm);
        mx_arena_reset(&vm->arenas.scratch);
        mx_gc_note_bytes(vm, mx_unit_bytes(vm->unit));
        vm->unit = outer;
        if (got.entry != NULL && len <= MX_CHUNK_CACHE_MAX_LEN) {
            mx_mem_free(slot->src);
            *slot = (mx_chunk_cache_t) {
                .src = text,
                .file = file_copy,
                .entry = got.entry,
                .unit = got.entry->func->unit,
                .len = len,
                .hash = hash,
            };
        } else {
            mx_mem_free(text);
        }
        return (mx_chunk_compiled_t) { .entry = got.entry, .error = got.error };
    }
}

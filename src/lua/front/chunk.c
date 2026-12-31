
#include "chunk.h"
#include "parse.h"
#include "../../ir/ir.h"
#include "../../ir/scratch.h"
#include "../../run/unit.h"
#include "../../vm/gc.h"

uint32_t mx_chunk_hash(const char *src, uint32_t len) {
    uint64_t h = (MX_VM_FNV_OFFSET ^ (uint64_t)len) * MX_VM_HASH_MULT;
    uint64_t word = 0;
    if (len < sizeof(word)) {
        memcpy(&word, src, len);
    } else {
        uint32_t stride = (len / 8192 + 1) * (uint32_t)sizeof(word);
        for (uint32_t i = 0; i + sizeof(word) <= len; i += stride) {
            memcpy(&word, src + i, sizeof(word));
            h = (h ^ word) * MX_VM_HASH_MULT;
            h ^= h >> 32;
        }
        memcpy(&word, src + len - sizeof(word), sizeof(word));
    }
    h = (h ^ word) * MX_VM_HASH_MULT;
    return (uint32_t)(h >> 32);
}

void mx_chunk_text_drop(mx_unit_t *unit) {
    mx_mem_free(unit->text);
    unit->text = NULL;
    unit->source = NULL;
}

void mx_chunk_slot_drop(mx_chunk_cache_t *slot) {
    if (slot->unit != NULL && slot->src != slot->file) {
        mx_chunk_text_drop(slot->unit);
    }
}

mx_chunk_compiled_t mx_chunk_compile(mx_t *vm, const char *src, uint32_t len, const char *file) {
    return mx_chunk_compile_owned(vm, src, len, file, NULL);
}

mx_chunk_compiled_t mx_chunk_compile_owned(mx_t *vm, const char *src, uint32_t len, const char *file, mx_str_t *owner) {
    uint32_t hash = mx_chunk_hash(src, len);
    mx_chunk_cache_t *slot = &vm->chunk_cache[hash & (MX_VM_CHUNK_CACHE - 1)];
    if (slot->entry != NULL && slot->hash == hash && slot->len == len && memcmp(slot->src, src, len) == 0 && strcmp(slot->file, file) == 0) {
        return (mx_chunk_compiled_t) { .entry = slot->entry, .error = NULL };
    } else {
        mx_unit_t *outer = vm->unit;
        vm->unit = mx_unit_new(vm);
        const char *text;
        if (len > MX_CHUNK_INLINE_MAX && owner != NULL) {
            text = src;
            vm->unit->source = owner;
            vm->has_sources = true;
        } else {
            char *copy;
            if (len <= MX_CHUNK_INLINE_MAX) {
                vm->unit->arena.next_bytes = MX_UNIT_ARENA_FIRST * 2;
                copy = mx_ir_alloc_bytes(vm, (size_t)len + 1);
            } else {
                copy = mx_mem_alloc((size_t)len + 1);
                vm->unit->text = copy;
            }
            memcpy(copy, src, len);
            copy[len] = '\0';
            text = copy;
        }
        const char *file_copy;
        if (file == src) {
            file_copy = text;
        } else {
            file_copy = mx_ir_strdup(vm, file);
        }
        mx_scratch_push(vm);
        mx_parse_compiled_t got = mx_parse_chunk(vm, text, len, file_copy);
        mx_scratch_pop(vm);
        mx_arena_reset(&vm->arenas.scratch);
        if (len > MX_CHUNK_CACHE_MAX_LEN) {
            vm->scratch->idle = 0;
            vm->scratch->is_large = true;
        }
        mx_unit_t *unit = vm->unit;
        mx_gc_note_bytes(vm, mx_unit_bytes(unit));
        vm->unit = outer;
        if (got.entry != NULL && len <= MX_CHUNK_CACHE_MAX_LEN) {
            mx_chunk_slot_drop(slot);
            *slot = (mx_chunk_cache_t) {
                .src = text,
                .file = file_copy,
                .entry = got.entry,
                .unit = unit,
                .len = len,
                .hash = hash,
            };
        } else if (file_copy != text) {
            mx_chunk_text_drop(unit);
        }
        return (mx_chunk_compiled_t) { .entry = got.entry, .error = got.error };
    }
}

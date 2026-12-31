
#include "scratch.h"
#include "ir.h"
#include "../value/string.h"

const char *const mx_scratch_fixed_texts[MX_SCRATCH_FIXED_COUNT] = {
    [MX_SCRATCH_FIXED_ENV] = "_ENV",
    [MX_SCRATCH_FIXED_BREAK] = "break",
    [MX_SCRATCH_FIXED_SELF] = "self",
    [MX_SCRATCH_FIXED_PACK] = MX_IR_HIDDEN_PACK_NAME,
    [MX_SCRATCH_FIXED_INDEX] = "integer index",
    [MX_SCRATCH_FIXED_UNKNOWN] = "?",
    [MX_SCRATCH_FIXED_ALL] = "*",
    [MX_SCRATCH_FIXED_STATE] = "(for state)",
    [MX_SCRATCH_FIXED_ITERATOR] = "for iterator",
};

const mx_scratch_name_t mx_scratch_blank = { .bound = UINT32_MAX };

void mx_scratch_init(mx_t *vm) {
    mx_scratch_t *c = mx_mem_calloc(sizeof(mx_scratch_t));
    c->held = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
    c->temp = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
    c->text = mx_str_new();
    c->first_cap = MX_SCRATCH_INTERN_FIRST;
    for (mx_scratch_fixed_t f = 0; f < MX_SCRATCH_FIXED_COUNT; f++) {
        const char *text = mx_scratch_fixed_texts[f];
        size_t len = strlen(text);
        mx_scratch_name_t *name = mx_mem_alloc(sizeof(mx_scratch_name_t) + len + 1);
        *name = (mx_scratch_name_t) { .hash = mx_str_hashn(text, len), .len = (uint32_t)len };
        memcpy(name->text, text, len + 1);
        size_t at = name->hash & (MX_SCRATCH_INTERN_FIRST - 1);
        while (c->first[at] != NULL) {
            at = (at + 1) & (MX_SCRATCH_INTERN_FIRST - 1);
        }
        c->first[at] = name;
        c->fixed[f] = name;
    }
    vm->scratch = c;
}

void mx_scratch_free(mx_t *vm) {
    for (mx_scratch_fixed_t f = 0; f < MX_SCRATCH_FIXED_COUNT; f++) {
        mx_mem_free(vm->scratch->fixed[f]);
    }
    mx_str_free(vm->scratch->text);
    mx_mem_free(vm->scratch->words.ptr);
    mx_arena_free(&vm->scratch->held);
    mx_arena_free(&vm->scratch->temp);
    mx_mem_free(vm->scratch);
    vm->scratch = NULL;
}

void mx_scratch_push(mx_t *vm) {
    size_t cap = vm->scratch->first_cap;
    mx_scratch_name_t **slots = mx_arena_alloc(&vm->scratch->held, sizeof(mx_scratch_name_t *) * cap);
    memcpy(slots, vm->scratch->first, sizeof(mx_scratch_name_t *) * cap);
    if (vm->scratch->has_recent) {
        memset(vm->scratch->recent, 0, sizeof(vm->scratch->recent));
        vm->scratch->has_recent = false;
    }
    for (mx_scratch_fixed_t f = 0; f < MX_SCRATCH_FIXED_COUNT; f++) {
        vm->scratch->fixed[f]->state = mx_scratch_blank.state;
    }
    mx_scratch_words_open(vm);
    vm->scratch->intern.slots = slots;
    vm->scratch->intern.used = MX_SCRATCH_FIXED_COUNT;
    vm->scratch->intern.cap = cap;
}

void mx_scratch_pop(mx_t *vm) {
    mx_arena_reset(&vm->scratch->held);
    mx_arena_reset(&vm->scratch->temp);
    vm->scratch->intern = (mx_scratch_intern_t) {};
    if (mx_str_cap(vm->scratch->text) > MX_SCRATCH_TEXT_MAX) {
        mx_str_free(vm->scratch->text);
        vm->scratch->text = mx_str_new();
    }
}

void mx_scratch_trim(mx_t *vm) {
    mx_scratch_t *c = vm->scratch;
    c->idle += 1;
    if (c->is_large && c->idle >= MX_SCRATCH_IDLE_MAX) {
        mx_arena_trim(&c->held);
        mx_arena_trim(&c->temp);
        mx_arena_trim(&vm->arenas.scratch);
        c->is_large = false;
    }
}

const char *mx_scratch_intern_range(mx_t *vm, const char *str, size_t len) {
    mx_scratch_t *c = vm->scratch;
    uint32_t hash = mx_str_hashn(str, len);
    size_t mask = c->intern.cap - 1;
    size_t i = hash & mask;
    while (c->intern.slots[i] != NULL) {
        const mx_scratch_name_t *have = c->intern.slots[i];
        if (have->hash == hash && have->len == len && mx_str_is_same(have->text, str, (uint32_t)len)) {
            return have->text;
        }
        i = (i + 1) & mask;
    }
    mx_scratch_name_t *name = mx_arena_alloc(&c->held, sizeof(mx_scratch_name_t) + len + 1);
    *name = (mx_scratch_name_t) { .hash = hash, .len = (uint32_t)len, .bound = UINT32_MAX };
    memcpy(name->text, str, len);
    name->text[len] = '\0';
    c->intern.slots[i] = name;
    c->intern.used += 1;
    if (c->intern.used * 4 > c->intern.cap * 3) {
        size_t cap = c->intern.cap * 2;
        mx_scratch_name_t **slots = mx_arena_alloc(&c->held, sizeof(mx_scratch_name_t *) * cap);
        memset(slots, 0, sizeof(mx_scratch_name_t *) * cap);
        for (size_t k = 0; k < c->intern.cap; k++) {
            if (c->intern.slots[k] != NULL) {
                size_t at = c->intern.slots[k]->hash & (cap - 1);
                while (slots[at] != NULL) {
                    at = (at + 1) & (cap - 1);
                }
                slots[at] = c->intern.slots[k];
            }
        }
        c->intern = (mx_scratch_intern_t) {
            .slots = slots,
            .used = c->intern.used,
            .cap = cap,
        };
    }
    return name->text;
}

const char *mx_scratch_intern(mx_t *vm, const char *str) {
    return mx_scratch_intern_range(vm, str, strlen(str));
}

const char *mx_scratch_intern_name(mx_t *vm, const char *str, size_t len) {
    const mx_scratch_name_t **recent = &vm->scratch->recent[((uint8_t)str[0] ^ (len * 8 - 8)) & (MX_SCRATCH_RECENT - 1)];
    const mx_scratch_name_t *have = *recent;
    if (have != NULL && have->len == len && have->text[0] == str[0] && (len == 1 || mx_str_is_same(have->text, str, (uint32_t)len))) {
        return have->text;
    } else {
        const char *text = mx_scratch_intern_range(vm, str, len);
        *recent = mx_scratch_name_of(text);
        vm->scratch->has_recent = true;
        return text;
    }
}

void mx_scratch_words_open(mx_t *vm) {
    vm->scratch->words.len = 0;
    mx_scratch_word(vm, 0);
}

uint32_t mx_scratch_word(mx_t *vm, uint64_t bits) {
    mx_scratch_words_t *words = &vm->scratch->words;
    if (words->len == words->cap) {
        words->cap = words->cap * 2 + 64;
        words->ptr = mx_mem_realloc(words->ptr, sizeof(uint64_t) * words->cap);
    }
    words->ptr[words->len] = bits;
    words->len += 1;
    return words->len - 1;
}

void mx_scratch_words_seal(mx_t *vm) {
    const mx_scratch_words_t *words = &vm->scratch->words;
    uint64_t *kept = mx_ir_alloc(vm, sizeof(uint64_t) * words->len);
    memcpy(kept, words->ptr, sizeof(uint64_t) * words->len);
    vm->unit->words = kept;
}

const char *mx_scratch_keep(mx_t *vm, const char *text, size_t len) {
    uint8_t *kept = mx_ir_alloc_bytes(vm, sizeof(uint32_t) + len + 1);
    char *name = (char *)kept + sizeof(uint32_t);
    uint32_t word = mx_scratch_word(vm, (uint64_t)(uintptr_t)name);
    memcpy(kept, &word, sizeof(word));
    memcpy(name, text, len);
    name[len] = '\0';
    return name;
}

void *mx_scratch_alloc(mx_t *vm, size_t size) {
    return mx_arena_alloc(&vm->scratch->temp, size);
}

void *mx_scratch_resize(mx_t *vm, const void *ptr, size_t size, size_t grown) {
    void *out = mx_arena_alloc(&vm->scratch->held, grown);
    if (size != 0) {
        memcpy(out, ptr, size);
    }
    return out;
}

mx_arena_mark_t mx_scratch_mark(mx_t *vm) {
    return mx_arena_mark(&vm->scratch->temp);
}

void mx_scratch_release(mx_t *vm, mx_arena_mark_t mark) {
    mx_arena_release(&vm->scratch->temp, mark);
}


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

void mx_scratch_init(mx_t *vm) {
    mx_scratch_t *c = mx_mem_calloc(sizeof(mx_scratch_t));
    c->held = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
    c->temp = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
    c->text = mx_str_new();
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
    mx_arena_free(&vm->scratch->held);
    mx_arena_free(&vm->scratch->temp);
    mx_mem_free(vm->scratch);
    vm->scratch = NULL;
}

void mx_scratch_push(mx_t *vm) {
    mx_scratch_name_t **slots = mx_arena_alloc(&vm->scratch->held, sizeof(mx_scratch_name_t *) * MX_SCRATCH_INTERN_FIRST);
    memcpy(slots, vm->scratch->first, sizeof(mx_scratch_name_t *) * MX_SCRATCH_INTERN_FIRST);
    for (mx_scratch_fixed_t f = 0; f < MX_SCRATCH_FIXED_COUNT; f++) {
        mx_scratch_name_t *name = vm->scratch->fixed[f];
        name->lit = mx_obj_of_nil();
        name->kept = NULL;
        name->bound = UINT32_MAX;
        name->used_fn = 0;
        name->used_at = 0;
    }
    vm->scratch->intern = (mx_scratch_intern_t) {
        .slots = slots,
        .used = MX_SCRATCH_FIXED_COUNT,
        .cap = MX_SCRATCH_INTERN_FIRST,
    };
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

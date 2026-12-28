
#include "scratch.h"
#include "../value/string.h"

void mx_scratch_init(mx_t *vm) {
    vm->scratch = mx_mem_calloc(sizeof(mx_scratch_t));
    vm->scratch->held = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
    vm->scratch->temp = mx_arena_new(false, MX_ARENA_CHUNK_BYTES);
}

void mx_scratch_free(mx_t *vm) {
    mx_arena_free(&vm->scratch->held);
    mx_arena_free(&vm->scratch->temp);
    mx_mem_free(vm->scratch);
    vm->scratch = NULL;
}

void mx_scratch_push(mx_t *vm) {
    mx_scratch_name_t **slots = mx_arena_alloc(&vm->scratch->held, sizeof(mx_scratch_name_t *) * MX_SCRATCH_INTERN_FIRST);
    memset(slots, 0, sizeof(mx_scratch_name_t *) * MX_SCRATCH_INTERN_FIRST);
    vm->scratch->intern = (mx_scratch_intern_t) {
        .slots = slots,
        .cap = MX_SCRATCH_INTERN_FIRST,
    };
}

void mx_scratch_pop(mx_t *vm) {
    mx_arena_reset(&vm->scratch->held);
    mx_arena_reset(&vm->scratch->temp);
    vm->scratch->intern = (mx_scratch_intern_t) {};
}

const char *mx_scratch_intern_range(mx_t *vm, const char *str, size_t len) {
    mx_scratch_t *c = vm->scratch;
    uint32_t hash = mx_str_hashn(str, len);
    size_t mask = c->intern.cap - 1;
    size_t i = hash & mask;
    while (c->intern.slots[i] != NULL) {
        const mx_scratch_name_t *have = c->intern.slots[i];
        if (have->hash == hash && have->len == len && memcmp(have->text, str, len) == 0) {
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

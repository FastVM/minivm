
#pragma once

#if !defined(MX_HEADER_IR_SCRATCH)
#define MX_HEADER_IR_SCRATCH

#include "../vm/vm.h"

#define MX_SCRATCH_INTERN_FIRST 32
#define MX_SCRATCH_RECENT 32
#define MX_SCRATCH_TEXT_MAX 4096
#define MX_SCRATCH_IDLE_MAX 8

typedef uint8_t mx_scratch_fixed_t;
enum {
    MX_SCRATCH_FIXED_ENV,
    MX_SCRATCH_FIXED_BREAK,
    MX_SCRATCH_FIXED_SELF,
    MX_SCRATCH_FIXED_PACK,
    MX_SCRATCH_FIXED_INDEX,
    MX_SCRATCH_FIXED_UNKNOWN,
    MX_SCRATCH_FIXED_ALL,
    MX_SCRATCH_FIXED_STATE,
    MX_SCRATCH_FIXED_ITERATOR,
    MX_SCRATCH_FIXED_COUNT,
};

typedef struct mx_scratch_intern_t mx_scratch_intern_t;
typedef struct mx_scratch_name_t mx_scratch_name_t;
typedef struct mx_scratch_words_t mx_scratch_words_t;
typedef struct mx_scratch_state_t mx_scratch_state_t;

struct mx_scratch_state_t {
    uint64_t bits[5];
};

struct mx_scratch_name_t {
    union {
        struct {
            mx_obj_t lit;
            const char *kept;
            uint32_t word;
            uint32_t bound;
            uint32_t used_fn;
            uint32_t used_at;
        };
        mx_scratch_state_t state;
    };
    uint32_t hash;
    uint32_t len;
    char text[];
};

_Static_assert(sizeof(mx_scratch_state_t) == offsetof(mx_scratch_name_t, hash), "the state of a name covers what a compile changes");

struct mx_scratch_words_t {
    uint64_t *ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_scratch_intern_t {
    mx_scratch_name_t **slots;
    size_t used;
    size_t cap;
};

struct mx_scratch_t {
    mx_arena_t held;
    mx_arena_t temp;
    mx_scratch_intern_t intern;
    mx_scratch_words_t words;
    mx_str_t *text;
    mx_scratch_name_t *fixed[MX_SCRATCH_FIXED_COUNT];
    size_t first_cap;
    mx_scratch_name_t *first[MX_SCRATCH_INTERN_FIRST];
    const mx_scratch_name_t *recent[MX_SCRATCH_RECENT];
    uint32_t idle;
    bool is_large: 1;
    bool has_recent: 1;
};

extern const char *const mx_scratch_fixed_texts[MX_SCRATCH_FIXED_COUNT];
extern const mx_scratch_name_t mx_scratch_blank;

static inline mx_scratch_name_t *mx_scratch_name_of(const char *text) {
    return (mx_scratch_name_t *)((uintptr_t)text - offsetof(mx_scratch_name_t, text));
}

static inline const char *mx_scratch_fixed(const mx_t *vm, mx_scratch_fixed_t name) {
    return vm->scratch->fixed[name]->text;
}

void mx_scratch_init(mx_t *vm);
void mx_scratch_free(mx_t *vm);
void mx_scratch_push(mx_t *vm);
void mx_scratch_pop(mx_t *vm);
void mx_scratch_trim(mx_t *vm);
void *mx_scratch_alloc(mx_t *vm, size_t size);
void *mx_scratch_resize(mx_t *vm, const void *ptr, size_t size, size_t grown);
mx_arena_mark_t mx_scratch_mark(mx_t *vm);
void mx_scratch_release(mx_t *vm, mx_arena_mark_t mark);
const char *mx_scratch_intern_range(mx_t *vm, const char *str, size_t len);
const char *mx_scratch_intern(mx_t *vm, const char *str);
const char *mx_scratch_intern_name(mx_t *vm, const char *str, size_t len);
void mx_scratch_words_open(mx_t *vm);
uint32_t mx_scratch_word(mx_t *vm, uint64_t bits);
void mx_scratch_words_seal(mx_t *vm);
const char *mx_scratch_keep(mx_t *vm, const char *text, size_t len);

#endif

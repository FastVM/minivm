
#pragma once

#if !defined(MX_HEADER_VALUE_STRING)
#define MX_HEADER_VALUE_STRING

#include "../vm/vm.h"

#define MX_STR_INT_DIGITS 24
#define MX_STR_ROPE_STACK 64
#define MX_STR_SSO_CAP 15
#define MX_STR_POOL_MIN_SHIFT 4
#define MX_STR_POOL_CLASSES 9
#define MX_STR_FLOAT_CAP 48
#define MX_STR_FORMAT_STAGE 256
#define MX_STR_DEBUG_KEY_CAP 64
#define MX_STR_EXACT_FLOAT_MAX 9007199254740992.0
#define MX_STR_SHORT_MIN 1e-4
#define MX_STR_SHORT_MAX 1e15
#define MX_STR_FLAT_CONCAT_MAX 256
#define MX_STR_LEN_MAX INT32_MAX
#define MX_STR_JOIN_LARGE ((uint64_t)1 << 20)
#define MX_STR_CACHE_MAX 23
#define MX_STR_CACHE_SHIFT 48

typedef struct mx_str_rope_t mx_str_rope_t;
typedef struct mx_str_debug_t mx_str_debug_t;
typedef struct mx_str_payload_t mx_str_payload_t;

typedef struct mx_str_staged_t mx_str_staged_t;

struct mx_str_staged_t {
    size_t len;
    size_t taken;
};

struct mx_str_payload_t {
    char *data;
    uint32_t cap;
};

struct mx_str_rope_t {
    mx_str_t *left;
    mx_str_t *right;
};

struct mx_str_t {
    mx_obj_head_t head;
    uint32_t len;
    char *buf;
    uint32_t hash;
    uint32_t look;
    bool is_pooled: 1;
    bool is_rope: 1;
    bool is_interned: 1;
    bool is_sso: 1;
    bool is_gc: 1;
    bool is_tail: 1;
    bool is_kept: 1;
    uint32_t cap;
    union {
        mx_str_rope_t rope;
        char small[MX_STR_SSO_CAP + 1];
    };
};

#define MX_STR_TAIL_HEADER (offsetof(mx_str_t, look) + sizeof(uint32_t) + 1)
_Static_assert(MX_STR_TAIL_HEADER <= offsetof(mx_str_t, cap), "tail bytes follow the flags");

static inline size_t mx_str_tail_bytes(uint32_t len) {
    size_t bytes = MX_STR_TAIL_HEADER + (size_t)len + 1;
    if (bytes < offsetof(mx_str_t, small)) {
        return offsetof(mx_str_t, small);
    } else {
        return bytes;
    }
}

static inline uint32_t mx_str_cap(const mx_str_t *buf) {
    if (buf->is_tail) {
        return buf->len + 1;
    } else {
        return buf->cap;
    }
}

struct mx_str_debug_t {
    mx_str_debug_t *next;
    mx_obj_t value;
};

static inline void mx_str_copy(char *dst, const char *src, uint32_t n) {
    if (n > 16) {
        memcpy(dst, src, n);
    } else if (n >= 8) {
        memcpy(dst, src, 8);
        memcpy(dst + n - 8, src + n - 8, 8);
    } else if (n >= 4) {
        memcpy(dst, src, 4);
        memcpy(dst + n - 4, src + n - 4, 4);
    } else if (n > 0) {
        dst[0] = src[0];
        dst[n / 2] = src[n / 2];
        dst[n - 1] = src[n - 1];
    }
}

static inline uint64_t mx_str_word(const char *at) {
    uint64_t word;
    memcpy(&word, at, sizeof(word));
    return word;
}

static inline uint32_t mx_str_half(const char *at) {
    uint32_t half;
    memcpy(&half, at, sizeof(half));
    return half;
}

static inline uint64_t mx_str_mix(const char *at, uint32_t n) {
    uint64_t a = 0;
    uint64_t b = 0;
    if (n >= 16) {
        a = mx_str_word(at) * MX_VM_HASH_MULT + mx_str_word(at + 8);
        b = mx_str_word(at + n - 8);
    } else if (n >= 8) {
        a = mx_str_word(at);
        b = mx_str_word(at + n - 8);
    } else if (n >= 4) {
        a = mx_str_half(at) | ((uint64_t)mx_str_half(at + n - 4) << 32);
    } else if (n > 0) {
        a = (uint8_t)at[0] | ((uint64_t)(uint8_t)at[n / 2] << 8) | ((uint64_t)(uint8_t)at[n - 1] << 16);
    }
    uint64_t mix = a * MX_VM_HASH_MULT + b;
    mix ^= mix >> 32;
    return (mix * MX_VM_HASH_MULT + n) * MX_VM_HASH_MULT;
}

static inline uint32_t mx_str_mix_hash(uint64_t mix) {
    uint32_t ret = (uint32_t)(mix >> 32);
    if (ret == 0) {
        return 1;
    } else {
        return ret;
    }
}

static inline uint32_t mx_str_hashn(const char *bytes, size_t len) {
    if (len <= MX_STR_CACHE_MAX) {
        return mx_str_mix_hash(mx_str_mix(bytes, (uint32_t)len));
    } else {
        uint32_t ret = MX_VM_FNV_OFFSET;
        for (size_t i = 0; i < len; i++) {
            ret ^= (uint8_t)bytes[i];
            ret *= MX_VM_FNV_PRIME;
        }
        if (ret == 0) {
            return 1;
        } else {
            return ret;
        }
    }
}

static inline size_t mx_str_cache_slot(uint64_t mix) {
    return (size_t)(mix >> 32) & (MX_VM_STR_CACHE - 1);
}

static inline uint64_t mx_str_cache_tag(uint64_t mix) {
    return (mix | (UINT64_C(1) << MX_STR_CACHE_SHIFT)) & ~((UINT64_C(1) << MX_STR_CACHE_SHIFT) - 1);
}

static inline bool mx_str_is_same(const char *a, const char *b, uint32_t n) {
    if (n > 24) {
        return memcmp(a, b, n) == 0;
    } else if (n >= 16) {
        return mx_str_word(a) == mx_str_word(b) && mx_str_word(a + 8) == mx_str_word(b + 8) && mx_str_word(a + n - 8) == mx_str_word(b + n - 8);
    } else if (n >= 8) {
        return mx_str_word(a) == mx_str_word(b) && mx_str_word(a + n - 8) == mx_str_word(b + n - 8);
    } else if (n >= 4) {
        return mx_str_half(a) == mx_str_half(b) && mx_str_half(a + n - 4) == mx_str_half(b + n - 4);
    } else {
        uint32_t i = 0;
        while (i < n && a[i] == b[i]) {
            i += 1;
        }
        return i == n;
    }
}

static inline uint32_t mx_str_content_hash(mx_str_t *buf) {
    if (buf->hash == 0) {
        buf->hash = mx_str_hashn(buf->buf, buf->len);
        buf->look = buf->hash;
    }
    return buf->hash;
}

extern const char mx_str_digit_pairs[200];

mx_str_t *mx_str_new(void);
mx_str_t *mx_str_from_cstr(const char *str);
void mx_str_free(mx_str_t *buf);
char *mx_str_release(mx_str_t *buf);
int32_t mx_str_pool_class(size_t bytes);
mx_str_payload_t mx_str_payload_alloc(size_t bytes);
void mx_str_payload_free(char *payload);
void mx_str_reserve(mx_str_t *buf, uint32_t need);

mx_str_t *mx_str_new_gc(mx_t *vm);
mx_str_t *mx_str_new_gc_sized(mx_t *vm, uint32_t len);
mx_str_t *mx_str_new_gc_vformat(mx_t *vm, const char *fmt, va_list ap);
mx_str_t *mx_str_cache_add(mx_t *vm, uint64_t mix, const char *bytes, uint32_t len) __attribute__((noinline));
mx_str_t *mx_str_from_cstr_gc(mx_t *vm, const char *str);
mx_str_t *mx_str_new_rope_gc(mx_t *vm, mx_str_t *l, mx_str_t *r);
mx_str_t *mx_str_int_new(mx_t *vm, int64_t v);
mx_str_t *mx_str_of_int(mx_t *vm, int64_t v);
mx_str_t *mx_str_concat_int(mx_t *vm, mx_str_t *s, int64_t v, bool is_int_first);
mx_str_t *mx_str_concat_around(mx_t *vm, const mx_str_t *l, int64_t v, const mx_str_t *r);
bool mx_str_can_join_slow(uint32_t a, uint32_t b);

static inline mx_str_t *mx_str_cache_get(mx_t *vm, const char *bytes, uint32_t len) {
    uint64_t mix = mx_str_mix(bytes, len);
    uint64_t bits = vm->str_cache[mx_str_cache_slot(mix)] ^ mx_str_cache_tag(mix);
    mx_str_t *have = (mx_str_t *)(uintptr_t)bits;
    if ((bits >> MX_STR_CACHE_SHIFT) == 0 && have->len == len && mx_str_is_same(have->buf, bytes, len)) {
        return have;
    } else {
        return mx_str_cache_add(vm, mix, bytes, len);
    }
}

static inline void mx_str_cache_adopt(mx_t *vm, mx_str_t *own) {
    vm->str_cache[own->hash & (MX_VM_STR_CACHE - 1)] = mx_str_cache_tag((uint64_t)own->hash << 32) | (uint64_t)(uintptr_t)own;
}

static inline bool mx_str_can_join(uint32_t a, uint32_t b) {
    if ((uint64_t)a + b < MX_STR_JOIN_LARGE) {
        return true;
    } else {
        return mx_str_can_join_slow(a, b);
    }
}

char *mx_str_sprintf(const char *fmt, ...);
char *mx_str_vsprintf(const char *fmt, va_list ap);
void mx_str_print(mx_str_t *buf, FILE *out);
void mx_str_flatten(mx_str_t *buf);

void mx_str_format(mx_str_t *buf, const char *fmt, ...);
void mx_str_vformat(mx_str_t *buf, const char *fmt, va_list ap);
bool mx_str_append(mx_str_t *buf, const char *data, uint32_t len);
void mx_str_append_byte(mx_str_t *buf, char c);
bool mx_str_from_codes(char *dst, const mx_obj_t *codes, size_t n);
mx_str_staged_t mx_str_stage(char *dst, size_t cap, const mx_obj_t *vals, size_t n);
uint32_t mx_str_int_len(int64_t v);
void mx_str_int_write(char *dst, int64_t v, uint32_t len);
uint32_t mx_str_int_digits(char *tmp, int64_t v);
void mx_str_append_int(mx_str_t *buf, int64_t v);
void mx_str_obj_debug(mx_str_t *out, size_t indent, const char *prefix, mx_obj_t value, mx_str_debug_t *link);
void mx_str_obj_debug_table(mx_str_t *out, size_t indent, mx_obj_table_t *tbl, mx_str_debug_t *next);
void mx_str_object_tostring(mx_t *vm, mx_str_t *buf, mx_obj_t value);
int32_t mx_str_float_short(char *tmp, double n);
int32_t mx_str_float_fixed(char *tmp, bool is_neg, int64_t s, uint32_t k);
int32_t mx_str_float_digits(char *tmp, double n);
void mx_str_number(mx_str_t *out, double n);
void mx_str_float(mx_str_t *out, double n);
void mx_str_indent(mx_str_t *out, size_t indent, const char *prefix);
void mx_str_print_lit(mx_str_t *out, mx_obj_t value);

static inline mx_str_t *mx_str_flat(mx_str_t *buf) {
    if (buf->is_rope) {
        mx_str_flatten(buf);
    }
    return buf;
}

#endif

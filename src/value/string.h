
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

typedef struct mx_str_rope_t mx_str_rope_t;
typedef struct mx_str_debug_t mx_str_debug_t;
typedef struct mx_str_payload_t mx_str_payload_t;
typedef union mx_str_cache_key_t mx_str_cache_key_t;

union mx_str_cache_key_t {
    char bytes[24];
    uint64_t words[3];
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

#define MX_STR_TAIL_HEADER (offsetof(mx_str_t, hash) + sizeof(uint32_t) + 1)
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

static inline uint32_t mx_str_hashn(const char *bytes, size_t len) {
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

static inline uint32_t mx_str_content_hash(mx_str_t *buf) {
    if (buf->hash == 0) {
        buf->hash = mx_str_hashn(buf->buf, buf->len);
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
mx_str_t *mx_str_cache_get(mx_t *vm, const char *bytes, uint32_t len);
mx_str_t *mx_str_from_cstr_gc(mx_t *vm, const char *str);
mx_str_t *mx_str_new_rope_gc(mx_t *vm, mx_str_t *l, mx_str_t *r);
mx_str_t *mx_str_int_new(mx_t *vm, int64_t v);
mx_str_t *mx_str_of_int(mx_t *vm, int64_t v);
mx_str_t *mx_str_concat_int(mx_t *vm, mx_str_t *s, int64_t v, bool is_int_first);

char *mx_str_sprintf(const char *fmt, ...);
char *mx_str_vsprintf(const char *fmt, va_list ap);
void mx_str_print(mx_str_t *buf, FILE *out);
void mx_str_flatten(mx_str_t *buf);

void mx_str_format(mx_str_t *buf, const char *fmt, ...);
void mx_str_vformat(mx_str_t *buf, const char *fmt, va_list ap);
bool mx_str_append(mx_str_t *buf, const char *data, uint32_t len);
void mx_str_append_byte(mx_str_t *buf, char c);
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

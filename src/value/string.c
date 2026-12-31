
#include "string.h"
#include "kind.h"
#include "num.h"
#include "obj.h"
#include "table.h"
#include "../vm/gc.h"

bool mx_str_from_codes(char *dst, const mx_obj_t *codes, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (!mx_obj_is_int(codes[i]) || (uint64_t)mx_obj_get_int(codes[i]) > UINT8_MAX) {
            return false;
        }
        dst[i] = (char)mx_obj_get_int(codes[i]);
    }
    return true;
}

int32_t mx_str_pool_class(size_t bytes) {
    size_t sz = (size_t)1 << MX_STR_POOL_MIN_SHIFT;
    int32_t cls = 0;
    while (sz < bytes) {
        sz <<= 1;
        cls += 1;
        if (cls >= MX_STR_POOL_CLASSES) {
            return -1;
        }
    }
    return cls;
}

mx_str_payload_t mx_str_payload_alloc(size_t bytes) {
    int32_t cls = mx_str_pool_class(bytes);
    if (cls < 0) {
        char *data = mx_mem_alloc(bytes);
        mx_gc_advise_huge(data, bytes);
        return (mx_str_payload_t) { .data = data, .cap = (uint32_t)bytes };
    } else {
        size_t sz = (size_t)1 << (cls + MX_STR_POOL_MIN_SHIFT);
        return (mx_str_payload_t) { .data = mx_mem_alloc(sz), .cap = (uint32_t)sz };
    }
}

void mx_str_payload_free(char *payload) {
    mx_mem_free(payload);
}

void mx_str_reserve(mx_str_t *buf, uint32_t need) {
    bool have = need <= mx_str_cap(buf) && buf->buf != NULL;
    if (!have && need <= MX_STR_SSO_CAP && !buf->is_rope && (buf->buf == NULL || buf->is_sso)) {
        buf->buf = buf->small;
        buf->cap = MX_STR_SSO_CAP;
        buf->is_sso = true;
    } else if (!have) {
        if (buf->is_gc) {
            mx_gc_note_final_owned(&buf->head);
        }
        uint64_t ncap = 16;
        while (ncap < (uint64_t)need) {
            ncap <<= 1;
        }
        if (ncap > UINT32_MAX) {
            ncap = UINT32_MAX;
        }
        if (buf->is_tail) {
            mx_str_payload_t got = mx_str_payload_alloc((size_t)ncap);
            memcpy(got.data, buf->buf, (size_t)buf->len + 1);
            buf->buf = got.data;
            buf->cap = got.cap;
            buf->is_tail = false;
        } else if (buf->is_sso) {
            mx_str_payload_t got = mx_str_payload_alloc((size_t)ncap);
            size_t copy;
            if (buf->len < MX_STR_SSO_CAP) {
                copy = buf->len + 1;
            } else {
                copy = MX_STR_SSO_CAP + 1;
            }
            memcpy(got.data, buf->small, copy);
            buf->buf = got.data;
            buf->is_sso = false;
            buf->cap = got.cap;
        } else if (buf->buf != NULL
            && mx_str_pool_class((size_t)ncap) < 0
            && mx_str_pool_class((size_t)buf->cap) < 0) {
            buf->buf = mx_mem_realloc(buf->buf, (size_t)ncap);
            buf->cap = (uint32_t)ncap;
        } else {
            mx_str_payload_t got = mx_str_payload_alloc((size_t)ncap);
            if (buf->buf != NULL) {
                size_t copy;
                if (buf->len < buf->cap) {
                    copy = (size_t)buf->len + 1;
                } else {
                    copy = buf->len;
                }
                memcpy(got.data, buf->buf, copy);
                if ((size_t)buf->len < (size_t)got.cap) {
                    got.data[buf->len] = '\0';
                }
                mx_str_payload_free(buf->buf);
            }
            buf->buf = got.data;
            buf->cap = got.cap;
        }
    }
}

void mx_str_free(mx_str_t *buf) {
    if (buf->buf != NULL && !buf->is_sso) {
        mx_str_payload_free(buf->buf);
    }
    mx_mem_free(buf);
}

void mx_str_print(mx_str_t *buf, FILE *out) {
    mx_str_flat(buf);
    fwrite(buf->buf, 1, buf->len, out);
}

char *mx_str_release(mx_str_t *buf) {
    mx_str_flat(buf);
    char *data = mx_mem_alloc(buf->len + 1);
    memcpy(data, buf->buf, buf->len);
    data[buf->len] = '\0';
    mx_str_free(buf);
    return data;
}

void mx_str_vformat(mx_str_t *buf, const char *fmt, va_list ap) {
    if (buf->buf == NULL) {
        mx_str_reserve(buf, 16);
    }
    char stage[MX_STR_FORMAT_STAGE];
    va_list ap_copy;
    va_copy(ap_copy, ap);
    int32_t written = vsnprintf(stage, sizeof(stage), fmt, ap_copy);
    va_end(ap_copy);
    if (written >= 0 && (size_t)written < sizeof(stage)) {
        mx_str_append(buf, stage, (uint32_t)written);
    } else if (written >= 0) {
        mx_str_reserve(buf, buf->len + (uint32_t)written + 1);
        vsnprintf(&buf->buf[buf->len], (size_t)written + 1, fmt, ap);
        buf->len += (uint32_t)written;
    }
}

void mx_str_flatten(mx_str_t *buf) {
    if (buf->is_rope) {
        char sso_stage[MX_STR_SSO_CAP + 1];
        bool to_sso = buf->len <= MX_STR_SSO_CAP;
        char *data;
        uint32_t data_cap;
        if (to_sso) {
            data = sso_stage;
            data_cap = 0;
        } else {
            if (buf->is_gc) {
                mx_gc_note_final_owned(&buf->head);
            }
            mx_str_payload_t got = mx_str_payload_alloc((size_t)buf->len + 1);
            data = got.data;
            data_cap = got.cap;
        }
        size_t w = 0;
        mx_str_t *small_stack[MX_STR_ROPE_STACK];
        mx_str_t **stack = small_stack;
        size_t stack_cap = MX_STR_ROPE_STACK;
        size_t depth = 0;
        mx_str_t *node = buf;
        bool done = false;
        while (!done) {
            if (node->is_rope) {
                if (depth == stack_cap) {
                    if (stack == small_stack) {
                        stack = mx_mem_alloc(sizeof(small_stack) * 2);
                        memcpy(stack, small_stack, sizeof(small_stack));
                    } else {
                        stack = mx_mem_realloc(stack, sizeof(mx_str_t *) * stack_cap * 2);
                    }
                    stack_cap *= 2;
                }
                stack[depth] = node->rope.right;
                depth += 1;
                node = node->rope.left;
            } else {
                memcpy(&data[w], node->buf, node->len);
                w += node->len;
                if (depth == 0) {
                    done = true;
                } else {
                    depth -= 1;
                    node = stack[depth];
                }
            }
        }
        if (stack != small_stack) {
            mx_mem_free(stack);
        }
        data[buf->len] = '\0';
        if (to_sso) {
            buf->is_rope = false;
            memcpy(buf->small, sso_stage, (size_t)buf->len + 1);
            buf->buf = buf->small;
            buf->cap = MX_STR_SSO_CAP;
            buf->is_sso = true;
            buf->is_pooled = false;
        } else {
            buf->buf = data;
            buf->cap = data_cap;
            buf->is_pooled = false;
            buf->is_rope = false;
            buf->rope.left = NULL;
            buf->rope.right = NULL;
        }
    }
}

mx_str_t *mx_str_new(void) {
    mx_str_t *ret = mx_mem_alloc(sizeof(mx_str_t));
    *ret = (mx_str_t) {
        .head = (mx_obj_head_t) {
            .kind = MX_KIND_STRING,
        },
    };
    mx_str_reserve(ret, 1);
    ret->buf[0] = '\0';
    return ret;
}

void mx_str_format(mx_str_t *buf, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    mx_str_vformat(buf, fmt, ap);
    va_end(ap);
}

bool mx_str_append(mx_str_t *buf, const char *data, uint32_t len) {
    uint64_t need = (uint64_t)buf->len + (uint64_t)len + 1;
    bool fits = need <= UINT32_MAX;
    if (fits) {
        if (need > mx_str_cap(buf) || buf->buf == NULL) {
            mx_str_reserve(buf, (uint32_t)need);
        }
        memcpy(&buf->buf[buf->len], data, len);
        buf->len += len;
        buf->buf[buf->len] = '\0';
    }
    return fits;
}

void mx_str_append_byte(mx_str_t *buf, char c) {
    mx_str_reserve(buf, buf->len + 2);
    buf->buf[buf->len] = c;
    buf->len += 1;
    buf->buf[buf->len] = '\0';
}

const char mx_str_digit_pairs[200] =
    "00010203040506070809"
    "10111213141516171819"
    "20212223242526272829"
    "30313233343536373839"
    "40414243444546474849"
    "50515253545556575859"
    "60616263646566676869"
    "70717273747576777879"
    "80818283848586878889"
    "90919293949596979899";

uint32_t mx_str_int_len(int64_t v) {
    uint32_t len;
    uint64_t u;
    if (v < 0) {
        len = 2;
        u = UINT64_C(0) - (uint64_t)v;
    } else {
        len = 1;
        u = (uint64_t)v;
    }
    while (u >= 10000) {
        u /= 10000;
        len += 4;
    }
    if (u >= 1000) {
        return len + 3;
    } else if (u >= 100) {
        return len + 2;
    } else if (u >= 10) {
        return len + 1;
    } else {
        return len;
    }
}

void mx_str_int_write(char *dst, int64_t v, uint32_t len) {
    uint32_t at = len;
    uint64_t u;
    if (v < 0) {
        dst[0] = '-';
        u = UINT64_C(0) - (uint64_t)v;
    } else {
        u = (uint64_t)v;
    }
    while (u >= 100) {
        uint64_t q = u / 100;
        uint32_t r = (uint32_t)(u - q * 100);
        at -= 2;
        memcpy(dst + at, mx_str_digit_pairs + 2 * r, 2);
        u = q;
    }
    if (u >= 10) {
        memcpy(dst + at - 2, mx_str_digit_pairs + 2 * u, 2);
    } else {
        dst[at - 1] = (char)('0' + (uint32_t)u);
    }
}

mx_str_staged_t mx_str_stage(char *dst, size_t cap, const mx_obj_t *vals, size_t n) {
    mx_str_staged_t staged = (mx_str_staged_t) {};
    while (staged.taken < n) {
        mx_obj_t v = mx_obj_load(&vals[staged.taken]);
        uint32_t len;
        if (mx_obj_is_int(v)) {
            len = mx_str_int_len(mx_obj_get_int(v));
        } else {
            len = mx_obj_get_string_raw(v)->len;
        }
        if (len > cap - staged.len) {
            break;
        } else if (mx_obj_is_int(v)) {
            mx_str_int_write(dst + staged.len, mx_obj_get_int(v), len);
        } else {
            mx_str_copy(dst + staged.len, mx_obj_get_string(v)->buf, len);
        }
        staged.len += len;
        staged.taken += 1;
    }
    return staged;
}

uint32_t mx_str_int_digits(char *tmp, int64_t v) {
    uint32_t len = mx_str_int_len(v);
    mx_str_int_write(tmp + MX_STR_INT_DIGITS - len, v, len);
    return MX_STR_INT_DIGITS - len;
}

void mx_str_append_int(mx_str_t *buf, int64_t v) {
    char tmp[MX_STR_INT_DIGITS];
    uint32_t at = mx_str_int_digits(tmp, v);
    mx_str_append(buf, &tmp[at], MX_STR_INT_DIGITS - at);
}

char *mx_str_vsprintf(const char *fmt, va_list ap) {
    mx_str_t buf = (mx_str_t) {};
    mx_str_vformat(&buf, fmt, ap);
    return buf.buf;
}

char *mx_str_sprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char *r = mx_str_vsprintf(fmt, ap);
    va_end(ap);
    return r;
}

void mx_str_indent(mx_str_t *out, size_t indent, const char *prefix) {
    for (size_t i = 0; i < indent; i++) {
        mx_str_format(out, "    ");
    }
    mx_str_format(out, "%s", prefix);
}

int32_t mx_str_float_short(char *tmp, double n) {
    double a = fabs(n);
    double scale = 1.0;
    uint32_t k = 0;
    double s = a;
    while (a >= MX_STR_SHORT_MIN && s < MX_STR_SHORT_MAX && (s != floor(s) || s / scale != a)) {
        k += 1;
        scale *= 10.0;
        s = a * scale;
    }
    if (a >= MX_STR_SHORT_MIN && s < MX_STR_SHORT_MAX) {
        return mx_str_float_fixed(tmp, n < 0, (int64_t)s, k);
    } else {
        return 0;
    }
}

int32_t mx_str_float_fixed(char *tmp, bool is_neg, int64_t s, uint32_t k) {
    while (k > 0 && s % 10 == 0) {
        s /= 10;
        k -= 1;
    }
    char digits[MX_STR_INT_DIGITS];
    uint32_t at = mx_str_int_digits(digits, s);
    uint32_t len = MX_STR_INT_DIGITS - at;
    char point = localeconv()->decimal_point[0];
    uint32_t w = 0;
    if (is_neg) {
        tmp[w] = '-';
        w += 1;
    }
    if (k == 0) {
        memcpy(tmp + w, digits + at, len);
        w += len;
    } else if (len > k) {
        memcpy(tmp + w, digits + at, len - k);
        w += len - k;
        tmp[w] = point;
        w += 1;
        memcpy(tmp + w, digits + at + len - k, k);
        w += k;
    } else {
        tmp[w] = '0';
        tmp[w + 1] = point;
        w += 2;
        for (uint32_t i = len; i < k; i++) {
            tmp[w] = '0';
            w += 1;
        }
        memcpy(tmp + w, digits + at, len);
        w += len;
    }
    tmp[w] = '\0';
    return (int32_t)w;
}

int32_t mx_str_float_digits(char *tmp, double n) {
    int32_t fast = mx_str_float_short(tmp, n);
    if (fast > 0) {
        return fast;
    } else {
        int32_t written = snprintf(tmp, MX_STR_FLOAT_CAP, "%.15g", n);
        if (n == n && strtod(tmp, NULL) != n) {
            return snprintf(tmp, MX_STR_FLOAT_CAP, "%.17g", n);
        } else {
            return written;
        }
    }
}

void mx_str_number(mx_str_t *out, double n) {
    if (n == (double)(int64_t)n && -MX_STR_EXACT_FLOAT_MAX <= n && n <= MX_STR_EXACT_FLOAT_MAX) {
        mx_str_append_int(out, (int64_t)n);
    } else {
        char tmp[MX_STR_FLOAT_CAP];
        int32_t written = mx_str_float_digits(tmp, n);
        mx_str_append(out, tmp, (uint32_t)written);
    }
}

void mx_str_float(mx_str_t *out, double n) {
    char tmp[MX_STR_FLOAT_CAP];
    int32_t written = mx_str_float_digits(tmp, n);
    bool looks_int = strspn(tmp, "-0123456789") == (size_t)written;
    if (looks_int && written + 2 < (int32_t)sizeof(tmp)) {
        tmp[written] = localeconv()->decimal_point[0];
        tmp[written + 1] = '0';
        mx_str_append(out, tmp, (uint32_t)written + 2);
    } else {
        mx_str_append(out, tmp, (uint32_t)written);
    }
}

void mx_str_print_lit(mx_str_t *out, mx_obj_t value) {
    if (mx_obj_is_nil(value)) {
        mx_str_format(out, "nil");
    } else if (mx_obj_is_boolean(value)) {
        if (mx_obj_get_boolean(value)) {
            mx_str_format(out, "true");
        } else {
            mx_str_format(out, "false");
        }
    } else if (mx_obj_is_number(value)) {
        mx_str_number(out, mx_obj_get_number(value));
    } else if (mx_obj_is_ffi(value)) {
        mx_str_format(out, "<function: %p>", mx_obj_get_ffi(value));
    } else if (mx_obj_is_string(value)) {
        mx_str_format(out, "\"%s\"", mx_obj_get_string(value)->buf);
    } else if (mx_obj_is_table(value)) {
        mx_str_format(out, "<table: %p>", mx_obj_get_table(value));
    } else if (mx_obj_is_closure(value)) {
        mx_str_format(out, "<closure: %p>", mx_obj_get_closure(value));
    } else {
        mx_str_format(out, "<object>");
    }
}

void mx_str_obj_debug_table(mx_str_t *out, size_t indent, mx_obj_table_t *tbl, mx_str_debug_t *next) {
    mx_str_format(out, "table(%p) {\n", tbl);
    for (size_t i = 0; i < tbl->array_len; i++) {
        if (!mx_obj_is_nil(mx_table_at(tbl, i))) {
            char key[MX_STR_DEBUG_KEY_CAP];
            snprintf(key, sizeof(key), "[[" "%.14g" "]] = ", (double)(i + 1));
            mx_str_obj_debug(out, indent + 1, key, mx_table_at(tbl, i), next);
        }
    }
    size_t len;
    if (tbl->entries != NULL) {
        len = mx_table_hash_cap(tbl);
    } else {
        len = 0;
    }
    for (size_t i = 0; i < len; i++) {
        mx_obj_t key = mx_table_entry_key(&tbl->entries[i]);
        mx_obj_t val = mx_table_entry_val(&tbl->entries[i]);
        if (!mx_obj_is_nil(val) && !mx_obj_is_nil(key)) {
            if (mx_obj_is_boolean(key)) {
                if (mx_obj_get_boolean(key)) {
                    mx_str_obj_debug(out, indent + 1, "[[true]] = ", val, next);
                } else {
                    mx_str_obj_debug(out, indent + 1, "[[false]] = ", val, next);
                }
            } else if (mx_obj_is_number(key)) {
                char text[MX_STR_DEBUG_KEY_CAP];
                snprintf(text, sizeof(text), "[[" "%.14g" "]] = ", mx_obj_get_number(key));
                mx_str_obj_debug(out, indent + 1, text, val, next);
            } else if (mx_obj_is_string(key)) {
                mx_str_t *text = mx_str_new();
                mx_str_format(text, "%s = ", mx_obj_get_string(key)->buf);
                mx_str_obj_debug(out, indent + 1, text->buf, val, next);
                mx_str_free(text);
            } else {
                mx_str_indent(out, indent + 1, "");
                mx_str_format(out, "pair {\n");
                mx_str_obj_debug(out, indent + 2, "key = ", key, next);
                mx_str_obj_debug(out, indent + 2, "val = ", val, next);
                mx_str_indent(out, indent + 1, "");
                mx_str_format(out, "}\n");
            }
        }
    }
    mx_str_indent(out, indent, "");
    mx_str_format(out, "}\n");
}

void mx_str_obj_debug(mx_str_t *out, size_t indent, const char *prefix, mx_obj_t value, mx_str_debug_t *link) {
    size_t up = 1;
    size_t seen_at = 0;
    for (mx_str_debug_t *cur = link; cur != NULL && seen_at == 0; cur = cur->next) {
        if (value.kind == cur->value.kind && value.val.bits == cur->value.val.bits) {
            seen_at = up;
        }
        up += 1;
    }
    if (seen_at != 0) {
        mx_str_indent(out, indent, prefix);
        mx_str_format(out, "<ref %zu>\n", seen_at);
    } else {
        mx_str_debug_t next = (mx_str_debug_t) {
            .next = link,
            .value = value,
        };
        mx_str_indent(out, indent, prefix);
        if (mx_obj_is_nil(value)) {
            mx_str_format(out, "nil\n");
        } else if (mx_obj_is_boolean(value)) {
            if (mx_obj_get_boolean(value)) {
                mx_str_format(out, "true\n");
            } else {
                mx_str_format(out, "false\n");
            }
        } else if (mx_obj_is_number(value)) {
            mx_str_number(out, mx_obj_get_number(value));
            mx_str_format(out, "\n");
        } else if (mx_obj_is_string(value)) {
            mx_str_format(out, "\"%s\"\n", mx_obj_get_string(value)->buf);
        } else if (mx_obj_is_closure(value)) {
            mx_str_format(out, "<function: %p>\n", mx_obj_get_closure(value));
        } else if (mx_obj_is_block(value)) {
            mx_str_format(out, "<code: %p>\n", mx_obj_get_block(value));
        } else if (mx_obj_is_table(value)) {
            mx_str_obj_debug_table(out, indent, mx_obj_get_table(value), &next);
        } else if (mx_obj_is_ffi(value)) {
            mx_str_format(out, "<function: %p>\n", mx_obj_get_ffi(value));
        } else {
            mx_str_format(out, "<object>\n");
        }
    }
}

void mx_str_object_tostring(mx_t *vm, mx_str_t *buf, mx_obj_t value) {
    if (mx_obj_is_nil(value)) {
        mx_str_format(buf, "nil");
    } else if (mx_obj_is_boolean(value)) {
        if (mx_obj_get_boolean(value)) {
            mx_str_format(buf, "true");
        } else {
            mx_str_format(buf, "false");
        }
    } else if (mx_obj_is_number(value)) {
        mx_str_number(buf, mx_obj_get_number(value));
    } else if (mx_obj_is_string(value)) {
        mx_str_t *src = mx_obj_get_string(value);
        mx_str_append(buf, src->buf, src->len);
    } else if (mx_obj_is_closure(value) && vm != NULL) {
        mx_str_format(buf, "function: %p", mx_gc_address(vm, value));
    } else if (mx_obj_is_closure(value)) {
        mx_str_format(buf, "function: %p", mx_obj_get_closure(value));
    } else if (mx_obj_is_block(value)) {
        mx_str_format(buf, "code: %p", mx_obj_get_block(value));
    } else if (mx_obj_is_data(value) && vm != NULL) {
        mx_str_format(buf, "%s: %p", mx_kind_name(vm, mx_obj_kind(value)), mx_gc_address(vm, value));
    } else if (mx_obj_is_data(value)) {
        mx_str_format(buf, "data: %p", mx_obj_data_head(value));
    } else if (mx_obj_is_lightuserdata(value)) {
        mx_str_format(buf, "userdata: %p", mx_obj_get_lightuserdata(value));
    } else if (mx_obj_is_ffi(value)) {
        mx_str_format(buf, "function: %p", mx_obj_get_ffi(value));
    }
}

mx_str_t *mx_str_from_cstr(const char *str) {
    mx_str_t *buf = mx_str_new();
    mx_str_append(buf, str, (uint32_t)strlen(str));
    return buf;
}

mx_str_t *mx_str_new_gc(mx_t *vm) {
    mx_str_t *ret = mx_gc_alloc(vm, sizeof(mx_str_t));
    *ret = (mx_str_t) {
        .head = (mx_obj_head_t) {
            .kind = MX_KIND_STRING,
        },
        .is_gc = true,
    };
    mx_str_reserve(ret, 1);
    ret->buf[0] = '\0';
    return ret;
}

mx_str_t *mx_str_from_cstr_gc(mx_t *vm, const char *str) {
    mx_str_t *buf = mx_str_new_gc(vm);
    mx_str_append(buf, str, (uint32_t)strlen(str));
    return buf;
}

mx_str_t *mx_str_new_gc_sized(mx_t *vm, uint32_t len) {
    if (mx_str_tail_bytes(len) <= MX_GC_MEDIUM_MAX) {
        mx_str_t *ret = mx_gc_alloc(vm, mx_str_tail_bytes(len));
        memset(ret, 0, offsetof(mx_str_t, cap));
        ret->head.kind = MX_KIND_STRING;
        ret->buf = (char *)ret + MX_STR_TAIL_HEADER;
        ret->is_gc = true;
        ret->is_tail = true;
        ret->buf[0] = '\0';
        return ret;
    } else {
        mx_str_t *ret = mx_gc_alloc(vm, sizeof(mx_str_t));
        mx_str_payload_t got = mx_str_payload_alloc((size_t)len + 1);
        *ret = (mx_str_t) {
            .head = (mx_obj_head_t) {
                .kind = MX_KIND_STRING,
            },
            .cap = got.cap,
            .buf = got.data,
            .is_gc = true,
        };
        mx_gc_note_final_owned(&ret->head);
        mx_gc_note_bytes(vm, got.cap);
        ret->buf[0] = '\0';
        return ret;
    }
}

mx_str_t *mx_str_new_gc_vformat(mx_t *vm, const char *fmt, va_list ap) {
    char stage[MX_STR_FORMAT_STAGE];
    va_list ap_copy;
    va_copy(ap_copy, ap);
    int32_t written = vsnprintf(stage, sizeof(stage), fmt, ap_copy);
    va_end(ap_copy);
    if (written >= 0 && (size_t)written < sizeof(stage)) {
        mx_str_t *out = mx_str_new_gc_sized(vm, (uint32_t)written);
        memcpy(out->buf, stage, (size_t)written + 1);
        out->len = (uint32_t)written;
        return out;
    } else {
        mx_str_t *out = mx_str_new_gc(vm);
        mx_str_vformat(out, fmt, ap);
        return out;
    }
}

mx_str_t *mx_str_cache_add(mx_t *vm, uint64_t mix, const char *bytes, uint32_t len) {
    mx_str_t *out = mx_str_new_gc_sized(vm, len);
    mx_str_copy(out->buf, bytes, len);
    out->buf[len] = '\0';
    out->len = len;
    out->hash = mx_str_mix_hash(mix);
    out->look = out->hash;
    vm->str_cache[mx_str_cache_slot(mix)] = mx_str_cache_tag(mix) | (uint64_t)(uintptr_t)out;
    return out;
}

mx_str_t *mx_str_int_new(mx_t *vm, int64_t v) {
    uint32_t n = mx_str_int_len(v);
    mx_str_t *ret = mx_str_new_gc_sized(vm, n);
    mx_str_int_write(ret->buf, v, n);
    ret->buf[n] = '\0';
    ret->len = n;
    return ret;
}

mx_str_t *mx_str_of_int(mx_t *vm, int64_t v) {
    if (v < 0 || (uint64_t)v >= sizeof(vm->int_strs) / sizeof(vm->int_strs[0])) {
        return mx_str_int_new(vm, v);
    } else if (vm->int_strs[v] == NULL) {
        uint32_t n = mx_str_int_len(v);
        mx_str_t *kept = mx_mem_calloc(mx_str_tail_bytes(n));
        kept->head.kind = MX_KIND_STRING;
        kept->is_tail = true;
        kept->len = n;
        kept->buf = (char *)kept + MX_STR_TAIL_HEADER;
        mx_str_int_write(kept->buf, v, n);
        vm->int_strs[v] = kept;
    }
    return vm->int_strs[v];
}

bool mx_str_can_join_slow(uint32_t a, uint32_t b) {
    uint64_t total = (uint64_t)a + b;
    uint64_t larger;
    if (a > b) {
        larger = a;
    } else {
        larger = b;
    }
    if (total > MX_STR_LEN_MAX) {
        return false;
    } else if (larger >= MX_STR_JOIN_LARGE && __builtin_clzll(total) == __builtin_clzll(larger)) {
        return true;
    } else {
        return mx_mem_fits((size_t)total + 1);
    }
}

mx_str_t *mx_str_concat_int(mx_t *vm, mx_str_t *s, int64_t v, bool is_int_first) {
    uint32_t n = mx_str_int_len(v);
    uint64_t total = (uint64_t)s->len + n;
    if (!s->is_rope && total <= MX_STR_FLAT_CONCAT_MAX) {
        mx_str_t *ret = mx_str_new_gc_sized(vm, (uint32_t)total);
        if (is_int_first) {
            mx_str_int_write(ret->buf, v, n);
            mx_str_copy(ret->buf + n, s->buf, s->len);
        } else {
            mx_str_copy(ret->buf, s->buf, s->len);
            mx_str_int_write(ret->buf + s->len, v, n);
        }
        ret->len = (uint32_t)total;
        ret->buf[total] = '\0';
        return ret;
    } else {
        mx_str_t *num = mx_str_new_gc(vm);
        mx_str_append_int(num, v);
        if (is_int_first) {
            return mx_str_new_rope_gc(vm, num, s);
        } else {
            return mx_str_new_rope_gc(vm, s, num);
        }
    }
}

mx_str_t *mx_str_concat_around(mx_t *vm, const mx_str_t *l, int64_t v, const mx_str_t *r) {
    uint32_t n = mx_str_int_len(v);
    uint64_t total = (uint64_t)l->len + n + r->len;
    if (l->is_rope || r->is_rope || total > MX_STR_FLAT_CONCAT_MAX) {
        return NULL;
    } else {
        mx_str_t *ret = mx_str_new_gc_sized(vm, (uint32_t)total);
        mx_str_copy(ret->buf, l->buf, l->len);
        mx_str_int_write(ret->buf + l->len, v, n);
        mx_str_copy(ret->buf + l->len + n, r->buf, r->len);
        ret->len = (uint32_t)total;
        ret->buf[total] = '\0';
        return ret;
    }
}

mx_str_t *mx_str_new_rope_gc(mx_t *vm, mx_str_t *l, mx_str_t *r) {
    uint64_t total = (uint64_t)l->len + (uint64_t)r->len;
    if (!l->is_rope && !r->is_rope && total <= MX_STR_FLAT_CONCAT_MAX) {
        mx_str_t *ret = mx_str_new_gc_sized(vm, (uint32_t)total);
        mx_str_copy(ret->buf, l->buf, l->len);
        mx_str_copy(ret->buf + l->len, r->buf, r->len);
        ret->len = (uint32_t)total;
        ret->buf[total] = '\0';
        return ret;
    } else {
        mx_str_t *ret = mx_gc_alloc(vm, sizeof(mx_str_t));
        *ret = (mx_str_t) {
            .head = (mx_obj_head_t) {
                .kind = MX_KIND_STRING,
            },
            .len = l->len + r->len,
            .is_rope = true,
            .is_gc = true,
            .rope = (mx_str_rope_t) {
                .left = l,
                .right = r,
            },
        };
        return ret;
    }
}

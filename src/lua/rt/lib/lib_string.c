
#include "../api/std.h"
#include "../lua.h"
#include "../pattern.h"
#include "../../front/dump.h"
#include "../../../value/error.h"
#include "../../../value/obj.h"
#include "../../../value/string.h"
#include "../../../value/table.h"

enum {
    MX_STD_FMT_SPEC_CAP = 32,
};

int64_t mx_std_str_relat(int64_t pos, size_t len) {
    if (pos >= 0) {
        return pos;
    } else if (0 - (uint64_t)pos > len) {
        return 0;
    } else {
        return (int64_t)len + pos + 1;
    }
}

int64_t mx_std_str_start(int64_t pos, size_t len) {
    int64_t at = mx_std_str_relat(pos, len);
    if (at < 1) {
        return 1;
    } else {
        return at;
    }
}

int64_t mx_std_str_end(int64_t pos, size_t len) {
    int64_t at = mx_std_str_relat(pos, len);
    if (at > (int64_t)len) {
        return (int64_t)len;
    } else {
        return at;
    }
}

int32_t mx_std_string_len(mx_std_state_t *ls) {
    mx_std_str_t s = mx_std_checkstring(ls, 1);
    mx_std_pushinteger(ls, (int64_t)s.len);
    return 1;
}

int32_t mx_std_string_sub(mx_std_state_t *ls) {
    mx_std_str_t str = mx_std_checkstring(ls, 1);
    size_t len = str.len;
    const char *s = str.ptr;
    int64_t i = mx_std_str_start(mx_std_checkinteger(ls, 2), len);
    int64_t j = mx_std_str_end(mx_std_optinteger(ls, 3, -1), len);
    if (i <= j) {
        mx_std_pushlstring(ls, s + i - 1, (size_t)(j - i + 1));
    } else {
        mx_std_pushlstring(ls, "", 0);
    }
    return 1;
}

int32_t mx_std_string_upper(mx_std_state_t *ls) {
    mx_std_str_t str = mx_std_checkstring(ls, 1);
    mx_std_buf_t buf;
    mx_std_buf_init(ls, &buf);
    char *dst = mx_std_buf_prep(&buf, str.len);
    if (dst == NULL) {
        return 0;
    }
    for (size_t i = 0; i < str.len; i++) {
        dst[i] = (char)toupper((uint8_t)str.ptr[i]);
    }
    buf.len = str.len;
    mx_std_buf_push(&buf);
    return 1;
}

int32_t mx_std_string_lower(mx_std_state_t *ls) {
    mx_std_str_t str = mx_std_checkstring(ls, 1);
    mx_std_buf_t buf;
    mx_std_buf_init(ls, &buf);
    char *dst = mx_std_buf_prep(&buf, str.len);
    if (dst == NULL) {
        return 0;
    }
    for (size_t i = 0; i < str.len; i++) {
        dst[i] = (char)tolower((uint8_t)str.ptr[i]);
    }
    buf.len = str.len;
    mx_std_buf_push(&buf);
    return 1;
}

int32_t mx_std_string_reverse(mx_std_state_t *ls) {
    mx_std_str_t str = mx_std_checkstring(ls, 1);
    mx_std_buf_t buf;
    mx_std_buf_init(ls, &buf);
    char *dst = mx_std_buf_prep(&buf, str.len);
    if (dst == NULL) {
        return 0;
    }
    for (size_t i = 0; i < str.len; i++) {
        dst[i] = str.ptr[str.len - 1 - i];
    }
    buf.len = str.len;
    mx_std_buf_push(&buf);
    return 1;
}

int32_t mx_std_string_rep(mx_std_state_t *ls) {
    mx_std_str_t str = mx_std_checkstring(ls, 1);
    size_t len = str.len;
    const char *s = str.ptr;
    int64_t n = mx_std_checkinteger(ls, 2);
    mx_std_str_t sepstr = mx_std_optstring(ls, 3, "");
    size_t seplen = sepstr.len;
    const char *sep = sepstr.ptr;
    size_t unit = len + seplen;
    if (n <= 0 || unit == 0) {
        mx_std_pushlstring(ls, "", 0);
        return 1;
    } else {
        if ((uint64_t)n > MX_STD_MAX_STRING / unit) {
            return mx_std_error(ls, "resulting string too large");
        }
        size_t total = (size_t)n * len + (size_t)(n - 1) * seplen;
        if (!mx_mem_fits(sizeof(mx_str_t) + total + 1)) {
            return mx_std_error_noloc(ls, "not enough memory");
        } else if (total <= MX_INTERN_MAX_LEN) {
            char tmp[MX_INTERN_MAX_LEN];
            size_t at = 0;
            for (int64_t i = 0; i < n; i++) {
                if (i > 0) {
                    memcpy(tmp + at, sep, seplen);
                    at += seplen;
                }
                memcpy(tmp + at, s, len);
                at += len;
            }
            mx_std_push(ls, mx_obj_intern_strn(ls->vm, tmp, (uint32_t)total));
            return 1;
        } else {
            mx_str_t *out = mx_str_new_gc_sized(ls->vm, (uint32_t)total);
            for (int64_t i = 0; i < n; i++) {
                if (i > 0 && seplen > 0) {
                    memcpy(&out->buf[out->len], sep, seplen);
                    out->len += (uint32_t)seplen;
                }
                memcpy(&out->buf[out->len], s, len);
                out->len += (uint32_t)len;
            }
            out->buf[out->len] = '\0';
            mx_std_push(ls, mx_obj_of_string(out));
            return 1;
        }
    }
}

int32_t mx_std_string_byte(mx_std_state_t *ls) {
    mx_std_str_t str = mx_std_checkstring(ls, 1);
    size_t len = str.len;
    const char *s = str.ptr;
    int64_t first = mx_std_optinteger(ls, 2, 1);
    int64_t i = mx_std_str_start(first, len);
    int64_t j = mx_std_str_end(mx_std_optinteger(ls, 3, first), len);
    if (i > j) {
        return 0;
    } else if (j - i >= INT32_MAX) {
        return mx_std_error(ls, "string slice too long");
    }
    int32_t n = (int32_t)(j - i + 1);
    for (int32_t k = 0; k < n; k++) {
        mx_std_pushinteger(ls, (uint8_t)s[i - 1 + k]);
    }
    return n;
}

int32_t mx_std_string_char(mx_std_state_t *ls) {
    int32_t n = mx_std_top(ls);
    mx_std_buf_t buf;
    mx_std_buf_init(ls, &buf);
    char *dst = mx_std_buf_prep(&buf, (size_t)n);
    if (dst == NULL) {
        return 0;
    }
    for (int32_t i = 1; i <= n && !ls->vm->std_error.is_set; i++) {
        int64_t c = mx_std_checkinteger(ls, i);
        if (c < 0 || c > UINT8_MAX) {
            mx_std_argerror(ls, i, "value out of range");
        } else {
            dst[buf.len] = (char)c;
            buf.len += 1;
        }
    }
    mx_std_buf_push(&buf);
    return 1;
}

void mx_std_str_addquoted(mx_std_buf_t *buf, const char *s, size_t len) {
    mx_std_buf_addchar(buf, '"');
    for (size_t i = 0; i < len; i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == '"' || c == '\\' || c == '\n') {
            mx_std_buf_addchar(buf, '\\');
            mx_std_buf_addchar(buf, (char)c);
        } else if (c == '\0') {
            if (i + 1 < len && isdigit((uint8_t)s[i + 1]) != 0) {
                mx_std_buf_addstring(buf, "\\000");
            } else {
                mx_std_buf_addstring(buf, "\\0");
            }
        } else if (iscntrl(c) != 0) {
            if (i + 1 < len && isdigit((uint8_t)s[i + 1]) != 0) {
                mx_std_buf_addfmt(buf, "\\%03d", (int32_t)c);
            } else {
                mx_std_buf_addfmt(buf, "\\%d", (int32_t)c);
            }
        } else {
            mx_std_buf_addchar(buf, (char)c);
        }
    }
    mx_std_buf_addchar(buf, '"');
}

void mx_std_str_addliteral(mx_std_state_t *ls, mx_std_buf_t *buf, int32_t arg) {
    mx_obj_t *at = mx_std_at(ls, arg);
    if (at != NULL && mx_obj_is_string(*at)) {
        mx_str_t *s = mx_obj_get_string(*at);
        mx_std_str_addquoted(buf, s->buf, s->len);
    } else if (at != NULL && mx_obj_is_int(*at)) {
        int64_t v = mx_obj_get_int(*at);
        if (v == INT64_MIN) {
            mx_std_buf_addfmt(buf, "0x%llx", (unsigned long long)v);
        } else {
            mx_std_buf_addint(buf, v);
        }
    } else if (at != NULL && mx_obj_is_float(*at)) {
        double d = mx_obj_get_float(*at);
        if (d == (double)HUGE_VAL) {
            mx_std_buf_addstring(buf, "1e9999");
        } else if (d == -(double)HUGE_VAL) {
            mx_std_buf_addstring(buf, "-1e9999");
        } else if (d != d) {
            mx_std_buf_addstring(buf, "(0/0)");
        } else {
            char tmp[MX_STR_FLOAT_CAP];
            int32_t n = snprintf(tmp, sizeof(tmp), "%a", d);
            char *point = memchr(tmp, localeconv()->decimal_point[0], (size_t)n);
            if (point != NULL) {
                *point = '.';
            }
            mx_std_buf_addlstring(buf, tmp, (size_t)n);
        }
    } else if (at != NULL && (mx_obj_is_nil(*at) || mx_obj_is_boolean(*at))) {
        mx_std_tostring_meta(ls, arg);
        mx_std_buf_addvalue(buf, -1);
        mx_std_pop(ls, 1);
    } else {
        mx_std_argerror(ls, arg, "value has no literal form");
    }
}

int32_t mx_std_string_format(mx_std_state_t *ls) {
    mx_std_str_t fmtstr = mx_std_checkstring(ls, 1);
    const char *fmt = fmtstr.ptr;
    int32_t arg = 1;
    mx_std_buf_t buf;
    mx_std_buf_init(ls, &buf);
    const char *end = fmt + fmtstr.len;
    for (const char *p = fmt; p < end && !ls->vm->std_error.is_set;) {
        if (*p != '%') {
            const char *pct = memchr(p, '%', (size_t)(end - p));
            const char *stop;
            if (pct == NULL) {
                stop = end;
            } else {
                stop = pct;
            }
            mx_std_buf_addlstring(&buf, p, (size_t)(stop - p));
            p = stop;
        } else if (p + 1 < end && p[1] == '%') {
            mx_std_buf_addchar(&buf, '%');
            p += 2;
        } else {
            mx_std_fmt_step_t step = mx_std_fmt_one(ls, &buf, p + 1, end, arg + 1);
            if (step.next == NULL) {
                if (buf.data != buf.init) {
                    mx_mem_free(buf.data);
                }
                return step.ret_count;
            }
            p = step.next;
            arg = step.arg;
        }
    }
    mx_std_buf_push(&buf);
    return 1;
}

mx_std_fmt_step_t mx_std_fmt_fail(mx_std_state_t *ls, int32_t nret) {
    return (mx_std_fmt_step_t) { .next = NULL, .arg = 0, .ret_count = nret };
}

const char *mx_std_fmt_digits(const char *s) {
    for (int32_t i = 0; i < 2 && isdigit((uint8_t)*s) != 0; i++) {
        s += 1;
    }
    return s;
}

bool mx_std_fmt_valid(const char *spec, const char *flags, bool has_precision) {
    const char *width = spec + 1 + strspn(spec + 1, flags);
    if (*width == '0') {
        return false;
    } else {
        const char *dot = mx_std_fmt_digits(width);
        const char *conv;
        if (*dot == '.' && has_precision) {
            conv = mx_std_fmt_digits(dot + 1);
        } else {
            conv = dot;
        }
        return isalpha((uint8_t)*conv) != 0;
    }
}

mx_std_fmt_step_t mx_std_fmt_badspec(mx_std_state_t *ls, const char *spec) {
    return mx_std_fmt_fail(ls, mx_std_error(ls, "invalid conversion specification: '%s'", spec));
}

void mx_std_fmt_addlenmod(char *spec, const char *mod) {
    size_t len = strlen(spec);
    size_t modlen = strlen(mod);
    char conv = spec[len - 1];
    memcpy(spec + len - 1, mod, modlen);
    spec[len + modlen - 1] = conv;
    spec[len + modlen] = '\0';
}

mx_std_fmt_spec_t mx_std_fmt_spec(const char *at, size_t n) {
    mx_std_fmt_spec_t spec = (mx_std_fmt_spec_t) { .precision = MX_STD_FMT_FIXED_DEFAULT };
    if (n > 0 && at[0] != '0') {
        while (spec.len < n && spec.len < 2 && at[spec.len] >= '0' && at[spec.len] <= '9') {
            spec.width = spec.width * 10 + (uint32_t)(at[spec.len] - '0');
            spec.len += 1;
        }
    }
    if (spec.len < n && at[spec.len] == '.') {
        spec.has_precision = true;
        spec.precision = 0;
        spec.len += 1;
        size_t stop = spec.len + 2;
        while (spec.len < n && spec.len < stop && at[spec.len] >= '0' && at[spec.len] <= '9') {
            spec.precision = spec.precision * 10 + (uint32_t)(at[spec.len] - '0');
            spec.len += 1;
        }
    }
    if (spec.len < n) {
        spec.conv = at[spec.len];
        spec.len += 1;
    }
    return spec;
}

uint32_t mx_std_fmt_general(char *tmp, double d, uint32_t precision) {
    double a = fabs(d);
    uint64_t bound = 10;
    for (uint32_t i = 1; i < precision && i < MX_STD_FMT_GENERAL_MAX; i++) {
        bound *= 10;
    }
    if (a == 0 && signbit(d)) {
        memcpy(tmp, "-0", 2);
        return 2;
    } else if (a < (double)bound && floor(a) == a) {
        uint32_t len = mx_str_int_len((int64_t)d);
        mx_str_int_write(tmp, (int64_t)d, len);
        return len;
    } else if (!(a >= MX_STR_SHORT_MIN && a < (double)bound) || precision == 0 || precision > MX_STD_FMT_GENERAL_MAX) {
        return 0;
    } else {
        uint32_t most;
        if (a < 1) {
            most = precision + 3;
        } else {
            most = precision - 1;
            for (double power = 10; power <= a; power *= 10) {
                most -= 1;
            }
        }
        uint32_t scale = most;
        uint64_t q = (uint64_t)mx_std_fmt_scaled(a, scale);
        while (q >= bound && scale > 0) {
            scale -= 1;
            q = (uint64_t)mx_std_fmt_scaled(a, scale);
        }
        if (q >= bound || (a < 1 && scale == most && q <= bound / 10)) {
            return 0;
        } else {
            return (uint32_t)mx_str_float_fixed(tmp, d < 0, (int64_t)q, scale);
        }
    }
}

size_t mx_std_fmt_plain(char *dst, size_t room, mx_std_fmt_spec_t spec, mx_obj_t v) {
    if (spec.conv == 'g' && mx_obj_is_number(v) && room >= MX_STR_FLOAT_CAP) {
        return mx_std_fmt_general(dst, mx_obj_get_number(v), spec.precision);
    } else if (spec.conv == 'f' && mx_obj_is_number(v) && room >= MX_STR_FLOAT_CAP) {
        return mx_std_fmt_fixed(dst, mx_obj_get_number(v), spec.precision);
    } else if (!spec.has_precision && (spec.conv == 'd' || spec.conv == 's') && mx_obj_is_int(v) && room >= MX_STR_INT_DIGITS) {
        uint32_t len = mx_str_int_len(mx_obj_get_int(v));
        mx_str_int_write(dst, mx_obj_get_int(v), len);
        return len;
    } else {
        return 0;
    }
}

mx_std_fmt_put_t mx_std_fmt_put(char *dst, size_t room, mx_std_fmt_spec_t spec, mx_obj_t v) {
    size_t len;
    if (spec.width > room) {
        return (mx_std_fmt_put_t) {};
    } else if (spec.conv == 's' && !spec.has_precision && mx_obj_is_string(v) && mx_obj_get_string_raw(v)->len <= room) {
        const mx_str_t *s = mx_obj_get_string(v);
        if (spec.width != 0 && memchr(s->buf, '\0', s->len) != NULL) {
            return (mx_std_fmt_put_t) {};
        }
        mx_str_copy(dst, s->buf, s->len);
        len = s->len;
    } else {
        len = mx_std_fmt_plain(dst, room, spec, v);
        if (len == 0) {
            return (mx_std_fmt_put_t) {};
        }
    }
    if (len < spec.width) {
        size_t pad = spec.width - len;
        memmove(dst + pad, dst, len);
        memset(dst, ' ', pad);
        len = spec.width;
    }
    return (mx_std_fmt_put_t) { .len = len, .is_done = true };
}

uint32_t mx_std_fmt_fixed(char *dst, double d, uint32_t precision) {
    int32_t exp = 0;
    frexp(d, &exp);
    if (precision > MX_STD_FMT_FIXED_MAX || !isfinite(d) || exp > 52) {
        return 0;
    }
    unsigned __int128 q = mx_std_fmt_scaled(fabs(d), precision);
    if (q >= ((unsigned __int128)1 << 63)) {
        return 0;
    }
    _Static_assert(1 + MX_STR_INT_DIGITS + 1 + MX_STD_FMT_FIXED_MAX <= MX_STR_FLOAT_CAP, "a fixed number fits a float's buffer");
    char digits[MX_STR_INT_DIGITS];
    uint32_t first = mx_str_int_digits(digits, (int64_t)q);
    uint32_t ndig = MX_STR_INT_DIGITS - first;
    uint32_t w = 0;
    if (signbit(d) != 0) {
        dst[w] = '-';
        w += 1;
    }
    uint32_t take;
    if (ndig > precision) {
        memcpy(dst + w, digits + first, ndig - precision);
        w += ndig - precision;
        take = precision;
    } else {
        dst[w] = '0';
        w += 1;
        take = ndig;
    }
    if (precision > 0) {
        dst[w] = localeconv()->decimal_point[0];
        w += 1;
        for (uint32_t i = ndig; i < precision; i++) {
            dst[w] = '0';
            w += 1;
        }
        memcpy(dst + w, digits + MX_STR_INT_DIGITS - take, take);
        w += take;
    }
    return w;
}

unsigned __int128 mx_std_fmt_scaled(double a, uint32_t precision) {
    int32_t exp = 0;
    double frac = frexp(a, &exp);
    uint64_t mant = (uint64_t)ldexp(frac, 53);
    uint32_t shift = (uint32_t)(53 - exp);
    uint64_t scale = 1;
    for (uint32_t i = 0; i < precision; i++) {
        scale *= 10;
    }
    unsigned __int128 prod = (unsigned __int128)mant * scale;
    if (shift >= 128) {
        return 0;
    } else {
        unsigned __int128 q = prod >> shift;
        unsigned __int128 rem = prod - (q << shift);
        unsigned __int128 half = (unsigned __int128)1 << (shift - 1);
        if (rem > half || (rem == half && (q & 1) != 0)) {
            return q + 1;
        } else {
            return q;
        }
    }
}

mx_std_fmt_step_t mx_std_fmt_one(mx_std_state_t *ls, mx_std_buf_t *buf, const char *start, const char *end, int32_t arg) {
    if (arg > mx_std_top(ls)) {
        return mx_std_fmt_fail(ls, mx_std_argerror(ls, arg, "no value"));
    }
    const char *stop = start;
    while (stop < end && *stop != '\0' && strchr("-+ #0123456789.", *stop) != NULL) {
        stop += 1;
    }
    size_t speclen = (size_t)(stop - start) + 1;
    if (speclen >= MX_STD_FMT_SPEC_CAP - 10) {
        return mx_std_fmt_fail(ls, mx_std_error(ls, "invalid format (too long)"));
    }
    char conv;
    const char *next;
    if (stop < end) {
        conv = *stop;
        next = stop + 1;
    } else {
        conv = '\0';
        next = stop;
    }
    char spec[MX_STD_FMT_SPEC_CAP];
    spec[0] = '%';
    memcpy(spec + 1, start, speclen - 1);
    spec[speclen] = conv;
    spec[speclen + 1] = '\0';
    bool has_mods = speclen > 1;
    switch (conv) {
        case 'c': {
            if (!mx_std_fmt_valid(spec, "-", false)) {
                return mx_std_fmt_badspec(ls, spec);
            }
            mx_std_buf_addfmt(buf, spec, (int32_t)mx_std_checkinteger(ls, arg));
            break;
        }
        case 'd':
        case 'i':
        case 'u':
        case 'o':
        case 'x':
        case 'X': {
            int64_t v = mx_std_checkinteger(ls, arg);
            const char *flags;
            if (conv == 'd' || conv == 'i') {
                flags = "-+0 ";
            } else if (conv == 'u') {
                flags = "-0";
            } else {
                flags = "-#0";
            }
            if (!mx_std_fmt_valid(spec, flags, true)) {
                return mx_std_fmt_badspec(ls, spec);
            } else if (!has_mods && (conv == 'd' || conv == 'i')) {
                mx_std_buf_addint(buf, v);
            } else if (conv == 'd' || conv == 'i') {
                mx_std_fmt_addlenmod(spec, "ll");
                mx_std_buf_addfmt(buf, spec, (long long)v);
            } else {
                mx_std_fmt_addlenmod(spec, "ll");
                mx_std_buf_addfmt(buf, spec, (unsigned long long)v);
            }
            break;
        }
        case 'a':
        case 'A': {
            if (!mx_std_fmt_valid(spec, "-+ #0", true)) {
                return mx_std_fmt_badspec(ls, spec);
            }
            mx_std_buf_addfmt(buf, spec, mx_std_checkfloat(ls, arg));
            break;
        }
        case 'e':
        case 'E':
        case 'f':
        case 'g':
        case 'G': {
            double d = mx_std_checkfloat(ls, arg);
            if (!mx_std_fmt_valid(spec, "-+ #0", true)) {
                return mx_std_fmt_badspec(ls, spec);
            } else {
                char tmp[MX_STR_FORMAT_STAGE];
                mx_std_fmt_put_t put = mx_std_fmt_put(tmp, sizeof(tmp), mx_std_fmt_spec(spec + 1, speclen), mx_obj_of_number(d));
                if (put.is_done) {
                    mx_std_buf_addlstring(buf, tmp, put.len);
                } else {
                    mx_std_buf_addfmt(buf, spec, d);
                }
            }
            break;
        }
        case 'p': {
            if (!mx_std_fmt_valid(spec, "-", false)) {
                return mx_std_fmt_badspec(ls, spec);
            }
            mx_obj_t *at = mx_std_at(ls, arg);
            const void *ptr;
            if (at != NULL && (mx_obj_kind(*at) >= MX_KIND_FIRST_DATA || mx_obj_is_string(*at) || mx_obj_is_closure(*at) || mx_obj_is_ffi(*at) || mx_obj_is_lightuserdata(*at))) {
                ptr = mx_gc_address(ls->vm, *at);
            } else {
                ptr = NULL;
            }
            if (ptr == NULL) {
                spec[speclen] = 's';
                mx_std_buf_addfmt(buf, spec, "(null)");
            } else {
                mx_std_buf_addfmt(buf, spec, ptr);
            }
            break;
        }
        case 'q': {
            if (has_mods) {
                return mx_std_fmt_fail(ls, mx_std_error(ls, "specifier '%%q' cannot have modifiers"));
            }
            mx_std_str_addliteral(ls, buf, arg);
            break;
        }
        case 's': {
            mx_std_tostring_meta(ls, arg);
            mx_std_str_t s = mx_std_tostring(ls, -1);
            if (s.ptr != NULL) {
                if (!has_mods) {
                    mx_std_buf_addlstring(buf, s.ptr, s.len);
                } else if (s.len != strlen(s.ptr)) {
                    return mx_std_fmt_fail(ls, mx_std_argerror(ls, arg, "string contains zeros"));
                } else if (!mx_std_fmt_valid(spec, "-", true)) {
                    return mx_std_fmt_badspec(ls, spec);
                } else if (strchr(spec, '.') == NULL && s.len >= 100) {
                    mx_std_buf_addlstring(buf, s.ptr, s.len);
                } else {
                    mx_std_buf_addfmt(buf, spec, s.ptr);
                }
            }
            mx_std_pop(ls, 1);
            break;
        }
        default: {
            return mx_std_fmt_fail(ls, mx_std_error(ls, "invalid conversion '%s' to 'format'", spec));
        }
    }
    return (mx_std_fmt_step_t) { .next = next, .arg = arg, .ret_count = 0 };
}

bool mx_std_pat_has_special(const char *p, size_t plen) {
    for (size_t i = 0; i < plen; i++) {
        switch (p[i]) {
            case '\0':
            case '^':
            case '$':
            case '*':
            case '+':
            case '?':
            case '.':
            case '(':
            case '[':
            case '%':
            case '-': {
                return true;
            }
            default: {
                break;
            }
        }
    }
    return false;
}

bool mx_std_pat_is_plain(const char *p, size_t plen) {
    return !mx_std_pat_has_special(p, plen) && memchr(p, ')', plen) == NULL;
}

const char *mx_std_pat_lmemfind(const char *s1, size_t l1, const char *s2, size_t l2) {
    if (l2 == 0) {
        return s1;
    } else if (l2 > l1) {
        return NULL;
    } else {
        size_t rest = l2 - 1;
        const char *at = s1;
        size_t avail = l1 - rest;
        while (avail > 0) {
            const char *found = memchr(at, *s2, avail);
            if (found == NULL) {
                return NULL;
            } else if (memcmp(found + 1, s2 + 1, rest) == 0) {
                return found;
            }
            avail -= (size_t)(found + 1 - at);
            at = found + 1;
        }
        return NULL;
    }
}

mx_pattern_result_t mx_std_pat_match(mx_std_state_t *ls, mx_pattern_captures_t *scratch, const char *s, size_t len, const char *p, size_t lp, size_t init) {
    mx_pattern_result_t res = mx_pattern_match(&mx_lua_of(ls->vm)->patterns, scratch, s, len, p, lp, init);
    if (res.status == MX_PATTERN_ERROR) {
        mx_std_error(ls, "%s", res.error);
        return (mx_pattern_result_t) { .status = MX_PATTERN_NOMATCH };
    } else {
        return res;
    }
}

void mx_std_pat_push_one(mx_std_state_t *ls, const char *s, const mx_pattern_match_t *m, size_t idx) {
    if (idx >= m->len) {
        if (idx != 0) {
            mx_std_error(ls, "invalid capture index %%%d", (int32_t)idx + 1);
        } else {
            mx_std_pushlstring(ls, s + m->start, m->stop - m->start);
        }
    } else {
        const mx_pattern_capture_t *cap = &m->captures[idx];
        if (!cap->is_position && !cap->is_closed) {
            mx_std_error(ls, "unfinished capture");
        } else if (cap->is_position) {
            mx_std_pushinteger(ls, (int64_t)cap->start + 1);
        } else {
            mx_std_pushlstring(ls, s + cap->start, cap->len);
        }
    }
}

int32_t mx_std_pat_push_captures(mx_std_state_t *ls, const char *s, const mx_pattern_match_t *m, bool whole) {
    if (m->is_unfinished) {
        return mx_std_error(ls, "unfinished capture");
    }
    size_t n;
    if (m->len == 0 && whole) {
        n = 1;
    } else {
        n = m->len;
    }
    for (size_t i = 0; i < n; i++) {
        mx_std_pat_push_one(ls, s, m, i);
    }
    return (int32_t)n;
}

void mx_std_pat_put_captures(mx_t *vm, mx_obj_t *out, const char *s, const mx_pattern_match_t *m) {
    for (uint32_t i = 0; i < m->len; i++) {
        const mx_pattern_capture_t *cap = &m->captures[i];
        if (cap->is_position) {
            out[i] = mx_obj_of_int((int64_t)cap->start + 1);
        } else {
            out[i] = mx_std_str_of(vm, s + cap->start, cap->len);
        }
    }
}

int64_t mx_std_pat_init(size_t nargs, const mx_obj_t *args, size_t len) {
    if (nargs >= 3) {
        return mx_std_str_start(mx_obj_get_int(args[2]), len);
    } else {
        return 1;
    }
}

int32_t mx_std_str_find_aux(mx_std_state_t *ls, bool find) {
    mx_std_str_t sv = mx_std_checkstring(ls, 1);
    mx_std_str_t pv = mx_std_checkstring(ls, 2);
    const char *s = sv.ptr;
    const char *p = pv.ptr;
    size_t ls_len = sv.len;
    size_t lp = pv.len;
    int64_t init = mx_std_str_start(mx_std_optinteger(ls, 3, 1), ls_len);
    if (init > (int64_t)ls_len + 1) {
        mx_std_pushnil(ls);
        return 1;
    } else if (find && (mx_std_toboolean(ls, 4) || !mx_std_pat_has_special(p, lp))) {
        const char *s2 = mx_std_pat_lmemfind(s + init - 1, ls_len - (size_t)init + 1, p, lp);
        if (s2 != NULL) {
            mx_std_pushinteger(ls, (s2 - s) + 1);
            mx_std_pushinteger(ls, (s2 - s) + (int64_t)lp);
            return 2;
        } else {
            mx_std_pushnil(ls);
            return 1;
        }
    } else {
        mx_pattern_captures_t scratch;
        mx_pattern_result_t res = mx_std_pat_match(ls, &scratch, s, ls_len, p, lp, (size_t)init - 1);
        if (res.status != MX_PATTERN_MATCHED) {
            mx_std_pushnil(ls);
            return 1;
        } else if (find) {
            mx_std_pushinteger(ls, (int64_t)res.match.start + 1);
            mx_std_pushinteger(ls, (int64_t)res.match.stop);
            return mx_std_pat_push_captures(ls, s, &res.match, false) + 2;
        } else {
            return mx_std_pat_push_captures(ls, s, &res.match, true);
        }
    }
}

int32_t mx_std_string_find(mx_std_state_t *ls) {
    return mx_std_str_find_aux(ls, true);
}

int32_t mx_std_string_match(mx_std_state_t *ls) {
    return mx_std_str_find_aux(ls, false);
}

int32_t mx_std_string_gmatch_iter(mx_std_state_t *ls) {
    mx_obj_t sobj = mx_std_upval(ls, 0);
    mx_obj_t pobj = mx_std_upval(ls, 1);
    mx_str_t *sb = mx_obj_get_string(sobj);
    mx_str_t *pb = mx_obj_get_string(pobj);
    const char *s = sb->buf;
    size_t ls_len = sb->len;
    const char *p = pb->buf;
    size_t lp = pb->len;
    int64_t pos = mx_obj_get_int(mx_std_upval(ls, 2));
    int64_t lastmatch = mx_obj_get_int(mx_std_upval(ls, 3));
    while (pos <= (int64_t)ls_len) {
        mx_pattern_captures_t scratch;
        mx_pattern_result_t res = mx_pattern_match_unanchored(&mx_lua_of(ls->vm)->patterns, &scratch, s, ls_len, p, lp, (size_t)pos);
        if (res.status == MX_PATTERN_ERROR) {
            return mx_std_error(ls, "%s", res.error);
        } else if (res.status != MX_PATTERN_MATCHED) {
            return 0;
        } else if ((int64_t)res.match.stop == lastmatch && res.match.stop == res.match.start) {
            pos = (int64_t)res.match.start + 1;
        } else {
            mx_std_setupval(ls, 2, mx_obj_of_int((int64_t)res.match.stop));
            mx_std_setupval(ls, 3, mx_obj_of_int((int64_t)res.match.stop));
            return mx_std_pat_push_captures(ls, s, &res.match, true);
        }
    }
    return 0;
}

void mx_ffi_string_gmatch_iter(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_thread_t *th = vm->thread;
    mx_obj_cfn_t *cfn = (mx_obj_cfn_t *)mx_ref_obj(mx_thread_objs(th, th->frame + 2)->val.ref);
    mx_str_t *sb = mx_obj_get_string(cfn->values[0]);
    mx_str_t *pb = mx_obj_get_string(cfn->values[1]);
    int64_t pos = mx_obj_get_int(cfn->values[2]);
    int64_t lastmatch = mx_obj_get_int(cfn->values[3]);
    while (pos <= (int64_t)sb->len) {
        mx_pattern_captures_t scratch;
        mx_pattern_result_t res = mx_pattern_match_unanchored(&mx_lua_of(vm)->patterns, &scratch, sb->buf, sb->len, pb->buf, pb->len, (size_t)pos);
        if (res.status == MX_PATTERN_ERROR || (res.status == MX_PATTERN_MATCHED && (res.match.is_unfinished || res.match.len > MX_STD_GMATCH_FAST_CAPS))) {
            mx_ffi_std_foreign(vm, nargs, args);
            return;
        } else if (res.status != MX_PATTERN_MATCHED) {
            args[0] = mx_obj_of_nil();
            vm->rets.len = 0;
            return;
        } else if ((int64_t)res.match.stop == lastmatch && res.match.stop == res.match.start) {
            pos = (int64_t)res.match.start + 1;
        } else {
            uint32_t n;
            if (res.match.len == 0) {
                n = 1;
            } else {
                n = res.match.len;
            }
            mx_obj_t *out = mx_call_results(vm, n);
            if (out == NULL) {
                mx_ffi_std_foreign(vm, nargs, args);
            } else {
                cfn->values[2] = mx_obj_of_int((int64_t)res.match.stop);
                cfn->values[3] = mx_obj_of_int((int64_t)res.match.stop);
                if (res.match.len == 0) {
                    out[0] = mx_std_str_of(vm, sb->buf + res.match.start, res.match.stop - res.match.start);
                }
                mx_std_pat_put_captures(vm, out, sb->buf, &res.match);
                vm->rets.len = n;
            }
            return;
        }
    }
    args[0] = mx_obj_of_nil();
    vm->rets.len = 0;
}

int32_t mx_std_string_gmatch(mx_std_state_t *ls) {
    size_t ls_len = mx_std_checkstring(ls, 1).len;
    mx_std_checkstring(ls, 2);
    int64_t start = mx_std_str_start(mx_std_optinteger(ls, 3, 1), ls_len);
    int64_t init;
    if (start > (int64_t)ls_len + 1) {
        init = (int64_t)ls_len + 2;
    } else {
        init = start;
    }
    mx_std_settop(ls, 2);
    mx_std_pushinteger(ls, init - 1);
    mx_std_pushinteger(ls, -1);
    mx_std_pushcfn_up(ls, mx_std_string_gmatch_iter, "gmatch", 4);
    mx_obj_t *iter = mx_std_at(ls, -1);
    if (iter != NULL && !ls->vm->std_error.is_set) {
        ((mx_obj_cfn_t *)mx_obj_data_head(*iter))->fn = mx_ffi_string_gmatch_iter;
    }
    return 1;
}

void mx_std_gsub_append_rep(mx_std_state_t *ls, mx_std_buf_t *buf, const char *s, const mx_pattern_match_t *m) {
    mx_std_str_t rep = mx_std_tostring(ls, 3);
    const char *news = rep.ptr;
    size_t l = rep.len;
    for (size_t i = 0; i < l && !ls->vm->std_error.is_set; i++) {
        if (news[i] != '%') {
            mx_std_buf_addchar(buf, news[i]);
        } else {
            i += 1;
            if (i >= l) {
                mx_std_error(ls, "invalid use of '%c' in replacement string", '%');
            } else if (news[i] == '%') {
                mx_std_buf_addchar(buf, news[i]);
            } else if (isdigit((uint8_t)news[i]) == 0) {
                mx_std_error(ls, "invalid use of '%c' in replacement string", '%');
            } else if (news[i] == '0') {
                mx_std_buf_addlstring(buf, s + m->start, m->stop - m->start);
            } else {
                mx_std_pat_push_one(ls, s, m, (size_t)(news[i] - '1'));
                if (!ls->vm->std_error.is_set) {
                    mx_std_tostring_meta(ls, -1);
                    mx_std_remove(ls, -2);
                    mx_std_buf_addvalue(buf, -1);
                    mx_std_pop(ls, 1);
                }
            }
        }
    }
}

bool mx_std_gsub_add_value(mx_std_state_t *ls, mx_std_buf_t *buf, const char *s, const mx_pattern_match_t *m, mx_lua_type_t tr) {
    if (tr != MX_LUA_TYPE_FUNCTION && tr != MX_LUA_TYPE_TABLE) {
        mx_std_gsub_append_rep(ls, buf, s, m);
        return true;
    } else {
        if (tr == MX_LUA_TYPE_FUNCTION) {
            mx_std_pushvalue(ls, 3);
            int32_t n = mx_std_pat_push_captures(ls, s, m, true);
            mx_std_call(ls, n, 1);
            if (ls->vm->std_error.is_set) {
                return false;
            }
        } else {
            mx_std_pat_push_one(ls, s, m, 0);
            mx_std_gettable(ls, 3);
        }
        if (!mx_std_toboolean(ls, -1)) {
            mx_std_pop(ls, 1);
            mx_std_buf_addlstring(buf, s + m->start, m->stop - m->start);
            return false;
        } else if (!mx_std_isstring(ls, -1)) {
            mx_std_error(ls, "invalid replacement value (a %s)", mx_std_typename(ls, mx_std_type(ls, -1)));
            return false;
        } else {
            mx_std_buf_addvalue(buf, -1);
            mx_std_pop(ls, 1);
            return true;
        }
    }
}

bool mx_std_gsub_is_reentrant(mx_lua_type_t tr) {
    return tr == MX_LUA_TYPE_FUNCTION || tr == MX_LUA_TYPE_TABLE;
}

int32_t mx_std_string_gsub(mx_std_state_t *ls) {
    mx_std_str_t sv = mx_std_checkstring(ls, 1);
    mx_std_str_t pv = mx_std_checkstring(ls, 2);
    const char *src = sv.ptr;
    const char *p = pv.ptr;
    size_t srcl = sv.len;
    size_t lp = pv.len;
    mx_lua_type_t tr = mx_std_type(ls, 3);
    int64_t max_s = mx_std_optinteger(ls, 4, (int64_t)srcl + 1);
    bool anchor = lp > 0 && *p == '^';
    if (tr != MX_LUA_TYPE_INTEGER && tr != MX_LUA_TYPE_FLOAT && tr != MX_LUA_TYPE_STRING
        && tr != MX_LUA_TYPE_TABLE && tr != MX_LUA_TYPE_FUNCTION) {
        return mx_std_typeerror(ls, 3, "string/function/table");
    }
    mx_std_buf_t b;
    mx_std_buf_init(ls, &b);
    size_t pos = 0;
    int64_t n = 0;
    bool changed = false;
    size_t lastmatch = SIZE_MAX;
    const char *sp;
    size_t splen;
    if (anchor) {
        sp = p + 1;
        splen = lp - 1;
    } else {
        sp = p;
        splen = lp;
    }
    mx_pattern_captures_t scratch;
    mx_pattern_cache_t *cache = &mx_lua_of(ls->vm)->patterns;
    mx_pattern_prog_t own;
    const mx_pattern_prog_t *prog;
    if (mx_std_gsub_is_reentrant(tr)) {
        prog = mx_pattern_prog_hold(cache, &own, sp, splen);
    } else {
        prog = mx_pattern_prog(cache, &own, sp, splen);
    }
    bool is_searching = true;
    while (is_searching && n < max_s && !ls->vm->std_error.is_set) {
        mx_pattern_result_t res = mx_pattern_search(&scratch, prog, src, srcl, pos, anchor);
        if (res.status == MX_PATTERN_ERROR) {
            mx_std_error(ls, "%s", res.error);
            is_searching = false;
        } else if (res.status != MX_PATTERN_MATCHED) {
            is_searching = false;
        } else {
            mx_pattern_match_t m = res.match;
            if (m.start > pos) {
                mx_std_buf_addlstring(&b, src + pos, m.start - pos);
                pos = m.start;
            }
            if (m.stop != lastmatch) {
                n += 1;
                bool c = mx_std_gsub_add_value(ls, &b, src, &m, tr);
                changed = changed || c;
                pos = m.stop;
                lastmatch = m.stop;
            } else if (pos < srcl) {
                mx_std_buf_addchar(&b, src[pos]);
                pos += 1;
            } else {
                is_searching = false;
            }
            if (anchor) {
                is_searching = false;
            }
        }
    }
    if (prog == &own) {
        mx_pattern_prog_free(&own);
    } else if (mx_std_gsub_is_reentrant(tr)) {
        mx_pattern_prog_release(cache, prog);
    }
    if (!changed) {
        if (b.data != b.init) {
            mx_mem_free(b.data);
        }
        mx_std_pushvalue(ls, 1);
    } else {
        mx_std_buf_addlstring(&b, src + pos, srcl - pos);
        mx_std_buf_push(&b);
    }
    mx_std_pushinteger(ls, n);
    return 2;
}

int32_t mx_std_string_dump(mx_std_state_t *ls) {
    mx_std_checktype(ls, 1, MX_LUA_TYPE_FUNCTION);
    if (ls->vm->std_error.is_set) {
        return 0;
    }
    mx_obj_t fn = *mx_std_at(ls, 1);
    if (!mx_obj_is_closure(fn)) {
        return mx_std_argerror(ls, 1, "Lua function expected");
    }
    mx_str_t *out = mx_dump_function(ls->vm, mx_obj_get_closure(fn)->block, mx_std_toboolean(ls, 2));
    if (out == NULL) {
        return mx_std_error(ls, "unable to dump given function");
    }
    mx_std_pushlstring(ls, out->buf, out->len);
    mx_str_free(out);
    return 1;
}

void mx_ffi_string_find(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_find_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_find, "find", args, (int32_t)nargs);
    }
}

bool mx_ffi_string_find_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs < 2 || nargs > 4 || args[0].kind != MX_KIND_STRING || args[1].kind != MX_KIND_STRING || (nargs >= 3 && !mx_obj_is_int(args[2]))) {
        return false;
    }
    mx_str_t *sb = mx_obj_get_string(args[0]);
    mx_str_t *pb = mx_obj_get_string(args[1]);
    int64_t init = mx_std_pat_init(nargs, args, sb->len);
    if (init <= (int64_t)sb->len + 1 && (nargs < 4 || !mx_obj_is_truthy(args[3])) && mx_std_pat_has_special(pb->buf, pb->len)) {
        mx_pattern_captures_t scratch;
        mx_pattern_result_t res = mx_pattern_match(&mx_lua_of(vm)->patterns, &scratch, sb->buf, sb->len, pb->buf, pb->len, (size_t)init - 1);
        if (res.status == MX_PATTERN_ERROR || (res.status == MX_PATTERN_MATCHED && (res.match.is_unfinished || res.match.len > MX_RUN_SMALL - 2))) {
            return false;
        } else if (res.status != MX_PATTERN_MATCHED) {
            args[0] = mx_obj_of_nil();
            vm->rets.len = 1;
            return true;
        } else {
            args[0] = mx_obj_of_int((int64_t)res.match.start + 1);
            args[1] = mx_obj_of_int((int64_t)res.match.stop);
            mx_std_pat_put_captures(vm, args + 2, sb->buf, &res.match);
            vm->rets.len = res.match.len + 2;
            return true;
        }
    }
    const char *found;
    if (init > (int64_t)sb->len + 1) {
        found = NULL;
    } else {
        found = mx_std_pat_lmemfind(sb->buf + init - 1, sb->len - (size_t)init + 1, pb->buf, pb->len);
    }
    if (found == NULL) {
        args[0] = mx_obj_of_nil();
        vm->rets.len = 1;
    } else {
        args[0] = mx_obj_of_int((found - sb->buf) + 1);
        args[1] = mx_obj_of_int((found - sb->buf) + (int64_t)pb->len);
        vm->rets.len = 2;
    }
    return true;
}

mx_obj_t mx_std_str_mapped(mx_t *vm, const mx_str_t *src, mx_std_str_map_t map) {
    char tmp[MX_STR_SSO_CAP];
    size_t len = src->len;
    const uint8_t *table = NULL;
    if (map == MX_STD_STR_MAP_UPPER) {
        table = mx_lua_of(vm)->upper;
    } else if (map == MX_STD_STR_MAP_LOWER) {
        table = mx_lua_of(vm)->lower;
    }
    size_t same = 0;
    while (table != NULL && same < len && table[(uint8_t)src->buf[same]] == (uint8_t)src->buf[same]) {
        same += 1;
    }
    if (table != NULL && same == len) {
        return mx_obj_of_string((mx_str_t *)src);
    }
    mx_str_t *out;
    char *dst;
    if (len <= MX_STR_SSO_CAP) {
        out = NULL;
        dst = tmp;
    } else {
        out = mx_str_new_gc_sized(vm, (uint32_t)len);
        dst = out->buf;
    }
    if (table != NULL) {
        for (size_t i = 0; i < len; i++) {
            dst[i] = (char)table[(uint8_t)src->buf[i]];
        }
    } else {
        for (size_t i = 0; i < len; i++) {
            dst[i] = src->buf[len - 1 - i];
        }
    }
    if (out == NULL) {
        return mx_std_str_of(vm, tmp, len);
    } else {
        out->buf[len] = '\0';
        out->len = (uint32_t)len;
        return mx_obj_of_string(out);
    }
}

bool mx_ffi_string_mapped_fast(mx_t *vm, size_t nargs, mx_obj_t *args, mx_std_str_map_t map) {
    if (nargs >= 1 && args[0].kind == MX_KIND_STRING) {
        args[0] = mx_std_str_mapped(vm, mx_obj_get_string(args[0]), map);
        vm->rets.len = 1;
        return true;
    } else {
        return false;
    }
}

bool mx_ffi_string_upper_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    return mx_ffi_string_mapped_fast(vm, nargs, args, MX_STD_STR_MAP_UPPER);
}

bool mx_ffi_string_lower_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    return mx_ffi_string_mapped_fast(vm, nargs, args, MX_STD_STR_MAP_LOWER);
}

bool mx_ffi_string_reverse_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    return mx_ffi_string_mapped_fast(vm, nargs, args, MX_STD_STR_MAP_REVERSE);
}

bool mx_ffi_string_format_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs == 0 || !mx_obj_is_string(args[0])) {
        return false;
    }
    const mx_str_t *fmt = mx_obj_get_string(args[0]);
    char out[MX_STR_FORMAT_STAGE];
    size_t len = 0;
    size_t at = 0;
    size_t arg = 1;
    while (at < fmt->len) {
        if (len == sizeof(out)) {
            return false;
        } else if (fmt->buf[at] != '%') {
            out[len] = fmt->buf[at];
            len += 1;
            at += 1;
        } else {
            mx_std_fmt_spec_t spec = mx_std_fmt_spec(fmt->buf + at + 1, fmt->len - at - 1);
            if (spec.conv == '%' && spec.len == 1) {
                out[len] = '%';
                len += 1;
            } else if (arg < nargs) {
                mx_std_fmt_put_t put = mx_std_fmt_put(out + len, sizeof(out) - len, spec, args[arg]);
                if (!put.is_done) {
                    return false;
                }
                len += put.len;
                arg += 1;
            } else {
                return false;
            }
            at += 1 + spec.len;
        }
    }
    args[0] = mx_std_str_of(vm, out, len);
    vm->rets.len = 1;
    return true;
}

void mx_ffi_string_format(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_format_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_format, "format", args, (int32_t)nargs);
    }
}

void mx_ffi_string_gmatch(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_std_dispatch(vm, mx_std_string_gmatch, "gmatch", args, (int32_t)nargs);
}

void mx_ffi_string_gsub(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_gsub_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_gsub, "gsub", args, (int32_t)nargs);
    }
}

bool mx_ffi_string_gsub_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs != 3 || !mx_obj_is_string(args[0]) || !mx_obj_is_string(args[1])) {
        return false;
    }
    mx_kind_t rk = args[2].kind;
    bool is_rep = rk == MX_KIND_STRING || mx_kind_is_number(rk) || mx_obj_is_table(args[2]) || rk == MX_KIND_CLOSURE || rk == MX_KIND_FFI || rk == vm->kinds.cfn;
    mx_str_t *sb = mx_obj_get_string(args[0]);
    mx_str_t *pb = mx_obj_get_string(args[1]);
    if (!is_rep || pb->len == 0 || pb->buf[0] == '^') {
        return false;
    } else if (mx_std_pat_is_plain(pb->buf, pb->len)) {
        if (mx_std_pat_lmemfind(sb->buf, sb->len, pb->buf, pb->len) != NULL) {
            return false;
        }
    } else {
        mx_pattern_prog_t own;
        const mx_pattern_prog_t *prog = mx_pattern_prog(&mx_lua_of(vm)->patterns, &own, pb->buf, pb->len);
        mx_pattern_captures_t scratch;
        mx_pattern_result_t res = mx_pattern_search(&scratch, prog, sb->buf, sb->len, 0, false);
        if (prog == &own) {
            mx_pattern_prog_free(&own);
        }
        if (res.status != MX_PATTERN_NOMATCH) {
            return false;
        }
    }
    args[1] = mx_obj_of_int(0);
    vm->rets.len = 2;
    return true;
}

bool mx_ffi_string_len_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs >= 1 && args[0].kind == MX_KIND_STRING) {
        args[0] = mx_obj_of_int((int64_t)mx_obj_get_string_raw(args[0])->len);
        vm->rets.len = 1;
        return true;
    } else {
        return false;
    }
}

void mx_ffi_string_len(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_len_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_len, "len", args, (int32_t)nargs);
    }
}

void mx_ffi_string_lower(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_lower_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_lower, "lower", args, (int32_t)nargs);
    }
}

mx_obj_t mx_std_str_of(mx_t *vm, const char *ptr, size_t len) {
    if (len == 1) {
        return mx_std_char_str(vm, ptr[0]);
    } else if (len >= 2 && len <= MX_STR_CACHE_MAX) {
        return mx_obj_of_string(mx_str_cache_get(vm, ptr, (uint32_t)len));
    } else {
        mx_str_t *out = mx_str_new_gc_sized(vm, (uint32_t)len);
        if (len > 0) {
            memcpy(out->buf, ptr, len);
            out->buf[len] = '\0';
            out->len = (uint32_t)len;
        }
        return mx_obj_of_string(out);
    }
}

mx_obj_t mx_std_str_slice(mx_t *vm, const mx_str_t *s, int64_t first, int64_t last) {
    int64_t i = mx_std_str_start(first, s->len);
    int64_t j = mx_std_str_end(last, s->len);
    if (i > j) {
        return mx_std_str_of(vm, s->buf, 0);
    } else {
        return mx_std_str_of(vm, s->buf + i - 1, (size_t)(j - i + 1));
    }
}

bool mx_ffi_string_match_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs < 2 || nargs > 3 || args[0].kind != MX_KIND_STRING || args[1].kind != MX_KIND_STRING || (nargs == 3 && !mx_obj_is_int(args[2]))) {
        return false;
    }
    mx_str_t *sb = mx_obj_get_string(args[0]);
    mx_str_t *pb = mx_obj_get_string(args[1]);
    int64_t init = mx_std_pat_init(nargs, args, sb->len);
    if (init > (int64_t)sb->len + 1) {
        args[0] = mx_obj_of_nil();
        vm->rets.len = 1;
        return true;
    } else if (mx_std_pat_is_plain(pb->buf, pb->len)) {
        if (mx_std_pat_lmemfind(sb->buf + init - 1, sb->len - (size_t)init + 1, pb->buf, pb->len) == NULL) {
            args[0] = mx_obj_of_nil();
        } else {
            args[0] = args[1];
        }
        vm->rets.len = 1;
        return true;
    }
    mx_pattern_captures_t scratch;
    mx_pattern_result_t res = mx_pattern_match(&mx_lua_of(vm)->patterns, &scratch, sb->buf, sb->len, pb->buf, pb->len, (size_t)init - 1);
    if (res.status == MX_PATTERN_ERROR || (res.status == MX_PATTERN_MATCHED && (res.match.is_unfinished || res.match.len > MX_RUN_SMALL))) {
        return false;
    } else if (res.status != MX_PATTERN_MATCHED) {
        args[0] = mx_obj_of_nil();
        vm->rets.len = 1;
        return true;
    } else if (res.match.len == 0 && res.match.start == 0 && res.match.stop == sb->len) {
        vm->rets.len = 1;
        return true;
    } else if (res.match.len == 0) {
        args[0] = mx_std_str_of(vm, sb->buf + res.match.start, res.match.stop - res.match.start);
        vm->rets.len = 1;
        return true;
    } else {
        mx_std_pat_put_captures(vm, args, sb->buf, &res.match);
        vm->rets.len = res.match.len;
        return true;
    }
}

void mx_ffi_string_match(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_match_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_match, "match", args, (int32_t)nargs);
    }
}

void mx_ffi_string_reverse(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_reverse_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_reverse, "reverse", args, (int32_t)nargs);
    }
}

void mx_ffi_string_upper(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_upper_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_upper, "upper", args, (int32_t)nargs);
    }
}

void mx_ffi_string_pack(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_std_dispatch(vm, mx_std_string_pack, "pack", args, (int32_t)nargs);
}

void mx_ffi_string_unpack(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_unpack_ints(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_unpack, "unpack", args, (int32_t)nargs);
    }
}

void mx_ffi_string_packsize(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_std_dispatch(vm, mx_std_string_packsize, "packsize", args, (int32_t)nargs);
}

bool mx_ffi_string_sub_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs >= 2 && args[0].kind == MX_KIND_STRING && mx_obj_is_int(args[1])
        && (nargs < 3 || mx_obj_is_int(args[2]))) {
        int64_t last;
        if (nargs >= 3) {
            last = mx_obj_get_int(args[2]);
        } else {
            last = -1;
        }
        args[0] = mx_std_str_slice(vm, mx_obj_get_string(args[0]), mx_obj_get_int(args[1]), last);
        vm->rets.len = 1;
        return true;
    } else {
        return false;
    }
}

void mx_ffi_string_sub(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_sub_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_sub, "sub", args, (int32_t)nargs);
    }
}

bool mx_ffi_string_byte_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs >= 1 && nargs <= 2 && args[0].kind == MX_KIND_STRING
        && (nargs < 2 || mx_obj_is_int(args[1]))) {
        mx_str_t *buf = mx_obj_get_string(args[0]);
        size_t len = buf->len;
        int64_t i;
        if (nargs >= 2) {
            i = mx_std_str_relat(mx_obj_get_int(args[1]), len);
        } else {
            i = 1;
        }
        if (i < 1 || i > (int64_t)len) {
            args[0] = mx_obj_of_nil();
            vm->rets.len = 0;
        } else {
            args[0] = mx_obj_of_int((uint8_t)buf->buf[i - 1]);
            vm->rets.len = 1;
        }
        return true;
    } else if (nargs == 3 && args[0].kind == MX_KIND_STRING && mx_obj_is_int(args[1]) && mx_obj_is_int(args[2])) {
        const mx_str_t *buf = mx_obj_get_string(args[0]);
        int64_t i = mx_std_str_start(mx_obj_get_int(args[1]), buf->len);
        int64_t j = mx_std_str_end(mx_obj_get_int(args[2]), buf->len);
        if (i > j) {
            args[0] = mx_obj_of_nil();
            vm->rets.len = 0;
            return true;
        } else if (j - i >= MX_RUN_SMALL) {
            return false;
        } else {
            for (int64_t k = i; k <= j; k++) {
                args[k - i] = mx_obj_of_int((uint8_t)buf->buf[k - 1]);
            }
            vm->rets.len = (uint32_t)(j - i + 1);
            return true;
        }
    } else {
        return false;
    }
}

void mx_ffi_string_byte(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_byte_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_byte, "byte", args, (int32_t)nargs);
    }
}

bool mx_ffi_string_char_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs > MX_STR_LEN_MAX) {
        return false;
    } else if (nargs > MX_STR_SSO_CAP) {
        mx_str_t *out = mx_str_new_gc_sized(vm, (uint32_t)nargs);
        if (!mx_str_from_codes(out->buf, args, nargs)) {
            return false;
        }
        out->buf[nargs] = '\0';
        out->len = (uint32_t)nargs;
        args[0] = mx_obj_of_string(out);
    } else {
        char tmp[MX_STR_SSO_CAP];
        if (!mx_str_from_codes(tmp, args, nargs)) {
            return false;
        }
        args[0] = mx_std_str_of(vm, tmp, nargs);
    }
    vm->rets.len = 1;
    return true;
}

void mx_ffi_string_char(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_char_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_char, "char", args, (int32_t)nargs);
    }
}

bool mx_ffi_string_rep_sep(mx_t *vm, mx_obj_t *args) {
    const mx_str_t *s = mx_obj_get_string(args[0]);
    const mx_str_t *sep = mx_obj_get_string(args[2]);
    int64_t n = mx_obj_get_int(args[1]);
    size_t unit = (size_t)s->len + sep->len;
    if (n <= 0 || unit == 0) {
        args[0] = mx_std_str_of(vm, "", 0);
    } else if ((uint64_t)n > MX_STD_MAX_STRING / unit || !mx_mem_fits(sizeof(mx_str_t) + (size_t)n * unit + 1)) {
        return false;
    } else {
        mx_str_t *out = mx_str_new_gc_sized(vm, (uint32_t)((size_t)n * unit - sep->len));
        mx_str_copy(out->buf, s->buf, s->len);
        out->len = s->len;
        for (int64_t i = 1; i < n; i++) {
            mx_str_copy(out->buf + out->len, sep->buf, sep->len);
            out->len += sep->len;
            mx_str_copy(out->buf + out->len, s->buf, s->len);
            out->len += s->len;
        }
        out->buf[out->len] = '\0';
        args[0] = mx_obj_of_string(out);
    }
    vm->rets.len = 1;
    return true;
}

bool mx_ffi_string_rep_fast(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (nargs < 2 || nargs > 3 || args[0].kind != MX_KIND_STRING || !mx_obj_is_int(args[1])) {
        return false;
    } else if (nargs == 3 && args[2].kind == MX_KIND_STRING) {
        return mx_ffi_string_rep_sep(vm, args);
    } else if (nargs == 3) {
        return false;
    }
    mx_str_t *buf = mx_obj_get_string(args[0]);
    int64_t n = mx_obj_get_int(args[1]);
    size_t nslots = sizeof(vm->rep_cache) / sizeof(vm->rep_cache[0]);
    mx_rep_cache_t *slot = &vm->rep_cache[(((uintptr_t)buf >> 4) ^ (uint64_t)n) & (nslots - 1)];
    if (slot->src == buf && slot->count == n) {
        args[0] = mx_obj_of_string(slot->out);
    } else if (n <= 0 || buf->len == 0) {
        args[0] = mx_obj_intern_strn(vm, "", 0);
    } else if ((uint64_t)n > MX_STD_MAX_STRING / buf->len || !mx_mem_fits(sizeof(mx_str_t) + (size_t)n * buf->len + 1)) {
        return false;
    } else if (n > 1 && (uint64_t)n * buf->len <= MX_INTERN_MAX_LEN) {
        char tmp[MX_INTERN_MAX_LEN];
        uint32_t len = (uint32_t)n * buf->len;
        if (buf->len == 1) {
            memset(tmp, buf->buf[0], len);
        } else {
            for (uint32_t i = 0; i < len; i++) {
                tmp[i] = buf->buf[i % buf->len];
            }
        }
        args[0] = mx_obj_intern_strn(vm, tmp, len);
        *slot = (mx_rep_cache_t) { .src = buf, .out = mx_obj_get_string(args[0]), .count = n };
    } else if (n > 1) {
        mx_str_t *out = mx_str_new_gc_sized(vm, (uint32_t)((uint64_t)buf->len * (uint64_t)n));
        for (int64_t i = 0; i < n; i++) {
            memcpy(&out->buf[out->len], buf->buf, buf->len);
            out->len += buf->len;
        }
        out->buf[out->len] = '\0';
        args[0] = mx_obj_of_string(out);
    }
    vm->rets.len = 1;
    return true;
}

void mx_ffi_string_rep(mx_t *vm, size_t nargs, mx_obj_t *args) {
    if (!mx_ffi_string_rep_fast(vm, nargs, args)) {
        mx_std_dispatch(vm, mx_std_string_rep, "rep", args, (int32_t)nargs);
    }
}

const mx_std_reg_t mx_std_string_regs[] = {
    (mx_std_reg_t) { .name = "dump", .fn = mx_std_string_dump },
    (mx_std_reg_t) { .name = "byte", .fn = mx_std_string_byte, .ffi = mx_ffi_string_byte },
    (mx_std_reg_t) { .name = "char", .fn = mx_std_string_char, .ffi = mx_ffi_string_char },
    (mx_std_reg_t) { .name = "find", .fn = mx_std_string_find, .ffi = mx_ffi_string_find },
    (mx_std_reg_t) { .name = "format", .fn = mx_std_string_format, .ffi = mx_ffi_string_format },
    (mx_std_reg_t) { .name = "gmatch", .fn = mx_std_string_gmatch, .ffi = mx_ffi_string_gmatch },
    (mx_std_reg_t) { .name = "gsub", .fn = mx_std_string_gsub, .ffi = mx_ffi_string_gsub },
    (mx_std_reg_t) { .name = "len", .fn = mx_std_string_len, .ffi = mx_ffi_string_len },
    (mx_std_reg_t) { .name = "lower", .fn = mx_std_string_lower, .ffi = mx_ffi_string_lower },
    (mx_std_reg_t) { .name = "match", .fn = mx_std_string_match, .ffi = mx_ffi_string_match },
    (mx_std_reg_t) { .name = "rep", .fn = mx_std_string_rep, .ffi = mx_ffi_string_rep },
    (mx_std_reg_t) { .name = "reverse", .fn = mx_std_string_reverse, .ffi = mx_ffi_string_reverse },
    (mx_std_reg_t) { .name = "sub", .fn = mx_std_string_sub, .ffi = mx_ffi_string_sub },
    (mx_std_reg_t) { .name = "upper", .fn = mx_std_string_upper, .ffi = mx_ffi_string_upper },
    (mx_std_reg_t) { .name = "pack", .fn = mx_std_string_pack, .ffi = mx_ffi_string_pack },
    (mx_std_reg_t) { .name = "unpack", .fn = mx_std_string_unpack, .ffi = mx_ffi_string_unpack },
    (mx_std_reg_t) { .name = "packsize", .fn = mx_std_string_packsize, .ffi = mx_ffi_string_packsize },
    (mx_std_reg_t) {},
};

void mx_std_open_string(mx_std_state_t *ls) {
    mx_std_newlib(ls, "string", mx_std_string_regs);
    mx_std_pop(ls, 1);
}

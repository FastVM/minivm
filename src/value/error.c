
#include "error.h"
#include "obj.h"
#include "string.h"
#include "../vm/gc.h"

const char *const mx_varhint_names[] = {
    [MX_VARHINT_NONE] = "",
    [MX_VARHINT_LOCAL] = "local",
    [MX_VARHINT_GLOBAL] = "global",
    [MX_VARHINT_FIELD] = "field",
    [MX_VARHINT_METHOD] = "method",
    [MX_VARHINT_UPVALUE] = "upvalue",
    [MX_VARHINT_CONSTANT] = "constant",
    [MX_VARHINT_FOR_ITERATOR] = "for iterator",
};

uint32_t mx_source_scan(const char *src, uint32_t len, uint32_t *lines) {
    uint32_t n = 1;
    if (memchr(src, '\r', len) == NULL) {
        const char *end = src + len;
        const char *at = memchr(src, '\n', len);
        while (at != NULL) {
            at += 1;
            if (lines != NULL) {
                lines[n] = (uint32_t)(at - src);
            }
            n += 1;
            at = memchr(at, '\n', (size_t)(end - at));
        }
    } else {
        uint32_t i = 0;
        while (i < len) {
            char c = src[i];
            i += 1;
            if (c == '\n' || c == '\r') {
                if (i < len && (src[i] == '\n' || src[i] == '\r') && src[i] != c) {
                    i += 1;
                }
                if (lines != NULL) {
                    lines[n] = i;
                }
                n += 1;
            }
        }
    }
    return n;
}

const mx_source_t *mx_source_new(mx_t *vm, const char *file, const char *src, uint32_t len) {
    uint32_t nlines = mx_source_scan(src, len, NULL);
    uint32_t *lines = mx_arena_alloc(&vm->unit->arena, sizeof(uint32_t) * nlines);
    lines[0] = 0;
    if (nlines != 1) {
        mx_source_scan(src, len, lines);
    }
    return mx_source_of_lines(vm, file, lines, nlines, len);
}

const mx_source_t *mx_source_of_lines(mx_t *vm, const char *file, const uint32_t *lines, uint32_t nlines, uint32_t len) {
    mx_source_t *source = mx_arena_alloc(&vm->unit->arena, sizeof(mx_source_t));
    *source = (mx_source_t) {
        .file = file,
        .lines = lines,
        .len = len,
        .nlines = nlines,
    };
    vm->arenas.ir.sources += (uint32_t)(sizeof(uint32_t) * nlines + sizeof(mx_source_t));
    return source;
}

uint32_t mx_source_line(const mx_source_t *source, uint32_t byte) {
    uint32_t lo = 0;
    uint32_t hi = source->nlines;
    while (hi - lo > 1) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (source->lines[mid] <= byte) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return lo + 1;
}

mx_error_chunkid_t mx_error_chunkid(const char *file) {
    mx_error_chunkid_t got;
    size_t cap = sizeof(got.id);
    if (file == NULL) {
        memcpy(got.id, "?", 2);
    } else if (file[0] == '=' || file[0] == '@') {
        size_t len = strlen(file + 1);
        if (file[0] == '@' && len >= cap) {
            memcpy(got.id, "...", 3);
            memcpy(got.id + 3, file + 1 + len - (cap - 4), cap - 4);
            got.id[cap - 1] = '\0';
        } else {
            size_t n;
            if (len > cap - 1) {
                n = cap - 1;
            } else {
                n = len;
            }
            memcpy(got.id, file + 1, n);
            got.id[n] = '\0';
        }
    } else {
        const char *nl = strchr(file, '\n');
        size_t len = strlen(file);
        size_t room = cap - sizeof("[string \"...\"]");
        if (nl == NULL && len < room) {
            snprintf(got.id, cap, "[string \"%s\"]", file);
        } else {
            size_t line;
            if (nl != NULL) {
                line = (size_t)(nl - file);
            } else {
                line = len;
            }
            size_t n;
            if (line > room) {
                n = room;
            } else {
                n = line;
            }
            snprintf(got.id, cap, "[string \"%.*s...\"]", (int32_t)n, file);
        }
    }
    return got;
}

mx_error_t *mx_error_new(mx_t *vm, mx_obj_t payload) {
    mx_error_t *err = mx_gc_alloc(vm, sizeof(mx_error_t));
    *err = (mx_error_t) {
        .head = (mx_obj_head_t) { .kind = MX_KIND_ERROR },
        .payload_kind = payload.kind,
        .payload = payload.val,
    };
    return err;
}

mx_obj_t mx_error_raw_vformat(mx_t *vm, mx_error_operand_t operand, const char *fmt, va_list ap) {
    mx_str_t *msg = mx_str_new_gc_vformat(vm, fmt, ap);
    mx_error_t *err = mx_error_new(vm, mx_obj_of_string(msg));
    err->is_raw = true;
    err->operand = operand;
    return mx_obj_of_error(err);
}

mx_obj_t mx_error_raw(mx_t *vm, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    mx_obj_t err = mx_error_raw_vformat(vm, MX_ERROR_OPERAND_NONE, fmt, ap);
    va_end(ap);
    return err;
}

mx_obj_t mx_error_raw_operand(mx_t *vm, mx_error_operand_t operand, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    mx_obj_t err = mx_error_raw_vformat(vm, operand, fmt, ap);
    va_end(ap);
    return err;
}

mx_obj_t mx_error_value(mx_t *vm, mx_obj_t payload) {
    return mx_obj_of_error(mx_error_new(vm, payload));
}

mx_obj_t mx_error_memory(mx_t *vm) {
    mx_obj_t err = mx_error_value(vm, mx_obj_new_string(vm, "not enough memory"));
    mx_obj_get_error(err)->is_memory = true;
    return err;
}

_Static_assert(MX_ERROR_WHERE_CAP >= sizeof(mx_error_chunkid_t) + MX_STR_INT_DIGITS + 3, "chunk id, line and separators fit");

uint32_t mx_error_line_digits(char *digits, const mx_location_range_t *range) {
    if (range->source->nlines == 0) {
        digits[MX_STR_INT_DIGITS - 1] = '?';
        return MX_STR_INT_DIGITS - 1;
    } else {
        return mx_str_int_digits(digits, mx_source_line(range->source, range->start));
    }
}

mx_error_where_t mx_error_where_of(const mx_location_range_t *range) {
    mx_error_where_t where = { .len = 0 };
    if (range != NULL && range->source != NULL) {
        mx_error_chunkid_t id = mx_error_chunkid(range->source->file);
        uint32_t idlen = (uint32_t)strlen(id.id);
        char digits[MX_STR_INT_DIGITS];
        uint32_t at = mx_error_line_digits(digits, range);
        uint32_t numlen = MX_STR_INT_DIGITS - at;
        memcpy(where.text, id.id, idlen);
        where.text[idlen] = ':';
        memcpy(where.text + idlen + 1, digits + at, numlen);
        memcpy(where.text + idlen + 1 + numlen, ": ", 2);
        where.len = idlen + numlen + 3;
    }
    return where;
}

void mx_error_where(mx_str_t *out, const mx_location_range_t *range) {
    mx_error_where_t where = mx_error_where_of(range);
    if (where.len != 0) {
        mx_str_append(out, where.text, where.len);
    }
}

mx_obj_t mx_error_message(mx_t *vm, const mx_location_range_t *range, const char *fmt, ...) {
    mx_str_t *msg = mx_str_new_gc(vm);
    mx_error_where(msg, range);
    va_list ap;
    va_start(ap, fmt);
    mx_str_vformat(msg, fmt, ap);
    va_end(ap);
    return mx_error_value(vm, mx_obj_of_string(msg));
}

void mx_error_locate(mx_t *vm, mx_error_t *err, const mx_location_range_t *range) {
    if (err->is_raw) {
        mx_str_t *raw = mx_str_flat((mx_str_t *)mx_ref_obj(err->payload.ref));
        mx_varname_t name;
        if (err->operand != MX_ERROR_OPERAND_NONE && range != NULL && range->names[err->operand - MX_ERROR_OPERAND_LHS].name != NULL) {
            name = range->names[err->operand - MX_ERROR_OPERAND_LHS];
        } else {
            name = (mx_varname_t) { .name = NULL, .kind = MX_VARHINT_NONE };
        }
        const char *space = memchr(raw->buf, ' ', raw->len);
        uint32_t split;
        if (err->is_hint_inline && space != NULL) {
            split = (uint32_t)(space - raw->buf);
        } else {
            split = raw->len;
        }
        mx_error_chunkid_t id;
        char digits[MX_STR_INT_DIGITS];
        uint32_t idlen = 0;
        uint32_t at = MX_STR_INT_DIGITS;
        if (range != NULL && range->source != NULL) {
            id = mx_error_chunkid(range->source->file);
            idlen = (uint32_t)strlen(id.id);
            at = mx_error_line_digits(digits, range);
        }
        uint32_t numlen = MX_STR_INT_DIGITS - at;
        const char *hint = mx_varhint_names[name.kind];
        uint32_t hintlen = 0;
        uint32_t namelen = 0;
        if (name.kind != MX_VARHINT_NONE) {
            hintlen = (uint32_t)strlen(hint);
            namelen = (uint32_t)strlen(name.name);
        }
        uint32_t total = raw->len;
        if (idlen != 0 || numlen != 0) {
            total += idlen + numlen + 3;
        }
        if (name.kind != MX_VARHINT_NONE) {
            total += hintlen + namelen + 6;
        }
        mx_str_t *msg = mx_str_new_gc_sized(vm, total);
        char *w = msg->buf;
        if (idlen != 0 || numlen != 0) {
            mx_str_copy(w, id.id, idlen);
            w += idlen;
            *w = ':';
            w += 1;
            mx_str_copy(w, &digits[at], numlen);
            w += numlen;
            mx_str_copy(w, ": ", 2);
            w += 2;
        }
        mx_str_copy(w, raw->buf, split);
        w += split;
        if (name.kind != MX_VARHINT_NONE) {
            mx_str_copy(w, " (", 2);
            w += 2;
            mx_str_copy(w, hint, hintlen);
            w += hintlen;
            mx_str_copy(w, " '", 2);
            w += 2;
            mx_str_copy(w, name.name, namelen);
            w += namelen;
            mx_str_copy(w, "')", 2);
            w += 2;
        }
        mx_str_copy(w, raw->buf + split, raw->len - split);
        w += raw->len - split;
        *w = '\0';
        msg->len = total;
        mx_gc_write_barrier(vm, err, mx_obj_of_string(msg));
        err->payload_kind = MX_KIND_STRING;
        err->payload = mx_obj_of_string(msg).val;
        err->is_raw = false;
    }
}

mx_obj_t mx_error_payload(mx_obj_t err) {
    mx_error_t *e = mx_obj_get_error(err);
    return mx_obj_of_raw(e->payload_kind, e->payload);
}

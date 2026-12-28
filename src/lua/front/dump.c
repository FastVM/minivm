
#include "dump.h"
#include "parse.h"
#include "../rt/prim.h"
#include "../../run/unit.h"
#include "../../value/error.h"
#include "../../value/obj.h"

mx_ffi_t *const mx_dump_prims[MX_DUMP_PRIM_COUNT] = {
    [MX_DUMP_PRIM_TABLE_APPEND] = mx_prim_table_append,
    [MX_DUMP_PRIM_PACK] = mx_prim_pack,
    [MX_DUMP_PRIM_FORPREP_INITIAL] = mx_prim_forprep_initial,
    [MX_DUMP_PRIM_FORPREP_LIMIT] = mx_prim_forprep_limit,
    [MX_DUMP_PRIM_FORPREP_STEP] = mx_prim_forprep_step,
    [MX_DUMP_PRIM_GLOBAL_FRESH] = mx_prim_global_fresh,
    [MX_DUMP_PRIM_CLOSE_CHECK] = mx_prim_close_check,
    [MX_DUMP_PRIM_CLOSE_CALL] = mx_prim_close_call,
    [MX_DUMP_PRIM_LIST] = mx_prim_list,
};

const char *const mx_dump_field_errors[MX_DUMP_FIELD_COUNT] = {
    [MX_DUMP_FIELD_SIGNATURE] = "not a binary chunk",
    [MX_DUMP_FIELD_VERSION] = "version mismatch",
    [MX_DUMP_FIELD_FORMAT] = "format mismatch",
    [MX_DUMP_FIELD_DATA] = "corrupted chunk",
    [MX_DUMP_FIELD_INT_SIZE] = "int size mismatch",
    [MX_DUMP_FIELD_INT] = "int format mismatch",
    [MX_DUMP_FIELD_INSTR_SIZE] = "instruction size mismatch",
    [MX_DUMP_FIELD_INSTR] = "instruction format mismatch",
    [MX_DUMP_FIELD_INTEGER_SIZE] = "Lua integer size mismatch",
    [MX_DUMP_FIELD_INTEGER] = "Lua integer format mismatch",
    [MX_DUMP_FIELD_FLOAT_SIZE] = "Lua number size mismatch",
    [MX_DUMP_FIELD_FLOAT] = "Lua number format mismatch",
    [MX_DUMP_FIELD_CODE] = "not a MiniVM chunk",
};

void mx_dump_header_put(mx_dump_header_t *h, mx_dump_field_t field, const void *data, size_t len) {
    size_t at;
    if (field == 0) {
        at = 0;
    } else {
        at = h->ends[field - 1];
    }
    memcpy(h->bytes + at, data, len);
    h->ends[field] = at + len;
}

void mx_dump_header_init(mx_dump_header_t *h) {
    int check_int = MX_DUMP_CHECK_INT;
    uint32_t check_instr = MX_DUMP_CHECK_INSTR;
    int64_t check_integer = MX_DUMP_CHECK_INT;
    double check_float = MX_DUMP_CHECK_FLOAT;
    mx_dump_header_put(h, MX_DUMP_FIELD_SIGNATURE, MX_DUMP_SIGNATURE, sizeof(MX_DUMP_SIGNATURE) - 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_VERSION, &(uint8_t) { MX_DUMP_VERSION }, 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_FORMAT, &(uint8_t) { MX_DUMP_FORMAT }, 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_DATA, MX_DUMP_DATA, sizeof(MX_DUMP_DATA) - 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_INT_SIZE, &(uint8_t) { sizeof(check_int) }, 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_INT, &check_int, sizeof(check_int));
    mx_dump_header_put(h, MX_DUMP_FIELD_INSTR_SIZE, &(uint8_t) { MX_DUMP_INSTR_BYTES }, 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_INSTR, &check_instr, sizeof(check_instr));
    mx_dump_header_put(h, MX_DUMP_FIELD_INTEGER_SIZE, &(uint8_t) { sizeof(check_integer) }, 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_INTEGER, &check_integer, sizeof(check_integer));
    mx_dump_header_put(h, MX_DUMP_FIELD_FLOAT_SIZE, &(uint8_t) { sizeof(check_float) }, 1);
    mx_dump_header_put(h, MX_DUMP_FIELD_FLOAT, &check_float, sizeof(check_float));
    mx_dump_header_put(h, MX_DUMP_FIELD_CODE, MX_DUMP_CODE, sizeof(MX_DUMP_CODE) - 1);
}

const char *mx_dump_header_check(const char *data, size_t len) {
    mx_dump_header_t h;
    mx_dump_header_init(&h);
    size_t at = 0;
    for (mx_dump_field_t f = 0; f < MX_DUMP_FIELD_COUNT; f++) {
        if (h.ends[f] > len) {
            return "truncated chunk";
        } else if (memcmp(data + at, h.bytes + at, h.ends[f] - at) != 0) {
            return mx_dump_field_errors[f];
        }
        at = h.ends[f];
    }
    return NULL;
}

void mx_dump_texts_add(mx_dump_texts_t *texts, mx_dump_text_t text) {
    if (texts->len == texts->cap) {
        texts->cap = texts->cap * 2 + 32;
        texts->ptr = mx_mem_realloc(texts->ptr, sizeof(mx_dump_text_t) * texts->cap);
    }
    texts->ptr[texts->len] = text;
    texts->len += 1;
}

void mx_dump_texts_rehash(mx_dump_texts_t *texts) {
    mx_mem_free(texts->slots);
    texts->nslots = texts->nslots * 2 + 64;
    while ((texts->nslots & (texts->nslots - 1)) != 0) {
        texts->nslots &= texts->nslots - 1;
    }
    texts->slots = mx_mem_calloc(sizeof(size_t) * texts->nslots);
    for (size_t i = 0; i < texts->len; i++) {
        size_t at = mx_str_hashn(texts->ptr[i].ptr, texts->ptr[i].len) & (texts->nslots - 1);
        while (texts->slots[at] != 0) {
            at = (at + 1) & (texts->nslots - 1);
        }
        texts->slots[at] = i + 1;
    }
}

void mx_dump_texts_free(mx_dump_texts_t *texts) {
    mx_mem_free(texts->ptr);
    mx_mem_free(texts->slots);
}

void mx_dump_uv(mx_dump_writer_t *w, uint64_t v) {
    uint8_t tmp[10];
    uint8_t *end = mx_ir_put_uv(tmp, v);
    mx_str_append(w->out, (const char *)tmp, (uint32_t)(end - tmp));
}

void mx_dump_text(mx_dump_writer_t *w, const char *data, size_t len) {
    mx_dump_texts_t *texts = &w->texts;
    if (texts->len * 2 >= texts->nslots) {
        mx_dump_texts_rehash(texts);
    }
    size_t at = mx_str_hashn(data, len) & (texts->nslots - 1);
    while (texts->slots[at] != 0) {
        size_t i = texts->slots[at] - 1;
        if (texts->ptr[i].len == len && memcmp(texts->ptr[i].ptr, data, len) == 0) {
            mx_dump_uv(w, MX_DUMP_TEXT_SEEN + i);
            return;
        }
        at = (at + 1) & (texts->nslots - 1);
    }
    mx_dump_texts_add(texts, (mx_dump_text_t) { .ptr = data, .len = len });
    texts->slots[at] = texts->len;
    mx_dump_uv(w, MX_DUMP_TEXT_NEW);
    mx_dump_uv(w, len);
    mx_str_append(w->out, data, (uint32_t)len);
}

void mx_dump_name(mx_dump_writer_t *w, const char *name) {
    if (name == NULL) {
        mx_dump_uv(w, MX_DUMP_TEXT_NONE);
    } else {
        mx_dump_text(w, name, strlen(name));
    }
}

void mx_dump_range(mx_dump_writer_t *w, const mx_location_range_t *range) {
    mx_dump_uv(w, range->start);
    for (uint32_t i = 0; i < 2; i++) {
        if (w->is_strip) {
            mx_str_append_byte(w->out, (char)MX_VARHINT_NONE);
        } else {
            mx_str_append_byte(w->out, (char)range->names[i].kind);
        }
        if (!w->is_strip && range->names[i].kind != MX_VARHINT_NONE) {
            mx_dump_name(w, range->names[i].name);
        }
    }
}

void mx_dump_arg(mx_dump_writer_t *w, mx_ir_arg_t arg) {
    mx_str_append_byte(w->out, (char)arg.type);
    if (arg.type == MX_IR_ARG_TYPE_REG) {
        mx_dump_uv(w, arg.reg);
    } else if (arg.type == MX_IR_ARG_TYPE_LIT) {
        mx_dump_lit(w, arg.lit);
    }
}

void mx_dump_lit(mx_dump_writer_t *w, mx_obj_t v) {
    switch (v.kind) {
        case MX_KIND_NIL: {
            mx_str_append_byte(w->out, MX_DUMP_LIT_NIL);
            break;
        }
        case MX_KIND_BOOLEAN: {
            if (mx_obj_get_boolean(v)) {
                mx_str_append_byte(w->out, MX_DUMP_LIT_TRUE);
            } else {
                mx_str_append_byte(w->out, MX_DUMP_LIT_FALSE);
            }
            break;
        }
        case MX_KIND_INT: {
            mx_str_append_byte(w->out, MX_DUMP_LIT_INT);
            mx_dump_uv(w, mx_ir_zigzag(mx_obj_get_int(v)));
            break;
        }
        case MX_KIND_FLOAT: {
            uint8_t bits[8];
            mx_ir_put_u64(bits, v.val.bits);
            mx_str_append_byte(w->out, MX_DUMP_LIT_FLOAT);
            mx_str_append(w->out, (const char *)bits, 8);
            break;
        }
        case MX_KIND_STRING: {
            mx_str_t *s = mx_obj_get_string(v);
            mx_str_append_byte(w->out, MX_DUMP_LIT_STRING);
            mx_dump_text(w, s->buf, s->len);
            break;
        }
        case MX_KIND_BLOCK: {
            mx_str_append_byte(w->out, MX_DUMP_LIT_FUNC);
            mx_dump_func(w, mx_obj_get_block(v));
            break;
        }
        case MX_KIND_FFI: {
            mx_dump_prim_t id = 0;
            while (id < MX_DUMP_PRIM_COUNT && mx_dump_prims[id] != mx_obj_get_ffi(v)) {
                id += 1;
            }
            w->is_bad = w->is_bad || id == MX_DUMP_PRIM_COUNT;
            mx_str_append_byte(w->out, MX_DUMP_LIT_PRIM);
            mx_dump_uv(w, id);
            break;
        }
        default: {
            w->is_bad = true;
            break;
        }
    }
}

uint32_t mx_dump_index(const mx_ir_blocks_t *blocks, const mx_ir_block_t *block) {
    for (uint32_t i = 0; i < blocks->len; i++) {
        if (blocks->ptr[i] == block) {
            return i;
        }
    }
    return UINT32_MAX;
}

void mx_dump_func(mx_dump_writer_t *w, mx_ir_block_t *head) {
    mx_ir_blocks_t blocks = (mx_ir_blocks_t) { .ptr = mx_mem_alloc(sizeof(mx_ir_block_t *) * 16), .len = 1, .cap = 16 };
    blocks.ptr[0] = head;
    for (uint32_t i = 0; i < blocks.len; i++) {
        for (uint32_t t = 0; t < 2; t++) {
            mx_ir_block_t *target = blocks.ptr[i]->branch_targets[t];
            if (target != NULL && mx_dump_index(&blocks, target) == UINT32_MAX) {
                if (blocks.len == blocks.cap) {
                    blocks.cap *= 2;
                    blocks.ptr = mx_mem_realloc(blocks.ptr, sizeof(mx_ir_block_t *) * blocks.cap);
                }
                blocks.ptr[blocks.len] = target;
                blocks.len += 1;
            }
        }
    }
    const mx_ir_func_t *func = head->func;
    mx_dump_uv(w, func->start);
    mx_dump_uv(w, func->stop);
    mx_str_append_byte(w->out, (char)(head->is_main | (func->is_vararg << 1) | (func->has_cells << 2) | (func->keeps_varargs << 3)));
    mx_dump_uv(w, func->nregs);
    mx_dump_uv(w, func->nparams);
    mx_dump_uv(w, func->nupvals);
    for (uint32_t i = 0; i < func->nupvals; i++) {
        if (w->is_strip) {
            mx_dump_name(w, NULL);
        } else {
            mx_dump_name(w, func->upvals[i].name);
        }
        mx_dump_uv(w, func->upvals[i].index);
        mx_str_append_byte(w->out, (char)func->upvals[i].is_local);
    }
    uint32_t nlocals;
    if (w->is_strip) {
        nlocals = 0;
    } else {
        nlocals = func->locals.len;
    }
    mx_dump_uv(w, nlocals);
    for (uint32_t i = 0; i < nlocals; i++) {
        const mx_ir_local_t *local = &func->locals.ptr[i];
        mx_dump_name(w, local->name);
        mx_dump_uv(w, local->reg);
        mx_dump_uv(w, local->start);
        mx_dump_uv(w, local->stop);
        mx_str_append_byte(w->out, (char)(local->is_param | (local->is_pack << 1)));
    }
    mx_dump_uv(w, blocks.len);
    for (uint32_t i = 0; i < blocks.len; i++) {
        mx_ir_block_t *block = blocks.ptr[i];
        uint32_t ninstrs = 0;
        mx_ir_cursor_t count = (mx_ir_cursor_t) {};
        while (mx_ir_block_next(block, block->code_len, &count).is_valid) {
            ninstrs += 1;
        }
        mx_dump_uv(w, ninstrs);
        mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
        for (mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur); step.is_valid; step = mx_ir_block_next(block, block->code_len, &cur)) {
            mx_str_append_byte(w->out, (char)step.instr.op);
            mx_location_range_t range = mx_ir_block_range(block, step.at);
            mx_dump_range(w, &range);
            if (step.instr.out.type == MX_IR_ARG_TYPE_REG) {
                mx_dump_uv(w, step.instr.out.reg + 1);
            } else {
                mx_dump_uv(w, 0);
            }
            uint32_t nargs = mx_ir_args_count(step.instr.args);
            mx_dump_uv(w, nargs);
            for (uint32_t a = 0; a < nargs; a++) {
                mx_dump_arg(w, step.instr.args[a]);
            }
        }
        mx_str_append_byte(w->out, (char)block->branch_op);
        for (uint32_t t = 0; t < 2; t++) {
            if (block->branch_targets[t] == NULL) {
                mx_dump_uv(w, 0);
            } else {
                mx_dump_uv(w, (uint64_t)mx_dump_index(&blocks, block->branch_targets[t]) + 1);
            }
        }
        mx_str_append_byte(w->out, (char)(block->branch_len != 0));
        if (block->branch_len != 0) {
            mx_ir_term_t br = mx_ir_block_branch(block);
            mx_ir_branch_args_t decoded;
            mx_ir_branch_args(&br, &decoded);
            uint16_t nargs = decoded.n;
            mx_location_range_t range = mx_ir_block_range(block, block->code_len);
            mx_dump_range(w, &range);
            if (br.out.type == MX_IR_ARG_TYPE_REG) {
                mx_dump_uv(w, br.out.reg + 1);
            } else {
                mx_dump_uv(w, 0);
            }
            mx_dump_uv(w, br.want);
            mx_dump_uv(w, nargs);
            for (uint16_t a = 0; a < nargs; a++) {
                mx_dump_arg(w, decoded.args[a]);
            }
        }
    }
    mx_mem_free(blocks.ptr);
}

mx_str_t *mx_dump_function(mx_t *vm, mx_ir_block_t *head, bool is_strip) {
    mx_dump_writer_t w = (mx_dump_writer_t) { .vm = vm, .out = mx_str_new(), .is_strip = is_strip };
    const mx_source_t *source = head->func->source;
    uint32_t len;
    if (head->func->stop > source->len) {
        len = source->len;
    } else {
        len = head->func->stop;
    }
    mx_dump_header_t header;
    mx_dump_header_init(&header);
    mx_str_append(w.out, (const char *)header.bytes, (uint32_t)header.ends[MX_DUMP_FIELD_COUNT - 1]);
    uint32_t nlines;
    if (is_strip || source->nlines == 0) {
        mx_dump_name(&w, "=?");
        nlines = 0;
    } else {
        mx_dump_name(&w, source->file);
        nlines = mx_source_line(source, len);
    }
    mx_dump_uv(&w, len);
    mx_dump_uv(&w, nlines);
    for (uint32_t i = 1; i < nlines; i++) {
        mx_dump_uv(&w, source->lines[i] - source->lines[i - 1]);
    }
    mx_dump_func(&w, head);
    mx_dump_texts_free(&w.texts);
    if (w.is_bad) {
        mx_str_free(w.out);
        return NULL;
    } else {
        return w.out;
    }
}

uint64_t mx_dump_read_uv(mx_dump_reader_t *r) {
    uint64_t v = 0;
    for (uint32_t shift = 0; shift < 64 && r->p < r->end; shift += 7) {
        uint8_t byte = r->p[0];
        r->p += 1;
        v |= (uint64_t)(byte & 0x7f) << shift;
        if ((byte & 0x80) == 0) {
            return v;
        }
    }
    r->is_truncated = r->is_truncated || r->p == r->end;
    r->is_bad = true;
    return 0;
}

void mx_dump_read_limit(mx_dump_reader_t *r, uint64_t n) {
    if (n > (uint64_t)(r->end - r->p)) {
        r->is_truncated = true;
        r->is_bad = true;
    }
}

const uint8_t *mx_dump_read_bytes(mx_dump_reader_t *r, size_t len) {
    if (r->is_bad) {
        return NULL;
    } else if (len > (size_t)(r->end - r->p)) {
        r->is_bad = true;
        r->is_truncated = true;
        return NULL;
    } else {
        const uint8_t *at = r->p;
        r->p += len;
        return at;
    }
}

mx_dump_text_t *mx_dump_read_text(mx_dump_reader_t *r) {
    uint64_t tag = mx_dump_read_uv(r);
    if (r->is_bad || tag == MX_DUMP_TEXT_NONE) {
        return NULL;
    } else if (tag == MX_DUMP_TEXT_NEW) {
        uint64_t len = mx_dump_read_uv(r);
        const uint8_t *at = mx_dump_read_bytes(r, len);
        if (at == NULL) {
            return NULL;
        } else {
            mx_dump_texts_add(&r->texts, (mx_dump_text_t) { .ptr = (const char *)at, .len = len });
            return &r->texts.ptr[r->texts.len - 1];
        }
    } else if (tag - MX_DUMP_TEXT_SEEN < r->texts.len) {
        return &r->texts.ptr[tag - MX_DUMP_TEXT_SEEN];
    } else {
        r->is_bad = true;
        return NULL;
    }
}

const char *mx_dump_read_name(mx_dump_reader_t *r) {
    mx_dump_text_t *text = mx_dump_read_text(r);
    if (text == NULL) {
        return NULL;
    } else {
        if (text->name == NULL) {
            char *name = mx_ir_alloc_bytes(r->vm, text->len + 1);
            memcpy(name, text->ptr, text->len);
            name[text->len] = '\0';
            text->name = name;
        }
        return text->name;
    }
}

mx_location_range_t mx_dump_read_range(mx_dump_reader_t *r) {
    mx_location_range_t range = (mx_location_range_t) {
        .source = r->source,
        .start = (uint32_t)mx_dump_read_uv(r),
    };
    for (uint32_t i = 0; i < 2; i++) {
        const uint8_t *kind = mx_dump_read_bytes(r, 1);
        if (kind != NULL && kind[0] > MX_VARHINT_FOR_ITERATOR) {
            r->is_bad = true;
        } else if (kind != NULL && kind[0] != MX_VARHINT_NONE) {
            range.names[i] = (mx_varname_t) { .kind = kind[0], .name = mx_dump_read_name(r) };
        }
    }
    return range;
}

mx_obj_t mx_dump_read_lit(mx_dump_reader_t *r, uint8_t tag) {
    switch (tag) {
        case MX_DUMP_LIT_NIL: {
            return mx_obj_of_nil();
        }
        case MX_DUMP_LIT_FALSE:
        case MX_DUMP_LIT_TRUE: {
            return mx_obj_of_boolean(tag == MX_DUMP_LIT_TRUE);
        }
        case MX_DUMP_LIT_INT: {
            return mx_obj_of_int(mx_ir_unzigzag(mx_dump_read_uv(r)));
        }
        case MX_DUMP_LIT_FLOAT: {
            const uint8_t *bits = mx_dump_read_bytes(r, 8);
            if (bits != NULL) {
                return mx_obj_of_raw(MX_KIND_FLOAT, (mx_val_t) { .bits = mx_ir_get_u64(bits) });
            } else {
                return mx_obj_of_nil();
            }
        }
        case MX_DUMP_LIT_STRING: {
            mx_dump_text_t *text = mx_dump_read_text(r);
            if (text != NULL) {
                if (mx_obj_is_nil(text->lit)) {
                    text->lit = mx_obj_intern_strn(r->vm, text->ptr, (uint32_t)text->len);
                }
                return text->lit;
            } else {
                r->is_bad = true;
                return mx_obj_of_nil();
            }
        }
        case MX_DUMP_LIT_FUNC: {
            mx_ir_block_t *child = mx_dump_read_func(r);
            if (child != NULL) {
                return mx_obj_of_block(child);
            } else {
                return mx_obj_of_nil();
            }
        }
        case MX_DUMP_LIT_PRIM: {
            uint64_t id = mx_dump_read_uv(r);
            if (id < MX_DUMP_PRIM_COUNT) {
                return mx_obj_of_ffi(mx_dump_prims[id]);
            } else {
                r->is_bad = true;
                return mx_obj_of_nil();
            }
        }
        default: {
            r->is_bad = true;
            return mx_obj_of_nil();
        }
    }
}

mx_ir_arg_t mx_dump_read_arg(mx_dump_reader_t *r, uint32_t nregs) {
    const uint8_t *type = mx_dump_read_bytes(r, 1);
    if (type == NULL) {
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_SPREAD };
    } else if (type[0] == MX_IR_ARG_TYPE_REG) {
        uint64_t reg = mx_dump_read_uv(r);
        r->is_bad = r->is_bad || reg >= nregs;
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = reg };
    } else if (type[0] != MX_IR_ARG_TYPE_LIT) {
        r->is_bad = r->is_bad || type[0] != MX_IR_ARG_TYPE_SPREAD;
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_SPREAD };
    } else {
        const uint8_t *tag = mx_dump_read_bytes(r, 1);
        if (tag == NULL) {
            return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_LIT, .lit = mx_obj_of_nil() };
        } else {
            return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_LIT, .lit = mx_dump_read_lit(r, tag[0]) };
        }
    }
}

bool mx_dump_is_lit(mx_ir_arg_t arg, mx_kind_t kind) {
    return arg.type == MX_IR_ARG_TYPE_LIT && arg.lit.kind == kind;
}

bool mx_dump_is_index(mx_ir_arg_t arg, uint64_t limit) {
    return mx_dump_is_lit(arg, MX_KIND_INT) && mx_obj_get_int(arg.lit) >= 0 && (uint64_t)mx_obj_get_int(arg.lit) < limit;
}

bool mx_dump_args_ok(const mx_ir_arg_t *args, uint32_t nargs, bool can_spread, bool can_prim, bool can_block) {
    for (uint32_t i = 0; i < nargs; i++) {
        if (args[i].type == MX_IR_ARG_TYPE_SPREAD && (!can_spread || i + 1 != nargs)) {
            return false;
        } else if (mx_dump_is_lit(args[i], MX_KIND_FFI) && (!can_prim || i != 0)) {
            return false;
        } else if (mx_dump_is_lit(args[i], MX_KIND_BLOCK) && !can_block) {
            return false;
        }
    }
    return true;
}

bool mx_dump_instr_ok(mx_dump_reader_t *r, mx_ir_instr_opcode_t op, bool has_out, const mx_ir_arg_t *args, uint32_t nargs, bool is_entry) {
    if (!mx_dump_args_ok(args, nargs, false, false, op == MX_IR_INSTR_OPCODE_CLOSURE)) {
        return false;
    } else {
        return mx_dump_instr_shape_ok(r->func, op, has_out, args, nargs, is_entry);
    }
}

bool mx_dump_instr_shape_ok(const mx_ir_func_t *func, mx_ir_instr_opcode_t op, bool has_out, const mx_ir_arg_t *args, uint32_t nargs, bool is_entry) {
    switch (op) {
        case MX_IR_INSTR_OPCODE_MOVE:
        case MX_IR_INSTR_OPCODE_NEG:
        case MX_IR_INSTR_OPCODE_BNOT:
        case MX_IR_INSTR_OPCODE_TABLE_LEN: {
            return has_out && nargs == 1;
        }
        case MX_IR_INSTR_OPCODE_CLOSURE: {
            return has_out && nargs == 1 && mx_dump_is_lit(args[0], MX_KIND_BLOCK);
        }
        case MX_IR_INSTR_OPCODE_TABLE_NEW: {
            return has_out && nargs == 1 && mx_dump_is_index(args[0], UINT64_C(1) << 32);
        }
        case MX_IR_INSTR_OPCODE_TABLE_SET: {
            return !has_out && nargs == 3;
        }
        case MX_IR_INSTR_OPCODE_VARARGS: {
            return has_out && nargs == 0 && func->is_vararg && is_entry;
        }
        case MX_IR_INSTR_OPCODE_UNPACK: {
            return !has_out && nargs == 1 && args[0].type == MX_IR_ARG_TYPE_REG;
        }
        case MX_IR_INSTR_OPCODE_UPVAL_SET: {
            return !has_out && nargs == 2 && mx_dump_is_index(args[0], func->nupvals);
        }
        case MX_IR_INSTR_OPCODE_CLOSE: {
            return !has_out && nargs == 1 && mx_dump_is_index(args[0], (uint64_t)func->nregs + 1);
        }
        case MX_IR_INSTR_OPCODE_KEEP: {
            return !has_out && nargs == 2 && mx_dump_is_index(args[0], (uint64_t)func->nregs + 1) && mx_dump_is_index(args[1], (uint64_t)func->nregs + 1);
        }
        case MX_IR_INSTR_OPCODE_LINE: {
            return !has_out && nargs == 0;
        }
        default: {
            return has_out && nargs == 2;
        }
    }
}

bool mx_dump_prim_ok(const mx_ir_arg_t *args, uint32_t nargs) {
    mx_ffi_t *fn = mx_obj_get_ffi(args[0].lit);
    if (fn == mx_prim_pack || fn == mx_prim_list) {
        return true;
    } else if (fn == mx_prim_table_append) {
        return nargs >= 3 && args[1].type == MX_IR_ARG_TYPE_REG && mx_dump_is_lit(args[2], MX_KIND_INT);
    } else if (nargs > 0 && args[nargs - 1].type == MX_IR_ARG_TYPE_SPREAD) {
        return false;
    } else if (fn == mx_prim_forprep_initial) {
        return nargs == 3;
    } else if (fn == mx_prim_forprep_limit) {
        return nargs == 4;
    } else if (fn == mx_prim_forprep_step || fn == mx_prim_close_call) {
        return nargs == 2;
    } else {
        return nargs == 3 && mx_dump_is_lit(args[2], MX_KIND_STRING);
    }
}

bool mx_dump_is_flow(uint8_t op) {
    return op == MX_IR_BRANCH_OPCODE_FALL || op == MX_IR_BRANCH_OPCODE_JUMP;
}

bool mx_dump_branch_ok(mx_dump_reader_t *r, const mx_ir_branch_t *br, const mx_ir_arg_t *args, uint32_t nargs) {
    if (!mx_dump_args_ok(args, nargs, br->op == MX_IR_BRANCH_OPCODE_CALL || br->op == MX_IR_BRANCH_OPCODE_RETURN, br->op == MX_IR_BRANCH_OPCODE_CALL, false)) {
        return false;
    } else {
        return mx_dump_branch_shape_ok(r->func, br, args, nargs);
    }
}

bool mx_dump_branch_shape_ok(const mx_ir_func_t *func, const mx_ir_branch_t *br, const mx_ir_arg_t *args, uint32_t nargs) {
    switch (br->op) {
        case MX_IR_BRANCH_OPCODE_FALL:
        case MX_IR_BRANCH_OPCODE_JUMP: {
            return br->out.type != MX_IR_ARG_TYPE_REG && nargs == 0 && br->targets[0] != NULL && br->targets[1] == NULL;
        }
        case MX_IR_BRANCH_OPCODE_BOOL:
        case MX_IR_BRANCH_OPCODE_IF_INT: {
            return br->out.type != MX_IR_ARG_TYPE_REG && nargs == 1 && br->targets[0] != NULL && br->targets[1] != NULL;
        }
        case MX_IR_BRANCH_OPCODE_IF_LT:
        case MX_IR_BRANCH_OPCODE_IF_LE:
        case MX_IR_BRANCH_OPCODE_IF_EQ: {
            return br->out.type != MX_IR_ARG_TYPE_REG && nargs == 2 && br->targets[0] != NULL && br->targets[1] != NULL;
        }
        case MX_IR_BRANCH_OPCODE_RETURN: {
            return br->out.type != MX_IR_ARG_TYPE_REG && br->targets[0] == NULL && br->targets[1] == NULL;
        }
        case MX_IR_BRANCH_OPCODE_UPVAL_GET: {
            return br->out.type == MX_IR_ARG_TYPE_REG && nargs == 1 && mx_dump_is_index(args[0], func->nupvals) && br->targets[0] != NULL && br->targets[1] == NULL;
        }
        case MX_IR_BRANCH_OPCODE_TABLE_GET: {
            return br->out.type == MX_IR_ARG_TYPE_REG && nargs == 2 && br->targets[0] != NULL && br->targets[1] == NULL;
        }
        case MX_IR_BRANCH_OPCODE_CALL: {
            bool is_shaped;
            if (br->targets[0] == NULL) {
                is_shaped = br->want == MX_IR_WANT_MULTI && br->out.type != MX_IR_ARG_TYPE_REG;
            } else if (br->want == MX_IR_WANT_MULTI || br->want == 0) {
                is_shaped = br->out.type != MX_IR_ARG_TYPE_REG;
            } else {
                is_shaped = br->out.type == MX_IR_ARG_TYPE_REG && br->out.reg + br->want <= func->nregs;
            }
            return is_shaped && br->targets[1] == NULL && nargs >= 1 && (!mx_dump_is_lit(args[0], MX_KIND_FFI) || mx_dump_prim_ok(args, nargs));
        }
        default: {
            return false;
        }
    }
}

bool mx_dump_is_kept(const mx_ir_func_t *func, uint64_t reg) {
    return func->keeps_varargs && reg == (uint64_t)func->nparams + 1;
}

bool mx_dump_uses_kept(const mx_ir_func_t *func, const mx_ir_arg_t *args, uint32_t from, uint32_t nargs) {
    for (uint32_t i = from; i < nargs; i++) {
        if (args[i].type == MX_IR_ARG_TYPE_REG && mx_dump_is_kept(func, args[i].reg)) {
            return true;
        }
    }
    return false;
}

bool mx_dump_kept_instr_ok(const mx_ir_func_t *func, mx_ir_instr_opcode_t op, const mx_ir_arg_t *out, const mx_ir_arg_t *args, uint32_t nargs, bool is_entry) {
    bool is_written = out->type == MX_IR_ARG_TYPE_REG && mx_dump_is_kept(func, out->reg);
    if (!func->keeps_varargs) {
        return true;
    } else if (is_entry) {
        return op == MX_IR_INSTR_OPCODE_VARARGS && is_written;
    } else if (op == MX_IR_INSTR_OPCODE_UNPACK) {
        return true;
    } else {
        return !is_written && !mx_dump_uses_kept(func, args, 0, nargs);
    }
}

bool mx_dump_kept_branch_ok(const mx_ir_func_t *func, const mx_ir_branch_t *br, const mx_ir_arg_t *args, uint32_t nargs) {
    uint32_t count = 1;
    if (br->op == MX_IR_BRANCH_OPCODE_CALL) {
        count = br->want;
    }
    for (uint32_t i = 0; br->out.type == MX_IR_ARG_TYPE_REG && i < count; i++) {
        if (mx_dump_is_kept(func, br->out.reg + i)) {
            return false;
        }
    }
    return !mx_dump_uses_kept(func, args, br->op == MX_IR_BRANCH_OPCODE_TABLE_GET, nargs);
}

void mx_dump_read_block(mx_dump_reader_t *r, mx_ir_block_t **blocks, uint32_t i) {
    mx_t *vm = r->vm;
    const mx_ir_func_t *func = r->func;
    uint64_t nregs = func->nregs;
    uint64_t nblocks = func->nblocks;
    mx_ir_block_t *block = blocks[i];
    uint64_t ninstrs = mx_dump_read_uv(r);
    r->is_bad = r->is_bad || (i == 0 && ninstrs == 0 && func->keeps_varargs);
    for (uint64_t n = 0; n < ninstrs && !r->is_bad; n++) {
        const uint8_t *op = mx_dump_read_bytes(r, 1);
        mx_location_range_t range = mx_dump_read_range(r);
        uint64_t out = mx_dump_read_uv(r);
        uint64_t nargs = mx_dump_read_uv(r);
        if (r->is_bad || op[0] > MX_IR_INSTR_OPCODE_LINE || out > nregs || nargs > MX_IR_INSTR_MAX_ARGS) {
            r->is_bad = true;
        } else {
            mx_ir_arg_t args[MX_IR_INSTR_MAX_ARGS + 1];
            for (uint32_t a = 0; a < nargs; a++) {
                args[a] = mx_dump_read_arg(r, (uint32_t)nregs);
            }
            args[nargs] = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
            mx_ir_arg_t oarg;
            if (out != 0) {
                oarg = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = out - 1 };
            } else {
                oarg = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
            }
            r->is_bad = r->is_bad || !mx_dump_instr_ok(r, op[0], out != 0, args, (uint32_t)nargs, i == 0 && n == 0) || !mx_dump_kept_instr_ok(func, op[0], &oarg, args, (uint32_t)nargs, i == 0 && n == 0);
            if (!r->is_bad) {
                mx_ir_keep_lits(vm, args);
                mx_ir_instr_t instr = (mx_ir_instr_t) { .op = op[0], .range = range, .out = oarg, .args = args };
                mx_ir_block_emit(vm, block, &instr);
            }
        }
    }
    if (!r->is_bad) {
        const uint8_t *bop = mx_dump_read_bytes(r, 1);
        uint64_t t0 = mx_dump_read_uv(r);
        uint64_t t1 = mx_dump_read_uv(r);
        const uint8_t *has_enc = mx_dump_read_bytes(r, 1);
        if (r->is_bad || bop[0] > MX_IR_BRANCH_OPCODE_IF_INT || t0 > nblocks || t1 > nblocks || (func->is_vararg && (t0 == 1 || t1 == 1))) {
            r->is_bad = true;
        } else {
            mx_ir_block_t *target0;
            if (t0 != 0) {
                target0 = blocks[t0 - 1];
            } else {
                target0 = NULL;
            }
            mx_ir_block_t *target1;
            if (t1 != 0) {
                target1 = blocks[t1 - 1];
            } else {
                target1 = NULL;
            }
            if ((has_enc[0] == 0 && !mx_dump_is_flow(bop[0])) || (mx_dump_is_flow(bop[0]) && (t0 == 0 || t1 != 0))) {
                r->is_bad = true;
            } else if (has_enc[0] == 0) {
                block->branch_op = bop[0];
                block->branch_targets[0] = target0;
                block->branch_targets[1] = target1;
            } else {
                mx_location_range_t range = mx_dump_read_range(r);
                uint64_t out = mx_dump_read_uv(r);
                uint32_t want = (uint32_t)mx_dump_read_uv(r);
                uint64_t nargs = mx_dump_read_uv(r);
                if (r->is_bad || out > nregs || nargs > MX_IR_BRANCH_MAX_ARGS) {
                    r->is_bad = true;
                } else {
                    mx_ir_arg_t oarg;
                    if (out != 0) {
                        oarg = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = out - 1 };
                    } else {
                        oarg = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
                    }
                    mx_ir_arg_t *args = mx_mem_alloc(sizeof(mx_ir_arg_t) * (nargs + 1));
                    for (uint32_t a = 0; a < nargs; a++) {
                        args[a] = mx_dump_read_arg(r, (uint32_t)nregs);
                    }
                    args[nargs] = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
                    mx_ir_branch_t br = (mx_ir_branch_t) {
                        .range = range,
                        .targets = {target0, target1},
                        .args = args,
                        .out = oarg,
                        .want = want,
                        .op = bop[0],
                    };
                    r->is_bad = r->is_bad || !mx_dump_branch_ok(r, &br, args, (uint32_t)nargs) || !mx_dump_kept_branch_ok(func, &br, args, (uint32_t)nargs);
                    if (!r->is_bad) {
                        mx_ir_keep_lits(vm, args);
                        mx_ir_block_set_branch(vm, block, &br);
                    }
                    mx_mem_free(args);
                }
            }
        }
    }
}

mx_ir_block_t *mx_dump_read_func(mx_dump_reader_t *r) {
    mx_t *vm = r->vm;
    const mx_ir_func_t *parent = r->func;
    uint32_t start = (uint32_t)mx_dump_read_uv(r);
    uint32_t stop = (uint32_t)mx_dump_read_uv(r);
    const uint8_t *flags = mx_dump_read_bytes(r, 1);
    uint64_t nregs = mx_dump_read_uv(r);
    uint64_t nparams = mx_dump_read_uv(r);
    uint64_t nupvals = mx_dump_read_uv(r);
    if (r->is_bad || nregs > 0xffff || nparams > nregs || nupvals > 255 || r->depth > 200) {
        r->is_bad = true;
        return NULL;
    } else {
        mx_ir_upval_t *upvals;
        mx_kind_t *seen;
        if (nupvals != 0) {
            upvals = mx_ir_alloc(vm, sizeof(mx_ir_upval_t) * nupvals);
            seen = mx_ir_alloc(vm, sizeof(mx_kind_t) * nupvals);
        } else {
            upvals = NULL;
            seen = NULL;
        }
        for (uint32_t i = 0; i < nupvals; i++) {
            const char *name = mx_dump_read_name(r);
            uint32_t index = (uint32_t)mx_dump_read_uv(r);
            const uint8_t *is_local = mx_dump_read_bytes(r, 1);
            upvals[i] = (mx_ir_upval_t) { .name = name, .index = index, .is_local = is_local != NULL && is_local[0] != 0 };
            seen[i] = MX_KIND_NIL;
            if (parent != NULL && upvals[i].is_local) {
                r->is_bad = r->is_bad || index >= parent->nregs || !parent->has_cells || mx_dump_is_kept(parent, index);
            } else if (parent != NULL) {
                r->is_bad = r->is_bad || index >= parent->nupvals;
            }
        }
        uint64_t nlocals = mx_dump_read_uv(r);
        mx_dump_read_limit(r, nlocals);
        mx_ir_local_t *locals;
        if (!r->is_bad && nlocals != 0) {
            locals = mx_ir_alloc(vm, sizeof(mx_ir_local_t) * nlocals);
        } else {
            locals = NULL;
        }
        for (uint32_t i = 0; i < nlocals && !r->is_bad; i++) {
            const char *name = mx_dump_read_name(r);
            uint64_t reg = mx_dump_read_uv(r);
            uint32_t lstart = (uint32_t)mx_dump_read_uv(r);
            uint32_t lstop = (uint32_t)mx_dump_read_uv(r);
            const uint8_t *lflags = mx_dump_read_bytes(r, 1);
            r->is_bad = r->is_bad || reg >= nregs;
            if (lflags != NULL) {
                locals[i] = (mx_ir_local_t) {
                    .name = name,
                    .reg = (uint32_t)reg,
                    .start = lstart,
                    .stop = lstop,
                    .is_param = (lflags[0] & 1) != 0,
                    .is_pack = (lflags[0] & 2) != 0,
                };
                r->is_bad = r->is_bad || (locals[i].is_pack && (flags[0] & 8) != 0 && reg != nparams + 1);
            }
        }
        uint64_t nblocks = mx_dump_read_uv(r);
        mx_dump_read_limit(r, nblocks);
        if (r->is_bad || nblocks == 0) {
            r->is_bad = true;
            return NULL;
        } else {
            mx_ir_func_t *func = mx_ir_func_new(vm->unit, r->source);
            mx_ir_block_t **blocks = mx_mem_alloc(sizeof(mx_ir_block_t *) * nblocks);
            for (uint32_t i = 0; i < nblocks; i++) {
                blocks[i] = mx_ir_block_new(vm, func);
                if (r->blocks.len == r->blocks.cap) {
                    r->blocks.cap = r->blocks.cap * 2 + 64;
                    r->blocks.ptr = mx_mem_realloc(r->blocks.ptr, sizeof(mx_ir_block_t *) * r->blocks.cap);
                }
                r->blocks.ptr[r->blocks.len] = blocks[i];
                r->blocks.len += 1;
            }
            mx_ir_block_t *head = blocks[0];
            head->is_func = true;
            head->is_main = (flags[0] & 1) != 0;
            *func = (mx_ir_func_t) {
                .head = head,
                .unit = vm->unit,
                .source = r->source,
                .start = start,
                .stop = stop,
                .upval_seen = seen,
                .upvals = upvals,
                .locals = (mx_ir_locals_t) { .ptr = locals, .len = (uint32_t)nlocals },
                .nblocks = (uint32_t)nblocks,
                .nupvals = (uint32_t)nupvals,
                .nregs = (uint32_t)nregs,
                .nparams = (uint32_t)nparams,
                .is_vararg = (flags[0] & 2) != 0,
                .has_cells = (flags[0] & 4) != 0,
                .keeps_varargs = (flags[0] & 8) != 0,
            };
            r->func = func;
            r->depth += 1;
            for (uint32_t i = 0; i < nblocks && !r->is_bad; i++) {
                mx_dump_read_block(r, blocks, i);
            }
            r->depth -= 1;
            r->func = parent;
            mx_mem_free(blocks);
            if (r->is_bad) {
                return NULL;
            } else {
                return head;
            }
        }
    }
}

mx_dump_loaded_t mx_dump_load(mx_t *vm, const char *data, size_t len) {
    const char *error = mx_dump_header_check(data, len);
    if (error != NULL) {
        return (mx_dump_loaded_t) { .entry = NULL, .error = error };
    } else {
        mx_dump_header_t header;
        mx_dump_header_init(&header);
        mx_unit_t *outer = vm->unit;
        vm->unit = mx_unit_new(vm);
        mx_arena_mark_t mark = mx_arena_mark(&vm->arenas.scratch);
        mx_dump_reader_t r = (mx_dump_reader_t) {
            .vm = vm,
            .p = (const uint8_t *)data + header.ends[MX_DUMP_FIELD_COUNT - 1],
            .end = (const uint8_t *)data + len,
        };
        const char *file = mx_dump_read_name(&r);
        uint64_t srclen = mx_dump_read_uv(&r);
        uint64_t nlines = mx_dump_read_uv(&r);
        if (nlines != 0) {
            mx_dump_read_limit(&r, nlines - 1);
        }
        mx_ir_block_t *read;
        if (!r.is_bad && file != NULL && srclen < UINT32_MAX && nlines <= srclen + 1) {
            uint32_t *lines;
            if (nlines != 0) {
                lines = mx_ir_alloc(vm, sizeof(uint32_t) * nlines);
                lines[0] = 0;
            } else {
                lines = NULL;
            }
            for (uint64_t i = 1; i < nlines && !r.is_bad; i++) {
                uint64_t delta = mx_dump_read_uv(&r);
                r.is_bad = r.is_bad || delta == 0 || delta > srclen - lines[i - 1];
                lines[i] = lines[i - 1] + (uint32_t)delta;
            }
            if (!r.is_bad) {
                r.source = mx_source_of_lines(vm, file, lines, (uint32_t)nlines, (uint32_t)srclen);
                read = mx_dump_read_func(&r);
            } else {
                read = NULL;
            }
        } else {
            read = NULL;
        }
        if (read == NULL || r.p != r.end) {
            for (uint32_t i = 0; i < r.blocks.len; i++) {
                r.blocks.ptr[i]->code = NULL;
                r.blocks.ptr[i]->code_len = 0;
            }
            r.blocks.len = 0;
        }
        mx_ir_blocks_seal(vm, &r.blocks, 0);
        mx_arena_release(&vm->arenas.scratch, mark);
        mx_mem_free(r.blocks.ptr);
        mx_dump_texts_free(&r.texts);
        vm->unit = outer;
        if (read != NULL && r.p == r.end) {
            return (mx_dump_loaded_t) { .entry = read, .error = NULL };
        } else if (r.is_truncated) {
            return (mx_dump_loaded_t) { .entry = NULL, .error = "truncated chunk" };
        } else {
            return (mx_dump_loaded_t) { .entry = NULL, .error = "malformed chunk" };
        }
    }
}

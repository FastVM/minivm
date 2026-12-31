
#include "ir.h"
#include "../value/string.h"

void *mx_ir_alloc(mx_t *vm, size_t size) {
    return mx_arena_alloc(&vm->unit->arena, size);
}

void *mx_ir_alloc_bytes(mx_t *vm, size_t size) {
    return mx_arena_alloc_bytes(&vm->unit->arena, size);
}

const char *mx_ir_strdup(mx_t *vm, const char *str) {
    return mx_arena_strdup(&vm->unit->arena, str);
}

void mx_ir_block_init(mx_t *vm, mx_ir_block_t *block, mx_ir_func_t *func) {
    *block = (mx_ir_block_t) {
        .func = func,
        .uses = 1,
        .id = func->nblocks,
    };
    func->nblocks += 1;
    vm->next_block_id += 1;
}

mx_ir_func_t *mx_ir_func_new(mx_unit_t *unit, const mx_source_t *source) {
    mx_ir_func_t *func = mx_arena_alloc(&unit->arena, sizeof(mx_ir_func_t));
    *func = (mx_ir_func_t) { .unit = unit, .source = source };
    return func;
}

uint8_t *mx_ir_put_uv(uint8_t *p, uint64_t v) {
    while (v >= 0x80) {
        p[0] = (uint8_t)(v | 0x80);
        p += 1;
        v >>= 7;
    }
    p[0] = (uint8_t)v;
    return p + 1;
}

uint8_t *mx_ir_put_uv_wide(uint8_t *p, uint64_t v, size_t n) {
    for (size_t i = 0; i + 1 < n; i++) {
        p[i] = (uint8_t)(v | 0x80);
        v >>= 7;
    }
    p[n - 1] = (uint8_t)v;
    return p + n;
}

mx_ir_uv_t mx_ir_get_uv(const uint8_t *p) {
    uint64_t v = 0;
    uint32_t shift = 0;
    while ((p[0] & 0x80) != 0) {
        v |= (uint64_t)(p[0] & 0x7f) << shift;
        shift += 7;
        p += 1;
    }
    return (mx_ir_uv_t) {
        .value = v | ((uint64_t)p[0] << shift),
        .next = p + 1,
    };
}

uint64_t mx_ir_get_u64(const uint8_t *p) {
    uint64_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

int64_t mx_ir_unzigzag(uint64_t v) {
    return (int64_t)(v >> 1) ^ -(int64_t)(v & 1);
}

uint8_t *mx_ir_put_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    return p + 2;
}

uint8_t *mx_ir_put_u64(uint8_t *p, uint64_t v) {
    memcpy(p, &v, sizeof(v));
    return p + sizeof(v);
}

uint64_t mx_ir_zigzag(int64_t v) {
    return ((uint64_t)v << 1) ^ (uint64_t)(v >> 63);
}

uint8_t mx_ir_range_flags(const mx_ir_pos_t *range) {
    return (uint8_t)(((uint32_t)range->names != 0) | ((range->names >> 32 != 0) << 1));
}

uint8_t *mx_ir_range_write(uint8_t *p, const mx_ir_pos_t *range, uint8_t flags) {
    uint32_t start = (uint32_t)range->start;
    uint64_t names = range->names;
    if ((flags & 1) == 0) {
        names >>= 32;
    }
    memcpy(p, &start, sizeof(start));
    memcpy(p + sizeof(start), &names, sizeof(names));
    return (uint8_t *)mx_ir_range_skip(p, flags);
}

mx_ir_range_read_t mx_ir_range_read(const uint8_t *p, uint8_t flags, const mx_ir_func_t *func) {
    uint32_t start;
    memcpy(&start, p, sizeof(start));
    mx_ir_range_read_t got = (mx_ir_range_read_t) {
        .range = (mx_location_range_t) {
            .source = func->source,
            .start = start,
        },
        .next = p + sizeof(start),
    };
    for (uint32_t i = 0; i < 2; i++) {
        if ((flags & (1 << i)) != 0) {
            uint32_t name;
            memcpy(&name, got.next, sizeof(name));
            got.range.names[i] = (mx_varname_t) {
                .name = (const char *)(uintptr_t)func->unit->words[name >> MX_IR_NAME_KIND_BITS],
                .kind = name & MX_IR_NAME_KIND_MASK,
            };
            got.next += sizeof(name);
        }
    }
    return got;
}

const uint8_t *mx_ir_arg_read(mx_ir_arg_t *out, const uint8_t *p, const uint64_t *words) {
    switch (p[0]) {
        case MX_IR_ENC_WORD: {
            mx_ir_uv_t got = mx_ir_get_uv(p + 1);
            *out = mx_ir_arg_of(mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = words[got.value] }));
            return got.next;
        }
        case MX_IR_ENC_INT: {
            mx_ir_uv_t got = mx_ir_get_uv(p + 1);
            *out = mx_ir_arg_of(mx_obj_of_int(mx_ir_unzigzag(got.value)));
            return got.next;
        }
        case MX_IR_ARG_TYPE_REG: {
            mx_ir_uv_t got = mx_ir_get_uv(p + 1);
            *out = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = got.value };
            return got.next;
        }
        case MX_IR_ARG_TYPE_LIT: {
            *out = mx_ir_arg_of(mx_obj_of_raw(mx_ir_get_u16(p + 1), (mx_val_t) { .bits = mx_ir_get_u64(p + 3) }));
            return p + 11;
        }
        default: {
            *out = (mx_ir_arg_t) { .head = (uint64_t)p[0] << 16 };
            return p + 1;
        }
    }
}

uint8_t *mx_ir_arg_write(uint8_t *p, mx_ir_arg_t arg) {
    if (arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(arg.lit)) {
        p[0] = MX_IR_ENC_INT;
        return mx_ir_put_uv(p + 1, mx_ir_zigzag(mx_obj_get_int(arg.lit)));
    } else if (arg.type == MX_IR_ARG_TYPE_LIT && arg.word != 0) {
        p[0] = MX_IR_ENC_WORD;
        return mx_ir_put_uv(p + 1, arg.word);
    }
    p[0] = arg.type;
    switch (arg.type) {
        case MX_IR_ARG_TYPE_REG: {
            return mx_ir_put_uv(p + 1, arg.reg);
        }
        case MX_IR_ARG_TYPE_LIT: {
            return mx_ir_put_u64(mx_ir_put_u16(p + 1, arg.lit.kind), arg.lit.val.bits);
        }
        default: {
            return p + 1;
        }
    }
}

void mx_ir_block_grow_slow(mx_t *vm, mx_ir_block_t *block, size_t need) {
    uint8_t log2 = MX_IR_BLOCK_FIRST_LOG2;
    while ((size_t)1 << log2 < need) {
        log2 += 1;
    }
    if (!mx_arena_extend(&vm->arenas.scratch, block->code, (size_t)1 << block->cap_log2, (size_t)1 << log2)) {
        uint8_t *code = mx_arena_alloc_bytes(&vm->arenas.scratch, (size_t)1 << log2);
        if (block->code != NULL) {
            memcpy(code, block->code, block->code_len + block->branch_len);
        }
        block->code = code;
    }
    block->cap_log2 = log2;
}

uint32_t mx_ir_block_emit(mx_t *vm, mx_ir_block_t *block, const mx_ir_instr_t *instr) {
    if (instr->op == MX_IR_INSTR_OPCODE_KEEP) {
        mx_ir_live_use_range(&block->uses, &block->kills, (uint32_t)mx_obj_get_int(instr->args[0].lit), (uint32_t)mx_obj_get_int(instr->args[1].lit), 64);
    } else if (instr->op == MX_IR_INSTR_OPCODE_CLOSURE) {
        const mx_ir_func_t *child = mx_obj_get_block(instr->args[0].lit)->func;
        for (uint32_t i = 0; i < child->nupvals; i++) {
            if (child->upvals[i].is_local) {
                mx_ir_block_use(block, child->upvals[i].index);
            }
        }
    }
    uint8_t flags = mx_ir_range_flags(&instr->range);
    bool has_out = instr->out.type == MX_IR_ARG_TYPE_REG;
    bool is_hint = instr->op == MX_IR_INSTR_OPCODE_TABLE_NEW;
    if (instr->op == MX_IR_INSTR_OPCODE_UPVAL_SET) {
        block->func->has_upval_set = true;
    }
    mx_ir_block_grow(vm, block, block->code_len + 4 + MX_IR_RANGE_MAX + MX_IR_ARG_MAX * (size_t)MX_IR_INSTR_MAX_ARGS);
    uint32_t at = block->code_len;
    uint8_t *head = &block->code[at];
    uint8_t *range_end = mx_ir_range_write(head + 2, &instr->range, flags);
    uint8_t *p;
    if (has_out) {
        p = mx_ir_put_u16(range_end, (uint16_t)instr->out.reg);
    } else {
        p = range_end;
    }
    uint32_t nargs = 0;
    while (instr->args != NULL && instr->args[nargs].type != MX_IR_ARG_TYPE_NONE) {
        if (is_hint) {
            p[0] = MX_IR_ENC_INT;
            p = mx_ir_put_uv_wide(p + 1, mx_ir_zigzag(mx_obj_get_int(instr->args[nargs].lit)), MX_IR_TABLE_HINT_BYTES);
        } else {
            p = mx_ir_block_put_arg(vm, block, p, &instr->args[nargs]);
        }
        nargs += 1;
    }
    head[0] = instr->op;
    head[1] = (uint8_t)(nargs | (flags << 3) | (has_out << 7));
    if (has_out) {
        mx_ir_block_kill(block, instr->out.reg);
    }
    block->code_len += (uint32_t)(p - head);
    return at;
}

uint8_t *mx_ir_block_operands(mx_ir_block_t *block, uint32_t at) {
    uint8_t *head = &block->code[at];
    return (uint8_t *)mx_ir_range_skip(head + 2, (uint8_t)((head[1] >> 3) & 3));
}

void mx_ir_block_patch_hint(mx_ir_block_t *block, uint32_t at, uint64_t hint) {
    uint8_t *operands = mx_ir_block_operands(block, at);
    uint8_t *arg;
    if ((block->code[at + 1] & 0x80) != 0) {
        arg = operands + 2;
    } else {
        arg = operands;
    }
    mx_ir_put_uv_wide(arg + 1, mx_ir_zigzag((int64_t)hint), MX_IR_TABLE_HINT_BYTES);
}

void mx_ir_block_retarget(mx_ir_block_t *block, uint32_t at, uint32_t reg, uint64_t kills) {
    block->kills = kills;
    mx_ir_block_kill(block, reg);
    mx_ir_put_u16(mx_ir_block_operands(block, at), (uint16_t)reg);
}

void mx_ir_block_set_branch(mx_t *vm, mx_ir_block_t *block, const mx_ir_branch_t *branch) {
    block->branch_op = branch->op;
    block->links[0] = mx_ir_block_link(branch->targets[0]);
    block->links[1] = mx_ir_block_link(branch->targets[1]);
    uint32_t nargs = 0;
    while (branch->args != NULL && branch->args[nargs].type != MX_IR_ARG_TYPE_NONE) {
        nargs += 1;
    }
    uint8_t flags = mx_ir_range_flags(&branch->range);
    bool has_out = branch->out.type == MX_IR_ARG_TYPE_REG;
    bool has_want = branch->want != 0;
    mx_ir_block_grow(vm, block, block->code_len + 1 + MX_IR_RANGE_MAX + 3 * MX_IR_UV_MAX + MX_IR_ARG_MAX * (size_t)nargs);
    uint8_t *head = block->code + block->code_len;
    head[0] = (uint8_t)(flags | (has_out << 2) | (has_want << 3));
    uint8_t *range_end = mx_ir_range_write(head + 1, &branch->range, flags);
    uint8_t *out_end;
    if (has_out) {
        out_end = mx_ir_put_uv(range_end, branch->out.reg);
    } else {
        out_end = range_end;
    }
    uint8_t *want_end;
    if (has_want) {
        want_end = mx_ir_put_uv(out_end, branch->want);
    } else {
        want_end = out_end;
    }
    uint8_t *p = mx_ir_put_uv(want_end, nargs);
    for (uint32_t i = 0; i < nargs; i++) {
        p = mx_ir_block_put_arg(vm, block, p, &branch->args[i]);
    }
    uint64_t stop = branch->out.reg + 1;
    if (branch->op == MX_IR_BRANCH_OPCODE_CALL) {
        stop = branch->out.reg + branch->want;
    } else if (branch->op == MX_IR_BRANCH_OPCODE_RETURN) {
        mx_ir_live_use_range(&block->uses, &block->kills, 1, branch->want, 64);
    }
    for (uint64_t r = branch->out.reg; has_out && r < stop && r < 64; r++) {
        mx_ir_block_kill(block, r);
    }
    uint32_t size = (uint32_t)(p - head);
    vm->arenas.ir.branches += size;
    block->branch_len = (uint16_t)size;
    mx_arena_extend(&vm->arenas.scratch, block->code, (size_t)1 << block->cap_log2, (size_t)block->code_len + size);
}

mx_ir_term_t mx_ir_block_branch(const mx_ir_block_t *block) {
    if (block->branch_len == 0) {
        return (mx_ir_term_t) {
            .op = block->branch_op,
            .targets = {mx_ir_block_target(block, 0), mx_ir_block_target(block, 1)},
            .out = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE },
        };
    }
    const uint8_t *head = block->code + block->code_len;
    uint8_t meta = head[0];
    const uint8_t *range_end = mx_ir_range_skip(head + 1, meta & 3);
    mx_ir_arg_t out;
    const uint8_t *out_end;
    if ((meta & 4) != 0) {
        mx_ir_uv_t reg = mx_ir_get_uv(range_end);
        out = (mx_ir_arg_t) {
            .type = MX_IR_ARG_TYPE_REG,
            .reg = reg.value,
        };
        out_end = reg.next;
    } else {
        out = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
        out_end = range_end;
    }
    uint32_t want;
    const uint8_t *want_end;
    if ((meta & 8) != 0) {
        mx_ir_uv_t got = mx_ir_get_uv(out_end);
        want = (uint32_t)got.value;
        want_end = got.next;
    } else {
        want = 0;
        want_end = out_end;
    }
    mx_ir_uv_t count = mx_ir_get_uv(want_end);
    return (mx_ir_term_t) {
        .op = block->branch_op,
        .targets = {mx_ir_block_target(block, 0), mx_ir_block_target(block, 1)},
        .out = out,
        .want = want,
        .arg_count = (uint16_t)count.value,
        .args_enc = count.next,
        .words = block->func->unit->words,
    };
}

const uint8_t *mx_ir_block_branch_args(const mx_ir_block_t *block) {
    const uint8_t *head = block->code + block->code_len;
    const uint8_t *at = mx_ir_range_skip(head + 1, head[0] & 3);
    if ((head[0] & 4) != 0) {
        at = mx_ir_get_uv(at).next;
    }
    if ((head[0] & 8) != 0) {
        at = mx_ir_get_uv(at).next;
    }
    return mx_ir_get_uv(at).next;
}

mx_location_range_t mx_ir_block_range(const mx_ir_block_t *block, uint32_t at) {
    if (at < block->code_len) {
        const uint8_t *head = &block->code[at];
        return mx_ir_range_read(head + 2, (uint8_t)((head[1] >> 3) & 3), block->func).range;
    } else if (block->branch_len != 0) {
        const uint8_t *head = block->code + block->code_len;
        return mx_ir_range_read(head + 1, head[0] & 3, block->func).range;
    } else {
        return (mx_location_range_t) { .source = block->func->source };
    }
}

void mx_ir_branch_args(const mx_ir_term_t *br, mx_ir_branch_args_t *out) {
    out->n = br->arg_count;
    const uint8_t *p = br->args_enc;
    for (uint16_t i = 0; i < br->arg_count; i++) {
        p = mx_ir_arg_take(&out->args[i], p, br->words);
    }
    out->args[br->arg_count] = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
}

uint8_t *mx_ir_block_sealed(mx_t *vm, const mx_ir_block_t *block) {
    size_t size = (size_t)block->code_len + block->branch_len;
    if (size == 0) {
        return NULL;
    } else {
        uint8_t *code = mx_ir_alloc_bytes(vm, size);
        vm->arenas.ir.sealed += block->code_len;
        memcpy(code, block->code, size);
        return code;
    }
}

void mx_ir_blocks_seal(mx_t *vm, mx_ir_blocks_t *blocks, uint32_t from) {
    for (uint32_t i = from; i < blocks->len; i++) {
        blocks->ptr[i]->code = mx_ir_block_sealed(vm, blocks->ptr[i]);
    }
    blocks->len = from;
}

void mx_ir_blocks_place(mx_t *vm, mx_ir_blocks_t *blocks, uint32_t from, mx_ir_func_t *func) {
    mx_ir_block_t *placed = mx_ir_alloc(vm, sizeof(mx_ir_block_t) * func->nblocks);
    size_t total = 0;
    for (uint32_t i = 0; i < func->nblocks; i++) {
        placed[i] = *blocks->ptr[from + i];
        total += (size_t)placed[i].code_len + placed[i].branch_len;
        vm->arenas.ir.sealed += placed[i].code_len;
    }
    uint8_t *to = mx_ir_alloc_bytes(vm, total);
    const uint8_t *run = NULL;
    size_t len = 0;
    for (uint32_t i = 0; i < func->nblocks; i++) {
        const uint8_t *code = placed[i].code;
        size_t size = (size_t)placed[i].code_len + placed[i].branch_len;
        if (len == 0) {
            run = code;
        } else if (size != 0 && code != run + len) {
            memcpy(to, run, len);
            to += len;
            run = code;
            len = 0;
        }
        placed[i].code = to + len;
        len += size;
    }
    if (len != 0) {
        memcpy(to, run, len);
    }
    blocks->len = from;
    func->head = placed;
}

void mx_ir_live_use_arg(uint64_t *uevar, const uint64_t *kill, mx_ir_arg_t arg, uint32_t nregs) {
    if (arg.type == MX_IR_ARG_TYPE_REG && arg.reg < nregs && !mx_ir_live_test(kill, (uint32_t)arg.reg)) {
        mx_ir_live_set(uevar, (uint32_t)arg.reg);
    }
}

const uint8_t *mx_ir_live_arg(uint64_t *uevar, const uint64_t *kill, const uint8_t *p, uint32_t nregs) {
    if (p[0] == MX_IR_ARG_TYPE_REG && p[1] < 0x80) {
        uint32_t reg = p[1];
        if (reg < nregs) {
            uevar[reg >> 6] |= (UINT64_C(1) << (reg & 63)) & ~kill[reg >> 6];
        }
        return p + 2;
    } else if (p[0] == MX_IR_ARG_TYPE_REG) {
        mx_ir_uv_t got = mx_ir_get_uv(p + 1);
        if (got.value < nregs && !mx_ir_live_test(kill, (uint32_t)got.value)) {
            mx_ir_live_set(uevar, (uint32_t)got.value);
        }
        return got.next;
    } else if (p[0] == MX_IR_ENC_INT || p[0] == MX_IR_ENC_WORD) {
        return mx_ir_uv_skip(p + 1);
    } else if (p[0] == MX_IR_ARG_TYPE_LIT) {
        return p + 11;
    } else {
        return p + 1;
    }
}

void mx_ir_live_use_range(uint64_t *uevar, const uint64_t *kill, uint32_t from, uint32_t to, uint32_t nregs) {
    if (to > nregs) {
        to = nregs;
    }
    while (from < to) {
        uint32_t w = from >> 6;
        uint64_t bits = UINT64_MAX << (from & 63);
        if (to < (w + 1) * 64) {
            bits &= (UINT64_C(1) << (to & 63)) - 1;
        }
        uevar[w] |= bits & ~kill[w];
        from = (w + 1) * 64;
    }
}

void mx_ir_live_local(mx_ir_block_t *block, uint64_t *uevar, uint64_t *kill, uint32_t nregs) {
    if (nregs != 0) {
        mx_ir_live_set(uevar, 0);
    }
    const uint8_t *p = block->code;
    const uint8_t *end = block->code + block->code_len;
    while (p < end) {
        uint8_t op = p[0];
        uint8_t meta = p[1];
        if (op == MX_IR_INSTR_OPCODE_KEEP) {
            mx_ir_uv_t from = mx_ir_get_uv(mx_ir_range_skip(p + 2, (uint8_t)((meta >> 3) & 3)) + 1);
            mx_ir_uv_t to = mx_ir_get_uv(from.next + 1);
            mx_ir_live_use_range(uevar, kill, (uint32_t)mx_ir_unzigzag(from.value), (uint32_t)mx_ir_unzigzag(to.value), nregs);
            p = to.next;
        } else if (op == MX_IR_INSTR_OPCODE_CLOSURE) {
            mx_ir_cursor_t cur;
            cur.off = (uint32_t)(p - block->code);
            mx_ir_op_t in = mx_ir_block_next(block, block->code_len, &cur).instr;
            const mx_ir_func_t *child = mx_obj_get_block(in.args[0].lit)->func;
            for (uint32_t i = 0; i < child->nupvals; i++) {
                if (child->upvals[i].is_local) {
                    mx_ir_live_use_arg(uevar, kill, (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = child->upvals[i].index }, nregs);
                }
            }
            if (in.out.type == MX_IR_ARG_TYPE_REG && in.out.reg < nregs) {
                mx_ir_live_set(kill, (uint32_t)in.out.reg);
            }
            p = block->code + cur.off;
        } else {
            const uint8_t *range_end = mx_ir_range_skip(p + 2, (uint8_t)((meta >> 3) & 3));
            uint32_t out;
            const uint8_t *q;
            if ((meta & 0x80) != 0) {
                out = mx_ir_get_u16(range_end);
                q = range_end + 2;
            } else {
                out = UINT32_MAX;
                q = range_end;
            }
            uint32_t nargs = meta & 7;
            for (uint32_t i = 0; i < nargs; i++) {
                q = mx_ir_live_arg(uevar, kill, q, nregs);
            }
            if (out < nregs) {
                mx_ir_live_set(kill, out);
            }
            p = q;
        }
    }
    if (block->branch_op != MX_IR_BRANCH_OPCODE_FALL && block->branch_len != 0) {
        mx_ir_uv_t out = (mx_ir_uv_t) { .value = nregs, .next = mx_ir_range_skip(end + 1, end[0] & 3) };
        if ((end[0] & 4) != 0) {
            out = mx_ir_get_uv(out.next);
        }
        mx_ir_uv_t want = (mx_ir_uv_t) { .next = out.next };
        if ((end[0] & 8) != 0) {
            want = mx_ir_get_uv(out.next);
        }
        mx_ir_uv_t count = mx_ir_get_uv(want.next);
        const uint8_t *q = count.next;
        for (uint64_t i = 0; i < count.value; i++) {
            q = mx_ir_live_arg(uevar, kill, q, nregs);
        }
        uint64_t stop = out.value + 1;
        if (block->branch_op == MX_IR_BRANCH_OPCODE_CALL) {
            stop = out.value + (uint32_t)want.value;
        } else if (block->branch_op == MX_IR_BRANCH_OPCODE_RETURN) {
            mx_ir_live_use_range(uevar, kill, 1, (uint32_t)want.value, nregs);
        }
        for (uint64_t r = out.value; r < stop && r < nregs; r++) {
            mx_ir_live_set(kill, (uint32_t)r);
        }
    }
}

void mx_ir_liveness(mx_t *vm, mx_ir_block_t *entry) {
    mx_ir_func_t *func = entry->func;
    uint32_t nlooped = 0;
    for (uint32_t i = 0; i < func->nblocks; i++) {
        for (uint32_t t = 0; t < 2; t++) {
            mx_ir_block_t *target = mx_ir_block_target(&func->head[i], t);
            if (target != NULL && target->id <= i) {
                target->is_head = true;
                nlooped = i + 1;
            }
        }
    }
    if (mx_ir_live_words(func) == 1) {
        mx_ir_live_flow(func, nlooped);
    } else {
        mx_ir_live_flow_wide(vm, func);
    }
    for (uint32_t i = 0; i < func->nblocks; i++) {
        func->head[i].versions = 0;
    }
    func->has_live = true;
}

void mx_ir_live_flow(mx_ir_func_t *func, uint32_t nlooped) {
    bool is_stale = true;
    uint32_t from = func->nblocks;
    while (is_stale) {
        is_stale = false;
        for (uint32_t i = from; i > 0; i--) {
            mx_ir_block_t *b = &func->head[i - 1];
            uint64_t out = 0;
            if (b->links[0] != 0) {
                out = func->head[b->links[0] - 1].live;
            }
            if (b->links[1] != 0) {
                out |= func->head[b->links[1] - 1].live;
            }
            uint64_t next = b->live | (out & ~b->kills);
            if (next != b->live) {
                is_stale = is_stale || b->is_head;
                b->live = next;
            }
        }
        from = nlooped;
    }
}

void mx_ir_live_flow_wide(mx_t *vm, mx_ir_func_t *func) {
    mx_arena_mark_t mark = mx_arena_mark(&vm->arenas.scratch);
    size_t words = mx_ir_live_words(func);
    uint32_t nblocks = func->nblocks;
    func->live = mx_arena_alloc(&func->unit->arena, sizeof(uint64_t) * words * func->nblocks);
    memset(func->live, 0, sizeof(uint64_t) * words * func->nblocks);
    uint64_t *uevar = mx_arena_alloc(&vm->arenas.scratch, sizeof(uint64_t) * words * nblocks * 2);
    memset(uevar, 0, sizeof(uint64_t) * words * nblocks * 2);
    uint64_t *kill = uevar + words * nblocks;
    for (uint32_t i = 0; i < nblocks; i++) {
        mx_ir_live_local(&func->head[i], &uevar[i * words], &kill[i * words], func->nregs);
    }
    bool is_stale = true;
    while (is_stale) {
        is_stale = false;
        for (uint32_t i = nblocks; i > 0; i--) {
            const mx_ir_block_t *b = &func->head[i - 1];
            uint64_t *live = func->live + words * b->id;
            const uint64_t *ue = &uevar[(i - 1) * words];
            const uint64_t *kl = &kill[(i - 1) * words];
            for (size_t w = 0; w < words; w++) {
                uint64_t out = 0;
                for (uint32_t t = 0; t < 2; t++) {
                    if (b->links[t] != 0) {
                        out |= func->live[words * (b->links[t] - 1) + w];
                    }
                }
                uint64_t next = ue[w] | (out & ~kl[w]);
                if (next != live[w]) {
                    live[w] = next;
                    is_stale = is_stale || b->is_head;
                }
            }
        }
    }
    mx_arena_release(&vm->arenas.scratch, mark);
}

const char *const mx_ir_branch_names[] = {
    [MX_IR_BRANCH_OPCODE_FALL] = "fall",
    [MX_IR_BRANCH_OPCODE_JUMP] = "jump",
    [MX_IR_BRANCH_OPCODE_BOOL] = "bool",
    [MX_IR_BRANCH_OPCODE_IF_LT] = "lt",
    [MX_IR_BRANCH_OPCODE_IF_LE] = "le",
    [MX_IR_BRANCH_OPCODE_IF_EQ] = "eq",
    [MX_IR_BRANCH_OPCODE_RETURN] = "return",
    [MX_IR_BRANCH_OPCODE_UPVAL_GET] = "upget",
    [MX_IR_BRANCH_OPCODE_TABLE_GET] = "get",
    [MX_IR_BRANCH_OPCODE_CALL] = "call",
    [MX_IR_BRANCH_OPCODE_IF_INT] = "int",
};

const char *const mx_ir_instr_names[] = {
    [MX_IR_INSTR_OPCODE_MOVE] = "move",
    [MX_IR_INSTR_OPCODE_ADD] = "add",
    [MX_IR_INSTR_OPCODE_SUB] = "sub",
    [MX_IR_INSTR_OPCODE_MUL] = "mul",
    [MX_IR_INSTR_OPCODE_DIV] = "div",
    [MX_IR_INSTR_OPCODE_IDIV] = "idiv",
    [MX_IR_INSTR_OPCODE_MOD] = "mod",
    [MX_IR_INSTR_OPCODE_POW] = "pow",
    [MX_IR_INSTR_OPCODE_CONCAT] = "concat",
    [MX_IR_INSTR_OPCODE_BAND] = "band",
    [MX_IR_INSTR_OPCODE_BOR] = "bor",
    [MX_IR_INSTR_OPCODE_BXOR] = "bxor",
    [MX_IR_INSTR_OPCODE_SHL] = "shl",
    [MX_IR_INSTR_OPCODE_SHR] = "shr",
    [MX_IR_INSTR_OPCODE_NEG] = "neg",
    [MX_IR_INSTR_OPCODE_BNOT] = "bnot",
    [MX_IR_INSTR_OPCODE_TABLE_LEN] = "len",
    [MX_IR_INSTR_OPCODE_TABLE_NEW] = "new",
    [MX_IR_INSTR_OPCODE_TABLE_SET] = "set",
    [MX_IR_INSTR_OPCODE_CLOSURE] = "closure",
    [MX_IR_INSTR_OPCODE_VARARGS] = "varargs",
    [MX_IR_INSTR_OPCODE_UNPACK] = "unpack",
    [MX_IR_INSTR_OPCODE_UPVAL_SET] = "upset",
    [MX_IR_INSTR_OPCODE_CLOSE] = "close",
    [MX_IR_INSTR_OPCODE_KEEP] = "keep",
    [MX_IR_INSTR_OPCODE_LINE] = "line",
};

void mx_ir_format_arg(mx_str_t *out, mx_ir_arg_t val) {
    switch (val.type) {
        case MX_IR_ARG_TYPE_LIT: {
            mx_str_print_lit(out, val.lit);
            break;
        }
        case MX_IR_ARG_TYPE_REG: {
            mx_str_format(out, "%%%zu", (size_t)val.reg);
            break;
        }
        case MX_IR_ARG_TYPE_SPREAD: {
            mx_str_format(out, "...");
            break;
        }
        default: {
            break;
        }
    }
}

void mx_ir_format_branch(mx_str_t *out, mx_ir_term_t val) {
    if (val.out.type != MX_IR_ARG_TYPE_NONE) {
        mx_ir_format_arg(out, val.out);
        mx_str_format(out, " <- ");
    }
    mx_str_format(out, "%s", mx_ir_branch_names[val.op]);
    mx_ir_branch_args_t decoded;
    mx_ir_branch_args(&val, &decoded);
    for (uint16_t i = 0; i < decoded.n; i++) {
        mx_str_format(out, " ");
        mx_ir_format_arg(out, decoded.args[i]);
    }
    if (val.op == MX_IR_BRANCH_OPCODE_CALL) {
        mx_str_format(out, " want %d", (int32_t)val.want);
    }
    for (uint32_t i = 0; i < 2; i++) {
        if (val.targets[i] != NULL) {
            mx_str_format(out, " .%zu", (size_t)val.targets[i]->id);
        }
    }
}

void mx_ir_format_instr(mx_str_t *out, mx_ir_op_t val) {
    if (val.out.type != MX_IR_ARG_TYPE_NONE) {
        mx_ir_format_arg(out, val.out);
        mx_str_format(out, " <- ");
    }
    mx_str_format(out, "%s", mx_ir_instr_names[val.op]);
    for (size_t i = 0; val.args[i].type != MX_IR_ARG_TYPE_NONE; i++) {
        mx_str_format(out, " ");
        mx_ir_format_arg(out, val.args[i]);
    }
}

void mx_ir_format_block(mx_str_t *out, mx_ir_block_t *val) {
    mx_str_format(out, ".%zu:\n", (size_t)val->id);
    mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
    mx_ir_step_t step = mx_ir_block_next(val, val->code_len, &cur);
    while (step.is_valid) {
        mx_str_format(out, "    ");
        mx_ir_format_instr(out, step.instr);
        mx_str_format(out, "\n");
        step = mx_ir_block_next(val, val->code_len, &cur);
    }
    mx_str_format(out, "    ");
    mx_ir_format_branch(out, mx_ir_block_branch(val));
    mx_str_format(out, "\n");
}

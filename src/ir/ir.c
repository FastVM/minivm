
#include "ir.h"
#include "../value/string.h"

void *mx_ir_alloc(mx_t *vm, size_t size) {
    return mx_arena_alloc(&vm->unit->ir, size);
}

void *mx_ir_alloc_bytes(mx_t *vm, size_t size) {
    return mx_arena_alloc_bytes(&vm->unit->ir, size);
}

const char *mx_ir_strdup(mx_t *vm, const char *str) {
    return mx_arena_strdup(&vm->unit->ir, str);
}

mx_ir_block_t *mx_ir_block_new(mx_t *vm, mx_ir_func_t *func) {
    mx_ir_block_t *block = mx_arena_alloc(&func->unit->ir, sizeof(mx_ir_block_t));
    *block = (mx_ir_block_t) {
        .func = func,
        .uses = 1,
        .id = func->nblocks,
    };
    func->nblocks += 1;
    vm->next_block_id += 1;
    return block;
}

mx_ir_func_t *mx_ir_func_new(mx_unit_t *unit, const mx_source_t *source) {
    mx_ir_func_t *func = mx_arena_alloc(&unit->ir, sizeof(mx_ir_func_t));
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

uint8_t mx_ir_range_flags(const mx_location_range_t *range) {
    uint8_t flags = 0;
    for (uint32_t i = 0; i < 2; i++) {
        if (range->names[i].kind != MX_VARHINT_NONE) {
            flags |= (uint8_t)(1 << i);
        }
    }
    return flags;
}

uint8_t *mx_ir_range_write(uint8_t *p, const mx_location_range_t *range, uint8_t flags) {
    uint8_t *at = mx_ir_put_uv(p, range->start);
    for (uint32_t i = 0; i < 2; i++) {
        if ((flags & (1 << i)) != 0) {
            at[0] = range->names[i].kind;
            at = mx_ir_put_u64(at + 1, (uint64_t)(uintptr_t)range->names[i].name);
        }
    }
    return at;
}

mx_ir_range_read_t mx_ir_range_read(const uint8_t *p, uint8_t flags, const mx_source_t *source) {
    mx_ir_uv_t start = mx_ir_get_uv(p);
    mx_ir_range_read_t got = (mx_ir_range_read_t) {
        .range = (mx_location_range_t) {
            .source = source,
            .start = (uint32_t)start.value,
        },
        .next = start.next,
    };
    for (uint32_t i = 0; i < 2; i++) {
        if ((flags & (1 << i)) != 0) {
            got.range.names[i] = (mx_varname_t) {
                .name = (const char *)(uintptr_t)mx_ir_get_u64(got.next + 1),
                .kind = got.next[0],
            };
            got.next += 1 + 8;
        }
    }
    return got;
}

mx_ir_arg_read_t mx_ir_arg_read(const uint8_t *p) {
    switch (p[0]) {
        case MX_IR_ENC_INT: {
            mx_ir_uv_t got = mx_ir_get_uv(p + 1);
            return (mx_ir_arg_read_t) {
                .next = got.next,
                .arg = (mx_ir_arg_t) {
                    .type = MX_IR_ARG_TYPE_LIT,
                    .lit = mx_obj_of_int(mx_ir_unzigzag(got.value)),
                },
            };
        }
        case MX_IR_ARG_TYPE_REG: {
            mx_ir_uv_t got = mx_ir_get_uv(p + 1);
            return (mx_ir_arg_read_t) {
                .next = got.next,
                .arg = (mx_ir_arg_t) {
                    .type = MX_IR_ARG_TYPE_REG,
                    .reg = got.value,
                },
            };
        }
        case MX_IR_ARG_TYPE_LIT: {
            return (mx_ir_arg_read_t) {
                .next = p + 11,
                .arg = (mx_ir_arg_t) {
                    .type = MX_IR_ARG_TYPE_LIT,
                    .lit = (mx_obj_t) {
                        .kind = mx_ir_get_u16(p + 1),
                        .val = (mx_val_t) {
                            .bits = mx_ir_get_u64(p + 3),
                        },
                    },
                },
            };
        }
        default: {
            return (mx_ir_arg_read_t) {
                .next = p + 1,
                .arg = (mx_ir_arg_t) {
                    .type = p[0],
                },
            };
        }
    }
}

uint8_t *mx_ir_arg_write(uint8_t *p, mx_ir_arg_t arg) {
    if (arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(arg.lit)) {
        p[0] = MX_IR_ENC_INT;
        return mx_ir_put_uv(p + 1, mx_ir_zigzag(mx_obj_get_int(arg.lit)));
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
    uint8_t log2 = 6;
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
    block->branch_targets[0] = branch->targets[0];
    block->branch_targets[1] = branch->targets[1];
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
    }
    for (uint64_t r = branch->out.reg; has_out && r < stop && r < 64; r++) {
        mx_ir_block_kill(block, r);
    }
    uint32_t size = (uint32_t)(p - head);
    vm->arenas.ir.branches += size;
    block->branch_len = size;
}

mx_ir_term_t mx_ir_block_branch(const mx_ir_block_t *block) {
    if (block->branch_len == 0) {
        return (mx_ir_term_t) {
            .op = block->branch_op,
            .targets = {block->branch_targets[0], block->branch_targets[1]},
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
        .targets = {block->branch_targets[0], block->branch_targets[1]},
        .out = out,
        .want = want,
        .arg_count = (uint16_t)count.value,
        .args_enc = count.next,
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
        return mx_ir_range_read(head + 2, (uint8_t)((head[1] >> 3) & 3), block->func->source).range;
    } else if (block->branch_len != 0) {
        const uint8_t *head = block->code + block->code_len;
        return mx_ir_range_read(head + 1, head[0] & 3, block->func->source).range;
    } else {
        return (mx_location_range_t) { .source = block->func->source };
    }
}

void mx_ir_branch_args(const mx_ir_term_t *br, mx_ir_branch_args_t *out) {
    out->n = br->arg_count;
    const uint8_t *p = br->args_enc;
    for (uint16_t i = 0; i < br->arg_count; i++) {
        p = mx_ir_arg_take(&out->args[i], p);
    }
    out->args[br->arg_count] = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
}

void mx_ir_blocks_seal(mx_t *vm, mx_ir_blocks_t *blocks, uint32_t from) {
    for (uint32_t i = from; i < blocks->len; i++) {
        mx_ir_block_t *block = blocks->ptr[i];
        uint8_t *code = block->code;
        uint32_t size = block->code_len + block->branch_len;
        if (size != 0) {
            block->code = mx_ir_alloc_bytes(vm, size);
            vm->arenas.ir.sealed += block->code_len;
            memcpy(block->code, code, size);
        } else {
            block->code = NULL;
        }
    }
    blocks->len = from;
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
    } else if (p[0] == MX_IR_ENC_INT) {
        const uint8_t *at = p + 1;
        while ((at[0] & 0x80) != 0) {
            at += 1;
        }
        return at + 1;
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
        }
        for (uint64_t r = out.value; r < stop && r < nregs; r++) {
            mx_ir_live_set(kill, (uint32_t)r);
        }
    }
}

void mx_ir_liveness(mx_t *vm, mx_ir_block_t *entry) {
    mx_ir_func_t *func = entry->func;
    mx_arena_mark_t mark = mx_arena_mark(&vm->arenas.scratch);
    mx_ir_block_t **blocks = mx_arena_alloc(&vm->arenas.scratch, sizeof(mx_ir_block_t *) * func->nblocks * 2);
    mx_ir_block_t **by_id = blocks + func->nblocks;
    memset(by_id, 0, sizeof(mx_ir_block_t *) * func->nblocks);
    uint32_t nblocks = 1;
    by_id[entry->id] = entry;
    blocks[0] = entry;
    for (uint32_t i = 0; i < nblocks; i++) {
        for (uint32_t t = 0; t < 2; t++) {
            mx_ir_block_t *target = blocks[i]->branch_targets[t];
            if (target != NULL && target->id <= blocks[i]->id) {
                target->is_head = true;
            }
            if (target != NULL && by_id[target->id] == NULL) {
                by_id[target->id] = target;
                blocks[nblocks] = target;
                nblocks += 1;
            }
        }
    }
    nblocks = 0;
    for (uint32_t i = 0; i < func->nblocks; i++) {
        if (by_id[i] != NULL) {
            blocks[nblocks] = by_id[i];
            nblocks += 1;
        }
    }
    size_t words = mx_ir_live_words(func);
    func->live = mx_arena_alloc(&func->unit->ir, sizeof(uint64_t) * words * func->nblocks);
    memset(func->live, 0, sizeof(uint64_t) * words * func->nblocks);
    if (words == 1) {
        mx_ir_live_flow(func, blocks, nblocks);
    } else {
        mx_ir_live_flow_wide(vm, func, blocks, nblocks);
    }
    mx_arena_release(&vm->arenas.scratch, mark);
}

void mx_ir_live_flow(mx_ir_func_t *func, mx_ir_block_t **blocks, uint32_t nblocks) {
    uint64_t *live = func->live;
    bool is_stale = true;
    while (is_stale) {
        is_stale = false;
        for (uint32_t i = nblocks; i > 0; i--) {
            const mx_ir_block_t *b = blocks[i - 1];
            uint64_t out = 0;
            if (b->branch_targets[0] != NULL) {
                out = live[b->branch_targets[0]->id];
            }
            if (b->branch_targets[1] != NULL) {
                out |= live[b->branch_targets[1]->id];
            }
            uint64_t next = b->uses | (out & ~b->kills);
            is_stale = is_stale || (b->is_head && next != live[b->id]);
            live[b->id] = next;
        }
    }
}

void mx_ir_live_flow_wide(mx_t *vm, mx_ir_func_t *func, mx_ir_block_t **blocks, uint32_t nblocks) {
    size_t words = mx_ir_live_words(func);
    uint64_t *uevar = mx_arena_alloc(&vm->arenas.scratch, sizeof(uint64_t) * words * nblocks * 2);
    memset(uevar, 0, sizeof(uint64_t) * words * nblocks * 2);
    uint64_t *kill = uevar + words * nblocks;
    for (uint32_t i = 0; i < nblocks; i++) {
        mx_ir_live_local(blocks[i], &uevar[i * words], &kill[i * words], func->nregs);
    }
    bool is_stale = true;
    while (is_stale) {
        is_stale = false;
        for (uint32_t i = nblocks; i > 0; i--) {
            mx_ir_block_t *b = blocks[i - 1];
            uint64_t *live = func->live + words * b->id;
            const uint64_t *ue = &uevar[(i - 1) * words];
            const uint64_t *kl = &kill[(i - 1) * words];
            for (size_t w = 0; w < words; w++) {
                uint64_t out = 0;
                for (uint32_t t = 0; t < 2; t++) {
                    mx_ir_block_t *target = b->branch_targets[t];
                    if (target != NULL) {
                        out |= func->live[words * target->id + w];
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

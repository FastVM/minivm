
#include "lower.h"
#include "../value/obj.h"
#include "../value/string.h"
#include "../lua/rt/prim.h"

bool mx_lower_open(mx_lower_t *l) {
    mx_arena_t *arena = &l->rb->block->func->unit->arena;
    const mx_arena_chunk_t *cur = arena->chunks;
    if (cur == NULL || mx_arena_aligned(cur, MX_ARENA_ALIGN) + MX_LOWER_ROOM_MIN * 2 > cur->limit) {
        return false;
    } else {
        size_t room = ((cur->limit - mx_arena_aligned(cur, MX_ARENA_ALIGN)) / 2) & ~(MX_ARENA_ALIGN - 1);
        if (room > MX_LOWER_ROOM) {
            room = MX_LOWER_ROOM;
        }
        l->start = mx_arena_alloc(arena, room);
        l->end = l->start + room;
        return true;
    }
}

void mx_lower_close_room(mx_lower_t *l) {
    mx_arena_extend(&l->rb->block->func->unit->arena, l->start, (size_t)(l->end - l->start), (size_t)(l->w - l->start));
    l->end = l->w;
}

void mx_lower_detach(mx_lower_t *l, size_t n) {
    mx_t *vm = l->vm;
    size_t used = (size_t)(l->w - l->start);
    size_t cap = used + n + MX_LOWER_ROOM;
    if (vm->code_scratch.cap < cap) {
        vm->code_scratch.cap = cap;
        vm->code_scratch.ptr = mx_mem_realloc(vm->code_scratch.ptr, cap);
    }
    memcpy(vm->code_scratch.ptr, l->start, used);
    mx_arena_extend(&l->rb->block->func->unit->arena, l->start, (size_t)(l->end - l->start), l->seam_at);
    if (l->last_at != NULL) {
        l->last_at = vm->code_scratch.ptr + (l->last_at - l->start);
    }
    l->start = vm->code_scratch.ptr;
    l->w = l->start + used;
    l->end = l->start + vm->code_scratch.cap;
    l->is_direct = false;
}

void mx_lower_reserve(mx_lower_t *l, size_t n) {
    size_t room = (size_t)(l->end - l->start);
    size_t grown = room + n + MX_LOWER_ROOM_MIN;
    if (!l->is_direct) {
        mx_lower_reserve_scratch(l, n);
    } else if (mx_arena_extend(&l->rb->block->func->unit->arena, l->start, room, grown)) {
        l->end = l->start + grown;
    } else {
        mx_lower_detach(l, n);
    }
}

void mx_lower_reserve_scratch(mx_lower_t *l, size_t n) {
    size_t used = (size_t)(l->w - l->start);
    size_t last;
    if (l->last_at != NULL) {
        last = (size_t)(l->last_at - l->start);
    } else {
        last = 0;
    }
    size_t cap = (size_t)(l->end - l->start) * 2 + n + 256;
    l->start = mx_mem_realloc(l->start, cap);
    l->w = l->start + used;
    l->end = l->start + cap;
    if (l->last_at != NULL) {
        l->last_at = l->start + last;
    }
    l->vm->code_scratch.ptr = l->start;
    l->vm->code_scratch.cap = cap;
}

void mx_lower_fresh_clear(mx_lower_t *l) {
    if (l->has_fresh) {
        memset(l->fresh, 0, sizeof(bool) * l->nregs);
        l->has_fresh = false;
    }
}

void *mx_lower_label(mx_lower_t *l, mx_hop_t hop) {
    return l->vm->hops[hop];
}

mx_kind_t mx_lower_kind(mx_lower_t *l, mx_ir_arg_t arg) {
    if (arg.type == MX_IR_ARG_TYPE_LIT) {
        return arg.lit.kind;
    } else if (arg.type == MX_IR_ARG_TYPE_REG && arg.reg < l->nregs) {
        return mx_kind_plain(l->types[arg.reg]);
    } else {
        return MX_KIND_NIL;
    }
}

mx_code_arg_t mx_lower_arg(mx_lower_t *l, mx_ir_arg_t arg) {
    uint16_t kind = (uint16_t)(mx_lower_kind(l, arg) << 1);
    if (arg.type == MX_IR_ARG_TYPE_LIT) {
        return (mx_code_arg_t) { .value = arg.lit.val.bits, .tag = kind | 1 };
    } else {
        return (mx_code_arg_t) { .value = arg.reg, .tag = kind };
    }
}

mx_code_hot_t mx_lower_hot(void) {
    return (mx_code_hot_t) { .kind = MX_KIND_MIXED, .alt_kind = MX_KIND_MIXED };
}

void mx_lower_move_i(mx_lower_t *l, uint32_t out, mx_obj_t v) {
    mx_code_move_i_t op = { .hop = mx_lower_label(l, MX_HOP_MOVE_I), .out = out, .bits = v.val.bits };
    MX_LOWER_OP(l, op);
}

void mx_lower_write(mx_lower_t *l, uint32_t out, mx_kind_t kind) {
    l->fresh[out] = false;
    l->is_snap_stale = l->is_snap_stale || l->types[out] != kind;
    if (!mx_kind_is_open(l->types[out])) {
        l->types[out] = kind;
    } else if (l->types[out] != (mx_kind_t)(MX_KIND_CELL | kind)) {
        mx_code_set_kind_t op = { .hop = mx_lower_label(l, MX_HOP_SET_KIND), .slot = l->kslot + out, .kind = kind };
        MX_LOWER_OP(l, op);
        l->types[out] = MX_KIND_CELL | kind;
    }
}

mx_lower_snap_t mx_lower_snapshot(mx_lower_t *l) {
    if (l->is_snap_stale) {
        uint32_t len = l->nregs;
        while (len > 0 && l->types[len - 1] == MX_KIND_NIL) {
            len -= 1;
        }
        if (len != l->nsnap || !mx_version_is_same(l->snap, l->types, len)) {
            l->snap = mx_version_kinds_intern(l->vm, l->types, len, mx_version_kinds_hash(l->types, len));
            l->nsnap = len;
        }
        l->is_snap_stale = false;
    }
    return (mx_lower_snap_t) { .kinds = l->snap, .nkinds = l->nsnap };
}

const mx_resume_t *mx_lower_rec(mx_lower_t *l, mx_lower_rec_t init) {
    if (l->is_filling) {
        return NULL;
    } else {
        return mx_lower_rec_new(l, init);
    }
}

mx_resume_t *mx_lower_rec_new(mx_lower_t *l, mx_lower_rec_t init) {
    mx_resume_t *rec = mx_arena_alloc_back(&l->rb->block->func->unit->arena, sizeof(mx_resume_t));
    mx_lower_snap_t snap = mx_lower_snapshot(l);
    rec->cache = (mx_resume_cache_t) {};
    rec->back_key = 0;
    rec->next_ip = NULL;
    rec->want = init.want;
    rec->out = init.out;
    rec->kind = init.kind;
    rec->meta = init.meta;
    rec->is_override = false;
    rec->has_cell_out = init.has_cell_out;
    rec->is_meta = init.is_meta;
    rec->nkinds = (uint16_t)snap.nkinds;
    rec->site_at = l->site;
    rec->resume_at = init.resume_at;
    rec->rb = l->rb;
    rec->kinds = snap.kinds;
    rec->site = l->block;
    l->vm->stats.version_bytes += sizeof(mx_resume_t);
    l->vm->stats.recs[init.kind] += 1;
    return rec;
}

bool mx_lower_has_cell(mx_lower_t *l, uint32_t out, uint32_t count) {
    for (uint32_t r = out; r < out + count && r < l->nregs; r++) {
        if (mx_kind_is_open(l->types[r])) {
            return true;
        }
    }
    return false;
}

void mx_lower_late(mx_lower_t *l, mx_lower_rec_t init, size_t off) {
    if (l->is_filling) {
        const mx_resume_t *rec = mx_lower_rec_new(l, init);
        memcpy(mx_lower_made(l) + off, &rec, sizeof(rec));
    }
}

uint8_t *mx_lower_made(const mx_lower_t *l) {
    return l->rb->code - sizeof(mx_version_t *) + (l->w - l->start);
}

void mx_lower_void(mx_lower_t *l, size_t off, size_t bytes) {
    if (l->is_filling) {
        mx_resume_t *rec = mx_lower_rec_new(l, (mx_lower_rec_t) {
            .kind = MX_RESUME_VOID,
            .is_meta = true,
            .meta = MX_OP_SET,
            .resume_at = l->next_at,
        });
        rec->next_ip = mx_lower_made(l) + bytes;
        memcpy(mx_lower_made(l) + off + offsetof(mx_code_void_t, late), &rec, sizeof(rec));
    }
}

uint32_t mx_lower_unknown_reg(mx_lower_t *l, mx_ir_arg_t *args, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        if (args[i].type == MX_IR_ARG_TYPE_REG && args[i].reg < l->nregs && !mx_kind_is_known(l->types[args[i].reg])) {
            return (uint32_t)args[i].reg;
        }
    }
    return UINT32_MAX;
}

void mx_lower_cell(mx_lower_t *l, uint32_t reg) {
    const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
        .out = (uint16_t)reg,
        .kind = MX_RESUME_AT,
        .resume_at = l->at,
    });
    mx_code_cell_t op = { .hop = mx_lower_label(l, MX_HOP_CELL), .reg = reg, .slot = l->kslot + reg, .rec = rec };
    MX_LOWER_OP(l, op);
}

void mx_lower_hook(mx_lower_t *l, mx_hook_event_t event) {
    const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
        .kind = MX_RESUME_ENTRY,
        .resume_at = l->at,
    });
    mx_code_hook_t op = { .hop = mx_lower_label(l, MX_HOP_HOOK), .rec = rec, .event = event };
    MX_LOWER_OP(l, op);
}

void mx_lower_hook_step(mx_lower_t *l) {
    mx_location_range_t range = mx_ir_block_range(l->block, l->at);
    if (range.start != MX_IR_POS_NONE && range.names[0].kind != MX_VARHINT_FOR_ITERATOR) {
        mx_lower_hook(l, MX_HOOK_EVENT_STEP);
    }
}

mx_op_t mx_lower_op_of(mx_ir_instr_opcode_t op) {
    switch (op) {
        case MX_IR_INSTR_OPCODE_ADD: {
            return MX_OP_ADD;
        }
        case MX_IR_INSTR_OPCODE_SUB: {
            return MX_OP_SUB;
        }
        case MX_IR_INSTR_OPCODE_MUL: {
            return MX_OP_MUL;
        }
        case MX_IR_INSTR_OPCODE_DIV: {
            return MX_OP_DIV;
        }
        case MX_IR_INSTR_OPCODE_IDIV: {
            return MX_OP_IDIV;
        }
        case MX_IR_INSTR_OPCODE_MOD: {
            return MX_OP_MOD;
        }
        case MX_IR_INSTR_OPCODE_POW: {
            return MX_OP_POW;
        }
        case MX_IR_INSTR_OPCODE_CONCAT: {
            return MX_OP_CONCAT;
        }
        case MX_IR_INSTR_OPCODE_BAND: {
            return MX_OP_BAND;
        }
        case MX_IR_INSTR_OPCODE_BOR: {
            return MX_OP_BOR;
        }
        case MX_IR_INSTR_OPCODE_BXOR: {
            return MX_OP_BXOR;
        }
        case MX_IR_INSTR_OPCODE_SHL: {
            return MX_OP_SHL;
        }
        case MX_IR_INSTR_OPCODE_SHR: {
            return MX_OP_SHR;
        }
        case MX_IR_INSTR_OPCODE_NEG: {
            return MX_OP_UNM;
        }
        case MX_IR_INSTR_OPCODE_BNOT: {
            return MX_OP_BNOT;
        }
        default: {
            return MX_OP_LEN;
        }
    }
}

void mx_lower_meta_op(mx_lower_t *l, mx_op_t op, mx_ir_op_t *in, uint32_t nargs) {
    const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
        .out = (uint16_t)in->out.reg,
        .kind = MX_RESUME_AT,
        .meta = op,
        .has_cell_out = mx_lower_has_cell(l, (uint32_t)in->out.reg, 1),
        .is_meta = true,
        .resume_at = l->next_at,
    });
    mx_code_meta_op_t code = { .hop = mx_lower_label(l, MX_HOP_META_OP), .op = op, .nargs = (uint8_t)nargs, .rec = rec };
    MX_LOWER_OP(l, code);
    for (uint32_t i = 0; i < nargs; i++) {
        mx_code_arg_t arg = mx_lower_arg(l, in->args[i]);
        mx_lower_put(l, &arg, sizeof(arg));
    }
    mx_lower_put_ways(l);
}

mx_kind_t mx_lower_arith_kind(mx_ir_instr_opcode_t op, mx_kind_t a, mx_kind_t b) {
    if (!mx_kind_is_number(a) || !mx_kind_is_number(b)) {
        return MX_KIND_NIL;
    }
    switch (op) {
        case MX_IR_INSTR_OPCODE_DIV:
        case MX_IR_INSTR_OPCODE_POW: {
            return MX_KIND_FLOAT;
        }
        case MX_IR_INSTR_OPCODE_BAND:
        case MX_IR_INSTR_OPCODE_BOR:
        case MX_IR_INSTR_OPCODE_BXOR:
        case MX_IR_INSTR_OPCODE_SHL:
        case MX_IR_INSTR_OPCODE_SHR: {
            if (a == MX_KIND_INT && b == MX_KIND_INT) {
                return MX_KIND_INT;
            } else {
                return MX_KIND_NIL;
            }
        }
        default: {
            if (a == MX_KIND_INT && b == MX_KIND_INT) {
                return MX_KIND_INT;
            } else {
                return MX_KIND_FLOAT;
            }
        }
    }
}

mx_hop_t mx_lower_binop_hop(mx_ir_instr_opcode_t op, mx_kind_t want) {
    if (want == MX_KIND_INT) {
        switch (op) {
            case MX_IR_INSTR_OPCODE_ADD: {
                return MX_HOP_ADD_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_SUB: {
                return MX_HOP_SUB_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_MUL: {
                return MX_HOP_MUL_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_IDIV: {
                return MX_HOP_IDIV_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_MOD: {
                return MX_HOP_MOD_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_BAND: {
                return MX_HOP_BAND_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_BOR: {
                return MX_HOP_BOR_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_BXOR: {
                return MX_HOP_BXOR_I64_RR;
            }
            case MX_IR_INSTR_OPCODE_SHL: {
                return MX_HOP_SHL_I64_RR;
            }
            default: {
                return MX_HOP_SHR_I64_RR;
            }
        }
    } else {
        switch (op) {
            case MX_IR_INSTR_OPCODE_ADD: {
                return MX_HOP_ADD_F64_RR;
            }
            case MX_IR_INSTR_OPCODE_SUB: {
                return MX_HOP_SUB_F64_RR;
            }
            case MX_IR_INSTR_OPCODE_MUL: {
                return MX_HOP_MUL_F64_RR;
            }
            case MX_IR_INSTR_OPCODE_DIV: {
                return MX_HOP_DIV_F64_RR;
            }
            case MX_IR_INSTR_OPCODE_IDIV: {
                return MX_HOP_IDIV_F64_RR;
            }
            case MX_IR_INSTR_OPCODE_MOD: {
                return MX_HOP_MOD_F64_RR;
            }
            default: {
                return MX_HOP_POW_F64_RR;
            }
        }
    }
}

mx_ir_arg_t mx_lower_as_float(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch) {
    if (arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(arg.lit)) {
        return mx_ir_arg_of(mx_obj_of_number((double)mx_obj_get_int(arg.lit)));
    } else if (arg.type == MX_IR_ARG_TYPE_REG && mx_lower_kind(l, arg) == MX_KIND_INT) {
        mx_code_rr_t op = { .hop = mx_lower_label(l, MX_HOP_TO_F64), .out = scratch, .a = (uint32_t)arg.reg };
        MX_LOWER_OP(l, op);
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = scratch };
    } else {
        return arg;
    }
}

void mx_lower_arith(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t want) {
    mx_ir_arg_t a = in->args[0];
    mx_ir_arg_t b = in->args[1];
    uint32_t out = (uint32_t)in->out.reg;
    bool is_div = in->op == MX_IR_INSTR_OPCODE_DIV;
    bool is_pow = in->op == MX_IR_INSTR_OPCODE_POW;
    bool is_ints = mx_lower_kind(l, a) == MX_KIND_INT && mx_lower_kind(l, b) == MX_KIND_INT;
    if ((is_div || is_pow) && is_ints && a.type == MX_IR_ARG_TYPE_REG && b.type == MX_IR_ARG_TYPE_REG) {
        mx_hop_t hop;
        if (is_div) {
            hop = MX_HOP_DIV_INT_INT;
        } else {
            hop = MX_HOP_POW_INT_INT;
        }
        mx_code_rrr_t op = { .hop = mx_lower_label(l, hop), .out = out, .a = (uint32_t)a.reg, .b = (uint32_t)b.reg };
        MX_LOWER_OP(l, op);
        mx_lower_write(l, out, want);
    } else if (in->op == MX_IR_INSTR_OPCODE_MOD && want == MX_KIND_INT && a.type == MX_IR_ARG_TYPE_REG && mx_lower_is_pow2(b)) {
        mx_code_rri_t op = { .hop = mx_lower_label(l, MX_HOP_BAND_I64_RI), .out = out, .a = (uint32_t)a.reg, .imm = (uint64_t)mx_obj_get_int(b.lit) - 1 };
        MX_LOWER_OP(l, op);
        mx_lower_write(l, out, want);
    } else if (mx_lower_is_shift(in, want)) {
        mx_lower_shift(l, in);
    } else if (mx_lower_is_mod_pow2(l, in, want)) {
        double by = mx_obj_get_number(b.lit);
        mx_code_mod_t op = { .hop = mx_lower_label(l, MX_HOP_MOD_F64_POW2), .out = out, .a = (uint32_t)mx_lower_as_float(l, a, l->frame).reg, .by = by, .inverse = 1 / by };
        MX_LOWER_OP(l, op);
        mx_lower_write(l, out, want);
    } else {
        mx_lower_arith_mixed(l, in, want);
    }
}

bool mx_lower_is_pow2(mx_ir_arg_t arg) {
    return arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(arg.lit) && mx_obj_get_int(arg.lit) > 0 && (mx_obj_get_int(arg.lit) & (mx_obj_get_int(arg.lit) - 1)) == 0;
}

bool mx_lower_is_mod_pow2(const mx_lower_t *l, const mx_ir_op_t *in, mx_kind_t want) {
    if (l->vm->jit.mem != NULL || in->op != MX_IR_INSTR_OPCODE_MOD || want != MX_KIND_FLOAT || in->args[0].type != MX_IR_ARG_TYPE_REG || in->args[1].type != MX_IR_ARG_TYPE_LIT) {
        return false;
    } else {
        int32_t exp = 0;
        double frac = frexp(mx_obj_get_number(in->args[1].lit), &exp);
        return frac == 0.5 && exp > 0 && exp < DBL_MAX_EXP - 1;
    }
}

bool mx_lower_has_inverse(mx_ir_arg_t arg) {
    if (arg.type != MX_IR_ARG_TYPE_LIT || !mx_obj_is_float(arg.lit)) {
        return false;
    } else {
        int32_t exp = 0;
        double frac = frexp(mx_obj_get_float(arg.lit), &exp);
        return fabs(frac) == 0.5 && exp > DBL_MIN_EXP && exp < DBL_MAX_EXP - 1;
    }
}

void mx_lower_arith_mixed(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t want) {
    mx_ir_arg_t a = in->args[0];
    mx_ir_arg_t b = in->args[1];
    uint32_t out = (uint32_t)in->out.reg;
    mx_ir_arg_t fa;
    mx_ir_arg_t fb;
    size_t prev_at = mx_lower_last_off(l);
    size_t conv_at = (size_t)(l->w - l->start);
    if (want == MX_KIND_FLOAT) {
        fa = mx_lower_as_float(l, a, l->frame);
        fb = mx_lower_as_float(l, b, l->frame + 1);
    } else {
        fa = a;
        fb = b;
    }
    size_t op_at = (size_t)(l->w - l->start);
    mx_ir_arg_t ra;
    if (fa.type == MX_IR_ARG_TYPE_LIT && fb.type == MX_IR_ARG_TYPE_LIT) {
        mx_lower_move_i(l, l->frame, fa.lit);
        ra = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = l->frame };
    } else {
        ra = fa;
    }
    mx_hop_t hop = mx_lower_binop_hop(in->op, want);
    if (hop == MX_HOP_DIV_F64_RR && ra.type == MX_IR_ARG_TYPE_REG && mx_lower_has_inverse(fb)) {
        hop = MX_HOP_MUL_F64_RR;
        fb = mx_ir_arg_of(mx_obj_of_number(1 / mx_obj_get_float(fb.lit)));
    }
    bool can_fail = want == MX_KIND_INT && (in->op == MX_IR_INSTR_OPCODE_IDIV || in->op == MX_IR_INSTR_OPCODE_MOD);
    mx_lower_rec_t init = { .kind = MX_RESUME_ENTRY, .resume_at = l->at };
    if (ra.type == MX_IR_ARG_TYPE_REG && fb.type == MX_IR_ARG_TYPE_REG && can_fail) {
        mx_code_rrr_rec_t op = { .hop = mx_lower_label(l, hop), .out = out, .a = (uint32_t)ra.reg, .b = (uint32_t)fb.reg };
        mx_lower_late(l, init,offsetof(mx_code_rrr_rec_t, late));
        MX_LOWER_OP(l, op);
    } else if (ra.type == MX_IR_ARG_TYPE_REG && fb.type == MX_IR_ARG_TYPE_REG) {
        mx_code_rrr_t op = { .hop = mx_lower_label(l, hop), .out = out, .a = (uint32_t)ra.reg, .b = (uint32_t)fb.reg };
        MX_LOWER_OP(l, op);
    } else {
        mx_hop_t form;
        uint32_t reg;
        uint64_t imm;
        if (ra.type == MX_IR_ARG_TYPE_REG) {
            form = hop + 1;
            reg = (uint32_t)ra.reg;
            imm = fb.lit.val.bits;
        } else {
            form = hop + 2;
            reg = (uint32_t)fb.reg;
            imm = ra.lit.val.bits;
        }
        if (can_fail) {
            mx_code_rri_rec_t op = { .hop = mx_lower_label(l, form), .out = out, .a = reg, .imm = imm };
            mx_lower_late(l, init,offsetof(mx_code_rri_rec_t, late));
            MX_LOWER_OP(l, op);
        } else {
            mx_code_rri_t op = { .hop = mx_lower_label(l, form), .out = out, .a = reg, .imm = imm };
            MX_LOWER_OP(l, op);
        }
    }
    if (op_at - conv_at == sizeof(mx_code_rr_t) && hop >= MX_HOP_ADD_F64_RR && hop <= MX_HOP_DIV_F64_RR) {
        mx_lower_fuse_to_f64(l, conv_at, op_at);
    } else if (op_at - prev_at == sizeof(mx_code_rrr_t) && (hop == MX_HOP_ADD_F64_RR || hop == MX_HOP_SUB_F64_RR)) {
        mx_lower_fuse_mul(l, prev_at, op_at);
    } else if (op_at - prev_at == sizeof(mx_code_rri_t) && (hop == MX_HOP_BOR_I64_RR || hop == MX_HOP_BXOR_I64_RR)) {
        mx_lower_fuse_shift(l, prev_at, op_at);
    } else if (op_at - prev_at == sizeof(mx_code_rri_t) && hop == MX_HOP_POW_F64_RR) {
        mx_lower_fuse_pow(l, prev_at, op_at);
    }
    mx_lower_write(l, out, want);
}

void mx_lower_fuse_pow(mx_lower_t *l, size_t add_at, size_t op_at) {
    void *const *hops = l->vm->hops;
    mx_code_rri_t *add = (mx_code_rri_t *)(void *)(l->start + add_at);
    const mx_code_rrr_t *op = (const mx_code_rrr_t *)(const void *)(l->start + op_at);
    if (l->vm->jit.mem == NULL && add->hop == hops[MX_HOP_ADD_F64_RI] && op->hop == hops[MX_HOP_POW_F64_RR] && op->a == add->out) {
        add->hop = hops[MX_HOP_ADD_POW_F64];
    }
}

bool mx_lower_is_shift(const mx_ir_op_t *in, mx_kind_t want) {
    return (in->op == MX_IR_INSTR_OPCODE_SHL || in->op == MX_IR_INSTR_OPCODE_SHR) && want == MX_KIND_INT && in->args[0].type == MX_IR_ARG_TYPE_REG && in->args[1].type == MX_IR_ARG_TYPE_LIT;
}

void mx_lower_shift(mx_lower_t *l, const mx_ir_op_t *in) {
    uint32_t out = (uint32_t)in->out.reg;
    int64_t by = mx_obj_get_int(in->args[1].lit);
    if (by <= -MX_NUM_INT_BITS || by >= MX_NUM_INT_BITS) {
        mx_lower_move_i(l, out, mx_obj_of_int(0));
    } else {
        mx_hop_t hop;
        if ((in->op == MX_IR_INSTR_OPCODE_SHL) == (by >= 0)) {
            hop = MX_HOP_SHL_I64_RI;
        } else {
            hop = MX_HOP_SHR_I64_RI;
        }
        mx_code_rri_t op = { .hop = mx_lower_label(l, hop), .out = out, .a = (uint32_t)in->args[0].reg };
        if (by < 0) {
            op.imm = (uint64_t)-by;
        } else {
            op.imm = (uint64_t)by;
        }
        MX_LOWER_OP(l, op);
    }
    mx_lower_write(l, out, MX_KIND_INT);
}

void mx_lower_fuse_shift(mx_lower_t *l, size_t shift_at, size_t op_at) {
    void *const *hops = l->vm->hops;
    mx_code_rri_t *shift = (mx_code_rri_t *)(void *)(l->start + shift_at);
    const mx_code_rrr_t *op = (const mx_code_rrr_t *)(const void *)(l->start + op_at);
    bool is_left = shift->hop == hops[MX_HOP_SHL_I64_RI];
    bool is_regs = op->hop == hops[MX_HOP_BOR_I64_RR] || op->hop == hops[MX_HOP_BXOR_I64_RR];
    if (is_regs && (is_left || shift->hop == hops[MX_HOP_SHR_I64_RI]) && (op->a == shift->out) != (op->b == shift->out)) {
        mx_hop_t fused;
        if (is_left) {
            fused = MX_HOP_SHL_BOR_I64;
        } else {
            fused = MX_HOP_SHR_BOR_I64;
        }
        shift->hop = hops[fused + (op->hop == hops[MX_HOP_BXOR_I64_RR])];
    }
}

void mx_lower_fuse_mul(mx_lower_t *l, size_t mul_at, size_t op_at) {
    void *const *hops = l->vm->hops;
    mx_code_rrr_t *mul = (mx_code_rrr_t *)(void *)(l->start + mul_at);
    const mx_code_rrr_t *op = (const mx_code_rrr_t *)(const void *)(l->start + op_at);
    bool is_sum = op->hop == hops[MX_HOP_ADD_F64_RR];
    if (mul->hop == hops[MX_HOP_MUL_F64_RR] && (is_sum || op->hop == hops[MX_HOP_SUB_F64_RR]) && (op->a == mul->out) != (op->b == mul->out)) {
        mx_hop_t fused;
        if (is_sum) {
            fused = MX_HOP_MUL_ADD_F64_A;
        } else {
            fused = MX_HOP_MUL_SUB_F64_A;
        }
        mul->hop = hops[fused + (op->b == mul->out)];
    }
}

void mx_lower_fuse_to_f64(mx_lower_t *l, size_t conv_at, size_t op_at) {
    void *const *hops = l->vm->hops;
    mx_code_t *conv = (mx_code_t *)(void *)(l->start + conv_at);
    void *next = mx_code_hop(l->start + op_at);
    for (mx_hop_t h = MX_HOP_ADD_F64_RR; h <= MX_HOP_DIV_F64_IR; h++) {
        if (next == hops[h] && conv->hop == hops[MX_HOP_TO_F64]) {
            conv->hop = hops[MX_HOP_TO_F64_ADD_F64_RR + (h - MX_HOP_ADD_F64_RR)];
        }
    }
}

mx_obj_t mx_lower_lit_string(mx_lower_t *l, mx_obj_t v) {
    if (mx_obj_is_string(v)) {
        return v;
    } else {
        mx_str_t *buf = mx_str_new();
        if (mx_obj_is_int(v)) {
            mx_str_append_int(buf, mx_obj_get_int(v));
        } else {
            mx_str_float(buf, mx_obj_get_float(v));
        }
        mx_obj_t s = mx_obj_intern_strn(l->vm, buf->buf, buf->len);
        mx_str_free(buf);
        mx_vm_keep(l->vm, s);
        return s;
    }
}

mx_ir_arg_t mx_lower_to_string(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch) {
    if (arg.type == MX_IR_ARG_TYPE_LIT) {
        mx_lower_move_i(l, scratch, mx_lower_lit_string(l, arg.lit));
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = scratch };
    }
    mx_kind_t kind = mx_lower_kind(l, arg);
    if (kind == MX_KIND_STRING) {
        return arg;
    } else {
        mx_hop_t hop;
        if (kind == MX_KIND_INT) {
            hop = MX_HOP_TOSTR_I64;
        } else {
            hop = MX_HOP_TOSTR_F64;
        }
        mx_code_rr_t op = { .hop = mx_lower_label(l, hop), .out = scratch, .a = (uint32_t)arg.reg };
        MX_LOWER_OP(l, op);
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = scratch };
    }
}

bool mx_lower_is_int_reg(mx_lower_t *l, mx_ir_arg_t arg) {
    return arg.type == MX_IR_ARG_TYPE_REG && mx_lower_kind(l, arg) == MX_KIND_INT;
}

void mx_lower_concat(mx_lower_t *l, mx_ir_op_t *in) {
    bool is_si = !mx_lower_is_int_reg(l, in->args[0]) && mx_lower_is_int_reg(l, in->args[1]);
    bool is_is = mx_lower_is_int_reg(l, in->args[0]) && !mx_lower_is_int_reg(l, in->args[1]);
    size_t inner_at = mx_lower_last_off(l);
    size_t left_at = (size_t)(l->w - l->start);
    mx_ir_arg_t a;
    if (is_is) {
        a = in->args[0];
    } else {
        a = mx_lower_to_string(l, in->args[0], l->frame);
    }
    mx_ir_arg_t b;
    if (is_si) {
        b = in->args[1];
    } else {
        b = mx_lower_to_string(l, in->args[1], l->frame + 1);
    }
    mx_hop_t hop;
    if (is_si) {
        hop = MX_HOP_CONCAT_SI;
    } else if (is_is) {
        hop = MX_HOP_CONCAT_IS;
    } else {
        hop = MX_HOP_CONCAT;
    }
    size_t op_at = (size_t)(l->w - l->start);
    mx_code_rrr_rec_t op = { .hop = mx_lower_label(l, hop), .out = (uint32_t)in->out.reg, .a = (uint32_t)a.reg, .b = (uint32_t)b.reg };
    mx_lower_late(l, (mx_lower_rec_t) { .kind = MX_RESUME_ENTRY, .resume_at = l->at }, offsetof(mx_code_rrr_rec_t, late));
    MX_LOWER_OP(l, op);
    mx_lower_fuse_concat(l, inner_at, left_at, op_at);
    mx_lower_write(l, (uint32_t)in->out.reg, MX_KIND_STRING);
}

void mx_lower_fuse_concat(mx_lower_t *l, size_t inner_at, size_t left_at, size_t op_at) {
    void *const *hops = l->vm->hops;
    if (l->vm->jit.mem == NULL && left_at - inner_at == sizeof(mx_code_rrr_rec_t) && op_at - left_at == sizeof(mx_code_move_i_t)) {
        mx_code_rrr_rec_t *inner = (mx_code_rrr_rec_t *)(void *)(l->start + inner_at);
        const mx_code_move_i_t *left = (const mx_code_move_i_t *)(const void *)(l->start + left_at);
        const mx_code_rrr_rec_t *op = (const mx_code_rrr_rec_t *)(const void *)(l->start + op_at);
        bool is_joined = op->a == left->out && op->b == inner->out && op->out == inner->out;
        if (inner->hop == hops[MX_HOP_CONCAT_IS] && left->hop == hops[MX_HOP_MOVE_I] && op->hop == hops[MX_HOP_CONCAT] && is_joined) {
            inner->hop = hops[MX_HOP_CONCAT_SIS];
        }
    }
}

bool mx_lower_needs_meta(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t a, mx_kind_t b) {
    switch (in->op) {
        case MX_IR_INSTR_OPCODE_TABLE_LEN: {
            return a != MX_KIND_STRING && a != l->vm->kinds.table;
        }
        case MX_IR_INSTR_OPCODE_ADD:
        case MX_IR_INSTR_OPCODE_SUB:
        case MX_IR_INSTR_OPCODE_MUL:
        case MX_IR_INSTR_OPCODE_DIV:
        case MX_IR_INSTR_OPCODE_IDIV:
        case MX_IR_INSTR_OPCODE_MOD:
        case MX_IR_INSTR_OPCODE_POW:
        case MX_IR_INSTR_OPCODE_BAND:
        case MX_IR_INSTR_OPCODE_BOR:
        case MX_IR_INSTR_OPCODE_BXOR:
        case MX_IR_INSTR_OPCODE_SHL:
        case MX_IR_INSTR_OPCODE_SHR: {
            return mx_lower_arith_kind(in->op, a, b) == MX_KIND_NIL;
        }
        case MX_IR_INSTR_OPCODE_CONCAT: {
            return !(a == MX_KIND_STRING || mx_kind_is_number(a)) || !(b == MX_KIND_STRING || mx_kind_is_number(b));
        }
        case MX_IR_INSTR_OPCODE_NEG: {
            return !mx_kind_is_number(a);
        }
        case MX_IR_INSTR_OPCODE_BNOT: {
            return a != MX_KIND_INT;
        }
        default: {
            return false;
        }
    }
}

void mx_lower_closure(mx_lower_t *l, mx_ir_op_t *in) {
    mx_ir_block_t *child = mx_obj_get_block(in->args[0].lit);
    const mx_ir_func_t *func = child->func;
    mx_code_closure_t op = { .hop = mx_lower_label(l, MX_HOP_CLOSURE), .out = (uint32_t)in->out.reg, .child = child, .kslot = l->kslot };
    MX_LOWER_OP(l, op);
    for (uint32_t i = 0; i < func->nupvals; i++) {
        const mx_ir_upval_t *up = &func->upvals[i];
        mx_kind_t kind;
        if (!up->is_local) {
            kind = MX_KIND_SLOT;
        } else if (l->types[up->index] == MX_KIND_SLOT) {
            kind = MX_KIND_SLOT;
            l->types[up->index] = MX_KIND_CELL_ANY;
            l->is_snap_stale = true;
        } else if (mx_kind_is_cell(l->types[up->index])) {
            kind = MX_KIND_SLOT;
        } else {
            kind = l->types[up->index];
            l->types[up->index] = MX_KIND_CELL | l->types[up->index];
            l->is_snap_stale = true;
        }
        mx_lower_put(l, &kind, sizeof(kind));
    }
    mx_lower_write(l, (uint32_t)in->out.reg, MX_KIND_CLOSURE);
}

void mx_lower_instr(mx_lower_t *l, mx_ir_op_t *in) {
    if (in->out.type == MX_IR_ARG_TYPE_REG && in->out.reg < l->nregs) {
        l->fresh[in->out.reg] = false;
    }
    switch (in->op) {
        case MX_IR_INSTR_OPCODE_MOVE: {
            mx_ir_arg_t a = in->args[0];
            if (a.type == MX_IR_ARG_TYPE_LIT) {
                mx_lower_move_i(l, (uint32_t)in->out.reg, a.lit);
            } else if (a.reg != in->out.reg) {
                mx_code_rr_t op = { .hop = mx_lower_label(l, MX_HOP_MOVE_R), .out = (uint32_t)in->out.reg, .a = (uint32_t)a.reg };
                MX_LOWER_OP(l, op);
            }
            mx_lower_write(l, (uint32_t)in->out.reg, mx_lower_kind(l, a));
            break;
        }
        case MX_IR_INSTR_OPCODE_CONCAT: {
            mx_lower_concat(l, in);
            break;
        }
        case MX_IR_INSTR_OPCODE_NEG: {
            mx_kind_t kind = mx_lower_kind(l, in->args[0]);
            if (in->args[0].type == MX_IR_ARG_TYPE_LIT) {
                mx_obj_t v = in->args[0].lit;
                if (kind == MX_KIND_INT) {
                    mx_lower_move_i(l, (uint32_t)in->out.reg, mx_obj_of_int((int64_t)(0 - (uint64_t)mx_obj_get_int(v))));
                } else {
                    mx_lower_move_i(l, (uint32_t)in->out.reg, mx_obj_of_number(-mx_obj_get_float(v)));
                }
            } else {
                mx_hop_t hop;
                if (kind == MX_KIND_INT) {
                    hop = MX_HOP_NEG_I64;
                } else {
                    hop = MX_HOP_NEG_F64;
                }
                mx_code_rr_t op = { .hop = mx_lower_label(l, hop), .out = (uint32_t)in->out.reg, .a = (uint32_t)in->args[0].reg };
                MX_LOWER_OP(l, op);
            }
            mx_lower_write(l, (uint32_t)in->out.reg, kind);
            break;
        }
        case MX_IR_INSTR_OPCODE_BNOT: {
            if (in->args[0].type == MX_IR_ARG_TYPE_LIT) {
                mx_lower_move_i(l, (uint32_t)in->out.reg, mx_obj_of_int((int64_t)~(uint64_t)mx_obj_get_int(in->args[0].lit)));
            } else {
                mx_code_rr_t op = { .hop = mx_lower_label(l, MX_HOP_BNOT_I64), .out = (uint32_t)in->out.reg, .a = (uint32_t)in->args[0].reg };
                MX_LOWER_OP(l, op);
            }
            mx_lower_write(l, (uint32_t)in->out.reg, MX_KIND_INT);
            break;
        }
        case MX_IR_INSTR_OPCODE_TABLE_LEN: {
            mx_ir_arg_t a = in->args[0];
            uint32_t out = (uint32_t)in->out.reg;
            if (a.type == MX_IR_ARG_TYPE_LIT) {
                mx_lower_move_i(l, out, mx_obj_of_int((int64_t)mx_obj_get_string(a.lit)->len));
            } else if (mx_lower_kind(l, a) == MX_KIND_STRING) {
                mx_code_rr_t op = { .hop = mx_lower_label(l, MX_HOP_LEN_STR), .out = out, .a = (uint32_t)a.reg };
                MX_LOWER_OP(l, op);
            } else {
                mx_lower_rec_t init = {
                    .out = (uint16_t)out,
                    .kind = MX_RESUME_AT,
                    .meta = MX_OP_LEN,
                    .has_cell_out = mx_lower_has_cell(l, out, 1),
                    .is_meta = true,
                    .resume_at = l->next_at,
                };
                mx_code_rr_rec_t op = { .hop = mx_lower_label(l, MX_HOP_LEN_TABLE), .out = out, .a = (uint32_t)a.reg };
                mx_lower_late(l, init,offsetof(mx_code_rr_rec_t, late));
                MX_LOWER_OP(l, op);
            }
            mx_lower_write(l, out, MX_KIND_INT);
            break;
        }
        case MX_IR_INSTR_OPCODE_TABLE_NEW: {
            mx_code_table_new_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_NEW), .out = (uint32_t)in->out.reg, .hint = (uint32_t)mx_obj_get_int(in->args[0].lit) };
            MX_LOWER_OP(l, op);
            mx_lower_write(l, (uint32_t)in->out.reg, l->vm->kinds.table);
            l->fresh[in->out.reg] = !l->is_hooked;
            l->has_fresh = true;
            break;
        }
        case MX_IR_INSTR_OPCODE_TABLE_SET: {
            mx_ir_arg_t t = in->args[0];
            mx_ir_arg_t k = in->args[1];
            bool is_fresh = t.type == MX_IR_ARG_TYPE_REG && t.reg < l->nregs && l->fresh[t.reg] && k.type == MX_IR_ARG_TYPE_LIT && !mx_obj_is_nil(k.lit);
            if (is_fresh && mx_obj_is_string(k.lit)) {
                mx_code_arg_t v = mx_lower_arg(l, in->args[2]);
                mx_code_table_init_sk_t *op = mx_lower_take(l, sizeof(mx_code_table_init_sk_t));
                op->hop = mx_lower_label(l, MX_HOP_TABLE_INIT_SK);
                op->t = (uint32_t)t.reg;
                op->key = k.lit.val.bits;
                op->v.value = v.value;
                op->v.tag = v.tag;
                op->slot = UINT32_MAX;
            } else if (is_fresh && mx_obj_is_int(k.lit)) {
                mx_code_table_init_ik_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_INIT_IK), .t = (uint32_t)t.reg, .k = mx_obj_get_int(k.lit), .v = mx_lower_arg(l, in->args[2]) };
                MX_LOWER_OP(l, op);
            } else if (is_fresh) {
                mx_code_table_init_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_INIT), .t = (uint32_t)t.reg, .k = mx_lower_arg(l, k), .v = mx_lower_arg(l, in->args[2]) };
                MX_LOWER_OP(l, op);
            } else {
                mx_lower_fresh_clear(l);
                bool is_table = t.type == MX_IR_ARG_TYPE_REG && mx_lower_kind(l, t) == l->vm->kinds.table;
                mx_code_arg_t v = mx_lower_arg(l, in->args[2]);
                mx_code_void_t desc = { .slot = UINT32_MAX, .alt = UINT32_MAX };
                if (is_table && k.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_string(k.lit)) {
                    mx_lower_void(l, offsetof(mx_code_table_set_sk_t, desc), sizeof(mx_code_table_set_sk_t));
                    mx_code_table_set_sk_t *op = mx_lower_take(l, sizeof(mx_code_table_set_sk_t));
                    op->hop = mx_lower_label(l, MX_HOP_TABLE_SET_SK);
                    op->t = (uint32_t)t.reg;
                    if (mx_table_can_hole(v.tag >> 1)) {
                        op->kinds = mx_code_kinds_of(v.tag >> 1);
                    } else {
                        op->kinds = UINT32_MAX;
                    }
                    op->key = k.lit.val.bits;
                    op->v.value = v.value;
                    op->v.tag = v.tag;
                    op->desc.late = NULL;
                    op->desc.slot = UINT32_MAX;
                    op->desc.alt = UINT32_MAX;
                    op->desc.ways = NULL;
                } else if (is_table && mx_lower_kind(l, k) == MX_KIND_INT && k.type == MX_IR_ARG_TYPE_REG) {
                    mx_code_table_set_ir_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_SET_IR), .t = (uint32_t)t.reg, .k = (uint32_t)k.reg, .v = v, .desc = desc };
                    mx_lower_void(l, offsetof(mx_code_table_set_ir_t, desc), sizeof(op));
                    MX_LOWER_OP(l, op);
                } else if (is_table && mx_lower_kind(l, k) == MX_KIND_INT) {
                    mx_code_table_set_ik_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_SET_IK), .t = (uint32_t)t.reg, .k = mx_obj_get_int(k.lit), .v = v, .desc = desc };
                    mx_lower_void(l, offsetof(mx_code_table_set_ik_t, desc), sizeof(op));
                    MX_LOWER_OP(l, op);
                } else {
                    mx_code_table_set_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_SET), .t = mx_lower_arg(l, t), .k = mx_lower_arg(l, k), .v = v, .desc = desc };
                    mx_lower_void(l, offsetof(mx_code_table_set_t, desc), sizeof(op));
                    MX_LOWER_OP(l, op);
                }
            }
            break;
        }
        case MX_IR_INSTR_OPCODE_CLOSURE: {
            mx_lower_closure(l, in);
            break;
        }
        case MX_IR_INSTR_OPCODE_VARARGS: {
            bool is_kept = l->block->func->keeps_varargs;
            mx_code_varargs_t op = { .hop = mx_lower_label(l, MX_HOP_VARARGS), .out = (uint32_t)in->out.reg, .has_n = !mx_ir_func_has_hidden_pack(l->block->func), .is_kept = is_kept };
            MX_LOWER_OP(l, op);
            mx_kind_t kind;
            if (is_kept) {
                kind = MX_KIND_VARARGS;
            } else {
                kind = l->vm->kinds.table;
            }
            mx_lower_write(l, (uint32_t)in->out.reg, kind);
            break;
        }
        case MX_IR_INSTR_OPCODE_UNPACK: {
            const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
                .kind = MX_RESUME_AT,
                .resume_at = l->at,
            });
            mx_code_unpack_t op = { .hop = mx_lower_label(l, MX_HOP_UNPACK), .pack = (uint32_t)in->args[0].reg, .rec = rec, .has_n = !mx_ir_func_has_hidden_pack(l->block->func), .is_kept = mx_lower_kind(l, in->args[0]) == MX_KIND_VARARGS };
            MX_LOWER_OP(l, op);
            break;
        }
        case MX_IR_INSTR_OPCODE_UPVAL_SET: {
            mx_code_upval_set_t op = { .hop = mx_lower_label(l, MX_HOP_UPVAL_SET), .index = (uint32_t)mx_obj_get_int(in->args[0].lit), .v = mx_lower_arg(l, in->args[1]) };
            MX_LOWER_OP(l, op);
            break;
        }
        case MX_IR_INSTR_OPCODE_CLOSE: {
            uint32_t from = (uint32_t)mx_obj_get_int(in->args[0].lit);
            bool is_open = false;
            for (uint32_t r = from; r < l->nregs; r++) {
                if (l->types[r] == MX_KIND_CELL_ANY) {
                    is_open = true;
                    l->types[r] = MX_KIND_SLOT;
                } else if (mx_kind_is_open(l->types[r])) {
                    is_open = true;
                    l->types[r] = mx_kind_plain(l->types[r]);
                }
            }
            if (is_open) {
                l->is_snap_stale = true;
                mx_code_close_t op = { .hop = mx_lower_label(l, MX_HOP_CLOSE), .from = from };
                MX_LOWER_OP(l, op);
            }
            break;
        }
        case MX_IR_INSTR_OPCODE_KEEP:
        case MX_IR_INSTR_OPCODE_LINE: {
            break;
        }
        default: {
            mx_kind_t want = mx_lower_arith_kind(in->op, mx_lower_kind(l, in->args[0]), mx_lower_kind(l, in->args[1]));
            mx_lower_arith(l, in, want);
            break;
        }
    }
}

void mx_lower_goto(mx_lower_t *l, mx_ir_block_t *target) {
    mx_code_goto_t op = { .hop = mx_lower_label(l, MX_HOP_GOTO), .edge = { .block = target } };
    MX_LOWER_OP(l, op);
}

void mx_lower_cmp_rr(mx_lower_t *l, mx_hop_t hop, mx_ir_term_t *br, uint32_t a, uint32_t b) {
    mx_code_br_rr_t op = {
        .hop = mx_lower_label(l, hop),
        .edges = { { .block = br->targets[0] }, { .block = br->targets[1] } },
        .a = a,
        .b = b,
    };
    MX_LOWER_OP(l, op);
}

void mx_lower_cmp_ri(mx_lower_t *l, mx_hop_t hop, mx_ir_term_t *br, uint32_t a, uint64_t imm) {
    mx_code_br_ri_t op = {
        .hop = mx_lower_label(l, hop),
        .edges = { { .block = br->targets[0] }, { .block = br->targets[1] } },
        .a = a,
        .imm = imm,
    };
    MX_LOWER_OP(l, op);
}

mx_ir_arg_t mx_lower_lit_reg(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch) {
    if (arg.type == MX_IR_ARG_TYPE_LIT) {
        mx_lower_move_i(l, scratch, arg.lit);
        return (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = scratch };
    } else {
        return arg;
    }
}

void mx_lower_cmp_form(mx_lower_t *l, mx_hop_t rr, mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b) {
    if (a.type == MX_IR_ARG_TYPE_REG && b.type == MX_IR_ARG_TYPE_REG) {
        mx_lower_cmp_rr(l, rr, br, (uint32_t)a.reg, (uint32_t)b.reg);
    } else if (a.type == MX_IR_ARG_TYPE_REG) {
        mx_lower_cmp_ri(l, rr + 1, br, (uint32_t)a.reg, b.lit.val.bits);
    } else if (b.type == MX_IR_ARG_TYPE_REG) {
        mx_lower_cmp_ri(l, rr + 2, br, (uint32_t)b.reg, a.lit.val.bits);
    } else {
        mx_ir_arg_t ra = mx_lower_lit_reg(l, a, l->frame);
        mx_lower_cmp_ri(l, rr + 1, br, (uint32_t)ra.reg, b.lit.val.bits);
    }
}

void mx_lower_meta_cmp(mx_lower_t *l, mx_ir_term_t *br, mx_op_t op, mx_ir_arg_t a, mx_ir_arg_t b) {
    const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
        .kind = MX_RESUME_BRANCH,
        .meta = op,
        .is_meta = true,
        .resume_at = l->at,
    });
    mx_code_meta_cmp_t code = { .hop = mx_lower_label(l, MX_HOP_META_CMP), .op = op, .rec = rec, .a = mx_lower_arg(l, a), .b = mx_lower_arg(l, b) };
    MX_LOWER_OP(l, code);
    mx_lower_put_ways(l);
}

mx_ir_arg_t mx_lower_exact_float(mx_ir_arg_t arg) {
    if (arg.type == MX_IR_ARG_TYPE_LIT && (mx_obj_is_float(arg.lit) || (mx_obj_get_int(arg.lit) >= -(INT64_C(1) << 53) && mx_obj_get_int(arg.lit) <= (INT64_C(1) << 53)))) {
        return mx_ir_arg_of(mx_obj_of_number(mx_obj_get_number(arg.lit)));
    } else {
        return arg;
    }
}

void mx_lower_compare(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b) {
    mx_kind_t ka = mx_lower_kind(l, a);
    mx_kind_t kb = mx_lower_kind(l, b);
    uint32_t rel;
    mx_op_t mop;
    if (br->op == MX_IR_BRANCH_OPCODE_IF_LT) {
        rel = 0;
        mop = MX_OP_LT;
    } else if (br->op == MX_IR_BRANCH_OPCODE_IF_LE) {
        rel = 1;
        mop = MX_OP_LE;
    } else {
        rel = 2;
        mop = MX_OP_EQ;
    }
    if (ka == MX_KIND_INT && kb == MX_KIND_INT && rel == 2 && mx_lower_step(l, br, a, b)) {
        return;
    } else if (ka == MX_KIND_INT && kb == MX_KIND_INT) {
        mx_lower_cmp_form(l, MX_HOP_BR_LT_I64_RR + 3 * rel, br, a, b);
    } else if (ka == MX_KIND_FLOAT && kb == MX_KIND_FLOAT) {
        mx_lower_cmp_form(l, MX_HOP_BR_LT_F64_RR + 3 * rel, br, a, b);
    } else if (mx_kind_is_number(ka) && mx_kind_is_number(kb)) {
        mx_ir_arg_t fa = mx_lower_exact_float(a);
        mx_ir_arg_t fb = mx_lower_exact_float(b);
        mx_kind_t fka = mx_lower_kind(l, fa);
        mx_kind_t fkb = mx_lower_kind(l, fb);
        if (fka == MX_KIND_FLOAT && fkb == MX_KIND_FLOAT) {
            mx_lower_cmp_form(l, MX_HOP_BR_LT_F64_RR + 3 * rel, br, fa, fb);
        } else {
            mx_ir_arg_t ra = mx_lower_lit_reg(l, fa, l->frame);
            mx_ir_arg_t rb = mx_lower_lit_reg(l, fb, l->frame + 1);
            if (fka == MX_KIND_INT) {
                mx_lower_cmp_rr(l, MX_HOP_BR_LT_INT_F64 + rel, br, (uint32_t)ra.reg, (uint32_t)rb.reg);
            } else if (rel == 2) {
                mx_lower_cmp_rr(l, MX_HOP_BR_EQ_INT_F64, br, (uint32_t)rb.reg, (uint32_t)ra.reg);
            } else {
                mx_lower_cmp_rr(l, MX_HOP_BR_LT_F64_INT + rel, br, (uint32_t)ra.reg, (uint32_t)rb.reg);
            }
        }
    } else if (ka == MX_KIND_STRING && kb == MX_KIND_STRING && rel == 2 && mx_lower_match(l, br, a, b)) {
        return;
    } else if (ka == MX_KIND_STRING && kb == MX_KIND_STRING && rel == 2 && l->vm->jit.mem == NULL && a.type == MX_IR_ARG_TYPE_REG && b.type == MX_IR_ARG_TYPE_LIT) {
        mx_lower_cmp_ri(l, MX_HOP_BR_EQ_STR_I, br, (uint32_t)a.reg, b.lit.val.bits);
    } else if (ka == MX_KIND_STRING && kb == MX_KIND_STRING) {
        mx_ir_arg_t ra = mx_lower_lit_reg(l, a, l->frame);
        mx_ir_arg_t rb = mx_lower_lit_reg(l, b, l->frame + 1);
        mx_lower_cmp_rr(l, MX_HOP_BR_LT_STR + rel, br, (uint32_t)ra.reg, (uint32_t)rb.reg);
    } else if (rel == 2 && ka != kb && (ka < MX_KIND_FIRST_DATA || kb < MX_KIND_FIRST_DATA)) {
        mx_lower_goto(l, br->targets[1]);
    } else if (rel == 2 && ka == MX_KIND_NIL) {
        mx_lower_goto(l, br->targets[0]);
    } else if (rel == 2 && ka < MX_KIND_FIRST_DATA && ka != MX_KIND_ERROR) {
        mx_ir_arg_t ra = mx_lower_lit_reg(l, a, l->frame);
        mx_ir_arg_t rb = mx_lower_lit_reg(l, b, l->frame + 1);
        mx_lower_cmp_rr(l, MX_HOP_BR_EQ_RAW, br, (uint32_t)ra.reg, (uint32_t)rb.reg);
    } else {
        mx_lower_meta_cmp(l, br, mop, a, b);
    }
}

void mx_lower_args(mx_lower_t *l, mx_ir_arg_t *args, uint32_t from, uint32_t nargs) {
    for (uint32_t i = from; i < nargs; i++) {
        if (args[i].type != MX_IR_ARG_TYPE_SPREAD) {
            mx_code_arg_t arg = mx_lower_arg(l, args[i]);
            mx_lower_put(l, &arg, sizeof(arg));
        }
    }
}

void mx_lower_close_all(mx_lower_t *l) {
    uint32_t r = 0;
    while (r < l->nregs && !mx_kind_is_open(l->types[r])) {
        r += 1;
    }
    if (r < l->nregs) {
        mx_code_close_t op = { .hop = mx_lower_label(l, MX_HOP_CLOSE), .from = 0 };
        MX_LOWER_OP(l, op);
    }
}

void mx_lower_call(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t *args, uint32_t nargs) {
    bool is_spread = nargs > 1 && args[nargs - 1].type == MX_IR_ARG_TYPE_SPREAD;
    uint32_t n;
    if (is_spread) {
        n = nargs - 2;
    } else {
        n = nargs - 1;
    }
    mx_ir_arg_t fn = args[0];
    bool is_lua = fn.type == MX_IR_ARG_TYPE_REG && mx_lower_kind(l, fn) == MX_KIND_CLOSURE;
    bool is_tail = br->targets[0] == NULL;
    if (is_tail && is_lua) {
        mx_lower_close_all(l);
        if (l->is_hooked) {
            mx_lower_hook(l, MX_HOOK_EVENT_TAIL);
        }
        mx_code_tailcall_lua_t op = { .hop = mx_lower_label(l, MX_HOP_TAILCALL_LUA), .fn = (uint32_t)fn.reg, .n = (uint16_t)n, .is_spread = is_spread };
        MX_LOWER_OP(l, op);
        mx_lower_args(l, args, 1, nargs);
    } else {
        const mx_resume_t *rec;
        if (is_tail) {
            mx_lower_close_all(l);
            rec = mx_lower_rec(l, (mx_lower_rec_t) {
                .want = MX_IR_WANT_MULTI,
                .kind = MX_RESUME_RETURN,
                .resume_at = l->at,
            });
        } else if (br->out.type == MX_IR_ARG_TYPE_REG) {
            rec = mx_lower_rec(l, (mx_lower_rec_t) {
                .want = br->want,
                .out = (uint16_t)br->out.reg,
                .kind = MX_RESUME_VALUES,
                .has_cell_out = mx_lower_has_cell(l, (uint32_t)br->out.reg, br->want),
                .resume_at = l->at,
            });
        } else {
            rec = mx_lower_rec(l, (mx_lower_rec_t) {
                .want = br->want,
                .kind = MX_RESUME_VALUES,
                .resume_at = l->at,
            });
        }
        if (is_lua) {
            mx_code_call_lua_t op = { .hop = mx_lower_label(l, MX_HOP_CALL_LUA), .fn = (uint32_t)fn.reg, .shift = l->frame + 2, .room = UINT32_MAX, .n = (uint16_t)n, .is_spread = is_spread, .rec = rec };
            MX_LOWER_OP(l, op);
            mx_lower_args(l, args, 1, nargs);
        } else {
            mx_kind_t fk = mx_lower_kind(l, fn);
            bool is_callable = fn.type == MX_IR_ARG_TYPE_REG && !is_spread && !is_tail && (fk == l->vm->kinds.table || fk == l->vm->kinds.udata);
            mx_hop_t hop;
            if (is_callable) {
                hop = MX_HOP_CALL_META;
            } else {
                hop = MX_HOP_CALL;
            }
            mx_code_call_t op = { .hop = mx_lower_label(l, hop), .fn = mx_lower_arg(l, fn), .n = (uint16_t)n, .is_spread = is_spread, .rec = rec };
            MX_LOWER_OP(l, op);
            mx_lower_args(l, args, 1, nargs);
            if (is_callable) {
                mx_code_way_t ways[2] = {};
                mx_lower_put(l, ways, sizeof(ways));
            }
        }
    }
}

void mx_lower_return(mx_lower_t *l, mx_ir_arg_t *args, uint32_t nargs) {
    mx_lower_close_all(l);
    bool is_spread = nargs > 0 && args[nargs - 1].type == MX_IR_ARG_TYPE_SPREAD;
    if (nargs == 0) {
        mx_code_t op = { .hop = mx_lower_label(l, MX_HOP_RETURN0) };
        MX_LOWER_OP(l, op);
    } else if (nargs == 1 && !is_spread) {
        mx_code_return1_t op = { .hop = mx_lower_label(l, MX_HOP_RETURN1), .v = mx_lower_arg(l, args[0]) };
        const mx_code_move_i_t *move = (const void *)l->last_at;
        if (l->vm->jit.mem == NULL && move != NULL && args[0].type == MX_IR_ARG_TYPE_REG && move->hop == mx_lower_label(l, MX_HOP_MOVE_I) && move->out == args[0].reg) {
            op.v = (mx_code_arg_t) { .value = move->bits, .tag = op.v.tag | 1 };
            l->w = l->last_at;
        }
        MX_LOWER_OP(l, op);
    } else {
        uint32_t n;
        if (is_spread) {
            n = nargs - 1;
        } else {
            n = nargs;
        }
        mx_code_return_t op = { .hop = mx_lower_label(l, MX_HOP_RETURN), .n = (uint16_t)n, .is_spread = is_spread };
        MX_LOWER_OP(l, op);
        mx_lower_args(l, args, 0, nargs);
    }
}

void *mx_lower_take_get(mx_lower_t *l, size_t full, size_t plain) {
    if (l->vm->jit.mem != NULL) {
        return mx_lower_take(l, full);
    } else {
        return mx_lower_take(l, plain);
    }
}

void mx_lower_put_ways(mx_lower_t *l) {
    if (l->vm->jit.mem != NULL) {
        mx_code_way_t ways[2] = {};
        mx_lower_put(l, ways, sizeof(ways));
    }
}

void mx_lower_table_get(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t *args) {
    const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
        .want = 1,
        .out = (uint16_t)br->out.reg,
        .kind = MX_RESUME_VALUES,
        .meta = MX_OP_GET,
        .has_cell_out = mx_lower_has_cell(l, (uint32_t)br->out.reg, 1),
        .is_meta = true,
        .resume_at = l->at,
    });
    mx_kind_t tk = mx_lower_kind(l, args[0]);
    mx_kind_t kk = mx_lower_kind(l, args[1]);
    bool is_table = args[0].type == MX_IR_ARG_TYPE_REG && tk == l->vm->kinds.table;
    uint32_t out = (uint32_t)br->out.reg;
    if (is_table && args[1].type == MX_IR_ARG_TYPE_LIT && kk == MX_KIND_STRING) {
        mx_code_get_sk_t *op = mx_lower_take_get(l, sizeof(mx_code_get_sk_t), MX_CODE_GET_SK_PLAIN);
        op->hop = mx_lower_label(l, MX_HOP_TABLE_GET_SK);
        op->out = out;
        op->t = (uint32_t)args[0].reg;
        op->key = args[1].lit.val.bits;
        op->rec = rec;
        op->slot = UINT32_MAX;
        op->alt = UINT32_MAX;
        op->kinds = UINT32_MAX;
        op->room = UINT8_MAX;
        op->hot.code = NULL;
        op->hot.kind = MX_KIND_MIXED;
        op->hot.alt_kind = MX_KIND_MIXED;
        op->hot.alt_code = NULL;
        if (l->vm->jit.mem != NULL) {
            op->chains = NULL;
            op->ways = NULL;
            op->in = (mx_code_class_t) {};
            op->notes = MX_CODE_CHAIN_NOTES;
        }
    } else if (args[0].type == MX_IR_ARG_TYPE_REG && tk < MX_KIND_FIRST_DATA && mx_obj_is_table(l->vm->kinds.ptr[tk].get_methods) && args[1].type == MX_IR_ARG_TYPE_LIT && kk == MX_KIND_STRING) {
        mx_code_method_get_t op = { .hop = mx_lower_label(l, MX_HOP_METHOD_GET_SK), .out = out, .t = (uint32_t)args[0].reg, .key = args[1].lit.val.bits, .rec = rec, .slot = UINT32_MAX, .kind = tk, .hot = mx_lower_hot() };
        MX_LOWER_OP(l, op);
    } else if (is_table && kk == MX_KIND_INT && args[1].type == MX_IR_ARG_TYPE_REG) {
        mx_code_get_ir_t *op = mx_lower_take_get(l, sizeof(mx_code_get_ir_t), MX_CODE_GET_IR_PLAIN);
        op->hop = mx_lower_label(l, MX_HOP_TABLE_GET_IR);
        op->out = out;
        op->t = (uint32_t)args[0].reg;
        op->k = (uint32_t)args[1].reg;
        op->rec = rec;
        op->hot = mx_lower_hot();
        if (l->vm->jit.mem != NULL) {
            op->ways = NULL;
            op->array = MX_CODE_ARRAY_TYPED;
        }
    } else if (is_table && kk == MX_KIND_INT) {
        mx_code_get_ik_t *op = mx_lower_take_get(l, sizeof(mx_code_get_ik_t), MX_CODE_GET_IK_PLAIN);
        op->hop = mx_lower_label(l, MX_HOP_TABLE_GET_IK);
        op->out = out;
        op->t = (uint32_t)args[0].reg;
        op->k = mx_obj_get_int(args[1].lit);
        op->rec = rec;
        op->hot = mx_lower_hot();
        if (l->vm->jit.mem != NULL) {
            op->ways = NULL;
            op->array = MX_CODE_ARRAY_TYPED;
        }
    } else {
        mx_code_get_t op = { .hop = mx_lower_label(l, MX_HOP_TABLE_GET), .out = out, .t = mx_lower_arg(l, args[0]), .k = mx_lower_arg(l, args[1]), .rec = rec, .hot = mx_lower_hot() };
        MX_LOWER_OP(l, op);
    }
}

void mx_lower_branch(mx_lower_t *l, mx_ir_term_t *br, mx_ir_branch_args_t *decoded) {
    mx_ir_arg_t *args = decoded->args;
    uint32_t nargs = decoded->n;
    switch (br->op) {
        case MX_IR_BRANCH_OPCODE_BOOL: {
            mx_kind_t kind = mx_lower_kind(l, args[0]);
            if (kind == MX_KIND_NIL) {
                mx_lower_goto(l, br->targets[1]);
            } else if (kind != MX_KIND_BOOLEAN) {
                mx_lower_goto(l, br->targets[0]);
            } else if (args[0].type == MX_IR_ARG_TYPE_LIT && mx_obj_get_boolean(args[0].lit)) {
                mx_lower_goto(l, br->targets[0]);
            } else if (args[0].type == MX_IR_ARG_TYPE_LIT) {
                mx_lower_goto(l, br->targets[1]);
            } else {
                mx_code_br_t op = {
                    .hop = mx_lower_label(l, MX_HOP_BR_BOOL),
                    .edges = { { .block = br->targets[0] }, { .block = br->targets[1] } },
                    .a = (uint32_t)args[0].reg,
                };
                MX_LOWER_OP(l, op);
            }
            break;
        }
        case MX_IR_BRANCH_OPCODE_IF_LT:
        case MX_IR_BRANCH_OPCODE_IF_LE:
        case MX_IR_BRANCH_OPCODE_IF_EQ: {
            mx_lower_compare(l, br, args[0], args[1]);
            break;
        }
        case MX_IR_BRANCH_OPCODE_RETURN: {
            if (l->is_hooked) {
                mx_lower_hook(l, MX_HOOK_EVENT_STEP);
                mx_lower_hook(l, MX_HOOK_EVENT_RETURN);
            }
            mx_lower_return(l, args, nargs);
            break;
        }
        case MX_IR_BRANCH_OPCODE_UPVAL_GET: {
            const mx_resume_t *rec = mx_lower_rec(l, (mx_lower_rec_t) {
                .want = 1,
                .out = (uint16_t)br->out.reg,
                .kind = MX_RESUME_VALUES,
                .has_cell_out = mx_lower_has_cell(l, (uint32_t)br->out.reg, 1),
                .resume_at = l->at,
            });
            uint32_t index = (uint32_t)mx_obj_get_int(args[0].lit);
            mx_kind_t *seen = &l->block->func->upval_seen[index];
            if (*seen == MX_KIND_MIXED) {
                seen = NULL;
            }
            mx_code_upval_get_t op = { .hop = mx_lower_label(l, MX_HOP_UPVAL_GET), .out = (uint32_t)br->out.reg, .index = index, .rec = rec, .seen = seen, .hot = mx_lower_hot() };
            MX_LOWER_OP(l, op);
            break;
        }
        case MX_IR_BRANCH_OPCODE_TABLE_GET: {
            mx_lower_table_get(l, br, args);
            break;
        }
        case MX_IR_BRANCH_OPCODE_CALL: {
            mx_lower_call(l, br, args, nargs);
            break;
        }
        case MX_IR_BRANCH_OPCODE_IF_INT: {
            mx_lower_goto(l, mx_lower_fixed_target(l, br, decoded));
            break;
        }
        default: {
            mx_lower_goto(l, br->targets[0]);
            break;
        }
    }
}

bool mx_lower_is_jump(const mx_ir_block_t *block) {
    if (block->branch_op != MX_IR_BRANCH_OPCODE_JUMP) {
        return false;
    } else {
        mx_ir_cursor_t cur;
        cur.off = 0;
        mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
        while (step.is_valid && step.instr.op == MX_IR_INSTR_OPCODE_KEEP) {
            step = mx_ir_block_next(block, block->code_len, &cur);
        }
        return !step.is_valid;
    }
}

mx_ir_block_t *mx_lower_thread(mx_ir_block_t *target) {
    mx_ir_block_t *at = target;
    for (uint32_t i = 0; i < MX_LOWER_CHAIN_MAX && at != NULL && mx_lower_is_jump(at); i++) {
        at = mx_ir_block_target(at, 0);
    }
    return at;
}

bool mx_lower_chain(mx_lower_t *l, mx_ir_block_t *target) {
    if (target == NULL || target->is_func || target->id < l->block->id || l->nvisited >= MX_LOWER_CHAIN_MAX) {
        return false;
    }
    for (uint32_t i = 0; i < l->nvisited; i++) {
        if (l->visited[i] == target) {
            return false;
        }
    }
    l->visited[l->nvisited] = target;
    l->nvisited += 1;
    l->block = target;
    l->at = 0;
    return true;
}

mx_kind_t mx_lower_guard_kind(const mx_lower_t *l, uint32_t index) {
    if (!l->is_filling) {
        return l->block->func->upval_seen[index];
    } else {
        const mx_code_upval_guard_t *made = (const void *)mx_lower_made(l);
        void *const *hops = l->vm->hops;
        if (made->hop == hops[MX_HOP_UPVAL_GUARD] || made->hop == hops[MX_HOP_UPVAL_GUARD_PAIR] || made->hop == hops[MX_HOP_UPVAL_GUARD_CALL]) {
            return made->kind;
        } else {
            return MX_KIND_NIL;
        }
    }
}

bool mx_lower_guard(mx_lower_t *l, mx_ir_term_t *br, const mx_ir_branch_args_t *decoded) {
    uint32_t index = (uint32_t)mx_obj_get_int(decoded->args[0].lit);
    mx_kind_t seen = mx_lower_guard_kind(l, index);
    mx_ir_block_t *target = br->targets[0];
    bool is_chainable = target != NULL && !target->is_func && l->nvisited < MX_LOWER_CHAIN_MAX;
    for (uint32_t i = 0; i < l->nvisited && is_chainable; i++) {
        if (l->visited[i] == target) {
            is_chainable = false;
        }
    }
    if (seen == MX_KIND_NIL || seen == MX_KIND_MIXED || !is_chainable) {
        return false;
    }
    mx_lower_rec_t init = {
        .want = 1,
        .out = (uint16_t)br->out.reg,
        .kind = MX_RESUME_VALUES,
        .has_cell_out = mx_lower_has_cell(l, (uint32_t)br->out.reg, 1),
        .resume_at = l->at,
    };
    mx_code_upval_guard_t op = { .hop = mx_lower_label(l, MX_HOP_UPVAL_GUARD), .out = (uint32_t)br->out.reg, .index = index, .kind = seen };
    size_t prev_at = mx_lower_last_off(l);
    size_t op_at = (size_t)(l->w - l->start);
    mx_lower_late(l, init,offsetof(mx_code_upval_guard_t, late));
    MX_LOWER_OP(l, op);
    mx_lower_fuse_guard(l, prev_at, op_at);
    mx_lower_write(l, (uint32_t)br->out.reg, seen);
    mx_lower_chain(l, target);
    return true;
}

bool mx_lower_is_bare(const mx_ir_block_t *block) {
    mx_ir_cursor_t cur;
    cur.off = 0;
    mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
    while (step.is_valid && (step.instr.op == MX_IR_INSTR_OPCODE_KEEP || step.instr.op == MX_IR_INSTR_OPCODE_LINE)) {
        step = mx_ir_block_next(block, block->code_len, &cur);
    }
    return !step.is_valid;
}

bool mx_lower_is_read(const mx_ir_block_t *block, uint32_t reg) {
    return block == NULL || mx_ir_live_test(mx_ir_block_live(block), reg);
}

bool mx_lower_test(mx_lower_t *l, const mx_ir_term_t *get, const mx_ir_branch_args_t *decoded) {
    const mx_ir_block_t *block = get->targets[0];
    uint32_t reg = (uint32_t)get->out.reg;
    if (l->vm->jit.mem != NULL || l->is_hooked || block == NULL || block->is_func || block->branch_op != MX_IR_BRANCH_OPCODE_BOOL || !mx_lower_is_bare(block) || mx_lower_has_cell(l, reg, 1)) {
        return false;
    }
    mx_ir_term_t br = mx_ir_block_branch(block);
    mx_ir_arg_t tested;
    mx_ir_arg_take(&tested, br.args_enc, br.words);
    if (tested.type != MX_IR_ARG_TYPE_REG || tested.reg != reg ||mx_lower_is_read(br.targets[0], reg) || mx_lower_is_read(br.targets[1], reg)) {
        return false;
    }
    bool leaves_on = br.targets[1]->id < br.targets[0]->id;
    mx_ir_block_t *side = br.targets[!leaves_on];
    if (!mx_lower_chain(l, br.targets[leaves_on])) {
        return false;
    }
    mx_lower_write(l, reg, MX_KIND_NIL);
    mx_code_upval_test_t op = {
        .hop = mx_lower_label(l, MX_HOP_UPVAL_TEST),
        .index = (uint32_t)mx_obj_get_int(decoded->args[0].lit),
        .leaves_on = leaves_on,
        .exit = mx_lower_exit(l, side),
    };
    MX_LOWER_OP(l, op);
    return true;
}

mx_code_exit_t mx_lower_exit(mx_lower_t *l, mx_ir_block_t *target) {
    if (l->is_filling) {
        return (mx_code_exit_t) {};
    } else {
        mx_lower_snap_t snap = mx_lower_snapshot(l);
        mx_code_side_t *side = mx_arena_alloc_back(&target->func->unit->arena, sizeof(mx_code_side_t));
        *side = (mx_code_side_t) { .block = target, .kinds = snap.kinds, .nkinds = snap.nkinds };
        return (mx_code_exit_t) { .side = side };
    }
}

bool mx_lower_is_text(mx_ir_arg_t arg) {
    return arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_string(arg.lit) && mx_obj_get_string_raw(arg.lit)->is_interned;
}

bool mx_lower_match(mx_lower_t *l, const mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b) {
    if (l->vm->jit.mem != NULL || l->is_hooked || a.type != MX_IR_ARG_TYPE_REG || !mx_lower_is_text(b)) {
        return false;
    }
    mx_code_match_way_t ways[MX_LOWER_MATCH_MAX];
    ways[0] = (mx_code_match_way_t) { .key = b.lit.val.bits, .exit = mx_lower_exit(l, br->targets[0]) };
    uint32_t n = 1;
    mx_ir_block_t *other = br->targets[1];
    bool is_more = true;
    while (is_more && n < MX_LOWER_MATCH_MAX) {
        is_more = other->branch_op == MX_IR_BRANCH_OPCODE_IF_EQ && !other->is_head && mx_lower_is_bare(other);
        if (is_more) {
            mx_ir_term_t next = mx_ir_block_branch(other);
            mx_ir_arg_t args[2];
            mx_ir_arg_take(&args[1], mx_ir_arg_take(&args[0], next.args_enc, next.words), next.words);
            is_more = args[0].type == MX_IR_ARG_TYPE_REG && args[0].reg == a.reg && mx_lower_is_text(args[1]);
            if (is_more) {
                ways[n] = (mx_code_match_way_t) { .key = args[1].lit.val.bits, .exit = mx_lower_exit(l, next.targets[0]) };
                n += 1;
                other = next.targets[1];
            }
        }
    }
    if (n == 1) {
        return false;
    } else {
        mx_code_match_t op = { .hop = mx_lower_label(l, MX_HOP_MATCH_STR), .a = (uint32_t)a.reg, .n = n, .other = mx_lower_exit(l, other) };
        MX_LOWER_OP(l, op);
        mx_lower_put(l, ways, sizeof(mx_code_match_way_t) * n);
        return true;
    }
}

void mx_lower_fuse_guard(mx_lower_t *l, size_t prev_at, size_t op_at) {
    void *const *hops = l->vm->hops;
    mx_code_t *guard = (mx_code_t *)(void *)(l->start + prev_at);
    if (l->vm->jit.mem == NULL && op_at - prev_at == sizeof(mx_code_upval_guard_t) && guard->hop == hops[MX_HOP_UPVAL_GUARD]) {
        void *next = mx_code_hop(l->start + op_at);
        if (next == hops[MX_HOP_UPVAL_GUARD]) {
            guard->hop = hops[MX_HOP_UPVAL_GUARD_PAIR];
        } else if (next == hops[MX_HOP_CALL_LUA]) {
            guard->hop = hops[MX_HOP_UPVAL_GUARD_CALL];
        }
    }
}

bool mx_lower_step(mx_lower_t *l, const mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b) {
    mx_ir_block_t *block = br->targets[1];
    if (l->vm->jit.mem != NULL || l->is_hooked || a.type != MX_IR_ARG_TYPE_REG || (block->branch_op != MX_IR_BRANCH_OPCODE_JUMP && block->branch_op != MX_IR_BRANCH_OPCODE_FALL)) {
        return false;
    }
    mx_ir_cursor_t cur;
    cur.off = 0;
    mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
    if (!step.is_valid || cur.off != block->code_len || step.instr.op != MX_IR_INSTR_OPCODE_ADD) {
        return false;
    }
    mx_ir_arg_t reg = step.instr.args[0];
    mx_ir_arg_t by = step.instr.args[1];
    if (reg.type != MX_IR_ARG_TYPE_REG || reg.reg != step.instr.out.reg || l->types[reg.reg] != MX_KIND_INT || by.type != MX_IR_ARG_TYPE_LIT || !mx_obj_is_int(by.lit)) {
        return false;
    }
    mx_code_step_t op = {
        .hop = mx_lower_label(l, MX_HOP_STEP_RR),
        .a = (uint32_t)a.reg,
        .reg = (uint32_t)reg.reg,
        .b = b.reg,
        .by = mx_obj_get_int(by.lit),
        .next = mx_lower_exit(l, mx_ir_block_target(block, 0)),
        .done = mx_lower_exit(l, br->targets[0]),
    };
    if (b.type == MX_IR_ARG_TYPE_LIT) {
        op.hop = mx_lower_label(l, MX_HOP_STEP_RI);
        op.b = b.lit.val.bits;
    }
    MX_LOWER_OP(l, op);
    return true;
}

bool mx_lower_is_idle_close(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded) {
    const mx_ir_arg_t *fn = &decoded->args[0];
    if (br->op != MX_IR_BRANCH_OPCODE_CALL || l->is_hooked || br->targets[0] == NULL || decoded->n < 2 || fn->type != MX_IR_ARG_TYPE_LIT || !mx_obj_is_ffi(fn->lit)) {
        return false;
    } else {
        mx_ffi_t *call = mx_obj_get_ffi(fn->lit);
        return (call == mx_prim_close_check || call == mx_prim_close_call) && decoded->args[1].type != MX_IR_ARG_TYPE_SPREAD && mx_lower_kind(l, decoded->args[1]) == MX_KIND_NIL;
    }
}

bool mx_lower_is_unit_step(mx_ir_arg_t arg) {
    return arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(arg.lit) && (mx_obj_get_int(arg.lit) == 1 || mx_obj_get_int(arg.lit) == -1);
}

bool mx_lower_is_idle_prep(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded) {
    const mx_ir_arg_t *args = decoded->args;
    if (br->op != MX_IR_BRANCH_OPCODE_CALL || l->is_hooked || br->targets[0] == NULL || br->want != 1 || br->out.type != MX_IR_ARG_TYPE_REG || args[0].type != MX_IR_ARG_TYPE_LIT || !mx_obj_is_ffi(args[0].lit)) {
        return false;
    } else {
        mx_ffi_t *call = mx_obj_get_ffi(args[0].lit);
        bool is_initial = call == mx_prim_forprep_initial && decoded->n == 3;
        bool is_limit = call == mx_prim_forprep_limit && decoded->n == 4 && mx_lower_is_unit_step(args[3]);
        return (is_initial || is_limit) && mx_lower_kind(l, args[1]) == MX_KIND_INT && mx_lower_kind(l, args[2]) == MX_KIND_INT;
    }
}

void mx_lower_prep(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded) {
    mx_ir_arg_t from = decoded->args[1];
    uint32_t out = (uint32_t)br->out.reg;
    if (from.type == MX_IR_ARG_TYPE_LIT) {
        mx_lower_move_i(l, out, from.lit);
    } else if (from.reg != out) {
        mx_code_rr_t op = { .hop = mx_lower_label(l, MX_HOP_MOVE_R), .out = out, .a = (uint32_t)from.reg };
        MX_LOWER_OP(l, op);
    }
    mx_lower_write(l, out, MX_KIND_INT);
}

mx_ir_block_t *mx_lower_fixed_target(mx_lower_t *l, mx_ir_term_t *br, const mx_ir_branch_args_t *decoded) {
    if (mx_lower_is_idle_close(l, br, decoded) || mx_lower_is_idle_prep(l, br, decoded)) {
        return br->targets[0];
    } else if (br->op != MX_IR_BRANCH_OPCODE_BOOL && br->op != MX_IR_BRANCH_OPCODE_IF_EQ && br->op != MX_IR_BRANCH_OPCODE_IF_INT) {
        return NULL;
    }
    mx_kind_t ka = mx_lower_kind(l, decoded->args[0]);
    if (br->op == MX_IR_BRANCH_OPCODE_IF_INT) {
        return br->targets[ka != MX_KIND_INT];
    } else if (br->op == MX_IR_BRANCH_OPCODE_BOOL && ka == MX_KIND_NIL) {
        return br->targets[1];
    } else if (br->op == MX_IR_BRANCH_OPCODE_BOOL && ka != MX_KIND_BOOLEAN) {
        return br->targets[0];
    } else if (br->op == MX_IR_BRANCH_OPCODE_BOOL && decoded->args[0].type == MX_IR_ARG_TYPE_LIT) {
        return br->targets[!mx_obj_get_boolean(decoded->args[0].lit)];
    } else if (br->op == MX_IR_BRANCH_OPCODE_BOOL) {
        return NULL;
    }
    mx_kind_t kb = mx_lower_kind(l, decoded->args[1]);
    if ((mx_kind_is_number(ka) && mx_kind_is_number(kb)) || (ka == MX_KIND_STRING && kb == MX_KIND_STRING)) {
        return NULL;
    } else if (ka != kb && (ka < MX_KIND_FIRST_DATA || kb < MX_KIND_FIRST_DATA)) {
        return br->targets[1];
    } else if (ka == MX_KIND_NIL) {
        return br->targets[0];
    } else {
        return NULL;
    }
}

size_t mx_lower_last_off(const mx_lower_t *l) {
    if (l->last_at == NULL) {
        return (size_t)(l->w - l->start);
    } else {
        return (size_t)(l->last_at - l->start);
    }
}

void mx_lower_try_fuse(mx_lower_t *l, size_t prev_at, size_t br_at) {
    uint8_t *last = l->start + prev_at;
    void *const *hops = l->vm->hops;
    if (br_at - prev_at == sizeof(mx_code_rri_t) && mx_code_hop(last) == hops[MX_HOP_ADD_I64_RI]) {
        void *br = mx_code_hop(l->start + br_at);
        mx_hop_t fused;
        if (br == hops[MX_HOP_BR_LT_I64_RR]) {
            fused = MX_HOP_ADD_I64_RI_BR_LT_RR;
        } else if (br == hops[MX_HOP_BR_LT_I64_RI]) {
            fused = MX_HOP_ADD_I64_RI_BR_LT_RI;
        } else if (br == hops[MX_HOP_BR_LE_I64_RR]) {
            fused = MX_HOP_ADD_I64_RI_BR_LE_RR;
        } else if (br == hops[MX_HOP_BR_LE_I64_RI]) {
            fused = MX_HOP_ADD_I64_RI_BR_LE_RI;
        } else if (br == hops[MX_HOP_BR_EQ_I64_RR]) {
            fused = MX_HOP_ADD_I64_RI_BR_EQ_RR;
        } else if (br == hops[MX_HOP_BR_EQ_I64_RI]) {
            fused = MX_HOP_ADD_I64_RI_BR_EQ_RI;
        } else if (br == hops[MX_HOP_GOTO]) {
            fused = MX_HOP_ADD_I64_RI_GOTO;
        } else {
            fused = MX_HOP_ADD_I64_RI;
        }
        ((mx_code_t *)(void *)last)->hop = hops[fused];
    } else if (l->vm->jit.mem == NULL && br_at - prev_at == sizeof(mx_code_rrr_t) && mx_code_hop(l->start + br_at) == hops[MX_HOP_GOTO]) {
        mx_code_t *add = (mx_code_t *)(void *)last;
        if (add->hop == hops[MX_HOP_ADD_I64_RR]) {
            add->hop = hops[MX_HOP_ADD_I64_RR_GOTO];
        } else if (add->hop == hops[MX_HOP_ADD_F64_RR]) {
            add->hop = hops[MX_HOP_ADD_F64_RR_GOTO];
        }
    }
}

bool mx_lower_has_cells(const mx_lower_t *l) {
    for (uint32_t r = 0; r < l->nregs; r++) {
        if (mx_kind_is_cell(l->types[r])) {
            return true;
        }
    }
    return false;
}

bool mx_lower_seam(mx_lower_t *l, uint32_t out, const mx_kind_t *kinds, uint32_t n) {
    l->visited[0] = l->block;
    l->nvisited = 1;
    if (!mx_lower_chain(l, mx_ir_block_target(l->block, 0))) {
        return false;
    } else {
        mx_code_seam_t seam = { .rb = l->rb };
        for (uint32_t i = 0; i < n; i++) {
            seam.kinds[i] = kinds[i];
            mx_lower_write(l, out + i, kinds[i]);
        }
        mx_version_kinds_prune(l->types, l->nregs, l->block);
        l->is_snap_stale = true;
        mx_lower_put(l, &seam, sizeof(seam));
        mx_lower_fresh_clear(l);
        l->last_at = NULL;
        return true;
    }
}

bool mx_lower_reseam(mx_lower_t *l, const mx_ir_term_t *br) {
    size_t at = (size_t)(l->w - l->start);
    if (!l->is_filling || at >= l->rb->code_len) {
        return false;
    } else {
        mx_kind_t kinds[MX_CODE_SEAM_MAX];
        memcpy(kinds, mx_lower_made(l) + offsetof(mx_code_seam_t, kinds), sizeof(kinds));
        uint32_t n;
        if (br->op != MX_IR_BRANCH_OPCODE_CALL) {
            n = 1;
        } else if (br->want == MX_IR_WANT_MULTI) {
            n = 0;
        } else {
            n = br->want;
        }
        return mx_lower_seam(l, (uint32_t)br->out.reg, kinds, n);
    }
}

uint8_t *mx_lower_extend(mx_t *vm, mx_version_t *rb, const uint8_t *at, const mx_resume_t *rec, const mx_kind_t *kinds, uint32_t n, bool is_resumed) {
    mx_lower_t *l = vm->lower_scratch.state;
    if (n > MX_CODE_SEAM_MAX || rec->has_cell_out) {
        return NULL;
    } else if (l->rb != rb || rb->is_hooked || vm->is_hooked || vm->jit.mem != NULL || rec->site != l->block || l->last_at == NULL || rb->code - sizeof(mx_version_t *) + (l->last_at - l->start) != at || rec->out + n > l->nregs || (is_resumed && mx_lower_has_cells(l))) {
        return NULL;
    }
    l->seam_at = (size_t)(l->w - l->start);
    if (!mx_lower_seam(l, rec->out, kinds, n)) {
        l->rb = NULL;
        return NULL;
    }
    size_t code_at = (size_t)(l->w - l->start);
    mx_lower_step_t step = mx_lower_block(l);
    while (step == MX_LOWER_STEP_CHAIN) {
        step = mx_lower_block(l);
    }
    if (l->has_failed) {
        l->rb = NULL;
        return NULL;
    } else {
        return rb->code - sizeof(mx_version_t *) + code_at;
    }
}

void mx_lower_outs(mx_lower_t *l) {
    if (l->is_last) {
        l->rb->out = NULL;
        l->rb->nout = 0;
    } else {
        mx_lower_snap_t snap = mx_lower_snapshot(l);
        l->rb->out = snap.kinds;
        l->rb->nout = snap.nkinds;
    }
}

void mx_lower_finish(mx_lower_t *l) {
    if (!l->is_filling && l->seam_at != 0) {
        mx_lower_finish_more(l);
    } else if (!l->is_filling) {
        mx_lower_finish_new(l);
    }
}

void mx_lower_finish_new(mx_lower_t *l) {
    mx_t *vm = l->vm;
    mx_version_t *rb = l->rb;
    mx_lower_outs(l);
    size_t used = (size_t)(l->w - l->start);
    uint8_t *stream;
    if (l->is_direct) {
        stream = l->start;
        mx_lower_close_room(l);
    } else {
        stream = mx_arena_alloc(&rb->block->func->unit->arena, used);
        memcpy(stream, l->start, used);
    }
    vm->arenas.code.hops += (uint32_t)used;
    memcpy(stream, &rb, sizeof(rb));
    rb->code = stream + sizeof(rb);
    rb->code_len = (uint32_t)used;
}

void mx_lower_finish_more(mx_lower_t *l) {
    mx_version_t *rb = l->rb;
    uint8_t *stream = rb->code - sizeof(rb);
    size_t used = (size_t)(l->w - l->start);
    if (l->is_direct) {
        mx_lower_outs(l);
        mx_lower_close_room(l);
        l->vm->arenas.code.hops += (uint32_t)(used - l->seam_at);
        rb->code_len = (uint32_t)used;
    } else if (!mx_arena_extend(&rb->block->func->unit->arena, stream, l->seam_at, used)) {
        l->has_failed = true;
    } else {
        mx_lower_outs(l);
        memcpy(stream + l->seam_at, l->start + l->seam_at, used - l->seam_at);
        l->vm->arenas.code.hops += (uint32_t)(used - l->seam_at);
        rb->code_len = (uint32_t)used;
    }
}

mx_lower_step_t mx_lower_block(mx_lower_t *l) {
    mx_ir_block_t *block = l->block;
    mx_ir_cursor_t cur;
    cur.off = l->at;
    while (cur.off < block->code_len) {
        mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
        mx_ir_op_t *in = &step.instr;
        l->site = l->at;
        l->next_at = cur.off;
        uint32_t nargs = in->nargs;
        bool is_untyped = in->op == MX_IR_INSTR_OPCODE_CLOSURE || in->op == MX_IR_INSTR_OPCODE_KEEP || in->op == MX_IR_INSTR_OPCODE_CLOSE;
        uint32_t unknown;
        if (is_untyped) {
            unknown = UINT32_MAX;
        } else {
            unknown = mx_lower_unknown_reg(l, in->args, nargs);
        }
        if (unknown != UINT32_MAX) {
            mx_lower_cell(l, unknown);
            mx_lower_finish(l);
            return MX_LOWER_STEP_FINISH;
        }
        if (l->needs_call_hook && in->op != MX_IR_INSTR_OPCODE_VARARGS) {
            l->needs_call_hook = false;
            mx_lower_hook(l, MX_HOOK_EVENT_CALL);
        }
        if (l->is_hooked && in->op != MX_IR_INSTR_OPCODE_KEEP && in->op != MX_IR_INSTR_OPCODE_VARARGS) {
            mx_lower_hook_step(l);
        }
        mx_kind_t a;
        if (nargs >= 1) {
            a = mx_lower_kind(l, in->args[0]);
        } else {
            a = MX_KIND_NIL;
        }
        mx_kind_t b;
        if (nargs >= 2) {
            b = mx_lower_kind(l, in->args[1]);
        } else {
            b = MX_KIND_NIL;
        }
        if (mx_lower_needs_meta(l, in, a, b)) {
            mx_lower_meta_op(l, mx_lower_op_of(in->op), in, nargs);
            mx_lower_finish(l);
            return MX_LOWER_STEP_FINISH;
        }
        mx_lower_instr(l, in);
        l->at = cur.off;
    }
    l->at = block->code_len;
    l->site = block->code_len;
    mx_ir_term_t br = mx_ir_block_branch(block);
    bool is_flow = br.op == MX_IR_BRANCH_OPCODE_FALL || br.op == MX_IR_BRANCH_OPCODE_JUMP;
    if (l->is_hooked && br.op == MX_IR_BRANCH_OPCODE_JUMP) {
        mx_lower_hook_step(l);
    }
    bool is_test = br.op >= MX_IR_BRANCH_OPCODE_JUMP && br.op <= MX_IR_BRANCH_OPCODE_IF_EQ;
    if (l->is_hooked && (is_test || br.op == MX_IR_BRANCH_OPCODE_IF_INT)) {
        for (uint32_t i = 0; i < 2; i++) {
            br.targets[i] = mx_lower_thread(br.targets[i]);
        }
    }
    if (is_flow && mx_lower_chain(l, br.targets[0])) {
        return MX_LOWER_STEP_CHAIN;
    } else if (is_flow && l->is_hooked) {
        mx_lower_goto(l, br.targets[0]);
        mx_lower_finish(l);
        return MX_LOWER_STEP_FINISH;
    } else if (is_flow) {
        size_t prev_at = mx_lower_last_off(l);
        size_t goto_at = (size_t)(l->w - l->start);
        mx_lower_goto(l, br.targets[0]);
        mx_lower_try_fuse(l, prev_at, goto_at);
        mx_lower_finish(l);
        return MX_LOWER_STEP_FINISH;
    } else {
        mx_ir_branch_args_t *decoded = &l->decoded;
        mx_ir_branch_args(&br, decoded);
        uint32_t unknown = mx_lower_unknown_reg(l, decoded->args, decoded->n);
        if (unknown != UINT32_MAX) {
            mx_lower_cell(l, unknown);
            mx_lower_finish(l);
            return MX_LOWER_STEP_FINISH;
        } else {
            if (l->needs_call_hook) {
                l->needs_call_hook = false;
                mx_lower_hook(l, MX_HOOK_EVENT_CALL);
            }
            if (l->is_hooked && br.op != MX_IR_BRANCH_OPCODE_RETURN) {
                mx_lower_hook_step(l);
            }
            bool is_prep = mx_lower_is_idle_prep(l, &br, decoded);
            mx_ir_block_t *fixed = mx_lower_fixed_target(l, &br, decoded);
            if (br.op == MX_IR_BRANCH_OPCODE_UPVAL_GET && (mx_lower_test(l, &br, decoded) || mx_lower_guard(l, &br, decoded))) {
                return MX_LOWER_STEP_CHAIN;
            } else if (fixed != NULL && mx_lower_chain(l, fixed)) {
                if (is_prep) {
                    mx_lower_prep(l, &br, decoded);
                }
                return MX_LOWER_STEP_CHAIN;
            } else {
                size_t prev_at = mx_lower_last_off(l);
                size_t br_at = (size_t)(l->w - l->start);
                mx_lower_branch(l, &br, decoded);
                if (mx_lower_reseam(l, &br)) {
                    return MX_LOWER_STEP_CHAIN;
                } else if (!l->is_hooked) {
                    mx_lower_try_fuse(l, prev_at, br_at);
                    mx_lower_fuse_guard(l, prev_at, br_at);
                }
                l->is_last = br.op == MX_IR_BRANCH_OPCODE_RETURN && l->vm->jit.mem == NULL;
                mx_lower_finish(l);
                return MX_LOWER_STEP_FINISH;
            }
        }
    }
}

void mx_lower_version(mx_t *vm, mx_version_t *rb) {
    mx_lower_run(vm, rb, false);
}

const mx_resume_t *mx_lower_late_rec(mx_t *vm, mx_version_t *rb, const uint8_t *at) {
    const mx_resume_t *rec;
    memcpy(&rec, at, sizeof(rec));
    if (rec == NULL) {
        mx_lower_run(vm, rb, true);
        memcpy(&rec, at, sizeof(rec));
    }
    return rec;
}

void mx_lower_run(mx_t *vm, mx_version_t *rb, bool is_filling) {
    uint32_t nregs = rb->block->func->nregs;
    if (vm->lower_scratch.cap < nregs) {
        vm->lower_scratch.cap = nregs * 2;
        mx_mem_free(vm->lower_scratch.types);
        mx_mem_free(vm->lower_scratch.fresh);
        vm->lower_scratch.types = mx_mem_alloc(sizeof(mx_kind_t) * vm->lower_scratch.cap);
        vm->lower_scratch.fresh = mx_mem_alloc(sizeof(bool) * vm->lower_scratch.cap);
    }
    memset(vm->lower_scratch.fresh, 0, sizeof(bool) * nregs);
    if (vm->code_scratch.cap == 0) {
        vm->code_scratch.cap = 8192;
        vm->code_scratch.ptr = mx_mem_alloc(vm->code_scratch.cap);
    }
    if (vm->lower_scratch.state == NULL) {
        vm->lower_scratch.state = mx_mem_alloc(sizeof(mx_lower_t));
    }
    mx_lower_t *l = vm->lower_scratch.state;
    l->vm = vm;
    l->rb = rb;
    l->types = vm->lower_scratch.types;
    l->fresh = vm->lower_scratch.fresh;
    l->block = rb->block;
    l->visited[0] = rb->block;
    l->is_direct = !is_filling && mx_lower_open(l);
    if (!l->is_direct) {
        l->start = vm->code_scratch.ptr;
        l->end = vm->code_scratch.ptr + vm->code_scratch.cap;
    }
    l->w = l->start + sizeof(mx_version_t *);
    l->last_at = NULL;
    l->snap = rb->kinds;
    l->nvisited = 1;
    l->nsnap = rb->nkinds;
    l->nregs = nregs;
    l->kslot = nregs;
    l->frame = rb->frame;
    l->at = rb->start_at;
    l->next_at = 0;
    l->site = 0;
    l->seam_at = 0;
    l->has_failed = false;
    l->is_snap_stale = false;
    l->has_fresh = false;
    l->is_last = false;
    l->is_filling = is_filling;
    l->is_hooked = rb->is_hooked;
    l->needs_call_hook = rb->is_hooked && rb->start_at == 0 && rb->block->is_func;
    if (rb->nkinds != 0) {
        memcpy(l->types, rb->kinds, sizeof(mx_kind_t) * rb->nkinds);
    }
    memset(l->types + rb->nkinds, MX_KIND_NIL, sizeof(mx_kind_t) * (nregs - rb->nkinds));
    if (vm->jit.mem != NULL) {
        mx_code_entry_t op = { .hop = mx_lower_label(l, MX_HOP_ENTRY), .entry = vm->jit.back, .count = 0 };
        MX_LOWER_OP(l, op);
    }
    mx_lower_step_t step = mx_lower_block(l);
    while (step == MX_LOWER_STEP_CHAIN) {
        step = mx_lower_block(l);
    }
    if (is_filling) {
        l->rb = NULL;
    }
}

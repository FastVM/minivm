
#include "opt.h"

mx_opt_loc_t mx_opt_loc(const mx_opt_t *o, uint32_t v) {
    mx_opt_loc_t loc = (mx_opt_loc_t) {};
    if (mx_opt_is_placed(o, v)) {
        loc = o->locs[mx_opt_class(o, v)];
    }
    if (loc.place == MX_OPT_PLACE_NONE) {
        loc.place = MX_OPT_PLACE_REMAT;
    }
    return loc;
}

bool mx_opt_is_mem(const mx_opt_loc_t *loc) {
    return loc->place == MX_OPT_PLACE_SPILL || loc->place == MX_OPT_PLACE_HOME;
}

mx_x64_reg_t mx_opt_loc_base(const mx_opt_loc_t *loc) {
    if (loc->place == MX_OPT_PLACE_HOME) {
        return MX_X64_RBX;
    } else {
        return MX_X64_R12;
    }
}

int32_t mx_opt_loc_disp(const mx_opt_loc_t *loc) {
    if (loc->place == MX_OPT_PLACE_HOME) {
        return mx_jit_disp(loc->at);
    } else {
        return (int32_t)(offsetof(mx_t, jit.spill) + loc->at * sizeof(uint64_t));
    }
}

bool mx_opt_loc_same(const mx_opt_loc_t *a, const mx_opt_loc_t *b) {
    return a->place == b->place && a->place != MX_OPT_PLACE_REMAT && a->at == b->at;
}

mx_x64_reg_t mx_opt_use_g(mx_opt_t *o, uint32_t v, mx_x64_reg_t scratch) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (loc.place == MX_OPT_PLACE_G) {
        return (mx_x64_reg_t)loc.at;
    } else if (loc.place == MX_OPT_PLACE_X) {
        mx_x64_movq_rx(&o->cc.hot, scratch, loc.at);
        return scratch;
    } else if (mx_opt_is_mem(&loc)) {
        mx_x64_load(&o->cc.hot, scratch, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc));
        return scratch;
    } else if (loc.place == MX_OPT_PLACE_CELL) {
        mx_x64_mov_ri(&o->cc.hot, scratch, o->vals[v].imm);
        mx_x64_load(&o->cc.hot, scratch, scratch, 0);
        return scratch;
    } else {
        mx_x64_mov_ri(&o->cc.hot, scratch, o->vals[v].imm);
        return scratch;
    }
}

uint32_t mx_opt_use_x(mx_opt_t *o, uint32_t v, uint32_t scratch) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (loc.place == MX_OPT_PLACE_X) {
        return loc.at;
    } else if (loc.place == MX_OPT_PLACE_G) {
        mx_x64_movq_xr(&o->cc.hot, scratch, (mx_x64_reg_t)loc.at);
        return scratch;
    } else if (mx_opt_is_mem(&loc)) {
        mx_x64_movsd_load(&o->cc.hot, scratch, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc));
        return scratch;
    } else {
        mx_jit_load_lit_x(&o->cc, scratch, o->vals[v].imm);
        return scratch;
    }
}

mx_x64_reg_t mx_opt_dst_g(const mx_opt_t *o, uint32_t v) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (loc.place == MX_OPT_PLACE_G) {
        return (mx_x64_reg_t)loc.at;
    } else {
        return MX_X64_RAX;
    }
}

uint32_t mx_opt_dst_x(const mx_opt_t *o, uint32_t v) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (loc.place == MX_OPT_PLACE_X) {
        return loc.at;
    } else {
        return MX_JIT_XMM_SCRATCH;
    }
}

void mx_opt_done_g(mx_opt_t *o, uint32_t v, mx_x64_reg_t r) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (mx_opt_is_mem(&loc)) {
        mx_x64_store(&o->cc.hot, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc), r);
    } else if (loc.place == MX_OPT_PLACE_G && loc.at != r) {
        mx_x64_mov_rr(&o->cc.hot, (mx_x64_reg_t)loc.at, r);
    }
}

void mx_opt_done_x(mx_opt_t *o, uint32_t v, uint32_t x) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (mx_opt_is_mem(&loc)) {
        mx_x64_movsd_store(&o->cc.hot, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc), x);
    }
}

void mx_opt_leave_at(mx_opt_t *o, mx_opt_exit_t exit) {
    if (o->nexits == MX_OPT_POINTS) {
        o->is_bad = true;
    } else {
        o->exits[o->nexits] = exit;
        o->nexits += 1;
    }
}

void mx_opt_fail(mx_opt_t *o, mx_x64_cc_t cc, uint32_t snap) {
    uint8_t *site = mx_jit_label(&o->cc.hot, cc);
    mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = snap, .to = MX_OPT_EXIT, .is_miss = true });
}

void mx_opt_fail_noted(mx_opt_t *o, const mx_opt_val_t *val, const mx_opt_mem_t *at) {
    if (val->top == 0) {
        mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    } else {
        mx_x64_t *cold = &o->cc.cold;
        mx_x64_reg_t ref = at->base;
        mx_opt_note_t *note = mx_arena_alloc(&o->rb->block->func->unit->arena, sizeof(mx_opt_note_t));
        *note = (mx_opt_note_t) { .ip = (uint8_t *)(uintptr_t)val->top, .block = val->site, .path = o->frames[val->frame].path, .key = val->imm, .next = note, .slot = val->extra, .disp = at->disp, .kind = val->kind, .op = val->op };
        const mx_opt_val_t *bound = &o->vals[val->c];
        if (val->op == MX_OPT_OP_GKEY) {
            note->group = val->a;
        } else if (val->op == MX_OPT_OP_GELEM && at->index == MX_JIT_NONE && bound->op == MX_OPT_OP_GCMP && mx_opt_is_const(o, bound->a)) {
            note->group = val->a;
            note->limit = (int32_t)(o->vals[bound->a].imm * sizeof(mx_obj_t));
        }
        if (o->notes != NULL) {
            note->next = o->notes->next;
            o->notes->next = note;
        }
        o->notes = note;
        mx_x64_patch(mx_jit_label(&o->cc.hot, MX_X64_CC_NE), cold->p);
        if (val->op == MX_OPT_OP_GELEM && at->index == MX_JIT_NONE) {
            mx_x64_lea(cold, MX_X64_RAX, at->base, at->disp);
            ref = MX_X64_RAX;
        } else if (val->op == MX_OPT_OP_GELEM) {
            mx_x64_lea_x(cold, MX_X64_RAX, at->base, at->index, at->disp);
            ref = MX_X64_RAX;
        }
        mx_x64_store(cold, MX_X64_R12, (int32_t)offsetof(mx_t, jit.miss_ref), ref);
        mx_x64_mov_ri(cold, MX_X64_RAX, (uint64_t)(uintptr_t)note);
        mx_x64_store(cold, MX_X64_R12, (int32_t)offsetof(mx_t, jit.miss_note), MX_X64_RAX);
        uint8_t *site = mx_jit_label_jmp(cold);
        mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = val->snap, .to = MX_OPT_EXIT, .is_miss = true });
    }
}

void mx_opt_goto(mx_opt_t *o, uint32_t to, uint8_t *site) {
    if (o->blocks[to].at != NULL) {
        mx_x64_patch(site, o->blocks[to].at);
    } else {
        mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .to = to });
    }
}

void mx_opt_cmp(mx_opt_t *o, uint32_t a, uint32_t b) {
    mx_x64_t *hot = &o->cc.hot;
    mx_opt_loc_t la = mx_opt_loc(o, a);
    mx_opt_loc_t lb = mx_opt_loc(o, b);
    bool is_imm = lb.place == MX_OPT_PLACE_REMAT && !o->vals[b].is_folded && mx_jit_fits32(o->vals[b].imm);
    if (o->vals[a].is_folded) {
        mx_opt_mem_t mem = mx_opt_mem_of(o, a);
        mx_x64_alu_mem_i(hot, MX_X64_ALU_CMP, mem.base, mem.index, mem.disp, (int32_t)o->vals[b].imm);
    } else if (o->vals[b].is_folded) {
        mx_opt_mem_t mem = mx_opt_mem_of(o, b);
        if (la.place == MX_OPT_PLACE_G && mem.index == MX_JIT_NONE) {
            mx_x64_alu_rm(hot, MX_X64_ALU_CMP, (mx_x64_reg_t)la.at, mem.base, mem.disp);
        } else if (la.place == MX_OPT_PLACE_G) {
            mx_x64_alu_rx(hot, MX_X64_ALU_CMP, (mx_x64_reg_t)la.at, mem.base, mem.index, mem.disp);
        } else {
            if (mem.index == MX_JIT_NONE) {
                mx_x64_load(hot, MX_X64_RAX, mem.base, mem.disp);
            } else {
                mx_x64_load_x(hot, MX_X64_RAX, mem.base, mem.index, mem.disp);
            }
            mx_x64_alu_rr(hot, MX_X64_ALU_CMP, mx_opt_use_g(o, a, MX_X64_RDX), MX_X64_RAX);
        }
    } else if (mx_opt_is_mem(&la) && is_imm) {
        mx_x64_cmp_mi(hot, mx_opt_loc_base(&la), mx_opt_loc_disp(&la), (int32_t)o->vals[b].imm);
    } else if (is_imm && o->vals[b].imm == 0) {
        mx_x64_reg_t ra = mx_opt_use_g(o, a, MX_X64_RAX);
        mx_x64_test_rr(hot, ra, ra);
    } else if (is_imm) {
        mx_x64_alu_ri(hot, MX_X64_ALU_CMP, mx_opt_use_g(o, a, MX_X64_RAX), (int32_t)o->vals[b].imm);
    } else if (mx_opt_is_mem(&lb)) {
        mx_x64_alu_rm(hot, MX_X64_ALU_CMP, mx_opt_use_g(o, a, MX_X64_RAX), mx_opt_loc_base(&lb), mx_opt_loc_disp(&lb));
    } else {
        mx_x64_reg_t rb = mx_opt_use_g(o, b, MX_X64_RDX);
        mx_x64_alu_rr(hot, MX_X64_ALU_CMP, mx_opt_use_g(o, a, MX_X64_RAX), rb);
    }
}

mx_x64_alu_t mx_opt_alu_of(mx_opt_op_t op) {
    if (op == MX_OPT_OP_ADD) {
        return MX_X64_ALU_ADD;
    } else if (op == MX_OPT_OP_SUB) {
        return MX_X64_ALU_SUB;
    } else if (op == MX_OPT_OP_AND) {
        return MX_X64_ALU_AND;
    } else if (op == MX_OPT_OP_OR) {
        return MX_X64_ALU_OR;
    } else {
        return MX_X64_ALU_XOR;
    }
}

mx_opt_mem_t mx_opt_mem_of(mx_opt_t *o, uint32_t load) {
    const mx_opt_val_t *val = &o->vals[load];
    const mx_opt_val_t *at = &o->vals[val->b];
    mx_x64_reg_t base = mx_opt_use_g(o, val->a, MX_X64_RAX);
    int64_t whole = ((int64_t)val->imm + (int64_t)at->imm) * (int64_t)sizeof(mx_val_t);
    if (val->op == MX_OPT_OP_SLOAD) {
        return (mx_opt_mem_t) { .base = base, .index = MX_JIT_NONE, .disp = (int32_t)(val->extra * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val)) };
    } else if (at->op == MX_OPT_OP_CONST && mx_jit_fits32(at->imm) && mx_jit_fits32((uint64_t)whole)) {
        return (mx_opt_mem_t) { .base = base, .index = MX_JIT_NONE, .disp = (int32_t)whole };
    } else {
        return (mx_opt_mem_t) { .base = base, .index = mx_opt_use_g(o, val->b, MX_X64_RDX), .disp = (int32_t)((int64_t)val->imm * (int64_t)sizeof(mx_val_t)) };
    }
}

void mx_opt_emit_lea(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_opt_val_t *shl = &o->vals[val->b];
    uint64_t count = o->vals[shl->b].imm;
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
    mx_x64_reg_t ri = mx_opt_use_g(o, shl->a, MX_X64_RDX);
    hot->is_narrow = !val->is_full;
    if (count == 1) {
        mx_x64_lea_x2(hot, d, ra, ri, 0);
    } else if (count == 2) {
        mx_x64_lea_x4(hot, d, ra, ri, 0);
    } else {
        mx_x64_lea_x(hot, d, ra, ri, 0);
    }
    hot->is_narrow = false;
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_andn(mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
    mx_x64_reg_t rn = mx_opt_use_g(o, o->vals[val->b].a, MX_X64_RDX);
    mx_x64_andn(&o->cc.hot, val->is_full, d, rn, ra);
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_rmw(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    uint32_t from = val->c;
    if (val->op == MX_OPT_OP_SSTORE) {
        from = val->b;
    }
    const mx_opt_val_t *alu = &o->vals[from];
    const mx_opt_val_t *other = &o->vals[alu->a];
    mx_opt_loc_t loc = mx_opt_loc(o, alu->a);
    mx_opt_mem_t mem = mx_opt_mem_of(o, alu->b);
    if (other->op == MX_OPT_OP_CONST && mx_jit_fits32(other->imm)) {
        mx_x64_alu_mem_i(hot, mx_opt_alu_of(alu->op), mem.base, mem.index, mem.disp, (int32_t)other->imm);
    } else {
        if (loc.place != MX_OPT_PLACE_G && mem.index != MX_JIT_NONE) {
            mx_x64_lea_x(hot, MX_X64_RAX, mem.base, mem.index, mem.disp);
            mem = (mx_opt_mem_t) { .base = MX_X64_RAX, .index = MX_JIT_NONE };
        }
        mx_x64_reg_t r = mx_opt_use_g(o, alu->a, MX_X64_RDX);
        mx_x64_alu_mem(hot, mx_opt_alu_of(alu->op), mem.base, mem.index, mem.disp, r);
    }
}

void mx_opt_emit_alu_mem(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_opt_mem_t mem = mx_opt_mem_of(o, val->b);
    mx_opt_loc_t la = mx_opt_loc(o, val->a);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    bool is_same = la.place == MX_OPT_PLACE_G && la.at == d;
    if (!is_same && (d == mem.base || d == mem.index)) {
        if (mem.index == MX_JIT_NONE) {
            mx_x64_load(hot, MX_X64_RAX, mem.base, mem.disp);
        } else {
            mx_x64_load_x(hot, MX_X64_RAX, mem.base, mem.index, mem.disp);
        }
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RDX);
        if (ra != MX_X64_RDX) {
            mx_x64_mov_rr(hot, MX_X64_RDX, ra);
        }
        hot->is_narrow = !val->is_full;
        if (val->op == MX_OPT_OP_MUL) {
            mx_x64_imul_rr(hot, MX_X64_RDX, MX_X64_RAX);
        } else {
            mx_x64_alu_rr(hot, mx_opt_alu_of(val->op), MX_X64_RDX, MX_X64_RAX);
        }
        hot->is_narrow = false;
        mx_opt_done_g(o, v, MX_X64_RDX);
    } else {
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, d);
        if (ra != d) {
            mx_x64_mov_rr(hot, d, ra);
        }
        hot->is_narrow = !val->is_full;
        if (val->op == MX_OPT_OP_MUL && mem.index == MX_JIT_NONE) {
            mx_x64_imul_rm(hot, d, mem.base, mem.disp);
        } else if (val->op == MX_OPT_OP_MUL) {
            mx_x64_imul_rx(hot, d, mem.base, mem.index, mem.disp);
        } else if (mem.index == MX_JIT_NONE) {
            mx_x64_alu_rm(hot, mx_opt_alu_of(val->op), d, mem.base, mem.disp);
        } else {
            mx_x64_alu_rx(hot, mx_opt_alu_of(val->op), d, mem.base, mem.index, mem.disp);
        }
        hot->is_narrow = false;
        mx_opt_done_g(o, v, d);
    }
}

void mx_opt_emit_alu(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_opt_val_t *by = &o->vals[val->b];
    mx_opt_loc_t lb = mx_opt_loc(o, val->b);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
    bool is_narrow = !val->is_full || (val->op == MX_OPT_OP_AND && by->op == MX_OPT_OP_CONST && by->imm <= MX_OPT_U32);
    bool is_imm = by->op == MX_OPT_OP_CONST && (is_narrow || mx_jit_fits32(by->imm));
    int32_t imm = (int32_t)(uint32_t)by->imm;
    mx_x64_alu_t alu = mx_opt_alu_of(val->op);
    if (val->op == MX_OPT_OP_NEG || val->op == MX_OPT_OP_NOT) {
        if (d != ra) {
            mx_x64_mov_rr(hot, d, ra);
        }
        hot->is_narrow = is_narrow;
        if (val->op == MX_OPT_OP_NEG) {
            mx_x64_neg(hot, d);
        } else {
            mx_x64_not(hot, d);
        }
    } else if (is_imm && val->op == MX_OPT_OP_ADD && d == ra) {
        hot->is_narrow = is_narrow;
        mx_x64_alu_ri(hot, alu, d, imm);
    } else if (is_imm && val->op == MX_OPT_OP_ADD) {
        hot->is_narrow = is_narrow;
        mx_x64_lea(hot, d, ra, imm);
    } else if (is_imm && val->op == MX_OPT_OP_MUL) {
        hot->is_narrow = is_narrow;
        mx_x64_imul_rri(hot, d, ra, imm);
    } else if (is_imm && val->op == MX_OPT_OP_AND && by->imm == MX_OPT_U32) {
        mx_x64_mov32_rr(hot, d, ra);
    } else if (is_imm && val->op == MX_OPT_OP_AND && by->imm == UINT8_MAX) {
        mx_x64_movzx8_rr(hot, d, ra);
    } else if (is_imm) {
        if (d != ra) {
            mx_x64_mov_rr(hot, d, ra);
        }
        hot->is_narrow = is_narrow;
        mx_x64_alu_ri(hot, alu, d, imm);
    } else if (mx_opt_is_mem(&lb)) {
        if (d != ra) {
            mx_x64_mov_rr(hot, d, ra);
        }
        hot->is_narrow = is_narrow;
        if (val->op == MX_OPT_OP_MUL) {
            mx_x64_imul_rm(hot, d, mx_opt_loc_base(&lb), mx_opt_loc_disp(&lb));
        } else {
            mx_x64_alu_rm(hot, alu, d, mx_opt_loc_base(&lb), mx_opt_loc_disp(&lb));
        }
    } else {
        mx_x64_reg_t rb = mx_opt_use_g(o, val->b, MX_X64_RDX);
        if (d == rb && d != ra && mx_opt_commutes(val->op)) {
            mx_x64_reg_t swap = ra;
            ra = rb;
            rb = swap;
        }
        if (val->op == MX_OPT_OP_ADD && d != ra) {
            hot->is_narrow = is_narrow;
            mx_x64_lea_x1(hot, d, ra, rb, 0);
        } else if (val->op == MX_OPT_OP_SUB && d == rb && d != ra) {
            hot->is_narrow = is_narrow;
            mx_x64_neg(hot, d);
            mx_x64_alu_rr(hot, MX_X64_ALU_ADD, d, ra);
        } else {
            mx_x64_reg_t at = d;
            if (d == rb && d != ra) {
                at = MX_X64_RAX;
            }
            if (at != ra) {
                mx_x64_mov_rr(hot, at, ra);
            }
            hot->is_narrow = is_narrow;
            if (val->op == MX_OPT_OP_MUL) {
                mx_x64_imul_rr(hot, at, rb);
            } else {
                mx_x64_alu_rr(hot, alu, at, rb);
            }
            hot->is_narrow = false;
            if (at != d) {
                mx_x64_mov_rr(hot, d, at);
            }
        }
    }
    hot->is_narrow = false;
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_shift(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_opt_val_t *by = &o->vals[val->b];
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_shift_t op;
    if (val->op == MX_OPT_OP_SHL) {
        op = MX_X64_SHIFT_SHL;
    } else if (val->op == MX_OPT_OP_SHR) {
        op = MX_X64_SHIFT_SHR;
    } else {
        op = MX_X64_SHIFT_ROR;
    }
    if (val->op != MX_OPT_OP_ROR32 && by->op != MX_OPT_OP_CONST && o->has_bmi) {
        mx_x64_reg_t rb = mx_opt_use_g(o, val->b, MX_X64_RDX);
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
        if (val->op == MX_OPT_OP_SHL) {
            mx_x64_shlx(hot, d, ra, rb);
        } else {
            mx_x64_shrx(hot, d, ra, rb);
        }
    } else if (val->op != MX_OPT_OP_ROR32 && by->op != MX_OPT_OP_CONST) {
        mx_x64_reg_t rb = mx_opt_use_g(o, val->b, MX_X64_RCX);
        if (rb != MX_X64_RCX) {
            mx_x64_mov_rr(hot, MX_X64_RCX, rb);
        }
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
        if (d != ra) {
            mx_x64_mov_rr(hot, d, ra);
        }
        mx_x64_shift_cl(hot, op, d);
    } else {
        uint64_t count;
        bool is_narrow;
        if (val->op == MX_OPT_OP_ROR32) {
            count = val->imm;
            is_narrow = true;
        } else if (val->op == MX_OPT_OP_SHL) {
            count = by->imm;
            is_narrow = !val->is_full;
        } else {
            count = by->imm;
            is_narrow = o->vals[val->a].is_u32;
        }
        if (is_narrow && count >= 32) {
            mx_x64_mov_ri(hot, d, 0);
        } else {
            mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
            bool is_double = val->op == MX_OPT_OP_SHL && count == 1 && d != ra;
            bool is_rorx = val->op == MX_OPT_OP_ROR32 && o->has_bmi && d != ra;
            if (d != ra && !is_double && !is_rorx) {
                mx_x64_mov_rr(hot, d, ra);
            }
            hot->is_narrow = is_narrow;
            if (is_rorx) {
                mx_x64_rorx32(hot, d, ra, (uint8_t)count);
            } else if (is_double) {
                mx_x64_lea_x1(hot, d, ra, ra, 0);
            } else {
                mx_x64_shift_i(hot, op, d, (uint8_t)count);
            }
            hot->is_narrow = false;
        }
    }
    mx_opt_done_g(o, v, d);
}

mx_opt_recip_t mx_opt_recip(const mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    mx_opt_range_t range = mx_opt_range(o, val->a, 6);
    if (o->vals[val->a].is_u32 && range.hi > UINT32_MAX) {
        range = (mx_opt_range_t) { .lo = 0, .hi = UINT32_MAX };
    }
    for (uint32_t s = 32; s < 63 && range.lo >= 0 && range.hi < (INT64_C(1) << 40); s++) {
        uint64_t one = UINT64_C(1) << s;
        uint64_t by = (one + val->imm - 1) / val->imm;
        uint64_t over = by * val->imm - one;
        bool is_exact = (unsigned __int128)over * (uint64_t)range.hi < one;
        bool is_small = by <= UINT32_MAX && (unsigned __int128)by * (uint64_t)range.hi <= UINT64_MAX;
        if (is_exact && is_small) {
            return (mx_opt_recip_t) { .by = (uint32_t)by, .shift = (uint8_t)s, .is_ok = true };
        }
    }
    return (mx_opt_recip_t) {};
}

void mx_opt_emit_recip(mx_opt_t *o, uint32_t v, mx_opt_recip_t recip) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RDX);
    mx_x64_mov_ri(hot, MX_X64_RAX, recip.by);
    mx_x64_imul_rr(hot, MX_X64_RAX, ra);
    mx_x64_shift_i(hot, MX_X64_SHIFT_SHR, MX_X64_RAX, recip.shift);
    if (val->op == MX_OPT_OP_DIVC) {
        mx_opt_done_g(o, v, MX_X64_RAX);
    } else {
        if (val->imm == 3) {
            mx_x64_lea_x2(hot, MX_X64_RAX, MX_X64_RAX, MX_X64_RAX, 0);
        } else if (val->imm == 5) {
            mx_x64_lea_x4(hot, MX_X64_RAX, MX_X64_RAX, MX_X64_RAX, 0);
        } else if (val->imm == 9) {
            mx_x64_lea_x(hot, MX_X64_RAX, MX_X64_RAX, MX_X64_RAX, 0);
        } else {
            mx_x64_imul_rri(hot, MX_X64_RAX, MX_X64_RAX, (int32_t)val->imm);
        }
        if (d == MX_X64_RAX) {
            mx_x64_neg(hot, d);
            mx_x64_alu_rr(hot, MX_X64_ALU_ADD, d, ra);
        } else {
            if (d != ra) {
                mx_x64_mov_rr(hot, d, ra);
            }
            mx_x64_alu_rr(hot, MX_X64_ALU_SUB, d, MX_X64_RAX);
        }
        mx_opt_done_g(o, v, d);
    }
}

void mx_opt_emit_divc(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    mx_x64_t *cold = &o->cc.cold;
    const mx_opt_val_t *val = &o->vals[v];
    uint64_t by = val->imm;
    bool is_mod = val->op == MX_OPT_OP_MODC;
    mx_opt_recip_t recip = mx_opt_recip(o, v);
    mx_opt_loc_t la = mx_opt_loc(o, val->a);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    if (la.place == MX_OPT_PLACE_REMAT) {
        int64_t a = (int64_t)o->vals[val->a].imm;
        if (is_mod) {
            mx_x64_mov_ri(hot, d, (uint64_t)mx_num_imod(a, (int64_t)by));
        } else {
            mx_x64_mov_ri(hot, d, (uint64_t)mx_num_idiv(a, (int64_t)by));
        }
    } else if ((by & (by - 1)) == 0) {
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
        if (d != ra) {
            mx_x64_mov_rr(hot, d, ra);
        }
        if (by != 1) {
            mx_x64_shift_i(hot, MX_X64_SHIFT_SAR, d, (uint8_t)__builtin_ctzll(by));
        }
    } else if (recip.is_ok) {
        mx_opt_emit_recip(o, v, recip);
        return;
    } else {
        uint32_t l = 0;
        while ((UINT64_C(1) << l) < by) {
            l += 1;
        }
        unsigned __int128 top = (unsigned __int128)1 << (63 + l);
        uint64_t m = (uint64_t)((top + (unsigned __int128)by - 1) / (unsigned __int128)by);
        bool is_mem = mx_opt_is_mem(&la);
        bool is_natural = o->vals[val->a].is_u32 || mx_opt_range(o, val->a, 6).lo >= 0;
        uint8_t *neg = NULL;
        if (!is_natural && is_mem) {
            mx_x64_cmp_mi(hot, mx_opt_loc_base(&la), mx_opt_loc_disp(&la), 0);
            neg = mx_jit_label(hot, MX_X64_CC_L);
        } else if (!is_natural) {
            mx_x64_test_rr(hot, (mx_x64_reg_t)la.at, (mx_x64_reg_t)la.at);
            neg = mx_jit_label(hot, MX_X64_CC_L);
        }
        mx_x64_mov_ri(hot, MX_X64_RAX, m);
        if (is_mem) {
            mx_x64_mul_m(hot, mx_opt_loc_base(&la), mx_opt_loc_disp(&la));
        } else {
            mx_x64_mul(hot, (mx_x64_reg_t)la.at);
        }
        mx_x64_shift_i(hot, MX_X64_SHIFT_SHR, MX_X64_RDX, (uint8_t)(l - 1));
        if (is_mod) {
            mx_x64_imul_rri(hot, MX_X64_RDX, MX_X64_RDX, (int32_t)by);
        }
        if (is_mod && !is_mem && d == la.at) {
            mx_x64_alu_rr(hot, MX_X64_ALU_SUB, d, MX_X64_RDX);
        } else if (is_mod) {
            mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
            if (d != ra) {
                mx_x64_mov_rr(hot, d, ra);
            }
            mx_x64_alu_rr(hot, MX_X64_ALU_SUB, d, MX_X64_RDX);
        } else {
            mx_x64_mov_rr(hot, d, MX_X64_RDX);
        }
        if (neg != NULL) {
            mx_x64_patch(neg, cold->p);
            if (is_mem) {
                mx_x64_load(cold, MX_X64_RAX, mx_opt_loc_base(&la), mx_opt_loc_disp(&la));
            } else {
                mx_x64_mov_rr(cold, MX_X64_RAX, (mx_x64_reg_t)la.at);
            }
            mx_x64_push(cold, MX_X64_RCX);
            mx_x64_mov_ri(cold, MX_X64_RCX, by);
            mx_x64_cqo(cold);
            mx_x64_idiv(cold, MX_X64_RCX);
            mx_x64_test_rr(cold, MX_X64_RDX, MX_X64_RDX);
            uint8_t *exact = mx_jit_label(cold, MX_X64_CC_E);
            if (is_mod) {
                mx_x64_alu_rr(cold, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_RCX);
                mx_x64_patch(exact, cold->p);
                mx_x64_mov_rr(cold, MX_X64_RAX, MX_X64_RDX);
            } else {
                mx_x64_alu_ri(cold, MX_X64_ALU_SUB, MX_X64_RAX, 1);
                mx_x64_patch(exact, cold->p);
            }
            mx_x64_pop(cold, MX_X64_RCX);
            if (d != MX_X64_RAX) {
                mx_x64_mov_rr(cold, d, MX_X64_RAX);
            }
            mx_x64_jmp(cold, hot->p);
        }
    }
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_div(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t rb = mx_opt_use_g(o, val->b, MX_X64_RCX);
    if (rb != MX_X64_RCX) {
        mx_x64_mov_rr(hot, MX_X64_RCX, rb);
    }
    mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
    if (ra != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, ra);
    }
    mx_x64_cqo(hot);
    mx_x64_idiv(hot, MX_X64_RCX);
    mx_x64_test_rr(hot, MX_X64_RDX, MX_X64_RDX);
    uint8_t *exact = mx_jit_label(hot, MX_X64_CC_E);
    if (val->op == MX_OPT_OP_MOD) {
        mx_x64_mov_rr(hot, MX_X64_RAX, MX_X64_RDX);
        mx_x64_alu_rr(hot, MX_X64_ALU_XOR, MX_X64_RAX, MX_X64_RCX);
        uint8_t *same = mx_jit_label(hot, MX_X64_CC_GE);
        mx_x64_alu_rr(hot, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_RCX);
        mx_x64_patch(same, hot->p);
        mx_x64_patch(exact, hot->p);
        mx_x64_mov_rr(hot, MX_X64_RAX, MX_X64_RDX);
    } else {
        mx_x64_alu_rr(hot, MX_X64_ALU_XOR, MX_X64_RDX, MX_X64_RCX);
        uint8_t *same = mx_jit_label(hot, MX_X64_CC_GE);
        mx_x64_alu_ri(hot, MX_X64_ALU_SUB, MX_X64_RAX, 1);
        mx_x64_patch(same, hot->p);
        mx_x64_patch(exact, hot->p);
    }
    mx_opt_done_g(o, v, MX_X64_RAX);
}

void mx_opt_emit_select(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    if (val->op == MX_OPT_OP_ABS) {
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RDX);
        mx_x64_reg_t d = mx_opt_dst_g(o, v);
        if (d == ra) {
            d = MX_X64_RAX;
        }
        mx_x64_mov_rr(hot, d, ra);
        mx_x64_neg(hot, d);
        mx_x64_cmov(hot, MX_X64_CC_L, d, ra);
        mx_opt_done_g(o, v, d);
    } else {
        mx_opt_loc_t lc = mx_opt_loc(o, val->c);
        mx_x64_reg_t d = mx_opt_dst_g(o, v);
        if (lc.place == MX_OPT_PLACE_G && lc.at == d) {
            d = MX_X64_RAX;
        }
        mx_opt_cmp(o, val->a, val->b);
        mx_x64_reg_t rd = mx_opt_use_g(o, val->d, d);
        if (rd != d) {
            mx_x64_mov_rr(hot, d, rd);
        }
        mx_x64_cmov(hot, val->cc, d, mx_opt_use_g(o, val->c, MX_X64_RDX));
        mx_opt_done_g(o, v, d);
    }
}

void mx_opt_emit_float(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    uint32_t d = mx_opt_dst_x(o, v);
    if (val->op == MX_OPT_OP_I2F) {
        mx_x64_vcvtsi2sd_rr(hot, d, MX_JIT_XMM_STILL, mx_opt_use_g(o, val->a, MX_X64_RAX));
    } else if (val->op == MX_OPT_OP_FSQRT) {
        mx_x64_sqrtsd_rr(hot, d, mx_opt_use_x(o, val->a, d));
    } else if (val->op == MX_OPT_OP_FNEG || val->op == MX_OPT_OP_FABS) {
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
        if (ra != MX_X64_RAX) {
            mx_x64_mov_rr(hot, MX_X64_RAX, ra);
        }
        if (val->op == MX_OPT_OP_FNEG) {
            mx_x64_btc_i(hot, MX_X64_RAX, 63);
        } else {
            mx_x64_btr_i(hot, MX_X64_RAX, 63);
        }
        mx_x64_movq_xr(hot, d, MX_X64_RAX);
    } else {
        mx_x64_sse_t op;
        if (val->op == MX_OPT_OP_FADD) {
            op = MX_X64_SSE_ADD;
        } else if (val->op == MX_OPT_OP_FSUB) {
            op = MX_X64_SSE_SUB;
        } else if (val->op == MX_OPT_OP_FMUL) {
            op = MX_X64_SSE_MUL;
        } else {
            op = MX_X64_SSE_DIV;
        }
        mx_opt_loc_t lb = mx_opt_loc(o, val->b);
        uint32_t xa = mx_opt_use_x(o, val->a, MX_JIT_XMM_SCRATCH);
        if (o->vals[val->b].is_folded) {
            mx_opt_mem_t mem = mx_opt_mem_of(o, val->b);
            if (mem.index == MX_JIT_NONE) {
                mx_x64_vsse_rm(hot, op, d, xa, mem.base, mem.disp);
            } else {
                mx_x64_vsse_rx(hot, op, d, xa, mem.base, mem.index, mem.disp);
            }
        } else if (mx_opt_is_mem(&lb)) {
            mx_x64_vsse_rm(hot, op, d, xa, mx_opt_loc_base(&lb), mx_opt_loc_disp(&lb));
        } else if (lb.place == MX_OPT_PLACE_REMAT) {
            mx_x64_vsse_rip(hot, op, d, xa, mx_jit_pool(&o->cc, o->vals[val->b].imm));
        } else {
            mx_x64_vsse_rr(hot, op, d, xa, mx_opt_use_x(o, val->b, MX_JIT_XMM_SCRATCH - 1));
        }
    }
    mx_opt_done_x(o, v, d);
}

void mx_opt_emit_load(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const uint8_t *top = hot->p;
    mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RAX);
    bool is_float = val->kind == MX_KIND_FLOAT;
    mx_x64_reg_t d = MX_X64_RAX;
    uint32_t x = 0;
    if (is_float) {
        x = mx_opt_dst_x(o, v);
    } else {
        d = mx_opt_dst_g(o, v);
    }
    if (val->op == MX_OPT_OP_ALOAD || val->op == MX_OPT_OP_BLOAD) {
        const mx_opt_val_t *at = &o->vals[val->b];
        int64_t scale = sizeof(mx_val_t);
        if (val->op == MX_OPT_OP_BLOAD) {
            scale = 1;
        }
        int64_t disp = (int64_t)val->imm * scale;
        int64_t whole = ((int64_t)val->imm + (int64_t)at->imm) * scale;
        bool is_direct = at->op == MX_OPT_OP_CONST && mx_jit_fits32(at->imm) && mx_jit_fits32((uint64_t)whole);
        if (is_direct && val->op == MX_OPT_OP_BLOAD) {
            mx_x64_movzx8(hot, d, ra, (int32_t)whole);
        } else if (is_direct && is_float) {
            mx_x64_movsd_load(hot, x, ra, (int32_t)whole);
        } else if (is_direct) {
            mx_x64_load(hot, d, ra, (int32_t)whole);
        } else {
            mx_x64_reg_t ri = mx_opt_use_g(o, val->b, MX_X64_RDX);
            if (val->op == MX_OPT_OP_BLOAD) {
                mx_x64_movzx8_x(hot, d, ra, ri, (int32_t)disp);
            } else if (is_float) {
                mx_x64_movsd_load_x(hot, x, ra, ri, (int32_t)disp);
            } else {
                mx_x64_load_x(hot, d, ra, ri, (int32_t)disp);
            }
        }
    } else if (val->op == MX_OPT_OP_SLOAD) {
        int32_t at = (int32_t)(val->extra * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val));
        if (is_float) {
            mx_x64_movsd_load(hot, x, ra, at);
        } else {
            mx_x64_load(hot, d, ra, at);
        }
    } else if (val->op == MX_OPT_OP_ABASE && d != ra && o->blocks[val->block].depth != 0) {
        mx_opt_emit_near(o, top, d, ra, (int32_t)offsetof(mx_obj_table_t, slots));
    } else if (val->op == MX_OPT_OP_ABASE) {
        mx_x64_load(hot, d, ra, (int32_t)offsetof(mx_obj_table_t, slots));
    } else if (val->op == MX_OPT_OP_ALEN) {
        mx_x64_load32(hot, d, ra, (int32_t)offsetof(mx_obj_table_t, array_len));
    } else if (val->op == MX_OPT_OP_TLEN) {
        mx_x64_load32(hot, d, ra, (int32_t)offsetof(mx_obj_table_t, len));
    } else if (val->op == MX_OPT_OP_TMETA) {
        mx_x64_load(hot, d, ra, (int32_t)offsetof(mx_obj_table_t, meta));
    } else if (val->op == MX_OPT_OP_CBLOCK) {
        mx_x64_load(hot, d, ra, (int32_t)offsetof(mx_obj_closure_t, block));
    } else if (val->op == MX_OPT_OP_SLEN) {
        mx_x64_load32(hot, d, ra, (int32_t)offsetof(mx_str_t, len));
    } else {
        mx_x64_load(hot, d, ra, (int32_t)offsetof(mx_str_t, buf));
    }
    if (is_float) {
        mx_opt_done_x(o, v, x);
    } else {
        mx_opt_done_g(o, v, d);
    }
}

void mx_opt_emit_kind(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t base = mx_opt_use_g(o, val->a, MX_X64_RAX);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    if (val->b == 0) {
        mx_x64_movzx16(hot, d, base, (int32_t)val->imm);
    } else {
        mx_x64_movzx16_x(hot, d, base, mx_opt_use_g(o, val->b, MX_X64_RDX), (int32_t)val->imm);
    }
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_store(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t base = mx_opt_use_g(o, val->a, MX_X64_RAX);
    uint32_t from;
    int64_t disp;
    mx_x64_reg_t index = MX_JIT_NONE;
    if (val->op == MX_OPT_OP_SSTORE) {
        from = val->b;
        disp = (int64_t)(val->extra * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val));
    } else {
        const mx_opt_val_t *at = &o->vals[val->b];
        int64_t whole = ((int64_t)val->imm + (int64_t)at->imm) * (int64_t)sizeof(mx_val_t);
        from = val->c;
        if (at->op == MX_OPT_OP_CONST && mx_jit_fits32(at->imm) && mx_jit_fits32((uint64_t)whole)) {
            disp = whole;
        } else {
            index = mx_opt_use_g(o, val->b, MX_X64_RDX);
            disp = (int64_t)val->imm * (int64_t)sizeof(mx_val_t);
        }
    }
    mx_opt_loc_t loc = mx_opt_loc(o, from);
    bool is_reg = loc.place == MX_OPT_PLACE_G || loc.place == MX_OPT_PLACE_X;
    if (!is_reg && index != MX_JIT_NONE) {
        mx_x64_lea_x(hot, MX_X64_RAX, base, index, (int32_t)disp);
        base = MX_X64_RAX;
        index = MX_JIT_NONE;
        disp = 0;
    }
    if (loc.place == MX_OPT_PLACE_X && index != MX_JIT_NONE) {
        mx_x64_movsd_store_x(hot, base, index, (int32_t)disp, loc.at);
    } else if (loc.place == MX_OPT_PLACE_X) {
        mx_x64_movsd_store(hot, base, (int32_t)disp, loc.at);
    } else if (index != MX_JIT_NONE) {
        mx_x64_store_x(hot, base, index, (int32_t)disp, (mx_x64_reg_t)loc.at);
    } else if (loc.place == MX_OPT_PLACE_REMAT && mx_jit_fits32(o->vals[from].imm)) {
        mx_x64_store_i32(hot, base, (int32_t)disp, (int32_t)o->vals[from].imm);
    } else {
        mx_x64_store(hot, base, (int32_t)disp, mx_opt_use_g(o, from, MX_X64_RDX));
    }
}

uint8_t *mx_opt_fail_stub(mx_opt_t *o, uint32_t snap) {
    uint8_t *stub = o->cc.cold.p;
    uint8_t *site = mx_jit_label_jmp(&o->cc.cold);
    mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = snap, .to = MX_OPT_EXIT, .is_miss = true });
    return stub;
}

void mx_opt_emit_slot_way(mx_opt_t *o, const mx_opt_val_t *val, uint32_t slot, uint8_t *fail) {
    mx_x64_t *hot = &o->cc.hot;
    int32_t at = (int32_t)(slot * sizeof(mx_table_entry_t));
    if (mx_jit_size_for(slot) != mx_jit_size_for(val->extra)) {
        mx_jit_check_room(&o->vm->jit.layout, hot, mx_opt_use_g(o, val->d, MX_X64_RDX), mx_jit_size_for(slot), fail);
    }
    mx_x64_reg_t entries = mx_opt_use_g(o, val->a, MX_X64_RDX);
    if (o->vals[val->b].imm == MX_KIND_MIXED) {
        mx_x64_cmp16_mi(hot, entries, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
    } else {
        mx_x64_cmp32_mi(hot, entries, at + (int32_t)offsetof(mx_table_entry_t, key_kind), (int32_t)(((uint32_t)o->vals[val->b].imm << 16) | MX_KIND_STRING));
    }
    mx_x64_jcc(hot, MX_X64_CC_NE, fail);
    mx_x64_mov_ri(hot, MX_X64_RCX, val->imm);
    mx_x64_cmp_mr(hot, entries, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RCX);
    mx_x64_jcc(hot, MX_X64_CC_NE, fail);
    mx_x64_lea(hot, MX_X64_RAX, entries, at);
}

void mx_opt_emit_slot(mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    uint8_t *fail = mx_opt_fail_stub(o, val->snap);
    mx_x64_t near = o->cc.hot;
    o->cc.hot = o->cc.cold;
    uint8_t *second = o->cc.hot.p;
    mx_opt_emit_slot_way(o, val, (uint32_t)o->vals[val->c].imm, fail);
    uint8_t *back = mx_jit_label_jmp(&o->cc.hot);
    o->cc.cold = o->cc.hot;
    o->cc.hot = near;
    mx_opt_emit_slot_way(o, val, val->extra, second);
    mx_x64_patch(back, o->cc.hot.p);
    mx_opt_done_g(o, v, MX_X64_RAX);
}

void mx_opt_emit_index(mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    uint8_t *fail = mx_opt_fail_stub(o, val->snap);
    if (val->extra == 0) {
        mx_jit_chain_index(&o->cc, mx_opt_use_g(o, val->a, MX_X64_RDX), (uint32_t)val->imm, fail);
    } else {
        mx_jit_meta_index(&o->cc, mx_opt_use_g(o, val->a, MX_X64_RAX), (uint32_t)val->imm, fail);
    }
    mx_opt_done_g(o, v, MX_X64_RDX);
}

void mx_opt_emit_char(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    int32_t at = (int32_t)offsetof(mx_t, char_strs);
    mx_x64_reg_t byte = mx_opt_use_g(o, val->a, MX_X64_RAX);
    if (byte != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, byte);
    }
    mx_x64_shift_i(hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
    mx_x64_alu_rr(hot, MX_X64_ALU_ADD, MX_X64_RAX, MX_X64_R12);
    mx_x64_cmp16_mi(hot, MX_X64_RAX, at + (int32_t)offsetof(mx_obj_t, kind), MX_KIND_NIL);
    mx_opt_fail(o, MX_X64_CC_E, val->snap);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_load(hot, d, MX_X64_RAX, at + (int32_t)offsetof(mx_obj_t, val));
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_floor(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    uint32_t x = mx_opt_use_x(o, val->a, MX_JIT_XMM_SCRATCH - 1);
    mx_x64_cvttsd2si(hot, MX_X64_RAX, x);
    mx_x64_mov_ri(hot, MX_X64_RDX, (uint64_t)INT64_MIN);
    mx_x64_alu_rr(hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RDX);
    mx_opt_fail(o, MX_X64_CC_E, val->snap);
    mx_x64_vcvtsi2sd_rr(hot, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_STILL, MX_X64_RAX);
    if (val->imm == 0) {
        mx_x64_ucomisd_rr(hot, MX_JIT_XMM_SCRATCH, x);
        uint8_t *exact = mx_jit_label(hot, MX_X64_CC_BE);
        mx_x64_alu_ri(hot, MX_X64_ALU_SUB, MX_X64_RAX, 1);
        mx_x64_patch(exact, hot->p);
    } else {
        mx_x64_ucomisd_rr(hot, x, MX_JIT_XMM_SCRATCH);
        uint8_t *exact = mx_jit_label(hot, MX_X64_CC_BE);
        mx_x64_alu_ri(hot, MX_X64_ALU_ADD, MX_X64_RAX, 1);
        mx_x64_patch(exact, hot->p);
    }
    mx_opt_done_g(o, v, MX_X64_RAX);
}

void mx_opt_emit_whole(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    uint32_t x = mx_opt_use_x(o, val->a, MX_JIT_XMM_SCRATCH - 1);
    mx_x64_cvttsd2si(hot, MX_X64_RAX, x);
    mx_x64_vcvtsi2sd_rr(hot, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_STILL, MX_X64_RAX);
    mx_x64_ucomisd_rr(hot, MX_JIT_XMM_SCRATCH, x);
    mx_opt_fail(o, MX_X64_CC_P, val->snap);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_opt_done_g(o, v, MX_X64_RAX);
}

void mx_opt_emit_methods(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    int32_t at = (int32_t)(val->imm * sizeof(mx_kind_info_t) + offsetof(mx_kind_info_t, get_methods));
    mx_x64_load(hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
    mx_x64_cmp16_mi(hot, MX_X64_RAX, at + (int32_t)offsetof(mx_obj_t, kind), o->vm->kinds.table);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_x64_load(hot, MX_X64_RAX, MX_X64_RAX, at + (int32_t)offsetof(mx_obj_t, val));
    mx_opt_done_g(o, v, MX_X64_RAX);
}

bool mx_opt_is_kept(mx_x64_reg_t r) {
    return r == MX_X64_RBX || r == MX_X64_RBP || r == MX_X64_R12 || r == MX_X64_R13 || r == MX_X64_R14 || r == MX_X64_R15;
}

_Static_assert((MX_OPT_SAVES_G + MX_JIT_NXMM) * (int32_t)sizeof(uint64_t) <= MX_JIT_FRAME_BYTES, "every register fits the jit frame");
_Static_assert(MX_OPT_SAVES_G + MX_JIT_NXMM <= 32, "every register has a bit in the masks of saved ones");

uint32_t mx_opt_save_bit(const mx_opt_t *o, uint32_t v) {
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (loc.place == MX_OPT_PLACE_X) {
        return UINT32_C(1) << (MX_OPT_SAVES_G + loc.at);
    } else if (loc.place == MX_OPT_PLACE_G && !mx_opt_is_kept((mx_x64_reg_t)loc.at)) {
        return UINT32_C(1) << loc.at;
    } else {
        return 0;
    }
}

mx_opt_touch_t mx_opt_touch_of(const mx_opt_t *o, uint32_t v) {
    const mx_opt_block_t *block = &o->blocks[o->vals[v].block];
    mx_opt_touch_t touch = (mx_opt_touch_t) {};
    uint32_t n = 0;
    while (block->vals.ptr[n] != v) {
        n += 1;
    }
    for (n += 1; n < block->vals.len; n++) {
        const mx_opt_val_t *val = &o->vals[block->vals.ptr[n]];
        uint32_t reads[MX_OPT_READS];
        uint32_t nreads = 0;
        if (!val->is_folded) {
            nreads = mx_opt_reads(o, val, reads);
        }
        for (uint32_t r = 0; r < nreads; r++) {
            touch.reads |= mx_opt_save_bit(o, reads[r]);
        }
        if (val->op == MX_OPT_OP_FCALL) {
            return touch;
        }
        if (mx_opt_has_snap(val->op)) {
            const mx_opt_snap_t *snap = &o->snaps[val->snap];
            for (uint32_t i = 0; i < snap->n; i++) {
                touch.reads |= mx_opt_save_bit(o, o->items[snap->first + i].val);
            }
        }
        if (mx_opt_has_result(val->op)) {
            touch.writes |= mx_opt_save_bit(o, block->vals.ptr[n]);
        }
    }
    return (mx_opt_touch_t) { .reads = UINT32_MAX, .writes = UINT32_MAX };
}

void mx_opt_emit_saves(mx_opt_t *o, uint32_t v, uint32_t slots, bool is_restore) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t point = o->vals[v].extra_point;
    for (uint32_t c = 1; c < o->nvals; c++) {
        const mx_opt_loc_t *loc = &o->locs[c];
        if (loc->place != MX_OPT_PLACE_NONE && c != mx_opt_class(o, v) && mx_opt_live_test(o, c, point) && (mx_opt_save_bit(o, c) & slots) != 0) {
            int32_t at = __builtin_ctz(mx_opt_save_bit(o, c)) * (int32_t)sizeof(uint64_t);
            if (loc->place == MX_OPT_PLACE_X && is_restore) {
                mx_x64_movsd_load(hot, loc->at, MX_X64_RSP, at);
            } else if (loc->place == MX_OPT_PLACE_X) {
                mx_x64_movsd_store(hot, MX_X64_RSP, at, loc->at);
            } else if (is_restore) {
                mx_x64_load(hot, (mx_x64_reg_t)loc->at, MX_X64_RSP, at);
            } else {
                mx_x64_store(hot, MX_X64_RSP, at, (mx_x64_reg_t)loc->at);
            }
        }
    }
}

double mx_opt_zero_from(const mx_opt_t *o, const mx_opt_val_t *val) {
    mx_opt_math_t *power = pow;
    double base = (mx_val_t) { .bits = o->vals[val->a].imm }.f64;
    if (val->c != 0 || val->imm != (uint64_t)(uintptr_t)power || o->vals[val->a].op != MX_OPT_OP_CONST || !(base > 0.0 && base < 1.0)) {
        return (double)INFINITY;
    } else {
        return ceil(MX_OPT_ZERO_EXP / log2(base));
    }
}

void mx_opt_emit_math(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    uint32_t d = mx_opt_dst_x(o, v);
    if (val->op == MX_OPT_OP_FFLOOR) {
        mx_x64_vfloorsd(hot, d, mx_opt_use_x(o, val->a, MX_JIT_XMM_SCRATCH));
    } else if (val->op == MX_OPT_OP_FMODP) {
        mx_jit_fmod_pow2(&o->cc, mx_opt_use_x(o, val->a, MX_JIT_XMM_SCRATCH - 1), val->imm);
        if (d != MX_JIT_XMM_SCRATCH) {
            mx_x64_movaps(hot, d, MX_JIT_XMM_SCRATCH);
        }
    } else {
        mx_opt_touch_t touch = mx_opt_touch_of(o, v);
        mx_opt_emit_saves(o, v, ~o->saved, false);
        double zero_from = mx_opt_zero_from(o, val);
        uint8_t *zero = NULL;
        if (zero_from != (double)INFINITY) {
            uint32_t exponent = mx_opt_use_x(o, val->b, MX_JIT_XMM_SCRATCH);
            mx_jit_load_lit_x(&o->cc, MX_JIT_XMM_SCRATCH - 1, (mx_val_t) { .f64 = zero_from }.bits);
            mx_x64_ucomisd_rr(hot, exponent, MX_JIT_XMM_SCRATCH - 1);
            zero = mx_jit_label(hot, MX_X64_CC_AE);
        }
        mx_x64_reg_t fn = MX_X64_RAX;
        if (val->c == 0) {
            mx_x64_mov_ri(hot, MX_X64_RAX, val->imm);
        } else {
            fn = mx_opt_use_g(o, val->c, MX_X64_RAX);
        }
        uint32_t b = 1;
        if (val->b != 0) {
            b = mx_opt_use_x(o, val->b, MX_JIT_XMM_SCRATCH);
        }
        if (b == 0) {
            mx_x64_movaps(hot, MX_JIT_XMM_SCRATCH, b);
            b = MX_JIT_XMM_SCRATCH;
        }
        uint32_t a = mx_opt_use_x(o, val->a, 0);
        if (a != 0) {
            mx_x64_movaps(hot, 0, a);
        }
        if (b != 1) {
            mx_x64_movaps(hot, 1, b);
        }
        mx_x64_call_r(hot, fn);
        if (d != 0) {
            mx_x64_movaps(hot, d, 0);
        }
        if (zero != NULL) {
            mx_x64_patch(zero, o->cc.cold.p);
            mx_x64_xorpd(&o->cc.cold, d, d);
            mx_x64_jmp(&o->cc.cold, hot->p);
        }
        mx_opt_emit_saves(o, v, touch.reads, true);
        o->saved = ~(touch.writes | mx_opt_save_bit(o, v));
    }
    mx_opt_done_x(o, v, d);
}

void mx_opt_emit_fn(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t fn = mx_opt_use_g(o, val->a, MX_X64_RCX);
    mx_x64_mov_ri(hot, MX_X64_RAX, 0);
    for (mx_opt_fn_id_t i = 0; i < MX_OPT_FN_COUNT; i++) {
        mx_x64_mov_ri(hot, MX_X64_RDX, mx_obj_of_ffi(mx_opt_fns[i].ffi).val.bits);
        mx_x64_alu_rr(hot, MX_X64_ALU_CMP, fn, MX_X64_RDX);
        mx_x64_mov_ri(hot, MX_X64_RDX, mx_opt_fn_code(&mx_opt_fns[i]));
        mx_x64_cmov(hot, MX_X64_CC_E, MX_X64_RAX, MX_X64_RDX);
    }
    mx_x64_test_rr(hot, MX_X64_RAX, MX_X64_RAX);
    mx_opt_fail(o, MX_X64_CC_E, val->snap);
    mx_opt_done_g(o, v, MX_X64_RAX);
}

void mx_opt_emit_chain_way(mx_opt_t *o, const mx_opt_val_t *val, const mx_code_chain_t *chain, uint8_t *absent, uint8_t *fail) {
    mx_x64_t *hot = &o->cc.hot;
    mx_jit_miss_t miss = (mx_jit_miss_t) { .absent = absent };
    if (val->b != 0) {
        mx_jit_chain_absent(&o->cc, mx_opt_use_g(o, val->a, MX_X64_RDX), &chain->levels[0], ((const mx_str_t *)(uintptr_t)val->imm)->hash, fail);
        mx_jit_chain_way(&o->cc, mx_opt_use_g(o, val->b, MX_X64_RDX), chain, 1, val->imm, &miss, fail);
    } else {
        mx_jit_chain_way(&o->cc, mx_opt_use_g(o, val->a, MX_X64_RDX), chain, 0, val->imm, &miss, fail);
    }
    if (!chain->is_absent) {
        mx_x64_cmp16_mi(hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), val->kind);
        mx_x64_jcc(hot, MX_X64_CC_NE, fail);
        mx_x64_load(hot, MX_X64_RAX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
    }
}

void mx_opt_emit_chain(mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    const mx_code_chains_t *chains = (const mx_code_chains_t *)(uintptr_t)val->top;
    uint8_t *fail = mx_opt_fail_stub(o, val->snap);
    uint8_t *absent = fail;
    uint8_t *none = NULL;
    if (val->extra != 0) {
        absent = o->cc.cold.p;
        mx_x64_mov_ri(&o->cc.cold, MX_X64_RAX, 0);
        none = mx_jit_label_jmp(&o->cc.cold);
    }
    uint8_t *backs[MX_CODE_CHAIN_WAYS];
    uint8_t *next = fail;
    for (uint32_t i = chains->n - 1; i > 0; i--) {
        mx_x64_t near = o->cc.hot;
        o->cc.hot = o->cc.cold;
        uint8_t *start = o->cc.hot.p;
        mx_opt_emit_chain_way(o, val, &chains->ways[i], absent, next);
        backs[i] = mx_jit_label_jmp(&o->cc.hot);
        o->cc.cold = o->cc.hot;
        o->cc.hot = near;
        next = start;
    }
    mx_opt_emit_chain_way(o, val, &chains->ways[0], absent, next);
    for (uint32_t i = 1; i < chains->n; i++) {
        mx_x64_patch(backs[i], o->cc.hot.p);
    }
    if (none != NULL) {
        mx_x64_patch(none, o->cc.hot.p);
    }
    mx_opt_done_g(o, v, MX_X64_RAX);
}

void mx_opt_emit_std(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    mx_t *vm = o->vm;
    mx_op_t op = (mx_op_t)o->vals[v].imm;
    mx_obj_t handler = vm->kinds.ptr[vm->kinds.table].ops[op];
    mx_ffi_t *std;
    if (op == MX_OP_GET) {
        std = vm->meta_get.fn;
    } else {
        std = mx_run_std_meta(vm, op);
    }
    if (!mx_obj_is_ffi(handler) || mx_obj_get_ffi(handler) != std) {
        o->is_bad = true;
    } else {
        mx_x64_load(hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_mov_ri(hot, MX_X64_RDX, handler.val.bits);
        mx_x64_cmp_mr(hot, MX_X64_RAX, mx_jit_op_at(vm, op), MX_X64_RDX);
        mx_opt_fail(o, MX_X64_CC_NE, o->vals[v].snap);
    }
}

void mx_opt_emit_pair(mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    mx_opt_cmp(o, val->a, val->b);
    uint8_t *one = mx_jit_label(&o->cc.hot, MX_X64_CC_E);
    mx_opt_cmp(o, val->a, val->c);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_x64_patch(one, o->cc.hot.p);
}

void mx_opt_emit_only(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    if (mx_opt_loc(o, v).place != MX_OPT_PLACE_CELL) {
        mx_x64_reg_t d = mx_opt_dst_g(o, v);
        mx_x64_mov_ri(hot, d, o->vals[v].imm);
        mx_x64_load(hot, d, d, 0);
        mx_opt_done_g(o, v, d);
    }
}

void mx_opt_cmp_kind(mx_opt_t *o, const mx_opt_mem_t *at, mx_kind_t kind) {
    if (at->index == MX_JIT_NONE) {
        mx_x64_cmp16_mi(&o->cc.hot, at->base, at->disp, kind);
    } else {
        mx_x64_cmp16_xi(&o->cc.hot, at->base, at->index, at->disp, kind);
    }
}

void mx_opt_emit_number(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_opt_mem_t at = (mx_opt_mem_t) { .index = MX_JIT_NONE };
    if (val->form == MX_OPT_NUMBER_TYPED) {
        at.base = mx_opt_use_g(o, val->d, MX_X64_RDX);
        at.disp = (int32_t)offsetof(mx_obj_table_t, akind);
    } else {
        at.base = mx_opt_use_g(o, val->a, MX_X64_RAX);
        at.disp = (int32_t)val->imm - (int32_t)sizeof(mx_val_t);
    }
    if (val->form == MX_OPT_NUMBER_ENTRY) {
        at.disp = (int32_t)val->imm - (int32_t)(offsetof(mx_table_entry_t, val) - offsetof(mx_table_entry_t, val_kind));
    }
    if (val->form == MX_OPT_NUMBER_PAIR && val->b != 0) {
        at.index = mx_opt_use_g(o, val->b, MX_X64_RDX);
    }
    mx_opt_cmp_kind(o, &at, MX_KIND_INT);
    uint8_t *other = mx_jit_label(hot, MX_X64_CC_E);
    mx_opt_cmp_kind(o, &at, MX_KIND_FLOAT);
    if (val->form == MX_OPT_NUMBER_TYPED) {
        mx_opt_val_t noted = *val;
        noted.op = MX_OPT_OP_GAKIND;
        mx_opt_fail_noted(o, &noted, &at);
    } else {
        mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    }
    uint32_t x = mx_opt_dst_x(o, v);
    mx_x64_reg_t base = mx_opt_use_g(o, val->a, MX_X64_RAX);
    if (val->b == 0) {
        mx_x64_movsd_load(hot, x, base, (int32_t)val->imm);
    } else {
        mx_x64_movsd_load_x(hot, x, base, mx_opt_use_g(o, val->b, MX_X64_RDX), (int32_t)val->imm);
    }
    uint8_t *back = hot->p;
    mx_x64_t near = o->cc.hot;
    o->cc.hot = o->cc.cold;
    mx_x64_patch(other, hot->p);
    base = mx_opt_use_g(o, val->a, MX_X64_RAX);
    if (val->b == 0) {
        mx_x64_load(hot, MX_X64_RAX, base, (int32_t)val->imm);
    } else {
        mx_x64_load_x(hot, MX_X64_RAX, base, mx_opt_use_g(o, val->b, MX_X64_RDX), (int32_t)val->imm);
    }
    mx_x64_vcvtsi2sd_rr(hot, x, MX_JIT_XMM_STILL, MX_X64_RAX);
    mx_x64_jmp(hot, back);
    o->cc.cold = o->cc.hot;
    o->cc.hot = near;
    mx_opt_done_x(o, v, x);
}

void mx_opt_emit_upval_at(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    int32_t at;
    if (val->op == MX_OPT_OP_UKIND) {
        at = (int32_t)offsetof(mx_obj_upval_t, kind_ptr);
    } else {
        at = (int32_t)offsetof(mx_obj_upval_t, val_ptr);
    }
    mx_x64_reg_t cl = mx_opt_use_g(o, val->a, MX_X64_RAX);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_load(hot, MX_X64_RAX, cl, (int32_t)(offsetof(mx_obj_closure_t, upvals) + val->imm * sizeof(mx_obj_upval_t *)));
    mx_x64_load(hot, d, MX_X64_RAX, at);
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_upval_set(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t to = MX_X64_RAX;
    if (val->c != 0 && val->extra == 0) {
        mx_x64_store16_i(hot, mx_opt_use_g(o, val->d, MX_X64_RAX), 0, val->kind);
    }
    if (val->c != 0) {
        to = mx_opt_use_g(o, val->c, MX_X64_RAX);
    } else {
        mx_x64_reg_t cl = mx_opt_use_g(o, val->a, MX_X64_RAX);
        mx_x64_load(hot, MX_X64_RAX, cl, (int32_t)(offsetof(mx_obj_closure_t, upvals) + val->imm * sizeof(mx_obj_upval_t *)));
        if (val->extra == 0) {
            mx_x64_load(hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind_ptr));
            mx_x64_store16_i(hot, MX_X64_RDX, 0, val->kind);
        }
        mx_x64_load(hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, val_ptr));
    }
    mx_opt_loc_t loc = mx_opt_loc(o, val->b);
    if (loc.place == MX_OPT_PLACE_X) {
        mx_x64_movsd_store(hot, to, 0, loc.at);
    } else {
        mx_x64_store(hot, to, 0, mx_opt_use_g(o, val->b, MX_X64_RDX));
    }
}

void mx_opt_emit_put(mx_opt_t *o, mx_x64_reg_t base, mx_x64_reg_t index, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    mx_opt_loc_t loc = mx_opt_loc(o, v);
    if (loc.place == MX_OPT_PLACE_X) {
        mx_x64_movsd_store_x(hot, base, index, 0, loc.at);
    } else if (loc.place == MX_OPT_PLACE_G) {
        mx_x64_store_x(hot, base, index, 0, (mx_x64_reg_t)loc.at);
    } else {
        mx_x64_lea_x(hot, MX_X64_RAX, base, index, 0);
        mx_x64_store(hot, MX_X64_RAX, 0, mx_opt_use_g(o, v, MX_X64_RDX));
    }
}

void mx_opt_emit_append(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_jit_bit_t *hash = &o->vm->jit.layout.table_index_hash;
    int32_t count_at = (int32_t)offsetof(mx_obj_table_t, array_len);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    int32_t len_at = (int32_t)offsetof(mx_obj_table_t, len);
    int32_t at = (int32_t)val->imm;
    uint8_t *top = hot->p;
    mx_x64_lea(hot, MX_X64_RAX, mx_opt_use_g(o, val->b, MX_X64_RAX), at);
    mx_x64_load32(hot, MX_X64_RDX, mx_opt_use_g(o, val->a, MX_X64_RDX), count_at);
    mx_x64_alu_rr(hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RDX);
    uint8_t *beyond = mx_jit_label(hot, MX_X64_CC_AE);
    mx_x64_load(hot, MX_X64_RDX, mx_opt_use_g(o, val->a, MX_X64_RDX), slots_at);
    mx_opt_emit_put(o, MX_X64_RDX, MX_X64_RAX, val->c);
    uint8_t *done = hot->p;
    mx_x64_t near = o->cc.hot;
    o->cc.hot = o->cc.cold;
    mx_x64_patch(beyond, hot->p);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_x64_reg_t t = mx_opt_use_g(o, val->a, MX_X64_RDX);
    mx_x64_test8_mi(hot, t, (int32_t)hash->off, hash->mask);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_x64_cmp32_rm(hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, array_cap));
    uint8_t *full = mx_jit_label(hot, MX_X64_CC_AE);
    mx_x64_load(hot, MX_X64_RDX, t, slots_at);
    mx_opt_emit_put(o, MX_X64_RDX, MX_X64_RAX, val->c);
    t = mx_opt_use_g(o, val->a, MX_X64_RDX);
    mx_x64_load32(hot, MX_X64_RAX, t, count_at);
    mx_x64_alu32_mi8(hot, MX_X64_ALU_ADD, t, count_at, 1);
    mx_x64_cmp32_rm(hot, MX_X64_RAX, t, len_at);
    uint8_t *other = mx_jit_label(hot, MX_X64_CC_NE);
    mx_x64_alu32_mi8(hot, MX_X64_ALU_ADD, t, len_at, 1);
    mx_x64_patch(other, hot->p);
    mx_x64_alu32_mi8(hot, MX_X64_ALU_ADD, MX_X64_R12, (int32_t)offsetof(mx_t, jit.appends), 1);
    mx_x64_jmp(hot, done);
    mx_x64_patch(full, hot->p);
    mx_x64_mov_rr(hot, MX_X64_RAX, t);
    mx_x64_call_rip(hot, &o->vm->jit.slots[MX_JIT_SLOT_T_OPT_GROW]);
    mx_x64_test8_al(hot);
    mx_opt_fail(o, MX_X64_CC_E, val->snap);
    mx_x64_jmp(hot, top);
    o->cc.cold = o->cc.hot;
    o->cc.hot = near;
}

void mx_opt_emit_barrier(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_jit_bit_t *bit = &o->vm->jit.layout.head_barrier;
    const mx_jit_bit_t *black = &o->vm->jit.layout.head_black;
    int32_t last_at = (int32_t)(offsetof(mx_gc_t, dirty) + offsetof(mx_gc_dirty_t, last_base));
    mx_x64_reg_t t = mx_opt_use_g(o, o->vals[v].a, MX_X64_RAX);
    mx_x64_test8_mi(hot, t, (int32_t)bit->off, bit->mask);
    uint8_t *marked = mx_jit_label(hot, MX_X64_CC_NE);
    uint8_t *done = hot->p;
    mx_x64_t near = o->cc.hot;
    o->cc.hot = o->cc.cold;
    mx_x64_patch(marked, hot->p);
    mx_x64_test8_mi(hot, t, (int32_t)black->off, black->mask);
    uint8_t *is_black = mx_jit_label(hot, MX_X64_CC_NE);
    mx_x64_mov_rr(hot, MX_X64_RDX, t);
    if (t != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, t);
    }
    mx_x64_alu_ri(hot, MX_X64_ALU_AND, MX_X64_RAX, -(int32_t)MX_GC_BLOCK_SIZE);
    mx_x64_alu_rr(hot, MX_X64_ALU_SUB, MX_X64_RDX, MX_X64_RAX);
    mx_x64_shift_i(hot, MX_X64_SHIFT_SHR, MX_X64_RDX, 7);
    mx_x64_push(hot, MX_X64_RDX);
    mx_x64_load(hot, MX_X64_RDX, MX_X64_R12, (int32_t)offsetof(mx_t, gc));
    mx_x64_cmp_mr(hot, MX_X64_RDX, last_at, MX_X64_RAX);
    mx_x64_pop(hot, MX_X64_RDX);
    uint8_t *other = mx_jit_label(hot, MX_X64_CC_NE);
    mx_x64_bts_mr(hot, MX_X64_RAX, (int32_t)offsetof(mx_gc_block_t, card), MX_X64_RDX);
    mx_x64_jmp(hot, done);
    mx_x64_patch(is_black, hot->p);
    mx_x64_patch(other, hot->p);
    t = mx_opt_use_g(o, o->vals[v].a, MX_X64_RAX);
    if (t != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, t);
    }
    mx_x64_call_rip(hot, &o->vm->jit.slots[MX_JIT_SLOT_T_OPT_BARRIER]);
    mx_x64_jmp(hot, done);
    o->cc.cold = o->cc.hot;
    o->cc.hot = near;
}

void mx_opt_emit_upval_near(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_cmp16_mi(hot, mx_opt_use_g(o, val->d, MX_X64_RAX), 0, val->kind);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_x64_reg_t from = mx_opt_use_g(o, val->c, MX_X64_RAX);
    if (val->kind == MX_KIND_FLOAT) {
        uint32_t x = mx_opt_dst_x(o, v);
        mx_x64_movsd_load(hot, x, from, 0);
        mx_opt_done_x(o, v, x);
    } else {
        mx_x64_reg_t d = mx_opt_dst_g(o, v);
        mx_x64_load(hot, d, from, 0);
        mx_opt_done_g(o, v, d);
    }
}

void mx_opt_emit_upval(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t cl = mx_opt_use_g(o, val->a, MX_X64_RAX);
    mx_x64_load(hot, MX_X64_RAX, cl, (int32_t)(offsetof(mx_obj_closure_t, upvals) + val->imm * sizeof(mx_obj_upval_t *)));
    mx_x64_load(hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind_ptr));
    mx_x64_cmp16_mi(hot, MX_X64_RDX, 0, val->kind);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    mx_x64_load(hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, val_ptr));
    mx_x64_load(hot, MX_X64_RAX, MX_X64_RAX, 0);
    if (val->kind == MX_KIND_FLOAT) {
        uint32_t x = mx_opt_dst_x(o, v);
        mx_x64_movq_xr(hot, x, MX_X64_RAX);
        mx_opt_done_x(o, v, x);
    } else {
        mx_opt_done_g(o, v, MX_X64_RAX);
    }
}

_Static_assert(offsetof(mx_obj_table_t, inline_entries) == offsetof(mx_obj_table_t, inline_array), "an embedded hash and an embedded array start at the same place");

void mx_opt_emit_near(mx_opt_t *o, const uint8_t *top, mx_x64_reg_t d, mx_x64_reg_t t, int32_t at) {
    mx_x64_t *hot = &o->cc.hot;
    mx_x64_t *cold = &o->cc.cold;
    mx_opt_far_t *far = mx_arena_alloc(&o->rb->block->func->unit->arena, sizeof(mx_opt_far_t));
    *far = (mx_opt_far_t) { .site = hot->p, .at = at, .d = d, .t = t };
    mx_x64_lea(hot, d, t, (int32_t)offsetof(mx_obj_table_t, inline_array));
    mx_x64_cmp_mr(hot, t, at, d);
    mx_x64_patch(mx_jit_label(hot, MX_X64_CC_NE), cold->p);
    far->end = hot->p;
    mx_x64_alu32_mi8(cold, MX_X64_ALU_SUB, MX_X64_R12, (int32_t)offsetof(mx_t, jit.far), 1);
    uint8_t *due = mx_jit_label(cold, MX_X64_CC_B);
    mx_x64_load(cold, d, t, at);
    mx_x64_jmp(cold, hot->p);
    mx_x64_patch(due, cold->p);
    mx_x64_mov_ri(cold, MX_X64_RAX, (uint64_t)(uintptr_t)far);
    mx_x64_call_rip(cold, &o->vm->jit.slots[MX_JIT_SLOT_T_OPT_FAR]);
    mx_x64_jmp(cold, top);
}

void mx_opt_emit_entries(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_jit_layout_t *layout = &o->vm->jit.layout;
    const uint8_t *top = hot->p;
    mx_x64_reg_t t = mx_opt_use_g(o, val->a, MX_X64_RDX);
    mx_x64_reg_t d = mx_opt_dst_g(o, v);
    mx_x64_cc_t cc;
    if (val->op == MX_OPT_OP_GROOM) {
        cc = MX_X64_CC_NE;
    } else {
        cc = MX_X64_CC_B;
    }
    mx_x64_cmp8_mi(hot, t, (int32_t)layout->hash_room.off, mx_jit_room_code(layout, (uint32_t)val->imm));
    mx_opt_fail(o, cc, val->snap);
    if (d != t && o->blocks[val->block].depth != 0 && mx_table_hash_cap_of((uint8_t)val->imm) <= MX_TABLE_SNUG_CAP) {
        mx_opt_emit_near(o, top, d, t, (int32_t)offsetof(mx_obj_table_t, entries));
    } else {
        mx_x64_load(hot, d, t, (int32_t)offsetof(mx_obj_table_t, entries));
    }
    mx_opt_done_g(o, v, d);
}

void mx_opt_emit_absent(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t entries = mx_opt_use_g(o, val->a, MX_X64_RDX);
    uint32_t hash = ((const mx_str_t *)(uintptr_t)val->imm)->hash;
    uint32_t probes = val->extra & 0xff;
    size_t mask = mx_table_hash_cap_of((uint8_t)(val->extra >> 16)) - 1;
    for (uint32_t i = 0; i < probes; i++) {
        int32_t at = (int32_t)(((hash + i) & mask) * sizeof(mx_table_entry_t));
        mx_x64_cmp32_mi(hot, entries, at + (int32_t)offsetof(mx_table_entry_t, hash), (int32_t)hash);
        mx_opt_fail(o, MX_X64_CC_E, val->snap);
    }
    if ((val->extra & 0x100) != 0) {
        int32_t at = (int32_t)(((hash + probes) & mask) * sizeof(mx_table_entry_t));
        mx_x64_cmp16_mi(hot, entries, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_NIL);
        mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    }
}

void mx_opt_emit_guard(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_jit_layout_t *layout = &o->vm->jit.layout;
    if (val->op == MX_OPT_OP_GCMP && val->cc == MX_X64_CC_BE && mx_opt_is_const(o, val->b) && o->vals[val->b].imm == MX_OPT_U32) {
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RDX);
        mx_x64_mov32_rr(hot, MX_X64_RAX, ra);
        mx_x64_alu_rr(hot, MX_X64_ALU_CMP, MX_X64_RAX, ra);
        mx_opt_fail(o, MX_X64_CC_NE, val->snap);
    } else if (val->op == MX_OPT_OP_GCMP && val->cc == MX_X64_CC_B && o->vals[val->a].op == MX_OPT_OP_CONST && mx_jit_fits32(o->vals[val->a].imm) && !o->vals[val->b].is_folded) {
        mx_opt_cmp(o, val->b, val->a);
        mx_opt_fail(o, MX_X64_CC_BE, val->snap);
    } else if (val->op == MX_OPT_OP_GCMP) {
        mx_opt_cmp(o, val->a, val->b);
        mx_opt_fail(o, val->cc ^ 1, val->snap);
    } else if (val->op == MX_OPT_OP_GELEM) {
        mx_opt_mem_t mem = mx_opt_mem_of(o, v);
        if (mem.index == MX_JIT_NONE) {
            mx_x64_cmp16_mi(hot, mem.base, mem.disp, val->kind);
        } else {
            mx_x64_cmp16_xi(hot, mem.base, mem.index, mem.disp, val->kind);
        }
        mx_opt_fail_noted(o, val, &mem);
    } else {
        mx_x64_reg_t ra = mx_opt_use_g(o, val->a, MX_X64_RDX);
        if (val->op == MX_OPT_OP_GINTERN) {
            mx_x64_test8_mi(hot, ra, (int32_t)layout->str_interned.off, layout->str_interned.mask);
            mx_opt_fail(o, MX_X64_CC_E, val->snap);
        } else if (val->op == MX_OPT_OP_GNOHASH && val->extra != 0) {
            mx_x64_test8_mi(hot, ra, (int32_t)layout->table_int_hash.off, layout->table_int_hash.mask);
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        } else if (val->op == MX_OPT_OP_GNOHASH) {
            mx_x64_test8_mi(hot, ra, (int32_t)layout->table_index_hash.off, layout->table_index_hash.mask);
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        } else if (val->op == MX_OPT_OP_GFUNC) {
            mx_x64_mov_ri(hot, MX_X64_RAX, val->imm);
            mx_x64_cmp_mr(hot, ra, (int32_t)offsetof(mx_obj_closure_t, block), MX_X64_RAX);
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        } else if (val->op == MX_OPT_OP_GDEEP) {
            mx_x64_cmp_mr(hot, MX_X64_R12, (int32_t)offsetof(mx_t, jit.deep_max), ra);
            mx_opt_fail(o, MX_X64_CC_BE, val->snap);
        } else if (val->op == MX_OPT_OP_GCLEAR) {
            uint32_t hash = ((const mx_str_t *)(uintptr_t)val->imm)->hash;
            mx_x64_test8_mi(hot, ra, mx_jit_name_at(hash), mx_jit_name_mask(hash));
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        } else if (val->op == MX_OPT_OP_GFLAT) {
            mx_x64_test8_mi(hot, ra, (int32_t)layout->str_rope.off, layout->str_rope.mask);
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        } else if (val->op == MX_OPT_OP_GAKIND) {
            mx_x64_cmp16_mi(hot, ra, (int32_t)offsetof(mx_obj_table_t, akind), val->kind);
            mx_opt_fail_noted(o, val, &(mx_opt_mem_t) { .base = ra, .index = MX_JIT_NONE });
        } else if (val->op == MX_OPT_OP_GMIXED) {
            mx_x64_test8_mi(hot, ra, (int32_t)offsetof(mx_obj_table_t, akind) + 1, MX_TABLE_TRACK >> 8);
            mx_opt_fail(o, MX_X64_CC_E, val->snap);
        } else if (val->op == MX_OPT_OP_GMETA) {
            mx_x64_cmp_mi(hot, ra, (int32_t)offsetof(mx_obj_table_t, meta), 0);
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        } else {
            int32_t at = (int32_t)(val->extra * sizeof(mx_table_entry_t));
            if (val->kind == MX_KIND_MIXED) {
                mx_x64_cmp16_mi(hot, ra, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
            } else {
                mx_x64_cmp32_mi(hot, ra, at + (int32_t)offsetof(mx_table_entry_t, key_kind), (int32_t)(((uint32_t)val->kind << 16) | MX_KIND_STRING));
            }
            mx_opt_fail_noted(o, val, &(mx_opt_mem_t) { .base = ra, .index = MX_JIT_NONE });
            mx_x64_mov_ri(hot, MX_X64_RAX, val->imm);
            mx_x64_cmp_mr(hot, ra, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
            mx_opt_fail(o, MX_X64_CC_NE, val->snap);
        }
    }
}

void mx_opt_emit_val(mx_opt_t *o, uint32_t v) {
    mx_opt_op_t op = o->vals[v].op;
    const mx_opt_val_t *by = &o->vals[o->vals[v].b];
    bool is_alu = op >= MX_OPT_OP_ADD && op <= MX_OPT_OP_XOR;
    if (o->vals[v].is_folded) {
        return;
    } else if (is_alu && by->is_folded && by->op == MX_OPT_OP_SHL) {
        mx_opt_emit_lea(o, v);
    } else if (is_alu && by->is_folded && by->op == MX_OPT_OP_NOT) {
        mx_opt_emit_andn(o, v);
    } else if (is_alu && by->is_folded) {
        mx_opt_emit_alu_mem(o, v);
    } else if (op == MX_OPT_OP_SHL || op == MX_OPT_OP_SHR || op == MX_OPT_OP_ROR32) {
        mx_opt_emit_shift(o, v);
    } else if (is_alu || op == MX_OPT_OP_NEG || op == MX_OPT_OP_NOT) {
        mx_opt_emit_alu(o, v);
    } else if (op == MX_OPT_OP_DIVC || op == MX_OPT_OP_MODC) {
        mx_opt_emit_divc(o, v);
    } else if (op == MX_OPT_OP_DIV || op == MX_OPT_OP_MOD) {
        mx_opt_emit_div(o, v);
    } else if (op == MX_OPT_OP_SELECT || op == MX_OPT_OP_ABS) {
        mx_opt_emit_select(o, v);
    } else if (op >= MX_OPT_OP_FADD && op <= MX_OPT_OP_I2F) {
        mx_opt_emit_float(o, v);
    } else if (op == MX_OPT_OP_FFLOOR || op == MX_OPT_OP_FMODP || op == MX_OPT_OP_FCALL) {
        mx_opt_emit_math(o, v);
    } else if (op == MX_OPT_OP_GWHOLE) {
        mx_opt_emit_whole(o, v);
    } else if (op == MX_OPT_OP_GMETHODS) {
        mx_opt_emit_methods(o, v);
    } else if (op == MX_OPT_OP_GMATH) {
        mx_opt_emit_fn(o, v);
    } else if (op == MX_OPT_OP_UVALUE || op == MX_OPT_OP_UKIND) {
        mx_opt_emit_upval_at(o, v);
    } else if (op == MX_OPT_OP_ONLY) {
        mx_opt_emit_only(o, v);
    } else if (op == MX_OPT_OP_GNUM) {
        mx_opt_emit_number(o, v);
    } else if (op == MX_OPT_OP_KLOAD) {
        mx_opt_emit_kind(o, v);
    } else if (op >= MX_OPT_OP_ABASE && op <= MX_OPT_OP_BLOAD) {
        mx_opt_emit_load(o, v);
    } else if ((op == MX_OPT_OP_ASTORE && o->vals[o->vals[v].c].is_folded) || (op == MX_OPT_OP_SSTORE && by->is_folded)) {
        mx_opt_emit_rmw(o, v);
    } else if (op == MX_OPT_OP_BARRIER) {
        mx_opt_emit_barrier(o, v);
    } else if (op == MX_OPT_OP_APPEND) {
        mx_opt_emit_append(o, v);
    } else if (op == MX_OPT_OP_USTORE) {
        mx_opt_emit_upval_set(o, v);
    } else if (op == MX_OPT_OP_GSLOT) {
        mx_opt_emit_slot(o, v);
    } else if (op == MX_OPT_OP_GINDEX) {
        mx_opt_emit_index(o, v);
    } else if (op == MX_OPT_OP_GCHAR) {
        mx_opt_emit_char(o, v);
    } else if (op == MX_OPT_OP_GFLOOR) {
        mx_opt_emit_floor(o, v);
    } else if (op == MX_OPT_OP_GCHAIN) {
        mx_opt_emit_chain(o, v);
    } else if (op == MX_OPT_OP_GSTD) {
        mx_opt_emit_std(o, v);
    } else if (op == MX_OPT_OP_GPAIR) {
        mx_opt_emit_pair(o, v);
    } else if (op == MX_OPT_OP_GWAY) {
        mx_opt_emit_way(o, v);
    } else if (op == MX_OPT_OP_GNOGC) {
        mx_opt_emit_nogc(o, v);
    } else if (mx_opt_is_effect(op)) {
        mx_opt_emit_store(o, v);
    } else if (op == MX_OPT_OP_UPVAL && o->vals[v].c != 0) {
        mx_opt_emit_upval_near(o, v);
    } else if (op == MX_OPT_OP_UPVAL) {
        mx_opt_emit_upval(o, v);
    } else if (op == MX_OPT_OP_ENTRIES || op == MX_OPT_OP_GROOM) {
        mx_opt_emit_entries(o, v);
    } else if (op == MX_OPT_OP_GABSENT) {
        mx_opt_emit_absent(o, v);
    } else if (op != MX_OPT_OP_PHI) {
        mx_opt_emit_guard(o, v);
    }
}

uint32_t mx_opt_moves(const mx_opt_t *o, uint32_t from, uint32_t to, mx_opt_move_t *moves) {
    const mx_opt_block_t *block = &o->blocks[to];
    uint32_t n = 0;
    uint32_t at = 0;
    while (at < block->npreds && block->preds[at] != from) {
        at += 1;
    }
    for (uint32_t i = 0; i < block->vals.len; i++) {
        uint32_t v = block->vals.ptr[i];
        if (o->vals[v].op == MX_OPT_OP_PHI) {
            uint32_t arg = o->phi_args[o->vals[v].extra + at];
            mx_opt_move_t move = (mx_opt_move_t) { .dst = mx_opt_loc(o, v), .src = mx_opt_loc(o, arg), .val = arg };
            if (!mx_opt_loc_same(&move.dst, &move.src)) {
                moves[n] = move;
                n += 1;
            }
        }
    }
    return n;
}

void mx_opt_emit_move(mx_opt_t *o, const mx_opt_move_t *move) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_loc_t *d = &move->dst;
    const mx_opt_loc_t *s = &move->src;
    uint64_t imm = o->vals[move->val].imm;
    if (s->place == MX_OPT_PLACE_CELL) {
        mx_x64_mov_ri(hot, MX_X64_RDX, imm);
        mx_x64_load(hot, MX_X64_RDX, MX_X64_RDX, 0);
        mx_opt_emit_move(o, &(mx_opt_move_t) { .dst = *d, .src = { .place = MX_OPT_PLACE_G, .at = MX_X64_RDX }, .val = move->val });
    } else if (d->place == MX_OPT_PLACE_G && s->place == MX_OPT_PLACE_G) {
        mx_x64_mov_rr(hot, (mx_x64_reg_t)d->at, (mx_x64_reg_t)s->at);
    } else if (d->place == MX_OPT_PLACE_G && s->place == MX_OPT_PLACE_X) {
        mx_x64_movq_rx(hot, (mx_x64_reg_t)d->at, s->at);
    } else if (d->place == MX_OPT_PLACE_G && s->place == MX_OPT_PLACE_REMAT) {
        mx_x64_mov_ri(hot, (mx_x64_reg_t)d->at, imm);
    } else if (d->place == MX_OPT_PLACE_G) {
        mx_x64_load(hot, (mx_x64_reg_t)d->at, mx_opt_loc_base(s), mx_opt_loc_disp(s));
    } else if (d->place == MX_OPT_PLACE_X && s->place == MX_OPT_PLACE_X) {
        mx_x64_movaps(hot, d->at, s->at);
    } else if (d->place == MX_OPT_PLACE_X && s->place == MX_OPT_PLACE_G) {
        mx_x64_movq_xr(hot, d->at, (mx_x64_reg_t)s->at);
    } else if (d->place == MX_OPT_PLACE_X && s->place == MX_OPT_PLACE_REMAT && imm == 0) {
        mx_x64_xorpd(hot, d->at, d->at);
    } else if (d->place == MX_OPT_PLACE_X && s->place == MX_OPT_PLACE_REMAT) {
        mx_x64_mov_ri(hot, MX_X64_RDX, imm);
        mx_x64_movq_xr(hot, d->at, MX_X64_RDX);
    } else if (d->place == MX_OPT_PLACE_X) {
        mx_x64_movsd_load(hot, d->at, mx_opt_loc_base(s), mx_opt_loc_disp(s));
    } else if (s->place == MX_OPT_PLACE_G) {
        mx_x64_store(hot, mx_opt_loc_base(d), mx_opt_loc_disp(d), (mx_x64_reg_t)s->at);
    } else if (s->place == MX_OPT_PLACE_X) {
        mx_x64_movsd_store(hot, mx_opt_loc_base(d), mx_opt_loc_disp(d), s->at);
    } else if (s->place == MX_OPT_PLACE_REMAT && mx_jit_fits32(imm)) {
        mx_x64_store_i32(hot, mx_opt_loc_base(d), mx_opt_loc_disp(d), (int32_t)imm);
    } else if (s->place == MX_OPT_PLACE_REMAT) {
        mx_x64_mov_ri(hot, MX_X64_RDX, imm);
        mx_x64_store(hot, mx_opt_loc_base(d), mx_opt_loc_disp(d), MX_X64_RDX);
    } else {
        mx_x64_load(hot, MX_X64_RDX, mx_opt_loc_base(s), mx_opt_loc_disp(s));
        mx_x64_store(hot, mx_opt_loc_base(d), mx_opt_loc_disp(d), MX_X64_RDX);
    }
}

void mx_opt_emit_moves(mx_opt_t *o, uint32_t from, uint32_t to) {
    mx_opt_move_t moves[MX_OPT_REGS];
    uint32_t left = mx_opt_moves(o, from, to, moves);
    while (left != 0) {
        bool is_done = false;
        for (uint32_t i = 0; i < left && !is_done; i++) {
            bool is_blocked = false;
            for (uint32_t j = 0; j < left; j++) {
                is_blocked = is_blocked || (j != i && mx_opt_loc_same(&moves[j].src, &moves[i].dst));
            }
            if (!is_blocked) {
                mx_opt_emit_move(o, &moves[i]);
                moves[i] = moves[left - 1];
                left -= 1;
                is_done = true;
            }
        }
        if (!is_done) {
            mx_opt_loc_t held = moves[0].dst;
            mx_opt_loc_t scratch;
            if (held.place == MX_OPT_PLACE_X) {
                scratch = (mx_opt_loc_t) { .place = MX_OPT_PLACE_X, .at = MX_JIT_XMM_SCRATCH };
            } else {
                scratch = (mx_opt_loc_t) { .place = MX_OPT_PLACE_G, .at = MX_X64_RAX };
            }
            mx_opt_emit_move(o, &(mx_opt_move_t) { .dst = scratch, .src = held });
            for (uint32_t j = 0; j < left; j++) {
                if (mx_opt_loc_same(&moves[j].src, &held)) {
                    moves[j].src = scratch;
                }
            }
        }
    }
}

bool mx_opt_is_back(const mx_opt_t *o, uint32_t from, uint32_t to) {
    return o->blocks[to].is_head && o->blocks[from].order >= o->blocks[to].order;
}

void mx_opt_emit_edge(mx_opt_t *o, uint32_t from, uint32_t i, uint32_t next) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t to = o->blocks[from].succs[i];
    if (to == MX_OPT_EXIT) {
        uint8_t *site = mx_jit_label_jmp(hot);
        mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = o->blocks[from].snaps[i], .to = MX_OPT_EXIT });
    } else {
        mx_opt_emit_moves(o, from, to);
        if (mx_opt_is_back(o, from, to) && to == 1 && o->is_append && o->rb->tier->opt_flips < MX_OPT_FLIPS) {
            mx_x64_alu32_mi8(hot, MX_X64_ALU_SUB, MX_X64_R12, (int32_t)offsetof(mx_t, jit.heat), 1);
            uint8_t *site = mx_jit_label(hot, MX_X64_CC_B);
            mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = o->blocks[to].poll, .to = MX_OPT_EXIT, .is_heat = true });
        }
        if (mx_opt_is_back(o, from, to)) {
            mx_x64_cmp8_mi(hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
            mx_opt_goto(o, to, mx_jit_label(hot, MX_X64_CC_E));
            uint8_t *site = mx_jit_label_jmp(hot);
            mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = o->blocks[to].poll, .to = MX_OPT_EXIT, .is_poll = true });
        } else if (to != next) {
            mx_opt_goto(o, mx_opt_past_blank(o, to), mx_jit_label_jmp(hot));
        }
    }
}

uint32_t mx_opt_past_blank(const mx_opt_t *o, uint32_t to) {
    mx_opt_move_t moves[MX_OPT_REGS];
    const mx_opt_block_t *block = &o->blocks[to];
    while (block->vals.len == 0 && block->term == MX_OPT_TERM_JUMP && !block->is_head && block->succs[0] != MX_OPT_EXIT && !mx_opt_is_back(o, to, block->succs[0]) && mx_opt_moves(o, to, block->succs[0], moves) == 0) {
        to = block->succs[0];
        block = &o->blocks[to];
    }
    return to;
}

void mx_opt_emit_jcc(mx_opt_t *o, mx_x64_cc_t cc, uint32_t b, uint32_t i) {
    uint32_t to = o->blocks[b].succs[i];
    mx_opt_move_t moves[MX_OPT_REGS];
    uint8_t *site = mx_jit_label(&o->cc.hot, cc);
    if (to == MX_OPT_EXIT) {
        mx_opt_leave_at(o, (mx_opt_exit_t) { .site = site, .snap = o->blocks[b].snaps[i], .to = MX_OPT_EXIT });
    } else if (!mx_opt_is_back(o, b, to) && mx_opt_moves(o, b, to, moves) == 0) {
        mx_opt_goto(o, mx_opt_past_blank(o, to), site);
    } else {
        mx_x64_t hot = o->cc.hot;
        o->cc.hot = o->cc.cold;
        mx_x64_patch(site, o->cc.hot.p);
        mx_opt_emit_edge(o, b, i, MX_OPT_EXIT);
        o->cc.cold = o->cc.hot;
        o->cc.hot = hot;
    }
}

void mx_opt_emit_term(mx_opt_t *o, uint32_t b, uint32_t next) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_block_t *block = &o->blocks[b];
    const mx_opt_val_t *last_val = &o->vals[0];
    if (block->vals.len != 0) {
        last_val = &o->vals[block->vals.ptr[block->vals.len - 1]];
    }
    if (block->term == MX_OPT_TERM_JUMP) {
        mx_opt_emit_edge(o, b, 0, next);
    } else if (last_val->op == MX_OPT_OP_GPAIR && last_val->is_folded) {
        mx_opt_cmp(o, block->a, block->b);
        mx_opt_emit_jcc(o, MX_X64_CC_E, b, 0);
        mx_opt_cmp(o, last_val->a, last_val->c);
        mx_opt_fail(o, MX_X64_CC_NE, last_val->snap);
        mx_opt_emit_edge(o, b, 1, next);
    } else if (block->term == MX_OPT_TERM_FEQ) {
        uint32_t xb = mx_opt_use_x(o, block->b, MX_JIT_XMM_SCRATCH - 1);
        mx_x64_ucomisd_rr(hot, mx_opt_use_x(o, block->a, MX_JIT_XMM_SCRATCH), xb);
        mx_opt_emit_jcc(o, MX_X64_CC_P, b, 1);
        mx_opt_emit_jcc(o, MX_X64_CC_NE, b, 1);
        mx_opt_emit_edge(o, b, 0, next);
    } else {
        mx_x64_cc_t cc;
        if (block->term == MX_OPT_TERM_BR) {
            mx_opt_cmp(o, block->a, block->b);
            cc = block->cc;
        } else {
            uint32_t xa = mx_opt_use_x(o, block->a, MX_JIT_XMM_SCRATCH - 1);
            mx_x64_ucomisd_rr(hot, mx_opt_use_x(o, block->b, MX_JIT_XMM_SCRATCH), xa);
            if (block->term == MX_OPT_TERM_FLT) {
                cc = MX_X64_CC_A;
            } else {
                cc = MX_X64_CC_AE;
            }
        }
        uint32_t last = 1;
        bool is_taken_near = block->succs[0] != MX_OPT_EXIT && (block->succs[1] == MX_OPT_EXIT || (!mx_opt_is_back(o, b, block->succs[1]) && (block->succs[0] == next || o->blocks[block->succs[0]].depth > o->blocks[block->succs[1]].depth)));
        if (is_taken_near && (block->succs[1] == MX_OPT_EXIT || block->succs[1] != next || mx_opt_is_back(o, b, block->succs[0]))) {
            last = 0;
            cc ^= 1;
        }
        mx_opt_emit_jcc(o, cc, b, last ^ 1);
        mx_opt_emit_edge(o, b, last, next);
    }
}

mx_opt_loc_t mx_opt_item_loc(const mx_opt_t *o, const mx_opt_item_t *item, bool is_deep) {
    const mx_opt_val_t *val = &o->vals[item->val];
    if (is_deep && val->op == MX_OPT_OP_PARAM && val->imm == item->reg) {
        return (mx_opt_loc_t) { .place = MX_OPT_PLACE_HOME, .at = item->reg };
    } else {
        return mx_opt_loc(o, item->val);
    }
}

void mx_opt_rt_deep(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_version_t *rb) {
    const mx_val_t *slots = vm->thread->slots;
    size_t step = mx_opt_deep_step(rb);
    size_t depth = vm->jit.deep;
    mx_val_t *first = base - depth * step;
    for (uint32_t r = 0; r < rec->nkinds && depth != 0; r++) {
        if (r >= rb->nkinds || rb->kinds[r] != rec->kinds[r]) {
            first[r].bits = 0;
        }
    }
    for (size_t k = 1; k <= depth; k++) {
        mx_val_t *at = first + k * step;
        at[-2].bits = (uint64_t)(at - step - slots) - MX_IR_FRAME_WORDS;
        at[-1].bits = (uint64_t)(uintptr_t)rec;
        if (k != depth) {
            memcpy(at, first, sizeof(mx_val_t) * rec->nkinds);
        }
    }
}

void mx_opt_emit_deep(mx_opt_t *o, uint32_t depth) {
    mx_x64_t *cold = &o->cc.cold;
    mx_opt_loc_t loc = mx_opt_loc(o, depth);
    if (loc.place == MX_OPT_PLACE_G) {
        mx_x64_mov_rr(cold, MX_X64_RAX, (mx_x64_reg_t)loc.at);
    } else {
        mx_x64_load(cold, MX_X64_RAX, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc));
    }
    mx_x64_store(cold, MX_X64_R12, (int32_t)offsetof(mx_t, jit.deep), MX_X64_RAX);
    mx_x64_imul_rri(cold, MX_X64_RAX, MX_X64_RAX, (int32_t)(mx_opt_deep_step(o->rb) * sizeof(mx_val_t)));
    mx_x64_alu_rr(cold, MX_X64_ALU_ADD, MX_X64_RBX, MX_X64_RAX);
}

void mx_opt_emit_state(mx_opt_t *o, const mx_opt_snap_t *snap) {
    mx_x64_t *cold = &o->cc.cold;
    uint32_t ncopies = 0;
    uint32_t n = snap->n;
    bool is_deep = n != 0 && o->items[snap->first + n - 1].reg == MX_OPT_ITEM_DEEP;
    if (is_deep) {
        n -= 1;
    }
    for (uint32_t pass = 0; pass < 2; pass++) {
        ncopies = 0;
        if (is_deep && pass == 1) {
            mx_opt_emit_deep(o, o->items[snap->first + n].val);
        }
        for (uint32_t i = 0; i < n; i++) {
            const mx_opt_item_t *item = &o->items[snap->first + i];
            const mx_opt_val_t *val = &o->vals[item->val];
            mx_opt_loc_t loc = mx_opt_item_loc(o, item, is_deep);
            mx_x64_reg_t home = MX_X64_RBX;
            int32_t to = mx_jit_disp(item->reg);
            if (item->reg >= MX_OPT_ITEM_OBJ) {
                home = MX_X64_R12;
                to = (int32_t)(offsetof(mx_t, jit.spill) + (MX_OPT_OBJ_AT + item->reg - MX_OPT_ITEM_OBJ) * sizeof(uint64_t));
            }
            bool is_home = !is_deep && val->op == MX_OPT_OP_PARAM && val->imm == item->reg;
            bool is_copy = !is_home && loc.place == MX_OPT_PLACE_HOME;
            int32_t copy_at = (int32_t)(offsetof(mx_t, jit.spill) + (MX_OPT_SPILLS + ncopies) * sizeof(uint64_t));
            if (is_copy) {
                ncopies += 1;
            }
            if (is_copy && pass == 0) {
                mx_x64_load(cold, MX_X64_RAX, MX_X64_RBX, mx_jit_disp(loc.at));
                mx_x64_store(cold, MX_X64_R12, copy_at, MX_X64_RAX);
            } else if (is_copy) {
                mx_x64_load(cold, MX_X64_RAX, MX_X64_R12, copy_at);
                mx_x64_store(cold, home, to, MX_X64_RAX);
            } else if (pass == 1 && !is_home && loc.place == MX_OPT_PLACE_G) {
                mx_x64_store(cold, home, to, (mx_x64_reg_t)loc.at);
            } else if (pass == 1 && !is_home && loc.place == MX_OPT_PLACE_X) {
                mx_x64_movsd_store(cold, home, to, loc.at);
            } else if (pass == 1 && !is_home && loc.place == MX_OPT_PLACE_SPILL) {
                mx_x64_load(cold, MX_X64_RAX, MX_X64_R12, mx_opt_loc_disp(&loc));
                mx_x64_store(cold, home, to, MX_X64_RAX);
            } else if (pass == 1 && !is_home && loc.place == MX_OPT_PLACE_CELL) {
                mx_x64_mov_ri(cold, MX_X64_RAX, val->imm);
                mx_x64_load(cold, MX_X64_RAX, MX_X64_RAX, 0);
                mx_x64_store(cold, home, to, MX_X64_RAX);
            } else if (pass == 1 && !is_home && mx_jit_fits32(val->imm)) {
                mx_x64_store_i32(cold, home, to, (int32_t)val->imm);
            } else if (pass == 1 && !is_home) {
                mx_x64_mov_ri(cold, MX_X64_RAX, val->imm);
                mx_x64_store(cold, home, to, MX_X64_RAX);
            }
        }
    }
    if (is_deep) {
        mx_x64_mov_rr(cold, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_rr(cold, MX_X64_RSI, MX_X64_RBX);
        mx_x64_mov_ri(cold, MX_X64_RDX, (uint64_t)(uintptr_t)o->deep_rec);
        mx_x64_mov_ri(cold, MX_X64_RCX, (uint64_t)(uintptr_t)o->rb);
        mx_x64_mov_ri(cold, MX_X64_RAX, (uint64_t)(uintptr_t)mx_opt_rt_deep);
        mx_x64_call_r(cold, MX_X64_RAX);
    }
    mx_opt_emit_makes(o, snap);
}

void mx_opt_emit_frames(mx_opt_t *o, uint32_t f) {
    mx_x64_t *cold = &o->cc.cold;
    const mx_opt_frame_t *frame = &o->frames[f];
    if (frame->parent != 0) {
        mx_opt_emit_frames(o, frame->parent);
    }
    mx_x64_lea(cold, MX_X64_RAX, MX_X64_RCX, (int32_t)o->frames[frame->parent].off - 2);
    if (frame->is_tail) {
        mx_x64_btc_i(cold, MX_X64_RAX, 63);
    }
    mx_x64_store(cold, MX_X64_RBX, mx_jit_disp(frame->off - 2), MX_X64_RAX);
    mx_x64_mov_ri(cold, MX_X64_RAX, (uint64_t)(uintptr_t)frame->rec);
    mx_x64_store(cold, MX_X64_RBX, mx_jit_disp(frame->off - 1), MX_X64_RAX);
}

void mx_opt_emit_room(mx_opt_t *o) {
    mx_x64_t *hot = &o->cc.hot;
    mx_x64_load(hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_mov_rr(hot, MX_X64_RDX, MX_X64_RBX);
    mx_x64_alu_rm(hot, MX_X64_ALU_SUB, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_shift_i(hot, MX_X64_SHIFT_SAR, MX_X64_RDX, 3);
    mx_x64_lea32(hot, MX_X64_RDX, MX_X64_RDX, (int32_t)(o->room + MX_RUN_SLACK + 2));
    mx_x64_cmp32_rm(hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
    mx_opt_fail(o, MX_X64_CC_A, o->blocks[0].poll);
    if (o->deep != 0) {
        mx_x64_load32(hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
        mx_x64_alu_rr(hot, MX_X64_ALU_SUB, MX_X64_RAX, MX_X64_RDX);
        mx_x64_mov_ri(hot, MX_X64_RCX, mx_opt_deep_step(o->rb));
        mx_x64_cqo(hot);
        mx_x64_idiv(hot, MX_X64_RCX);
        mx_x64_store(hot, MX_X64_R12, (int32_t)offsetof(mx_t, jit.deep_max), MX_X64_RAX);
    }
}

void mx_opt_emit_exit(mx_opt_t *o, const mx_opt_exit_t *exit) {
    mx_jit_cc_t *cc = &o->cc;
    mx_x64_t *cold = &cc->cold;
    const mx_opt_snap_t *snap = &o->snaps[exit->snap];
    mx_code_edge_t *edge = snap->edge;
    if (edge == NULL && snap->code != NULL && !exit->is_poll && !exit->is_miss && !exit->is_heat) {
        edge = mx_jit_cell(cc, snap->code);
    }
    mx_x64_patch(exit->site, cold->p);
    mx_opt_emit_state(o, snap);
    if (snap->frame != 0) {
        mx_x64_load(cold, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_mov_rr(cold, MX_X64_RCX, MX_X64_RBX);
        mx_x64_alu_rm(cold, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_shift_i(cold, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
        mx_opt_emit_frames(o, snap->frame);
        mx_x64_lea(cold, MX_X64_RBX, MX_X64_RBX, mx_jit_disp(o->frames[snap->frame].off));
    }
    if (exit->is_heat) {
        mx_jit_heat_leave(cc, o->rb, cc->hot.p);
    } else if (exit->is_poll) {
        mx_x64_mov_ri(cold, MX_X64_RAX, 0);
        mx_x64_mov_ri(cold, MX_X64_RDX, (uint64_t)(uintptr_t)snap->rb);
        mx_x64_jmp(cold, o->vm->jit.exit);
    } else if (exit->is_miss) {
        uint64_t ip = snap->ip;
        if (snap->code != NULL) {
            ip = sizeof(mx_code_entry_t);
        }
        if (exit->snap == o->blocks[0].poll) {
            mx_x64_mov_ri(cold, MX_X64_RAX, ip);
            mx_x64_mov_ri(cold, MX_X64_RDX, (uint64_t)(uintptr_t)snap->rb);
            mx_x64_jmp(cold, o->entry_tail);
        } else {
            mx_opt_out_t *out = mx_arena_alloc(&o->rb->block->func->unit->arena, sizeof(mx_opt_out_t));
            *out = (mx_opt_out_t) { .rb = snap->rb, .ip = (uint32_t)ip, .is_hoisted = snap->code != NULL };
            mx_x64_mov_ri(cold, MX_X64_RDX, (uint64_t)(uintptr_t)out);
            mx_x64_jmp(cold, o->miss_tail);
        }
    } else if (!snap->is_cut && (snap->frame != 0 || (edge->code != NULL && mx_opt_returns(o, mx_code_version(edge->code)->block)) || (edge->code == NULL && mx_opt_returns(o, edge->block)))) {
        mx_x64_mov_ri(cold, MX_X64_RSI, (uint64_t)(uintptr_t)edge);
        mx_x64_mov_ri(cold, MX_X64_RDX, (uint64_t)(uintptr_t)snap->rb);
        mx_x64_jmp(cold, o->side_tail);
    } else {
        cc->rb = snap->rb;
        cc->link_tail = NULL;
        if (edge->code != NULL && mx_code_version(edge->code)->block->id <= o->rb->block->id && mx_opt_can(o->vm, mx_code_version(edge->code))) {
            mx_x64_alu32_mi8(cold, MX_X64_ALU_SUB, MX_X64_R12, (int32_t)offsetof(mx_t, jit.heat), 1);
            uint8_t *cool = mx_jit_label(cold, MX_X64_CC_AE);
            mx_jit_heat_leave(cc, mx_code_version(edge->code), cc->hot.p);
            mx_x64_patch(cool, cold->p);
        }
        uint8_t *to = mx_jit_entry_of(cc, edge->code, 1);
        if (to != NULL) {
            mx_x64_jmp(cold, to);
        } else {
            uint8_t *site = mx_jit_label_jmp(cold);
            mx_jit_edge_stub(cc, site, edge, 1);
        }
    }
}

void mx_opt_emit_head(mx_opt_t *o) {
    for (uint32_t v = 1; v < o->nvals; v++) {
        const mx_opt_val_t *val = &o->vals[v];
        bool is_first = val->op == MX_OPT_OP_PARAM || (val->op == MX_OPT_OP_CONST && mx_opt_is_placed(o, v));
        mx_opt_loc_t loc = (mx_opt_loc_t) {};
        if (is_first) {
            loc = o->locs[mx_opt_class(o, v)];
        }
        if (is_first && loc.place != MX_OPT_PLACE_NONE && loc.place != MX_OPT_PLACE_HOME && loc.place != MX_OPT_PLACE_REMAT) {
            mx_opt_move_t move = (mx_opt_move_t) { .dst = loc, .src = { .place = MX_OPT_PLACE_REMAT }, .val = v };
            if (val->op == MX_OPT_OP_PARAM) {
                move.src = (mx_opt_loc_t) { .place = MX_OPT_PLACE_HOME, .at = (uint32_t)val->imm };
            }
            mx_opt_emit_move(o, &move);
        }
    }
}

void mx_opt_emit_miss_tail(mx_opt_t *o) {
    mx_x64_t *cold = &o->cc.cold;
    o->miss_tail = cold->p;
    mx_x64_push(cold, MX_X64_RDX);
    mx_x64_push(cold, MX_X64_RDX);
    mx_x64_mov_rr(cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(cold, MX_X64_RSI, (uint64_t)(uintptr_t)o->rb);
    mx_x64_call_rip(cold, &o->vm->jit.slots[MX_JIT_SLOT_OPT_MISS]);
    mx_x64_pop(cold, MX_X64_RDX);
    mx_x64_pop(cold, MX_X64_RDX);
    mx_x64_test_rr(cold, MX_X64_RAX, MX_X64_RAX);
    uint8_t *none = mx_jit_label(cold, MX_X64_CC_E);
    mx_x64_jmp_m(cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_patch(none, cold->p);
    mx_x64_load32(cold, MX_X64_RAX, MX_X64_RDX, (int32_t)offsetof(mx_opt_out_t, ip));
    mx_x64_load(cold, MX_X64_RDX, MX_X64_RDX, (int32_t)offsetof(mx_opt_out_t, rb));
    mx_x64_jmp(cold, o->vm->jit.exit);
}

void mx_opt_emit_entry_tail(mx_opt_t *o) {
    mx_x64_t *cold = &o->cc.cold;
    o->entry_tail = cold->p;
    mx_x64_push(cold, MX_X64_RAX);
    mx_x64_push(cold, MX_X64_RDX);
    mx_x64_mov_rr(cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(cold, MX_X64_RSI, (uint64_t)(uintptr_t)o->rb);
    mx_x64_mov_rr(cold, MX_X64_RDX, MX_X64_RBX);
    mx_x64_call_rip(cold, &o->vm->jit.slots[MX_JIT_SLOT_OPT_ENTRY]);
    mx_x64_pop(cold, MX_X64_RDX);
    mx_x64_pop(cold, MX_X64_RAX);
    mx_x64_jmp(cold, o->vm->jit.exit);
}

void mx_opt_emit(mx_opt_t *o) {
    mx_t *vm = o->vm;
    mx_jit_cc_t *cc = &o->cc;
    cc->rb = o->rb;
    cc->ip = o->rb->code;
    mx_jit_tails(cc);
    mx_jit_tail_code(cc, &cc->cold);
    uint8_t *poll = cc->cold.p;
    mx_jit_exit_to(cc, &cc->cold);
    mx_opt_emit_miss_tail(o);
    mx_opt_emit_entry_tail(o);
    o->side_tail = cc->cold.p;
    mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->cold, MX_X64_RCX, (uint64_t)(uintptr_t)o->rb);
    mx_x64_call_rip(&cc->cold, &vm->jit.slots[MX_JIT_SLOT_OPT_SIDE]);
    mx_x64_jmp_m(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_cmp8_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, poll);
    mx_x64_nop5(&cc->hot);
    mx_opt_emit_head(o);
    if (o->nframes > 1 || o->deep != 0) {
        mx_opt_emit_room(o);
    }
    if (o->has_fixed) {
        mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, jit.pokes), (int32_t)vm->jit.pokes);
        mx_opt_fail(o, MX_X64_CC_NE, o->blocks[0].poll);
    }
    for (uint32_t i = 0; i < o->norder && !o->is_bad; i++) {
        uint32_t b = o->order[i];
        mx_opt_block_t *block = &o->blocks[b];
        uint32_t pad = (uint32_t)(-(uintptr_t)cc->hot.p & (MX_JIT_HEAD_ALIGN - 1));
        if (block->is_head && pad >= 2) {
            mx_x64_u8(&cc->hot, 0xeb);
            mx_x64_u8(&cc->hot, (uint8_t)(pad - 2));
            pad -= 2;
        }
        for (uint32_t n = 0; n < pad && block->is_head; n++) {
            mx_x64_u8(&cc->hot, 0x90);
        }
        block->at = cc->hot.p;
        for (uint32_t n = 0; n < block->vals.len && !o->is_bad; n++) {
            mx_opt_emit_val(o, block->vals.ptr[n]);
            o->is_bad = o->is_bad || cc->hot.p + MX_JIT_HOP_ROOM > vm->jit.hot_end || cc->cold.p + MX_JIT_HOP_ROOM > vm->jit.cold_end;
        }
        uint32_t next = MX_OPT_EXIT;
        if (i + 1 < o->norder) {
            next = o->order[i + 1];
        }
        mx_opt_emit_term(o, b, next);
        if (block->is_pre && block->succs[0] == next && !o->is_bad) {
            mx_opt_emit_wide(o, next);
        }
        o->is_bad =o->is_bad || cc->hot.p + MX_JIT_HOP_ROOM > vm->jit.hot_end || cc->cold.p + MX_JIT_HOP_ROOM > vm->jit.cold_end;
    }
    for (uint32_t i = 0; i < o->nexits && !o->is_bad; i++) {
        const mx_opt_exit_t exit = o->exits[i];
        mx_opt_snap_t *snap = &o->snaps[exit.snap];
        if (exit.to != MX_OPT_EXIT) {
            mx_x64_patch(exit.site, o->blocks[exit.to].at);
        } else if (exit.is_miss && snap->miss != NULL) {
            mx_x64_patch(exit.site, snap->miss);
        } else {
            uint8_t *start = cc->cold.p;
            mx_opt_emit_exit(o, &exit);
            if (exit.is_miss) {
                snap->miss = start;
            }
        }
        o->is_bad = cc->cold.p + MX_JIT_HOP_ROOM > vm->jit.cold_end;
    }
}

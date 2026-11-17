
#include "cc.h"

mx_jit_plan_t mx_jit_plan(const mx_jit_cc_t *cc) {
    const mx_code_br_t *op = (const void *)cc->ip;
    uint8_t *taken = op->edges[0].code;
    uint8_t *other = op->edges[1].code;
    bool can_taken = mx_jit_can_stitch(cc, taken);
    bool can_other = mx_jit_can_stitch(cc, other);
    if (can_taken && can_other) {
        if (mx_code_entry(other)->count > mx_code_entry(taken)->count) {
            return MX_JIT_PLAN_OTHER;
        } else {
            return MX_JIT_PLAN_TAKEN;
        }
    } else if (can_taken) {
        return MX_JIT_PLAN_TAKEN;
    } else if (can_other) {
        return MX_JIT_PLAN_OTHER;
    } else {
        return MX_JIT_PLAN_NONE;
    }
}

void mx_jit_flush_plan(mx_jit_cc_t *cc, mx_jit_plan_t plan) {
    if (plan == MX_JIT_PLAN_NONE) {
        const mx_code_br_t *op = (const void *)cc->ip;
        const uint64_t *live0 = mx_jit_live(cc, op->edges[0].block);
        const uint64_t *live1 = mx_jit_live(cc, op->edges[1].block);
        mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live0, live1);
    }
}

uint8_t *mx_jit_side(mx_jit_cc_t *cc, mx_code_edge_t *edge) {
    uint8_t *side = cc->cold.p;
    const uint64_t *live = mx_jit_live(cc, edge->block);
    mx_jit_flush_live(cc, &cc->cold, UINT32_MAX, live, live);
    uint8_t *site = mx_jit_label_jmp(&cc->cold);
    mx_jit_edge_stub(cc, site, edge, MX_JIT_EDGE_SIDE);
    return side;
}

uint32_t mx_jit_edges(mx_jit_cc_t *cc, mx_jit_plan_t plan, mx_x64_cc_t taken) {
    mx_code_br_t *op = (void *)cc->ip;
    if (plan == MX_JIT_PLAN_TAKEN) {
        uint8_t *code = op->edges[1].code;
        if (mx_jit_can_stitch(cc, code)) {
            uint8_t *site = mx_jit_label(&cc->hot, taken ^ 1);
            mx_jit_push_pend(cc, code, site);
        } else {
            uint8_t *side = mx_jit_side(cc, &op->edges[1]);
            mx_x64_jcc(&cc->hot, taken ^ 1, side);
        }
        return mx_jit_continue(cc, op->edges[0].code);
    } else if (plan == MX_JIT_PLAN_OTHER) {
        uint8_t *code = op->edges[0].code;
        if (mx_jit_can_stitch(cc, code)) {
            uint8_t *site = mx_jit_label(&cc->hot, taken);
            mx_jit_push_pend(cc, code, site);
        } else {
            uint8_t *side = mx_jit_side(cc, &op->edges[0]);
            mx_x64_jcc(&cc->hot, taken, side);
        }
        return mx_jit_continue(cc, op->edges[1].code);
    } else {
        mx_jit_edge(cc, taken, &op->edges[0], 0);
        mx_jit_edge_jmp(cc, &op->edges[1], 0);
        return 0;
    }
}

mx_jit_plan_t mx_jit_loop_plan(const mx_jit_cc_t *cc) {
    const mx_code_br_t *op = (const void *)cc->ip;
    uint8_t *taken = op->edges[0].code;
    uint8_t *other = op->edges[1].code;
    bool back_taken = mx_jit_can_stitch(cc, taken) && mx_jit_reaches(mx_code_version(taken)->block, cc->rb->block, MX_JIT_LOOP_REACH);
    bool back_other = mx_jit_can_stitch(cc, other) && mx_jit_reaches(mx_code_version(other)->block, cc->rb->block, MX_JIT_LOOP_REACH);
    if (back_taken && !back_other && mx_jit_can_stitch(cc, other)) {
        return MX_JIT_PLAN_TAKEN;
    } else if (back_other && !back_taken && mx_jit_can_stitch(cc, taken)) {
        return MX_JIT_PLAN_OTHER;
    } else {
        return mx_jit_plan(cc);
    }
}

uint32_t mx_jit_br_i(mx_jit_cc_t *cc, mx_x64_cc_t rel, mx_x64_cc_t swapped, mx_jit_form_t form) {
    mx_jit_plan_t plan;
    if (form == MX_JIT_FORM_RR) {
        plan = mx_jit_loop_plan(cc);
    } else {
        plan = mx_jit_plan(cc);
    }
    const mx_code_br_rr_t *rr = (const void *)cc->ip;
    const mx_code_br_ri_t *ri = (const void *)cc->ip;
    mx_x64_reg_t ra = mx_jit_use_g(cc, rr->a);
    if (form == MX_JIT_FORM_RR) {
        uint32_t b = rr->b;
        if (mx_jit_is_cached(cc, b)) {
            mx_x64_reg_t rb = mx_jit_use_g(cc, b);
            mx_jit_flush_plan(cc, plan);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, ra, rb);
        } else {
            mx_jit_flush_plan(cc, plan);
            mx_x64_alu_rm(&cc->hot, MX_X64_ALU_CMP, ra, MX_X64_RBX, mx_jit_disp(b));
        }
    } else {
        mx_jit_flush_plan(cc, plan);
        if (mx_jit_fits32(ri->imm)) {
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, ra, (int32_t)ri->imm);
        } else {
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, ri->imm);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, ra, MX_X64_RAX);
        }
    }
    if (form == MX_JIT_FORM_IR) {
        return mx_jit_edges(cc, plan, swapped);
    } else {
        return mx_jit_edges(cc, plan, rel);
    }
}

uint32_t mx_jit_br_f(mx_jit_cc_t *cc, uint32_t rel, mx_jit_form_t form) {
    const mx_code_br_rr_t *rr = (const void *)cc->ip;
    const mx_code_br_ri_t *ri = (const void *)cc->ip;
    uint32_t reg = mx_jit_use_x(cc, rr->a);
    bool is_mem = form == MX_JIT_FORM_IR && rel != 2;
    uint32_t left;
    uint32_t right;
    if (form == MX_JIT_FORM_RR) {
        left = reg;
        right = mx_jit_use_x(cc, rr->b);
    } else if (form == MX_JIT_FORM_RI) {
        mx_jit_load_lit_x(cc, MX_JIT_XMM_SCRATCH, ri->imm);
        left = reg;
        right = MX_JIT_XMM_SCRATCH;
    } else if (is_mem) {
        left = MX_JIT_XMM_SCRATCH;
        right = reg;
    } else {
        mx_jit_load_lit_x(cc, MX_JIT_XMM_SCRATCH, ri->imm);
        left = MX_JIT_XMM_SCRATCH;
        right = reg;
    }
    if (rel == 2) {
        return mx_jit_br_eq_f(cc, left, right);
    } else {
        mx_jit_plan_t plan = mx_jit_plan(cc);
        mx_jit_flush_plan(cc, plan);
        if (is_mem) {
            mx_x64_ucomisd_rip(&cc->hot, right, mx_jit_pool(cc, ri->imm));
        } else {
            mx_x64_ucomisd_rr(&cc->hot, right, left);
        }
        if (rel == 0) {
            return mx_jit_edges(cc, plan, MX_X64_CC_A);
        } else {
            return mx_jit_edges(cc, plan, MX_X64_CC_AE);
        }
    }
}

uint32_t mx_jit_br_bool(mx_jit_cc_t *cc) {
    mx_jit_plan_t plan = mx_jit_plan(cc);
    uint32_t reg = ((const mx_code_br_t *)(const void *)cc->ip)->a;
    if (mx_jit_is_cached(cc, reg)) {
        mx_x64_reg_t r = mx_jit_use_g(cc, reg);
        mx_jit_flush_plan(cc, plan);
        mx_x64_test_rr(&cc->hot, r, r);
    } else {
        mx_jit_flush_plan(cc, plan);
        mx_x64_cmp_mi(&cc->hot, MX_X64_RBX, mx_jit_disp(reg), 0);
    }
    return mx_jit_edges(cc, plan, MX_X64_CC_NE);
}

uint32_t mx_jit_br_rt(mx_jit_cc_t *cc, mx_hop_t hop) {
    mx_jit_plan_t plan = mx_jit_plan(cc);
    mx_jit_flush(cc);
    mx_jit_call_rt(cc, &cc->hot, MX_JIT_SLOT_CMP, hop);
    mx_jit_drop_caller_saved(cc);
    mx_x64_test8_al(&cc->hot);
    return mx_jit_edges(cc, plan, MX_X64_CC_NE);
}

uint32_t mx_jit_br_mixed(mx_jit_cc_t *cc, mx_hop_t hop) {
    bool is_int_first = hop == MX_HOP_BR_LT_INT_F64 || hop == MX_HOP_BR_LE_INT_F64 || hop == MX_HOP_BR_EQ_INT_F64;
    const mx_code_br_rr_t *op = (const void *)cc->ip;
    uint32_t ireg;
    uint32_t freg;
    if (is_int_first) {
        ireg = op->a;
        freg = op->b;
    } else {
        ireg = op->b;
        freg = op->a;
    }
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT) != 0 && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
    mx_jit_plan_t plan = mx_jit_plan(cc);
    uint32_t f = mx_jit_use_x(cc, freg);
    mx_jit_to_f64(cc, MX_JIT_XMM_SCRATCH, ireg);
    mx_jit_flush_plan(cc, plan);
    uint8_t *cold = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_jit_call_rt(cc, &cc->cold, MX_JIT_SLOT_CMP, hop);
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            mx_x64_load(&cc->cold, (mx_x64_reg_t)i, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[i].reg));
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used) {
            mx_x64_movsd_load(&cc->cold, i, MX_X64_RBX, mx_jit_home_disp(cc, cc->x[i].reg));
        }
    }
    uint8_t *back = mx_jit_label_jmp(&cc->cold);
    mx_x64_ucomisd_rr(&cc->hot, MX_JIT_XMM_SCRATCH, f);
    uint8_t *unordered = mx_jit_label(&cc->hot, MX_X64_CC_P);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, cold);
    uint8_t *yes;
    if (hop == MX_HOP_BR_LT_INT_F64 || hop == MX_HOP_BR_LE_INT_F64) {
        yes = mx_jit_label(&cc->hot, MX_X64_CC_B);
    } else if (hop != MX_HOP_BR_EQ_INT_F64) {
        yes = mx_jit_label(&cc->hot, MX_X64_CC_A);
    } else {
        yes = NULL;
    }
    mx_x64_patch(unordered, cc->hot.p);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, 0);
    uint8_t *done = mx_jit_label_jmp(&cc->hot);
    if (yes != NULL) {
        mx_x64_patch(yes, cc->hot.p);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, 1);
    }
    mx_x64_patch(done, cc->hot.p);
    mx_x64_patch(back, cc->hot.p);
    mx_x64_test8_al(&cc->hot);
    return mx_jit_edges(cc, plan, MX_X64_CC_NE);
}

void mx_jit_away(mx_jit_cc_t *cc, uint8_t *site, mx_ir_block_t *block, uint8_t *code) {
    if (mx_jit_can_stitch(cc, code)) {
        mx_jit_push_pend(cc, code, site);
    } else {
        mx_x64_patch(site, cc->cold.p);
        const uint64_t *live = mx_jit_live(cc, block);
        mx_jit_flush_live(cc, &cc->cold, UINT32_MAX, live, live);
        uint8_t *jump = mx_jit_label_jmp(&cc->cold);
        mx_jit_edge_stub(cc, jump, mx_jit_cell(cc, code), 0);
    }
}

uint32_t mx_jit_meta_eq(mx_jit_cc_t *cc) {
    const mx_code_meta_cmp_t *code = (const void *)cc->ip;
    mx_t *vm = cc->vm;
    const mx_resume_t *rec = code->rec;
    const mx_code_arg_t *a = &code->a;
    const mx_code_arg_t *b = &code->b;
    mx_obj_t op = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_EQ];
    bool is_std = mx_obj_is_ffi(op) && mx_obj_get_ffi(op) == vm->meta_eq.fn;
    bool is_tables = (a->tag & 1) == 0 && (b->tag & 1) == 0 && (mx_kind_t)(a->tag >> 1) == vm->kinds.table && (mx_kind_t)(b->tag >> 1) == vm->kinds.table;
    uint8_t *yes = mx_run_cache_find(&rec->cache, 2);
    uint8_t *no = mx_run_cache_find(&rec->cache, 1);
    if (code->op != MX_OP_EQ || !is_std || !is_tables || (yes == NULL && no == NULL)) {
        mx_jit_code_call(cc, MX_JIT_SLOT_META_CMP, MX_HOP_META_CMP);
        return 0;
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, (uint32_t)a->value);
        mx_x64_reg_t rb = mx_jit_use_g(cc, (uint32_t)b->value);
        uint8_t *helper = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_jit_call_rt(cc, &cc->cold, MX_JIT_SLOT_META_CMP, MX_HOP_META_CMP);
        mx_x64_test_rr(&cc->cold, MX_X64_RAX, MX_X64_RAX);
        uint8_t *leave = mx_jit_label(&cc->cold, MX_X64_CC_E);
        mx_x64_jmp_m(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
        mx_x64_patch(leave, cc->cold.p);
        mx_jit_exit_to(cc, &cc->cold);
        int32_t ops_at = mx_jit_op_at(vm, MX_OP_EQ);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op.val.bits);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, ops_at, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, helper);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, ra, rb);
        uint8_t *equal = mx_jit_label(&cc->hot, MX_X64_CC_E);
        mx_jit_no_meta_key(cc, ra, MX_JIT_NONE, vm->meta_eq.key.val.bits, helper);
        mx_jit_no_meta_key(cc, rb, ra, vm->meta_eq.key.val.bits, helper);
        if (yes != NULL) {
            mx_jit_away(cc, equal, rec->target, yes);
        } else {
            mx_x64_patch(equal, helper);
        }
        if (no == NULL) {
            mx_x64_jmp(&cc->hot, helper);
            return 0;
        } else if (mx_jit_can_stitch(cc, no)) {
            return mx_jit_continue(cc, no);
        } else {
            const uint64_t *live = mx_jit_live(cc, rec->target2);
            mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
            mx_jit_edge_jmp(cc, mx_jit_cell(cc, no), 0);
            return 0;
        }
    }
}

uint32_t mx_jit_goto_side(mx_jit_cc_t *cc, mx_code_edge_t *edge) {
    uint8_t *code = edge->code;
    if (mx_jit_can_stitch(cc, code)) {
        return mx_jit_continue(cc, code);
    } else {
        const uint64_t *live = mx_jit_live(cc, edge->block);
        mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
        mx_jit_edge_jmp(cc, edge, 0);
        return 0;
    }
}

uint32_t mx_jit_goto_code(mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code) {
    if (mx_jit_can_stitch(cc, code)) {
        return mx_jit_continue(cc, code);
    } else {
        const uint64_t *live = mx_jit_live(cc, rec->target);
        mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
        mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
        return 0;
    }
}

uint32_t mx_jit_br_eq_str(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT) != 0 && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
    const mx_jit_bit_t *interned = &cc->vm->jit.layout.str_interned;
    mx_code_br_rr_t *op = (void *)cc->ip;
    const mx_jit_cache_t *ca = mx_jit_const_of(cc, op->a);
    const mx_jit_cache_t *cb = mx_jit_const_of(cc, op->b);
    const mx_str_t *sa;
    const mx_str_t *sb;
    if (ca != NULL && cb != NULL) {
        sa = (const mx_str_t *)(uintptr_t)ca->bits;
        sb = (const mx_str_t *)(uintptr_t)cb->bits;
    } else {
        sa = NULL;
        sb = NULL;
    }
    if (sa != NULL && sa == sb) {
        return mx_jit_goto_side(cc, &op->edges[0]);
    } else if (sa != NULL && sa->is_interned && sb->is_interned) {
        return mx_jit_goto_side(cc, &op->edges[1]);
    } else {
        uint8_t *taken = op->edges[0].code;
        uint8_t *other = op->edges[1].code;
        bool can_taken = mx_jit_can_stitch(cc, taken);
        bool can_other = mx_jit_can_stitch(cc, other);
        mx_x64_reg_t a = mx_jit_use_g(cc, op->a);
        mx_x64_reg_t b = mx_jit_use_g(cc, op->b);
        if (!can_taken && !can_other) {
            mx_jit_flush_plan(cc, MX_JIT_PLAN_NONE);
        }
        uint8_t *slow = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_rr(&cc->cold, MX_X64_RSI, MX_X64_RBX);
        mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)cc->ip);
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_EQ_STR]);
        for (uint32_t i = 0; i < 16; i++) {
            if (cc->g[i].is_used && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
                mx_x64_load(&cc->cold, (mx_x64_reg_t)i, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[i].reg));
            }
        }
        for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
            if (cc->x[i].is_used) {
                mx_x64_movsd_load(&cc->cold, i, MX_X64_RBX, mx_jit_home_disp(cc, cc->x[i].reg));
            }
        }
        mx_x64_test8_al(&cc->cold);
        uint8_t *yes = mx_jit_label(&cc->cold, MX_X64_CC_NE);
        uint8_t *no = mx_jit_label_jmp(&cc->cold);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, a, b);
        uint8_t *same = mx_jit_label(&cc->hot, MX_X64_CC_E);
        mx_x64_test8_mi(&cc->hot, a, (int32_t)interned->off, interned->mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, slow);
        mx_x64_test8_mi(&cc->hot, b, (int32_t)interned->off, interned->mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, slow);
        mx_x64_patch(no, cc->hot.p);
        if (can_other) {
            uint8_t *site = mx_jit_label_jmp(&cc->hot);
            mx_jit_push_pend(cc, other, site);
        } else if (can_taken) {
            mx_x64_jmp(&cc->hot, mx_jit_side(cc, &op->edges[1]));
        } else {
            mx_jit_edge_jmp(cc, &op->edges[1], 0);
        }
        mx_x64_patch(same, cc->hot.p);
        mx_x64_patch(yes, cc->hot.p);
        if (can_taken) {
            return mx_jit_continue(cc, taken);
        } else if (can_other) {
            mx_x64_jmp(&cc->hot, mx_jit_side(cc, &op->edges[0]));
            return 0;
        } else {
            mx_jit_edge_jmp(cc, &op->edges[0], 0);
            return 0;
        }
    }
}

uint32_t mx_jit_br_eq_f(mx_jit_cc_t *cc, uint32_t left, uint32_t right) {
    mx_code_br_t *op = (void *)cc->ip;
    uint8_t *taken = op->edges[0].code;
    uint8_t *other = op->edges[1].code;
    bool can_taken = mx_jit_can_stitch(cc, taken);
    bool can_other = mx_jit_can_stitch(cc, other);
    if (!can_taken && !can_other) {
        mx_jit_flush_plan(cc, MX_JIT_PLAN_NONE);
    }
    uint8_t *away;
    if (can_other) {
        away = cc->cold.p;
        uint8_t *site = mx_jit_label_jmp(&cc->cold);
        mx_jit_push_pend(cc, other, site);
    } else if (can_taken) {
        away = mx_jit_side(cc, &op->edges[1]);
    } else {
        away = NULL;
    }
    mx_x64_ucomisd_rr(&cc->hot, left, right);
    if (away != NULL) {
        mx_x64_jcc(&cc->hot, MX_X64_CC_P, away);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, away);
    } else {
        mx_jit_edge(cc, MX_X64_CC_P, &op->edges[1], 0);
        mx_jit_edge(cc, MX_X64_CC_NE, &op->edges[1], 0);
    }
    if (can_taken) {
        return mx_jit_continue(cc, taken);
    } else if (can_other) {
        mx_x64_jmp(&cc->hot, mx_jit_side(cc, &op->edges[0]));
        return 0;
    } else {
        mx_jit_edge_jmp(cc, &op->edges[0], 0);
        return 0;
    }
}

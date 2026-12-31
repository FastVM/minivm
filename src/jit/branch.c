
#include "opt.h"

mx_jit_plan_t mx_jit_plan(const mx_jit_cc_t *cc) {
    const mx_code_br_t *op = (const void *)cc->ip;
    uint8_t *taken = op->edges[0].code;
    uint8_t *other = op->edges[1].code;
    bool can_taken = mx_jit_can_stitch(cc, taken);
    bool can_other = mx_jit_can_stitch(cc, other);
    if (can_taken && can_other) {
        uint32_t taken_count = mx_code_entry(taken)->count;
        uint32_t other_count = mx_code_entry(other)->count;
        if (other_count > taken_count || (other_count == taken_count && other < taken)) {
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
    mx_jit_frames_cold(cc, &cc->cold);
    mx_jit_flush_live(cc, &cc->cold, UINT32_MAX, live, live);
    uint8_t *site = mx_jit_label_jmp(&cc->cold);
    mx_jit_edge_stub(cc, site, edge, MX_JIT_EDGE_SIDE);
    return side;
}

void mx_jit_sharpen_op(mx_jit_cc_t *cc) {
    const mx_code_br_rr_t *rr = (const void *)cc->ip;
    uint8_t a = mx_jit_find_g(cc, rr->a);
    uint8_t b = mx_jit_find_g(cc, rr->b);
    if (a != MX_JIT_NONE) {
        mx_jit_sharpen(cc, a, cc->off + rr->b);
    }
    if (b != MX_JIT_NONE) {
        mx_jit_sharpen(cc, b, cc->off + rr->a);
    }
}

uint32_t mx_jit_edges(mx_jit_cc_t *cc, mx_jit_plan_t plan, mx_x64_cc_t taken) {
    mx_code_br_t *op = (void *)cc->ip;
    bool is_sharp = cc->sharp != 0;
    cc->sharp = 0;
    if (plan == MX_JIT_PLAN_TAKEN) {
        uint8_t *code = op->edges[1].code;
        if (mx_jit_can_stitch(cc, code)) {
            uint8_t *site = mx_jit_label(&cc->hot, taken ^ 1);
            mx_jit_cache_t saved[16];
            memcpy(saved, cc->g, sizeof(saved));
            if (is_sharp) {
                mx_jit_sharpen_op(cc);
            }
            mx_jit_push_pend(cc, code, site);
            memcpy(cc->g, saved, sizeof(saved));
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
        if (is_sharp) {
            mx_jit_sharpen_op(cc);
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

uint8_t *mx_jit_invert_target(mx_jit_cc_t *cc, uint8_t *back) {
    mx_version_t *target = mx_code_version(back);
    const uint64_t *live = mx_jit_live(cc, target->block);
    const mx_jit_label_t *label = mx_jit_label_of(cc, back);
    if (back == cc->first && cc->off == 0) {
        if (cc->calm == 0 && mx_jit_head_ready(cc) && mx_jit_merge_idle(cc, cc->head, cc->nhead, live)) {
            return cc->head_label;
        } else {
            return NULL;
        }
    } else if (label != NULL && cc->calm <= label->calm && mx_jit_merge_idle(cc, label->homes, label->nhome, live)) {
        return label->at;
    } else {
        return NULL;
    }
}

bool mx_jit_invert(mx_jit_cc_t *cc, mx_x64_reg_t ra, mx_jit_form_t form) {
    mx_code_br_rr_t *op = (void *)cc->ip;
    const uint8_t *step = op->edges[1].code + sizeof(mx_code_entry_t);
    const mx_code_rri_t *add = (const void *)step;
    const mx_code_goto_t *jump = (const void *)(step + sizeof(mx_code_rri_t));
    mx_hop_t add_hop = mx_jit_hop_of(cc->vm, (uintptr_t)mx_code_hop(step));
    bool is_step = add_hop == MX_HOP_ADD_I64_RI && add->out == op->a && add->a == op->a && mx_jit_fits32(add->imm);
    bool is_quiet = cc->lazy == 0 && cc->sink.abs == UINT32_MAX && cc->g[ra].reg == cc->off + op->a && cc->g[ra].lend == MX_JIT_LEND_NONE;
    for (uint32_t i = 0; i < 16; i++) {
        is_quiet = is_quiet && (!cc->g[i].is_used || cc->g[i].lend == MX_JIT_LEND_NONE);
    }
    if (!is_step || !is_quiet) {
        return false;
    }
    mx_hop_t jump_hop = mx_jit_hop_of(cc->vm, (uintptr_t)mx_code_hop((const uint8_t *)jump));
    if (jump_hop != MX_HOP_GOTO && jump_hop != MX_HOP_GOTO_HOT) {
        return false;
    }
    uint8_t *back = jump->edge.code;
    if (back != NULL && mx_opt_can(cc->vm, mx_code_version(back))) {
        return false;
    }
    mx_jit_cache_t saved[16];
    memcpy(saved, cc->g, sizeof(saved));
    if (form == MX_JIT_FORM_RR) {
        mx_jit_sharpen_op(cc);
    }
    mx_jit_range_t range = cc->g[ra].range;
    uint32_t limit = cc->g[ra].limit;
    mx_jit_target_g(cc, op->a, op->a, ra);
    if (range == MX_JIT_RANGE_LT && add->imm == 1) {
        cc->g[ra].range = MX_JIT_RANGE_LE;
        cc->g[ra].limit = limit;
    } else if (range == MX_JIT_RANGE_SOFT_LT && add->imm == 1) {
        cc->g[ra].range = MX_JIT_RANGE_SOFT_LE;
        cc->g[ra].limit = limit;
    }
    mx_jit_unpin(cc);
    uint8_t *target = mx_jit_invert_target(cc, back);
    if (target == NULL) {
        memcpy(cc->g, saved, sizeof(saved));
        return false;
    }
    if (back == cc->first) {
        mx_jit_mul_edge(cc);
        mx_jit_snapshot(cc);
    } else {
        mx_jit_note_inner(cc, back);
    }
    mx_x64_lea(&cc->hot, ra, ra, (int32_t)add->imm);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, target);
    mx_x64_lea(&cc->hot, ra, ra, -(int32_t)add->imm);
    memcpy(cc->g, saved, sizeof(saved));
    cc->fold.ip = NULL;
    return true;
}

bool mx_jit_is_int_at(const mx_version_t *rb, mx_ir_arg_t arg) {
    if (arg.type == MX_IR_ARG_TYPE_REG) {
        return arg.reg < rb->nkinds && rb->kinds[arg.reg] == MX_KIND_INT;
    } else {
        return arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(arg.lit);
    }
}

mx_jit_pick_t mx_jit_pick_of(uint8_t *body, uint8_t *join, uint64_t skew) {
    if (body == NULL || join == NULL) {
        return (mx_jit_pick_t) {};
    }
    const mx_version_t *from = mx_code_version(body);
    const mx_version_t *to = mx_code_version(join);
    const mx_ir_block_t *block = from->block;
    bool is_flow = block->branch_op == MX_IR_BRANCH_OPCODE_FALL || block->branch_op == MX_IR_BRANCH_OPCODE_JUMP;
    uint64_t few = mx_code_entry(body)->count;
    uint64_t many = mx_code_entry(join)->count;
    if (few > many) {
        uint64_t swap = few;
        few = many;
        many = swap;
    }
    if (!is_flow || mx_ir_block_target(block, 0) != to->block || from->start_at != 0 || to->start_at != 0 || from->is_hooked || block->func->has_cells || few * skew < many) {
        return (mx_jit_pick_t) {};
    }
    mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
    mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
    if (!step.is_valid || cur.off != block->code_len || step.instr.out.type != MX_IR_ARG_TYPE_REG) {
        return (mx_jit_pick_t) {};
    }
    const mx_ir_op_t *in = &step.instr;
    const mx_ir_arg_t *args = in->args;
    if (!mx_jit_is_int_at(to, in->out) || !mx_jit_is_int_at(from, args[0])) {
        return (mx_jit_pick_t) {};
    } else if (in->op == MX_IR_INSTR_OPCODE_MOVE && args[0].type == MX_IR_ARG_TYPE_REG) {
        return (mx_jit_pick_t) { .out = (uint32_t)in->out.reg, .src = (uint32_t)args[0].reg, .is_reg = true, .is_valid = true };
    } else if (in->op == MX_IR_INSTR_OPCODE_MOVE) {
        return (mx_jit_pick_t) { .out = (uint32_t)in->out.reg, .imm = args[0].lit.val.bits, .is_valid = true };
    } else if (in->op == MX_IR_INSTR_OPCODE_ADD && args[0].type == MX_IR_ARG_TYPE_REG && args[0].reg == in->out.reg && args[1].type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(args[1].lit) && mx_jit_fits32(args[1].lit.val.bits)) {
        return (mx_jit_pick_t) { .out = (uint32_t)in->out.reg, .imm = args[1].lit.val.bits, .is_add = true, .is_valid = true };
    } else {
        return (mx_jit_pick_t) {};
    }
}

uint32_t mx_jit_br_pick(mx_jit_cc_t *cc, const mx_jit_pick_t *pick, mx_x64_cc_t cond, mx_jit_form_t form, mx_code_edge_t *join) {
    const mx_code_br_rr_t *rr = (const void *)cc->ip;
    const mx_code_br_ri_t *ri = (const void *)cc->ip;
    mx_x64_reg_t d = mx_jit_target_g(cc, pick->out, pick->out, mx_jit_use_g(cc, pick->out));
    mx_x64_reg_t s;
    if (pick->is_reg) {
        s = mx_jit_use_g(cc, pick->src);
    } else if (pick->is_add) {
        s = MX_X64_RDX;
        mx_x64_lea(&cc->hot, s, d, (int32_t)pick->imm);
    } else {
        s = MX_X64_RDX;
        mx_x64_mov_ri(&cc->hot, s, pick->imm);
    }
    mx_x64_reg_t ra = mx_jit_use_g(cc, rr->a);
    if (form == MX_JIT_FORM_RR) {
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, ra, mx_jit_use_g(cc, rr->b));
    } else if (mx_jit_fits32(ri->imm)) {
        mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, ra, (int32_t)ri->imm);
    } else {
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, ri->imm);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, ra, MX_X64_RAX);
    }
    mx_x64_cmov(&cc->hot, cond, d, s);
    mx_jit_unpin(cc);
    return mx_jit_goto_side(cc, join);
}

uint32_t mx_jit_br_i(mx_jit_cc_t *cc, mx_x64_cc_t rel, mx_x64_cc_t swapped, mx_jit_form_t form) {
    mx_code_br_t *br = (void *)cc->ip;
    mx_x64_cc_t cond;
    if (form == MX_JIT_FORM_IR) {
        cond = swapped;
    } else {
        cond = rel;
    }
    for (uint32_t i = 0; i < 2; i++) {
        mx_jit_pick_t pick = mx_jit_pick_of(br->edges[i].code, br->edges[1 - i].code, MX_JIT_PICK_SKEW);
        if (pick.is_valid) {
            return mx_jit_br_pick(cc, &pick, cond ^ (mx_x64_cc_t)i, form, &br->edges[1 - i]);
        }
    }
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
        if (mx_jit_is_cached(cc, b) || mx_jit_free_g(cc) != MX_JIT_NONE) {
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
    if (rel == MX_X64_CC_E && swapped == MX_X64_CC_E && form != MX_JIT_FORM_IR && plan == MX_JIT_PLAN_OTHER && mx_jit_invert(cc, ra, form)) {
        return mx_jit_goto_side(cc, &((mx_code_br_t *)(void *)cc->ip)->edges[0]);
    }
    if (form == MX_JIT_FORM_RR && rel == MX_X64_CC_E) {
        cc->sharp = 1;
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
    mx_jit_spill_regs(cc, &cc->cold);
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

uint32_t mx_jit_meta_cmp(mx_jit_cc_t *cc) {
    mx_code_meta_cmp_t *code = (void *)cc->ip;
    const mx_resume_t *rec = code->rec;
    const mx_code_way_t *way = &mx_code_cmp_ways(code)[0];
    mx_code_arg_t args[2] = { code->a, code->b };
    bool is_pair = (args[1].tag & 1) == 0 && args[1].tag == args[0].tag;
    if (!mx_jit_can_meta(cc, code->op, way, args, rec) || (code->op == MX_OP_EQ && !is_pair)) {
        return mx_jit_meta_eq(cc);
    } else {
        if (code->op == MX_OP_EQ) {
            mx_x64_reg_t a = mx_jit_use_g(cc, (uint32_t)args[0].value);
            mx_x64_reg_t b = mx_jit_use_g(cc, (uint32_t)args[1].value);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, a, b);
            uint8_t *equal = mx_jit_label(&cc->hot, MX_X64_CC_E);
            mx_jit_away(cc, equal, mx_resume_target(rec), mx_jit_branch_code(cc, rec, true));
        }
        return mx_jit_meta_inline(cc, code->op, way, args, rec);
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
        mx_jit_call_frame(cc, MX_JIT_SLOT_META);
        return 0;
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, (uint32_t)a->value);
        mx_x64_reg_t rb = mx_jit_use_g(cc, (uint32_t)b->value);
        uint8_t *helper = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_META);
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
            mx_jit_away(cc, equal, mx_resume_target(rec), yes);
        } else {
            mx_x64_patch(equal, helper);
        }
        if (no == NULL) {
            mx_x64_jmp(&cc->hot, helper);
            return 0;
        } else if (mx_jit_can_stitch(cc, no)) {
            return mx_jit_continue(cc, no);
        } else {
            const uint64_t *live = mx_jit_live(cc, mx_resume_side(rec, false));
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
        mx_jit_frames_flush(cc);
        mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
        mx_jit_edge_jmp(cc, edge, 0);
        return 0;
    }
}

uint32_t mx_jit_goto_code(mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code) {
    if (mx_jit_can_stitch(cc, code)) {
        return mx_jit_continue(cc, code);
    } else {
        const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
        mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
        mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
        return 0;
    }
}

uint32_t mx_jit_br_eq_str(mx_jit_cc_t *cc) {
    mx_code_br_rr_t *op = (void *)cc->ip;
    const mx_jit_cache_t *ca = mx_jit_const_of(cc, op->a);
    const mx_jit_cache_t *cb = mx_jit_const_of(cc, op->b);
    bool is_known_a = ca != NULL && ((const mx_str_t *)(uintptr_t)ca->bits)->is_interned;
    bool is_known_b = cb != NULL && ((const mx_str_t *)(uintptr_t)cb->bits)->is_interned;
    if (ca != NULL && cb != NULL && ca->bits == cb->bits) {
        return mx_jit_goto_side(cc, &op->edges[0]);
    } else if (is_known_a && is_known_b) {
        return mx_jit_goto_side(cc, &op->edges[1]);
    } else {
        mx_jit_plan_t plan = mx_jit_plan(cc);
        mx_x64_reg_t a = mx_jit_use_g(cc, op->a);
        mx_x64_reg_t b = mx_jit_use_g(cc, op->b);
        mx_jit_flush_plan(cc, plan);
        uint32_t away_to;
        if (plan == MX_JIT_PLAN_TAKEN) {
            away_to = 1;
        } else {
            away_to = 0;
        }
        uint8_t *away;
        if (plan != MX_JIT_PLAN_NONE && mx_jit_can_stitch(cc, op->edges[away_to].code)) {
            away = cc->cold.p;
            uint8_t *site = mx_jit_label_jmp(&cc->cold);
            mx_jit_push_pend(cc, op->edges[away_to].code, site);
        } else {
            away = mx_jit_side(cc, &op->edges[away_to]);
        }
        uint8_t *slow = cc->cold.p;
        mx_x64_mov_rr(&cc->cold, MX_X64_RAX, a);
        mx_x64_mov_rr(&cc->cold, MX_X64_RDX, b);
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_T_EQ_STR]);
        mx_x64_test8_al(&cc->cold);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, a, b);
        if (plan == MX_JIT_PLAN_TAKEN) {
            mx_x64_jcc(&cc->cold, MX_X64_CC_E, away);
            uint8_t *equal = mx_jit_label_jmp(&cc->cold);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, cc->cold.p);
            mx_jit_check_interned(cc, &cc->cold, a, is_known_a, slow);
            mx_jit_check_interned(cc, &cc->cold, b, is_known_b, slow);
            mx_x64_jmp(&cc->cold, away);
            mx_x64_patch(equal, cc->hot.p);
            return mx_jit_continue(cc, op->edges[0].code);
        } else {
            mx_x64_jcc(&cc->cold, MX_X64_CC_NE, away);
            uint8_t *differ = mx_jit_label_jmp(&cc->cold);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, away);
            mx_jit_check_interned(cc, &cc->hot, a, is_known_a, slow);
            mx_jit_check_interned(cc, &cc->hot, b, is_known_b, slow);
            mx_x64_patch(differ, cc->hot.p);
            if (plan == MX_JIT_PLAN_OTHER) {
                return mx_jit_continue(cc, op->edges[1].code);
            } else {
                mx_jit_edge_jmp(cc, &op->edges[1], 0);
                return 0;
            }
        }
    }
}

void mx_jit_check_interned(const mx_jit_cc_t *cc, mx_x64_t *a, mx_x64_reg_t s, bool is_known, uint8_t *slow) {
    if (!is_known) {
        const mx_jit_bit_t *interned = &cc->vm->jit.layout.str_interned;
        mx_x64_test8_mi(a, s, (int32_t)interned->off, interned->mask);
        mx_x64_jcc(a, MX_X64_CC_E, slow);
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

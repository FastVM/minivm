
#include "cc.h"

uint32_t mx_jit_hop(mx_jit_cc_t *cc, mx_hop_t hop) {
    if (hop != MX_HOP_TABLE_GET_SK) {
        cc->held = (mx_jit_held_t) {};
    }
    if (hop == MX_HOP_RETURN1 && cc->ninline != 0) {
        return mx_jit_return_inline(cc, &((const mx_code_return1_t *)(const void *)cc->ip)->v);
    } else if (hop == MX_HOP_RETURN0 && cc->ninline != 0) {
        return mx_jit_return_inline(cc, NULL);
    } else if (hop == MX_HOP_RETURN && mx_jit_can_return_many(cc)) {
        return mx_jit_return_many(cc);
    } else if (hop == MX_HOP_RETURN0 || hop == MX_HOP_RETURN1 || hop == MX_HOP_RETURN) {
        if (cc->ninline != 0) {
            mx_jit_flush(cc);
        }
        if (hop == MX_HOP_RETURN0) {
            mx_jit_return0(cc);
        } else if (hop == MX_HOP_RETURN1) {
            mx_jit_return1(cc);
        } else {
            mx_jit_return_n(cc);
        }
        return 0;
    } else if (hop == MX_HOP_GOTO || hop == MX_HOP_GOTO_HOT) {
        return mx_jit_goto_side(cc, &((mx_code_goto_t *)(void *)cc->ip)->edge);
    } else {
        return mx_jit_hop_op(cc, hop);
    }
}

uint32_t mx_jit_hop_op(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_rrr_t *rrr = (const void *)cc->ip;
    const mx_code_rri_t *rri = (const void *)cc->ip;
    uint32_t out = rrr->out;
    uint32_t a = rrr->a;
    uint32_t b = rrr->b;
    uint64_t imm;
    if (hop > MX_HOP_SET_KIND && hop < MX_HOP_LEN_TABLE) {
        imm = rri->imm;
    } else {
        imm = 0;
    }
    mx_jit_opnd_t ra = { .value = a };
    mx_jit_opnd_t rb = { .value = b };
    mx_jit_opnd_t ri = { .value = imm, .is_imm = true };
    switch (hop) {
        case MX_HOP_MOVE_R: {
            mx_jit_move_r(cc, out, a);
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_MOVE_I: {
            const mx_code_move_i_t *op = (const void *)cc->ip;
            mx_jit_move_i(cc, op->out, op->bits);
            return sizeof(*op);
        }
        case MX_HOP_SET_KIND: {
            const mx_code_set_kind_t *op = (const void *)cc->ip;
            mx_jit_move_i(cc, op->slot, op->kind);
            return sizeof(*op);
        }
        case MX_HOP_ADD_I64_RR: {
            mx_jit_alu(cc, MX_X64_ALU_ADD, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_ADD_I64_RI:
        case MX_HOP_ADD_I64_IR: {
            uint8_t before = mx_jit_find_g(cc, a);
            mx_jit_range_t range = MX_JIT_RANGE_NONE;
            uint32_t limit = 0;
            if (out == a && imm == 1 && before != MX_JIT_NONE) {
                range = cc->g[before].range;
                limit = cc->g[before].limit;
            }
            mx_jit_alu_i(cc, MX_X64_ALU_ADD, out, a, imm);
            uint8_t after = mx_jit_find_g(cc, out);
            if (after != MX_JIT_NONE && range == MX_JIT_RANGE_LT) {
                cc->g[after].range = MX_JIT_RANGE_LE;
                cc->g[after].limit = limit;
            } else if (after != MX_JIT_NONE && range == MX_JIT_RANGE_SOFT_LT) {
                cc->g[after].range = MX_JIT_RANGE_SOFT_LE;
                cc->g[after].limit = limit;
            }
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SUB_I64_RR: {
            mx_jit_alu(cc, MX_X64_ALU_SUB, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_SUB_I64_RI: {
            mx_jit_alu_i(cc, MX_X64_ALU_SUB, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SUB_I64_IR: {
            mx_jit_sub_ir(cc, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_MUL_I64_RR: {
            mx_jit_mul(cc, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_MUL_I64_RI:
        case MX_HOP_MUL_I64_IR: {
            mx_jit_mul_i(cc, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_IDIV_I64_RR: {
            mx_jit_divmod(cc, false, out, ra, rb);
            return sizeof(mx_code_rrr_rec_t);
        }
        case MX_HOP_IDIV_I64_RI: {
            if (!mx_jit_divmod_pow2(cc, false, out, a, (int64_t)imm) && !mx_jit_divmod_const(cc, false, out, a, (int64_t)imm)) {
                mx_jit_divmod(cc, false, out, ra, ri);
            }
            return sizeof(mx_code_rri_rec_t);
        }
        case MX_HOP_IDIV_I64_IR: {
            mx_jit_divmod(cc, false, out, ri, ra);
            return sizeof(mx_code_rri_rec_t);
        }
        case MX_HOP_MOD_I64_RR: {
            mx_jit_divmod(cc, true, out, ra, rb);
            return sizeof(mx_code_rrr_rec_t);
        }
        case MX_HOP_MOD_I64_RI: {
            if (!mx_jit_divmod_pow2(cc, true, out, a, (int64_t)imm) && !mx_jit_divmod_const(cc, true, out, a, (int64_t)imm)) {
                mx_jit_divmod(cc, true, out, ra, ri);
            }
            return sizeof(mx_code_rri_rec_t);
        }
        case MX_HOP_MOD_I64_IR: {
            mx_jit_divmod(cc, true, out, ri, ra);
            return sizeof(mx_code_rri_rec_t);
        }
        case MX_HOP_BAND_I64_RR: {
            mx_jit_alu(cc, MX_X64_ALU_AND, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_BAND_I64_RI:
        case MX_HOP_BAND_I64_IR: {
            mx_jit_alu_i(cc, MX_X64_ALU_AND, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_BOR_I64_RR: {
            mx_jit_alu(cc, MX_X64_ALU_OR, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_BOR_I64_RI:
        case MX_HOP_BOR_I64_IR: {
            mx_jit_alu_i(cc, MX_X64_ALU_OR, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_BXOR_I64_RR: {
            mx_jit_alu(cc, MX_X64_ALU_XOR, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_BXOR_I64_RI:
        case MX_HOP_BXOR_I64_IR: {
            mx_jit_alu_i(cc, MX_X64_ALU_XOR, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SHL_I64_RI: {
            mx_jit_shift_i(cc, true, out, a, (int64_t)imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SHR_I64_RI: {
            mx_jit_shift_i(cc, false, out, a, (int64_t)imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SHL_I64_RR: {
            mx_jit_shift_r(cc, true, out, ra, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_SHR_I64_RR: {
            mx_jit_shift_r(cc, false, out, ra, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_SHL_I64_IR: {
            mx_jit_shift_r(cc, true, out, ri, a);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SHR_I64_IR: {
            mx_jit_shift_r(cc, false, out, ri, a);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_IDIV_F64_RR: {
            if (!mx_jit_floor_f64(cc, hop)) {
                mx_jit_hop_call(cc, hop);
                mx_jit_drop(cc, out);
            }
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_IDIV_F64_RI:
        case MX_HOP_MOD_F64_RI: {
            if (!mx_jit_floor_f64(cc, hop)) {
                mx_jit_hop_call(cc, hop);
                mx_jit_drop(cc, out);
            }
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_MOD_F64_RR:
        case MX_HOP_POW_F64_RR:
        case MX_HOP_POW_INT_INT: {
            mx_jit_hop_call(cc, hop);
            mx_jit_drop(cc, out);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_IDIV_F64_IR:
        case MX_HOP_MOD_F64_IR:
        case MX_HOP_POW_F64_RI:
        case MX_HOP_POW_F64_IR: {
            mx_jit_hop_call(cc, hop);
            mx_jit_drop(cc, out);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_CONCAT_SI:
        case MX_HOP_CONCAT_IS:
        case MX_HOP_CONCAT: {
            mx_jit_concat(cc, hop);
            return sizeof(mx_code_rrr_rec_t);
        }
        case MX_HOP_ADD_F64_RR: {
            mx_jit_sse(cc, MX_X64_SSE_ADD, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_ADD_F64_RI:
        case MX_HOP_ADD_F64_IR: {
            mx_jit_sse_ri(cc, MX_X64_SSE_ADD, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SUB_F64_RR: {
            mx_jit_sse(cc, MX_X64_SSE_SUB, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_SUB_F64_RI: {
            mx_jit_sse_ri(cc, MX_X64_SSE_SUB, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_SUB_F64_IR: {
            mx_jit_sse_ir(cc, MX_X64_SSE_SUB, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_MUL_F64_RR: {
            mx_jit_sse(cc, MX_X64_SSE_MUL, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_MUL_F64_RI:
        case MX_HOP_MUL_F64_IR: {
            mx_jit_sse_ri(cc, MX_X64_SSE_MUL, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_DIV_F64_RR: {
            mx_jit_sse(cc, MX_X64_SSE_DIV, out, a, b);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_DIV_F64_RI: {
            mx_jit_sse_ri(cc, MX_X64_SSE_DIV, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_DIV_F64_IR: {
            mx_jit_sse_ir(cc, MX_X64_SSE_DIV, out, a, imm);
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_TO_F64: {
            if (out != a) {
                uint32_t d = mx_jit_def_x(cc, out);
                mx_jit_to_f64(cc, d, a);
            } else {
                mx_jit_to_f64(cc, MX_JIT_XMM_SCRATCH, a);
                uint32_t d = mx_jit_def_x(cc, out);
                mx_x64_movaps(&cc->hot, d, MX_JIT_XMM_SCRATCH);
            }
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_DIV_INT_INT: {
            mx_jit_to_f64(cc, MX_JIT_XMM_SCRATCH, b);
            mx_jit_to_f64(cc, MX_JIT_XMM_SCRATCH - 1, a);
            mx_x64_sse_rr(&cc->hot, MX_X64_SSE_DIV, MX_JIT_XMM_SCRATCH - 1, MX_JIT_XMM_SCRATCH);
            uint32_t d = mx_jit_def_x(cc, out);
            mx_x64_movaps(&cc->hot, d, MX_JIT_XMM_SCRATCH - 1);
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_NEG_I64: {
            mx_jit_unary_i(cc, true, out, a);
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_NEG_F64: {
            mx_jit_neg_f64(cc, out, a);
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_BNOT_I64: {
            mx_jit_unary_i(cc, false, out, a);
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_LEN_STR: {
            mx_x64_reg_t s = mx_jit_use_g(cc, a);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_load32(&cc->hot, d, s, (int32_t)offsetof(mx_str_t, len));
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_LEN_TABLE: {
            return mx_jit_len_table(cc);
        }
        case MX_HOP_TABLE_NEW: {
            mx_jit_table_new(cc);
            return sizeof(mx_code_table_new_t);
        }
        case MX_HOP_TOSTR_I64:
        case MX_HOP_TOSTR_F64: {
            mx_jit_hop_call(cc, hop);
            mx_jit_drop(cc, out);
            return sizeof(mx_code_rr_t);
        }
        case MX_HOP_VARARGS: {
            mx_jit_varargs(cc);
            return sizeof(mx_code_varargs_t);
        }
        case MX_HOP_TABLE_SET_SK:
        case MX_HOP_TABLE_SET_IR:
        case MX_HOP_TABLE_SET_IK: {
            uint32_t inlined = mx_jit_newindex(cc, hop);
            if (inlined != UINT32_MAX) {
                return inlined;
            } else if (hop == MX_HOP_TABLE_SET_SK) {
                mx_jit_set_sk(cc);
            } else {
                mx_jit_set_int(cc, hop);
            }
            return mx_jit_hop_bytes(hop);
        }
        case MX_HOP_TABLE_SET: {
            mx_jit_set_var(cc);
            return sizeof(mx_code_table_set_t);
        }
        case MX_HOP_TABLE_INIT: {
            mx_jit_hop_call(cc, hop);
            return sizeof(mx_code_table_init_t);
        }
        case MX_HOP_TABLE_INIT_IK: {
            if (mx_jit_sink_free(cc, ((const mx_code_table_init_ik_t *)(const void *)cc->ip)->t)) {
                mx_jit_init_ik(cc);
            } else {
                mx_jit_sink_init(cc);
            }
            return sizeof(mx_code_table_init_ik_t);
        }
        case MX_HOP_TABLE_INIT_SK: {
            if (mx_jit_defer_can_init(cc)) {
                mx_jit_defer_init(cc);
            } else {
                mx_jit_init_sk(cc);
            }
            return sizeof(mx_code_table_init_sk_t);
        }
        case MX_HOP_CLOSURE: {
            const mx_code_closure_t *op = (const void *)cc->ip;
            mx_jit_closure(cc);
            return sizeof(*op) + op->child->func->nupvals * sizeof(mx_kind_t);
        }
        case MX_HOP_UPVAL_SET: {
            mx_jit_upval_set(cc);
            return sizeof(mx_code_upval_set_t);
        }
        case MX_HOP_CLOSE: {
            mx_jit_close(cc);
            return sizeof(mx_code_close_t);
        }
        case MX_HOP_UPVAL_GUARD: {
            mx_jit_upval_guard(cc);
            return sizeof(mx_code_upval_guard_t);
        }
        case MX_HOP_BR_BOOL: {
            return mx_jit_br_bool(cc);
        }
        case MX_HOP_BR_LT_I64_RR: {
            return mx_jit_br_i(cc, MX_X64_CC_L, MX_X64_CC_G, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_LT_I64_RI: {
            return mx_jit_br_i(cc, MX_X64_CC_L, MX_X64_CC_G, MX_JIT_FORM_RI);
        }
        case MX_HOP_BR_LT_I64_IR: {
            return mx_jit_br_i(cc, MX_X64_CC_L, MX_X64_CC_G, MX_JIT_FORM_IR);
        }
        case MX_HOP_BR_LE_I64_RR: {
            return mx_jit_br_i(cc, MX_X64_CC_LE, MX_X64_CC_GE, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_LE_I64_RI: {
            return mx_jit_br_i(cc, MX_X64_CC_LE, MX_X64_CC_GE, MX_JIT_FORM_RI);
        }
        case MX_HOP_BR_LE_I64_IR: {
            return mx_jit_br_i(cc, MX_X64_CC_LE, MX_X64_CC_GE, MX_JIT_FORM_IR);
        }
        case MX_HOP_BR_EQ_I64_RR: {
            return mx_jit_br_i(cc, MX_X64_CC_E, MX_X64_CC_E, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_EQ_I64_RI: {
            return mx_jit_br_i(cc, MX_X64_CC_E, MX_X64_CC_E, MX_JIT_FORM_RI);
        }
        case MX_HOP_BR_EQ_I64_IR: {
            return mx_jit_br_i(cc, MX_X64_CC_E, MX_X64_CC_E, MX_JIT_FORM_IR);
        }
        case MX_HOP_BR_EQ_RAW: {
            return mx_jit_br_i(cc, MX_X64_CC_E, MX_X64_CC_E, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_LT_F64_RR: {
            return mx_jit_br_f(cc, 0, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_LT_F64_RI: {
            return mx_jit_br_f(cc, 0, MX_JIT_FORM_RI);
        }
        case MX_HOP_BR_LT_F64_IR: {
            return mx_jit_br_f(cc, 0, MX_JIT_FORM_IR);
        }
        case MX_HOP_BR_LE_F64_RR: {
            return mx_jit_br_f(cc, 1, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_LE_F64_RI: {
            return mx_jit_br_f(cc, 1, MX_JIT_FORM_RI);
        }
        case MX_HOP_BR_LE_F64_IR: {
            return mx_jit_br_f(cc, 1, MX_JIT_FORM_IR);
        }
        case MX_HOP_BR_EQ_F64_RR: {
            return mx_jit_br_f(cc, 2, MX_JIT_FORM_RR);
        }
        case MX_HOP_BR_EQ_F64_RI: {
            return mx_jit_br_f(cc, 2, MX_JIT_FORM_RI);
        }
        case MX_HOP_BR_EQ_F64_IR: {
            return mx_jit_br_f(cc, 2, MX_JIT_FORM_IR);
        }
        case MX_HOP_BR_LT_INT_F64:
        case MX_HOP_BR_LE_INT_F64:
        case MX_HOP_BR_EQ_INT_F64:
        case MX_HOP_BR_LT_F64_INT:
        case MX_HOP_BR_LE_F64_INT: {
            return mx_jit_br_mixed(cc, hop);
        }
        case MX_HOP_BR_LT_STR:
        case MX_HOP_BR_LE_STR: {
            return mx_jit_br_rt(cc, hop);
        }
        case MX_HOP_BR_EQ_STR: {
            return mx_jit_br_eq_str(cc);
        }
        case MX_HOP_TABLE_GET_SK: {
            if (mx_jit_defer_can_get(cc)) {
                return mx_jit_defer_get(cc);
            } else {
                return mx_jit_get_sk(cc);
            }
        }
        case MX_HOP_TABLE_GET_IR: {
            return mx_jit_get_int(cc, hop);
        }
        case MX_HOP_TABLE_GET_IK: {
            if (mx_jit_sink_free(cc, ((const mx_code_get_ik_t *)(const void *)cc->ip)->t)) {
                return mx_jit_get_int(cc, hop);
            } else {
                return mx_jit_sink_get(cc);
            }
        }
        case MX_HOP_METHOD_GET_SK: {
            return mx_jit_method_get(cc);
        }
        case MX_HOP_TABLE_GET: {
            return mx_jit_get_var(cc);
        }
        case MX_HOP_UPVAL_GET: {
            return mx_jit_upval_get(cc);
        }
        case MX_HOP_CALL_LUA: {
            return mx_jit_call_lua(cc);
        }
        case MX_HOP_TAILCALL_LUA: {
            return mx_jit_tailcall_lua(cc);
        }
        case MX_HOP_CALL_FAST: {
            return mx_jit_call_fast(cc);
        }
        case MX_HOP_CALL_META: {
            return mx_jit_call_meta(cc);
        }
        case MX_HOP_META_CMP: {
            return mx_jit_meta_cmp(cc);
        }
        case MX_HOP_META_OP: {
            return mx_jit_meta_op(cc);
        }
        case MX_HOP_CELL: {
            mx_jit_code_call(cc, MX_JIT_SLOT_CELL, hop);
            return 0;
        }
        case MX_HOP_UNPACK: {
            mx_jit_unpack(cc);
            return sizeof(mx_code_unpack_t);
        }
        case MX_HOP_CALL: {
            mx_kind_t kind = (mx_kind_t)(((const mx_code_call_t *)(const void *)cc->ip)->fn.tag >> 1);
            if (kind == MX_KIND_FFI || kind == cc->vm->kinds.cfn) {
                return mx_jit_call_ffi(cc);
            } else {
                mx_jit_stop(cc);
                return 0;
            }
        }
        default: {
            mx_jit_stop(cc);
            return 0;
        }
    }
}

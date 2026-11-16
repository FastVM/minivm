
#include "cc.h"

void mx_jit_alu(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, uint32_t b) {
    if (out == b && out != a && op != MX_X64_ALU_SUB) {
        mx_jit_alu(cc, op, out, b, a);
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, a);
        if (mx_jit_is_cached(cc, b)) {
            mx_x64_reg_t rb = mx_jit_use_g(cc, b);
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_alu_rr(&cc->hot, op, d, rb);
        } else {
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_alu_rm(&cc->hot, op, d, MX_X64_RBX, mx_jit_disp(b));
        }
    }
}

void mx_jit_alu_i(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, uint64_t imm) {
    mx_x64_reg_t ra = mx_jit_use_g(cc, a);
    if (op == MX_X64_ALU_ADD && out != a && mx_jit_fits32(imm)) {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_lea(&cc->hot, d, ra, (int32_t)imm);
    } else if (mx_jit_fits32(imm)) {
        mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
        mx_x64_alu_ri(&cc->hot, op, d, (int32_t)imm);
    } else {
        mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, imm);
        mx_x64_alu_rr(&cc->hot, op, d, MX_X64_RAX);
    }
}

void mx_jit_sub_ir(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint64_t imm) {
    mx_x64_reg_t ra = mx_jit_use_g(cc, a);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, imm);
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, MX_X64_RAX, ra);
    mx_x64_reg_t d = mx_jit_def_g(cc, out);
    mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
}

void mx_jit_mul(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint32_t b) {
    if (out == b && out != a) {
        mx_jit_mul(cc, out, b, a);
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, a);
        if (mx_jit_is_cached(cc, b)) {
            mx_x64_reg_t rb = mx_jit_use_g(cc, b);
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_imul_rr(&cc->hot, d, rb);
        } else {
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_imul_rm(&cc->hot, d, MX_X64_RBX, mx_jit_disp(b));
        }
    }
}

void mx_jit_mul_i(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint64_t imm) {
    mx_x64_reg_t ra = mx_jit_use_g(cc, a);
    if (mx_jit_fits32(imm)) {
        if (out == a) {
            cc->g[ra].is_dirty = true;
            cc->g[ra].is_const = false;
            mx_jit_drop_arrays(cc, cc->off + out);
            mx_x64_imul_rri(&cc->hot, ra, ra, (int32_t)imm);
        } else {
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_imul_rri(&cc->hot, d, ra, (int32_t)imm);
        }
    } else {
        mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, imm);
        mx_x64_imul_rr(&cc->hot, d, MX_X64_RAX);
    }
}

void mx_jit_load_opnd(mx_jit_cc_t *cc, mx_x64_reg_t d, mx_jit_opnd_t o) {
    if (o.is_imm) {
        mx_x64_mov_ri(&cc->hot, d, o.value);
    } else {
        mx_jit_load_reg(cc, d, (uint32_t)o.value);
    }
}

void mx_jit_divmod(mx_jit_cc_t *cc, bool is_mod, uint32_t out, mx_jit_opnd_t a, mx_jit_opnd_t d) {
    if (d.is_imm && d.value == 0) {
        mx_jit_stop(cc);
    } else {
        mx_jit_load_opnd(cc, MX_X64_RCX, d);
        if (!d.is_imm) {
            mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, mx_jit_exit_stub(cc));
        }
        uint8_t *neg;
        if (!d.is_imm) {
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, MX_X64_RCX, -1);
            neg = mx_jit_label(&cc->hot, MX_X64_CC_E);
        } else {
            neg = NULL;
        }
        uint8_t *done;
        if (!d.is_imm || d.value != UINT64_MAX) {
            mx_jit_load_opnd(cc, MX_X64_RAX, a);
            mx_x64_cqo(&cc->hot);
            mx_x64_idiv(&cc->hot, MX_X64_RCX);
            mx_x64_test_rr(&cc->hot, MX_X64_RDX, MX_X64_RDX);
            uint8_t *exact = mx_jit_label(&cc->hot, MX_X64_CC_E);
            if (is_mod) {
                mx_x64_mov_rr(&cc->hot, MX_X64_RAX, MX_X64_RDX);
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_XOR, MX_X64_RAX, MX_X64_RCX);
                uint8_t *same = mx_jit_label(&cc->hot, MX_X64_CC_GE);
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_RCX);
                mx_x64_patch(same, cc->hot.p);
                mx_x64_patch(exact, cc->hot.p);
                mx_x64_mov_rr(&cc->hot, MX_X64_RAX, MX_X64_RDX);
            } else {
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_XOR, MX_X64_RDX, MX_X64_RCX);
                uint8_t *same = mx_jit_label(&cc->hot, MX_X64_CC_GE);
                mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RAX, 1);
                mx_x64_patch(same, cc->hot.p);
                mx_x64_patch(exact, cc->hot.p);
            }
            if (!d.is_imm) {
                done = mx_jit_label_jmp(&cc->hot);
            } else {
                done = NULL;
            }
        } else {
            done = NULL;
        }
        if (neg != NULL) {
            mx_x64_patch(neg, cc->hot.p);
        }
        if (!d.is_imm || d.value == UINT64_MAX) {
            if (is_mod) {
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, 0);
            } else {
                mx_jit_load_opnd(cc, MX_X64_RAX, a);
                mx_x64_neg(&cc->hot, MX_X64_RAX);
            }
        }
        if (done != NULL) {
            mx_x64_patch(done, cc->hot.p);
        }
        mx_x64_reg_t r = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, r, MX_X64_RAX);
    }
}

bool mx_jit_divmod_pow2(mx_jit_cc_t *cc, bool is_mod, uint32_t out, uint32_t a, int64_t d) {
    if (d <= 0 || (d & (d - 1)) != 0) {
        return false;
    } else {
        if (is_mod) {
            mx_jit_alu_i(cc, MX_X64_ALU_AND, out, a, (uint64_t)(d - 1));
        } else {
            mx_x64_reg_t ra = mx_jit_use_g(cc, a);
            mx_x64_reg_t r = mx_jit_target_g(cc, out, a, ra);
            if (d != 1) {
                mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, r, (uint8_t)__builtin_ctzll((uint64_t)d));
            }
        }
        return true;
    }
}

bool mx_jit_divmod_const(mx_jit_cc_t *cc, bool is_mod, uint32_t out, uint32_t a, int64_t d) {
    if (d < 3 || d >= (INT64_C(1) << 31)) {
        return false;
    } else {
        uint32_t l = 0;
        while ((UINT64_C(1) << l) < (uint64_t)d) {
            l += 1;
        }
        unsigned __int128 top = (unsigned __int128)1 << (63 + l);
        uint64_t m = (uint64_t)((top + (unsigned __int128)d - 1) / (unsigned __int128)d);
        mx_jit_load_reg(cc, MX_X64_RCX, a);
        mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
        uint8_t *neg = mx_jit_label(&cc->hot, MX_X64_CC_L);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, m);
        mx_x64_mul(&cc->hot, MX_X64_RCX);
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHR, MX_X64_RDX, (uint8_t)(l - 1));
        if (is_mod) {
            mx_x64_imul_rri(&cc->hot, MX_X64_RDX, MX_X64_RDX, (int32_t)d);
            mx_x64_mov_rr(&cc->hot, MX_X64_RAX, MX_X64_RCX);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, MX_X64_RAX, MX_X64_RDX);
        } else {
            mx_x64_mov_rr(&cc->hot, MX_X64_RAX, MX_X64_RDX);
        }
        mx_x64_patch(neg, cc->cold.p);
        mx_x64_mov_rr(&cc->cold, MX_X64_RAX, MX_X64_RCX);
        mx_x64_mov_ri(&cc->cold, MX_X64_RCX, (uint64_t)d);
        mx_x64_cqo(&cc->cold);
        mx_x64_idiv(&cc->cold, MX_X64_RCX);
        mx_x64_test_rr(&cc->cold, MX_X64_RDX, MX_X64_RDX);
        uint8_t *exact = mx_jit_label(&cc->cold, MX_X64_CC_E);
        if (is_mod) {
            mx_x64_alu_rr(&cc->cold, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_RCX);
            mx_x64_patch(exact, cc->cold.p);
            mx_x64_mov_rr(&cc->cold, MX_X64_RAX, MX_X64_RDX);
        } else {
            mx_x64_alu_ri(&cc->cold, MX_X64_ALU_SUB, MX_X64_RAX, 1);
            mx_x64_patch(exact, cc->cold.p);
        }
        mx_x64_jmp(&cc->cold, cc->hot.p);
        mx_x64_reg_t r = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, r, MX_X64_RAX);
        return true;
    }
}

void mx_jit_shift_i(mx_jit_cc_t *cc, bool is_left, uint32_t out, uint32_t a, int64_t count) {
    if (count <= -64 || count >= 64) {
        mx_jit_move_i(cc, out, 0);
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, a);
        mx_x64_reg_t r = mx_jit_target_g(cc, out, a, ra);
        uint8_t by;
        if (count < 0) {
            by = (uint8_t)-count;
        } else {
            by = (uint8_t)count;
        }
        if (count != 0 && (count > 0) == is_left) {
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, r, by);
        } else if (count != 0) {
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHR, r, by);
        }
    }
}

void mx_jit_sse(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint32_t b) {
    if (out == b && out != a && (op == MX_X64_SSE_ADD || op == MX_X64_SSE_MUL)) {
        mx_jit_sse(cc, op, out, b, a);
    } else {
        uint32_t ra = mx_jit_use_x(cc, a);
        if (mx_jit_is_cached(cc, b)) {
            uint32_t rb = mx_jit_use_x(cc, b);
            uint32_t d = mx_jit_target_x(cc, out, a, ra);
            mx_x64_sse_rr(&cc->hot, op, d, rb);
        } else {
            uint32_t d = mx_jit_target_x(cc, out, a, ra);
            mx_x64_sse_rm(&cc->hot, op, d, MX_X64_RBX, mx_jit_disp(b));
        }
    }
}

void mx_jit_sse_ri(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint64_t imm) {
    uint32_t ra = mx_jit_use_x(cc, a);
    uint32_t d = mx_jit_target_x(cc, out, a, ra);
    mx_x64_sse_rip(&cc->hot, op, d, mx_jit_pool(cc, imm));
}

void mx_jit_sse_ir(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint64_t imm) {
    uint32_t ra = mx_jit_use_x(cc, a);
    mx_jit_load_lit_x(cc, MX_JIT_XMM_SCRATCH, imm);
    mx_x64_sse_rr(&cc->hot, op, MX_JIT_XMM_SCRATCH, ra);
    uint32_t d = mx_jit_def_x(cc, out);
    mx_x64_movaps(&cc->hot, d, MX_JIT_XMM_SCRATCH);
}

void mx_jit_to_f64(mx_jit_cc_t *cc, uint32_t x, uint32_t reg) {
    mx_x64_xorpd(&cc->hot, x, x);
    uint8_t g = mx_jit_find_g(cc, reg);
    uint8_t cached_x = mx_jit_find_x(cc, reg);
    if (g != MX_JIT_NONE) {
        mx_x64_cvtsi2sd_rr(&cc->hot, x, g);
    } else if (cached_x != MX_JIT_NONE) {
        mx_x64_movq_rx(&cc->hot, MX_X64_RAX, cached_x);
        mx_x64_cvtsi2sd_rr(&cc->hot, x, MX_X64_RAX);
    } else {
        mx_x64_cvtsi2sd_rm(&cc->hot, x, MX_X64_RBX, mx_jit_disp(reg));
    }
}

void mx_jit_neg_f64(mx_jit_cc_t *cc, uint32_t out, uint32_t a) {
    mx_jit_load_reg(cc, MX_X64_RAX, a);
    mx_x64_btc_i(&cc->hot, MX_X64_RAX, 63);
    uint32_t d = mx_jit_def_x(cc, out);
    mx_x64_movq_xr(&cc->hot, d, MX_X64_RAX);
}

void mx_jit_unary_i(mx_jit_cc_t *cc, bool is_neg, uint32_t out, uint32_t a) {
    mx_x64_reg_t ra = mx_jit_use_g(cc, a);
    mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
    if (is_neg) {
        mx_x64_neg(&cc->hot, d);
    } else {
        mx_x64_not(&cc->hot, d);
    }
}

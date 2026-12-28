
#include "cc.h"

void mx_jit_alu(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, uint32_t b) {
    if (out == b && out != a && op != MX_X64_ALU_SUB) {
        mx_jit_alu(cc, op, out, b, a);
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, a);
        if (op == MX_X64_ALU_ADD && out != a && out != b && mx_jit_is_cached(cc, b)) {
            mx_x64_reg_t rb = mx_jit_use_g(cc, b);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            uint8_t *at = cc->hot.p;
            mx_x64_lea_x1(&cc->hot, d, ra, rb, 0);
            cc->fold = (mx_jit_fold_t) { .at = at, .end = cc->hot.p, .ip = cc->ip + sizeof(mx_code_rrr_t), .disp = 0, .d = d, .a = ra, .b = rb };
        } else if (mx_jit_is_cached(cc, b)) {
            mx_x64_reg_t rb = mx_jit_use_g(cc, b);
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_alu_rr(&cc->hot, op, d, rb);
        } else {
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_alu_rm(&cc->hot, op, d, MX_X64_RBX, mx_jit_disp(b));
        }
    }
}

bool mx_jit_refold(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, mx_x64_reg_t ra, uint64_t imm) {
    const mx_jit_fold_t *f = &cc->fold;
    int64_t delta;
    if (op == MX_X64_ALU_ADD) {
        delta = (int64_t)imm;
    } else {
        delta = -(int64_t)imm;
    }
    int64_t disp = (int64_t)f->disp + delta;
    if (out != a || f->ip != cc->ip || f->end != cc->hot.p || f->d != ra || (op != MX_X64_ALU_ADD && op != MX_X64_ALU_SUB) || !mx_jit_fits32(imm) || disp != (int64_t)(int32_t)disp) {
        return false;
    } else {
        mx_jit_target_g(cc, out, a, ra);
        cc->hot.p = f->at;
        if (f->b == MX_JIT_NONE) {
            mx_x64_lea(&cc->hot, f->d, f->a, (int32_t)disp);
        } else {
            mx_x64_lea_x1(&cc->hot, f->d, f->a, f->b, (int32_t)disp);
        }
        cc->fold.end = cc->hot.p;
        cc->fold.ip = cc->ip + sizeof(mx_code_rri_t);
        cc->fold.disp = (int32_t)disp;
        return true;
    }
}

void mx_jit_alu_i(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, uint64_t imm) {
    mx_x64_reg_t ra = mx_jit_use_g(cc, a);
    if (mx_jit_refold(cc, op, out, a, ra, imm)) {
        return;
    } else if (op == MX_X64_ALU_AND && imm == UINT32_MAX && out == a) {
        mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
        mx_x64_mov32_rr(&cc->hot, d, d);
    } else if (op == MX_X64_ALU_AND && imm == UINT32_MAX) {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov32_rr(&cc->hot, d, ra);
    } else if (op == MX_X64_ALU_ADD && out != a && mx_jit_fits32(imm)) {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        uint8_t *at = cc->hot.p;
        mx_x64_lea(&cc->hot, d, ra, (int32_t)imm);
        cc->fold = (mx_jit_fold_t) { .at = at, .end = cc->hot.p, .ip = cc->ip + sizeof(mx_code_rri_t), .disp = (int32_t)imm, .d = d, .a = ra, .b = MX_JIT_NONE };
    } else if (op == MX_X64_ALU_SUB && out != a && mx_jit_fits32(UINT64_C(0) - imm)) {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        uint8_t *at = cc->hot.p;
        mx_x64_lea(&cc->hot, d, ra, (int32_t)(UINT64_C(0) - imm));
        cc->fold = (mx_jit_fold_t) { .at = at, .end = cc->hot.p, .ip = cc->ip + sizeof(mx_code_rri_t), .disp = (int32_t)(UINT64_C(0) - imm), .d = d, .a = ra, .b = MX_JIT_NONE };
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
    if (imm == 2 && out != a) {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_lea_x1(&cc->hot, d, ra, ra, 0);
    } else if (imm != 0 && (imm & (imm - 1)) == 0) {
        mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
        if (imm != 1) {
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, d, (uint8_t)__builtin_ctzll(imm));
        }
    } else if (mx_jit_fits32(imm)) {
        if (out == a) {
            mx_x64_reg_t d = mx_jit_target_g(cc, out, a, ra);
            mx_x64_imul_rri(&cc->hot, d, d, (int32_t)imm);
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
        mx_x64_reg_t ra = mx_jit_use_g(cc, a);
        mx_x64_reg_t r = mx_jit_target_g(cc, out, a, ra);
        mx_x64_test_rr(&cc->hot, r, r);
        uint8_t *neg = mx_jit_label(&cc->hot, MX_X64_CC_L);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, m);
        mx_x64_mul(&cc->hot, r);
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHR, MX_X64_RDX, (uint8_t)(l - 1));
        if (is_mod && d == 3) {
            mx_x64_lea_x2(&cc->hot, MX_X64_RDX, MX_X64_RDX, MX_X64_RDX, 0);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, r, MX_X64_RDX);
        } else if (is_mod && d == 5) {
            mx_x64_lea_x4(&cc->hot, MX_X64_RDX, MX_X64_RDX, MX_X64_RDX, 0);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, r, MX_X64_RDX);
        } else if (is_mod && d == 9) {
            mx_x64_lea_x(&cc->hot, MX_X64_RDX, MX_X64_RDX, MX_X64_RDX, 0);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, r, MX_X64_RDX);
        } else if (is_mod && (d & (d + 1)) == 0) {
            mx_x64_mov_rr(&cc->hot, MX_X64_RAX, MX_X64_RDX);
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RDX, (uint8_t)l);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, MX_X64_RDX, MX_X64_RAX);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, r, MX_X64_RDX);
        } else if (is_mod) {
            mx_x64_imul_rri(&cc->hot, MX_X64_RDX, MX_X64_RDX, (int32_t)d);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, r, MX_X64_RDX);
        } else {
            mx_x64_mov_rr(&cc->hot, r, MX_X64_RDX);
        }
        mx_x64_patch(neg, cc->cold.p);
        mx_x64_mov_rr(&cc->cold, MX_X64_RAX, r);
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
        mx_x64_mov_rr(&cc->cold, r, MX_X64_RAX);
        mx_x64_jmp(&cc->cold, cc->hot.p);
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

void mx_jit_shift_r(mx_jit_cc_t *cc, bool is_left, uint32_t out, mx_jit_opnd_t a, uint32_t b) {
    mx_x64_shift_t op;
    mx_x64_shift_t other;
    if (is_left) {
        op = MX_X64_SHIFT_SHL;
        other = MX_X64_SHIFT_SHR;
    } else {
        op = MX_X64_SHIFT_SHR;
        other = MX_X64_SHIFT_SHL;
    }
    mx_jit_load_reg(cc, MX_X64_RCX, b);
    mx_x64_reg_t r;
    if (a.is_imm) {
        r = mx_jit_def_g(cc, out);
        mx_x64_mov_ri(&cc->hot, r, a.value);
    } else {
        mx_x64_reg_t ra = mx_jit_use_g(cc, (uint32_t)a.value);
        r = mx_jit_target_g(cc, out, (uint32_t)a.value, ra);
    }
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, MX_X64_RCX, 63);
    mx_x64_jcc(&cc->hot, MX_X64_CC_A, cc->cold.p);
    mx_x64_shift_cl(&cc->hot, op, r);
    mx_x64_neg(&cc->cold, MX_X64_RCX);
    mx_x64_alu_ri(&cc->cold, MX_X64_ALU_CMP, MX_X64_RCX, 63);
    uint8_t *zero = mx_jit_label(&cc->cold, MX_X64_CC_A);
    mx_x64_shift_cl(&cc->cold, other, r);
    mx_x64_jmp(&cc->cold, cc->hot.p);
    mx_x64_patch(zero, cc->cold.p);
    mx_x64_mov_ri(&cc->cold, r, 0);
    mx_x64_jmp(&cc->cold, cc->hot.p);
}

bool mx_jit_mul_shares(const mx_jit_mul_t *one, const mx_jit_mul_t *two) {
    bool is_a = two->a != UINT32_MAX && (two->a == one->a || two->a == one->b);
    bool is_b = two->b != UINT32_MAX && (two->b == one->a || two->b == one->b);
    return is_a || is_b;
}

void mx_jit_mul_gap(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t a, uint32_t b) {
    if (cc->fpu == MX_JIT_FPU_SPLIT && op == MX_X64_SSE_MUL) {
        mx_jit_mul_t mul = { .run = cc->hot.fp_run, .a = a, .b = b };
        bool is_near = cc->last_mul.run == cc->hot.fp_run && mx_jit_mul_shares(&cc->last_mul, &mul);
        if (is_near && cc->hot.fp - cc->last_mul.fp == 1) {
            mx_x64_fp_pad(&cc->hot, MX_JIT_XMM_SCRATCH);
        }
        if (cc->head_mul.run == UINT32_MAX && cc->head_run == cc->hot.fp_run) {
            cc->head_mul = mul;
            cc->head_mul.fp = cc->hot.fp - cc->head_fp;
            if (a != UINT32_MAX && ((cc->redef >> (a & 63)) & 1) != 0) {
                cc->head_mul.a = UINT32_MAX;
            }
            if (b != UINT32_MAX && ((cc->redef >> (b & 63)) & 1) != 0) {
                cc->head_mul.b = UINT32_MAX;
            }
        } else if (cc->head_mul.run == UINT32_MAX) {
            cc->head_mul = (mx_jit_mul_t) { .run = cc->hot.fp_run, .a = UINT32_MAX, .b = UINT32_MAX };
        }
        cc->last_mul = mul;
        cc->last_mul.fp = cc->hot.fp + 1;
    }
}

void mx_jit_mul_edge(mx_jit_cc_t *cc) {
    bool is_live = cc->fpu == MX_JIT_FPU_SPLIT && cc->last_mul.run == cc->hot.fp_run && cc->head_mul.run != UINT32_MAX && cc->head_run == cc->hot.fp_run;
    if (is_live && mx_jit_mul_shares(&cc->last_mul, &cc->head_mul) && cc->hot.fp - cc->last_mul.fp + cc->head_mul.fp == 1) {
        mx_x64_fp_pad(&cc->hot, MX_JIT_XMM_SCRATCH);
    }
}

void mx_jit_mul_redef(mx_jit_cc_t *cc, uint32_t abs) {
    cc->redef |= UINT64_C(1) << (abs & 63);
    if (cc->last_mul.a == abs) {
        cc->last_mul.a = UINT32_MAX;
    }
    if (cc->last_mul.b == abs) {
        cc->last_mul.b = UINT32_MAX;
    }
}

void mx_jit_mul_head(mx_jit_cc_t *cc) {
    cc->head_fp = cc->hot.fp;
    cc->head_run = cc->hot.fp_run;
    cc->redef = 0;
    cc->last_mul = (mx_jit_mul_t) { .run = UINT32_MAX, .a = UINT32_MAX, .b = UINT32_MAX };
    cc->head_mul = (mx_jit_mul_t) { .run = UINT32_MAX, .a = UINT32_MAX, .b = UINT32_MAX };
}

void mx_jit_sse(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint32_t b) {
    if (op == MX_X64_SSE_ADD || op == MX_X64_SSE_MUL) {
        mx_jit_sse_in(cc, op, out, b, a);
    } else {
        mx_jit_sse_in(cc, op, out, a, b);
    }
}

void mx_jit_sse_in(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint32_t b) {
    if (cc->isa == MX_JIT_ISA_AVX && (out != b || mx_jit_is_cached(cc, b))) {
        uint32_t ra = mx_jit_use_x(cc, a);
        if (mx_jit_is_cached(cc, b)) {
            uint32_t rb = mx_jit_use_x(cc, b);
            mx_jit_mul_gap(cc, op, cc->off + a, cc->off + b);
            uint32_t d;
            if (out == a) {
                d = mx_jit_target_x(cc, out, a, ra);
            } else if (out == b) {
                d = mx_jit_target_x(cc, out, b, rb);
            } else {
                d = mx_jit_def_x(cc, out);
            }
            mx_x64_vsse_rr(&cc->hot, op, d, ra, rb);
        } else {
            mx_jit_mul_gap(cc, op, cc->off + a, cc->off + b);
            uint32_t d;
            if (out == a) {
                d = mx_jit_target_x(cc, out, a, ra);
            } else {
                d = mx_jit_def_x(cc, out);
            }
            mx_x64_vsse_rm(&cc->hot, op, d, ra, MX_X64_RBX, mx_jit_disp(b));
        }
    } else {
        uint32_t ra = mx_jit_use_x(cc, a);
        if (mx_jit_is_cached(cc, b)) {
            uint32_t rb = mx_jit_use_x(cc, b);
            mx_jit_mul_gap(cc, op, cc->off + a, cc->off + b);
            uint32_t d = mx_jit_target_x(cc, out, a, ra);
            mx_x64_sse_rr(&cc->hot, op, d, rb);
        } else {
            mx_jit_mul_gap(cc, op, cc->off + a, cc->off + b);
            uint32_t d = mx_jit_target_x(cc, out, a, ra);
            mx_x64_sse_rm(&cc->hot, op, d, MX_X64_RBX, mx_jit_disp(b));
        }
    }
}

void mx_jit_sse_ri(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint64_t imm) {
    double two = 2.0;
    uint64_t two_bits;
    memcpy(&two_bits, &two, sizeof(two_bits));
    uint32_t ra = mx_jit_use_x(cc, a);
    if (op == MX_X64_SSE_MUL && imm == two_bits && cc->isa == MX_JIT_ISA_AVX && out != a) {
        uint32_t d = mx_jit_def_x(cc, out);
        mx_x64_vsse_rr(&cc->hot, MX_X64_SSE_ADD, d, ra, ra);
    } else if (op == MX_X64_SSE_MUL && imm == two_bits) {
        uint32_t d = mx_jit_target_x(cc, out, a, ra);
        mx_x64_sse_rr(&cc->hot, MX_X64_SSE_ADD, d, d);
    } else if (cc->isa == MX_JIT_ISA_AVX && out != a) {
        mx_jit_mul_gap(cc, op, cc->off + a, UINT32_MAX);
        uint32_t d = mx_jit_def_x(cc, out);
        mx_x64_vsse_rip(&cc->hot, op, d, ra, mx_jit_pool(cc, imm));
    } else {
        mx_jit_mul_gap(cc, op, cc->off + a, UINT32_MAX);
        uint32_t d = mx_jit_target_x(cc, out, a, ra);
        mx_x64_sse_rip(&cc->hot, op, d, mx_jit_pool(cc, imm));
    }
}

void mx_jit_sse_ir(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint64_t imm) {
    uint32_t ra = mx_jit_use_x(cc, a);
    if (out != a) {
        uint32_t d = mx_jit_def_x(cc, out);
        mx_jit_load_lit_x(cc, d, imm);
        mx_x64_sse_rr(&cc->hot, op, d, ra);
    } else {
        uint32_t d = mx_jit_alloc_x(cc);
        mx_jit_load_lit_x(cc, d, imm);
        mx_x64_sse_rr(&cc->hot, op, d, ra);
        mx_jit_drop(cc, out);
        mx_jit_set(cc, &cc->x[d], cc->off + out, true);
    }
}

void mx_jit_to_f64(mx_jit_cc_t *cc, uint32_t x, uint32_t reg) {
    uint8_t g = mx_jit_find_g(cc, reg);
    uint8_t cached_x = mx_jit_find_x(cc, reg);
    if (g != MX_JIT_NONE && cc->isa == MX_JIT_ISA_AVX) {
        mx_x64_vcvtsi2sd_rr(&cc->hot, x, MX_JIT_XMM_STILL, g);
        return;
    }
    mx_x64_xorpd(&cc->hot, x, x);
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

bool mx_jit_is_pow2_f64(uint64_t bits) {
    double by = (mx_val_t) { .bits = bits }.f64;
    return by >= 1.0 && by <= 0x1p1000 && (bits & ((UINT64_C(1) << 52) - 1)) == 0;
}

void mx_jit_fmod_steps(mx_x64_t *a, uint32_t x, const uint8_t *by, const uint8_t *inverse) {
    mx_x64_vsse_rip(a, MX_X64_SSE_MUL, MX_JIT_XMM_SCRATCH, x, inverse);
    mx_x64_vfloorsd(a, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_SCRATCH);
    if (mx_jit_has_fma()) {
        mx_x64_vfnmadd_rip(a, MX_JIT_XMM_SCRATCH, x, by);
    } else {
        mx_x64_vsse_rip(a, MX_X64_SSE_MUL, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_SCRATCH, by);
        mx_x64_vsse_rr(a, MX_X64_SSE_SUB, MX_JIT_XMM_SCRATCH, x, MX_JIT_XMM_SCRATCH);
    }
}

void mx_jit_fmod_pow2(mx_jit_cc_t *cc, uint32_t x, uint64_t bits) {
    mx_x64_t *hot = &cc->hot;
    mx_x64_t *cold = &cc->cold;
    const uint8_t *by = mx_jit_pool(cc, bits);
    const uint8_t *inverse = mx_jit_pool(cc, (mx_val_t) { .f64 = 1.0 / (mx_val_t) { .bits = bits }.f64 }.bits);
    const uint8_t *zero = mx_jit_pool(cc, 0);
    mx_x64_movq_rx(hot, MX_X64_RAX, x);
    mx_x64_test_rr(hot, MX_X64_RAX, MX_X64_RAX);
    uint8_t *minus = mx_jit_label(hot, MX_X64_CC_L);
    mx_jit_fmod_steps(hot, x, by, inverse);
    mx_x64_patch(minus, cold->p);
    mx_jit_fmod_steps(cold, x, by, inverse);
    mx_x64_ucomisd_rip(cold, MX_JIT_XMM_SCRATCH, zero);
    mx_x64_jcc(cold, MX_X64_CC_P, hot->p);
    mx_x64_jcc(cold, MX_X64_CC_A, hot->p);
    uint8_t *below = mx_jit_label(cold, MX_X64_CC_NE);
    mx_x64_vsse_rip(cold, MX_X64_SSE_MUL, MX_JIT_XMM_SCRATCH, x, zero);
    mx_x64_jmp(cold, hot->p);
    mx_x64_patch(below, cold->p);
    mx_x64_vsse_rip(cold, MX_X64_SSE_ADD, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_SCRATCH, by);
    mx_x64_jmp(cold, hot->p);
}

bool mx_jit_floor_f64(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_rrr_t *rrr = (const void *)cc->ip;
    const mx_code_rri_t *rri = (const void *)cc->ip;
    if (cc->isa != MX_JIT_ISA_AVX || (hop == MX_HOP_MOD_F64_RI && !mx_jit_is_pow2_f64(rri->imm))) {
        return false;
    } else {
        uint32_t xa = mx_jit_use_x(cc, rrr->a);
        if (hop == MX_HOP_MOD_F64_RI) {
            mx_jit_fmod_pow2(cc, xa, rri->imm);
        } else {
            if (hop == MX_HOP_IDIV_F64_RI) {
                mx_x64_vsse_rip(&cc->hot, MX_X64_SSE_DIV, MX_JIT_XMM_SCRATCH, xa, mx_jit_pool(cc, rri->imm));
            } else {
                mx_x64_vsse_rr(&cc->hot, MX_X64_SSE_DIV, MX_JIT_XMM_SCRATCH, xa, mx_jit_use_x(cc, rrr->b));
            }
            mx_x64_vfloorsd(&cc->hot, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_SCRATCH);
        }
        uint32_t d = mx_jit_def_x(cc, rrr->out);
        mx_x64_movaps(&cc->hot, d, MX_JIT_XMM_SCRATCH);
        return true;
    }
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

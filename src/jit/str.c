
#include "cc.h"

void mx_jit_int_str(mx_jit_cc_t *cc, mx_x64_reg_t d, mx_x64_reg_t v, uint8_t *stub) {
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, v, (int32_t)(sizeof(cc->vm->int_strs) / sizeof(cc->vm->int_strs[0])));
    mx_x64_jcc(&cc->hot, MX_X64_CC_AE, stub);
    mx_x64_load_x(&cc->hot, d, MX_X64_R12, v, (int32_t)offsetof(mx_t, int_strs));
    mx_x64_test_rr(&cc->hot, d, d);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
}

void mx_jit_concat(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_rrr_t *op = (const void *)cc->ip;
    const mx_jit_bit_t *rope = &cc->vm->jit.layout.str_rope;
    uint32_t out = op->out;
    if (MX_GC_STRESS != 0) {
        mx_jit_hop_call(cc, hop);
        mx_x64_test8_al(&cc->hot);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, mx_jit_exit_stub(cc));
        mx_jit_drop(cc, out);
    } else {
        mx_x64_reg_t l = mx_jit_use_g(cc, op->a);
        mx_x64_reg_t r = mx_jit_use_g(cc, op->b);
        uint8_t *stub = mx_jit_slow_stub(cc, hop);
        uint8_t *reload = cc->cold.p;
        mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RBX, mx_jit_disp(out));
        uint8_t *back = mx_jit_label_jmp(&cc->cold);
        mx_x64_patch(cc->slow_join, reload);
        if (hop == MX_HOP_CONCAT_IS) {
            mx_jit_int_str(cc, MX_X64_RAX, l, stub);
        } else {
            mx_x64_test8_mi(&cc->hot, l, (int32_t)rope->off, rope->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        }
        if (hop == MX_HOP_CONCAT_SI) {
            mx_jit_int_str(cc, MX_X64_RDX, r, stub);
        } else {
            mx_x64_test8_mi(&cc->hot, r, (int32_t)rope->off, rope->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_x64_mov_rr(&cc->hot, MX_X64_RDX, r);
        }
        if (hop != MX_HOP_CONCAT_IS) {
            mx_x64_mov_rr(&cc->hot, MX_X64_RAX, l);
        }
        static const mx_x64_reg_t clobbered[] = {MX_X64_RSI, MX_X64_RDI, MX_X64_R8, MX_X64_R10, MX_X64_R11};
        uint32_t nclobbered = sizeof(clobbered) / sizeof(clobbered[0]);
        mx_jit_save_used(cc, &cc->hot, clobbered, nclobbered);
        mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_STRCAT]);
        mx_jit_restore_used(cc, &cc->hot, clobbered, nclobbered);
        mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
        mx_x64_patch(back, cc->hot.p);
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
    }
}

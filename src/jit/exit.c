
#include "cc.h"

void mx_jit_exit_to(mx_jit_cc_t *cc, mx_x64_t *a) {
    mx_x64_mov_ri(a, MX_X64_RAX, (uint64_t)(cc->ip - cc->code));
    if (cc->tail != NULL) {
        mx_x64_jmp(a, cc->tail);
    } else {
        mx_jit_tail_code(cc, a);
    }
}

void mx_jit_exit_at(mx_jit_cc_t *cc, mx_x64_t *a, const uint8_t *ip) {
    mx_x64_mov_ri(a, MX_X64_RAX, (uint64_t)(ip - cc->code));
    if (cc->tail != NULL) {
        mx_x64_jmp(a, cc->tail);
    } else {
        mx_jit_tail_code(cc, a);
    }
}

uint8_t *mx_jit_exit_stub(mx_jit_cc_t *cc) {
    if (cc->hop_exit == NULL) {
        cc->hop_exit = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_jit_exit_to(cc, &cc->cold);
    }
    return cc->hop_exit;
}

uint8_t *mx_jit_miss_stub(mx_jit_cc_t *cc) {
    uint8_t *stub = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)mx_code_version(cc->first));
    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_MISS]);
    mx_jit_exit_to(cc, &cc->cold);
    return stub;
}

void mx_jit_stop(mx_jit_cc_t *cc) {
    mx_x64_jmp(&cc->hot, mx_jit_exit_stub(cc));
}

void mx_jit_call_rt(mx_jit_cc_t *cc, mx_x64_t *a, mx_jit_slot_t slot, mx_hop_t hop) {
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RBX);
    mx_x64_mov_ri(a, MX_X64_RDX, (uint64_t)(uintptr_t)cc->ip);
    mx_x64_mov_ri(a, MX_X64_RCX, hop);
    mx_x64_call_rip(a, &cc->vm->jit.slots[slot]);
}

uint8_t *mx_jit_slow_stub(mx_jit_cc_t *cc, mx_hop_t hop) {
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t reg = cc->g[i].reg;
        bool is_lost;
        if (mx_jit_is_upslot(reg) || mx_jit_is_walk(reg, cc->g[i].bits)) {
            is_lost = true;
        } else if ((reg & MX_JIT_FACT_UPVAL) != 0) {
            is_lost = false;
        } else if ((reg & MX_JIT_FACT_SLOT) != 0) {
            is_lost = true;
        } else {
            is_lost = (reg & MX_JIT_FACT) != 0 && mx_jit_find(cc->g, 16, mx_jit_fact_owner(reg)) == MX_JIT_NONE;
        }
        if (cc->g[i].is_used && is_lost) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
    uint8_t *stub = cc->cold.p;
    mx_jit_frames_cold(cc, &cc->cold);
    mx_jit_spill_regs(cc, &cc->cold);
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT_UPVAL) != 0 && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            mx_x64_store(&cc->cold, MX_X64_RSP, (int32_t)(i * sizeof(uint64_t)), (mx_x64_reg_t)i);
        }
    }
    if (hop == MX_HOP_TABLE_INIT_SK || hop == MX_HOP_TABLE_INIT_IK || hop == MX_HOP_UPVAL_SET || hop == MX_HOP_TABLE_NEW || hop == MX_HOP_VARARGS) {
        mx_jit_call_rt(cc, &cc->cold, mx_jit_hop_slot(hop), hop);
    } else {
        mx_jit_slot_t slot;
        if (hop == MX_HOP_UNPACK) {
            slot = MX_JIT_SLOT_UNPACK;
        } else if (hop == MX_HOP_CONCAT || hop == MX_HOP_CONCAT_SI || hop == MX_HOP_CONCAT_IS) {
            slot = MX_JIT_SLOT_CONCAT;
        } else {
            slot = MX_JIT_SLOT_SET;
        }
        mx_jit_call_rt(cc, &cc->cold, slot, hop);
        mx_x64_test8_al(&cc->cold);
        uint8_t *ok = mx_jit_label(&cc->cold, MX_X64_CC_NE);
        mx_jit_defer_leave(cc, &cc->cold);
        mx_jit_exit_to(cc, &cc->cold);
        mx_x64_patch(ok, cc->cold.p);
    }
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT) == 0 && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            mx_x64_load(&cc->cold, (mx_x64_reg_t)i, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[i].reg));
        } else if (cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT_UPVAL) != 0 && mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            mx_x64_load(&cc->cold, (mx_x64_reg_t)i, MX_X64_RSP, (int32_t)(i * sizeof(uint64_t)));
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used) {
            mx_x64_movsd_load(&cc->cold, i, MX_X64_RBX, mx_jit_home_disp(cc, cc->x[i].reg));
        }
    }
    uint8_t *gone = NULL;
    for (uint32_t i = 0; i < 16; i++) {
        bool is_fact = cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT) != 0 && (cc->g[i].reg & MX_JIT_FACT_UPVAL) == 0;
        bool is_typed = cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT) == 0 && cc->g[i].kind != MX_KIND_NIL;
        bool is_cover = cc->g[i].is_used && cc->g[i].range == MX_JIT_RANGE_COVER;
        if ((is_fact || is_typed || is_cover) && gone == NULL) {
            uint8_t *check = mx_jit_label_jmp(&cc->cold);
            gone = cc->cold.p;
            mx_jit_defer_leave(cc, &cc->cold);
            mx_jit_exit_at(cc, &cc->cold, cc->ip + mx_jit_hop_bytes(hop));
            mx_x64_patch(check, cc->cold.p);
        }
        if (is_fact && mx_jit_is_base(cc->g[i].reg)) {
            mx_x64_reg_t t = mx_jit_find(cc->g, 16, mx_jit_fact_owner(cc->g[i].reg));
            mx_x64_load(&cc->cold, (mx_x64_reg_t)i, t, (int32_t)offsetof(mx_obj_table_t, slots));
        } else if (is_fact) {
            mx_x64_reg_t t = mx_jit_find(cc->g, 16, mx_jit_fact_owner(cc->g[i].reg));
            mx_jit_check_room(&cc->vm->jit.layout, &cc->cold, t, (uint32_t)cc->g[i].bits, gone);
            mx_x64_load(&cc->cold, (mx_x64_reg_t)i, t, (int32_t)offsetof(mx_obj_table_t, entries));
        } else if (is_typed) {
            mx_x64_cmp16_mi(&cc->cold, (mx_x64_reg_t)i, (int32_t)offsetof(mx_obj_table_t, akind), cc->g[i].kind);
            mx_x64_jcc(&cc->cold, MX_X64_CC_NE, gone);
        }
        if (is_cover) {
            mx_x64_load32(&cc->cold, MX_X64_RCX, (mx_x64_reg_t)i, (int32_t)offsetof(mx_obj_table_t, array_len));
            mx_x64_cmp_mr(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[i].limit), MX_X64_RCX);
            mx_x64_jcc(&cc->cold, MX_X64_CC_G, gone);
        }
    }
    cc->slow_join = mx_jit_label_jmp(&cc->cold);
    return stub;
}

uint32_t mx_jit_hop_bytes(mx_hop_t hop) {
    switch (hop) {
        case MX_HOP_CONCAT:
        case MX_HOP_CONCAT_SI:
        case MX_HOP_CONCAT_IS: {
            return sizeof(mx_code_rrr_rec_t);
        }
        case MX_HOP_TABLE_SET: {
            return sizeof(mx_code_table_set_t);
        }
        case MX_HOP_TABLE_SET_SK: {
            return sizeof(mx_code_table_set_sk_t);
        }
        case MX_HOP_TABLE_SET_IR: {
            return sizeof(mx_code_table_set_ir_t);
        }
        case MX_HOP_TABLE_SET_IK: {
            return sizeof(mx_code_table_set_ik_t);
        }
        case MX_HOP_TABLE_INIT_SK: {
            return sizeof(mx_code_table_init_sk_t);
        }
        case MX_HOP_TABLE_INIT_IK: {
            return sizeof(mx_code_table_init_ik_t);
        }
        case MX_HOP_TABLE_NEW: {
            return sizeof(mx_code_table_new_t);
        }
        case MX_HOP_VARARGS: {
            return sizeof(mx_code_varargs_t);
        }
        case MX_HOP_UPVAL_SET: {
            return sizeof(mx_code_upval_set_t);
        }
        case MX_HOP_UNPACK: {
            return sizeof(mx_code_unpack_t);
        }
        default: {
            return sizeof(mx_code_rrr_t);
        }
    }
}

void mx_jit_slow_join(mx_jit_cc_t *cc) {
    mx_x64_patch(cc->slow_join, cc->hot.p);
}

mx_jit_slot_t mx_jit_get_slot(mx_hop_t hop) {
    switch (hop) {
        case MX_HOP_TABLE_GET_SK: {
            return MX_JIT_SLOT_GET_SK;
        }
        case MX_HOP_TABLE_GET_IR: {
            return MX_JIT_SLOT_GET_IR;
        }
        case MX_HOP_TABLE_GET_IK: {
            return MX_JIT_SLOT_GET_IK;
        }
        case MX_HOP_METHOD_GET_SK: {
            return MX_JIT_SLOT_GET_METHOD;
        }
        case MX_HOP_UPVAL_GET: {
            return MX_JIT_SLOT_GET_UPVAL;
        }
        default: {
            return MX_JIT_SLOT_GET_VAR;
        }
    }
}

mx_jit_slot_t mx_jit_hop_slot(mx_hop_t hop) {
    switch (hop) {
        case MX_HOP_TABLE_NEW: {
            return MX_JIT_SLOT_TABLE_NEW;
        }
        case MX_HOP_CONCAT:
        case MX_HOP_CONCAT_SI:
        case MX_HOP_CONCAT_IS: {
            return MX_JIT_SLOT_CONCAT;
        }
        case MX_HOP_CLOSURE: {
            return MX_JIT_SLOT_CLOSURE;
        }
        default: {
            return MX_JIT_SLOT_HOP;
        }
    }
}

uint8_t *mx_jit_get_stub(mx_jit_cc_t *cc, mx_hop_t hop) {
    uint8_t *stub = cc->cold.p;
    mx_jit_frames_cold(cc, &cc->cold);
    mx_jit_spill(cc, &cc->cold);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)cc->ip);
    mx_x64_mov_ri(&cc->cold, MX_X64_RCX, (uint64_t)(uintptr_t)mx_code_version(cc->first));
    mx_x64_mov_ri(&cc->cold, MX_X64_R8, (uint64_t)(uintptr_t)cc->rb);
    mx_x64_jmp(&cc->cold, cc->vm->jit.slots[MX_JIT_SLOT_T_GET_SK + (mx_jit_get_slot(hop) - MX_JIT_SLOT_GET_SK)]);
    return stub;
}

void mx_jit_hop_call(mx_jit_cc_t *cc, mx_hop_t hop) {
    mx_jit_flush(cc);
    mx_jit_call_rt(cc, &cc->hot, mx_jit_hop_slot(hop), hop);
    mx_jit_drop_caller_saved(cc);
    mx_jit_drop_typed(cc);
}

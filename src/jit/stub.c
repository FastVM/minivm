
#include "opt.h"

void mx_jit_epilogue(mx_x64_t *a) {
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, MX_JIT_FRAME_BYTES);
    mx_x64_pop(a, MX_X64_R15);
    mx_x64_pop(a, MX_X64_R14);
    mx_x64_pop(a, MX_X64_R13);
    mx_x64_pop(a, MX_X64_R12);
    mx_x64_pop(a, MX_X64_RBP);
    mx_x64_pop(a, MX_X64_RBX);
    mx_x64_ret(a);
}

void mx_jit_hash_short(mx_x64_t *a) {
    mx_x64_push(a, MX_X64_RAX);
    mx_x64_push(a, MX_X64_RDX);
    mx_x64_mov_ri(a, MX_X64_RAX, MX_VM_HASH_MULT);
    mx_x64_mov_ri(a, MX_X64_RCX, 0);
    mx_x64_mov_ri(a, MX_X64_R8, 0);
    mx_x64_lea_x1(a, MX_X64_RDX, MX_X64_R9, MX_X64_R10, 0);
    mx_x64_cmp32_ri(a, MX_X64_R10, 8);
    uint8_t *below_eight = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_load(a, MX_X64_RCX, MX_X64_R9, 0);
    mx_x64_load(a, MX_X64_R8, MX_X64_RDX, -8);
    mx_x64_cmp32_ri(a, MX_X64_R10, 16);
    uint8_t *below_sixteen = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_imul_rr(a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_alu_rm(a, MX_X64_ALU_ADD, MX_X64_RCX, MX_X64_R9, 8);
    uint8_t *has_two = mx_jit_label_jmp(a);
    mx_x64_patch(below_eight, a->p);
    mx_x64_cmp32_ri(a, MX_X64_R10, 4);
    uint8_t *below_four = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_load32(a, MX_X64_RCX, MX_X64_RDX, -4);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RCX, 32);
    mx_x64_load32(a, MX_X64_RDX, MX_X64_R9, 0);
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RCX, MX_X64_RDX);
    uint8_t *has_halves = mx_jit_label_jmp(a);
    mx_x64_patch(below_four, a->p);
    mx_x64_test_rr(a, MX_X64_R10, MX_X64_R10);
    uint8_t *empty = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_movzx8(a, MX_X64_RCX, MX_X64_RDX, -1);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RCX, 16);
    mx_x64_movzx8(a, MX_X64_RDX, MX_X64_R9, 0);
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RCX, MX_X64_RDX);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_R10);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RDX, 1);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_R9);
    mx_x64_movzx8(a, MX_X64_RDX, MX_X64_RDX, 0);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RDX, 8);
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RCX, MX_X64_RDX);
    mx_x64_patch(below_sixteen, a->p);
    mx_x64_patch(has_two, a->p);
    mx_x64_patch(has_halves, a->p);
    mx_x64_patch(empty, a->p);
    mx_x64_imul_rr(a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RCX, MX_X64_R8);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_RCX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RDX, 32);
    mx_x64_alu_rr(a, MX_X64_ALU_XOR, MX_X64_RCX, MX_X64_RDX);
    mx_x64_imul_rr(a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RCX, MX_X64_R10);
    mx_x64_imul_rr(a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RCX, 32);
    mx_x64_mov_rr(a, MX_X64_R8, MX_X64_RCX);
    mx_x64_pop(a, MX_X64_RDX);
    mx_x64_pop(a, MX_X64_RAX);
}

void mx_jit_stub_probe(mx_jit_t *jit, mx_x64_t *a) {
    const mx_jit_layout_t *layout = &jit->layout;
    int32_t key_kind_at = (int32_t)offsetof(mx_table_entry_t, key_kind);
    jit->slots[MX_JIT_SLOT_PROBE] = a->p;
    mx_x64_test8_mi(a, MX_X64_RDX, (int32_t)layout->str_rope.off, layout->str_rope.mask);
    uint8_t *rope = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load32(a, MX_X64_R8, MX_X64_RDX, (int32_t)offsetof(mx_str_t, hash));
    mx_x64_test_rr(a, MX_X64_R8, MX_X64_R8);
    uint8_t *no_hash = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *hashed = a->p;
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R9, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R9);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *empty = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_lea32(a, MX_X64_R10, MX_X64_R9, -1);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_R10, MX_X64_R8);
    mx_x64_lea_x2(a, MX_X64_R10, MX_X64_R10, MX_X64_R10, 0);
    mx_x64_lea_x(a, MX_X64_R10, MX_X64_RAX, MX_X64_R10, 0);
    mx_x64_lea_x2(a, MX_X64_RCX, MX_X64_R9, MX_X64_R9, 0);
    mx_x64_lea_x(a, MX_X64_R9, MX_X64_RAX, MX_X64_RCX, 0);
    uint8_t *loop = a->p;
    mx_x64_cmp16_mi(a, MX_X64_R10, key_kind_at, MX_KIND_STRING);
    uint8_t *not_str = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp_mr(a, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RDX);
    uint8_t *found = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_rm(a, MX_X64_R8, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, hash));
    uint8_t *same_hash = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *next = a->p;
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R10, (int32_t)sizeof(mx_table_entry_t));
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R10, MX_X64_R9);
    uint8_t *inside = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_mov_rr(a, MX_X64_R10, MX_X64_RAX);
    mx_x64_patch(inside, a->p);
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RCX, 3);
    mx_x64_jcc(a, MX_X64_CC_NE, loop);
    uint8_t *wrapped = mx_jit_label_jmp(a);
    mx_x64_patch(not_str, a->p);
    mx_x64_cmp16_mi(a, MX_X64_R10, key_kind_at, MX_KIND_NIL);
    mx_x64_jcc(a, MX_X64_CC_NE, next);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    uint8_t *hole = mx_jit_label_jmp(a);
    mx_x64_patch(wrapped, a->p);
    mx_x64_patch(empty, a->p);
    mx_x64_mov_ri(a, MX_X64_RCX, 0);
    mx_x64_patch(hole, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    uint8_t *done_absent = mx_jit_label_jmp(a);
    mx_x64_patch(found, a->p);
    uint8_t *hit = a->p;
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    uint8_t *done_found = mx_jit_label_jmp(a);
    mx_x64_patch(same_hash, a->p);
    mx_x64_push(a, MX_X64_RAX);
    mx_x64_push(a, MX_X64_RCX);
    mx_x64_push(a, MX_X64_RSI);
    mx_x64_push(a, MX_X64_RDI);
    mx_x64_push(a, MX_X64_R11);
    mx_x64_load(a, MX_X64_RSI, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key));
    mx_x64_test8_mi(a, MX_X64_RSI, (int32_t)layout->str_rope.off, layout->str_rope.mask);
    uint8_t *unknown = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load32(a, MX_X64_RCX, MX_X64_RSI, (int32_t)offsetof(mx_str_t, len));
    mx_x64_cmp32_rm(a, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_str_t, len));
    uint8_t *differ = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load(a, MX_X64_RSI, MX_X64_RSI, (int32_t)offsetof(mx_str_t, buf));
    mx_x64_load(a, MX_X64_RDI, MX_X64_RDX, (int32_t)offsetof(mx_str_t, buf));
    uint8_t *bytes = a->p;
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *equal = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_movzx8(a, MX_X64_RAX, MX_X64_RSI, 0);
    mx_x64_movzx8(a, MX_X64_R11, MX_X64_RDI, 0);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_R11);
    uint8_t *mismatch = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSI, 1);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RDI, 1);
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RCX, 1);
    mx_x64_jmp(a, bytes);
    mx_x64_patch(equal, a->p);
    mx_x64_pop(a, MX_X64_R11);
    mx_x64_pop(a, MX_X64_RDI);
    mx_x64_pop(a, MX_X64_RSI);
    mx_x64_pop(a, MX_X64_RCX);
    mx_x64_pop(a, MX_X64_RAX);
    mx_x64_mov32_rr(a, MX_X64_RAX, MX_X64_R8);
    mx_x64_and32_ri(a, MX_X64_RAX, MX_VM_STR_CACHE - 1);
    mx_x64_mov32_rr(a, MX_X64_RCX, MX_X64_R8);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RCX, MX_STR_CACHE_SHIFT - 32);
    mx_x64_alu_ri(a, MX_X64_ALU_OR, MX_X64_RCX, 1);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RCX, MX_STR_CACHE_SHIFT);
    mx_x64_alu_rm(a, MX_X64_ALU_OR, MX_X64_RCX, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key));
    mx_x64_store_x(a, MX_X64_R12, MX_X64_RAX, (int32_t)offsetof(mx_t, str_cache), MX_X64_RCX);
    mx_x64_jmp(a, hit);
    mx_x64_patch(differ, a->p);
    mx_x64_patch(mismatch, a->p);
    mx_x64_pop(a, MX_X64_R11);
    mx_x64_pop(a, MX_X64_RDI);
    mx_x64_pop(a, MX_X64_RSI);
    mx_x64_pop(a, MX_X64_RCX);
    mx_x64_pop(a, MX_X64_RAX);
    mx_x64_jmp(a, next);
    mx_x64_patch(unknown, a->p);
    mx_x64_pop(a, MX_X64_R11);
    mx_x64_pop(a, MX_X64_RDI);
    mx_x64_pop(a, MX_X64_RSI);
    mx_x64_pop(a, MX_X64_RCX);
    mx_x64_pop(a, MX_X64_RAX);
    mx_x64_patch(rope, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 2);
    uint8_t *done_unknown = mx_jit_label_jmp(a);
    mx_x64_patch(no_hash, a->p);
    mx_x64_load(a, MX_X64_R9, MX_X64_RDX, (int32_t)offsetof(mx_str_t, buf));
    mx_x64_load32(a, MX_X64_R10, MX_X64_RDX, (int32_t)offsetof(mx_str_t, len));
    mx_x64_cmp32_ri(a, MX_X64_R10, MX_STR_CACHE_MAX);
    uint8_t *is_long = mx_jit_label(a, MX_X64_CC_A);
    mx_jit_hash_short(a);
    uint8_t *mixed = mx_jit_label_jmp(a);
    mx_x64_patch(is_long, a->p);
    mx_x64_mov_ri(a, MX_X64_R8, MX_VM_FNV_OFFSET);
    uint8_t *fnv = a->p;
    mx_x64_test_rr(a, MX_X64_R10, MX_X64_R10);
    uint8_t *fnv_done = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_movzx8(a, MX_X64_RCX, MX_X64_R9, 0);
    mx_x64_alu_rr(a, MX_X64_ALU_XOR, MX_X64_R8, MX_X64_RCX);
    mx_x64_imul_rri(a, MX_X64_R8, MX_X64_R8, MX_VM_FNV_PRIME);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R9, 1);
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_R10, 1);
    mx_x64_jmp(a, fnv);
    mx_x64_patch(fnv_done, a->p);
    mx_x64_patch(mixed, a->p);
    mx_x64_mov32_rr(a, MX_X64_R8, MX_X64_R8);
    mx_x64_test_rr(a, MX_X64_R8, MX_X64_R8);
    uint8_t *nonzero = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_mov_ri(a, MX_X64_R8, 1);
    mx_x64_patch(nonzero, a->p);
    mx_x64_store32(a, MX_X64_RDX, (int32_t)offsetof(mx_str_t, hash), MX_X64_R8);
    mx_x64_store32(a, MX_X64_RDX, (int32_t)offsetof(mx_str_t, look), MX_X64_R8);
    mx_x64_jmp(a, hashed);
    mx_x64_patch(done_unknown, a->p);
    mx_x64_patch(done_absent, a->p);
    mx_x64_patch(done_found, a->p);
    mx_x64_ret(a);
}

void mx_jit_stub_probe_num(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t slot, mx_kind_t kind) {
    const mx_jit_layout_t *layout = &jit->layout;
    int32_t key_kind_at = (int32_t)offsetof(mx_table_entry_t, key_kind);
    jit->slots[slot] = a->p;
    mx_x64_push(a, MX_X64_R8);
    mx_x64_push(a, MX_X64_R9);
    mx_x64_push(a, MX_X64_R10);
    mx_x64_mov_rr(a, MX_X64_R8, MX_X64_RDX);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RDX);
    if (kind == MX_KIND_FLOAT) {
        mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RCX, 32);
        mx_x64_alu_rr(a, MX_X64_ALU_XOR, MX_X64_RCX, MX_X64_R8);
    }
    mx_x64_mov_ri(a, MX_X64_RDX, MX_VM_HASH_MULT);
    mx_x64_imul_rr(a, MX_X64_RDX, MX_X64_RCX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RDX, 32);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R9, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R9);
    mx_x64_lea32(a, MX_X64_R9, MX_X64_R9, -1);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *empty = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_RDX, MX_X64_R9);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RDX);
    uint8_t *loop = a->p;
    mx_x64_lea_x2(a, MX_X64_R10, MX_X64_RCX, MX_X64_RCX, 0);
    mx_x64_lea_x(a, MX_X64_R10, MX_X64_RAX, MX_X64_R10, 0);
    mx_x64_cmp16_mi(a, MX_X64_R10, key_kind_at, kind);
    uint8_t *other_kind = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp_mr(a, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_R8);
    uint8_t *found = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *next = a->p;
    mx_x64_lea32(a, MX_X64_RCX, MX_X64_RCX, 1);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_RCX, MX_X64_R9);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RCX, MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_NE, loop);
    uint8_t *wrapped = mx_jit_label_jmp(a);
    mx_x64_patch(other_kind, a->p);
    mx_x64_cmp16_mi(a, MX_X64_R10, key_kind_at, MX_KIND_NIL);
    mx_x64_jcc(a, MX_X64_CC_NE, next);
    mx_x64_patch(wrapped, a->p);
    mx_x64_patch(empty, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    uint8_t *done = mx_jit_label_jmp(a);
    mx_x64_patch(found, a->p);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    mx_x64_patch(done, a->p);
    mx_x64_pop(a, MX_X64_R10);
    mx_x64_pop(a, MX_X64_R9);
    mx_x64_pop(a, MX_X64_R8);
    mx_x64_ret(a);
}

void mx_jit_copy_bytes(mx_x64_t *a) {
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_RCX, 8);
    uint8_t *small = mx_jit_label(a, MX_X64_CC_B);
    uint8_t *wide = a->p;
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_RCX, 8);
    uint8_t *last = mx_jit_label(a, MX_X64_CC_BE);
    mx_x64_load(a, MX_X64_R11, MX_X64_RSI, 0);
    mx_x64_store(a, MX_X64_R10, 0, MX_X64_R11);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSI, 8);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R10, 8);
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RCX, 8);
    mx_x64_jmp(a, wide);
    mx_x64_patch(last, a->p);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RSI, MX_X64_RCX);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_R10, MX_X64_RCX);
    mx_x64_load(a, MX_X64_R11, MX_X64_RSI, -8);
    mx_x64_store(a, MX_X64_R10, -8, MX_X64_R11);
    uint8_t *done_wide = mx_jit_label_jmp(a);
    mx_x64_patch(small, a->p);
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_RCX, 4);
    uint8_t *tiny = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_load32(a, MX_X64_R11, MX_X64_RSI, 0);
    mx_x64_store32(a, MX_X64_R10, 0, MX_X64_R11);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RSI, MX_X64_RCX);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_R10, MX_X64_RCX);
    mx_x64_load32(a, MX_X64_R11, MX_X64_RSI, -4);
    mx_x64_store32(a, MX_X64_R10, -4, MX_X64_R11);
    uint8_t *done_four = mx_jit_label_jmp(a);
    mx_x64_patch(tiny, a->p);
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *empty = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_movzx8(a, MX_X64_R11, MX_X64_RSI, 0);
    mx_x64_store8(a, MX_X64_R10, 0, MX_X64_R11);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RSI, MX_X64_RCX);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_R10, MX_X64_RCX);
    mx_x64_movzx8(a, MX_X64_R11, MX_X64_RSI, -1);
    mx_x64_store8(a, MX_X64_R10, -1, MX_X64_R11);
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_RCX, 3);
    uint8_t *not_three = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_movzx8(a, MX_X64_R11, MX_X64_RSI, -2);
    mx_x64_store8(a, MX_X64_R10, -2, MX_X64_R11);
    mx_x64_patch(not_three, a->p);
    mx_x64_patch(empty, a->p);
    mx_x64_patch(done_four, a->p);
    mx_x64_patch(done_wide, a->p);
}

_Static_assert(offsetof(mx_str_t, buf) % 8 == 0 && offsetof(mx_str_t, buf) == offsetof(mx_str_t, len) + 4 && offsetof(mx_str_t, hash) == offsetof(mx_str_t, buf) + 8, "string header words");
_Static_assert(((MX_STR_TAIL_HEADER + 1 + 7) & ~(size_t)7) >= ((MX_STR_TAIL_HEADER + 7) & ~(size_t)7), "string image fits the smallest tail string");
_Static_assert(sizeof(mx_rep_cache_t) == 3 * sizeof(uint64_t), "rep cache entry is three words");

void mx_jit_str_image(mx_x64_t *a, const mx_str_t *image) {
    const uint8_t *bytes = (const uint8_t *)image;
    for (size_t at = 0; at < MX_STR_TAIL_HEADER; at += 8) {
        bool is_stored = at == offsetof(mx_str_t, buf);
        uint64_t word = 0;
        for (size_t b = 0; b < 8; b++) {
            word |= (uint64_t)bytes[at + b] << (8 * b);
        }
        if (!is_stored && mx_jit_fits32(word)) {
            mx_x64_store_i32(a, MX_X64_RDX, (int32_t)at, (int32_t)word);
        } else if (!is_stored) {
            mx_x64_mov_ri(a, MX_X64_RCX, word);
            mx_x64_store(a, MX_X64_RDX, (int32_t)at, MX_X64_RCX);
        }
    }
}

void mx_jit_stub_strcat(mx_jit_t *jit, mx_x64_t *a) {
    int32_t len_at = (int32_t)offsetof(mx_str_t, len);
    int32_t buf_at = (int32_t)offsetof(mx_str_t, buf);
    int32_t head = (int32_t)MX_STR_TAIL_HEADER;
    mx_str_t tail = {
        .head.kind = MX_KIND_STRING,
        .is_gc = true,
        .is_tail = true,
    };
    uint8_t *fail = a->p;
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_ret(a);
    jit->slots[MX_JIT_SLOT_STRCAT] = a->p;
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RAX);
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_RDX);
    mx_x64_load32(a, MX_X64_R8, MX_X64_RSI, len_at);
    mx_x64_load32(a, MX_X64_RCX, MX_X64_RDI, len_at);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_R8, MX_X64_RCX);
    mx_x64_lea(a, MX_X64_R11, MX_X64_R8, head + 1 + 7);
    mx_x64_alu_ri(a, MX_X64_ALU_AND, MX_X64_R11, -8);
    mx_x64_mov_ri(a, MX_X64_RCX, offsetof(mx_str_t, small));
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R11, MX_X64_RCX);
    mx_x64_cmov(a, MX_X64_CC_B, MX_X64_R11, MX_X64_RCX);
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_R11, MX_GC_LINE_SIZE);
    mx_x64_jcc(a, MX_X64_CC_A, fail);
    mx_jit_bump_by(a, MX_X64_R11, fail);
    mx_jit_str_image(a, &tail);
    mx_x64_store32(a, MX_X64_RDX, len_at, MX_X64_R8);
    mx_x64_lea(a, MX_X64_R10, MX_X64_RDX, head);
    mx_x64_store(a, MX_X64_RDX, buf_at, MX_X64_R10);
    mx_x64_load32(a, MX_X64_RCX, MX_X64_RSI, len_at);
    mx_x64_load(a, MX_X64_RSI, MX_X64_RSI, buf_at);
    mx_jit_copy_bytes(a);
    mx_x64_load32(a, MX_X64_RCX, MX_X64_RDI, len_at);
    mx_x64_load(a, MX_X64_RSI, MX_X64_RDI, buf_at);
    mx_jit_copy_bytes(a);
    mx_x64_mov_ri(a, MX_X64_R11, 0);
    mx_x64_store8(a, MX_X64_R10, 0, MX_X64_R11);
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_RDX);
    mx_x64_ret(a);
}

void mx_jit_bump_by(mx_x64_t *a, mx_x64_reg_t bytes, uint8_t *fail) {
    int32_t gc_at = (int32_t)offsetof(mx_gc_t, small);
    int32_t cycle_at = (int32_t)offsetof(mx_gc_t, cycle);
    mx_x64_load(a, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, gc));
    mx_x64_load(a, MX_X64_RDX, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, cursor));
    mx_x64_test_rr(a, MX_X64_RDX, MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_E, fail);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, limit));
    mx_x64_alu_rr(a, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RDX);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RCX, bytes);
    mx_x64_jcc(a, MX_X64_CC_B, fail);
    mx_x64_lea_x1(a, MX_X64_RCX, MX_X64_RDX, bytes, 0);
    mx_x64_store(a, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, cursor), MX_X64_RCX);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, cycle_at + (int32_t)offsetof(mx_gc_cycle_t, bytes_since_gc));
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_RCX, bytes);
    mx_x64_store(a, MX_X64_RAX, cycle_at + (int32_t)offsetof(mx_gc_cycle_t, bytes_since_gc), MX_X64_RCX);
    mx_x64_cmp_mr(a, MX_X64_RAX, cycle_at + (int32_t)offsetof(mx_gc_cycle_t, threshold), MX_X64_RCX);
    uint8_t *not_due = mx_jit_label(a, MX_X64_CC_A);
    mx_x64_alu8_mi(a, MX_X64_ALU_OR, MX_X64_R12, (int32_t)offsetof(mx_t, is_gc_pending), 1);
    mx_x64_alu8_mi(a, MX_X64_ALU_OR, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 1);
    mx_x64_patch(not_due, a->p);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, block));
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_RDX);
    mx_x64_alu_rr(a, MX_X64_ALU_SUB, MX_X64_RAX, MX_X64_RCX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RAX, 3);
    mx_x64_bts_mr(a, MX_X64_RCX, (int32_t)offsetof(mx_gc_block_t, starts), MX_X64_RAX);
}

uint64_t mx_jit_table_word(const mx_obj_table_t *tbl) {
    uint64_t word;
    memcpy(&word, tbl, sizeof(word));
    return word;
}

_Static_assert(offsetof(mx_obj_table_t, entries) == sizeof(uint64_t) && offsetof(mx_obj_table_t, array_cap) == offsetof(mx_obj_table_t, array_len) + sizeof(uint32_t), "pack words");
_Static_assert(offsetof(mx_table_entry_t, val_kind) == offsetof(mx_table_entry_t, key_kind) + 2 && offsetof(mx_table_entry_t, hash) == offsetof(mx_table_entry_t, key_kind) + 4 && MX_TABLE_HASH_MIN_CAP == 2, "pack entry words");

void mx_jit_stub_pack(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t slot, bool has_n) {
    int32_t head = (int32_t)MX_TABLE_SHORT_SIZE;
    int32_t entry = (int32_t)sizeof(mx_table_entry_t);
    int32_t kind_at = (int32_t)offsetof(mx_table_entry_t, key_kind);
    int32_t nkey_at = (int32_t)(offsetof(mx_t, char_strs) + (size_t)'n' * sizeof(mx_obj_t));
    mx_obj_table_t image = {
        .head = { .is_container = true },
        .has_entries = has_n,
        .hcap = has_n,
        .akind = MX_KIND_MIXED,
    };
    uint64_t word = mx_jit_table_word(&image);
    image.icap = 1;
    uint8_t shift = (uint8_t)__builtin_ctzll(mx_jit_table_word(&image) ^ word);
    uint8_t *fail = a->p;
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_ret(a);
    jit->slots[slot] = a->p;
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_RDI, (int32_t)mx_table_pack_max(has_n));
    mx_x64_jcc(a, MX_X64_CC_A, fail);
    if (has_n) {
        mx_x64_cmp16_mi(a, MX_X64_R12, nkey_at + (int32_t)offsetof(mx_obj_t, kind), MX_KIND_NIL);
        mx_x64_jcc(a, MX_X64_CC_E, fail);
        mx_x64_load(a, MX_X64_R10, MX_X64_R12, nkey_at + (int32_t)offsetof(mx_obj_t, val));
        mx_x64_load32(a, MX_X64_R11, MX_X64_R10, (int32_t)offsetof(mx_str_t, hash));
        mx_x64_test_rr(a, MX_X64_R11, MX_X64_R11);
        mx_x64_jcc(a, MX_X64_CC_E, fail);
    }
    mx_x64_mov_rr(a, MX_X64_R8, MX_X64_RDI);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_R8, 4);
    mx_x64_lea(a, MX_X64_R9, MX_X64_R8, (int32_t)mx_table_pack_bytes(0, has_n));
    mx_jit_bump_by(a, MX_X64_R9, fail);
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_RDI);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RAX, shift);
    mx_x64_mov_ri(a, MX_X64_RCX, word);
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RAX, MX_X64_RCX);
    mx_x64_movzx16(a, MX_X64_RCX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, table)));
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RAX, MX_X64_RCX);
    mx_x64_store(a, MX_X64_RDX, 0, MX_X64_RAX);
    mx_x64_lea(a, MX_X64_R9, MX_X64_RDX, head);
    mx_x64_store(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, slots), MX_X64_R9);
    mx_x64_store32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, array_len), MX_X64_RDI);
    mx_x64_store32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, array_cap), MX_X64_RDI);
    mx_x64_store32_i(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, used), has_n);
    mx_x64_store_i32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    mx_x64_store_i32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, names), 0);
    mx_x64_store_i32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, hidden), 0);
    if (has_n) {
        mx_x64_lea_x1(a, MX_X64_RCX, MX_X64_RDX, MX_X64_R8, head);
        mx_x64_store(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, entries), MX_X64_RCX);
        mx_x64_store_i32(a, MX_X64_RCX, kind_at, 0);
        mx_x64_store_i32(a, MX_X64_RCX, entry + kind_at, 0);
        mx_x64_mov_ri(a, MX_X64_RAX, 0);
        mx_x64_bts_rr(a, MX_X64_RAX, MX_X64_R11);
        mx_x64_store(a, MX_X64_RDX,(int32_t)offsetof(mx_obj_table_t, names), MX_X64_RAX);
        mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_R11);
        mx_x64_and32_ri(a, MX_X64_RAX, 1);
        mx_x64_lea_x2(a, MX_X64_RAX, MX_X64_RAX, MX_X64_RAX, 0);
        mx_x64_lea_x(a, MX_X64_RCX, MX_X64_RCX, MX_X64_RAX, 0);
        mx_x64_store(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_R10);
        mx_x64_store(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val), MX_X64_RDI);
        mx_x64_store32_i(a, MX_X64_RCX, kind_at, (int32_t)(((uint32_t)MX_KIND_INT << 16) | MX_KIND_STRING));
        mx_x64_store32(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, hash), MX_X64_R11);
    } else {
        mx_x64_store_i32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, entries), 0);
    }
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RDI);
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *empty = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *loop = a->p;
    mx_x64_movzx16(a, MX_X64_RAX, MX_X64_RSI, 0);
    mx_x64_store(a, MX_X64_R9, 0, MX_X64_RAX);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RSI, 8);
    mx_x64_store(a, MX_X64_R9, 8, MX_X64_RAX);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSI, (int32_t)sizeof(mx_obj_t));
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R9, (int32_t)sizeof(mx_obj_t));
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RCX, 1);
    mx_x64_jcc(a, MX_X64_CC_NE, loop);
    uint8_t *border = a->p;
    mx_x64_cmp16_mi(a, MX_X64_R9, (int32_t)offsetof(mx_obj_t, kind) - (int32_t)sizeof(mx_obj_t), MX_KIND_NIL);
    uint8_t *found = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_R9, (int32_t)sizeof(mx_obj_t));
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RDI, 1);
    mx_x64_jcc(a, MX_X64_CC_NE, border);
    mx_x64_patch(empty, a->p);
    mx_x64_patch(found, a->p);
    mx_x64_store32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, len), MX_X64_RDI);
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_RDX);
    mx_x64_ret(a);
}

void mx_jit_bump(mx_x64_t *a, mx_x64_t *cold, int32_t bytes, uint8_t *fail) {
    int32_t gc_at = (int32_t)offsetof(mx_gc_t, small);
    int32_t cycle_at = (int32_t)offsetof(mx_gc_t, cycle);
    mx_x64_load(a, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, gc));
    mx_x64_load(a, MX_X64_RDX, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, cursor));
    mx_x64_test_rr(a, MX_X64_RDX, MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_E, fail);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, limit));
    mx_x64_alu_rr(a, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RDX);
    mx_x64_alu_ri(a, MX_X64_ALU_CMP, MX_X64_RCX, bytes);
    mx_x64_jcc(a, MX_X64_CC_B, fail);
    mx_x64_lea(a, MX_X64_RCX, MX_X64_RDX, bytes);
    mx_x64_store(a, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, cursor), MX_X64_RCX);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, cycle_at + (int32_t)offsetof(mx_gc_cycle_t, bytes_since_gc));
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RCX, bytes);
    mx_x64_store(a, MX_X64_RAX, cycle_at + (int32_t)offsetof(mx_gc_cycle_t, bytes_since_gc), MX_X64_RCX);
    mx_x64_cmp_mr(a, MX_X64_RAX, cycle_at + (int32_t)offsetof(mx_gc_cycle_t, threshold), MX_X64_RCX);
    uint8_t *due = mx_jit_label(a, MX_X64_CC_BE);
    uint8_t *counted = a->p;
    mx_x64_patch(due, cold->p);
    mx_x64_alu8_mi(cold, MX_X64_ALU_OR, MX_X64_R12, (int32_t)offsetof(mx_t, is_gc_pending), 1);
    mx_x64_alu8_mi(cold, MX_X64_ALU_OR, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 1);
    mx_x64_jmp(cold, counted);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, gc_at + (int32_t)offsetof(mx_gc_bump_t, block));
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_RDX);
    mx_x64_alu_rr(a, MX_X64_ALU_SUB, MX_X64_RAX, MX_X64_RCX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RAX, 3);
    mx_x64_bts_mr(a, MX_X64_RCX, (int32_t)offsetof(mx_gc_block_t, starts), MX_X64_RAX);
}

_Static_assert(offsetof(mx_obj_upval_t, at) == sizeof(mx_obj_head_t) && sizeof(mx_obj_upval_t) == 56, "upvalue words");

void mx_jit_stub_upval(mx_jit_t *jit, mx_x64_t *a) {
    int32_t at_at = (int32_t)offsetof(mx_obj_upval_t, at);
    int32_t next_at = (int32_t)offsetof(mx_obj_upval_t, next);
    uint8_t *slow = a->p;
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RSP, 8);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RDI);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_RSI);
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_R14);
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_UPVAL]);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, 8);
    mx_x64_ret(a);
    mx_x64_t cold = { .p = a->p };
    a->p += 32;
    jit->slots[MX_JIT_SLOT_T_UPVAL] = a->p;
    mx_x64_lea(a, MX_X64_R8, MX_X64_R14, (int32_t)offsetof(mx_thread_t, open));
    uint8_t *loop = a->p;
    mx_x64_load(a, MX_X64_RAX, MX_X64_R8, 0);
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *last = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_rm(a, MX_X64_RSI, MX_X64_RAX, at_at);
    uint8_t *above = mx_jit_label(a, MX_X64_CC_A);
    uint8_t *below = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_ret(a);
    mx_x64_patch(below, a->p);
    mx_x64_lea(a, MX_X64_R8, MX_X64_RAX, next_at);
    mx_x64_jmp(a, loop);
    mx_x64_patch(last, a->p);
    mx_x64_patch(above, a->p);
    mx_x64_mov_rr(a, MX_X64_R9, MX_X64_RAX);
    mx_jit_bump(a, &cold, sizeof(mx_obj_upval_t), slow);
    mx_x64_movzx16(a, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, upval)));
    mx_x64_store32(a, MX_X64_RDX, 0, MX_X64_RAX);
    mx_x64_store32(a, MX_X64_RDX, at_at, MX_X64_RSI);
    mx_x64_store(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_upval_t, thread), MX_X64_R14);
    mx_x64_store(a, MX_X64_RDX, next_at, MX_X64_R9);
    mx_x64_load(a, MX_X64_RAX, MX_X64_R14, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_RAX, MX_X64_RSI, 0);
    mx_x64_store(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_upval_t, val_ptr), MX_X64_RCX);
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_RAX, MX_X64_RDI, 0);
    mx_x64_store(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_upval_t, kind_ptr), MX_X64_RCX);
    mx_x64_store_i32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_upval_t, kind), 0);
    mx_x64_store_i32(a, MX_X64_RDX, (int32_t)offsetof(mx_obj_upval_t, val), 0);
    mx_x64_store(a, MX_X64_R8, 0, MX_X64_RDX);
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_RDX);
    mx_x64_ret(a);
}

void mx_jit_stub_close(mx_jit_t *jit, mx_x64_t *a) {
    const mx_jit_bit_t *barrier = &jit->layout.head_barrier;
    int32_t open_at = (int32_t)offsetof(mx_thread_t, open);
    int32_t next_at = (int32_t)offsetof(mx_obj_upval_t, next);
    int32_t kind_at = (int32_t)offsetof(mx_obj_upval_t, kind_ptr);
    int32_t val_at = (int32_t)offsetof(mx_obj_upval_t, val_ptr);
    uint8_t *slow = a->p;
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RSP, 8);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_RSI);
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RDI);
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_CLOSE]);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, 8);
    mx_x64_ret(a);
    jit->slots[MX_JIT_SLOT_T_CLOSE] = a->p;
    uint8_t *loop = a->p;
    mx_x64_load(a, MX_X64_RAX, MX_X64_RDI, open_at);
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *none = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_rm(a, MX_X64_RSI, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, at));
    uint8_t *outer = mx_jit_label(a, MX_X64_CC_A);
    mx_x64_test8_mi(a, MX_X64_RAX, (int32_t)barrier->off, barrier->mask);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, next_at);
    mx_x64_store(a, MX_X64_RDI, open_at, MX_X64_RCX);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, kind_at);
    mx_x64_movzx16(a, MX_X64_RCX, MX_X64_RCX, 0);
    mx_x64_store(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind), MX_X64_RCX);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, val_at);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RCX, 0);
    mx_x64_store(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, val), MX_X64_RCX);
    mx_x64_lea(a, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind));
    mx_x64_store(a, MX_X64_RAX, kind_at, MX_X64_RCX);
    mx_x64_lea(a, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, val));
    mx_x64_store(a, MX_X64_RAX, val_at, MX_X64_RCX);
    mx_x64_store_i32(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, thread), 0);
    mx_x64_store_i32(a, MX_X64_RAX, next_at, 0);
    mx_x64_jmp(a, loop);
    mx_x64_patch(none, a->p);
    mx_x64_patch(outer, a->p);
    mx_x64_ret(a);
}

void mx_jit_stub_leave(mx_x64_t *a) {
    mx_x64_store(a, MX_X64_R12, (int32_t)offsetof(mx_t, jit.rb), MX_X64_RCX);
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_R8);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_RBX);
    mx_jit_epilogue(a);
}

void mx_jit_stub_frame(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call, mx_x64_reg_t second) {
    jit->slots[tramp] = a->p;
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_rr(a, MX_X64_RSI, second);
    mx_x64_push(a, MX_X64_RDX);
    mx_x64_push(a, MX_X64_RCX);
    mx_x64_call_rip(a, &jit->slots[call]);
    mx_x64_pop(a, MX_X64_RCX);
    mx_x64_pop(a, MX_X64_R8);
    mx_x64_mov_rr(a, MX_X64_RBX, MX_X64_RDX);
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *exit = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_patch(exit, a->p);
    mx_jit_stub_leave(a);
}

void mx_jit_stub_code(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call, bool has_base, bool is_meta_after) {
    jit->slots[tramp] = a->p;
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RBX);
    mx_x64_push(a, MX_X64_RDX);
    mx_x64_push(a, MX_X64_R8);
    mx_x64_call_rip(a, &jit->slots[call]);
    mx_x64_pop(a, MX_X64_RCX);
    mx_x64_pop(a, MX_X64_R8);
    if (has_base) {
        mx_x64_mov_rr(a, MX_X64_RBX, MX_X64_RDX);
    }
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *exit = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_patch(exit, a->p);
    if (is_meta_after) {
        mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_R8);
        mx_x64_mov_ri(a, MX_X64_RAX, (uint64_t)(uintptr_t)&jit->slots[MX_JIT_SLOT_T_META]);
        mx_x64_jmp_m(a, MX_X64_RAX, 0);
    } else {
        mx_jit_stub_leave(a);
    }
}

void mx_jit_stub_lookup_ref(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t slot) {
    const mx_jit_layout_t *layout = &jit->layout;
    jit->slots[slot] = a->p;
    mx_x64_mov_rr(a, MX_X64_R11, MX_X64_RAX);
    mx_x64_mov_rr(a, MX_X64_R8, MX_X64_RCX);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R9, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R9);
    mx_x64_lea32(a, MX_X64_R9, MX_X64_R9, -1);
    mx_x64_load(a, MX_X64_RAX, MX_X64_R11, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *empty = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_mov32_rr(a, MX_X64_RCX, MX_X64_RDX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RCX, MX_TABLE_HASH_PTR_SHIFT);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_RCX, MX_X64_R9);
    uint8_t *loop = a->p;
    mx_x64_lea_x2(a, MX_X64_R10, MX_X64_RCX, MX_X64_RCX, 0);
    mx_x64_lea_x(a, MX_X64_R10, MX_X64_RAX, MX_X64_R10, 0);
    mx_x64_movzx16(a, MX_X64_RSI, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key_kind));
    mx_x64_test_rr(a, MX_X64_RSI, MX_X64_RSI);
    uint8_t *hole = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RSI, MX_X64_R8);
    uint8_t *other_kind = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp_mr(a, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RDX);
    uint8_t *found = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_patch(other_kind, a->p);
    mx_x64_lea32(a, MX_X64_RCX, MX_X64_RCX, 1);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_RCX, MX_X64_R9);
    mx_x64_mov32_rr(a, MX_X64_R10, MX_X64_RDX);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_R10, MX_TABLE_HASH_PTR_SHIFT);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_R10, MX_X64_R9);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R10, MX_X64_RCX);
    mx_x64_jcc(a, MX_X64_CC_NE, loop);
    mx_x64_patch(hole, a->p);
    mx_x64_patch(empty, a->p);
    uint8_t *absent = a->p;
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_cmp_mi(a, MX_X64_R11, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    uint8_t *no_meta = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_mov_ri(a, MX_X64_RAX, 2);
    mx_x64_patch(no_meta, a->p);
    uint8_t *out = mx_jit_label_jmp(a);
    mx_x64_patch(found, a->p);
    if (slot == MX_JIT_SLOT_LOOKUP_REF) {
        mx_x64_cmp16_mi(a, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
        mx_x64_jcc(a, MX_X64_CC_E, absent);
    }
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    mx_x64_patch(out, a->p);
    mx_x64_ret(a);
}

int32_t mx_jit_kind_op_at(mx_kind_t kind, mx_op_t op) {
    return (int32_t)(kind * sizeof(mx_kind_info_t) + offsetof(mx_kind_info_t, ops) + op * sizeof(mx_obj_t) + offsetof(mx_obj_t, val));
}

int32_t mx_jit_op_at(const mx_t *vm, mx_op_t op) {
    return mx_jit_kind_op_at(vm->kinds.table, op);
}

mx_jit_near_t mx_jit_probe_near(const mx_jit_layout_t *layout, mx_x64_t *a) {
    int32_t key_kind_at = (int32_t)offsetof(mx_table_entry_t, key_kind);
    mx_jit_near_t near = {};
    mx_x64_load(a, MX_X64_R9, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_R9, MX_X64_R9);
    near.empty = mx_jit_label(a, MX_X64_CC_E);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R10, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R10);
    mx_x64_lea_x2(a, MX_X64_RCX, MX_X64_R10, MX_X64_R10, 0);
    mx_x64_lea32(a, MX_X64_R10, MX_X64_R10, -1);
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_R10, MX_X64_R8);
    mx_x64_lea_x2(a, MX_X64_R10, MX_X64_R10, MX_X64_R10, 0);
    mx_x64_lea_x(a, MX_X64_R10, MX_X64_R9, MX_X64_R10, 0);
    mx_x64_lea_x(a, MX_X64_R9, MX_X64_R9, MX_X64_RCX, 0);
    uint8_t *loop = a->p;
    mx_x64_cmp_mr(a, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RDX);
    near.found = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp16_mi(a, MX_X64_R10, key_kind_at, MX_KIND_NIL);
    near.hole = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_rm(a, MX_X64_R8, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, hash));
    near.same_hash = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R10, (int32_t)sizeof(mx_table_entry_t));
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R10, MX_X64_R9);
    mx_x64_jcc(a, MX_X64_CC_NE, loop);
    mx_x64_cmp32_ri(a, MX_X64_RCX, 3 * MX_TABLE_SNUG_CAP);
    near.full = mx_jit_label(a, MX_X64_CC_BE);
    mx_x64_load(a, MX_X64_R10, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_jmp(a, loop);
    return near;
}

uint8_t *mx_jit_try_look(const mx_jit_layout_t *layout, mx_x64_t *a) {
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R10, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R10);
    mx_x64_lea32(a, MX_X64_R10, MX_X64_R10, -1);
    mx_x64_load32(a, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_str_t, look));
    mx_x64_alu_rr(a, MX_X64_ALU_AND, MX_X64_R10, MX_X64_RCX);
    mx_x64_lea_x2(a, MX_X64_R10, MX_X64_R10, MX_X64_R10, 0);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_R10, 3);
    mx_x64_alu_rm(a, MX_X64_ALU_ADD, MX_X64_R10, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_cmp_mr(a, MX_X64_R10, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RDX);
    return mx_jit_label(a, MX_X64_CC_E);
}

void mx_jit_note_look(mx_x64_t *a) {
    _Static_assert(sizeof(mx_table_entry_t) == 3 * sizeof(uint64_t), "a slot is an offset in words divided by three");
    uint32_t third = UINT32_MAX / 3 * 2 + 1;
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    mx_x64_alu_rm(a, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, MX_X64_RCX, 3);
    mx_x64_imul_rri(a, MX_X64_RCX, MX_X64_RCX, (int32_t)third);
    mx_x64_store32(a, MX_X64_RDX, (int32_t)offsetof(mx_str_t, look), MX_X64_RCX);
}

void mx_jit_stub_lookup_near(mx_t *vm, mx_x64_t *a, mx_obj_t handler) {
    const mx_jit_layout_t *layout = &vm->jit.layout;
    int32_t kinds_at = (int32_t)offsetof(mx_table_entry_t, key_kind);
    int32_t val_kind_at = (int32_t)offsetof(mx_table_entry_t, val_kind);
    mx_x64_test8_mi(a, MX_X64_RDX, (int32_t)layout->str_rope.off, layout->str_rope.mask);
    uint8_t *rope = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load32(a, MX_X64_R8, MX_X64_RDX, (int32_t)offsetof(mx_str_t, hash));
    mx_x64_test_rr(a, MX_X64_R8, MX_X64_R8);
    uint8_t *no_hash = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_load(a, MX_X64_R9, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, names));
    mx_x64_bt_rr(a, MX_X64_R9, MX_X64_R8);
    uint8_t *clear = mx_jit_label(a, MX_X64_CC_AE);
    mx_jit_near_t own = mx_jit_probe_near(layout, a);
    mx_x64_patch(own.found, a->p);
    mx_x64_cmp16_mi(a, MX_X64_R10, kinds_at, MX_KIND_STRING);
    uint8_t *other_key = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp16_mi(a, MX_X64_R10, val_kind_at, MX_KIND_NIL);
    uint8_t *cleared = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *found = a->p;
    mx_jit_note_look(a);
    uint8_t *hit = a->p;
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    mx_x64_ret(a);
    mx_x64_patch(clear, a->p);
    mx_x64_patch(own.empty, a->p);
    mx_x64_patch(own.hole, a->p);
    mx_x64_patch(cleared, a->p);
    mx_x64_load(a, MX_X64_R10, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, meta));
    mx_x64_test_rr(a, MX_X64_R10, MX_X64_R10);
    uint8_t *no_meta = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_load(a, MX_X64_RCX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
    mx_x64_mov_ri(a, MX_X64_R9, handler.val.bits);
    mx_x64_cmp_mr(a, MX_X64_RCX, mx_jit_op_at(vm, MX_OP_GET), MX_X64_R9);
    uint8_t *changed = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_movq_xr(a, MX_JIT_XMM_SCRATCH, MX_X64_RAX);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_R10);
    mx_x64_mov_ri(a, MX_X64_R9, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R9);
    mx_x64_lea32(a, MX_X64_R9, MX_X64_R9, -1);
    mx_x64_and32_ri(a, MX_X64_R9, (int32_t)mx_str_content_hash(mx_obj_get_string(vm->meta_get.key)));
    mx_x64_load(a, MX_X64_RCX, MX_X64_R10, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *no_entries = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_lea_x2(a, MX_X64_R9, MX_X64_R9, MX_X64_R9, 0);
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_RCX, MX_X64_R9, 0);
    mx_x64_cmp32_mi(a, MX_X64_RCX, kinds_at, (int32_t)(((uint32_t)vm->kinds.table << 16) | MX_KIND_STRING));
    uint8_t *other_kinds = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load(a, MX_X64_R9, MX_X64_R12, (int32_t)(offsetof(mx_t, meta_get) + offsetof(mx_meta_std_t, key) + offsetof(mx_obj_t, val)));
    mx_x64_cmp_mr(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_R9);
    uint8_t *other_entry = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
    mx_x64_load(a, MX_X64_R9, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, names));
    mx_x64_bt_rr(a, MX_X64_R9, MX_X64_R8);
    uint8_t *up_bare = mx_jit_label(a, MX_X64_CC_AE);
    uint8_t *looked = mx_jit_try_look(layout, a);
    uint8_t *probe = mx_jit_label_jmp(a);
    mx_x64_patch(looked, a->p);
    mx_x64_cmp16_mi(a, MX_X64_R10, kinds_at, MX_KIND_STRING);
    uint8_t *look_other = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp16_mi(a, MX_X64_R10, val_kind_at, MX_KIND_NIL);
    mx_x64_jcc(a, MX_X64_CC_NE, hit);
    mx_x64_patch(probe, a->p);
    mx_x64_patch(look_other, a->p);
    mx_jit_near_t up = mx_jit_probe_near(layout, a);
    mx_x64_patch(up.found, a->p);
    mx_x64_cmp16_mi(a, MX_X64_R10, kinds_at, MX_KIND_STRING);
    uint8_t *up_other = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp16_mi(a, MX_X64_R10, val_kind_at, MX_KIND_NIL);
    mx_x64_jcc(a, MX_X64_CC_NE, found);
    mx_x64_patch(up_bare, a->p);
    mx_x64_patch(up.empty, a->p);
    mx_x64_patch(up.hole, a->p);
    mx_x64_cmp_mi(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    uint8_t *ended = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_patch(up.same_hash, a->p);
    mx_x64_patch(up.full, a->p);
    mx_x64_patch(up_other, a->p);
    mx_x64_patch(no_entries, a->p);
    mx_x64_patch(other_kinds, a->p);
    mx_x64_patch(other_entry, a->p);
    mx_x64_movq_rx(a, MX_X64_RAX, MX_JIT_XMM_SCRATCH);
    uint8_t *again = mx_jit_label_jmp(a);
    mx_x64_patch(no_meta, a->p);
    mx_x64_patch(ended, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_ret(a);
    mx_x64_patch(again, a->p);
    mx_x64_patch(rope, a->p);
    mx_x64_patch(no_hash, a->p);
    mx_x64_patch(other_key, a->p);
    mx_x64_patch(changed, a->p);
    mx_x64_patch(own.same_hash, a->p);
    mx_x64_patch(own.full, a->p);
}

void mx_jit_stub_lookup(mx_t *vm, mx_x64_t *a) {
    mx_jit_t *jit = &vm->jit;
    jit->slots[MX_JIT_SLOT_LOOKUP] = a->p;
    mx_obj_t std = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_GET];
    if (mx_obj_is_ffi(std) && mx_obj_get_ffi(std) == vm->meta_get.fn) {
        mx_jit_stub_lookup_near(vm, a, std);
    }
    mx_x64_push(a, MX_X64_RAX);
    mx_x64_push(a, MX_X64_RDX);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_PROBE]);
    mx_x64_pop(a, MX_X64_RDX);
    mx_x64_cmp32_ri(a, MX_X64_RAX, 0);
    uint8_t *absent = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
    uint8_t *unknown = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp16_mi(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
    uint8_t *cleared = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_patch(unknown, a->p);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, 8);
    mx_x64_ret(a);
    mx_x64_patch(absent, a->p);
    mx_x64_patch(cleared, a->p);
    mx_x64_pop(a, MX_X64_RAX);
    mx_x64_cmp_mi(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    uint8_t *no_meta = mx_jit_label(a, MX_X64_CC_E);
    mx_obj_t handler = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_GET];
    if (mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_get.fn) {
        int32_t ops_at = mx_jit_op_at(vm, MX_OP_GET);
        mx_x64_load(a, MX_X64_RCX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_push(a, MX_X64_RDX);
        mx_x64_mov_ri(a, MX_X64_RDX, handler.val.bits);
        mx_x64_cmp_mr(a, MX_X64_RCX, ops_at, MX_X64_RDX);
        mx_x64_pop(a, MX_X64_RDX);
        uint8_t *changed = mx_jit_label(a, MX_X64_CC_NE);
        mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_CHAIN]);
        mx_x64_ret(a);
        mx_x64_patch(changed, a->p);
    }
    mx_x64_mov_ri(a, MX_X64_RAX, 2);
    mx_x64_ret(a);
    mx_x64_patch(no_meta, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_ret(a);
}

void mx_jit_stub_ret_ways(mx_jit_t *jit, mx_x64_t *a) {
    jit->slots[MX_JIT_SLOT_RET_WAYS] = a->p;
    mx_x64_load(a, MX_X64_RCX, MX_X64_RDX, (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, more)));
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *none = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *hits[MX_RESUME_WAYS - 1];
    for (uint32_t i = 0; i < MX_RESUME_WAYS - 1; i++) {
        mx_x64_cmp_mr(a, MX_X64_RCX, (int32_t)(sizeof(mx_resume_way_t) * i + offsetof(mx_resume_way_t, key)), MX_X64_RAX);
        hits[i] = mx_jit_label(a, MX_X64_CC_E);
    }
    mx_x64_patch(none, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_ret(a);
    for (uint32_t i = 0; i < MX_RESUME_WAYS - 1; i++) {
        mx_x64_patch(hits[i], a->p);
        mx_x64_load(a, MX_X64_RAX, MX_X64_RCX, (int32_t)(sizeof(mx_resume_way_t) * i + offsetof(mx_resume_way_t, code)));
        mx_x64_ret(a);
    }
}

void mx_jit_stub_protect(mx_jit_t *jit, mx_x64_t *a) {
    const mx_jit_layout_t *layout = &jit->layout;
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    int32_t next = (int32_t)sizeof(mx_obj_t);
    int32_t rets = (int32_t)offsetof(mx_t, rets);
    int32_t key_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key));
    int32_t code_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, code));
    uint8_t *slow = a->p;
    mx_x64_ret(a);
    jit->slots[MX_JIT_SLOT_T_PROTECT] = a->p;
    mx_x64_test8_mi(a, MX_X64_R12, (int32_t)layout->vm_hooked.off, layout->vm_hooked.mask);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_load(a, MX_X64_RDX, MX_X64_RBX, -8);
    mx_x64_test_rr(a, MX_X64_RDX, MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_E, slow);
    mx_x64_cmp8_mi(a, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, kind), MX_RESUME_VALUES);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_test8_mi(a, MX_X64_RDX, (int32_t)layout->rec_cell_out.off, layout->rec_cell_out.mask);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_load32(a, MX_X64_RSI, MX_X64_RBX, -16);
    mx_x64_load(a, MX_X64_RDI, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_load(a, MX_X64_R8, MX_X64_RDI, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_lea_x(a, MX_X64_RSI, MX_X64_R8, MX_X64_RSI, 0);
    mx_x64_cmp32_mi(a, MX_X64_RSI, 4, MX_LINK_C);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_load32(a, MX_X64_R11, MX_X64_RSI, 0);
    mx_x64_lea_x(a, MX_X64_R11, MX_X64_R8, MX_X64_R11, 2 * (int32_t)sizeof(mx_val_t));
    mx_x64_load32(a, MX_X64_R9, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, want));
    mx_x64_cmp32_ri(a, MX_X64_R9, 2);
    uint8_t *is_two = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_ri(a, MX_X64_R9, 1);
    uint8_t *is_one = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_ri(a, MX_X64_R9, (int32_t)MX_IR_WANT_MULTI);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_mov_ri(a, MX_X64_RAX, 1 | MX_RUN_KEY_RESUMED);
    mx_x64_cmp_mr(a, MX_X64_RDX, key_at, MX_X64_RAX);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_cmp32_mi(a, MX_X64_R12, rets + (int32_t)offsetof(mx_rets_t, cap), 2);
    mx_x64_jcc(a, MX_X64_CC_B, slow);
    mx_x64_load(a, MX_X64_RCX, MX_X64_R12, rets + (int32_t)offsetof(mx_rets_t, vals));
    mx_x64_store_i32(a, MX_X64_RCX, kind_at, MX_KIND_BOOLEAN);
    mx_x64_store_i32(a, MX_X64_RCX, val_at, 1);
    mx_x64_store(a, MX_X64_RCX, next + kind_at, MX_X64_R14);
    mx_x64_store(a, MX_X64_RCX, next + val_at, MX_X64_R15);
    mx_x64_store32(a, MX_X64_R12, rets + (int32_t)offsetof(mx_rets_t, len), MX_X64_R13);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RDX, code_at);
    uint8_t *leave = a->p;
    mx_x64_alu32_mi8(a, MX_X64_ALU_SUB, MX_X64_RDI, (int32_t)offsetof(mx_thread_t, protects), 1);
    mx_x64_mov_rr(a, MX_X64_RBX, MX_X64_R11);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, 8);
    mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_patch(is_one, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, (UINT64_C(2) << 48) | MX_RUN_KEY_RESUMED | MX_KIND_BOOLEAN);
    uint8_t *look = mx_jit_label_jmp(a);
    mx_x64_patch(is_two, a->p);
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_R14);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RAX, 16);
    mx_x64_mov_ri(a, MX_X64_RCX, (UINT64_C(3) << 48) | MX_RUN_KEY_RESUMED | MX_KIND_BOOLEAN);
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RAX, MX_X64_RCX);
    mx_x64_patch(look, a->p);
    mx_x64_cmp_mr(a, MX_X64_RDX, key_at, MX_X64_RAX);
    uint8_t *first = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_RET_WAYS]);
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(a, MX_X64_CC_E, slow);
    uint8_t *have = mx_jit_label_jmp(a);
    mx_x64_patch(first, a->p);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RDX, code_at);
    mx_x64_patch(have, a->p);
    mx_x64_movzx16(a, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, out));
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_R11, MX_X64_RCX, 0);
    mx_x64_store_i32(a, MX_X64_RCX, 0, 1);
    mx_x64_cmp32_ri(a, MX_X64_R9, 1);
    mx_x64_jcc(a, MX_X64_CC_E, leave);
    mx_x64_store(a, MX_X64_RCX, (int32_t)sizeof(mx_val_t), MX_X64_R15);
    mx_x64_jmp(a, leave);
}

void mx_jit_stub_deliver(mx_jit_t *jit, mx_x64_t *a, uint32_t want) {
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    int32_t cache_at = (int32_t)offsetof(mx_resume_t, cache);
    jit->slots[MX_JIT_SLOT_DELIVER2 + want - 2] = a->p;
    mx_x64_cmp32_mi(a, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len)), (int32_t)want);
    uint8_t *few = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_movzx16(a, MX_X64_RAX, MX_X64_RSI, kind_at);
    for (uint32_t i = 1; i < want; i++) {
        mx_x64_movzx16(a, MX_X64_RCX, MX_X64_RSI, (int32_t)(i * sizeof(mx_obj_t)) + kind_at);
        mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_RCX, (uint8_t)(16 * i));
        mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RAX, MX_X64_RCX);
    }
    mx_x64_mov_ri(a, MX_X64_RCX, ((uint64_t)(want + 1) << 48) | MX_RUN_KEY_RESUMED);
    mx_x64_alu_rr(a, MX_X64_ALU_OR, MX_X64_RAX, MX_X64_RCX);
    mx_x64_cmp_mr(a, MX_X64_RDX, cache_at + (int32_t)offsetof(mx_resume_cache_t, key), MX_X64_RAX);
    uint8_t *first = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_RET_WAYS]);
    mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
    uint8_t *none = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *have = mx_jit_label_jmp(a);
    mx_x64_patch(first, a->p);
    mx_x64_load(a, MX_X64_RAX, MX_X64_RDX, cache_at + (int32_t)offsetof(mx_resume_cache_t, code));
    mx_x64_patch(have, a->p);
    mx_x64_movzx16(a, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, out));
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_RBX, MX_X64_RCX, 0);
    for (uint32_t i = 0; i < want; i++) {
        mx_x64_load(a, MX_X64_RDX, MX_X64_RSI, (int32_t)(i * sizeof(mx_obj_t)) + val_at);
        mx_x64_store(a, MX_X64_RCX, (int32_t)(i * sizeof(mx_val_t)), MX_X64_RDX);
    }
    mx_x64_ret(a);
    mx_x64_patch(few, a->p);
    mx_x64_patch(none, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    mx_x64_ret(a);
}

void mx_jit_stub_next(mx_jit_t *jit, mx_x64_t *a) {
    const mx_jit_layout_t *layout = &jit->layout;
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    jit->slots[MX_JIT_SLOT_NEXT] = a->p;
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *is_start = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_cmp32_ri(a, MX_X64_RCX, MX_KIND_INT);
    uint8_t *not_int = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_lea(a, MX_X64_R8, MX_X64_RDX, -1);
    mx_x64_load32(a, MX_X64_R9, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R8, MX_X64_R9);
    uint8_t *hint_int = mx_jit_label(a, MX_X64_CC_AE);
    mx_x64_mov_rr(a, MX_X64_R8, MX_X64_RDX);
    uint8_t *scan_mid = mx_jit_label_jmp(a);
    mx_x64_patch(is_start, a->p);
    mx_x64_mov_ri(a, MX_X64_R8, 0);
    mx_x64_load32(a, MX_X64_R9, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_patch(scan_mid, a->p);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, slots));
    mx_x64_movzx16(a, MX_X64_R11, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, akind));
    mx_x64_cmp32_ri(a, MX_X64_R11, MX_TABLE_HOLED);
    uint8_t *plain = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_cmp32_ri(a, MX_X64_R11, MX_TABLE_TRACK);
    uint8_t *mixed = mx_jit_label(a, MX_X64_CC_AE);
    mx_x64_and32_ri(a, MX_X64_R11, MX_TABLE_HOLED - 1);
    mx_x64_test_rr(a, MX_X64_R8, MX_X64_R8);
    uint8_t *past = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_mov_ri(a, MX_X64_R8, 1);
    mx_x64_patch(plain, a->p);
    mx_x64_patch(mixed, a->p);
    mx_x64_patch(past, a->p);
    uint8_t *array_loop = a->p;
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R8, MX_X64_R9);
    uint8_t *array_done = mx_jit_label(a, MX_X64_CC_AE);
    mx_x64_cmp32_ri(a, MX_X64_R11, MX_TABLE_TRACK);
    uint8_t *typed = mx_jit_label(a, MX_X64_CC_B);
    mx_x64_mov_rr(a, MX_X64_R10, MX_X64_R8);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHL, MX_X64_R10, 4);
    mx_x64_alu_rr(a, MX_X64_ALU_ADD, MX_X64_R10, MX_X64_RCX);
    mx_x64_lea(a, MX_X64_R8, MX_X64_R8, 1);
    mx_x64_movzx16(a, MX_X64_RDX, MX_X64_R10, kind_at);
    mx_x64_test_rr(a, MX_X64_RDX, MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_E, array_loop);
    mx_x64_lea(a, MX_X64_R10, MX_X64_R10, val_at);
    uint8_t *found = mx_jit_label_jmp(a);
    mx_x64_patch(typed, a->p);
    mx_x64_lea_x(a, MX_X64_R10, MX_X64_RCX, MX_X64_R8, 0);
    mx_x64_lea(a, MX_X64_R8, MX_X64_R8, 1);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_R11);
    mx_x64_patch(found, a->p);
    mx_x64_store16_i(a, MX_X64_RSI, kind_at, MX_KIND_INT);
    mx_x64_store(a, MX_X64_RSI, val_at, MX_X64_R8);
    mx_x64_store(a, MX_X64_RSI, (int32_t)sizeof(mx_obj_t) + kind_at, MX_X64_RDX);
    mx_x64_load(a, MX_X64_RDX, MX_X64_R10, 0);
    mx_x64_store(a, MX_X64_RSI, (int32_t)sizeof(mx_obj_t) + val_at, MX_X64_RDX);
    uint8_t *done_array = mx_jit_label_jmp(a);
    mx_x64_patch(array_done, a->p);
    mx_x64_mov_ri(a, MX_X64_R8, 0);
    uint8_t *scan_hash = mx_jit_label_jmp(a);
    mx_x64_patch(hint_int, a->p);
    mx_x64_patch(not_int, a->p);
    mx_x64_load32(a, MX_X64_R8, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, hint));
    mx_x64_test_rr(a, MX_X64_R8, MX_X64_R8);
    uint8_t *no_hint = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_load(a, MX_X64_R10, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_R10, MX_X64_R10);
    uint8_t *no_entries = mx_jit_label(a, MX_X64_CC_E);
    int32_t entry_size = (int32_t)sizeof(mx_table_entry_t);
    _Static_assert(sizeof(mx_table_entry_t) == 24, "next walks entries three words at a time");
    mx_x64_mov_rr(a, MX_X64_R9, MX_X64_RCX);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R11, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R11);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R8, MX_X64_R11);
    uint8_t *big_hint = mx_jit_label(a, MX_X64_CC_A);
    mx_x64_lea_x2(a, MX_X64_RCX, MX_X64_R8, MX_X64_R8, 0);
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_R10, MX_X64_RCX, 0);
    mx_x64_cmp_mr(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key) - entry_size, MX_X64_RDX);
    uint8_t *other_key = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_movzx16(a, MX_X64_RDX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind) - entry_size);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RDX, MX_X64_R9);
    uint8_t *other_kind = mx_jit_label(a, MX_X64_CC_NE);
    uint8_t *walk = mx_jit_label_jmp(a);
    mx_x64_patch(scan_hash, a->p);
    mx_x64_load(a, MX_X64_R10, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_R10, MX_X64_R10);
    uint8_t *no_entries2 = mx_jit_label(a, MX_X64_CC_E);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R11, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R11);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R10);
    mx_x64_patch(walk, a->p);
    mx_x64_lea_x2(a, MX_X64_R9, MX_X64_R11, MX_X64_R11, 0);
    mx_x64_lea_x(a, MX_X64_R9, MX_X64_R10, MX_X64_R9, 0);
    uint8_t *hash_loop = a->p;
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RCX, MX_X64_R9);
    uint8_t *hash_done = mx_jit_label(a, MX_X64_CC_AE);
    mx_x64_movzx16(a, MX_X64_RDX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind));
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RCX, entry_size);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R8, 1);
    mx_x64_test_rr(a, MX_X64_RDX, MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_E, hash_loop);
    mx_x64_cmp16_mi(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind) - entry_size, MX_KIND_NIL);
    mx_x64_jcc(a, MX_X64_CC_E, hash_loop);
    mx_x64_store32(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, hint), MX_X64_R8);
    mx_x64_store(a, MX_X64_RSI, kind_at, MX_X64_RDX);
    mx_x64_load(a, MX_X64_RDX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key) - entry_size);
    mx_x64_store(a, MX_X64_RSI, val_at, MX_X64_RDX);
    mx_x64_movzx16(a, MX_X64_RDX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind) - entry_size);
    mx_x64_store(a, MX_X64_RSI, (int32_t)sizeof(mx_obj_t) + kind_at, MX_X64_RDX);
    mx_x64_load(a, MX_X64_RDX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val) - entry_size);
    mx_x64_store(a, MX_X64_RSI, (int32_t)sizeof(mx_obj_t) + val_at, MX_X64_RDX);
    mx_x64_patch(done_array, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    uint8_t *out = mx_jit_label_jmp(a);
    mx_x64_patch(no_hint, a->p);
    mx_x64_patch(no_entries, a->p);
    mx_x64_patch(big_hint, a->p);
    mx_x64_patch(other_key, a->p);
    mx_x64_patch(other_kind, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    uint8_t *failed = mx_jit_label_jmp(a);
    mx_x64_patch(no_entries2, a->p);
    mx_x64_patch(hash_done, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 2);
    mx_x64_patch(failed, a->p);
    mx_x64_patch(out, a->p);
    mx_x64_ret(a);
}

void mx_jit_stub_chain(mx_jit_t *jit, mx_x64_t *a) {
    const mx_jit_layout_t *layout = &jit->layout;
    int32_t val_kind_at = (int32_t)offsetof(mx_table_entry_t, val_kind);
    int32_t meta_at = (int32_t)offsetof(mx_obj_table_t, meta);
    jit->slots[MX_JIT_SLOT_CHAIN] = a->p;
    mx_x64_push(a, MX_X64_R10);
    mx_x64_push(a, MX_X64_R11);
    mx_x64_push(a, MX_X64_RSI);
    mx_x64_mov_rr(a, MX_X64_R11, MX_X64_RAX);
    mx_x64_mov_rr(a, MX_X64_R10, MX_X64_RDX);
    mx_x64_mov_ri(a, MX_X64_RSI, MX_RUN_MAX_CHAIN);
    uint8_t *loop = a->p;
    mx_x64_load(a, MX_X64_RAX, MX_X64_R11, meta_at);
    mx_x64_load(a, MX_X64_RDX, MX_X64_R12, (int32_t)(offsetof(mx_t, meta_get) + offsetof(mx_meta_std_t, key) + offsetof(mx_obj_t, val)));
    mx_x64_load32(a, MX_X64_R8, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, hint));
    mx_x64_test_rr(a, MX_X64_R8, MX_X64_R8);
    uint8_t *no_hint = mx_jit_label(a, MX_X64_CC_E);
    mx_jit_hash_size(layout, a, MX_X64_RCX, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_R9, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_R9);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_R8, MX_X64_R9);
    uint8_t *past_cap = mx_jit_label(a, MX_X64_CC_A);
    mx_x64_load(a, MX_X64_R9, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(a, MX_X64_R9, MX_X64_R9);
    uint8_t *no_entries = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_lea_x2(a, MX_X64_R8, MX_X64_R8, MX_X64_R8, 0);
    mx_x64_lea_x(a, MX_X64_RCX, MX_X64_R9, MX_X64_R8, -(int32_t)sizeof(mx_table_entry_t));
    mx_x64_cmp16_mi(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
    uint8_t *other_kind_hint = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp_mr(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RDX);
    uint8_t *other_key_hint = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    uint8_t *hinted = mx_jit_label_jmp(a);
    mx_x64_patch(no_hint, a->p);
    mx_x64_patch(past_cap, a->p);
    mx_x64_patch(no_entries, a->p);
    mx_x64_patch(other_kind_hint, a->p);
    mx_x64_patch(other_key_hint, a->p);
    mx_x64_push(a, MX_X64_R10);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_PROBE]);
    mx_x64_pop(a, MX_X64_R10);
    mx_x64_patch(hinted, a->p);
    mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
    uint8_t *no_handler = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_movzx16(a, MX_X64_RAX, MX_X64_RCX, val_kind_at);
    mx_x64_movzx16(a, MX_X64_RDX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, table)));
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RDX);
    uint8_t *other_kind = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_load(a, MX_X64_R11, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
    mx_x64_mov_rr(a, MX_X64_RAX, MX_X64_R11);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_R10);
    mx_x64_push(a, MX_X64_R10);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_PROBE]);
    mx_x64_pop(a, MX_X64_R10);
    mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
    uint8_t *not_found = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_cmp16_mi(a, MX_X64_RCX, val_kind_at, MX_KIND_NIL);
    uint8_t *nil_value = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *done_found = mx_jit_label_jmp(a);
    mx_x64_patch(not_found, a->p);
    mx_x64_cmp32_ri(a, MX_X64_RAX, 0);
    uint8_t *give_up_probe = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_patch(nil_value, a->p);
    mx_x64_cmp_mi(a, MX_X64_R11, meta_at, 0);
    uint8_t *ended = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RSI, 1);
    mx_x64_jcc(a, MX_X64_CC_NE, loop);
    uint8_t *too_long = mx_jit_label_jmp(a);
    mx_x64_patch(other_kind, a->p);
    mx_x64_cmp32_ri(a, MX_X64_RAX, MX_KIND_NIL);
    uint8_t *not_nil = mx_jit_label(a, MX_X64_CC_NE);
    uint8_t *nil_handler = mx_jit_label_jmp(a);
    mx_x64_patch(no_handler, a->p);
    mx_x64_cmp32_ri(a, MX_X64_RAX, 0);
    uint8_t *give_up_handler = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_patch(nil_handler, a->p);
    mx_x64_patch(ended, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 0);
    uint8_t *done_absent = mx_jit_label_jmp(a);
    mx_x64_patch(not_nil, a->p);
    mx_x64_patch(give_up_probe, a->p);
    mx_x64_patch(give_up_handler, a->p);
    mx_x64_patch(too_long, a->p);
    mx_x64_mov_ri(a, MX_X64_RAX, 2);
    mx_x64_patch(done_absent, a->p);
    uint8_t *out = a->p;
    mx_x64_pop(a, MX_X64_RSI);
    mx_x64_pop(a, MX_X64_R11);
    mx_x64_pop(a, MX_X64_R10);
    mx_x64_ret(a);
    uint8_t *found = a->p;
    mx_x64_patch(done_found, found);
    mx_x64_mov_ri(a, MX_X64_RAX, 1);
    mx_x64_jmp(a, out);
}

void mx_jit_stub_saved(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call) {
    static const mx_x64_reg_t saved[MX_JIT_GROW_SAVED] = { MX_X64_RCX, MX_X64_RSI, MX_X64_RDI, MX_X64_R8, MX_X64_R9, MX_X64_R10, MX_X64_R11 };
    int32_t room = (MX_JIT_NXMM + 1) * (int32_t)sizeof(uint64_t);
    _Static_assert((MX_JIT_GROW_SAVED + 1 + MX_JIT_NXMM + 1) % 2 == 0, "the call is made with an aligned stack");
    jit->slots[tramp] = a->p;
    for (uint32_t i = 0; i < MX_JIT_GROW_SAVED; i++) {
        mx_x64_push(a, saved[i]);
    }
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RSP, room);
    for (uint32_t x = 0; x < MX_JIT_NXMM; x++) {
        mx_x64_movsd_store(a, MX_X64_RSP, (int32_t)(x * sizeof(uint64_t)), x);
    }
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RAX);
    mx_x64_call_rip(a, &jit->slots[call]);
    for (uint32_t x = 0; x < MX_JIT_NXMM; x++) {
        mx_x64_movsd_load(a, x, MX_X64_RSP, (int32_t)(x * sizeof(uint64_t)));
    }
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, room);
    for (uint32_t i = MX_JIT_GROW_SAVED; i > 0; i--) {
        mx_x64_pop(a, saved[i - 1]);
    }
    mx_x64_ret(a);
}

void mx_jit_stubs(mx_t *vm) {
    mx_jit_t *jit = &vm->jit;
    jit->slots = (void **)jit->mem;
    jit->slots[MX_JIT_SLOT_HOP] = (void *)mx_jit_rt_hop;
    jit->slots[MX_JIT_SLOT_CMP] = (void *)mx_jit_rt_cmp;
    jit->slots[MX_JIT_SLOT_SET] = (void *)mx_jit_rt_set;
    jit->slots[MX_JIT_SLOT_GET_SK] = (void *)mx_jit_rt_get_sk;
    jit->slots[MX_JIT_SLOT_GET_IR] = (void *)mx_jit_rt_get_ir;
    jit->slots[MX_JIT_SLOT_GET_IK] = (void *)mx_jit_rt_get_ik;
    jit->slots[MX_JIT_SLOT_GET_VAR] = (void *)mx_jit_rt_get_var;
    jit->slots[MX_JIT_SLOT_GET_METHOD] = (void *)mx_jit_rt_get_method;
    jit->slots[MX_JIT_SLOT_GET_UPVAL] = (void *)mx_jit_rt_get_upval;
    jit->slots[MX_JIT_SLOT_CALL_FAST] = (void *)mx_jit_rt_call_fast;
    jit->slots[MX_JIT_SLOT_TABLE_NEW] = (void *)mx_jit_rt_table_new;
    jit->slots[MX_JIT_SLOT_CONCAT] = (void *)mx_jit_rt_concat;
    jit->slots[MX_JIT_SLOT_CLOSURE] = (void *)mx_jit_rt_closure;
    jit->slots[MX_JIT_SLOT_CLOSE] = (void *)mx_thread_close_upvals;
    jit->slots[MX_JIT_SLOT_UPVAL] = (void *)mx_thread_upval_find;
    jit->slots[MX_JIT_SLOT_NOTE_SEEN] = (void *)mx_jit_rt_note_seen;
    jit->slots[MX_JIT_SLOT_EQ_STR] = (void *)mx_jit_rt_eq_str;
    jit->slots[MX_JIT_SLOT_LINK] = (void *)mx_jit_rt_link;
    jit->slots[MX_JIT_SLOT_DELIVER] = (void *)mx_jit_rt_deliver;
    jit->slots[MX_JIT_SLOT_FFI] = (void *)mx_jit_rt_ffi;
    jit->slots[MX_JIT_SLOT_FFI_AFTER] = (void *)mx_jit_rt_ffi_after;
    jit->slots[MX_JIT_SLOT_RETURN] = (void *)mx_jit_rt_return;
    jit->slots[MX_JIT_SLOT_CALL_LUA] = (void *)mx_jit_rt_call_lua;
    jit->slots[MX_JIT_SLOT_TAILCALL_LUA] = (void *)mx_jit_rt_tailcall_lua;
    jit->slots[MX_JIT_SLOT_CELL] = (void *)mx_jit_rt_cell;
    jit->slots[MX_JIT_SLOT_UNPACK] = (void *)mx_jit_rt_unpack;
    jit->slots[MX_JIT_SLOT_HEAD_MISS] = (void *)mx_jit_rt_head_miss;
    jit->slots[MX_JIT_SLOT_RETURN_VALS] = (void *)mx_jit_rt_return_vals;
    jit->slots[MX_JIT_SLOT_MISS] = (void *)mx_jit_rt_miss;
    jit->slots[MX_JIT_SLOT_CORO] = (void *)mx_jit_rt_coro;
    jit->slots[MX_JIT_SLOT_RETUNE] = (void *)mx_jit_rt_retune;
    jit->slots[MX_JIT_SLOT_WIDEN] = (void *)mx_jit_widen;
    jit->slots[MX_JIT_SLOT_META] = (void *)mx_jit_rt_meta;
    jit->slots[MX_JIT_SLOT_UNDEFER] = (void *)mx_jit_rt_undefer;
    jit->slots[MX_JIT_SLOT_OPT_MISS] = (void *)mx_opt_rt_miss;
    jit->slots[MX_JIT_SLOT_OPT_SIDE] = (void *)mx_opt_rt_side;
    jit->slots[MX_JIT_SLOT_OPT_ENTRY] = (void *)mx_opt_rt_entry;
    jit->slots[MX_JIT_SLOT_OPT_HEAT] = (void *)mx_opt_rt_heat;
    jit->slots[MX_JIT_SLOT_OPT_GROW] = (void *)mx_opt_rt_grow;
    jit->slots[MX_JIT_SLOT_OPT_BARRIER] = (void *)mx_gc_write_barrier_slow;
    jit->slots[MX_JIT_SLOT_OPT_FAR] = (void *)mx_opt_rt_far;
    mx_x64_t a = { .p = jit->mem + sizeof(void *) * MX_JIT_SLOT_COUNT };
    uint8_t *enter = a.p;
    mx_x64_push(&a, MX_X64_RBX);
    mx_x64_push(&a, MX_X64_RBP);
    mx_x64_push(&a, MX_X64_R12);
    mx_x64_push(&a, MX_X64_R13);
    mx_x64_push(&a, MX_X64_R14);
    mx_x64_push(&a, MX_X64_R15);
    mx_x64_alu_ri(&a, MX_X64_ALU_SUB, MX_X64_RSP, MX_JIT_FRAME_BYTES);
    mx_x64_mov_rr(&a, MX_X64_RBX, MX_X64_RDI);
    mx_x64_mov_rr(&a, MX_X64_R12, MX_X64_RSI);
    mx_x64_jmp_r(&a, MX_X64_RDX);
    jit->enter = (mx_jit_enter_t *)(void *)enter;
    jit->exit = a.p;
    mx_x64_store(&a, MX_X64_R12, (int32_t)offsetof(mx_t, jit.rb), MX_X64_RDX);
    mx_x64_alu_rm(&a, MX_X64_ALU_ADD, MX_X64_RAX, MX_X64_RDX, (int32_t)offsetof(mx_version_t, code));
    mx_x64_mov_rr(&a, MX_X64_RDX, MX_X64_RBX);
    mx_jit_epilogue(&a);
    jit->back = a.p;
    mx_x64_load(&a, MX_X64_RDX, MX_X64_RAX, -(int32_t)sizeof(mx_version_t *));
    mx_x64_store(&a, MX_X64_R12, (int32_t)offsetof(mx_t, jit.rb), MX_X64_RDX);
    mx_x64_mov_rr(&a, MX_X64_RDX, MX_X64_RBX);
    mx_jit_epilogue(&a);
    jit->link = a.p;
    mx_x64_mov_rr(&a, MX_X64_RDI, MX_X64_R12);
    mx_x64_call_rip(&a, &jit->slots[MX_JIT_SLOT_LINK]);
    mx_x64_jmp_m(&a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_jit_stub_probe(jit, &a);
    mx_jit_stub_probe_num(jit, &a, MX_JIT_SLOT_PROBE_INT, MX_KIND_INT);
    mx_jit_stub_probe_num(jit, &a, MX_JIT_SLOT_PROBE_FLOAT, MX_KIND_FLOAT);
    mx_jit_stub_strcat(jit, &a);
    mx_jit_stub_pack(jit, &a, MX_JIT_SLOT_T_PACK, false);
    mx_jit_stub_pack(jit, &a, MX_JIT_SLOT_T_PACK_N, true);
    mx_jit_stub_upval(jit, &a);
    mx_jit_stub_close(jit, &a);
    mx_jit_stub_undefer(jit, &a);
    mx_jit_stub_chain(jit, &a);
    mx_jit_stub_ret_ways(jit, &a);
    mx_jit_stub_protect(jit, &a);
    mx_jit_stub_deliver(jit, &a, 2);
    mx_jit_stub_deliver(jit, &a, 3);
    mx_jit_stub_next(jit, &a);
    mx_jit_stub_lookup_ref(jit, &a, MX_JIT_SLOT_LOOKUP_REF);
    mx_jit_stub_lookup_ref(jit, &a, MX_JIT_SLOT_PROBE_REF);
    mx_jit_stub_saved(jit, &a, MX_JIT_SLOT_T_OPT_GROW, MX_JIT_SLOT_OPT_GROW);
    mx_jit_stub_saved(jit, &a, MX_JIT_SLOT_T_OPT_BARRIER, MX_JIT_SLOT_OPT_BARRIER);
    mx_jit_stub_saved(jit, &a, MX_JIT_SLOT_T_OPT_FAR, MX_JIT_SLOT_OPT_FAR);
    mx_jit_stub_saved(jit, &a, MX_JIT_SLOT_T_EQ_STR, MX_JIT_SLOT_EQ_STR);
    mx_jit_stub_frame(jit, &a, MX_JIT_SLOT_T_FFI, MX_JIT_SLOT_FFI, MX_X64_RBX);
    mx_jit_stub_frame(jit, &a, MX_JIT_SLOT_T_CORO, MX_JIT_SLOT_CORO, MX_X64_RBX);
    mx_jit_stub_frame(jit, &a, MX_JIT_SLOT_T_FFI_AFTER, MX_JIT_SLOT_FFI_AFTER, MX_X64_R13);
    mx_jit_stub_frame(jit, &a, MX_JIT_SLOT_T_CALL_LUA, MX_JIT_SLOT_CALL_LUA, MX_X64_RBX);
    mx_jit_stub_frame(jit, &a, MX_JIT_SLOT_T_TAILCALL_LUA, MX_JIT_SLOT_TAILCALL_LUA, MX_X64_RBX);
    mx_jit_stub_frame(jit, &a, MX_JIT_SLOT_T_META, MX_JIT_SLOT_META, MX_X64_RBX);
    mx_jit_stub_code(jit, &a, MX_JIT_SLOT_T_RETURN, MX_JIT_SLOT_RETURN, true, false);
    for (uint32_t i = 0; i <= MX_JIT_SLOT_GET_UPVAL - MX_JIT_SLOT_GET_SK; i++) {
        mx_jit_stub_code(jit, &a, (mx_jit_slot_t)(MX_JIT_SLOT_T_GET_SK + i), (mx_jit_slot_t)(MX_JIT_SLOT_GET_SK + i), false, true);
    }
    jit->stub_end = a.p;
    jit->hot_base = (uint8_t *)(((uintptr_t)a.p + 2 * MX_JIT_HOT_ALIGN - 1) & ~(uintptr_t)(MX_JIT_HOT_ALIGN - 1));
    size_t nblank = MX_TABLE_HASH_MIN_CAP << MX_JIT_BLANK_BITS;
    mx_table_entry_t *blank = (mx_table_entry_t *)(void *)(jit->mem + MX_JIT_COLD_OFFSET);
    for (size_t i = 0; i < nblank; i++) {
        blank[i] = (mx_table_entry_t) { .key_kind = MX_KIND_INT };
    }
    jit->blank = (uint8_t *)blank;
    jit->cold_base = (uint8_t *)(((uintptr_t)(jit->blank + sizeof(mx_table_entry_t) * nblank) + MX_JIT_HOT_ALIGN - 1) & ~(uintptr_t)(MX_JIT_HOT_ALIGN - 1));
    size_t nhot = (size_t)(jit->mem + MX_JIT_COLD_OFFSET - jit->hot_base) / MX_JIT_CHUNK_BYTES;
    size_t ncold = (size_t)(jit->mem + MX_JIT_REGION_BYTES - jit->cold_base) / MX_JIT_CHUNK_BYTES;
    if (nhot < ncold) {
        jit->nchunks = (uint32_t)nhot;
    } else {
        jit->nchunks = (uint32_t)ncold;
    }
    jit->chunks = mx_mem_calloc(sizeof(mx_jit_chunk_t) * jit->nchunks);
    jit->free = MX_JIT_CHUNK_NONE;
    jit->nfresh = 1;
    mx_jit_chunk_enter(jit, 0);
    mx_x64_t probe = { .p = jit->hot };
    mx_x64_cmp8_mi(&probe, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(&probe, MX_X64_CC_NE, jit->hot);
    jit->poll_len = (uint32_t)(probe.p - jit->hot);
}

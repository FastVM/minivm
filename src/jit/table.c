
#include "cc.h"

uint8_t mx_jit_room_code(const mx_jit_layout_t *layout, uint32_t size) {
    return (uint8_t)(layout->hash_room.mask | (size << __builtin_ctz(layout->hash_size.mask)));
}

void mx_jit_check_room(const mx_jit_layout_t *layout, mx_x64_t *a, mx_x64_reg_t t, uint32_t size, uint8_t *miss) {
    mx_x64_cmp8_mi(a, t, (int32_t)layout->hash_room.off, mx_jit_room_code(layout, size));
    mx_x64_jcc(a, MX_X64_CC_B, miss);
}

void mx_jit_hash_size(const mx_jit_layout_t *layout, mx_x64_t *a, mx_x64_reg_t d, mx_x64_reg_t t) {
    uint8_t shift = (uint8_t)__builtin_ctz(layout->hash_size.mask);
    mx_x64_movzx8(a, d, t, (int32_t)layout->hash_size.off);
    mx_x64_shift_i(a, MX_X64_SHIFT_SHR, d, shift);
    mx_x64_and32_ri(a, d, layout->hash_size.mask >> shift);
}

void mx_jit_no_meta_key(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t other, uint64_t key, uint8_t *helper) {
    mx_x64_load(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, meta));
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    uint8_t *none = mx_jit_label(&cc->hot, MX_X64_CC_E);
    uint8_t *same;
    if (other != MX_JIT_NONE) {
        mx_x64_cmp_mr(&cc->hot, other, (int32_t)offsetof(mx_obj_table_t, meta), MX_X64_RAX);
        same = mx_jit_label(&cc->hot, MX_X64_CC_E);
    } else {
        same = NULL;
    }
    uint32_t hash = mx_str_content_hash((mx_str_t *)(uintptr_t)key);
    mx_x64_test8_mi(&cc->hot, MX_X64_RAX, mx_jit_name_at(hash), mx_jit_name_mask(hash));
    uint8_t *clear = mx_jit_label(&cc->hot, MX_X64_CC_E);
    mx_x64_mov_ri(&cc->hot, MX_X64_RDX, key);
    mx_jit_call_probe(cc, &cc->hot, MX_JIT_SLOT_PROBE);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 0);
    uint8_t *absent =mx_jit_label(&cc->hot, MX_X64_CC_E);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, helper);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, helper);
    mx_x64_patch(absent, cc->hot.p);
    mx_x64_patch(clear, cc->hot.p);
    mx_x64_patch(none, cc->hot.p);
    if (same != NULL) {
        mx_x64_patch(same, cc->hot.p);
    }
}

void mx_jit_no_newindex(mx_jit_cc_t *cc, mx_x64_reg_t t, uint8_t *stub) {
    mx_t *vm = cc->vm;
    mx_obj_t op = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_SET];
    mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    if (!mx_obj_is_ffi(op) || mx_obj_get_ffi(op) != vm->meta_set.fn) {
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    } else {
        uint8_t *bare = mx_jit_label(&cc->hot, MX_X64_CC_E);
        int32_t ops_at = mx_jit_op_at(vm, MX_OP_SET);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op.val.bits);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, ops_at, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        mx_jit_no_meta_key(cc, t, MX_JIT_NONE, vm->meta_set.key.val.bits, stub);
        mx_x64_load(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, entries));
        mx_x64_patch(bare, cc->hot.p);
    }
}

void mx_jit_no_newindex_kept(mx_jit_cc_t *cc, mx_x64_reg_t t, uint8_t *stub) {
    uint8_t *over = mx_jit_label_jmp(&cc->hot);
    uint8_t *fail = cc->hot.p;
    mx_x64_pop(&cc->hot, MX_X64_RCX);
    mx_x64_jmp(&cc->hot, stub);
    mx_x64_patch(over, cc->hot.p);
    mx_x64_push(&cc->hot, MX_X64_RCX);
    mx_jit_no_newindex(cc, t, fail);
    mx_x64_pop(&cc->hot, MX_X64_RCX);
}

uint32_t mx_jit_len_table(mx_jit_cc_t *cc) {
    const mx_code_rr_rec_t *op = (const void *)cc->ip;
    mx_code_arg_t self = { .value = op->a, .tag = (uint16_t)(cc->vm->kinds.table << 1) };
    mx_code_arg_t args[2] = { self, self };
    if (op->late != NULL && mx_jit_can_meta(cc, MX_OP_LEN, op->ways, args, op->late)) {
        return mx_jit_meta_inline(cc, MX_OP_LEN, op->ways, args, op->late);
    } else {
        mx_jit_len_plain(cc);
        return sizeof(mx_code_rr_rec_t);
    }
}

void mx_jit_len_plain(mx_jit_cc_t *cc) {
    mx_t *vm = cc->vm;
    const mx_code_rr_rec_t *code = (const void *)cc->ip;
    mx_x64_reg_t t = mx_jit_use_g(cc, code->a);
    uint8_t *exit = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_META);
    mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    mx_obj_t op = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_LEN];
    if (mx_obj_is_ffi(op) && mx_obj_get_ffi(op) == mx_meta_op_len) {
        uint8_t *bare = mx_jit_label(&cc->hot, MX_X64_CC_E);
        int32_t ops_at = mx_jit_op_at(vm, MX_OP_LEN);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op.val.bits);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, ops_at, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
        mx_jit_no_meta_key(cc, t, MX_JIT_NONE, mx_lua_of(vm)->meta_keys[MX_LUA_META_KEY_LEN].val.bits, exit);
        mx_x64_patch(bare, cc->hot.p);
    } else {
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    }
    mx_x64_reg_t d = mx_jit_def_g(cc, code->out);
    mx_x64_load32(&cc->hot, d, t, (int32_t)offsetof(mx_obj_table_t, len));
}

bool mx_jit_kind_is_ref(mx_kind_t kind) {
    return kind == MX_KIND_STRING || kind == MX_KIND_CLOSURE || kind == MX_KIND_ERROR || kind >= MX_KIND_FIRST_DATA;
}

void mx_jit_barrier(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *stub) {
    if (mx_jit_kind_is_ref(kind)) {
        const mx_jit_bit_t *bit = &cc->vm->jit.layout.head_barrier;
        const mx_jit_bit_t *black = &cc->vm->jit.layout.head_black;
        int32_t last_at = (int32_t)(offsetof(mx_gc_t, dirty) + offsetof(mx_gc_dirty_t, last_base));
        mx_x64_test8_mi(&cc->hot, t, (int32_t)bit->off, bit->mask);
        uint8_t *young = mx_jit_label(&cc->hot, MX_X64_CC_E);
        mx_x64_push(&cc->hot, MX_X64_RAX);
        mx_x64_push(&cc->hot, MX_X64_RCX);
        mx_x64_test8_mi(&cc->hot, t, (int32_t)black->off, black->mask);
        uint8_t *is_black = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
        mx_x64_alu_ri(&cc->hot, MX_X64_ALU_AND, MX_X64_RAX, -(int32_t)MX_GC_BLOCK_SIZE);
        mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_R12, (int32_t)offsetof(mx_t, gc));
        mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, last_at, MX_X64_RAX);
        uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_x64_mov_rr(&cc->hot, MX_X64_RCX, t);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX);
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHR, MX_X64_RCX, 7);
        mx_x64_bts_mr(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_gc_block_t, card), MX_X64_RCX);
        mx_x64_pop(&cc->hot, MX_X64_RCX);
        mx_x64_pop(&cc->hot, MX_X64_RAX);
        uint8_t *done = mx_jit_label_jmp(&cc->hot);
        mx_x64_patch(is_black, cc->hot.p);
        mx_x64_patch(other, cc->hot.p);
        mx_x64_pop(&cc->hot, MX_X64_RCX);
        mx_x64_pop(&cc->hot, MX_X64_RAX);
        mx_x64_jmp(&cc->hot, stub);
        mx_x64_patch(young, cc->hot.p);
        mx_x64_patch(done, cc->hot.p);
    }
}

uint32_t mx_jit_size_for(uint64_t hint) {
    uint32_t s = 0;
    while ((MX_TABLE_HASH_MIN_CAP << s) <= hint) {
        s += 1;
    }
    return s;
}

void mx_jit_check_kinds(mx_jit_cc_t *cc, int32_t at, mx_kind_t val_kind, uint8_t *miss) {
    _Static_assert(offsetof(mx_table_entry_t, val_kind) == offsetof(mx_table_entry_t, key_kind) + sizeof(mx_kind_t), "kinds are adjacent");
    int32_t kinds_at = at + (int32_t)offsetof(mx_table_entry_t, key_kind);
    if (val_kind == MX_KIND_MIXED) {
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, kinds_at, MX_KIND_STRING);
    } else {
        mx_x64_cmp32_mi(&cc->hot, MX_X64_RCX, kinds_at, (int32_t)(((uint32_t)val_kind << 16) | MX_KIND_STRING));
    }
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
}

void mx_jit_check_slot(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t hint, uint64_t key, mx_kind_t val_kind, uint8_t *miss) {
    int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
    mx_jit_check_entries(cc, t, hint, miss);
    mx_jit_check_kinds(cc, at, val_kind, miss);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
}

uint32_t mx_jit_size_max(uint64_t hint, uint32_t hash) {
    uint32_t s = mx_jit_size_for(hint);
    while (s < 31 && ((uint64_t)hash & ((MX_TABLE_HASH_MIN_CAP << (s + 1)) - 1)) == hint) {
        s += 1;
    }
    return s;
}

int32_t mx_jit_name_at(uint32_t hash) {
    return (int32_t)(offsetof(mx_obj_table_t, names) + hash % 64 / 8);
}

uint8_t mx_jit_name_mask(uint32_t hash) {
    return (uint8_t)(1 << (hash % 8));
}

uint64_t mx_jit_names_of(const uint64_t *keys, size_t n) {
    uint64_t names = 0;
    for (size_t i = 0; i < n; i++) {
        if (keys[i] != 0) {
            names |= mx_table_name_bit(((const mx_str_t *)(uintptr_t)keys[i])->hash);
        }
    }
    return names;
}

void mx_jit_insert_key(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t hint, uint64_t key, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub) {
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    uint32_t hash = ((const mx_str_t *)(uintptr_t)key)->hash;
    int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
    if (hash == 0 || ((uint64_t)hash & ((MX_TABLE_HASH_MIN_CAP << mx_jit_size_for(hint)) - 1)) != hint) {
        mx_x64_jmp(&cc->hot, stub);
    } else {
        mx_jit_hash_size(layout, &cc->hot, MX_X64_RDX, t);
        mx_x64_cmp32_ri(&cc->hot, MX_X64_RDX, (int32_t)mx_jit_size_max(hint, hash));
        mx_x64_jcc(&cc->hot, MX_X64_CC_A, stub);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)cc->vm->jit.room);
        mx_x64_load_x(&cc->hot, MX_X64_RAX, MX_X64_RAX, MX_X64_RDX, 0);
        mx_x64_cmp32_rm(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, used));
        mx_x64_jcc(&cc->hot, MX_X64_CC_BE, stub);
        mx_x64_load32(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, used));
        mx_x64_lea32(&cc->hot, MX_X64_RAX, MX_X64_RAX, 1);
        mx_x64_store32(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, used), MX_X64_RAX);
        mx_x64_alu8_mi(&cc->hot, MX_X64_ALU_OR, t, mx_jit_name_at(hash), mx_jit_name_mask(hash));
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key);
        mx_x64_store(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, MX_KIND_STRING | ((uint64_t)kind << 16) | ((uint64_t)hash << 32));
        mx_x64_store(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_X64_RAX);
        mx_jit_store_arg(cc, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val), arg, MX_X64_RAX);
    }
}

void mx_jit_check_entries(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t hint, uint8_t *miss) {
    mx_jit_check_room(&cc->vm->jit.layout, &cc->hot, t, mx_jit_size_for(hint), miss);
    mx_x64_load(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, entries));
}

void mx_jit_store_kinds(mx_jit_cc_t *cc, mx_x64_reg_t entry, int32_t at, mx_kind_t kind) {
    mx_x64_store32_i(&cc->hot, entry, at + (int32_t)offsetof(mx_table_entry_t, key_kind), (int32_t)(((uint32_t)kind << 16) | MX_KIND_STRING));
}

void mx_jit_set_held(mx_jit_cc_t *cc) {
    const mx_code_table_set_sk_t *op = (const void *)cc->ip;
    mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
    if ((op->v.tag & 1) == 0 && kind != MX_KIND_NIL) {
        cc->held = (mx_jit_held_t) { .key = op->key, .table = cc->off + op->t, .value = cc->off + (uint32_t)op->v.value, .kind = kind };
    }
}

bool mx_jit_set_slot(mx_jit_cc_t *cc) {
    const mx_code_table_set_sk_t *op = (const void *)cc->ip;
    mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
    uint8_t slot = mx_jit_slot_of(cc, mx_jit_owner_of(cc, op->t), op->key);
    if (slot == MX_JIT_NONE) {
        return false;
    } else {
        cc->age += 1;
        cc->g[slot].age = cc->age;
        cc->g[slot].is_pinned = true;
        if (mx_jit_kind_is_ref(kind)) {
            mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
            uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_SET_SK);
            mx_jit_barrier(cc, t, kind, stub);
            mx_jit_store_kinds(cc, slot, 0, kind);
            mx_jit_store_arg(cc, slot, (int32_t)offsetof(mx_table_entry_t, val), &op->v, MX_X64_RAX);
            mx_jit_slow_join(cc);
        } else {
            mx_jit_store_kinds(cc, slot, 0, kind);
            mx_jit_store_arg(cc, slot, (int32_t)offsetof(mx_table_entry_t, val), &op->v, MX_X64_RAX);
        }
        mx_jit_set_held(cc);
        mx_jit_drop_entries(cc, kind);
        if (op->key == cc->vm->meta_get.key.val.bits) {
            mx_jit_drop_slots(cc, 0);
        } else if (kind == MX_KIND_NIL) {
            mx_jit_drop_slots(cc, op->key);
        }
        return true;
    }
}

uint32_t mx_jit_newindex(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_table_set_sk_t *sk = (const void *)cc->ip;
    const mx_code_table_set_ir_t *ir = (const void *)cc->ip;
    const mx_code_table_set_ik_t *ik = (const void *)cc->ip;
    mx_code_arg_t args[3];
    mx_code_void_t desc;
    if (hop == MX_HOP_TABLE_SET_SK) {
        args[0].value = sk->t;
        args[1] = (mx_code_arg_t) { .value = sk->key, .tag = (MX_KIND_STRING << 1) | 1 };
        args[2] = sk->v;
        desc = sk->desc;
    } else if (hop == MX_HOP_TABLE_SET_IR) {
        args[0].value = ir->t;
        args[1] = (mx_code_arg_t) { .value = ir->k, .tag = MX_KIND_INT << 1 };
        args[2] = ir->v;
        desc = ir->desc;
    } else {
        args[0].value = ik->t;
        args[1] = (mx_code_arg_t) { .value = (uint64_t)ik->k, .tag = (MX_KIND_INT << 1) | 1 };
        args[2] = ik->v;
        desc = ik->desc;
    }
    args[0].tag = (uint16_t)(cc->vm->kinds.table << 1);
    bool is_site = desc.late != NULL && desc.ways != NULL && desc.slot == UINT32_MAX;
    if (!is_site || desc.late->is_override || !mx_jit_can_meta(cc, MX_OP_SET, desc.ways, args, desc.late)) {
        return UINT32_MAX;
    } else {
        mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)args[0].value);
        mx_x64_reg_t k;
        if ((args[1].tag & 1) == 0) {
            k = mx_jit_use_g(cc, (uint32_t)args[1].value);
        } else {
            k = MX_JIT_NONE;
        }
        uint8_t *stub = mx_jit_miss_stub(cc);
        if (hop == MX_HOP_TABLE_SET_SK) {
            mx_jit_absent_str(cc, t, args[1].value, stub);
        } else {
            mx_jit_absent_int(cc, t, &args[1], k, stub);
        }
        cc->fresh = UINT32_MAX;
        cc->snug.abs = UINT32_MAX;
        return mx_jit_meta_inline(cc, MX_OP_SET, desc.ways, args, desc.late);
    }
}

void mx_jit_set_sk(mx_jit_cc_t *cc) {
    const mx_code_table_set_sk_t *op = (const void *)cc->ip;
    if (!mx_jit_set_slot(cc)) {
        mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_SET_SK);
        mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
        uint64_t hint = op->desc.slot;
        mx_jit_miss_t probe = mx_jit_set_probe(cc, t, MX_JIT_NONE, MX_KIND_STRING, op->key, kind, &op->v, stub, op->desc.alt);
        if (hint >= (UINT64_C(1) << 24)) {
            mx_x64_jmp(&cc->hot, probe.start);
            mx_jit_slow_join(cc);
            mx_x64_patch(probe.found, cc->hot.p);
        } else if (kind == MX_KIND_NIL) {
            int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
            mx_jit_check_slot(cc, t, hint, op->key, MX_KIND_MIXED, probe.start);
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, probe.absent);
            mx_jit_store_kinds(cc, MX_X64_RCX, at, MX_KIND_NIL);
            mx_jit_store_arg(cc, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val), &op->v, MX_X64_RAX);
            mx_x64_patch(probe.found, cc->hot.p);
            mx_jit_slow_join(cc);
        } else {
            int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
            int32_t key_kind_at = at + (int32_t)offsetof(mx_table_entry_t, key_kind);
            uint8_t fact = mx_jit_fact_of(cc, mx_jit_owner_of(cc, op->t));
            if (fact != MX_JIT_NONE) {
                cc->age += 1;
                cc->g[fact].age = cc->age;
                cc->g[fact].is_pinned = true;
                if (cc->g[fact].bits < mx_jit_size_for(hint)) {
                    mx_jit_check_room(&cc->vm->jit.layout, &cc->hot, t, mx_jit_size_for(hint), probe.start);
                }
                mx_x64_mov_rr(&cc->hot, MX_X64_RCX, fact);
            } else {
                mx_jit_check_entries(cc, t, hint, probe.start);
            }
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, key_kind_at, MX_KIND_NIL);
            uint8_t *empty = mx_jit_label(&cc->hot, MX_X64_CC_E);
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, key_kind_at, MX_KIND_STRING);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, probe.start);
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, op->key);
            mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, probe.start);
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, cc->cold.p);
            mx_x64_lea(&cc->cold, MX_X64_RCX, MX_X64_RCX, at);
            mx_x64_jmp(&cc->cold, probe.absent);
            mx_jit_barrier(cc, t, kind, stub);
            mx_jit_store_kinds(cc, MX_X64_RCX, at, kind);
            mx_jit_store_arg(cc, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val), &op->v, MX_X64_RAX);
            mx_x64_t hot = cc->hot;
            cc->hot = cc->cold;
            mx_x64_patch(empty, cc->hot.p);
            mx_jit_no_newindex(cc, t, stub);
            const mx_jit_bit_t *barrier = &cc->vm->jit.layout.head_barrier;
            mx_x64_test8_mi(&cc->hot, t, (int32_t)barrier->off, barrier->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_jit_insert_key(cc, t, hint, op->key, kind, &op->v, probe.start);
            uint8_t *back = mx_jit_label_jmp(&cc->hot);
            cc->cold = cc->hot;
            cc->hot = hot;
            mx_x64_patch(back, cc->hot.p);
            mx_x64_patch(probe.found, cc->hot.p);
            mx_jit_slow_join(cc);
            mx_jit_set_held(cc);
        }
    }
}

void mx_jit_init_sk(mx_jit_cc_t *cc) {
    const mx_code_table_init_sk_t *op = (const void *)cc->ip;
    if (!mx_jit_snug_init(cc)) {
        cc->snug.abs = UINT32_MAX;
        mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_INIT_SK);
        mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
        uint64_t hint = op->slot;
        if (hint >= (UINT64_C(1) << 24)) {
            mx_x64_jmp(&cc->hot, stub);
        } else {
            int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
            const mx_jit_bit_t *barrier = &cc->vm->jit.layout.head_barrier;
            mx_jit_check_entries(cc, t, hint, stub);
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_NIL);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_x64_test8_mi(&cc->hot, t, (int32_t)barrier->off, barrier->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_jit_insert_key(cc, t, hint, op->key, kind, &op->v, stub);
        }
        mx_jit_slow_join(cc);
    }
}

void mx_jit_init_ik(mx_jit_cc_t *cc) {
    const mx_code_table_init_ik_t *op = (const void *)cc->ip;
    const mx_jit_bit_t *hash = &cc->vm->jit.layout.table_index_hash;
    mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
    mx_kind_t fresh_kind = (mx_kind_t)(op->v.tag >> 1);
    uint64_t at = (uint64_t)op->k - 1;
    if (cc->fresh == cc->off + op->t && at == cc->fresh_len && cc->fresh_len < cc->fresh_cap && fresh_kind != MX_KIND_NIL) {
        int32_t slot = (int32_t)(offsetof(mx_obj_table_t, inline_array) + cc->fresh_len * sizeof(mx_obj_t));
        mx_x64_store16_i(&cc->hot, t, slot + (int32_t)offsetof(mx_obj_t, kind), fresh_kind);
        mx_jit_store_arg(cc, t, slot + (int32_t)offsetof(mx_obj_t, val), &op->v, MX_X64_RAX);
        mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)(cc->fresh_len + 1));
        mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), (int32_t)(cc->fresh_len + 1));
        cc->fresh_kinds[cc->fresh_len] = fresh_kind;
        cc->fresh_len += 1;
    } else {
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_INIT_IK);
        if (fresh_kind == MX_KIND_NIL || at >= (UINT64_C(1) << 24)) {
            mx_x64_jmp(&cc->hot, stub);
        } else {
            int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
            int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
            int32_t disp = (int32_t)(at * sizeof(mx_val_t));
            int32_t mixed_at = (int32_t)(at * sizeof(mx_obj_t));
            mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)at);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_cap), (int32_t)at);
            mx_x64_jcc(&cc->hot, MX_X64_CC_BE, stub);
            mx_x64_test8_mi(&cc->hot, t, (int32_t)hash->off, hash->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            int32_t mixed_val = mixed_at + (int32_t)offsetof(mx_obj_t, val);
            mx_x64_t *typed;
            mx_x64_t *mixed;
            int32_t at_val;
            if (at < MX_TABLE_INLINE_ARRAY) {
                typed = &cc->cold;
                mixed = &cc->hot;
                at_val = mixed_val;
            } else {
                typed = &cc->hot;
                mixed = &cc->cold;
                at_val = disp;
            }
            uint8_t *rare = cc->cold.p;
            if (at == 0) {
                mx_x64_cmp16_mi(mixed, t, akind_at, MX_KIND_MIXED);
                mx_x64_jcc(mixed, MX_X64_CC_NE, rare);
                mx_x64_test8_mi(typed, t, akind_at + 1, MX_TABLE_TRACK >> 8);
                mx_x64_jcc(typed, MX_X64_CC_NE, stub);
                mx_x64_store16_i(typed, t, akind_at, fresh_kind);
                mx_jit_drop_typed(cc);
            } else if (at < MX_TABLE_INLINE_ARRAY) {
                mx_x64_cmp16_mi(mixed, t, akind_at, MX_KIND_MIXED);
                mx_x64_jcc(mixed, MX_X64_CC_NE, rare);
                mx_x64_cmp16_mi(typed, t, akind_at, fresh_kind);
                mx_x64_jcc(typed, MX_X64_CC_NE, stub);
            } else {
                mx_x64_cmp16_mi(typed, t, akind_at, fresh_kind);
                mx_x64_jcc(typed, MX_X64_CC_NE, rare);
                mx_x64_cmp16_mi(mixed, t, akind_at, MX_KIND_MIXED);
                mx_x64_jcc(mixed, MX_X64_CC_NE, stub);
            }
            mx_x64_load(typed, MX_X64_RAX, t, slots_at);
            if (at < MX_TABLE_INLINE_ARRAY) {
                mx_x64_lea(typed, MX_X64_RAX, MX_X64_RAX, disp - at_val);
            }
            mx_x64_load(mixed, MX_X64_RAX, t, slots_at);
            mx_x64_store16_i(mixed, MX_X64_RAX, mixed_at + (int32_t)offsetof(mx_obj_t, kind), fresh_kind);
            if (at >= MX_TABLE_INLINE_ARRAY) {
                mx_x64_lea(mixed, MX_X64_RAX, MX_X64_RAX, mixed_val - at_val);
            }
            uint8_t *back = mx_jit_label_jmp(&cc->cold);
            mx_x64_patch(back, cc->hot.p);
            mx_jit_store_arg(cc, MX_X64_RAX, at_val, &op->v, MX_X64_RCX);
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, at + 1);
            mx_x64_store32(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), MX_X64_RAX);
            mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), (int32_t)at);
            uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
            mx_x64_store32(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), MX_X64_RAX);
            mx_x64_patch(other, cc->hot.p);
        }
        mx_jit_slow_join(cc);
    }
}

bool mx_jit_table_inline(const mx_jit_cc_t *cc) {
    const mx_code_table_new_t *op = (const void *)cc->ip;
    uint32_t narray = op->hint & MX_IR_TABLE_HINT_MASK;
    uint32_t nhash = op->hint >> MX_IR_TABLE_HINT_BITS;
    return nhash == 0 && narray <= MX_TABLE_INLINE_ARRAY && sizeof(mx_obj_table_t) <= MX_GC_LINE_SIZE && MX_GC_STRESS == 0;
}

bool mx_jit_table_sinks(const mx_jit_cc_t *cc) {
    const mx_code_table_new_t *op = (const void *)cc->ip;
    return mx_jit_table_inline(cc) && (op->hint & MX_IR_TABLE_HINT_MASK) != 0;
}

bool mx_jit_table_snug(const mx_jit_cc_t *cc) {
    const mx_code_table_new_t *op = (const void *)cc->ip;
    return mx_table_is_snug(op->hint & MX_IR_TABLE_HINT_MASK, op->hint >> MX_IR_TABLE_HINT_BITS) && MX_GC_STRESS == 0;
}

bool mx_jit_snug_holds(const mx_jit_snug_t *have, const mx_jit_snug_t *want) {
    if (want->abs == UINT32_MAX) {
        return true;
    } else {
        return have->abs == want->abs && have->used == want->used && have->size == want->size && memcmp(have->keys, want->keys, sizeof(have->keys)) == 0;
    }
}

bool mx_jit_snug_keeps(const mx_jit_cc_t *cc, mx_hop_t hop) {
    mx_jit_pure_t pure;
    if (hop == MX_HOP_CALL_FAST) {
        return ((const mx_code_call_t *)(const void *)cc->ip)->fast == mx_ffi_base_setmetatable_fast;
    } else {
        return hop == MX_HOP_TABLE_INIT_SK || hop == MX_HOP_UPVAL_GET || hop == MX_HOP_UPVAL_GUARD || hop == MX_HOP_TABLE_GET_SK || mx_jit_pure(cc, hop, &pure);
    }
}

bool mx_jit_snug_init(mx_jit_cc_t *cc) {
    const mx_code_table_init_sk_t *op = (const void *)cc->ip;
    _Static_assert(offsetof(mx_table_entry_t, val_kind) == offsetof(mx_table_entry_t, key_kind) + 2 && offsetof(mx_table_entry_t, hash) == offsetof(mx_table_entry_t, key_kind) + 4, "kinds and hash share a word");
    mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
    uint32_t hash = ((const mx_str_t *)(uintptr_t)op->key)->hash;
    size_t mask = mx_table_hash_cap_of(cc->snug.size) - 1;
    bool is_direct = cc->snug.abs == cc->off + op->t && cc->snug.used < mx_table_snug_fields(cc->snug.size) && kind != MX_KIND_NIL && hash != 0;
    for (size_t i = 0; i <= mask && is_direct; i++) {
        is_direct = cc->snug.keys[i] == 0 || ((const mx_str_t *)(uintptr_t)cc->snug.keys[i])->hash != hash;
    }
    if (is_direct) {
        size_t slot = hash & mask;
        while (cc->snug.keys[slot] != 0) {
            slot = (slot + 1) & mask;
        }
        int32_t at = (int32_t)(offsetof(mx_obj_table_t, inline_entries) + slot * sizeof(mx_table_entry_t));
        mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, op->key);
        mx_x64_store(&cc->hot, t, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, MX_KIND_STRING | ((uint64_t)kind << 16) | ((uint64_t)hash << 32));
        mx_x64_store(&cc->hot, t, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_X64_RAX);
        mx_jit_store_arg(cc, t, at + (int32_t)offsetof(mx_table_entry_t, val), &op->v, MX_X64_RAX);
        cc->snug.keys[slot] = op->key;
        cc->snug.used += 1;
        mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, used), (int32_t)cc->snug.used);
        mx_x64_alu8_mi(&cc->hot, MX_X64_ALU_OR, t, mx_jit_name_at(hash), mx_jit_name_mask(hash));
    }
    return is_direct;
}

void mx_jit_table_new(mx_jit_cc_t *cc) {
    const mx_code_table_new_t *op = (const void *)cc->ip;
    uint32_t out = op->out;
    uint8_t size = mx_table_snug_size(op->hint >> MX_IR_TABLE_HINT_BITS);
    if (mx_jit_table_snug(cc) && mx_jit_defer_new(cc, out, size)) {
        cc->snug.abs = UINT32_MAX;
    } else if (mx_jit_table_snug(cc)) {
        mx_jit_table_alloc(cc, out, 0, (uint32_t)mx_table_hash_cap_of(size));
        cc->snug = (mx_jit_snug_t) { .abs = cc->off + out, .size = size };
    } else if (!mx_jit_table_inline(cc)) {
        mx_jit_hop_call(cc, MX_HOP_TABLE_NEW);
        mx_jit_drop(cc, out);
    } else if (mx_jit_table_sinks(cc)) {
        mx_jit_sink_new(cc, out, op->hint & MX_IR_TABLE_HINT_MASK);
    } else {
        mx_jit_table_alloc(cc, out, 0, 0);
    }
}

mx_x64_reg_t mx_jit_table_alloc(mx_jit_cc_t *cc, uint32_t out, uint32_t icap, uint32_t nhash) {
    uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_NEW);
    uint8_t *reload = cc->cold.p;
    mx_x64_load(&cc->cold, MX_X64_RDX, MX_X64_RBX, mx_jit_disp(out));
    uint8_t *back = mx_jit_label_jmp(&cc->cold);
    mx_x64_patch(cc->slow_join, reload);
    mx_jit_bump_table(cc, icap, nhash, stub);
    mx_x64_patch(back, cc->hot.p);
    mx_x64_reg_t d = mx_jit_def_g(cc, out);
    mx_x64_mov_rr(&cc->hot, d, MX_X64_RDX);
    if (icap != 0) {
        cc->fresh = cc->off + out;
        cc->fresh_len = 0;
        cc->fresh_cap = icap;
    }
    return d;
}

void mx_jit_bump_table(mx_jit_cc_t *cc, uint32_t icap, uint32_t nhash, uint8_t *stub) {
    bool is_full = icap != 0;
    int32_t bytes;
    uint8_t size = mx_table_snug_size(nhash);
    uint8_t hcap;
    if (nhash != 0) {
        bytes = (int32_t)mx_table_snug_bytes(size);
        hcap = size + 1;
    } else {
        bytes = (int32_t)((mx_table_bytes(icap) + 7) & ~(size_t)7);
        hcap = 0;
    }
    mx_obj_table_t tmpl = {
        .size = size,
        .hcap = hcap,
        .head = { .kind = cc->vm->kinds.table, .is_container = true },
        .has_entries = nhash != 0,
        .icap = (uint8_t)icap,
    };
    if (is_full) {
        tmpl.array_cap = icap;
        tmpl.akind = MX_KIND_MIXED;
    }
    const uint8_t *image = (const uint8_t *)&tmpl;
    mx_jit_bump(&cc->hot, &cc->cold, bytes, stub);
    for (size_t at = 0; at < MX_TABLE_SHORT_SIZE; at += 8) {
        uint64_t word = 0;
        for (size_t b = 0; b < 8; b++) {
            word |= (uint64_t)image[at + b] << (8 * b);
        }
        if (mx_jit_fits32(word)) {
            mx_x64_store_i32(&cc->hot, MX_X64_RDX, (int32_t)at, (int32_t)word);
        } else {
            mx_x64_mov_ri(&cc->hot, MX_X64_RCX, word);
            mx_x64_store(&cc->hot, MX_X64_RDX, (int32_t)at, MX_X64_RCX);
        }
    }
    if (is_full) {
        mx_x64_lea(&cc->hot, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, inline_array));
        mx_x64_store(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, slots), MX_X64_RCX);
    } else if (nhash != 0) {
        int32_t entries_at = (int32_t)offsetof(mx_obj_table_t, inline_entries);
        mx_x64_lea(&cc->hot, MX_X64_RCX, MX_X64_RDX, entries_at);
        mx_x64_store(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, entries), MX_X64_RCX);
        for (uint32_t i = 0; i < nhash; i++) {
            mx_x64_store_i32(&cc->hot, MX_X64_RDX, entries_at + (int32_t)(i * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, key_kind)), 0);
        }
    }
}

void mx_jit_pack_call(mx_jit_cc_t *cc, bool has_n, uint8_t *slow) {
    mx_jit_slot_t slot;
    if (has_n) {
        slot = MX_JIT_SLOT_T_PACK_N;
    } else {
        slot = MX_JIT_SLOT_T_PACK;
    }
    mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[slot]);
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, slow);
    mx_jit_drop_caller_saved(cc);
    mx_jit_drop_typed(cc);
}

void mx_jit_varargs(mx_jit_cc_t *cc) {
    const mx_code_varargs_t *op = (const void *)cc->ip;
    uint32_t out = op->out;
    if (MX_GC_STRESS != 0 || op->is_kept) {
        mx_jit_hop_call(cc, MX_HOP_VARARGS);
        mx_jit_drop(cc, out);
    } else {
        uint32_t frame = mx_ir_func_frame(cc->rb->block->func);
        mx_jit_flush(cc);
        uint8_t *slow = cc->cold.p;
        mx_jit_call_rt(cc, &cc->cold, mx_jit_hop_slot(MX_HOP_VARARGS), MX_HOP_VARARGS);
        mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RBX, mx_jit_disp(out));
        uint8_t *back = mx_jit_label_jmp(&cc->cold);
        mx_x64_lea(&cc->hot, MX_X64_RSI, MX_X64_RBX, mx_jit_disp(frame + 2));
        mx_x64_load(&cc->hot, MX_X64_RDI, MX_X64_RBX, mx_jit_disp(frame));
        mx_jit_pack_call(cc, op->has_n, slow);
        mx_x64_patch(back, cc->hot.p);
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
    }
}

int32_t mx_jit_slot_typed(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *stub) {
    int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    mx_x64_t *cold = &cc->cold;
    if (cc->g[t].kind == kind) {
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
        mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
        return 0;
    }
    mx_jit_want_typed(cc, t, kind);
    uint8_t *other = cold->p;
    uint8_t *holed = mx_jit_holed(cc, t, kind, stub);
    mx_x64_test8_mi(cold, t, akind_at + 1, MX_TABLE_TRACK >> 8);
    mx_x64_jcc(cold, MX_X64_CC_E, stub);
    mx_x64_shift_i(cold, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
    mx_x64_alu_rm(cold, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_cmp16_mi(cold, MX_X64_RAX, kind_at, kind);
    uint8_t *same = mx_jit_label(cold, MX_X64_CC_E);
    mx_x64_cmp16_mi(cold, t, akind_at, MX_KIND_MIXED);
    mx_x64_jcc(cold, MX_X64_CC_NE, stub);
    mx_x64_cmp16_mi(cold, MX_X64_RAX, kind_at, MX_KIND_NIL);
    mx_x64_jcc(cold, MX_X64_CC_E, stub);
    mx_x64_store16_i(cold, MX_X64_RAX, kind_at, kind);
    mx_x64_patch(same, cold->p);
    mx_x64_lea(cold, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
    uint8_t *back = mx_jit_label_jmp(cold);
    mx_x64_cmp16_mi(&cc->hot, t, akind_at, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, other);
    if (holed != NULL) {
        mx_x64_patch(holed, cc->hot.p);
    }
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_patch(back, cc->hot.p);
    return 0;
}

int32_t mx_jit_slot_mixed(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t at, mx_kind_t kind, uint8_t *stub) {
    int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    int32_t kind_at = (int32_t)(at * sizeof(mx_obj_t) + offsetof(mx_obj_t, kind));
    int32_t val_at = (int32_t)(at * sizeof(mx_obj_t) + offsetof(mx_obj_t, val));
    int32_t typed_at = (int32_t)(at * sizeof(mx_val_t));
    mx_x64_t *cold = &cc->cold;
    if (cc->g[t].kind == kind) {
        mx_x64_load(&cc->hot, MX_X64_RAX, t, slots_at);
        return typed_at;
    }
    uint8_t *typed = cold->p;
    mx_x64_cmp16_mi(cold, t, akind_at, kind);
    mx_x64_jcc(cold, MX_X64_CC_NE, stub);
    mx_x64_load(cold, MX_X64_RAX, t, slots_at);
    mx_x64_lea(cold, MX_X64_RAX, MX_X64_RAX, typed_at - val_at);
    uint8_t *back = mx_jit_label_jmp(cold);
    uint8_t *change = cold->p;
    mx_x64_cmp16_mi(cold, t, akind_at, MX_KIND_MIXED);
    mx_x64_jcc(cold, MX_X64_CC_NE, stub);
    mx_x64_cmp16_mi(cold, MX_X64_RAX, kind_at, MX_KIND_NIL);
    mx_x64_jcc(cold, MX_X64_CC_E, stub);
    mx_x64_store16_i(cold, MX_X64_RAX, kind_at, kind);
    uint8_t *changed = mx_jit_label_jmp(cold);
    mx_x64_test8_mi(&cc->hot, t, akind_at + 1, MX_TABLE_TRACK >> 8);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, typed);
    mx_x64_load(&cc->hot, MX_X64_RAX, t, slots_at);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, kind_at, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, change);
    mx_x64_patch(back, cc->hot.p);
    mx_x64_patch(changed, cc->hot.p);
    return val_at;
}

bool mx_jit_set_direct(const mx_jit_cc_t *cc, mx_hop_t hop) {
    if (hop == MX_HOP_TABLE_SET_SK) {
        const mx_code_table_set_sk_t *op = (const void *)cc->ip;
        mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
        return kind != MX_KIND_NIL && !mx_jit_kind_is_ref(kind) && mx_jit_slot_of(cc, mx_jit_owner_of(cc, op->t), op->key) != MX_JIT_NONE;
    } else if (hop == MX_HOP_TABLE_SET_IR) {
        const mx_code_table_set_ir_t *op = (const void *)cc->ip;
        mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
        uint8_t t = mx_jit_find_g(cc, op->t);
        uint8_t k = mx_jit_find_g(cc, op->k);
        if (t == MX_JIT_NONE || k == MX_JIT_NONE || kind == MX_KIND_NIL || mx_jit_kind_is_ref(kind)) {
            return false;
        } else {
            bool has_base = mx_jit_find(cc->g, 16, mx_jit_base_fact(cc->g[t].reg)) != MX_JIT_NONE;
            return cc->g[t].kind == kind && cc->g[t].lend == MX_JIT_LEND_NONE && mx_jit_in_range(cc, t, k) && has_base;
        }
    } else {
        return false;
    }
}

void mx_jit_set_int(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_table_set_ir_t *ir = (const void *)cc->ip;
    const mx_code_table_set_ik_t *ik = (const void *)cc->ip;
    uint32_t treg;
    const mx_code_arg_t *arg;
    uint64_t at;
    if (hop == MX_HOP_TABLE_SET_IR) {
        treg = ir->t;
        arg = &ir->v;
        at = 0;
    } else {
        treg = ik->t;
        arg = &ik->v;
        at = (uint64_t)ik->k - 1;
    }
    mx_kind_t known_kind = (mx_kind_t)(arg->tag >> 1);
    uint8_t known;
    if (hop == MX_HOP_TABLE_SET_IR && known_kind != MX_KIND_NIL) {
        known = mx_jit_array_of(cc, cc->off + treg, cc->off + ir->k);
    } else {
        known = MX_JIT_NONE;
    }
    if (known != MX_JIT_NONE && cc->g[known].kind == known_kind) {
        cc->age += 1;
        cc->g[known].age = cc->age;
        cc->g[known].is_pinned = true;
        if (mx_jit_kind_is_ref(known_kind)) {
            mx_x64_reg_t tt = mx_jit_use_g(cc, treg);
            uint8_t *stub = mx_jit_slow_stub(cc, hop);
            mx_jit_barrier(cc, tt, known_kind, stub);
            mx_jit_store_arg(cc, known, 0, arg, MX_X64_RAX);
            mx_jit_slow_join(cc);
        } else {
            mx_jit_store_arg(cc, known, 0, arg, MX_X64_RAX);
        }
    } else {
        mx_x64_reg_t t = mx_jit_use_g(cc, treg);
        mx_x64_reg_t k;
        if (hop == MX_HOP_TABLE_SET_IR) {
            k = mx_jit_use_g(cc, ir->k);
        } else {
            k = MX_X64_RAX;
        }
        bool is_proven = hop == MX_HOP_TABLE_SET_IR && known_kind != MX_KIND_NIL && !mx_jit_kind_is_ref(known_kind) && cc->g[t].kind == known_kind && mx_jit_in_range(cc, t, k);
        uint8_t base;
        if (is_proven) {
            base = mx_jit_use_base(cc, t);
        } else {
            base = MX_JIT_NONE;
        }
        if (base != MX_JIT_NONE) {
            mx_x64_lea_x(&cc->hot, MX_X64_RAX, base, k, -(int32_t)sizeof(mx_val_t));
            mx_jit_store_arg(cc, MX_X64_RAX, 0, arg, MX_X64_RCX);
            return;
        }
        uint8_t *stub = mx_jit_slow_stub(cc, hop);
        if (known_kind == MX_KIND_NIL && hop == MX_HOP_TABLE_SET_IR) {
            mx_jit_clear_int(cc, t, k, stub);
            mx_jit_slow_join(cc);
            mx_jit_drop_covers(cc);
        } else if (known_kind == MX_KIND_NIL || (hop == MX_HOP_TABLE_SET_IK && at >= (UINT64_C(1) << 24))) {
            mx_x64_jmp(&cc->hot, stub);
            mx_jit_slow_join(cc);
        } else {
            mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            int32_t disp;
            uint8_t *join;
            if (hop == MX_HOP_TABLE_SET_IR) {
                if (ir->desc.slot != MX_RUN_SLOT_APPENDED && !mx_jit_kind_is_ref(known_kind)) {
                    mx_jit_want_reach(cc, t, k);
                }
                mx_x64_lea(&cc->hot, MX_X64_RAX, k, -1);
                mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_AE, cc->cold.p);
                join = mx_jit_append(cc, t, known_kind, arg, stub);
                mx_jit_barrier(cc, t, known_kind, stub);
                disp = mx_jit_slot_typed(cc, t, known_kind, stub);
            } else {
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, at);
                mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)at);
                mx_x64_jcc(&cc->hot, MX_X64_CC_BE, cc->cold.p);
                join = mx_jit_append(cc, t, known_kind, arg, stub);
                mx_jit_barrier(cc, t, known_kind, stub);
                disp = mx_jit_slot_mixed(cc, t, at, known_kind, stub);
            }
            mx_jit_store_arg(cc, MX_X64_RAX, disp, arg, MX_X64_RCX);
            mx_jit_slow_join(cc);
            mx_x64_patch(join, cc->hot.p);
        }
    }
}

void mx_jit_clear_int(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, uint8_t *stub) {
    const mx_jit_bit_t *hash = &cc->vm->jit.layout.table_int_hash;
    mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_lea(&cc->hot, MX_X64_RAX, k, -1);
    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_B, cc->cold.p);
    mx_x64_lea(&cc->cold, MX_X64_RDX, MX_X64_RCX, -1);
    mx_x64_alu_rr(&cc->cold, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RDX);
    mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
    mx_x64_test_rr(&cc->cold, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(&cc->cold, MX_X64_CC_E, stub);
    mx_x64_test8_mi(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, akind) + 1, MX_TABLE_TRACK >> 8);
    mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
    mx_x64_test8_mi(&cc->cold, t, (int32_t)hash->off, hash->mask);
    mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
    mx_x64_store32(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, array_len), MX_X64_RAX);
    mx_x64_cmp32_rm(&cc->cold, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, len));
    uint8_t *shorter = mx_jit_label(&cc->cold, MX_X64_CC_AE);
    mx_x64_store32(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, len), MX_X64_RAX);
    mx_x64_patch(shorter, cc->cold.p);
    uint8_t *popped = mx_jit_label_jmp(&cc->cold);
    mx_x64_test8_mi(&cc->hot, t, (int32_t)hash->off, hash->mask);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_mov_rr(&cc->hot, MX_X64_RDX, k);
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
    mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_PROBE_INT]);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_store16_i(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
    mx_x64_lea(&cc->hot, MX_X64_RDX, k, -1);
    mx_x64_load32(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, len));
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RDX, MX_X64_RAX);
    uint8_t *keep = mx_jit_label(&cc->hot, MX_X64_CC_AE);
    mx_x64_store32(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), MX_X64_RDX);
    mx_x64_patch(keep, cc->hot.p);
    mx_x64_patch(popped, cc->hot.p);
}

void mx_jit_set_var(mx_jit_cc_t *cc) {
    const mx_code_table_set_t *op = (const void *)cc->ip;
    bool is_table_reg = (op->t.tag & 1) == 0 && (mx_kind_t)(op->t.tag >> 1) == cc->vm->kinds.table;
    mx_kind_t key_kind = (mx_kind_t)(op->k.tag >> 1);
    bool is_key_reg = (op->k.tag & 1) == 0 && (key_kind == MX_KIND_STRING || key_kind == MX_KIND_FLOAT || key_kind == MX_KIND_CLOSURE || key_kind >= MX_KIND_FIRST_DATA);
    mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
    uint8_t known = mx_jit_known_entry(cc, &op->t, &op->k);
    if (!is_table_reg || !is_key_reg) {
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_SET);
        mx_x64_jmp(&cc->hot, stub);
        mx_jit_slow_join(cc);
    } else if (known != MX_JIT_NONE && cc->g[known].kind == kind) {
        cc->g[known].is_pinned = true;
        if (mx_jit_kind_is_ref(kind)) {
            mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)op->t.value);
            uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_SET);
            mx_jit_barrier(cc, t, kind, stub);
            mx_jit_store_arg(cc, known, 0, &op->v, MX_X64_RAX);
            mx_jit_slow_join(cc);
        } else {
            mx_jit_store_arg(cc, known, 0, &op->v, MX_X64_RAX);
            cc->g[known] = (mx_jit_cache_t) {};
        }
    } else {
        mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)op->t.value);
        mx_x64_reg_t k = mx_jit_use_g(cc, (uint32_t)op->k.value);
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_TABLE_SET);
        mx_jit_miss_t probe = mx_jit_set_probe(cc, t, k, key_kind, 0, kind, &op->v, stub, UINT32_MAX);
        if (key_kind == MX_KIND_FLOAT && kind != MX_KIND_NIL) {
            mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_jit_float_index(cc, t, k, probe.start, stub);
            mx_jit_barrier(cc, t, kind, stub);
            int32_t disp = mx_jit_slot_typed(cc, t, kind, stub);
            mx_jit_store_arg(cc, MX_X64_RAX, disp, &op->v, MX_X64_RCX);
        } else {
            mx_x64_jmp(&cc->hot, probe.start);
        }
        mx_jit_slow_join(cc);
        mx_x64_patch(probe.found, cc->hot.p);
    }
}

mx_jit_miss_t mx_jit_set_probe(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t key_kind, uint64_t lit, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub, uint32_t alt) {
    mx_x64_t hot = cc->hot;
    cc->hot = cc->cold;
    uint8_t *start = cc->hot.p;
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
    if (k == MX_JIT_NONE) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RDX, lit);
    } else {
        mx_x64_mov_rr(&cc->hot, MX_X64_RDX, k);
    }
    if (key_kind == MX_KIND_STRING) {
        mx_jit_call_probe(cc, &cc->hot, MX_JIT_SLOT_PROBE);
    } else if (key_kind == MX_KIND_FLOAT) {
        mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_PROBE_FLOAT]);
    } else {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, key_kind);
        mx_jit_call_probe(cc, &cc->hot, MX_JIT_SLOT_PROBE_REF);
    }
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
    uint8_t *absent = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
    uint8_t *cleared = NULL;
    uint8_t *kept = NULL;
    if (kind == MX_KIND_NIL) {
        cleared = mx_jit_label(&cc->hot, MX_X64_CC_E);
    } else {
        uint8_t *live = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        kept = cc->hot.p;
        mx_jit_no_newindex_kept(cc, t, stub);
        mx_jit_barrier(cc, t, MX_KIND_STRING, stub);
        mx_x64_patch(live, cc->hot.p);
    }
    mx_jit_barrier(cc, t, kind, stub);
    if (key_kind == MX_KIND_STRING) {
        mx_jit_store_kinds(cc, MX_X64_RCX, 0, kind);
    } else {
        mx_x64_store16_i(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), kind);
    }
    mx_jit_store_arg(cc, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val), arg, MX_X64_RAX);
    uint8_t *done = mx_jit_label_jmp(&cc->hot);
    mx_x64_patch(absent, cc->hot.p);
    if (key_kind == MX_KIND_STRING && kind != MX_KIND_NIL) {
        mx_jit_insert_str(cc, t, k, lit, kind, arg, stub);
        mx_x64_jmp(&cc->hot, done - 5);
    } else if (key_kind == MX_KIND_STRING) {
        mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 0);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        mx_x64_patch(cleared, cc->hot.p);
        kept = cc->hot.p;
        mx_jit_no_newindex(cc, t, stub);
        mx_x64_jmp(&cc->hot, done - 5);
    } else {
        if (cleared != NULL) {
            mx_x64_patch(cleared, cc->hot.p);
        }
        mx_x64_jmp(&cc->hot, stub);
    }
    if (alt < (UINT32_C(1) << 24) && kind != MX_KIND_NIL) {
        int32_t at = (int32_t)(alt * sizeof(mx_table_entry_t));
        uint8_t *first = cc->hot.p;
        mx_jit_check_slot(cc, t, alt, lit, MX_KIND_MIXED, start);
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, start);
        mx_jit_barrier(cc, t, kind, stub);
        mx_jit_store_kinds(cc, MX_X64_RCX, at, kind);
        mx_jit_store_arg(cc, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val), arg, MX_X64_RAX);
        mx_x64_jmp(&cc->hot, done - 5);
        start = first;
    }
    cc->cold = cc->hot;
    cc->hot = hot;
    return (mx_jit_miss_t) { .start = start, .found = done, .absent = kept };
}

void mx_jit_insert_str(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, uint64_t lit, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub) {
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_jit_no_newindex_kept(cc, t, stub);
    mx_jit_barrier(cc, t, MX_KIND_STRING, stub);
    mx_jit_hash_size(layout, &cc->hot, MX_X64_RDX, t);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)cc->vm->jit.room);
    mx_x64_load_x(&cc->hot, MX_X64_RAX, MX_X64_RAX, MX_X64_RDX, 0);
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, used));
    mx_x64_jcc(&cc->hot, MX_X64_CC_BE, stub);
    mx_x64_alu32_mi8(&cc->hot, MX_X64_ALU_ADD, t, (int32_t)offsetof(mx_obj_table_t, used), 1);
    mx_jit_store_kinds(cc, MX_X64_RCX, 0, kind);
    if (k == MX_JIT_NONE) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, lit);
        mx_x64_store(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
        mx_x64_load32(&cc->hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_str_t, hash));
    } else {
        mx_x64_store(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), k);
        mx_x64_load32(&cc->hot, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, hash));
    }
    mx_x64_store32(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, hash), MX_X64_RAX);
    mx_x64_load(&cc->hot, MX_X64_RDX, t, (int32_t)offsetof(mx_obj_table_t, names));
    mx_x64_bts_rr(&cc->hot, MX_X64_RDX, MX_X64_RAX);
    mx_x64_store(&cc->hot, t,(int32_t)offsetof(mx_obj_table_t, names), MX_X64_RDX);
    mx_jit_store_arg(cc, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val), arg, MX_X64_RAX);
}

uint8_t *mx_jit_append(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub) {
    mx_x64_t hot = cc->hot;
    cc->hot = cc->cold;
    const mx_jit_bit_t *hash = &cc->vm->jit.layout.table_int_hash;
    const mx_jit_bit_t *index = &cc->vm->jit.layout.table_index_hash;
    uint8_t *beyond = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, array_cap));
    mx_x64_jcc(&cc->hot, MX_X64_CC_AE, stub);
    mx_x64_test8_mi(&cc->hot, t, (int32_t)index->off, index->mask);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_jit_barrier(cc, t, kind, stub);
    int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RAX);
    mx_x64_cmp16_mi(&cc->hot, t, akind_at, kind);
    uint8_t *mixed = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    uint8_t *typed = cc->hot.p;
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_jit_store_arg(cc, MX_X64_RAX, 0, arg, MX_X64_RDX);
    uint8_t *placed = mx_jit_label_jmp(&cc->hot);
    mx_x64_patch(mixed, cc->hot.p);
    mx_x64_cmp16_mi(&cc->hot, t, akind_at, MX_KIND_MIXED);
    uint8_t *plain = mx_jit_label(&cc->hot, MX_X64_CC_E);
    if (mx_table_can_hole(kind)) {
        mx_x64_cmp16_mi(&cc->hot, t, akind_at, MX_TABLE_HOLED | kind);
        uint8_t *other_kind = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, typed);
        mx_x64_jmp(&cc->hot, stub);
        mx_x64_patch(other_kind, cc->hot.p);
    }
    mx_x64_cmp16_mi(&cc->hot, t, akind_at, MX_TABLE_TRACK | kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_patch(plain, cc->hot.p);
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_store16_i(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), kind);
    mx_jit_store_arg(cc, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val), arg, MX_X64_RDX);
    mx_x64_patch(placed, cc->hot.p);
    mx_x64_lea32(&cc->hot, MX_X64_RAX, MX_X64_RCX, 1);
    mx_x64_store32(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), MX_X64_RAX);
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, len));
    uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_x64_store32(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), MX_X64_RAX);
    mx_x64_patch(other, cc->hot.p);
    uint8_t *tail = cc->hot.p;
    uint8_t *join = mx_jit_label_jmp(&cc->hot);
    mx_x64_patch(beyond, cc->hot.p);
    mx_x64_test8_mi(&cc->hot, t, (int32_t)hash->off, hash->mask);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_lea(&cc->hot, MX_X64_RDX, MX_X64_RAX, 1);
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
    mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_PROBE_INT]);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
    uint8_t *live = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_x64_load32(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, len));
    mx_x64_lea(&cc->hot, MX_X64_RAX, MX_X64_RAX, 1);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_patch(live, cc->hot.p);
    mx_jit_barrier(cc, t, kind, stub);
    mx_x64_store16_i(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), kind);
    mx_jit_store_arg(cc, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val), arg, MX_X64_RAX);
    mx_x64_jmp(&cc->hot, tail);
    cc->cold = cc->hot;
    cc->hot = hot;
    return join;
}

void mx_jit_copy_rets(mx_jit_cc_t *cc, mx_x64_reg_t t, uint8_t *stub) {
    _Static_assert(sizeof(mx_obj_t) == 16, "results are copied as two words");
    int32_t rets = (int32_t)offsetof(mx_t, rets);
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RCX, MX_X64_R12, rets + (int32_t)offsetof(mx_rets_t, cap));
    mx_x64_jcc(&cc->hot, MX_X64_CC_A, stub);
    mx_x64_store32(&cc->hot, MX_X64_R12, rets + (int32_t)offsetof(mx_rets_t, len), MX_X64_RCX);
    mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
    uint8_t *empty = mx_jit_label(&cc->hot, MX_X64_CC_E);
    mx_x64_load(&cc->hot, MX_X64_RDX, t, (int32_t)offsetof(mx_obj_table_t, slots));
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, rets + (int32_t)offsetof(mx_rets_t, vals));
    uint8_t *loop = cc->hot.p;
    mx_x64_movsd_load(&cc->hot, MX_JIT_XMM_SCRATCH, MX_X64_RDX, 0);
    mx_x64_movsd_store(&cc->hot, MX_X64_RAX, 0, MX_JIT_XMM_SCRATCH);
    mx_x64_movsd_load(&cc->hot, MX_JIT_XMM_SCRATCH, MX_X64_RDX, 8);
    mx_x64_movsd_store(&cc->hot, MX_X64_RAX, 8, MX_JIT_XMM_SCRATCH);
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RDX, 16);
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, 16);
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, loop);
    mx_x64_patch(empty, cc->hot.p);
}

void mx_jit_unpack(mx_jit_cc_t *cc) {
    const mx_code_unpack_t *op = (const void *)cc->ip;
    if (op->has_n || op->is_kept) {
        mx_jit_flush(cc);
        mx_jit_call_rt(cc, &cc->hot, MX_JIT_SLOT_UNPACK, MX_HOP_UNPACK);
        mx_jit_drop_caller_saved(cc);
        mx_x64_test8_al(&cc->hot);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, mx_jit_exit_stub(cc));
    } else {
        mx_x64_reg_t t = mx_jit_use_g(cc, op->pack);
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_UNPACK);
        mx_x64_test8_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, akind) + 1, MX_TABLE_TRACK >> 8);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
        mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
        mx_jit_copy_rets(cc, t, stub);
        mx_jit_slow_join(cc);
    }
}


#include "cc.h"

uint8_t *mx_jit_intrinsic_stub(mx_jit_cc_t *cc) {
    uint8_t *stub = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_jit_fast_seq(cc);
    return stub;
}

void mx_jit_fast_seq(mx_jit_cc_t *cc) {
    mx_jit_call_rt(cc, &cc->cold, MX_JIT_SLOT_CALL_FAST, MX_HOP_CALL_FAST);
    mx_x64_test_rr(&cc->cold, MX_X64_RAX, MX_X64_RAX);
    uint8_t *none = mx_jit_label(&cc->cold, MX_X64_CC_E);
    mx_x64_jmp_m(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_patch(none, cc->cold.p);
    mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_FFI);
}

uint32_t mx_jit_intrinsic_done(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_kind_t kind) {
    if (rec->want == MX_IR_WANT_MULTI) {
        int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
        int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
        const mx_code_arg_t arg = { .value = cc->frame, .tag = 0 };
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
        mx_x64_store16_i(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), kind);
        mx_jit_store_arg(cc, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val), &arg, MX_X64_RCX);
        mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 1);
        mx_jit_drop(cc, cc->frame);
        return mx_jit_goto_multi(cc, rec);
    } else {
        uint64_t key = (UINT64_C(2) << 48) | kind;
        uint8_t *code = mx_run_cache_find(&rec->cache, key);
        if (code == NULL) {
            code = mx_version_values(cc->vm, rec, &kind, 1, false)->code;
            mx_run_rec_put(cc->vm, rec, key, code);
        }
        return mx_jit_goto_code(cc, rec, code);
    }
}

mx_jit_way_t mx_jit_inext_way(const mx_resume_t *rec) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        uint64_t flags = key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED);
        mx_kind_t k0 = (mx_kind_t)key;
        mx_kind_t k1 = (mx_kind_t)(key >> 16);
        if (code != NULL && mx_jit_key_len(key) == 3 && flags == MX_RUN_KEY_RESUMED && k0 == MX_KIND_INT && k1 != MX_KIND_NIL) {
            return (mx_jit_way_t) { .code = code, .kind = k1 };
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    return (mx_jit_way_t) { .code = NULL, .kind = MX_KIND_NIL };
}

uint32_t mx_jit_inext(mx_jit_cc_t *cc, mx_jit_way_t way) {
    const mx_code_call_t *call = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    const mx_resume_t *rec = call->rec;
    const mx_code_arg_t *a = &call->args[0];
    const mx_code_arg_t *b = &call->args[1];
    mx_x64_reg_t fn;
    if ((call->fn.tag & 1) == 0) {
        fn = mx_jit_use_g(cc, (uint32_t)call->fn.value);
    } else {
        fn = MX_X64_RAX;
    }
    mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)a->value);
    mx_x64_reg_t i = mx_jit_use_g(cc, (uint32_t)b->value);
    uint8_t *stub = mx_jit_intrinsic_stub(cc);
    if ((call->fn.tag & 1) == 0) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, call->ffi);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    mx_t *vm = cc->vm;
    mx_obj_t op = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_GET];
    mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    if (mx_obj_is_ffi(op) && mx_obj_get_ffi(op) == vm->meta_get.fn) {
        uint8_t *bare = mx_jit_label(&cc->hot, MX_X64_CC_E);
        int32_t ops_at = mx_jit_op_at(vm, MX_OP_GET);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op.val.bits);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, ops_at, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        mx_jit_no_meta_key(cc, t, MX_JIT_NONE, vm->meta_get.key.val.bits, stub);
        mx_x64_patch(bare, cc->hot.p);
    } else {
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    uint32_t out = rec->out;
    bool is_apart = a->value != out && a->value != out + 1 && b->value != out && b->value != out + 1;
    uint8_t *end = mx_run_cache_find(&rec->cache, (UINT64_C(3) << 48) | MX_RUN_KEY_RESUMED);
    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, i, MX_X64_RCX);
    if (end != NULL) {
        mx_x64_jcc(&cc->hot, MX_X64_CC_AE, cc->cold.p);
        mx_x64_test8_mi(&cc->cold, t, (int32_t)layout->table_int_hash.off, layout->table_int_hash.mask);
        mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
        mx_jit_cold_nil(cc, rec, out, end);
    } else {
        mx_x64_jcc(&cc->hot, MX_X64_CC_AE, stub);
    }
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, i);
    bool is_proven = cc->g[t].kind == way.kind;
    uint8_t *ways = cc->cold.p;
    bool has_way = false;
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t w = 0; w < MX_RESUME_WAYS && is_apart && !is_proven; w++) {
        mx_kind_t k0 = (mx_kind_t)key;
        mx_kind_t k1 = (mx_kind_t)(key >> 16);
        bool is_other = code != NULL && mx_jit_key_len(key) == 3 && (key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == MX_RUN_KEY_RESUMED && k0 == MX_KIND_INT && k1 != MX_KIND_NIL && k1 != way.kind;
        if (is_other && mx_jit_can_stitch(cc, code)) {
            mx_jit_drop(cc, out);
            mx_jit_drop(cc, out + 1);
            mx_x64_cmp32_ri(&cc->cold, MX_X64_RDX, k1);
            uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
            mx_x64_lea(&cc->cold, MX_X64_RCX, i, 1);
            mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(out), MX_X64_RCX);
            uint8_t *site = mx_jit_label_jmp(&cc->cold);
            mx_jit_push_pend(cc, code, site);
            mx_jit_pend_t *p = &cc->pend[cc->npend - 1];
            p->has_val = true;
            p->val_out = out + 1;
            p->val_kind = k1;
            mx_x64_patch(other, cc->cold.p);
            has_way = true;
        }
        if (w + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[w].key;
            code = rec->cache.more[w].code;
        } else {
            code = NULL;
        }
    }
    if (has_way) {
        mx_x64_jmp(&cc->cold, stub);
    } else {
        ways = stub;
    }
    if (is_proven) {
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
        mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    } else {
        mx_jit_want_typed(cc, t, way.kind);
        mx_jit_inext_elem(cc, t, way.kind, ways, stub);
    }
    if (way.kind == MX_KIND_FLOAT) {
        uint32_t d = mx_jit_def_x(cc, rec->out + 1);
        mx_x64_movsd_load(&cc->hot, d, MX_X64_RAX, 0);
    } else {
        mx_x64_reg_t d = mx_jit_def_g(cc, rec->out + 1);
        mx_x64_load(&cc->hot, d, MX_X64_RAX, 0);
    }
    mx_x64_reg_t next = mx_jit_def_g(cc, rec->out);
    mx_x64_lea(&cc->hot, next, i, 1);
    return mx_jit_goto_code(cc, rec, way.code);
}

void mx_jit_inext_elem(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *ways, uint8_t *stub) {
    int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    bool has_way = ways != stub;
    uint8_t *other = cc->cold.p;
    mx_x64_test8_mi(&cc->cold, t, akind_at + 1, MX_TABLE_TRACK >> 8);
    uint8_t *typed = mx_jit_label(&cc->cold, MX_X64_CC_E);
    mx_x64_shift_i(&cc->cold, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
    mx_x64_alu_rm(&cc->cold, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_cmp16_mi(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), kind);
    uint8_t *diff = mx_jit_label(&cc->cold, MX_X64_CC_NE);
    mx_x64_lea(&cc->cold, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
    uint8_t *back = mx_jit_label_jmp(&cc->cold);
    mx_x64_patch(diff, cc->cold.p);
    if (has_way) {
        mx_x64_movzx16(&cc->cold, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind));
        mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
    }
    mx_x64_jmp(&cc->cold, ways);
    mx_x64_patch(typed, cc->cold.p);
    if (has_way) {
        mx_x64_movzx16(&cc->cold, MX_X64_RDX, t, akind_at);
        mx_x64_shift_i(&cc->cold, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
        mx_x64_alu_rm(&cc->cold, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
        mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RAX, 0);
    }
    mx_x64_jmp(&cc->cold, ways);
    mx_x64_cmp16_mi(&cc->hot, t, akind_at, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, other);
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_patch(back, cc->hot.p);
}

uint32_t mx_jit_next(mx_jit_cc_t *cc, uint8_t *code, mx_kind_t k0, mx_kind_t k1) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    const mx_code_arg_t *a = &op->args[0];
    const mx_code_arg_t *b = &op->args[1];
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    mx_x64_reg_t fn;
    if ((op->fn.tag & 1) == 0) {
        fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
    } else {
        fn = MX_X64_RAX;
    }
    mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)a->value);
    mx_kind_t key_kind = (mx_kind_t)(b->tag >> 1);
    bool is_walk = (b->tag & 1) == 0 && key_kind != MX_KIND_NIL && key_kind != MX_KIND_INT;
    mx_x64_reg_t k;
    if (is_walk) {
        k = mx_jit_use_g(cc, (uint32_t)b->value);
    } else {
        k = MX_JIT_NONE;
    }
    uint32_t tabs = cc->off + (uint32_t)a->value;
    uint8_t wcur = MX_JIT_NONE;
    uint8_t wend = MX_JIT_NONE;
    bool is_fresh = false;
    if (is_walk) {
        wcur = mx_jit_find(cc->g, 16, mx_jit_walk_cur(tabs));
        wend = mx_jit_find(cc->g, 16, mx_jit_walk_end(tabs));
        if (wcur != MX_JIT_NONE && wend != MX_JIT_NONE && cc->g[wcur].bits == 0 && cc->g[wend].bits == UINT64_MAX) {
            cc->g[wcur].is_pinned = true;
            cc->g[wend].is_pinned = true;
        } else {
            mx_jit_make_walk(cc, tabs);
            wcur = mx_jit_find(cc->g, 16, mx_jit_walk_cur(tabs));
            wend = mx_jit_find(cc->g, 16, mx_jit_walk_end(tabs));
            is_fresh = true;
        }
    }
    uint8_t *stub = mx_jit_intrinsic_stub(cc);
    if ((op->fn.tag & 1) == 0) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    if (is_fresh) {
        mx_jit_walk_load(cc, &cc->hot, t, wcur, wend);
    }
    uint8_t *fast_done;
    if (is_walk) {
        uint8_t *slow = mx_jit_walk_cursor(cc, t, wcur, wend, k, key_kind, k0, k1);
        fast_done = mx_jit_label_jmp(&cc->hot);
        mx_x64_patch(slow, cc->hot.p);
    } else {
        fast_done = NULL;
    }
    mx_jit_load_arg(cc, MX_X64_RDX, b);
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
    mx_x64_mov_ri(&cc->hot, MX_X64_RCX, (uint64_t)(mx_kind_t)(b->tag >> 1));
    mx_jit_call_next(cc);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
    uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    uint8_t *end = mx_run_cache_find(&rec->cache, (UINT64_C(3) << 48) | MX_RUN_KEY_RESUMED);
    mx_x64_patch(other, cc->cold.p);
    if (end != NULL) {
        mx_x64_cmp32_ri(&cc->cold, MX_X64_RAX, 2);
        mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
        mx_jit_cold_nil(cc, rec, rec->out, end);
    } else {
        mx_x64_jmp(&cc->cold, stub);
    }
    uint8_t *redo = cc->cold.p;
    mx_jit_fast_seq(cc);
    uint8_t *mismatch = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_x64_store32_i(&cc->cold, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len)), 2);
    mx_jit_ways_stub(cc, rec, MX_X64_RSP, 0, redo);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RSP, kind_at, k0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, mismatch);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RSP, (int32_t)sizeof(mx_obj_t) + kind_at, k1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, mismatch);
    if (is_walk) {
        mx_jit_walk_load(cc, &cc->hot, t, wcur, wend);
    }
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RSP, val_at);
    mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RSP, (int32_t)sizeof(mx_obj_t) + val_at);
    if (fast_done != NULL) {
        mx_x64_patch(fast_done, cc->hot.p);
    }
    if (k1 == MX_KIND_FLOAT) {
        uint32_t x = mx_jit_def_x(cc, rec->out + 1);
        mx_x64_movq_xr(&cc->hot, x, MX_X64_RDX);
    } else {
        mx_x64_reg_t d = mx_jit_def_g(cc, rec->out + 1);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RDX);
    }
    if (k0 == MX_KIND_FLOAT) {
        uint32_t x = mx_jit_def_x(cc, rec->out);
        mx_x64_movq_xr(&cc->hot, x, MX_X64_RAX);
    } else {
        mx_x64_reg_t d = mx_jit_def_g(cc, rec->out);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
    }
    return mx_jit_goto_code(cc, rec, code);
}

void mx_jit_walk_load(mx_jit_cc_t *cc, mx_x64_t *a, mx_x64_reg_t t, mx_x64_reg_t wcur, mx_x64_reg_t wend) {
    _Static_assert(sizeof(mx_table_entry_t) == 24, "walk scales entries by three words");
    mx_x64_load(a, wend, t, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_jit_hash_size(&cc->vm->jit.layout, a, MX_X64_RCX, t);
    mx_x64_mov_ri(a, MX_X64_RAX, MX_TABLE_HASH_MIN_CAP);
    mx_x64_shl32_cl(a, MX_X64_RAX);
    mx_x64_load(a, wcur, t, (int32_t)offsetof(mx_obj_table_t, hidden));
    mx_x64_mov_rr(a, MX_X64_RDX, wend);
    mx_x64_test_rr(a, MX_X64_RDX, MX_X64_RDX);
    uint8_t *none = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_test_rr(a, wcur, wcur);
    uint8_t *unset = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, wcur, MX_X64_RAX);
    uint8_t *past = mx_jit_label(a, MX_X64_CC_A);
    mx_x64_lea_x2(a, MX_X64_RAX, MX_X64_RAX, MX_X64_RAX, 0);
    mx_x64_lea_x(a, wend, MX_X64_RDX, MX_X64_RAX, 0);
    mx_x64_lea_x2(a, MX_X64_RCX, wcur, wcur, 0);
    mx_x64_lea_x(a, wcur, MX_X64_RDX, MX_X64_RCX, 0);
    uint8_t *done = mx_jit_label_jmp(a);
    mx_x64_patch(none, a->p);
    mx_x64_patch(unset, a->p);
    mx_x64_patch(past, a->p);
    mx_x64_mov_ri(a, wcur, (uint64_t)(uintptr_t)(cc->vm->jit.blank + sizeof(mx_table_entry_t)));
    mx_x64_mov_rr(a, wend, wcur);
    mx_x64_patch(done, a->p);
}

uint8_t *mx_jit_walk_cursor(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t wcur, mx_x64_reg_t wend, mx_x64_reg_t k, mx_kind_t key_kind, mx_kind_t k0, mx_kind_t k1) {
    int32_t entry = (int32_t)sizeof(mx_table_entry_t);
    int32_t key_kind_at = (int32_t)offsetof(mx_table_entry_t, key_kind) - entry;
    int32_t val_kind_at = (int32_t)offsetof(mx_table_entry_t, val_kind) - entry;
    uint8_t *fail = cc->cold.p;
    uint8_t *site = mx_jit_label_jmp(&cc->cold);
    mx_x64_cmp_mr(&cc->hot, wcur, (int32_t)offsetof(mx_table_entry_t, key) - entry, k);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
    mx_x64_cmp16_mi(&cc->hot, wcur, key_kind_at, key_kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
    mx_x64_mov_rr(&cc->hot, MX_X64_RCX, wcur);
    uint8_t *loop = cc->hot.p;
    mx_x64_lea(&cc->hot, MX_X64_RAX, MX_X64_RCX, (MX_JIT_WALK_SKIP + 1) * entry);
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, wend);
    mx_x64_jcc(&cc->hot, MX_X64_CC_A, cc->cold.p);
    mx_x64_alu_rr(&cc->cold, MX_X64_ALU_CMP, MX_X64_RCX, wend);
    mx_x64_jcc(&cc->cold, MX_X64_CC_AE, fail);
    mx_x64_alu_ri(&cc->cold, MX_X64_ALU_ADD, MX_X64_RCX, entry);
    mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, key_kind_at, MX_KIND_NIL);
    mx_x64_lea(&cc->cold, MX_X64_RAX, MX_X64_RCX, entry);
    mx_x64_mov_rr(&cc->cold, MX_X64_RDX, MX_X64_RCX);
    mx_x64_cmov(&cc->cold, MX_X64_CC_E, MX_X64_RDX, MX_X64_RAX);
    mx_x64_alu_rr(&cc->cold, MX_X64_ALU_CMP, MX_X64_RCX, wend);
    mx_x64_cmov(&cc->cold, MX_X64_CC_B, MX_X64_RCX, MX_X64_RDX);
    uint8_t *near_end = mx_jit_label_jmp(&cc->cold);
    for (int32_t i = MX_JIT_WALK_SKIP; i > 0; i--) {
        mx_x64_lea(&cc->hot, MX_X64_RDX, MX_X64_RCX, i * entry);
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, i * entry + key_kind_at, MX_KIND_NIL);
        mx_x64_cmov(&cc->hot, MX_X64_CC_NE, MX_X64_RAX, MX_X64_RDX);
    }
    mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RAX);
    mx_x64_patch(near_end, cc->hot.p);
    _Static_assert(offsetof(mx_table_entry_t, val_kind) == offsetof(mx_table_entry_t, key_kind) + sizeof(mx_kind_t), "kinds are adjacent");
    mx_x64_cmp32_mi(&cc->hot, MX_X64_RCX, key_kind_at, (int32_t)(((uint32_t)k1 << 16) | k0));
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, cc->cold.p);
    mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, key_kind_at, MX_KIND_NIL);
    mx_x64_jcc(&cc->cold, MX_X64_CC_E, loop);
    mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, val_kind_at, MX_KIND_NIL);
    mx_x64_jcc(&cc->cold, MX_X64_CC_E, loop);
    mx_x64_jmp(&cc->cold, fail);
    mx_x64_mov_rr(&cc->hot, wcur, MX_X64_RCX);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key) - entry);
    mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val) - entry);
    return site;
}

uint32_t mx_jit_assert(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    const mx_code_arg_t *a = &op->args[0];
    mx_kind_t ka = (mx_kind_t)(a->tag >> 1);
    bool is_lit_arg = (a->tag & 1) != 0;
    if (ka == MX_KIND_NIL || (ka == MX_KIND_BOOLEAN && is_lit_arg && a->value == 0)) {
        return UINT32_MAX;
    } else {
        bool is_lit = (op->fn.tag & 1) != 0;
        bool is_test = ka == MX_KIND_BOOLEAN && !is_lit_arg;
        mx_x64_reg_t fn;
        if (!is_lit) {
            fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
        } else {
            fn = MX_X64_RAX;
        }
        mx_x64_reg_t v;
        if (is_test) {
            v = mx_jit_use_g(cc, (uint32_t)a->value);
        } else {
            v = MX_X64_RAX;
        }
        if (!is_lit || is_test) {
            uint8_t *stub = mx_jit_intrinsic_stub(cc);
            if (!is_lit) {
                mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            }
            if (is_test) {
                mx_x64_test_rr(&cc->hot, v, v);
                mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
            }
        }
        if (rec->want == 1) {
            mx_jit_move_arg(cc, rec->out, a);
            return mx_jit_intrinsic_done(cc, rec, ka);
        } else {
            uint64_t key = (UINT64_C(1) << 48) | MX_RUN_KEY_RESUMED;
            uint8_t *code = mx_run_cache_find(&rec->cache, key);
            if (code == NULL) {
                code = mx_version_values(cc->vm, rec, NULL, 0, true)->code;
                mx_run_rec_put(cc->vm, rec, key, code);
            }
            return mx_jit_goto_code(cc, rec, code);
        }
    }
}

uint32_t mx_jit_pairs(mx_jit_cc_t *cc, bool is_ipairs) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    const mx_code_arg_t *a = &op->args[0];
    uint32_t want = rec->want;
    mx_kind_t kinds[MX_JIT_WANT_MAX];
    for (uint32_t i = 0; i < want; i++) {
        kinds[i] = MX_KIND_NIL;
    }
    kinds[0] = MX_KIND_FFI;
    kinds[1] = (mx_kind_t)(a->tag >> 1);
    if (is_ipairs) {
        kinds[2] = MX_KIND_INT;
    }
    uint64_t shape = mx_version_kinds_key(kinds, want);
    if (shape == 0) {
        return UINT32_MAX;
    } else {
        uint64_t key = shape | MX_RUN_KEY_RESUMED;
        uint8_t *code = mx_run_cache_find(&rec->cache, key);
        if (code == NULL) {
            code = mx_version_values(cc->vm, rec, kinds, want, true)->code;
            mx_run_rec_put(cc->vm, rec, key, code);
        }
        bool is_lit = (op->fn.tag & 1) != 0;
        mx_x64_reg_t fn;
        if (!is_lit) {
            fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
        } else {
            fn = MX_X64_RAX;
        }
        mx_x64_reg_t t;
        if (!is_ipairs) {
            t = mx_jit_use_g(cc, (uint32_t)a->value);
        } else {
            t = MX_X64_RAX;
        }
        if (!is_lit || !is_ipairs) {
            uint8_t *stub = mx_jit_intrinsic_stub(cc);
            if (!is_lit) {
                mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            }
            if (!is_ipairs) {
                mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            }
        }
        mx_ffi_t *iter;
        if (is_ipairs) {
            iter = mx_ffi_base_inext;
        } else {
            iter = mx_ffi_base_next;
        }
        uint32_t out = rec->out;
        mx_jit_move_arg(cc, out + 1, a);
        mx_jit_unpin(cc);
        mx_jit_move_i(cc, out, mx_obj_of_ffi(iter).val.bits);
        mx_jit_unpin(cc);
        for (uint32_t i = 2; i < want; i++) {
            mx_jit_move_i(cc, out + i, 0);
            mx_jit_unpin(cc);
        }
        return mx_jit_goto_code(cc, rec, code);
    }
}

mx_jit_pair_way_t mx_jit_next_way(const mx_resume_t *rec) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        mx_kind_t k0 = (mx_kind_t)key;
        mx_kind_t k1 = (mx_kind_t)(key >> 16);
        if (code != NULL && mx_jit_key_len(key) == 3 && (key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == MX_RUN_KEY_RESUMED && k0 != MX_KIND_NIL && k1 != MX_KIND_NIL) {
            return (mx_jit_pair_way_t) { .code = code, .k0 = k0, .k1 = k1 };
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    return (mx_jit_pair_way_t) {};
}

bool mx_jit_is_setmeta(const mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    const mx_code_arg_t *a = &op->args[0];
    const mx_code_arg_t *b = &op->args[1];
    bool is_fn = (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && ((op->fn.tag & 1) == 0 || op->fn.value == op->ffi);
    bool is_tables = op->n == 2 && !op->is_spread && (a->tag & 1) == 0 && (b->tag & 1) == 0 && (mx_kind_t)(a->tag >> 1) == cc->vm->kinds.table && (mx_kind_t)(b->tag >> 1) == cc->vm->kinds.table;
    bool is_value = rec->kind == MX_RESUME_VALUES && !rec->has_cell_out && (rec->want <= 1 || rec->want == MX_IR_WANT_MULTI);
    return op->fast == mx_ffi_base_setmetatable_fast && is_fn && is_tables && (is_value || (rec->kind == MX_RESUME_RETURN && mx_jit_can_return_inline(cc)));
}

uint32_t mx_jit_setmeta(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    const mx_jit_bit_t *barrier = &cc->vm->jit.layout.head_barrier;
    const mx_code_arg_t *a = &op->args[0];
    bool is_new = cc->snug.abs == cc->off + (uint32_t)a->value;
    cc->snug.abs = UINT32_MAX;
    mx_x64_reg_t fn;
    if ((op->fn.tag & 1) == 0) {
        fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
    } else {
        fn = MX_X64_RAX;
    }
    uint32_t deferred = mx_jit_defer_of(cc, cc->off + (uint32_t)a->value);
    mx_x64_reg_t t;
    int32_t meta_at;
    if (deferred == MX_JIT_DEFER_MAX) {
        t = mx_jit_use_g(cc, (uint32_t)a->value);
        meta_at = (int32_t)offsetof(mx_obj_table_t, meta);
    } else {
        t = MX_X64_RSP;
        meta_at = mx_jit_defer_at(deferred) + (int32_t)(MX_TABLE_SNUG_FIELDS * sizeof(uint64_t));
    }
    mx_x64_reg_t m = mx_jit_use_g(cc, (uint32_t)op->args[1].value);
    uint8_t *stub = mx_jit_intrinsic_stub(cc);
    if ((op->fn.tag & 1) == 0) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    if (!is_new && deferred == MX_JIT_DEFER_MAX) {
        mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    if (deferred == MX_JIT_DEFER_MAX) {
        mx_x64_test8_mi(&cc->hot, t, (int32_t)barrier->off, barrier->mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, m);
    mx_x64_mov_ri(&cc->hot, MX_X64_RDX, mx_lua_of(cc->vm)->meta_keys[MX_LUA_META_KEY_GC].val.bits);
    mx_jit_call_probe(cc, &cc->hot, MX_JIT_SLOT_PROBE);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_store(&cc->hot, t, meta_at, m);
    if (deferred != MX_JIT_DEFER_MAX) {
        cc->defers[deferred].has_meta = true;
    }
    if (rec->kind == MX_RESUME_RETURN) {
        return mx_jit_return_inline(cc, a);
    } else if (rec->want == 0) {
        uint64_t key = (UINT64_C(1) << 48) | MX_RUN_KEY_RESUMED;
        uint8_t *code = mx_run_cache_find(&rec->cache, key);
        if (code == NULL) {
            code = mx_version_values(cc->vm, rec, NULL, 0, true)->code;
            mx_run_rec_put(cc->vm, rec, key, code);
        }
        return mx_jit_goto_code(cc, rec, code);
    } else {
        uint32_t out;
        if (rec->want == MX_IR_WANT_MULTI) {
            out = cc->frame;
        } else {
            out = rec->out;
        }
        mx_jit_move_arg(cc, out, a);
        return mx_jit_intrinsic_done(cc, rec, cc->vm->kinds.table);
    }
}

uint32_t mx_jit_intrinsic(mx_jit_cc_t *cc) {
    if (mx_jit_is_setmeta(cc)) {
        return mx_jit_setmeta(cc);
    } else {
        cc->snug.abs = UINT32_MAX;
        if (mx_jit_is_pack(cc)) {
            return mx_jit_pack(cc);
        } else if (mx_jit_is_unpack(cc)) {
            return mx_jit_unpack_table(cc);
        } else {
            return mx_jit_intrinsic_plain(cc);
        }
    }
}

bool mx_jit_is_pack(const mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    bool is_fn = (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && ((op->fn.tag & 1) == 0 || op->fn.value == op->ffi);
    bool is_value = rec->kind == MX_RESUME_VALUES && !rec->has_cell_out && (rec->want == 1 || rec->want == MX_IR_WANT_MULTI);
    bool is_rest = op->is_spread && op->n == 0;
    bool is_list = op->fast == mx_prim_list_fast && is_rest;
    bool is_counted = op->fast == mx_ffi_table_pack_fast && (is_rest || (!op->is_spread && op->n <= MX_TABLE_INLINE_ARRAY));
    return MX_GC_STRESS == 0 && is_fn && is_value && (is_list || is_counted);
}

uint32_t mx_jit_pack(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    if ((op->fn.tag & 1) == 0) {
        mx_x64_reg_t fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
        uint8_t *stub = mx_jit_intrinsic_stub(cc);
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    for (uint32_t i = 0; i < op->n; i++) {
        int32_t at = (int32_t)(i * sizeof(mx_obj_t));
        mx_x64_store_i32(&cc->hot, MX_X64_RSP, at + (int32_t)offsetof(mx_obj_t, kind), (mx_kind_t)(op->args[i].tag >> 1));
        mx_jit_store_arg(cc, MX_X64_RSP, at + (int32_t)offsetof(mx_obj_t, val), &op->args[i], MX_X64_RAX);
    }
    mx_jit_flush(cc);
    uint8_t *slow = cc->cold.p;
    mx_jit_fast_seq(cc);
    if (op->is_spread) {
        mx_x64_load(&cc->hot, MX_X64_RSI, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals)));
        mx_x64_load32(&cc->hot, MX_X64_RDI, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len)));
    } else {
        mx_x64_mov_rr(&cc->hot, MX_X64_RSI, MX_X64_RSP);
        mx_x64_mov_ri(&cc->hot, MX_X64_RDI, op->n);
    }
    mx_jit_pack_call(cc, op->fast == mx_ffi_table_pack_fast, slow);
    uint32_t out;
    if (rec->want == MX_IR_WANT_MULTI) {
        out = cc->frame;
    } else {
        out = rec->out;
    }
    mx_x64_reg_t d = mx_jit_def_g(cc, out);
    mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
    return mx_jit_intrinsic_done(cc, rec, cc->vm->kinds.table);
}

bool mx_jit_is_unpack(const mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    const mx_code_arg_t *a = &op->args[0];
    bool is_fn = (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && ((op->fn.tag & 1) == 0 || op->fn.value == op->ffi);
    bool is_multi = rec->kind == MX_RESUME_VALUES && rec->want == MX_IR_WANT_MULTI;
    return op->fast == mx_ffi_table_unpack_fast && is_fn && is_multi && op->n == 1 && !op->is_spread && (a->tag & 1) == 0 && (mx_kind_t)(a->tag >> 1) == cc->vm->kinds.table;
}

uint32_t mx_jit_unpack_table(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    mx_x64_reg_t fn;
    if ((op->fn.tag & 1) == 0) {
        fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
    } else {
        fn = MX_X64_RAX;
    }
    mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)op->args[0].value);
    uint8_t *stub = mx_jit_intrinsic_stub(cc);
    if ((op->fn.tag & 1) == 0) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_test8_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, akind) + 1, MX_TABLE_TRACK >> 8);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, len));
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_jcc(&cc->hot, MX_X64_CC_A, stub);
    mx_jit_copy_rets(cc, t, stub);
    return mx_jit_goto_multi(cc, op->rec);
}

uint32_t mx_jit_goto_multi(mx_jit_cc_t *cc, const mx_resume_t *rec) {
    uint64_t key = 1 | MX_RUN_KEY_RESUMED;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(cc->vm, rec, NULL, 0, true)->code;
        mx_run_rec_put(cc->vm, rec, key, code);
    }
    return mx_jit_goto_code(cc, rec, code);
}

uint32_t mx_jit_intrinsic_plain(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t n = op->n;
    mx_ffi_fast_t *fast = op->fast;
    const mx_code_arg_t *a = &op->args[0];
    const mx_code_arg_t *b = &op->args[1];
    bool is_lit = (op->fn.tag & 1) != 0;
    bool is_plain = !op->is_spread && (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && (!is_lit || op->fn.value == op->ffi) && rec->kind == MX_RESUME_VALUES && !rec->has_cell_out && n != 0;
    bool is_walk = is_plain && rec->want == 2 && n == 2 && (a->tag & 1) == 0 && (b->tag & 1) == 0 && (mx_kind_t)(a->tag >> 1) == cc->vm->kinds.table;
    mx_jit_way_t inext;
    if (is_walk && fast == mx_ffi_base_inext_fast && (mx_kind_t)(b->tag >> 1) == MX_KIND_INT) {
        inext = mx_jit_inext_way(rec);
    } else {
        inext = (mx_jit_way_t) {};
    }
    mx_jit_pair_way_t next;
    if (is_walk && fast == mx_ffi_base_next_fast) {
        next = mx_jit_next_way(rec);
    } else {
        next = (mx_jit_pair_way_t) {};
    }
    bool is_pairs = is_plain && fast == mx_ffi_base_pairs_fast && (a->tag & 1) == 0 && (mx_kind_t)(a->tag >> 1) == cc->vm->kinds.table;
    bool is_ipairs = fast == mx_ffi_base_ipairs_fast;
    bool is_select = op->is_spread && fast == mx_ffi_base_select_fast && (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && (!is_lit || op->fn.value == op->ffi) && rec->kind == MX_RESUME_VALUES && !rec->has_cell_out && rec->want == 1 && n != 0;
    uint32_t select;
    if (is_select) {
        select = mx_jit_select(cc);
    } else {
        select = UINT32_MAX;
    }
    if (select != UINT32_MAX) {
        return select;
    } else if (!is_plain) {
        return UINT32_MAX;
    } else if (inext.code != NULL) {
        return mx_jit_inext(cc, inext);
    } else if (next.code != NULL) {
        return mx_jit_next(cc, next.code, next.k0, next.k1);
    } else if (fast == mx_ffi_base_assert_fast && rec->want <= 1) {
        return mx_jit_assert(cc);
    } else if ((is_pairs || is_ipairs) && rec->want >= 2 && rec->want <= MX_JIT_WANT_MAX) {
        return mx_jit_pairs(cc, is_ipairs);
    } else if (rec->want != 1 && rec->want != MX_IR_WANT_MULTI) {
        return UINT32_MAX;
    } else {
        return mx_jit_intrinsic_one(cc);
    }
}

mx_kind_t mx_jit_select_kind(const mx_resume_t *rec) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        if (code != NULL && mx_jit_key_len(key) == 2 && (mx_kind_t)key != MX_KIND_NIL) {
            return (mx_kind_t)key;
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    return MX_KIND_NIL;
}

bool mx_jit_is_count_arg(const mx_code_arg_t *arg) {
    if ((arg->tag & 1) == 0 || (mx_kind_t)(arg->tag >> 1) != MX_KIND_STRING) {
        return false;
    } else {
        return mx_obj_get_string(mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = arg->value }))->buf[0] == '#';
    }
}

void mx_jit_select_at(mx_jit_cc_t *cc, const mx_code_arg_t *a, mx_x64_reg_t i, uint8_t *stub) {
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
    if ((a->tag & 1) != 0) {
        mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, (int32_t)a->value);
        mx_x64_jcc(&cc->hot, MX_X64_CC_B, stub);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
        mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, (int32_t)((a->value - 1) * sizeof(mx_obj_t)));
    } else {
        mx_x64_lea(&cc->hot, MX_X64_RAX, i, -1);
        mx_x64_load32(&cc->hot, MX_X64_RCX, MX_X64_R12, len_at);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_AE, stub);
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
        mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, MX_X64_R12, vals_at);
    }
}

uint32_t mx_jit_select(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t n = op->n;
    const mx_code_arg_t *a = &op->args[0];
    bool is_lit = (op->fn.tag & 1) != 0;
    bool is_count = mx_jit_is_count_arg(a);
    bool is_lit_index = (a->tag & 1) != 0;
    mx_kind_t kind;
    if (!is_count && n == 1 && (mx_kind_t)(a->tag >> 1) == MX_KIND_INT && (!is_lit_index || (a->value >= 1 && a->value <= MX_RUN_SMALL))) {
        kind = mx_jit_select_kind(rec);
    } else {
        kind = MX_KIND_NIL;
    }
    if (!is_count && kind == MX_KIND_NIL) {
        return UINT32_MAX;
    } else {
        int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
        mx_x64_reg_t fn;
        if (!is_lit) {
            fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
        } else {
            fn = MX_X64_RAX;
        }
        mx_x64_reg_t i;
        if (!is_count && !is_lit_index) {
            i = mx_jit_use_g(cc, (uint32_t)a->value);
        } else {
            i = MX_X64_RAX;
        }
        uint8_t *stub = mx_jit_intrinsic_stub(cc);
        if (!is_lit) {
            mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        }
        if (is_count) {
            mx_x64_reg_t d = mx_jit_def_g(cc, rec->out);
            mx_x64_load32(&cc->hot, d, MX_X64_R12, len_at);
            if (n > 1) {
                mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, d, (int32_t)(n - 1));
            }
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else {
            mx_jit_select_at(cc, a, i, stub);
            uint8_t *miss;
            if (is_lit_index || a->value != rec->out) {
                miss = mx_jit_select_ways(cc, rec, kind, stub);
            } else {
                miss = stub;
            }
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), kind);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
            if (kind == MX_KIND_FLOAT) {
                uint32_t d = mx_jit_def_x(cc, rec->out);
                mx_x64_movsd_load(&cc->hot, d, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            } else {
                mx_x64_reg_t d = mx_jit_def_g(cc, rec->out);
                mx_x64_load(&cc->hot, d, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            }
            return mx_jit_intrinsic_done(cc, rec, kind);
        }
    }
}

uint8_t *mx_jit_select_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_kind_t kind, uint8_t *stub) {
    uint8_t *ways = cc->cold.p;
    bool has_way = false;
    mx_kind_t done[MX_RESUME_WAYS];
    uint32_t ndone = 0;
    uint64_t key = rec->cache.key;
    uint8_t *seen = rec->cache.code;
    for (uint32_t w = 0; w < MX_RESUME_WAYS; w++) {
        mx_kind_t k = (mx_kind_t)key;
        bool is_new = seen != NULL && mx_jit_key_len(key) == 2 && k != MX_KIND_NIL && k != kind;
        for (uint32_t d = 0; d < ndone; d++) {
            is_new = is_new && done[d] != k;
        }
        uint8_t *code;
        if (is_new) {
            done[ndone] = k;
            ndone += 1;
            code = mx_run_cache_find(&rec->cache, (UINT64_C(2) << 48) | k);
            if (code == NULL) {
                code = mx_version_values(cc->vm, rec, &k, 1, false)->code;
                mx_run_rec_put(cc->vm, rec, (UINT64_C(2) << 48) | k, code);
            }
        } else {
            code = NULL;
        }
        if (mx_jit_can_stitch(cc, code)) {
            if (!has_way) {
                mx_jit_drop(cc, rec->out);
            }
            mx_x64_cmp16_mi(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), k);
            uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
            mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            uint8_t *site = mx_jit_label_jmp(&cc->cold);
            mx_jit_push_pend(cc, code, site);
            mx_jit_pend_t *p = &cc->pend[cc->npend - 1];
            p->has_val = true;
            p->val_out = rec->out;
            p->val_kind = k;
            mx_x64_patch(other, cc->cold.p);
            has_way = true;
        }
        if (w + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[w].key;
            seen = rec->cache.more[w].code;
        } else {
            seen = NULL;
        }
    }
    if (has_way) {
        mx_x64_jmp(&cc->cold, stub);
        return ways;
    } else {
        return stub;
    }
}

void mx_jit_slice(mx_jit_cc_t *cc, uint32_t out) {
    const mx_code_call_t *op = (const void *)cc->ip;
    mx_jit_flush(cc);
    mx_jit_load_arg(cc, MX_X64_RDX, &op->args[1]);
    if (op->n == 3) {
        mx_jit_load_arg(cc, MX_X64_RCX, &op->args[2]);
    } else {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, UINT64_MAX);
    }
    mx_jit_load_arg(cc, MX_X64_RSI, &op->args[0]);
    mx_x64_mov_rr(&cc->hot, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)mx_jit_rt_slice);
    mx_x64_call_r(&cc->hot, MX_X64_RAX);
    mx_jit_drop_caller_saved(cc);
    mx_x64_reg_t d = mx_jit_def_g(cc, out);
    mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
}

uint32_t mx_jit_intrinsic_one(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t n = op->n;
    mx_ffi_fast_t *fast = op->fast;
    const mx_code_arg_t *a = &op->args[0];
    const mx_code_arg_t *b = &op->args[1];
    const mx_code_arg_t *c = &op->args[2];
    bool is_lit = (op->fn.tag & 1) != 0;
    mx_kind_t ka = (mx_kind_t)(a->tag >> 1);
    mx_kind_t kb = (mx_kind_t)(b->tag >> 1);
    bool a_reg = (a->tag & 1) == 0;
    bool b_reg = (b->tag & 1) == 0;
    uint32_t out;
    if (rec->want == MX_IR_WANT_MULTI) {
        out = cc->frame;
    } else {
        out = rec->out;
    }
    uint32_t ra = (uint32_t)a->value;
    uint32_t rb = (uint32_t)b->value;
    bool is_type = fast == mx_ffi_base_type_fast;
    bool is_sqrt = fast == mx_ffi_math_sqrt_fast && a_reg && mx_kind_is_number(ka);
    bool is_abs = fast == mx_ffi_math_abs_fast && a_reg && mx_kind_is_number(ka);
    bool is_floor = fast == mx_ffi_math_floor_fast && a_reg && mx_kind_is_number(ka);
    bool is_ceil = fast == mx_ffi_math_ceil_fast && a_reg && mx_kind_is_number(ka);
    bool is_len = fast == mx_ffi_string_len_fast && a_reg && ka == MX_KIND_STRING;
    bool is_byte = fast == mx_ffi_string_byte_fast && a_reg && ka == MX_KIND_STRING && n <= 2 && (n == 1 || kb == MX_KIND_INT);
    bool is_max = fast == mx_ffi_math_max_fast;
    bool is_min = fast == mx_ffi_math_min_fast;
    bool is_pick = (is_max || is_min) && n == 2 && a_reg && b_reg && kb == ka && mx_kind_is_number(ka);
    bool is_str_id = fast == mx_ffi_base_tostring_fast && a_reg && ka == MX_KIND_STRING;
    bool is_int_str = fast == mx_ffi_base_tostring_fast && a_reg && ka == MX_KIND_INT && n == 1;
    bool is_rep = fast == mx_ffi_string_rep_fast && a_reg && ka == MX_KIND_STRING && n == 2 && kb == MX_KIND_INT && (b_reg || mx_jit_fits32(b->value));
    bool is_sub = fast == mx_ffi_string_sub_fast && a_reg && ka == MX_KIND_STRING && n == 3 && kb == MX_KIND_INT && b->value == c->value && b->tag == c->tag;
    bool is_slice = !is_sub && fast == mx_ffi_string_sub_fast && a_reg && ka == MX_KIND_STRING && kb == MX_KIND_INT && (n == 2 || (n == 3 && (mx_kind_t)(c->tag >> 1) == MX_KIND_INT));
    bool is_init = fast == mx_prim_forprep_initial_fast && n == 2 && ((ka == MX_KIND_INT && kb == MX_KIND_INT) || (ka == MX_KIND_FLOAT && mx_kind_is_number(kb)));
    bool is_limit = fast == mx_prim_forprep_limit_fast && n == 3 && ka == MX_KIND_INT && kb == MX_KIND_INT && (mx_kind_t)(c->tag >> 1) == MX_KIND_INT && (c->tag & 1) != 0 && (c->value == 1 || c->value == UINT64_MAX);
    if (!is_type && !is_sqrt && !is_abs && !is_floor && !is_ceil && !is_len && !is_byte && !is_pick && !is_str_id && !is_int_str && !is_rep && !is_sub && !is_slice && !is_init && !is_limit) {
        return UINT32_MAX;
    } else {
        mx_x64_reg_t fn;
        if (!is_lit) {
            fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
        } else {
            fn = MX_X64_RAX;
        }
        if (is_byte && n == 2 && b_reg) {
            mx_jit_use_g(cc, rb);
        }
        if ((is_sub || is_rep) && b_reg) {
            mx_jit_use_g(cc, rb);
        }
        if (is_pick && ka == MX_KIND_INT) {
            mx_jit_use_g(cc, rb);
        }
        if (is_pick && ka == MX_KIND_FLOAT) {
            mx_jit_use_x(cc, ra);
            mx_jit_use_x(cc, rb);
        } else if ((is_sqrt || is_floor || is_ceil) && ka == MX_KIND_FLOAT) {
            mx_jit_use_x(cc, ra);
        } else if (!is_type && !is_init && !is_limit && ka != MX_KIND_FLOAT) {
            mx_jit_use_g(cc, ra);
        }
        uint8_t *stub;
        if (!is_lit || (!is_init && !is_limit && !is_type && !is_slice)) {
            stub = mx_jit_intrinsic_stub(cc);
        } else {
            stub = NULL;
        }
        if (!is_lit) {
            mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op->ffi);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        }
        if (is_init || is_limit) {
            mx_jit_move_arg(cc, out, a);
            return mx_jit_intrinsic_done(cc, rec, ka);
        } else if (is_slice) {
            mx_jit_slice(cc, out);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_STRING);
        } else if (is_str_id) {
            mx_jit_move_r(cc, out, ra);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_STRING);
        } else if (is_rep) {
            mx_x64_reg_t s = mx_jit_use_g(cc, ra);
            mx_x64_mov_rr(&cc->hot, MX_X64_RAX, s);
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHR, MX_X64_RAX, 4);
            if (!b_reg) {
                mx_x64_alu_ri(&cc->hot, MX_X64_ALU_XOR, MX_X64_RAX, (int32_t)b->value);
            } else {
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_XOR, MX_X64_RAX, mx_jit_use_g(cc, rb));
            }
            mx_x64_and32_ri(&cc->hot, MX_X64_RAX, (int32_t)(sizeof(cc->vm->rep_cache) / sizeof(cc->vm->rep_cache[0]) - 1));
            mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RAX);
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RCX, 1);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_ADD, MX_X64_RCX, MX_X64_RAX);
            mx_x64_lea_x(&cc->hot, MX_X64_RCX, MX_X64_R12, MX_X64_RCX, (int32_t)offsetof(mx_t, rep_cache));
            mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_rep_cache_t, src), s);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            if (!b_reg) {
                mx_x64_cmp_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_rep_cache_t, count), (int32_t)b->value);
            } else {
                mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_rep_cache_t, count), mx_jit_use_g(cc, rb));
            }
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RCX, (int32_t)offsetof(mx_rep_cache_t, out));
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_STRING);
        } else if (is_int_str) {
            mx_jit_int_str(cc, MX_X64_RAX, mx_jit_use_g(cc, ra), stub);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_STRING);
        } else if (is_sub) {
            const mx_jit_bit_t *rope = &cc->vm->jit.layout.str_rope;
            mx_x64_reg_t s = mx_jit_use_g(cc, ra);
            mx_x64_test8_mi(&cc->hot, s, (int32_t)rope->off, rope->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            if (!b_reg) {
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, b->value - 1);
            } else {
                mx_x64_lea(&cc->hot, MX_X64_RAX, mx_jit_use_g(cc, rb), -1);
            }
            mx_x64_load32(&cc->hot, MX_X64_RCX, s, (int32_t)offsetof(mx_str_t, len));
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_AE, stub);
            mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, s, (int32_t)offsetof(mx_str_t, buf));
            mx_x64_movzx8(&cc->hot, MX_X64_RAX, MX_X64_RAX, 0);
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, MX_X64_R12);
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, (int32_t)(offsetof(mx_t, char_strs) + offsetof(mx_obj_t, kind)), MX_KIND_NIL);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_load(&cc->hot, d, MX_X64_RAX, (int32_t)(offsetof(mx_t, char_strs) + offsetof(mx_obj_t, val)));
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_STRING);
        } else if (is_type) {
            mx_obj_t probe = mx_obj_of_raw(ka, (mx_val_t) {});
            mx_obj_t name = mx_lua_of(cc->vm)->type_names[mx_meta_lua_type(cc->vm, probe)];
            mx_jit_move_i(cc, out, name.val.bits);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_STRING);
        } else if (is_sqrt) {
            if (ka == MX_KIND_FLOAT) {
                uint32_t s = mx_jit_use_x(cc, ra);
                uint32_t d = mx_jit_def_x(cc, out);
                mx_x64_sqrtsd_rr(&cc->hot, d, s);
            } else {
                mx_jit_to_f64(cc, MX_JIT_XMM_SCRATCH, ra);
                uint32_t d = mx_jit_def_x(cc, out);
                mx_x64_sqrtsd_rr(&cc->hot, d, MX_JIT_XMM_SCRATCH);
            }
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_FLOAT);
        } else if (is_abs && ka == MX_KIND_FLOAT) {
            mx_jit_load_reg(cc, MX_X64_RAX, ra);
            mx_x64_btr_i(&cc->hot, MX_X64_RAX, 63);
            uint32_t d = mx_jit_def_x(cc, out);
            mx_x64_movq_xr(&cc->hot, d, MX_X64_RAX);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_FLOAT);
        } else if (is_abs) {
            mx_x64_reg_t s = mx_jit_use_g(cc, ra);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, s);
            mx_x64_neg(&cc->hot, d);
            mx_x64_cmov(&cc->hot, MX_X64_CC_L, d, s);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else if ((is_floor || is_ceil) && ka == MX_KIND_INT) {
            mx_x64_reg_t s = mx_jit_use_g(cc, ra);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, s);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else if (is_floor || is_ceil) {
            uint32_t s = mx_jit_use_x(cc, ra);
            mx_x64_cvttsd2si(&cc->hot, MX_X64_RAX, s);
            mx_x64_mov_ri(&cc->hot, MX_X64_RCX, (uint64_t)INT64_MIN);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
            mx_x64_xorpd(&cc->hot, MX_JIT_XMM_SCRATCH, MX_JIT_XMM_SCRATCH);
            mx_x64_cvtsi2sd_rr(&cc->hot, MX_JIT_XMM_SCRATCH, MX_X64_RAX);
            if (is_floor) {
                mx_x64_ucomisd_rr(&cc->hot, MX_JIT_XMM_SCRATCH, s);
                uint8_t *exact = mx_jit_label(&cc->hot, MX_X64_CC_BE);
                mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RAX, 1);
                mx_x64_patch(exact, cc->hot.p);
            } else {
                mx_x64_ucomisd_rr(&cc->hot, s, MX_JIT_XMM_SCRATCH);
                uint8_t *exact = mx_jit_label(&cc->hot, MX_X64_CC_BE);
                mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, 1);
                mx_x64_patch(exact, cc->hot.p);
            }
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else if (is_len) {
            mx_x64_reg_t s = mx_jit_use_g(cc, ra);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_load32(&cc->hot, d, s, (int32_t)offsetof(mx_str_t, len));
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else if (is_byte) {
            const mx_jit_bit_t *rope = &cc->vm->jit.layout.str_rope;
            mx_x64_reg_t s = mx_jit_use_g(cc, ra);
            mx_x64_test8_mi(&cc->hot, s, (int32_t)rope->off, rope->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            if (n == 1) {
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, 0);
            } else if (!b_reg) {
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, b->value - 1);
            } else {
                mx_x64_lea(&cc->hot, MX_X64_RAX, mx_jit_use_g(cc, rb), -1);
            }
            mx_x64_load32(&cc->hot, MX_X64_RCX, s, (int32_t)offsetof(mx_str_t, len));
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_AE, stub);
            mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, s, (int32_t)offsetof(mx_str_t, buf));
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_movzx8(&cc->hot, d, MX_X64_RAX, 0);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else if (ka == MX_KIND_INT) {
            mx_x64_reg_t sa = mx_jit_use_g(cc, ra);
            mx_x64_reg_t sb = mx_jit_use_g(cc, rb);
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, sa);
            if (is_max) {
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, sa, sb);
            } else {
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, sb, sa);
            }
            mx_x64_cmov(&cc->hot, MX_X64_CC_L, d, sb);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_INT);
        } else {
            uint32_t sa = mx_jit_use_x(cc, ra);
            uint32_t sb = mx_jit_use_x(cc, rb);
            uint32_t d = mx_jit_def_x(cc, out);
            mx_x64_movaps(&cc->hot, d, sa);
            if (is_max) {
                mx_x64_ucomisd_rr(&cc->hot, sb, sa);
            } else {
                mx_x64_ucomisd_rr(&cc->hot, sa, sb);
            }
            uint8_t *keep = mx_jit_label(&cc->hot, MX_X64_CC_BE);
            mx_x64_movaps(&cc->hot, d, sb);
            mx_x64_patch(keep, cc->hot.p);
            return mx_jit_intrinsic_done(cc, rec, MX_KIND_FLOAT);
        }
    }
}


#include "cc.h"

bool mx_jit_has_hot(const mx_code_hot_t *hot) {
    if (hot->kind == MX_KIND_MIXED || hot->kind == MX_KIND_NIL || hot->code == NULL) {
        return false;
    } else {
        return !mx_code_version(hot->code)->is_hooked;
    }
}

uint32_t mx_jit_finish_get(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_code_edge_t *edge, mx_kind_t kind, mx_x64_reg_t src, int32_t disp) {
    uint8_t *code = edge->code;
    if (mx_jit_can_stitch(cc, code)) {
        if (kind == MX_KIND_FLOAT) {
            uint32_t x = mx_jit_def_x(cc, out);
            mx_x64_movsd_load(&cc->hot, x, src, disp);
        } else {
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_load(&cc->hot, d, src, disp);
        }
        return mx_jit_continue(cc, code);
    } else {
        const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
        mx_jit_frames_flush(cc);
        mx_x64_load(&cc->hot, MX_X64_RAX, src, disp);
        mx_jit_flush_live(cc, &cc->hot, out, live, live);
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(out), MX_X64_RAX);
        mx_jit_edge_jmp(cc, edge, 0);
        return 0;
    }
}

uint32_t mx_jit_finish_get_x(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_code_edge_t *edge, mx_kind_t kind, mx_x64_reg_t base, mx_x64_reg_t index, int32_t disp) {
    uint8_t *code = edge->code;
    if (mx_jit_can_stitch(cc, code) && kind == MX_KIND_FLOAT) {
        uint32_t x = mx_jit_def_x(cc, out);
        mx_x64_movsd_load_x(&cc->hot, x, base, index, disp);
        return mx_jit_continue(cc, code);
    } else if (mx_jit_can_stitch(cc, code)) {
        mx_x64_load_x(&cc->hot, MX_X64_RAX, base, index, disp);
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
        return mx_jit_continue(cc, code);
    } else {
        const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
        mx_x64_load_x(&cc->hot, MX_X64_RAX, base, index, disp);
        mx_jit_flush_live(cc, &cc->hot, out, live, live);
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(out), MX_X64_RAX);
        mx_jit_edge_jmp(cc, edge, 0);
        return 0;
    }
}

uint32_t mx_jit_finish_rax(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_code_edge_t *edge, mx_kind_t kind) {
    uint8_t *code = edge->code;
    if (mx_jit_can_stitch(cc, code)) {
        if (kind == MX_KIND_FLOAT) {
            uint32_t x = mx_jit_def_x(cc, out);
            mx_x64_movq_xr(&cc->hot, x, MX_X64_RAX);
        } else {
            mx_x64_reg_t d = mx_jit_def_g(cc, out);
            mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
        }
        return mx_jit_continue(cc, code);
    } else {
        const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
        mx_jit_flush_live(cc, &cc->hot, out, live, live);
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(out), MX_X64_RAX);
        mx_jit_edge_jmp(cc, edge, 0);
        return 0;
    }
}

mx_jit_way_t mx_jit_value_way(const mx_resume_t *rec) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        uint64_t flags = key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED);
        if (code != NULL && (key >> 48) == 2 && flags == 0 && (mx_kind_t)key != MX_KIND_NIL) {
            return (mx_jit_way_t) { .code = code, .kind = (mx_kind_t)key };
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    return (mx_jit_way_t) { .code = NULL, .kind = MX_KIND_NIL };
}

mx_jit_way_t mx_jit_pick_way(const mx_jit_cc_t *cc, const mx_resume_t *rec, const mx_code_hot_t *hot) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS && !rec->has_cell_out; i++) {
        uint64_t flags = key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED);
        if (code != NULL && code == cc->first && (key >> 48) == 2 && flags == 0 && (mx_kind_t)key != MX_KIND_NIL) {
            return (mx_jit_way_t) { .code = code, .kind = (mx_kind_t)key };
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    if (mx_jit_has_hot(hot)) {
        return (mx_jit_way_t) { .code = hot->code, .kind = hot->kind };
    } else if (rec->has_cell_out) {
        return (mx_jit_way_t) { .code = NULL, .kind = MX_KIND_NIL };
    } else {
        return mx_jit_value_way(rec);
    }
}

mx_jit_way_t mx_jit_any_way(const mx_resume_t *rec) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        uint64_t flags = key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED);
        if (code != NULL && mx_jit_key_len(key) == 2 && flags == 0) {
            return (mx_jit_way_t) { .code = code, .kind = (mx_kind_t)key };
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    return (mx_jit_way_t) { .code = NULL, .kind = MX_KIND_NIL };
}

void mx_jit_cold_nil(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, uint8_t *code) {
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, 0);
    if (mx_jit_can_stitch(cc, code)) {
        uint8_t *site = mx_jit_label_jmp(&cc->cold);
        mx_jit_push_pend(cc, code, site);
        mx_jit_pend_t *p = &cc->pend[cc->npend - 1];
        p->has_val = true;
        p->val_out = out;
        p->val_kind = MX_KIND_NIL;
    } else {
        const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
        mx_jit_flush_live(cc, &cc->cold, out, live, live);
        mx_x64_store_i32(&cc->cold, MX_X64_RBX, mx_jit_disp(out), 0);
        uint8_t *site = mx_jit_label_jmp(&cc->cold);
        mx_jit_edge_stub(cc, site, mx_jit_cell(cc, code), 0);
    }
}

mx_jit_miss_t mx_jit_miss_seq(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t key_kind, uint64_t lit, int32_t at, uint8_t *stub, uint32_t land_size, bool is_own, uint32_t alt) {
    mx_x64_t *a = &cc->cold;
    uint8_t *start = a->p;
    mx_x64_mov_rr(a, MX_X64_RAX, t);
    if (k == MX_JIT_NONE) {
        mx_x64_mov_ri(a, MX_X64_RDX, lit);
    } else {
        mx_x64_mov_rr(a, MX_X64_RDX, k);
    }
    if (key_kind == MX_KIND_STRING) {
        mx_jit_call_probe(cc, a, MX_JIT_SLOT_LOOKUP);
    } else if (key_kind == MX_KIND_FLOAT) {
        mx_x64_call_rip(a, &cc->vm->jit.slots[MX_JIT_SLOT_PROBE_FLOAT]);
    } else {
        mx_x64_mov_ri(a, MX_X64_RCX, key_kind);
        mx_jit_call_probe(cc, a, MX_JIT_SLOT_LOOKUP_REF);
    }
    mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
    uint8_t *found = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *nil_code = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48);
    uint8_t *absent;
    if (nil_code == NULL || rec->has_cell_out || key_kind == MX_KIND_FLOAT) {
        mx_x64_jmp(a, stub);
        absent = stub;
    } else {
        mx_x64_cmp32_ri(a, MX_X64_RAX, 0);
        mx_x64_jcc(a, MX_X64_CC_NE, stub);
        absent = a->p;
        mx_jit_cold_nil(cc, rec, out, nil_code);
    }
    mx_x64_patch(found, a->p);
    if (is_own) {
        mx_x64_cmp_mi(a, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
        uint8_t *plain = mx_jit_label(a, MX_X64_CC_E);
        mx_x64_mov_rr(a, MX_X64_RAX, t);
        if (k == MX_JIT_NONE) {
            mx_x64_mov_ri(a, MX_X64_RDX, lit);
        } else {
            mx_x64_mov_rr(a, MX_X64_RDX, k);
        }
        mx_jit_call_probe(cc, a, MX_JIT_SLOT_PROBE);
        mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
        mx_x64_jcc(a, MX_X64_CC_NE, stub);
        mx_x64_cmp16_mi(a, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
        mx_x64_jcc(a, MX_X64_CC_E, stub);
        mx_x64_patch(plain, a->p);
    }
    uint8_t *land = a->p;
    if (land_size != UINT32_MAX) {
        mx_jit_check_room(&cc->vm->jit.layout, a, t, land_size, stub);
    }
    if (at != 0) {
        mx_x64_lea(a, MX_X64_RCX, MX_X64_RCX, -at);
    }
    uint8_t *site = mx_jit_label_jmp(a);
    uint8_t *first;
    if (alt < (UINT32_C(1) << 24)) {
        first = a->p;
        mx_x64_t hot = cc->hot;
        cc->hot = cc->cold;
        mx_jit_check_slot(cc, t, alt, lit, MX_KIND_MIXED, start);
        mx_x64_lea(&cc->hot, MX_X64_RCX, MX_X64_RCX, (int32_t)(alt * sizeof(mx_table_entry_t)));
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, start);
        mx_x64_jmp(&cc->hot, land);
        cc->cold = cc->hot;
        cc->hot = hot;
    } else {
        first = start;
    }
    return (mx_jit_miss_t) { .start = first, .found = site, .absent = absent };
}

void mx_jit_chain_absent(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_level_t *level, uint32_t hash, uint8_t *fail) {
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    if (level->is_clear) {
        mx_x64_test8_mi(&cc->hot, t, mx_jit_name_at(hash), mx_jit_name_mask(hash));
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
    } else {
        size_t mask = mx_table_hash_cap_of(level->size) - 1;
        mx_x64_movzx8(&cc->hot, MX_X64_RAX, t, (int32_t)layout->hash_room.off);
        mx_x64_and32_ri(&cc->hot, MX_X64_RAX, (int32_t)((uint32_t)layout->hash_room.mask | layout->hash_size.mask));
        mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, mx_jit_room_code(layout, level->size));
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
        mx_x64_load(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, entries));
        for (uint32_t i = 0; i < level->probes; i++) {
            int32_t at = (int32_t)(((hash + i) & mask) * sizeof(mx_table_entry_t));
            mx_x64_cmp32_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, hash), (int32_t)hash);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, fail);
        }
        if (level->has_hole) {
            int32_t at = (int32_t)(((hash + level->probes) & mask) * sizeof(mx_table_entry_t));
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_NIL);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
        }
    }
}

void mx_jit_chain_index(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t index, uint8_t *fail) {
    mx_x64_load(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, meta));
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, fail);
    mx_jit_meta_index(cc, MX_X64_RAX, index, fail);
}

void mx_jit_meta_index(mx_jit_cc_t *cc, mx_x64_reg_t meta, uint32_t index, uint8_t *fail) {
    int32_t at = (int32_t)(index * sizeof(mx_table_entry_t));
    mx_jit_check_entries(cc, meta, index, fail);
    mx_jit_check_kinds(cc, at, cc->vm->kinds.table, fail);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, cc->vm->meta_get.key.val.bits);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
    mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val));
}

void mx_jit_chain_way(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_chain_t *chain, uint32_t from, uint64_t key, const mx_jit_miss_t *miss, uint8_t *fail) {
    uint32_t hash = ((const mx_str_t *)(uintptr_t)key)->hash;
    mx_x64_reg_t cur = t;
    for (uint32_t i = from; i < chain->n; i++) {
        const mx_code_level_t *level = &chain->levels[i];
        mx_jit_chain_absent(cc, cur, level, hash, fail);
        mx_jit_chain_index(cc, cur, level->index, fail);
        cur = MX_X64_RDX;
    }
    if (chain->is_absent) {
        mx_jit_chain_absent(cc, cur, &chain->levels[chain->n], hash, fail);
        mx_x64_cmp_mi(&cc->hot, cur, (int32_t)offsetof(mx_obj_table_t, meta), 0);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
        mx_x64_jmp(&cc->hot, miss->absent);
    } else {
        mx_jit_check_slot(cc, cur, chain->slot, key, MX_KIND_MIXED, fail);
        mx_x64_lea(&cc->hot, MX_X64_RCX, MX_X64_RCX, (int32_t)(chain->slot * sizeof(mx_table_entry_t)));
    }
}

void mx_jit_chain_ways(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_chains_t *chains, uint64_t key, const mx_jit_miss_t *miss) {
    if (!mx_jit_is_std_get(cc->vm)) {
        mx_x64_jmp(&cc->hot, miss->start);
    } else {
        mx_jit_check_std_get(cc, miss->start);
        uint8_t *fail = miss->start;
        uint8_t *sites[MX_CODE_CHAIN_WAYS];
        for (uint32_t i = chains->n - 1; i > 0; i--) {
            mx_x64_t hot = cc->hot;
            cc->hot = cc->cold;
            uint8_t *start = cc->hot.p;
            mx_jit_chain_way(cc, t, &chains->ways[i], 0, key, miss, fail);
            sites[i] = mx_jit_label_jmp(&cc->hot);
            cc->cold = cc->hot;
            cc->hot = hot;
            fail = start;
        }
        mx_jit_chain_way(cc, t, &chains->ways[0], 0, key, miss, fail);
        for (uint32_t i = 1; i < chains->n; i++) {
            mx_x64_patch(sites[i], cc->hot.p);
        }
    }
}

bool mx_jit_is_std_get(const mx_t *vm) {
    mx_obj_t handler = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_GET];
    return mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_get.fn;
}

void mx_jit_check_std_get(mx_jit_cc_t *cc, uint8_t *fail) {
    const mx_t *vm = cc->vm;
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
    mx_x64_mov_ri(&cc->hot, MX_X64_RCX, vm->kinds.ptr[vm->kinds.table].ops[MX_OP_GET].val.bits);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, mx_jit_op_at(vm, MX_OP_GET), MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
}

bool mx_jit_ends_in_class(const mx_code_chains_t *chains) {
    for (uint32_t i = 0; i < chains->n; i++) {
        if (chains->ways[i].n != 1 || chains->ways[i].is_absent) {
            return false;
        }
    }
    return true;
}

uint8_t mx_jit_chain_class(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t abs, const mx_code_chains_t *chains, uint64_t key, const mx_jit_miss_t *miss) {
    const mx_code_chain_t *chain = &chains->ways[0];
    uint8_t known = mx_jit_class_of(cc, abs);
    if (!mx_jit_ends_in_class(chains) || !mx_jit_is_std_get(cc->vm) || (known != MX_JIT_NONE && chains->n != 1)) {
        mx_jit_chain_ways(cc, t, chains, key, miss);
        return MX_JIT_NONE;
    } else if (known == MX_JIT_NONE) {
        mx_jit_chain_ways(cc, t, chains, key, miss);
        return mx_jit_make_class(cc, abs, MX_X64_RDX);
    } else {
        cc->g[known].is_pinned = true;
        mx_jit_chain_absent(cc, t, &chain->levels[0], ((const mx_str_t *)(uintptr_t)key)->hash, miss->start);
        mx_x64_test_rr(&cc->hot, known, known);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, miss->start);
        mx_jit_check_slot(cc, known, chain->slot, key, MX_KIND_MIXED, miss->start);
        mx_x64_lea(&cc->hot, MX_X64_RCX, MX_X64_RCX, (int32_t)(chain->slot * sizeof(mx_table_entry_t)));
        return MX_JIT_NONE;
    }
}

uint8_t mx_jit_class_entry(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, uint32_t abs, const mx_code_class_t *in, const mx_jit_miss_t *miss) {
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    uint8_t known = mx_jit_class_of(cc, abs);
    uint8_t made = MX_JIT_NONE;
    mx_x64_reg_t class = MX_X64_RDX;
    mx_x64_load32(&cc->hot, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, hash));
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, miss->start);
    mx_x64_load(&cc->hot, MX_X64_RDX, t, (int32_t)offsetof(mx_obj_table_t, names));
    mx_x64_bt_rr(&cc->hot, MX_X64_RDX, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_B, miss->start);
    if (known != MX_JIT_NONE) {
        cc->g[known].is_pinned = true;
        class = known;
        mx_x64_test_rr(&cc->hot, known, known);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, miss->start);
    } else {
        mx_jit_check_std_get(cc, miss->start);
        mx_jit_chain_index(cc, t, in->index, miss->start);
        made = mx_jit_make_class(cc, abs, MX_X64_RDX);
    }
    mx_x64_cmp8_mi(&cc->hot, class, (int32_t)layout->hash_room.off, mx_jit_room_code(layout, in->size));
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss->start);
    mx_x64_load32(&cc->hot, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, look));
    mx_x64_and32_ri(&cc->hot, MX_X64_RAX, (int32_t)(mx_table_hash_cap_of(in->size) - 1));
    mx_x64_lea_x2(&cc->hot, MX_X64_RAX, MX_X64_RAX, MX_X64_RAX, 0);
    mx_x64_load(&cc->hot, MX_X64_RCX, class, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_lea_x(&cc->hot, MX_X64_RCX, MX_X64_RCX, MX_X64_RAX, 0);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss->start);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), k);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss->start);
    return made;
}

uint8_t *mx_jit_cleared(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t abs, const mx_code_get_sk_t *op, const mx_jit_miss_t *miss, const uint8_t *stub) {
    if (miss->absent == stub) {
        return miss->start;
    } else {
        uint32_t hash = mx_str_content_hash((mx_str_t *)(uintptr_t)op->key);
        uint8_t class = mx_jit_class_of(cc, abs);
        uint8_t *cleared = cc->cold.p;
        mx_x64_cmp_mi(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
        mx_x64_jcc(&cc->cold, MX_X64_CC_E, miss->absent);
        if (class != MX_JIT_NONE) {
            mx_x64_test_rr(&cc->cold, class, class);
            mx_x64_jcc(&cc->cold, MX_X64_CC_E, miss->start);
        } else if (op->in.is_known && mx_jit_is_std_get(cc->vm)) {
            mx_x64_t hot = cc->hot;
            cc->hot = cc->cold;
            mx_jit_check_std_get(cc, miss->start);
            mx_jit_chain_index(cc, t, op->in.index, miss->start);
            cc->cold = cc->hot;
            cc->hot = hot;
            class = MX_X64_RDX;
        }
        if (class != MX_JIT_NONE) {
            mx_x64_test8_mi(&cc->cold, class, mx_jit_name_at(hash), mx_jit_name_mask(hash));
            mx_x64_jcc(&cc->cold, MX_X64_CC_NE, miss->start);
            mx_x64_cmp_mi(&cc->cold, class, (int32_t)offsetof(mx_obj_table_t, meta), 0);
            mx_x64_jcc(&cc->cold, MX_X64_CC_E, miss->absent);
        }
        mx_x64_jmp(&cc->cold, miss->start);
        return cleared;
    }
}

void mx_jit_class_join(mx_jit_cc_t *cc, uint8_t *found, uint8_t class) {
    if (class == MX_JIT_NONE) {
        mx_x64_patch(found, cc->hot.p);
    } else {
        mx_x64_patch(found, cc->cold.p);
        mx_x64_mov_ri(&cc->cold, class, 0);
        mx_x64_jmp(&cc->cold, cc->hot.p);
    }
}

bool mx_jit_can_index(const mx_jit_cc_t *cc, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec) {
    if (!mx_jit_can_meta(cc, MX_OP_GET, way, args, rec)) {
        return false;
    } else {
        return !mx_jit_defer_any(cc) || !mx_code_version(way->code)->block->func->has_cells;
    }
}

uint32_t mx_jit_index_str(mx_jit_cc_t *cc) {
    const mx_code_get_sk_t *op = (const void *)cc->ip;
    mx_code_arg_t args[2] = {
        (mx_code_arg_t) { .value = op->t, .tag = (uint16_t)(cc->vm->kinds.table << 1) },
        (mx_code_arg_t) { .value = op->key, .tag = (MX_KIND_STRING << 1) | 1 },
    };
    if (!mx_jit_can_index(cc, op->ways, args, op->rec)) {
        return UINT32_MAX;
    } else {
        mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
        uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_TABLE_GET_SK);
        mx_jit_absent_str(cc, t, op->key, stub);
        cc->snug.abs = UINT32_MAX;
        return mx_jit_meta_inline(cc, MX_OP_GET, op->ways, args, op->rec);
    }
}

uint32_t mx_jit_index_int(mx_jit_cc_t *cc, mx_hop_t hop, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec) {
    mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)args[0].value);
    mx_x64_reg_t k;
    if ((args[1].tag & 1) == 0) {
        k = mx_jit_use_g(cc, (uint32_t)args[1].value);
    } else {
        k = MX_JIT_NONE;
    }
    uint8_t *stub = mx_jit_get_stub(cc, hop);
    mx_jit_absent_int(cc, t, &args[1], k, stub);
    cc->fresh = UINT32_MAX;
    return mx_jit_meta_inline(cc, MX_OP_GET, way, args, rec);
}

void mx_jit_absent_str(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t key, uint8_t *stub) {
    uint32_t hash = mx_str_content_hash((mx_str_t *)(uintptr_t)key);
    mx_x64_test8_mi(&cc->hot, t, mx_jit_name_at(hash), mx_jit_name_mask(hash));
    uint8_t *clear = mx_jit_label(&cc->hot, MX_X64_CC_E);
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
    mx_x64_mov_ri(&cc->hot, MX_X64_RDX, key);
    mx_jit_call_probe(cc, &cc->hot, MX_JIT_SLOT_PROBE);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_patch(clear, cc->hot.p);
}

void mx_jit_absent_int(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_arg_t *key, mx_x64_reg_t k, uint8_t *stub) {
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    if (k == MX_JIT_NONE) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key->value - 1);
    } else {
        mx_x64_lea(&cc->hot, MX_X64_RAX, k, -1);
    }
    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_B, stub);
    mx_x64_test8_mi(&cc->hot, t, (int32_t)layout->table_int_hash.off, layout->table_int_hash.mask);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, cc->cold.p);
    uint8_t *absent = cc->hot.p;
    mx_x64_lea(&cc->cold, MX_X64_RDX, MX_X64_RAX, 1);
    mx_x64_mov_rr(&cc->cold, MX_X64_RAX, t);
    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_PROBE_INT]);
    mx_x64_cmp32_ri(&cc->cold, MX_X64_RAX, 0);
    mx_x64_jcc(&cc->cold, MX_X64_CC_E, absent);
    mx_x64_jmp(&cc->cold, stub);
}

uint32_t mx_jit_get_sk(mx_jit_cc_t *cc) {
    const mx_code_get_sk_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t out = op->out;
    mx_jit_held_t held = cc->held;
    cc->held = (mx_jit_held_t) {};
    bool is_held = held.kind != MX_KIND_NIL && held.table == cc->off + op->t && held.key == op->key && !rec->has_cell_out;
    uint8_t *held_code;
    if (is_held) {
        held_code = mx_run_cache_find(&rec->cache, (UINT64_C(2) << 48) | held.kind);
    } else {
        held_code = NULL;
    }
    if (held_code != NULL && mx_jit_can_stitch(cc, held_code)) {
        if (held.value != cc->off + out) {
            mx_jit_move_r(cc, out, held.value - cc->off);
        }
        return mx_jit_continue(cc, held_code);
    }
    bool has_nil = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) != NULL;
    mx_jit_way_t way = mx_jit_value_way(rec);
    bool has_hot = mx_jit_has_hot(&op->hot);
    bool has_value = !rec->has_cell_out && (has_hot || way.code != NULL);
    uint32_t indexed;
    if (has_value) {
        indexed = UINT32_MAX;
    } else {
        indexed = mx_jit_index_str(cc);
    }
    if (indexed != UINT32_MAX) {
        return indexed;
    }
    mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
    uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_TABLE_GET_SK);
    uint64_t hint = op->slot;
    if (!has_value && !has_nil) {
        mx_x64_jmp(&cc->hot, stub);
        return 0;
    } else if (!has_value) {
        mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, MX_JIT_NONE, MX_KIND_STRING, op->key, 0, stub, UINT32_MAX, false, UINT32_MAX);
        mx_x64_patch(miss.found, stub);
        if (hint < (UINT64_C(1) << 24)) {
            uint8_t *cleared = mx_jit_cleared(cc, t, mx_jit_owner_of(cc, op->t), op, &miss, stub);
            mx_jit_check_slot(cc, t, hint, op->key, MX_KIND_NIL, miss.start);
            mx_x64_jmp(&cc->hot, cleared);
        } else {
            mx_x64_jmp(&cc->hot, miss.start);
        }
        return 0;
    } else {
        mx_code_edge_t *edge;
        mx_kind_t kind;
        if (has_hot) {
            edge = mx_jit_cell(cc, op->hot.code);
            kind = op->hot.kind;
        } else {
            edge = mx_jit_cell(cc, way.code);
            kind = way.kind;
        }
        uint32_t abs = mx_jit_owner_of(cc, op->t);
        int32_t val_kind_at = (int32_t)offsetof(mx_table_entry_t, val_kind);
        int32_t val_at = (int32_t)offsetof(mx_table_entry_t, val);
        bool is_upslot = cc->upalias == cc->off + op->t && hint < (UINT64_C(1) << MX_JIT_UPSLOT_SHIFT);
        bool is_inherited = hint >= (UINT64_C(1) << 24) && op->chains != NULL && out != op->t;
        uint8_t slot;
        if (is_upslot) {
            slot = mx_jit_upslot_of(cc, cc->upalias_index, hint, op->key);
        } else if (is_inherited) {
            slot = mx_jit_inherit_of(cc, abs, op->key);
        } else {
            slot = mx_jit_slot_of(cc, abs, op->key);
        }
        if (slot != MX_JIT_NONE) {
            cc->age += 1;
            cc->g[slot].age = cc->age;
            cc->g[slot].is_pinned = true;
            uint8_t *cleared = NULL;
            if (has_nil && !is_inherited) {
                mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, MX_JIT_NONE, MX_KIND_STRING, op->key, 0, stub, UINT32_MAX, false, UINT32_MAX);
                mx_x64_patch(miss.found, stub);
                cleared = mx_jit_cleared(cc, t, abs, op, &miss, stub);
            }
            mx_jit_kind_ways(cc, rec, out, kind, slot, val_kind_at, val_at, stub, cleared, 0, false);
            return mx_jit_finish_get(cc, rec, out, edge, kind, slot, val_at);
        } else {
            bool has_hint = hint < (UINT64_C(1) << 24);
            int32_t at;
            uint32_t size;
            if (has_hint) {
                at = (int32_t)(hint * sizeof(mx_table_entry_t));
                size = mx_jit_size_for(hint);
            } else {
                at = 0;
                size = 0;
            }
            uint8_t fact = mx_jit_fact_of(cc, abs);
            bool is_making = has_hint && fact == MX_JIT_NONE && out != op->t;
            bool is_raising = has_hint && fact != MX_JIT_NONE && cc->g[fact].bits < size;
            uint32_t land_size;
            if (is_making || is_raising) {
                land_size = size;
            } else {
                land_size = UINT32_MAX;
            }
            bool is_slot = out != op->t && has_hint && !is_upslot;
            mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, MX_JIT_NONE, MX_KIND_STRING, op->key, at, stub, land_size, is_slot || is_upslot, op->alt);
            bool is_merged = has_hint && rec->cache.more == NULL;
            mx_kind_t hint_kind;
            if (is_merged) {
                hint_kind = kind;
            } else {
                hint_kind = MX_KIND_MIXED;
            }
            uint8_t class = MX_JIT_NONE;
            if (has_hint && fact != MX_JIT_NONE) {
                cc->age += 1;
                cc->g[fact].age = cc->age;
                cc->g[fact].is_pinned = true;
                if (cc->g[fact].bits < size) {
                    mx_jit_check_room(&cc->vm->jit.layout, &cc->hot, t, size, miss.start);
                    cc->g[fact].bits = size;
                }
                mx_x64_mov_rr(&cc->hot, MX_X64_RCX, fact);
                mx_jit_check_kinds(cc, at, hint_kind, miss.start);
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, op->key);
                mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss.start);
            } else if (has_hint) {
                mx_jit_check_slot(cc, t, hint, op->key, hint_kind, miss.start);
            } else if (op->chains != NULL) {
                class = mx_jit_chain_class(cc, t, abs, op->chains, op->key, &miss);
            } else {
                mx_x64_jmp(&cc->hot, miss.start);
            }
            if (is_merged) {
                mx_x64_patch(miss.found, cc->cold.p);
                mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, at + val_kind_at, kind);
                mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
                mx_x64_jmp(&cc->cold, cc->hot.p);
            } else {
                mx_jit_class_join(cc, miss.found, class);
            }
            if (!is_merged) {
                uint8_t *cleared = NULL;
                if (has_hint) {
                    cleared = mx_jit_cleared(cc, t, abs, op, &miss, stub);
                }
                mx_jit_kind_ways(cc, rec, out, kind, MX_X64_RCX, at + val_kind_at, at + val_at, stub, cleared, 0, false);
            }
            if (is_making) {
                mx_jit_make_fact(cc, t, abs, size);
            }
            if (is_inherited) {
                mx_jit_make_inherit(cc, abs, op->key);
            } else if (is_slot) {
                mx_jit_make_slot(cc, abs, op->key, at);
            } else if (is_upslot) {
                mx_jit_make_upslot(cc, cc->upalias_index, hint, op->key, at);
                if (cc->nhead == 0) {
                    mx_jit_note_seen(cc, mx_jit_upslot_fact(cc->upalias_index, hint), op->key);
                }
            }
            return mx_jit_finish_get(cc, rec, out, edge, kind, MX_X64_RCX, at + val_at);
        }
    }
}

bool mx_jit_arg_is(mx_ir_arg_t arg, uint32_t reg) {
    return arg.type == MX_IR_ARG_TYPE_REG && arg.reg == reg;
}

uint8_t mx_jit_known_entry(const mx_jit_cc_t *cc, const mx_code_arg_t *t, const mx_code_arg_t *k) {
    if (((t->tag | k->tag) & 1) != 0) {
        return MX_JIT_NONE;
    } else {
        return mx_jit_array_of(cc, cc->off + (uint32_t)t->value, MX_JIT_ENTRY_KEY | (cc->off + (uint32_t)k->value));
    }
}

bool mx_jit_slot_reused(const mx_ir_block_t *block, uint32_t t, uint32_t k, uint32_t depth) {
    mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
    mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
    while (step.is_valid) {
        const mx_ir_op_t *in = &step.instr;
        if (in->op == MX_IR_INSTR_OPCODE_TABLE_SET && mx_jit_arg_is(in->args[0], t) && mx_jit_arg_is(in->args[1], k)) {
            return true;
        } else if (mx_jit_arg_is(in->out, t) || mx_jit_arg_is(in->out, k)) {
            return false;
        }
        step = mx_ir_block_next(block, block->code_len, &cur);
    }
    bool is_reused = false;
    if (block->branch_op == MX_IR_BRANCH_OPCODE_TABLE_GET) {
        mx_ir_term_t br = mx_ir_block_branch(block);
        mx_ir_arg_t args[2];
        mx_ir_arg_read(&args[1], mx_ir_arg_read(&args[0], br.args_enc, br.words), br.words);
        is_reused = mx_jit_arg_is(args[0], t) && mx_jit_arg_is(args[1], k);
    }
    for (uint32_t i = 0; i < 2 && depth != 0 && !is_reused; i++) {
        is_reused = block->links[i] != 0 && mx_jit_slot_reused(mx_ir_block_target(block, i), t, k, depth - 1);
    }
    return is_reused;
}

bool mx_jit_has_other_way(const mx_resume_t *rec, mx_kind_t hot) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        mx_kind_t kind = (mx_kind_t)key;
        bool is_value = code != NULL && mx_jit_key_len(key) == 2 && (key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == 0;
        if (is_value && kind != hot && kind != MX_KIND_NIL) {
            return true;
        } else if (i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL) {
            key = rec->cache.more[i].key;
            code = rec->cache.more[i].code;
        } else {
            code = NULL;
        }
    }
    return false;
}

uint8_t *mx_jit_elem_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t kind, const mx_code_hot_t *hot, uint8_t *stub) {
    if (!mx_jit_has_other_way(rec, kind)) {
        return stub;
    }
    uint32_t *count = mx_arena_alloc(&cc->vm->arenas.code, sizeof(uint32_t));
    *count = MX_JIT_RETUNE_AFTER << mx_code_version(cc->first)->tier->recompiles;
    uint8_t *retune = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)mx_code_version(cc->first));
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)hot);
    mx_x64_mov_ri(&cc->cold, MX_X64_R8, (uint64_t)(uintptr_t)rec);
    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_RETUNE]);
    mx_jit_exit_to(cc, &cc->cold);
    uint8_t *ways = cc->cold.p;
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)count);
    mx_x64_alu32_mi8(&cc->cold, MX_X64_ALU_SUB, MX_X64_RDX, 0, 1);
    mx_x64_jcc(&cc->cold, MX_X64_CC_B, retune);
    mx_jit_cold_ways(cc, rec, out, kind, MX_KIND_NIL);
    mx_x64_jmp(&cc->cold, stub);
    return ways;
}

int32_t mx_jit_elem_typed(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, mx_kind_t kind, const mx_code_hot_t *hot, uint8_t *stub) {
    int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    mx_x64_t *cold = &cc->cold;
    if (cc->g[t].kind == kind) {
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
        mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
        return 0;
    }
    mx_jit_want_typed(cc, t, kind);
    uint8_t *ways = mx_jit_elem_ways(cc, rec, out, kind, hot, stub);
    uint8_t *other = cold->p;
    uint8_t *holed = mx_jit_holed(cc, t, kind, stub);
    mx_x64_test8_mi(cold, t, akind_at + 1, MX_TABLE_TRACK >> 8);
    uint8_t *typed = mx_jit_label(cold, MX_X64_CC_E);
    mx_x64_shift_i(cold, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
    mx_x64_alu_rm(cold, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_cmp16_mi(cold, MX_X64_RAX, kind_at, kind);
    uint8_t *diff = mx_jit_label(cold, MX_X64_CC_NE);
    mx_x64_lea(cold, MX_X64_RAX, MX_X64_RAX, val_at);
    uint8_t *back = mx_jit_label_jmp(cold);
    mx_x64_patch(diff, cold->p);
    if (ways != stub) {
        mx_x64_movzx16(cold, MX_X64_RCX, MX_X64_RAX, kind_at);
        mx_x64_load(cold, MX_X64_RAX, MX_X64_RAX, val_at);
    }
    mx_x64_jmp(cold, ways);
    mx_x64_patch(typed, cold->p);
    if (ways != stub) {
        mx_x64_movzx16(cold, MX_X64_RCX, t, akind_at);
        mx_x64_shift_i(cold, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
        mx_x64_alu_rm(cold, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
        mx_x64_load(cold, MX_X64_RAX, MX_X64_RAX, 0);
    }
    mx_x64_jmp(cold, ways);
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

uint8_t *mx_jit_holed(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *stub) {
    mx_x64_t *cold = &cc->cold;
    if (!mx_table_can_hole(kind)) {
        return NULL;
    } else {
        mx_x64_cmp16_mi(cold, t, (int32_t)offsetof(mx_obj_table_t, akind), MX_TABLE_HOLED | kind);
        uint8_t *other = mx_jit_label(cold, MX_X64_CC_NE);
        mx_x64_test_rr(cold, MX_X64_RAX, MX_X64_RAX);
        mx_x64_jcc(cold, MX_X64_CC_E, stub);
        uint8_t *holed = mx_jit_label_jmp(cold);
        mx_x64_patch(other, cold->p);
        return holed;
    }
}

int32_t mx_jit_elem_mixed(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, uint64_t at, mx_kind_t kind, const mx_code_hot_t *hot, uint8_t *stub) {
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
    uint8_t *ways = mx_jit_elem_ways(cc, rec, out, kind, hot, stub);
    uint8_t *typed = cold->p;
    mx_x64_cmp16_mi(cold, t, akind_at, kind);
    uint8_t *diff = mx_jit_label(cold, MX_X64_CC_NE);
    mx_x64_load(cold, MX_X64_RAX, t, slots_at);
    mx_x64_lea(cold, MX_X64_RAX, MX_X64_RAX, typed_at - val_at);
    uint8_t *back = mx_jit_label_jmp(cold);
    mx_x64_patch(diff, cold->p);
    if (ways != stub) {
        mx_x64_movzx16(cold, MX_X64_RCX, t, akind_at);
        mx_x64_load(cold, MX_X64_RAX, t, slots_at);
        mx_x64_load(cold, MX_X64_RAX, MX_X64_RAX, typed_at);
    }
    mx_x64_jmp(cold, ways);
    uint8_t *other;
    if (ways != stub) {
        other = cold->p;
        mx_x64_movzx16(cold, MX_X64_RCX, MX_X64_RAX, kind_at);
        mx_x64_load(cold, MX_X64_RAX, MX_X64_RAX, val_at);
        mx_x64_jmp(cold, ways);
    } else {
        other = stub;
    }
    mx_x64_test8_mi(&cc->hot, t, akind_at + 1, MX_TABLE_TRACK >> 8);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, typed);
    mx_x64_load(&cc->hot, MX_X64_RAX, t, slots_at);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, kind_at, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, other);
    mx_x64_patch(back, cc->hot.p);
    return val_at;
}

uint32_t mx_jit_get_int(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_get_ir_t *ir = (const void *)cc->ip;
    const mx_code_get_ik_t *ik = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    uint32_t out;
    uint32_t treg;
    const mx_resume_t *rec;
    const mx_code_hot_t *hot;
    const mx_code_way_t *ways;
    mx_code_arg_t key;
    uint64_t at;
    if (hop == MX_HOP_TABLE_GET_IR) {
        out = ir->out;
        treg = ir->t;
        rec = ir->rec;
        hot = &ir->hot;
        ways = ir->ways;
        key = (mx_code_arg_t) { .value = ir->k, .tag = MX_KIND_INT << 1 };
        at = 0;
    } else {
        out = ik->out;
        treg = ik->t;
        rec = ik->rec;
        hot = &ik->hot;
        ways = ik->ways;
        key = (mx_code_arg_t) { .value = (uint64_t)ik->k, .tag = (MX_KIND_INT << 1) | 1 };
        at = (uint64_t)ik->k - 1;
    }
    mx_code_arg_t args[2] = { (mx_code_arg_t) { .value = treg, .tag = (uint16_t)(cc->vm->kinds.table << 1) }, key };
    if (mx_jit_pick_way(cc, rec, hot).code == NULL && mx_jit_can_index(cc, ways, args, rec)) {
        return mx_jit_index_int(cc, hop, ways, args, rec);
    }
    mx_x64_reg_t t = mx_jit_use_g(cc, treg);
    mx_x64_reg_t k;
    if (hop == MX_HOP_TABLE_GET_IR) {
        k = mx_jit_use_g(cc, ir->k);
    } else {
        k = MX_X64_RAX;
    }
    bool is_fresh = hop == MX_HOP_TABLE_GET_IK && cc->fresh == cc->off + treg && at < cc->fresh_len;
    if (hop != MX_HOP_TABLE_GET_IK) {
        cc->fresh = UINT32_MAX;
    }
    if (is_fresh && mx_jit_has_hot(hot) && cc->fresh_kinds[at] == hot->kind) {
        int32_t slot = (int32_t)(offsetof(mx_obj_table_t, inline_array) + at * sizeof(mx_obj_t) + offsetof(mx_obj_t, val));
        return mx_jit_finish_get(cc, rec, out, mx_jit_cell(cc, hot->code), hot->kind, t, slot);
    } else {
        uint8_t *stub = mx_jit_get_stub(cc, hop);
        mx_jit_way_t way = mx_jit_pick_way(cc, rec, hot);
        uint8_t *only_nil;
        if (way.code == NULL && !rec->has_cell_out) {
            only_nil = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48);
        } else {
            only_nil = NULL;
        }
        if (only_nil != NULL) {
            if (hop == MX_HOP_TABLE_GET_IK) {
                k = MX_JIT_NONE;
            }
            mx_jit_absent_int(cc, t, &key, k, stub);
            mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_jit_move_i(cc, out, 0);
            mx_jit_unpin(cc);
            return mx_jit_goto_code(cc, rec, only_nil);
        } else if (way.code == NULL || (hop == MX_HOP_TABLE_GET_IK && at >= (UINT64_C(1) << 24))) {
            mx_x64_jmp(&cc->hot, stub);
            return 0;
        } else {
            mx_code_edge_t *edge = mx_jit_cell(cc, way.code);
            mx_kind_t kind = way.kind;
            uint8_t known;
            if (hop == MX_HOP_TABLE_GET_IR) {
                known = mx_jit_array_of(cc, cc->off + treg, cc->off + ir->k);
            } else {
                known = MX_JIT_NONE;
            }
            if (known != MX_JIT_NONE && cc->g[known].kind == kind) {
                cc->age += 1;
                cc->g[known].age = cc->age;
                cc->g[known].is_pinned = true;
                return mx_jit_finish_get(cc, rec, out, edge, kind, known, 0);
            } else {
                uint8_t *nil_code = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48);
                uint8_t *past;
                if (rec->has_cell_out) {
                    past = stub;
                } else {
                    past = cc->cold.p;
                    mx_x64_test8_mi(&cc->cold, t, (int32_t)layout->table_int_hash.off, layout->table_int_hash.mask);
                    uint8_t *no_hash = mx_jit_label(&cc->cold, MX_X64_CC_E);
                    mx_x64_mov_rr(&cc->cold, MX_X64_RAX, t);
                    if (hop == MX_HOP_TABLE_GET_IR) {
                        mx_x64_mov_rr(&cc->cold, MX_X64_RDX, k);
                    } else {
                        mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)ik->k);
                    }
                    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_PROBE_INT]);
                    mx_x64_cmp32_ri(&cc->cold, MX_X64_RAX, 1);
                    uint8_t *absent = mx_jit_label(&cc->cold, MX_X64_CC_NE);
                    mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), kind);
                    uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
                    mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
                    const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
                    mx_jit_flush_live(cc, &cc->cold, out, live, live);
                    mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(out), MX_X64_RAX);
                    uint8_t *leave = mx_jit_label_jmp(&cc->cold);
                    mx_jit_edge_stub(cc, leave, edge, 0);
                    mx_x64_patch(other, cc->cold.p);
                    mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), MX_KIND_NIL);
                    mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
                    mx_x64_patch(no_hash, cc->cold.p);
                    mx_x64_patch(absent, cc->cold.p);
                    if (nil_code != NULL) {
                        mx_x64_cmp_mi(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
                        mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
                        mx_jit_cold_nil(cc, rec, out, nil_code);
                    } else {
                        mx_x64_jmp(&cc->cold, stub);
                    }
                }
                int32_t disp;
                if (hop == MX_HOP_TABLE_GET_IR && cc->g[t].kind == kind && mx_jit_in_range(cc, t, k)) {
                    uint8_t base = mx_jit_use_base(cc, t);
                    if (base != MX_JIT_NONE) {
                        return mx_jit_finish_get_x(cc, rec, out, edge, kind, base, k, -(int32_t)sizeof(mx_val_t));
                    }
                }
                if (hop == MX_HOP_TABLE_GET_IR) {
                    mx_x64_lea(&cc->hot, MX_X64_RAX, k, -1);
                    if (!mx_jit_in_range(cc, t, k)) {
                        mx_jit_want_reach(cc, t, k);
                        mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
                        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
                        mx_x64_jcc(&cc->hot, MX_X64_CC_AE, past);
                    }
                    bool is_kept = out != treg && out != ir->k && mx_jit_slot_reused(mx_resume_target(rec), treg, ir->k, 0);
                    if (cc->g[t].kind == kind && !is_kept) {
                        mx_x64_reg_t base = mx_jit_use_base(cc, t);
                        if (base == MX_JIT_NONE) {
                            base = MX_X64_RCX;
                            mx_x64_load(&cc->hot, base, t, (int32_t)offsetof(mx_obj_table_t, slots));
                        }
                        return mx_jit_finish_get_x(cc, rec, out, edge, kind, base, k, -(int32_t)sizeof(mx_val_t));
                    }
                    disp = mx_jit_elem_typed(cc, rec, out, t, kind, hot, stub);
                } else {
                    mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)at);
                    mx_x64_jcc(&cc->hot, MX_X64_CC_BE, past);
                    disp = mx_jit_elem_mixed(cc, rec, out, t, at, kind, hot, stub);
                }
                if (hop == MX_HOP_TABLE_GET_IR && out != treg && out != ir->k && mx_jit_slot_reused(mx_resume_target(rec), treg, ir->k, 0)) {
                    mx_jit_make_array(cc, cc->off + treg, cc->off + ir->k, kind, MX_X64_RAX, disp);
                }
                return mx_jit_finish_get(cc, rec, out, edge, kind, MX_X64_RAX, disp);
            }
        }
    }
}

void mx_jit_float_index(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, const uint8_t *other, const uint8_t *past) {
    mx_x64_movq_xr(&cc->hot, MX_JIT_XMM_SCRATCH, k);
    mx_x64_cvttsd2si(&cc->hot, MX_X64_RAX, MX_JIT_XMM_SCRATCH);
    mx_x64_cvtsi2sd_rr(&cc->hot, MX_JIT_XMM_SCRATCH - 1, MX_X64_RAX);
    mx_x64_ucomisd_rr(&cc->hot, MX_JIT_XMM_SCRATCH - 1, MX_JIT_XMM_SCRATCH);
    mx_x64_jcc(&cc->hot, MX_X64_CC_P, other);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, other);
    mx_x64_lea(&cc->hot, MX_X64_RAX, MX_X64_RAX, -1);
    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_AE, past);
}

void mx_jit_float_entry(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t kind, const mx_jit_miss_t *miss, uint8_t *stub) {
    int32_t akind_at = (int32_t)offsetof(mx_obj_table_t, akind);
    int32_t slots_at = (int32_t)offsetof(mx_obj_table_t, slots);
    int32_t val_at = (int32_t)offsetof(mx_table_entry_t, val);
    mx_x64_t *cold = &cc->cold;
    mx_jit_float_index(cc, t, k, miss->start, stub);
    uint8_t *mixed = cold->p;
    mx_x64_test8_mi(cold, t, akind_at + 1, MX_TABLE_TRACK >> 8);
    mx_x64_jcc(cold, MX_X64_CC_E, stub);
    mx_x64_shift_i(cold, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
    mx_x64_alu_rm(cold, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_cmp16_mi(cold, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), kind);
    mx_x64_jcc(cold, MX_X64_CC_NE, stub);
    mx_x64_lea(cold, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val) - val_at);
    uint8_t *from_mixed = mx_jit_label_jmp(cold);
    mx_x64_patch(miss->found, cold->p);
    mx_x64_cmp16_mi(cold, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), kind);
    mx_x64_jcc(cold, MX_X64_CC_NE, stub);
    uint8_t *from_hash = mx_jit_label_jmp(cold);
    mx_x64_cmp16_mi(&cc->hot, t, akind_at, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, mixed);
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 3);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, slots_at);
    mx_x64_lea(&cc->hot, MX_X64_RCX, MX_X64_RAX, -val_at);
    mx_x64_patch(from_mixed, cc->hot.p);
    mx_x64_patch(from_hash, cc->hot.p);
}

uint32_t mx_jit_method_get(mx_jit_cc_t *cc) {
    const mx_code_method_get_t *op = (const void *)cc->ip;
    uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_METHOD_GET_SK);
    uint64_t hint = op->slot;
    if (!mx_jit_has_hot(&op->hot) || hint >= (UINT64_C(1) << 24)) {
        mx_x64_jmp(&cc->hot, stub);
        return 0;
    } else {
        int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
        int32_t methods = (int32_t)(op->kind * sizeof(mx_kind_info_t) + offsetof(mx_kind_info_t, get_methods));
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, methods + (int32_t)offsetof(mx_obj_t, kind), cc->vm->kinds.table);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RAX, methods + (int32_t)offsetof(mx_obj_t, val));
        mx_jit_check_slot(cc, MX_X64_RDX, hint, op->key, MX_KIND_MIXED, stub);
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val_kind), op->hot.kind);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        return mx_jit_finish_get(cc, op->rec, op->out, mx_jit_cell(cc, op->hot.code), op->hot.kind, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val));
    }
}

bool mx_jit_is_udata_get(const mx_jit_cc_t *cc) {
    const mx_t *vm = cc->vm;
    const mx_code_get_t *op = (const void *)cc->ip;
    mx_obj_t handler = vm->kinds.ptr[vm->kinds.udata].ops[MX_OP_GET];
    bool is_field = (op->t.tag & 1) == 0 && (mx_kind_t)(op->t.tag >> 1) == vm->kinds.udata && (op->k.tag & 1) != 0 && (mx_kind_t)(op->k.tag >> 1) == MX_KIND_STRING;
    return is_field && !op->rec->has_cell_out && mx_jit_value_way(op->rec).code != NULL && mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_get.fn;
}

uint32_t mx_jit_get_udata(mx_jit_cc_t *cc) {
    mx_t *vm = cc->vm;
    const mx_code_get_t *op = (const void *)cc->ip;
    mx_jit_way_t way = mx_jit_value_way(op->rec);
    int32_t val_at = (int32_t)offsetof(mx_table_entry_t, val);
    mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)op->t.value);
    uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_TABLE_GET);
    mx_code_edge_t *target = mx_jit_cell(cc, way.code);
    mx_x64_cmp_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
    mx_x64_mov_ri(&cc->hot, MX_X64_RCX, vm->kinds.ptr[vm->kinds.udata].ops[MX_OP_GET].val.bits);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, mx_jit_kind_op_at(vm->kinds.udata, MX_OP_GET), MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_mov_rr(&cc->hot, MX_X64_RAX, t);
    mx_x64_mov_ri(&cc->hot, MX_X64_RDX, op->k.value);
    mx_jit_call_probe(cc, &cc->hot, MX_JIT_SLOT_CHAIN);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_jit_kind_ways(cc, op->rec, op->out, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), val_at, stub, NULL, 0, false);
    return mx_jit_finish_get(cc, op->rec, op->out, target, way.kind, MX_X64_RCX, val_at);
}

uint32_t mx_jit_get_var(mx_jit_cc_t *cc) {
    const mx_code_get_t *op = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    const mx_resume_t *rec = op->rec;
    uint32_t out = op->out;
    bool is_table_reg = (op->t.tag & 1) == 0 && (mx_kind_t)(op->t.tag >> 1) == cc->vm->kinds.table;
    mx_kind_t key_kind = (mx_kind_t)(op->k.tag >> 1);
    bool is_str = key_kind == MX_KIND_STRING;
    bool is_ref = key_kind == MX_KIND_FLOAT || key_kind == MX_KIND_CLOSURE || key_kind >= MX_KIND_FIRST_DATA;
    mx_jit_way_t way = mx_jit_value_way(rec);
    bool has_nil = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) != NULL;
    uint8_t known = mx_jit_known_entry(cc, &op->t, &op->k);
    uint8_t *known_code;
    if (known != MX_JIT_NONE) {
        known_code = mx_run_cache_find(&rec->cache, (UINT64_C(2) << 48) | cc->g[known].kind);
    } else {
        known_code = NULL;
    }
    if (mx_jit_is_udata_get(cc)) {
        return mx_jit_get_udata(cc);
    } else if (!is_table_reg ||(op->k.tag & 1) != 0 || (!is_str && !is_ref) || rec->has_cell_out || (way.code == NULL && !has_nil)) {
        mx_x64_jmp(&cc->hot, mx_jit_get_stub(cc, MX_HOP_TABLE_GET));
        return 0;
    } else if (known_code != NULL) {
        cc->age += 1;
        cc->g[known].age = cc->age;
        cc->g[known].is_pinned = true;
        return mx_jit_finish_get(cc, rec, out, mx_jit_cell(cc, known_code), cc->g[known].kind, known, 0);
    } else {
        uint32_t tabs = cc->off + (uint32_t)op->t.value;
        uint64_t entry = MX_JIT_ENTRY_KEY | (cc->off + (uint32_t)op->k.value);
        bool is_apart = out != (uint32_t)op->t.value && out != (uint32_t)op->k.value;
        bool is_walked = mx_jit_array_of(cc, tabs, UINT64_MAX) != MX_JIT_NONE;
        bool is_kept = is_apart && !is_walked && way.code != NULL && mx_jit_slot_reused(mx_resume_target(rec), (uint32_t)op->t.value, (uint32_t)op->k.value, MX_JIT_REUSE_DEPTH);
        int32_t val_at = (int32_t)offsetof(mx_table_entry_t, val);
        mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)op->t.value);
        mx_x64_reg_t k = mx_jit_use_g(cc, (uint32_t)op->k.value);
        uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_TABLE_GET);
        mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, k, key_kind, 0, 0, stub, UINT32_MAX, is_kept && is_str, UINT32_MAX);
        if (way.code == NULL) {
            mx_x64_patch(miss.found, stub);
            mx_x64_jmp(&cc->hot, miss.start);
            return 0;
        } else if (key_kind == MX_KIND_FLOAT) {
            mx_code_edge_t *float_target = mx_jit_cell(cc, way.code);
            mx_jit_float_entry(cc, t, k, way.kind, &miss, stub);
            if (is_kept) {
                mx_jit_make_array(cc, tabs, entry, way.kind, MX_X64_RCX, val_at);
            }
            return mx_jit_finish_get(cc, rec, out, float_target, way.kind, MX_X64_RCX, val_at);
        } else if (is_ref) {
            mx_code_edge_t *ref_target = mx_jit_cell(cc, way.code);
            mx_x64_jmp(&cc->hot, miss.start);
            mx_x64_patch(miss.found, cc->hot.p);
            mx_jit_kind_ways(cc, rec, out, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), val_at, stub, NULL, 0, false);
            if (is_kept) {
                mx_jit_make_array(cc, tabs, entry, way.kind, MX_X64_RCX, val_at);
            }
            return mx_jit_finish_get(cc, rec, out, ref_target, way.kind, MX_X64_RCX, val_at);
        } else if (op->in.is_known && !is_kept && mx_jit_is_std_get(cc->vm)) {
            mx_code_edge_t *up_target = mx_jit_cell(cc, way.code);
            uint8_t class = mx_jit_class_entry(cc, t, k, mx_jit_owner_of(cc, (uint32_t)op->t.value), &op->in, &miss);
            mx_jit_class_join(cc, miss.found, class);
            mx_jit_kind_ways(cc, rec, out, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), val_at, stub, miss.start, 0, false);
            return mx_jit_finish_get(cc, rec, out, up_target, way.kind, MX_X64_RCX, val_at);
        } else {
            mx_x64_load32(&cc->hot, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, look));
            mx_jit_hash_size(layout, &cc->hot, MX_X64_RCX, t);
            mx_x64_mov_ri(&cc->hot, MX_X64_RDX, MX_TABLE_HASH_MIN_CAP);
            mx_x64_shl32_cl(&cc->hot, MX_X64_RDX);
            mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RDX, -1);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_AND, MX_X64_RDX, MX_X64_RAX);
            mx_x64_lea_x2(&cc->hot, MX_X64_RDX, MX_X64_RDX, MX_X64_RDX, 0);
            mx_x64_load(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, entries));
            mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, miss.start);
            mx_x64_lea_x(&cc->hot, MX_X64_RCX, MX_X64_RCX, MX_X64_RDX, 0);
            mx_code_edge_t *target = mx_jit_cell(cc, way.code);
            if (miss.absent != stub) {
                mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_NIL);
                mx_x64_jcc(&cc->hot, MX_X64_CC_E, cc->cold.p);
                mx_x64_load32(&cc->cold, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, hash));
                mx_x64_test_rr(&cc->cold, MX_X64_RAX, MX_X64_RAX);
                mx_x64_jcc(&cc->cold, MX_X64_CC_E, miss.start);
                mx_x64_cmp32_rm(&cc->cold, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, look));
                mx_x64_jcc(&cc->cold, MX_X64_CC_NE, miss.start);
                mx_x64_cmp_mi(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
                mx_x64_jcc(&cc->cold, MX_X64_CC_NE, miss.start);
                mx_x64_jmp(&cc->cold, miss.absent);
            }
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss.start);
            mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), k);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss.start);
            mx_x64_patch(miss.found, cc->hot.p);
            mx_jit_kind_ways(cc, rec, out, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), val_at, stub, miss.start, 0, false);
            if (is_kept) {
                mx_jit_make_array(cc, tabs, entry, way.kind, MX_X64_RCX, val_at);
            }
            return mx_jit_finish_get(cc, rec, out, target, way.kind, MX_X64_RCX, val_at);
        }
    }
}

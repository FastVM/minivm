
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
        const uint64_t *live = mx_jit_live(cc, rec->target);
        mx_x64_load(&cc->hot, MX_X64_RAX, src, disp);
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
        const uint64_t *live = mx_jit_live(cc, rec->target);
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
        const uint64_t *live = mx_jit_live(cc, rec->target);
        mx_jit_flush_live(cc, &cc->cold, out, live, live);
        mx_x64_store_i32(&cc->cold, MX_X64_RBX, mx_jit_disp(out), 0);
        uint8_t *site = mx_jit_label_jmp(&cc->cold);
        mx_jit_edge_stub(cc, site, mx_jit_cell(cc, code), 0);
    }
}

mx_jit_miss_t mx_jit_miss_seq(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t key_kind, uint64_t lit, int32_t at, uint8_t *stub, uint32_t land_size, bool is_own) {
    mx_t *vm = cc->vm;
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
    } else {
        mx_x64_mov_ri(a, MX_X64_RCX, key_kind);
        mx_jit_call_probe(cc, a, MX_JIT_SLOT_LOOKUP_REF);
    }
    mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
    uint8_t *found = mx_jit_label(a, MX_X64_CC_E);
    uint8_t *nil_code = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48);
    uint8_t *absent;
    if (nil_code == NULL || rec->has_cell_out) {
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
        mx_x64_mov_ri(a, MX_X64_RDX, lit);
        mx_jit_call_probe(cc, a, MX_JIT_SLOT_PROBE);
        mx_x64_cmp32_ri(a, MX_X64_RAX, 1);
        mx_x64_jcc(a, MX_X64_CC_NE, stub);
        mx_x64_patch(plain, a->p);
    }
    if (land_size != UINT32_MAX) {
        mx_x64_cmp_mi(a, t, (int32_t)offsetof(mx_obj_table_t, entries), 0);
        mx_x64_jcc(a, MX_X64_CC_E, stub);
        mx_jit_check_size(cc, a, t, land_size, stub);
    }
    if (at != 0) {
        mx_x64_lea(a, MX_X64_RCX, MX_X64_RCX, -at);
    }
    uint8_t *site = mx_jit_label_jmp(a);
    return (mx_jit_miss_t) { .start = start, .found = site, .absent = absent };
}

uint32_t mx_jit_get_sk(mx_jit_cc_t *cc) {
    const mx_code_get_sk_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t out = op->out;
    mx_x64_reg_t t = mx_jit_use_g(cc, op->t);
    uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_TABLE_GET_SK);
    uint64_t hint = op->slot;
    bool has_nil = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) != NULL;
    mx_jit_way_t way = mx_jit_value_way(rec);
    bool has_hot = mx_jit_has_hot(&op->hot);
    bool has_value = !rec->has_cell_out && (has_hot || way.code != NULL);
    if (!has_value && !has_nil) {
        mx_x64_jmp(&cc->hot, stub);
        return 0;
    } else if (!has_value) {
        mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, MX_JIT_NONE, MX_KIND_STRING, op->key, 0, stub, UINT32_MAX, false);
        mx_x64_patch(miss.found, stub);
        mx_x64_jmp(&cc->hot, miss.start);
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
        uint32_t abs = cc->off + op->t;
        int32_t val_kind_at = (int32_t)offsetof(mx_table_entry_t, val_kind);
        int32_t val_at = (int32_t)offsetof(mx_table_entry_t, val);
        bool is_upslot = cc->upalias == abs && hint < (UINT64_C(1) << MX_JIT_UPSLOT_SHIFT);
        uint8_t slot;
        if (is_upslot) {
            slot = mx_jit_upslot_of(cc, cc->upalias_index, hint, op->key);
        } else {
            slot = mx_jit_slot_of(cc, abs, op->key);
        }
        if (slot != MX_JIT_NONE) {
            cc->age += 1;
            cc->g[slot].age = cc->age;
            cc->g[slot].is_pinned = true;
            mx_jit_kind_ways(cc, rec, out, kind, slot, val_kind_at, val_at, stub, 0, false);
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
            mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, MX_JIT_NONE, MX_KIND_STRING, op->key, at, stub, land_size, is_slot || is_upslot);
            bool is_merged = has_hint && rec->cache.more == NULL;
            mx_kind_t hint_kind;
            if (is_merged) {
                hint_kind = kind;
            } else {
                hint_kind = MX_KIND_MIXED;
            }
            if (has_hint && fact != MX_JIT_NONE) {
                cc->age += 1;
                cc->g[fact].age = cc->age;
                cc->g[fact].is_pinned = true;
                if (cc->g[fact].bits < size) {
                    mx_jit_check_size(cc, &cc->hot, t, size, miss.start);
                    cc->g[fact].bits = size;
                }
                mx_x64_mov_rr(&cc->hot, MX_X64_RCX, fact);
                mx_jit_check_kinds(cc, at, hint_kind, miss.start);
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, op->key);
                mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss.start);
            } else if (has_hint) {
                mx_jit_check_slot(cc, t, hint, op->key, hint_kind, miss.start);
            } else {
                mx_x64_jmp(&cc->hot, miss.start);
            }
            if (is_merged) {
                mx_x64_patch(miss.found, cc->cold.p);
                mx_x64_cmp16_mi(&cc->cold, MX_X64_RCX, at + val_kind_at, kind);
                mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
                mx_x64_jmp(&cc->cold, cc->hot.p);
            } else {
                mx_x64_patch(miss.found, cc->hot.p);
            }
            if (is_making) {
                mx_jit_make_fact(cc, t, abs, size);
            }
            if (!is_merged) {
                mx_jit_kind_ways(cc, rec, out, kind, MX_X64_RCX, at + val_kind_at, at + val_at, stub, 0, false);
            }
            if (is_slot) {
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

bool mx_jit_slot_reused(const mx_ir_block_t *block, uint32_t t, uint32_t k) {
    mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
    mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
    while (step.is_valid) {
        const mx_ir_instr_t *in = &step.instr;
        if (in->op == MX_IR_INSTR_OPCODE_TABLE_SET && mx_jit_arg_is(in->args[0], t) && mx_jit_arg_is(in->args[1], k)) {
            return true;
        } else if (mx_jit_arg_is(in->out, t) || mx_jit_arg_is(in->out, k)) {
            return false;
        }
        step = mx_ir_block_next(block, block->code_len, &cur);
    }
    if (block->branch_op == MX_IR_BRANCH_OPCODE_TABLE_GET) {
        mx_ir_branch_t br = mx_ir_block_branch(block);
        mx_ir_arg_read_t a0 = mx_ir_arg_read(br.args_enc);
        mx_ir_arg_read_t a1 = mx_ir_arg_read(a0.next);
        return mx_jit_arg_is(a0.arg, t) && mx_jit_arg_is(a1.arg, k);
    } else {
        return false;
    }
}

uint32_t mx_jit_get_int(mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_get_ir_t *ir = (const void *)cc->ip;
    const mx_code_get_ik_t *ik = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    uint32_t out;
    uint32_t treg;
    const mx_resume_t *rec;
    const mx_code_hot_t *hot;
    uint64_t at;
    if (hop == MX_HOP_TABLE_GET_IR) {
        out = ir->out;
        treg = ir->t;
        rec = ir->rec;
        hot = &ir->hot;
        at = 0;
    } else {
        out = ik->out;
        treg = ik->t;
        rec = ik->rec;
        hot = &ik->hot;
        at = (uint64_t)ik->k - 1;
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
        if (way.code == NULL || (hop == MX_HOP_TABLE_GET_IK && at >= (UINT64_C(1) << 24))) {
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
            if (known != MX_JIT_NONE) {
                cc->age += 1;
                cc->g[known].age = cc->age;
                cc->g[known].is_pinned = true;
                mx_jit_kind_ways(cc, rec, out, kind, known, (int32_t)offsetof(mx_obj_t, kind), (int32_t)offsetof(mx_obj_t, val), stub, 0, false);
                return mx_jit_finish_get(cc, rec, out, edge, kind, known, (int32_t)offsetof(mx_obj_t, val));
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
                    mx_x64_jcc(&cc->cold, MX_X64_CC_NE, stub);
                    mx_x64_load(&cc->cold, MX_X64_RAX, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
                    const uint64_t *live = mx_jit_live(cc, rec->target);
                    mx_jit_flush_live(cc, &cc->cold, out, live, live);
                    mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(out), MX_X64_RAX);
                    uint8_t *leave = mx_jit_label_jmp(&cc->cold);
                    mx_jit_edge_stub(cc, leave, edge, 0);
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
                if (cc->g[t].proof != MX_JIT_PROOF_PLAIN) {
                    mx_x64_test8_mi(&cc->hot, t, (int32_t)layout->table_plain.off, layout->table_plain.mask);
                    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
                    cc->g[t].proof = MX_JIT_PROOF_PLAIN;
                }
                int32_t disp;
                if (hop == MX_HOP_TABLE_GET_IR) {
                    mx_x64_lea(&cc->hot, MX_X64_RAX, k, -1);
                    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
                    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
                    mx_x64_jcc(&cc->hot, MX_X64_CC_AE, past);
                    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SHL, MX_X64_RAX, 4);
                    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, array));
                    disp = 0;
                } else {
                    mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)at);
                    mx_x64_jcc(&cc->hot, MX_X64_CC_BE, past);
                    mx_x64_load(&cc->hot, MX_X64_RAX, t, (int32_t)offsetof(mx_obj_table_t, array));
                    disp = (int32_t)(at * sizeof(mx_obj_t));
                }
                mx_jit_kind_ways(cc, rec, out, kind, MX_X64_RAX, disp + (int32_t)offsetof(mx_obj_t, kind), disp + (int32_t)offsetof(mx_obj_t, val), stub, 0, false);
                if (hop == MX_HOP_TABLE_GET_IR && out != treg && out != ir->k && mx_jit_slot_reused(rec->target, treg, ir->k)) {
                    mx_jit_make_array(cc, cc->off + treg, cc->off + ir->k);
                }
                return mx_jit_finish_get(cc, rec, out, edge, kind, MX_X64_RAX, disp + (int32_t)offsetof(mx_obj_t, val));
            }
        }
    }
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

uint32_t mx_jit_get_var(mx_jit_cc_t *cc) {
    const mx_code_get_t *op = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    const mx_resume_t *rec = op->rec;
    uint32_t out = op->out;
    bool is_table_reg = (op->t.tag & 1) == 0 && (mx_kind_t)(op->t.tag >> 1) == cc->vm->kinds.table;
    mx_kind_t key_kind = (mx_kind_t)(op->k.tag >> 1);
    bool is_str = key_kind == MX_KIND_STRING;
    bool is_ref = key_kind == MX_KIND_CLOSURE || key_kind >= MX_KIND_FIRST_DATA;
    mx_jit_way_t way = mx_jit_value_way(rec);
    bool has_nil = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) != NULL;
    if (!is_table_reg || (op->k.tag & 1) != 0 || (!is_str && !is_ref) || rec->has_cell_out || (way.code == NULL && !has_nil)) {
        mx_x64_jmp(&cc->hot, mx_jit_get_stub(cc, MX_HOP_TABLE_GET));
        return 0;
    } else {
        mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)op->t.value);
        mx_x64_reg_t k = mx_jit_use_g(cc, (uint32_t)op->k.value);
        uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_TABLE_GET);
        mx_jit_miss_t miss = mx_jit_miss_seq(cc, rec, out, t, k, key_kind, 0, 0, stub, UINT32_MAX, false);
        if (way.code == NULL) {
            mx_x64_patch(miss.found, stub);
            mx_x64_jmp(&cc->hot, miss.start);
            return 0;
        } else if (is_ref) {
            mx_code_edge_t *ref_target = mx_jit_cell(cc, way.code);
            mx_x64_jmp(&cc->hot, miss.start);
            mx_x64_patch(miss.found, cc->hot.p);
            mx_jit_kind_ways(cc, rec, out, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), (int32_t)offsetof(mx_table_entry_t, val), stub, 0, false);
            return mx_jit_finish_get(cc, rec, out, ref_target, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
        } else {
            int32_t size_at = (int32_t)layout->table_size.off;
            mx_x64_test8_mi(&cc->hot, t, (int32_t)layout->table_plain.off, layout->table_plain.mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
            mx_x64_test8_mi(&cc->hot, k, (int32_t)layout->str_rope.off, layout->str_rope.mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_x64_load32(&cc->hot, MX_X64_RAX, k, (int32_t)offsetof(mx_str_t, hash));
            mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
            mx_x64_movzx8(&cc->hot, MX_X64_RCX, t, size_at);
            mx_x64_and32_ri(&cc->hot, MX_X64_RCX, layout->table_size.mask);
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
                mx_x64_cmp_mi(&cc->cold, t, (int32_t)offsetof(mx_obj_table_t, meta), 0);
                mx_x64_jcc(&cc->cold, MX_X64_CC_NE, miss.start);
                mx_x64_jmp(&cc->cold, miss.absent);
            }
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss.start);
            mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, key), k);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss.start);
            mx_x64_patch(miss.found, cc->hot.p);
            mx_jit_kind_ways(cc, rec, out, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val_kind), (int32_t)offsetof(mx_table_entry_t, val), stub, 0, false);
            return mx_jit_finish_get(cc, rec, out, target, way.kind, MX_X64_RCX, (int32_t)offsetof(mx_table_entry_t, val));
        }
    }
}

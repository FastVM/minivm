
#include "opt.h"

bool mx_jit_home_typed(const mx_jit_home_t *home) {
    return (home->reg & MX_JIT_FACT) == 0 && home->kind != MX_KIND_NIL && home->phys < MX_JIT_XMM_ID;
}

bool mx_jit_home_ranged(const mx_jit_home_t *home) {
    return home->range == MX_JIT_RANGE_LE || home->range == MX_JIT_RANGE_LT || home->range == MX_JIT_RANGE_COVER;
}

const mx_jit_label_t *mx_jit_label_match(const mx_jit_cc_t *cc, const uint8_t *code, mx_jit_match_t match) {
    for (uint32_t i = 0; i < cc->nlabels; i++) {
        const mx_jit_label_t *label = &cc->labels[i];
        if (label->code == code && label->chain == cc->chain) {
            bool is_same = label->lazy == cc->lazy && mx_jit_sink_same(&label->sink, &cc->sink) && mx_jit_snug_holds(&cc->snug, &label->snug) && mx_jit_defer_same(label->defers, cc->defers);
            for (uint32_t h = 0; h < label->nhome && is_same; h++) {
                const mx_jit_home_t *home = &label->homes[h];
                uint8_t g = mx_jit_find(cc->g, 16, home->reg);
                if (home->lend != MX_JIT_LEND_NONE && (g == MX_JIT_NONE || cc->g[g].reg != home->reg || cc->g[g].lend != home->lend || cc->g[g].lent != home->lent)) {
                    is_same = false;
                } else if (home->is_const) {
                    is_same = g != MX_JIT_NONE && cc->g[g].is_const && cc->g[g].bits == home->bits;
                } else if ((home->reg & (MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT)) != 0) {
                    is_same = g != MX_JIT_NONE && cc->g[g].bits == home->bits && cc->g[g].kind == home->kind;
                } else if ((home->reg & MX_JIT_FACT) != 0) {
                    is_same = mx_jit_is_base(home->reg) || (g != MX_JIT_NONE && cc->g[g].bits >= home->bits);
                }
                if (mx_jit_home_typed(home)) {
                    is_same = is_same && g != MX_JIT_NONE && (match == MX_JIT_MATCH_GUARDED || cc->g[g].kind == home->kind);
                }
                if (mx_jit_home_ranged(home)) {
                    is_same = is_same && g != MX_JIT_NONE && (match == MX_JIT_MATCH_GUARDED || mx_jit_range_holds(&cc->g[g], home));
                }
            }
            if (is_same) {
                return label;
            }
        }
    }
    return NULL;
}

const mx_jit_label_t *mx_jit_label_of(const mx_jit_cc_t *cc, const uint8_t *code) {
    return mx_jit_label_match(cc, code, MX_JIT_MATCH_EXACT);
}

const mx_jit_label_t *mx_jit_label_guarded(const mx_jit_cc_t *cc, const uint8_t *code) {
    if (cc->sink.abs != UINT32_MAX) {
        return NULL;
    } else {
        return mx_jit_label_match(cc, code, MX_JIT_MATCH_GUARDED);
    }
}

void mx_jit_label_guards(mx_jit_cc_t *cc, const mx_jit_label_t *label, uint8_t *fail) {
    for (uint32_t h = 0; h < label->nhome; h++) {
        const mx_jit_home_t *home = &label->homes[h];
        uint8_t g = mx_jit_find(cc->g, 16, home->reg);
        if (mx_jit_home_typed(home) && cc->g[g].kind != home->kind) {
            mx_x64_cmp16_mi(&cc->hot, g, (int32_t)offsetof(mx_obj_table_t, akind), home->kind);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
        }
        if (mx_jit_home_ranged(home) && !mx_jit_range_holds(&cc->g[g], home)) {
            uint8_t limit = mx_jit_find(cc->g, 16, home->limit);
            if (limit == MX_JIT_NONE) {
                mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_home_disp(cc, home->limit));
                limit = MX_X64_RAX;
            }
            if (home->range == MX_JIT_RANGE_COVER) {
                mx_x64_load32(&cc->hot, MX_X64_RCX, g, (int32_t)offsetof(mx_obj_table_t, array_len));
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, limit, MX_X64_RCX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_G, fail);
            } else {
                mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, g, 1);
                mx_x64_jcc(&cc->hot, MX_X64_CC_L, fail);
                mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, g, limit);
                if (home->range == MX_JIT_RANGE_LT) {
                    mx_x64_jcc(&cc->hot, MX_X64_CC_GE, fail);
                } else {
                    mx_x64_jcc(&cc->hot, MX_X64_CC_G, fail);
                }
            }
        }
    }
}

void mx_jit_note_inner(mx_jit_cc_t *cc, const uint8_t *code) {
    bool is_noted = false;
    for (uint32_t i = 0; i < 16 && cc->nhead == 0; i++) {
        const mx_jit_cache_t *c = &cc->g[i];
        bool is_counter = c->is_used && c->range == MX_JIT_RANGE_SOFT_LE && (c->reg & MX_JIT_FACT) == 0 && c->lend == MX_JIT_LEND_NONE;
        bool is_known = false;
        for (uint32_t n = 0; n < cc->ninner; n++) {
            is_known = is_known || (cc->inner[n].code == code && cc->inner[n].index == c->reg);
        }
        if (is_counter && !is_known && cc->ninner < MX_JIT_NGPR) {
            cc->inner[cc->ninner] = (mx_jit_inner_t) { .code = code, .index = c->reg, .limit = c->limit };
            cc->ninner += 1;
        }
        is_noted = is_noted || is_counter;
    }
    for (uint32_t n = 0; n < cc->ninner; n++) {
        is_noted = is_noted || cc->inner[n].code == code;
    }
    if (!is_noted && cc->nhead == 0 && cc->ninner < MX_JIT_NGPR) {
        cc->inner[cc->ninner] = (mx_jit_inner_t) { .code = code, .index = UINT32_MAX, .limit = UINT32_MAX };
        cc->ninner += 1;
    }
}

uint8_t *mx_jit_inner_fail(mx_jit_cc_t *cc, uint8_t *code) {
    const uint64_t *live = mx_jit_live(cc, mx_code_version(code)->block);
    uint8_t *fail = cc->cold.p;
    mx_jit_frames_cold(cc, &cc->cold);
    mx_jit_flush_live(cc, &cc->cold, UINT32_MAX, live, live);
    uint8_t *site = mx_jit_label_jmp(&cc->cold);
    mx_jit_edge_stub(cc, site, mx_jit_cell(cc, code), 0);
    return fail;
}

bool mx_jit_kind_at(const mx_jit_cc_t *cc, const mx_version_t *target, uint32_t abs, mx_kind_t kind) {
    return abs >= cc->off && abs - cc->off < target->nkinds && target->kinds[abs - cc->off] == kind;
}

void mx_jit_inner_facts(mx_jit_cc_t *cc, uint8_t *code) {
    const mx_version_t *target = mx_code_version(code);
    mx_kind_t table = cc->vm->kinds.table;
    uint8_t *fail = NULL;
    bool is_loop = false;
    for (uint32_t n = 0; n < cc->ninner && cc->nhead != 0; n++) {
        const mx_jit_inner_t *rec = &cc->inner[n];
        is_loop = is_loop || rec->code == code;
        uint8_t j;
        if (rec->code == code && rec->index != UINT32_MAX && mx_jit_kind_at(cc, target, rec->index, MX_KIND_INT) && mx_jit_kind_at(cc, target, rec->limit, MX_KIND_INT)) {
            j = mx_jit_find(cc->g, 16, rec->index);
        } else {
            j = MX_JIT_NONE;
        }
        bool is_plain = j != MX_JIT_NONE && cc->g[j].reg == rec->index && cc->g[j].lend == MX_JIT_LEND_NONE && cc->g[j].range == MX_JIT_RANGE_NONE;
        if (is_plain) {
            if (fail == NULL) {
                fail = mx_jit_inner_fail(cc, code);
            }
            uint8_t limit = mx_jit_find(cc->g, 16, rec->limit);
            if (limit == MX_JIT_NONE) {
                mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_home_disp(cc, rec->limit));
                limit = MX_X64_RAX;
            }
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, j, 1);
            mx_x64_jcc(&cc->hot, MX_X64_CC_L, fail);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, j, limit);
            mx_x64_jcc(&cc->hot, MX_X64_CC_G, fail);
            cc->g[j].range = MX_JIT_RANGE_LE;
            cc->g[j].limit = rec->limit;
            for (uint32_t r = 0; r < cc->nreaches; r++) {
                uint8_t t;
                if (cc->reaches[r].index == rec->index && mx_jit_kind_at(cc, target, cc->reaches[r].table, table)) {
                    t = mx_jit_find(cc->g, 16, cc->reaches[r].table);
                } else {
                    t = MX_JIT_NONE;
                }
                if (t != MX_JIT_NONE && cc->g[t].reg == cc->reaches[r].table && cc->g[t].lend == MX_JIT_LEND_NONE && cc->g[t].range == MX_JIT_RANGE_NONE) {
                    mx_x64_load32(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, array_len));
                    mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, limit, MX_X64_RCX);
                    mx_x64_jcc(&cc->hot, MX_X64_CC_G, fail);
                    cc->g[t].range = MX_JIT_RANGE_COVER;
                    cc->g[t].limit = rec->limit;
                }
            }
        }
    }
    for (uint32_t w = 0; w < cc->nwants && is_loop; w++) {
        uint8_t t;
        if (mx_jit_kind_at(cc, target, cc->wants[w].abs, table)) {
            t = mx_jit_find(cc->g, 16, cc->wants[w].abs);
        } else {
            t = MX_JIT_NONE;
        }
        if (t != MX_JIT_NONE && cc->g[t].reg == cc->wants[w].abs && cc->g[t].lend == MX_JIT_LEND_NONE && cc->g[t].kind != cc->wants[w].kind) {
            if (fail == NULL) {
                fail = mx_jit_inner_fail(cc, code);
            }
            mx_x64_cmp16_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, akind), cc->wants[w].kind);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, fail);
            cc->g[t].kind = cc->wants[w].kind;
            cc->g[t].is_pinned = true;
            mx_jit_use_base(cc, t);
        }
    }
    mx_jit_unpin(cc);
}

bool mx_jit_can_stitch(const mx_jit_cc_t *cc, uint8_t *code) {
    if (code == NULL || cc->npend >= MX_JIT_STITCH_MAX) {
        return false;
    } else if (code == cc->first && cc->off == 0) {
        return true;
    } else {
        const mx_version_t *target = mx_code_version(code);
        const mx_version_t *first = mx_code_version(cc->first);
        if (target->is_hooked || target->tier->is_opt || target->block->func != cc->rb->block->func) {
            return false;
        } else if (target->block->id <= cc->rb->block->id && (mx_jit_has_label(cc, code) || cc->off != 0)) {
            return mx_jit_label_of(cc, code) != NULL || mx_jit_label_guarded(cc, code) != NULL;
        } else if (mx_jit_label_of(cc, code) != NULL) {
            return true;
        } else if (target->tier->is_loop && (target->block == first->block || (first->block->is_func && first->start_at == 0))) {
            return false;
        } else if (cc->nlabels + (cc->npend - cc->pend_at) >= MX_JIT_STITCH_MAX) {
            return false;
        } else {
            const mx_code_entry_t *entry = mx_code_entry(code);
            return !mx_jit_is_shared(cc, code) && (entry->entry != cc->vm->jit.back || mx_jit_is_warm(cc, entry->count));
        }
    }
}

bool mx_jit_is_warm(const mx_jit_cc_t *cc, uint32_t count) {
    if (mx_code_version(cc->first)->tier->is_wide) {
        return count != 0;
    } else {
        return (uint64_t)count * MX_JIT_STITCH_SKEW > cc->vm->jit.wait;
    }
}

bool mx_jit_is_shared(const mx_jit_cc_t *cc, uint8_t *code) {
    if (mx_code_version(cc->first)->tier->is_wide || mx_code_entry(code)->entry == cc->vm->jit.back) {
        return false;
    } else {
        cc->vm->jit.is_lean = true;
        return true;
    }
}

bool mx_jit_reaches(const mx_ir_block_t *from, const mx_ir_block_t *to, uint32_t depth) {
    if (from == to) {
        return true;
    } else if (from == NULL || depth == 0) {
        return false;
    } else {
        return mx_jit_reaches(mx_ir_block_target(from, 0), to, depth - 1) || mx_jit_reaches(mx_ir_block_target(from, 1), to, depth - 1);
    }
}

void mx_jit_push_pend(mx_jit_cc_t *cc, uint8_t *code, uint8_t *site) {
    mx_jit_pend_t *p = &cc->pend[cc->npend];
    cc->npend += 1;
    p->code = code;
    p->from = cc->code;
    p->call_ip = NULL;
    p->call_key = 0;
    p->back = NULL;
    p->site = site;
    p->rb = cc->rb;
    p->tail = cc->tail;
    p->link_tail = cc->link_tail;
    p->off = cc->off;
    p->nregs = cc->nregs;
    p->frame = cc->frame;
    p->room = cc->room;
    p->chain = cc->chain;
    p->ninline = cc->ninline;
    p->calm = cc->calm;
    p->lazy = cc->lazy;
    p->has_val = false;
    memcpy(p->defers, cc->defers, sizeof(p->defers));
    memcpy(p->stack, cc->stack, sizeof(mx_jit_inline_t) * cc->ninline);
    p->nhome = mx_jit_capture(cc, p->homes);
}

uint32_t mx_jit_resume(mx_jit_cc_t *cc) {
    const mx_jit_pend_t *p = &cc->pend[cc->pend_at];
    cc->pend_at += 1;
    if (p->back != NULL) {
        p->back->back = cc->hot.p;
        mx_x64_lea(&cc->hot, MX_X64_RBX, MX_X64_RBX, -mx_jit_disp(p->back_by));
    } else {
        mx_x64_patch(p->site, cc->hot.p);
    }
    cc->rb = p->rb;
    cc->code = p->from;
    cc->tail = p->tail;
    cc->link_tail = p->link_tail;
    cc->off = p->off;
    cc->nregs = p->nregs;
    cc->frame = p->frame;
    cc->room = p->room;
    cc->chain = p->chain;
    cc->ninline = p->ninline;
    cc->calm = p->calm;
    cc->fold.ip = NULL;
    cc->lazy = p->lazy;
    cc->sink.abs = UINT32_MAX;
    cc->snug.abs = UINT32_MAX;
    cc->hot.fp_run += 1;
    memcpy(cc->stack, p->stack, sizeof(mx_jit_inline_t) * p->ninline);
    mx_jit_restore(cc, p->homes, p->nhome);
    memcpy(cc->defers, p->defers, sizeof(cc->defers));
    if (p->back != NULL) {
        mx_kind_t kinds[3];
        for (uint32_t i = 0; i < 3; i++) {
            kinds[i] = mx_jit_key_kind(p->back->back_key, 3, i);
        }
        mx_jit_take_many(cc, p->back->out, kinds, p->back->want);
    } else if (p->has_val && p->val_kind == MX_KIND_FLOAT) {
        uint32_t x = mx_jit_def_x(cc, p->val_out);
        mx_x64_movq_xr(&cc->hot, x, MX_X64_RAX);
    } else if (p->has_val) {
        mx_x64_reg_t d = mx_jit_def_g(cc, p->val_out);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
    }
    if (p->call_ip != NULL && mx_jit_hop_of(cc->vm, (uintptr_t)mx_code_hop(p->call_ip)) == MX_HOP_CALL_META) {
        cc->ip = p->call_ip;
        return mx_jit_meta_resume(cc, (uint32_t)p->call_key);
    } else if (p->call_ip != NULL) {
        uint8_t *code = p->code;
        uint64_t key = p->call_key;
        cc->ip = p->call_ip;
        mx_x64_reg_t fn = mx_jit_use_g(cc, ((const mx_code_call_lua_t *)(const void *)cc->ip)->fn);
        uint8_t *stub = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_CALL_LUA);
        return mx_jit_call_inline(cc, fn, key, code, stub);
    } else {
        return mx_jit_continue(cc, p->code);
    }
}

void mx_jit_tails(mx_jit_cc_t *cc) {
    cc->tail = NULL;
    cc->link_tail = NULL;
}

void mx_jit_tail_code(mx_jit_cc_t *cc, mx_x64_t *a) {
    cc->tail = a->p;
    mx_x64_mov_ri(a, MX_X64_RDX, (uint64_t)(uintptr_t)cc->rb);
    mx_x64_jmp(a, cc->vm->jit.exit);
}

uint32_t mx_jit_continue(mx_jit_cc_t *cc, uint8_t *code) {
    if (cc->lazy != 0 && mx_code_version(code)->block->id <= cc->rb->block->id) {
        mx_jit_frames_flush(cc);
    }
    if (mx_jit_defer_is_back(cc, code) && mx_code_version(code)->start_at == 0) {
        mx_jit_defer_settle(cc, mx_code_version(code)->block);
    } else if (code == cc->first && cc->off == 0) {
        mx_jit_defer_make_all(cc);
        mx_jit_flush(cc);
    } else if (mx_jit_defer_any(cc) && mx_jit_label_of(cc, code) == NULL && (mx_jit_has_label(cc, code) || !mx_jit_can_stitch(cc, code))) {
        mx_jit_defer_make_all(cc);
        mx_jit_flush(cc);
    }
    const mx_jit_label_t *label = mx_jit_label_of(cc, code);
    if (code == cc->first && cc->off == 0) {
        mx_jit_sink_settle(cc, mx_code_version(code)->block);
        mx_jit_back_edge(cc);
        return 0;
    } else {
        mx_version_t *target = mx_code_version(code);
        bool is_back = target->block->id <= cc->rb->block->id;
        const mx_jit_label_t *guarded;
        if (label == NULL && is_back) {
            guarded = mx_jit_label_guarded(cc, code);
        } else {
            guarded = NULL;
        }
        if (is_back && (label != NULL || guarded != NULL)) {
            mx_jit_note_inner(cc, code);
        }
        if (label != NULL) {
            mx_jit_merge(cc, label->homes, label->nhome, mx_jit_live(cc, target->block));
            mx_jit_back_poll(cc, label, target);
            if (is_back) {
                mx_jit_back_heat(cc, label->homes, label->nhome, target);
            }
            mx_x64_jmp(&cc->hot, label->at);
            return 0;
        } else if (guarded != NULL) {
            const uint64_t *live = mx_jit_live(cc, target->block);
            uint8_t *fail = cc->cold.p;
            mx_jit_flush_live(cc, &cc->cold, UINT32_MAX, live, live);
            uint8_t *site = mx_jit_label_jmp(&cc->cold);
            mx_jit_edge_stub(cc, site, mx_jit_cell(cc, code), 0);
            mx_jit_label_guards(cc, guarded, fail);
            mx_jit_merge(cc, guarded->homes, guarded->nhome, live);
            mx_jit_back_poll(cc, guarded, target);
            mx_jit_back_heat(cc, guarded->homes, guarded->nhome, target);
            mx_x64_jmp(&cc->hot, guarded->at);
            return 0;
        } else if (is_back && (mx_jit_has_label(cc, code) || !mx_jit_can_stitch(cc, code))) {
            mx_jit_sink_settle(cc, target->block);
            const uint64_t *live = mx_jit_live(cc, target->block);
            mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
            if (cc->off == 0) {
                mx_jit_back_heat(cc, NULL, 0, target);
            }
            mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
            return 0;
        } else {
            if (is_back) {
                mx_jit_sink_settle(cc, target->block);
                mx_jit_stitch_poll(cc, target);
                mx_jit_stitch_heat(cc, target);
            }
            return mx_jit_stitch(cc, code);
        }
    }
}

void mx_jit_stitch_poll(mx_jit_cc_t *cc, mx_version_t *target) {
    if (cc->calm == 0) {
        return;
    }
    mx_x64_cmp8_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, cc->cold.p);
    mx_jit_spill(cc, &cc->cold);
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, 0);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)target);
    mx_x64_jmp(&cc->cold, cc->vm->jit.exit);
    cc->calm = 0;
}

bool mx_jit_has_label(const mx_jit_cc_t *cc, const uint8_t *code) {
    for (uint32_t i = 0; i < cc->nlabels; i++) {
        if (cc->labels[i].code == code && cc->labels[i].chain == cc->chain) {
            return true;
        }
    }
    return false;
}

void mx_jit_back_poll(mx_jit_cc_t *cc, const mx_jit_label_t *label, mx_version_t *target) {
    if (cc->calm <= label->calm) {
        return;
    }
    mx_x64_cmp8_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, cc->cold.p);
    for (uint32_t h = 0; h < label->nhome; h++) {
        const mx_jit_home_t *home = &label->homes[h];
        if (home->is_dirty && home->phys >= MX_JIT_XMM_ID) {
            mx_x64_movsd_store(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, home->reg), (uint32_t)home->phys - MX_JIT_XMM_ID);
        } else if (home->is_dirty) {
            mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, home->reg), home->phys);
        }
        if (home->lend == MX_JIT_LEND_DIRTY) {
            mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, home->lent), home->phys);
        }
    }
    mx_jit_defer_leave(cc, &cc->cold);
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, 0);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)target);
    mx_x64_jmp(&cc->cold, cc->vm->jit.exit);
}

void mx_jit_back_heat(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, mx_version_t *target) {
    if (mx_opt_can(cc->vm, target)) {
        uint8_t *site = cc->hot.p;
        mx_x64_alu32_mi8(&cc->hot, MX_X64_ALU_SUB, MX_X64_R12, (int32_t)offsetof(mx_t, jit.heat), 1);
        mx_x64_jcc(&cc->hot, MX_X64_CC_B, cc->cold.p);
        for (uint32_t h = 0; h < n; h++) {
            const mx_jit_home_t *home = &homes[h];
            if (home->is_dirty && home->phys >= MX_JIT_XMM_ID) {
                mx_x64_movsd_store(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, home->reg), (uint32_t)home->phys - MX_JIT_XMM_ID);
            } else if (home->is_dirty) {
                mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, home->reg), home->phys);
            }
            if (home->lend == MX_JIT_LEND_DIRTY) {
                mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_home_disp(cc, home->lent), home->phys);
            }
        }
        mx_jit_defer_leave(cc, &cc->cold);
        mx_jit_heat_leave(cc, target, site);
    }
}

void mx_jit_heat_leave(mx_jit_cc_t *cc, mx_version_t *target, const uint8_t *site) {
    mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)target);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)mx_code_version(cc->first));
    mx_x64_mov_rr(&cc->cold, MX_X64_RCX, MX_X64_RBX);
    mx_x64_mov_ri(&cc->cold, MX_X64_R8, (uint64_t)(uintptr_t)site);
    mx_x64_mov_ri(&cc->cold, MX_X64_R9, (uint64_t)(cc->hot.p - site));
    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_OPT_HEAT]);
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, 0);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)target);
    mx_x64_jmp(&cc->cold, cc->vm->jit.exit);
}

void mx_jit_stitch_heat(mx_jit_cc_t *cc, mx_version_t *target) {
    if (cc->off == 0 && mx_opt_can(cc->vm, target)) {
        uint8_t *site = cc->hot.p;
        mx_x64_alu32_mi8(&cc->hot, MX_X64_ALU_SUB, MX_X64_R12, (int32_t)offsetof(mx_t, jit.heat), 1);
        mx_x64_jcc(&cc->hot, MX_X64_CC_B, cc->cold.p);
        mx_jit_spill(cc, &cc->cold);
        mx_jit_heat_leave(cc, target, site);
    }
}

void mx_jit_snapshot(mx_jit_cc_t *cc) {
    const mx_version_t *first = mx_code_version(cc->first);
    const uint64_t *live = mx_jit_live(cc, first->block);
    for (uint32_t i = 0; i < MX_JIT_NPHYS; i++) {
        const mx_jit_cache_t *c;
        if (i < 16) {
            c = &cc->g[i];
        } else {
            c = &cc->x[i - 16];
        }
        bool is_kept;
        if (c->is_used && (c->reg & MX_JIT_FACT) != 0) {
            is_kept = mx_jit_head_fact(cc, c, first, live);
        } else {
            bool is_cell = (c->reg < cc->rb->nout && mx_kind_is_cell(cc->rb->out[c->reg])) || (c->reg < first->nkinds && mx_kind_is_cell(first->kinds[c->reg]));
            is_kept = c->is_used && c->reg < cc->nregs && !is_cell && mx_ir_live_test(live, c->reg);
        }
        if (is_kept) {
            bool is_placed = false;
            for (uint32_t s = 0; s < cc->nsnap; s++) {
                if (cc->snap[s].reg == c->reg) {
                    cc->snap[s].is_dirty = cc->snap[s].is_dirty || c->is_dirty;
                    if (c->bits < cc->snap[s].bits) {
                        cc->snap[s].bits = c->bits;
                    }
                    mx_jit_range_t range = mx_jit_head_range(c);
                    if (cc->snap[s].range == MX_JIT_RANGE_NONE && range != MX_JIT_RANGE_NONE) {
                        cc->snap[s].range = range;
                        cc->snap[s].limit = c->limit;
                    } else if (cc->snap[s].range != MX_JIT_RANGE_NONE && range != MX_JIT_RANGE_NONE && (range != cc->snap[s].range || c->limit != cc->snap[s].limit)) {
                        cc->snap[s].range = MX_JIT_RANGE_SOFT_LT;
                    }
                    is_placed = true;
                } else if (cc->snap[s].phys == i) {
                    is_placed = true;
                }
            }
            if (!is_placed) {
                cc->snap[cc->nsnap] = (mx_jit_home_t) { .bits = c->bits, .reg = c->reg, .limit = c->limit, .phys = (uint8_t)i, .range = mx_jit_head_range(c), .is_dirty = c->is_dirty };
                cc->nsnap += 1;
            }
        }
    }
    for (uint32_t s = 0; s < cc->nsnap; s++) {
        mx_jit_home_t *home = &cc->snap[s];
        bool is_int = home->reg < first->nkinds && first->kinds[home->reg] == MX_KIND_INT && home->limit < first->nkinds && first->kinds[home->limit] == MX_KIND_INT;
        if (home->range == MX_JIT_RANGE_COVER || home->range == MX_JIT_RANGE_SOFT_LT) {
            home->range = MX_JIT_RANGE_NONE;
        }
        if (first->tier->has_head_miss || !is_int || home->phys >= MX_JIT_XMM_ID || (home->reg & MX_JIT_FACT) != 0) {
            home->range = MX_JIT_RANGE_NONE;
        }
    }
    for (uint32_t r = 0; r < cc->nreaches; r++) {
        const mx_jit_reach_t *reach = &cc->reaches[r];
        const mx_jit_home_t *index = NULL;
        for (uint32_t s = 0; s < cc->nsnap; s++) {
            if (cc->snap[s].reg == reach->index && cc->snap[s].range == MX_JIT_RANGE_LE) {
                index = &cc->snap[s];
            }
        }
        for (uint32_t s = 0; s < cc->nsnap && index != NULL; s++) {
            mx_jit_home_t *home = &cc->snap[s];
            if (home->reg == reach->table && home->phys < MX_JIT_XMM_ID && reach->table < first->nkinds && first->kinds[reach->table] == cc->vm->kinds.table) {
                home->range = MX_JIT_RANGE_COVER;
                home->limit = index->limit;
            }
        }
    }
    for (uint32_t w = 0; w < cc->nwants && !first->tier->has_head_miss; w++) {
        const mx_jit_want_t *want = &cc->wants[w];
        for (uint32_t s = 0; s < cc->nsnap; s++) {
            mx_jit_home_t *home = &cc->snap[s];
            if (home->reg == want->abs && home->phys < MX_JIT_XMM_ID && want->abs < first->nkinds && first->kinds[want->abs] == cc->vm->kinds.table) {
                home->kind = want->kind;
                mx_jit_snapshot_base(cc, want->abs);
            }
        }
    }
    mx_jit_snapshot_upvals(cc);
}

void mx_jit_snapshot_base(mx_jit_cc_t *cc, uint32_t abs) {
    uint32_t reg = mx_jit_base_fact(abs);
    uint8_t phys = MX_JIT_NONE;
    bool is_placed = false;
    for (uint32_t r = 0; r < MX_JIT_NGPR; r++) {
        bool is_taken = false;
        for (uint32_t s = 0; s < cc->nsnap; s++) {
            is_taken = is_taken || cc->snap[s].phys == mx_jit_gprs[r];
            is_placed = is_placed || cc->snap[s].reg == reg;
        }
        if (!is_taken && phys == MX_JIT_NONE) {
            phys = mx_jit_gprs[r];
        }
    }
    if (phys != MX_JIT_NONE && !is_placed && cc->nsnap + 2 < MX_JIT_NGPR) {
        cc->snap[cc->nsnap] = (mx_jit_home_t) { .reg = reg, .phys = phys };
        cc->nsnap += 1;
    }
}

mx_jit_range_t mx_jit_head_range(const mx_jit_cache_t *c) {
    if (c->range == MX_JIT_RANGE_LE || c->range == MX_JIT_RANGE_SOFT_LE) {
        return MX_JIT_RANGE_LE;
    } else {
        return MX_JIT_RANGE_NONE;
    }
}

bool mx_jit_range_holds(const mx_jit_cache_t *c, const mx_jit_home_t *home) {
    bool is_same = c->range == home->range;
    bool is_sharper = home->range == MX_JIT_RANGE_LE && c->range == MX_JIT_RANGE_LT;
    return c->limit == home->limit && (is_same || is_sharper);
}

bool mx_jit_head_fact(const mx_jit_cc_t *cc, const mx_jit_cache_t *c, const mx_version_t *first, const uint64_t *live) {
    uint32_t owner = mx_jit_fact_owner(c->reg);
    if (mx_jit_is_boff(c->reg)) {
        return owner == 0;
    } else if (mx_jit_is_walk(c->reg, c->bits)) {
        return owner < cc->nregs && owner < first->nkinds && first->kinds[owner] == cc->vm->kinds.table && mx_ir_live_test(live, owner);
    } else {
        return (c->reg & (MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT)) == 0 && owner < cc->nregs && owner < first->nkinds && first->kinds[owner] == cc->vm->kinds.table && mx_ir_live_test(live, owner) && c->bits <= MX_JIT_BLANK_BITS;
    }
}

void mx_jit_snapshot_upvals(mx_jit_cc_t *cc) {
    const mx_version_t *first = mx_code_version(cc->first);
    for (uint32_t i = 0; i < cc->nseen && !first->tier->has_head_miss; i++) {
        bool has_owner = !mx_jit_is_upslot(cc->seen[i].reg);
        for (uint32_t s = 0; s < cc->nsnap; s++) {
            has_owner = has_owner || cc->snap[s].reg == mx_jit_upval_fact(0, mx_jit_upslot_index(cc->seen[i].reg));
        }
        uint8_t phys = MX_JIT_NONE;
        for (uint32_t r = 0; r < MX_JIT_NGPR; r++) {
            bool is_taken = false;
            for (uint32_t s = 0; s < cc->nsnap; s++) {
                is_taken = is_taken || cc->snap[s].phys == mx_jit_gprs[r] || cc->snap[s].reg == cc->seen[i].reg;
            }
            if (!is_taken && phys == MX_JIT_NONE) {
                phys = mx_jit_gprs[r];
            }
        }
        if (phys != MX_JIT_NONE && has_owner) {
            cc->snap[cc->nsnap] = (mx_jit_home_t) { .bits = cc->seen[i].bits, .reg = cc->seen[i].reg, .phys = phys };
            cc->nsnap += 1;
        }
    }
}

void mx_jit_head_facts(mx_jit_cc_t *cc) {
    uint8_t *miss = NULL;
    for (uint32_t h = 0; h < cc->nhead; h++) {
        const mx_jit_home_t *home = &cc->head[h];
        if ((home->reg & MX_JIT_FACT) == 0 && home->kind != MX_KIND_NIL && home->phys < MX_JIT_XMM_ID) {
            if (miss == NULL) {
                miss = mx_jit_head_miss_stub(cc);
            }
            mx_x64_cmp16_mi(&cc->hot, home->phys, (int32_t)offsetof(mx_obj_table_t, akind), home->kind);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
            cc->g[home->phys].kind = home->kind;
        }
        if (home->range != MX_JIT_RANGE_NONE) {
            if (miss == NULL) {
                miss = mx_jit_head_miss_stub(cc);
            }
            mx_jit_head_range_guard(cc, home, miss);
        }
        if (mx_jit_is_boff(home->reg)) {
            mx_jit_load_boff(cc, home->phys);
        } else if ((home->reg & MX_JIT_FACT) != 0 && !mx_jit_is_upslot(home->reg) && !mx_jit_is_walk(home->reg, home->bits)) {
            uint32_t owner = mx_jit_fact_owner(home->reg);
            mx_x64_reg_t src = MX_X64_RDX;
            for (uint32_t s = 0; s < cc->nhead; s++) {
                if (cc->head[s].reg == owner && cc->head[s].phys < MX_JIT_XMM_ID) {
                    src = cc->head[s].phys;
                }
            }
            if (src == MX_X64_RDX) {
                mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RBX, mx_jit_disp(owner));
            }
            if (mx_jit_is_base(home->reg)) {
                mx_x64_load(&cc->hot, home->phys, src, (int32_t)offsetof(mx_obj_table_t, slots));
            } else if ((home->reg & MX_JIT_FACT_UPVAL) != 0) {
                if (miss == NULL) {
                    miss = mx_jit_head_miss_stub(cc);
                }
                mx_jit_upval_fetch(&cc->hot, src, home->reg & 0xff);
                mx_x64_cmp32_ri(&cc->hot, MX_X64_RCX, mx_jit_upval_kind(home->bits));
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
                if (home->bits > UINT16_MAX) {
                    mx_x64_mov_ri(&cc->hot, MX_X64_RCX, home->bits);
                    mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_closure_t, block), MX_X64_RCX);
                    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
                }
                mx_x64_mov_rr(&cc->hot, home->phys, MX_X64_RAX);
            } else {
                uint8_t *blank = cc->cold.p;
                mx_x64_mov_ri(&cc->cold, home->phys, (uint64_t)(uintptr_t)cc->vm->jit.blank);
                uint8_t *back = mx_jit_label_jmp(&cc->cold);
                mx_jit_check_room(&cc->vm->jit.layout, &cc->hot, src, (uint32_t)home->bits, blank);
                mx_x64_load(&cc->hot, home->phys, src, (int32_t)offsetof(mx_obj_table_t, entries));
                mx_x64_patch(back, cc->hot.p);
            }
        }
    }
    for (uint32_t h = 0; h < cc->nhead; h++) {
        const mx_jit_home_t *home = &cc->head[h];
        if (mx_jit_is_upslot(home->reg)) {
            mx_jit_head_upslot(cc, home);
        } else if (mx_jit_is_walk(home->reg, home->bits) && home->reg == mx_jit_walk_cur(mx_jit_fact_owner(home->reg))) {
            mx_jit_head_walk(cc, home);
        }
    }
}

void mx_jit_head_range_guard(mx_jit_cc_t *cc, const mx_jit_home_t *home, uint8_t *miss) {
    mx_x64_reg_t limit = MX_X64_RAX;
    for (uint32_t s = 0; s < cc->nhead; s++) {
        if (cc->head[s].reg == home->limit && cc->head[s].phys < MX_JIT_XMM_ID) {
            limit = cc->head[s].phys;
        }
    }
    if (limit == MX_X64_RAX) {
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_disp(home->limit));
    }
    if (home->range == MX_JIT_RANGE_COVER) {
        mx_x64_load32(&cc->hot, MX_X64_RCX, home->phys, (int32_t)offsetof(mx_obj_table_t, array_len));
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, limit, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_G, miss);
    } else {
        mx_x64_alu_ri(&cc->hot, MX_X64_ALU_CMP, home->phys, 1);
        mx_x64_jcc(&cc->hot, MX_X64_CC_L, miss);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, home->phys, limit);
        mx_x64_jcc(&cc->hot, MX_X64_CC_G, miss);
    }
    cc->g[home->phys].range = home->range;
    cc->g[home->phys].limit = home->limit;
}

void mx_jit_head_walk(mx_jit_cc_t *cc, const mx_jit_home_t *home) {
    uint32_t owner = mx_jit_fact_owner(home->reg);
    uint32_t end = mx_jit_walk_end(owner);
    uint8_t phys_end = MX_JIT_NONE;
    mx_x64_reg_t src = MX_X64_RDX;
    for (uint32_t s = 0; s < cc->nhead; s++) {
        if (cc->head[s].reg == end && cc->head[s].bits == UINT64_MAX) {
            phys_end = cc->head[s].phys;
        } else if (cc->head[s].reg == owner && cc->head[s].phys < MX_JIT_XMM_ID) {
            src = cc->head[s].phys;
        }
    }
    if (phys_end == MX_JIT_NONE) {
        mx_x64_mov_ri(&cc->hot, home->phys, (uint64_t)(uintptr_t)(cc->vm->jit.blank + sizeof(mx_table_entry_t)));
    } else {
        if (src == MX_X64_RDX) {
            mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RBX, mx_jit_disp(owner));
        }
        mx_jit_walk_load(cc, &cc->hot, src, home->phys, phys_end);
    }
}

void mx_jit_head_upslot(mx_jit_cc_t *cc, const mx_jit_home_t *home) {
    uint64_t hint = mx_jit_upslot_hint(home->reg);
    int32_t at = (int32_t)(hint * sizeof(mx_table_entry_t));
    uint32_t owner = mx_jit_upval_fact(0, mx_jit_upslot_index(home->reg));
    mx_x64_reg_t src = MX_X64_RAX;
    for (uint32_t s = 0; s < cc->nhead; s++) {
        if (cc->head[s].reg == owner) {
            src = cc->head[s].phys;
        }
    }
    uint8_t *blank = cc->cold.p;
    mx_x64_mov_ri(&cc->cold, home->phys, (uint64_t)(uintptr_t)cc->vm->jit.blank);
    uint8_t *back = mx_jit_label_jmp(&cc->cold);
    mx_jit_check_room(&cc->vm->jit.layout, &cc->hot, src, mx_jit_size_for(hint), blank);
    mx_x64_load(&cc->hot, MX_X64_RCX, src, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_KIND_STRING);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, blank);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, home->bits);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, blank);
    mx_x64_lea(&cc->hot, home->phys, MX_X64_RCX, at);
    mx_x64_patch(back, cc->hot.p);
}

uint8_t *mx_jit_head_miss_stub(mx_jit_cc_t *cc) {
    uint8_t *miss = cc->cold.p;
    for (uint32_t s = 0; s < cc->nhead; s++) {
        const mx_jit_home_t *other = &cc->head[s];
        if (other->is_dirty && other->phys >= MX_JIT_XMM_ID) {
            mx_x64_movsd_store(&cc->cold, MX_X64_RBX, mx_jit_disp(other->reg), (uint32_t)other->phys - MX_JIT_XMM_ID);
        } else if (other->is_dirty) {
            mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(other->reg), other->phys);
        }
    }
    mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)mx_code_version(cc->first));
    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_HEAD_MISS]);
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, sizeof(mx_code_entry_t));
    mx_x64_jmp(&cc->cold, cc->first_tail);
    return miss;
}

bool mx_jit_head_ready(const mx_jit_cc_t *cc) {
    bool is_ready = true;
    for (uint32_t h = 0; h < cc->nhead && is_ready; h++) {
        const mx_jit_home_t *home = &cc->head[h];
        uint8_t g = mx_jit_find(cc->g, 16, home->reg);
        if ((home->reg & (MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT)) != 0) {
            is_ready = g != MX_JIT_NONE && cc->g[g].bits == home->bits;
        } else if ((home->reg & MX_JIT_FACT) != 0) {
            is_ready = mx_jit_is_base(home->reg) || (g != MX_JIT_NONE && cc->g[g].bits >= home->bits);
        }
        if ((home->reg & MX_JIT_FACT) == 0 && home->kind != MX_KIND_NIL && home->phys < MX_JIT_XMM_ID) {
            is_ready = is_ready && g != MX_JIT_NONE && cc->g[g].kind == home->kind;
        }
        if (home->range != MX_JIT_RANGE_NONE) {
            is_ready = is_ready && g != MX_JIT_NONE && mx_jit_range_holds(&cc->g[g], home);
        }
    }
    return is_ready;
}

void mx_jit_back_edge(mx_jit_cc_t *cc) {
    mx_jit_mul_edge(cc);
    mx_jit_snapshot(cc);
    const mx_version_t *first = mx_code_version(cc->first);
    const uint64_t *live = mx_jit_live(cc, first->block);
    uint8_t *to;
    if (mx_jit_head_ready(cc)) {
        mx_jit_merge(cc, cc->head, cc->nhead, live);
        to = cc->head_label;
    } else {
        mx_jit_home_t homes[MX_JIT_NHOME];
        uint32_t n = 0;
        for (uint32_t h = 0; h < cc->nhead; h++) {
            if ((cc->head[h].reg & MX_JIT_FACT) == 0) {
                homes[n] = cc->head[h];
                n += 1;
            }
        }
        mx_jit_merge(cc, homes, n, live);
        to = cc->fact_label;
    }
    mx_jit_back_heat(cc, cc->head, cc->nhead, mx_code_version(cc->first));
    if (cc->calm != 0) {
        uint8_t *poll = cc->cold.p;
        for (uint32_t h = 0; h < cc->nhead; h++) {
            const mx_jit_home_t *home = &cc->head[h];
            if (home->is_dirty && home->phys >= MX_JIT_XMM_ID) {
                mx_x64_movsd_store(&cc->cold, MX_X64_RBX, mx_jit_disp(home->reg), (uint32_t)home->phys - MX_JIT_XMM_ID);
            } else if (home->is_dirty) {
                mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(home->reg), home->phys);
            }
        }
        mx_x64_mov_ri(&cc->cold, MX_X64_RAX, 0);
        mx_x64_jmp(&cc->cold, cc->first_tail);
        mx_x64_cmp8_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, poll);
    }
    mx_x64_jmp(&cc->hot, to);
}

uint32_t mx_jit_stitch(mx_jit_cc_t *cc, uint8_t *code) {
    mx_x64_settle(&cc->hot);
    mx_version_t *target = mx_code_version(code);
    const uint64_t *live = mx_jit_live(cc, target->block);
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t reg = cc->g[i].reg;
        bool is_dead = cc->g[i].is_used && (reg & MX_JIT_FACT_UPVAL) == 0 && !mx_jit_keep(cc, mx_jit_fact_owner(reg), live, live);
        if (is_dead && cc->g[i].lend != MX_JIT_LEND_NONE) {
            cc->g[i].reg = cc->g[i].lent;
            cc->g[i].is_dirty = cc->g[i].lend == MX_JIT_LEND_DIRTY;
            cc->g[i].lend = MX_JIT_LEND_NONE;
        } else if (is_dead) {
            cc->g[i].is_used = false;
            cc->g[i].is_dirty = false;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && !mx_jit_keep(cc, cc->x[i].reg, live, live)) {
            cc->x[i].is_used = false;
            cc->x[i].is_dirty = false;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX && target->start_at == 0; i++) {
        if (!mx_jit_defer_is_live(cc, i, live, live)) {
            cc->defers[i].n = 0;
        }
    }
    cc->upalias = UINT32_MAX;
    cc->fold.ip = NULL;
    mx_jit_inner_facts(cc, code);
    cc->rb = target;
    cc->code = code;
    cc->ip = code;
    mx_jit_label_t *label = &cc->labels[cc->nlabels];
    cc->nlabels += 1;
    label->code = code;
    label->at = cc->hot.p;
    label->chain = cc->chain;
    label->lazy = cc->lazy;
    label->sink = cc->sink;
    label->snug = cc->snug;
    memcpy(label->defers, cc->defers, sizeof(label->defers));
    label->calm = cc->calm;
    label->nhome = mx_jit_capture(cc, label->homes);
    mx_jit_tails(cc);
    return sizeof(mx_code_entry_t);
}

const uint64_t *mx_jit_live(mx_jit_cc_t *cc, mx_ir_block_t *block) {
    if (!block->func->has_live) {
        mx_ir_liveness(cc->vm, mx_ir_func_head(block));
    }
    return mx_ir_block_live(block);
}

bool mx_jit_hop_quiet(mx_hop_t hop) {
    switch (hop) {
        case MX_HOP_MOVE_R:
        case MX_HOP_MOVE_I:
        case MX_HOP_SET_KIND:
        case MX_HOP_ADD_I64_RR:
        case MX_HOP_ADD_I64_RI:
        case MX_HOP_ADD_I64_IR:
        case MX_HOP_SUB_I64_RR:
        case MX_HOP_SUB_I64_RI:
        case MX_HOP_SUB_I64_IR:
        case MX_HOP_MUL_I64_RR:
        case MX_HOP_MUL_I64_RI:
        case MX_HOP_MUL_I64_IR:
        case MX_HOP_IDIV_I64_RR:
        case MX_HOP_IDIV_I64_RI:
        case MX_HOP_IDIV_I64_IR:
        case MX_HOP_MOD_I64_RR:
        case MX_HOP_MOD_I64_RI:
        case MX_HOP_MOD_I64_IR:
        case MX_HOP_BAND_I64_RR:
        case MX_HOP_BAND_I64_RI:
        case MX_HOP_BAND_I64_IR:
        case MX_HOP_BOR_I64_RR:
        case MX_HOP_BOR_I64_RI:
        case MX_HOP_BOR_I64_IR:
        case MX_HOP_BXOR_I64_RR:
        case MX_HOP_BXOR_I64_RI:
        case MX_HOP_BXOR_I64_IR:
        case MX_HOP_SHL_I64_RR:
        case MX_HOP_SHL_I64_RI:
        case MX_HOP_SHL_I64_IR:
        case MX_HOP_SHR_I64_RR:
        case MX_HOP_SHR_I64_RI:
        case MX_HOP_SHR_I64_IR:
        case MX_HOP_ADD_F64_RR:
        case MX_HOP_ADD_F64_RI:
        case MX_HOP_ADD_F64_IR:
        case MX_HOP_SUB_F64_RR:
        case MX_HOP_SUB_F64_RI:
        case MX_HOP_SUB_F64_IR:
        case MX_HOP_MUL_F64_RR:
        case MX_HOP_MUL_F64_RI:
        case MX_HOP_MUL_F64_IR:
        case MX_HOP_DIV_F64_RR:
        case MX_HOP_DIV_F64_RI:
        case MX_HOP_DIV_F64_IR:
        case MX_HOP_TO_F64:
        case MX_HOP_DIV_INT_INT:
        case MX_HOP_NEG_I64:
        case MX_HOP_NEG_F64:
        case MX_HOP_BNOT_I64:
        case MX_HOP_LEN_STR:
        case MX_HOP_LEN_TABLE:
        case MX_HOP_BR_BOOL:
        case MX_HOP_BR_LT_I64_RR:
        case MX_HOP_BR_LT_I64_RI:
        case MX_HOP_BR_LT_I64_IR:
        case MX_HOP_BR_LE_I64_RR:
        case MX_HOP_BR_LE_I64_RI:
        case MX_HOP_BR_LE_I64_IR:
        case MX_HOP_BR_EQ_I64_RR:
        case MX_HOP_BR_EQ_I64_RI:
        case MX_HOP_BR_EQ_I64_IR:
        case MX_HOP_BR_EQ_RAW:
        case MX_HOP_BR_LT_F64_RR:
        case MX_HOP_BR_LT_F64_RI:
        case MX_HOP_BR_LT_F64_IR:
        case MX_HOP_BR_LE_F64_RR:
        case MX_HOP_BR_LE_F64_RI:
        case MX_HOP_BR_LE_F64_IR:
        case MX_HOP_BR_EQ_F64_RR:
        case MX_HOP_BR_EQ_F64_RI:
        case MX_HOP_BR_EQ_F64_IR:
        case MX_HOP_TABLE_GET_SK:
        case MX_HOP_TABLE_GET_IR:
        case MX_HOP_TABLE_GET_IK:
        case MX_HOP_TABLE_GET:
        case MX_HOP_METHOD_GET_SK:
        case MX_HOP_UPVAL_GET:
        case MX_HOP_UPVAL_GUARD:
        case MX_HOP_CALL_LUA:
        case MX_HOP_TAILCALL_LUA:
        case MX_HOP_RETURN0:
        case MX_HOP_RETURN1:
        case MX_HOP_RETURN:
        case MX_HOP_GOTO:
        case MX_HOP_GOTO_HOT: {
            return true;
        }
        default: {
            return false;
        }
    }
}

bool mx_jit_hop_lagless(mx_hop_t hop) {
    switch (hop) {
        case MX_HOP_MOVE_R:
        case MX_HOP_MOVE_I:
        case MX_HOP_SET_KIND:
        case MX_HOP_ADD_I64_RR:
        case MX_HOP_ADD_I64_RI:
        case MX_HOP_ADD_I64_IR:
        case MX_HOP_SUB_I64_RR:
        case MX_HOP_SUB_I64_RI:
        case MX_HOP_SUB_I64_IR:
        case MX_HOP_MUL_I64_RR:
        case MX_HOP_MUL_I64_RI:
        case MX_HOP_MUL_I64_IR:
        case MX_HOP_BAND_I64_RR:
        case MX_HOP_BAND_I64_RI:
        case MX_HOP_BAND_I64_IR:
        case MX_HOP_BOR_I64_RR:
        case MX_HOP_BOR_I64_RI:
        case MX_HOP_BOR_I64_IR:
        case MX_HOP_BXOR_I64_RR:
        case MX_HOP_BXOR_I64_RI:
        case MX_HOP_BXOR_I64_IR:
        case MX_HOP_SHL_I64_RI:
        case MX_HOP_SHR_I64_RI:
        case MX_HOP_ADD_F64_RR:
        case MX_HOP_ADD_F64_RI:
        case MX_HOP_ADD_F64_IR:
        case MX_HOP_SUB_F64_RR:
        case MX_HOP_SUB_F64_RI:
        case MX_HOP_SUB_F64_IR:
        case MX_HOP_MUL_F64_RR:
        case MX_HOP_MUL_F64_RI:
        case MX_HOP_MUL_F64_IR:
        case MX_HOP_DIV_F64_RR:
        case MX_HOP_DIV_F64_RI:
        case MX_HOP_DIV_F64_IR:
        case MX_HOP_TO_F64:
        case MX_HOP_DIV_INT_INT:
        case MX_HOP_NEG_I64:
        case MX_HOP_NEG_F64:
        case MX_HOP_BNOT_I64:
        case MX_HOP_TABLE_GET_IR:
        case MX_HOP_TABLE_GET_IK:
        case MX_HOP_UPVAL_GET:
        case MX_HOP_CALL_LUA:
        case MX_HOP_RETURN0:
        case MX_HOP_RETURN1: {
            return true;
        }
        default: {
            return false;
        }
    }
}

void mx_jit_unit_count(mx_jit_cc_t *cc) {
    cc->count_at = cc->hot.p;
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)mx_version_tier(mx_code_version(cc->first)));
    mx_x64_alu32_mi8(&cc->hot, MX_X64_ALU_SUB, MX_X64_RAX, (int32_t)offsetof(mx_version_tier_t, lean_runs), 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_B, cc->cold.p);
    cc->count_len = (size_t)(cc->hot.p - cc->count_at);
    mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)mx_code_version(cc->first));
    mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_WIDEN]);
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, (uint64_t)(uintptr_t)cc->first);
    mx_x64_jmp_m(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
}

void mx_jit_unit(mx_jit_cc_t *cc) {
    mx_t *vm = cc->vm;
    vm->jit.is_lean = false;
    uint8_t *hot_end = vm->jit.hot_end;
    uint8_t *cold_end = vm->jit.cold_end;
    mx_jit_tails(cc);
    mx_jit_tail_code(cc, &cc->cold);
    cc->first_tail = cc->tail;
    uint8_t *poll = cc->cold.p;
    mx_jit_exit_to(cc, &cc->cold);
    mx_x64_cmp8_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, poll);
    const uint8_t *past = cc->hot.p;
    if (!mx_code_version(cc->first)->tier->is_wide) {
        mx_jit_unit_count(cc);
    }
    if (mx_code_version(cc->first)->block->is_func && cc->nhead == 0) {
        mx_jit_stitch_heat(cc, mx_code_version(cc->first));
    }
    for (uint32_t h = 0; h < cc->nhead; h++) {
        const mx_jit_home_t *home = &cc->head[h];
        if (home->phys >= MX_JIT_XMM_ID) {
            uint32_t x = (uint32_t)home->phys - MX_JIT_XMM_ID;
            mx_x64_movsd_load(&cc->hot, x, MX_X64_RBX, mx_jit_disp(home->reg));
            mx_jit_set(cc, &cc->x[x], home->reg, home->is_dirty);
        } else if ((home->reg & MX_JIT_FACT) != 0) {
            mx_jit_set(cc, &cc->g[home->phys], home->reg, false);
            cc->g[home->phys].bits = home->bits;
        } else {
            mx_x64_load(&cc->hot, home->phys, MX_X64_RBX, mx_jit_disp(home->reg));
            mx_jit_set(cc, &cc->g[home->phys], home->reg, home->is_dirty);
        }
    }
    if (cc->hot.p - past < MX_JIT_JMP_BYTES) {
        mx_x64_nop5(&cc->hot);
    }
    cc->fact_label = cc->hot.p;
    mx_jit_head_facts(cc);
    mx_jit_unpin(cc);
    uint32_t pad = (uint32_t)(-(uintptr_t)cc->hot.p & (MX_JIT_HEAD_ALIGN - 1));
    if (pad >= 2) {
        mx_x64_u8(&cc->hot, 0xeb);
        mx_x64_u8(&cc->hot, (uint8_t)(pad - 2));
        pad -= 2;
    }
    for (uint32_t i = 0; i < pad; i++) {
        mx_x64_u8(&cc->hot, 0x90);
    }
    mx_jit_mul_head(cc);
    cc->head_label = cc->hot.p;
    uint32_t n = sizeof(mx_code_entry_t);
    while (n != 0 || cc->pend_at < cc->npend) {
        if (n == 0) {
            cc->fresh = UINT32_MAX;
            n = mx_jit_resume(cc);
            mx_jit_unpin(cc);
        } else {
            cc->ip += n;
            cc->hop_exit = NULL;
            mx_hop_t hop = mx_jit_hop_of(vm, (uintptr_t)mx_code_hop(cc->ip));
            mx_jit_defer_prepare(cc, hop);
            if (!mx_jit_lend_keeps(cc, hop)) {
                mx_jit_settle(cc);
            }
            if (hop == MX_HOP_TAILCALL_LUA) {
                mx_jit_tail_back(cc);
            }
            if (cc->lazy != 0 && !mx_jit_frame_keeps(cc, hop)) {
                mx_jit_frames_flush(cc);
            }
            if (cc->sink.abs != UINT32_MAX && !mx_jit_sink_keeps(cc, hop)) {
                mx_jit_sink_flush(cc);
            }
            if (hop != MX_HOP_TABLE_INIT_IK && hop != MX_HOP_TABLE_GET_IK && hop > MX_HOP_LEN_STR) {
                cc->fresh = UINT32_MAX;
            }
            if (!mx_jit_snug_keeps(cc, hop)) {
                cc->snug.abs = UINT32_MAX;
            }
            if (!mx_jit_hop_quiet(hop) && !mx_jit_set_direct(cc, hop) && !mx_jit_sink_quiet(cc, hop)) {
                cc->calm = cc->nlabels + 1;
            }
            if (!mx_jit_hop_lagless(hop)) {
                mx_x64_settle(&cc->hot);
            }
            if (cc->hot.p + MX_JIT_HOP_ROOM > hot_end || cc->cold.p + MX_JIT_HOP_ROOM > cold_end) {
                mx_jit_frames_flush(cc);
                if (cc->sink.abs != UINT32_MAX) {
                    mx_jit_sink_flush(cc);
                }
                mx_jit_stop(cc);
                n = 0;
            } else {
                n = mx_jit_hop(cc, hop);
            }
            mx_jit_unpin(cc);
        }
    }
}

bool mx_jit_compile(mx_t *vm, mx_version_t *rb) {
    mx_jit_t *jit = &vm->jit;
    if (rb->is_hooked || !mx_jit_room(vm)) {
        return false;
    } else {
        if (jit->slots[MX_JIT_SLOT_LOOKUP] == NULL) {
            mx_x64_t a = { .p = jit->stub_end };
            mx_jit_stub_lookup(vm, &a);
            jit->stub_end = a.p;
        }
        uint64_t from = mx_opt_now();
        vm->stats.jit_versions += 1;
        if (vm->stats.jit_versions % MX_JIT_WAIT_COMPILES == 0 && jit->wait < (uint64_t)jit->threshold * MX_JIT_WAIT_MAX) {
            jit->wait += jit->threshold;
        }
        jit->refs.len = 0;
        mx_jit_cc_t start = {
            .vm = vm,
            .rb = rb,
            .code = rb->code,
            .first = rb->code,
            .ip = rb->code,
            .entry = jit->hot,
            .labels = jit->labels,
            .pend = jit->pend,
            .hot = { .p = jit->hot, .refs = &jit->refs },
            .cold = { .p = jit->cold, .refs = &jit->refs },
            .nregs = rb->block->func->nregs,
            .frame = rb->frame,
            .room = rb->frame + MX_RUN_SLACK,
            .fresh = UINT32_MAX,
            .upalias = UINT32_MAX,
            .isa = mx_jit_isa(),
            .fpu = mx_jit_fpu(),
            .sink = { .abs = UINT32_MAX },
            .snug = { .abs = UINT32_MAX },
        };
        mx_jit_cc_t cc = start;
        mx_jit_unit(&cc);
        if (cc.nsnap != 0) {
            jit->refs.len = 0;
            mx_jit_cc_t again = start;
            again.nhead = cc.nsnap;
            memcpy(again.head, cc.snap, sizeof(mx_jit_home_t) * cc.nsnap);
            again.ninner = cc.ninner;
            memcpy(again.inner, cc.inner, sizeof(mx_jit_inner_t) * cc.ninner);
            again.nreaches = cc.nreaches;
            memcpy(again.reaches, cc.reaches, sizeof(mx_jit_reach_t) * cc.nreaches);
            again.nwants = cc.nwants;
            memcpy(again.wants, cc.wants, sizeof(mx_jit_want_t) * cc.nwants);
            mx_jit_unit(&again);
            cc = again;
        }
        mx_jit_pin_refs(vm, rb->block->func->unit, start.hot.p, cc.hot.p, start.cold.p, cc.cold.p);
        jit->hot = cc.hot.p;
        jit->cold = cc.cold.p;
        mx_jit_chunk_own(vm, rb->block->func->unit);
        mx_version_tier_t *tier = mx_version_tier(rb);
        tier->is_loop = cc.nhead != 0;
        tier->is_lean = jit->is_lean;
        if (tier->is_lean) {
            tier->lean_runs = MX_JIT_WIDEN_AFTER;
        } else {
            mx_x64_blank(cc.count_at, cc.count_len);
        }
        mx_code_entry(rb->code)->entry = cc.entry;
        tier->jit_code = cc.entry;
        vm->stats.jit_bytes += (uint64_t)(cc.hot.p - start.hot.p) + (uint64_t)(cc.cold.p - start.cold.p);
        vm->stats.jit_ns += mx_opt_now() - from;
        return true;
    }
}

void mx_jit_note_ref(const mx_jit_cc_t *cc, const void *ptr) {
    mx_x64_note_ref(&cc->vm->jit.refs, (uintptr_t)ptr);
}

int mx_jit_span_cmp(const void *a, const void *b) {
    const mx_jit_span_t *x = a;
    const mx_jit_span_t *y = b;
    if (x->lo < y->lo) {
        return -1;
    } else if (x->lo > y->lo) {
        return 1;
    } else {
        return 0;
    }
}

void mx_jit_spans_add(mx_jit_spans_t *spans, mx_unit_t *unit, mx_arena_chunk_t *chunk) {
    for (mx_arena_chunk_t *c = chunk; c != NULL; c = c->next) {
        if (spans->len == spans->cap) {
            spans->cap = spans->cap * 2 + 64;
            spans->ptr = mx_mem_realloc(spans->ptr, sizeof(mx_jit_span_t) * spans->cap);
        }
        uintptr_t lo = (uintptr_t)c;
        uintptr_t hi = lo + c->size;
        spans->ptr[spans->len] = (mx_jit_span_t) { .lo = lo, .hi = hi, .unit = unit };
        spans->len += 1;
        if (lo < spans->lo) {
            spans->lo = lo;
        }
        if (hi > spans->hi) {
            spans->hi = hi;
        }
    }
}

void mx_jit_pin_at(const mx_jit_spans_t *spans, mx_unit_t *owner, uintptr_t at) {
    if (at >= spans->lo && at < spans->hi) {
        size_t lo = 0;
        size_t hi = spans->len;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (spans->ptr[mid].lo <= at) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo > 0 && at < spans->ptr[lo - 1].hi) {
            mx_unit_pin(owner, spans->ptr[lo - 1].unit);
        }
    }
}

void mx_jit_pin_scan(const mx_jit_spans_t *spans, mx_unit_t *owner, const uint8_t *from, const uint8_t *to) {
    for (const uint8_t *p = from; p + sizeof(uint32_t) <= to; p++) {
        uint32_t narrow;
        memcpy(&narrow, p, sizeof(narrow));
        mx_jit_pin_at(spans, owner, narrow);
    }
}

void mx_jit_pin_refs(mx_t *vm, mx_unit_t *owner, const uint8_t *hot_from, const uint8_t *hot_to, const uint8_t *cold_from, const uint8_t *cold_to) {
    mx_jit_spans_t spans = { .lo = UINTPTR_MAX, .hi = 0 };
    for (mx_unit_t *unit = vm->units; unit != NULL; unit = unit->next) {
        if (unit != owner && unit->last_pinner != owner) {
            mx_jit_spans_add(&spans, unit, unit->arena.chunks);
        }
    }
    if (spans.len != 0) {
        qsort(spans.ptr, spans.len, sizeof(mx_jit_span_t), mx_jit_span_cmp);
        for (size_t i = 0; i < vm->jit.refs.len; i++) {
            mx_jit_pin_at(&spans, owner, vm->jit.refs.ptr[i]);
        }
        if (spans.lo <= UINT32_MAX) {
            mx_jit_pin_scan(&spans, owner, hot_from, hot_to);
            mx_jit_pin_scan(&spans, owner, cold_from, cold_to);
        }
    }
    mx_mem_free(spans.ptr);
}

void mx_jit_redirect(const mx_t *vm, uint8_t *old, const uint8_t *to) {
    mx_x64_t a = { .p = old };
    mx_x64_jmp(&a, to);
    mx_x64_t past = { .p = old + vm->jit.poll_len };
    mx_x64_jmp(&past, to + vm->jit.poll_len);
}

void mx_jit_revert(mx_t *vm, mx_version_t *rb) {
    uint8_t *old = mx_code_entry(rb->code)->entry;
    const mx_version_tier_t *tier = rb->tier;
    if (tier->jit_head == NULL || old == tier->jit_code) {
        mx_jit_recompile(vm, rb);
    } else {
        memcpy(tier->jit_code, tier->jit_head, MX_JIT_JMP_BYTES);
        memcpy(tier->jit_code + vm->jit.poll_len, tier->jit_head + MX_JIT_JMP_BYTES, MX_JIT_JMP_BYTES);
        mx_code_entry(rb->code)->entry = tier->jit_code;
        mx_jit_redirect(vm, old, tier->jit_code);
    }
}

void mx_jit_save_head(const mx_t *vm, mx_version_t *rb) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (tier->jit_head == NULL) {
        tier->jit_head = mx_arena_alloc(&rb->block->func->unit->arena, 2 * MX_JIT_JMP_BYTES);
    }
    memcpy(tier->jit_head, tier->jit_code, MX_JIT_JMP_BYTES);
    memcpy(tier->jit_head + MX_JIT_JMP_BYTES, tier->jit_code + vm->jit.poll_len, MX_JIT_JMP_BYTES);
}

void mx_jit_widen(mx_t *vm, mx_version_t *rb) {
    uint8_t *old = mx_code_entry(rb->code)->entry;
    if (!rb->tier->is_opt) {
        mx_version_tier(rb)->is_wide = true;
        vm->stats.jit_again += 1;
        if (mx_jit_compile(vm, rb)) {
            mx_jit_redirect(vm, old, mx_code_entry(rb->code)->entry);
        }
    }
}

void mx_jit_recompile(mx_t *vm, mx_version_t *rb) {
    uint8_t *old = mx_code_entry(rb->code)->entry;
    if (rb->tier->is_opt) {
        return;
    }
    mx_version_tier(rb)->recompiles += 1;
    vm->stats.jit_again += 1;
    if (mx_jit_compile(vm, rb) && old != vm->jit.back) {
        mx_jit_redirect(vm, old, mx_code_entry(rb->code)->entry);
    }
}

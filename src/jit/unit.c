
#include "cc.h"

const mx_jit_label_t *mx_jit_label_of(const mx_jit_cc_t *cc, const uint8_t *code) {
    for (uint32_t i = 0; i < cc->nlabels; i++) {
        const mx_jit_label_t *label = &cc->labels[i];
        if (label->code == code && label->chain == cc->chain) {
            bool is_same = label->lazy == cc->lazy && mx_jit_sink_same(&label->sink, &cc->sink);
            for (uint32_t h = 0; h < label->nhome && is_same; h++) {
                const mx_jit_home_t *home = &label->homes[h];
                uint8_t g = mx_jit_find(cc->g, 16, home->reg);
                if (home->lend != MX_JIT_LEND_NONE && (g == MX_JIT_NONE || cc->g[g].reg != home->reg || cc->g[g].lend != home->lend || cc->g[g].lent != home->lent)) {
                    is_same = false;
                } else if (home->is_const) {
                    is_same = g != MX_JIT_NONE && cc->g[g].is_const && cc->g[g].bits == home->bits;
                } else if (home->proof == MX_JIT_PROOF_PLAIN && home->phys < MX_JIT_XMM_ID) {
                    is_same = g != MX_JIT_NONE && cc->g[g].proof == MX_JIT_PROOF_PLAIN;
                } else if ((home->reg & (MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT)) != 0) {
                    is_same = g != MX_JIT_NONE && cc->g[g].bits == home->bits;
                } else if ((home->reg & MX_JIT_FACT) != 0) {
                    is_same = g != MX_JIT_NONE && cc->g[g].bits >= home->bits;
                }
            }
            if (is_same) {
                return label;
            }
        }
    }
    return NULL;
}

bool mx_jit_can_stitch(const mx_jit_cc_t *cc, uint8_t *code) {
    if (code == NULL) {
        return false;
    } else if (code == cc->first && cc->off == 0) {
        return true;
    } else {
        const mx_version_t *target = mx_code_version(code);
        const mx_version_t *first = mx_code_version(cc->first);
        if (target->is_hooked || target->block->func != cc->rb->block->func) {
            return false;
        } else if (target->block->id <= cc->rb->block->id && (mx_jit_has_label(cc, code) || cc->off != 0)) {
            return mx_jit_label_of(cc, code) != NULL;
        } else if (mx_jit_label_of(cc, code) != NULL) {
            return true;
        } else if (cc->nlabels + (cc->npend - cc->pend_at) >= MX_JIT_STITCH_MAX || cc->npend >= MX_JIT_STITCH_MAX) {
            return false;
        } else {
            const mx_code_entry_t *entry = mx_code_entry(code);
            return entry->entry != cc->vm->jit.back || entry->count != 0;
        }
    }
}

bool mx_jit_reaches(const mx_ir_block_t *from, const mx_ir_block_t *to, uint32_t depth) {
    if (from == to) {
        return true;
    } else if (from == NULL || depth == 0) {
        return false;
    } else {
        return mx_jit_reaches(from->branch_targets[0], to, depth - 1) || mx_jit_reaches(from->branch_targets[1], to, depth - 1);
    }
}

void mx_jit_push_pend(mx_jit_cc_t *cc, uint8_t *code, uint8_t *site) {
    mx_jit_pend_t *p = &cc->pend[cc->npend];
    cc->npend += 1;
    p->code = code;
    p->from = cc->code;
    p->call_ip = NULL;
    p->call_key = 0;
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
    p->has_val = false;
    memcpy(p->stack, cc->stack, sizeof(mx_jit_inline_t) * cc->ninline);
    mx_jit_homes_t homes = mx_jit_capture(cc);
    p->nhome = homes.n;
    memcpy(p->homes, homes.at, sizeof(mx_jit_home_t) * homes.n);
}

uint32_t mx_jit_resume(mx_jit_cc_t *cc) {
    const mx_jit_pend_t *p = &cc->pend[cc->pend_at];
    cc->pend_at += 1;
    mx_x64_patch(p->site, cc->hot.p);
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
    cc->lazy = 0;
    cc->sink.abs = UINT32_MAX;
    memcpy(cc->stack, p->stack, sizeof(mx_jit_inline_t) * p->ninline);
    mx_jit_restore(cc, p->homes, p->nhome);
    if (p->has_val && p->val_kind == MX_KIND_FLOAT) {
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
    const mx_jit_label_t *label = mx_jit_label_of(cc, code);
    if (code == cc->first && cc->off == 0) {
        mx_jit_sink_settle(cc, mx_code_version(code)->block);
        mx_jit_back_edge(cc);
        return 0;
    } else {
        mx_version_t *target = mx_code_version(code);
        bool is_back = target->block->id <= cc->rb->block->id;
        if (label != NULL) {
            mx_jit_merge(cc, label->homes, label->nhome, mx_jit_live(cc, target->block));
            mx_jit_back_poll(cc, label, target);
            mx_x64_jmp(&cc->hot, label->at);
            return 0;
        } else if (is_back && (mx_jit_has_label(cc, code) || !mx_jit_can_stitch(cc, code))) {
            mx_jit_sink_settle(cc, target->block);
            const uint64_t *live = mx_jit_live(cc, target->block);
            mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
            mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
            return 0;
        } else {
            if (is_back) {
                mx_jit_sink_settle(cc, target->block);
                mx_jit_stitch_poll(cc, target);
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
    mx_x64_mov_ri(&cc->cold, MX_X64_RAX, 0);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)target);
    mx_x64_jmp(&cc->cold, cc->vm->jit.exit);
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
                    if (c->proof != cc->snap[s].proof) {
                        cc->snap[s].proof = MX_JIT_PROOF_NONE;
                    }
                    is_placed = true;
                } else if (cc->snap[s].phys == i) {
                    is_placed = true;
                }
            }
            if (!is_placed) {
                cc->snap[cc->nsnap] = (mx_jit_home_t) { .bits = c->bits, .reg = c->reg, .phys = (uint8_t)i, .proof = c->proof, .is_dirty = c->is_dirty };
                if (first->has_head_miss) {
                    cc->snap[cc->nsnap].proof = MX_JIT_PROOF_NONE;
                }
                cc->nsnap += 1;
            }
        }
    }
    mx_jit_snapshot_upvals(cc);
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
    for (uint32_t i = 0; i < cc->nseen && !first->has_head_miss; i++) {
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
    const mx_jit_bit_t *plain = &cc->vm->jit.layout.table_plain;
    const mx_jit_bit_t *size = &cc->vm->jit.layout.table_size;
    uint8_t *miss = NULL;
    for (uint32_t h = 0; h < cc->nhead; h++) {
        const mx_jit_home_t *home = &cc->head[h];
        if (mx_jit_is_boff(home->reg)) {
            mx_jit_load_boff(cc, home->phys);
        } else if ((home->reg & MX_JIT_FACT) == 0 && home->proof == MX_JIT_PROOF_PLAIN && home->phys < MX_JIT_XMM_ID) {
            if (miss == NULL) {
                miss = mx_jit_head_miss_stub(cc);
            }
            mx_x64_test8_mi(&cc->hot, home->phys, (int32_t)plain->off, plain->mask);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, miss);
            cc->g[home->phys].proof = MX_JIT_PROOF_PLAIN;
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
            if ((home->reg & MX_JIT_FACT_UPVAL) != 0) {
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
                mx_x64_movzx8(&cc->hot, MX_X64_RAX, src, (int32_t)plain->off);
                mx_x64_and32_ri(&cc->hot, MX_X64_RAX, (int32_t)((uint32_t)plain->mask | size->mask));
                mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, (int32_t)((uint32_t)plain->mask | (uint32_t)home->bits));
                mx_x64_jcc(&cc->hot, MX_X64_CC_B, blank);
                mx_x64_load(&cc->hot, home->phys, src, (int32_t)offsetof(mx_obj_table_t, entries));
                mx_x64_test_rr(&cc->hot, home->phys, home->phys);
                mx_x64_jcc(&cc->hot, MX_X64_CC_E, blank);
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
    const mx_jit_bit_t *plain = &cc->vm->jit.layout.table_plain;
    const mx_jit_bit_t *size = &cc->vm->jit.layout.table_size;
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
    mx_x64_movzx8(&cc->hot, MX_X64_RAX, src, (int32_t)plain->off);
    mx_x64_and32_ri(&cc->hot, MX_X64_RAX, (int32_t)((uint32_t)plain->mask | size->mask));
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, (int32_t)((uint32_t)plain->mask | mx_jit_size_for(hint)));
    mx_x64_jcc(&cc->hot, MX_X64_CC_B, blank);
    mx_x64_load(&cc->hot, MX_X64_RCX, src, (int32_t)offsetof(mx_obj_table_t, entries));
    mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, blank);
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
            is_ready = g != MX_JIT_NONE && cc->g[g].bits >= home->bits;
        } else if (home->proof == MX_JIT_PROOF_PLAIN && home->phys < MX_JIT_XMM_ID) {
            is_ready = g != MX_JIT_NONE && cc->g[g].proof == MX_JIT_PROOF_PLAIN;
        }
    }
    return is_ready;
}

void mx_jit_back_edge(mx_jit_cc_t *cc) {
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
        if (cc->g[i].is_used && (reg & MX_JIT_FACT_UPVAL) == 0 && !mx_jit_keep(cc, mx_jit_fact_owner(reg), live, live)) {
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
    cc->upalias = UINT32_MAX;
    cc->fold.ip = NULL;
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
    label->calm = cc->calm;
    mx_jit_homes_t homes = mx_jit_capture(cc);
    label->nhome = homes.n;
    memcpy(label->homes, homes.at, sizeof(mx_jit_home_t) * homes.n);
    mx_jit_tails(cc);
    return sizeof(mx_code_entry_t);
}

const uint64_t *mx_jit_live(mx_jit_cc_t *cc, mx_ir_block_t *block) {
    if (block->func->live == NULL) {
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
        case MX_HOP_ADD_I64_RI_BR_LT_RR:
        case MX_HOP_ADD_I64_RI_BR_LT_RI:
        case MX_HOP_ADD_I64_RI_BR_LE_RR:
        case MX_HOP_ADD_I64_RI_BR_LE_RI:
        case MX_HOP_ADD_I64_RI_BR_EQ_RR:
        case MX_HOP_ADD_I64_RI_BR_EQ_RI:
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

void mx_jit_unit(mx_jit_cc_t *cc) {
    mx_t *vm = cc->vm;
    uint8_t *hot_end = vm->jit.mem + MX_JIT_COLD_OFFSET;
    uint8_t *cold_end = vm->jit.mem + MX_JIT_REGION_BYTES;
    mx_jit_tails(cc);
    mx_jit_tail_code(cc, &cc->cold);
    cc->first_tail = cc->tail;
    uint8_t *poll = cc->cold.p;
    mx_jit_exit_to(cc, &cc->cold);
    mx_x64_cmp8_mi(&cc->hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, poll);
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
    cc->fact_label = cc->hot.p;
    mx_jit_head_facts(cc);
    mx_jit_unpin(cc);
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
            if (!mx_jit_lend_keeps(cc, hop)) {
                mx_jit_settle(cc);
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
            if (!mx_jit_hop_quiet(hop)) {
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
    if (rb->is_hooked || jit->hot + MX_JIT_MARGIN > jit->mem + MX_JIT_COLD_OFFSET || jit->cold + MX_JIT_MARGIN > jit->mem + MX_JIT_REGION_BYTES) {
        return false;
    } else {
        if (jit->slots[MX_JIT_SLOT_LOOKUP] == NULL) {
            mx_x64_t a = { .p = jit->hot };
            mx_jit_stub_lookup(vm, &a);
            jit->hot = a.p;
        }
        vm->stats.jit_versions += 1;
        mx_jit_cc_t start = {
            .vm = vm,
            .rb = rb,
            .code = rb->code,
            .first = rb->code,
            .ip = rb->code,
            .entry = jit->hot,
            .labels = jit->labels,
            .pend = jit->pend,
            .hot = { .p = jit->hot },
            .cold = { .p = jit->cold },
            .nregs = rb->block->func->nregs,
            .frame = rb->frame,
            .room = rb->frame + MX_RUN_SLACK,
            .fresh = UINT32_MAX,
            .upalias = UINT32_MAX,
            .isa = mx_jit_isa(),
            .sink = { .abs = UINT32_MAX },
        };
        mx_jit_cc_t cc = start;
        mx_jit_unit(&cc);
        if (cc.nsnap != 0) {
            mx_jit_cc_t again = start;
            again.nhead = cc.nsnap;
            memcpy(again.head, cc.snap, sizeof(mx_jit_home_t) * cc.nsnap);
            mx_jit_unit(&again);
            cc = again;
        }
        jit->hot = cc.hot.p;
        jit->cold = cc.cold.p;
        rb->is_loop = cc.nhead != 0;
        mx_code_entry(rb->code)->entry = cc.entry;
        return true;
    }
}

void mx_jit_recompile(mx_t *vm, mx_version_t *rb) {
    uint8_t *old = mx_code_entry(rb->code)->entry;
    rb->recompiles += 1;
    if (mx_jit_compile(vm, rb)) {
        mx_x64_t a = { .p = old };
        mx_x64_jmp(&a, mx_code_entry(rb->code)->entry);
    }
}

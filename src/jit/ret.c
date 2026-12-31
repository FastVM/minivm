
#include "cc.h"

void mx_jit_return_pop(mx_jit_cc_t *cc) {
    const mx_jit_inline_t *frame = &cc->stack[cc->ninline - 1];
    uint32_t callee_abs = cc->off;
    int32_t back = mx_jit_disp(frame->k);
    if (cc->hot.lag >= back) {
        cc->hot.lag -= back;
    } else {
        mx_x64_lea(&cc->hot, MX_X64_RBX, MX_X64_RBX, -back);
    }
    cc->off -= frame->k;
    cc->rb = frame->rb;
    cc->code = frame->code;
    cc->tail = frame->tail;
    cc->link_tail = frame->link_tail;
    cc->nregs = frame->nregs;
    cc->frame = frame->frame;
    cc->room = frame->room;
    cc->chain = frame->chain;
    cc->ninline -= 1;
    cc->lazy &= ~(UINT32_C(1) << cc->ninline);
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && mx_jit_fact_owner(cc->g[i].reg) >= callee_abs - 2) {
            cc->g[i].is_used = false;
            cc->g[i].is_dirty = false;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && cc->x[i].reg >= callee_abs - 2) {
            cc->x[i].is_used = false;
            cc->x[i].is_dirty = false;
        }
    }
}

bool mx_jit_can_return_many(const mx_jit_cc_t *cc) {
    const mx_code_return_t *op = (const void *)cc->ip;
    if (cc->ninline == 0 || op->is_spread || op->n < 2 || op->n > 3) {
        return false;
    } else {
        const mx_resume_t *rec = cc->stack[cc->ninline - 1].rec;
        return rec->kind == MX_RESUME_VALUES && rec->want <= 3;
    }
}

void mx_jit_load_many(mx_jit_cc_t *cc, const mx_code_arg_t *args, uint32_t n) {
    if (n == 3) {
        mx_jit_load_arg(cc, MX_X64_RAX, &args[2]);
        mx_x64_movq_xr(&cc->hot, MX_JIT_XMM_SCRATCH, MX_X64_RAX);
    }
    mx_jit_load_arg(cc, MX_X64_RCX, &args[1]);
    mx_jit_load_arg(cc, MX_X64_RAX, &args[0]);
}

void mx_jit_take_many(mx_jit_cc_t *cc, uint32_t out, const mx_kind_t *kinds, uint32_t n) {
    static const mx_x64_reg_t from[2] = { MX_X64_RAX, MX_X64_RCX };
    for (uint32_t i = 0; i < n; i++) {
        if (kinds[i] == MX_KIND_FLOAT) {
            uint32_t d = mx_jit_def_x(cc, out + i);
            if (i == 2) {
                mx_x64_movaps(&cc->hot, d, MX_JIT_XMM_SCRATCH);
            } else {
                mx_x64_movq_xr(&cc->hot, d, from[i]);
            }
        } else {
            mx_x64_reg_t d = mx_jit_def_g(cc, out + i);
            if (i == 2) {
                mx_x64_movq_rx(&cc->hot, d, MX_JIT_XMM_SCRATCH);
            } else {
                mx_x64_mov_rr(&cc->hot, d, from[i]);
            }
        }
        mx_jit_unpin(cc);
    }
}

uint32_t mx_jit_return_many(mx_jit_cc_t *cc) {
    const mx_code_return_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = cc->stack[cc->ninline - 1].rec;
    uint32_t callee_abs = cc->off;
    uint32_t want = rec->want;
    uint32_t taken = want;
    if (taken > op->n) {
        taken = op->n;
    }
    mx_kind_t kinds[3] = {};
    uint64_t shape = 0;
    for (uint32_t i = 0; i < taken; i++) {
        kinds[i] = (mx_kind_t)(op->args[i].tag >> 1);
        shape |= (uint64_t)kinds[i] << (16 * i);
    }
    mx_jit_load_many(cc, op->args, op->n);
    mx_jit_defer_drop_from(cc, callee_abs - 2, 0, 0);
    mx_jit_unlend(cc, callee_abs);
    mx_jit_drop_limits_from(cc, callee_abs - 2);
    mx_jit_return_pop(cc);
    mx_jit_take_many(cc, rec->out, kinds, taken);
    for (uint32_t i = taken; i < want; i++) {
        mx_jit_move_i(cc, rec->out + i, 0);
        mx_jit_unpin(cc);
    }
    uint64_t key = ((uint64_t)(want + 1) << 48) | MX_RUN_KEY_RESUMED | shape;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(cc->vm, rec, kinds, want, true)->code;
        mx_run_rec_put(cc->vm, rec, key, code);
    }
    if (!mx_jit_can_stitch(cc, code)) {
        mx_jit_frames_flush(cc);
    }
    return mx_jit_goto_code(cc, rec, code);
}

uint32_t mx_jit_return_inline(mx_jit_cc_t *cc, const mx_code_arg_t *arg) {
    mx_jit_inline_t *frame = &cc->stack[cc->ninline - 1];
    const mx_resume_t *rec = frame->rec;
    uint32_t callee_abs = cc->off;
    bool is_at = rec->kind == MX_RESUME_AT || rec->kind == MX_RESUME_VOID;
    uint32_t want;
    if (rec->kind == MX_RESUME_AT) {
        want = 1;
    } else {
        want = rec->want;
    }
    if (arg != NULL && (arg->tag & 1) == 0) {
        uint8_t held = mx_jit_find_g(cc, (uint32_t)arg->value);
        if (held != MX_JIT_NONE) {
            mx_jit_settle_g(cc, held);
        }
    }
    uint32_t deferred = mx_jit_return_defer(cc, arg);
    mx_jit_defer_t kept;
    if (deferred != MX_JIT_DEFER_MAX) {
        kept = cc->defers[deferred];
    } else {
        kept = (mx_jit_defer_t) {};
    }
    mx_jit_defer_drop_from(cc, callee_abs - 2, 0, 0);
    mx_jit_unlend(cc, callee_abs);
    mx_jit_drop_limits_from(cc, callee_abs - 2);
    mx_kind_t kind;
    uint8_t g;
    uint8_t x;
    bool is_lit;
    uint64_t lit;
    if (arg != NULL && (arg->tag & 1) != 0) {
        kind = (mx_kind_t)(arg->tag >> 1);
        g = MX_JIT_NONE;
        x = MX_JIT_NONE;
        is_lit = true;
        lit = arg->value;
    } else if (arg != NULL) {
        kind = (mx_kind_t)(arg->tag >> 1);
        g = mx_jit_find_g(cc, (uint32_t)arg->value);
        x = mx_jit_find_x(cc, (uint32_t)arg->value);
        is_lit = false;
        lit = 0;
        if (g == MX_JIT_NONE && x == MX_JIT_NONE && deferred == MX_JIT_DEFER_MAX) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_disp((uint32_t)arg->value));
        }
    } else {
        kind = MX_KIND_NIL;
        g = MX_JIT_NONE;
        x = MX_JIT_NONE;
        is_lit = true;
        lit = 0;
    }
    mx_jit_return_pop(cc);
    if (rec->kind == MX_RESUME_BRANCH) {
        mx_x64_reg_t r;
        if (g != MX_JIT_NONE) {
            r = g;
        } else {
            r = MX_X64_RAX;
        }
        if (x != MX_JIT_NONE) {
            mx_x64_movq_rx(&cc->hot, MX_X64_RAX, x);
        }
        return mx_jit_return_branch(cc, rec, kind, r, is_lit, lit);
    } else if (rec->kind == MX_RESUME_VOID && !cc->rb->block->func->has_cells) {
        cc->ip = rec->next_ip - sizeof(mx_code_t);
        return sizeof(mx_code_t);
    } else {
        mx_kind_t kinds[3] = { kind, MX_KIND_NIL, MX_KIND_NIL };
        if (want >= 1) {
            uint32_t out = rec->out;
            if (is_lit) {
                mx_jit_move_i(cc, out, lit);
            } else if (deferred != MX_JIT_DEFER_MAX) {
                mx_jit_drop(cc, out);
                if (cc->defers[deferred].n == 0) {
                    cc->defers[deferred] = kept;
                    cc->defers[deferred].n = 0;
                }
                mx_jit_defer_alias(cc, deferred, cc->off + out);
            } else if (x != MX_JIT_NONE) {
                mx_jit_drop(cc, out);
                mx_jit_set(cc, &cc->x[x], cc->off + out, true);
            } else if (g != MX_JIT_NONE) {
                mx_jit_drop(cc, out);
                mx_jit_set(cc, &cc->g[g], cc->off + out, true);
            } else if (kind == MX_KIND_FLOAT) {
                uint32_t d = mx_jit_def_x(cc, out);
                mx_x64_movq_xr(&cc->hot, d, MX_X64_RAX);
            } else {
                mx_x64_reg_t d = mx_jit_def_g(cc, out);
                mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
            }
            mx_jit_unpin(cc);
            for (uint32_t i = 1; i < want; i++) {
                mx_jit_move_i(cc, out + i, 0);
                mx_jit_unpin(cc);
            }
        }
        uint64_t shape = 0;
        for (uint32_t i = 0; i < want; i++) {
            shape |= (uint64_t)kinds[i] << (16 * i);
        }
        uint64_t key;
        if (rec->kind == MX_RESUME_VOID) {
            key = MX_RUN_KEY_RESUMED;
        } else if (is_at) {
            key = (uint64_t)kind | MX_RUN_KEY_RESUMED;
        } else {
            key = ((uint64_t)(want + 1) << 48) | MX_RUN_KEY_RESUMED | shape;
        }
        uint8_t *code = mx_run_cache_find(&rec->cache, key);
        if (code == NULL && is_at) {
            code = mx_version_at(cc->vm, rec, kinds, want, true)->code;
            mx_run_rec_put(cc->vm, rec, key, code);
        } else if (code == NULL) {
            code = mx_version_values(cc->vm, rec, kinds, want, true)->code;
            mx_run_rec_put(cc->vm, rec, key, code);
        }
        if (is_at) {
            mx_jit_flush(cc);
        }
        if (mx_jit_can_stitch(cc, code)) {
            return mx_jit_continue(cc, code);
        } else {
            mx_jit_frames_flush(cc);
            if (is_at) {
                mx_jit_defer_make_all(cc);
                mx_jit_flush(cc);
            }
            const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
            mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
            mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
            return 0;
        }
    }
}

uint32_t mx_jit_return_defer(mx_jit_cc_t *cc, const mx_code_arg_t *arg) {
    const mx_jit_inline_t *frame = &cc->stack[cc->ninline - 1];
    uint32_t index;
    if (arg != NULL && (arg->tag & 1) == 0) {
        index = mx_jit_defer_of(cc, cc->off + (uint32_t)arg->value);
    } else {
        index = MX_JIT_DEFER_MAX;
    }
    uint32_t outer = 0;
    for (uint32_t i = 0; index != MX_JIT_DEFER_MAX && i < cc->defers[index].n; i++) {
        if (cc->defers[index].abs[i] < cc->off - 2) {
            outer += 1;
        }
    }
    if (index != MX_JIT_DEFER_MAX && (outer == MX_JIT_DEFER_ALIASES || frame->rb->block->func->has_cells)) {
        mx_jit_defer_make(cc, index);
        mx_jit_unpin(cc);
        return MX_JIT_DEFER_MAX;
    } else {
        return index;
    }
}

uint8_t *mx_jit_branch_code(mx_jit_cc_t *cc, const mx_resume_t *rec, bool is_true) {
    uint64_t key = ((uint64_t)is_true + 1) | MX_RUN_KEY_RESUMED;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_branch(cc->vm, rec, is_true, true)->code;
        mx_run_rec_put(cc->vm, rec, key, code);
    }
    return code;
}

uint32_t mx_jit_branch_to(mx_jit_cc_t *cc, mx_ir_block_t *block, uint8_t *code) {
    if (mx_jit_can_stitch(cc, code)) {
        return mx_jit_continue(cc, code);
    } else {
        mx_jit_frames_flush(cc);
        const uint64_t *live = mx_jit_live(cc, block);
        mx_jit_flush_live(cc, &cc->hot, UINT32_MAX, live, live);
        mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
        return 0;
    }
}

uint32_t mx_jit_return_branch(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_kind_t kind, mx_x64_reg_t r, bool is_lit, uint64_t lit) {
    if (kind == MX_KIND_NIL || (kind == MX_KIND_BOOLEAN && is_lit && lit == 0)) {
        return mx_jit_branch_to(cc, mx_resume_side(rec, false), mx_jit_branch_code(cc, rec, false));
    } else if (kind != MX_KIND_BOOLEAN || is_lit) {
        return mx_jit_branch_to(cc, mx_resume_target(rec), mx_jit_branch_code(cc, rec, true));
    } else {
        uint8_t *yes = mx_jit_branch_code(cc, rec, true);
        uint8_t *no = mx_jit_branch_code(cc, rec, false);
        mx_x64_mov_rr(&cc->hot, MX_X64_RCX, r);
        mx_jit_frames_flush(cc);
        mx_jit_unpin(cc);
        mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
        uint8_t *site = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_jit_away(cc, site, mx_resume_target(rec), yes);
        return mx_jit_branch_to(cc, mx_resume_side(rec, false), no);
    }
}

void mx_jit_return_tail(mx_jit_cc_t *cc) {
    mx_x64_load32(&cc->hot, MX_X64_RCX, MX_X64_RBX, -16);
    mx_x64_load(&cc->hot, MX_X64_RSI, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_load(&cc->hot, MX_X64_RSI, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_lea_x(&cc->hot, MX_X64_RBX, MX_X64_RSI, MX_X64_RCX, 16);
}

void mx_jit_return_head(mx_jit_cc_t *cc, uint8_t *exit) {
    mx_x64_cmp8_mi(&cc->hot, MX_X64_RBX, -16 + 4, MX_LINK_LUA);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RBX, -8);
}

void mx_jit_return_back(mx_jit_cc_t *cc, uint64_t key, const mx_code_arg_t *arg, uint8_t *exit) {
    const mx_jit_bit_t *cell = &cc->vm->jit.layout.rec_cell_out;
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, back_key), MX_X64_RAX);
    uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    if (arg != NULL) {
        mx_jit_load_arg(cc, MX_X64_RAX, arg);
    }
    mx_x64_jmp_m(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, back));
    mx_x64_patch(other, cc->hot.p);
    mx_x64_test8_mi(&cc->hot, MX_X64_RDX, (int32_t)cell->off, cell->mask);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
}

void mx_jit_return_enter(mx_jit_cc_t *cc) {
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RDX, (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, code)));
    mx_x64_jmp_m(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
}

void mx_jit_return1(mx_jit_cc_t *cc) {
    const mx_code_arg_t *arg = &((const mx_code_return1_t *)(const void *)cc->ip)->v;
    uint8_t *exit = mx_jit_return_stub(cc, MX_HOP_RETURN1);
    int32_t key_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key));
    mx_kind_t kind = (mx_kind_t)(arg->tag >> 1);
    uint64_t key1 = (UINT64_C(2) << 48) | MX_RUN_KEY_RESUMED | kind;
    uint64_t key0 = (UINT64_C(1) << 48) | MX_RUN_KEY_RESUMED;
    mx_jit_return_head(cc, exit);
    mx_jit_return_back(cc, key1, arg, exit);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key1);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, key_at, MX_X64_RAX);
    uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_jit_load_arg(cc, MX_X64_RAX, arg);
    mx_jit_return_tail(cc);
    mx_x64_movzx16(&cc->hot, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, out));
    mx_x64_store_x(&cc->hot, MX_X64_RBX, MX_X64_RCX, 0, MX_X64_RAX);
    mx_jit_return_enter(cc);
    mx_x64_patch(other, cc->hot.p);
    mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_RET_WAYS]);
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    uint8_t *drop = mx_jit_label(&cc->hot, MX_X64_CC_E);
    mx_x64_push(&cc->hot, MX_X64_RAX);
    mx_jit_load_arg(cc, MX_X64_RAX, arg);
    mx_jit_return_tail(cc);
    mx_x64_movzx16(&cc->hot, MX_X64_RCX, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, out));
    mx_x64_store_x(&cc->hot, MX_X64_RBX, MX_X64_RCX, 0, MX_X64_RAX);
    mx_x64_pop(&cc->hot, MX_X64_RAX);
    mx_x64_jmp_m(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    mx_x64_patch(drop, cc->hot.p);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key0);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, key_at, MX_X64_RAX);
    uint8_t *multi = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_jit_return_tail(cc);
    mx_jit_return_enter(cc);
    mx_x64_patch(multi, cc->hot.p);
    mx_jit_return_multi(cc, arg, exit);
}

void mx_jit_return_multi(mx_jit_cc_t *cc, const mx_code_arg_t *arg, uint8_t *exit) {
    int32_t key_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key));
    int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    mx_x64_cmp8_mi(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, kind), MX_RESUME_VALUES);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    mx_x64_cmp32_mi(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, want), (int32_t)MX_IR_WANT_MULTI);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, 1 | MX_RUN_KEY_RESUMED);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, key_at, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    if (arg != NULL) {
        mx_jit_load_arg(cc, MX_X64_RAX, arg);
        mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_R12, vals_at);
        mx_x64_store16_i(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_obj_t, kind), (uint16_t)(arg->tag >> 1));
        mx_x64_store(&cc->hot, MX_X64_RCX, (int32_t)offsetof(mx_obj_t, val), MX_X64_RAX);
        mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 1);
    } else {
        mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 0);
    }
    mx_jit_return_tail(cc);
    mx_jit_return_enter(cc);
}

uint8_t *mx_jit_return_stub(mx_jit_cc_t *cc, mx_hop_t hop) {
    uint8_t *stub = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    if (hop != MX_HOP_RETURN) {
        mx_x64_cmp8_mi(&cc->cold, MX_X64_RBX, -16 + 4, MX_LINK_PROTECT);
        uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
        mx_code_arg_t arg;
        if (hop == MX_HOP_RETURN1) {
            arg = ((const mx_code_return1_t *)(const void *)cc->ip)->v;
            mx_x64_mov_ri(&cc->cold, MX_X64_R13, 2);
        } else {
            arg = (mx_code_arg_t) { .tag = (MX_KIND_NIL << 1) | 1 };
            mx_x64_mov_ri(&cc->cold, MX_X64_R13, 1);
        }
        mx_x64_mov_ri(&cc->cold, MX_X64_R14, (uint64_t)(arg.tag >> 1));
        if ((arg.tag & 1) != 0) {
            mx_x64_mov_ri(&cc->cold, MX_X64_R15, arg.value);
        } else {
            mx_x64_load(&cc->cold, MX_X64_R15, MX_X64_RBX, mx_jit_disp((uint32_t)arg.value));
        }
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_T_PROTECT]);
        mx_x64_patch(other, cc->cold.p);
    }
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)cc->ip);
    mx_x64_mov_ri(&cc->cold, MX_X64_RCX, hop);
    mx_x64_mov_ri(&cc->cold, MX_X64_R8, (uint64_t)(uintptr_t)cc->rb);
    mx_x64_jmp(&cc->cold, cc->vm->jit.slots[MX_JIT_SLOT_T_RETURN]);
    return stub;
}

void mx_jit_return_n(mx_jit_cc_t *cc) {
    const mx_code_return_t *op = (const void *)cc->ip;
    uint32_t n = op->n;
    uint8_t *exit = mx_jit_return_stub(cc, MX_HOP_RETURN);
    if (op->is_spread || n < 2 || n > 3) {
        mx_x64_jmp(&cc->hot, exit);
    } else {
        uint64_t key = ((uint64_t)(n + 1) << 48) | MX_RUN_KEY_RESUMED;
        for (uint32_t i = 0; i < n; i++) {
            key |= (uint64_t)(mx_kind_t)(op->args[i].tag >> 1) << (16 * i);
        }
        mx_jit_return_head(cc, exit);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, back_key), MX_X64_RAX);
        uint8_t *shared = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_jit_load_many(cc, op->args, n);
        mx_x64_jmp_m(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, back));
        mx_x64_patch(shared, cc->hot.p);
        const mx_jit_bit_t *cell = &cc->vm->jit.layout.rec_cell_out;
        mx_x64_test8_mi(&cc->hot, MX_X64_RDX, (int32_t)cell->off, cell->mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key)), MX_X64_RAX);
        uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_jit_return_store(cc, n);
        mx_jit_return_tail(cc);
        mx_jit_return_enter(cc);
        mx_x64_patch(other, cc->hot.p);
        mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_RET_WAYS]);
        mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
        uint8_t *pad = mx_jit_label(&cc->hot, MX_X64_CC_E);
        mx_x64_push(&cc->hot, MX_X64_RAX);
        mx_jit_return_store(cc, n);
        mx_jit_return_tail(cc);
        mx_x64_pop(&cc->hot, MX_X64_RAX);
        mx_x64_jmp_m(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
        mx_x64_patch(pad, cc->hot.p);
        mx_kind_t kinds[MX_JIT_WANT_MAX];
        for (uint32_t i = 0; i <= n; i++) {
            kinds[i] = MX_KIND_NIL;
        }
        for (uint32_t i = 0; i < n; i++) {
            kinds[i] = (mx_kind_t)(op->args[i].tag >> 1);
        }
        uint64_t shape = mx_version_kinds_key(kinds, n + 1);
        if (shape == 0) {
            mx_x64_jmp(&cc->hot, exit);
        } else {
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, shape | MX_RUN_KEY_RESUMED);
            mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key)), MX_X64_RAX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
            mx_jit_return_store(cc, n);
            mx_x64_store_i32(&cc->hot, MX_X64_RCX, mx_jit_disp(n), 0);
            mx_jit_return_tail(cc);
            mx_jit_return_enter(cc);
        }
    }
}

void mx_jit_return_store(mx_jit_cc_t *cc, uint32_t n) {
    const mx_code_return_t *op = (const void *)cc->ip;
    mx_x64_load32(&cc->hot, MX_X64_RCX, MX_X64_RBX, -16);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_lea_x(&cc->hot, MX_X64_RCX, MX_X64_RAX, MX_X64_RCX, 16);
    mx_x64_movzx16(&cc->hot, MX_X64_RAX, MX_X64_RDX, (int32_t)offsetof(mx_resume_t, out));
    mx_x64_lea_x(&cc->hot, MX_X64_RCX, MX_X64_RCX, MX_X64_RAX, 0);
    for (uint32_t i = 0; i < n; i++) {
        mx_jit_store_arg(cc, MX_X64_RCX, mx_jit_disp(i), &op->args[i], MX_X64_RAX);
    }
}

void mx_jit_return0(mx_jit_cc_t *cc) {
    uint8_t *exit = mx_jit_return_stub(cc, MX_HOP_RETURN0);
    int32_t key_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key));
    uint64_t key0 = (UINT64_C(1) << 48) | MX_RUN_KEY_RESUMED;
    mx_jit_return_head(cc, exit);
    mx_jit_return_back(cc, key0, NULL, exit);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, key0);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RDX, key_at, MX_X64_RAX);
    uint8_t *multi = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_jit_return_tail(cc);
    mx_jit_return_enter(cc);
    mx_x64_patch(multi, cc->hot.p);
    mx_jit_return_multi(cc, NULL, exit);
}

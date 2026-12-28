
#include "cc.h"

void mx_jit_sink_new(mx_jit_cc_t *cc, uint32_t out, uint32_t cap) {
    mx_jit_drop(cc, out);
    cc->sink = (mx_jit_sink_t) { .ip = cc->ip, .abs = cc->off + out, .cap = cap };
}

bool mx_jit_sink_free(const mx_jit_cc_t *cc, uint32_t reg) {
    return cc->off + reg != cc->sink.abs;
}

bool mx_jit_pure(const mx_jit_cc_t *cc, mx_hop_t hop, mx_jit_pure_t *p) {
    const mx_code_rr_t *rr = (const void *)cc->ip;
    const mx_code_rrr_t *rrr = (const void *)cc->ip;
    const mx_code_rri_t *rri = (const void *)cc->ip;
    switch (hop) {
        case MX_HOP_MOVE_R:
        case MX_HOP_TO_F64:
        case MX_HOP_NEG_I64:
        case MX_HOP_NEG_F64:
        case MX_HOP_BNOT_I64: {
            *p = (mx_jit_pure_t) { .a = rr->a, .b = UINT32_MAX, .out = rr->out };
            return true;
        }
        case MX_HOP_MOVE_I: {
            *p = (mx_jit_pure_t) { .a = UINT32_MAX, .b = UINT32_MAX, .out = ((const mx_code_move_i_t *)(const void *)cc->ip)->out };
            return true;
        }
        case MX_HOP_SET_KIND: {
            *p = (mx_jit_pure_t) { .a = UINT32_MAX, .b = UINT32_MAX, .out = ((const mx_code_set_kind_t *)(const void *)cc->ip)->slot };
            return true;
        }
        case MX_HOP_ADD_I64_RR:
        case MX_HOP_SUB_I64_RR:
        case MX_HOP_MUL_I64_RR:
        case MX_HOP_BAND_I64_RR:
        case MX_HOP_BOR_I64_RR:
        case MX_HOP_BXOR_I64_RR:
        case MX_HOP_SHL_I64_RR:
        case MX_HOP_SHR_I64_RR:
        case MX_HOP_ADD_F64_RR:
        case MX_HOP_SUB_F64_RR:
        case MX_HOP_MUL_F64_RR:
        case MX_HOP_DIV_F64_RR:
        case MX_HOP_DIV_INT_INT: {
            *p = (mx_jit_pure_t) { .a = rrr->a, .b = rrr->b, .out = rrr->out };
            return true;
        }
        case MX_HOP_ADD_I64_RI:
        case MX_HOP_ADD_I64_IR:
        case MX_HOP_SUB_I64_RI:
        case MX_HOP_SUB_I64_IR:
        case MX_HOP_MUL_I64_RI:
        case MX_HOP_MUL_I64_IR:
        case MX_HOP_BAND_I64_RI:
        case MX_HOP_BAND_I64_IR:
        case MX_HOP_BOR_I64_RI:
        case MX_HOP_BOR_I64_IR:
        case MX_HOP_BXOR_I64_RI:
        case MX_HOP_BXOR_I64_IR:
        case MX_HOP_SHL_I64_RI:
        case MX_HOP_SHL_I64_IR:
        case MX_HOP_SHR_I64_RI:
        case MX_HOP_SHR_I64_IR:
        case MX_HOP_ADD_F64_RI:
        case MX_HOP_ADD_F64_IR:
        case MX_HOP_SUB_F64_RI:
        case MX_HOP_SUB_F64_IR:
        case MX_HOP_MUL_F64_RI:
        case MX_HOP_MUL_F64_IR:
        case MX_HOP_DIV_F64_RI:
        case MX_HOP_DIV_F64_IR: {
            *p = (mx_jit_pure_t) { .a = rri->a, .b = UINT32_MAX, .out = rri->out };
            return true;
        }
        case MX_HOP_IDIV_I64_RI:
        case MX_HOP_MOD_I64_RI: {
            int64_t d = (int64_t)rri->imm;
            *p = (mx_jit_pure_t) { .a = rri->a, .b = UINT32_MAX, .out = rri->out };
            return (d > 0 && (d & (d - 1)) == 0) || (d >= 3 && d < (INT64_C(1) << 31));
        }
        default: {
            return false;
        }
    }
}

bool mx_jit_sink_keeps(mx_jit_cc_t *cc, mx_hop_t hop) {
    mx_jit_pure_t pure;
    uint32_t out;
    bool is_kept;
    if (mx_jit_pure(cc, hop, &pure)) {
        out = pure.out;
        is_kept = (pure.a == UINT32_MAX || mx_jit_sink_free(cc, pure.a)) && (pure.b == UINT32_MAX || mx_jit_sink_free(cc, pure.b));
    } else {
        out = UINT32_MAX;
        switch (hop) {
            case MX_HOP_GOTO:
            case MX_HOP_GOTO_HOT: {
                is_kept = mx_jit_can_stitch(cc, ((const mx_code_goto_t *)(const void *)cc->ip)->edge.code);
                break;
            }
            case MX_HOP_TABLE_INIT_IK: {
                const mx_code_table_init_ik_t *op = (const void *)cc->ip;
                mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
                bool is_reg = (op->v.tag & 1) == 0;
                is_kept = !mx_jit_sink_free(cc, op->t) && (uint64_t)op->k == (uint64_t)cc->sink.len + 1 && cc->sink.len < cc->sink.cap && kind != MX_KIND_NIL && (!is_reg || mx_jit_sink_free(cc, (uint32_t)op->v.value));
                break;
            }
            case MX_HOP_TABLE_GET_IK: {
                const mx_code_get_ik_t *op = (const void *)cc->ip;
                uint64_t at = (uint64_t)op->k - 1;
                is_kept = !mx_jit_sink_free(cc, op->t) && mx_jit_sink_free(cc, op->out) && at < cc->sink.len && mx_jit_has_hot(&op->hot) && op->hot.kind == cc->sink.kinds[at] && !op->rec->has_cell_out && mx_jit_can_stitch(cc, op->hot.code);
                break;
            }
            default: {
                is_kept = false;
                break;
            }
        }
    }
    if (is_kept && out != UINT32_MAX && !mx_jit_sink_free(cc, out)) {
        cc->sink.abs = UINT32_MAX;
    }
    return is_kept;
}

bool mx_jit_is_self_lazy(const mx_jit_cc_t *cc) {
    return cc->ninline != 0 && ((cc->lazy >> (cc->ninline - 1)) & 1) != 0;
}

bool mx_jit_has_closure(const mx_jit_cc_t *cc) {
    if (cc->rb->block->func->has_cells) {
        return false;
    } else if (!mx_jit_is_self_lazy(cc)) {
        return true;
    } else {
        uint32_t fn_reg = cc->stack[cc->ninline - 1].fn_reg;
        bool is_outer_lazy = cc->ninline >= 2 && ((cc->lazy >> (cc->ninline - 2)) & 1) != 0;
        return fn_reg != UINT32_MAX && (fn_reg != 0 || !is_outer_lazy);
    }
}

bool mx_jit_reads_self(const mx_code_arg_t *args, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        if ((args[i].tag & 1) == 0 && args[i].value == 0) {
            return true;
        }
    }
    return false;
}

bool mx_jit_frame_keeps_call(const mx_jit_cc_t *cc) {
    const mx_code_call_lua_t *op = (const void *)cc->ip;
    bool is_self_lazy = mx_jit_is_self_lazy(cc);
    if (!mx_jit_defer_can_call(cc) || (is_self_lazy && mx_jit_reads_self(op->args, op->n))) {
        return false;
    } else {
        return !is_self_lazy || op->fn != 0 || mx_jit_is_self_call(cc, op->fn, op->cache.key & MX_JIT_KEY_BLOCK);
    }
}

bool mx_jit_frame_keeps_branch(const mx_jit_cc_t *cc, mx_hop_t hop) {
    const mx_code_br_rr_t *op = (const void *)cc->ip;
    bool is_int = hop >= MX_HOP_BR_LT_I64_RR && hop <= MX_HOP_BR_EQ_I64_IR;
    bool is_float = hop >= MX_HOP_BR_LT_F64_RR && hop <= MX_HOP_BR_EQ_F64_IR;
    bool is_pair = (is_int && (hop - MX_HOP_BR_LT_I64_RR) % 3 == MX_JIT_FORM_RR) || (is_float && (hop - MX_HOP_BR_LT_F64_RR) % 3 == MX_JIT_FORM_RR);
    if (!is_int && !is_float && hop != MX_HOP_BR_BOOL) {
        return false;
    } else if (mx_jit_is_self_lazy(cc) && (op->a == 0 || (is_pair && op->b == 0))) {
        return false;
    } else {
        return mx_jit_plan(cc) != MX_JIT_PLAN_NONE;
    }
}

mx_x64_reg_t mx_jit_use_closure(mx_jit_cc_t *cc) {
    if (mx_jit_is_self_lazy(cc)) {
        const mx_jit_inline_t *level = &cc->stack[cc->ninline - 1];
        return mx_jit_use_g(cc, level->fn_reg - level->k);
    } else {
        return mx_jit_use_g(cc, 0);
    }
}

bool mx_jit_frames_stable(const mx_jit_cc_t *cc) {
    uint32_t base = cc->off;
    for (uint32_t i = cc->ninline; i > 0; i--) {
        const mx_jit_inline_t *level = &cc->stack[i - 1];
        base -= level->k;
        if (((cc->lazy >> (i - 1)) & 1) != 0 && level->fn_reg != UINT32_MAX && mx_jit_is_outer_cell(cc, base + level->fn_reg)) {
            return false;
        }
    }
    return true;
}

bool mx_jit_frame_keeps(const mx_jit_cc_t *cc, mx_hop_t hop) {
    bool is_self_lazy = mx_jit_is_self_lazy(cc);
    mx_jit_pure_t pure;
    if (hop == MX_HOP_RETURN0) {
        return cc->ninline != 0;
    } else if (hop == MX_HOP_RETURN1) {
        const mx_code_arg_t *v = &((const mx_code_return1_t *)(const void *)cc->ip)->v;
        return cc->ninline != 0 && ((v->tag & 1) != 0 || v->value != 0 || !is_self_lazy);
    } else if (mx_jit_pure(cc, hop, &pure)) {
        return !is_self_lazy || (pure.a != 0 && pure.b != 0);
    } else if (hop == MX_HOP_TABLE_GET_SK) {
        const mx_code_get_sk_t *op = (const void *)cc->ip;
        const mx_resume_t *rec = op->rec;
        mx_jit_way_t way = mx_jit_value_way(rec);
        bool has_nil = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) != NULL;
        bool is_single = rec->cache.more == NULL && way.code != NULL && !has_nil && !rec->has_cell_out;
        bool is_agreed = !mx_jit_has_hot(&op->hot) || (op->hot.kind == way.kind && op->hot.code == way.code);
        return op->t != 0 && is_single && is_agreed && mx_jit_can_stitch(cc, way.code);
    } else if (hop == MX_HOP_TABLE_SET_SK) {
        const mx_code_table_set_sk_t *op = (const void *)cc->ip;
        return op->t != 0 && ((op->v.tag & 1) != 0 || op->v.value != 0);
    } else if (hop == MX_HOP_UPVAL_GUARD) {
        return mx_jit_has_closure(cc);
    } else if (hop == MX_HOP_UPVAL_SET) {
        const mx_code_arg_t *v = &((const mx_code_upval_set_t *)(const void *)cc->ip)->v;
        return mx_jit_has_closure(cc) && mx_jit_frames_stable(cc) && ((v->tag & 1) != 0 || v->value != 0);
    } else if (hop == MX_HOP_UPVAL_GET) {
        const mx_code_upval_get_t *op = (const void *)cc->ip;
        const mx_resume_t *rec = op->rec;
        mx_jit_way_t way = mx_jit_any_way(rec);
        bool is_single = rec->cache.more == NULL && way.code != NULL && !rec->has_cell_out;
        bool is_agreed = !mx_jit_has_hot(&op->hot) || (op->hot.kind == way.kind && op->hot.code == way.code);
        return mx_jit_has_closure(cc) && is_single && is_agreed && mx_jit_can_stitch(cc, way.code);
    } else if (hop == MX_HOP_RETURN) {
        const mx_code_return_t *op = (const void *)cc->ip;
        return mx_jit_can_return_many(cc) && !(is_self_lazy && mx_jit_reads_self(op->args, op->n));
    } else if (hop == MX_HOP_CALL_LUA) {
        return mx_jit_frame_keeps_call(cc);
    } else {
        return mx_jit_frame_keeps_branch(cc, hop);
    }
}

void mx_jit_frames_emit(const mx_jit_cc_t *cc, mx_x64_t *a, mx_x64_reg_t boff) {
    uint32_t base = cc->off;
    for (uint32_t i = cc->ninline; i > 0; i--) {
        base -= cc->stack[i - 1].k;
    }
    for (uint32_t i = 0; i < cc->ninline; i++) {
        const mx_jit_inline_t *level = &cc->stack[i];
        if (((cc->lazy >> i) & 1) != 0) {
            int32_t link_at = mx_jit_home_disp(cc, base + level->frame);
            mx_x64_lea(a, MX_X64_RAX, boff, -(int32_t)(cc->off - base));
            mx_x64_store(a, MX_X64_RBX, link_at, MX_X64_RAX);
            if (level->extra != 0) {
                mx_x64_store32_i(a, MX_X64_RBX, link_at + 4, (int32_t)(MX_LINK_LUA | (level->extra << 8)));
            }
            mx_x64_mov_ri(a, MX_X64_RAX, (uint64_t)(uintptr_t)level->rec);
            mx_x64_store(a, MX_X64_RBX, mx_jit_home_disp(cc, base + level->frame + 1), MX_X64_RAX);
            if (level->fn_reg == UINT32_MAX) {
                mx_x64_mov_ri(a, MX_X64_RAX, level->fn_bits);
            } else {
                uint8_t g = mx_jit_find(cc->g, 16, base + level->fn_reg);
                if (g != MX_JIT_NONE) {
                    mx_x64_mov_rr(a, MX_X64_RAX, g);
                } else {
                    mx_x64_load(a, MX_X64_RAX, MX_X64_RBX, mx_jit_home_disp(cc, base + level->fn_reg));
                }
            }
            mx_x64_store(a, MX_X64_RBX, mx_jit_home_disp(cc, base + level->k), MX_X64_RAX);
        }
        base += level->k;
    }
}

void mx_jit_frames_flush(mx_jit_cc_t *cc) {
    if (cc->lazy != 0) {
        uint8_t boff = mx_jit_use_boff(cc);
        mx_jit_frames_emit(cc, &cc->hot, boff);
        cc->lazy = 0;
    }
}

void mx_jit_frames_cold(const mx_jit_cc_t *cc, mx_x64_t *a) {
    if (cc->lazy != 0) {
        mx_x64_load(a, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RBX);
        mx_x64_alu_rm(a, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_shift_i(a, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
        mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RCX, 2);
        mx_jit_frames_emit(cc, a, MX_X64_RCX);
    }
}

void mx_jit_sink_flush(mx_jit_cc_t *cc) {
    int32_t inline_at = (int32_t)offsetof(mx_obj_table_t, inline_array);
    uint8_t *ip = cc->ip;
    uint32_t out = cc->sink.abs - cc->off;
    uint32_t len = cc->sink.len;
    cc->ip = (uint8_t *)cc->sink.ip;
    mx_x64_reg_t t = mx_jit_table_alloc(cc, out, cc->sink.cap, 0);
    cc->ip = ip;
    for (uint32_t i = 0; i < len; i++) {
        int32_t at = inline_at + (int32_t)(i * sizeof(mx_obj_t));
        mx_x64_store16_i(&cc->hot, t, at + (int32_t)offsetof(mx_obj_t, kind), cc->sink.kinds[i]);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RSP, MX_JIT_SINK_AT + (int32_t)(i * sizeof(uint64_t)));
        mx_x64_store(&cc->hot, t, at + (int32_t)offsetof(mx_obj_t, val), MX_X64_RAX);
        cc->fresh_kinds[i] = cc->sink.kinds[i];
    }
    if (len != 0) {
        mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)len);
        mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), (int32_t)len);
    }
    cc->fresh = cc->sink.abs;
    cc->fresh_len = len;
    cc->sink.abs = UINT32_MAX;
    cc->calm = cc->nlabels + 1;
}

bool mx_jit_sink_quiet(const mx_jit_cc_t *cc, mx_hop_t hop) {
    if (hop == MX_HOP_TABLE_NEW) {
        return mx_jit_table_sinks(cc);
    } else if (hop == MX_HOP_TABLE_INIT_IK) {
        const mx_code_table_init_ik_t *op = (const void *)cc->ip;
        return cc->sink.abs == cc->off + op->t;
    } else {
        return false;
    }
}

void mx_jit_sink_settle(mx_jit_cc_t *cc, mx_ir_block_t *block) {
    if (cc->sink.abs != UINT32_MAX) {
        const uint64_t *live = mx_jit_live(cc, block);
        if (mx_jit_keep(cc, cc->sink.abs, live, live)) {
            mx_jit_sink_flush(cc);
        } else {
            cc->sink.abs = UINT32_MAX;
        }
    }
}

bool mx_jit_sink_same(const mx_jit_sink_t *a, const mx_jit_sink_t *b) {
    if (a->abs != b->abs) {
        return false;
    } else if (a->abs == UINT32_MAX) {
        return true;
    } else {
        bool is_same = a->len == b->len && a->cap == b->cap;
        for (uint32_t i = 0; i < a->len && is_same; i++) {
            is_same = a->kinds[i] == b->kinds[i];
        }
        return is_same;
    }
}

void mx_jit_sink_init(mx_jit_cc_t *cc) {
    const mx_code_table_init_ik_t *op = (const void *)cc->ip;
    mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
    mx_jit_store_arg(cc, MX_X64_RSP, MX_JIT_SINK_AT + (int32_t)(cc->sink.len * sizeof(uint64_t)), &op->v, MX_X64_RAX);
    cc->sink.kinds[cc->sink.len] = kind;
    cc->sink.len += 1;
}

uint32_t mx_jit_sink_get(mx_jit_cc_t *cc) {
    const mx_code_get_ik_t *op = (const void *)cc->ip;
    uint64_t at = (uint64_t)op->k - 1;
    return mx_jit_finish_get(cc, op->rec, op->out, mx_jit_cell(cc, op->hot.code), op->hot.kind, MX_X64_RSP, MX_JIT_SINK_AT + (int32_t)(at * sizeof(uint64_t)));
}

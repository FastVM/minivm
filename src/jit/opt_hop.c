
#include "opt.h"

const mx_opt_fn_t mx_opt_fns[MX_OPT_FN_COUNT] = {
    [MX_OPT_FN_SIN] = { .ffi = mx_ffi_math_sin, .fast = mx_ffi_math_sin_fast, .unary = sin },
    [MX_OPT_FN_COS] = { .ffi = mx_ffi_math_cos, .fast = mx_ffi_math_cos_fast, .unary = cos },
    [MX_OPT_FN_TAN] = { .ffi = mx_ffi_math_tan, .fast = mx_ffi_math_tan_fast, .unary = tan },
    [MX_OPT_FN_ASIN] = { .ffi = mx_ffi_math_asin, .fast = mx_ffi_math_asin_fast, .unary = asin },
    [MX_OPT_FN_ACOS] = { .ffi = mx_ffi_math_acos, .fast = mx_ffi_math_acos_fast, .unary = acos },
    [MX_OPT_FN_ATAN] = { .ffi = mx_ffi_math_atan, .fast = mx_ffi_math_atan_fast, .fn = atan2 },
    [MX_OPT_FN_EXP] = { .ffi = mx_ffi_math_exp, .fast = mx_ffi_math_exp_fast, .unary = exp },
    [MX_OPT_FN_LOG] = { .ffi = mx_ffi_math_log, .fast = mx_ffi_math_log_fast, .unary = log },
    [MX_OPT_FN_SQRT] = { .ffi = mx_ffi_math_sqrt, .fast = mx_ffi_math_sqrt_fast, .unary = sqrt },
};

uint64_t mx_opt_fn_code(const mx_opt_fn_t *fn) {
    if (fn->unary != NULL) {
        return (uint64_t)(uintptr_t)fn->unary;
    } else {
        return (uint64_t)(uintptr_t)fn->fn;
    }
}

uint64_t mx_opt_fn_of(mx_ffi_fast_t *fast) {
    for (mx_opt_fn_id_t i = 0; i < MX_OPT_FN_SQRT; i++) {
        if (mx_opt_fns[i].fast == fast) {
            return mx_opt_fn_code(&mx_opt_fns[i]);
        }
    }
    return 0;
}

bool mx_opt_is_math(mx_hop_t hop) {
    return (hop >= MX_HOP_IDIV_F64_RR && hop <= MX_HOP_POW_F64_IR) || hop == MX_HOP_POW_INT_INT;
}

bool mx_opt_is_float_key(const mx_t *vm, const mx_code_arg_t *t, const mx_code_arg_t *k) {
    return t->tag == vm->kinds.table << 1 && k->tag == MX_KIND_FLOAT << 1;
}

uint32_t mx_opt_table_reg(mx_hop_t hop, const uint8_t *ip) {
    if (hop == MX_HOP_TABLE_GET) {
        return (uint32_t)((const mx_code_get_t *)(const void *)ip)->t.value;
    } else if (hop == MX_HOP_TABLE_SET) {
        return (uint32_t)((const mx_code_table_set_t *)(const void *)ip)->t.value;
    } else if (hop == MX_HOP_TABLE_SET_IR || hop == MX_HOP_TABLE_SET_IK) {
        return ((const mx_code_table_set_ir_t *)(const void *)ip)->t;
    } else {
        return ((const mx_code_get_ir_t *)(const void *)ip)->t;
    }
}

uint32_t mx_opt_hop_bytes(mx_hop_t hop) {
    switch (hop) {
        case MX_HOP_IDIV_F64_RR:
        case MX_HOP_MOD_F64_RR:
        case MX_HOP_POW_F64_RR:
        case MX_HOP_POW_INT_INT: {
            return sizeof(mx_code_rrr_t);
        }
        case MX_HOP_IDIV_F64_RI:
        case MX_HOP_IDIV_F64_IR:
        case MX_HOP_MOD_F64_RI:
        case MX_HOP_MOD_F64_IR:
        case MX_HOP_POW_F64_RI:
        case MX_HOP_POW_F64_IR: {
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_TABLE_SET: {
            return sizeof(mx_code_table_set_t);
        }
        case MX_HOP_MOVE_I: {
            return sizeof(mx_code_move_i_t);
        }
        case MX_HOP_MOVE_R:
        case MX_HOP_TO_F64:
        case MX_HOP_NEG_I64:
        case MX_HOP_NEG_F64:
        case MX_HOP_BNOT_I64:
        case MX_HOP_LEN_STR: {
            return sizeof(mx_code_rr_t);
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
            return sizeof(mx_code_rrr_t);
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
            return sizeof(mx_code_rri_t);
        }
        case MX_HOP_IDIV_I64_RR:
        case MX_HOP_MOD_I64_RR: {
            return sizeof(mx_code_rrr_rec_t);
        }
        case MX_HOP_IDIV_I64_RI:
        case MX_HOP_IDIV_I64_IR:
        case MX_HOP_MOD_I64_RI:
        case MX_HOP_MOD_I64_IR: {
            return sizeof(mx_code_rri_rec_t);
        }
        case MX_HOP_LEN_TABLE: {
            return sizeof(mx_code_rr_rec_t);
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
        case MX_HOP_UPVAL_GUARD: {
            return sizeof(mx_code_upval_guard_t);
        }
        case MX_HOP_UPVAL_SET: {
            return sizeof(mx_code_upval_set_t);
        }
        case MX_HOP_TABLE_NEW: {
            return sizeof(mx_code_table_new_t);
        }
        case MX_HOP_TABLE_INIT_SK: {
            return sizeof(mx_code_table_init_sk_t);
        }
        default: {
            return 0;
        }
    }
}

uint32_t mx_opt_use_arg(const mx_code_arg_t *arg, uint32_t *uses, uint32_t n) {
    if ((arg->tag & 1) == 0) {
        uses[n] = (uint32_t)arg->value;
        return n + 1;
    } else {
        return n;
    }
}

uint32_t mx_opt_uses(mx_opt_t *o, mx_hop_t hop, uint8_t *ip, uint32_t *uses) {
    mx_jit_pure_t pure;
    uint32_t n = 0;
    o->cc.ip = ip;
    if (mx_opt_is_math(hop)) {
        const mx_code_rrr_t *op = (const void *)ip;
        uses[0] = op->a;
        n = 1;
        if (hop == MX_HOP_POW_INT_INT || (hop - MX_HOP_IDIV_F64_RR) % 3 == 0) {
            uses[1] = op->b;
            n = 2;
        }
    } else if (hop == MX_HOP_TABLE_GET) {
        const mx_code_get_t *op = (const void *)ip;
        n = mx_opt_use_arg(&op->t, uses, n);
        n = mx_opt_use_arg(&op->k, uses, n);
    } else if (hop == MX_HOP_TABLE_SET) {
        const mx_code_table_set_t *op = (const void *)ip;
        n = mx_opt_use_arg(&op->t, uses, n);
        n = mx_opt_use_arg(&op->k, uses, n);
        n = mx_opt_use_arg(&op->v, uses, n);
    } else if (hop == MX_HOP_METHOD_GET_SK) {
        uses[0] = ((const mx_code_method_get_t *)(const void *)ip)->t;
        n = 1;
    } else if (mx_jit_pure(&o->cc, hop, &pure)) {
        if (pure.a != UINT32_MAX) {
            uses[n] = pure.a;
            n += 1;
        }
        if (pure.b != UINT32_MAX) {
            uses[n] = pure.b;
            n += 1;
        }
    } else if (hop == MX_HOP_IDIV_I64_RR || hop == MX_HOP_MOD_I64_RR) {
        const mx_code_rrr_rec_t *op = (const void *)ip;
        uses[0] = op->a;
        uses[1] = op->b;
        n = 2;
    } else if (hop == MX_HOP_IDIV_I64_RI || hop == MX_HOP_IDIV_I64_IR || hop == MX_HOP_MOD_I64_RI || hop == MX_HOP_MOD_I64_IR || hop == MX_HOP_LEN_TABLE || hop == MX_HOP_LEN_STR) {
        uses[0] = ((const mx_code_rr_t *)(const void *)ip)->a;
        n = 1;
    } else if (hop == MX_HOP_UPVAL_GUARD || hop == MX_HOP_UPVAL_GET) {
        uses[0] = 0;
        n = 1;
    } else if (hop == MX_HOP_UPVAL_SET) {
        uses[0] = 0;
        n = mx_opt_use_arg(&((const mx_code_upval_set_t *)(const void *)ip)->v, uses, 1);
    } else if (hop == MX_HOP_TABLE_SET_SK) {
        const mx_code_table_set_sk_t *op = (const void *)ip;
        uses[0] = op->t;
        n = mx_opt_use_arg(&op->v, uses, 1);
    } else if (hop == MX_HOP_TABLE_SET_IR) {
        const mx_code_table_set_ir_t *op = (const void *)ip;
        uses[0] = op->t;
        uses[1] = op->k;
        n = mx_opt_use_arg(&op->v, uses, 2);
    } else if (hop == MX_HOP_TABLE_SET_IK) {
        const mx_code_table_set_ik_t *op = (const void *)ip;
        uses[0] = op->t;
        n = mx_opt_use_arg(&op->v, uses, 1);
    } else if (hop == MX_HOP_TABLE_GET_SK || hop == MX_HOP_TABLE_GET_IK) {
        uses[0] = ((const mx_code_get_ir_t *)(const void *)ip)->t;
        n = 1;
    } else if (hop == MX_HOP_TABLE_GET_IR) {
        const mx_code_get_ir_t *op = (const void *)ip;
        uses[0] = op->t;
        uses[1] = op->k;
        n = 2;
    } else if (hop == MX_HOP_CALL_LUA) {
        const mx_code_call_lua_t *op = (const void *)ip;
        uses[0] = op->fn;
        n = 1;
        for (uint32_t i = 0; i < op->n && i < MX_OPT_ARGS; i++) {
            n = mx_opt_use_arg(&op->args[i], uses, n);
        }
    } else if (hop == MX_HOP_TAILCALL_LUA) {
        const mx_code_tailcall_lua_t *op = (const void *)ip;
        uses[0] = op->fn;
        n = 1;
        for (uint32_t i = 0; i < op->n && i < MX_OPT_ARGS; i++) {
            n = mx_opt_use_arg(&op->args[i], uses, n);
        }
    } else if (hop == MX_HOP_META_OP) {
        const mx_code_meta_op_t *op = (const void *)ip;
        for (uint32_t i = 0; i < op->nargs; i++) {
            n = mx_opt_use_arg(&op->args[i], uses, n);
        }
    } else if (hop == MX_HOP_TABLE_INIT_SK) {
        const mx_code_table_init_sk_t *op = (const void *)ip;
        uses[0] = op->t;
        n = mx_opt_use_arg(&op->v, uses, 1);
    } else if (hop == MX_HOP_RETURN1) {
        n = mx_opt_use_arg(&((const mx_code_return1_t *)(const void *)ip)->v, uses, n);
    } else if (hop == MX_HOP_RETURN) {
        const mx_code_return_t *op = (const void *)ip;
        for (uint32_t i = 0; i < op->n && i < MX_OPT_RETS; i++) {
            n = mx_opt_use_arg(&op->args[i], uses, n);
        }
    } else if (hop == MX_HOP_META_CMP) {
        const mx_code_meta_cmp_t *op = (const void *)ip;
        n = mx_opt_use_arg(&op->a, uses, n);
        n = mx_opt_use_arg(&op->b, uses, n);
    } else if (hop == MX_HOP_CALL_FAST) {
        const mx_code_call_t *op = (const void *)ip;
        n = mx_opt_use_arg(&op->fn, uses, n);
        for (uint32_t i = 0; i < op->n && i < 3; i++) {
            n = mx_opt_use_arg(&op->args[i], uses, n);
        }
    } else if (hop >= MX_HOP_BR_BOOL && hop <= MX_HOP_BR_EQ_RAW) {
        const mx_code_br_rr_t *op = (const void *)ip;
        bool is_pair = hop != MX_HOP_BR_BOOL && (hop >= MX_HOP_BR_LT_INT_F64 || (hop - MX_HOP_BR_LT_I64_RR) % 3 == 0);
        uses[0] = op->a;
        n = 1;
        if (is_pair) {
            uses[1] = op->b;
            n = 2;
        }
        for (uint32_t i = 0; i < 2 && hop >= MX_HOP_BR_LT_I64_RR && hop <= MX_HOP_BR_EQ_I64_IR; i++) {
            mx_jit_pick_t pick = mx_jit_pick_of(op->edges[i].code, op->edges[1 - i].code, MX_OPT_PICK_SKEW);
            if (pick.is_valid) {
                uses[n] = pick.out;
                n += 1;
            }
            if (pick.is_valid && pick.is_reg) {
                uses[n] = pick.src;
                n += 1;
            }
        }
    }
    return n;
}

uint32_t mx_opt_def(mx_hop_t hop, uint8_t *ip) {
    if (hop == MX_HOP_CALL_FAST && ((const mx_code_call_t *)(const void *)ip)->rec->kind != MX_RESUME_RETURN && ((const mx_code_call_t *)(const void *)ip)->rec->want == 1) {
        return ((const mx_code_call_t *)(const void *)ip)->rec->out;
    } else if (hop == MX_HOP_CALL_FAST || hop == MX_HOP_RETURN || hop == MX_HOP_META_CMP || hop == MX_HOP_META_OP || hop == MX_HOP_TAILCALL_LUA || hop == MX_HOP_TABLE_INIT_SK || hop == MX_HOP_UPVAL_SET || hop == MX_HOP_CALL_LUA || hop == MX_HOP_RETURN0 || hop == MX_HOP_RETURN1 || hop == MX_HOP_TABLE_SET || hop == MX_HOP_TABLE_SET_SK || hop == MX_HOP_TABLE_SET_IR || hop == MX_HOP_TABLE_SET_IK || (hop >= MX_HOP_GOTO && hop <= MX_HOP_BR_EQ_RAW)) {
        return UINT32_MAX;
    } else {
        return ((const mx_code_rr_t *)(const void *)ip)->out;
    }
}

bool mx_opt_is_live_past(mx_opt_t *o, mx_hop_t hop, uint8_t *ip, uint32_t reg) {
    const mx_resume_t *rec = mx_opt_get_rec(hop, ip);
    const mx_code_return_t *ret = (const void *)ip;
    if (hop == MX_HOP_RETURN0 || hop == MX_HOP_RETURN1) {
        return false;
    } else if (hop == MX_HOP_RETURN) {
        return ret->is_spread || ret->n > MX_OPT_RETS;
    } else if (rec != NULL) {
        return rec->kind != MX_RESUME_VALUES || (reg != rec->out && mx_ir_live_test(mx_jit_live(&o->cc, mx_resume_target(rec)), reg));
    } else if (hop < MX_HOP_GOTO || hop > MX_HOP_BR_EQ_RAW) {
        return true;
    }
    mx_opt_succs_t next = mx_opt_succs(o->vm, hop, ip);
    bool is_live = next.n == 0;
    for (uint32_t i = 0; i < next.n; i++) {
        if (next.at[i].code != NULL) {
            const mx_version_t *to = mx_code_version(next.at[i].code);
            is_live = is_live || (reg < to->nkinds && to->kinds[reg] != MX_KIND_NIL);
        } else {
            is_live = is_live || mx_ir_live_test(mx_jit_live(&o->cc, next.at[i].edge->block), reg);
        }
    }
    return is_live;
}

bool mx_opt_is_float_use(mx_opt_t *o, const uint8_t *code, uint32_t reg) {
    uint8_t *ip = mx_code_version(code)->code + sizeof(mx_code_entry_t);
    while (true) {
        mx_hop_t hop = mx_jit_hop_of(o->vm, (uintptr_t)mx_code_hop(ip));
        uint32_t bytes = mx_opt_hop_bytes(hop);
        uint32_t uses[MX_OPT_USES];
        uint32_t n = mx_opt_uses(o, hop, ip, uses);
        for (uint32_t u = 0; u < n; u++) {
            if (uses[u] == reg && hop != MX_HOP_TO_F64) {
                return false;
            }
        }
        if (bytes == 0) {
            return !mx_opt_is_live_past(o, hop, ip, reg);
        } else if (mx_opt_def(hop, ip) == reg) {
            return true;
        }
        ip += bytes;
    }
}

bool mx_opt_has_numbers(const mx_resume_t *rec) {
    uint64_t kinds = UINT64_C(2) << 48;
    return mx_run_cache_find(&rec->cache, kinds | MX_KIND_INT) != NULL && mx_run_cache_find(&rec->cache, kinds | MX_KIND_FLOAT) != NULL;
}

bool mx_opt_is_number(mx_opt_t *o, const mx_opt_step_t *step, const mx_kind_t *kinds, uint32_t n) {
    const mx_code_get_sk_t *sk = (const void *)step->ip;
    const mx_code_array_t *site = mx_opt_array_at(step->ip, step->hop);
    const mx_resume_t *rec = mx_opt_get_rec(step->hop, step->ip);
    bool is_boxed = step->hop == MX_HOP_TABLE_GET_SK || (site != NULL && *site == MX_CODE_ARRAY_MIXED);
    bool is_both = n == 2 && ((kinds[0] == MX_KIND_INT && kinds[1] == MX_KIND_FLOAT) || (kinds[0] == MX_KIND_FLOAT && kinds[1] == MX_KIND_INT));
    bool is_int = n == 1 && kinds[0] == MX_KIND_INT && is_boxed;
    bool is_seen = rec != NULL && n == 1 && mx_kind_is_number(kinds[0]) && (is_boxed || step->hop == MX_HOP_TABLE_GET_IK) && mx_opt_has_numbers(rec);
    bool is_holed = site != NULL && *site == MX_CODE_ARRAY_HOLED;
    return rec != NULL && !is_holed && (is_both || is_int || is_seen) && (step->hop != MX_HOP_TABLE_GET_SK || sk->slot < MX_OPT_SLOT_MAX) && rec->kind == MX_RESUME_VALUES && mx_opt_is_float_use(o, mx_opt_value_code(o->vm, rec, MX_KIND_INT), rec->out);
}

bool mx_opt_is_stored(mx_kind_t kind) {
    return kind != MX_KIND_NIL && !mx_jit_kind_is_ref(kind);
}

bool mx_opt_is_meta_key(uint64_t key) {
    const mx_str_t *str = (const mx_str_t *)(uintptr_t)key;
    return str->len >= 2 && str->buf[0] == '_' && str->buf[1] == '_';
}

mx_kind_t mx_opt_call_kind(uint8_t *ip) {
    const mx_code_call_t *op = (const void *)ip;
    bool is_same = op->fast == mx_ffi_math_abs_fast || op->fast == mx_ffi_base_assert_fast || op->fast == mx_ffi_base_tonumber_fast || op->fast == mx_prim_forprep_step_fast;
    if (op->fast == mx_ffi_math_sqrt_fast || mx_opt_fn_of(op->fast) != 0 || mx_opt_is_float_loop(op)) {
        return MX_KIND_FLOAT;
    } else if (is_same) {
        return (mx_kind_t)(op->args[0].tag >> 1);
    } else if (op->fast == mx_ffi_base_type_fast || op->fast == mx_ffi_base_tostring_fast || op->fast == mx_ffi_string_sub_fast) {
        return MX_KIND_STRING;
    } else {
        return MX_KIND_INT;
    }
}

bool mx_opt_is_plain_call(const mx_code_call_t *op) {
    const mx_resume_t *rec = op->rec;
    return !op->is_spread && (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && ((op->fn.tag & 1) == 0 || op->fn.value == op->ffi) && (rec->kind == MX_RESUME_VALUES || rec->kind == MX_RESUME_RETURN) && !rec->has_cell_out && op->n != 0;
}

bool mx_opt_is_float_loop(const mx_code_call_t *op) {
    mx_kind_t ka = (mx_kind_t)(op->args[0].tag >> 1);
    mx_kind_t kb = (mx_kind_t)(op->args[1].tag >> 1);
    if (op->fast == mx_prim_forprep_initial_fast) {
        return ka == MX_KIND_FLOAT || kb == MX_KIND_FLOAT;
    } else if (op->fast == mx_prim_forprep_limit_fast) {
        return kb == MX_KIND_FLOAT || (mx_kind_t)(op->args[2].tag >> 1) == MX_KIND_FLOAT;
    } else {
        return false;
    }
}

bool mx_opt_is_inext(const mx_t *vm, mx_hop_t hop, const uint8_t *ip) {
    if (hop != MX_HOP_CALL_FAST) {
        return false;
    } else {
        const mx_code_call_t *op = (const void *)ip;
        bool is_walk = op->fast == mx_ffi_base_inext_fast && mx_opt_is_plain_call(op) && op->rec->want == 2 && op->n == 2;
        return is_walk && (op->args[0].tag & 1) == 0 && (mx_kind_t)(op->args[0].tag >> 1) == vm->kinds.table && (mx_kind_t)(op->args[1].tag >> 1) == MX_KIND_INT && mx_jit_inext_way(op->rec).code != NULL;
    }
}

bool mx_opt_is_call(uint8_t *ip) {
    const mx_code_call_t *op = (const void *)ip;
    const mx_code_arg_t *c = &op->args[2];
    mx_kind_t ka = (mx_kind_t)(op->args[0].tag >> 1);
    mx_kind_t kb = (mx_kind_t)(op->args[1].tag >> 1);
    uint32_t n = op->n;
    bool is_tail = op->rec->kind == MX_RESUME_RETURN;
    if (!mx_opt_is_plain_call(op)) {
        return false;
    } else if (op->fast == mx_ffi_base_assert_fast) {
        return (op->rec->want <= 1 || (is_tail && n == 1)) && ka != MX_KIND_NIL;
    } else if (op->rec->want != 1 && !is_tail) {
        return false;
    } else if (op->fast == mx_ffi_base_tonumber_fast) {
        return n == 1 && mx_kind_is_number(ka);
    } else if (op->fast == mx_prim_forprep_step_fast) {
        return n == 1 && ka == MX_KIND_INT;
    } else if (op->fast == mx_ffi_base_type_fast) {
        return true;
    } else if (op->fast == mx_ffi_base_tostring_fast) {
        return ka == MX_KIND_STRING;
    } else if (op->fast == mx_ffi_string_sub_fast) {
        return ka == MX_KIND_STRING && n == 3 && kb == MX_KIND_INT && op->args[1].value == c->value && op->args[1].tag == c->tag;
    } else if (op->fast == mx_ffi_math_sqrt_fast || op->fast == mx_ffi_math_abs_fast || op->fast == mx_ffi_math_floor_fast || op->fast == mx_ffi_math_ceil_fast) {
        return mx_kind_is_number(ka);
    } else if (mx_opt_fn_of(op->fast) != 0) {
        return mx_kind_is_number(ka) && (n == 1 || (n == 2 && op->fast == mx_ffi_math_atan_fast && mx_kind_is_number(kb)));
    } else if (op->fast == mx_ffi_math_max_fast || op->fast == mx_ffi_math_min_fast) {
        return n == 2 && ka == MX_KIND_INT && kb == MX_KIND_INT;
    } else if (op->fast == mx_ffi_string_len_fast) {
        return ka == MX_KIND_STRING;
    } else if (op->fast == mx_ffi_string_byte_fast) {
        return ka == MX_KIND_STRING && (n == 1 || (n == 2 && kb == MX_KIND_INT));
    } else if (op->fast == mx_prim_forprep_initial_fast) {
        return n == 2 && mx_kind_is_number(ka) && mx_kind_is_number(kb);
    } else if (op->fast == mx_prim_forprep_limit_fast) {
        return n == 3 && mx_kind_is_number(ka) && mx_kind_is_number(kb) && mx_kind_is_number((mx_kind_t)(c->tag >> 1));
    } else {
        return false;
    }
}

uint8_t *mx_opt_value_code(mx_t *vm, const mx_resume_t *rec, mx_kind_t kind) {
    uint64_t key = (UINT64_C(2) << 48) | kind;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(vm, rec, &kind, 1, false)->code;
        mx_run_rec_put(vm, rec, key, code);
    }
    return code;
}

uint8_t *mx_opt_values_code(mx_t *vm, const mx_resume_t *rec, const mx_kind_t *kinds) {
    uint64_t key = mx_version_kinds_key(kinds, rec->want) | MX_RUN_KEY_RESUMED;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(vm, rec, kinds, rec->want, true)->code;
        mx_run_rec_put(vm, rec, key, code);
    }
    return code;
}

mx_jit_way_t mx_opt_way(const mx_resume_t *rec, const mx_code_hot_t *hot) {
    if (rec->has_cell_out) {
        return (mx_jit_way_t) {};
    } else if (mx_jit_has_hot(hot)) {
        return (mx_jit_way_t) { .code = hot->code, .kind = hot->kind };
    } else {
        return mx_jit_value_way(rec);
    }
}

bool mx_opt_is_inherited(const mx_code_get_sk_t *op) {
    return op->slot >= MX_OPT_SLOT_MAX && op->chains != NULL && op->chains->n != 0;
}

bool mx_opt_has_one_index(const mx_code_chains_t *chains) {
    for (uint32_t i = 0; i < chains->n; i++) {
        if (chains->ways[i].n == 0 || chains->ways[i].levels[0].index != chains->ways[0].levels[0].index) {
            return false;
        }
    }
    return true;
}

bool mx_opt_is_absent(const mx_code_chains_t *chains) {
    for (uint32_t i = 0; i < chains->n; i++) {
        if (!chains->ways[i].is_absent) {
            return false;
        }
    }
    return true;
}

bool mx_opt_has_nil(const mx_code_get_sk_t *op, mx_kind_t kind) {
    if (!mx_jit_kind_is_ref(kind) || mx_run_cache_find(&op->rec->cache, UINT64_C(2) << 48) == NULL) {
        return false;
    } else {
        for (uint32_t i = 0; i < op->chains->n; i++) {
            if (op->chains->ways[i].is_absent) {
                return true;
            }
        }
        return false;
    }
}

mx_opt_succs_t mx_opt_succs(mx_t *vm, mx_hop_t hop, uint8_t *ip) {
    if (hop == MX_HOP_GOTO || hop == MX_HOP_GOTO_HOT) {
        mx_code_goto_t *op = (void *)ip;
        return (mx_opt_succs_t) { .n = 1, .at = { { .code = op->edge.code, .edge = &op->edge } } };
    } else if (hop >= MX_HOP_BR_LT_I64_RR && hop <= MX_HOP_BR_EQ_I64_IR) {
        mx_code_br_t *op = (void *)ip;
        for (uint32_t i = 0; i < 2; i++) {
            mx_jit_pick_t pick = mx_jit_pick_of(op->edges[i].code, op->edges[1 - i].code, MX_OPT_PICK_SKEW);
            if (pick.is_valid) {
                return (mx_opt_succs_t) { .n = 1, .at = { { .code = op->edges[1 - i].code, .edge = &op->edges[1 - i] } } };
            }
        }
        return (mx_opt_succs_t) { .n = 2, .at = { { .code = op->edges[0].code, .edge = &op->edges[0] }, { .code = op->edges[1].code, .edge = &op->edges[1] } } };
    } else if (hop == MX_HOP_BR_BOOL || hop == MX_HOP_BR_EQ_RAW || hop == MX_HOP_BR_EQ_STR || (hop >= MX_HOP_BR_LT_F64_RR && hop <= MX_HOP_BR_LE_F64_INT)) {
        mx_code_br_t *op = (void *)ip;
        return (mx_opt_succs_t) { .n = 2, .at = { { .code = op->edges[0].code, .edge = &op->edges[0] }, { .code = op->edges[1].code, .edge = &op->edges[1] } } };
    }
    const mx_resume_t *rec = NULL;
    mx_jit_way_t way;
    if (hop == MX_HOP_TABLE_GET_SK && mx_opt_is_inherited((const void *)ip)) {
        const mx_code_get_sk_t *op = (const void *)ip;
        way = mx_opt_way(op->rec, &op->hot);
        if (way.code == NULL && !op->rec->has_cell_out && mx_opt_is_absent(op->chains)) {
            rec = op->rec;
        } else if (way.kind == MX_KIND_FLOAT) {
            way = (mx_jit_way_t) {};
        } else if (way.code != NULL && mx_opt_has_nil(op, way.kind)) {
            return (mx_opt_succs_t) { .n = 2, .at = { { .code = way.code }, { .code = mx_run_cache_find(&op->rec->cache, UINT64_C(2) << 48) } }, .kind = way.kind };
        }
    } else if (hop == MX_HOP_TABLE_GET_SK && ((const mx_code_get_sk_t *)(const void *)ip)->slot < MX_OPT_SLOT_MAX) {
        const mx_code_get_sk_t *op = (const void *)ip;
        way = mx_opt_way(op->rec, &op->hot);
    } else if (hop == MX_HOP_TABLE_GET_IR) {
        const mx_code_get_ir_t *op = (const void *)ip;
        rec = op->rec;
        way = mx_opt_way(op->rec, &op->hot);
    } else if (hop == MX_HOP_TABLE_GET_IK && (uint64_t)((const mx_code_get_ik_t *)(const void *)ip)->k - 1 < (UINT64_C(1) << 24)) {
        const mx_code_get_ik_t *op = (const void *)ip;
        rec = op->rec;
        way = mx_opt_way(op->rec, &op->hot);
    } else if (hop == MX_HOP_TABLE_GET && mx_opt_is_float_key(vm, &((const mx_code_get_t *)(const void *)ip)->t, &((const mx_code_get_t *)(const void *)ip)->k)) {
        const mx_resume_t *from = ((const mx_code_get_t *)(const void *)ip)->rec;
        way = (mx_jit_way_t) {};
        if (!from->has_cell_out) {
            way = mx_jit_value_way(from);
        }
    } else if (hop == MX_HOP_METHOD_GET_SK && ((const mx_code_method_get_t *)(const void *)ip)->slot < MX_OPT_SLOT_MAX) {
        const mx_code_method_get_t *op = (const void *)ip;
        way = mx_opt_way(op->rec, &op->hot);
    } else if (hop == MX_HOP_UPVAL_GET) {
        const mx_code_upval_get_t *op = (const void *)ip;
        way = mx_opt_way(op->rec, &op->hot);
    } else if (hop == MX_HOP_CALL_FAST && ((const mx_code_call_t *)(const void *)ip)->rec->kind != MX_RESUME_VALUES) {
        way = (mx_jit_way_t) {};
    } else if (hop == MX_HOP_CALL_FAST && mx_opt_is_call(ip) && ((const mx_code_call_t *)(const void *)ip)->rec->want == 0) {
        return (mx_opt_succs_t) { .n = 1, .at = { { .code = mx_opt_values_code(vm, ((const mx_code_call_t *)(const void *)ip)->rec, NULL) } } };
    } else if (hop == MX_HOP_CALL_FAST && mx_opt_is_call(ip)) {
        mx_kind_t kind = mx_opt_call_kind(ip);
        way = (mx_jit_way_t) { .kind = kind, .code = mx_opt_value_code(vm, ((const mx_code_call_t *)(const void *)ip)->rec, kind) };
    } else {
        way = (mx_jit_way_t) {};
    }
    uint8_t *none = NULL;
    if (way.code == NULL && rec != NULL && !rec->has_cell_out) {
        none = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48);
    }
    if (none != NULL) {
        return (mx_opt_succs_t) { .n = 1, .at = { { .code = none } } };
    } else if (way.code == NULL || way.kind == MX_KIND_NIL) {
        return (mx_opt_succs_t) {};
    } else {
        return (mx_opt_succs_t) { .n = 1, .at = { { .code = way.code } }, .kind = way.kind };
    }
}

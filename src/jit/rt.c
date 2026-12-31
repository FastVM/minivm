
#include "cc.h"
#include "../lua/rt/coro.h"
#include "../version/lower.h"
#include "../run/op.h"
#include "../value/num.h"
#include "../value/obj.h"

void mx_jit_rt_hop(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_hop_t hop) {
    const mx_code_rrr_t *rrr = (const void *)ip;
    const mx_code_rri_t *rri = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = rri->imm };
    switch (hop) {
        case MX_HOP_SHL_I64_RR: {
            base[rrr->out].i64 = mx_num_shl(base[rrr->a].i64, base[rrr->b].i64);
            break;
        }
        case MX_HOP_SHL_I64_IR: {
            base[rri->out].i64 = mx_num_shl((int64_t)rri->imm, base[rri->a].i64);
            break;
        }
        case MX_HOP_SHR_I64_RR: {
            base[rrr->out].i64 = mx_num_shr(base[rrr->a].i64, base[rrr->b].i64);
            break;
        }
        case MX_HOP_SHR_I64_IR: {
            base[rri->out].i64 = mx_num_shr((int64_t)rri->imm, base[rri->a].i64);
            break;
        }
        case MX_HOP_IDIV_F64_RR: {
            base[rrr->out].f64 = floor(base[rrr->a].f64 / base[rrr->b].f64);
            break;
        }
        case MX_HOP_IDIV_F64_RI: {
            base[rri->out].f64 = floor(base[rri->a].f64 / imm.f64);
            break;
        }
        case MX_HOP_IDIV_F64_IR: {
            base[rri->out].f64 = floor(imm.f64 / base[rri->a].f64);
            break;
        }
        case MX_HOP_MOD_F64_RR: {
            base[rrr->out].f64 = mx_num_fmod(base[rrr->a].f64, base[rrr->b].f64);
            break;
        }
        case MX_HOP_MOD_F64_RI: {
            base[rri->out].f64 = mx_num_fmod(base[rri->a].f64, imm.f64);
            break;
        }
        case MX_HOP_MOD_F64_IR: {
            base[rri->out].f64 = mx_num_fmod(imm.f64, base[rri->a].f64);
            break;
        }
        case MX_HOP_POW_F64_RR: {
            base[rrr->out].f64 = pow(base[rrr->a].f64, base[rrr->b].f64);
            break;
        }
        case MX_HOP_POW_F64_RI: {
            base[rri->out].f64 = pow(base[rri->a].f64, imm.f64);
            break;
        }
        case MX_HOP_POW_F64_IR: {
            base[rri->out].f64 = pow(imm.f64, base[rri->a].f64);
            break;
        }
        case MX_HOP_POW_INT_INT: {
            base[rrr->out].f64 = pow((double)base[rrr->a].i64, (double)base[rrr->b].i64);
            break;
        }
        case MX_HOP_TOSTR_I64: {
            mx_run_op_tostr_i64(vm, base, (const void *)ip);
            break;
        }
        case MX_HOP_TOSTR_F64: {
            mx_run_op_tostr_f64(vm, base, (const void *)ip);
            break;
        }
        case MX_HOP_TABLE_NEW: {
            mx_run_op_table_new(vm, base, (const void *)ip);
            break;
        }
        case MX_HOP_TABLE_INIT: {
            mx_run_op_table_init(vm, base, (const void *)ip);
            break;
        }
        case MX_HOP_TABLE_INIT_IK: {
            mx_run_op_table_init_ik(vm, base, (const void *)ip);
            break;
        }
        case MX_HOP_TABLE_INIT_SK: {
            mx_run_op_table_init_sk(vm, base, (void *)ip);
            break;
        }
        case MX_HOP_CLOSURE: {
            mx_run_op_closure(vm, base, (const void *)ip);
            break;
        }
        case MX_HOP_VARARGS: {
            mx_obj_closure_t *cl = mx_ref_obj(base[0].ref);
            mx_run_op_varargs(vm, base, (const void *)ip, mx_ir_func_frame(cl->block->func));
            break;
        }
        case MX_HOP_UPVAL_SET: {
            const mx_code_upval_set_t *op = (const void *)ip;
            mx_obj_closure_t *cl = mx_ref_obj(base[0].ref);
            mx_upval_set(vm, cl->upvals[op->index], mx_run_arg(&op->v, base));
            break;
        }
    }
}

bool mx_jit_rt_cmp(mx_t *vm, mx_val_t *base, const uint8_t *ip, mx_hop_t hop) {
    const mx_code_br_rr_t *op = (const void *)ip;
    switch (hop) {
        case MX_HOP_BR_LT_INT_F64: {
            return mx_obj_int_lt_float(base[op->a].i64, base[op->b].f64);
        }
        case MX_HOP_BR_LE_INT_F64: {
            return mx_obj_int_le_float(base[op->a].i64, base[op->b].f64);
        }
        case MX_HOP_BR_EQ_INT_F64: {
            return mx_obj_int_eq_float(base[op->a].i64, base[op->b].f64);
        }
        case MX_HOP_BR_LT_F64_INT: {
            return mx_obj_float_lt_int(base[op->a].f64, base[op->b].i64);
        }
        case MX_HOP_BR_LE_F64_INT: {
            return mx_obj_float_le_int(base[op->a].f64, base[op->b].i64);
        }
        case MX_HOP_BR_LT_STR: {
            mx_str_t *x = mx_str_flat(mx_ref_obj(base[op->a].ref));
            mx_str_t *y = mx_str_flat(mx_ref_obj(base[op->b].ref));
            return mx_obj_str_cmp(x, y) < 0;
        }
        case MX_HOP_BR_LE_STR: {
            mx_str_t *x = mx_str_flat(mx_ref_obj(base[op->a].ref));
            mx_str_t *y = mx_str_flat(mx_ref_obj(base[op->b].ref));
            return mx_obj_str_cmp(x, y) <= 0;
        }
        default: {
            return false;
        }
    }
}

void mx_jit_rt_retune(mx_t *vm, mx_version_t *rb, mx_code_hot_t *hot, mx_kind_t kind, const mx_resume_t *rec) {
    uint8_t *code = mx_run_cache_find(&rec->cache, (UINT64_C(2) << 48) | kind);
    if (code != NULL && rb->tier->recompiles < MX_JIT_RECOMPILE_MAX) {
        hot->code = code;
        hot->kind = kind;
        mx_version_tier(rb)->has_head_miss = false;
        mx_jit_recompile(vm, rb);
    }
}

bool mx_jit_rt_replace(mx_t *vm, mx_obj_t t, mx_obj_t k, mx_obj_t v) {
    mx_table_entry_t *e = NULL;
    if (t.kind == vm->kinds.table && v.kind != MX_KIND_NIL && k.kind == MX_KIND_FLOAT) {
        e = mx_table_find_float(mx_obj_get_table(t), k.val.bits);
    } else if (t.kind == vm->kinds.table && v.kind != MX_KIND_NIL && k.kind == MX_KIND_INT && (uint64_t)k.val.i64 - 1 >= (uint64_t)mx_obj_get_table(t)->array_len) {
        e = mx_table_find_int(mx_obj_get_table(t), k.val.i64);
    }
    if (e == NULL || e->val_kind == MX_KIND_NIL) {
        return false;
    } else {
        mx_gc_write_barrier_slot(vm, mx_obj_get_table(t), v);
        mx_table_entry_set_val(e, v);
        return true;
    }
}

bool mx_jit_rt_set(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_hop_t hop) {
    mx_obj_t t;
    mx_obj_t k;
    mx_obj_t v;
    mx_code_void_t *desc;
    switch (hop) {
        case MX_HOP_TABLE_SET_SK: {
            mx_code_table_set_sk_t *op = (void *)ip;
            t = mx_obj_of_table(mx_ref_obj(base[op->t].ref));
            k = mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key });
            v = mx_run_arg(&op->v, base);
            desc = &op->desc;
            break;
        }
        case MX_HOP_TABLE_SET_IR: {
            mx_code_table_set_ir_t *op = (void *)ip;
            t = mx_obj_of_table(mx_ref_obj(base[op->t].ref));
            k = mx_obj_of_int(base[op->k].i64);
            v = mx_run_arg(&op->v, base);
            desc = &op->desc;
            break;
        }
        case MX_HOP_TABLE_SET_IK: {
            mx_code_table_set_ik_t *op = (void *)ip;
            t = mx_obj_of_table(mx_ref_obj(base[op->t].ref));
            k = mx_obj_of_int(op->k);
            v = mx_run_arg(&op->v, base);
            desc = &op->desc;
            break;
        }
        default: {
            mx_code_table_set_t *op = (void *)ip;
            t = mx_run_arg(&op->t, base);
            k = mx_run_arg(&op->k, base);
            v = mx_run_arg(&op->v, base);
            desc = &op->desc;
            break;
        }
    }
    bool is_raw = t.kind == vm->kinds.table && mx_obj_get_table(t)->meta == NULL;
    if (mx_jit_rt_replace(vm, t, k, v)) {
        return true;
    } else if (!is_raw && !(mx_obj_is_table(t) && mx_run_set_is_raw(vm, mx_obj_get_table(t), k))) {
        return false;
    } else {
        uint32_t slot = desc->slot;
        mx_obj_t err = mx_run_set_raw(vm, mx_obj_get_table(t), k, v, &slot);
        if (desc->slot != slot) {
            desc->alt = desc->slot;
            desc->slot = slot;
        }
        return !mx_obj_is_error(err);
    }
}

mx_val_t mx_jit_rt_slice(mx_t *vm, mx_val_t s, int64_t first, int64_t last) {
    const mx_str_t *str = mx_str_flat(mx_ref_obj(s.ref));
    if (first >= 1 && last > first && last <= (int64_t)str->len && last - first < MX_STR_CACHE_MAX) {
        return mx_obj_of_string(mx_str_cache_get(vm, str->buf + first - 1, (uint32_t)(last - first + 1))).val;
    } else {
        return mx_std_str_slice(vm, str, first, last).val;
    }
}

uint8_t *mx_jit_rt_call_fast(mx_t *vm, mx_val_t *base, uint8_t *ip) {
    mx_obj_t small[MX_RUN_SMALL];
    const mx_code_call_t *op = (const void *)ip;
    const mx_resume_t *rec = op->rec;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    uint32_t n = op->n;
    uint32_t nspread;
    if (op->is_spread) {
        nspread = vm->rets.len;
    } else {
        nspread = 0;
    }
    if (fn.kind != MX_KIND_FFI || fn.val.bits != op->ffi || n + nspread > MX_RUN_SMALL || rec->kind != MX_RESUME_VALUES || (rec->want > MX_JIT_WANT_MAX && rec->want != MX_IR_WANT_MULTI)) {
        return NULL;
    } else {
        for (uint32_t i = 0; i < n; i++) {
            small[i] = mx_run_arg(&op->args[i], base);
        }
        if (nspread != 0) {
            memcpy(small + n, vm->rets.vals, sizeof(mx_obj_t) * nspread);
        }
        vm->rets.len = 1;
        vm->rets.vals[0] = mx_obj_of_nil();
        if (!op->fast(vm, n + nspread, small)) {
            if (nspread != 0) {
                memcpy(vm->rets.vals, small + n, sizeof(mx_obj_t) * nspread);
            }
            vm->rets.len = nspread;
            return NULL;
        } else {
            return mx_jit_rt_deliver(vm, base, rec, small);
        }
    }
}

uint8_t *mx_jit_rt_multi(mx_t *vm, const mx_resume_t *rec, const mx_obj_t *vals, uint32_t n) {
    mx_vm_rets_set(vm, vals, n);
    uint64_t key = 1 | mx_run_key_flags(vm, true);
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(vm, rec, NULL, 0, true)->code;
        mx_run_rec_put(vm, rec, key, code);
    }
    return code;
}

uint8_t *mx_jit_rt_deliver(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_obj_t *vals) {
    if (rec->want == MX_IR_WANT_MULTI) {
        return mx_jit_rt_multi(vm, rec, vals, vm->rets.len);
    } else {
        return mx_jit_rt_deliver_n(vm, base, rec, vals, vm->rets.len, rec->want != 1 || vm->rets.len == 0);
    }
}

mx_jit_exit_t mx_jit_rt_ffi(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb) {
    mx_code_call_t *op = (void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    uint32_t total;
    if (is_spread) {
        total = n + vm->rets.len;
    } else {
        total = n;
    }
    uint32_t above = rb->frame + 6 + 2 * total + MX_RUN_SLACK;
    mx_thread_t *th = vm->thread;
    if ((fn.kind != MX_KIND_FFI && fn.kind != vm->kinds.cfn) || vm->is_hooked) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else if ((uint32_t)(base - th->slots) + above > th->limit) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else {
        mx_val_t *at = mx_run_reserve(vm, base, above);
        uint32_t boff = (uint32_t)(at - th->slots);
        uint32_t cw = boff + rb->frame;
        mx_obj_t *args = (mx_obj_t *)(at + rb->frame + 4);
        for (uint32_t i = 0; i < n; i++) {
            args[i] = mx_run_arg(&op->args[i], at);
        }
        if (is_spread) {
            mx_obj_copy(args + n, vm->rets.vals, vm->rets.len);
        }
        mx_ffi_t *call;
        if (fn.kind == MX_KIND_FFI) {
            call = mx_obj_get_ffi(fn);
            if (op->ffi != fn.val.bits) {
                mx_ffi_fast_t *fast = mx_run_fast_of(vm, call);
                op->ffi = fn.val.bits;
                op->fast = fast;
                if (fast != NULL && n <= MX_RUN_SMALL - 2) {
                    op->hop = vm->hops[MX_HOP_CALL_FAST];
                } else {
                    op->hop = vm->hops[MX_HOP_CALL];
                }
            }
        } else {
            call = ((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->fn;
        }
        th->slots[cw].bits = mx_link_make(boff - 2, MX_LINK_C);
        th->slots[cw + 1].bits = (uintptr_t)op->rec;
        *mx_thread_objs(th, cw + 2) = fn;
        th->frame = cw;
        th->top = cw + 4 + 2 * total;
        if (call == mx_prim_pcall && total >= 1 && total <= MX_RUN_SMALL && mx_obj_is_closure(args[0]) && th->nest + th->protects < MX_RUN_C_DEPTH) {
            mx_jit_exit_t direct = mx_jit_rt_pcall(vm, th, cw, args, total);
            if (direct.ip != NULL) {
                return direct;
            }
        }
        vm->rets.len = 1;
        vm->rets.vals[0] = mx_obj_of_nil();
        vm->pending.is_ok = true;
        vm->no_gc += 1;
        call(vm, total, mx_thread_objs(th, cw + 4));
        vm->no_gc -= 1;
        vm->pending.is_ok = false;
        return mx_jit_rt_ffi_after(vm, boff, ip, rb);
    }
}

mx_jit_exit_t mx_jit_rt_pcall(mx_t *vm, mx_thread_t *th, uint32_t cw, const mx_obj_t *args, uint32_t total) {
    mx_obj_t small[MX_RUN_SMALL];
    for (uint32_t i = 0; i < total; i++) {
        small[i].kind = args[i].kind;
        small[i].val = args[i].val;
    }
    const mx_resume_t *crec = (const mx_resume_t *)th->slots[cw + 1].bits;
    *mx_thread_objs(th, cw + 4) = mx_obj_of_nil();
    mx_version_t *crb = mx_run_push(vm, th, cw + 6, mx_link_make(cw, MX_LINK_PROTECT), crec, small[0], small + 1, total - 1);
    if (crb == NULL) {
        memcpy(mx_thread_objs(th, cw + 4), small, sizeof(mx_obj_t) * total);
        return (mx_jit_exit_t) {};
    } else {
        th->protects += 1;
        return (mx_jit_exit_t) { .ip = crb->code, .base = th->slots + cw + 8 };
    }
}

mx_jit_exit_t mx_jit_rt_ffi_after(mx_t *vm, uint32_t boff, uint8_t *ip, mx_version_t *rb) {
    const mx_resume_t *site = ((const mx_code_call_t *)(const void *)ip)->rec;
    mx_thread_t *th = vm->thread;
    uint32_t cw = boff + rb->frame;
    mx_val_t *after = th->slots + boff;
    mx_obj_t first = mx_obj_load(mx_thread_objs(th, cw + 4));
    mx_obj_t herr;
    if (!vm->pending.is_set && !mx_obj_is_error(first) && vm->is_hooked && !mx_run_site_is_prim(site)) {
        if (th->top < cw + 4 + 2 * vm->rets.len) {
            th->top = cw + 4 + 2 * vm->rets.len;
        }
        herr = mx_run_hook_vals(vm, th, site, mx_thread_objs(th, cw + 4), vm->rets.len);
        mx_run_rets_blank(vm);
        after = th->slots + boff;
    } else {
        herr = mx_obj_of_nil();
    }
    if (vm->pending.is_set) {
        mx_jit_exit_t sw = mx_jit_rt_switch(vm, cw);
        if (sw.ip != NULL) {
            return sw;
        }
        mx_jit_exit_t pc = mx_jit_rt_pending_call(vm, cw, boff);
        if (pc.ip != NULL) {
            return pc;
        }
        vm->jit.handoff = MX_JIT_HANDOFF_PENDING;
        vm->jit.hand_cw = cw;
        return (mx_jit_exit_t) { .ip = NULL, .base = after };
    } else if (mx_obj_is_error(first)) {
        vm->jit.handoff = MX_JIT_HANDOFF_FAIL;
        vm->jit.hand_err = first;
        vm->jit.hand_rec = site;
        return (mx_jit_exit_t) { .ip = NULL, .base = after };
    } else if (mx_obj_is_error(herr)) {
        vm->jit.handoff = MX_JIT_HANDOFF_FAIL;
        vm->jit.hand_err = herr;
        vm->jit.hand_rec = site;
        return (mx_jit_exit_t) { .ip = NULL, .base = after };
    } else {
        mx_obj_t *res = mx_thread_objs(th, cw + 4);
        const mx_resume_t *rec = (const mx_resume_t *)th->slots[cw + 1].bits;
        uintptr_t link = after[-2].bits;
        const mx_resume_t *up = (const mx_resume_t *)after[-1].bits;
        bool is_up = rec->kind == MX_RESUME_RETURN && !vm->is_hooked && mx_link_tag(link) == MX_LINK_LUA && up->kind == MX_RESUME_VALUES;
        if (rec->kind == MX_RESUME_VALUES && rec->want <= MX_JIT_WANT_MAX) {
            return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_n(vm, after, rec, res, vm->rets.len, true), .base = after };
        } else if (rec->kind == MX_RESUME_VALUES && rec->want == MX_IR_WANT_MULTI) {
            return (mx_jit_exit_t) { .ip = mx_jit_rt_multi(vm, rec, res, vm->rets.len), .base = after };
        } else if (is_up && up->want == MX_IR_WANT_MULTI) {
            mx_val_t *caller = th->slots + mx_link_caller(link) + 2;
            return (mx_jit_exit_t) { .ip = mx_jit_rt_multi(vm, up, res, vm->rets.len), .base = caller };
        } else if (is_up && up->want <= MX_JIT_WANT_MAX) {
            mx_val_t *caller = th->slots + mx_link_caller(link) + 2;
            return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_n(vm, caller, up, res, vm->rets.len, true), .base = caller };
        } else {
            vm->jit.handoff = MX_JIT_HANDOFF_DELIVER;
            vm->jit.hand_rec = rec;
            vm->jit.hand_vals = res;
            vm->jit.hand_n = vm->rets.len;
            return (mx_jit_exit_t) { .ip = NULL, .base = after };
        }
    }
}

static inline mx_thread_t *mx_jit_switch_peer(mx_t *vm, mx_run_pending_kind_t kind, mx_thread_t *co, mx_obj_t extra) {
    mx_thread_t *th = vm->thread;
    mx_thread_t *to;
    if (vm->is_hooked) {
        return NULL;
    } else if ((kind == MX_RUN_PENDING_KIND_RESUME_WRAP || kind == MX_RUN_PENDING_KIND_RESUME) && co->api == NULL && th->nest + th->protects + 1 < MX_RUN_C_DEPTH) {
        to = co;
    } else if (kind == MX_RUN_PENDING_KIND_YIELD && !mx_obj_is_truthy(extra) && !th->is_c_resumed && th->api == NULL) {
        to = th->resumer;
    } else {
        return NULL;
    }
    if (to == NULL || to->frame == MX_THREAD_NONE) {
        return NULL;
    }
    uint32_t at = to->frame;
    uintptr_t link = to->slots[at].bits;
    const mx_resume_t *rec = (const mx_resume_t *)to->slots[at + 1].bits;
    if (mx_link_tag(link) != MX_LINK_C || rec == NULL || rec->kind != MX_RESUME_VALUES || (rec->want > MX_JIT_WANT_MAX && rec->want != MX_IR_WANT_MULTI)) {
        return NULL;
    } else {
        return to;
    }
}

static inline mx_jit_exit_t mx_jit_switch_go(mx_t *vm, mx_run_pending_kind_t kind, mx_thread_t *to, uint32_t cw, const mx_obj_t *pargs, uint32_t pn) {
    mx_thread_t *th = vm->thread;
    uintptr_t link = to->slots[to->frame].bits;
    const mx_resume_t *rec = (const mx_resume_t *)to->slots[to->frame + 1].bits;
    if (kind == MX_RUN_PENDING_KIND_YIELD && th->shape == MX_THREAD_SHAPE_STATUS) {
        mx_vm_rets_prepend(vm, mx_obj_of_boolean(true), pargs, pn);
        pargs = vm->rets.vals;
        pn += 1;
    }
    if (kind != MX_RUN_PENDING_KIND_YIELD) {
        to->nest = th->nest + th->protects + 1;
        th->status = MX_THREAD_NORMAL;
        th->top = cw + 4;
        to->resumer = th;
        to->is_c_resumed = false;
        to->token = vm->token_cur;
        if (kind == MX_RUN_PENDING_KIND_RESUME) {
            to->shape = MX_THREAD_SHAPE_STATUS;
        } else {
            to->shape = MX_THREAD_SHAPE_WRAP;
        }
    } else {
        th->status = MX_THREAD_SUSPENDED;
        th->top = cw + 4;
        th->resumer = NULL;
    }
    vm->thread = to;
    to->status = MX_THREAD_RUNNING;
    mx_val_t *base = to->slots + mx_link_caller(link) + 2;
    if (rec->want == 1 && pn != 0 && !rec->has_cell_out && rec->cache.key == ((UINT64_C(2) << 48) | MX_RUN_KEY_RESUMED | pargs[0].kind)) {
        base[rec->out] = pargs[0].val;
        return (mx_jit_exit_t) { .ip = rec->cache.code, .base = base };
    } else if (rec->want == 0 && !rec->has_cell_out && rec->cache.key == ((UINT64_C(1) << 48) | MX_RUN_KEY_RESUMED)) {
        return (mx_jit_exit_t) { .ip = rec->cache.code, .base = base };
    } else if (rec->want == MX_IR_WANT_MULTI) {
        return (mx_jit_exit_t) { .ip = mx_jit_rt_multi(vm, rec, pargs, pn), .base = base };
    } else {
        return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_n(vm, base, rec, pargs, pn, true), .base = base };
    }
}

mx_jit_exit_t mx_jit_rt_switch(mx_t *vm, uint32_t cw) {
    const mx_run_pending_t *call = &vm->pending.call;
    mx_thread_t *to = mx_jit_switch_peer(vm, call->kind, call->thread, call->extra);
    if (to == NULL) {
        return (mx_jit_exit_t) {};
    } else {
        vm->pending.is_set = false;
        return mx_jit_switch_go(vm, call->kind, to, cw, vm->pending.args, call->nargs);
    }
}

mx_jit_exit_t mx_jit_rt_pending_call(mx_t *vm, uint32_t cw, uint32_t boff) {
    const mx_run_pending_t *call = &vm->pending.call;
    mx_thread_t *th = vm->thread;
    bool is_protect = call->kind == MX_RUN_PENDING_KIND_PROTECT || call->kind == MX_RUN_PENDING_KIND_PROTECT_MSGH;
    if (vm->is_hooked || !mx_obj_is_closure(call->fn) || mx_link_tag(th->slots[cw].bits) != MX_LINK_C) {
        return (mx_jit_exit_t) {};
    } else if (call->kind != MX_RUN_PENDING_KIND_CALL && call->kind != MX_RUN_PENDING_KIND_OVER && !is_protect) {
        return (mx_jit_exit_t) {};
    } else if (is_protect && th->nest + th->protects >= MX_RUN_C_DEPTH) {
        return (mx_jit_exit_t) {};
    } else {
        const mx_resume_t *crec = (const mx_resume_t *)th->slots[cw + 1].bits;
        uint32_t at;
        uintptr_t link;
        if (is_protect) {
            mx_link_tag_t tag;
            if (call->kind == MX_RUN_PENDING_KIND_PROTECT) {
                tag = MX_LINK_PROTECT;
            } else {
                tag = MX_LINK_PROTECT_MSGH;
            }
            *mx_thread_objs(th, cw + 4) = call->extra;
            at = cw + 6;
            link = mx_link_make(cw, tag);
        } else if (call->kind == MX_RUN_PENDING_KIND_OVER) {
            at = cw + 4;
            link = mx_link_make(cw, MX_LINK_OVER);
            crec = NULL;
        } else {
            at = cw;
            link = mx_link_make(boff - 2, MX_LINK_LUA);
        }
        mx_version_t *crb = mx_run_push(vm, th, at, link, crec, call->fn, vm->pending.args, call->nargs);
        if (crb == NULL) {
            return (mx_jit_exit_t) {};
        } else {
            vm->pending.is_set = false;
            if (is_protect) {
                th->protects += 1;
            }
            return (mx_jit_exit_t) { .ip = crb->code, .base = th->slots + at + 2 };
        }
    }
}

mx_jit_exit_t mx_jit_rt_coro(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb) {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    mx_thread_t *th = vm->thread;
    uint32_t n = op->n;
    uint32_t above = rb->frame + 6 + 2 * n + MX_RUN_SLACK;
    mx_run_pending_kind_t kind;
    mx_thread_t *to;
    uint32_t skip = 0;
    bool is_resume = fn.kind == MX_KIND_FFI && mx_obj_get_ffi(fn) == mx_ffi_coro_resume && n >= 1 && (mx_kind_t)(op->args[0].tag >> 1) == vm->kinds.thread;
    if (is_resume && mx_obj_get_thread(mx_run_arg(&op->args[0], base))->status == MX_THREAD_SUSPENDED) {
        kind = MX_RUN_PENDING_KIND_RESUME;
        to = mx_jit_switch_peer(vm, kind, mx_obj_get_thread(mx_run_arg(&op->args[0], base)), mx_obj_of_nil());
        skip = 1;
    } else if (fn.kind == MX_KIND_FFI && mx_obj_get_ffi(fn) == mx_ffi_coro_yield && th != vm->main && th->token == vm->token_cur) {
        kind = MX_RUN_PENDING_KIND_YIELD;
        to = mx_jit_switch_peer(vm, kind, NULL, mx_obj_of_nil());
    } else if (fn.kind == vm->kinds.cfn && ((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->fn == mx_ffi_coro_wrap_call) {
        mx_thread_t *co = mx_obj_get_thread(((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->values[0]);
        kind = MX_RUN_PENDING_KIND_RESUME_WRAP;
        if (co->status == MX_THREAD_SUSPENDED) {
            to = mx_jit_switch_peer(vm, kind, co, mx_obj_of_nil());
        } else {
            to = NULL;
        }
    } else {
        kind = MX_RUN_PENDING_KIND_CALL;
        to = NULL;
    }
    if (to == NULL || op->is_spread || n > MX_RUN_SMALL || (uint32_t)(base - th->slots) + above > th->limit) {
        return mx_jit_rt_ffi(vm, base, ip, rb);
    } else {
        mx_obj_t small[MX_RUN_SMALL];
        for (uint32_t i = 0; i < n; i++) {
            small[i] = mx_run_arg(&op->args[i], base);
        }
        mx_val_t *at = mx_run_reserve(vm, base, above);
        uint32_t boff = (uint32_t)(at - th->slots);
        uint32_t cw = boff + rb->frame;
        th->slots[cw].bits = mx_link_make(boff - 2, MX_LINK_C);
        th->slots[cw + 1].bits = (uintptr_t)op->rec;
        *mx_thread_objs(th, cw + 2) = fn;
        th->frame = cw;
        return mx_jit_switch_go(vm, kind, to, cw, small + skip, n - skip);
    }
}

mx_jit_exit_t mx_jit_rt_return_vals(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_obj_t *vals) {
    uint32_t n = vm->rets.len;
    uintptr_t link = base[-2].bits;
    const mx_resume_t *up = (const mx_resume_t *)base[-1].bits;
    bool is_up = !vm->is_hooked && mx_link_tag(link) == MX_LINK_LUA && up->kind == MX_RESUME_VALUES;
    bool is_one = !vm->is_hooked && mx_link_tag(link) == MX_LINK_LUA && (up->kind == MX_RESUME_AT || up->kind == MX_RESUME_BRANCH);
    if (is_one) {
        mx_val_t *caller = vm->thread->slots + mx_link_caller(link) + 2;
        mx_obj_t v;
        if (n != 0) {
            v = vals[0];
        } else {
            v = mx_obj_of_nil();
        }
        return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_at(vm, caller, up, v), .base = caller };
    } else if (is_up && up->want == MX_IR_WANT_MULTI) {
        mx_val_t *caller = vm->thread->slots + mx_link_caller(link) + 2;
        return (mx_jit_exit_t) { .ip = mx_jit_rt_multi(vm, up, vals, n), .base = caller };
    } else if (is_up && up->want <= MX_JIT_WANT_MAX) {
        mx_val_t *caller = vm->thread->slots + mx_link_caller(link) + 2;
        return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_n(vm, caller, up, vals, n, true), .base = caller };
    } else {
        mx_vm_rets_set(vm, vals, n);
        vm->jit.handoff = MX_JIT_HANDOFF_DELIVER;
        vm->jit.hand_rec = rec;
        vm->jit.hand_vals = vm->rets.vals;
        vm->jit.hand_n = n;
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    }
}

mx_jit_exit_t mx_jit_rt_return_protect(mx_t *vm, mx_val_t *base, const uint8_t *ip, mx_hop_t hop) {
    mx_thread_t *th = vm->thread;
    uint32_t cw = mx_link_caller(base[-2].bits);
    uintptr_t clink = th->slots[cw].bits;
    const mx_resume_t *rec = (const mx_resume_t *)th->slots[cw + 1].bits;
    mx_obj_t small[MX_RUN_SMALL];
    uint32_t n;
    if (hop == MX_HOP_RETURN0) {
        n = 1;
    } else if (hop == MX_HOP_RETURN1) {
        small[1] = mx_run_arg(&((const mx_code_return1_t *)(const void *)ip)->v, base);
        n = 2;
    } else if (!((const mx_code_return_t *)(const void *)ip)->is_spread && ((const mx_code_return_t *)(const void *)ip)->n < MX_RUN_SMALL) {
        const mx_code_return_t *op = (const void *)ip;
        for (uint32_t i = 0; i < op->n; i++) {
            small[i + 1] = mx_run_arg(&op->args[i], base);
        }
        n = op->n + 1;
    } else {
        n = 0;
    }
    if (n == 0 || vm->is_hooked || mx_link_tag(clink) != MX_LINK_C || rec == NULL || rec->kind != MX_RESUME_VALUES || (rec->want > MX_JIT_WANT_MAX && rec->want != MX_IR_WANT_MULTI)) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else {
        small[0] = mx_obj_of_boolean(true);
        th->protects -= 1;
        mx_val_t *after = th->slots + mx_link_caller(clink) + 2;
        if (rec->want == MX_IR_WANT_MULTI) {
            return (mx_jit_exit_t) { .ip = mx_jit_rt_multi(vm, rec, small, n), .base = after };
        } else {
            return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_n(vm, after, rec, small, n, true), .base = after };
        }
    }
}

mx_jit_exit_t mx_jit_rt_return(mx_t *vm, mx_val_t *base, const uint8_t *ip, mx_hop_t hop) {
    uintptr_t link = base[-2].bits;
    const mx_resume_t *rec = (const mx_resume_t *)base[-1].bits;
    if (mx_link_tag(link) == MX_LINK_PROTECT || mx_link_tag(link) == MX_LINK_PROTECT_MSGH) {
        return mx_jit_rt_return_protect(vm, base, ip, hop);
    } else if (mx_link_tag(link) == MX_LINK_LUA && (rec->kind == MX_RESUME_AT || rec->kind == MX_RESUME_BRANCH) && !vm->is_hooked && hop != MX_HOP_RETURN) {
        mx_obj_t v;
        if (hop == MX_HOP_RETURN1) {
            v = mx_run_arg(&((const mx_code_return1_t *)(const void *)ip)->v, base);
        } else {
            v = mx_obj_of_nil();
        }
        mx_val_t *after = vm->thread->slots + mx_link_caller(link) + 2;
        return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_at(vm, after, rec, v), .base = after };
    } else if (mx_link_tag(link) != MX_LINK_LUA || rec->kind != MX_RESUME_VALUES || (rec->want > MX_JIT_WANT_MAX && rec->want != MX_IR_WANT_MULTI)) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else {
        mx_obj_t small[MX_RUN_SMALL];
        const mx_obj_t *vals;
        uint32_t n;
        if (hop == MX_HOP_RETURN0) {
            vals = small;
            n = 0;
        } else if (hop == MX_HOP_RETURN1) {
            small[0] = mx_run_arg(&((const mx_code_return1_t *)(const void *)ip)->v, base);
            vals = small;
            n = 1;
        } else {
            const mx_code_return_t *op = (const void *)ip;
            uint32_t count = op->n;
            if (!op->is_spread && count <= MX_RUN_SMALL) {
                for (uint32_t i = 0; i < count; i++) {
                    small[i] = mx_run_arg(&op->args[i], base);
                }
                vals = small;
                n = count;
            } else {
                uint32_t extra;
                if (op->is_spread) {
                    extra = vm->rets.len;
                } else {
                    extra = 0;
                }
                mx_obj_t *out = mx_vm_rets_reserve(vm, count + extra);
                memmove(out + count, out, sizeof(mx_obj_t) * extra);
                for (uint32_t i = 0; i < count; i++) {
                    out[i] = mx_run_arg(&op->args[i], base);
                }
                vm->rets.len = count + extra;
                vals = vm->rets.vals;
                n = count + extra;
            }
        }
        mx_val_t *after = vm->thread->slots + mx_link_caller(link) + 2;
        if (rec->want == MX_IR_WANT_MULTI) {
            return (mx_jit_exit_t) { .ip = mx_jit_rt_multi(vm, rec, vals, n), .base = after };
        } else {
            return (mx_jit_exit_t) { .ip = mx_jit_rt_deliver_n(vm, after, rec, vals, n, true), .base = after };
        }
    }
}

mx_jit_exit_t mx_jit_rt_call_lua(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb) {
    mx_code_call_lua_t *op = (void *)ip;
    mx_obj_t fn = mx_obj_of_raw(MX_KIND_CLOSURE, base[op->fn]);
    mx_ir_block_t *block = mx_obj_get_closure(fn)->block;
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    const mx_resume_t *rec = op->rec;
    mx_resume_cache_t *cache = &op->cache;
    const mx_code_arg_t *argp = op->args;
    uint32_t total;
    if (is_spread) {
        total = n + vm->rets.len;
    } else {
        total = n;
    }
    uint64_t base_key = (uint64_t)(uintptr_t)block | (uint64_t)vm->is_hooked;
    bool is_rest_ok = block->func->nparams <= n + 4;
    uint64_t key;
    if (!is_spread) {
        key = base_key;
    } else if (block->func->is_vararg && is_rest_ok) {
        key = base_key | (MX_JIT_KEY_REST << 48);
    } else if (total == n + 1) {
        key = base_key | (((uint64_t)vm->rets.vals[0].kind + 1) << 48);
    } else if (is_rest_ok) {
        key = base_key | (MX_JIT_KEY_REST << 48);
    } else {
        key = 0;
    }
    bool is_keyed = key != 0;
    uint8_t *found;
    if (is_keyed) {
        found = mx_run_cache_find(cache, key);
    } else {
        found = NULL;
    }
    uint8_t *code;
    if (found != NULL && (key >> 48) == MX_JIT_KEY_REST && !mx_run_rest_fits(found, n, &vm->rets)) {
        code = NULL;
    } else {
        code = found;
    }
    if (code == NULL) {
        mx_kind_t kinds[MX_IR_BRANCH_MAX_ARGS + 1];
        for (uint32_t i = 0; i < n; i++) {
            kinds[i] = (mx_kind_t)(argp[i].tag >> 1);
        }
        for (uint32_t i = n; i < total && i < block->func->nparams; i++) {
            kinds[i] = vm->rets.vals[i - n].kind;
        }
        code = mx_version_args(vm, block, kinds, total)->code;
        if (is_keyed) {
            mx_run_cache_put(vm, rb->block->func->unit, cache, key, code);
            mx_run_settle_room(op);
        }
    }
    const mx_version_t *crb = mx_code_version(code);
    uint32_t frame = crb->frame;
    uint32_t above = rb->frame + 2 + frame + 2 + 2 * total + MX_RUN_SLACK;
    if ((uint32_t)(base - vm->thread->slots) + above > vm->thread->limit) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else {
        mx_val_t *at = mx_run_reserve(vm, base, above);
        mx_val_t *callee = at + rb->frame + 2;
        callee[-2].bits = mx_link_make((uint32_t)(at - vm->thread->slots) - 2, MX_LINK_LUA);
        callee[-1].bits = (uintptr_t)rec;
        callee[0] = fn.val;
        uint32_t np = crb->nparams;
        for (uint32_t i = 0; i < np; i++) {
            if (i < n) {
                callee[i + 1] = mx_run_arg(&argp[i], at).val;
            } else if (i < total) {
                callee[i + 1] = vm->rets.vals[i - n].val;
            } else {
                callee[i + 1].bits = 0;
            }
        }
        if (crb->is_vararg) {
            uint32_t nextra;
            if (total > np) {
                nextra = total - np;
            } else {
                nextra = 0;
            }
            callee[frame].bits = nextra;
            mx_obj_t *spill = (mx_obj_t *)(callee + frame + 2);
            for (uint32_t j = 0; j < nextra; j++) {
                uint32_t i = np + j;
                if (i < n) {
                    spill[j] = mx_run_arg(&argp[i], at);
                } else {
                    spill[j] = vm->rets.vals[i - n];
                }
            }
        }
        return (mx_jit_exit_t) { .ip = code, .base = callee };
    }
}

bool mx_jit_rt_is_arith(mx_op_t op) {
    return op == MX_OP_ADD || op == MX_OP_SUB || op == MX_OP_MUL || op == MX_OP_DIV || op == MX_OP_IDIV || op == MX_OP_MOD || op == MX_OP_POW;
}

uint8_t *mx_jit_rt_meta_pure(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_op_t mop, mx_obj_t a, mx_obj_t b) {
    mx_obj_t v = mx_meta_arith(vm, mop, a, b);
    if (mx_obj_is_error(v)) {
        return NULL;
    } else if (rec->kind == MX_RESUME_AT || rec->kind == MX_RESUME_BRANCH) {
        return mx_jit_rt_deliver_at(vm, base, rec, v);
    } else if (rec->kind == MX_RESUME_VALUES && rec->want <= MX_JIT_WANT_MAX) {
        return mx_jit_rt_deliver_n(vm, base, rec, &v, 1, true);
    } else {
        return NULL;
    }
}

mx_jit_exit_t mx_jit_rt_meta(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb) {
    mx_op_t mop;
    mx_obj_t a;
    mx_obj_t b;
    uint32_t nargs;
    const mx_resume_t *rec;
    mx_hop_t hop = mx_jit_hop_of(vm, (uintptr_t)mx_code_hop(ip));
    if (hop == MX_HOP_TABLE_GET_SK) {
        const mx_code_get_sk_t *get = (const void *)ip;
        mop = MX_OP_GET;
        a = mx_obj_of_raw(vm->kinds.table, base[get->t]);
        b = mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = get->key });
        nargs = 2;
        rec = get->rec;
    } else if (hop == MX_HOP_TABLE_GET_IR) {
        const mx_code_get_ir_t *get = (const void *)ip;
        mop = MX_OP_GET;
        a = mx_obj_of_raw(vm->kinds.table, base[get->t]);
        b = mx_obj_of_int(base[get->k].i64);
        nargs = 2;
        rec = get->rec;
    } else if (hop == MX_HOP_TABLE_GET_IK) {
        const mx_code_get_ik_t *get = (const void *)ip;
        mop = MX_OP_GET;
        a = mx_obj_of_raw(vm->kinds.table, base[get->t]);
        b = mx_obj_of_int(get->k);
        nargs = 2;
        rec = get->rec;
    } else if (hop == MX_HOP_TABLE_GET) {
        const mx_code_get_t *get = (const void *)ip;
        mop = MX_OP_GET;
        a = mx_run_arg(&get->t, base);
        b = mx_run_arg(&get->k, base);
        nargs = 2;
        rec = get->rec;
    } else if (hop == MX_HOP_LEN_TABLE) {
        const mx_code_rr_rec_t *len = (const void *)ip;
        mop = MX_OP_LEN;
        a = mx_obj_of_raw(vm->kinds.table, base[len->a]);
        b = a;
        nargs = 1;
        rec = mx_lower_late_rec(vm, rb, ip + offsetof(mx_code_rr_rec_t, late));
    } else if (hop == MX_HOP_META_CMP) {
        const mx_code_meta_cmp_t *cmp = (const void *)ip;
        mop = cmp->op;
        a = mx_run_arg(&cmp->a, base);
        b = mx_run_arg(&cmp->b, base);
        nargs = 2;
        rec = cmp->rec;
    } else if (hop != MX_HOP_META_OP) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else {
        const mx_code_meta_op_t *op = (const void *)ip;
        mop = op->op;
        a = mx_run_arg(&op->args[0], base);
        if (op->nargs == 2) {
            b = mx_run_arg(&op->args[1], base);
        } else {
            b = a;
        }
        nargs = op->nargs;
        rec = op->rec;
    }
    mx_run_eq_t eq;
    if (mop == MX_OP_EQ) {
        eq = mx_run_eq_raw(vm, a, b);
    } else {
        eq = (mx_run_eq_t) {};
    }
    if (eq.is_known && rec->kind == MX_RESUME_BRANCH) {
        uint64_t key = ((uint64_t)eq.is_eq + 1) | mx_run_key_flags(vm, false);
        uint8_t *code = mx_run_cache_find(&rec->cache, key);
        if (code == NULL) {
            code = mx_version_branch(vm, rec, eq.is_eq, false)->code;
            mx_run_rec_put(vm, rec, key, code);
        }
        return (mx_jit_exit_t) { .ip = code, .base = base };
    } else if (eq.is_known) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    }
    mx_obj_t handler = vm->kinds.ptr[a.kind].ops[mop];
    mx_run_meta_call_t mc;
    if (vm->is_hooked) {
        mc = (mx_run_meta_call_t) {};
    } else if (mop == MX_OP_EQ && mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_eq.fn) {
        mc = mx_run_eq_closure(vm, a, b);
    } else if (mop == MX_OP_GET && mx_run_is_std_index(vm, MX_OP_GET, handler)) {
        mc = mx_run_meta_closure(vm, MX_OP_GET, (mx_obj_t[2]) { a, b });
    } else if (mop == MX_OP_GET) {
        mc = (mx_run_meta_call_t) {};
    } else if (mx_run_std_arith(mop) != NULL && mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == mx_run_std_arith(mop)) {
        mc = mx_run_arith_closure(vm, mop, (mx_obj_t[2]) { a, b });
    } else {
        mc = (mx_run_meta_call_t) {};
    }
    bool is_pure = !mc.is_call && !vm->is_hooked && mx_jit_rt_is_arith(mop) && mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == mx_run_std_arith(mop) && mx_run_is_plain_operands(vm, mop, (mx_obj_t[2]) { a, b });
    if (is_pure) {
        return (mx_jit_exit_t) { .ip = mx_jit_rt_meta_pure(vm, base, rec, mop, a, b), .base = base };
    } else if (!mc.is_call) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    }
    mx_obj_t pushed[2] = { mc.self, b };
    uint32_t npushed;
    if (mop == MX_OP_UNM || mop == MX_OP_LEN) {
        pushed[1] = mc.self;
        npushed = 2;
    } else {
        npushed = nargs;
    }
    mx_thread_t *th = vm->thread;
    mx_val_t *at = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    uint32_t boff = (uint32_t)(at - th->slots);
    uint32_t cw = boff + rb->frame;
    mx_version_t *crb = mx_run_push(vm, th, cw, mx_link_make(boff - 2, MX_LINK_LUA), rec, mc.fn, pushed, npushed);
    if (crb == NULL) {
        return (mx_jit_exit_t) { .ip = NULL, .base = at };
    } else {
        return (mx_jit_exit_t) { .ip = crb->code, .base = th->slots + cw + 2 };
    }
}

mx_jit_exit_t mx_jit_rt_tailcall_lua(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb) {
    mx_code_tailcall_lua_t *op = (void *)ip;
    mx_obj_t fn = mx_obj_of_raw(MX_KIND_CLOSURE, base[op->fn]);
    mx_ir_block_t *block = mx_obj_get_closure(fn)->block;
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    mx_resume_cache_t *cache = &op->cache;
    const mx_code_arg_t *argp = op->args;
    uint32_t total;
    if (is_spread) {
        total = n + vm->rets.len;
    } else {
        total = n;
    }
    mx_obj_t small[MX_RUN_SMALL];
    mx_obj_t *tmp;
    if (total <= MX_RUN_SMALL) {
        tmp = small;
    } else {
        tmp = mx_vm_tmp_reserve(vm, total);
    }
    for (uint32_t i = 0; i < n; i++) {
        tmp[i] = mx_run_arg(&argp[i], base);
    }
    if (is_spread) {
        memcpy(tmp + n, vm->rets.vals, sizeof(mx_obj_t) * vm->rets.len);
    }
    uint64_t key = (uint64_t)(uintptr_t)block | (uint64_t)vm->is_hooked;
    bool is_keyed = !is_spread || total == n + 1;
    if (is_spread && total == n + 1) {
        key |= ((uint64_t)tmp[n].kind + 1) << 48;
    }
    uint8_t *code;
    if (is_keyed) {
        code = mx_run_cache_find(cache, key);
    } else {
        code = NULL;
    }
    if (code == NULL) {
        code = mx_version_entry(vm, block, tmp, total)->code;
        if (is_keyed) {
            mx_run_cache_put(vm, rb->block->func->unit, cache, key, code);
        }
    }
    const mx_version_t *crb = mx_code_version(code);
    uint32_t frame = crb->frame;
    uint32_t above = frame + 2 + 2 * total + MX_RUN_SLACK;
    if ((uint32_t)(base - vm->thread->slots) + above > vm->thread->limit) {
        return (mx_jit_exit_t) { .ip = NULL, .base = base };
    } else {
        mx_val_t *at = mx_run_reserve(vm, base, above);
        at[-2].bits = mx_link_with_tail(at[-2].bits);
        at[0] = fn.val;
        uint32_t np = crb->nparams;
        for (uint32_t i = 0; i < np; i++) {
            if (i < total) {
                at[i + 1] = tmp[i].val;
            } else {
                at[i + 1].bits = 0;
            }
        }
        if (crb->is_vararg) {
            if (total > np) {
                mx_run_spill(at, frame, tmp + np, total - np);
            } else {
                mx_run_spill(at, frame, NULL, 0);
            }
        }
        return (mx_jit_exit_t) { .ip = code, .base = at };
    }
}

uint8_t *mx_jit_rt_cell(mx_t *vm, mx_val_t *base, uint8_t *ip) {
    const mx_code_cell_t *op = (const void *)ip;
    const mx_resume_t *rec = op->rec;
    mx_kind_t kind = (mx_kind_t)base[op->slot].bits;
    uint64_t key = (uint64_t)kind | mx_run_key_flags(vm, false);
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_at(vm, rec, &kind, 1, false)->code;
        mx_run_rec_put(vm, rec, key, code);
    }
    return code;
}

bool mx_jit_rt_unpack(mx_t *vm, mx_val_t *base, uint8_t *ip) {
    return mx_run_op_unpack(vm, base, (const void *)ip);
}

void mx_jit_rt_head_miss(mx_t *vm, mx_version_t *rb) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    tier->misses += 1;
    if (tier->misses >= MX_JIT_MISS_RECOMPILE && !tier->has_head_miss) {
        tier->misses = 0;
        tier->has_head_miss = true;
        mx_jit_recompile(vm, rb);
    }
}

uint8_t *mx_jit_rt_deliver_n(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_obj_t *vals, uint32_t got, bool is_resumed) {
    uint32_t want = rec->want;
    mx_kind_t kinds[MX_JIT_WANT_MAX];
    for (uint32_t i = 0; i < want; i++) {
        mx_obj_t v;
        if (i < got) {
            v = mx_obj_load(&vals[i]);
        } else {
            v = mx_obj_of_nil();
        }
        base[rec->out + i] = v.val;
        kinds[i] = v.kind;
    }
    if (rec->has_cell_out) {
        mx_run_cells_write(rec, base, kinds, want);
    }
    uint64_t shape = mx_version_kinds_key(kinds, want);
    uint64_t key = shape | mx_run_key_flags(vm, is_resumed);
    uint8_t *code;
    if (shape != 0) {
        code = mx_run_cache_find(&rec->cache, key);
    } else {
        code = NULL;
    }
    if (code == NULL) {
        code = mx_version_values(vm, rec, kinds, want, is_resumed)->code;
        if (shape != 0) {
            mx_run_rec_put(vm, rec, key, code);
        }
    }
    return code;
}

uint8_t *mx_jit_rt_deliver_at(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_obj_t v) {
    bool is_true = mx_obj_is_truthy(v);
    uint64_t key;
    if (rec->kind == MX_RESUME_BRANCH) {
        key = ((uint64_t)is_true + 1) | mx_run_key_flags(vm, true);
    } else {
        base[rec->out] = v.val;
        if (rec->has_cell_out) {
            mx_run_cells_write(rec, base, &v.kind, 1);
        }
        key = (uint64_t)v.kind | mx_run_key_flags(vm, true);
    }
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL && rec->kind == MX_RESUME_BRANCH) {
        code = mx_version_branch(vm, rec, is_true, true)->code;
        mx_run_rec_put(vm, rec, key, code);
    } else if (code == NULL) {
        code = mx_version_at(vm, rec, &v.kind, 1, true)->code;
        mx_run_rec_put(vm, rec, key, code);
    }
    return code;
}

uint8_t *mx_jit_rt_value(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_kind_t kind, mx_val_t val, mx_version_t *first) {
    if (rec->has_cell_out) {
        mx_run_cells_write(rec, base, &kind, 1);
    }
    uint64_t key = mx_run_key1(vm, kind, false);
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(vm, rec, &kind, 1, false)->code;
        mx_run_rec_put(vm, rec, key, code);
    }
    base[rec->out] = val;
    mx_jit_rt_miss(vm, first);
    return code;
}

uint8_t *mx_jit_rt_found(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_run_found_t *got, mx_version_t *first) {
    if (got->is_found) {
        return mx_jit_rt_value(vm, base, rec, got->value.kind, got->value.val, first);
    } else {
        return NULL;
    }
}

void mx_jit_rt_miss(mx_t *vm, mx_version_t *first) {
    mx_version_tier_t *tier = mx_version_tier(first);
    if (tier->recompiles < MX_JIT_RECOMPILE_MAX) {
        tier->misses += 1;
        if (tier->misses >= MX_JIT_MISS_RECOMPILE << tier->recompiles) {
            tier->misses = 0;
            mx_jit_recompile(vm, first);
        }
    }
}

uint8_t *mx_jit_rt_field(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_obj_table_t *tbl, mx_obj_t key, const mx_table_slot_t *own, mx_version_t *first) {
    if (!mx_obj_is_nil(own->value) || tbl->meta == NULL) {
        return mx_jit_rt_value(vm, base, rec, own->value.kind, own->value.val, first);
    } else {
        mx_run_found_t got = mx_run_get(vm, mx_obj_of_table(tbl), key);
        return mx_jit_rt_found(vm, base, rec, &got, first);
    }
}

uint8_t *mx_jit_rt_get_sk(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first) {
    mx_code_get_sk_t *op = (void *)ip;
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t key = mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key });
    mx_table_slot_t got = mx_table_get_string_slot(tbl, key);
    if (got.slot >= 0 && op->slot != (uint32_t)got.slot) {
        mx_code_slot_note(op, (uint32_t)got.slot);
    }
    return mx_jit_rt_field(vm, base, op->rec, tbl, key, &got, first);
}

uint8_t *mx_jit_rt_get_ir(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first) {
    mx_code_get_ir_t *op = (void *)ip;
    mx_run_found_t got = mx_run_get(vm, mx_obj_of_table(mx_ref_obj(base[op->t].ref)), mx_obj_of_int(base[op->k].i64));
    uint8_t *code = mx_jit_rt_found(vm, base, op->rec, &got, first);
    if (code != NULL && !op->rec->has_cell_out) {
        op->hot = (mx_code_hot_t) { .code = code, .kind = got.value.kind, .alt_kind = MX_KIND_MIXED };
    }
    return code;
}

uint8_t *mx_jit_rt_get_ik(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first) {
    const mx_code_get_ik_t *op = (const void *)ip;
    mx_run_found_t got = mx_run_get(vm, mx_obj_of_table(mx_ref_obj(base[op->t].ref)), mx_obj_of_int(op->k));
    return mx_jit_rt_found(vm, base, op->rec, &got, first);
}

uint8_t *mx_jit_rt_get_var(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first) {
    const mx_code_get_t *op = (const void *)ip;
    mx_obj_t t = mx_run_arg(&op->t, base);
    mx_obj_t k = mx_run_arg(&op->k, base);
    if (t.kind == vm->kinds.table && k.kind == MX_KIND_STRING) {
        mx_obj_table_t *tbl = mx_obj_get_table(t);
        mx_table_slot_t own = mx_table_get_string_slot(tbl, k);
        return mx_jit_rt_field(vm, base, op->rec, tbl, k, &own, first);
    } else {
        mx_run_found_t got = mx_run_get(vm, t, k);
        return mx_jit_rt_found(vm, base, op->rec, &got, first);
    }
}

uint8_t *mx_jit_rt_get_method(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first) {
    const mx_code_method_get_t *op = (const void *)ip;
    mx_run_found_t got = mx_run_get(vm, mx_obj_of_raw(op->kind, base[op->t]), mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key }));
    return mx_jit_rt_found(vm, base, op->rec, &got, first);
}

uint8_t *mx_jit_rt_get_upval(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first) {
    const mx_code_upval_get_t *op = (const void *)ip;
    mx_obj_closure_t *cl = mx_ref_obj(base[0].ref);
    mx_obj_t v = mx_upval_get(cl->upvals[op->index]);
    if (op->seen != NULL) {
        mx_ir_note_seen(op->seen, v.kind);
    }
    return mx_jit_rt_value(vm, base, op->rec, v.kind, v.val, first);
}

void mx_jit_rt_table_new(mx_t *vm, mx_val_t *base, uint8_t *ip) {
    mx_run_op_table_new(vm, base, (const void *)ip);
}

bool mx_jit_rt_concat(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_hop_t hop) {
    if (hop == MX_HOP_CONCAT) {
        return mx_run_op_concat(vm, base, (const void *)ip);
    } else {
        return mx_run_op_concat_int(vm, base, (const void *)ip, hop == MX_HOP_CONCAT_IS);
    }
}

void mx_jit_rt_closure(mx_t *vm, mx_val_t *base, uint8_t *ip) {
    mx_run_op_closure(vm, base, (const void *)ip);
}

void mx_jit_rt_note_seen(mx_kind_t *seen, mx_kind_t kind) {
    mx_ir_note_seen(seen, kind);
}

bool mx_jit_rt_eq_str(mx_t *vm, mx_str_t *x, mx_str_t *y) {
    const mx_str_t *fx = mx_str_flat(x);
    const mx_str_t *fy = mx_str_flat(y);
    return fx->len == fy->len && memcmp(fx->buf, fy->buf, fx->len) == 0;
}

uint8_t *mx_jit_rt_link(mx_t *vm, mx_code_edge_t *edge, uint32_t site, uint32_t info, mx_version_t *rb, mx_version_t *first) {
    uint8_t *code = edge->code;
    if (code == NULL) {
        code = mx_version_edge(vm, rb->out, rb->nout, edge->block)->code;
        edge->code = code;
    }
    mx_version_t *target = mx_code_version(code);
    uint8_t *to = mx_code_entry(code)->entry;
    if (to != vm->jit.back) {
        if ((info & 1) == 0 && target->block->id > rb->block->id) {
            mx_x64_patch(vm->jit.mem + site, to + vm->jit.poll_len);
        } else {
            mx_x64_patch(vm->jit.mem + site, to);
        }
        mx_version_tier_t *tier = mx_version_tier(first);
        bool is_ahead = target->block->func == first->block->func && target->block->id > first->block->id;
        bool is_side = (info & MX_JIT_EDGE_SIDE) != 0 && tier->is_loop;
        bool is_closing = is_ahead && mx_jit_reaches(target->block, first->block, 10);
        if ((is_side || is_closing) && tier->recompiles < MX_JIT_RECOMPILE_MAX / 2) {
            tier->links += 1;
            if (tier->links >> tier->recompiles != 0) {
                tier->links = 0;
                tier->is_wide = true;
                mx_jit_recompile(vm, first);
            }
        }
    }
    return code;
}

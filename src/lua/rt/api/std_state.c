
#include "std.h"
#include "../lua.h"
#include "../meta.h"
#include "../prim.h"
#include "../../../run/run.h"
#include "../../../value/error.h"
#include "../../../value/obj.h"

mx_std_state_t *mx_std_state_of(mx_t *vm, mx_thread_t *th) {
    if (th->api == NULL) {
        th->api = mx_mem_calloc(sizeof(mx_std_api_t));
        if (vm->main->api != NULL) {
            th->api->extra = vm->main->api->extra;
        }
        if (th->status == MX_THREAD_FRESH) {
            mx_thread_reserve(vm, th, 2 + MX_RUN_SLACK);
            *mx_thread_objs(th, 0) = th->entry_fn;
            th->top = 2;
            th->status = MX_THREAD_DEAD;
        }
        mx_std_state_rest(vm, th);
    }
    return &th->api->state;
}

void mx_std_state_rest(mx_t *vm, mx_thread_t *th) {
    uint32_t base;
    if (th->frame == MX_THREAD_NONE) {
        base = 0;
    } else if (mx_link_is_c(mx_link_tag(th->slots[th->frame].bits))) {
        base = th->frame + 4;
    } else {
        base = th->top;
    }
    th->api->state = (mx_std_state_t) {
        .vm = vm,
        .th = th,
        .base = base,
        .top = (int32_t)((th->top - base) / 2),
        .error = mx_obj_of_nil(),
    };
}

void mx_std_api_free(mx_thread_t *th) {
    if (th->api != NULL) {
        mx_mem_free(th->api->conts.ptr);
        mx_mem_free(th->api);
        th->api = NULL;
    }
}

void mx_std_cont_drop(mx_thread_t *th, uint32_t from) {
    mx_std_conts_t *conts = &th->api->conts;
    while (conts->len != 0 && conts->ptr[conts->len - 1].at >= from) {
        conts->len -= 1;
    }
}

void mx_std_cont_push(mx_thread_t *th, mx_std_cont_t cont) {
    mx_std_conts_t *conts = &th->api->conts;
    mx_std_cont_drop(th, cont.at);
    if (conts->len == conts->cap) {
        conts->cap = conts->cap * 2 + 4;
        conts->ptr = mx_mem_realloc(conts->ptr, sizeof(mx_std_cont_t) * conts->cap);
    }
    conts->ptr[conts->len] = cont;
    conts->len += 1;
}

bool mx_std_has_cont(mx_thread_t *th, uint32_t cw) {
    mx_std_cont_drop(th, cw + 1);
    const mx_std_conts_t *conts = &th->api->conts;
    return conts->len != 0 && conts->ptr[conts->len - 1].at == cw;
}

void mx_std_cont_rekeep(mx_thread_t *th, uint32_t kept) {
    if (mx_std_has_cont(th, th->frame)) {
        th->api->conts.ptr[th->api->conts.len - 1].kept = kept;
    }
}

uint32_t mx_std_cont_resume(mx_t *vm, mx_thread_t *th, uint32_t cw, const mx_obj_t *vals, uint32_t n, mx_std_status_t status) {
    mx_std_cont_drop(th, cw + 1);
    mx_std_conts_t *conts = &th->api->conts;
    conts->len -= 1;
    mx_std_cont_t cont = conts->ptr[conts->len];
    uint32_t want;
    if (status == MX_STD_YIELD && cont.nresults != MX_STD_MULTRET) {
        want = (uint32_t)cont.nresults;
    } else {
        want = n;
    }
    uint32_t q = cw + 4 + 2 * cont.kept;
    mx_thread_reserve(vm, th, q + 2 * want + MX_RUN_SLACK);
    mx_obj_t *out = mx_thread_objs(th, q);
    for (uint32_t i = 0; i < want; i++) {
        if (i < n) {
            out[i] = vals[i];
        } else {
            out[i] = mx_obj_of_nil();
        }
    }
    vm->pending.cont = (mx_pending_cont_t) { .k = cont.k, .ctx = cont.ctx, .status = status };
    vm->pending.is_cont = true;
    return cont.kept + want;
}

mx_std_status_t mx_std_status_of(mx_obj_t err) {
    if (!mx_obj_is_error(err)) {
        return MX_STD_OK;
    } else if (mx_obj_get_error(err)->is_in_handler) {
        return MX_STD_ERR_HANDLER;
    } else if (mx_obj_get_error(err)->is_memory) {
        return MX_STD_ERR_MEMORY;
    } else {
        return MX_STD_ERR_RUNTIME;
    }
}

mx_std_status_t mx_std_thread_status(const mx_thread_t *th) {
    if (th->status == MX_THREAD_SUSPENDED) {
        return MX_STD_YIELD;
    } else if (th->is_failed) {
        return mx_std_status_of(th->failure);
    } else {
        return MX_STD_OK;
    }
}

bool mx_std_can_arm(const mx_thread_t *th) {
    return th->status == MX_THREAD_DEAD && !th->is_failed && th->api != NULL && th->api->state.top > 0;
}

void mx_std_arm(mx_t *vm, mx_thread_t *th, uint32_t nargs) {
    mx_std_state_t *ls = &th->api->state;
    uint32_t at = 2 * ((uint32_t)ls->top - nargs - 1);
    mx_obj_t fn = *mx_thread_objs(th, at);
    if (mx_prim_is_direct(vm, fn)) {
        th->entry_fn = fn;
    } else {
        th->entry_fn = mx_std_cfn_new(vm, mx_ffi_std_entry, 1, &fn);
    }
    th->status = MX_THREAD_FRESH;
    th->floor = at;
    th->top = at;
}

void mx_ffi_std_entry(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_thread_t *th = vm->thread;
    mx_obj_cfn_t *cfn = (mx_obj_cfn_t *)mx_ref_obj(mx_thread_objs(th, th->frame + 2)->val.ref);
    mx_obj_t *out = mx_call_results(vm, (uint32_t)nargs + 1);
    memmove(out + 1, out, sizeof(mx_obj_t) * nargs);
    out[0] = cfn->values[0];
    mx_meta_op_call(vm, nargs + 1, out);
}

bool mx_std_has_tbc(const mx_std_state_t *ls, uint32_t from) {
    const mx_tbcs_t *tbcs = &ls->vm->tbcs;
    for (uint32_t i = 0; i < tbcs->len; i++) {
        if (tbcs->ptr[i].thread == ls->th && tbcs->ptr[i].at >= from) {
            return true;
        }
    }
    return false;
}

void mx_std_tbc_close(mx_std_state_t *ls, uint32_t from) {
    mx_t *vm = ls->vm;
    mx_std_sync(ls);
    mx_obj_t before;
    if (vm->std_error.is_set) {
        before = vm->std_error.value;
    } else {
        before = mx_obj_of_nil();
    }
    vm->std_error = (mx_std_error_t) { .value = mx_obj_of_nil() };
    mx_obj_t after = mx_prim_tbc_unwind(vm, ls->th, from, before);
    if (mx_obj_is_error(after)) {
        ls->error = after;
        mx_std_raise(ls);
    }
}

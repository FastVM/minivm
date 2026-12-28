
#include "run.h"
#include "../lua/rt/prim.h"
#include "../value/error.h"
#include "../value/obj.h"

mx_obj_t *mx_call_args(mx_t *vm) {
    mx_thread_t *th = vm->thread;
    return mx_thread_objs(th, th->frame + 4);
}

mx_obj_t *mx_call_results(mx_t *vm, uint32_t n) {
    mx_thread_t *th = vm->thread;
    uint32_t end = th->frame + 4 + 2 * n;
    if (end + MX_RUN_SLACK > MX_THREAD_MAX_WORDS) {
        return NULL;
    } else {
        mx_thread_reserve(vm, th, end + MX_RUN_SLACK);
        if (th->top < end) {
            th->top = end;
        }
        return mx_thread_objs(th, th->frame + 4);
    }
}

void mx_call_pend(mx_t *vm, mx_run_pending_kind_t kind, mx_obj_t fn, mx_obj_t extra, mx_thread_t *thread, uint32_t nargs, const mx_obj_t *args) {
    mx_obj_t *out;
    if (nargs <= vm->pending.cap) {
        out = vm->pending.args;
    } else {
        out = mx_vm_pending_args(vm, nargs);
    }
    for (uint32_t i = 0; i < nargs; i++) {
        out[i] = mx_obj_load(&args[i]);
    }
    vm->pending.call = (mx_run_pending_t) {
        .fn = fn,
        .extra = extra,
        .thread = thread,
        .nargs = nargs,
        .kind = kind,
    };
    vm->pending.is_set = true;
}

mx_obj_t mx_call_meta(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args) {
    if (vm->pending.is_ok && mx_prim_is_direct(vm, fn)) {
        mx_call_pend(vm, MX_RUN_PENDING_KIND_CALL, fn, mx_obj_of_nil(), NULL, nargs, args);
        return mx_obj_of_nil();
    } else {
        return mx_call(vm, fn, nargs, args);
    }
}

mx_obj_t mx_call(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args) {
    return mx_pcall(vm, fn, nargs, args, mx_obj_of_nil());
}

mx_obj_t mx_pcall(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args, mx_obj_t handler) {
    if (vm->call_depth >= MX_RUN_C_DEPTH) {
        return mx_error_raw(vm, "C stack overflow");
    } else {
        mx_thread_t *th = vm->thread;
        uint32_t saved_top = th->top;
        uint32_t saved_frame = th->frame;
        uint64_t saved_token = vm->token_cur;
        bool saved_ok = vm->pending.is_ok;
        uint32_t saved_no_gc = vm->no_gc;
        vm->call_depth += 1;
        vm->pending.is_ok = false;
        uint32_t at = th->top;
        mx_obj_t out;
        if (mx_obj_is_closure(fn)) {
            mx_version_t *rb = mx_run_push(vm, th, at + 2, mx_link_make(th->frame, MX_LINK_ENTRY), NULL, fn, args, nargs);
            if (rb == NULL) {
                out = mx_run_overflow(vm);
            } else {
                *mx_thread_objs(th, at) = handler;
                vm->no_gc = 0;
                mx_run_result_t res = mx_run_body(vm, &(mx_run_entry_t) { .start = MX_RUN_START_CALL, .rb = rb, .base = at + 4 });
                if (res.status == MX_RUN_ERROR) {
                    out = res.error;
                } else if (vm->rets.len > 0) {
                    out = vm->rets.vals[0];
                } else {
                    out = mx_obj_of_nil();
                }
            }
        } else {
            uintptr_t lo = (uintptr_t)th->slots;
            bool is_inside = th->slots != NULL && (uintptr_t)args >= lo && (uintptr_t)args < lo + sizeof(mx_val_t) * th->cap;
            mx_thread_reserve(vm, th, at + 6 + 2 * nargs + MX_RUN_SLACK);
            const mx_obj_t *src;
            if (is_inside) {
                src = (const mx_obj_t *)((uintptr_t)th->slots + ((uintptr_t)args - lo));
            } else {
                src = args;
            }
            mx_ffi_t *ffi;
            uint32_t n;
            mx_obj_t *dst = mx_thread_objs(th, at + 4);
            if (fn.kind == MX_KIND_FFI) {
                ffi = mx_obj_get_ffi(fn);
                n = nargs;
                memmove(dst, src, sizeof(mx_obj_t) * nargs);
            } else if (fn.kind == vm->kinds.cfn) {
                ffi = ((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->fn;
                n = nargs;
                memmove(dst, src, sizeof(mx_obj_t) * nargs);
            } else {
                ffi = mx_obj_get_ffi(vm->kinds.ptr[fn.kind].ops[MX_OP_CALL]);
                n = nargs + 1;
                memmove(dst + 1, src, sizeof(mx_obj_t) * nargs);
                dst[0] = fn;
            }
            th->slots[at].bits = mx_link_make(th->frame, MX_LINK_C);
            th->slots[at + 1].bits = 0;
            *mx_thread_objs(th, at + 2) = fn;
            th->frame = at;
            th->top = at + 4 + 2 * n;
            vm->rets.len = 1;
            vm->rets.vals[0] = mx_obj_of_nil();
            vm->no_gc += 1;
            ffi(vm, n, mx_thread_objs(th, at + 4));
            vm->no_gc -= 1;
            mx_obj_t *res = mx_thread_objs(th, at + 4);
            if (mx_obj_is_error(res[0])) {
                mx_error_t *e = mx_obj_get_error(res[0]);
                if (e->is_raw) {
                    mx_error_locate(vm, e, NULL);
                }
                if (!mx_obj_is_nil(handler) && !e->is_handled) {
                    out = mx_run_msgh(vm, handler, res[0]);
                } else {
                    out = res[0];
                }
            } else {
                mx_vm_rets_set(vm, res, vm->rets.len);
                if (vm->rets.len > 0) {
                    out = vm->rets.vals[0];
                } else {
                    out = mx_obj_of_nil();
                }
            }
        }
        vm->thread->top = saved_top;
        vm->thread->frame = saved_frame;
        vm->token_cur = saved_token;
        vm->no_gc = saved_no_gc;
        vm->pending.is_ok = saved_ok;
        vm->call_depth -= 1;
        return out;
    }
}

mx_run_result_t mx_call_nested(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args, mx_obj_t handler, mx_link_tag_t tag) {
    mx_thread_t *th = vm->thread;
    uint32_t at = th->top;
    if (vm->call_depth >= MX_RUN_C_DEPTH) {
        return (mx_run_result_t) { .error = mx_error_raw(vm, "C stack overflow"), .status = MX_RUN_ERROR };
    }
    mx_version_t *rb = mx_run_push(vm, th, at + 2, mx_link_make(th->frame, MX_LINK_ENTRY), NULL, fn, args, nargs);
    if (rb == NULL) {
        return (mx_run_result_t) { .error = mx_run_overflow(vm), .status = MX_RUN_ERROR };
    } else {
        uint32_t saved_frame = th->frame;
        uint64_t saved_token = vm->token_cur;
        uint64_t saved_thread_token = th->token;
        bool saved_ok = vm->pending.is_ok;
        bool saved_c_resumed = th->is_c_resumed;
        uint32_t saved_no_gc = vm->no_gc;
        mx_thread_t *resumer = th->resumer;
        *mx_thread_objs(th, at) = handler;
        vm->call_depth += 1;
        vm->pending.is_ok = false;
        vm->no_gc = 0;
        th->is_c_resumed = true;
        mx_run_result_t res = mx_run_body(vm, &(mx_run_entry_t) { .start = MX_RUN_START_CALL, .rb = rb, .base = at + 4, .is_nested = true });
        th->is_c_resumed = saved_c_resumed;
        th->resumer = resumer;
        th->token = saved_thread_token;
        if (res.status == MX_RUN_YIELD) {
            th->slots[at + 2].bits = mx_link_make(saved_frame, tag);
            if (tag == MX_LINK_K_PROTECT) {
                th->protects += 1;
            }
        } else {
            th->top = at;
            th->frame = saved_frame;
        }
        vm->token_cur = saved_token;
        vm->no_gc = saved_no_gc;
        vm->pending.is_ok = saved_ok;
        vm->call_depth -= 1;
        return res;
    }
}

mx_run_result_t mx_resume(mx_t *vm, mx_thread_t *co, uint32_t nargs, const mx_obj_t *args) {
    if (vm->call_depth >= MX_RUN_C_DEPTH) {
        return (mx_run_result_t) { .error = mx_error_raw(vm, "C stack overflow"), .status = MX_RUN_ERROR };
    } else {
        mx_thread_t *th = vm->thread;
        uint64_t saved_token = vm->token_cur;
        bool saved_ok = vm->pending.is_ok;
        uint32_t saved_no_gc = vm->no_gc;
        vm->call_depth += 1;
        vm->pending.is_ok = false;
        vm->no_gc = 0;
        co->nest = th->nest + th->protects + 1;
        mx_obj_t *copy = mx_mem_alloc(sizeof(mx_obj_t) * (nargs + 1));
        for (uint32_t i = 0; i < nargs; i++) {
            copy[i] = args[i];
        }
        mx_run_result_t res = mx_run_body(vm, &(mx_run_entry_t) { .start = MX_RUN_START_RESUME, .thread = co, .args = copy, .nargs = nargs });
        mx_mem_free(copy);
        co->resumer = NULL;
        vm->thread = th;
        th->status = MX_THREAD_RUNNING;
        vm->token_cur = saved_token;
        vm->no_gc = saved_no_gc;
        vm->pending.is_ok = saved_ok;
        vm->call_depth -= 1;
        return res;
    }
}

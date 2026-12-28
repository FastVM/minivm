
#include "thread.h"
#include "run.h"
#include "../lua/rt/api/std.h"
#include "../lua/rt/lua.h"
#include "../vm/gc.h"

mx_thread_t *mx_thread_new(mx_t *vm, mx_obj_t entry_fn) {
    mx_thread_t *th = mx_gc_alloc(vm, sizeof(mx_thread_t));
    *th = (mx_thread_t) {
        .head = (mx_obj_head_t) { .kind = vm->kinds.thread },
        .status = MX_THREAD_FRESH,
        .shape = MX_THREAD_SHAPE_STATUS,
        .frame = MX_THREAD_NONE,
        .limit = MX_THREAD_MAX_WORDS - MX_RUN_ERROR_ROOM,
        .entry_fn = entry_fn,
        .failure = mx_obj_of_nil(),
    };
    mx_gc_note_final(vm, &th->head);
    mx_gc_note_thread(vm, th);
    if (vm->is_hooked) {
        mx_std_debug_hook_inherit(vm, th);
    }
    return th;
}

bool mx_thread_grow(mx_t *vm, mx_thread_t *th, uint32_t need) {
    if (need > MX_THREAD_MAX_WORDS) {
        return false;
    } else {
        uint64_t want;
        if ((uint64_t)th->cap * 2 < MX_THREAD_MIN_WORDS) {
            want = MX_THREAD_MIN_WORDS;
        } else {
            want = (uint64_t)th->cap * 2;
        }
        while (want < need) {
            want *= 2;
        }
        uint64_t cap;
        if (want > MX_THREAD_MAX_WORDS) {
            cap = MX_THREAD_MAX_WORDS;
        } else {
            cap = want;
        }
        if (th->slots == NULL && cap == MX_THREAD_MIN_WORDS && vm->stack_pool.free != NULL) {
            th->slots = vm->stack_pool.free;
            vm->stack_pool.free = (mx_val_t *)(uintptr_t)th->slots[0].bits;
            vm->stack_pool.len -= 1;
        } else {
            mx_val_t *old = th->slots;
            th->slots = mx_mem_realloc(th->slots, sizeof(mx_val_t) * cap);
            for (mx_obj_upval_t *uv = th->open; uv != NULL; uv = uv->next) {
                uv->kind_ptr = th->slots + (uv->kind_ptr - old);
                uv->val_ptr = &th->slots[uv->at];
            }
        }
        memset(th->slots + th->cap, 0, sizeof(mx_val_t) * (cap - th->cap));
        mx_gc_note_bytes(vm, sizeof(mx_val_t) * (cap - th->cap));
        th->cap = (uint32_t)cap;
        mx_thread_rebound(th);
        return true;
    }
}

void mx_thread_hook_free(mx_t *vm, mx_thread_t *th) {
    if (th->hook != NULL && th->hook->mask != 0) {
        vm->nhooks -= 1;
        vm->is_hooked = vm->nhooks != 0;
    }
    mx_mem_free(th->hook);
    th->hook = NULL;
}

void mx_thread_finalize(mx_t *vm, mx_thread_t *th) {
    mx_std_api_free(th);
    mx_mem_free(th->kept.ptr);
    th->kept = (mx_thread_kept_t) {};
    mx_thread_hook_free(vm, th);
    if (th->cap == MX_THREAD_MIN_WORDS && vm->stack_pool.len < MX_STACK_POOL_MAX) {
        th->slots[0].bits = (uint64_t)(uintptr_t)vm->stack_pool.free;
        vm->stack_pool.free = th->slots;
        vm->stack_pool.len += 1;
    } else {
        mx_mem_free(th->slots);
    }
    th->slots = NULL;
    th->cap = 0;
    th->top = 0;
    mx_thread_rebound(th);
}

mx_obj_upval_t *mx_thread_upval_find(mx_t *vm, mx_thread_t *th, uint32_t at, uint32_t kind_at) {
    mx_obj_upval_t **link = &th->open;
    while (*link != NULL && (*link)->at > at) {
        link = &(*link)->next;
    }
    if (*link != NULL && (*link)->at == at) {
        return *link;
    } else {
        mx_obj_upval_t *uv = mx_gc_alloc(vm, sizeof(mx_obj_upval_t));
        *uv = (mx_obj_upval_t) {
            .head = (mx_obj_head_t) { .kind = vm->kinds.upval },
            .at = at,
            .thread = th,
            .next = *link,
            .val_ptr = &th->slots[at],
            .kind_ptr = &th->slots[kind_at],
        };
        *link = uv;
        return uv;
    }
}

void mx_thread_close_upvals(mx_t *vm, mx_thread_t *th, uint32_t from) {
    while (th->open != NULL && th->open->at >= from) {
        mx_obj_upval_t *uv = th->open;
        th->open = uv->next;
        mx_obj_t v = mx_upval_get(uv);
        mx_gc_write_barrier(vm, uv, v);
        mx_obj_upval_close(uv, v);
    }
}

mx_thread_varargs_t mx_thread_varargs_at(const mx_thread_t *th, uint32_t at) {
    mx_obj_t *tail = &th->kept.ptr[at];
    uint32_t n = (uint32_t)(tail->val.bits >> 32);
    return (mx_thread_varargs_t) { .vals = tail - n, .n = n };
}

uint32_t mx_thread_varargs_keep(mx_thread_t *th, uint32_t frame, const mx_obj_t *vals, uint32_t n) {
    while (th->kept.len != 0 && (uint32_t)th->kept.ptr[th->kept.len - 1].val.bits >= frame) {
        th->kept.len -= mx_thread_varargs_at(th, th->kept.len - 1).n + 1;
    }
    if (th->kept.cap - th->kept.len < n + 1) {
        th->kept.cap = (th->kept.len + n + 1) * 2;
        th->kept.ptr = mx_mem_realloc(th->kept.ptr, sizeof(mx_obj_t) * th->kept.cap);
    }
    mx_obj_copy(th->kept.ptr + th->kept.len, vals, n);
    uint32_t at = th->kept.len + n;
    th->kept.ptr[at] = mx_obj_of_raw(MX_KIND_NIL, (mx_val_t) { .bits = ((uint64_t)n << 32) | frame });
    th->kept.len = at + 1;
    return at;
}

mx_obj_t mx_thread_varargs_get(const mx_thread_t *th, uint32_t at, mx_obj_t key) {
    mx_thread_varargs_t got = mx_thread_varargs_at(th, at);
    mx_obj_int_t index = (mx_obj_int_t) {};
    if (mx_obj_is_number(key)) {
        index = mx_obj_to_int(key);
    }
    if (index.is_int && (uint64_t)index.value - 1 < got.n) {
        return got.vals[index.value - 1];
    } else if (mx_obj_is_string(key) && mx_obj_get_string(key)->len == 1 && mx_obj_get_string(key)->buf[0] == 'n') {
        return mx_obj_of_int(got.n);
    } else {
        return mx_obj_of_nil();
    }
}

void mx_thread_pool_free(mx_t *vm) {
    mx_val_t *stack = vm->stack_pool.free;
    while (stack != NULL) {
        mx_val_t *next = (mx_val_t *)(uintptr_t)stack[0].bits;
        mx_mem_free(stack);
        stack = next;
    }
    vm->stack_pool = (mx_stack_pool_t) {};
}

void mx_upval_set(mx_t *vm, mx_obj_upval_t *uv, mx_obj_t v) {
    if (uv->thread == NULL) {
        mx_gc_write_barrier(vm, uv, v);
    }
    uv->kind_ptr->bits = v.kind;
    *uv->val_ptr = v.val;
}

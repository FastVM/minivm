
#pragma once

#if !defined(MX_HEADER_RUN_OP)
#define MX_HEADER_RUN_OP

#include "run.h"
#include "../ir/ir.h"
#include "../value/string.h"
#include "../value/table.h"
#include "../vm/gc.h"

#define MX_RUN_OP static inline __attribute__((always_inline))

MX_RUN_OP uint32_t mx_run_op_closure(mx_t *vm, mx_val_t *base, const mx_code_closure_t *op) {
    mx_ir_block_t *child = op->child;
    mx_ir_func_t *func = child->func;
    uint32_t kslot = op->kslot;
    uint32_t n = func->nupvals;
    mx_thread_t *th = vm->thread;
    uint32_t boff = (uint32_t)(base - th->slots);
    mx_obj_closure_t *parent = mx_ref_obj(base[0].ref);
    mx_obj_closure_t *cl = mx_obj_closure_alloc(vm, child, n);
    for (uint32_t i = 0; i < n; i++) {
        const mx_ir_upval_t *up = &func->upvals[i];
        if (up->is_local) {
            if (op->kinds[i] != MX_KIND_SLOT) {
                base[kslot + up->index].bits = op->kinds[i];
            }
            cl->upvals[i] = mx_thread_upval_find(vm, th, boff + up->index, boff + kslot + up->index);
        } else {
            cl->upvals[i] = parent->upvals[up->index];
        }
        mx_ir_func_note_upval(func, i, mx_upval_get(cl->upvals[i]).kind);
    }
    base[op->out] = mx_val_ref(mx_ref_pin(cl));
    return n;
}

MX_RUN_OP void mx_run_op_table_init(mx_t *vm, mx_val_t *base, const mx_code_table_init_t *op) {
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t k = mx_run_arg(&op->k, base);
    mx_obj_t v = mx_run_arg(&op->v, base);
    uint64_t at = (uint64_t)k.val.i64 - 1;
    if (k.kind == MX_KIND_INT && v.kind != MX_KIND_NIL && at == (uint64_t)tbl->array_len && at < (uint64_t)tbl->array_cap && !tbl->has_int_hash) {
        mx_gc_write_barrier_slot(vm, tbl, v);
        mx_table_array_append(vm, tbl, v);
        if (tbl->len == (uint32_t)at) {
            tbl->len = tbl->array_len;
        }
    } else {
        mx_run_set_raw(vm, tbl, k, v, NULL);
    }
}

MX_RUN_OP void mx_run_op_table_init_ik(mx_t *vm, mx_val_t *base, const mx_code_table_init_ik_t *op) {
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t v = mx_run_arg(&op->v, base);
    uint64_t at = (uint64_t)op->k - 1;
    if (v.kind != MX_KIND_NIL && at == (uint64_t)tbl->array_len && at < (uint64_t)tbl->array_cap && !tbl->has_int_hash) {
        mx_table_array_append(vm, tbl, v);
        if (tbl->len == (uint32_t)at) {
            tbl->len = tbl->array_len;
        }
    } else {
        mx_run_set_raw(vm, tbl, mx_obj_of_int(op->k), v, NULL);
    }
}

MX_RUN_OP void mx_run_op_table_init_sk(mx_t *vm, mx_val_t *base, mx_code_table_init_sk_t *op) {
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t v = mx_run_arg(&op->v, base);
    size_t at = op->slot;
    bool is_fast = false;
    if (v.kind != MX_KIND_NIL && tbl->entries != NULL && at < mx_table_hash_cap(tbl)) {
        mx_table_entry_t *e = &tbl->entries[at];
        size_t cap = mx_table_hash_cap(tbl);
        uint32_t hash = ((mx_str_t *)(uintptr_t)op->key)->hash;
        bool is_room = (tbl->used + 1) * MX_TABLE_LOAD_DEN <= cap * MX_TABLE_LOAD_NUM || cap <= MX_TABLE_HASH_MIN_CAP;
        is_fast = e->key_kind == MX_KIND_NIL && hash != 0 && (hash & (cap - 1)) == at && is_room;
        if (is_fast) {
            mx_gc_write_barrier(vm, tbl, v);
            tbl->used += 1;
            mx_table_entry_set_key(e, mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key }), hash);
            mx_table_entry_set_val(e, v);
        }
    }
    if (!is_fast) {
        uint32_t slot = op->slot;
        mx_run_set_raw(vm, tbl, mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key }), v, &slot);
        op->slot = slot;
    }
}

MX_RUN_OP bool mx_run_op_unpack(mx_t *vm, mx_val_t *base, const mx_code_unpack_t *op) {
    mx_obj_table_t *pack = mx_ref_obj(base[op->pack].ref);
    uint32_t n;
    if (op->has_n) {
        mx_obj_t count = mx_table_get(pack, vm->char_strs[(uint8_t)'n']);
        if (!mx_obj_is_int(count) || (uint64_t)mx_obj_get_int(count) > INT32_MAX / 2) {
            return false;
        }
        n = (uint32_t)mx_obj_get_int(count);
    } else {
        n = pack->array_len;
    }
    mx_obj_t *out = mx_vm_rets_reserve(vm, n);
    if (n <= pack->array_len && mx_table_is_mixed(pack)) {
        memcpy(out, mx_table_objs(pack), sizeof(mx_obj_t) * n);
    } else {
        for (uint32_t i = 0; i < n; i++) {
            if (i < pack->array_len) {
                out[i] = mx_table_at(pack, i);
            } else {
                out[i] = mx_table_get(pack, mx_obj_of_int((int64_t)i + 1));
            }
        }
    }
    vm->rets.len = n;
    return true;
}

MX_RUN_OP void mx_run_op_table_new(mx_t *vm, mx_val_t *base, const mx_code_table_new_t *op) {
    uint32_t hint = op->hint;
    base[op->out] = mx_val_ref(mx_ref_pin(mx_table_new_sized(vm, hint & MX_IR_TABLE_HINT_MASK, hint >> MX_IR_TABLE_HINT_BITS)));
}

MX_RUN_OP void mx_run_op_concat(mx_t *vm, mx_val_t *base, const mx_code_rrr_t *op) {
    mx_str_t *a = mx_ref_obj(base[op->a].ref);
    mx_str_t *b = mx_ref_obj(base[op->b].ref);
    base[op->out] = mx_val_ref(mx_ref_pin(mx_str_new_rope_gc(vm, a, b)));
}

MX_RUN_OP void mx_run_op_concat_si(mx_t *vm, mx_val_t *base, const mx_code_rrr_t *op) {
    mx_str_t *a = mx_ref_obj(base[op->a].ref);
    base[op->out] = mx_val_ref(mx_ref_pin(mx_str_concat_int(vm, a, base[op->b].i64, false)));
}

MX_RUN_OP void mx_run_op_concat_is(mx_t *vm, mx_val_t *base, const mx_code_rrr_t *op) {
    mx_str_t *b = mx_ref_obj(base[op->b].ref);
    base[op->out] = mx_val_ref(mx_ref_pin(mx_str_concat_int(vm, b, base[op->a].i64, true)));
}

MX_RUN_OP void mx_run_op_tostr_i64(mx_t *vm, mx_val_t *base, const mx_code_rr_t *op) {
    base[op->out] = mx_val_ref(mx_ref_pin(mx_str_of_int(vm, base[op->a].i64)));
}

MX_RUN_OP void mx_run_op_tostr_f64(mx_t *vm, mx_val_t *base, const mx_code_rr_t *op) {
    mx_str_t *out = mx_str_new_gc(vm);
    mx_str_float(out, base[op->a].f64);
    base[op->out] = mx_val_ref(mx_ref_pin(out));
}

MX_RUN_OP void mx_run_op_varargs(mx_t *vm, mx_val_t *base, const mx_code_varargs_t *op, uint32_t frame) {
    uint32_t n = (uint32_t)base[frame].bits;
    mx_obj_table_t *pack = mx_table_new_pack(vm, (const mx_obj_t *)(base + frame + 2), n, op->has_n);
    base[op->out] = mx_val_ref(mx_ref_pin(pack));
}

#endif

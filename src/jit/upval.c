
#include "cc.h"

void mx_jit_upval_load(mx_jit_cc_t *cc, mx_x64_reg_t cl, uint32_t index, mx_kind_t kind, uint8_t *miss) {
    int32_t value_kind = (int32_t)(offsetof(mx_obj_upval_t, value) + offsetof(mx_obj_t, kind));
    int32_t value_val = (int32_t)(offsetof(mx_obj_upval_t, value) + offsetof(mx_obj_t, val));
    mx_x64_load(&cc->hot, MX_X64_RAX, cl, (int32_t)(offsetof(mx_obj_closure_t, upvals) + index * sizeof(mx_obj_upval_t *)));
    mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, thread));
    mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
    uint8_t *open = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, value_kind, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, value_val);
    uint8_t *done = mx_jit_label_jmp(&cc->hot);
    mx_x64_patch(open, cc->hot.p);
    mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_RCX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_load32(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind_at));
    mx_x64_movzx16_x(&cc->hot, MX_X64_RDX, MX_X64_RCX, MX_X64_RDX, 0);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RDX, kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
    mx_x64_load32(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, at));
    mx_x64_load_x(&cc->hot, MX_X64_RAX, MX_X64_RCX, MX_X64_RDX, 0);
    mx_x64_patch(done, cc->hot.p);
}

bool mx_jit_is_outer_cell(const mx_jit_cc_t *cc, uint32_t abs) {
    if (abs >= cc->off) {
        return false;
    } else {
        uint32_t base = cc->off;
        for (uint32_t i = cc->ninline; i > 0; i--) {
            const mx_version_t *rb = cc->stack[i - 1].rb;
            base -= cc->stack[i - 1].k;
            if (abs >= base) {
                uint32_t reg = abs - base;
                return (reg < rb->nout && mx_kind_is_cell(rb->out[reg])) || (reg < rb->nkinds && mx_kind_is_cell(rb->kinds[reg]));
            }
        }
        return false;
    }
}

void mx_jit_cells_sync(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        mx_jit_cache_t *c = &cc->g[i];
        if (c->is_used && c->is_dirty && mx_jit_is_outer_cell(cc, c->reg)) {
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), (mx_x64_reg_t)i);
            c->is_dirty = false;
        }
        if (c->is_used && c->lend == MX_JIT_LEND_DIRTY && mx_jit_is_outer_cell(cc, c->lent)) {
            mx_jit_store_lent(cc, &cc->hot, (uint8_t)i);
            c->lend = MX_JIT_LEND_CLEAN;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        mx_jit_cache_t *c = &cc->x[i];
        if (c->is_used && c->is_dirty && mx_jit_is_outer_cell(cc, c->reg)) {
            mx_x64_movsd_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), i);
            c->is_dirty = false;
        }
    }
}

void mx_jit_cells_drop(mx_jit_cc_t *cc) {
    mx_jit_cells_sync(cc);
    for (uint32_t i = 0; i < 16; i++) {
        mx_jit_cache_t *c = &cc->g[i];
        if (c->is_used && c->lend != MX_JIT_LEND_NONE && mx_jit_is_outer_cell(cc, c->lent)) {
            c->lend = MX_JIT_LEND_NONE;
        }
        if (c->is_used && mx_jit_is_outer_cell(cc, c->reg)) {
            mx_jit_drop(cc, c->reg - cc->off);
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && mx_jit_is_outer_cell(cc, cc->x[i].reg)) {
            mx_jit_drop(cc, cc->x[i].reg - cc->off);
        }
    }
}

uint32_t mx_jit_upval_get(mx_jit_cc_t *cc) {
    const mx_code_upval_get_t *op = (const void *)cc->ip;
    if (cc->rb->block->func->has_cells) {
        mx_jit_flush(cc);
    } else {
        mx_jit_cells_sync(cc);
    }
    const mx_resume_t *rec = op->rec;
    uint32_t out = op->out;
    uint32_t key = mx_jit_upval_fact(cc->off, op->index);
    uint8_t fact = mx_jit_find(cc->g, 16, key);
    mx_code_edge_t *edge;
    mx_kind_t kind;
    if (mx_jit_has_hot(&op->hot)) {
        edge = mx_jit_cell(cc, op->hot.code);
        kind = op->hot.kind;
    } else {
        mx_jit_way_t way = mx_jit_any_way(rec);
        if (way.code == NULL || rec->has_cell_out) {
            edge = NULL;
        } else {
            edge = mx_jit_cell(cc, way.code);
        }
        kind = way.kind;
    }
    if (edge != NULL && fact != MX_JIT_NONE && mx_jit_upval_kind(cc->g[fact].bits) == kind) {
        cc->age += 1;
        cc->g[fact].age = cc->age;
        cc->g[fact].is_pinned = true;
        mx_x64_mov_rr(&cc->hot, MX_X64_RAX, fact);
        uint32_t n = mx_jit_finish_rax(cc, rec, out, edge, kind);
        if (n != 0) {
            mx_jit_note_alias(cc, out, op->index);
        }
        return n;
    } else {
        if (fact != MX_JIT_NONE) {
            cc->g[fact] = (mx_jit_cache_t) {};
        }
        mx_x64_reg_t cl = mx_jit_use_g(cc, 0);
        uint8_t *stub = mx_jit_get_stub(cc, MX_HOP_UPVAL_GET);
        if (edge == NULL) {
            mx_x64_jmp(&cc->hot, stub);
            return 0;
        } else {
            mx_jit_upval_fetch(&cc->hot, cl, op->index);
            mx_jit_reg_ways(cc, rec, out, kind, stub);
            if (mx_jit_note_upval(cc, op->index, kind)) {
                mx_x64_reg_t e = mx_jit_alloc_g(cc);
                mx_jit_set(cc, &cc->g[e], key, false);
                cc->g[e].bits = kind;
                mx_x64_mov_rr(&cc->hot, e, MX_X64_RAX);
            }
            uint32_t n = mx_jit_finish_rax(cc, rec, out, edge, kind);
            if (n != 0) {
                mx_jit_note_alias(cc, out, op->index);
            }
            return n;
        }
    }
}

void mx_jit_note_alias(mx_jit_cc_t *cc, uint32_t out, uint32_t index) {
    if (cc->off == 0 && !cc->rb->block->func->has_cells) {
        cc->upalias = out;
        cc->upalias_index = index;
    }
}

void mx_jit_upval_fetch(mx_x64_t *a, mx_x64_reg_t cl, uint32_t index) {
    mx_x64_load(a, MX_X64_RAX, cl, (int32_t)(offsetof(mx_obj_closure_t, upvals) + index * sizeof(mx_obj_upval_t *)));
    mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, thread));
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *open = mx_jit_label(a, MX_X64_CC_NE);
    mx_x64_movzx16(a, MX_X64_RCX, MX_X64_RAX, (int32_t)(offsetof(mx_obj_upval_t, value) + offsetof(mx_obj_t, kind)));
    mx_x64_load(a, MX_X64_RAX, MX_X64_RAX, (int32_t)(offsetof(mx_obj_upval_t, value) + offsetof(mx_obj_t, val)));
    uint8_t *done = mx_jit_label_jmp(a);
    mx_x64_patch(open, a->p);
    mx_x64_load(a, MX_X64_RCX, MX_X64_RCX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_load32(a, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind_at));
    mx_x64_movzx16_x(a, MX_X64_RDX, MX_X64_RCX, MX_X64_RDX, 0);
    mx_x64_load32(a, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, at));
    mx_x64_load_x(a, MX_X64_RAX, MX_X64_RCX, MX_X64_RAX, 0);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RDX);
    mx_x64_patch(done, a->p);
}

void mx_jit_upval_guard(mx_jit_cc_t *cc) {
    const mx_code_upval_guard_t *op = (const void *)cc->ip;
    if (cc->rb->block->func->has_cells) {
        mx_jit_flush(cc);
    } else {
        mx_jit_cells_sync(cc);
    }
    mx_kind_t kind = op->kind;
    uint32_t key = mx_jit_upval_fact(cc->off, op->index);
    uint8_t fact = mx_jit_find(cc->g, 16, key);
    if (fact != MX_JIT_NONE && mx_jit_upval_kind(cc->g[fact].bits) == kind && cc->g[fact].lend == MX_JIT_LEND_NONE && op->out != 0) {
        mx_jit_drop(cc, op->out);
        cc->age += 1;
        cc->g[fact].age = cc->age;
        cc->g[fact].is_pinned = true;
        cc->g[fact].lend = MX_JIT_LEND_DIRTY;
        cc->g[fact].lent = cc->off + op->out;
    } else if (fact != MX_JIT_NONE && mx_jit_upval_kind(cc->g[fact].bits) == kind) {
        cc->age += 1;
        cc->g[fact].age = cc->age;
        cc->g[fact].is_pinned = true;
        mx_x64_reg_t d = mx_jit_def_g(cc, op->out);
        mx_x64_mov_rr(&cc->hot, d, fact);
    } else {
        if (fact != MX_JIT_NONE) {
            cc->g[fact] = (mx_jit_cache_t) {};
        }
        mx_x64_reg_t cl = mx_jit_use_g(cc, 0);
        uint8_t *miss = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)mx_code_version(cc->first));
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_MISS]);
        mx_jit_exit_to(cc, &cc->cold);
        uint8_t *other = cc->cold.p;
        mx_jit_upval_fetch(&cc->cold, cl, op->index);
        mx_jit_cold_ways(cc, op->rec, op->out, kind, kind);
        mx_x64_jmp(&cc->cold, miss);
        mx_jit_upval_load(cc, cl, op->index, kind, other);
        if (mx_jit_note_upval(cc, op->index, kind)) {
            mx_x64_reg_t e = mx_jit_alloc_g(cc);
            mx_jit_set(cc, &cc->g[e], key, false);
            cc->g[e].bits = kind;
            mx_x64_mov_rr(&cc->hot, e, MX_X64_RAX);
        }
        mx_x64_reg_t d = mx_jit_def_g(cc, op->out);
        mx_x64_mov_rr(&cc->hot, d, MX_X64_RAX);
    }
    mx_jit_note_alias(cc, op->out, op->index);
}

void mx_jit_upval_set(mx_jit_cc_t *cc) {
    const mx_code_upval_set_t *op = (const void *)cc->ip;
    mx_jit_drop_upvals(cc);
    if (cc->rb->block->func->has_cells) {
        mx_jit_hop_call(cc, MX_HOP_UPVAL_SET);
        mx_jit_drop_all(cc);
    } else {
        mx_jit_cells_drop(cc);
        const mx_jit_bit_t *barrier = &cc->vm->jit.layout.head_barrier;
        const mx_code_arg_t *arg = &op->v;
        mx_kind_t kind = (mx_kind_t)(arg->tag >> 1);
        mx_x64_reg_t cl = mx_jit_use_g(cc, 0);
        uint8_t *stub = mx_jit_slow_stub(cc, MX_HOP_UPVAL_SET);
        mx_x64_load(&cc->hot, MX_X64_RAX, cl, (int32_t)(offsetof(mx_obj_closure_t, upvals) + op->index * sizeof(mx_obj_upval_t *)));
        mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, thread));
        mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
        uint8_t *open = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_x64_test8_mi(&cc->hot, MX_X64_RAX, (int32_t)barrier->off, barrier->mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
        mx_x64_store16_i(&cc->hot, MX_X64_RAX, (int32_t)(offsetof(mx_obj_upval_t, value) + offsetof(mx_obj_t, kind)), kind);
        mx_jit_store_arg(cc, MX_X64_RAX, (int32_t)(offsetof(mx_obj_upval_t, value) + offsetof(mx_obj_t, val)), arg, MX_X64_RCX);
        uint8_t *done = mx_jit_label_jmp(&cc->hot);
        mx_x64_patch(open, cc->hot.p);
        mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_RCX, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_load32(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, kind_at));
        mx_x64_lea_x(&cc->hot, MX_X64_RDX, MX_X64_RCX, MX_X64_RDX, 0);
        mx_x64_store_i32(&cc->hot, MX_X64_RDX, 0, kind);
        mx_x64_load32(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_upval_t, at));
        mx_x64_lea_x(&cc->hot, MX_X64_RDX, MX_X64_RCX, MX_X64_RDX, 0);
        mx_jit_store_arg(cc, MX_X64_RDX, 0, arg, MX_X64_RAX);
        mx_x64_patch(done, cc->hot.p);
        mx_jit_slow_join(cc);
        if (mx_jit_note_upval(cc, op->index, kind)) {
            mx_x64_reg_t e = mx_jit_alloc_g(cc);
            mx_jit_set(cc, &cc->g[e], mx_jit_upval_fact(cc->off, op->index), false);
            cc->g[e].bits = kind;
            mx_jit_load_arg(cc, e, arg);
        }
    }
}

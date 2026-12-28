
#include "opt.h"

void mx_opt_resolve(mx_opt_t *o) {
    for (uint32_t v = 1; v < o->nvals; v++) {
        mx_opt_val_t *val = &o->vals[v];
        val->a = mx_opt_id(o, val->a);
        val->b = mx_opt_id(o, val->b);
        val->c = mx_opt_id(o, val->c);
        val->d = mx_opt_id(o, val->d);
    }
    for (uint32_t i = 0; i < o->nphi_args; i++) {
        o->phi_args[i] = mx_opt_id(o, o->phi_args[i]);
    }
    for (uint32_t i = 0; i < o->nitems; i++) {
        o->items[i].val = mx_opt_id(o, o->items[i].val);
    }
    for (uint32_t i = 0; i < o->norder; i++) {
        mx_opt_block_t *block = &o->blocks[o->order[i]];
        block->a = mx_opt_id(o, block->a);
        block->b = mx_opt_id(o, block->b);
        uint32_t n = 0;
        for (uint32_t k = 0; k < block->vals.len; k++) {
            uint32_t v = block->vals.ptr[k];
            if (o->vals[v].same == 0) {
                block->vals.ptr[n] = v;
                n += 1;
            }
        }
        block->vals.len = n;
    }
}

bool mx_opt_ends_at(const mx_opt_t *o, uint32_t from, uint32_t to, uint32_t head, uint32_t test, uint32_t *last, uint32_t depth) {
    const mx_opt_block_t *block = &o->blocks[from];
    bool is_test = block->term == MX_OPT_TERM_BR && block->nsuccs == 2 && (block->cc == MX_X64_CC_E || block->cc == MX_X64_CC_NE) && block->a == test && mx_opt_is_outside(o, block->b, head);
    uint32_t differ;
    if (block->cc == MX_X64_CC_E) {
        differ = 1;
    } else {
        differ = 0;
    }
    if (is_test && block->succs[differ] == to && block->succs[differ ^ 1] != to && (*last == 0 || *last == block->b)) {
        *last = block->b;
        return true;
    } else if (from == head || depth == 0) {
        return false;
    } else {
        for (uint32_t p = 0; p < block->npreds; p++) {
            if (!mx_opt_ends_at(o, block->preds[p], from, head, test, last, depth - 1)) {
                return false;
            }
        }
        return true;
    }
}

uint32_t mx_opt_loop_bound(const mx_opt_t *o, uint32_t head, uint32_t test) {
    const mx_opt_block_t *block = &o->blocks[head];
    uint32_t last = 0;
    for (uint32_t p = 0; p < block->npreds; p++) {
        if (mx_opt_in_loop(o, block->preds[p], head) && !mx_opt_ends_at(o, block->preds[p], head, head, test, &last, MX_OPT_TEST_DEPTH)) {
            return 0;
        }
    }
    return last;
}

int64_t mx_opt_step_of(const mx_opt_t *o, uint32_t phi) {
    const mx_opt_val_t *val = &o->vals[phi];
    const mx_opt_block_t *block = &o->blocks[val->block];
    int64_t step = 0;
    if (val->op != MX_OPT_OP_PHI || !block->is_head || val->kind != MX_KIND_INT) {
        return 0;
    }
    for (uint32_t p = 0; p < block->npreds; p++) {
        if (mx_opt_in_loop(o, block->preds[p], val->block)) {
            const mx_opt_val_t *next = &o->vals[o->phi_args[val->extra + p]];
            if (next->op != MX_OPT_OP_ADD || next->a != phi || !mx_opt_is_const(o, next->b)) {
                return 0;
            }
            int64_t by = (int64_t)o->vals[next->b].imm;
            if (step != 0 && by != step) {
                return 0;
            }
            step = by;
        }
    }
    return step;
}

mx_opt_iv_t mx_opt_iv(mx_opt_t *o, uint32_t head) {
    const mx_opt_block_t *block = &o->blocks[head];
    for (uint32_t n = 0; n < block->vals.len; n++) {
        uint32_t phi = block->vals.ptr[n];
        int64_t step = mx_opt_step_of(o, phi);
        if (step == 1 || step == -1) {
            uint32_t init = 0;
            uint32_t next = 0;
            for (uint32_t p = 0; p < block->npreds; p++) {
                uint32_t arg = o->phi_args[o->vals[phi].extra + p];
                if (mx_opt_in_loop(o, block->preds[p], head)) {
                    next = mx_opt_id(o, arg);
                } else {
                    init = arg;
                }
            }
            uint32_t bound = mx_opt_loop_bound(o, head, phi);
            uint32_t past = mx_opt_loop_bound(o, head, next);
            if (bound != 0) {
                return (mx_opt_iv_t) { .phi = phi, .init = init, .last = bound, .test = phi, .bound = bound, .step = step };
            } else if (past != 0) {
                uint32_t last = mx_opt_bin(o, MX_OPT_OP_ADD, past, mx_opt_int(o, -step));
                return (mx_opt_iv_t) { .phi = phi, .init = init, .last = last, .test = next, .bound = past, .step = step };
            }
        }
    }
    return (mx_opt_iv_t) {};
}

mx_opt_slope_t mx_opt_slope(const mx_opt_t *o, uint32_t v, uint32_t head, const mx_opt_iv_t *iv, uint32_t depth) {
    const mx_opt_val_t *val = &o->vals[v];
    if (mx_opt_is_outside(o, v, head)) {
        return (mx_opt_slope_t) { .is_ok = true };
    } else if (v == iv->phi) {
        return (mx_opt_slope_t) { .by = iv->step, .is_ok = true };
    } else if (depth == 0) {
        return (mx_opt_slope_t) {};
    } else if (val->op == MX_OPT_OP_PHI && val->block == head) {
        int64_t step = mx_opt_step_of(o, v);
        return (mx_opt_slope_t) { .by = step, .is_ok = step != 0 && step > -MX_OPT_SLOPE_MAX && step < MX_OPT_SLOPE_MAX };
    } else if (val->op != MX_OPT_OP_ADD && val->op != MX_OPT_OP_SUB && val->op != MX_OPT_OP_MUL && val->op != MX_OPT_OP_SHL) {
        return (mx_opt_slope_t) {};
    }
    mx_opt_slope_t a = mx_opt_slope(o, val->a, head, iv, depth - 1);
    mx_opt_slope_t b = mx_opt_slope(o, val->b, head, iv, depth - 1);
    const mx_opt_val_t *by = &o->vals[val->b];
    int64_t slope;
    if (val->op == MX_OPT_OP_ADD) {
        slope = a.by + b.by;
    } else if (val->op == MX_OPT_OP_SUB) {
        slope = a.by - b.by;
    } else if (by->op == MX_OPT_OP_CONST && val->op == MX_OPT_OP_MUL && by->imm < (uint64_t)MX_OPT_SLOPE_MAX) {
        slope = a.by * (int64_t)by->imm;
    } else if (by->op == MX_OPT_OP_CONST && val->op == MX_OPT_OP_SHL && by->imm < 16) {
        slope = a.by * (INT64_C(1) << by->imm);
    } else {
        slope = MX_OPT_SLOPE_MAX;
    }
    return (mx_opt_slope_t) { .by = slope, .is_ok = a.is_ok && b.is_ok && slope > -MX_OPT_SLOPE_MAX && slope < MX_OPT_SLOPE_MAX };
}

uint32_t mx_opt_swap(mx_opt_t *o, uint32_t v, uint32_t head, const mx_opt_iv_t *iv, bool is_last) {
    mx_opt_val_t val = o->vals[v];
    if (mx_opt_is_outside(o, v, head)) {
        return v;
    } else if (v == iv->phi && is_last) {
        return iv->last;
    } else if (v == iv->phi) {
        return iv->init;
    } else if (val.op == MX_OPT_OP_PHI) {
        uint32_t init = 0;
        for (uint32_t p = 0; p < o->blocks[head].npreds; p++) {
            if (!mx_opt_in_loop(o, o->blocks[head].preds[p], head)) {
                init = o->phi_args[val.extra + p];
            }
        }
        if (is_last) {
            uint32_t by = mx_opt_bin(o, MX_OPT_OP_MUL, iv->count, mx_opt_int(o, mx_opt_step_of(o, v)));
            return mx_opt_bin(o, MX_OPT_OP_ADD, init, by);
        } else {
            return init;
        }
    } else {
        uint32_t a = mx_opt_swap(o, val.a, head, iv, is_last);
        uint32_t b = mx_opt_swap(o, val.b, head, iv, is_last);
        return mx_opt_bin(o, val.op, a, b);
    }
}

void mx_opt_span(mx_opt_t *o, mx_opt_iv_t *iv) {
    if (iv->step > 0) {
        iv->count = mx_opt_bin(o, MX_OPT_OP_SUB, iv->last, iv->init);
    } else {
        iv->count = mx_opt_bin(o, MX_OPT_OP_SUB, iv->init, iv->last);
    }
    const mx_opt_val_t *count = &o->vals[iv->count];
    if (count->op == MX_OPT_OP_CONST && count->imm >= (uint64_t)MX_OPT_SPAN_MAX) {
        iv->phi = 0;
    } else {
        iv->guard = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = iv->count, .b = mx_opt_int(o, MX_OPT_SPAN_MAX) });
    }
}

bool mx_opt_leaves_loop(const mx_opt_t *o, uint32_t b, uint32_t head) {
    const mx_opt_block_t *block = &o->blocks[b];
    for (uint32_t s = 0; s < block->nsuccs; s++) {
        if (block->succs[s] == MX_OPT_EXIT || !mx_opt_in_loop(o, block->succs[s], head)) {
            return true;
        }
    }
    return false;
}

bool mx_opt_is_last_test(const mx_opt_t *o, uint32_t b, uint32_t head, const mx_opt_iv_t *iv) {
    const mx_opt_block_t *block = &o->blocks[b];
    uint32_t leave;
    if (block->cc == MX_X64_CC_E) {
        leave = 0;
    } else {
        leave = 1;
    }
    if (block->term != MX_OPT_TERM_BR || block->nsuccs != 2 || (block->cc != MX_X64_CC_E && block->cc != MX_X64_CC_NE) || mx_opt_id(o, block->a) != iv->test || mx_opt_id(o, block->b) != mx_opt_id(o, iv->bound)) {
        return false;
    } else {
        return block->succs[leave] == MX_OPT_EXIT || !mx_opt_in_loop(o, block->succs[leave], head);
    }
}

bool mx_opt_has_break(const mx_opt_t *o, uint32_t head, const mx_opt_iv_t *iv) {
    for (uint32_t i = 0; i < o->norder; i++) {
        uint32_t b = o->order[i];
        if (mx_opt_in_loop(o, b, head) && mx_opt_leaves_loop(o, b, head) && !mx_opt_is_last_test(o, b, head, iv)) {
            return true;
        }
    }
    return false;
}

bool mx_opt_is_past_test(const mx_opt_t *o, uint32_t b, uint32_t head, const mx_opt_iv_t *iv) {
    while (b != head) {
        b = o->blocks[b].idom;
        if (mx_opt_is_last_test(o, b, head, iv)) {
            return true;
        }
    }
    return false;
}

bool mx_opt_is_ranged(const mx_opt_t *o, uint32_t b, uint32_t head, const mx_opt_iv_t *iv) {
    while (b != head) {
        b = o->blocks[b].idom;
        const mx_opt_block_t *block = &o->blocks[b];
        bool is_order = block->cc == MX_X64_CC_L || block->cc == MX_X64_CC_LE || block->cc == MX_X64_CC_G || block->cc == MX_X64_CC_GE;
        if (block->term == MX_OPT_TERM_BR && block->nsuccs == 2 && is_order) {
            mx_opt_slope_t x = mx_opt_slope(o, mx_opt_id(o, block->a), head, iv, 12);
            mx_opt_slope_t y = mx_opt_slope(o, mx_opt_id(o, block->b), head, iv, 12);
            if (x.is_ok && y.is_ok && x.by != y.by) {
                return true;
            }
        }
    }
    return false;
}

void mx_opt_bounds(mx_opt_t *o, uint32_t head) {
    o->cur = o->blocks[head].pre;
    mx_opt_iv_t iv = mx_opt_iv(o, head);
    if (iv.phi != 0 && o->is_careful && mx_opt_has_break(o, head, &iv)) {
        iv.phi = 0;
    }
    for (uint32_t i = 0; i < o->norder && iv.phi != 0; i++) {
        uint32_t b = o->order[i];
        bool is_near = mx_opt_in_loop(o, b, head) && (!o->is_careful || mx_opt_is_steady(o, b, head)) && !mx_opt_is_ranged(o, b, head, &iv);
        bool is_past = is_near && mx_opt_is_past_test(o, b, head, &iv);
        for (uint32_t n = 0; n < o->blocks[b].vals.len && is_near && iv.phi != 0 && !o->is_bad; n++) {
            uint32_t v = o->blocks[b].vals.ptr[n];
            const mx_opt_val_t val = o->vals[v];
            bool is_index = val.op == MX_OPT_OP_GCMP && val.same == 0 && val.cc == MX_X64_CC_B && mx_opt_is_outside(o, val.b, head) && !mx_opt_is_outside(o, val.a, head) && mx_opt_slope(o, val.a, head, &iv, 12).is_ok;
            if (is_index && iv.guard == 0) {
                mx_opt_span(o, &iv);
            }
            if (is_index && iv.phi != 0) {
                uint32_t lo = mx_opt_swap(o, val.a, head, &iv, false);
                uint32_t hi = mx_opt_swap(o, val.a, head, &iv, true);
                if (is_past) {
                    hi = mx_opt_bin(o, MX_OPT_OP_ADD, hi, mx_opt_int(o, -mx_opt_slope(o, val.a, head, &iv, 12).by));
                }
                bool is_known = mx_opt_is_const(o, lo) && mx_opt_is_const(o, hi);
                if (is_known && o->vals[lo].imm > o->vals[hi].imm) {
                    uint32_t swap = lo;
                    lo = hi;
                    hi = swap;
                }
                if (!is_known) {
                    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = lo, .b = val.b });
                }
                o->vals[v].same = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = hi, .b = val.b });
                mx_opt_index_t at = mx_opt_index_of(o, val.a);
                mx_opt_range_t len = mx_opt_range(o, val.b, 0);
                if (!is_past && at.base == iv.phi && at.off <= 0 && at.off > -MX_OPT_SLOPE_MAX && len.hi <= UINT32_MAX) {
                    o->vals[iv.phi].top = (uint64_t)(len.hi - at.off);
                }
            }
        }
    }
    if (iv.phi != 0 && !o->is_bad) {
        mx_opt_drop_test(o, head, &iv);
    }
}

void mx_opt_drop_test(mx_opt_t *o, uint32_t head, mx_opt_iv_t *iv) {
    mx_x64_cc_t cc;
    if (iv->step > 0) {
        cc = MX_X64_CC_LE;
    } else {
        cc = MX_X64_CC_GE;
    }
    for (uint32_t p = 0; p < o->blocks[head].npreds && iv->phi != 0; p++) {
        uint32_t b = o->blocks[head].preds[p];
        mx_opt_block_t *latch = &o->blocks[b];
        uint32_t next = o->phi_args[o->vals[iv->phi].extra + p];
        bool is_test = b != o->blocks[head].pre && latch->term == MX_OPT_TERM_BR && latch->nsuccs == 2 && latch->a == next && latch->b == iv->bound;
        bool is_implied = (latch->cc == cc && latch->succs[0] == head && latch->succs[1] == MX_OPT_EXIT) || (latch->cc == (cc ^ 1) && latch->succs[1] == head && latch->succs[0] == MX_OPT_EXIT);
        if (is_test && is_implied) {
            if (iv->guard == 0) {
                mx_opt_span(o, iv);
            }
            if (iv->phi != 0) {
                mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = cc, .a = iv->init, .b = iv->last });
                latch->term = MX_OPT_TERM_JUMP;
                latch->nsuccs = 1;
                latch->succs[0] = head;
                latch->a = 0;
                latch->b = 0;
            }
        }
    }
}

uint32_t mx_opt_stored(const mx_opt_t *o, uint32_t v) {
    if (o->vals[v].op == MX_OPT_OP_ASTORE) {
        return o->vals[v].c;
    } else {
        return o->vals[v].b;
    }
}

bool mx_opt_carries(const mx_opt_t *o, const mx_opt_val_t *load, const mx_opt_val_t *store, uint32_t head) {
    bool is_near = store->a == load->a && store->kind == load->kind && store->imm == load->imm;
    if (!is_near) {
        return false;
    } else if (load->op == MX_OPT_OP_SLOAD) {
        return store->op == MX_OPT_OP_SSTORE && store->extra == load->extra;
    } else if (load->op == MX_OPT_OP_UPVAL) {
        return store->op == MX_OPT_OP_USTORE;
    } else {
        mx_opt_index_t from = mx_opt_index_of(o, load->b);
        mx_opt_index_t to = mx_opt_index_of(o, store->b);
        int64_t step = 0;
        if (o->vals[from.base].block == head) {
            step = mx_opt_step_of(o, from.base);
        }
        bool is_steady = step != 0 || mx_opt_is_outside(o, from.base, head);
        return store->op == MX_OPT_OP_ASTORE && from.base == to.base && is_steady && from.off + step == to.off;
    }
}

bool mx_opt_can_lead(const mx_opt_t *o, const mx_opt_val_t *val, uint32_t b, uint32_t head) {
    const mx_opt_val_t *memory = &o->vals[val->memory];
    if (memory->op != MX_OPT_OP_MEMORY || memory->block != head || !mx_opt_is_outside(o, val->a, head) || !mx_opt_is_outside(o, val->c, head) || !mx_opt_is_outside(o, val->d, head)) {
        return false;
    } else if (val->op == MX_OPT_OP_ALOAD) {
        return !o->blocks[b].is_elem || mx_opt_is_guard(o->vals[val->c].op);
    } else if (val->op == MX_OPT_OP_UPVAL) {
        return !o->is_careful || mx_opt_is_steady(o, b, head);
    } else {
        return val->op == MX_OPT_OP_SLOAD;
    }
}

bool mx_opt_is_carried(const mx_opt_t *o, uint32_t v, uint32_t b, uint32_t head) {
    const mx_opt_val_t *val = &o->vals[v];
    const mx_opt_block_t *block = &o->blocks[head];
    bool is_carried = val->same == 0 && o->nphi_args + block->npreds <= MX_OPT_PHI_ARGS && mx_opt_can_lead(o, val, b, head);
    for (uint32_t p = 0; p < block->npreds && is_carried; p++) {
        uint32_t last = o->states[block->preds[p]].memory[o->vals[val->memory].imm];
        is_carried = block->preds[p] == block->pre || mx_opt_carries(o, val, &o->vals[last], head);
    }
    return is_carried;
}

uint32_t mx_opt_first_load(mx_opt_t *o, uint32_t v, uint32_t head) {
    mx_opt_val_t val = o->vals[v];
    const mx_opt_block_t *block = &o->blocks[head];
    uint32_t pre = block->pre;
    if (val.op == MX_OPT_OP_ALOAD && !mx_opt_is_outside(o, val.b, head)) {
        mx_opt_index_t at = mx_opt_index_of(o, val.b);
        uint32_t init = o->phi_args[o->vals[at.base].extra + mx_opt_pred_at(block, pre)];
        val.b = mx_opt_bin(o, MX_OPT_OP_ADD, init, mx_opt_int(o, at.off));
    }
    val.memory = o->states[pre].memory[o->vals[val.memory].imm];
    val.next = 0;
    val.snap = 0;
    return mx_opt_pinned_node(o, val, val.op == MX_OPT_OP_UPVAL);
}

bool mx_opt_carry(mx_opt_t *o, uint32_t head) {
    bool is_changed = false;
    o->cur = o->blocks[head].pre;
    for (uint32_t i = 0; i < o->norder && !o->is_bad; i++) {
        uint32_t b = o->order[i];
        uint32_t n = 0;
        while (n < o->blocks[b].vals.len && mx_opt_in_loop(o, b, head) && !o->is_bad) {
            uint32_t v = o->blocks[b].vals.ptr[n];
            n += 1;
            if (mx_opt_is_carried(o, v, b, head)) {
                uint32_t first = mx_opt_first_load(o, v, head);
                const mx_opt_block_t *block = &o->blocks[head];
                uint64_t class = o->vals[o->vals[v].memory].imm;
                uint32_t at = o->nphi_args;
                o->nphi_args += block->npreds;
                for (uint32_t p = 0; p < block->npreds; p++) {
                    if (block->preds[p] == block->pre) {
                        o->phi_args[at + p] = first;
                    } else {
                        o->phi_args[at + p] = mx_opt_stored(o, o->states[block->preds[p]].memory[class]);
                    }
                }
                uint32_t phi = mx_opt_pin(o, head, (mx_opt_val_t) { .op = MX_OPT_OP_PHI, .extra = at, .kind = o->vals[v].kind }, 0);
                o->vals[v].same = phi;
                is_changed = true;
            }
        }
    }
    return is_changed;
}

bool mx_opt_stays_u32(const mx_opt_t *o, const mx_opt_val_t *v) {
    switch (v->op) {
        case MX_OPT_OP_CONST: {
            return v->imm <= MX_OPT_U32;
        }
        case MX_OPT_OP_PARAM:
        case MX_OPT_OP_ALOAD: {
            return v->is_zext;
        }
        case MX_OPT_OP_PHI: {
            for (uint32_t p = 0; p < o->blocks[v->block].npreds; p++) {
                if (!o->vals[o->phi_args[v->extra + p]].is_u32) {
                    return false;
                }
            }
            return true;
        }
        case MX_OPT_OP_AND: {
            return o->vals[v->a].is_u32 || o->vals[v->b].is_u32;
        }
        case MX_OPT_OP_OR:
        case MX_OPT_OP_XOR: {
            return o->vals[v->a].is_u32 && o->vals[v->b].is_u32;
        }
        case MX_OPT_OP_SELECT: {
            return o->vals[v->c].is_u32 && o->vals[v->d].is_u32;
        }
        case MX_OPT_OP_SHR: {
            return o->vals[v->a].is_u32 || (mx_opt_is_const(o, v->b) && o->vals[v->b].imm >= 32);
        }
        case MX_OPT_OP_ROR32:
        case MX_OPT_OP_MODC:
        case MX_OPT_OP_BLOAD:
        case MX_OPT_OP_KLOAD:
        case MX_OPT_OP_ALEN:
        case MX_OPT_OP_TLEN:
        case MX_OPT_OP_SLEN: {
            return true;
        }
        default: {
            return false;
        }
    }
}

void mx_opt_settle_u32(mx_opt_t *o) {
    bool is_changed = true;
    while (is_changed) {
        is_changed = false;
        for (uint32_t v = 1; v < o->nvals; v++) {
            mx_opt_val_t *val = &o->vals[v];
            if (val->is_u32 && val->same == 0 && !mx_opt_stays_u32(o, val)) {
                val->is_u32 = false;
                is_changed = true;
            }
        }
    }
}

bool mx_opt_is_rotate(const mx_opt_t *o, const mx_opt_val_t *v) {
    if (v->op != MX_OPT_OP_OR && v->op != MX_OPT_OP_XOR) {
        return false;
    } else {
        const mx_opt_val_t *a = &o->vals[v->a];
        const mx_opt_val_t *b = &o->vals[v->b];
        if (a->op == MX_OPT_OP_SHL) {
            const mx_opt_val_t *swap = a;
            a = b;
            b = swap;
        }
        bool is_pair = a->op == MX_OPT_OP_SHR && b->op == MX_OPT_OP_SHL && a->a == b->a && mx_opt_is_const(o, a->b) && mx_opt_is_const(o, b->b);
        return is_pair && o->vals[a->b].imm + o->vals[b->b].imm == 32 && o->vals[a->a].is_u32;
    }
}

void mx_opt_need_full(mx_opt_t *o, uint32_t v) {
    mx_opt_val_t *val = &o->vals[v];
    if (v != 0 && !val->is_full) {
        val->is_full = true;
        switch (val->op) {
            case MX_OPT_OP_ADD:
            case MX_OPT_OP_SUB:
            case MX_OPT_OP_MUL:
            case MX_OPT_OP_OR:
            case MX_OPT_OP_XOR:
            case MX_OPT_OP_SHL:
            case MX_OPT_OP_NEG:
            case MX_OPT_OP_NOT: {
                mx_opt_need_full(o, val->a);
                mx_opt_need_full(o, val->b);
                break;
            }
            case MX_OPT_OP_AND: {
                if (o->vals[val->b].op != MX_OPT_OP_CONST || o->vals[val->b].imm > MX_OPT_U32) {
                    mx_opt_need_full(o, val->a);
                    mx_opt_need_full(o, val->b);
                }
                break;
            }
            case MX_OPT_OP_SELECT: {
                mx_opt_need_full(o, val->c);
                mx_opt_need_full(o, val->d);
                break;
            }
            case MX_OPT_OP_PHI: {
                for (uint32_t p = 0; p < o->blocks[val->block].npreds; p++) {
                    mx_opt_need_full(o, o->phi_args[val->extra + p]);
                }
                break;
            }
            default: {
                break;
            }
        }
    }
}

void mx_opt_need_snap(mx_opt_t *o, uint32_t snap) {
    const mx_opt_snap_t *s = &o->snaps[snap];
    for (uint32_t i = 0; i < s->n; i++) {
        mx_opt_need_full(o, o->items[s->first + i].val);
    }
}

void mx_opt_narrow(mx_opt_t *o) {
    uint32_t n = o->nvals;
    uint32_t nrotates = 0;
    for (uint32_t v = 1; v < n; v++) {
        mx_opt_val_t *val = &o->vals[v];
        val->is_full = false;
        val->is_zext = val->op == MX_OPT_OP_ALOAD && val->is_live && val->kind == MX_KIND_INT && val->snap != 0 && !o->is_careful;
        val->is_u32 = val->kind == MX_KIND_INT;
    }
    const mx_opt_block_t *top = &o->blocks[1];
    for (uint32_t i = 0; i < top->vals.len && !o->is_careful; i++) {
        const mx_opt_val_t *phi = &o->vals[top->vals.ptr[i]];
        for (uint32_t p = 0; phi->op == MX_OPT_OP_PHI && phi->is_live && phi->kind == MX_KIND_INT && p < top->npreds; p++) {
            mx_opt_val_t *arg = &o->vals[o->phi_args[phi->extra + p]];
            arg->is_zext = arg->is_zext || arg->op == MX_OPT_OP_PARAM;
        }
    }
    mx_opt_settle_u32(o);
    memset(o->late, 0, sizeof(uint32_t) * n);
    for (uint32_t v = 1; v < n; v++) {
        const mx_opt_val_t *val = &o->vals[v];
        if (val->is_live && val->same == 0 && mx_opt_is_rotate(o, val)) {
            o->late[o->vals[val->a].a] = 1;
            nrotates += 1;
        }
    }
    for (uint32_t i = 0; i < top->vals.len; i++) {
        const mx_opt_val_t *phi = &o->vals[top->vals.ptr[i]];
        for (uint32_t p = 0; p < top->npreds && phi->op == MX_OPT_OP_PHI && phi->is_u32; p++) {
            o->late[o->phi_args[phi->extra + p]] = 1;
        }
    }
    for (uint32_t v = 1; v < n; v++) {
        mx_opt_val_t *val = &o->vals[v];
        if ((val->op == MX_OPT_OP_ALOAD || val->op == MX_OPT_OP_PARAM) && (nrotates == 0 || o->late[v] == 0)) {
            val->is_zext = false;
            val->is_u32 = false;
        }
    }
    mx_opt_settle_u32(o);
    for (uint32_t v = 1; v < n && nrotates != 0 && !o->is_bad; v++) {
        const mx_opt_val_t *val = &o->vals[v];
        mx_opt_val_t test = (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_BE, .a = v };
        if (val->op == MX_OPT_OP_PARAM && val->is_u32 && val->is_live) {
            test.b = mx_opt_int(o, (int64_t)MX_OPT_U32);
            test.is_live = true;
            mx_opt_pin(o, 0, test, o->blocks[0].poll);
        } else if (val->op == MX_OPT_OP_ALOAD && val->is_u32 && val->is_live) {
            mx_opt_block_t *block = &o->blocks[val->block];
            uint32_t at = 0;
            while (block->vals.ptr[at] != v) {
                at += 1;
            }
            test.b = mx_opt_int(o, (int64_t)MX_OPT_U32);
            test.is_live = true;
            uint32_t guard = mx_opt_pin(o, val->block, test, val->snap);
            for (uint32_t i = block->vals.len - 1; i > at + 1; i--) {
                block->vals.ptr[i] = block->vals.ptr[i - 1];
            }
            block->vals.ptr[at + 1] = guard;
        }
    }
    for (uint32_t v = 1; v < o->nvals; v++) {
        const mx_opt_val_t *val = &o->vals[v];
        if (val->is_live && val->same == 0) {
            bool is_masked = val->op == MX_OPT_OP_AND && o->vals[val->b].op == MX_OPT_OP_CONST && o->vals[val->b].imm <= MX_OPT_U32;
            bool is_low = (val->op >= MX_OPT_OP_ADD && val->op <= MX_OPT_OP_XOR) || val->op == MX_OPT_OP_NEG || val->op == MX_OPT_OP_NOT || val->op == MX_OPT_OP_PHI || (val->op == MX_OPT_OP_SHL && mx_opt_is_const(o, val->b)) || (val->op == MX_OPT_OP_SHR && mx_opt_is_const(o, val->b) && o->vals[val->a].is_u32);
            if (val->op == MX_OPT_OP_SELECT) {
                mx_opt_need_full(o, val->a);
                mx_opt_need_full(o, val->b);
            } else if (!is_low && !is_masked) {
                mx_opt_need_full(o, val->a);
                mx_opt_need_full(o, val->b);
                mx_opt_need_full(o, val->c);
                mx_opt_need_full(o, val->d);
            }
            if (mx_opt_has_snap(val->op)) {
                mx_opt_need_snap(o, val->snap);
            }
        }
    }
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        mx_opt_need_full(o, block->a);
        mx_opt_need_full(o, block->b);
        if (block->is_head) {
            mx_opt_need_snap(o, block->poll);
        }
        for (uint32_t k = 0; k < block->nsuccs; k++) {
            if (block->succs[k] == MX_OPT_EXIT) {
                mx_opt_need_snap(o, block->snaps[k]);
            }
        }
    }
    for (uint32_t v = 1; v < o->nvals; v++) {
        mx_opt_val_t *val = &o->vals[v];
        if (val->is_live && val->same == 0 && !val->is_full && mx_opt_is_rotate(o, val)) {
            const mx_opt_val_t *shr = &o->vals[val->a];
            if (shr->op == MX_OPT_OP_SHL) {
                shr = &o->vals[val->b];
            }
            val->op = MX_OPT_OP_ROR32;
            val->imm = o->vals[shr->b].imm;
            val->a = shr->a;
            val->b = 0;
        }
        bool is_low = (val->op >= MX_OPT_OP_ADD && val->op <= MX_OPT_OP_XOR) || val->op == MX_OPT_OP_NEG || val->op == MX_OPT_OP_NOT || val->op == MX_OPT_OP_ROR32 || (val->op == MX_OPT_OP_SHL && mx_opt_is_const(o, val->b));
        val->is_zext = val->kind == MX_KIND_INT && (val->is_u32 || (is_low && !val->is_full) || val->op == MX_OPT_OP_PHI);
    }
    bool is_changed = true;
    while (is_changed) {
        is_changed = false;
        for (uint32_t v = 1; v < o->nvals; v++) {
            mx_opt_val_t *phi = &o->vals[v];
            for (uint32_t p = 0; phi->op == MX_OPT_OP_PHI && phi->is_zext && phi->same == 0 && p < o->blocks[phi->block].npreds; p++) {
                if (!o->vals[o->phi_args[phi->extra + p]].is_zext) {
                    phi->is_zext = false;
                    is_changed = true;
                }
            }
        }
    }
    bool is_masking = false;
    for (uint32_t v = 1; v < o->nvals; v++) {
        mx_opt_val_t *val = &o->vals[v];
        bool is_mask = val->op == MX_OPT_OP_AND && o->vals[val->b].op == MX_OPT_OP_CONST && o->vals[val->b].imm == MX_OPT_U32;
        if (is_mask && val->same == 0 && o->vals[val->a].is_zext && mx_opt_id(o, val->a) != v) {
            val->same = mx_opt_id(o, val->a);
            is_masking = true;
        }
    }
    if (is_masking) {
        mx_opt_resolve(o);
    }
}

void mx_opt_address(mx_opt_t *o) {
    for (uint32_t v = 1; v < o->nvals; v++) {
        mx_opt_val_t *val = &o->vals[v];
        bool is_access = val->op == MX_OPT_OP_ALOAD || val->op == MX_OPT_OP_ASTORE || val->op == MX_OPT_OP_APPEND || val->op == MX_OPT_OP_BLOAD || val->op == MX_OPT_OP_GELEM;
        const mx_opt_val_t *at = &o->vals[val->b];
        if (is_access && val->same == 0 && at->op == MX_OPT_OP_ADD && o->vals[at->b].op == MX_OPT_OP_CONST) {
            int64_t off = (int64_t)(val->imm + o->vals[at->b].imm);
            if (off > -(INT64_C(1) << 24) && off < (INT64_C(1) << 24)) {
                val->imm = (uint64_t)off;
                val->b = at->a;
            }
        }
    }
}

bool mx_opt_is_extreme(const mx_opt_block_t *block, uint32_t x, uint32_t y) {
    return (block->a == x && block->b == y) || (block->a == y && block->b == x);
}

bool mx_opt_is_blank(const mx_opt_t *o, uint32_t b) {
    if (b == MX_OPT_EXIT) {
        return false;
    } else {
        const mx_opt_block_t *block = &o->blocks[b];
        return block->vals.len == 0 && block->npreds == 1 && !block->is_head && !block->is_pre && block->term == MX_OPT_TERM_JUMP && block->succs[0] != MX_OPT_EXIT;
    }
}

mx_opt_diamond_t mx_opt_diamond_of(const mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    mx_opt_diamond_t none = (mx_opt_diamond_t) {};
    if (block->term != MX_OPT_TERM_BR || block->nsuccs != 2 || block->succs[0] == block->succs[1]) {
        return none;
    }
    mx_opt_diamond_t d = (mx_opt_diamond_t) { .arms = { b, b } };
    uint32_t joins[2] = { block->succs[0], block->succs[1] };
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t arm = block->succs[i];
        bool is_other = mx_opt_is_blank(o, block->succs[i ^ 1]) && o->blocks[block->succs[i ^ 1]].succs[0] == arm;
        if (mx_opt_is_blank(o, arm) && !is_other) {
            d.arms[i] = arm;
            joins[i] = o->blocks[arm].succs[0];
        }
    }
    d.join = joins[0];
    if (joins[0] != joins[1] || d.join == MX_OPT_EXIT || o->blocks[d.join].is_head) {
        return none;
    }
    const mx_opt_block_t *join = &o->blocks[d.join];
    for (uint32_t p = 0; p < join->npreds; p++) {
        if (join->preds[p] == d.arms[0]) {
            d.at[0] = p;
        } else if (join->preds[p] == d.arms[1]) {
            d.at[1] = p;
        }
    }
    uint32_t npicks = 0;
    bool is_extreme = false;
    for (uint32_t n = 0; n < join->vals.len; n++) {
        const mx_opt_val_t *phi = &o->vals[join->vals.ptr[n]];
        if (phi->op == MX_OPT_OP_PHI && o->phi_args[phi->extra + d.at[0]] != o->phi_args[phi->extra + d.at[1]]) {
            uint32_t x = o->phi_args[phi->extra + d.at[0]];
            uint32_t y = o->phi_args[phi->extra + d.at[1]];
            npicks += 1;
            is_extreme = is_extreme || mx_opt_is_extreme(block, x, y);
            if (phi->kind != MX_KIND_INT || !mx_opt_is_cheap(o, x) || !mx_opt_is_cheap(o, y)) {
                return none;
            }
        }
    }
    d.is_ok = is_extreme && npicks <= MX_OPT_PICKS;
    return d;
}

bool mx_opt_is_cheap(const mx_opt_t *o, uint32_t v) {
    mx_opt_op_t op = o->vals[v].op;
    return op != MX_OPT_OP_DIV && op != MX_OPT_OP_MOD && op != MX_OPT_OP_DIVC && op != MX_OPT_OP_MODC;
}

void mx_opt_convert(mx_opt_t *o, uint32_t b, const mx_opt_diamond_t *d) {
    mx_opt_block_t *block = &o->blocks[b];
    mx_opt_block_t *join = &o->blocks[d->join];
    o->cur = b;
    for (uint32_t v = 1; v < o->nvals; v++) {
        if (o->vals[v].block == d->arms[0] || o->vals[v].block == d->arms[1]) {
            o->vals[v].block = b;
        }
    }
    for (uint32_t n = 0; n < join->vals.len; n++) {
        mx_opt_val_t *phi = &o->vals[join->vals.ptr[n]];
        if (phi->op == MX_OPT_OP_PHI) {
            uint32_t *args = &o->phi_args[phi->extra];
            uint32_t x = args[d->at[0]];
            uint32_t y = args[d->at[1]];
            if (x != y) {
                x = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SELECT, .cc = block->cc, .a = block->a, .b = block->b, .c = x, .d = y, .kind = MX_KIND_INT });
            }
            args[d->at[0]] = x;
        }
    }
    join->preds[d->at[0]] = b;
    mx_opt_drop_pred(o, d->join, d->at[1]);
    block->term = MX_OPT_TERM_JUMP;
    block->nsuccs = 1;
    block->succs[0] = d->join;
    block->a = 0;
    block->b = 0;
}

uint32_t mx_opt_pred_at(const mx_opt_block_t *block, uint32_t from) {
    uint32_t at = 0;
    while (block->preds[at] != from) {
        at += 1;
    }
    return at;
}

void mx_opt_drop_pred(mx_opt_t *o, uint32_t b, uint32_t at) {
    mx_opt_block_t *block = &o->blocks[b];
    for (uint32_t n = 0; n < block->vals.len; n++) {
        mx_opt_val_t *phi = &o->vals[block->vals.ptr[n]];
        for (uint32_t p = at; p + 1 < block->npreds && phi->op == MX_OPT_OP_PHI; p++) {
            o->phi_args[phi->extra + p] = o->phi_args[phi->extra + p + 1];
        }
        if (phi->op == MX_OPT_OP_PHI && block->npreds == 2) {
            phi->same = o->phi_args[phi->extra];
        }
    }
    for (uint32_t p = at; p + 1 < block->npreds; p++) {
        block->preds[p] = block->preds[p + 1];
    }
    block->npreds -= 1;
}

bool mx_opt_is_test(const mx_opt_t *o, uint32_t b) {
    if (b == MX_OPT_EXIT) {
        return false;
    } else {
        const mx_opt_block_t *block = &o->blocks[b];
        bool is_plain = block->vals.len == 0 && !block->is_head && !block->is_pre && block->term == MX_OPT_TERM_BR && block->nsuccs == 2;
        return is_plain && block->succs[0] != MX_OPT_EXIT && block->succs[1] != MX_OPT_EXIT && !o->blocks[block->succs[0]].is_head && !o->blocks[block->succs[1]].is_head;
    }
}

bool mx_opt_pick(const mx_opt_t *o, mx_opt_twin_t *twin, uint32_t x, uint32_t y) {
    uint32_t i = 0;
    while (i < twin->n && (twin->from[i][0] != x || twin->from[i][1] != y)) {
        i += 1;
    }
    if (x == y || i < twin->n) {
        return true;
    } else if (twin->n == MX_OPT_PICKS || o->vals[x].kind != MX_KIND_INT || o->vals[y].kind != MX_KIND_INT || !mx_opt_is_cheap(o, x) || !mx_opt_is_cheap(o, y)) {
        return false;
    } else {
        twin->from[i][0] = x;
        twin->from[i][1] = y;
        twin->n += 1;
        return true;
    }
}

mx_opt_twin_t mx_opt_twin_of(const mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    mx_opt_twin_t twin = (mx_opt_twin_t) {};
    if (block->term != MX_OPT_TERM_BR || block->nsuccs != 2 || block->succs[0] == block->succs[1] || !mx_opt_is_test(o, block->succs[0]) || !mx_opt_is_test(o, block->succs[1])) {
        return twin;
    }
    if (o->blocks[block->succs[0]].npreds != 1) {
        twin.arm = 1;
    }
    const mx_opt_block_t *x = &o->blocks[block->succs[twin.arm]];
    const mx_opt_block_t *y = &o->blocks[block->succs[twin.arm ^ 1]];
    bool is_ok = x->npreds == 1 && x->cc == y->cc && x->succs[0] == y->succs[0] && x->succs[1] == y->succs[1] && x->succs[0] != x->succs[1];
    is_ok = is_ok && mx_opt_pick(o, &twin, x->a, y->a) && mx_opt_pick(o, &twin, x->b, y->b);
    for (uint32_t s = 0; s < 2 && is_ok; s++) {
        const mx_opt_block_t *to = &o->blocks[x->succs[s]];
        uint32_t from = mx_opt_pred_at(to, block->succs[twin.arm]);
        uint32_t other = mx_opt_pred_at(to, block->succs[twin.arm ^ 1]);
        for (uint32_t n = 0; n < to->vals.len && is_ok; n++) {
            const mx_opt_val_t *phi = &o->vals[to->vals.ptr[n]];
            is_ok = phi->op != MX_OPT_OP_PHI || mx_opt_pick(o, &twin, o->phi_args[phi->extra + from], o->phi_args[phi->extra + other]);
        }
    }
    bool is_extreme = false;
    for (uint32_t i = 0; i < twin.n; i++) {
        is_extreme = is_extreme || mx_opt_is_extreme(block, twin.from[i][0], twin.from[i][1]);
    }
    twin.is_ok = is_ok && is_extreme && o->nphi_args + MX_OPT_PICKS * MX_OPT_PREDS <= MX_OPT_PHI_ARGS;
    return twin;
}

uint32_t mx_opt_twin_val(const mx_opt_twin_t *twin, uint32_t x, uint32_t y) {
    if (x == y) {
        return x;
    } else {
        uint32_t i = 0;
        while (twin->from[i][0] != x || twin->from[i][1] != y) {
            i += 1;
        }
        return twin->to[i];
    }
}

void mx_opt_merge(mx_opt_t *o, uint32_t b, mx_opt_twin_t *twin) {
    mx_opt_block_t *block = &o->blocks[b];
    uint32_t arm = block->succs[twin->arm];
    uint32_t rest = block->succs[twin->arm ^ 1];
    const mx_opt_block_t *x = &o->blocks[arm];
    mx_opt_block_t *y = &o->blocks[rest];
    o->cur = b;
    for (uint32_t v = 1; v < o->nvals; v++) {
        if (o->vals[v].block == arm) {
            o->vals[v].block = b;
        } else if (o->vals[v].block == rest) {
            o->vals[v].block = y->idom;
        }
    }
    for (uint32_t i = 0; i < twin->n; i++) {
        uint32_t v = twin->from[i][1];
        uint32_t pick = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SELECT, .cc = block->cc, .a = block->a, .b = block->b, .c = twin->from[i][twin->arm], .d = twin->from[i][twin->arm ^ 1], .kind = MX_KIND_INT });
        if (y->npreds == 1) {
            twin->to[i] = pick;
        } else {
            uint32_t at = o->nphi_args;
            o->nphi_args += y->npreds;
            for (uint32_t p = 0; p < y->npreds; p++) {
                o->phi_args[at + p] = v;
                if (y->preds[p] == b) {
                    o->phi_args[at + p] = pick;
                }
            }
            twin->to[i] = mx_opt_pin(o, rest, (mx_opt_val_t) { .op = MX_OPT_OP_PHI, .extra = at, .kind = MX_KIND_INT }, 0);
        }
    }
    for (uint32_t s = 0; s < 2; s++) {
        const mx_opt_block_t *to = &o->blocks[y->succs[s]];
        uint32_t from = mx_opt_pred_at(to, arm);
        uint32_t other = mx_opt_pred_at(to, rest);
        for (uint32_t n = 0; n < to->vals.len; n++) {
            const mx_opt_val_t *phi = &o->vals[to->vals.ptr[n]];
            if (phi->op == MX_OPT_OP_PHI) {
                o->phi_args[phi->extra + other] = mx_opt_twin_val(twin, o->phi_args[phi->extra + from], o->phi_args[phi->extra + other]);
            }
        }
        mx_opt_drop_pred(o, y->succs[s], from);
    }
    y->a = mx_opt_twin_val(twin, x->a, y->a);
    y->b = mx_opt_twin_val(twin, x->b, y->b);
    block->term = MX_OPT_TERM_JUMP;
    block->nsuccs = 1;
    block->succs[0] = rest;
    block->a = 0;
    block->b = 0;
}

void mx_opt_flatten(mx_opt_t *o) {
    bool is_changed = false;
    for (uint32_t i = o->norder; i > 0 && !o->is_bad; i--) {
        uint32_t b = o->order[i - 1];
        mx_opt_diamond_t d = mx_opt_diamond_of(o, b);
        mx_opt_twin_t twin = mx_opt_twin_of(o, b);
        if (d.is_ok) {
            mx_opt_convert(o, b, &d);
        } else if (twin.is_ok) {
            mx_opt_merge(o, b, &twin);
        }
        if (d.is_ok || twin.is_ok) {
            mx_opt_resolve(o);
            is_changed = true;
        }
    }
    if (is_changed && !o->is_bad) {
        mx_opt_flow(o);
        mx_opt_loops(o);
    }
}

bool mx_opt_is_used_past(const mx_opt_t *o, uint32_t v, uint32_t b) {
    for (uint32_t w = 1; w < o->nvals; w++) {
        const mx_opt_val_t *val = &o->vals[w];
        if (val->same == 0 && (val->a == v || val->b == v || val->c == v || val->d == v)) {
            return true;
        }
    }
    for (uint32_t i = 0; i < o->nphi_args; i++) {
        if (o->phi_args[i] == v) {
            return true;
        }
    }
    for (uint32_t i = 0; i < o->nitems; i++) {
        if (o->items[i].val == v) {
            return true;
        }
    }
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        if (o->order[i] != b && (block->a == v || block->b == v)) {
            return true;
        }
    }
    return false;
}

uint32_t mx_opt_taken(const mx_opt_t *o, uint32_t b, uint32_t p) {
    const mx_opt_block_t *block = &o->blocks[b];
    uint32_t v = o->phi_args[o->vals[block->a].extra + p];
    return (uint32_t)!mx_opt_holds(block->cc, o->vals[v].imm, o->vals[block->b].imm);
}

bool mx_opt_can_thread(const mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    const mx_opt_val_t *test = &o->vals[block->a];
    bool is_test = block->term == MX_OPT_TERM_BR && block->nsuccs == 2 && (block->cc == MX_X64_CC_E || block->cc == MX_X64_CC_NE);
    if (!is_test || block->is_head || block->is_pre || block->npreds < 2 || test->op != MX_OPT_OP_PHI || test->block != b || o->vals[block->b].op != MX_OPT_OP_CONST || block->succs[0] == block->succs[1]) {
        return false;
    }
    uint32_t counts[2] = {};
    for (uint32_t p = 0; p < block->npreds; p++) {
        const mx_opt_block_t *from = &o->blocks[block->preds[p]];
        if (from->term != MX_OPT_TERM_JUMP || from->nsuccs != 1 || o->vals[o->phi_args[test->extra + p]].op != MX_OPT_OP_CONST) {
            return false;
        }
        counts[mx_opt_taken(o, b, p)] += 1;
    }
    for (uint32_t s = 0; s < 2; s++) {
        uint32_t to = block->succs[s];
        if (counts[s] == 0 || (to != MX_OPT_EXIT && (o->blocks[to].is_head || o->blocks[to].is_pre || o->blocks[to].npreds + counts[s] > MX_OPT_PREDS))) {
            return false;
        }
    }
    for (uint32_t n = 0; n < block->vals.len; n++) {
        uint32_t v = block->vals.ptr[n];
        if (o->vals[v].op != MX_OPT_OP_PHI || mx_opt_is_used_past(o, v, b)) {
            return false;
        }
    }
    return o->nphi_args + 2 * MX_OPT_PREDS * MX_OPT_REGS <= MX_OPT_PHI_ARGS;
}

void mx_opt_take_pred(mx_opt_t *o, uint32_t to, uint32_t b, uint32_t from, bool is_first) {
    mx_opt_block_t *block = &o->blocks[to];
    uint32_t at = mx_opt_pred_at(block, b);
    if (is_first) {
        block->preds[at] = from;
    } else {
        for (uint32_t n = 0; n < block->vals.len; n++) {
            mx_opt_val_t *phi = &o->vals[block->vals.ptr[n]];
            if (phi->op == MX_OPT_OP_PHI) {
                memcpy(&o->phi_args[o->nphi_args], &o->phi_args[phi->extra], sizeof(uint32_t) * block->npreds);
                o->phi_args[o->nphi_args + block->npreds] = o->phi_args[phi->extra + at];
                phi->extra = o->nphi_args;
                o->nphi_args += block->npreds + 1;
            }
        }
        block->preds[block->npreds] = from;
        block->npreds += 1;
    }
}

void mx_opt_thread(mx_opt_t *o) {
    bool is_changed = false;
    for (uint32_t i = 0; i < o->norder; i++) {
        uint32_t b = o->order[i];
        if (mx_opt_can_thread(o, b)) {
            mx_opt_block_t *block = &o->blocks[b];
            for (uint32_t s = 0; s < 2; s++) {
                uint32_t to = block->succs[s];
                uint32_t left = 0;
                for (uint32_t p = 0; p < block->npreds; p++) {
                    left += (uint32_t)(mx_opt_taken(o, b, p) == s);
                }
                for (uint32_t p = 0; p < block->npreds; p++) {
                    mx_opt_block_t *from = &o->blocks[block->preds[p]];
                    if (mx_opt_taken(o, b, p) == s) {
                        left -= 1;
                        from->succs[0] = to;
                        from->snaps[0] = block->snaps[s];
                        if (to != MX_OPT_EXIT) {
                            mx_opt_take_pred(o, to, b, block->preds[p], left == 0);
                        }
                    }
                }
            }
            block->vals.len = 0;
            block->npreds = 0;
            block->nsuccs = 0;
            is_changed = true;
        }
    }
    if (is_changed) {
        mx_opt_flow(o);
        mx_opt_loops(o);
    }
}

void mx_opt_passes(mx_opt_t *o) {
    uint32_t depth = 0;
    for (uint32_t i = 0; i < o->norder; i++) {
        if (o->blocks[o->order[i]].depth > depth) {
            depth = o->blocks[o->order[i]].depth;
        }
    }
    while (depth > 0) {
        for (uint32_t i = 0; i < o->norder && !o->is_bad; i++) {
            uint32_t h = o->order[i];
            if (o->blocks[h].is_head && o->blocks[h].depth == depth) {
                mx_opt_bounds(o, h);
            }
        }
        depth -= 1;
    }
    mx_opt_resolve(o);
    for (uint32_t i = o->norder; i > 0 && !o->is_bad; i--) {
        uint32_t h = o->order[i - 1];
        if (o->blocks[h].is_head && mx_opt_carry(o, h)) {
            mx_opt_resolve(o);
        }
    }
    mx_opt_thread(o);
    mx_opt_flatten(o);
    if (o->has_mask) {
        o->is_early = o->has_left && o->has_right;
        mx_opt_mark_all(o);
        o->is_early = false;
        mx_opt_narrow(o);
    } else {
        for (uint32_t v = 1; v < o->nvals; v++) {
            o->vals[v].is_full = true;
        }
    }
    mx_opt_address(o);
}

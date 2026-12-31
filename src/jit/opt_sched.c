
#include "opt.h"

void mx_opt_mark(mx_opt_t *o, uint32_t v) {
    mx_opt_val_t *val = &o->vals[v];
    if (v != 0 && !val->is_live) {
        val->is_live = true;
        mx_opt_mark(o, val->a);
        mx_opt_mark(o, val->b);
        mx_opt_mark(o, val->c);
        mx_opt_mark(o, val->d);
        for (uint32_t p = 0; val->op == MX_OPT_OP_PHI && p < o->blocks[val->block].npreds; p++) {
            mx_opt_mark(o, o->phi_args[val->extra + p]);
        }
        if (mx_opt_has_snap(val->op) || (val->op == MX_OPT_OP_ALOAD && o->is_early)) {
            mx_opt_mark_snap(o, val->snap);
        }
    }
}

void mx_opt_mark_snap(mx_opt_t *o, uint32_t snap) {
    const mx_opt_snap_t *s = &o->snaps[snap];
    for (uint32_t i = 0; i < s->n; i++) {
        mx_opt_mark(o, o->items[s->first + i].val);
    }
}

bool mx_opt_is_check(mx_opt_op_t op) {
    bool is_kind = op == MX_OPT_OP_UPVAL || op == MX_OPT_OP_GNUM || op == MX_OPT_OP_GSLOT || op == MX_OPT_OP_GCHAIN || op == MX_OPT_OP_GMATH;
    bool is_whole = op == MX_OPT_OP_GFLOOR || op == MX_OPT_OP_GWHOLE;
    return is_kind || is_whole || (mx_opt_is_guard(op) && !mx_opt_has_result(op));
}

void mx_opt_mark_all(mx_opt_t *o) {
    for (uint32_t v = 0; v < o->nvals; v++) {
        o->vals[v].is_live = false;
    }
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        for (uint32_t n = 0; n < block->vals.len; n++) {
            mx_opt_op_t op = o->vals[block->vals.ptr[n]].op;
            if (mx_opt_is_effect(op) || mx_opt_is_check(op)) {
                mx_opt_mark(o, block->vals.ptr[n]);
            }
        }
        mx_opt_mark(o, block->a);
        mx_opt_mark(o, block->b);
        if (block->is_head) {
            mx_opt_mark_snap(o, block->poll);
        }
        for (uint32_t s = 0; s < block->nsuccs; s++) {
            if (block->succs[s] == MX_OPT_EXIT) {
                mx_opt_mark_snap(o, block->snaps[s]);
            }
        }
    }
}

void mx_opt_use_at(mx_opt_t *o, uint32_t v, uint32_t b) {
    if (mx_opt_is_floating(&o->vals[v])) {
        uint32_t a = o->late[v];
        if (a == MX_OPT_EXIT) {
            a = b;
        }
        while (a != b) {
            if (o->blocks[a].order > o->blocks[b].order) {
                a = o->blocks[a].idom;
            } else {
                b = o->blocks[b].idom;
            }
        }
        o->late[v] = a;
    }
}

void mx_opt_use_snap(mx_opt_t *o, uint32_t snap, uint32_t b) {
    const mx_opt_snap_t *s = &o->snaps[snap];
    for (uint32_t i = 0; i < s->n; i++) {
        mx_opt_use_at(o, o->items[s->first + i].val, b);
    }
}

void mx_opt_use_inputs(mx_opt_t *o, const mx_opt_val_t *val, uint32_t b) {
    mx_opt_use_at(o, val->a, b);
    mx_opt_use_at(o, val->b, b);
    mx_opt_use_at(o, val->c, b);
    mx_opt_use_at(o, val->d, b);
}

void mx_opt_list_node(mx_opt_t *o, mx_opt_list_t *line, uint32_t v, uint32_t b) {
    mx_opt_val_t *val = &o->vals[v];
    if (!val->is_listed && val->block == b && val->op >= MX_OPT_OP_ADD) {
        val->is_listed = true;
        mx_opt_list_node(o, line, val->a, b);
        mx_opt_list_node(o, line, val->b, b);
        mx_opt_list_node(o, line, val->c, b);
        mx_opt_list_node(o, line, val->d, b);
        if (mx_opt_has_snap(val->op)) {
            const mx_opt_snap_t *s = &o->snaps[val->snap];
            for (uint32_t i = 0; i < s->n; i++) {
                mx_opt_list_node(o, line, o->items[s->first + i].val, b);
            }
        }
        mx_opt_list_push(line, v);
    }
}

void mx_opt_place(mx_opt_t *o, uint32_t *floats) {
    for (uint32_t i = 0; i < o->norder; i++) {
        uint32_t b = o->order[i];
        const mx_opt_block_t *block = &o->blocks[b];
        for (uint32_t n = 0; n < block->vals.len; n++) {
            const mx_opt_val_t *val = &o->vals[block->vals.ptr[n]];
            if (val->op == MX_OPT_OP_PHI && val->is_live) {
                for (uint32_t p = 0; p < block->npreds; p++) {
                    mx_opt_use_at(o, o->phi_args[val->extra + p], block->preds[p]);
                }
            } else if (val->is_live) {
                mx_opt_use_inputs(o, val, b);
            }
            if (mx_opt_has_snap(val->op) && val->is_live) {
                mx_opt_use_snap(o, val->snap, b);
            }
        }
        mx_opt_use_at(o, block->a, b);
        mx_opt_use_at(o, block->b, b);
        if (block->is_head) {
            mx_opt_use_snap(o, block->poll, block->pre);
        }
        for (uint32_t s = 0; s < block->nsuccs; s++) {
            if (block->succs[s] == MX_OPT_EXIT) {
                mx_opt_use_snap(o, block->snaps[s], b);
            }
        }
    }
    uint32_t nranked = 0;
    for (uint32_t v = 1; v < o->nvals; v++) {
        nranked = mx_opt_rank(o, v, nranked);
    }
    for (uint32_t i = nranked; i > 0; i--) {
        uint32_t v = o->ranked[i - 1];
        mx_opt_val_t *val = &o->vals[v];
        uint32_t early = val->block;
        uint32_t at = o->late[v];
        uint32_t best = at;
        while (at != early && at != 0) {
            at = o->blocks[at].idom;
            if (o->blocks[at].depth < o->blocks[best].depth) {
                best = at;
            }
        }
        val->block = best;
        val->next = floats[best];
        floats[best] = v;
        mx_opt_use_inputs(o, val, best);
    }
}

uint32_t mx_opt_rank(mx_opt_t *o, uint32_t v, uint32_t n) {
    mx_opt_val_t *val = &o->vals[v];
    if (val->is_ranked || !val->is_live || val->same != 0 || !mx_opt_is_floating(val)) {
        return n;
    } else {
        val->is_ranked = true;
        n = mx_opt_rank(o, val->a, n);
        n = mx_opt_rank(o, val->b, n);
        n = mx_opt_rank(o, val->c, n);
        n = mx_opt_rank(o, val->d, n);
        o->ranked[n] = v;
        return n + 1;
    }
}

bool mx_opt_aliases(const mx_opt_t *o, uint32_t load, uint32_t store) {
    const mx_opt_val_t *l = &o->vals[load];
    const mx_opt_val_t *s = &o->vals[store];
    if (l->op == MX_OPT_OP_ALOAD) {
        return s->op == MX_OPT_OP_APPEND || (s->op == MX_OPT_OP_ASTORE && s->kind == l->kind);
    } else {
        return s->op == MX_OPT_OP_SSTORE && s->imm == l->imm;
    }
}

void mx_opt_count_snap(const mx_opt_t *o, uint32_t snap, uint32_t *counts) {
    const mx_opt_snap_t *s = &o->snaps[snap];
    for (uint32_t i = 0; i < s->n; i++) {
        counts[o->items[s->first + i].val] += 1;
    }
}

void mx_opt_count(const mx_opt_t *o, uint32_t *counts) {
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        for (uint32_t n = 0; n < block->vals.len; n++) {
            const mx_opt_val_t *val = &o->vals[block->vals.ptr[n]];
            counts[val->a] += 1;
            counts[val->b] += 1;
            counts[val->c] += 1;
            counts[val->d] += 1;
            for (uint32_t p = 0; val->op == MX_OPT_OP_PHI && p < block->npreds; p++) {
                counts[o->phi_args[val->extra + p]] += 1;
            }
            if (mx_opt_has_snap(val->op)) {
                mx_opt_count_snap(o, val->snap, counts);
            }
        }
        counts[block->a] += 1;
        counts[block->b] += 1;
        if (block->is_head) {
            mx_opt_count_snap(o, block->poll, counts);
        }
        for (uint32_t s = 0; s < block->nsuccs; s++) {
            if (block->succs[s] == MX_OPT_EXIT) {
                mx_opt_count_snap(o, block->snaps[s], counts);
            }
        }
    }
}

bool mx_opt_can_fold(const mx_opt_t *o, const mx_opt_val_t *user, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    bool is_load = mx_opt_is_load(val->op);
    if (val->op == MX_OPT_OP_SHL) {
        return user->op == MX_OPT_OP_ADD && (val->is_full || !user->is_full) && mx_opt_is_const(o, val->b) && o->vals[val->b].imm >= 1 && o->vals[val->b].imm <= 3;
    } else if (val->op == MX_OPT_OP_NOT) {
        return o->has_bmi && user->op == MX_OPT_OP_AND && (val->is_full || !user->is_full);
    } else if (is_load && val->kind == MX_KIND_FLOAT) {
        return user->op >= MX_OPT_OP_FADD && user->op <= MX_OPT_OP_FDIV;
    } else {
        return is_load && val->kind == MX_KIND_INT && user->op >= MX_OPT_OP_ADD && user->op <= MX_OPT_OP_XOR;
    }
}

void mx_opt_sink(mx_opt_t *o, uint32_t b, const uint32_t *counts) {
    mx_opt_list_t *list = &o->blocks[b].vals;
    for (uint32_t i = list->len; i > 0; i--) {
        uint32_t v = list->ptr[i - 1];
        bool is_load = mx_opt_is_load(o->vals[v].op) || o->vals[v].op == MX_OPT_OP_BLOAD;
        if (counts[v] == 1 && (is_load || o->vals[v].op == MX_OPT_OP_SHL || o->vals[v].op == MX_OPT_OP_NOT)) {
            uint32_t at = i;
            bool is_blocked = false;
            while (at < list->len && o->vals[list->ptr[at]].a != v && o->vals[list->ptr[at]].b != v && !is_blocked) {
                is_blocked = mx_opt_is_load(o->vals[v].op) && mx_opt_aliases(o, v, list->ptr[at]);
                at += 1;
            }
            if (at < list->len && !is_blocked && o->vals[list->ptr[at]].op != MX_OPT_OP_PHI) {
                mx_opt_val_t *user = &o->vals[list->ptr[at]];
                for (uint32_t k = i - 1; k + 1 < at && is_load; k++) {
                    list->ptr[k] = list->ptr[k + 1];
                }
                if (is_load) {
                    list->ptr[at - 1] = v;
                }
                if (user->a == v && mx_opt_commutes(user->op) && !mx_opt_is_const(o, user->b) && !o->vals[user->b].is_folded) {
                    user->a = user->b;
                    user->b = v;
                }
                o->vals[v].is_folded = user->b == v && mx_opt_can_fold(o, user, v);
            }
        }
    }
}

bool mx_opt_is_clear(const mx_opt_t *o, const mx_opt_list_t *list, uint32_t load, uint32_t to) {
    for (uint32_t i = to; i > 0; i--) {
        if (list->ptr[i - 1] == load) {
            return true;
        } else if (mx_opt_aliases(o, load, list->ptr[i - 1])) {
            return false;
        }
    }
    return false;
}

bool mx_opt_is_simple_load(const mx_opt_t *o, uint32_t v, uint32_t b, const uint32_t *counts) {
    const mx_opt_val_t *val = &o->vals[v];
    return mx_opt_is_load(val->op) && val->kind == MX_KIND_INT && counts[v] == 1 && val->block == b;
}

void mx_opt_fold_store(mx_opt_t *o, uint32_t b, const uint32_t *counts) {
    const mx_opt_list_t *list = &o->blocks[b].vals;
    for (uint32_t i = 0; i < list->len; i++) {
        const mx_opt_val_t *store = &o->vals[list->ptr[i]];
        uint32_t v = 0;
        if (store->op == MX_OPT_OP_SSTORE) {
            v = store->b;
        } else if (store->op == MX_OPT_OP_ASTORE) {
            v = store->c;
        }
        mx_opt_val_t *alu = &o->vals[v];
        bool is_alu = alu->op == MX_OPT_OP_ADD || (alu->op >= MX_OPT_OP_AND && alu->op <= MX_OPT_OP_XOR) || alu->op == MX_OPT_OP_SUB;
        if (v != 0 && is_alu && counts[v] == 1 && alu->block == b && alu->is_full) {
            uint32_t load = alu->a;
            uint32_t other = alu->b;
            if (!mx_opt_is_simple_load(o, load, b, counts) && alu->op != MX_OPT_OP_SUB) {
                load = alu->b;
                other = alu->a;
            }
            mx_opt_val_t *l = &o->vals[load];
            bool is_same = l->a == store->a && (store->op == MX_OPT_OP_SSTORE || (l->b == store->b && l->imm == store->imm)) && (store->op == MX_OPT_OP_ASTORE || l->extra == store->extra);
            bool is_plain = !o->vals[other].is_folded && (l->op == MX_OPT_OP_SLOAD) == (store->op == MX_OPT_OP_SSTORE);
            if (is_same && is_plain && mx_opt_is_simple_load(o, load, b, counts) && mx_opt_is_clear(o, list, load, i)) {
                alu->a = other;
                alu->b = load;
                alu->is_folded = true;
                l->is_folded = true;
            }
        }
    }
}

void mx_opt_fold_test(mx_opt_t *o, uint32_t b, const uint32_t *counts) {
    mx_opt_block_t *block = &o->blocks[b];
    if (block->term == MX_OPT_TERM_BR) {
        bool is_left = mx_opt_is_simple_load(o, block->a, b, counts) && mx_opt_is_clear(o, &block->vals, block->a, block->vals.len);
        bool is_right = mx_opt_is_simple_load(o, block->b, b, counts) && mx_opt_is_clear(o, &block->vals, block->b, block->vals.len);
        const mx_opt_val_t *y = &o->vals[block->b];
        if (is_right) {
            o->vals[block->b].is_folded = true;
        } else if (is_left && y->op == MX_OPT_OP_CONST && mx_jit_fits32(y->imm)) {
            o->vals[block->a].is_folded = true;
        } else if (is_left && y->op != MX_OPT_OP_CONST) {
            uint32_t swap = block->a;
            block->a = block->b;
            block->b = swap;
            if (block->cc == MX_X64_CC_L || block->cc == MX_X64_CC_G) {
                block->cc = block->cc ^ (MX_X64_CC_L ^ MX_X64_CC_G);
            } else if (block->cc == MX_X64_CC_LE || block->cc == MX_X64_CC_GE) {
                block->cc = block->cc ^ (MX_X64_CC_LE ^ MX_X64_CC_GE);
            } else if (block->cc == MX_X64_CC_B || block->cc == MX_X64_CC_A) {
                block->cc = block->cc ^ (MX_X64_CC_B ^ MX_X64_CC_A);
            }
            o->vals[block->b].is_folded = true;
        }
    }
}

void mx_opt_fold_pair(mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    uint32_t at = block->vals.len;
    while (at > 0 && mx_opt_is_floating(&o->vals[block->vals.ptr[at - 1]])) {
        at -= 1;
    }
    if (at > 0 && block->term == MX_OPT_TERM_BR && block->cc == MX_X64_CC_E) {
        uint32_t v = block->vals.ptr[at - 1];
        mx_opt_val_t *val = &o->vals[v];
        if (val->op == MX_OPT_OP_GPAIR && val->a == block->a && val->b == block->b) {
            for (uint32_t i = at; i < block->vals.len; i++) {
                block->vals.ptr[i - 1] = block->vals.ptr[i];
            }
            block->vals.ptr[block->vals.len - 1] = v;
            val->is_folded = true;
        }
    }
}

void mx_opt_schedule(mx_opt_t *o) {
    uint32_t floats[MX_OPT_BLOCKS] = {};
    mx_opt_mark_all(o);
    memset(o->late, 0xff, sizeof(uint32_t) * o->nvals);
    mx_opt_place(o, floats);
    for (uint32_t i = 0; i < o->norder; i++) {
        uint32_t b = o->order[i];
        mx_opt_list_t pins = o->blocks[b].vals;
        mx_opt_list_t line = o->spare;
        line.len = 0;
        for (uint32_t n = 0; n < pins.len; n++) {
            uint32_t v = pins.ptr[n];
            if (o->vals[v].is_live && o->vals[v].op == MX_OPT_OP_PHI) {
                mx_opt_list_push(&line, v);
            } else if (o->vals[v].is_live) {
                mx_opt_list_node(o, &line, v, b);
            }
        }
        for (uint32_t v = floats[b]; v != 0; v = o->vals[v].next) {
            mx_opt_list_node(o, &line, v, b);
        }
        o->blocks[b].vals = line;
        o->spare = pins;
    }
    memset(o->late, 0, sizeof(uint32_t) * o->nvals);
    mx_opt_count(o, o->late);
    for (uint32_t i = 0; i < o->norder; i++) {
        mx_opt_sink(o, o->order[i], o->late);
        mx_opt_fold_store(o, o->order[i], o->late);
        mx_opt_fold_test(o, o->order[i], o->late);
        mx_opt_fold_pair(o, o->order[i]);
    }
}

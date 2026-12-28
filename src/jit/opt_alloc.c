
#include "opt.h"

uint32_t mx_opt_class(const mx_opt_t *o, uint32_t v) {
    while (o->class_of[v] != v) {
        v = o->class_of[v];
    }
    return v;
}

bool mx_opt_has_result(mx_opt_op_t op) {
    return !mx_opt_is_effect(op) && (!mx_opt_is_guard(op) || (op >= MX_OPT_OP_UPVAL && op <= MX_OPT_OP_GCHAIN));
}

bool mx_opt_is_placed(const mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    if (v == 0 || val->is_folded) {
        return false;
    } else if (val->op == MX_OPT_OP_CONST) {
        return val->kind != MX_KIND_FLOAT && !mx_jit_fits32(val->imm) && val->imm > MX_OPT_U32;
    } else {
        return true;
    }
}

void mx_opt_live_set(mx_opt_t *o, uint32_t v, uint32_t point) {
    o->live[(size_t)v * o->nwords + point / 64] |= UINT64_C(1) << (point % 64);
}

void mx_opt_live_fill(mx_opt_t *o, uint32_t v, uint32_t from, uint32_t to) {
    uint64_t *live = o->live + (size_t)v * o->nwords;
    while (from < to) {
        uint32_t w = from / 64;
        uint64_t bits = UINT64_MAX << (from % 64);
        if (to < (w + 1) * 64) {
            bits &= (UINT64_C(1) << (to % 64)) - 1;
        }
        live[w] |= bits;
        from = (w + 1) * 64;
    }
}

bool mx_opt_live_test(const mx_opt_t *o, uint32_t v, uint32_t point) {
    return ((o->live[(size_t)v * o->nwords + point / 64] >> (point % 64)) & 1) != 0;
}

bool mx_opt_overlaps(const mx_opt_t *o, uint32_t a, uint32_t b) {
    const uint64_t *x = o->live + (size_t)a * o->nwords;
    const uint64_t *y = o->live + (size_t)b * o->nwords;
    for (uint32_t w = 0; w < o->nwords; w++) {
        if ((x[w] & y[w]) != 0) {
            return true;
        }
    }
    return false;
}

void mx_opt_live_in(mx_opt_t *o, uint32_t v, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    for (uint32_t p = 0; p < block->npreds; p++) {
        uint32_t from = block->preds[p];
        if (!mx_opt_live_test(o, v, o->blocks[from].end)) {
            mx_opt_live_use(o, v, from, o->blocks[from].end + 1);
        }
    }
}

void mx_opt_live_use(mx_opt_t *o, uint32_t v, uint32_t b, uint32_t point) {
    if (mx_opt_is_placed(o, v)) {
        const mx_opt_block_t *block = &o->blocks[b];
        uint32_t def;
        bool is_local = o->vals[v].block == b;
        if (is_local) {
            def = o->vals[v].extra_point;
        } else {
            def = block->start;
        }
        bool is_known = !is_local && point > def && mx_opt_live_test(o, v, def);
        mx_opt_live_fill(o, v, def, point);
        if (!is_local && !is_known) {
            mx_opt_live_set(o, v, def);
            mx_opt_live_in(o, v, b);
        }
    }
}

void mx_opt_live_snap(mx_opt_t *o, uint32_t snap, uint32_t b, uint32_t point) {
    const mx_opt_snap_t *s = &o->snaps[snap];
    for (uint32_t i = 0; i < s->n; i++) {
        const mx_opt_item_t *item = &o->items[s->first + i];
        const mx_opt_val_t *val = &o->vals[item->val];
        if (val->op != MX_OPT_OP_PARAM || val->imm != item->reg) {
            mx_opt_live_use(o, item->val, b, point);
        }
    }
}

uint32_t mx_opt_reads(const mx_opt_t *o, const mx_opt_val_t *val, uint32_t *reads) {
    const mx_opt_val_t *by = &o->vals[val->b];
    bool has_deps = !mx_opt_is_load(val->op) && val->op != MX_OPT_OP_BLOAD && val->op != MX_OPT_OP_KLOAD && val->op != MX_OPT_OP_SBUF && val->op != MX_OPT_OP_DIV && val->op != MX_OPT_OP_MOD && val->op != MX_OPT_OP_SHL && val->op != MX_OPT_OP_SHR && val->op != MX_OPT_OP_SSTORE && val->op != MX_OPT_OP_GCMP && val->op != MX_OPT_OP_GELEM;
    uint32_t n = 2;
    reads[0] = val->a;
    reads[1] = val->b;
    if (by->is_folded) {
        reads[n] = by->a;
        reads[n + 1] = by->b;
        n += 2;
    }
    if (has_deps) {
        reads[n] = val->c;
        n += 1;
    }
    if (val->op == MX_OPT_OP_ASTORE && o->vals[val->c].is_folded) {
        reads[n] = o->vals[val->c].a;
        n += 1;
    }
    if (has_deps && val->op != MX_OPT_OP_ASTORE) {
        reads[n] = val->d;
        n += 1;
    }
    return n;
}

void mx_opt_liveness(mx_opt_t *o) {
    for (uint32_t i = 0; i < o->norder; i++) {
        uint32_t b = o->order[i];
        const mx_opt_block_t *block = &o->blocks[b];
        for (uint32_t n = 0; n < block->vals.len; n++) {
            uint32_t v = block->vals.ptr[n];
            const mx_opt_val_t *val = &o->vals[v];
            uint32_t point = val->extra_point;
            if (mx_opt_has_result(val->op) && !val->is_folded) {
                mx_opt_live_set(o, v, point);
            }
            if (val->op == MX_OPT_OP_PHI) {
                for (uint32_t p = 0; p < block->npreds; p++) {
                    mx_opt_live_use(o, o->phi_args[val->extra + p], block->preds[p], o->blocks[block->preds[p]].end + 1);
                }
            } else {
                uint32_t reads[MX_OPT_READS];
                uint32_t nreads = mx_opt_reads(o, val, reads);
                for (uint32_t r = 0; r < nreads; r++) {
                    mx_opt_live_use(o, reads[r], b, point);
                }
                if (mx_opt_has_snap(val->op)) {
                    mx_opt_live_snap(o, val->snap, b, point);
                }
            }
        }
        uint32_t tests[2] = { block->a, block->b };
        for (uint32_t t = 0; t < 2; t++) {
            const mx_opt_val_t *test = &o->vals[tests[t]];
            mx_opt_live_use(o, tests[t], b, block->end + 1);
            if (test->is_folded) {
                mx_opt_live_use(o, test->a, b, block->end + 1);
                mx_opt_live_use(o, test->b, b, block->end + 1);
            }
        }
        if (block->is_head) {
            mx_opt_live_snap(o, block->poll, b, block->start + 1);
        }
        for (uint32_t s = 0; s < block->nsuccs; s++) {
            if (block->succs[s] == MX_OPT_EXIT) {
                mx_opt_live_snap(o, block->snaps[s], b, block->end + 1);
            }
        }
    }
}

void mx_opt_join(mx_opt_t *o) {
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        for (uint32_t n = 0; n < block->vals.len; n++) {
            uint32_t v = block->vals.ptr[n];
            const mx_opt_val_t *val = &o->vals[v];
            for (uint32_t p = 0; val->op == MX_OPT_OP_PHI && p < block->npreds; p++) {
                uint32_t arg = o->phi_args[val->extra + p];
                uint32_t a = mx_opt_class(o, v);
                uint32_t b = mx_opt_class(o, arg);
                bool is_bank = (o->vals[arg].kind == MX_KIND_FLOAT) == (val->kind == MX_KIND_FLOAT);
                if (a != b && is_bank && mx_opt_is_placed(o, arg) && o->vals[arg].op != MX_OPT_OP_CONST && !mx_opt_overlaps(o, a, b)) {
                    o->class_of[b] = a;
                    for (uint32_t w = 0; w < o->nwords; w++) {
                        o->live[(size_t)a * o->nwords + w] |= o->live[(size_t)b * o->nwords + w];
                    }
                }
            }
        }
    }
}

void mx_opt_weigh(mx_opt_t *o, double *weights, uint32_t v, double by) {
    if (mx_opt_is_placed(o, v)) {
        weights[mx_opt_class(o, v)] += by;
    }
}

double mx_opt_share(const mx_opt_t *o, uint32_t b, double *shares) {
    const mx_opt_block_t *block = &o->blocks[b];
    double share = 0.0;
    for (uint32_t p = 0; p < block->npreds; p++) {
        const mx_opt_block_t *from = &o->blocks[block->preds[p]];
        bool is_split = from->nsuccs == 2 && from->succs[0] != MX_OPT_EXIT && from->succs[1] != MX_OPT_EXIT;
        if (from->order < block->order && from->depth > block->depth) {
            share += shares[from->loop];
        } else if (from->order < block->order && is_split) {
            share += shares[block->preds[p]] * 0.5;
        } else if (from->order < block->order) {
            share += shares[block->preds[p]];
        }
    }
    if (b == 0 || share > 1.0) {
        share = 1.0;
    }
    shares[b] = share;
    return share;
}

bool mx_opt_take(mx_opt_t *o, uint64_t *busy, uint32_t c) {
    uint64_t *live = o->live + (size_t)c * o->nwords;
    for (uint32_t w = 0; w < o->nwords; w++) {
        if ((busy[w] & live[w]) != 0) {
            return false;
        }
    }
    for (uint32_t w = 0; w < o->nwords; w++) {
        busy[w] |= live[w];
    }
    return true;
}

bool mx_opt_is_read(const mx_opt_t *o, uint32_t v) {
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        if (block->a == v || block->b == v) {
            return true;
        }
        for (uint32_t n = 0; n < block->vals.len; n++) {
            const mx_opt_val_t *val = &o->vals[block->vals.ptr[n]];
            if (val->a == v || val->b == v || val->c == v || val->d == v) {
                return true;
            }
        }
    }
    return false;
}

bool mx_opt_alloc(mx_opt_t *o) {
    static const mx_x64_reg_t pool[MX_OPT_NGPR] = { MX_X64_RSI, MX_X64_RDI, MX_X64_RBP, MX_X64_R8, MX_X64_R9, MX_X64_R10, MX_X64_R11, MX_X64_R13, MX_X64_R14, MX_X64_R15, MX_X64_RCX };
    uint32_t point = 0;
    for (uint32_t i = 0; i < o->norder; i++) {
        mx_opt_block_t *block = &o->blocks[o->order[i]];
        block->start = point;
        point += 1;
        for (uint32_t n = 0; n < block->vals.len; n++) {
            mx_opt_val_t *val = &o->vals[block->vals.ptr[n]];
            if (val->op == MX_OPT_OP_PHI) {
                val->extra_point = block->start;
            } else {
                val->extra_point = point;
                point += 1;
            }
        }
        block->end = point;
        point += 1;
    }
    if (point > MX_OPT_POINTS) {
        return false;
    }
    o->npoints = point;
    o->nwords = (point + 63) / 64;
    o->live = mx_mem_calloc(sizeof(uint64_t) * o->nwords * o->nvals);
    o->class_of = mx_mem_alloc(sizeof(uint32_t) * o->nvals);
    o->locs = mx_mem_calloc(sizeof(mx_opt_loc_t) * o->nvals);
    for (uint32_t v = 0; v < o->nvals; v++) {
        o->class_of[v] = v;
        if (o->vals[v].op == MX_OPT_OP_CONST || o->vals[v].op == MX_OPT_OP_PARAM) {
            o->vals[v].block = 0;
            o->vals[v].extra_point = 0;
        }
    }
    mx_opt_liveness(o);
    mx_opt_join(o);
    uint32_t *hints = mx_mem_calloc(sizeof(uint32_t) * o->nvals);
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        for (uint32_t n = 0; n < block->vals.len; n++) {
            uint32_t v = block->vals.ptr[n];
            if (o->vals[v].op != MX_OPT_OP_PHI && mx_opt_has_result(o->vals[v].op) && mx_opt_is_placed(o, v) && mx_opt_is_placed(o, o->vals[v].a)) {
                hints[mx_opt_class(o, o->vals[v].a)] = v;
            }
        }
    }
    double shares[MX_OPT_BLOCKS] = {};
    double *weights = mx_mem_calloc(sizeof(double) * o->nvals);
    uint32_t *sorted = mx_mem_alloc(sizeof(uint32_t) * o->nvals);
    uint32_t *sizes = mx_mem_calloc(sizeof(uint32_t) * o->nvals);
    for (uint32_t i = 0; i < o->norder; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        double by = mx_opt_share(o, o->order[i], shares);
        for (uint32_t d = 0; d < block->depth; d++) {
            by *= 8.0;
        }
        for (uint32_t n = 0; n < block->vals.len; n++) {
            const mx_opt_val_t *val = &o->vals[block->vals.ptr[n]];
            mx_opt_weigh(o, weights, block->vals.ptr[n], by);
            if (val->op != MX_OPT_OP_PHI) {
                mx_opt_weigh(o, weights, val->a, by);
                mx_opt_weigh(o, weights, val->b, by);
            }
            if (val->op == MX_OPT_OP_SELECT || val->op == MX_OPT_OP_ASTORE || val->op == MX_OPT_OP_APPEND || val->op == MX_OPT_OP_USTORE || val->op == MX_OPT_OP_UPVAL) {
                mx_opt_weigh(o, weights, val->c, by);
                mx_opt_weigh(o, weights, val->d, by);
            }
        }
        mx_opt_weigh(o, weights, block->a, by);
        mx_opt_weigh(o, weights, block->b, by);
    }
    uint32_t nsorted = 0;
    for (uint32_t v = 1; v < o->nvals; v++) {
        uint32_t c = mx_opt_class(o, v);
        sizes[c] += 1;
        uint32_t len = 0;
        for (uint32_t w = 0; w < o->nwords && c == v; w++) {
            len += (uint32_t)__builtin_popcountll(o->live[(size_t)v * o->nwords + w]);
        }
        if (len != 0) {
            weights[v] /= (double)len;
            uint32_t at = nsorted;
            while (at > 0 && weights[sorted[at - 1]] < weights[v]) {
                sorted[at] = sorted[at - 1];
                at -= 1;
            }
            sorted[at] = v;
            nsorted += 1;
        }
    }
    uint64_t *busy = mx_mem_calloc(sizeof(uint64_t) * o->nwords * (MX_X64_R15 + 1 + MX_JIT_NXMM));
    uint32_t npool = MX_OPT_NGPR;
    if (o->has_shift) {
        npool -= 1;
    }
    bool is_ok = true;
    for (uint32_t i = 0; i < nsorted && is_ok; i++) {
        uint32_t c = sorted[i];
        mx_opt_loc_t loc = (mx_opt_loc_t) {};
        bool is_cell = o->vals[c].op == MX_OPT_OP_ONLY && sizes[c] == 1;
        if (is_cell && !mx_opt_is_read(o, c)) {
            loc.place = MX_OPT_PLACE_CELL;
        } else if (o->vals[c].kind == MX_KIND_FLOAT) {
            for (uint32_t x = 0; x < MX_JIT_NXMM && loc.place == MX_OPT_PLACE_NONE; x++) {
                if (mx_opt_take(o, busy + (size_t)o->nwords * (MX_X64_R15 + 1 + x), c)) {
                    loc = (mx_opt_loc_t) { .place = MX_OPT_PLACE_X, .at = x };
                }
            }
        } else {
            uint32_t from = mx_opt_class(o, o->vals[c].a);
            if (o->vals[c].op != MX_OPT_OP_PHI && o->locs[from].place == MX_OPT_PLACE_G && mx_opt_take(o, busy + (size_t)o->nwords * o->locs[from].at, c)) {
                loc = o->locs[from];
            }
            uint32_t to = mx_opt_class(o, hints[c]);
            if (loc.place == MX_OPT_PLACE_NONE && hints[c] != 0 && o->locs[to].place == MX_OPT_PLACE_G && mx_opt_take(o, busy + (size_t)o->nwords * o->locs[to].at, c)) {
                loc = o->locs[to];
            }
            for (uint32_t r = 0; r < npool && loc.place == MX_OPT_PLACE_NONE; r++) {
                if (mx_opt_take(o, busy + (size_t)o->nwords * pool[r], c)) {
                    loc = (mx_opt_loc_t) { .place = MX_OPT_PLACE_G, .at = pool[r] };
                }
            }
        }
        if (loc.place == MX_OPT_PLACE_NONE && o->vals[c].op == MX_OPT_OP_CONST) {
            loc.place = MX_OPT_PLACE_REMAT;
        } else if (loc.place == MX_OPT_PLACE_NONE && is_cell) {
            loc.place = MX_OPT_PLACE_CELL;
        } else if (loc.place == MX_OPT_PLACE_NONE && o->vals[c].op == MX_OPT_OP_PARAM && sizes[c] == 1) {
            loc = (mx_opt_loc_t) { .place = MX_OPT_PLACE_HOME, .at = (uint32_t)o->vals[c].imm };
        } else if (loc.place == MX_OPT_PLACE_NONE && o->nspills < MX_OPT_SPILLS) {
            loc = (mx_opt_loc_t) { .place = MX_OPT_PLACE_SPILL, .at = o->nspills };
            o->nspills += 1;
        } else if (loc.place == MX_OPT_PLACE_NONE) {
            is_ok = false;
        }
        o->locs[c] = loc;
    }
    mx_mem_free(busy);
    mx_mem_free(weights);
    mx_mem_free(hints);
    mx_mem_free(sorted);
    mx_mem_free(sizes);
    return is_ok;
}

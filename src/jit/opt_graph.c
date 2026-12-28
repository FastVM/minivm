
#include "opt.h"

uint32_t mx_opt_id(const mx_opt_t *o, uint32_t v) {
    while (o->vals[v].same != 0) {
        v = o->vals[v].same;
    }
    return v;
}

mx_opt_val_t *mx_opt_at(const mx_opt_t *o, uint32_t v) {
    return (mx_opt_val_t *)&o->vals[mx_opt_id(o, v)];
}

bool mx_opt_is_const(const mx_opt_t *o, uint32_t v) {
    return mx_opt_at(o, v)->op == MX_OPT_OP_CONST;
}

bool mx_opt_is_guard(mx_opt_op_t op) {
    return op >= MX_OPT_OP_UPVAL && op <= MX_OPT_OP_GFUNC;
}

bool mx_opt_is_load(mx_opt_op_t op) {
    return op == MX_OPT_OP_ALOAD || op == MX_OPT_OP_SLOAD;
}

bool mx_opt_is_effect(mx_opt_op_t op) {
    return op >= MX_OPT_OP_ASTORE && op <= MX_OPT_OP_BARRIER;
}

bool mx_opt_has_snap(mx_opt_op_t op) {
    return mx_opt_is_guard(op) || op == MX_OPT_OP_APPEND;
}

bool mx_opt_is_floating(const mx_opt_val_t *val) {
    return val->op >= MX_OPT_OP_ADD && val->op <= MX_OPT_OP_KLOAD && !val->is_pinned;
}

bool mx_opt_is_float(const mx_opt_t *o, uint32_t v) {
    return mx_opt_at(o, v)->kind == MX_KIND_FLOAT;
}

bool mx_opt_is_outside(const mx_opt_t *o, uint32_t v, uint32_t head) {
    return v == 0 || !mx_opt_in_loop(o, mx_opt_at(o, v)->block, head);
}

bool mx_opt_is_steady(const mx_opt_t *o, uint32_t b, uint32_t head) {
    const mx_opt_block_t *block = &o->blocks[head];
    for (uint32_t p = 0; p < block->npreds; p++) {
        if (mx_opt_in_loop(o, block->preds[p], head) && !mx_opt_dominates(o, b, block->preds[p])) {
            return false;
        }
    }
    return true;
}

bool mx_opt_commutes(mx_opt_op_t op) {
    return op == MX_OPT_OP_ADD || op == MX_OPT_OP_MUL || op == MX_OPT_OP_AND || op == MX_OPT_OP_OR || op == MX_OPT_OP_XOR;
}

void mx_opt_list_push(mx_opt_list_t *list, uint32_t v) {
    if (list->len == list->cap) {
        list->cap = list->cap * 2 + 16;
        list->ptr = mx_mem_realloc(list->ptr, sizeof(uint32_t) * list->cap);
    }
    list->ptr[list->len] = v;
    list->len += 1;
}

uint32_t mx_opt_new(mx_opt_t *o, const mx_opt_val_t *val) {
    if (o->nvals == MX_OPT_VALS) {
        o->is_bad = true;
        return 1;
    } else {
        o->vals[o->nvals] = *val;
        o->nvals += 1;
        return o->nvals - 1;
    }
}

uint32_t mx_opt_deeper(const mx_opt_t *o, uint32_t a, uint32_t b) {
    if (o->blocks[b].order > o->blocks[a].order) {
        return b;
    } else {
        return a;
    }
}

uint32_t mx_opt_early(const mx_opt_t *o, const mx_opt_val_t *val) {
    uint32_t b = mx_opt_deeper(o, o->vals[val->a].block, o->vals[val->b].block);
    b = mx_opt_deeper(o, b, o->vals[val->c].block);
    b = mx_opt_deeper(o, b, o->vals[val->d].block);
    if (val->op == MX_OPT_OP_GNUM) {
        b = mx_opt_deeper(o, b, o->vals[val->extra].block);
    }
    return mx_opt_deeper(o, b, o->vals[val->memory].block);
}

uint32_t mx_opt_bucket(const mx_opt_val_t *val) {
    uint64_t hash = val->imm * MX_VM_HASH_MULT + val->op;
    hash = (hash ^ val->a) * MX_VM_HASH_MULT;
    hash = (hash ^ (((uint64_t)val->b << 32) | val->c)) * MX_VM_HASH_MULT;
    hash = (hash ^ (((uint64_t)val->d << 32) | val->memory) ^ ((uint64_t)val->extra << 16) ^ val->kind ^ ((uint64_t)val->cc << 56)) * MX_VM_HASH_MULT;
    return (uint32_t)(hash >> 54);
}

_Static_assert(MX_OPT_BUCKETS == 1 << 10, "the bucket is the top ten bits of the hash");

bool mx_opt_is_same(const mx_opt_val_t *a, const mx_opt_val_t *b) {
    return a->op == b->op && a->a == b->a && a->b == b->b && a->c == b->c && a->d == b->d && a->memory == b->memory && a->imm == b->imm && a->extra == b->extra && a->kind == b->kind && a->cc == b->cc && a->same == 0;
}

bool mx_opt_is_shared(const mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    return val->op == MX_OPT_OP_CONST || o->blocks[val->block].loop != o->blocks[val->maker].loop || mx_opt_dominates(o, val->maker, o->cur);
}

uint32_t mx_opt_float_node(mx_opt_t *o, mx_opt_val_t val) {
    uint32_t bucket = mx_opt_bucket(&val);
    for (uint32_t v = o->buckets[bucket]; v != 0; v = o->vals[v].next) {
        if (mx_opt_is_same(&o->vals[v], &val) && mx_opt_is_shared(o, v)) {
            return v;
        }
    }
    val.maker = o->cur;
    val.block = mx_opt_early(o, &val);
    val.next = o->buckets[bucket];
    uint32_t v = mx_opt_new(o, &val);
    if (!o->is_bad) {
        o->buckets[bucket] = v;
    }
    return v;
}

uint32_t mx_opt_pin(mx_opt_t *o, uint32_t b, mx_opt_val_t val, uint32_t snap) {
    val.block = b;
    val.snap = snap;
    val.is_pinned = true;
    val.frame = o->frame;
    if (o->at != NULL) {
        val.site = o->at->block;
    }
    uint32_t v = mx_opt_new(o, &val);
    if (!o->is_bad) {
        mx_opt_list_push(&o->blocks[b].vals, v);
    }
    return v;
}

uint32_t mx_opt_find_pinned(const mx_opt_t *o, const mx_opt_val_t *val) {
    uint32_t v = o->buckets[mx_opt_bucket(val)];
    while (v != 0 && !(mx_opt_is_same(&o->vals[v], val) && mx_opt_dominates(o, o->vals[v].block, o->cur))) {
        v = o->vals[v].next;
    }
    return v;
}

bool mx_opt_is_sure(const mx_opt_t *o, const mx_opt_val_t *val) {
    return val->op == MX_OPT_OP_GFUNC && o->vals[val->a].op == MX_OPT_OP_ONLY;
}

uint32_t mx_opt_pinned_node(mx_opt_t *o, mx_opt_val_t val, bool is_checked) {
    uint32_t found = mx_opt_find_pinned(o, &val);
    if (found != 0) {
        o->nshared += 1;
        return found;
    }
    uint32_t bucket = mx_opt_bucket(&val);
    uint32_t early = mx_opt_early(o, &val);
    uint32_t b = o->cur;
    uint32_t h = o->blocks[b].loop;
    while (h != 0 && !mx_opt_in_loop(o, early, h) && (!is_checked || !o->is_careful || mx_opt_is_sure(o, &val) || mx_opt_is_steady(o, b, h))) {
        b = o->blocks[h].pre;
        h = o->blocks[b].loop;
    }
    uint32_t snap = 0;
    if (is_checked || (o->has_left && o->has_right)) {
        snap = mx_opt_snap_at(o, b);
    }
    val.next = o->buckets[bucket];
    uint32_t v = mx_opt_pin(o, b, val, snap);
    if (!o->is_bad) {
        o->buckets[bucket] = v;
    }
    return v;
}

uint32_t mx_opt_pinned_here(mx_opt_t *o, mx_opt_val_t val) {
    uint32_t found = mx_opt_find_pinned(o, &val);
    if (found != 0) {
        return found;
    }
    uint32_t bucket = mx_opt_bucket(&val);
    val.next = o->buckets[bucket];
    uint32_t v = mx_opt_pin(o, o->cur, val, mx_opt_snap_at(o, o->cur));
    if (!o->is_bad) {
        o->buckets[bucket] = v;
    }
    return v;
}

uint32_t mx_opt_const(mx_opt_t *o, uint64_t bits, mx_kind_t kind) {
    return mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_CONST, .imm = bits, .kind = kind });
}

uint32_t mx_opt_int(mx_opt_t *o, int64_t value) {
    return mx_opt_const(o, (uint64_t)value, MX_KIND_INT);
}

uint64_t mx_opt_fold(mx_opt_op_t op, uint64_t a, uint64_t b) {
    switch (op) {
        case MX_OPT_OP_ADD: {
            return a + b;
        }
        case MX_OPT_OP_SUB: {
            return a - b;
        }
        case MX_OPT_OP_MUL: {
            return a * b;
        }
        case MX_OPT_OP_AND: {
            return a & b;
        }
        case MX_OPT_OP_OR: {
            return a | b;
        }
        case MX_OPT_OP_XOR: {
            return a ^ b;
        }
        case MX_OPT_OP_SHL: {
            return (uint64_t)mx_num_shl((int64_t)a, (int64_t)b);
        }
        default: {
            return (uint64_t)mx_num_shr((int64_t)a, (int64_t)b);
        }
    }
}

bool mx_opt_holds(mx_x64_cc_t cc, uint64_t a, uint64_t b) {
    switch (cc) {
        case MX_X64_CC_B: {
            return a < b;
        }
        case MX_X64_CC_BE: {
            return a <= b;
        }
        case MX_X64_CC_E: {
            return a == b;
        }
        case MX_X64_CC_NE: {
            return a != b;
        }
        case MX_X64_CC_LE: {
            return (int64_t)a <= (int64_t)b;
        }
        case MX_X64_CC_GE: {
            return (int64_t)a >= (int64_t)b;
        }
        default: {
            return false;
        }
    }
}

uint32_t mx_opt_other(const mx_opt_val_t *val, uint32_t v) {
    if (val->a == v) {
        return val->b;
    } else {
        return val->a;
    }
}

uint32_t mx_opt_bin(mx_opt_t *o, mx_opt_op_t op, uint32_t a, uint32_t b) {
    a = mx_opt_id(o, a);
    b = mx_opt_id(o, b);
    bool is_left = mx_opt_is_const(o, a) && !mx_opt_is_const(o, b);
    bool is_late = a > b && !mx_opt_is_const(o, b);
    if (mx_opt_commutes(op) && (is_left || is_late)) {
        uint32_t swap = a;
        a = b;
        b = swap;
    }
    const mx_opt_val_t *x = &o->vals[a];
    const mx_opt_val_t *y = &o->vals[b];
    bool is_imm = y->op == MX_OPT_OP_CONST;
    bool is_chain = is_imm && x->op == op && mx_opt_is_const(o, x->b);
    if (x->op == MX_OPT_OP_CONST && is_imm) {
        return mx_opt_int(o, (int64_t)mx_opt_fold(op, x->imm, y->imm));
    } else if (op == MX_OPT_OP_SUB && is_imm) {
        return mx_opt_bin(o, MX_OPT_OP_ADD, a, mx_opt_int(o, (int64_t)(0 - y->imm)));
    } else if (op == MX_OPT_OP_SUB && a == b) {
        return mx_opt_int(o, 0);
    } else if (is_chain && (op == MX_OPT_OP_ADD || op == MX_OPT_OP_AND || op == MX_OPT_OP_XOR || op == MX_OPT_OP_OR || op == MX_OPT_OP_MUL)) {
        return mx_opt_bin(o, op, x->a, mx_opt_int(o, (int64_t)mx_opt_fold(op, mx_opt_at(o, x->b)->imm, y->imm)));
    } else if (is_imm && y->imm == 0 && op != MX_OPT_OP_MUL && op != MX_OPT_OP_AND) {
        return a;
    } else if (is_imm && y->imm == 0) {
        return mx_opt_int(o, 0);
    } else if (is_imm && ((op == MX_OPT_OP_MUL && y->imm == 1) || (op == MX_OPT_OP_AND && y->imm == UINT64_MAX))) {
        return a;
    } else if ((op == MX_OPT_OP_XOR || op == MX_OPT_OP_OR) && x->op == MX_OPT_OP_AND && y->op == MX_OPT_OP_AND && !mx_opt_is_const(o, x->b) && !mx_opt_is_const(o, y->b) && (x->a == y->a || x->a == y->b)) {
        return mx_opt_bin(o, MX_OPT_OP_AND, x->a, mx_opt_bin(o, op, x->b, mx_opt_other(y, x->a)));
    } else if ((op == MX_OPT_OP_XOR || op == MX_OPT_OP_OR) && x->op == MX_OPT_OP_AND && y->op == MX_OPT_OP_AND && !mx_opt_is_const(o, x->b) && !mx_opt_is_const(o, y->b) && (x->b == y->a || x->b == y->b)) {
        return mx_opt_bin(o, MX_OPT_OP_AND, x->b, mx_opt_bin(o, op, x->a, mx_opt_other(y, x->b)));
    } else if (is_imm && op == MX_OPT_OP_MUL && (y->imm & (y->imm - 1)) == 0) {
        return mx_opt_bin(o, MX_OPT_OP_SHL, a, mx_opt_int(o, __builtin_ctzll(y->imm)));
    } else {
        return mx_opt_float_node(o, (mx_opt_val_t) { .op = op, .a = a, .b = b, .kind = MX_KIND_INT });
    }
}

uint32_t mx_opt_float(mx_opt_t *o, mx_opt_op_t op, uint32_t a, uint32_t b) {
    return mx_opt_float_node(o, (mx_opt_val_t) { .op = op, .a = mx_opt_id(o, a), .b = mx_opt_id(o, b), .kind = MX_KIND_FLOAT });
}

uint32_t mx_opt_guard(mx_opt_t *o, mx_opt_val_t val) {
    val.a = mx_opt_id(o, val.a);
    val.b = mx_opt_id(o, val.b);
    val.c = mx_opt_id(o, val.c);
    val.d = mx_opt_id(o, val.d);
    if (val.op == MX_OPT_OP_GCMP && mx_opt_is_const(o, val.a) && mx_opt_is_const(o, val.b)) {
        if (mx_opt_holds(val.cc, o->vals[val.a].imm, o->vals[val.b].imm)) {
            return mx_opt_int(o, 0);
        }
    } else if (mx_opt_is_proved(o, &val)) {
        return mx_opt_int(o, 0);
    } else if (val.op == MX_OPT_OP_GCMP && val.cc == MX_X64_CC_B) {
        mx_opt_range_t a = mx_opt_range(o, val.a, 6);
        mx_opt_range_t to = mx_opt_range(o, val.b, 0);
        uint32_t head = o->blocks[o->cur].loop;
        if (a.lo >= 0 && to.lo > a.hi) {
            return mx_opt_int(o, 0);
        } else if (a.lo >= 0 && a.hi < MX_OPT_MASK_MAX && !o->is_careful && head != 0 && mx_opt_is_outside(o, val.b, head)) {
            val.a = mx_opt_int(o, a.hi);
        }
        if (mx_opt_is_const(o, val.a) && (int64_t)o->vals[val.a].imm >= 0) {
            return mx_opt_guard_const(o, val);
        }
    }
    return mx_opt_pinned_node(o, val, true);
}

bool mx_opt_is_certain(const mx_opt_t *o, uint32_t b) {
    return b == o->cur || (o->blocks[b].is_pre && mx_opt_in_loop(o, o->cur, o->blocks[b].succs[0]));
}

uint32_t mx_opt_guard_const(mx_opt_t *o, mx_opt_val_t val) {
    uint32_t last = o->vals[val.b].bound;
    bool is_wider = last != 0 && o->vals[o->vals[last].a].imm < o->vals[val.a].imm;
    if (last != 0 && !is_wider && mx_opt_dominates(o, o->vals[last].block, o->cur)) {
        o->nshared += 1;
        return last;
    } else if (last != 0 && is_wider && !o->is_careful && mx_opt_is_certain(o, o->vals[last].block)) {
        o->vals[last].a = val.a;
        o->nshared += 1;
        return last;
    } else {
        uint32_t v = mx_opt_pinned_node(o, val, true);
        o->vals[val.b].bound = v;
        return v;
    }
}

mx_opt_index_t mx_opt_index_of(const mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = mx_opt_at(o, v);
    if (val->op == MX_OPT_OP_CONST) {
        return (mx_opt_index_t) { .off = (int64_t)val->imm };
    } else if (val->op == MX_OPT_OP_ADD && mx_opt_is_const(o, val->b)) {
        return (mx_opt_index_t) { .base = val->a, .off = (int64_t)o->vals[val->b].imm };
    } else {
        return (mx_opt_index_t) { .base = mx_opt_id(o, v) };
    }
}

uint32_t mx_opt_class_find(const mx_opt_t *o, mx_opt_op_t op, uint64_t key) {
    for (uint32_t i = 0; i < o->nclasses; i++) {
        if (o->classes[i].op == op && o->classes[i].key == key) {
            return i;
        }
    }
    if (o->nclasses == MX_OPT_CLASSES) {
        return MX_OPT_CLASSES - 1;
    } else {
        return MX_OPT_CLASSES;
    }
}

uint32_t mx_opt_class_add(mx_opt_t *o, mx_opt_op_t op, uint64_t key) {
    uint32_t at = mx_opt_class_find(o, op, key);
    if (at == MX_OPT_CLASSES) {
        at = o->nclasses;
        o->classes[at] = (mx_opt_class_t) { .op = op, .key = key };
        o->nclasses += 1;
    }
    return at;
}

uint32_t mx_opt_load(mx_opt_t *o, mx_opt_val_t val, uint64_t key) {
    uint32_t at = mx_opt_class_find(o, val.op, key);
    bool is_exact = at < MX_OPT_CLASSES && o->classes[at].op == val.op && o->classes[at].key == key;
    if (at < MX_OPT_CLASSES) {
        val.memory = o->now.memory[at];
    }
    bool is_passing = is_exact;
    while (is_passing && mx_opt_is_effect(o->vals[val.memory].op)) {
        const mx_opt_val_t *store = &o->vals[val.memory];
        bool is_near = store->a == val.a && store->extra == val.extra;
        if (is_near && val.op == MX_OPT_OP_SLOAD) {
            return store->b;
        } else if (is_near && store->b == val.b) {
            return store->c;
        } else {
            mx_opt_index_t from = mx_opt_index_of(o, val.b);
            mx_opt_index_t to = mx_opt_index_of(o, store->b);
            is_passing = is_near && val.op == MX_OPT_OP_ALOAD && from.base == to.base && from.off != to.off;
            if (is_passing) {
                val.memory = store->memory;
            }
        }
    }
    return mx_opt_pinned_node(o, val, false);
}

void mx_opt_store(mx_opt_t *o, mx_opt_val_t val, mx_opt_op_t load, uint64_t key) {
    uint32_t at = mx_opt_class_find(o, load, key);
    val.memory = o->now.memory[at];
    o->now.memory[at] = mx_opt_pin(o, o->cur, val, 0);
}

uint32_t mx_opt_shape_node(mx_opt_t *o, mx_opt_val_t val) {
    uint32_t at = mx_opt_class_find(o, MX_OPT_OP_ABASE, 0);
    if (o->is_append && at < MX_OPT_CLASSES) {
        val.memory = o->now.memory[at];
        return mx_opt_pinned_node(o, val, false);
    } else {
        return mx_opt_float_node(o, val);
    }
}

void mx_opt_append(mx_opt_t *o, mx_opt_val_t val) {
    uint32_t at = mx_opt_class_find(o, MX_OPT_OP_ALOAD, val.kind);
    uint32_t v = mx_opt_pin(o, o->cur, val, mx_opt_snap_at(o, o->cur));
    o->now.memory[at] = v;
    o->now.memory[mx_opt_class_find(o, MX_OPT_OP_ABASE, 0)] = v;
}

mx_opt_range_t mx_opt_range(const mx_opt_t *o, uint32_t v, uint32_t depth) {
    const mx_opt_val_t *val = mx_opt_at(o, v);
    mx_opt_range_t any = { .lo = INT64_MIN, .hi = INT64_MAX };
    if (val->op == MX_OPT_OP_CONST) {
        return (mx_opt_range_t) { .lo = (int64_t)val->imm, .hi = (int64_t)val->imm };
    } else if (val->op == MX_OPT_OP_MODC) {
        return (mx_opt_range_t) { .lo = 0, .hi = (int64_t)val->imm - 1 };
    } else if (val->op == MX_OPT_OP_BLOAD) {
        return (mx_opt_range_t) { .lo = 0, .hi = UINT8_MAX };
    } else if (val->op == MX_OPT_OP_KLOAD) {
        return (mx_opt_range_t) { .lo = 0, .hi = UINT16_MAX };
    } else if (val->op == MX_OPT_OP_ALEN || val->op == MX_OPT_OP_TLEN || val->op == MX_OPT_OP_SLEN) {
        return (mx_opt_range_t) { .lo = 0, .hi = UINT32_MAX };
    } else if (val->op == MX_OPT_OP_PHI && val->top != 0) {
        return (mx_opt_range_t) { .lo = 0, .hi = (int64_t)val->top };
    } else if (depth == 0) {
        return any;
    } else if (val->op == MX_OPT_OP_SELECT) {
        mx_opt_range_t c = mx_opt_range(o, val->c, depth - 1);
        mx_opt_range_t d = mx_opt_range(o, val->d, depth - 1);
        if (d.lo < c.lo) {
            c.lo = d.lo;
        }
        if (d.hi > c.hi) {
            c.hi = d.hi;
        }
        return c;
    } else if (val->op != MX_OPT_OP_ADD && val->op != MX_OPT_OP_AND && val->op != MX_OPT_OP_SHR && val->op != MX_OPT_OP_OR && val->op != MX_OPT_OP_XOR && val->op != MX_OPT_OP_DIVC) {
        return any;
    }
    mx_opt_range_t a = mx_opt_range(o, val->a, depth - 1);
    mx_opt_range_t b = mx_opt_range(o, val->b, depth - 1);
    int64_t cap = INT64_C(1) << 62;
    if (val->op == MX_OPT_OP_ADD && a.lo > -cap && a.hi < cap && b.lo > -cap && b.hi < cap) {
        return (mx_opt_range_t) { .lo = a.lo + b.lo, .hi = a.hi + b.hi };
    } else if (val->op == MX_OPT_OP_AND && a.lo >= 0 && b.lo >= 0 && a.hi < b.hi) {
        return (mx_opt_range_t) { .lo = 0, .hi = a.hi };
    } else if (val->op == MX_OPT_OP_AND && b.lo >= 0) {
        return (mx_opt_range_t) { .lo = 0, .hi = b.hi };
    } else if (val->op == MX_OPT_OP_AND && a.lo >= 0) {
        return (mx_opt_range_t) { .lo = 0, .hi = a.hi };
    } else if (val->op == MX_OPT_OP_SHR && b.lo == b.hi && a.lo >= 0) {
        return (mx_opt_range_t) { .lo = 0, .hi = a.hi >> b.lo };
    } else if (val->op == MX_OPT_OP_SHR && b.lo == b.hi && b.lo > 0) {
        return (mx_opt_range_t) { .lo = 0, .hi = (int64_t)(UINT64_MAX >> b.lo) };
    } else if (val->op == MX_OPT_OP_DIVC && a.lo >= 0) {
        return (mx_opt_range_t) { .lo = 0, .hi = a.hi / (int64_t)val->imm };
    } else if ((val->op == MX_OPT_OP_OR || val->op == MX_OPT_OP_XOR) && a.lo >= 0 && b.lo >= 0) {
        int64_t top = a.hi | b.hi;
        int64_t bits = 0;
        while (bits < top) {
            bits = bits * 2 + 1;
        }
        return (mx_opt_range_t) { .lo = 0, .hi = bits };
    } else {
        return any;
    }
}

void mx_opt_snap_frame(mx_opt_t *o, mx_opt_snap_t *snap, uint32_t f, const uint64_t *live) {
    uint32_t off = o->frames[f].off;
    for (uint32_t r = 0; r < mx_opt_frame_func(o, f)->nregs; r++) {
        uint32_t v = o->now.regs[off + r];
        if (v != 0) {
            bool is_live = ((live[r / 64] >> (r % 64)) & 1) != 0;
            if (!is_live && mx_opt_obj_of(o, v) != NULL) {
                mx_opt_snap_put(o, snap, off + r, mx_opt_null(o));
            } else if (is_live || mx_opt_is_const(o, v) || mx_jit_kind_is_ref(mx_opt_at(o, v)->kind)) {
                mx_opt_snap_put(o, snap, off + r, v);
            }
        }
    }
}

void mx_opt_snap_scratch(mx_opt_t *o, mx_opt_snap_t *snap, const uint64_t *live) {
    uint32_t off = o->frames[o->frame].off;
    for (uint32_t r = mx_opt_frame_func(o, o->frame)->nregs; off + r < o->nslots; r++) {
        if (((live[r / 64] >> (r % 64)) & 1) != 0 && o->now.regs[off + r] != 0) {
            mx_opt_snap_put(o, snap, off + r, o->now.regs[off + r]);
        }
    }
}

void mx_opt_snap_parents(mx_opt_t *o, mx_opt_snap_t *snap, uint32_t f) {
    while (f != 0) {
        mx_opt_snap_frame(o, snap, o->frames[f].parent, o->frames[f].live);
        f = o->frames[f].parent;
    }
}

uint32_t mx_opt_snap(mx_opt_t *o, const mx_opt_snap_t *base, const uint64_t *live) {
    if (o->nsnaps == MX_OPT_SNAPS || o->nitems + o->nslots * MX_OPT_PARTS > MX_OPT_ITEMS) {
        o->is_bad = true;
        return 0;
    } else {
        mx_opt_snap_t *snap = &o->snaps[o->nsnaps];
        *snap = *base;
        snap->frame = o->frame;
        snap->first = o->nitems;
        snap->make = o->nmakes;
        mx_opt_snap_frame(o, snap, o->frame, live);
        mx_opt_snap_scratch(o, snap, live);
        mx_opt_snap_parents(o, snap, o->frame);
        mx_opt_snap_deep(o);
        snap->n = o->nitems - snap->first;
        o->nsnaps += 1;
        return o->nsnaps - 1;
    }
}

void mx_opt_snap_deep(mx_opt_t *o) {
    if (o->deep != 0) {
        o->items[o->nitems] = (mx_opt_item_t) { .reg = MX_OPT_ITEM_DEEP, .val = o->deep };
        o->nitems += 1;
    }
}

uint32_t mx_opt_snap_at(mx_opt_t *o, uint32_t b) {
    if (o->blocks[b].is_pre) {
        return o->blocks[b].poll;
    } else {
        if (o->step_snap == 0) {
            o->step_snap = mx_opt_snap(o, &(mx_opt_snap_t) { .rb = o->at, .ip = (uint32_t)(o->step->ip - o->at->code) }, o->step->live);
        }
        return o->step_snap;
    }
}

uint32_t mx_opt_snap_entry(mx_opt_t *o, uint8_t *code, mx_code_edge_t *edge) {
    if (o->nsnaps == MX_OPT_SNAPS || o->nitems + o->nslots * MX_OPT_PARTS > MX_OPT_ITEMS) {
        o->is_bad = true;
        return 0;
    } else {
        mx_opt_snap_t *snap = &o->snaps[o->nsnaps];
        *snap = (mx_opt_snap_t) { .rb = o->at, .code = code, .edge = edge, .frame = o->frame, .first = o->nitems, .make = o->nmakes };
        uint32_t off = o->frames[o->frame].off;
        for (uint32_t r = 0; r < mx_opt_frame_func(o, o->frame)->nregs; r++) {
            bool is_live;
            if (code != NULL) {
                const mx_version_t *to = mx_code_version(code);
                is_live = r < to->nkinds && to->kinds[r] != MX_KIND_NIL && !mx_kind_is_cell(to->kinds[r]);
            } else {
                is_live = mx_ir_live_test(mx_jit_live(&o->cc, edge->block), r);
            }
            if (is_live && o->now.regs[off + r] != 0) {
                mx_opt_snap_put(o, snap, off + r, o->now.regs[off + r]);
            } else if (is_live && code != NULL) {
                o->is_bad = true;
            }
        }
        mx_opt_snap_parents(o, snap, o->frame);
        const mx_ir_block_t *to;
        if (code != NULL) {
            to = mx_code_version(code)->block;
        } else {
            to = edge->block;
        }
        if (o->frame != 0 || (code != NULL && mx_code_version(code)->start_at != 0) || !mx_opt_is_bare_return(to)) {
            mx_opt_snap_deep(o);
        }
        snap->n = o->nitems - snap->first;
        o->nsnaps += 1;
        return o->nsnaps - 1;
    }
}

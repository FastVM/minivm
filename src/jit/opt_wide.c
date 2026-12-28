
#include "opt.h"

const uint64_t mx_opt_iota[MX_OPT_LANES] = { 0, 1, 2, 3 };

bool mx_opt_is_index(const mx_opt_t *o, uint32_t v, uint32_t head, uint32_t phi) {
    const mx_opt_val_t *val = &o->vals[v];
    if (v == phi) {
        return true;
    } else if (mx_opt_is_outside(o, v, head) || val->is_folded || !val->is_full) {
        return false;
    } else if (val->op == MX_OPT_OP_ADD && mx_opt_is_outside(o, val->a, head)) {
        return mx_opt_is_index(o, val->b, head, phi);
    } else {
        return (val->op == MX_OPT_OP_ADD || val->op == MX_OPT_OP_SUB) && mx_opt_is_outside(o, val->b, head) && mx_opt_is_index(o, val->a, head, phi);
    }
}

bool mx_opt_is_lane(const mx_opt_t *o, uint32_t v, uint32_t head) {
    const mx_opt_val_t *val = &o->vals[v];
    if (mx_opt_is_outside(o, v, head)) {
        return val->kind == MX_KIND_INT || val->kind == MX_KIND_FLOAT;
    } else {
        return o->roles[v] == MX_OPT_ROLE_LANE || o->roles[v] == MX_OPT_ROLE_INDEX;
    }
}

bool mx_opt_is_spread(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v) {
    for (uint32_t n = 0; n < w->nbody && o->roles[v] == MX_OPT_ROLE_INDEX; n++) {
        const mx_opt_val_t *val = &o->vals[o->body[n]];
        mx_opt_role_t role = o->roles[o->body[n]];
        bool is_calc = role == MX_OPT_ROLE_SUM || (role == MX_OPT_ROLE_LANE && val->op != MX_OPT_OP_ALOAD);
        if ((is_calc && (val->a == v || val->b == v || val->c == v || val->d == v)) || (role == MX_OPT_ROLE_STORE && val->c == v)) {
            return true;
        }
    }
    return false;
}

bool mx_opt_is_address(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v) {
    for (uint32_t n = 0; n < w->nbody; n++) {
        uint32_t u = o->body[n];
        const mx_opt_val_t *val = &o->vals[u];
        bool is_access = val->op == MX_OPT_OP_ALOAD || val->op == MX_OPT_OP_ASTORE;
        bool is_step = o->roles[u] == MX_OPT_ROLE_INDEX && val->op != MX_OPT_OP_PHI && (val->a == v || val->b == v);
        if ((is_access && val->b == v) || (is_step && mx_opt_is_address(o, w, u))) {
            return true;
        }
    }
    return false;
}

uint32_t mx_opt_lane_bits(const mx_opt_t *o, uint32_t v, uint32_t depth) {
    const mx_opt_val_t *val = &o->vals[v];
    if (val->op == MX_OPT_OP_CONST && (int64_t)val->imm > INT64_MIN / 2 && (int64_t)val->imm < INT64_MAX / 2) {
        return 64 - (uint32_t)__builtin_clzll((uint64_t)llabs((int64_t)val->imm) | 1);
    } else if (o->roles[v] == MX_OPT_ROLE_INDEX) {
        return MX_OPT_INDEX_BITS;
    } else if (o->roles[v] != MX_OPT_ROLE_LANE || depth == 0 || (val->op != MX_OPT_OP_ADD && val->op != MX_OPT_OP_SUB && val->op != MX_OPT_OP_MUL)) {
        return MX_OPT_LANE_BITS;
    }
    uint32_t a = mx_opt_lane_bits(o, val->a, depth - 1);
    uint32_t b = mx_opt_lane_bits(o, val->b, depth - 1);
    uint32_t bits;
    if (val->op == MX_OPT_OP_MUL) {
        bits = a + b;
    } else if (a > b) {
        bits = a + 1;
    } else {
        bits = b + 1;
    }
    if (bits > MX_OPT_LANE_BITS) {
        return MX_OPT_LANE_BITS;
    } else {
        return bits;
    }
}

bool mx_opt_is_apart(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t store) {
    const mx_opt_val_t *s = &o->vals[store];
    for (uint32_t n = 0; n < w->nbody; n++) {
        const mx_opt_val_t *val = &o->vals[o->body[n]];
        bool is_access = val->op == MX_OPT_OP_ALOAD || val->op == MX_OPT_OP_ASTORE;
        if (is_access && val->a == s->a && (val->b != s->b || val->imm != s->imm)) {
            return false;
        }
    }
    return true;
}

uint32_t mx_opt_body_uses(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < w->nbody; i++) {
        const mx_opt_val_t *val = &o->vals[o->body[i]];
        if (val->op != MX_OPT_OP_PHI) {
            n += (uint32_t)(val->a == v) + (uint32_t)(val->b == v) + (uint32_t)(val->c == v) + (uint32_t)(val->d == v);
        }
    }
    return n;
}

mx_opt_sum_t mx_opt_sum_of(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t phi, uint32_t latch) {
    const mx_opt_val_t *val = &o->vals[phi];
    const mx_opt_block_t *head = &o->blocks[val->block];
    uint32_t at = 0;
    if (head->preds[1] == latch) {
        at = 1;
    }
    uint32_t next = o->phi_args[val->extra + at];
    const mx_opt_val_t *step = &o->vals[next];
    mx_opt_sum_t sum = (mx_opt_sum_t) { .phi = phi, .next = next };
    if (step->is_folded || mx_opt_body_uses(o, w, next) != 0) {
        return (mx_opt_sum_t) {};
    } else if (val->kind == MX_KIND_FLOAT) {
        sum.by = step->b;
        if (step->b == phi) {
            sum.by = step->a;
        }
        sum.is_ordered = true;
        sum.is_ok = mx_opt_body_uses(o, w, phi) == 1 && ((step->op == MX_OPT_OP_FADD && (step->a == phi || step->b == phi)) || (step->op == MX_OPT_OP_FSUB && step->a == phi));
        return sum;
    } else if (val->kind != MX_KIND_INT || !step->is_full) {
        return (mx_opt_sum_t) {};
    } else if (step->op == MX_OPT_OP_ADD && mx_opt_body_uses(o, w, phi) == 1) {
        sum.by = step->a;
        if (step->a == phi) {
            sum.by = step->b;
        }
        sum.is_ok = step->a == phi || step->b == phi;
        return sum;
    } else if (step->op == MX_OPT_OP_SELECT && mx_opt_body_uses(o, w, phi) == 2 && (step->c == phi || step->d == phi)) {
        sum.is_masked = true;
        sum.is_inverted = step->c == phi;
        sum.add = step->c;
        if (step->c == phi) {
            sum.add = step->d;
        }
        const mx_opt_val_t *add = &o->vals[sum.add];
        sum.by = add->b;
        sum.is_ok = add->op == MX_OPT_OP_ADD && add->a == phi && add->is_full && !add->is_folded && mx_opt_body_uses(o, w, sum.add) == 1 && mx_opt_is_outside(o, add->b, val->block);
        return sum;
    } else {
        return (mx_opt_sum_t) {};
    }
}

bool mx_opt_role_of(mx_opt_t *o, const mx_opt_wide_t *w, uint32_t head, uint32_t v) {
    const mx_opt_val_t *val = &o->vals[v];
    bool is_op = (val->op >= MX_OPT_OP_FADD && val->op <= MX_OPT_OP_FDIV) || (val->is_full && (val->op == MX_OPT_OP_ADD || val->op == MX_OPT_OP_SUB || (val->op >= MX_OPT_OP_AND && val->op <= MX_OPT_OP_XOR))) || (val->is_full && val->op == MX_OPT_OP_MUL && !mx_opt_is_direct(o, val->b));
    bool is_shift = val->is_full && (val->op == MX_OPT_OP_SHL || val->op == MX_OPT_OP_SHR) && mx_opt_is_const(o, val->b);
    bool is_unary = val->op == MX_OPT_OP_I2F || (val->is_full && (val->op == MX_OPT_OP_NEG || val->op == MX_OPT_OP_NOT || val->op == MX_OPT_OP_ABS));
    bool is_near = mx_opt_is_outside(o, val->a, head) && mx_opt_is_index(o, val->b, head, w->phi) && (w->is_rotated || val->b != w->next);
    if (o->roles[v] != MX_OPT_ROLE_NONE) {
        return true;
    } else if (val->op == MX_OPT_OP_ALOAD) {
        o->roles[v] = MX_OPT_ROLE_LANE;
        return is_near && (val->kind == MX_KIND_INT || val->kind == MX_KIND_FLOAT);
    } else if (val->op == MX_OPT_OP_ASTORE) {
        o->roles[v] = MX_OPT_ROLE_STORE;
        return is_near && mx_opt_is_lane(o, val->c, head) && mx_opt_is_apart(o, w, v);
    } else if (mx_opt_is_index(o, v, head, w->phi)) {
        o->roles[v] = MX_OPT_ROLE_INDEX;
        return true;
    } else {
        o->roles[v] = MX_OPT_ROLE_LANE;
        bool is_select = val->op == MX_OPT_OP_SELECT && val->is_full && mx_opt_is_lane(o, val->c, head) && mx_opt_is_lane(o, val->d, head);
        return ((is_op || is_select) && mx_opt_is_lane(o, val->a, head) && mx_opt_is_lane(o, val->b, head)) || ((is_shift || is_unary) && mx_opt_is_lane(o, val->a, head));
    }
}

mx_opt_wide_t mx_opt_wide_of(mx_opt_t *o, uint32_t head) {
    const mx_opt_block_t *block = &o->blocks[head];
    bool is_end = block->term == MX_OPT_TERM_BR && block->nsuccs == 2 && (block->cc == MX_X64_CC_E || block->cc == MX_X64_CC_NE);
    mx_opt_wide_t w = (mx_opt_wide_t) { .phi = block->a, .last = block->b };
    if (!block->is_head || !is_end || block->npreds != 2 || !mx_opt_is_outside(o, block->b, head) || o->vals[block->b].is_folded) {
        return (mx_opt_wide_t) {};
    }
    uint32_t stay = block->succs[block->cc == MX_X64_CC_E];
    if (stay == head && o->vals[block->a].op == MX_OPT_OP_ADD) {
        w.phi = o->vals[block->a].a;
        w.is_rotated = true;
    }
    mx_opt_loc_t at = mx_opt_loc(o, w.phi);
    bool is_loop = stay == head || (stay != MX_OPT_EXIT && o->blocks[stay].term == MX_OPT_TERM_JUMP && o->blocks[stay].succs[0] == head);
    if (!is_loop || o->vals[w.phi].block != head || at.place != MX_OPT_PLACE_G || mx_opt_step_of(o, w.phi) != 1) {
        return (mx_opt_wide_t) {};
    }
    uint32_t from = 0;
    if (block->preds[1] == stay) {
        from = 1;
    }
    w.next = o->phi_args[o->vals[w.phi].extra + from];
    if (w.is_rotated && w.next != block->a) {
        return (mx_opt_wide_t) {};
    }
    const mx_opt_list_t *tail = &o->blocks[stay].vals;
    w.nbody = block->vals.len;
    if (stay != head) {
        w.nbody += tail->len;
    }
    if (w.nbody > MX_OPT_BODY) {
        return (mx_opt_wide_t) {};
    }
    memset(o->roles, 0, o->nvals);
    for (uint32_t n = 0; n < w.nbody; n++) {
        if (n < block->vals.len) {
            o->body[n] = block->vals.ptr[n];
        } else {
            o->body[n] = tail->ptr[n - block->vals.len];
        }
    }
    o->roles[w.phi] = MX_OPT_ROLE_INDEX;
    if (w.is_rotated) {
        o->roles[w.next] = MX_OPT_ROLE_INDEX;
    } else {
        o->roles[w.next] = MX_OPT_ROLE_SKIP;
    }
    for (uint32_t n = 0; n < w.nbody; n++) {
        uint32_t v = o->body[n];
        if (o->vals[v].op == MX_OPT_OP_PHI && v != w.phi) {
            mx_opt_sum_t sum = mx_opt_sum_of(o, &w, v, stay);
            if (!sum.is_ok || w.nsums == MX_OPT_SUMS) {
                return (mx_opt_wide_t) {};
            }
            o->roles[v] = MX_OPT_ROLE_SKIP;
            o->roles[sum.add] = MX_OPT_ROLE_SKIP;
            o->roles[sum.next] = MX_OPT_ROLE_SUM;
            w.sums[w.nsums] = sum;
            w.nsums += 1;
        }
    }
    o->roles[0] = MX_OPT_ROLE_NONE;
    for (uint32_t n = 0; n < w.nbody; n++) {
        mx_opt_op_t op = o->vals[o->body[n]].op;
        if (!mx_opt_role_of(o, &w, head, o->body[n])) {
            return (mx_opt_wide_t) {};
        }
        w.is_ok = w.is_ok || op == MX_OPT_OP_ASTORE || op == MX_OPT_OP_FDIV;
    }
    for (uint32_t i = 0; i < w.nsums; i++) {
        const mx_opt_val_t *step = &o->vals[w.sums[i].next];
        bool is_lane = mx_opt_is_lane(o, w.sums[i].by, head) && (!w.sums[i].is_masked || (mx_opt_is_lane(o, step->a, head) && mx_opt_is_lane(o, step->b, head)));
        if (!is_lane) {
            return (mx_opt_wide_t) {};
        }
        w.is_ok = w.is_ok || !w.sums[i].is_ordered;
    }
    for (uint32_t n = 0; n < w.nbody; n++) {
        mx_opt_op_t op = o->vals[o->body[n]].op;
        w.has_stride = w.has_stride || mx_opt_is_spread(o, &w, o->body[n]);
        w.is_small = w.is_small || op == MX_OPT_OP_I2F || (op == MX_OPT_OP_MUL && o->roles[o->body[n]] == MX_OPT_ROLE_LANE);
    }
    return w;
}

bool mx_opt_is_direct(const mx_opt_t *o, uint32_t v) {
    return o->vals[v].is_folded && mx_opt_is_load(o->vals[v].op);
}

uint32_t mx_opt_lane_take(mx_opt_t *o, mx_opt_wide_t *w) {
    for (uint32_t x = 0; x < MX_JIT_NXMM; x++) {
        if (((w->busy >> x) & 1) == 0) {
            w->busy |= UINT32_C(1) << x;
            return x;
        }
    }
    w->is_ok = false;
    (void)o;
    return 0;
}

void mx_opt_lane_input(mx_opt_t *o, mx_opt_wide_t *w, uint32_t head, uint32_t v) {
    if (v != 0 && mx_opt_is_outside(o, v, head) && o->lanes[v] == MX_OPT_NO_LANE) {
        mx_opt_loc_t loc = mx_opt_loc(o, v);
        if (loc.place == MX_OPT_PLACE_X) {
            o->lanes[v] = (uint8_t)loc.at;
        } else {
            o->lanes[v] = (uint8_t)mx_opt_lane_take(o, w);
        }
        o->inputs[w->ninputs] = v;
        w->ninputs += 1;
    }
}

void mx_opt_lane_inputs(mx_opt_t *o, mx_opt_wide_t *w, uint32_t head) {
    for (uint32_t n = 0; n < w->nbody; n++) {
        uint32_t v = o->body[n];
        const mx_opt_val_t *val = &o->vals[v];
        if (o->roles[v] == MX_OPT_ROLE_STORE) {
            mx_opt_lane_input(o, w, head, val->c);
        } else if (o->roles[v] == MX_OPT_ROLE_LANE && val->op != MX_OPT_OP_ALOAD) {
            mx_opt_lane_input(o, w, head, val->a);
            if (val->op != MX_OPT_OP_SHL && val->op != MX_OPT_OP_SHR) {
                mx_opt_lane_input(o, w, head, val->b);
                mx_opt_lane_input(o, w, head, val->c);
                mx_opt_lane_input(o, w, head, val->d);
            }
        } else if (o->roles[v] == MX_OPT_ROLE_SUM && val->op == MX_OPT_OP_SELECT) {
            mx_opt_lane_input(o, w, head, val->a);
            mx_opt_lane_input(o, w, head, val->b);
        }
    }
    for (uint32_t i = 0; i < w->nsums; i++) {
        mx_opt_lane_input(o, w, head, w->sums[i].by);
        if (!w->sums[i].is_ordered) {
            w->sums[i].lane = mx_opt_lane_take(o, w);
        }
    }
    if (w->has_stride) {
        w->stride = mx_opt_lane_take(o, w);
    }
    for (uint32_t n = 0; n < w->nbody && w->has_stride; n++) {
        if (mx_opt_is_spread(o, w, o->body[n])) {
            o->lanes[o->body[n]] = (uint8_t)mx_opt_lane_take(o, w);
        }
    }
}

uint32_t mx_opt_last_use(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v) {
    uint32_t last = 0;
    for (uint32_t n = 0; n < w->nbody; n++) {
        const mx_opt_val_t *val = &o->vals[o->body[n]];
        if (val->op != MX_OPT_OP_PHI && (val->a == v || val->b == v || val->c == v || val->d == v)) {
            last = n;
        }
    }
    return last;
}

void mx_opt_lane_assign(mx_opt_t *o, mx_opt_wide_t *w, uint32_t head) {
    uint32_t start = o->blocks[head].start;
    memset(o->lanes, MX_OPT_NO_LANE, o->nvals);
    for (uint32_t v = 1; v < o->nvals; v++) {
        if (o->locs[v].place == MX_OPT_PLACE_X && mx_opt_live_test(o, v, start)) {
            w->busy |= UINT32_C(1) << o->locs[v].at;
        }
    }
    mx_opt_lane_inputs(o, w, head);
    for (uint32_t n = 0; n < w->nbody && w->is_ok; n++) {
        uint32_t v = o->body[n];
        for (uint32_t k = 0; k < n; k++) {
            uint32_t u = o->body[k];
            if (o->lanes[u] != MX_OPT_NO_LANE && o->roles[u] != MX_OPT_ROLE_INDEX && mx_opt_last_use(o, w, u) == n) {
                w->busy &= ~(UINT32_C(1) << o->lanes[u]);
            }
        }
        if (o->roles[v] == MX_OPT_ROLE_LANE && !mx_opt_is_direct(o, v)) {
            o->lanes[v] = (uint8_t)mx_opt_lane_take(o, w);
        }
    }
}

void mx_opt_lane_mask(mx_opt_t *o, const mx_opt_val_t *val, bool *is_inverted) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t a = mx_opt_lane_use(o, val->a, MX_JIT_XMM_SCRATCH);
    uint32_t b = mx_opt_lane_use(o, val->b, MX_JIT_XMM_SCRATCH - 1);
    *is_inverted = val->cc == MX_X64_CC_LE || val->cc == MX_X64_CC_GE || val->cc == MX_X64_CC_NE;
    if (val->cc == MX_X64_CC_E || val->cc == MX_X64_CC_NE) {
        mx_x64_vint_rr(hot, MX_X64_MAP_0F38, MX_X64_VPCMPEQQ, MX_JIT_XMM_SCRATCH, a, b);
    } else if (val->cc == MX_X64_CC_G || val->cc == MX_X64_CC_LE) {
        mx_x64_vint_rr(hot, MX_X64_MAP_0F38, MX_X64_VPCMPGTQ, MX_JIT_XMM_SCRATCH, a, b);
    } else {
        mx_x64_vint_rr(hot, MX_X64_MAP_0F38, MX_X64_VPCMPGTQ, MX_JIT_XMM_SCRATCH, b, a);
    }
}

void mx_opt_lane_load(mx_opt_t *o, uint32_t v, uint32_t x) {
    mx_opt_mem_t mem = mx_opt_mem_of(o, v);
    mx_x64_vmovupd_load(&o->cc.hot, x, mem.base, mem.index, mem.disp);
}

uint32_t mx_opt_lane_use(mx_opt_t *o, uint32_t v, uint32_t scratch) {
    if (o->lanes[v] != MX_OPT_NO_LANE) {
        return o->lanes[v];
    } else {
        mx_opt_lane_load(o, v, scratch);
        return scratch;
    }
}

uint8_t mx_opt_lane_op(mx_opt_op_t op) {
    switch (op) {
        case MX_OPT_OP_ADD: {
            return MX_X64_VPADDQ;
        }
        case MX_OPT_OP_SUB: {
            return MX_X64_VPSUBQ;
        }
        case MX_OPT_OP_AND: {
            return MX_X64_VPAND;
        }
        case MX_OPT_OP_OR: {
            return MX_X64_VPOR;
        }
        case MX_OPT_OP_XOR: {
            return MX_X64_VPXOR;
        }
        case MX_OPT_OP_FADD: {
            return MX_X64_SSE_ADD;
        }
        case MX_OPT_OP_FSUB: {
            return MX_X64_SSE_SUB;
        }
        case MX_OPT_OP_FMUL: {
            return MX_X64_SSE_MUL;
        }
        default: {
            return MX_X64_SSE_DIV;
        }
    }
}

void mx_opt_wide_index(mx_opt_t *o, uint32_t v, uint32_t phi, uint32_t at) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    if (v == phi) {
        mx_x64_reg_t r = mx_opt_use_g(o, at, MX_X64_RAX);
        if (r != MX_X64_RAX) {
            mx_x64_mov_rr(hot, MX_X64_RAX, r);
        }
    } else {
        uint32_t from = val->a;
        uint32_t by = val->b;
        if (mx_opt_is_outside(o, val->a, o->vals[phi].block)) {
            from = val->b;
            by = val->a;
        }
        mx_opt_wide_index(o, from, phi, at);
        mx_x64_alu_rr(hot, mx_opt_alu_of(val->op), MX_X64_RAX, mx_opt_use_g(o, by, MX_X64_RDX));
    }
}

uint32_t mx_opt_wide_small(mx_opt_t *o, const mx_opt_wide_t *w, uint8_t **skips, uint32_t n) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t ends[2] = { w->phi, w->last };
    for (uint32_t i = 0; i < w->nbody; i++) {
        for (uint32_t e = 0; e < 2 && mx_opt_is_spread(o, w, o->body[i]); e++) {
            mx_opt_wide_index(o, o->body[i], w->phi, ends[e]);
            mx_x64_lea(hot, MX_X64_RAX, MX_X64_RAX, INT32_C(1) << MX_OPT_INDEX_BITS);
            mx_x64_alu_ri(hot, MX_X64_ALU_CMP, MX_X64_RAX, INT32_C(2) << MX_OPT_INDEX_BITS);
            skips[n] = mx_jit_label(hot, MX_X64_CC_A);
            n += 1;
        }
    }
    return n;
}

void mx_opt_wide_stride(mx_opt_t *o, const mx_opt_wide_t *w) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t s = MX_JIT_XMM_SCRATCH;
    mx_x64_mov_ri(hot, MX_X64_RAX, (uint64_t)(uintptr_t)mx_opt_iota);
    mx_x64_vmovupd_restore(hot, s, MX_X64_RAX, 0);
    mx_x64_vbroadcast_rip(hot, w->stride, mx_jit_pool(&o->cc, MX_OPT_LANES));
    for (uint32_t n = 0; n < w->nbody; n++) {
        uint32_t v = o->body[n];
        if (mx_opt_is_spread(o, w, v)) {
            mx_opt_wide_index(o, v, w->phi, w->phi);
            mx_x64_vmovq_xr(hot, o->lanes[v], MX_X64_RAX);
            mx_x64_vbroadcast_rr(hot, o->lanes[v], o->lanes[v]);
            mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, o->lanes[v], o->lanes[v], s);
        }
    }
}

void mx_opt_wide_mul(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t d = o->lanes[v];
    uint32_t a = o->lanes[o->vals[v].a];
    uint32_t b = o->lanes[o->vals[v].b];
    uint32_t s = MX_JIT_XMM_SCRATCH;
    uint32_t t = MX_JIT_XMM_SCRATCH - 1;
    if (mx_opt_lane_bits(o, o->vals[v].a, MX_OPT_BITS_DEPTH) <= MX_OPT_MUL_BITS && mx_opt_lane_bits(o, o->vals[v].b, MX_OPT_BITS_DEPTH) <= MX_OPT_MUL_BITS) {
        mx_x64_vint_rr(hot, MX_X64_MAP_0F38, MX_X64_VPMULDQ, d, a, b);
    } else {
        mx_x64_vint_shift(hot, 2, s, a, 32);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPMULUDQ, s, s, b);
        mx_x64_vint_shift(hot, 2, t, b, 32);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPMULUDQ, t, t, a);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, s, s, t);
        mx_x64_vint_shift(hot, MX_X64_SHIFT_SHL + 2, s, s, 32);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPMULUDQ, d, a, b);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, d, d, s);
    }
}

void mx_opt_wide_i2f(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t d = o->lanes[v];
    uint32_t a = o->lanes[o->vals[v].a];
    uint32_t s = MX_JIT_XMM_SCRATCH;
    uint32_t t = MX_JIT_XMM_SCRATCH - 1;
    if (mx_opt_lane_bits(o, o->vals[v].a, MX_OPT_BITS_DEPTH) <= MX_OPT_CVT_BITS) {
        mx_x64_vbroadcast_rip(hot, s, mx_jit_pool(&o->cc, (mx_val_t) { .f64 = 0x1p52 + 0x1p51 }.bits));
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, d, a, s);
        mx_x64_vpd_rr(hot, MX_X64_SSE_SUB, d, d, s);
    } else {
        mx_x64_vbroadcast_rip(hot, t, mx_jit_pool(&o->cc, MX_OPT_U32));
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPAND, t, t, a);
        mx_x64_vbroadcast_rip(hot, s, mx_jit_pool(&o->cc, (mx_val_t) { .f64 = 0x1p52 }.bits));
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPOR, t, t, s);
        mx_x64_vint_shift(hot, 2, s, a, 32);
        mx_x64_vbroadcast_rip(hot, d, mx_jit_pool(&o->cc, (mx_val_t) { .f64 = 0x1p84 + 0x1p63 }.bits));
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPXOR, d, d, s);
        mx_x64_vbroadcast_rip(hot, s, mx_jit_pool(&o->cc, (mx_val_t) { .f64 = 0x1p84 + 0x1p63 + 0x1p52 }.bits));
        mx_x64_vpd_rr(hot, MX_X64_SSE_SUB, d, d, s);
        mx_x64_vpd_rr(hot, MX_X64_SSE_ADD, d, d, t);
    }
}

void mx_opt_wide_val(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    uint32_t d = o->lanes[v];
    uint32_t s = MX_JIT_XMM_SCRATCH;
    uint32_t t = MX_JIT_XMM_SCRATCH - 1;
    if (val->op == MX_OPT_OP_ALOAD) {
        mx_opt_lane_load(o, v, d);
    } else if (val->op == MX_OPT_OP_ASTORE) {
        uint32_t x = mx_opt_lane_use(o, val->c, s);
        mx_x64_reg_t base = mx_opt_use_g(o, val->a, MX_X64_RAX);
        mx_x64_vmovupd_store(hot, base, mx_opt_use_g(o, val->b, MX_X64_RDX), (int32_t)((int64_t)val->imm * (int64_t)sizeof(mx_val_t)), x);
    } else if (val->op == MX_OPT_OP_MUL) {
        mx_opt_wide_mul(o, v);
    } else if (val->op == MX_OPT_OP_I2F) {
        mx_opt_wide_i2f(o, v);
    } else if (val->op == MX_OPT_OP_SHL) {
        mx_x64_vint_shift(hot, MX_X64_SHIFT_SHL + 2, d, mx_opt_lane_use(o, val->a, s), (uint8_t)o->vals[val->b].imm);
    } else if (val->op == MX_OPT_OP_SHR) {
        mx_x64_vint_shift(hot, 2, d, mx_opt_lane_use(o, val->a, s), (uint8_t)o->vals[val->b].imm);
    } else if (val->op == MX_OPT_OP_NEG) {
        uint32_t a = mx_opt_lane_use(o, val->a, t);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPXOR, s, s, s);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPSUBQ, d, s, a);
    } else if (val->op == MX_OPT_OP_NOT) {
        uint32_t a = mx_opt_lane_use(o, val->a, t);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F38, MX_X64_VPCMPEQQ, s, s, s);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPXOR, d, s, a);
    } else if (val->op == MX_OPT_OP_ABS) {
        uint32_t a = mx_opt_lane_use(o, val->a, t);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPXOR, s, s, s);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F38, MX_X64_VPCMPGTQ, s, s, a);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPXOR, d, a, s);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPSUBQ, d, d, s);
    } else if (val->op == MX_OPT_OP_SELECT) {
        bool is_inverted;
        mx_opt_lane_mask(o, val, &is_inverted);
        uint32_t yes = val->c;
        uint32_t no = val->d;
        if (is_inverted) {
            yes = val->d;
            no = val->c;
        }
        if (o->lanes[yes] == MX_OPT_NO_LANE && o->lanes[no] == MX_OPT_NO_LANE) {
            mx_opt_lane_load(o, no, t);
            mx_opt_lane_load(o, yes, d);
            mx_x64_vblendv(hot, d, t, d, s);
        } else {
            uint32_t x = mx_opt_lane_use(o, no, t);
            mx_x64_vblendv(hot, d, x, mx_opt_lane_use(o, yes, t), s);
        }
    } else {
        uint8_t op = mx_opt_lane_op(val->op);
        bool is_reversed = val->is_folded && val->op == MX_OPT_OP_SUB;
        if (is_reversed) {
            uint32_t a = mx_opt_lane_use(o, val->a, t);
            mx_x64_vint_rr(hot, MX_X64_MAP_0F, op, d, mx_opt_lane_use(o, val->b, s), a);
        } else if (o->lanes[val->b] == MX_OPT_NO_LANE) {
            uint32_t a = mx_opt_lane_use(o, val->a, s);
            mx_opt_mem_t mem = mx_opt_mem_of(o, val->b);
            mx_x64_vpd_rx(hot, op, d, a, mem.base, mem.index, mem.disp);
        } else {
            mx_x64_vint_rr(hot, MX_X64_MAP_0F, op, d, mx_opt_lane_use(o, val->a, s), o->lanes[val->b]);
        }
    }
}

void mx_opt_wide_fold(mx_opt_t *o, const mx_opt_sum_t *sum) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *step = &o->vals[sum->next];
    uint32_t s = MX_JIT_XMM_SCRATCH;
    int32_t at = (int32_t)offsetof(mx_t, jit.lanes);
    mx_x64_vmovupd_save(hot, MX_X64_R12, at, mx_opt_lane_use(o, sum->by, s));
    uint32_t x = mx_opt_use_x(o, sum->phi, MX_JIT_XMM_SCRATCH - 1);
    for (uint32_t k = 0; k < MX_OPT_LANES; k++) {
        int32_t from = at + (int32_t)(k * sizeof(uint64_t));
        if (step->a == sum->phi) {
            mx_x64_vsse_rm(hot, mx_opt_lane_op(step->op), x, x, MX_X64_R12, from);
        } else {
            mx_x64_vmovsd_load(hot, s, MX_X64_R12, from);
            mx_x64_vsse_rr(hot, mx_opt_lane_op(step->op), x, s, x);
        }
    }
    mx_opt_done_x(o, sum->phi, x);
}

void mx_opt_wide_sum(mx_opt_t *o, const mx_opt_sum_t *sum) {
    mx_x64_t *hot = &o->cc.hot;
    uint32_t s = MX_JIT_XMM_SCRATCH;
    if (sum->is_ordered) {
        mx_opt_wide_fold(o, sum);
    } else if (sum->is_masked) {
        bool is_inverted;
        mx_opt_lane_mask(o, &o->vals[sum->next], &is_inverted);
        uint8_t op = MX_X64_VPAND;
        if (is_inverted != sum->is_inverted) {
            op = MX_X64_VPANDN;
        }
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, op, s, s, o->lanes[sum->by]);
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, sum->lane, sum->lane, s);
    } else {
        mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, sum->lane, sum->lane, mx_opt_lane_use(o, sum->by, s));
    }
}

void mx_opt_wide_left(mx_opt_t *o, const mx_opt_wide_t *w) {
    mx_x64_t *hot = &o->cc.hot;
    mx_x64_reg_t last = mx_opt_use_g(o, w->last, MX_X64_RAX);
    if (last != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, last);
    }
    mx_x64_alu_rr(hot, MX_X64_ALU_SUB, MX_X64_RAX, (mx_x64_reg_t)mx_opt_loc(o, w->phi).at);
    mx_x64_alu_ri(hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_OPT_LANES + (int32_t)w->is_rotated);
}

void mx_opt_wide_enter(mx_opt_t *o, const mx_opt_wide_t *w) {
    mx_x64_t *hot = &o->cc.hot;
    for (uint32_t i = 0; i < w->ninputs; i++) {
        uint32_t v = o->inputs[i];
        mx_opt_loc_t loc = mx_opt_loc(o, v);
        uint32_t x = o->lanes[v];
        if (mx_opt_is_mem(&loc)) {
            mx_x64_vbroadcast_rm(hot, x, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc));
        } else if (loc.place == MX_OPT_PLACE_REMAT) {
            mx_x64_vbroadcast_rip(hot, x, mx_jit_pool(&o->cc, o->vals[v].imm));
        } else {
            if (loc.place == MX_OPT_PLACE_G) {
                mx_x64_vmovq_xr(hot, x, (mx_x64_reg_t)loc.at);
            }
            mx_x64_vbroadcast_rr(hot, x, x);
        }
    }
    for (uint32_t i = 0; i < w->nsums; i++) {
        if (!w->sums[i].is_ordered) {
            mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPXOR, w->sums[i].lane, w->sums[i].lane, w->sums[i].lane);
        }
    }
    if (w->has_stride) {
        mx_opt_wide_stride(o, w);
    }
}

void mx_opt_wide_leave(mx_opt_t *o, const mx_opt_wide_t *w) {
    mx_x64_t *hot = &o->cc.hot;
    for (uint32_t i = 0; i < w->nsums; i++) {
        if (!w->sums[i].is_ordered) {
            mx_opt_loc_t loc = mx_opt_loc(o, w->sums[i].phi);
            int32_t at = (int32_t)offsetof(mx_t, jit.lanes);
            mx_x64_reg_t r = mx_opt_use_g(o, w->sums[i].phi, MX_X64_RAX);
            mx_x64_vmovupd_save(hot, MX_X64_R12, at, w->sums[i].lane);
            for (uint32_t k = 0; k < MX_OPT_LANES; k++) {
                mx_x64_alu_rm(hot, MX_X64_ALU_ADD, r, MX_X64_R12, at + (int32_t)(k * sizeof(uint64_t)));
            }
            if (mx_opt_is_mem(&loc)) {
                mx_x64_store(hot, mx_opt_loc_base(&loc), mx_opt_loc_disp(&loc), r);
            }
        }
    }
    mx_x64_vzeroupper(hot);
}

uint32_t mx_opt_wide_alias(mx_opt_t *o, const mx_opt_wide_t *w, uint8_t **skips) {
    uint32_t pairs[MX_OPT_WIDE_SKIPS][2];
    uint32_t npairs = 0;
    for (uint32_t n = 0; n < w->nbody; n++) {
        const mx_opt_val_t *s = &o->vals[o->body[n]];
        for (uint32_t k = 0; k < w->nbody && s->op == MX_OPT_OP_ASTORE; k++) {
            const mx_opt_val_t *val = &o->vals[o->body[k]];
            bool is_new = (val->op == MX_OPT_OP_ALOAD || val->op == MX_OPT_OP_ASTORE) && val->a != s->a && val->kind == s->kind;
            for (uint32_t i = 0; i < npairs; i++) {
                is_new = is_new && !((pairs[i][0] == s->a && pairs[i][1] == val->a) || (pairs[i][1] == s->a && pairs[i][0] == val->a));
            }
            if (is_new && npairs == MX_OPT_WIDE_SKIPS) {
                return MX_OPT_EXIT;
            } else if (is_new) {
                pairs[npairs][0] = s->a;
                pairs[npairs][1] = val->a;
                npairs += 1;
            }
        }
    }
    for (uint32_t i = 0; i < npairs; i++) {
        mx_opt_cmp(o, pairs[i][0], pairs[i][1]);
        skips[i] = mx_jit_label(&o->cc.hot, MX_X64_CC_E);
    }
    return npairs;
}

void mx_opt_emit_wide(mx_opt_t *o, uint32_t head) {
    mx_x64_t *hot = &o->cc.hot;
    mx_opt_wide_t w = (mx_opt_wide_t) {};
    if (mx_jit_has_avx2()) {
        w = mx_opt_wide_of(o, head);
    }
    if (w.is_ok) {
        mx_opt_lane_assign(o, &w, head);
    }
    if (!w.is_ok) {
        return;
    }
    uint8_t *from = hot->p;
    uint8_t *skips[MX_OPT_WIDE_SKIPS + 2 * MX_JIT_NXMM];
    mx_opt_wide_left(o, &w);
    uint8_t *few = mx_jit_label(hot, MX_X64_CC_L);
    uint32_t nskips = mx_opt_wide_alias(o, &w, skips);
    if (nskips == MX_OPT_EXIT) {
        hot->p = from;
        return;
    }
    if (w.is_small) {
        nskips = mx_opt_wide_small(o, &w, skips, nskips);
    }
    mx_opt_wide_enter(o, &w);
    uint8_t *top = hot->p;
    for (uint32_t n = 0; n < w.nbody; n++) {
        uint32_t v = o->body[n];
        mx_opt_role_t role = o->roles[v];
        if (role == MX_OPT_ROLE_INDEX && v != w.phi && mx_opt_is_address(o, &w, v)) {
            mx_opt_emit_val(o, v);
        } else if ((role == MX_OPT_ROLE_LANE && !mx_opt_is_direct(o, v)) || role == MX_OPT_ROLE_STORE) {
            mx_opt_wide_val(o, v);
        }
        for (uint32_t i = 0; i < w.nsums; i++) {
            if (w.sums[i].next == v) {
                mx_opt_wide_sum(o, &w.sums[i]);
            }
        }
    }
    mx_opt_loc_t phi = mx_opt_loc(o, w.phi);
    mx_opt_loc_t next = mx_opt_loc(o, w.next);
    int32_t by = MX_OPT_LANES;
    if (w.is_rotated && mx_opt_is_address(o, &w, w.next) && mx_opt_loc_same(&phi, &next)) {
        by -= 1;
    }
    for (uint32_t n = 0; n < w.nbody; n++) {
        uint32_t x = o->lanes[o->body[n]];
        if (o->roles[o->body[n]] == MX_OPT_ROLE_INDEX && x != MX_OPT_NO_LANE) {
            mx_x64_vint_rr(hot, MX_X64_MAP_0F, MX_X64_VPADDQ, x, x, w.stride);
        }
    }
    mx_x64_alu_ri(hot, MX_X64_ALU_ADD, (mx_x64_reg_t)phi.at, by);
    mx_opt_wide_left(o, &w);
    uint8_t *end = mx_jit_label(hot, MX_X64_CC_L);
    mx_x64_cmp8_mi(hot, MX_X64_R12, (int32_t)offsetof(mx_t, interrupt), 0);
    mx_x64_jcc(hot, MX_X64_CC_E, top);
    mx_x64_patch(end, hot->p);
    mx_opt_wide_leave(o, &w);
    mx_x64_patch(few, hot->p);
    for (uint32_t i = 0; i < nskips; i++) {
        mx_x64_patch(skips[i], hot->p);
    }
    o->is_bad = o->is_bad || hot->p + MX_JIT_HOP_ROOM > o->vm->jit.hot_end;
}

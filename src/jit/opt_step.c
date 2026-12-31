
#include "opt.h"

uint32_t mx_opt_peek(mx_opt_t *o, uint32_t reg) {
    reg += o->frames[o->frame].off;
    if (reg >= o->nslots || o->now.regs[reg] == 0) {
        o->is_bad = true;
        return 1;
    } else {
        return o->now.regs[reg];
    }
}

uint32_t mx_opt_get(mx_opt_t *o, uint32_t reg) {
    uint32_t v = mx_opt_peek(o, reg);
    o->is_bad = o->is_bad || mx_opt_obj_of(o, v) != NULL;
    return v;
}

void mx_opt_put(mx_opt_t *o, uint32_t reg, uint32_t v) {
    bool is_cell = (reg < o->at->nout && mx_kind_is_cell(o->at->out[reg])) || (reg < o->at->nkinds && mx_kind_is_cell(o->at->kinds[reg]));
    reg += o->frames[o->frame].off;
    if (reg >= o->nslots || is_cell) {
        o->is_bad = true;
    } else {
        o->now.regs[reg] = v;
    }
}

uint32_t mx_opt_arg(mx_opt_t *o, const mx_code_arg_t *arg) {
    if ((arg->tag & 1) != 0) {
        return mx_opt_const(o, arg->value, (mx_kind_t)(arg->tag >> 1));
    } else {
        return mx_opt_get(o, (uint32_t)arg->value);
    }
}

uint32_t mx_opt_arg_any(mx_opt_t *o, const mx_code_arg_t *arg) {
    if ((arg->tag & 1) != 0) {
        return mx_opt_const(o, arg->value, (mx_kind_t)(arg->tag >> 1));
    } else {
        return mx_opt_peek(o, (uint32_t)arg->value);
    }
}

void mx_opt_shift(mx_opt_t *o, uint32_t out, uint32_t a, uint32_t b, bool is_left) {
    mx_opt_op_t op;
    mx_opt_op_t other;
    if (is_left) {
        op = MX_OPT_OP_SHL;
        other = MX_OPT_OP_SHR;
    } else {
        op = MX_OPT_OP_SHR;
        other = MX_OPT_OP_SHL;
    }
    if (mx_opt_is_const(o, b)) {
        int64_t count = (int64_t)mx_opt_at(o, b)->imm;
        if (count <= -64 || count >= 64) {
            mx_opt_put(o, out, mx_opt_int(o, 0));
        } else if (count < 0) {
            mx_opt_put(o, out, mx_opt_bin(o, other, a, mx_opt_int(o, -count)));
        } else {
            mx_opt_put(o, out, mx_opt_bin(o, op, a, b));
        }
    } else {
        o->has_shift = o->has_shift || !o->has_bmi;
        uint32_t guard = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = b, .b = mx_opt_int(o, 64) });
        mx_opt_put(o, out, mx_opt_float_node(o, (mx_opt_val_t) { .op = op, .a = a, .b = b, .c = guard, .kind = MX_KIND_INT }));
    }
}

void mx_opt_step_div(mx_opt_t *o, uint32_t out, uint32_t a, uint32_t b, bool is_mod) {
    mx_opt_put(o, out, mx_opt_div(o, a, b, is_mod));
}

uint32_t mx_opt_div(mx_opt_t *o, uint32_t a, uint32_t b, bool is_mod) {
    const mx_opt_val_t *by = mx_opt_at(o, b);
    bool is_imm = by->op == MX_OPT_OP_CONST;
    int64_t d = (int64_t)by->imm;
    if (is_imm && d > 0 && (d & (d - 1)) == 0 && is_mod) {
        return mx_opt_bin(o, MX_OPT_OP_AND, a, mx_opt_int(o, d - 1));
    } else if (is_imm && d > 0 && d < (INT64_C(1) << 31)) {
        mx_opt_op_t op;
        if (is_mod) {
            op = MX_OPT_OP_MODC;
        } else {
            op = MX_OPT_OP_DIVC;
        }
        return mx_opt_float_node(o, (mx_opt_val_t) { .op = op, .a = a, .imm = (uint64_t)d, .kind = MX_KIND_INT });
    } else {
        mx_opt_op_t op;
        if (is_mod) {
            op = MX_OPT_OP_MOD;
        } else {
            op = MX_OPT_OP_DIV;
        }
        o->has_shift = true;
        uint32_t zero = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_NE, .a = b, .b = mx_opt_int(o, 0) });
        uint32_t minus = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_NE, .a = b, .b = mx_opt_int(o, -1) });
        return mx_opt_float_node(o, (mx_opt_val_t) { .op = op, .a = a, .b = b, .c = zero, .d = minus, .kind = MX_KIND_INT });
    }
}

void mx_opt_guard_small(mx_opt_t *o, uint32_t v) {
    mx_opt_range_t range = mx_opt_range(o, v, 6);
    if (range.lo < -MX_OPT_SMALL_MAX || range.hi >= MX_OPT_SMALL_MAX) {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = mx_opt_bin(o, MX_OPT_OP_ADD, v, mx_opt_int(o, MX_OPT_SMALL_MAX)), .b = mx_opt_int(o, 2 * MX_OPT_SMALL_MAX) });
    }
}

uint32_t mx_opt_for_last(mx_opt_t *o, const mx_code_call_t *op) {
    uint32_t stop = mx_opt_id(o, mx_opt_arg(o, &op->args[0]));
    uint32_t init = mx_opt_id(o, mx_opt_arg(o, &op->args[1]));
    uint32_t step = mx_opt_id(o, mx_opt_arg(o, &op->args[2]));
    bool is_known = mx_opt_is_const(o, step);
    int64_t by = 1;
    if (is_known) {
        by = (int64_t)o->vals[step].imm;
    }
    if ((mx_kind_t)(op->args[0].tag >> 1) == MX_KIND_FLOAT) {
        stop = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GFLOOR, .a = stop, .imm = (uint64_t)(by < 0), .kind = MX_KIND_INT });
    }
    if (is_known && (by == 1 || by == -1)) {
        return stop;
    } else if (is_known && by == 0) {
        o->is_bad = true;
        return stop;
    } else {
        mx_opt_guard_small(o, init);
        mx_opt_guard_small(o, stop);
        if (!is_known) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_GE, .a = step, .b = mx_opt_int(o, 1) });
        }
        if (by < 0) {
            uint32_t size = mx_opt_bin(o, MX_OPT_OP_SUB, mx_opt_int(o, 0), step);
            uint32_t count = mx_opt_div(o, mx_opt_bin(o, MX_OPT_OP_SUB, init, stop), size, false);
            return mx_opt_bin(o, MX_OPT_OP_SUB, init, mx_opt_bin(o, MX_OPT_OP_MUL, count, size));
        } else {
            uint32_t count = mx_opt_div(o, mx_opt_bin(o, MX_OPT_OP_SUB, stop, init), step, false);
            return mx_opt_bin(o, MX_OPT_OP_ADD, init, mx_opt_bin(o, MX_OPT_OP_MUL, count, step));
        }
    }
}

uint32_t mx_opt_as_float(mx_opt_t *o, uint32_t v, mx_kind_t kind) {
    if (kind == MX_KIND_INT) {
        return mx_opt_float(o, MX_OPT_OP_I2F, v, 0);
    } else {
        return v;
    }
}

uint32_t mx_opt_bound(mx_opt_t *o, uint32_t t, uint32_t k) {
    uint32_t at = mx_opt_bin(o, MX_OPT_OP_ADD, k, mx_opt_int(o, -1));
    uint32_t len = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ALEN, .a = t, .kind = MX_KIND_INT });
    return mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = at, .b = len });
}

uint32_t mx_opt_bound_holed(mx_opt_t *o, uint32_t t, uint32_t k) {
    uint32_t at = mx_opt_bin(o, MX_OPT_OP_ADD, k, mx_opt_int(o, -2));
    uint32_t len = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ALEN, .a = t, .kind = MX_KIND_INT });
    uint32_t rest = mx_opt_bin(o, MX_OPT_OP_ADD, len, mx_opt_int(o, -1));
    return mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = at, .b = rest });
}

bool mx_opt_is_mixed(const mx_opt_t *o, uint32_t t) {
    const mx_opt_val_t *val = mx_opt_at(o, t);
    while (val->op == MX_OPT_OP_PHI && val->block != 1 && o->blocks[val->block].is_head) {
        val = mx_opt_at(o, o->states[o->blocks[val->block].pre].regs[val->imm]);
    }
    bool is_entry = val->op == MX_OPT_OP_PARAM || (val->op == MX_OPT_OP_PHI && val->block == 1);
    return is_entry && val->imm < 64 && ((o->rb->tier->opt_mixed >> val->imm) & 1) != 0;
}

mx_code_array_t *mx_opt_array_at(uint8_t *ip, mx_hop_t hop) {
    if (hop == MX_HOP_TABLE_GET_IR) {
        return &((mx_code_get_ir_t *)(void *)ip)->array;
    } else if (hop == MX_HOP_TABLE_GET_IK) {
        return &((mx_code_get_ik_t *)(void *)ip)->array;
    } else if (hop == MX_HOP_TABLE_SET_IR) {
        return &((mx_code_table_set_ir_t *)(void *)ip)->array;
    } else if (hop == MX_HOP_TABLE_SET_IK) {
        return &((mx_code_table_set_ik_t *)(void *)ip)->array;
    } else if (hop == MX_HOP_TABLE_GET) {
        return &((mx_code_get_t *)(void *)ip)->array;
    } else if (hop == MX_HOP_TABLE_SET) {
        return &((mx_code_table_set_t *)(void *)ip)->array;
    } else {
        return NULL;
    }
}

bool mx_opt_is_noted(const mx_opt_t *o, mx_code_array_t array) {
    const mx_code_array_t *site = mx_opt_array_at(o->step->ip, o->step->hop);
    return site != NULL && *site == array;
}

void mx_opt_note_array(mx_opt_t *o, uint32_t t, mx_code_array_t array) {
    for (uint32_t v = 1; v < o->nvals; v++) {
        const mx_opt_val_t *val = &o->vals[v];
        bool is_other = val->op == MX_OPT_OP_GAKIND && (array == MX_CODE_ARRAY_MIXED || val->kind < MX_TABLE_HOLED);
        if (is_other && val->a == t && val->top != 0 && mx_opt_dominates(o, val->block, o->cur)) {
            uint8_t *ip = (uint8_t *)(uintptr_t)val->top;
            *mx_opt_array_at(ip, mx_jit_hop_of(o->vm, (uintptr_t)mx_code_hop(ip))) = array;
            o->has_learned = true;
            o->is_bad = true;
        }
    }
}

bool mx_opt_is_mixed_here(mx_opt_t *o, uint32_t t) {
    if (mx_opt_is_mixed(o, t) || mx_opt_is_noted(o, MX_CODE_ARRAY_MIXED)) {
        mx_opt_note_array(o, t, MX_CODE_ARRAY_MIXED);
        return true;
    } else {
        return mx_opt_find_pinned(o, &(mx_opt_val_t) { .op = MX_OPT_OP_GMIXED, .a = t }) != 0;
    }
}

bool mx_opt_is_holed_here(mx_opt_t *o, uint32_t t, mx_kind_t kind) {
    if (!mx_table_can_hole(kind)) {
        return false;
    } else if (mx_opt_is_noted(o, MX_CODE_ARRAY_HOLED)) {
        mx_opt_note_array(o, t, MX_CODE_ARRAY_HOLED);
        return true;
    } else {
        return mx_opt_find_pinned(o, &(mx_opt_val_t) { .op = MX_OPT_OP_GAKIND, .a = t, .kind = MX_TABLE_HOLED | kind }) != 0;
    }
}

uint32_t mx_opt_guard_typed(mx_opt_t *o, uint32_t t, mx_kind_t kind) {
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_GAKIND, .a = mx_opt_id(o, t), .kind = kind };
    if (mx_opt_array_at(o->step->ip, o->step->hop) != NULL) {
        val.top = (uint64_t)(uintptr_t)o->step->ip;
    }
    if (o->blocks[o->part].is_elem && o->blocks[o->cur].depth > 1) {
        return mx_opt_pinned_here(o, val);
    } else {
        return mx_opt_guard_kind(o, val);
    }
}

uint32_t mx_opt_guard_kind(mx_opt_t *o, mx_opt_val_t val) {
    if (o->blocks[o->part].is_kind) {
        return mx_opt_pinned_here(o, val);
    } else {
        return mx_opt_guard(o, val);
    }
}

void mx_opt_branch_kind(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step, const mx_opt_succs_t *next) {
    const mx_code_get_sk_t *sk = (const void *)step->ip;
    uint32_t t = mx_opt_id(o, mx_opt_get(o, mx_opt_table_reg(step->hop, step->ip)));
    mx_kind_t want = next->at[0].kind;
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_KLOAD, .kind = MX_KIND_INT };
    if (step->hop == MX_HOP_TABLE_GET_SK) {
        mx_opt_place_of_t at = mx_opt_entry(o, t, sk->slot, sk->alt, sk->key, MX_KIND_MIXED);
        val.a = at.base;
        val.c = at.guard;
        val.imm = at.slot * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val_kind);
    } else {
        uint32_t k = mx_opt_key(o, step);
        if (mx_opt_is_mixed_here(o, t)) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMIXED, .a = t });
            val.c = mx_opt_bound(o, t, k);
            val.a = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABASE, .a = t, .kind = MX_KIND_INT });
            mx_opt_index_t at = mx_opt_index_of(o, mx_opt_pair_index(o, k));
            val.b = at.base;
            val.imm = (uint64_t)((at.off - 2) * (int64_t)sizeof(mx_val_t));
        } else {
            val.a = t;
            val.imm = offsetof(mx_obj_table_t, akind);
            if (mx_opt_is_holed_here(o, t, want)) {
                want |= MX_TABLE_HOLED;
            }
        }
    }
    val.a = mx_opt_id(o, val.a);
    val.c = mx_opt_id(o, val.c);
    o->blocks[b].term = MX_OPT_TERM_BR;
    o->blocks[b].cc = MX_X64_CC_E;
    o->blocks[b].a = mx_opt_float_node(o, val);
    o->blocks[b].b = mx_opt_int(o, want);
}

_Static_assert(offsetof(mx_obj_t, kind) == 0 &&offsetof(mx_obj_t, val) == sizeof(mx_val_t) && sizeof(mx_obj_t) == 2 * sizeof(mx_val_t), "a mixed element is a word for the kind and one for the value");

uint32_t mx_opt_pair_index(mx_opt_t *o, uint32_t k) {
    mx_opt_index_t at = mx_opt_index_of(o, k);
    uint32_t off = mx_opt_int(o, at.off * 2);
    if (at.base == 0) {
        return off;
    } else {
        return mx_opt_bin(o, MX_OPT_OP_ADD, mx_opt_bin(o, MX_OPT_OP_SHL, at.base, mx_opt_int(o, 1)), off);
    }
}

mx_opt_elem_t mx_opt_elem(mx_opt_t *o, uint32_t t, uint32_t k, mx_kind_t kind) {
    t = mx_opt_id(o, t);
    if (mx_opt_is_mixed_here(o, t)) {
        uint32_t mixed = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMIXED, .a = t });
        uint32_t guard = mx_opt_bound(o, t, k);
        uint32_t base = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABASE, .a = t, .kind = MX_KIND_INT });
        uint32_t index = mx_opt_pair_index(o, k);
        mx_opt_val_t want = (mx_opt_val_t) { .op = MX_OPT_OP_GELEM, .a = base, .b = index, .c = guard, .d = mixed, .imm = UINT64_MAX - 1, .kind = kind };
        if (mx_opt_get_rec(o->step->hop, o->step->ip) != NULL) {
            want.top = (uint64_t)(uintptr_t)o->step->ip;
        }
        uint32_t elem = mx_opt_guard_kind(o, want);
        return (mx_opt_elem_t) { .guard = elem, .typed = mixed, .index = index };
    } else if (mx_opt_is_holed_here(o, t, kind)) {
        uint32_t holed = mx_opt_guard_typed(o, t, MX_TABLE_HOLED | kind);
        return (mx_opt_elem_t) { .guard = mx_opt_bound_holed(o, t, k), .typed = holed, .index = k };
    } else {
        uint32_t typed = mx_opt_guard_typed(o, t, kind);
        return (mx_opt_elem_t) { .guard = mx_opt_bound(o, t, k), .typed = typed, .index = k };
    }
}

uint32_t mx_opt_entries(mx_opt_t *o, uint32_t t, uint32_t size) {
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_ENTRIES, .a = mx_opt_id(o, t), .imm = size, .kind = MX_KIND_INT };
    for (uint32_t s = size; s <= size + MX_OPT_SIZES; s++) {
        mx_opt_val_t exact = val;
        exact.op = MX_OPT_OP_GROOM;
        exact.imm = s;
        val.imm = s;
        uint32_t v = mx_opt_find_pinned(o, &exact);
        if (v == 0) {
            v = mx_opt_find_pinned(o, &val);
        }
        if (v != 0) {
            return v;
        }
    }
    val.imm = size;
    return mx_opt_guard(o, val);
}

void mx_opt_branch_way(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step) {
    const mx_code_get_sk_t *op = (const void *)step->ip;
    const mx_jit_layout_t *layout = &o->vm->jit.layout;
    uint32_t t = mx_opt_id(o, mx_opt_get(o, op->t));
    o->blocks[b].term = MX_OPT_TERM_BR;
    o->blocks[b].cc = MX_X64_CC_E;
    if (mx_opt_has_metas(o, op->chains)) {
        o->blocks[b].a = mx_opt_meta_of(o, t);
        o->blocks[b].b = mx_opt_meta_ref(o, &op->chains->ways[0]);
    } else {
        uint32_t head = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_KLOAD, .a = t, .imm = layout->hash_room.off, .kind = MX_KIND_INT });
        o->blocks[b].a = mx_opt_bin(o, MX_OPT_OP_AND, head, mx_opt_int(o, UINT8_MAX));
        o->blocks[b].b = mx_opt_int(o, mx_jit_room_code(layout, op->chains->ways[0].levels[0].size));
    }
}

bool mx_opt_is_tested(const mx_opt_t *o, uint32_t a, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[o->cur];
    if (block->npreds != 1) {
        return false;
    } else {
        const mx_opt_block_t *from = &o->blocks[block->preds[0]];
        bool is_first = from->term == MX_OPT_TERM_BR && from->cc == MX_X64_CC_E && from->succs[0] == o->cur && from->succs[1] != o->cur;
        return is_first && mx_opt_id(o, from->a) == a && mx_opt_id(o, from->b) == b;
    }
}

uint32_t mx_opt_meta_of(mx_opt_t *o, uint32_t t) {
    return mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_TMETA, .a = t, .kind = o->vm->kinds.table });
}

uint32_t mx_opt_meta_ref(mx_opt_t *o, const mx_code_chain_t *chain) {
    return mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ONLY, .imm = (uint64_t)(uintptr_t)&chain->meta->ptr, .kind = o->vm->kinds.table });
}

uint32_t mx_opt_guard_walk(mx_opt_t *o, mx_opt_val_t val, bool is_fixed) {
    if (is_fixed) {
        return mx_opt_guard(o, val);
    } else {
        return mx_opt_guard_kind(o, val);
    }
}

void mx_opt_absent(mx_opt_t *o, uint32_t t, uint64_t key, const mx_code_level_t *level, bool is_fixed) {
    if (level->is_clear) {
        mx_opt_guard_walk(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCLEAR, .a = t, .imm = key }, is_fixed);
    } else {
        uint32_t entries = mx_opt_guard_walk(o, (mx_opt_val_t) { .op = MX_OPT_OP_GROOM, .a = t, .imm = level->size, .kind = MX_KIND_INT }, is_fixed);
        uint32_t extra = (uint32_t)level->probes | ((uint32_t)level->has_hole << 8) | ((uint32_t)level->size << 16);
        mx_opt_guard_walk(o, (mx_opt_val_t) { .op = MX_OPT_OP_GABSENT, .a = entries, .imm = key, .extra = extra }, is_fixed);
    }
}

uint32_t mx_opt_index(mx_opt_t *o, uint32_t t, uint32_t index, bool is_fixed) {
    return mx_opt_guard_walk(o, (mx_opt_val_t) { .op = MX_OPT_OP_GINDEX, .a = t, .imm = index, .kind = o->vm->kinds.table }, is_fixed);
}

uint32_t mx_opt_step_walk(mx_opt_t *o, uint32_t t, uint64_t key, const mx_code_chain_t *chain, mx_kind_t kind) {
    bool is_fixed = mx_opt_has_meta(o, chain);
    uint32_t from = 0;
    if (is_fixed) {
        uint32_t meta = mx_opt_meta_of(o, t);
        uint32_t ref = mx_opt_meta_ref(o, chain);
        mx_opt_absent(o, t, key, &chain->levels[0], false);
        if (!mx_opt_is_tested(o, meta, ref)) {
            mx_opt_guard_kind(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = meta, .b = ref });
        }
        t = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GINDEX, .a = ref, .imm = chain->levels[0].index, .extra = 1, .kind = o->vm->kinds.table });
        from = 1;
    } else if (o->way != 0 && !chain->levels[0].is_empty) {
        mx_opt_guard_kind(o, (mx_opt_val_t) { .op = MX_OPT_OP_GROOM, .a = t, .imm = chain->levels[0].size, .kind = MX_KIND_INT });
    }
    for (uint32_t i = from; i < chain->n; i++) {
        mx_opt_absent(o, t, key, &chain->levels[i], is_fixed);
        t = mx_opt_index(o, t, chain->levels[i].index, is_fixed);
    }
    if (chain->is_absent) {
        mx_opt_absent(o, t, key, &chain->levels[chain->n], is_fixed);
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = t });
        return 0;
    } else {
        uint32_t entries = mx_opt_entries(o, t, mx_jit_size_for(chain->slot));
        uint32_t guard = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GKEY, .a = entries, .imm = key, .extra = chain->slot, .kind = kind });
        return mx_opt_load(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLOAD, .a = entries, .c = guard, .imm = key, .extra = chain->slot, .kind = kind }, key);
    }
}

uint32_t mx_opt_slot_of(const mx_opt_t *o, uint32_t t, uint32_t slot, uint32_t alt, uint64_t key) {
    uint32_t hash = ((const mx_str_t *)(uintptr_t)key)->hash;
    for (uint32_t s = 0; s <= MX_OPT_FORK_SIZE; s++) {
        size_t home = hash & (mx_table_hash_cap_of((uint8_t)s) - 1);
        bool is_sized = mx_opt_find_pinned(o, &(mx_opt_val_t) { .op = MX_OPT_OP_GROOM, .a = t, .imm = s, .kind = MX_KIND_INT }) != 0;
        if (is_sized && home == slot) {
            return slot;
        } else if (is_sized && home == alt) {
            return alt;
        }
    }
    return UINT32_MAX;
}

mx_opt_place_of_t mx_opt_entry(mx_opt_t *o, uint32_t t, uint32_t slot, uint32_t alt, uint64_t key, mx_kind_t kind) {
    bool has_alt = alt < MX_OPT_SLOT_MAX && alt != slot;
    if (has_alt && !o->is_careful) {
        uint32_t known = mx_opt_slot_of(o, mx_opt_id(o, t), slot, alt, key);
        if (known != UINT32_MAX) {
            slot = known;
            has_alt = false;
        }
    }
    if (has_alt && !o->is_alt) {
        mx_version_tier(o->rb)->has_opt_alt = true;
    }
    if (has_alt && o->is_alt) {
        uint32_t lo = slot;
        uint32_t hi = alt;
        if (alt < slot) {
            lo = alt;
            hi = slot;
        }
        o->has_shift = true;
        uint32_t entries = mx_opt_entries(o, t, mx_jit_size_for(lo));
        uint32_t at = mx_opt_guard_kind(o, (mx_opt_val_t) { .op = MX_OPT_OP_GSLOT, .a = entries, .b = mx_opt_int(o, kind), .c = mx_opt_int(o, hi), .d = mx_opt_id(o, t), .imm = key, .extra = lo, .kind = MX_KIND_INT });
        return (mx_opt_place_of_t) { .base = at, .guard = at };
    } else {
        uint32_t entries = mx_opt_entries(o, t, mx_jit_size_for(slot));
        mx_opt_val_t want = (mx_opt_val_t) { .op = MX_OPT_OP_GKEY, .a = entries, .imm = key, .extra = slot, .kind = kind };
        if (o->step != NULL && mx_opt_get_rec(o->step->hop, o->step->ip) != NULL) {
            want.top = (uint64_t)(uintptr_t)o->step->ip;
        }
        uint32_t guard = mx_opt_guard_kind(o, want);
        return (mx_opt_place_of_t) { .base = o->vals[guard].a, .guard = guard, .slot = slot };
    }
}

mx_opt_val_t mx_opt_upval_of(mx_opt_t *o, uint32_t index, mx_kind_t kind) {
    uint32_t at = mx_opt_class_find(o, MX_OPT_OP_UPVAL, 0);
    uint32_t head = o->blocks[o->cur].loop;
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_UPVAL, .a = mx_opt_id(o, mx_opt_get(o, 0)), .imm = index, .kind = kind };
    if (at < MX_OPT_CLASSES) {
        val.memory = o->now.memory[at];
    }
    if (head != 0 && mx_opt_is_outside(o, val.a, head)) {
        uint32_t guard = mx_opt_known_fn(o, val.a);
        val.c = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_UVALUE, .a = val.a, .c = guard, .imm = index, .kind = MX_KIND_INT });
        val.d = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_UKIND, .a = val.a, .c = guard, .imm = index, .kind = MX_KIND_INT });
    }
    return val;
}

uint32_t mx_opt_known_fn(mx_opt_t *o, uint32_t fn) {
    const mx_opt_frame_t *frame = &o->frames[o->frame];
    if (o->frame == 0) {
        return 0;
    } else {
        mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_GFUNC, .a = fn, .imm = (uint64_t)(uintptr_t)frame->rb->block };
        if (frame->is_pair && !frame->is_only) {
            return mx_opt_pinned_here(o, val);
        } else {
            return mx_opt_guard(o, val);
        }
    }
}

uint32_t mx_opt_only(mx_opt_t *o, const mx_ir_func_t *func) {
    return mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ONLY, .imm = (uint64_t)(uintptr_t)&func->only, .kind = MX_KIND_CLOSURE });
}

bool mx_opt_is_only(const mx_opt_t *o, uint32_t fn, const mx_ir_func_t *func) {
    const mx_opt_val_t *val = mx_opt_at(o, fn);
    return val->op == MX_OPT_OP_ONLY && val->imm == (uint64_t)(uintptr_t)&func->only;
}

bool mx_opt_is_fixed(const mx_opt_t *o, const mx_ir_func_t *func, uint32_t index) {
    const mx_ir_var_t *var = func->upvals[index].var;
    return func->closures == MX_IR_CLOSURES_ONE && var != NULL && !var->is_assigned && o->vm->jit.pokes < MX_OPT_POKES;
}

uint32_t mx_opt_fixed(mx_opt_t *o, mx_obj_t value) {
    if (value.kind == MX_KIND_INT || value.kind == MX_KIND_FLOAT || value.kind == MX_KIND_BOOLEAN || value.kind == MX_KIND_FFI) {
        return mx_opt_const(o, value.val.bits, value.kind);
    } else if (value.kind == MX_KIND_CLOSURE && mx_obj_get_closure(value)->block->func->only == mx_obj_get_closure(value)) {
        return mx_opt_only(o, mx_obj_get_closure(value)->block->func);
    } else {
        return 0;
    }
}

uint32_t mx_opt_guard_callee(mx_opt_t *o, uint32_t fn, const mx_ir_block_t *body) {
    if (mx_opt_is_only(o, fn, body->func)) {
        return fn;
    } else if (body->func->closures == MX_IR_CLOSURES_ONE) {
        uint32_t only = mx_opt_only(o, body->func);
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = fn, .b = only });
        mx_opt_obj_swap(o, fn, only);
        return only;
    } else {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GFUNC, .a = fn, .imm = (uint64_t)(uintptr_t)body });
        return fn;
    }
}

uint32_t mx_opt_upval(mx_opt_t *o, uint32_t index, mx_kind_t kind) {
    const mx_ir_func_t *func = mx_opt_frame_func(o, o->frame);
    uint32_t fn = mx_opt_get(o, 0);
    if (mx_opt_is_fixed(o, func, index) && (o->frame == 0 || mx_opt_is_only(o, fn, func))) {
        mx_obj_t value = mx_upval_get(func->only->upvals[index]);
        uint32_t fixed = 0;
        if (value.kind == kind) {
            fixed = mx_opt_fixed(o, value);
        }
        if (fixed != 0) {
            mx_opt_guard_callee(o, fn, func->head);
            o->has_fixed = true;
            return fixed;
        }
    }
    mx_opt_val_t val = mx_opt_upval_of(o, index, kind);
    const mx_opt_val_t *last = &o->vals[val.memory];
    if (last->op == MX_OPT_OP_USTORE && last->a == val.a && last->imm == index && last->kind == kind) {
        return last->b;
    } else {
        return mx_opt_guard(o, val);
    }
}

void mx_opt_step_upval_set(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_upval_set_t *op = (const void *)step->ip;
    uint32_t v = mx_opt_id(o, mx_opt_arg(o, &op->v));
    mx_opt_val_t val = mx_opt_upval_of(o, op->index, (mx_kind_t)(op->v.tag >> 1));
    val.extra = (uint32_t)(mx_opt_find_pinned(o, &val) != 0);
    val.op = MX_OPT_OP_USTORE;
    val.b = v;
    mx_opt_store(o, val, MX_OPT_OP_UPVAL, 0);
}

uint32_t mx_opt_step_chain(mx_opt_t *o, const mx_opt_step_t *step, uint32_t t) {
    const mx_code_get_sk_t *op = (const void *)step->ip;
    uint32_t at = mx_opt_class_find(o, MX_OPT_OP_SLOAD, op->key);
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_GCHAIN, .a = t, .imm = op->key, .extra = (uint32_t)mx_opt_has_nil(op, step->kind), .top = (uint64_t)(uintptr_t)op->chains, .kind = step->kind };
    if (at < MX_OPT_CLASSES) {
        val.memory = o->now.memory[at];
    }
    o->has_shift = true;
    val.c = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GSTD, .imm = MX_OP_GET });
    if (op->chains->n == 1) {
        return mx_opt_step_walk(o, t, op->key, &op->chains->ways[0], step->kind);
    } else if (o->way != 0) {
        return mx_opt_step_walk(o, t, op->key, &op->chains->ways[o->way - 1], step->kind);
    } else if (mx_opt_has_one_index(op->chains)) {
        val.b = mx_opt_index(o, t, op->chains->ways[0].levels[0].index, false);
    }
    if (step->kind == MX_KIND_NIL) {
        val.extra = 1;
        uint32_t none = mx_opt_guard(o, val);
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = none, .b = mx_opt_int(o, 0) });
        return 0;
    } else {
        mx_opt_val_t maybe = val;
        maybe.extra = 1;
        uint32_t found = mx_opt_find_pinned(o, &maybe);
        if (found != 0 && val.extra == 0) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_NE, .a = found, .b = mx_opt_int(o, 0) });
            return found;
        } else {
            return mx_opt_guard(o, val);
        }
    }
}

uint32_t mx_opt_guard_table(mx_opt_t *o, uint32_t t) {
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = t });
    return mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ALEN, .a = t, .kind = MX_KIND_INT });
}

void mx_opt_step_absent(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_get_ir_t *ir = (const void *)step->ip;
    const mx_code_get_ik_t *ik = (const void *)step->ip;
    uint32_t t = mx_opt_id(o, mx_opt_get(o, ir->t));
    uint32_t k;
    if (step->hop == MX_HOP_TABLE_GET_IR) {
        k = mx_opt_id(o, mx_opt_get(o, ir->k));
    } else {
        k = mx_opt_int(o, ik->k);
    }
    uint32_t len = mx_opt_guard_table(o, t);
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GNOHASH, .a = t });
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_GE, .a = mx_opt_bin(o, MX_OPT_OP_ADD, k, mx_opt_int(o, -1)), .b = len });
    mx_opt_put(o, ir->out, 0);
}

void mx_opt_guard_fn(mx_opt_t *o, const mx_code_call_t *op) {
    if ((op->fn.tag & 1) == 0) {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = mx_opt_arg(o, &op->fn), .b = mx_opt_int(o, (int64_t)op->ffi) });
    }
}

uint32_t mx_opt_byte(mx_opt_t *o, uint32_t s, uint32_t k) {
    uint32_t flat = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GFLAT, .a = s });
    uint32_t at = mx_opt_bin(o, MX_OPT_OP_ADD, k, mx_opt_int(o, -1));
    uint32_t len = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLEN, .a = s, .kind = MX_KIND_INT });
    uint32_t guard = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = at, .b = len });
    uint32_t buf = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SBUF, .a = s, .c = flat, .kind = MX_KIND_INT });
    return mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_BLOAD, .a = buf, .b = k, .c = guard, .imm = UINT64_MAX, .kind = MX_KIND_INT });
}

void mx_opt_guard_interned(mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = mx_opt_at(o, v);
    if (val->op != MX_OPT_OP_CONST || !((const mx_str_t *)(uintptr_t)val->imm)->is_interned) {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GINTERN, .a = v });
    }
}

bool mx_opt_is_proved(const mx_opt_t *o, const mx_opt_val_t *val) {
    const mx_opt_block_t *block = &o->blocks[o->cur];
    if (!block->is_elem || block->loop == 0 || val->op != MX_OPT_OP_GCMP || val->cc != MX_X64_CC_B || mx_opt_is_outside(o, val->a, block->loop)) {
        return false;
    } else {
        const mx_opt_block_t *from = &o->blocks[block->preds[0]];
        return mx_opt_id(o, from->a) == val->a && mx_opt_id(o, from->b) == val->b;
    }
}

void mx_opt_step_inext(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_call_t *op = (const void *)step->ip;
    uint32_t t = mx_opt_id(o, mx_opt_arg(o, &op->args[0]));
    uint32_t k = mx_opt_bin(o, MX_OPT_OP_ADD, mx_opt_arg(o, &op->args[1]), mx_opt_int(o, 1));
    mx_opt_elem_t elem = mx_opt_elem(o, t, k, step->kind);
    uint32_t base = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABASE, .a = t, .kind = MX_KIND_INT });
    uint32_t v = mx_opt_load(o, (mx_opt_val_t) { .op = MX_OPT_OP_ALOAD, .a = base, .b = elem.index, .c = elem.guard, .d = elem.typed, .imm = UINT64_MAX, .kind = step->kind }, step->kind);
    mx_opt_put(o, op->rec->out, k);
    mx_opt_put(o, op->rec->out + 1u, v);
}

void mx_opt_branch_inext(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step) {
    const mx_code_call_t *op = (const void *)step->ip;
    mx_opt_guard_fn(o, op);
    uint32_t t = mx_opt_id(o, mx_opt_arg(o, &op->args[0]));
    uint32_t i = mx_opt_id(o, mx_opt_arg(o, &op->args[1]));
    uint32_t len = mx_opt_guard_table(o, t);
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GNOHASH, .a = t });
    o->blocks[b].term = MX_OPT_TERM_BR;
    o->blocks[b].cc = MX_X64_CC_B;
    o->blocks[b].a = i;
    o->blocks[b].b = len;
}

void mx_opt_branch_elem(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step) {
    const mx_code_get_ir_t *op = (const void *)step->ip;
    uint32_t t = mx_opt_id(o, mx_opt_get(o, op->t));
    uint32_t k = mx_opt_id(o, mx_opt_get(o, op->k));
    uint32_t len = mx_opt_guard_table(o, t);
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GNOHASH, .a = t, .extra = 1 });
    o->blocks[b].term = MX_OPT_TERM_BR;
    o->blocks[b].cc = MX_X64_CC_B;
    o->blocks[b].a = mx_opt_bin(o, MX_OPT_OP_ADD, k, mx_opt_int(o, -1));
    o->blocks[b].b = len;
}

void mx_opt_branch_same(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step) {
    const mx_code_meta_cmp_t *op = (const void *)step->ip;
    uint32_t x = mx_opt_id(o, mx_opt_arg(o, &op->a));
    uint32_t y = mx_opt_id(o, mx_opt_arg(o, &op->b));
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GSTD, .imm = MX_OP_EQ });
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = x });
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = y });
    o->blocks[b].term = MX_OPT_TERM_BR;
    o->blocks[b].cc = MX_X64_CC_E;
    o->blocks[b].a = x;
    o->blocks[b].b = y;
}

void mx_opt_branch_mixed(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step) {
    const mx_code_br_rr_t *op = (const void *)step->ip;
    mx_opt_block_t *block = &o->blocks[b];
    bool is_int_first = step->hop <= MX_HOP_BR_EQ_INT_F64;
    uint32_t x = mx_opt_get(o, op->a);
    uint32_t y = mx_opt_get(o, op->b);
    uint32_t i = y;
    if (is_int_first) {
        i = x;
        block->term = (mx_opt_term_t)(MX_OPT_TERM_FLT + (step->hop - MX_HOP_BR_LT_INT_F64));
    } else {
        block->term = (mx_opt_term_t)(MX_OPT_TERM_FLT + (step->hop - MX_HOP_BR_LT_F64_INT));
    }
    mx_opt_range_t range = mx_opt_range(o, i, 6);
    if (range.lo < -MX_OPT_EXACT_MAX || range.hi > MX_OPT_EXACT_MAX) {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_B, .a = mx_opt_bin(o, MX_OPT_OP_ADD, i, mx_opt_int(o, MX_OPT_EXACT_MAX)), .b = mx_opt_int(o, 2 * MX_OPT_EXACT_MAX) });
    }
    uint32_t f = mx_opt_float(o, MX_OPT_OP_I2F, i, 0);
    if (is_int_first) {
        block->a = f;
        block->b = y;
    } else {
        block->a = x;
        block->b = f;
    }
}

void mx_opt_barrier(mx_opt_t *o, uint32_t t, mx_kind_t kind) {
    if (mx_jit_kind_is_ref(kind)) {
        mx_opt_pinned_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_BARRIER, .a = mx_opt_id(o, t) }, false);
    }
}

void mx_opt_step_set(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_table_set_sk_t *sk = (const void *)step->ip;
    uint32_t to = 0;
    if (step->hop == MX_HOP_TABLE_SET_SK) {
        to = mx_opt_id(o, mx_opt_peek(o, sk->t));
    }
    if (mx_opt_obj_of(o, to) != NULL) {
        mx_opt_step_field(o, to, sk->key, &sk->v, false);
    } else if (step->hop == MX_HOP_TABLE_SET_SK) {
        const mx_code_table_set_sk_t *op = (const void *)step->ip;
        mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
        uint32_t v = mx_opt_arg(o, &op->v);
        uint32_t t = mx_opt_id(o, mx_opt_get(o, op->t));
        mx_opt_place_of_t at = mx_opt_entry(o, t, op->desc.slot, op->desc.alt, op->key, kind);
        mx_opt_barrier(o, t, kind);
        mx_opt_store(o, (mx_opt_val_t) { .op = MX_OPT_OP_SSTORE, .a = at.base, .b = v, .c = at.guard, .imm = op->key, .extra = at.slot, .kind = kind }, MX_OPT_OP_SLOAD, op->key);
    } else {
        const mx_code_table_set_ir_t *ir = (const void *)step->ip;
        const mx_code_arg_t *arg;
        if (step->hop == MX_HOP_TABLE_SET_IR) {
            arg = &ir->v;
        } else if (step->hop == MX_HOP_TABLE_SET_IK) {
            arg = &((const mx_code_table_set_ik_t *)(const void *)step->ip)->v;
        } else {
            arg = &((const mx_code_table_set_t *)(const void *)step->ip)->v;
        }
        uint32_t k = mx_opt_key(o, step);
        uint32_t t = mx_opt_id(o, mx_opt_get(o, mx_opt_table_reg(step->hop, step->ip)));
        uint32_t v = mx_opt_arg(o, arg);
        mx_kind_t kind = (mx_kind_t)(arg->tag >> 1);
        if (o->is_append && step->hop == MX_HOP_TABLE_SET_IR && mx_opt_is_append_site(ir) && !mx_opt_is_mixed_here(o, t) && !mx_opt_is_holed_here(o, t, kind)) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = t });
            mx_opt_guard_typed(o, t, kind);
            mx_opt_barrier(o, t, kind);
            mx_opt_append(o, (mx_opt_val_t) { .op = MX_OPT_OP_APPEND, .a = t, .b = k, .c = mx_opt_id(o, v), .imm = UINT64_MAX, .kind = kind });
        } else {
            mx_opt_elem_t elem = mx_opt_elem(o, t, k, kind);
            uint32_t base = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABASE, .a = t, .kind = MX_KIND_INT });
            mx_opt_barrier(o, t, kind);
            mx_opt_store(o, (mx_opt_val_t) { .op = MX_OPT_OP_ASTORE, .a = base, .b = elem.index, .c = v, .d = elem.guard, .imm = UINT64_MAX, .kind = kind }, MX_OPT_OP_ALOAD, kind);
        }
    }
}

uint32_t mx_opt_key(mx_opt_t *o, const mx_opt_step_t *step) {
    if (step->hop == MX_HOP_TABLE_GET_IR) {
        return mx_opt_id(o, mx_opt_get(o, ((const mx_code_get_ir_t *)(const void *)step->ip)->k));
    } else if (step->hop == MX_HOP_TABLE_SET_IR) {
        return mx_opt_id(o, mx_opt_get(o, ((const mx_code_table_set_ir_t *)(const void *)step->ip)->k));
    } else if (step->hop == MX_HOP_TABLE_GET_IK) {
        return mx_opt_int(o, ((const mx_code_get_ik_t *)(const void *)step->ip)->k);
    } else if (step->hop == MX_HOP_TABLE_SET_IK) {
        return mx_opt_int(o, ((const mx_code_table_set_ik_t *)(const void *)step->ip)->k);
    } else {
        const mx_code_arg_t *k = &((const mx_code_get_t *)(const void *)step->ip)->k;
        if (step->hop == MX_HOP_TABLE_SET) {
            k = &((const mx_code_table_set_t *)(const void *)step->ip)->k;
        }
        return mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GWHOLE, .a = mx_opt_arg(o, k), .kind = MX_KIND_INT });
    }
}

void mx_opt_step_method(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_method_get_t *op = (const void *)step->ip;
    uint32_t t = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETHODS, .imm = op->kind, .kind = o->vm->kinds.table });
    mx_opt_place_of_t at = mx_opt_entry(o, t, op->slot, MX_OPT_SLOT_MAX, op->key, step->kind);
    mx_opt_put(o, op->out, mx_opt_load(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLOAD, .a = at.base, .c = at.guard, .imm = op->key, .extra = at.slot, .kind = step->kind }, op->key));
}

void mx_opt_step_math(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_rrr_t *rrr = (const void *)step->ip;
    const mx_code_rri_t *rri = (const void *)step->ip;
    uint32_t form = (step->hop - MX_HOP_IDIV_F64_RR) % 3;
    uint32_t a = mx_opt_get(o, rrr->a);
    uint32_t b;
    if (step->hop == MX_HOP_POW_INT_INT) {
        a = mx_opt_float(o, MX_OPT_OP_I2F, a, 0);
        b = mx_opt_float(o, MX_OPT_OP_I2F, mx_opt_get(o, rrr->b), 0);
    } else if (form == MX_JIT_FORM_RR) {
        b = mx_opt_get(o, rrr->b);
    } else if (form == MX_JIT_FORM_RI) {
        b = mx_opt_const(o, rri->imm, MX_KIND_FLOAT);
    } else {
        b = a;
        a = mx_opt_const(o, rri->imm, MX_KIND_FLOAT);
    }
    uint32_t got;
    if (step->hop >= MX_HOP_IDIV_F64_RR && step->hop <= MX_HOP_IDIV_F64_IR) {
        got = mx_opt_float(o, MX_OPT_OP_FFLOOR, mx_opt_float(o, MX_OPT_OP_FDIV, a, b), 0);
    } else if (step->hop == MX_HOP_MOD_F64_RI && mx_jit_is_pow2_f64(rri->imm)) {
        got = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_FMODP, .a = mx_opt_id(o, a), .imm = rri->imm, .kind = MX_KIND_FLOAT });
    } else {
        mx_opt_math_t *fn = pow;
        if (step->hop >= MX_HOP_MOD_F64_RR && step->hop <= MX_HOP_MOD_F64_IR) {
            fn = mx_num_fmod;
        }
        got = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_FCALL, .a = mx_opt_id(o, a), .b = mx_opt_id(o, b), .imm = (uint64_t)(uintptr_t)fn, .kind = MX_KIND_FLOAT });
    }
    mx_opt_put(o, rrr->out, got);
}

void mx_opt_step_number(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_get_sk_t *sk = (const void *)step->ip;
    uint32_t t = mx_opt_id(o, mx_opt_peek(o, mx_opt_table_reg(step->hop, step->ip)));
    const mx_opt_obj_t *obj = mx_opt_obj_of(o, t);
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_GNUM, .kind = MX_KIND_FLOAT };
    if (obj != NULL) {
        uint32_t i = obj->n;
        if (step->hop == MX_HOP_TABLE_GET_SK) {
            i = mx_opt_obj_field(obj, sk->key);
        }
        if (i == obj->n || !mx_kind_is_number(obj->kinds[i])) {
            o->is_bad = true;
        } else {
            mx_opt_put(o, sk->out, mx_opt_as_float(o, obj->vals[i], obj->kinds[i]));
        }
    } else if (step->hop == MX_HOP_TABLE_GET_SK) {
        uint32_t at = mx_opt_class_find(o, MX_OPT_OP_SLOAD, sk->key);
        mx_opt_place_of_t place = mx_opt_entry(o, t, sk->slot, sk->alt, sk->key, MX_KIND_MIXED);
        val.a = place.base;
        val.c = place.guard;
        val.imm = place.slot * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val);
        if (at < MX_OPT_CLASSES) {
            val.memory = o->now.memory[at];
        }
        mx_opt_put(o, sk->out, mx_opt_guard(o, val));
    } else {
        uint32_t floats = mx_opt_class_find(o, MX_OPT_OP_ALOAD, MX_KIND_FLOAT);
        uint32_t ints = mx_opt_class_find(o, MX_OPT_OP_ALOAD, MX_KIND_INT);
        uint32_t k = mx_opt_key(o, step);
        uint32_t index = k;
        if (mx_opt_is_mixed_here(o, t)) {
            val.form = MX_OPT_NUMBER_PAIR;
            val.d = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMIXED, .a = t });
            index = mx_opt_pair_index(o, k);
        } else {
            val.form = MX_OPT_NUMBER_TYPED;
            val.d = t;
            val.top = (uint64_t)(uintptr_t)step->ip;
        }
        val.c = mx_opt_bound(o, t, k);
        val.a = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABASE, .a = t, .kind = MX_KIND_INT });
        mx_opt_index_t at = mx_opt_index_of(o, index);
        val.b = at.base;
        val.imm = (uint64_t)((at.off - 1) * (int64_t)sizeof(mx_val_t));
        if (floats < MX_OPT_CLASSES) {
            val.memory = o->now.memory[floats];
        }
        if (ints < MX_OPT_CLASSES) {
            val.extra = o->now.memory[ints];
        }
        mx_opt_put(o, sk->out, mx_opt_guard(o, val));
    }
}

void mx_opt_step_get(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_get_ir_t *ir = (const void *)step->ip;
    const mx_code_get_sk_t *sk = (const void *)step->ip;
    uint32_t t = mx_opt_id(o, mx_opt_peek(o, mx_opt_table_reg(step->hop, step->ip)));
    const mx_opt_obj_t *obj = mx_opt_obj_of(o, t);
    if (obj != NULL) {
        uint32_t i = obj->n;
        if (step->hop == MX_HOP_TABLE_GET_SK) {
            i = mx_opt_obj_field(obj, sk->key);
        }
        if (i == obj->n) {
            o->is_bad = true;
        } else if (obj->kinds[i] != step->kind) {
            mx_opt_field_learn(o, obj, sk->t);
            o->is_bad = true;
        } else {
            mx_opt_put(o, sk->out, obj->vals[i]);
        }
    } else if (step->hop != MX_HOP_TABLE_GET_SK && step->kind == MX_KIND_NIL) {
        mx_opt_step_absent(o, step);
    } else if (step->hop == MX_HOP_TABLE_GET_SK && mx_opt_is_inherited(sk)) {
        mx_opt_put(o, sk->out, mx_opt_step_chain(o, step, t));
    } else if (step->hop == MX_HOP_TABLE_GET_SK) {
        mx_opt_field_peek(o, t, sk->key, step->kind);
        mx_opt_place_of_t at = mx_opt_entry(o, t, sk->slot, sk->alt, sk->key, step->kind);
        if (step->kind == MX_KIND_NIL) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = t });
            mx_opt_put(o, sk->out, 0);
        } else {
            mx_opt_put(o, sk->out, mx_opt_load(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLOAD, .a = at.base, .c = at.guard, .imm = sk->key, .extra = at.slot, .kind = step->kind }, sk->key));
        }
    } else {
        uint32_t k = mx_opt_key(o, step);
        mx_opt_elem_t elem = mx_opt_elem(o, t, k, step->kind);
        uint32_t base = mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABASE, .a = t, .kind = MX_KIND_INT });
        mx_opt_put(o, ir->out, mx_opt_load(o, (mx_opt_val_t) { .op = MX_OPT_OP_ALOAD, .a = base, .b = elem.index, .c = elem.guard, .d = elem.typed, .imm = UINT64_MAX, .kind = step->kind }, step->kind));
    }
}

uint32_t mx_opt_step_fn(mx_opt_t *o, const mx_code_call_t *op) {
    mx_opt_val_t val = (mx_opt_val_t) { .op = MX_OPT_OP_FCALL, .kind = MX_KIND_FLOAT };
    val.a = mx_opt_id(o, mx_opt_as_float(o, mx_opt_arg(o, &op->args[0]), (mx_kind_t)(op->args[0].tag >> 1)));
    if (op->n == 1 && ((op->fn.tag & 1) == 0 || op->fast == mx_ffi_math_atan_fast)) {
        val.b = mx_opt_const(o, (mx_val_t) { .f64 = 1.0 }.bits, MX_KIND_FLOAT);
    } else if (op->n == 2) {
        val.b = mx_opt_id(o, mx_opt_as_float(o, mx_opt_arg(o, &op->args[1]), (mx_kind_t)(op->args[1].tag >> 1)));
    }
    if (op->n == 1 && (op->fn.tag & 1) == 0) {
        o->has_shift = true;
        val.c = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMATH, .a = mx_opt_arg(o, &op->fn), .kind = MX_KIND_INT });
    } else {
        mx_opt_guard_fn(o, op);
        val.imm = mx_opt_fn_of(op->fast);
    }
    return mx_opt_float_node(o, val);
}

void mx_opt_step_call(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_call_t *op = (const void *)step->ip;
    bool is_fn = mx_opt_fn_of(op->fast) != 0;
    if (!is_fn) {
        mx_opt_guard_fn(o, op);
    }
    mx_kind_t ka = (mx_kind_t)(op->args[0].tag >> 1);
    uint32_t a = 0;
    uint32_t got;
    if (op->fast != mx_ffi_base_type_fast) {
        a = mx_opt_id(o, mx_opt_arg(o, &op->args[0]));
    }
    if (op->fast == mx_ffi_base_type_fast) {
        mx_obj_t name = mx_lua_of(o->vm)->type_names[mx_meta_lua_type(o->vm, mx_obj_of_raw(ka, (mx_val_t) {}))];
        got = mx_opt_const(o, name.val.bits, MX_KIND_STRING);
    } else if (is_fn) {
        got = mx_opt_step_fn(o, op);
    } else if (op->fast == mx_ffi_base_assert_fast) {
        if (ka == MX_KIND_BOOLEAN) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_NE, .a = a, .b = mx_opt_int(o, 0) });
        }
        got = a;
    } else if (op->fast == mx_ffi_string_sub_fast) {
        got = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCHAR, .a = mx_opt_byte(o, a, mx_opt_id(o, mx_opt_arg(o, &op->args[1]))), .kind = MX_KIND_STRING });
    } else if ((op->fast == mx_ffi_math_floor_fast || op->fast == mx_ffi_math_ceil_fast) && ka == MX_KIND_FLOAT) {
        got = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GFLOOR, .a = a, .imm = (uint64_t)(op->fast == mx_ffi_math_ceil_fast), .kind = MX_KIND_INT });
    } else if (op->fast == mx_ffi_math_sqrt_fast && ka == MX_KIND_INT) {
        got = mx_opt_float(o, MX_OPT_OP_FSQRT, mx_opt_float(o, MX_OPT_OP_I2F, a, 0), 0);
    } else if (op->fast == mx_ffi_math_sqrt_fast) {
        got = mx_opt_float(o, MX_OPT_OP_FSQRT, a, 0);
    } else if (op->fast == mx_ffi_math_abs_fast && ka == MX_KIND_FLOAT) {
        got = mx_opt_float(o, MX_OPT_OP_FABS, a, 0);
    } else if (op->fast == mx_ffi_math_abs_fast) {
        got = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_ABS, .a = a, .kind = MX_KIND_INT });
    } else if (op->fast == mx_ffi_math_max_fast || op->fast == mx_ffi_math_min_fast) {
        uint32_t b = mx_opt_id(o, mx_opt_arg(o, &op->args[1]));
        if (op->fast == mx_ffi_math_max_fast) {
            got = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SELECT, .cc = MX_X64_CC_L, .a = a, .b = b, .c = b, .d = a, .kind = MX_KIND_INT });
        } else {
            got = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SELECT, .cc = MX_X64_CC_L, .a = b, .b = a, .c = b, .d = a, .kind = MX_KIND_INT });
        }
    } else if (op->fast == mx_ffi_string_len_fast) {
        got = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLEN, .a = a, .kind = MX_KIND_INT });
    } else if (op->fast == mx_ffi_string_byte_fast) {
        uint32_t k;
        if (op->n == 1) {
            k = mx_opt_int(o, 1);
        } else {
            k = mx_opt_id(o, mx_opt_arg(o, &op->args[1]));
        }
        got = mx_opt_byte(o, a, k);
    } else if (mx_opt_is_float_loop(op)) {
        got = mx_opt_as_float(o, a, ka);
    } else if (op->fast == mx_prim_forprep_limit_fast) {
        got = mx_opt_for_last(o, op);
    } else {
        if (op->fast == mx_prim_forprep_step_fast) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_NE, .a = a, .b = mx_opt_int(o, 0) });
        }
        got = a;
    }
    if (op->rec->kind == MX_RESUME_RETURN) {
        mx_opt_return_vals(o, (uint32_t[MX_OPT_RETS]) { got });
    } else if (op->rec->want == 1) {
        mx_opt_put(o, op->rec->out, got);
    }
}

void mx_opt_step_enter(mx_opt_t *o, const mx_opt_step_t *step, const mx_opt_block_t *part) {
    const mx_code_call_lua_t *op = (const void *)step->ip;
    const mx_code_tailcall_lua_t *tail = (const void *)step->ip;
    const mx_code_meta_op_t *meta = (const void *)step->ip;
    const mx_opt_frame_t *frame = &o->frames[part->next.at[0].frame];
    uint32_t off = frame->off;
    uint32_t args[MX_OPT_ARGS] = {};
    uint32_t n;
    uint32_t fn;
    const mx_code_arg_t *from;
    mx_code_arg_t pair[2];
    o->step = step;
    o->step_snap = 0;
    if (step->hop == MX_HOP_META_OP) {
        pair[0] = meta->args[0];
        pair[1] = meta->args[meta->nargs - 1];
        from = pair;
        n = 2;
        fn = mx_opt_step_way(o, step, mx_opt_arg_any(o, &pair[0]));
    } else if (step->hop == MX_HOP_TAILCALL_LUA) {
        from = tail->args;
        n = tail->n;
        fn = mx_opt_id(o, mx_opt_get(o, tail->fn));
    } else {
        from = op->args;
        n = op->n;
        fn = mx_opt_id(o, mx_opt_get(o, op->fn));
    }
    if (step->hop == MX_HOP_META_OP) {
        o->is_bad = o->is_bad || part->next.n != 1;
    } else if (part->next.n == 1) {
        fn = mx_opt_guard_callee(o, fn, frame->rb->block);
    } else if (part->next.at[1].is_out) {
        uint32_t snap = mx_opt_snap_entry(o, part->next.at[1].code, NULL);
        o->snaps[snap].is_cut = true;
        o->blocks[o->cur].snaps[1] = snap;
    } else if (frame->is_only) {
        uint32_t one = mx_opt_only(o, frame->rb->block->func);
        uint32_t two = mx_opt_only(o, o->frames[part->next.at[1].frame].rb->block->func);
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GPAIR, .a = fn, .b = one, .c = two });
    } else {
        uint32_t body = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_CBLOCK, .a = fn, .kind = MX_KIND_INT });
        uint32_t one = mx_opt_int(o, (int64_t)(uintptr_t)frame->rb->block);
        uint32_t two = mx_opt_int(o, (int64_t)(uintptr_t)o->frames[part->next.at[1].frame].rb->block);
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GPAIR, .a = body, .b = one, .c = two });
    }
    for (uint32_t i = 0; i < n; i++) {
        if ((mx_kind_t)(from[i].tag >> 1) != MX_KIND_NIL) {
            args[i] = mx_opt_arg_any(o, &from[i]);
        }
    }
    uint32_t to = o->blocks[o->cur].succs[0];
    if (part->segment == 0 && part->next.n == 1 && to != MX_OPT_EXIT && mx_opt_is_back(o, o->cur, to) && mx_opt_is_same_fn(o, to, off)) {
        uint32_t first = mx_opt_id(o, o->states[o->blocks[to].pre].regs[off]);
        if (fn != first) {
            mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = fn, .b = first });
        }
        fn = first;
    }
    memset(&o->now.regs[off - 2], 0, sizeof(uint32_t) * (o->nslots - off + 2));
    o->now.regs[off] = fn;
    for (uint32_t i = 0; i < n; i++) {
        o->now.regs[off + 1 + i] = args[i];
    }
}

void mx_opt_step_deep(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_call_lua_t *op = (const void *)step->ip;
    uint32_t self = o->params[0];
    uint32_t args[MX_OPT_ARGS] = {};
    o->step = step;
    o->step_snap = 0;
    o->has_shift = true;
    if (mx_opt_id(o, mx_opt_get(o, op->fn)) != self) {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = mx_opt_get(o, op->fn), .b = self });
    }
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GDEEP, .a = o->deep });
    for (uint32_t i = 0; i < op->n && i < o->rb->nparams; i++) {
        if ((mx_kind_t)(op->args[i].tag >> 1) != MX_KIND_NIL) {
            args[i] = mx_opt_arg(o, &op->args[i]);
        }
    }
    memset(o->now.regs, 0, sizeof(uint32_t) * o->nslots);
    o->now.regs[0] = self;
    for (uint32_t i = 0; i < op->n && i < o->rb->nparams; i++) {
        o->now.regs[1 + i] = args[i];
    }
}

void mx_opt_return_vals(mx_opt_t *o, const uint32_t *vals) {
    const mx_opt_frame_t *frame = &o->frames[o->frame];
    const mx_resume_t *rec = frame->rec;
    uint32_t out = o->frames[frame->parent].off + rec->out;
    memset(&o->now.regs[frame->off - 2], 0, sizeof(uint32_t) * (o->nslots - frame->off + 2));
    for (uint32_t i = 0; i < mx_opt_want(rec); i++) {
        o->now.regs[out + i] = vals[i];
    }
}

void mx_opt_step_return(mx_opt_t *o, const mx_opt_step_t *step) {
    uint32_t vals[MX_OPT_RETS] = {};
    const mx_code_arg_t *args = NULL;
    uint32_t n = 0;
    if (step->hop == MX_HOP_RETURN1) {
        args = &((const mx_code_return1_t *)(const void *)step->ip)->v;
        n = 1;
    } else if (step->hop == MX_HOP_RETURN) {
        args = ((const mx_code_return_t *)(const void *)step->ip)->args;
        n = ((const mx_code_return_t *)(const void *)step->ip)->n;
    }
    for (uint32_t i = 0; i < n && i < MX_OPT_RETS; i++) {
        if ((mx_kind_t)(args[i].tag >> 1) != MX_KIND_NIL) {
            vals[i] = mx_opt_arg_any(o, &args[i]);
        }
    }
    mx_opt_return_vals(o, vals);
}

void mx_opt_step(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_rrr_t *rrr = (const void *)step->ip;
    const mx_code_rri_t *rri = (const void *)step->ip;
    mx_hop_t hop = step->hop;
    o->step = step;
    o->step_snap = 0;
    switch (hop) {
        case MX_HOP_MOVE_R: {
            mx_opt_put(o, rrr->out, mx_opt_peek(o, rrr->a));
            break;
        }
        case MX_HOP_TABLE_NEW: {
            mx_opt_step_new(o, step);
            break;
        }
        case MX_HOP_TABLE_INIT_SK: {
            const mx_code_table_init_sk_t *op = (const void *)step->ip;
            mx_opt_step_field(o, mx_opt_id(o, mx_opt_peek(o, op->t)), op->key, &op->v, true);
            break;
        }
        case MX_HOP_MOVE_I: {
            const mx_code_move_i_t *op = (const void *)step->ip;
            mx_kind_t kind = MX_KIND_INT;
            if (op->out < o->at->nout && o->at->out[op->out] != MX_KIND_NIL) {
                kind = o->at->out[op->out];
            }
            mx_opt_put(o, op->out, mx_opt_const(o, op->bits, kind));
            break;
        }
        case MX_HOP_ADD_I64_RR:
        case MX_HOP_SUB_I64_RR:
        case MX_HOP_MUL_I64_RR: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_ADD + (hop - MX_HOP_ADD_I64_RR) / 3);
            mx_opt_put(o, rrr->out, mx_opt_bin(o, op, mx_opt_get(o, rrr->a), mx_opt_get(o, rrr->b)));
            break;
        }
        case MX_HOP_BAND_I64_RR:
        case MX_HOP_BOR_I64_RR:
        case MX_HOP_BXOR_I64_RR: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_AND + (hop - MX_HOP_BAND_I64_RR) / 3);
            mx_opt_put(o, rrr->out, mx_opt_bin(o, op, mx_opt_get(o, rrr->a), mx_opt_get(o, rrr->b)));
            break;
        }
        case MX_HOP_ADD_I64_RI:
        case MX_HOP_ADD_I64_IR:
        case MX_HOP_SUB_I64_RI:
        case MX_HOP_MUL_I64_RI:
        case MX_HOP_MUL_I64_IR: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_ADD + (hop - MX_HOP_ADD_I64_RR) / 3);
            mx_opt_put(o, rri->out, mx_opt_bin(o, op, mx_opt_get(o, rri->a), mx_opt_int(o, (int64_t)rri->imm)));
            break;
        }
        case MX_HOP_BAND_I64_RI:
        case MX_HOP_BAND_I64_IR:
        case MX_HOP_BOR_I64_RI:
        case MX_HOP_BOR_I64_IR:
        case MX_HOP_BXOR_I64_RI:
        case MX_HOP_BXOR_I64_IR: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_AND + (hop - MX_HOP_BAND_I64_RR) / 3);
            mx_opt_put(o, rri->out, mx_opt_bin(o, op, mx_opt_get(o, rri->a), mx_opt_int(o, (int64_t)rri->imm)));
            break;
        }
        case MX_HOP_SUB_I64_IR: {
            mx_opt_put(o, rri->out, mx_opt_bin(o, MX_OPT_OP_SUB, mx_opt_int(o, (int64_t)rri->imm), mx_opt_get(o, rri->a)));
            break;
        }
        case MX_HOP_SHL_I64_RR:
        case MX_HOP_SHR_I64_RR: {
            mx_opt_shift(o, rrr->out, mx_opt_id(o, mx_opt_get(o, rrr->a)), mx_opt_id(o, mx_opt_get(o, rrr->b)), hop == MX_HOP_SHL_I64_RR);
            break;
        }
        case MX_HOP_SHL_I64_RI:
        case MX_HOP_SHR_I64_RI: {
            mx_opt_shift(o, rri->out, mx_opt_get(o, rri->a), mx_opt_int(o, (int64_t)rri->imm), hop == MX_HOP_SHL_I64_RI);
            break;
        }
        case MX_HOP_SHL_I64_IR:
        case MX_HOP_SHR_I64_IR: {
            mx_opt_shift(o, rri->out, mx_opt_int(o, (int64_t)rri->imm), mx_opt_id(o, mx_opt_get(o, rri->a)), hop == MX_HOP_SHL_I64_IR);
            break;
        }
        case MX_HOP_IDIV_I64_RR:
        case MX_HOP_MOD_I64_RR: {
            mx_opt_step_div(o, rrr->out, mx_opt_id(o, mx_opt_get(o, rrr->a)), mx_opt_id(o, mx_opt_get(o, rrr->b)), hop == MX_HOP_MOD_I64_RR);
            break;
        }
        case MX_HOP_IDIV_I64_RI:
        case MX_HOP_MOD_I64_RI: {
            mx_opt_step_div(o, rri->out, mx_opt_id(o, mx_opt_get(o, rri->a)), mx_opt_int(o, (int64_t)rri->imm), hop == MX_HOP_MOD_I64_RI);
            break;
        }
        case MX_HOP_IDIV_I64_IR:
        case MX_HOP_MOD_I64_IR: {
            mx_opt_step_div(o, rri->out, mx_opt_int(o, (int64_t)rri->imm), mx_opt_id(o, mx_opt_get(o, rri->a)), hop == MX_HOP_MOD_I64_IR);
            break;
        }
        case MX_HOP_ADD_F64_RR:
        case MX_HOP_SUB_F64_RR:
        case MX_HOP_MUL_F64_RR:
        case MX_HOP_DIV_F64_RR: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_FADD + (hop - MX_HOP_ADD_F64_RR) / 3);
            uint32_t a = mx_opt_get(o, rrr->a);
            uint32_t b = mx_opt_get(o, rrr->b);
            if (op == MX_OPT_OP_FADD || op == MX_OPT_OP_FMUL) {
                mx_opt_put(o, rrr->out, mx_opt_float(o, op, b, a));
            } else {
                mx_opt_put(o, rrr->out, mx_opt_float(o, op, a, b));
            }
            break;
        }
        case MX_HOP_ADD_F64_RI:
        case MX_HOP_SUB_F64_RI:
        case MX_HOP_MUL_F64_RI:
        case MX_HOP_DIV_F64_RI: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_FADD + (hop - MX_HOP_ADD_F64_RR) / 3);
            mx_opt_put(o, rri->out, mx_opt_float(o, op, mx_opt_get(o, rri->a), mx_opt_const(o, rri->imm, MX_KIND_FLOAT)));
            break;
        }
        case MX_HOP_ADD_F64_IR:
        case MX_HOP_SUB_F64_IR:
        case MX_HOP_MUL_F64_IR:
        case MX_HOP_DIV_F64_IR: {
            mx_opt_op_t op = (mx_opt_op_t)(MX_OPT_OP_FADD + (hop - MX_HOP_ADD_F64_RR) / 3);
            mx_opt_put(o, rri->out, mx_opt_float(o, op, mx_opt_const(o, rri->imm, MX_KIND_FLOAT), mx_opt_get(o, rri->a)));
            break;
        }
        case MX_HOP_TO_F64: {
            mx_opt_put(o, rrr->out, mx_opt_float(o, MX_OPT_OP_I2F, mx_opt_get(o, rrr->a), 0));
            break;
        }
        case MX_HOP_DIV_INT_INT: {
            uint32_t a = mx_opt_float(o, MX_OPT_OP_I2F, mx_opt_get(o, rrr->a), 0);
            uint32_t b = mx_opt_float(o, MX_OPT_OP_I2F, mx_opt_get(o, rrr->b), 0);
            mx_opt_put(o, rrr->out, mx_opt_float(o, MX_OPT_OP_FDIV, a, b));
            break;
        }
        case MX_HOP_NEG_F64: {
            mx_opt_put(o, rrr->out, mx_opt_float(o, MX_OPT_OP_FNEG, mx_opt_get(o, rrr->a), 0));
            break;
        }
        case MX_HOP_NEG_I64: {
            mx_opt_put(o, rrr->out, mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_NEG, .a = mx_opt_id(o, mx_opt_get(o, rrr->a)), .kind = MX_KIND_INT }));
            break;
        }
        case MX_HOP_BNOT_I64: {
            mx_opt_put(o, rrr->out, mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_NOT, .a = mx_opt_id(o, mx_opt_get(o, rrr->a)), .kind = MX_KIND_INT }));
            break;
        }
        case MX_HOP_LEN_STR: {
            mx_opt_put(o, rrr->out, mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLEN, .a = mx_opt_id(o, mx_opt_get(o, rrr->a)), .kind = MX_KIND_INT }));
            break;
        }
        case MX_HOP_LEN_TABLE: {
            uint32_t t = mx_opt_id(o, mx_opt_get(o, rrr->a));
            uint32_t meta = mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = t });
            mx_opt_put(o, rrr->out, mx_opt_shape_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_TLEN, .a = t, .d = meta, .kind = MX_KIND_INT }));
            break;
        }
        case MX_HOP_IDIV_F64_RR:
        case MX_HOP_IDIV_F64_RI:
        case MX_HOP_IDIV_F64_IR:
        case MX_HOP_MOD_F64_RR:
        case MX_HOP_MOD_F64_RI:
        case MX_HOP_MOD_F64_IR:
        case MX_HOP_POW_F64_RR:
        case MX_HOP_POW_F64_RI:
        case MX_HOP_POW_F64_IR:
        case MX_HOP_POW_INT_INT: {
            mx_opt_step_math(o, step);
            break;
        }
        case MX_HOP_METHOD_GET_SK: {
            mx_opt_step_method(o, step);
            break;
        }
        case MX_HOP_TABLE_SET:
        case MX_HOP_TABLE_SET_SK:
        case MX_HOP_TABLE_SET_IR:
        case MX_HOP_TABLE_SET_IK: {
            mx_opt_step_set(o, step);
            break;
        }
        case MX_HOP_TABLE_GET:
        case MX_HOP_TABLE_GET_SK:
        case MX_HOP_TABLE_GET_IR:
        case MX_HOP_TABLE_GET_IK: {
            if (step->is_number) {
                mx_opt_step_number(o, step);
            } else {
                mx_opt_step_get(o, step);
            }
            break;
        }
        case MX_HOP_UPVAL_GUARD: {
            const mx_code_upval_guard_t *op = (const void *)step->ip;
            mx_opt_put(o, op->out, mx_opt_upval(o, op->index, op->kind));
            break;
        }
        case MX_HOP_UPVAL_SET: {
            mx_opt_step_upval_set(o, step);
            break;
        }
        case MX_HOP_UPVAL_GET: {
            const mx_code_upval_get_t *op = (const void *)step->ip;
            mx_opt_put(o, op->out, mx_opt_upval(o, op->index, step->kind));
            break;
        }
        case MX_HOP_CALL_FAST: {
            if (mx_opt_is_setmeta(o, hop, step->ip)) {
                mx_opt_step_setmeta(o, step);
            } else {
                mx_opt_step_call(o, step);
            }
            break;
        }
        default: {
            o->is_bad = true;
            break;
        }
    }
}

void mx_opt_branch(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step, const mx_opt_succs_t *next) {
    mx_opt_block_t *block = &o->blocks[b];
    mx_hop_t hop = step->hop;
    const mx_code_br_rr_t *rr = (const void *)step->ip;
    const mx_code_br_ri_t *ri = (const void *)step->ip;
    o->step = step;
    o->step_snap = 0;
    if (next->n == 2 && next->at[1].way != 0) {
        mx_opt_branch_way(o, b, step);
    } else if (next->n == 2 && next->at[1].is_elem) {
        mx_opt_branch_kind(o, b, step, next);
    } else if (next->n == 2 && hop == MX_HOP_CALL_FAST) {
        mx_opt_branch_inext(o, b, step);
    } else if (next->n == 2 && hop == MX_HOP_TABLE_GET_IR) {
        mx_opt_branch_elem(o, b, step);
    } else if (hop == MX_HOP_CALL_FAST && block->is_elem && mx_opt_is_inext(o->vm, hop, step->ip)) {
        mx_opt_step_inext(o, step);
        block->term = MX_OPT_TERM_JUMP;
    } else if (hop == MX_HOP_META_CMP) {
        mx_opt_branch_same(o, b, step);
    } else if (hop >= MX_HOP_BR_LT_INT_F64 && hop <= MX_HOP_BR_LE_F64_INT) {
        mx_opt_branch_mixed(o, b, step);
    } else if (hop < MX_HOP_BR_BOOL || hop > MX_HOP_BR_EQ_RAW) {
        if (hop == MX_HOP_RETURN0 || hop == MX_HOP_RETURN1 || hop == MX_HOP_RETURN) {
            mx_opt_step_return(o, step);
        } else if (hop != MX_HOP_GOTO && hop != MX_HOP_GOTO_HOT && hop != MX_HOP_CALL_LUA && hop != MX_HOP_META_OP && hop != MX_HOP_TAILCALL_LUA) {
            mx_opt_step(o, step);
        }
        block->term = MX_OPT_TERM_JUMP;
        if (next->n == 2 && hop == MX_HOP_CALL_LUA) {
            const mx_opt_frame_t *frame = &o->frames[next->at[0].frame];
            uint32_t fn = mx_opt_id(o, o->now.regs[frame->off]);
            block->term = MX_OPT_TERM_BR;
            block->cc = MX_X64_CC_E;
            if (frame->is_only) {
                block->a = fn;
                block->b = mx_opt_only(o, frame->rb->block->func);
            } else {
                block->a = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_CBLOCK, .a = fn, .kind = MX_KIND_INT });
                block->b = mx_opt_int(o, (int64_t)(uintptr_t)frame->rb->block);
            }
        } else if (next->n == 2 && !o->is_bad) {
            block->term = MX_OPT_TERM_BR;
            block->cc = MX_X64_CC_NE;
            block->a = mx_opt_id(o, mx_opt_get(o, ((const mx_code_get_sk_t *)(const void *)step->ip)->out));
            block->b = mx_opt_int(o, 0);
        }
    } else if (hop >= MX_HOP_BR_LT_F64_RR && hop <= MX_HOP_BR_EQ_F64_IR) {
        uint32_t form = (hop - MX_HOP_BR_LT_F64_RR) % 3;
        block->term = (mx_opt_term_t)(MX_OPT_TERM_FLT + (hop - MX_HOP_BR_LT_F64_RR) / 3);
        if (form == MX_JIT_FORM_RR) {
            block->a = mx_opt_get(o, rr->a);
            block->b = mx_opt_get(o, rr->b);
        } else if (form == MX_JIT_FORM_RI) {
            block->a = mx_opt_get(o, ri->a);
            block->b = mx_opt_const(o, ri->imm, MX_KIND_FLOAT);
        } else {
            block->a = mx_opt_const(o, ri->imm, MX_KIND_FLOAT);
            block->b = mx_opt_get(o, ri->a);
        }
    } else {
        static const mx_x64_cc_t straight[3] = { MX_X64_CC_L, MX_X64_CC_LE, MX_X64_CC_E };
        static const mx_x64_cc_t swapped[3] = { MX_X64_CC_G, MX_X64_CC_GE, MX_X64_CC_E };
        mx_x64_cc_t cc = MX_X64_CC_NE;
        uint32_t x = mx_opt_id(o, mx_opt_get(o, rr->a));
        uint32_t y;
        if (hop == MX_HOP_BR_BOOL) {
            y = mx_opt_int(o, 0);
        } else if (hop == MX_HOP_BR_EQ_RAW) {
            cc = MX_X64_CC_E;
            y = mx_opt_id(o, mx_opt_get(o, rr->b));
        } else if (hop == MX_HOP_BR_EQ_STR) {
            cc = MX_X64_CC_E;
            y = mx_opt_id(o, mx_opt_get(o, rr->b));
            mx_opt_guard_interned(o, x);
            mx_opt_guard_interned(o, y);
        } else {
            uint32_t rel = (hop - MX_HOP_BR_LT_I64_RR) / 3;
            uint32_t form = (hop - MX_HOP_BR_LT_I64_RR) % 3;
            if (form == MX_JIT_FORM_IR) {
                cc = swapped[rel];
            } else {
                cc = straight[rel];
            }
            if (form == MX_JIT_FORM_RR) {
                y = mx_opt_id(o, mx_opt_get(o, rr->b));
            } else {
                y = mx_opt_int(o, (int64_t)ri->imm);
            }
        }
        if (next->n == 1) {
            bool is_picked = false;
            for (uint32_t i = 0; i < 2 && !is_picked; i++) {
                mx_jit_pick_t pick = mx_jit_pick_of(rr->edges[i].code, rr->edges[1 - i].code, MX_OPT_PICK_SKEW);
                if (pick.is_valid) {
                    uint32_t old = mx_opt_id(o, mx_opt_get(o, pick.out));
                    uint32_t v;
                    if (pick.is_reg) {
                        v = mx_opt_id(o, mx_opt_get(o, pick.src));
                    } else if (pick.is_add) {
                        v = mx_opt_bin(o, MX_OPT_OP_ADD, old, mx_opt_int(o, (int64_t)pick.imm));
                    } else {
                        v = mx_opt_int(o, (int64_t)pick.imm);
                    }
                    mx_opt_put(o, pick.out, mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_SELECT, .cc = cc ^ (mx_x64_cc_t)i, .a = x, .b = y, .c = v, .d = old, .kind = MX_KIND_INT }));
                    is_picked = true;
                }
            }
            block->term = MX_OPT_TERM_JUMP;
        } else {
            block->term = MX_OPT_TERM_BR;
            block->cc = cc;
            block->a = x;
            block->b = y;
        }
    }
}

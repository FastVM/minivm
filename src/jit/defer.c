
#include "cc.h"

mx_obj_table_t *mx_jit_rt_snug(mx_t *vm, uint8_t size, const uint64_t *keys, const mx_kind_t *kinds, const uint64_t *vals, uint32_t n) {
    mx_obj_table_t *tbl = mx_table_new_snug(vm, size);
    size_t mask = mx_table_hash_cap_of(size) - 1;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t hash = ((const mx_str_t *)(uintptr_t)keys[i])->hash;
        size_t slot = hash & mask;
        while (tbl->entries[slot].key_kind != MX_KIND_NIL) {
            slot = (slot + 1) & mask;
        }
        mx_table_add_key(vm, tbl, &tbl->entries[slot], mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = keys[i] }), hash);
        mx_table_entry_set_val(&tbl->entries[slot], mx_obj_of_raw(kinds[i], (mx_val_t) { .bits = vals[i] }));
    }
    return tbl;
}

void mx_jit_rt_undefer(mx_t *vm, mx_val_t *base, const mx_jit_undefer_t *desc, const uint64_t *frame) {
    const mx_jit_defer_t *d = &desc->defer;
    const uint64_t *vals = frame + desc->index * MX_JIT_DEFER_WORDS;
    mx_obj_table_t *tbl = mx_jit_rt_snug(vm, d->size, d->keys, d->kinds, vals, d->used);
    if (d->has_meta) {
        tbl->meta = (mx_obj_table_t *)(uintptr_t)vals[MX_TABLE_SNUG_FIELDS];
    }
    for (uint32_t i = 0; i < d->n; i++) {
        base[(int64_t)d->abs[i] - (int64_t)desc->off] = mx_val_ref(mx_ref_pin(tbl));
    }
}

void mx_jit_stub_undefer(mx_jit_t *jit, mx_x64_t *a) {
    static const mx_x64_reg_t saved[] = { MX_X64_RCX, MX_X64_RDX, MX_X64_RSI, MX_X64_RDI, MX_X64_R8, MX_X64_R9, MX_X64_R10, MX_X64_R11 };
    int32_t bytes = (int32_t)(sizeof(uint64_t) * (MX_JIT_XMM_SCRATCH + 1));
    int32_t above = bytes + (int32_t)(sizeof(uint64_t) * (MX_JIT_DEFER_SAVED + 2));
    jit->slots[MX_JIT_SLOT_T_UNDEFER] = a->p;
    for (uint32_t i = 0; i < MX_JIT_DEFER_SAVED; i++) {
        mx_x64_push(a, saved[i]);
    }
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RSP, bytes);
    for (uint32_t i = 0; i <= MX_JIT_XMM_SCRATCH; i++) {
        mx_x64_movsd_store(a, MX_X64_RSP, (int32_t)(i * sizeof(uint64_t)), i);
    }
    mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RBX);
    mx_x64_mov_rr(a, MX_X64_RDX, MX_X64_RAX);
    mx_x64_lea(a, MX_X64_RCX, MX_X64_RSP, above + MX_JIT_DEFER_AT);
    mx_x64_call_rip(a, &jit->slots[MX_JIT_SLOT_UNDEFER]);
    for (uint32_t i = 0; i <= MX_JIT_XMM_SCRATCH; i++) {
        mx_x64_movsd_load(a, i, MX_X64_RSP, (int32_t)(i * sizeof(uint64_t)));
    }
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RSP, bytes);
    for (uint32_t i = MX_JIT_DEFER_SAVED; i > 0; i--) {
        mx_x64_pop(a, saved[i - 1]);
    }
    mx_x64_ret(a);
}

int32_t mx_jit_defer_at(uint32_t index) {
    return MX_JIT_DEFER_AT + (int32_t)(index * MX_JIT_DEFER_WORDS * sizeof(uint64_t));
}

uint32_t mx_jit_defer_of(const mx_jit_cc_t *cc, uint32_t abs) {
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        for (uint32_t k = 0; k < cc->defers[i].n; k++) {
            if (cc->defers[i].abs[k] == abs) {
                return i;
            }
        }
    }
    return MX_JIT_DEFER_MAX;
}

bool mx_jit_defer_any(const mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        if (cc->defers[i].n != 0) {
            return true;
        }
    }
    return false;
}

bool mx_jit_defer_same(const mx_jit_defer_t *a, const mx_jit_defer_t *b) {
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        const mx_jit_defer_t *x = &a[i];
        const mx_jit_defer_t *y = &b[i];
        bool is_same = x->n == y->n;
        if (is_same && x->n != 0) {
            is_same = x->used == y->used && x->has_meta == y->has_meta && x->size == y->size;
            for (uint32_t k = 0; k < x->n && is_same; k++) {
                is_same = x->abs[k] == y->abs[k];
            }
            for (uint32_t k = 0; k < x->used && is_same; k++) {
                is_same = x->keys[k] == y->keys[k] && x->kinds[k] == y->kinds[k];
            }
        }
        if (!is_same) {
            return false;
        }
    }
    return true;
}

bool mx_jit_defer_new(mx_jit_cc_t *cc, uint32_t out, uint8_t size) {
    uint32_t index = 0;
    while (index < MX_JIT_DEFER_MAX && cc->defers[index].n != 0) {
        index += 1;
    }
    if (index == MX_JIT_DEFER_MAX || cc->rb->block->func->has_cells) {
        return false;
    } else {
        mx_jit_drop(cc, out);
        cc->defers[index] = (mx_jit_defer_t) { .abs = { cc->off + out }, .n = 1, .size = size };
        return true;
    }
}

bool mx_jit_defer_alias(mx_jit_cc_t *cc, uint32_t index, uint32_t abs) {
    mx_jit_defer_t *d = &cc->defers[index];
    if (d->n == MX_JIT_DEFER_ALIASES || cc->rb->block->func->has_cells) {
        return false;
    } else {
        d->abs[d->n] = abs;
        d->n += 1;
        return true;
    }
}

void mx_jit_defer_drop(mx_jit_cc_t *cc, uint32_t abs) {
    uint32_t index = mx_jit_defer_of(cc, abs);
    if (index != MX_JIT_DEFER_MAX) {
        mx_jit_defer_t *d = &cc->defers[index];
        uint32_t k = 0;
        while (d->abs[k] != abs) {
            k += 1;
        }
        d->n -= 1;
        d->abs[k] = d->abs[d->n];
    }
}

void mx_jit_defer_drop_from(mx_jit_cc_t *cc, uint32_t from, uint32_t skip_from, uint32_t skip_to) {
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        mx_jit_defer_t *d = &cc->defers[i];
        uint32_t w = 0;
        for (uint32_t k = 0; k < d->n; k++) {
            if (d->abs[k] < from || (d->abs[k] >= skip_from && d->abs[k] < skip_to)) {
                d->abs[w] = d->abs[k];
                w += 1;
            }
        }
        d->n = w;
    }
}

bool mx_jit_defer_is_live(const mx_jit_cc_t *cc, uint32_t index, const uint64_t *live0, const uint64_t *live1) {
    const mx_jit_defer_t *d = &cc->defers[index];
    for (uint32_t k = 0; k < d->n; k++) {
        if (mx_jit_keep(cc, d->abs[k], live0, live1)) {
            return true;
        }
    }
    return false;
}

void mx_jit_defer_rebuild(const mx_jit_cc_t *cc, mx_x64_t *a, uint32_t index) {
    mx_jit_undefer_t *desc = mx_arena_alloc(&mx_code_version(cc->first)->block->func->unit->arena, sizeof(mx_jit_undefer_t));
    *desc = (mx_jit_undefer_t) { .defer = cc->defers[index], .off = cc->off, .index = index };
    mx_x64_settle(a);
    mx_x64_push(a, MX_X64_RAX);
    mx_x64_mov_ri(a, MX_X64_RAX, (uint64_t)(uintptr_t)desc);
    mx_x64_call_rip(a, &cc->vm->jit.slots[MX_JIT_SLOT_T_UNDEFER]);
    mx_x64_pop(a, MX_X64_RAX);
}

void mx_jit_defer_leave(const mx_jit_cc_t *cc, mx_x64_t *a) {
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        if (cc->defers[i].n != 0) {
            mx_jit_defer_rebuild(cc, a, i);
        }
    }
}

void mx_jit_defer_make(mx_jit_cc_t *cc, uint32_t index) {
    mx_jit_defer_t d = cc->defers[index];
    if (d.n != 0) {
        int32_t home = mx_jit_home_disp(cc, d.abs[0]);
        int32_t vals_at = mx_jit_defer_at(index);
        uint8_t *slow = cc->cold.p;
        mx_jit_defer_rebuild(cc, &cc->cold, index);
        mx_x64_load(&cc->cold, MX_X64_RDX, MX_X64_RBX, home);
        uint8_t *back = mx_jit_label_jmp(&cc->cold);
        size_t cap = mx_table_hash_cap_of(d.size);
        mx_jit_bump_table(cc, 0, (uint32_t)cap, slow);
        uint64_t keys[MX_TABLE_SNUG_CAP] = {};
        for (uint32_t i = 0; i < d.used; i++) {
            uint32_t hash = ((const mx_str_t *)(uintptr_t)d.keys[i])->hash;
            size_t slot = hash & (cap - 1);
            while (keys[slot] != 0) {
                slot = (slot + 1) & (cap - 1);
            }
            keys[slot] = d.keys[i];
            int32_t at = (int32_t)(offsetof(mx_obj_table_t, inline_entries) + slot * sizeof(mx_table_entry_t));
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, d.keys[i]);
            mx_x64_store(&cc->hot, MX_X64_RDX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RAX);
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, MX_KIND_STRING | ((uint64_t)d.kinds[i] << 16) | ((uint64_t)hash << 32));
            mx_x64_store(&cc->hot, MX_X64_RDX, at + (int32_t)offsetof(mx_table_entry_t, key_kind), MX_X64_RAX);
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RSP, vals_at + (int32_t)(i * sizeof(uint64_t)));
            mx_x64_store(&cc->hot, MX_X64_RDX, at + (int32_t)offsetof(mx_table_entry_t, val), MX_X64_RAX);
        }
        if (d.used != 0) {
            mx_x64_store32_i(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, used), (int32_t)d.used);
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, mx_jit_names_of(d.keys, d.used));
            mx_x64_store(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, names), MX_X64_RAX);
        }
        if (d.has_meta) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RSP, vals_at + (int32_t)(MX_TABLE_SNUG_FIELDS * sizeof(uint64_t)));
            mx_x64_store(&cc->hot, MX_X64_RDX, (int32_t)offsetof(mx_obj_table_t, meta), MX_X64_RAX);
        }
        mx_x64_patch(back, cc->hot.p);
        cc->defers[index].n = 0;
        for (uint32_t i = 1; i < d.n; i++) {
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, d.abs[i]), MX_X64_RDX);
        }
        mx_x64_reg_t t = mx_jit_def_g(cc, d.abs[0] - cc->off);
        mx_x64_mov_rr(&cc->hot, t, MX_X64_RDX);
        cc->calm = cc->nlabels + 1;
    }
}

void mx_jit_defer_make_reg(mx_jit_cc_t *cc, uint32_t reg) {
    uint32_t index = mx_jit_defer_of(cc, cc->off + reg);
    if (index != MX_JIT_DEFER_MAX) {
        mx_jit_defer_make(cc, index);
        mx_jit_unpin(cc);
    }
}

void mx_jit_defer_make_arg(mx_jit_cc_t *cc, const mx_code_arg_t *arg) {
    if ((arg->tag & 1) == 0) {
        mx_jit_defer_make_reg(cc, (uint32_t)arg->value);
    }
}

void mx_jit_defer_make_all(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        mx_jit_defer_make(cc, i);
        mx_jit_unpin(cc);
    }
}

void mx_jit_defer_settle(mx_jit_cc_t *cc, mx_ir_block_t *block) {
    if (mx_jit_defer_any(cc)) {
        const uint64_t *live = mx_jit_live(cc, block);
        for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
            if (!mx_jit_defer_is_live(cc, i, live, live)) {
                cc->defers[i].n = 0;
            }
        }
        mx_jit_defer_make_all(cc);
    }
}

bool mx_jit_defer_is_back(const mx_jit_cc_t *cc, const uint8_t *code) {
    return code == NULL || code == cc->first || mx_code_version(code)->block->id <= cc->rb->block->id;
}

bool mx_jit_defer_can_init(const mx_jit_cc_t *cc) {
    const mx_code_table_init_sk_t *op = (const void *)cc->ip;
    uint32_t index = mx_jit_defer_of(cc, cc->off + op->t);
    if (index == MX_JIT_DEFER_MAX) {
        return false;
    } else {
        const mx_jit_defer_t *d = &cc->defers[index];
        uint32_t hash = ((const mx_str_t *)(uintptr_t)op->key)->hash;
        bool can_init = d->used < mx_table_snug_fields(d->size) &&!d->has_meta && (mx_kind_t)(op->v.tag >> 1) != MX_KIND_NIL && hash != 0;
        for (uint32_t i = 0; i < d->used && can_init; i++) {
            can_init = ((const mx_str_t *)(uintptr_t)d->keys[i])->hash != hash;
        }
        return can_init;
    }
}

uint32_t mx_jit_defer_field(const mx_jit_defer_t *d, uint64_t key) {
    uint32_t i = 0;
    while (i < d->used && d->keys[i] != key) {
        i += 1;
    }
    return i;
}

bool mx_jit_defer_can_get(const mx_jit_cc_t *cc) {
    const mx_code_get_sk_t *op = (const void *)cc->ip;
    uint32_t index = mx_jit_defer_of(cc, cc->off + op->t);
    return index != MX_JIT_DEFER_MAX && !op->rec->has_cell_out && mx_jit_defer_field(&cc->defers[index], op->key) < cc->defers[index].used;
}

bool mx_jit_defer_can_call(const mx_jit_cc_t *cc) {
    const mx_code_call_lua_t *op = (const void *)cc->ip;
    uint64_t key = op->cache.key;
    return !op->is_spread && op->n <= 32 && op->cache.more == NULL && op->cache.code != NULL && key != 0 && (key & 1) == 0 && mx_code_version(op->cache.code)->nparams <= 32 && !mx_code_version(op->cache.code)->block->func->has_cells && mx_jit_can_inline(cc, op->rec, op->cache.code);
}

bool mx_jit_defer_can_tail(const mx_jit_cc_t *cc) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    uint64_t key = op->cache.key;
    return !op->is_spread && op->n <= 32 && op->cache.more == NULL && op->cache.code != NULL && key != 0 && (key & 1) == 0 && !mx_code_version(op->cache.code)->is_vararg && mx_code_version(op->cache.code)->nparams <= 32 && mx_jit_can_tail_inline(cc, op->cache.code);
}

bool mx_jit_defer_can_meta(const mx_jit_cc_t *cc) {
    mx_code_meta_op_t *op = (void *)cc->ip;
    mx_code_arg_t args[2] = { op->args[0], op->args[op->nargs - 1] };
    uint32_t index;
    if ((args[0].tag & 1) == 0) {
        index = mx_jit_defer_of(cc, cc->off + (uint32_t)args[0].value);
    } else {
        index = MX_JIT_DEFER_MAX;
    }
    const mx_code_way_t *way = &mx_code_meta_ways(op)[0];
    return mx_jit_can_meta(cc, op->op, way, args, op->rec) && !mx_code_version(way->code)->block->func->has_cells && (index == MX_JIT_DEFER_MAX || cc->defers[index].has_meta);
}

bool mx_jit_defer_keeps(mx_jit_cc_t *cc, mx_hop_t hop) {
    mx_jit_pure_t pure;
    if (mx_jit_pure(cc, hop, &pure)) {
        return true;
    } else {
        switch (hop) {
            case MX_HOP_TABLE_NEW:
            case MX_HOP_TABLE_INIT_SK:
            case MX_HOP_TABLE_GET_SK:
            case MX_HOP_UPVAL_GET:
            case MX_HOP_UPVAL_GUARD: {
                return !cc->rb->block->func->has_cells;
            }
            case MX_HOP_RETURN1: {
                return cc->ninline != 0 && !cc->stack[cc->ninline - 1].rb->block->func->has_cells;
            }
            case MX_HOP_CALL_LUA: {
                return mx_jit_defer_can_call(cc);
            }
            case MX_HOP_TAILCALL_LUA: {
                return mx_jit_defer_can_tail(cc);
            }
            case MX_HOP_META_OP: {
                return mx_jit_defer_can_meta(cc);
            }
            case MX_HOP_CALL_FAST: {
                return mx_jit_is_setmeta(cc);
            }
            case MX_HOP_BR_LT_I64_RR:
            case MX_HOP_BR_LT_I64_RI:
            case MX_HOP_BR_LT_I64_IR:
            case MX_HOP_BR_LE_I64_RR:
            case MX_HOP_BR_LE_I64_RI:
            case MX_HOP_BR_LE_I64_IR:
            case MX_HOP_BR_LT_F64_RR:
            case MX_HOP_BR_LT_F64_RI:
            case MX_HOP_BR_LT_F64_IR:
            case MX_HOP_BR_LE_F64_RR:
            case MX_HOP_BR_LE_F64_RI:
            case MX_HOP_BR_LE_F64_IR: {
                const mx_code_br_t *op = (const void *)cc->ip;
                return !mx_jit_defer_is_back(cc, op->edges[0].code) && !mx_jit_defer_is_back(cc, op->edges[1].code);
            }
            case MX_HOP_GOTO:
            case MX_HOP_GOTO_HOT: {
                return !mx_jit_defer_is_back(cc, ((const mx_code_goto_t *)(const void *)cc->ip)->edge.code);
            }
            default: {
                return false;
            }
        }
    }
}

void mx_jit_defer_prepare(mx_jit_cc_t *cc, mx_hop_t hop) {
    if (!mx_jit_defer_any(cc)) {
        return;
    } else if ((hop == MX_HOP_GOTO || hop == MX_HOP_GOTO_HOT) && !mx_jit_defer_keeps(cc, hop)) {
        mx_jit_defer_settle(cc, ((const mx_code_goto_t *)(const void *)cc->ip)->edge.block);
    } else if (!mx_jit_defer_keeps(cc, hop) && hop >= MX_HOP_BR_BOOL && hop <= MX_HOP_BR_EQ_RAW) {
        const mx_code_br_t *op = (const void *)cc->ip;
        const uint64_t *live0 = mx_jit_live(cc, op->edges[0].block);
        const uint64_t *live1 = mx_jit_live(cc, op->edges[1].block);
        for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
            if (!mx_jit_defer_is_live(cc, i, live0, live1)) {
                cc->defers[i].n = 0;
            }
        }
        mx_jit_defer_make_all(cc);
    } else if (!mx_jit_defer_keeps(cc, hop)) {
        mx_jit_defer_make_all(cc);
    } else if (hop == MX_HOP_TABLE_INIT_SK) {
        const mx_code_table_init_sk_t *op = (const void *)cc->ip;
        mx_jit_defer_make_arg(cc, &op->v);
        if (!mx_jit_defer_can_init(cc)) {
            mx_jit_defer_make_reg(cc, op->t);
        }
    } else if (hop == MX_HOP_TABLE_GET_SK && !mx_jit_defer_can_get(cc)) {
        mx_jit_defer_make_reg(cc, ((const mx_code_get_sk_t *)(const void *)cc->ip)->t);
    } else if (hop == MX_HOP_CALL_FAST) {
        const mx_code_call_t *op = (const void *)cc->ip;
        uint32_t index = mx_jit_defer_of(cc, cc->off + (uint32_t)op->args[0].value);
        mx_jit_defer_make_arg(cc, &op->args[1]);
        if (index != MX_JIT_DEFER_MAX && (cc->defers[index].has_meta || (op->rec->kind == MX_RESUME_VALUES && op->rec->want == MX_IR_WANT_MULTI))) {
            mx_jit_defer_make_arg(cc, &op->args[0]);
        }
    }
}

void mx_jit_defer_init(mx_jit_cc_t *cc) {
    const mx_code_table_init_sk_t *op = (const void *)cc->ip;
    uint32_t index = mx_jit_defer_of(cc, cc->off + op->t);
    mx_jit_defer_t *d = &cc->defers[index];
    mx_jit_store_arg(cc, MX_X64_RSP, mx_jit_defer_at(index) + (int32_t)(d->used * sizeof(uint64_t)), &op->v, MX_X64_RAX);
    d->keys[d->used] = op->key;
    d->kinds[d->used] = (mx_kind_t)(op->v.tag >> 1);
    d->used += 1;
}

uint32_t mx_jit_defer_get(mx_jit_cc_t *cc) {
    const mx_code_get_sk_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t index = mx_jit_defer_of(cc, cc->off + op->t);
    uint32_t field = mx_jit_defer_field(&cc->defers[index], op->key);
    mx_kind_t kind = cc->defers[index].kinds[field];
    int32_t at = mx_jit_defer_at(index) + (int32_t)(field * sizeof(uint64_t));
    uint64_t key = (UINT64_C(2) << 48) | kind;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(cc->vm, rec, &kind, 1, false)->code;
        mx_run_rec_put(cc->vm, rec, key, code);
    }
    cc->held = (mx_jit_held_t) {};
    return mx_jit_finish_get(cc, rec, op->out, mx_jit_cell(cc, code), kind, MX_X64_RSP, at);
}

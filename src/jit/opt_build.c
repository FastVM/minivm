
#include "opt.h"

bool mx_opt_is_append_site(const mx_code_table_set_ir_t *op) {
    return op->desc.slot == MX_RUN_SLOT_APPENDED;
}

bool mx_opt_note_store(mx_opt_t *o, mx_opt_block_t *block, mx_hop_t hop, uint8_t *ip) {
    if (hop == MX_HOP_TABLE_SET_SK) {
        const mx_code_table_set_sk_t *op = (const void *)ip;
        mx_kind_t kind = (mx_kind_t)(op->v.tag >> 1);
        if (kind == MX_KIND_NIL || (mx_jit_kind_is_ref(kind) && mx_opt_is_meta_key(op->key)) || op->desc.slot >= (UINT32_C(1) << 24)) {
            return false;
        } else {
            block->stores |= UINT32_C(1) << mx_opt_class_add(o, MX_OPT_OP_SLOAD, op->key);
            return true;
        }
    } else {
        const mx_code_table_set_ik_t *op = (const void *)ip;
        mx_kind_t kind;
        bool is_near = true;
        if (hop == MX_HOP_TABLE_SET_IK) {
            kind = (mx_kind_t)(op->v.tag >> 1);
            is_near = (uint64_t)op->k - 1 < (UINT64_C(1) << 24);
        } else if (hop == MX_HOP_TABLE_SET) {
            const mx_code_table_set_t *set = (const void *)ip;
            kind = (mx_kind_t)(set->v.tag >> 1);
            is_near = mx_opt_is_float_key(o->vm, &set->t, &set->k);
        } else {
            kind = (mx_kind_t)(((const mx_code_table_set_ir_t *)(const void *)ip)->v.tag >> 1);
        }
        bool is_append = hop == MX_HOP_TABLE_SET_IR && mx_opt_is_append_site((const void *)ip);
        if (!is_near || kind == MX_KIND_NIL) {
            return false;
        } else {
            block->stores |= UINT32_C(1) << mx_opt_class_add(o, MX_OPT_OP_ALOAD, kind);
            if (is_append && o->is_append) {
                block->stores |= UINT32_C(1) << mx_opt_class_add(o, MX_OPT_OP_ABASE, 0);
            } else if (is_append) {
                mx_version_tier(o->rb)->has_opt_append = true;
            }
            return true;
        }
    }
}

const mx_ir_func_t *mx_opt_frame_func(const mx_opt_t *o, uint32_t f) {
    if (f == 0) {
        return o->rb->block->func;
    } else {
        return o->frames[f].rb->block->func;
    }
}

mx_opt_targets_t mx_opt_targets_of(const mx_resume_cache_t *cache) {
    mx_opt_targets_t targets = (mx_opt_targets_t) {};
    if (mx_run_cache_is_wild(cache)) {
        return targets;
    }
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        uint64_t key = cache->key;
        uint8_t *code = cache->code;
        if (i != 0 && cache->more != NULL) {
            key = cache->more[i - 1].key;
            code = cache->more[i - 1].code;
        } else if (i != 0) {
            code = NULL;
        }
        if (code != NULL && (targets.n == MX_OPT_TARGETS || key == 0 || (key & 1) != 0 || (key >> 48) != 0 || (uintptr_t)mx_code_version(code)->block != (uintptr_t)key)) {
            return (mx_opt_targets_t) {};
        } else if (code != NULL) {
            targets.codes[targets.n] = code;
            targets.n += 1;
        }
    }
    return targets;
}

uint32_t mx_opt_want(const mx_resume_t *rec) {
    if (rec->kind == MX_RESUME_AT) {
        return 1;
    } else {
        return rec->want;
    }
}

bool mx_opt_can_inline(const mx_opt_t *o, uint32_t f, const mx_opt_call_t *call, const uint8_t *code) {
    if (call->n > MX_OPT_ARGS) {
        return false;
    } else {
        const mx_version_t *rb = mx_code_version(code);
        const mx_ir_func_t *func = rb->block->func;
        const mx_resume_t *rec = call->rec;
        if (rb->is_hooked || rb->is_vararg || rb->start_at != 0 || func->has_cells || rb->nparams > MX_OPT_ARGS) {
            return false;
        } else if ((rec->kind != MX_RESUME_VALUES && rec->kind != MX_RESUME_AT) || mx_opt_want(rec) > 3 || rec->has_cell_out) {
            return false;
        } else {
            uint32_t nopen = (uint32_t)(mx_opt_frame_func(o, 0) == func && (f != 0 || o->rb->block->is_func));
            while (f != 0) {
                nopen += (uint32_t)(mx_opt_frame_func(o, f) == func);
                f = o->frames[f].parent;
            }
            return nopen == 0;
        }
    }
}

uint32_t mx_opt_frame_new(mx_opt_t *o, uint32_t f, const mx_version_t *from, const mx_opt_call_t *call, uint8_t *code) {
    uint32_t parent = f;
    uint32_t off = o->frames[f].off + from->frame + 2;
    if (call->is_tail) {
        parent = o->frames[f].parent;
        off = o->frames[f].off;
    }
    for (uint32_t i = 1; i < o->nframes; i++) {
        const mx_opt_frame_t *frame = &o->frames[i];
        if (frame->parent == parent && frame->ip == call->ip && frame->rec == call->rec && frame->rb == mx_code_version(code)) {
            return i;
        }
    }
    if (o->nframes == MX_OPT_FRAMES || !mx_opt_can_inline(o, f, call, code) || off + mx_code_version(code)->block->func->nregs + MX_OPT_ARGS + 8 > MX_OPT_REGS) {
        return 0;
    } else {
        return mx_opt_frame_push(o, f, from, call, code, off);
    }
}

void mx_opt_frame_live(mx_opt_t *o, mx_opt_frame_t *frame, const mx_version_t *from) {
    const mx_resume_t *rec = frame->rec;
    if (rec->kind == MX_RESUME_AT) {
        for (uint32_t r = 0; r < rec->nkinds && r < MX_OPT_REGS; r++) {
            if (rec->kinds[r] != MX_KIND_NIL) {
                frame->live[r / 64] |= UINT64_C(1) << (r % 64);
            }
        }
    } else {
        memcpy(frame->live, mx_jit_live(&o->cc, mx_resume_target(rec)), sizeof(uint64_t) * mx_ir_live_words(from->block->func));
    }
    for (uint32_t i = 0; i < mx_opt_want(rec); i++) {
        uint32_t r = rec->out + i;
        frame->live[r / 64] &= ~(UINT64_C(1) << (r % 64));
    }
}

uint32_t mx_opt_frame_push(mx_opt_t *o, uint32_t f, const mx_version_t *from, const mx_opt_call_t *call, uint8_t *code, uint32_t off) {
    mx_version_t *rb = mx_code_version(code);
    uint32_t top = off + rb->block->func->nregs + MX_OPT_ARGS + 8;
    mx_opt_frame_t *frame = &o->frames[o->nframes];
    *frame = (mx_opt_frame_t) { .rb = rb, .rec = call->rec, .ip = call->ip, .parent = f, .off = off, .is_tail = call->is_tail };
    uint64_t site = UINT32_MAX;
    if (!call->is_tail) {
        site = call->rec->site_at;
    }
    frame->path = ((o->frames[f].path + (uint64_t)(uintptr_t)from->block) * MX_VM_HASH_MULT + site) * MX_VM_HASH_MULT + 1;
    if (call->is_tail) {
        frame->parent = o->frames[f].parent;
        memcpy(frame->live, o->frames[f].live, sizeof(frame->live));
    } else {
        mx_opt_frame_live(o, frame, from);
    }
    if (top > o->nslots) {
        o->nslots = top;
    }
    if (off + rb->frame + 2 + 2 * call->n > o->room) {
        o->room = off + rb->frame + 2 + 2 * call->n;
    }
    mx_jit_note_ref(&o->cc, code);
    o->nframes += 1;
    return o->nframes - 1;
}

uint8_t *mx_opt_return_code(mx_opt_t *o, const mx_resume_t *rec, const mx_kind_t *kinds) {
    if (rec->kind != MX_RESUME_AT) {
        return mx_opt_values_code(o->vm, rec, kinds);
    } else {
        uint64_t key = (uint64_t)kinds[0] | MX_RUN_KEY_RESUMED;
        uint8_t *code = mx_run_cache_find(&rec->cache, key);
        if (code == NULL) {
            code = mx_version_at(o->vm, rec, kinds, 1, true)->code;
            mx_run_rec_put(o->vm, rec, key, code);
        }
        return code;
    }
}

bool mx_opt_is_passed_on(const mx_code_arg_t *args, uint32_t reg) {
    return (args[reg - 1].tag & 1) == 0 && args[reg - 1].value == reg;
}

void mx_opt_leaves_call(mx_opt_t *o, mx_opt_block_t *block, const mx_opt_call_t *call, const mx_opt_targets_t *targets) {
    block->next = (mx_opt_succs_t) {};
    for (uint32_t i = 0; i < targets->n; i++) {
        uint32_t frame = mx_opt_frame_new(o, block->frame, block->rb, call, targets->codes[i]);
        if (frame != 0) {
            block->next.at[block->next.n] = (mx_opt_succ_t) { .code = targets->codes[i], .frame = frame };
            block->next.n += 1;
            o->frames[frame].is_pair = targets->n == 2;
        }
        for (uint32_t i = 0; frame != 0 && i <= call->n; i++) {
            uint32_t r = o->frames[frame].off + i;
            if (i == 0 || !call->is_tail || !mx_opt_is_passed_on(((const mx_code_tailcall_lua_t *)(const void *)call->ip)->args, i)) {
                block->defs[r / 64] |= UINT64_C(1) << (r % 64);
            }
        }
    }
    bool is_only = targets->n == 2 && block->next.n != 0;
    for (uint32_t i = 0; i < block->next.n; i++) {
        is_only = is_only && o->frames[block->next.at[i].frame].rb->block->func->closures == MX_IR_CLOSURES_ONE;
    }
    for (uint32_t i = 0; i < block->next.n; i++) {
        o->frames[block->next.at[i].frame].is_only = is_only;
    }
    if (block->next.n == 1 && targets->n == 2) {
        mx_opt_site_t site = mx_opt_site_of(o->vm, block->rb, MX_HOP_CALL_LUA, call->ip);
        block->next.at[1] = (mx_opt_succ_t) { .code = mx_opt_out_code(o->vm, o->rb, &(mx_opt_out_t) {}, &site), .frame = block->frame, .is_out = true };
        block->next.n = 2;
    }
}

bool mx_opt_is_return(const mx_opt_t *o, uint32_t f, mx_hop_t hop, const uint8_t *ip) {
    if (f == 0) {
        return false;
    } else if (hop == MX_HOP_CALL_FAST) {
        return ((const mx_code_call_t *)(const void *)ip)->rec->kind == MX_RESUME_RETURN && (mx_opt_is_setmeta(o, hop, ip) || mx_opt_is_call((uint8_t *)(uintptr_t)ip));
    } else if (hop == MX_HOP_RETURN) {
        return !((const mx_code_return_t *)(const void *)ip)->is_spread;
    } else {
        return hop == MX_HOP_RETURN0 || hop == MX_HOP_RETURN1;
    }
}

bool mx_opt_is_blank_block(const mx_ir_block_t *block) {
    mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
    mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur);
    while (step.is_valid && (step.instr.op == MX_IR_INSTR_OPCODE_LINE || step.instr.op == MX_IR_INSTR_OPCODE_KEEP || (step.instr.op == MX_IR_INSTR_OPCODE_CLOSE && !block->func->has_cells))) {
        step = mx_ir_block_next(block, block->code_len, &cur);
    }
    return !step.is_valid;
}

bool mx_opt_is_bare_return(const mx_ir_block_t *block) {
    for (uint32_t i = 0; i < MX_OPT_TEST_DEPTH && mx_opt_is_blank_block(block); i++) {
        if (block->branch_op == MX_IR_BRANCH_OPCODE_RETURN) {
            return mx_ir_block_branch(block).arg_count == 0;
        } else if (block->branch_op != MX_IR_BRANCH_OPCODE_FALL && block->branch_op != MX_IR_BRANCH_OPCODE_JUMP) {
            return false;
        }
        block = mx_ir_block_target(block, 0);
    }
    return false;
}

bool mx_opt_is_deep(const mx_opt_t *o, uint32_t f, const mx_code_call_lua_t *op, const mx_opt_targets_t *targets) {
    const mx_version_t *rb = o->rb;
    const mx_resume_t *rec = op->rec;
    bool is_self = f == 0 && rb->block->is_func && targets->n == 1 && targets->codes[0] == rb->code && !rb->is_vararg && !rb->block->func->has_cells;
    if (!is_self || op->is_spread || op->n > MX_OPT_ARGS || rec->kind != MX_RESUME_VALUES || rec->want != 0 || rec->has_cell_out || (o->deep_rec != NULL && o->deep_rec != rec)) {
        return false;
    } else {
        return mx_opt_is_bare_return(mx_resume_target(rec));
    }
}

size_t mx_opt_deep_step(const mx_version_t *rb) {
    return (size_t)rb->frame + MX_IR_FRAME_WORDS;
}

void mx_opt_enter_deep(mx_opt_t *o) {
    const mx_opt_block_t *head = &o->blocks[1];
    if (o->nphi_args + head->npreds > MX_OPT_PHI_ARGS) {
        o->is_bad = true;
    } else {
        o->deep = mx_opt_pin(o, 1, (mx_opt_val_t) { .op = MX_OPT_OP_PHI, .extra = o->nphi_args, .kind = MX_KIND_INT }, 0);
        o->deep_next = mx_opt_bin(o, MX_OPT_OP_ADD, o->deep, mx_opt_int(o, 1));
        o->nphi_args += head->npreds;
    }
}

void mx_opt_fill_deep(mx_opt_t *o) {
    const mx_opt_block_t *head = &o->blocks[1];
    for (uint32_t p = 0; p < head->npreds; p++) {
        uint32_t last = head->preds[p];
        while (o->blocks[last].segment != 0) {
            last = o->blocks[last].segment;
        }
        uint32_t *arg = &o->phi_args[o->vals[o->deep].extra + p];
        if (head->preds[p] == 0) {
            *arg = mx_opt_int(o, 0);
        } else if (o->blocks[last].next.at[0].is_deep) {
            *arg = o->deep_next;
        } else {
            *arg = o->deep;
        }
    }
}

bool mx_opt_can_compare(const mx_t *vm, const mx_code_meta_cmp_t *op) {
    mx_kind_t table = vm->kinds.table;
    mx_obj_t handler = vm->kinds.ptr[table].ops[MX_OP_EQ];
    bool is_std = mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_eq.fn;
    bool is_tables = ((op->a.tag | op->b.tag) & 1) == 0 && (mx_kind_t)(op->a.tag >> 1) == table && (mx_kind_t)(op->b.tag >> 1) == table;
    return op->op == MX_OP_EQ && op->rec->kind == MX_RESUME_BRANCH && is_std && is_tables;
}

bool mx_opt_can_split(const mx_opt_t *o, const mx_opt_block_t *block, const mx_opt_step_t *last) {
    if (last->hop != MX_HOP_TABLE_GET_IR || !o->is_careful || block->next.kind == MX_KIND_NIL) {
        return false;
    } else {
        const mx_resume_t *rec = ((const mx_code_get_ir_t *)(const void *)last->ip)->rec;
        return mx_opt_is_warm(o, mx_run_cache_find(&rec->cache, UINT64_C(2) << 48), block->frame);
    }
}

void mx_opt_leaves_get(mx_opt_t *o, mx_opt_block_t *block, mx_opt_step_t *last) {
    const mx_opt_field_t *known = mx_opt_field_known(o, block, last);
    if (known == NULL) {
        block->next = mx_opt_succs(o->vm, last->hop, last->ip);
        last->is_number = block->next.n == 1 && mx_opt_is_number(o, last, &block->next.kind, 1);
        if (last->hop == MX_HOP_TABLE_GET_SK && block->next.n != 0 && mx_opt_is_inherited((const void *)last->ip) && !o->is_careful && !o->is_merged) {
            mx_opt_fork(o, block, (const void *)last->ip);
        }
    } else {
        last->is_number = mx_opt_is_number(o, last, known->kinds, known->n);
        block->next = (mx_opt_succs_t) { .n = known->n, .kind = known->kinds[0] };
        for (uint32_t i = 0; i < known->n; i++) {
            uint8_t *code = mx_opt_value_code(o->vm, mx_opt_get_rec(last->hop, last->ip), known->kinds[i]);
            block->next.at[i] = (mx_opt_succ_t) { .code = code, .kind = known->kinds[i], .is_sure = true, .is_elem = known->n == 2 };
        }
    }
    if (last->is_number) {
        uint8_t *code = mx_opt_value_code(o->vm, mx_opt_get_rec(last->hop, last->ip), MX_KIND_FLOAT);
        block->next = (mx_opt_succs_t) { .n = 1, .at = { { .code = code, .kind = MX_KIND_FLOAT, .is_sure = true } }, .kind = MX_KIND_FLOAT };
    }
}

void mx_opt_leaves(mx_opt_t *o, mx_opt_block_t *block, mx_opt_step_t *last) {
    uint32_t f = block->frame;
    block->next = (mx_opt_succs_t) {};
    if (last->hop == MX_HOP_CALL_LUA) {
        const mx_code_call_lua_t *op = (const void *)last->ip;
        mx_opt_targets_t targets = mx_opt_targets_of(&op->cache);
        mx_opt_pick_target(o, block, op->fn, &targets);
        if (mx_opt_is_deep(o, f, op, &targets)) {
            uint32_t room = o->rb->frame + MX_IR_FRAME_WORDS + 2 * MX_OPT_ARGS;
            if (room > o->room) {
                o->room = room;
            }
            o->deep_rec = op->rec;
            block->next = (mx_opt_succs_t) { .n = 1, .at = { { .code = targets.codes[0], .is_deep = true } } };
            for (uint32_t r = 1; r <= o->rb->nparams; r++) {
                if (r > op->n || !mx_opt_is_passed_on(op->args, r)) {
                    block->defs[r / 64] |= UINT64_C(1) << (r % 64);
                }
            }
        } else if (!op->is_spread) {
            mx_opt_leaves_call(o, block, &(mx_opt_call_t) { .ip = last->ip, .rec = op->rec, .n = op->n }, &targets);
        }
    } else if (last->hop == MX_HOP_TAILCALL_LUA) {
        const mx_code_tailcall_lua_t *op = (const void *)last->ip;
        mx_opt_targets_t targets = mx_opt_targets_of(&op->cache);
        if (f != 0 && !op->is_spread && targets.n == 1 && !o->is_flat) {
            o->has_objs = true;
            mx_opt_leaves_call(o, block, &(mx_opt_call_t) { .ip = last->ip, .rec = o->frames[f].rec, .n = op->n, .is_tail = true }, &targets);
        }
    } else if (last->hop == MX_HOP_META_OP && !o->is_flat) {
        mx_code_meta_op_t *op = (void *)last->ip;
        const mx_code_way_t *way = &mx_code_meta_ways(op)[0];
        mx_code_arg_t args[2] = { op->args[0], op->args[op->nargs - 1] };
        if (mx_jit_can_meta(&o->cc, op->op, way, args, op->rec)) {
            o->has_objs = true;
            mx_opt_leaves_call(o, block, &(mx_opt_call_t) { .ip = last->ip, .rec = op->rec, .n = 2 }, &(mx_opt_targets_t) { .codes = { way->code }, .n = 1 });
        }
    } else if (mx_opt_is_setmeta(o, last->hop, last->ip) && ((const mx_code_call_t *)(const void *)last->ip)->rec->kind == MX_RESUME_VALUES) {
        mx_kind_t table = o->vm->kinds.table;
        last->kind = table;
        block->next = (mx_opt_succs_t) { .n = 1, .at = { { .code = mx_opt_value_code(o->vm, ((const mx_code_call_t *)(const void *)last->ip)->rec, table), .frame = f } }, .kind = table };
    } else if (mx_opt_is_return(o, f, last->hop, last->ip)) {
        const mx_opt_frame_t *frame = &o->frames[f];
        mx_kind_t kinds[MX_OPT_RETS] = {};
        if (last->hop == MX_HOP_RETURN1) {
            kinds[0] = (mx_kind_t)(((const mx_code_return1_t *)(const void *)last->ip)->v.tag >> 1);
        } else if (mx_opt_is_setmeta(o, last->hop, last->ip)) {
            kinds[0] = o->vm->kinds.table;
        } else if (last->hop == MX_HOP_CALL_FAST) {
            kinds[0] = mx_opt_call_kind(last->ip);
        } else if (last->hop == MX_HOP_RETURN) {
            const mx_code_return_t *op = (const void *)last->ip;
            for (uint32_t i = 0; i < op->n && i < MX_OPT_RETS; i++) {
                kinds[i] = (mx_kind_t)(op->args[i].tag >> 1);
            }
        }
        block->next = (mx_opt_succs_t) { .n = 1, .at = { { .code = mx_opt_return_code(o, frame->rec, kinds), .frame = frame->parent } } };
        for (uint32_t i = 0; i < mx_opt_want(frame->rec); i++) {
            uint32_t r = o->frames[frame->parent].off + frame->rec->out + i;
            block->defs[r / 64] |= UINT64_C(1) << (r % 64);
        }
    } else if (mx_opt_is_inext(o->vm, last->hop, last->ip)) {
        const mx_resume_t *rec = ((const mx_code_call_t *)(const void *)last->ip)->rec;
        mx_jit_way_t way = mx_jit_inext_way(rec);
        mx_kind_t none[2] = {};
        block->next = (mx_opt_succs_t) { .n = 2, .at = { { .code = way.code, .frame = f, .kind = way.kind, .is_elem = true },{ .code = mx_opt_values_code(o->vm, rec, none), .frame = f } }, .kind = way.kind };
    } else if (last->hop == MX_HOP_META_CMP && mx_opt_can_compare(o->vm, (const void *)last->ip)) {
        const mx_resume_t *rec = ((const mx_code_meta_cmp_t *)(const void *)last->ip)->rec;
        block->next = (mx_opt_succs_t) { .n = 2, .at = { { .code = mx_jit_branch_code(&o->cc, rec, true), .frame = f }, { .code = mx_jit_branch_code(&o->cc, rec, false), .frame = f } } };
    } else {
        mx_opt_leaves_get(o, block, last);
        if (block->next.n == 1 && mx_opt_can_split(o, block, last)) {
            const mx_resume_t *rec = ((const mx_code_get_ir_t *)(const void *)last->ip)->rec;
            block->next.at[0].is_elem = true;
            block->next.at[0].kind = block->next.kind;
            block->next.at[1] =(mx_opt_succ_t) { .code = mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) };
            block->next.n = 2;
        }
        last->kind = block->next.kind;
        for (uint32_t i = 0; i < block->next.n; i++) {
            block->next.at[i].frame = f;
        }
    }
}

void mx_opt_live_out(mx_opt_t *o, const mx_opt_block_t *block, const mx_opt_step_t *last, uint64_t *live) {
    bool is_leaving = block->next.n != 0 && block->next.at[0].frame != block->frame;
    if ((last->hop == MX_HOP_CALL_LUA || last->hop == MX_HOP_META_OP) && block->next.n != 0) {
        memcpy(live, o->frames[block->next.at[0].frame].live, sizeof(uint64_t) * MX_OPT_REG_WORDS);
    }
    for (uint32_t i = 0; i < block->next.n && !is_leaving; i++) {
        const mx_opt_succ_t *succ = &block->next.at[i];
        if (succ->code != NULL) {
            const mx_version_t *to = mx_code_version(succ->code);
            for (uint32_t r = 0; r < to->nkinds; r++) {
                if (to->kinds[r] != MX_KIND_NIL) {
                    live[r / 64] |= UINT64_C(1) << (r % 64);
                }
            }
        } else {
            const uint64_t *from = mx_jit_live(&o->cc, succ->edge->block);
            for (uint32_t w = 0; w < mx_ir_live_words(block->rb->block->func); w++) {
                live[w] |= from[w];
            }
        }
    }
}

void mx_opt_note_defs(mx_opt_t *o, mx_opt_block_t *block) {
    const mx_opt_step_t *last = &o->steps[block->first + block->nsteps - 1];
    uint32_t off = o->frames[block->frame].off;
    for (uint32_t i = 0; i < block->nsteps; i++) {
        const mx_opt_step_t *step = &o->steps[block->first + i];
        uint32_t def = mx_opt_def(step->hop, step->ip);
        if (def < MX_OPT_REGS - off) {
            def += off;
            block->defs[def / 64] |= UINT64_C(1) << (def % 64);
        }
        o->has_mask = o->has_mask || (step->hop >= MX_HOP_BAND_I64_RR && step->hop <= MX_HOP_BAND_I64_IR);
        o->has_left = o->has_left || (step->hop >= MX_HOP_SHL_I64_RR && step->hop <= MX_HOP_SHL_I64_IR);
        o->has_right = o->has_right || (step->hop >= MX_HOP_SHR_I64_RR && step->hop <= MX_HOP_SHR_I64_IR);
    }
    if (last->hop >= MX_HOP_BR_LT_I64_RR && last->hop <= MX_HOP_BR_EQ_I64_IR && block->next.n == 1) {
        const mx_code_br_rr_t *op = (const void *)last->ip;
        for (uint32_t i = 0; i < 2; i++) {
            mx_jit_pick_t pick = mx_jit_pick_of(op->edges[i].code, op->edges[1 - i].code, MX_OPT_PICK_SKEW);
            if (pick.is_valid && pick.out < MX_OPT_REGS - off) {
                uint32_t def = off + pick.out;
                block->defs[def / 64] |= UINT64_C(1) << (def % 64);
            }
        }
    }
}

void mx_opt_walk_elem(mx_opt_t *o, uint32_t b) {
    mx_opt_block_t *block = &o->blocks[b];
    if (o->nsteps == MX_OPT_STEPS) {
        o->is_bad = true;
    } else {
        mx_opt_step_t *step = &o->steps[o->nsteps];
        *step = o->steps[block->first];
        step->kind = block->next.kind;
        block->first = o->nsteps;
        block->nsteps = 1;
        o->nsteps += 1;
        uint32_t off = o->frames[block->frame].off;
        uint32_t out = ((const mx_code_get_ir_t *)(const void *)step->ip)->out;
        uint32_t n = 1;
        if (step->hop == MX_HOP_CALL_FAST) {
            const mx_resume_t *rec = ((const mx_code_call_t *)(const void *)step->ip)->rec;
            out = rec->out;
            n = rec->want;
        }
        for (uint32_t r = off + out; r < off + out + n && r < MX_OPT_REGS; r++) {
            block->defs[r / 64] |= UINT64_C(1) << (r % 64);
        }
    }
}

void mx_opt_walk(mx_opt_t *o, uint32_t b) {
    mx_opt_block_t *block = &o->blocks[b];
    mx_version_t *rb = block->rb;
    uint8_t *ip = rb->code + sizeof(mx_code_entry_t);
    bool is_done = false;
    block->first = o->nsteps;
    while (!is_done && !o->is_bad) {
        if (o->nsteps == MX_OPT_STEPS) {
            o->is_bad = true;
        } else {
            mx_hop_t hop = mx_jit_hop_of(o->vm, (uintptr_t)mx_code_hop(ip));
            uint32_t bytes = mx_opt_hop_bytes(hop);
            mx_opt_step_t *step = &o->steps[o->nsteps];
            step->ip = ip;
            step->hop = hop;
            step->kind = MX_KIND_NIL;
            step->is_number = false;
            o->nsteps += 1;
            is_done = bytes == 0;
            if (hop == MX_HOP_TABLE_SET || hop == MX_HOP_TABLE_SET_SK || hop == MX_HOP_TABLE_SET_IR || hop == MX_HOP_TABLE_SET_IK) {
                is_done = !mx_opt_note_store(o, block, hop, ip);
            } else if (hop == MX_HOP_UPVAL_SET) {
                is_done = !mx_opt_is_stored((mx_kind_t)(((const mx_code_upval_set_t *)(const void *)ip)->v.tag >> 1));
                block->stores |= UINT32_C(1) << mx_opt_class_add(o, MX_OPT_OP_UPVAL, 0);
            } else if (hop == MX_HOP_TABLE_NEW || hop == MX_HOP_TABLE_INIT_SK) {
                is_done = o->is_flat || !mx_opt_is_new(hop, ip);
                o->has_objs = o->has_objs || !is_done;
            }
            ip += bytes;
        }
    }
    if (o->is_bad) {
        return;
    }
    block->nsteps = o->nsteps - block->first;
    mx_opt_step_t *last = &o->steps[o->nsteps - 1];
    uint64_t live[MX_OPT_REG_WORDS] = {};
    mx_opt_leaves(o, block, last);
    mx_opt_live_out(o, block, last, live);
    if (mx_opt_is_inext(o->vm, last->hop, last->ip)) {
        const mx_resume_t *rec = ((const mx_code_call_t *)(const void *)last->ip)->rec;
        for (uint32_t r = rec->out; r < rec->out + rec->want && r < MX_OPT_REGS; r++) {
            live[r / 64] &= ~(UINT64_C(1) << (r % 64));
        }
    }
    for (uint32_t i = block->nsteps; i > 0; i--) {
        mx_opt_step_t *step = &o->steps[block->first + i - 1];
        uint32_t uses[MX_OPT_USES];
        uint32_t n = mx_opt_uses(o, step->hop, step->ip, uses);
        uint32_t def = mx_opt_def(step->hop, step->ip);
        if (def < MX_OPT_REGS) {
            live[def / 64] &= ~(UINT64_C(1) << (def % 64));
        }
        for (uint32_t u = 0; u < n; u++) {
            if (uses[u] < MX_OPT_REGS) {
                live[uses[u] / 64] |= UINT64_C(1) << (uses[u] % 64);
            }
        }
        memcpy(step->live, live, sizeof(live));
    }
    mx_opt_note_defs(o, block);
}

bool mx_opt_is_warm(const mx_opt_t *o, const uint8_t *code, uint32_t f) {
    if (code == NULL) {
        return false;
    } else {
        const mx_version_t *rb = mx_code_version(code);
        const mx_code_entry_t *entry = (const void *)code;
        return !rb->is_hooked && rb->block->func == mx_opt_frame_func(o, f) && (f != 0 || rb->block->id >= o->rb->block->id) && (entry->entry != o->vm->jit.back || entry->count != 0);
    }
}

bool mx_opt_returns(const mx_opt_t *o, mx_ir_block_t *block) {
    const mx_ir_block_t *head = o->rb->block;
    mx_ir_block_t *work[MX_OPT_BLOCKS];
    uint32_t len = 0;
    if (block != NULL && block->func == head->func && block->id >= head->id) {
        work[0] = block;
        len = 1;
    }
    for (uint32_t i = 0; i < len; i++) {
        for (uint32_t t = 0; t < 2; t++) {
            mx_ir_block_t *next = mx_ir_block_target(work[i], t);
            if (next == head) {
                return true;
            }
            bool is_known = next == NULL || next->func != head->func || next->id < head->id || len == MX_OPT_BLOCKS;
            for (uint32_t w = 0; w < len && !is_known; w++) {
                is_known = work[w] == next;
            }
            if (!is_known) {
                work[len] = next;
                len += 1;
            }
        }
    }
    return false;
}

uint32_t mx_opt_block_new(mx_opt_t *o, mx_version_t *rb, uint32_t f) {
    if (o->nblocks == MX_OPT_BLOCKS) {
        o->is_bad = true;
        return 0;
    } else {
        mx_opt_block_t *block = &o->blocks[o->nblocks];
        mx_opt_list_t vals = block->vals;
        vals.len = 0;
        *block = (mx_opt_block_t) { .rb = rb, .vals = vals, .frame = f };
        o->nblocks += 1;
        return o->nblocks - 1;
    }
}

uint32_t mx_opt_block_of(const mx_opt_t *o, const mx_version_t *rb, uint32_t f, uint8_t fork) {
    if (rb == o->rb && f == 0) {
        return 1;
    } else {
        for (uint32_t b = 1; b < o->nblocks; b++) {
            if (o->blocks[b].rb == rb && o->blocks[b].frame == f && o->blocks[b].fork == fork && !o->blocks[b].is_pre && !o->blocks[b].is_elem) {
                return b;
            }
        }
        return MX_OPT_EXIT;
    }
}

bool mx_opt_has_meta(const mx_opt_t *o, const mx_code_chain_t *chain) {
    return !o->is_careful && chain->n != 0 && !chain->meta->is_shared && chain->meta->ptr != &mx_table_none;
}

const mx_ir_block_t *mx_opt_method_of(const mx_opt_t *o, const mx_code_chain_t *chain) {
    if (!mx_opt_has_meta(o, chain) || chain->is_absent) {
        return NULL;
    }
    const mx_obj_table_t *tbl = chain->meta->ptr;
    for (uint32_t i = 0; i <= chain->n; i++) {
        uint32_t slot = chain->slot;
        if (i < chain->n) {
            slot = chain->levels[i].index;
        }
        if (tbl == NULL || tbl->entries == NULL || slot >= mx_table_hash_cap(tbl)) {
            return NULL;
        }
        mx_obj_t value = mx_table_entry_val(&tbl->entries[slot]);
        if (i == chain->n && mx_obj_is_closure(value)) {
            return mx_obj_get_closure(value)->block;
        } else if (i == chain->n || value.kind != o->vm->kinds.table) {
            return NULL;
        }
        tbl = mx_obj_get_table(value);
        if (i + 1 < chain->n) {
            tbl = tbl->meta;
        }
    }
    return NULL;
}

void mx_opt_pick_target(const mx_opt_t *o, const mx_opt_block_t *block, uint32_t fn, mx_opt_targets_t *targets) {
    const mx_opt_fork_t *fork = &o->forks[block->fork];
    bool is_method = block->fork != 0 && targets->n == 2 && fork->method != NULL && fork->code == block->rb->code && fork->out == fn;
    for (uint32_t i = 0; i + 1 < block->nsteps && is_method; i++) {
        const mx_opt_step_t *step = &o->steps[block->first + i];
        is_method = mx_opt_def(step->hop, step->ip) != fn;
    }
    for (uint32_t i = 0; i < 2 && is_method && targets->n == 2; i++) {
        if (mx_code_version(targets->codes[i])->block == fork->method) {
            *targets = (mx_opt_targets_t) { .codes = { targets->codes[i] }, .n = 1 };
        }
    }
}

bool mx_opt_has_metas(const mx_opt_t *o, const mx_code_chains_t *chains) {
    return chains->n == 2 && mx_opt_has_meta(o, &chains->ways[0]) && mx_opt_has_meta(o, &chains->ways[1]) && chains->ways[0].meta->ptr != chains->ways[1].meta->ptr;
}

bool mx_opt_is_alike(const mx_opt_t *o, const mx_code_chain_t *a, const mx_code_chain_t *b) {
    if (mx_opt_has_meta(o, a) && mx_opt_has_meta(o, b)) {
        return a->meta->ptr == b->meta->ptr;
    } else {
        const mx_code_level_t *x = &a->levels[0];
        const mx_code_level_t *y = &b->levels[0];
        return x->index == y->index && x->size == y->size && x->is_empty == y->is_empty;
    }
}

bool mx_opt_can_fork(const mx_opt_t *o, const mx_code_chains_t *chains) {
    if (chains->n != 2 || chains->ways[0].n == 0 || chains->ways[1].n == 0) {
        return false;
    } else if (mx_opt_has_metas(o, chains)) {
        return o->nforks + 2 <= MX_OPT_FORKS && o->nblocks < MX_OPT_FORK_BLOCKS;
    } else {
        const mx_code_level_t *a = &chains->ways[0].levels[0];
        const mx_code_level_t *b = &chains->ways[1].levels[0];
        return !a->is_empty && !b->is_empty && a->size != b->size && o->nforks + 2 <= MX_OPT_FORKS && o->nblocks < MX_OPT_FORK_BLOCKS;
    }
}

mx_opt_succ_t mx_opt_fork_succ(const mx_code_get_sk_t *op, uint32_t w) {
    mx_opt_succ_t to = (mx_opt_succ_t) { .way = (uint8_t)(w + 1) };
    if (op->chains->ways[w].is_absent) {
        to.code = mx_run_cache_find(&op->rec->cache, UINT64_C(2) << 48);
    } else {
        mx_jit_way_t way = mx_opt_way(op->rec, &op->hot);
        if (way.kind != MX_KIND_FLOAT) {
            to.code = way.code;
            to.kind = way.kind;
        }
    }
    return to;
}

void mx_opt_fork(mx_opt_t *o, mx_opt_block_t *block, const mx_code_get_sk_t *op) {
    const mx_code_chains_t *chains = op->chains;
    uint32_t nmatches = 0;
    uint32_t match = 0;
    for (uint32_t i = 0; i < chains->n && block->fork != 0; i++) {
        if (chains->ways[i].n != 0 && mx_opt_is_alike(o, &chains->ways[i], o->forks[block->fork].chain)) {
            match = i;
            nmatches += 1;
        }
    }
    if (nmatches == 1 && chains->n > 1) {
        mx_opt_succ_t to = mx_opt_fork_succ(op, match);
        if (to.code != NULL) {
            block->way = to.way;
            block->next = (mx_opt_succs_t) { .n = 1, .at = { to }, .kind = to.kind };
        }
    } else if (nmatches == 0 && mx_opt_can_fork(o, chains)) {
        mx_opt_succ_t a = mx_opt_fork_succ(op, 0);
        mx_opt_succ_t b = mx_opt_fork_succ(op, 1);
        if (a.code != NULL && b.code != NULL) {
            a.is_elem = true;
            b.is_elem = true;
            block->next = (mx_opt_succs_t) { .n = 2, .at = { a, b }, .kind = a.kind };
        }
    }
}

void mx_opt_edge(mx_opt_t *o, uint32_t from, uint32_t to) {
    mx_opt_block_t *b = &o->blocks[to];
    if (b->npreds == MX_OPT_PREDS) {
        o->is_bad = true;
    } else {
        b->preds[b->npreds] = from;
        b->npreds += 1;
    }
}

void mx_opt_discover(mx_opt_t *o) {
    mx_opt_block_new(o, o->rb, 0);
    o->blocks[0].is_pre = true;
    o->blocks[0].is_in = true;
    o->blocks[0].nsuccs = 1;
    o->blocks[0].succs[0] = 1;
    mx_opt_block_new(o, o->rb, 0);
    for (uint32_t b = 1; b < o->nblocks && !o->is_bad; b++) {
        mx_opt_block_t *block = &o->blocks[b];
        if (block->is_elem) {
            mx_opt_walk_elem(o, b);
        } else {
            mx_opt_walk(o, b);
        }
        for (uint32_t i = 0; i < block->next.n && !o->is_bad; i++) {
            uint32_t to = MX_OPT_EXIT;
            const mx_opt_succ_t *succ = &block->next.at[i];
            if (succ->is_elem) {
                to = mx_opt_block_new(o, block->rb, block->frame);
                if (!o->is_bad) {
                    o->blocks[to].is_elem = true;
                    o->blocks[to].is_kind = block->next.at[1].is_elem;
                    o->blocks[to].first = block->first + block->nsteps - 1;
                    o->blocks[to].fork = block->fork;
                    o->blocks[to].way = succ->way;
                    if (succ->way != 0) {
                        const mx_code_get_sk_t *op = (const void *)o->steps[block->first + block->nsteps - 1].ip;
                        o->nforks += 1;
                        const mx_code_chain_t *chain = &op->chains->ways[succ->way - 1];
                        o->forks[o->nforks] = (mx_opt_fork_t) { .chain = chain, .method = mx_opt_method_of(o, chain), .code = succ->code, .out = op->out };
                        o->blocks[to].fork = o->nforks;
                    }
                    o->blocks[to].next = (mx_opt_succs_t) { .n = 1, .at = { { .code = succ->code, .frame = succ->frame, .is_sure = succ->is_sure } }, .kind = succ->kind };
                }
            } else if (!succ->is_out && (succ->is_sure || mx_opt_is_warm(o, succ->code, succ->frame))) {
                mx_version_t *rb = mx_code_version(succ->code);
                uint8_t fork = block->fork;
                if (succ->frame == block->frame && rb->block->id <= block->rb->block->id) {
                    fork = 0;
                }
                to = mx_opt_block_of(o, rb, succ->frame, fork);
                if (to == MX_OPT_EXIT) {
                    to = mx_opt_block_new(o, rb, succ->frame);
                    o->blocks[to].fork = fork;
                }
            }
            block->succs[i] = to;
        }
        block->nsuccs = block->next.n;
    }
    o->blocks[1].is_in = true;
    bool is_changed = true;
    while (is_changed && !o->is_bad) {
        is_changed = false;
        for (uint32_t b = o->nblocks - 1; b > 1; b--) {
            mx_opt_block_t *block = &o->blocks[b];
            for (uint32_t i = 0; i < block->nsuccs && !block->is_in; i++) {
                if (block->succs[i] != MX_OPT_EXIT && o->blocks[block->succs[i]].is_in) {
                    block->is_in = true;
                    is_changed = true;
                }
            }
        }
    }
    bool is_loop = false;
    for (uint32_t b = 1; b < o->nblocks; b++) {
        for (uint32_t i = 0; i < o->blocks[b].nsuccs; i++) {
            is_loop = is_loop || o->blocks[b].succs[i] == 1;
        }
    }
    uint32_t work = 0;
    for (uint32_t b = 1; b < o->nblocks && (!is_loop || o->deep_rec != NULL); b++) {
        o->blocks[b].is_in = o->blocks[b].nsuccs != 0;
        work += o->blocks[b].nsteps * (uint32_t)o->blocks[b].is_in;
    }
    o->is_bad = o->is_bad || o->blocks[1].nsuccs == 0 || (!is_loop && work < MX_OPT_WORK_MIN);
    for (uint32_t b = 0; b < o->nblocks && !o->is_bad; b++) {
        mx_opt_block_t *block = &o->blocks[b];
        for (uint32_t i = 0; i < block->nsuccs && block->is_in; i++) {
            if (block->next.at[i].is_elem) {
                o->blocks[block->succs[i]].is_in = true;
            }
        }
        for (uint32_t i = 0; i < block->nsuccs && block->is_in; i++) {
            if (block->succs[i] != MX_OPT_EXIT && !o->blocks[block->succs[i]].is_in) {
                block->succs[i] = MX_OPT_EXIT;
                block->cuts |= (uint8_t)(1u << i);
            }
            if (block->succs[i] != MX_OPT_EXIT) {
                mx_opt_edge(o, b, block->succs[i]);
            }
        }
    }
}

void mx_opt_fuse(mx_opt_t *o) {
    for (uint32_t b = 1; b < o->nblocks; b++) {
        mx_opt_block_t *block = &o->blocks[b];
        while (block->is_in && block->nsuccs == 1 && block->succs[0] != MX_OPT_EXIT && o->blocks[block->succs[0]].npreds == 1) {
            uint32_t s = block->succs[0];
            mx_opt_block_t *next = &o->blocks[s];
            uint32_t last = b;
            while (o->blocks[last].segment != 0) {
                last = o->blocks[last].segment;
            }
            o->blocks[last].segment = s;
            for (uint32_t w = 0; w < MX_OPT_REG_WORDS; w++) {
                block->defs[w] |= next->defs[w];
            }
            block->stores |= next->stores;
            block->nsuccs = next->nsuccs;
            block->cuts = next->cuts;
            for (uint32_t t = 0; t < next->nsuccs; t++) {
                block->succs[t] = next->succs[t];
                for (uint32_t p = 0; next->succs[t] != MX_OPT_EXIT && p < o->blocks[next->succs[t]].npreds; p++) {
                    if (o->blocks[next->succs[t]].preds[p] == s) {
                        o->blocks[next->succs[t]].preds[p] = b;
                    }
                }
            }
            next->is_in = false;
            next->nsuccs = 0;
            next->npreds = 0;
        }
    }
}

void mx_opt_visit(mx_opt_t *o, uint32_t b) {
    mx_opt_block_t *block = &o->blocks[b];
    block->is_seen = true;
    uint32_t first = 0;
    if (block->nsuccs == 2 && block->succs[0] != MX_OPT_EXIT && block->succs[1] != MX_OPT_EXIT && o->blocks[block->succs[0]].depth > o->blocks[block->succs[1]].depth) {
        first = 1;
    }
    for (uint32_t i = 0; i < block->nsuccs; i++) {
        uint32_t to = block->succs[i ^ first];
        if (to != MX_OPT_EXIT && !o->blocks[to].is_seen) {
            mx_opt_visit(o, to);
        }
    }
    o->order[o->norder] = b;
    o->norder += 1;
}

void mx_opt_flow(mx_opt_t *o) {
    o->norder = 0;
    for (uint32_t b = 0; b < o->nblocks; b++) {
        o->blocks[b].is_seen = false;
        o->blocks[b].idom = MX_OPT_EXIT;
    }
    mx_opt_visit(o, 0);
    for (uint32_t i = 0; i < o->norder / 2; i++) {
        uint32_t swap = o->order[i];
        o->order[i] = o->order[o->norder - 1 - i];
        o->order[o->norder - 1 - i] = swap;
    }
    for (uint32_t i = 0; i < o->norder; i++) {
        o->blocks[o->order[i]].order = i;
    }
    o->blocks[0].idom = 0;
    bool is_changed = true;
    while (is_changed) {
        is_changed = false;
        for (uint32_t i = 1; i < o->norder; i++) {
            mx_opt_block_t *block = &o->blocks[o->order[i]];
            uint32_t idom = MX_OPT_EXIT;
            for (uint32_t p = 0; p < block->npreds; p++) {
                uint32_t from = block->preds[p];
                if (o->blocks[from].idom != MX_OPT_EXIT && idom == MX_OPT_EXIT) {
                    idom = from;
                } else if (o->blocks[from].idom != MX_OPT_EXIT) {
                    while (from != idom) {
                        if (o->blocks[from].order > o->blocks[idom].order) {
                            from = o->blocks[from].idom;
                        } else {
                            idom = o->blocks[idom].idom;
                        }
                    }
                }
            }
            if (block->idom != idom) {
                block->idom = idom;
                is_changed = true;
            }
        }
    }
}

bool mx_opt_dominates(const mx_opt_t *o, uint32_t a, uint32_t b) {
    while (o->blocks[b].order > o->blocks[a].order) {
        b = o->blocks[b].idom;
    }
    return a == b;
}

bool mx_opt_in_loop(const mx_opt_t *o, uint32_t b, uint32_t head) {
    uint32_t at = o->blocks[b].loop;
    while (at != 0 && at != head) {
        at = o->blocks[at].outer;
    }
    return at == head;
}

void mx_opt_loop_mark(mx_opt_t *o, uint32_t h) {
    uint32_t work[MX_OPT_BLOCKS];
    uint32_t nwork = 0;
    mx_opt_block_t *head = &o->blocks[h];
    for (uint32_t b = 0; b < o->nblocks; b++) {
        o->blocks[b].is_seen = false;
    }
    for (uint32_t p = 0; p < head->npreds; p++) {
        uint32_t from = head->preds[p];
        if (o->blocks[from].order >= head->order && !o->blocks[from].is_seen) {
            o->is_bad = o->is_bad || !mx_opt_dominates(o, h, from);
            o->blocks[from].is_seen = true;
            work[nwork] = from;
            nwork += 1;
        }
    }
    head->is_seen = true;
    while (nwork != 0 && !o->is_bad) {
        nwork -= 1;
        uint32_t b = work[nwork];
        for (uint32_t p = 0; p < o->blocks[b].npreds && b != h; p++) {
            uint32_t from = o->blocks[b].preds[p];
            if (!o->blocks[from].is_seen) {
                o->blocks[from].is_seen = true;
                work[nwork] = from;
                nwork += 1;
            }
        }
    }
    uint32_t outer = head->loop;
    for (uint32_t b = 0; b < o->nblocks; b++) {
        if (o->blocks[b].is_seen) {
            o->blocks[b].loop = h;
            o->blocks[b].depth += 1;
        }
    }
    head->outer = outer;
    head->is_head = true;
}

void mx_opt_loops(mx_opt_t *o) {
    for (uint32_t b = 0; b < o->nblocks; b++) {
        o->blocks[b].loop = 0;
        o->blocks[b].outer = 0;
        o->blocks[b].depth = 0;
        o->blocks[b].is_head = false;
    }
    for (uint32_t i = 0; i < o->norder && !o->is_bad; i++) {
        const mx_opt_block_t *block = &o->blocks[o->order[i]];
        bool has_back = false;
        for (uint32_t p = 0; p < block->npreds; p++) {
            has_back = has_back || o->blocks[block->preds[p]].order >= i;
        }
        if (has_back) {
            mx_opt_loop_mark(o, o->order[i]);
        }
    }
}

bool mx_opt_preheaders(mx_opt_t *o) {
    uint32_t n = o->nblocks;
    for (uint32_t h = 2; h < n && !o->is_bad; h++) {
        if (o->blocks[h].is_head) {
            uint32_t pre = mx_opt_block_new(o, o->blocks[h].rb, o->blocks[h].frame);
            mx_opt_block_t *head = &o->blocks[h];
            uint32_t npreds = head->npreds;
            uint32_t preds[MX_OPT_PREDS];
            memcpy(preds, head->preds, sizeof(preds));
            head->npreds = 0;
            head->pre = pre;
            o->blocks[pre].is_pre = true;
            o->blocks[pre].is_in = true;
            o->blocks[pre].nsuccs = 1;
            o->blocks[pre].succs[0] = h;
            mx_opt_edge(o, pre, h);
            for (uint32_t p = 0; p < npreds; p++) {
                if (mx_opt_dominates(o, h, preds[p])) {
                    mx_opt_edge(o, preds[p], h);
                } else {
                    mx_opt_block_t *block = &o->blocks[preds[p]];
                    bool is_moved = false;
                    for (uint32_t i = 0; i < block->nsuccs; i++) {
                        if (block->succs[i] == h && !is_moved) {
                            block->succs[i] = pre;
                            is_moved = true;
                        }
                    }
                    mx_opt_edge(o, preds[p], pre);
                }
            }
        }
    }
    return o->nblocks != n;
}

bool mx_opt_is_same_fn(const mx_opt_t *o, uint32_t b, uint32_t r) {
    const mx_opt_block_t *block = &o->blocks[b];
    const mx_opt_frame_t *frame = &o->frames[block->frame];
    bool is_same = block->is_head && block->frame != 0 && r == frame->off && block->rb == frame->rb && !o->is_careful;
    for (uint32_t p = 0; p < block->npreds && is_same; p++) {
        uint32_t last = block->preds[p];
        while (o->blocks[last].segment != 0) {
            last = o->blocks[last].segment;
        }
        is_same = block->preds[p] == block->pre || o->blocks[last].next.n == 1;
    }
    return is_same;
}

void mx_opt_enter_reg(mx_opt_t *o, uint32_t b, uint32_t r, mx_kind_t kind) {
    mx_opt_block_t *block = &o->blocks[b];
    uint32_t first = o->states[block->preds[0]].regs[r];
    bool is_same;
    bool is_whole = true;
    if (block->is_head) {
        first = o->states[block->pre].regs[r];
        is_same = (((block->defs[r / 64] | (o->mutated[r / 64] * (uint64_t)o->has_objs)) >> (r % 64)) & 1) == 0 || mx_opt_is_same_fn(o, b, r);
        is_whole = first != 0;
    } else {
        is_same = true;
        for (uint32_t p = 0; p < block->npreds; p++) {
            uint32_t v = o->states[block->preds[p]].regs[r];
            is_whole = is_whole && v != 0;
            is_same = is_same && v == first;
        }
    }
    if (kind == MX_KIND_NIL && is_whole) {
        kind = mx_opt_at(o, first)->kind;
    } else if (kind != MX_KIND_NIL) {
        o->is_bad = o->is_bad || !is_whole;
    }
    if (!is_whole) {
        o->now.regs[r] = 0;
    } else if (is_same) {
        o->now.regs[r] = first;
    } else if (o->has_objs && mx_opt_enter_obj(o, b, r)) {
        o->is_bad = o->is_bad || o->now.regs[r] == 0;
    } else if (o->nphi_args + block->npreds > MX_OPT_PHI_ARGS) {
        o->is_bad = true;
    } else {
        uint32_t at = o->nphi_args;
        o->nphi_args += block->npreds;
        for (uint32_t p = 0; p < block->npreds; p++) {
            if (block->is_head) {
                o->phi_args[at + p] = 0;
            } else {
                o->phi_args[at + p] = o->states[block->preds[p]].regs[r];
            }
        }
        o->now.regs[r] = mx_opt_pin(o, b, (mx_opt_val_t) { .op = MX_OPT_OP_PHI, .extra = at, .imm = r, .kind = kind }, 0);
    }
}

void mx_opt_enter_memory(mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    for (uint32_t i = 0; i < o->nclasses; i++) {
        uint32_t first = o->states[block->preds[0]].memory[i];
        bool is_same = true;
        if (block->is_head) {
            first = o->states[block->pre].memory[i];
            is_same = ((block->stores >> i) & 1) == 0;
        }
        for (uint32_t p = 0; p < block->npreds && !block->is_head; p++) {
            is_same = is_same && o->states[block->preds[p]].memory[i] == first;
        }
        if (is_same) {
            o->now.memory[i] = first;
        } else {
            o->now.memory[i] = mx_opt_new(o, &(mx_opt_val_t) { .op = MX_OPT_OP_MEMORY, .block = b, .imm = i });
        }
    }
}

bool mx_opt_is_entered(const mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    const mx_opt_frame_t *frame = &o->frames[block->frame];
    if (!frame->is_only || block->rb != frame->rb || block->is_head || block->is_elem || block->npreds != 1) {
        return false;
    } else {
        uint32_t last = block->preds[0];
        while (o->blocks[last].segment != 0) {
            last = o->blocks[last].segment;
        }
        return o->blocks[last].frame == frame->parent && o->blocks[last].next.n == 2;
    }
}

void mx_opt_enter(mx_opt_t *o, uint32_t b) {
    mx_opt_block_t *block = &o->blocks[b];
    const mx_version_t *rb = block->rb;
    uint32_t off = o->frames[block->frame].off;
    o->at = block->rb;
    o->frame = block->frame;
    memset(o->now.regs, 0, sizeof(uint32_t) * o->nslots);
    uint32_t nkinds = rb->nkinds;
    if (block->is_elem) {
        off = o->nslots;
        nkinds = 0;
    }
    for (uint32_t r = 0; r < off && !o->is_bad; r++) {
        mx_opt_enter_reg(o, b, r, MX_KIND_NIL);
    }
    for (uint32_t r = 0; r < nkinds && !o->is_bad; r++) {
        mx_kind_t kind = rb->kinds[r];
        if (mx_kind_is_cell(kind)) {
            o->now.regs[off + r] = 0;
        } else if (kind != MX_KIND_NIL && b == 0) {
            o->params[r] = mx_opt_new(o, &(mx_opt_val_t) { .op = MX_OPT_OP_PARAM, .imm = r, .kind = kind });
            o->now.regs[r] = o->params[r];
        } else if (kind != MX_KIND_NIL) {
            mx_opt_enter_reg(o, b, off + r, kind);
        }
    }
    if (mx_opt_is_entered(o, b)) {
        o->now.regs[off] = mx_opt_only(o, rb->block->func);
    }
    if (b == 0) {
        memset(o->now.memory, 0, sizeof(o->now.memory));
    } else {
        mx_opt_enter_memory(o, b);
    }
    if (o->deep_rec != NULL && b == 1 && !o->is_bad) {
        mx_opt_enter_deep(o);
    }
    if (o->has_objs && !o->is_bad) {
        mx_opt_obj_note(o, b);
    }
    if (o->has_objs && !o->is_bad && !block->is_head) {
        mx_opt_obj_check(o, b);
    }
    if ((block->is_head || block->is_pre) && !o->is_bad) {
        block->poll = mx_opt_snap_entry(o, block->rb->code, NULL);
    }
}

void mx_opt_fill(mx_opt_t *o, uint32_t b) {
    mx_opt_block_t *block = &o->blocks[b];
    for (uint32_t i = 0; i < block->vals.len && block->is_head; i++) {
        const mx_opt_val_t *phi = &o->vals[block->vals.ptr[i]];
        for (uint32_t p = 0; p < block->npreds && phi->op == MX_OPT_OP_PHI && block->vals.ptr[i] != o->deep; p++) {
            uint32_t v = mx_opt_phi_arg(o, phi, o->states[block->preds[p]].regs[phi->imm]);
            o->phi_args[phi->extra + p] = v;
            o->is_bad = o->is_bad || v == 0;
        }
    }
    uint32_t fn = o->frames[block->frame].off;
    for (uint32_t p = 0; p < block->npreds && mx_opt_is_same_fn(o, b, fn); p++) {
        o->is_bad = o->is_bad || mx_opt_id(o, o->states[block->preds[p]].regs[fn]) != mx_opt_id(o, o->states[block->pre].regs[fn]);
    }
    if (b == 1 && o->deep != 0) {
        mx_opt_fill_deep(o);
    }
    if (block->is_head && block->nheld != 0 && !o->is_bad) {
        mx_opt_obj_check(o, b);
    }
}

void mx_opt_segment(mx_opt_t *o, uint32_t b, uint32_t s) {
    const mx_opt_block_t *part = &o->blocks[s];
    const mx_version_t *rb = part->rb;
    const mx_opt_step_t *last = &o->steps[part->first + part->nsteps - 1];
    uint32_t off = o->frames[part->frame].off;
    o->at = part->rb;
    o->part = s;
    o->frame = part->frame;
    o->way = part->way;
    for (uint32_t r = 0; off + r < o->nslots && b != s; r++) {
        if (r >= rb->nkinds || rb->kinds[r] == MX_KIND_NIL || mx_kind_is_cell(rb->kinds[r])) {
            o->now.regs[off + r] = 0;
        }
    }
    o->nhops += part->nsteps;
    for (uint32_t i = 0; i + 1 < part->nsteps && !o->is_bad; i++) {
        mx_opt_step(o, &o->steps[part->first + i]);
    }
    if (!o->is_bad && part->next.at[0].is_deep) {
        mx_opt_step_deep(o, last);
    } else if (!o->is_bad && (last->hop == MX_HOP_CALL_LUA || last->hop == MX_HOP_META_OP || last->hop == MX_HOP_TAILCALL_LUA)) {
        mx_opt_step_enter(o, last, part);
    }
    if (!o->is_bad) {
        mx_opt_branch(o, b, last, &part->next);
    }
}

bool mx_opt_has_loop(const mx_opt_t *o) {
    for (uint32_t i = 0; i < o->norder; i++) {
        if (o->blocks[o->order[i]].is_head) {
            return true;
        }
    }
    return false;
}

bool mx_opt_is_worth(const mx_opt_t *o) {
    return !o->rb->block->is_func || mx_opt_has_loop(o) || o->nshared * MX_OPT_SHARE >= o->nhops;
}

bool mx_opt_build(mx_opt_t *o) {
    mx_opt_discover(o);
    if (!o->is_bad) {
        mx_opt_fuse(o);
        mx_opt_flow(o);
        mx_opt_loops(o);
    }
    if (!o->is_bad && mx_opt_preheaders(o) && !o->is_bad) {
        mx_opt_flow(o);
        mx_opt_loops(o);
    }
    if (!o->is_bad) {
        mx_opt_flow(o);
        for (uint32_t i = o->norder; i > 0; i--) {
            uint32_t b = o->order[i - 1];
            uint32_t h = o->blocks[b].loop;
            if (h == b) {
                h = o->blocks[b].outer;
            }
            for (uint32_t w = 0; w < MX_OPT_REG_WORDS && h != 0; w++) {
                o->blocks[h].defs[w] |= o->blocks[b].defs[w];
            }
            if (h != 0) {
                o->blocks[h].stores |= o->blocks[b].stores;
            }
        }
    }
    for (uint32_t i = 0; i < o->norder && !o->is_bad; i++) {
        uint32_t b = o->order[i];
        mx_opt_block_t *block = &o->blocks[b];
        o->cur = b;
        mx_opt_enter(o, b);
        if (block->is_pre) {
            block->term = MX_OPT_TERM_JUMP;
        } else {
            uint32_t s = b;
            do {
                mx_opt_segment(o, b, s);
                s = o->blocks[s].segment;
            } while (s != 0 && !o->is_bad);
            for (uint32_t e = 0; e < block->nsuccs && !o->is_bad; e++) {
                if (block->succs[e] == MX_OPT_EXIT) {
                    s = b;
                    while (o->blocks[s].segment != 0) {
                        s = o->blocks[s].segment;
                    }
                    const mx_opt_succ_t *succ = &o->blocks[s].next.at[e];
                    if (!succ->is_out) {
                        o->frame = succ->frame;
                        block->snaps[e] = mx_opt_snap_entry(o, succ->code, succ->edge);
                        o->snaps[block->snaps[e]].is_cut = ((block->cuts >> e) & 1) != 0;
                    }
                }
            }
        }
        memcpy(o->states[b].regs, o->now.regs, sizeof(uint32_t) * o->nslots);
        memcpy(o->states[b].memory, o->now.memory, sizeof(uint32_t) * o->nclasses);
    }
    bool is_whole = !o->is_bad;
    for (uint32_t i = 0; i < o->norder && is_whole; i++) {
        mx_opt_fill(o, o->order[i]);
    }
    return !o->is_bad && !o->has_learned && mx_opt_is_worth(o);
}

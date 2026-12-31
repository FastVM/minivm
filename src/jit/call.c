
#include "cc.h"
#include "../lua/rt/coro.h"

void mx_jit_call_next(mx_jit_cc_t *cc) {
    static const mx_x64_reg_t clobbered[] = {MX_X64_RSI, MX_X64_R8, MX_X64_R9, MX_X64_R10, MX_X64_R11};
    uint32_t nclobbered = sizeof(clobbered) / sizeof(clobbered[0]);
    uint32_t pushed = mx_jit_save_used(cc, &cc->hot, clobbered, nclobbered);
    mx_x64_lea(&cc->hot, MX_X64_RSI, MX_X64_RSP, (int32_t)(pushed * sizeof(uint64_t)));
    mx_x64_call_rip(&cc->hot, &cc->vm->jit.slots[MX_JIT_SLOT_NEXT]);
    mx_jit_restore_used(cc, &cc->hot, clobbered, nclobbered);
}

void mx_jit_call_probe(const mx_jit_cc_t *cc, mx_x64_t *a, mx_jit_slot_t slot) {
    static const mx_x64_reg_t by_hash[] = {MX_X64_R8, MX_X64_R9, MX_X64_R10};
    static const mx_x64_reg_t by_ref[] = {MX_X64_RSI, MX_X64_R8, MX_X64_R9, MX_X64_R10, MX_X64_R11};
    const mx_x64_reg_t *clobbered;
    uint32_t nclobbered;
    if (slot == MX_JIT_SLOT_LOOKUP_REF || slot == MX_JIT_SLOT_PROBE_REF) {
        clobbered = by_ref;
        nclobbered = sizeof(by_ref) / sizeof(by_ref[0]);
    } else {
        clobbered = by_hash;
        nclobbered = sizeof(by_hash) / sizeof(by_hash[0]);
    }
    mx_jit_save_used(cc, a, clobbered, nclobbered);
    mx_x64_call_rip(a, &cc->vm->jit.slots[slot]);
    mx_jit_restore_used(cc, a, clobbered, nclobbered);
}

void mx_jit_kind_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t hot, mx_x64_reg_t src, int32_t kind_at, int32_t val_at, uint8_t *stub, uint8_t *cleared, uint64_t flags, bool is_call) {
    uint64_t keys[MX_RESUME_WAYS];
    uint8_t *codes[MX_RESUME_WAYS];
    uint32_t n = 0;
    keys[n] = rec->cache.key;
    codes[n] = rec->cache.code;
    n += 1;
    for (uint32_t i = 0; i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL; i++) {
        keys[n] = rec->cache.more[i].key;
        codes[n] = rec->cache.more[i].code;
        n += 1;
    }
    uint8_t *miss = cc->cold.p;
    bool has_way = false;
    for (uint32_t i = 0; i < n; i++) {
        mx_kind_t kind = (mx_kind_t)keys[i];
        bool is_value = codes[i] != NULL && mx_jit_key_len(keys[i]) == 2 && (keys[i] & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == flags;
        if (is_value && kind != hot && (kind != MX_KIND_NIL || flags != 0 || is_call) && mx_jit_can_stitch(cc, codes[i])) {
            mx_x64_cmp16_mi(&cc->cold, src, kind_at, kind);
            uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
            mx_x64_load(&cc->cold, MX_X64_RAX, src, val_at);
            uint8_t *site = mx_jit_label_jmp(&cc->cold);
            mx_jit_push_pend(cc, codes[i], site);
            mx_jit_pend_t *p = &cc->pend[cc->npend - 1];
            p->has_val = true;
            p->val_out = out;
            p->val_kind = kind;
            mx_x64_patch(other, cc->cold.p);
            has_way = true;
        } else if (is_value && kind != hot && kind != MX_KIND_NIL && flags == 0 && !is_call && mx_jit_can_leave(cc, rec)) {
            mx_x64_cmp16_mi(&cc->cold, src, kind_at, kind);
            uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
            mx_x64_load(&cc->cold, MX_X64_RAX, src, val_at);
            mx_jit_leave_way(cc, rec, out, codes[i]);
            mx_x64_patch(other, cc->cold.p);
            has_way = true;
        }
    }
    if (cleared != NULL) {
        mx_x64_cmp16_mi(&cc->cold, src, kind_at, MX_KIND_NIL);
        mx_x64_jcc(&cc->cold, MX_X64_CC_E, cleared);
        has_way = true;
    }
    mx_x64_cmp16_mi(&cc->hot, src, kind_at, hot);
    if (has_way) {
        mx_x64_jmp(&cc->cold, stub);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
    } else {
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
}

void mx_jit_reg_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t hot, uint8_t *stub) {
    uint8_t *miss = cc->cold.p;
    bool has_way = mx_jit_cold_ways(cc, rec, out, hot, hot);
    mx_x64_cmp32_ri(&cc->hot, MX_X64_RCX, hot);
    if (has_way) {
        mx_x64_jmp(&cc->cold, stub);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
    } else {
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
}

bool mx_jit_cold_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t hot, mx_kind_t skip) {
    uint64_t keys[MX_RESUME_WAYS];
    uint8_t *codes[MX_RESUME_WAYS];
    uint32_t n = 0;
    keys[n] = rec->cache.key;
    codes[n] = rec->cache.code;
    n += 1;
    for (uint32_t i = 0; i + 1 < MX_RESUME_WAYS && rec->cache.more != NULL; i++) {
        keys[n] = rec->cache.more[i].key;
        codes[n] = rec->cache.more[i].code;
        n += 1;
    }
    bool has_way = false;
    for (uint32_t i = 0; i < n; i++) {
        mx_kind_t kind = (mx_kind_t)keys[i];
        bool is_value = codes[i] != NULL && mx_jit_key_len(keys[i]) == 2 && (keys[i] & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == 0;
        if (is_value && kind != hot && kind != skip && mx_jit_can_stitch(cc, codes[i])) {
            mx_x64_cmp32_ri(&cc->cold, MX_X64_RCX, kind);
            uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
            uint8_t *site = mx_jit_label_jmp(&cc->cold);
            mx_jit_push_pend(cc, codes[i], site);
            mx_jit_pend_t *p = &cc->pend[cc->npend - 1];
            p->has_val = true;
            p->val_out = out;
            p->val_kind = kind;
            mx_x64_patch(other, cc->cold.p);
            has_way = true;
        } else if (is_value && kind != hot && kind != skip && mx_jit_can_leave(cc, rec)) {
            mx_x64_cmp32_ri(&cc->cold, MX_X64_RCX, kind);
            uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
            mx_jit_leave_way(cc, rec, out, codes[i]);
            mx_x64_patch(other, cc->cold.p);
            has_way = true;
        }
    }
    return has_way;
}

bool mx_jit_can_leave(const mx_jit_cc_t *cc, const mx_resume_t *rec) {
    return cc->lazy == 0 && !rec->has_cell_out && !mx_jit_defer_any(cc);
}

void mx_jit_leave_way(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, uint8_t *code) {
    const uint64_t *live = mx_jit_live(cc, mx_resume_target(rec));
    mx_jit_flush_live(cc, &cc->cold, out, live, live);
    mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(out), MX_X64_RAX);
    uint8_t *site = mx_jit_label_jmp(&cc->cold);
    mx_jit_edge_stub(cc, site, mx_jit_cell(cc, code), 0);
}

void mx_jit_meta_frame(mx_jit_cc_t *cc, mx_x64_reg_t fn, const mx_code_way_t *way, uint8_t *exit) {
    const mx_code_call_t *op = (const void *)cc->ip;
    uint32_t n = op->n;
    uint8_t *code = way->code;
    const mx_version_t *crb = mx_code_version(code);
    uint32_t np = crb->nparams;
    uint32_t frame = cc->rb->frame;
    uint32_t callee = frame + 2;
    uint32_t above = frame + 2 + crb->frame + 2 + 2 * (n + 1) + MX_RUN_SLACK;
    mx_jit_meta_guard(cc, &cc->hot, fn, way, cc->vm->meta_call.key.val.bits, exit);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RBX);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
    mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RCX, (int32_t)above);
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
    mx_x64_jcc(&cc->hot, MX_X64_CC_A, exit);
    mx_x64_lea32(&cc->hot, MX_X64_RCX, MX_X64_RCX, -2);
    mx_x64_store32(&cc->hot, MX_X64_RBX, mx_jit_disp(frame), MX_X64_RCX);
    mx_x64_store32_i(&cc->hot, MX_X64_RBX, mx_jit_disp(frame) + 4, (int32_t)(MX_LINK_LUA | (1 << 8)));
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)op->rec);
    mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(frame + 1), MX_X64_RAX);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, way->handler);
    mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(callee), MX_X64_RAX);
    for (uint32_t i = 0; i < np; i++) {
        if (i == 0) {
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(callee + 1), fn);
        } else if (i <= n) {
            mx_jit_store_arg(cc, MX_X64_RBX, mx_jit_disp(callee + 1 + i), &op->args[i - 1], MX_X64_RAX);
        } else {
            mx_x64_store_i32(&cc->hot, MX_X64_RBX, mx_jit_disp(callee + 1 + i), 0);
        }
    }
    mx_x64_lea(&cc->hot, MX_X64_RBX, MX_X64_RBX, mx_jit_disp(callee));
    mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 1);
}

void mx_jit_meta_guard(mx_jit_cc_t *cc, mx_x64_t *a, mx_x64_reg_t fn, const mx_code_way_t *way, uint64_t key_bits, uint8_t *fail) {
    _Static_assert(offsetof(mx_table_entry_t, val_kind) == offsetof(mx_table_entry_t, key_kind) + sizeof(mx_kind_t), "kinds are adjacent");
    mx_x64_load(a, MX_X64_RAX, fn, (int32_t)offsetof(mx_obj_table_t, meta));
    mx_jit_way_guard(a, way, key_bits, fail);
}

void mx_jit_way_guard(mx_x64_t *a, const mx_code_way_t *way, uint64_t key_bits, uint8_t *fail) {
    int32_t at = (int32_t)(way->slot * sizeof(mx_table_entry_t));
    mx_x64_mov_ri(a, MX_X64_RCX, (uint64_t)(uintptr_t)way->meta);
    mx_x64_alu_rr(a, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
    mx_x64_jcc(a, MX_X64_CC_NE, fail);
    mx_x64_mov_ri(a, MX_X64_RCX, (uint64_t)(uintptr_t)way->entries);
    mx_x64_cmp_mr(a, MX_X64_RAX, (int32_t)offsetof(mx_obj_table_t, entries), MX_X64_RCX);
    mx_x64_jcc(a, MX_X64_CC_NE, fail);
    mx_x64_cmp32_mi(a, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key_kind), (int32_t)(((uint32_t)MX_KIND_CLOSURE << 16) | MX_KIND_STRING));
    mx_x64_jcc(a, MX_X64_CC_NE, fail);
    mx_x64_mov_ri(a, MX_X64_RDX, way->handler);
    mx_x64_cmp_mr(a, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, val), MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_NE, fail);
    mx_x64_mov_ri(a, MX_X64_RDX, key_bits);
    mx_x64_cmp_mr(a, MX_X64_RCX, at + (int32_t)offsetof(mx_table_entry_t, key), MX_X64_RDX);
    mx_x64_jcc(a, MX_X64_CC_NE, fail);
}

uint32_t mx_jit_meta_enter(mx_jit_cc_t *cc, const mx_code_way_t *way, uint8_t *stub) {
    const mx_code_call_t *op = (const void *)cc->ip;
    mx_code_arg_t params[32];
    params[0] = op->fn;
    for (uint32_t i = 0; i < op->n; i++) {
        params[i + 1] = op->args[i];
    }
    return mx_jit_inline_enter(cc, op->rec, way->code, UINT32_MAX, way->handler, params, (uint32_t)op->n + 1, 1, false, MX_KIND_NIL, stub);
}

uint32_t mx_jit_meta_resume(mx_jit_cc_t *cc, uint32_t index) {
    mx_code_call_t *op = (void *)cc->ip;
    const mx_code_way_t *way = &mx_code_call_ways(op)[index];
    uint8_t *stub = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_jit_exit_to(cc, &cc->cold);
    return mx_jit_meta_enter(cc, way, stub);
}

uint32_t mx_jit_call_meta(mx_jit_cc_t *cc) {
    mx_code_call_t *code = (void *)cc->ip;
    mx_t *vm = cc->vm;
    uint32_t n = code->n;
    const mx_code_way_t *ic = mx_code_call_ways(code);
    mx_obj_t op = vm->kinds.ptr[vm->kinds.table].ops[MX_OP_CALL];
    bool is_default = mx_obj_is_ffi(op) && mx_obj_get_ffi(op) == vm->meta_call.fn;
    bool is_table = (code->fn.tag & 1) == 0 && (mx_kind_t)(code->fn.tag >> 1) == vm->kinds.table;
    const mx_code_way_t *ways[2];
    uint32_t index[2];
    uint32_t nways = 0;
    for (uint32_t w = 0; w < 2; w++) {
        const mx_code_way_t *way = &ic[w];
        if (way->meta != NULL && way->code != NULL && way->key != 0 && (way->key & 1) == 0 && !mx_code_version(way->code)->is_vararg && mx_code_version(way->code)->nparams <= 32) {
            ways[nways] = way;
            index[nways] = w;
            nways += 1;
        }
    }
    if (!is_default || !is_table || n > 31 || nways == 0) {
        mx_jit_stop(cc);
        return 0;
    } else {
        mx_x64_reg_t fn = mx_jit_use_g(cc, (uint32_t)code->fn.value);
        bool is_inline = cc->nlabels + (cc->npend - cc->pend_at) + nways < MX_JIT_STITCH_MAX && cc->npend + nways < MX_JIT_STITCH_MAX && cc->inlined + nways <= MX_JIT_INLINE_MAX;
        for (uint32_t i = 0; i < nways && is_inline; i++) {
            is_inline = mx_jit_can_inline(cc, code->rec, ways[i]->code);
        }
        if (!is_inline) {
            mx_jit_flush(cc);
        }
        uint8_t *exit = mx_jit_exit_stub(cc);
        int32_t ops_at = mx_jit_op_at(vm, MX_OP_CALL);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, op.val.bits);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, ops_at, MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
        if (is_inline) {
            uint8_t *fail = exit;
            for (uint32_t i = nways; i > 1; i--) {
                uint8_t *chain = cc->cold.p;
                mx_jit_meta_guard(cc, &cc->cold, fn, ways[i - 1], vm->meta_call.key.val.bits, fail);
                uint8_t *site = mx_jit_label_jmp(&cc->cold);
                mx_jit_push_pend(cc, ways[i - 1]->code, site);
                cc->pend[cc->npend - 1].call_ip = cc->ip;
                cc->pend[cc->npend - 1].call_key = index[i - 1];
                fail = chain;
            }
            mx_jit_meta_guard(cc, &cc->hot, fn, ways[0], vm->meta_call.key.val.bits, fail);
            return mx_jit_meta_enter(cc, ways[0], exit);
        } else {
            for (uint32_t i = 0; i < nways; i++) {
                if (i + 1 < nways) {
                    uint8_t *tramp = cc->cold.p;
                    uint8_t *site = mx_jit_label_jmp(&cc->cold);
                    mx_jit_meta_frame(cc, fn, ways[i], tramp);
                    mx_x64_patch(site, cc->hot.p);
                } else {
                    mx_jit_meta_frame(cc, fn, ways[i], exit);
                }
            }
            return 0;
        }
    }
}

bool mx_jit_meta_kinds_match(const mx_code_arg_t *args, uint32_t nargs, const uint8_t *code) {
    const mx_version_t *crb = mx_code_version(code);
    bool is_match = crb->nkinds >= 1 && crb->kinds[0] == MX_KIND_CLOSURE;
    for (uint32_t i = 0; i < nargs && i < crb->nparams && is_match; i++) {
        mx_kind_t want;
        if (i + 1 < crb->nkinds) {
            want = crb->kinds[i + 1];
        } else {
            want = MX_KIND_NIL;
        }
        is_match = want == (mx_kind_t)(args[i].tag >> 1);
    }
    return is_match;
}

bool mx_jit_can_meta(const mx_jit_cc_t *cc, mx_op_t op, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec) {
    mx_t *vm = cc->vm;
    mx_ffi_t *std = mx_run_std_meta(vm, op);
    mx_obj_t handler_op = vm->kinds.ptr[vm->kinds.table].ops[op];
    bool is_table = (args[0].tag & 1) == 0 && (mx_kind_t)(args[0].tag >> 1) == vm->kinds.table;
    bool is_std = std != NULL && mx_obj_is_ffi(handler_op) && mx_obj_get_ffi(handler_op) == std;
    bool is_way = way != NULL && way->meta != NULL && way->code != NULL && way->key != 0 && (way->key & 1) == 0;
    return is_table && is_std && is_way && mx_jit_meta_kinds_match(args, mx_jit_meta_nargs(op), way->code) && mx_jit_can_inline(cc, rec, way->code);
}

uint32_t mx_jit_meta_nargs(mx_op_t op) {
    if (op == MX_OP_SET) {
        return 3;
    } else {
        return 2;
    }
}

uint32_t mx_jit_meta_inline(mx_jit_cc_t *cc, mx_op_t op, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec) {
    mx_t *vm = cc->vm;
    uint32_t deferred = mx_jit_defer_of(cc, cc->off + (uint32_t)args[0].value);
    mx_x64_reg_t a;
    int32_t meta_at;
    if (deferred == MX_JIT_DEFER_MAX) {
        a = mx_jit_use_g(cc, (uint32_t)args[0].value);
        meta_at = (int32_t)offsetof(mx_obj_table_t, meta);
    } else {
        a = MX_X64_RSP;
        meta_at = mx_jit_defer_at(deferred) + (int32_t)(MX_TABLE_SNUG_FIELDS * sizeof(uint64_t));
    }
    uint8_t *exit = mx_jit_exit_stub(cc);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, kinds) + offsetof(mx_kinds_t, ptr)));
    mx_x64_mov_ri(&cc->hot, MX_X64_RCX, vm->kinds.ptr[vm->kinds.table].ops[op].val.bits);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, mx_jit_op_at(vm, op), MX_X64_RCX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    uint8_t *miss = mx_jit_miss_stub(cc);
    mx_x64_load(&cc->hot, MX_X64_RAX, a, meta_at);
    mx_jit_way_guard(&cc->hot, way, mx_run_op_key(vm, op).val.bits, miss);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RCX, (int32_t)(way->slot * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val)));
    mx_x64_mov_ri(&cc->hot, MX_X64_RDX, way->key);
    mx_x64_cmp_mr(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_closure_t, block), MX_X64_RDX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, miss);
    return mx_jit_inline_enter(cc, rec, way->code, UINT32_MAX, way->handler, args, mx_jit_meta_nargs(op), 0, false, MX_KIND_NIL, exit);
}

uint32_t mx_jit_meta_op(mx_jit_cc_t *cc) {
    mx_code_meta_op_t *op = (void *)cc->ip;
    const mx_code_way_t *way = &mx_code_meta_ways(op)[0];
    mx_code_arg_t args[2] = { op->args[0], op->args[op->nargs - 1] };
    if (mx_jit_can_meta(cc, op->op, way, args, op->rec)) {
        return mx_jit_meta_inline(cc, op->op, way, args, op->rec);
    } else {
        mx_jit_call_frame(cc, MX_JIT_SLOT_META);
        return 0;
    }
}

bool mx_jit_can_inline(const mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code) {
    const mx_version_t *crb = mx_code_version(code);
    const mx_ir_func_t *func = crb->block->func;
    if (cc->ninline >= MX_JIT_INLINE_DEPTH || cc->inlined >= MX_JIT_INLINE_MAX || crb->is_hooked || crb->is_vararg || func->nblocks > MX_JIT_INLINE_BLOCKS) {
        return false;
    } else if ((rec->kind != MX_RESUME_VALUES || rec->want > 3) && rec->kind != MX_RESUME_AT && rec->kind != MX_RESUME_BRANCH && rec->kind != MX_RESUME_VOID) {
        return false;
    } else if (rec->has_cell_out || crb->start_at != 0) {
        return false;
    } else {
        const mx_code_entry_t *entry = mx_code_entry(code);
        bool is_small = func->nblocks <= MX_JIT_INLINE_SELF_BLOCKS || !mx_jit_is_recursive(cc, func);
        return is_small && (entry->entry != cc->vm->jit.back || entry->count != 0);
    }
}

bool mx_jit_is_recursive(const mx_jit_cc_t *cc, const mx_ir_func_t *func) {
    if (func == cc->rb->block->func || func == mx_code_version(cc->first)->block->func) {
        return true;
    } else {
        for (uint32_t i = 0; i < cc->ninline; i++) {
            if (cc->stack[i].rb->block->func == func) {
                return true;
            }
        }
        return false;
    }
}

bool mx_jit_is_self_call(const mx_jit_cc_t *cc, uint32_t fn_reg, uint64_t block) {
    return fn_reg == 0 && block == (uint64_t)(uintptr_t)cc->rb->block->func->head;
}

void mx_jit_guard_block(mx_jit_cc_t *cc, uint32_t fn_reg, mx_x64_reg_t fn, uint64_t block, uint8_t *exit) {
    if (!mx_jit_is_self_call(cc, fn_reg, block)) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, block);
        mx_x64_cmp_mr(&cc->hot, fn, (int32_t)offsetof(mx_obj_closure_t, block), MX_X64_RCX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
    }
}

uint32_t mx_jit_call_inline(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *stub) {
    const mx_code_call_lua_t *op = (const void *)cc->ip;
    mx_kind_t skind = (mx_kind_t)((key >> 48) - 1);
    uint64_t block = key & MX_JIT_KEY_BLOCK;
    bool is_alias = cc->upalias == cc->off + op->fn;
    uint8_t fact;
    if (is_alias) {
        fact = mx_jit_find(cc->g, 16, mx_jit_upval_fact(cc->off, cc->upalias_index));
    } else {
        fact = MX_JIT_NONE;
    }
    if (fact == MX_JIT_NONE || cc->g[fact].bits != block) {
        mx_jit_guard_block(cc, op->fn, fn, block, stub);
        if (fact != MX_JIT_NONE) {
            cc->g[fact].bits = block;
        } else if (is_alias && cc->nhead == 0) {
            mx_jit_note_seen(cc, mx_jit_upval_fact(0, cc->upalias_index), block);
        }
    }
    if (op->is_spread) {
        mx_jit_spread_guard(cc, skind, stub);
    }
    return mx_jit_inline_enter(cc, op->rec, code, op->fn, 0, op->args, op->n, 0, op->is_spread, skind, stub);
}

uint32_t mx_jit_inline_enter(mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code, uint32_t fn_reg, uint64_t fn_bits, const mx_code_arg_t *args, uint32_t n, uint32_t extra, bool is_spread, mx_kind_t skind, uint8_t *stub) {
    mx_version_t *crb = mx_code_version(code);
    uint32_t np = crb->nparams;
    uint32_t k = cc->frame + 2;
    uint32_t above = k + crb->frame + 2 + 2 * (n + (uint32_t)is_spread) + MX_RUN_SLACK;
    mx_jit_note_ref(cc, code);
    cc->upalias = UINT32_MAX;
    mx_jit_drop_limits_from(cc, cc->off + cc->frame);
    mx_jit_defer_drop_from(cc, cc->off + cc->frame, 0, 0);
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && mx_jit_fact_owner(cc->g[i].reg) >= cc->off + cc->frame) {
            cc->g[i].is_used = false;
            cc->g[i].is_dirty = false;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && cc->x[i].reg >= cc->off + cc->frame) {
            cc->x[i].is_used = false;
            cc->x[i].is_dirty = false;
        }
    }
    bool is_roomy = cc->room >= k + crb->frame + 2;
    uint32_t room;
    if (is_roomy) {
        room = cc->room - k;
    } else {
        room = above - k;
    }
    if (!is_roomy) {
        mx_x64_reg_t boff = mx_jit_peek_boff(cc);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_lea32(&cc->hot, MX_X64_RDX, boff, (int32_t)above + 2);
        mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
        mx_x64_jcc(&cc->hot, MX_X64_CC_A, stub);
    }
    mx_jit_unpin(cc);
    for (uint32_t i = 0; i < np; i++) {
        uint32_t dst = k + 1 + i;
        if (is_spread && i == n) {
            int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
            if (skind == MX_KIND_FLOAT) {
                uint32_t d = mx_jit_def_x(cc, dst);
                mx_x64_movsd_load(&cc->hot, d, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            } else {
                mx_x64_reg_t d = mx_jit_def_g(cc, dst);
                mx_x64_load(&cc->hot, d, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            }
        } else if (i >= n) {
            mx_jit_move_i(cc, dst, 0);
        } else if (!mx_jit_lend_arg(cc, dst, &args[i])) {
            mx_jit_move_arg(cc, dst, &args[i]);
        }
        mx_jit_unpin(cc);
    }
    cc->stack[cc->ninline] = (mx_jit_inline_t) {
        .rec = rec,
        .rb = cc->rb,
        .code = cc->code,
        .tail = cc->tail,
        .link_tail = cc->link_tail,
        .fn_bits = fn_bits,
        .fn_reg = fn_reg,
        .extra = extra,
        .k = k,
        .nregs = cc->nregs,
        .frame = cc->frame,
        .room = cc->room,
        .chain = cc->chain,
    };
    cc->lazy |= UINT32_C(1) << cc->ninline;
    cc->ninline += 1;
    cc->inlined += 1;
    cc->off += k;
    cc->rb = crb;
    cc->code = code;
    cc->ip = code;
    cc->nregs = crb->block->func->nregs;
    cc->frame = crb->frame;
    cc->room = room;
    cc->next_chain += 1;
    cc->chain = cc->next_chain;
    cc->hot.lag += mx_jit_disp(k);
    mx_jit_tails(cc);
    return sizeof(mx_code_entry_t);
}

void mx_jit_spread_guard(mx_jit_cc_t *cc, mx_kind_t kind, uint8_t *stub) {
    int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
    mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind), kind);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
}

uint32_t mx_jit_call_lua(mx_jit_cc_t *cc) {
    const mx_code_call_lua_t *op = (const void *)cc->ip;
    uint8_t *ip = cc->ip;
    uint32_t n = op->n;
    uint64_t key = op->cache.key;
    uint8_t *code = op->cache.code;
    bool is_spread = op->is_spread;
    if ((is_spread && (key >> 48) == 0) || n > 32 || key == 0 || (key & 1) != 0 || code == NULL || (is_spread && mx_code_version(code)->is_vararg && (key >> 48) != MX_JIT_KEY_REST) || mx_code_version(code)->nparams > 32 || mx_jit_call_ways(cc, &op->cache, is_spread).n == 0) {
        mx_jit_call_frame(cc, MX_JIT_SLOT_CALL_LUA);
        return 0;
    } else {
        const mx_resume_cache_t *cache = &op->cache;
        const mx_resume_t *rec = op->rec;
        bool is_inline = cache->more == NULL && mx_jit_can_inline(cc, rec, code);
        mx_x64_reg_t fn = MX_X64_RAX;
        if (!is_inline || !mx_jit_is_self_call(cc, op->fn, key & MX_JIT_KEY_BLOCK)) {
            fn = mx_jit_use_g(cc, op->fn);
        }
        if (is_inline) {
            uint8_t *stub = cc->cold.p;
            mx_jit_frames_cold(cc, &cc->cold);
            mx_jit_spill(cc, &cc->cold);
            mx_jit_call_miss(cc, cache, 1);
            mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_CALL_LUA);
            return mx_jit_call_inline(cc, fn, key, code, stub);
        } else {
            mx_jit_ways_t ways = mx_jit_call_ways(cc, cache, is_spread);
            bool is_poly = !is_spread && ways.n >= 2 && cc->nlabels + (cc->npend - cc->pend_at) + ways.n < MX_JIT_STITCH_MAX && cc->npend + ways.n < MX_JIT_STITCH_MAX && cc->inlined + ways.n <= MX_JIT_INLINE_MAX;
            for (uint32_t i = 0; i < ways.n && is_poly; i++) {
                is_poly = mx_jit_can_inline(cc, rec, ways.codes[i]);
            }
            if (is_poly) {
                uint8_t *helper = cc->cold.p;
                mx_jit_spill(cc, &cc->cold);
                mx_jit_call_miss(cc, cache, ways.n);
                mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_CALL_LUA);
                uint8_t *chain = cc->cold.p;
                for (uint32_t i = 1; i < ways.n; i++) {
                    mx_x64_mov_ri(&cc->cold, MX_X64_RCX, ways.keys[i] & MX_JIT_KEY_BLOCK);
                    mx_x64_cmp_mr(&cc->cold, fn, (int32_t)offsetof(mx_obj_closure_t, block), MX_X64_RCX);
                    uint8_t *other = mx_jit_label(&cc->cold, MX_X64_CC_NE);
                    uint8_t *site = mx_jit_label_jmp(&cc->cold);
                    mx_jit_push_pend(cc, ways.codes[i], site);
                    cc->pend[cc->npend - 1].call_ip = ip;
                    cc->pend[cc->npend - 1].call_key = ways.keys[i];
                    mx_x64_patch(other, cc->cold.p);
                }
                mx_x64_jmp(&cc->cold, helper);
                return mx_jit_call_inline(cc, fn, ways.keys[0], ways.codes[0], chain);
            } else {
                mx_jit_flush(cc);
                uint8_t *helper = cc->cold.p;
                mx_jit_call_miss(cc, cache, ways.n);
                mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_CALL_LUA);
                for (uint32_t i = 0; i < ways.n; i++) {
                    if (i + 1 < ways.n) {
                        uint8_t *tramp = cc->cold.p;
                        uint8_t *site = mx_jit_label_jmp(&cc->cold);
                        mx_jit_lua_frame(cc, fn, ways.keys[i], ways.codes[i], tramp);
                        mx_x64_patch(site, cc->hot.p);
                    } else {
                        mx_jit_lua_frame(cc, fn, ways.keys[i], ways.codes[i], helper);
                    }
                }
                return 0;
            }
        }
    }
}

void mx_jit_call_miss(mx_jit_cc_t *cc, const mx_resume_cache_t *cache, uint32_t nways) {
    if (nways < MX_RESUME_WAYS && !mx_run_cache_is_wild(cache)) {
        mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)mx_code_version(cc->first));
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_MISS]);
    }
}

mx_jit_ways_t mx_jit_call_ways(const mx_jit_cc_t *cc, const mx_resume_cache_t *cache, bool is_spread) {
    const mx_unit_t *unit = mx_code_version(cc->first)->block->func->unit;
    bool is_wild = mx_run_cache_is_wild(cache);
    mx_jit_ways_t ways = {};
    uint64_t key = cache->key;
    uint8_t *code = cache->code;
    for (uint32_t i = 0; i < MX_RESUME_WAYS; i++) {
        const mx_version_t *crb;
        if (code != NULL) {
            crb = mx_code_version(code);
        } else {
            crb = NULL;
        }
        bool is_kept = crb != NULL && (!is_wild || crb->block->func->unit == unit);
        if (is_kept && key != 0 && (key & 1) == 0 && ((key >> 48) != 0) == is_spread && (!is_spread || !crb->is_vararg || (key >> 48) == MX_JIT_KEY_REST) && crb->nparams <= 32) {
            ways.keys[ways.n] = key;
            ways.codes[ways.n] = code;
            ways.n += 1;
        }
        if (i + 1 < MX_RESUME_WAYS && cache->more != NULL) {
            key = cache->more[i].key;
            code = cache->more[i].code;
        } else {
            code = NULL;
        }
    }
    return ways;
}

bool mx_jit_can_back(const mx_jit_cc_t *cc, const mx_version_t *caller, const mx_resume_t *rec) {
    const mx_unit_t *unit = mx_code_version(cc->first)->block->func->unit;
    if (rec->kind != MX_RESUME_VALUES || rec->want > 3 || rec->has_cell_out || caller->block->func->unit != unit) {
        return false;
    } else if (rec->cache.code == NULL) {
        cc->vm->jit.is_lean = true;
        return false;
    } else {
        uint64_t flags = rec->cache.key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED);
        return flags == MX_RUN_KEY_RESUMED && mx_jit_key_len(rec->cache.key) == rec->want + 1;
    }
}

mx_resume_t *mx_jit_own_rec(const mx_version_t *caller, const mx_resume_t *rec) {
    mx_resume_t *own = mx_arena_alloc(&caller->block->func->unit->arena, sizeof(mx_resume_t));
    *own = *rec;
    own->cache.more = NULL;
    return own;
}

void mx_jit_tail_back(mx_jit_cc_t *cc) {
    cc->tail_rec = NULL;
    if (cc->ninline != 0 && !mx_jit_is_tail_inline(cc)) {
        mx_jit_inline_t *level = &cc->stack[cc->ninline - 1];
        if (mx_jit_can_back(cc, level->rb, level->rec)) {
            cc->tail_rec = mx_jit_own_rec(level->rb, level->rec);
            if (mx_jit_is_self_lazy(cc)) {
                level->rec = cc->tail_rec;
            } else {
                mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)cc->tail_rec);
                mx_x64_store(&cc->hot, MX_X64_RBX, -(int32_t)sizeof(mx_val_t), MX_X64_RAX);
            }
        }
    }
}

void mx_jit_tail_resume(mx_jit_cc_t *cc) {
    if (cc->tail_rec != NULL) {
        const mx_jit_inline_t *level = &cc->stack[cc->ninline - 1];
        cc->off -= level->k;
        cc->rb = level->rb;
        cc->code = level->code;
        cc->tail = level->tail;
        cc->link_tail = level->link_tail;
        cc->nregs = level->nregs;
        cc->frame = level->frame;
        cc->room = level->room;
        cc->chain = level->chain;
        cc->ninline -= 1;
        mx_jit_call_back(cc, cc->tail_rec, level->k);
    }
}

void mx_jit_call_back(mx_jit_cc_t *cc, mx_resume_t *rec, uint32_t callee) {
    uint8_t *code = rec->cache.code;
    rec->back_key = rec->cache.key;
    cc->calm = cc->nlabels + 1;
    if (mx_jit_can_stitch(cc, code)) {
        mx_jit_push_pend(cc, code, NULL);
        mx_jit_pend_t *p = &cc->pend[cc->npend - 1];
        p->back = rec;
        p->back_by = callee;
        p->nhome = 0;
    } else {
        rec->back = cc->cold.p;
        mx_x64_lea(&cc->cold, MX_X64_RBX, MX_X64_RBX, -mx_jit_disp(callee));
        if (rec->want >= 1) {
            mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(rec->out), MX_X64_RAX);
        }
        if (rec->want >= 2) {
            mx_x64_store(&cc->cold, MX_X64_RBX, mx_jit_disp(rec->out + 1u), MX_X64_RCX);
        }
        if (rec->want == 3) {
            mx_x64_movsd_store(&cc->cold, MX_X64_RBX, mx_jit_disp(rec->out + 2u), MX_JIT_XMM_SCRATCH);
        }
        uint8_t *site = mx_jit_label_jmp(&cc->cold);
        mx_jit_edge_stub(cc, site, mx_jit_cell(cc, code), 0);
    }
}

void mx_jit_lua_frame(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *exit) {
    const mx_code_call_lua_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    mx_resume_t *own = NULL;
    if (mx_jit_can_back(cc, cc->rb, op->rec)) {
        own = mx_jit_own_rec(cc->rb, op->rec);
        rec = own;
    }
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    const mx_version_t *crb = mx_code_version(code);
    uint32_t np = crb->nparams;
    uint32_t frame = cc->rb->frame;
    uint32_t above = frame + 2 + crb->frame + 2 + 2 * (n + (uint32_t)is_spread) + MX_RUN_SLACK;
    bool is_rest = is_spread && (key >> 48) == MX_JIT_KEY_REST;
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    mx_jit_guard_block(cc, op->fn, fn, key & MX_JIT_KEY_BLOCK, exit);
    if (is_spread && !is_rest) {
        mx_jit_spread_guard(cc, (mx_kind_t)((key >> 48) - 1), exit);
    }
    if (is_rest && np > n) {
        mx_x64_load32(&cc->hot, MX_X64_RCX, MX_X64_R12, len_at);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals)));
        for (uint32_t p = n; p < np; p++) {
            mx_kind_t want;
            if (p + 1 < crb->nkinds) {
                want = crb->kinds[p + 1];
            } else {
                want = MX_KIND_NIL;
            }
            int32_t at = (int32_t)((p - n) * sizeof(mx_obj_t) + offsetof(mx_obj_t, kind));
            mx_x64_cmp32_ri(&cc->hot, MX_X64_RCX, (int32_t)(p - n));
            if (want == MX_KIND_NIL) {
                uint8_t *absent = mx_jit_label(&cc->hot, MX_X64_CC_BE);
                mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, at, MX_KIND_NIL);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
                mx_x64_patch(absent, cc->hot.p);
            } else {
                mx_x64_jcc(&cc->hot, MX_X64_CC_BE, exit);
                mx_x64_cmp16_mi(&cc->hot, MX_X64_RAX, at, want);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
            }
        }
    }
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RBX);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
    mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RCX, (int32_t)above);
    if (is_rest) {
        mx_x64_push(&cc->hot, MX_X64_RCX);
        mx_x64_load32(&cc->hot, MX_X64_RCX, MX_X64_R12, len_at);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_RCX);
        mx_x64_alu_rr(&cc->hot, MX_X64_ALU_ADD, MX_X64_RDX, MX_X64_RCX);
        mx_x64_pop(&cc->hot, MX_X64_RCX);
    }
    mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
    mx_x64_jcc(&cc->hot, MX_X64_CC_A, exit);
    uint32_t callee = frame + 2;
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, 2);
    mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(frame), MX_X64_RCX);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)rec);
    mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(frame + 1), MX_X64_RAX);
    mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(callee), fn);
    for (uint32_t i = 0; i < np; i++) {
        if (i < n) {
            mx_jit_store_arg(cc, MX_X64_RBX, mx_jit_disp(callee + 1 + i), &op->args[i], MX_X64_RAX);
        } else if (is_rest && i + 1 < crb->nkinds && crb->kinds[i + 1] != MX_KIND_NIL) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals)));
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, (int32_t)((i - n) * sizeof(mx_obj_t) + offsetof(mx_obj_t, val)));
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(callee + 1 + i), MX_X64_RAX);
        } else if (is_spread && !is_rest && i == n) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals)));
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(callee + 1 + i), MX_X64_RAX);
        } else {
            mx_x64_store_i32(&cc->hot, MX_X64_RBX, mx_jit_disp(callee + 1 + i), 0);
        }
    }
    if (crb->is_vararg) {
        uint32_t nextra;
        if (n > np) {
            nextra = n - np;
        } else {
            nextra = 0;
        }
        uint32_t spill = callee + crb->frame;
        uint32_t taken;
        if (np > n) {
            taken = np - n;
        } else {
            taken = 0;
        }
        if (is_rest) {
            mx_x64_load32(&cc->hot, MX_X64_RAX, MX_X64_R12, len_at);
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RAX, (int32_t)taken);
            uint8_t *some = mx_jit_label(&cc->hot, MX_X64_CC_GE);
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, 0);
            mx_x64_patch(some, cc->hot.p);
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, (int32_t)nextra);
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(spill), MX_X64_RAX);
        } else {
            mx_x64_store_i32(&cc->hot, MX_X64_RBX, mx_jit_disp(spill), (int32_t)nextra);
        }
        for (uint32_t j = 0; j < nextra; j++) {
            const mx_code_arg_t *arg = &op->args[np + j];
            int32_t at = mx_jit_disp(spill + 2 + 2 * j);
            mx_x64_store16_i(&cc->hot, MX_X64_RBX, at + (int32_t)offsetof(mx_obj_t, kind), (uint16_t)(arg->tag >> 1));
            mx_jit_store_arg(cc, MX_X64_RBX, at + (int32_t)offsetof(mx_obj_t, val), arg, MX_X64_RAX);
        }
        if (is_rest) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals)));
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, (int32_t)(taken * sizeof(mx_obj_t)));
            mx_x64_load32(&cc->hot, MX_X64_RCX, MX_X64_R12, len_at);
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, (int32_t)taken);
            uint8_t *more = mx_jit_label(&cc->hot, MX_X64_CC_GE);
            mx_x64_mov_ri(&cc->hot, MX_X64_RCX, 0);
            mx_x64_patch(more, cc->hot.p);
            mx_x64_lea(&cc->hot, MX_X64_RDX, MX_X64_RBX, mx_jit_disp(spill + 2 + 2 * nextra));
            uint8_t *loop = cc->hot.p;
            mx_x64_test_rr(&cc->hot, MX_X64_RCX, MX_X64_RCX);
            uint8_t *done = mx_jit_label(&cc->hot, MX_X64_CC_E);
            mx_x64_movzx16(&cc->hot, MX_X64_R11, MX_X64_RAX, 0);
            mx_x64_store(&cc->hot, MX_X64_RDX, 0, MX_X64_R11);
            mx_x64_load(&cc->hot, MX_X64_R11, MX_X64_RAX, 8);
            mx_x64_store(&cc->hot, MX_X64_RDX, 8, MX_X64_R11);
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RAX, (int32_t)sizeof(mx_obj_t));
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_ADD, MX_X64_RDX, (int32_t)sizeof(mx_obj_t));
            mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, 1);
            mx_x64_jmp(&cc->hot, loop);
            mx_x64_patch(done, cc->hot.p);
        }
    }
    mx_x64_lea(&cc->hot, MX_X64_RBX, MX_X64_RBX, mx_jit_disp(callee));
    mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 1);
    if (own != NULL) {
        mx_jit_call_back(cc, own, callee);
    }
}

bool mx_jit_tail_overlaps(const mx_code_arg_t *args, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        const mx_code_arg_t *arg = &args[i];
        if ((arg->tag & 1) == 0 && arg->value >= 1 && arg->value < i + 1) {
            return true;
        }
    }
    return false;
}

uint32_t mx_jit_tailcall_lua(mx_jit_cc_t *cc) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    uint32_t n = op->n;
    uint64_t key = op->cache.key;
    uint8_t *code = op->cache.code;
    bool is_spread = op->is_spread;
    if ((is_spread && ((key >> 48) == 0 || (key >> 48) == MX_JIT_KEY_REST)) || n > 32 || key == 0 || (key & 1) != 0 || code == NULL || mx_code_version(code)->is_vararg || mx_code_version(code)->nparams > 32 || mx_jit_call_ways(cc, &op->cache, is_spread).n == 0) {
        mx_jit_call_frame(cc, MX_JIT_SLOT_TAILCALL_LUA);
        mx_jit_tail_resume(cc);
        return 0;
    } else {
        mx_x64_reg_t fn = mx_jit_use_g(cc, op->fn);
        mx_jit_ways_t ways = mx_jit_call_ways(cc, &op->cache, is_spread);
        bool is_single = ways.n == 1 && op->cache.more == NULL;
        bool is_inline = mx_jit_is_tail_inline(cc);
        bool is_stitch = is_single && !is_inline && mx_jit_can_tail_stitch(cc, ways.codes[0]);
        if (cc->ninline != 0 && !is_inline) {
            mx_jit_flush_outer(cc);
        }
        if (is_inline || is_stitch) {
            mx_jit_use_g(cc, 0);
        }
        uint8_t *helper = cc->cold.p;
        mx_jit_spill(cc, &cc->cold);
        mx_jit_call_miss(cc, &op->cache, ways.n);
        mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_TAILCALL_LUA);
        if (is_inline) {
            return mx_jit_tail_inline(cc, fn, ways.keys[0], ways.codes[0], helper);
        } else if (is_stitch) {
            return mx_jit_tail_stitch(cc, fn, ways.keys[0], ways.codes[0], helper);
        } else {
            for (uint32_t i = 0; i < ways.n; i++) {
                if (i + 1 < ways.n) {
                    uint8_t *tramp = cc->cold.p;
                    uint8_t *site = mx_jit_label_jmp(&cc->cold);
                    mx_jit_tail_frame(cc, fn, ways.keys[i], ways.codes[i], tramp);
                    mx_x64_patch(site, cc->hot.p);
                } else {
                    mx_jit_tail_frame(cc, fn, ways.keys[i], ways.codes[i], helper);
                }
            }
            mx_jit_tail_resume(cc);
            return 0;
        }
    }
}

bool mx_jit_is_tail_inline(const mx_jit_cc_t *cc) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    uint64_t key = op->cache.key;
    const uint8_t *code = op->cache.code;
    if (code == NULL || op->cache.more != NULL || op->n > 32 || key == 0 || (key & 1) != 0 || mx_code_version(code)->nparams > 32) {
        return false;
    } else {
        mx_jit_ways_t ways = mx_jit_call_ways(cc, &op->cache, op->is_spread);
        return ways.n == 1 && mx_jit_can_tail_inline(cc, ways.codes[0]);
    }
}

bool mx_jit_tail_clashes(const mx_code_tailcall_lua_t *op, const mx_version_t *crb) {
    uint32_t count;
    if (crb->nparams < op->n) {
        count = crb->nparams;
    } else {
        count = op->n;
    }
    bool is_reading_fn = false;
    for (uint32_t i = 0; i < count; i++) {
        is_reading_fn = is_reading_fn || ((op->args[i].tag & 1) == 0 && op->args[i].value == 0);
    }
    return is_reading_fn || mx_jit_tail_overlaps(op->args, count);
}

bool mx_jit_can_tail_inline(const mx_jit_cc_t *cc, uint8_t *code) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    const mx_version_t *crb = mx_code_version(code);
    const mx_ir_func_t *func = crb->block->func;
    if (cc->ninline == 0 || cc->inlined >= MX_JIT_INLINE_MAX || op->is_spread || crb->is_hooked || crb->is_vararg || crb->start_at != 0 || func->nblocks > MX_JIT_INLINE_BLOCKS) {
        return false;
    } else if (func->has_cells || cc->rb->block->func->has_cells || mx_jit_tail_clashes(op, crb)) {
        return false;
    } else if (mx_jit_is_recursive(cc, func)) {
        return false;
    } else {
        const mx_code_entry_t *entry = mx_code_entry(code);
        return entry->entry != cc->vm->jit.back || entry->count != 0;
    }
}

uint32_t mx_jit_tail_inline(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *exit) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    mx_version_t *crb = mx_code_version(code);
    uint32_t np = crb->nparams;
    uint32_t need = crb->frame + MX_RUN_SLACK;
    mx_jit_guard_block(cc, op->fn, fn, key & MX_JIT_KEY_BLOCK, exit);
    if (cc->room < need) {
        uint32_t above = crb->frame + 2 + 2 * op->n + MX_RUN_SLACK;
        mx_x64_reg_t boff = mx_jit_peek_boff(cc);
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_lea32(&cc->hot, MX_X64_RDX, boff, (int32_t)above + 2);
        mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
        mx_x64_jcc(&cc->hot, MX_X64_CC_A, exit);
    }
    mx_jit_shared_upvals(cc, fn, crb->block->func, exit);
    mx_x64_store16_i(&cc->hot, MX_X64_RBX, -11, 0);
    mx_x64_store16_i(&cc->hot, MX_X64_RBX, -10, 0x8000);
    mx_x64_reg_t self = mx_jit_def_g(cc, 0);
    mx_x64_mov_rr(&cc->hot, self, fn);
    mx_jit_unpin(cc);
    for (uint32_t i = 0; i < np; i++) {
        if (i < op->n) {
            mx_jit_move_arg(cc, 1 + i, &op->args[i]);
        } else {
            mx_jit_move_i(cc, 1 + i, 0);
        }
        mx_jit_unpin(cc);
    }
    mx_jit_defer_drop_from(cc, cc->off, cc->off + 1, cc->off + 1 + np);
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t reg = cc->g[i].reg;
        bool is_param = (reg & MX_JIT_FACT) == 0 && reg <= cc->off + np;
        if (cc->g[i].is_used && mx_jit_fact_owner(reg) >= cc->off && !is_param && (reg & MX_JIT_FACT_UPVAL) == 0) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && cc->x[i].reg > cc->off + np) {
            cc->x[i] = (mx_jit_cache_t) {};
        }
    }
    mx_jit_drop_limits_from(cc, cc->off);
    mx_jit_note_ref(cc, code);
    cc->fresh = UINT32_MAX;
    cc->held = (mx_jit_held_t) {};
    cc->fold.ip = NULL;
    cc->inlined += 1;
    cc->rb = crb;
    cc->code = code;
    cc->ip = code;
    cc->nregs = crb->block->func->nregs;
    cc->frame = crb->frame;
    cc->room = need;
    cc->next_chain += 1;
    cc->chain = cc->next_chain;
    mx_jit_tails(cc);
    return sizeof(mx_code_entry_t);
}

bool mx_jit_can_tail_stitch(const mx_jit_cc_t *cc, uint8_t *code) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    const mx_version_t *crb = mx_code_version(code);
    if (cc->ninline != 0 || op->is_spread || crb->is_hooked || crb->is_vararg || crb->block->func->has_cells || cc->rb->block->func->has_cells) {
        return false;
    } else if (mx_jit_tail_clashes(op, crb)) {
        return false;
    } else if (code == cc->first || mx_jit_label_of(cc, code) != NULL) {
        return true;
    } else if (cc->nlabels + (cc->npend - cc->pend_at) >= MX_JIT_STITCH_MAX || cc->npend >= MX_JIT_STITCH_MAX) {
        return false;
    } else {
        const mx_code_entry_t *entry = mx_code_entry(code);
        return !mx_jit_is_shared(cc, code) && (entry->entry != cc->vm->jit.back || entry->count >= cc->vm->jit.threshold);
    }
}

void mx_jit_shared_upvals(mx_jit_cc_t *cc, mx_x64_reg_t fn, const mx_ir_func_t *func, uint8_t *exit) {
    uint32_t both = MX_JIT_FACT | MX_JIT_FACT_UPVAL;
    const mx_ir_func_t *from = cc->rb->block->func;
    mx_x64_reg_t old = mx_jit_use_g(cc, 0);
    uint64_t guarded[4] = {};
    cc->upalias = UINT32_MAX;
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t reg = cc->g[i].reg;
        if (cc->g[i].is_used && (reg & both) == both && !mx_jit_is_boff(reg) && mx_jit_fact_owner(reg) == cc->off) {
            uint32_t index;
            if (mx_jit_is_upslot(reg)) {
                index = mx_jit_upslot_index(reg);
            } else {
                index = reg & 0xff;
            }
            uint64_t bit = UINT64_C(1) << (index & 63);
            uint32_t to = mx_jit_upval_pair(from, func, index);
            if (to != UINT32_MAX && fn != old && (guarded[index >> 6] & bit) == 0) {
                mx_x64_load(&cc->hot, MX_X64_RAX, fn, (int32_t)(offsetof(mx_obj_closure_t, upvals) + to * sizeof(mx_obj_upval_t *)));
                mx_x64_cmp_mr(&cc->hot, old, (int32_t)(offsetof(mx_obj_closure_t, upvals) + index * sizeof(mx_obj_upval_t *)), MX_X64_RAX);
                mx_x64_jcc(&cc->hot, MX_X64_CC_NE, exit);
                guarded[index >> 6] |= bit;
            }
            if (to == UINT32_MAX) {
                cc->g[i] = (mx_jit_cache_t) {};
            } else {
                cc->g[i].reg = mx_jit_upval_renamed(reg, to);
            }
        }
    }
}

uint32_t mx_jit_tail_stitch(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *exit) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    uint32_t n = op->n;
    mx_version_t *crb = mx_code_version(code);
    uint32_t np = crb->nparams;
    uint32_t count;
    if (np < n) {
        count = np;
    } else {
        count = n;
    }
    uint32_t need = crb->frame + MX_RUN_SLACK;
    mx_jit_guard_block(cc, op->fn, fn, key & MX_JIT_KEY_BLOCK, exit);
    if (cc->room < need) {
        uint32_t above = crb->frame + 2 + 2 * n + MX_RUN_SLACK;
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RBX);
        mx_x64_alu_rm(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
        mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RCX, (int32_t)above);
        mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
        mx_x64_jcc(&cc->hot, MX_X64_CC_A, exit);
    }
    mx_jit_shared_upvals(cc, fn, crb->block->func, exit);
    mx_x64_store16_i(&cc->hot, MX_X64_RBX, -11, 0);
    mx_x64_store16_i(&cc->hot, MX_X64_RBX, -10, 0x8000);
    mx_x64_reg_t self = mx_jit_def_g(cc, 0);
    mx_x64_mov_rr(&cc->hot, self, fn);
    mx_jit_unpin(cc);
    for (uint32_t i = 0; i < np; i++) {
        if (i < count) {
            mx_jit_move_arg(cc, 1 + i, &op->args[i]);
        } else {
            mx_jit_move_i(cc, 1 + i, 0);
        }
        mx_jit_unpin(cc);
    }
    cc->rb = crb;
    cc->code = code;
    cc->nregs = crb->block->func->nregs;
    cc->frame = crb->frame;
    cc->room = need;
    const mx_jit_label_t *label = mx_jit_label_of(cc, code);
    if (code == cc->first) {
        mx_jit_back_edge(cc);
        return 0;
    } else if (label != NULL) {
        mx_jit_merge(cc, label->homes, label->nhome, mx_jit_live(cc, crb->block));
        mx_jit_back_poll(cc, label, crb);
        mx_x64_jmp(&cc->hot, label->at);
        return 0;
    } else {
        return mx_jit_stitch(cc, code);
    }
}

void mx_jit_tail_frame(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *exit) {
    const mx_code_tailcall_lua_t *op = (const void *)cc->ip;
    uint32_t n = op->n;
    const mx_version_t *crb = mx_code_version(code);
    uint32_t np = crb->nparams;
    bool is_spread = op->is_spread;
    uint32_t above = crb->frame + 2 + 2 * (n + (uint32_t)is_spread) + MX_RUN_SLACK;
    if (crb->is_vararg || (is_spread && (key >> 48) == MX_JIT_KEY_REST)) {
        mx_x64_jmp(&cc->hot, exit);
    } else {
        mx_jit_guard_block(cc, op->fn, fn, key & MX_JIT_KEY_BLOCK, exit);
        if (is_spread) {
            mx_jit_spread_guard(cc, (mx_kind_t)((key >> 48) - 1), exit);
        }
        const mx_code_arg_t *args = op->args;
        uint32_t count;
        if (np < n) {
            count = np;
        } else {
            count = n;
        }
        bool is_roomy = cc->room >= crb->frame + MX_RUN_SLACK && cc->room >= cc->frame + 2 + count;
        uint8_t boff = mx_jit_find(cc->g, 16, mx_jit_boff_fact(cc->off));
        if (!is_roomy && boff != MX_JIT_NONE) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
            mx_x64_lea32(&cc->hot, MX_X64_RDX, boff, (int32_t)above + 2);
            mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
            mx_x64_jcc(&cc->hot, MX_X64_CC_A, exit);
        } else if (!is_roomy) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
            mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RBX);
            mx_x64_alu_rm(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
            mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
            mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RCX, (int32_t)above);
            mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
            mx_x64_jcc(&cc->hot, MX_X64_CC_A, exit);
        }
        mx_x64_store16_i(&cc->hot, MX_X64_RBX, -11, 0);
        mx_x64_store16_i(&cc->hot, MX_X64_RBX, -10, 0x8000);
        if (mx_jit_tail_overlaps(args, count)) {
            for (uint32_t i = 0; i < count; i++) {
                mx_jit_store_arg(cc, MX_X64_RBX, mx_jit_disp(cc->frame + 2 + i), &args[i], MX_X64_RAX);
            }
            for (uint32_t i = 0; i < count; i++) {
                mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_disp(cc->frame + 2 + i));
                mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(1 + i), MX_X64_RAX);
            }
        } else {
            for (uint32_t i = 0; i < count; i++) {
                if ((args[i].tag & 1) != 0 || args[i].value != i + 1 || !mx_jit_is_stored(cc, i + 1)) {
                    mx_jit_store_arg(cc, MX_X64_RBX, mx_jit_disp(1 + i), &args[i], MX_X64_RAX);
                }
            }
        }
        uint32_t filled;
        if (is_spread && n < np) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals)));
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(1 + n), MX_X64_RAX);
            filled = n + 1;
        } else {
            filled = count;
        }
        for (uint32_t i = filled; i < np; i++) {
            mx_x64_store_i32(&cc->hot, MX_X64_RBX, mx_jit_disp(1 + i), 0);
        }
        mx_x64_store(&cc->hot, MX_X64_RBX, 0, fn);
        mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 1);
    }
}

void mx_jit_frame_seq(mx_jit_cc_t *cc, mx_x64_t *a, mx_jit_slot_t slot) {
    mx_jit_slot_t tramp;
    if (slot == MX_JIT_SLOT_FFI) {
        tramp = MX_JIT_SLOT_T_FFI;
    } else if (slot == MX_JIT_SLOT_CORO) {
        tramp = MX_JIT_SLOT_T_CORO;
    } else if (slot == MX_JIT_SLOT_FFI_AFTER) {
        tramp = MX_JIT_SLOT_T_FFI_AFTER;
    } else if (slot == MX_JIT_SLOT_CALL_LUA) {
        tramp = MX_JIT_SLOT_T_CALL_LUA;
    } else if (slot == MX_JIT_SLOT_META) {
        tramp = MX_JIT_SLOT_T_META;
    } else {
        tramp = MX_JIT_SLOT_T_TAILCALL_LUA;
    }
    mx_x64_mov_ri(a, MX_X64_RDX, (uint64_t)(uintptr_t)cc->ip);
    mx_x64_mov_ri(a, MX_X64_RCX, (uint64_t)(uintptr_t)cc->rb);
    mx_x64_jmp(a, cc->vm->jit.slots[tramp]);
}

uint8_t *mx_jit_frame_stub(mx_jit_cc_t *cc, mx_jit_slot_t slot) {
    uint8_t *stub = cc->cold.p;
    mx_jit_frame_seq(cc, &cc->cold, slot);
    return stub;
}

void mx_jit_code_call(mx_jit_cc_t *cc, mx_jit_slot_t slot, mx_hop_t hop) {
    mx_jit_flush(cc);
    mx_jit_call_rt(cc, &cc->hot, slot, hop);
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, mx_jit_exit_stub(cc));
    mx_x64_jmp_m(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
}

void mx_jit_call_frame(mx_jit_cc_t *cc, mx_jit_slot_t slot) {
    mx_jit_flush(cc);
    mx_jit_frame_seq(cc, &cc->hot, slot);
}

uint32_t mx_jit_many(mx_jit_cc_t *cc, const mx_resume_t *rec, uint64_t key, uint8_t *code, mx_x64_reg_t src, int32_t at, uint8_t *stub) {
    uint32_t want = rec->want;
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    if (want != 0) {
        mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, (int32_t)want);
        mx_x64_jcc(&cc->hot, MX_X64_CC_B, stub);
    }
    for (uint32_t i = 0; i < want; i++) {
        mx_x64_cmp16_mi(&cc->hot, src, at + (int32_t)(i * sizeof(mx_obj_t)) + kind_at, mx_jit_key_kind(key, want, i));
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    }
    bool can_stitch = mx_jit_can_stitch(cc, code);
    for (uint32_t i = 0; i < want; i++) {
        int32_t from = at + (int32_t)(i * sizeof(mx_obj_t)) + val_at;
        mx_kind_t kind = mx_jit_key_kind(key, want, i);
        if (!can_stitch) {
            mx_x64_load(&cc->hot, MX_X64_RAX, src, from);
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(rec->out + i), MX_X64_RAX);
        } else if (kind == MX_KIND_FLOAT) {
            uint32_t x = mx_jit_def_x(cc, rec->out + i);
            mx_x64_movsd_load(&cc->hot, x, src, from);
            cc->x[x].is_pinned = false;
        } else {
            mx_x64_reg_t d = mx_jit_def_g(cc, rec->out + i);
            mx_x64_load(&cc->hot, d, src, from);
            cc->g[d].is_pinned = false;
        }
    }
    if (can_stitch) {
        return mx_jit_continue(cc, code);
    } else {
        mx_jit_edge_jmp(cc, mx_jit_cell(cc, code), 0);
        return 0;
    }
}

uint8_t *mx_jit_ways_stub(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_x64_reg_t src, int32_t at, uint8_t *fallback) {
    uint32_t want = rec->want;
    if (want < 2 || want > 3 || rec->has_cell_out || rec->kind != MX_RESUME_VALUES) {
        return fallback;
    } else {
        uint8_t *start = cc->cold.p;
        mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)rec);
        mx_x64_lea(&cc->cold, MX_X64_RSI, src, at);
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_DELIVER2 + want - 2]);
        mx_x64_test_rr(&cc->cold, MX_X64_RAX, MX_X64_RAX);
        mx_x64_jcc(&cc->cold, MX_X64_CC_E, fallback);
        mx_x64_jmp_m(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
        return start;
    }
}

uint32_t mx_jit_call_ffi_result(mx_jit_cc_t *cc, const mx_resume_t *rec, int32_t at, uint8_t *after) {
    uint64_t key = rec->cache.key;
    uint8_t *code = rec->cache.code;
    uint32_t want = rec->want;
    uint64_t flags = key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED);
    uint8_t *ways = mx_jit_ways_stub(cc, rec, MX_X64_RBX, at, after);
    if (rec->kind != MX_RESUME_VALUES || want > MX_JIT_WANT_MAX || rec->has_cell_out || code == NULL || mx_jit_key_len(key) != want + 1 || flags != MX_RUN_KEY_RESUMED) {
        mx_x64_jmp(&cc->hot, ways);
        return 0;
    } else if (want != 1) {
        return mx_jit_many(cc, rec, key, code, MX_X64_RBX, at, ways);
    } else {
        int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
        int32_t kind_at = at + (int32_t)offsetof(mx_obj_t, kind);
        int32_t val_at = at + (int32_t)offsetof(mx_obj_t, val);
        mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 0);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, after);
        mx_jit_kind_ways(cc, rec, rec->out, (mx_kind_t)key, MX_X64_RBX, kind_at, val_at, after, NULL, MX_RUN_KEY_RESUMED, true);
        return mx_jit_finish_get(cc, rec, rec->out, mx_jit_cell(cc, code), (mx_kind_t)key, MX_X64_RBX, val_at);
    }
}

uint32_t mx_jit_append_spread(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_jit_bit_t *hash = &cc->vm->jit.layout.table_index_hash;
    const mx_resume_t *rec = op->rec;
    const mx_code_arg_t *a = &op->args[0];
    const mx_code_arg_t *b = &op->args[1];
    mx_val_t bits = { .bits = op->ffi };
    bool is_append = (op->fn.tag & 1) != 0 && op->fn.value == op->ffi && mx_ref_obj(bits.ref) == (void *)mx_prim_table_append && op->is_spread && op->n == 2;
    bool is_simple = rec->kind == MX_RESUME_VALUES && rec->want <= 1 && !rec->has_cell_out;
    if (!is_append || !is_simple || (a->tag & 1) != 0 || (mx_kind_t)(a->tag >> 1) != cc->vm->kinds.table || (b->tag & 1) == 0 || b->value - 1 >= (UINT64_C(1) << 24)) {
        return UINT32_MAX;
    }
    uint64_t at = b->value - 1;
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
    int32_t slot = (int32_t)(at * sizeof(mx_obj_t));
    mx_x64_reg_t t = mx_jit_use_g(cc, (uint32_t)a->value);
    uint8_t *stub = cc->cold.p;
    mx_jit_spill(cc, &cc->cold);
    mx_jit_frame_seq(cc, &cc->cold, MX_JIT_SLOT_FFI);
    mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 1);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)at);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_cap), (int32_t)at);
    mx_x64_jcc(&cc->hot, MX_X64_CC_BE, stub);
    mx_x64_test8_mi(&cc->hot, t, (int32_t)hash->off, hash->mask);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_x64_cmp16_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, akind), MX_KIND_MIXED);
    mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
    mx_jit_barrier(cc, t, MX_KIND_STRING, stub);
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
    mx_x64_movzx16(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, kind));
    mx_x64_test_rr(&cc->hot, MX_X64_RDX, MX_X64_RDX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
    mx_x64_load(&cc->hot, MX_X64_RCX, t, (int32_t)offsetof(mx_obj_table_t, slots));
    mx_x64_store(&cc->hot, MX_X64_RCX, slot + (int32_t)offsetof(mx_obj_t, kind), MX_X64_RDX);
    mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_obj_t, val));
    mx_x64_store(&cc->hot, MX_X64_RCX, slot + (int32_t)offsetof(mx_obj_t, val), MX_X64_RDX);
    mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, array_len), (int32_t)(at + 1));
    mx_x64_cmp32_mi(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), (int32_t)at);
    uint8_t *other = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    mx_x64_store32_i(&cc->hot, t, (int32_t)offsetof(mx_obj_table_t, len), (int32_t)(at + 1));
    mx_x64_patch(other, cc->hot.p);
    mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 0);
    mx_kind_t kinds[1] = { MX_KIND_NIL };
    uint64_t key = mx_version_kinds_key(kinds, rec->want) | MX_RUN_KEY_RESUMED;
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code == NULL) {
        code = mx_version_values(cc->vm, rec, kinds, rec->want, true)->code;
        mx_run_rec_put(cc->vm, rec, key, code);
    }
    if (rec->want == 1) {
        mx_jit_move_i(cc, rec->out, 0);
        mx_jit_unpin(cc);
    }
    return mx_jit_goto_code(cc, rec, code);
}

void mx_jit_switch(mx_jit_cc_t *cc, mx_x64_t *a, mx_run_pending_kind_t kind, uint8_t *slow) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    mx_jit_bit_t c_resumed = mx_jit_probe(&(mx_thread_t) { .is_c_resumed = true }, sizeof(mx_thread_t));
    uint32_t skip = 0;
    if (kind == MX_RUN_PENDING_KIND_RESUME) {
        skip = 1;
    }
    uint32_t n = op->n - skip;
    const mx_code_arg_t *arg = &op->args[skip];
    uint32_t frame = cc->frame;
    uint32_t above = frame + 6 + 2 * op->n + MX_RUN_SLACK;
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    int32_t key_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, key));
    int32_t code_at = (int32_t)(offsetof(mx_resume_t, cache) + offsetof(mx_resume_cache_t, code));
    uint64_t key;
    mx_kind_t arg_kind = MX_KIND_NIL;
    if (n == 1) {
        arg_kind = (mx_kind_t)(arg->tag >> 1);
        key = (UINT64_C(2) << 48) | MX_RUN_KEY_RESUMED | arg_kind;
    } else {
        key = (UINT64_C(1) << 48) | MX_RUN_KEY_RESUMED;
    }
    mx_x64_load(a, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_test8_mi(a, MX_X64_R12, (int32_t)layout->vm_hooked.off, layout->vm_hooked.mask);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    if (kind == MX_RUN_PENDING_KIND_YIELD) {
        mx_x64_cmp_mr(a, MX_X64_R12, (int32_t)offsetof(mx_t, main), MX_X64_RAX);
        mx_x64_jcc(a, MX_X64_CC_E, slow);
        mx_x64_load(a, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, token));
        mx_x64_cmp_mr(a, MX_X64_R12, (int32_t)offsetof(mx_t, token_cur), MX_X64_RCX);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_test8_mi(a, MX_X64_RAX, (int32_t)c_resumed.off, c_resumed.mask);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_cmp_mi(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, api), 0);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_load(a, MX_X64_RSI, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, resumer));
        mx_x64_test_rr(a, MX_X64_RSI, MX_X64_RSI);
        mx_x64_jcc(a, MX_X64_CC_E, slow);
    } else {
        if (skip == 1) {
            mx_x64_load(a, MX_X64_RSI, MX_X64_RBX, mx_jit_disp((uint32_t)op->args[0].value));
        } else {
            mx_x64_load(a, MX_X64_RSI, MX_X64_RBX, mx_jit_disp((uint32_t)op->fn.value));
            mx_x64_load(a, MX_X64_RSI, MX_X64_RSI, (int32_t)offsetof(mx_obj_cfn_t, values) + val_at);
        }
        mx_x64_cmp_mi(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, api), 0);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_cmp8_mi(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, status), MX_THREAD_SUSPENDED);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_load32(a, MX_X64_R11, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, nest));
        mx_x64_load32(a, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, protects));
        mx_x64_lea_x1(a, MX_X64_R11, MX_X64_R11, MX_X64_RDX, 1);
        mx_x64_cmp32_ri(a, MX_X64_R11, MX_RUN_C_DEPTH);
        mx_x64_jcc(a, MX_X64_CC_AE, slow);
    }
    mx_x64_load32(a, MX_X64_RDX, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, frame));
    mx_x64_cmp32_ri(a, MX_X64_RDX, (int32_t)MX_THREAD_NONE);
    mx_x64_jcc(a, MX_X64_CC_E, slow);
    mx_x64_load(a, MX_X64_RDI, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_lea_x(a, MX_X64_R8, MX_X64_RDI, MX_X64_RDX, 0);
    mx_x64_cmp32_mi(a, MX_X64_R8, 4, MX_LINK_C);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_load(a, MX_X64_R9, MX_X64_R8, (int32_t)sizeof(mx_val_t));
    mx_x64_test_rr(a, MX_X64_R9, MX_X64_R9);
    mx_x64_jcc(a, MX_X64_CC_E, slow);
    mx_x64_cmp8_mi(a, MX_X64_R9, (int32_t)offsetof(mx_resume_t, kind), MX_RESUME_VALUES);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_test8_mi(a, MX_X64_R9, (int32_t)layout->rec_cell_out.off, layout->rec_cell_out.mask);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    if (kind == MX_RUN_PENDING_KIND_YIELD) {
        mx_x64_load32(a, MX_X64_RDX, MX_X64_R9, (int32_t)offsetof(mx_resume_t, want));
        mx_x64_mov_ri(a, MX_X64_R11, 0);
        mx_x64_mov_ri(a, MX_X64_RCX, key);
        mx_x64_cmp8_mi(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, shape), MX_THREAD_SHAPE_WRAP);
        uint8_t *has_status = mx_jit_label(a, MX_X64_CC_NE);
        mx_x64_cmp32_ri(a, MX_X64_RDX, (int32_t)n);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        uint8_t *plain = mx_jit_label_jmp(a);
        mx_x64_patch(has_status, a->p);
        mx_x64_mov_ri(a, MX_X64_R11, 2);
        mx_x64_mov_ri(a, MX_X64_RCX, (UINT64_C(3) << 48) | MX_RUN_KEY_RESUMED | MX_KIND_BOOLEAN | ((uint64_t)arg_kind << 16));
        mx_x64_cmp32_ri(a, MX_X64_RDX, 2);
        uint8_t *both = mx_jit_label(a, MX_X64_CC_E);
        mx_x64_mov_ri(a, MX_X64_R11, 1);
        mx_x64_mov_ri(a, MX_X64_RCX, (UINT64_C(2) << 48) | MX_RUN_KEY_RESUMED | MX_KIND_BOOLEAN);
        mx_x64_cmp32_ri(a, MX_X64_RDX, 1);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_patch(both, a->p);
        mx_x64_patch(plain, a->p);
    } else {
        mx_x64_cmp32_mi(a, MX_X64_R9, (int32_t)offsetof(mx_resume_t, want), (int32_t)n);
        mx_x64_jcc(a, MX_X64_CC_NE, slow);
        mx_x64_mov_ri(a, MX_X64_RCX, key);
    }
    mx_x64_cmp_mr(a, MX_X64_R9, key_at, MX_X64_RCX);
    mx_x64_jcc(a, MX_X64_CC_NE, slow);
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RBX);
    mx_x64_alu_rm(a, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_shift_i(a, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
    mx_x64_lea32(a, MX_X64_RDX, MX_X64_RCX, (int32_t)above);
    mx_x64_cmp32_rm(a, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
    mx_x64_jcc(a, MX_X64_CC_A, slow);
    if (n == 0) {
        mx_x64_mov_ri(a, MX_X64_R10, 0);
    } else if ((arg->tag & 1) != 0) {
        mx_x64_mov_ri(a, MX_X64_R10, arg->value);
    } else {
        mx_x64_load(a, MX_X64_R10, MX_X64_RBX, mx_jit_disp((uint32_t)arg->value));
    }
    mx_x64_lea32(a, MX_X64_RDX, MX_X64_RCX, -2);
    mx_x64_store32(a, MX_X64_RBX, mx_jit_disp(frame), MX_X64_RDX);
    mx_x64_store32_i(a, MX_X64_RBX, mx_jit_disp(frame) + 4, MX_LINK_C);
    mx_x64_mov_ri(a, MX_X64_RDX, (uint64_t)(uintptr_t)op->rec);
    mx_x64_store(a, MX_X64_RBX, mx_jit_disp(frame + 1), MX_X64_RDX);
    mx_x64_store16_i(a, MX_X64_RBX, mx_jit_disp(frame + 2) + kind_at, (mx_kind_t)(op->fn.tag >> 1));
    if (kind == MX_RUN_PENDING_KIND_RESUME_WRAP) {
        mx_x64_load(a, MX_X64_RDX, MX_X64_RBX, mx_jit_disp((uint32_t)op->fn.value));
    } else {
        mx_x64_mov_ri(a, MX_X64_RDX, op->ffi);
    }
    mx_x64_store(a, MX_X64_RBX, mx_jit_disp(frame + 2) + val_at, MX_X64_RDX);
    mx_x64_lea32(a, MX_X64_RDX, MX_X64_RCX, (int32_t)frame);
    mx_x64_store32(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, frame), MX_X64_RDX);
    mx_x64_lea32(a, MX_X64_RDX, MX_X64_RDX, 4);
    mx_x64_store32(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, top), MX_X64_RDX);
    if (kind == MX_RUN_PENDING_KIND_YIELD) {
        mx_x64_mov_ri(a, MX_X64_RDX, MX_THREAD_SUSPENDED);
        mx_x64_store8(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, status), MX_X64_RDX);
        mx_x64_store_i32(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, resumer), 0);
    } else {
        mx_x64_mov_ri(a, MX_X64_RDX, MX_THREAD_NORMAL);
        mx_x64_store8(a, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, status), MX_X64_RDX);
        mx_x64_store32(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, nest), MX_X64_R11);
        mx_x64_store(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, resumer), MX_X64_RAX);
        mx_x64_alu8_mi(a, MX_X64_ALU_AND, MX_X64_RSI, (int32_t)c_resumed.off, (uint8_t)~c_resumed.mask);
        mx_x64_load(a, MX_X64_RDX, MX_X64_R12, (int32_t)offsetof(mx_t, token_cur));
        mx_x64_store(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, token), MX_X64_RDX);
        if (skip == 1) {
            mx_x64_mov_ri(a, MX_X64_RDX, MX_THREAD_SHAPE_STATUS);
        } else {
            mx_x64_mov_ri(a, MX_X64_RDX, MX_THREAD_SHAPE_WRAP);
        }
        mx_x64_store8(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, shape), MX_X64_RDX);
    }
    mx_x64_store(a, MX_X64_R12, (int32_t)offsetof(mx_t, thread), MX_X64_RSI);
    mx_x64_mov_ri(a, MX_X64_RDX, MX_THREAD_RUNNING);
    mx_x64_store8(a, MX_X64_RSI, (int32_t)offsetof(mx_thread_t, status), MX_X64_RDX);
    mx_x64_load32(a, MX_X64_RDX, MX_X64_R8, 0);
    mx_x64_lea_x(a, MX_X64_RBX, MX_X64_RDI, MX_X64_RDX, 2 * (int32_t)sizeof(mx_val_t));
    mx_x64_load(a, MX_X64_RAX, MX_X64_R9, code_at);
    if (kind == MX_RUN_PENDING_KIND_YIELD || n == 1) {
        mx_x64_movzx16(a, MX_X64_RCX, MX_X64_R9, (int32_t)offsetof(mx_resume_t, out));
    }
    if (kind == MX_RUN_PENDING_KIND_YIELD) {
        mx_x64_test_rr(a, MX_X64_R11, MX_X64_R11);
        uint8_t *plain = mx_jit_label(a, MX_X64_CC_E);
        mx_x64_lea_x(a, MX_X64_RCX, MX_X64_RBX, MX_X64_RCX, 0);
        mx_x64_store_i32(a, MX_X64_RCX, 0, 1);
        mx_x64_cmp32_ri(a, MX_X64_R11, 1);
        uint8_t *alone = mx_jit_label(a, MX_X64_CC_E);
        mx_x64_store(a, MX_X64_RCX, (int32_t)sizeof(mx_val_t), MX_X64_R10);
        mx_x64_patch(alone, a->p);
        mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
        mx_x64_patch(plain, a->p);
    }
    if (n == 1) {
        mx_x64_store_x(a, MX_X64_RBX, MX_X64_RCX, 0, MX_X64_R10);
    }
    mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
}

bool mx_jit_is_resume(const mx_jit_cc_t *cc, const mx_code_call_t *op) {
    mx_val_t bits = { .bits = op->ffi };
    bool is_direct = mx_ref_obj(bits.ref) == (void *)mx_ffi_coro_resume && !op->is_spread && op->n >= 1 && op->n <= 2;
    return is_direct && (op->args[0].tag & 1) == 0 && (mx_kind_t)(op->args[0].tag >> 1) == cc->vm->kinds.thread;
}

void mx_jit_pcall(mx_jit_cc_t *cc, uint8_t *helper) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    uint32_t n = op->n;
    if (n == 0 || n > 4 || (op->args[0].tag & 1) != 0 || (mx_kind_t)(op->args[0].tag >> 1) != MX_KIND_CLOSURE) {
        mx_x64_jmp(&cc->hot, helper);
    } else {
        mx_jit_bit_t is_vararg = mx_jit_probe(&(mx_ir_func_t) { .is_vararg = true }, sizeof(mx_ir_func_t));
        mx_x64_t *a = &cc->hot;
        uint32_t frame = cc->frame;
        uint32_t callee = frame + 8;
        int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
        int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
        uint64_t key = UINT64_C(1) << 48;
        for (uint32_t i = 1; i < n; i++) {
            key |= (uint64_t)(mx_kind_t)(op->args[i].tag >> 1) << (16 * (i - 1));
        }
        mx_jit_drop_all(cc);
        mx_x64_test8_mi(a, MX_X64_R12, (int32_t)layout->vm_hooked.off, layout->vm_hooked.mask);
        mx_x64_jcc(a, MX_X64_CC_NE, helper);
        mx_x64_load(a, MX_X64_RSI, MX_X64_RBX, mx_jit_disp((uint32_t)op->args[0].value));
        mx_x64_load(a, MX_X64_RDI, MX_X64_RSI, (int32_t)offsetof(mx_obj_closure_t, block));
        mx_x64_load(a, MX_X64_RDI, MX_X64_RDI, (int32_t)offsetof(mx_ir_block_t, func));
        mx_x64_cmp32_mi(a, MX_X64_RDI, (int32_t)offsetof(mx_ir_func_t, nparams), (int32_t)(n - 1));
        mx_x64_jcc(a, MX_X64_CC_NE, helper);
        mx_x64_test8_mi(a, MX_X64_RDI, (int32_t)is_vararg.off, is_vararg.mask);
        mx_x64_jcc(a, MX_X64_CC_NE, helper);
        mx_x64_mov_ri(a, MX_X64_RAX, key);
        mx_x64_cmp_mr(a, MX_X64_RDI, (int32_t)offsetof(mx_ir_func_t, entry1_key), MX_X64_RAX);
        mx_x64_jcc(a, MX_X64_CC_NE, helper);
        mx_x64_load(a, MX_X64_R8, MX_X64_RDI, (int32_t)offsetof(mx_ir_func_t, entry1));
        mx_x64_load(a, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_load32(a, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, nest));
        mx_x64_load32(a, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, protects));
        mx_x64_lea_x1(a, MX_X64_RDX, MX_X64_RDX, MX_X64_RCX, 0);
        mx_x64_cmp32_ri(a, MX_X64_RDX, MX_RUN_C_DEPTH);
        mx_x64_jcc(a, MX_X64_CC_AE, helper);
        mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RBX);
        mx_x64_alu_rm(a, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_shift_i(a, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
        mx_x64_load32(a, MX_X64_RDX, MX_X64_R8, (int32_t)offsetof(mx_version_t, frame));
        mx_x64_lea_x1(a, MX_X64_RDX, MX_X64_RDX, MX_X64_RCX, (int32_t)(callee + 2 + 2 * n + MX_RUN_SLACK));
        mx_x64_cmp32_rm(a, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
        mx_x64_jcc(a, MX_X64_CC_A, helper);
        mx_x64_alu32_mi8(a, MX_X64_ALU_ADD, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, protects), 1);
        mx_x64_lea32(a, MX_X64_RDX, MX_X64_RCX, -2);
        mx_x64_store32(a, MX_X64_RBX, mx_jit_disp(frame), MX_X64_RDX);
        mx_x64_store32_i(a, MX_X64_RBX, mx_jit_disp(frame) + 4, MX_LINK_C);
        mx_x64_mov_ri(a, MX_X64_RDX, (uint64_t)(uintptr_t)op->rec);
        mx_x64_store(a, MX_X64_RBX, mx_jit_disp(frame + 1), MX_X64_RDX);
        mx_x64_store(a, MX_X64_RBX, mx_jit_disp(frame + 7), MX_X64_RDX);
        mx_x64_store_i32(a, MX_X64_RBX, mx_jit_disp(frame + 2) + kind_at, MX_KIND_FFI);
        mx_x64_mov_ri(a, MX_X64_RDX, op->ffi);
        mx_x64_store(a, MX_X64_RBX, mx_jit_disp(frame + 2) + val_at, MX_X64_RDX);
        mx_x64_store_i32(a, MX_X64_RBX, mx_jit_disp(frame + 4) + kind_at, MX_KIND_NIL);
        mx_x64_store_i32(a, MX_X64_RBX, mx_jit_disp(frame + 4) + val_at, 0);
        mx_x64_lea32(a, MX_X64_RDX, MX_X64_RCX, (int32_t)frame);
        mx_x64_store32(a, MX_X64_RBX, mx_jit_disp(frame + 6), MX_X64_RDX);
        mx_x64_store32_i(a, MX_X64_RBX, mx_jit_disp(frame + 6) + 4, MX_LINK_PROTECT);
        mx_x64_store(a, MX_X64_RBX, mx_jit_disp(callee), MX_X64_RSI);
        for (uint32_t i = 1; i < n; i++) {
            mx_jit_store_arg(cc, MX_X64_RBX, mx_jit_disp(callee + i), &op->args[i], MX_X64_RDX);
        }
        mx_x64_lea(a, MX_X64_RBX, MX_X64_RBX, mx_jit_disp(callee));
        mx_x64_load(a, MX_X64_RAX, MX_X64_R8, (int32_t)offsetof(mx_version_t, code));
        mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
    }
}

uint32_t mx_jit_call_ffi(mx_jit_cc_t *cc) {
    uint32_t spread = mx_jit_append_spread(cc);
    if (spread != UINT32_MAX) {
        return spread;
    }
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_jit_layout_t *layout = &cc->vm->jit.layout;
    const mx_resume_t *rec = op->rec;
    uint32_t n = op->n;
    mx_kind_t fn_kind = (mx_kind_t)(op->fn.tag >> 1);
    bool is_lit = (op->fn.tag & 1) != 0;
    bool is_spread = op->is_spread;
    bool is_cfn = fn_kind == cc->vm->kinds.cfn && !is_lit;
    if (n > 32 || (fn_kind != MX_KIND_FFI && !is_cfn) || (!is_cfn && op->ffi == 0) || (is_lit && op->fn.value != op->ffi)) {
        mx_jit_call_frame(cc, MX_JIT_SLOT_FFI);
        return 0;
    } else {
        uint32_t total = n + (uint32_t)is_spread;
        uint32_t frame = cc->frame;
        uint32_t above = frame + 6 + 2 * total + MX_RUN_SLACK;
        int32_t objs = mx_jit_disp(frame + 4);
        int32_t pending_at = (int32_t)offsetof(mx_t, pending);
        int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
        int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
        int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
        int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
        mx_x64_reg_t fn;
        if (!is_lit) {
            fn = mx_jit_use_g(cc, (uint32_t)op->fn.value);
        } else {
            fn = MX_X64_RAX;
        }
        mx_jit_flush(cc);
        uint8_t *helper = mx_jit_frame_stub(cc, MX_JIT_SLOT_FFI);
        if (!is_lit && !is_cfn) {
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, op->ffi);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, fn, MX_X64_RAX);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, helper);
        }
        mx_val_t ffi_bits = { .bits = op->ffi };
        if (!is_cfn && mx_ref_obj(ffi_bits.ref) == (void *)mx_ffi_coro_yield && !is_spread && n <= 1) {
            mx_jit_switch(cc, &cc->hot, MX_RUN_PENDING_KIND_YIELD, mx_jit_frame_stub(cc, MX_JIT_SLOT_CORO));
            return 0;
        } else if (!is_cfn && mx_jit_is_resume(cc, op)) {
            mx_jit_switch(cc, &cc->hot, MX_RUN_PENDING_KIND_RESUME, mx_jit_frame_stub(cc, MX_JIT_SLOT_CORO));
            return 0;
        } else if (!is_cfn && mx_ref_obj(ffi_bits.ref) == (void *)mx_ffi_coro_yield) {
            mx_jit_frame_seq(cc, &cc->hot, MX_JIT_SLOT_CORO);
            return 0;
        } else if (!is_cfn && !is_spread && mx_ref_obj(ffi_bits.ref) == (void *)mx_prim_pcall) {
            mx_jit_pcall(cc, helper);
            return 0;
        }
        if (is_cfn) {
            mx_x64_load(&cc->hot, MX_X64_RAX, fn, (int32_t)offsetof(mx_obj_cfn_t, fn));
            mx_x64_mov_ri(&cc->hot, MX_X64_RCX, (uint64_t)(uintptr_t)mx_ffi_coro_wrap_call);
            mx_x64_alu_rr(&cc->hot, MX_X64_ALU_CMP, MX_X64_RAX, MX_X64_RCX);
            uint8_t *slow = mx_jit_frame_stub(cc, MX_JIT_SLOT_CORO);
            if (!is_spread && n <= 1) {
                mx_x64_jcc(&cc->hot, MX_X64_CC_E, cc->cold.p);
                mx_jit_switch(cc, &cc->cold, MX_RUN_PENDING_KIND_RESUME_WRAP, slow);
            } else {
                mx_x64_jcc(&cc->hot, MX_X64_CC_E, slow);
            }
        }
        mx_x64_test8_mi(&cc->hot, MX_X64_R12, (int32_t)layout->vm_hooked.off, layout->vm_hooked.mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, helper);
        if (is_spread) {
            mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 1);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, helper);
        }
        mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
        mx_x64_mov_rr(&cc->hot, MX_X64_RCX, MX_X64_RBX);
        mx_x64_alu_rm(&cc->hot, MX_X64_ALU_SUB, MX_X64_RCX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, MX_X64_RCX, 3);
        mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RCX, (int32_t)above);
        mx_x64_cmp32_rm(&cc->hot, MX_X64_RDX, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, bound));
        mx_x64_jcc(&cc->hot, MX_X64_CC_A, helper);
        for (uint32_t i = 0; i < n; i++) {
            const mx_code_arg_t *arg = &op->args[i];
            int32_t at = objs + (int32_t)(i * sizeof(mx_obj_t));
            mx_x64_store16_i(&cc->hot, MX_X64_RBX, at + kind_at, (uint16_t)(arg->tag >> 1));
            mx_jit_store_arg(cc, MX_X64_RBX, at + val_at, arg, MX_X64_RDX);
        }
        mx_x64_mov_rr(&cc->hot, MX_X64_R13, MX_X64_RCX);
        mx_x64_mov_rr(&cc->hot, MX_X64_R14, MX_X64_RAX);
        if (is_spread) {
            int32_t at = objs + (int32_t)(n * sizeof(mx_obj_t));
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
            mx_x64_movzx16(&cc->hot, MX_X64_RCX, MX_X64_RAX, kind_at);
            mx_x64_store(&cc->hot, MX_X64_RBX, at + kind_at, MX_X64_RCX);
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, val_at);
            mx_x64_store(&cc->hot, MX_X64_RBX, at + val_at, MX_X64_RAX);
        }
        mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_R13, -2);
        mx_x64_store32(&cc->hot, MX_X64_RBX, mx_jit_disp(frame), MX_X64_RDX);
        mx_x64_store32_i(&cc->hot, MX_X64_RBX, mx_jit_disp(frame) + 4, MX_LINK_C);
        mx_x64_mov_ri(&cc->hot, MX_X64_RDX, (uint64_t)(uintptr_t)rec);
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(frame + 1), MX_X64_RDX);
        mx_x64_store16_i(&cc->hot, MX_X64_RBX, mx_jit_disp(frame + 2) + kind_at, fn_kind);
        if (is_cfn) {
            mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_RBX, mx_jit_disp((uint32_t)op->fn.value));
        } else {
            mx_x64_mov_ri(&cc->hot, MX_X64_RDX, op->ffi);
        }
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_disp(frame + 2) + val_at, MX_X64_RDX);
        mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_R13, (int32_t)frame);
        mx_x64_store32(&cc->hot, MX_X64_R14, (int32_t)offsetof(mx_thread_t, frame), MX_X64_RDX);
        mx_x64_lea32(&cc->hot, MX_X64_RDX, MX_X64_RDX, (int32_t)(4 + 2 * total));
        mx_x64_store32(&cc->hot, MX_X64_R14, (int32_t)offsetof(mx_thread_t, top), MX_X64_RDX);
        mx_x64_load(&cc->hot, MX_X64_RDX, MX_X64_R12, vals_at);
        mx_x64_store_i32(&cc->hot, MX_X64_RDX, val_at, 0);
        mx_x64_store16_i(&cc->hot, MX_X64_RDX, kind_at, MX_KIND_NIL);
        mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 1);
        mx_x64_alu8_mi(&cc->hot, MX_X64_ALU_OR, MX_X64_R12, pending_at + (int32_t)layout->pending_ok.off, layout->pending_ok.mask);
        mx_x64_alu32_mi8(&cc->hot, MX_X64_ALU_ADD, MX_X64_R12, (int32_t)offsetof(mx_t, no_gc), 1);
        mx_x64_mov_rr(&cc->hot, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_ri(&cc->hot, MX_X64_RSI, total);
        mx_x64_lea(&cc->hot, MX_X64_RDX, MX_X64_RBX, objs);
        if (is_cfn) {
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_disp(frame + 2) + val_at);
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RAX, (int32_t)offsetof(mx_obj_cfn_t, fn));
        } else {
            mx_val_t bits = { .bits = op->ffi };
            mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)mx_ref_obj(bits.ref));
        }
        mx_x64_call_r(&cc->hot, MX_X64_RAX);
        mx_jit_drop_all(cc);
        cc->nseen = 0;
        mx_x64_alu32_mi8(&cc->hot, MX_X64_ALU_SUB, MX_X64_R12, (int32_t)offsetof(mx_t, no_gc), 1);
        mx_x64_alu8_mi(&cc->hot, MX_X64_ALU_AND, MX_X64_R12, pending_at + (int32_t)layout->pending_ok.off, (uint8_t)~layout->pending_ok.mask);
        mx_x64_load(&cc->hot, MX_X64_RBX, MX_X64_R14, (int32_t)offsetof(mx_thread_t, slots));
        mx_x64_lea_x(&cc->hot, MX_X64_RBX, MX_X64_RBX, MX_X64_R13, 0);
        uint8_t *after = mx_jit_frame_stub(cc, MX_JIT_SLOT_FFI_AFTER);
        mx_x64_test8_mi(&cc->hot, MX_X64_R12, pending_at + (int32_t)layout->pending_set.off, layout->pending_set.mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, after);
        mx_x64_test8_mi(&cc->hot, MX_X64_R12, (int32_t)layout->vm_hooked.off, layout->vm_hooked.mask);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, after);
        mx_x64_cmp16_mi(&cc->hot, MX_X64_RBX, objs + kind_at, MX_KIND_ERROR);
        mx_x64_jcc(&cc->hot, MX_X64_CC_E, after);
        return mx_jit_call_ffi_result(cc, rec, objs, after);
    }
}

void mx_jit_copy_objs(mx_x64_t *a) {
    mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_R13);
    uint8_t *loop = a->p;
    mx_x64_test_rr(a, MX_X64_RCX, MX_X64_RCX);
    uint8_t *done = mx_jit_label(a, MX_X64_CC_E);
    mx_x64_movzx16(a, MX_X64_R11, MX_X64_RDX, 0);
    mx_x64_store(a, MX_X64_R8, 0, MX_X64_R11);
    mx_x64_load(a, MX_X64_R11, MX_X64_RDX, 8);
    mx_x64_store(a, MX_X64_R8, 8, MX_X64_R11);
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_RDX, (int32_t)sizeof(mx_obj_t));
    mx_x64_alu_ri(a, MX_X64_ALU_ADD, MX_X64_R8, (int32_t)sizeof(mx_obj_t));
    mx_x64_alu_ri(a, MX_X64_ALU_SUB, MX_X64_RCX, 1);
    mx_x64_jmp(a, loop);
    mx_x64_patch(done, a->p);
}

void mx_jit_call_fast_rt(mx_jit_cc_t *cc) {
    mx_jit_flush(cc);
    mx_jit_call_rt(cc, &cc->hot, MX_JIT_SLOT_CALL_FAST, MX_HOP_CALL_FAST);
    mx_x64_test_rr(&cc->hot, MX_X64_RAX, MX_X64_RAX);
    mx_x64_jcc(&cc->hot, MX_X64_CC_E, mx_jit_frame_stub(cc, MX_JIT_SLOT_FFI));
    mx_x64_jmp_m(&cc->hot, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
}

uint32_t mx_jit_call_fast(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t n = op->n;
    mx_kind_t fn_kind = (mx_kind_t)(op->fn.tag >> 1);
    bool is_lit = (op->fn.tag & 1) != 0;
    bool is_spread = op->is_spread;
    uint32_t total = n + (uint32_t)is_spread;
    bool is_return = rec->kind == MX_RESUME_RETURN;
    uint32_t intrinsic = mx_jit_intrinsic(cc);
    if (intrinsic != UINT32_MAX) {
        return intrinsic;
    } else if (total > MX_RUN_SMALL || fn_kind != MX_KIND_FFI || op->fast == NULL || (rec->kind != MX_RESUME_VALUES && !is_return) || (rec->want > MX_JIT_WANT_MAX && rec->want != MX_IR_WANT_MULTI)) {
        mx_jit_call_fast_rt(cc);
        return 0;
    } else if (is_lit && op->fn.value != op->ffi) {
        mx_jit_stop(cc);
        return 0;
    } else {
        return mx_jit_call_fast_direct(cc);
    }
}

bool mx_jit_can_return_inline(const mx_jit_cc_t *cc) {
    if (cc->ninline == 0) {
        return false;
    } else {
        const mx_resume_t *outer = cc->stack[cc->ninline - 1].rec;
        uint64_t key = outer->cache.key;
        if (outer->cache.code == NULL || (key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) != MX_RUN_KEY_RESUMED) {
            return false;
        } else if (outer->kind == MX_RESUME_AT) {
            return mx_jit_key_len(key) == 0;
        } else {
            return outer->want == 1 && mx_jit_key_len(key) == 2;
        }
    }
}

uint32_t mx_jit_call_fast_direct(mx_jit_cc_t *cc) {
    const mx_code_call_t *op = (const void *)cc->ip;
    const mx_resume_t *rec = op->rec;
    uint32_t n = op->n;
    bool is_lit = (op->fn.tag & 1) != 0;
    bool is_spread = op->is_spread;
    uint32_t total = n + (uint32_t)is_spread;
    mx_jit_flush(cc);
    int32_t kind_at = (int32_t)offsetof(mx_obj_t, kind);
    int32_t val_at = (int32_t)offsetof(mx_obj_t, val);
    if (!is_lit) {
        mx_x64_mov_ri(&cc->hot, MX_X64_RAX, op->ffi);
        mx_x64_cmp_mr(&cc->hot, MX_X64_RBX, mx_jit_disp((uint32_t)op->fn.value), MX_X64_RAX);
        mx_x64_jcc(&cc->hot, MX_X64_CC_NE, mx_jit_frame_stub(cc, MX_JIT_SLOT_FFI));
    }
    int32_t vals_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, vals));
    int32_t len_at = (int32_t)(offsetof(mx_t, rets) + offsetof(mx_rets_t, len));
    int32_t spread_at = (int32_t)(n * sizeof(mx_obj_t));
    const mx_code_arg_t *a = &op->args[0];
    const mx_code_arg_t *b = &op->args[1];
    uint8_t *next_ok;
    if (op->fast == mx_ffi_base_next_fast && n == 2 && !is_spread && (a->tag & 1) == 0 && (mx_kind_t)(a->tag >> 1) == cc->vm->kinds.table) {
        mx_jit_load_arg(cc, MX_X64_RAX, a);
        mx_jit_load_arg(cc, MX_X64_RDX, b);
        mx_x64_mov_ri(&cc->hot, MX_X64_RCX, (uint64_t)(mx_kind_t)(b->tag >> 1));
        mx_jit_call_next(cc);
        mx_x64_cmp32_ri(&cc->hot, MX_X64_RAX, 1);
        uint8_t *normal = mx_jit_label(&cc->hot, MX_X64_CC_NE);
        mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 2);
        next_ok = mx_jit_label_jmp(&cc->hot);
        mx_x64_patch(normal, cc->hot.p);
    } else {
        next_ok = NULL;
    }
    for (uint32_t i = 0; i < n; i++) {
        const mx_code_arg_t *arg = &op->args[i];
        int32_t at = (int32_t)(i * sizeof(mx_obj_t));
        mx_x64_store16_i(&cc->hot, MX_X64_RSP, at + kind_at, (uint16_t)(arg->tag >> 1));
        mx_jit_store_arg(cc, MX_X64_RSP, at + val_at, arg, MX_X64_RAX);
    }
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
    if (is_spread) {
        mx_x64_load32(&cc->hot, MX_X64_R13, MX_X64_R12, len_at);
        mx_x64_cmp32_ri(&cc->hot, MX_X64_R13, (int32_t)(MX_RUN_SMALL - n));
        mx_x64_jcc(&cc->hot, MX_X64_CC_A, mx_jit_frame_stub(cc, MX_JIT_SLOT_FFI));
        mx_x64_mov_rr(&cc->hot, MX_X64_RDX, MX_X64_RAX);
        mx_x64_lea(&cc->hot, MX_X64_R8, MX_X64_RSP, spread_at);
        mx_jit_copy_objs(&cc->hot);
        mx_x64_lea32(&cc->hot, MX_X64_RSI, MX_X64_R13, (int32_t)n);
    } else {
        mx_x64_mov_ri(&cc->hot, MX_X64_RSI, total);
    }
    mx_x64_store_i32(&cc->hot, MX_X64_RAX, val_at, 0);
    mx_x64_store16_i(&cc->hot, MX_X64_RAX, kind_at, MX_KIND_NIL);
    mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 1);
    mx_x64_mov_rr(&cc->hot, MX_X64_RDI, MX_X64_R12);
    mx_x64_mov_rr(&cc->hot, MX_X64_RDX, MX_X64_RSP);
    mx_x64_mov_ri(&cc->hot, MX_X64_RAX, (uint64_t)(uintptr_t)op->fast);
    mx_x64_call_r(&cc->hot, MX_X64_RAX);
    mx_jit_drop_all(cc);
    cc->nseen = 0;
    mx_x64_test8_al(&cc->hot);
    uint8_t *ok = mx_jit_label(&cc->hot, MX_X64_CC_NE);
    if (is_spread) {
        mx_x64_lea(&cc->hot, MX_X64_RDX, MX_X64_RSP, spread_at);
        mx_x64_load(&cc->hot, MX_X64_R8, MX_X64_R12, vals_at);
        mx_jit_copy_objs(&cc->hot);
        mx_x64_store32(&cc->hot, MX_X64_R12, len_at, MX_X64_R13);
    } else {
        mx_x64_store32_i(&cc->hot, MX_X64_R12, len_at, 0);
    }
    mx_x64_jmp(&cc->hot, mx_jit_frame_stub(cc, MX_JIT_SLOT_FFI));
    mx_x64_patch(ok, cc->hot.p);
    if (next_ok != NULL) {
        mx_x64_patch(next_ok, cc->hot.p);
    }
    if (rec->kind == MX_RESUME_RETURN) {
        bool is_inline = mx_jit_can_return_inline(cc);
        mx_x64_t *a;
        if (is_inline) {
            a = &cc->cold;
        } else {
            a = &cc->hot;
        }
        uint8_t *real = a->p;
        mx_x64_mov_rr(a, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_rr(a, MX_X64_RSI, MX_X64_RBX);
        mx_x64_mov_ri(a, MX_X64_RDX, (uint64_t)(uintptr_t)rec);
        mx_x64_mov_rr(a, MX_X64_RCX, MX_X64_RSP);
        mx_x64_call_rip(a, &cc->vm->jit.slots[MX_JIT_SLOT_RETURN_VALS]);
        mx_x64_mov_rr(a, MX_X64_RBX, MX_X64_RDX);
        mx_x64_test_rr(a, MX_X64_RAX, MX_X64_RAX);
        uint8_t *leave = mx_jit_label(a, MX_X64_CC_E);
        mx_x64_jmp_m(a, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
        mx_x64_patch(leave, cc->cold.p);
        mx_x64_mov_ri(&cc->cold, MX_X64_RCX, (uint64_t)(uintptr_t)cc->rb);
        mx_x64_mov_ri(&cc->cold, MX_X64_R8, (uint64_t)(uintptr_t)cc->ip);
        mx_jit_stub_leave(&cc->cold);
        if (is_inline) {
            const mx_resume_t *outer = cc->stack[cc->ninline - 1].rec;
            mx_code_arg_t arg = { .tag = (uint16_t)((mx_kind_t)outer->cache.key << 1), .value = 0 };
            mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 1);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, real);
            mx_x64_cmp16_mi(&cc->hot, MX_X64_RSP, kind_at, (mx_kind_t)outer->cache.key);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, real);
            mx_x64_reg_t d = mx_jit_def_g(cc, 0);
            mx_x64_load(&cc->hot, d, MX_X64_RSP, val_at);
            return mx_jit_return_inline(cc, &arg);
        } else {
            return 0;
        }
    } else {
        uint8_t *helper = cc->cold.p;
        mx_x64_mov_rr(&cc->cold, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_rr(&cc->cold, MX_X64_RSI, MX_X64_RBX);
        mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(uintptr_t)rec);
        mx_x64_mov_rr(&cc->cold, MX_X64_RCX, MX_X64_RSP);
        mx_x64_call_rip(&cc->cold, &cc->vm->jit.slots[MX_JIT_SLOT_DELIVER]);
        mx_x64_jmp_m(&cc->cold, MX_X64_RAX, (int32_t)offsetof(mx_code_entry_t, entry));
        uint8_t *stub = mx_jit_ways_stub(cc, rec, MX_X64_RSP, 0, helper);
        uint64_t key = rec->cache.key;
        uint8_t *code = rec->cache.code;
        uint32_t want = rec->want;
        bool is_plain_out = !rec->has_cell_out && want <= MX_JIT_WANT_MAX;
        bool is_one = is_plain_out && want == 1 && code != NULL && (key >> 48) == 2 && (key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == 0;
        bool is_many = is_plain_out && want != 1 && code != NULL && mx_jit_key_len(key) == want + 1 && (key & (MX_RUN_KEY_HOOKED | MX_RUN_KEY_RESUMED)) == MX_RUN_KEY_RESUMED;
        if (want == MX_IR_WANT_MULTI && key == (1 | MX_RUN_KEY_RESUMED) && code != NULL) {
            mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 1);
            mx_x64_jcc(&cc->hot, MX_X64_CC_NE, stub);
            mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, vals_at);
            mx_x64_movzx16(&cc->hot, MX_X64_RCX, MX_X64_RSP, kind_at);
            mx_x64_store(&cc->hot, MX_X64_RAX, kind_at, MX_X64_RCX);
            mx_x64_load(&cc->hot, MX_X64_RCX, MX_X64_RSP, val_at);
            mx_x64_store(&cc->hot, MX_X64_RAX, val_at, MX_X64_RCX);
            return mx_jit_goto_code(cc, rec, code);
        } else if (is_one) {
            mx_code_edge_t *target = mx_jit_cell(cc, code);
            mx_x64_cmp32_mi(&cc->hot, MX_X64_R12, len_at, 0);
            mx_x64_jcc(&cc->hot, MX_X64_CC_E, stub);
            mx_jit_kind_ways(cc, rec, rec->out, (mx_kind_t)key, MX_X64_RSP, kind_at, val_at, stub, NULL, 0, true);
            return mx_jit_finish_get(cc, rec, rec->out, target, (mx_kind_t)key, MX_X64_RSP, val_at);
        } else if (is_many) {
            return mx_jit_many(cc, rec, key, code, MX_X64_RSP, 0, stub);
        } else {
            mx_x64_jmp(&cc->hot, stub);
            return 0;
        }
    }
}

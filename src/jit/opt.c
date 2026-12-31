
#include "opt.h"
#include "../version/lower.h"

bool mx_opt_can(const mx_t *vm, const mx_version_t *rb) {
    const mx_ir_func_t *func = rb->block->func;
    bool is_open = !rb->tier->is_opt && !rb->tier->is_opt_off && !rb->is_hooked && rb->start_at == 0;
    return is_open && vm->jit.mem != NULL && func->nregs + 8 <= MX_OPT_REGS && mx_jit_isa() == MX_JIT_ISA_AVX;
}

void mx_opt_free(mx_t *vm) {
    mx_opt_t *o = vm->jit.opt;
    if (o != NULL) {
        for (uint32_t b = 0; b < MX_OPT_BLOCKS; b++) {
            mx_mem_free(o->blocks[b].vals.ptr);
        }
        mx_mem_free(o->spare.ptr);
        mx_mem_free(o);
        vm->jit.opt = NULL;
    }
}

mx_opt_t *mx_opt_take_workspace(mx_t *vm) {
    if (vm->jit.opt == NULL) {
        vm->jit.opt = mx_mem_calloc(sizeof(mx_opt_t));
    }
    mx_opt_t *o = vm->jit.opt;
    memset(o, 0, offsetof(mx_opt_t, cc));
    memset(o->buckets, 0, sizeof(o->buckets));
    o->vals[0] = (mx_opt_val_t) {};
    o->frames[0] = (mx_opt_frame_t) {};
    o->nframes = 1;
    o->nvals = 1;
    o->nsnaps = 1;
    return o;
}

bool mx_opt_run(mx_opt_t *o) {
    uint64_t from = mx_opt_now();
    bool is_built = mx_opt_build(o);
    from = mx_opt_clock(o, MX_OPT_PHASE_BUILD, from);
    if (!is_built) {
        return false;
    }
    mx_opt_passes(o);
    from = mx_opt_clock(o, MX_OPT_PHASE_OPTIMIZE, from);
    if (o->is_bad) {
        return false;
    }
    mx_opt_schedule(o);
    from = mx_opt_clock(o, MX_OPT_PHASE_SCHEDULE, from);
    bool is_placed = mx_opt_alloc(o);
    from = mx_opt_clock(o, MX_OPT_PHASE_ALLOC, from);
    if (!is_placed) {
        return false;
    }
    mx_opt_emit(o);
    mx_opt_clock(o, MX_OPT_PHASE_EMIT, from);
    return !o->is_bad;
}

uint64_t mx_opt_clock(const mx_opt_t *o, mx_opt_phase_t phase, uint64_t from) {
    uint64_t now = mx_opt_now();
    o->vm->stats.opt_ns[phase] += now - from;
    return now;
}

void mx_opt_prepare(mx_t *vm, mx_version_t *rb, bool is_flat, bool is_merged) {
    mx_jit_t *jit = &vm->jit;
    mx_opt_t *o = mx_opt_take_workspace(vm);
    o->vm = vm;
    o->rb = rb;
    o->is_flat = is_flat;
    o->is_merged = is_merged;
    mx_version_tier_t *tier = mx_version_tier(rb);
    o->is_careful = tier->is_opt_careful;
    o->is_append = tier->is_opt_append;
    o->is_alt = tier->is_opt_alt;
    tier->has_opt_append = false;
    tier->has_opt_alt = false;
    tier->opt_appends = jit->appends;
    o->has_bmi = mx_jit_has_bmi();
    o->nslots = rb->block->func->nregs + 8;
    jit->refs.len = 0;
    o->cc = (mx_jit_cc_t) {
        .vm = vm,
        .rb = rb,
        .code = rb->code,
        .first = rb->code,
        .ip = rb->code,
        .entry = jit->hot,
        .hot = { .p = jit->hot, .refs = &jit->refs },
        .cold = { .p = jit->cold, .refs = &jit->refs },
        .isa = MX_JIT_ISA_AVX,
    };
}

void mx_opt_own(mx_opt_t *o, const mx_version_t *rb) {
    if (o->owner != rb) {
        o->owner = rb;
        o->nmetas = 0;
        memset(o->boxed, 0, sizeof(o->boxed));
        memset(o->mutated, 0, sizeof(o->mutated));
    }
}

bool mx_opt_attempt(mx_t *vm, mx_version_t *rb, const mx_val_t *base) {
    bool is_flat = false;
    bool is_merged = rb->tier->is_opt_merged;
    bool is_done = false;
    bool is_again = true;
    mx_opt_prepare(vm, rb, is_flat, is_merged);
    mx_opt_t *o = vm->jit.opt;
    o->base = base;
    mx_opt_own(o, rb);
    for (uint32_t i = 1; is_again; i++) {
        is_done = mx_opt_run(o);
        if (is_done || (o->nforks == 0 && (is_flat || (!o->has_objs && !o->has_learned)))) {
            is_again = false;
        } else {
            if (!o->has_learned && o->nforks != 0) {
                is_merged = true;
            } else {
                is_flat = !o->has_learned || i >= MX_OPT_ATTEMPTS;
                is_merged = is_merged || is_flat;
            }
            mx_mem_free(o->locs);
            mx_mem_free(o->class_of);
            mx_mem_free(o->live);
            mx_opt_prepare(vm, rb, is_flat, is_merged);
        }
    }
    return is_done;
}

bool mx_opt_compile(mx_t *vm, mx_version_t *rb, const mx_val_t *base) {
    mx_jit_t *jit = &vm->jit;
    if (!mx_opt_can(vm, rb) || !mx_jit_room(vm)) {
        return false;
    }
    uint8_t *hot = jit->hot;
    uint8_t *cold = jit->cold;
    bool is_done = mx_opt_attempt(vm, rb, base);
    mx_opt_t *o = jit->opt;
    uint64_t from = mx_opt_now();
    vm->stats.opt_compiles += 1;
    vm->stats.opt_fails += (uint32_t)!is_done;
    vm->stats.opt_nodes += o->nvals;
    vm->stats.opt_hops += o->nhops;
    if (is_done) {
        mx_version_tier_t *tier = mx_version_tier(rb);
        tier->has_opt_fork = o->nforks != 0;
        vm->stats.opt_bytes += (uint64_t)(o->cc.hot.p - hot) + (uint64_t)(o->cc.cold.p - cold);
        mx_jit_pin_refs(vm, rb->block->func->unit, hot, o->cc.hot.p, cold, o->cc.cold.p);
        jit->hot = o->cc.hot.p;
        jit->cold = o->cc.cold.p;
        mx_jit_chunk_own(vm, rb->block->func->unit);
        uint8_t *old = mx_code_entry(rb->code)->entry;
        mx_code_entry(rb->code)->entry = hot;
        if (old == tier->jit_code) {
            mx_jit_save_head(vm, rb);
        }
        if (old != jit->back) {
            mx_jit_redirect(vm, old, hot);
        }
        tier->is_opt = true;
        tier->misses = 0;
    }
    mx_mem_free(o->locs);
    mx_mem_free(o->class_of);
    mx_mem_free(o->live);
    vm->stats.opt_ns[MX_OPT_PHASE_EMIT] += mx_opt_now() - from;
    return is_done;
}

uint64_t mx_opt_now(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
}

mx_opt_pace_t mx_opt_rt_pace(mx_t *vm, mx_version_t *rb) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (tier->misses == 0) {
        vm->jit.miss_at = mx_opt_now();
    }
    tier->misses += 1;
    if (tier->misses < MX_OPT_MISSES || !tier->is_opt) {
        return MX_OPT_PACE_RARE;
    } else {
        uint64_t passed = mx_opt_now() - vm->jit.miss_at;
        tier->misses = 0;
        if (passed < MX_OPT_MISSES * MX_OPT_WASTE_NS) {
            return MX_OPT_PACE_WASTE;
        } else if (passed < MX_OPT_MISSES * MX_OPT_THRASH_NS) {
            return MX_OPT_PACE_THRASH;
        } else if (passed < MX_OPT_MISSES * MX_OPT_MISS_NS) {
            return MX_OPT_PACE_OFTEN;
        } else {
            return MX_OPT_PACE_RARE;
        }
    }
}

void mx_opt_rest(mx_version_t *rb) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (tier->opt_rounds == MX_OPT_ROUNDS) {
        tier->is_opt_off = true;
    } else {
        tier->opt_wait = (uint16_t)(MX_OPT_WAIT << (MX_OPT_WAIT_BITS * tier->opt_rounds));
        tier->opt_rounds += 1;
        tier->opt_tries = 0;
        tier->opt_entries = 0;
        tier->heat = 0;
        tier->is_opt_careful = false;
        if (tier->opt_fields != NULL) {
            tier->opt_fields->len = 0;
        }
    }
}

void mx_opt_retry(mx_t *vm, mx_version_t *rb, const mx_val_t *base, bool is_over) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    tier->is_opt = false;
    tier->is_wide = true;
    tier->opt_tries += 1;
    if (is_over || tier->opt_tries > MX_OPT_TRIES) {
        mx_opt_rest(rb);
        if (tier->is_opt_off) {
            mx_jit_recompile(vm, rb);
        } else {
            mx_jit_revert(vm, rb);
        }
    } else if (!mx_opt_compile(vm, rb, base)) {
        tier->is_opt_off = true;
        mx_jit_recompile(vm, rb);
    }
}

void mx_opt_widen(mx_t *vm, mx_version_t *rb) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    tier->is_opt = false;
    tier->opt_tries += 1;
    if (!mx_opt_compile(vm, rb, NULL)) {
        tier->is_opt = true;
        tier->opt_tries = MX_OPT_TRIES;
    }
}

bool mx_opt_starts_append(mx_t *vm, mx_version_t *rb, const mx_val_t *base) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (!tier->has_opt_append && !tier->has_opt_alt) {
        return false;
    } else {
        tier->is_opt_append = tier->is_opt_append || tier->has_opt_append;
        tier->is_opt_alt = tier->is_opt_alt || tier->has_opt_alt;
        tier->opt_entries = 0;
        mx_opt_retry(vm, rb, base, false);
        return true;
    }
}

void mx_opt_settle(mx_t *vm, mx_version_t *rb, const mx_val_t *base) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (tier->opt_appends != vm->jit.appends) {
        tier->opt_appends = vm->jit.appends;
    } else if (tier->opt_flips < MX_OPT_FLIPS) {
        tier->opt_flips += 1;
        tier->opt_tries = 0;
        tier->is_opt_append = false;
        tier->is_opt_careful = false;
        mx_opt_retry(vm, rb, base, false);
    }
}

bool mx_opt_rt_grow(mx_t *vm, mx_obj_table_t *tbl) {
    if (!mx_mem_fits((size_t)tbl->array_cap * 2 * mx_table_width(tbl->akind))) {
        return false;
    } else {
        mx_table_array_extend(vm, tbl, tbl->akind);
        return true;
    }
}

void mx_opt_rt_far(mx_t *vm, const mx_opt_far_t *far) {
    mx_x64_t a = { .p = far->site };
    mx_x64_load(&a, far->d, far->t, far->at);
    mx_x64_blank(a.p, (size_t)(far->end - a.p));
    vm->jit.far = MX_OPT_FAR;
}

mx_opt_site_t mx_opt_site_of(mx_t *vm, mx_version_t *rb, mx_hop_t hop, const uint8_t *ip) {
    const mx_resume_t *rec = mx_opt_get_rec(hop, ip);
    size_t desc_late = offsetof(mx_code_void_t, late);
    if (hop == MX_HOP_TABLE_SET) {
        rec = mx_lower_late_rec(vm, rb, ip + offsetof(mx_code_table_set_t, desc) + desc_late);
    } else if (hop == MX_HOP_TABLE_SET_SK) {
        rec = mx_lower_late_rec(vm, rb, ip + offsetof(mx_code_table_set_sk_t, desc) + desc_late);
    } else if (hop == MX_HOP_TABLE_SET_IR) {
        rec = mx_lower_late_rec(vm, rb, ip + offsetof(mx_code_table_set_ir_t, desc) + desc_late);
    } else if (hop == MX_HOP_TABLE_SET_IK) {
        rec = mx_lower_late_rec(vm, rb, ip + offsetof(mx_code_table_set_ik_t, desc) + desc_late);
    } else if (hop == MX_HOP_CALL_FAST) {
        rec = ((const mx_code_call_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_CALL_LUA) {
        rec = ((const mx_code_call_lua_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_UPVAL_GET) {
        rec = ((const mx_code_upval_get_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_METHOD_GET_SK) {
        rec = ((const mx_code_method_get_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_LEN_TABLE) {
        rec = mx_lower_late_rec(vm, rb, ip + offsetof(mx_code_rr_rec_t, late));
    } else if (hop == MX_HOP_META_OP) {
        rec = ((const mx_code_meta_op_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_META_CMP) {
        rec = ((const mx_code_meta_cmp_t *)(const void *)ip)->rec;
    }
    if (rec != NULL) {
        bool has_nil = mx_opt_get_rec(hop, ip) != NULL && mx_run_cache_find(&rec->cache, UINT64_C(2) << 48) != NULL;
        return (mx_opt_site_t) { .block = rec->site, .kinds = rec->kinds, .nkinds = rec->nkinds, .at = rec->site_at, .has_nil = has_nil, .is_ok = true };
    } else {
        return (mx_opt_site_t) {};
    }
}

uint8_t *mx_opt_out_code(mx_t *vm, const mx_version_t *rb, const mx_opt_out_t *out, const mx_opt_site_t *site) {
    if (out->is_hoisted) {
        return out->rb->code;
    } else {
        const mx_version_t *to = mx_version_site(vm, site->block, site->kinds, site->nkinds, site->at);
        if (to == rb) {
            to = mx_version_twin(vm, rb);
        }
        return to->code;
    }
}

uint8_t *mx_opt_rt_miss(mx_t *vm, mx_version_t *rb, mx_opt_out_t *out) {
    mx_opt_pace_t pace = mx_opt_rt_pace(vm, rb);
    if (out->code != NULL && pace == MX_OPT_PACE_WASTE) {
        vm->jit.miss_note = NULL;
        mx_opt_retry(vm, rb, NULL, true);
    } else if (out->code != NULL) {
        vm->jit.miss_note = NULL;
    } else if (!mx_opt_rt_learn(vm, rb, NULL, pace != MX_OPT_PACE_RARE) && pace != MX_OPT_PACE_RARE && !mx_opt_starts_append(vm, rb, NULL)) {
        const uint8_t *ip = out->rb->code + out->ip;
        mx_hop_t hop = mx_jit_hop_of(vm, (uintptr_t)mx_code_hop(ip));
        mx_opt_site_t site = mx_opt_site_of(vm, out->rb, hop, ip);
        bool is_exit = !(out->is_hoisted && out->rb == rb) && (out->is_hoisted || site.is_ok);
        mx_version_tier_t *tier = mx_version_tier(rb);
        if (tier->has_opt_fork && (out->is_hoisted || hop == MX_HOP_TABLE_GET_SK)) {
            tier->is_opt_merged = true;
            mx_opt_retry(vm, rb, NULL, false);
        } else if (!tier->is_opt_careful && (out->is_hoisted || site.has_nil || !is_exit)) {
            tier->is_opt_careful = true;
            mx_opt_retry(vm, rb, NULL, false);
        } else if (is_exit) {
            out->code = mx_opt_out_code(vm, rb, out, &site);
        } else {
            mx_opt_retry(vm, rb, NULL, true);
        }
    }
    return out->code;
}

void mx_opt_rt_entry(mx_t *vm, mx_version_t *rb, const mx_val_t *base) {
    if (!mx_opt_rt_learn(vm, rb, base, true)) {
        mx_version_tier_t *tier = mx_version_tier(rb);
        tier->opt_entries += 1;
        if (tier->opt_entries >= MX_OPT_ENTRIES && tier->is_opt && !mx_opt_starts_append(vm, rb, base)) {
            uint64_t mixed = mx_opt_rt_mixed(vm, rb, base);
            bool is_last = mixed == tier->opt_mixed && tier->is_opt_careful;
            tier->opt_entries = 0;
            if (mixed == tier->opt_mixed) {
                tier->is_opt_careful = true;
            }
            tier->opt_mixed = mixed;
            mx_opt_retry(vm, rb, base, is_last);
        }
    }
}

uint8_t *mx_opt_rt_side(mx_t *vm, mx_code_edge_t *edge, mx_version_t *from, mx_version_t *rb) {
    if (edge->code == NULL) {
        edge->code = mx_version_edge(vm, from->out, from->nout, edge->block)->code;
    }
    mx_opt_pace_t pace = mx_opt_rt_pace(vm, rb);
    if (pace >= MX_OPT_PACE_THRASH) {
        mx_opt_retry(vm, rb, NULL, false);
    } else if (pace == MX_OPT_PACE_OFTEN && rb->tier->opt_tries < MX_OPT_TRIES) {
        mx_opt_widen(vm, rb);
    }
    return edge->code;
}

bool mx_opt_rt_learn(mx_t *vm, mx_version_t *rb, const mx_val_t *base, bool is_often) {
    const mx_opt_note_t *note = vm->jit.miss_note;
    uint64_t ref = vm->jit.miss_ref;
    mx_obj_table_t *tbl = (mx_obj_table_t *)(uintptr_t)ref;
    vm->jit.miss_note = NULL;
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (note == NULL || !tier->is_opt || !is_often || tier->opt_learns == MX_OPT_LEARNS) {
        return false;
    } else if (note->op == MX_OPT_OP_GAKIND && mx_table_is_mixed(tbl) && mx_table_compact(vm, tbl)) {
        tier->opt_learns += 1;
        return true;
    } else if (!mx_opt_note_learn(vm, rb, note, ref)) {
        return false;
    } else {
        tier->opt_learns += 1;
        tier->is_opt = false;
        bool is_done = mx_opt_compile(vm, rb, base);
        tier->is_opt = true;
        return is_done;
    }
}

bool mx_opt_note_learn(mx_t *vm, mx_version_t *rb, const mx_opt_note_t *note, uint64_t ref) {
    mx_hop_t hop = mx_jit_hop_of(vm, (uintptr_t)mx_code_hop(note->ip));
    const mx_obj_table_t *tbl = (const mx_obj_table_t *)(uintptr_t)ref;
    mx_kind_t kind;
    bool is_known;
    if (note->op == MX_OPT_OP_GAKIND && mx_table_is_mixed(tbl)) {
        *mx_opt_array_at(note->ip, hop) = MX_CODE_ARRAY_MIXED;
        return true;
    } else if (note->op == MX_OPT_OP_GAKIND && mx_table_is_holed(tbl) && *mx_opt_array_at(note->ip, hop) == MX_CODE_ARRAY_TYPED) {
        *mx_opt_array_at(note->ip, hop) = MX_CODE_ARRAY_HOLED;
        return true;
    } else if (note->op == MX_OPT_OP_GAKIND && !mx_table_is_holed(tbl) && *mx_opt_array_at(note->ip, hop) == MX_CODE_ARRAY_HOLED) {
        *mx_opt_array_at(note->ip, hop) = MX_CODE_ARRAY_TYPED;
        return true;
    } else if (note->op == MX_OPT_OP_GAKIND) {
        kind = tbl->akind & (mx_kind_t)~MX_TABLE_HOLED;
        is_known = kind != MX_KIND_NIL && mx_opt_get_rec(hop, note->ip) != NULL;
    } else {
        kind = mx_opt_note_kind(note, note, ref);
        is_known = kind != note->kind;
    }
    bool is_new = is_known && mx_opt_field_note(rb, note, kind);
    for (const mx_opt_note_t *at = note->next; is_new && note->group != 0 && at != note; at = at->next) {
        if (at->group == note->group && at->op == note->op && at->disp >= 0 && at->disp <= note->limit) {
            kind = mx_opt_note_kind(note, at, ref);
            if (kind != at->kind) {
                mx_opt_field_note(rb, at, kind);
            }
        }
    }
    return is_new;
}

mx_kind_t mx_opt_note_kind(const mx_opt_note_t *note, const mx_opt_note_t *at, uint64_t ref) {
    mx_kind_t kind;
    if (at->op == MX_OPT_OP_GELEM) {
        kind = *(const mx_kind_t *)((uintptr_t)ref + (uintptr_t)(intptr_t)(at->disp - note->disp));
    } else {
        const mx_table_entry_t *e = &((const mx_table_entry_t *)(uintptr_t)ref)[at->slot];
        if (e->key_kind == MX_KIND_STRING && e->key.bits == at->key) {
            kind = e->val_kind;
        } else {
            kind = at->kind;
        }
    }
    if (kind == MX_KIND_NIL && at->op == MX_OPT_OP_GELEM) {
        return at->kind;
    } else {
        return kind;
    }
}

uint64_t mx_opt_rt_mixed(mx_t *vm, const mx_version_t *rb, const mx_val_t *base) {
    uint64_t mixed = 0;
    for (uint32_t r = 0; r < rb->nkinds && r < 64; r++) {
        if (rb->kinds[r] == vm->kinds.table && !mx_table_compact(vm, mx_ref_obj(base[r].ref))) {
            mixed |= UINT64_C(1) << r;
        }
    }
    return mixed;
}

void mx_opt_rt_heat(mx_t *vm, mx_version_t *rb, mx_version_t *first, const mx_val_t *base, uint8_t *site, size_t len) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    vm->jit.heat = vm->jit.threshold * MX_OPT_HEAT + 1;
    if (tier->is_opt && tier->is_opt_append) {
        mx_opt_settle(vm, rb, base);
    } else if (tier->opt_wait != 0) {
        tier->opt_wait -= 1;
    } else if (!tier->is_opt && !tier->is_opt_off) {
        tier->heat += 1;
        if (tier->heat >= MX_OPT_SAMPLES) {
            tier->opt_mixed = mx_opt_rt_mixed(vm, rb, base);
            if (vm->jit.opt != NULL) {
                vm->jit.opt->owner = NULL;
            }
            tier->is_opt_off = !mx_opt_compile(vm, rb, base);
        }
    }
    if (tier->is_opt_off && first->tier->is_lean) {
        mx_jit_widen(vm, first);
    } else if (tier->is_opt_off) {
        mx_x64_blank(site, len);
    } else if (first != rb && !first->tier->is_opt && tier->is_opt) {
        mx_jit_recompile(vm, first);
    }
}

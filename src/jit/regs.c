
#include "cc.h"

const mx_x64_reg_t mx_jit_gprs[MX_JIT_NGPR] = {
    MX_X64_R13,
    MX_X64_R14,
    MX_X64_R15,
    MX_X64_RBP,
    MX_X64_RSI,
    MX_X64_RDI,
    MX_X64_R8,
    MX_X64_R9,
    MX_X64_R10,
    MX_X64_R11,
};

uint32_t mx_jit_save_used(const mx_jit_cc_t *cc, mx_x64_t *a, const mx_x64_reg_t *regs, uint32_t n) {
    uint32_t pushed = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (cc->g[regs[i]].is_used) {
            mx_x64_push(a, regs[i]);
            pushed += 1;
        }
    }
    return pushed;
}

void mx_jit_restore_used(const mx_jit_cc_t *cc, mx_x64_t *a, const mx_x64_reg_t *regs, uint32_t n) {
    for (uint32_t i = n; i > 0; i--) {
        if (cc->g[regs[i - 1]].is_used) {
            mx_x64_pop(a, regs[i - 1]);
        }
    }
}

int32_t mx_jit_disp(uint32_t reg) {
    return (int32_t)(reg * sizeof(mx_val_t));
}

int32_t mx_jit_home_disp(const mx_jit_cc_t *cc, uint32_t abs) {
    return ((int32_t)abs - (int32_t)cc->off) * (int32_t)sizeof(mx_val_t);
}

bool mx_jit_is_caller_saved(mx_x64_reg_t r) {
    return r != MX_X64_R13 && r != MX_X64_R14 && r != MX_X64_R15 && r != MX_X64_RBP;
}

uint8_t mx_jit_find(const mx_jit_cache_t *bank, uint32_t n, uint32_t reg) {
    for (uint32_t i = 0; i < n; i++) {
        if (bank[i].is_used && (bank[i].reg == reg || (bank[i].lend != MX_JIT_LEND_NONE && bank[i].lent == reg))) {
            return (uint8_t)i;
        }
    }
    return MX_JIT_NONE;
}

void mx_jit_store_lent(const mx_jit_cc_t *cc, mx_x64_t *a, uint8_t g) {
    if (cc->g[g].lend == MX_JIT_LEND_DIRTY) {
        mx_x64_store(a, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[g].lent), (mx_x64_reg_t)g);
    }
}

bool mx_jit_lend_arg(mx_jit_cc_t *cc, uint32_t out, const mx_code_arg_t *arg) {
    uint8_t g;
    if ((arg->tag & 1) == 0) {
        g = mx_jit_find_g(cc, (uint32_t)arg->value);
    } else {
        g = MX_JIT_NONE;
    }
    if (g == MX_JIT_NONE || cc->g[g].lend != MX_JIT_LEND_NONE) {
        return false;
    } else {
        mx_jit_drop(cc, out);
        mx_jit_cache_t *c = &cc->g[g];
        if (c->is_dirty) {
            c->lend = MX_JIT_LEND_DIRTY;
        } else {
            c->lend = MX_JIT_LEND_CLEAN;
        }
        c->lent = c->reg;
        c->reg = cc->off + out;
        c->is_dirty = true;
        c->is_pinned = true;
        cc->age += 1;
        c->age = cc->age;
        return true;
    }
}

void mx_jit_settle_g(mx_jit_cc_t *cc, mx_x64_reg_t g) {
    mx_jit_cache_t *c = &cc->g[g];
    if (c->lend != MX_JIT_LEND_NONE) {
        c->is_pinned = true;
        mx_x64_reg_t q = mx_jit_alloc_g(cc);
        mx_x64_mov_rr(&cc->hot, q, g);
        cc->g[q] = (mx_jit_cache_t) {
            .bits = c->bits,
            .reg = c->lent,
            .age = c->age,
            .limit = c->limit,
            .kind = c->kind,
            .range = c->range,
            .is_used = true,
            .is_dirty = c->lend == MX_JIT_LEND_DIRTY,
            .is_const = c->is_const,
        };
        c->lend = MX_JIT_LEND_NONE;
    }
}

void mx_jit_settle(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used) {
            mx_jit_settle_g(cc, (mx_x64_reg_t)i);
        }
    }
    mx_jit_unpin(cc);
}

void mx_jit_unlend(mx_jit_cc_t *cc, uint32_t from) {
    for (uint32_t i = 0; i < 16; i++) {
        mx_jit_cache_t *c = &cc->g[i];
        bool is_lending = c->is_used && c->lend != MX_JIT_LEND_NONE;
        if (is_lending && c->lent >= from) {
            c->lend = MX_JIT_LEND_NONE;
        } else if (is_lending && (c->reg & MX_JIT_FACT) == 0 && c->reg >= from) {
            c->reg = c->lent;
            c->is_dirty = c->lend == MX_JIT_LEND_DIRTY;
            c->lend = MX_JIT_LEND_NONE;
        }
    }
}

bool mx_jit_lend_keeps(const mx_jit_cc_t *cc, mx_hop_t hop) {
    mx_jit_pure_t pure;
    return ((hop == MX_HOP_RETURN0 || hop == MX_HOP_RETURN1) && cc->ninline != 0) || hop == MX_HOP_CALL_LUA || hop == MX_HOP_UPVAL_GUARD || hop == MX_HOP_TABLE_GET_SK || hop == MX_HOP_TABLE_GET || hop == MX_HOP_TABLE_SET_SK || mx_jit_pure(cc, hop, &pure);
}

uint8_t mx_jit_find_g(const mx_jit_cc_t *cc, uint32_t reg) {
    return mx_jit_find(cc->g, 16, cc->off + reg);
}

uint8_t mx_jit_find_x(const mx_jit_cc_t *cc, uint32_t reg) {
    return mx_jit_find(cc->x, MX_JIT_NXMM, cc->off + reg);
}

bool mx_jit_is_cached(const mx_jit_cc_t *cc, uint32_t reg) {
    return mx_jit_find_g(cc, reg) != MX_JIT_NONE || mx_jit_find_x(cc, reg) != MX_JIT_NONE;
}

void mx_jit_set(mx_jit_cc_t *cc, mx_jit_cache_t *c, uint32_t reg, bool is_dirty) {
    cc->age += 1;
    *c = (mx_jit_cache_t) {
        .reg = reg,
        .age = cc->age,
        .is_used = true,
        .is_dirty = is_dirty,
        .is_pinned = true,
    };
}

bool mx_jit_evicts_before(const mx_jit_cache_t *a, const mx_jit_cache_t *b) {
    bool a_fact = (a->reg & MX_JIT_FACT) != 0;
    bool b_fact = (b->reg & MX_JIT_FACT) != 0;
    if (a_fact != b_fact) {
        return b_fact;
    } else if (a->is_dirty != b->is_dirty) {
        return b->is_dirty;
    } else {
        return a->age < b->age;
    }
}

mx_x64_reg_t mx_jit_alloc_g(mx_jit_cc_t *cc) {
    uint8_t oldest = MX_JIT_NONE;
    for (uint32_t i = 0; i < MX_JIT_NGPR; i++) {
        mx_x64_reg_t r = mx_jit_gprs[i];
        const mx_jit_cache_t *c = &cc->g[r];
        if (!c->is_pinned && !c->is_used) {
            return r;
        } else if (!c->is_pinned && (oldest == MX_JIT_NONE || mx_jit_evicts_before(c, &cc->g[oldest]))) {
            oldest = r;
        }
    }
    mx_jit_cache_t *c = &cc->g[oldest];
    if (c->is_dirty) {
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), oldest);
    }
    mx_jit_store_lent(cc, &cc->hot, oldest);
    *c = (mx_jit_cache_t) {};
    return oldest;
}

uint32_t mx_jit_alloc_x(mx_jit_cc_t *cc) {
    uint8_t oldest = MX_JIT_NONE;
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        const mx_jit_cache_t *c = &cc->x[i];
        if (!c->is_pinned && !c->is_used) {
            return i;
        } else if (!c->is_pinned && (oldest == MX_JIT_NONE || c->age < cc->x[oldest].age)) {
            oldest = (uint8_t)i;
        }
    }
    mx_jit_cache_t *c = &cc->x[oldest];
    if (c->is_dirty) {
        mx_x64_movsd_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), oldest);
    }
    *c = (mx_jit_cache_t) {};
    return oldest;
}

void mx_jit_drop(mx_jit_cc_t *cc, uint32_t reg) {
    if (cc->fresh == cc->off + reg) {
        cc->fresh = UINT32_MAX;
    }
    mx_jit_defer_drop(cc, cc->off + reg);
    if (cc->snug.abs == cc->off + reg) {
        cc->snug.abs = UINT32_MAX;
    }
    if (cc->upalias == cc->off + reg) {
        cc->upalias = UINT32_MAX;
    }
    mx_jit_mul_redef(cc, cc->off + reg);
    for (uint32_t i = 0; i < 16; i++) {
        mx_jit_cache_t *c = &cc->g[i];
        if (c->range != MX_JIT_RANGE_NONE && c->limit == cc->off + reg) {
            c->range = MX_JIT_RANGE_NONE;
        }
        if (c->is_used && c->lend != MX_JIT_LEND_NONE && c->lent == cc->off + reg) {
            c->lend = MX_JIT_LEND_NONE;
        } else if (c->is_used && c->lend != MX_JIT_LEND_NONE && c->reg == cc->off + reg) {
            c->reg = c->lent;
            c->is_dirty = c->lend == MX_JIT_LEND_DIRTY;
            c->lend = MX_JIT_LEND_NONE;
        } else if (c->is_used && c->reg == cc->off + reg) {
            c->is_used = false;
            c->is_dirty = false;
        } else if (c->is_used && mx_jit_fact_needs(c, cc->off + reg)) {
            *c = (mx_jit_cache_t) {};
        }
    }
    uint8_t x = mx_jit_find_x(cc, reg);
    if (x != MX_JIT_NONE) {
        cc->x[x].is_used = false;
        cc->x[x].is_dirty = false;
    }
}

void mx_jit_drop_all(mx_jit_cc_t *cc) {
    cc->upalias = UINT32_MAX;
    for (uint32_t i = 0; i < 16; i++) {
        cc->g[i] = (mx_jit_cache_t) {};
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        cc->x[i] = (mx_jit_cache_t) {};
    }
}

void mx_jit_drop_caller_saved(mx_jit_cc_t *cc) {
    mx_jit_drop_facts(cc);
    for (uint32_t i = 0; i < 16; i++) {
        if (mx_jit_is_caller_saved((mx_x64_reg_t)i)) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        cc->x[i] = (mx_jit_cache_t) {};
    }
}

void mx_jit_unpin(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        cc->g[i].is_pinned = false;
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        cc->x[i].is_pinned = false;
    }
}

mx_x64_reg_t mx_jit_use_g(mx_jit_cc_t *cc, uint32_t reg) {
    uint8_t found = mx_jit_find_g(cc, reg);
    if (found != MX_JIT_NONE) {
        cc->age += 1;
        cc->g[found].age = cc->age;
        cc->g[found].is_pinned = true;
        return found;
    } else {
        uint8_t x = mx_jit_find_x(cc, reg);
        mx_x64_reg_t r = mx_jit_alloc_g(cc);
        if (x != MX_JIT_NONE) {
            mx_x64_movq_rx(&cc->hot, r, x);
            mx_jit_set(cc, &cc->g[r], cc->off + reg, cc->x[x].is_dirty);
            cc->x[x].is_used = false;
            cc->x[x].is_dirty = false;
        } else {
            mx_x64_load(&cc->hot, r, MX_X64_RBX, mx_jit_disp(reg));
            mx_jit_set(cc, &cc->g[r], cc->off + reg, false);
        }
        return r;
    }
}

uint32_t mx_jit_use_x(mx_jit_cc_t *cc, uint32_t reg) {
    uint8_t found = mx_jit_find_x(cc, reg);
    if (found != MX_JIT_NONE) {
        cc->age += 1;
        cc->x[found].age = cc->age;
        cc->x[found].is_pinned = true;
        return found;
    } else {
        uint8_t g = mx_jit_find_g(cc, reg);
        uint32_t x = mx_jit_alloc_x(cc);
        if (g != MX_JIT_NONE) {
            mx_x64_movq_xr(&cc->hot, x, g);
            if (cc->g[g].lend != MX_JIT_LEND_NONE && cc->g[g].lent == cc->off + reg) {
                mx_jit_set(cc, &cc->x[x], cc->off + reg, cc->g[g].lend == MX_JIT_LEND_DIRTY);
                cc->g[g].lend = MX_JIT_LEND_NONE;
            } else if (cc->g[g].lend != MX_JIT_LEND_NONE) {
                mx_jit_set(cc, &cc->x[x], cc->off + reg, cc->g[g].is_dirty);
                cc->g[g].reg = cc->g[g].lent;
                cc->g[g].is_dirty = cc->g[g].lend == MX_JIT_LEND_DIRTY;
                cc->g[g].lend = MX_JIT_LEND_NONE;
            } else {
                mx_jit_set(cc, &cc->x[x], cc->off + reg, cc->g[g].is_dirty);
                cc->g[g].is_used = false;
                cc->g[g].is_dirty = false;
            }
        } else {
            mx_x64_movsd_load(&cc->hot, x, MX_X64_RBX, mx_jit_disp(reg));
            mx_jit_set(cc, &cc->x[x], cc->off + reg, false);
        }
        return x;
    }
}

mx_x64_reg_t mx_jit_def_g(mx_jit_cc_t *cc, uint32_t reg) {
    mx_jit_drop(cc, reg);
    mx_x64_reg_t r = mx_jit_alloc_g(cc);
    mx_jit_set(cc, &cc->g[r], cc->off + reg, true);
    return r;
}

uint32_t mx_jit_def_x(mx_jit_cc_t *cc, uint32_t reg) {
    mx_jit_drop(cc, reg);
    uint32_t x = mx_jit_alloc_x(cc);
    mx_jit_set(cc, &cc->x[x], cc->off + reg, true);
    return x;
}

void mx_jit_spill(const mx_jit_cc_t *cc, mx_x64_t *a) {
    mx_jit_spill_regs(cc, a);
    mx_jit_defer_leave(cc, a);
}

void mx_jit_spill_regs(const mx_jit_cc_t *cc, mx_x64_t *a) {
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && cc->g[i].is_dirty) {
            mx_x64_store(a, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[i].reg), (mx_x64_reg_t)i);
        }
        if (cc->g[i].is_used) {
            mx_jit_store_lent(cc, a, (uint8_t)i);
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && cc->x[i].is_dirty) {
            mx_x64_movsd_store(a, MX_X64_RBX, mx_jit_home_disp(cc, cc->x[i].reg), i);
        }
    }
}

void mx_jit_flush(mx_jit_cc_t *cc) {
    mx_jit_spill_regs(cc, &cc->hot);
    for (uint32_t i = 0; i < 16; i++) {
        cc->g[i].is_dirty = false;
        if (cc->g[i].lend == MX_JIT_LEND_DIRTY) {
            cc->g[i].lend = MX_JIT_LEND_CLEAN;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        cc->x[i].is_dirty = false;
    }
}

void mx_jit_flush_outer(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        mx_jit_cache_t *c = &cc->g[i];
        if (c->is_used && c->is_dirty && c->reg < cc->off) {
            mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), (mx_x64_reg_t)i);
            c->is_dirty = false;
        }
        if (c->is_used && c->lend == MX_JIT_LEND_DIRTY && c->lent < cc->off) {
            mx_jit_store_lent(cc, &cc->hot, (uint8_t)i);
            c->lend = MX_JIT_LEND_CLEAN;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        mx_jit_cache_t *c = &cc->x[i];
        if (c->is_used && c->is_dirty && c->reg < cc->off) {
            mx_x64_movsd_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), i);
            c->is_dirty = false;
        }
    }
}

bool mx_jit_is_stored(const mx_jit_cc_t *cc, uint32_t reg) {
    uint8_t g = mx_jit_find_g(cc, reg);
    uint8_t x = mx_jit_find_x(cc, reg);
    if (g != MX_JIT_NONE) {
        return !cc->g[g].is_dirty && cc->g[g].lend == MX_JIT_LEND_NONE;
    } else {
        return x == MX_JIT_NONE || !cc->x[x].is_dirty;
    }
}

bool mx_jit_keep(const mx_jit_cc_t *cc, uint32_t abs, const uint64_t *live0, const uint64_t *live1) {
    if (abs < cc->off) {
        return true;
    } else {
        uint32_t reg = abs - cc->off;
        if (reg >= cc->frame) {
            return false;
        } else if (reg >= cc->nregs) {
            return true;
        } else if (reg < cc->rb->nout && mx_kind_is_cell(cc->rb->out[reg])) {
            return true;
        } else {
            return mx_ir_live_test(live0, reg) || mx_ir_live_test(live1, reg);
        }
    }
}

void mx_jit_flush_live(mx_jit_cc_t *cc, mx_x64_t *a, uint32_t skip, const uint64_t *live0, const uint64_t *live1) {
    uint32_t skip_abs;
    if (skip != UINT32_MAX) {
        skip_abs = cc->off + skip;
    } else {
        skip_abs = UINT32_MAX;
    }
    for (uint32_t i = 0; i < 16; i++) {
        const mx_jit_cache_t *c = &cc->g[i];
        if (c->is_used && c->is_dirty && c->reg != skip_abs && mx_jit_keep(cc, c->reg, live0, live1)) {
            mx_x64_store(a, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), (mx_x64_reg_t)i);
        }
        if (c->is_used && c->lent != skip_abs && mx_jit_keep(cc, c->lent, live0, live1)) {
            mx_jit_store_lent(cc, a, (uint8_t)i);
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        const mx_jit_cache_t *c = &cc->x[i];
        if (c->is_used && c->is_dirty && c->reg != skip_abs && mx_jit_keep(cc, c->reg, live0, live1)) {
            mx_x64_movsd_store(a, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), i);
        }
    }
    for (uint32_t i = 0; i < MX_JIT_DEFER_MAX; i++) {
        if (mx_jit_defer_is_live(cc, i, live0, live1)) {
            mx_jit_defer_rebuild(cc, a, i);
        }
    }
}

uint32_t mx_jit_capture(const mx_jit_cc_t *cc, mx_jit_home_t *homes) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used) {
            homes[n] = (mx_jit_home_t) { .bits = cc->g[i].bits, .reg = cc->g[i].reg, .lent = cc->g[i].lent, .limit = cc->g[i].limit, .kind = cc->g[i].kind, .phys = (uint8_t)i, .lend = cc->g[i].lend, .range = cc->g[i].range, .is_dirty = cc->g[i].is_dirty, .is_const = cc->g[i].is_const };
            n += 1;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used) {
            homes[n] = (mx_jit_home_t) { .reg = cc->x[i].reg, .phys = (uint8_t)(i + MX_JIT_XMM_ID), .is_dirty = cc->x[i].is_dirty };
            n += 1;
        }
    }
    return n;
}

void mx_jit_restore(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n) {
    cc->held = (mx_jit_held_t) {};
    mx_jit_drop_all(cc);
    for (uint32_t i = 0; i < n; i++) {
        if (homes[i].phys >= MX_JIT_XMM_ID) {
            mx_jit_set(cc, &cc->x[homes[i].phys - MX_JIT_XMM_ID], homes[i].reg, homes[i].is_dirty);
        } else {
            mx_jit_set(cc, &cc->g[homes[i].phys], homes[i].reg, homes[i].is_dirty);
            cc->g[homes[i].phys].is_const = homes[i].is_const;
            cc->g[homes[i].phys].bits = homes[i].bits;
            cc->g[homes[i].phys].kind = homes[i].kind;
            cc->g[homes[i].phys].range = homes[i].range;
            cc->g[homes[i].phys].limit = homes[i].limit;
            cc->g[homes[i].phys].lent = homes[i].lent;
            cc->g[homes[i].phys].lend = homes[i].lend;
        }
    }
    mx_jit_unpin(cc);
}

void mx_jit_move_phys(mx_jit_cc_t *cc, uint8_t dst, uint8_t src) {
    bool dst_x = dst >= MX_JIT_XMM_ID;
    bool src_x = src >= MX_JIT_XMM_ID;
    if (dst_x && src_x) {
        mx_x64_movaps(&cc->hot, (uint32_t)dst - MX_JIT_XMM_ID, (uint32_t)src - MX_JIT_XMM_ID);
    } else if (dst_x) {
        mx_x64_movq_xr(&cc->hot, (uint32_t)dst - MX_JIT_XMM_ID, src);
    } else if (src_x) {
        mx_x64_movq_rx(&cc->hot, dst, (uint32_t)src - MX_JIT_XMM_ID);
    } else {
        mx_x64_mov_rr(&cc->hot, dst, src);
    }
}

void mx_jit_parallel_moves(mx_jit_cc_t *cc, mx_jit_move_t *moves, uint32_t n) {
    uint32_t left = n;
    while (left != 0) {
        bool is_done = false;
        for (uint32_t i = 0; i < left && !is_done; i++) {
            bool is_blocked = false;
            for (uint32_t j = 0; j < left; j++) {
                is_blocked = is_blocked || (j != i && moves[j].src == moves[i].dst);
            }
            if (!is_blocked) {
                mx_jit_move_phys(cc, moves[i].dst, moves[i].src);
                moves[i] = moves[left - 1];
                left -= 1;
                is_done = true;
            }
        }
        if (!is_done) {
            uint8_t held = moves[0].dst;
            uint8_t scratch;
            if (held >= MX_JIT_XMM_ID) {
                scratch = MX_JIT_XMM_ID + MX_JIT_XMM_SCRATCH;
            } else {
                scratch = MX_X64_RAX;
            }
            mx_jit_move_phys(cc, scratch, held);
            for (uint32_t j = 0; j < left; j++) {
                if (moves[j].src == held) {
                    moves[j].src = scratch;
                }
            }
        }
    }
}

bool mx_jit_merge_idle(const mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, const uint64_t *live) {
    for (uint32_t i = 0; i < MX_JIT_NPHYS; i++) {
        const mx_jit_cache_t *c;
        if (i < 16) {
            c = &cc->g[i];
        } else {
            c = &cc->x[i - 16];
        }
        bool is_carried = false;
        bool is_lent_carried = false;
        for (uint32_t h = 0; h < n; h++) {
            is_carried = is_carried || (homes[h].reg == c->reg && homes[h].is_dirty);
            is_lent_carried = is_lent_carried || (homes[h].reg == c->lent && homes[h].is_dirty);
        }
        if (c->is_used && c->is_dirty && !is_carried && mx_jit_keep(cc, c->reg, live, live)) {
            return false;
        } else if (i < 16 && c->is_used && c->lend == MX_JIT_LEND_DIRTY && !is_lent_carried && mx_jit_keep(cc, c->lent, live, live)) {
            return false;
        }
    }
    for (uint32_t h = 0; h < n; h++) {
        const mx_jit_home_t *home = &homes[h];
        uint8_t g = mx_jit_find(cc->g, 16, home->reg);
        uint8_t x = mx_jit_find(cc->x, MX_JIT_NXMM, home->reg);
        if (home->phys < MX_JIT_XMM_ID && g != home->phys) {
            return false;
        } else if (home->phys >= MX_JIT_XMM_ID && (x == MX_JIT_NONE || x + MX_JIT_XMM_ID != home->phys)) {
            return false;
        }
    }
    return true;
}

void mx_jit_merge(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, const uint64_t *live) {
    for (uint32_t i = 0; i < MX_JIT_NPHYS; i++) {
        mx_jit_cache_t *c;
        if (i < 16) {
            c = &cc->g[i];
        } else {
            c = &cc->x[i - 16];
        }
        bool is_carried = false;
        bool is_lent_carried = false;
        for (uint32_t h = 0; h < n; h++) {
            is_carried = is_carried || (homes[h].reg == c->reg && homes[h].is_dirty);
            is_lent_carried = is_lent_carried || (homes[h].reg == c->lent && homes[h].is_dirty);
        }
        if (c->is_used && c->is_dirty && !is_carried && mx_jit_keep(cc, c->reg, live, live)) {
            if (i < 16) {
                mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), (mx_x64_reg_t)i);
            } else {
                mx_x64_movsd_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), i - 16);
            }
        }
        if (i < 16 && c->is_used && !is_lent_carried && mx_jit_keep(cc, c->lent, live, live)) {
            mx_jit_store_lent(cc, &cc->hot, (uint8_t)i);
        }
    }
    mx_jit_move_t moves[MX_JIT_NHOME];
    uint32_t nmoves = 0;
    for (uint32_t h = 0; h < n; h++) {
        const mx_jit_home_t *home = &homes[h];
        uint8_t g = mx_jit_find(cc->g, 16, home->reg);
        uint8_t x = mx_jit_find(cc->x, MX_JIT_NXMM, home->reg);
        uint8_t src;
        if (g != MX_JIT_NONE) {
            src = g;
        } else if (x != MX_JIT_NONE) {
            src = (uint8_t)(x + MX_JIT_XMM_ID);
        } else {
            src = MX_JIT_NONE;
        }
        if (src != MX_JIT_NONE && src != home->phys) {
            moves[nmoves] = (mx_jit_move_t) { .src = src, .dst = home->phys };
            nmoves += 1;
        }
    }
    mx_jit_parallel_moves(cc, moves, nmoves);
    for (uint32_t h = 0; h < n; h++) {
        const mx_jit_home_t *home = &homes[h];
        bool is_absent = mx_jit_find(cc->g, 16, home->reg) == MX_JIT_NONE && mx_jit_find(cc->x, MX_JIT_NXMM, home->reg) == MX_JIT_NONE;
        if (is_absent && home->phys >= MX_JIT_XMM_ID) {
            mx_x64_movsd_load(&cc->hot, (uint32_t)home->phys - MX_JIT_XMM_ID, MX_X64_RBX, mx_jit_home_disp(cc, home->reg));
        } else if (is_absent && !mx_jit_is_base(home->reg)) {
            mx_x64_load(&cc->hot, home->phys, MX_X64_RBX, mx_jit_home_disp(cc, home->reg));
        }
    }
    for (uint32_t h = 0; h < n; h++) {
        const mx_jit_home_t *home = &homes[h];
        if (mx_jit_is_base(home->reg) && mx_jit_find(cc->g, 16, home->reg) == MX_JIT_NONE) {
            uint32_t owner = mx_jit_fact_owner(home->reg);
            mx_x64_reg_t src = MX_X64_RAX;
            for (uint32_t s = 0; s < n; s++) {
                if (homes[s].reg == owner && homes[s].phys < MX_JIT_XMM_ID) {
                    src = homes[s].phys;
                }
            }
            if (src == MX_X64_RAX) {
                mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_RBX, mx_jit_home_disp(cc, owner));
            }
            mx_x64_load(&cc->hot, home->phys, src, (int32_t)offsetof(mx_obj_table_t, slots));
        }
    }
}

void mx_jit_load_reg(mx_jit_cc_t *cc, mx_x64_reg_t d, uint32_t reg) {
    uint8_t g = mx_jit_find_g(cc, reg);
    uint8_t x = mx_jit_find_x(cc, reg);
    if (g != MX_JIT_NONE) {
        mx_x64_mov_rr(&cc->hot, d, g);
    } else if (x != MX_JIT_NONE) {
        mx_x64_movq_rx(&cc->hot, d, x);
    } else {
        mx_x64_load(&cc->hot, d, MX_X64_RBX, mx_jit_disp(reg));
    }
}

void mx_jit_load_arg(mx_jit_cc_t *cc, mx_x64_reg_t d, const mx_code_arg_t *arg) {
    if ((arg->tag & 1) != 0) {
        mx_x64_mov_ri(&cc->hot, d, arg->value);
    } else {
        mx_jit_load_reg(cc, d, (uint32_t)arg->value);
    }
}

void mx_jit_store_arg(mx_jit_cc_t *cc, mx_x64_reg_t base, int32_t disp, const mx_code_arg_t *arg, mx_x64_reg_t scratch) {
    if ((arg->tag & 1) != 0) {
        if (mx_jit_fits32(arg->value)) {
            mx_x64_store_i32(&cc->hot, base, disp, (int32_t)arg->value);
        } else {
            mx_x64_mov_ri(&cc->hot, scratch, arg->value);
            mx_x64_store(&cc->hot, base, disp, scratch);
        }
    } else {
        uint32_t reg = (uint32_t)arg->value;
        uint8_t g = mx_jit_find_g(cc, reg);
        uint8_t x = mx_jit_find_x(cc, reg);
        if (g != MX_JIT_NONE) {
            mx_x64_store(&cc->hot, base, disp, g);
        } else if (x != MX_JIT_NONE) {
            mx_x64_movsd_store(&cc->hot, base, disp, x);
        } else {
            mx_x64_load(&cc->hot, scratch, MX_X64_RBX, mx_jit_disp(reg));
            mx_x64_store(&cc->hot, base, disp, scratch);
        }
    }
}

void mx_jit_move_r(mx_jit_cc_t *cc, uint32_t out, uint32_t a) {
    uint32_t deferred = mx_jit_defer_of(cc, cc->off + a);
    bool is_aliased = false;
    if (deferred != MX_JIT_DEFER_MAX) {
        mx_jit_drop(cc, out);
        is_aliased = mx_jit_defer_alias(cc, deferred, cc->off + out);
    }
    if (deferred != MX_JIT_DEFER_MAX && !is_aliased) {
        mx_jit_defer_make(cc, deferred);
    }
    if (is_aliased) {
        mx_jit_unpin(cc);
    } else if (mx_jit_find_x(cc, a) != MX_JIT_NONE) {
        uint32_t s = mx_jit_use_x(cc, a);
        uint32_t d = mx_jit_def_x(cc, out);
        mx_x64_movaps(&cc->hot, d, s);
    } else {
        mx_x64_reg_t s = mx_jit_use_g(cc, a);
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, s);
        cc->g[d].is_const = cc->g[s].is_const;
        cc->g[d].bits = cc->g[s].bits;
        cc->g[d].kind = cc->g[s].kind;
    }
}

void mx_jit_move_i(mx_jit_cc_t *cc, uint32_t out, uint64_t bits) {
    mx_x64_reg_t d = mx_jit_def_g(cc, out);
    mx_x64_mov_ri(&cc->hot, d, bits);
    cc->g[d].is_const = true;
    cc->g[d].bits = bits;
}

const mx_jit_cache_t *mx_jit_const_of(const mx_jit_cc_t *cc, uint32_t reg) {
    uint8_t g = mx_jit_find_g(cc, reg);
    if (g != MX_JIT_NONE && cc->g[g].is_const) {
        return &cc->g[g];
    } else {
        return NULL;
    }
}

mx_x64_reg_t mx_jit_target_g(mx_jit_cc_t *cc, uint32_t out, uint32_t a, mx_x64_reg_t ra) {
    if (out == a) {
        mx_jit_settle_g(cc, ra);
        mx_x64_reg_t d = mx_jit_find_g(cc, a);
        cc->g[d].is_pinned = true;
        cc->g[d].is_dirty = true;
        cc->g[d].is_const = false;
        cc->g[d].kind = MX_KIND_NIL;
        cc->g[d].range = MX_JIT_RANGE_NONE;
        mx_jit_drop_limits(cc, cc->off + out);
        mx_jit_drop_arrays(cc, cc->off + out);
        return d;
    } else {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, ra);
        return d;
    }
}

uint32_t mx_jit_target_x(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint32_t ra) {
    if (out == a) {
        cc->x[ra].is_dirty = true;
        mx_jit_mul_redef(cc, cc->off + out);
        return ra;
    } else {
        uint32_t d = mx_jit_def_x(cc, out);
        mx_x64_movaps(&cc->hot, d, ra);
        return d;
    }
}

void mx_jit_move_arg(mx_jit_cc_t *cc, uint32_t out, const mx_code_arg_t *arg) {
    if ((arg->tag & 1) != 0) {
        mx_jit_move_i(cc, out, arg->value);
    } else {
        mx_jit_move_r(cc, out, (uint32_t)arg->value);
    }
}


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
        if (bank[i].is_used && bank[i].reg == reg) {
            return (uint8_t)i;
        }
    }
    return MX_JIT_NONE;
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

mx_x64_reg_t mx_jit_alloc_g(mx_jit_cc_t *cc) {
    uint8_t oldest = MX_JIT_NONE;
    for (uint32_t i = 0; i < MX_JIT_NGPR; i++) {
        mx_x64_reg_t r = mx_jit_gprs[i];
        const mx_jit_cache_t *c = &cc->g[r];
        if (!c->is_pinned && !c->is_used) {
            return r;
        } else if (!c->is_pinned && (oldest == MX_JIT_NONE || c->age < cc->g[oldest].age)) {
            oldest = r;
        }
    }
    mx_jit_cache_t *c = &cc->g[oldest];
    if (c->is_dirty) {
        mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), oldest);
    }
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
    uint8_t g = mx_jit_find_g(cc, reg);
    if (g != MX_JIT_NONE) {
        cc->g[g].is_used = false;
        cc->g[g].is_dirty = false;
    }
    uint8_t fact = mx_jit_fact_of(cc, cc->off + reg);
    if (fact != MX_JIT_NONE) {
        cc->g[fact] = (mx_jit_cache_t) {};
    }
    uint8_t slot = mx_jit_find(cc->g, 16, MX_JIT_FACT | MX_JIT_FACT_SLOT | (cc->off + reg));
    if (slot != MX_JIT_NONE) {
        cc->g[slot] = (mx_jit_cache_t) {};
    }
    mx_jit_drop_arrays(cc, cc->off + reg);
    uint8_t x = mx_jit_find_x(cc, reg);
    if (x != MX_JIT_NONE) {
        cc->x[x].is_used = false;
        cc->x[x].is_dirty = false;
    }
}

void mx_jit_drop_all(mx_jit_cc_t *cc) {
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
            mx_jit_set(cc, &cc->x[x], cc->off + reg, cc->g[g].is_dirty);
            cc->g[g].is_used = false;
            cc->g[g].is_dirty = false;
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
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && cc->g[i].is_dirty) {
            mx_x64_store(a, MX_X64_RBX, mx_jit_home_disp(cc, cc->g[i].reg), (mx_x64_reg_t)i);
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used && cc->x[i].is_dirty) {
            mx_x64_movsd_store(a, MX_X64_RBX, mx_jit_home_disp(cc, cc->x[i].reg), i);
        }
    }
}

void mx_jit_flush(mx_jit_cc_t *cc) {
    mx_jit_spill(cc, &cc->hot);
    for (uint32_t i = 0; i < 16; i++) {
        cc->g[i].is_dirty = false;
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        cc->x[i].is_dirty = false;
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
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        const mx_jit_cache_t *c = &cc->x[i];
        if (c->is_used && c->is_dirty && c->reg != skip_abs && mx_jit_keep(cc, c->reg, live0, live1)) {
            mx_x64_movsd_store(a, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), i);
        }
    }
}

mx_jit_homes_t mx_jit_capture(const mx_jit_cc_t *cc) {
    mx_jit_homes_t homes = {};
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used) {
            homes.at[homes.n] = (mx_jit_home_t) { .bits = cc->g[i].bits, .reg = cc->g[i].reg, .phys = (uint8_t)i, .is_dirty = cc->g[i].is_dirty, .is_const = cc->g[i].is_const };
            homes.n += 1;
        }
    }
    for (uint32_t i = 0; i < MX_JIT_NXMM; i++) {
        if (cc->x[i].is_used) {
            homes.at[homes.n] = (mx_jit_home_t) { .reg = cc->x[i].reg, .phys = (uint8_t)(i + MX_JIT_XMM_ID), .is_dirty = cc->x[i].is_dirty };
            homes.n += 1;
        }
    }
    return homes;
}

void mx_jit_restore(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n) {
    mx_jit_drop_all(cc);
    for (uint32_t i = 0; i < n; i++) {
        if (homes[i].phys >= MX_JIT_XMM_ID) {
            mx_jit_set(cc, &cc->x[homes[i].phys - MX_JIT_XMM_ID], homes[i].reg, homes[i].is_dirty);
        } else {
            mx_jit_set(cc, &cc->g[homes[i].phys], homes[i].reg, homes[i].is_dirty);
            cc->g[homes[i].phys].is_const = homes[i].is_const;
            cc->g[homes[i].phys].bits = homes[i].bits;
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

void mx_jit_merge(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, const uint64_t *live) {
    for (uint32_t i = 0; i < MX_JIT_NPHYS; i++) {
        mx_jit_cache_t *c;
        if (i < 16) {
            c = &cc->g[i];
        } else {
            c = &cc->x[i - 16];
        }
        bool is_carried = false;
        for (uint32_t h = 0; h < n; h++) {
            is_carried = is_carried || (homes[h].reg == c->reg && homes[h].is_dirty);
        }
        if (c->is_used && c->is_dirty && !is_carried && mx_jit_keep(cc, c->reg, live, live)) {
            if (i < 16) {
                mx_x64_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), (mx_x64_reg_t)i);
            } else {
                mx_x64_movsd_store(&cc->hot, MX_X64_RBX, mx_jit_home_disp(cc, c->reg), i - 16);
            }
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
        if (mx_jit_find(cc->g, 16, home->reg) == MX_JIT_NONE && mx_jit_find(cc->x, MX_JIT_NXMM, home->reg) == MX_JIT_NONE) {
            if (home->phys >= MX_JIT_XMM_ID) {
                mx_x64_movsd_load(&cc->hot, (uint32_t)home->phys - MX_JIT_XMM_ID, MX_X64_RBX, mx_jit_home_disp(cc, home->reg));
            } else {
                mx_x64_load(&cc->hot, home->phys, MX_X64_RBX, mx_jit_home_disp(cc, home->reg));
            }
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
    if (mx_jit_find_x(cc, a) != MX_JIT_NONE) {
        uint32_t s = mx_jit_use_x(cc, a);
        uint32_t d = mx_jit_def_x(cc, out);
        mx_x64_movaps(&cc->hot, d, s);
    } else {
        mx_x64_reg_t s = mx_jit_use_g(cc, a);
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, s);
        cc->g[d].is_const = cc->g[s].is_const;
        cc->g[d].bits = cc->g[s].bits;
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
        cc->g[ra].is_dirty = true;
        cc->g[ra].is_const = false;
        mx_jit_drop_arrays(cc, cc->off + out);
        return ra;
    } else {
        mx_x64_reg_t d = mx_jit_def_g(cc, out);
        mx_x64_mov_rr(&cc->hot, d, ra);
        return d;
    }
}

uint32_t mx_jit_target_x(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint32_t ra) {
    if (out == a) {
        cc->x[ra].is_dirty = true;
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

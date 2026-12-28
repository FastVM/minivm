
#include "cc.h"

uint8_t mx_jit_fact_of(const mx_jit_cc_t *cc, uint32_t abs) {
    return mx_jit_find(cc->g, 16, MX_JIT_FACT | abs);
}

uint32_t mx_jit_boff_fact(uint32_t off) {
    return MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT | off;
}

bool mx_jit_is_boff(uint32_t reg) {
    uint32_t all = MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT;
    return (reg & all) == all;
}

uint8_t mx_jit_use_boff(mx_jit_cc_t *cc) {
    uint32_t key = mx_jit_boff_fact(cc->off);
    uint8_t b = mx_jit_find(cc->g, 16, key);
    if (b != MX_JIT_NONE) {
        cc->age += 1;
        cc->g[b].age = cc->age;
        cc->g[b].is_pinned = true;
        return b;
    } else {
        mx_x64_reg_t e = mx_jit_alloc_g(cc);
        mx_jit_set(cc, &cc->g[e], key, false);
        mx_jit_load_boff(cc, e);
        return e;
    }
}

mx_x64_reg_t mx_jit_peek_boff(mx_jit_cc_t *cc) {
    if (mx_jit_find(cc->g, 16, mx_jit_boff_fact(cc->off)) != MX_JIT_NONE || mx_jit_free_g(cc) != MX_JIT_NONE) {
        return mx_jit_use_boff(cc);
    } else {
        mx_jit_load_boff(cc, MX_X64_RCX);
        return MX_X64_RCX;
    }
}

void mx_jit_load_boff(mx_jit_cc_t *cc, mx_x64_reg_t e) {
    mx_x64_load(&cc->hot, MX_X64_RAX, MX_X64_R12, (int32_t)offsetof(mx_t, thread));
    mx_x64_mov_rr(&cc->hot, e, MX_X64_RBX);
    mx_x64_alu_rm(&cc->hot, MX_X64_ALU_SUB, e, MX_X64_RAX, (int32_t)offsetof(mx_thread_t, slots));
    mx_x64_shift_i(&cc->hot, MX_X64_SHIFT_SAR, e, 3);
    mx_x64_alu_ri(&cc->hot, MX_X64_ALU_SUB, e, 2);
}

bool mx_jit_is_upslot(uint32_t reg) {
    uint32_t all = MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_ARRAY;
    return (reg & all) == all;
}

uint32_t mx_jit_upslot_fact(uint32_t index, uint64_t hint) {
    return MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_ARRAY | (index << MX_JIT_UPSLOT_SHIFT) | (uint32_t)hint;
}

uint32_t mx_jit_upslot_index(uint32_t reg) {
    return (reg >> MX_JIT_UPSLOT_SHIFT) & 0xff;
}

uint64_t mx_jit_upslot_hint(uint32_t reg) {
    return reg & ((UINT32_C(1) << MX_JIT_UPSLOT_SHIFT) - 1);
}

uint8_t mx_jit_upslot_of(const mx_jit_cc_t *cc, uint32_t index, uint64_t hint, uint64_t key) {
    uint8_t g = mx_jit_find(cc->g, 16, mx_jit_upslot_fact(index, hint));
    if (g != MX_JIT_NONE && cc->g[g].bits == key) {
        return g;
    } else {
        return MX_JIT_NONE;
    }
}

void mx_jit_make_upslot(mx_jit_cc_t *cc, uint32_t index, uint64_t hint, uint64_t key, int32_t at) {
    uint32_t reg = mx_jit_upslot_fact(index, hint);
    uint8_t old = mx_jit_find(cc->g, 16, reg);
    if (old != MX_JIT_NONE) {
        cc->g[old] = (mx_jit_cache_t) {};
    }
    mx_x64_reg_t e = mx_jit_alloc_g(cc);
    mx_jit_set(cc, &cc->g[e], reg, false);
    cc->g[e].bits = key;
    mx_x64_lea(&cc->hot, e, MX_X64_RCX, at);
}

uint32_t mx_jit_fact_owner(uint32_t reg) {
    if ((reg & MX_JIT_FACT) == 0) {
        return reg;
    } else if (mx_jit_is_boff(reg)) {
        return reg & ~(MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT);
    } else if (mx_jit_is_upslot(reg)) {
        return 0;
    } else if ((reg & MX_JIT_FACT_UPVAL) != 0) {
        return (reg & ~(MX_JIT_FACT | MX_JIT_FACT_UPVAL)) >> 8;
    } else {
        return reg & ~(MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY | MX_JIT_FACT_ALT | MX_JIT_FACT_INHERIT);
    }
}

uint32_t mx_jit_owner_of(const mx_jit_cc_t *cc, uint32_t reg) {
    uint8_t g = mx_jit_find_g(cc, reg);
    if (g != MX_JIT_NONE && cc->g[g].lend != MX_JIT_LEND_NONE) {
        return cc->g[g].lent;
    } else {
        return cc->off + reg;
    }
}

bool mx_jit_fact_needs(const mx_jit_cache_t *c, uint32_t abs) {
    uint32_t array = MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY;
    if ((c->reg & (MX_JIT_FACT | MX_JIT_FACT_UPVAL)) != MX_JIT_FACT) {
        return false;
    } else {
        return mx_jit_fact_owner(c->reg) == abs || ((c->reg & array) == array && (uint32_t)c->bits == abs);
    }
}

void mx_jit_drop_arrays(mx_jit_cc_t *cc, uint32_t abs) {
    uint32_t array = MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY;
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & (array | MX_JIT_FACT_UPVAL)) == array && (mx_jit_fact_owner(cc->g[i].reg) == abs || (uint32_t)cc->g[i].bits == abs)) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
}

void mx_jit_drop_entries(mx_jit_cc_t *cc, mx_kind_t kind) {
    uint32_t array = MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY;
    for (uint32_t i = 0; i < 16; i++) {
        bool is_entry = cc->g[i].is_used && (cc->g[i].reg & (array | MX_JIT_FACT_UPVAL)) == array && (cc->g[i].bits >> 32) == (MX_JIT_ENTRY_KEY >> 32);
        if (is_entry && cc->g[i].kind != kind) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
}

uint8_t mx_jit_array_of(const mx_jit_cc_t *cc, uint32_t abs, uint64_t index) {
    uint8_t g = mx_jit_find(cc->g, 16, MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY | abs);
    if (g != MX_JIT_NONE && cc->g[g].bits == index) {
        return g;
    } else {
        return MX_JIT_NONE;
    }
}

void mx_jit_make_array(mx_jit_cc_t *cc, uint32_t abs, uint64_t index, mx_kind_t kind, mx_x64_reg_t base, int32_t disp) {
    uint32_t key = MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY | abs;
    uint8_t old = mx_jit_find(cc->g, 16, key);
    if (old != MX_JIT_NONE) {
        cc->g[old] = (mx_jit_cache_t) {};
    }
    mx_x64_reg_t e = mx_jit_alloc_g(cc);
    mx_jit_set(cc, &cc->g[e], key, false);
    cc->g[e].bits = index;
    cc->g[e].kind = kind;
    mx_x64_lea(&cc->hot, e, base, disp);
}

uint8_t mx_jit_slot_of(const mx_jit_cc_t *cc, uint32_t abs, uint64_t key) {
    uint8_t g = mx_jit_find(cc->g, 16, MX_JIT_FACT | MX_JIT_FACT_SLOT | abs);
    uint8_t alt = mx_jit_find(cc->g, 16, MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ALT | abs);
    if (g != MX_JIT_NONE && cc->g[g].bits == key) {
        return g;
    } else if (alt != MX_JIT_NONE && cc->g[alt].bits == key) {
        return alt;
    } else {
        return MX_JIT_NONE;
    }
}

uint8_t mx_jit_inherit_of(const mx_jit_cc_t *cc, uint32_t abs, uint64_t key) {
    uint8_t g = mx_jit_find(cc->g, 16, MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_INHERIT | abs);
    if (g != MX_JIT_NONE && cc->g[g].bits == key) {
        return g;
    } else {
        return MX_JIT_NONE;
    }
}

void mx_jit_make_inherit(mx_jit_cc_t *cc, uint32_t abs, uint64_t key) {
    uint32_t reg = MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_INHERIT | abs;
    uint8_t old = mx_jit_find(cc->g, 16, reg);
    if (old != MX_JIT_NONE) {
        cc->g[old] = (mx_jit_cache_t) {};
    }
    if (mx_jit_free_g(cc) != MX_JIT_NONE) {
        mx_x64_reg_t e = mx_jit_alloc_g(cc);
        mx_jit_set(cc, &cc->g[e], reg, false);
        cc->g[e].bits = key;
        mx_x64_mov_rr(&cc->hot, e, MX_X64_RCX);
    }
}

uint8_t mx_jit_class_of(const mx_jit_cc_t *cc, uint32_t abs) {
    return mx_jit_find(cc->g, 16, MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_INHERIT | MX_JIT_FACT_ALT | abs);
}

uint8_t mx_jit_make_class(mx_jit_cc_t *cc, uint32_t abs, mx_x64_reg_t from) {
    for (uint32_t i = 0; i < MX_JIT_NGPR; i++) {
        mx_x64_reg_t r = mx_jit_gprs[i];
        bool is_probed = r == MX_X64_R8 || r == MX_X64_R9 || r == MX_X64_R10;
        if (!is_probed && !cc->g[r].is_used && !cc->g[r].is_pinned) {
            mx_jit_set(cc, &cc->g[r], MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_INHERIT | MX_JIT_FACT_ALT | abs, false);
            cc->g[r].bits = MX_JIT_CLASS_KEY;
            mx_x64_mov_rr(&cc->hot, r, from);
            return r;
        }
    }
    return MX_JIT_NONE;
}

void mx_jit_drop_slots(mx_jit_cc_t *cc, uint64_t key) {
    uint32_t both = MX_JIT_FACT | MX_JIT_FACT_SLOT;
    for (uint32_t i = 0; i < 16; i++) {
        bool is_slot = (cc->g[i].reg & (both | MX_JIT_FACT_UPVAL)) == both || mx_jit_is_upslot(cc->g[i].reg) || mx_jit_is_walk(cc->g[i].reg, cc->g[i].bits);
        if (cc->g[i].is_used && is_slot && (key == 0 || cc->g[i].bits == key)) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
}

void mx_jit_make_slot(mx_jit_cc_t *cc, uint32_t abs, uint64_t key, int32_t at) {
    uint32_t reg = MX_JIT_FACT | MX_JIT_FACT_SLOT | abs;
    uint8_t old = mx_jit_find(cc->g, 16, reg);
    uint8_t alt = mx_jit_find(cc->g, 16, reg | MX_JIT_FACT_ALT);
    bool is_taken = old != MX_JIT_NONE && !mx_jit_is_walk(reg, cc->g[old].bits);
    if (is_taken && alt == MX_JIT_NONE && mx_jit_free_g(cc) != MX_JIT_NONE) {
        reg |= MX_JIT_FACT_ALT;
    } else if (is_taken && alt != MX_JIT_NONE && cc->g[alt].age < cc->g[old].age) {
        reg |= MX_JIT_FACT_ALT;
        cc->g[alt] = (mx_jit_cache_t) {};
    } else if (old != MX_JIT_NONE) {
        cc->g[old] = (mx_jit_cache_t) {};
    }
    mx_x64_reg_t e = mx_jit_alloc_g(cc);
    mx_jit_set(cc, &cc->g[e], reg, false);
    cc->g[e].bits = key;
    mx_x64_lea(&cc->hot, e, MX_X64_RCX, at);
}

uint32_t mx_jit_walk_cur(uint32_t abs) {
    return MX_JIT_FACT | MX_JIT_FACT_SLOT | abs;
}

uint32_t mx_jit_walk_end(uint32_t abs) {
    return MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY | abs;
}

bool mx_jit_is_walk(uint32_t reg, uint64_t bits) {
    uint32_t mask = MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY;
    uint32_t kind = reg & mask;
    return (kind == (MX_JIT_FACT | MX_JIT_FACT_SLOT) && bits == 0) || (kind == (MX_JIT_FACT | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY) && bits == UINT64_MAX);
}

void mx_jit_make_walk(mx_jit_cc_t *cc, uint32_t abs) {
    uint32_t regs[2] = { mx_jit_walk_cur(abs), mx_jit_walk_end(abs) };
    uint64_t bits[2] = { 0, UINT64_MAX };
    for (uint32_t i = 0; i < 2; i++) {
        uint8_t old = mx_jit_find(cc->g, 16, regs[i]);
        if (old != MX_JIT_NONE) {
            cc->g[old] = (mx_jit_cache_t) {};
        }
    }
    for (uint32_t i = 0; i < 2; i++) {
        mx_x64_reg_t e = mx_jit_alloc_g(cc);
        mx_jit_set(cc, &cc->g[e], regs[i], false);
        cc->g[e].bits = bits[i];
    }
}

uint32_t mx_jit_upval_fact(uint32_t off, uint32_t index) {
    return MX_JIT_FACT | MX_JIT_FACT_UPVAL | (off << 8) | index;
}

uint32_t mx_jit_upval_pair(const mx_ir_func_t *from, const mx_ir_func_t *to, uint32_t index) {
    if (from == to) {
        return index;
    } else if (from->unit != to->unit || from->upvals[index].name == NULL) {
        return UINT32_MAX;
    } else {
        const mx_ir_upval_t *want = &from->upvals[index];
        for (uint32_t i = 0; i < to->nupvals && i <= UINT8_MAX; i++) {
            const mx_ir_upval_t *up = &to->upvals[i];
            if (up->index == want->index && up->is_local == want->is_local && up->name != NULL && strcmp(up->name, want->name) == 0) {
                return i;
            }
        }
        return UINT32_MAX;
    }
}

uint32_t mx_jit_upval_renamed(uint32_t reg, uint32_t index) {
    if (mx_jit_is_upslot(reg)) {
        return mx_jit_upslot_fact(index, mx_jit_upslot_hint(reg));
    } else {
        return (reg & ~(uint32_t)UINT8_MAX) | index;
    }
}

mx_kind_t mx_jit_upval_kind(uint64_t bits) {
    if (bits > UINT16_MAX) {
        return MX_KIND_CLOSURE;
    } else {
        return (mx_kind_t)bits;
    }
}

void mx_jit_drop_facts(mx_jit_cc_t *cc) {
    cc->nseen = 0;
    cc->upalias = UINT32_MAX;
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & MX_JIT_FACT) != 0) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
}

void mx_jit_drop_upvals(mx_jit_cc_t *cc) {
    uint32_t both = MX_JIT_FACT | MX_JIT_FACT_UPVAL;
    cc->nseen = 0;
    cc->upalias = UINT32_MAX;
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].is_used && (cc->g[i].reg & both) == both && !mx_jit_is_boff(cc->g[i].reg)) {
            cc->g[i] = (mx_jit_cache_t) {};
        }
    }
}

void mx_jit_make_fact(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t abs, uint32_t size) {
    mx_x64_reg_t e = mx_jit_alloc_g(cc);
    mx_jit_set(cc, &cc->g[e], MX_JIT_FACT | abs, false);
    cc->g[e].bits = size;
    mx_x64_load(&cc->hot, e, t, (int32_t)offsetof(mx_obj_table_t, entries));
}

bool mx_jit_note_upval(mx_jit_cc_t *cc, uint32_t index, mx_kind_t kind) {
    if (cc->rb->block->func->has_cells) {
        return false;
    } else if (cc->off != 0 || cc->nhead != 0) {
        return true;
    } else {
        mx_jit_note_seen(cc, mx_jit_upval_fact(0, index), kind);
        return false;
    }
}

void mx_jit_want_typed(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind) {
    const mx_jit_cache_t *c = &cc->g[t];
    if (cc->nhead == 0 && c->lend == MX_JIT_LEND_NONE && (c->reg & MX_JIT_FACT) == 0) {
        uint32_t at = 0;
        while (at < cc->nwants && cc->wants[at].abs != c->reg) {
            at += 1;
        }
        if (at < cc->nwants) {
            cc->wants[at].kind = kind;
        } else if (cc->nwants < MX_JIT_NGPR) {
            cc->wants[cc->nwants] = (mx_jit_want_t) { .abs = c->reg, .kind = kind };
            cc->nwants += 1;
        }
    }
}

uint32_t mx_jit_base_fact(uint32_t abs) {
    return MX_JIT_FACT | MX_JIT_FACT_ARRAY | abs;
}

bool mx_jit_is_base(uint32_t reg) {
    uint32_t all = MX_JIT_FACT | MX_JIT_FACT_UPVAL | MX_JIT_FACT_SLOT | MX_JIT_FACT_ARRAY;
    return (reg & all) == (MX_JIT_FACT | MX_JIT_FACT_ARRAY);
}

uint8_t mx_jit_free_g(const mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < MX_JIT_NGPR; i++) {
        mx_x64_reg_t r = mx_jit_gprs[i];
        if (!cc->g[r].is_used && !cc->g[r].is_pinned) {
            return r;
        }
    }
    return MX_JIT_NONE;
}

uint8_t mx_jit_use_base(mx_jit_cc_t *cc, mx_x64_reg_t t) {
    const mx_jit_cache_t *table = &cc->g[t];
    uint8_t base;
    if (table->lend == MX_JIT_LEND_NONE && (table->reg & MX_JIT_FACT) == 0) {
        base = mx_jit_find(cc->g, 16, mx_jit_base_fact(table->reg));
    } else {
        return MX_JIT_NONE;
    }
    if (base == MX_JIT_NONE && mx_jit_free_g(cc) != MX_JIT_NONE) {
        base = mx_jit_alloc_g(cc);
        mx_jit_set(cc, &cc->g[base], mx_jit_base_fact(table->reg), false);
        mx_x64_load(&cc->hot, base, t, (int32_t)offsetof(mx_obj_table_t, slots));
    } else if (base != MX_JIT_NONE) {
        cc->age += 1;
        cc->g[base].age = cc->age;
        cc->g[base].is_pinned = true;
    }
    return base;
}

void mx_jit_drop_limits(mx_jit_cc_t *cc, uint32_t abs) {
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].range != MX_JIT_RANGE_NONE && cc->g[i].limit == abs) {
            cc->g[i].range = MX_JIT_RANGE_NONE;
        }
    }
}

void mx_jit_drop_limits_from(mx_jit_cc_t *cc, uint32_t from) {
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].range != MX_JIT_RANGE_NONE && cc->g[i].limit >= from) {
            cc->g[i].range = MX_JIT_RANGE_NONE;
        }
    }
}

bool mx_jit_in_range(const mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k) {
    const mx_jit_cache_t *table = &cc->g[t];
    const mx_jit_cache_t *index = &cc->g[k];
    bool is_inside = index->range == MX_JIT_RANGE_LE || index->range == MX_JIT_RANGE_LT;
    return table->range == MX_JIT_RANGE_COVER && is_inside && index->limit == table->limit;
}

void mx_jit_want_reach(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k) {
    const mx_jit_cache_t *table = &cc->g[t];
    const mx_jit_cache_t *index = &cc->g[k];
    bool is_plain = table->lend == MX_JIT_LEND_NONE && index->lend == MX_JIT_LEND_NONE;
    if (cc->nhead == 0 && is_plain && cc->nreaches < MX_JIT_NGPR) {
        cc->reaches[cc->nreaches] = (mx_jit_reach_t) { .table = table->reg, .index = index->reg };
        cc->nreaches += 1;
    }
}

void mx_jit_sharpen(mx_jit_cc_t *cc, mx_x64_reg_t g, uint32_t limit) {
    mx_jit_cache_t *c = &cc->g[g];
    if (c->range == MX_JIT_RANGE_LE && c->limit == limit) {
        c->range = MX_JIT_RANGE_LT;
    } else if (c->range == MX_JIT_RANGE_SOFT_LE && c->limit == limit) {
        c->range = MX_JIT_RANGE_SOFT_LT;
    } else if (c->range == MX_JIT_RANGE_NONE && cc->nhead == 0 && c->lend == MX_JIT_LEND_NONE) {
        c->range = MX_JIT_RANGE_SOFT_LT;
        c->limit = limit;
    }
}

void mx_jit_drop_typed(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        if ((cc->g[i].reg & MX_JIT_FACT) == 0) {
            cc->g[i].kind = MX_KIND_NIL;
        }
    }
    mx_jit_drop_covers(cc);
}

void mx_jit_drop_covers(mx_jit_cc_t *cc) {
    for (uint32_t i = 0; i < 16; i++) {
        if (cc->g[i].range == MX_JIT_RANGE_COVER) {
            cc->g[i].range = MX_JIT_RANGE_NONE;
        }
    }
}

void mx_jit_note_seen(mx_jit_cc_t *cc, uint32_t found, uint64_t bits) {
    uint32_t index;
    if (mx_jit_is_upslot(found)) {
        index = mx_jit_upslot_index(found);
    } else {
        index = found & UINT8_MAX;
    }
    uint32_t first = mx_jit_upval_pair(cc->rb->block->func, mx_code_version(cc->first)->block->func, index);
    if (first != UINT32_MAX) {
        mx_jit_seen_put(cc, mx_jit_upval_renamed(found, first), bits);
    }
}

void mx_jit_seen_put(mx_jit_cc_t *cc, uint32_t reg, uint64_t bits) {
    uint32_t at = 0;
    while (at < cc->nseen && cc->seen[at].reg != reg) {
        at += 1;
    }
    if (at < cc->nseen) {
        cc->seen[at].bits = bits;
    } else if (cc->nseen < MX_JIT_NGPR) {
        cc->seen[cc->nseen] = (mx_jit_home_t) { .bits = bits, .reg = reg };
        cc->nseen += 1;
    }
}


#pragma once

#if !defined(MX_HEADER_JIT_FACT)
#define MX_HEADER_JIT_FACT

#include "cc.h"

uint8_t mx_jit_fact_of(const mx_jit_cc_t *cc, uint32_t abs);
uint32_t mx_jit_boff_fact(uint32_t off);
bool mx_jit_is_boff(uint32_t reg);
uint8_t mx_jit_use_boff(mx_jit_cc_t *cc);
mx_x64_reg_t mx_jit_peek_boff(mx_jit_cc_t *cc);
void mx_jit_load_boff(mx_jit_cc_t *cc, mx_x64_reg_t e);
bool mx_jit_is_upslot(uint32_t reg);
uint32_t mx_jit_upslot_fact(uint32_t index, uint64_t hint);
uint32_t mx_jit_upslot_index(uint32_t reg);
uint64_t mx_jit_upslot_hint(uint32_t reg);
uint8_t mx_jit_upslot_of(const mx_jit_cc_t *cc, uint32_t index, uint64_t hint, uint64_t key);
void mx_jit_make_upslot(mx_jit_cc_t *cc, uint32_t index, uint64_t hint, uint64_t key, int32_t at);
uint32_t mx_jit_fact_owner(uint32_t reg);
bool mx_jit_fact_needs(const mx_jit_cache_t *c, uint32_t abs);
void mx_jit_drop_arrays(mx_jit_cc_t *cc, uint32_t abs);
uint8_t mx_jit_array_of(const mx_jit_cc_t *cc, uint32_t abs, uint64_t index);
void mx_jit_make_array(mx_jit_cc_t *cc, uint32_t abs, uint64_t index, mx_kind_t kind, mx_x64_reg_t base, int32_t disp);
void mx_jit_drop_entries(mx_jit_cc_t *cc, mx_kind_t kind);
uint8_t mx_jit_slot_of(const mx_jit_cc_t *cc, uint32_t abs, uint64_t key);
uint32_t mx_jit_owner_of(const mx_jit_cc_t *cc, uint32_t reg);
uint8_t mx_jit_inherit_of(const mx_jit_cc_t *cc, uint32_t abs, uint64_t key);
void mx_jit_make_inherit(mx_jit_cc_t *cc, uint32_t abs, uint64_t key);
uint8_t mx_jit_class_of(const mx_jit_cc_t *cc, uint32_t abs);
uint8_t mx_jit_make_class(mx_jit_cc_t *cc, uint32_t abs, mx_x64_reg_t from);
void mx_jit_drop_slots(mx_jit_cc_t *cc, uint64_t key);
void mx_jit_make_slot(mx_jit_cc_t *cc, uint32_t abs, uint64_t key, int32_t at);
uint32_t mx_jit_walk_cur(uint32_t abs);
uint32_t mx_jit_walk_end(uint32_t abs);
bool mx_jit_is_walk(uint32_t reg, uint64_t bits);
void mx_jit_make_walk(mx_jit_cc_t *cc, uint32_t abs);
uint32_t mx_jit_upval_fact(uint32_t off, uint32_t index);
uint32_t mx_jit_upval_pair(const mx_ir_func_t *from, const mx_ir_func_t *to, uint32_t index);
uint32_t mx_jit_upval_renamed(uint32_t reg, uint32_t index);
mx_kind_t mx_jit_upval_kind(uint64_t bits);
void mx_jit_drop_facts(mx_jit_cc_t *cc);
void mx_jit_drop_upvals(mx_jit_cc_t *cc);
void mx_jit_make_fact(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t abs, uint32_t size);
bool mx_jit_note_upval(mx_jit_cc_t *cc, uint32_t index, mx_kind_t kind);
void mx_jit_want_typed(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind);
uint32_t mx_jit_base_fact(uint32_t abs);
bool mx_jit_is_base(uint32_t reg);
uint8_t mx_jit_free_g(const mx_jit_cc_t *cc);
uint8_t mx_jit_use_base(mx_jit_cc_t *cc, mx_x64_reg_t t);
void mx_jit_drop_limits(mx_jit_cc_t *cc, uint32_t abs);
void mx_jit_drop_limits_from(mx_jit_cc_t *cc, uint32_t from);
bool mx_jit_in_range(const mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k);
void mx_jit_want_reach(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k);
void mx_jit_sharpen(mx_jit_cc_t *cc, mx_x64_reg_t g, uint32_t limit);
void mx_jit_drop_typed(mx_jit_cc_t *cc);
void mx_jit_drop_covers(mx_jit_cc_t *cc);
void mx_jit_note_seen(mx_jit_cc_t *cc, uint32_t found, uint64_t bits);
void mx_jit_seen_put(mx_jit_cc_t *cc, uint32_t reg, uint64_t bits);

#endif

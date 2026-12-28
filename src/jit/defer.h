
#pragma once

#if !defined(MX_HEADER_JIT_DEFER)
#define MX_HEADER_JIT_DEFER

#include "cc.h"

mx_obj_table_t *mx_jit_rt_snug(mx_t *vm, uint8_t size, const uint64_t *keys, const mx_kind_t *kinds, const uint64_t *vals, uint32_t n);
void mx_jit_rt_undefer(mx_t *vm, mx_val_t *base, const mx_jit_undefer_t *desc, const uint64_t *frame);
void mx_jit_stub_undefer(mx_jit_t *jit, mx_x64_t *a);
int32_t mx_jit_defer_at(uint32_t index);
uint32_t mx_jit_defer_of(const mx_jit_cc_t *cc, uint32_t abs);
bool mx_jit_defer_any(const mx_jit_cc_t *cc);
bool mx_jit_defer_same(const mx_jit_defer_t *a, const mx_jit_defer_t *b);
bool mx_jit_defer_new(mx_jit_cc_t *cc, uint32_t out, uint8_t size);
bool mx_jit_defer_alias(mx_jit_cc_t *cc, uint32_t index, uint32_t abs);
void mx_jit_defer_drop(mx_jit_cc_t *cc, uint32_t abs);
void mx_jit_defer_drop_from(mx_jit_cc_t *cc, uint32_t from, uint32_t skip_from, uint32_t skip_to);
bool mx_jit_defer_is_live(const mx_jit_cc_t *cc, uint32_t index, const uint64_t *live0, const uint64_t *live1);
void mx_jit_defer_rebuild(const mx_jit_cc_t *cc, mx_x64_t *a, uint32_t index);
void mx_jit_defer_leave(const mx_jit_cc_t *cc, mx_x64_t *a);
void mx_jit_defer_make(mx_jit_cc_t *cc, uint32_t index);
void mx_jit_defer_make_reg(mx_jit_cc_t *cc, uint32_t reg);
void mx_jit_defer_make_arg(mx_jit_cc_t *cc, const mx_code_arg_t *arg);
void mx_jit_defer_make_all(mx_jit_cc_t *cc);
uint32_t mx_jit_defer_field(const mx_jit_defer_t *d, uint64_t key);
bool mx_jit_defer_can_call(const mx_jit_cc_t *cc);
bool mx_jit_defer_can_tail(const mx_jit_cc_t *cc);
bool mx_jit_defer_can_meta(const mx_jit_cc_t *cc);
void mx_jit_defer_settle(mx_jit_cc_t *cc, mx_ir_block_t *block);
bool mx_jit_defer_is_back(const mx_jit_cc_t *cc, const uint8_t *code);
bool mx_jit_defer_can_init(const mx_jit_cc_t *cc);
bool mx_jit_defer_can_get(const mx_jit_cc_t *cc);
bool mx_jit_defer_keeps(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_defer_prepare(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_defer_init(mx_jit_cc_t *cc);
uint32_t mx_jit_defer_get(mx_jit_cc_t *cc);

#endif


#pragma once

#if !defined(MX_HEADER_JIT_REGS)
#define MX_HEADER_JIT_REGS

#include "cc.h"

uint32_t mx_jit_save_used(const mx_jit_cc_t *cc, mx_x64_t *a, const mx_x64_reg_t *regs, uint32_t n);
void mx_jit_restore_used(const mx_jit_cc_t *cc, mx_x64_t *a, const mx_x64_reg_t *regs, uint32_t n);
int32_t mx_jit_disp(uint32_t reg);
int32_t mx_jit_home_disp(const mx_jit_cc_t *cc, uint32_t abs);
bool mx_jit_is_caller_saved(mx_x64_reg_t r);
uint8_t mx_jit_find(const mx_jit_cache_t *bank, uint32_t n, uint32_t reg);
void mx_jit_store_lent(const mx_jit_cc_t *cc, mx_x64_t *a, uint8_t g);
bool mx_jit_lend_arg(mx_jit_cc_t *cc, uint32_t out, const mx_code_arg_t *arg);
void mx_jit_settle_g(mx_jit_cc_t *cc, mx_x64_reg_t g);
void mx_jit_settle(mx_jit_cc_t *cc);
void mx_jit_unlend(mx_jit_cc_t *cc, uint32_t from);
bool mx_jit_lend_keeps(const mx_jit_cc_t *cc, mx_hop_t hop);
uint8_t mx_jit_find_g(const mx_jit_cc_t *cc, uint32_t reg);
uint8_t mx_jit_find_x(const mx_jit_cc_t *cc, uint32_t reg);
bool mx_jit_is_cached(const mx_jit_cc_t *cc, uint32_t reg);
void mx_jit_set(mx_jit_cc_t *cc, mx_jit_cache_t *c, uint32_t reg, bool is_dirty);
bool mx_jit_evicts_before(const mx_jit_cache_t *a, const mx_jit_cache_t *b);
mx_x64_reg_t mx_jit_alloc_g(mx_jit_cc_t *cc);
uint32_t mx_jit_alloc_x(mx_jit_cc_t *cc);
void mx_jit_drop(mx_jit_cc_t *cc, uint32_t reg);
void mx_jit_drop_all(mx_jit_cc_t *cc);
void mx_jit_drop_caller_saved(mx_jit_cc_t *cc);
void mx_jit_unpin(mx_jit_cc_t *cc);
mx_x64_reg_t mx_jit_use_g(mx_jit_cc_t *cc, uint32_t reg);
uint32_t mx_jit_use_x(mx_jit_cc_t *cc, uint32_t reg);
mx_x64_reg_t mx_jit_def_g(mx_jit_cc_t *cc, uint32_t reg);
uint32_t mx_jit_def_x(mx_jit_cc_t *cc, uint32_t reg);
void mx_jit_spill(const mx_jit_cc_t *cc, mx_x64_t *a);
void mx_jit_spill_regs(const mx_jit_cc_t *cc, mx_x64_t *a);
void mx_jit_flush(mx_jit_cc_t *cc);
void mx_jit_flush_outer(mx_jit_cc_t *cc);
bool mx_jit_is_stored(const mx_jit_cc_t *cc, uint32_t reg);
bool mx_jit_keep(const mx_jit_cc_t *cc, uint32_t reg, const uint64_t *live0, const uint64_t *live1);
void mx_jit_flush_live(mx_jit_cc_t *cc, mx_x64_t *a, uint32_t skip, const uint64_t *live0, const uint64_t *live1);
uint32_t mx_jit_capture(const mx_jit_cc_t *cc, mx_jit_home_t *homes);
void mx_jit_restore(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n);
void mx_jit_move_phys(mx_jit_cc_t *cc, uint8_t dst, uint8_t src);
void mx_jit_parallel_moves(mx_jit_cc_t *cc, mx_jit_move_t *moves, uint32_t n);
bool mx_jit_merge_idle(const mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, const uint64_t *live);
void mx_jit_merge(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, const uint64_t *live);
void mx_jit_load_reg(mx_jit_cc_t *cc, mx_x64_reg_t d, uint32_t reg);
void mx_jit_load_arg(mx_jit_cc_t *cc, mx_x64_reg_t d, const mx_code_arg_t *arg);
void mx_jit_store_arg(mx_jit_cc_t *cc, mx_x64_reg_t base, int32_t disp, const mx_code_arg_t *arg, mx_x64_reg_t scratch);
void mx_jit_move_r(mx_jit_cc_t *cc, uint32_t out, uint32_t a);
void mx_jit_move_i(mx_jit_cc_t *cc, uint32_t out, uint64_t bits);
void mx_jit_move_arg(mx_jit_cc_t *cc, uint32_t out, const mx_code_arg_t *arg);
const mx_jit_cache_t *mx_jit_const_of(const mx_jit_cc_t *cc, uint32_t reg);
mx_x64_reg_t mx_jit_target_g(mx_jit_cc_t *cc, uint32_t out, uint32_t a, mx_x64_reg_t ra);
uint32_t mx_jit_target_x(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint32_t ra);

#endif

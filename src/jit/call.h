
#pragma once

#if !defined(MX_HEADER_JIT_CALL)
#define MX_HEADER_JIT_CALL

#include "cc.h"

void mx_jit_call_next(mx_jit_cc_t *cc);
void mx_jit_call_probe(const mx_jit_cc_t *cc, mx_x64_t *a, mx_jit_slot_t slot);
void mx_jit_kind_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t hot, mx_x64_reg_t src, int32_t kind_at, int32_t val_at, uint8_t *stub, uint8_t *cleared, uint64_t flags, bool is_call);
void mx_jit_reg_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t hot, uint8_t *stub);
bool mx_jit_cold_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t hot, mx_kind_t skip);
bool mx_jit_can_leave(const mx_jit_cc_t *cc, const mx_resume_t *rec);
void mx_jit_leave_way(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, uint8_t *code);
void mx_jit_meta_frame(mx_jit_cc_t *cc, mx_x64_reg_t fn, const mx_code_way_t *way, uint8_t *exit);
void mx_jit_meta_guard(mx_jit_cc_t *cc, mx_x64_t *a, mx_x64_reg_t fn, const mx_code_way_t *way, uint64_t key_bits, uint8_t *fail);
void mx_jit_way_guard(mx_x64_t *a, const mx_code_way_t *way, uint64_t key_bits, uint8_t *fail);
uint32_t mx_jit_meta_enter(mx_jit_cc_t *cc, const mx_code_way_t *way, uint8_t *stub);
uint32_t mx_jit_meta_resume(mx_jit_cc_t *cc, uint32_t index);
uint32_t mx_jit_call_meta(mx_jit_cc_t *cc);
bool mx_jit_meta_kinds_match(const mx_code_arg_t *args, uint32_t nargs, const uint8_t *code);
bool mx_jit_can_meta(const mx_jit_cc_t *cc, mx_op_t op, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec);
uint32_t mx_jit_meta_nargs(mx_op_t op);
uint32_t mx_jit_meta_inline(mx_jit_cc_t *cc, mx_op_t op, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec);
uint32_t mx_jit_meta_op(mx_jit_cc_t *cc);
bool mx_jit_can_inline(const mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code);
bool mx_jit_is_recursive(const mx_jit_cc_t *cc, const mx_ir_func_t *func);
bool mx_jit_is_resume(const mx_jit_cc_t *cc, const mx_code_call_t *op);
bool mx_jit_can_back(const mx_jit_cc_t *cc, const mx_version_t *caller, const mx_resume_t *rec);
mx_resume_t *mx_jit_own_rec(const mx_version_t *caller, const mx_resume_t *rec);
void mx_jit_tail_back(mx_jit_cc_t *cc);
void mx_jit_tail_resume(mx_jit_cc_t *cc);
bool mx_jit_is_tail_inline(const mx_jit_cc_t *cc);
void mx_jit_call_back(mx_jit_cc_t *cc, mx_resume_t *rec, uint32_t callee);
bool mx_jit_is_self_call(const mx_jit_cc_t *cc, uint32_t fn_reg, uint64_t block);
void mx_jit_guard_block(mx_jit_cc_t *cc, uint32_t fn_reg, mx_x64_reg_t fn, uint64_t block, uint8_t *exit);
uint32_t mx_jit_call_inline(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *stub);
uint32_t mx_jit_inline_enter(mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code, uint32_t fn_reg, uint64_t fn_bits, const mx_code_arg_t *args, uint32_t n, uint32_t extra, bool is_spread, mx_kind_t skind, uint8_t *stub);
void mx_jit_spread_guard(mx_jit_cc_t *cc, mx_kind_t kind, uint8_t *stub);
uint32_t mx_jit_call_lua(mx_jit_cc_t *cc);
void mx_jit_call_miss(mx_jit_cc_t *cc, const mx_resume_cache_t *cache, uint32_t nways);
mx_jit_ways_t mx_jit_call_ways(const mx_jit_cc_t *cc, const mx_resume_cache_t *cache, bool is_spread);
void mx_jit_lua_frame(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *fail);
bool mx_jit_tail_overlaps(const mx_code_arg_t *args, uint32_t n);
uint32_t mx_jit_tailcall_lua(mx_jit_cc_t *cc);
bool mx_jit_tail_clashes(const mx_code_tailcall_lua_t *op, const mx_version_t *crb);
bool mx_jit_can_tail_inline(const mx_jit_cc_t *cc, uint8_t *code);
uint32_t mx_jit_tail_inline(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *exit);
bool mx_jit_can_tail_stitch(const mx_jit_cc_t *cc, uint8_t *code);
void mx_jit_shared_upvals(mx_jit_cc_t *cc, mx_x64_reg_t fn, const mx_ir_func_t *func, uint8_t *exit);
uint32_t mx_jit_tail_stitch(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *exit);
void mx_jit_tail_frame(mx_jit_cc_t *cc, mx_x64_reg_t fn, uint64_t key, uint8_t *code, uint8_t *fail);
void mx_jit_frame_seq(mx_jit_cc_t *cc, mx_x64_t *a, mx_jit_slot_t slot);
uint8_t *mx_jit_frame_stub(mx_jit_cc_t *cc, mx_jit_slot_t slot);
void mx_jit_code_call(mx_jit_cc_t *cc, mx_jit_slot_t slot, mx_hop_t hop);
void mx_jit_call_frame(mx_jit_cc_t *cc, mx_jit_slot_t slot);
uint32_t mx_jit_many(mx_jit_cc_t *cc, const mx_resume_t *rec, uint64_t key, uint8_t *code, mx_x64_reg_t src, int32_t at, uint8_t *stub);
uint8_t *mx_jit_ways_stub(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_x64_reg_t src, int32_t at, uint8_t *fallback);
uint32_t mx_jit_call_ffi_result(mx_jit_cc_t *cc, const mx_resume_t *rec, int32_t at, uint8_t *after);
uint32_t mx_jit_append_spread(mx_jit_cc_t *cc);
void mx_jit_switch(mx_jit_cc_t *cc, mx_x64_t *a, mx_run_pending_kind_t kind, uint8_t *slow);
void mx_jit_pcall(mx_jit_cc_t *cc, uint8_t *helper);
uint32_t mx_jit_call_ffi(mx_jit_cc_t *cc);
void mx_jit_copy_objs(mx_x64_t *a);
void mx_jit_call_fast_rt(mx_jit_cc_t *cc);
uint32_t mx_jit_call_fast(mx_jit_cc_t *cc);
bool mx_jit_can_return_inline(const mx_jit_cc_t *cc);
uint32_t mx_jit_call_fast_direct(mx_jit_cc_t *cc);

#endif

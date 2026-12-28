
#pragma once

#if !defined(MX_HEADER_JIT_RET)
#define MX_HEADER_JIT_RET

#include "cc.h"

void mx_jit_return_pop(mx_jit_cc_t *cc);
bool mx_jit_can_return_many(const mx_jit_cc_t *cc);
void mx_jit_load_many(mx_jit_cc_t *cc, const mx_code_arg_t *args, uint32_t n);
void mx_jit_take_many(mx_jit_cc_t *cc, uint32_t out, const mx_kind_t *kinds, uint32_t n);
uint32_t mx_jit_return_many(mx_jit_cc_t *cc);
uint32_t mx_jit_return_inline(mx_jit_cc_t *cc, const mx_code_arg_t *arg);
uint32_t mx_jit_return_defer(mx_jit_cc_t *cc, const mx_code_arg_t *arg);
uint8_t *mx_jit_branch_code(mx_jit_cc_t *cc, const mx_resume_t *rec, bool is_true);
uint32_t mx_jit_branch_to(mx_jit_cc_t *cc, mx_ir_block_t *block, uint8_t *code);
uint32_t mx_jit_return_branch(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_kind_t kind, mx_x64_reg_t r, bool is_lit, uint64_t lit);
void mx_jit_return_tail(mx_jit_cc_t *cc);
void mx_jit_return_head(mx_jit_cc_t *cc, uint8_t *exit);
void mx_jit_return_back(mx_jit_cc_t *cc, uint64_t key, const mx_code_arg_t *arg, uint8_t *exit);
void mx_jit_return_enter(mx_jit_cc_t *cc);
void mx_jit_return1(mx_jit_cc_t *cc);
void mx_jit_return_multi(mx_jit_cc_t *cc, const mx_code_arg_t *arg, uint8_t *exit);
uint8_t *mx_jit_return_stub(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_return_n(mx_jit_cc_t *cc);
void mx_jit_return_store(mx_jit_cc_t *cc, uint32_t n);
void mx_jit_return0(mx_jit_cc_t *cc);

#endif

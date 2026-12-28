
#pragma once

#if !defined(MX_HEADER_JIT_ARITH)
#define MX_HEADER_JIT_ARITH

#include "cc.h"

void mx_jit_alu(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, uint32_t b);
bool mx_jit_refold(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, mx_x64_reg_t ra, uint64_t imm);
void mx_jit_alu_i(mx_jit_cc_t *cc, mx_x64_alu_t op, uint32_t out, uint32_t a, uint64_t imm);
void mx_jit_sub_ir(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint64_t imm);
void mx_jit_mul(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint32_t b);
void mx_jit_mul_i(mx_jit_cc_t *cc, uint32_t out, uint32_t a, uint64_t imm);
void mx_jit_load_opnd(mx_jit_cc_t *cc, mx_x64_reg_t d, mx_jit_opnd_t o);
void mx_jit_divmod(mx_jit_cc_t *cc, bool is_mod, uint32_t out, mx_jit_opnd_t a, mx_jit_opnd_t d);
bool mx_jit_divmod_pow2(mx_jit_cc_t *cc, bool is_mod, uint32_t out, uint32_t a, int64_t d);
bool mx_jit_divmod_const(mx_jit_cc_t *cc, bool is_mod, uint32_t out, uint32_t a, int64_t d);
void mx_jit_shift_i(mx_jit_cc_t *cc, bool is_left, uint32_t out, uint32_t a, int64_t count);
void mx_jit_shift_r(mx_jit_cc_t *cc, bool is_left, uint32_t out, mx_jit_opnd_t a, uint32_t b);
bool mx_jit_mul_shares(const mx_jit_mul_t *one, const mx_jit_mul_t *two);
void mx_jit_mul_gap(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t a, uint32_t b);
void mx_jit_mul_edge(mx_jit_cc_t *cc);
void mx_jit_mul_redef(mx_jit_cc_t *cc, uint32_t abs);
void mx_jit_mul_head(mx_jit_cc_t *cc);
void mx_jit_sse(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint32_t b);
void mx_jit_sse_in(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint32_t b);
void mx_jit_sse_ri(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint64_t imm);
void mx_jit_sse_ir(mx_jit_cc_t *cc, mx_x64_sse_t op, uint32_t out, uint32_t a, uint64_t imm);
void mx_jit_to_f64(mx_jit_cc_t *cc, uint32_t x, uint32_t reg);
void mx_jit_neg_f64(mx_jit_cc_t *cc, uint32_t out, uint32_t a);
bool mx_jit_is_pow2_f64(uint64_t bits);
void mx_jit_fmod_steps(mx_x64_t *a, uint32_t x, const uint8_t *by, const uint8_t *inverse);
void mx_jit_fmod_pow2(mx_jit_cc_t *cc, uint32_t x, uint64_t bits);
bool mx_jit_floor_f64(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_unary_i(mx_jit_cc_t *cc, bool is_neg, uint32_t out, uint32_t a);

#endif

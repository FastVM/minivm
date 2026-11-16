
#pragma once

#if !defined(MX_HEADER_JIT_RET)
#define MX_HEADER_JIT_RET

#include "cc.h"

uint32_t mx_jit_return_inline(mx_jit_cc_t *cc, const mx_code_arg_t *arg);
void mx_jit_return_tail(mx_jit_cc_t *cc);
void mx_jit_return_head(mx_jit_cc_t *cc, uint8_t *exit);
void mx_jit_return_enter(mx_jit_cc_t *cc);
void mx_jit_return1(mx_jit_cc_t *cc);
void mx_jit_return_multi(mx_jit_cc_t *cc, const mx_code_arg_t *arg, uint8_t *exit);
uint8_t *mx_jit_return_stub(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_return_n(mx_jit_cc_t *cc);
void mx_jit_return_store(mx_jit_cc_t *cc, uint32_t n);
void mx_jit_return0(mx_jit_cc_t *cc);

#endif

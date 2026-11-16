
#pragma once

#if !defined(MX_HEADER_JIT_STR)
#define MX_HEADER_JIT_STR

#include "cc.h"

void mx_jit_int_str(mx_jit_cc_t *cc, mx_x64_reg_t d, mx_x64_reg_t v, uint8_t *stub);
void mx_jit_concat(mx_jit_cc_t *cc, mx_hop_t hop);

#endif


#pragma once

#if !defined(MX_HEADER_JIT_DISPATCH)
#define MX_HEADER_JIT_DISPATCH

#include "cc.h"

uint32_t mx_jit_hop(mx_jit_cc_t *cc, mx_hop_t hop);
uint32_t mx_jit_hop_op(mx_jit_cc_t *cc, mx_hop_t hop);

#endif

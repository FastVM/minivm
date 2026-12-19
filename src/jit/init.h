
#pragma once

#if !defined(MX_HEADER_JIT_INIT)
#define MX_HEADER_JIT_INIT

#include "cc.h"

mx_jit_bit_t mx_jit_probe(const void *zeroed, size_t size);
mx_jit_bit_t mx_jit_probe_hooked(mx_t *vm);
mx_jit_layout_t mx_jit_layout(mx_t *vm);
void mx_jit_hop_map(mx_t *vm);
mx_jit_isa_t mx_jit_isa(void);
mx_jit_fpu_t mx_jit_fpu(void);

#endif

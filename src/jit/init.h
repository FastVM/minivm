
#pragma once

#if !defined(MX_HEADER_JIT_INIT)
#define MX_HEADER_JIT_INIT

#include "cc.h"

mx_jit_bit_t mx_jit_probe(const void *zeroed, size_t size);
mx_jit_layout_t mx_jit_layout(void);
void mx_jit_hop_map(mx_t *vm);
mx_hop_t mx_jit_hop_of(const mx_t *vm, uintptr_t word);

#endif

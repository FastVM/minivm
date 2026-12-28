
#pragma once

#if !defined(MX_HEADER_JIT_INIT)
#define MX_HEADER_JIT_INIT

#include "cc.h"

mx_jit_bit_t mx_jit_probe(const void *zeroed, size_t size);
mx_jit_bit_t mx_jit_probe_hooked(mx_t *vm);
mx_jit_layout_t mx_jit_layout(mx_t *vm);
uint32_t mx_jit_hop_home(uintptr_t word);
void mx_jit_hop_map(mx_t *vm);
mx_jit_isa_t mx_jit_isa(void);
bool mx_jit_has_avx2(void);
bool mx_jit_has_fma(void);
bool mx_jit_has_bmi(void);
mx_jit_fpu_t mx_jit_fpu(void);
void mx_jit_chunk_enter(mx_jit_t *jit, uint32_t at);
bool mx_jit_room(mx_t *vm);
void mx_jit_chunk_own(mx_t *vm, mx_unit_t *unit);
void mx_jit_chunk_drop(mx_jit_t *jit, uint32_t at);

#endif

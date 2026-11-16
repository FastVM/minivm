
#pragma once

#if !defined(MX_HEADER_JIT_EMIT)
#define MX_HEADER_JIT_EMIT

#include "cc.h"

uint8_t *mx_jit_entry_of(const mx_jit_cc_t *cc, uint8_t *code, uint32_t info);
void mx_jit_edge_stub(mx_jit_cc_t *cc, uint8_t *site, mx_code_edge_t *edge, uint32_t info);
void mx_jit_edge(mx_jit_cc_t *cc, mx_x64_cc_t cond, mx_code_edge_t *edge, uint32_t info);
void mx_jit_edge_jmp(mx_jit_cc_t *cc, mx_code_edge_t *edge, uint32_t info);
uint8_t *mx_jit_label(mx_x64_t *a, mx_x64_cc_t cond);
uint8_t *mx_jit_label_jmp(mx_x64_t *a);
bool mx_jit_fits32(uint64_t imm);
mx_code_edge_t *mx_jit_cell(mx_jit_cc_t *cc, uint8_t *code);
const uint8_t *mx_jit_pool(mx_jit_cc_t *cc, uint64_t bits);
void mx_jit_load_lit_x(mx_jit_cc_t *cc, uint32_t x, uint64_t bits);

#endif

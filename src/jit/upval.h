
#pragma once

#if !defined(MX_HEADER_JIT_UPVAL)
#define MX_HEADER_JIT_UPVAL

#include "cc.h"

bool mx_jit_is_outer_cell(const mx_jit_cc_t *cc, uint32_t abs);
void mx_jit_cells_sync(mx_jit_cc_t *cc);
void mx_jit_cells_drop(mx_jit_cc_t *cc);
void mx_jit_upval_load(mx_jit_cc_t *cc, mx_x64_reg_t cl, uint32_t index, mx_kind_t kind, uint8_t *miss);
uint32_t mx_jit_upval_get(mx_jit_cc_t *cc);
void mx_jit_note_alias(mx_jit_cc_t *cc, uint32_t out, uint32_t index);
void mx_jit_upval_fetch(mx_x64_t *a, mx_x64_reg_t cl, uint32_t index);
void mx_jit_upval_guard(mx_jit_cc_t *cc);
void mx_jit_upval_set(mx_jit_cc_t *cc);
void mx_jit_closure_seen(mx_jit_cc_t *cc, mx_kind_t *seen);
void mx_jit_closure(mx_jit_cc_t *cc);
void mx_jit_close(mx_jit_cc_t *cc);

#endif

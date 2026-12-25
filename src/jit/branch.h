
#pragma once

#if !defined(MX_HEADER_JIT_BRANCH)
#define MX_HEADER_JIT_BRANCH

#include "cc.h"

mx_jit_plan_t mx_jit_plan(const mx_jit_cc_t *cc);
mx_jit_plan_t mx_jit_loop_plan(const mx_jit_cc_t *cc);
void mx_jit_flush_plan(mx_jit_cc_t *cc, mx_jit_plan_t plan);
uint8_t *mx_jit_side(mx_jit_cc_t *cc, mx_code_edge_t *edge);
void mx_jit_sharpen_op(mx_jit_cc_t *cc);
uint32_t mx_jit_edges(mx_jit_cc_t *cc, mx_jit_plan_t plan, mx_x64_cc_t taken);
uint8_t *mx_jit_invert_target(mx_jit_cc_t *cc, uint8_t *back);
bool mx_jit_invert(mx_jit_cc_t *cc, mx_x64_reg_t ra, mx_jit_form_t form);
uint32_t mx_jit_br_i(mx_jit_cc_t *cc, mx_x64_cc_t rel, mx_x64_cc_t swapped, mx_jit_form_t form);
uint32_t mx_jit_br_f(mx_jit_cc_t *cc, uint32_t rel, mx_jit_form_t form);
uint32_t mx_jit_br_bool(mx_jit_cc_t *cc);
uint32_t mx_jit_br_rt(mx_jit_cc_t *cc, mx_hop_t hop);
uint32_t mx_jit_br_mixed(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_away(mx_jit_cc_t *cc, uint8_t *site, mx_ir_block_t *block, uint8_t *code);
uint32_t mx_jit_meta_cmp(mx_jit_cc_t *cc);
uint32_t mx_jit_meta_eq(mx_jit_cc_t *cc);
uint32_t mx_jit_goto_side(mx_jit_cc_t *cc, mx_code_edge_t *edge);
uint32_t mx_jit_goto_code(mx_jit_cc_t *cc, const mx_resume_t *rec, uint8_t *code);
uint32_t mx_jit_br_eq_str(mx_jit_cc_t *cc);
uint32_t mx_jit_br_eq_f(mx_jit_cc_t *cc, uint32_t left, uint32_t right);

#endif

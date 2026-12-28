
#pragma once

#if !defined(MX_HEADER_JIT_INTRINSIC)
#define MX_HEADER_JIT_INTRINSIC

#include "cc.h"

uint8_t *mx_jit_intrinsic_stub(mx_jit_cc_t *cc);
void mx_jit_fast_seq(mx_jit_cc_t *cc);
uint32_t mx_jit_intrinsic_done(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_kind_t kind);
mx_jit_way_t mx_jit_inext_way(const mx_resume_t *rec);
uint32_t mx_jit_inext(mx_jit_cc_t *cc, mx_jit_way_t way);
void mx_jit_inext_elem(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *ways, uint8_t *stub);
uint32_t mx_jit_next(mx_jit_cc_t *cc, uint8_t *code, mx_kind_t k0, mx_kind_t k1);
void mx_jit_walk_load(mx_jit_cc_t *cc, mx_x64_t *a, mx_x64_reg_t t, mx_x64_reg_t wcur, mx_x64_reg_t wend);
uint8_t *mx_jit_walk_cursor(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t wcur, mx_x64_reg_t wend, mx_x64_reg_t k, mx_kind_t key_kind, mx_kind_t k0, mx_kind_t k1);
uint32_t mx_jit_assert(mx_jit_cc_t *cc);
uint32_t mx_jit_pairs(mx_jit_cc_t *cc, bool is_ipairs);
mx_jit_pair_way_t mx_jit_next_way(const mx_resume_t *rec);
bool mx_jit_is_pack(const mx_jit_cc_t *cc);
uint32_t mx_jit_pack(mx_jit_cc_t *cc);
bool mx_jit_is_unpack(const mx_jit_cc_t *cc);
uint32_t mx_jit_unpack_table(mx_jit_cc_t *cc);
uint32_t mx_jit_goto_multi(mx_jit_cc_t *cc, const mx_resume_t *rec);
bool mx_jit_is_setmeta(const mx_jit_cc_t *cc);
uint32_t mx_jit_setmeta(mx_jit_cc_t *cc);
uint32_t mx_jit_intrinsic(mx_jit_cc_t *cc);
uint32_t mx_jit_intrinsic_plain(mx_jit_cc_t *cc);
mx_kind_t mx_jit_select_kind(const mx_resume_t *rec);
bool mx_jit_is_count_arg(const mx_code_arg_t *arg);
void mx_jit_select_at(mx_jit_cc_t *cc, const mx_code_arg_t *a, mx_x64_reg_t i, uint8_t *stub);
uint32_t mx_jit_select(mx_jit_cc_t *cc);
uint8_t *mx_jit_select_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, mx_kind_t kind, uint8_t *stub);
uint32_t mx_jit_intrinsic_one(mx_jit_cc_t *cc);
void mx_jit_slice(mx_jit_cc_t *cc, uint32_t out);

#endif

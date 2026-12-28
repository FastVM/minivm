
#pragma once

#if !defined(MX_HEADER_JIT_GET)
#define MX_HEADER_JIT_GET

#include "cc.h"

bool mx_jit_has_hot(const mx_code_hot_t *hot);
uint32_t mx_jit_finish_get(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_code_edge_t *edge, mx_kind_t kind, mx_x64_reg_t src, int32_t disp);
uint32_t mx_jit_finish_get_x(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_code_edge_t *edge, mx_kind_t kind, mx_x64_reg_t base, mx_x64_reg_t index, int32_t disp);
uint32_t mx_jit_finish_rax(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_code_edge_t *edge, mx_kind_t kind);
mx_jit_way_t mx_jit_value_way(const mx_resume_t *rec);
mx_jit_way_t mx_jit_pick_way(const mx_jit_cc_t *cc, const mx_resume_t *rec, const mx_code_hot_t *hot);
mx_jit_way_t mx_jit_any_way(const mx_resume_t *rec);
void mx_jit_cold_nil(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, uint8_t *code);
mx_jit_miss_t mx_jit_miss_seq(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t key_kind, uint64_t lit, int32_t at, uint8_t *stub, uint32_t land_size, bool is_own, uint32_t alt);
void mx_jit_chain_absent(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_level_t *level, uint32_t hash, uint8_t *fail);
void mx_jit_chain_index(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t index, uint8_t *fail);
void mx_jit_meta_index(mx_jit_cc_t *cc, mx_x64_reg_t meta, uint32_t index, uint8_t *fail);
void mx_jit_chain_way(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_chain_t *chain, uint32_t from, uint64_t key, const mx_jit_miss_t *miss, uint8_t *fail);
void mx_jit_chain_ways(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_chains_t *chains, uint64_t key, const mx_jit_miss_t *miss);
bool mx_jit_is_std_get(const mx_t *vm);
void mx_jit_check_std_get(mx_jit_cc_t *cc, uint8_t *fail);
bool mx_jit_ends_in_class(const mx_code_chains_t *chains);
uint8_t mx_jit_chain_class(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t abs, const mx_code_chains_t *chains, uint64_t key, const mx_jit_miss_t *miss);
uint8_t mx_jit_class_entry(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, uint32_t abs, const mx_code_class_t *in, const mx_jit_miss_t *miss);
uint8_t *mx_jit_cleared(mx_jit_cc_t *cc, mx_x64_reg_t t, uint32_t abs, const mx_code_get_sk_t *op, const mx_jit_miss_t *miss, const uint8_t *stub);
void mx_jit_class_join(mx_jit_cc_t *cc, uint8_t *found, uint8_t class);
bool mx_jit_can_index(const mx_jit_cc_t *cc, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec);
void mx_jit_absent_str(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t key, uint8_t *stub);
void mx_jit_absent_int(mx_jit_cc_t *cc, mx_x64_reg_t t, const mx_code_arg_t *key, mx_x64_reg_t k, uint8_t *stub);
uint32_t mx_jit_index_str(mx_jit_cc_t *cc);
uint32_t mx_jit_index_int(mx_jit_cc_t *cc, mx_hop_t hop, const mx_code_way_t *way, const mx_code_arg_t *args, const mx_resume_t *rec);
uint32_t mx_jit_get_sk(mx_jit_cc_t *cc);
bool mx_jit_arg_is(mx_ir_arg_t arg, uint32_t reg);
bool mx_jit_slot_reused(const mx_ir_block_t *block, uint32_t t, uint32_t k, uint32_t depth);
uint8_t mx_jit_known_entry(const mx_jit_cc_t *cc, const mx_code_arg_t *t, const mx_code_arg_t *k);
bool mx_jit_has_other_way(const mx_resume_t *rec, mx_kind_t hot);
uint8_t *mx_jit_elem_ways(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_kind_t kind, const mx_code_hot_t *hot, uint8_t *stub);
uint8_t *mx_jit_holed(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *stub);
int32_t mx_jit_elem_typed(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, mx_kind_t kind, const mx_code_hot_t *hot, uint8_t *stub);
int32_t mx_jit_elem_mixed(mx_jit_cc_t *cc, const mx_resume_t *rec, uint32_t out, mx_x64_reg_t t, uint64_t at, mx_kind_t kind, const mx_code_hot_t *hot, uint8_t *stub);
uint32_t mx_jit_get_int(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_float_index(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, const uint8_t *other, const uint8_t *past);
void mx_jit_float_entry(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t kind, const mx_jit_miss_t *miss, uint8_t *stub);
uint32_t mx_jit_method_get(mx_jit_cc_t *cc);
bool mx_jit_is_udata_get(const mx_jit_cc_t *cc);
uint32_t mx_jit_get_udata(mx_jit_cc_t *cc);
uint32_t mx_jit_get_var(mx_jit_cc_t *cc);

#endif


#pragma once

#if !defined(MX_HEADER_JIT_TABLE)
#define MX_HEADER_JIT_TABLE

#include "cc.h"

uint8_t mx_jit_room_code(const mx_jit_layout_t *layout, uint32_t size);
void mx_jit_check_room(const mx_jit_layout_t *layout, mx_x64_t *a, mx_x64_reg_t t, uint32_t size, uint8_t *miss);
void mx_jit_hash_size(const mx_jit_layout_t *layout, mx_x64_t *a, mx_x64_reg_t d, mx_x64_reg_t t);
void mx_jit_no_meta_key(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t other, uint64_t key, uint8_t *helper);
void mx_jit_no_newindex(mx_jit_cc_t *cc, mx_x64_reg_t t, uint8_t *stub);
void mx_jit_no_newindex_kept(mx_jit_cc_t *cc, mx_x64_reg_t t, uint8_t *stub);
uint32_t mx_jit_len_table(mx_jit_cc_t *cc);
void mx_jit_len_plain(mx_jit_cc_t *cc);
bool mx_jit_kind_is_ref(mx_kind_t kind);
void mx_jit_barrier(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *stub);
uint32_t mx_jit_size_for(uint64_t hint);
void mx_jit_check_kinds(mx_jit_cc_t *cc, int32_t at, mx_kind_t val_kind, uint8_t *miss);
void mx_jit_check_slot(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t hint, uint64_t key, mx_kind_t val_kind, uint8_t *miss);
uint32_t mx_jit_size_max(uint64_t hint, uint32_t hash);
int32_t mx_jit_name_at(uint32_t hash);
uint8_t mx_jit_name_mask(uint32_t hash);
uint64_t mx_jit_names_of(const uint64_t *keys, size_t n);
void mx_jit_insert_key(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t hint, uint64_t key, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub);
void mx_jit_check_entries(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t hint, uint8_t *miss);
void mx_jit_store_kinds(mx_jit_cc_t *cc, mx_x64_reg_t entry, int32_t at, mx_kind_t kind);
void mx_jit_set_held(mx_jit_cc_t *cc);
bool mx_jit_set_slot(mx_jit_cc_t *cc);
void mx_jit_set_sk(mx_jit_cc_t *cc);
uint32_t mx_jit_newindex(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_init_sk(mx_jit_cc_t *cc);
void mx_jit_init_ik(mx_jit_cc_t *cc);
bool mx_jit_table_inline(const mx_jit_cc_t *cc);
bool mx_jit_table_sinks(const mx_jit_cc_t *cc);
bool mx_jit_table_snug(const mx_jit_cc_t *cc);
bool mx_jit_snug_holds(const mx_jit_snug_t *have, const mx_jit_snug_t *want);
bool mx_jit_snug_keeps(const mx_jit_cc_t *cc, mx_hop_t hop);
bool mx_jit_snug_init(mx_jit_cc_t *cc);
void mx_jit_table_new(mx_jit_cc_t *cc);
bool mx_jit_set_direct(const mx_jit_cc_t *cc, mx_hop_t hop);
mx_x64_reg_t mx_jit_table_alloc(mx_jit_cc_t *cc, uint32_t out, uint32_t icap, uint32_t nhash);
void mx_jit_bump_table(mx_jit_cc_t *cc, uint32_t icap, uint32_t nhash, uint8_t *stub);
void mx_jit_pack_call(mx_jit_cc_t *cc, bool has_n, uint8_t *slow);
void mx_jit_varargs(mx_jit_cc_t *cc);
void mx_jit_copy_rets(mx_jit_cc_t *cc, mx_x64_reg_t t, uint8_t *stub);
int32_t mx_jit_slot_typed(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, uint8_t *stub);
int32_t mx_jit_slot_mixed(mx_jit_cc_t *cc, mx_x64_reg_t t, uint64_t at, mx_kind_t kind, uint8_t *stub);
void mx_jit_set_int(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_clear_int(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, uint8_t *stub);
void mx_jit_set_var(mx_jit_cc_t *cc);
mx_jit_miss_t mx_jit_set_probe(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, mx_kind_t key_kind, uint64_t lit, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub, uint32_t alt);
void mx_jit_insert_str(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_x64_reg_t k, uint64_t lit, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub);
uint8_t *mx_jit_append(mx_jit_cc_t *cc, mx_x64_reg_t t, mx_kind_t kind, const mx_code_arg_t *arg, uint8_t *stub);
void mx_jit_unpack(mx_jit_cc_t *cc);

#endif

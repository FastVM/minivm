
#pragma once

#if !defined(MX_HEADER_JIT_UNIT)
#define MX_HEADER_JIT_UNIT

#include "cc.h"

bool mx_jit_home_typed(const mx_jit_home_t *home);
bool mx_jit_home_ranged(const mx_jit_home_t *home);
const mx_jit_label_t *mx_jit_label_match(const mx_jit_cc_t *cc, const uint8_t *code, mx_jit_match_t match);
const mx_jit_label_t *mx_jit_label_of(const mx_jit_cc_t *cc, const uint8_t *code);
const mx_jit_label_t *mx_jit_label_guarded(const mx_jit_cc_t *cc, const uint8_t *code);
void mx_jit_label_guards(mx_jit_cc_t *cc, const mx_jit_label_t *label, uint8_t *fail);
void mx_jit_note_inner(mx_jit_cc_t *cc, const uint8_t *code);
uint8_t *mx_jit_inner_fail(mx_jit_cc_t *cc, uint8_t *code);
bool mx_jit_kind_at(const mx_jit_cc_t *cc, const mx_version_t *target, uint32_t abs, mx_kind_t kind);
void mx_jit_inner_facts(mx_jit_cc_t *cc, uint8_t *code);
bool mx_jit_can_stitch(const mx_jit_cc_t *cc, uint8_t *code);
bool mx_jit_reaches(const mx_ir_block_t *from, const mx_ir_block_t *to, uint32_t depth);
void mx_jit_push_pend(mx_jit_cc_t *cc, uint8_t *code, uint8_t *site);
uint32_t mx_jit_resume(mx_jit_cc_t *cc);
void mx_jit_tails(mx_jit_cc_t *cc);
void mx_jit_tail_code(mx_jit_cc_t *cc, mx_x64_t *a);
uint32_t mx_jit_continue(mx_jit_cc_t *cc, uint8_t *code);
void mx_jit_stitch_poll(mx_jit_cc_t *cc, mx_version_t *target);
bool mx_jit_has_label(const mx_jit_cc_t *cc, const uint8_t *code);
void mx_jit_back_poll(mx_jit_cc_t *cc, const mx_jit_label_t *label, mx_version_t *target);
void mx_jit_back_heat(mx_jit_cc_t *cc, const mx_jit_home_t *homes, uint32_t n, mx_version_t *target);
void mx_jit_heat_leave(mx_jit_cc_t *cc, mx_version_t *target, const uint8_t *site);
void mx_jit_stitch_heat(mx_jit_cc_t *cc, mx_version_t *target);
void mx_jit_snapshot(mx_jit_cc_t *cc);
void mx_jit_snapshot_base(mx_jit_cc_t *cc, uint32_t abs);
mx_jit_range_t mx_jit_head_range(const mx_jit_cache_t *c);
bool mx_jit_range_holds(const mx_jit_cache_t *c, const mx_jit_home_t *home);
void mx_jit_head_range_guard(mx_jit_cc_t *cc, const mx_jit_home_t *home, uint8_t *miss);
bool mx_jit_head_fact(const mx_jit_cc_t *cc, const mx_jit_cache_t *c, const mx_version_t *first, const uint64_t *live);
void mx_jit_snapshot_upvals(mx_jit_cc_t *cc);
void mx_jit_head_facts(mx_jit_cc_t *cc);
void mx_jit_head_upslot(mx_jit_cc_t *cc, const mx_jit_home_t *home);
void mx_jit_head_walk(mx_jit_cc_t *cc, const mx_jit_home_t *home);
uint8_t *mx_jit_head_miss_stub(mx_jit_cc_t *cc);
bool mx_jit_head_ready(const mx_jit_cc_t *cc);
void mx_jit_back_edge(mx_jit_cc_t *cc);
uint32_t mx_jit_stitch(mx_jit_cc_t *cc, uint8_t *code);
const uint64_t *mx_jit_live(mx_jit_cc_t *cc, mx_ir_block_t *block);
bool mx_jit_hop_quiet(mx_hop_t hop);
bool mx_jit_hop_lagless(mx_hop_t hop);
bool mx_jit_is_warm(const mx_jit_cc_t *cc, uint32_t count);
bool mx_jit_is_shared(const mx_jit_cc_t *cc, uint8_t *code);
void mx_jit_unit_count(mx_jit_cc_t *cc);
void mx_jit_unit(mx_jit_cc_t *cc);
void mx_jit_redirect(const mx_t *vm, uint8_t *old, const uint8_t *to);
void mx_jit_note_ref(const mx_jit_cc_t *cc, const void *ptr);
int mx_jit_span_cmp(const void *a, const void *b);
void mx_jit_spans_add(mx_jit_spans_t *spans, mx_unit_t *unit, mx_arena_chunk_t *chunk);
void mx_jit_pin_at(const mx_jit_spans_t *spans, mx_unit_t *owner, uintptr_t at);
void mx_jit_pin_scan(const mx_jit_spans_t *spans, mx_unit_t *owner, const uint8_t *from, const uint8_t *to);
void mx_jit_pin_refs(mx_t *vm, mx_unit_t *owner, const uint8_t *hot_from, const uint8_t *hot_to, const uint8_t *cold_from, const uint8_t *cold_to);

#endif


#pragma once

#if !defined(MX_HEADER_JIT_UNIT)
#define MX_HEADER_JIT_UNIT

#include "cc.h"

const mx_jit_label_t *mx_jit_label_of(const mx_jit_cc_t *cc, const uint8_t *code);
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
void mx_jit_snapshot(mx_jit_cc_t *cc);
bool mx_jit_head_fact(const mx_jit_cc_t *cc, const mx_jit_cache_t *c, const mx_version_t *first, const uint64_t *live);
void mx_jit_snapshot_upvals(mx_jit_cc_t *cc);
void mx_jit_head_facts(mx_jit_cc_t *cc);
uint8_t *mx_jit_head_miss_stub(mx_jit_cc_t *cc);
bool mx_jit_head_ready(const mx_jit_cc_t *cc);
void mx_jit_back_edge(mx_jit_cc_t *cc);
uint32_t mx_jit_stitch(mx_jit_cc_t *cc, uint8_t *code);
const uint64_t *mx_jit_live(mx_jit_cc_t *cc, mx_ir_block_t *block);
void mx_jit_unit(mx_jit_cc_t *cc);

#endif

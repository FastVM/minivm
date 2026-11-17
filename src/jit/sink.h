
#pragma once

#if !defined(MX_HEADER_JIT_SINK)
#define MX_HEADER_JIT_SINK

#include "cc.h"

void mx_jit_sink_new(mx_jit_cc_t *cc, uint32_t out);
bool mx_jit_pure(const mx_jit_cc_t *cc, mx_hop_t hop, mx_jit_pure_t *p);
bool mx_jit_sink_keeps(mx_jit_cc_t *cc, mx_hop_t hop);
bool mx_jit_frame_keeps(const mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_frames_flush(mx_jit_cc_t *cc);
bool mx_jit_sink_free(const mx_jit_cc_t *cc, uint32_t reg);
void mx_jit_sink_flush(mx_jit_cc_t *cc);
void mx_jit_sink_settle(mx_jit_cc_t *cc, mx_ir_block_t *block);
bool mx_jit_sink_same(const mx_jit_sink_t *a, const mx_jit_sink_t *b);
void mx_jit_sink_init(mx_jit_cc_t *cc);
uint32_t mx_jit_sink_get(mx_jit_cc_t *cc);

#endif

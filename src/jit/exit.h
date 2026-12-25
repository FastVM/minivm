
#pragma once

#if !defined(MX_HEADER_JIT_EXIT)
#define MX_HEADER_JIT_EXIT

#include "cc.h"

void mx_jit_exit_at(mx_jit_cc_t *cc, mx_x64_t *a, const uint8_t *ip);
void mx_jit_exit_to(mx_jit_cc_t *cc, mx_x64_t *a);
uint8_t *mx_jit_exit_stub(mx_jit_cc_t *cc);
uint8_t *mx_jit_miss_stub(mx_jit_cc_t *cc);
void mx_jit_stop(mx_jit_cc_t *cc);
void mx_jit_call_rt(mx_jit_cc_t *cc, mx_x64_t *a, mx_jit_slot_t slot, mx_hop_t hop);
uint8_t *mx_jit_slow_stub(mx_jit_cc_t *cc, mx_hop_t hop);
uint32_t mx_jit_hop_bytes(mx_hop_t hop);
void mx_jit_slow_join(mx_jit_cc_t *cc);
mx_jit_slot_t mx_jit_get_slot(mx_hop_t hop);
mx_jit_slot_t mx_jit_hop_slot(mx_hop_t hop);
uint8_t *mx_jit_get_stub(mx_jit_cc_t *cc, mx_hop_t hop);
void mx_jit_hop_call(mx_jit_cc_t *cc, mx_hop_t hop);

#endif

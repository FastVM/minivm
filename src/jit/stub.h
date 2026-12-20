
#pragma once

#if !defined(MX_HEADER_JIT_STUB)
#define MX_HEADER_JIT_STUB

#include "cc.h"

void mx_jit_epilogue(mx_x64_t *a);
void mx_jit_stub_probe(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_probe_int(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_copy_bytes(mx_x64_t *a);
void mx_jit_str_image(mx_x64_t *a, const mx_str_t *image);
void mx_jit_stub_strcat(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_leave(mx_x64_t *a);
void mx_jit_stub_frame(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call, mx_x64_reg_t second);
void mx_jit_stub_code(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call, bool has_base, bool is_meta_after);
void mx_jit_stub_lookup_ref(mx_jit_t *jit, mx_x64_t *a);
int32_t mx_jit_op_at(const mx_t *vm, mx_op_t op);
void mx_jit_stub_lookup(mx_t *vm, mx_x64_t *a);
void mx_jit_stub_ret_ways(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_deliver(mx_jit_t *jit, mx_x64_t *a, uint32_t want);
void mx_jit_stub_next(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_chain(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stubs(mx_t *vm);

#endif


#pragma once

#if !defined(MX_HEADER_JIT_STUB)
#define MX_HEADER_JIT_STUB

#include "cc.h"

typedef struct mx_jit_near_t mx_jit_near_t;

struct mx_jit_near_t {
    uint8_t *empty;
    uint8_t *found;
    uint8_t *hole;
    uint8_t *same_hash;
    uint8_t *full;
};

void mx_jit_epilogue(mx_x64_t *a);
void mx_jit_hash_short(mx_x64_t *a);
void mx_jit_stub_probe(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_probe_num(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t slot, mx_kind_t kind);
void mx_jit_copy_bytes(mx_x64_t *a);
void mx_jit_str_image(mx_x64_t *a, const mx_str_t *image);
void mx_jit_stub_strcat(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_bump(mx_x64_t *a, mx_x64_t *cold, int32_t bytes, uint8_t *fail);
void mx_jit_bump_by(mx_x64_t *a, mx_x64_reg_t bytes, uint8_t *fail);
uint64_t mx_jit_table_word(const mx_obj_table_t *tbl);
void mx_jit_stub_pack(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t slot, bool has_n);
void mx_jit_stub_upval(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_close(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_protect(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_leave(mx_x64_t *a);
void mx_jit_stub_frame(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call, mx_x64_reg_t second);
void mx_jit_stub_code(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call, bool has_base, bool is_meta_after);
void mx_jit_stub_lookup_ref(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t slot);
int32_t mx_jit_kind_op_at(mx_kind_t kind, mx_op_t op);
int32_t mx_jit_op_at(const mx_t *vm, mx_op_t op);
mx_jit_near_t mx_jit_probe_near(const mx_jit_layout_t *layout, mx_x64_t *a);
uint8_t *mx_jit_try_look(const mx_jit_layout_t *layout, mx_x64_t *a);
void mx_jit_note_look(mx_x64_t *a);
void mx_jit_stub_lookup_near(mx_t *vm, mx_x64_t *a, mx_obj_t handler);
void mx_jit_stub_lookup(mx_t *vm, mx_x64_t *a);
void mx_jit_stub_ret_ways(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_deliver(mx_jit_t *jit, mx_x64_t *a, uint32_t want);
void mx_jit_stub_next(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_chain(mx_jit_t *jit, mx_x64_t *a);
void mx_jit_stub_saved(mx_jit_t *jit, mx_x64_t *a, mx_jit_slot_t tramp, mx_jit_slot_t call);
void mx_jit_stubs(mx_t *vm);

#endif

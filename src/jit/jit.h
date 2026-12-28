
#pragma once

#if !defined(MX_HEADER_JIT)
#define MX_HEADER_JIT

#include "../run/hop.h"
#include "../run/run.h"
#include "../value/table.h"

#define MX_JIT_KEY_REST UINT64_C(0xffff)
#define MX_JIT_COLD_OFFSET ((size_t)1 << 27)
#define MX_JIT_HOT_ALIGN ((uintptr_t)4096)

void mx_jit_init(mx_t *vm, mx_vm_opts_t opts);
mx_hop_t mx_jit_hop_of(const mx_t *vm, uintptr_t word);
void mx_jit_free(mx_t *vm);
void mx_jit_release(mx_t *vm, mx_unit_t *unit);
bool mx_jit_compile(mx_t *vm, mx_version_t *rb);
void mx_jit_recompile(mx_t *vm, mx_version_t *rb);
void mx_jit_revert(mx_t *vm, mx_version_t *rb);
void mx_jit_save_head(const mx_t *vm, mx_version_t *rb);
void mx_jit_widen(mx_t *vm, mx_version_t *rb);

void mx_jit_rt_hop(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_hop_t hop);
bool mx_jit_rt_cmp(mx_t *vm, mx_val_t *base, const uint8_t *ip, mx_hop_t hop);
bool mx_jit_rt_replace(mx_t *vm, mx_obj_t t, mx_obj_t k, mx_obj_t v);
bool mx_jit_rt_set(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_hop_t hop);
uint8_t *mx_jit_rt_deliver_at(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_obj_t v);
uint8_t *mx_jit_rt_value(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_kind_t kind, mx_val_t val, mx_version_t *first);
uint8_t *mx_jit_rt_field(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_obj_table_t *tbl, mx_obj_t key, const mx_table_slot_t *own, mx_version_t *first);
uint8_t *mx_jit_rt_found(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_run_found_t *got, mx_version_t *first);
void mx_jit_rt_miss(mx_t *vm, mx_version_t *first);
uint8_t *mx_jit_rt_get_sk(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first);
uint8_t *mx_jit_rt_get_ir(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first);
uint8_t *mx_jit_rt_get_ik(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first);
uint8_t *mx_jit_rt_get_var(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first);
uint8_t *mx_jit_rt_get_method(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first);
uint8_t *mx_jit_rt_get_upval(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *first);
void mx_jit_rt_table_new(mx_t *vm, mx_val_t *base, uint8_t *ip);
bool mx_jit_rt_concat(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_hop_t hop);
void mx_jit_rt_closure(mx_t *vm, mx_val_t *base, uint8_t *ip);
void mx_jit_rt_note_seen(mx_kind_t *seen, mx_kind_t kind);
bool mx_jit_rt_eq_str(mx_t *vm, mx_str_t *x, mx_str_t *y);
mx_val_t mx_jit_rt_slice(mx_t *vm, mx_val_t s, int64_t first, int64_t last);
uint8_t *mx_jit_rt_call_fast(mx_t *vm, mx_val_t *base, uint8_t *ip);
uint8_t *mx_jit_rt_multi(mx_t *vm, const mx_resume_t *rec, const mx_obj_t *vals, uint32_t n);
uint8_t *mx_jit_rt_deliver(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_obj_t *vals);
uint8_t *mx_jit_rt_deliver_n(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_obj_t *vals, uint32_t got, bool is_resumed);
mx_jit_exit_t mx_jit_rt_ffi(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb) __attribute__((noinline));
mx_jit_exit_t mx_jit_rt_pcall(mx_t *vm, mx_thread_t *th, uint32_t cw, const mx_obj_t *args, uint32_t total);
mx_jit_exit_t mx_jit_rt_ffi_after(mx_t *vm, uint32_t boff, uint8_t *ip, mx_version_t *rb);
mx_jit_exit_t mx_jit_rt_return(mx_t *vm, mx_val_t *base, const uint8_t *ip, mx_hop_t hop);
mx_jit_exit_t mx_jit_rt_return_protect(mx_t *vm, mx_val_t *base, const uint8_t *ip, mx_hop_t hop);
mx_jit_exit_t mx_jit_rt_switch(mx_t *vm, uint32_t cw);
mx_jit_exit_t mx_jit_rt_pending_call(mx_t *vm, uint32_t cw, uint32_t boff);
mx_jit_exit_t mx_jit_rt_coro(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb);
mx_jit_exit_t mx_jit_rt_return_vals(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_obj_t *vals);
mx_jit_exit_t mx_jit_rt_call_lua(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb);
bool mx_jit_rt_is_arith(mx_op_t op);
uint8_t *mx_jit_rt_meta_pure(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, mx_op_t mop, mx_obj_t a, mx_obj_t b);
mx_jit_exit_t mx_jit_rt_meta(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb);
mx_jit_exit_t mx_jit_rt_tailcall_lua(mx_t *vm, mx_val_t *base, uint8_t *ip, mx_version_t *rb);
uint8_t *mx_jit_rt_cell(mx_t *vm, mx_val_t *base, uint8_t *ip);
bool mx_jit_rt_unpack(mx_t *vm, mx_val_t *base, uint8_t *ip);
void mx_jit_rt_head_miss(mx_t *vm, mx_version_t *rb);
void mx_jit_rt_retune(mx_t *vm, mx_version_t *rb, mx_code_hot_t *hot, mx_kind_t kind, const mx_resume_t *rec);
uint8_t *mx_jit_rt_link(mx_t *vm, mx_code_edge_t *edge, uint32_t site, uint32_t info, mx_version_t *rb, mx_version_t *first);

#endif

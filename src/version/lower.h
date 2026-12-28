
#pragma once

#if !defined(MX_HEADER_VERSION_LOWER)
#define MX_HEADER_VERSION_LOWER

#include "version.h"
#include "../run/hop.h"
#include "../value/kind.h"

#define MX_LOWER_CHAIN_MAX 16

typedef uint8_t mx_lower_step_t;
enum {
    MX_LOWER_STEP_FINISH,
    MX_LOWER_STEP_CHAIN,
};

typedef struct mx_lower_t mx_lower_t;
typedef struct mx_lower_snap_t mx_lower_snap_t;

struct mx_lower_snap_t {
    const mx_kind_t *kinds;
    uint32_t nkinds;
};

struct mx_lower_t {
    mx_t *vm;
    mx_version_t *rb;
    mx_kind_t *types;
    bool *fresh;
    mx_ir_block_t *block;
    mx_ir_block_t *visited[MX_LOWER_CHAIN_MAX];
    uint8_t *start;
    uint8_t *w;
    uint8_t *end;
    uint8_t *last_at;
    const mx_kind_t *snap;
    mx_arena_mark_t mark;
    mx_lower_recs_t recs;
    mx_lower_fixups_t refs;
    uint32_t nvisited;
    uint32_t nsnap;
    uint32_t nregs;
    uint32_t kslot;
    uint32_t frame;
    uint32_t at;
    uint32_t next_at;
    uint32_t site;
    bool is_hooked: 1;
    bool needs_call_hook: 1;
};

void mx_lower_reserve(mx_lower_t *l, size_t n);

static inline void mx_lower_put(mx_lower_t *l, const void *bytes, size_t n) {
    if (l->w + n > l->end) {
        mx_lower_reserve(l, n);
    }
    memcpy(l->w, bytes, n);
    l->w += n;
}

static inline void mx_lower_op(mx_lower_t *l, const void *op, size_t n) {
    if (l->w + n > l->end) {
        mx_lower_reserve(l, n);
    }
    l->last_at = l->w;
    mx_lower_put(l, op, n);
}

void *mx_lower_label(mx_lower_t *l, mx_hop_t hop);
mx_kind_t mx_lower_kind(mx_lower_t *l, mx_ir_arg_t arg);
mx_code_arg_t mx_lower_arg(mx_lower_t *l, mx_ir_arg_t arg);
mx_code_hot_t mx_lower_hot(void);
void mx_lower_move_i(mx_lower_t *l, uint32_t out, mx_obj_t v);
void mx_lower_write(mx_lower_t *l, uint32_t out, mx_kind_t kind);
mx_lower_snap_t mx_lower_snapshot(mx_lower_t *l);
mx_resume_t *mx_lower_rec(mx_lower_t *l, mx_resume_t init);
bool mx_lower_has_cell(mx_lower_t *l, uint32_t out, uint32_t count);
uint32_t mx_lower_rec_index(const mx_lower_t *l, const mx_resume_t *rec);
void mx_lower_fixup_push(mx_lower_fixups_t *fixups, uint32_t rec, size_t at);
void mx_lower_rec_at(mx_lower_t *l, mx_resume_t *rec, size_t off);
mx_code_void_t mx_lower_void(mx_lower_t *l);
uint32_t mx_lower_unknown_reg(mx_lower_t *l, mx_ir_arg_t *args, uint32_t n);
void mx_lower_cell(mx_lower_t *l, uint32_t reg);
void mx_lower_hook(mx_lower_t *l, mx_hook_event_t event);
void mx_lower_hook_step(mx_lower_t *l);
mx_op_t mx_lower_op_of(mx_ir_instr_opcode_t op);
void mx_lower_meta_op(mx_lower_t *l, mx_op_t op, mx_ir_op_t *in, uint32_t nargs);
mx_kind_t mx_lower_arith_kind(mx_ir_instr_opcode_t op, mx_kind_t a, mx_kind_t b);
mx_hop_t mx_lower_binop_hop(mx_ir_instr_opcode_t op, mx_kind_t want);
mx_ir_arg_t mx_lower_as_float(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch);
void mx_lower_arith(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t want);
bool mx_lower_is_pow2(mx_ir_arg_t arg);
bool mx_lower_has_inverse(mx_ir_arg_t arg);
void mx_lower_arith_mixed(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t want);
void mx_lower_fuse_to_f64(mx_lower_t *l, size_t conv_at, size_t op_at);
mx_obj_t mx_lower_lit_string(mx_lower_t *l, mx_obj_t v);
mx_ir_arg_t mx_lower_to_string(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch);
bool mx_lower_is_int_reg(mx_lower_t *l, mx_ir_arg_t arg);
void mx_lower_concat(mx_lower_t *l, mx_ir_op_t *in);
bool mx_lower_needs_meta(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t a, mx_kind_t b);
void mx_lower_closure(mx_lower_t *l, mx_ir_op_t *in);
void mx_lower_instr(mx_lower_t *l, mx_ir_op_t *in);
void mx_lower_goto(mx_lower_t *l, mx_ir_block_t *target);
void mx_lower_cmp_rr(mx_lower_t *l, mx_hop_t hop, mx_ir_term_t *br, uint32_t a, uint32_t b);
void mx_lower_cmp_ri(mx_lower_t *l, mx_hop_t hop, mx_ir_term_t *br, uint32_t a, uint64_t imm);
mx_ir_arg_t mx_lower_lit_reg(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch);
void mx_lower_cmp_form(mx_lower_t *l, mx_hop_t rr, mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b);
void mx_lower_meta_cmp(mx_lower_t *l, mx_ir_term_t *br, mx_op_t op, mx_ir_arg_t a, mx_ir_arg_t b);
mx_ir_arg_t mx_lower_exact_float(mx_ir_arg_t arg);
void mx_lower_compare(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b);
void mx_lower_args(mx_lower_t *l, mx_ir_arg_t *args, uint32_t from, uint32_t nargs);
void mx_lower_close_all(mx_lower_t *l);
void mx_lower_call(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t *args, uint32_t nargs);
void mx_lower_return(mx_lower_t *l, mx_ir_arg_t *args, uint32_t nargs);
void mx_lower_table_get(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t *args);
void mx_lower_branch(mx_lower_t *l, mx_ir_term_t *br, mx_ir_branch_args_t *decoded);
bool mx_lower_is_jump(const mx_ir_block_t *block);
mx_ir_block_t *mx_lower_thread(mx_ir_block_t *target);
bool mx_lower_chain(mx_lower_t *l, mx_ir_block_t *target);
bool mx_lower_guard(mx_lower_t *l, mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
bool mx_lower_is_idle_close(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
mx_ir_block_t *mx_lower_fixed_target(mx_lower_t *l, mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
size_t mx_lower_last_off(const mx_lower_t *l);
void mx_lower_try_fuse(mx_lower_t *l, size_t prev_at, size_t br_at);
void mx_lower_finish(mx_lower_t *l);
mx_lower_step_t mx_lower_block(mx_lower_t *l);
void mx_lower_version(mx_t *vm, mx_version_t *rb);

#endif

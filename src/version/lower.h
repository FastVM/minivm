
#pragma once

#if !defined(MX_HEADER_VERSION_LOWER)
#define MX_HEADER_VERSION_LOWER

#include "version.h"
#include "../run/hop.h"
#include "../value/kind.h"

#define MX_LOWER_CHAIN_MAX 16
#define MX_LOWER_MATCH_MAX 32
#define MX_LOWER_ROOM ((size_t)1024)
#define MX_LOWER_ROOM_MIN ((size_t)256)

typedef uint8_t mx_lower_step_t;
enum {
    MX_LOWER_STEP_FINISH,
    MX_LOWER_STEP_CHAIN,
};

typedef struct mx_lower_snap_t mx_lower_snap_t;
typedef struct mx_lower_rec_t mx_lower_rec_t;

struct mx_lower_snap_t {
    const mx_kind_t *kinds;
    uint32_t nkinds;
};

struct mx_lower_rec_t {
    uint32_t want;
    uint32_t resume_at;
    uint16_t out;
    mx_resume_kind_t kind;
    mx_op_t meta;
    bool has_cell_out: 1;
    bool is_meta: 1;
};

_Static_assert(sizeof(mx_lower_rec_t) <= 2 * sizeof(uint64_t), "the description of a resume record is passed in registers");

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
    uint32_t nvisited;
    uint32_t nsnap;
    uint32_t nregs;
    uint32_t kslot;
    uint32_t frame;
    uint32_t at;
    uint32_t next_at;
    uint32_t site;
    size_t seam_at;
    bool is_hooked: 1;
    bool needs_call_hook: 1;
    bool is_filling: 1;
    bool has_failed: 1;
    bool is_last: 1;
    bool is_direct: 1;
    bool is_snap_stale: 1;
    bool has_fresh: 1;
    mx_ir_branch_args_t decoded;
};

void mx_lower_reserve(mx_lower_t *l, size_t n);
void mx_lower_reserve_scratch(mx_lower_t *l, size_t n);
void mx_lower_detach(mx_lower_t *l, size_t n);
bool mx_lower_open(mx_lower_t *l);
void mx_lower_close_room(mx_lower_t *l);

static inline __attribute__((always_inline)) void mx_lower_put(mx_lower_t *l, const void *bytes, size_t n) {
    if (l->w + n > l->end) {
        mx_lower_reserve(l, n);
    }
    memcpy(l->w, bytes, n);
    l->w += n;
}

static inline __attribute__((always_inline)) void *mx_lower_take(mx_lower_t *l, size_t n) {
    if (l->w + n > l->end) {
        mx_lower_reserve(l, n);
    }
    l->last_at = l->w;
    l->w += n;
    return l->last_at;
}

#define MX_LOWER_OP(l, op) \
    do { \
        __typeof__(op) *op_made = mx_lower_take((l), sizeof(op)); \
        *op_made = (op); \
    } while (0)

void mx_lower_fresh_clear(mx_lower_t *l);
void *mx_lower_label(mx_lower_t *l, mx_hop_t hop);
mx_kind_t mx_lower_kind(mx_lower_t *l, mx_ir_arg_t arg);
mx_code_arg_t mx_lower_arg(mx_lower_t *l, mx_ir_arg_t arg);
mx_code_hot_t mx_lower_hot(void);
void mx_lower_move_i(mx_lower_t *l, uint32_t out, mx_obj_t v);
void mx_lower_write(mx_lower_t *l, uint32_t out, mx_kind_t kind);
mx_lower_snap_t mx_lower_snapshot(mx_lower_t *l);
const mx_resume_t *mx_lower_rec(mx_lower_t *l, mx_lower_rec_t init);
mx_resume_t *mx_lower_rec_new(mx_lower_t *l, mx_lower_rec_t init);
bool mx_lower_has_cell(mx_lower_t *l, uint32_t out, uint32_t count);
void mx_lower_late(mx_lower_t *l, mx_lower_rec_t init, size_t off);
uint8_t *mx_lower_made(const mx_lower_t *l);
void mx_lower_void(mx_lower_t *l, size_t off, size_t bytes);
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
bool mx_lower_is_mod_pow2(const mx_lower_t *l, const mx_ir_op_t *in, mx_kind_t want);
bool mx_lower_has_inverse(mx_ir_arg_t arg);
void mx_lower_arith_mixed(mx_lower_t *l, mx_ir_op_t *in, mx_kind_t want);
void mx_lower_fuse_to_f64(mx_lower_t *l, size_t conv_at, size_t op_at);
bool mx_lower_is_shift(const mx_ir_op_t *in, mx_kind_t want);
void mx_lower_shift(mx_lower_t *l, const mx_ir_op_t *in);
void mx_lower_fuse_shift(mx_lower_t *l, size_t shift_at, size_t op_at);
void mx_lower_fuse_pow(mx_lower_t *l, size_t add_at, size_t op_at);
void mx_lower_fuse_mul(mx_lower_t *l, size_t mul_at, size_t op_at);
mx_obj_t mx_lower_lit_string(mx_lower_t *l, mx_obj_t v);
mx_ir_arg_t mx_lower_to_string(mx_lower_t *l, mx_ir_arg_t arg, uint32_t scratch);
bool mx_lower_is_int_reg(mx_lower_t *l, mx_ir_arg_t arg);
void mx_lower_concat(mx_lower_t *l, mx_ir_op_t *in);
void mx_lower_fuse_concat(mx_lower_t *l, size_t inner_at, size_t left_at, size_t op_at);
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
void *mx_lower_take_get(mx_lower_t *l, size_t full, size_t plain);
void mx_lower_put_ways(mx_lower_t *l);
void mx_lower_table_get(mx_lower_t *l, mx_ir_term_t *br, mx_ir_arg_t *args);
void mx_lower_branch(mx_lower_t *l, mx_ir_term_t *br, mx_ir_branch_args_t *decoded);
bool mx_lower_is_jump(const mx_ir_block_t *block);
mx_ir_block_t *mx_lower_thread(mx_ir_block_t *target);
bool mx_lower_chain(mx_lower_t *l, mx_ir_block_t *target);
mx_kind_t mx_lower_guard_kind(const mx_lower_t *l, uint32_t index);
bool mx_lower_guard(mx_lower_t *l, mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
bool mx_lower_is_bare(const mx_ir_block_t *block);
bool mx_lower_is_read(const mx_ir_block_t *block, uint32_t reg);
mx_code_exit_t mx_lower_exit(mx_lower_t *l, mx_ir_block_t *target);
bool mx_lower_step(mx_lower_t *l, const mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b);
bool mx_lower_test(mx_lower_t *l, const mx_ir_term_t *get, const mx_ir_branch_args_t *decoded);
bool mx_lower_is_idle_close(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
bool mx_lower_is_unit_step(mx_ir_arg_t arg);
bool mx_lower_is_idle_prep(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
void mx_lower_prep(mx_lower_t *l, const mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
mx_ir_block_t *mx_lower_fixed_target(mx_lower_t *l, mx_ir_term_t *br, const mx_ir_branch_args_t *decoded);
size_t mx_lower_last_off(const mx_lower_t *l);
void mx_lower_try_fuse(mx_lower_t *l, size_t prev_at, size_t br_at);
void mx_lower_outs(mx_lower_t *l);
void mx_lower_finish(mx_lower_t *l);
void mx_lower_finish_new(mx_lower_t *l);
void mx_lower_finish_more(mx_lower_t *l);
bool mx_lower_has_cells(const mx_lower_t *l);
bool mx_lower_match(mx_lower_t *l, const mx_ir_term_t *br, mx_ir_arg_t a, mx_ir_arg_t b);
bool mx_lower_is_text(mx_ir_arg_t arg);
void mx_lower_fuse_guard(mx_lower_t *l, size_t prev_at, size_t op_at);
bool mx_lower_seam(mx_lower_t *l, uint32_t out, const mx_kind_t *kinds, uint32_t n);
bool mx_lower_reseam(mx_lower_t *l, const mx_ir_term_t *br);
uint8_t *mx_lower_extend(mx_t *vm, mx_version_t *rb, const uint8_t *at, const mx_resume_t *rec, const mx_kind_t *kinds, uint32_t n, bool is_resumed);
mx_lower_step_t mx_lower_block(mx_lower_t *l);
void mx_lower_version(mx_t *vm, mx_version_t *rb);
const mx_resume_t *mx_lower_late_rec(mx_t *vm, mx_version_t *rb, const uint8_t *at) __attribute__((noinline));
void mx_lower_run(mx_t *vm, mx_version_t *rb, bool is_filling);

#endif

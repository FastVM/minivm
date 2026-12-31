
#pragma once

#if !defined(MX_HEADER_JIT_OPT)
#define MX_HEADER_JIT_OPT

#include "cc.h"

#define MX_OPT_VALS 3072
#define MX_OPT_BUCKETS 1024
#define MX_OPT_BLOCKS 192
#define MX_OPT_PREDS 12
#define MX_OPT_REGS 192
#define MX_OPT_CLASSES 32
#define MX_OPT_FRAMES 32
#define MX_OPT_SLOT_MAX (UINT32_C(1) << 24)
#define MX_OPT_TARGETS 2
#define MX_OPT_OBJS 192
#define MX_OPT_MAKES 2048
#define MX_OPT_MAKES_SNAP 16
#define MX_OPT_MAKE_REGS 12
#define MX_OPT_IMAGE_WORDS ((MX_TABLE_SHORT_SIZE + sizeof(mx_table_entry_t) * MX_TABLE_SNUG_CAP) / sizeof(uint64_t))
#define MX_OPT_METAS 16
#define MX_OPT_HELD 24
#define MX_OPT_PARTS 5
#define MX_OPT_FIELDS 96
#define MX_OPT_ATTEMPTS 16
#define MX_OPT_KINDS 2
#define MX_OPT_FORKS 6
#define MX_OPT_FORK_SIZE 6
#define MX_OPT_FORK_BLOCKS 48
#define MX_OPT_LEARNS 48
#define MX_OPT_ITEM_OBJ (UINT32_C(1) << 16)
#define MX_OPT_ITEM_DEEP (MX_OPT_ITEM_OBJ - 1)
#define MX_OPT_ARGS 8
#define MX_OPT_USES 16
#define MX_OPT_SNAPS 1024
#define MX_OPT_ITEMS 32768
#define MX_OPT_PHI_ARGS 8192
#define MX_OPT_STEPS 2048
#define MX_OPT_POINTS 4096
#define MX_OPT_NGPR 11
#define MX_OPT_READS 7
#define MX_OPT_ZERO_EXP (DBL_MIN_EXP - 2 * DBL_MANT_DIG)
#define MX_OPT_SAVES_G (MX_X64_R11 + 1)
#define MX_OPT_SPILLS 128
#if !defined(MX_OPT_MISSES)
#define MX_OPT_MISSES 64
#endif
#if !defined(MX_OPT_MISS_NS)
#define MX_OPT_MISS_NS UINT64_C(20000)
#endif
#if !defined(MX_OPT_WASTE_NS)
#define MX_OPT_WASTE_NS UINT64_C(50)
#endif
#if !defined(MX_OPT_FAR)
#define MX_OPT_FAR 256
#endif
#define MX_OPT_ENTRIES 16
#define MX_OPT_THRASH_NS UINT64_C(1500)
#define MX_OPT_TEST_DEPTH 8
#define MX_OPT_SAMPLES 2
#define MX_OPT_TRIES 6
#define MX_OPT_HEAT 200
#define MX_OPT_SIZES 4
#define MX_OPT_PICKS 2
#define MX_OPT_PICK_SKEW 4096
#define MX_OPT_FLIPS 3
#define MX_OPT_ROUNDS 3
#define MX_OPT_WORK_MIN 16
#define MX_OPT_SHARE 6
#define MX_OPT_POKES 8
#define MX_OPT_WAIT 16
#define MX_OPT_WAIT_BITS 3
_Static_assert((MX_OPT_WAIT << (MX_OPT_WAIT_BITS * (MX_OPT_ROUNDS - 1))) <= UINT16_MAX, "the longest wait fits opt_wait");
#define MX_OPT_LANES 4
#define MX_OPT_WIDE_SKIPS 8
#define MX_OPT_BODY 128
#define MX_OPT_SUMS 4
#define MX_OPT_NO_LANE 0xff
#define MX_OPT_LANE_BITS 64
#define MX_OPT_INDEX_BITS 25
#define MX_OPT_MUL_BITS 30
#define MX_OPT_CVT_BITS 50
#define MX_OPT_BITS_DEPTH 4
#define MX_OPT_OBJ_AT (MX_OPT_SPILLS + MX_OPT_REGS)
_Static_assert(MX_OPT_OBJ_AT + MX_OPT_PARTS * MX_OPT_MAKES_SNAP <= MX_JIT_SPILL_WORDS, "spilled values, exit copies and the parts of built tables fit the spill area");
#define MX_OPT_SPAN_MAX (INT64_C(1) << 40)
#define MX_OPT_SLOPE_MAX (INT64_C(1) << 16)
#define MX_OPT_MASK_MAX (INT64_C(1) << 20)
#define MX_OPT_EXIT UINT32_MAX
#define MX_OPT_REG_WORDS (MX_OPT_REGS / 64)
#define MX_OPT_U32 ((uint64_t)UINT32_MAX)
#define MX_OPT_RETS 3
#define MX_OPT_EXACT_MAX (INT64_C(1) << 53)
#define MX_OPT_SMALL_MAX (INT64_C(1) << 61)

typedef uint8_t mx_opt_op_t;
enum {
    MX_OPT_OP_NONE,
    MX_OPT_OP_PARAM,
    MX_OPT_OP_CONST,
    MX_OPT_OP_PHI,
    MX_OPT_OP_ADD,
    MX_OPT_OP_SUB,
    MX_OPT_OP_MUL,
    MX_OPT_OP_AND,
    MX_OPT_OP_OR,
    MX_OPT_OP_XOR,
    MX_OPT_OP_SHL,
    MX_OPT_OP_SHR,
    MX_OPT_OP_ROR32,
    MX_OPT_OP_NEG,
    MX_OPT_OP_NOT,
    MX_OPT_OP_ABS,
    MX_OPT_OP_DIVC,
    MX_OPT_OP_MODC,
    MX_OPT_OP_DIV,
    MX_OPT_OP_MOD,
    MX_OPT_OP_SELECT,
    MX_OPT_OP_FADD,
    MX_OPT_OP_FSUB,
    MX_OPT_OP_FMUL,
    MX_OPT_OP_FDIV,
    MX_OPT_OP_FNEG,
    MX_OPT_OP_FABS,
    MX_OPT_OP_FSQRT,
    MX_OPT_OP_I2F,
    MX_OPT_OP_FFLOOR,
    MX_OPT_OP_FMODP,
    MX_OPT_OP_FCALL,
    MX_OPT_OP_ABASE,
    MX_OPT_OP_ALEN,
    MX_OPT_OP_TLEN,
    MX_OPT_OP_SLEN,
    MX_OPT_OP_SBUF,
    MX_OPT_OP_CBLOCK,
    MX_OPT_OP_TMETA,
    MX_OPT_OP_UVALUE,
    MX_OPT_OP_UKIND,
    MX_OPT_OP_ONLY,
    MX_OPT_OP_ALOAD,
    MX_OPT_OP_SLOAD,
    MX_OPT_OP_BLOAD,
    MX_OPT_OP_KLOAD,
    MX_OPT_OP_ASTORE,
    MX_OPT_OP_SSTORE,
    MX_OPT_OP_APPEND,
    MX_OPT_OP_USTORE,
    MX_OPT_OP_BARRIER,
    MX_OPT_OP_UPVAL,
    MX_OPT_OP_GNUM,
    MX_OPT_OP_ENTRIES,
    MX_OPT_OP_GROOM,
    MX_OPT_OP_GSLOT,
    MX_OPT_OP_GINDEX,
    MX_OPT_OP_GCHAR,
    MX_OPT_OP_GFLOOR,
    MX_OPT_OP_GWHOLE,
    MX_OPT_OP_GMETHODS,
    MX_OPT_OP_GMATH,
    MX_OPT_OP_GCHAIN,
    MX_OPT_OP_GSTD,
    MX_OPT_OP_GPAIR,
    MX_OPT_OP_GWAY,
    MX_OPT_OP_GNOGC,
    MX_OPT_OP_GCMP,
    MX_OPT_OP_GAKIND,
    MX_OPT_OP_GMETA,
    MX_OPT_OP_GMIXED,
    MX_OPT_OP_GELEM,
    MX_OPT_OP_GKEY,
    MX_OPT_OP_GFLAT,
    MX_OPT_OP_GINTERN,
    MX_OPT_OP_GNOHASH,
    MX_OPT_OP_GABSENT,
    MX_OPT_OP_GCLEAR,
    MX_OPT_OP_GDEEP,
    MX_OPT_OP_GFUNC,
    MX_OPT_OP_MEMORY,
    MX_OPT_OP_OBJ,
    MX_OPT_OP_COUNT,
};

typedef uint8_t mx_opt_part_t;
enum {
    MX_OPT_PART_WHOLE,
    MX_OPT_PART_VAL,
    MX_OPT_PART_META = MX_OPT_PART_VAL + MX_TABLE_SNUG_FIELDS,
    MX_OPT_PART_REAL,
};

_Static_assert(MX_OPT_PART_REAL == MX_OPT_PARTS, "every field of a snug table is a part");

typedef uint8_t mx_opt_number_t;
enum {
    MX_OPT_NUMBER_ENTRY,
    MX_OPT_NUMBER_PAIR,
    MX_OPT_NUMBER_TYPED,
};

typedef uint8_t mx_opt_term_t;
enum {
    MX_OPT_TERM_STOP,
    MX_OPT_TERM_JUMP,
    MX_OPT_TERM_BR,
    MX_OPT_TERM_FLT,
    MX_OPT_TERM_FLE,
    MX_OPT_TERM_FEQ,
};

typedef uint8_t mx_opt_place_t;
enum {
    MX_OPT_PLACE_NONE,
    MX_OPT_PLACE_G,
    MX_OPT_PLACE_X,
    MX_OPT_PLACE_SPILL,
    MX_OPT_PLACE_HOME,
    MX_OPT_PLACE_REMAT,
    MX_OPT_PLACE_CELL,
};

typedef uint8_t mx_opt_role_t;
enum {
    MX_OPT_ROLE_NONE,
    MX_OPT_ROLE_SKIP,
    MX_OPT_ROLE_INDEX,
    MX_OPT_ROLE_LANE,
    MX_OPT_ROLE_STORE,
    MX_OPT_ROLE_SUM,
};

typedef uint8_t mx_opt_pace_t;
enum {
    MX_OPT_PACE_RARE,
    MX_OPT_PACE_OFTEN,
    MX_OPT_PACE_THRASH,
    MX_OPT_PACE_WASTE,
};

typedef uint8_t mx_opt_fn_id_t;
enum {
    MX_OPT_FN_SIN,
    MX_OPT_FN_COS,
    MX_OPT_FN_TAN,
    MX_OPT_FN_ASIN,
    MX_OPT_FN_ACOS,
    MX_OPT_FN_ATAN,
    MX_OPT_FN_EXP,
    MX_OPT_FN_LOG,
    MX_OPT_FN_SQRT,
    MX_OPT_FN_COUNT,
};

typedef double mx_opt_math_t(double a, double b);
typedef double mx_opt_unary_t(double a);

typedef struct mx_opt_fn_t mx_opt_fn_t;
typedef struct mx_opt_far_t mx_opt_far_t;
typedef struct mx_opt_out_t mx_opt_out_t;
typedef struct mx_opt_site_t mx_opt_site_t;
typedef struct mx_opt_val_t mx_opt_val_t;
typedef struct mx_opt_list_t mx_opt_list_t;
typedef struct mx_opt_frame_t mx_opt_frame_t;
typedef struct mx_opt_block_t mx_opt_block_t;
typedef struct mx_opt_snap_t mx_opt_snap_t;
typedef struct mx_opt_item_t mx_opt_item_t;
typedef struct mx_opt_succ_t mx_opt_succ_t;
typedef struct mx_opt_succs_t mx_opt_succs_t;
typedef struct mx_opt_place_of_t mx_opt_place_of_t;
typedef struct mx_opt_targets_t mx_opt_targets_t;
typedef struct mx_opt_obj_t mx_opt_obj_t;
typedef struct mx_opt_make_t mx_opt_make_t;
typedef struct mx_opt_image_t mx_opt_image_t;
typedef struct mx_opt_meta_t mx_opt_meta_t;
typedef struct mx_opt_call_t mx_opt_call_t;
typedef struct mx_opt_field_t mx_opt_field_t;
typedef struct mx_opt_step_t mx_opt_step_t;
typedef struct mx_opt_class_t mx_opt_class_t;
typedef struct mx_opt_state_t mx_opt_state_t;
typedef struct mx_opt_elem_t mx_opt_elem_t;
typedef struct mx_opt_index_t mx_opt_index_t;
typedef struct mx_opt_range_t mx_opt_range_t;
typedef struct mx_opt_iv_t mx_opt_iv_t;
typedef struct mx_opt_slope_t mx_opt_slope_t;
typedef struct mx_opt_loc_t mx_opt_loc_t;
typedef struct mx_opt_exit_t mx_opt_exit_t;
typedef struct mx_opt_recip_t mx_opt_recip_t;
typedef struct mx_opt_mem_t mx_opt_mem_t;
typedef struct mx_opt_diamond_t mx_opt_diamond_t;
typedef struct mx_opt_fork_t mx_opt_fork_t;
typedef struct mx_opt_twin_t mx_opt_twin_t;
typedef struct mx_opt_sum_t mx_opt_sum_t;
typedef struct mx_opt_wide_t mx_opt_wide_t;
typedef struct mx_opt_move_t mx_opt_move_t;
typedef struct mx_opt_touch_t mx_opt_touch_t;

struct mx_opt_fn_t {
    mx_ffi_t *ffi;
    mx_ffi_fast_t *fast;
    mx_opt_unary_t *unary;
    mx_opt_math_t *fn;
};

extern const mx_opt_fn_t mx_opt_fns[MX_OPT_FN_COUNT];
extern const uint64_t mx_opt_iota[MX_OPT_LANES];

struct mx_opt_note_t {
    uint8_t *ip;
    const mx_ir_block_t *block;
    uint64_t path;
    uint64_t key;
    mx_opt_note_t *next;
    uint32_t slot;
    uint32_t group;
    int32_t disp;
    int32_t limit;
    mx_kind_t kind;
    mx_opt_op_t op;
};

struct mx_opt_far_t {
    uint8_t *site;
    uint8_t *end;
    int32_t at;
    mx_x64_reg_t d;
    mx_x64_reg_t t;
};

struct mx_opt_out_t {
    mx_version_t *rb;
    uint8_t *code;
    uint32_t ip;
    bool is_hoisted: 1;
};

struct mx_opt_site_t {
    mx_ir_block_t *block;
    const mx_kind_t *kinds;
    uint32_t nkinds;
    uint32_t at;
    bool has_nil: 1;
    bool is_ok: 1;
};

struct mx_opt_val_t {
    uint64_t imm;
    uint64_t top;
    const mx_ir_block_t *site;
    uint32_t frame;
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    uint32_t memory;
    uint32_t block;
    uint32_t maker;
    uint32_t snap;
    uint32_t same;
    uint32_t extra;
    uint32_t extra_point;
    uint32_t next;
    uint32_t bound;
    mx_kind_t kind;
    mx_opt_op_t op;
    mx_x64_cc_t cc;
    mx_opt_number_t form;
    bool is_live: 1;
    bool is_u32: 1;
    bool is_full: 1;
    bool is_zext: 1;
    bool is_folded: 1;
    bool is_listed: 1;
    bool is_pinned: 1;
    bool is_ranked: 1;
};

struct mx_opt_list_t {
    uint32_t *ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_opt_succ_t {
    uint8_t *code;
    mx_code_edge_t *edge;
    uint32_t frame;
    mx_kind_t kind;
    uint8_t way;
    bool is_sure: 1;
    bool is_elem: 1;
    bool is_out: 1;
    bool is_deep: 1;
};

struct mx_opt_place_of_t {
    uint32_t base;
    uint32_t guard;
    uint32_t slot;
};

struct mx_opt_targets_t {
    uint8_t *codes[MX_OPT_TARGETS];
    uint32_t n;
};

struct mx_opt_succs_t {
    mx_opt_succ_t at[2];
    uint32_t n;
    mx_kind_t kind;
};

struct mx_opt_frame_t {
    mx_version_t *rb;
    const mx_resume_t *rec;
    const uint8_t *ip;
    uint64_t live[MX_OPT_REG_WORDS];
    uint64_t path;
    uint32_t parent;
    uint32_t off;
    bool is_tail: 1;
    bool is_pair: 1;
    bool is_only: 1;
};

struct mx_opt_call_t {
    const uint8_t *ip;
    const mx_resume_t *rec;
    uint32_t n;
    bool is_tail: 1;
};

struct mx_opt_obj_t {
    uint64_t keys[MX_TABLE_SNUG_FIELDS];
    mx_kind_t kinds[MX_TABLE_SNUG_FIELDS];
    uint32_t vals[MX_TABLE_SNUG_FIELDS];
    uint32_t meta;
    uint32_t real;
    uint32_t n;
    uint32_t site;
};

struct mx_opt_make_t {
    uint64_t keys[MX_TABLE_SNUG_FIELDS];
    mx_kind_t kinds[MX_TABLE_SNUG_FIELDS];
    uint32_t n;
    uint32_t obj;
    uint32_t at;
    uint32_t nregs;
    uint32_t regs[MX_OPT_MAKE_REGS];
};

struct mx_opt_image_t {
    uint64_t words[MX_OPT_IMAGE_WORDS];
    uint32_t vals[MX_TABLE_SNUG_FIELDS];
    uint32_t bytes;
    uint32_t n;
    uint32_t at;
    uint32_t nregs;
    uint32_t regs[MX_OPT_MAKE_REGS];
};

struct mx_opt_field_t {
    const mx_ir_block_t *block;
    uint64_t path;
    mx_kind_t kinds[MX_OPT_KINDS];
    uint8_t n;
    bool is_seen: 1;
};

struct mx_opt_fields_t {
    uint32_t len;
    mx_opt_field_t ptr[MX_OPT_FIELDS];
};

struct mx_opt_meta_t {
    const uint8_t *ip;
    uint64_t bits;
};

struct mx_opt_item_t {
    uint32_t reg;
    uint32_t val;
};

struct mx_opt_block_t {
    mx_version_t *rb;
    mx_opt_list_t vals;
    mx_opt_succs_t next;
    uint32_t frame;
    uint64_t defs[MX_OPT_REG_WORDS];
    uint32_t stores;
    uint32_t first;
    uint32_t nsteps;
    uint32_t segment;
    uint32_t preds[MX_OPT_PREDS];
    uint32_t npreds;
    uint32_t succs[2];
    uint32_t snaps[2];
    uint32_t nsuccs;
    uint32_t a;
    uint32_t b;
    uint32_t idom;
    uint32_t order;
    uint32_t loop;
    uint32_t depth;
    uint32_t outer;
    uint32_t pre;
    uint32_t poll;
    uint32_t start;
    uint32_t end;
    mx_opt_item_t held[MX_OPT_HELD];
    uint32_t nheld;
    uint8_t *at;
    mx_opt_term_t term;
    mx_x64_cc_t cc;
    uint8_t cuts;
    uint8_t fork;
    uint8_t way;
    bool is_pre: 1;
    bool is_elem: 1;
    bool is_kind: 1;
    bool is_head: 1;
    bool is_in: 1;
    bool is_seen: 1;
};

struct mx_opt_snap_t {
    mx_version_t *rb;
    uint8_t *code;
    mx_code_edge_t *edge;
    uint32_t frame;
    uint32_t ip;
    uint32_t first;
    uint32_t n;
    uint32_t make;
    uint32_t nmakes;
    uint8_t *miss;
    bool is_cut: 1;
};

struct mx_opt_step_t {
    uint64_t live[MX_OPT_REG_WORDS];
    uint8_t *ip;
    mx_hop_t hop;
    mx_kind_t kind;
    bool is_number: 1;
};

struct mx_opt_class_t {
    uint64_t key;
    mx_opt_op_t op;
};

struct mx_opt_state_t {
    uint32_t regs[MX_OPT_REGS];
    uint32_t memory[MX_OPT_CLASSES];
};

struct mx_opt_elem_t {
    uint32_t guard;
    uint32_t typed;
    uint32_t index;
};

struct mx_opt_index_t {
    uint32_t base;
    int64_t off;
};

struct mx_opt_range_t {
    int64_t lo;
    int64_t hi;
};

struct mx_opt_iv_t {
    uint32_t phi;
    uint32_t init;
    uint32_t last;
    uint32_t test;
    uint32_t bound;
    uint32_t count;
    uint32_t guard;
    int64_t step;
};

struct mx_opt_slope_t {
    int64_t by;
    bool is_ok: 1;
};

struct mx_opt_loc_t {
    mx_opt_place_t place;
    uint32_t at;
};

struct mx_opt_exit_t {
    uint8_t *site;
    uint32_t snap;
    uint32_t to;
    bool is_miss: 1;
    bool is_poll: 1;
    bool is_heat: 1;
};

struct mx_opt_diamond_t {
    uint32_t arms[2];
    uint32_t at[2];
    uint32_t join;
    bool is_ok: 1;
};

struct mx_opt_fork_t {
    const mx_code_chain_t *chain;
    const mx_ir_block_t *method;
    const uint8_t *code;
    uint32_t out;
};

struct mx_opt_twin_t {
    uint32_t from[MX_OPT_PICKS][2];
    uint32_t to[MX_OPT_PICKS];
    uint32_t n;
    uint32_t arm;
    bool is_ok: 1;
};

struct mx_opt_sum_t {
    uint32_t phi;
    uint32_t next;
    uint32_t add;
    uint32_t by;
    uint32_t lane;
    bool is_masked: 1;
    bool is_inverted: 1;
    bool is_ordered: 1;
    bool is_ok: 1;
};

struct mx_opt_wide_t {
    mx_opt_sum_t sums[MX_OPT_SUMS];
    uint32_t nsums;
    uint32_t phi;
    uint32_t next;
    uint32_t last;
    uint32_t nbody;
    uint32_t ninputs;
    uint32_t busy;
    uint32_t stride;
    bool has_stride: 1;
    bool is_small: 1;
    bool is_rotated: 1;
    bool is_ok: 1;
};

struct mx_opt_recip_t {
    uint32_t by;
    uint8_t shift;
    bool is_ok: 1;
};

struct mx_opt_mem_t {
    int32_t disp;
    mx_x64_reg_t base;
    mx_x64_reg_t index;
};

struct mx_opt_move_t {
    mx_opt_loc_t dst;
    mx_opt_loc_t src;
    uint32_t val;
};

struct mx_opt_touch_t {
    uint32_t reads;
    uint32_t writes;
};

struct mx_opt_t {
    mx_t *vm;
    mx_version_t *rb;
    mx_version_t *at;
    const mx_opt_step_t *step;
    uint32_t step_snap;
    uint32_t nvals;
    uint32_t nblocks;
    uint32_t norder;
    uint32_t nphi_args;
    uint32_t nsnaps;
    uint32_t nitems;
    uint32_t nsteps;
    uint32_t nhops;
    uint32_t nclasses;
    uint32_t nframes;
    uint32_t frame;
    uint32_t room;
    uint32_t cur;
    uint32_t part;
    uint32_t nslots;
    uint32_t nwords;
    uint32_t npoints;
    uint32_t nspills;
    uint32_t nexits;
    uint32_t nobjs;
    uint32_t nmakes;
    uint32_t nshared;
    uint32_t saved;
    uint32_t deep;
    uint32_t deep_next;
    const mx_resume_t *deep_rec;
    uint8_t nforks;
    uint8_t way;
    mx_opt_loc_t *locs;
    uint32_t *class_of;
    uint64_t *live;
    uint8_t *miss_tail;
    uint8_t *side_tail;
    uint8_t *entry_tail;
    mx_opt_note_t *notes;
    bool is_careful: 1;
    bool is_append: 1;
    bool is_alt: 1;
    bool is_flat: 1;
    bool is_merged: 1;
    bool is_bad: 1;
    bool is_early: 1;
    bool has_objs: 1;
    bool has_fixed: 1;
    bool has_learned: 1;
    bool has_bmi: 1;
    bool has_shift: 1;
    bool has_mask: 1;
    bool has_left: 1;
    bool has_right: 1;

    mx_jit_cc_t cc;
    const mx_val_t *base;
    const mx_version_t *owner;
    uint32_t nmetas;
    mx_opt_meta_t metas[MX_OPT_METAS];
    uint64_t boxed[MX_OPT_REG_WORDS];
    uint64_t mutated[MX_OPT_REG_WORDS];
    mx_opt_obj_t boxes[MX_OPT_REGS];
    mx_opt_obj_t objs[MX_OPT_OBJS];
    mx_opt_make_t makes[MX_OPT_MAKES];
    uint32_t order[MX_OPT_BLOCKS];
    uint32_t params[MX_OPT_REGS];
    uint32_t buckets[MX_OPT_BUCKETS];
    mx_opt_class_t classes[MX_OPT_CLASSES];
    mx_opt_fork_t forks[MX_OPT_FORKS + 1];
    mx_opt_frame_t frames[MX_OPT_FRAMES];
    mx_opt_block_t blocks[MX_OPT_BLOCKS];
    mx_opt_list_t spare;
    mx_opt_state_t states[MX_OPT_BLOCKS];
    mx_opt_state_t now;
    mx_opt_val_t vals[MX_OPT_VALS];
    uint32_t late[MX_OPT_VALS];
    uint32_t ranked[MX_OPT_VALS];
    mx_opt_role_t roles[MX_OPT_VALS];
    uint8_t lanes[MX_OPT_VALS];
    uint32_t body[MX_OPT_BODY];
    uint32_t inputs[MX_OPT_BODY * 4];
    uint32_t phi_args[MX_OPT_PHI_ARGS];
    mx_opt_step_t steps[MX_OPT_STEPS];
    mx_opt_snap_t snaps[MX_OPT_SNAPS];
    mx_opt_item_t items[MX_OPT_ITEMS];
    mx_opt_exit_t exits[MX_OPT_POINTS];
};

bool mx_opt_can(const mx_t *vm, const mx_version_t *rb);
mx_opt_t *mx_opt_take_workspace(mx_t *vm);
bool mx_opt_compile(mx_t *vm, mx_version_t *rb, const mx_val_t *base);
bool mx_opt_run(mx_opt_t *o);
void mx_opt_free(mx_t *vm);
uint64_t mx_opt_now(void);
uint64_t mx_opt_clock(const mx_opt_t *o, mx_opt_phase_t phase, uint64_t from);

uint32_t mx_opt_id(const mx_opt_t *o, uint32_t v);
mx_opt_val_t *mx_opt_at(const mx_opt_t *o, uint32_t v);
bool mx_opt_is_const(const mx_opt_t *o, uint32_t v);
bool mx_opt_is_guard(mx_opt_op_t op);
bool mx_opt_is_load(mx_opt_op_t op);
bool mx_opt_is_effect(mx_opt_op_t op);
bool mx_opt_has_snap(mx_opt_op_t op);
bool mx_opt_is_floating(const mx_opt_val_t *val);
uint32_t mx_opt_shape_node(mx_opt_t *o, mx_opt_val_t val);
void mx_opt_append(mx_opt_t *o, mx_opt_val_t val);
bool mx_opt_is_append_site(const mx_code_table_set_ir_t *op);
bool mx_opt_is_float(const mx_opt_t *o, uint32_t v);
bool mx_opt_is_outside(const mx_opt_t *o, uint32_t v, uint32_t head);
bool mx_opt_is_steady(const mx_opt_t *o, uint32_t b, uint32_t head);
bool mx_opt_commutes(mx_opt_op_t op);
void mx_opt_list_push(mx_opt_list_t *list, uint32_t v);
uint32_t mx_opt_new(mx_opt_t *o, const mx_opt_val_t *val);
uint32_t mx_opt_deeper(const mx_opt_t *o, uint32_t a, uint32_t b);
uint32_t mx_opt_early(const mx_opt_t *o, const mx_opt_val_t *val);
uint32_t mx_opt_bucket(const mx_opt_val_t *val);
bool mx_opt_is_same(const mx_opt_val_t *a, const mx_opt_val_t *b);
bool mx_opt_is_shared(const mx_opt_t *o, uint32_t v);
uint32_t mx_opt_float_node(mx_opt_t *o, mx_opt_val_t val);
uint32_t mx_opt_pin(mx_opt_t *o, uint32_t b, mx_opt_val_t val, uint32_t snap);
uint32_t mx_opt_find_pinned(const mx_opt_t *o, const mx_opt_val_t *val);
uint32_t mx_opt_pinned_node(mx_opt_t *o, mx_opt_val_t val, bool is_checked);
uint32_t mx_opt_pinned_here(mx_opt_t *o, mx_opt_val_t val);
uint32_t mx_opt_const(mx_opt_t *o, uint64_t bits, mx_kind_t kind);
uint32_t mx_opt_int(mx_opt_t *o, int64_t value);
uint64_t mx_opt_fold(mx_opt_op_t op, uint64_t a, uint64_t b);
bool mx_opt_holds(mx_x64_cc_t cc, uint64_t a, uint64_t b);
uint32_t mx_opt_other(const mx_opt_val_t *val, uint32_t v);
uint32_t mx_opt_bin(mx_opt_t *o, mx_opt_op_t op, uint32_t a, uint32_t b);
uint32_t mx_opt_float(mx_opt_t *o, mx_opt_op_t op, uint32_t a, uint32_t b);
uint32_t mx_opt_guard(mx_opt_t *o, mx_opt_val_t val);
bool mx_opt_is_certain(const mx_opt_t *o, uint32_t b);
uint32_t mx_opt_guard_const(mx_opt_t *o, mx_opt_val_t val);
mx_opt_index_t mx_opt_index_of(const mx_opt_t *o, uint32_t v);
uint32_t mx_opt_load(mx_opt_t *o, mx_opt_val_t val, uint64_t key);
void mx_opt_store(mx_opt_t *o, mx_opt_val_t val, mx_opt_op_t load, uint64_t key);
uint32_t mx_opt_class_find(const mx_opt_t *o, mx_opt_op_t op, uint64_t key);
uint32_t mx_opt_class_add(mx_opt_t *o, mx_opt_op_t op, uint64_t key);
mx_opt_range_t mx_opt_range(const mx_opt_t *o, uint32_t v, uint32_t depth);
void mx_opt_snap_frame(mx_opt_t *o, mx_opt_snap_t *snap, uint32_t f, const uint64_t *live);
void mx_opt_snap_scratch(mx_opt_t *o, mx_opt_snap_t *snap, const uint64_t *live);
void mx_opt_snap_parents(mx_opt_t *o, mx_opt_snap_t *snap, uint32_t f);
uint32_t mx_opt_snap(mx_opt_t *o, const mx_opt_snap_t *base, const uint64_t *live);
uint32_t mx_opt_snap_at(mx_opt_t *o, uint32_t b);
uint32_t mx_opt_snap_entry(mx_opt_t *o, uint8_t *code, mx_code_edge_t *edge);

uint32_t mx_opt_hop_bytes(mx_hop_t hop);
uint32_t mx_opt_uses(mx_opt_t *o, mx_hop_t hop, uint8_t *ip, uint32_t *uses);
uint32_t mx_opt_def(mx_hop_t hop, uint8_t *ip);
uint32_t mx_opt_use_arg(const mx_code_arg_t *arg, uint32_t *uses, uint32_t n);
bool mx_opt_is_stored(mx_kind_t kind);
bool mx_opt_is_meta_key(uint64_t key);
bool mx_opt_is_plain_call(const mx_code_call_t *op);
bool mx_opt_is_float_loop(const mx_code_call_t *op);
bool mx_opt_is_call(uint8_t *ip);
uint64_t mx_opt_fn_code(const mx_opt_fn_t *fn);
uint64_t mx_opt_fn_of(mx_ffi_fast_t *fast);
uint32_t mx_opt_step_fn(mx_opt_t *o, const mx_code_call_t *op);
void mx_opt_emit_fn(mx_opt_t *o, uint32_t v);
bool mx_opt_is_inext(const mx_t *vm, mx_hop_t hop, const uint8_t *ip);
mx_kind_t mx_opt_call_kind(uint8_t *ip);
uint8_t *mx_opt_values_code(mx_t *vm, const mx_resume_t *rec, const mx_kind_t *kinds);
uint8_t *mx_opt_value_code(mx_t *vm, const mx_resume_t *rec, mx_kind_t kind);
mx_jit_way_t mx_opt_way(const mx_resume_t *rec, const mx_code_hot_t *hot);
mx_opt_succs_t mx_opt_succs(mx_t *vm, mx_hop_t hop, uint8_t *ip);

bool mx_opt_note_store(mx_opt_t *o, mx_opt_block_t *block, mx_hop_t hop, uint8_t *ip);
void mx_opt_note_defs(mx_opt_t *o, mx_opt_block_t *block);
void mx_opt_walk(mx_opt_t *o, uint32_t b);
const mx_ir_func_t *mx_opt_frame_func(const mx_opt_t *o, uint32_t f);
mx_opt_targets_t mx_opt_targets_of(const mx_resume_cache_t *cache);
bool mx_opt_can_inline(const mx_opt_t *o, uint32_t f, const mx_opt_call_t *call, const uint8_t *code);
uint32_t mx_opt_frame_new(mx_opt_t *o, uint32_t f, const mx_version_t *from, const mx_opt_call_t *call, uint8_t *code);
uint32_t mx_opt_frame_push(mx_opt_t *o, uint32_t f, const mx_version_t *from, const mx_opt_call_t *call, uint8_t *code, uint32_t off);
uint32_t mx_opt_want(const mx_resume_t *rec);
void mx_opt_frame_live(mx_opt_t *o, mx_opt_frame_t *frame, const mx_version_t *from);
bool mx_opt_is_passed_on(const mx_code_arg_t *args, uint32_t reg);
void mx_opt_leaves_call(mx_opt_t *o, mx_opt_block_t *block, const mx_opt_call_t *call, const mx_opt_targets_t *targets);
bool mx_opt_is_return(const mx_opt_t *o, uint32_t f, mx_hop_t hop, const uint8_t *ip);
bool mx_opt_is_blank_block(const mx_ir_block_t *block);
bool mx_opt_is_bare_return(const mx_ir_block_t *block);
bool mx_opt_is_deep(const mx_opt_t *o, uint32_t f, const mx_code_call_lua_t *op, const mx_opt_targets_t *targets);
void mx_opt_enter_deep(mx_opt_t *o);
void mx_opt_fill_deep(mx_opt_t *o);
void mx_opt_step_deep(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_snap_deep(mx_opt_t *o);
void mx_opt_rt_deep(mx_t *vm, mx_val_t *base, const mx_resume_t *rec, const mx_version_t *rb);
size_t mx_opt_deep_step(const mx_version_t *rb);
mx_opt_loc_t mx_opt_item_loc(const mx_opt_t *o, const mx_opt_item_t *item, bool is_deep);
void mx_opt_emit_deep(mx_opt_t *o, uint32_t depth);

const mx_opt_obj_t *mx_opt_obj_of(const mx_opt_t *o, uint32_t v);
uint32_t mx_opt_obj_new(mx_opt_t *o, const mx_opt_obj_t *obj);
uint32_t mx_opt_obj_part(const mx_opt_obj_t *obj, mx_opt_part_t part);
void mx_opt_obj_set(mx_opt_obj_t *obj, mx_opt_part_t part, uint32_t v);
bool mx_opt_obj_has(const mx_opt_obj_t *obj, mx_opt_part_t part);
bool mx_opt_obj_fits(const mx_opt_obj_t *a, const mx_opt_obj_t *b);
uint32_t mx_opt_obj_field(const mx_opt_obj_t *obj, uint64_t key);
bool mx_opt_is_zero(const mx_opt_t *o, uint32_t v);
void mx_opt_obj_swap(mx_opt_t *o, uint32_t from, uint32_t to);
uint32_t mx_opt_null(mx_opt_t *o);
uint32_t mx_opt_meta_site(mx_opt_t *o, const uint8_t *ip);
uint32_t mx_opt_meta_known(mx_opt_t *o, uint32_t meta, uint32_t site);
void mx_opt_meta_learn(mx_opt_t *o, const mx_opt_obj_t *obj, uint64_t bits);
mx_opt_field_t *mx_opt_field_find(const mx_version_t *rb, const mx_ir_block_t *block, uint64_t path);
mx_opt_field_t *mx_opt_field_add(mx_version_t *rb, const mx_ir_block_t *block, uint64_t path);
const mx_opt_field_t *mx_opt_field_known(const mx_opt_t *o, const mx_opt_block_t *block, const mx_opt_step_t *last);
bool mx_opt_field_note(mx_version_t *rb, const mx_opt_note_t *note, mx_kind_t kind);
const mx_resume_t *mx_opt_get_rec(mx_hop_t hop, const uint8_t *ip);
void mx_opt_own(mx_opt_t *o, const mx_version_t *rb);
void mx_opt_field_put(mx_opt_t *o, const mx_ir_block_t *block, uint64_t path, mx_kind_t kind);
void mx_opt_field_learn(mx_opt_t *o, const mx_opt_obj_t *obj, uint32_t t);
void mx_opt_field_peek(mx_opt_t *o, uint32_t t, uint64_t key, mx_kind_t kind);
void mx_opt_box_learn(mx_opt_t *o, uint32_t reg, const mx_opt_obj_t *obj);
uint32_t mx_opt_unbox(mx_opt_t *o, uint32_t pre, uint32_t t, const mx_opt_obj_t *box);
uint32_t mx_opt_obj_merge(mx_opt_t *o, uint32_t b, uint32_t r, const mx_opt_obj_t *first);
bool mx_opt_enter_obj(mx_opt_t *o, uint32_t b, uint32_t r);
void mx_opt_obj_note(mx_opt_t *o, uint32_t b);
void mx_opt_obj_check(mx_opt_t *o, uint32_t b);
uint32_t mx_opt_phi_arg(mx_opt_t *o, const mx_opt_val_t *phi, uint32_t v);
void mx_opt_make_start(mx_opt_t *o, mx_opt_snap_t *snap, mx_opt_make_t *make, uint32_t index);
void mx_opt_snap_put(mx_opt_t *o, mx_opt_snap_t *snap, uint32_t reg, uint32_t v);
bool mx_opt_is_new(mx_hop_t hop, const uint8_t *ip);
bool mx_opt_is_setmeta(const mx_opt_t *o, mx_hop_t hop, const uint8_t *ip);
void mx_opt_step_new(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_step_field(mx_opt_t *o, uint32_t t, uint64_t key, const mx_code_arg_t *arg, bool is_init);
void mx_opt_step_setmeta(mx_opt_t *o, const mx_opt_step_t *step);
uint32_t mx_opt_step_way(mx_opt_t *o, const mx_opt_step_t *step, uint32_t a);
void mx_opt_rt_make(mx_t *vm, mx_val_t *base, const mx_opt_image_t *image);
void mx_opt_image_fill(const mx_t *vm, mx_opt_image_t *image, const mx_opt_make_t *make);
void mx_opt_emit_makes(mx_opt_t *o, const mx_opt_snap_t *snap);
void mx_opt_emit_way(mx_opt_t *o, uint32_t v);
void mx_opt_emit_nogc(mx_opt_t *o, uint32_t v);
uint32_t mx_opt_peek(mx_opt_t *o, uint32_t reg);
uint32_t mx_opt_arg_any(mx_opt_t *o, const mx_code_arg_t *arg);
void mx_opt_return_vals(mx_opt_t *o, const uint32_t *vals);
void mx_opt_prepare(mx_t *vm, mx_version_t *rb, bool is_flat, bool is_merged);
const mx_ir_block_t *mx_opt_method_of(const mx_opt_t *o, const mx_code_chain_t *chain);
void mx_opt_pick_target(const mx_opt_t *o, const mx_opt_block_t *block, uint32_t fn, mx_opt_targets_t *targets);
bool mx_opt_has_meta(const mx_opt_t *o, const mx_code_chain_t *chain);
bool mx_opt_has_metas(const mx_opt_t *o, const mx_code_chains_t *chains);
bool mx_opt_is_alike(const mx_opt_t *o, const mx_code_chain_t *a, const mx_code_chain_t *b);
bool mx_opt_can_fork(const mx_opt_t *o, const mx_code_chains_t *chains);
mx_opt_succ_t mx_opt_fork_succ(const mx_code_get_sk_t *op, uint32_t w);
void mx_opt_fork(mx_opt_t *o, mx_opt_block_t *block, const mx_code_get_sk_t *op);
void mx_opt_branch_way(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step);
uint32_t mx_opt_slot_of(const mx_opt_t *o, uint32_t t, uint32_t slot, uint32_t alt, uint64_t key);
bool mx_opt_attempt(mx_t *vm, mx_version_t *rb, const mx_val_t *base);
uint8_t *mx_opt_return_code(mx_opt_t *o, const mx_resume_t *rec, const mx_kind_t *kinds);
bool mx_opt_can_compare(const mx_t *vm, const mx_code_meta_cmp_t *op);
bool mx_opt_can_split(const mx_opt_t *o, const mx_opt_block_t *block, const mx_opt_step_t *last);
void mx_opt_walk_elem(mx_opt_t *o, uint32_t b);
void mx_opt_leaves(mx_opt_t *o, mx_opt_block_t *block, mx_opt_step_t *last);
void mx_opt_live_out(mx_opt_t *o, const mx_opt_block_t *block, const mx_opt_step_t *last, uint64_t *live);
bool mx_opt_is_warm(const mx_opt_t *o, const uint8_t *code, uint32_t f);
bool mx_opt_returns(const mx_opt_t *o, mx_ir_block_t *block);
uint32_t mx_opt_block_new(mx_opt_t *o, mx_version_t *rb, uint32_t f);
uint32_t mx_opt_block_of(const mx_opt_t *o, const mx_version_t *rb, uint32_t f, uint8_t fork);
void mx_opt_edge(mx_opt_t *o, uint32_t from, uint32_t to);
void mx_opt_discover(mx_opt_t *o);
void mx_opt_fuse(mx_opt_t *o);
void mx_opt_visit(mx_opt_t *o, uint32_t b);
void mx_opt_flow(mx_opt_t *o);
bool mx_opt_dominates(const mx_opt_t *o, uint32_t a, uint32_t b);
bool mx_opt_in_loop(const mx_opt_t *o, uint32_t b, uint32_t head);
void mx_opt_loop_mark(mx_opt_t *o, uint32_t h);
void mx_opt_loops(mx_opt_t *o);
bool mx_opt_preheaders(mx_opt_t *o);
bool mx_opt_is_same_fn(const mx_opt_t *o, uint32_t b, uint32_t r);
void mx_opt_enter_reg(mx_opt_t *o, uint32_t b, uint32_t r, mx_kind_t kind);
void mx_opt_enter_memory(mx_opt_t *o, uint32_t b);
void mx_opt_enter(mx_opt_t *o, uint32_t b);
void mx_opt_fill(mx_opt_t *o, uint32_t b);
void mx_opt_segment(mx_opt_t *o, uint32_t b, uint32_t s);
bool mx_opt_build(mx_opt_t *o);

uint32_t mx_opt_get(mx_opt_t *o, uint32_t reg);
void mx_opt_put(mx_opt_t *o, uint32_t reg, uint32_t v);
uint32_t mx_opt_arg(mx_opt_t *o, const mx_code_arg_t *arg);
void mx_opt_shift(mx_opt_t *o, uint32_t out, uint32_t a, uint32_t b, bool is_left);
uint32_t mx_opt_div(mx_opt_t *o, uint32_t a, uint32_t b, bool is_mod);
void mx_opt_guard_small(mx_opt_t *o, uint32_t v);
uint32_t mx_opt_for_last(mx_opt_t *o, const mx_code_call_t *op);
uint32_t mx_opt_as_float(mx_opt_t *o, uint32_t v, mx_kind_t kind);
void mx_opt_step_div(mx_opt_t *o, uint32_t out, uint32_t a, uint32_t b, bool is_mod);
bool mx_opt_is_mixed(const mx_opt_t *o, uint32_t t);
mx_code_array_t *mx_opt_array_at(uint8_t *ip, mx_hop_t hop);
bool mx_opt_is_noted(const mx_opt_t *o, mx_code_array_t array);
void mx_opt_note_array(mx_opt_t *o, uint32_t t, mx_code_array_t array);
bool mx_opt_is_mixed_here(mx_opt_t *o, uint32_t t);
bool mx_opt_is_holed_here(mx_opt_t *o, uint32_t t, mx_kind_t kind);
uint32_t mx_opt_bound_holed(mx_opt_t *o, uint32_t t, uint32_t k);
uint32_t mx_opt_guard_typed(mx_opt_t *o, uint32_t t, mx_kind_t kind);
uint32_t mx_opt_guard_kind(mx_opt_t *o, mx_opt_val_t val);
void mx_opt_branch_kind(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step, const mx_opt_succs_t *next);
uint32_t mx_opt_bound(mx_opt_t *o, uint32_t t, uint32_t k);
uint32_t mx_opt_pair_index(mx_opt_t *o, uint32_t k);
mx_opt_elem_t mx_opt_elem(mx_opt_t *o, uint32_t t, uint32_t k, mx_kind_t kind);
uint32_t mx_opt_entries(mx_opt_t *o, uint32_t t, uint32_t size);
mx_opt_place_of_t mx_opt_entry(mx_opt_t *o, uint32_t t, uint32_t slot, uint32_t alt, uint64_t key, mx_kind_t kind);
mx_opt_val_t mx_opt_upval_of(mx_opt_t *o, uint32_t index, mx_kind_t kind);
uint32_t mx_opt_known_fn(mx_opt_t *o, uint32_t fn);
uint32_t mx_opt_only(mx_opt_t *o, const mx_ir_func_t *func);
bool mx_opt_is_only(const mx_opt_t *o, uint32_t fn, const mx_ir_func_t *func);
bool mx_opt_is_fixed(const mx_opt_t *o, const mx_ir_func_t *func, uint32_t index);
uint32_t mx_opt_fixed(mx_opt_t *o, mx_obj_t value);
uint32_t mx_opt_guard_callee(mx_opt_t *o, uint32_t fn, const mx_ir_block_t *body);
bool mx_opt_is_sure(const mx_opt_t *o, const mx_opt_val_t *val);
bool mx_opt_is_entered(const mx_opt_t *o, uint32_t b);
uint32_t mx_opt_upval(mx_opt_t *o, uint32_t index, mx_kind_t kind);
void mx_opt_step_upval_set(mx_opt_t *o, const mx_opt_step_t *step);
bool mx_opt_is_tested(const mx_opt_t *o, uint32_t a, uint32_t b);
uint32_t mx_opt_meta_of(mx_opt_t *o, uint32_t t);
uint32_t mx_opt_meta_ref(mx_opt_t *o, const mx_code_chain_t *chain);
uint32_t mx_opt_guard_walk(mx_opt_t *o, mx_opt_val_t val, bool is_fixed);
void mx_opt_absent(mx_opt_t *o, uint32_t t, uint64_t key, const mx_code_level_t *level, bool is_fixed);
uint32_t mx_opt_index(mx_opt_t *o, uint32_t t, uint32_t index, bool is_fixed);
uint32_t mx_opt_step_walk(mx_opt_t *o, uint32_t t, uint64_t key, const mx_code_chain_t *chain, mx_kind_t kind);
uint32_t mx_opt_step_chain(mx_opt_t *o, const mx_opt_step_t *step, uint32_t t);
bool mx_opt_has_nil(const mx_code_get_sk_t *op, mx_kind_t kind);
bool mx_opt_is_absent(const mx_code_chains_t *chains);
bool mx_opt_has_one_index(const mx_code_chains_t *chains);
void mx_opt_emit_index(mx_opt_t *o, uint32_t v);
bool mx_opt_is_inherited(const mx_code_get_sk_t *op);
void mx_opt_widen(mx_t *vm, mx_version_t *rb);
bool mx_opt_is_live_past(mx_opt_t *o, mx_hop_t hop, uint8_t *ip, uint32_t reg);
bool mx_opt_is_float_use(mx_opt_t *o, const uint8_t *code, uint32_t reg);
bool mx_opt_has_numbers(const mx_resume_t *rec);
bool mx_opt_is_number(mx_opt_t *o, const mx_opt_step_t *step, const mx_kind_t *kinds, uint32_t n);
void mx_opt_leaves_get(mx_opt_t *o, mx_opt_block_t *block, mx_opt_step_t *last);
void mx_opt_step_number(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_step_get(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_step_method(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_step_math(mx_opt_t *o, const mx_opt_step_t *step);
bool mx_opt_is_float_key(const mx_t *vm, const mx_code_arg_t *t, const mx_code_arg_t *k);
uint32_t mx_opt_table_reg(mx_hop_t hop, const uint8_t *ip);
uint32_t mx_opt_key(mx_opt_t *o, const mx_opt_step_t *step);
bool mx_opt_is_math(mx_hop_t hop);
void mx_opt_barrier(mx_opt_t *o, uint32_t t, mx_kind_t kind);
void mx_opt_step_set(mx_opt_t *o, const mx_opt_step_t *step);
uint32_t mx_opt_guard_table(mx_opt_t *o, uint32_t t);
void mx_opt_step_absent(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_guard_fn(mx_opt_t *o, const mx_code_call_t *op);
uint32_t mx_opt_byte(mx_opt_t *o, uint32_t s, uint32_t k);
void mx_opt_guard_interned(mx_opt_t *o, uint32_t v);
bool mx_opt_is_proved(const mx_opt_t *o, const mx_opt_val_t *val);
void mx_opt_step_inext(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_branch_inext(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step);
void mx_opt_branch_elem(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step);
void mx_opt_branch_same(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step);
void mx_opt_branch_mixed(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step);
void mx_opt_step_call(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_step_enter(mx_opt_t *o, const mx_opt_step_t *step, const mx_opt_block_t *part);
void mx_opt_step_return(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_step(mx_opt_t *o, const mx_opt_step_t *step);
void mx_opt_branch(mx_opt_t *o, uint32_t b, const mx_opt_step_t *step, const mx_opt_succs_t *next);

void mx_opt_resolve(mx_opt_t *o);
bool mx_opt_ends_at(const mx_opt_t *o, uint32_t from, uint32_t to, uint32_t head, uint32_t test, uint32_t *last, uint32_t depth);
uint32_t mx_opt_loop_bound(const mx_opt_t *o, uint32_t head, uint32_t test);
int64_t mx_opt_step_of(const mx_opt_t *o, uint32_t phi);
mx_opt_iv_t mx_opt_iv(mx_opt_t *o, uint32_t head);
mx_opt_slope_t mx_opt_slope(const mx_opt_t *o, uint32_t v, uint32_t head, const mx_opt_iv_t *iv, uint32_t depth);
uint32_t mx_opt_swap(mx_opt_t *o, uint32_t v, uint32_t head, const mx_opt_iv_t *iv, bool is_last);
void mx_opt_span(mx_opt_t *o, mx_opt_iv_t *iv);
bool mx_opt_leaves_loop(const mx_opt_t *o, uint32_t b, uint32_t head);
bool mx_opt_is_last_test(const mx_opt_t *o, uint32_t b, uint32_t head, const mx_opt_iv_t *iv);
bool mx_opt_has_break(const mx_opt_t *o, uint32_t head, const mx_opt_iv_t *iv);
bool mx_opt_is_past_test(const mx_opt_t *o, uint32_t b, uint32_t head, const mx_opt_iv_t *iv);
bool mx_opt_is_ranged(const mx_opt_t *o, uint32_t b, uint32_t head, const mx_opt_iv_t *iv);
void mx_opt_bounds(mx_opt_t *o, uint32_t head);
void mx_opt_drop_test(mx_opt_t *o, uint32_t head, mx_opt_iv_t *iv);
uint32_t mx_opt_stored(const mx_opt_t *o, uint32_t v);
bool mx_opt_carries(const mx_opt_t *o, const mx_opt_val_t *load, const mx_opt_val_t *store, uint32_t head);
bool mx_opt_can_lead(const mx_opt_t *o, const mx_opt_val_t *val, uint32_t b, uint32_t head);
bool mx_opt_is_carried(const mx_opt_t *o, uint32_t v, uint32_t b, uint32_t head);
uint32_t mx_opt_first_load(mx_opt_t *o, uint32_t v, uint32_t head);
bool mx_opt_carry(mx_opt_t *o, uint32_t head);
bool mx_opt_has_loop(const mx_opt_t *o);
bool mx_opt_is_worth(const mx_opt_t *o);
bool mx_opt_stays_u32(const mx_opt_t *o, const mx_opt_val_t *v);
void mx_opt_settle_u32(mx_opt_t *o);
void mx_opt_narrow(mx_opt_t *o);
void mx_opt_need_full(mx_opt_t *o, uint32_t v);
void mx_opt_need_snap(mx_opt_t *o, uint32_t snap);
bool mx_opt_is_rotate(const mx_opt_t *o, const mx_opt_val_t *v);
void mx_opt_address(mx_opt_t *o);
bool mx_opt_is_extreme(const mx_opt_block_t *block, uint32_t x, uint32_t y);
bool mx_opt_is_blank(const mx_opt_t *o, uint32_t b);
bool mx_opt_is_cheap(const mx_opt_t *o, uint32_t v);
mx_opt_diamond_t mx_opt_diamond_of(const mx_opt_t *o, uint32_t b);
void mx_opt_convert(mx_opt_t *o, uint32_t b, const mx_opt_diamond_t *d);
uint32_t mx_opt_pred_at(const mx_opt_block_t *block, uint32_t from);
void mx_opt_drop_pred(mx_opt_t *o, uint32_t b, uint32_t at);
bool mx_opt_is_test(const mx_opt_t *o, uint32_t b);
bool mx_opt_pick(const mx_opt_t *o, mx_opt_twin_t *twin, uint32_t x, uint32_t y);
mx_opt_twin_t mx_opt_twin_of(const mx_opt_t *o, uint32_t b);
uint32_t mx_opt_twin_val(const mx_opt_twin_t *twin, uint32_t x, uint32_t y);
void mx_opt_merge(mx_opt_t *o, uint32_t b, mx_opt_twin_t *twin);
void mx_opt_flatten(mx_opt_t *o);
bool mx_opt_is_used_past(const mx_opt_t *o, uint32_t v, uint32_t b);
uint32_t mx_opt_taken(const mx_opt_t *o, uint32_t b, uint32_t p);
bool mx_opt_can_thread(const mx_opt_t *o, uint32_t b);
void mx_opt_take_pred(mx_opt_t *o, uint32_t to, uint32_t b, uint32_t from, bool is_first);
void mx_opt_thread(mx_opt_t *o);
void mx_opt_passes(mx_opt_t *o);

void mx_opt_mark(mx_opt_t *o, uint32_t v);
void mx_opt_mark_snap(mx_opt_t *o, uint32_t snap);
bool mx_opt_is_check(mx_opt_op_t op);
void mx_opt_mark_all(mx_opt_t *o);
void mx_opt_use_at(mx_opt_t *o, uint32_t v, uint32_t b);
void mx_opt_use_snap(mx_opt_t *o, uint32_t snap, uint32_t b);
void mx_opt_use_inputs(mx_opt_t *o, const mx_opt_val_t *val, uint32_t b);
void mx_opt_list_node(mx_opt_t *o, mx_opt_list_t *line, uint32_t v, uint32_t b);
void mx_opt_place(mx_opt_t *o, uint32_t *floats);
uint32_t mx_opt_rank(mx_opt_t *o, uint32_t v, uint32_t n);
bool mx_opt_aliases(const mx_opt_t *o, uint32_t load, uint32_t store);
void mx_opt_count_snap(const mx_opt_t *o, uint32_t snap, uint32_t *counts);
void mx_opt_count(const mx_opt_t *o, uint32_t *counts);
bool mx_opt_can_fold(const mx_opt_t *o, const mx_opt_val_t *user, uint32_t v);
void mx_opt_sink(mx_opt_t *o, uint32_t b, const uint32_t *counts);
bool mx_opt_is_clear(const mx_opt_t *o, const mx_opt_list_t *list, uint32_t load, uint32_t to);
bool mx_opt_is_simple_load(const mx_opt_t *o, uint32_t v, uint32_t b, const uint32_t *counts);
void mx_opt_fold_store(mx_opt_t *o, uint32_t b, const uint32_t *counts);
void mx_opt_fold_test(mx_opt_t *o, uint32_t b, const uint32_t *counts);
void mx_opt_fold_pair(mx_opt_t *o, uint32_t b);
void mx_opt_schedule(mx_opt_t *o);

bool mx_opt_is_read(const mx_opt_t *o, uint32_t v);
bool mx_opt_alloc(mx_opt_t *o);
void mx_opt_weigh(mx_opt_t *o, double *weights, uint32_t v, double by);
double mx_opt_share(const mx_opt_t *o, uint32_t b, double *shares);
bool mx_opt_take(mx_opt_t *o, uint64_t *busy, uint32_t c);
void mx_opt_live_set(mx_opt_t *o, uint32_t v, uint32_t point);
void mx_opt_live_fill(mx_opt_t *o, uint32_t v, uint32_t from, uint32_t to);
bool mx_opt_live_test(const mx_opt_t *o, uint32_t v, uint32_t point);
uint32_t mx_opt_class(const mx_opt_t *o, uint32_t v);
bool mx_opt_overlaps(const mx_opt_t *o, uint32_t a, uint32_t b);
void mx_opt_live_use(mx_opt_t *o, uint32_t v, uint32_t b, uint32_t point);
void mx_opt_live_in(mx_opt_t *o, uint32_t v, uint32_t b);
void mx_opt_live_snap(mx_opt_t *o, uint32_t snap, uint32_t b, uint32_t point);
uint32_t mx_opt_reads(const mx_opt_t *o, const mx_opt_val_t *val, uint32_t *reads);
void mx_opt_liveness(mx_opt_t *o);
void mx_opt_join(mx_opt_t *o);
bool mx_opt_is_placed(const mx_opt_t *o, uint32_t v);
bool mx_opt_has_result(mx_opt_op_t op);

void mx_opt_emit_entry_tail(mx_opt_t *o);
void mx_opt_emit(mx_opt_t *o);
mx_opt_loc_t mx_opt_loc(const mx_opt_t *o, uint32_t v);
int32_t mx_opt_loc_disp(const mx_opt_loc_t *loc);
mx_x64_reg_t mx_opt_loc_base(const mx_opt_loc_t *loc);
bool mx_opt_is_mem(const mx_opt_loc_t *loc);
bool mx_opt_loc_same(const mx_opt_loc_t *a, const mx_opt_loc_t *b);
mx_x64_reg_t mx_opt_use_g(mx_opt_t *o, uint32_t v, mx_x64_reg_t scratch);
uint32_t mx_opt_use_x(mx_opt_t *o, uint32_t v, uint32_t scratch);
mx_x64_reg_t mx_opt_dst_g(const mx_opt_t *o, uint32_t v);
uint32_t mx_opt_dst_x(const mx_opt_t *o, uint32_t v);
void mx_opt_done_g(mx_opt_t *o, uint32_t v, mx_x64_reg_t r);
void mx_opt_done_x(mx_opt_t *o, uint32_t v, uint32_t x);
void mx_opt_cmp(mx_opt_t *o, uint32_t a, uint32_t b);
void mx_opt_fail(mx_opt_t *o, mx_x64_cc_t cc, uint32_t snap);
mx_x64_alu_t mx_opt_alu_of(mx_opt_op_t op);
mx_opt_mem_t mx_opt_mem_of(mx_opt_t *o, uint32_t load);
void mx_opt_emit_lea(mx_opt_t *o, uint32_t v);
void mx_opt_emit_andn(mx_opt_t *o, uint32_t v);
void mx_opt_emit_rmw(mx_opt_t *o, uint32_t v);
mx_opt_recip_t mx_opt_recip(const mx_opt_t *o, uint32_t v);
void mx_opt_emit_recip(mx_opt_t *o, uint32_t v, mx_opt_recip_t recip);
void mx_opt_emit_alu_mem(mx_opt_t *o, uint32_t v);
void mx_opt_emit_alu(mx_opt_t *o, uint32_t v);
void mx_opt_emit_shift(mx_opt_t *o, uint32_t v);
void mx_opt_emit_divc(mx_opt_t *o, uint32_t v);
void mx_opt_emit_div(mx_opt_t *o, uint32_t v);
void mx_opt_emit_select(mx_opt_t *o, uint32_t v);
void mx_opt_emit_float(mx_opt_t *o, uint32_t v);
void mx_opt_emit_load(mx_opt_t *o, uint32_t v);
void mx_opt_emit_store(mx_opt_t *o, uint32_t v);
void mx_opt_emit_guard(mx_opt_t *o, uint32_t v);
void mx_opt_emit_val(mx_opt_t *o, uint32_t v);
void mx_opt_emit_move(mx_opt_t *o, const mx_opt_move_t *move);
void mx_opt_emit_moves(mx_opt_t *o, uint32_t from, uint32_t to);
uint32_t mx_opt_moves(const mx_opt_t *o, uint32_t from, uint32_t to, mx_opt_move_t *moves);
void mx_opt_leave_at(mx_opt_t *o, mx_opt_exit_t exit);
void mx_opt_fail_noted(mx_opt_t *o, const mx_opt_val_t *val, const mx_opt_mem_t *at);
void mx_opt_emit_kind(mx_opt_t *o, uint32_t v);
void mx_opt_goto(mx_opt_t *o, uint32_t to, uint8_t *site);
bool mx_opt_is_back(const mx_opt_t *o, uint32_t from, uint32_t to);
uint8_t *mx_opt_fail_stub(mx_opt_t *o, uint32_t snap);
void mx_opt_emit_slot_way(mx_opt_t *o, const mx_opt_val_t *val, uint32_t slot, uint8_t *fail);
void mx_opt_emit_slot(mx_opt_t *o, uint32_t v);
void mx_opt_emit_char(mx_opt_t *o, uint32_t v);
void mx_opt_emit_floor(mx_opt_t *o, uint32_t v);
void mx_opt_emit_whole(mx_opt_t *o, uint32_t v);
void mx_opt_emit_methods(mx_opt_t *o, uint32_t v);
bool mx_opt_is_kept(mx_x64_reg_t r);
uint32_t mx_opt_save_bit(const mx_opt_t *o, uint32_t v);
mx_opt_touch_t mx_opt_touch_of(const mx_opt_t *o, uint32_t v);
void mx_opt_emit_saves(mx_opt_t *o, uint32_t v, uint32_t slots, bool is_restore);
double mx_opt_zero_from(const mx_opt_t *o, const mx_opt_val_t *val);
void mx_opt_emit_math(mx_opt_t *o, uint32_t v);
void mx_opt_emit_chain_way(mx_opt_t *o, const mx_opt_val_t *val, const mx_code_chain_t *chain, uint8_t *absent, uint8_t *fail);
void mx_opt_emit_chain(mx_opt_t *o, uint32_t v);
void mx_opt_emit_std(mx_opt_t *o, uint32_t v);
void mx_opt_emit_pair(mx_opt_t *o, uint32_t v);
void mx_opt_emit_only(mx_opt_t *o, uint32_t v);
void mx_opt_cmp_kind(mx_opt_t *o, const mx_opt_mem_t *at, mx_kind_t kind);
void mx_opt_emit_number(mx_opt_t *o, uint32_t v);
void mx_opt_emit_upval_at(mx_opt_t *o, uint32_t v);
void mx_opt_emit_upval_set(mx_opt_t *o, uint32_t v);
void mx_opt_emit_put(mx_opt_t *o, mx_x64_reg_t base, mx_x64_reg_t index, uint32_t v);
void mx_opt_emit_append(mx_opt_t *o, uint32_t v);
void mx_opt_emit_barrier(mx_opt_t *o, uint32_t v);
void mx_opt_emit_upval_near(mx_opt_t *o, uint32_t v);
void mx_opt_emit_upval(mx_opt_t *o, uint32_t v);
void mx_opt_emit_near(mx_opt_t *o, const uint8_t *top, mx_x64_reg_t d, mx_x64_reg_t t, int32_t at);
void mx_opt_emit_entries(mx_opt_t *o, uint32_t v);
void mx_opt_emit_absent(mx_opt_t *o, uint32_t v);
void mx_opt_emit_edge(mx_opt_t *o, uint32_t from, uint32_t i, uint32_t next);
uint32_t mx_opt_past_blank(const mx_opt_t *o, uint32_t to);
void mx_opt_emit_jcc(mx_opt_t *o, mx_x64_cc_t cc, uint32_t b, uint32_t i);
void mx_opt_emit_term(mx_opt_t *o, uint32_t b, uint32_t next);
void mx_opt_emit_exit(mx_opt_t *o, const mx_opt_exit_t *exit);
void mx_opt_emit_head(mx_opt_t *o);
void mx_opt_emit_state(mx_opt_t *o, const mx_opt_snap_t *snap);
void mx_opt_emit_frames(mx_opt_t *o, uint32_t f);
void mx_opt_emit_room(mx_opt_t *o);

bool mx_opt_is_index(const mx_opt_t *o, uint32_t v, uint32_t head, uint32_t phi);
bool mx_opt_is_lane(const mx_opt_t *o, uint32_t v, uint32_t head);
bool mx_opt_is_apart(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t store);
uint32_t mx_opt_body_uses(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v);
mx_opt_sum_t mx_opt_sum_of(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t phi, uint32_t latch);
bool mx_opt_role_of(mx_opt_t *o, const mx_opt_wide_t *w, uint32_t head, uint32_t v);
mx_opt_wide_t mx_opt_wide_of(mx_opt_t *o, uint32_t head);
bool mx_opt_is_direct(const mx_opt_t *o, uint32_t v);
uint32_t mx_opt_lane_take(mx_opt_t *o, mx_opt_wide_t *w);
void mx_opt_lane_input(mx_opt_t *o, mx_opt_wide_t *w, uint32_t head, uint32_t v);
void mx_opt_lane_inputs(mx_opt_t *o, mx_opt_wide_t *w, uint32_t head);
uint32_t mx_opt_last_use(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v);
void mx_opt_lane_assign(mx_opt_t *o, mx_opt_wide_t *w, uint32_t head);
void mx_opt_lane_mask(mx_opt_t *o, const mx_opt_val_t *val, bool *is_inverted);
void mx_opt_lane_load(mx_opt_t *o, uint32_t v, uint32_t x);
uint32_t mx_opt_lane_use(mx_opt_t *o, uint32_t v, uint32_t scratch);
uint8_t mx_opt_lane_op(mx_opt_op_t op);
bool mx_opt_is_spread(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v);
bool mx_opt_is_address(const mx_opt_t *o, const mx_opt_wide_t *w, uint32_t v);
uint32_t mx_opt_lane_bits(const mx_opt_t *o, uint32_t v, uint32_t depth);
void mx_opt_wide_index(mx_opt_t *o, uint32_t v, uint32_t phi, uint32_t at);
uint32_t mx_opt_wide_small(mx_opt_t *o, const mx_opt_wide_t *w, uint8_t **skips, uint32_t n);
void mx_opt_wide_stride(mx_opt_t *o, const mx_opt_wide_t *w);
void mx_opt_wide_mul(mx_opt_t *o, uint32_t v);
void mx_opt_wide_i2f(mx_opt_t *o, uint32_t v);
void mx_opt_wide_val(mx_opt_t *o, uint32_t v);
void mx_opt_wide_fold(mx_opt_t *o, const mx_opt_sum_t *sum);
void mx_opt_wide_sum(mx_opt_t *o, const mx_opt_sum_t *sum);
void mx_opt_wide_left(mx_opt_t *o, const mx_opt_wide_t *w);
void mx_opt_wide_enter(mx_opt_t *o, const mx_opt_wide_t *w);
void mx_opt_wide_leave(mx_opt_t *o, const mx_opt_wide_t *w);
uint32_t mx_opt_wide_alias(mx_opt_t *o, const mx_opt_wide_t *w, uint8_t **skips);
void mx_opt_emit_wide(mx_opt_t *o, uint32_t head);

mx_opt_pace_t mx_opt_rt_pace(mx_t *vm, mx_version_t *rb);
bool mx_opt_starts_append(mx_t *vm, mx_version_t *rb, const mx_val_t *base);
void mx_opt_settle(mx_t *vm, mx_version_t *rb, const mx_val_t *base);
bool mx_opt_rt_grow(mx_t *vm, mx_obj_table_t *tbl);
void mx_opt_rt_far(mx_t *vm, const mx_opt_far_t *far);
void mx_opt_rest(mx_version_t *rb);
void mx_opt_retry(mx_t *vm, mx_version_t *rb, const mx_val_t *base, bool is_over);
void mx_opt_rt_entry(mx_t *vm, mx_version_t *rb, const mx_val_t *base);
mx_opt_site_t mx_opt_site_of(mx_t *vm, mx_version_t *rb, mx_hop_t hop, const uint8_t *ip);
uint8_t *mx_opt_out_code(mx_t *vm, const mx_version_t *rb, const mx_opt_out_t *out, const mx_opt_site_t *site);
uint8_t *mx_opt_rt_miss(mx_t *vm, mx_version_t *rb, mx_opt_out_t *out);
void mx_opt_emit_miss_tail(mx_opt_t *o);
uint8_t *mx_opt_rt_side(mx_t *vm, mx_code_edge_t *edge, mx_version_t *from, mx_version_t *rb);
void mx_opt_rt_heat(mx_t *vm, mx_version_t *rb, mx_version_t *first, const mx_val_t *base, uint8_t *site, size_t len);
uint64_t mx_opt_rt_mixed(mx_t *vm, const mx_version_t *rb, const mx_val_t *base);
bool mx_opt_rt_learn(mx_t *vm, mx_version_t *rb, const mx_val_t *base, bool is_often);
bool mx_opt_note_learn(mx_t *vm, mx_version_t *rb, const mx_opt_note_t *note, uint64_t ref);
mx_kind_t mx_opt_note_kind(const mx_opt_note_t *note, const mx_opt_note_t *at, uint64_t ref);

#endif

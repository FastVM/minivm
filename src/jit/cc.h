
#pragma once

#if !defined(MX_HEADER_JIT_CC)
#define MX_HEADER_JIT_CC

#include "jit.h"
#include "x64.h"
#include "../ir/ir.h"
#include "../lua/rt/api/std.h"
#include "../lua/rt/lua.h"
#include "../lua/rt/meta.h"
#include "../lua/rt/prim.h"
#include "../run/thread.h"
#include "../run/unit.h"
#include "../value/obj.h"
#include "../value/table.h"
#include "../vm/gc.h"

#define MX_JIT_REGION_BYTES ((size_t)1 << 28)
#define MX_JIT_MARGIN 65536
#define MX_JIT_CHUNK_BYTES ((size_t)1 << 19)
#define MX_JIT_CHUNK_NONE UINT32_MAX
#define MX_JIT_HOP_ROOM 8192
#define MX_JIT_NONE 0xff
#define MX_JIT_NGPR 10
#define MX_JIT_NXMM 13
#define MX_JIT_XMM_STILL 13
#define MX_JIT_XMM_SCRATCH 15
#define MX_JIT_STITCH_MAX 64
#define MX_JIT_STITCH_SKEW 16
#if !defined(MX_JIT_WIDEN_AFTER)
#define MX_JIT_WIDEN_AFTER 20000
#endif
#define MX_JIT_WAIT_COMPILES 10
#define MX_JIT_WAIT_MAX 100
#define MX_JIT_LOOP_REACH 4
#define MX_JIT_PICK_SKEW 16
#define MX_JIT_RECOMPILE_MAX 8
#define MX_JIT_INLINE_DEPTH 3
#define MX_JIT_INLINE_MAX 24
#define MX_JIT_INLINE_BLOCKS 16
#define MX_JIT_INLINE_SELF_BLOCKS 8
#define MX_JIT_MISS_RECOMPILE 511
_Static_assert(MX_JIT_MISS_RECOMPILE << (MX_JIT_RECOMPILE_MAX - 1) <= UINT16_MAX,"the most misses a version waits for fit misses");
#define MX_JIT_WANT_MAX 32
#define MX_JIT_HEAD_ALIGN 128
#define MX_JIT_JMP_BYTES 5
#define MX_JIT_RETUNE_AFTER 1024
#define MX_JIT_FACT (UINT32_C(1) << 31)
#define MX_JIT_FACT_UPVAL (UINT32_C(1) << 30)
#define MX_JIT_FACT_SLOT (UINT32_C(1) << 29)
#define MX_JIT_FACT_ARRAY (UINT32_C(1) << 28)
#define MX_JIT_FACT_ALT (UINT32_C(1) << 27)
#define MX_JIT_FACT_INHERIT (UINT32_C(1) << 26)
#define MX_JIT_ENTRY_KEY (UINT64_C(1) << 32)
#define MX_JIT_CLASS_KEY UINT64_C(1)
#define MX_JIT_REUSE_DEPTH 3
#define MX_JIT_WALK_SKIP 3
#define MX_JIT_BLANK_BITS 9
#define MX_JIT_UPSLOT_SHIFT 20
#define MX_JIT_EDGE_SIDE (UINT32_C(1) << 30)
#define MX_JIT_KEY_BLOCK ((UINT64_C(1) << 48) - 1)
#define MX_JIT_NHOME (MX_JIT_NGPR + MX_JIT_NXMM)
#define MX_JIT_XMM_ID 16
#define MX_JIT_NPHYS (MX_JIT_XMM_ID + MX_JIT_NXMM)
#define MX_JIT_DEFER_MAX 4
#define MX_JIT_DEFER_ALIASES 6
#define MX_JIT_DEFER_WORDS 4
#define MX_JIT_DEFER_SAVED 8
#define MX_JIT_DEFER_AT (8 + (int32_t)(sizeof(mx_obj_t) * MX_RUN_SMALL))
#define MX_JIT_FRAME_BYTES (MX_JIT_DEFER_AT + (int32_t)(sizeof(uint64_t) * MX_JIT_DEFER_WORDS * MX_JIT_DEFER_MAX))
#define MX_JIT_GROW_SAVED 7
#define MX_JIT_SINK_AT 128
_Static_assert(MX_JIT_SINK_AT + 8 * MX_TABLE_INLINE_ARRAY <= MX_JIT_FRAME_BYTES, "sunk elements fit the jit frame");

typedef uint8_t mx_jit_slot_t;
enum {
    MX_JIT_SLOT_HOP,
    MX_JIT_SLOT_CMP,
    MX_JIT_SLOT_SET,
    MX_JIT_SLOT_GET_SK,
    MX_JIT_SLOT_GET_IR,
    MX_JIT_SLOT_GET_IK,
    MX_JIT_SLOT_GET_VAR,
    MX_JIT_SLOT_GET_METHOD,
    MX_JIT_SLOT_GET_UPVAL,
    MX_JIT_SLOT_CALL_FAST,
    MX_JIT_SLOT_TABLE_NEW,
    MX_JIT_SLOT_CONCAT,
    MX_JIT_SLOT_CLOSURE,
    MX_JIT_SLOT_CLOSE,
    MX_JIT_SLOT_EQ_STR,
    MX_JIT_SLOT_T_EQ_STR,
    MX_JIT_SLOT_LINK,
    MX_JIT_SLOT_DELIVER,
    MX_JIT_SLOT_FFI,
    MX_JIT_SLOT_FFI_AFTER,
    MX_JIT_SLOT_RETURN,
    MX_JIT_SLOT_CALL_LUA,
    MX_JIT_SLOT_TAILCALL_LUA,
    MX_JIT_SLOT_CELL,
    MX_JIT_SLOT_UNPACK,
    MX_JIT_SLOT_HEAD_MISS,
    MX_JIT_SLOT_RETURN_VALS,
    MX_JIT_SLOT_PROBE,
    MX_JIT_SLOT_PROBE_INT,
    MX_JIT_SLOT_PROBE_FLOAT,
    MX_JIT_SLOT_STRCAT,
    MX_JIT_SLOT_CHAIN,
    MX_JIT_SLOT_RET_WAYS,
    MX_JIT_SLOT_DELIVER2,
    MX_JIT_SLOT_DELIVER3,
    MX_JIT_SLOT_NEXT,
    MX_JIT_SLOT_LOOKUP,
    MX_JIT_SLOT_LOOKUP_REF,
    MX_JIT_SLOT_PROBE_REF,
    MX_JIT_SLOT_T_FFI,
    MX_JIT_SLOT_T_FFI_AFTER,
    MX_JIT_SLOT_T_CALL_LUA,
    MX_JIT_SLOT_T_TAILCALL_LUA,
    MX_JIT_SLOT_T_RETURN,
    MX_JIT_SLOT_T_GET_SK,
    MX_JIT_SLOT_T_GET_IR,
    MX_JIT_SLOT_T_GET_IK,
    MX_JIT_SLOT_T_GET_VAR,
    MX_JIT_SLOT_T_GET_METHOD,
    MX_JIT_SLOT_T_GET_UPVAL,
    MX_JIT_SLOT_MISS,
    MX_JIT_SLOT_CORO,
    MX_JIT_SLOT_T_CORO,
    MX_JIT_SLOT_RETUNE,
    MX_JIT_SLOT_WIDEN,
    MX_JIT_SLOT_META,
    MX_JIT_SLOT_T_META,
    MX_JIT_SLOT_UNDEFER,
    MX_JIT_SLOT_T_UNDEFER,
    MX_JIT_SLOT_OPT_MISS,
    MX_JIT_SLOT_OPT_SIDE,
    MX_JIT_SLOT_OPT_ENTRY,
    MX_JIT_SLOT_OPT_HEAT,
    MX_JIT_SLOT_OPT_GROW,
    MX_JIT_SLOT_T_OPT_GROW,
    MX_JIT_SLOT_OPT_BARRIER,
    MX_JIT_SLOT_T_OPT_BARRIER,
    MX_JIT_SLOT_OPT_FAR,
    MX_JIT_SLOT_T_OPT_FAR,
    MX_JIT_SLOT_UPVAL,
    MX_JIT_SLOT_T_UPVAL,
    MX_JIT_SLOT_T_CLOSE,
    MX_JIT_SLOT_NOTE_SEEN,
    MX_JIT_SLOT_T_PROTECT,
    MX_JIT_SLOT_T_PACK,
    MX_JIT_SLOT_T_PACK_N,
    MX_JIT_SLOT_COUNT,
};

typedef uint8_t mx_jit_isa_t;
enum {
    MX_JIT_ISA_SSE2,
    MX_JIT_ISA_AVX,
};

typedef uint8_t mx_jit_fpu_t;
enum {
    MX_JIT_FPU_UNIFIED,
    MX_JIT_FPU_SPLIT,
};

typedef uint8_t mx_jit_form_t;
enum {
    MX_JIT_FORM_RR,
    MX_JIT_FORM_RI,
    MX_JIT_FORM_IR,
};

typedef uint8_t mx_jit_lend_t;
enum {
    MX_JIT_LEND_NONE,
    MX_JIT_LEND_CLEAN,
    MX_JIT_LEND_DIRTY,
};

typedef uint8_t mx_jit_range_t;
enum {
    MX_JIT_RANGE_NONE,
    MX_JIT_RANGE_SOFT_LE,
    MX_JIT_RANGE_SOFT_LT,
    MX_JIT_RANGE_LE,
    MX_JIT_RANGE_LT,
    MX_JIT_RANGE_COVER,
};

typedef uint8_t mx_jit_match_t;
enum {
    MX_JIT_MATCH_EXACT,
    MX_JIT_MATCH_GUARDED,
};

typedef uint8_t mx_jit_plan_t;
enum {
    MX_JIT_PLAN_NONE,
    MX_JIT_PLAN_TAKEN,
    MX_JIT_PLAN_OTHER,
};

typedef struct mx_jit_cache_t mx_jit_cache_t;
typedef struct mx_jit_cc_t mx_jit_cc_t;
typedef struct mx_jit_opnd_t mx_jit_opnd_t;
typedef struct mx_jit_home_t mx_jit_home_t;
typedef struct mx_jit_move_t mx_jit_move_t;
typedef struct mx_jit_inline_t mx_jit_inline_t;
typedef struct mx_jit_way_t mx_jit_way_t;
typedef struct mx_jit_pair_way_t mx_jit_pair_way_t;
typedef struct mx_jit_miss_t mx_jit_miss_t;
typedef struct mx_jit_ways_t mx_jit_ways_t;
typedef struct mx_jit_sink_t mx_jit_sink_t;
typedef struct mx_jit_snug_t mx_jit_snug_t;
typedef struct mx_jit_defer_t mx_jit_defer_t;
typedef struct mx_jit_undefer_t mx_jit_undefer_t;
typedef struct mx_jit_pure_t mx_jit_pure_t;
typedef struct mx_jit_fold_t mx_jit_fold_t;
typedef struct mx_jit_want_t mx_jit_want_t;
typedef struct mx_jit_reach_t mx_jit_reach_t;
typedef struct mx_jit_mul_t mx_jit_mul_t;
typedef struct mx_jit_pick_t mx_jit_pick_t;
typedef struct mx_jit_inner_t mx_jit_inner_t;
typedef struct mx_jit_held_t mx_jit_held_t;
typedef struct mx_jit_span_t mx_jit_span_t;
typedef struct mx_jit_spans_t mx_jit_spans_t;

struct mx_jit_span_t {
    uintptr_t lo;
    uintptr_t hi;
    mx_unit_t *unit;
};

struct mx_jit_spans_t {
    mx_jit_span_t *ptr;
    size_t len;
    size_t cap;
    uintptr_t lo;
    uintptr_t hi;
};

struct mx_jit_want_t {
    uint32_t abs;
    mx_kind_t kind;
};

struct mx_jit_reach_t {
    uint32_t table;
    uint32_t index;
};

struct mx_jit_inner_t {
    const uint8_t *code;
    uint32_t index;
    uint32_t limit;
};

struct mx_jit_mul_t {
    uint32_t fp;
    uint32_t run;
    uint32_t a;
    uint32_t b;
};

struct mx_jit_pick_t {
    uint64_t imm;
    uint32_t out;
    uint32_t src;
    bool is_reg: 1;
    bool is_add: 1;
    bool is_valid: 1;
};

struct mx_jit_held_t {
    uint64_t key;
    uint32_t table;
    uint32_t value;
    mx_kind_t kind;
};

struct mx_jit_way_t {
    uint8_t *code;
    mx_kind_t kind;
};

struct mx_jit_pair_way_t {
    uint8_t *code;
    mx_kind_t k0;
    mx_kind_t k1;
};

struct mx_jit_miss_t {
    uint8_t *start;
    uint8_t *found;
    uint8_t *absent;
};

struct mx_jit_ways_t {
    uint64_t keys[MX_RESUME_WAYS];
    uint8_t *codes[MX_RESUME_WAYS];
    uint32_t n;
};

struct mx_jit_cache_t {
    uint64_t bits;
    uint32_t reg;
    uint32_t age;
    uint32_t lent;
    uint32_t limit;
    mx_kind_t kind;
    mx_jit_lend_t lend;
    mx_jit_range_t range;
    bool is_used: 1;
    bool is_dirty: 1;
    bool is_pinned: 1;
    bool is_const: 1;
};

struct mx_jit_home_t {
    uint64_t bits;
    uint32_t reg;
    uint32_t lent;
    uint32_t limit;
    mx_kind_t kind;
    uint8_t phys;
    mx_jit_lend_t lend;
    mx_jit_range_t range;
    bool is_dirty: 1;
    bool is_const: 1;
};

struct mx_jit_move_t {
    uint8_t src;
    uint8_t dst;
};

struct mx_jit_inline_t {
    const mx_resume_t *rec;
    mx_version_t *rb;
    uint8_t *code;
    uint8_t *tail;
    uint8_t *link_tail;
    uint64_t fn_bits;
    uint32_t fn_reg;
    uint32_t extra;
    uint32_t k;
    uint32_t nregs;
    uint32_t frame;
    uint32_t room;
    uint32_t chain;
};

struct mx_jit_sink_t {
    const uint8_t *ip;
    uint32_t abs;
    uint32_t len;
    uint32_t cap;
    mx_kind_t kinds[MX_TABLE_INLINE_ARRAY];
};

struct mx_jit_defer_t {
    uint64_t keys[MX_TABLE_SNUG_FIELDS];
    mx_kind_t kinds[MX_TABLE_SNUG_FIELDS];
    uint32_t abs[MX_JIT_DEFER_ALIASES];
    uint32_t n;
    uint32_t used;
    uint8_t size;
    bool has_meta: 1;
};

_Static_assert(MX_TABLE_SNUG_FIELDS + 1 <= MX_JIT_DEFER_WORDS, "deferred fields and the metatable fit their slots");

struct mx_jit_undefer_t {
    mx_jit_defer_t defer;
    uint32_t off;
    uint32_t index;
};

struct mx_jit_snug_t {
    uint32_t abs;
    uint32_t used;
    uint8_t size;
    uint64_t keys[MX_TABLE_SNUG_CAP];
};

struct mx_jit_fold_t {
    uint8_t *at;
    uint8_t *end;
    const uint8_t *ip;
    int32_t disp;
    mx_x64_reg_t d;
    mx_x64_reg_t a;
    mx_x64_reg_t b;
};

struct mx_jit_pure_t {
    uint32_t a;
    uint32_t b;
    uint32_t out;
};

struct mx_jit_label_t {
    uint8_t *code;
    uint8_t *at;
    uint32_t chain;
    uint32_t lazy;
    uint32_t nhome;
    uint32_t calm;
    mx_jit_sink_t sink;
    mx_jit_snug_t snug;
    mx_jit_defer_t defers[MX_JIT_DEFER_MAX];
    mx_jit_home_t homes[MX_JIT_NHOME];
};

struct mx_jit_pend_t {
    uint8_t *code;
    uint8_t *from;
    uint8_t *call_ip;
    uint64_t call_key;
    mx_resume_t *back;
    uint32_t back_by;
    uint8_t *site;
    mx_version_t *rb;
    uint8_t *tail;
    uint8_t *link_tail;
    uint32_t off;
    uint32_t nregs;
    uint32_t frame;
    uint32_t room;
    uint32_t chain;
    uint32_t ninline;
    uint32_t nhome;
    uint32_t val_out;
    uint32_t calm;
    uint32_t lazy;
    mx_kind_t val_kind;
    bool has_val: 1;
    mx_jit_defer_t defers[MX_JIT_DEFER_MAX];
    mx_jit_inline_t stack[MX_JIT_INLINE_DEPTH];
    mx_jit_home_t homes[MX_JIT_NHOME];
};

struct mx_jit_cc_t {
    mx_t *vm;
    mx_version_t *rb;
    uint8_t *code;
    uint8_t *first;
    uint8_t *ip;
    uint8_t *entry;
    uint8_t *tail;
    uint8_t *link_tail;
    uint8_t *hop_exit;
    uint8_t *slow_join;
    uint8_t *first_tail;
    uint8_t *fact_label;
    uint8_t *head_label;
    uint8_t *count_at;
    size_t count_len;
    mx_jit_label_t *labels;
    mx_jit_pend_t *pend;
    mx_x64_t hot;
    mx_x64_t cold;
    uint32_t nregs;
    uint32_t frame;
    uint32_t room;
    uint32_t age;
    uint32_t nhead;
    uint32_t nsnap;
    uint32_t nseen;
    uint32_t nlabels;
    uint32_t npend;
    uint32_t pend_at;
    uint32_t off;
    uint32_t chain;
    uint32_t next_chain;
    uint32_t ninline;
    uint32_t inlined;
    uint32_t lazy;
    uint32_t fresh;
    uint32_t fresh_len;
    uint32_t fresh_cap;
    uint32_t upalias;
    uint32_t upalias_index;
    uint32_t calm;
    uint32_t nwants;
    uint32_t nreaches;
    uint32_t ninner;
    mx_jit_inner_t inner[MX_JIT_NGPR];
    uint8_t sharp;
    mx_jit_isa_t isa;
    mx_jit_fpu_t fpu;
    uint32_t head_fp;
    uint32_t head_run;
    uint64_t redef;
    mx_jit_mul_t last_mul;
    mx_jit_mul_t head_mul;
    mx_jit_held_t held;
    mx_jit_want_t wants[MX_JIT_NGPR];
    mx_jit_reach_t reaches[MX_JIT_NGPR];
    mx_jit_sink_t sink;
    mx_jit_snug_t snug;
    mx_jit_defer_t defers[MX_JIT_DEFER_MAX];
    mx_jit_fold_t fold;
    mx_kind_t fresh_kinds[MX_TABLE_INLINE_ARRAY];
    mx_jit_cache_t g[16];
    mx_jit_cache_t x[MX_JIT_NXMM];
    mx_jit_home_t head[MX_JIT_NHOME];
    mx_jit_home_t snap[MX_JIT_NHOME];
    mx_jit_home_t seen[MX_JIT_NGPR];
    mx_jit_inline_t stack[MX_JIT_INLINE_DEPTH];
    mx_resume_t *tail_rec;
};

struct mx_jit_opnd_t {
    uint64_t value;
    bool is_imm: 1;
};

extern const mx_x64_reg_t mx_jit_gprs[MX_JIT_NGPR];

static inline uint32_t mx_jit_key_len(uint64_t key) {
    return (uint32_t)(key >> 48) & 0x3fff;
}

static inline mx_kind_t mx_jit_key_kind(uint64_t key, uint32_t n, uint32_t i) {
    if (n <= 3) {
        return (mx_kind_t)(key >> (16 * i));
    } else if (n <= 6) {
        return (mx_kind_t)((key >> (8 * i)) & 0xff);
    } else {
        return (mx_kind_t)key;
    }
}

#include "arith.h"
#include "branch.h"
#include "call.h"
#include "defer.h"
#include "dispatch.h"
#include "emit.h"
#include "exit.h"
#include "fact.h"
#include "get.h"
#include "init.h"
#include "intrinsic.h"
#include "regs.h"
#include "ret.h"
#include "sink.h"
#include "str.h"
#include "stub.h"
#include "table.h"
#include "unit.h"
#include "upval.h"

#endif

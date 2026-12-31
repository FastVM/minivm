
#pragma once

#if !defined(MX_HEADER_RUN_HOP)
#define MX_HEADER_RUN_HOP

#include "../value/kind.h"
#include "../value/table.h"
#include "../version/version.h"

#define MX_CODE_SEAM_MAX 4
#define MX_CODE_CHAIN_LEVELS 4
#define MX_CODE_CHAIN_WAYS 2
#define MX_CODE_CHAIN_PROBES 8
#define MX_CODE_CHAIN_NOTES 16

typedef uint32_t mx_hop_t;
enum {
    MX_HOP_MOVE_R,
    MX_HOP_MOVE_I,
    MX_HOP_SET_KIND,
    MX_HOP_ADD_I64_RR,
    MX_HOP_ADD_I64_RI,
    MX_HOP_ADD_I64_IR,
    MX_HOP_SUB_I64_RR,
    MX_HOP_SUB_I64_RI,
    MX_HOP_SUB_I64_IR,
    MX_HOP_MUL_I64_RR,
    MX_HOP_MUL_I64_RI,
    MX_HOP_MUL_I64_IR,
    MX_HOP_IDIV_I64_RR,
    MX_HOP_IDIV_I64_RI,
    MX_HOP_IDIV_I64_IR,
    MX_HOP_MOD_I64_RR,
    MX_HOP_MOD_I64_RI,
    MX_HOP_MOD_I64_IR,
    MX_HOP_BAND_I64_RR,
    MX_HOP_BAND_I64_RI,
    MX_HOP_BAND_I64_IR,
    MX_HOP_BOR_I64_RR,
    MX_HOP_BOR_I64_RI,
    MX_HOP_BOR_I64_IR,
    MX_HOP_BXOR_I64_RR,
    MX_HOP_BXOR_I64_RI,
    MX_HOP_BXOR_I64_IR,
    MX_HOP_SHL_I64_RR,
    MX_HOP_SHL_I64_RI,
    MX_HOP_SHL_I64_IR,
    MX_HOP_SHR_I64_RR,
    MX_HOP_SHR_I64_RI,
    MX_HOP_SHR_I64_IR,
    MX_HOP_ADD_F64_RR,
    MX_HOP_ADD_F64_RI,
    MX_HOP_ADD_F64_IR,
    MX_HOP_SUB_F64_RR,
    MX_HOP_SUB_F64_RI,
    MX_HOP_SUB_F64_IR,
    MX_HOP_MUL_F64_RR,
    MX_HOP_MUL_F64_RI,
    MX_HOP_MUL_F64_IR,
    MX_HOP_DIV_F64_RR,
    MX_HOP_DIV_F64_RI,
    MX_HOP_DIV_F64_IR,
    MX_HOP_IDIV_F64_RR,
    MX_HOP_IDIV_F64_RI,
    MX_HOP_IDIV_F64_IR,
    MX_HOP_MOD_F64_RR,
    MX_HOP_MOD_F64_RI,
    MX_HOP_MOD_F64_IR,
    MX_HOP_POW_F64_RR,
    MX_HOP_POW_F64_RI,
    MX_HOP_POW_F64_IR,
    MX_HOP_TO_F64,
    MX_HOP_TO_F64_ADD_F64_RR,
    MX_HOP_TO_F64_ADD_F64_RI,
    MX_HOP_TO_F64_ADD_F64_IR,
    MX_HOP_TO_F64_SUB_F64_RR,
    MX_HOP_TO_F64_SUB_F64_RI,
    MX_HOP_TO_F64_SUB_F64_IR,
    MX_HOP_TO_F64_MUL_F64_RR,
    MX_HOP_TO_F64_MUL_F64_RI,
    MX_HOP_TO_F64_MUL_F64_IR,
    MX_HOP_TO_F64_DIV_F64_RR,
    MX_HOP_TO_F64_DIV_F64_RI,
    MX_HOP_TO_F64_DIV_F64_IR,
    MX_HOP_MUL_ADD_F64_A,
    MX_HOP_MUL_ADD_F64_B,
    MX_HOP_MUL_SUB_F64_A,
    MX_HOP_MUL_SUB_F64_B,
    MX_HOP_ADD_POW_F64,
    MX_HOP_SHL_BOR_I64,
    MX_HOP_SHL_BXOR_I64,
    MX_HOP_SHR_BOR_I64,
    MX_HOP_SHR_BXOR_I64,
    MX_HOP_DIV_INT_INT,
    MX_HOP_POW_INT_INT,
    MX_HOP_NEG_I64,
    MX_HOP_NEG_F64,
    MX_HOP_BNOT_I64,
    MX_HOP_LEN_STR,
    MX_HOP_LEN_TABLE,
    MX_HOP_TOSTR_I64,
    MX_HOP_TOSTR_F64,
    MX_HOP_CONCAT,
    MX_HOP_CONCAT_SI,
    MX_HOP_CONCAT_IS,
    MX_HOP_CONCAT_SIS,
    MX_HOP_TABLE_NEW,
    MX_HOP_TABLE_SET,
    MX_HOP_TABLE_SET_SK,
    MX_HOP_TABLE_SET_IR,
    MX_HOP_TABLE_SET_IK,
    MX_HOP_TABLE_INIT,
    MX_HOP_TABLE_INIT_IK,
    MX_HOP_TABLE_INIT_SK,
    MX_HOP_CLOSURE,
    MX_HOP_VARARGS,
    MX_HOP_UNPACK,
    MX_HOP_UPVAL_SET,
    MX_HOP_UPVAL_GUARD,
    MX_HOP_CLOSE,
    MX_HOP_HOOK,
    MX_HOP_GOTO,
    MX_HOP_GOTO_HOT,
    MX_HOP_BR_BOOL,
    MX_HOP_BR_LT_I64_RR,
    MX_HOP_BR_LT_I64_RI,
    MX_HOP_BR_LT_I64_IR,
    MX_HOP_BR_LE_I64_RR,
    MX_HOP_BR_LE_I64_RI,
    MX_HOP_BR_LE_I64_IR,
    MX_HOP_BR_EQ_I64_RR,
    MX_HOP_BR_EQ_I64_RI,
    MX_HOP_BR_EQ_I64_IR,
    MX_HOP_BR_LT_F64_RR,
    MX_HOP_BR_LT_F64_RI,
    MX_HOP_BR_LT_F64_IR,
    MX_HOP_BR_LE_F64_RR,
    MX_HOP_BR_LE_F64_RI,
    MX_HOP_BR_LE_F64_IR,
    MX_HOP_BR_EQ_F64_RR,
    MX_HOP_BR_EQ_F64_RI,
    MX_HOP_BR_EQ_F64_IR,
    MX_HOP_BR_LT_INT_F64,
    MX_HOP_BR_LE_INT_F64,
    MX_HOP_BR_EQ_INT_F64,
    MX_HOP_BR_LT_F64_INT,
    MX_HOP_BR_LE_F64_INT,
    MX_HOP_BR_LT_STR,
    MX_HOP_BR_LE_STR,
    MX_HOP_BR_EQ_STR,
    MX_HOP_BR_EQ_STR_I,
    MX_HOP_MATCH_STR,
    MX_HOP_UPVAL_GUARD_PAIR,
    MX_HOP_UPVAL_GUARD_CALL,
    MX_HOP_TABLE_GET_SK_EQ_ON,
    MX_HOP_STEP_RR,
    MX_HOP_STEP_RI,
    MX_HOP_BR_EQ_RAW,
    MX_HOP_ADD_I64_RI_BR_LT_RR,
    MX_HOP_ADD_I64_RI_BR_LT_RI,
    MX_HOP_ADD_I64_RI_BR_LE_RR,
    MX_HOP_ADD_I64_RI_BR_LE_RI,
    MX_HOP_ADD_I64_RI_BR_EQ_RR,
    MX_HOP_ADD_I64_RI_BR_EQ_RI,
    MX_HOP_ADD_I64_RI_GOTO,
    MX_HOP_ADD_I64_RR_GOTO,
    MX_HOP_ADD_F64_RR_GOTO,
    MX_HOP_TABLE_GET,
    MX_HOP_TABLE_GET_SK,
    MX_HOP_TABLE_GET_IR,
    MX_HOP_TABLE_GET_IK,
    MX_HOP_METHOD_GET_SK,
    MX_HOP_UPVAL_GET,
    MX_HOP_UPVAL_TEST,
    MX_HOP_TABLE_GET_SK_ON,
    MX_HOP_TABLE_GET_SK_CLASS_ON,
    MX_HOP_TABLE_GET_IR_ON,
    MX_HOP_TABLE_GET_IK_ON,
    MX_HOP_UPVAL_GET_ON,
    MX_HOP_TABLE_GET_STR_ON,
    MX_HOP_TABLE_GET_F64_ON,
    MX_HOP_CALL_FAST_ON,
    MX_HOP_CALL_MATH_ON,
    MX_HOP_CALL_VOID_ON,
    MX_HOP_CALL_ASSERT_ON,
    MX_HOP_CALL_PAIRS_ON,
    MX_HOP_CALL_IPAIRS_ON,
    MX_HOP_CALL_NEXT_FIRST_ON,
    MX_HOP_CALL_NEXT_INT_ON,
    MX_HOP_CALL_NEXT_ON,
    MX_HOP_CALL_INEXT_ON,
    MX_HOP_CALL_TYPE_ON,
    MX_HOP_MOD_F64_POW2,
    MX_HOP_CELL,
    MX_HOP_META_OP,
    MX_HOP_META_CMP,
    MX_HOP_CALL_LUA,
    MX_HOP_CALL,
    MX_HOP_CALL_FAST,
    MX_HOP_CALL_NEXT,
    MX_HOP_CALL_INEXT,
    MX_HOP_CALL_YIELD,
    MX_HOP_CALL_RESUME,
    MX_HOP_CALL_TYPE,
    MX_HOP_CALL_META,
    MX_HOP_TAILCALL_LUA,
    MX_HOP_RETURN0,
    MX_HOP_RETURN1,
    MX_HOP_RETURN,
    MX_HOP_ENTRY,
    MX_HOP_COUNT,
};

_Static_assert(MX_HOP_COUNT <= MX_STATS_HOPS, "jit exit stats are indexed by hop");

typedef uint8_t mx_code_array_t;
enum {
    MX_CODE_ARRAY_TYPED,
    MX_CODE_ARRAY_HOLED,
    MX_CODE_ARRAY_MIXED,
};

typedef struct mx_code_t mx_code_t;
typedef struct mx_code_arg_t mx_code_arg_t;
typedef struct mx_code_edge_t mx_code_edge_t;
typedef struct mx_code_hot_t mx_code_hot_t;
typedef struct mx_code_void_t mx_code_void_t;
typedef struct mx_code_way_t mx_code_way_t;
typedef struct mx_code_class_t mx_code_class_t;
typedef struct mx_code_level_t mx_code_level_t;
typedef struct mx_code_chain_t mx_code_chain_t;
typedef struct mx_code_chains_t mx_code_chains_t;
typedef struct mx_code_entry_t mx_code_entry_t;
typedef struct mx_code_rr_t mx_code_rr_t;
typedef struct mx_code_move_i_t mx_code_move_i_t;
typedef struct mx_code_set_kind_t mx_code_set_kind_t;
typedef struct mx_code_rrr_t mx_code_rrr_t;
typedef struct mx_code_rri_t mx_code_rri_t;
typedef struct mx_code_mod_t mx_code_mod_t;
typedef struct mx_code_rr_rec_t mx_code_rr_rec_t;
typedef struct mx_code_rrr_rec_t mx_code_rrr_rec_t;
typedef struct mx_code_rri_rec_t mx_code_rri_rec_t;
typedef struct mx_code_table_new_t mx_code_table_new_t;
typedef struct mx_code_table_set_t mx_code_table_set_t;
typedef struct mx_code_table_set_sk_t mx_code_table_set_sk_t;
typedef struct mx_code_table_set_ir_t mx_code_table_set_ir_t;
typedef struct mx_code_table_set_ik_t mx_code_table_set_ik_t;
typedef struct mx_code_table_init_t mx_code_table_init_t;
typedef struct mx_code_table_init_ik_t mx_code_table_init_ik_t;
typedef struct mx_code_table_init_sk_t mx_code_table_init_sk_t;
typedef struct mx_code_closure_t mx_code_closure_t;
typedef struct mx_code_varargs_t mx_code_varargs_t;
typedef struct mx_code_unpack_t mx_code_unpack_t;
typedef struct mx_code_upval_set_t mx_code_upval_set_t;
typedef struct mx_code_upval_guard_t mx_code_upval_guard_t;
typedef struct mx_code_close_t mx_code_close_t;
typedef struct mx_code_hook_t mx_code_hook_t;
typedef struct mx_code_goto_t mx_code_goto_t;
typedef struct mx_code_br_t mx_code_br_t;
typedef struct mx_code_br_rr_t mx_code_br_rr_t;
typedef struct mx_code_br_ri_t mx_code_br_ri_t;
typedef struct mx_code_get_t mx_code_get_t;
typedef struct mx_code_get_sk_t mx_code_get_sk_t;
typedef struct mx_code_get_ir_t mx_code_get_ir_t;
typedef struct mx_code_get_ik_t mx_code_get_ik_t;
typedef struct mx_code_method_get_t mx_code_method_get_t;
typedef struct mx_code_upval_get_t mx_code_upval_get_t;
typedef struct mx_code_seam_t mx_code_seam_t;
typedef struct mx_code_side_t mx_code_side_t;
typedef struct mx_code_exit_t mx_code_exit_t;
typedef struct mx_code_step_t mx_code_step_t;
typedef struct mx_code_match_way_t mx_code_match_way_t;
typedef struct mx_code_match_t mx_code_match_t;
typedef struct mx_code_upval_test_t mx_code_upval_test_t;
typedef struct mx_code_cell_t mx_code_cell_t;
typedef struct mx_code_meta_op_t mx_code_meta_op_t;
typedef struct mx_code_meta_cmp_t mx_code_meta_cmp_t;
typedef struct mx_code_call_lua_t mx_code_call_lua_t;
typedef struct mx_code_tailcall_lua_t mx_code_tailcall_lua_t;
typedef struct mx_code_call_t mx_code_call_t;
typedef struct mx_code_return1_t mx_code_return1_t;
typedef struct mx_code_return_t mx_code_return_t;

struct __attribute__((packed)) mx_code_t {
    void *hop;
};

struct __attribute__((packed)) mx_code_arg_t {
    uint64_t value;
    uint16_t tag;
};

struct __attribute__((packed)) mx_code_edge_t {
    mx_ir_block_t *block;
    uint8_t *code;
};

struct __attribute__((packed)) mx_code_hot_t {
    uint8_t *code;
    mx_kind_t kind;
    mx_kind_t alt_kind;
    uint8_t *alt_code;
};

struct __attribute__((packed)) mx_code_void_t {
    const mx_resume_t *late;
    uint32_t slot;
    uint32_t alt;
    mx_code_way_t *ways;
};

struct __attribute__((packed)) mx_code_way_t {
    mx_obj_table_t *meta;
    mx_table_entry_t *entries;
    uint8_t *code;
    uintptr_t key;
    uint64_t handler;
    uint32_t slot;
};

struct __attribute__((packed)) mx_code_class_t {
    uint32_t index;
    uint8_t size;
    bool is_known: 1;
};

struct mx_code_level_t {
    uint32_t index;
    uint8_t size;
    uint8_t probes;
    bool is_empty: 1;
    bool is_clear: 1;
    bool has_hole: 1;
};

struct mx_code_chain_t {
    mx_code_level_t levels[MX_CODE_CHAIN_LEVELS];
    mx_unit_ref_t *meta;
    uint32_t slot;
    uint8_t n;
    bool is_absent: 1;
};

struct mx_code_chains_t {
    mx_code_chain_t ways[MX_CODE_CHAIN_WAYS];
    uint8_t n;
};

struct __attribute__((packed)) mx_code_entry_t {
    void *hop;
    uint8_t *entry;
    uint32_t count;
};

struct __attribute__((packed)) mx_code_rr_t {
    void *hop;
    uint32_t out;
    uint32_t a;
};

struct __attribute__((packed)) mx_code_move_i_t {
    void *hop;
    uint32_t out;
    uint64_t bits;
};

struct __attribute__((packed)) mx_code_set_kind_t {
    void *hop;
    uint32_t slot;
    mx_kind_t kind;
};

struct __attribute__((packed)) mx_code_rrr_t {
    void *hop;
    uint32_t out;
    uint32_t a;
    uint32_t b;
};

struct __attribute__((packed)) mx_code_rri_t {
    void *hop;
    uint32_t out;
    uint32_t a;
    uint64_t imm;
};

struct __attribute__((packed)) mx_code_mod_t {
    void *hop;
    uint32_t out;
    uint32_t a;
    double by;
    double inverse;
};

struct __attribute__((packed)) mx_code_rr_rec_t {
    void *hop;
    uint32_t out;
    uint32_t a;
    const mx_resume_t *late;
    mx_code_way_t *ways;
};

struct __attribute__((packed)) mx_code_rrr_rec_t {
    void *hop;
    uint32_t out;
    uint32_t a;
    uint32_t b;
    const mx_resume_t *late;
};

struct __attribute__((packed)) mx_code_rri_rec_t {
    void *hop;
    uint32_t out;
    uint32_t a;
    uint64_t imm;
    const mx_resume_t *late;
};

struct __attribute__((packed)) mx_code_table_new_t {
    void *hop;
    uint32_t out;
    uint32_t hint;
};

struct __attribute__((packed)) mx_code_table_set_t {
    void *hop;
    mx_code_arg_t t;
    mx_code_arg_t k;
    mx_code_arg_t v;
    mx_code_void_t desc;
    mx_code_array_t array;
};

struct __attribute__((packed)) mx_code_table_set_sk_t {
    void *hop;
    uint32_t t;
    uint32_t kinds;
    uint64_t key;
    mx_code_arg_t v;
    mx_code_void_t desc;
};

struct __attribute__((packed)) mx_code_table_set_ir_t {
    void *hop;
    uint32_t t;
    uint32_t k;
    mx_code_arg_t v;
    mx_code_void_t desc;
    mx_code_array_t array;
};

struct __attribute__((packed)) mx_code_table_set_ik_t {
    void *hop;
    uint32_t t;
    int64_t k;
    mx_code_arg_t v;
    mx_code_void_t desc;
    mx_code_array_t array;
};

struct __attribute__((packed)) mx_code_table_init_t {
    void *hop;
    uint32_t t;
    mx_code_arg_t k;
    mx_code_arg_t v;
};

struct __attribute__((packed)) mx_code_table_init_ik_t {
    void *hop;
    uint32_t t;
    int64_t k;
    mx_code_arg_t v;
};

struct __attribute__((packed)) mx_code_table_init_sk_t {
    void *hop;
    uint32_t t;
    uint64_t key;
    mx_code_arg_t v;
    uint32_t slot;
};

struct __attribute__((packed)) mx_code_closure_t {
    void *hop;
    uint32_t out;
    mx_ir_block_t *child;
    uint32_t kslot;
    mx_kind_t kinds[];
};

struct __attribute__((packed)) mx_code_varargs_t {
    void *hop;
    uint32_t out;
    bool has_n;
    bool is_kept;
};

struct __attribute__((packed)) mx_code_unpack_t {
    void *hop;
    uint32_t pack;
    const mx_resume_t *rec;
    bool has_n;
    bool is_kept;
};

struct __attribute__((packed)) mx_code_upval_set_t {
    void *hop;
    uint32_t index;
    mx_code_arg_t v;
};

struct __attribute__((packed)) mx_code_upval_guard_t {
    void *hop;
    uint32_t out;
    uint32_t index;
    mx_kind_t kind;
    const mx_resume_t *late;
};

struct __attribute__((packed)) mx_code_close_t {
    void *hop;
    uint32_t from;
};

struct __attribute__((packed)) mx_code_hook_t {
    void *hop;
    const mx_resume_t *rec;
    uint8_t event;
};

struct __attribute__((packed)) mx_code_goto_t {
    void *hop;
    mx_code_edge_t edge;
};

struct __attribute__((packed)) mx_code_br_t {
    void *hop;
    mx_code_edge_t edges[2];
    uint32_t a;
};

struct __attribute__((packed)) mx_code_br_rr_t {
    void *hop;
    mx_code_edge_t edges[2];
    uint32_t a;
    uint32_t b;
};

struct __attribute__((packed)) mx_code_br_ri_t {
    void *hop;
    mx_code_edge_t edges[2];
    uint32_t a;
    uint64_t imm;
};

struct __attribute__((packed)) mx_code_get_t {
    void *hop;
    uint32_t out;
    mx_code_arg_t t;
    mx_code_arg_t k;
    const mx_resume_t *rec;
    mx_code_hot_t hot;
    mx_code_array_t array;
    mx_code_class_t in;
};

struct __attribute__((packed)) mx_code_get_sk_t {
    void *hop;
    uint32_t out;
    uint32_t t;
    uint64_t key;
    const mx_resume_t *rec;
    uint32_t slot;
    uint32_t alt;
    uint32_t kinds;
    uint8_t room;
    mx_code_hot_t hot;
    mx_code_chains_t *chains;
    mx_code_way_t *ways;
    mx_code_class_t in;
    uint8_t notes;
};

struct __attribute__((packed)) mx_code_get_ir_t {
    void *hop;
    uint32_t out;
    uint32_t t;
    uint32_t k;
    const mx_resume_t *rec;
    mx_code_hot_t hot;
    mx_code_way_t *ways;
    mx_code_array_t array;
};

struct __attribute__((packed)) mx_code_get_ik_t {
    void *hop;
    uint32_t out;
    uint32_t t;
    int64_t k;
    const mx_resume_t *rec;
    mx_code_hot_t hot;
    mx_code_way_t *ways;
    mx_code_array_t array;
};

#define MX_CODE_GET_SK_PLAIN offsetof(mx_code_get_sk_t, chains)
#define MX_CODE_GET_IR_PLAIN offsetof(mx_code_get_ir_t, ways)
#define MX_CODE_GET_IK_PLAIN offsetof(mx_code_get_ik_t, ways)

struct __attribute__((packed)) mx_code_method_get_t {
    void *hop;
    uint32_t out;
    uint32_t t;
    uint64_t key;
    const mx_resume_t *rec;
    uint32_t slot;
    mx_kind_t kind;
    mx_code_hot_t hot;
};

struct __attribute__((packed)) mx_code_upval_get_t {
    void *hop;
    uint32_t out;
    uint32_t index;
    const mx_resume_t *rec;
    mx_kind_t *seen;
    mx_code_hot_t hot;
};

struct __attribute__((packed)) mx_code_seam_t {
    mx_kind_t kinds[MX_CODE_SEAM_MAX];
    mx_version_t *rb;
};

struct mx_code_side_t {
    mx_ir_block_t *block;
    const mx_kind_t *kinds;
    uint32_t nkinds;
};

struct __attribute__((packed)) mx_code_exit_t {
    uint8_t *code;
    const mx_code_side_t *side;
};

struct __attribute__((packed)) mx_code_step_t {
    void *hop;
    uint32_t a;
    uint32_t reg;
    uint64_t b;
    int64_t by;
    mx_code_exit_t next;
    mx_code_exit_t done;
};

struct __attribute__((packed)) mx_code_match_way_t {
    uint64_t key;
    mx_code_exit_t exit;
};

struct __attribute__((packed)) mx_code_match_t {
    void *hop;
    uint32_t a;
    uint32_t n;
    mx_code_exit_t other;
    mx_code_match_way_t ways[];
};

struct __attribute__((packed)) mx_code_upval_test_t {
    void *hop;
    uint32_t index;
    bool leaves_on: 1;
    mx_code_exit_t exit;
};

struct __attribute__((packed)) mx_code_cell_t {
    void *hop;
    uint32_t reg;
    uint32_t slot;
    const mx_resume_t *rec;
};

struct __attribute__((packed)) mx_code_meta_op_t {
    void *hop;
    mx_op_t op;
    uint8_t nargs;
    const mx_resume_t *rec;
    mx_code_arg_t args[];
};

struct __attribute__((packed)) mx_code_meta_cmp_t {
    void *hop;
    mx_op_t op;
    const mx_resume_t *rec;
    mx_code_arg_t a;
    mx_code_arg_t b;
};

struct __attribute__((packed)) mx_code_call_lua_t {
    void *hop;
    uint32_t fn;
    uint32_t shift;
    uint32_t room;
    uint16_t n;
    bool is_spread;
    const mx_resume_t *rec;
    mx_resume_cache_t cache;
    mx_code_arg_t args[];
};

struct __attribute__((packed)) mx_code_tailcall_lua_t {
    void *hop;
    uint32_t fn;
    uint16_t n;
    bool is_spread;
    mx_resume_cache_t cache;
    mx_code_arg_t args[];
};

struct __attribute__((packed)) mx_code_call_t {
    void *hop;
    mx_code_arg_t fn;
    uint16_t n;
    bool is_spread;
    const mx_resume_t *rec;
    uint64_t ffi;
    union {
        mx_ffi_fast_t *fast;
        mx_num_fn_t *math;
    };
    mx_code_arg_t args[];
};

struct __attribute__((packed)) mx_code_return1_t {
    void *hop;
    mx_code_arg_t v;
};

struct __attribute__((packed)) mx_code_return_t {
    void *hop;
    uint16_t n;
    bool is_spread;
    mx_code_arg_t args[];
};

static inline void *mx_code_hop(const uint8_t *ip) {
    return ((const mx_code_t *)(const void *)ip)->hop;
}

static inline mx_version_t *mx_code_version(const uint8_t *code) {
    mx_version_t *rb;
    memcpy(&rb, code - sizeof(rb), sizeof(rb));
    return rb;
}

static inline void mx_code_slot_note(mx_code_get_sk_t *op, uint32_t slot) {
    op->alt = op->slot;
    op->slot = slot;
    uint8_t size = 0;
    while (mx_table_hash_cap_of(size) <= slot) {
        size += 1;
    }
    op->room = mx_table_room_of(size);
}

static inline uint32_t mx_code_kinds_of(mx_kind_t kind) {
    return MX_KIND_STRING | ((uint32_t)kind << 16);
}

static inline void mx_code_hot_note(mx_code_hot_t *hot, mx_kind_t kind, uint8_t *code) {
    if (hot->kind == MX_KIND_MIXED) {
        hot->kind = kind;
        hot->code = code;
    } else if (hot->alt_kind == MX_KIND_MIXED && hot->kind != kind) {
        hot->alt_kind = kind;
        hot->alt_code = code;
    }
}

static inline bool mx_code_hot_settle(mx_code_hot_t *hot, mx_kind_t kind, uint8_t *code) {
    mx_code_hot_note(hot, kind, code);
    return hot->kind == kind;
}

static inline bool mx_code_is_reg(const mx_code_arg_t *arg) {
    return (arg->tag & 1) == 0;
}

static inline const mx_code_seam_t *mx_code_call_seam(const mx_code_call_t *op) {
    return (const mx_code_seam_t *)(const void *)(op->args + op->n);
}

static inline mx_code_entry_t *mx_code_entry(uint8_t *code) {
    return (mx_code_entry_t *)(void *)code;
}

static inline mx_code_way_t *mx_code_call_ways(mx_code_call_t *op) {
    return (mx_code_way_t *)(void *)(op->args + op->n);
}

static inline mx_code_way_t *mx_code_meta_ways(mx_code_meta_op_t *op) {
    return (mx_code_way_t *)(void *)(op->args + op->nargs);
}

static inline mx_code_way_t *mx_code_cmp_ways(mx_code_meta_cmp_t *op) {
    return (mx_code_way_t *)(void *)(op + 1);
}

#endif

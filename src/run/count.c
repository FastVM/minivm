
#include "count.h"

#if MX_HOP_STAT

const char *const mx_count_names[MX_HOP_COUNT] = {
    [MX_HOP_MOVE_R] = "MOVE_R",
    [MX_HOP_MOVE_I] = "MOVE_I",
    [MX_HOP_SET_KIND] = "SET_KIND",
    [MX_HOP_ADD_I64_RR] = "ADD_I64_RR",
    [MX_HOP_ADD_I64_RI] = "ADD_I64_RI",
    [MX_HOP_ADD_I64_IR] = "ADD_I64_IR",
    [MX_HOP_SUB_I64_RR] = "SUB_I64_RR",
    [MX_HOP_SUB_I64_RI] = "SUB_I64_RI",
    [MX_HOP_SUB_I64_IR] = "SUB_I64_IR",
    [MX_HOP_MUL_I64_RR] = "MUL_I64_RR",
    [MX_HOP_MUL_I64_RI] = "MUL_I64_RI",
    [MX_HOP_MUL_I64_IR] = "MUL_I64_IR",
    [MX_HOP_IDIV_I64_RR] = "IDIV_I64_RR",
    [MX_HOP_IDIV_I64_RI] = "IDIV_I64_RI",
    [MX_HOP_IDIV_I64_IR] = "IDIV_I64_IR",
    [MX_HOP_MOD_I64_RR] = "MOD_I64_RR",
    [MX_HOP_MOD_I64_RI] = "MOD_I64_RI",
    [MX_HOP_MOD_I64_IR] = "MOD_I64_IR",
    [MX_HOP_BAND_I64_RR] = "BAND_I64_RR",
    [MX_HOP_BAND_I64_RI] = "BAND_I64_RI",
    [MX_HOP_BAND_I64_IR] = "BAND_I64_IR",
    [MX_HOP_BOR_I64_RR] = "BOR_I64_RR",
    [MX_HOP_BOR_I64_RI] = "BOR_I64_RI",
    [MX_HOP_BOR_I64_IR] = "BOR_I64_IR",
    [MX_HOP_BXOR_I64_RR] = "BXOR_I64_RR",
    [MX_HOP_BXOR_I64_RI] = "BXOR_I64_RI",
    [MX_HOP_BXOR_I64_IR] = "BXOR_I64_IR",
    [MX_HOP_SHL_I64_RR] = "SHL_I64_RR",
    [MX_HOP_SHL_I64_RI] = "SHL_I64_RI",
    [MX_HOP_SHL_I64_IR] = "SHL_I64_IR",
    [MX_HOP_SHR_I64_RR] = "SHR_I64_RR",
    [MX_HOP_SHR_I64_RI] = "SHR_I64_RI",
    [MX_HOP_SHR_I64_IR] = "SHR_I64_IR",
    [MX_HOP_ADD_F64_RR] = "ADD_F64_RR",
    [MX_HOP_ADD_F64_RI] = "ADD_F64_RI",
    [MX_HOP_ADD_F64_IR] = "ADD_F64_IR",
    [MX_HOP_SUB_F64_RR] = "SUB_F64_RR",
    [MX_HOP_SUB_F64_RI] = "SUB_F64_RI",
    [MX_HOP_SUB_F64_IR] = "SUB_F64_IR",
    [MX_HOP_MUL_F64_RR] = "MUL_F64_RR",
    [MX_HOP_MUL_F64_RI] = "MUL_F64_RI",
    [MX_HOP_MUL_F64_IR] = "MUL_F64_IR",
    [MX_HOP_DIV_F64_RR] = "DIV_F64_RR",
    [MX_HOP_DIV_F64_RI] = "DIV_F64_RI",
    [MX_HOP_DIV_F64_IR] = "DIV_F64_IR",
    [MX_HOP_IDIV_F64_RR] = "IDIV_F64_RR",
    [MX_HOP_IDIV_F64_RI] = "IDIV_F64_RI",
    [MX_HOP_IDIV_F64_IR] = "IDIV_F64_IR",
    [MX_HOP_MOD_F64_RR] = "MOD_F64_RR",
    [MX_HOP_MOD_F64_RI] = "MOD_F64_RI",
    [MX_HOP_MOD_F64_IR] = "MOD_F64_IR",
    [MX_HOP_POW_F64_RR] = "POW_F64_RR",
    [MX_HOP_POW_F64_RI] = "POW_F64_RI",
    [MX_HOP_POW_F64_IR] = "POW_F64_IR",
    [MX_HOP_TO_F64] = "TO_F64",
    [MX_HOP_TO_F64_ADD_F64_RR] = "TO_F64_ADD_F64_RR",
    [MX_HOP_TO_F64_ADD_F64_RI] = "TO_F64_ADD_F64_RI",
    [MX_HOP_TO_F64_ADD_F64_IR] = "TO_F64_ADD_F64_IR",
    [MX_HOP_TO_F64_SUB_F64_RR] = "TO_F64_SUB_F64_RR",
    [MX_HOP_TO_F64_SUB_F64_RI] = "TO_F64_SUB_F64_RI",
    [MX_HOP_TO_F64_SUB_F64_IR] = "TO_F64_SUB_F64_IR",
    [MX_HOP_TO_F64_MUL_F64_RR] = "TO_F64_MUL_F64_RR",
    [MX_HOP_TO_F64_MUL_F64_RI] = "TO_F64_MUL_F64_RI",
    [MX_HOP_TO_F64_MUL_F64_IR] = "TO_F64_MUL_F64_IR",
    [MX_HOP_TO_F64_DIV_F64_RR] = "TO_F64_DIV_F64_RR",
    [MX_HOP_TO_F64_DIV_F64_RI] = "TO_F64_DIV_F64_RI",
    [MX_HOP_TO_F64_DIV_F64_IR] = "TO_F64_DIV_F64_IR",
    [MX_HOP_MUL_ADD_F64_A] = "MUL_ADD_F64_A",
    [MX_HOP_MUL_ADD_F64_B] = "MUL_ADD_F64_B",
    [MX_HOP_MUL_SUB_F64_A] = "MUL_SUB_F64_A",
    [MX_HOP_MUL_SUB_F64_B] = "MUL_SUB_F64_B",
    [MX_HOP_ADD_POW_F64] = "ADD_POW_F64",
    [MX_HOP_SHL_BOR_I64] = "SHL_BOR_I64",
    [MX_HOP_SHL_BXOR_I64] = "SHL_BXOR_I64",
    [MX_HOP_SHR_BOR_I64] = "SHR_BOR_I64",
    [MX_HOP_SHR_BXOR_I64] = "SHR_BXOR_I64",
    [MX_HOP_DIV_INT_INT] = "DIV_INT_INT",
    [MX_HOP_POW_INT_INT] = "POW_INT_INT",
    [MX_HOP_NEG_I64] = "NEG_I64",
    [MX_HOP_NEG_F64] = "NEG_F64",
    [MX_HOP_BNOT_I64] = "BNOT_I64",
    [MX_HOP_LEN_STR] = "LEN_STR",
    [MX_HOP_LEN_TABLE] = "LEN_TABLE",
    [MX_HOP_TOSTR_I64] = "TOSTR_I64",
    [MX_HOP_TOSTR_F64] = "TOSTR_F64",
    [MX_HOP_CONCAT] = "CONCAT",
    [MX_HOP_CONCAT_SI] = "CONCAT_SI",
    [MX_HOP_CONCAT_IS] = "CONCAT_IS",
    [MX_HOP_CONCAT_SIS] = "CONCAT_SIS",
    [MX_HOP_TABLE_NEW] = "TABLE_NEW",
    [MX_HOP_TABLE_SET] = "TABLE_SET",
    [MX_HOP_TABLE_SET_SK] = "TABLE_SET_SK",
    [MX_HOP_TABLE_SET_IR] = "TABLE_SET_IR",
    [MX_HOP_TABLE_SET_IK] = "TABLE_SET_IK",
    [MX_HOP_TABLE_INIT] = "TABLE_INIT",
    [MX_HOP_TABLE_INIT_IK] = "TABLE_INIT_IK",
    [MX_HOP_TABLE_INIT_SK] = "TABLE_INIT_SK",
    [MX_HOP_CLOSURE] = "CLOSURE",
    [MX_HOP_VARARGS] = "VARARGS",
    [MX_HOP_UNPACK] = "UNPACK",
    [MX_HOP_UPVAL_SET] = "UPVAL_SET",
    [MX_HOP_UPVAL_GUARD] = "UPVAL_GUARD",
    [MX_HOP_CLOSE] = "CLOSE",
    [MX_HOP_HOOK] = "HOOK",
    [MX_HOP_GOTO] = "GOTO",
    [MX_HOP_GOTO_HOT] = "GOTO_HOT",
    [MX_HOP_BR_BOOL] = "BR_BOOL",
    [MX_HOP_BR_LT_I64_RR] = "BR_LT_I64_RR",
    [MX_HOP_BR_LT_I64_RI] = "BR_LT_I64_RI",
    [MX_HOP_BR_LT_I64_IR] = "BR_LT_I64_IR",
    [MX_HOP_BR_LE_I64_RR] = "BR_LE_I64_RR",
    [MX_HOP_BR_LE_I64_RI] = "BR_LE_I64_RI",
    [MX_HOP_BR_LE_I64_IR] = "BR_LE_I64_IR",
    [MX_HOP_BR_EQ_I64_RR] = "BR_EQ_I64_RR",
    [MX_HOP_BR_EQ_I64_RI] = "BR_EQ_I64_RI",
    [MX_HOP_BR_EQ_I64_IR] = "BR_EQ_I64_IR",
    [MX_HOP_BR_LT_F64_RR] = "BR_LT_F64_RR",
    [MX_HOP_BR_LT_F64_RI] = "BR_LT_F64_RI",
    [MX_HOP_BR_LT_F64_IR] = "BR_LT_F64_IR",
    [MX_HOP_BR_LE_F64_RR] = "BR_LE_F64_RR",
    [MX_HOP_BR_LE_F64_RI] = "BR_LE_F64_RI",
    [MX_HOP_BR_LE_F64_IR] = "BR_LE_F64_IR",
    [MX_HOP_BR_EQ_F64_RR] = "BR_EQ_F64_RR",
    [MX_HOP_BR_EQ_F64_RI] = "BR_EQ_F64_RI",
    [MX_HOP_BR_EQ_F64_IR] = "BR_EQ_F64_IR",
    [MX_HOP_BR_LT_INT_F64] = "BR_LT_INT_F64",
    [MX_HOP_BR_LE_INT_F64] = "BR_LE_INT_F64",
    [MX_HOP_BR_EQ_INT_F64] = "BR_EQ_INT_F64",
    [MX_HOP_BR_LT_F64_INT] = "BR_LT_F64_INT",
    [MX_HOP_BR_LE_F64_INT] = "BR_LE_F64_INT",
    [MX_HOP_BR_LT_STR] = "BR_LT_STR",
    [MX_HOP_BR_LE_STR] = "BR_LE_STR",
    [MX_HOP_BR_EQ_STR] = "BR_EQ_STR",
    [MX_HOP_BR_EQ_STR_I] = "BR_EQ_STR_I",
    [MX_HOP_ADD_I64_RR_GOTO] = "ADD_I64_RR_GOTO",
    [MX_HOP_ADD_F64_RR_GOTO] = "ADD_F64_RR_GOTO",
    [MX_HOP_MATCH_STR] = "MATCH_STR",
    [MX_HOP_UPVAL_GUARD_PAIR] = "UPVAL_GUARD_PAIR",
    [MX_HOP_UPVAL_GUARD_CALL] = "UPVAL_GUARD_CALL",
    [MX_HOP_TABLE_GET_SK_EQ_ON] = "TABLE_GET_SK_EQ_ON",
    [MX_HOP_STEP_RR] = "STEP_RR",
    [MX_HOP_STEP_RI] = "STEP_RI",
    [MX_HOP_BR_EQ_RAW] = "BR_EQ_RAW",
    [MX_HOP_ADD_I64_RI_BR_LT_RR] = "ADD_I64_RI_BR_LT_RR",
    [MX_HOP_ADD_I64_RI_BR_LT_RI] = "ADD_I64_RI_BR_LT_RI",
    [MX_HOP_ADD_I64_RI_BR_LE_RR] = "ADD_I64_RI_BR_LE_RR",
    [MX_HOP_ADD_I64_RI_BR_LE_RI] = "ADD_I64_RI_BR_LE_RI",
    [MX_HOP_ADD_I64_RI_BR_EQ_RR] = "ADD_I64_RI_BR_EQ_RR",
    [MX_HOP_ADD_I64_RI_BR_EQ_RI] = "ADD_I64_RI_BR_EQ_RI",
    [MX_HOP_ADD_I64_RI_GOTO] = "ADD_I64_RI_GOTO",
    [MX_HOP_TABLE_GET] = "TABLE_GET",
    [MX_HOP_TABLE_GET_SK] = "TABLE_GET_SK",
    [MX_HOP_TABLE_GET_IR] = "TABLE_GET_IR",
    [MX_HOP_TABLE_GET_IK] = "TABLE_GET_IK",
    [MX_HOP_METHOD_GET_SK] = "METHOD_GET_SK",
    [MX_HOP_UPVAL_GET] = "UPVAL_GET",
    [MX_HOP_UPVAL_TEST] = "UPVAL_TEST",
    [MX_HOP_TABLE_GET_SK_ON] = "TABLE_GET_SK_ON",
    [MX_HOP_TABLE_GET_SK_CLASS_ON] = "TABLE_GET_SK_CLASS_ON",
    [MX_HOP_TABLE_GET_IR_ON] = "TABLE_GET_IR_ON",
    [MX_HOP_TABLE_GET_IK_ON] = "TABLE_GET_IK_ON",
    [MX_HOP_UPVAL_GET_ON] = "UPVAL_GET_ON",
    [MX_HOP_TABLE_GET_STR_ON] = "TABLE_GET_STR_ON",
    [MX_HOP_TABLE_GET_F64_ON] = "TABLE_GET_F64_ON",
    [MX_HOP_CALL_FAST_ON] = "CALL_FAST_ON",
    [MX_HOP_CALL_MATH_ON] = "CALL_MATH_ON",
    [MX_HOP_CALL_VOID_ON] = "CALL_VOID_ON",
    [MX_HOP_CALL_ASSERT_ON] = "CALL_ASSERT_ON",
    [MX_HOP_CALL_PAIRS_ON] = "CALL_PAIRS_ON",
    [MX_HOP_CALL_IPAIRS_ON] = "CALL_IPAIRS_ON",
    [MX_HOP_CALL_NEXT_FIRST_ON] = "CALL_NEXT_FIRST_ON",
    [MX_HOP_CALL_NEXT_INT_ON] = "CALL_NEXT_INT_ON",
    [MX_HOP_CALL_NEXT_ON] = "CALL_NEXT_ON",
    [MX_HOP_CALL_INEXT_ON] = "CALL_INEXT_ON",
    [MX_HOP_CALL_TYPE_ON] = "CALL_TYPE_ON",
    [MX_HOP_MOD_F64_POW2] = "MOD_F64_POW2",
    [MX_HOP_CELL] = "CELL",
    [MX_HOP_META_OP] = "META_OP",
    [MX_HOP_META_CMP] = "META_CMP",
    [MX_HOP_CALL_LUA] = "CALL_LUA",
    [MX_HOP_CALL] = "CALL",
    [MX_HOP_CALL_FAST] = "CALL_FAST",
    [MX_HOP_CALL_NEXT] = "CALL_NEXT",
    [MX_HOP_CALL_INEXT] = "CALL_INEXT",
    [MX_HOP_CALL_YIELD] = "CALL_YIELD",
    [MX_HOP_CALL_RESUME] = "CALL_RESUME",
    [MX_HOP_CALL_TYPE] = "CALL_TYPE",
    [MX_HOP_CALL_META] = "CALL_META",
    [MX_HOP_TAILCALL_LUA] = "TAILCALL_LUA",
    [MX_HOP_RETURN0] = "RETURN0",
    [MX_HOP_RETURN1] = "RETURN1",
    [MX_HOP_RETURN] = "RETURN",
    [MX_HOP_ENTRY] = "ENTRY",
};

mx_count_t *mx_count_state;

void mx_count_open(void *const *hops) {
    if (mx_count_state == NULL) {
        mx_count_state = mx_mem_calloc(sizeof(mx_count_t));
        mx_count_state->low = UINTPTR_MAX;
        for (mx_hop_t hop = 0; hop < MX_HOP_COUNT; hop++) {
            if ((uintptr_t)hops[hop] < mx_count_state->low) {
                mx_count_state->low = (uintptr_t)hops[hop];
            }
        }
        for (mx_hop_t hop = 0; hop < MX_HOP_COUNT; hop++) {
            mx_count_state->ids[(uintptr_t)hops[hop] - mx_count_state->low] = (uint8_t)hop;
        }
        atexit(mx_count_print);
    }
}

int mx_count_order(const void *a, const void *b) {
    const mx_count_row_t *x = a;
    const mx_count_row_t *y = b;
    return (x->count < y->count) - (x->count > y->count);
}

uint64_t mx_count_rows(mx_count_row_t *rows, const uint64_t *counts, uint32_t n) {
    uint64_t total = 0;
    for (uint32_t i = 0; i < n; i++) {
        rows[i] = (mx_count_row_t) { .count = counts[i], .at = i };
        total += counts[i];
    }
    qsort(rows, n, sizeof(mx_count_row_t), mx_count_order);
    return total;
}

void mx_count_print(void) {
    uint32_t npairs = MX_HOP_COUNT * MX_HOP_COUNT;
    mx_count_row_t *rows = mx_mem_alloc(sizeof(mx_count_row_t) * npairs);
    uint64_t total = mx_count_rows(rows, mx_count_state->singles, MX_HOP_COUNT);
    fprintf(stderr, "%" PRIu64 " hops\n", total);
    for (uint32_t i = 0; i < MX_COUNT_TOP && rows[i].count * 200 > total; i++) {
        fprintf(stderr, "%5.1f%%  %s\n", 100.0 * (double)rows[i].count / (double)total, mx_count_names[rows[i].at]);
    }
    mx_count_rows(rows, mx_count_state->pairs, npairs);
    fprintf(stderr, "pairs\n");
    for (uint32_t i = 0; i < MX_COUNT_TOP && rows[i].count * 100 > total; i++) {
        fprintf(stderr, "%5.1f%%  %s  %s\n", 100.0 * (double)rows[i].count / (double)total, mx_count_names[rows[i].at / MX_HOP_COUNT], mx_count_names[rows[i].at % MX_HOP_COUNT]);
    }
    mx_mem_free(rows);
}

#endif

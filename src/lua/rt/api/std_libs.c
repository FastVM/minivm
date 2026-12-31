
#include "std.h"
#include "../cont.h"
#include "../lua.h"
#include "../meta.h"
#include "../prim.h"
#include "../../../vm/gc.h"
#include "../../../value/kind.h"
#include "../../../value/obj.h"
#include "../../../value/table.h"

const mx_ffi_fast_reg_t mx_std_fasts[] = {
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_type, .fast = mx_ffi_base_type_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_assert, .fast = mx_ffi_base_assert_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_getmetatable, .fast = mx_ffi_base_getmetatable_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_next, .fast = mx_ffi_base_next_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_inext, .fast = mx_ffi_base_inext_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_select, .fast = mx_ffi_base_select_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_rawget, .fast = mx_ffi_base_rawget_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_rawset, .fast = mx_ffi_base_rawset_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_tonumber, .fast = mx_ffi_base_tonumber_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_tostring, .fast = mx_ffi_base_tostring_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_pairs, .fast = mx_ffi_base_pairs_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_ipairs, .fast = mx_ffi_base_ipairs_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_setmetatable, .fast = mx_ffi_base_setmetatable_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_byte, .fast = mx_ffi_string_byte_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_char, .fast = mx_ffi_string_char_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_sub, .fast = mx_ffi_string_sub_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_gsub, .fast = mx_ffi_string_gsub_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_format, .fast = mx_ffi_string_format_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_rep, .fast = mx_ffi_string_rep_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_len, .fast = mx_ffi_string_len_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_type, .fast = mx_ffi_math_type_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_table_pack, .fast = mx_ffi_table_pack_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_log, .fast = mx_ffi_math_log_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_exp, .fast = mx_ffi_math_exp_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_sin, .fast = mx_ffi_math_sin_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_cos, .fast = mx_ffi_math_cos_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_tan, .fast = mx_ffi_math_tan_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_asin, .fast = mx_ffi_math_asin_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_acos, .fast = mx_ffi_math_acos_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_atan, .fast = mx_ffi_math_atan_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_random, .fast = mx_ffi_math_random_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_upper, .fast = mx_ffi_string_upper_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_lower, .fast = mx_ffi_string_lower_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_reverse, .fast = mx_ffi_string_reverse_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_find, .fast = mx_ffi_string_find_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_string_match, .fast = mx_ffi_string_match_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_sqrt, .fast = mx_ffi_math_sqrt_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_floor, .fast = mx_ffi_math_floor_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_ceil, .fast = mx_ffi_math_ceil_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_abs, .fast = mx_ffi_math_abs_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_max, .fast = mx_ffi_math_max_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_min, .fast = mx_ffi_math_min_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_math_tointeger, .fast = mx_ffi_math_tointeger_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_table_insert, .fast = mx_ffi_table_insert_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_table_concat, .fast = mx_ffi_table_concat_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_table_unpack, .fast = mx_ffi_table_unpack_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_table_remove, .fast = mx_ffi_table_remove_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_ffi_base_load, .fast = mx_ffi_base_load_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_prim_list, .fast = mx_prim_list_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_prim_forprep_initial, .fast = mx_prim_forprep_initial_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_prim_forprep_limit, .fast = mx_prim_forprep_limit_fast },
    (mx_ffi_fast_reg_t) { .ffi = mx_prim_forprep_step, .fast = mx_prim_forprep_step_fast },
    (mx_ffi_fast_reg_t) {},
};

const char *const mx_std_lib_names[] = {"_G", "package", "coroutine", "debug", "io", "math", "os", "string", "table", "utf8", NULL};

int32_t mx_std_lib_index(mx_obj_t key) {
    if (!mx_obj_is_string(key)) {
        return -1;
    }
    const char *name = mx_obj_get_string(key)->buf;
    for (int32_t i = 0; mx_std_lib_names[i] != NULL; i++) {
        if (strcmp(name, mx_std_lib_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

void mx_std_libs_snapshot(mx_t *vm) {
    mx_lua_t *lua = mx_lua_of(vm);
    mx_obj_table_t *g = mx_obj_get_table(lua->std);
    mx_obj_table_t *libs = mx_table_new(vm);
    mx_obj_table_t *base = mx_table_new(vm);
    lua->libs = mx_obj_of_table(libs);
    mx_table_set(vm, libs, mx_obj_intern(vm, "_G"), mx_obj_of_table(base));
    mx_table_next_t next = mx_table_next(vm, g, mx_obj_of_nil());
    while (next.step == MX_TABLE_STEP_PAIR) {
        int32_t at = mx_std_lib_index(next.key);
        if (at > 0) {
            mx_table_set(vm, libs, next.key, next.val);
        } else if (at < 0) {
            mx_table_set(vm, base, next.key, next.val);
        }
        next = mx_table_next(vm, g, next.key);
    }
}

void mx_std_lib_open_into(mx_std_state_t *ls, const char *name) {
    mx_std_getglobal(ls, name);
    if (mx_std_isnil(ls, -1)) {
        mx_std_pop(ls, 1);
        mx_std_newtable(ls);
        mx_std_pushvalue(ls, -1);
        mx_std_setglobal(ls, name);
    }
}

void mx_std_open_libs(mx_std_state_t *ls) {
    mx_std_open_base(ls);
    mx_std_open_string(ls);
    mx_std_open_utf8(ls);
    mx_std_open_table(ls);
    mx_std_open_math(ls);
    mx_std_open_os(ls);
    mx_std_open_coroutine(ls);
    mx_std_open_io(ls);
    mx_std_open_debug(ls);
    mx_std_open_vm(ls);
    mx_std_open_package(ls);
}

void mx_std_open_extras(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    mx_obj_table_t *g = mx_obj_get_table(mx_lua_of(vm)->std);
    mx_obj_t tablib = mx_table_get(g, mx_obj_intern(vm, "table"));
    mx_obj_t unpack = mx_table_get(mx_obj_get_table(tablib), mx_obj_intern(vm, "unpack"));
    mx_table_set(vm, g, mx_obj_intern(vm, "unpack"), unpack);
    mx_table_set(vm, g, mx_obj_intern(vm, "callcc"), mx_obj_of_ffi(mx_cont_callcc));
    mx_table_set(vm, g, mx_obj_intern(vm, "callcci"), mx_obj_of_ffi(mx_cont_callcci));
}

void mx_std_setup(mx_t *vm, mx_obj_t globals) {
    mx_lua_t *lua = mx_lua_of(vm);
    vm->fasts = mx_std_fasts;
    mx_thread_t *th = vm->thread;
    uint32_t at = th->top;
    uint32_t saved_frame = th->frame;
    mx_thread_reserve(vm, th, at + 4 + MX_RUN_SLACK);
    th->slots[at].bits = mx_link_make(th->frame, MX_LINK_C);
    th->slots[at + 1].bits = 0;
    *mx_thread_objs(th, at + 2) = mx_obj_of_nil();
    th->frame = at;
    th->top = at + 4;
    mx_std_state_t ls = mx_std_state_enter(vm, mx_thread_objs(th, at + 4), 0, NULL, NULL, false);
    mx_std_open_libs(&ls);
    mx_std_open_extras(&ls);
    th->frame = saved_frame;
    th->top = at;
    mx_obj_t stringlib = mx_table_get(mx_obj_get_table(globals), mx_obj_intern(vm, "string"));
    lua->stringlib = stringlib;
    vm->kinds.ptr[MX_KIND_STRING].get_methods = stringlib;
    mx_obj_table_t *smeta = mx_table_new(vm);
    mx_table_set(vm, smeta, lua->meta_keys[MX_LUA_META_KEY_INDEX], stringlib);
    mx_ffi_t *const arith[] = {
        mx_meta_op_add,
        mx_meta_op_sub,
        mx_meta_op_mul,
        mx_meta_op_div,
        mx_meta_op_idiv,
        mx_meta_op_mod,
        mx_meta_op_pow,
    };
    for (uint32_t i = 0; i < sizeof(arith) / sizeof(arith[0]); i++) {
        mx_table_set(vm, smeta, lua->meta_keys[MX_LUA_META_KEY_ARITH_BASE + i], mx_obj_of_ffi(arith[i]));
    }
    mx_table_set(vm, smeta, lua->meta_keys[MX_LUA_META_KEY_UNM], mx_obj_of_ffi(mx_meta_op_unm));
    lua->string_meta = mx_obj_of_table(smeta);
    lua->type_metas[MX_LUA_TYPE_STRING] = lua->string_meta;
    mx_std_libs_snapshot(vm);
}

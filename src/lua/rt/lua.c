
#include "lua.h"
#include "cont.h"
#include "meta.h"
#include "prim.h"
#include "api/std.h"
#include "../front/parse.h"
#include "../../vm/gc.h"
#include "../../value/obj.h"
#include "../../value/table.h"

const char *const mx_lua_coro_state_names[MX_LUA_CORO_STATE_COUNT] = {
    [MX_LUA_CORO_STATE_SUSPENDED] = "suspended",
    [MX_LUA_CORO_STATE_NORMAL] = "normal",
    [MX_LUA_CORO_STATE_RUNNING] = "running",
    [MX_LUA_CORO_STATE_DEAD] = "dead",
};

const char *const mx_lua_hook_event_names[MX_LUA_HOOK_EVENTS] = {
    [MX_LUA_HOOK_EVENT_CALL] = "call",
    [MX_LUA_HOOK_EVENT_RETURN] = "return",
    [MX_LUA_HOOK_EVENT_LINE] = "line",
    [MX_LUA_HOOK_EVENT_COUNT] = "count",
    [MX_LUA_HOOK_EVENT_TAIL] = "tail call",
};

void mx_lua_close(mx_t *vm) {
    mx_prim_tbc_unwind(vm, vm->main, 0, mx_obj_of_nil());
    mx_gc_finalize_on_close(vm);
    mx_mem_free(vm->lua_state);
    vm->lua_state = NULL;
}

void mx_lua_case_refresh(mx_lua_t *lua) {
    for (size_t c = 0; c < MX_LUA_CASE_CAP; c++) {
        lua->upper[c] = (uint8_t)toupper((int32_t)c);
        lua->lower[c] = (uint8_t)tolower((int32_t)c);
    }
}

void mx_lua_set_arg(mx_t *vm, int32_t argc, char **argv, int32_t script) {
    mx_obj_table_t *arg = mx_table_new(vm);
    int32_t zero;
    if (script >= argc) {
        zero = 0;
    } else {
        zero = script;
    }
    for (int32_t i = 0; i < argc; i++) {
        mx_table_set(vm, arg, mx_obj_of_int(i - zero), mx_obj_new_string(vm, argv[i]));
    }
    mx_table_set(vm, mx_obj_get_table(mx_lua_of(vm)->std), mx_obj_intern(vm, "arg"), mx_obj_of_table(arg));
}

void mx_lua_drop_global(mx_t *vm, mx_obj_table_t *g, mx_obj_table_t *base, const char *name) {
    mx_obj_t key = mx_obj_intern(vm, name);
    mx_table_set(vm, g, key, mx_obj_of_nil());
    mx_table_set(vm, base, key, mx_obj_of_nil());
}

void mx_lua_drop_extensions(mx_t *vm) {
    mx_lua_t *lua = mx_lua_of(vm);
    mx_obj_table_t *g = mx_obj_get_table(lua->std);
    mx_obj_table_t *base = mx_obj_get_table(mx_table_get(mx_obj_get_table(lua->libs), mx_obj_intern(vm, "_G")));
    mx_lua_drop_global(vm, g, base, "callcc");
    mx_lua_drop_global(vm, g, base, "callcci");
    mx_lua_drop_global(vm, g, base, "vm");
    mx_lua_drop_global(vm, g, base, "unpack");
    mx_obj_table_t *tablib = mx_obj_get_table(mx_table_get(g, mx_obj_intern(vm, "table")));
    mx_table_set(vm, tablib, mx_obj_intern(vm, "keys"), mx_obj_of_nil());
    mx_table_set(vm, tablib, mx_obj_intern(vm, "values"), mx_obj_of_nil());
}

void mx_lua_warning(mx_t *vm, const char *msg, bool is_partial) {
    mx_lua_warn_t *w = &mx_lua_of(vm)->warn;
    if (w->fn != NULL) {
        w->fn(w->ud, msg, is_partial);
    } else if (w->is_cont) {
        fputs(msg, stderr);
        if (!is_partial) {
            fputs("\n", stderr);
            w->is_cont = false;
        }
        fflush(stderr);
    } else if (!is_partial && msg[0] == '@') {
        if (strcmp(msg, "@on") == 0) {
            w->is_on = true;
        } else if (strcmp(msg, "@off") == 0) {
            w->is_on = false;
        }
    } else if (w->is_on) {
        fprintf(stderr, "Lua warning: %s", msg);
        if (is_partial) {
            w->is_cont = true;
        } else {
            fputs("\n", stderr);
        }
        fflush(stderr);
    }
}

mx_lua_t *mx_lua_open(mx_t *vm, bool is_noenv) {
    vm->no_gc += 1;
    mx_lua_t *lua = mx_mem_calloc(sizeof(mx_lua_t));
    lua->vm = vm;
    vm->lua_state = lua;
    mx_lua_case_refresh(lua);
    mx_gc_add_root(vm, &lua->std);
    mx_gc_add_root(vm, &lua->registry);
    mx_gc_add_root(vm, &lua->stringlib);
    mx_gc_add_root(vm, &lua->string_meta);
    mx_gc_add_root(vm, &lua->hooks);
    mx_gc_add_root(vm, &lua->file_meta);
    mx_gc_add_root(vm, &lua->io_in_key);
    mx_gc_add_root(vm, &lua->io_out_key);
    mx_gc_add_root(vm, &lua->caller);
    mx_gc_add_root(vm, &lua->light_cfns);
    mx_gc_add_root(vm, &lua->libs);
    mx_gc_add_root(vm, &lua->sorter);
    mx_gc_add_root(vm, &lua->sort_less);
    mx_gc_add_root(vm, &lua->integer_name);
    mx_gc_add_root(vm, &lua->float_name);
    lua->integer_name = mx_obj_intern(vm, "integer");
    lua->float_name = mx_obj_intern(vm, "float");
    for (mx_lua_coro_state_t i = 0; i < MX_LUA_CORO_STATE_COUNT; i++) {
        mx_gc_add_root(vm, &lua->coro_state_names[i]);
        lua->coro_state_names[i] = mx_obj_intern(vm, mx_lua_coro_state_names[i]);
    }
    for (mx_lua_type_t i = 0; i < MX_LUA_TYPE_COUNT; i++) {
        mx_gc_add_root(vm, &lua->type_metas[i]);
        mx_gc_add_root(vm, &lua->type_names[i]);
    }
    for (mx_lua_meta_key_t i = 0; i < MX_LUA_META_KEY_COUNT; i++) {
        mx_gc_add_root(vm, &lua->meta_keys[i]);
    }
    lua->io_in_key = mx_obj_intern(vm, "_IO_input");
    lua->io_out_key = mx_obj_intern(vm, "_IO_output");
    vm->kinds.udata = mx_kind_register(vm, mx_kind_base("userdata"));
    vm->hooks.tbc_unwind = mx_prim_tbc_unwind;
    vm->hooks.gc_finalizer = mx_meta_run_finalizers;
    vm->hooks.cont_done = mx_cont_done;
    mx_meta_open(vm);
    mx_obj_table_t *registry = mx_table_new(vm);
    lua->registry = mx_obj_of_table(registry);
    lua->std = mx_obj_of_table(mx_table_new(vm));
    mx_table_set(vm, registry, mx_obj_of_int(1), mx_obj_of_boolean(false));
    mx_table_set(vm, registry, mx_obj_of_int(MX_STD_RIDX_GLOBALS), lua->std);
    mx_table_set(vm, registry, mx_obj_of_int(MX_STD_RIDX_MAINTHREAD), mx_obj_of_thread(vm->main));
    mx_obj_table_t *light_cfns = mx_table_new(vm);
    light_cfns->meta = mx_table_new(vm);
    mx_table_set(vm, light_cfns->meta, lua->meta_keys[MX_LUA_META_KEY_MODE], mx_obj_intern(vm, "v"));
    lua->light_cfns = mx_obj_of_table(light_cfns);
    if (is_noenv) {
        mx_table_set(vm, registry, mx_obj_intern(vm, "LUA_NOENV"), mx_obj_of_boolean(true));
    }
    mx_std_setup(vm, lua->std);
    vm->no_gc -= 1;
    return lua;
}

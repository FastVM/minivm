
#include "sample.h"

int mx_sample_add(lua_State *L) {
    lua_pushinteger(L, luaL_checkinteger(L, 1) + luaL_checkinteger(L, 2));
    return 1;
}

int mx_sample_fail(lua_State *L) {
    return luaL_error(L, "failed with %s and %d", luaL_checkstring(L, 1), (int)luaL_optinteger(L, 2, 7));
}

int mx_sample_raise(lua_State *L) {
    lua_settop(L, 1);
    return lua_error(L);
}

int mx_sample_counter_step(lua_State *L) {
    lua_pushinteger(L, lua_tointeger(L, lua_upvalueindex(1)) + lua_tointeger(L, lua_upvalueindex(2)));
    lua_copy(L, -1, lua_upvalueindex(1));
    return 1;
}

int mx_sample_counter(lua_State *L) {
    lua_pushinteger(L, luaL_checkinteger(L, 1));
    lua_pushinteger(L, luaL_optinteger(L, 2, 1));
    lua_pushcclosure(L, mx_sample_counter_step, 2);
    return 1;
}

int mx_sample_apply(lua_State *L) {
    lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
    return lua_gettop(L);
}

int mx_sample_try(lua_State *L) {
    int status = lua_pcall(L, lua_gettop(L) - 1, 1, 0);
    lua_pushinteger(L, status);
    lua_insert(L, -2);
    return 2;
}

int mx_sample_sum(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_Number total = 0;
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        total += luaL_checknumber(L, -1);
        lua_pop(L, 1);
    }
    lua_pushnumber(L, total);
    lua_pushinteger(L, luaL_len(L, 1));
    return 2;
}

int mx_sample_keep(lua_State *L) {
    lua_settop(L, 1);
    lua_pushinteger(L, luaL_ref(L, LUA_REGISTRYINDEX));
    return 1;
}

int mx_sample_fetch(lua_State *L) {
    int ref = (int)luaL_checkinteger(L, 1);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
    luaL_unref(L, LUA_REGISTRYINDEX, ref);
    return 1;
}

int mx_sample_describe(lua_State *L) {
    size_t len;
    const char *s = lua_tolstring(L, 2, &len);
    lua_pushfstring(L, "%s:%d:%I:%f:%c:%%", luaL_typename(L, 1), (int)len, lua_tointeger(L, 3), lua_tonumber(L, 4), s[0]);
    return 1;
}

int mx_sample_self(lua_State *L) {
    lua_pushboolean(L, lua_tocfunction(L, 1) == mx_sample_self);
    lua_pushlightuserdata(L, L);
    lua_pushboolean(L, lua_islightuserdata(L, -1) && lua_touserdata(L, -1) == L);
    lua_remove(L, -2);
    return 2;
}

const luaL_Reg mx_sample_funcs[] = {
    { .name = "add", .func = mx_sample_add },
    { .name = "fail", .func = mx_sample_fail },
    { .name = "raise", .func = mx_sample_raise },
    { .name = "counter", .func = mx_sample_counter },
    { .name = "apply", .func = mx_sample_apply },
    { .name = "try", .func = mx_sample_try },
    { .name = "sum", .func = mx_sample_sum },
    { .name = "keep", .func = mx_sample_keep },
    { .name = "fetch", .func = mx_sample_fetch },
    { .name = "describe", .func = mx_sample_describe },
    { .name = "self", .func = mx_sample_self },
    {},
};

int luaopen_sample(lua_State *L) {
    luaL_checkversion(L);
    luaL_newlib(L, mx_sample_funcs);
    lua_pushvalue(L, 1);
    lua_setfield(L, -2, "name");
    lua_pushvalue(L, 2);
    lua_setfield(L, -2, "file");
    return 1;
}

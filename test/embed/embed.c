
#include "embed.h"

void mx_embed_check(int is_true, const char *what, int line) {
    if (!is_true) {
        fprintf(stderr, "embed.c:%d: failed: %s\n", line, what);
        exit(1);
    }
}

int mx_embed_twice(lua_State *L) {
    lua_pushinteger(L, luaL_checkinteger(L, 1) * 2);
    return 1;
}

int mx_embed_protected(lua_State *L) {
    luaL_openlibs(L);
    lua_register(L, "twice", mx_embed_twice);
    lua_pushinteger(L, lua_gettop(L));
    return 1;
}

void mx_embed_warn(void *ud, const char *msg, int tocont) {
    strcat(ud, msg);
    if (!tocont) {
        strcat(ud, ";");
    }
}

void mx_embed_values(void) {
    lua_State *L = luaL_newstate();
    MX_EMBED_CHECK(L != NULL && lua_gettop(L) == 0 && lua_version(L) == LUA_VERSION_NUM);
    lua_pushcfunction(L, mx_embed_protected);
    MX_EMBED_CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK && lua_tointeger(L, -1) == 0);
    lua_settop(L, 0);
    MX_EMBED_CHECK(luaL_dostring(L, "local t = {} for i = 1, 1000 do t[i] = twice(i) end return #t, t[1000], ('x'):rep(3)") == LUA_OK);
    MX_EMBED_CHECK(lua_gettop(L) == 3 && lua_tointeger(L, 1) == 1000 && lua_tointeger(L, 2) == 2000 && strcmp(lua_tostring(L, 3), "xxx") == 0);
    lua_settop(L, 0);
    lua_createtable(L, 0, 1);
    lua_pushnumber(L, 1.5);
    lua_setfield(L, -2, "half");
    lua_setglobal(L, "config");
    MX_EMBED_CHECK(luaL_loadstring(L, "local a, b = ... return config.half * a, b") == LUA_OK);
    lua_pushinteger(L, 4);
    lua_pushliteral(L, "second");
    MX_EMBED_CHECK(lua_pcall(L, 2, LUA_MULTRET, 0) == LUA_OK && lua_gettop(L) == 2);
    MX_EMBED_CHECK(lua_tonumber(L, 1) == 6.0 && strcmp(lua_tostring(L, 2), "second") == 0);
    lua_close(L);
}

void mx_embed_errors(void) {
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    MX_EMBED_CHECK(luaL_loadstring(L, "x = = 1") == LUA_ERRSYNTAX && lua_gettop(L) == 1);
    MX_EMBED_CHECK(luaL_loadfile(L, "/nonexistent") == LUA_ERRFILE && lua_gettop(L) == 2);
    lua_settop(L, 0);
    MX_EMBED_CHECK(luaL_dostring(L, "error({code = 7})") != LUA_OK && lua_gettop(L) == 1);
    MX_EMBED_CHECK(lua_getfield(L, 1, "code") == LUA_TNUMBER && lua_tointeger(L, -1) == 7);
    lua_settop(L, 0);
    lua_getglobal(L, "debug");
    lua_getfield(L, -1, "traceback");
    lua_replace(L, 1);
    MX_EMBED_CHECK(luaL_loadbuffer(L, "local function f() error('deep') end f()", 40, "=host") == LUA_OK);
    MX_EMBED_CHECK(lua_pcall(L, 0, 0, 1) == LUA_ERRRUN);
    MX_EMBED_CHECK(strstr(lua_tostring(L, -1), "host:1: deep\nstack traceback:\n\t[C]: in global 'error'\n") == lua_tostring(L, -1));
    lua_settop(L, 0);
    lua_pushcfunction(L, mx_embed_twice);
    lua_pushliteral(L, "word");
    MX_EMBED_CHECK(lua_pcall(L, 1, 1, 0) == LUA_ERRRUN);
    MX_EMBED_CHECK(strcmp(lua_tostring(L, -1), "bad argument #1 to '?' (number expected, got string)") == 0);
    char text[200] = "";
    lua_setwarnf(L, mx_embed_warn, text);
    MX_EMBED_CHECK(luaL_dostring(L, "warn('a', 'b') warn('c')") == LUA_OK);
    lua_warning(L, "d", 0);
    MX_EMBED_CHECK(strcmp(text, "ab;c;d;") == 0);
    lua_close(L);
}

void mx_embed_coroutines(void) {
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    lua_State *co = lua_newthread(L);
    MX_EMBED_CHECK(lua_status(co) == LUA_OK && lua_gettop(co) == 0 && lua_tothread(L, 1) == co);
    for (int round = 0; round < 3; round++) {
        MX_EMBED_CHECK(luaL_loadstring(co, "local s = 0 for i = 1, 3 do s = s + coroutine.yield(i, 'x') end return s") == LUA_OK);
        int nres;
        int narg = 0;
        for (int i = 1; i <= 3; i++) {
            MX_EMBED_CHECK(lua_resume(co, L, narg, &nres) == LUA_YIELD && nres == 2 && lua_status(co) == LUA_YIELD);
            MX_EMBED_CHECK(lua_tointeger(co, -2) == i);
            lua_pop(co, nres);
            lua_pushinteger(co, i * 10);
            narg = 1;
        }
        MX_EMBED_CHECK(lua_resume(co, L, 1, &nres) == LUA_OK && nres == 1 && lua_tointeger(co, -1) == 60);
        lua_pop(co, 1);
        lua_gc(L, LUA_GCCOLLECT);
        MX_EMBED_CHECK(lua_gettop(co) == 0);
    }
    int nres;
    MX_EMBED_CHECK(luaL_loadstring(co, "error('lost')") == LUA_OK);
    MX_EMBED_CHECK(lua_resume(co, L, 0, &nres) == LUA_ERRRUN && lua_status(co) == LUA_ERRRUN);
    MX_EMBED_CHECK(strstr(lua_tostring(co, -1), "lost") != NULL);
    MX_EMBED_CHECK(lua_closethread(co, L) == LUA_ERRRUN && lua_status(co) == LUA_OK && lua_gettop(co) == 1);
    lua_settop(co, 0);
    MX_EMBED_CHECK(lua_resume(co, L, 0, &nres) == LUA_ERRRUN && strcmp(lua_tostring(co, -1), "cannot resume dead coroutine") == 0);
    lua_close(L);
}

void mx_embed_libs(void) {
    lua_State *L = luaL_newstate();
    MX_EMBED_CHECK(luaL_dostring(L, "return print, string, ('x').len") != LUA_OK);
    lua_settop(L, 0);
    luaL_openselectedlibs(L, LUA_GLIBK | LUA_STRLIBK, 0);
    MX_EMBED_CHECK(luaL_dostring(L, "return type(print), ('x'):upper(), io, require, os, callcc") == LUA_OK);
    MX_EMBED_CHECK(strcmp(lua_tostring(L, 1), "function") == 0 && strcmp(lua_tostring(L, 2), "X") == 0);
    MX_EMBED_CHECK(lua_isnil(L, 3) && lua_isnil(L, 4) && lua_isnil(L, 5) && lua_isnil(L, 6));
    lua_settop(L, 0);
    luaL_requiref(L, "maths", luaopen_math, 0);
    MX_EMBED_CHECK(lua_istable(L, -1) && lua_getglobal(L, "maths") == LUA_TNIL);
    lua_close(L);
}

void mx_embed_closing(void) {
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    MX_EMBED_CHECK(luaL_dostring(L, "log = {} return setmetatable({}, {__close = function() log[#log + 1] = 'closed' end, __gc = function() log[#log + 1] = 'gc' end})") == LUA_OK);
    lua_toclose(L, 1);
    lua_pushinteger(L, 1);
    lua_settop(L, 0);
    lua_gc(L, LUA_GCCOLLECT);
    MX_EMBED_CHECK(luaL_dostring(L, "return table.concat(log, ' ')") == LUA_OK);
    MX_EMBED_CHECK(strcmp(lua_tostring(L, -1), "closed gc") == 0);
    lua_close(L);
}

void mx_embed_garbage(void) {
    lua_State *L = luaL_newstate();
    for (int i = 0; i < 300000; i++) {
        lua_createtable(L, 4, 0);
        lua_newuserdatauv(L, 100, 1);
        lua_rawseti(L, -2, 1);
        lua_pushfstring(L, "text number %d that is too long for a cache", i);
        lua_settop(L, 0);
    }
    MX_EMBED_CHECK(lua_gc(L, LUA_GCCOUNT) < 20000);
    lua_close(L);
}

int main(void) {
    mx_embed_values();
    mx_embed_errors();
    mx_embed_coroutines();
    mx_embed_libs();
    mx_embed_closing();
    mx_embed_garbage();
    for (int i = 0; i < 20; i++) {
        mx_embed_values();
    }
    printf("ok\n");
    return 0;
}

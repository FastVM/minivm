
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

int mx_sample_repeat(lua_State *L) {
    size_t len;
    const char *s = luaL_checklstring(L, 1, &len);
    lua_Integer n = luaL_checkinteger(L, 2);
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    for (lua_Integer i = 0; i < n; i++) {
        luaL_addlstring(&b, s, len);
        luaL_addchar(&b, '-');
        lua_pushinteger(L, i);
        luaL_addvalue(&b);
    }
    luaL_pushresult(&b);
    lua_pushinteger(L, lua_gettop(L));
    return 2;
}

int mx_sample_writer(lua_State *L, const void *data, size_t size, void *ud) {
    mx_sample_dump_t *dump = ud;
    if (!dump->is_open) {
        dump->is_open = true;
        luaL_buffinit(L, &dump->buf);
    }
    if (data != NULL) {
        luaL_addlstring(&dump->buf, data, size);
    } else {
        luaL_pushresult(&dump->buf);
        lua_replace(L, 1);
    }
    return 0;
}

int mx_sample_dump(lua_State *L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    int strip = lua_toboolean(L, 2);
    lua_settop(L, 1);
    lua_pushliteral(L, "");
    lua_insert(L, 1);
    mx_sample_dump_t dump = (mx_sample_dump_t) {};
    int status = lua_dump(L, mx_sample_writer, &dump, strip);
    lua_settop(L, 1);
    lua_pushinteger(L, status);
    return 2;
}

int mx_sample_load(lua_State *L) {
    size_t len;
    const char *s = luaL_checklstring(L, 1, &len);
    int status = luaL_loadbufferx(L, s, len, "=chunk", luaL_optstring(L, 2, NULL));
    lua_pushinteger(L, status);
    lua_insert(L, -2);
    return 2;
}

int mx_sample_loadfile(lua_State *L) {
    lua_pushinteger(L, luaL_loadfile(L, luaL_checkstring(L, 1)));
    lua_insert(L, -2);
    return 2;
}

int mx_sample_info(lua_State *L) {
    lua_Debug ar;
    if (!lua_getstack(L, (int)luaL_checkinteger(L, 1), &ar)) {
        return 0;
    } else {
        lua_getinfo(L, "nSlut", &ar);
        lua_pushfstring(L, "%s|%s|%s|%s|%d|%d|%d|%d", ar.name, ar.namewhat, ar.what, ar.short_src, ar.currentline, ar.linedefined, ar.nparams, ar.isvararg);
        return 1;
    }
}

int mx_sample_arity(lua_State *L) {
    lua_Debug ar;
    lua_settop(L, 1);
    lua_getinfo(L, ">u", &ar);
    lua_pushinteger(L, ar.nparams);
    lua_pushinteger(L, ar.nups);
    lua_pushinteger(L, lua_gettop(L));
    return 3;
}

int mx_sample_where(lua_State *L) {
    luaL_where(L, (int)luaL_checkinteger(L, 1));
    return 1;
}

int mx_sample_trace(lua_State *L) {
    luaL_traceback(L, L, "trace", 1);
    return 1;
}

int mx_sample_space(lua_State *L) {
    void **space = lua_getextraspace(L);
    lua_pushlightuserdata(L, *space);
    if (!lua_isnoneornil(L, 1)) {
        *space = lua_touserdata(L, 1);
    }
    lua_State *L1 = lua_newthread(L);
    lua_pushboolean(L, *(void **)lua_getextraspace(L1) == *space);
    lua_remove(L, -2);
    return 2;
}

int mx_sample_box_get(lua_State *L) {
    lua_Integer *box = luaL_checkudata(L, 1, "sample.box");
    lua_pushinteger(L, *box);
    lua_getiuservalue(L, 1, 1);
    int type = lua_getiuservalue(L, 1, 3);
    lua_pop(L, 1);
    lua_pushinteger(L, type);
    lua_pushinteger(L, (lua_Integer)lua_rawlen(L, 1));
    return 4;
}

int mx_sample_box(lua_State *L) {
    lua_Integer value = luaL_checkinteger(L, 1);
    luaL_checkany(L, 2);
    lua_Integer *box = lua_newuserdatauv(L, sizeof(lua_Integer), 2);
    *box = value;
    lua_pushvalue(L, 2);
    lua_setiuservalue(L, -2, 1);
    if (luaL_newmetatable(L, "sample.box")) {
        lua_pushcfunction(L, mx_sample_box_get);
        lua_setfield(L, -2, "__call");
    }
    lua_setmetatable(L, -2);
    return 1;
}

int mx_sample_stream_close(lua_State *L) {
    luaL_Stream *stream = luaL_checkudata(L, 1, LUA_FILEHANDLE);
    int status = fclose(stream->f);
    lua_pushliteral(L, "closed by the module");
    lua_pushinteger(L, status);
    return 2;
}

int mx_sample_stream(lua_State *L) {
    luaL_Stream *stream = lua_newuserdatauv(L, sizeof(luaL_Stream), 0);
    stream->closef = NULL;
    luaL_setmetatable(L, LUA_FILEHANDLE);
    stream->f = tmpfile();
    stream->closef = mx_sample_stream_close;
    return 1;
}

int mx_sample_position(lua_State *L) {
    luaL_Stream *stream = luaL_checkudata(L, 1, LUA_FILEHANDLE);
    lua_pushinteger(L, ftell(stream->f));
    return 1;
}

void mx_sample_hook(lua_State *L, lua_Debug *ar) {
    lua_getinfo(L, "l", ar);
    lua_getfield(L, LUA_REGISTRYINDEX, "sample.lines");
    lua_pushinteger(L, ar->currentline);
    lua_rawseti(L, -2, (lua_Integer)lua_rawlen(L, -2) + 1);
    lua_pop(L, 1);
    if (ar->currentline == lua_gethookcount(L)) {
        luaL_error(L, "stopped by the hook");
    }
}

int mx_sample_lines(lua_State *L) {
    int stop = (int)luaL_optinteger(L, 2, 0);
    lua_settop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, "sample.lines");
    lua_insert(L, 1);
    lua_sethook(L, mx_sample_hook, LUA_MASKLINE, stop);
    int status = lua_pcall(L, 0, 0, 0);
    lua_sethook(L, NULL, 0, 0);
    if (status == LUA_OK) {
        lua_pushnil(L);
    }
    return 2;
}

int mx_sample_convert(lua_State *L) {
    char buf[LUA_N2SBUFFSZ];
    unsigned size = lua_numbertocstring(L, 1, buf);
    lua_pushinteger(L, size);
    lua_pushstring(L, buf);
    lua_pushinteger(L, (lua_Integer)lua_stringtonumber(L, "0x10"));
    lua_pushinteger(L, (lua_Integer)lua_stringtonumber(L, "nope"));
    return 5;
}

int mx_sample_gc(lua_State *L) {
    int running = lua_gc(L, LUA_GCISRUNNING);
    lua_gc(L, LUA_GCSTOP);
    int stopped = !lua_gc(L, LUA_GCISRUNNING);
    lua_gc(L, LUA_GCRESTART);
    int mode = lua_gc(L, LUA_GCINC);
    int inc = lua_gc(L, mode);
    int pause = lua_gc(L, LUA_GCPARAM, LUA_GCPPAUSE, -1);
    lua_gc(L, LUA_GCCOLLECT);
    lua_pushboolean(L, running && stopped && inc == LUA_GCINC && pause > 0 && lua_gc(L, LUA_GCCOUNT) > 0);
    return 1;
}

int mx_sample_churn(lua_State *L) {
    lua_Integer n = luaL_checkinteger(L, 1);
    int peak = 0;
    for (lua_Integer i = 0; i < n; i++) {
        lua_createtable(L, 8, 0);
        lua_pushfstring(L, "a string that is long enough not to be cached %I", i);
        lua_rawseti(L, -2, 1);
        lua_pop(L, 1);
        int now = lua_gc(L, LUA_GCCOUNT);
        if (now > peak) {
            peak = now;
        }
    }
    lua_pushinteger(L, peak);
    return 1;
}

int mx_sample_sum_k(lua_State *L, int status, lua_KContext ctx) {
    lua_Integer total = lua_tointeger(L, lua_upvalueindex(1)) + luaL_optinteger(L, -1, 0);
    lua_pushinteger(L, total);
    lua_replace(L, lua_upvalueindex(1));
    lua_settop(L, 0);
    if (ctx == 0) {
        lua_pushinteger(L, total);
        return 1;
    } else {
        lua_pushinteger(L, ctx);
        return lua_yieldk(L, 1, ctx - 1, mx_sample_sum_k);
    }
}

int mx_sample_summer_step(lua_State *L) {
    return mx_sample_sum_k(L, LUA_OK, luaL_checkinteger(L, 1));
}

int mx_sample_summer(lua_State *L) {
    lua_pushinteger(L, 0);
    lua_pushcclosure(L, mx_sample_summer_step, 1);
    return 1;
}

int mx_sample_map_k(lua_State *L, int status, lua_KContext ctx) {
    for (lua_Integer i = ctx; i != 0; i++) {
        if (i > 1) {
            lua_rawseti(L, 3, i - 1);
        }
        if (lua_geti(L, 1, i) == LUA_TNIL) {
            lua_pop(L, 1);
            return 1;
        } else {
            lua_pushvalue(L, 2);
            lua_insert(L, -2);
            lua_callk(L, 1, 1, i + 1, mx_sample_map_k);
        }
    }
    return 0;
}

int mx_sample_map(lua_State *L) {
    lua_settop(L, 2);
    lua_newtable(L);
    return mx_sample_map_k(L, LUA_OK, 1);
}

int mx_sample_status(lua_State *L) {
    lua_State *L1 = lua_newthread(L);
    lua_pushvalue(L, 1);
    lua_xmove(L, L1, 1);
    int nres;
    int status = lua_resume(L1, L, 0, &nres);
    lua_pushinteger(L, status);
    lua_xmove(L1, L, 1);
    lua_pushinteger(L, lua_closethread(L1, L));
    lua_pushinteger(L, lua_status(L1));
    return 4;
}

const luaL_Reg mx_sample_funcs[] = {
    { .name = "repeated", .func = mx_sample_repeat },
    { .name = "dump", .func = mx_sample_dump },
    { .name = "load", .func = mx_sample_load },
    { .name = "loadfile", .func = mx_sample_loadfile },
    { .name = "info", .func = mx_sample_info },
    { .name = "arity", .func = mx_sample_arity },
    { .name = "where", .func = mx_sample_where },
    { .name = "trace", .func = mx_sample_trace },
    { .name = "space", .func = mx_sample_space },
    { .name = "box", .func = mx_sample_box },
    { .name = "stream", .func = mx_sample_stream },
    { .name = "position", .func = mx_sample_position },
    { .name = "lines", .func = mx_sample_lines },
    { .name = "convert", .func = mx_sample_convert },
    { .name = "gc", .func = mx_sample_gc },
    { .name = "churn", .func = mx_sample_churn },
    { .name = "summer", .func = mx_sample_summer },
    { .name = "map", .func = mx_sample_map },
    { .name = "status", .func = mx_sample_status },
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

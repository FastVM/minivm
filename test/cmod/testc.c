
#include "testc.h"

const char mx_testc_arith_ops[] = "+-*%^/\\&|~<>_!";

const char *const mx_testc_status_names[] = {
    [LUA_OK] = "OK",
    [LUA_YIELD] = "YIELD",
    [LUA_ERRRUN] = "ERRRUN",
    [LUA_ERRSYNTAX] = "ERRSYNTAX",
    [LUA_ERRMEM] = "not enough memory",
    [LUA_ERRERR] = "ERRERR",
};

void mx_testc_skip(const char **pc) {
    while (**pc != '\0' && strchr(" \t\n,;#", **pc) != NULL) {
        if (**pc == '#') {
            *pc += strcspn(*pc, "\n");
        } else {
            *pc += 1;
        }
    }
}

int mx_testc_num(lua_State *L, lua_State *L1, const char **pc) {
    mx_testc_skip(pc);
    if (**pc == '.') {
        int top = (int)lua_tointeger(L1, -1);
        lua_pop(L1, 1);
        *pc += 1;
        return top;
    } else if (**pc == '*') {
        *pc += 1;
        return lua_gettop(L1);
    } else if (**pc == '!') {
        bool is_globals = (*pc)[1] == 'G';
        *pc += 2;
        if (is_globals) {
            return LUA_RIDX_GLOBALS;
        } else {
            return LUA_RIDX_MAINTHREAD;
        }
    } else {
        int sign = 1;
        if (**pc == '-') {
            sign = -1;
            *pc += 1;
        }
        if (**pc < '0' || **pc > '9') {
            luaL_error(L, "number expected (%s)", *pc);
        }
        int value = 0;
        while (**pc >= '0' && **pc <= '9') {
            value = value * 10 + (**pc - '0');
            *pc += 1;
        }
        return sign * value;
    }
}

const char *mx_testc_word(lua_State *L, char *buf, const char **pc) {
    mx_testc_skip(pc);
    size_t n;
    if (**pc == '"' || **pc == '\'') {
        const char *end = strchr(*pc + 1, **pc);
        if (end == NULL) {
            luaL_error(L, "unfinished string in C script");
        }
        *pc += 1;
        n = (size_t)(end - *pc);
        memcpy(buf, *pc, n);
        *pc = end + 1;
    } else {
        n = strcspn(*pc, " \t\n,;");
        memcpy(buf, *pc, n);
        *pc += n;
    }
    buf[n] = '\0';
    return buf;
}

int mx_testc_index(lua_State *L, lua_State *L1, const char **pc) {
    mx_testc_skip(pc);
    if (**pc == 'R') {
        *pc += 1;
        return LUA_REGISTRYINDEX;
    } else if (**pc == 'U') {
        *pc += 1;
        return lua_upvalueindex(mx_testc_num(L, L1, pc));
    } else {
        int n = mx_testc_num(L, L1, pc);
        if (n == 0) {
            return 0;
        } else {
            return lua_absindex(L1, n);
        }
    }
}

void mx_testc_return(lua_State *L, lua_State *L1, int n) {
    for (int i = -n; i < 0; i++) {
        if (lua_type(L1, i) == LUA_TBOOLEAN) {
            lua_pushboolean(L, lua_toboolean(L1, i));
        } else {
            lua_pushstring(L, lua_tostring(L1, i));
        }
    }
}

int mx_testc_script(lua_State *L, lua_State *L1, const char *code) {
    char buf[MX_TESTC_WORD_MAX];
    const char *pc = code;
    int status = LUA_OK;
    if (code == NULL) {
        return luaL_error(L, "attempt to run a null script");
    }
    while (true) {
        const char *op = mx_testc_word(L, buf, &pc);
        if (op[0] == '\0') {
            return 0;
        } else if (strcmp(op, "absindex") == 0) {
            lua_pushinteger(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "append") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_rawseti(L1, t, (lua_Integer)lua_rawlen(L1, t) + 1);
        } else if (strcmp(op, "arith") == 0) {
            mx_testc_skip(&pc);
            int which = (int)(strchr(mx_testc_arith_ops, *pc) - mx_testc_arith_ops);
            pc += 1;
            lua_arith(L1, which);
        } else if (strcmp(op, "call") == 0) {
            int narg = mx_testc_num(L, L1, &pc);
            lua_call(L1, narg, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "callk") == 0) {
            int narg = mx_testc_num(L, L1, &pc);
            int nres = mx_testc_num(L, L1, &pc);
            lua_callk(L1, narg, nres, mx_testc_index(L, L1, &pc), mx_testc_cfunc_k);
        } else if (strcmp(op, "checkstack") == 0) {
            int size = mx_testc_num(L, L1, &pc);
            const char *msg = mx_testc_word(L, buf, &pc);
            if (msg[0] == '\0') {
                msg = NULL;
            }
            luaL_checkstack(L1, size, msg);
        } else if (strcmp(op, "rawcheckstack") == 0) {
            lua_pushboolean(L1, lua_checkstack(L1, mx_testc_num(L, L1, &pc)));
        } else if (strcmp(op, "compare") == 0) {
            const char *name = mx_testc_word(L, buf, &pc);
            int which;
            if (name[0] == 'E') {
                which = LUA_OPEQ;
            } else if (name[1] == 'T') {
                which = LUA_OPLT;
            } else {
                which = LUA_OPLE;
            }
            int a = mx_testc_index(L, L1, &pc);
            int b = mx_testc_index(L, L1, &pc);
            lua_pushboolean(L1, lua_compare(L1, a, b, which));
        } else if (strcmp(op, "concat") == 0) {
            lua_concat(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "copy") == 0) {
            int from = mx_testc_index(L, L1, &pc);
            lua_copy(L1, from, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "func2num") == 0) {
            lua_pushinteger(L1, (lua_Integer)(intptr_t)lua_tocfunction(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "getfield") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_getfield(L1, t, mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "getglobal") == 0) {
            lua_getglobal(L1, mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "getmetatable") == 0) {
            if (!lua_getmetatable(L1, mx_testc_index(L, L1, &pc))) {
                lua_pushnil(L1);
            }
        } else if (strcmp(op, "gettable") == 0) {
            lua_gettable(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "gettop") == 0) {
            lua_pushinteger(L1, lua_gettop(L1));
        } else if (strcmp(op, "gsub") == 0) {
            const char *s = lua_tostring(L1, mx_testc_num(L, L1, &pc));
            const char *p = lua_tostring(L1, mx_testc_num(L, L1, &pc));
            luaL_gsub(L1, s, p, lua_tostring(L1, mx_testc_num(L, L1, &pc)));
        } else if (strcmp(op, "insert") == 0) {
            lua_insert(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "iscfunction") == 0) {
            lua_pushboolean(L1, lua_iscfunction(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isfunction") == 0) {
            lua_pushboolean(L1, lua_isfunction(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isnil") == 0) {
            lua_pushboolean(L1, lua_isnil(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isnull") == 0) {
            lua_pushboolean(L1, lua_isnone(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isnumber") == 0) {
            lua_pushboolean(L1, lua_isnumber(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isstring") == 0) {
            lua_pushboolean(L1, lua_isstring(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "istable") == 0) {
            lua_pushboolean(L1, lua_istable(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isudataval") == 0) {
            lua_pushboolean(L1, lua_islightuserdata(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "isuserdata") == 0) {
            lua_pushboolean(L1, lua_isuserdata(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "len") == 0) {
            lua_len(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "Llen") == 0) {
            lua_pushinteger(L1, luaL_len(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "loadfile") == 0) {
            luaL_loadfilex(L1, luaL_checkstring(L1, mx_testc_num(L, L1, &pc)), "t");
        } else if (strcmp(op, "loadstring") == 0) {
            char mode[MX_TESTC_WORD_MAX];
            size_t len;
            const char *s = luaL_checklstring(L1, mx_testc_num(L, L1, &pc), &len);
            const char *name = mx_testc_word(L, buf, &pc);
            luaL_loadbufferx(L1, s, len, name, mx_testc_word(L, mode, &pc));
        } else if (strcmp(op, "newmetatable") == 0) {
            lua_pushboolean(L1, luaL_newmetatable(L1, mx_testc_word(L, buf, &pc)));
        } else if (strcmp(op, "newtable") == 0) {
            lua_newtable(L1);
        } else if (strcmp(op, "newthread") == 0) {
            lua_newthread(L1);
        } else if (strcmp(op, "resetthread") == 0) {
            lua_pushinteger(L1, lua_resetthread(L1));
        } else if (strcmp(op, "newuserdata") == 0) {
            lua_newuserdata(L1, (size_t)mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "next") == 0) {
            lua_next(L1, -2);
        } else if (strcmp(op, "objsize") == 0) {
            lua_pushinteger(L1, (lua_Integer)lua_rawlen(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "pcall") == 0) {
            int narg = mx_testc_num(L, L1, &pc);
            int nres = mx_testc_num(L, L1, &pc);
            status = lua_pcall(L1, narg, nres, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "pcallk") == 0) {
            int narg = mx_testc_num(L, L1, &pc);
            int nres = mx_testc_num(L, L1, &pc);
            status = lua_pcallk(L1, narg, nres, 0, mx_testc_index(L, L1, &pc), mx_testc_cfunc_k);
        } else if (strcmp(op, "pop") == 0) {
            lua_pop(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "print") == 0) {
            printf("%s\n", mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "warningC") == 0) {
            lua_warning(L1, mx_testc_word(L, buf, &pc), 1);
        } else if (strcmp(op, "warning") == 0) {
            lua_warning(L1, mx_testc_word(L, buf, &pc), 0);
        } else if (strcmp(op, "pushbool") == 0) {
            lua_pushboolean(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "pushcclosure") == 0) {
            lua_pushcclosure(L1, mx_testc_run, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "pushint") == 0) {
            lua_pushinteger(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "pushnil") == 0) {
            lua_pushnil(L1);
        } else if (strcmp(op, "pushnum") == 0) {
            lua_pushnumber(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "pushstatus") == 0) {
            lua_pushstring(L1, mx_testc_status_names[status]);
        } else if (strcmp(op, "pushstring") == 0) {
            lua_pushstring(L1, mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "pushupvalueindex") == 0) {
            lua_pushinteger(L1, lua_upvalueindex(mx_testc_num(L, L1, &pc)));
        } else if (strcmp(op, "pushvalue") == 0) {
            lua_pushvalue(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "pushfstringI") == 0) {
            lua_pushfstring(L1, lua_tostring(L, -2), (int)lua_tointeger(L, -1));
        } else if (strcmp(op, "pushfstringS") == 0) {
            lua_pushfstring(L1, lua_tostring(L, -2), lua_tostring(L, -1));
        } else if (strcmp(op, "pushfstringP") == 0) {
            lua_pushfstring(L1, lua_tostring(L, -2), lua_topointer(L, -1));
        } else if (strcmp(op, "rawget") == 0) {
            lua_rawget(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "rawgeti") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_rawgeti(L1, t, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "rawgetp") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_rawgetp(L1, t, (void *)(intptr_t)mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "rawset") == 0) {
            lua_rawset(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "rawseti") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_rawseti(L1, t, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "rawsetp") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_rawsetp(L1, t, (void *)(intptr_t)mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "remove") == 0) {
            lua_remove(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "replace") == 0) {
            lua_replace(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "resume") == 0) {
            int i = mx_testc_index(L, L1, &pc);
            int nres;
            status = lua_resume(lua_tothread(L1, i), L, mx_testc_num(L, L1, &pc), &nres);
        } else if (strcmp(op, "traceback") == 0) {
            const char *msg = mx_testc_word(L, buf, &pc);
            luaL_traceback(L1, L1, msg, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "threadstatus") == 0) {
            lua_pushstring(L1, mx_testc_status_names[lua_status(L1)]);
        } else if (strcmp(op, "alloccount") == 0) {
            mx_testc_num(L, L1, &pc);
        } else if (strcmp(op, "return") == 0) {
            int n = mx_testc_num(L, L1, &pc);
            if (L1 != L) {
                mx_testc_return(L, L1, n);
            }
            return n;
        } else if (strcmp(op, "rotate") == 0) {
            int i = mx_testc_index(L, L1, &pc);
            lua_rotate(L1, i, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "setfield") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_setfield(L1, t, mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "seti") == 0) {
            int t = mx_testc_index(L, L1, &pc);
            lua_seti(L1, t, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "setglobal") == 0) {
            lua_setglobal(L1, mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "sethook") == 0) {
            int mask = mx_testc_num(L, L1, &pc);
            int count = mx_testc_num(L, L1, &pc);
            mx_testc_set_hook(L1, mask, count, mx_testc_word(L, buf, &pc));
        } else if (strcmp(op, "setmetatable") == 0) {
            lua_setmetatable(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "settable") == 0) {
            lua_settable(L1, mx_testc_index(L, L1, &pc));
        } else if (strcmp(op, "settop") == 0) {
            lua_settop(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "testudata") == 0) {
            int i = mx_testc_index(L, L1, &pc);
            lua_pushboolean(L1, luaL_testudata(L1, i, mx_testc_word(L, buf, &pc)) != NULL);
        } else if (strcmp(op, "error") == 0) {
            lua_error(L1);
        } else if (strcmp(op, "tobool") == 0) {
            lua_pushboolean(L1, lua_toboolean(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "tocfunction") == 0) {
            lua_pushcfunction(L1, lua_tocfunction(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "tointeger") == 0) {
            lua_pushinteger(L1, lua_tointeger(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "tonumber") == 0) {
            lua_pushnumber(L1, lua_tonumber(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "topointer") == 0) {
            lua_pushlightuserdata(L1, (void *)lua_topointer(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "touserdata") == 0) {
            lua_pushlightuserdata(L1, lua_touserdata(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "tostring") == 0) {
            lua_pushstring(L1, lua_tostring(L1, mx_testc_index(L, L1, &pc)));
        } else if (strcmp(op, "Ltolstring") == 0) {
            luaL_tolstring(L1, mx_testc_index(L, L1, &pc), NULL);
        } else if (strcmp(op, "type") == 0) {
            lua_pushstring(L1, luaL_typename(L1, mx_testc_num(L, L1, &pc)));
        } else if (strcmp(op, "xmove") == 0) {
            int f = mx_testc_index(L, L1, &pc);
            int t = mx_testc_index(L, L1, &pc);
            lua_State *from;
            if (f == 0) {
                from = L1;
            } else {
                from = lua_tothread(L1, f);
            }
            lua_State *to;
            if (t == 0) {
                to = L1;
            } else {
                to = lua_tothread(L1, t);
            }
            int n = mx_testc_num(L, L1, &pc);
            if (n == 0) {
                n = lua_gettop(from);
            }
            lua_xmove(from, to, n);
        } else if (strcmp(op, "isyieldable") == 0) {
            lua_pushboolean(L1, lua_isyieldable(lua_tothread(L1, mx_testc_index(L, L1, &pc))));
        } else if (strcmp(op, "yield") == 0) {
            return lua_yield(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "yieldk") == 0) {
            int nres = mx_testc_num(L, L1, &pc);
            return lua_yieldk(L1, nres, mx_testc_index(L, L1, &pc), mx_testc_cfunc_k);
        } else if (strcmp(op, "toclose") == 0) {
            lua_toclose(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "closeslot") == 0) {
            lua_closeslot(L1, mx_testc_num(L, L1, &pc));
        } else if (strcmp(op, "argerror") == 0) {
            int arg = mx_testc_num(L, L1, &pc);
            luaL_argerror(L1, arg, mx_testc_word(L, buf, &pc));
        } else {
            luaL_error(L, "unknown instruction %s", op);
        }
    }
}

lua_State *mx_testc_state(lua_State *L) {
    lua_State *L1 = lua_touserdata(L, 1);
    luaL_argcheck(L, L1 != NULL, 1, "state expected");
    return L1;
}

int mx_testc_run(lua_State *L) {
    if (lua_isuserdata(L, 1)) {
        return mx_testc_script(L, mx_testc_state(L), luaL_checkstring(L, 2));
    } else if (lua_isthread(L, 1)) {
        return mx_testc_script(L, lua_tothread(L, 1), luaL_checkstring(L, 2));
    } else {
        return mx_testc_script(L, L, luaL_checkstring(L, 1));
    }
}

int mx_testc_cfunc(lua_State *L) {
    return mx_testc_script(L, L, lua_tostring(L, lua_upvalueindex(1)));
}

int mx_testc_cfunc_k(lua_State *L, int status, lua_KContext ctx) {
    lua_pushstring(L, mx_testc_status_names[status]);
    lua_setglobal(L, "status");
    lua_pushinteger(L, ctx);
    lua_setglobal(L, "ctx");
    return mx_testc_script(L, L, lua_tostring(L, (int)ctx));
}

int mx_testc_make_cfunc(lua_State *L) {
    luaL_checkstring(L, 1);
    lua_pushcclosure(L, mx_testc_cfunc, lua_gettop(L));
    return 1;
}

void mx_testc_hook(lua_State *L, lua_Debug *ar) {
    const char *const *events = (const char *const[]) {
        [LUA_HOOKCALL] = "call",
        [LUA_HOOKRET] = "ret",
        [LUA_HOOKLINE] = "line",
        [LUA_HOOKCOUNT] = "count",
        [LUA_HOOKTAILCALL] = "tailcall",
    };
    lua_getfield(L, LUA_REGISTRYINDEX, "C_HOOK");
    lua_pushlightuserdata(L, L);
    lua_gettable(L, -2);
    const char *code = lua_tostring(L, -1);
    lua_pop(L, 2);
    lua_pushstring(L, events[ar->event]);
    lua_pushinteger(L, ar->currentline);
    mx_testc_script(L, L, code);
}

void mx_testc_set_hook(lua_State *L, int mask, int count, const char *code) {
    if (code[0] == '\0') {
        lua_sethook(L, NULL, 0, 0);
    } else {
        luaL_getsubtable(L, LUA_REGISTRYINDEX, "C_HOOK");
        lua_pushlightuserdata(L, L);
        lua_pushstring(L, code);
        lua_settable(L, -3);
        lua_sethook(L, mx_testc_hook, mask, count);
    }
}

int mx_testc_sethook(lua_State *L) {
    if (lua_isnoneornil(L, 1)) {
        lua_sethook(L, NULL, 0, 0);
    } else {
        const char *code = luaL_checkstring(L, 1);
        const char *names = luaL_checkstring(L, 2);
        int count = (int)luaL_optinteger(L, 3, 0);
        int mask = 0;
        if (strchr(names, 'c') != NULL) {
            mask |= LUA_MASKCALL;
        }
        if (strchr(names, 'r') != NULL) {
            mask |= LUA_MASKRET;
        }
        if (strchr(names, 'l') != NULL) {
            mask |= LUA_MASKLINE;
        }
        if (count > 0) {
            mask |= LUA_MASKCOUNT;
        }
        mx_testc_set_hook(L, mask, count, code);
    }
    return 0;
}

int mx_testc_resume(lua_State *L) {
    lua_State *co = lua_tothread(L, 1);
    luaL_argcheck(L, co != NULL, 1, "coroutine expected");
    int nres;
    int status = lua_resume(co, L, 0, &nres);
    if (status != LUA_OK && status != LUA_YIELD) {
        lua_pushboolean(L, 0);
        lua_insert(L, -2);
        return 2;
    } else {
        lua_pushboolean(L, 1);
        return 1;
    }
}

int mx_testc_nonblock(lua_State *L) {
    luaL_Stream *stream = luaL_checkudata(L, 1, LUA_FILEHANDLE);
    int fd = fileno(stream->f);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    return 0;
}

int mx_testc_panic(lua_State *L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "_jmpbuf");
    mx_testc_panic_t *panic = lua_touserdata(L, -1);
    lua_pop(L, 1);
    mx_testc_script(panic->L, L, panic->code);
    longjmp(panic->jmp, 1);
}

int mx_testc_checkpanic(lua_State *L) {
    const char *code = luaL_checkstring(L, 1);
    mx_testc_panic_t panic = (mx_testc_panic_t) { .code = luaL_optstring(L, 2, ""), .L = L };
    void *ud;
    lua_Alloc f = lua_getallocf(L, &ud);
    lua_State *L1 = lua_newstate(f, ud, 0);
    lua_atpanic(L1, mx_testc_panic);
    lua_pushlightuserdata(L1, &panic);
    lua_setfield(L1, LUA_REGISTRYINDEX, "_jmpbuf");
    if (setjmp(panic.jmp) == 0) {
        mx_testc_script(L, L1, code);
        lua_pushliteral(L, "no errors");
    } else {
        lua_pushstring(L, lua_tostring(L1, -1));
    }
    lua_close(L1);
    return 1;
}

int mx_testc_newstate(lua_State *L) {
    void *ud;
    lua_Alloc f = lua_getallocf(L, &ud);
    lua_pushlightuserdata(L, lua_newstate(f, ud, 0));
    return 1;
}

int mx_testc_loadlib(lua_State *L) {
    lua_State *L1 = mx_testc_state(L);
    luaL_openselectedlibs(L1, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));
    luaL_requiref(L1, "T", luaopen_testc, 0);
    luaL_requiref(L1, "T", NULL, 1);
    luaL_argcheck(L, lua_istable(L1, -1) && lua_compare(L1, -1, -2, LUA_OPEQ), 1, "module loaded twice");
    return 0;
}

int mx_testc_closestate(lua_State *L) {
    lua_close(mx_testc_state(L));
    return 0;
}

int mx_testc_doremote(lua_State *L) {
    lua_State *L1 = mx_testc_state(L);
    size_t len;
    const char *code = luaL_checklstring(L, 2, &len);
    lua_settop(L1, 0);
    int status = luaL_loadbufferx(L1, code, len, code, "t");
    if (status == LUA_OK) {
        status = lua_pcall(L1, 0, LUA_MULTRET, 0);
    }
    if (status != LUA_OK) {
        lua_pushnil(L);
        lua_pushstring(L, lua_tostring(L1, -1));
        lua_pushinteger(L, status);
        return 3;
    } else {
        int n = lua_gettop(L1);
        for (int i = 1; i <= n; i++) {
            lua_pushstring(L, lua_tostring(L1, i));
        }
        lua_pop(L1, n);
        return n;
    }
}

int mx_testc_newstack(lua_State *L) {
    lua_State *L1 = lua_newthread(L);
    size_t len;
    const char *code = luaL_checklstring(L, 1, &len);
    int status = luaL_loadbufferx(L1, code, len, code, "t");
    if (status == LUA_OK) {
        status = lua_pcall(L1, 0, 0, 0);
    }
    lua_pushinteger(L, status);
    return 1;
}

int mx_testc_ref_table(lua_State *L) {
    if (lua_istable(L, 2)) {
        return 2;
    } else {
        return LUA_REGISTRYINDEX;
    }
}

int mx_testc_ref(lua_State *L) {
    int t = mx_testc_ref_table(L);
    luaL_checkany(L, 1);
    lua_pushvalue(L, 1);
    lua_pushinteger(L, luaL_ref(L, t));
    return 1;
}

int mx_testc_getref(lua_State *L) {
    lua_rawgeti(L, mx_testc_ref_table(L), luaL_checkinteger(L, 1));
    return 1;
}

int mx_testc_unref(lua_State *L) {
    luaL_unref(L, mx_testc_ref_table(L), (int)luaL_checkinteger(L, 1));
    return 0;
}

int mx_testc_upvalue(lua_State *L) {
    int n = (int)luaL_checkinteger(L, 2);
    luaL_checktype(L, 1, LUA_TFUNCTION);
    if (lua_isnone(L, 3)) {
        const char *name = lua_getupvalue(L, 1, n);
        if (name == NULL) {
            return 0;
        } else {
            lua_pushstring(L, name);
            return 2;
        }
    } else {
        lua_pushstring(L, lua_setupvalue(L, 1, n));
        return 1;
    }
}

int mx_testc_newuserdata(lua_State *L) {
    size_t size = (size_t)luaL_optinteger(L, 1, 0);
    memset(lua_newuserdatauv(L, size, (int)luaL_optinteger(L, 2, 0)), 0, size);
    return 1;
}

int mx_testc_pushuserdata(lua_State *L) {
    lua_pushlightuserdata(L, (void *)(intptr_t)luaL_checkinteger(L, 1));
    return 1;
}

int mx_testc_udataval(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)(intptr_t)lua_touserdata(L, 1));
    return 1;
}

int mx_testc_s2d(lua_State *L) {
    double d;
    memcpy(&d, luaL_checkstring(L, 1), sizeof(d));
    lua_pushnumber(L, d);
    return 1;
}

int mx_testc_d2s(lua_State *L) {
    double d = luaL_checknumber(L, 1);
    lua_pushlstring(L, (const char *)&d, sizeof(d));
    return 1;
}

int mx_testc_num2int(lua_State *L) {
    lua_pushinteger(L, lua_tointeger(L, 1));
    return 1;
}

int mx_testc_makeseed(lua_State *L) {
    lua_pushinteger(L, luaL_makeseed(L));
    return 1;
}

int mx_testc_extern_const(lua_State *L) {
    size_t len;
    const char *s = luaL_checklstring(L, 1, &len);
    lua_pushexternalstring(L, s, len, NULL, NULL);
    return 1;
}

int mx_testc_extern(lua_State *L) {
    size_t len;
    const char *s = luaL_checklstring(L, 1, &len);
    void *ud;
    lua_Alloc f = lua_getallocf(L, &ud);
    char *copy = f(ud, NULL, 0, len + 1);
    memcpy(copy, s, len + 1);
    lua_pushexternalstring(L, copy, len, f, ud);
    return 1;
}

int mx_testc_totalmem(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)lua_gc(L, LUA_GCCOUNT) * 1024 + lua_gc(L, LUA_GCCOUNTB));
    return 1;
}

int mx_testc_nothing(lua_State *L) {
    return 0;
}

const luaL_Reg mx_testc_funcs[] = {
    { .name = "alloccount", .func = mx_testc_nothing },
    { .name = "checkmemory", .func = mx_testc_nothing },
    { .name = "checkpanic", .func = mx_testc_checkpanic },
    { .name = "closestate", .func = mx_testc_closestate },
    { .name = "d2s", .func = mx_testc_d2s },
    { .name = "doonnewstack", .func = mx_testc_newstack },
    { .name = "doremote", .func = mx_testc_doremote },
    { .name = "externKstr", .func = mx_testc_extern_const },
    { .name = "externstr", .func = mx_testc_extern },
    { .name = "getref", .func = mx_testc_getref },
    { .name = "loadlib", .func = mx_testc_loadlib },
    { .name = "makeCfunc", .func = mx_testc_make_cfunc },
    { .name = "makeseed", .func = mx_testc_makeseed },
    { .name = "newstate", .func = mx_testc_newstate },
    { .name = "newuserdata", .func = mx_testc_newuserdata },
    { .name = "nonblock", .func = mx_testc_nonblock },
    { .name = "num2int", .func = mx_testc_num2int },
    { .name = "pushuserdata", .func = mx_testc_pushuserdata },
    { .name = "ref", .func = mx_testc_ref },
    { .name = "resume", .func = mx_testc_resume },
    { .name = "s2d", .func = mx_testc_s2d },
    { .name = "sethook", .func = mx_testc_sethook },
    { .name = "testC", .func = mx_testc_run },
    { .name = "totalmem", .func = mx_testc_totalmem },
    { .name = "udataval", .func = mx_testc_udataval },
    { .name = "unref", .func = mx_testc_unref },
    { .name = "upvalue", .func = mx_testc_upvalue },
    {},
};

int luaopen_testc(lua_State *L) {
    luaL_newlib(L, mx_testc_funcs);
    return 1;
}

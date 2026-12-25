
#include "capi.h"
#include "../lua.h"
#include "../meta.h"
#include "../../../value/error.h"
#include "../../../value/obj.h"
#include "../../../value/string.h"
#include "../../../value/table.h"

_Static_assert(LUA_TNIL == MX_LUA_TYPE_NIL && LUA_TBOOLEAN == MX_LUA_TYPE_BOOLEAN && LUA_TNUMBER == MX_LUA_TYPE_INTEGER, "type tags match");
_Static_assert(LUA_TSTRING == MX_LUA_TYPE_STRING && LUA_TTABLE == MX_LUA_TYPE_TABLE && LUA_TFUNCTION == MX_LUA_TYPE_FUNCTION, "type tags match");
_Static_assert(LUA_TUSERDATA == MX_LUA_TYPE_USERDATA && LUA_TTHREAD == MX_LUA_TYPE_THREAD && LUA_TLIGHTUSERDATA == MX_LUA_TYPE_COUNT, "type tags match");
_Static_assert(LUA_OK == MX_STD_OK && LUA_ERRRUN == MX_STD_ERR_RUNTIME && LUA_ERRERR == MX_STD_ERR_HANDLER, "status codes match");
_Static_assert(LUA_REGISTRYINDEX == MX_STD_REGISTRYINDEX && LUA_MULTRET == MX_STD_MULTRET, "pseudo-indices match");

void mx_capi_check(lua_State *L) {
    if (L->vm->std_error.is_set) {
        longjmp(*mx_lua_of(L->vm)->foreign.jmp, 1);
    }
}

int32_t mx_capi_run(mx_std_state_t *ls, mx_std_fn_t *fn) {
    mx_lua_t *lua = mx_lua_of(ls->vm);
    mx_lua_foreign_t outer = lua->foreign;
    jmp_buf jmp;
    lua->foreign = (mx_lua_foreign_t) { .jmp = &jmp, .ls = ls };
    int32_t nret;
    if (setjmp(jmp) == 0) {
        nret = fn(ls);
    } else {
        nret = 0;
    }
    lua->foreign = outer;
    return nret;
}

void mx_ffi_capi_call(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_thread_t *th = vm->thread;
    mx_obj_cfn_t *cfn = (mx_obj_cfn_t *)mx_ref_obj(mx_thread_objs(th, th->frame + 2)->val.ref);
    mx_std_state_t ls = mx_std_state_enter(vm, args, (int32_t)nargs, "?", cfn->std_fn, vm->pending.is_ok);
    vm->pending.is_ok = false;
    mx_std_dispatch_finish(&ls, mx_capi_run(&ls, cfn->std_fn));
}

void *mx_capi_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    if (nsize == 0) {
        mx_mem_free(ptr);
        return NULL;
    } else if (ptr == NULL) {
        return mx_mem_alloc(nsize);
    } else {
        return mx_mem_realloc(ptr, nsize);
    }
}

void mx_capi_pushcfn(mx_std_state_t *ls, mx_std_fn_t *fn) {
    mx_t *vm = ls->vm;
    mx_obj_table_t *light = mx_obj_get_table(mx_lua_of(vm)->light_cfns);
    mx_obj_t key = mx_obj_of_lightuserdata((void *)(uintptr_t)fn);
    mx_obj_t known = mx_table_get(light, key);
    if (mx_obj_is_nil(known)) {
        mx_obj_t made = mx_std_cfn_alloc(vm, mx_ffi_capi_call, fn, NULL, 0, NULL);
        mx_std_push(ls, made);
        mx_table_set(vm, light, key, made);
    } else {
        mx_std_push(ls, known);
    }
}

const char *mx_capi_top_str(lua_State *L) {
    return mx_obj_get_string(mx_std_slots(L)[L->top - 1])->buf;
}

const char *mx_capi_vformat(mx_str_t *out, const char *fmt, va_list ap) {
    const char *p = fmt;
    while (*p != '\0') {
        const char *mark = strchr(p, '%');
        if (mark == NULL) {
            mx_str_append(out, p, (uint32_t)strlen(p));
            return NULL;
        }
        mx_str_append(out, p, (uint32_t)(mark - p));
        switch (mark[1]) {
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (s == NULL) {
                    mx_str_format(out, "(null)");
                } else {
                    mx_str_append(out, s, (uint32_t)strlen(s));
                }
                break;
            }
            case 'd': {
                mx_str_append_int(out, va_arg(ap, int));
                break;
            }
            case 'I': {
                mx_str_append_int(out, va_arg(ap, lua_Integer));
                break;
            }
            case 'f': {
                mx_str_float(out, va_arg(ap, lua_Number));
                break;
            }
            case 'p': {
                mx_str_format(out, "%p", va_arg(ap, void *));
                break;
            }
            case 'c': {
                mx_str_append_byte(out, (char)va_arg(ap, int));
                break;
            }
            case '%': {
                mx_str_append_byte(out, '%');
                break;
            }
            default: {
                return mark;
            }
        }
        p = mark + 2;
    }
    return NULL;
}

int lua_absindex(lua_State *L, int idx) {
    return mx_std_absindex(L, idx);
}

int lua_gettop(lua_State *L) {
    return L->top;
}

void lua_settop(lua_State *L, int index) {
    mx_std_settop(L, index);
    mx_capi_check(L);
}

void lua_pushvalue(lua_State *L, int index) {
    mx_std_pushvalue(L, index);
    mx_capi_check(L);
}

void lua_rotate(lua_State *L, int idx, int n) {
    mx_std_rotate(L, idx, n);
}

void lua_copy(lua_State *L, int fromidx, int toidx) {
    mx_std_copy(L, fromidx, toidx);
}

int lua_checkstack(lua_State *L, int n) {
    return mx_std_checkstack(L, n);
}

int lua_type(lua_State *L, int index) {
    mx_obj_t *at = mx_std_at(L, index);
    if (at == NULL) {
        return LUA_TNONE;
    } else if (mx_obj_is_lightuserdata(*at)) {
        return LUA_TLIGHTUSERDATA;
    } else if (mx_obj_is_number(*at)) {
        return LUA_TNUMBER;
    } else {
        return mx_meta_lua_type(L->vm, *at);
    }
}

const char *lua_typename(lua_State *L, int tp) {
    if (tp == LUA_TNONE) {
        return "no value";
    } else if (tp == LUA_TLIGHTUSERDATA) {
        return "userdata";
    } else {
        return mx_std_typename(L, tp);
    }
}

int lua_isnumber(lua_State *L, int index) {
    return mx_std_isnumber(L, index);
}

int lua_isstring(lua_State *L, int index) {
    return mx_std_isstring(L, index);
}

int lua_isinteger(lua_State *L, int index) {
    return mx_std_isinteger(L, index);
}

int lua_iscfunction(lua_State *L, int index) {
    mx_obj_t *at = mx_std_at(L, index);
    return at != NULL && (mx_obj_is_ffi(*at) || at->kind == L->vm->kinds.cfn);
}

int lua_isuserdata(lua_State *L, int index) {
    int t = lua_type(L, index);
    return t == LUA_TUSERDATA || t == LUA_TLIGHTUSERDATA;
}

lua_Number lua_tonumberx(lua_State *L, int index, int *isnum) {
    mx_obj_float_t v = mx_std_tofloat(L, index);
    if (isnum != NULL) {
        *isnum = v.is_num;
    }
    return v.value;
}

lua_Integer lua_tointegerx(lua_State *L, int index, int *isnum) {
    mx_obj_int_t v = mx_std_tointeger(L, index);
    if (isnum != NULL) {
        *isnum = v.is_int;
    }
    return v.value;
}

int lua_toboolean(lua_State *L, int index) {
    return mx_std_toboolean(L, index);
}

const char *lua_tolstring(lua_State *L, int index, size_t *len) {
    mx_std_str_t s = mx_std_tostring(L, index);
    if (len != NULL) {
        *len = s.len;
    }
    return s.ptr;
}

lua_Unsigned lua_rawlen(lua_State *L, int index) {
    return mx_std_rawlen(L, index);
}

lua_CFunction lua_tocfunction(lua_State *L, int index) {
    mx_obj_t *at = mx_std_at(L, index);
    if (at == NULL || at->kind != L->vm->kinds.cfn || ((mx_obj_cfn_t *)mx_obj_data_head(*at))->fn != mx_ffi_capi_call) {
        return NULL;
    } else {
        return ((mx_obj_cfn_t *)mx_obj_data_head(*at))->std_fn;
    }
}

void *lua_touserdata(lua_State *L, int index) {
    mx_obj_t *at = mx_std_at(L, index);
    if (at == NULL) {
        return NULL;
    } else if (mx_obj_is_lightuserdata(*at)) {
        return mx_obj_get_lightuserdata(*at);
    } else if (mx_std_udata_is(L->vm, *at)) {
        return mx_std_udata_payload(*at);
    } else {
        return NULL;
    }
}

int lua_rawequal(lua_State *L, int index1, int index2) {
    return mx_std_rawequal(L, index1, index2);
}

void lua_pushnil(lua_State *L) {
    mx_std_pushnil(L);
    mx_capi_check(L);
}

void lua_pushnumber(lua_State *L, lua_Number n) {
    mx_std_pushfloat(L, n);
    mx_capi_check(L);
}

void lua_pushinteger(lua_State *L, lua_Integer n) {
    mx_std_pushinteger(L, n);
    mx_capi_check(L);
}

void lua_pushboolean(lua_State *L, int b) {
    mx_std_pushboolean(L, b != 0);
    mx_capi_check(L);
}

void lua_pushlightuserdata(lua_State *L, void *p) {
    mx_std_push(L, mx_obj_of_lightuserdata(p));
    mx_capi_check(L);
}

const char *lua_pushlstring(lua_State *L, const char *s, size_t len) {
    mx_std_pushlstring(L, s, len);
    mx_capi_check(L);
    return mx_capi_top_str(L);
}

const char *lua_pushstring(lua_State *L, const char *s) {
    mx_std_pushstring(L, s);
    mx_capi_check(L);
    if (s == NULL) {
        return NULL;
    } else {
        return mx_capi_top_str(L);
    }
}

const char *lua_pushexternalstring(lua_State *L, const char *s, size_t len, lua_Alloc falloc, void *ud) {
    mx_std_pushlstring(L, s, len);
    if (falloc != NULL) {
        falloc(ud, (void *)(uintptr_t)s, len + 1, 0);
    }
    mx_capi_check(L);
    return mx_capi_top_str(L);
}

const char *lua_pushvfstring(lua_State *L, const char *fmt, va_list argp) {
    mx_str_t *buf = mx_str_new();
    const char *bad = mx_capi_vformat(buf, fmt, argp);
    if (bad != NULL) {
        mx_std_error(L, "invalid conversion '%%%c' to 'lua_pushfstring'", bad[1]);
    } else {
        mx_std_pushlstring(L, buf->buf, buf->len);
    }
    mx_str_free(buf);
    mx_capi_check(L);
    return mx_capi_top_str(L);
}

const char *lua_pushfstring(lua_State *L, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const char *got = lua_pushvfstring(L, fmt, ap);
    va_end(ap);
    return got;
}

void lua_pushcclosure(lua_State *L, lua_CFunction fn, int n) {
    mx_t *vm = L->vm;
    if (n < 0 || n > MX_STD_CFN_MAX_UPVALS) {
        mx_std_error(L, "too many upvalues (limit is %d)", MX_STD_CFN_MAX_UPVALS);
    } else if (n == 0) {
        mx_capi_pushcfn(L, fn);
    } else {
        mx_obj_t made = mx_std_cfn_alloc(vm, mx_ffi_capi_call, fn, NULL, (uint32_t)n, mx_std_slots(L) + L->top - n);
        L->top -= n;
        mx_std_push(L, made);
    }
    mx_capi_check(L);
}

int lua_getglobal(lua_State *L, const char *name) {
    mx_std_getglobal(L, name);
    mx_capi_check(L);
    return lua_type(L, -1);
}

int lua_gettable(lua_State *L, int index) {
    mx_std_gettable(L, index);
    mx_capi_check(L);
    return lua_type(L, -1);
}

int lua_getfield(lua_State *L, int index, const char *k) {
    mx_std_getfield(L, index, k);
    mx_capi_check(L);
    return lua_type(L, -1);
}

int lua_geti(lua_State *L, int index, lua_Integer i) {
    mx_std_geti(L, index, i);
    mx_capi_check(L);
    return lua_type(L, -1);
}

int lua_rawget(lua_State *L, int index) {
    mx_std_rawget(L, index);
    return lua_type(L, -1);
}

int lua_rawgeti(lua_State *L, int index, lua_Integer n) {
    mx_std_rawgeti(L, index, n);
    mx_capi_check(L);
    return lua_type(L, -1);
}

void lua_createtable(lua_State *L, int nseq, int nrec) {
    mx_std_createtable(L, (uint32_t)nseq, (uint32_t)nrec);
    mx_capi_check(L);
}

int lua_getmetatable(lua_State *L, int index) {
    bool has_meta = mx_std_getmetatable(L, index);
    mx_capi_check(L);
    return has_meta;
}

void lua_setglobal(lua_State *L, const char *name) {
    mx_std_setglobal(L, name);
}

void lua_settable(lua_State *L, int index) {
    mx_std_settable(L, index);
    mx_capi_check(L);
}

void lua_setfield(lua_State *L, int index, const char *k) {
    mx_std_setfield(L, index, k);
    mx_capi_check(L);
}

void lua_seti(lua_State *L, int index, lua_Integer n) {
    mx_std_seti(L, index, n);
    mx_capi_check(L);
}

void lua_rawset(lua_State *L, int index) {
    mx_std_rawset(L, index);
    mx_capi_check(L);
}

void lua_rawseti(lua_State *L, int index, lua_Integer i) {
    mx_std_rawseti(L, index, i);
}

int lua_setmetatable(lua_State *L, int index) {
    mx_std_setmetatable(L, index);
    return 1;
}

void lua_call(lua_State *L, int nargs, int nresults) {
    mx_std_call(L, nargs, nresults);
    mx_capi_check(L);
}

int lua_pcall(lua_State *L, int nargs, int nresults, int msgh) {
    return mx_std_pcall(L, nargs, nresults, msgh);
}

int lua_error(lua_State *L) {
    L->error = mx_error_value(L->vm, mx_std_slots(L)[L->top - 1]);
    mx_std_raise(L);
    longjmp(*mx_lua_of(L->vm)->foreign.jmp, 1);
}

int lua_next(lua_State *L, int index) {
    bool has_pair = mx_std_next(L, index);
    mx_capi_check(L);
    return has_pair;
}

void lua_len(lua_State *L, int index) {
    mx_obj_t *at = mx_std_at(L, index);
    mx_obj_t got = mx_meta_len(L->vm, *at);
    if (mx_obj_is_error(got)) {
        L->error = got;
        mx_std_raise(L);
    } else {
        mx_std_push(L, got);
    }
    mx_capi_check(L);
}

lua_Alloc lua_getallocf(lua_State *L, void **ud) {
    if (ud != NULL) {
        *ud = NULL;
    }
    return mx_capi_alloc;
}

void luaL_checkversion_sized(lua_State *L, int version, size_t integer_size, size_t number_size) {
    if (version != LUA_VERSION_NUM) {
        mx_std_error(L, "version mismatch: module needs %d, MiniVM provides %d", version, LUA_VERSION_NUM);
    } else if (integer_size != sizeof(lua_Integer) || number_size != sizeof(lua_Number)) {
        mx_std_error(L, "module and MiniVM have incompatible numeric types");
    }
    mx_capi_check(L);
}

void luaL_setfuncs(lua_State *L, const luaL_Reg *l, int nup) {
    for (const luaL_Reg *reg = l; reg->name != NULL; reg++) {
        if (reg->func == NULL) {
            lua_pushboolean(L, 0);
        } else {
            for (int i = 0; i < nup; i++) {
                lua_pushvalue(L, -nup);
            }
            lua_pushcclosure(L, reg->func, nup);
        }
        lua_setfield(L, -(nup + 2), reg->name);
    }
    lua_settop(L, -nup - 1);
}

void luaL_newlib(lua_State *L, const luaL_Reg *l) {
    lua_createtable(L, 0, 0);
    luaL_setfuncs(L, l, 0);
}

int luaL_error(lua_State *L, const char *fmt, ...) {
    mx_str_t *msg = mx_str_new_gc(L->vm);
    mx_std_where(L, 1, msg);
    va_list ap;
    va_start(ap, fmt);
    const char *bad = mx_capi_vformat(msg, fmt, ap);
    va_end(ap);
    if (bad != NULL) {
        mx_std_error(L, "invalid conversion '%%%c' to 'luaL_error'", bad[1]);
    } else {
        L->error = mx_error_value(L->vm, mx_obj_of_string(msg));
        mx_std_raise(L);
    }
    longjmp(*mx_lua_of(L->vm)->foreign.jmp, 1);
}

int luaL_argerror(lua_State *L, int arg, const char *extramsg) {
    mx_std_argerror(L, arg, extramsg);
    longjmp(*mx_lua_of(L->vm)->foreign.jmp, 1);
}

int luaL_typeerror(lua_State *L, int arg, const char *tname) {
    mx_std_typeerror(L, arg, tname);
    longjmp(*mx_lua_of(L->vm)->foreign.jmp, 1);
}

void luaL_checkany(lua_State *L, int arg) {
    mx_std_checkany(L, arg);
    mx_capi_check(L);
}

void luaL_checktype(lua_State *L, int arg, int t) {
    if (t != LUA_TLIGHTUSERDATA) {
        mx_std_checktype(L, arg, t);
    } else if (lua_type(L, arg) != LUA_TLIGHTUSERDATA) {
        mx_std_typeerror(L, arg, "light userdata");
    }
    mx_capi_check(L);
}

void luaL_checkstack(lua_State *L, int sz, const char *msg) {
    if (!mx_std_checkstack(L, sz)) {
        luaL_error(L, "stack overflow (%s)", msg);
    }
}

lua_Integer luaL_checkinteger(lua_State *L, int arg) {
    int64_t v = mx_std_checkinteger(L, arg);
    mx_capi_check(L);
    return v;
}

lua_Integer luaL_optinteger(lua_State *L, int arg, lua_Integer d) {
    int64_t v = mx_std_optinteger(L, arg, d);
    mx_capi_check(L);
    return v;
}

lua_Number luaL_checknumber(lua_State *L, int arg) {
    double v = mx_std_checkfloat(L, arg);
    mx_capi_check(L);
    return v;
}

lua_Number luaL_optnumber(lua_State *L, int arg, lua_Number d) {
    double v = mx_std_optfloat(L, arg, d);
    mx_capi_check(L);
    return v;
}

const char *luaL_checklstring(lua_State *L, int arg, size_t *l) {
    mx_std_str_t s = mx_std_checkstring(L, arg);
    mx_capi_check(L);
    if (l != NULL) {
        *l = s.len;
    }
    return s.ptr;
}

const char *luaL_optlstring(lua_State *L, int arg, const char *d, size_t *l) {
    mx_std_str_t s = mx_std_optstring(L, arg, d);
    mx_capi_check(L);
    if (l != NULL) {
        *l = s.len;
    }
    return s.ptr;
}

int luaL_checkoption(lua_State *L, int arg, const char *def, const char *const lst[]) {
    int32_t at = mx_std_checkoption(L, arg, def, lst);
    mx_capi_check(L);
    return at;
}

lua_Integer luaL_len(lua_State *L, int index) {
    int64_t n = mx_std_len_meta(L, index);
    mx_capi_check(L);
    return n;
}

int luaL_ref(lua_State *L, int t) {
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return LUA_REFNIL;
    } else {
        int at = lua_absindex(L, t);
        lua_rawgeti(L, at, 1);
        lua_Integer ref = lua_tointeger(L, -1);
        lua_pop(L, 1);
        if (ref != 0) {
            lua_rawgeti(L, at, ref);
            lua_rawseti(L, at, 1);
        } else {
            if (lua_rawlen(L, at) == 0) {
                lua_pushinteger(L, 0);
                lua_rawseti(L, at, 1);
            }
            ref = (lua_Integer)lua_rawlen(L, at) + 1;
        }
        lua_rawseti(L, at, ref);
        return (int)ref;
    }
}

void luaL_unref(lua_State *L, int t, int ref) {
    if (ref > 1) {
        int at = lua_absindex(L, t);
        lua_rawgeti(L, at, 1);
        lua_rawseti(L, at, ref);
        lua_pushinteger(L, ref);
        lua_rawseti(L, at, 1);
    }
}

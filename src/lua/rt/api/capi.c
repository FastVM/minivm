
#include "capi.h"
#include "../coro.h"
#include "../lua.h"
#include "../meta.h"
#include "../prim.h"
#include "../trace.h"
#include "../../front/dump.h"
#include "../../front/lex.h"
#include "../../../run/run.h"
#include "../../../value/error.h"
#include "../../../value/obj.h"
#include "../../../value/string.h"
#include "../../../value/table.h"
#include "../../../vm/gc.h"

_Static_assert(LUA_OK == MX_STD_OK && LUA_YIELD == MX_STD_YIELD && LUA_ERRRUN == MX_STD_ERR_RUNTIME && LUA_ERRSYNTAX == MX_STD_ERR_SYNTAX, "status codes match");
_Static_assert(LUA_ERRMEM == MX_STD_ERR_MEMORY && LUA_ERRERR == MX_STD_ERR_HANDLER, "status codes match");
_Static_assert(LUA_REGISTRYINDEX == MX_STD_REGISTRYINDEX && LUA_MULTRET == MX_STD_MULTRET, "pseudo-indices match");
_Static_assert(LUA_RIDX_GLOBALS == MX_STD_RIDX_GLOBALS && LUA_RIDX_MAINTHREAD == MX_STD_RIDX_MAINTHREAD, "registry indices match");
_Static_assert(LUA_MASKCALL == MX_LUA_HOOK_CALL && LUA_MASKRET == MX_LUA_HOOK_RETURN && LUA_MASKLINE == MX_LUA_HOOK_LINE && LUA_MASKCOUNT == MX_LUA_HOOK_COUNT, "hook masks match");
_Static_assert(LUA_HOOKCALL == MX_LUA_HOOK_EVENT_CALL && LUA_HOOKRET == MX_LUA_HOOK_EVENT_RETURN && LUA_HOOKLINE == MX_LUA_HOOK_EVENT_LINE, "hook events match");
_Static_assert(LUA_HOOKCOUNT == MX_LUA_HOOK_EVENT_COUNT && LUA_HOOKTAILCALL == MX_LUA_HOOK_EVENT_TAIL, "hook events match");
_Static_assert(LUA_EXTRASPACE == sizeof(void *), "the extra space is one pointer");
_Static_assert(sizeof(luaL_Stream) == sizeof(mx_std_stream_t) && offsetof(luaL_Stream, closef) == offsetof(mx_std_stream_t, closef), "file handles match");
_Static_assert(LUA_N2SBUFFSZ >= MX_STR_FLOAT_CAP, "number text fits");

const char lua_ident[] = "MiniVM " MX_VERSION " for " LUA_RELEASE;

void mx_capi_throw(lua_State *L) {
    mx_lua_t *lua = mx_lua_of(L->vm);
    if (lua->jmp != NULL) {
        longjmp(*lua->jmp, MX_CAPI_JUMP_LEAVE);
    } else {
        L->th->failure = mx_capi_take_error(L);
        L->th->is_failed = true;
        L->th->failure = mx_coro_kill(L->vm, L->th);
        L->th->is_failed = true;
        mx_std_push(L, mx_error_payload(L->th->failure));
        if (lua->panic != NULL) {
            lua->panic(L);
        }
        abort();
    }
}

mx_obj_t mx_capi_take_error(lua_State *L) {
    mx_obj_t err = L->vm->std_error.value;
    L->vm->std_error = (mx_std_error_t) { .value = mx_obj_of_nil() };
    return err;
}

mx_capi_turn_t mx_capi_begin(lua_State *L) {
    mx_t *vm = L->vm;
    mx_std_sync(L);
    mx_capi_turn_t turn = (mx_capi_turn_t) { .th = vm->thread, .own = L->th->status, .other = vm->thread->status };
    if (vm->thread != L->th) {
        mx_vm_hold(vm, mx_obj_of_thread(vm->thread));
        vm->thread->status = MX_THREAD_NORMAL;
        L->th->status = MX_THREAD_RUNNING;
        vm->thread = L->th;
    }
    return turn;
}

void mx_capi_end(lua_State *L, mx_capi_turn_t turn) {
    mx_t *vm = L->vm;
    if (turn.th != L->th) {
        mx_vm_release(vm);
        L->th->status = turn.own;
        turn.th->status = turn.other;
        vm->thread = turn.th;
    }
    mx_capi_check(L);
}

void mx_capi_gc_run(lua_State *L) {
    mx_t *vm = L->vm;
    if (!vm->is_gc_stopped && !vm->std_error.is_set && !vm->pending.is_set) {
        uint32_t no_gc = vm->no_gc;
        mx_std_sync(L);
        vm->no_gc = 0;
        mx_run_collect(vm);
        vm->no_gc = no_gc;
    }
}

bool mx_capi_guard(lua_State *L, mx_capi_body_t *body, void *ud) {
    mx_lua_t *lua = mx_lua_of(L->vm);
    jmp_buf *outer = lua->jmp;
    jmp_buf jmp;
    lua->jmp = &jmp;
    if (setjmp(jmp) == 0) {
        body(L, ud);
        lua->jmp = outer;
        return true;
    } else {
        lua->jmp = outer;
        return false;
    }
}

int32_t mx_capi_run(lua_State *L, mx_std_fn_t *fn) {
    mx_t *vm = L->vm;
    mx_lua_t *lua = mx_lua_of(vm);
    jmp_buf *outer = lua->jmp;
    jmp_buf jmp;
    lua->jmp = &jmp;
    int32_t nret;
    if (setjmp(jmp) == MX_CAPI_JUMP_LEAVE) {
        nret = 0;
    } else if (vm->pending.is_cont) {
        mx_pending_cont_t cont = vm->pending.cont;
        vm->pending.is_cont = false;
        nret = cont.k(L, cont.status, cont.ctx);
    } else {
        nret = fn(L);
    }
    if (vm->tbcs.len != 0 && !vm->std_error.is_set && !vm->pending.is_set) {
        nret = mx_capi_close_rest(L, nret);
    }
    lua->jmp = outer;
    return nret;
}

int mx_capi_close_rest(lua_State *L, int nret) {
    while (mx_std_has_tbc(L, L->base)) {
        mx_prim_tbc_t tbc = mx_prim_tbc_take(L->vm, L->th, L->base);
        mx_std_push(L, tbc.handler);
        mx_std_push(L, tbc.value);
        lua_callk(L, 1, 0, nret, mx_capi_closed);
    }
    return nret;
}

int mx_capi_closed(lua_State *L, int status, lua_KContext ctx) {
    return (int)ctx;
}

void mx_ffi_capi_call(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_thread_t *th = vm->thread;
    mx_obj_cfn_t *cfn = (mx_obj_cfn_t *)mx_ref_obj(mx_thread_objs(th, th->frame + 2)->val.ref);
    lua_State *L = mx_std_state_of(vm, th);
    mx_std_state_t outer = *L;
    *L = mx_std_state_enter(vm, args, (int32_t)nargs, NULL, cfn->std_fn, vm->pending.is_ok);
    vm->pending.is_ok = false;
    int32_t nret = mx_capi_run(L, cfn->std_fn);
    if (vm->tbcs.len != 0 && vm->std_error.is_set && !L->can_pend && mx_std_has_tbc(L, L->base)) {
        mx_std_tbc_close(L, L->base);
    }
    mx_std_dispatch_finish(L, nret);
    *L = outer;
}

bool mx_std_is_capi(const mx_t *vm, mx_obj_t fn) {
    return fn.kind == vm->kinds.cfn && ((const mx_obj_cfn_t *)mx_obj_data_head(fn))->fn == mx_ffi_capi_call;
}

int32_t mx_std_capi_invoke(mx_std_state_t *ls, mx_std_fn_t *fn) {
    lua_State *L = mx_std_state_of(ls->vm, ls->th);
    mx_std_state_t outer = *L;
    *L = *ls;
    int32_t nret = mx_capi_run(L, fn);
    *ls = *L;
    *L = outer;
    return nret;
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

void mx_capi_put(lua_State *L, int32_t npop, mx_obj_t got) {
    if (mx_obj_is_error(got)) {
        mx_error_locate(L->vm, mx_obj_get_error(got), NULL);
        L->error = got;
        mx_std_raise(L);
    } else {
        L->top -= npop;
        mx_std_push(L, got);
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
            case 'U': {
                mx_lex_utf8_encode(out, va_arg(ap, unsigned long));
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

mx_obj_t mx_capi_globals(lua_State *L) {
    return mx_table_get(mx_obj_get_table(mx_lua_of(L->vm)->registry), mx_obj_of_int(LUA_RIDX_GLOBALS));
}

int mx_capi_type_of(mx_t *vm, mx_obj_t v) {
    if (mx_obj_is_lightuserdata(v)) {
        return LUA_TLIGHTUSERDATA;
    } else {
        switch (mx_meta_lua_type(vm, v)) {
            case MX_LUA_TYPE_NIL: {
                return LUA_TNIL;
            }
            case MX_LUA_TYPE_BOOLEAN: {
                return LUA_TBOOLEAN;
            }
            case MX_LUA_TYPE_INTEGER:
            case MX_LUA_TYPE_FLOAT: {
                return LUA_TNUMBER;
            }
            case MX_LUA_TYPE_STRING: {
                return LUA_TSTRING;
            }
            case MX_LUA_TYPE_TABLE: {
                return LUA_TTABLE;
            }
            case MX_LUA_TYPE_FUNCTION: {
                return LUA_TFUNCTION;
            }
            case MX_LUA_TYPE_THREAD: {
                return LUA_TTHREAD;
            }
            default: {
                return LUA_TUSERDATA;
            }
        }
    }
}

lua_State *lua_newstate(lua_Alloc f, void *ud, unsigned seed) {
    mx_t *vm = mx_vm_new((mx_vm_opts_t) { .jit_threshold = MX_JIT_THRESHOLD_DEFAULT });
    mx_lua_t *lua = mx_lua_open(vm, false);
    mx_lua_drop_extensions(vm);
    mx_capi_strip_libs(vm);
    lua->allocf = f;
    lua->alloc_ud = ud;
    lua->warn.fn = mx_capi_warn_none;
    return mx_std_state_of(vm, vm->main);
}

void lua_close(lua_State *L) {
    mx_t *vm = L->vm;
    vm->thread = vm->main;
    mx_lua_close(vm);
    mx_vm_free(vm);
}

lua_State *lua_newthread(lua_State *L) {
    mx_t *vm = L->vm;
    mx_thread_t *th = mx_thread_new(vm, mx_obj_of_nil());
    th->status = MX_THREAD_DEAD;
    mx_std_push(L, mx_obj_of_thread(th));
    if (vm->thread != L->th && L->th->hook != NULL && L->th->hook->mask != 0 && L->th->hook->cfn != NULL) {
        mx_std_debug_hook_set(vm, th, L->th->hook->cfn, L->th->hook->mask, L->th->hook->count);
    }
    lua_State *L1 = mx_std_state_of(vm, th);
    mx_capi_gc(L);
    return L1;
}

int lua_closethread(lua_State *L, lua_State *from) {
    mx_t *vm = L->vm;
    mx_thread_t *th = L->th;
    if (th == vm->thread && th != vm->main) {
        th->is_closing = true;
        L->error = mx_error_value(vm, mx_obj_of_nil());
        mx_std_raise(L);
        mx_capi_throw(L);
    } else {
        mx_obj_t err = mx_coro_kill(vm, th);
        if (th == vm->main) {
            th->status = MX_THREAD_RUNNING;
        }
        if (mx_obj_is_error(err)) {
            mx_std_push(L, mx_error_payload(err));
        }
        return mx_std_status_of(err);
    }
}

lua_CFunction lua_atpanic(lua_State *L, lua_CFunction panicf) {
    mx_lua_t *lua = mx_lua_of(L->vm);
    lua_CFunction old = lua->panic;
    lua->panic = panicf;
    return old;
}

lua_Number lua_version(lua_State *L) {
    return LUA_VERSION_NUM;
}

int lua_absindex(lua_State *L, int idx) {
    return mx_std_absindex(L, idx);
}

int lua_gettop(lua_State *L) {
    return L->top;
}

void lua_settop(lua_State *L, int idx) {
    int top;
    if (idx < 0) {
        top = L->top + idx + 1;
    } else {
        top = idx;
    }
    uint32_t from = L->base + 2 * (uint32_t)top;
    if (L->vm->tbcs.len != 0 && top < L->top && mx_std_has_tbc(L, from)) {
        mx_capi_turn_t turn = mx_capi_begin(L);
        mx_std_tbc_close(L, from);
        mx_capi_end(L, turn);
    }
    mx_std_settop(L, top);
    mx_capi_check(L);
}

void lua_pushvalue(lua_State *L, int idx) {
    mx_std_pushvalue(L, idx);
    mx_capi_check(L);
}

void lua_rotate(lua_State *L, int idx, int n) {
    mx_std_rotate(L, idx, n);
}

void lua_copy(lua_State *L, int fromidx, int toidx) {
    if (toidx < LUA_REGISTRYINDEX && L->upvals != NULL) {
        mx_obj_t *from = mx_std_at(L, fromidx);
        if (from != NULL) {
            mx_std_setupval(L, (uint32_t)(LUA_REGISTRYINDEX - toidx) - 1, *from);
        }
    } else {
        mx_std_copy(L, fromidx, toidx);
    }
}

int lua_checkstack(lua_State *L, int n) {
    return mx_std_checkstack(L, n);
}

void lua_xmove(lua_State *from, lua_State *to, int n) {
    if (from != to) {
        from->top -= n;
        for (int i = 0; i < n; i++) {
            mx_std_push(to, mx_std_slots(from)[from->top + i]);
        }
        mx_std_sync(from);
    }
}

int lua_type(lua_State *L, int idx) {
    mx_obj_t *at = mx_std_at(L, idx);
    if (at == NULL) {
        return LUA_TNONE;
    } else {
        return mx_capi_type_of(L->vm, *at);
    }
}

const char *lua_typename(lua_State *L, int tp) {
    switch (tp) {
        case LUA_TNONE: {
            return mx_meta_lua_typename(MX_LUA_TYPE_NONE);
        }
        case LUA_TNIL: {
            return mx_meta_lua_typename(MX_LUA_TYPE_NIL);
        }
        case LUA_TBOOLEAN: {
            return mx_meta_lua_typename(MX_LUA_TYPE_BOOLEAN);
        }
        case LUA_TNUMBER: {
            return mx_meta_lua_typename(MX_LUA_TYPE_INTEGER);
        }
        case LUA_TSTRING: {
            return mx_meta_lua_typename(MX_LUA_TYPE_STRING);
        }
        case LUA_TTABLE: {
            return mx_meta_lua_typename(MX_LUA_TYPE_TABLE);
        }
        case LUA_TFUNCTION: {
            return mx_meta_lua_typename(MX_LUA_TYPE_FUNCTION);
        }
        case LUA_TTHREAD: {
            return mx_meta_lua_typename(MX_LUA_TYPE_THREAD);
        }
        default: {
            return mx_meta_lua_typename(MX_LUA_TYPE_USERDATA);
        }
    }
}

int lua_isnumber(lua_State *L, int idx) {
    return mx_std_isnumber(L, idx);
}

int lua_isstring(lua_State *L, int idx) {
    return mx_std_isstring(L, idx);
}

int lua_isinteger(lua_State *L, int idx) {
    return mx_std_isinteger(L, idx);
}

int lua_iscfunction(lua_State *L, int idx) {
    mx_obj_t *at = mx_std_at(L, idx);
    return at != NULL && (mx_obj_is_ffi(*at) || at->kind == L->vm->kinds.cfn);
}

int lua_isuserdata(lua_State *L, int idx) {
    int t = lua_type(L, idx);
    return t == LUA_TUSERDATA || t == LUA_TLIGHTUSERDATA;
}

lua_Number lua_tonumberx(lua_State *L, int idx, int *isnum) {
    mx_obj_float_t v = mx_std_tofloat(L, idx);
    if (isnum != NULL) {
        *isnum = v.is_num;
    }
    return v.value;
}

lua_Integer lua_tointegerx(lua_State *L, int idx, int *isnum) {
    mx_obj_int_t v = mx_std_tointeger(L, idx);
    if (isnum != NULL) {
        *isnum = v.is_int;
    }
    return v.value;
}

int lua_toboolean(lua_State *L, int idx) {
    return mx_std_toboolean(L, idx);
}

const char *lua_tolstring(lua_State *L, int idx, size_t *len) {
    mx_std_str_t s = mx_std_tostring(L, idx);
    if (len != NULL) {
        *len = s.len;
    }
    return s.ptr;
}

lua_Unsigned lua_rawlen(lua_State *L, int idx) {
    return mx_std_rawlen(L, idx);
}

lua_CFunction lua_tocfunction(lua_State *L, int idx) {
    mx_obj_t *at = mx_std_at(L, idx);
    lua_CFunction fn;
    bool is_light;
    if (at == NULL) {
        return NULL;
    } else if (mx_obj_is_ffi(*at)) {
        fn = mx_capi_fn_of_ffi(mx_obj_get_ffi(*at));
        is_light = true;
    } else if (at->kind == L->vm->kinds.cfn) {
        const mx_obj_cfn_t *cfn = (const mx_obj_cfn_t *)mx_obj_data_head(*at);
        fn = cfn->std_fn;
        is_light = cfn->len == 0;
    } else {
        return NULL;
    }
    if (is_light && fn != NULL) {
        mx_table_set(L->vm, mx_obj_get_table(mx_lua_of(L->vm)->light_cfns), mx_obj_of_lightuserdata((void *)(uintptr_t)fn), *at);
    }
    return fn;
}

lua_CFunction mx_capi_fn_of_ffi(mx_ffi_t *ffi) {
    if (ffi == mx_prim_pcall) {
        return mx_capi_base_pcall;
    } else if (ffi == mx_prim_xpcall) {
        return mx_capi_base_xpcall;
    } else {
        return mx_std_fn_of_ffi(ffi);
    }
}

int mx_capi_base_pcall(lua_State *L) {
    luaL_checkany(L, 1);
    int status = lua_pcall(L, lua_gettop(L) - 1, LUA_MULTRET, 0);
    lua_pushboolean(L, status == LUA_OK);
    lua_insert(L, 1);
    return lua_gettop(L);
}

int mx_capi_base_xpcall(lua_State *L) {
    luaL_checktype(L, 2, LUA_TFUNCTION);
    int n = lua_gettop(L) - 2;
    lua_pushvalue(L, 1);
    lua_insert(L, 3);
    int status = lua_pcall(L, n, LUA_MULTRET, 2);
    lua_pushboolean(L, status == LUA_OK);
    lua_replace(L, 2);
    return lua_gettop(L) - 1;
}

void *lua_touserdata(lua_State *L, int idx) {
    mx_obj_t *at = mx_std_at(L, idx);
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

lua_State *lua_tothread(lua_State *L, int idx) {
    mx_obj_t *at = mx_std_at(L, idx);
    if (at == NULL || at->kind != L->vm->kinds.thread) {
        return NULL;
    } else {
        return mx_std_state_of(L->vm, mx_obj_get_thread(*at));
    }
}

const void *lua_topointer(lua_State *L, int idx) {
    mx_obj_t *at = mx_std_at(L, idx);
    if (at == NULL) {
        return NULL;
    } else {
        switch (mx_capi_type_of(L->vm, *at)) {
            case LUA_TNIL:
            case LUA_TBOOLEAN:
            case LUA_TNUMBER: {
                return NULL;
            }
            default: {
                return mx_gc_address(L->vm, *at);
            }
        }
    }
}

void lua_arith(lua_State *L, int op) {
    const mx_op_t *ops = (const mx_op_t[]) {
        [LUA_OPADD] = MX_OP_ADD,
        [LUA_OPSUB] = MX_OP_SUB,
        [LUA_OPMUL] = MX_OP_MUL,
        [LUA_OPMOD] = MX_OP_MOD,
        [LUA_OPPOW] = MX_OP_POW,
        [LUA_OPDIV] = MX_OP_DIV,
        [LUA_OPIDIV] = MX_OP_IDIV,
        [LUA_OPBAND] = MX_OP_BAND,
        [LUA_OPBOR] = MX_OP_BOR,
        [LUA_OPBXOR] = MX_OP_BXOR,
        [LUA_OPSHL] = MX_OP_SHL,
        [LUA_OPSHR] = MX_OP_SHR,
    };
    mx_obj_t *slots = mx_std_slots(L);
    mx_obj_t last = slots[L->top - 1];
    mx_capi_turn_t turn = mx_capi_begin(L);
    if (op == LUA_OPUNM) {
        mx_capi_put(L, 1, mx_meta_unm(L->vm, last));
    } else if (op == LUA_OPBNOT) {
        mx_capi_put(L, 1, mx_meta_bnot(L->vm, last));
    } else {
        mx_capi_put(L, 2, mx_meta_arith(L->vm, ops[op], slots[L->top - 2], last));
    }
    mx_capi_end(L, turn);
}

int lua_rawequal(lua_State *L, int idx1, int idx2) {
    return mx_std_rawequal(L, idx1, idx2);
}

int lua_compare(lua_State *L, int idx1, int idx2, int op) {
    mx_op_t which;
    if (op == LUA_OPEQ) {
        which = MX_OP_EQ;
    } else if (op == LUA_OPLT) {
        which = MX_OP_LT;
    } else {
        which = MX_OP_LE;
    }
    mx_capi_turn_t turn = mx_capi_begin(L);
    bool is_true = mx_std_compare(L, idx1, idx2, which);
    mx_capi_end(L, turn);
    return is_true;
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

int lua_pushthread(lua_State *L) {
    mx_std_push(L, mx_obj_of_thread(L->th));
    mx_capi_check(L);
    return L->th == L->vm->main;
}

const char *lua_pushlstring(lua_State *L, const char *s, size_t len) {
    if (len == 0) {
        mx_std_pushlstring(L, "", 0);
    } else if (len > MX_STD_MAX_STRING || !mx_mem_fits(len)) {
        mx_std_error_memory(L);
    } else {
        mx_std_pushlstring(L, s, len);
    }
    mx_capi_check(L);
    mx_capi_gc(L);
    return mx_capi_top_str(L);
}

const char *lua_pushstring(lua_State *L, const char *s) {
    if (s == NULL) {
        lua_pushnil(L);
        return NULL;
    } else {
        return lua_pushlstring(L, s, strlen(s));
    }
}

const char *lua_pushexternalstring(lua_State *L, const char *s, size_t len, lua_Alloc falloc, void *ud) {
    const char *copy = lua_pushlstring(L, s, len);
    if (falloc != NULL) {
        falloc(ud, (void *)(uintptr_t)s, len + 1, 0);
    }
    return copy;
}

const char *lua_pushvfstring(lua_State *L, const char *fmt, va_list argp) {
    mx_str_t *buf = mx_str_new();
    const char *bad = mx_capi_vformat(buf, fmt, argp);
    if (bad != NULL) {
        mx_std_error_noloc(L, "invalid conversion '%%%c' to 'lua_pushfstring'", bad[1]);
    } else {
        mx_std_pushlstring(L, buf->buf, buf->len);
    }
    mx_str_free(buf);
    mx_capi_check(L);
    mx_capi_gc(L);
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
    mx_capi_gc(L);
}

int lua_getglobal(lua_State *L, const char *name) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_capi_put(L, 0, mx_meta_index(L->vm, mx_capi_globals(L), mx_obj_intern(L->vm, name)));
    mx_capi_end(L, turn);
    return lua_type(L, -1);
}

int lua_gettable(lua_State *L, int idx) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_gettable(L, idx);
    mx_capi_end(L, turn);
    return lua_type(L, -1);
}

int lua_getfield(lua_State *L, int idx, const char *k) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_getfield(L, idx, k);
    mx_capi_end(L, turn);
    return lua_type(L, -1);
}

int lua_geti(lua_State *L, int idx, lua_Integer n) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_geti(L, idx, n);
    mx_capi_end(L, turn);
    return lua_type(L, -1);
}

int lua_rawget(lua_State *L, int idx) {
    mx_std_rawget(L, idx);
    return lua_type(L, -1);
}

int lua_rawgeti(lua_State *L, int idx, lua_Integer n) {
    mx_std_rawgeti(L, idx, n);
    mx_capi_check(L);
    return lua_type(L, -1);
}

int lua_rawgetp(lua_State *L, int idx, const void *p) {
    int at = lua_absindex(L, idx);
    mx_std_push(L, mx_obj_of_lightuserdata((void *)(uintptr_t)p));
    mx_capi_check(L);
    return lua_rawget(L, at);
}

void lua_createtable(lua_State *L, int narr, int nrec) {
    size_t bytes = (size_t)narr * sizeof(mx_obj_t) + (size_t)nrec * 3 * sizeof(mx_table_entry_t);
    if (nrec > 1 << 30) {
        mx_std_error_noloc(L, "table overflow");
    } else if (!mx_mem_fits(bytes)) {
        mx_std_error_memory(L);
    } else {
        mx_std_createtable(L, (uint32_t)narr, (uint32_t)nrec);
    }
    mx_capi_check(L);
    mx_capi_gc(L);
}

void *lua_newuserdatauv(lua_State *L, size_t sz, int nuvalue) {
    if (sz > PTRDIFF_MAX || !mx_mem_fits(sz)) {
        mx_std_error_memory(L);
    } else {
        mx_std_push(L, mx_obj_of_table(mx_table_new_udata(L->vm, sz, (uint32_t)nuvalue)));
    }
    mx_capi_check(L);
    mx_capi_gc(L);
    return lua_touserdata(L, -1);
}

int lua_getmetatable(lua_State *L, int objindex) {
    bool has_meta = mx_std_getmetatable(L, objindex);
    mx_capi_check(L);
    return has_meta;
}

int lua_getiuservalue(lua_State *L, int idx, int n) {
    mx_obj_t v = *mx_std_at(L, idx);
    if (n < 1 || (size_t)n > mx_std_udata_nuv(v)) {
        lua_pushnil(L);
        return LUA_TNONE;
    } else {
        mx_std_push(L, mx_table_get(mx_obj_get_table(v), mx_obj_of_int(n)));
        mx_capi_check(L);
        return lua_type(L, -1);
    }
}

void lua_setglobal(lua_State *L, const char *name) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_obj_t got = mx_meta_newindex(L->vm, mx_capi_globals(L), mx_obj_intern(L->vm, name), mx_std_slots(L)[L->top - 1]);
    if (mx_obj_is_error(got)) {
        mx_capi_put(L, 0, got);
    } else {
        L->top -= 1;
    }
    mx_capi_end(L, turn);
}

void lua_settable(lua_State *L, int idx) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_settable(L, idx);
    mx_capi_end(L, turn);
}

void lua_setfield(lua_State *L, int idx, const char *k) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_setfield(L, idx, k);
    mx_capi_end(L, turn);
}

void lua_seti(lua_State *L, int idx, lua_Integer n) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_seti(L, idx, n);
    mx_capi_end(L, turn);
}

void lua_rawset(lua_State *L, int idx) {
    mx_std_rawset(L, idx);
    mx_capi_check(L);
}

void lua_rawseti(lua_State *L, int idx, lua_Integer n) {
    mx_std_rawseti(L, idx, n);
    mx_capi_check(L);
}

void lua_rawsetp(lua_State *L, int idx, const void *p) {
    int at = lua_absindex(L, idx);
    mx_std_push(L, mx_obj_of_lightuserdata((void *)(uintptr_t)p));
    mx_std_insert(L, -2);
    lua_rawset(L, at);
}

int lua_setmetatable(lua_State *L, int objindex) {
    mx_std_setmetatable(L, objindex);
    return 1;
}

int lua_setiuservalue(lua_State *L, int idx, int n) {
    mx_obj_t v = *mx_std_at(L, idx);
    bool is_valid = n >= 1 && (size_t)n <= mx_std_udata_nuv(v);
    if (is_valid) {
        mx_table_set(L->vm, mx_obj_get_table(v), mx_obj_of_int(n), mx_std_slots(L)[L->top - 1]);
    }
    L->top -= 1;
    return is_valid;
}

bool mx_capi_can_yield(lua_State *L) {
    mx_t *vm = L->vm;
    return L->th == vm->thread && L->can_pend && mx_coro_can_yield(vm, L->th);
}

const char mx_capi_caller_src[] = "return function(f, ...) return f(...) end";

mx_obj_t mx_capi_caller(lua_State *L) {
    mx_t *vm = L->vm;
    mx_lua_t *lua = mx_lua_of(vm);
    if (mx_obj_is_nil(lua->caller)) {
        mx_chunk_compiled_t got = mx_chunk_compile(vm, mx_capi_caller_src, sizeof(mx_capi_caller_src) - 1, "=[C call]");
        mx_std_sync(L);
        lua->caller = mx_call(vm, mx_std_load_closure(vm, got.entry, mx_obj_of_nil()), 0, NULL);
        mx_obj_get_closure(lua->caller)->block->func->is_hidden = true;
    }
    return lua->caller;
}

void mx_capi_call_nested(lua_State *L, int nargs, int nresults, mx_obj_t handler, lua_KContext ctx, lua_KFunction k, mx_link_tag_t tag) {
    mx_t *vm = L->vm;
    mx_thread_t *th = L->th;
    int32_t kept = L->top - nargs - 1;
    mx_obj_t fn = mx_std_slots(L)[kept];
    int32_t from;
    if (mx_obj_is_closure(fn)) {
        from = kept + 1;
    } else {
        fn = mx_capi_caller(L);
        from = kept;
    }
    mx_std_sync(L);
    mx_std_cont_push(th, (mx_std_cont_t) { .k = k, .ctx = ctx, .at = th->frame, .kept = (uint32_t)kept, .nresults = nresults });
    mx_run_result_t res = mx_call_nested(vm, fn, (uint32_t)(L->top - from), mx_std_slots(L) + from, handler, tag);
    if (res.status == MX_RUN_YIELD) {
        mx_call_pend(vm, MX_RUN_PENDING_KIND_YIELD_OUT, mx_obj_of_nil(), mx_obj_of_nil(), NULL, 0, NULL);
        longjmp(*mx_lua_of(vm)->jmp, MX_CAPI_JUMP_LEAVE);
    }
    mx_std_cont_drop(th, th->frame);
    if (res.status == MX_RUN_ERROR && tag == MX_LINK_K_PROTECT && !th->is_closing) {
        mx_error_locate(vm, mx_obj_get_error(res.error), NULL);
        L->top = kept;
        mx_std_push(L, mx_error_payload(res.error));
        vm->pending.cont = (mx_pending_cont_t) { .k = k, .ctx = ctx, .status = mx_std_status_of(res.error) };
        vm->pending.is_cont = true;
        longjmp(*mx_lua_of(vm)->jmp, MX_CAPI_JUMP_CONTINUE);
    } else if (res.status == MX_RUN_ERROR) {
        mx_error_locate(vm, mx_obj_get_error(res.error), NULL);
        L->top = kept;
        L->error = res.error;
        mx_std_raise(L);
    } else {
        mx_std_take_rets(L, kept, nresults);
    }
    mx_capi_check(L);
}

void lua_callk(lua_State *L, int nargs, int nresults, lua_KContext ctx, lua_KFunction k) {
    if (k != NULL && mx_capi_can_yield(L)) {
        mx_capi_call_nested(L, nargs, nresults, mx_obj_of_nil(), ctx, k, MX_LINK_K);
    } else {
        mx_capi_turn_t turn = mx_capi_begin(L);
        mx_std_call(L, nargs, nresults);
        mx_capi_end(L, turn);
    }
}

int lua_pcallk(lua_State *L, int nargs, int nresults, int errfunc, lua_KContext ctx, lua_KFunction k) {
    if (k != NULL && mx_capi_can_yield(L)) {
        mx_obj_t handler;
        if (errfunc != 0) {
            handler = *mx_std_at(L, errfunc);
        } else {
            handler = mx_obj_of_nil();
        }
        mx_capi_call_nested(L, nargs, nresults, handler, ctx, k, MX_LINK_K_PROTECT);
        return LUA_OK;
    } else {
        mx_capi_turn_t turn = mx_capi_begin(L);
        mx_std_status_t status = mx_std_pcall(L, nargs, nresults, errfunc);
        if (status != MX_STD_OK && L->th->is_closing) {
            L->error = mx_error_value(L->vm, mx_obj_of_nil());
            mx_std_raise(L);
        }
        mx_capi_end(L, turn);
        return status;
    }
}

void mx_capi_read(lua_State *L, void *ud) {
    mx_capi_read_t *r = ud;
    size_t size = 0;
    const char *piece = r->reader(L, r->ud, &size);
    while (piece != NULL && size != 0) {
        mx_str_append(r->text, piece, (uint32_t)size);
        piece = r->reader(L, r->ud, &size);
    }
}

int lua_load(lua_State *L, lua_Reader reader, void *dt, const char *chunkname, const char *mode) {
    mx_capi_read_t r = (mx_capi_read_t) { .text = mx_str_new(), .reader = reader, .ud = dt };
    int top = L->top;
    mx_std_status_t status;
    if (!mx_capi_guard(L, mx_capi_read, &r)) {
        mx_obj_t err = mx_capi_take_error(L);
        L->top = top;
        mx_std_push(L, mx_error_payload(err));
        status = mx_std_status_of(err);
    } else {
        const char *name;
        if (chunkname != NULL) {
            name = chunkname;
        } else {
            name = "?";
        }
        const char *allowed;
        if (mode == NULL || (strchr(mode, 'B') != NULL && strchr(mode, 't') != NULL)) {
            allowed = "bt";
        } else if (strchr(mode, 'B') != NULL) {
            allowed = "b";
        } else {
            allowed = mode;
        }
        status = mx_std_load_chunk(L, r.text->buf, r.text->len, name, allowed, mx_capi_globals(L));
    }
    mx_str_free(r.text);
    mx_capi_check(L);
    mx_capi_gc(L);
    return status;
}

int lua_dump(lua_State *L, lua_Writer writer, void *data, int strip) {
    mx_obj_t fn = mx_std_slots(L)[L->top - 1];
    mx_str_t *out;
    if (mx_obj_is_closure(fn)) {
        out = mx_dump_function(L->vm, mx_obj_get_closure(fn)->block, strip != 0);
    } else {
        out = NULL;
    }
    if (out == NULL) {
        return 1;
    } else {
        mx_std_pushlstring(L, out->buf, out->len);
        mx_str_free(out);
        mx_capi_check(L);
        int at = L->top;
        size_t len;
        const char *text = lua_tolstring(L, at, &len);
        int status = writer(L, text, len, data);
        if (status == 0) {
            status = writer(L, NULL, 0, data);
        }
        lua_remove(L, at);
        return status;
    }
}

int lua_yieldk(lua_State *L, int nresults, lua_KContext ctx, lua_KFunction k) {
    mx_t *vm = L->vm;
    if (!mx_capi_can_yield(L)) {
        if (L->th == vm->main) {
            mx_std_error_noloc(L, "attempt to yield from outside a coroutine");
        } else {
            mx_std_error_noloc(L, "attempt to yield across a C-call boundary");
        }
        mx_capi_throw(L);
    } else if (L->is_hook) {
        mx_call_pend(vm, MX_RUN_PENDING_KIND_YIELD, mx_obj_of_nil(), mx_obj_of_nil(), NULL, 0, NULL);
        return 0;
    } else {
        uint32_t kept = (uint32_t)(L->top - nresults);
        mx_run_pending_kind_t kind;
        if (k != NULL) {
            mx_std_cont_push(L->th, (mx_std_cont_t) { .k = k, .ctx = ctx, .at = L->th->frame, .kept = kept, .nresults = LUA_MULTRET });
            kind = MX_RUN_PENDING_KIND_YIELDK;
        } else {
            kind = MX_RUN_PENDING_KIND_YIELD;
        }
        mx_call_pend(vm, kind, mx_obj_of_nil(), mx_obj_of_nil(), NULL, (uint32_t)nresults, mx_std_slots(L) + kept);
        vm->pending.call.kept = kept;
        longjmp(*mx_lua_of(vm)->jmp, MX_CAPI_JUMP_LEAVE);
    }
}

int mx_capi_resume_error(lua_State *L, int narg, const char *msg) {
    L->top -= narg;
    lua_pushstring(L, msg);
    return LUA_ERRRUN;
}

int lua_resume(lua_State *L, lua_State *from, int narg, int *nres) {
    mx_t *vm = L->vm;
    mx_thread_t *th = L->th;
    bool is_own = th == vm->thread;
    bool is_idle = th->frame == MX_THREAD_NONE && !th->is_failed && (is_own || th->status == MX_THREAD_DEAD);
    if (th->status == MX_THREAD_NORMAL || (th->status == MX_THREAD_RUNNING && !is_idle)) {
        return mx_capi_resume_error(L, narg, "cannot resume non-suspended coroutine");
    } else if (th->status != MX_THREAD_SUSPENDED && (!is_idle || L->top <= narg)) {
        return mx_capi_resume_error(L, narg, "cannot resume dead coroutine");
    } else if (vm->call_depth >= MX_RUN_C_DEPTH) {
        return mx_capi_resume_error(L, narg, "C stack overflow");
    }
    const mx_obj_t *args = mx_std_slots(L) + L->top - narg;
    if (is_idle) {
        mx_std_arm(vm, th, (uint32_t)narg);
    } else {
        L->top -= narg;
        mx_std_sync(L);
        mx_std_cont_rekeep(th, (uint32_t)L->top);
    }
    if (is_own) {
        mx_thread_t *host = mx_thread_new(vm, mx_obj_of_nil());
        host->status = MX_THREAD_RUNNING;
        mx_vm_hold(vm, mx_obj_of_thread(host));
        vm->thread = host;
    }
    mx_run_result_t res = mx_resume(vm, th, (uint32_t)narg, args);
    if (is_own) {
        mx_vm_release(vm);
        vm->thread = th;
        if (th->status == MX_THREAD_DEAD) {
            th->status = MX_THREAD_RUNNING;
        }
    }
    if (res.status == MX_RUN_ERROR) {
        mx_std_push(L, mx_error_payload(res.error));
        return mx_std_status_of(res.error);
    } else {
        for (uint32_t i = 0; i < vm->rets.len; i++) {
            mx_std_push(L, vm->rets.vals[i]);
        }
        *nres = (int)vm->rets.len;
        return mx_std_thread_status(th);
    }
}

int lua_status(lua_State *L) {
    return mx_std_thread_status(L->th);
}

int lua_isyieldable(lua_State *L) {
    if (L->th == L->vm->thread) {
        return mx_capi_can_yield(L);
    } else {
        return L->th != L->vm->main;
    }
}

void mx_capi_warn_none(void *ud, const char *msg, int tocont) {
}

void lua_setwarnf(lua_State *L, lua_WarnFunction f, void *ud) {
    mx_lua_warn_t *warn = &mx_lua_of(L->vm)->warn;
    if (f != NULL) {
        warn->fn = f;
    } else {
        warn->fn = mx_capi_warn_none;
    }
    warn->ud = ud;
}

void lua_warning(lua_State *L, const char *msg, int tocont) {
    mx_lua_warning(L->vm, msg, tocont != 0);
}

int lua_gc(lua_State *L, int what, ...) {
    mx_t *vm = L->vm;
    mx_gc_t *gc = vm->gc;
    if (gc->is_finalizing) {
        return -1;
    }
    int got;
    va_list ap;
    va_start(ap, what);
    switch (what) {
        case LUA_GCSTOP:
        case LUA_GCRESTART: {
            vm->is_gc_stopped = what == LUA_GCSTOP;
            got = 0;
            break;
        }
        case LUA_GCCOLLECT: {
            gc->is_major_forced = true;
            mx_std_sync(L);
            mx_gc_collect(vm);
            got = 0;
            break;
        }
        case LUA_GCCOUNT: {
            got = (int)(mx_gc_bytes(vm) >> 10);
            break;
        }
        case LUA_GCCOUNTB: {
            got = (int)(mx_gc_bytes(vm) & 1023);
            break;
        }
        case LUA_GCSTEP: {
            mx_std_sync(L);
            got = mx_gc_step(vm, va_arg(ap, size_t) >> 10);
            break;
        }
        case LUA_GCISRUNNING: {
            got = !vm->is_gc_stopped;
            break;
        }
        case LUA_GCGEN:
        case LUA_GCINC: {
            if (gc->is_generational) {
                got = LUA_GCGEN;
            } else {
                got = LUA_GCINC;
            }
            gc->is_generational = what == LUA_GCGEN;
            gc->is_major_mode = false;
            break;
        }
        case LUA_GCPARAM: {
            const mx_gc_param_t *params = (const mx_gc_param_t[]) {
                [LUA_GCPMINORMUL] = MX_GC_PARAM_MINORMUL,
                [LUA_GCPMAJORMINOR] = MX_GC_PARAM_MAJORMINOR,
                [LUA_GCPMINORMAJOR] = MX_GC_PARAM_MINORMAJOR,
                [LUA_GCPPAUSE] = MX_GC_PARAM_PAUSE,
                [LUA_GCPSTEPMUL] = MX_GC_PARAM_STEPMUL,
                [LUA_GCPSTEPSIZE] = MX_GC_PARAM_STEPSIZE,
            };
            uint32_t *param = &gc->params[params[va_arg(ap, int)]];
            int value = va_arg(ap, int);
            got = (int)*param;
            if (value >= 0) {
                *param = (uint32_t)value;
            }
            break;
        }
        default: {
            got = -1;
            break;
        }
    }
    va_end(ap);
    return got;
}

int lua_error(lua_State *L) {
    L->error = mx_error_value(L->vm, mx_std_slots(L)[L->top - 1]);
    mx_std_raise(L);
    mx_capi_throw(L);
}

int lua_next(lua_State *L, int idx) {
    bool has_pair = mx_std_next(L, idx);
    mx_capi_check(L);
    return has_pair;
}

void lua_concat(lua_State *L, int n) {
    if (n == 0) {
        lua_pushstring(L, "");
    } else {
        mx_capi_turn_t turn = mx_capi_begin(L);
        for (int i = 1; i < n && !L->vm->std_error.is_set; i++) {
            const mx_obj_t *slots = mx_std_slots(L);
            mx_capi_put(L, 2, mx_meta_concat(L->vm, slots[L->top - 2], slots[L->top - 1]));
            mx_std_sync(L);
        }
        mx_capi_end(L, turn);
        mx_capi_gc(L);
    }
}

void lua_len(lua_State *L, int idx) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_capi_put(L, 0, mx_meta_len(L->vm, *mx_std_at(L, idx)));
    mx_capi_end(L, turn);
}

unsigned lua_numbertocstring(lua_State *L, int idx, char *buff) {
    mx_obj_t *at = mx_std_at(L, idx);
    if (at == NULL || !mx_obj_is_number(*at)) {
        return 0;
    } else {
        mx_str_t *text = mx_str_new();
        mx_std_tostr_into(L->vm, text, *at);
        unsigned size = text->len + 1;
        memcpy(buff, text->buf, size);
        mx_str_free(text);
        return size;
    }
}

size_t lua_stringtonumber(lua_State *L, const char *s) {
    size_t len = strlen(s);
    mx_obj_num_t num = mx_std_str2num(s, len);
    if (num.is_num) {
        mx_std_push(L, num.value);
        mx_capi_check(L);
        return len + 1;
    } else {
        return 0;
    }
}

lua_Alloc lua_getallocf(lua_State *L, void **ud) {
    const mx_lua_t *lua = mx_lua_of(L->vm);
    if (ud != NULL) {
        *ud = lua->alloc_ud;
    }
    if (lua->allocf != NULL) {
        return lua->allocf;
    } else {
        return luaL_alloc;
    }
}

void lua_setallocf(lua_State *L, lua_Alloc f, void *ud) {
    mx_lua_t *lua = mx_lua_of(L->vm);
    lua->allocf = f;
    lua->alloc_ud = ud;
}

void lua_toclose(lua_State *L, int idx) {
    mx_t *vm = L->vm;
    int at = lua_absindex(L, idx);
    mx_obj_t v = *mx_std_at(L, at);
    if (mx_obj_is_truthy(v)) {
        if (mx_obj_is_nil(mx_prim_close_handler(vm, v))) {
            mx_std_error_noloc(L, "variable '(C temporary)' got a non-closable value");
        } else {
            mx_prim_tbc_note(vm, (mx_tbc_t) { .value = v, .thread = L->th, .at = L->base + 2 * (uint32_t)(at - 1) });
        }
        mx_capi_check(L);
    }
}

void lua_closeslot(lua_State *L, int idx) {
    int at = lua_absindex(L, idx);
    uint32_t from = L->base + 2 * (uint32_t)(at - 1);
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_tbc_close(L, from);
    mx_capi_end(L, turn);
    mx_std_slots(L)[at - 1] = mx_obj_of_nil();
}

mx_frame_t mx_capi_frame(lua_State *L, const lua_Debug *ar) {
    uint32_t p = (uint32_t)((uintptr_t)ar->i_ci - 1);
    mx_frame_iter_t it = mx_frame_iter(L->th);
    mx_frame_t f = mx_frame_next(&it);
    while (f.is_valid && f.p != p) {
        f = mx_frame_next(&it);
    }
    return f;
}

int lua_getstack(lua_State *L, int level, lua_Debug *ar) {
    mx_frame_t f = mx_std_debug_frame(L->th, level);
    if (f.is_valid) {
        ar->i_ci = (struct CallInfo *)((uintptr_t)f.p + 1);
    }
    return f.is_valid;
}

int lua_getinfo(lua_State *L, const char *what, lua_Debug *ar) {
    mx_frame_t f;
    mx_obj_t fn;
    const char *opts;
    if (what[0] == '>') {
        f = (mx_frame_t) {};
        L->top -= 1;
        fn = mx_std_slots(L)[L->top];
        opts = what + 1;
    } else {
        f = mx_capi_frame(L, ar);
        fn = mx_frame_fn(&f);
        opts = what;
    }
    mx_std_debug_info_t info = mx_std_debug_describe(L->vm, &f, fn, opts);
    int is_valid = 1;
    for (const char *p = opts; *p != '\0'; p++) {
        switch (*p) {
            case 'S': {
                ar->source = info.source;
                ar->srclen = strlen(info.source);
                ar->what = info.what;
                ar->linedefined = (int)info.linedefined;
                ar->lastlinedefined = (int)info.lastlinedefined;
                memcpy(ar->short_src, info.short_src.id, sizeof(info.short_src.id));
                break;
            }
            case 'l': {
                ar->currentline = (int)info.currentline;
                break;
            }
            case 'u': {
                ar->nups = (unsigned char)info.nups;
                ar->nparams = (unsigned char)info.nparams;
                ar->isvararg = info.is_vararg;
                break;
            }
            case 'n': {
                ar->name = info.name;
                ar->namewhat = info.namewhat;
                break;
            }
            case 't': {
                ar->istailcall = info.is_tail;
                ar->extraargs = (unsigned char)info.extraargs;
                break;
            }
            case 'r': {
                ar->ftransfer = (int)info.ftransfer;
                ar->ntransfer = (int)info.ntransfer;
                break;
            }
            case 'f':
            case 'L': {
                break;
            }
            default: {
                is_valid = 0;
                break;
            }
        }
    }
    if (strchr(opts, 'f') != NULL) {
        mx_std_push(L, fn);
    }
    if (strchr(opts, 'L') != NULL) {
        mx_std_debug_push_lines(L, fn);
    }
    mx_capi_check(L);
    return is_valid;
}

_Static_assert(sizeof(((lua_Debug *)NULL)->short_src) == sizeof(((mx_error_chunkid_t *)NULL)->id), "short sources have the same size");

const char *lua_getlocal(lua_State *L, const lua_Debug *ar, int n) {
    if (ar == NULL) {
        return mx_std_debug_param_name(mx_std_slots(L)[L->top - 1], n);
    } else {
        mx_frame_t f = mx_capi_frame(L, ar);
        mx_std_debug_local_t local = mx_std_debug_local(L, &f, n);
        if (local.name != NULL) {
            mx_std_push(L, local.value);
            mx_capi_check(L);
        }
        return local.name;
    }
}

const char *lua_setlocal(lua_State *L, const lua_Debug *ar, int n) {
    mx_frame_t f = mx_capi_frame(L, ar);
    const char *name = mx_std_debug_local_set(L, &f, n, mx_std_slots(L)[L->top - 1]);
    L->top -= 1;
    return name;
}

const char *lua_getupvalue(lua_State *L, int funcindex, int n) {
    mx_obj_t fn = *mx_std_at(L, funcindex);
    const char *name = mx_std_debug_upname(L->vm, fn, n);
    if (name != NULL) {
        mx_std_push(L, mx_std_debug_upget(fn, n));
        mx_capi_check(L);
    }
    return name;
}

const char *lua_setupvalue(lua_State *L, int funcindex, int n) {
    mx_obj_t fn = *mx_std_at(L, funcindex);
    const char *name = mx_std_debug_upname(L->vm, fn, n);
    if (name != NULL) {
        mx_std_debug_upset(L->vm, fn, n, mx_std_slots(L)[L->top - 1]);
        L->top -= 1;
    }
    return name;
}

void *lua_upvalueid(lua_State *L, int fidx, int n) {
    return mx_std_debug_upid_of(L->vm, *mx_std_at(L, fidx), n);
}

void lua_upvaluejoin(lua_State *L, int fidx1, int n1, int fidx2, int n2) {
    mx_std_debug_upjoin(L->vm, *mx_std_at(L, fidx1), n1, *mx_std_at(L, fidx2), n2);
}

void mx_capi_lua_hook(lua_State *L, lua_Debug *ar) {
    mx_obj_t got = mx_std_debug_hook_call(L->vm, L->th, (mx_lua_hook_event_t)ar->event, ar->currentline);
    if (mx_obj_is_error(got)) {
        L->error = got;
        mx_std_raise(L);
        mx_capi_throw(L);
    }
}

void lua_sethook(lua_State *L, lua_Hook func, int mask, int count) {
    mx_lua_hookf_t *cfn;
    if (func == mx_capi_lua_hook) {
        cfn = NULL;
    } else {
        cfn = (mx_lua_hookf_t *)(void *)func;
    }
    uint32_t events;
    if (func == NULL) {
        events = 0;
    } else {
        events = (uint32_t)mask;
    }
    mx_std_debug_hook_set(L->vm, L->th, cfn, events, count);
}

lua_Hook lua_gethook(lua_State *L) {
    const mx_lua_hook_t *hook = L->th->hook;
    if (hook == NULL || hook->mask == 0) {
        return NULL;
    } else if (hook->cfn == NULL) {
        return mx_capi_lua_hook;
    } else {
        return (lua_Hook)(void *)hook->cfn;
    }
}

int lua_gethookmask(lua_State *L) {
    if (L->th->hook == NULL) {
        return 0;
    } else {
        return (int)L->th->hook->mask;
    }
}

int lua_gethookcount(lua_State *L) {
    if (L->th->hook == NULL) {
        return 0;
    } else {
        return (int)L->th->hook->count;
    }
}

void mx_capi_fire(lua_State *L, void *ud) {
    mx_capi_fire_t *fire = ud;
    fire->fn(L, fire->info);
}

mx_obj_t mx_std_capi_hook(mx_t *vm, mx_thread_t *th, mx_lua_hook_event_t event, int64_t line) {
    lua_State *L = mx_std_state_of(vm, th);
    mx_std_state_t outer = *L;
    uint32_t frame = th->frame;
    uint32_t p = th->top;
    lua_Debug info = (lua_Debug) {
        .event = event,
        .currentline = (int)line,
        .i_ci = (struct CallInfo *)((uintptr_t)mx_frame_at_level(th, 0).p + 1),
    };
    mx_thread_reserve(vm, th, p + 2 + MX_RUN_SLACK);
    th->slots[p].bits = mx_link_make(frame, MX_LINK_HOOK);
    th->slots[p + 1].bits = 0;
    th->frame = p;
    th->top = p + 2;
    *L = (mx_std_state_t) {
        .vm = vm,
        .th = th,
        .base = p + 2,
        .error = mx_obj_of_nil(),
        .can_pend = event == MX_LUA_HOOK_EVENT_LINE || event == MX_LUA_HOOK_EVENT_COUNT,
        .is_hook = true,
    };
    vm->call_depth += 1;
    bool is_done = mx_capi_guard(L, mx_capi_fire, &(mx_capi_fire_t) { .fn = (lua_Hook)(void *)th->hook->cfn, .info = &info });
    vm->call_depth -= 1;
    th->frame = frame;
    th->top = p;
    *L = outer;
    if (is_done) {
        return mx_obj_of_nil();
    } else {
        return mx_capi_take_error(L);
    }
}

void luaL_checkversion_(lua_State *L, lua_Number ver, size_t sz) {
    if (sz != LUAL_NUMSIZES) {
        luaL_error(L, "core and library have incompatible numeric types");
    } else if (ver != lua_version(L)) {
        luaL_error(L, "version mismatch: library needs %f, MiniVM provides %f", ver, lua_version(L));
    }
}

int luaL_getmetafield(lua_State *L, int obj, const char *e) {
    if (!lua_getmetatable(L, obj)) {
        return LUA_TNIL;
    } else {
        lua_pushstring(L, e);
        int tt = lua_rawget(L, -2);
        if (tt == LUA_TNIL) {
            lua_pop(L, 2);
        } else {
            lua_remove(L, -2);
        }
        return tt;
    }
}

int luaL_callmeta(lua_State *L, int obj, const char *e) {
    int at = lua_absindex(L, obj);
    if (luaL_getmetafield(L, at, e) == LUA_TNIL) {
        return 0;
    } else {
        lua_pushvalue(L, at);
        lua_call(L, 1, 1);
        return 1;
    }
}

const char *luaL_tolstring(lua_State *L, int idx, size_t *len) {
    int at = lua_absindex(L, idx);
    mx_capi_turn_t turn = mx_capi_begin(L);
    mx_std_tostring_meta(L, at);
    mx_capi_end(L, turn);
    mx_capi_gc(L);
    return lua_tolstring(L, -1, len);
}

int luaL_argerror(lua_State *L, int arg, const char *extramsg) {
    mx_std_argerror(L, arg, extramsg);
    mx_capi_throw(L);
}

int luaL_typeerror(lua_State *L, int arg, const char *tname) {
    mx_std_typeerror(L, arg, tname);
    mx_capi_throw(L);
}

const char *luaL_checklstring(lua_State *L, int arg, size_t *l) {
    mx_std_str_t s = mx_std_checkstring(L, arg);
    mx_capi_check(L);
    if (l != NULL) {
        *l = s.len;
    }
    return s.ptr;
}

const char *luaL_optlstring(lua_State *L, int arg, const char *def, size_t *l) {
    mx_std_str_t s = mx_std_optstring(L, arg, def);
    mx_capi_check(L);
    if (l != NULL) {
        *l = s.len;
    }
    return s.ptr;
}

lua_Number luaL_checknumber(lua_State *L, int arg) {
    double v = mx_std_checkfloat(L, arg);
    mx_capi_check(L);
    return v;
}

lua_Number luaL_optnumber(lua_State *L, int arg, lua_Number def) {
    double v = mx_std_optfloat(L, arg, def);
    mx_capi_check(L);
    return v;
}

lua_Integer luaL_checkinteger(lua_State *L, int arg) {
    int64_t v = mx_std_checkinteger(L, arg);
    mx_capi_check(L);
    return v;
}

lua_Integer luaL_optinteger(lua_State *L, int arg, lua_Integer def) {
    int64_t v = mx_std_optinteger(L, arg, def);
    mx_capi_check(L);
    return v;
}

void luaL_checkstack(lua_State *L, int sz, const char *msg) {
    if (!lua_checkstack(L, sz)) {
        if (msg != NULL) {
            luaL_error(L, "stack overflow (%s)", msg);
        } else {
            luaL_error(L, "stack overflow");
        }
    }
}

void luaL_checktype(lua_State *L, int arg, int t) {
    if (lua_type(L, arg) != t) {
        luaL_typeerror(L, arg, lua_typename(L, t));
    }
}

void luaL_checkany(lua_State *L, int arg) {
    mx_std_checkany(L, arg);
    mx_capi_check(L);
}

int luaL_newmetatable(lua_State *L, const char *tname) {
    if (luaL_getmetatable(L, tname) != LUA_TNIL) {
        return 0;
    } else {
        lua_pop(L, 1);
        lua_createtable(L, 0, 2);
        lua_pushstring(L, tname);
        lua_setfield(L, -2, "__name");
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, tname);
        return 1;
    }
}

void luaL_setmetatable(lua_State *L, const char *tname) {
    luaL_getmetatable(L, tname);
    lua_setmetatable(L, -2);
}

void *luaL_testudata(lua_State *L, int ud, const char *tname) {
    void *p = lua_touserdata(L, ud);
    if (p != NULL && lua_getmetatable(L, ud)) {
        luaL_getmetatable(L, tname);
        if (!lua_rawequal(L, -1, -2)) {
            p = NULL;
        }
        lua_pop(L, 2);
        return p;
    } else {
        return NULL;
    }
}

void *luaL_checkudata(lua_State *L, int ud, const char *tname) {
    void *p = luaL_testudata(L, ud, tname);
    luaL_argexpected(L, p != NULL, ud, tname);
    return p;
}

void luaL_where(lua_State *L, int lvl) {
    mx_error_where_t where;
    if (lvl >= 0) {
        where = mx_std_where_of(L, (uint32_t)lvl);
    } else {
        where = (mx_error_where_t) { .len = 0 };
    }
    lua_pushlstring(L, where.text, where.len);
}

int luaL_error(lua_State *L, const char *fmt, ...) {
    mx_str_t *msg = mx_str_new_gc(L->vm);
    mx_std_where(L, 1, msg);
    va_list ap;
    va_start(ap, fmt);
    const char *bad = mx_capi_vformat(msg, fmt, ap);
    va_end(ap);
    if (bad != NULL) {
        mx_std_error_noloc(L, "invalid conversion '%%%c' to 'lua_pushfstring'", bad[1]);
    } else {
        L->error = mx_error_value(L->vm, mx_obj_of_string(msg));
        mx_std_raise(L);
    }
    mx_capi_throw(L);
}

int luaL_checkoption(lua_State *L, int arg, const char *def, const char *const lst[]) {
    int32_t at = mx_std_checkoption(L, arg, def, lst);
    mx_capi_check(L);
    return at;
}

int luaL_fileresult(lua_State *L, int stat, const char *fname) {
    int32_t n = mx_std_io_fileresult(L, stat != 0, fname);
    mx_capi_check(L);
    return n;
}

int luaL_execresult(lua_State *L, int stat) {
    int32_t n = mx_std_os_execresult(L, stat);
    mx_capi_check(L);
    return n;
}

void *luaL_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    if (nsize == 0) {
        mx_mem_free(ptr);
        return NULL;
    } else {
        return realloc(ptr, nsize);
    }
}

int luaL_ref(lua_State *L, int t) {
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return LUA_REFNIL;
    } else {
        int at = lua_absindex(L, t);
        int ref;
        if (lua_rawgeti(L, at, 1) == LUA_TNUMBER) {
            ref = (int)lua_tointeger(L, -1);
        } else {
            ref = 0;
            lua_pushinteger(L, 0);
            lua_rawseti(L, at, 1);
        }
        lua_pop(L, 1);
        if (ref != 0) {
            lua_rawgeti(L, at, ref);
            lua_rawseti(L, at, 1);
        } else {
            ref = (int)lua_rawlen(L, at) + 1;
        }
        lua_rawseti(L, at, ref);
        return ref;
    }
}

void luaL_unref(lua_State *L, int t, int ref) {
    if (ref >= 0) {
        int at = lua_absindex(L, t);
        lua_rawgeti(L, at, 1);
        lua_rawseti(L, at, ref);
        lua_pushinteger(L, ref);
        lua_rawseti(L, at, 1);
    }
}

int luaL_loadfilex(lua_State *L, const char *filename, const char *mode) {
    const char *allowed;
    if (mode != NULL) {
        allowed = mode;
    } else {
        allowed = "bt";
    }
    mx_std_status_t status = mx_std_load_file(L, filename, allowed, mx_capi_globals(L));
    mx_capi_check(L);
    mx_capi_gc(L);
    return status;
}

const char *mx_capi_text_reader(lua_State *L, void *ud, size_t *size) {
    mx_capi_text_t *text = ud;
    *size = text->len;
    text->len = 0;
    return text->ptr;
}

int luaL_loadbufferx(lua_State *L, const char *buff, size_t sz, const char *name, const char *mode) {
    return lua_load(L, mx_capi_text_reader, &(mx_capi_text_t) { .ptr = buff, .len = sz }, name, mode);
}

int luaL_loadstring(lua_State *L, const char *s) {
    return luaL_loadbuffer(L, s, strlen(s), s);
}

int mx_capi_panic(lua_State *L) {
    const char *msg;
    if (lua_type(L, -1) == LUA_TSTRING) {
        msg = lua_tostring(L, -1);
    } else {
        msg = "error object is not a string";
    }
    fprintf(stderr, "PANIC: unprotected error in call to Lua API (%s)\n", msg);
    fflush(stderr);
    return 0;
}

lua_State *luaL_newstate(void) {
    lua_State *L = lua_newstate(luaL_alloc, NULL, luaL_makeseed(NULL));
    lua_atpanic(L, mx_capi_panic);
    mx_lua_of(L->vm)->warn = (mx_lua_warn_t) { .is_on = true };
    return L;
}

unsigned luaL_makeseed(lua_State *L) {
    return (unsigned)time(NULL) ^ (unsigned)clock() ^ (unsigned)((uintptr_t)&L >> 4);
}

lua_Integer luaL_len(lua_State *L, int idx) {
    mx_capi_turn_t turn = mx_capi_begin(L);
    int64_t n = mx_std_len_meta(L, idx);
    mx_capi_end(L, turn);
    return n;
}

void luaL_addgsub(luaL_Buffer *b, const char *s, const char *p, const char *r) {
    size_t len = strlen(p);
    const char *at = s;
    const char *hit = strstr(at, p);
    while (hit != NULL) {
        luaL_addlstring(b, at, (size_t)(hit - at));
        luaL_addstring(b, r);
        at = hit + len;
        hit = strstr(at, p);
    }
    luaL_addstring(b, at);
}

const char *luaL_gsub(lua_State *L, const char *s, const char *p, const char *r) {
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    luaL_addgsub(&b, s, p, r);
    luaL_pushresult(&b);
    return lua_tostring(L, -1);
}

void luaL_setfuncs(lua_State *L, const luaL_Reg *l, int nup) {
    luaL_checkstack(L, nup, "too many upvalues");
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
    lua_pop(L, nup);
}

int luaL_getsubtable(lua_State *L, int idx, const char *fname) {
    if (lua_getfield(L, idx, fname) == LUA_TTABLE) {
        return 1;
    } else {
        lua_pop(L, 1);
        int at = lua_absindex(L, idx);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, at, fname);
        return 0;
    }
}

void luaL_traceback(lua_State *L, lua_State *L1, const char *msg, int level) {
    mx_str_t *out = mx_str_new();
    if (msg != NULL) {
        mx_str_append(out, msg, (uint32_t)strlen(msg));
        mx_str_append_byte(out, '\n');
    }
    mx_trace_append(L->vm, out, L1->th, (uint32_t)level);
    mx_std_pushlstring(L, out->buf, out->len);
    mx_str_free(out);
    mx_capi_check(L);
}

void luaL_requiref(lua_State *L, const char *modname, lua_CFunction openf, int glb) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    lua_getfield(L, -1, modname);
    if (!lua_toboolean(L, -1)) {
        lua_pop(L, 1);
        lua_pushcfunction(L, openf);
        lua_pushstring(L, modname);
        lua_call(L, 1, 1);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, modname);
    }
    lua_remove(L, -2);
    if (glb) {
        lua_pushvalue(L, -1);
        lua_setglobal(L, modname);
    }
}

void luaL_buffinit(lua_State *L, luaL_Buffer *B) {
    B->L = L;
    B->b = B->init.b;
    B->n = 0;
    B->size = LUAL_BUFFERSIZE;
    lua_pushlightuserdata(L, B);
}

char *luaL_prepbuffsize(luaL_Buffer *B, size_t sz) {
    if (B->size - B->n < sz) {
        lua_State *L = B->L;
        size_t want = B->size / 2 * 3;
        if (want < B->n + sz) {
            want = B->n + sz;
        }
        if (sz > PTRDIFF_MAX - B->n) {
            luaL_error(L, "resulting string too large");
        } else if (!mx_mem_fits(want)) {
            mx_std_error_memory(L);
            mx_capi_throw(L);
        }
        if (B->b == B->init.b) {
            char *box = lua_newuserdatauv(L, want, 0);
            memcpy(box, B->b, B->n);
            lua_remove(L, -2);
        } else {
            mx_table_udata_resize(L->vm, mx_obj_get_table(*mx_std_at(L, -1)), want);
        }
        B->b = lua_touserdata(L, -1);
        B->size = want;
    }
    return B->b + B->n;
}

void luaL_addlstring(luaL_Buffer *B, const char *s, size_t l) {
    if (l != 0) {
        memcpy(luaL_prepbuffsize(B, l), s, l);
        luaL_addsize(B, l);
    }
}

void luaL_addstring(luaL_Buffer *B, const char *s) {
    luaL_addlstring(B, s, strlen(s));
}

void luaL_addvalue(luaL_Buffer *B) {
    lua_State *L = B->L;
    size_t len;
    const char *s = lua_tolstring(L, -1, &len);
    lua_insert(L, -2);
    memcpy(luaL_prepbuffsize(B, len), s, len);
    luaL_addsize(B, len);
    lua_remove(L, -2);
}

void luaL_pushresult(luaL_Buffer *B) {
    lua_State *L = B->L;
    lua_pushlstring(L, B->b, B->n);
    if (B->b != B->init.b) {
        mx_table_udata_resize(L->vm, mx_obj_get_table(*mx_std_at(L, -2)), 0);
    }
    lua_remove(L, -2);
}

void luaL_pushresultsize(luaL_Buffer *B, size_t sz) {
    luaL_addsize(B, sz);
    luaL_pushresult(B);
}

char *luaL_buffinitsize(lua_State *L, luaL_Buffer *B, size_t sz) {
    luaL_buffinit(L, B);
    return luaL_prepbuffsize(B, sz);
}

const mx_capi_lib_t mx_capi_libs[MX_CAPI_LIBS] = {
    { .name = LUA_GNAME, .open = luaopen_base },
    { .name = LUA_LOADLIBNAME, .open = luaopen_package },
    { .name = LUA_COLIBNAME, .open = luaopen_coroutine },
    { .name = LUA_DBLIBNAME, .open = luaopen_debug },
    { .name = LUA_IOLIBNAME, .open = luaopen_io },
    { .name = LUA_MATHLIBNAME, .open = luaopen_math },
    { .name = LUA_OSLIBNAME, .open = luaopen_os },
    { .name = LUA_STRLIBNAME, .open = luaopen_string },
    { .name = LUA_TABLIBNAME, .open = luaopen_table },
    { .name = LUA_UTF8LIBNAME, .open = luaopen_utf8 },
};

void luaL_openselectedlibs(lua_State *L, int load, int preload) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
    for (uint32_t i = 0; i < MX_CAPI_LIBS; i++) {
        const mx_capi_lib_t *lib = &mx_capi_libs[i];
        if ((load & (LUA_GLIBK << i)) != 0) {
            luaL_requiref(L, lib->name, lib->open, 1);
            lua_pop(L, 1);
        } else if ((preload & (LUA_GLIBK << i)) != 0) {
            lua_pushcfunction(L, lib->open);
            lua_setfield(L, -2, lib->name);
        }
    }
    lua_pop(L, 1);
}

void mx_capi_strip_libs(mx_t *vm) {
    mx_lua_t *lua = mx_lua_of(vm);
    mx_obj_table_t *registry = mx_obj_get_table(lua->registry);
    mx_obj_table_t *loaded = mx_obj_get_table(mx_table_get(registry, mx_obj_intern(vm, LUA_LOADED_TABLE)));
    for (uint32_t i = 0; i < MX_CAPI_LIBS; i++) {
        mx_table_set(vm, loaded, mx_obj_intern(vm, mx_capi_libs[i].name), mx_obj_of_nil());
    }
    lua->std = mx_obj_of_table(mx_table_new(vm));
    mx_table_set(vm, registry, mx_obj_of_int(LUA_RIDX_GLOBALS), lua->std);
    lua->type_metas[MX_LUA_TYPE_STRING] = mx_obj_of_nil();
    vm->kinds.ptr[MX_KIND_STRING].get_methods = mx_obj_of_nil();
}

int mx_capi_open_lib(lua_State *L, const char *name) {
    mx_std_push(L, mx_table_get(mx_obj_get_table(mx_lua_of(L->vm)->libs), mx_obj_intern(L->vm, name)));
    mx_capi_check(L);
    return 1;
}

int luaopen_base(lua_State *L) {
    lua_pushglobaltable(L);
    mx_capi_open_lib(L, LUA_GNAME);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (strcmp(lua_tostring(L, -2), "require") == 0) {
            lua_pop(L, 1);
        } else {
            lua_pushvalue(L, -2);
            lua_insert(L, -2);
            lua_settable(L, -5);
        }
    }
    lua_pop(L, 1);
    lua_pushvalue(L, -1);
    lua_setfield(L, -2, LUA_GNAME);
    return 1;
}

int luaopen_package(lua_State *L) {
    mx_capi_open_lib(L, LUA_GNAME);
    lua_getfield(L, -1, "require");
    lua_setglobal(L, "require");
    return mx_capi_open_lib(L, LUA_LOADLIBNAME);
}

int luaopen_coroutine(lua_State *L) {
    return mx_capi_open_lib(L, LUA_COLIBNAME);
}

int luaopen_debug(lua_State *L) {
    return mx_capi_open_lib(L, LUA_DBLIBNAME);
}

int luaopen_io(lua_State *L) {
    return mx_capi_open_lib(L, LUA_IOLIBNAME);
}

int luaopen_math(lua_State *L) {
    return mx_capi_open_lib(L, LUA_MATHLIBNAME);
}

int luaopen_os(lua_State *L) {
    return mx_capi_open_lib(L, LUA_OSLIBNAME);
}

int luaopen_string(lua_State *L) {
    mx_lua_t *lua = mx_lua_of(L->vm);
    lua->type_metas[MX_LUA_TYPE_STRING] = lua->string_meta;
    L->vm->kinds.ptr[MX_KIND_STRING].get_methods = lua->stringlib;
    return mx_capi_open_lib(L, LUA_STRLIBNAME);
}

int luaopen_table(lua_State *L) {
    return mx_capi_open_lib(L, LUA_TABLIBNAME);
}

int luaopen_utf8(lua_State *L) {
    return mx_capi_open_lib(L, LUA_UTF8LIBNAME);
}

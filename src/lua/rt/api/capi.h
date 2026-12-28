
#pragma once

#if !defined(MX_HEADER_LUA_RT_API_CAPI)
#define MX_HEADER_LUA_RT_API_CAPI

#include "std.h"

#define lua_State mx_std_state_t

#include "../../../../include/lauxlib.h"
#include "../../../../include/lualib.h"

#define MX_CAPI_LIBS 10

enum {
    MX_CAPI_JUMP_LEAVE = 1,
    MX_CAPI_JUMP_CONTINUE,
};

typedef struct mx_capi_turn_t mx_capi_turn_t;
typedef struct mx_capi_lib_t mx_capi_lib_t;
typedef struct mx_capi_read_t mx_capi_read_t;
typedef struct mx_capi_text_t mx_capi_text_t;
typedef struct mx_capi_fire_t mx_capi_fire_t;
typedef void mx_capi_body_t(lua_State *L, void *ud);

struct mx_capi_turn_t {
    mx_thread_t *th;
    mx_thread_status_t own;
    mx_thread_status_t other;
};

struct mx_capi_lib_t {
    const char *name;
    lua_CFunction open;
};

struct mx_capi_read_t {
    mx_str_t *text;
    lua_Reader reader;
    void *ud;
};

struct mx_capi_text_t {
    const char *ptr;
    size_t len;
};

struct mx_capi_fire_t {
    lua_Hook fn;
    lua_Debug *info;
};

extern const char mx_capi_caller_src[];
extern const mx_capi_lib_t mx_capi_libs[MX_CAPI_LIBS];

void mx_capi_throw(lua_State *L) __attribute__((noreturn));
mx_capi_turn_t mx_capi_begin(lua_State *L);
void mx_capi_end(lua_State *L, mx_capi_turn_t turn);
void mx_capi_gc_run(lua_State *L) __attribute__((noinline));
bool mx_capi_guard(lua_State *L, mx_capi_body_t *body, void *ud);
int32_t mx_capi_run(lua_State *L, mx_std_fn_t *fn);
int mx_capi_close_rest(lua_State *L, int nret);
int mx_capi_closed(lua_State *L, int status, lua_KContext ctx);
void mx_ffi_capi_call(mx_t *vm, size_t nargs, mx_obj_t *args);
void mx_capi_pushcfn(mx_std_state_t *ls, mx_std_fn_t *fn);
mx_obj_t mx_capi_take_error(lua_State *L);
void mx_capi_put(lua_State *L, int32_t npop, mx_obj_t got);
const char *mx_capi_top_str(lua_State *L);
const char *mx_capi_vformat(mx_str_t *out, const char *fmt, va_list ap);
mx_obj_t mx_capi_globals(lua_State *L);
int mx_capi_type_of(mx_t *vm, mx_obj_t v);
lua_CFunction mx_capi_fn_of_ffi(mx_ffi_t *ffi);
int mx_capi_base_pcall(lua_State *L);
int mx_capi_base_xpcall(lua_State *L);
bool mx_capi_can_yield(lua_State *L);
mx_obj_t mx_capi_caller(lua_State *L);
void mx_capi_call_nested(lua_State *L, int nargs, int nresults, mx_obj_t handler, lua_KContext ctx, lua_KFunction k, mx_link_tag_t tag);
int mx_capi_resume_error(lua_State *L, int narg, const char *msg);
void mx_capi_read(lua_State *L, void *ud);
const char *mx_capi_text_reader(lua_State *L, void *ud, size_t *size);
void mx_capi_fire(lua_State *L, void *ud);
void mx_capi_lua_hook(lua_State *L, lua_Debug *ar);
mx_frame_t mx_capi_frame(lua_State *L, const lua_Debug *ar);
void mx_capi_warn_none(void *ud, const char *msg, int tocont);
int mx_capi_panic(lua_State *L);
void mx_capi_strip_libs(mx_t *vm);
int mx_capi_open_lib(lua_State *L, const char *name);

static inline void mx_capi_check(lua_State *L) {
    if (L->vm->std_error.is_set) {
        mx_capi_throw(L);
    }
}

static inline void mx_capi_gc(lua_State *L) {
    if (L->vm->is_gc_pending) {
        mx_capi_gc_run(L);
    }
}

#endif

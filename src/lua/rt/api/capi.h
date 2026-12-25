
#pragma once

#if !defined(MX_HEADER_LUA_RT_API_CAPI)
#define MX_HEADER_LUA_RT_API_CAPI

#include "std.h"
#include "../../../../include/lauxlib.h"

void mx_capi_check(lua_State *L);
int32_t mx_capi_run(mx_std_state_t *ls, mx_std_fn_t *fn);
void mx_ffi_capi_call(mx_t *vm, size_t nargs, mx_obj_t *args);
void *mx_capi_alloc(void *ud, void *ptr, size_t osize, size_t nsize);
void mx_capi_pushcfn(mx_std_state_t *ls, mx_std_fn_t *fn);
const char *mx_capi_top_str(lua_State *L);
const char *mx_capi_vformat(mx_str_t *out, const char *fmt, va_list ap);

#endif

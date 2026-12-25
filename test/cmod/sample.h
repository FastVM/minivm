
#pragma once

#if !defined(MX_HEADER_TEST_CMOD_SAMPLE)
#define MX_HEADER_TEST_CMOD_SAMPLE

#include "lauxlib.h"

int mx_sample_add(lua_State *L);
int mx_sample_fail(lua_State *L);
int mx_sample_raise(lua_State *L);
int mx_sample_counter_step(lua_State *L);
int mx_sample_counter(lua_State *L);
int mx_sample_apply(lua_State *L);
int mx_sample_try(lua_State *L);
int mx_sample_sum(lua_State *L);
int mx_sample_keep(lua_State *L);
int mx_sample_fetch(lua_State *L);
int mx_sample_describe(lua_State *L);
int mx_sample_self(lua_State *L);
LUAMOD_API int luaopen_sample(lua_State *L);

#endif

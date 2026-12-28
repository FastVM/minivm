
#pragma once

#if !defined(MX_HEADER_TEST_CMOD_SAMPLE)
#define MX_HEADER_TEST_CMOD_SAMPLE

#include <stdbool.h>

#include "lauxlib.h"

typedef struct mx_sample_dump_t mx_sample_dump_t;

struct mx_sample_dump_t {
    luaL_Buffer buf;
    bool is_open: 1;
};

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
int mx_sample_repeat(lua_State *L);
int mx_sample_writer(lua_State *L, const void *data, size_t size, void *ud);
int mx_sample_dump(lua_State *L);
int mx_sample_load(lua_State *L);
int mx_sample_loadfile(lua_State *L);
int mx_sample_info(lua_State *L);
int mx_sample_arity(lua_State *L);
int mx_sample_where(lua_State *L);
int mx_sample_trace(lua_State *L);
int mx_sample_space(lua_State *L);
int mx_sample_box_get(lua_State *L);
int mx_sample_box(lua_State *L);
int mx_sample_stream_close(lua_State *L);
int mx_sample_stream(lua_State *L);
int mx_sample_position(lua_State *L);
void mx_sample_hook(lua_State *L, lua_Debug *ar);
int mx_sample_lines(lua_State *L);
int mx_sample_convert(lua_State *L);
int mx_sample_gc(lua_State *L);
int mx_sample_churn(lua_State *L);
int mx_sample_sum_k(lua_State *L, int status, lua_KContext ctx);
int mx_sample_summer_step(lua_State *L);
int mx_sample_summer(lua_State *L);
int mx_sample_map_k(lua_State *L, int status, lua_KContext ctx);
int mx_sample_map(lua_State *L);
int mx_sample_status(lua_State *L);
LUAMOD_API int luaopen_sample(lua_State *L);

#endif

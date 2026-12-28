
#pragma once

#if !defined(MX_HEADER_TEST_CMOD_TESTC)
#define MX_HEADER_TEST_CMOD_TESTC

#include <fcntl.h>
#include <setjmp.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>

#include "lauxlib.h"
#include "lualib.h"

#define MX_TESTC_WORD_MAX 300

typedef struct mx_testc_panic_t mx_testc_panic_t;

struct mx_testc_panic_t {
    jmp_buf jmp;
    const char *code;
    lua_State *L;
};

extern const char mx_testc_arith_ops[];
extern const char *const mx_testc_status_names[];
extern const luaL_Reg mx_testc_funcs[];

void mx_testc_skip(const char **pc);
int mx_testc_num(lua_State *L, lua_State *L1, const char **pc);
const char *mx_testc_word(lua_State *L, char *buf, const char **pc);
int mx_testc_index(lua_State *L, lua_State *L1, const char **pc);
void mx_testc_return(lua_State *L, lua_State *L1, int n);
int mx_testc_script(lua_State *L, lua_State *L1, const char *code);
lua_State *mx_testc_state(lua_State *L);
int mx_testc_run(lua_State *L);
int mx_testc_cfunc(lua_State *L);
int mx_testc_cfunc_k(lua_State *L, int status, lua_KContext ctx);
int mx_testc_make_cfunc(lua_State *L);
void mx_testc_hook(lua_State *L, lua_Debug *ar);
void mx_testc_set_hook(lua_State *L, int mask, int count, const char *code);
int mx_testc_sethook(lua_State *L);
int mx_testc_resume(lua_State *L);
int mx_testc_nonblock(lua_State *L);
int mx_testc_panic(lua_State *L);
int mx_testc_checkpanic(lua_State *L);
int mx_testc_newstate(lua_State *L);
int mx_testc_loadlib(lua_State *L);
int mx_testc_closestate(lua_State *L);
int mx_testc_doremote(lua_State *L);
int mx_testc_newstack(lua_State *L);
int mx_testc_ref_table(lua_State *L);
int mx_testc_ref(lua_State *L);
int mx_testc_getref(lua_State *L);
int mx_testc_unref(lua_State *L);
int mx_testc_upvalue(lua_State *L);
int mx_testc_newuserdata(lua_State *L);
int mx_testc_pushuserdata(lua_State *L);
int mx_testc_udataval(lua_State *L);
int mx_testc_s2d(lua_State *L);
int mx_testc_d2s(lua_State *L);
int mx_testc_num2int(lua_State *L);
int mx_testc_makeseed(lua_State *L);
int mx_testc_extern_const(lua_State *L);
int mx_testc_extern(lua_State *L);
int mx_testc_totalmem(lua_State *L);
int mx_testc_nothing(lua_State *L);

__attribute__((visibility("default"))) int luaopen_testc(lua_State *L);

#endif

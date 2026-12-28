
#pragma once

#if !defined(MX_HEADER_TEST_EMBED)
#define MX_HEADER_TEST_EMBED

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lauxlib.h"
#include "lualib.h"

#define MX_EMBED_CHECK(cond) mx_embed_check((cond), #cond, __LINE__)

void mx_embed_check(int is_true, const char *what, int line);
int mx_embed_twice(lua_State *L);
int mx_embed_protected(lua_State *L);
void mx_embed_warn(void *ud, const char *msg, int tocont);
void mx_embed_values(void);
void mx_embed_errors(void);
void mx_embed_coroutines(void);
void mx_embed_libs(void);
void mx_embed_closing(void);
void mx_embed_garbage(void);

#endif

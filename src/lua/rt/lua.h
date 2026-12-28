
#pragma once

#if !defined(MX_HEADER_LUA_RT_LUA)
#define MX_HEADER_LUA_RT_LUA

#include "pattern.h"
#include "../../value/kind.h"
#include "../../vm/vm.h"

typedef uint8_t mx_lua_meta_key_t;
enum {
    MX_LUA_META_KEY_INDEX,
    MX_LUA_META_KEY_NEWINDEX,
    MX_LUA_META_KEY_EQ,
    MX_LUA_META_KEY_LT,
    MX_LUA_META_KEY_LE,
    MX_LUA_META_KEY_CALL,
    MX_LUA_META_KEY_LEN,
    MX_LUA_META_KEY_TOSTRING,
    MX_LUA_META_KEY_NAME,
    MX_LUA_META_KEY_METATABLE,
    MX_LUA_META_KEY_PAIRS,
    MX_LUA_META_KEY_CLOSE,
    MX_LUA_META_KEY_MODE,
    MX_LUA_META_KEY_GC,
    MX_LUA_META_KEY_ARITH_BASE,
    MX_LUA_META_KEY_UNM = MX_LUA_META_KEY_ARITH_BASE + 13,
    MX_LUA_META_KEY_BNOT = MX_LUA_META_KEY_ARITH_BASE + 14,
    MX_LUA_META_KEY_COUNT = MX_LUA_META_KEY_ARITH_BASE + 15,
};

typedef int32_t mx_lua_type_t;
enum {
    MX_LUA_TYPE_NONE = -1,
    MX_LUA_TYPE_NIL,
    MX_LUA_TYPE_BOOLEAN,
    MX_LUA_TYPE_INTEGER,
    MX_LUA_TYPE_FLOAT,
    MX_LUA_TYPE_STRING,
    MX_LUA_TYPE_TABLE,
    MX_LUA_TYPE_FUNCTION,
    MX_LUA_TYPE_USERDATA,
    MX_LUA_TYPE_THREAD,
    MX_LUA_TYPE_COUNT,
};

typedef uint8_t mx_lua_coro_state_t;
enum {
    MX_LUA_CORO_STATE_SUSPENDED,
    MX_LUA_CORO_STATE_NORMAL,
    MX_LUA_CORO_STATE_RUNNING,
    MX_LUA_CORO_STATE_DEAD,
    MX_LUA_CORO_STATE_COUNT,
};

extern const char *const mx_lua_coro_state_names[MX_LUA_CORO_STATE_COUNT];

typedef uint8_t mx_lua_hook_event_t;
enum {
    MX_LUA_HOOK_EVENT_CALL,
    MX_LUA_HOOK_EVENT_RETURN,
    MX_LUA_HOOK_EVENT_LINE,
    MX_LUA_HOOK_EVENT_COUNT,
    MX_LUA_HOOK_EVENT_TAIL,
    MX_LUA_HOOK_EVENTS,
};

extern const char *const mx_lua_hook_event_names[MX_LUA_HOOK_EVENTS];

#define MX_LUA_HOOK_CALL 1
#define MX_LUA_HOOK_RETURN 2
#define MX_LUA_HOOK_LINE 4
#define MX_LUA_HOOK_COUNT 8
#define MX_LUA_CASE_CAP 256
#define MX_LUA_UNPACK_FMT 64
#define MX_LUA_UNPACK_INTS 32

typedef struct mx_rand_t mx_rand_t;
typedef struct mx_lua_warn_t mx_lua_warn_t;
typedef struct mx_lua_unpack_opt_t mx_lua_unpack_opt_t;
typedef struct mx_lua_unpack_t mx_lua_unpack_t;
typedef void mx_lua_warnf_t(void *ud, const char *msg, int32_t is_partial);
typedef void *mx_lua_allocf_t(void *ud, void *ptr, size_t osize, size_t nsize);
typedef void mx_lua_hookf_t(mx_std_state_t *ls, void *info);

struct mx_lua_unpack_opt_t {
    uint8_t size;
    bool is_signed: 1;
    bool is_little: 1;
};

struct mx_lua_unpack_t {
    char fmt[MX_LUA_UNPACK_FMT];
    mx_lua_unpack_opt_t opts[MX_LUA_UNPACK_INTS];
    uint32_t len;
    uint32_t n;
    uint32_t total;
    bool is_words: 1;
    bool is_set: 1;
};

struct mx_lua_warn_t {
    mx_lua_warnf_t *fn;
    void *ud;
    bool is_on: 1;
    bool is_cont: 1;
};

struct mx_rand_t {
    uint64_t s[4];
};

typedef uint8_t mx_lua_transfer_t;
enum {
    MX_LUA_TRANSFER_NONE,
    MX_LUA_TRANSFER_PARAMS,
    MX_LUA_TRANSFER_ARGS,
    MX_LUA_TRANSFER_TERM,
    MX_LUA_TRANSFER_VALS,
};

struct mx_lua_hook_t {
    uint64_t last_at;
    int64_t last_line;
    int64_t count;
    int64_t counter;
    uint32_t last_frame;
    uint32_t mask;
    uint32_t fired_at;
    uint32_t called_at;
    uint32_t rets_at;
    mx_lua_transfer_t transfer;
    mx_lua_hookf_t *cfn;
    bool is_in_hook: 1;
    bool is_tail: 1;
    bool is_resumed: 1;
};

struct mx_lua_t {
    mx_t *vm;
    mx_obj_t std;
    mx_obj_t registry;
    mx_obj_t stringlib;
    mx_obj_t string_meta;
    mx_obj_t meta_keys[MX_LUA_META_KEY_COUNT];
    mx_obj_t type_names[MX_LUA_TYPE_COUNT];
    mx_obj_t type_metas[MX_LUA_TYPE_COUNT];
    mx_obj_t integer_name;
    mx_obj_t float_name;
    mx_obj_t coro_state_names[MX_LUA_CORO_STATE_COUNT];
    mx_obj_t file_meta;
    mx_obj_t io_in_key;
    mx_obj_t io_out_key;
    mx_obj_t light_cfns;
    mx_obj_t libs;
    mx_obj_t sorter;
    mx_obj_t sort_less;
    mx_obj_t caller;
    mx_std_fn_t *panic;
    mx_lua_allocf_t *allocf;
    void *alloc_ud;
    mx_obj_t hooks;
    mx_thread_t *gc_thread;
    uint32_t gc_at;
    jmp_buf *jmp;
    mx_lua_warn_t warn;
    mx_pattern_cache_t patterns;
    mx_lua_unpack_t unpack;
    mx_rand_t rand;
    uint8_t upper[MX_LUA_CASE_CAP];
    uint8_t lower[MX_LUA_CASE_CAP];
    bool is_ext: 1;
    bool is_hosted: 1;
};

static inline mx_lua_t *mx_lua_of(mx_t *vm) {
    return vm->lua_state;
}

mx_lua_t *mx_lua_open(mx_t *vm, bool is_noenv);
void mx_lua_close(mx_t *vm);
void mx_lua_case_refresh(mx_lua_t *lua);
void mx_lua_set_arg(mx_t *vm, int32_t argc, char **argv, int32_t script);
void mx_lua_drop_global(mx_t *vm, mx_obj_table_t *g, mx_obj_table_t *base, const char *name);
void mx_lua_drop_extensions(mx_t *vm);
void mx_lua_warning(mx_t *vm, const char *msg, bool is_partial);

#endif

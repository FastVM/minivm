
#pragma once

#if !defined(MX_HEADER_CLI_MAIN)
#define MX_HEADER_CLI_MAIN

#include "../vm/gc.h"
#include "../vm/vm.h"

#define MX_MAIN_BANNER "MiniVM " MX_VERSION " for Lua 5.5.1"
#define MX_MAIN_CHUNK_COMMAND "=(command line)"

#if defined(NDEBUG)
#define MX_MAIN_IS_CHECKED (MX_GC_STAT != 0 || MX_GC_VERIFY != 0)
#else
#define MX_MAIN_IS_CHECKED true
#endif

typedef uint8_t mx_main_exit_t;
enum {
    MX_MAIN_EXIT_OK,
    MX_MAIN_EXIT_ERROR,
};

typedef uint8_t mx_main_step_kind_t;
enum {
    MX_MAIN_STEP_EXEC,
    MX_MAIN_STEP_REQUIRE,
    MX_MAIN_STEP_WARN,
};

typedef uint8_t mx_main_bad_t;
enum {
    MX_MAIN_BAD_OPTION,
    MX_MAIN_BAD_MISSING_ARG,
    MX_MAIN_BAD_NUMBER,
};

typedef struct mx_main_step_t mx_main_step_t;
typedef struct mx_main_cmd_t mx_main_cmd_t;
typedef struct mx_main_count_t mx_main_count_t;

struct mx_main_count_t {
    uint32_t value;
    bool is_count: 1;
};

struct mx_main_step_t {
    const char *text;
    mx_main_step_kind_t kind;
};

struct mx_main_cmd_t {
    mx_main_step_t *steps;
    uint32_t nsteps;
    int32_t script;
    const char *bad;
    mx_vm_opts_t vm_opts;
    mx_main_bad_t bad_kind;
    bool is_stdin_script: 1;
    bool is_ext: 1;
    bool is_noenv: 1;
    bool is_interactive: 1;
    bool is_version: 1;
    bool has_exec: 1;
};

void mx_main_usage(const char *prog, const mx_main_cmd_t *cmd);
mx_main_count_t mx_main_count_of(const char *text);
mx_main_cmd_t mx_main_parse(int32_t argc, char **argv);
void mx_main_report(mx_t *vm, const char *prog, mx_obj_t err);
mx_obj_t mx_main_halt(mx_t *vm);
void mx_main_signal(int sig);
mx_obj_t mx_main_msgh_meta(mx_t *vm, mx_obj_t v);
void mx_main_msgh_trace(mx_t *vm, mx_str_t *out, mx_obj_t *args);
void mx_main_msgh(mx_t *vm, size_t nargs, mx_obj_t *args);
mx_obj_t mx_main_call(mx_t *vm, mx_obj_t fn, uint32_t nargs, mx_obj_t *args);
mx_obj_t mx_main_call_script(mx_t *vm, mx_obj_t fn);
mx_main_exit_t mx_main_run_source(mx_t *vm, const char *prog, const char *src, uint32_t len, const char *chunkname, bool is_script);
mx_main_exit_t mx_main_run_file(mx_t *vm, const char *prog, const char *fname, bool is_script);
mx_main_exit_t mx_main_require(mx_t *vm, const char *prog, const char *spec);
mx_main_exit_t mx_main_run_init(mx_t *vm, const char *prog);
mx_main_exit_t mx_main_run_steps(mx_t *vm, const char *prog, const mx_main_cmd_t *cmd);
mx_main_exit_t mx_main_run_all(mx_t *vm, const char *prog, const mx_main_cmd_t *cmd, char **argv, bool is_interactive, bool is_version);

#endif

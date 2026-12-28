
#pragma once

#if !defined(MX_HEADER_CLI_REPL)
#define MX_HEADER_CLI_REPL

#include "main.h"
#include "../lua/front/chunk.h"
#include "../vm/vm.h"

#define MX_REPL_PROMPT "> "
#define MX_REPL_CONT_PROMPT ">> "
#define MX_REPL_INCOMPLETE_MARK "<eof>"
#define MX_REPL_CHUNK "=stdin"
#define MX_REPL_READLINE_ENV "LUA_READLINELIB"
#define MX_REPL_READLINE_LIB "libreadline.so"

typedef char *mx_repl_readline_t(const char *prompt);
typedef void mx_repl_history_t(const char *line);

typedef struct mx_repl_t mx_repl_t;

struct mx_repl_t {
    mx_t *vm;
    mx_repl_readline_t *readline;
    mx_repl_history_t *add_history;
};

mx_repl_t mx_repl_open(mx_t *vm, bool is_noenv);
mx_str_t *mx_repl_prompt(mx_t *vm, const char *name, const char *def);
mx_str_t *mx_repl_read_line(mx_repl_t *repl, bool is_first);
bool mx_repl_is_incomplete(mx_error_t *err);
void mx_repl_print_results(mx_t *vm);
void mx_repl_check_local(const char *line);
mx_chunk_compiled_t mx_repl_load_lines(mx_repl_t *repl, mx_str_t *buf);
mx_chunk_compiled_t mx_repl_load(mx_repl_t *repl, mx_str_t *buf);
mx_main_exit_t mx_repl_run(mx_t *vm, bool is_noenv);

#endif

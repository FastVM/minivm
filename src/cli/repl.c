
#include "repl.h"
#include "main.h"
#include "../lua/front/chunk.h"
#include "../lua/rt/api/std.h"
#include "../lua/rt/lua.h"
#include "../lua/rt/meta.h"
#include "../run/run.h"
#include "../value/error.h"
#include "../value/obj.h"
#include "../value/string.h"
#include "../value/table.h"

mx_repl_t mx_repl_open(mx_t *vm, bool is_noenv) {
    mx_repl_t repl = (mx_repl_t) { .vm = vm };
#if MX_CMOD_SUPPORTED
    const char *name;
    if (is_noenv) {
        name = NULL;
    } else {
        name = getenv(MX_REPL_READLINE_ENV);
    }
    void *lib;
    if (name != NULL) {
        lib = dlopen(name, RTLD_NOW | RTLD_LOCAL);
    } else {
        lib = dlopen(MX_REPL_READLINE_LIB, RTLD_NOW | RTLD_LOCAL);
    }
    if (lib != NULL) {
        const char **app = dlsym(lib, "rl_readline_name");
        if (app != NULL) {
            *app = "lua";
        }
        repl.readline = (mx_repl_readline_t *)dlsym(lib, "readline");
        repl.add_history = (mx_repl_history_t *)dlsym(lib, "add_history");
    }
    if (name != NULL && repl.readline == NULL) {
        mx_lua_warning(vm, "unable to load readline library '", true);
        mx_lua_warning(vm, name, true);
        mx_lua_warning(vm, "'", false);
    }
#endif
    return repl;
}

mx_str_t *mx_repl_prompt(mx_t *vm, const char *name, const char *def) {
    mx_obj_t value = mx_table_get(mx_obj_get_table(mx_lua_of(vm)->std), mx_obj_intern(vm, name));
    mx_str_t *out = mx_str_new();
    if (mx_obj_is_nil(value)) {
        mx_str_append(out, def, (uint32_t)strlen(def));
    } else {
        mx_obj_t shown = mx_main_msgh_meta(vm, value);
        if (mx_obj_is_string(shown)) {
            value = shown;
        }
        mx_std_tostr_into(vm, out, value);
    }
    return out;
}

mx_str_t *mx_repl_read_line(mx_repl_t *repl, bool is_first) {
    mx_str_t *prompt;
    if (is_first) {
        prompt = mx_repl_prompt(repl->vm, "_PROMPT", MX_REPL_PROMPT);
    } else {
        prompt = mx_repl_prompt(repl->vm, "_PROMPT2", MX_REPL_CONT_PROMPT);
    }
    mx_str_t *line = NULL;
    if (repl->readline != NULL) {
        char *text = repl->readline(prompt->buf);
        if (text != NULL) {
            line = mx_str_new();
            mx_str_append(line, text, (uint32_t)strlen(text));
            free(text);
        }
    } else {
        fwrite(prompt->buf, 1, prompt->len, stdout);
        fflush(stdout);
        int c = fgetc(stdin);
        if (c != EOF) {
            line = mx_str_new();
        }
        while (c != EOF && c != '\n') {
            mx_str_append_byte(line, (char)c);
            c = fgetc(stdin);
        }
    }
    mx_str_free(prompt);
    return line;
}

bool mx_repl_is_incomplete(mx_error_t *err) {
    mx_obj_t payload = mx_error_payload(mx_obj_of_error(err));
    if (!mx_obj_is_string(payload)) {
        return false;
    } else {
        mx_str_t *msg = mx_obj_get_string(payload);
        size_t mark = strlen(MX_REPL_INCOMPLETE_MARK);
        return msg->len >= mark && memcmp(msg->buf + msg->len - mark, MX_REPL_INCOMPLETE_MARK, mark) == 0;
    }
}

void mx_repl_print_results(mx_t *vm) {
    uint32_t n = vm->rets.len;
    if (n != 0) {
        mx_obj_t *args = mx_mem_alloc(sizeof(mx_obj_t) * n);
        memcpy(args, vm->rets.vals, sizeof(mx_obj_t) * n);
        mx_obj_t print = mx_table_get(mx_obj_get_table(mx_lua_of(vm)->std), mx_obj_intern(vm, "print"));
        mx_obj_t got = mx_call(vm, print, n, args);
        mx_mem_free(args);
        if (mx_obj_is_error(got)) {
            mx_str_t *msg = mx_str_new();
            mx_std_tostr_into(vm, msg, mx_error_payload(got));
            fprintf(stderr, "error calling 'print' (%s)\n", msg->buf);
            mx_str_free(msg);
        }
    }
}

void mx_repl_check_local(const char *line) {
    const char *at = line + strspn(line, " \t");
    size_t word = strlen("local");
    if (strncmp(at, "local", word) == 0 && (at[word] == ' ' || at[word] == '\t' || at[word] == '\0')) {
        fprintf(stderr, "warning: locals do not survive across lines in interactive mode\n");
        fflush(stderr);
    }
}

mx_chunk_compiled_t mx_repl_load_lines(mx_repl_t *repl, mx_str_t *buf) {
    mx_repl_check_local(buf->buf);
    mx_chunk_compiled_t got = mx_chunk_compile(repl->vm, buf->buf, buf->len, MX_REPL_CHUNK);
    while (got.error != NULL && mx_repl_is_incomplete(got.error)) {
        mx_str_t *more = mx_repl_read_line(repl, false);
        if (more == NULL) {
            return got;
        }
        mx_str_append_byte(buf, '\n');
        mx_str_append(buf, more->buf, more->len);
        mx_str_free(more);
        got = mx_chunk_compile(repl->vm, buf->buf, buf->len, MX_REPL_CHUNK);
    }
    return got;
}

mx_chunk_compiled_t mx_repl_load(mx_repl_t *repl, mx_str_t *buf) {
    mx_str_t *exp = mx_str_new();
    mx_str_format(exp, "return %s;", buf->buf);
    mx_chunk_compiled_t got = mx_chunk_compile(repl->vm, exp->buf, exp->len, MX_REPL_CHUNK);
    mx_str_free(exp);
    if (got.error != NULL) {
        got = mx_repl_load_lines(repl, buf);
    }
    if (buf->len != 0 && repl->add_history != NULL) {
        repl->add_history(buf->buf);
    }
    return got;
}

mx_main_exit_t mx_repl_run(mx_t *vm, bool is_noenv) {
    mx_repl_t repl = mx_repl_open(vm, is_noenv);
    mx_str_t *buf = mx_repl_read_line(&repl, true);
    while (buf != NULL) {
        mx_chunk_compiled_t got = mx_repl_load(&repl, buf);
        mx_obj_t res;
        if (got.error != NULL) {
            res = mx_obj_of_error(got.error);
        } else {
            vm->rets.len = 0;
            res = mx_main_call(vm, mx_std_load_closure(vm, got.entry, mx_lua_of(vm)->std), 0, NULL);
        }
        if (mx_obj_is_error(res)) {
            mx_main_report(vm, NULL, res);
        } else {
            mx_repl_print_results(vm);
        }
        mx_str_free(buf);
        buf = mx_repl_read_line(&repl, true);
    }
    printf("\n");
    fflush(stdout);
    return MX_MAIN_EXIT_OK;
}

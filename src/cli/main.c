
#include "main.h"
#include "repl.h"
#include "../lua/front/chunk.h"
#include "../lua/rt/api/std.h"
#include "../lua/rt/lua.h"
#include "../lua/rt/meta.h"
#include "../lua/rt/trace.h"
#include "../run/run.h"
#include "../value/error.h"
#include "../value/obj.h"
#include "../value/string.h"
#include "../value/table.h"
#include "../vm/vm.h"

void mx_main_usage(const char *prog, const mx_main_cmd_t *cmd) {
    switch (cmd->bad_kind) {
        case MX_MAIN_BAD_MISSING_ARG: {
            fprintf(stderr, "%s: '%s' needs argument\n", prog, cmd->bad);
            break;
        }
        case MX_MAIN_BAD_NUMBER: {
            fprintf(stderr, "%s: '%s' needs a number\n", prog, cmd->bad);
            break;
        }
        default: {
            fprintf(stderr, "%s: unrecognized option '%s'\n", prog, cmd->bad);
            break;
        }
    }
    fprintf(
        stderr,
        "usage: %s [options] [script [args]]\n"
        "options:\n"
        "  -e chunk   run the Lua text 'chunk'\n"
        "  -l mod     require 'mod' and store it in the global 'mod'\n"
        "  -l g=mod   require 'mod' and store it in the global 'g'\n"
        "  -i         read and run lines interactively after everything else\n"
        "  -v         print the version banner\n"
        "  -E         ignore environment variables\n"
        "  -W         turn warnings on\n"
        "  --ext      keep the MiniVM extensions (callcc, vm, ...)\n"
        "  --no-jit   run without the JIT\n"
        "  --jit-threshold n  compile a version after n entries (default %u)\n"
        "  --         treat the next argument as the script\n"
        "  -          run standard input as the script\n",
        prog,
        (uint32_t)MX_JIT_THRESHOLD_DEFAULT
    );
}

mx_main_count_t mx_main_count_of(const char *text) {
    uint64_t value = 0;
    size_t at = 0;
    while (text[at] >= '0' && text[at] <= '9' && value <= UINT32_MAX) {
        value = value * 10 + (uint64_t)(text[at] - '0');
        at += 1;
    }
    return (mx_main_count_t) { .value = (uint32_t)value, .is_count = at > 0 && text[at] == '\0' && value <= UINT32_MAX };
}

mx_main_cmd_t mx_main_parse(int32_t argc, char **argv) {
    mx_main_cmd_t cmd = (mx_main_cmd_t) {
        .steps = mx_mem_alloc(sizeof(mx_main_step_t) * (size_t)argc),
        .vm_opts = (mx_vm_opts_t) { .jit_threshold = MX_JIT_THRESHOLD_DEFAULT },
    };
    int32_t at = 1;
    while (at < argc) {
        const char *arg = argv[at];
        if (arg[0] != '-') {
            cmd.script = at;
            break;
        } else if (strcmp(arg, "-") == 0) {
            cmd.script = at;
            cmd.is_stdin_script = true;
            break;
        } else if (strcmp(arg, "--") == 0) {
            if (at + 1 < argc) {
                cmd.script = at + 1;
            }
            break;
        } else if (strcmp(arg, "--ext") == 0) {
            cmd.is_ext = true;
        } else if (strcmp(arg, "--no-jit") == 0) {
            cmd.vm_opts.is_jit_off = true;
        } else if (strcmp(arg, "--jit-threshold") == 0 && at + 1 >= argc) {
            cmd.bad = arg;
            cmd.bad_kind = MX_MAIN_BAD_MISSING_ARG;
            break;
        } else if (strcmp(arg, "--jit-threshold") == 0) {
            at += 1;
            mx_main_count_t got = mx_main_count_of(argv[at]);
            if (got.is_count) {
                cmd.vm_opts.jit_threshold = got.value;
            } else {
                cmd.bad = arg;
                cmd.bad_kind = MX_MAIN_BAD_NUMBER;
                break;
            }
        } else if (strcmp(arg, "-i") == 0) {
            cmd.is_interactive = true;
            cmd.is_version = true;
        } else if (strcmp(arg, "-v") == 0) {
            cmd.is_version = true;
        } else if (strcmp(arg, "-E") == 0) {
            cmd.is_noenv = true;
        } else if (strcmp(arg, "-W") == 0) {
            cmd.steps[cmd.nsteps] = (mx_main_step_t) { .kind = MX_MAIN_STEP_WARN };
            cmd.nsteps += 1;
        } else if ((arg[1] == 'e' || arg[1] == 'l') && arg[2] == '\0' && (at + 1 >= argc || argv[at + 1][0] == '-')) {
            cmd.bad = arg;
            cmd.bad_kind = MX_MAIN_BAD_MISSING_ARG;
            break;
        } else if (arg[1] == 'e' || arg[1] == 'l') {
            const char *text;
            if (arg[2] == '\0') {
                at += 1;
                text = argv[at];
            } else {
                text = arg + 2;
            }
            mx_main_step_kind_t kind;
            if (arg[1] == 'e') {
                kind = MX_MAIN_STEP_EXEC;
                cmd.has_exec = true;
            } else {
                kind = MX_MAIN_STEP_REQUIRE;
            }
            cmd.steps[cmd.nsteps] = (mx_main_step_t) { .text = text, .kind = kind };
            cmd.nsteps += 1;
        } else {
            cmd.bad = arg;
            break;
        }
        at += 1;
    }
    return cmd;
}

void mx_main_report(mx_t *vm, const char *prog, mx_obj_t err) {
    mx_obj_t payload = mx_error_payload(err);
    if (prog != NULL) {
        fprintf(stderr, "%s: ", prog);
    }
    if (mx_obj_is_string(payload)) {
        mx_str_t *msg = mx_obj_get_string(payload);
        fprintf(stderr, "%.*s\n", (int)msg->len, msg->buf);
    } else {
        fprintf(stderr, "(error object is a %s value)\n", mx_meta_typename(vm, payload));
    }
    fflush(stderr);
}

mx_t *mx_main_running;

mx_obj_t mx_main_halt(mx_t *vm) {
    mx_str_t *msg = mx_str_new_gc(vm);
    mx_frame_t caller = mx_frame_at_level(vm->thread, 1);
    if (caller.is_valid && caller.is_lua) {
        mx_trace_short_src(&caller, msg);
        mx_str_format(msg, ":%d: ", (int32_t)mx_frame_line(&caller));
    }
    mx_str_format(msg, "interrupted!");
    return mx_error_value(vm, mx_obj_of_string(msg));
}

void mx_main_signal(int sig) {
    signal(sig, SIG_DFL);
    mx_main_running->hooks.halt = mx_main_halt;
    mx_main_running->interrupt = 1;
}

mx_obj_t mx_main_msgh_meta(mx_t *vm, mx_obj_t v) {
    mx_obj_t meta = mx_meta_handler_of(vm, v, mx_lua_of(vm)->meta_keys[MX_LUA_META_KEY_TOSTRING]);
    if (!mx_obj_is_nil(meta)) {
        return mx_call(vm, meta, 1, &v);
    } else {
        return mx_obj_of_nil();
    }
}

void mx_main_msgh_trace(mx_t *vm, mx_str_t *out, mx_obj_t *args) {
    mx_str_format(out, "\n");
    mx_trace_append(vm, out, vm->thread, 1);
    args[0] = mx_std_str_of(vm, out->buf, out->len);
    vm->rets.len = 1;
    mx_str_free(out);
}

void mx_main_msgh(mx_t *vm, size_t nargs, mx_obj_t *args) {
    mx_obj_t v;
    if (nargs > 0) {
        v = args[0];
    } else {
        v = mx_obj_of_nil();
    }
    mx_str_t *out = mx_str_new();
    if (mx_obj_is_string(v) || mx_obj_is_number(v)) {
        mx_meta_render(vm, out, v);
        mx_main_msgh_trace(vm, out, args);
    } else {
        mx_obj_t got = mx_main_msgh_meta(vm, v);
        if (mx_obj_is_string(got)) {
            mx_str_free(out);
            args[0] = got;
            vm->rets.len = 1;
        } else {
            mx_str_format(out, "(error object is a %s value)", mx_meta_typename(vm, v));
            mx_main_msgh_trace(vm, out, args);
        }
    }
}

mx_obj_t mx_main_call(mx_t *vm, mx_obj_t fn, uint32_t nargs, mx_obj_t *args) {
    mx_vm_hold(vm, fn);
    mx_main_running = vm;
    signal(SIGINT, mx_main_signal);
    mx_obj_t got = mx_pcall(vm, fn, nargs, args, mx_obj_of_ffi(mx_main_msgh));
    signal(SIGINT, SIG_DFL);
    mx_vm_release(vm);
    return got;
}

mx_obj_t mx_main_call_script(mx_t *vm, mx_obj_t fn) {
    mx_obj_t arg = mx_table_get(mx_obj_get_table(mx_lua_of(vm)->std), mx_obj_intern(vm, "arg"));
    if (!mx_obj_is_table(arg)) {
        return mx_error_value(vm, mx_obj_new_string(vm, "'arg' is not a table"));
    } else {
        mx_obj_table_t *t = mx_obj_get_table(arg);
        uint32_t n = (uint32_t)t->len;
        mx_obj_t *args = mx_mem_alloc(sizeof(mx_obj_t) * ((size_t)n + 1));
        for (uint32_t i = 0; i < n; i++) {
            args[i] = mx_table_get(t, mx_obj_of_int((int64_t)i + 1));
        }
        mx_obj_t got = mx_main_call(vm, fn, n, args);
        mx_mem_free(args);
        return got;
    }
}

mx_main_exit_t mx_main_run_source(mx_t *vm, const char *prog, const char *src, uint32_t len, const char *chunkname, bool is_script) {
    mx_chunk_compiled_t got = mx_std_load_any(vm, src, len, chunkname);
    mx_obj_t result;
    if (got.error != NULL) {
        result = mx_obj_of_error(got.error);
    } else if (is_script) {
        result = mx_main_call_script(vm, mx_std_load_closure(vm, got.entry, mx_lua_of(vm)->std));
    } else {
        result = mx_main_call(vm, mx_std_load_closure(vm, got.entry, mx_lua_of(vm)->std), 0, NULL);
    }
    if (mx_obj_is_error(result)) {
        mx_main_report(vm, prog, result);
        return MX_MAIN_EXIT_ERROR;
    } else {
        return MX_MAIN_EXIT_OK;
    }
}

mx_main_exit_t mx_main_run_file(mx_t *vm, const char *prog, const char *fname, bool is_script) {
    mx_std_text_t text;
    mx_str_t *name = mx_str_new();
    errno = 0;
    if (fname == NULL) {
        text = mx_std_read_stream(stdin);
        mx_str_format(name, "=stdin");
    } else {
        text = mx_std_read_file(fname);
        mx_str_format(name, "@%s", fname);
    }
    if (text.ptr == NULL) {
        if (fname == NULL) {
            fprintf(stderr, "%s: cannot read stdin\n", prog);
        } else {
            fprintf(stderr, "%s: cannot open %s: %s\n", prog, fname, strerror(errno));
        }
        mx_str_free(name);
        return MX_MAIN_EXIT_ERROR;
    } else {
        mx_std_text_t body = mx_std_text_body(text);
        mx_main_exit_t status = mx_main_run_source(vm, prog, body.ptr, (uint32_t)body.len, name->buf, is_script);
        mx_mem_free(text.ptr);
        mx_str_free(name);
        return status;
    }
}

mx_main_exit_t mx_main_require(mx_t *vm, const char *prog, const char *spec) {
    const char *eq = strchr(spec, '=');
    const char *module;
    uint32_t global_len;
    if (eq != NULL) {
        module = eq + 1;
        global_len = (uint32_t)(eq - spec);
    } else {
        module = spec;
        global_len = (uint32_t)strcspn(spec, "-");
    }
    mx_obj_table_t *g = mx_obj_get_table(mx_lua_of(vm)->std);
    mx_obj_t got = mx_main_call(vm, mx_table_get(g, mx_obj_intern_strn(vm, "require", 7)), 1, (mx_obj_t[1]) { mx_obj_new_string(vm, module) });
    if (mx_obj_is_error(got)) {
        mx_main_report(vm, prog, got);
        return MX_MAIN_EXIT_ERROR;
    } else {
        mx_table_set(vm, g, mx_obj_intern_strn(vm, spec, global_len), got);
        return MX_MAIN_EXIT_OK;
    }
}

mx_main_exit_t mx_main_run_init(mx_t *vm, const char *prog) {
    const char *versioned = getenv("LUA_INIT_5_5");
    const char *chunkname;
    const char *init;
    if (versioned != NULL) {
        chunkname = "=LUA_INIT_5_5";
        init = versioned;
    } else {
        chunkname = "=LUA_INIT";
        init = getenv("LUA_INIT");
    }
    if (init == NULL) {
        return MX_MAIN_EXIT_OK;
    } else if (init[0] == '@') {
        return mx_main_run_file(vm, prog, init + 1, false);
    } else {
        return mx_main_run_source(vm, prog, init, (uint32_t)strlen(init), chunkname, false);
    }
}

mx_main_exit_t mx_main_run_steps(mx_t *vm, const char *prog, const mx_main_cmd_t *cmd) {
    mx_main_exit_t status = MX_MAIN_EXIT_OK;
    for (uint32_t i = 0; i < cmd->nsteps && status == MX_MAIN_EXIT_OK; i++) {
        const mx_main_step_t *step = &cmd->steps[i];
        switch (step->kind) {
            case MX_MAIN_STEP_EXEC: {
                status = mx_main_run_source(vm, prog, step->text, (uint32_t)strlen(step->text), MX_MAIN_CHUNK_COMMAND, false);
                break;
            }
            case MX_MAIN_STEP_REQUIRE: {
                status = mx_main_require(vm, prog, step->text);
                break;
            }
            default: {
                mx_lua_warning(vm, "@on", false);
                break;
            }
        }
    }
    return status;
}

mx_main_exit_t mx_main_run_all(mx_t *vm, const char *prog, const mx_main_cmd_t *cmd, char **argv, bool is_interactive, bool is_version) {
    if (!cmd->is_noenv && mx_main_run_init(vm, prog) != MX_MAIN_EXIT_OK) {
        return MX_MAIN_EXIT_ERROR;
    } else if (mx_main_run_steps(vm, prog, cmd) != MX_MAIN_EXIT_OK) {
        return MX_MAIN_EXIT_ERROR;
    } else if (cmd->script != 0 && cmd->is_stdin_script && mx_main_run_file(vm, prog, NULL, true) != MX_MAIN_EXIT_OK) {
        return MX_MAIN_EXIT_ERROR;
    } else if (cmd->script != 0 && !cmd->is_stdin_script && mx_main_run_file(vm, prog, argv[cmd->script], true) != MX_MAIN_EXIT_OK) {
        return MX_MAIN_EXIT_ERROR;
    } else if (is_interactive) {
        return mx_repl_run(vm, cmd->is_noenv);
    } else if (cmd->script == 0 && !cmd->has_exec && !is_version) {
        return mx_main_run_file(vm, prog, NULL, false);
    } else {
        return MX_MAIN_EXIT_OK;
    }
}

int main(int argc, char **argv) {
    const char *prog = argv[0];
    mx_main_cmd_t cmd = mx_main_parse(argc, argv);
    if (cmd.bad != NULL) {
        mx_main_usage(prog, &cmd);
        mx_mem_free(cmd.steps);
        return MX_MAIN_EXIT_ERROR;
    } else {
        mx_t *vm = mx_vm_new(cmd.vm_opts);
        mx_lua_t *lua = mx_lua_open(vm, cmd.is_noenv);
        lua->is_ext = cmd.is_ext;
        lua->is_hosted = true;
        if (!cmd.is_ext) {
            mx_lua_drop_extensions(vm);
        }
        mx_lua_set_arg(vm, argc, argv, cmd.script);
        bool is_auto = cmd.script == 0 && !cmd.has_exec && !cmd.is_version && isatty(STDIN_FILENO);
        if (cmd.is_version || is_auto) {
            printf("%s\n", MX_MAIN_BANNER);
            fflush(stdout);
        }
        mx_main_exit_t status = mx_main_run_all(vm, prog, &cmd, argv, cmd.is_interactive || is_auto, cmd.is_version || is_auto);
        mx_mem_free(cmd.steps);
        mx_lua_close(vm);
        bool is_heap_bad = mx_gc_verify_failed(vm);
        if (MX_MAIN_IS_CHECKED) {
            mx_vm_free(vm);
        }
        if (is_heap_bad) {
            return MX_MAIN_EXIT_ERROR;
        } else {
            return status;
        }
    }
}

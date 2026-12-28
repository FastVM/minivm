
#include "fuzz.h"

mx_fuzz_cli_t mx_fuzz_parse(int argc, char **argv) {
    mx_fuzz_cli_t cli = (mx_fuzz_cli_t) { .opts = (mx_fuzz_opts_t) { .seed = MX_FUZZ_SEED, .reps = MX_FUZZ_REPS, .ratio = MX_FUZZ_RATIO } };
    if (argc < 2) {
        cli.error = mx_proc_format("missing command");
    } else if (strcmp(argv[1], "diff") == 0) {
        cli.opts.mode = MX_FUZZ_MODE_DIFF;
        cli.opts.count = MX_FUZZ_DIFF_COUNT;
        cli.opts.timeout_us = MX_FUZZ_DIFF_TIMEOUT_US;
        cli.error = mx_fuzz_parse_opts(&cli.opts, argc, argv);
    } else if (strcmp(argv[1], "perf") == 0) {
        cli.opts.mode = MX_FUZZ_MODE_PERF;
        cli.opts.count = MX_FUZZ_PERF_COUNT;
        cli.opts.timeout_us = MX_FUZZ_PERF_TIMEOUT_US;
        cli.error = mx_fuzz_parse_opts(&cli.opts, argc, argv);
    } else {
        cli.error = mx_proc_format("unknown command '%s'", argv[1]);
    }
    if (cli.error == NULL && cli.opts.impls.len == 0) {
        mx_proc_impls_add(&cli.opts.impls, "lua", "bin/lua");
        mx_proc_impls_add(&cli.opts.impls, "mvm", "build/bin/minivm");
        mx_proc_impls_add(&cli.opts.impls, "nojit", "build/bin/minivm --no-jit");
        if (cli.opts.mode == MX_FUZZ_MODE_DIFF) {
            mx_proc_impls_add(&cli.opts.impls, "eager", "build/bin/minivm --jit-threshold 0");
        }
    }
    return cli;
}

char *mx_fuzz_parse_opts(mx_fuzz_opts_t *o, int argc, char **argv) {
    int at = 2;
    while (at < argc) {
        const char *arg = argv[at];
        const char *value = "";
        if (at + 1 < argc) {
            value = argv[at + 1];
        }
        if (strcmp(arg, "--impl") == 0) {
            if (at + 2 >= argc) {
                return mx_proc_format("'%s' needs a name and a command", arg);
            } else if (mx_proc_impls_add(&o->impls, value, argv[at + 2])->argv.len == 0) {
                return mx_proc_format("'%s %s' has an empty command", arg, value);
            } else {
                at += 3;
            }
        } else if (strcmp(arg, "--seed") == 0) {
            mx_proc_count_t got = mx_proc_count_of(value);
            if (!got.is_count) {
                return mx_proc_format("'%s' needs a number, got '%s'", arg, value);
            } else {
                o->seed = got.value;
                at += 2;
            }
        } else if (strcmp(arg, "--count") == 0) {
            mx_proc_count_t got = mx_proc_count_of(value);
            if (!got.is_count) {
                return mx_proc_format("'%s' needs a count, got '%s'", arg, value);
            } else {
                o->count = (size_t)got.value;
                at += 2;
            }
        } else if (strcmp(arg, "--reps") == 0) {
            mx_proc_count_t got = mx_proc_count_of(value);
            if (!got.is_count || got.value == 0) {
                return mx_proc_format("'%s' needs a count of at least 1, got '%s'", arg, value);
            } else {
                o->reps = (size_t)got.value;
                at += 2;
            }
        } else if (strcmp(arg, "--timeout") == 0) {
            mx_proc_positive_t got = mx_proc_positive_of(value);
            if (!got.is_positive) {
                return mx_proc_format("'%s' needs seconds above 0, got '%s'", arg, value);
            } else {
                o->timeout_us = (int64_t)(got.value * 1000000.0);
                at += 2;
            }
        } else if (strcmp(arg, "--ratio") == 0) {
            mx_proc_positive_t got = mx_proc_positive_of(value);
            if (!got.is_positive) {
                return mx_proc_format("'%s' needs a number above 0, got '%s'", arg, value);
            } else {
                o->ratio = got.value;
                at += 2;
            }
        } else {
            return mx_proc_format("unknown option '%s'", arg);
        }
    }
    return NULL;
}

void mx_fuzz_usage(const char *prog) {
    fprintf(
        stderr,
        "usage: %s diff [--seed N] [--count N] [--timeout SECONDS] [--impl NAME COMMAND]...\n"
        "       %s perf [--seed N] [--count N] [--reps N] [--ratio X] [--timeout SECONDS] [--impl NAME COMMAND]...\n"
        "diff  generate Lua programs and CLI arguments, report output that differs from the first impl\n"
        "perf  generate hot-loop programs, report impls slower than the first by more than --ratio\n"
        "the first impl is the reference; COMMAND is split on spaces; run from the repo root\n",
        prog,
        prog
    );
}

int main(int argc, char **argv) {
    signal(SIGPIPE, SIG_IGN);
    mx_fuzz_cli_t cli = mx_fuzz_parse(argc, argv);
    mx_fuzz_exit_t code;
    if (cli.error != NULL) {
        fprintf(stderr, "%s: %s\n", argv[0], cli.error);
        mx_fuzz_usage(argv[0]);
        code = MX_FUZZ_EXIT_USAGE;
    } else if (mx_proc_count_broken(&cli.opts.impls, cli.opts.timeout_us) > 0) {
        code = MX_FUZZ_EXIT_USAGE;
    } else if (cli.opts.mode == MX_FUZZ_MODE_PERF) {
        code = mx_fuzz_perf(&cli.opts);
    } else {
        code = mx_fuzz_diff(&cli.opts);
    }
    free(cli.error);
    mx_proc_impls_free(&cli.opts.impls);
    return code;
}

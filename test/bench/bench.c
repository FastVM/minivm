
#include "bench.h"

void mx_bench_files_add(mx_bench_files_t *files, const char *path) {
    if (files->len == files->cap) {
        files->cap = files->cap * 2 + 16;
        files->ptr = mx_proc_grow(files->ptr, sizeof(mx_bench_file_t) * files->cap);
    }
    const char *base = strrchr(path, '/');
    if (strncmp(path, MX_BENCH_DIR "/", strlen(MX_BENCH_DIR "/")) == 0) {
        base = path + strlen(MX_BENCH_DIR "/");
    } else if (base == NULL) {
        base = path;
    } else {
        base += 1;
    }
    size_t len = strlen(base);
    if (mx_bench_is_lua(base)) {
        len -= 4;
    }
    files->ptr[files->len] = (mx_bench_file_t) { .path = strdup(path), .name = strndup(base, len) };
    files->len += 1;
}

int mx_bench_cmp_file(const void *a, const void *b) {
    return strcmp(((const mx_bench_file_t *)a)->path, ((const mx_bench_file_t *)b)->path);
}

bool mx_bench_files_scan(mx_bench_files_t *files, const char *dir) {
    DIR *d = opendir(dir);
    if (d == NULL) {
        fprintf(stderr, "cannot open %s: %s\n", dir, strerror(errno));
        return false;
    } else {
        for (struct dirent *ent = readdir(d); ent != NULL; ent = readdir(d)) {
            if (mx_bench_is_lua(ent->d_name)) {
                char *path = mx_proc_format("%s/%s", dir, ent->d_name);
                mx_bench_files_add(files, path);
                free(path);
            }
        }
        closedir(d);
        qsort(files->ptr, files->len, sizeof(mx_bench_file_t), mx_bench_cmp_file);
        return true;
    }
}

bool mx_bench_is_lua(const char *name) {
    size_t len = strlen(name);
    return len > 4 && strcmp(name + len - 4, ".lua") == 0;
}

mx_bench_table_t mx_bench_table_of(const mx_bench_opts_t *o) {
    mx_bench_table_t t = (mx_bench_table_t) { .impls = &o->impls, .name_width = strlen("startup"), .impl_width = strlen("impl") };
    for (size_t i = 0; i < o->files.len; i++) {
        if (strlen(o->files.ptr[i].name) > t.name_width) {
            t.name_width = strlen(o->files.ptr[i].name);
        }
    }
    for (size_t i = 0; i < o->impls.len; i++) {
        if (strlen(o->impls.ptr[i].name) > t.impl_width) {
            t.impl_width = strlen(o->impls.ptr[i].name);
        }
    }
    return t;
}

void mx_bench_print_header(const mx_bench_table_t *t) {
    char *ratio = mx_proc_format("vs %s", t->impls->ptr[0].name);
    printf("%-*s  %-*s  %9s  %9s  %7s  %9s  %8s  %8s\n", (int)t->name_width, "bench", (int)t->impl_width, "impl", "cpu med", "cpu min", "spread", "wall min", "rss MB", ratio);
    free(ratio);
}

void mx_bench_print_row(const mx_bench_table_t *t, const char *name, size_t impl, const mx_bench_cell_t *cells) {
    const mx_bench_cell_t *cell = &cells[impl];
    mx_proc_buf_t row = (mx_proc_buf_t) {};
    mx_proc_buf_addf(&row, "%-*s  %-*s", (int)t->name_width, name, (int)t->impl_width, t->impls->ptr[impl].name);
    if (!mx_proc_is_ok(cell->status)) {
        mx_proc_buf_adds(&row, "  ");
        mx_proc_status_add(&row, cell->status);
    } else {
        int64_t median = mx_proc_median(&cell->cpu);
        int64_t lo = mx_proc_min(&cell->cpu);
        mx_proc_buf_addf(&row, "  %9.1f  %9.1f  %6.1f%%  %9.1f  %8.1f", (double)median / 1000.0, (double)lo / 1000.0, 100.0 * (double)(mx_proc_max(&cell->cpu) - lo) / (double)median, (double)cell->wall_min / 1000.0, (double)cell->peak_kb / 1024.0);
        if (mx_proc_is_ok(cells[0].status)) {
            mx_proc_buf_addf(&row, "  %7.2fx", (double)median / (double)mx_proc_median(&cells[0].cpu));
        }
    }
    printf("%s\n", row.ptr);
    mx_proc_buf_free(&row);
}

void mx_bench_measure(const mx_bench_opts_t *o, mx_proc_rng_t *rng, const mx_proc_args_t *args, mx_bench_cell_t *cells) {
    size_t *order = mx_proc_grow(NULL, sizeof(size_t) * o->impls.len);
    for (size_t i = 0; i < o->impls.len; i++) {
        cells[i] = (mx_bench_cell_t) { .wall_min = INT64_MAX, .status = (mx_proc_status_t) { .end = MX_PROC_END_EXIT } };
    }
    for (size_t rep = 0; rep < o->reps; rep++) {
        mx_proc_shuffle(rng, order, o->impls.len);
        for (size_t k = 0; k < o->impls.len; k++) {
            mx_bench_cell_t *cell = &cells[order[k]];
            if (mx_proc_is_ok(cell->status)) {
                mx_proc_run_t run = mx_proc_run(&o->impls.ptr[order[k]], args, "", 0, o->timeout_us);
                if (!mx_proc_is_ok(run.status)) {
                    cell->status = run.status;
                } else {
                    mx_proc_times_add(&cell->cpu, run.cpu_us);
                    if (run.wall_us < cell->wall_min) {
                        cell->wall_min = run.wall_us;
                    }
                    if (run.peak_kb > cell->peak_kb) {
                        cell->peak_kb = run.peak_kb;
                    }
                }
                mx_proc_run_free(&run);
            }
        }
    }
    free(order);
}

void mx_bench_cells_free(mx_bench_cell_t *cells, size_t n) {
    for (size_t i = 0; i < n; i++) {
        mx_proc_times_free(&cells[i].cpu);
    }
}

mx_bench_exit_t mx_bench_run(const mx_bench_opts_t *o) {
    size_t n = o->impls.len;
    mx_proc_rng_t rng = mx_proc_rng_of(o->seed);
    mx_bench_table_t table = mx_bench_table_of(o);
    mx_bench_cell_t *cells = mx_proc_grow(NULL, sizeof(mx_bench_cell_t) * n);
    mx_proc_geo_t *geos = mx_proc_grow(NULL, sizeof(mx_proc_geo_t) * n);
    for (size_t i = 0; i < n; i++) {
        geos[i] = (mx_proc_geo_t) {};
    }
    size_t nfailed = 0;
    printf("%zu reps per bench, impls in shuffled order (seed %" PRIu64 "), cpu is user+sys of the child in ms\n", o->reps, o->seed);
    mx_bench_print_header(&table);
    mx_proc_args_t args = (mx_proc_args_t) {};
    mx_proc_args_add(&args, "-e");
    mx_proc_args_add(&args, "");
    mx_bench_measure(o, &rng, &args, cells);
    for (size_t impl = 0; impl < n; impl++) {
        mx_bench_print_row(&table, "startup", impl, cells);
    }
    mx_bench_cells_free(cells, n);
    for (size_t i = 0; i < o->files.len; i++) {
        args.len = 0;
        mx_proc_args_add(&args, o->files.ptr[i].path);
        mx_bench_measure(o, &rng, &args, cells);
        for (size_t impl = 0; impl < n; impl++) {
            mx_bench_print_row(&table, o->files.ptr[i].name, impl, cells);
            if (!mx_proc_is_ok(cells[impl].status)) {
                nfailed += 1;
            } else if (impl > 0 && mx_proc_is_ok(cells[0].status)) {
                mx_proc_geo_add(&geos[impl], (double)mx_proc_median(&cells[impl].cpu) / (double)mx_proc_median(&cells[0].cpu));
            }
        }
        fflush(stdout);
        mx_bench_cells_free(cells, n);
    }
    mx_proc_print_geomean(&o->impls, geos);
    mx_proc_args_free(&args);
    free(cells);
    free(geos);
    if (nfailed > 0) {
        printf("%zu failed\n", nfailed);
        return MX_BENCH_EXIT_FAILED;
    } else {
        return MX_BENCH_EXIT_OK;
    }
}

mx_bench_cli_t mx_bench_parse(int argc, char **argv) {
    mx_bench_cli_t cli = (mx_bench_cli_t) { .opts = (mx_bench_opts_t) { .seed = MX_BENCH_SEED, .reps = MX_BENCH_REPS, .timeout_us = MX_BENCH_TIMEOUT_US } };
    cli.error = mx_bench_parse_opts(&cli.opts, argc, argv);
    if (cli.error == NULL && cli.opts.impls.len == 0) {
        mx_proc_impls_add(&cli.opts.impls, "lua", "bin/lua");
        mx_proc_impls_add(&cli.opts.impls, "mvm", "build/bin/minivm");
        mx_proc_impls_add(&cli.opts.impls, "nojit", "build/bin/minivm --no-jit");
    }
    return cli;
}

char *mx_bench_parse_opts(mx_bench_opts_t *o, int argc, char **argv) {
    int at = 1;
    while (at < argc) {
        const char *arg = argv[at];
        const char *value = "";
        if (at + 1 < argc) {
            value = argv[at + 1];
        }
        if (arg[0] != '-') {
            mx_bench_files_add(&o->files, arg);
            at += 1;
        } else if (strcmp(arg, "--impl") == 0) {
            if (at + 2 >= argc) {
                return mx_proc_format("'%s' needs a name and a command", arg);
            } else if (mx_proc_impls_add(&o->impls, value, argv[at + 2])->argv.len == 0) {
                return mx_proc_format("'%s %s' has an empty command", arg, value);
            } else {
                at += 3;
            }
        } else if (strcmp(arg, "--out") == 0) {
            if (at + 1 >= argc) {
                return mx_proc_format("'%s' needs a file", arg);
            } else {
                o->out = value;
                at += 2;
            }
        } else if (strcmp(arg, "--seed") == 0) {
            mx_proc_count_t got = mx_proc_count_of(value);
            if (!got.is_count) {
                return mx_proc_format("'%s' needs a number, got '%s'", arg, value);
            } else {
                o->seed = got.value;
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
        } else {
            return mx_proc_format("unknown option '%s'", arg);
        }
    }
    return NULL;
}

void mx_bench_usage(const char *prog) {
    fprintf(
        stderr,
        "usage: %s [--seed N] [--reps N] [--timeout SECONDS] [--out FILE] [--impl NAME COMMAND]... [FILE.lua]...\n"
        "runs each file (default %s/*.lua) under each impl and reports cpu time, wall time and peak rss\n"
        "the first impl is the reference for ratios and the geomean; COMMAND is split on spaces; run from the repo root\n"
        "--out appends the report to FILE instead of printing it\n",
        prog,
        MX_BENCH_DIR
    );
}

int main(int argc, char **argv) {
    signal(SIGPIPE, SIG_IGN);
    mx_bench_cli_t cli = mx_bench_parse(argc, argv);
    if (cli.error != NULL) {
        fprintf(stderr, "%s: %s\n", argv[0], cli.error);
        mx_bench_usage(argv[0]);
        return MX_BENCH_EXIT_USAGE;
    } else if (mx_proc_count_broken(&cli.opts.impls, cli.opts.timeout_us) > 0) {
        return MX_BENCH_EXIT_USAGE;
    } else if (cli.opts.files.len == 0 && !mx_bench_files_scan(&cli.opts.files, MX_BENCH_DIR)) {
        return MX_BENCH_EXIT_USAGE;
    } else if (cli.opts.out != NULL && freopen(cli.opts.out, "a", stdout) == NULL) {
        fprintf(stderr, "cannot open %s: %s\n", cli.opts.out, strerror(errno));
        return MX_BENCH_EXIT_USAGE;
    } else {
        return mx_bench_run(&cli.opts);
    }
}

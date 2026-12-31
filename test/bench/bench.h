
#pragma once

#if !defined(MX_HEADER_TEST_BENCH)
#define MX_HEADER_TEST_BENCH

#include "../proc/proc.h"

#define MX_BENCH_DIR "test/bench"
#define MX_BENCH_SEED 1
#define MX_BENCH_REPS 5
#define MX_BENCH_TIMEOUT_US (INT64_C(300) * 1000000)

typedef uint8_t mx_bench_exit_t;
enum {
    MX_BENCH_EXIT_OK,
    MX_BENCH_EXIT_FAILED,
    MX_BENCH_EXIT_USAGE,
};

typedef struct mx_bench_file_t mx_bench_file_t;
typedef struct mx_bench_files_t mx_bench_files_t;
typedef struct mx_bench_opts_t mx_bench_opts_t;
typedef struct mx_bench_cli_t mx_bench_cli_t;
typedef struct mx_bench_cell_t mx_bench_cell_t;
typedef struct mx_bench_table_t mx_bench_table_t;

struct mx_bench_file_t {
    char *path;
    char *name;
};

struct mx_bench_files_t {
    mx_bench_file_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_bench_opts_t {
    mx_proc_impls_t impls;
    mx_bench_files_t files;
    const char *out;
    uint64_t seed;
    int64_t timeout_us;
    size_t reps;
};

struct mx_bench_cli_t {
    mx_bench_opts_t opts;
    char *error;
};

struct mx_bench_cell_t {
    mx_proc_times_t cpu;
    int64_t wall_min;
    int64_t peak_kb;
    mx_proc_status_t status;
};

struct mx_bench_table_t {
    const mx_proc_impls_t *impls;
    size_t name_width;
    size_t impl_width;
};

void mx_bench_files_add(mx_bench_files_t *files, const char *path);
int mx_bench_cmp_file(const void *a, const void *b);
bool mx_bench_files_scan(mx_bench_files_t *files, const char *dir);
bool mx_bench_is_lua(const char *name);
mx_bench_table_t mx_bench_table_of(const mx_bench_opts_t *o);
void mx_bench_print_header(const mx_bench_table_t *t);
void mx_bench_print_row(const mx_bench_table_t *t, const char *name, size_t impl, const mx_bench_cell_t *cells);
void mx_bench_measure(const mx_bench_opts_t *o, mx_proc_rng_t *rng, const mx_proc_args_t *args, mx_bench_cell_t *cells);
void mx_bench_cells_free(mx_bench_cell_t *cells, size_t n);
mx_bench_exit_t mx_bench_run(const mx_bench_opts_t *o);
mx_bench_cli_t mx_bench_parse(int argc, char **argv);
char *mx_bench_parse_opts(mx_bench_opts_t *o, int argc, char **argv);
void mx_bench_usage(const char *prog);

#endif

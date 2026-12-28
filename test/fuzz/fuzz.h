
#pragma once

#if !defined(MX_HEADER_TEST_FUZZ)
#define MX_HEADER_TEST_FUZZ

#include "../proc/proc.h"

#define MX_FUZZ_SHOW_MAX 1500
#define MX_FUZZ_FUEL 150
#define MX_FUZZ_TABLE_CAP 16
#define MX_FUZZ_STR_CAP 32
#define MX_FUZZ_SEED 1
#define MX_FUZZ_REPS 5
#define MX_FUZZ_RATIO 1.0
#define MX_FUZZ_DIFF_COUNT 200
#define MX_FUZZ_DIFF_TIMEOUT_US (INT64_C(2) * 1000000)
#define MX_FUZZ_PERF_COUNT 10
#define MX_FUZZ_PERF_TIMEOUT_US (INT64_C(60) * 1000000)
#define MX_FUZZ_PERF_TARGET_US 100000
#define MX_FUZZ_PERF_NET_MIN_US 20000
#define MX_FUZZ_PERF_REDUCE_MIN_US 5000
#define MX_FUZZ_PERF_REDUCE_REPS 3
#define MX_FUZZ_PERF_REPS_MAX ((size_t)1 << 20)

#define MX_FUZZ_INT_LITS 21
#define MX_FUZZ_FLOAT_LITS 20
#define MX_FUZZ_STR_LITS 17
#define MX_FUZZ_INT_OPS 10
#define MX_FUZZ_FLOAT_OPS 7
#define MX_FUZZ_CMP_OPS 4
#define MX_FUZZ_MATH_UNARY 8
#define MX_FUZZ_STR_UNARY 3
#define MX_FUZZ_PAT_ATOMS 26
#define MX_FUZZ_PAT_QUANTS 7
#define MX_FUZZ_REPLS 8
#define MX_FUZZ_EVENTS 19
#define MX_FUZZ_BASES 7
#define MX_FUZZ_SCRIPT_ARGS 7
#define MX_FUZZ_SPECS 29
#define MX_FUZZ_CLI_OPTS 12
#define MX_FUZZ_GLOBALS 11
#define MX_FUZZ_OBJECT_PAIRS 5
#define MX_FUZZ_OBJECT_SCALES 3
#define MX_FUZZ_OBJECT_STEPS 62
#define MX_FUZZ_ARRAY_LOOPS 12
#define MX_FUZZ_ARRAY_INDEXES 16
#define MX_FUZZ_ARRAY_VALUES 26
#define MX_FUZZ_ARRAY_STEPS 28

typedef uint8_t mx_fuzz_type_t;
enum {
    MX_FUZZ_TYPE_INT,
    MX_FUZZ_TYPE_FLOAT,
    MX_FUZZ_TYPE_STR,
    MX_FUZZ_TYPE_BOOL,
    MX_FUZZ_TYPE_TABLE,
    MX_FUZZ_TYPE_ANY,
    MX_FUZZ_TYPE_COUNT,
};

typedef uint8_t mx_fuzz_mode_t;
enum {
    MX_FUZZ_MODE_DIFF,
    MX_FUZZ_MODE_PERF,
};

typedef uint8_t mx_fuzz_verdict_t;
enum {
    MX_FUZZ_VERDICT_SAME,
    MX_FUZZ_VERDICT_SKIP,
    MX_FUZZ_VERDICT_STATUS,
    MX_FUZZ_VERDICT_STDOUT,
    MX_FUZZ_VERDICT_STDERR,
    MX_FUZZ_VERDICT_COUNT,
};

typedef uint8_t mx_fuzz_exit_t;
enum {
    MX_FUZZ_EXIT_OK,
    MX_FUZZ_EXIT_FOUND,
    MX_FUZZ_EXIT_USAGE,
};

typedef struct mx_fuzz_line_t mx_fuzz_line_t;
typedef struct mx_fuzz_lines_t mx_fuzz_lines_t;
typedef struct mx_fuzz_var_t mx_fuzz_var_t;
typedef struct mx_fuzz_vars_t mx_fuzz_vars_t;
typedef struct mx_fuzz_global_t mx_fuzz_global_t;
typedef struct mx_fuzz_gen_t mx_fuzz_gen_t;
typedef struct mx_fuzz_case_t mx_fuzz_case_t;
typedef struct mx_fuzz_spec_t mx_fuzz_spec_t;
typedef struct mx_fuzz_opt_t mx_fuzz_opt_t;
typedef struct mx_fuzz_opts_t mx_fuzz_opts_t;
typedef struct mx_fuzz_cli_t mx_fuzz_cli_t;
typedef struct mx_fuzz_goal_t mx_fuzz_goal_t;
typedef struct mx_fuzz_seen_t mx_fuzz_seen_t;
typedef struct mx_fuzz_first_t mx_fuzz_first_t;
typedef struct mx_fuzz_tally_t mx_fuzz_tally_t;

struct mx_fuzz_line_t {
    char *text;
    bool is_fixed: 1;
    bool is_dropped: 1;
};

struct mx_fuzz_lines_t {
    mx_fuzz_line_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_fuzz_var_t {
    char name[24];
    mx_fuzz_type_t type;
    bool is_const: 1;
};

struct mx_fuzz_vars_t {
    mx_fuzz_var_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_fuzz_global_t {
    const char *prefix;
    size_t id;
    mx_fuzz_type_t type;
};

struct mx_fuzz_gen_t {
    mx_proc_buf_t out;
    mx_fuzz_vars_t vars;
    mx_proc_rng_t rng;
    size_t nfuncs;
    size_t fresh;
    size_t loops;
    bool is_coro: 1;
    bool is_vararg: 1;
};

struct mx_fuzz_case_t {
    mx_fuzz_lines_t lines;
    mx_proc_args_t args;
    size_t head;
    size_t show;
    size_t reps;
};

struct mx_fuzz_spec_t {
    const char *text;
    mx_fuzz_type_t type;
    bool has_arg: 1;
};

struct mx_fuzz_opt_t {
    const char *flag;
    const char *value;
};

struct mx_fuzz_opts_t {
    mx_proc_impls_t impls;
    uint64_t seed;
    int64_t timeout_us;
    size_t count;
    size_t reps;
    double ratio;
    mx_fuzz_mode_t mode;
};

struct mx_fuzz_cli_t {
    mx_fuzz_opts_t opts;
    char *error;
};

struct mx_fuzz_goal_t {
    const int64_t *startup;
    size_t impl;
    mx_fuzz_verdict_t verdict;
    mx_fuzz_mode_t mode;
};

struct mx_fuzz_seen_t {
    char **ptr;
    size_t len;
    size_t cap;
};

struct mx_fuzz_first_t {
    size_t at;
    size_t a_end;
    size_t b_end;
    size_t line;
};

struct mx_fuzz_tally_t {
    mx_fuzz_seen_t seen;
    size_t found;
    size_t repeats;
};

extern const char *const mx_fuzz_verdict_names[MX_FUZZ_VERDICT_COUNT];
extern const char *const mx_fuzz_int_lits[MX_FUZZ_INT_LITS];
extern const char *const mx_fuzz_float_lits[MX_FUZZ_FLOAT_LITS];
extern const char *const mx_fuzz_str_lits[MX_FUZZ_STR_LITS];
extern const char *const mx_fuzz_int_ops[MX_FUZZ_INT_OPS];
extern const char *const mx_fuzz_float_ops[MX_FUZZ_FLOAT_OPS];
extern const char *const mx_fuzz_cmp_ops[MX_FUZZ_CMP_OPS];
extern const char *const mx_fuzz_math_unary[MX_FUZZ_MATH_UNARY];
extern const char *const mx_fuzz_str_unary[MX_FUZZ_STR_UNARY];
extern const char *const mx_fuzz_pat_atoms[MX_FUZZ_PAT_ATOMS];
extern const char *const mx_fuzz_pat_quants[MX_FUZZ_PAT_QUANTS];
extern const char *const mx_fuzz_repls[MX_FUZZ_REPLS];
extern const char *const mx_fuzz_events[MX_FUZZ_EVENTS];
extern const char *const mx_fuzz_bases[MX_FUZZ_BASES];
extern const char *const mx_fuzz_script_args[MX_FUZZ_SCRIPT_ARGS];
extern const mx_fuzz_spec_t mx_fuzz_specs[MX_FUZZ_SPECS];
extern const mx_fuzz_opt_t mx_fuzz_cli_opts[MX_FUZZ_CLI_OPTS];
extern const mx_fuzz_global_t mx_fuzz_globals[MX_FUZZ_GLOBALS];
extern const char *const mx_fuzz_object_pairs[MX_FUZZ_OBJECT_PAIRS];
extern const char *const mx_fuzz_object_scales[MX_FUZZ_OBJECT_SCALES];
extern const char *const mx_fuzz_object_steps[MX_FUZZ_OBJECT_STEPS];
extern const char *const mx_fuzz_array_loops[MX_FUZZ_ARRAY_LOOPS];
extern const char *const mx_fuzz_array_indexes[MX_FUZZ_ARRAY_INDEXES];
extern const char *const mx_fuzz_array_values[MX_FUZZ_ARRAY_VALUES];
extern const char *const mx_fuzz_array_steps[MX_FUZZ_ARRAY_STEPS];
extern const char mx_fuzz_show_print[];
extern const char mx_fuzz_show_sum[];
extern const char mx_fuzz_alphabet[];
extern const char mx_fuzz_mutations[];

bool mx_fuzz_is_hex(char c);
void mx_fuzz_normalize(const mx_proc_buf_t *in, mx_proc_buf_t *out);
bool mx_fuzz_is_same_text(const mx_proc_buf_t *a, const mx_proc_buf_t *b);

size_t mx_fuzz_pick(mx_fuzz_gen_t *g, size_t n);
bool mx_fuzz_chance(mx_fuzz_gen_t *g, size_t percent);
const char *mx_fuzz_oneof(mx_fuzz_gen_t *g, const char *const *list, size_t n);
char mx_fuzz_onechar(mx_fuzz_gen_t *g, const char *chars);
void mx_fuzz_put(mx_fuzz_gen_t *g, const char *s);
void mx_fuzz_putf(mx_fuzz_gen_t *g, const char *fmt, ...);
void mx_fuzz_put_quoted(mx_fuzz_gen_t *g, const char *s, size_t len);
size_t mx_fuzz_fresh(mx_fuzz_gen_t *g);
void mx_fuzz_var_push(mx_fuzz_gen_t *g, const char *prefix, size_t id, mx_fuzz_type_t type, bool is_const);
bool mx_fuzz_var_fits(const mx_fuzz_var_t *v, mx_fuzz_type_t type, bool is_mutable);
mx_fuzz_var_t *mx_fuzz_var_find(mx_fuzz_gen_t *g, mx_fuzz_type_t type, bool is_mutable);
mx_fuzz_type_t mx_fuzz_gen_scalar_type(mx_fuzz_gen_t *g);
void mx_fuzz_gen_literal(mx_fuzz_gen_t *g, mx_fuzz_type_t type);
void mx_fuzz_gen_leaf(mx_fuzz_gen_t *g, mx_fuzz_type_t type);
void mx_fuzz_gen_pattern(mx_fuzz_gen_t *g);
void mx_fuzz_gen_format(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_table(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_int(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_float(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_str(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_bool(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_any(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_expr(mx_fuzz_gen_t *g, mx_fuzz_type_t type, int32_t d);
void mx_fuzz_gen_args(mx_fuzz_gen_t *g, int32_t d, size_t max);
void mx_fuzz_gen_call(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_chunk(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_closure(mx_fuzz_gen_t *g, size_t nparams, mx_fuzz_type_t ret, int32_t d);
void mx_fuzz_gen_meta(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_block(mx_fuzz_gen_t *g, int32_t d, bool is_tail_ok);
void mx_fuzz_gen_loop_body(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_stmt(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_coro(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_objects(mx_fuzz_gen_t *g);
void mx_fuzz_gen_array_step(mx_fuzz_gen_t *g, int32_t d);
void mx_fuzz_gen_arrays(mx_fuzz_gen_t *g);
void mx_fuzz_gen_function(mx_fuzz_gen_t *g);
void mx_fuzz_gen_cli(mx_fuzz_gen_t *g, mx_fuzz_case_t *c);
void mx_fuzz_gen_mutate(mx_fuzz_gen_t *g, mx_fuzz_case_t *c);
mx_fuzz_case_t mx_fuzz_gen_case(uint64_t seed, mx_fuzz_mode_t mode);

void mx_fuzz_case_add(mx_fuzz_case_t *c, char *text, bool is_fixed);
void mx_fuzz_case_set_reps(mx_fuzz_case_t *c, size_t reps);
void mx_fuzz_case_render(const mx_fuzz_case_t *c, mx_proc_buf_t *out);
mx_fuzz_case_t mx_fuzz_case_copy(const mx_fuzz_case_t *c);
mx_fuzz_lines_t mx_fuzz_case_split(mx_fuzz_case_t *c);
void mx_fuzz_lines_free(mx_fuzz_lines_t *lines);
void mx_fuzz_case_free(mx_fuzz_case_t *c);

mx_proc_run_t mx_fuzz_case_run(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, size_t impl);
bool mx_fuzz_is_skip(const mx_proc_run_t *want);
mx_fuzz_verdict_t mx_fuzz_compare(const mx_proc_run_t *want, const mx_proc_run_t *got);
bool mx_fuzz_is_mismatch(mx_fuzz_verdict_t verdict);
bool mx_fuzz_has_mismatch(const mx_proc_run_t *runs, size_t n);
bool mx_fuzz_still_differs(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal);
bool mx_fuzz_is_stable(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_proc_run_t *want);
bool mx_fuzz_still_slow(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal);
bool mx_fuzz_still_holds(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal);
void mx_fuzz_reduce(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal);
void mx_fuzz_reduce_lines(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal);
bool mx_fuzz_drop_parts(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal, const size_t *live, size_t n, size_t parts);
size_t mx_fuzz_line_end(const mx_proc_buf_t *b, size_t at);
bool mx_fuzz_is_digit_at(const char *ptr, size_t len, size_t at);
void mx_fuzz_mask_digits(mx_proc_buf_t *out, const char *ptr, size_t len);
char *mx_fuzz_signature(const mx_proc_run_t *want, const mx_proc_run_t *got, mx_fuzz_verdict_t verdict);
bool mx_fuzz_seen_add(mx_fuzz_seen_t *s, char *sig);
void mx_fuzz_seen_free(mx_fuzz_seen_t *s);
void mx_fuzz_print_text(const char *label, const mx_proc_buf_t *b);
mx_fuzz_first_t mx_fuzz_first_diff(const mx_proc_buf_t *a, const mx_proc_buf_t *b);
void mx_fuzz_print_first_diff(const char *name_a, const mx_proc_buf_t *raw_a, const char *name_b, const mx_proc_buf_t *raw_b);
void mx_fuzz_print_program(const mx_fuzz_case_t *c);
void mx_fuzz_print_args(const mx_fuzz_case_t *c);
bool mx_fuzz_has_earlier_twin(const mx_proc_run_t *runs, size_t impl);
void mx_fuzz_report(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *orig, uint64_t seed, const mx_proc_run_t *runs, const mx_fuzz_goal_t *goal, mx_fuzz_tally_t *tally);
void mx_fuzz_check_runs(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, uint64_t seed, const mx_proc_run_t *runs, mx_fuzz_tally_t *tally);
mx_fuzz_exit_t mx_fuzz_diff(const mx_fuzz_opts_t *o);
size_t mx_fuzz_calibrate(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c);
int64_t mx_fuzz_net(int64_t cpu, int64_t startup);
double mx_fuzz_best_ratio(const mx_proc_times_t *mine, const mx_proc_times_t *base);
mx_fuzz_exit_t mx_fuzz_perf(const mx_fuzz_opts_t *o);

mx_fuzz_cli_t mx_fuzz_parse(int argc, char **argv);
char *mx_fuzz_parse_opts(mx_fuzz_opts_t *o, int argc, char **argv);
void mx_fuzz_usage(const char *prog);

#endif

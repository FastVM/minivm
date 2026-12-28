
#pragma once

#if !defined(MX_HEADER_TEST_PROC)
#define MX_HEADER_TEST_PROC

#include "../../src/value/val.h"

#define MX_PROC_ARGV0 "lua"
#define MX_PROC_CAPTURE_MAX ((size_t)4 << 20)

extern char **environ;

typedef uint8_t mx_proc_end_t;
enum {
    MX_PROC_END_EXIT,
    MX_PROC_END_SIGNAL,
    MX_PROC_END_TIMEOUT,
    MX_PROC_END_SPAWN,
};

typedef struct mx_proc_buf_t mx_proc_buf_t;
typedef struct mx_proc_args_t mx_proc_args_t;
typedef struct mx_proc_impl_t mx_proc_impl_t;
typedef struct mx_proc_impls_t mx_proc_impls_t;
typedef struct mx_proc_status_t mx_proc_status_t;
typedef struct mx_proc_run_t mx_proc_run_t;
typedef struct mx_proc_times_t mx_proc_times_t;
typedef struct mx_proc_geo_t mx_proc_geo_t;
typedef struct mx_proc_rng_t mx_proc_rng_t;
typedef struct mx_proc_count_t mx_proc_count_t;
typedef struct mx_proc_positive_t mx_proc_positive_t;

struct mx_proc_buf_t {
    char *ptr;
    size_t len;
    size_t cap;
};

struct mx_proc_args_t {
    const char **ptr;
    size_t len;
    size_t cap;
};

struct mx_proc_impl_t {
    const char *name;
    char *command;
    mx_proc_args_t argv;
};

struct mx_proc_impls_t {
    mx_proc_impl_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_proc_status_t {
    int32_t code;
    mx_proc_end_t end;
};

struct mx_proc_run_t {
    mx_proc_buf_t out;
    mx_proc_buf_t err;
    int64_t cpu_us;
    int64_t wall_us;
    int64_t peak_kb;
    mx_proc_status_t status;
};

struct mx_proc_times_t {
    int64_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_proc_geo_t {
    double log_sum;
    size_t n;
};

struct mx_proc_rng_t {
    unsigned short state[3];
};

struct mx_proc_count_t {
    uint64_t value;
    bool is_count: 1;
};

struct mx_proc_positive_t {
    double value;
    bool is_positive: 1;
};

void *mx_proc_grow(void *ptr, size_t size);
void mx_proc_buf_reserve(mx_proc_buf_t *b, size_t extra);
void mx_proc_buf_add(mx_proc_buf_t *b, const char *ptr, size_t len);
void mx_proc_buf_adds(mx_proc_buf_t *b, const char *s);
void mx_proc_buf_vaddf(mx_proc_buf_t *b, const char *fmt, va_list ap);
void mx_proc_buf_addf(mx_proc_buf_t *b, const char *fmt, ...);
char *mx_proc_buf_take(mx_proc_buf_t *b);
void mx_proc_buf_free(mx_proc_buf_t *b);
char *mx_proc_format(const char *fmt, ...);

void mx_proc_args_add(mx_proc_args_t *a, const char *arg);
mx_proc_args_t mx_proc_args_copy(const mx_proc_args_t *a);
void mx_proc_args_free(mx_proc_args_t *a);
mx_proc_impl_t *mx_proc_impls_add(mx_proc_impls_t *impls, const char *name, const char *command);
void mx_proc_impls_free(mx_proc_impls_t *impls);

int64_t mx_proc_now_us(void);
void mx_proc_pipe(int fds[2]);
int mx_proc_drain(int fd, mx_proc_buf_t *b);
int mx_proc_feed(int fd, const char *input, size_t len, size_t *sent);
mx_proc_run_t mx_proc_run(const mx_proc_impl_t *impl, const mx_proc_args_t *args, const char *input, size_t len, int64_t timeout_us);
mx_proc_run_t mx_proc_collect(pid_t pid, int64_t start, const int fds[3], const char *input, size_t len, int64_t timeout_us);
void mx_proc_run_free(mx_proc_run_t *run);
bool mx_proc_is_ok(mx_proc_status_t status);
bool mx_proc_is_same_status(mx_proc_status_t a, mx_proc_status_t b);
void mx_proc_status_add(mx_proc_buf_t *b, mx_proc_status_t status);
size_t mx_proc_count_broken(const mx_proc_impls_t *impls, int64_t timeout_us);
int64_t mx_proc_startup_us(const mx_proc_impl_t *impl, const mx_proc_args_t *args, size_t reps, int64_t timeout_us);

void mx_proc_times_add(mx_proc_times_t *t, int64_t us);
void mx_proc_times_free(mx_proc_times_t *t);
int mx_proc_cmp_i64(const void *a, const void *b);
int64_t mx_proc_median(const mx_proc_times_t *t);
int64_t mx_proc_min(const mx_proc_times_t *t);
int64_t mx_proc_max(const mx_proc_times_t *t);
void mx_proc_geo_add(mx_proc_geo_t *geo, double ratio);
void mx_proc_print_geomean(const mx_proc_impls_t *impls, const mx_proc_geo_t *geos);

mx_proc_rng_t mx_proc_rng_of(uint64_t seed);
size_t mx_proc_pick(mx_proc_rng_t *rng, size_t n);
void mx_proc_shuffle(mx_proc_rng_t *rng, size_t *order, size_t n);

mx_proc_count_t mx_proc_count_of(const char *s);
mx_proc_positive_t mx_proc_positive_of(const char *s);

#endif

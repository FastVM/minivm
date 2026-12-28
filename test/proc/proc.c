
#include "proc.h"

void *mx_proc_grow(void *ptr, size_t size) {
    void *out = realloc(ptr, size);
    if (out == NULL) {
        fputs("out of memory\n", stderr);
        abort();
    }
    return out;
}

void mx_proc_buf_reserve(mx_proc_buf_t *b, size_t extra) {
    if (b->len + extra + 1 > b->cap) {
        size_t cap = b->cap * 2 + 64;
        while (cap < b->len + extra + 1) {
            cap *= 2;
        }
        b->ptr = mx_proc_grow(b->ptr, cap);
        b->cap = cap;
    }
}

void mx_proc_buf_add(mx_proc_buf_t *b, const char *ptr, size_t len) {
    mx_proc_buf_reserve(b, len);
    memcpy(b->ptr + b->len, ptr, len);
    b->len += len;
    b->ptr[b->len] = '\0';
}

void mx_proc_buf_adds(mx_proc_buf_t *b, const char *s) {
    mx_proc_buf_add(b, s, strlen(s));
}

void mx_proc_buf_vaddf(mx_proc_buf_t *b, const char *fmt, va_list ap) {
    va_list again;
    va_copy(again, ap);
    size_t n = (size_t)vsnprintf(NULL, 0, fmt, ap);
    mx_proc_buf_reserve(b, n);
    vsnprintf(b->ptr + b->len, n + 1, fmt, again);
    va_end(again);
    b->len += n;
}

void mx_proc_buf_addf(mx_proc_buf_t *b, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    mx_proc_buf_vaddf(b, fmt, ap);
    va_end(ap);
}

char *mx_proc_buf_take(mx_proc_buf_t *b) {
    mx_proc_buf_reserve(b, 0);
    b->ptr[b->len] = '\0';
    char *ptr = b->ptr;
    *b = (mx_proc_buf_t) {};
    return ptr;
}

void mx_proc_buf_free(mx_proc_buf_t *b) {
    free(b->ptr);
    *b = (mx_proc_buf_t) {};
}

char *mx_proc_format(const char *fmt, ...) {
    mx_proc_buf_t b = (mx_proc_buf_t) {};
    va_list ap;
    va_start(ap, fmt);
    mx_proc_buf_vaddf(&b, fmt, ap);
    va_end(ap);
    return mx_proc_buf_take(&b);
}

void mx_proc_args_add(mx_proc_args_t *a, const char *arg) {
    if (a->len == a->cap) {
        a->cap = a->cap * 2 + 8;
        a->ptr = mx_proc_grow(a->ptr, sizeof(const char *) * a->cap);
    }
    a->ptr[a->len] = arg;
    a->len += 1;
}

mx_proc_args_t mx_proc_args_copy(const mx_proc_args_t *a) {
    mx_proc_args_t copy = (mx_proc_args_t) {};
    for (size_t i = 0; i < a->len; i++) {
        mx_proc_args_add(&copy, a->ptr[i]);
    }
    return copy;
}

void mx_proc_args_free(mx_proc_args_t *a) {
    free(a->ptr);
    *a = (mx_proc_args_t) {};
}

mx_proc_impl_t *mx_proc_impls_add(mx_proc_impls_t *impls, const char *name, const char *command) {
    if (impls->len == impls->cap) {
        impls->cap = impls->cap * 2 + 4;
        impls->ptr = mx_proc_grow(impls->ptr, sizeof(mx_proc_impl_t) * impls->cap);
    }
    mx_proc_impl_t *impl = &impls->ptr[impls->len];
    impls->len += 1;
    *impl = (mx_proc_impl_t) { .name = name, .command = strdup(command) };
    char *at = impl->command;
    while (*at != '\0') {
        while (*at == ' ') {
            at += 1;
        }
        if (*at != '\0') {
            mx_proc_args_add(&impl->argv, at);
        }
        while (*at != '\0' && *at != ' ') {
            at += 1;
        }
        if (*at == ' ') {
            *at = '\0';
            at += 1;
        }
    }
    return impl;
}

void mx_proc_impls_free(mx_proc_impls_t *impls) {
    for (size_t i = 0; i < impls->len; i++) {
        mx_proc_args_free(&impls->ptr[i].argv);
        free(impls->ptr[i].command);
    }
    free(impls->ptr);
    *impls = (mx_proc_impls_t) {};
}

int64_t mx_proc_now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000 + (int64_t)ts.tv_nsec / 1000;
}

void mx_proc_pipe(int fds[2]) {
    if (pipe(fds) != 0) {
        fprintf(stderr, "pipe: %s\n", strerror(errno));
        abort();
    }
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);
}

int mx_proc_drain(int fd, mx_proc_buf_t *b) {
    char chunk[65536];
    ssize_t n = read(fd, chunk, sizeof(chunk));
    if (n > 0) {
        if (b->len < MX_PROC_CAPTURE_MAX) {
            mx_proc_buf_add(b, chunk, (size_t)n);
        }
        return fd;
    } else if (n < 0 && errno == EINTR) {
        return fd;
    } else {
        close(fd);
        return -1;
    }
}

int mx_proc_feed(int fd, const char *input, size_t len, size_t *sent) {
    ssize_t n = write(fd, input + *sent, len - *sent);
    if (n > 0) {
        *sent += (size_t)n;
    }
    if (*sent == len || (n < 0 && errno != EINTR && errno != EAGAIN)) {
        close(fd);
        return -1;
    } else {
        return fd;
    }
}

mx_proc_run_t mx_proc_run(const mx_proc_impl_t *impl, const mx_proc_args_t *args, const char *input, size_t len, int64_t timeout_us) {
    char **argv = mx_proc_grow(NULL, sizeof(char *) * (impl->argv.len + args->len + 1));
    size_t n = 0;
    argv[n] = (char *)MX_PROC_ARGV0;
    n += 1;
    for (size_t i = 1; i < impl->argv.len; i++) {
        argv[n] = (char *)impl->argv.ptr[i];
        n += 1;
    }
    for (size_t i = 0; i < args->len; i++) {
        argv[n] = (char *)args->ptr[i];
        n += 1;
    }
    argv[n] = NULL;
    int in[2];
    int out[2];
    int err[2];
    mx_proc_pipe(in);
    mx_proc_pipe(out);
    mx_proc_pipe(err);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, in[0], 0);
    posix_spawn_file_actions_adddup2(&actions, out[1], 1);
    posix_spawn_file_actions_adddup2(&actions, err[1], 2);
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    sigset_t defaults;
    sigemptyset(&defaults);
    sigaddset(&defaults, SIGPIPE);
    posix_spawnattr_setsigdefault(&attr, &defaults);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF);
    posix_spawnattr_setpgroup(&attr, 0);
    int64_t start = mx_proc_now_us();
    pid_t pid;
    int rc = posix_spawnp(&pid, impl->argv.ptr[0], &actions, &attr, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attr);
    free(argv);
    close(in[0]);
    close(out[1]);
    close(err[1]);
    if (rc != 0) {
        close(in[1]);
        close(out[0]);
        close(err[0]);
        return (mx_proc_run_t) { .status = (mx_proc_status_t) { .end = MX_PROC_END_SPAWN } };
    } else {
        return mx_proc_collect(pid, start, (int[3]) { in[1], out[0], err[0] }, input, len, timeout_us);
    }
}

mx_proc_run_t mx_proc_collect(pid_t pid, int64_t start, const int fds[3], const char *input, size_t len, int64_t timeout_us) {
    mx_proc_run_t run = (mx_proc_run_t) {};
    struct pollfd polls[3];
    polls[0] = (struct pollfd) { .fd = fds[0], .events = POLLOUT };
    polls[1] = (struct pollfd) { .fd = fds[1], .events = POLLIN };
    polls[2] = (struct pollfd) { .fd = fds[2], .events = POLLIN };
    fcntl(fds[0], F_SETFL, O_NONBLOCK);
    if (len == 0) {
        close(fds[0]);
        polls[0].fd = -1;
    }
    size_t sent = 0;
    bool is_timed_out = false;
    while (polls[1].fd >= 0 || polls[2].fd >= 0) {
        int wait_ms = -1;
        if (!is_timed_out && mx_proc_now_us() >= start + timeout_us) {
            kill(-pid, SIGKILL);
            is_timed_out = true;
        } else if (!is_timed_out) {
            wait_ms = (int)((start + timeout_us - mx_proc_now_us()) / 1000 + 1);
        }
        if (poll(polls, 3, wait_ms) > 0) {
            if (polls[0].revents != 0) {
                polls[0].fd = mx_proc_feed(polls[0].fd, input, len, &sent);
            }
            if (polls[1].revents != 0) {
                polls[1].fd = mx_proc_drain(polls[1].fd, &run.out);
            }
            if (polls[2].revents != 0) {
                polls[2].fd = mx_proc_drain(polls[2].fd, &run.err);
            }
        }
    }
    if (polls[0].fd >= 0) {
        close(polls[0].fd);
    }
    int status = 0;
    struct rusage ru = (struct rusage) {};
    while (wait4(pid, &status, 0, &ru) < 0 && errno == EINTR) {
    }
    run.wall_us = mx_proc_now_us() - start;
    run.cpu_us = (int64_t)ru.ru_utime.tv_sec * 1000000 + (int64_t)ru.ru_utime.tv_usec + (int64_t)ru.ru_stime.tv_sec * 1000000 + (int64_t)ru.ru_stime.tv_usec;
    run.peak_kb = (int64_t)ru.ru_maxrss;
    if (is_timed_out) {
        run.status = (mx_proc_status_t) { .end = MX_PROC_END_TIMEOUT };
    } else if (WIFEXITED(status)) {
        run.status = (mx_proc_status_t) { .end = MX_PROC_END_EXIT, .code = WEXITSTATUS(status) };
    } else {
        run.status = (mx_proc_status_t) { .end = MX_PROC_END_SIGNAL, .code = WTERMSIG(status) };
    }
    mx_proc_buf_reserve(&run.out, 0);
    mx_proc_buf_reserve(&run.err, 0);
    return run;
}

void mx_proc_run_free(mx_proc_run_t *run) {
    mx_proc_buf_free(&run->out);
    mx_proc_buf_free(&run->err);
}

bool mx_proc_is_ok(mx_proc_status_t status) {
    return status.end == MX_PROC_END_EXIT && status.code == 0;
}

bool mx_proc_is_same_status(mx_proc_status_t a, mx_proc_status_t b) {
    return a.end == b.end && a.code == b.code;
}

void mx_proc_status_add(mx_proc_buf_t *b, mx_proc_status_t status) {
    switch (status.end) {
        case MX_PROC_END_EXIT: {
            mx_proc_buf_addf(b, "exit %d", status.code);
            break;
        }
        case MX_PROC_END_SIGNAL: {
            mx_proc_buf_addf(b, "signal %d (%s)", status.code, strsignal(status.code));
            break;
        }
        case MX_PROC_END_TIMEOUT: {
            mx_proc_buf_adds(b, "timeout");
            break;
        }
        default: {
            mx_proc_buf_adds(b, "spawn failed");
            break;
        }
    }
}

size_t mx_proc_count_broken(const mx_proc_impls_t *impls, int64_t timeout_us) {
    mx_proc_args_t args = (mx_proc_args_t) {};
    mx_proc_args_add(&args, "-e");
    mx_proc_args_add(&args, "");
    size_t n = 0;
    for (size_t i = 0; i < impls->len; i++) {
        mx_proc_run_t run = mx_proc_run(&impls->ptr[i], &args, "", 0, timeout_us);
        if (!mx_proc_is_ok(run.status)) {
            mx_proc_buf_t why = (mx_proc_buf_t) {};
            mx_proc_status_add(&why, run.status);
            fprintf(stderr, "%s: cannot run '%s': %s\n", impls->ptr[i].name, impls->ptr[i].argv.ptr[0], why.ptr);
            mx_proc_buf_free(&why);
            n += 1;
        }
        mx_proc_run_free(&run);
    }
    mx_proc_args_free(&args);
    return n;
}

int64_t mx_proc_startup_us(const mx_proc_impl_t *impl, const mx_proc_args_t *args, size_t reps, int64_t timeout_us) {
    mx_proc_times_t t = (mx_proc_times_t) {};
    for (size_t rep = 0; rep < reps; rep++) {
        mx_proc_run_t run = mx_proc_run(impl, args, "", 0, timeout_us);
        mx_proc_times_add(&t, run.cpu_us);
        mx_proc_run_free(&run);
    }
    int64_t median = mx_proc_median(&t);
    mx_proc_times_free(&t);
    return median;
}

void mx_proc_times_add(mx_proc_times_t *t, int64_t us) {
    if (t->len == t->cap) {
        t->cap = t->cap * 2 + 8;
        t->ptr = mx_proc_grow(t->ptr, sizeof(int64_t) * t->cap);
    }
    t->ptr[t->len] = us;
    t->len += 1;
}

void mx_proc_times_free(mx_proc_times_t *t) {
    free(t->ptr);
    *t = (mx_proc_times_t) {};
}

int mx_proc_cmp_i64(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a;
    int64_t y = *(const int64_t *)b;
    if (x < y) {
        return -1;
    } else if (x > y) {
        return 1;
    } else {
        return 0;
    }
}

int64_t mx_proc_median(const mx_proc_times_t *t) {
    int64_t *sorted = mx_proc_grow(NULL, sizeof(int64_t) * t->len);
    memcpy(sorted, t->ptr, sizeof(int64_t) * t->len);
    qsort(sorted, t->len, sizeof(int64_t), mx_proc_cmp_i64);
    int64_t median;
    if (t->len % 2 == 1) {
        median = sorted[t->len / 2];
    } else {
        median = (sorted[t->len / 2 - 1] + sorted[t->len / 2]) / 2;
    }
    free(sorted);
    return median;
}

int64_t mx_proc_min(const mx_proc_times_t *t) {
    int64_t best = t->ptr[0];
    for (size_t i = 1; i < t->len; i++) {
        if (t->ptr[i] < best) {
            best = t->ptr[i];
        }
    }
    return best;
}

int64_t mx_proc_max(const mx_proc_times_t *t) {
    int64_t worst = t->ptr[0];
    for (size_t i = 1; i < t->len; i++) {
        if (t->ptr[i] > worst) {
            worst = t->ptr[i];
        }
    }
    return worst;
}

void mx_proc_geo_add(mx_proc_geo_t *geo, double ratio) {
    geo->log_sum += log(ratio);
    geo->n += 1;
}

void mx_proc_print_geomean(const mx_proc_impls_t *impls, const mx_proc_geo_t *geos) {
    if (impls->len > 1) {
        mx_proc_buf_t line = (mx_proc_buf_t) {};
        mx_proc_buf_addf(&line, "geomean vs %s:", impls->ptr[0].name);
        for (size_t i = 1; i < impls->len; i++) {
            if (geos[i].n > 0) {
                mx_proc_buf_addf(&line, "  %s %.3fx over %zu", impls->ptr[i].name, exp(geos[i].log_sum / (double)geos[i].n), geos[i].n);
            } else {
                mx_proc_buf_addf(&line, "  %s -", impls->ptr[i].name);
            }
        }
        printf("%s\n", line.ptr);
        mx_proc_buf_free(&line);
    }
}

mx_proc_rng_t mx_proc_rng_of(uint64_t seed) {
    return (mx_proc_rng_t) { .state = { (unsigned short)seed, (unsigned short)(seed >> 16), (unsigned short)(seed >> 32) } };
}

size_t mx_proc_pick(mx_proc_rng_t *rng, size_t n) {
    return (size_t)nrand48(rng->state) % n;
}

void mx_proc_shuffle(mx_proc_rng_t *rng, size_t *order, size_t n) {
    for (size_t i = 0; i < n; i++) {
        order[i] = i;
    }
    for (size_t i = n; i > 1; i--) {
        size_t j = mx_proc_pick(rng, i);
        size_t tmp = order[i - 1];
        order[i - 1] = order[j];
        order[j] = tmp;
    }
}

mx_proc_count_t mx_proc_count_of(const char *s) {
    uint64_t value = 0;
    size_t at = 0;
    while (s[at] >= '0' && s[at] <= '9' && value <= (UINT64_MAX - 9) / 10) {
        value = value * 10 + (uint64_t)(s[at] - '0');
        at += 1;
    }
    return (mx_proc_count_t) { .value = value, .is_count = at > 0 && s[at] == '\0' };
}

mx_proc_positive_t mx_proc_positive_of(const char *s) {
    char *end = NULL;
    double value = strtod(s, &end);
    return (mx_proc_positive_t) { .value = value, .is_positive = end != s && *end == '\0' && value > 0 && isfinite(value) };
}

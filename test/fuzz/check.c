
#include "fuzz.h"

const char *const mx_fuzz_verdict_names[MX_FUZZ_VERDICT_COUNT] = {
    [MX_FUZZ_VERDICT_SAME] = "same",
    [MX_FUZZ_VERDICT_SKIP] = "skip",
    [MX_FUZZ_VERDICT_STATUS] = "status differs",
    [MX_FUZZ_VERDICT_STDOUT] = "stdout differs",
    [MX_FUZZ_VERDICT_STDERR] = "stderr differs",
};

bool mx_fuzz_is_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

void mx_fuzz_normalize(const mx_proc_buf_t *in, mx_proc_buf_t *out) {
    mx_proc_buf_reserve(out, in->len);
    size_t at = 0;
    while (at < in->len) {
        size_t n = 0;
        if (at + 1 < in->len && in->ptr[at] == '0' && in->ptr[at + 1] == 'x') {
            while (at + 2 + n < in->len && mx_fuzz_is_hex(in->ptr[at + 2 + n])) {
                n += 1;
            }
        }
        if (n >= 8) {
            mx_proc_buf_adds(out, "0x?");
            at += 2 + n;
        } else {
            mx_proc_buf_add(out, in->ptr + at, 1);
            at += 1;
        }
    }
}

bool mx_fuzz_is_same_text(const mx_proc_buf_t *a, const mx_proc_buf_t *b) {
    mx_proc_buf_t na = (mx_proc_buf_t) {};
    mx_proc_buf_t nb = (mx_proc_buf_t) {};
    mx_fuzz_normalize(a, &na);
    mx_fuzz_normalize(b, &nb);
    bool is_same = na.len == nb.len && memcmp(na.ptr, nb.ptr, na.len) == 0;
    mx_proc_buf_free(&na);
    mx_proc_buf_free(&nb);
    return is_same;
}

mx_proc_run_t mx_fuzz_case_run(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, size_t impl) {
    mx_proc_buf_t text = (mx_proc_buf_t) {};
    mx_fuzz_case_render(c, &text);
    mx_proc_run_t run = mx_proc_run(&o->impls.ptr[impl], &c->args, text.ptr, text.len, o->timeout_us);
    mx_proc_buf_free(&text);
    return run;
}

bool mx_fuzz_is_skip(const mx_proc_run_t *want) {
    return want->status.end == MX_PROC_END_TIMEOUT || want->status.end == MX_PROC_END_SPAWN;
}

mx_fuzz_verdict_t mx_fuzz_compare(const mx_proc_run_t *want, const mx_proc_run_t *got) {
    if (mx_fuzz_is_skip(want)) {
        return MX_FUZZ_VERDICT_SKIP;
    } else if (!mx_proc_is_same_status(want->status, got->status)) {
        return MX_FUZZ_VERDICT_STATUS;
    } else if (!mx_fuzz_is_same_text(&want->out, &got->out)) {
        return MX_FUZZ_VERDICT_STDOUT;
    } else if (!mx_fuzz_is_same_text(&want->err, &got->err)) {
        return MX_FUZZ_VERDICT_STDERR;
    } else {
        return MX_FUZZ_VERDICT_SAME;
    }
}

bool mx_fuzz_is_mismatch(mx_fuzz_verdict_t verdict) {
    return verdict != MX_FUZZ_VERDICT_SAME && verdict != MX_FUZZ_VERDICT_SKIP;
}

bool mx_fuzz_has_mismatch(const mx_proc_run_t *runs, size_t n) {
    for (size_t impl = 1; impl < n; impl++) {
        if (mx_fuzz_is_mismatch(mx_fuzz_compare(&runs[0], &runs[impl]))) {
            return true;
        }
    }
    return false;
}

bool mx_fuzz_still_differs(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal) {
    mx_proc_run_t want = mx_fuzz_case_run(o, c, 0);
    mx_proc_run_t got = mx_fuzz_case_run(o, c, goal->impl);
    bool is_kept = mx_fuzz_compare(&want, &got) == goal->verdict && mx_fuzz_is_stable(o, c, &want);
    mx_proc_run_free(&want);
    mx_proc_run_free(&got);
    return is_kept;
}

bool mx_fuzz_is_stable(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_proc_run_t *want) {
    mx_proc_run_t again = mx_fuzz_case_run(o, c, 0);
    bool is_stable = mx_fuzz_compare(want, &again) == MX_FUZZ_VERDICT_SAME;
    mx_proc_run_free(&again);
    return is_stable;
}

bool mx_fuzz_still_slow(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal) {
    for (size_t rep = 0; rep < MX_FUZZ_PERF_REDUCE_REPS; rep++) {
        mx_proc_run_t want = mx_fuzz_case_run(o, c, 0);
        mx_proc_run_t got = mx_fuzz_case_run(o, c, goal->impl);
        int64_t base = mx_fuzz_net(want.cpu_us, goal->startup[0]);
        bool is_slow = mx_proc_is_ok(want.status) && mx_proc_is_ok(got.status) && base >= MX_FUZZ_PERF_REDUCE_MIN_US && (double)mx_fuzz_net(got.cpu_us, goal->startup[goal->impl]) > (double)base * o->ratio;
        mx_proc_run_free(&want);
        mx_proc_run_free(&got);
        if (!is_slow) {
            return false;
        }
    }
    return true;
}

bool mx_fuzz_still_holds(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal) {
    if (goal->mode == MX_FUZZ_MODE_PERF) {
        return mx_fuzz_still_slow(o, c, goal);
    } else {
        return mx_fuzz_still_differs(o, c, goal);
    }
}

void mx_fuzz_reduce(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal) {
    mx_fuzz_reduce_lines(o, c, goal);
    size_t head = c->head;
    size_t show = c->show;
    mx_fuzz_lines_t old = mx_fuzz_case_split(c);
    if (mx_fuzz_still_holds(o, c, goal)) {
        mx_fuzz_lines_free(&old);
        mx_fuzz_reduce_lines(o, c, goal);
    } else {
        mx_fuzz_lines_free(&c->lines);
        c->lines = old;
        c->head = head;
        c->show = show;
    }
}

void mx_fuzz_reduce_lines(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal) {
    size_t *live = mx_proc_grow(NULL, sizeof(size_t) * (c->lines.len + 1));
    size_t parts = 2;
    while (true) {
        size_t n = 0;
        for (size_t i = 0; i < c->lines.len; i++) {
            if (!c->lines.ptr[i].is_dropped && !c->lines.ptr[i].is_fixed) {
                live[n] = i;
                n += 1;
            }
        }
        if (parts > n) {
            parts = n;
        }
        if (n > 0 && mx_fuzz_drop_parts(o, c, goal, live, n, parts)) {
            if (parts > 2) {
                parts -= 1;
            }
        } else if (parts >= n) {
            break;
        } else {
            parts *= 2;
        }
    }
    free(live);
}

bool mx_fuzz_drop_parts(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c, const mx_fuzz_goal_t *goal, const size_t *live, size_t n, size_t parts) {
    bool has_dropped = false;
    size_t size = (n + parts - 1) / parts;
    for (size_t start = 0; start < n; start += size) {
        size_t end = start + size;
        if (end > n) {
            end = n;
        }
        for (size_t i = start; i < end; i++) {
            c->lines.ptr[live[i]].is_dropped = true;
        }
        if (mx_fuzz_still_holds(o, c, goal)) {
            has_dropped = true;
        } else {
            for (size_t i = start; i < end; i++) {
                c->lines.ptr[live[i]].is_dropped = false;
            }
        }
    }
    return has_dropped;
}

size_t mx_fuzz_line_end(const mx_proc_buf_t *b, size_t at) {
    while (at < b->len && b->ptr[at] != '\n') {
        at += 1;
    }
    return at;
}

bool mx_fuzz_is_digit_at(const char *ptr, size_t len, size_t at) {
    return (ptr[at] >= '0' && ptr[at] <= '9') || (ptr[at] == '-' && at + 1 < len && ptr[at + 1] >= '0' && ptr[at + 1] <= '9');
}

void mx_fuzz_mask_digits(mx_proc_buf_t *out, const char *ptr, size_t len) {
    for (size_t at = 0; at < len; at++) {
        if (!mx_fuzz_is_digit_at(ptr, len, at)) {
            mx_proc_buf_add(out, ptr + at, 1);
        } else if (at == 0 || !mx_fuzz_is_digit_at(ptr, len, at - 1)) {
            mx_proc_buf_adds(out, "#");
        }
    }
}

char *mx_fuzz_signature(const mx_proc_run_t *want, const mx_proc_run_t *got, mx_fuzz_verdict_t verdict) {
    mx_proc_buf_t sig = (mx_proc_buf_t) {};
    mx_proc_buf_addf(&sig, "%s ", mx_fuzz_verdict_names[verdict]);
    mx_proc_buf_t a = (mx_proc_buf_t) {};
    mx_proc_buf_t b = (mx_proc_buf_t) {};
    if (verdict == MX_FUZZ_VERDICT_STDOUT) {
        mx_fuzz_normalize(&want->out, &a);
        mx_fuzz_normalize(&got->out, &b);
    } else {
        mx_fuzz_normalize(&want->err, &a);
        mx_fuzz_normalize(&got->err, &b);
    }
    if (verdict == MX_FUZZ_VERDICT_STATUS) {
        mx_proc_status_add(&sig, want->status);
        mx_proc_buf_adds(&sig, " vs ");
        mx_proc_status_add(&sig, got->status);
        mx_proc_buf_adds(&sig, " ");
    }
    mx_fuzz_first_t first = mx_fuzz_first_diff(&a, &b);
    if (first.at < a.len) {
        mx_fuzz_mask_digits(&sig, a.ptr + first.at, first.a_end - first.at);
    }
    mx_proc_buf_adds(&sig, " | ");
    if (first.at < b.len) {
        mx_fuzz_mask_digits(&sig, b.ptr + first.at, first.b_end - first.at);
    }
    mx_proc_buf_free(&a);
    mx_proc_buf_free(&b);
    return mx_proc_buf_take(&sig);
}

bool mx_fuzz_seen_add(mx_fuzz_seen_t *s, char *sig) {
    for (size_t i = 0; i < s->len; i++) {
        if (strcmp(s->ptr[i], sig) == 0) {
            free(sig);
            return false;
        }
    }
    if (s->len == s->cap) {
        s->cap = s->cap * 2 + 16;
        s->ptr = mx_proc_grow(s->ptr, sizeof(char *) * s->cap);
    }
    s->ptr[s->len] = sig;
    s->len += 1;
    return true;
}

void mx_fuzz_seen_free(mx_fuzz_seen_t *s) {
    for (size_t i = 0; i < s->len; i++) {
        free(s->ptr[i]);
    }
    free(s->ptr);
    *s = (mx_fuzz_seen_t) {};
}

void mx_fuzz_print_text(const char *label, const mx_proc_buf_t *b) {
    mx_proc_buf_t n = (mx_proc_buf_t) {};
    mx_fuzz_normalize(b, &n);
    size_t len = n.len;
    if (len > MX_FUZZ_SHOW_MAX) {
        len = MX_FUZZ_SHOW_MAX;
    }
    printf("--- %s (%zu bytes)\n%.*s", label, b->len, (int)len, n.ptr);
    if (len > 0 && n.ptr[len - 1] != '\n') {
        printf("\n");
    }
    if (len < n.len) {
        printf("[...]\n");
    }
    mx_proc_buf_free(&n);
}

mx_fuzz_first_t mx_fuzz_first_diff(const mx_proc_buf_t *a, const mx_proc_buf_t *b) {
    mx_fuzz_first_t first = (mx_fuzz_first_t) { .line = 1, .a_end = mx_fuzz_line_end(a, 0), .b_end = mx_fuzz_line_end(b, 0) };
    while (first.at < a->len && first.at < b->len && first.a_end == first.b_end && memcmp(a->ptr + first.at, b->ptr + first.at, first.a_end - first.at) == 0) {
        first.at = first.a_end + 1;
        first.line += 1;
        first.a_end = mx_fuzz_line_end(a, first.at);
        first.b_end = mx_fuzz_line_end(b, first.at);
    }
    return first;
}

void mx_fuzz_print_first_diff(const char *name_a, const mx_proc_buf_t *raw_a, const char *name_b, const mx_proc_buf_t *raw_b) {
    mx_proc_buf_t a = (mx_proc_buf_t) {};
    mx_proc_buf_t b = (mx_proc_buf_t) {};
    mx_fuzz_normalize(raw_a, &a);
    mx_fuzz_normalize(raw_b, &b);
    mx_fuzz_first_t first = mx_fuzz_first_diff(&a, &b);
    printf("--- first difference at output line %zu\n", first.line);
    if (first.at < a.len) {
        printf("%s: %.*s\n", name_a, (int)(first.a_end - first.at), a.ptr + first.at);
    } else {
        printf("%s: <end>\n", name_a);
    }
    if (first.at < b.len) {
        printf("%s: %.*s\n", name_b, (int)(first.b_end - first.at), b.ptr + first.at);
    } else {
        printf("%s: <end>\n", name_b);
    }
    mx_proc_buf_free(&a);
    mx_proc_buf_free(&b);
}

void mx_fuzz_print_program(const mx_fuzz_case_t *c) {
    mx_proc_buf_t text = (mx_proc_buf_t) {};
    mx_fuzz_case_render(c, &text);
    printf("--- program (%zu bytes)\n%s", text.len, text.ptr);
    mx_proc_buf_free(&text);
}

void mx_fuzz_print_args(const mx_fuzz_case_t *c) {
    mx_proc_buf_t line = (mx_proc_buf_t) {};
    mx_proc_buf_adds(&line, "args:");
    for (size_t i = 0; i < c->args.len; i++) {
        mx_proc_buf_addf(&line, " '%s'", c->args.ptr[i]);
    }
    printf("%s\n", line.ptr);
    mx_proc_buf_free(&line);
}

bool mx_fuzz_has_earlier_twin(const mx_proc_run_t *runs, size_t impl) {
    for (size_t i = 1; i < impl; i++) {
        if (mx_fuzz_compare(&runs[impl], &runs[i]) == MX_FUZZ_VERDICT_SAME) {
            return true;
        }
    }
    return false;
}

void mx_fuzz_report(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *orig, uint64_t seed, const mx_proc_run_t *runs, const mx_fuzz_goal_t *goal, mx_fuzz_tally_t *tally) {
    const char *ref = o->impls.ptr[0].name;
    const char *name = o->impls.ptr[goal->impl].name;
    mx_fuzz_case_t c = mx_fuzz_case_copy(orig);
    mx_fuzz_reduce(o, &c, goal);
    if (c.reps > 0) {
        free(c.lines.ptr[c.show].text);
        c.lines.ptr[c.show].text = strdup(mx_fuzz_show_print);
    }
    mx_proc_run_t want = mx_fuzz_case_run(o, &c, 0);
    mx_proc_run_t got = mx_fuzz_case_run(o, &c, goal->impl);
    mx_fuzz_verdict_t verdict = mx_fuzz_compare(&want, &got);
    if (!mx_fuzz_is_mismatch(verdict)) {
        verdict = goal->verdict;
    }
    if (mx_fuzz_seen_add(&tally->seen, mx_fuzz_signature(&want, &got, verdict))) {
        mx_proc_buf_t line = (mx_proc_buf_t) {};
        mx_proc_buf_addf(&line, "=== seed %" PRIu64 ": %s %s", seed, name, mx_fuzz_verdict_names[verdict]);
        for (size_t i = 1; i < o->impls.len; i++) {
            if (i != goal->impl && mx_fuzz_compare(&runs[goal->impl], &runs[i]) == MX_FUZZ_VERDICT_SAME) {
                mx_proc_buf_addf(&line, ", same as %s", o->impls.ptr[i].name);
            }
        }
        mx_proc_buf_addf(&line, "\n--- %s: ", ref);
        mx_proc_status_add(&line, want.status);
        mx_proc_buf_addf(&line, ", %s: ", name);
        mx_proc_status_add(&line, got.status);
        printf("%s\n", line.ptr);
        mx_proc_buf_free(&line);
        mx_fuzz_print_args(&c);
        mx_fuzz_print_program(&c);
        if (verdict == MX_FUZZ_VERDICT_STDOUT) {
            mx_fuzz_print_first_diff(ref, &want.out, name, &got.out);
            mx_fuzz_print_text(ref, &want.out);
            mx_fuzz_print_text(name, &got.out);
        } else {
            mx_fuzz_print_first_diff(ref, &want.err, name, &got.err);
            mx_fuzz_print_text(ref, &want.err);
            mx_fuzz_print_text(name, &got.err);
        }
        fflush(stdout);
    } else {
        tally->repeats += 1;
    }
    mx_proc_run_free(&want);
    mx_proc_run_free(&got);
    mx_fuzz_case_free(&c);
}

void mx_fuzz_check_runs(const mx_fuzz_opts_t *o, const mx_fuzz_case_t *c, uint64_t seed, const mx_proc_run_t *runs, mx_fuzz_tally_t *tally) {
    for (size_t impl = 1; impl < o->impls.len; impl++) {
        mx_fuzz_verdict_t verdict = mx_fuzz_compare(&runs[0], &runs[impl]);
        if (mx_fuzz_is_mismatch(verdict)) {
            tally->found += 1;
            if (mx_fuzz_has_earlier_twin(runs, impl)) {
                tally->repeats += 1;
            } else {
                mx_fuzz_report(o, c, seed, runs, &(mx_fuzz_goal_t) { .impl = impl, .verdict = verdict, .mode = MX_FUZZ_MODE_DIFF }, tally);
            }
        }
    }
}

mx_fuzz_exit_t mx_fuzz_diff(const mx_fuzz_opts_t *o) {
    mx_fuzz_tally_t tally = (mx_fuzz_tally_t) {};
    size_t skipped = 0;
    size_t unstable = 0;
    mx_proc_run_t *runs = mx_proc_grow(NULL, sizeof(mx_proc_run_t) * o->impls.len);
    for (size_t i = 0; i < o->count; i++) {
        mx_fuzz_case_t c = mx_fuzz_gen_case(o->seed + i, MX_FUZZ_MODE_DIFF);
        for (size_t impl = 0; impl < o->impls.len; impl++) {
            runs[impl] = mx_fuzz_case_run(o, &c, impl);
        }
        if (mx_fuzz_is_skip(&runs[0])) {
            skipped += 1;
        } else if (mx_fuzz_has_mismatch(runs, o->impls.len) && !mx_fuzz_is_stable(o, &c, &runs[0])) {
            unstable += 1;
        } else {
            mx_fuzz_check_runs(o, &c, o->seed + i, runs, &tally);
        }
        for (size_t impl = 0; impl < o->impls.len; impl++) {
            mx_proc_run_free(&runs[impl]);
        }
        mx_fuzz_case_free(&c);
    }
    free(runs);
    printf("cases %zu, skipped %zu, nondeterministic %zu, mismatches %zu (%zu unique, %zu repeats)\n", o->count, skipped, unstable, tally.found, tally.seen.len, tally.repeats);
    mx_fuzz_seen_free(&tally.seen);
    if (tally.found > 0) {
        return MX_FUZZ_EXIT_FOUND;
    } else {
        return MX_FUZZ_EXIT_OK;
    }
}

size_t mx_fuzz_calibrate(const mx_fuzz_opts_t *o, mx_fuzz_case_t *c) {
    size_t reps = 16;
    while (true) {
        mx_fuzz_case_set_reps(c, reps);
        mx_proc_run_t run = mx_fuzz_case_run(o, c, 0);
        bool is_done = !mx_proc_is_ok(run.status) || run.cpu_us >= MX_FUZZ_PERF_TARGET_US || reps >= MX_FUZZ_PERF_REPS_MAX;
        mx_proc_run_free(&run);
        if (is_done) {
            break;
        } else {
            reps *= 4;
        }
    }
    return reps;
}

int64_t mx_fuzz_net(int64_t cpu, int64_t startup) {
    if (cpu > startup) {
        return cpu - startup;
    } else {
        return 1;
    }
}

double mx_fuzz_best_ratio(const mx_proc_times_t *mine, const mx_proc_times_t *base) {
    double best = INFINITY;
    for (size_t rep = 0; rep < mine->len; rep++) {
        if ((double)mine->ptr[rep] / (double)base->ptr[rep] < best) {
            best = (double)mine->ptr[rep] / (double)base->ptr[rep];
        }
    }
    return best;
}

mx_fuzz_exit_t mx_fuzz_perf(const mx_fuzz_opts_t *o) {
    size_t n = o->impls.len;
    mx_fuzz_tally_t tally = (mx_fuzz_tally_t) {};
    size_t nslow = 0;
    int64_t *startup = mx_proc_grow(NULL, sizeof(int64_t) * n);
    mx_proc_geo_t *geos = mx_proc_grow(NULL, sizeof(mx_proc_geo_t) * n);
    mx_proc_times_t *cpu = mx_proc_grow(NULL, sizeof(mx_proc_times_t) * n);
    mx_proc_run_t *first = mx_proc_grow(NULL, sizeof(mx_proc_run_t) * n);
    size_t *order = mx_proc_grow(NULL, sizeof(size_t) * n);
    size_t *slow = mx_proc_grow(NULL, sizeof(size_t) * n);
    mx_proc_args_t stdin_args = (mx_proc_args_t) {};
    mx_proc_args_add(&stdin_args, "-");
    mx_proc_buf_t line = (mx_proc_buf_t) {};
    mx_proc_buf_adds(&line, "startup cpu:");
    for (size_t impl = 0; impl < n; impl++) {
        startup[impl] = mx_proc_startup_us(&o->impls.ptr[impl], &stdin_args, o->reps, o->timeout_us);
        geos[impl] = (mx_proc_geo_t) {};
        mx_proc_buf_addf(&line, "  %s %.2fms", o->impls.ptr[impl].name, (double)startup[impl] / 1000.0);
    }
    printf("%s\n", line.ptr);
    mx_proc_rng_t rng = mx_proc_rng_of(o->seed);
    for (size_t i = 0; i < o->count; i++) {
        uint64_t seed = o->seed + i;
        mx_fuzz_case_t c = mx_fuzz_gen_case(seed, MX_FUZZ_MODE_PERF);
        size_t reps = mx_fuzz_calibrate(o, &c);
        for (size_t impl = 0; impl < n; impl++) {
            cpu[impl] = (mx_proc_times_t) {};
        }
        for (size_t rep = 0; rep < o->reps; rep++) {
            mx_proc_shuffle(&rng, order, n);
            for (size_t k = 0; k < n; k++) {
                mx_proc_run_t run = mx_fuzz_case_run(o, &c, order[k]);
                mx_proc_times_add(&cpu[order[k]], mx_fuzz_net(run.cpu_us, startup[order[k]]));
                if (rep == 0) {
                    first[order[k]] = run;
                } else {
                    mx_proc_run_free(&run);
                }
            }
        }
        size_t ncase_slow = 0;
        line.len = 0;
        mx_proc_buf_addf(&line, "seed %" PRIu64 " reps %zu  %s %.1fms", seed, reps, o->impls.ptr[0].name, (double)mx_proc_median(&cpu[0]) / 1000.0);
        if (!mx_proc_is_ok(first[0].status)) {
            mx_proc_buf_adds(&line, " (fails, not timed)");
        } else {
            for (size_t impl = 1; impl < n; impl++) {
                double ratio = (double)mx_proc_median(&cpu[impl]) / (double)mx_proc_median(&cpu[0]);
                mx_proc_buf_addf(&line, "  %s %.1fms %.2fx", o->impls.ptr[impl].name, (double)mx_proc_median(&cpu[impl]) / 1000.0, ratio);
                if (mx_proc_is_ok(first[impl].status)) {
                    mx_proc_geo_add(&geos[impl], ratio);
                    if (mx_fuzz_best_ratio(&cpu[impl], &cpu[0]) > o->ratio && mx_proc_median(&cpu[0]) >= MX_FUZZ_PERF_NET_MIN_US) {
                        mx_proc_buf_adds(&line, " SLOW");
                        slow[ncase_slow] = impl;
                        ncase_slow += 1;
                    }
                }
            }
        }
        printf("%s\n", line.ptr);
        fflush(stdout);
        mx_fuzz_check_runs(o, &c, seed, first, &tally);
        for (size_t s = 0; s < ncase_slow; s++) {
            mx_fuzz_case_t small = mx_fuzz_case_copy(&c);
            mx_fuzz_reduce(o, &small, &(mx_fuzz_goal_t) { .startup = startup, .impl = slow[s], .mode = MX_FUZZ_MODE_PERF });
            printf("=== seed %" PRIu64 ": %s slower than %s by more than %.2fx (reps %zu)\n", seed, o->impls.ptr[slow[s]].name, o->impls.ptr[0].name, o->ratio, reps);
            mx_fuzz_print_program(&small);
            fflush(stdout);
            mx_fuzz_case_free(&small);
        }
        nslow += ncase_slow;
        for (size_t impl = 0; impl < n; impl++) {
            mx_proc_run_free(&first[impl]);
            mx_proc_times_free(&cpu[impl]);
        }
        mx_fuzz_case_free(&c);
    }
    mx_proc_print_geomean(&o->impls, geos);
    printf("cases %zu, slow %zu, mismatches %zu (%zu unique, %zu repeats)\n", o->count, nslow, tally.found, tally.seen.len, tally.repeats);
    mx_fuzz_seen_free(&tally.seen);
    mx_proc_buf_free(&line);
    mx_proc_args_free(&stdin_args);
    free(startup);
    free(geos);
    free(cpu);
    free(first);
    free(order);
    free(slow);
    if (nslow > 0 || tally.found > 0) {
        return MX_FUZZ_EXIT_FOUND;
    } else {
        return MX_FUZZ_EXIT_OK;
    }
}

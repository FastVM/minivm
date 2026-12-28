
#include "pattern.h"

void mx_pattern_set_add(uint64_t *set, uint8_t c) {
    set[c >> 6] |= UINT64_C(1) << (c & 63);
}

void mx_pattern_set_escape(mx_pattern_cache_t *cache, uint64_t *set, uint8_t cl) {
    int32_t lower = tolower(cl);
    if (!mx_pattern_is_class(lower)) {
        mx_pattern_set_add(set, cl);
    } else {
        uint32_t index = (uint32_t)(lower - 'a');
        uint64_t *cached = cache->sets[index];
        if ((cache->ready & (UINT32_C(1) << index)) == 0) {
            for (size_t w = 0; w < 4; w++) {
                cached[w] = 0;
            }
            for (int32_t c = 0; c < 256; c++) {
                if (mx_pattern_class_test(lower, c)) {
                    mx_pattern_set_add(cached, (uint8_t)c);
                }
            }
            cache->ready |= UINT32_C(1) << index;
        }
        bool is_negated = isupper(cl) != 0;
        for (size_t w = 0; w < 4; w++) {
            if (is_negated) {
                set[w] |= ~cached[w];
            } else {
                set[w] |= cached[w];
            }
        }
    }
}

mx_pattern_set_end_t mx_pattern_set_parse(mx_pattern_cache_t *cache, uint64_t *set, const char *pat, size_t plen, size_t at) {
    bool negate = at + 1 < plen && pat[at + 1] == '^';
    size_t first;
    if (negate) {
        first = at + 2;
    } else {
        first = at + 1;
    }
    size_t close = first;
    do {
        if (close >= plen) {
            return (mx_pattern_set_end_t) { .next = plen, .is_closed = false };
        }
        close += 1;
        if (pat[close - 1] == '%' && close < plen) {
            close += 1;
        }
    } while (close >= plen || pat[close] != ']');
    size_t i = first;
    while (i < close) {
        uint8_t c = (uint8_t)pat[i];
        if (c == '%') {
            mx_pattern_set_escape(cache, set, (uint8_t)pat[i + 1]);
            i += 2;
        } else if (i + 2 < close && pat[i + 1] == '-') {
            for (int32_t r = c; r <= (uint8_t)pat[i + 2]; r++) {
                mx_pattern_set_add(set, (uint8_t)r);
            }
            i += 3;
        } else {
            mx_pattern_set_add(set, c);
            i += 1;
        }
    }
    if (negate) {
        for (size_t w = 0; w < 4; w++) {
            set[w] = ~set[w];
        }
    }
    return (mx_pattern_set_end_t) { .next = close + 1, .is_closed = true };
}

mx_pattern_item_t *mx_pattern_emit(mx_pattern_prog_t *prog, mx_pattern_op_t op) {
    mx_pattern_item_t *item = &prog->items[prog->len];
    prog->len += 1;
    *item = (mx_pattern_item_t) { .op = op };
    return item;
}

void mx_pattern_push(mx_pattern_prog_t *prog, mx_pattern_item_t item) {
    prog->items[prog->len] = item;
    prog->len += 1;
}

void mx_pattern_emit_fail(mx_pattern_prog_t *prog, const char *error, uint8_t arg) {
    mx_pattern_push(prog, (mx_pattern_item_t) { .error = error, .a = arg, .op = MX_PATTERN_OP_FAIL });
}

mx_pattern_rep_t mx_pattern_rep_of(char c) {
    switch (c) {
        case '?': {
            return MX_PATTERN_REP_OPT;
        }
        case '*': {
            return MX_PATTERN_REP_STAR;
        }
        case '+': {
            return MX_PATTERN_REP_PLUS;
        }
        case '-': {
            return MX_PATTERN_REP_LAZY;
        }
        default: {
            return MX_PATTERN_REP_ONE;
        }
    }
}

bool mx_pattern_sets_meet(const uint64_t *a, const uint64_t *b) {
    return ((a[0] & b[0]) | (a[1] & b[1]) | (a[2] & b[2]) | (a[3] & b[3])) != 0;
}

bool mx_pattern_is_possessive(const mx_pattern_prog_t *prog, uint32_t at) {
    uint32_t next = at + 1;
    while (next < prog->len && (prog->items[next].op == MX_PATTERN_OP_OPEN || prog->items[next].op == MX_PATTERN_OP_CLOSE || prog->items[next].op == MX_PATTERN_OP_POSITION)) {
        next += 1;
    }
    if (next >= prog->len) {
        return false;
    } else if (prog->items[next].op == MX_PATTERN_OP_END) {
        return true;
    } else {
        const mx_pattern_item_t *item = &prog->items[next];
        return item->op == MX_PATTERN_OP_ONE && (item->rep == MX_PATTERN_REP_ONE || item->rep == MX_PATTERN_REP_PLUS) && !mx_pattern_sets_meet(prog->items[at].set, item->set);
    }
}

void mx_pattern_compile(mx_pattern_cache_t *cache, mx_pattern_prog_t *prog, const char *pat, size_t plen) {
    if (plen + 1 > MX_PATTERN_ITEMS_INLINE) {
        prog->items = mx_mem_alloc(sizeof(mx_pattern_item_t) * (plen + 1));
    } else {
        prog->items = prog->inline_items;
    }
    prog->len = 0;
    prog->ncap = 0;
    prog->first_byte = -1;
    uint8_t open[MX_PATTERN_MAX_CAPTURES];
    uint32_t nopen = 0;
    bool closed[MX_PATTERN_MAX_CAPTURES];
    size_t p = 0;
    bool is_failed = false;
    while (p < plen && !is_failed) {
        char c = pat[p];
        if (c == '(' && prog->ncap >= MX_PATTERN_MAX_CAPTURES) {
            mx_pattern_emit_fail(prog, "too many captures", 0);
            is_failed = true;
        } else if (c == '(' && p + 1 < plen && pat[p + 1] == ')') {
            mx_pattern_push(prog, (mx_pattern_item_t) { .a = (uint8_t)prog->ncap, .op = MX_PATTERN_OP_POSITION });
            closed[prog->ncap] = true;
            prog->ncap += 1;
            p += 2;
        } else if (c == '(') {
            mx_pattern_push(prog, (mx_pattern_item_t) { .a = (uint8_t)prog->ncap, .op = MX_PATTERN_OP_OPEN });
            closed[prog->ncap] = false;
            open[nopen] = (uint8_t)prog->ncap;
            nopen += 1;
            prog->ncap += 1;
            p += 1;
        } else if (c == ')' && nopen == 0) {
            mx_pattern_emit_fail(prog, "invalid pattern capture", 0);
            is_failed = true;
        } else if (c == ')') {
            nopen -= 1;
            mx_pattern_push(prog, (mx_pattern_item_t) { .a = open[nopen], .op = MX_PATTERN_OP_CLOSE });
            closed[open[nopen]] = true;
            p += 1;
        } else if (c == '$' && p + 1 == plen) {
            mx_pattern_emit(prog, MX_PATTERN_OP_END);
            p += 1;
        } else if (c == '%' && p + 1 < plen && pat[p + 1] == 'b') {
            if (plen - p < 4) {
                mx_pattern_emit_fail(prog, "malformed pattern (missing arguments to '%%b')", 0);
                is_failed = true;
            } else {
                mx_pattern_push(prog, (mx_pattern_item_t) { .a = (uint8_t)pat[p + 2], .b = (uint8_t)pat[p + 3], .op = MX_PATTERN_OP_BALANCE });
                p += 4;
            }
        } else if (c == '%' && p + 1 < plen && pat[p + 1] == 'f') {
            if (p + 2 >= plen || pat[p + 2] != '[') {
                mx_pattern_emit_fail(prog, "missing '[' after '%%f' in pattern", 0);
                is_failed = true;
            } else {
                mx_pattern_item_t *item = mx_pattern_emit(prog, MX_PATTERN_OP_FRONTIER);
                mx_pattern_set_end_t end = mx_pattern_set_parse(cache, item->set, pat, plen, p + 2);
                if (!end.is_closed) {
                    prog->len -= 1;
                    mx_pattern_emit_fail(prog, "malformed pattern (missing ']')", 0);
                    is_failed = true;
                }
                p = end.next;
            }
        } else if (c == '%' && p + 1 < plen && isdigit((uint8_t)pat[p + 1]) != 0) {
            int32_t n = pat[p + 1] - '1';
            if (n < 0 || (uint32_t)n >= prog->ncap || !closed[n]) {
                mx_pattern_emit_fail(prog, "invalid capture index %%%d", (uint8_t)(n + 1));
                is_failed = true;
            } else {
                mx_pattern_push(prog, (mx_pattern_item_t) { .a = (uint8_t)n, .op = MX_PATTERN_OP_BACKREF });
                p += 2;
            }
        } else {
            mx_pattern_item_t *item = mx_pattern_emit(prog, MX_PATTERN_OP_ONE);
            size_t after;
            if (c == '.') {
                for (size_t w = 0; w < 4; w++) {
                    item->set[w] = UINT64_MAX;
                }
                after = p + 1;
            } else if (c == '%' && p + 1 >= plen) {
                prog->len -= 1;
                mx_pattern_emit_fail(prog, "malformed pattern (ends with '%%')", 0);
                is_failed = true;
                after = plen;
            } else if (c == '%') {
                mx_pattern_set_escape(cache, item->set, (uint8_t)pat[p + 1]);
                after = p + 2;
            } else if (c == '[') {
                mx_pattern_set_end_t end = mx_pattern_set_parse(cache, item->set, pat, plen, p);
                if (!end.is_closed) {
                    prog->len -= 1;
                    mx_pattern_emit_fail(prog, "malformed pattern (missing ']')", 0);
                    is_failed = true;
                }
                after = end.next;
            } else {
                mx_pattern_set_add(item->set, (uint8_t)c);
                if (prog->len == 1) {
                    prog->first_byte = (uint8_t)c;
                }
                after = p + 1;
            }
            mx_pattern_rep_t rep;
            if (!is_failed && after < plen) {
                rep = mx_pattern_rep_of(pat[after]);
                item->rep = rep;
            } else {
                rep = MX_PATTERN_REP_ONE;
            }
            if (rep != MX_PATTERN_REP_ONE && rep != MX_PATTERN_REP_PLUS) {
                prog->first_byte = -1;
            }
            if (rep != MX_PATTERN_REP_ONE) {
                p = after + 1;
            } else {
                p = after;
            }
        }
    }
    if (!is_failed) {
        mx_pattern_emit(prog, MX_PATTERN_OP_DONE);
    }
    prog->has_backref = false;
    for (uint32_t i = 0; i < prog->len; i++) {
        mx_pattern_item_t *item = &prog->items[i];
        if (item->op == MX_PATTERN_OP_ONE && (item->rep == MX_PATTERN_REP_STAR || item->rep == MX_PATTERN_REP_PLUS)) {
            item->is_possessive = mx_pattern_is_possessive(prog, i);
        } else if (item->op == MX_PATTERN_OP_BACKREF) {
            prog->has_backref = true;
        }
    }
    uint32_t lead = 0;
    while (lead < prog->len && (prog->items[lead].op == MX_PATTERN_OP_OPEN || prog->items[lead].op == MX_PATTERN_OP_POSITION)) {
        lead += 1;
    }
    if (lead < prog->len && prog->items[lead].op == MX_PATTERN_OP_ONE && (prog->items[lead].rep == MX_PATTERN_REP_ONE || prog->items[lead].rep == MX_PATTERN_REP_PLUS)) {
        prog->lead = (int32_t)lead;
    } else {
        prog->lead = -1;
    }
}

const mx_pattern_prog_t *mx_pattern_prog(mx_pattern_cache_t *cache, mx_pattern_prog_t *own, const char *pat, size_t plen) {
    if (plen >= MX_PATTERN_ITEMS_INLINE) {
        mx_pattern_compile(cache, own, pat, plen);
        return own;
    }
    for (uint32_t i = 0; i < MX_PATTERN_CACHE_WAYS; i++) {
        mx_pattern_cached_t *e = &cache->progs[i];
        if (e->len == plen && e->prog.items != NULL && memcmp(e->pat, pat, plen) == 0) {
            return &e->prog;
        }
    }
    mx_pattern_cached_t *e = NULL;
    for (uint32_t i = 0; i < MX_PATTERN_CACHE_WAYS && e == NULL; i++) {
        mx_pattern_cached_t *c = &cache->progs[(cache->next + i) % MX_PATTERN_CACHE_WAYS];
        if (c->busy == 0) {
            e = c;
        }
    }
    if (e == NULL) {
        mx_pattern_compile(cache, own, pat, plen);
        return own;
    }
    cache->next = (uint32_t)(e - cache->progs + 1) % MX_PATTERN_CACHE_WAYS;
    memcpy(e->pat, pat, plen);
    e->len = plen;
    mx_pattern_compile(cache, &e->prog, pat, plen);
    return &e->prog;
}

void mx_pattern_cache_reset(mx_pattern_cache_t *cache) {
    cache->ready = 0;
    for (uint32_t i = 0; i < MX_PATTERN_CACHE_WAYS; i++) {
        cache->progs[i].len = SIZE_MAX;
    }
}

const mx_pattern_prog_t *mx_pattern_prog_hold(mx_pattern_cache_t *cache, mx_pattern_prog_t *own, const char *pat, size_t plen) {
    const mx_pattern_prog_t *prog = mx_pattern_prog(cache, own, pat, plen);
    if (prog != own) {
        mx_pattern_cached_of(cache, prog)->busy += 1;
    }
    return prog;
}

void mx_pattern_prog_release(mx_pattern_cache_t *cache, const mx_pattern_prog_t *prog) {
    mx_pattern_cached_of(cache, prog)->busy -= 1;
}

mx_pattern_cached_t *mx_pattern_cached_of(mx_pattern_cache_t *cache, const mx_pattern_prog_t *prog) {
    size_t i = ((uintptr_t)prog - (uintptr_t)&cache->progs[0].prog) / sizeof(mx_pattern_cached_t);
    return &cache->progs[i];
}

void mx_pattern_prog_free(mx_pattern_prog_t *prog) {
    if (prog->items != prog->inline_items) {
        mx_mem_free(prog->items);
    }
}

uint32_t mx_pattern_save(mx_pattern_run_t *r, uint32_t nundo, uint32_t idx) {
    r->undos[nundo] = (mx_pattern_undo_t) { .saved = r->caps[idx], .idx = idx };
    return nundo + 1;
}

int64_t mx_pattern_exec(mx_pattern_run_t *r, size_t start) {
    const mx_pattern_item_t *items = r->prog->items;
    const uint8_t *src = r->src;
    size_t len = r->len;
    uint32_t nchoice = 0;
    uint32_t nundo = 0;
    uint32_t i = 0;
    size_t s = start;
    while (true) {
        const mx_pattern_item_t *item = &items[i];
        bool ok = true;
        switch (item->op) {
            case MX_PATTERN_OP_ONE: {
                switch (item->rep) {
                    case MX_PATTERN_REP_ONE: {
                        ok = s < len && mx_pattern_set_has(item->set, src[s]);
                        s += 1;
                        break;
                    }
                    case MX_PATTERN_REP_OPT: {
                        if (s < len && mx_pattern_set_has(item->set, src[s])) {
                            r->choices[nchoice] = (mx_pattern_choice_t) {
                                .item = i,
                                .at = (uint32_t)s,
                                .undo = nundo,
                                .kind = MX_PATTERN_CHOICE_SKIP,
                            };
                            nchoice += 1;
                            s += 1;
                        }
                        break;
                    }
                    case MX_PATTERN_REP_STAR:
                    case MX_PATTERN_REP_PLUS: {
                        size_t lo;
                        if (item->rep == MX_PATTERN_REP_PLUS) {
                            lo = s + 1;
                        } else {
                            lo = s;
                        }
                        while (s < len && mx_pattern_set_has(item->set, src[s])) {
                            s += 1;
                        }
                        ok = s >= lo;
                        if (s > lo && !item->is_possessive) {
                            r->choices[nchoice] = (mx_pattern_choice_t) {
                                .item = i,
                                .lo = (uint32_t)lo,
                                .at = (uint32_t)s,
                                .undo = nundo,
                                .kind = MX_PATTERN_CHOICE_GREEDY,
                            };
                            nchoice += 1;
                        }
                        break;
                    }
                    default: {
                        r->choices[nchoice] = (mx_pattern_choice_t) {
                            .item = i,
                            .at = (uint32_t)s,
                            .undo = nundo,
                            .kind = MX_PATTERN_CHOICE_LAZY,
                        };
                        nchoice += 1;
                        break;
                    }
                }
                break;
            }
            case MX_PATTERN_OP_OPEN: {
                nundo = mx_pattern_save(r, nundo, item->a);
                r->caps[item->a] = (mx_pattern_capture_t) { .start = (uint32_t)s };
                break;
            }
            case MX_PATTERN_OP_POSITION: {
                nundo = mx_pattern_save(r, nundo, item->a);
                r->caps[item->a] = (mx_pattern_capture_t) { .start = (uint32_t)s, .is_position = true, .is_closed = true };
                break;
            }
            case MX_PATTERN_OP_CLOSE: {
                nundo = mx_pattern_save(r, nundo, item->a);
                uint32_t start = r->caps[item->a].start;
                r->caps[item->a] = (mx_pattern_capture_t) {
                    .start = start,
                    .len = (uint32_t)s - start,
                    .is_position = r->caps[item->a].is_position,
                    .is_closed = true,
                };
                break;
            }
            case MX_PATTERN_OP_BACKREF: {
                const mx_pattern_capture_t *cap = &r->caps[item->a];
                ok = !cap->is_position && len - s >= cap->len && memcmp(src + cap->start, src + s, cap->len) == 0;
                s += cap->len;
                break;
            }
            case MX_PATTERN_OP_BALANCE: {
                if (s < len && src[s] == item->a) {
                    uint32_t depth = 1;
                    bool is_balanced = false;
                    size_t at = s + 1;
                    while (at < len && !is_balanced) {
                        if (src[at] == item->b) {
                            depth -= 1;
                            is_balanced = depth == 0;
                        } else if (src[at] == item->a) {
                            depth += 1;
                        }
                        at += 1;
                    }
                    ok = is_balanced;
                    s = at;
                } else {
                    ok = false;
                }
                break;
            }
            case MX_PATTERN_OP_FRONTIER: {
                uint8_t before;
                if (s > 0) {
                    before = src[s - 1];
                } else {
                    before = 0;
                }
                uint8_t here;
                if (s < len) {
                    here = src[s];
                } else {
                    here = 0;
                }
                ok = !mx_pattern_set_has(item->set, before) && mx_pattern_set_has(item->set, here);
                break;
            }
            case MX_PATTERN_OP_END: {
                ok = s == len;
                break;
            }
            case MX_PATTERN_OP_FAIL: {
                r->error = item->error;
                r->error_arg = item->a;
                return -1;
            }
            default: {
                return (int64_t)s;
            }
        }
        if (nchoice + nundo > MX_PATTERN_MAX_DEPTH) {
            r->error = "pattern too complex";
            return -1;
        }
        i += 1;
        while (!ok) {
            if (nchoice == 0) {
                return -1;
            }
            mx_pattern_choice_t *top = &r->choices[nchoice - 1];
            while (nundo > top->undo) {
                nundo -= 1;
                r->caps[r->undos[nundo].idx] = r->undos[nundo].saved;
            }
            const uint64_t *set = items[top->item].set;
            switch (top->kind) {
                case MX_PATTERN_CHOICE_SKIP: {
                    s = top->at;
                    nchoice -= 1;
                    ok = true;
                    break;
                }
                case MX_PATTERN_CHOICE_GREEDY: {
                    top->at -= 1;
                    s = top->at;
                    if (top->at == top->lo) {
                        nchoice -= 1;
                    }
                    ok = true;
                    break;
                }
                default: {
                    if (top->at < len && mx_pattern_set_has(set, src[top->at])) {
                        top->at += 1;
                        s = top->at;
                        ok = true;
                    } else {
                        nchoice -= 1;
                    }
                    break;
                }
            }
            i = top->item + 1;
        }
    }
}

bool mx_pattern_can_skip_run(const mx_pattern_prog_t *prog, bool anchored) {
    if (anchored || prog->lead < 0 || prog->has_backref) {
        return false;
    } else {
        const mx_pattern_item_t *lead = &prog->items[prog->lead];
        return lead->rep == MX_PATTERN_REP_PLUS && lead->is_possessive;
    }
}

bool mx_pattern_is_run(const mx_pattern_prog_t *prog) {
    return prog->len == 2 && prog->items[0].op == MX_PATTERN_OP_ONE && prog->items[0].rep == MX_PATTERN_REP_PLUS && prog->items[1].op == MX_PATTERN_OP_DONE;
}

mx_pattern_result_t mx_pattern_search_run(mx_pattern_captures_t *scratch, const uint64_t *set, const char *src, size_t len, size_t at) {
    while (at < len && !mx_pattern_set_has(set, (uint8_t)src[at])) {
        at += 1;
    }
    size_t stop = at;
    while (stop < len && mx_pattern_set_has(set, (uint8_t)src[stop])) {
        stop += 1;
    }
    if (stop == at) {
        return (mx_pattern_result_t) { .status = MX_PATTERN_NOMATCH };
    } else {
        return (mx_pattern_result_t) {
            .status = MX_PATTERN_MATCHED,
            .match = (mx_pattern_match_t) { .captures = scratch->at, .start = (uint32_t)at, .stop = (uint32_t)stop },
        };
    }
}

mx_pattern_result_t mx_pattern_search(mx_pattern_captures_t *scratch, const mx_pattern_prog_t *prog, const char *src, size_t src_len, size_t init, bool anchored) {
    if (!anchored && mx_pattern_is_run(prog)) {
        return mx_pattern_search_run(scratch, prog->items[0].set, src, src_len, init);
    } else if (!anchored && prog->lead >= 0 && prog->first_byte < 0) {
        const uint64_t *set = prog->items[prog->lead].set;
        size_t at = init;
        while (at < src_len && !mx_pattern_set_has(set, (uint8_t)src[at])) {
            at += 1;
        }
        if (at >= src_len) {
            return (mx_pattern_result_t) { .status = MX_PATTERN_NOMATCH };
        } else {
            return mx_pattern_search_full(scratch, prog, src, src_len, at, anchored);
        }
    } else {
        return mx_pattern_search_full(scratch, prog, src, src_len, init, anchored);
    }
}

mx_pattern_result_t mx_pattern_search_full(mx_pattern_captures_t *scratch, const mx_pattern_prog_t *prog, const char *src, size_t src_len, size_t init, bool anchored) {
    mx_pattern_choice_t choices_buf[MX_PATTERN_ITEMS_INLINE];
    mx_pattern_undo_t undos_buf[MX_PATTERN_ITEMS_INLINE];
    mx_pattern_choice_t *choices;
    mx_pattern_undo_t *undos;
    if (prog->len > MX_PATTERN_ITEMS_INLINE) {
        choices = mx_mem_alloc(sizeof(mx_pattern_choice_t) * prog->len);
        undos = mx_mem_alloc(sizeof(mx_pattern_undo_t) * prog->len);
    } else {
        choices = choices_buf;
        undos = undos_buf;
    }
    mx_pattern_run_t r = (mx_pattern_run_t) {
        .prog = prog,
        .src = (const uint8_t *)src,
        .len = src_len,
        .caps = scratch->at,
        .choices = choices,
        .undos = undos,
    };
    mx_pattern_result_t res = (mx_pattern_result_t) { .status = MX_PATTERN_NOMATCH };
    const uint64_t *first_set;
    if (prog->lead >= 0 && !anchored) {
        first_set = prog->items[prog->lead].set;
    } else {
        first_set = NULL;
    }
    size_t s = init;
    bool is_searching = true;
    while (is_searching) {
        if (prog->first_byte >= 0 && !anchored && s < src_len) {
            const char *hit = memchr(src + s, prog->first_byte, src_len - s);
            if (hit == NULL) {
                s = src_len;
            } else {
                s = (size_t)(hit - src);
            }
        } else if (first_set != NULL && !anchored) {
            while (s < src_len && !mx_pattern_set_has(first_set, (uint8_t)src[s])) {
                s += 1;
            }
        }
        int64_t stop;
        if (first_set != NULL && s >= src_len) {
            stop = -1;
        } else {
            stop = mx_pattern_exec(&r, s);
        }
        if (r.error != NULL) {
            snprintf(scratch->error, MX_PATTERN_ERROR_CAP, r.error, r.error_arg);
            res = (mx_pattern_result_t) { .status = MX_PATTERN_ERROR, .error = scratch->error };
            is_searching = false;
        } else if (stop >= 0) {
            bool is_unfinished = false;
            for (uint32_t c = 0; c < prog->ncap; c++) {
                is_unfinished = is_unfinished || !scratch->at[c].is_closed;
            }
            res = (mx_pattern_result_t) {
                .status = MX_PATTERN_MATCHED,
                .match = (mx_pattern_match_t) {
                    .captures = scratch->at,
                    .start = (uint32_t)s,
                    .stop = (uint32_t)stop,
                    .len = prog->ncap,
                    .is_unfinished = is_unfinished,
                },
            };
            is_searching = false;
        } else if (mx_pattern_can_skip_run(prog, anchored) && s < src_len && mx_pattern_set_has(first_set, (uint8_t)src[s])) {
            while (s < src_len && mx_pattern_set_has(first_set, (uint8_t)src[s])) {
                s += 1;
            }
            is_searching = s < src_len;
        } else {
            is_searching = !anchored && s < src_len;
            s += 1;
        }
    }
    if (r.choices != choices_buf) {
        mx_mem_free(r.choices);
        mx_mem_free(r.undos);
    }
    return res;
}

mx_pattern_result_t mx_pattern_match_from(mx_pattern_cache_t *cache, mx_pattern_captures_t *scratch, const char *src, size_t src_len, const char *pat, size_t pat_len, size_t init, bool anchored) {
    mx_pattern_prog_t own;
    const mx_pattern_prog_t *prog;
    if (anchored) {
        prog = mx_pattern_prog(cache, &own, pat + 1, pat_len - 1);
    } else {
        prog = mx_pattern_prog(cache, &own, pat, pat_len);
    }
    mx_pattern_result_t res = mx_pattern_search(scratch, prog, src, src_len, init, anchored);
    if (prog == &own) {
        mx_pattern_prog_free(&own);
    }
    return res;
}

mx_pattern_result_t mx_pattern_match(mx_pattern_cache_t *cache, mx_pattern_captures_t *scratch, const char *src, size_t src_len, const char *pat, size_t pat_len, size_t init) {
    return mx_pattern_match_from(cache, scratch, src, src_len, pat, pat_len, init, pat_len > 0 && pat[0] == '^');
}

mx_pattern_result_t mx_pattern_match_unanchored(mx_pattern_cache_t *cache, mx_pattern_captures_t *scratch, const char *src, size_t src_len, const char *pat, size_t pat_len, size_t init) {
    return mx_pattern_match_from(cache, scratch, src, src_len, pat, pat_len, init, false);
}

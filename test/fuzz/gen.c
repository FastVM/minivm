
#include "fuzz.h"

const char *const mx_fuzz_int_lits[MX_FUZZ_INT_LITS] = { "0", "1", "2", "3", "-1", "-2", "7", "10", "16", "63", "64", "255", "-128", "1000", "math.maxinteger", "math.mininteger", "0x7fffffffffffffff", "0xff", "0x10", "(1 << 62)", "((1 << 53) + 1)" };
const char *const mx_fuzz_float_lits[MX_FUZZ_FLOAT_LITS] = { "0.5", "1.5", "-2.25", "0.1", "1e300", "-1e-300", "3.0", "-0.0", "(1 / 0)", "(-1 / 0)", "(0 / 0)", "2^53", "1e15", "123.456", "math.pi", "math.huge", "1e100", "-7.75", "0x1p4", "2^63" };
const char *const mx_fuzz_str_lits[MX_FUZZ_STR_LITS] = { "'10'", "'0x10'", "' 5 '", "'1e2'", "'abc'", "''", "'%d'", "'a.b'", "'-3'", "'0x7fffffffffffffff'", "'9223372036854775808'", "'1.5'", "' '", "'nan'", "'inf'", "'(x)'", "'a,b,,c'" };
const char *const mx_fuzz_int_ops[MX_FUZZ_INT_OPS] = { "+", "-", "*", "//", "%", "&", "|", "~", "<<", ">>" };
const char *const mx_fuzz_float_ops[MX_FUZZ_FLOAT_OPS] = { "+", "-", "*", "/", "^", "%", "//" };
const char *const mx_fuzz_cmp_ops[MX_FUZZ_CMP_OPS] = { "<", "<=", ">", ">=" };
const char *const mx_fuzz_math_unary[MX_FUZZ_MATH_UNARY] = { "math.sqrt", "math.sin", "math.cos", "math.exp", "math.log", "math.floor", "math.ceil", "math.abs" };
const char *const mx_fuzz_str_unary[MX_FUZZ_STR_UNARY] = { "string.upper", "string.lower", "string.reverse" };
const char *const mx_fuzz_pat_atoms[MX_FUZZ_PAT_ATOMS] = { "a", "b", "x", "1", " ", ".", "%a", "%d", "%s", "%w", "%p", "%x", "%l", "%u", "%c", "[abc]", "[^0-9]", "[a-z]", "[%d.]", "%%", "%.", "%b()", "%f[%w]", "%1", "[a", "%" };
const char *const mx_fuzz_pat_quants[MX_FUZZ_PAT_QUANTS] = { "", "", "", "*", "+", "-", "?" };
const char *const mx_fuzz_repls[MX_FUZZ_REPLS] = { "x", "%1", "%0", "%%", "<%1>", "", "%2", "%" };
const char *const mx_fuzz_events[MX_FUZZ_EVENTS] = { "__index", "__newindex", "__add", "__sub", "__mul", "__div", "__mod", "__idiv", "__band", "__shl", "__unm", "__eq", "__lt", "__le", "__concat", "__len", "__call", "__tostring", "__close" };
const char *const mx_fuzz_bases[MX_FUZZ_BASES] = { "2", "8", "10", "16", "36", "1", "37" };
const char *const mx_fuzz_script_args[MX_FUZZ_SCRIPT_ARGS] = { "a", "1", "-x", "--", "", "two words", "-e" };
const char *const mx_fuzz_object_pairs[MX_FUZZ_OBJECT_PAIRS] = {
    "return N(p.x + q.x, p.y + q.y)",
    "return setmetatable({x = p.x - q.y, y = q.x}, M)",
    "local o = {x = p.x}; o.y = q.y; return setmetatable(o, M)",
    "local o = N(q.x, p.y); if p.x < q.x then o.x = p.y end; return o",
    "if p.x == q.x then return p end; return N(q.y, p.x - 1)",
};
const char *const mx_fuzz_object_scales[MX_FUZZ_OBJECT_SCALES] = {
    "return N(p.x * q, p.y)",
    "return setmetatable({x = p.y, y = p.x * q}, M)",
    "return N(p.x + q, p:sum())",
};
const char *const mx_fuzz_object_steps[MX_FUZZ_OBJECT_STEPS] = {
    "a = a + b",
    "b = b - a",
    "a = a * 2",
    "b = b * k",
    "a = a + b * 1",
    "a, b = b, a",
    "local t = a - b; s = s + t.x",
    "local t = a * k; a = t + b; s = s + t.y",
    "local t = {x = k, y = s}; s = t.x + t.y",
    "local t = {x = k, y = 1}; t.x = t.y; s = s + t.x",
    "local t, u = {x = k}, {x = 2}; t.x = u.x; u.x = k; s = s + t.x * u.x",
    "local t = {x = k, y = 2}; if k % 3 == 0 then t.x = s end; s = s + t.x",
    "local t = {x = k, y = 2}; if k % 5 == 0 then last = t end; s = s + t.y",
    "local t = {x = k}; t.z = s; s = s + t.x + (t.y or 1)",
    "local t = N(k, s); s = s + t:sum()",
    "local t = N(k, 1); local u = t; u.x = 7; s = s + t.x",
    "if a == b then s = s + 1 end",
    "if a < b then s = s + 2 end",
    "if a <= b * 1 then s = s + 3 else s = s - 1 end",
    "s = s + #a + #(a + b)",
    "s = s + (-b).x",
    "s = s + a.k + b:sum()",
    "last = a + b",
    "if k == 17 then a = N(0.5, k) end",
    "if k == 23 then P.k = 2.5 end",
    "if k == 29 then M.__add = M.__sub end",
    "if k == 31 then b.x = '4' end",
    "local t = {N(k, 2), setmetatable({x = s, y = 3}, M)}; s = s + t[1].x + t[2].y",
    "local t, u = select(1, setmetatable({x = k, y = 1}, M)); s = s + t.x; last = u or last",
    "local t = {x = k, y = {x = 1, y = s}}; s = s + t.y.x + t.x",
    "local t = {x = k, y = 1}; local function f() t.y = t.y + 1; return t.x end; s = s + f() + t.y",
    "local t = k % 2 == 0 and a or {x = k, y = 1}; s = s + t.x",
    "local t = {x = k, y = 1}; while t.x > k - 3 do t.x = t.x - 1 end; s = s + t.x",
    "local t = {x = k, y = 1}; for i = 1, 3 do t = {x = t.y, y = t.x + i} end; s = s + t.x",
    "local ok, t = pcall(N, k, s); s = s + t.x",
    "local t = setmetatable({x = k, y = 1}, k % 4 == 0 and P or M); s = s + t.k",
    "local t = {x = k, y = 1}; t.x = nil; for _, v in pairs(t) do s = s + v end",
    "s = s + (a - b):sum() + (a * 1).x",
    "s = s + a.zero",
    "if a.off == false then s = s + 1 end",
    "if b.none == nil then s = s + 1 end",
    "if a.zero then s = s + 2 end",
    "b = a",
    "last = a",
    "local c = a + b; a = c; b = c",
    "local c = a; a = a + b; if rawequal(c, last) then s = s + 1 end",
    "if rawequal(a, b) then s = s + 5 end",
    "a.x = a.x + 1",
    "local c = b; c.y = k",
    "if k % 4 == 0 then a, b = a + b, a end",
    "if k % 3 == 0 then a = N(k, s) end",
    "if k % 7 == 0 then b = a else b = b * 1 end",
    "local c = a; for i = 1, 3 do c = c + b end; s = s + c.x",
    "if k == 19 then P.zero = 0.5 end",
    "local t = {x = k, y = 1, z = s}; s = t.z + t.x",
    "local t = {x = k, y = 2, z = 3}; t.w = s; s = s + t.w + t.z - t.w",
    "local t = {x = k, y = 2, z = s}; if k % 5 == 0 then last = t end; s = s + t.y",
    "local t = setmetatable({x = k, y = 2, z = 1}, M); a = t + b; s = s + t.z",
    "local t = {x = k, y = nil, z = 4}; s = s + t.z + (t.y or 2)",
    "local t = {x = k, y = 1, z = 2}; t.y = nil; for _, v in pairs(t) do s = s + v end",
    "s = s + (a.z or 3)",
    "local t = {x = a, y = b, z = k}; b = t.x; s = s + t.z",
};
const char *const mx_fuzz_array_loops[MX_FUZZ_ARRAY_LOOPS] = {
    "for j = 1, n do",
    "for j = 1, n do",
    "for j = 2, n - 1 do",
    "for j = n, 1, -1 do",
    "for j = i, n do",
    "for j = 1, i do",
    "for j = 1, 8 do",
    "for j = 0, n do",
    "for j = 1, n + 1 do",
    "for j = 1, n, 2 do",
    "for j = math.maxinteger - 6, math.maxinteger do",
    "local j = 0; while j < n do j = j + 1",
};
const char *const mx_fuzz_array_indexes[MX_FUZZ_ARRAY_INDEXES] = {
    "j", "j", "i", "j - 1", "j + 1", "n - j + 1", "i + j", "i + j - 1", "j - i", "(x & 7) + 1", "x % n + 1", "j * 2", "c", "c + j", "3", "n + 1",
};
const char *const mx_fuzz_array_values[MX_FUZZ_ARRAY_VALUES] = {
    "x", "x + y", "x - y", "x * 3", "x * y", "x & 0xffffffff", "x ~ y", "x | y", "~x & y", "x << 3", "x >> 5", "x >> c", "y << (j & 31)", "1 << j", "x // 7", "x % 10", "x // -3", "y % (j | 1)", "x // y", "-x", "math.abs(y)", "math.max(x, y)", "math.min(x, 50)", "((x >> 7) | (x << 25)) & 0xffffffff", "(((x & 0xffffffff) >> 11) | ((x & 0xffffffff) << 21)) ~ y", "i * w + j",
};
const char *const mx_fuzz_array_steps[MX_FUZZ_ARRAY_STEPS] = {
    "if x < y then y = x end",
    "if x > y then c = c + 1 end",
    "if j == 5 then x = 0 end",
    "if x % 3 == 0 then y = y + 1 else x = x - 1 end",
    "c = c + 1",
    "O.x = O.x + 1",
    "x = x + O.x",
    "O.y = O.y + 0.5",
    "f = f * 0.5 + O.y",
    "f = f + x",
    "f = f - (F[j] or 1.5)",
    "F[j] = f",
    "if F[j] and F[j] < f then f = F[j] end",
    "f = math.sqrt(f * f + 1)",
    "x, y = y, x",
    "u = u + x",
    "x = x ~ u",
    "x = x + (string.byte(T, j) or 1)",
    "x = x + #T + #A",
    "if x == 77 then break end",
    "if i == 9 and j == 3 then A[2] = 0.5 end",
    "if i == 11 and j == 2 then A[4] = 'z' end",
    "if i == 13 and j == 4 then A[#A] = nil end",
    "if i == 7 and j == 1 then A = {5, 4, 3, 2, 1} end",
    "if i == 15 and j == 6 then O.x = 1.5 end",
    "if i == 6 and j == 2 then O = {y = 2.0, x = 3} end",
    "if i == 10 and j == 5 then n = n + 2 end",
    "if i == 12 and j == 3 then setmetatable(A, {__index = function(_, k) return k end}) end",
};
const char mx_fuzz_show_print[] = "local function show(...) local n = select('#', ...); local t = {}; for i = 1, n do local v = select(i, ...); local k = type(v); if k == 'string' or k == 'number' or k == 'boolean' or k == 'nil' then t[i] = tostring(v) else t[i] = k end end; print(n, table.concat(t, ' ')) end";
const char mx_fuzz_show_sum[] = "local function show(...) local n = select('#', ...); acc = acc + n; for i = 1, n do local v = select(i, ...); if math.type(v) == 'integer' then acc = acc ~ v elseif type(v) == 'string' then acc = acc + #v end end end";
const char mx_fuzz_alphabet[] = "abcxyz019 _%.-()[]";
const char mx_fuzz_mutations[] = "()[]{}=.,;'\"\\ \n-+*/%#<>~:0123456789abcdefghijklmnopqrstuvwxyz";

const mx_fuzz_spec_t mx_fuzz_specs[MX_FUZZ_SPECS] = {
    { .text = "%d", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%5d", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%-5d", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%05d", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%+d", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%i", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%x", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%X", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%#x", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%o", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%c", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%s", .type = MX_FUZZ_TYPE_STR, .has_arg = true },
    { .text = "%10s", .type = MX_FUZZ_TYPE_STR, .has_arg = true },
    { .text = "%-3s", .type = MX_FUZZ_TYPE_STR, .has_arg = true },
    { .text = "%.2s", .type = MX_FUZZ_TYPE_STR, .has_arg = true },
    { .text = "%q", .type = MX_FUZZ_TYPE_STR, .has_arg = true },
    { .text = "%q", .type = MX_FUZZ_TYPE_INT, .has_arg = true },
    { .text = "%q", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%f", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%5.2f", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%.20f", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%g", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%.3g", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%e", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%.1e", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%a", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%d", .type = MX_FUZZ_TYPE_FLOAT, .has_arg = true },
    { .text = "%%", .type = MX_FUZZ_TYPE_ANY, .has_arg = false },
    { .text = "%y", .type = MX_FUZZ_TYPE_ANY, .has_arg = false },
};

const mx_fuzz_opt_t mx_fuzz_cli_opts[MX_FUZZ_CLI_OPTS] = {
    { .flag = "-W", .value = NULL },
    { .flag = "-E", .value = NULL },
    { .flag = "-e", .value = "x = 5" },
    { .flag = "-e", .value = "print('from e')" },
    { .flag = "-e", .value = "print(1" },
    { .flag = "-e", .value = "error('boom')" },
    { .flag = "-e", .value = "print(...)" },
    { .flag = "-eprint(2)", .value = NULL },
    { .flag = "-l", .value = "string" },
    { .flag = "-lstring", .value = NULL },
    { .flag = "-l", .value = "s=string" },
    { .flag = "-l", .value = "nosuchmod" },
};

const mx_fuzz_global_t mx_fuzz_globals[MX_FUZZ_GLOBALS] = {
    { .prefix = "i", .id = 1, .type = MX_FUZZ_TYPE_INT },
    { .prefix = "i", .id = 2, .type = MX_FUZZ_TYPE_INT },
    { .prefix = "f", .id = 1, .type = MX_FUZZ_TYPE_FLOAT },
    { .prefix = "f", .id = 2, .type = MX_FUZZ_TYPE_FLOAT },
    { .prefix = "s", .id = 1, .type = MX_FUZZ_TYPE_STR },
    { .prefix = "s", .id = 2, .type = MX_FUZZ_TYPE_STR },
    { .prefix = "b", .id = 1, .type = MX_FUZZ_TYPE_BOOL },
    { .prefix = "t", .id = 1, .type = MX_FUZZ_TYPE_TABLE },
    { .prefix = "t", .id = 2, .type = MX_FUZZ_TYPE_TABLE },
    { .prefix = "a", .id = 1, .type = MX_FUZZ_TYPE_ANY },
    { .prefix = "a", .id = 2, .type = MX_FUZZ_TYPE_ANY },
};

size_t mx_fuzz_pick(mx_fuzz_gen_t *g, size_t n) {
    return mx_proc_pick(&g->rng, n);
}

bool mx_fuzz_chance(mx_fuzz_gen_t *g, size_t percent) {
    return mx_fuzz_pick(g, 100) < percent;
}

const char *mx_fuzz_oneof(mx_fuzz_gen_t *g, const char *const *list, size_t n) {
    return list[mx_fuzz_pick(g, n)];
}

char mx_fuzz_onechar(mx_fuzz_gen_t *g, const char *chars) {
    return chars[mx_fuzz_pick(g, strlen(chars))];
}

void mx_fuzz_put(mx_fuzz_gen_t *g, const char *s) {
    mx_proc_buf_adds(&g->out, s);
}

void mx_fuzz_putf(mx_fuzz_gen_t *g, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    mx_proc_buf_vaddf(&g->out, fmt, ap);
    va_end(ap);
}

void mx_fuzz_put_quoted(mx_fuzz_gen_t *g, const char *s, size_t len) {
    mx_fuzz_put(g, "'");
    for (size_t i = 0; i < len; i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == '\'' || c == '\\') {
            mx_fuzz_putf(g, "\\%c", c);
        } else if (c < 32 || c >= 127) {
            mx_fuzz_putf(g, "\\%03u", (unsigned)c);
        } else {
            mx_fuzz_putf(g, "%c", c);
        }
    }
    mx_fuzz_put(g, "'");
}

size_t mx_fuzz_fresh(mx_fuzz_gen_t *g) {
    g->fresh += 1;
    return g->fresh;
}

void mx_fuzz_var_push(mx_fuzz_gen_t *g, const char *prefix, size_t id, mx_fuzz_type_t type, bool is_const) {
    if (g->vars.len == g->vars.cap) {
        g->vars.cap = g->vars.cap * 2 + 16;
        g->vars.ptr = mx_proc_grow(g->vars.ptr, sizeof(mx_fuzz_var_t) * g->vars.cap);
    }
    mx_fuzz_var_t *v = &g->vars.ptr[g->vars.len];
    *v = (mx_fuzz_var_t) { .type = type, .is_const = is_const };
    snprintf(v->name, sizeof(v->name), "%s%zu", prefix, id);
    g->vars.len += 1;
}

bool mx_fuzz_var_fits(const mx_fuzz_var_t *v, mx_fuzz_type_t type, bool is_mutable) {
    return (type == MX_FUZZ_TYPE_ANY || v->type == type) && (!is_mutable || !v->is_const);
}

mx_fuzz_var_t *mx_fuzz_var_find(mx_fuzz_gen_t *g, mx_fuzz_type_t type, bool is_mutable) {
    size_t n = 0;
    for (size_t i = 0; i < g->vars.len; i++) {
        if (mx_fuzz_var_fits(&g->vars.ptr[i], type, is_mutable)) {
            n += 1;
        }
    }
    if (n == 0) {
        return NULL;
    } else {
        size_t want = mx_fuzz_pick(g, n);
        for (size_t i = 0; i < g->vars.len; i++) {
            if (mx_fuzz_var_fits(&g->vars.ptr[i], type, is_mutable)) {
                if (want == 0) {
                    return &g->vars.ptr[i];
                } else {
                    want -= 1;
                }
            }
        }
        return NULL;
    }
}

mx_fuzz_type_t mx_fuzz_gen_scalar_type(mx_fuzz_gen_t *g) {
    return (mx_fuzz_type_t)mx_fuzz_pick(g, MX_FUZZ_TYPE_BOOL + 1);
}

void mx_fuzz_gen_literal(mx_fuzz_gen_t *g, mx_fuzz_type_t type) {
    switch (type) {
        case MX_FUZZ_TYPE_INT: {
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, mx_fuzz_oneof(g, mx_fuzz_int_lits, MX_FUZZ_INT_LITS));
            } else {
                mx_fuzz_putf(g, "%d", (int32_t)mx_fuzz_pick(g, 41) - 20);
            }
            break;
        }
        case MX_FUZZ_TYPE_FLOAT: {
            if (mx_fuzz_chance(g, 60)) {
                mx_fuzz_put(g, mx_fuzz_oneof(g, mx_fuzz_float_lits, MX_FUZZ_FLOAT_LITS));
            } else {
                mx_fuzz_putf(g, "%zu.%zu", mx_fuzz_pick(g, 20), mx_fuzz_pick(g, 100));
            }
            break;
        }
        case MX_FUZZ_TYPE_STR: {
            if (mx_fuzz_chance(g, 40)) {
                mx_fuzz_put(g, mx_fuzz_oneof(g, mx_fuzz_str_lits, MX_FUZZ_STR_LITS));
            } else {
                char s[8];
                size_t n = mx_fuzz_pick(g, 7);
                for (size_t i = 0; i < n; i++) {
                    s[i] = mx_fuzz_onechar(g, mx_fuzz_alphabet);
                }
                mx_fuzz_put_quoted(g, s, n);
            }
            break;
        }
        case MX_FUZZ_TYPE_BOOL: {
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "true");
            } else {
                mx_fuzz_put(g, "false");
            }
            break;
        }
        case MX_FUZZ_TYPE_TABLE: {
            mx_fuzz_gen_table(g, 0);
            break;
        }
        default: {
            if (mx_fuzz_chance(g, 20)) {
                mx_fuzz_put(g, "nil");
            } else {
                mx_fuzz_gen_literal(g, mx_fuzz_gen_scalar_type(g));
            }
            break;
        }
    }
}

void mx_fuzz_gen_leaf(mx_fuzz_gen_t *g, mx_fuzz_type_t type) {
    mx_fuzz_var_t *v = NULL;
    if (mx_fuzz_chance(g, 55)) {
        v = mx_fuzz_var_find(g, type, false);
    }
    if (v != NULL) {
        mx_fuzz_put(g, v->name);
    } else {
        mx_fuzz_gen_literal(g, type);
    }
}

void mx_fuzz_gen_pattern(mx_fuzz_gen_t *g) {
    mx_proc_buf_t p = (mx_proc_buf_t) {};
    if (mx_fuzz_chance(g, 20)) {
        mx_proc_buf_adds(&p, "^");
    }
    size_t n = 1 + mx_fuzz_pick(g, 4);
    size_t open = n;
    if (mx_fuzz_chance(g, 40)) {
        open = mx_fuzz_pick(g, n);
    }
    for (size_t i = 0; i < n; i++) {
        if (i == open) {
            mx_proc_buf_adds(&p, "(");
        }
        if (mx_fuzz_chance(g, 8)) {
            mx_proc_buf_adds(&p, "()");
        }
        mx_proc_buf_adds(&p, mx_fuzz_oneof(g, mx_fuzz_pat_atoms, MX_FUZZ_PAT_ATOMS));
        mx_proc_buf_adds(&p, mx_fuzz_oneof(g, mx_fuzz_pat_quants, MX_FUZZ_PAT_QUANTS));
    }
    if (open < n) {
        mx_proc_buf_adds(&p, ")");
    }
    if (mx_fuzz_chance(g, 15)) {
        mx_proc_buf_adds(&p, "$");
    }
    mx_fuzz_put_quoted(g, p.ptr, p.len);
    mx_proc_buf_free(&p);
}

void mx_fuzz_gen_format(mx_fuzz_gen_t *g, int32_t d) {
    mx_proc_buf_t f = (mx_proc_buf_t) {};
    mx_fuzz_type_t types[4];
    size_t nargs = 0;
    size_t n = 1 + mx_fuzz_pick(g, 3);
    for (size_t i = 0; i < n; i++) {
        if (mx_fuzz_chance(g, 40)) {
            char c = mx_fuzz_onechar(g, mx_fuzz_alphabet);
            if (c != '%') {
                mx_proc_buf_add(&f, &c, 1);
            }
        }
        const mx_fuzz_spec_t *spec = &mx_fuzz_specs[mx_fuzz_pick(g, MX_FUZZ_SPECS)];
        mx_proc_buf_adds(&f, spec->text);
        if (spec->has_arg) {
            types[nargs] = spec->type;
            nargs += 1;
        }
    }
    mx_fuzz_put(g, "string.format(");
    mx_fuzz_put_quoted(g, f.ptr, f.len);
    mx_proc_buf_free(&f);
    if (mx_fuzz_chance(g, 10) && nargs > 0) {
        nargs -= 1;
    }
    for (size_t i = 0; i < nargs; i++) {
        mx_fuzz_put(g, ", ");
        mx_fuzz_gen_expr(g, types[i], d);
    }
    mx_fuzz_put(g, ")");
}

void mx_fuzz_gen_table(mx_fuzz_gen_t *g, int32_t d) {
    mx_fuzz_put(g, "{");
    size_t n = mx_fuzz_pick(g, 5);
    for (size_t i = 0; i < n; i++) {
        if (i > 0) {
            mx_fuzz_put(g, ", ");
        }
        if (mx_fuzz_chance(g, 20)) {
            mx_fuzz_putf(g, "%c = ", 'x' + (char)mx_fuzz_pick(g, 3));
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
        } else {
            mx_fuzz_gen_literal(g, mx_fuzz_gen_scalar_type(g));
        }
    }
    mx_fuzz_put(g, "}");
}

void mx_fuzz_gen_int(mx_fuzz_gen_t *g, int32_t d) {
    switch (mx_fuzz_pick(g, 11)) {
        case 0:
        case 1: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_putf(g, " %s ", mx_fuzz_oneof(g, mx_fuzz_int_ops, MX_FUZZ_INT_OPS));
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 2: {
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "(- ");
            } else {
                mx_fuzz_put(g, "(~ ");
            }
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 3: {
            mx_fuzz_put(g, "#(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 4: {
            mx_fuzz_put(g, "#(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 5: {
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "math.max(");
            } else {
                mx_fuzz_put(g, "math.min(");
            }
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 6: {
            mx_fuzz_put(g, "math.abs(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 7: {
            mx_fuzz_put(g, "select('#'");
            size_t n = mx_fuzz_pick(g, 4);
            for (size_t i = 0; i < n; i++) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 8: {
            mx_fuzz_put(g, "math.fmod(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 9: {
            mx_fuzz_put(g, "string.len(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ")");
            break;
        }
        default: {
            mx_fuzz_put(g, "math.floor(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_put(g, ")");
            break;
        }
    }
}

void mx_fuzz_gen_float(mx_fuzz_gen_t *g, int32_t d) {
    switch (mx_fuzz_pick(g, 7)) {
        case 0:
        case 1: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_putf(g, " %s ", mx_fuzz_oneof(g, mx_fuzz_float_ops, MX_FUZZ_FLOAT_OPS));
            if (mx_fuzz_chance(g, 30)) {
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            } else {
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 2: {
            mx_fuzz_put(g, "(- ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 3: {
            mx_fuzz_putf(g, "%s(", mx_fuzz_oneof(g, mx_fuzz_math_unary, MX_FUZZ_MATH_UNARY));
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 4: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, " / ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 5: {
            mx_fuzz_put(g, "math.fmod(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        default: {
            mx_fuzz_put(g, "math.log(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_FLOAT, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
    }
}

void mx_fuzz_gen_str(mx_fuzz_gen_t *g, int32_t d) {
    switch (mx_fuzz_pick(g, 13)) {
        case 0: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, " .. ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 1: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, " .. ");
            mx_fuzz_gen_expr(g, (mx_fuzz_type_t)mx_fuzz_pick(g, 2), d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 2: {
            mx_fuzz_put(g, "string.sub(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            if (mx_fuzz_chance(g, 60)) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 3: {
            mx_fuzz_put(g, "string.rep(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_putf(g, ", %zu", mx_fuzz_pick(g, 5));
            if (mx_fuzz_chance(g, 30)) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 4: {
            mx_fuzz_putf(g, "%s(", mx_fuzz_oneof(g, mx_fuzz_str_unary, MX_FUZZ_STR_UNARY));
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 5: {
            mx_fuzz_gen_format(g, d);
            break;
        }
        case 6: {
            mx_fuzz_put(g, "tostring(");
            mx_fuzz_gen_expr(g, mx_fuzz_gen_scalar_type(g), d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 7: {
            mx_fuzz_put(g, "string.char(");
            size_t n = mx_fuzz_pick(g, 4);
            for (size_t i = 0; i < n; i++) {
                if (i > 0) {
                    mx_fuzz_put(g, ", ");
                }
                if (mx_fuzz_chance(g, 85)) {
                    mx_fuzz_putf(g, "%zu", 32 + mx_fuzz_pick(g, 95));
                } else {
                    mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
                }
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 8: {
            mx_fuzz_put(g, "table.concat(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, d);
            if (mx_fuzz_chance(g, 60)) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
                if (mx_fuzz_chance(g, 30)) {
                    mx_fuzz_put(g, ", ");
                    mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
                    mx_fuzz_put(g, ", ");
                    mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
                }
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 9: {
            mx_fuzz_put(g, "(string.gsub(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_pattern(g);
            mx_fuzz_put(g, ", ");
            const char *repl = mx_fuzz_oneof(g, mx_fuzz_repls, MX_FUZZ_REPLS);
            mx_fuzz_put_quoted(g, repl, strlen(repl));
            if (mx_fuzz_chance(g, 25)) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            }
            mx_fuzz_put(g, "))");
            break;
        }
        case 10: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_putf(g, "):rep(%zu)", mx_fuzz_pick(g, 4));
            break;
        }
        case 11: {
            mx_fuzz_put(g, "string.format('%q', ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ")");
            break;
        }
        default: {
            mx_fuzz_put(g, "utf8.char(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
    }
}

void mx_fuzz_gen_bool(mx_fuzz_gen_t *g, int32_t d) {
    switch (mx_fuzz_pick(g, 8)) {
        case 0:
        case 1: {
            mx_fuzz_type_t type = mx_fuzz_gen_scalar_type(g);
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, type, d);
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, " == ");
            } else {
                mx_fuzz_put(g, " ~= ");
            }
            if (mx_fuzz_chance(g, 15)) {
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            } else {
                mx_fuzz_gen_expr(g, type, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 2:
        case 3: {
            mx_fuzz_type_t left = MX_FUZZ_TYPE_INT;
            mx_fuzz_type_t right = MX_FUZZ_TYPE_INT;
            size_t kind = mx_fuzz_pick(g, 10);
            if (kind < 3) {
                left = MX_FUZZ_TYPE_FLOAT;
            } else if (kind < 6) {
                left = MX_FUZZ_TYPE_STR;
                right = MX_FUZZ_TYPE_STR;
            } else if (kind == 6) {
                right = MX_FUZZ_TYPE_STR;
            }
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, left, d);
            mx_fuzz_putf(g, " %s ", mx_fuzz_oneof(g, mx_fuzz_cmp_ops, MX_FUZZ_CMP_OPS));
            mx_fuzz_gen_expr(g, right, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 4: {
            mx_fuzz_put(g, "(not ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 5: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_BOOL, d);
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, " and ");
            } else {
                mx_fuzz_put(g, " or ");
            }
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_BOOL, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 6: {
            mx_fuzz_put(g, "math.ult(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            mx_fuzz_put(g, ")");
            break;
        }
        default: {
            mx_fuzz_put(g, "rawequal(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
    }
}

void mx_fuzz_gen_any(mx_fuzz_gen_t *g, int32_t d) {
    switch (mx_fuzz_pick(g, 20)) {
        case 0:
        case 1:
        case 2:
        case 3: {
            mx_fuzz_gen_expr(g, (mx_fuzz_type_t)mx_fuzz_pick(g, MX_FUZZ_TYPE_ANY), d);
            break;
        }
        case 4: {
            mx_fuzz_put(g, "nil");
            break;
        }
        case 5:
        case 6: {
            mx_fuzz_gen_call(g, d);
            break;
        }
        case 7: {
            mx_fuzz_put(g, "string.byte(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            if (mx_fuzz_chance(g, 60)) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 8: {
            mx_fuzz_put(g, "math.tointeger(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 9: {
            mx_fuzz_put(g, "tonumber(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            if (mx_fuzz_chance(g, 30)) {
                mx_fuzz_putf(g, ", %s", mx_fuzz_oneof(g, mx_fuzz_bases, MX_FUZZ_BASES));
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 10: {
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "string.match(");
            } else {
                mx_fuzz_put(g, "string.find(");
            }
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, d);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_pattern(g);
            if (mx_fuzz_chance(g, 30)) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 11: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, d);
            if (mx_fuzz_chance(g, 60)) {
                mx_fuzz_put(g, ")[");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
                mx_fuzz_put(g, "]");
            } else {
                mx_fuzz_putf(g, ").%c", 'x' + (char)mx_fuzz_pick(g, 3));
            }
            break;
        }
        case 12: {
            mx_fuzz_gen_leaf(g, MX_FUZZ_TYPE_ANY);
            break;
        }
        case 13: {
            mx_fuzz_put(g, "select(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, d);
            size_t n = 1 + mx_fuzz_pick(g, 3);
            for (size_t i = 0; i < n; i++) {
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            }
            mx_fuzz_put(g, ")");
            break;
        }
        case 14: {
            mx_fuzz_put(g, "type(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 15: {
            mx_fuzz_put(g, "getmetatable(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 16: {
            mx_fuzz_put(g, "(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, " and ");
            } else {
                mx_fuzz_put(g, " or ");
            }
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 17: {
            mx_fuzz_put(g, "math.type(");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
            mx_fuzz_put(g, ")");
            break;
        }
        case 18: {
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "rawlen(");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, d);
                mx_fuzz_put(g, ")");
            } else {
                mx_fuzz_put(g, "rawget(");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, d);
                mx_fuzz_put(g, ", ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
                mx_fuzz_put(g, ")");
            }
            break;
        }
        default: {
            if (g->is_vararg && mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "(...)");
            } else if (g->is_vararg) {
                mx_fuzz_put(g, "select('#', ...)");
            } else {
                mx_fuzz_gen_expr(g, mx_fuzz_gen_scalar_type(g), d);
            }
            break;
        }
    }
}

void mx_fuzz_gen_expr(mx_fuzz_gen_t *g, mx_fuzz_type_t type, int32_t d) {
    if (d == 0 || mx_fuzz_chance(g, 30)) {
        mx_fuzz_gen_leaf(g, type);
    } else {
        switch (type) {
            case MX_FUZZ_TYPE_INT: {
                mx_fuzz_gen_int(g, d - 1);
                break;
            }
            case MX_FUZZ_TYPE_FLOAT: {
                mx_fuzz_gen_float(g, d - 1);
                break;
            }
            case MX_FUZZ_TYPE_STR: {
                mx_fuzz_gen_str(g, d - 1);
                break;
            }
            case MX_FUZZ_TYPE_BOOL: {
                mx_fuzz_gen_bool(g, d - 1);
                break;
            }
            case MX_FUZZ_TYPE_TABLE: {
                mx_fuzz_gen_table(g, d - 1);
                break;
            }
            default: {
                mx_fuzz_gen_any(g, d - 1);
                break;
            }
        }
    }
}

void mx_fuzz_gen_args(mx_fuzz_gen_t *g, int32_t d, size_t max) {
    size_t n = mx_fuzz_pick(g, max + 1);
    for (size_t i = 0; i < n; i++) {
        if (i > 0) {
            mx_fuzz_put(g, ", ");
        }
        mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
    }
}

void mx_fuzz_gen_call(mx_fuzz_gen_t *g, int32_t d) {
    if (g->nfuncs == 0) {
        mx_fuzz_gen_expr(g, mx_fuzz_gen_scalar_type(g), d);
    } else {
        mx_fuzz_putf(g, "fn%zu(", 1 + mx_fuzz_pick(g, g->nfuncs));
        mx_fuzz_gen_args(g, d, 3);
        mx_fuzz_put(g, ")");
    }
}

void mx_fuzz_gen_chunk(mx_fuzz_gen_t *g, int32_t d) {
    mx_proc_buf_t outer = g->out;
    g->out = (mx_proc_buf_t) {};
    mx_fuzz_put(g, "return ");
    mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, d);
    mx_proc_buf_t chunk = g->out;
    g->out = outer;
    if (mx_fuzz_chance(g, 20)) {
        mx_fuzz_put_quoted(g, chunk.ptr, chunk.len - 1);
    } else {
        mx_fuzz_put_quoted(g, chunk.ptr, chunk.len);
    }
    mx_proc_buf_free(&chunk);
}

void mx_fuzz_gen_closure(mx_fuzz_gen_t *g, size_t nparams, mx_fuzz_type_t ret, int32_t d) {
    size_t mark = g->vars.len;
    size_t loops = g->loops;
    bool is_vararg = g->is_vararg;
    g->loops = 0;
    g->is_vararg = false;
    mx_fuzz_put(g, "function(");
    for (size_t i = 0; i < nparams; i++) {
        size_t id = mx_fuzz_fresh(g);
        if (i > 0) {
            mx_fuzz_put(g, ", ");
        }
        mx_fuzz_putf(g, "p%zu", id);
        mx_fuzz_var_push(g, "p", id, MX_FUZZ_TYPE_ANY, false);
    }
    mx_fuzz_put(g, ") fuel = fuel - 1; if fuel < 0 then error('fuel') end; ");
    if (d > 0 && mx_fuzz_chance(g, 50)) {
        mx_fuzz_gen_block(g, d - 1, false);
    }
    mx_fuzz_put(g, "return ");
    mx_fuzz_gen_expr(g, ret, 2);
    mx_fuzz_put(g, " end");
    g->vars.len = mark;
    g->loops = loops;
    g->is_vararg = is_vararg;
}

void mx_fuzz_gen_meta(mx_fuzz_gen_t *g, int32_t d) {
    mx_fuzz_put(g, "{");
    size_t n = 1 + mx_fuzz_pick(g, 4);
    for (size_t i = 0; i < n; i++) {
        const char *event = mx_fuzz_oneof(g, mx_fuzz_events, MX_FUZZ_EVENTS);
        mx_fuzz_putf(g, "%s = ", event);
        if (strcmp(event, "__index") == 0 && mx_fuzz_chance(g, 40)) {
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, 1);
        } else if (strcmp(event, "__tostring") == 0) {
            mx_fuzz_gen_closure(g, 1, MX_FUZZ_TYPE_STR, d);
        } else if (strcmp(event, "__close") == 0) {
            mx_fuzz_gen_closure(g, 2, MX_FUZZ_TYPE_ANY, 0);
        } else {
            mx_fuzz_gen_closure(g, 3, MX_FUZZ_TYPE_ANY, d);
        }
        mx_fuzz_put(g, ", ");
    }
    if (mx_fuzz_chance(g, 10)) {
        mx_fuzz_put(g, "__metatable = 'locked', ");
    }
    if (mx_fuzz_chance(g, 10)) {
        mx_fuzz_put(g, "__name = 'Obj', ");
    }
    mx_fuzz_put(g, "}");
}

void mx_fuzz_gen_block(mx_fuzz_gen_t *g, int32_t d, bool is_tail_ok) {
    size_t mark = g->vars.len;
    size_t n = 1 + mx_fuzz_pick(g, 3);
    for (size_t i = 0; i < n; i++) {
        mx_fuzz_gen_stmt(g, d);
        mx_fuzz_put(g, "; ");
    }
    if (is_tail_ok && mx_fuzz_chance(g, 15)) {
        mx_fuzz_put(g, "return ");
        mx_fuzz_gen_args(g, 2, 2);
        mx_fuzz_put(g, "; ");
    } else if (is_tail_ok && g->loops > 0 && mx_fuzz_chance(g, 10)) {
        mx_fuzz_put(g, "break; ");
    }
    g->vars.len = mark;
}

void mx_fuzz_gen_loop_body(mx_fuzz_gen_t *g, int32_t d) {
    g->loops += 1;
    mx_fuzz_gen_block(g, d, true);
    g->loops -= 1;
}

void mx_fuzz_gen_coro(mx_fuzz_gen_t *g, int32_t d) {
    size_t id = mx_fuzz_fresh(g);
    bool is_coro = g->is_coro;
    bool is_wrap = mx_fuzz_chance(g, 50);
    if (is_wrap) {
        mx_fuzz_putf(g, "local c%zu = coroutine.wrap(", id);
    } else {
        mx_fuzz_putf(g, "local c%zu = coroutine.create(", id);
    }
    g->is_coro = true;
    size_t mark = g->vars.len;
    size_t loops = g->loops;
    g->loops = 0;
    size_t param = mx_fuzz_fresh(g);
    mx_fuzz_putf(g, "function(p%zu) ", param);
    mx_fuzz_var_push(g, "p", param, MX_FUZZ_TYPE_ANY, false);
    mx_fuzz_gen_block(g, d, true);
    mx_fuzz_put(g, "end)");
    g->vars.len = mark;
    g->loops = loops;
    g->is_coro = is_coro;
    size_t n = 1 + mx_fuzz_pick(g, 3);
    for (size_t i = 0; i < n; i++) {
        if (is_wrap) {
            mx_fuzz_putf(g, "; show(pcall(c%zu, ", id);
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, 1);
            mx_fuzz_put(g, "))");
        } else {
            mx_fuzz_putf(g, "; show(coroutine.resume(c%zu, ", id);
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, 1);
            mx_fuzz_putf(g, ")); show(coroutine.status(c%zu))", id);
        }
    }
    if (!is_wrap && mx_fuzz_chance(g, 30)) {
        mx_fuzz_putf(g, "; show(coroutine.close(c%zu))", id);
    }
}

void mx_fuzz_gen_objects(mx_fuzz_gen_t *g) {
    mx_fuzz_put(g, "do local P, M, s, last = {k = 1, zero = 0, off = false}, {}, 0, {x = 0, y = 0}; P.__index = P; M.__index = M; setmetatable(M, P); ");
    if (mx_fuzz_chance(g, 50)) {
        mx_fuzz_put(g, "local function N(x, y) return setmetatable({x = x, y = y}, M) end; ");
    } else {
        mx_fuzz_put(g, "local function N(x, y) return setmetatable({x = x, y = y, z = 1}, M) end; ");
    }
    mx_fuzz_putf(g, "M.__add = function(p, q) %s end; ", mx_fuzz_oneof(g, mx_fuzz_object_pairs, MX_FUZZ_OBJECT_PAIRS));
    mx_fuzz_putf(g, "M.__sub = function(p, q) %s end; ", mx_fuzz_oneof(g, mx_fuzz_object_pairs, MX_FUZZ_OBJECT_PAIRS));
    mx_fuzz_putf(g, "M.__mul = function(p, q) %s end; ", mx_fuzz_oneof(g, mx_fuzz_object_scales, MX_FUZZ_OBJECT_SCALES));
    mx_fuzz_putf(g, "M.__lt = function(p, q) return p.x %s q.x end; ", mx_fuzz_oneof(g, mx_fuzz_cmp_ops, MX_FUZZ_CMP_OPS));
    mx_fuzz_putf(g, "M.__le = function(p, q) return p.y %s q.x end; ", mx_fuzz_oneof(g, mx_fuzz_cmp_ops, MX_FUZZ_CMP_OPS));
    mx_fuzz_put(g, "M.__eq = function(p, q) return p.x == q.x end; M.__len = function(p) return p.y end; M.__unm = function(p) return N(-p.x, p.y) end; ");
    mx_fuzz_put(g, "function P.sum(p) return p.x + p.y end; ");
    mx_fuzz_putf(g, "local a, b = N(%zu, %zu), N(%zu, %zu); ", mx_fuzz_pick(g, 9), mx_fuzz_pick(g, 9), mx_fuzz_pick(g, 9), mx_fuzz_pick(g, 9));
    bool is_local = mx_fuzz_chance(g, 70);
    size_t limit = 10 + mx_fuzz_pick(g, 150);
    if (is_local) {
        mx_fuzz_putf(g, "local function run(a, b, s, last) for k = 1, %zu do ", limit);
    } else {
        mx_fuzz_putf(g, "show(pcall(function() for k = 1, %zu do ", limit);
    }
    size_t n = 1 + mx_fuzz_pick(g, 5);
    for (size_t i = 0; i < n; i++) {
        mx_fuzz_putf(g, "do %s end; ", mx_fuzz_oneof(g, mx_fuzz_object_steps, MX_FUZZ_OBJECT_STEPS));
    }
    if (is_local) {
        mx_fuzz_put(g, "end; return s, a, b, last end; for i = 1, 24 do local ok, t, c, d, e = pcall(run, a, b, s, last); show(ok, t, c == a, rawequal(c, d), rawequal(c, a), rawequal(d, b), rawequal(e, c), rawequal(e, d)); ");
        mx_fuzz_put(g, "if ok then show(c.x, c.y, c.z, d.x, d.y, d.z, e.x, e.y, e.z, getmetatable(c) == M, getmetatable(d) == M) end; show(a.x, a.y, b.x, b.y) end end");
    } else {
        mx_fuzz_put(g, "end end)); show(s, a.x, a.y, b.x, b.y, last.x, last.y) end");
    }
}

void mx_fuzz_gen_array_step(mx_fuzz_gen_t *g, int32_t d) {
    size_t kind = mx_fuzz_pick(g, 10);
    const char *index = mx_fuzz_oneof(g, mx_fuzz_array_indexes, MX_FUZZ_ARRAY_INDEXES);
    const char *value = mx_fuzz_oneof(g, mx_fuzz_array_values, MX_FUZZ_ARRAY_VALUES);
    char array = 'A' + (char)mx_fuzz_pick(g, 2);
    if (kind < 2 && mx_fuzz_chance(g, 50)) {
        mx_fuzz_putf(g, "x = %c[%s] or y; ", array, index);
    } else if (kind < 2) {
        mx_fuzz_putf(g, "x = x + %c[%s]; ", array, index);
    } else if (kind < 4) {
        mx_fuzz_putf(g, "if %s >= 1 and %s <= #%c + 1 then %c[%s] = %s end; ", index, index, array, array, index, value);
    } else if (kind == 4) {
        mx_fuzz_putf(g, "if j <= #%c and j >= 1 then %c[j] = %s end; ", array, array, value);
    } else if (kind < 7) {
        mx_fuzz_putf(g, "y = %s; ", value);
    } else if (kind == 7 && d > 0) {
        mx_fuzz_putf(g, "for k = 1, %s do c = c + k; ", mx_fuzz_oneof(g, (const char *const[4]) { "3", "n", "j & 7", "#B" }, 4));
        mx_fuzz_gen_array_step(g, 0);
        mx_fuzz_put(g, "end; ");
    } else {
        mx_fuzz_putf(g, "%s; ", mx_fuzz_oneof(g, mx_fuzz_array_steps, MX_FUZZ_ARRAY_STEPS));
    }
}

void mx_fuzz_gen_arrays(mx_fuzz_gen_t *g) {
    size_t len = 4 + mx_fuzz_pick(g, 24);
    mx_fuzz_putf(g, "do local n, w, u, A, B, F, O, T = %zu, %zu, 0, {}, {}, {}, {x = 1, y = 0.25}, 'fuzzing the loops'; ", len, 1 + mx_fuzz_pick(g, 40));
    mx_fuzz_putf(g, "for i = 1, n do A[i] = i * %zu %% 101; B[i] = i * i - 40; F[i] = i / 4 end; ", 1 + mx_fuzz_pick(g, 90));
    mx_fuzz_put(g, "local function run(i) local x, y, c, f = i, 3, 1, 1.5; ");
    mx_fuzz_putf(g, "%s ", mx_fuzz_oneof(g, mx_fuzz_array_loops, MX_FUZZ_ARRAY_LOOPS));
    size_t steps = 1 + mx_fuzz_pick(g, 6);
    for (size_t i = 0; i < steps; i++) {
        mx_fuzz_gen_array_step(g, 1);
    }
    mx_fuzz_put(g, "end; return x, y, c, f end; ");
    mx_fuzz_putf(g, "for i = 1, %zu do local ok, x, y, c, f = pcall(run, i); if i %% 5 == 0 or not ok then show(ok, ok and x, y, c, f) end end; ", 10 + mx_fuzz_pick(g, 30));
    mx_fuzz_put(g, "local h = 0; for i = 1, #A do h = h * 31 + (math.tointeger(A[i]) or 7) end; for i = 1, #B do h = h * 31 + (math.tointeger(B[i]) or 9) end; show(h, u, #A, #B, O.x, O.y, F[1], F[#F]) end");
}

void mx_fuzz_gen_stmt(mx_fuzz_gen_t *g, int32_t d) {
    size_t kind = mx_fuzz_pick(g, 31);
    if (d == 0 && kind >= 12) {
        kind = mx_fuzz_pick(g, 12);
    }
    switch (kind) {
        case 0:
        case 1:
        case 2: {
            mx_fuzz_var_t *v = mx_fuzz_var_find(g, MX_FUZZ_TYPE_ANY, true);
            if (v == NULL) {
                mx_fuzz_put(g, "show(nil)");
            } else {
                mx_fuzz_type_t type = v->type;
                mx_fuzz_putf(g, "%s = ", v->name);
                if (mx_fuzz_chance(g, 8)) {
                    type = MX_FUZZ_TYPE_ANY;
                }
                if (type == MX_FUZZ_TYPE_STR) {
                    mx_fuzz_put(g, "string.sub(");
                    mx_fuzz_gen_expr(g, type, 3);
                    mx_fuzz_putf(g, ", 1, %d)", MX_FUZZ_STR_CAP);
                } else {
                    mx_fuzz_gen_expr(g, type, 3);
                }
            }
            break;
        }
        case 3:
        case 4: {
            size_t id = mx_fuzz_fresh(g);
            mx_fuzz_type_t type = (mx_fuzz_type_t)mx_fuzz_pick(g, MX_FUZZ_TYPE_COUNT);
            bool is_const = mx_fuzz_chance(g, 10);
            if (is_const) {
                mx_fuzz_putf(g, "local l%zu <const> = ", id);
            } else {
                mx_fuzz_putf(g, "local l%zu = ", id);
            }
            mx_fuzz_gen_expr(g, type, 3);
            mx_fuzz_var_push(g, "l", id, type, is_const);
            break;
        }
        case 5:
        case 6:
        case 7: {
            mx_fuzz_put(g, "show(");
            mx_fuzz_gen_args(g, 3, 3);
            mx_fuzz_put(g, ")");
            break;
        }
        case 8: {
            if (g->nfuncs == 0) {
                mx_fuzz_put(g, "show(");
                mx_fuzz_gen_call(g, 2);
                mx_fuzz_put(g, ")");
            } else {
                mx_fuzz_gen_call(g, 2);
            }
            break;
        }
        case 9: {
            mx_fuzz_var_t *v = mx_fuzz_var_find(g, MX_FUZZ_TYPE_TABLE, false);
            if (v == NULL) {
                mx_fuzz_put(g, "show({})");
            } else if (mx_fuzz_chance(g, 40)) {
                mx_fuzz_putf(g, "if #%s < %d then table.insert(%s, ", v->name, MX_FUZZ_TABLE_CAP, v->name);
                mx_fuzz_gen_expr(g, mx_fuzz_gen_scalar_type(g), 2);
                mx_fuzz_put(g, ") end");
            } else if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_putf(g, "if #%s < %d then %s[#%s + 1] = ", v->name, MX_FUZZ_TABLE_CAP, v->name, v->name);
                mx_fuzz_gen_expr(g, mx_fuzz_gen_scalar_type(g), 2);
                mx_fuzz_put(g, " end");
            } else if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_putf(g, "show(table.remove(%s))", v->name);
            } else {
                mx_fuzz_putf(g, "%s.%c = ", v->name, 'x' + (char)mx_fuzz_pick(g, 3));
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, 2);
            }
            break;
        }
        case 10: {
            size_t form = mx_fuzz_pick(g, 4);
            if (form == 0) {
                mx_fuzz_put(g, "error()");
            } else if (form == 1) {
                mx_fuzz_put(g, "error(");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, 2);
                mx_fuzz_put(g, ")");
            } else {
                mx_fuzz_put(g, "error(");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, 2);
                mx_fuzz_putf(g, ", %zu)", mx_fuzz_pick(g, 3));
            }
            break;
        }
        case 11: {
            if (g->is_coro && mx_fuzz_chance(g, 70)) {
                mx_fuzz_put(g, "show(coroutine.yield(");
                mx_fuzz_gen_args(g, 2, 2);
                mx_fuzz_put(g, "))");
            } else {
                mx_fuzz_put(g, "math.randomseed(");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_INT, 1);
                mx_fuzz_put(g, ") show(math.random(), math.random(10), math.random(-5, 5), math.random(0))");
            }
            break;
        }
        case 12:
        case 13: {
            mx_fuzz_put(g, "if ");
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_BOOL, 3);
            mx_fuzz_put(g, " then ");
            mx_fuzz_gen_block(g, d - 1, true);
            if (mx_fuzz_chance(g, 30)) {
                mx_fuzz_put(g, "elseif ");
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, 2);
                mx_fuzz_put(g, " then ");
                mx_fuzz_gen_block(g, d - 1, true);
            }
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_put(g, "else ");
                mx_fuzz_gen_block(g, d - 1, true);
            }
            mx_fuzz_put(g, "end");
            break;
        }
        case 14: {
            size_t id = mx_fuzz_fresh(g);
            size_t mark = g->vars.len;
            size_t shape = mx_fuzz_pick(g, 6);
            if (shape == 0) {
                mx_fuzz_putf(g, "for k%zu = 0.5, 2.5, 0.5 do ", id);
                mx_fuzz_var_push(g, "k", id, MX_FUZZ_TYPE_FLOAT, true);
            } else if (shape == 1) {
                mx_fuzz_putf(g, "for k%zu = math.maxinteger - %zu, math.maxinteger do ", id, mx_fuzz_pick(g, 4));
                mx_fuzz_var_push(g, "k", id, MX_FUZZ_TYPE_INT, true);
            } else if (shape == 2) {
                int32_t start = (int32_t)mx_fuzz_pick(g, 7) - 3;
                mx_fuzz_putf(g, "for k%zu = %d, %d, -%zu do ", id, start, start - (int32_t)mx_fuzz_pick(g, 7), 1 + mx_fuzz_pick(g, 2));
                mx_fuzz_var_push(g, "k", id, MX_FUZZ_TYPE_INT, true);
            } else {
                int32_t start = (int32_t)mx_fuzz_pick(g, 7) - 3;
                mx_fuzz_putf(g, "for k%zu = %d, %d do ", id, start, start + (int32_t)mx_fuzz_pick(g, 7));
                mx_fuzz_var_push(g, "k", id, MX_FUZZ_TYPE_INT, true);
            }
            mx_fuzz_gen_loop_body(g, d - 1);
            mx_fuzz_put(g, "end");
            g->vars.len = mark;
            break;
        }
        case 15: {
            size_t id = mx_fuzz_fresh(g);
            size_t mark = g->vars.len;
            size_t limit = mx_fuzz_pick(g, 6);
            mx_fuzz_var_push(g, "w", id, MX_FUZZ_TYPE_INT, true);
            if (mx_fuzz_chance(g, 50)) {
                mx_fuzz_putf(g, "local w%zu = 0; while w%zu < %zu do w%zu = w%zu + 1; ", id, id, limit, id, id);
                mx_fuzz_gen_loop_body(g, d - 1);
                mx_fuzz_put(g, "end");
            } else {
                mx_fuzz_putf(g, "local w%zu = 0; repeat w%zu = w%zu + 1; ", id, id, id);
                mx_fuzz_gen_loop_body(g, d - 1);
                mx_fuzz_putf(g, "until w%zu >= %zu", id, limit);
            }
            g->vars.len = mark;
            break;
        }
        case 16: {
            size_t key = mx_fuzz_fresh(g);
            size_t val = mx_fuzz_fresh(g);
            size_t mark = g->vars.len;
            mx_fuzz_putf(g, "for k%zu, v%zu in ipairs(", key, val);
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, 2);
            mx_fuzz_put(g, ") do ");
            mx_fuzz_var_push(g, "k", key, MX_FUZZ_TYPE_INT, true);
            mx_fuzz_var_push(g, "v", val, MX_FUZZ_TYPE_ANY, true);
            mx_fuzz_gen_loop_body(g, d - 1);
            mx_fuzz_put(g, "end");
            g->vars.len = mark;
            break;
        }
        case 17: {
            size_t id = mx_fuzz_fresh(g);
            mx_fuzz_putf(g, "local c%zu = 0; for _ in pairs(", id);
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_TABLE, 2);
            mx_fuzz_putf(g, ") do c%zu = c%zu + 1 end; show(c%zu)", id, id, id);
            break;
        }
        case 18: {
            size_t id = mx_fuzz_fresh(g);
            size_t mark = g->vars.len;
            mx_fuzz_putf(g, "for m%zu in string.gmatch(", id);
            mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, 2);
            mx_fuzz_put(g, ", ");
            mx_fuzz_gen_pattern(g);
            mx_fuzz_put(g, ") do ");
            mx_fuzz_var_push(g, "m", id, MX_FUZZ_TYPE_ANY, true);
            mx_fuzz_gen_loop_body(g, d - 1);
            mx_fuzz_put(g, "end");
            g->vars.len = mark;
            break;
        }
        case 19: {
            mx_fuzz_var_t *v = mx_fuzz_var_find(g, MX_FUZZ_TYPE_TABLE, false);
            if (v == NULL) {
                mx_fuzz_put(g, "show(setmetatable({}, ");
                mx_fuzz_gen_meta(g, d - 1);
                mx_fuzz_put(g, "))");
            } else {
                mx_fuzz_putf(g, "setmetatable(%s, ", v->name);
                mx_fuzz_gen_meta(g, d - 1);
                mx_fuzz_put(g, ")");
            }
            break;
        }
        case 20: {
            size_t id = mx_fuzz_fresh(g);
            if (mx_fuzz_chance(g, 70)) {
                mx_fuzz_putf(g, "local l%zu <close> = setmetatable({}, {__close = function(o, e) show('close', e) end})", id);
            } else {
                mx_fuzz_putf(g, "local l%zu <close> = ", id);
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_ANY, 1);
            }
            mx_fuzz_var_push(g, "l", id, MX_FUZZ_TYPE_TABLE, true);
            break;
        }
        case 21: {
            size_t id = mx_fuzz_fresh(g);
            mx_fuzz_putf(g, "local l%zu = {", id);
            size_t n = mx_fuzz_pick(g, 6);
            for (size_t i = 0; i < n; i++) {
                if (i > 0) {
                    mx_fuzz_put(g, ", ");
                }
                mx_fuzz_putf(g, "%d", (int32_t)mx_fuzz_pick(g, 21) - 10);
            }
            mx_fuzz_putf(g, "}; table.sort(l%zu", id);
            if (mx_fuzz_chance(g, 40)) {
                mx_fuzz_put(g, ", function(a, b) return a > b end");
            }
            mx_fuzz_putf(g, "); show(table.concat(l%zu, ','))", id);
            break;
        }
        case 22: {
            mx_fuzz_gen_coro(g, d - 1);
            break;
        }
        case 23: {
            size_t id = mx_fuzz_fresh(g);
            mx_fuzz_putf(g, "local f%zu, e%zu = load(", id, id);
            mx_fuzz_gen_chunk(g, 2);
            mx_fuzz_putf(g, "); show(e%zu); if f%zu then show(pcall(f%zu)) end", id, id, id);
            break;
        }
        case 24: {
            mx_fuzz_put(g, "do ");
            mx_fuzz_gen_block(g, d - 1, true);
            mx_fuzz_put(g, "end");
            break;
        }
        case 25:
        case 26: {
            mx_fuzz_gen_objects(g);
            break;
        }
        case 27:
        case 28:
        case 29: {
            mx_fuzz_gen_arrays(g);
            break;
        }
        default: {
            mx_fuzz_put(g, "warn(");
            if (mx_fuzz_chance(g, 20)) {
                mx_fuzz_put(g, "'@on'");
            } else {
                mx_fuzz_gen_expr(g, MX_FUZZ_TYPE_STR, 1);
            }
            mx_fuzz_put(g, ")");
            break;
        }
    }
}

void mx_fuzz_gen_function(mx_fuzz_gen_t *g) {
    size_t mark = g->vars.len;
    size_t nparams = mx_fuzz_pick(g, 4);
    g->is_vararg = mx_fuzz_chance(g, 30);
    mx_fuzz_putf(g, "local function fn%zu(", g->nfuncs + 1);
    for (size_t i = 0; i < nparams; i++) {
        size_t id = mx_fuzz_fresh(g);
        if (i > 0) {
            mx_fuzz_put(g, ", ");
        }
        mx_fuzz_putf(g, "p%zu", id);
        mx_fuzz_var_push(g, "p", id, MX_FUZZ_TYPE_ANY, false);
    }
    if (g->is_vararg && nparams > 0) {
        mx_fuzz_put(g, ", ...");
    } else if (g->is_vararg) {
        mx_fuzz_put(g, "...");
    }
    mx_fuzz_put(g, ") fuel = fuel - 1; if fuel < 0 then error('fuel') end; ");
    mx_fuzz_gen_block(g, 2, false);
    mx_fuzz_put(g, "return ");
    mx_fuzz_gen_args(g, 3, 2);
    mx_fuzz_put(g, " end");
    g->vars.len = mark;
    g->is_vararg = false;
    g->nfuncs += 1;
}

void mx_fuzz_gen_cli(mx_fuzz_gen_t *g, mx_fuzz_case_t *c) {
    c->args.len = 0;
    size_t nopts = mx_fuzz_pick(g, 4);
    for (size_t i = 0; i < nopts; i++) {
        const mx_fuzz_opt_t *opt = &mx_fuzz_cli_opts[mx_fuzz_pick(g, MX_FUZZ_CLI_OPTS)];
        mx_proc_args_add(&c->args, opt->flag);
        if (opt->value != NULL) {
            mx_proc_args_add(&c->args, opt->value);
        }
    }
    if (mx_fuzz_chance(g, 20)) {
        mx_proc_args_add(&c->args, "--");
    }
    mx_proc_args_add(&c->args, "-");
    size_t nargs = mx_fuzz_pick(g, 4);
    for (size_t i = 0; i < nargs; i++) {
        mx_proc_args_add(&c->args, mx_fuzz_oneof(g, mx_fuzz_script_args, MX_FUZZ_SCRIPT_ARGS));
    }
}

void mx_fuzz_gen_mutate(mx_fuzz_gen_t *g, mx_fuzz_case_t *c) {
    mx_proc_buf_t text = (mx_proc_buf_t) {};
    mx_fuzz_case_render(c, &text);
    size_t n = 1 + mx_fuzz_pick(g, 3);
    for (size_t i = 0; i < n && text.len > 1; i++) {
        size_t at = mx_fuzz_pick(g, text.len);
        size_t op = mx_fuzz_pick(g, 3);
        if (op == 0) {
            memmove(text.ptr + at, text.ptr + at + 1, text.len - at - 1);
            text.len -= 1;
        } else {
            mx_proc_buf_reserve(&text, 1);
            memmove(text.ptr + at + 1, text.ptr + at, text.len - at);
            text.len += 1;
            if (op == 2) {
                text.ptr[at] = mx_fuzz_onechar(g, mx_fuzz_mutations);
            }
        }
        text.ptr[text.len] = '\0';
    }
    mx_fuzz_lines_free(&c->lines);
    size_t start = 0;
    for (size_t i = 0; i <= text.len; i++) {
        if (i == text.len || text.ptr[i] == '\n') {
            if (i > start) {
                mx_fuzz_case_add(c, strndup(text.ptr + start, i - start), false);
            }
            start = i + 1;
        }
    }
    mx_proc_buf_free(&text);
}

mx_fuzz_case_t mx_fuzz_gen_case(uint64_t seed, mx_fuzz_mode_t mode) {
    mx_fuzz_gen_t g = (mx_fuzz_gen_t) { .rng = mx_proc_rng_of(seed) };
    mx_fuzz_case_t c = (mx_fuzz_case_t) {};
    mx_proc_args_add(&c.args, "-");
    bool is_cli = mode == MX_FUZZ_MODE_DIFF && mx_fuzz_chance(&g, 15);
    if (is_cli) {
        mx_fuzz_gen_cli(&g, &c);
    }
    int32_t init_depth;
    if (mode == MX_FUZZ_MODE_PERF) {
        init_depth = 0;
        mx_fuzz_case_add(&c, strdup("acc = 0"), true);
        c.show = c.lines.len;
        mx_fuzz_case_add(&c, strdup(mx_fuzz_show_sum), true);
    } else {
        init_depth = 1;
        c.show = c.lines.len;
        mx_fuzz_case_add(&c, strdup(mx_fuzz_show_print), true);
    }
    mx_fuzz_case_add(&c, strdup("fuel = 0"), true);
    for (size_t i = 0; i < MX_FUZZ_GLOBALS; i++) {
        const mx_fuzz_global_t *v = &mx_fuzz_globals[i];
        mx_fuzz_putf(&g, "local %s%zu = ", v->prefix, v->id);
        mx_fuzz_gen_expr(&g, v->type, init_depth);
        mx_fuzz_case_add(&c, mx_proc_buf_take(&g.out), false);
        mx_fuzz_var_push(&g, v->prefix, v->id, v->type, false);
    }
    for (size_t i = 1; i <= 2; i++) {
        mx_fuzz_putf(&g, "G%zu = ", i);
        mx_fuzz_gen_expr(&g, MX_FUZZ_TYPE_ANY, init_depth);
        mx_fuzz_case_add(&c, mx_proc_buf_take(&g.out), false);
        mx_fuzz_var_push(&g, "G", i, MX_FUZZ_TYPE_ANY, false);
    }
    size_t nfuncs = 1 + mx_fuzz_pick(&g, 5);
    for (size_t i = 0; i < nfuncs; i++) {
        mx_fuzz_gen_function(&g);
        mx_fuzz_case_add(&c, mx_proc_buf_take(&g.out), false);
    }
    if (mode == MX_FUZZ_MODE_PERF) {
        c.head = c.lines.len;
        mx_fuzz_case_add(&c, strdup(""), true);
        mx_fuzz_case_set_reps(&c, 1);
    }
    if (is_cli) {
        mx_fuzz_case_add(&c, strdup("show(...)"), false);
        mx_fuzz_case_add(&c, strdup("show(#arg, arg[0], arg[1], arg[2], arg[3])"), false);
    }
    size_t nbody = 8 + mx_fuzz_pick(&g, 16);
    for (size_t i = 0; i < nbody; i++) {
        mx_fuzz_putf(&g, "fuel = %d; show(pcall(function() ", MX_FUZZ_FUEL);
        mx_fuzz_gen_block(&g, 3, true);
        mx_fuzz_put(&g, "end))");
        mx_fuzz_case_add(&c, mx_proc_buf_take(&g.out), false);
    }
    if (mode == MX_FUZZ_MODE_PERF) {
        mx_fuzz_case_add(&c, strdup("end"), true);
        mx_fuzz_case_add(&c, strdup("print(acc)"), true);
    }
    if (mode == MX_FUZZ_MODE_DIFF && !is_cli && mx_fuzz_chance(&g, 12)) {
        mx_fuzz_gen_mutate(&g, &c);
    }
    mx_proc_buf_free(&g.out);
    free(g.vars.ptr);
    return c;
}

void mx_fuzz_case_add(mx_fuzz_case_t *c, char *text, bool is_fixed) {
    if (c->lines.len == c->lines.cap) {
        c->lines.cap = c->lines.cap * 2 + 32;
        c->lines.ptr = mx_proc_grow(c->lines.ptr, sizeof(mx_fuzz_line_t) * c->lines.cap);
    }
    c->lines.ptr[c->lines.len] = (mx_fuzz_line_t) { .text = text, .is_fixed = is_fixed };
    c->lines.len += 1;
}

void mx_fuzz_case_set_reps(mx_fuzz_case_t *c, size_t reps) {
    free(c->lines.ptr[c->head].text);
    c->lines.ptr[c->head].text = mx_proc_format("for rep = 1, %zu do", reps);
    c->reps = reps;
}

void mx_fuzz_case_render(const mx_fuzz_case_t *c, mx_proc_buf_t *out) {
    mx_proc_buf_reserve(out, 0);
    for (size_t i = 0; i < c->lines.len; i++) {
        if (!c->lines.ptr[i].is_dropped) {
            mx_proc_buf_adds(out, c->lines.ptr[i].text);
            mx_proc_buf_adds(out, "\n");
        }
    }
}

mx_fuzz_case_t mx_fuzz_case_copy(const mx_fuzz_case_t *c) {
    mx_fuzz_case_t copy = (mx_fuzz_case_t) { .args = mx_proc_args_copy(&c->args), .head = c->head, .show = c->show, .reps = c->reps };
    for (size_t i = 0; i < c->lines.len; i++) {
        mx_fuzz_case_add(&copy, strdup(c->lines.ptr[i].text), c->lines.ptr[i].is_fixed);
        copy.lines.ptr[i].is_dropped = c->lines.ptr[i].is_dropped;
    }
    return copy;
}

mx_fuzz_lines_t mx_fuzz_case_split(mx_fuzz_case_t *c) {
    mx_fuzz_lines_t old = c->lines;
    size_t head = c->head;
    size_t show = c->show;
    c->lines = (mx_fuzz_lines_t) {};
    for (size_t i = 0; i < old.len; i++) {
        const mx_fuzz_line_t *line = &old.ptr[i];
        if (!line->is_dropped && line->is_fixed) {
            if (i == c->head) {
                head = c->lines.len;
            }
            if (i == c->show) {
                show = c->lines.len;
            }
            mx_fuzz_case_add(c, strdup(line->text), true);
        } else if (!line->is_dropped) {
            const char *start = line->text;
            for (const char *at = strstr(start, "; "); at != NULL; at = strstr(start, "; ")) {
                if (at > start) {
                    mx_fuzz_case_add(c, strndup(start, (size_t)(at - start)), false);
                }
                start = at + 2;
            }
            if (*start != '\0') {
                mx_fuzz_case_add(c, strdup(start), false);
            }
        }
    }
    c->head = head;
    c->show = show;
    return old;
}

void mx_fuzz_lines_free(mx_fuzz_lines_t *lines) {
    for (size_t i = 0; i < lines->len; i++) {
        free(lines->ptr[i].text);
    }
    free(lines->ptr);
    *lines = (mx_fuzz_lines_t) {};
}

void mx_fuzz_case_free(mx_fuzz_case_t *c) {
    mx_fuzz_lines_free(&c->lines);
    mx_proc_args_free(&c->args);
    *c = (mx_fuzz_case_t) {};
}

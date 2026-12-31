
#include "parse.h"
#include "../rt/lua.h"
#include "../rt/prim.h"
#include "../../ir/scratch.h"
#include "../../run/thread.h"
#include "../../value/obj.h"

mx_error_t *mx_parse_semerror(mx_parse_t *d, const char *fmt, ...) {
    mx_str_t *msg = mx_str_new();
    va_list ap;
    va_start(ap, fmt);
    mx_str_vformat(msg, fmt, ap);
    va_end(ap);
    return mx_lex_error_finish(&d->lex, msg, mx_gen_here(d));
}

mx_error_t *mx_parse_limit(mx_parse_t *d, uint32_t limit, const char *what) {
    if (d->fn->line == 0) {
        return mx_lex_error_near(&d->lex, "too many %s (limit is %u) in main function", what, limit);
    } else {
        return mx_lex_error_near(&d->lex, "too many %s (limit is %u) in function at line %u", what, limit, d->fn->line);
    }
}

mx_error_t *mx_parse_depth_enter(mx_parse_t *d) {
    d->depth += 1;
    if (d->depth >= MX_PARSE_DEPTH_MAX) {
        return mx_obj_get_error(mx_error_value(d->vm, mx_obj_new_string(d->vm, "C stack overflow")));
    } else {
        return NULL;
    }
}

mx_error_t *mx_parse_regs_check(mx_parse_t *d, uint32_t nregs) {
    if (nregs > MX_PARSE_REGS_MAX) {
        return mx_parse_limit(d, MX_PARSE_REGS_MAX, "registers");
    } else {
        return NULL;
    }
}

uint32_t mx_parse_regs_used(const mx_parse_t *d) {
    if (d->fn->prev == NULL) {
        return d->fn->free_reg - 2;
    } else {
        return d->fn->free_reg - 1;
    }
}

void mx_parse_depth_exit(mx_parse_t *d) {
    d->depth -= 1;
}

mx_error_t *mx_parse_check_match(mx_parse_t *d, mx_lex_type_t what, mx_lex_type_t who, uint32_t open_at) {
    if (d->lex.tok.type != what) {
        return mx_lex_error_match(&d->lex, what, who, open_at);
    } else {
        return mx_lex_next(&d->lex);
    }
}

bool mx_parse_block_follow(mx_parse_t *d, bool with_until) {
    switch (d->lex.tok.type) {
        case MX_LEX_TYPE_ELSE:
        case MX_LEX_TYPE_ELSEIF:
        case MX_LEX_TYPE_END:
        case MX_LEX_TYPE_EOF: {
            return true;
        }
        case MX_LEX_TYPE_UNTIL: {
            return with_until;
        }
        default: {
            return false;
        }
    }
}

uint32_t mx_parse_line(mx_parse_t *d, uint32_t at) {
    return mx_source_line(d->source, at);
}

void mx_parse_fn_open(mx_parse_t *d, mx_parse_fn_t *fn, uint32_t line, uint32_t start) {
    d->nfns += 1;
    *fn = (mx_parse_fn_t) {
        .id = d->nfns,
        .prev = d->fn,
        .mark = mx_arena_mark(&d->vm->arenas.scratch),
        .first_var = d->vars.len,
        .first_label = d->labels.len,
        .first_block = d->blocks.len,
        .free_reg = 1,
        .nregs = 1,
        .reg_floor = 1,
        .pack_reg = UINT32_MAX,
        .self_var = UINT32_MAX,
        .self_upval = UINT32_MAX,
        .line = line,
        .last_out = UINT32_MAX,
    };
    d->fn = fn;
    fn->func = mx_ir_func_new(d->vm->unit, d->source);
    fn->cur = mx_gen_block(d);
    fn->cur->is_func = true;
    fn->func->start = start;
}

void mx_parse_fn_upvals(mx_parse_t *d, mx_parse_fn_t *fn) {
    mx_ir_func_t *func = fn->func;
    func->nupvals = fn->upvals.len;
    if (fn->upvals.len != 0) {
        mx_ir_upval_t *upvals = mx_ir_alloc(d->vm, sizeof(mx_ir_upval_t) * fn->upvals.len);
        mx_kind_t *seen = mx_ir_alloc(d->vm, sizeof(mx_kind_t) * fn->upvals.len);
        for (uint32_t i = 0; i < fn->upvals.len; i++) {
            upvals[i] = fn->upvals.ptr[i];
            upvals[i].name = mx_gen_name(d, fn->upvals.ptr[i].name);
            seen[i] = MX_KIND_NIL;
        }
        func->upvals = upvals;
        func->upval_seen = seen;
    }
}

mx_ir_block_t *mx_parse_fn_close(mx_parse_t *d, uint32_t stop) {
    mx_t *vm = d->vm;
    mx_parse_fn_t *fn = d->fn;
    mx_ir_func_t *func = fn->func;
    func->nregs = fn->nregs;
    func->nparams = fn->nparams;
    func->is_vararg = fn->is_vararg;
    func->has_cells = fn->has_cells;
    func->keeps_varargs = fn->is_vararg && (fn->has_pack_name || !fn->has_pack_index) && !fn->has_pack_escape && !mx_lua_of(vm)->is_ext;
    mx_parse_fn_upvals(d, fn);
    if (fn->locals.len != 0) {
        mx_ir_local_t *locals = mx_ir_alloc(vm, sizeof(mx_ir_local_t) * fn->locals.len);
        memcpy(locals, fn->locals.ptr, sizeof(mx_ir_local_t) * fn->locals.len);
        func->locals = (mx_ir_locals_t) { .ptr = locals, .len = fn->locals.len };
    }
    func->stop = stop;
    mx_ir_blocks_place(vm, &d->blocks, fn->first_block, func);
    mx_arena_release(&vm->arenas.scratch, fn->mark);
    d->fn = fn->prev;
    return func->head;
}

void mx_parse_scope_open(mx_parse_t *d, mx_parse_scope_t *scope, bool is_loop) {
    *scope = (mx_parse_scope_t) {
        .prev = d->fn->scope,
        .nvars = d->vars.len,
        .first_label = d->labels.len,
        .first_goto = d->gotos.len,
        .is_loop = is_loop,
    };
    d->fn->scope = scope;
}

uint32_t mx_parse_reg_level(mx_parse_t *d, uint32_t nvars) {
    for (uint32_t i = nvars; i > d->fn->first_var; i--) {
        if (d->vars.ptr[i - 1].reg != UINT32_MAX) {
            return d->vars.ptr[i - 1].reg + 1;
        }
    }
    return 1;
}

void mx_parse_close_regs(mx_parse_t *d, uint32_t from) {
    mx_ir_arg_t *args = mx_gen_args(d, 1);
    args[0] = mx_gen_int((int64_t)from);
    mx_gen_instr(d, MX_IR_INSTR_OPCODE_CLOSE, mx_gen_none(), args, mx_ir_pos_of(mx_gen_here(d), (mx_varname_t) {}, (mx_varname_t) {}));
}

void mx_parse_keep(mx_parse_t *d, uint32_t from, uint32_t to) {
    if (from < to) {
        mx_ir_arg_t *args = mx_gen_args(d, 2);
        args[0] = mx_gen_int((int64_t)from);
        args[1] = mx_gen_int((int64_t)to);
        mx_gen_instr(d, MX_IR_INSTR_OPCODE_KEEP, mx_gen_none(), args, mx_ir_pos_of(mx_gen_here(d), (mx_varname_t) {}, (mx_varname_t) {}));
    }
}

bool mx_parse_has_close(mx_parse_t *d, uint32_t from, uint32_t to) {
    for (uint32_t i = from; i < to; i++) {
        if (d->vars.ptr[i].is_close) {
            return true;
        }
    }
    return false;
}

uint32_t mx_parse_vars_level(mx_parse_t *d, uint32_t from, uint32_t to) {
    for (uint32_t i = from; i < to; i++) {
        if (d->vars.ptr[i].reg != UINT32_MAX) {
            return d->vars.ptr[i].reg;
        }
    }
    return mx_parse_reg_level(d, from);
}

void mx_parse_close_vars(mx_parse_t *d, uint32_t from, uint32_t to, bool has_capture) {
    for (uint32_t i = to; i > from; i--) {
        mx_parse_var_t *var = &d->vars.ptr[i - 1];
        if (var->is_close) {
            mx_ir_arg_t args[1] = {mx_gen_reg_arg(var->reg)};
            mx_gen_call_prim(d, mx_prim_close_call, args, 1, mx_gen_here(d));
        }
    }
    if (has_capture) {
        mx_parse_close_regs(d, mx_parse_vars_level(d, from, to));
    }
}

bool mx_parse_inside_close(mx_parse_t *d) {
    return mx_parse_has_close(d, d->fn->first_var, d->vars.len);
}

void mx_parse_tramp_close(mx_parse_t *d, mx_parse_goto_t *g, uint32_t from, uint32_t to, bool has_capture) {
    if (has_capture || mx_parse_has_close(d, from, to)) {
        mx_ir_block_t *saved = d->fn->cur;
        d->fn->cur = g->tramp;
        mx_parse_close_vars(d, from, to, has_capture);
        g->tramp = mx_gen_cur(d);
        d->fn->cur = saved;
    }
}

mx_parse_label_t *mx_parse_label_find(mx_parse_t *d, const char *name, uint32_t from) {
    for (uint32_t i = from; i < d->labels.len; i++) {
        if (d->labels.ptr[i].name == name) {
            return &d->labels.ptr[i];
        }
    }
    return NULL;
}

void mx_parse_label_push(mx_parse_t *d, mx_parse_label_t label) {
    if (d->labels.len == d->labels.cap) {
        d->labels.cap = d->labels.cap * 2 + 16;
        d->labels.ptr = mx_scratch_resize(d->vm, d->labels.ptr, sizeof(mx_parse_label_t) * d->labels.len, sizeof(mx_parse_label_t) * d->labels.cap);
    }
    d->labels.ptr[d->labels.len] = label;
    d->labels.len += 1;
}

mx_ir_block_t *mx_parse_here_block(mx_parse_t *d) {
    if (d->fn->cur == NULL || d->fn->cur->code_len != 0) {
        mx_ir_block_t *block = mx_gen_block(d);
        mx_gen_enter(d, block);
        return block;
    } else {
        return d->fn->cur;
    }
}

mx_error_t *mx_parse_gotos_solve(mx_parse_t *d, mx_parse_scope_t *scope) {
    bool has_close = scope->has_capture || mx_parse_has_close(d, scope->nvars, d->vars.len);
    uint32_t i = scope->first_goto;
    while (i < d->gotos.len) {
        mx_parse_goto_t *g = &d->gotos.ptr[i];
        mx_parse_label_t *label = mx_parse_label_find(d, g->name, scope->first_label);
        if (label != NULL) {
            if (g->nvars < label->nvars) {
                const char *var;
                if (d->vars.ptr[g->nvars].name == d->gall) {
                    var = "*";
                } else {
                    var = d->vars.ptr[g->nvars].name;
                }
                return mx_parse_semerror(d, "<goto %s> at line %u jumps into the scope of '%s'", g->name, g->line, var);
            }
            if (has_close && label->nvars < g->nvars) {
                mx_parse_tramp_close(d, g, label->nvars, g->nvars, scope->has_capture);
            }
            mx_ir_block_t *saved = d->fn->cur;
            d->fn->cur = g->tramp;
            mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_JUMP, .targets = {label->block, NULL}, .range = g->range });
            d->fn->cur = saved;
            memmove(&d->gotos.ptr[i], &d->gotos.ptr[i + 1], sizeof(mx_parse_goto_t) * (d->gotos.len - i - 1));
            d->gotos.len -= 1;
        } else {
            if (g->nvars > scope->nvars) {
                mx_parse_tramp_close(d, g, scope->nvars, g->nvars, scope->has_capture);
                g->nvars = scope->nvars;
            }
            i += 1;
        }
    }
    return NULL;
}

void mx_parse_vars_pop(mx_parse_t *d, uint32_t to) {
    mx_parse_fn_t *fn = d->fn;
    while (d->vars.len > to) {
        d->vars.len -= 1;
        mx_parse_var_t *var = &d->vars.ptr[d->vars.len];
        mx_scratch_name_of(var->name)->bound = var->shadow;
        if (var->is_global) {
            d->nglobals -= 1;
        } else if (!var->is_uncounted && (var->name != d->pack_name || fn->prev != NULL)) {
            fn->nlocals -= 1;
        }
        if (var->local != UINT32_MAX) {
            fn->locals.ptr[var->local].stop = d->lex.last_stop;
        }
    }
}

mx_error_t *mx_parse_scope_close(mx_parse_t *d) {
    mx_parse_fn_t *fn = d->fn;
    mx_parse_scope_t *scope = fn->scope;
    uint32_t level = mx_parse_vars_level(d, scope->nvars, d->vars.len);
    if (fn->cur != NULL) {
        mx_parse_keep(d, level, mx_gen_nactive_regs(d));
        mx_parse_close_vars(d, scope->nvars, d->vars.len, scope->has_capture && scope->prev != NULL);
    }
    if (scope->is_loop) {
        mx_parse_label_push(
            d,
            (mx_parse_label_t) {
                .name = d->break_name,
                .block = mx_parse_here_block(d),
                .nvars = scope->nvars,
            }
        );
    }
    mx_error_t *error = mx_parse_gotos_solve(d, scope);
    if (error != NULL) {
        return error;
    }
    d->labels.len = scope->first_label;
    mx_parse_vars_pop(d, scope->nvars);
    fn->free_reg = mx_gen_nactive_regs(d);
    fn->scope = scope->prev;
    if (scope->prev == NULL && d->gotos.len > scope->first_goto) {
        mx_parse_goto_t *g = &d->gotos.ptr[scope->first_goto];
        return mx_parse_semerror(d, "no visible label '%s' for <goto> at line %u", g->name, g->line);
    }
    return NULL;
}

mx_parse_var_t *mx_parse_var_push(mx_parse_t *d, const char *name, uint32_t reg) {
    if (d->vars.len == d->vars.cap) {
        d->vars.cap = d->vars.cap * 2 + 32;
        d->vars.ptr = mx_scratch_resize(d->vm, d->vars.ptr, sizeof(mx_parse_var_t) * d->vars.len, sizeof(mx_parse_var_t) * d->vars.cap);
    }
    mx_scratch_name_t *info = mx_scratch_name_of(name);
    mx_parse_var_t *var = &d->vars.ptr[d->vars.len];
    var->name = name;
    var->captured = NULL;
    var->value = mx_obj_of_nil();
    var->reg = reg;
    var->local = UINT32_MAX;
    var->shadow = info->bound;
    var->is_const = false;
    var->is_close = false;
    var->is_global = false;
    var->is_ctc = false;
    var->is_uncounted = false;
    var->is_assigned = false;
    var->is_self_used = false;
    var->start = 0;
    info->bound = d->vars.len;
    d->vars.len += 1;
    return var;
}

mx_error_t *mx_parse_var_new(mx_parse_t *d, const char *name, uint32_t reg, bool is_const, bool is_close, uint32_t start) {
    mx_parse_fn_t *fn = d->fn;
    if (fn->nlocals >= MX_PARSE_LOCALS_MAX) {
        return mx_parse_limit(d, MX_PARSE_LOCALS_MAX, "local variables");
    }
    if (fn->locals.len == fn->locals.cap) {
        fn->locals.cap = fn->locals.cap * 2 + 8;
        fn->locals.ptr = mx_scratch_resize(d->vm, fn->locals.ptr, sizeof(mx_ir_local_t) * fn->locals.len, sizeof(mx_ir_local_t) * fn->locals.cap);
    }
    mx_ir_local_t *local = &fn->locals.ptr[fn->locals.len];
    local->name = mx_gen_name(d, name);
    local->reg = reg;
    local->start = start;
    local->stop = UINT32_MAX;
    local->is_param = false;
    local->is_pack = false;
    mx_parse_var_t *var = mx_parse_var_push(d, name, reg);
    var->local = fn->locals.len;
    var->is_const = is_const;
    var->is_close = is_close;
    var->start = start;
    fn->locals.len += 1;
    if (name != d->pack_name || fn->prev != NULL) {
        fn->nlocals += 1;
    }
    return NULL;
}

mx_error_t *mx_parse_var_const(mx_parse_t *d, const char *name, mx_obj_t value) {
    mx_parse_var_t *var = mx_parse_var_push(d, name, UINT32_MAX);
    var->value = value;
    var->is_const = true;
    var->is_ctc = true;
    d->fn->nlocals += 1;
    return NULL;
}

mx_error_t *mx_parse_var_global(mx_parse_t *d, const char *name, bool is_const) {
    mx_parse_var_t *var = mx_parse_var_push(d, name, UINT32_MAX);
    var->is_const = is_const;
    var->is_global = true;
    d->nglobals += 1;
    return NULL;
}

void mx_parse_mark_capture(mx_parse_fn_t *fn, uint32_t index) {
    mx_parse_scope_t *scope = fn->scope;
    while (scope->nvars > index) {
        scope = scope->prev;
    }
    scope->has_capture = true;
    fn->has_cells = true;
}

mx_ir_var_t *mx_parse_captured(mx_parse_t *d, mx_parse_var_t *var) {
    if (var->captured == NULL) {
        var->captured = mx_ir_alloc(d->vm, sizeof(mx_ir_var_t));
        *var->captured = (mx_ir_var_t) { .is_assigned = var->is_assigned };
    }
    return var->captured;
}

mx_parse_upval_t mx_parse_upval_new(mx_parse_t *d, mx_parse_fn_t *fn, const char *name, mx_ir_var_t *var, uint32_t index, bool is_local, bool is_const) {
    if (fn->upvals.len >= 255) {
        mx_parse_fn_t *saved = d->fn;
        d->fn = fn;
        mx_error_t *error = mx_parse_limit(d, 255, "upvalues");
        d->fn = saved;
        return (mx_parse_upval_t) { .error = error, .index = UINT32_MAX };
    }
    if (fn->upvals.len == fn->upvals.cap) {
        fn->upvals.cap = fn->upvals.cap * 2 + 4;
        fn->upvals.ptr = mx_scratch_resize(d->vm, fn->upvals.ptr, sizeof(mx_ir_upval_t) * fn->upvals.len, sizeof(mx_ir_upval_t) * fn->upvals.cap);
        fn->upvals.is_const = mx_scratch_resize(d->vm, fn->upvals.is_const, sizeof(bool) * fn->upvals.len, sizeof(bool) * fn->upvals.cap);
    }
    uint32_t at = fn->upvals.len;
    fn->upvals.ptr[at] = (mx_ir_upval_t) {
        .name = name,
        .var = var,
        .index = index,
        .is_local = is_local,
    };
    fn->upvals.is_const[at] = is_const;
    fn->upvals.len += 1;
    return (mx_parse_upval_t) { .error = NULL, .index = at };
}

mx_error_t *mx_parse_resolve(mx_parse_t *d, mx_parse_fn_t *fn, const char *name, bool is_base, int64_t *coll, mx_parse_found_t *out) {
    uint32_t scan_from = d->vars.len;
    if (d->nglobals == 0) {
        uint32_t bound = mx_scratch_name_of(name)->bound;
        if (bound != UINT32_MAX && bound >= fn->first_var) {
            scan_from = bound + 1;
        } else {
            scan_from = fn->first_var;
        }
    }
    for (uint32_t i = scan_from; i > fn->first_var; i--) {
        mx_parse_var_t *var = &d->vars.ptr[i - 1];
        if (var->is_global) {
            if (var->name == d->gall) {
                if (*coll < 0) {
                    *coll = (int64_t)(i - 1);
                }
            } else if (var->name == name) {
                *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_GLOBAL, .index = i - 1, .is_const = var->is_const };
                return NULL;
            } else if (*coll == -1) {
                *coll = -2;
            }
        } else if (var->name == name) {
            if (var->is_ctc) {
                *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_CONST, .index = i - 1, .is_const = true };
            } else {
                if (!is_base) {
                    mx_parse_mark_capture(fn, i - 1);
                    fn->has_pack_escape = fn->has_pack_escape || var->reg == fn->pack_reg;
                }
                *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_LOCAL, .index = i - 1, .is_const = var->is_const };
            }
            return NULL;
        }
    }
    for (uint32_t i = 0; i < fn->upvals.len; i++) {
        if (fn->upvals.ptr[i].name == name) {
            *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_UPVAL, .index = i, .is_const = fn->upvals.is_const[i] };
            return NULL;
        }
    }
    if (fn->prev == NULL) {
        *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_GLOBAL, .index = UINT32_MAX };
        return NULL;
    }
    mx_parse_found_t up;
    mx_error_t *error = mx_parse_resolve(d, fn->prev, name, false, coll, &up);
    if (error != NULL) {
        return error;
    } else if (up.kind == MX_PARSE_FOUND_LOCAL) {
        mx_parse_var_t *var = &d->vars.ptr[up.index];
        mx_parse_upval_t got = mx_parse_upval_new(d, fn, name, mx_parse_captured(d, var), var->reg, true, up.is_const);
        if (up.index == fn->self_var) {
            fn->self_upval = got.index;
        }
        *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_UPVAL, .index = got.index, .is_const = up.is_const };
        return got.error;
    } else if (up.kind == MX_PARSE_FOUND_UPVAL) {
        mx_parse_upval_t got = mx_parse_upval_new(d, fn, name, fn->prev->upvals.ptr[up.index].var, up.index, false, up.is_const);
        *out = (mx_parse_found_t) { .kind = MX_PARSE_FOUND_UPVAL, .index = got.index, .is_const = up.is_const };
        return got.error;
    } else {
        *out = up;
        return NULL;
    }
}

mx_error_t *mx_parse_var_exp(mx_parse_t *d, const char *name, uint32_t start, const mx_parse_found_t *found, mx_parse_exp_t *e) {
    switch (found->kind) {
        case MX_PARSE_FOUND_LOCAL: {
            mx_gen_exp_set(e, mx_gen_reg_arg(d->vars.ptr[found->index].reg), start);
            e->kind = MX_PARSE_EXP_LOCAL;
            e->name = mx_gen_varname(d, name, MX_VARHINT_LOCAL);
            break;
        }
        case MX_PARSE_FOUND_CONST: {
            mx_gen_exp_set(e, mx_gen_lit(d->vars.ptr[found->index].value), start);
            e->name = mx_gen_varname(d, name, MX_VARHINT_NONE);
            e->is_var = true;
            break;
        }
        default: {
            mx_gen_exp_init(e, MX_PARSE_EXP_UPVAL, start);
            e->index = found->index;
            e->name = mx_gen_varname(d, name, MX_VARHINT_UPVALUE);
            break;
        }
    }
    e->is_const = found->is_const;
    return NULL;
}

mx_error_t *mx_parse_env_exp(mx_parse_t *d, const char *name, uint32_t start, mx_parse_exp_t *e) {
    int64_t coll = -1;
    mx_parse_found_t found;
    mx_error_t *error = mx_parse_resolve(d, d->fn, d->env_name, true, &coll, &found);
    if (error != NULL) {
        return error;
    } else if (found.kind == MX_PARSE_FOUND_GLOBAL) {
        return mx_parse_semerror(d, "_ENV is global when accessing variable '%s'", name);
    }
    mx_parse_var_exp(d, d->env_name, start, &found, e);
    mx_parse_indexed(d, e, mx_gen_name_lit(d, name), name, mx_gen_varname(d, name, MX_VARHINT_GLOBAL), start);
    return NULL;
}

mx_error_t *mx_parse_name_exp(mx_parse_t *d, const char *name, uint32_t start, mx_parse_exp_t *e) {
    int64_t coll = -1;
    mx_parse_found_t found;
    mx_error_t *error = mx_parse_resolve(d, d->fn, name, true, &coll, &found);
    if (error != NULL) {
        return error;
    } else if (found.kind == MX_PARSE_FOUND_UPVAL && found.index == d->fn->self_upval && !d->vars.ptr[d->fn->self_var].is_assigned) {
        d->vars.ptr[d->fn->self_var].is_self_used = true;
        mx_gen_exp_set(e, mx_gen_reg_arg(0), start);
        e->name = mx_gen_varname(d, name, MX_VARHINT_UPVALUE);
        e->is_var = true;
        e->is_self = true;
        return NULL;
    } else if (found.kind != MX_PARSE_FOUND_GLOBAL) {
        return mx_parse_var_exp(d, name, start, &found, e);
    } else if (found.index == UINT32_MAX && coll == -2) {
        return mx_parse_semerror(d, "variable '%s' not declared", name);
    }
    bool is_const;
    if (found.index != UINT32_MAX) {
        is_const = found.is_const;
    } else {
        is_const = coll >= 0 && d->vars.ptr[coll].is_const;
    }
    error = mx_parse_env_exp(d, name, start, e);
    e->is_const = is_const;
    return error;
}

mx_parse_var_t *mx_parse_target_var(mx_parse_t *d, const mx_parse_exp_t *e) {
    const mx_parse_fn_t *fn = d->fn;
    uint32_t to = d->vars.len;
    uint32_t reg;
    if (e->is_self) {
        return &d->vars.ptr[fn->self_var];
    } else if (e->kind == MX_PARSE_EXP_LOCAL) {
        reg = (uint32_t)e->arg.reg;
    } else if (e->kind == MX_PARSE_EXP_UPVAL) {
        uint32_t index = e->index;
        while (!fn->upvals.ptr[index].is_local && fn->prev != NULL) {
            index = fn->upvals.ptr[index].index;
            fn = fn->prev;
        }
        if (fn->prev == NULL) {
            return NULL;
        }
        reg = fn->upvals.ptr[index].index;
        to = fn->first_var;
        fn = fn->prev;
    } else {
        return NULL;
    }
    for (uint32_t i = to; i > fn->first_var; i--) {
        if (d->vars.ptr[i - 1].reg == reg) {
            return &d->vars.ptr[i - 1];
        }
    }
    return NULL;
}

void mx_parse_note_assigned(mx_parse_t *d, const mx_parse_exp_t *e) {
    mx_parse_var_t *var = mx_parse_target_var(d, e);
    if (var != NULL && var->is_self_used && !var->is_assigned) {
        mx_parse_starts_t *starts = &d->assigned;
        if (starts->len == starts->cap) {
            starts->cap = starts->cap * 2 + 8;
            starts->ptr = mx_scratch_resize(d->vm, starts->ptr, sizeof(uint32_t) * starts->len, sizeof(uint32_t) * starts->cap);
        }
        starts->ptr[starts->len] = var->start;
        starts->len += 1;
        d->has_self_set = true;
    }
    if (var != NULL) {
        var->is_assigned = true;
    }
    if (var != NULL && var->captured != NULL) {
        var->captured->is_assigned = true;
    }
}

uint32_t mx_parse_self_var(const mx_parse_t *d, uint32_t start) {
    for (uint32_t i = 0; i < d->assigned.len; i++) {
        if (d->assigned.ptr[i] == start) {
            return UINT32_MAX;
        }
    }
    return d->vars.len - 1;
}

mx_error_t *mx_parse_check_readonly(mx_parse_t *d, const mx_parse_exp_t *e) {
    if (e->is_const && e->name.name != NULL) {
        return mx_parse_semerror(d, "attempt to assign to const variable '%s'", e->name.name);
    } else if (e->is_const) {
        return mx_parse_semerror(d, "attempt to assign to const variable '%s'", "?");
    } else {
        mx_parse_note_assigned(d, e);
        return NULL;
    }
}

bool mx_parse_is_var(const mx_parse_exp_t *e) {
    return e->kind == MX_PARSE_EXP_LOCAL || e->kind == MX_PARSE_EXP_UPVAL || e->kind == MX_PARSE_EXP_INDEX || e->is_var;
}

mx_varname_t mx_parse_operand_name(mx_parse_t *d, const mx_parse_exp_t *e) {
    if (e->name.kind != MX_VARHINT_NONE) {
        return e->name;
    } else if (e->kind == MX_PARSE_EXP_VALUE && e->arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_string(e->arg.lit)) {
        return (mx_varname_t) {
            .name = mx_gen_name(d, mx_scratch_intern(d->vm, mx_obj_get_string(e->arg.lit)->buf)),
            .kind = MX_VARHINT_CONSTANT,
        };
    } else {
        return (mx_varname_t) {};
    }
}

void mx_parse_arg_push(mx_parse_t *d, mx_ir_arg_t arg) {
    if (d->args.len == d->args.cap) {
        d->args.cap = d->args.cap * 2 + 32;
        d->args.ptr = mx_scratch_resize(d->vm, d->args.ptr, sizeof(mx_ir_arg_t) * d->args.len, sizeof(mx_ir_arg_t) * d->args.cap);
    }
    d->args.ptr[d->args.len] = arg;
    d->args.len += 1;
}

mx_error_t *mx_parse_funcargs(mx_parse_t *d, mx_parse_exp_t *e, mx_ir_arg_t self, uint32_t call_at) {
    mx_varname_t callee = e->name;
    uint32_t callee_at = mx_gen_here(d);
    bool is_silent = mx_gen_is_silent(d, e);
    mx_gen_to_arg(d, e);
    mx_ir_arg_t fn_arg = e->arg;
    uint32_t first = d->args.len;
    uint32_t nfixed = 0;
    if (self.type != MX_IR_ARG_TYPE_NONE) {
        mx_parse_arg_push(d, self);
        nfixed += 1;
    }
    mx_parse_exp_t last;
    mx_gen_exp_init(&last, MX_PARSE_EXP_VOID, d->lex.tok.start);
    mx_error_t *error = NULL;
    switch (d->lex.tok.type) {
        case MX_LEX_TYPE_LPAREN: {
            uint32_t open_at = d->lex.tok.start;
            error = mx_lex_next(&d->lex);
            if (is_silent && error == NULL && mx_gen_is_split(d, callee_at, d->lex.tok.start)) {
                mx_gen_line(d, callee_at);
            }
            if (error == NULL && d->lex.tok.type != MX_LEX_TYPE_RPAREN) {
                error = mx_parse_expr(d, &last);
                while (error == NULL && d->lex.tok.type == MX_LEX_TYPE_COMMA) {
                    error = mx_lex_next(&d->lex);
                    if (error == NULL) {
                        error = mx_parse_regs_check(d, d->fn->nlocals + nfixed + 2);
                    }
                    if (error == NULL) {
                        mx_gen_line_load(d, &last);
                        mx_gen_to_arg(d, &last);
                        mx_parse_arg_push(d, last.arg);
                        nfixed += 1;
                        error = mx_parse_expr(d, &last);
                    }
                }
            }
            if (error == NULL) {
                error = mx_parse_check_match(d, MX_LEX_TYPE_RPAREN, MX_LEX_TYPE_LPAREN, open_at);
            }
            break;
        }
        case MX_LEX_TYPE_LBRACE: {
            error = mx_parse_constructor(d, &last);
            break;
        }
        case MX_LEX_TYPE_STRING: {
            mx_gen_exp_set(&last, mx_gen_lit(mx_lex_tok_value(&d->lex.tok)), d->lex.tok.start);
            d->fn->nconsts += 1;
            error = mx_lex_next(&d->lex);
            break;
        }
        default: {
            error = mx_lex_error_near(&d->lex, "function arguments expected");
            break;
        }
    }
    if (error == NULL && last.kind != MX_PARSE_EXP_VOID) {
        error = mx_parse_regs_check(d, d->fn->nlocals + nfixed + 2);
    }
    if (error != NULL) {
        return error;
    }
    if (mx_gen_is_multi(&last)) {
        mx_gen_to_spread(d, &last);
    } else if (last.kind != MX_PARSE_EXP_VOID) {
        if (mx_gen_is_split(d, call_at, mx_gen_here(d)) && mx_gen_is_silent(d, &last)) {
            mx_gen_line(d, mx_gen_here(d));
        }
        mx_gen_to_arg(d, &last);
    }
    uint32_t nargs;
    if (last.kind != MX_PARSE_EXP_VOID) {
        nargs = nfixed + 1;
    } else {
        nargs = nfixed;
    }
    mx_parse_call_t *call = mx_scratch_alloc(d->vm, sizeof(mx_parse_call_t));
    *call = (mx_parse_call_t) {
        .args = mx_gen_args(d, nargs + 1),
        .range = mx_ir_pos_of(call_at, callee, (mx_varname_t) {}),
        .nargs = nargs,
    };
    call->args[0] = fn_arg;
    for (uint32_t i = 0; i < nfixed; i++) {
        call->args[i + 1] = d->args.ptr[first + i];
    }
    d->args.len = first;
    if (last.kind != MX_PARSE_EXP_VOID) {
        call->args[nargs] = last.arg;
    }
    mx_gen_exp_init(e, MX_PARSE_EXP_CALL, call_at);
    e->call = call;
    return NULL;
}

mx_error_t *mx_parse_primary(mx_parse_t *d, mx_parse_exp_t *e) {
    uint32_t start = d->lex.tok.start;
    switch (d->lex.tok.type) {
        case MX_LEX_TYPE_LPAREN: {
            mx_error_t *error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_expr(d, e);
            }
            if (error == NULL) {
                error = mx_parse_check_match(d, MX_LEX_TYPE_RPAREN, MX_LEX_TYPE_LPAREN, start);
            }
            if (error == NULL) {
                mx_gen_discharge(d, e);
            }
            return error;
        }
        case MX_LEX_TYPE_NAME: {
            const char *name = d->lex.tok.name;
            mx_error_t *error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_name_exp(d, name, start, e);
            }
            return error;
        }
        default: {
            return mx_lex_error_near(&d->lex, "unexpected symbol");
        }
    }
}

mx_lex_name_t mx_parse_field_name(mx_parse_t *d) {
    return mx_lex_name(&d->lex);
}

mx_error_t *mx_parse_index_key(mx_parse_t *d, mx_parse_exp_t *key) {
    mx_error_t *error = mx_lex_next(&d->lex);
    if (error == NULL) {
        error = mx_parse_expr(d, key);
    }
    if (error == NULL) {
        mx_gen_to_arg(d, key);
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_RBRACKET);
    }
    return error;
}

void mx_parse_index_base(mx_parse_t *d, mx_parse_exp_t *e) {
    if (e->kind == MX_PARSE_EXP_LOCAL && e->arg.reg == d->fn->pack_reg) {
        e->kind = MX_PARSE_EXP_VALUE;
    } else if (e->kind != MX_PARSE_EXP_UPVAL) {
        mx_gen_to_arg(d, e);
    }
}

void mx_parse_indexed(mx_parse_t *d, mx_parse_exp_t *e, mx_ir_arg_t key, const char *key_name, mx_varname_t name, uint32_t at) {
    mx_varname_t base = mx_parse_operand_name(d, e);
    bool is_up = e->kind == MX_PARSE_EXP_UPVAL && key_name != NULL && mx_gen_is_short_key(key_name);
    if (!is_up) {
        mx_gen_to_arg(d, e);
    }
    mx_ir_arg_t table = e->arg;
    uint32_t index = e->index;
    mx_gen_exp_set(e, table, at);
    e->kind = MX_PARSE_EXP_INDEX;
    e->index = index;
    e->is_up = is_up;
    e->key = key;
    e->base = base;
    e->name = name;
}

mx_varname_t mx_parse_key_name(mx_parse_t *d, const mx_parse_exp_t *key) {
    bool is_index = key->arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_int(key->arg.lit) && (uint64_t)mx_obj_get_int(key->arg.lit) <= MX_PARSE_INDEX_MAX;
    if (is_index) {
        return mx_gen_varname(d, d->index_name, MX_VARHINT_FIELD);
    } else {
        return mx_gen_varname(d, d->unknown_name, MX_VARHINT_FIELD);
    }
}

mx_error_t *mx_parse_suffixed(mx_parse_t *d, mx_parse_exp_t *e) {
    mx_error_t *error = mx_parse_primary(d, e);
    while (error == NULL) {
        switch (d->lex.tok.type) {
            case MX_LEX_TYPE_DOT: {
                mx_parse_index_base(d, e);
                error = mx_lex_next(&d->lex);
                if (error == NULL) {
                    uint32_t at = d->lex.tok.start;
                    mx_lex_name_t field = mx_parse_field_name(d);
                    error = field.error;
                    if (error == NULL) {
                        mx_parse_indexed(d, e, mx_gen_name_lit(d, field.name), field.name, mx_gen_varname(d, field.name, MX_VARHINT_FIELD), at);
                    }
                }
                break;
            }
            case MX_LEX_TYPE_LBRACKET: {
                mx_parse_index_base(d, e);
                mx_parse_exp_t key;
                mx_gen_exp_init(&key, MX_PARSE_EXP_VOID, d->lex.tok.start);
                error = mx_parse_index_key(d, &key);
                if (error == NULL && key.arg.type == MX_IR_ARG_TYPE_LIT && mx_obj_is_string(key.arg.lit)) {
                    const mx_str_t *text = mx_obj_get_string(key.arg.lit);
                    const char *key_name = mx_scratch_intern_range(d->vm, text->buf, text->len);
                    mx_parse_indexed(d, e, mx_gen_name_lit(d, key_name), key_name, mx_gen_varname(d, key_name, MX_VARHINT_FIELD), mx_gen_here(d));
                } else if (error == NULL) {
                    mx_parse_indexed(d, e, key.arg, NULL, mx_parse_key_name(d, &key), mx_gen_here(d));
                }
                break;
            }
            case MX_LEX_TYPE_COLON: {
                error = mx_lex_next(&d->lex);
                uint32_t at = d->lex.tok.start;
                mx_lex_name_t method = (mx_lex_name_t) {};
                if (error == NULL) {
                    method = mx_parse_field_name(d);
                    error = method.error;
                }
                if (error == NULL) {
                    mx_varname_t base = mx_parse_operand_name(d, e);
                    mx_gen_to_any(d, e);
                    mx_ir_arg_t self = e->arg;
                    mx_ir_arg_t func = mx_gen_reg_arg(mx_gen_reg(d));
                    mx_gen_table_get_into(d, self, mx_gen_name_lit(d, method.name), mx_ir_pos_of(at, base, (mx_varname_t) {}), (uint32_t)func.reg);
                    mx_gen_exp_set(e, func, at);
                    if (mx_gen_is_short_key(method.name)) {
                        e->name = mx_gen_varname(d, method.name, MX_VARHINT_METHOD);
                    } else {
                        e->name = mx_gen_varname(d, method.name, MX_VARHINT_FIELD);
                    }
                    error = mx_parse_funcargs(d, e, self, d->lex.tok.stop - 1);
                }
                break;
            }
            case MX_LEX_TYPE_LPAREN:
            case MX_LEX_TYPE_STRING:
            case MX_LEX_TYPE_LBRACE: {
                error = mx_parse_funcargs(d, e, mx_gen_none(), d->lex.tok.stop - 1);
                break;
            }
            default: {
                return NULL;
            }
        }
    }
    return error;
}

mx_error_t *mx_parse_simple(mx_parse_t *d, mx_parse_exp_t *e) {
    uint32_t start = d->lex.tok.start;
    switch (d->lex.tok.type) {
        case MX_LEX_TYPE_NUMBER:
        case MX_LEX_TYPE_STRING: {
            mx_gen_exp_set(e, mx_gen_lit(mx_lex_tok_value(&d->lex.tok)), start);
            if (!mx_obj_is_int(e->arg.lit)) {
                d->fn->nconsts += 1;
            }
            return mx_lex_next(&d->lex);
        }
        case MX_LEX_TYPE_NIL: {
            mx_gen_exp_set(e, mx_gen_lit(mx_obj_of_nil()), start);
            return mx_lex_next(&d->lex);
        }
        case MX_LEX_TYPE_TRUE: {
            mx_gen_exp_set(e, mx_gen_lit(mx_obj_of_boolean(true)), start);
            return mx_lex_next(&d->lex);
        }
        case MX_LEX_TYPE_FALSE: {
            mx_gen_exp_set(e, mx_gen_lit(mx_obj_of_boolean(false)), start);
            return mx_lex_next(&d->lex);
        }
        case MX_LEX_TYPE_DOTS: {
            if (!d->fn->is_vararg) {
                return mx_lex_error_near(&d->lex, "cannot use '...' outside a vararg function");
            }
            mx_gen_exp_init(e, MX_PARSE_EXP_VARARG, start);
            return mx_lex_next(&d->lex);
        }
        case MX_LEX_TYPE_LBRACE: {
            return mx_parse_constructor(d, e);
        }
        case MX_LEX_TYPE_FUNCTION: {
            mx_error_t *error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_body(d, e, false, UINT32_MAX, mx_parse_line(d, start), start);
            }
            return error;
        }
        case MX_LEX_TYPE_IF: {
            if (!mx_lua_of(d->vm)->is_ext) {
                return mx_parse_suffixed(d, e);
            }
            uint32_t reg = mx_gen_reg(d);
            mx_error_t *error = mx_parse_value_if(d, e, reg);
            mx_gen_exp_set(e, mx_gen_reg_arg(reg), start);
            return error;
        }
        case MX_LEX_TYPE_DO: {
            if (!mx_lua_of(d->vm)->is_ext) {
                return mx_parse_suffixed(d, e);
            }
            uint32_t reg = mx_gen_reg(d);
            mx_error_t *error = mx_parse_value_do(d, reg);
            mx_gen_exp_set(e, mx_gen_reg_arg(reg), start);
            return error;
        }
        default: {
            return mx_parse_suffixed(d, e);
        }
    }
}

const mx_parse_prios_t mx_parse_prios[MX_LEX_TYPE_COUNT] = {
    [MX_LEX_TYPE_OR] = {MX_PARSE_PRIO_OR, MX_PARSE_PRIO_OR},
    [MX_LEX_TYPE_AND] = {MX_PARSE_PRIO_AND, MX_PARSE_PRIO_AND},
    [MX_LEX_TYPE_LT] = {MX_PARSE_PRIO_CMP, MX_PARSE_PRIO_CMP},
    [MX_LEX_TYPE_GT] = {MX_PARSE_PRIO_CMP, MX_PARSE_PRIO_CMP},
    [MX_LEX_TYPE_LE] = {MX_PARSE_PRIO_CMP, MX_PARSE_PRIO_CMP},
    [MX_LEX_TYPE_GE] = {MX_PARSE_PRIO_CMP, MX_PARSE_PRIO_CMP},
    [MX_LEX_TYPE_NE] = {MX_PARSE_PRIO_CMP, MX_PARSE_PRIO_CMP},
    [MX_LEX_TYPE_EQ2] = {MX_PARSE_PRIO_CMP, MX_PARSE_PRIO_CMP},
    [MX_LEX_TYPE_PIPE] = {MX_PARSE_PRIO_BOR, MX_PARSE_PRIO_BOR},
    [MX_LEX_TYPE_TILDE] = {MX_PARSE_PRIO_BXOR, MX_PARSE_PRIO_BXOR},
    [MX_LEX_TYPE_AMP] = {MX_PARSE_PRIO_BAND, MX_PARSE_PRIO_BAND},
    [MX_LEX_TYPE_SHL] = {MX_PARSE_PRIO_SHIFT, MX_PARSE_PRIO_SHIFT},
    [MX_LEX_TYPE_SHR] = {MX_PARSE_PRIO_SHIFT, MX_PARSE_PRIO_SHIFT},
    [MX_LEX_TYPE_CONCAT] = {MX_PARSE_PRIO_CONCAT, MX_PARSE_PRIO_CONCAT_RIGHT},
    [MX_LEX_TYPE_PLUS] = {MX_PARSE_PRIO_ADD, MX_PARSE_PRIO_ADD},
    [MX_LEX_TYPE_MINUS] = {MX_PARSE_PRIO_ADD, MX_PARSE_PRIO_ADD},
    [MX_LEX_TYPE_STAR] = {MX_PARSE_PRIO_MUL, MX_PARSE_PRIO_MUL},
    [MX_LEX_TYPE_SLASH] = {MX_PARSE_PRIO_MUL, MX_PARSE_PRIO_MUL},
    [MX_LEX_TYPE_SLASH2] = {MX_PARSE_PRIO_MUL, MX_PARSE_PRIO_MUL},
    [MX_LEX_TYPE_PERCENT] = {MX_PARSE_PRIO_MUL, MX_PARSE_PRIO_MUL},
    [MX_LEX_TYPE_CARET] = {MX_PARSE_PRIO_POW, MX_PARSE_PRIO_POW_RIGHT},
};

mx_ir_instr_opcode_t mx_parse_arith_op(mx_lex_type_t type) {
    switch (type) {
        case MX_LEX_TYPE_PLUS: {
            return MX_IR_INSTR_OPCODE_ADD;
        }
        case MX_LEX_TYPE_MINUS: {
            return MX_IR_INSTR_OPCODE_SUB;
        }
        case MX_LEX_TYPE_STAR: {
            return MX_IR_INSTR_OPCODE_MUL;
        }
        case MX_LEX_TYPE_SLASH: {
            return MX_IR_INSTR_OPCODE_DIV;
        }
        case MX_LEX_TYPE_SLASH2: {
            return MX_IR_INSTR_OPCODE_IDIV;
        }
        case MX_LEX_TYPE_PERCENT: {
            return MX_IR_INSTR_OPCODE_MOD;
        }
        case MX_LEX_TYPE_CARET: {
            return MX_IR_INSTR_OPCODE_POW;
        }
        case MX_LEX_TYPE_AMP: {
            return MX_IR_INSTR_OPCODE_BAND;
        }
        case MX_LEX_TYPE_PIPE: {
            return MX_IR_INSTR_OPCODE_BOR;
        }
        case MX_LEX_TYPE_TILDE: {
            return MX_IR_INSTR_OPCODE_BXOR;
        }
        case MX_LEX_TYPE_SHL: {
            return MX_IR_INSTR_OPCODE_SHL;
        }
        case MX_LEX_TYPE_SHR: {
            return MX_IR_INSTR_OPCODE_SHR;
        }
        default: {
            return MX_IR_INSTR_OPCODE_CONCAT;
        }
    }
}

bool mx_parse_is_cmp(mx_lex_type_t op) {
    return op == MX_LEX_TYPE_LT || op == MX_LEX_TYPE_GT || op == MX_LEX_TYPE_LE || op == MX_LEX_TYPE_GE
        || op == MX_LEX_TYPE_EQ2 || op == MX_LEX_TYPE_NE;
}

void mx_parse_infix(mx_parse_t *d, mx_lex_type_t op, mx_parse_exp_t *e) {
    if (op == MX_LEX_TYPE_AND) {
        mx_gen_go_if_true(d, e);
    } else if (op == MX_LEX_TYPE_OR) {
        mx_gen_go_if_false(d, e);
    } else if (op == MX_LEX_TYPE_CONCAT) {
        mx_gen_line_load(d, e);
        mx_gen_to_arg(d, e);
    } else if (!mx_gen_is_numeral(e)) {
        mx_gen_to_arg(d, e);
    }
}

void mx_parse_compare(mx_parse_t *d, mx_lex_type_t op, mx_parse_exp_t *e1, mx_parse_exp_t *e2) {
    mx_gen_to_arg(d, e1);
    mx_gen_to_arg(d, e2);
    uint32_t at = mx_gen_here(d);
    mx_gen_free_arg(d, e2->arg);
    mx_gen_free_arg(d, e1->arg);
    mx_ir_branch_opcode_t bop;
    mx_ir_arg_t a;
    mx_ir_arg_t b;
    uint8_t tslot;
    switch (op) {
        case MX_LEX_TYPE_LT: {
            bop = MX_IR_BRANCH_OPCODE_IF_LT;
            a = e1->arg;
            b = e2->arg;
            tslot = 0;
            break;
        }
        case MX_LEX_TYPE_GT: {
            bop = MX_IR_BRANCH_OPCODE_IF_LT;
            a = e2->arg;
            b = e1->arg;
            tslot = 0;
            break;
        }
        case MX_LEX_TYPE_LE: {
            bop = MX_IR_BRANCH_OPCODE_IF_LE;
            a = e1->arg;
            b = e2->arg;
            tslot = 0;
            break;
        }
        case MX_LEX_TYPE_GE: {
            bop = MX_IR_BRANCH_OPCODE_IF_LE;
            a = e2->arg;
            b = e1->arg;
            tslot = 0;
            break;
        }
        case MX_LEX_TYPE_EQ2: {
            bop = MX_IR_BRANCH_OPCODE_IF_EQ;
            a = e1->arg;
            b = e2->arg;
            tslot = 0;
            break;
        }
        default: {
            bop = MX_IR_BRANCH_OPCODE_IF_EQ;
            a = e1->arg;
            b = e2->arg;
            tslot = 1;
            break;
        }
    }
    mx_ir_block_t *block = mx_gen_cur(d);
    mx_ir_arg_t *args = mx_gen_args(d, 2);
    args[0] = a;
    args[1] = b;
    mx_gen_branch(
        d,
        &(mx_ir_branch_t) {
            .op = bop,
            .args = args,
            .range = mx_ir_pos_of(at, (mx_varname_t) {}, (mx_varname_t) {}),
        }
    );
    mx_gen_exp_init(e1, MX_PARSE_EXP_JUMP, at);
    e1->t = mx_gen_hole(d, block, tslot, mx_gen_none());
    e1->f = mx_gen_hole(d, block, (uint8_t)(1 - tslot), mx_gen_none());
}

void mx_parse_posfix(mx_parse_t *d, mx_lex_type_t op, mx_parse_exp_t *e1, mx_parse_exp_t *e2, uint32_t at) {
    if (op == MX_LEX_TYPE_AND) {
        mx_gen_discharge(d, e2);
        e2->f = mx_gen_concat(d, e2->f, e1->f);
        *e1 = *e2;
        e1->is_concat = false;
        e1->name = (mx_varname_t) {};
    } else if (op == MX_LEX_TYPE_OR) {
        mx_gen_discharge(d, e2);
        e2->t = mx_gen_concat(d, e2->t, e1->t);
        *e1 = *e2;
        e1->is_concat = false;
        e1->name = (mx_varname_t) {};
    } else if (mx_parse_is_cmp(op)) {
        mx_parse_compare(d, op, e1, e2);
    } else {
        mx_ir_instr_opcode_t iop = mx_parse_arith_op(op);
        mx_parse_fold_t folded;
        if (iop != MX_IR_INSTR_OPCODE_CONCAT && mx_gen_is_numeral(e1) && mx_gen_is_numeral(e2)) {
            folded = mx_gen_fold_arith(iop, e1->arg.lit, e2->arg.lit);
        } else {
            folded = (mx_parse_fold_t) { .value = mx_obj_of_nil(), .is_folded = false };
        }
        if (folded.is_folded) {
            mx_gen_exp_set(e1, mx_gen_lit(folded.value), e1->start);
        } else {
            mx_gen_to_arg(d, e1);
            mx_gen_to_arg(d, e2);
            mx_varname_t lhs = mx_parse_operand_name(d, e1);
            mx_varname_t rhs = mx_parse_operand_name(d, e2);
            mx_gen_free_arg(d, e2->arg);
            mx_gen_free_arg(d, e1->arg);
            uint32_t reg = mx_gen_reg(d);
            mx_ir_arg_t *args = mx_gen_args(d, 2);
            args[0] = e1->arg;
            args[1] = e2->arg;
            uint32_t op_at;
            if (iop == MX_IR_INSTR_OPCODE_CONCAT && e2->is_concat) {
                op_at = e2->start;
            } else {
                op_at = at;
            }
            mx_gen_instr(d, iop, mx_gen_reg_arg(reg), args, mx_ir_pos_of(op_at, lhs, rhs));
            mx_gen_exp_set(e1, mx_gen_reg_arg(reg), op_at);
            e1->is_concat = iop == MX_IR_INSTR_OPCODE_CONCAT;
        }
    }
}

mx_error_t *mx_parse_prefix(mx_parse_t *d, mx_lex_type_t op, mx_parse_exp_t *e, uint32_t at) {
    if (op == MX_LEX_TYPE_NOT) {
        mx_gen_not(d, e);
        return NULL;
    }
    mx_gen_discharge(d, e);
    mx_ir_instr_opcode_t iop;
    if (op == MX_LEX_TYPE_MINUS) {
        iop = MX_IR_INSTR_OPCODE_NEG;
    } else if (op == MX_LEX_TYPE_TILDE) {
        iop = MX_IR_INSTR_OPCODE_BNOT;
    } else {
        iop = MX_IR_INSTR_OPCODE_TABLE_LEN;
    }
    mx_parse_fold_t folded;
    if (op != MX_LEX_TYPE_HASH && mx_gen_is_numeral(e)) {
        folded = mx_gen_fold_arith(iop, e->arg.lit, mx_obj_of_int(0));
    } else {
        folded = (mx_parse_fold_t) { .value = mx_obj_of_nil(), .is_folded = false };
    }
    if (folded.is_folded) {
        mx_gen_exp_set(e, mx_gen_lit(folded.value), at);
    } else {
        if (mx_gen_is_lit(e) && mx_gen_is_split(d, at, mx_gen_here(d))) {
            mx_gen_line(d, mx_gen_here(d));
        }
        mx_gen_to_arg(d, e);
        mx_varname_t name = mx_parse_operand_name(d, e);
        mx_gen_free_arg(d, e->arg);
        uint32_t reg = mx_gen_reg(d);
        mx_ir_arg_t *args = mx_gen_args(d, 1);
        args[0] = e->arg;
        mx_gen_instr(d, iop, mx_gen_reg_arg(reg), args, mx_ir_pos_of(at, name, (mx_varname_t) {}));
        mx_gen_exp_set(e, mx_gen_reg_arg(reg), at);
    }
    return NULL;
}

mx_error_t *mx_parse_binops(mx_parse_t *d, mx_parse_exp_t *e, mx_parse_prio_t limit) {
    mx_parse_prios_t prio = mx_parse_prios[d->lex.tok.type];
    while (prio.left > limit) {
        mx_lex_type_t op = d->lex.tok.type;
        uint32_t at = d->lex.tok.start;
        mx_error_t *error = mx_lex_next(&d->lex);
        if (error != NULL) {
            return error;
        }
        mx_parse_infix(d, op, e);
        mx_parse_exp_t e2;
        error = mx_parse_subexpr(d, &e2, prio.right);
        if (error != NULL) {
            return error;
        }
        mx_parse_posfix(d, op, e, &e2, at);
        prio = mx_parse_prios[d->lex.tok.type];
    }
    return NULL;
}

mx_error_t *mx_parse_subexpr(mx_parse_t *d, mx_parse_exp_t *e, mx_parse_prio_t limit) {
    mx_error_t *error = mx_parse_depth_enter(d);
    if (error != NULL) {
        return error;
    }
    mx_lex_type_t op = d->lex.tok.type;
    if (op == MX_LEX_TYPE_NOT || op == MX_LEX_TYPE_MINUS || op == MX_LEX_TYPE_HASH || op == MX_LEX_TYPE_TILDE) {
        uint32_t at = d->lex.tok.start;
        error = mx_lex_next(&d->lex);
        if (error == NULL) {
            error = mx_parse_subexpr(d, e, MX_PARSE_PRIO_UNARY);
        }
        if (error == NULL) {
            error = mx_parse_prefix(d, op, e, at);
        }
    } else {
        error = mx_parse_simple(d, e);
    }
    if (error == NULL) {
        error = mx_parse_binops(d, e, limit);
    }
    if (error == NULL) {
        error = mx_parse_regs_check(d, mx_parse_regs_used(d));
    }
    mx_parse_depth_exit(d);
    return error;
}

mx_error_t *mx_parse_expr(mx_parse_t *d, mx_parse_exp_t *e) {
    return mx_parse_subexpr(d, e, MX_PARSE_PRIO_NONE);
}

mx_error_t *mx_parse_constructor(mx_parse_t *d, mx_parse_exp_t *e) {
    uint32_t open_at = d->lex.tok.start;
    uint32_t treg = mx_gen_reg(d);
    uint32_t floor = d->fn->reg_floor;
    d->fn->reg_floor = treg + 1;
    mx_ir_arg_t *args = mx_gen_args(d, 1);
    args[0] = mx_gen_int(0);
    mx_ir_block_t *new_block = mx_gen_cur(d);
    uint32_t new_at = mx_gen_instr(d, MX_IR_INSTR_OPCODE_TABLE_NEW, mx_gen_reg_arg(treg), args, mx_ir_pos_of(mx_gen_here(d), (mx_varname_t) {}, (mx_varname_t) {}));
    mx_ir_arg_t table = mx_gen_reg_arg(treg);
    mx_error_t *error = mx_lex_next(&d->lex);
    uint32_t npos = 0;
    uint32_t nhash = 0;
    mx_parse_exp_t pending;
    mx_gen_exp_init(&pending, MX_PARSE_EXP_VOID, open_at);
    mx_parse_exp_t target;
    mx_gen_exp_set(&target, table, open_at);
    target.kind = MX_PARSE_EXP_INDEX;
    bool is_listing = true;
    while (is_listing && error == NULL && d->lex.tok.type != MX_LEX_TYPE_RBRACE) {
        if (pending.kind != MX_PARSE_EXP_VOID) {
            target.key = mx_gen_int((int64_t)npos);
            mx_gen_store(d, &target, &pending);
            pending.kind = MX_PARSE_EXP_VOID;
            d->fn->free_reg = treg + 1;
        }
        if (d->lex.tok.type == MX_LEX_TYPE_NAME && mx_lex_peek(&d->lex) == MX_LEX_TYPE_ASSIGN) {
            target.key = mx_gen_name_lit(d, d->lex.tok.name);
            error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_lex_next(&d->lex);
            }
            mx_parse_exp_t value;
            if (error == NULL) {
                error = mx_parse_expr(d, &value);
            }
            if (error == NULL) {
                mx_gen_store(d, &target, &value);
                nhash += 1;
            }
        } else if (d->lex.tok.type == MX_LEX_TYPE_LBRACKET) {
            mx_parse_exp_t key;
            mx_gen_exp_init(&key, MX_PARSE_EXP_VOID, d->lex.tok.start);
            error = mx_parse_index_key(d, &key);
            if (error == NULL) {
                error = mx_lex_expect(&d->lex, MX_LEX_TYPE_ASSIGN);
            }
            mx_parse_exp_t value;
            if (error == NULL) {
                error = mx_parse_expr(d, &value);
            }
            if (error == NULL) {
                target.key = key.arg;
                mx_gen_store(d, &target, &value);
                nhash += 1;
            }
        } else {
            error = mx_parse_expr(d, &pending);
            npos += 1;
        }
        d->fn->free_reg = treg + 1;
        if (error == NULL) {
            mx_lex_check_t sep = mx_lex_check(&d->lex, MX_LEX_TYPE_COMMA);
            error = sep.error;
            if (error == NULL && !sep.is_match) {
                sep = mx_lex_check(&d->lex, MX_LEX_TYPE_SEMI);
                error = sep.error;
                is_listing = error == NULL && sep.is_match;
            }
        }
    }
    uint32_t last_at = mx_gen_here(d);
    if (error == NULL) {
        error = mx_parse_check_match(d, MX_LEX_TYPE_RBRACE, MX_LEX_TYPE_LBRACE, open_at);
    }
    if (error != NULL) {
        d->fn->reg_floor = floor;
        return error;
    } else if (npos > 0 && pending.kind == MX_PARSE_EXP_VOID && mx_gen_is_split(d, last_at, mx_gen_here(d))) {
        mx_gen_line(d, mx_gen_here(d));
    }
    if (pending.kind == MX_PARSE_EXP_VARARG && npos == 1 && nhash == 0) {
        new_block->code_len = new_at;
        d->fn->last_block = NULL;
        d->fn->reg_floor = floor;
        d->fn->free_reg = treg;
        mx_gen_to_spread(d, &pending);
        mx_ir_arg_t largs[1] = {pending.arg};
        mx_gen_exp_set(e, mx_gen_call_prim(d, mx_prim_list, largs, 1, mx_gen_here(d)), open_at);
        return NULL;
    }
    if (mx_gen_is_multi(&pending)) {
        mx_gen_to_spread(d, &pending);
        mx_ir_arg_t pargs[3] = {table, mx_gen_int((int64_t)npos), pending.arg};
        mx_gen_call_prim(d, mx_prim_table_append, pargs, 3, mx_gen_here(d));
    } else if (pending.kind != MX_PARSE_EXP_VOID) {
        target.key = mx_gen_int((int64_t)npos);
        mx_gen_store(d, &target, &pending);
    }
    d->fn->reg_floor = floor;
    d->fn->free_reg = treg + 1;
    uint32_t pos_hint;
    if (npos > 0xffff) {
        pos_hint = 0xffff;
    } else {
        pos_hint = npos;
    }
    uint32_t hash_hint;
    if (nhash > 0xffff) {
        hash_hint = 0xffff;
    } else {
        hash_hint = nhash;
    }
    mx_ir_block_patch_hint(new_block, new_at, ((uint64_t)hash_hint << MX_IR_TABLE_HINT_BITS) | pos_hint);
    mx_gen_exp_set(e, table, open_at);
    return NULL;
}

void mx_parse_fn_abandon(mx_parse_t *d) {
    mx_parse_fn_t *fn = d->fn;
    mx_parse_vars_pop(d, fn->first_var);
    d->fn = fn->prev;
}

void mx_parse_return(mx_parse_t *d, mx_ir_arg_t *args, uint32_t keep) {
    mx_gen_branch(
        d,
        &(mx_ir_branch_t) {
            .op = MX_IR_BRANCH_OPCODE_RETURN,
            .args = args,
            .want = keep,
            .range = mx_ir_pos_of(mx_gen_here(d), (mx_varname_t) {}, (mx_varname_t) {}),
        }
    );
}

mx_error_t *mx_parse_body(mx_parse_t *d, mx_parse_exp_t *e, bool is_method, uint32_t self_var, uint32_t line, uint32_t start) {
    mx_parse_fn_t fn;
    mx_parse_fn_open(d, &fn, line, start);
    fn.self_var = self_var;
    mx_parse_stopped_t body = mx_parse_func_body(d, &fn, is_method, start);
    if (body.error != NULL) {
        mx_parse_fn_abandon(d);
        return body.error;
    }
    mx_ir_block_t *head = mx_parse_fn_close(d, body.stop);
    uint32_t reg = mx_gen_reg(d);
    mx_ir_arg_t *args = mx_gen_args(d, 1);
    args[0] = mx_gen_lit(mx_obj_of_block(head));
    mx_gen_instr(d, MX_IR_INSTR_OPCODE_CLOSURE, mx_gen_reg_arg(reg), args, mx_ir_pos_of(body.stop - 1, (mx_varname_t) {}, (mx_varname_t) {}));
    mx_gen_exp_set(e, mx_gen_reg_arg(reg), start);
    return NULL;
}

mx_parse_stopped_t mx_parse_func_body(mx_parse_t *d, mx_parse_fn_t *fn, bool is_method, uint32_t start) {
    mx_parse_scope_t scope;
    mx_parse_scope_open(d, &scope, false);
    mx_error_t *error = mx_lex_expect(&d->lex, MX_LEX_TYPE_LPAREN);
    if (error == NULL && is_method) {
        error = mx_parse_var_new(d, d->self_name, mx_gen_reg(d), false, false, start);
        fn->nparams += 1;
    }
    const char *pack_name = NULL;
    bool is_more = error == NULL && d->lex.tok.type != MX_LEX_TYPE_RPAREN;
    while (is_more) {
        if (d->lex.tok.type == MX_LEX_TYPE_NAME) {
            const char *name = d->lex.tok.name;
            error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_var_new(d, name, mx_gen_reg(d), false, false, start);
                fn->nparams += 1;
            }
            if (error == NULL) {
                mx_lex_check_t comma = mx_lex_check(&d->lex, MX_LEX_TYPE_COMMA);
                error = comma.error;
                is_more = comma.is_match;
            }
        } else if (d->lex.tok.type == MX_LEX_TYPE_DOTS) {
            fn->is_vararg = true;
            error = mx_lex_next(&d->lex);
            if (error == NULL && d->lex.tok.type == MX_LEX_TYPE_NAME) {
                pack_name = d->lex.tok.name;
                error = mx_lex_next(&d->lex);
            }
            is_more = false;
        } else {
            error = mx_lex_error_near(&d->lex, "<name> or '...' expected");
        }
        is_more = is_more && error == NULL;
    }
    if (error == NULL && fn->is_vararg) {
        fn->pack_reg = mx_gen_reg(d);
        mx_gen_instr(d, MX_IR_INSTR_OPCODE_VARARGS, mx_gen_reg_arg(fn->pack_reg), NULL, mx_ir_pos_of(start, (mx_varname_t) {}, (mx_varname_t) {}));
        if (pack_name == NULL) {
            pack_name = d->pack_name;
        } else {
            fn->has_pack_name = true;
        }
        error = mx_parse_var_new(d, pack_name, fn->pack_reg, true, false, start);
        if (error == NULL) {
            fn->locals.ptr[fn->locals.len - 1].is_pack = true;
        }
    }
    if (error == NULL) {
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_RPAREN);
    }
    for (uint32_t i = 0; i < fn->locals.len && i < fn->nparams; i++) {
        fn->locals.ptr[i].is_param = true;
    }
    if (error == NULL) {
        error = mx_parse_statlist(d, UINT32_MAX);
    }
    uint32_t stop = d->lex.tok.stop;
    if (error == NULL) {
        error = mx_parse_check_match(d, MX_LEX_TYPE_END, MX_LEX_TYPE_FUNCTION, start);
    }
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    if (error == NULL && fn->cur != NULL) {
        mx_parse_return(d, NULL, 0);
    }
    return (mx_parse_stopped_t) { .error = error, .stop = stop };
}

mx_error_t *mx_parse_block(mx_parse_t *d) {
    mx_parse_scope_t scope;
    mx_parse_scope_open(d, &scope, false);
    mx_error_t *error = mx_parse_statlist(d, UINT32_MAX);
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    return error;
}

mx_parse_counted_t mx_parse_explist(mx_parse_t *d, mx_parse_exp_t *e) {
    uint32_t n = 1;
    mx_error_t *error = mx_parse_expr(d, e);
    while (error == NULL && d->lex.tok.type == MX_LEX_TYPE_COMMA) {
        error = mx_lex_next(&d->lex);
        if (error == NULL) {
            mx_gen_to_next(d, e);
            error = mx_parse_expr(d, e);
            n += 1;
        }
    }
    return (mx_parse_counted_t) { .error = error, .count = n };
}

void mx_parse_adjust(mx_parse_t *d, uint32_t base, uint32_t nvars, uint32_t nexps, mx_parse_exp_t *e) {
    if (mx_gen_is_multi(e)) {
        uint32_t extra;
        if (nvars + 1 > nexps) {
            extra = nvars + 1 - nexps;
        } else {
            extra = 0;
        }
        mx_gen_multi(d, e, extra);
    } else {
        if (e->kind != MX_PARSE_EXP_VOID) {
            mx_gen_to_next(d, e);
        }
        for (uint32_t i = nexps; i < nvars; i++) {
            mx_gen_move(d, mx_gen_reg(d), mx_gen_lit(mx_obj_of_nil()));
        }
    }
    d->fn->free_reg = base + nvars;
    if (d->fn->free_reg > d->fn->nregs) {
        d->fn->nregs = d->fn->free_reg;
    }
}

mx_error_t *mx_parse_retstat(mx_parse_t *d) {
    uint32_t first = d->args.len;
    uint32_t nvals = 0;
    bool is_close = mx_parse_inside_close(d);
    mx_error_t *error = NULL;
    if (!mx_parse_block_follow(d, true) && d->lex.tok.type != MX_LEX_TYPE_SEMI) {
        mx_parse_exp_t e;
        error = mx_parse_expr(d, &e);
        while (error == NULL && d->lex.tok.type == MX_LEX_TYPE_COMMA) {
            error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_regs_check(d, d->fn->nlocals + nvals + 1);
            }
            if (error == NULL) {
                if (nvals < MX_PARSE_RETURN_MAX) {
                    if (is_close) {
                        mx_gen_to_next(d, &e);
                    } else {
                        mx_gen_line_load(d, &e);
                        mx_gen_to_arg(d, &e);
                    }
                    mx_parse_arg_push(d, e.arg);
                }
                nvals += 1;
                error = mx_parse_expr(d, &e);
            }
        }
        if (error != NULL) {
            return error;
        } else if (nvals >= MX_PARSE_RETURN_MAX) {
            return mx_parse_limit(d, MX_PARSE_RETURN_MAX + 1, "returns");
        }
        if (e.kind == MX_PARSE_EXP_CALL && nvals == 0 && !is_close) {
            mx_gen_branch(
                d,
                &(mx_ir_branch_t) {
                    .op = MX_IR_BRANCH_OPCODE_CALL,
                    .args = e.call->args,
                    .want = MX_IR_WANT_MULTI,
                    .range = e.call->range,
                }
            );
            return mx_lex_check(&d->lex, MX_LEX_TYPE_SEMI).error;
        } else if (mx_gen_is_multi(&e)) {
            mx_gen_to_spread(d, &e);
            if (is_close) {
                mx_ir_arg_t pargs[1] = {e.arg};
                mx_ir_arg_t pack = mx_gen_call_prim(d, mx_prim_pack, pargs, 1, mx_gen_here(d));
                mx_parse_close_vars(d, d->fn->first_var, d->vars.len, false);
                mx_ir_arg_t *uargs = mx_gen_args(d, 1);
                uargs[0] = pack;
                mx_gen_instr(d, MX_IR_INSTR_OPCODE_UNPACK, mx_gen_none(), uargs, mx_ir_pos_of(mx_gen_here(d), (mx_varname_t) {}, (mx_varname_t) {}));
                is_close = false;
            }
        } else if (is_close) {
            mx_gen_to_next(d, &e);
        } else {
            mx_gen_to_arg(d, &e);
        }
        mx_parse_arg_push(d, e.arg);
        nvals += 1;
    }
    if (is_close) {
        mx_parse_close_vars(d, d->fn->first_var, d->vars.len, false);
    }
    mx_ir_arg_t *args = mx_gen_args(d, nvals);
    for (uint32_t i = 0; i < nvals; i++) {
        args[i] = d->args.ptr[first + i];
    }
    d->args.len = first;
    mx_parse_return(d, args, mx_gen_nactive_regs(d));
    return mx_lex_check(&d->lex, MX_LEX_TYPE_SEMI).error;
}

void mx_parse_check_conflict(mx_parse_t *d, mx_parse_exp_t *targets, uint32_t ntargets, const mx_parse_exp_t *v) {
    bool is_conflict = false;
    uint32_t extra = d->fn->free_reg;
    for (uint32_t i = 0; i < ntargets; i++) {
        mx_parse_exp_t *t = &targets[i];
        if (t->kind == MX_PARSE_EXP_INDEX) {
            if (t->arg.type == MX_IR_ARG_TYPE_REG && t->arg.reg == v->arg.reg) {
                is_conflict = true;
                t->arg = mx_gen_reg_arg(extra);
            }
            if (t->key.type == MX_IR_ARG_TYPE_REG && t->key.reg == v->arg.reg) {
                is_conflict = true;
                t->key = mx_gen_reg_arg(extra);
            }
        }
    }
    if (is_conflict) {
        mx_gen_move(d, mx_gen_reg(d), v->arg);
    }
}

void mx_parse_check_up_conflict(mx_parse_t *d, mx_parse_exp_t *targets, uint32_t ntargets, const mx_parse_exp_t *v) {
    mx_ir_arg_t held = mx_gen_none();
    for (uint32_t i = 0; i < ntargets; i++) {
        mx_parse_exp_t *t = &targets[i];
        if (t->kind == MX_PARSE_EXP_INDEX && t->is_up && t->index == v->index) {
            if (held.type == MX_IR_ARG_TYPE_NONE) {
                held = mx_gen_upval_get(d, v->index);
            }
            t->arg = held;
            t->is_up = false;
        }
    }
}

mx_error_t *mx_parse_assign(mx_parse_t *d, mx_parse_exp_t *first) {
    if (!mx_parse_is_var(first)) {
        return mx_lex_error_near(&d->lex, "syntax error");
    }
    mx_error_t *error = mx_parse_check_readonly(d, first);
    if (error != NULL) {
        return error;
    } else if (d->lex.tok.type == MX_LEX_TYPE_COMMA) {
        return mx_parse_assign_many(d, first);
    } else {
        return mx_parse_assign_values(d, first, 1);
    }
}

mx_error_t *mx_parse_assign_many(mx_parse_t *d, const mx_parse_exp_t *first) {
    mx_parse_exp_t targets[MX_PARSE_DEPTH_MAX];
    uint32_t ntargets = 1;
    uint32_t depth = d->depth;
    targets[0] = *first;
    mx_error_t *error = NULL;
    while (error == NULL && d->lex.tok.type == MX_LEX_TYPE_COMMA) {
        error = mx_lex_next(&d->lex);
        mx_parse_exp_t v;
        if (error == NULL) {
            error = mx_parse_suffixed(d, &v);
        }
        if (error == NULL && !mx_parse_is_var(&v)) {
            error = mx_lex_error_near(&d->lex, "syntax error");
        }
        if (error == NULL) {
            error = mx_parse_check_readonly(d, &v);
        }
        if (error == NULL) {
            error = mx_parse_depth_enter(d);
        }
        if (error == NULL) {
            if (v.kind == MX_PARSE_EXP_LOCAL) {
                mx_parse_check_conflict(d, targets, ntargets, &v);
            } else if (v.kind == MX_PARSE_EXP_UPVAL) {
                mx_parse_check_up_conflict(d, targets, ntargets, &v);
            }
            targets[ntargets] = v;
            ntargets += 1;
        }
    }
    if (error == NULL) {
        error = mx_parse_assign_values(d, targets, ntargets);
    }
    d->depth = depth;
    return error;
}

mx_error_t *mx_parse_assign_values(mx_parse_t *d, const mx_parse_exp_t *targets, uint32_t ntargets) {
    mx_error_t *error = mx_lex_expect(&d->lex, MX_LEX_TYPE_ASSIGN);
    if (error != NULL) {
        return error;
    }
    uint32_t base = d->fn->free_reg;
    mx_parse_exp_t e;
    mx_parse_counted_t list = mx_parse_explist(d, &e);
    uint32_t nexps = list.count;
    if (list.error != NULL) {
        return list.error;
    } else if (nexps == 1 && ntargets == 1) {
        mx_gen_store(d, &targets[0], &e);
        return NULL;
    }
    mx_parse_adjust(d, base, ntargets, nexps, &e);
    error = mx_parse_regs_check(d, mx_parse_regs_used(d));
    if (error != NULL) {
        return error;
    }
    for (uint32_t i = ntargets; i > 0; i--) {
        mx_parse_exp_t value;
        mx_gen_exp_set(&value, mx_gen_reg_arg(base + i - 1), e.start);
        mx_gen_store(d, &targets[i - 1], &value);
    }
    return NULL;
}

mx_parse_stat_t mx_parse_exprstat(mx_parse_t *d, uint32_t value_reg) {
    mx_lex_type_t first = d->lex.tok.type;
    mx_parse_exp_t e;
    mx_error_t *error;
    if (value_reg != UINT32_MAX && first != MX_LEX_TYPE_NAME && first != MX_LEX_TYPE_LPAREN) {
        error = mx_parse_expr(d, &e);
    } else {
        error = mx_parse_suffixed(d, &e);
        if (error != NULL) {
            return (mx_parse_stat_t) { .error = error };
        } else if (d->lex.tok.type == MX_LEX_TYPE_ASSIGN || d->lex.tok.type == MX_LEX_TYPE_COMMA) {
            return (mx_parse_stat_t) { .error = mx_parse_assign(d, &e) };
        }
        bool is_call = e.kind == MX_PARSE_EXP_CALL;
        bool is_last = mx_parse_block_follow(d, true);
        if (is_call && (value_reg == UINT32_MAX || (!is_last && mx_parse_prios[d->lex.tok.type].left == MX_PARSE_PRIO_NONE))) {
            mx_gen_call(d, &e, 0);
            return (mx_parse_stat_t) {};
        } else if (value_reg == UINT32_MAX) {
            return (mx_parse_stat_t) { .error = mx_lex_error_near(&d->lex, "syntax error") };
        }
        error = mx_parse_binops(d, &e, MX_PARSE_PRIO_NONE);
    }
    mx_parse_stat_t stat = (mx_parse_stat_t) { .error = error };
    if (error == NULL) {
        mx_gen_to_reg(d, &e, value_reg);
        stat.is_produced = true;
        if (!mx_parse_block_follow(d, true)) {
            stat.error = mx_lex_error_near(&d->lex, "syntax error");
        }
    }
    return stat;
}

mx_parse_attr_t mx_parse_attrib(mx_parse_t *d, bool is_const, bool is_close) {
    mx_parse_attr_t attr = (mx_parse_attr_t) { .is_const = is_const, .is_close = is_close };
    mx_lex_check_t lt = mx_lex_check(&d->lex, MX_LEX_TYPE_LT);
    if (lt.error != NULL) {
        attr.error = lt.error;
    } else if (lt.is_match) {
        mx_lex_name_t name = mx_parse_field_name(d);
        mx_error_t *error = name.error;
        if (error == NULL) {
            error = mx_lex_expect(&d->lex, MX_LEX_TYPE_GT);
        }
        if (error != NULL) {
            attr.error = error;
        } else if (strcmp(name.name, "const") == 0) {
            attr.is_const = true;
            attr.is_close = false;
        } else if (strcmp(name.name, "close") == 0) {
            attr.is_const = true;
            attr.is_close = true;
        } else {
            attr.error = mx_parse_semerror(d, "unknown attribute '%s'", name.name);
        }
    }
    return attr;
}

mx_error_t *mx_parse_localfunc(mx_parse_t *d, uint32_t start) {
    mx_lex_name_t got = mx_parse_field_name(d);
    mx_error_t *error = got.error;
    if (error != NULL) {
        return error;
    }
    const char *name = got.name;
    uint32_t reg = mx_gen_reg(d);
    error = mx_parse_var_new(d, name, reg, false, false, start);
    mx_parse_exp_t b;
    if (error == NULL) {
        error = mx_parse_body(d, &b, false, mx_parse_self_var(d, start), mx_parse_line(d, start), start);
    }
    if (error == NULL) {
        mx_gen_to_reg(d, &b, reg);
        d->fn->locals.ptr[d->vars.ptr[d->vars.len - 1].local].start = d->lex.last_stop;
    }
    return error;
}

mx_error_t *mx_parse_localstat(mx_parse_t *d) {
    const char *names[MX_PARSE_REGS_MAX + 1];
    bool consts[MX_PARSE_REGS_MAX + 1];
    bool closes[MX_PARSE_REGS_MAX + 1];
    uint32_t nvars = 0;
    uint32_t nclose = 0;
    mx_parse_attr_t def = mx_parse_attrib(d, false, false);
    mx_error_t *error = def.error;
    bool is_more = error == NULL;
    while (is_more) {
        uint32_t at;
        if (nvars < MX_PARSE_REGS_MAX) {
            at = nvars;
        } else {
            at = MX_PARSE_REGS_MAX;
        }
        mx_lex_name_t got = mx_parse_field_name(d);
        error = got.error;
        names[at] = got.name;
        consts[at] = def.is_const;
        closes[at] = def.is_close;
        if (error == NULL) {
            mx_parse_attr_t attr = mx_parse_attrib(d, consts[at], closes[at]);
            error = attr.error;
            consts[at] = attr.is_const;
            closes[at] = attr.is_close;
        }
        if (error == NULL && closes[at]) {
            nclose += 1;
            if (nclose > 1) {
                error = mx_parse_semerror(d, "multiple to-be-closed variables in local list");
            }
        }
        nvars += 1;
        if (error == NULL) {
            mx_lex_check_t comma = mx_lex_check(&d->lex, MX_LEX_TYPE_COMMA);
            error = comma.error;
            is_more = comma.is_match;
        }
        is_more = is_more && error == NULL;
    }
    if (error != NULL) {
        return error;
    }
    uint32_t base = d->fn->free_reg;
    mx_parse_exp_t e;
    mx_gen_exp_init(&e, MX_PARSE_EXP_VOID, d->lex.tok.start);
    uint32_t nexps = 0;
    mx_lex_check_t assign = mx_lex_check(&d->lex, MX_LEX_TYPE_ASSIGN);
    error = assign.error;
    if (error == NULL && assign.is_match) {
        mx_parse_counted_t list = mx_parse_explist(d, &e);
        error = list.error;
        nexps = list.count;
    }
    if (error != NULL) {
        return error;
    }
    error = mx_parse_regs_check(d, mx_parse_regs_used(d) - (d->fn->free_reg - base) + nvars);
    if (error != NULL) {
        return error;
    }
    bool is_ctc = nvars == nexps && consts[nvars - 1] && !closes[nvars - 1] && mx_gen_is_lit(&e);
    uint32_t nregs;
    if (is_ctc) {
        nregs = nvars - 1;
        d->fn->free_reg = base + nregs;
    } else {
        nregs = nvars;
        mx_parse_adjust(d, base, nvars, nexps, &e);
    }
    uint32_t at = d->lex.last_stop;
    for (uint32_t i = 0; i < nregs && error == NULL; i++) {
        error = mx_parse_var_new(d, names[i], base + i, consts[i], closes[i], at);
    }
    if (error == NULL && is_ctc) {
        error = mx_parse_var_const(d, names[nvars - 1], e.arg.lit);
    }
    for (uint32_t i = 0; i < nregs && error == NULL; i++) {
        if (closes[i]) {
            mx_ir_arg_t args[2] = {mx_gen_reg_arg(base + i), mx_gen_name_lit(d, names[i])};
            mx_gen_call_prim(d, mx_prim_close_check, args, 2, at);
        }
    }
    return error;
}

mx_error_t *mx_parse_test_then(mx_parse_t *d, uint32_t value_reg, uint32_t *escape) {
    mx_error_t *error = mx_lex_next(&d->lex);
    mx_parse_exp_t cond;
    if (error == NULL) {
        error = mx_parse_expr(d, &cond);
    }
    uint32_t jf = MX_PARSE_NO_HOLE;
    if (error == NULL) {
        jf = mx_gen_cond(d, &cond);
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_THEN);
    }
    if (error != NULL) {
        return error;
    }
    if (value_reg == UINT32_MAX) {
        error = mx_parse_block(d);
    } else {
        mx_parse_scope_t scope;
        mx_parse_scope_open(d, &scope, false);
        error = mx_parse_statlist(d, value_reg);
        if (error == NULL) {
            error = mx_parse_scope_close(d);
        }
    }
    if (error == NULL) {
        bool is_else = d->lex.tok.type == MX_LEX_TYPE_ELSE || d->lex.tok.type == MX_LEX_TYPE_ELSEIF;
        if ((is_else || value_reg != UINT32_MAX) && d->fn->cur != NULL) {
            *escape = mx_gen_concat(d, *escape, mx_gen_jump_hole(d, mx_gen_none()));
        }
        mx_gen_patch_here(d, jf);
    }
    return error;
}

mx_error_t *mx_parse_ifstat(mx_parse_t *d, uint32_t value_reg, uint32_t start) {
    uint32_t escape = MX_PARSE_NO_HOLE;
    mx_error_t *error = mx_parse_test_then(d, value_reg, &escape);
    while (error == NULL && d->lex.tok.type == MX_LEX_TYPE_ELSEIF) {
        error = mx_parse_test_then(d, value_reg, &escape);
    }
    if (error == NULL && d->lex.tok.type == MX_LEX_TYPE_ELSE) {
        error = mx_lex_next(&d->lex);
        if (error == NULL && value_reg == UINT32_MAX) {
            error = mx_parse_block(d);
        } else if (error == NULL) {
            mx_parse_scope_t scope;
            mx_parse_scope_open(d, &scope, false);
            error = mx_parse_statlist(d, value_reg);
            if (error == NULL) {
                error = mx_parse_scope_close(d);
            }
        }
    } else if (error == NULL && value_reg != UINT32_MAX) {
        mx_gen_move(d, value_reg, mx_gen_lit(mx_obj_of_nil()));
    }
    if (error == NULL) {
        error = mx_parse_check_match(d, MX_LEX_TYPE_END, MX_LEX_TYPE_IF, start);
    }
    if (error == NULL) {
        mx_gen_patch_here(d, escape);
    }
    return error;
}

mx_error_t *mx_parse_value_if(mx_parse_t *d, mx_parse_exp_t *e, uint32_t reg) {
    uint32_t floor = d->fn->reg_floor;
    d->fn->reg_floor = reg + 1;
    mx_error_t *error = mx_parse_ifstat(d, reg, d->lex.tok.start);
    d->fn->reg_floor = floor;
    return error;
}

mx_error_t *mx_parse_value_do(mx_parse_t *d, uint32_t reg) {
    uint32_t start = d->lex.tok.start;
    uint32_t floor = d->fn->reg_floor;
    d->fn->reg_floor = reg + 1;
    mx_error_t *error = mx_lex_next(&d->lex);
    mx_parse_scope_t scope;
    if (error == NULL) {
        mx_parse_scope_open(d, &scope, false);
        error = mx_parse_statlist(d, reg);
    }
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    if (error == NULL) {
        error = mx_parse_check_match(d, MX_LEX_TYPE_END, MX_LEX_TYPE_DO, start);
    }
    d->fn->reg_floor = floor;
    return error;
}

mx_error_t *mx_parse_whilestat(mx_parse_t *d, uint32_t start) {
    mx_error_t *error = mx_lex_next(&d->lex);
    if (error != NULL) {
        return error;
    }
    mx_ir_block_t *top = mx_gen_block(d);
    mx_gen_enter(d, top);
    mx_parse_exp_t cond;
    error = mx_parse_expr(d, &cond);
    if (error != NULL) {
        return error;
    }
    uint32_t exit = mx_gen_cond(d, &cond);
    mx_parse_scope_t scope;
    mx_parse_scope_open(d, &scope, true);
    error = mx_lex_expect(&d->lex, MX_LEX_TYPE_DO);
    if (error == NULL) {
        error = mx_parse_block(d);
    }
    if (error == NULL) {
        if (d->fn->cur != NULL) {
            mx_gen_jump(d, top);
        }
        error = mx_parse_check_match(d, MX_LEX_TYPE_END, MX_LEX_TYPE_WHILE, start);
    }
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    if (error == NULL) {
        mx_gen_patch_here(d, exit);
    }
    return error;
}

mx_error_t *mx_parse_repeatstat(mx_parse_t *d, uint32_t start) {
    mx_error_t *error = mx_lex_next(&d->lex);
    if (error != NULL) {
        return error;
    }
    mx_ir_block_t *top = mx_gen_block(d);
    mx_gen_enter(d, top);
    mx_parse_scope_t loop;
    mx_parse_scope_t body;
    mx_parse_scope_open(d, &loop, true);
    mx_parse_scope_open(d, &body, false);
    error = mx_parse_statlist(d, UINT32_MAX);
    if (error == NULL) {
        error = mx_parse_check_match(d, MX_LEX_TYPE_UNTIL, MX_LEX_TYPE_REPEAT, start);
    }
    mx_parse_exp_t cond;
    if (error == NULL) {
        error = mx_parse_expr(d, &cond);
    }
    if (error != NULL) {
        return error;
    }
    uint32_t again = mx_gen_cond(d, &cond);
    if (body.has_capture || mx_parse_has_close(d, body.nvars, d->vars.len)) {
        mx_ir_block_t *saved = d->fn->cur;
        mx_ir_block_t *closing = mx_gen_block(d);
        d->fn->cur = closing;
        mx_parse_close_vars(d, body.nvars, d->vars.len, body.has_capture);
        mx_gen_jump(d, top);
        d->fn->cur = saved;
        mx_gen_patch(d, again, closing);
    } else {
        mx_gen_patch(d, again, top);
    }
    error = mx_parse_scope_close(d);
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    return error;
}

void mx_parse_for_test(mx_parse_t *d, mx_ir_arg_t iter, mx_ir_arg_t stop, mx_ir_arg_t step, mx_ir_block_t *body, mx_ir_block_t *exit, uint32_t at) {
    mx_ir_pos_t range = mx_ir_pos_of(at, (mx_varname_t) {}, (mx_varname_t) {});
    if (step.type == MX_IR_ARG_TYPE_LIT) {
        mx_ir_arg_t *args = mx_gen_args(d, 2);
        if (mx_obj_get_number(step.lit) < 0) {
            args[0] = stop;
            args[1] = iter;
        } else {
            args[0] = iter;
            args[1] = stop;
        }
        mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_LE, .args = args, .targets = {body, exit}, .range = range });
    } else {
        mx_ir_block_t *rising = mx_gen_block(d);
        mx_ir_block_t *falling = mx_gen_block(d);
        mx_ir_arg_t *sargs = mx_gen_args(d, 2);
        sargs[0] = mx_gen_int(0);
        sargs[1] = step;
        mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_LT, .args = sargs, .targets = {rising, falling}, .range = range });
        d->fn->cur = rising;
        mx_ir_arg_t *rargs = mx_gen_args(d, 2);
        rargs[0] = iter;
        rargs[1] = stop;
        mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_LE, .args = rargs, .targets = {body, exit}, .range = range });
        d->fn->cur = falling;
        mx_ir_arg_t *fargs = mx_gen_args(d, 2);
        fargs[0] = stop;
        fargs[1] = iter;
        mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_LE, .args = fargs, .targets = {body, exit}, .range = range });
    }
}

bool mx_parse_is_nonzero_lit(const mx_parse_exp_t *e) {
    return mx_gen_is_numeral(e) && mx_obj_get_number(e->arg.lit) != 0;
}

mx_error_t *mx_parse_fornum(mx_parse_t *d, const char *name, uint32_t start) {
    mx_parse_exp_t first;
    mx_parse_exp_t limit;
    mx_parse_exp_t step;
    mx_gen_exp_set(&step, mx_gen_int(1), start);
    mx_error_t *error = mx_lex_next(&d->lex);
    if (error == NULL) {
        error = mx_parse_expr(d, &first);
    }
    if (error == NULL) {
        uint32_t at = mx_gen_here(d);
        mx_gen_to_arg(d, &first);
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_COMMA);
        if (error == NULL && mx_gen_is_split(d, at, d->lex.tok.start) && mx_gen_is_silent(d, &first)) {
            mx_gen_line(d, at);
        }
    }
    if (error == NULL) {
        error = mx_parse_expr(d, &limit);
    }
    if (error == NULL) {
        uint32_t at = mx_gen_here(d);
        mx_gen_to_arg(d, &limit);
        mx_lex_check_t comma = mx_lex_check(&d->lex, MX_LEX_TYPE_COMMA);
        error = comma.error;
        if (error == NULL && mx_gen_is_split(d, at, d->lex.tok.start) && mx_gen_is_silent(d, &limit)) {
            mx_gen_line(d, at);
        }
        if (error == NULL && comma.is_match) {
            error = mx_parse_expr(d, &step);
            if (error == NULL) {
                mx_gen_line_load(d, &step);
                mx_gen_to_arg(d, &step);
            }
        }
    }
    if (error != NULL) {
        return error;
    }
    uint32_t base = d->fn->free_reg;
    mx_ir_arg_t stop_reg = mx_gen_reg_arg(base);
    mx_ir_arg_t step_reg = mx_gen_reg_arg(base + 1);
    mx_ir_arg_t iter = mx_gen_reg_arg(base + 2);
    d->fn->free_reg = base + 3;
    if (d->fn->nregs < base + 3) {
        d->fn->nregs = base + 3;
    }
    const char *state = mx_scratch_fixed(d->vm, MX_SCRATCH_FIXED_STATE);
    uint32_t body_at = d->lex.tok.stop;
    error = mx_parse_var_new(d, state, base, false, false, body_at);
    if (error == NULL) {
        error = mx_parse_var_new(d, state, base + 1, false, false, body_at);
    }
    if (error == NULL) {
        mx_parse_var_push(d, state, base + 2)->is_uncounted = true;
    }
    if (error == NULL) {
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_DO);
    }
    if (error != NULL) {
        return error;
    }
    bool is_step_lit = mx_parse_is_nonzero_lit(&step);
    mx_ir_arg_t step_arg;
    if (is_step_lit) {
        mx_gen_move(d, (uint32_t)step_reg.reg, step.arg);
        step_arg = step.arg;
    } else {
        mx_ir_arg_t args[1] = {step.arg};
        mx_gen_move(d, (uint32_t)step_reg.reg, mx_gen_call_prim(d, mx_prim_forprep_step, args, 1, mx_gen_here(d)));
        step_arg = step_reg;
    }
    if (is_step_lit && mx_parse_is_nonzero_lit(&first)) {
        mx_obj_t v;
        if (!mx_obj_is_int(first.arg.lit) || !mx_obj_is_int(step.arg.lit)) {
            v = mx_obj_of_number(mx_obj_get_number(first.arg.lit));
        } else {
            v = first.arg.lit;
        }
        mx_gen_move(d, (uint32_t)iter.reg, mx_gen_lit(v));
    } else {
        mx_ir_arg_t args[2] = {first.arg, step_arg};
        mx_gen_move(d, (uint32_t)iter.reg, mx_gen_call_prim(d, mx_prim_forprep_initial, args, 2, mx_gen_here(d)));
    }
    bool is_int_loop = is_step_lit && mx_obj_is_int(step.arg.lit) && mx_gen_is_numeral(&first) && mx_obj_is_int(first.arg.lit);
    bool is_unit = is_step_lit && mx_obj_is_int(step.arg.lit) && (mx_obj_get_int(step.arg.lit) == 1 || mx_obj_get_int(step.arg.lit) == -1);
    mx_ir_arg_t stop_arg;
    if (is_unit && mx_gen_is_numeral(&limit) && mx_obj_is_int(limit.arg.lit)) {
        stop_arg = limit.arg;
        mx_gen_move(d, (uint32_t)stop_reg.reg, stop_arg);
    } else {
        mx_ir_arg_t args[3] = {limit.arg, iter, step_arg};
        mx_gen_move(d, (uint32_t)stop_reg.reg, mx_gen_call_prim(d, mx_prim_forprep_limit, args, 3, mx_gen_here(d)));
        stop_arg = stop_reg;
    }
    d->fn->free_reg = base + 3;
    mx_ir_block_t *body = mx_gen_block(d);
    mx_ir_block_t *exit = mx_gen_block(d);
    mx_parse_for_test(d, iter, stop_arg, step_arg, body, exit, mx_gen_here(d));
    d->fn->cur = body;
    mx_parse_scope_t scope;
    mx_parse_scope_open(d, &scope, false);
    error = mx_parse_var_new(d, name, base + 2, true, false, d->lex.last_stop);
    if (error == NULL) {
        error = mx_parse_block(d);
    }
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    if (error != NULL) {
        return error;
    }
    if (d->fn->cur != NULL) {
        mx_ir_block_t *advance = mx_gen_block(d);
        mx_ir_arg_t *eargs = mx_gen_args(d, 2);
        eargs[0] = iter;
        eargs[1] = stop_arg;
        mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_EQ, .args = eargs, .targets = {exit, advance}, .range = mx_ir_pos_of(start, (mx_varname_t) {}, (mx_varname_t) {}) });
        d->fn->cur = advance;
        mx_ir_arg_t *aargs = mx_gen_args(d, 2);
        aargs[0] = iter;
        aargs[1] = step_arg;
        mx_gen_instr(d, MX_IR_INSTR_OPCODE_ADD, iter, aargs, mx_ir_pos_of(MX_IR_POS_NONE, (mx_varname_t) {}, (mx_varname_t) {}));
        if (is_int_loop) {
            mx_gen_fall(d, body);
        } else {
            mx_ir_block_t *test = mx_gen_block(d);
            mx_ir_arg_t *iargs = mx_gen_args(d, 1);
            iargs[0] = iter;
            mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_INT, .args = iargs, .targets = {body, test}, .range = mx_ir_pos_of(MX_IR_POS_NONE, (mx_varname_t) {}, (mx_varname_t) {}) });
            d->fn->cur = test;
            mx_parse_for_test(d, iter, stop_arg, step_arg, body, exit, MX_IR_POS_NONE);
        }
    }
    d->fn->cur = exit;
    return NULL;
}

mx_error_t *mx_parse_forlist(mx_parse_t *d, const char *first, uint32_t start) {
    const char *names[MX_PARSE_LOCALS_MAX + 1];
    uint32_t nnames = 1;
    names[0] = first;
    mx_error_t *error = NULL;
    while (error == NULL && d->lex.tok.type == MX_LEX_TYPE_COMMA) {
        error = mx_lex_next(&d->lex);
        if (error == NULL) {
            mx_lex_name_t got = mx_parse_field_name(d);
            error = got.error;
            if (nnames <= MX_PARSE_LOCALS_MAX) {
                names[nnames] = got.name;
                nnames += 1;
            }
        }
    }
    if (error == NULL) {
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_IN);
    }
    uint32_t call_at = d->lex.tok.stop - 1;
    uint32_t base = d->fn->free_reg;
    mx_parse_exp_t e;
    uint32_t nexps = 0;
    if (error == NULL) {
        mx_parse_counted_t list = mx_parse_explist(d, &e);
        error = list.error;
        nexps = list.count;
    }
    if (error == NULL) {
        mx_parse_adjust(d, base, 4, nexps, &e);
    }
    if (error != NULL) {
        return error;
    }
    const char *state = mx_scratch_fixed(d->vm, MX_SCRATCH_FIXED_STATE);
    uint32_t at = d->lex.tok.stop;
    error = mx_parse_var_new(d, state, base, false, false, at);
    if (error == NULL) {
        error = mx_parse_var_new(d, state, base + 1, false, false, at);
    }
    if (error == NULL) {
        error = mx_parse_var_new(d, state, base + 3, false, true, at);
    }
    if (error == NULL) {
        mx_parse_var_push(d, state, base + 2)->is_uncounted = true;
    }
    if (error == NULL) {
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_DO);
    }
    if (error != NULL) {
        return error;
    }
    mx_ir_arg_t cargs[2] = {mx_gen_reg_arg(base + 3), mx_gen_name_lit(d, state)};
    mx_gen_call_prim(d, mx_prim_close_check, cargs, 2, mx_gen_here(d));
    d->fn->free_reg = base + 4;
    uint32_t first_reg = base + 4;
    mx_gen_move(d, first_reg, mx_gen_reg_arg(base + 2));
    mx_ir_block_t *top = mx_gen_block(d);
    mx_ir_block_t *exit = mx_gen_block(d);
    mx_gen_enter(d, top);
    mx_parse_call_t *call = mx_scratch_alloc(d->vm, sizeof(mx_parse_call_t));
    *call = (mx_parse_call_t) {
        .args = mx_gen_args(d, 3),
        .range = mx_ir_pos_of(call_at, mx_gen_varname(d, mx_scratch_fixed(d->vm, MX_SCRATCH_FIXED_ITERATOR), MX_VARHINT_FOR_ITERATOR), (mx_varname_t) {}),
        .nargs = 2,
    };
    call->args[0] = mx_gen_reg_arg(base);
    call->args[1] = mx_gen_reg_arg(base + 1);
    call->args[2] = mx_gen_reg_arg(first_reg);
    mx_parse_exp_t ce;
    mx_gen_exp_init(&ce, MX_PARSE_EXP_CALL, start);
    ce.call = call;
    mx_gen_call(d, &ce, nnames);
    mx_parse_scope_t scope;
    mx_parse_scope_open(d, &scope, false);
    at = d->lex.last_stop;
    for (uint32_t i = 0; i < nnames && error == NULL; i++) {
        error = mx_parse_var_new(d, names[i], first_reg + i, i == 0, false, at);
    }
    if (error != NULL) {
        return error;
    }
    mx_ir_block_t *cont = mx_gen_block(d);
    mx_ir_arg_t *eargs = mx_gen_args(d, 2);
    eargs[0] = mx_gen_reg_arg(first_reg);
    eargs[1] = mx_gen_lit(mx_obj_of_nil());
    mx_gen_branch(d, &(mx_ir_branch_t) { .op = MX_IR_BRANCH_OPCODE_IF_EQ, .args = eargs, .targets = {exit, cont}, .range = mx_ir_pos_of(MX_IR_POS_NONE, (mx_varname_t) {}, (mx_varname_t) {}) });
    d->fn->cur = cont;
    error = mx_parse_block(d);
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    if (error != NULL) {
        return error;
    }
    if (d->fn->cur != NULL) {
        mx_gen_line(d, call_at);
        mx_gen_fall(d, top);
    }
    d->fn->cur = exit;
    return NULL;
}

mx_error_t *mx_parse_forstat(mx_parse_t *d, uint32_t start) {
    mx_parse_scope_t scope;
    mx_parse_scope_open(d, &scope, true);
    mx_error_t *error = mx_lex_next(&d->lex);
    const char *name = NULL;
    if (error == NULL) {
        mx_lex_name_t got = mx_parse_field_name(d);
        error = got.error;
        name = got.name;
    }
    if (error == NULL) {
        if (d->lex.tok.type == MX_LEX_TYPE_ASSIGN) {
            error = mx_parse_fornum(d, name, start);
        } else if (d->lex.tok.type == MX_LEX_TYPE_COMMA || d->lex.tok.type == MX_LEX_TYPE_IN) {
            error = mx_parse_forlist(d, name, start);
        } else {
            error = mx_lex_error_near(&d->lex, "'=' or 'in' expected");
        }
    }
    if (error == NULL) {
        error = mx_parse_check_match(d, MX_LEX_TYPE_END, MX_LEX_TYPE_FOR, start);
    }
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    return error;
}

mx_error_t *mx_parse_funcstat(mx_parse_t *d, uint32_t start) {
    mx_error_t *error = mx_lex_next(&d->lex);
    uint32_t at = d->lex.tok.start;
    const char *name = NULL;
    mx_parse_exp_t v;
    if (error == NULL) {
        mx_lex_name_t got = mx_parse_field_name(d);
        error = got.error;
        name = got.name;
    }
    if (error == NULL) {
        error = mx_parse_name_exp(d, name, at, &v);
    }
    bool is_method = false;
    while (error == NULL && (d->lex.tok.type == MX_LEX_TYPE_DOT || d->lex.tok.type == MX_LEX_TYPE_COLON) && !is_method) {
        is_method = d->lex.tok.type == MX_LEX_TYPE_COLON;
        error = mx_lex_next(&d->lex);
        at = d->lex.tok.start;
        mx_lex_name_t field = (mx_lex_name_t) {};
        if (error == NULL) {
            field = mx_parse_field_name(d);
            error = field.error;
        }
        if (error == NULL) {
            mx_varhint_t kind;
            if (is_method) {
                kind = MX_VARHINT_METHOD;
            } else {
                kind = MX_VARHINT_FIELD;
            }
            mx_parse_indexed(d, &v, mx_gen_name_lit(d, field.name), field.name, mx_gen_varname(d, field.name, kind), at);
        }
    }
    if (error == NULL) {
        error = mx_parse_check_readonly(d, &v);
    }
    mx_parse_exp_t b;
    if (error == NULL) {
        error = mx_parse_body(d, &b, is_method, UINT32_MAX, mx_parse_line(d, start), start);
    }
    if (error == NULL) {
        mx_gen_store_at(d, &v, &b, start);
    }
    return error;
}

mx_error_t *mx_parse_labelstat(mx_parse_t *d, uint32_t start) {
    mx_lex_name_t got = mx_parse_field_name(d);
    const char *name = got.name;
    mx_error_t *error = got.error;
    if (error == NULL) {
        error = mx_lex_expect(&d->lex, MX_LEX_TYPE_LABEL);
    }
    while (error == NULL && (d->lex.tok.type == MX_LEX_TYPE_SEMI || d->lex.tok.type == MX_LEX_TYPE_LABEL)) {
        error = mx_parse_statement(d, UINT32_MAX).error;
    }
    if (error != NULL) {
        return error;
    }
    mx_parse_label_t *old = mx_parse_label_find(d, name, d->fn->first_label);
    if (old != NULL) {
        return mx_parse_semerror(d, "label '%s' already defined on line %u", name, old->line);
    }
    uint32_t nvars;
    if (mx_parse_block_follow(d, false)) {
        nvars = d->fn->scope->nvars;
    } else {
        nvars = d->vars.len;
    }
    mx_parse_label_push(
        d,
        (mx_parse_label_t) {
            .name = name,
            .block = mx_parse_here_block(d),
            .line = mx_parse_line(d, start),
            .nvars = nvars,
        }
    );
    return NULL;
}

void mx_parse_goto_push(mx_parse_t *d, const char *name, uint32_t start) {
    mx_ir_block_t *tramp = mx_gen_block(d);
    if (d->fn->cur != NULL) {
        mx_parse_keep(d, 1, mx_gen_nactive_regs(d));
        mx_gen_fall(d, tramp);
    }
    if (d->gotos.len == d->gotos.cap) {
        d->gotos.cap = d->gotos.cap * 2 + 16;
        d->gotos.ptr = mx_scratch_resize(d->vm, d->gotos.ptr, sizeof(mx_parse_goto_t) * d->gotos.len, sizeof(mx_parse_goto_t) * d->gotos.cap);
    }
    d->gotos.ptr[d->gotos.len] = (mx_parse_goto_t) {
        .name = name,
        .tramp = tramp,
        .range = mx_ir_pos_of(start, (mx_varname_t) {}, (mx_varname_t) {}),
        .line = mx_parse_line(d, start),
        .nvars = d->vars.len,
    };
    d->gotos.len += 1;
    d->fn->cur = NULL;
}

mx_error_t *mx_parse_breakstat(mx_parse_t *d, uint32_t start) {
    mx_parse_scope_t *scope = d->fn->scope;
    while (scope != NULL && !scope->is_loop) {
        scope = scope->prev;
    }
    if (scope == NULL) {
        return mx_lex_error_near(&d->lex, "break outside loop");
    }
    mx_error_t *error = mx_lex_next(&d->lex);
    if (error == NULL) {
        mx_parse_goto_push(d, d->break_name, start);
    }
    return error;
}

mx_error_t *mx_parse_gotostat(mx_parse_t *d, uint32_t start) {
    mx_lex_name_t got = mx_parse_field_name(d);
    if (got.error == NULL) {
        mx_parse_goto_push(d, got.name, start);
    }
    return got.error;
}

mx_error_t *mx_parse_checkglobal(mx_parse_t *d, mx_parse_exp_t *target, const char *name, uint32_t at) {
    mx_ir_arg_t table;
    if (target->is_up) {
        table = mx_gen_upval_get(d, target->index);
    } else {
        table = target->arg;
    }
    mx_ir_arg_t value = mx_gen_table_get(d, table, target->key, mx_ir_pos_of(at, target->base, (mx_varname_t) {}));
    mx_ir_arg_t args[2] = {value, mx_gen_name_lit(d, name)};
    mx_gen_call_prim(d, mx_prim_global_fresh, args, 2, at);
    return NULL;
}

mx_parse_attr_t mx_parse_global_attrib(mx_parse_t *d, bool is_const) {
    mx_parse_attr_t attr = mx_parse_attrib(d, is_const, false);
    if (attr.error == NULL && attr.is_close) {
        attr.error = mx_parse_semerror(d, "global variables cannot be to-be-closed");
    }
    return attr;
}

mx_error_t *mx_parse_globalstat(mx_parse_t *d, uint32_t start) {
    mx_error_t *error = mx_lex_next(&d->lex);
    if (error != NULL) {
        return error;
    }
    if (d->lex.tok.type == MX_LEX_TYPE_FUNCTION) {
        mx_lex_name_t got = (mx_lex_name_t) {};
        error = mx_lex_next(&d->lex);
        uint32_t at = d->lex.tok.start;
        if (error == NULL) {
            got = mx_parse_field_name(d);
            error = got.error;
        }
        const char *name = got.name;
        if (error == NULL) {
            error = mx_parse_var_global(d, name, false);
        }
        mx_parse_exp_t target;
        if (error == NULL) {
            error = mx_parse_env_exp(d, name, at, &target);
        }
        mx_parse_exp_t b;
        if (error == NULL) {
            error = mx_parse_body(d, &b, false, UINT32_MAX, mx_parse_line(d, start), start);
        }
        if (error == NULL) {
            error = mx_parse_checkglobal(d, &target, name, start);
        }
        if (error == NULL) {
            mx_gen_store_at(d, &target, &b, start);
        }
        return error;
    }
    mx_parse_attr_t def = mx_parse_global_attrib(d, false);
    bool def_const = def.is_const;
    if (def.error != NULL) {
        return def.error;
    }
    mx_lex_check_t star = mx_lex_check(&d->lex, MX_LEX_TYPE_STAR);
    if (star.error != NULL) {
        return star.error;
    } else if (star.is_match) {
        return mx_parse_var_global(d, d->gall, def_const);
    }
    const char **names = NULL;
    bool *consts = NULL;
    uint32_t cap = 0;
    uint32_t nnames = 0;
    bool is_more = true;
    while (is_more) {
        if (nnames == cap) {
            uint32_t want = cap * 2 + 8;
            names = mx_scratch_resize(d->vm, names, sizeof(const char *) * cap, sizeof(const char *) * want);
            consts = mx_scratch_resize(d->vm, consts, sizeof(bool) * cap, sizeof(bool) * want);
            cap = want;
        }
        mx_lex_name_t got = mx_parse_field_name(d);
        error = got.error;
        names[nnames] = got.name;
        consts[nnames] = def_const;
        if (error == NULL) {
            mx_parse_attr_t attr = mx_parse_global_attrib(d, consts[nnames]);
            error = attr.error;
            consts[nnames] = attr.is_const;
        }
        nnames += 1;
        if (error == NULL) {
            mx_lex_check_t comma = mx_lex_check(&d->lex, MX_LEX_TYPE_COMMA);
            error = comma.error;
            is_more = comma.is_match;
        }
        is_more = is_more && error == NULL;
    }
    if (error != NULL) {
        return error;
    }
    mx_lex_check_t assign = mx_lex_check(&d->lex, MX_LEX_TYPE_ASSIGN);
    if (assign.error != NULL) {
        return assign.error;
    } else if (assign.is_match) {
        mx_parse_exp_t *targets = mx_scratch_alloc(d->vm, sizeof(mx_parse_exp_t) * nnames);
        for (uint32_t i = 0; i < nnames && error == NULL; i++) {
            error = mx_parse_env_exp(d, names[i], start, &targets[i]);
        }
        uint32_t base = d->fn->free_reg;
        mx_parse_exp_t e;
        mx_parse_counted_t list = (mx_parse_counted_t) {};
        if (error == NULL) {
            list = mx_parse_explist(d, &e);
            error = list.error;
        }
        if (error != NULL) {
            return error;
        }
        mx_parse_adjust(d, base, nnames, list.count, &e);
        error = mx_parse_regs_check(d, mx_parse_regs_used(d));
        for (uint32_t i = nnames; i > 0 && error == NULL; i--) {
            error = mx_parse_checkglobal(d, &targets[i - 1], names[i - 1], start);
            mx_parse_exp_t value;
            mx_gen_exp_set(&value, mx_gen_reg_arg(base + i - 1), start);
            mx_gen_store(d, &targets[i - 1], &value);
        }
    }
    for (uint32_t i = 0; i < nnames && error == NULL; i++) {
        error = mx_parse_var_global(d, names[i], consts[i]);
    }
    return error;
}

mx_parse_stat_t mx_parse_statement(mx_parse_t *d, uint32_t value_reg) {
    mx_error_t *error = mx_parse_depth_enter(d);
    if (error != NULL) {
        return (mx_parse_stat_t) { .error = error };
    }
    mx_arena_mark_t mark = mx_scratch_mark(d->vm);
    uint32_t nholes = d->holes.len;
    uint32_t start = d->lex.tok.start;
    bool is_produced = false;
    switch (d->lex.tok.type) {
        case MX_LEX_TYPE_SEMI: {
            error = mx_lex_next(&d->lex);
            break;
        }
        case MX_LEX_TYPE_IF: {
            is_produced = value_reg != UINT32_MAX;
            error = mx_parse_ifstat(d, value_reg, start);
            break;
        }
        case MX_LEX_TYPE_WHILE: {
            error = mx_parse_whilestat(d, start);
            break;
        }
        case MX_LEX_TYPE_DO: {
            if (value_reg != UINT32_MAX) {
                is_produced = true;
                error = mx_parse_value_do(d, value_reg);
            } else {
                error = mx_lex_next(&d->lex);
                if (error == NULL) {
                    error = mx_parse_block(d);
                }
                if (error == NULL) {
                    error = mx_parse_check_match(d, MX_LEX_TYPE_END, MX_LEX_TYPE_DO, start);
                }
            }
            break;
        }
        case MX_LEX_TYPE_FOR: {
            error = mx_parse_forstat(d, start);
            break;
        }
        case MX_LEX_TYPE_REPEAT: {
            error = mx_parse_repeatstat(d, start);
            break;
        }
        case MX_LEX_TYPE_FUNCTION: {
            error = mx_parse_funcstat(d, start);
            break;
        }
        case MX_LEX_TYPE_LOCAL: {
            error = mx_lex_next(&d->lex);
            if (error == NULL && d->lex.tok.type == MX_LEX_TYPE_FUNCTION) {
                error = mx_lex_next(&d->lex);
                if (error == NULL) {
                    error = mx_parse_localfunc(d, start);
                }
            } else if (error == NULL) {
                error = mx_parse_localstat(d);
            }
            break;
        }
        case MX_LEX_TYPE_LABEL: {
            error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_labelstat(d, start);
            }
            break;
        }
        case MX_LEX_TYPE_RETURN: {
            error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_retstat(d);
            }
            break;
        }
        case MX_LEX_TYPE_BREAK: {
            error = mx_parse_breakstat(d, start);
            break;
        }
        case MX_LEX_TYPE_GOTO: {
            error = mx_lex_next(&d->lex);
            if (error == NULL) {
                error = mx_parse_gotostat(d, start);
            }
            break;
        }
        default: {
            if (mx_lex_is_global(&d->lex)) {
                error = mx_parse_globalstat(d, start);
            } else {
                mx_parse_stat_t got = mx_parse_exprstat(d, value_reg);
                error = got.error;
                is_produced = got.is_produced;
            }
            break;
        }
    }
    d->fn->free_reg = mx_gen_nactive_regs(d);
    mx_scratch_release(d->vm, mark);
    d->holes.len = nholes;
    mx_parse_depth_exit(d);
    return (mx_parse_stat_t) { .error = error, .is_produced = is_produced };
}

mx_error_t *mx_parse_statlist(mx_parse_t *d, uint32_t value_reg) {
    if (value_reg != UINT32_MAX) {
        mx_gen_move(d, value_reg, mx_gen_lit(mx_obj_of_nil()));
    }
    while (!mx_parse_block_follow(d, true)) {
        bool is_return = d->lex.tok.type == MX_LEX_TYPE_RETURN;
        mx_parse_stat_t stat = mx_parse_statement(d, value_reg);
        if (stat.error != NULL) {
            return stat.error;
        } else if (is_return) {
            return NULL;
        } else if (value_reg != UINT32_MAX && !stat.is_produced && mx_parse_block_follow(d, true) && d->fn->cur != NULL) {
            mx_gen_move(d, value_reg, mx_gen_lit(mx_obj_of_nil()));
        }
    }
    return NULL;
}

void mx_parse_init(mx_parse_t *d, mx_t *vm, const mx_source_t *source, const char *src) {
    *d = (mx_parse_t) {
        .vm = vm,
        .source = source,
    };
    if (vm->thread != NULL) {
        d->depth = vm->call_depth + vm->thread->nest + vm->thread->protects + 1;
    }
    mx_lex_init(&d->lex, vm, source, src);
    d->env_name = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_ENV);
    d->break_name = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_BREAK);
    d->self_name = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_SELF);
    d->pack_name = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_PACK);
    d->index_name = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_INDEX);
    d->unknown_name = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_UNKNOWN);
    d->gall = mx_scratch_fixed(vm, MX_SCRATCH_FIXED_ALL);
}

void mx_parse_free(mx_parse_t *d) {
    for (uint32_t i = 0; i < d->blocks.len; i++) {
        d->blocks.ptr[i]->code = NULL;
        d->blocks.ptr[i]->code_len = 0;
    }
}

mx_parse_compiled_t mx_parse_main(mx_parse_t *d) {
    mx_parse_fn_t fn;
    mx_parse_scope_t scope;
    mx_parse_fn_open(d, &fn, 0, 0);
    mx_parse_upval_new(d, &fn, d->env_name, NULL, 0, false, false);
    mx_parse_scope_open(d, &scope, false);
    fn.is_vararg = true;
    fn.pack_reg = mx_gen_reg(d);
    mx_gen_instr(d, MX_IR_INSTR_OPCODE_VARARGS, mx_gen_reg_arg(fn.pack_reg), NULL, mx_ir_pos_of(0, (mx_varname_t) {}, (mx_varname_t) {}));
    mx_error_t *error = mx_parse_var_new(d, d->pack_name, fn.pack_reg, false, false, 0);
    if (error == NULL) {
        fn.locals.ptr[0].is_pack = true;
        error = mx_lex_next(&d->lex);
    }
    if (error == NULL) {
        error = mx_parse_statlist(d, UINT32_MAX);
    }
    if (error == NULL && d->lex.tok.type != MX_LEX_TYPE_EOF) {
        error = mx_lex_error_expected(&d->lex, MX_LEX_TYPE_EOF);
    }
    if (error == NULL) {
        error = mx_parse_scope_close(d);
    }
    mx_ir_block_t *entry;
    if (error == NULL) {
        if (fn.cur != NULL) {
            mx_parse_return(d, NULL, 0);
        }
        entry = mx_parse_fn_close(d, d->lex.last_stop);
        entry->is_main = true;
    } else {
        while (d->fn != NULL) {
            mx_parse_fn_abandon(d);
        }
        entry = NULL;
    }
    mx_parse_free(d);
    return (mx_parse_compiled_t) { .entry = entry, .error = error };
}

mx_parse_compiled_t mx_parse_chunk(mx_t *vm, const char *src, uint32_t len, const char *file) {
    const mx_source_t *source = mx_source_new(vm, file, src, len);
    mx_parse_t d;
    mx_parse_init(&d, vm, source, src);
    mx_parse_compiled_t got = mx_parse_main(&d);
    if (got.error == NULL && d.has_self_set) {
        uint32_t nfns = d.nfns;
        mx_parse_starts_t assigned = d.assigned;
        mx_parse_init(&d, vm, source, src);
        d.nfns = nfns;
        d.assigned = assigned;
        got = mx_parse_main(&d);
    }
    if (got.error == NULL) {
        mx_scratch_words_seal(vm);
    }
    return got;
}

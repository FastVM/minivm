
#include "../api/std.h"
#include "../lua.h"
#include "../meta.h"
#include "../trace.h"
#include "../../../vm/gc.h"
#include "../../../ir/ir.h"
#include "../../../value/error.h"
#include "../../../value/obj.h"
#include "../../../value/table.h"

mx_std_debug_target_t mx_std_debug_target(mx_std_state_t *ls) {
    mx_obj_t *at = mx_std_at(ls, 1);
    if (at != NULL && at->kind == ls->vm->kinds.thread) {
        return (mx_std_debug_target_t) { .th = mx_obj_get_thread(*at), .arg = 1 };
    } else {
        return (mx_std_debug_target_t) { .th = ls->th, .arg = 0 };
    }
}

mx_frame_t mx_std_debug_frame(mx_thread_t *th, int64_t level) {
    if (level < 0 || level > UINT32_MAX) {
        return (mx_frame_t) {};
    } else {
        return mx_frame_at_level(th, (uint32_t)level);
    }
}

bool mx_std_debug_validopt(const char *what) {
    for (const char *p = what; *p != '\0'; p++) {
        if (strchr("SlnrutfL", *p) == NULL) {
            return false;
        }
    }
    return true;
}

void mx_std_debug_describe_source(mx_std_debug_info_t *info, const mx_ir_block_t *head) {
    if (head == NULL) {
        info->source = "=[C]";
        info->what = "C";
        info->linedefined = -1;
        info->lastlinedefined = -1;
    } else {
        const mx_ir_func_t *func = head->func;
        if (func->source != NULL && func->source->file != NULL) {
            info->source = func->source->file;
        } else {
            info->source = "=?";
        }
        if (head->is_main) {
            info->what = "main";
            info->linedefined = 0;
            info->lastlinedefined = 0;
        } else {
            info->what = "Lua";
            info->linedefined = mx_source_line(func->source, func->start);
            info->lastlinedefined = mx_source_line(func->source, func->stop - 1);
        }
    }
    info->short_src = mx_error_chunkid(info->source);
}

mx_std_debug_info_t mx_std_debug_describe(mx_t *vm, const mx_frame_t *f, mx_obj_t fn, const char *what) {
    mx_std_debug_info_t info = (mx_std_debug_info_t) { .namewhat = "", .currentline = -1 };
    const mx_ir_block_t *head = mx_std_debug_head(fn);
    bool is_lua_frame = f->is_valid && f->is_lua;
    if (strchr(what, 'S') != NULL) {
        mx_std_debug_describe_source(&info, head);
    }
    if (strchr(what, 'l') != NULL && is_lua_frame) {
        info.currentline = mx_frame_line(f);
    }
    if (strchr(what, 'u') != NULL) {
        info.nups = mx_std_debug_nups(vm, fn);
        info.is_vararg = head == NULL || head->func->is_vararg;
        if (head != NULL) {
            info.nparams = head->func->nparams;
        }
    }
    if (strchr(what, 'n') != NULL && f->is_valid) {
        mx_trace_name_t named = mx_trace_namewhat(vm, f);
        if (named.what != NULL) {
            info.name = named.name;
            info.namewhat = named.what;
        }
    }
    if (strchr(what, 't') != NULL && is_lua_frame) {
        info.is_tail = mx_link_is_tail(f->th->slots[f->p].bits);
        info.extraargs = mx_link_extra(f->th->slots[f->p].bits);
    }
    if (strchr(what, 'r') != NULL && f->is_valid) {
        info.ntransfer = mx_std_debug_ntransfer(vm, f);
        if (info.ntransfer != 0) {
            info.ftransfer = mx_std_debug_ftransfer(f);
        }
    }
    return info;
}

mx_ir_block_t *mx_std_debug_head(mx_obj_t fn) {
    if (mx_obj_is_closure(fn)) {
        return mx_obj_get_closure(fn)->block;
    } else {
        return NULL;
    }
}

void mx_std_debug_activeline(mx_std_state_t *ls, const mx_ir_block_t *block, uint32_t at) {
    uint32_t start = mx_ir_block_range(block, at).start;
    if (start != MX_IR_POS_NONE) {
        mx_std_pushboolean(ls, true);
        mx_std_rawseti(ls, -2, mx_source_line(block->func->source, start));
    }
}

void mx_std_debug_activelines(mx_std_state_t *ls, mx_ir_block_t *head) {
    mx_ir_blocks_t todo = (mx_ir_blocks_t) { .ptr = mx_mem_alloc(sizeof(mx_ir_block_t *) * 16), .len = 1, .cap = 16 };
    todo.ptr[0] = head;
    head->is_marked = true;
    for (uint32_t i = 0; i < todo.len; i++) {
        mx_ir_block_t *block = todo.ptr[i];
        mx_ir_cursor_t cur = (mx_ir_cursor_t) {};
        for (mx_ir_step_t step = mx_ir_block_next(block, block->code_len, &cur); step.is_valid; step = mx_ir_block_next(block, block->code_len, &cur)) {
            if (step.instr.op != MX_IR_INSTR_OPCODE_KEEP && step.instr.op != MX_IR_INSTR_OPCODE_VARARGS) {
                mx_std_debug_activeline(ls, block, step.at);
            }
        }
        if (block->branch_op != MX_IR_BRANCH_OPCODE_FALL) {
            mx_std_debug_activeline(ls, block, block->code_len);
        }
        for (uint32_t t = 0; t < 2; t++) {
            mx_ir_block_t *target = block->branch_targets[t];
            if (target != NULL && !target->is_marked) {
                target->is_marked = true;
                if (todo.len == todo.cap) {
                    todo.cap *= 2;
                    todo.ptr = mx_mem_realloc(todo.ptr, sizeof(mx_ir_block_t *) * todo.cap);
                }
                todo.ptr[todo.len] = target;
                todo.len += 1;
            }
        }
    }
    for (uint32_t i = 0; i < todo.len; i++) {
        todo.ptr[i]->is_marked = false;
    }
    mx_mem_free(todo.ptr);
    uint32_t last;
    if (head->func->stop == 0) {
        last = 0;
    } else {
        last = head->func->stop - 1;
    }
    mx_std_pushboolean(ls, true);
    mx_std_rawseti(ls, -2, mx_source_line(head->func->source, last));
}

void mx_std_debug_push_lines(mx_std_state_t *ls, mx_obj_t fn) {
    mx_ir_block_t *head = mx_std_debug_head(fn);
    if (head == NULL) {
        mx_std_pushnil(ls);
    } else {
        mx_std_newtable(ls);
        if (head->func->source->nlines != 0) {
            mx_std_debug_activelines(ls, head);
        }
    }
}

uint32_t mx_std_debug_nups(mx_t *vm, mx_obj_t fn) {
    if (mx_obj_is_closure(fn)) {
        return mx_obj_get_closure(fn)->len;
    } else if (fn.kind == vm->kinds.cfn) {
        return ((mx_obj_cfn_t *)mx_obj_data_head(fn))->len;
    } else {
        return 0;
    }
}

int32_t mx_std_debug_getinfo(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    mx_std_debug_target_t tg = mx_std_debug_target(ls);
    const char *what = mx_std_optstring(ls, tg.arg + 2, "flnSrtu").ptr;
    if (vm->std_error.is_set) {
        return 0;
    } else if (what[0] == '>') {
        return mx_std_argerror(ls, tg.arg + 2, "invalid option '>'");
    }
    mx_frame_t f;
    mx_obj_t fn;
    if (mx_std_isfunction(ls, tg.arg + 1)) {
        f = (mx_frame_t) {};
        fn = *mx_std_at(ls, tg.arg + 1);
    } else if (mx_std_isnumber(ls, tg.arg + 1)) {
        f = mx_std_debug_frame(tg.th, mx_std_checkinteger(ls, tg.arg + 1));
        if (vm->std_error.is_set) {
            return 0;
        } else if (!f.is_valid) {
            mx_std_pushnil(ls);
            return 1;
        }
        fn = mx_frame_fn(&f);
    } else {
        return mx_std_argerror(ls, tg.arg + 1, "function or level expected");
    }
    if (!mx_std_debug_validopt(what)) {
        return mx_std_argerror(ls, tg.arg + 2, "invalid option");
    }
    mx_std_debug_info_t info = mx_std_debug_describe(vm, &f, fn, what);
    mx_std_newtable(ls);
    if (strchr(what, 'S') != NULL) {
        mx_std_pushstring(ls, info.source);
        mx_std_setfield(ls, -2, "source");
        mx_std_pushstring(ls, info.short_src.id);
        mx_std_setfield(ls, -2, "short_src");
        mx_std_pushstring(ls, info.what);
        mx_std_setfield(ls, -2, "what");
        mx_std_pushinteger(ls, info.linedefined);
        mx_std_setfield(ls, -2, "linedefined");
        mx_std_pushinteger(ls, info.lastlinedefined);
        mx_std_setfield(ls, -2, "lastlinedefined");
    }
    if (strchr(what, 'l') != NULL) {
        mx_std_pushinteger(ls, info.currentline);
        mx_std_setfield(ls, -2, "currentline");
    }
    if (strchr(what, 'u') != NULL) {
        mx_std_pushinteger(ls, info.nups);
        mx_std_setfield(ls, -2, "nups");
        mx_std_pushinteger(ls, info.nparams);
        mx_std_setfield(ls, -2, "nparams");
        mx_std_pushboolean(ls, info.is_vararg);
        mx_std_setfield(ls, -2, "isvararg");
    }
    if (strchr(what, 'n') != NULL) {
        mx_std_pushstring(ls, info.name);
        mx_std_setfield(ls, -2, "name");
        mx_std_pushstring(ls, info.namewhat);
        mx_std_setfield(ls, -2, "namewhat");
    }
    if (strchr(what, 't') != NULL) {
        mx_std_pushboolean(ls, info.is_tail);
        mx_std_setfield(ls, -2, "istailcall");
        mx_std_pushinteger(ls, info.extraargs);
        mx_std_setfield(ls, -2, "extraargs");
    }
    if (strchr(what, 'r') != NULL) {
        mx_std_pushinteger(ls, info.ftransfer);
        mx_std_setfield(ls, -2, "ftransfer");
        mx_std_pushinteger(ls, info.ntransfer);
        mx_std_setfield(ls, -2, "ntransfer");
    }
    if (strchr(what, 'L') != NULL && mx_obj_is_closure(fn)) {
        mx_std_debug_push_lines(ls, fn);
        mx_std_setfield(ls, -2, "activelines");
    }
    if (strchr(what, 'f') != NULL) {
        mx_std_push(ls, fn);
        mx_std_setfield(ls, -2, "func");
    }
    return 1;
}

const mx_ir_local_t *mx_std_debug_param(const mx_ir_func_t *func, int64_t n) {
    int64_t seen = 0;
    for (uint32_t i = 0; i < func->locals.len; i++) {
        if (func->locals.ptr[i].is_param) {
            seen += 1;
            if (seen == n) {
                return &func->locals.ptr[i];
            }
        }
    }
    return NULL;
}

mx_std_debug_vararg_t mx_std_debug_vararg(const mx_frame_t *f, int64_t i) {
    const mx_ir_func_t *func = mx_frame_func(f)->func;
    for (uint32_t l = 0; l < func->locals.len && f->at != NULL; l++) {
        const mx_ir_local_t *local = &func->locals.ptr[l];
        if (local->is_pack && func->keeps_varargs) {
            mx_thread_varargs_t kept = mx_thread_varargs_at(f->th, (uint32_t)mx_frame_base(f)[local->reg].bits);
            if (i <= (int64_t)kept.n) {
                return (mx_std_debug_vararg_t) { .at = &kept.vals[i - 1], .is_found = true };
            }
        } else if (local->is_pack && mx_ir_local_is_hidden_pack(local)) {
            mx_obj_t pack = mx_frame_reg(f, local->reg);
            if (mx_obj_is_table(pack) && i <= (int64_t)mx_obj_get_table(pack)->array_len) {
                return (mx_std_debug_vararg_t) { .table = mx_obj_get_table(pack), .is_found = true };
            }
        }
    }
    return (mx_std_debug_vararg_t) {};
}

bool mx_std_debug_is_self(mx_std_state_t *ls, const mx_frame_t *f) {
    return f->th == ls->th && f->p + 4 == ls->base;
}

uint32_t mx_std_debug_ntransfer(mx_t *vm, const mx_frame_t *f) {
    const mx_lua_hook_t *hook = f->th->hook;
    if (hook == NULL || !hook->is_in_hook || hook->fired_at != f->p) {
        return 0;
    }
    switch (hook->transfer) {
        case MX_LUA_TRANSFER_PARAMS: {
            return mx_frame_func(f)->func->nparams;
        }
        case MX_LUA_TRANSFER_ARGS: {
            return (hook->called_at - f->p - 4) / 2;
        }
        case MX_LUA_TRANSFER_TERM: {
            mx_ir_term_t br = mx_ir_block_branch(f->at->target);
            mx_ir_branch_args_t args;
            mx_ir_branch_args(&br, &args);
            if (args.n != 0 && args.args[args.n - 1].type == MX_IR_ARG_TYPE_SPREAD) {
                return args.n - 1 + vm->rets_saved.ptr[hook->rets_at].len;
            } else {
                return args.n;
            }
        }
        case MX_LUA_TRANSFER_VALS: {
            return vm->rets_saved.ptr[hook->rets_at].len;
        }
        default: {
            return 0;
        }
    }
}

int64_t mx_std_debug_ftransfer(const mx_frame_t *f) {
    mx_lua_transfer_t kind = f->th->hook->transfer;
    if (kind == MX_LUA_TRANSFER_PARAMS || kind == MX_LUA_TRANSFER_ARGS) {
        return 1;
    } else {
        return MX_STD_DEBUG_RETS_AT;
    }
}

mx_obj_t mx_std_debug_transferred(mx_t *vm, const mx_frame_t *f, uint32_t i) {
    const mx_lua_hook_t *hook = f->th->hook;
    switch (hook->transfer) {
        case MX_LUA_TRANSFER_PARAMS: {
            return mx_frame_reg(f, i + 1);
        }
        case MX_LUA_TRANSFER_ARGS: {
            return mx_thread_objs(f->th, f->p + 4)[i];
        }
        case MX_LUA_TRANSFER_TERM: {
            mx_ir_term_t br = mx_ir_block_branch(f->at->target);
            mx_ir_branch_args_t args;
            mx_ir_branch_args(&br, &args);
            if (i < args.n && args.args[i].type == MX_IR_ARG_TYPE_REG) {
                return mx_frame_reg(f, (uint32_t)args.args[i].reg);
            } else if (i < args.n && args.args[i].type == MX_IR_ARG_TYPE_LIT) {
                return args.args[i].lit;
            } else {
                return vm->rets_saved.ptr[hook->rets_at].vals[i + 1 - args.n];
            }
        }
        default: {
            return vm->rets_saved.ptr[hook->rets_at].vals[i];
        }
    }
}

bool mx_std_debug_is_transferred(mx_t *vm, const mx_frame_t *f, int64_t n) {
    uint32_t count = mx_std_debug_ntransfer(vm, f);
    return count != 0 && n >= mx_std_debug_ftransfer(f) && n < mx_std_debug_ftransfer(f) + count && f->th->hook->transfer != MX_LUA_TRANSFER_PARAMS;
}

const char *mx_std_debug_param_name(mx_obj_t fn, int64_t n) {
    const mx_ir_local_t *param;
    if (mx_obj_is_closure(fn)) {
        param = mx_std_debug_param(mx_obj_get_closure(fn)->block->func, n);
    } else {
        param = NULL;
    }
    if (param == NULL) {
        return NULL;
    } else {
        return param->name;
    }
}

int64_t mx_std_debug_temps(mx_std_state_t *ls, const mx_frame_t *f) {
    if (f->is_lua) {
        return 0;
    } else if (mx_std_debug_is_self(ls, f)) {
        return ls->top;
    } else if (!mx_std_is_capi(ls->vm, mx_frame_fn(f))) {
        return 0;
    } else {
        const mx_thread_t *th = f->th;
        uint32_t upper = th->top;
        uint32_t p = th->frame;
        while (p != f->p) {
            mx_link_tag_t tag = mx_link_tag(th->slots[p].bits);
            if (tag == MX_LINK_ENTRY || tag == MX_LINK_K || tag == MX_LINK_K_PROTECT) {
                upper = p - 2;
            } else {
                upper = p;
            }
            p = mx_link_caller(th->slots[p].bits);
        }
        return (upper - f->p - 4) / 2;
    }
}

mx_std_debug_local_t mx_std_debug_local(mx_std_state_t *ls, const mx_frame_t *f, int64_t n) {
    mx_t *vm = ls->vm;
    if (n >= 1 && n <= mx_std_debug_temps(ls, f)) {
        return (mx_std_debug_local_t) { .name = "(C temporary)", .value = mx_thread_objs(f->th, f->p + 4)[n - 1] };
    } else if (mx_std_debug_is_transferred(vm, f, n)) {
        mx_obj_t v = mx_std_debug_transferred(vm, f, (uint32_t)(n - mx_std_debug_ftransfer(f)));
        if (f->is_lua) {
            return (mx_std_debug_local_t) { .name = "(temporary)", .value = v };
        } else {
            return (mx_std_debug_local_t) { .name = "(C temporary)", .value = v };
        }
    } else if (!f->is_lua) {
        return (mx_std_debug_local_t) {};
    } else if (n < 0) {
        mx_std_debug_vararg_t got = mx_std_debug_vararg(f, -n);
        if (!got.is_found) {
            return (mx_std_debug_local_t) {};
        } else if (got.table != NULL) {
            return (mx_std_debug_local_t) { .name = "(vararg)", .value = mx_table_get(got.table, mx_obj_of_int(-n)) };
        } else {
            return (mx_std_debug_local_t) { .name = "(vararg)", .value = *got.at };
        }
    }
    const mx_ir_local_t *local = mx_frame_local(f, n);
    uint32_t temp = mx_frame_temp(f, n);
    if (local == NULL && temp == 0) {
        return (mx_std_debug_local_t) {};
    } else if (local == NULL) {
        return (mx_std_debug_local_t) { .name = "(temporary)", .value = mx_frame_reg(f, temp) };
    } else if (mx_ir_local_is_hidden_pack(local)) {
        return (mx_std_debug_local_t) { .name = local->name, .value = mx_obj_of_nil() };
    } else {
        return (mx_std_debug_local_t) { .name = local->name, .value = mx_frame_reg(f, local->reg) };
    }
}

const char *mx_std_debug_local_set(mx_std_state_t *ls, const mx_frame_t *f, int64_t n, mx_obj_t v) {
    mx_t *vm = ls->vm;
    if (n >= 1 && n <= mx_std_debug_temps(ls, f)) {
        mx_thread_objs(f->th, f->p + 4)[n - 1] = v;
        return "(C temporary)";
    } else if (!f->is_lua) {
        return NULL;
    } else if (n < 0) {
        mx_std_debug_vararg_t got = mx_std_debug_vararg(f, -n);
        if (!got.is_found) {
            return NULL;
        } else if (got.table != NULL) {
            mx_table_set(vm, got.table, mx_obj_of_int(-n), v);
        } else {
            *got.at = v;
        }
        return "(vararg)";
    }
    const mx_ir_local_t *local = mx_frame_local(f, n);
    uint32_t temp = mx_frame_temp(f, n);
    vm->jit.pokes += 1;
    if (local != NULL && (local->is_pack || mx_frame_set_reg(vm, f, local->reg, v))) {
        return local->name;
    } else if (local == NULL && temp != 0 && mx_frame_set_reg(vm, f, temp, v)) {
        return "(temporary)";
    } else {
        return NULL;
    }
}

int32_t mx_std_debug_getlocal(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    mx_std_debug_target_t tg = mx_std_debug_target(ls);
    int64_t n = mx_std_checkinteger(ls, tg.arg + 2);
    if (vm->std_error.is_set) {
        return 0;
    } else if (mx_std_isfunction(ls, tg.arg + 1)) {
        mx_std_pushstring(ls, mx_std_debug_param_name(*mx_std_at(ls, tg.arg + 1), n));
        return 1;
    }
    mx_frame_t f = mx_std_debug_frame(tg.th, mx_std_checkinteger(ls, tg.arg + 1));
    if (vm->std_error.is_set) {
        return 0;
    } else if (!f.is_valid) {
        return mx_std_argerror(ls, tg.arg + 1, "level out of range");
    }
    mx_std_debug_local_t local = mx_std_debug_local(ls, &f, n);
    mx_std_pushstring(ls, local.name);
    if (local.name == NULL) {
        return 1;
    } else {
        mx_std_push(ls, local.value);
        return 2;
    }
}

int32_t mx_std_debug_setlocal(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    mx_std_debug_target_t tg = mx_std_debug_target(ls);
    int64_t level = mx_std_checkinteger(ls, tg.arg + 1);
    int64_t n = mx_std_checkinteger(ls, tg.arg + 2);
    if (vm->std_error.is_set) {
        return 0;
    }
    mx_frame_t f = mx_std_debug_frame(tg.th, level);
    if (!f.is_valid) {
        return mx_std_argerror(ls, tg.arg + 1, "level out of range");
    }
    mx_std_checkany(ls, tg.arg + 3);
    if (vm->std_error.is_set) {
        return 0;
    }
    mx_std_pushstring(ls, mx_std_debug_local_set(ls, &f, n, *mx_std_at(ls, tg.arg + 3)));
    return 1;
}

const char *mx_std_debug_upname(mx_t *vm, mx_obj_t fn, int64_t n) {
    if (n < 1 || n > mx_std_debug_nups(vm, fn)) {
        return NULL;
    } else if (mx_obj_is_closure(fn)) {
        const char *name = mx_obj_get_closure(fn)->block->func->upvals[n - 1].name;
        if (name == NULL) {
            return "(no name)";
        } else {
            return name;
        }
    } else {
        return "";
    }
}

int32_t mx_std_debug_getupvalue(mx_std_state_t *ls) {
    int64_t n = mx_std_checkinteger(ls, 2);
    mx_std_checktype(ls, 1, MX_LUA_TYPE_FUNCTION);
    if (ls->vm->std_error.is_set) {
        return 0;
    }
    mx_obj_t fn = *mx_std_at(ls, 1);
    const char *name = mx_std_debug_upname(ls->vm, fn, n);
    if (name == NULL) {
        return 0;
    }
    mx_std_pushstring(ls, name);
    mx_std_push(ls, mx_std_debug_upget(fn, n));
    return 2;
}

mx_obj_t mx_std_debug_upget(mx_obj_t fn, int64_t n) {
    if (mx_obj_is_closure(fn)) {
        return mx_upval_get(mx_obj_get_closure(fn)->upvals[n - 1]);
    } else {
        return ((mx_obj_cfn_t *)mx_obj_data_head(fn))->values[n - 1];
    }
}

void mx_std_debug_upset(mx_t *vm, mx_obj_t fn, int64_t n, mx_obj_t v) {
    if (mx_obj_is_closure(fn)) {
        vm->jit.pokes += 1;
        mx_upval_set(vm, mx_obj_get_closure(fn)->upvals[n - 1], v);
    } else {
        mx_obj_cfn_t *cfn = (mx_obj_cfn_t *)mx_obj_data_head(fn);
        mx_gc_write_barrier(vm, cfn, v);
        cfn->values[n - 1] = v;
    }
}

int32_t mx_std_debug_setupvalue(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    mx_std_checkany(ls, 3);
    int64_t n = mx_std_checkinteger(ls, 2);
    mx_std_checktype(ls, 1, MX_LUA_TYPE_FUNCTION);
    if (vm->std_error.is_set) {
        return 0;
    }
    mx_obj_t fn = *mx_std_at(ls, 1);
    const char *name = mx_std_debug_upname(vm, fn, n);
    if (name == NULL) {
        return 0;
    }
    mx_std_debug_upset(vm, fn, n, *mx_std_at(ls, 3));
    mx_std_pushstring(ls, name);
    return 1;
}

void *mx_std_debug_upid(mx_std_state_t *ls, mx_std_slot_t fslot, mx_std_slot_t nslot) {
    int64_t n = mx_std_checkinteger(ls, nslot);
    mx_std_checktype(ls, fslot, MX_LUA_TYPE_FUNCTION);
    if (ls->vm->std_error.is_set) {
        return NULL;
    } else {
        return mx_std_debug_upid_of(ls->vm, *mx_std_at(ls, fslot), n);
    }
}

void *mx_std_debug_upid_of(mx_t *vm, mx_obj_t fn, int64_t n) {
    if (n < 1 || n > mx_std_debug_nups(vm, fn)) {
        return NULL;
    } else if (mx_obj_is_closure(fn)) {
        mx_obj_upval_t *uv = mx_obj_get_closure(fn)->upvals[n - 1];
        mx_gc_note_ident_key(vm, uv);
        return uv;
    } else {
        mx_obj_cfn_t *cfn = (mx_obj_cfn_t *)mx_obj_data_head(fn);
        mx_gc_note_ident_key(vm, cfn);
        return &cfn->values[n - 1];
    }
}

void mx_std_debug_upjoin(mx_t *vm, mx_obj_t f1, int64_t n1, mx_obj_t f2, int64_t n2) {
    mx_obj_closure_t *cl = mx_obj_get_closure(f1);
    mx_obj_upval_t *uv = mx_obj_get_closure(f2)->upvals[n2 - 1];
    mx_gc_write_barrier(vm, cl, mx_obj_of_data(uv));
    vm->jit.pokes += 1;
    cl->upvals[n1 - 1] = uv;
}

int32_t mx_std_debug_upvalueid(mx_std_state_t *ls) {
    void *id = mx_std_debug_upid(ls, 1, 2);
    if (id == NULL) {
        mx_std_pushnil(ls);
    } else {
        mx_std_push(ls, mx_obj_of_lightuserdata(id));
    }
    return 1;
}

int32_t mx_std_debug_upvaluejoin(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    if (mx_std_debug_upid(ls, 1, 2) == NULL) {
        return mx_std_argerror(ls, 2, "invalid upvalue index");
    } else if (mx_std_debug_upid(ls, 3, 4) == NULL) {
        return mx_std_argerror(ls, 4, "invalid upvalue index");
    }
    mx_obj_t f1 = *mx_std_at(ls, 1);
    mx_obj_t f2 = *mx_std_at(ls, 3);
    if (!mx_obj_is_closure(f1)) {
        return mx_std_argerror(ls, 1, "Lua function expected");
    } else if (!mx_obj_is_closure(f2)) {
        return mx_std_argerror(ls, 3, "Lua function expected");
    }
    mx_std_debug_upjoin(vm, f1, mx_std_checkinteger(ls, 2), f2, mx_std_checkinteger(ls, 4));
    return 0;
}

int32_t mx_std_debug_traceback(mx_std_state_t *ls) {
    mx_std_debug_target_t tg = mx_std_debug_target(ls);
    mx_std_str_t msg = mx_std_tostring(ls, tg.arg + 1);
    if (msg.ptr == NULL && !mx_std_isnoneornil(ls, tg.arg + 1)) {
        mx_std_pushvalue(ls, tg.arg + 1);
        return 1;
    }
    int64_t def;
    if (tg.th == ls->th) {
        def = 1;
    } else {
        def = 0;
    }
    int64_t level = mx_std_optinteger(ls, tg.arg + 2, def);
    if (ls->vm->std_error.is_set) {
        return 0;
    }
    mx_str_t *out = mx_str_new();
    if (msg.ptr != NULL) {
        mx_str_append(out, msg.ptr, (uint32_t)msg.len);
        mx_str_format(out, "\n");
    }
    uint32_t from;
    if (level >= 0 && level < UINT32_MAX) {
        from = (uint32_t)level;
    } else {
        from = UINT32_MAX;
    }
    mx_trace_append(ls->vm, out, tg.th, from);
    mx_std_pushlstring(ls, out->buf, out->len);
    mx_str_free(out);
    return 1;
}

int32_t mx_std_debug_debug(mx_std_state_t *ls) {
    char line[4096];
    while (true) {
        fputs("lua_debug> ", stderr);
        fflush(stderr);
        if (fgets(line, sizeof(line), stdin) == NULL || strcmp(line, "cont\n") == 0) {
            return 0;
        }
        int32_t top = ls->top;
        if (mx_std_load_chunk(ls, line, strlen(line), "=(debug command)", "bt", mx_lua_of(ls->vm)->std) != MX_STD_OK || mx_std_pcall(ls, 0, 0, 0) != MX_STD_OK) {
            mx_std_tostring_meta(ls, -1);
            fprintf(stderr, "%s\n", mx_std_tostring(ls, -1).ptr);
        }
        ls->top = top;
    }
}

mx_obj_t mx_std_debug_hook_fn(mx_t *vm, mx_thread_t *th) {
    mx_obj_t hooks = mx_lua_of(vm)->hooks;
    if (mx_obj_is_nil(hooks)) {
        return hooks;
    } else {
        return mx_table_get(mx_obj_get_table(hooks), mx_obj_of_thread(th));
    }
}

mx_obj_t mx_std_debug_hook_call(mx_t *vm, mx_thread_t *th, mx_lua_hook_event_t event, int64_t line) {
    mx_obj_t at;
    if (line >= 0) {
        at = mx_obj_of_int(line);
    } else {
        at = mx_obj_of_nil();
    }
    return mx_call(vm, mx_std_debug_hook_fn(vm, th), 2, (mx_obj_t[2]) { mx_obj_intern(vm, mx_lua_hook_event_names[event]), at });
}

mx_obj_t mx_std_debug_hook_fire(mx_t *vm, mx_thread_t *th, mx_lua_hook_event_t event, int64_t line, mx_lua_transfer_t transfer) {
    mx_lua_hook_t *hook = th->hook;
    mx_frame_t f = mx_frame_at_level(th, 0);
    hook->fired_at = f.p;
    hook->called_at = th->top;
    hook->transfer = transfer;
    if (vm->rets_saved.len != 0) {
        hook->rets_at = vm->rets_saved.len - 1;
    }
    hook->is_in_hook = true;
    mx_obj_t got;
    if (hook->cfn != NULL) {
        got = mx_std_capi_hook(vm, th, event, line);
    } else {
        got = mx_std_debug_hook_call(vm, th, event, line);
    }
    hook->is_in_hook = false;
    if (mx_obj_is_error(got)) {
        return got;
    } else {
        return mx_obj_of_nil();
    }
}

void mx_std_debug_hook_returned(mx_thread_t *th) {
    mx_lua_hook_t *hook = th->hook;
    mx_frame_iter_t it = mx_frame_iter(th);
    mx_frame_t f = mx_frame_next(&it);
    hook->last_frame = MX_THREAD_NONE;
    if (f.tag != MX_LINK_ENTRY && f.tag != MX_LINK_BOTTOM) {
        mx_frame_t up = mx_frame_next(&it);
        while (up.is_valid && !up.is_lua) {
            up = mx_frame_next(&it);
        }
        if (up.is_valid) {
            hook->last_frame = up.p;
            hook->last_line = mx_frame_line(&up);
            hook->is_resumed = true;
        }
    }
}

mx_obj_t mx_std_debug_hook_step(mx_t *vm, mx_thread_t *th, const mx_resume_t *at) {
    mx_lua_hook_t *hook = th->hook;
    mx_frame_t f = mx_frame_at_level(th, 0);
    int64_t line = mx_frame_line(&f);
    uint64_t pos = ((uint64_t)at->target->id << 32) | at->resume_at;
    bool is_new = f.p != hook->last_frame;
    bool is_back = !hook->is_resumed && pos <= hook->last_at;
    bool is_line = (hook->mask & MX_LUA_HOOK_LINE) != 0 && (is_new || is_back || line != hook->last_line);
    hook->last_frame = f.p;
    hook->last_line = line;
    hook->last_at = pos;
    hook->is_resumed = false;
    if ((hook->mask & MX_LUA_HOOK_COUNT) != 0) {
        hook->counter -= 1;
        if (hook->counter <= 0) {
            hook->counter = hook->count;
            mx_obj_t err = mx_std_debug_hook_fire(vm, th, MX_LUA_HOOK_EVENT_COUNT, -1, MX_LUA_TRANSFER_NONE);
            if (mx_obj_is_error(err)) {
                return err;
            }
        }
    }
    if (is_line) {
        return mx_std_debug_hook_fire(vm, th, MX_LUA_HOOK_EVENT_LINE, line, MX_LUA_TRANSFER_NONE);
    } else {
        return mx_obj_of_nil();
    }
}

mx_obj_t mx_std_debug_hook(mx_t *vm, mx_thread_t *th, const mx_resume_t *at, mx_hook_event_t event) {
    mx_lua_hook_t *hook = th->hook;
    if (hook == NULL || hook->mask == 0 || hook->is_in_hook) {
        return mx_obj_of_nil();
    }
    switch (event) {
        case MX_HOOK_EVENT_STEP: {
            return mx_std_debug_hook_step(vm, th, at);
        }
        case MX_HOOK_EVENT_CALL: {
            mx_lua_hook_event_t name;
            if (hook->is_tail) {
                name = MX_LUA_HOOK_EVENT_TAIL;
            } else {
                name = MX_LUA_HOOK_EVENT_CALL;
            }
            hook->is_tail = false;
            hook->last_frame = MX_THREAD_NONE;
            mx_lua_transfer_t transfer;
            if (mx_link_is_c(mx_link_tag(th->slots[th->frame].bits))) {
                transfer = MX_LUA_TRANSFER_ARGS;
            } else {
                transfer = MX_LUA_TRANSFER_PARAMS;
            }
            if ((hook->mask & MX_LUA_HOOK_CALL) != 0) {
                return mx_std_debug_hook_fire(vm, th, name, -1, transfer);
            } else {
                return mx_obj_of_nil();
            }
        }
        case MX_HOOK_EVENT_RETURN:
        case MX_HOOK_EVENT_RETURN_VALS: {
            mx_lua_transfer_t transfer;
            if (event == MX_HOOK_EVENT_RETURN) {
                transfer = MX_LUA_TRANSFER_TERM;
            } else {
                transfer = MX_LUA_TRANSFER_VALS;
            }
            mx_obj_t err;
            if ((hook->mask & MX_LUA_HOOK_RETURN) != 0) {
                err = mx_std_debug_hook_fire(vm, th, MX_LUA_HOOK_EVENT_RETURN, -1, transfer);
            } else {
                err = mx_obj_of_nil();
            }
            mx_std_debug_hook_returned(th);
            return err;
        }
        default: {
            hook->is_tail = true;
            return mx_obj_of_nil();
        }
    }
}

uint32_t mx_std_debug_flag(char c) {
    switch (c) {
        case 'c': {
            return MX_LUA_HOOK_CALL;
        }
        case 'r': {
            return MX_LUA_HOOK_RETURN;
        }
        case 'l': {
            return MX_LUA_HOOK_LINE;
        }
        default: {
            return 0;
        }
    }
}

int32_t mx_std_debug_sethook(mx_std_state_t *ls) {
    mx_t *vm = ls->vm;
    mx_std_debug_target_t tg = mx_std_debug_target(ls);
    mx_obj_t fn;
    uint32_t mask;
    int64_t count;
    if (mx_std_isnoneornil(ls, tg.arg + 1)) {
        fn = mx_obj_of_nil();
        mask = 0;
        count = 0;
    } else {
        const char *smask = mx_std_checkstring(ls, tg.arg + 2).ptr;
        mx_std_checktype(ls, tg.arg + 1, MX_LUA_TYPE_FUNCTION);
        count = mx_std_optinteger(ls, tg.arg + 3, 0);
        if (vm->std_error.is_set) {
            return 0;
        }
        if (count > 0) {
            mask = MX_LUA_HOOK_COUNT;
        } else {
            mask = 0;
        }
        for (const char *p = smask; *p != '\0'; p++) {
            mask |= mx_std_debug_flag(*p);
        }
        if (mask == 0) {
            fn = mx_obj_of_nil();
        } else {
            fn = *mx_std_at(ls, tg.arg + 1);
        }
    }
    mx_lua_t *lua = mx_lua_of(vm);
    if (mx_obj_is_nil(lua->hooks)) {
        mx_obj_table_t *hooks = mx_table_new(vm);
        lua->hooks = mx_obj_of_table(hooks);
        hooks->meta = hooks;
        mx_table_set(vm, hooks, lua->meta_keys[MX_LUA_META_KEY_MODE], mx_obj_intern(vm, "k"));
        mx_table_set(vm, mx_obj_get_table(lua->registry), mx_obj_intern(vm, "_HOOKKEY"), lua->hooks);
    }
    mx_table_set(vm, mx_obj_get_table(lua->hooks), mx_obj_of_thread(tg.th), fn);
    mx_std_debug_hook_set(vm, tg.th, NULL, mask, count);
    return 0;
}

void mx_std_debug_hook_set(mx_t *vm, mx_thread_t *th, mx_lua_hookf_t *cfn, uint32_t mask, int64_t count) {
    if (th->hook == NULL) {
        th->hook = mx_mem_calloc(sizeof(mx_lua_hook_t));
    }
    mx_lua_hook_t *hook = th->hook;
    vm->nhooks += (uint32_t)(mask != 0) - (uint32_t)(hook->mask != 0);
    hook->cfn = cfn;
    hook->mask = mask;
    hook->count = count;
    hook->counter = count;
    hook->last_frame = MX_THREAD_NONE;
    hook->is_tail = false;
    vm->hooks.debug = mx_std_debug_hook;
    vm->is_hooked = vm->nhooks != 0;
    vm->interrupt = 1;
}

void mx_std_debug_hook_inherit(mx_t *vm, mx_thread_t *th) {
    const mx_lua_hook_t *from = vm->thread->hook;
    if (from != NULL && from->mask != 0 && from->cfn != NULL) {
        mx_std_debug_hook_set(vm, th, from->cfn, from->mask, from->count);
    }
}

int32_t mx_std_debug_gethook(mx_std_state_t *ls) {
    mx_thread_t *th = mx_std_debug_target(ls).th;
    const mx_lua_hook_t *hook = th->hook;
    if (hook == NULL || hook->mask == 0) {
        mx_std_pushnil(ls);
        return 1;
    }
    char mask[3];
    uint32_t n = 0;
    for (const char *p = "crl"; *p != '\0'; p++) {
        if ((hook->mask & mx_std_debug_flag(*p)) != 0) {
            mask[n] = *p;
            n += 1;
        }
    }
    if (hook->cfn != NULL) {
        mx_std_pushstring(ls, "external hook");
    } else {
        mx_std_push(ls, mx_std_debug_hook_fn(ls->vm, th));
    }
    mx_std_pushlstring(ls, mask, n);
    mx_std_pushinteger(ls, hook->count);
    return 3;
}

int32_t mx_std_debug_getuservalue(mx_std_state_t *ls) {
    int64_t n = mx_std_optinteger(ls, 2, 1);
    mx_obj_t *at = mx_std_at(ls, 1);
    if (at == NULL || !mx_std_udata_is(ls->vm, *at) || n < 1 || (uint64_t)n > mx_std_udata_nuv(*at)) {
        mx_std_pushnil(ls);
        return 1;
    }
    mx_std_push(ls, mx_table_get(mx_obj_get_table(*at), mx_obj_of_int(n)));
    mx_std_pushboolean(ls, true);
    return 2;
}

int32_t mx_std_debug_setuservalue(mx_std_state_t *ls) {
    mx_obj_t *at = mx_std_at(ls, 1);
    if (at != NULL && mx_obj_is_lightuserdata(*at)) {
        return mx_std_typeerror(ls, 1, "userdata");
    }
    mx_std_checktype(ls, 1, MX_LUA_TYPE_USERDATA);
    mx_std_checkany(ls, 2);
    int64_t n = mx_std_optinteger(ls, 3, 1);
    if (ls->vm->std_error.is_set) {
        return 0;
    } else if (!mx_std_udata_is(ls->vm, *at) || n < 1 || (uint64_t)n > mx_std_udata_nuv(*at)) {
        mx_std_pushnil(ls);
    } else {
        mx_table_set(ls->vm, mx_obj_get_table(*at), mx_obj_of_int(n), *mx_std_at(ls, 2));
        mx_std_pushvalue(ls, 1);
    }
    return 1;
}

int32_t mx_std_debug_getmetatable(mx_std_state_t *ls) {
    mx_std_checkany(ls, 1);
    if (!ls->vm->std_error.is_set && !mx_std_getmetatable(ls, 1)) {
        mx_std_pushnil(ls);
    }
    return 1;
}

int32_t mx_std_debug_setmetatable(mx_std_state_t *ls) {
    mx_lua_type_t t = mx_std_type(ls, 2);
    if (t != MX_LUA_TYPE_NIL && t != MX_LUA_TYPE_TABLE) {
        return mx_std_typeerror(ls, 2, "nil or table");
    }
    mx_std_settop(ls, 2);
    mx_std_setmetatable(ls, 1);
    return 1;
}

int32_t mx_std_debug_getregistry(mx_std_state_t *ls) {
    mx_std_push(ls, mx_lua_of(ls->vm)->registry);
    return 1;
}

const mx_std_reg_t mx_std_debug_regs[] = {
    (mx_std_reg_t) { .name = "traceback", .fn = mx_std_debug_traceback },
    (mx_std_reg_t) { .name = "getinfo", .fn = mx_std_debug_getinfo },
    (mx_std_reg_t) { .name = "debug", .fn = mx_std_debug_debug },
    (mx_std_reg_t) { .name = "sethook", .fn = mx_std_debug_sethook },
    (mx_std_reg_t) { .name = "gethook", .fn = mx_std_debug_gethook },
    (mx_std_reg_t) { .name = "getlocal", .fn = mx_std_debug_getlocal },
    (mx_std_reg_t) { .name = "setlocal", .fn = mx_std_debug_setlocal },
    (mx_std_reg_t) { .name = "getupvalue", .fn = mx_std_debug_getupvalue },
    (mx_std_reg_t) { .name = "setupvalue", .fn = mx_std_debug_setupvalue },
    (mx_std_reg_t) { .name = "upvalueid", .fn = mx_std_debug_upvalueid },
    (mx_std_reg_t) { .name = "upvaluejoin", .fn = mx_std_debug_upvaluejoin },
    (mx_std_reg_t) { .name = "getuservalue", .fn = mx_std_debug_getuservalue },
    (mx_std_reg_t) { .name = "setuservalue", .fn = mx_std_debug_setuservalue },
    (mx_std_reg_t) { .name = "getmetatable", .fn = mx_std_debug_getmetatable },
    (mx_std_reg_t) { .name = "setmetatable", .fn = mx_std_debug_setmetatable },
    (mx_std_reg_t) { .name = "getregistry", .fn = mx_std_debug_getregistry },
    (mx_std_reg_t) {},
};

void mx_std_open_debug(mx_std_state_t *ls) {
    mx_std_newlib(ls, "debug", mx_std_debug_regs);
    mx_std_pop(ls, 1);
}

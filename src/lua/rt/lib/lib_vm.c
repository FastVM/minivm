
#include "../api/std.h"
#include "../lua.h"
#include "../../../vm/gc.h"
#include "../../../value/kind.h"
#include "../../../value/obj.h"

int32_t mx_std_vm_setop(mx_std_state_t *ls) {
    mx_std_checktype(ls, 1, MX_LUA_TYPE_TABLE);
    const char *opname = mx_std_checkstring(ls, 2).ptr;
    mx_std_checktype(ls, 3, MX_LUA_TYPE_FUNCTION);
    if (ls->vm->std_error.is_set) {
        return 0;
    }
    for (mx_op_t op = 0; op < MX_OP_COUNT; op++) {
        if (strcmp(mx_op_names[op], opname) == 0) {
            mx_kind_set_op(ls->vm, mx_obj_kind(*mx_std_at(ls, 1)), op, *mx_std_at(ls, 3));
            return 0;
        }
    }
    return mx_std_argerror(ls, 2, "unknown op");
}

int32_t mx_std_vm_typename(mx_std_state_t *ls) {
    mx_std_checkany(ls, 1);
    if (ls->vm->std_error.is_set) {
        return 0;
    }
    mx_std_pushstring(ls, mx_kind_name(ls->vm, mx_obj_kind(*mx_std_at(ls, 1))));
    return 1;
}

const char *const mx_std_vm_phases[MX_OPT_PHASE_COUNT] = {
    [MX_OPT_PHASE_BUILD] = "opt_build_ns",
    [MX_OPT_PHASE_OPTIMIZE] = "opt_optimize_ns",
    [MX_OPT_PHASE_SCHEDULE] = "opt_schedule_ns",
    [MX_OPT_PHASE_ALLOC] = "opt_alloc_ns",
    [MX_OPT_PHASE_EMIT] = "opt_emit_ns",
};

size_t mx_std_vm_arena_used(const mx_arena_t *arena) {
    size_t used = 0;
    for (const mx_arena_chunk_t *chunk = arena->chunks; chunk != NULL; chunk = chunk->next) {
        used += chunk->used;
    }
    return used;
}

int32_t mx_std_vm_stats(mx_std_state_t *ls) {
    const mx_stats_t *stats = &ls->vm->stats;
    mx_std_newtable(ls);
    for (mx_opt_phase_t phase = 0; phase < MX_OPT_PHASE_COUNT; phase++) {
        mx_std_pushinteger(ls, (int64_t)stats->opt_ns[phase]);
        mx_std_setfield(ls, -2, mx_std_vm_phases[phase]);
    }
    mx_std_pushinteger(ls, (int64_t)stats->opt_compiles);
    mx_std_setfield(ls, -2, "opt_compiles");
    mx_std_pushinteger(ls, (int64_t)stats->opt_fails);
    mx_std_setfield(ls, -2, "opt_fails");
    mx_std_pushinteger(ls, (int64_t)stats->opt_nodes);
    mx_std_setfield(ls, -2, "opt_nodes");
    mx_std_pushinteger(ls, (int64_t)stats->opt_hops);
    mx_std_setfield(ls, -2, "opt_hops");
    mx_std_pushinteger(ls, (int64_t)stats->opt_bytes);
    mx_std_setfield(ls, -2, "opt_bytes");
    mx_std_pushinteger(ls, (int64_t)stats->jit_versions);
    mx_std_setfield(ls, -2, "jit_compiles");
    mx_std_pushinteger(ls, (int64_t)stats->jit_again);
    mx_std_setfield(ls, -2, "jit_recompiles");
    mx_std_pushinteger(ls, (int64_t)stats->jit_bytes);
    mx_std_setfield(ls, -2, "jit_bytes");
    mx_std_pushinteger(ls, (int64_t)stats->jit_ns);
    mx_std_setfield(ls, -2, "jit_ns");
    mx_std_pushinteger(ls, (int64_t)ls->vm->stats.versions);
    mx_std_setfield(ls, -2, "versions");
    mx_std_pushinteger(ls, (int64_t)ls->vm->stats.version_bytes);
    mx_std_setfield(ls, -2, "version_bytes");
    mx_std_pushinteger(ls, (int64_t)mx_gc_bytes(ls->vm));
    mx_std_setfield(ls, -2, "heap_bytes");
    size_t held = 0;
    size_t used = 0;
    for (const mx_unit_t *unit = ls->vm->units; unit != NULL; unit = unit->next) {
        held += mx_unit_bytes(unit);
        used += mx_std_vm_arena_used(&unit->arena);
    }
    mx_std_pushinteger(ls, (int64_t)held);
    mx_std_setfield(ls, -2, "unit_bytes");
    mx_std_pushinteger(ls, (int64_t)used);
    mx_std_setfield(ls, -2, "unit_used");
    return 1;
}

int32_t mx_std_vm_gc(mx_std_state_t *ls) {
    ls->vm->gc->is_major_forced = true;
    mx_std_sync(ls);
    mx_gc_collect(ls->vm);
    return 0;
}

int32_t mx_std_vm_version(mx_std_state_t *ls) {
    mx_std_pushstring(ls, MX_VERSION);
    return 1;
}

const mx_std_reg_t mx_std_vm_regs[] = {
    (mx_std_reg_t) { .name = "setop", .fn = mx_std_vm_setop },
    (mx_std_reg_t) { .name = "typename", .fn = mx_std_vm_typename },
    (mx_std_reg_t) { .name = "stats", .fn = mx_std_vm_stats },
    (mx_std_reg_t) { .name = "gc", .fn = mx_std_vm_gc },
    (mx_std_reg_t) { .name = "version", .fn = mx_std_vm_version },
    (mx_std_reg_t) {},
};

void mx_std_open_vm(mx_std_state_t *ls) {
    mx_std_newlib(ls, "vm", mx_std_vm_regs);
    mx_std_pop(ls, 1);
}

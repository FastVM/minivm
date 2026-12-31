
#include "unit.h"
#include "../jit/jit.h"
#include "../value/string.h"
#include "../value/table.h"
#include "../vm/gc.h"

mx_unit_t *mx_unit_new(mx_t *vm) {
    mx_unit_t *unit;
    if (vm->unit_spare != NULL) {
        unit = vm->unit_spare;
        vm->unit_spare = unit->next;
        vm->unit_nspare -= 1;
    } else {
        unit = mx_mem_alloc(sizeof(mx_unit_t));
    }
    *unit = (mx_unit_t) {};
    unit->next = vm->units;
    unit->mark = vm->gc->mark_value;
    unit->arena.next_bytes = MX_UNIT_ARENA_FIRST;
    unit->arena.pool = &vm->unit_pool;
    vm->units = unit;
    return unit;
}

void mx_unit_free(mx_unit_t *unit) {
    mx_unit_clear(unit);
    mx_mem_free(unit);
}

void mx_unit_clear(mx_unit_t *unit) {
    mx_version_caches_free(unit->caches);
    mx_mem_free(unit->slots.ptr);
    mx_mem_free(unit->pins.ptr);
    mx_mem_free(unit->jit_chunks.ptr);
    mx_mem_free(unit->text);
    mx_arena_free(&unit->arena);
}

void mx_unit_recycle(mx_t *vm, mx_unit_t *unit) {
    if (vm->unit_nspare < MX_UNIT_SPARE_MAX) {
        mx_unit_clear(unit);
        unit->next = vm->unit_spare;
        vm->unit_spare = unit;
        vm->unit_nspare += 1;
    } else {
        mx_unit_free(unit);
    }
}

void mx_unit_free_all(mx_t *vm) {
    mx_unit_t *unit = vm->units;
    while (unit != NULL) {
        mx_unit_t *next = unit->next;
        mx_unit_free(unit);
        unit = next;
    }
    vm->units = NULL;
    unit = vm->unit_spare;
    while (unit != NULL) {
        mx_unit_t *next = unit->next;
        mx_mem_free(unit);
        unit = next;
    }
    vm->unit_spare = NULL;
    vm->unit_nspare = 0;
}

mx_unit_t *mx_unit_of_code(const uint8_t *code) {
    return mx_code_version(code)->block->func->unit;
}

void mx_unit_slots_put(mx_unit_slots_t *slots, uintptr_t slot) {
    size_t at = mx_vm_hash_slot(slot, slots->cap);
    while (slots->ptr[at] != 0 && slots->ptr[at] != slot) {
        at = (at + 1) & (slots->cap - 1);
    }
    if (slots->ptr[at] == 0) {
        slots->ptr[at] = slot;
        slots->len += 1;
    }
}

void mx_unit_note(mx_unit_t *unit, uintptr_t slot) {
    mx_unit_slots_t *slots = &unit->slots;
    if ((slots->len + 1) * 2 > slots->cap) {
        mx_unit_slots_t old = *slots;
        size_t cap = 16;
        if (old.cap != 0) {
            cap = old.cap * 2;
        }
        *slots = (mx_unit_slots_t) { .ptr = mx_mem_calloc(sizeof(uintptr_t) * cap), .cap = cap };
        for (size_t i = 0; i < old.cap; i++) {
            if (old.ptr[i] != 0) {
                mx_unit_slots_put(slots, old.ptr[i]);
            }
        }
        mx_mem_free(old.ptr);
    }
    mx_unit_slots_put(slots, slot);
}

void mx_unit_note_cache(mx_unit_t *owner, const mx_resume_cache_t *cache, const uint8_t *code) {
    if (code != NULL && mx_unit_of_code(code) != owner) {
        mx_unit_note(owner, (uintptr_t)cache);
    }
}

void mx_unit_note_ways(mx_unit_t *owner, mx_code_way_t *ways, const uint8_t *code) {
    if (code != NULL && mx_unit_of_code(code) != owner) {
        mx_unit_note(owner, (uintptr_t)ways | MX_UNIT_SLOT_WAYS);
    }
}

bool mx_unit_is_doomed_code(const uint8_t *code) {
    return code != NULL && mx_unit_of_code(code)->is_doomed;
}

void mx_unit_clear_cache(mx_resume_cache_t *cache) {
    uint64_t ncleared = 0;
    if (mx_unit_is_doomed_code(cache->code)) {
        cache->key = 0;
        cache->code = NULL;
        ncleared += 1;
    }
    if (cache->more != NULL) {
        for (uint32_t i = 0; i < MX_RESUME_WAYS - 1; i++) {
            if (mx_unit_is_doomed_code(cache->more[i].code)) {
                cache->more[i] = (mx_resume_way_t) {};
                ncleared += 1;
            }
        }
        cache->more[MX_RESUME_WAYS - 1].key += ncleared;
    }
}

void mx_unit_clear_way(mx_code_way_t *way) {
    if (mx_unit_is_doomed_code(way->code)) {
        *way = (mx_code_way_t) {};
    }
}

void mx_unit_clear_slot(uintptr_t slot) {
    if ((slot & MX_UNIT_SLOT_WAYS) != 0) {
        mx_code_way_t *ways = (mx_code_way_t *)(slot & ~MX_UNIT_SLOT_WAYS);
        mx_unit_clear_way(&ways[0]);
        mx_unit_clear_way(&ways[1]);
    } else {
        mx_unit_clear_cache((mx_resume_cache_t *)slot);
    }
}

void mx_unit_pin(mx_unit_t *owner, mx_unit_t *unit) {
    if (unit != owner && unit->last_pinner != owner) {
        if (owner->pins.len == owner->pins.cap) {
            owner->pins.cap = owner->pins.cap * 2 + 8;
            owner->pins.ptr = mx_mem_realloc(owner->pins.ptr, sizeof(mx_unit_t *) * owner->pins.cap);
        }
        owner->pins.ptr[owner->pins.len] = unit;
        owner->pins.len += 1;
        unit->pin_count += 1;
        unit->last_pinner = owner;
    }
}

void mx_unit_release_pins(mx_unit_t *owner) {
    for (size_t i = 0; i < owner->pins.len; i++) {
        mx_unit_t *unit = owner->pins.ptr[i];
        unit->pin_count -= 1;
        if (unit->last_pinner == owner) {
            unit->last_pinner = NULL;
        }
    }
    owner->pins.len = 0;
}

void mx_unit_mark_sources(mx_t *vm) {
    if (vm->has_sources) {
        vm->has_sources = false;
        for (const mx_unit_t *unit = vm->units; unit != NULL; unit = unit->next) {
            if (unit->source != NULL) {
                vm->has_sources = true;
                mx_gc_mark_obj(vm->gc, &unit->source->head);
            }
        }
    }
}

void mx_unit_sweep_onlys(mx_t *vm, mx_unit_t *unit) {
    mx_ir_func_t **link = &unit->onlys;
    while (*link != NULL) {
        mx_ir_func_t *func = *link;
        mx_gc_fate_t fate = mx_gc_slot_fate(vm->gc, mx_obj_of_closure(func->only));
        if (fate.is_dead) {
            func->only = (mx_obj_closure_t *)&mx_obj_no_closure;
            func->closures = MX_IR_CLOSURES_MANY;
            *link = func->next_only;
        } else {
            func->only = mx_obj_get_closure(fate.slot);
            unit->has_young_ref = unit->has_young_ref || !func->only->head.is_old;
            link = &func->next_only;
        }
    }
}

mx_unit_ref_t *mx_unit_ref_new(mx_unit_t *unit, mx_obj_table_t *tbl) {
    mx_unit_ref_t *ref = mx_arena_alloc_back(&unit->arena, sizeof(mx_unit_ref_t));
    *ref = (mx_unit_ref_t) { .ptr = tbl, .next = unit->refs };
    unit->refs = ref;
    unit->has_young_ref = true;
    return ref;
}

void mx_unit_sweep_refs(mx_t *vm, mx_unit_t *unit) {
    mx_unit_ref_t **link = &unit->refs;
    while (*link != NULL) {
        mx_unit_ref_t *ref = *link;
        mx_gc_fate_t fate = mx_gc_slot_fate(vm->gc, mx_obj_of_table(ref->ptr));
        if (fate.is_dead) {
            ref->ptr = (mx_obj_table_t *)&mx_table_none;
            *link = ref->next;
        } else {
            ref->ptr = mx_obj_get_table(fate.slot);
            unit->has_young_ref = unit->has_young_ref || !ref->ptr->head.is_old;
            link = &ref->next;
        }
    }
}

void mx_unit_sweep(mx_t *vm, uint8_t mark, bool is_minor) {
    bool has_doomed = false;
    for (mx_unit_t *unit = vm->units; unit != NULL; unit = unit->next) {
        if (!is_minor) {
            unit->has_old = unit->old_mark == mark;
        }
        unit->is_doomed = unit->pin_count == 0 && !unit->has_old && unit->mark != mark;
        has_doomed = has_doomed || unit->is_doomed;
        if (!unit->is_doomed && (!is_minor || unit->has_young_ref)) {
            unit->has_young_ref = false;
            mx_unit_sweep_onlys(vm, unit);
            mx_unit_sweep_refs(vm, unit);
        }
    }
    if (has_doomed) {
        for (size_t i = 0; i < MX_VM_WHERE_CACHE; i++) {
            vm->where_cache[i].site = NULL;
        }
        for (size_t i = 0; i < MX_VM_CHUNK_CACHE; i++) {
            mx_chunk_cache_t *slot = &vm->chunk_cache[i];
            if (slot->unit != NULL && slot->unit->is_doomed) {
                *slot = (mx_chunk_cache_t) {};
            }
        }
        for (mx_unit_t *unit = vm->units; unit != NULL; unit = unit->next) {
            if (!unit->is_doomed) {
                for (size_t i = 0; i < unit->slots.cap; i++) {
                    if (unit->slots.ptr[i] != 0) {
                        mx_unit_clear_slot(unit->slots.ptr[i]);
                    }
                }
            }
        }
        for (mx_unit_t *unit = vm->units; unit != NULL; unit = unit->next) {
            if (unit->is_doomed) {
                mx_unit_release_pins(unit);
                mx_jit_release(vm, unit);
            }
        }
        mx_unit_t **link = &vm->units;
        while (*link != NULL) {
            mx_unit_t *unit = *link;
            if (unit->is_doomed) {
                *link = unit->next;
                mx_unit_recycle(vm, unit);
            } else {
                link = &unit->next;
            }
        }
    }
    if (!is_minor) {
        mx_arena_pool_trim(&vm->unit_pool);
    }
}

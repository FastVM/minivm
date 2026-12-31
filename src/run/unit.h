
#pragma once

#if !defined(MX_HEADER_RUN_UNIT)
#define MX_HEADER_RUN_UNIT

#include "hop.h"
#include "../vm/vm.h"

#define MX_UNIT_SLOT_WAYS (UINT64_C(1) << 63)
#define MX_UNIT_SPARE_MAX 256

mx_unit_t *mx_unit_new(mx_t *vm);
void mx_unit_free(mx_unit_t *unit);
void mx_unit_clear(mx_unit_t *unit);
void mx_unit_recycle(mx_t *vm, mx_unit_t *unit);
void mx_unit_free_all(mx_t *vm);
mx_unit_t *mx_unit_of_code(const uint8_t *code);
void mx_unit_slots_put(mx_unit_slots_t *slots, uintptr_t slot);
void mx_unit_note(mx_unit_t *unit, uintptr_t slot);
void mx_unit_note_cache(mx_unit_t *owner, const mx_resume_cache_t *cache, const uint8_t *code);
void mx_unit_note_ways(mx_unit_t *owner, mx_code_way_t *ways, const uint8_t *code);
bool mx_unit_is_doomed_code(const uint8_t *code);
void mx_unit_clear_cache(mx_resume_cache_t *cache);
void mx_unit_clear_way(mx_code_way_t *way);
void mx_unit_clear_slot(uintptr_t slot);
void mx_unit_pin(mx_unit_t *owner, mx_unit_t *unit);
void mx_unit_release_pins(mx_unit_t *owner);
void mx_unit_mark_sources(mx_t *vm);
void mx_unit_sweep_onlys(mx_t *vm, mx_unit_t *unit);
mx_unit_ref_t *mx_unit_ref_new(mx_unit_t *unit, mx_obj_table_t *tbl);
void mx_unit_sweep_refs(mx_t *vm, mx_unit_t *unit);
void mx_unit_sweep(mx_t *vm, uint8_t mark, bool is_minor);

static inline mx_unit_t *mx_unit_of_rec(const mx_resume_t *rec) {
    return rec->rb->block->func->unit;
}

#endif

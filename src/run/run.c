
#include "run.h"
#include "hop.h"
#include "op.h"
#include "unit.h"
#include "../jit/jit.h"
#include "../lua/rt/api/std.h"
#include "../lua/rt/coro.h"
#include "../lua/rt/meta.h"
#include "../vm/gc.h"
#include "../ir/ir.h"
#include "../value/error.h"
#include "../value/kind.h"
#include "../value/num.h"
#include "../value/obj.h"
#include "../value/string.h"
#include "../value/table.h"

void mx_run_cache_put(mx_t *vm, mx_unit_t *owner, mx_resume_cache_t *cache, uint64_t key, uint8_t *code) {
    mx_unit_note_cache(owner, cache, code);
    if (cache->code != NULL) {
        if (cache->more == NULL) {
            cache->more = mx_arena_alloc(&owner->ir, sizeof(mx_resume_way_t) * (MX_RESUME_WAYS - 1));
            for (uint32_t i = 0; i < MX_RESUME_WAYS - 1; i++) {
                cache->more[i] = (mx_resume_way_t) {};
            }
            vm->stats.version_bytes += (uint32_t)(sizeof(mx_resume_way_t) * (MX_RESUME_WAYS - 1));
        }
        for (uint32_t i = MX_RESUME_WAYS - 2; i > 0; i--) {
            cache->more[i] = cache->more[i - 1];
        }
        cache->more[0] = (mx_resume_way_t) { .key = cache->key, .code = cache->code };
    }
    cache->key = key;
    cache->code = code;
}

void mx_run_rec_put(mx_t *vm, const mx_resume_t *rec, uint64_t key, uint8_t *code) {
    mx_run_cache_put(vm, mx_unit_of_code(code), (mx_resume_cache_t *)&rec->cache, key, code);
}

mx_ffi_fast_t *mx_run_fast_of(const mx_t *vm, mx_ffi_t *fn) {
    for (const mx_ffi_fast_reg_t *r = vm->fasts; r != NULL && r->ffi != NULL; r++) {
        if (r->ffi == fn) {
            return r->fast;
        }
    }
    return NULL;
}

bool mx_run_cells_stale(const mx_resume_t *rec, const mx_val_t *base) {
    const mx_ir_func_t *func = rec->target->func;
    if (!func->has_cells) {
        return false;
    }
    for (uint32_t r = 0; r < rec->nkinds; r++) {
        mx_kind_t k = rec->kinds[r];
        if (mx_kind_is_open(k) && k != MX_KIND_CELL_ANY && base[func->nregs + r].bits != mx_kind_plain(k)) {
            return true;
        }
    }
    return false;
}

void mx_run_cells_write(const mx_resume_t *rec, mx_val_t *base, const mx_kind_t *kinds, uint32_t n) {
    uint32_t nregs = rec->target->func->nregs;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t r = rec->out + i;
        if (r < rec->nkinds && mx_kind_is_open(rec->kinds[r])) {
            base[nregs + r].bits = kinds[i];
        }
    }
}

mx_obj_t mx_run_meta_index_of(mx_t *vm, mx_obj_table_t *meta) {
    size_t at = (size_t)meta->hint - 1;
    if (meta->entries != NULL && meta->hint != 0 && at < mx_table_hash_cap(meta) && meta->entries[at].key_kind == MX_KIND_STRING && meta->entries[at].key.bits == vm->meta_get.key.val.bits) {
        return mx_table_entry_val(&meta->entries[at]);
    } else {
        mx_table_slot_t got = mx_table_get_string_slot(meta, vm->meta_get.key);
        if (got.slot >= 0 && meta->head.kind == vm->kinds.table) {
            meta->hint = (uint32_t)got.slot + 1;
        }
        return got.value;
    }
}

mx_run_found_t mx_run_index_chain(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key) {
    mx_obj_table_t *cur = tbl;
    for (uint32_t steps = 0; steps < MX_RUN_MAX_CHAIN; steps++) {
        mx_obj_t handler = mx_run_meta_index_of(vm, cur->meta);
        if (mx_obj_is_nil(handler)) {
            return (mx_run_found_t) { .value = mx_obj_of_nil(), .is_found = true };
        } else if (!mx_obj_is_table(handler) || !mx_obj_get_table(handler)->is_plain) {
            return (mx_run_found_t) { .value = mx_obj_of_nil(), .is_found = false };
        }
        cur = mx_obj_get_table(handler);
        mx_obj_t raw = mx_table_get(cur, key);
        if (!mx_obj_is_nil(raw) || cur->meta == NULL) {
            return (mx_run_found_t) { .value = raw, .is_found = true };
        }
    }
    return (mx_run_found_t) { .value = mx_obj_of_nil(), .is_found = false };
}

bool mx_run_chain_level(const mx_obj_table_t *tbl, uint32_t hash, mx_code_level_t *level) {
    if (tbl->entries == NULL) {
        level->is_empty = true;
        return true;
    } else {
        size_t cap = mx_table_hash_cap(tbl);
        size_t look = hash & (cap - 1);
        level->size = tbl->size;
        while (level->probes < cap && level->probes <= MX_CODE_CHAIN_PROBES) {
            const mx_table_entry_t *e = &tbl->entries[look];
            if (e->key_kind == MX_KIND_NIL) {
                level->has_hole = true;
                return true;
            } else if (e->hash == hash) {
                return false;
            }
            level->probes += 1;
            look = (look + 1) & (cap - 1);
        }
        return level->probes == cap;
    }
}

bool mx_run_chain_of(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_code_chain_t *chain) {
    uint32_t hash = mx_obj_get_string_raw(key)->hash;
    mx_obj_table_t *cur = tbl;
    while (hash != 0 && cur->is_plain) {
        mx_table_slot_t own = mx_table_get_string_slot(cur, key);
        if (own.slot >= 0) {
            chain->slot = (uint32_t)own.slot;
            return chain->n != 0 && !mx_obj_is_nil(own.value);
        } else if (cur->meta == NULL && chain->n != 0) {
            chain->is_absent = true;
            return chain->n < MX_CODE_CHAIN_LEVELS && mx_run_chain_level(cur, hash, &chain->levels[chain->n]);
        } else if (cur->meta == NULL || chain->n == MX_CODE_CHAIN_LEVELS || !mx_run_chain_level(cur, hash, &chain->levels[chain->n])) {
            return false;
        }
        mx_table_slot_t index = mx_table_get_string_slot(cur->meta, vm->meta_get.key);
        if (index.slot < 0 || index.value.kind != vm->kinds.table) {
            return false;
        }
        chain->levels[chain->n].index = (uint32_t)index.slot;
        chain->n += 1;
        cur = mx_obj_get_table(index.value);
    }
    return false;
}

bool mx_run_chain_same(const mx_code_chain_t *a, const mx_code_chain_t *b) {
    if (a->n != b->n || a->slot != b->slot || a->is_absent != b->is_absent) {
        return false;
    } else {
        for (uint32_t i = 0; i < MX_CODE_CHAIN_LEVELS; i++) {
            const mx_code_level_t *x = &a->levels[i];
            const mx_code_level_t *y = &b->levels[i];
            if (x->index != y->index || x->size != y->size || x->probes != y->probes || x->is_empty != y->is_empty || x->has_hole != y->has_hole) {
                return false;
            }
        }
        return true;
    }
}

void mx_run_chain_note(mx_t *vm, const mx_version_t *rb, mx_code_get_sk_t *op, mx_obj_table_t *tbl) {
    mx_code_chain_t chain = (mx_code_chain_t) {};
    op->notes -= 1;
    if (mx_run_chain_of(vm, tbl, mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key }), &chain)) {
        if (op->chains == NULL) {
            op->chains = mx_arena_alloc(&rb->block->func->unit->code, sizeof(mx_code_chains_t));
            *op->chains = (mx_code_chains_t) {};
        }
        mx_code_chains_t *chains = op->chains;
        uint32_t at = 0;
        while (at < chains->n && !mx_run_chain_same(&chains->ways[at], &chain)) {
            at += 1;
        }
        if (at == chains->n && at < MX_CODE_CHAIN_WAYS) {
            chains->ways[at] = chain;
            chains->n += 1;
        }
    }
}

mx_run_found_t mx_run_get(mx_t *vm, mx_obj_t t, mx_obj_t key) {
    if (mx_obj_is_table(t)) {
        mx_obj_table_t *tbl = mx_obj_get_table(t);
        if (tbl->is_plain) {
            mx_obj_t v = mx_table_get_inline(tbl, key);
            mx_obj_t handler = vm->kinds.ptr[t.kind].ops[MX_OP_GET];
            if (!mx_obj_is_nil(v) || tbl->meta == NULL) {
                return (mx_run_found_t) { .value = v, .is_found = true };
            } else if (mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_get.fn) {
                return mx_run_index_chain(vm, tbl, key);
            }
        }
    } else if (t.kind < vm->kinds.len) {
        mx_obj_t methods = vm->kinds.ptr[t.kind].get_methods;
        if (mx_obj_is_table(methods)) {
            return (mx_run_found_t) { .value = mx_table_get_inline(mx_obj_get_table(methods), key), .is_found = true };
        }
    }
    return (mx_run_found_t) { .value = mx_obj_of_nil(), .is_found = false };
}

mx_obj_t mx_run_call_handler(mx_t *vm, mx_obj_t fn) {
    if (!mx_obj_is_table(fn) || mx_obj_get_table(fn)->meta == NULL) {
        return mx_obj_of_nil();
    }
    mx_obj_t op = vm->kinds.ptr[fn.kind].ops[MX_OP_CALL];
    if (mx_obj_is_ffi(op) && mx_obj_get_ffi(op) == vm->meta_call.fn) {
        return mx_table_get(mx_obj_get_table(fn)->meta, vm->meta_call.key);
    } else {
        return mx_obj_of_nil();
    }
}

mx_code_way_t *mx_run_call_refill(mx_t *vm, mx_obj_t fn, mx_code_way_t *ways) {
    mx_obj_table_t *mt = mx_obj_get_table(fn)->meta;
    mx_obj_t op = vm->kinds.ptr[fn.kind].ops[MX_OP_CALL];
    if (mt == NULL || !mx_obj_is_ffi(op) || mx_obj_get_ffi(op) != vm->meta_call.fn) {
        return NULL;
    }
    mx_table_slot_t got = mx_table_get_string_slot(mt, vm->meta_call.key);
    if (got.slot < 0 || !mx_obj_is_closure(got.value)) {
        return NULL;
    }
    ways[1] = ways[0];
    ways[0] = (mx_code_way_t) {
        .meta = mt,
        .entries = mt->entries,
        .handler = got.value.val.bits,
        .slot = (uint32_t)got.slot,
    };
    return ways;
}

bool mx_run_set_is_raw(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key) {
    if (!tbl->is_plain) {
        return false;
    } else if (tbl->meta == NULL) {
        return true;
    }
    mx_obj_t handler = vm->kinds.ptr[tbl->head.kind].ops[MX_OP_SET];
    if (!mx_obj_is_ffi(handler) || mx_obj_get_ffi(handler) != vm->meta_set.fn) {
        return false;
    } else if (!mx_obj_is_nil(mx_table_get_inline(tbl, key))) {
        return true;
    } else {
        return mx_obj_is_nil(mx_table_get(tbl->meta, vm->meta_set.key));
    }
}

int32_t mx_run_set_str(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_obj_t value) {
    mx_str_t *buf = (mx_str_t *)mx_ref_obj(key.val.ref);
    if (buf->is_rope || buf->hash == 0 || tbl->entries == NULL) {
        return -1;
    }
    size_t len = mx_table_hash_cap(tbl);
    size_t mask = len - 1;
    size_t look = buf->hash & mask;
    for (size_t probe = 0; probe < len; probe++) {
        mx_table_entry_t *e = &tbl->entries[look];
        if (e->key_kind == MX_KIND_NIL) {
            if ((tbl->used + 1) * MX_TABLE_LOAD_DEN > len * MX_TABLE_LOAD_NUM && len > MX_TABLE_HASH_MIN_CAP) {
                return -1;
            }
            mx_gc_write_barrier(vm, tbl, value);
            tbl->used += 1;
            mx_table_entry_set_key(e, key, buf->hash);
            mx_table_entry_set_val(e, value);
            return (int32_t)look;
        } else if (e->key_kind == MX_KIND_STRING && e->hash == buf->hash) {
            if (e->key.bits == key.val.bits) {
                mx_gc_write_barrier_slot(vm, tbl, value);
                mx_table_entry_set_val(e, value);
                return (int32_t)look;
            }
            return -1;
        }
        look = (look + 1) & mask;
    }
    return -1;
}

bool mx_run_set_fits(const mx_obj_table_t *tbl, mx_obj_t key) {
    bool is_append = key.kind == MX_KIND_INT && (uint64_t)key.val.i64 - 1 == (uint64_t)tbl->array_len && !tbl->has_int_hash;
    if (is_append && tbl->array_len == tbl->array_cap) {
        return mx_mem_fits((size_t)tbl->array_cap * 2 * sizeof(mx_obj_t));
    } else if (!is_append && tbl->entries != NULL && ((size_t)tbl->used + 1) * MX_TABLE_LOAD_DEN > mx_table_hash_cap(tbl) * MX_TABLE_LOAD_NUM) {
        return mx_mem_fits(mx_table_hash_cap(tbl) * 2 * sizeof(mx_table_entry_t));
    } else {
        return true;
    }
}

mx_obj_t mx_run_set_raw(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_obj_t value, uint32_t *slot) {
    if (mx_obj_is_nil(key)) {
        return mx_error_raw(vm, "table index is nil");
    } else if (mx_obj_is_float(key) && mx_obj_get_float(key) != mx_obj_get_float(key)) {
        return mx_error_raw(vm, "table index is NaN");
    } else if (value.kind != MX_KIND_NIL && !mx_run_set_fits(tbl, key)) {
        return mx_error_raw(vm, "not enough memory");
    }
    if (key.kind == MX_KIND_INT && value.kind != MX_KIND_NIL) {
        uint64_t at = (uint64_t)key.val.i64 - 1;
        if (at < (uint64_t)tbl->array_len && mx_table_kind_at(tbl, at) != MX_KIND_NIL) {
            mx_gc_write_barrier_slot(vm, tbl, value);
            mx_table_put_inline(vm, tbl, at, value);
            return mx_obj_of_nil();
        } else if (at == (uint64_t)tbl->array_len && !tbl->has_int_hash) {
            if (slot != NULL) {
                *slot = MX_RUN_SLOT_APPENDED;
            }
            mx_table_array_push(vm, tbl, value);
            if (tbl->len == (uint32_t)at) {
                tbl->len = tbl->array_len;
            }
            return mx_obj_of_nil();
        } else if (at >= (uint64_t)tbl->array_len) {
            mx_table_entry_t *e = mx_table_find_int(tbl, key.val.i64);
            if (e != NULL && (e->val_kind != MX_KIND_NIL || at != (uint64_t)tbl->array_len)) {
                bool was_dead = e->val_kind == MX_KIND_NIL;
                mx_gc_write_barrier_slot(vm, tbl, value);
                mx_table_entry_set_val(e, value);
                if (was_dead && key.val.i64 == (int64_t)tbl->len + 1) {
                    mx_table_extend_len(tbl, tbl->len + 1);
                }
                return mx_obj_of_nil();
            }
        }
    } else if (key.kind == MX_KIND_STRING && value.kind != MX_KIND_NIL && tbl->entries != NULL) {
        size_t at = (size_t)*slot;
        if (at < mx_table_hash_cap(tbl)) {
            mx_table_entry_t *e = &tbl->entries[at];
            if (e->key_kind == MX_KIND_STRING && e->key.bits == key.val.bits && e->val_kind != MX_KIND_NIL) {
                mx_gc_write_barrier_slot(vm, tbl, value);
                mx_table_entry_set_val(e, value);
                return mx_obj_of_nil();
            }
        }
        int32_t fast = mx_run_set_str(vm, tbl, key, value);
        int32_t got;
        if (fast < 0) {
            got = mx_table_hash_set(vm, tbl, key, value);
        } else {
            got = fast;
        }
        if (got >= 0) {
            *slot = (uint32_t)got;
        }
        return mx_obj_of_nil();
    } else if (key.kind == MX_KIND_FLOAT && value.kind != MX_KIND_NIL && floor(mx_obj_get_float(key)) != mx_obj_get_float(key)) {
        mx_table_entry_t *e = mx_table_find_float(tbl, key.val.bits);
        if (e != NULL) {
            mx_gc_write_barrier_slot(vm, tbl, value);
            mx_table_entry_set_val(e, value);
            return mx_obj_of_nil();
        }
    }
    mx_table_set(vm, tbl, key, value);
    return mx_obj_of_nil();
}

const mx_resume_t *mx_run_void_rec(mx_t *vm, mx_version_t *rb, mx_code_void_t *desc, uint8_t *next_ip) {
    if (desc->rec == NULL) {
        mx_resume_t *rec = mx_arena_alloc(&rb->block->func->unit->code, sizeof(mx_resume_t));
        *rec = (mx_resume_t) {
            .rb = rb,
            .kinds = desc->kinds,
            .nkinds = desc->nkinds,
            .site = desc->site,
            .target = desc->site,
            .site_at = desc->site_at,
            .resume_at = desc->resume_at,
            .kind = MX_RESUME_VOID,
            .is_meta = true,
            .meta = MX_OP_SET,
            .next_ip = next_ip,
        };
        vm->stats.version_bytes += sizeof(mx_resume_t);
        vm->stats.recs[MX_RESUME_VOID] += 1;
        desc->rec = rec;
    }
    return desc->rec;
}

mx_run_eq_t mx_run_eq_raw(mx_t *vm, mx_obj_t a, mx_obj_t b) {
    if (a.kind != b.kind) {
        return (mx_run_eq_t) { .is_eq = mx_obj_is_number(a) && mx_obj_is_number(b) && mx_obj_num_eq(a, b), .is_known = true };
    } else if (a.kind < MX_KIND_FIRST_DATA || a.val.bits == b.val.bits) {
        return (mx_run_eq_t) { .is_eq = mx_table_key_eq(a, b), .is_known = true };
    }
    mx_obj_t handler = vm->kinds.ptr[a.kind].ops[MX_OP_EQ];
    bool is_std = mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_eq.fn;
    if (is_std && mx_obj_is_table(a) && mx_obj_is_table(b)) {
        mx_obj_table_t *ta = mx_obj_get_table(a);
        mx_obj_table_t *tb = mx_obj_get_table(b);
        bool has_eq = (ta->meta != NULL && !mx_obj_is_nil(mx_table_get_inline(ta->meta, vm->meta_eq.key)))
            || (tb->meta != NULL && tb->meta != ta->meta && !mx_obj_is_nil(mx_table_get_inline(tb->meta, vm->meta_eq.key)));
        if (!has_eq) {
            return (mx_run_eq_t) { .is_eq = false, .is_known = true };
        }
    }
    return (mx_run_eq_t) { .is_eq = false, .is_known = false };
}

mx_run_meta_call_t mx_run_meta_closure(mx_t *vm, mx_op_t op, const mx_obj_t *args) {
    mx_obj_t key;
    if (op == MX_OP_GET) {
        key = vm->meta_get.key;
    } else {
        key = vm->meta_set.key;
    }
    mx_obj_t cur = args[0];
    for (uint32_t steps = 0; steps < MX_RUN_MAX_CHAIN; steps++) {
        bool is_plain = steps != 0 && mx_obj_is_table(cur) && mx_obj_get_table(cur)->is_plain;
        if (op == MX_OP_GET && is_plain && !mx_obj_is_nil(mx_table_get(mx_obj_get_table(cur), args[1]))) {
            return (mx_run_meta_call_t) {};
        }
        mx_obj_t handler = mx_meta_handler_of(vm, cur, key);
        if (mx_obj_is_nil(handler)) {
            return (mx_run_meta_call_t) {};
        } else if (op == MX_OP_SET && is_plain && !mx_obj_is_nil(mx_table_get(mx_obj_get_table(cur), args[1]))) {
            return (mx_run_meta_call_t) {};
        } else if (mx_obj_is_closure(handler)) {
            return (mx_run_meta_call_t) { .fn = handler, .self = cur, .is_call = true };
        } else if (mx_meta_lua_type(vm, handler) == MX_LUA_TYPE_FUNCTION) {
            return (mx_run_meta_call_t) {};
        }
        cur = handler;
    }
    return (mx_run_meta_call_t) {};
}

mx_ffi_t *mx_run_std_arith(mx_op_t op) {
    switch (op) {
        case MX_OP_ADD: {
            return mx_meta_op_add;
        }
        case MX_OP_SUB: {
            return mx_meta_op_sub;
        }
        case MX_OP_MUL: {
            return mx_meta_op_mul;
        }
        case MX_OP_DIV: {
            return mx_meta_op_div;
        }
        case MX_OP_IDIV: {
            return mx_meta_op_idiv;
        }
        case MX_OP_MOD: {
            return mx_meta_op_mod;
        }
        case MX_OP_POW: {
            return mx_meta_op_pow;
        }
        case MX_OP_CONCAT: {
            return mx_meta_op_concat;
        }
        case MX_OP_UNM: {
            return mx_meta_op_unm;
        }
        case MX_OP_LEN: {
            return mx_meta_op_len;
        }
        case MX_OP_LT: {
            return mx_meta_op_lt;
        }
        case MX_OP_LE: {
            return mx_meta_op_le;
        }
        default: {
            return NULL;
        }
    }
}

bool mx_run_is_plain_operands(mx_t *vm, mx_op_t op, const mx_obj_t *args) {
    if (op == MX_OP_CONCAT) {
        return (mx_obj_is_string(args[0]) || mx_obj_is_number(args[0])) && (mx_obj_is_string(args[1]) || mx_obj_is_number(args[1]));
    } else if (op == MX_OP_UNM) {
        return mx_meta_coerce_num(vm, args[0]).is_num;
    } else if (op == MX_OP_LEN) {
        return mx_obj_is_string(args[0]);
    } else if (op == MX_OP_LT || op == MX_OP_LE) {
        return (mx_obj_is_number(args[0]) && mx_obj_is_number(args[1])) || (mx_obj_is_string(args[0]) && mx_obj_is_string(args[1]));
    } else {
        return mx_meta_coerce_num(vm, args[0]).is_num && mx_meta_coerce_num(vm, args[1]).is_num;
    }
}

mx_obj_t mx_run_op_key(mx_t *vm, mx_op_t op) {
    mx_lua_t *lua = mx_lua_of(vm);
    if (op == MX_OP_UNM) {
        return lua->meta_keys[MX_LUA_META_KEY_UNM];
    } else if (op == MX_OP_LEN) {
        return lua->meta_keys[MX_LUA_META_KEY_LEN];
    } else if (op == MX_OP_LT) {
        return lua->meta_keys[MX_LUA_META_KEY_LT];
    } else if (op == MX_OP_LE) {
        return lua->meta_keys[MX_LUA_META_KEY_LE];
    } else if (op == MX_OP_EQ) {
        return lua->meta_keys[MX_LUA_META_KEY_EQ];
    } else {
        return lua->meta_keys[MX_LUA_META_KEY_ARITH_BASE + op];
    }
}

mx_run_meta_call_t mx_run_arith_closure(mx_t *vm, mx_op_t op, const mx_obj_t *args) {
    if (mx_run_is_plain_operands(vm, op, args)) {
        return (mx_run_meta_call_t) {};
    }
    mx_obj_t key = mx_run_op_key(vm, op);
    mx_obj_t first = mx_meta_handler_of(vm, args[0], key);
    if (mx_obj_is_closure(first)) {
        return (mx_run_meta_call_t) { .fn = first, .self = args[0], .is_call = true };
    } else if (!mx_obj_is_nil(first) || op == MX_OP_UNM || op == MX_OP_LEN) {
        return (mx_run_meta_call_t) {};
    }
    mx_obj_t second = mx_meta_handler_of(vm, args[1], key);
    if (mx_obj_is_closure(second)) {
        return (mx_run_meta_call_t) { .fn = second, .self = args[0], .is_call = true };
    } else {
        return (mx_run_meta_call_t) {};
    }
}

mx_ffi_t *mx_run_std_meta(const mx_t *vm, mx_op_t op) {
    if (op == MX_OP_EQ) {
        return vm->meta_eq.fn;
    } else {
        return mx_run_std_arith(op);
    }
}

mx_run_meta_call_t mx_run_eq_closure(mx_t *vm, mx_obj_t a, mx_obj_t b) {
    if (!mx_obj_is_table(a) || !mx_obj_is_table(b)) {
        return (mx_run_meta_call_t) {};
    } else {
        mx_obj_t fn = mx_meta_handler_either(vm, a, b, vm->meta_eq.key);
        return (mx_run_meta_call_t) { .fn = fn, .self = a, .is_call = mx_obj_is_closure(fn) };
    }
}

mx_code_way_t *mx_run_meta_ways_at(mx_t *vm, const mx_version_t *rb, uint8_t *ip) {
    void *hop = mx_code_hop(ip);
    if (vm->jit.mem == NULL) {
        return NULL;
    } else if (hop == vm->hops[MX_HOP_META_OP]) {
        return mx_code_meta_ways((mx_code_meta_op_t *)(void *)ip);
    } else if (hop == vm->hops[MX_HOP_META_CMP]) {
        return mx_code_cmp_ways((mx_code_meta_cmp_t *)(void *)ip);
    } else if (hop == vm->hops[MX_HOP_LEN_TABLE]) {
        mx_code_rr_rec_t *op = (mx_code_rr_rec_t *)(void *)ip;
        if (op->ways == NULL) {
            op->ways = mx_arena_alloc(&rb->block->func->unit->code, sizeof(mx_code_way_t) * 2);
            memset(op->ways, 0, sizeof(mx_code_way_t) * 2);
        }
        return op->ways;
    } else {
        return NULL;
    }
}

void mx_run_meta_way_note(mx_t *vm, const mx_version_t *rb, mx_code_way_t *ways, mx_op_t op, mx_obj_t a, mx_obj_t fn, uint8_t *code) {
    mx_obj_table_t *mt = mx_obj_get_table(a)->meta;
    uintptr_t key = (uintptr_t)mx_obj_get_closure(fn)->block | (uintptr_t)vm->is_hooked;
    if (mt != NULL && (ways[0].meta != mt || ways[0].entries != mt->entries || ways[0].handler != fn.val.bits || ways[0].key != key)) {
        mx_table_slot_t got = mx_table_get_string_slot(mt, mx_run_op_key(vm, op));
        if (got.slot >= 0 && got.value.kind == MX_KIND_CLOSURE && got.value.val.bits == fn.val.bits) {
            ways[1] = ways[0];
            ways[0] = (mx_code_way_t) {
                .meta = mt,
                .entries = mt->entries,
                .code = code,
                .key = key,
                .handler = fn.val.bits,
                .slot = (uint32_t)got.slot,
            };
            mx_unit_note_ways(rb->block->func->unit, ways, code);
        }
    }
}

void mx_run_spill(mx_val_t *base, uint32_t frame, const mx_obj_t *extra, uint32_t n) {
    base[frame].bits = n;
    mx_obj_t *spill = (mx_obj_t *)(base + frame + 2);
    for (uint32_t i = 0; i < n; i++) {
        spill[i] = extra[i];
    }
}

mx_version_t *mx_run_push(mx_t *vm, mx_thread_t *th, uint32_t p, uintptr_t link, const mx_resume_t *rec, mx_obj_t fn, const mx_obj_t *args, uint32_t n) {
    mx_ir_block_t *block = mx_obj_get_closure(fn)->block;
    const mx_ir_func_t *func = block->func;
    uint32_t frame = mx_ir_func_frame(func);
    uint32_t need = p + 2 + frame + 2 + 2 * n + MX_RUN_SLACK;
    if (need > th->limit) {
        return NULL;
    }
    uintptr_t at = (uintptr_t)args;
    uintptr_t lo = (uintptr_t)th->slots;
    bool is_inside = th->slots != NULL && at >= lo && at < lo + sizeof(mx_val_t) * th->cap;
    mx_thread_reserve(vm, th, need);
    const mx_obj_t *src;
    if (is_inside) {
        src = (const mx_obj_t *)((uintptr_t)th->slots + (at - lo));
    } else {
        src = args;
    }
    mx_version_t *rb = mx_version_entry(vm, block, src, n);
    mx_val_t *base = th->slots + p + 2;
    base[-2].bits = link;
    base[-1].bits = (uintptr_t)rec;
    base[0] = fn.val;
    for (uint32_t i = 0; i < func->nparams; i++) {
        if (i < n) {
            base[i + 1] = src[i].val;
        } else {
            base[i + 1].bits = 0;
        }
    }
    if (func->is_vararg) {
        if (n > func->nparams) {
            mx_run_spill(base, frame, src + func->nparams, n - func->nparams);
        } else {
            mx_run_spill(base, frame, NULL, 0);
        }
    }
    return rb;
}

bool mx_run_site_is_prim(const mx_resume_t *rec) {
    if (rec == NULL || rec->site_at < rec->site->code_len) {
        return false;
    }
    mx_ir_term_t br = mx_ir_block_branch(rec->site);
    if (br.op != MX_IR_BRANCH_OPCODE_CALL) {
        return false;
    }
    return mx_ir_arg_read(br.args_enc).arg.type == MX_IR_ARG_TYPE_LIT;
}

uint8_t *mx_run_call_code(mx_t *vm, const mx_version_t *rb, mx_code_call_lua_t *op, mx_ir_block_t *block, uint64_t key, uint32_t total) {
    uint32_t n = op->n;
    mx_resume_cache_t *cache = &op->cache;
    bool is_rest_ok = block->func->nparams <= n + 4;
    uint64_t ckey;
    if (!op->is_spread) {
        ckey = key;
    } else if (block->func->is_vararg && is_rest_ok) {
        ckey = key | (MX_JIT_KEY_REST << 48);
    } else if (total == n + 1) {
        ckey = key | (((uint64_t)vm->rets.vals[0].kind + 1) << 48);
    } else if (is_rest_ok) {
        ckey = key | (MX_JIT_KEY_REST << 48);
    } else {
        ckey = 0;
    }
    uint8_t *found;
    if (cache->key == ckey && ckey != 0) {
        found = cache->code;
    } else if (ckey != 0) {
        found = mx_run_cache_find(cache, ckey);
    } else {
        found = NULL;
    }
    if (found != NULL && ((ckey >> 48) != MX_JIT_KEY_REST || mx_run_rest_fits(found, n, &vm->rets))) {
        return found;
    } else {
        mx_kind_t kinds[MX_IR_BRANCH_MAX_ARGS + 1];
        for (uint32_t i = 0; i < n; i++) {
            kinds[i] = (mx_kind_t)(op->args[i].tag >> 1);
        }
        for (uint32_t i = n; i < total && i < block->func->nparams; i++) {
            kinds[i] = vm->rets.vals[i - n].kind;
        }
        uint8_t *code = mx_version_args(vm, block, kinds, total)->code;
        if (ckey != 0) {
            mx_run_cache_put(vm, rb->block->func->unit, cache, ckey, code);
        }
        return code;
    }
}

bool mx_run_is_std_index(const mx_t *vm, mx_op_t op, mx_obj_t handler) {
    if (op == MX_OP_GET) {
        return mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_get.fn;
    } else if (op == MX_OP_SET) {
        return mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_set.fn;
    } else {
        return false;
    }
}

bool mx_run_is_next_site(const mx_code_call_t *op, mx_ffi_fast_t *fast) {
    return fast == mx_ffi_base_next_fast && op->n == 2 && !op->is_spread && op->rec->kind == MX_RESUME_VALUES && op->rec->want == 2 && !op->rec->has_cell_out;
}

bool mx_run_is_inext_site(const mx_code_call_t *op, mx_ffi_fast_t *fast) {
    return fast == mx_ffi_base_inext_fast && op->n == 2 && !op->is_spread;
}

bool mx_run_is_type_site(const mx_code_call_t *op, mx_ffi_fast_t *fast) {
    return fast == mx_ffi_base_type_fast && op->n == 1 && !op->is_spread && op->rec->kind == MX_RESUME_VALUES && op->rec->want == 1 && !op->rec->has_cell_out;
}

bool mx_run_is_yield_site(const mx_code_call_t *op, mx_ffi_t *ffi) {
    return ffi == mx_ffi_coro_yield && !op->is_spread;
}

bool mx_run_is_resume_site(const mx_code_call_t *op, mx_ffi_t *ffi) {
    return ffi == mx_ffi_coro_resume && !op->is_spread && op->n >= 1;
}

bool mx_run_is_resumable(const mx_thread_t *co) {
    if (co->status == MX_THREAD_SUSPENDED) {
        return co->frame != MX_THREAD_NONE && mx_link_tag(co->slots[co->frame].bits) == MX_LINK_C && mx_link_extra(co->slots[co->frame].bits) == 0;
    } else {
        return co->status == MX_THREAD_FRESH && mx_obj_is_closure(co->entry_fn);
    }
}

mx_obj_t mx_run_msgh(mx_t *vm, mx_obj_t handler, mx_obj_t err) {
    mx_obj_t payload = mx_error_payload(err);
    mx_thread_t *th = vm->thread;
    uint32_t limit = th->limit;
    th->limit = MX_THREAD_MAX_WORDS - MX_RUN_ERROR_ROOM / 2;
    mx_thread_rebound(th);
    mx_vm_hold(vm, err);
    mx_obj_t got = mx_call(vm, handler, 1, &payload);
    mx_vm_release(vm);
    th->limit = limit;
    mx_thread_rebound(th);
    mx_obj_t result;
    if (mx_obj_is_error(got)) {
        result = mx_error_value(vm, mx_obj_new_string(vm, "error in error handling"));
        mx_obj_get_error(result)->is_in_handler = true;
    } else {
        result = mx_error_value(vm, got);
    }
    mx_obj_get_error(result)->is_handled = true;
    return result;
}

mx_obj_t mx_run_wrap_error(mx_t *vm, const mx_resume_t *rec, mx_obj_t err) {
    mx_obj_t payload = mx_error_payload(err);
    if (!mx_obj_is_string(payload) || rec == NULL) {
        return err;
    }
    mx_str_t *msg = mx_str_new_gc(vm);
    mx_location_range_t range = mx_resume_range(rec);
    mx_error_where(msg, &range);
    mx_str_t *src = mx_obj_get_string(payload);
    mx_str_append(msg, src->buf, src->len);
    return mx_error_value(vm, mx_obj_of_string(msg));
}

bool mx_run_collect(mx_t *vm) {
    mx_vm_rets_push(vm);
    bool ran = mx_gc_tick(vm);
    mx_vm_rets_pop(vm);
    return ran;
}

#if MX_GC_STAT
#define MX_STAT(field) (vm->stats.field += 1)
#else
#define MX_STAT(field) ((void)0)
#endif

#define MX_DISPATCH() goto *mx_code_hop(ip)

#define MX_NEXT() \
    do { \
        if (vm->interrupt) { \
            goto safepoint; \
        } \
        MX_DISPATCH(); \
    } while (0)

#define MX_ENTER(code) \
    do { \
        ip = (code); \
        rb = mx_code_version(ip); \
        MX_NEXT(); \
    } while (0)

#define MX_JUMP(code) \
    do { \
        ip = (code); \
        rb = mx_code_version(ip); \
        MX_DISPATCH(); \
    } while (0)

#define MX_BRANCH(cond) \
    do { \
        mx_code_br_t *br_op = (mx_code_br_t *)(void *)ip; \
        if (cond) { \
            edge = &br_op->edges[0]; \
        } else { \
            edge = &br_op->edges[1]; \
        } \
        if (__builtin_expect(edge->code != NULL, 1)) { \
            MX_ENTER(edge->code); \
        } \
        goto branch; \
    } while (0)

#define MX_DELIVER1(recp, value, hot) \
    do { \
        const mx_resume_t *d1_rec = (recp); \
        mx_obj_t d1_v = (value); \
        mx_code_hot_t *d1_hot = (hot); \
        if (!d1_rec->has_cell_out) { \
            base[d1_rec->out] = d1_v.val; \
            uint64_t d1_key = mx_run_key1(vm, d1_v.kind, false); \
            if (d1_rec->cache.key == d1_key) { \
                MX_STAT(deliver_fast); \
                if (d1_hot != NULL && d1_hot->kind == MX_KIND_MIXED) { \
                    d1_hot->kind = d1_v.kind; \
                    d1_hot->code = d1_rec->cache.code; \
                } \
                MX_JUMP(d1_rec->cache.code); \
            } \
            uint8_t *d1_code = mx_run_cache_take(&d1_rec->cache, d1_key); \
            if (d1_code != NULL) { \
                MX_STAT(deliver_fast); \
                MX_JUMP(d1_code); \
            } \
        } \
        small[0] = d1_v; \
        drec = d1_rec; \
        rvals = small; \
        rn = 1; \
        dresumed = false; \
        goto deliver; \
    } while (0)

#define MX_DELIVER_RESUMED(recp, vals, n) \
    do { \
        const mx_resume_t *dr_rec = (recp); \
        const mx_obj_t *dr_vals = (vals); \
        uint32_t dr_n = (n); \
        if (dr_rec->kind == MX_RESUME_VALUES && dr_rec->want <= 3 && !dr_rec->has_cell_out) { \
            uint64_t dr_head = ((uint64_t)(dr_rec->want + 1) << 48) | mx_run_key_flags(vm, true); \
            uint64_t dr_key; \
            if (dr_rec->want == 1 && dr_n != 0) { \
                base[dr_rec->out] = dr_vals[0].val; \
                dr_key = dr_head | dr_vals[0].kind; \
            } else if (dr_rec->want == 2 && dr_n >= 2) { \
                base[dr_rec->out] = dr_vals[0].val; \
                base[dr_rec->out + 1] = dr_vals[1].val; \
                dr_key = dr_head | dr_vals[0].kind | ((uint64_t)dr_vals[1].kind << 16); \
            } else { \
                uint64_t dr_kinds = 0; \
                for (uint32_t dr_i = 0; dr_i < dr_rec->want; dr_i++) { \
                    mx_obj_t dr_v; \
                    if (dr_i < dr_n) { \
                        dr_v = dr_vals[dr_i]; \
                    } else { \
                        dr_v = mx_obj_of_nil(); \
                    } \
                    base[dr_rec->out + dr_i] = dr_v.val; \
                    dr_kinds |= (uint64_t)dr_v.kind << (16 * dr_i); \
                } \
                dr_key = dr_head | dr_kinds; \
            } \
            if (dr_rec->cache.key == dr_key) { \
                MX_STAT(deliver_resumed_fast); \
                MX_JUMP(dr_rec->cache.code); \
            } \
            uint8_t *dr_code = mx_run_cache_take(&dr_rec->cache, dr_key); \
            if (dr_code != NULL) { \
                MX_STAT(deliver_resumed_fast); \
                MX_JUMP(dr_code); \
            } \
        } \
        drec = dr_rec; \
        rvals = dr_vals; \
        rn = dr_n; \
        dresumed = true; \
        goto deliver; \
    } while (0)

mx_run_result_t mx_run_body(mx_t *vm, const mx_run_entry_t *entry) {
    static void *const labels[MX_HOP_COUNT] = {
        [MX_HOP_MOVE_R] = &&L_MOVE_R,
        [MX_HOP_MOVE_I] = &&L_MOVE_I,
        [MX_HOP_SET_KIND] = &&L_SET_KIND,
        [MX_HOP_ADD_I64_RR] = &&L_ADD_I64_RR,
        [MX_HOP_ADD_I64_RI] = &&L_ADD_I64_RI,
        [MX_HOP_ADD_I64_IR] = &&L_ADD_I64_IR,
        [MX_HOP_SUB_I64_RR] = &&L_SUB_I64_RR,
        [MX_HOP_SUB_I64_RI] = &&L_SUB_I64_RI,
        [MX_HOP_SUB_I64_IR] = &&L_SUB_I64_IR,
        [MX_HOP_MUL_I64_RR] = &&L_MUL_I64_RR,
        [MX_HOP_MUL_I64_RI] = &&L_MUL_I64_RI,
        [MX_HOP_MUL_I64_IR] = &&L_MUL_I64_IR,
        [MX_HOP_IDIV_I64_RR] = &&L_IDIV_I64_RR,
        [MX_HOP_IDIV_I64_RI] = &&L_IDIV_I64_RI,
        [MX_HOP_IDIV_I64_IR] = &&L_IDIV_I64_IR,
        [MX_HOP_MOD_I64_RR] = &&L_MOD_I64_RR,
        [MX_HOP_MOD_I64_RI] = &&L_MOD_I64_RI,
        [MX_HOP_MOD_I64_IR] = &&L_MOD_I64_IR,
        [MX_HOP_BAND_I64_RR] = &&L_BAND_I64_RR,
        [MX_HOP_BAND_I64_RI] = &&L_BAND_I64_RI,
        [MX_HOP_BAND_I64_IR] = &&L_BAND_I64_IR,
        [MX_HOP_BOR_I64_RR] = &&L_BOR_I64_RR,
        [MX_HOP_BOR_I64_RI] = &&L_BOR_I64_RI,
        [MX_HOP_BOR_I64_IR] = &&L_BOR_I64_IR,
        [MX_HOP_BXOR_I64_RR] = &&L_BXOR_I64_RR,
        [MX_HOP_BXOR_I64_RI] = &&L_BXOR_I64_RI,
        [MX_HOP_BXOR_I64_IR] = &&L_BXOR_I64_IR,
        [MX_HOP_SHL_I64_RR] = &&L_SHL_I64_RR,
        [MX_HOP_SHL_I64_RI] = &&L_SHL_I64_RI,
        [MX_HOP_SHL_I64_IR] = &&L_SHL_I64_IR,
        [MX_HOP_SHR_I64_RR] = &&L_SHR_I64_RR,
        [MX_HOP_SHR_I64_RI] = &&L_SHR_I64_RI,
        [MX_HOP_SHR_I64_IR] = &&L_SHR_I64_IR,
        [MX_HOP_ADD_F64_RR] = &&L_ADD_F64_RR,
        [MX_HOP_ADD_F64_RI] = &&L_ADD_F64_RI,
        [MX_HOP_ADD_F64_IR] = &&L_ADD_F64_IR,
        [MX_HOP_SUB_F64_RR] = &&L_SUB_F64_RR,
        [MX_HOP_SUB_F64_RI] = &&L_SUB_F64_RI,
        [MX_HOP_SUB_F64_IR] = &&L_SUB_F64_IR,
        [MX_HOP_MUL_F64_RR] = &&L_MUL_F64_RR,
        [MX_HOP_MUL_F64_RI] = &&L_MUL_F64_RI,
        [MX_HOP_MUL_F64_IR] = &&L_MUL_F64_IR,
        [MX_HOP_DIV_F64_RR] = &&L_DIV_F64_RR,
        [MX_HOP_DIV_F64_RI] = &&L_DIV_F64_RI,
        [MX_HOP_DIV_F64_IR] = &&L_DIV_F64_IR,
        [MX_HOP_IDIV_F64_RR] = &&L_IDIV_F64_RR,
        [MX_HOP_IDIV_F64_RI] = &&L_IDIV_F64_RI,
        [MX_HOP_IDIV_F64_IR] = &&L_IDIV_F64_IR,
        [MX_HOP_MOD_F64_RR] = &&L_MOD_F64_RR,
        [MX_HOP_MOD_F64_RI] = &&L_MOD_F64_RI,
        [MX_HOP_MOD_F64_IR] = &&L_MOD_F64_IR,
        [MX_HOP_POW_F64_RR] = &&L_POW_F64_RR,
        [MX_HOP_POW_F64_RI] = &&L_POW_F64_RI,
        [MX_HOP_POW_F64_IR] = &&L_POW_F64_IR,
        [MX_HOP_TO_F64] = &&L_TO_F64,
        [MX_HOP_TO_F64_ADD_F64_RR] = &&L_TO_F64_ADD_F64_RR,
        [MX_HOP_TO_F64_ADD_F64_RI] = &&L_TO_F64_ADD_F64_RI,
        [MX_HOP_TO_F64_ADD_F64_IR] = &&L_TO_F64_ADD_F64_IR,
        [MX_HOP_TO_F64_SUB_F64_RR] = &&L_TO_F64_SUB_F64_RR,
        [MX_HOP_TO_F64_SUB_F64_RI] = &&L_TO_F64_SUB_F64_RI,
        [MX_HOP_TO_F64_SUB_F64_IR] = &&L_TO_F64_SUB_F64_IR,
        [MX_HOP_TO_F64_MUL_F64_RR] = &&L_TO_F64_MUL_F64_RR,
        [MX_HOP_TO_F64_MUL_F64_RI] = &&L_TO_F64_MUL_F64_RI,
        [MX_HOP_TO_F64_MUL_F64_IR] = &&L_TO_F64_MUL_F64_IR,
        [MX_HOP_TO_F64_DIV_F64_RR] = &&L_TO_F64_DIV_F64_RR,
        [MX_HOP_TO_F64_DIV_F64_RI] = &&L_TO_F64_DIV_F64_RI,
        [MX_HOP_TO_F64_DIV_F64_IR] = &&L_TO_F64_DIV_F64_IR,
        [MX_HOP_DIV_INT_INT] = &&L_DIV_INT_INT,
        [MX_HOP_POW_INT_INT] = &&L_POW_INT_INT,
        [MX_HOP_NEG_I64] = &&L_NEG_I64,
        [MX_HOP_NEG_F64] = &&L_NEG_F64,
        [MX_HOP_BNOT_I64] = &&L_BNOT_I64,
        [MX_HOP_LEN_STR] = &&L_LEN_STR,
        [MX_HOP_LEN_TABLE] = &&L_LEN_TABLE,
        [MX_HOP_TOSTR_I64] = &&L_TOSTR_I64,
        [MX_HOP_TOSTR_F64] = &&L_TOSTR_F64,
        [MX_HOP_CONCAT] = &&L_CONCAT,
        [MX_HOP_CONCAT_SI] = &&L_CONCAT_SI,
        [MX_HOP_CONCAT_IS] = &&L_CONCAT_IS,
        [MX_HOP_TABLE_NEW] = &&L_TABLE_NEW,
        [MX_HOP_TABLE_SET] = &&L_TABLE_SET,
        [MX_HOP_TABLE_SET_SK] = &&L_TABLE_SET_SK,
        [MX_HOP_TABLE_SET_IR] = &&L_TABLE_SET_IR,
        [MX_HOP_TABLE_SET_IK] = &&L_TABLE_SET_IK,
        [MX_HOP_TABLE_INIT] = &&L_TABLE_INIT,
        [MX_HOP_TABLE_INIT_IK] = &&L_TABLE_INIT_IK,
        [MX_HOP_TABLE_INIT_SK] = &&L_TABLE_INIT_SK,
        [MX_HOP_CLOSURE] = &&L_CLOSURE,
        [MX_HOP_VARARGS] = &&L_VARARGS,
        [MX_HOP_UNPACK] = &&L_UNPACK,
        [MX_HOP_UPVAL_SET] = &&L_UPVAL_SET,
        [MX_HOP_UPVAL_GUARD] = &&L_UPVAL_GUARD,
        [MX_HOP_CLOSE] = &&L_CLOSE,
        [MX_HOP_HOOK] = &&L_HOOK,
        [MX_HOP_GOTO] = &&L_GOTO,
        [MX_HOP_GOTO_HOT] = &&L_GOTO_HOT,
        [MX_HOP_BR_BOOL] = &&L_BR_BOOL,
        [MX_HOP_BR_LT_I64_RR] = &&L_BR_LT_I64_RR,
        [MX_HOP_BR_LT_I64_RI] = &&L_BR_LT_I64_RI,
        [MX_HOP_BR_LT_I64_IR] = &&L_BR_LT_I64_IR,
        [MX_HOP_BR_LE_I64_RR] = &&L_BR_LE_I64_RR,
        [MX_HOP_BR_LE_I64_RI] = &&L_BR_LE_I64_RI,
        [MX_HOP_BR_LE_I64_IR] = &&L_BR_LE_I64_IR,
        [MX_HOP_BR_EQ_I64_RR] = &&L_BR_EQ_I64_RR,
        [MX_HOP_BR_EQ_I64_RI] = &&L_BR_EQ_I64_RI,
        [MX_HOP_BR_EQ_I64_IR] = &&L_BR_EQ_I64_IR,
        [MX_HOP_BR_LT_F64_RR] = &&L_BR_LT_F64_RR,
        [MX_HOP_BR_LT_F64_RI] = &&L_BR_LT_F64_RI,
        [MX_HOP_BR_LT_F64_IR] = &&L_BR_LT_F64_IR,
        [MX_HOP_BR_LE_F64_RR] = &&L_BR_LE_F64_RR,
        [MX_HOP_BR_LE_F64_RI] = &&L_BR_LE_F64_RI,
        [MX_HOP_BR_LE_F64_IR] = &&L_BR_LE_F64_IR,
        [MX_HOP_BR_EQ_F64_RR] = &&L_BR_EQ_F64_RR,
        [MX_HOP_BR_EQ_F64_RI] = &&L_BR_EQ_F64_RI,
        [MX_HOP_BR_EQ_F64_IR] = &&L_BR_EQ_F64_IR,
        [MX_HOP_BR_LT_INT_F64] = &&L_BR_LT_INT_F64,
        [MX_HOP_BR_LE_INT_F64] = &&L_BR_LE_INT_F64,
        [MX_HOP_BR_EQ_INT_F64] = &&L_BR_EQ_INT_F64,
        [MX_HOP_BR_LT_F64_INT] = &&L_BR_LT_F64_INT,
        [MX_HOP_BR_LE_F64_INT] = &&L_BR_LE_F64_INT,
        [MX_HOP_BR_LT_STR] = &&L_BR_LT_STR,
        [MX_HOP_BR_LE_STR] = &&L_BR_LE_STR,
        [MX_HOP_BR_EQ_STR] = &&L_BR_EQ_STR,
        [MX_HOP_BR_EQ_RAW] = &&L_BR_EQ_RAW,
        [MX_HOP_ADD_I64_RI_BR_LT_RR] = &&L_ADD_I64_RI_BR_LT_RR,
        [MX_HOP_ADD_I64_RI_BR_LT_RI] = &&L_ADD_I64_RI_BR_LT_RI,
        [MX_HOP_ADD_I64_RI_BR_LE_RR] = &&L_ADD_I64_RI_BR_LE_RR,
        [MX_HOP_ADD_I64_RI_BR_LE_RI] = &&L_ADD_I64_RI_BR_LE_RI,
        [MX_HOP_ADD_I64_RI_BR_EQ_RR] = &&L_ADD_I64_RI_BR_EQ_RR,
        [MX_HOP_ADD_I64_RI_BR_EQ_RI] = &&L_ADD_I64_RI_BR_EQ_RI,
        [MX_HOP_ADD_I64_RI_GOTO] = &&L_ADD_I64_RI_GOTO,
        [MX_HOP_TABLE_GET] = &&L_TABLE_GET,
        [MX_HOP_TABLE_GET_SK] = &&L_TABLE_GET_SK,
        [MX_HOP_TABLE_GET_IR] = &&L_TABLE_GET_IR,
        [MX_HOP_TABLE_GET_IK] = &&L_TABLE_GET_IK,
        [MX_HOP_METHOD_GET_SK] = &&L_METHOD_GET_SK,
        [MX_HOP_UPVAL_GET] = &&L_UPVAL_GET,
        [MX_HOP_CELL] = &&L_CELL,
        [MX_HOP_META_OP] = &&L_META_OP,
        [MX_HOP_META_CMP] = &&L_META_CMP,
        [MX_HOP_CALL_LUA] = &&L_CALL_LUA,
        [MX_HOP_CALL] = &&L_CALL,
        [MX_HOP_CALL_FAST] = &&L_CALL_FAST,
        [MX_HOP_CALL_NEXT] = &&L_CALL_NEXT,
        [MX_HOP_CALL_INEXT] = &&L_CALL_INEXT,
        [MX_HOP_CALL_YIELD] = &&L_CALL_YIELD,
        [MX_HOP_CALL_RESUME] = &&L_CALL_RESUME,
        [MX_HOP_CALL_TYPE] = &&L_CALL_TYPE,
        [MX_HOP_CALL_META] = &&L_CALL_META,
        [MX_HOP_TAILCALL_LUA] = &&L_TAILCALL_LUA,
        [MX_HOP_RETURN0] = &&L_RETURN0,
        [MX_HOP_RETURN1] = &&L_RETURN1,
        [MX_HOP_RETURN] = &&L_RETURN,
        [MX_HOP_ENTRY] = &&L_ENTRY,
    };
    if (entry->start == MX_RUN_START_INIT) {
        vm->hops = labels;
        return (mx_run_result_t) { .error = mx_obj_of_nil(), .status = MX_RUN_OK };
    }
    vm->run_token += 1;
    vm->token_cur = vm->run_token;
    mx_val_t *base;
    mx_version_t *rb;
    uint8_t *ip;
    mx_code_edge_t *edge;
    mx_obj_t small[MX_RUN_SMALL];
    mx_kind_t kinds[MX_IR_BRANCH_MAX_ARGS + 1];
    const mx_resume_t *drec;
    bool dresumed;
    const mx_obj_t *rvals;
    uint32_t rn;
    mx_obj_t ferr;
    const mx_resume_t *frec;
    uint32_t cw;
    uint32_t cn;
    const mx_resume_t *crec;
    mx_obj_t cobj;
    mx_link_tag_t ctag;
    mx_op_t mop;
    mx_obj_t st;
    mx_obj_t sk;
    mx_obj_t sv;
    mx_code_void_t *sdesc;
    mx_thread_t *sw_to;
    const mx_obj_t *sw_vals;
    uint32_t sw_n;
    uint8_t kstatus;
    int64_t gk;
    uint32_t gt;
    uint32_t gout;
    const mx_resume_t *grec;
    mx_code_hot_t *ghot;
    mx_run_result_t result;
    if (entry->start == MX_RUN_START_CALL) {
        rb = entry->rb;
        base = vm->thread->slots + entry->base;
        ip = rb->code;
        goto next;
    }
    sw_to = entry->thread;
    sw_to->resumer = vm->thread;
    sw_to->is_c_resumed = true;
    sw_to->token = vm->token_cur;
    vm->thread->status = MX_THREAD_NORMAL;
    sw_vals = entry->args;
    sw_n = entry->nargs;
    goto switch_to;

L_MOVE_R: {
    const mx_code_rr_t *op = (const void *)ip;
    base[op->out] = base[op->a];
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOVE_I: {
    const mx_code_move_i_t *op = (const void *)ip;
    base[op->out].bits = op->bits;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SET_KIND: {
    const mx_code_set_kind_t *op = (const void *)ip;
    base[op->slot].bits = op->kind;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_ADD_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_add(base[op->a].i64, base[op->b].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_ADD_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_add(base[op->a].i64, (int64_t)op->imm);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_ADD_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_add((int64_t)op->imm, base[op->a].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SUB_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_sub(base[op->a].i64, base[op->b].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SUB_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_sub(base[op->a].i64, (int64_t)op->imm);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SUB_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_sub((int64_t)op->imm, base[op->a].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MUL_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_mul(base[op->a].i64, base[op->b].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MUL_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_mul(base[op->a].i64, (int64_t)op->imm);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MUL_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_mul((int64_t)op->imm, base[op->a].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_IDIV_I64_RR: {
    const mx_code_rrr_rec_t *op = (const void *)ip;
    int64_t d = base[op->b].i64;
    if (d == 0) {
        ferr = mx_error_raw(vm, "attempt to divide by zero");
        frec = op->rec;
        goto fail;
    }
    base[op->out].i64 = mx_num_idiv(base[op->a].i64, d);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_IDIV_I64_RI: {
    const mx_code_rri_rec_t *op = (const void *)ip;
    int64_t d = (int64_t)op->imm;
    if (d == 0) {
        ferr = mx_error_raw(vm, "attempt to divide by zero");
        frec = op->rec;
        goto fail;
    }
    base[op->out].i64 = mx_num_idiv(base[op->a].i64, d);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_IDIV_I64_IR: {
    const mx_code_rri_rec_t *op = (const void *)ip;
    int64_t d = base[op->a].i64;
    if (d == 0) {
        ferr = mx_error_raw(vm, "attempt to divide by zero");
        frec = op->rec;
        goto fail;
    }
    base[op->out].i64 = mx_num_idiv((int64_t)op->imm, d);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOD_I64_RR: {
    const mx_code_rrr_rec_t *op = (const void *)ip;
    int64_t d = base[op->b].i64;
    if (d == 0) {
        ferr = mx_error_raw(vm, "attempt to perform 'n%%0'");
        frec = op->rec;
        goto fail;
    }
    base[op->out].i64 = mx_num_imod(base[op->a].i64, d);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOD_I64_RI: {
    const mx_code_rri_rec_t *op = (const void *)ip;
    int64_t d = (int64_t)op->imm;
    if (d == 0) {
        ferr = mx_error_raw(vm, "attempt to perform 'n%%0'");
        frec = op->rec;
        goto fail;
    }
    base[op->out].i64 = mx_num_imod(base[op->a].i64, d);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOD_I64_IR: {
    const mx_code_rri_rec_t *op = (const void *)ip;
    int64_t d = base[op->a].i64;
    if (d == 0) {
        ferr = mx_error_raw(vm, "attempt to perform 'n%%0'");
        frec = op->rec;
        goto fail;
    }
    base[op->out].i64 = mx_num_imod((int64_t)op->imm, d);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BAND_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = base[op->a].i64 & base[op->b].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BAND_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = base[op->a].i64 & (int64_t)op->imm;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BAND_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = (int64_t)op->imm & base[op->a].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BOR_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = base[op->a].i64 | base[op->b].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BOR_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = base[op->a].i64 | (int64_t)op->imm;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BOR_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = (int64_t)op->imm | base[op->a].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BXOR_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = base[op->a].i64 ^ base[op->b].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BXOR_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = base[op->a].i64 ^ (int64_t)op->imm;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BXOR_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = (int64_t)op->imm ^ base[op->a].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SHL_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_shl(base[op->a].i64, base[op->b].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SHL_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_shl(base[op->a].i64, (int64_t)op->imm);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SHL_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_shl((int64_t)op->imm, base[op->a].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SHR_I64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_shr(base[op->a].i64, base[op->b].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SHR_I64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_shr(base[op->a].i64, (int64_t)op->imm);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SHR_I64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_shr((int64_t)op->imm, base[op->a].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_ADD_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 + base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_ADD_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 + imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_ADD_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 + base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SUB_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 - base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SUB_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 - imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_SUB_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 - base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MUL_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 * base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MUL_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 * imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MUL_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 * base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_DIV_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 / base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_DIV_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 / imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_DIV_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 / base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_IDIV_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = floor(base[op->a].f64 / base[op->b].f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_IDIV_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = floor(base[op->a].f64 / imm.f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_IDIV_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = floor(imm.f64 / base[op->a].f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOD_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = mx_num_fmod(base[op->a].f64, base[op->b].f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOD_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = mx_num_fmod(base[op->a].f64, imm.f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_MOD_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = mx_num_fmod(imm.f64, base[op->a].f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_POW_F64_RR: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = pow(base[op->a].f64, base[op->b].f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_POW_F64_RI: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = pow(base[op->a].f64, imm.f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_POW_F64_IR: {
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = pow(imm.f64, base[op->a].f64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64: {
    const mx_code_rr_t *op = (const void *)ip;
    base[op->out].f64 = (double)base[op->a].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_ADD_F64_RR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 + base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_ADD_F64_RI: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 + imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_ADD_F64_IR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 + base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_SUB_F64_RR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 - base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_SUB_F64_RI: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 - imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_SUB_F64_IR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 - base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_MUL_F64_RR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 * base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_MUL_F64_RI: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 * imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_MUL_F64_IR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 * base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_DIV_F64_RR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = base[op->a].f64 / base[op->b].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_DIV_F64_RI: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = base[op->a].f64 / imm.f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_TO_F64_DIV_F64_IR: {
    const mx_code_rr_t *cv = (const void *)ip;
    base[cv->out].f64 = (double)base[cv->a].i64;
    ip += sizeof(*cv);
    const mx_code_rri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    base[op->out].f64 = imm.f64 / base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_DIV_INT_INT: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = (double)base[op->a].i64 / (double)base[op->b].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_POW_INT_INT: {
    const mx_code_rrr_t *op = (const void *)ip;
    base[op->out].f64 = pow((double)base[op->a].i64, (double)base[op->b].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_NEG_I64: {
    const mx_code_rr_t *op = (const void *)ip;
    base[op->out].i64 = mx_num_neg(base[op->a].i64);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_NEG_F64: {
    const mx_code_rr_t *op = (const void *)ip;
    base[op->out].f64 = -base[op->a].f64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_BNOT_I64: {
    const mx_code_rr_t *op = (const void *)ip;
    base[op->out].i64 = ~base[op->a].i64;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_LEN_STR: {
    const mx_code_rr_t *op = (const void *)ip;
    base[op->out].i64 = (int64_t)((mx_str_t *)mx_ref_obj(base[op->a].ref))->len;
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_LEN_TABLE: {
    const mx_code_rr_rec_t *op = (const void *)ip;
    mx_obj_table_t *tbl = mx_ref_obj(base[op->a].ref);
    if (tbl->is_plain && tbl->meta == NULL) {
        if (op->ways != NULL) {
            op->ways[0] = (mx_code_way_t) {};
        }
        base[op->out].i64 = (int64_t)tbl->len;
        ip += sizeof(*op);
        MX_DISPATCH();
    }
    crec = op->rec;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    *(mx_obj_t *)(base + rb->frame + 4) = mx_obj_of_table(tbl);
    cn = 1;
    mop = MX_OP_LEN;
    goto meta;
}
L_TOSTR_I64: {
    mx_run_op_tostr_i64(vm, base, (const void *)ip);
    ip += sizeof(mx_code_rr_t);
    MX_DISPATCH();
}
L_TOSTR_F64: {
    mx_run_op_tostr_f64(vm, base, (const void *)ip);
    ip += sizeof(mx_code_rr_t);
    MX_DISPATCH();
}
L_CONCAT: {
    mx_run_op_concat(vm, base, (const void *)ip);
    ip += sizeof(mx_code_rrr_t);
    MX_DISPATCH();
}
L_CONCAT_SI: {
    mx_run_op_concat_si(vm, base, (const void *)ip);
    ip += sizeof(mx_code_rrr_t);
    MX_DISPATCH();
}
L_CONCAT_IS: {
    mx_run_op_concat_is(vm, base, (const void *)ip);
    ip += sizeof(mx_code_rrr_t);
    MX_DISPATCH();
}
L_TABLE_NEW: {
    mx_run_op_table_new(vm, base, (const void *)ip);
    ip += sizeof(mx_code_table_new_t);
    MX_DISPATCH();
}
L_TABLE_SET: {
    mx_code_table_set_t *op = (void *)ip;
    mx_obj_t t = mx_run_arg(&op->t, base);
    mx_obj_t k = mx_run_arg(&op->k, base);
    mx_obj_t v = mx_run_arg(&op->v, base);
    ip += sizeof(*op);
    if (t.kind == vm->kinds.table) {
        mx_obj_table_t *tbl = mx_obj_get_table(t);
        if (tbl->meta == NULL && k.kind == MX_KIND_INT && v.kind != MX_KIND_NIL) {
            uint64_t at = (uint64_t)k.val.i64 - 1;
            if (at < (uint64_t)tbl->array_len && mx_table_kind_at(tbl, at) != MX_KIND_NIL) {
                mx_gc_write_barrier_slot(vm, tbl, v);
                mx_table_put_inline(vm, tbl, at, v);
                MX_DISPATCH();
            } else if (at == (uint64_t)tbl->array_len && at < (uint64_t)tbl->array_cap && !tbl->has_int_hash) {
                mx_gc_write_barrier_slot(vm, tbl, v);
                mx_table_array_append(vm, tbl, v);
                if (tbl->len == (uint32_t)at) {
                    tbl->len = tbl->array_len;
                }
                MX_DISPATCH();
            }
        }
    }
    st = t;
    sk = k;
    sv = v;
    sdesc = &op->desc;
    goto set;
}
L_TABLE_SET_IK: {
    mx_code_table_set_ik_t *op = (void *)ip;
    st = mx_obj_of_table(mx_ref_obj(base[op->t].ref));
    gk = op->k;
    sv = mx_run_arg(&op->v, base);
    sdesc = &op->desc;
    ip += sizeof(*op);
    goto table_set_int;
}
L_TABLE_SET_IR: {
    mx_code_table_set_ir_t *op = (void *)ip;
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t v = mx_run_arg(&op->v, base);
    uint64_t at = (uint64_t)base[op->k].i64 - 1;
    if (__builtin_expect(tbl->meta == NULL && at < (uint64_t)tbl->array_len && tbl->akind == v.kind && mx_kind_is_number(v.kind), 1)) {
        mx_table_vals(tbl)[at] = v.val;
        ip += sizeof(*op);
        MX_DISPATCH();
    }
    st = mx_obj_of_table(tbl);
    gk = base[op->k].i64;
    sv = v;
    sdesc = &op->desc;
    ip += sizeof(*op);
}
table_set_int: {
    mx_obj_table_t *tbl = mx_obj_get_table(st);
    if (tbl->meta == NULL && sv.kind != MX_KIND_NIL) {
        uint64_t at = (uint64_t)gk - 1;
        if (at < (uint64_t)tbl->array_len && tbl->akind == sv.kind && mx_kind_is_number(sv.kind)) {
            mx_table_vals(tbl)[at] = sv.val;
            MX_DISPATCH();
        } else if (at < (uint64_t)tbl->array_len && mx_table_kind_at(tbl, at) != MX_KIND_NIL) {
            mx_gc_write_barrier_slot(vm, tbl, sv);
            mx_table_put_inline(vm, tbl, at, sv);
            MX_DISPATCH();
        } else if (at == (uint64_t)tbl->array_len && at < (uint64_t)tbl->array_cap && !tbl->has_int_hash) {
            mx_gc_write_barrier_slot(vm, tbl, sv);
            mx_table_array_append(vm, tbl, sv);
            if (tbl->len == (uint32_t)at) {
                tbl->len = tbl->array_len;
            }
            MX_DISPATCH();
        }
    }
    sk = mx_obj_of_int(gk);
    goto set;
}
L_TABLE_SET_SK: {
    mx_code_table_set_sk_t *op = (void *)ip;
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t v = mx_run_arg(&op->v, base);
    size_t at = op->desc.slot;
    ip += sizeof(*op);
    if (tbl->is_plain && v.kind != MX_KIND_NIL && tbl->entries != NULL && at < mx_table_hash_cap(tbl)) {
        mx_table_entry_t *e = &tbl->entries[at];
        if (e->key_kind == MX_KIND_STRING && e->key.bits == op->key && e->val_kind != MX_KIND_NIL) {
            mx_gc_write_barrier_slot(vm, tbl, v);
            mx_table_entry_set_val(e, v);
            MX_DISPATCH();
        }
        size_t cap = mx_table_hash_cap(tbl);
        uint32_t hash = ((mx_str_t *)(uintptr_t)op->key)->hash;
        bool is_room = (tbl->used + 1) * MX_TABLE_LOAD_DEN <= cap * MX_TABLE_LOAD_NUM || cap <= MX_TABLE_HASH_MIN_CAP;
        if (e->key_kind == MX_KIND_NIL && tbl->meta == NULL && hash != 0 && (hash & (cap - 1)) == at && is_room) {
            mx_gc_write_barrier(vm, tbl, v);
            tbl->used += 1;
            mx_table_entry_set_key(e, mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key }), hash);
            mx_table_entry_set_val(e, v);
            MX_DISPATCH();
        }
    }
    st = mx_obj_of_table(tbl);
    sk = mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key });
    sv = v;
    sdesc = &op->desc;
    goto set;
}
L_TABLE_INIT: {
    mx_run_op_table_init(vm, base, (const void *)ip);
    ip += sizeof(mx_code_table_init_t);
    MX_DISPATCH();
}
L_TABLE_INIT_IK: {
    mx_run_op_table_init_ik(vm, base, (const void *)ip);
    ip += sizeof(mx_code_table_init_ik_t);
    MX_DISPATCH();
}
L_TABLE_INIT_SK: {
    mx_run_op_table_init_sk(vm, base, (void *)ip);
    ip += sizeof(mx_code_table_init_sk_t);
    MX_DISPATCH();
}
L_CLOSURE: {
    uint32_t n = mx_run_op_closure(vm, base, (const void *)ip);
    ip += sizeof(mx_code_closure_t) + n * sizeof(mx_kind_t);
    MX_DISPATCH();
}
L_VARARGS: {
    mx_run_op_varargs(vm, base, (const void *)ip, rb->frame);
    ip += sizeof(mx_code_varargs_t);
    MX_DISPATCH();
}
L_UNPACK: {
    const mx_code_unpack_t *op = (const void *)ip;
    if (!mx_run_op_unpack(vm, base, op)) {
        ferr = mx_error_raw(vm, "vararg table has no proper 'n'");
        frec = op->rec;
        goto fail;
    }
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_UPVAL_SET: {
    const mx_code_upval_set_t *op = (const void *)ip;
    mx_obj_closure_t *cl = mx_ref_obj(base[0].ref);
    mx_upval_set(vm, cl->upvals[op->index], mx_run_arg(&op->v, base));
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_UPVAL_GUARD: {
    const mx_code_upval_guard_t *op = (const void *)ip;
    mx_obj_closure_t *cl = mx_ref_obj(base[0].ref);
    mx_obj_t v = mx_upval_get(cl->upvals[op->index]);
    if (v.kind == op->kind) {
        base[op->out] = v.val;
        ip += sizeof(*op);
        MX_DISPATCH();
    }
    mx_ir_func_note_upval(rb->block->func, op->index, v.kind);
    small[0] = v;
    drec = op->rec;
    rvals = small;
    rn = 1;
    dresumed = false;
    goto deliver;
}
L_CLOSE: {
    const mx_code_close_t *op = (const void *)ip;
    mx_thread_close_upvals(vm, vm->thread, (uint32_t)(base - vm->thread->slots) + op->from);
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_HOOK: {
    const mx_code_hook_t *op = (const void *)ip;
    const mx_resume_t *rec = op->rec;
    if (!vm->is_hooked) {
        rb = mx_version_at(vm, rec, NULL, 0, false);
        ip = rb->code;
        MX_DISPATCH();
    } else if (vm->hooks.debug == NULL) {
        ip += sizeof(*op);
        MX_DISPATCH();
    }
    mx_thread_t *th = vm->thread;
    base = mx_run_reserve(vm, base, rb->frame + 2 + MX_RUN_SLACK);
    uint32_t boff = (uint32_t)(base - th->slots);
    uint32_t w = boff + rb->frame;
    th->slots[w].bits = mx_link_make(boff - 2, MX_LINK_HOOK);
    th->slots[w + 1].bits = (uintptr_t)rec;
    th->frame = w;
    th->top = w + 2;
    mx_vm_rets_push(vm);
    mx_obj_t err = vm->hooks.debug(vm, th, rec, op->event);
    mx_vm_rets_pop(vm);
    base = th->slots + boff;
    if (mx_obj_is_error(err)) {
        ferr = err;
        frec = rec;
        goto fail_c;
    }
    const mx_resume_t *cur = (const mx_resume_t *)th->slots[w + 1].bits;
    if (cur != rec || !vm->is_hooked || mx_run_cells_stale(rec, base)) {
        rb = mx_version_at(vm, cur, NULL, 0, true);
        ip = rb->code;
        if (mx_code_hop(ip) == labels[MX_HOP_ENTRY]) {
            ip += sizeof(mx_code_entry_t);
        }
        if (mx_code_hop(ip) == labels[MX_HOP_HOOK]) {
            ip += sizeof(mx_code_hook_t);
        }
        MX_DISPATCH();
    }
    ip += sizeof(*op);
    MX_DISPATCH();
}
L_GOTO: {
    mx_code_goto_t *op = (void *)ip;
    mx_version_t *target = mx_version_edge(vm, rb->out, rb->nout, op->edge.block);
    op->edge.code = target->code;
    op->hop = labels[MX_HOP_GOTO_HOT];
    rb = target;
    ip = target->code;
    goto next;
}
L_GOTO_HOT: {
    MX_ENTER(((const mx_code_goto_t *)(const void *)ip)->edge.code);
}
L_BR_BOOL: {
    const mx_code_br_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].bits != 0);
}
L_BR_LT_I64_RR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 < base[op->b].i64);
}
L_BR_LT_I64_RI: {
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 < (int64_t)op->imm);
}
L_BR_LT_I64_IR: {
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH((int64_t)op->imm < base[op->a].i64);
}
L_BR_LE_I64_RR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 <= base[op->b].i64);
}
L_BR_LE_I64_RI: {
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 <= (int64_t)op->imm);
}
L_BR_LE_I64_IR: {
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH((int64_t)op->imm <= base[op->a].i64);
}
L_BR_EQ_I64_RR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 == base[op->b].i64);
}
L_BR_EQ_I64_RI: {
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 == (int64_t)op->imm);
}
L_BR_EQ_I64_IR: {
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH((int64_t)op->imm == base[op->a].i64);
}
L_BR_LT_F64_RR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].f64 < base[op->b].f64);
}
L_BR_LT_F64_RI: {
    const mx_code_br_ri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    MX_BRANCH(base[op->a].f64 < imm.f64);
}
L_BR_LT_F64_IR: {
    const mx_code_br_ri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    MX_BRANCH(imm.f64 < base[op->a].f64);
}
L_BR_LE_F64_RR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].f64 <= base[op->b].f64);
}
L_BR_LE_F64_RI: {
    const mx_code_br_ri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    MX_BRANCH(base[op->a].f64 <= imm.f64);
}
L_BR_LE_F64_IR: {
    const mx_code_br_ri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    MX_BRANCH(imm.f64 <= base[op->a].f64);
}
L_BR_EQ_F64_RR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].f64 == base[op->b].f64);
}
L_BR_EQ_F64_RI: {
    const mx_code_br_ri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    MX_BRANCH(base[op->a].f64 == imm.f64);
}
L_BR_EQ_F64_IR: {
    const mx_code_br_ri_t *op = (const void *)ip;
    mx_val_t imm = (mx_val_t) { .bits = op->imm };
    MX_BRANCH(imm.f64 == base[op->a].f64);
}
L_BR_LT_INT_F64: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(mx_obj_int_lt_float(base[op->a].i64, base[op->b].f64));
}
L_BR_LE_INT_F64: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(mx_obj_int_le_float(base[op->a].i64, base[op->b].f64));
}
L_BR_EQ_INT_F64: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(mx_obj_int_eq_float(base[op->a].i64, base[op->b].f64));
}
L_BR_LT_F64_INT: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(mx_obj_float_lt_int(base[op->a].f64, base[op->b].i64));
}
L_BR_LE_F64_INT: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(mx_obj_float_le_int(base[op->a].f64, base[op->b].i64));
}
L_BR_LT_STR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    mx_str_t *x = mx_str_flat(mx_ref_obj(base[op->a].ref));
    mx_str_t *y = mx_str_flat(mx_ref_obj(base[op->b].ref));
    MX_BRANCH(mx_obj_str_cmp(x, y) < 0);
}
L_BR_LE_STR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    mx_str_t *x = mx_str_flat(mx_ref_obj(base[op->a].ref));
    mx_str_t *y = mx_str_flat(mx_ref_obj(base[op->b].ref));
    MX_BRANCH(mx_obj_str_cmp(x, y) <= 0);
}
L_BR_EQ_STR: {
    const mx_code_br_rr_t *op = (const void *)ip;
    mx_str_t *x = mx_ref_obj(base[op->a].ref);
    mx_str_t *y = mx_ref_obj(base[op->b].ref);
    bool is_eq;
    if (x == y) {
        is_eq = true;
    } else if (x->is_interned && y->is_interned) {
        is_eq = false;
    } else {
        mx_str_t *fx = mx_str_flat(x);
        mx_str_t *fy = mx_str_flat(y);
        is_eq = fx->len == fy->len && memcmp(fx->buf, fy->buf, fx->len) == 0;
    }
    MX_BRANCH(is_eq);
}
L_BR_EQ_RAW: {
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].bits == base[op->b].bits);
}
L_ADD_I64_RI_BR_LT_RR: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 < base[op->b].i64);
}
L_ADD_I64_RI_BR_LT_RI: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 < (int64_t)op->imm);
}
L_ADD_I64_RI_BR_LE_RR: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 <= base[op->b].i64);
}
L_ADD_I64_RI_BR_LE_RI: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 <= (int64_t)op->imm);
}
L_ADD_I64_RI_BR_EQ_RR: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_br_rr_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 == base[op->b].i64);
}
L_ADD_I64_RI_BR_EQ_RI: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_br_ri_t *op = (const void *)ip;
    MX_BRANCH(base[op->a].i64 == (int64_t)op->imm);
}
L_ADD_I64_RI_GOTO: {
    const mx_code_rri_t *add = (const void *)ip;
    base[add->out].i64 = mx_num_add(base[add->a].i64, (int64_t)add->imm);
    ip += sizeof(*add);
    const mx_code_goto_t *op = (const void *)ip;
    if (op->edge.code != NULL) {
        MX_ENTER(op->edge.code);
    } else {
        MX_DISPATCH();
    }
}
L_TABLE_GET: {
    const mx_code_get_t *op = (const void *)ip;
    mx_obj_t t = mx_run_arg(&op->t, base);
    mx_obj_t k = mx_run_arg(&op->k, base);
    if (t.kind == vm->kinds.table) {
        mx_obj_table_t *tbl = mx_obj_get_table(t);
        if (tbl->is_plain) {
            mx_obj_t v = mx_table_get_inline(tbl, k);
            if (!mx_obj_is_nil(v) || tbl->meta == NULL) {
                MX_DELIVER1(op->rec, v, NULL);
            }
        }
    }
    mx_run_found_t got = mx_run_get(vm, t, k);
    if (got.is_found) {
        MX_DELIVER1(op->rec, got.value, NULL);
    }
    crec = op->rec;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = t;
    args[1] = k;
    cn = 2;
    mop = MX_OP_GET;
    goto meta;
}
L_TABLE_GET_SK: {
    mx_code_get_sk_t *op = (void *)ip;
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    mx_obj_t key = mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key });
    if (tbl->is_plain) {
        mx_obj_t v;
        size_t at = op->slot;
        if (tbl->entries != NULL && at < mx_table_hash_cap(tbl) && tbl->entries[at].key_kind == MX_KIND_STRING && tbl->entries[at].key.bits == op->key) {
            MX_STAT(sk_hit);
            v = mx_table_entry_val(&tbl->entries[at]);
        } else {
            MX_STAT(sk_miss);
            mx_table_slot_t got = mx_table_get_string_slot(tbl, key);
            v = got.value;
            if (got.slot >= 0) {
                op->slot = (uint32_t)got.slot;
            }
        }
        if (!mx_obj_is_nil(v) || tbl->meta == NULL) {
            if (v.kind == op->hot.kind) {
                base[op->out] = v.val;
                MX_JUMP(op->hot.code);
            }
            MX_DELIVER1(op->rec, v, &op->hot);
        }
        mx_obj_t handler = vm->kinds.ptr[tbl->head.kind].ops[MX_OP_GET];
        if (mx_obj_is_ffi(handler) && mx_obj_get_ffi(handler) == vm->meta_get.fn) {
            mx_run_found_t got = mx_run_index_chain(vm, tbl, key);
            if (got.is_found) {
                if (op->notes != 0) {
                    mx_run_chain_note(vm, rb, op, tbl);
                }
                MX_DELIVER1(op->rec, got.value, NULL);
            }
        }
    }
    crec = op->rec;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = mx_obj_of_table(tbl);
    args[1] = key;
    cn = 2;
    mop = MX_OP_GET;
    goto meta;
}
L_TABLE_GET_IK: {
    mx_code_get_ik_t *op = (void *)ip;
    gk = op->k;
    gt = op->t;
    gout = op->out;
    grec = op->rec;
    ghot = &op->hot;
    goto table_get_int;
}
L_TABLE_GET_IR: {
    mx_code_get_ir_t *op = (void *)ip;
    mx_obj_table_t *tbl = mx_ref_obj(base[op->t].ref);
    uint64_t at = (uint64_t)base[op->k].i64 - 1;
    if (__builtin_expect(tbl->is_plain && at < (uint64_t)tbl->array_len, 1)) {
        mx_obj_t v = mx_table_at(tbl, (size_t)at);
        if (__builtin_expect(v.kind == op->hot.kind && (!mx_obj_is_nil(v) || tbl->meta == NULL), 1)) {
            base[op->out] = v.val;
            MX_JUMP(op->hot.code);
        }
    }
    gk = base[op->k].i64;
    gt = op->t;
    gout = op->out;
    grec = op->rec;
    ghot = &op->hot;
}
table_get_int: {
    mx_obj_table_t *tbl = mx_ref_obj(base[gt].ref);
    int64_t k = gk;
    if (tbl->is_plain && (uint64_t)k - 1 < (uint64_t)tbl->array_len) {
        mx_obj_t v = mx_table_at(tbl, (size_t)(k - 1));
        if (!mx_obj_is_nil(v) || tbl->meta == NULL) {
            if (v.kind == ghot->kind) {
                base[gout] = v.val;
                MX_JUMP(ghot->code);
            }
            MX_DELIVER1(grec, v, ghot);
        }
    } else if (tbl->is_plain) {
        mx_table_entry_t *e = mx_table_find_int(tbl, k);
        if (e != NULL && e->val_kind != MX_KIND_NIL) {
            MX_DELIVER1(grec, mx_table_entry_val(e), ghot);
        } else if (tbl->meta == NULL) {
            MX_DELIVER1(grec, mx_obj_of_nil(), ghot);
        }
    }
    mx_obj_t t = mx_obj_of_table(tbl);
    mx_obj_t key = mx_obj_of_int(k);
    mx_run_found_t got = mx_run_get(vm, t, key);
    if (got.is_found) {
        MX_DELIVER1(grec, got.value, NULL);
    }
    crec = grec;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = t;
    args[1] = key;
    cn = 2;
    mop = MX_OP_GET;
    goto meta;
}
L_METHOD_GET_SK: {
    mx_code_method_get_t *op = (void *)ip;
    mx_obj_t t = mx_obj_of_raw(op->kind, base[op->t]);
    mx_obj_t key = mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = op->key });
    mx_obj_t methods = vm->kinds.ptr[t.kind].get_methods;
    if (mx_obj_is_table(methods)) {
        mx_obj_table_t *tbl = mx_obj_get_table(methods);
        size_t at = op->slot;
        if (tbl->entries != NULL && at < mx_table_hash_cap(tbl) && tbl->entries[at].key_kind == MX_KIND_STRING && tbl->entries[at].key.bits == op->key) {
            mx_obj_t v = mx_table_entry_val(&tbl->entries[at]);
            if (v.kind == op->hot.kind) {
                base[op->out] = v.val;
                MX_JUMP(op->hot.code);
            }
            MX_DELIVER1(op->rec, v, &op->hot);
        }
        mx_table_slot_t got = mx_table_get_string_slot(tbl, key);
        if (got.slot >= 0) {
            op->slot = (uint32_t)got.slot;
        }
        MX_DELIVER1(op->rec, got.value, NULL);
    }
    mx_run_found_t got = mx_run_get(vm, t, key);
    if (got.is_found) {
        MX_DELIVER1(op->rec, got.value, NULL);
    }
    crec = op->rec;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = t;
    args[1] = key;
    cn = 2;
    mop = MX_OP_GET;
    goto meta;
}
L_UPVAL_GET: {
    mx_code_upval_get_t *op = (void *)ip;
    mx_obj_closure_t *cl = mx_ref_obj(base[0].ref);
    mx_obj_t v = mx_upval_get(cl->upvals[op->index]);
    if (op->seen != NULL) {
        mx_ir_note_seen(op->seen, v.kind);
    }
    if (v.kind == op->hot.kind) {
        base[op->out] = v.val;
        MX_JUMP(op->hot.code);
    }
    MX_DELIVER1(op->rec, v, &op->hot);
}
L_CELL: {
    const mx_code_cell_t *op = (const void *)ip;
    const mx_resume_t *rec = op->rec;
    mx_kind_t kind = (mx_kind_t)base[op->slot].bits;
    uint64_t key = (uint64_t)kind | mx_run_key_flags(vm, false);
    uint8_t *code = mx_run_cache_find(&rec->cache, key);
    if (code != NULL) {
        ip = code;
        rb = mx_code_version(ip);
        MX_DISPATCH();
    }
    rb = mx_version_at(vm, rec, &kind, 1, false);
    mx_run_rec_put(vm, rec, key, rb->code);
    ip = rb->code;
    MX_DISPATCH();
}
L_META_OP: {
    const mx_code_meta_op_t *op = (const void *)ip;
    crec = op->rec;
    cn = op->nargs;
    mop = op->op;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = mx_run_arg(&op->args[0], base);
    if (cn == 2) {
        args[1] = mx_run_arg(&op->args[1], base);
    } else {
        args[1] = args[0];
    }
    goto meta;
}
L_META_CMP: {
    const mx_code_meta_cmp_t *op = (const void *)ip;
    mx_obj_t a = mx_run_arg(&op->a, base);
    mx_obj_t b = mx_run_arg(&op->b, base);
    mop = op->op;
    if (mop == MX_OP_EQ) {
        mx_run_eq_t eq = mx_run_eq_raw(vm, a, b);
        if (eq.is_known) {
            small[0] = mx_obj_of_boolean(eq.is_eq);
            drec = op->rec;
            rvals = small;
            rn = 1;
            dresumed = false;
            goto deliver;
        }
    }
    crec = op->rec;
    base = mx_run_reserve(vm, base, rb->frame + 8 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = a;
    args[1] = b;
    cn = 2;
    goto meta;
}
L_CALL_LUA: {
    MX_STAT(call_lua);
    mx_code_call_lua_t *op = (void *)ip;
    mx_obj_t fn = mx_obj_of_raw(MX_KIND_CLOSURE, base[op->fn]);
    mx_ir_block_t *block = mx_obj_get_closure(fn)->block;
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    const mx_resume_t *rec = op->rec;
    mx_resume_cache_t *cache = &op->cache;
    const mx_code_arg_t *argp = op->args;
    uint32_t total;
    if (is_spread) {
        total = n + vm->rets.len;
    } else {
        total = n;
    }
    uint64_t key = (uint64_t)(uintptr_t)block | (uint64_t)vm->is_hooked;
    uint8_t *code;
    if (!is_spread && cache->key == key) {
        code = cache->code;
    } else {
        code = mx_run_call_code(vm, rb, op, block, key, total);
    }
    mx_version_t *crb = mx_code_version(code);
    uint32_t frame = crb->frame;
    uint32_t above = rb->frame + 2 + frame + 2 + 2 * total + MX_RUN_SLACK;
    mx_thread_t *th = vm->thread;
    uint32_t boff = (uint32_t)(base - th->slots);
    if (boff + above > th->bound && boff + above > th->limit) {
        ferr = mx_error_raw(vm, "stack overflow");
        frec = rec;
        goto fail;
    } else if (boff + above > th->bound) {
        mx_thread_reserve(vm, th, boff + above);
        base = th->slots + boff;
    }
    mx_val_t *callee = base + rb->frame + 2;
    callee[-2].bits = mx_link_make(boff - 2, MX_LINK_LUA);
    callee[-1].bits = (uintptr_t)rec;
    callee[0] = fn.val;
    uint32_t np = crb->nparams;
    if (total == np && !crb->is_vararg) {
        for (uint32_t i = 0; i < n; i++) {
            callee[i + 1] = mx_run_arg(&argp[i], base).val;
        }
        for (uint32_t i = n; i < np; i++) {
            callee[i + 1] = vm->rets.vals[i - n].val;
        }
        base = callee;
        rb = crb;
        ip = code;
        goto next;
    }
    for (uint32_t i = 0; i < np; i++) {
        if (i < n) {
            callee[i + 1] = mx_run_arg(&argp[i], base).val;
        } else if (i < total) {
            callee[i + 1] = vm->rets.vals[i - n].val;
        } else {
            callee[i + 1].bits = 0;
        }
    }
    if (crb->is_vararg) {
        uint32_t nextra;
        if (total > np) {
            nextra = total - np;
        } else {
            nextra = 0;
        }
        callee[frame].bits = nextra;
        mx_obj_t *spill = (mx_obj_t *)(callee + frame + 2);
        for (uint32_t j = 0; j < nextra; j++) {
            uint32_t i = np + j;
            if (i < n) {
                spill[j] = mx_run_arg(&argp[i], base);
            } else {
                spill[j] = vm->rets.vals[i - n];
            }
        }
    }
    base = callee;
    rb = crb;
    ip = code;
    goto next;
}
L_TAILCALL_LUA: {
    mx_code_tailcall_lua_t *op = (void *)ip;
    mx_obj_t fn = mx_obj_of_raw(MX_KIND_CLOSURE, base[op->fn]);
    mx_ir_block_t *block = mx_obj_get_closure(fn)->block;
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    mx_resume_cache_t *cache = &op->cache;
    const mx_code_arg_t *argp = op->args;
    uint32_t total;
    if (is_spread) {
        total = n + vm->rets.len;
    } else {
        total = n;
    }
    mx_obj_t *tmp;
    if (total <= MX_RUN_SMALL) {
        tmp = small;
    } else {
        tmp = mx_vm_tmp_reserve(vm, total);
    }
    for (uint32_t i = 0; i < n; i++) {
        tmp[i] = mx_run_arg(&argp[i], base);
    }
    if (is_spread) {
        memcpy(tmp + n, vm->rets.vals, sizeof(mx_obj_t) * vm->rets.len);
    }
    uint64_t key = (uint64_t)(uintptr_t)block | (uint64_t)vm->is_hooked;
    uint64_t ckey;
    if (!is_spread) {
        ckey = key;
    } else if (total == n + 1) {
        ckey = key | (((uint64_t)tmp[n].kind + 1) << 48);
    } else {
        ckey = 0;
    }
    uint8_t *cached;
    if (cache->key == ckey && ckey != 0) {
        cached = cache->code;
    } else if (ckey != 0) {
        cached = mx_run_cache_find(cache, ckey);
    } else {
        cached = NULL;
    }
    uint8_t *code;
    if (cached != NULL) {
        code = cached;
    } else {
        code = mx_version_entry(vm, block, tmp, total)->code;
        if (ckey != 0) {
            mx_run_cache_put(vm, rb->block->func->unit, cache, ckey, code);
        }
    }
    mx_version_t *crb = mx_code_version(code);
    uint32_t frame = crb->frame;
    uint32_t above = frame + 2 + 2 * total + MX_RUN_SLACK;
    if ((uint32_t)(base - vm->thread->slots) + above > vm->thread->limit) {
        ferr = mx_error_raw(vm, "stack overflow");
        frec = (const mx_resume_t *)base[-1].bits;
        goto fail;
    }
    base = mx_run_reserve(vm, base, above);
    base[-2].bits = mx_link_with_tail(base[-2].bits);
    base[0] = fn.val;
    uint32_t np = crb->nparams;
    for (uint32_t i = 0; i < np; i++) {
        if (i < total) {
            base[i + 1] = tmp[i].val;
        } else {
            base[i + 1].bits = 0;
        }
    }
    if (crb->is_vararg) {
        if (total > np) {
            mx_run_spill(base, frame, tmp + np, total - np);
        } else {
            mx_run_spill(base, frame, NULL, 0);
        }
    }
    rb = crb;
    ip = code;
    goto next;
}
L_CALL: {
    mx_code_call_t *op = (void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    crec = op->rec;
    const mx_code_arg_t *argp = op->args;
    uint32_t total;
    if (is_spread) {
        total = n + vm->rets.len;
    } else {
        total = n;
    }
    uint32_t above = rb->frame + 6 + 2 * total + MX_RUN_SLACK;
    if ((uint32_t)(base - vm->thread->slots) + above > vm->thread->limit) {
        ferr = mx_error_raw(vm, "stack overflow");
        frec = crec;
        goto fail;
    }
    base = mx_run_reserve(vm, base, above);
    uint32_t boff = (uint32_t)(base - vm->thread->slots);
    cw = boff + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    for (uint32_t i = 0; i < n; i++) {
        args[i] = mx_run_arg(&argp[i], base);
    }
    if (is_spread) {
        memcpy(args + n, vm->rets.vals, sizeof(mx_obj_t) * vm->rets.len);
    }
    cn = total;
    if (fn.kind == MX_KIND_FFI && op->ffi != fn.val.bits) {
        mx_ffi_fast_t *fast = mx_run_fast_of(vm, mx_obj_get_ffi(fn));
        op->ffi = fn.val.bits;
        op->fast = fast;
        if (!rb->is_hooked && mx_run_is_next_site(op, fast)) {
            op->hop = labels[MX_HOP_CALL_NEXT];
        } else if (!rb->is_hooked && mx_run_is_inext_site(op, fast)) {
            op->hop = labels[MX_HOP_CALL_INEXT];
        } else if (!rb->is_hooked && mx_run_is_type_site(op, fast)) {
            op->hop = labels[MX_HOP_CALL_TYPE];
        } else if (!rb->is_hooked && mx_run_is_yield_site(op, mx_obj_get_ffi(fn))) {
            op->hop = labels[MX_HOP_CALL_YIELD];
        } else if (!rb->is_hooked && mx_run_is_resume_site(op, mx_obj_get_ffi(fn))) {
            op->hop = labels[MX_HOP_CALL_RESUME];
        } else if (fast != NULL && n <= MX_RUN_SMALL - 2 && !rb->is_hooked) {
            op->hop = labels[MX_HOP_CALL_FAST];
        } else {
            op->hop = labels[MX_HOP_CALL];
        }
    }
    if (fn.kind == vm->kinds.cfn && !rb->is_hooked && !is_spread && ((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->fn == mx_ffi_coro_wrap_call) {
        op->hop = labels[MX_HOP_CALL_RESUME];
    }
    if (fn.kind == MX_KIND_FFI || fn.kind == vm->kinds.cfn) {
        cobj = fn;
        ctag = MX_LINK_C;
        goto ffi;
    } else if (fn.kind == MX_KIND_CLOSURE) {
        uint32_t p = cw + 4 + 2 * total;
        mx_version_t *crb = mx_run_push(vm, vm->thread, p, mx_link_make(boff - 2, MX_LINK_LUA), crec, fn, args, total);
        if (crb == NULL) {
            ferr = mx_error_raw(vm, "stack overflow");
            frec = crec;
            goto fail;
        }
        rb = crb;
        base = vm->thread->slots + p + 2;
        ip = rb->code;
        goto next;
    }
    cn = total;
    mx_obj_t handler = mx_run_call_handler(vm, fn);
    while (!mx_obj_is_nil(handler) && cn - total < 15) {
        memmove(args + 1, args, sizeof(mx_obj_t) * cn);
        args[0] = fn;
        cn += 1;
        fn = handler;
        handler = mx_run_call_handler(vm, fn);
    }
    if (!mx_obj_is_nil(handler)) {
        ferr = mx_error_raw(vm, "'__call' chain too long");
        frec = crec;
        goto fail;
    } else if (cn != total && (fn.kind == MX_KIND_FFI || fn.kind == vm->kinds.cfn)) {
        cobj = fn;
        ctag = MX_LINK_C;
        goto ffi;
    } else if (cn != total && fn.kind == MX_KIND_CLOSURE) {
        uint32_t p = cw + 4 + 2 * cn;
        mx_version_t *crb = mx_run_push(vm, vm->thread, p, mx_link_with_extra(mx_link_make(boff - 2, MX_LINK_LUA), cn - total), crec, fn, args, cn);
        if (crb == NULL) {
            ferr = mx_error_raw(vm, "stack overflow");
            frec = crec;
            goto fail;
        }
        rb = crb;
        base = vm->thread->slots + p + 2;
        ip = rb->code;
        goto next;
    }
    memmove(args + 1, args, sizeof(mx_obj_t) * cn);
    args[0] = fn;
    cn += 1;
    mop = MX_OP_CALL;
    goto meta;
}
L_CALL_FAST: {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    uint32_t n = op->n;
    uint32_t nspread;
    if (op->is_spread) {
        nspread = vm->rets.len;
    } else {
        nspread = 0;
    }
    if (fn.kind == MX_KIND_FFI && fn.val.bits == op->ffi && n + nspread <= MX_RUN_SMALL) {
        for (uint32_t i = 0; i < n; i++) {
            small[i] = mx_run_arg(&op->args[i], base);
        }
        if (nspread != 0) {
            memcpy(small + n, vm->rets.vals, sizeof(mx_obj_t) * nspread);
        }
        vm->rets.len = 1;
        vm->rets.vals[0] = mx_obj_of_nil();
        if (op->fast(vm, n + nspread, small)) {
            MX_STAT(call_fast);
            const mx_resume_t *rec = op->rec;
            if (rec->want == 1 && vm->rets.len != 0) {
                MX_DELIVER1(rec, small[0], NULL);
            }
            MX_DELIVER_RESUMED(rec, small, vm->rets.len);
        }
        if (nspread != 0) {
            memcpy(vm->rets.vals, small + n, sizeof(mx_obj_t) * nspread);
        }
        vm->rets.len = nspread;
    }
    goto L_CALL;
}
L_CALL_NEXT: {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    mx_obj_t t = mx_run_arg(&op->args[0], base);
    mx_obj_t k = mx_run_arg(&op->args[1], base);
    if (fn.kind == MX_KIND_FFI && fn.val.bits == op->ffi && t.kind == vm->kinds.table && mx_table_hint_is_at(mx_obj_get_table(t), k)) {
        mx_obj_table_t *tbl = mx_obj_get_table(t);
        size_t cap = mx_table_hash_cap(tbl);
        for (size_t i = tbl->hint; i < cap; i++) {
            const mx_table_entry_t *e = &tbl->entries[i];
            if (e->key_kind != MX_KIND_NIL && e->val_kind != MX_KIND_NIL) {
                const mx_resume_t *rec = op->rec;
                tbl->hint = (uint32_t)i + 1;
                base[rec->out] = e->key;
                base[rec->out + 1] = e->val;
                uint64_t key = (UINT64_C(3) << 48) | mx_run_key_flags(vm, true) | e->key_kind | ((uint64_t)e->val_kind << 16);
                if (rec->cache.key == key) {
                    MX_JUMP(rec->cache.code);
                }
                small[0] = mx_table_entry_key(e);
                small[1] = mx_table_entry_val(e);
                MX_DELIVER_RESUMED(rec, small, 2);
            }
        }
    }
    goto L_CALL_FAST;
}
L_CALL_INEXT: {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    mx_obj_t t = mx_run_arg(&op->args[0], base);
    mx_obj_t k = mx_run_arg(&op->args[1], base);
    if (fn.kind == MX_KIND_FFI && fn.val.bits == op->ffi && t.kind == vm->kinds.table && k.kind == MX_KIND_INT) {
        mx_obj_table_t *tbl = mx_obj_get_table(t);
        if (tbl->is_plain && tbl->meta == NULL && (uint64_t)k.val.i64 < (uint64_t)tbl->array_len && mx_table_kind_at(tbl, (size_t)k.val.i64) != MX_KIND_NIL) {
            const mx_resume_t *rec = op->rec;
            mx_obj_t v = mx_table_at(tbl, (size_t)k.val.i64);
            if (rec->kind == MX_RESUME_VALUES && rec->want == 2 && !rec->has_cell_out) {
                base[rec->out].i64 = k.val.i64 + 1;
                base[rec->out + 1] = v.val;
                uint64_t key = (UINT64_C(3) << 48) | mx_run_key_flags(vm, true) | MX_KIND_INT | ((uint64_t)v.kind << 16);
                if (rec->cache.key == key) {
                    MX_JUMP(rec->cache.code);
                }
            }
            small[0] = mx_obj_of_int(k.val.i64 + 1);
            small[1] = v;
            if (rec->want == 1) {
                MX_DELIVER1(rec, small[0], NULL);
            }
            MX_DELIVER_RESUMED(rec, small, 2);
        }
    }
    goto L_CALL_FAST;
}
L_CALL_YIELD: {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    mx_thread_t *th = vm->thread;
    uint32_t n = op->n;
    uint32_t boff = (uint32_t)(base - th->slots);
    if (fn.kind == MX_KIND_FFI && fn.val.bits == op->ffi && !vm->is_hooked && th != vm->main && th->token == vm->token_cur && !th->is_c_resumed && boff + rb->frame + 6 + 2 * n + MX_RUN_SLACK <= th->bound) {
        uint32_t w = boff + rb->frame;
        mx_obj_t *args = mx_thread_objs(th, w + 4);
        for (uint32_t i = 0; i < n; i++) {
            args[i] = mx_run_arg(&op->args[i], base);
        }
        th->slots[w].bits = mx_link_make(boff - 2, MX_LINK_C);
        th->slots[w + 1].bits = (uintptr_t)op->rec;
        *mx_thread_objs(th, w + 2) = fn;
        th->frame = w;
        th->top = w + 4;
        th->status = MX_THREAD_SUSPENDED;
        mx_thread_t *resumer = th->resumer;
        th->resumer = NULL;
        vm->thread = resumer;
        resumer->status = MX_THREAD_RUNNING;
        cw = resumer->frame;
        if (th->shape == MX_THREAD_SHAPE_STATUS) {
            mx_vm_rets_prepend(vm, mx_obj_of_boolean(true), args, n);
            rvals = vm->rets.vals;
            rn = n + 1;
        } else {
            rvals = args;
            rn = n;
        }
        goto cret;
    }
    goto L_CALL;
}
L_CALL_TYPE: {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    if (fn.kind == MX_KIND_FFI && fn.val.bits == op->ffi) {
        mx_obj_t v = mx_run_arg(&op->args[0], base);
        MX_DELIVER1(op->rec, mx_lua_of(vm)->type_names[mx_meta_lua_type(vm, v)], NULL);
    }
    goto L_CALL_FAST;
}
L_CALL_RESUME: {
    const mx_code_call_t *op = (const void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    mx_thread_t *th = vm->thread;
    uint32_t n = op->n;
    uint32_t boff = (uint32_t)(base - th->slots);
    mx_thread_t *co = NULL;
    uint32_t skip = 0;
    mx_thread_shape_t shape = MX_THREAD_SHAPE_WRAP;
    if (!vm->is_hooked && boff + rb->frame + 6 + 2 * n + MX_RUN_SLACK <= th->bound) {
        if (fn.kind == vm->kinds.cfn && ((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->fn == mx_ffi_coro_wrap_call) {
            co = mx_obj_get_thread(((mx_obj_cfn_t *)mx_ref_obj(fn.val.ref))->values[0]);
        } else if (fn.kind == MX_KIND_FFI && fn.val.bits == op->ffi && mx_run_arg(&op->args[0], base).kind == vm->kinds.thread) {
            co = mx_obj_get_thread(mx_run_arg(&op->args[0], base));
            skip = 1;
            shape = MX_THREAD_SHAPE_STATUS;
        }
    }
    uint32_t nest = th->nest + th->protects + 1;
    if (co != NULL && nest < MX_RUN_C_DEPTH && mx_run_is_resumable(co)) {
        uint32_t w = boff + rb->frame;
        mx_obj_t *args = mx_thread_objs(th, w + 4);
        for (uint32_t i = 0; i < n; i++) {
            args[i] = mx_run_arg(&op->args[i], base);
        }
        th->slots[w].bits = mx_link_make(boff - 2, MX_LINK_C);
        th->slots[w + 1].bits = (uintptr_t)op->rec;
        *mx_thread_objs(th, w + 2) = fn;
        th->frame = w;
        th->top = w + 4;
        th->status = MX_THREAD_NORMAL;
        co->nest = nest;
        co->resumer = th;
        co->is_c_resumed = false;
        co->token = vm->token_cur;
        co->shape = shape;
        vm->thread = co;
        co->status = MX_THREAD_RUNNING;
        if (co->frame != MX_THREAD_NONE) {
            cw = co->frame;
            rvals = args + skip;
            rn = n - skip;
            goto cret;
        } else {
            co->protects = 0;
            mx_thread_reserve(vm, co, 6 + 2 * (n - skip) + MX_RUN_SLACK);
            *mx_thread_objs(co, 0) = mx_obj_of_nil();
            rb = mx_run_push(vm, co, 2, mx_link_make(MX_THREAD_NONE, MX_LINK_BOTTOM), NULL, co->entry_fn, args + skip, n - skip);
            base = co->slots + 4;
            ip = rb->code;
            goto next;
        }
    }
    goto L_CALL;
}
L_CALL_META: {
    mx_code_call_t *op = (void *)ip;
    mx_obj_t fn = mx_run_arg(&op->fn, base);
    uint32_t n = op->n;
    const mx_code_arg_t *argp = op->args;
    mx_code_way_t *ways = mx_code_call_ways(op);
    mx_obj_table_t *mt = mx_obj_get_table(fn)->meta;
    mx_obj_t handler_op = vm->kinds.ptr[fn.kind].ops[MX_OP_CALL];
    mx_code_way_t *way = NULL;
    if (mt != NULL && handler_op.kind == MX_KIND_FFI && mx_obj_get_ffi(handler_op) == vm->meta_call.fn) {
        for (uint32_t w = 0; w < 2 && way == NULL; w++) {
            mx_code_way_t *c = &ways[w];
            if (mt == c->meta && mt->entries == c->entries) {
                mx_table_entry_t *e = &mt->entries[c->slot];
                if (e->val.bits == c->handler && e->val_kind == MX_KIND_CLOSURE && e->key.bits == vm->meta_call.key.val.bits && e->key_kind == MX_KIND_STRING) {
                    way = c;
                }
            }
        }
    }
    if (way == NULL) {
        way = mx_run_call_refill(vm, fn, ways);
    }
    if (way == NULL) {
        goto L_CALL;
    }
    mx_obj_t handler = mx_obj_of_raw(MX_KIND_CLOSURE, (mx_val_t) { .bits = way->handler });
    mx_ir_block_t *block = mx_obj_get_closure(handler)->block;
    const mx_resume_t *rec = op->rec;
    uint32_t total = n + 1;
    uintptr_t key = (uintptr_t)block | (uintptr_t)vm->is_hooked;
    uint8_t *code;
    if (way->key == key) {
        code = way->code;
    } else {
        kinds[0] = fn.kind;
        for (uint32_t i = 0; i < n; i++) {
            kinds[i + 1] = (mx_kind_t)(argp[i].tag >> 1);
        }
        code = mx_version_args(vm, block, kinds, total)->code;
        way->key = key;
        way->code = code;
        mx_unit_note_ways(rb->block->func->unit, ways, code);
    }
    mx_version_t *crb = mx_code_version(code);
    uint32_t frame = crb->frame;
    uint32_t above = rb->frame + 2 + frame + 2 + 2 * total + MX_RUN_SLACK;
    if ((uint32_t)(base - vm->thread->slots) + above > vm->thread->limit) {
        ferr = mx_error_raw(vm, "stack overflow");
        frec = rec;
        goto fail;
    }
    base = mx_run_reserve(vm, base, above);
    mx_val_t *callee = base + rb->frame + 2;
    callee[-2].bits = mx_link_with_extra(mx_link_make((uint32_t)(base - vm->thread->slots) - 2, MX_LINK_LUA), 1);
    callee[-1].bits = (uintptr_t)rec;
    callee[0] = handler.val;
    uint32_t np = crb->nparams;
    for (uint32_t i = 0; i < np; i++) {
        if (i == 0) {
            callee[1] = fn.val;
        } else if (i < total) {
            callee[i + 1] = mx_run_arg(&argp[i - 1], base).val;
        } else {
            callee[i + 1].bits = 0;
        }
    }
    if (crb->is_vararg) {
        uint32_t nextra;
        if (total > np) {
            nextra = total - np;
        } else {
            nextra = 0;
        }
        callee[frame].bits = nextra;
        mx_obj_t *spill = (mx_obj_t *)(callee + frame + 2);
        for (uint32_t j = 0; j < nextra; j++) {
            uint32_t i = np + j;
            if (i == 0) {
                spill[j] = fn;
            } else {
                spill[j] = mx_run_arg(&argp[i - 1], base);
            }
        }
    }
    base = callee;
    rb = crb;
    ip = code;
    goto next;
}
L_RETURN0: {
    rvals = NULL;
    rn = 0;
    goto ret;
}
L_RETURN1: {
    mx_obj_t v = mx_run_arg(&((const mx_code_return1_t *)(const void *)ip)->v, base);
    uintptr_t link = base[-2].bits;
    const mx_resume_t *rec = (const mx_resume_t *)base[-1].bits;
    if (mx_link_tag(link) == MX_LINK_LUA && rec->kind == MX_RESUME_VALUES && rec->want == 1 && !rec->has_cell_out) {
        uint64_t key = (UINT64_C(2) << 48) | mx_run_key_flags(vm, true) | v.kind;
        if (rec->cache.key == key) {
            base = vm->thread->slots + mx_link_caller(link) + 2;
            base[rec->out] = v.val;
            MX_JUMP(rec->cache.code);
        }
    }
    small[0] = v;
    rvals = small;
    rn = 1;
    goto ret;
}
L_RETURN: {
    const mx_code_return_t *op = (const void *)ip;
    uint32_t n = op->n;
    bool is_spread = op->is_spread;
    if (!is_spread && n <= MX_RUN_SMALL) {
        for (uint32_t i = 0; i < n; i++) {
            small[i] = mx_run_arg(&op->args[i], base);
        }
        rvals = small;
        rn = n;
        goto ret;
    }
    uint32_t extra;
    if (is_spread) {
        extra = vm->rets.len;
    } else {
        extra = 0;
    }
    mx_obj_t *out = mx_vm_rets_reserve(vm, n + extra);
    memmove(out + n, out, sizeof(mx_obj_t) * extra);
    for (uint32_t i = 0; i < n; i++) {
        out[i] = mx_run_arg(&op->args[i], base);
    }
    vm->rets.len = n + extra;
    rvals = vm->rets.vals;
    rn = n + extra;
    goto ret;
}
L_ENTRY: {
    mx_code_entry_t *op = (void *)ip;
    if (op->entry == vm->jit.back) {
        op->count += 1;
        if (op->count <= vm->jit.threshold || !mx_jit_compile(vm, rb)) {
            ip += sizeof(*op);
            MX_DISPATCH();
        }
    }
    if (vm->is_hooked) {
        ip += sizeof(*op);
        MX_DISPATCH();
    }
    MX_STAT(jit_enters);
    mx_jit_exit_t out = vm->jit.enter(base, vm, op->entry);
    base = out.base;
    ip = out.ip;
    rb = vm->jit.rb;
    if (vm->jit.handoff != MX_JIT_HANDOFF_NONE) {
        mx_jit_handoff_t handoff = vm->jit.handoff;
        vm->jit.handoff = MX_JIT_HANDOFF_NONE;
        if (handoff == MX_JIT_HANDOFF_PENDING) {
            cw = vm->jit.hand_cw;
            goto pending;
        } else if (handoff == MX_JIT_HANDOFF_FAIL && mx_link_tag(vm->thread->slots[vm->thread->frame].bits) == MX_LINK_C && mx_run_site_is_prim(vm->jit.hand_rec)) {
            ferr = vm->jit.hand_err;
            frec = vm->jit.hand_rec;
            goto fail;
        } else if (handoff == MX_JIT_HANDOFF_FAIL) {
            ferr = vm->jit.hand_err;
            frec = vm->jit.hand_rec;
            goto fail_c;
        } else {
            drec = vm->jit.hand_rec;
            rvals = vm->jit.hand_vals;
            rn = vm->jit.hand_n;
            dresumed = true;
            goto deliver;
        }
    }
    if (ip == rb->code) {
        goto next;
    }
    MX_STAT(jit_exits[mx_jit_hop_of(vm, (uintptr_t)mx_code_hop(ip))]);
    MX_DISPATCH();
}

next:
    if (vm->interrupt != 0) {
        goto safepoint;
    }
    MX_DISPATCH();

safepoint: {
    vm->interrupt = 0;
    mx_thread_t *th = vm->thread;
    uint32_t boff = (uint32_t)(base - th->slots);
    const mx_ir_func_t *func = rb->block->func;
    uint32_t spill;
    if (func->is_vararg && rb->block->is_func && rb->start_at == 0) {
        spill = 2 * (uint32_t)base[rb->frame].bits;
    } else {
        spill = 0;
    }
    uint32_t top = boff + rb->frame + 2 + spill;
    mx_thread_reserve(vm, th, top + 2 + MX_RUN_SLACK);
    th->slots[top].bits = mx_link_make(boff - 2, MX_LINK_SAFEPOINT);
    th->slots[top + 1].bits = (uintptr_t)rb;
    th->frame = top;
    th->top = top + 2;
    bool is_low = vm->is_mem_low;
    bool ran;
    if (is_low && vm->no_gc == 0) {
        vm->gc->is_major_forced = true;
        vm->gc->is_emergency = true;
        ran = mx_run_collect(vm);
        vm->gc->is_emergency = false;
    } else if (vm->is_gc_pending && vm->no_gc == 0 && !vm->is_gc_stopped) {
        ran = mx_run_collect(vm);
    } else {
        ran = false;
    }
    base = th->slots + boff;
    vm->is_mem_low = false;
    bool is_full;
    if (is_low || ran) {
        is_full = mx_mem_refill();
    } else {
        is_full = true;
    }
    if (is_low && !is_full) {
        ferr = mx_error_raw(vm, "not enough memory");
        frec = NULL;
        goto fail_c;
    }
    if (ran || rb->is_hooked != vm->is_hooked) {
        rb = mx_version_again(vm, rb, ran);
        ip = rb->code;
    }
    MX_DISPATCH();
}

branch: {
    rb = mx_version_edge(vm, rb->out, rb->nout, edge->block);
    edge->code = rb->code;
    ip = rb->code;
    goto next;
}

deliver: {
    const mx_resume_t *rec = drec;
    switch (rec->kind) {
        case MX_RESUME_VALUES: {
            uint32_t want = rec->want;
            uint64_t shape;
            uint32_t nout;
            if (want == MX_IR_WANT_MULTI) {
                mx_vm_rets_set(vm, rvals, rn);
                shape = 1;
                nout = 0;
            } else {
                for (uint32_t i = 0; i < want; i++) {
                    mx_obj_t v;
                    if (i < rn) {
                        v = rvals[i];
                    } else {
                        v = mx_obj_of_nil();
                    }
                    base[rec->out + i] = v.val;
                    kinds[i] = v.kind;
                }
                if (rec->has_cell_out) {
                    mx_run_cells_write(rec, base, kinds, want);
                }
                shape = mx_version_kinds_key(kinds, want);
                nout = want;
            }
            uint64_t key = shape | mx_run_key_flags(vm, dresumed);
            if (shape != 0) {
                uint8_t *code = mx_run_cache_find(&rec->cache, key);
                if (code != NULL) {
                    MX_STAT(deliver_found);
                    ip = code;
                    rb = mx_code_version(ip);
                    goto next;
                }
            }
            MX_STAT(deliver_new);
            rb = mx_version_values(vm, rec, kinds, nout, dresumed);
            if (shape != 0) {
                mx_run_rec_put(vm, rec, key, rb->code);
            }
            ip = rb->code;
            goto next;
        }
        case MX_RESUME_AT: {
            mx_obj_t v;
            if (rn > 0) {
                v = rvals[0];
            } else {
                v = mx_obj_of_nil();
            }
            base[rec->out] = v.val;
            kinds[0] = v.kind;
            if (rec->has_cell_out) {
                mx_run_cells_write(rec, base, kinds, 1);
            }
            uint64_t key = (uint64_t)v.kind | mx_run_key_flags(vm, dresumed);
            uint8_t *code = mx_run_cache_find(&rec->cache, key);
            if (code != NULL) {
                ip = code;
                rb = mx_code_version(ip);
                goto next;
            }
            MX_STAT(deliver_new);
            rb = mx_version_at(vm, rec, kinds, 1, dresumed);
            mx_run_rec_put(vm, rec, key, rb->code);
            ip = rb->code;
            goto next;
        }
        case MX_RESUME_BRANCH: {
            bool is_true = rn > 0 && mx_obj_is_truthy(rvals[0]);
            uint64_t key = ((uint64_t)is_true + 1) | mx_run_key_flags(vm, dresumed);
            uint8_t *code = mx_run_cache_find(&rec->cache, key);
            if (code != NULL) {
                ip = code;
                rb = mx_code_version(ip);
                goto next;
            }
            MX_STAT(deliver_new);
            rb = mx_version_branch(vm, rec, is_true, dresumed);
            mx_run_rec_put(vm, rec, key, rb->code);
            ip = rb->code;
            goto next;
        }
        case MX_RESUME_VOID: {
            MX_STAT(deliver_void);
            if (!rec->is_override && rec->rb->is_hooked == vm->is_hooked && !(dresumed && mx_run_cells_stale(rec, base))) {
                rb = rec->rb;
                ip = rec->next_ip;
                MX_DISPATCH();
            }
            rb = mx_version_at(vm, rec, NULL, 0, dresumed);
            ip = rb->code;
            goto next;
        }
        case MX_RESUME_RETURN: {
            goto ret;
        }
        default: {
            ferr = mx_error_raw(vm, "internal error: resume record cannot take values");
            frec = NULL;
            goto fail_c;
        }
    }
}

ret: {
    mx_thread_t *th = vm->thread;
    mx_val_t *slots = th->slots;
    uintptr_t link = base[-2].bits;
    const mx_resume_t *rec = (const mx_resume_t *)base[-1].bits;
    uint32_t p = (uint32_t)(base - slots) - 2;
    switch (mx_link_tag(link)) {
        case MX_LINK_LUA: {
            base = slots + mx_link_caller(link) + 2;
            MX_DELIVER_RESUMED(rec, rvals, rn);
        }
        case MX_LINK_ENTRY: {
            mx_vm_rets_set(vm, rvals, rn);
            result = (mx_run_result_t) { .error = mx_obj_of_nil(), .status = MX_RUN_OK };
            goto done;
        }
        case MX_LINK_PROTECT:
        case MX_LINK_PROTECT_MSGH: {
            th->protects -= 1;
            mx_vm_rets_prepend(vm, mx_obj_of_boolean(true), rvals, rn);
            cw = mx_link_caller(link);
            rvals = vm->rets.vals;
            rn += 1;
            goto cret;
        }
        case MX_LINK_CALLCC: {
            vm->hooks.cont_done(vm, *mx_thread_objs(th, p - 2));
            cw = mx_link_caller(link);
            goto cret;
        }
        case MX_LINK_BOTTOM: {
            goto co_done;
        }
        case MX_LINK_K:
        case MX_LINK_K_PROTECT: {
            if (mx_link_tag(link) == MX_LINK_K_PROTECT) {
                th->protects -= 1;
            }
            cw = mx_link_caller(link);
            kstatus = MX_RUN_OK;
            goto kcont;
        }
        default: {
            ferr = mx_error_raw(vm, "internal error: bad frame link");
            frec = NULL;
            goto fail_c;
        }
    }
}

co_done: {
    mx_thread_t *co = vm->thread;
    co->status = MX_THREAD_DEAD;
    co->frame = MX_THREAD_NONE;
    co->top = 0;
    mx_thread_t *resumer = co->resumer;
    co->resumer = NULL;
    if (co->is_c_resumed) {
        mx_vm_rets_set(vm, rvals, rn);
        result = (mx_run_result_t) { .error = mx_obj_of_nil(), .status = MX_RUN_OK };
        goto done;
    }
    vm->thread = resumer;
    resumer->status = MX_THREAD_RUNNING;
    if (co->shape == MX_THREAD_SHAPE_STATUS) {
        mx_vm_rets_prepend(vm, mx_obj_of_boolean(true), rvals, rn);
        rvals = vm->rets.vals;
        rn += 1;
    }
    cw = resumer->frame;
    goto cret;
}

set: {
    bool is_raw = st.kind == vm->kinds.table && mx_obj_get_table(st)->is_plain && mx_obj_get_table(st)->meta == NULL;
    if (is_raw || (mx_obj_is_table(st) && mx_run_set_is_raw(vm, mx_obj_get_table(st), sk))) {
        uint32_t slot = sdesc->slot;
        mx_obj_t err = mx_run_set_raw(vm, mx_obj_get_table(st), sk, sv, &slot);
        sdesc->slot = slot;
        if (mx_obj_is_error(err)) {
            ferr = err;
            frec = mx_run_void_rec(vm, rb, sdesc, ip);
            goto fail;
        }
        MX_DISPATCH();
    }
    crec = mx_run_void_rec(vm, rb, sdesc, ip);
    base = mx_run_reserve(vm, base, rb->frame + 10 + MX_RUN_SLACK);
    cw = (uint32_t)(base - vm->thread->slots) + rb->frame;
    mx_obj_t *args = (mx_obj_t *)(base + rb->frame + 4);
    args[0] = st;
    args[1] = sk;
    args[2] = sv;
    cn = 3;
    mop = MX_OP_SET;
    goto meta;
}

meta: {
    cobj = vm->kinds.ptr[mx_thread_objs(vm->thread, cw + 4)->kind].ops[mop];
    bool is_index = mx_run_is_std_index(vm, mop, cobj);
    bool is_std = !is_index && mx_obj_is_ffi(cobj) && mx_run_std_meta(vm, mop) != NULL && mx_obj_get_ffi(cobj) == mx_run_std_meta(vm, mop);
    if (!vm->is_hooked && (is_index || is_std)) {
        mx_thread_t *th = vm->thread;
        mx_obj_t *margs = mx_thread_objs(th, cw + 4);
        mx_run_meta_call_t mc;
        if (is_index) {
            mc = mx_run_meta_closure(vm, mop, margs);
        } else if (mop == MX_OP_EQ) {
            mc = mx_run_eq_closure(vm, margs[0], margs[1]);
        } else {
            mc = mx_run_arith_closure(vm, mop, margs);
        }
        if (mc.is_call) {
            mx_obj_t *pushed = (mx_obj_t[3]) { mc.self, margs[1], margs[2] };
            uint32_t npushed;
            if (mop == MX_OP_UNM || mop == MX_OP_LEN) {
                pushed[1] = mc.self;
                npushed = 2;
            } else {
                npushed = cn;
            }
            mx_obj_t first = margs[0];
            uint32_t boff = (uint32_t)(base - th->slots);
            mx_version_t *crb = mx_run_push(vm, th, cw, mx_link_make(boff - 2, MX_LINK_LUA), crec, mc.fn, pushed, npushed);
            if (crb == NULL) {
                ferr = mx_error_raw(vm, "stack overflow");
                frec = crec;
                goto fail;
            }
            mx_code_way_t *ways;
            if (is_std && first.kind == vm->kinds.table) {
                ways = mx_run_meta_ways_at(vm, rb, ip);
            } else {
                ways = NULL;
            }
            if (ways != NULL) {
                mx_run_meta_way_note(vm, rb, ways, mop, first, mc.fn, crb->code);
            }
            rb = crb;
            base = th->slots + cw + 2;
            ip = rb->code;
            goto next;
        }
    }
    ctag = MX_LINK_META;
    goto ffi;
}

ffi: {
    mx_thread_t *th = vm->thread;
    uint32_t boff = (uint32_t)(base - th->slots);
    th->slots[cw].bits = mx_link_make(boff - 2, ctag);
    th->slots[cw + 1].bits = (uintptr_t)crec;
    *mx_thread_objs(th, cw + 2) = cobj;
    th->frame = cw;
    th->top = cw + 4 + 2 * cn;
    mx_ffi_t *fn;
    if (cobj.kind == MX_KIND_FFI) {
        fn = mx_obj_get_ffi(cobj);
    } else {
        fn = ((mx_obj_cfn_t *)mx_ref_obj(cobj.val.ref))->fn;
    }
    if (vm->is_hooked && ctag == MX_LINK_C && !vm->pending.is_cont && !mx_run_site_is_prim(crec)) {
        mx_obj_t herr = vm->hooks.debug(vm, th, crec, 1);
        base = th->slots + boff;
        if (mx_obj_is_error(herr)) {
            ferr = herr;
            frec = crec;
            goto fail_c;
        }
    }
    MX_STAT(call_ffi);
    vm->rets.len = 1;
    vm->rets.vals[0] = mx_obj_of_nil();
    vm->pending.is_ok = true;
    vm->no_gc += 1;
    fn(vm, cn, mx_thread_objs(th, cw + 4));
    vm->no_gc -= 1;
    vm->pending.is_ok = false;
    base = th->slots + boff;
    if (vm->pending.is_set) {
        goto pending;
    }
    mx_obj_t first = *mx_thread_objs(th, cw + 4);
    if (mx_obj_is_error(first) && ctag == MX_LINK_C && mx_run_site_is_prim(crec)) {
        ferr = first;
        frec = crec;
        goto fail;
    } else if (mx_obj_is_error(first)) {
        ferr = first;
        frec = crec;
        goto fail_c;
    }
    if (vm->is_hooked && ctag == MX_LINK_C && !mx_run_site_is_prim(crec)) {
        if (th->top < cw + 4 + 2 * vm->rets.len) {
            th->top = cw + 4 + 2 * vm->rets.len;
        }
        mx_vm_rets_push(vm);
        mx_obj_t herr = vm->hooks.debug(vm, th, crec, 2);
        mx_vm_rets_pop(vm);
        base = th->slots + boff;
        if (mx_obj_is_error(herr)) {
            ferr = herr;
            frec = crec;
            goto fail_c;
        }
    }
    mx_obj_t *res = mx_thread_objs(th, cw + 4);
    if (ctag == MX_LINK_PROTECT_C || ctag == MX_LINK_PROTECT_MSGH_C || ctag == MX_LINK_BOTTOM_C) {
        rvals = res;
        rn = vm->rets.len;
        goto cret;
    }
    MX_DELIVER_RESUMED((const mx_resume_t *)th->slots[cw + 1].bits, res, vm->rets.len);
}

cret: {
    mx_val_t *slots = vm->thread->slots;
    mx_link_tag_t tag = mx_link_tag(slots[cw].bits);
    while (tag == MX_LINK_PROTECT_C || tag == MX_LINK_PROTECT_MSGH_C) {
        vm->thread->protects -= 1;
        mx_vm_rets_prepend(vm, mx_obj_of_boolean(true), rvals, rn);
        rvals = vm->rets.vals;
        rn += 1;
        cw = mx_link_caller(slots[cw].bits);
        tag = mx_link_tag(slots[cw].bits);
    }
    if (tag == MX_LINK_BOTTOM_C) {
        goto co_done;
    }
    base = slots + mx_link_caller(slots[cw].bits) + 2;
    MX_DELIVER_RESUMED((const mx_resume_t *)slots[cw + 1].bits, rvals, rn);
}

pending: {
    mx_thread_t *th = vm->thread;
    mx_val_t *slots = th->slots;
    vm->pending.is_set = false;
    const mx_run_pending_t *call = &vm->pending.call;
    const mx_obj_t *pargs = vm->pending.args;
    uint32_t pn = call->nargs;
    uint32_t cur = (uint32_t)(base - slots) - 2;
    crec = (const mx_resume_t *)slots[cw + 1].bits;
    switch (call->kind) {
        case MX_RUN_PENDING_KIND_CALL: {
            if (!mx_obj_is_closure(call->fn)) {
                if (cw + 4 + 2 * pn + MX_RUN_SLACK > th->limit) {
                    ferr = mx_error_raw(vm, "stack overflow");
                    frec = crec;
                    goto fail_c;
                }
                mx_thread_reserve(vm, th, cw + 4 + 2 * pn + MX_RUN_SLACK);
                memmove(mx_thread_objs(th, cw + 4), pargs, sizeof(mx_obj_t) * pn);
                base = th->slots + (base - slots);
                cobj = call->fn;
                cn = pn;
                ctag = mx_link_tag(th->slots[cw].bits);
                goto ffi;
            }
            mx_link_tag_t tag;
            if (mx_link_tag(slots[cw].bits) == MX_LINK_PROTECT_C) {
                tag = MX_LINK_PROTECT;
            } else if (mx_link_tag(slots[cw].bits) == MX_LINK_PROTECT_MSGH_C) {
                tag = MX_LINK_PROTECT_MSGH;
            } else if (mx_link_tag(slots[cw].bits) == MX_LINK_BOTTOM_C) {
                tag = MX_LINK_BOTTOM;
            } else {
                tag = MX_LINK_LUA;
            }
            mx_version_t *crb = mx_run_push(vm, th, cw, mx_link_make(cur, tag), crec, call->fn, pargs, pn);
            if (crb == NULL) {
                ferr = mx_error_raw(vm, "stack overflow");
                frec = crec;
                goto fail_c;
            }
            rb = crb;
            base = th->slots + cw + 2;
            ip = rb->code;
            goto next;
        }
        case MX_RUN_PENDING_KIND_PROTECT:
        case MX_RUN_PENDING_KIND_PROTECT_MSGH:
        case MX_RUN_PENDING_KIND_CALLCC: {
            mx_link_tag_t tag;
            if (call->kind == MX_RUN_PENDING_KIND_PROTECT) {
                tag = MX_LINK_PROTECT;
            } else if (call->kind == MX_RUN_PENDING_KIND_PROTECT_MSGH) {
                tag = MX_LINK_PROTECT_MSGH;
            } else {
                tag = MX_LINK_CALLCC;
            }
            bool is_protect = call->kind != MX_RUN_PENDING_KIND_CALLCC;
            if (is_protect && th->nest + th->protects >= MX_RUN_C_DEPTH) {
                mx_obj_t overflow = mx_error_value(vm, mx_obj_new_string(vm, "C stack overflow"));
                mx_obj_t err;
                if (call->kind == MX_RUN_PENDING_KIND_PROTECT_MSGH) {
                    err = mx_run_msgh(vm, call->extra, overflow);
                } else {
                    err = overflow;
                }
                small[0] = mx_obj_of_boolean(false);
                small[1] = mx_error_payload(err);
                rvals = small;
                rn = 2;
                goto cret;
            }
            *mx_thread_objs(th, cw + 4) = call->extra;
            if (!mx_obj_is_closure(call->fn)) {
                uint32_t q = cw + 6;
                if (q + 4 + 2 * pn + MX_RUN_SLACK > th->limit) {
                    ferr = mx_error_raw(vm, "stack overflow");
                    frec = crec;
                    goto fail_c;
                }
                th->protects += 1;
                mx_thread_reserve(vm, th, q + 4 + 2 * pn + MX_RUN_SLACK);
                memcpy(mx_thread_objs(th, q + 4), pargs, sizeof(mx_obj_t) * pn);
                base = th->slots + cw + 2;
                cw = q;
                crec = NULL;
                cobj = call->fn;
                cn = pn;
                if (tag == MX_LINK_PROTECT) {
                    ctag = MX_LINK_PROTECT_C;
                } else {
                    ctag = MX_LINK_PROTECT_MSGH_C;
                }
                goto ffi;
            }
            mx_version_t *crb = mx_run_push(vm, th, cw + 6, mx_link_make(cw, tag), crec, call->fn, pargs, pn);
            if (crb == NULL) {
                ferr = mx_error_raw(vm, "stack overflow");
                frec = crec;
                goto fail_c;
            }
            if (is_protect) {
                th->protects += 1;
            }
            rb = crb;
            base = th->slots + cw + 8;
            ip = rb->code;
            goto next;
        }
        case MX_RUN_PENDING_KIND_RESUME:
        case MX_RUN_PENDING_KIND_RESUME_WRAP: {
            mx_thread_t *co = call->thread;
            uint32_t nest = th->nest + th->protects + 1;
            if (nest >= MX_RUN_C_DEPTH && call->kind == MX_RUN_PENDING_KIND_RESUME) {
                small[0] = mx_obj_of_boolean(false);
                small[1] = mx_obj_new_string(vm, "C stack overflow");
                rvals = small;
                rn = 2;
                goto cret;
            } else if (nest >= MX_RUN_C_DEPTH) {
                ferr = mx_error_raw(vm, "C stack overflow");
                frec = crec;
                goto fail_c;
            }
            co->nest = nest;
            th->status = MX_THREAD_NORMAL;
            th->top = cw + 4;
            co->resumer = th;
            co->is_c_resumed = false;
            co->token = vm->token_cur;
            if (call->kind == MX_RUN_PENDING_KIND_RESUME) {
                co->shape = MX_THREAD_SHAPE_STATUS;
            } else {
                co->shape = MX_THREAD_SHAPE_WRAP;
            }
            sw_to = co;
            sw_vals = pargs;
            sw_n = pn;
            goto switch_to;
        }
        case MX_RUN_PENDING_KIND_YIELD:
        case MX_RUN_PENDING_KIND_YIELDK: {
            mx_thread_t *co = th;
            uint32_t keep;
            if (call->kind == MX_RUN_PENDING_KIND_YIELDK) {
                keep = 2 * call->kept + 6;
                slots[cw].bits = mx_link_with_extra(slots[cw].bits, call->kept + 1);
            } else {
                keep = 0;
            }
            if (mx_obj_is_truthy(call->extra)) {
                co->status = MX_THREAD_DEAD;
                co->frame = MX_THREAD_NONE;
                co->top = 0;
            } else {
                co->status = MX_THREAD_SUSPENDED;
                co->top = cw + 4 + keep;
            }
            if (co->is_c_resumed) {
                co->resumer = NULL;
                mx_vm_rets_set(vm, pargs, pn);
                result = (mx_run_result_t) { .error = mx_obj_of_nil(), .status = MX_RUN_YIELD };
                goto done;
            }
            mx_thread_t *resumer = co->resumer;
            co->resumer = NULL;
            vm->thread = resumer;
            resumer->status = MX_THREAD_RUNNING;
            if (co->shape == MX_THREAD_SHAPE_STATUS) {
                mx_vm_rets_prepend(vm, mx_obj_of_boolean(true), pargs, pn);
                rvals = vm->rets.vals;
                rn = pn + 1;
            } else {
                rvals = pargs;
                rn = pn;
            }
            cw = resumer->frame;
            goto cret;
        }
        case MX_RUN_PENDING_KIND_CALLK:
        case MX_RUN_PENDING_KIND_PCALLK: {
            uint32_t q = cw + 4 + 2 * call->kept;
            mx_link_tag_t tag;
            if (call->kind == MX_RUN_PENDING_KIND_PCALLK) {
                tag = MX_LINK_K_PROTECT;
            } else {
                tag = MX_LINK_K;
            }
            slots[cw].bits = mx_link_with_extra(slots[cw].bits, call->kept + 1);
            *mx_thread_objs(th, q + 6) = call->extra;
            mx_version_t *crb = mx_run_push(vm, th, q + 8, mx_link_make(cw, tag), NULL, call->fn, pargs, pn);
            if (crb == NULL) {
                ferr = mx_error_raw(vm, "stack overflow");
                frec = crec;
                goto fail_c;
            }
            if (tag == MX_LINK_K_PROTECT) {
                th->protects += 1;
            }
            rb = crb;
            base = th->slots + q + 10;
            ip = rb->code;
            goto next;
        }
        case MX_RUN_PENDING_KIND_KJUMP: {
            uint32_t p = (uint32_t)mx_obj_get_int(call->extra);
            uint32_t w = mx_link_caller(slots[p].bits);
            const mx_resume_t *rec = (const mx_resume_t *)slots[p + 1].bits;
            for (uint32_t q = th->frame; q != p; q = mx_link_caller(slots[q].bits)) {
                mx_link_tag_t t = mx_link_tag(slots[q].bits);
                if (t == MX_LINK_PROTECT || t == MX_LINK_PROTECT_MSGH || t == MX_LINK_PROTECT_C || t == MX_LINK_PROTECT_MSGH_C || t == MX_LINK_K_PROTECT) {
                    th->protects -= 1;
                }
            }
            mx_thread_close_upvals(vm, th, p + 2);
            th->frame = w;
            th->top = p;
            mx_vm_rets_set(vm, pargs, pn);
            mx_vm_rets_push(vm);
            mx_obj_t err = vm->hooks.tbc_unwind(vm, th, p, mx_obj_of_nil());
            mx_vm_rets_pop(vm);
            if (mx_obj_is_error(err)) {
                ferr = err;
                frec = rec;
                goto fail_c;
            }
            cw = w;
            rvals = vm->rets.vals;
            rn = vm->rets.len;
            goto cret;
        }
        default: {
            ferr = mx_error_raw(vm, "internal error: bad pending call");
            frec = NULL;
            goto fail_c;
        }
    }
}

switch_to: {
    mx_thread_t *co = sw_to;
    vm->thread = co;
    co->status = MX_THREAD_RUNNING;
    if (co->frame != MX_THREAD_NONE) {
        cw = co->frame;
        if (vm->is_hooked && mx_link_tag(co->slots[cw].bits) == MX_LINK_C) {
            mx_vm_rets_set(vm, sw_vals, sw_n);
            mx_vm_rets_push(vm);
            mx_obj_t herr = vm->hooks.debug(vm, co, (const mx_resume_t *)co->slots[cw + 1].bits, 2);
            mx_vm_rets_pop(vm);
            if (mx_obj_is_error(herr)) {
                ferr = herr;
                frec = (const mx_resume_t *)co->slots[cw + 1].bits;
                goto fail_c;
            }
            sw_vals = vm->rets.vals;
        }
        rvals = sw_vals;
        rn = sw_n;
        if (mx_link_tag(co->slots[cw].bits) == MX_LINK_C && mx_link_extra(co->slots[cw].bits) != 0) {
            kstatus = MX_RUN_YIELD;
            goto kcont;
        }
        goto cret;
    }
    co->protects = 0;
    mx_thread_reserve(vm, co, 6 + 2 * sw_n + MX_RUN_SLACK);
    *mx_thread_objs(co, 0) = mx_obj_of_nil();
    if (!mx_obj_is_closure(co->entry_fn)) {
        memcpy(mx_thread_objs(co, 6), sw_vals, sizeof(mx_obj_t) * sw_n);
        base = co->slots + 1;
        cw = 2;
        crec = NULL;
        cobj = co->entry_fn;
        cn = sw_n;
        ctag = MX_LINK_BOTTOM_C;
        goto ffi;
    }
    rb = mx_run_push(vm, co, 2, mx_link_make(MX_THREAD_NONE, MX_LINK_BOTTOM), NULL, co->entry_fn, sw_vals, sw_n);
    base = co->slots + 4;
    ip = rb->code;
    goto next;
}

fail: {
    mx_thread_t *th = vm->thread;
    base = mx_run_reserve(vm, base, rb->frame + 2 + MX_RUN_SLACK);
    uint32_t boff = (uint32_t)(base - th->slots);
    uint32_t w = boff + rb->frame;
    th->slots[w].bits = mx_link_make(boff - 2, MX_LINK_HOOK);
    th->slots[w + 1].bits = (uintptr_t)frec;
    th->frame = w;
    th->top = w + 2;
    goto fail_c;
}

fail_c: {
    mx_thread_t *th = vm->thread;
    mx_val_t *slots = th->slots;
    mx_error_t *e = mx_obj_get_error(ferr);
    if (e->is_raw && frec != NULL) {
        mx_location_range_t range = mx_resume_range(frec);
        mx_error_locate(vm, e, &range);
    } else if (e->is_raw) {
        mx_error_locate(vm, e, NULL);
    }
    uint32_t p = th->frame;
    mx_link_tag_t tag = mx_link_tag(slots[p].bits);
    while (tag != MX_LINK_ENTRY && tag != MX_LINK_BOTTOM && tag != MX_LINK_BOTTOM_C
        && (th->is_closing || (tag != MX_LINK_PROTECT && tag != MX_LINK_PROTECT_MSGH && tag != MX_LINK_PROTECT_C && tag != MX_LINK_PROTECT_MSGH_C && tag != MX_LINK_K_PROTECT))) {
        p = mx_link_caller(slots[p].bits);
        tag = mx_link_tag(slots[p].bits);
    }
    if (tag == MX_LINK_BOTTOM || tag == MX_LINK_BOTTOM_C) {
        goto co_fail;
    } else if (th->is_closing) {
        result = (mx_run_result_t) { .error = ferr, .status = MX_RUN_ERROR };
        goto done;
    } else if (tag != MX_LINK_ENTRY) {
        th->protects -= 1;
    }
    mx_obj_t handler = *mx_thread_objs(th, p - 2);
    bool has_msgh = tag == MX_LINK_PROTECT_MSGH || tag == MX_LINK_PROTECT_MSGH_C || ((tag == MX_LINK_ENTRY || tag == MX_LINK_K_PROTECT) && !mx_obj_is_nil(handler));
    if (!e->is_handled && has_msgh) {
        ferr = mx_run_msgh(vm, handler, ferr);
    }
    uintptr_t link = th->slots[p].bits;
    mx_thread_close_upvals(vm, th, p + 2);
    th->frame = mx_link_caller(link);
    th->top = p;
    mx_vm_hold(vm, ferr);
    ferr = vm->hooks.tbc_unwind(vm, th, p, ferr);
    mx_vm_release(vm);
    if (tag == MX_LINK_ENTRY) {
        result = (mx_run_result_t) { .error = ferr, .status = MX_RUN_ERROR };
        goto done;
    } else if (tag == MX_LINK_K_PROTECT) {
        small[0] = mx_error_payload(ferr);
        cw = mx_link_caller(link);
        rvals = small;
        rn = 1;
        kstatus = MX_RUN_ERROR;
        goto kcont;
    }
    small[0] = mx_obj_of_boolean(false);
    small[1] = mx_error_payload(ferr);
    cw = mx_link_caller(link);
    rvals = small;
    rn = 2;
    goto cret;
}

kcont: {
    mx_thread_t *th = vm->thread;
    uint32_t kept = mx_link_extra(th->slots[cw].bits) - 1;
    uint32_t q = cw + 4 + 2 * kept;
    mx_thread_reserve(vm, th, q + 2 * rn + MX_RUN_SLACK);
    for (uint32_t i = 0; i < 3; i++) {
        vm->pending.cont[i] = *mx_thread_objs(th, q + 2 * i);
    }
    memmove(mx_thread_objs(th, q), rvals, sizeof(mx_obj_t) * rn);
    uintptr_t link = mx_link_with_extra(th->slots[cw].bits, 0);
    th->slots[cw].bits = link;
    vm->pending.cont_nvals = rn;
    vm->pending.cont_status = kstatus;
    vm->pending.is_cont = true;
    cobj = *mx_thread_objs(th, cw + 2);
    cn = kept + rn;
    crec = (const mx_resume_t *)th->slots[cw + 1].bits;
    ctag = mx_link_tag(link);
    base = th->slots + (uint32_t)(mx_link_caller(link) + 2);
    goto ffi;
}

co_fail: {
    mx_thread_t *co = vm->thread;
    if (co->is_closing) {
        co->is_closing = false;
        mx_obj_t err = vm->hooks.tbc_unwind(vm, co, 0, mx_obj_of_nil());
        mx_thread_close_upvals(vm, co, 0);
        if (!mx_obj_is_error(err)) {
            rvals = small;
            rn = 0;
            goto co_done;
        }
        ferr = err;
    }
    co->status = MX_THREAD_DEAD;
    co->is_failed = true;
    co->failure = ferr;
    mx_thread_t *resumer = co->resumer;
    co->resumer = NULL;
    if (co->is_c_resumed) {
        result = (mx_run_result_t) { .error = ferr, .status = MX_RUN_ERROR };
        goto done;
    }
    vm->thread = resumer;
    resumer->status = MX_THREAD_RUNNING;
    const mx_resume_t *rec = (const mx_resume_t *)resumer->slots[resumer->frame + 1].bits;
    if (co->shape == MX_THREAD_SHAPE_STATUS) {
        small[0] = mx_obj_of_boolean(false);
        small[1] = mx_error_payload(ferr);
        cw = resumer->frame;
        rvals = small;
        rn = 2;
        goto cret;
    }
    mx_vm_hold(vm, ferr);
    mx_obj_t closed = vm->hooks.tbc_unwind(vm, co, 0, ferr);
    mx_vm_release(vm);
    ferr = mx_run_wrap_error(vm, rec, closed);
    frec = rec;
    goto fail_c;
}

done:
    return result;
}


#include "table.h"
#include "obj.h"
#include "string.h"
#include "../vm/gc.h"

mx_obj_table_t *mx_table_new(mx_t *vm) {
    return mx_table_init(vm, MX_TABLE_INLINE_ARRAY);
}

mx_obj_table_t *mx_table_new_short(mx_t *vm) {
    return mx_table_init(vm, 0);
}

mx_obj_table_t *mx_table_new_snug(mx_t *vm) {
    mx_obj_table_t *ret = mx_gc_alloc(vm, mx_table_snug_bytes());
    memset(ret, 0, mx_table_snug_bytes());
    ret->head.kind = vm->kinds.table;
    ret->head.is_container = true;
    ret->is_plain = true;
    ret->has_inline_hash = true;
    ret->entries = ret->inline_entries;
    return ret;
}

mx_obj_table_t *mx_table_new_sized(mx_t *vm, uint32_t narray, uint32_t nhash) {
    if (mx_table_is_snug(narray, nhash)) {
        return mx_table_new_snug(vm);
    } else {
        mx_obj_table_t *tbl;
        if (narray >= 1 && narray <= MX_TABLE_INLINE_ARRAY) {
            tbl = mx_table_init(vm, narray);
            tbl->slots = tbl->inline_array;
            tbl->akind = MX_KIND_MIXED;
            tbl->array_cap = narray;
        } else {
            tbl = mx_table_init(vm, 0);
            if (narray != 0) {
                mx_table_array_reserve(vm, tbl, narray);
            }
        }
        if (nhash != 0) {
            mx_table_hash_reserve(vm, tbl, nhash);
        }
        return tbl;
    }
}

mx_obj_table_t *mx_table_new_pack(mx_t *vm, const mx_obj_t *src, uint32_t count, bool has_n) {
    mx_obj_table_t *pack;
    if (count >= 1 && count <= MX_TABLE_INLINE_ARRAY) {
        pack = mx_table_new(vm);
    } else {
        pack = mx_table_new_short(vm);
    }
    if (count > 0) {
        mx_obj_t *arr;
        if (count <= MX_TABLE_INLINE_ARRAY) {
            arr = pack->inline_array;
            pack->array_cap = MX_TABLE_INLINE_ARRAY;
        } else {
            arr = mx_gc_pool_alloc(vm, sizeof(mx_obj_t) * count);
            mx_gc_note_bytes(vm, sizeof(mx_obj_t) * count);
            mx_gc_note_final_owned(&pack->head);
            pack->array_cap = count;
        }
        for (uint32_t i = 0; i < count; i++) {
            arr[i] = src[i];
        }
        pack->slots = arr;
        pack->akind = MX_KIND_MIXED;
        pack->array_len = count;
        uint32_t border = count;
        while (border > 0 && mx_obj_is_nil(arr[border - 1])) {
            border -= 1;
        }
        pack->len = border;
    }
    if (!has_n) {
        return pack;
    }
    mx_obj_t nkey = vm->char_strs[(uint8_t)'n'];
    if (nkey.kind == MX_KIND_NIL) {
        nkey = mx_obj_intern_strn(vm, "n", 1);
        vm->char_strs[(uint8_t)'n'] = nkey;
    }
    mx_table_hash_set(vm, pack, nkey, mx_obj_of_int((int64_t)count));
    return pack;
}

uint32_t mx_table_key_hash(mx_obj_t key) {
    if (mx_obj_is_int(key)) {
        return mx_table_hash_bits((uint64_t)mx_obj_get_int(key));
    } else if (mx_obj_is_float(key)) {
        double n = mx_obj_get_float(key);
        if (mx_obj_float_fits_int(n) && floor(n) == n) {
            return mx_table_hash_bits((uint64_t)(int64_t)n);
        } else {
            return mx_table_hash_bits(key.val.bits ^ (key.val.bits >> 32));
        }
    } else if (mx_obj_is_string(key)) {
        return mx_str_content_hash(mx_obj_get_string(key));
    } else if (mx_obj_is_boolean(key)) {
        return UINT32_MAX - (uint32_t)mx_obj_get_boolean(key);
    } else {
        return (uint32_t)(size_t)mx_ref_obj(key.val.ref) >> MX_TABLE_HASH_PTR_SHIFT;
    }
}

bool mx_table_key_eq(mx_obj_t a, mx_obj_t b) {
    if (mx_obj_is_number(a) && mx_obj_is_number(b)) {
        return mx_obj_num_eq(a, b);
    } else if (a.kind != b.kind) {
        return false;
    } else if (mx_obj_is_string(a)) {
        mx_str_t *b1 = mx_obj_get_string(a);
        mx_str_t *b2 = mx_obj_get_string(b);
        if (b1 == b2) {
            return true;
        } else if (b1->hash != 0 && b2->hash != 0 && b1->hash != b2->hash) {
            return false;
        } else {
            return b1->len == b2->len && memcmp(b1->buf, b2->buf, b1->len) == 0;
        }
    } else {
        return a.val.bits == b.val.bits;
    }
}

mx_obj_t mx_table_get(mx_obj_table_t *tbl, mx_obj_t key) {
    return mx_table_get_inline(tbl, key);
}

mx_obj_t mx_table_get_slow(mx_obj_table_t *tbl, mx_obj_t key) {
    if (mx_obj_is_int(key)) {
        int64_t i = mx_obj_get_int(key);
        if (1 <= i && i <= (int64_t)tbl->array_len) {
            return mx_table_at(tbl, (size_t)(i - 1));
        }
    } else if (mx_obj_is_float(key)) {
        double f = mx_obj_get_float(key);
        if (1 <= f && f <= (double)tbl->array_len) {
            uint32_t i = (uint32_t)f;
            if ((double)i == f) {
                return mx_table_at(tbl, i - 1);
            }
        }
    }
    if (tbl->used == 0) {
        return mx_obj_of_nil();
    }
    size_t len = mx_table_hash_cap(tbl);
    size_t mask = len - 1;
    if (mx_obj_is_string(key)) {
        mx_str_t *kb = mx_obj_get_string(key);
        uint32_t hash;
        if (kb->hash == 0) {
            hash = mx_table_key_hash(key);
        } else {
            hash = kb->hash;
        }
        size_t look = hash & mask;
        for (size_t probe = 0; probe < len; probe++) {
            const mx_table_entry_t *e = &tbl->entries[look];
            if (e->key_kind == MX_KIND_NIL) {
                return mx_obj_of_nil();
            } else if (e->key_kind == MX_KIND_STRING && e->hash == hash) {
                if (e->key.bits == key.val.bits) {
                    return mx_table_entry_val(e);
                }
                mx_str_t *fb = mx_obj_get_string(mx_table_entry_key(e));
                if (fb->len == kb->len && memcmp(fb->buf, kb->buf, kb->len) == 0) {
                    return mx_table_entry_val(e);
                }
            }
            look = (look + 1) & mask;
        }
        return mx_obj_of_nil();
    } else {
        uint32_t hash = mx_table_key_hash(key);
        size_t look = hash & mask;
        for (size_t probe = 0; probe < len; probe++) {
            const mx_table_entry_t *e = &tbl->entries[look];
            if (e->key_kind == MX_KIND_NIL) {
                return mx_obj_of_nil();
            } else if (e->hash == hash && ((e->key_kind == key.kind && e->key.bits == key.val.bits) || mx_table_key_eq(key, mx_table_entry_key(e)))) {
                return mx_table_entry_val(e);
            }
            look = (look + 1) & mask;
        }
        return mx_obj_of_nil();
    }
}

mx_table_slot_t mx_table_get_string_slot(mx_obj_table_t *tbl, mx_obj_t key) {
    const mx_str_t *kb = (const mx_str_t *)mx_ref_obj(key.val.ref);
    uint32_t hash = kb->hash;
    if (tbl->entries == NULL || kb->is_rope || hash == 0) {
        return mx_table_get_string_slot_slow(tbl, key);
    } else {
        size_t mask = mx_table_hash_cap(tbl) - 1;
        size_t look = hash & mask;
        for (size_t probe = 0; probe <= mask; probe++) {
            const mx_table_entry_t *e = &tbl->entries[look];
            if (e->key_kind == MX_KIND_NIL) {
                return (mx_table_slot_t) { .value = mx_obj_of_nil(), .slot = -1 };
            } else if (e->key_kind == MX_KIND_STRING && e->hash == hash && e->key.bits == key.val.bits) {
                return (mx_table_slot_t) { .value = mx_table_entry_val(e), .slot = (int32_t)look };
            } else if (e->key_kind == MX_KIND_STRING && e->hash == hash) {
                return mx_table_get_string_slot_slow(tbl, key);
            }
            look = (look + 1) & mask;
        }
        return (mx_table_slot_t) { .value = mx_obj_of_nil(), .slot = -1 };
    }
}

mx_table_slot_t mx_table_get_string_slot_slow(mx_obj_table_t *tbl, mx_obj_t key) {
    if (tbl->used == 0 || tbl->entries == NULL) {
        return (mx_table_slot_t) { .value = mx_obj_of_nil(), .slot = -1 };
    }
    size_t len = mx_table_hash_cap(tbl);
    size_t mask = len - 1;
    mx_str_t *kb = mx_obj_get_string(key);
    uint32_t hash;
    if (kb->hash == 0) {
        hash = mx_table_key_hash(key);
    } else {
        hash = kb->hash;
    }
    size_t look = hash & mask;
    for (size_t probe = 0; probe < len; probe++) {
        const mx_table_entry_t *e = &tbl->entries[look];
        if (e->key_kind == MX_KIND_NIL) {
            return (mx_table_slot_t) { .value = mx_obj_of_nil(), .slot = -1 };
        } else if (e->key_kind == MX_KIND_STRING && e->hash == hash) {
            if (e->key.bits == key.val.bits) {
                return (mx_table_slot_t) { .value = mx_table_entry_val(e), .slot = (int32_t)look };
            } else {
                mx_str_t *fb = mx_obj_get_string(mx_table_entry_key(e));
                if (fb->len == kb->len && memcmp(fb->buf, kb->buf, kb->len) == 0) {
                    return (mx_table_slot_t) { .value = mx_table_entry_val(e), .slot = (int32_t)look };
                }
            }
        }
        look = (look + 1) & mask;
    }
    return (mx_table_slot_t) { .value = mx_obj_of_nil(), .slot = -1 };
}

int32_t mx_table_hash_slot(mx_obj_table_t *tbl, mx_obj_t key) {
    if (tbl->used == 0 || tbl->entries == NULL) {
        return -1;
    }
    size_t len = mx_table_hash_cap(tbl);
    size_t mask = len - 1;
    uint32_t hash = mx_table_key_hash(key);
    size_t look = hash & mask;
    for (size_t probe = 0; probe < len; probe++) {
        const mx_table_entry_t *e = &tbl->entries[look];
        if (e->key_kind == MX_KIND_NIL) {
            return -1;
        } else if (e->hash == hash && mx_table_key_eq(key, mx_table_entry_key(e))) {
            return (int32_t)look;
        }
        look = (look + 1) & mask;
    }
    return -1;
}

mx_table_entry_t *mx_table_entries_new(mx_t *vm, uint8_t size) {
    size_t count = mx_table_hash_cap_of(size);
    mx_table_entry_t *entries = mx_gc_pool_alloc(vm, sizeof(mx_table_entry_t) * count);
    memset(entries, 0, sizeof(mx_table_entry_t) * count);
    mx_gc_note_bytes(vm, sizeof(mx_table_entry_t) * count);
    return entries;
}

void mx_table_entries_free(mx_t *vm, const mx_obj_table_t *tbl) {
    if (tbl->entries != tbl->inline_entries) {
        mx_gc_pool_free(vm, tbl->entries, sizeof(mx_table_entry_t) * mx_table_hash_cap(tbl));
    }
}

void mx_table_hash_reserve(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t count) {
    if (tbl->entries == NULL) {
        uint8_t nsize = 0;
        bool fits = false;
        while (!fits) {
            size_t cap = mx_table_hash_cap_of(nsize);
            size_t allowed;
            if (cap <= MX_TABLE_HASH_MIN_CAP) {
                allowed = cap;
            } else {
                allowed = cap * MX_TABLE_LOAD_NUM / MX_TABLE_LOAD_DEN;
            }
            fits = allowed >= (size_t)count;
            if (!fits) {
                nsize += 1;
            }
        }
        tbl->size = nsize;
        tbl->entries = mx_table_entries_new(vm, nsize);
        mx_gc_note_final_owned(&tbl->head);
    }
}

void mx_table_hash_grow(mx_t *vm, mx_obj_table_t *restrict tbl) {
    size_t olen = mx_table_hash_cap(tbl);
    size_t live = 0;
    for (size_t i = 0; i < olen; i++) {
        if (tbl->entries[i].key_kind != MX_KIND_NIL && tbl->entries[i].val_kind != MX_KIND_NIL) {
            live += 1;
        }
    }
    uint8_t nsize = 0;
    while (mx_table_hash_cap_of(nsize) < live * 2) {
        nsize += 1;
    }
    if (live == 0 && nsize == tbl->size) {
        memset(tbl->entries, 0, sizeof(mx_table_entry_t) * olen);
        tbl->used = 0;
        return;
    }
    size_t nlen = mx_table_hash_cap_of(nsize);
    mx_table_entry_t *nentries = mx_table_entries_new(vm, nsize);
    uint32_t used = 0;
    for (size_t i = 0; i < olen; i++) {
        const mx_table_entry_t *e = &tbl->entries[i];
        if (e->key_kind != MX_KIND_NIL && e->val_kind != MX_KIND_NIL) {
            size_t look = e->hash & (nlen - 1);
            while (nentries[look].key_kind != MX_KIND_NIL) {
                look = (look + 1) & (nlen - 1);
            }
            nentries[look] = *e;
            used += 1;
        }
    }
    mx_table_entries_free(vm, tbl);
    mx_gc_note_final(vm, &tbl->head);
    tbl->entries = nentries;
    tbl->size = nsize;
    tbl->used = used;
}

void mx_table_extend_len(mx_obj_table_t *restrict tbl, uint32_t from) {
    uint32_t next = from;
    if (mx_table_is_mixed(tbl)) {
        const mx_obj_t *objs = mx_table_objs(tbl);
        while (next < tbl->array_len && !mx_obj_is_nil(objs[next])) {
            next += 1;
        }
    } else if (next < tbl->array_len) {
        next = tbl->array_len;
    }
    if (next == tbl->array_len) {
        while (!mx_obj_is_nil(mx_table_get(tbl, mx_obj_of_int((int64_t)next + 1)))) {
            next += 1;
        }
    }
    tbl->len = next;
}

int32_t mx_table_hash_set(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t raw, mx_obj_t value) {
    mx_obj_int_t as_int = mx_obj_to_int(raw);
    mx_obj_t key;
    if (mx_obj_is_float(raw) && as_int.is_int) {
        key = mx_obj_of_int(as_int.value);
    } else {
        key = raw;
    }
    if (tbl->entries == NULL) {
        if (mx_obj_is_nil(value)) {
            return -1;
        }
        tbl->entries = mx_table_entries_new(vm, tbl->size);
        mx_gc_note_final_owned(&tbl->head);
    }
    if (mx_gc_kind_is_ref(vm, key.kind) || mx_gc_kind_is_ref(vm, value.kind)) {
        mx_gc_write_barrier(vm, tbl, value);
    }
    size_t len = mx_table_hash_cap(tbl);
    uint32_t hash;
    if (key.kind == MX_KIND_STRING && !((mx_str_t *)mx_ref_obj(key.val.ref))->is_rope && ((mx_str_t *)mx_ref_obj(key.val.ref))->hash != 0) {
        hash = ((mx_str_t *)mx_ref_obj(key.val.ref))->hash;
    } else {
        hash = mx_table_key_hash(key);
    }
    size_t first_look = hash & (len - 1);
    size_t look = first_look;
    for (size_t i = 0; i < len; i++) {
        mx_table_entry_t *e = &tbl->entries[look];
        mx_obj_t table_key = mx_table_entry_key(e);
        if (mx_obj_is_nil(table_key)) {
            break;
        }
        if (e->hash == hash && ((table_key.kind == key.kind && table_key.val.bits == key.val.bits) || mx_table_key_eq(key, table_key))) {
            bool was_dead = e->val_kind == MX_KIND_NIL;
            if (mx_obj_is_nil(value)) {
                if (mx_obj_is_number(key)) {
                    double f = mx_obj_get_number(key);
                    if (1 <= f && f <= tbl->len) {
                        uint32_t at = (uint32_t)f;
                        if ((double)at == f) {
                            tbl->len = at - 1;
                        }
                    }
                }
            }
            mx_table_entry_set_val(e, value);
            if (mx_obj_is_nil(value) && !was_dead) {
                size_t next_look = (look + 1) & (len - 1);
                if (look == first_look && tbl->entries[next_look].key_kind == MX_KIND_NIL) {
                    mx_table_entry_set_key(e, mx_obj_of_nil(), 0);
                    tbl->used -= 1;
                }
            }
            if (was_dead && !mx_obj_is_nil(value)) {
                int32_t next = tbl->len + 1;
                if (mx_obj_is_number(key) && mx_obj_get_number(key) == next) {
                    mx_table_extend_len(tbl, (uint32_t)next);
                }
            }
            return (int32_t)look;
        }
        look = (look + 1) & (len - 1);
    }
    size_t slot;
    if (mx_obj_is_nil(value)) {
        return -1;
    } else if (((tbl->used + 1) * MX_TABLE_LOAD_DEN > len * MX_TABLE_LOAD_NUM
            && len > MX_TABLE_HASH_MIN_CAP)
        || tbl->entries[look].key_kind != MX_KIND_NIL) {
        mx_table_hash_grow(vm, tbl);
        size_t cap = mx_table_hash_cap(tbl);
        size_t at = hash & (cap - 1);
        while (tbl->entries[at].key_kind != MX_KIND_NIL) {
            at = (at + 1) & (cap - 1);
        }
        slot = at;
    } else {
        slot = look;
    }
    if (key.kind == MX_KIND_CLOSURE || key.kind >= MX_KIND_FIRST_DATA) {
        mx_gc_note_ident_key(vm, mx_ref_obj(key.val.ref));
    }
    if (mx_obj_is_int(key)) {
        tbl->has_int_hash = true;
    }
    tbl->used += 1;
    mx_table_entry_set_key(&tbl->entries[slot], key, hash);
    mx_table_entry_set_val(&tbl->entries[slot], value);
    int32_t next = tbl->len + 1;
    if (mx_obj_is_number(key) && mx_obj_get_number(key) == next) {
        mx_table_extend_len(tbl, (uint32_t)next);
    }
    return (int32_t)slot;
}

mx_table_steal_t mx_table_hash_steal(mx_obj_table_t *restrict tbl, uint32_t key) {
    if (tbl->used == 0 || !tbl->has_int_hash) {
        return (mx_table_steal_t) { .value = mx_obj_of_nil(), .is_stolen = false };
    }
    mx_obj_t boxed = mx_obj_of_int((int64_t)key);
    size_t len = mx_table_hash_cap(tbl);
    size_t look = mx_table_key_hash(boxed) & (len - 1);
    for (size_t i = 0; i < len; i++) {
        mx_table_entry_t *e = &tbl->entries[look];
        mx_obj_t table_key = mx_table_entry_key(e);
        if (mx_obj_is_nil(table_key)) {
            break;
        } else if (mx_table_key_eq(boxed, table_key)) {
            if (e->val_kind == MX_KIND_NIL) {
                break;
            } else {
                mx_obj_t got = mx_table_entry_val(e);
                mx_table_entry_set_val(e, mx_obj_of_nil());
                return (mx_table_steal_t) { .value = got, .is_stolen = true };
            }
        }
        look = (look + 1) & (len - 1);
    }
    return (mx_table_steal_t) { .value = mx_obj_of_nil(), .is_stolen = false };
}

mx_kind_t mx_table_uniform(const mx_obj_table_t *tbl) {
    const mx_obj_t *objs = mx_table_objs(tbl);
    if (tbl->array_len == 0) {
        return MX_KIND_NIL;
    } else {
        mx_kind_t kind = objs[0].kind;
        for (uint32_t i = 1; i < tbl->array_len; i++) {
            if (objs[i].kind != kind) {
                return MX_KIND_NIL;
            }
        }
        return kind;
    }
}

void mx_table_array_grow(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t cap, mx_kind_t kind) {
    bool is_heap = tbl->slots != NULL && tbl->slots != tbl->inline_array;
    bool is_typed = !mx_table_is_mixed(tbl);
    bool can_type = !tbl->is_weak && tbl->array_cap <= MX_TABLE_INLINE_ARRAY && cap > MX_TABLE_INLINE_ARRAY;
    if (tbl->array_cap != 0 && !is_typed && can_type) {
        mx_kind_t have = mx_table_uniform(tbl);
        is_typed = have != MX_KIND_NIL && (kind == MX_KIND_NIL || kind == have);
        if (is_typed) {
            const mx_obj_t *objs = mx_table_objs(tbl);
            mx_val_t *vals = mx_gc_pool_alloc(vm, sizeof(mx_val_t) * cap);
            for (uint32_t i = 0; i < tbl->array_len; i++) {
                vals[i] = objs[i].val;
            }
            if (is_heap) {
                mx_gc_pool_free(vm, tbl->slots, sizeof(mx_obj_t) * tbl->array_cap);
            }
            mx_gc_note_bytes(vm, sizeof(mx_val_t) * cap);
            mx_gc_note_final_owned(&tbl->head);
            tbl->slots = vals;
            tbl->akind = have;
            tbl->array_cap = cap;
            return;
        }
    } else if (tbl->array_cap == 0) {
        is_typed = can_type;
        if (is_typed) {
            tbl->akind = MX_KIND_NIL;
        } else {
            tbl->akind = MX_KIND_MIXED;
        }
    }
    size_t width = mx_table_width(tbl->akind);
    mx_gc_note_bytes(vm, width * cap);
    if (is_heap) {
        tbl->slots = mx_gc_pool_realloc(vm, tbl->slots, width * tbl->array_cap, width * cap);
    } else {
        void *slots = mx_gc_pool_alloc(vm, width * cap);
        if (tbl->slots != NULL) {
            memcpy(slots, tbl->slots, width * tbl->array_len);
        }
        mx_gc_note_final_owned(&tbl->head);
        tbl->slots = slots;
    }
    tbl->array_cap = cap;
}

void mx_table_make_mixed(mx_t *vm, mx_obj_table_t *restrict tbl, mx_kind_t cand) {
    mx_kind_t kind = tbl->akind;
    uint32_t cap = tbl->array_cap;
    if (cap != 0) {
        mx_obj_t *objs = mx_gc_pool_realloc(vm, tbl->slots, sizeof(mx_val_t) * cap, sizeof(mx_obj_t) * cap);
        const mx_val_t *vals = (const mx_val_t *)objs;
        for (uint32_t i = tbl->array_len; i > 0; i--) {
            mx_val_t val = vals[i - 1];
            objs[i - 1] = (mx_obj_t) { .kind = kind, .val = val };
        }
        tbl->slots = objs;
    }
    if (cand == MX_KIND_NIL || tbl->head.kind != vm->kinds.table || tbl->array_len == 0) {
        tbl->akind = MX_KIND_MIXED;
    } else {
        tbl->akind = MX_TABLE_TRACK | cand;
        tbl->left = tbl->array_len;
    }
}

void mx_table_retype(mx_t *vm, mx_obj_table_t *restrict tbl) {
    mx_kind_t cand = tbl->akind & (mx_kind_t)~MX_TABLE_TRACK;
    bool is_heap = tbl->slots != tbl->inline_array && tbl->array_cap > MX_TABLE_INLINE_ARRAY;
    if (is_heap && !tbl->is_weak && tbl->head.kind == vm->kinds.table && mx_table_uniform(tbl) == cand) {
        const mx_obj_t *objs = mx_table_objs(tbl);
        mx_val_t *vals = mx_table_vals(tbl);
        for (uint32_t i = 0; i < tbl->array_len; i++) {
            mx_val_t val = objs[i].val;
            vals[i] = val;
        }
        tbl->akind = cand;
        tbl->array_cap *= 2;
    } else {
        tbl->akind = MX_KIND_MIXED;
    }
}

void mx_table_put(mx_t *vm, mx_obj_table_t *restrict tbl, size_t i, mx_obj_t value) {
    mx_kind_t akind = tbl->akind;
    if (akind == value.kind) {
        mx_table_vals(tbl)[i] = value.val;
    } else if (akind == MX_KIND_MIXED) {
        mx_table_objs(tbl)[i] = value;
    } else if (akind < MX_TABLE_TRACK) {
        mx_table_make_mixed(vm, tbl, value.kind);
        mx_table_put(vm, tbl, i, value);
    } else {
        mx_obj_t *slot = &mx_table_objs(tbl)[i];
        mx_kind_t cand = akind & (mx_kind_t)~MX_TABLE_TRACK;
        mx_kind_t old = slot->kind;
        *slot = value;
        if (value.kind == cand && old != cand && tbl->left <= 1) {
            mx_table_retype(vm, tbl);
        } else if (value.kind == cand && old != cand) {
            tbl->left -= 1;
        } else if (value.kind != old) {
            tbl->akind = MX_KIND_MIXED;
        }
    }
}

void mx_table_array_push(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t value) {
    mx_gc_write_barrier(vm, tbl, value);
    if (tbl->array_len == tbl->array_cap) {
        if (tbl->array_cap == 0 && tbl->icap == 0) {
            mx_table_array_grow(vm, tbl, MX_TABLE_INLINE_ARRAY, value.kind);
        } else if (tbl->array_cap == 0) {
            tbl->slots = tbl->inline_array;
            tbl->akind = MX_KIND_MIXED;
            tbl->array_cap = tbl->icap;
        } else {
            uint32_t ncap = 1;
            while (ncap < tbl->array_cap * 2) {
                ncap <<= 1;
            }
            mx_table_array_grow(vm, tbl, ncap, value.kind);
        }
    }
    mx_table_array_append(vm, tbl, value);
}

void mx_table_array_append(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t value) {
    mx_kind_t akind = tbl->akind;
    bool is_blank = akind < MX_TABLE_TRACK && tbl->array_len == 0;
    if (value.kind != MX_KIND_NIL && (akind == value.kind || is_blank)) {
        tbl->akind = value.kind;
        mx_table_vals(tbl)[tbl->array_len] = value.val;
    } else {
        if (akind < MX_TABLE_TRACK) {
            mx_table_make_mixed(vm, tbl, MX_KIND_NIL);
        } else if (akind != MX_KIND_MIXED && akind != (MX_TABLE_TRACK | value.kind)) {
            tbl->akind = MX_KIND_MIXED;
        }
        mx_table_objs(tbl)[tbl->array_len] = value;
    }
    tbl->array_len += 1;
}

void mx_table_array_free(mx_t *vm, mx_obj_table_t *tbl) {
    mx_gc_pool_free(vm, tbl->slots, mx_table_width(tbl->akind) * tbl->array_cap);
}

void mx_table_array_reserve(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t cap) {
    bool have = cap <= tbl->array_cap;
    if (!have && cap <= tbl->icap && tbl->array_cap == 0) {
        tbl->slots = tbl->inline_array;
        tbl->akind = MX_KIND_MIXED;
        tbl->array_cap = tbl->icap;
    } else if (!have) {
        mx_table_array_grow(vm, tbl, cap, MX_KIND_NIL);
    }
}

void mx_table_set(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t key, mx_obj_t value) {
    mx_obj_int_t idx = mx_obj_to_int(key);
    if (idx.is_int && 1 <= idx.value && idx.value <= (int64_t)tbl->array_len) {
        mx_gc_write_barrier(vm, tbl, value);
        uint32_t i = (uint32_t)idx.value;
        bool was_nil = mx_table_kind_at(tbl, i - 1) == MX_KIND_NIL;
        mx_table_put(vm, tbl, i - 1, value);
        if (mx_obj_is_nil(value)) {
            if (i <= tbl->len) {
                tbl->len = i - 1;
            }
        } else if (was_nil && i == tbl->len + 1) {
            mx_table_extend_len(tbl, i);
        }
    } else if (idx.is_int && idx.value == (int64_t)tbl->array_len + 1 && !mx_obj_is_nil(value)) {
        mx_table_array_push(vm, tbl, value);
        if (tbl->used != 0) {
            mx_table_steal_t stolen = mx_table_hash_steal(tbl, tbl->array_len + 1);
            while (stolen.is_stolen) {
                mx_table_array_push(vm, tbl, stolen.value);
                stolen = mx_table_hash_steal(tbl, tbl->array_len + 1);
            }
        }
        if ((uint32_t)idx.value == tbl->len + 1) {
            tbl->len = tbl->array_len;
        }
    } else {
        mx_table_hash_set(vm, tbl, key, value);
    }
}

mx_table_pair_t mx_table_pairs_hash_from(mx_t *vm, mx_obj_table_t *tbl, size_t slot) {
    if (tbl->entries != NULL) {
        size_t len = mx_table_hash_cap(tbl);
        for (size_t i = slot; i < len; i++) {
            const mx_table_entry_t *e = &tbl->entries[i];
            if (e->key_kind != MX_KIND_NIL && e->val_kind != MX_KIND_NIL) {
                if (tbl->head.kind == vm->kinds.table) {
                    tbl->hint = (uint32_t)i + 1;
                }
                return (mx_table_pair_t) { .key = mx_table_entry_key(e), .val = mx_table_entry_val(e), .is_valid = true };
            }
        }
    }
    return (mx_table_pair_t) { .key = mx_obj_of_nil(), .val = mx_obj_of_nil(), .is_valid = true };
}

mx_table_pair_t mx_table_pairs_array_from(mx_t *vm, mx_obj_table_t *tbl, size_t astart) {
    for (size_t i = astart; i < tbl->array_len; i++) {
        mx_obj_t val = mx_table_at(tbl, i);
        if (!mx_obj_is_nil(val)) {
            return (mx_table_pair_t) { .key = mx_obj_of_int((int64_t)(i + 1)), .val = val, .is_valid = true };
        }
    }
    return mx_table_pairs_hash_from(vm, tbl, 0);
}

mx_table_next_t mx_table_next(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key) {
    bool is_array_key = mx_obj_is_nil(key) || (mx_obj_is_int(key) && key.val.i64 >= 1 && (uint64_t)key.val.i64 <= tbl->array_len);
    if (is_array_key) {
        size_t from;
        if (mx_obj_is_nil(key)) {
            from = 0;
        } else {
            from = (size_t)key.val.i64;
        }
        for (size_t i = from; i < tbl->array_len; i++) {
            mx_obj_t val = mx_table_at(tbl, i);
            if (!mx_obj_is_nil(val)) {
                return (mx_table_next_t) { .key = mx_obj_of_int((int64_t)(i + 1)), .val = val, .step = MX_TABLE_STEP_PAIR };
            }
        }
    }
    if (tbl->entries == NULL && is_array_key) {
        return (mx_table_next_t) { .step = MX_TABLE_STEP_END };
    } else if (tbl->entries == NULL) {
        return (mx_table_next_t) { .step = MX_TABLE_STEP_INVALID };
    } else {
        mx_table_pair_t pair;
        if (is_array_key) {
            pair = mx_table_pairs_hash_from(vm, tbl, 0);
        } else {
            pair = mx_table_pairs_next(vm, tbl, key);
        }
        if (!pair.is_valid) {
            return (mx_table_next_t) { .step = MX_TABLE_STEP_INVALID };
        } else if (mx_obj_is_nil(pair.key)) {
            return (mx_table_next_t) { .step = MX_TABLE_STEP_END };
        } else {
            return (mx_table_next_t) { .key = pair.key, .val = pair.val, .step = MX_TABLE_STEP_PAIR };
        }
    }
}

mx_table_pair_t mx_table_pairs_next(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key) {
    if (mx_obj_is_nil(key)) {
        return mx_table_pairs_array_from(vm, tbl, 0);
    } else if (mx_obj_is_number(key)) {
        double d = mx_obj_get_number(key);
        int64_t i = (int64_t)d;
        if ((double)i == d && i >= 1 && (uint64_t)i <= tbl->array_len) {
            return mx_table_pairs_array_from(vm, tbl, (size_t)i);
        }
    }
    if (tbl->entries == NULL) {
        return (mx_table_pair_t) { .key = mx_obj_of_nil(), .val = mx_obj_of_nil(), .is_valid = false };
    }
    size_t len = mx_table_hash_cap(tbl);
    if (tbl->head.kind == vm->kinds.table && tbl->hint != 0 && tbl->hint <= len) {
        size_t hint = (size_t)tbl->hint - 1;
        const mx_table_entry_t *he = &tbl->entries[hint];
        if ((he->key_kind == key.kind && he->key.bits == key.val.bits) || mx_table_entry_was_key(he, key)) {
            return mx_table_pairs_hash_from(vm, tbl, hint + 1);
        }
    }
    size_t init_look = mx_table_key_hash(key) & (len - 1);
    size_t look = init_look;
    for (size_t probe = 0; probe < len; probe++) {
        mx_obj_t found_key = mx_table_entry_key(&tbl->entries[look]);
        if (mx_obj_is_nil(found_key)) {
            break;
        }
        if (mx_table_key_eq(key, found_key) || mx_table_entry_was_key(&tbl->entries[look], key)) {
            return mx_table_pairs_hash_from(vm, tbl, look + 1);
        }
        look = (look + 1) & (len - 1);
    }
    return mx_table_pairs_hash_from(vm, tbl, init_look + 1);
}


#include "table.h"
#include "obj.h"
#include "string.h"
#include "../vm/gc.h"

const mx_obj_table_t mx_table_none = { .head = { .is_container = true } };

mx_obj_table_t *mx_table_new(mx_t *vm) {
    return mx_table_init(vm, MX_TABLE_INLINE_ARRAY);
}

mx_obj_table_t *mx_table_new_short(mx_t *vm) {
    return mx_table_init(vm, 0);
}

mx_obj_table_t *mx_table_new_udata(mx_t *vm, size_t size, uint32_t nuv) {
    mx_obj_table_t *ret = mx_table_new_sized(vm, nuv, 0);
    size_t bytes = sizeof(mx_udata_header_t) + size;
    mx_udata_header_t *header = mx_gc_pool_alloc(vm, bytes);
    *header = (mx_udata_header_t) { .size = size, .nuv = nuv };
    ret->head.kind = vm->kinds.udata;
    ret->hidden = (uint64_t)(uintptr_t)header;
    mx_gc_note_bytes(vm, bytes);
    mx_gc_note_final(vm, &ret->head);
    return ret;
}

void mx_table_udata_resize(mx_t *vm, mx_obj_table_t *tbl, size_t size) {
    mx_udata_header_t *header = mx_table_udata(tbl);
    size_t bytes = sizeof(mx_udata_header_t) + header->size;
    size_t want = sizeof(mx_udata_header_t) + size;
    if (want > bytes) {
        header = mx_gc_pool_realloc(vm, header, bytes, want);
        mx_gc_note_bytes(vm, want - bytes);
    } else {
        mx_udata_header_t *less = mx_gc_pool_alloc(vm, want);
        memcpy(less, header, want);
        mx_gc_pool_free(vm, header, bytes);
        header = less;
    }
    header->size = size;
    tbl->hidden = (uint64_t)(uintptr_t)header;
}

void mx_table_udata_free(mx_t *vm, mx_obj_table_t *tbl) {
    if (tbl->hidden != 0) {
        mx_gc_pool_free(vm, mx_table_udata(tbl), sizeof(mx_udata_header_t) + mx_table_udata(tbl)->size);
        tbl->hidden = 0;
    }
}

mx_obj_table_t *mx_table_new_snug(mx_t *vm, uint8_t size) {
    mx_obj_table_t *ret = mx_gc_alloc(vm, mx_table_snug_bytes(size));
    memset(ret, 0, mx_table_snug_bytes(size));
    ret->head.kind = vm->kinds.table;
    ret->head.is_container = true;
    ret->hcap = size + 1;
    mx_table_adopt(ret, ret->inline_entries, size);
    return ret;
}

mx_obj_table_t *mx_table_new_sized(mx_t *vm, uint32_t narray, uint32_t nhash) {
    if (mx_table_is_snug(narray, nhash)) {
        return mx_table_new_snug(vm, mx_table_snug_size(nhash));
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
    uint32_t icap;
    if (count <= mx_table_pack_max(has_n)) {
        icap = count;
    } else {
        icap = 0;
    }
    size_t bytes = mx_table_pack_bytes(icap, has_n);
    mx_obj_table_t *pack = mx_gc_alloc(vm, bytes);
    memset(pack, 0, MX_TABLE_SHORT_SIZE);
    pack->head.kind = vm->kinds.table;
    pack->head.is_container = true;
    pack->icap = (uint8_t)icap;
    mx_obj_t *arr;
    if (icap == count) {
        arr = (mx_obj_t *)(void *)((uint8_t *)pack + MX_TABLE_SHORT_SIZE);
    } else {
        arr = mx_gc_pool_alloc(vm, sizeof(mx_obj_t) * count);
        mx_gc_note_bytes(vm, sizeof(mx_obj_t) * count);
        mx_gc_note_final_owned(&pack->head);
    }
    for (uint32_t i = 0; i < count; i++) {
        arr[i] = src[i];
    }
    pack->slots = arr;
    pack->akind = MX_KIND_MIXED;
    pack->array_cap = count;
    pack->array_len = count;
    uint32_t border = count;
    while (border > 0 && mx_obj_is_nil(arr[border - 1])) {
        border -= 1;
    }
    pack->len = border;
    if (has_n) {
        mx_obj_t nkey = vm->char_strs[(uint8_t)'n'];
        if (nkey.kind == MX_KIND_NIL) {
            nkey = mx_obj_intern_strn(vm, "n", 1);
            vm->char_strs[(uint8_t)'n'] = nkey;
        }
        pack->hcap = 1;
        mx_table_adopt(pack, mx_table_own_entries(pack), 0);
        memset(pack->entries, 0, sizeof(mx_table_entry_t) * MX_TABLE_HASH_MIN_CAP);
        mx_table_hash_set(vm, pack, nkey, mx_obj_of_int((int64_t)count));
    }
    return pack;
}

mx_obj_table_t *mx_table_new_list(mx_t *vm, const mx_obj_t *src, uint32_t count) {
    mx_kind_t kind;
    if (count > MX_TABLE_PACK_ARRAY) {
        kind = mx_table_uniform_of(src, count);
    } else {
        kind = MX_KIND_NIL;
    }
    if (kind == MX_KIND_NIL) {
        return mx_table_new_pack(vm, src, count, false);
    } else {
        mx_obj_table_t *list = mx_table_new_short(vm);
        mx_table_array_reserve(vm, list, count);
        mx_val_t *vals = mx_table_vals(list);
        for (uint32_t i = 0; i < count; i++) {
            vals[i] = src[i].val;
        }
        list->akind = kind;
        list->array_len = count;
        list->len = count;
        return list;
    }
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
    } else if ((tbl->names & mx_table_name_bit(hash)) == 0) {
        return (mx_table_slot_t) { .value = mx_obj_of_nil(), .slot = -1 };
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
    if (tbl->entries != mx_table_own_entries(tbl)) {
        mx_gc_pool_free(vm, tbl->entries, sizeof(mx_table_entry_t) * mx_table_hash_cap(tbl));
    }
}

void mx_table_hash_reserve(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t count) {
    if (tbl->entries == NULL) {
        uint8_t nsize = 0;
        bool fits = false;
        while (!fits) {
            fits = mx_table_hash_room(mx_table_hash_cap_of(nsize)) >= (size_t)count;
            if (!fits) {
                nsize += 1;
            }
        }
        mx_table_adopt(tbl, mx_table_entries_new(vm, nsize), nsize);
        mx_gc_note_final_owned(&tbl->head);
    }
}

void mx_table_hash_grow(mx_t *vm, mx_obj_table_t *restrict tbl) {
    size_t olen = mx_table_hash_cap(tbl);
    size_t live = 0;
    mx_table_forget_ahead(vm, tbl);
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
        tbl->names = 0;
        return;
    }
    size_t nlen = mx_table_hash_cap_of(nsize);
    mx_table_entry_t *nentries = mx_table_entries_new(vm, nsize);
    uint32_t used = 0;
    uint64_t names = 0;
    for (size_t i = 0; i < olen; i++) {
        const mx_table_entry_t *e = &tbl->entries[i];
        if (e->key_kind != MX_KIND_NIL && e->val_kind != MX_KIND_NIL) {
            size_t look = e->hash & (nlen - 1);
            while (nentries[look].key_kind != MX_KIND_NIL) {
                look = (look + 1) & (nlen - 1);
            }
            nentries[look] = *e;
            used += 1;
            if (e->key_kind == MX_KIND_STRING) {
                names |= mx_table_name_bit(e->hash);
            }
        }
    }
    mx_table_entries_free(vm, tbl);
    mx_gc_note_final(vm, &tbl->head);
    mx_table_adopt(tbl, nentries, nsize);
    tbl->used = used;
    tbl->names = names;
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

bool mx_table_hash_put_int(mx_t *vm, mx_obj_table_t *restrict tbl, int64_t key, mx_obj_t value) {
    if (tbl->entries == NULL || (uint64_t)key - 1 < (uint64_t)tbl->array_len) {
        return false;
    } else {
        bool is_border = key == (int64_t)tbl->array_len + 1 || key == (int64_t)tbl->len + 1;
        uint32_t hash = mx_table_hash_bits((uint64_t)key);
        size_t mask = mx_table_hash_cap(tbl) - 1;
        size_t look = hash & mask;
        size_t probe = 0;
        while (probe <= mask && tbl->entries[look].key_kind != MX_KIND_NIL && !(tbl->entries[look].key.i64 == key && tbl->entries[look].key_kind == MX_KIND_INT)) {
            look = (look + 1) & mask;
            probe += 1;
        }
        mx_table_entry_t *e = &tbl->entries[look];
        if (probe > mask) {
            return false;
        } else if (value.kind == MX_KIND_NIL && e->key_kind == MX_KIND_NIL) {
            return true;
        } else if (value.kind == MX_KIND_NIL && key >= 1 && key <= (int64_t)tbl->len) {
            return false;
        } else if (value.kind != MX_KIND_NIL && is_border && e->val_kind == MX_KIND_NIL) {
            return false;
        } else if (e->key_kind == MX_KIND_NIL && mx_table_hash_is_full(tbl)) {
            return false;
        } else {
            mx_gc_write_barrier_slot(vm, tbl, value);
            if (e->key_kind == MX_KIND_NIL) {
                tbl->has_int_hash = true;
                tbl->has_index_hash = tbl->has_index_hash || key >= 1;
                mx_table_add_key(vm, tbl, e, mx_obj_of_int(key), hash);
            }
            mx_table_entry_set_val(e, value);
            return true;
        }
    }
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
        mx_table_adopt(tbl, mx_table_entries_new(vm, tbl->size), tbl->size);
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
    size_t look = hash & (len - 1);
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
    } else if (mx_table_hash_is_full(tbl) || tbl->entries[look].key_kind != MX_KIND_NIL) {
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
        tbl->has_index_hash = tbl->has_index_hash || mx_obj_get_int(key) >= 1;
    }
    mx_table_add_key(vm, tbl, &tbl->entries[slot], key, hash);
    mx_table_entry_set_val(&tbl->entries[slot], value);
    int32_t next = tbl->len + 1;
    if (mx_obj_is_number(key) && mx_obj_get_number(key) == next) {
        mx_table_extend_len(tbl, (uint32_t)next);
    }
    return (int32_t)slot;
}

uint32_t mx_table_hash_keep(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t key) {
    if (tbl->entries == NULL) {
        return UINT32_MAX;
    } else {
        size_t len = mx_table_hash_cap(tbl);
        uint32_t hash = mx_table_key_hash(key);
        size_t look = hash & (len - 1);
        size_t probe = 0;
        while (probe < len && tbl->entries[look].key_kind != MX_KIND_NIL && !mx_table_key_eq(key, mx_table_entry_key(&tbl->entries[look]))) {
            look = (look + 1) & (len - 1);
            probe += 1;
        }
        if (probe == len) {
            return UINT32_MAX;
        } else if (tbl->entries[look].key_kind != MX_KIND_NIL) {
            return (uint32_t)look;
        } else if (mx_table_hash_is_full(tbl)) {
            return UINT32_MAX;
        } else {
            mx_gc_write_barrier(vm, tbl, key);
            mx_table_add_key(vm, tbl, &tbl->entries[look], key, hash);
            mx_table_entry_set_val(&tbl->entries[look], mx_obj_of_nil());
            return (uint32_t)look;
        }
    }
}

mx_table_steal_t mx_table_hash_steal(mx_obj_table_t *restrict tbl, uint32_t key) {
    if (tbl->used == 0 || !tbl->has_index_hash) {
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

bool mx_table_is_index(const mx_obj_table_t *tbl, int64_t key) {
    return key > (int64_t)tbl->array_len && key <= INT64_C(1) << MX_TABLE_INDEX_BITS;
}

bool mx_table_is_walked(const mx_obj_table_t *tbl, int64_t key) {
    if (key < 1) {
        return false;
    } else if (key <= (int64_t)tbl->array_len) {
        return true;
    } else {
        uint64_t room = (uint64_t)tbl->array_cap * (mx_table_width(tbl->akind) / sizeof(mx_val_t));
        return !tbl->has_int_hash && tbl->slots != tbl->inline_array && (uint64_t)key <= room;
    }
}

uint32_t mx_table_array_want(const mx_obj_table_t *tbl, int64_t key) {
    uint32_t bins[MX_TABLE_INDEX_BITS + 1] = {};
    bins[mx_table_index_bin(key)] += 1;
    size_t cap = mx_table_hash_cap(tbl);
    for (size_t i = 0; i < cap; i++) {
        const mx_table_entry_t *e = &tbl->entries[i];
        if (e->key_kind == MX_KIND_INT && e->val_kind != MX_KIND_NIL && mx_table_is_index(tbl, e->key.i64)) {
            bins[mx_table_index_bin(e->key.i64)] += 1;
        }
    }
    uint64_t moved = 0;
    uint32_t want = 0;
    for (uint32_t b = 0; b <= MX_TABLE_INDEX_BITS; b++) {
        uint64_t n = UINT64_C(1) << b;
        moved += bins[b];
        if (moved != 0 && tbl->array_len + moved > n / 2) {
            want = (uint32_t)n;
        }
    }
    return want;
}

bool mx_table_array_absorb(mx_t *vm, mx_obj_table_t *restrict tbl, int64_t key) {
    uint32_t want = mx_table_array_want(tbl, key);
    if (key > (int64_t)want) {
        return false;
    } else {
        uint32_t last = (uint32_t)key - 1;
        size_t cap = mx_table_hash_cap(tbl);
        for (size_t i = 0; i < cap; i++) {
            const mx_table_entry_t *e = &tbl->entries[i];
            if (e->key_kind == MX_KIND_INT && e->val_kind != MX_KIND_NIL && e->key.i64 > (int64_t)last && e->key.i64 <= (int64_t)want) {
                last = (uint32_t)e->key.i64;
            }
        }
        while (tbl->array_len < last) {
            mx_table_array_push(vm, tbl, mx_table_hash_steal(tbl, tbl->array_len + 1).value);
        }
        mx_table_steal_t next = mx_table_hash_steal(tbl, tbl->array_len + 1);
        while (next.is_stolen) {
            mx_table_array_push(vm, tbl, next.value);
            next = mx_table_hash_steal(tbl, tbl->array_len + 1);
        }
        mx_table_hash_grow(vm, tbl);
        tbl->has_int_hash = false;
        tbl->has_index_hash = false;
        cap = mx_table_hash_cap(tbl);
        for (size_t i = 0; i < cap; i++) {
            const mx_table_entry_t *e = &tbl->entries[i];
            if (e->key_kind == MX_KIND_INT) {
                tbl->has_int_hash = true;
                tbl->has_index_hash = tbl->has_index_hash || e->key.i64 >= 1;
            }
        }
        return true;
    }
}

mx_kind_t mx_table_uniform(const mx_obj_table_t *tbl) {
    const mx_obj_t *objs = mx_table_objs(tbl);
    if (tbl->array_len > 1 && mx_obj_is_nil(objs[0])) {
        mx_kind_t kind = mx_table_uniform_of(objs + 1, tbl->array_len - 1);
        if (mx_table_can_hole(kind)) {
            return MX_TABLE_HOLED | kind;
        } else {
            return MX_KIND_NIL;
        }
    } else {
        return mx_table_uniform_of(objs, tbl->array_len);
    }
}

mx_kind_t mx_table_uniform_of(const mx_obj_t *objs, uint32_t n) {
    if (n == 0) {
        return MX_KIND_NIL;
    } else {
        mx_kind_t kind = objs[0].kind;
        for (uint32_t i = 1; i < n; i++) {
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
    bool can_type = !tbl->is_weak && tbl->array_cap <= MX_TABLE_PACK_ARRAY && cap > MX_TABLE_INLINE_ARRAY;
    if (tbl->array_cap != 0 && !is_typed && can_type) {
        mx_kind_t have = mx_table_uniform(tbl);
        is_typed = have != MX_KIND_NIL && (kind == MX_KIND_NIL || kind == (have & (mx_kind_t)~MX_TABLE_HOLED));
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
    mx_kind_t kind = tbl->akind & (mx_kind_t)~MX_TABLE_HOLED;
    bool is_holed = mx_table_is_holed(tbl) && tbl->array_len != 0;
    uint32_t cap = tbl->array_cap;
    if (cap != 0) {
        mx_obj_t *objs;
        if (cap % 2 == 0 && tbl->array_len < cap / 2) {
            objs = tbl->slots;
            tbl->array_cap = cap / 2;
        } else {
            objs = mx_gc_pool_realloc(vm, tbl->slots, sizeof(mx_val_t) * cap, sizeof(mx_obj_t) * cap);
        }
        const mx_val_t *vals = (const mx_val_t *)objs;
        for (uint32_t i = tbl->array_len; i > 0; i--) {
            mx_val_t val = vals[i - 1];
            objs[i - 1] = (mx_obj_t) { .kind = kind, .val = val };
        }
        if (is_holed) {
            objs[0] = mx_obj_of_nil();
        }
        tbl->slots = objs;
    }
    if (cand == MX_KIND_NIL || tbl->head.kind != vm->kinds.table || tbl->array_len == 0) {
        tbl->akind = MX_KIND_MIXED;
    } else {
        tbl->akind = MX_TABLE_TRACK | cand;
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

bool mx_table_compact(mx_t *vm, mx_obj_table_t *restrict tbl) {
    if (mx_table_is_mixed(tbl)) {
        mx_kind_t kind = mx_table_uniform(tbl);
        if (kind != MX_KIND_NIL) {
            tbl->akind = MX_TABLE_TRACK | kind;
            mx_table_retype(vm, tbl);
        }
    }
    return !mx_table_is_mixed(tbl);
}

void mx_table_put(mx_t *vm,mx_obj_table_t *restrict tbl, size_t i, mx_obj_t value) {
    mx_kind_t akind = tbl->akind;
    if (akind == value.kind) {
        mx_table_vals(tbl)[i] = value.val;
    } else if (akind == MX_KIND_MIXED) {
        mx_table_objs(tbl)[i] = value;
    } else if (mx_table_is_holed(tbl) && value.kind != MX_KIND_NIL && (akind == (MX_TABLE_HOLED | value.kind) || akind == MX_TABLE_HOLED)) {
        mx_table_vals(tbl)[i] = value.val;
        if (i == 0) {
            tbl->akind = value.kind;
        }
    } else if (akind < MX_TABLE_TRACK) {
        mx_table_make_mixed(vm, tbl, value.kind);
        mx_table_put(vm, tbl, i, value);
    } else {
        mx_obj_t *slot = &mx_table_objs(tbl)[i];
        mx_kind_t cand = akind & (mx_kind_t)~MX_TABLE_TRACK;
        mx_kind_t old = slot->kind;
        *slot = value;
        bool is_end = i == 0 || i + 1 == tbl->array_len;
        if (value.kind == cand && old != cand && is_end && mx_table_uniform(tbl) == cand) {
            mx_table_retype(vm, tbl);
        } else if (value.kind != cand && value.kind != old) {
            tbl->akind = MX_KIND_MIXED;
        }
    }
}

void mx_table_array_extend(mx_t *vm, mx_obj_table_t *restrict tbl, mx_kind_t kind) {
    if (tbl->array_cap == 0 && tbl->icap == 0) {
        mx_table_array_grow(vm, tbl, MX_TABLE_INLINE_ARRAY, kind);
    } else if (tbl->array_cap == 0) {
        tbl->slots = tbl->inline_array;
        tbl->akind = MX_KIND_MIXED;
        tbl->array_cap = tbl->icap;
    } else {
        uint32_t ncap = 1;
        while (ncap < tbl->array_cap * 2) {
            ncap <<= 1;
        }
        mx_table_array_grow(vm, tbl, ncap, kind);
    }
}

void mx_table_array_push(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t value) {
    mx_gc_write_barrier(vm, tbl, value);
    if (tbl->array_len == tbl->array_cap) {
        mx_table_array_extend(vm, tbl, value.kind);
    }
    mx_table_array_append(vm, tbl, value);
}

void mx_table_array_append(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t value) {
    mx_kind_t akind = tbl->akind;
    bool is_blank = akind < MX_TABLE_TRACK && tbl->array_len == 0;
    if (value.kind != MX_KIND_NIL && (akind == value.kind || is_blank)) {
        tbl->akind = value.kind;
        mx_table_vals(tbl)[tbl->array_len] = value.val;
    } else if (is_blank) {
        tbl->akind = MX_TABLE_HOLED;
        mx_table_vals(tbl)[0] = value.val;
    } else if (mx_table_can_hole(value.kind) && (akind == MX_TABLE_HOLED || akind == (MX_TABLE_HOLED | value.kind))) {
        tbl->akind = MX_TABLE_HOLED | value.kind;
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
    bool is_inside = idx.is_int && 1 <= idx.value && idx.value <= (int64_t)tbl->array_len;
    if (is_inside && mx_table_is_pop(tbl, (uint64_t)idx.value - 1, value.kind)) {
        mx_table_pop(tbl);
    } else if (is_inside) {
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
    } else if (idx.is_int && !mx_obj_is_nil(value) && mx_table_is_index(tbl, idx.value) && mx_table_hash_is_full(tbl) && mx_table_array_absorb(vm, tbl, idx.value)) {
        mx_table_set(vm, tbl, key, value);
    } else {
        mx_table_hash_set(vm, tbl, key, value);
    }
}

uint32_t mx_table_look_ahead(const mx_obj_table_t *tbl) {
    size_t cap = mx_table_hash_cap(tbl);
    size_t from = tbl->hint;
    if (tbl->entries == NULL || from == 0 || from >= cap) {
        return 0;
    } else {
        const mx_table_entry_t *entries = tbl->entries + from;
        size_t n = cap - from;
        if (n > MX_TABLE_AHEAD_BITS) {
            for (size_t i = 0; i < sizeof(mx_table_entry_t) * MX_TABLE_AHEAD_BITS; i += 64) {
                __builtin_prefetch((const uint8_t *)(entries + MX_TABLE_AHEAD_BITS) + i);
            }
        }
        if (n >= MX_TABLE_AHEAD_BITS) {
            return ~mx_table_empty_ahead(entries);
        } else {
            uint32_t empty = UINT32_MAX;
            for (size_t i = n; i > 0; i--) {
                empty = empty * 2 + (entries[i - 1].key_kind == MX_KIND_NIL);
            }
            return ~empty;
        }
    }
}

#if defined(__SSE2__)

uint32_t mx_table_empty_ahead(const mx_table_entry_t *entries) {
    return mx_table_nil_bits(entries) | (mx_table_nil_bits(entries + MX_TABLE_AHEAD_BITS / 2) << (MX_TABLE_AHEAD_BITS / 2));
}

#else

uint32_t mx_table_empty_ahead(const mx_table_entry_t *entries) {
    uint32_t a = 0;
    uint32_t b = 0;
    uint32_t c = 0;
    uint32_t d = 0;
    for (size_t i = MX_TABLE_AHEAD_BITS / 4; i > 0; i--) {
        const mx_table_entry_t *e = &entries[i - 1];
        a = a * 2 + (e[0].key_kind == MX_KIND_NIL);
        b = b * 2 + (e[8].key_kind == MX_KIND_NIL);
        c = c * 2 + (e[16].key_kind == MX_KIND_NIL);
        d = d * 2 + (e[24].key_kind == MX_KIND_NIL);
    }
    return a | (b << 8) | (c << 16) | (d << 24);
}

#endif

mx_table_pair_t mx_table_pairs_hash_from(mx_t *vm, mx_obj_table_t *tbl, size_t slot) {
    if (tbl->entries != NULL) {
        size_t len = mx_table_hash_cap(tbl);
        for (size_t i = slot; i < len; i++) {
            const mx_table_entry_t *e = &tbl->entries[i];
            if (e->key_kind != MX_KIND_NIL && e->val_kind != MX_KIND_NIL) {
                if (tbl->head.kind == vm->kinds.table) {
                    mx_table_set_hint(tbl, (uint32_t)i + 1);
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
    bool is_array_key = mx_obj_is_nil(key) || (mx_obj_is_int(key) && mx_table_is_walked(tbl, key.val.i64));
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
        if ((double)i == d && mx_table_is_walked(tbl, i)) {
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
        if (he->key_kind == key.kind && he->key.bits == key.val.bits) {
            return mx_table_pairs_hash_from(vm, tbl, hint + 1);
        }
    }
    uint32_t hash = mx_table_key_hash(key);
    size_t look = hash & (len - 1);
    size_t last = look;
    for (size_t probe = 0; probe < len; probe++) {
        const mx_table_entry_t *e = &tbl->entries[look];
        if (e->key_kind == MX_KIND_NIL) {
            break;
        } else if (e->hash == hash && mx_table_key_eq(key, mx_table_entry_key(e))) {
            return mx_table_pairs_hash_from(vm, tbl, look + 1);
        } else if (e->hash == hash && mx_table_entry_was_key(e, key)) {
            last = look;
        }
        look = (look + 1) & (len - 1);
    }
    return mx_table_pairs_hash_from(vm, tbl, last + 1);
}

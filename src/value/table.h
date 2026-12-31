
#pragma once

#if !defined(MX_HEADER_VALUE_TABLE)
#define MX_HEADER_VALUE_TABLE

#include "obj.h"
#include "num.h"
#include "../vm/gc.h"
#include "../vm/vm.h"

#define MX_TABLE_INLINE_ARRAY 3
#define MX_TABLE_PACK_ARRAY 6
#define MX_TABLE_HASH_PTR_SHIFT 4
#define MX_TABLE_HASH_MIN_CAP ((size_t)2)
#define MX_TABLE_SNUG_FIELDS 3
#define MX_TABLE_SNUG_CAP 4
#define MX_TABLE_LOAD_NUM 3
#define MX_TABLE_LOAD_DEN 4
#define MX_TABLE_LARGE_CAP ((size_t)1 << 16)
#define MX_TABLE_LARGE_NUM 7
#define MX_TABLE_LARGE_DEN 8
#define MX_TABLE_TRACK ((mx_kind_t)0x8000)
#define MX_TABLE_HOLED ((mx_kind_t)0x4000)
#define MX_TABLE_INDEX_BITS 31
#define MX_TABLE_AHEAD_BITS 32

typedef uint8_t mx_table_step_t;
enum {
    MX_TABLE_STEP_PAIR,
    MX_TABLE_STEP_END,
    MX_TABLE_STEP_INVALID,
};

typedef struct mx_table_entry_t mx_table_entry_t;
typedef struct mx_table_next_t mx_table_next_t;
typedef struct mx_table_pair_t mx_table_pair_t;
typedef struct mx_table_steal_t mx_table_steal_t;
typedef struct mx_table_slot_t mx_table_slot_t;
typedef struct mx_udata_header_t mx_udata_header_t;

struct mx_udata_header_t {
    size_t size;
    size_t nuv;
};

struct mx_table_next_t {
    mx_obj_t key;
    mx_obj_t val;
    mx_table_step_t step;
};

struct mx_table_pair_t {
    mx_obj_t key;
    mx_obj_t val;
    bool is_valid: 1;
};

struct mx_table_steal_t {
    mx_obj_t value;
    bool is_stolen: 1;
};

struct mx_table_slot_t {
    mx_obj_t value;
    int32_t slot;
};

struct mx_table_entry_t {
    mx_val_t key;
    mx_val_t val;
    mx_kind_t key_kind;
    mx_kind_t val_kind;
    uint32_t hash;
};

struct mx_obj_table_t {
    mx_obj_head_t head;
    union {
        struct {
            bool is_weak: 1;
            uint8_t size: 6;
            bool has_entries: 1;
        };
        uint8_t room;
    };
    bool is_finalizable: 1;
    bool has_int_hash: 1;
    bool has_index_hash: 1;
    uint8_t icap: 3;
    uint8_t hcap: 2;
    mx_kind_t akind;
    mx_table_entry_t *restrict entries;
    void *restrict slots;
    uint32_t array_len;
    uint32_t array_cap;
    uint32_t used;
    uint32_t len;
    mx_obj_table_t *meta;
    uint64_t names;
    union {
        uint64_t hidden;
        uint64_t walk;
        struct {
            uint32_t hint;
            uint32_t ahead;
        };
    };
    union {
        mx_obj_t inline_array[MX_TABLE_INLINE_ARRAY];
        mx_table_entry_t inline_entries[MX_TABLE_HASH_MIN_CAP];
    };
};

extern const mx_obj_table_t mx_table_none;

#define MX_TABLE_SHORT_SIZE offsetof(mx_obj_table_t, inline_array)

_Static_assert(MX_TABLE_SHORT_SIZE == 64,"akind fills the padding after the table bits");

static inline size_t mx_table_bytes(uint32_t icap) {
    return MX_TABLE_SHORT_SIZE + sizeof(mx_obj_t) * icap;
}

_Static_assert(MX_TABLE_SHORT_SIZE + sizeof(mx_table_entry_t) * MX_TABLE_SNUG_CAP <= MX_GC_SMALL_MAX, "snug tables are bump allocated");
_Static_assert(MX_TABLE_SNUG_FIELDS * MX_TABLE_LOAD_DEN <= MX_TABLE_SNUG_CAP * MX_TABLE_LOAD_NUM, "the largest snug hash holds its fields");

static inline size_t mx_table_snug_bytes(uint8_t size) {
    return MX_TABLE_SHORT_SIZE + sizeof(mx_table_entry_t) * (MX_TABLE_HASH_MIN_CAP << size);
}

static inline size_t mx_table_pack_bytes(uint32_t icap, bool has_n) {
    if (has_n) {
        return mx_table_bytes(icap) + sizeof(mx_table_entry_t) * MX_TABLE_HASH_MIN_CAP;
    } else {
        return mx_table_bytes(icap);
    }
}

static inline uint32_t mx_table_pack_max(bool has_n) {
    if (has_n) {
        return MX_TABLE_INLINE_ARRAY;
    } else {
        return MX_TABLE_PACK_ARRAY;
    }
}

_Static_assert(MX_TABLE_SHORT_SIZE + sizeof(mx_obj_t) * MX_TABLE_PACK_ARRAY <= MX_GC_SMALL_MAX, "packs are bump allocated");
_Static_assert(MX_TABLE_SHORT_SIZE + sizeof(mx_obj_t) * MX_TABLE_INLINE_ARRAY + sizeof(mx_table_entry_t) * MX_TABLE_HASH_MIN_CAP <= MX_GC_SMALL_MAX, "packs with a count are bump allocated");

static inline mx_table_entry_t *mx_table_own_entries(const mx_obj_table_t *tbl) {
    return (mx_table_entry_t *)(void *)((uint8_t *)(uintptr_t)tbl + mx_table_bytes(tbl->icap));
}

static inline bool mx_table_is_snug(uint32_t narray, uint32_t nhash) {
    return narray == 0 && nhash != 0 && nhash <= MX_TABLE_SNUG_FIELDS;
}

static inline uint8_t mx_table_snug_size(uint32_t nhash) {
    return (uint8_t)(nhash > MX_TABLE_HASH_MIN_CAP);
}

static inline uint32_t mx_table_snug_fields(uint8_t size) {
    if (size == 0) {
        return MX_TABLE_HASH_MIN_CAP;
    } else {
        return MX_TABLE_SNUG_FIELDS;
    }
}

static inline bool mx_table_is_mixed(const mx_obj_table_t *tbl) {
    return tbl->akind >= MX_TABLE_TRACK;
}

static inline bool mx_table_is_holed(const mx_obj_table_t *tbl) {
    return tbl->akind >= MX_TABLE_HOLED && tbl->akind < MX_TABLE_TRACK;
}

static inline bool mx_table_can_hole(mx_kind_t kind) {
    return kind == MX_KIND_BOOLEAN || kind == MX_KIND_INT || kind == MX_KIND_FLOAT;
}

static inline bool mx_table_can_hold(const mx_obj_table_t *tbl, mx_kind_t kind) {
    return tbl->akind == kind || tbl->akind == (MX_TABLE_HOLED | kind) || mx_table_is_mixed(tbl);
}

static inline bool mx_table_is_flat_put(const mx_obj_table_t *tbl, uint64_t at, mx_kind_t kind) {
    return mx_table_can_hole(kind) && (tbl->akind == kind || (tbl->akind == (MX_TABLE_HOLED | kind) && at != 0));
}

static inline size_t mx_table_width(mx_kind_t akind) {
    if (akind >= MX_TABLE_TRACK) {
        return sizeof(mx_obj_t);
    } else {
        return sizeof(mx_val_t);
    }
}

static inline bool mx_table_is_pop(const mx_obj_table_t *tbl, uint64_t at, mx_kind_t kind) {
    return kind == MX_KIND_NIL && at + 1 == (uint64_t)tbl->array_len && !mx_table_is_mixed(tbl) && !tbl->has_int_hash;
}

static inline void mx_table_pop(mx_obj_table_t *tbl) {
    tbl->array_len -= 1;
    if (tbl->len > tbl->array_len) {
        tbl->len = tbl->array_len;
    }
    if (tbl->array_len == 0) {
        tbl->akind &= (mx_kind_t)~MX_TABLE_HOLED;
    }
}

static inline mx_obj_t *mx_table_objs(const mx_obj_table_t *tbl) {
    return tbl->slots;
}

static inline mx_val_t *mx_table_vals(const mx_obj_table_t *tbl) {
    return tbl->slots;
}

static inline mx_obj_t mx_table_at(const mx_obj_table_t *tbl, size_t i) {
    if (mx_table_is_mixed(tbl)) {
        return mx_table_objs(tbl)[i];
    } else if (mx_table_is_holed(tbl) && i == 0) {
        return (mx_obj_t) { .kind = MX_KIND_NIL };
    } else {
        return (mx_obj_t) { .kind = tbl->akind & (mx_kind_t)~MX_TABLE_HOLED, .val = mx_table_vals(tbl)[i] };
    }
}

static inline mx_kind_t mx_table_kind_at(const mx_obj_table_t *tbl, size_t i) {
    if (mx_table_is_mixed(tbl)) {
        return mx_table_objs(tbl)[i].kind;
    } else if (mx_table_is_holed(tbl) && i == 0) {
        return MX_KIND_NIL;
    } else {
        return tbl->akind & (mx_kind_t)~MX_TABLE_HOLED;
    }
}

static inline uint32_t mx_table_hash_bits(uint64_t bits) {
    return (uint32_t)((bits * MX_VM_HASH_MULT) >> 32);
}

static inline size_t mx_table_hash_cap_of(uint8_t size) {
    return MX_TABLE_HASH_MIN_CAP << size;
}

static inline size_t mx_table_hash_cap(const mx_obj_table_t *tbl) {
    return mx_table_hash_cap_of(tbl->size);
}

static inline uint8_t mx_table_room_of(uint8_t size) {
    mx_obj_table_t tbl;
    tbl.is_weak = false;
    tbl.size = size;
    tbl.has_entries = true;
    return tbl.room;
}

static inline size_t mx_table_hash_room(size_t cap) {
    if (cap <= MX_TABLE_HASH_MIN_CAP) {
        return cap;
    } else {
        return cap * MX_TABLE_LOAD_NUM / MX_TABLE_LOAD_DEN;
    }
}

static inline size_t mx_table_hash_str_room(size_t cap) {
    if (cap < MX_TABLE_LARGE_CAP) {
        return mx_table_hash_room(cap);
    } else {
        return cap * MX_TABLE_LARGE_NUM / MX_TABLE_LARGE_DEN;
    }
}

static inline uint32_t mx_table_index_bin(int64_t key) {
    return 63 - (uint32_t)__builtin_clzll(((uint64_t)key - 1) * 2 + 1);
}

static inline bool mx_table_hash_is_full(const mx_obj_table_t *tbl) {
    size_t cap = mx_table_hash_cap(tbl);
    if (tbl->entries == NULL) {
        return false;
    } else if (tbl->has_int_hash) {
        return tbl->used >= mx_table_hash_room(cap);
    } else {
        return tbl->used >= mx_table_hash_str_room(cap);
    }
}

static inline mx_obj_t mx_table_entry_key(const mx_table_entry_t *e) {
    return mx_obj_of_raw(e->key_kind, e->key);
}

static inline mx_obj_t mx_table_entry_val(const mx_table_entry_t *e) {
    return mx_obj_of_raw(e->val_kind, e->val);
}

static inline uint32_t mx_table_entry_kinds(const mx_table_entry_t *e) {
    return e->key_kind | ((uint32_t)e->val_kind << 16);
}

static inline bool mx_table_entry_was_key(const mx_table_entry_t *e, mx_obj_t key) {
    return e->key_kind == MX_KIND_DEAD_KEY && e->key.bits == key.val.bits
        && (mx_obj_is_string(key) || mx_obj_is_closure(key) || mx_obj_is_data(key));
}

static inline void mx_table_entry_set_key(mx_table_entry_t *e, mx_obj_t k, uint32_t hash) {
    e->key_kind = k.kind;
    e->key = k.val;
    e->hash = hash;
}

static inline uint64_t mx_table_name_bit(uint32_t hash) {
    return UINT64_C(1) << (hash % 64);
}

static inline void mx_table_set_hint(mx_obj_table_t *tbl, uint32_t hint) {
    tbl->walk = hint;
}

static inline void mx_table_forget_ahead(const mx_t *vm, mx_obj_table_t *tbl) {
    if (tbl->head.kind == vm->kinds.table) {
        tbl->ahead = 0;
    }
}

static inline void mx_table_add_key(const mx_t *vm, mx_obj_table_t *tbl, mx_table_entry_t *e, mx_obj_t k, uint32_t hash) {
    mx_table_forget_ahead(vm, tbl);
    mx_table_entry_set_key(e, k, hash);
    tbl->used += 1;
    if (k.kind == MX_KIND_STRING) {
        tbl->names |= mx_table_name_bit(hash);
    }
}

static inline void mx_table_entry_set_val(mx_table_entry_t *e, mx_obj_t v) {
    e->val_kind = v.kind;
    e->val = v.val;
}

static inline bool mx_table_hint_is_at(const mx_obj_table_t *tbl, mx_obj_t key) {
    if (key.kind == MX_KIND_NIL || tbl->entries == NULL || tbl->hint == 0 || tbl->hint > mx_table_hash_cap(tbl)) {
        return false;
    } else if (key.kind == MX_KIND_INT && (uint64_t)key.val.i64 - 1 < (uint64_t)tbl->array_len) {
        return false;
    } else {
        const mx_table_entry_t *e = &tbl->entries[tbl->hint - 1];
        return e->key_kind == key.kind && e->key.bits == key.val.bits;
    }
}

static inline mx_table_entry_t *mx_table_find_int(const mx_obj_table_t *tbl, int64_t k) {
    if (tbl->entries == NULL) {
        return NULL;
    } else {
        size_t mask = mx_table_hash_cap(tbl) - 1;
        size_t look = mx_table_hash_bits((uint64_t)k) & mask;
        for (size_t probe = 0; probe <= mask; probe++) {
            mx_table_entry_t *e = &tbl->entries[look];
            if (e->key_kind == MX_KIND_NIL) {
                return NULL;
            } else if (e->key_kind == MX_KIND_INT && e->key.i64 == k) {
                return e;
            }
            look = (look + 1) & mask;
        }
        return NULL;
    }
}

static inline mx_table_entry_t *mx_table_find_float(const mx_obj_table_t *tbl, uint64_t bits) {
    if (tbl->entries == NULL) {
        return NULL;
    } else {
        size_t mask = mx_table_hash_cap(tbl) - 1;
        size_t look = mx_table_hash_bits(bits ^ (bits >> 32)) & mask;
        for (size_t probe = 0; probe <= mask; probe++) {
            mx_table_entry_t *e = &tbl->entries[look];
            if (e->key_kind == MX_KIND_NIL) {
                return NULL;
            } else if (e->key_kind == MX_KIND_FLOAT && e->key.bits == bits) {
                return e;
            }
            look = (look + 1) & mask;
        }
        return NULL;
    }
}

static inline mx_obj_table_t *mx_table_init(mx_t *vm, uint32_t icap) {
    mx_obj_table_t *ret = mx_gc_alloc(vm, mx_table_bytes(icap));
    memset(ret, 0, MX_TABLE_SHORT_SIZE);
    ret->head.kind = vm->kinds.table;
    ret->head.is_container = true;
    ret->icap = (uint8_t)icap;
    return ret;
}

static inline bool mx_table_is_plain(const mx_t *vm, const mx_obj_table_t *tbl) {
    return tbl->head.kind != vm->kinds.udata;
}

static inline void mx_table_adopt(mx_obj_table_t *tbl, mx_table_entry_t *entries, uint8_t size) {
    tbl->entries = entries;
    tbl->size = size;
    tbl->has_entries = entries != NULL;
}

static inline mx_udata_header_t *mx_table_udata(const mx_obj_table_t *tbl) {
    return (mx_udata_header_t *)(uintptr_t)tbl->hidden;
}

void mx_table_udata_resize(mx_t *vm, mx_obj_table_t *tbl, size_t size);
void mx_table_udata_free(mx_t *vm, mx_obj_table_t *tbl);

mx_obj_table_t *mx_table_new(mx_t *vm);
mx_obj_table_t *mx_table_new_udata(mx_t *vm, size_t size, uint32_t nuv);
mx_obj_table_t *mx_table_new_short(mx_t *vm);
mx_obj_table_t *mx_table_new_snug(mx_t *vm, uint8_t size);
mx_obj_table_t *mx_table_new_sized(mx_t *vm, uint32_t narray, uint32_t nhash);
mx_obj_table_t *mx_table_new_pack(mx_t *vm, const mx_obj_t *src, uint32_t count, bool has_n);
mx_obj_table_t *mx_table_new_list(mx_t *vm, const mx_obj_t *src, uint32_t count);
mx_kind_t mx_table_uniform_of(const mx_obj_t *objs, uint32_t n);
mx_table_entry_t *mx_table_entries_new(mx_t *vm, uint8_t size);
void mx_table_entries_free(mx_t *vm, const mx_obj_table_t *tbl);
void mx_table_set(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_obj_t value);
bool mx_table_hash_put_int(mx_t *vm, mx_obj_table_t *restrict tbl, int64_t key, mx_obj_t value);
int32_t mx_table_hash_set(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t raw, mx_obj_t value);
uint32_t mx_table_hash_keep(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t key);
void mx_table_hash_reserve(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t count);
void mx_table_array_extend(mx_t *vm, mx_obj_table_t *restrict tbl, mx_kind_t kind);
void mx_table_array_push(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t value);
void mx_table_array_append(mx_t *vm, mx_obj_table_t *restrict tbl, mx_obj_t value);
void mx_table_array_free(mx_t *vm, mx_obj_table_t *tbl);
void mx_table_array_reserve(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t cap);
void mx_table_put(mx_t *vm, mx_obj_table_t *restrict tbl, size_t i, mx_obj_t value);
void mx_table_make_mixed(mx_t *vm, mx_obj_table_t *restrict tbl, mx_kind_t cand);
void mx_table_retype(mx_t *vm, mx_obj_table_t *restrict tbl);
bool mx_table_compact(mx_t *vm, mx_obj_table_t *restrict tbl);
mx_kind_t mx_table_uniform(const mx_obj_table_t *tbl);
void mx_table_array_grow(mx_t *vm, mx_obj_table_t *restrict tbl, uint32_t cap, mx_kind_t kind);
uint32_t mx_table_look_ahead(const mx_obj_table_t *tbl) __attribute__((noinline));
uint32_t mx_table_empty_ahead(const mx_table_entry_t *entries);

#if defined(__SSE2__)
typedef int16_t mx_table_lane_t __attribute__((vector_size(16)));

static inline mx_table_lane_t mx_table_nil_lane(const mx_table_entry_t *e) {
    mx_table_lane_t kinds = (mx_table_lane_t) {
        (int16_t)e[0].key_kind,
        (int16_t)e[1].key_kind,
        (int16_t)e[2].key_kind,
        (int16_t)e[3].key_kind,
        (int16_t)e[4].key_kind,
        (int16_t)e[5].key_kind,
        (int16_t)e[6].key_kind,
        (int16_t)e[7].key_kind,
    };
    return (mx_table_lane_t)(kinds == MX_KIND_NIL);
}

static inline uint32_t mx_table_nil_bits(const mx_table_entry_t *e) {
    return (uint32_t)__builtin_ia32_pmovmskb128(__builtin_ia32_packsswb128(mx_table_nil_lane(e), mx_table_nil_lane(e + 8)));
}
#endif
mx_table_pair_t mx_table_pairs_hash_from(mx_t *vm, mx_obj_table_t *tbl, size_t slot);
mx_table_pair_t mx_table_pairs_array_from(mx_t *vm, mx_obj_table_t *tbl, size_t astart);
mx_table_pair_t mx_table_pairs_next(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key);
mx_table_next_t mx_table_next(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key);
uint32_t mx_table_key_hash(mx_obj_t key);
bool mx_table_key_eq(mx_obj_t a, mx_obj_t b);
mx_obj_t mx_table_get(mx_obj_table_t *tbl, mx_obj_t key);
mx_table_slot_t mx_table_get_string_slot(mx_obj_table_t *tbl, mx_obj_t key);
mx_table_slot_t mx_table_get_string_slot_slow(mx_obj_table_t *tbl, mx_obj_t key);
mx_obj_t mx_table_get_slow(mx_obj_table_t *tbl, mx_obj_t key);
int32_t mx_table_hash_slot(mx_obj_table_t *tbl, mx_obj_t key);
void mx_table_hash_grow(mx_t *vm, mx_obj_table_t *restrict tbl);
void mx_table_extend_len(mx_obj_table_t *restrict tbl, uint32_t from);
mx_table_steal_t mx_table_hash_steal(mx_obj_table_t *restrict tbl, uint32_t key);
bool mx_table_is_index(const mx_obj_table_t *tbl, int64_t key);
bool mx_table_is_walked(const mx_obj_table_t *tbl, int64_t key);
uint32_t mx_table_array_want(const mx_obj_table_t *tbl, int64_t key);
bool mx_table_array_absorb(mx_t *vm, mx_obj_table_t *restrict tbl, int64_t key);

static inline void mx_table_put_inline(mx_t *vm, mx_obj_table_t *restrict tbl, size_t i, mx_obj_t value) {
    if (tbl->akind == value.kind) {
        mx_table_vals(tbl)[i] = value.val;
    } else if (tbl->akind == MX_KIND_MIXED) {
        mx_table_objs(tbl)[i] = value;
    } else {
        mx_table_put(vm, tbl, i, value);
    }
}

static inline bool mx_table_is_looked(const mx_obj_table_t *tbl, const mx_str_t *key) {
    const mx_table_entry_t *e = &tbl->entries[key->look & (mx_table_hash_cap(tbl) - 1)];
    return e->key.bits == (uint64_t)(uintptr_t)key && e->key_kind == MX_KIND_STRING;
}

static inline mx_obj_t mx_table_get_inline(mx_obj_table_t *tbl, mx_obj_t key) {
    if (key.kind == MX_KIND_INT) {
        uint64_t at = (uint64_t)key.val.i64 - 1;
        if (at < (uint64_t)tbl->array_len) {
            return mx_table_at(tbl, at);
        }
    } else if (key.kind == MX_KIND_STRING && tbl->entries != NULL) {
        mx_str_t *buf = (mx_str_t *)mx_ref_obj(key.val.ref);
        uint32_t hash = buf->hash;
        if (mx_table_is_looked(tbl, buf)) {
            return mx_table_entry_val(&tbl->entries[buf->look & (mx_table_hash_cap(tbl) - 1)]);
        } else if (!buf->is_rope && hash != 0 && (tbl->names & mx_table_name_bit(hash)) == 0) {
            return mx_obj_of_nil();
        } else if (!buf->is_rope && hash != 0) {
            size_t len = mx_table_hash_cap(tbl);
            size_t look = hash & (len - 1);
            for (size_t probe = 0; probe < len; probe++) {
                const mx_table_entry_t *e = &tbl->entries[look];
                if (e->key_kind == MX_KIND_STRING && e->hash == hash) {
                    if (e->key.bits == key.val.bits) {
                        buf->look = (uint32_t)look;
                        return mx_table_entry_val(e);
                    }
                    break;
                } else if (e->key_kind == MX_KIND_NIL) {
                    return mx_obj_of_nil();
                }
                look = (look + 1) & (len - 1);
            }
        }
    }
    return mx_table_get_slow(tbl, key);
}

#endif

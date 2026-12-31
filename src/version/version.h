
#pragma once

#if !defined(MX_HEADER_VERSION)
#define MX_HEADER_VERSION

#include "../ir/ir.h"
#include "../vm/vm.h"

#if !defined(MX_RESUME_WAYS)
#define MX_RESUME_WAYS 4
#endif

#define MX_KIND_CELL ((mx_kind_t)0x8000)
#define MX_KIND_CELL_ANY ((mx_kind_t)0xffff)
#define MX_KIND_SLOT ((mx_kind_t)0xfffe)
#define MX_VERSION_KINDS_INLINE 64
typedef uint8_t mx_resume_kind_t;
enum {
    MX_RESUME_VALUES,
    MX_RESUME_BRANCH,
    MX_RESUME_AT,
    MX_RESUME_VOID,
    MX_RESUME_ENTRY,
    MX_RESUME_RETURN,
};

typedef struct mx_resume_way_t mx_resume_way_t;
typedef struct mx_resume_cache_t mx_resume_cache_t;
typedef struct mx_kind_vec_t mx_kind_vec_t;
typedef struct mx_versions_t mx_versions_t;
typedef struct mx_version_table_t mx_version_table_t;
typedef struct mx_version_key_t mx_version_key_t;
typedef struct mx_version_tier_t mx_version_tier_t;

struct mx_resume_way_t {
    uint64_t key;
    uint8_t *code;
};

struct __attribute__((packed)) mx_resume_cache_t {
    uint64_t key;
    uint8_t *code;
    mx_resume_way_t *more;
};

struct mx_resume_t {
    mx_resume_cache_t cache;
    uint64_t back_key;
    union {
        uint8_t *back;
        uint8_t *next_ip;
    };
    uint32_t want;
    uint16_t out;
    mx_resume_kind_t kind;
    uint8_t meta;
    bool is_override: 1;
    bool has_cell_out: 1;
    bool is_meta: 1;
    uint16_t nkinds;
    uint32_t site_at;
    uint32_t resume_at;
    mx_version_t *rb;
    const mx_kind_t *kinds;
    mx_ir_block_t *site;
};

struct mx_version_t {
    uint8_t *code;
    mx_ir_block_t *block;
    const mx_kind_t *kinds;
    const mx_kind_t *out;
    const mx_version_tier_t *tier;
    uint32_t start_at;
    uint32_t key_hash;
    uint32_t frame;
    uint32_t code_len;
    uint16_t nkinds;
    uint16_t nout;
    uint16_t nparams;
    uint16_t nexact;
    bool is_hooked: 1;
    bool is_vararg: 1;
};

struct mx_version_tier_t {
    uint8_t *jit_code;
    uint8_t *jit_head;
    uint64_t opt_mixed;
    mx_opt_fields_t *opt_fields;
    bool is_loop: 1;
    bool has_head_miss: 1;
    bool is_opt: 1;
    bool is_opt_off: 1;
    bool is_opt_careful: 1;
    bool is_opt_append: 1;
    bool has_opt_append: 1;
    bool is_opt_alt: 1;
    bool has_opt_alt: 1;
    bool is_opt_merged: 1;
    bool has_opt_fork: 1;
    bool is_wide: 1;
    bool is_lean: 1;
    uint8_t heat;
    uint8_t opt_flips;
    uint32_t opt_appends;
    uint32_t lean_runs;
    uint8_t opt_tries;
    uint8_t opt_entries;
    uint8_t opt_rounds;
    uint8_t opt_learns;
    uint8_t recompiles;
    uint8_t links;
    uint16_t opt_wait;
    uint16_t misses;
};

extern const mx_version_tier_t mx_version_tier_none;

struct mx_kind_vec_t {
    const mx_kind_t *ptr;
    uint32_t len;
    uint32_t hash;
};

struct mx_versions_t {
    mx_version_t **ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_version_table_t {
    mx_version_t **ptr;
    uint32_t cap;
};

struct mx_version_cache_t {
    mx_version_cache_t *next;
    mx_versions_t list;
    mx_version_table_t table;
};

struct mx_version_key_t {
    mx_kind_t *kinds;
    uint32_t nkinds;
    mx_kind_t inline_kinds[MX_VERSION_KINDS_INLINE];
};

static inline bool mx_kind_is_cell(mx_kind_t kind) {
    return (kind & MX_KIND_CELL) != 0;
}

static inline bool mx_kind_is_open(mx_kind_t kind) {
    return (kind & MX_KIND_CELL) != 0 && kind != MX_KIND_SLOT;
}

static inline bool mx_kind_is_known(mx_kind_t kind) {
    return (kind & MX_KIND_CELL) == 0 || (kind != MX_KIND_SLOT && kind != MX_KIND_CELL_ANY);
}

static inline mx_kind_t mx_kind_plain(mx_kind_t kind) {
    return kind & (mx_kind_t)~MX_KIND_CELL;
}

static inline bool mx_kind_is_number(mx_kind_t kind) {
    return kind == MX_KIND_INT || kind == MX_KIND_FLOAT;
}

static inline bool mx_version_is_same(const mx_kind_t *a, const mx_kind_t *b, uint32_t n) {
    uint32_t i = 0;
    while (i < n && a[i] == b[i]) {
        i += 1;
    }
    return i == n;
}

mx_location_range_t mx_resume_range(const mx_resume_t *rec);
mx_ir_block_t *mx_resume_side(const mx_resume_t *rec, bool is_true);
mx_ir_block_t *mx_resume_target(const mx_resume_t *rec);
uint32_t mx_version_kinds_hash(const mx_kind_t *kinds, uint32_t n);
const mx_kind_t *mx_version_kinds_intern(mx_t *vm, const mx_kind_t *kinds, uint32_t n, uint32_t hash);
void mx_version_caches_free(mx_version_cache_t *cache);
void mx_version_kinds_free(mx_t *vm);
uintptr_t *mx_version_slot(mx_t *vm, mx_ir_block_t *block);
uint32_t mx_version_key_hash(uint32_t kinds_hash, uint32_t start_at, bool is_hooked);
void mx_version_cache_add(mx_version_cache_t *cache, mx_version_t *rb);
void mx_version_slot_add(mx_t *vm, uintptr_t *slot, mx_version_t *rb);
bool mx_version_matches(const mx_version_t *rb, const mx_kind_t *kinds, uint32_t nkinds, uint32_t start_at, bool is_hooked);
mx_version_t *mx_version_cache_find(const mx_version_cache_t *cache, uint32_t hash, const mx_kind_t *kinds, uint32_t nkinds, uint32_t start_at, bool is_hooked);
mx_version_t *mx_version_new(mx_t *vm, mx_ir_block_t *block, const mx_kind_t *kinds, uint32_t nkinds, uint32_t start_at, uint32_t key_hash);
mx_version_tier_t *mx_version_tier_new(mx_version_t *rb) __attribute__((noinline));

static inline mx_version_tier_t *mx_version_tier(mx_version_t *rb) {
    if (rb->tier == &mx_version_tier_none) {
        return mx_version_tier_new(rb);
    } else {
        return (mx_version_tier_t *)rb->tier;
    }
}

mx_version_t *mx_version_twin(mx_t *vm, const mx_version_t *rb);
mx_version_t *mx_version_for_at(mx_t *vm, mx_ir_block_t *block, const mx_kind_t *kinds, uint32_t nkinds, uint32_t start_at);

void mx_version_key_init(mx_version_key_t *key, uint32_t n);
void mx_version_key_free(mx_version_key_t *key);
void mx_version_key_copy(mx_version_key_t *key, const mx_kind_t *kinds, uint32_t nkinds, bool is_resumed);
void mx_version_key_live(mx_t *vm, mx_version_key_t *key, mx_ir_block_t *target);
void mx_version_kinds_prune(mx_kind_t *kinds, uint32_t n, const mx_ir_block_t *target);
void mx_version_key_outs(mx_version_key_t *key, uint32_t out, const mx_kind_t *outs, uint32_t nouts);
mx_version_t *mx_version_edge(mx_t *vm, const mx_kind_t *kinds, uint32_t nkinds, mx_ir_block_t *target);
mx_version_t *mx_version_values(mx_t *vm, const mx_resume_t *rec, const mx_kind_t *outs, uint32_t nouts, bool is_resumed);
mx_version_t *mx_version_branch(mx_t *vm, const mx_resume_t *rec, bool is_true, bool is_resumed);
mx_version_t *mx_version_at(mx_t *vm, const mx_resume_t *rec, const mx_kind_t *outs, uint32_t nouts, bool is_resumed);
mx_version_t *mx_version_site(mx_t *vm, mx_ir_block_t *block, const mx_kind_t *kinds, uint32_t nkinds, uint32_t at);
mx_version_t *mx_version_again(mx_t *vm, mx_version_t *rb, bool is_resumed);
mx_version_t *mx_version_entry(mx_t *vm, mx_ir_block_t *block, const mx_obj_t *args, uint32_t nargs);
mx_version_t *mx_version_entry_slow(mx_t *vm, mx_ir_block_t *block, const mx_obj_t *args, uint32_t nargs, uint64_t short_key) __attribute__((noinline));
mx_version_t *mx_version_args(mx_t *vm, mx_ir_block_t *block, const mx_kind_t *kinds, uint32_t nargs);
mx_version_t *mx_version_args_slow(mx_t *vm, mx_ir_block_t *block, const mx_kind_t *kinds, uint32_t nargs, uint64_t short_key) __attribute__((noinline));

static inline uint64_t mx_version_kinds_key(const mx_kind_t *kinds, uint32_t n) {
    uint64_t key = (uint64_t)(n + 1) << 48;
    if (n <= 3) {
        for (uint32_t i = 0; i < n; i++) {
            key |= (uint64_t)kinds[i] << (16 * i);
        }
        return key;
    } else if (n <= 6) {
        for (uint32_t i = 0; i < n; i++) {
            if (kinds[i] > 0xff) {
                return 0;
            }
            key |= (uint64_t)kinds[i] << (8 * i);
        }
        return key;
    } else if (n < MX_VERSION_KINDS_INLINE) {
        for (uint32_t i = 1; i < n; i++) {
            if (kinds[i] != kinds[0]) {
                return 0;
            }
        }
        return key | kinds[0];
    } else {
        return 0;
    }
}

#endif

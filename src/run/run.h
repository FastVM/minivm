
#pragma once

#if !defined(MX_HEADER_RUN)
#define MX_HEADER_RUN

#include "hop.h"
#include "thread.h"
#include "../version/version.h"
#include "../value/kind.h"
#include "../vm/vm.h"

#define MX_RUN_SLACK 64
#define MX_RUN_ERROR_ROOM 16384
#define MX_RUN_SMALL 16
#define MX_RUN_MAX_CHAIN 2000
#define MX_RUN_C_DEPTH 200
#define MX_RUN_MSGH_ROOM 20
#define MX_RUN_WILD 4
#define MX_RUN_THREAD_MAX 4
#define MX_RUN_KEY_HOOKED (UINT64_C(1) << 63)
#define MX_RUN_KEY_RESUMED (UINT64_C(1) << 62)
#define MX_RUN_SLOT_APPENDED (UINT32_MAX - 1)

typedef uint8_t mx_run_status_t;
enum {
    MX_RUN_OK,
    MX_RUN_YIELD,
    MX_RUN_ERROR,
};

typedef uint8_t mx_run_start_t;
enum {
    MX_RUN_START_INIT,
    MX_RUN_START_CALL,
    MX_RUN_START_RESUME,
};

typedef struct mx_run_entry_t mx_run_entry_t;
typedef struct mx_run_result_t mx_run_result_t;
typedef struct mx_run_found_t mx_run_found_t;
typedef struct mx_run_eq_t mx_run_eq_t;
typedef struct mx_run_meta_call_t mx_run_meta_call_t;

struct mx_run_entry_t {
    mx_thread_t *thread;
    mx_version_t *rb;
    const mx_obj_t *args;
    uint32_t base;
    uint32_t nargs;
    mx_run_start_t start;
    bool is_nested: 1;
};

struct mx_run_result_t {
    mx_obj_t error;
    mx_run_status_t status;
};

struct mx_run_found_t {
    mx_obj_t value;
    bool is_found: 1;
};

struct mx_run_eq_t {
    bool is_eq: 1;
    bool is_known: 1;
};

struct mx_run_meta_call_t {
    mx_obj_t fn;
    mx_obj_t self;
    bool is_call: 1;
};

static inline mx_obj_t mx_run_arg(const mx_code_arg_t *arg, const mx_val_t *base) {
    if ((arg->tag & 1) != 0) {
        return mx_obj_of_raw((mx_kind_t)(arg->tag >> 1), (mx_val_t) { .bits = arg->value });
    } else {
        return mx_obj_of_raw((mx_kind_t)(arg->tag >> 1), base[arg->value]);
    }
}

static inline __attribute__((always_inline)) const mx_table_entry_t *mx_run_class_entry(const mx_t *vm, const mx_obj_table_t *meta, const mx_str_t *key) {
    size_t at = (size_t)meta->hint - 1;
    if (meta->entries == NULL || at >= mx_table_hash_cap(meta)) {
        return NULL;
    }
    const mx_table_entry_t *index = &meta->entries[at];
    if (index->key.bits != vm->meta_get.key.val.bits || index->key_kind != MX_KIND_STRING || index->val_kind != vm->kinds.table) {
        return NULL;
    }
    const mx_obj_table_t *class = mx_ref_obj(index->val.ref);
    if (class->entries == NULL || !mx_table_is_looked(class, key)) {
        return NULL;
    } else {
        return &class->entries[key->look & (mx_table_hash_cap(class) - 1)];
    }
}

static inline bool mx_run_is_past(const mx_obj_table_t *tbl, int64_t at) {
    if ((uint64_t)at < (uint64_t)tbl->array_len) {
        return mx_table_kind_at(tbl, (size_t)at) == MX_KIND_NIL;
    } else {
        return at >= 0 && !tbl->has_index_hash;
    }
}

static inline bool mx_run_is_text(const mx_str_t *a, const mx_str_t *b) {
    return a->len == b->len && memcmp(a->buf, b->buf, a->len) == 0;
}

static inline uint64_t mx_run_key_flags(mx_t *vm, bool is_resumed) {
    return ((uint64_t)vm->is_hooked * MX_RUN_KEY_HOOKED) | ((uint64_t)is_resumed * MX_RUN_KEY_RESUMED);
}

static inline mx_val_t *mx_run_reserve(mx_t *vm, mx_val_t *base, uint32_t above) {
    mx_thread_t *th = vm->thread;
    uint32_t boff = (uint32_t)(base - th->slots);
    mx_thread_reserve(vm, th, boff + above);
    return th->slots + boff;
}

static inline uint64_t mx_run_key1(mx_t *vm, mx_kind_t kind, bool is_resumed) {
    return mx_version_kinds_key(&kind, 1) | mx_run_key_flags(vm, is_resumed);
}

static inline uint8_t *mx_run_cache_find(const mx_resume_cache_t *cache, uint64_t key) {
    if (cache->code != NULL && cache->key == key) {
        return cache->code;
    } else if (cache->more != NULL) {
        for (uint32_t i = 0; i < MX_RESUME_WAYS - 1; i++) {
            if (cache->more[i].code != NULL && cache->more[i].key == key) {
                return cache->more[i].code;
            }
        }
    }
    return NULL;
}

static inline bool mx_run_cache_is_wild(const mx_resume_cache_t *cache) {
    return cache->more != NULL && cache->more[MX_RESUME_WAYS - 1].key >= MX_RUN_WILD;
}

static inline uint8_t *mx_run_cache_take(const mx_resume_cache_t *cache, uint64_t key) {
    if (cache->more != NULL) {
        for (uint32_t i = 0; i < MX_RESUME_WAYS - 1; i++) {
            if (cache->more[i].code != NULL && cache->more[i].key == key) {
                mx_resume_way_t way = cache->more[i];
                mx_resume_cache_t *own = (mx_resume_cache_t *)cache;
                own->more[i] = (mx_resume_way_t) { .key = own->key, .code = own->code };
                own->key = way.key;
                own->code = way.code;
                return way.code;
            }
        }
    }
    return NULL;
}

static inline bool mx_run_rest_fits(const uint8_t *code, uint32_t n, const mx_rets_t *rets) {
    const mx_version_t *crb = mx_code_version(code);
    for (uint32_t p = n; p < crb->nparams; p++) {
        mx_kind_t want;
        if (p + 1 < crb->nkinds) {
            want = crb->kinds[p + 1];
        } else {
            want = MX_KIND_NIL;
        }
        mx_kind_t got;
        if (p - n < rets->len) {
            got = rets->vals[p - n].kind;
        } else {
            got = MX_KIND_NIL;
        }
        if (want != got) {
            return false;
        }
    }
    return true;
}

static inline void mx_run_rets_blank(mx_t *vm) {
    for (uint32_t i = 0; i < vm->rets.len; i++) {
        vm->rets.vals[i] = mx_obj_of_nil();
    }
}

void mx_run_cache_put(mx_t *vm, mx_unit_t *owner, mx_resume_cache_t *cache, uint64_t key, uint8_t *code);
void mx_run_rec_put(mx_t *vm, const mx_resume_t *rec, uint64_t key, uint8_t *code);
mx_ffi_fast_t *mx_run_fast_of(const mx_t *vm, mx_ffi_t *fn);
bool mx_run_cells_stale(const mx_resume_t *rec, const mx_val_t *base);
void mx_run_cells_write(const mx_resume_t *rec, mx_val_t *base, const mx_kind_t *kinds, uint32_t n);
mx_obj_t mx_run_meta_index_of(mx_t *vm, mx_obj_table_t *meta);
mx_run_found_t mx_run_index_chain(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key);
bool mx_run_chain_level(const mx_obj_table_t *tbl, uint32_t hash, mx_code_level_t *level);
bool mx_run_chain_of(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_code_chain_t *chain);
bool mx_run_chain_same(const mx_code_chain_t *a, const mx_code_chain_t *b);
void mx_run_chain_note(mx_t *vm, const mx_version_t *rb, mx_code_get_sk_t *op, mx_obj_table_t *tbl) __attribute__((noinline));
mx_code_class_t mx_run_class_of(mx_t *vm, const mx_obj_table_t *tbl);
mx_run_found_t mx_run_get(mx_t *vm, mx_obj_t t, mx_obj_t key);
mx_obj_t mx_run_call_handler(mx_t *vm, mx_obj_t fn);
mx_code_way_t *mx_run_call_refill(mx_t *vm, mx_obj_t fn, mx_code_way_t *ways);
bool mx_run_is_new_raw(mx_t *vm, const mx_obj_table_t *tbl);
bool mx_run_set_is_raw(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key);
int32_t mx_run_set_str(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_obj_t value);
bool mx_run_set_fits(const mx_obj_table_t *tbl, mx_obj_t key, mx_kind_t kind);
mx_obj_t mx_run_set_raw(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key, mx_obj_t value, uint32_t *slot);
mx_run_eq_t mx_run_eq_raw(mx_t *vm, mx_obj_t a, mx_obj_t b);
mx_run_meta_call_t mx_run_meta_closure(mx_t *vm, mx_op_t op, const mx_obj_t *args);
mx_ffi_t *mx_run_std_arith(mx_op_t op);
bool mx_run_is_plain_operands(mx_t *vm, mx_op_t op, const mx_obj_t *args);
mx_obj_t mx_run_op_key(mx_t *vm, mx_op_t op);
mx_run_meta_call_t mx_run_arith_closure(mx_t *vm, mx_op_t op, const mx_obj_t *args);
mx_version_t *mx_run_push(mx_t *vm, mx_thread_t *th, uint32_t p, uintptr_t link, const mx_resume_t *rec, mx_obj_t fn, const mx_obj_t *args, uint32_t n);
mx_ffi_t *mx_run_std_meta(const mx_t *vm, mx_op_t op);
mx_run_meta_call_t mx_run_eq_closure(mx_t *vm, mx_obj_t a, mx_obj_t b);
mx_code_way_t *mx_run_ways_new(const mx_version_t *rb);
mx_code_way_t *mx_run_meta_ways_at(mx_t *vm, const mx_version_t *rb, uint8_t *ip);
void mx_run_meta_way_note(mx_t *vm, const mx_version_t *rb, mx_code_way_t *ways, mx_op_t op, mx_obj_t a, mx_obj_t fn, uint8_t *code);
void mx_run_spill(mx_val_t *base, uint32_t frame, const mx_obj_t *extra, uint32_t n);
bool mx_run_site_is_prim(const mx_resume_t *rec) __attribute__((noinline));
uint8_t *mx_run_call_code(mx_t *vm, const mx_version_t *rb, mx_code_call_lua_t *op, mx_ir_block_t *block, uint64_t key, uint32_t total) __attribute__((noinline));
void mx_run_settle_room(mx_code_call_lua_t *op);
mx_num_fn_t *mx_run_math_of(mx_ffi_fast_t *fast);
bool mx_run_is_iter_site(const mx_t *vm, const mx_code_call_t *op, const mx_kind_t *kinds);
void mx_run_settle_call(const mx_t *vm, mx_code_call_t *op, const mx_kind_t *kinds);
const mx_table_entry_t *mx_run_find_str(mx_t *vm, mx_obj_table_t *tbl, mx_obj_t key) __attribute__((noinline));
mx_version_t *mx_run_thread(mx_t *vm, mx_version_t *rb) __attribute__((noinline));
void mx_run_resettle(const mx_t *vm, mx_code_call_t *op) __attribute__((noinline));
void mx_run_settle(const mx_t *vm, uint8_t *ip, const mx_kind_t *kinds, uint8_t *code) __attribute__((noinline));
bool mx_run_is_std_index(const mx_t *vm, mx_op_t op, mx_obj_t handler);
bool mx_run_is_next_site(const mx_code_call_t *op, mx_ffi_fast_t *fast);
bool mx_run_is_inext_site(const mx_code_call_t *op, mx_ffi_fast_t *fast);
bool mx_run_is_type_site(const mx_code_call_t *op, mx_ffi_fast_t *fast);
bool mx_run_is_yield_site(const mx_code_call_t *op, mx_ffi_t *ffi);
bool mx_run_is_resume_site(const mx_code_call_t *op, mx_ffi_t *ffi);
bool mx_run_is_resumable(const mx_thread_t *co);
mx_obj_t mx_run_overflow(mx_t *vm);
mx_obj_t mx_run_c_overflow(mx_t *vm);
mx_obj_t mx_run_hook_vals(mx_t *vm, mx_thread_t *th, const mx_resume_t *rec, const mx_obj_t *vals, uint32_t n) __attribute__((noinline));
mx_obj_t mx_run_msgh(mx_t *vm, mx_obj_t handler, mx_obj_t err);
mx_obj_t mx_run_wrap_error(mx_t *vm, const mx_resume_t *rec, mx_obj_t err);
bool mx_run_collect(mx_t *vm);
mx_run_result_t mx_run_body(mx_t *vm, const mx_run_entry_t *entry) __attribute__((aligned(4096)));

mx_obj_t mx_call(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args);
mx_obj_t mx_pcall(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args, mx_obj_t handler);
mx_run_result_t mx_call_nested(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args, mx_obj_t handler, mx_link_tag_t tag);
mx_run_result_t mx_resume(mx_t *vm, mx_thread_t *co, uint32_t nargs, const mx_obj_t *args);
void mx_call_pend(mx_t *vm, mx_run_pending_kind_t kind, mx_obj_t fn, mx_obj_t extra, mx_thread_t *thread, uint32_t nargs, const mx_obj_t *args);
mx_obj_t mx_call_meta(mx_t *vm, mx_obj_t fn, uint32_t nargs, const mx_obj_t *args);
mx_obj_t *mx_call_args(mx_t *vm);
mx_obj_t *mx_call_results(mx_t *vm, uint32_t n);

#endif

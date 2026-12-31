
#pragma once

#if !defined(MX_HEADER_VM)
#define MX_HEADER_VM

#include "../value/val.h"

#define MX_VERSION "0.1.0"
#define MX_KIND_MIXED ((mx_kind_t)0xffff)
#define MX_KIND_DEAD_KEY ((mx_kind_t)0xfffd)
#define MX_ARENA_CHUNK_BYTES ((size_t)1 << 20)
#define MX_UNIT_ARENA_FIRST ((size_t)1 << 10)
#define MX_ARENA_POOL_CLASSES 12
#define MX_ARENA_POOL_BYTES ((size_t)4 << 20)
#define MX_STACK_POOL_MAX 1024
#define MX_ARENA_ALIGN ((size_t)8)
#define MX_MEM_RESERVE_BYTES ((size_t)4 << 20)
#define MX_MEM_RESERVE_CHUNKS 2
#define MX_VM_INT_STRS 1024
#define MX_VM_STR_CACHE 16384
#define MX_VM_CHUNK_CACHE 256
#define MX_VM_WHERE_CACHE 16
#define MX_ERROR_WHERE_CAP 96
#define MX_VM_FNV_OFFSET 0x811c9dc5
#define MX_VM_FNV_PRIME 0x01000193
#define MX_VM_HASH_MULT UINT64_C(0x9E3779B97F4A7C15)
#define MX_STATS_HOPS 224
#define MX_JIT_SPILL_WORDS 400
#define MX_JIT_LANE_WORDS 4

#if !defined(MX_JIT_THRESHOLD_DEFAULT)
#define MX_JIT_THRESHOLD_DEFAULT 10
#endif

typedef uint16_t mx_kind_t;
enum {
    MX_KIND_NIL,
    MX_KIND_BOOLEAN,
    MX_KIND_INT,
    MX_KIND_FLOAT,
    MX_KIND_STRING,
    MX_KIND_CLOSURE,
    MX_KIND_FFI,
    MX_KIND_BLOCK,
    MX_KIND_ERROR,
    MX_KIND_LIGHTUSERDATA,
    MX_KIND_VARARGS,
    MX_KIND_FIRST_DATA,
};

typedef uint8_t mx_opt_phase_t;
enum {
    MX_OPT_PHASE_BUILD,
    MX_OPT_PHASE_OPTIMIZE,
    MX_OPT_PHASE_SCHEDULE,
    MX_OPT_PHASE_ALLOC,
    MX_OPT_PHASE_EMIT,
    MX_OPT_PHASE_COUNT,
};

typedef struct mx_arena_t mx_arena_t;
typedef struct mx_arena_chunk_t mx_arena_chunk_t;
typedef struct mx_str_t mx_str_t;
typedef struct mx_t mx_t;
typedef struct mx_error_t mx_error_t;
typedef struct mx_ir_block_t mx_ir_block_t;
typedef struct mx_ir_func_t mx_ir_func_t;
typedef struct mx_obj_closure_t mx_obj_closure_t;
typedef struct mx_obj_upval_t mx_obj_upval_t;
typedef struct mx_obj_table_t mx_obj_table_t;
typedef struct mx_obj_t mx_obj_t;
typedef struct mx_obj_head_t mx_obj_head_t;
typedef struct mx_obj_cfn_t mx_obj_cfn_t;
typedef struct mx_thread_t mx_thread_t;
typedef struct mx_version_t mx_version_t;
typedef struct mx_version_cache_t mx_version_cache_t;
typedef struct mx_unit_t mx_unit_t;
typedef struct mx_unit_slots_t mx_unit_slots_t;
typedef struct mx_unit_pins_t mx_unit_pins_t;
typedef struct mx_unit_chunks_t mx_unit_chunks_t;
typedef struct mx_unit_ref_t mx_unit_ref_t;
typedef struct mx_resume_t mx_resume_t;
typedef struct mx_location_range_t mx_location_range_t;
typedef struct mx_kind_info_t mx_kind_info_t;
typedef struct mx_scratch_t mx_scratch_t;
typedef struct mx_lua_t mx_lua_t;
typedef struct mx_lua_hook_t mx_lua_hook_t;
typedef struct mx_gc_t mx_gc_t;
typedef struct mx_std_state_t mx_std_state_t;
typedef struct mx_kind_vec_t mx_kind_vec_t;
typedef struct mx_std_api_t mx_std_api_t;
typedef int32_t mx_std_fn_t(mx_std_state_t *ls);
typedef int32_t mx_std_kfn_t(mx_std_state_t *ls, int32_t status, intptr_t ctx);

struct mx_arena_chunk_t {
    mx_arena_chunk_t *next;
    size_t used;
    size_t limit;
    size_t size;
};

#define MX_ARENA_HEADER ((sizeof(mx_arena_chunk_t) + MX_ARENA_ALIGN - 1) & ~(MX_ARENA_ALIGN - 1))

typedef struct mx_arena_pool_t mx_arena_pool_t;
typedef struct mx_stack_pool_t mx_stack_pool_t;

struct mx_arena_pool_t {
    mx_arena_chunk_t *free[MX_ARENA_POOL_CLASSES];
    size_t bytes;
    size_t live;
    size_t idle;
};

struct mx_stack_pool_t {
    mx_val_t *free;
    size_t len;
};

struct mx_arena_t {
    mx_arena_chunk_t *chunks;
    mx_arena_chunk_t *spare;
    mx_arena_pool_t *pool;
    size_t next_bytes;
    size_t held_bytes;
    uint32_t total;
    uint32_t pad;
    uint32_t allocs;
    uint32_t hops;
    uint32_t blocks;
    uint32_t sealed;
    uint32_t branches;
    uint32_t sources;
    uint32_t names;
    bool is_tracking: 1;
};

typedef struct mx_arena_mark_t mx_arena_mark_t;

struct mx_arena_mark_t {
    mx_arena_chunk_t *chunk;
    size_t used;
};

typedef struct mx_chunk_cache_t mx_chunk_cache_t;
typedef struct mx_rep_cache_t mx_rep_cache_t;
typedef struct mx_error_where_t mx_error_where_t;
typedef struct mx_where_cache_t mx_where_cache_t;

struct mx_error_where_t {
    char text[MX_ERROR_WHERE_CAP];
    uint32_t len;
};

struct mx_where_cache_t {
    const mx_resume_t *site;
    mx_error_where_t where;
};

struct mx_rep_cache_t {
    const mx_str_t *src;
    mx_str_t *out;
    int64_t count;
};

struct mx_chunk_cache_t {
    const char *src;
    const char *file;
    mx_ir_block_t *entry;
    mx_unit_t *unit;
    uint32_t len;
    uint32_t hash;
};

typedef void mx_ffi_t(mx_t *vm, size_t nargs, mx_obj_t *args);
typedef bool mx_ffi_fast_t(mx_t *vm, size_t nargs, mx_obj_t *args);

typedef struct mx_ffi_fast_reg_t mx_ffi_fast_reg_t;

struct mx_ffi_fast_reg_t {
    mx_ffi_t *ffi;
    mx_ffi_fast_t *fast;
};

struct mx_obj_t {
    mx_kind_t kind;
    mx_val_t val;
};

typedef uint8_t mx_run_pending_kind_t;
enum {
    MX_RUN_PENDING_KIND_CALL,
    MX_RUN_PENDING_KIND_OVER,
    MX_RUN_PENDING_KIND_PROTECT,
    MX_RUN_PENDING_KIND_PROTECT_MSGH,
    MX_RUN_PENDING_KIND_CALLCC,
    MX_RUN_PENDING_KIND_RESUME,
    MX_RUN_PENDING_KIND_RESUME_WRAP,
    MX_RUN_PENDING_KIND_YIELD,
    MX_RUN_PENDING_KIND_KJUMP,
    MX_RUN_PENDING_KIND_YIELDK,
    MX_RUN_PENDING_KIND_YIELD_OUT,
};

struct mx_obj_head_t {
    uint16_t kind: 16;
    uint8_t mark: 8;
    uint8_t age: 2;
    bool is_container: 1;
    bool is_pinned: 1;
    bool is_forwarded: 1;
    bool is_old: 1;
    bool is_final: 1;
    bool is_black: 1;
};

_Static_assert(sizeof(mx_obj_head_t) == 4, "head layout");

typedef uint8_t mx_hook_event_t;
enum {
    MX_HOOK_EVENT_STEP,
    MX_HOOK_EVENT_CALL,
    MX_HOOK_EVENT_RETURN,
    MX_HOOK_EVENT_TAIL,
    MX_HOOK_EVENT_RETURN_VALS,
};

typedef bool mx_gc_finalizer_t(mx_t *vm);
typedef mx_obj_t mx_hook_cb_t(mx_t *vm, mx_thread_t *th, const mx_resume_t *at, mx_hook_event_t event);
typedef mx_obj_t mx_tbc_cb_t(mx_t *vm, mx_thread_t *th, uint32_t from, mx_obj_t err);
typedef void mx_cont_cb_t(mx_t *vm, mx_obj_t k);
typedef mx_obj_t mx_halt_cb_t(mx_t *vm);

typedef struct mx_kinds_t mx_kinds_t;
typedef struct mx_meta_std_t mx_meta_std_t;
typedef struct mx_tbc_t mx_tbc_t;
typedef struct mx_tbcs_t mx_tbcs_t;
typedef struct mx_run_pending_t mx_run_pending_t;
typedef struct mx_pending_cont_t mx_pending_cont_t;
typedef struct mx_pending_t mx_pending_t;
typedef struct mx_hooks_t mx_hooks_t;
typedef struct mx_arenas_t mx_arenas_t;
typedef struct mx_code_scratch_t mx_code_scratch_t;
typedef struct mx_lower_t mx_lower_t;
typedef struct mx_lower_scratch_t mx_lower_scratch_t;
typedef struct mx_rets_t mx_rets_t;
typedef struct mx_rets_stack_t mx_rets_stack_t;
typedef struct mx_std_error_t mx_std_error_t;
typedef struct mx_kind_vecs_t mx_kind_vecs_t;
typedef struct mx_str_list_t mx_str_list_t;
typedef struct mx_interns_t mx_interns_t;
typedef struct mx_stats_t mx_stats_t;
typedef struct mx_holds_t mx_holds_t;

struct mx_holds_t {
    mx_obj_t *ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_kinds_t {
    mx_kind_info_t *ptr;
    uint32_t len;
    uint32_t cap;
    mx_kind_t table;
    mx_kind_t cfn;
    mx_kind_t udata;
    mx_kind_t thread;
    mx_kind_t upval;
};

struct mx_meta_std_t {
    mx_ffi_t *fn;
    mx_obj_t key;
};

struct mx_tbc_t {
    mx_obj_t value;
    mx_thread_t *thread;
    uint32_t at;
};

struct mx_tbcs_t {
    mx_tbc_t *ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_run_pending_t {
    mx_obj_t fn;
    mx_obj_t extra;
    mx_thread_t *thread;
    uint32_t nargs;
    uint32_t kept;
    mx_run_pending_kind_t kind;
};

struct mx_pending_cont_t {
    mx_std_kfn_t *k;
    intptr_t ctx;
    int32_t status;
};

struct mx_pending_t {
    mx_run_pending_t call;
    mx_obj_t *args;
    mx_pending_cont_t cont;
    uint32_t cap;
    bool is_set: 1;
    bool is_ok: 1;
    bool is_cont: 1;
};

struct mx_hooks_t {
    mx_gc_finalizer_t *gc_finalizer;
    mx_hook_cb_t *debug;
    mx_tbc_cb_t *tbc_unwind;
    mx_cont_cb_t *cont_done;
    mx_halt_cb_t *halt;
};

struct mx_arenas_t {
    mx_arena_t ir;
    mx_arena_t code;
    mx_arena_t scratch;
};

struct mx_unit_slots_t {
    uintptr_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_unit_pins_t {
    mx_unit_t **ptr;
    size_t len;
    size_t cap;
};

struct mx_unit_chunks_t {
    uint32_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_unit_ref_t {
    mx_obj_table_t *ptr;
    mx_unit_ref_t *next;
    bool is_shared: 1;
};

struct mx_unit_t {
    mx_unit_t *next;
    mx_arena_t arena;
    const uint64_t *words;
    char *text;
    mx_str_t *source;
    mx_version_cache_t *caches;
    mx_unit_slots_t slots;
    mx_unit_pins_t pins;
    mx_unit_chunks_t jit_chunks;
    mx_unit_t *last_pinner;
    mx_ir_func_t *onlys;
    mx_unit_ref_t *refs;
    uint32_t pin_count;
    uint8_t mark;
    uint8_t old_mark;
    bool is_doomed: 1;
    bool has_old: 1;
    bool has_young_ref: 1;
};

struct mx_code_scratch_t {
    uint8_t *ptr;
    size_t cap;
};

struct mx_lower_scratch_t {
    mx_lower_t *state;
    mx_kind_t *types;
    bool *fresh;
    uint32_t cap;
};

struct mx_rets_t {
    mx_obj_t *vals;
    uint32_t len;
    uint32_t cap;
};

struct mx_rets_stack_t {
    mx_rets_t *ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_std_error_t {
    mx_obj_t value;
    bool is_set: 1;
};

struct mx_kind_vecs_t {
    mx_kind_vec_t *ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_str_list_t {
    mx_str_t **ptr;
    uint32_t len;
    uint32_t cap;
};

struct mx_interns_t {
    mx_str_t **slots;
    uint32_t used;
    uint32_t tombs;
    uint32_t cap;
    mx_str_list_t young;
};

struct mx_stats_t {
    uint32_t versions;
    uint32_t version_bytes;
    uint32_t recs[8];
    uint64_t deliver_fast;
    uint64_t deliver_resumed_fast;
    uint64_t deliver_found;
    uint64_t deliver_new;
    uint64_t deliver_void;
    uint64_t sk_hit;
    uint64_t sk_miss;
    uint64_t call_lua;
    uint64_t call_ffi;
    uint64_t call_fast;
    uint32_t jit_versions;
    uint32_t jit_again;
    uint64_t jit_bytes;
    uint64_t jit_ns;
    uint32_t opt_compiles;
    uint32_t opt_fails;
    uint64_t opt_nodes;
    uint64_t opt_hops;
    uint64_t opt_bytes;
    uint64_t opt_ns[MX_OPT_PHASE_COUNT];
    uint64_t jit_enters;
    uint64_t jit_exits[MX_STATS_HOPS];
};

typedef struct mx_jit_t mx_jit_t;
typedef struct mx_jit_bit_t mx_jit_bit_t;
typedef struct mx_jit_layout_t mx_jit_layout_t;
typedef struct mx_jit_exit_t mx_jit_exit_t;
typedef struct mx_jit_label_t mx_jit_label_t;
typedef struct mx_jit_pend_t mx_jit_pend_t;
typedef struct mx_jit_refs_t mx_jit_refs_t;
typedef struct mx_jit_chunk_t mx_jit_chunk_t;
typedef struct mx_opt_t mx_opt_t;
typedef struct mx_opt_note_t mx_opt_note_t;
typedef struct mx_opt_fields_t mx_opt_fields_t;

struct mx_jit_chunk_t {
    uint32_t owners;
    uint32_t next;
};

struct mx_jit_refs_t {
    uintptr_t *ptr;
    size_t len;
    size_t cap;
};

struct mx_jit_exit_t {
    uint8_t *ip;
    mx_val_t *base;
};

typedef mx_jit_exit_t mx_jit_enter_t(mx_val_t *base, mx_t *vm, uint8_t *target);

struct mx_jit_bit_t {
    uint32_t off;
    uint8_t mask;
};

struct mx_jit_layout_t {
    mx_jit_bit_t hash_room;
    mx_jit_bit_t hash_size;
    mx_jit_bit_t table_int_hash;
    mx_jit_bit_t table_index_hash;
    mx_jit_bit_t head_barrier;
    mx_jit_bit_t head_black;
    mx_jit_bit_t rec_cell_out;
    mx_jit_bit_t str_rope;
    mx_jit_bit_t str_interned;
    mx_jit_bit_t pending_ok;
    mx_jit_bit_t pending_set;
    mx_jit_bit_t vm_hooked;
};

typedef uint8_t mx_jit_handoff_t;
enum {
    MX_JIT_HANDOFF_NONE,
    MX_JIT_HANDOFF_PENDING,
    MX_JIT_HANDOFF_FAIL,
    MX_JIT_HANDOFF_DELIVER,
};

struct mx_jit_t {
    mx_jit_enter_t *enter;
    uint8_t *back;
    mx_version_t *rb;
    const mx_resume_t *hand_rec;
    const mx_obj_t *hand_vals;
    mx_obj_t hand_err;
    uint32_t hand_cw;
    uint32_t hand_n;
    mx_jit_handoff_t handoff;
    uint8_t *mem;
    uint8_t *hot;
    uint8_t *cold;
    uint8_t *hot_end;
    uint8_t *cold_end;
    uint8_t *hot_base;
    uint8_t *cold_base;
    uint8_t *stub_end;
    mx_jit_chunk_t *chunks;
    uint32_t nchunks;
    uint32_t nfresh;
    uint32_t cur;
    uint32_t free;
    uint8_t *exit;
    uint8_t *link;
    uint8_t *blank;
    void **slots;
    mx_jit_label_t *labels;
    mx_jit_pend_t *pend;
    mx_opt_t *opt;
    mx_jit_refs_t refs;
    uintptr_t hop_keys[512];
    uint8_t hop_vals[512];
    uint64_t room[64];
    mx_jit_layout_t layout;
    uint64_t spill[MX_JIT_SPILL_WORDS];
    uint64_t lanes[MX_JIT_LANE_WORDS];
    uint64_t deep;
    uint64_t deep_max;
    uint64_t miss_at;
    const mx_opt_note_t *miss_note;
    uint64_t miss_ref;
    uint32_t threshold;
    uint64_t wait;
    uint32_t heat;
    uint32_t far;
    uint32_t appends;
    uint32_t pokes;
    uint32_t poll_len;
    bool is_lean: 1;
};

struct mx_t {
    mx_kinds_t kinds;

    mx_meta_std_t meta_call;
    mx_meta_std_t meta_get;
    mx_meta_std_t meta_set;
    mx_meta_std_t meta_eq;
    mx_obj_t weak_mode_key;

    mx_hooks_t hooks;
    const mx_ffi_fast_reg_t *fasts;
    mx_tbcs_t tbcs;
    mx_pending_t pending;
    mx_lua_t *lua_state;

    mx_arenas_t arenas;
    mx_scratch_t *scratch;
    mx_code_scratch_t code_scratch;
    mx_lower_scratch_t lower_scratch;
    void *const *hops;

    mx_unit_t *units;
    mx_unit_t *unit;
    mx_unit_t *unit_spare;
    size_t unit_nspare;
    mx_arena_pool_t unit_pool;
    uint32_t next_block_id;
    mx_stats_t stats;

    mx_gc_t *restrict gc;
    uint32_t no_gc;
    bool is_gc_pending;

    mx_thread_t *main;
    mx_thread_t *thread;
    mx_stack_pool_t stack_pool;
    uint64_t run_token;
    uint64_t token_cur;
    uint32_t call_depth;
    uint32_t nhooks;

    mx_rets_t rets;
    mx_rets_stack_t rets_saved;
    mx_rets_t tmp;
    mx_std_error_t std_error;
    mx_holds_t holds;
    mx_holds_t consts;

    mx_kind_vecs_t kind_vecs;

    mx_interns_t interns;
    mx_obj_t char_strs[256];
    uint64_t str_cache[MX_VM_STR_CACHE];
    mx_rep_cache_t rep_cache[64];
    mx_str_t *int_strs[MX_VM_INT_STRS];
    mx_chunk_cache_t chunk_cache[MX_VM_CHUNK_CACHE];
    mx_where_cache_t where_cache[MX_VM_WHERE_CACHE];

    mx_jit_t jit;

    mx_t *mem_next;
    uint8_t interrupt;
    bool is_gc_stopped: 1;
    bool is_hooked: 1;
    bool is_mem_low: 1;
    bool has_sources: 1;
};

typedef struct mx_vm_opts_t mx_vm_opts_t;

struct mx_vm_opts_t {
    uint32_t jit_threshold;
    bool is_jit_off: 1;
};

bool mx_mem_refill(void);
bool mx_mem_yield(void);
void mx_mem_release(void);
void mx_mem_flag_low(void);
void mx_mem_attach(mx_t *vm);
void mx_mem_detach(mx_t *vm);
void mx_mem_exhausted(void);
void *mx_mem_recover(void *ptr, size_t size, bool is_zeroed);
void *mx_mem_alloc(size_t size);
void *mx_mem_calloc(size_t size);
void *mx_mem_realloc(void *ptr, size_t size);
bool mx_mem_fits(size_t size);
void mx_mem_free(void *ptr);
char *mx_mem_strdup(const char *str);

mx_arena_t mx_arena_new(bool is_tracking, size_t first_bytes);
size_t mx_arena_pool_class(const mx_arena_t *arena, size_t bytes);
mx_arena_chunk_t *mx_arena_chunk_new(mx_arena_t *arena, size_t bytes);
bool mx_arena_is_huge(const mx_arena_t *arena, size_t bytes);
void mx_arena_chunk_free(mx_arena_chunk_t *chunk, bool is_huge);
void mx_arena_chunk_drop(mx_arena_t *arena, mx_arena_chunk_t *chunk);
void mx_arena_pool_free(mx_arena_pool_t *pool);
size_t mx_arena_pool_max(const mx_arena_pool_t *pool);
void mx_arena_pool_trim(mx_arena_pool_t *pool);
void *mx_arena_take_slow(mx_arena_t *arena, size_t size, size_t align);
const char *mx_arena_strdup(mx_arena_t *arena, const char *str);
mx_arena_mark_t mx_arena_mark(const mx_arena_t *arena);
void mx_arena_release(mx_arena_t *arena, mx_arena_mark_t mark);
void mx_arena_free(mx_arena_t *arena);
void mx_arena_reset(mx_arena_t *arena);
void mx_arena_reset_slow(mx_arena_t *arena);
void mx_arena_trim(mx_arena_t *arena);

bool mx_gc_verify_failed(const mx_t *vm);
mx_t *mx_vm_new(mx_vm_opts_t opts);
void mx_vm_free(mx_t *vm);

static inline size_t mx_arena_aligned(const mx_arena_chunk_t *chunk, size_t align) {
    return (chunk->used + align - 1) & ~(align - 1);
}

static inline __attribute__((always_inline)) void *mx_arena_take(mx_arena_t *arena, size_t size, size_t align) {
    mx_arena_chunk_t *cur = arena->chunks;
    if (cur != NULL && !arena->is_tracking && mx_arena_aligned(cur, align) + size <= cur->limit) {
        size_t at = mx_arena_aligned(cur, align);
        cur->used = at + size;
        return (uint8_t *)cur + at;
    } else {
        return mx_arena_take_slow(arena, size, align);
    }
}

static inline void *mx_arena_alloc(mx_arena_t *arena, size_t size) {
    return mx_arena_take(arena, size, MX_ARENA_ALIGN);
}

static inline void *mx_arena_alloc_bytes(mx_arena_t *arena, size_t size) {
    return mx_arena_take(arena, size, 1);
}

static inline void *mx_arena_alloc_back(mx_arena_t *arena, size_t size) {
    mx_arena_chunk_t *cur = arena->chunks;
    size_t bytes = (size + MX_ARENA_ALIGN - 1) & ~(MX_ARENA_ALIGN - 1);
    if (cur != NULL && !arena->is_tracking && cur->used + bytes <= cur->limit) {
        cur->limit -= bytes;
        return (uint8_t *)cur + cur->limit;
    } else {
        return mx_arena_alloc(arena, size);
    }
}

static inline bool mx_arena_extend(mx_arena_t *arena, const void *ptr, size_t size, size_t grown) {
    mx_arena_chunk_t *cur = arena->chunks;
    if (cur != NULL && ptr != NULL && (const uint8_t *)ptr + size == (const uint8_t *)cur + cur->used && cur->used - size + grown <= cur->limit) {
        cur->used += grown - size;
        return true;
    } else {
        return false;
    }
}

static inline size_t mx_unit_bytes(const mx_unit_t *unit) {
    return unit->arena.held_bytes;
}

static inline size_t mx_vm_hash_slot(uint64_t key, size_t cap) {
    return (size_t)((key * MX_VM_HASH_MULT) >> 32) & (cap - 1);
}

uint32_t mx_vm_grown_cap(uint32_t cap, uint32_t n);
mx_obj_t *mx_vm_rets_reserve_slow(mx_t *vm, uint32_t n) __attribute__((noinline));

static inline __attribute__((always_inline)) mx_obj_t *mx_vm_rets_reserve(mx_t *vm, uint32_t n) {
    if (n > vm->rets.cap) {
        return mx_vm_rets_reserve_slow(vm, n);
    } else {
        return vm->rets.vals;
    }
}

void mx_vm_rets_set(mx_t *vm, const mx_obj_t *vals, uint32_t n);
void mx_vm_rets_prepend(mx_t *vm, mx_obj_t first, const mx_obj_t *vals, uint32_t n);
void mx_vm_rets_push(mx_t *vm);
void mx_vm_rets_pop(mx_t *vm);
mx_obj_t *mx_vm_tmp_reserve(mx_t *vm, uint32_t n);
void mx_vm_hold(mx_t *vm, mx_obj_t v);
mx_obj_t mx_vm_release(mx_t *vm);
void mx_vm_keep(mx_t *vm, mx_obj_t v);
mx_obj_t *mx_vm_pending_args(mx_t *vm, uint32_t n);

#endif

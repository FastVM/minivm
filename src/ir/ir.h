
#pragma once

#if !defined(MX_HEADER_IR)
#define MX_HEADER_IR

#include "../value/error.h"
#include "../value/obj.h"
#include "../value/string.h"

#define MX_IR_INSTR_MAX_ARGS 4
#define MX_IR_TABLE_HINT_BITS 16
#define MX_IR_TABLE_HINT_MASK ((1 << MX_IR_TABLE_HINT_BITS) - 1)
#define MX_IR_TABLE_HINT_BYTES 5
#define MX_IR_ENC_INT 4
#define MX_IR_ENC_WORD 5
#define MX_IR_UV_MAX 10
#define MX_IR_ARG_MAX (1 + MX_IR_UV_MAX)
#define MX_IR_RANGE_MAX (3 * sizeof(uint32_t))
#define MX_IR_BLOCK_FIRST_LOG2 8
#define MX_IR_BRANCH_MAX_ARGS 260
#define MX_IR_FRAME_WORDS 2
#define MX_IR_WANT_MULTI UINT32_MAX
#define MX_IR_HIDDEN_PACK_NAME "(vararg table)"
#define MX_IR_POS_NONE UINT32_MAX
#define MX_IR_NAME_KIND_BITS 3
#define MX_IR_NAME_KIND_MASK ((1 << MX_IR_NAME_KIND_BITS) - 1)

typedef uint8_t mx_ir_arg_type_t;
enum {
    MX_IR_ARG_TYPE_NONE,
    MX_IR_ARG_TYPE_REG,
    MX_IR_ARG_TYPE_LIT,
    MX_IR_ARG_TYPE_SPREAD,
};

typedef uint8_t mx_ir_branch_opcode_t;
enum {
    MX_IR_BRANCH_OPCODE_FALL,
    MX_IR_BRANCH_OPCODE_JUMP,
    MX_IR_BRANCH_OPCODE_BOOL,
    MX_IR_BRANCH_OPCODE_IF_LT,
    MX_IR_BRANCH_OPCODE_IF_LE,
    MX_IR_BRANCH_OPCODE_IF_EQ,
    MX_IR_BRANCH_OPCODE_RETURN,
    MX_IR_BRANCH_OPCODE_UPVAL_GET,
    MX_IR_BRANCH_OPCODE_TABLE_GET,
    MX_IR_BRANCH_OPCODE_CALL,
    MX_IR_BRANCH_OPCODE_IF_INT,
};

typedef uint8_t mx_ir_instr_opcode_t;
enum {
    MX_IR_INSTR_OPCODE_MOVE,
    MX_IR_INSTR_OPCODE_ADD,
    MX_IR_INSTR_OPCODE_SUB,
    MX_IR_INSTR_OPCODE_MUL,
    MX_IR_INSTR_OPCODE_DIV,
    MX_IR_INSTR_OPCODE_IDIV,
    MX_IR_INSTR_OPCODE_MOD,
    MX_IR_INSTR_OPCODE_POW,
    MX_IR_INSTR_OPCODE_CONCAT,
    MX_IR_INSTR_OPCODE_BAND,
    MX_IR_INSTR_OPCODE_BOR,
    MX_IR_INSTR_OPCODE_BXOR,
    MX_IR_INSTR_OPCODE_SHL,
    MX_IR_INSTR_OPCODE_SHR,
    MX_IR_INSTR_OPCODE_NEG,
    MX_IR_INSTR_OPCODE_BNOT,
    MX_IR_INSTR_OPCODE_TABLE_LEN,
    MX_IR_INSTR_OPCODE_TABLE_NEW,
    MX_IR_INSTR_OPCODE_TABLE_SET,
    MX_IR_INSTR_OPCODE_CLOSURE,
    MX_IR_INSTR_OPCODE_VARARGS,
    MX_IR_INSTR_OPCODE_UNPACK,
    MX_IR_INSTR_OPCODE_UPVAL_SET,
    MX_IR_INSTR_OPCODE_CLOSE,
    MX_IR_INSTR_OPCODE_KEEP,
    MX_IR_INSTR_OPCODE_LINE,
};

typedef uint8_t mx_ir_closures_t;
enum {
    MX_IR_CLOSURES_NONE,
    MX_IR_CLOSURES_ONE,
    MX_IR_CLOSURES_MANY,
};

typedef struct mx_ir_local_t mx_ir_local_t;
typedef struct mx_ir_locals_t mx_ir_locals_t;
typedef struct mx_ir_var_t mx_ir_var_t;
typedef struct mx_ir_upval_t mx_ir_upval_t;
typedef struct mx_ir_arg_t mx_ir_arg_t;
typedef struct mx_ir_pos_t mx_ir_pos_t;
typedef struct mx_ir_branch_t mx_ir_branch_t;
typedef struct mx_ir_term_t mx_ir_term_t;
typedef struct mx_ir_instr_t mx_ir_instr_t;
typedef struct mx_ir_cursor_t mx_ir_cursor_t;
typedef struct mx_ir_op_t mx_ir_op_t;
typedef struct mx_ir_step_t mx_ir_step_t;
typedef struct mx_ir_uv_t mx_ir_uv_t;
typedef struct mx_ir_range_read_t mx_ir_range_read_t;
typedef struct mx_ir_blocks_t mx_ir_blocks_t;
typedef struct mx_ir_branch_args_t mx_ir_branch_args_t;

struct mx_ir_local_t {
    const char *name;
    uint32_t reg;
    uint32_t start;
    uint32_t stop;
    bool is_param: 1;
    bool is_pack: 1;
};

struct mx_ir_locals_t {
    mx_ir_local_t *ptr;
    uint32_t len;
};

struct mx_ir_var_t {
    bool is_assigned: 1;
};

struct mx_ir_upval_t {
    const char *name;
    mx_ir_var_t *var;
    uint32_t index;
    bool is_local: 1;
};

struct mx_ir_func_t {
    mx_ir_block_t *head;
    mx_unit_t *unit;
    const mx_source_t *source;
    mx_kind_t *upval_seen;
    const mx_ir_upval_t *upvals;
    uint64_t *live;
    mx_version_t *entry1;
    uint64_t entry1_key;
    mx_obj_closure_t *only;
    mx_ir_func_t *next_only;
    mx_ir_locals_t locals;
    uint32_t nblocks;
    uint32_t start;
    uint32_t stop;
    uint32_t nupvals;
    uint32_t nregs;
    uint32_t nparams;
    mx_ir_closures_t closures;
    bool is_vararg: 1;
    bool has_cells: 1;
    bool has_upval_set: 1;
    bool is_hidden: 1;
    bool keeps_varargs: 1;
    bool has_live: 1;
};

struct mx_ir_arg_t {
    union {
        mx_obj_t lit;
        struct {
            union {
                struct {
                    mx_kind_t kind;
                    mx_ir_arg_type_t type;
                    uint32_t word;
                };
                uint64_t head;
            };
            union {
                uint64_t reg;
                mx_val_t val;
            };
        };
    };
};

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the head of an argument is written as one word");

_Static_assert(sizeof(mx_ir_arg_t) == sizeof(mx_obj_t) && offsetof(mx_ir_arg_t, kind) == offsetof(mx_obj_t, kind) && offsetof(mx_ir_arg_t, val) == offsetof(mx_obj_t, val), "the type and the word of an argument are in the padding of its literal");

struct mx_ir_pos_t {
    uint64_t start;
    uint64_t names;
};

_Static_assert(MX_VARHINT_FOR_ITERATOR < 1 << MX_IR_NAME_KIND_BITS, "the kind of a name shares a word with its index");

struct mx_ir_branch_t {
    mx_ir_pos_t range;
    mx_ir_block_t *targets[2];
    mx_ir_arg_t *args;
    mx_ir_arg_t out;
    uint32_t want;
    mx_ir_branch_opcode_t op;
};

struct mx_ir_term_t {
    mx_ir_block_t *targets[2];
    const uint8_t *args_enc;
    const uint64_t *words;
    mx_ir_arg_t out;
    uint32_t want;
    uint16_t arg_count;
    mx_ir_branch_opcode_t op;
};

struct mx_ir_instr_t {
    mx_ir_pos_t range;
    mx_ir_arg_t *args;
    mx_ir_arg_t out;
    mx_ir_instr_opcode_t op;
};

struct mx_ir_cursor_t {
    uint32_t off;
    mx_ir_arg_t args[MX_IR_INSTR_MAX_ARGS + 1];
};

struct mx_ir_block_t {
    uint8_t *code;
    mx_ir_func_t *func;
    union {
        uint64_t uses;
        uint64_t live;
    };
    union {
        uint64_t kills;
        uintptr_t versions;
    };
    uint32_t links[2];
    uint32_t id;
    uint32_t code_len;
    uint16_t branch_len;
    mx_ir_branch_opcode_t branch_op;
    uint8_t cap_log2;
    bool is_func: 1;
    bool is_main: 1;
    bool is_marked: 1;
    bool is_head: 1;
};

struct mx_ir_op_t {
    mx_ir_arg_t *args;
    mx_ir_arg_t out;
    mx_ir_instr_opcode_t op;
    uint8_t nargs;
};

struct mx_ir_step_t {
    mx_ir_op_t instr;
    uint32_t at;
    bool is_valid: 1;
};

struct mx_ir_uv_t {
    uint64_t value;
    const uint8_t *next;
};

struct mx_ir_range_read_t {
    mx_location_range_t range;
    const uint8_t *next;
};

struct mx_ir_blocks_t {
    mx_ir_block_t **ptr;
    uint32_t len;
    uint32_t cap;
    uint32_t made;
};

struct mx_ir_branch_args_t {
    mx_ir_arg_t args[MX_IR_BRANCH_MAX_ARGS + 1];
    uint16_t n;
};

extern const char *const mx_ir_branch_names[];
extern const char *const mx_ir_instr_names[];

static inline mx_ir_block_t *mx_ir_func_head(mx_ir_block_t *block) {
    return block->func->head;
}

static inline uint32_t mx_ir_block_link(const mx_ir_block_t *target) {
    if (target == NULL) {
        return 0;
    } else {
        return target->id + 1;
    }
}

static inline mx_ir_block_t *mx_ir_block_target(const mx_ir_block_t *block, uint32_t side) {
    if (block->links[side] == 0) {
        return NULL;
    } else {
        return (mx_ir_block_t *)block - block->id + (block->links[side] - 1);
    }
}

static inline void mx_ir_note_seen(mx_kind_t *seen, mx_kind_t kind) {
    if (*seen == MX_KIND_NIL) {
        *seen = kind;
    } else if (*seen != kind) {
        *seen = MX_KIND_MIXED;
    }
}

static inline void mx_ir_func_note_upval(mx_ir_func_t *func, uint32_t index, mx_kind_t kind) {
    mx_ir_note_seen(&func->upval_seen[index], kind);
}

static inline void mx_ir_func_note_closure(mx_ir_func_t *func, mx_obj_closure_t *closure) {
    if (func->closures == MX_IR_CLOSURES_NONE) {
        func->closures = MX_IR_CLOSURES_ONE;
        func->only = closure;
        func->next_only = func->unit->onlys;
        func->unit->onlys = func;
        func->unit->has_young_ref = true;
    } else {
        func->closures = MX_IR_CLOSURES_MANY;
    }
}

static inline bool mx_ir_local_is_hidden_pack(const mx_ir_local_t *local) {
    return local->is_pack && local->name != NULL && strcmp(local->name, MX_IR_HIDDEN_PACK_NAME) == 0;
}

static inline bool mx_ir_func_has_hidden_pack(const mx_ir_func_t *func) {
    for (uint32_t i = 0; i < func->locals.len; i++) {
        if (func->locals.ptr[i].is_pack) {
            return mx_ir_local_is_hidden_pack(&func->locals.ptr[i]);
        }
    }
    return false;
}

void mx_ir_block_grow_slow(mx_t *vm, mx_ir_block_t *block, size_t need) __attribute__((noinline));

static inline void mx_ir_block_grow(mx_t *vm, mx_ir_block_t *block, size_t need) {
    size_t first = (size_t)1 << MX_IR_BLOCK_FIRST_LOG2;
    mx_arena_chunk_t *cur = vm->arenas.scratch.chunks;
    if (block->code == NULL && need <= first && cur != NULL && cur->used + first <= cur->limit && !vm->arenas.scratch.is_tracking) {
        block->code = (uint8_t *)cur + cur->used;
        block->cap_log2 = MX_IR_BLOCK_FIRST_LOG2;
        cur->used += first;
    } else if (need > (size_t)1 << block->cap_log2) {
        mx_ir_block_grow_slow(vm, block, need);
    }
}

static inline uint32_t mx_ir_func_frame(const mx_ir_func_t *func) {
    if (func->has_cells) {
        return func->nregs * 2;
    } else {
        return func->nregs;
    }
}

static inline size_t mx_ir_live_words(const mx_ir_func_t *func) {
    if (func->nregs == 0) {
        return 1;
    } else {
        return ((size_t)func->nregs + 63) / 64;
    }
}

static inline const uint64_t *mx_ir_block_live(const mx_ir_block_t *block) {
    if (block->func->live == NULL) {
        return &block->live;
    } else {
        return block->func->live + mx_ir_live_words(block->func) * block->id;
    }
}

static inline bool mx_ir_live_test(const uint64_t *mask, uint32_t reg) {
    return ((mask[reg >> 6] >> (reg & 63)) & 1) != 0;
}

static inline void mx_ir_live_set(uint64_t *mask, uint32_t reg) {
    mask[reg >> 6] |= UINT64_C(1) << (reg & 63);
}

static inline void mx_ir_block_use(mx_ir_block_t *block, uint64_t reg) {
    if (reg < 64) {
        block->uses |= (UINT64_C(1) << reg) & ~block->kills;
    }
}

static inline void mx_ir_block_kill(mx_ir_block_t *block, uint64_t reg) {
    if (reg < 64) {
        block->kills |= UINT64_C(1) << reg;
    }
}

void *mx_ir_alloc(mx_t *vm, size_t size);
void *mx_ir_alloc_bytes(mx_t *vm, size_t size);
const char *mx_ir_strdup(mx_t *vm, const char *str);
void mx_ir_block_init(mx_t *vm, mx_ir_block_t *block, mx_ir_func_t *func);
mx_ir_func_t *mx_ir_func_new(mx_unit_t *unit, const mx_source_t *source);

uint8_t *mx_ir_put_uv(uint8_t *p, uint64_t v);
uint8_t *mx_ir_put_uv_wide(uint8_t *p, uint64_t v, size_t n);
mx_ir_uv_t mx_ir_get_uv(const uint8_t *p);
uint8_t *mx_ir_put_u16(uint8_t *p, uint16_t v);

static inline uint16_t mx_ir_get_u16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

uint8_t *mx_ir_put_u64(uint8_t *p, uint64_t v);
uint64_t mx_ir_get_u64(const uint8_t *p);
uint64_t mx_ir_zigzag(int64_t v);
int64_t mx_ir_unzigzag(uint64_t v);
uint8_t mx_ir_range_flags(const mx_ir_pos_t *range);
uint8_t *mx_ir_range_write(uint8_t *p, const mx_ir_pos_t *range, uint8_t flags);
mx_ir_range_read_t mx_ir_range_read(const uint8_t *p, uint8_t flags, const mx_ir_func_t *func);

static inline const uint8_t *mx_ir_uv_skip(const uint8_t *p) {
    const uint8_t *at = p;
    while ((at[0] & 0x80) != 0) {
        at += 1;
    }
    return at + 1;
}

static inline const uint8_t *mx_ir_range_skip(const uint8_t *p, uint8_t flags) {
    return p + sizeof(uint32_t) * (1 + (flags & 1u) + ((flags >> 1) & 1u));
}

static inline uint32_t mx_ir_name_word(const char *name) {
    uint32_t word = 0;
    if (name != NULL) {
        memcpy(&word, name - sizeof(word), sizeof(word));
    }
    return word;
}

static inline uint64_t mx_ir_name_of(mx_varname_t name) {
    if (name.kind == MX_VARHINT_NONE) {
        return 0;
    } else {
        return (mx_ir_name_word(name.name) << MX_IR_NAME_KIND_BITS) | name.kind;
    }
}

static inline mx_ir_pos_t mx_ir_pos_of(uint32_t start, mx_varname_t a, mx_varname_t b) {
    return (mx_ir_pos_t) { .start = start, .names = mx_ir_name_of(a) | (mx_ir_name_of(b) << 32) };
}

static inline mx_ir_arg_t mx_ir_arg_of_word(mx_obj_t lit, uint32_t word) {
    return (mx_ir_arg_t) {
        .head = (uint64_t)lit.kind | ((uint64_t)MX_IR_ARG_TYPE_LIT << 16) | ((uint64_t)word << 32),
        .val = lit.val,
    };
}

static inline mx_ir_arg_t mx_ir_arg_of(mx_obj_t lit) {
    return mx_ir_arg_of_word(lit, 0);
}

uint8_t *mx_ir_arg_write(uint8_t *p, mx_ir_arg_t arg);
const uint8_t *mx_ir_arg_read(mx_ir_arg_t *out, const uint8_t *p, const uint64_t *words);

static inline const uint8_t *mx_ir_arg_take(mx_ir_arg_t *out, const uint8_t *p, const uint64_t *words) {
    if (p[0] == MX_IR_ARG_TYPE_REG && p[1] < 0x80) {
        *out = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_REG, .reg = p[1] };
        return p + 2;
    } else {
        return mx_ir_arg_read(out, p, words);
    }
}

static inline uint8_t *mx_ir_block_put_arg(mx_t *vm, mx_ir_block_t *block, uint8_t *p, const mx_ir_arg_t *arg) {
    if (arg->type == MX_IR_ARG_TYPE_REG && arg->reg < 0x80) {
        mx_ir_block_use(block, arg->reg);
        p[0] = MX_IR_ARG_TYPE_REG;
        p[1] = (uint8_t)arg->reg;
        return p + 2;
    } else {
        if (arg->type == MX_IR_ARG_TYPE_LIT && mx_obj_is_string(arg->lit)) {
            mx_vm_keep(vm, arg->lit);
        }
        return mx_ir_arg_write(p, *arg);
    }
}

static inline __attribute__((always_inline)) mx_ir_step_t mx_ir_block_next(const mx_ir_block_t *block, uint32_t limit, mx_ir_cursor_t *cur) {
    if (cur->off >= limit) {
        return (mx_ir_step_t) {};
    }
    uint32_t at = cur->off;
    const uint8_t *head = &block->code[at];
    uint8_t meta = head[1];
    const uint8_t *range_end = mx_ir_range_skip(head + 2, (uint8_t)((meta >> 3) & 3));
    mx_ir_arg_t out;
    const uint8_t *p;
    if ((meta & 0x80) != 0) {
        out = (mx_ir_arg_t) {
            .type = MX_IR_ARG_TYPE_REG,
            .reg = mx_ir_get_u16(range_end),
        };
        p = range_end + 2;
    } else {
        out = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
        p = range_end;
    }
    uint32_t nargs = meta & 7;
    for (uint32_t i = 0; i < nargs; i++) {
        p = mx_ir_arg_take(&cur->args[i], p, block->func->unit->words);
    }
    cur->args[nargs] = (mx_ir_arg_t) { .type = MX_IR_ARG_TYPE_NONE };
    cur->off = (uint32_t)(p - block->code);
    return (mx_ir_step_t) {
        .instr = (mx_ir_op_t) {
            .args = cur->args,
            .out = out,
            .op = head[0],
            .nargs = (uint8_t)nargs,
        },
        .at = at,
        .is_valid = true,
    };
}

uint32_t mx_ir_block_emit(mx_t *vm, mx_ir_block_t *block, const mx_ir_instr_t *instr);
uint8_t *mx_ir_block_operands(mx_ir_block_t *block, uint32_t at);
void mx_ir_block_patch_hint(mx_ir_block_t *block, uint32_t at, uint64_t hint);
void mx_ir_block_retarget(mx_ir_block_t *block, uint32_t at, uint32_t reg, uint64_t kills);
void mx_ir_block_set_branch(mx_t *vm, mx_ir_block_t *block, const mx_ir_branch_t *branch);
mx_ir_term_t mx_ir_block_branch(const mx_ir_block_t *block);
const uint8_t *mx_ir_block_branch_args(const mx_ir_block_t *block);
mx_location_range_t mx_ir_block_range(const mx_ir_block_t *block, uint32_t at);
void mx_ir_branch_args(const mx_ir_term_t *br, mx_ir_branch_args_t *out);
uint8_t *mx_ir_block_sealed(mx_t *vm, const mx_ir_block_t *block);
void mx_ir_blocks_seal(mx_t *vm, mx_ir_blocks_t *blocks, uint32_t from);
void mx_ir_blocks_place(mx_t *vm, mx_ir_blocks_t *blocks, uint32_t from, mx_ir_func_t *func);

void mx_ir_live_use_arg(uint64_t *uevar, const uint64_t *kill, mx_ir_arg_t arg, uint32_t nregs);
const uint8_t *mx_ir_live_arg(uint64_t *uevar, const uint64_t *kill, const uint8_t *p, uint32_t nregs);
void mx_ir_live_use_range(uint64_t *uevar, const uint64_t *kill, uint32_t from, uint32_t to, uint32_t nregs);
void mx_ir_live_local(mx_ir_block_t *block, uint64_t *uevar, uint64_t *kill, uint32_t nregs);
void mx_ir_live_flow(mx_ir_func_t *func, uint32_t nlooped);
void mx_ir_live_flow_wide(mx_t *vm, mx_ir_func_t *func);
void mx_ir_liveness(mx_t *vm, mx_ir_block_t *entry);

void mx_ir_format_arg(mx_str_t *out, mx_ir_arg_t val);
void mx_ir_format_branch(mx_str_t *out, mx_ir_term_t val);
void mx_ir_format_instr(mx_str_t *out, mx_ir_op_t val);
void mx_ir_format_block(mx_str_t *out, mx_ir_block_t *val);

#endif

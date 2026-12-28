
#pragma once

#if !defined(MX_HEADER_LUA_FRONT_DUMP)
#define MX_HEADER_LUA_FRONT_DUMP

#include "../../ir/ir.h"
#include "../../value/string.h"
#include "../../vm/vm.h"

#define MX_DUMP_SIGNATURE "\x1bLua"
#define MX_DUMP_DATA "\x19\x93\r\n\x1a\n"
#define MX_DUMP_CODE "MXIR\x03"
#define MX_DUMP_VERSION 0x55
#define MX_DUMP_FORMAT 0
#define MX_DUMP_INSTR_BYTES 4
#define MX_DUMP_CHECK_INT (-0x5678)
#define MX_DUMP_CHECK_INSTR 0x12345678
#define MX_DUMP_CHECK_FLOAT (-370.5)
#define MX_DUMP_HEADER_MAX 64

typedef uint8_t mx_dump_field_t;
enum {
    MX_DUMP_FIELD_SIGNATURE,
    MX_DUMP_FIELD_VERSION,
    MX_DUMP_FIELD_FORMAT,
    MX_DUMP_FIELD_DATA,
    MX_DUMP_FIELD_INT_SIZE,
    MX_DUMP_FIELD_INT,
    MX_DUMP_FIELD_INSTR_SIZE,
    MX_DUMP_FIELD_INSTR,
    MX_DUMP_FIELD_INTEGER_SIZE,
    MX_DUMP_FIELD_INTEGER,
    MX_DUMP_FIELD_FLOAT_SIZE,
    MX_DUMP_FIELD_FLOAT,
    MX_DUMP_FIELD_CODE,
    MX_DUMP_FIELD_COUNT,
};

typedef uint8_t mx_dump_text_tag_t;
enum {
    MX_DUMP_TEXT_NONE,
    MX_DUMP_TEXT_NEW,
    MX_DUMP_TEXT_SEEN,
};

typedef uint8_t mx_dump_lit_t;
enum {
    MX_DUMP_LIT_NIL,
    MX_DUMP_LIT_FALSE,
    MX_DUMP_LIT_TRUE,
    MX_DUMP_LIT_INT,
    MX_DUMP_LIT_FLOAT,
    MX_DUMP_LIT_STRING,
    MX_DUMP_LIT_FUNC,
    MX_DUMP_LIT_PRIM,
};

typedef uint8_t mx_dump_prim_t;
enum {
    MX_DUMP_PRIM_TABLE_APPEND,
    MX_DUMP_PRIM_PACK,
    MX_DUMP_PRIM_FORPREP_INITIAL,
    MX_DUMP_PRIM_FORPREP_LIMIT,
    MX_DUMP_PRIM_FORPREP_STEP,
    MX_DUMP_PRIM_GLOBAL_FRESH,
    MX_DUMP_PRIM_CLOSE_CHECK,
    MX_DUMP_PRIM_CLOSE_CALL,
    MX_DUMP_PRIM_LIST,
    MX_DUMP_PRIM_COUNT,
};

typedef struct mx_dump_writer_t mx_dump_writer_t;
typedef struct mx_dump_reader_t mx_dump_reader_t;
typedef struct mx_dump_loaded_t mx_dump_loaded_t;
typedef struct mx_dump_header_t mx_dump_header_t;
typedef struct mx_dump_text_t mx_dump_text_t;
typedef struct mx_dump_texts_t mx_dump_texts_t;

struct mx_dump_header_t {
    uint8_t bytes[MX_DUMP_HEADER_MAX];
    size_t ends[MX_DUMP_FIELD_COUNT];
};

struct mx_dump_text_t {
    const char *ptr;
    size_t len;
    const char *name;
    mx_obj_t lit;
};

struct mx_dump_texts_t {
    mx_dump_text_t *ptr;
    size_t len;
    size_t cap;
    size_t *slots;
    size_t nslots;
};

struct mx_dump_writer_t {
    mx_t *vm;
    mx_str_t *out;
    mx_dump_texts_t texts;
    bool is_bad: 1;
    bool is_strip: 1;
};

struct mx_dump_reader_t {
    mx_t *vm;
    const uint8_t *p;
    const uint8_t *end;
    const mx_source_t *source;
    const mx_ir_func_t *func;
    mx_dump_texts_t texts;
    mx_ir_blocks_t blocks;
    uint32_t depth;
    bool is_bad: 1;
    bool is_truncated: 1;
};

struct mx_dump_loaded_t {
    mx_ir_block_t *entry;
    const char *error;
};

extern mx_ffi_t *const mx_dump_prims[MX_DUMP_PRIM_COUNT];
extern const char *const mx_dump_field_errors[MX_DUMP_FIELD_COUNT];

void mx_dump_header_put(mx_dump_header_t *h, mx_dump_field_t field, const void *data, size_t len);
void mx_dump_header_init(mx_dump_header_t *h);
const char *mx_dump_header_check(const char *data, size_t len);

void mx_dump_texts_add(mx_dump_texts_t *texts, mx_dump_text_t text);
void mx_dump_texts_rehash(mx_dump_texts_t *texts);
void mx_dump_texts_free(mx_dump_texts_t *texts);
void mx_dump_uv(mx_dump_writer_t *w, uint64_t v);
void mx_dump_text(mx_dump_writer_t *w, const char *data, size_t len);
void mx_dump_name(mx_dump_writer_t *w, const char *name);
void mx_dump_range(mx_dump_writer_t *w, const mx_location_range_t *range);
void mx_dump_lit(mx_dump_writer_t *w, mx_obj_t v);
void mx_dump_arg(mx_dump_writer_t *w, mx_ir_arg_t arg);
uint32_t mx_dump_index(const mx_ir_blocks_t *blocks, const mx_ir_block_t *block);
void mx_dump_func(mx_dump_writer_t *w, mx_ir_block_t *head);
mx_str_t *mx_dump_function(mx_t *vm, mx_ir_block_t *head, bool is_strip);

uint64_t mx_dump_read_uv(mx_dump_reader_t *r);
const uint8_t *mx_dump_read_bytes(mx_dump_reader_t *r, size_t len);
void mx_dump_read_limit(mx_dump_reader_t *r, uint64_t n);
mx_dump_text_t *mx_dump_read_text(mx_dump_reader_t *r);
const char *mx_dump_read_name(mx_dump_reader_t *r);
mx_location_range_t mx_dump_read_range(mx_dump_reader_t *r);
mx_obj_t mx_dump_read_lit(mx_dump_reader_t *r, uint8_t tag);
mx_ir_arg_t mx_dump_read_arg(mx_dump_reader_t *r, uint32_t nregs);
bool mx_dump_is_lit(mx_ir_arg_t arg, mx_kind_t kind);
bool mx_dump_is_index(mx_ir_arg_t arg, uint64_t limit);
bool mx_dump_args_ok(const mx_ir_arg_t *args, uint32_t nargs, bool can_spread, bool can_prim, bool can_block);
bool mx_dump_instr_ok(mx_dump_reader_t *r, mx_ir_instr_opcode_t op, bool has_out, const mx_ir_arg_t *args, uint32_t nargs, bool is_entry);
bool mx_dump_instr_shape_ok(const mx_ir_func_t *func, mx_ir_instr_opcode_t op, bool has_out, const mx_ir_arg_t *args, uint32_t nargs, bool is_entry);
bool mx_dump_prim_ok(const mx_ir_arg_t *args, uint32_t nargs);
bool mx_dump_is_flow(uint8_t op);
bool mx_dump_branch_ok(mx_dump_reader_t *r, const mx_ir_branch_t *br, const mx_ir_arg_t *args, uint32_t nargs);
bool mx_dump_branch_shape_ok(const mx_ir_func_t *func, const mx_ir_branch_t *br, const mx_ir_arg_t *args, uint32_t nargs);
bool mx_dump_is_kept(const mx_ir_func_t *func, uint64_t reg);
bool mx_dump_uses_kept(const mx_ir_func_t *func, const mx_ir_arg_t *args, uint32_t from, uint32_t nargs);
bool mx_dump_kept_instr_ok(const mx_ir_func_t *func, mx_ir_instr_opcode_t op, const mx_ir_arg_t *out, const mx_ir_arg_t *args, uint32_t nargs, bool is_entry);
bool mx_dump_kept_branch_ok(const mx_ir_func_t *func, const mx_ir_branch_t *br, const mx_ir_arg_t *args, uint32_t nargs);
void mx_dump_read_block(mx_dump_reader_t *r, mx_ir_block_t **blocks, uint32_t i);
mx_ir_block_t *mx_dump_read_func(mx_dump_reader_t *r);
mx_dump_loaded_t mx_dump_load(mx_t *vm, const char *data, size_t len);

#endif

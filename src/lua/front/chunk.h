
#pragma once

#if !defined(MX_HEADER_LUA_FRONT_CHUNK)
#define MX_HEADER_LUA_FRONT_CHUNK

#include "../../ir/ir.h"
#include "../../value/error.h"
#include "../../vm/vm.h"

#define MX_CHUNK_CACHE_MAX_LEN (64 * 1024)
#define MX_CHUNK_INLINE_MAX 256

typedef struct mx_chunk_compiled_t mx_chunk_compiled_t;

struct mx_chunk_compiled_t {
    mx_ir_block_t *entry;
    mx_error_t *error;
};

uint32_t mx_chunk_hash(const char *src, uint32_t len);
void mx_chunk_text_drop(mx_unit_t *unit);
void mx_chunk_slot_drop(mx_chunk_cache_t *slot);
mx_chunk_compiled_t mx_chunk_compile(mx_t *vm, const char *src, uint32_t len, const char *file);
mx_chunk_compiled_t mx_chunk_compile_owned(mx_t *vm, const char *src, uint32_t len, const char *file, mx_str_t *owner);

#endif

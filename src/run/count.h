
#pragma once

#if !defined(MX_HEADER_RUN_COUNT)
#define MX_HEADER_RUN_COUNT

#include "hop.h"

#if !defined(MX_HOP_STAT)
#define MX_HOP_STAT 0
#endif

#define MX_COUNT_SPAN ((size_t)1 << 18)
#define MX_COUNT_TOP 40

typedef struct mx_count_t mx_count_t;
typedef struct mx_count_row_t mx_count_row_t;

struct mx_count_t {
    uint64_t singles[MX_HOP_COUNT];
    uint64_t pairs[MX_HOP_COUNT * MX_HOP_COUNT];
    uint8_t ids[MX_COUNT_SPAN];
    uintptr_t low;
    mx_hop_t last;
};

struct mx_count_row_t {
    uint64_t count;
    uint32_t at;
};

extern const char *const mx_count_names[MX_HOP_COUNT];
extern mx_count_t *mx_count_state;

void mx_count_open(void *const *hops);
void mx_count_print(void);
int mx_count_order(const void *a, const void *b);
uint64_t mx_count_rows(mx_count_row_t *rows, const uint64_t *counts, uint32_t n);

static inline void mx_count_hop(const uint8_t *ip) {
    mx_hop_t hop = mx_count_state->ids[(uintptr_t)mx_code_hop(ip) - mx_count_state->low];
    mx_count_state->singles[hop] += 1;
    mx_count_state->pairs[mx_count_state->last * MX_HOP_COUNT + hop] += 1;
    mx_count_state->last = hop;
}

#endif

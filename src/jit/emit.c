
#include "cc.h"

uint8_t *mx_jit_entry_of(const mx_jit_cc_t *cc, uint8_t *code, uint32_t info) {
    if (code == NULL) {
        return NULL;
    } else if (code == cc->first) {
        return cc->entry;
    }
    uint8_t *entry = mx_code_entry(code)->entry;
    if (entry == cc->vm->jit.back) {
        return NULL;
    } else if ((info & 1) == 0 && mx_code_version(code)->block->id > cc->rb->block->id) {
        mx_jit_note_ref(cc, code);
        return entry + cc->vm->jit.poll_len;
    } else {
        mx_jit_note_ref(cc, code);
        return entry;
    }
}

void mx_jit_edge_stub(mx_jit_cc_t *cc, uint8_t *site, mx_code_edge_t *edge, uint32_t info) {
    mx_x64_patch(site, cc->cold.p);
    mx_x64_mov_ri(&cc->cold, MX_X64_RSI, (uint64_t)(uintptr_t)edge);
    mx_x64_mov_ri(&cc->cold, MX_X64_RDX, (uint64_t)(site - cc->vm->jit.mem));
    mx_x64_mov_ri(&cc->cold, MX_X64_RCX, info);
    if (cc->link_tail != NULL) {
        mx_x64_jmp(&cc->cold, cc->link_tail);
    } else {
        cc->link_tail = cc->cold.p;
        mx_x64_mov_ri(&cc->cold, MX_X64_R8, (uint64_t)(uintptr_t)cc->rb);
        mx_x64_mov_ri(&cc->cold, MX_X64_R9, (uint64_t)(uintptr_t)mx_code_version(cc->first));
        mx_x64_jmp(&cc->cold, cc->vm->jit.link);
    }
}

void mx_jit_edge(mx_jit_cc_t *cc, mx_x64_cc_t cond, mx_code_edge_t *edge, uint32_t info) {
    uint8_t *to = mx_jit_entry_of(cc, edge->code, info);
    if (to != NULL) {
        mx_x64_jcc(&cc->hot, cond, to);
    } else {
        uint8_t *site = mx_jit_label(&cc->hot, cond);
        mx_jit_edge_stub(cc, site, edge, info);
    }
}

void mx_jit_edge_jmp(mx_jit_cc_t *cc, mx_code_edge_t *edge, uint32_t info) {
    uint8_t *to = mx_jit_entry_of(cc, edge->code, info);
    if (to != NULL) {
        mx_x64_jmp(&cc->hot, to);
    } else {
        uint8_t *site = mx_jit_label_jmp(&cc->hot);
        mx_jit_edge_stub(cc, site, edge, info);
    }
}

uint8_t *mx_jit_label(mx_x64_t *a, mx_x64_cc_t cond) {
    mx_x64_jcc(a, cond, a->p);
    return a->p;
}

uint8_t *mx_jit_label_jmp(mx_x64_t *a) {
    mx_x64_jmp(a, a->p);
    return a->p;
}

bool mx_jit_fits32(uint64_t imm) {
    return (uint64_t)(int64_t)(int32_t)imm == imm;
}

mx_code_edge_t *mx_jit_cell(mx_jit_cc_t *cc, uint8_t *code) {
    mx_code_edge_t *cell = (mx_code_edge_t *)(void *)cc->cold.p;
    *cell = (mx_code_edge_t) { .block = NULL, .code = code };
    cc->cold.p += sizeof(*cell);
    mx_jit_note_ref(cc, code);
    return cell;
}

const uint8_t *mx_jit_pool(mx_jit_cc_t *cc, uint64_t bits) {
    const uint8_t *at = cc->cold.p;
    mx_x64_u64(&cc->cold, bits);
    return at;
}

void mx_jit_load_lit_x(mx_jit_cc_t *cc, uint32_t x, uint64_t bits) {
    if (bits == 0) {
        mx_x64_xorpd(&cc->hot, x, x);
    } else {
        mx_x64_movsd_rip(&cc->hot, x, mx_jit_pool(cc, bits));
    }
}

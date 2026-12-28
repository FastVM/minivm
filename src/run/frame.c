
#include "frame.h"
#include "../value/obj.h"

mx_frame_iter_t mx_frame_iter(mx_thread_t *th) {
    return (mx_frame_iter_t) {
        .th = th,
        .p = th->frame,
        .rec_at = MX_THREAD_NONE,
    };
}

bool mx_frame_is_hidden(const mx_thread_t *th, uint32_t p) {
    return mx_link_is_lua(mx_link_tag(th->slots[p].bits)) && ((const mx_obj_closure_t *)mx_ref_obj(th->slots[p + 2].ref))->block->func->is_hidden;
}

bool mx_frame_has_hidden(const mx_thread_t *th) {
    uint32_t p = th->frame;
    while (p != MX_THREAD_NONE && mx_link_tag(th->slots[p].bits) != MX_LINK_ENTRY) {
        if (mx_frame_is_hidden(th, p)) {
            return true;
        }
        p = mx_link_caller(th->slots[p].bits);
    }
    return false;
}

mx_frame_t mx_frame_next(mx_frame_iter_t *it) {
    while (it->p != MX_THREAD_NONE && it->th->slots != NULL) {
        mx_thread_t *th = it->th;
        uint32_t p = it->p;
        uintptr_t link = th->slots[p].bits;
        mx_link_tag_t tag = mx_link_tag(link);
        uint32_t rec_at = it->rec_at;
        const mx_version_t *rb = it->rb;
        if (tag == MX_LINK_SAFEPOINT) {
            it->rec_at = MX_THREAD_NONE;
            it->rb = (const mx_version_t *)th->slots[p + 1].bits;
        } else {
            it->rec_at = p + 1;
            it->rb = NULL;
        }
        it->p = mx_link_caller(link);
        if (tag != MX_LINK_HOOK && tag != MX_LINK_META && tag != MX_LINK_SAFEPOINT && !mx_frame_is_hidden(th, p)) {
            const mx_resume_t *at;
            if (rec_at != MX_THREAD_NONE) {
                at = (const mx_resume_t *)th->slots[rec_at].bits;
            } else {
                at = NULL;
            }
            return (mx_frame_t) {
                .th = th,
                .at = at,
                .rb = rb,
                .p = p,
                .rec_at = rec_at,
                .tag = tag,
                .is_lua = mx_link_is_lua(tag),
                .is_valid = true,
            };
        }
    }
    return (mx_frame_t) {};
}

mx_frame_t mx_frame_at_level(mx_thread_t *th, uint32_t level) {
    mx_frame_iter_t it = mx_frame_iter(th);
    mx_frame_t f = mx_frame_next(&it);
    for (uint32_t i = 0; i < level && f.is_valid; i++) {
        f = mx_frame_next(&it);
    }
    return f;
}

uint32_t mx_frame_count(mx_thread_t *th) {
    mx_frame_iter_t it = mx_frame_iter(th);
    uint32_t n = 0;
    for (mx_frame_t f = mx_frame_next(&it); f.is_valid; f = mx_frame_next(&it)) {
        n += 1;
    }
    return n;
}

mx_val_t *mx_frame_base(const mx_frame_t *f) {
    return f->th->slots + f->p + 2;
}

mx_obj_t mx_frame_fn(const mx_frame_t *f) {
    if (f->is_lua) {
        return mx_obj_of_raw(MX_KIND_CLOSURE, mx_frame_base(f)[0]);
    } else {
        return *mx_thread_objs(f->th, f->p + 2);
    }
}

mx_ir_block_t *mx_frame_func(const mx_frame_t *f) {
    return mx_obj_get_closure(mx_frame_fn(f))->block;
}

int64_t mx_frame_line(const mx_frame_t *f) {
    if (!f->is_lua || (f->at == NULL && f->rb == NULL)) {
        return -1;
    } else {
        mx_location_range_t range;
        if (f->at != NULL) {
            range = mx_resume_range(f->at);
        } else {
            range = mx_ir_block_range(f->rb->block, f->rb->start_at);
        }
        if (range.source == NULL || range.source->nlines == 0 || range.start == MX_IR_POS_NONE) {
            return -1;
        } else {
            return (int64_t)mx_source_line(range.source, range.start);
        }
    }
}

mx_obj_t mx_frame_reg(const mx_frame_t *f, uint32_t reg) {
    const mx_ir_func_t *func = mx_frame_func(f)->func;
    if (f->at == NULL || reg >= func->nregs) {
        return mx_obj_of_nil();
    } else {
        mx_kind_t known;
        if (reg < f->at->nkinds) {
            known = f->at->kinds[reg];
        } else {
            known = MX_KIND_NIL;
        }
        mx_kind_t kind;
        if (known == MX_KIND_CELL_ANY || known == MX_KIND_SLOT) {
            kind = (mx_kind_t)mx_frame_base(f)[func->nregs + reg].bits;
        } else {
            kind = mx_kind_plain(known);
        }
        if (kind == MX_KIND_VARARGS) {
            return mx_obj_of_nil();
        } else {
            return mx_obj_of_raw(kind, mx_frame_base(f)[reg]);
        }
    }
}

bool mx_frame_set_reg(mx_t *vm, const mx_frame_t *f, uint32_t reg, mx_obj_t v) {
    const mx_ir_func_t *func = mx_frame_func(f)->func;
    if (f->at == NULL || f->rec_at == MX_THREAD_NONE || reg >= func->nregs) {
        return false;
    } else {
        mx_val_t *base = mx_frame_base(f);
        mx_kind_t old;
        if (reg < f->at->nkinds) {
            old = f->at->kinds[reg];
        } else {
            old = MX_KIND_NIL;
        }
        base[reg] = v.val;
        if (mx_kind_is_cell(old)) {
            base[func->nregs + reg].bits = v.kind;
        }
        if (old != MX_KIND_CELL_ANY && old != MX_KIND_SLOT && mx_kind_plain(old) != v.kind) {
            mx_frame_override_kind(vm, f, reg, old, v.kind);
        }
        return true;
    }
}

void mx_frame_override_kind(mx_t *vm, const mx_frame_t *f, uint32_t reg, mx_kind_t old, mx_kind_t kind) {
    const mx_resume_t *at = f->at;
    uint32_t n;
    if (reg + 1 > at->nkinds) {
        n = reg + 1;
    } else {
        n = at->nkinds;
    }
    mx_kind_t *kinds = mx_mem_calloc(sizeof(mx_kind_t) * n);
    memcpy(kinds, at->kinds, sizeof(mx_kind_t) * at->nkinds);
    if (mx_kind_is_open(old)) {
        kinds[reg] = MX_KIND_CELL | kind;
    } else {
        kinds[reg] = kind;
    }
    mx_resume_t *over = mx_arena_alloc(&mx_frame_func(f)->func->unit->ir, sizeof(mx_resume_t));
    *over = (mx_resume_t) {
        .cache = (mx_resume_cache_t) {},
        .want = at->want,
        .out = at->out,
        .kind = at->kind,
        .meta = at->meta,
        .is_override = true,
        .has_cell_out = at->has_cell_out,
        .is_meta = at->is_meta,
        .nkinds = (uint16_t)n,
        .site_at = at->site_at,
        .resume_at = at->resume_at,
        .rb = at->rb,
        .kinds = mx_version_kinds_intern(vm, kinds, n, mx_version_kinds_hash(kinds, n)),
        .site = at->site,
        .target = at->target,
        .target2 = at->target2,
    };
    mx_mem_free(kinds);
    f->th->slots[f->rec_at].bits = (uintptr_t)over;
}

uint32_t mx_frame_top(const mx_frame_t *f) {
    const mx_ir_func_t *func = mx_frame_func(f)->func;
    if (f->at->site_at < f->at->site->code_len || f->at->site->branch_op != MX_IR_BRANCH_OPCODE_CALL || f->at->kind == MX_RESUME_ENTRY) {
        return func->nregs;
    } else {
        mx_ir_term_t br = mx_ir_block_branch(f->at->site);
        if (br.out.type == MX_IR_ARG_TYPE_REG) {
            return (uint32_t)br.out.reg;
        } else {
            uint32_t top = f->at->nkinds;
            while (top > 1 && f->at->kinds[top - 1] == MX_KIND_NIL) {
                top -= 1;
            }
            return top;
        }
    }
}

uint32_t mx_frame_temp(const mx_frame_t *f, int64_t n) {
    if (!f->is_lua || f->at == NULL || n < 1) {
        return 0;
    } else {
        int64_t reg;
        if (mx_frame_func(f)->is_main) {
            reg = n + 1;
        } else {
            reg = n;
        }
        if (reg < (int64_t)mx_frame_top(f)) {
            return (uint32_t)reg;
        } else {
            return 0;
        }
    }
}

const mx_ir_local_t *mx_frame_local(const mx_frame_t *f, int64_t n) {
    if (!f->is_lua || f->at == NULL || n < 1) {
        return NULL;
    } else {
        const mx_ir_block_t *head = mx_frame_func(f);
        uint32_t pos = mx_resume_range(f->at).start;
        int64_t seen = 0;
        for (uint32_t i = 0; i < head->func->locals.len; i++) {
            const mx_ir_local_t *local = &head->func->locals.ptr[i];
            if (!(local->is_pack && head->is_main) && local->start <= pos && pos < local->stop) {
                seen += 1;
                if (seen == n) {
                    return local;
                }
            }
        }
        return NULL;
    }
}

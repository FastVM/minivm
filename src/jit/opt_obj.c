
#include "opt.h"

const mx_opt_obj_t *mx_opt_obj_of(const mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = mx_opt_at(o, v);
    if (val->op == MX_OPT_OP_OBJ) {
        return &o->objs[val->extra];
    } else {
        return NULL;
    }
}

uint32_t mx_opt_obj_new(mx_opt_t *o, const mx_opt_obj_t *obj) {
    if (o->nobjs == MX_OPT_OBJS) {
        o->is_bad = true;
        return 1;
    } else {
        o->objs[o->nobjs] = *obj;
        o->nobjs += 1;
        return mx_opt_new(o, &(mx_opt_val_t) { .op = MX_OPT_OP_OBJ, .extra = o->nobjs - 1, .block = o->cur, .kind = o->vm->kinds.table });
    }
}

uint32_t mx_opt_obj_part(const mx_opt_obj_t *obj, mx_opt_part_t part) {
    if (part == MX_OPT_PART_META) {
        return obj->meta;
    } else if (part == MX_OPT_PART_REAL) {
        return obj->real;
    } else {
        return obj->vals[part - MX_OPT_PART_VAL];
    }
}

void mx_opt_obj_set(mx_opt_obj_t *obj, mx_opt_part_t part, uint32_t v) {
    if (part == MX_OPT_PART_META) {
        obj->meta = v;
    } else if (part == MX_OPT_PART_REAL) {
        obj->real = v;
    } else {
        obj->vals[part - MX_OPT_PART_VAL] = v;
    }
}

bool mx_opt_obj_has(const mx_opt_obj_t *obj, mx_opt_part_t part) {
    return part >= MX_OPT_PART_META || (uint32_t)(part - MX_OPT_PART_VAL) < obj->n;
}

bool mx_opt_obj_fits(const mx_opt_obj_t *a, const mx_opt_obj_t *b) {
    bool is_same = a->n == b->n;
    for (uint32_t i = 0; i < a->n && is_same; i++) {
        is_same = a->keys[i] == b->keys[i] && a->kinds[i] == b->kinds[i];
    }
    return is_same;
}

uint32_t mx_opt_obj_field(const mx_opt_obj_t *obj, uint64_t key) {
    uint32_t i = 0;
    while (i < obj->n && obj->keys[i] != key) {
        i += 1;
    }
    return i;
}

bool mx_opt_is_zero(const mx_opt_t *o, uint32_t v) {
    const mx_opt_val_t *val = mx_opt_at(o, v);
    return val->op == MX_OPT_OP_CONST && val->imm == 0;
}

void mx_opt_obj_swap(mx_opt_t *o, uint32_t from, uint32_t to) {
    for (uint32_t r = 0; r < o->nslots; r++) {
        if (o->now.regs[r] == from) {
            o->now.regs[r] = to;
        }
    }
}

uint32_t mx_opt_null(mx_opt_t *o) {
    return mx_opt_const(o, 0, o->vm->kinds.table);
}

uint32_t mx_opt_meta_site(mx_opt_t *o, const uint8_t *ip) {
    uint32_t i = 0;
    while (i < o->nmetas && o->metas[i].ip != ip) {
        i += 1;
    }
    if (i == MX_OPT_METAS) {
        o->is_bad = true;
        return 1;
    } else {
        if (i == o->nmetas) {
            o->metas[i] = (mx_opt_meta_t) { .ip = ip };
            o->nmetas += 1;
        }
        return i + 1;
    }
}

uint32_t mx_opt_meta_known(mx_opt_t *o, uint32_t meta, uint32_t site) {
    if (site == 0 || o->metas[site - 1].bits == 0) {
        return meta;
    } else {
        uint32_t known = mx_opt_const(o, o->metas[site - 1].bits, o->vm->kinds.table);
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GCMP, .cc = MX_X64_CC_E, .a = meta, .b = known });
        return known;
    }
}

void mx_opt_meta_learn(mx_opt_t *o, const mx_opt_obj_t *obj, uint64_t bits) {
    if (obj->site != 0 && o->metas[obj->site - 1].bits == 0) {
        o->metas[obj->site - 1].bits = bits;
        o->has_learned = true;
    }
}

mx_opt_field_t *mx_opt_field_find(const mx_version_t *rb, const mx_ir_block_t *block, uint64_t path) {
    mx_opt_fields_t *fields = rb->tier->opt_fields;
    for (uint32_t i = 0; fields != NULL && i < fields->len; i++) {
        if (fields->ptr[i].block == block && fields->ptr[i].path == path) {
            return &fields->ptr[i];
        }
    }
    return NULL;
}

mx_opt_field_t *mx_opt_field_add(mx_version_t *rb, const mx_ir_block_t *block, uint64_t path) {
    mx_version_tier_t *tier = mx_version_tier(rb);
    if (tier->opt_fields == NULL) {
        tier->opt_fields = mx_arena_alloc(&rb->block->func->unit->arena, sizeof(mx_opt_fields_t));
        tier->opt_fields->len = 0;
    }
    mx_opt_fields_t *fields = tier->opt_fields;
    if (fields->len == MX_OPT_FIELDS) {
        return NULL;
    } else {
        fields->ptr[fields->len] = (mx_opt_field_t) { .block = block, .path = path };
        fields->len += 1;
        return &fields->ptr[fields->len - 1];
    }
}

const mx_resume_t *mx_opt_get_rec(mx_hop_t hop, const uint8_t *ip) {
    if (hop == MX_HOP_TABLE_GET_SK) {
        return ((const mx_code_get_sk_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_TABLE_GET_IR) {
        return ((const mx_code_get_ir_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_TABLE_GET_IK) {
        return ((const mx_code_get_ik_t *)(const void *)ip)->rec;
    } else if (hop == MX_HOP_TABLE_GET) {
        return ((const mx_code_get_t *)(const void *)ip)->rec;
    } else {
        return NULL;
    }
}

const mx_opt_field_t *mx_opt_field_known(const mx_opt_t *o, const mx_opt_block_t *block, const mx_opt_step_t *last) {
    const mx_resume_t *rec = mx_opt_get_rec(last->hop, last->ip);
    if (rec == NULL || rec->has_cell_out) {
        return NULL;
    } else {
        const mx_opt_field_t *field = mx_opt_field_find(o->rb, block->rb->block, o->frames[block->frame].path);
        if (field == NULL || (o->is_flat && !field->is_seen)) {
            return NULL;
        } else {
            return field;
        }
    }
}

bool mx_opt_field_note(mx_version_t *rb, const mx_opt_note_t *note, mx_kind_t kind) {
    mx_opt_field_t *field = mx_opt_field_find(rb, note->block, note->path);
    if (field == NULL) {
        field = mx_opt_field_add(rb, note->block, note->path);
    }
    if (field == NULL || field->n == MX_OPT_KINDS || (field->n == 1 && field->kinds[0] == kind)) {
        return false;
    } else {
        field->kinds[field->n] = kind;
        field->n += 1;
        field->is_seen = true;
        return true;
    }
}

void mx_opt_field_put(mx_opt_t *o, const mx_ir_block_t *block, uint64_t path, mx_kind_t kind) {
    mx_opt_field_t *field = mx_opt_field_find(o->rb, block, path);
    if (field == NULL) {
        field = mx_opt_field_add(o->rb, block, path);
    }
    if (field != NULL && (field->n != 1 || field->kinds[0] != kind)) {
        *field = (mx_opt_field_t) { .block = block, .path = path, .kinds = { kind }, .n = 1 };
        o->has_learned = true;
    }
}

void mx_opt_field_learn(mx_opt_t *o, const mx_opt_obj_t *obj, uint32_t t) {
    for (uint32_t b = 1; b < o->nblocks; b++) {
        const mx_opt_block_t *block = &o->blocks[b];
        if (block->frame == o->frame && block->nsteps != 0) {
            const mx_opt_step_t *last = &o->steps[block->first + block->nsteps - 1];
            const mx_code_get_sk_t *op = (const void *)last->ip;
            if (last->hop == MX_HOP_TABLE_GET_SK && op->t == t && mx_opt_obj_field(obj, op->key) < obj->n) {
                mx_opt_field_put(o, block->rb->block, o->frames[o->frame].path, obj->kinds[mx_opt_obj_field(obj, op->key)]);
            }
        }
    }
}

void mx_opt_field_peek(mx_opt_t *o, uint32_t t, uint64_t key, mx_kind_t kind) {
    const mx_opt_val_t *val = mx_opt_at(o, t);
    if (val->op == MX_OPT_OP_PARAM && o->base != NULL && !o->is_flat) {
        mx_obj_t got = mx_table_get_string_slot(mx_ref_obj(o->base[val->imm].ref), mx_obj_of_raw(MX_KIND_STRING, (mx_val_t) { .bits = key })).value;
        if (got.kind != kind && got.kind != MX_KIND_NIL) {
            mx_opt_field_put(o, o->at->block, o->frames[o->frame].path, got.kind);
            o->has_objs = true;
            o->is_bad = true;
        }
    }
}

void mx_opt_box_learn(mx_opt_t *o, uint32_t reg, const mx_opt_obj_t *obj) {
    uint64_t bit = UINT64_C(1) << (reg % 64);
    if ((o->boxed[reg / 64] & bit) == 0) {
        o->boxed[reg / 64] |= bit;
        o->boxes[reg] = *obj;
        o->has_learned = true;
    }
}

uint32_t mx_opt_unbox(mx_opt_t *o, uint32_t pre, uint32_t t, const mx_opt_obj_t *box) {
    uint32_t cur = o->cur;
    mx_opt_obj_t obj = *box;
    uint64_t taken[MX_TABLE_SNUG_CAP] = {};
    uint32_t mask = (uint32_t)mx_table_hash_cap_of(mx_table_snug_size(box->n)) - 1;
    o->cur = pre;
    for (uint32_t i = 0; i < box->n; i++) {
        uint32_t slot = ((const mx_str_t *)(uintptr_t)box->keys[i])->hash & mask;
        while (taken[slot] != 0) {
            slot = (slot + 1) & mask;
        }
        taken[slot] = box->keys[i];
        o->is_bad = o->is_bad || mx_opt_class_find(o, MX_OPT_OP_SLOAD, box->keys[i]) < MX_OPT_CLASSES;
        mx_opt_place_of_t at = mx_opt_entry(o, t, slot, MX_OPT_SLOT_MAX, box->keys[i], box->kinds[i]);
        obj.vals[i] = mx_opt_load(o, (mx_opt_val_t) { .op = MX_OPT_OP_SLOAD, .a = at.base, .c = at.guard, .imm = box->keys[i], .extra = at.slot, .kind = box->kinds[i] }, box->keys[i]);
    }
    if (box->site == 0) {
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GMETA, .a = t });
        obj.meta = mx_opt_null(o);
    } else {
        uint32_t meta = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_TMETA, .a = t, .kind = o->vm->kinds.table });
        obj.meta = mx_opt_meta_known(o, meta, box->site);
    }
    obj.real = t;
    uint32_t v = mx_opt_obj_new(o, &obj);
    o->cur = cur;
    return v;
}

uint32_t mx_opt_obj_merge(mx_opt_t *o, uint32_t b, uint32_t r, const mx_opt_obj_t *first) {
    const mx_opt_block_t *block = &o->blocks[b];
    mx_opt_obj_t obj = *first;
    for (mx_opt_part_t part = MX_OPT_PART_VAL; part <= MX_OPT_PART_REAL && !o->is_bad; part++) {
        uint32_t args[MX_OPT_PREDS] = {};
        bool is_same = block->is_head && part == MX_OPT_PART_META && mx_opt_is_const(o, first->meta);
        if (!block->is_head && mx_opt_obj_has(first, part)) {
            is_same = true;
            for (uint32_t p = 0; p < block->npreds; p++) {
                args[p] = mx_opt_id(o, mx_opt_obj_part(mx_opt_obj_of(o, o->states[block->preds[p]].regs[r]), part));
                is_same = is_same && args[p] == args[0];
            }
        }
        if (mx_opt_obj_has(first, part) && !is_same && o->nphi_args + block->npreds > MX_OPT_PHI_ARGS) {
            o->is_bad = true;
        } else if (mx_opt_obj_has(first, part) && !is_same) {
            uint32_t at = o->nphi_args;
            mx_kind_t kind = o->vm->kinds.table;
            if (part < MX_OPT_PART_META) {
                kind = first->kinds[part - MX_OPT_PART_VAL];
            }
            o->nphi_args += block->npreds;
            memcpy(&o->phi_args[at], args, sizeof(uint32_t) * block->npreds);
            mx_opt_obj_set(&obj, part, mx_opt_pin(o, b, (mx_opt_val_t) { .op = MX_OPT_OP_PHI, .extra = at, .imm = r, .kind = kind }, part));
        }
    }
    return mx_opt_obj_new(o, &obj);
}

bool mx_opt_enter_obj(mx_opt_t *o, uint32_t b, uint32_t r) {
    const mx_opt_block_t *block = &o->blocks[b];
    uint32_t npreds = block->npreds;
    if (block->is_head) {
        uint32_t *entry = &o->states[block->pre].regs[r];
        bool is_boxed = ((o->boxed[r / 64] >> (r % 64)) & 1) != 0;
        if (mx_opt_obj_of(o, *entry) == NULL && is_boxed && mx_opt_at(o, *entry)->kind == o->vm->kinds.table) {
            *entry = mx_opt_unbox(o, block->pre, *entry, &o->boxes[r]);
        }
        if (mx_opt_obj_of(o, *entry) == NULL) {
            return false;
        }
        npreds = 1;
    }
    uint32_t nobjs = 0;
    const mx_opt_obj_t *first = mx_opt_obj_of(o, o->states[block->preds[0]].regs[r]);
    if (block->is_head) {
        first = mx_opt_obj_of(o, o->states[block->pre].regs[r]);
        nobjs = 1;
    }
    for (uint32_t p = 0; p < npreds && !block->is_head; p++) {
        const mx_opt_obj_t *obj = mx_opt_obj_of(o, o->states[block->preds[p]].regs[r]);
        nobjs += (uint32_t)(obj != NULL);
        if (first == NULL) {
            first = obj;
        }
        o->is_bad = o->is_bad || (obj != NULL && !mx_opt_obj_fits(first, obj));
    }
    if (nobjs == 0) {
        return false;
    } else if (nobjs != npreds || o->is_bad) {
        mx_opt_box_learn(o, r, first);
        o->is_bad = true;
        return true;
    }
    uint32_t q = 0;
    bool is_alias = false;
    while (q < r && !is_alias) {
        uint32_t v = o->now.regs[q];
        is_alias = v != 0 && mx_opt_obj_of(o, v) != NULL && o->vals[v].block == b;
        if (block->is_head) {
            is_alias = is_alias && o->states[block->pre].regs[q] == o->states[block->pre].regs[r];
        }
        for (uint32_t p = 0; p < npreds && is_alias && !block->is_head; p++) {
            is_alias = o->states[block->preds[p]].regs[q] == o->states[block->preds[p]].regs[r];
        }
        q += 1;
    }
    if (is_alias) {
        o->now.regs[r] = o->now.regs[q - 1];
    } else {
        o->now.regs[r] = mx_opt_obj_merge(o, b, r, first);
    }
    return true;
}

void mx_opt_obj_note(mx_opt_t *o, uint32_t b) {
    mx_opt_block_t *block = &o->blocks[b];
    block->nheld = 0;
    for (uint32_t r = 0; r < o->nslots; r++) {
        if (o->now.regs[r] != 0 && mx_opt_obj_of(o, o->now.regs[r]) != NULL) {
            if (block->nheld == MX_OPT_HELD) {
                o->is_bad = true;
            } else {
                block->held[block->nheld] = (mx_opt_item_t) { .reg = r, .val = o->now.regs[r] };
                block->nheld += 1;
            }
        }
    }
}

void mx_opt_obj_check(mx_opt_t *o, uint32_t b) {
    const mx_opt_block_t *block = &o->blocks[b];
    for (uint32_t p = 0; p < block->npreds; p++) {
        const uint32_t *from = o->states[block->preds[p]].regs;
        for (uint32_t i = 0; i < block->nheld; i++) {
            const mx_opt_item_t *x = &block->held[i];
            uint64_t bit = UINT64_C(1) << (x->reg % 64);
            if (block->is_head && o->vals[x->val].block != b && from[x->reg] != x->val && from[x->reg] != 0) {
                o->is_bad = true;
                o->has_learned = o->has_learned || (o->mutated[x->reg / 64] & bit) == 0;
                o->mutated[x->reg / 64] |= bit;
            }
            const mx_opt_obj_t *in = mx_opt_obj_of(o, from[x->reg]);
            const mx_opt_obj_t *at = mx_opt_obj_of(o, x->val);
            bool is_fit = in != NULL && mx_opt_obj_fits(in, at);
            if (is_fit && mx_opt_is_const(o, at->meta)) {
                is_fit = mx_opt_id(o, in->meta) == mx_opt_id(o, at->meta);
            }
            o->is_bad = o->is_bad || !is_fit;
            for (uint32_t k = i + 1; k < block->nheld; k++) {
                const mx_opt_item_t *y = &block->held[k];
                o->is_bad = o->is_bad || (x->val == y->val) != (from[x->reg] == from[y->reg]);
            }
        }
    }
}

uint32_t mx_opt_phi_arg(mx_opt_t *o, const mx_opt_val_t *phi, uint32_t v) {
    const mx_opt_obj_t *obj = mx_opt_obj_of(o, v);
    if (phi->snap == MX_OPT_PART_WHOLE && obj == NULL) {
        return v;
    } else if (phi->snap == MX_OPT_PART_WHOLE) {
        mx_opt_box_learn(o, (uint32_t)phi->imm, obj);
        return 0;
    } else if (obj == NULL || !mx_opt_obj_has(obj, (mx_opt_part_t)phi->snap)) {
        return 0;
    } else {
        return mx_opt_obj_part(obj, (mx_opt_part_t)phi->snap);
    }
}

void mx_opt_make_start(mx_opt_t *o, mx_opt_snap_t *snap, mx_opt_make_t *make, uint32_t index) {
    const mx_opt_obj_t *obj = &o->objs[index];
    *make = (mx_opt_make_t) { .n = obj->n, .obj = index, .at = snap->nmakes * MX_OPT_PARTS };
    memcpy(make->keys, obj->keys, sizeof(make->keys));
    memcpy(make->kinds, obj->kinds, sizeof(make->kinds));
    for (mx_opt_part_t part = MX_OPT_PART_VAL; part <= MX_OPT_PART_REAL; part++) {
        if (mx_opt_obj_has(obj, part)) {
            o->items[o->nitems] = (mx_opt_item_t) { .reg = MX_OPT_ITEM_OBJ + make->at + part - MX_OPT_PART_VAL, .val = mx_opt_obj_part(obj, part) };
            o->nitems += 1;
        }
    }
    snap->nmakes += 1;
    o->nmakes += 1;
}

void mx_opt_snap_put(mx_opt_t *o, mx_opt_snap_t *snap, uint32_t reg, uint32_t v) {
    const mx_opt_obj_t *obj = mx_opt_obj_of(o, v);
    if (obj == NULL) {
        o->items[o->nitems] = (mx_opt_item_t) { .reg = reg, .val = v };
        o->nitems += 1;
    } else {
        uint32_t index = mx_opt_at(o, v)->extra;
        uint32_t m = 0;
        while (m < snap->nmakes && o->makes[snap->make + m].obj != index) {
            m += 1;
        }
        if (m == snap->nmakes && (m == MX_OPT_MAKES_SNAP || o->nmakes == MX_OPT_MAKES)) {
            o->is_bad = true;
        } else {
            mx_opt_make_t *make = &o->makes[snap->make + m];
            if (m == snap->nmakes) {
                mx_opt_make_start(o, snap, make, index);
            }
            if (make->nregs == MX_OPT_MAKE_REGS) {
                o->is_bad = true;
            } else {
                make->regs[make->nregs] = reg;
                make->nregs += 1;
            }
        }
    }
}

bool mx_opt_is_new(mx_hop_t hop, const uint8_t *ip) {
    if (hop == MX_HOP_TABLE_NEW) {
        const mx_code_table_new_t *op = (const void *)ip;
        return mx_table_is_snug(op->hint & MX_IR_TABLE_HINT_MASK, op->hint >> MX_IR_TABLE_HINT_BITS);
    } else {
        return hop == MX_HOP_TABLE_INIT_SK;
    }
}

bool mx_opt_is_setmeta(const mx_opt_t *o, mx_hop_t hop, const uint8_t *ip) {
    if (hop != MX_HOP_CALL_FAST || o->is_flat) {
        return false;
    } else {
        const mx_code_call_t *op = (const void *)ip;
        mx_kind_t table = o->vm->kinds.table;
        bool is_fn = (mx_kind_t)(op->fn.tag >> 1) == MX_KIND_FFI && ((op->fn.tag & 1) == 0 || op->fn.value == op->ffi);
        bool is_rec = op->rec->kind == MX_RESUME_RETURN || (op->rec->kind == MX_RESUME_VALUES && op->rec->want == 1 && !op->rec->has_cell_out);
        return op->fast == mx_ffi_base_setmetatable_fast && is_fn && is_rec && op->n == 2 && !op->is_spread && (op->args[0].tag & 1) == 0 && (op->args[1].tag & 1) == 0 && (mx_kind_t)(op->args[0].tag >> 1) == table && (mx_kind_t)(op->args[1].tag >> 1) == table;
    }
}

void mx_opt_step_new(mx_opt_t *o, const mx_opt_step_t *step) {
    uint32_t none = mx_opt_null(o);
    mx_opt_put(o, ((const mx_code_table_new_t *)(const void *)step->ip)->out, mx_opt_obj_new(o, &(mx_opt_obj_t) { .meta = none, .real = none }));
}

void mx_opt_step_field(mx_opt_t *o, uint32_t t, uint64_t key, const mx_code_arg_t *arg, bool is_init) {
    mx_kind_t kind = (mx_kind_t)(arg->tag >> 1);
    uint32_t v = mx_opt_id(o, mx_opt_arg(o, arg));
    const mx_opt_obj_t *old = mx_opt_obj_of(o, t);
    if (old == NULL || !mx_opt_is_zero(o, old->real) || kind == MX_KIND_NIL) {
        o->is_bad = true;
    } else {
        mx_opt_obj_t obj = *old;
        uint32_t i = mx_opt_obj_field(&obj, key);
        uint32_t hash = ((const mx_str_t *)(uintptr_t)key)->hash;
        bool can_add = is_init && i == obj.n && i < MX_TABLE_SNUG_FIELDS && hash != 0 && mx_opt_is_zero(o, obj.meta);
        for (uint32_t k = 0; k < obj.n; k++) {
            can_add = can_add && ((const mx_str_t *)(uintptr_t)obj.keys[k])->hash != hash;
        }
        if (i == obj.n && !can_add) {
            o->is_bad = true;
        } else {
            obj.keys[i] = key;
            obj.kinds[i] = kind;
            obj.vals[i] = v;
            obj.n += (uint32_t)(i == obj.n);
            mx_opt_obj_swap(o, t, mx_opt_obj_new(o, &obj));
        }
    }
}

void mx_opt_step_setmeta(mx_opt_t *o, const mx_opt_step_t *step) {
    const mx_code_call_t *op = (const void *)step->ip;
    mx_opt_guard_fn(o, op);
    uint32_t t = mx_opt_id(o, mx_opt_arg_any(o, &op->args[0]));
    uint32_t meta = mx_opt_id(o, mx_opt_arg(o, &op->args[1]));
    const mx_opt_obj_t *old = mx_opt_obj_of(o, t);
    if (o->is_bad || old == NULL || !mx_opt_is_zero(o, old->real) || !mx_opt_is_zero(o, old->meta)) {
        o->is_bad = true;
    } else {
        mx_opt_obj_t obj = *old;
        o->has_shift = true;
        mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GNOGC, .a = meta });
        obj.site = mx_opt_meta_site(o, step->ip);
        obj.meta = mx_opt_meta_known(o, meta, obj.site);
        uint32_t v = mx_opt_obj_new(o, &obj);
        mx_opt_obj_swap(o, t, v);
        if (op->rec->kind == MX_RESUME_RETURN) {
            mx_opt_return_vals(o, (uint32_t[MX_OPT_RETS]) { v });
        } else {
            mx_opt_put(o, op->rec->out, v);
        }
    }
}

uint32_t mx_opt_step_way(mx_opt_t *o, const mx_opt_step_t *step, uint32_t a) {
    mx_code_meta_op_t *op = (void *)step->ip;
    const mx_code_way_t *way = &mx_code_meta_ways(op)[0];
    const mx_opt_obj_t *obj = mx_opt_obj_of(o, a);
    uint32_t meta;
    if (obj == NULL) {
        meta = mx_opt_float_node(o, (mx_opt_val_t) { .op = MX_OPT_OP_TMETA, .a = mx_opt_id(o, a), .kind = o->vm->kinds.table });
    } else {
        meta = obj->meta;
        mx_opt_meta_learn(o, obj, (uint64_t)(uintptr_t)way->meta);
        o->is_bad = o->is_bad || mx_opt_is_zero(o, meta);
    }
    o->has_shift = true;
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GSTD, .imm = op->op });
    mx_opt_guard(o, (mx_opt_val_t) { .op = MX_OPT_OP_GWAY, .a = meta, .imm = way->handler, .top = (uint64_t)(uintptr_t)way, .extra = op->op });
    return mx_opt_const(o, way->handler, MX_KIND_CLOSURE);
}

void mx_opt_rt_make(mx_t *vm, mx_val_t *base, const mx_opt_image_t *image) {
    const uint64_t *vals = &vm->jit.spill[MX_OPT_OBJ_AT + image->at];
    mx_obj_table_t *tbl = (mx_obj_table_t *)(uintptr_t)vals[MX_OPT_PART_REAL - MX_OPT_PART_VAL];
    if (tbl == NULL) {
        uint64_t *words = mx_gc_alloc(vm, image->bytes);
        if (image->bytes == mx_table_snug_bytes(0)) {
            memcpy(words, image->words, mx_table_snug_bytes(0));
        } else {
            memcpy(words, image->words, mx_table_snug_bytes(1));
        }
        for (uint32_t i = 0; i < image->n; i++) {
            words[image->vals[i]] = vals[i];
        }
        tbl = (mx_obj_table_t *)(void *)words;
        tbl->entries = tbl->inline_entries;
        tbl->meta = (mx_obj_table_t *)(uintptr_t)vals[MX_OPT_PART_META - MX_OPT_PART_VAL];
    }
    for (uint32_t i = 0; i < image->nregs; i++) {
        base[image->regs[i]] = mx_val_ref(mx_ref_pin(tbl));
    }
}

void mx_opt_image_fill(const mx_t *vm, mx_opt_image_t *image, const mx_opt_make_t *make) {
    uint8_t size = mx_table_snug_size(make->n);
    size_t mask = mx_table_hash_cap_of(size) - 1;
    mx_obj_table_t head = {
        .head = { .kind = vm->kinds.table, .is_container = true },
        .size = size,
        .has_entries = true,
        .hcap = size + 1,
        .used = make->n,
    };
    mx_table_entry_t entries[MX_TABLE_SNUG_CAP] = {};
    *image = (mx_opt_image_t) { .bytes = (uint32_t)mx_table_snug_bytes(size), .n = make->n, .at = make->at, .nregs = make->nregs };
    for (uint32_t i = 0; i < make->n; i++) {
        uint32_t hash = ((const mx_str_t *)(uintptr_t)make->keys[i])->hash;
        size_t slot = hash & mask;
        while (entries[slot].key_kind != MX_KIND_NIL) {
            slot = (slot + 1) & mask;
        }
        head.names |= mx_table_name_bit(hash);
        entries[slot] = (mx_table_entry_t) { .key = { .bits = make->keys[i] }, .key_kind = MX_KIND_STRING, .val_kind = make->kinds[i], .hash = hash };
        image->vals[i] = (uint32_t)((MX_TABLE_SHORT_SIZE + slot * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val)) / sizeof(uint64_t));
    }
    memcpy(image->words, &head, MX_TABLE_SHORT_SIZE);
    memcpy(&image->words[MX_TABLE_SHORT_SIZE / sizeof(uint64_t)], entries, sizeof(entries));
    memcpy(image->regs, make->regs, sizeof(image->regs));
}

void mx_opt_emit_makes(mx_opt_t *o, const mx_opt_snap_t *snap) {
    mx_x64_t *cold = &o->cc.cold;
    for (uint32_t m = 0; m < snap->nmakes; m++) {
        mx_opt_image_t *image = mx_arena_alloc(&o->rb->block->func->unit->arena, sizeof(mx_opt_image_t));
        mx_opt_image_fill(o->vm, image, &o->makes[snap->make + m]);
        mx_x64_mov_rr(cold, MX_X64_RDI, MX_X64_R12);
        mx_x64_mov_rr(cold, MX_X64_RSI, MX_X64_RBX);
        mx_x64_mov_ri(cold, MX_X64_RDX, (uint64_t)(uintptr_t)image);
        mx_x64_mov_ri(cold, MX_X64_RAX, (uint64_t)(uintptr_t)mx_opt_rt_make);
        mx_x64_call_r(cold, MX_X64_RAX);
    }
}

void mx_opt_emit_way(mx_opt_t *o, uint32_t v) {
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    const mx_code_way_t *way = (const mx_code_way_t *)(uintptr_t)val->top;
    uint8_t *fail = mx_opt_fail_stub(o, val->snap);
    mx_x64_reg_t meta = mx_opt_use_g(o, val->a, MX_X64_RAX);
    if (meta != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, meta);
    }
    mx_jit_way_guard(hot, way, mx_run_op_key(o->vm, (mx_op_t)val->extra).val.bits, fail);
    mx_x64_load(hot, MX_X64_RAX, MX_X64_RCX, (int32_t)(way->slot * sizeof(mx_table_entry_t) + offsetof(mx_table_entry_t, val)));
    mx_x64_mov_ri(hot, MX_X64_RDX, way->key);
    mx_x64_cmp_mr(hot, MX_X64_RAX, (int32_t)offsetof(mx_obj_closure_t, block), MX_X64_RDX);
    mx_x64_jcc(hot, MX_X64_CC_NE, fail);
}

void mx_opt_emit_nogc(mx_opt_t *o, uint32_t v) {
    static const mx_x64_reg_t saved[3] = { MX_X64_R8, MX_X64_R9, MX_X64_R10 };
    mx_x64_t *hot = &o->cc.hot;
    const mx_opt_val_t *val = &o->vals[v];
    mx_x64_reg_t meta = mx_opt_use_g(o, val->a, MX_X64_RAX);
    if (meta != MX_X64_RAX) {
        mx_x64_mov_rr(hot, MX_X64_RAX, meta);
    }
    mx_x64_mov_ri(hot, MX_X64_RDX, mx_lua_of(o->vm)->meta_keys[MX_LUA_META_KEY_GC].val.bits);
    for (uint32_t i = 0; i < 3; i++) {
        mx_x64_push(hot, saved[i]);
    }
    mx_x64_call_rip(hot, &o->vm->jit.slots[MX_JIT_SLOT_PROBE]);
    for (uint32_t i = 3; i > 0; i--) {
        mx_x64_pop(hot, saved[i - 1]);
    }
    mx_x64_cmp32_ri(hot, MX_X64_RAX, 0);
    mx_opt_fail(o, MX_X64_CC_NE, val->snap);
}

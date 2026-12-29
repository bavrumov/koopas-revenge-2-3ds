/* clip.c: display objects and timelines.
 *
 * A sprite's display list is rebuilt the way Flash Player does it: advancing one
 * frame applies that frame's PlaceObject/RemoveObject tags; a goto replays the
 * tags between the current and the target frame (from frame 1 when going back)
 * into a per-depth plan, then reconciles: an instance that the plan keeps (same
 * character, made by the same PlaceObject) survives with its variables and
 * timeline, the rest are removed or created. Only the target frame's actions
 * and sounds run.
 *
 * Depths are Flash's internal ones: the timeline's depth d is d - 16384, and
 * what scripts make (attachMovie, duplicateMovieClip) lives at 0 and up, where
 * the timeline never touches it. A clip that swapDepths moved is the script's
 * too. Removed clips leave the tree at once but are freed when the tick ends,
 * so a script can go on running on a clip it has just removed. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "flash.h"

const FlCxform CX_IDENT = {{256, 256, 256, 256}, {0, 0, 0, 0}};
const FlMatrix M_IDENT = {1, 0, 0, 1, 0, 0};
const FlSprite g_empty_sprite = {0, 0};

void mat_mul(const FlMatrix *a, const FlMatrix *b, FlMatrix *o)
{
    FlMatrix r;
    r.a = b->a * a->a + b->c * a->b;
    r.b = b->b * a->a + b->d * a->b;
    r.c = b->a * a->c + b->c * a->d;
    r.d = b->b * a->c + b->d * a->d;
    r.tx = b->a * a->tx + b->c * a->ty + b->tx;
    r.ty = b->b * a->tx + b->d * a->ty + b->ty;
    *o = r;
}

void mat_apply(const FlMatrix *m, float x, float y, float *ox, float *oy)
{
    *ox = m->a * x + m->c * y + m->tx;
    *oy = m->b * x + m->d * y + m->ty;
}

bool mat_invert(const FlMatrix *m, FlMatrix *o)
{
    float det = m->a * m->d - m->b * m->c;
    if (det == 0)
        return false;
    FlMatrix r;
    r.a = m->d / det;
    r.b = -m->b / det;
    r.c = -m->c / det;
    r.d = m->a / det;
    r.tx = -(r.a * m->tx + r.c * m->ty);
    r.ty = -(r.b * m->tx + r.d * m->ty);
    *o = r;
    return true;
}

void cx_mul(const FlCxform *a, const FlCxform *b, FlCxform *o)
{
    /* a applied first, then b (the parent's) */
    FlCxform r;
    for (int i = 0; i < 4; i++) {
        r.mul[i] = (int16_t)((a->mul[i] * b->mul[i]) >> 8);
        r.add[i] = (int16_t)(((a->add[i] * b->mul[i]) >> 8) + b->add[i]);
    }
    *o = r;
}

/* ------------------------------------------------------------------ op stream */

static inline int32_t s24(const uint8_t *p)
{
    int32_t v = p[0] | (p[1] << 8) | (p[2] << 16);
    if (v & 0x800000)
        v -= 0x1000000;
    return v;
}

const uint8_t *op_decode(const uint8_t *p, FlOp *op)
{
    uint8_t fl = p[0];
    op->flags = fl;
    op->type = p[1];
    op->depth = (uint16_t)(p[2] | (p[3] << 8));
    p += 4;
    op->ch = op->ratio = op->clipdepth = op->name = op->cxform = 0;
    op->fx = 0;
    op->ev_first = 0;
    op->ev_count = 0;
    if (fl & PF_CHAR) {
        op->ch = (uint16_t)(p[0] | (p[1] << 8));
        p += 2;
    }
    if (fl & PF_MATRIX) {
        const float *k = g_abcd[p[0] | (p[1] << 8)];
        op->m.a = k[0];
        op->m.b = k[1];
        op->m.c = k[2];
        op->m.d = k[3];
        op->m.tx = s24(p + 2) / 20.0f;
        op->m.ty = s24(p + 5) / 20.0f;
        p += 8;
    } else {
        op->m = M_IDENT;
    }
    if (fl & PF_CXFORM) {
        op->cxform = (uint16_t)(p[0] | (p[1] << 8));
        p += 2;
    }
    if (fl & PF_RATIO) {
        op->ratio = (uint16_t)(p[0] | (p[1] << 8));
        p += 2;
    }
    if (fl & PF_NAME) {
        op->name = (uint16_t)(p[0] | (p[1] << 8));
        p += 2;
    }
    if (fl & PF_CLIP) {
        op->clipdepth = (uint16_t)(p[0] | (p[1] << 8));
        p += 2;
    }
    if (fl & PF_FX) {
        op->fx = p[0];
        p += 1;
    }
    if (fl & PF_EVENTS) {
        op->ev_first = (uint16_t)(p[0] | (p[1] << 8));
        op->ev_count = p[2];
        p += 3;
    }
    return p;
}

/* ------------------------------------------------------------------ pool */

static Clip *grave;

typedef struct { Clip *owner; float x0, y0, x1, y1; uint8_t st; } SubBox;
static SubBox sbox[POOL_N];

static Clip *alloc_clip(void)
{
    for (int n = 0; n < POOL_N; n++) {
        int i = (P.pool_hint + n) % POOL_N;
        if (i == 0)
            continue;   /* index 0 is never used: makes stale-handle bugs visible */
        if (!P.pool[i]) {
            Clip *c = calloc(1, sizeof(Clip));
            c->idx = (uint16_t)i;
            c->gen = ++P.gens[i];
            if (c->gen == 0)
                c->gen = ++P.gens[i];
            P.pool[i] = c;
            P.pool_hint = i + 1;
            sbox[i].owner = NULL;
            return c;
        }
    }
    plat_log("clip pool exhausted");
    abort();
}

/* ------------------------------------------------------------------ bounds
 * A level's sprites, in their own space: the box around every shape below
 * them, so the renderer can pass over a whole object off the screen instead of
 * visiting its parts to find each one off the screen. Kept per clip until
 * something below it changes (a kid added, removed, moved or replaced); a
 * change marks the clip and the ones above it stale. Stale clips' parents are
 * stale too, so the marking stops at the first one already stale. Text, morphs,
 * buttons and glows have no box here: a sprite holding one is always visited. */
enum { SB_STALE, SB_BOX, SB_NONE, SB_EMPTY };

void clip_bounds_stale(Clip *c)
{
    for (; c; c = c->parent) {
        SubBox *b = &sbox[c->idx];
        if (b->owner != c || b->st == SB_STALE)
            return;
        b->st = SB_STALE;
    }
}

void clip_bounds_reset(void)
{
    memset(sbox, 0, sizeof sbox);
}

static void box_add(float *bx, const FlMatrix *m, float ax, float ay, float bx1, float by1, bool *any)
{
    float xs[4], ys[4];
    mat_apply(m, ax, ay, &xs[0], &ys[0]);
    mat_apply(m, bx1, ay, &xs[1], &ys[1]);
    mat_apply(m, ax, by1, &xs[2], &ys[2]);
    mat_apply(m, bx1, by1, &xs[3], &ys[3]);
    for (int i = 0; i < 4; i++) {
        if (!*any) {
            bx[0] = bx[2] = xs[i];
            bx[1] = bx[3] = ys[i];
            *any = true;
            continue;
        }
        if (xs[i] < bx[0]) bx[0] = xs[i];
        if (xs[i] > bx[2]) bx[2] = xs[i];
        if (ys[i] < bx[1]) bx[1] = ys[i];
        if (ys[i] > bx[3]) bx[3] = ys[i];
    }
}

/* a sprite's box in its own space (x0, y0, x1, y1): 1 a box, 0 nothing below
 * it is drawn, -1 no box (always visit it) */
int clip_sub_bounds(Clip *c, float out[4])
{
    SubBox *b = &sbox[c->idx];
    if (b->owner != c || b->st == SB_STALE) {
#ifdef KOOPA_HOST
        extern long g_rc_recomp;
        g_rc_recomp++;
#endif
        float bx[4] = {0, 0, 0, 0};
        bool any = false, none = false;
        for (int i = 0; i < c->nkids && !none; i++) {
            Clip *k = c->kids[i];
            if (k->fx && g_fx[k->fx].glow && g_fx[k->fx].glow_r > 0) {
                none = true;
                break;
            }
            if (k->type == DO_SHAPE) {
                const FlRect *r = &g_shapes[g_chars[k->ch].idx].bounds;
                box_add(bx, &k->m, r->xmin / 20.0f, r->ymin / 20.0f, r->xmax / 20.0f, r->ymax / 20.0f, &any);
            } else if (k->type == DO_SPRITE) {
                float kb[4];
                int r = clip_sub_bounds(k, kb);
                if (r < 0)
                    none = true;
                else if (r > 0)
                    box_add(bx, &k->m, kb[0], kb[1], kb[2], kb[3], &any);
            } else {
                none = true;   /* text, morph, button */
            }
        }
        b = &sbox[c->idx];
        b->owner = c;
        b->st = none ? SB_NONE : any ? SB_BOX : SB_EMPTY;
        b->x0 = bx[0];
        b->y0 = bx[1];
        b->x1 = bx[2];
        b->y1 = bx[3];
    }
    if (b->st == SB_NONE)
        return -1;
    if (b->st == SB_EMPTY)
        return 0;
    out[0] = b->x0;
    out[1] = b->y0;
    out[2] = b->x1;
    out[3] = b->y1;
    return 1;
}

/* ------------------------------------------------------------------ names
 * A level holds thousands of kids, and scripts look names up on it all the
 * time (every _x, method or missing variable of a clip asks its kids first).
 * Clips with many kids get a hash index of their named kids: a multi-map from
 * the interned name to the kids that have it, the lowest depth winning, as
 * the first match of a scan would. It is kept by insert, remove and rename. */
#define KIX_MIN 24
#define KIX_TOMB ((Clip *)1)

typedef struct {
    Clip *owner;
    Clip **slot;
    int cap, used, tomb;
} KidIx;

static KidIx *kix[POOL_N];

static inline unsigned kix_hash(const Str *name)
{
    return (unsigned)(((uintptr_t)name >> 3) * 2654435761u);
}

static KidIx *kix_get(Clip *p)
{
    KidIx *x = kix[p->idx];
    return x && x->owner == p ? x : NULL;
}

static void kix_drop(Clip *p)
{
    KidIx *x = kix[p->idx];
    if (x && x->owner == p) {
        free(x->slot);
        free(x);
        kix[p->idx] = NULL;
    }
}

void clip_name_index_reset(void)
{
    for (int i = 0; i < POOL_N; i++)
        if (kix[i]) {
            free(kix[i]->slot);
            free(kix[i]);
            kix[i] = NULL;
        }
}

static void kix_put(KidIx *x, Clip *k)
{
    unsigned m = (unsigned)x->cap - 1, h = kix_hash(k->name) & m;
    while (x->slot[h] && x->slot[h] != KIX_TOMB)
        h = (h + 1) & m;
    if (x->slot[h] == KIX_TOMB)
        x->tomb--;
    x->slot[h] = k;
    x->used++;
}

static KidIx *kix_build(Clip *p)
{
    kix_drop(p);
    if (kix[p->idx]) {
        /* a dead owner's (the slot was reused): free it */
        free(kix[p->idx]->slot);
        free(kix[p->idx]);
        kix[p->idx] = NULL;
    }
    int named = 0;
    for (int i = 0; i < p->nkids; i++)
        named += p->kids[i]->name != NULL;
    int cap = 64;
    while (cap < named * 2 + 16)
        cap <<= 1;
    KidIx *x = calloc(1, sizeof *x);
    x->slot = x ? calloc((size_t)cap, sizeof(Clip *)) : NULL;
    if (!x || !x->slot) {
        free(x);
        return NULL;
    }
    x->owner = p;
    x->cap = cap;
    for (int i = 0; i < p->nkids; i++)
        if (p->kids[i]->name)
            kix_put(x, p->kids[i]);
    kix[p->idx] = x;
    return x;
}

static void kix_add(Clip *p, Clip *k)
{
    KidIx *x = kix_get(p);
    if (!x || !k->name)
        return;
    if ((x->used + x->tomb + 1) * 2 > x->cap) {
        /* k is in p's kids already: the rebuild takes it */
        kix_build(p);
        return;
    }
    kix_put(x, k);
}

static void kix_del(Clip *p, Clip *k)
{
    KidIx *x = kix_get(p);
    if (!x || !k->name)
        return;
    unsigned m = (unsigned)x->cap - 1, h = kix_hash(k->name) & m;
    for (int n = 0; n < x->cap && x->slot[h]; n++, h = (h + 1) & m)
        if (x->slot[h] == k) {
            x->slot[h] = KIX_TOMB;
            x->used--;
            x->tomb++;
            return;
        }
}

void clip_rename(Clip *c, Str *name)
{
    if (c->parent)
        kix_del(c->parent, c);
    str_onclip(name);
    c->name = name;
    if (c->parent)
        kix_add(c->parent, c);
}

static void kid_insert(Clip *p, Clip *c)
{
    str_onclip(c->name);
    if (p->nkids == p->capkids) {
        p->capkids = p->capkids ? p->capkids * 2 : 8;
        p->kids = realloc(p->kids, sizeof(Clip *) * p->capkids);
    }
    int i = p->nkids;
    while (i > 0 && p->kids[i - 1]->depth > c->depth) {
        p->kids[i] = p->kids[i - 1];
        i--;
    }
    p->kids[i] = c;
    p->nkids++;
    if (c->type == DO_SPRITE || c->type == DO_BUTTON)
        player_note_insert(c);   /* a shape or text is never on the execution list */
    c->parent = p;
    kix_add(p, c);
    clip_bounds_stale(p);
}

static void kid_remove(Clip *p, Clip *c)
{
    for (int i = 0; i < p->nkids; i++)
        if (p->kids[i] == c) {
            kix_del(p, c);
            clip_bounds_stale(p);
            memmove(&p->kids[i], &p->kids[i + 1], sizeof(Clip *) * (p->nkids - i - 1));
            p->nkids--;
            return;
        }
}

Clip *clip_child_at(Clip *c, int32_t depth)
{
    /* kids are sorted by depth */
    int lo = 0, hi = c->nkids - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int32_t d = c->kids[mid]->depth;
        if (d == depth)
            return c->kids[mid];
        if (d < depth)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return NULL;
}

/* the instance the timeline owns at a depth (not one a script has moved there) */
static Clip *timeline_child_at(Clip *c, int swf_depth)
{
    Clip *k = clip_child_at(c, TIMELINE_DEPTH(swf_depth));
    return k && !(k->cflags & CF_DETACHED) ? k : NULL;
}

Clip *clip_child_by_name(Clip *c, Str *name)
{
#ifdef KOOPA_HOST
    static int off = -1;
    if (off < 0)
        off = getenv("KOOPA_NOKIX") != NULL;
    if (c->nkids < KIX_MIN || off) {
#else
    if (c->nkids < KIX_MIN) {
#endif
        for (int i = 0; i < c->nkids; i++)
            if (c->kids[i]->name == name)
                return c->kids[i];
        return NULL;
    }
    KidIx *x = kix_get(c);
    if (!x && !(x = kix_build(c))) {
        for (int i = 0; i < c->nkids; i++)
            if (c->kids[i]->name == name)
                return c->kids[i];
        return NULL;
    }
    Clip *best = NULL;
    unsigned m = (unsigned)x->cap - 1, h = kix_hash(name) & m;
    for (int n = 0; n < x->cap && x->slot[h]; n++, h = (h + 1) & m) {
        Clip *k = x->slot[h];
        if (k != KIX_TOMB && k->name == name && (!best || k->depth < best->depth))
            best = k;
    }
    return best;
}

static void buttons_del(Clip *c);

void clip_free(Clip *c)
{
    for (int i = 0; i < c->nkids; i++) {
        c->kids[i]->parent = NULL;
        clip_free(c->kids[i]);
    }
    free(c->kids);
    kix_drop(c);
    if (c->type == DO_BUTTON)
        buttons_del(c);
    props_clear(&c->vars);
    if (P.pool[c->idx] == c)
        P.pool[c->idx] = NULL;
    c->alive = false;
    free(c);
}

static void kill_tree(Clip *c)
{
    c->alive = false;
    if (P.pool[c->idx] == c)
        P.pool[c->idx] = NULL;
    for (int i = 0; i < c->nkids; i++)
        kill_tree(c->kids[i]);
}

void clip_remove(Clip *c)
{
    if (!c->alive)
        return;
    if (c->parent)
        kid_remove(c->parent, c);
    kill_tree(c);
    c->grave_next = grave;
    grave = c;
}

void clip_reap(void)
{
    while (grave) {
        Clip *c = grave;
        grave = c->grave_next;
        c->parent = NULL;
        clip_free(c);
    }
}

static void remove_child(Clip *p, Clip *c)
{
    (void)p;
    clip_remove(c);
}

/* ------------------------------------------------------------------ sprites */

static void apply_frame(Clip *c, int frame);
static void build_button(Clip *c);

static int do_type(int ch)
{
    if (ch <= 0 || ch >= g_nchars)
        return -1;
    switch (g_chars[ch].kind) {
    case CH_SPRITE: return DO_SPRITE;
    case CH_SHAPE: return DO_SHAPE;
    case CH_MORPH: return DO_MORPH;
    case CH_BUTTON: return DO_BUTTON;
    case CH_TEXT: return DO_TEXT;
    default: return -1;
    }
}

/* a sprite was made since the player last cleared this (it may need its load) */
bool g_sprite_made;
/* buttons made and not yet freed: with none, the port need not look for any */
int g_nbuttons;
Clip **g_live_buttons;
static int buttons_cap;

static void buttons_add(Clip *c)
{
    if (g_nbuttons == buttons_cap) {
        buttons_cap = buttons_cap ? buttons_cap * 2 : 32;
        g_live_buttons = realloc(g_live_buttons, buttons_cap * sizeof *g_live_buttons);
    }
    g_live_buttons[g_nbuttons++] = c;
}

static void buttons_del(Clip *c)
{
    for (int i = 0; i < g_nbuttons; i++)
        if (g_live_buttons[i] == c) {
            g_live_buttons[i] = g_live_buttons[--g_nbuttons];
            return;
        }
}

void buttons_rebuild(void)
{
    g_nbuttons = 0;
    for (int i = 0; i < POOL_N; i++)
        if (P.pool[i] && P.pool[i]->type == DO_BUTTON)
            buttons_add(P.pool[i]);
}

Clip *clip_new(int type, int ch, Clip *parent)
{
    Clip *c = alloc_clip();
    c->alive = true;
    c->type = (uint8_t)type;
    c->ch = (uint16_t)ch;
    c->m = M_IDENT;
    c->cx = CX_IDENT;
    c->visible = true;
    c->xscale = c->yscale = 100;
    /* AVM1's execution list: a clip joins it when it is made (a sprite's
     * first-frame children right after the sprite); it runs newest first.
     * Checked tick by tick against Ruffle, see player.c */
    c->exec_order = ++P.exec_counter;
    c->born = P.frame_counter;
    if (type == DO_BUTTON)
        buttons_add(c);
    if (type == DO_SPRITE) {
        g_sprite_made = true;
        c->spr = &g_sprites[ch ? g_chars[ch].idx : 0];
        c->nframes = c->spr->nframes;
        c->frame = 0;
        c->playing = true;
    } else if (type == DO_TEXT) {
        const FlText *t = &g_texts[g_chars[ch].idx];
        c->text = g_str[t->text];
    }
    if (parent)
        c->parent = parent;
    return c;
}

static void set_events(Clip *k, uint16_t first, uint16_t count)
{
    k->ev_first = first;
    k->ev_count = count;
    k->ev_mask = 0;
    for (int i = 0; i < count; i++)
        k->ev_mask |= g_events[first + i].mask;
}

/* Enter frame 1 of a new sprite: its children appear at once, its frame-1 actions
 * are queued. */
static void sprite_start(Clip *c)
{
    c->frame = 1;
    if (c->nframes > 0)
        apply_frame(c, 1);
}

void clip_goto_first(Clip *c)
{
    sprite_start(c);
}

static Clip *create_from_op(Clip *p, const FlOp *op, int frame)
{
    int t = do_type(op->ch);
    if (t < 0)
        return NULL;   /* sounds, fonts: not display objects */
    /* A depth holds one object. One a script moved here (swapDepths) is not
     * the timeline's, so a goto's plan leaves it alone, but the timeline
     * placing a new instance at its depth replaces it, as attachMovie does.
     * Keeping both left the sequel's `levelplace` twice at its depth after the
     * airship -> map -> level route, and the next level change swapped the
     * wrong one: the level came up without the player. */
    Clip *old = clip_child_at(p, TIMELINE_DEPTH(op->depth));
    if (old && (old->cflags & CF_DETACHED))
        clip_remove(old);
    Clip *k = clip_new(t, op->ch, p);
    k->depth = TIMELINE_DEPTH(op->depth);
    k->place_frame = (uint16_t)frame;
    if (op->flags & PF_MATRIX)
        k->m = op->m;
    if (op->flags & PF_CXFORM)
        k->cx = g_cxforms[op->cxform];
    if (op->flags & PF_RATIO)
        k->ratio = op->ratio;
    if (op->flags & PF_NAME)
        k->name = g_str[op->name];
    if (op->flags & PF_CLIP)
        k->clipdepth = op->clipdepth;
    if (op->flags & PF_FX)
        k->fx = op->fx;
    set_events(k, op->ev_first, op->ev_count);
    kid_insert(p, k);
    if (t == DO_SPRITE) {
        /* as in Flash: a new sprite's load event is queued as it is made, even
         * mid-action (a goto), before its first frame's scripts */
        player_clip_made(k);
        sprite_start(k);
    }
    else if (t == DO_BUTTON)
        build_button(k);
    return k;
}

#ifdef KOOPA_HOST
/* the Mac build's probes: put a character on a clip, as a timeline would */
Clip *clip_host_place(Clip *p, int ch, int depth)
{
    FlOp op;
    memset(&op, 0, sizeof op);
    op.ch = (uint16_t)ch;
    op.depth = (uint16_t)depth;
    op.flags = PF_CHAR;
    op.m = M_IDENT;
    return create_from_op(p, &op, p->frame);
}
#endif

static void apply_move(Clip *k, const FlOp *op)
{
    if ((op->flags & PF_CHAR) && op->ch != k->ch) {
        int t = do_type(op->ch);
        /* a "replace": the instance keeps its place and takes the new character.
         * Shapes and morphs swap freely; anything else is rare. */
        if (t == DO_SHAPE || t == DO_MORPH) {
            k->ch = op->ch;
            k->type = (uint8_t)t;
        }
    }
    if ((op->flags & PF_MATRIX) && !k->script_moved) {
        k->m = op->m;
        k->have_cached = false;
    }
    if (op->flags & PF_CXFORM)
        k->cx = g_cxforms[op->cxform];
    if (op->flags & PF_RATIO)
        k->ratio = op->ratio;
    if (op->flags & PF_CLIP)
        k->clipdepth = op->clipdepth;
    if (op->flags & PF_FX)
        k->fx = op->fx;
    clip_bounds_stale(k->parent);
}

static void queue_frame_scripts(Clip *c, int frame)
{
    const FlFrame *f = &g_frames[c->spr->frame_first + frame - 1];
    for (int i = 0; i < f->act_count; i++)
        player_queue_script(c, g_frame_actions[f->act_first + i]);
    for (int i = 0; i < f->snd_count; i++) {
        const FlSoundStart *s = &g_sound_starts[f->snd_first + i];
        plat_sound_start(s->sound, s);
    }
}

/* Applies one frame's tags in order (normal playback). */
static void apply_frame(Clip *c, int frame)
{
    const FlFrame *f = &g_frames[c->spr->frame_first + frame - 1];
    const uint8_t *p = g_opstream + f->op_off;
    FlOp op;
    bool scripts_queued = false;
    for (uint32_t i = 0; i < f->op_count; i++) {
        if (i == f->act_op) {
            /* the frame's actions, where they sit among its tags: what is
             * placed after them loads after they run */
            queue_frame_scripts(c, frame);
            scripts_queued = true;
        }
        p = op_decode(p, &op);
        Clip *k = timeline_child_at(c, op.depth);
        if (op.type == OP_REMOVE) {
            if (k)
                remove_child(c, k);
        } else if (op.type == OP_PLACE) {
            if (k)
                remove_child(c, k);
            if (op.flags & PF_CHAR)
                create_from_op(c, &op, frame);
        } else { /* OP_MOVE */
            if (k)
                apply_move(k, &op);
            else if (op.flags & PF_CHAR)
                create_from_op(c, &op, frame);
        }
    }
    if (!scripts_queued)
        queue_frame_scripts(c, frame);
}

/* ---- goto: replay into a plan, then reconcile */

typedef struct {
    bool used;
    uint16_t ch, place_frame, ratio, clipdepth, name;
    uint16_t ev_first, ev_count;
    bool has_m, has_cx, has_ratio, has_clip, has_fx;
    uint8_t fx;
    bool late;      /* placed in the target frame after its actions */
    FlMatrix m;
    FlCxform cx;
    Clip *keep;     /* existing instance this entry continues */
    uint32_t stamp; /* the entry belongs to the current plan only if this matches */
} Plan;

static Plan *plan_buf;
static int plan_n;
static uint32_t plan_stamp;
static uint16_t *touched;
static int ntouched;

/* The plan's entry for a (SWF) depth, cleared the first time this plan touches
 * it, so a goto does not clear the whole table. */
static Plan *plan_entry(int depth)
{
    Plan *e = &plan_buf[depth];
    if (e->stamp != plan_stamp) {
        memset(e, 0, sizeof *e);
        e->stamp = plan_stamp;
        touched[ntouched++] = (uint16_t)depth;
    }
    return e;
}

static bool plan_late;   /* the op being planned comes after the target frame's actions */

static void plan_op(const FlOp *op, int frame)
{
    if (op->depth >= plan_n)
        return;
    Plan *e = plan_entry(op->depth);
    if (op->type == OP_REMOVE) {
        e->used = false;
        return;
    }
    if (op->type == OP_PLACE || (!e->used && (op->flags & PF_CHAR))) {
        uint32_t st = e->stamp;
        memset(e, 0, sizeof *e);
        e->stamp = st;
        e->used = true;
        e->ch = op->ch;
        e->place_frame = (uint16_t)frame;
        e->ev_first = op->ev_first;
        e->ev_count = op->ev_count;
        e->name = (op->flags & PF_NAME) ? op->name : 0;
        e->late = plan_late;
    } else if (!e->used) {
        return;
    } else if ((op->flags & PF_CHAR) && op->ch != e->ch) {
        e->ch = op->ch;
    }
    if (op->flags & PF_MATRIX) {
        e->has_m = true;
        e->m = op->m;
    }
    if (op->flags & PF_CXFORM) {
        e->has_cx = true;
        e->cx = g_cxforms[op->cxform];
    }
    if (op->flags & PF_RATIO) {
        e->has_ratio = true;
        e->ratio = op->ratio;
    }
    if (op->flags & PF_CLIP) {
        e->has_clip = true;
        e->clipdepth = op->clipdepth;
    }
    if (op->flags & PF_FX) {
        e->has_fx = true;
        e->fx = op->fx;
    }
}

static bool timeline_owned(Clip *k)
{
    return k->depth < 0 && !(k->cflags & CF_DETACHED) && k->depth + 16384 < plan_n;
}

void clip_goto(Clip *c, int target, bool play)
{
    if (c->type != DO_SPRITE || c->nframes == 0)
        return;
    if (target < 1)
        target = 1;
    if (target > c->nframes)
        target = c->nframes;
    c->playing = play;
    if (target == c->frame)
        return;
    if (!plan_buf) {
        plan_n = g_max_depth + 1;
        plan_buf = calloc(plan_n, sizeof(Plan));
        touched = malloc(sizeof(uint16_t) * plan_n);
    }

    Plan *pl = plan_buf;
    plan_stamp++;
    ntouched = 0;
    int from;
    if (target < c->frame) {
        from = 1;
    } else {
        from = c->frame + 1;
        for (int i = 0; i < c->nkids; i++) {
            Clip *k = c->kids[i];
            if (!timeline_owned(k))
                continue;
            Plan *e = plan_entry(k->depth + 16384);
            e->used = true;
            e->ch = k->ch;
            e->place_frame = k->place_frame;
            e->keep = k;
        }
    }
    FlOp op;
    for (int fr = from; fr <= target; fr++) {
        const FlFrame *f = &g_frames[c->spr->frame_first + fr - 1];
        const uint8_t *p = g_opstream + f->op_off;
        for (uint32_t i = 0; i < f->op_count; i++) {
            p = op_decode(p, &op);
            plan_late = fr == target && i >= f->act_op;
            plan_op(&op, fr);
        }
    }
    plan_late = false;
    if (target < c->frame) {
        /* match existing instances to the rebuilt plan */
        for (int i = 0; i < c->nkids; i++) {
            Clip *k = c->kids[i];
            if (!timeline_owned(k))
                continue;
            Plan *e = &pl[k->depth + 16384];
            if (e->stamp == plan_stamp && e->used && e->ch == k->ch && e->place_frame == k->place_frame)
                e->keep = k;
        }
    }
    /* remove instances the plan drops */
    for (int i = c->nkids - 1; i >= 0; i--) {
        Clip *k = c->kids[i];
        if (!timeline_owned(k))
            continue;
        Plan *e = &pl[k->depth + 16384];
        if (e->stamp != plan_stamp || !e->used || e->keep != k)
            remove_child(c, k);
    }
    /* depths in increasing order (insertion sort: plans are small) */
    for (int i = 1; i < ntouched; i++) {
        uint16_t d = touched[i];
        int j = i;
        while (j > 0 && touched[j - 1] > d) {
            touched[j] = touched[j - 1];
            j--;
        }
        touched[j] = d;
    }
    /* copy the plan first: creating children can re-enter clip_goto */
    int n = 0;
    Plan stackcopy[32];
    Plan *copy = ntouched <= 32 ? stackcopy : malloc(sizeof(Plan) * ntouched);
    uint16_t depths_stack[32];
    uint16_t *depths = ntouched <= 32 ? depths_stack : malloc(sizeof(uint16_t) * ntouched);
    for (int i = 0; i < ntouched; i++)
        if (pl[touched[i]].used) {
            depths[n] = touched[i];
            copy[n++] = pl[touched[i]];
        }
    /* two passes: what the target frame places after its actions is made
     * after they are queued, as playing the frame's tags in order would */
    for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < n; i++) {
        Plan *e = &copy[i];
        if (e->late != (pass == 1))
            continue;
        Clip *k = e->keep;
        if (k) {
            if (e->ch != k->ch) {
                int t = do_type(e->ch);
                if (t == DO_SHAPE || t == DO_MORPH) {
                    k->ch = e->ch;
                    k->type = (uint8_t)t;
                }
            }
            if (e->has_m && !k->script_moved) {
                k->m = e->m;
                k->have_cached = false;
            }
            if (e->has_cx)
                k->cx = e->cx;
            if (e->has_ratio)
                k->ratio = e->ratio;
            if (e->has_clip)
                k->clipdepth = e->clipdepth;
            if (e->has_fx)
                k->fx = e->fx;
            clip_bounds_stale(k->parent);
        } else {
            memset(&op, 0, sizeof op);
            op.type = OP_PLACE;
            op.depth = depths[i];
            op.ch = e->ch;
            op.flags = PF_CHAR;
            op.m = M_IDENT;
            op.ev_first = e->ev_first;
            op.ev_count = (uint8_t)e->ev_count;
            if (e->has_m) {
                op.flags |= PF_MATRIX;
                op.m = e->m;
            }
            if (e->name) {
                op.flags |= PF_NAME;
                op.name = e->name;
            }
            Clip *nk = create_from_op(c, &op, e->place_frame);
            if (nk) {
                if (e->has_cx)
                    nk->cx = e->cx;
                nk->ratio = e->ratio;
                nk->clipdepth = e->clipdepth;
                nk->fx = e->fx;
                clip_bounds_stale(c);
            }
        }
    }
    if (pass == 0) {
        c->frame = target;
        queue_frame_scripts(c, target);
    }
    }
    if (copy != stackcopy)
        free(copy);
    if (depths != depths_stack)
        free(depths);
}

int clip_find_label(Clip *c, Str *label)
{
    if (c->type != DO_SPRITE)
        return 0;
    for (int i = 0; i < c->nframes; i++) {
        int l = g_frames[c->spr->frame_first + i].label;
        if (l && (g_str[l] == label || strcasecmp(g_str[l]->s, label->s) == 0))
            return i + 1;
    }
    return 0;
}

/* Normal playback: called once per tick by the player for playing sprites. */
void clip_advance(Clip *c)
{
    if (c->type != DO_SPRITE || !c->playing || c->nframes <= 1)
        return;
    if (c->frame >= c->nframes)
        clip_goto(c, 1, true);
    else {
        c->frame++;
        apply_frame(c, c->frame);
    }
}

/* ------------------------------------------------------------------ made by scripts */

static int export_char(Str *linkage)
{
    for (int i = 0; i < g_nexports; i++)
        if (g_str[g_exports[i].name] == linkage)
            return g_exports[i].ch;
    for (int i = 0; i < g_nexports; i++)
        if (strcasecmp(g_str[g_exports[i].name]->s, linkage->s) == 0)
            return g_exports[i].ch;
    return 0;
}

static Clip *place_dynamic(Clip *p, int ch, Str *name, int32_t depth, Obj *init)
{
    int t = do_type(ch);
    if (t < 0)
        return NULL;
    Clip *old = clip_child_at(p, depth);
    if (old)
        clip_remove(old);
    Clip *k = clip_new(t, ch, p);
    k->depth = depth;
    k->cflags = CF_DYNAMIC;
    k->name = name && name->len ? name : NULL;
    kid_insert(p, k);
    if (init)
        for (int i = 0; i < init->props.n; i++) {
            str_onclip(init->props.p[i].name);
            props_set(&k->vars, init->props.p[i].name, init->props.p[i].v);
        }
    if (t == DO_SPRITE) {
        player_clip_made(k);
        sprite_start(k);
    } else if (t == DO_BUTTON) {
        build_button(k);
    }
    return k;
}

Clip *clip_attach(Clip *p, Str *linkage, Str *name, int32_t depth, Obj *init)
{
    int ch = export_char(linkage);
    if (!ch) {
        plat_log("attachMovie: no symbol exported as %s", linkage->s);
        return NULL;
    }
    return place_dynamic(p, ch, name, depth, init);
}

Clip *clip_create_empty(Clip *p, Str *name, int32_t depth)
{
    Clip *old = clip_child_at(p, depth);
    if (old)
        clip_remove(old);
    Clip *k = clip_new(DO_SPRITE, 0, p);
    /* an empty sprite: no frames */
    k->spr = &g_empty_sprite;
    k->nframes = 0;
    k->frame = 1;
    k->depth = depth;
    k->cflags = CF_DYNAMIC;
    k->name = name && name->len ? name : NULL;
    k->loaded = true;
    kid_insert(p, k);
    return k;
}

Clip *clip_duplicate(Clip *c, Str *name, int32_t depth, Obj *init)
{
    if (!c->parent || c == P.root)
        return NULL;
    Clip *k = place_dynamic(c->parent, c->ch, name, depth, init);
    if (!k)
        return NULL;
    k->m = c->m;
    k->cx = c->cx;
    k->visible = c->visible;
    k->fx = c->fx;
    clip_bounds_stale(k->parent);
    k->script_moved = c->script_moved;
    k->xscale = c->xscale;
    k->yscale = c->yscale;
    k->rotation = c->rotation;
    k->skew = c->skew;
    k->have_cached = c->have_cached;
    /* clip events carry over; variables do not */
    set_events(k, c->ev_first, c->ev_count);
    return k;
}

void clip_swap_depths(Clip *c, int32_t depth)
{
    Clip *p = c->parent;
    if (!p || depth == c->depth)
        return;
    Clip *o = clip_child_at(p, depth);
    kid_remove(p, c);
    if (o) {
        kid_remove(p, o);
        o->depth = c->depth;
        o->cflags |= CF_DETACHED;
        kid_insert(p, o);
    }
    c->depth = depth;
    c->cflags |= CF_DETACHED;
    kid_insert(p, c);
}

int32_t clip_next_depth(Clip *c)
{
    int32_t d = 0;
    for (int i = 0; i < c->nkids; i++)
        if (c->kids[i]->depth >= d)
            d = c->kids[i]->depth + 1;
    return d;
}

/* ------------------------------------------------------------------ buttons */

static void build_button(Clip *c)
{
    const FlButton *b = &g_buttons[g_chars[c->ch].idx];
    int bit = c->bstate == 2 ? 4 : c->bstate == 1 ? 2 : 1;
    for (int i = c->nkids - 1; i >= 0; i--)
        clip_remove(c->kids[i]);
    for (int i = 0; i < b->rec_count; i++) {
        const FlButtonRec *r = &g_button_recs[b->rec_first + i];
        if (!(r->states & bit))
            continue;
        int t = do_type(r->ch);
        if (t < 0)
            continue;
        Clip *k = clip_new(t, r->ch, c);
        k->depth = TIMELINE_DEPTH(r->depth);
        k->m = g_matrices[r->matrix];
        k->cx = g_cxforms[r->cxform];
        kid_insert(c, k);
        if (t == DO_SPRITE)
            sprite_start(k);
    }
}

void clip_button_state(Clip *c, int state)
{
    if (c->bstate == state)
        return;
    c->bstate = (uint8_t)state;
    build_button(c);
}

/* Hit area of a button in its own space. */
bool button_hit_bounds(Clip *c, const FlMatrix *m, float *x0, float *y0, float *x1, float *y1)
{
    const FlButton *b = &g_buttons[g_chars[c->ch].idx];
    bool any = false;
    for (int i = 0; i < b->rec_count; i++) {
        const FlButtonRec *r = &g_button_recs[b->rec_first + i];
        if (!(r->states & 8))
            continue;
        int t = do_type(r->ch);
        if (t < 0 || t == DO_SPRITE)
            continue;
        Clip tmp;
        memset(&tmp, 0, sizeof tmp);
        tmp.type = (uint8_t)t;
        tmp.ch = r->ch;
        tmp.alive = true;
        FlMatrix mm;
        mat_mul(&g_matrices[r->matrix], m, &mm);
        float a0, b0, a1, b1;
        tmp.m = M_IDENT;
        if (clip_bounds(&tmp, &mm, &a0, &b0, &a1, &b1)) {
            if (!any) {
                *x0 = a0; *y0 = b0; *x1 = a1; *y1 = b1;
                any = true;
            } else {
                if (a0 < *x0) *x0 = a0;
                if (b0 < *y0) *y0 = b0;
                if (a1 > *x1) *x1 = a1;
                if (b1 > *y1) *y1 = b1;
            }
        }
    }
    return any;
}

/* Is (x, y) (under m) inside the button's hit area: its shapes' outlines,
 * even-odd, so a frame with a hole lets clicks through the hole. */
bool button_hit_point(Clip *c, const FlMatrix *m, float x, float y)
{
    const FlButton *b = &g_buttons[g_chars[c->ch].idx];
    for (int i = 0; i < b->rec_count; i++) {
        const FlButtonRec *r = &g_button_recs[b->rec_first + i];
        if (!(r->states & 8))
            continue;
        FlMatrix mm, inv;
        mat_mul(&g_matrices[r->matrix], m, &mm);
        if (r->edge_count) {
            if (!mat_invert(&mm, &inv))
                continue;
            float lx, ly;
            mat_apply(&inv, x, y, &lx, &ly);
            bool in = false;
            for (uint32_t e = r->edge_first; e < r->edge_first + r->edge_count; e++) {
                const float *s = g_hit_edges[e];
                if ((s[1] > ly) != (s[3] > ly)) {
                    float xc = s[0] + (ly - s[1]) * (s[2] - s[0]) / (s[3] - s[1]);
                    if (xc > lx)
                        in = !in;
                }
            }
            if (in)
                return true;
            continue;
        }
        /* sprites and others in the hit state: their bounds */
        int t = do_type(r->ch);
        if (t < 0)
            continue;
        Clip tmp;
        memset(&tmp, 0, sizeof tmp);
        tmp.type = (uint8_t)t;
        tmp.ch = r->ch;
        tmp.alive = true;
        tmp.m = M_IDENT;
        float a0, b0, a1, b1;
        if (t != DO_SPRITE && clip_bounds(&tmp, &mm, &a0, &b0, &a1, &b1) && x >= a0 && x <= a1 && y >= b0 && y <= b1)
            return true;
    }
    return false;
}

/* ------------------------------------------------------------------ geometry */

void clip_global_matrix(Clip *c, FlMatrix *out)
{
    FlMatrix m = c->m;
    for (Clip *p = c->parent; p; p = p->parent)
        mat_mul(&m, &p->m, &m);
    *out = m;
}

static bool rect_bounds(const FlRect *r, const FlMatrix *m, float *x0, float *y0, float *x1, float *y1)
{
    float xs[4], ys[4];
    float ax = r->xmin / 20.0f, bx = r->xmax / 20.0f, ay = r->ymin / 20.0f, by = r->ymax / 20.0f;
    mat_apply(m, ax, ay, &xs[0], &ys[0]);
    mat_apply(m, bx, ay, &xs[1], &ys[1]);
    mat_apply(m, ax, by, &xs[2], &ys[2]);
    mat_apply(m, bx, by, &xs[3], &ys[3]);
    *x0 = *x1 = xs[0];
    *y0 = *y1 = ys[0];
    for (int i = 1; i < 4; i++) {
        if (xs[i] < *x0) *x0 = xs[i];
        if (xs[i] > *x1) *x1 = xs[i];
        if (ys[i] < *y0) *y0 = ys[i];
        if (ys[i] > *y1) *y1 = ys[i];
    }
    return true;
}

const FlRect *clip_shape_rect(Clip *c)
{
    if (c->type == DO_SHAPE)
        return &g_shapes[g_chars[c->ch].idx].bounds;
    if (c->type == DO_MORPH) {
        const FlMorph *mo = &g_morphs[g_chars[c->ch].idx];
        /* the state rendered for this ratio */
        int best = mo->st_first;
        for (int i = 0; i < mo->st_count; i++)
            if (g_morph_states[mo->st_first + i].ratio <= c->ratio)
                best = mo->st_first + i;
        return &g_shapes[g_morph_states[best].shape].bounds;
    }
    if (c->type == DO_TEXT)
        return &g_texts[g_chars[c->ch].idx].bounds;
    return NULL;
}

/* Bounds of c's content under matrix m (m maps c's own space). */
bool clip_bounds(Clip *c, const FlMatrix *m, float *x0, float *y0, float *x1, float *y1)
{
    const FlRect *r = clip_shape_rect(c);
    if (r)
        return rect_bounds(r, m, x0, y0, x1, y1);
    bool any = false;
    for (int i = 0; i < c->nkids; i++) {
        Clip *k = c->kids[i];
        FlMatrix km;
        mat_mul(&k->m, m, &km);
        float a0, b0, a1, b1;
        if (!clip_bounds(k, &km, &a0, &b0, &a1, &b1))
            continue;
        if (!any) {
            *x0 = a0; *y0 = b0; *x1 = a1; *y1 = b1;
            any = true;
        } else {
            if (a0 < *x0) *x0 = a0;
            if (b0 < *y0) *y0 = b0;
            if (a1 > *x1) *x1 = a1;
            if (b1 > *y1) *y1 = b1;
        }
    }
    return any;
}

/* what clip_hittest computes for one side: c's box on the stage */
bool clip_world_bounds(Clip *c, float b[4])
{
    FlMatrix m;
    clip_global_matrix(c, &m);
    return clip_bounds(c, &m, &b[0], &b[1], &b[2], &b[3]);
}

bool clip_hittest(Clip *a, Clip *b)
{
    if (!a || !b)
        return false;
    FlMatrix ma, mb;
    clip_global_matrix(a, &ma);
    clip_global_matrix(b, &mb);
    float ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
    if (!clip_bounds(a, &ma, &ax0, &ay0, &ax1, &ay1))
        return false;
    if (!clip_bounds(b, &mb, &bx0, &by0, &bx1, &by1))
        return false;
    return ax0 <= bx1 && bx0 <= ax1 && ay0 <= by1 && by0 <= ay1;
}

/* shapeFlag: any of the shapes under c contains the point (by its bounds) */
static bool point_in_shapes(Clip *c, const FlMatrix *m, float x, float y)
{
    if (!c->visible && c->parent)
        return false;
    const FlRect *r = clip_shape_rect(c);
    if (r) {
        float x0, y0, x1, y1;
        rect_bounds(r, m, &x0, &y0, &x1, &y1);
        return x >= x0 && x <= x1 && y >= y0 && y <= y1;
    }
    for (int i = 0; i < c->nkids; i++) {
        FlMatrix km;
        mat_mul(&c->kids[i]->m, m, &km);
        if (point_in_shapes(c->kids[i], &km, x, y))
            return true;
    }
    return false;
}

bool clip_hittest_point(Clip *c, float x, float y, bool shape)
{
    FlMatrix g;
    clip_global_matrix(c, &g);
#ifdef KOOPA_HOST
    static int dbg = -1;
    if (dbg < 0)
        dbg = getenv("KOOPA_HITPOINT") != NULL;
    if (dbg)
        fprintf(stderr, "  hitTest point (%.0f,%.0f) shape=%d on ch%d %s\n", x, y, shape, c->ch,
                c->name ? c->name->s : "-");
#endif
    if (shape)
        return point_in_shapes(c, &g, x, y);
    float x0, y0, x1, y1;
    if (!clip_bounds(c, &g, &x0, &y0, &x1, &y1))
        return false;
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

/* ------------------------------------------------------------------ properties */

int clip_prop_index(Str *name)
{
    return name->pid;
}

static void cache_transform(Clip *c)
{
    if (c->have_cached)
        return;
    FlMatrix *m = &c->m;
    /* as Flash: both scales positive, and each axis its own angle, so a
     * mirrored placement (a = -1, d = 1) is rotation 180 with the y axis at 0.
     * Setting _xscale/_yscale to 100 then keeps the mirror (A Koopa's Revenge
     * 2's 1-6 boss sets both every frame on mirrored parts) */
    c->xscale = sqrt(m->a * m->a + m->b * m->b) * 100.0;
    c->yscale = sqrt(m->c * m->c + m->d * m->d) * 100.0;
    c->rotation = atan2(m->b, m->a) * 180.0 / M_PI;
    c->skew = atan2(-m->c, m->d) * 180.0 / M_PI;
    c->have_cached = true;
}

void clip_skew_from_matrix(Clip *c)
{
    /* the y axis's angle that rebuild_matrix needs for this matrix and yscale */
    double ys = c->yscale / 100.0;
    c->skew = ys != 0 ? atan2(-c->m.c / ys, c->m.d / ys) * 180.0 / M_PI : c->rotation;
}

static void rebuild_matrix(Clip *c)
{
    double r = c->rotation * M_PI / 180.0, k = c->skew * M_PI / 180.0;
    double xs = c->xscale / 100.0, ys = c->yscale / 100.0;
    c->m.a = (float)(xs * cos(r));
    c->m.b = (float)(xs * sin(r));
    c->m.c = (float)(-ys * sin(k));
    c->m.d = (float)(ys * cos(k));
    clip_bounds_stale(c->parent);
}

Str *clip_target_path(Clip *c)
{
    char buf[512];
    char tmp[512];
    buf[0] = 0;
    for (Clip *p = c; p && p->parent; p = p->parent) {
        snprintf(tmp, sizeof tmp, "/%s%s", p->name ? p->name->s : "instance", buf);
        strcpy(buf, tmp);
    }
    if (!buf[0])
        strcpy(buf, "/");
    return str_intern(buf, strlen(buf));
}

Str *clip_dot_path(Clip *c)
{
    char buf[512];
    char tmp[512];
    buf[0] = 0;
    for (Clip *p = c; p && p->parent; p = p->parent) {
        snprintf(tmp, sizeof tmp, ".%s%s", p->name ? p->name->s : "instance", buf);
        strcpy(buf, tmp);
    }
    snprintf(tmp, sizeof tmp, "_level0%s", buf);
    return str_intern(tmp, strlen(tmp));
}

static void local_mouse(Clip *c, float *x, float *y)
{
    FlMatrix g, inv;
    clip_global_matrix(c, &g);
    if (!mat_invert(&g, &inv)) {
        *x = *y = 0;
        return;
    }
    mat_apply(&inv, P.mouse_x, P.mouse_y, x, y);
}

void clip_get_prop(Clip *c, int prop, Value *out)
{
    float x0, y0, x1, y1;
    switch (prop) {
    case 0: *out = v_num(round(c->m.tx * 20.0) / 20.0); break;
    case 1: *out = v_num(round(c->m.ty * 20.0) / 20.0); break;
    case 2: cache_transform(c); *out = v_num(c->xscale); break;
    case 3: cache_transform(c); *out = v_num(c->yscale); break;
    case 4: *out = v_num(c->type == DO_SPRITE ? c->frame : 1); break;
    case 5: *out = v_num(c->type == DO_SPRITE ? c->nframes : 1); break;
    case 6: *out = v_num(c->cx.mul[3] * 100.0 / 256.0); break;
    case 7: *out = v_bool(c->visible); break;
    case 8:
    case 9:
        if (clip_bounds(c, &c->m, &x0, &y0, &x1, &y1))
            *out = v_num(prop == 8 ? x1 - x0 : y1 - y0);
        else
            *out = v_num(0);
        break;
    case 10: cache_transform(c); *out = v_num(c->rotation); break;
    case 11: *out = v_str(clip_target_path(c)); break;
    case 12: *out = v_num(c->type == DO_SPRITE ? c->nframes : 1); break;
    case 13: *out = c->name ? v_str(c->name) : v_str(g_str[0]); break;
    case 20:
    case 21: {
        float x, y;
        local_mouse(c, &x, &y);
        *out = v_num(prop == 20 ? x : y);
        break;
    }
    case 15:
        /* where the movie was loaded from. The game turns its medals on only
         * where it is hosted with them (Newgrounds): say so, and the port keeps
         * them (port_ng_call). Nothing is fetched from it. */
        *out = v_str(str_c("https://uploads.ungrounded.net/akoopasrevenge2v2p9p0p4.swf"));
        break;
    case 16: *out = v_num(1); break;
    case 19: *out = v_str(str_c("HIGH")); break;
    default: *out = v_undef(); break;
    }
}

void clip_set_prop(Clip *c, int prop, Value v)
{
    double n = to_num(v);
    switch (prop) {
    case 0: if (!isnan(n)) { c->m.tx = (float)n; c->script_moved = true; clip_bounds_stale(c->parent); } break;
    case 1: if (!isnan(n)) { c->m.ty = (float)n; c->script_moved = true; clip_bounds_stale(c->parent); } break;
    case 2: if (!isnan(n)) { cache_transform(c); c->xscale = n; rebuild_matrix(c); c->script_moved = true; } break;
    case 3: if (!isnan(n)) { cache_transform(c); c->yscale = n; rebuild_matrix(c); c->script_moved = true; } break;
    case 6: if (!isnan(n)) c->cx.mul[3] = (int16_t)(n * 256.0 / 100.0); break;
    case 7: c->visible = to_bool(v); break;
    case 10: if (!isnan(n)) { cache_transform(c); double r = fmod(n, 360.0); if (r > 180) r -= 360; if (r < -180) r += 360; c->skew += r - c->rotation; c->rotation = r; rebuild_matrix(c); c->script_moved = true; } break;
    case 13: clip_rename(c, str_c(to_str(v)->s)); break;
    case 8:
    case 9: {
        float x0, y0, x1, y1;
        if (isnan(n) || !clip_bounds(c, &c->m, &x0, &y0, &x1, &y1))
            break;
        cache_transform(c);
        double cur = prop == 8 ? x1 - x0 : y1 - y0;
        if (cur > 0) {
            if (prop == 8)
                c->xscale *= n / cur;
            else
                c->yscale *= n / cur;
            rebuild_matrix(c);
            c->script_moved = true;
        }
        break;
    }
    default: break;
    }
}

/* state.c: savestates. Not in the original game: the port's suspend feature.
 *
 * A state is the whole runtime between two ticks (the action queue is empty
 * then): every clip in the pool with its slot and generation, so the clip
 * handles held in variables stay valid; every object reachable from them
 * (plain objects, arrays, functions with their closures, activations, colours);
 * the properties scripts set on the builtin objects; and the player's counters.
 * Strings are written out and interned again. Builtin functions are written by
 * their id, builtin objects by their place in builtins_init.
 *
 * The game's SharedObjects (its three save files) are stored by name only and
 * re-attached to the live ones on load: loading a state must never roll back
 * what the player saved. Lives, coins and level progress are the game's own
 * variables, so those do come back.
 *
 * A load parses and checks the whole file before it replaces anything. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"
#include "builtins.h"

Obj *so_get(Str *name);
void player_state_reset(void);
extern Obj *g_perm[64];
extern int g_nperm;

#define MAGIC 0x3253524bu   /* "KRS2" */
#define VERSION 1
#define MAX_OBJS 1000000

/* the host can load a 3DS state, to debug it (its Clip is larger, nothing else) */
bool g_state_any_build;

static uint32_t build_sig(void)
{
    uint32_t h = 2166136261u;
    int parts[] = {g_nchars, g_nscripts, g_nstrings, g_nimages, g_nfuncs, g_nperm, (int)sizeof(Clip), POOL_N};
    for (unsigned i = 0; i < sizeof parts / sizeof parts[0]; i++)
        h = (h ^ (uint32_t)parts[i]) * 16777619u;
    return h;
}

/* ------------------------------------------------------------------ writing */

typedef struct {
    uint8_t *b;
    size_t n, cap;
} Buf;

static void put(Buf *w, const void *p, size_t n)
{
    if (w->n + n > w->cap) {
        while (w->n + n > w->cap)
            w->cap = w->cap ? w->cap * 2 : 65536;
        w->b = realloc(w->b, w->cap);
    }
    memcpy(w->b + w->n, p, n);
    w->n += n;
}

static void put8(Buf *w, uint8_t v) { put(w, &v, 1); }
static void put16(Buf *w, uint16_t v) { put(w, &v, 2); }
static void put32(Buf *w, uint32_t v) { put(w, &v, 4); }
static void putf(Buf *w, float v) { put(w, &v, 4); }
static void putd(Buf *w, double v) { put(w, &v, 8); }

static void put_str(Buf *w, const Str *s)
{
    if (!s) {
        put32(w, 0xffffffffu);
        return;
    }
    put32(w, s->len);
    put(w, s->s, s->len);
}

/* how an object is written */
enum { OK_PLAIN, OK_PERM, OK_NATIVE, OK_SO, OK_SO_DATA, OK_ARRAY, OK_FUNC, OK_ACT, OK_COLOR, OK_BOXED };

/* objects get ids in the order they are first met; 0 is none */
typedef struct {
    Obj **o;
    int n, cap;
    Obj **ht;
    uint32_t *hid;
    int htcap;
} ObjList;

static uint32_t hptr(const void *p) { uintptr_t x = (uintptr_t)p; return (uint32_t)((x >> 4) ^ (x >> 20)) * 2654435761u; }

static void ht_grow(ObjList *l)
{
    int cap = l->htcap ? l->htcap * 2 : 1024;
    Obj **ht = calloc(cap, sizeof *ht);
    uint32_t *hid = calloc(cap, sizeof *hid);
    for (int i = 0; i < l->n; i++) {
        uint32_t h = hptr(l->o[i]) & (cap - 1);
        while (ht[h])
            h = (h + 1) & (cap - 1);
        ht[h] = l->o[i];
        hid[h] = (uint32_t)i + 1;
    }
    free(l->ht);
    free(l->hid);
    l->ht = ht;
    l->hid = hid;
    l->htcap = cap;
}

static uint32_t obj_id(ObjList *l, Obj *o)
{
    if (!o)
        return 0;
    if (l->n * 2 >= l->htcap)
        ht_grow(l);
    uint32_t h = hptr(o) & (l->htcap - 1);
    while (l->ht[h]) {
        if (l->ht[h] == o)
            return l->hid[h];
        h = (h + 1) & (l->htcap - 1);
    }
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 256;
        l->o = realloc(l->o, sizeof *l->o * l->cap);
    }
    l->o[l->n++] = o;
    l->ht[h] = o;
    l->hid[h] = (uint32_t)l->n;
    return (uint32_t)l->n;
}

static Obj *so_of_data(Obj *o)
{
    for (int i = 0; i < P.nshared; i++) {
        Value *dv = props_get(&P.shared[i]->props, str_c("data"));
        if (dv && dv->t == V_OBJ && dv->u.o == o)
            return P.shared[i];
    }
    return NULL;
}

static int perm_index(Obj *o)
{
    for (int i = 0; i < g_nperm; i++)
        if (g_perm[i] == o)
            return i;
    return -1;
}

static int obj_kind(Obj *o)
{
    if (perm_index(o) >= 0) return OK_PERM;
    switch (o->kind) {
    case OBJ_NATIVE: return OK_NATIVE;
    case OBJ_SO: return OK_SO;
    case OBJ_ARRAY: return OK_ARRAY;
    case OBJ_FUNC: return OK_FUNC;
    case OBJ_ACT: return OK_ACT;
    case OBJ_COLOR: return OK_COLOR;
    case OBJ_BOXED: return OK_BOXED;
    default: break;
    }
    if (so_of_data(o)) return OK_SO_DATA;
    return OK_PLAIN;
}

static void put_value(Buf *w, ObjList *ol, Value v)
{
    put8(w, v.t);
    switch (v.t) {
    case V_NUM: putd(w, v.u.n); break;
    case V_BOOL: put8(w, v.u.b); break;
    case V_STR: put_str(w, v.u.s); break;
    case V_OBJ: put32(w, obj_id(ol, v.u.o)); break;
    case V_CLIP: put16(w, v.u.c.idx); put16(w, v.u.c.gen); break;
    default: break;
    }
}

static void put_props(Buf *w, ObjList *ol, const Props *ps)
{
    put32(w, (uint32_t)ps->n);
    for (int i = 0; i < ps->n; i++) {
        put_str(w, ps->p[i].name);
        put_value(w, ol, ps->p[i].v);
    }
}

bool state_save(const char *name, int32_t extra0, int32_t extra1)
{
    Buf w = {0};
    Buf objs = {0};   /* written after the clips, once every object has an id */
    ObjList ol = {0};

    put32(&w, MAGIC);
    put32(&w, VERSION);
    put32(&w, build_sig());
    put32(&w, (uint32_t)extra0);
    put32(&w, (uint32_t)extra1);
    put16(&w, P.root->idx);
    put32(&w, (uint32_t)P.pool_hint);
    put32(&w, P.exec_counter);
    put32(&w, P.frame_counter);
    put32(&w, P.rng);
    put8(&w, P.mouse_shown);
    put(&w, P.gens, sizeof P.gens);

    /* the builtin objects come first, so they keep ids 1..g_nperm */
    for (int i = 0; i < g_nperm; i++)
        obj_id(&ol, g_perm[i]);

    uint32_t nclips = 0;
    for (int i = 0; i < POOL_N; i++)
        nclips += P.pool[i] != NULL;
    put32(&w, nclips);
    for (int i = 0; i < POOL_N; i++) {
        Clip *c = P.pool[i];
        if (!c)
            continue;
        put16(&w, c->idx);
        put16(&w, c->gen);
        put8(&w, c->type);
        put16(&w, c->ch);
        put32(&w, (uint32_t)c->depth);
        put16(&w, c->clipdepth);
        put16(&w, c->ratio);
        put16(&w, c->place_frame);
        put8(&w, c->fx);
        put8(&w, c->cflags);
        put_str(&w, c->name);
        put16(&w, c->parent ? c->parent->idx : 0);
        putf(&w, c->m.a); putf(&w, c->m.b); putf(&w, c->m.c);
        putf(&w, c->m.d); putf(&w, c->m.tx); putf(&w, c->m.ty);
        put(&w, &c->cx, sizeof c->cx);
        put8(&w, c->visible);
        put8(&w, c->script_moved);
        putd(&w, c->xscale); putd(&w, c->yscale); putd(&w, c->rotation);
        put8(&w, c->have_cached);
        put32(&w, (uint32_t)c->frame);
        put32(&w, (uint32_t)c->nframes);
        put8(&w, c->playing);
        put8(&w, c->loaded);
        put32(&w, c->born);
        put16(&w, c->ev_first);
        put16(&w, c->ev_count);
        put16(&w, c->ev_mask);
        put8(&w, c->bstate);
        put_str(&w, c->text);
        put32(&w, c->exec_order);
        put_props(&w, &ol, &c->vars);
        put32(&w, (uint32_t)c->nkids);
        for (int k = 0; k < c->nkids; k++)
            put16(&w, c->kids[k]->idx);
    }

    /* objects: their kind and contents. Writing those can meet new objects,
     * which join the end of the list. */
    for (int i = 0; i < ol.n; i++) {
        Obj *o = ol.o[i];
        int k = obj_kind(o);
        put8(&objs, (uint8_t)k);
        switch (k) {
        case OK_PERM: put16(&objs, (uint16_t)perm_index(o)); break;
        case OK_NATIVE: put16(&objs, (uint16_t)o->u.nat.id); break;
        case OK_SO: put_str(&objs, o->u.so_name); break;
        case OK_SO_DATA: put_str(&objs, so_of_data(o)->u.so_name); break;
        case OK_ARRAY:
            put32(&objs, (uint32_t)o->u.arr.n);
            for (int j = 0; j < o->u.arr.n; j++)
                put_value(&objs, &ol, o->u.arr.v[j]);
            break;
        case OK_FUNC:
            put16(&objs, o->u.fn.fi);
            put16(&objs, o->u.fn.base_idx);
            put16(&objs, o->u.fn.base_gen);
            put32(&objs, obj_id(&ol, o->u.fn.scope));
            break;
        case OK_ACT: put32(&objs, obj_id(&ol, o->u.act.parent)); break;
        case OK_COLOR: put16(&objs, o->u.clip.idx); put16(&objs, o->u.clip.gen); break;
        case OK_BOXED: put_value(&objs, &ol, o->u.boxed); break;
        default: break;
        }
        if (k != OK_NATIVE && k != OK_SO && k != OK_SO_DATA) {
            put32(&objs, obj_id(&ol, o->proto));
            put_props(&objs, &ol, &o->props);
        }
    }
    put32(&w, (uint32_t)ol.n);
    put(&w, objs.b, objs.n);
    put32(&w, MAGIC);   /* end mark */

    plat_save_write(name, (const char *)w.b, w.n);
    plat_log("state saved: %s, %u clips, %d objects, %u KB", name, nclips, ol.n, (unsigned)(w.n >> 10));
    free(w.b);
    free(objs.b);
    free(ol.o);
    free(ol.ht);
    free(ol.hid);
    return true;
}

/* ------------------------------------------------------------------ reading */

typedef struct {
    const uint8_t *b;
    size_t n, p;
    bool bad;
} Rd;

static void get(Rd *r, void *out, size_t n)
{
    if (r->bad || r->p + n > r->n) {
        r->bad = true;
        memset(out, 0, n);
        return;
    }
    memcpy(out, r->b + r->p, n);
    r->p += n;
}

static uint8_t get8(Rd *r) { uint8_t v; get(r, &v, 1); return v; }
static uint16_t get16(Rd *r) { uint16_t v; get(r, &v, 2); return v; }
static uint32_t get32(Rd *r) { uint32_t v; get(r, &v, 4); return v; }
static float getf(Rd *r) { float v; get(r, &v, 4); return v; }
static double getd(Rd *r) { double v; get(r, &v, 8); return v; }

static Str *get_str(Rd *r)
{
    uint32_t n = get32(r);
    if (n == 0xffffffffu || r->bad)
        return NULL;
    if (r->p + n > r->n) {
        r->bad = true;
        return NULL;
    }
    Str *s = str_intern((const char *)r->b + r->p, n);
    r->p += n;
    return s;
}

/* values are read before the objects exist: an object reference keeps its id
 * in the pointer field until fix_value swaps in the object */
static Value get_value(Rd *r)
{
    Value v = v_undef();
    v.t = get8(r);
    switch (v.t) {
    case V_UNDEF: case V_NULL: break;
    case V_NUM: v.u.n = getd(r); break;
    case V_BOOL: v.u.b = get8(r) != 0; break;
    case V_STR: v.u.s = get_str(r); if (!v.u.s) v.u.s = str_c(""); break;
    case V_OBJ: v.u.o = (Obj *)(uintptr_t)get32(r); break;
    case V_CLIP: v.u.c.idx = get16(r); v.u.c.gen = get16(r); break;
    default: r->bad = true; break;
    }
    return v;
}

static void get_props(Rd *r, Props *ps)
{
    uint32_t n = get32(r);
    if (n > 1000000) {
        r->bad = true;
        return;
    }
    for (uint32_t i = 0; i < n && !r->bad; i++) {
        Str *name = get_str(r);
        Value v = get_value(r);
        if (name)
            props_set(ps, name, v);
    }
}

static Obj **g_objs;
static uint32_t g_nobj;

static Obj *fix_obj(uint32_t id, bool *bad)
{
    if (id == 0)
        return NULL;
    if (id > g_nobj) {
        *bad = true;
        return NULL;
    }
    return g_objs[id - 1];
}

static void fix_value(Value *v, bool *bad)
{
    if (v->t != V_OBJ)
        return;
    Obj *o = fix_obj((uint32_t)(uintptr_t)v->u.o, bad);
    if (!o) {
        *bad = true;
        *v = v_undef();
    } else {
        v->u.o = o;
    }
}

static void fix_props(Props *ps, bool *bad)
{
    for (int i = 0; i < ps->n; i++)
        fix_value(&ps->p[i].v, bad);
}

static void free_unlinked(Clip **pool)
{
    for (int i = 0; i < POOL_N; i++)
        if (pool[i]) {
            free(pool[i]->kids);
            props_clear(&pool[i]->vars);
            free(pool[i]);
        }
}

/* what a loaded object was read as, until the references are fixed */
typedef struct {
    uint8_t kind;
    uint32_t proto, scope;
    Props props;
} Pending;

const char *g_state_error = "";

bool state_load(const char *name, int32_t *extra0, int32_t *extra1)
{
    /* the buffer is the file's size: a fixed 16 MB one could not be had
     * in a big level on an Old 3DS (1400+ clips loaded), and every load
     * there failed before reading anything */
    size_t cap = plat_save_size(name), len = 0;
    if (!cap) {
        plat_log("state %s: no file", name);
        g_state_error = "No saved state found";
        return false;
    }
    char *buf = malloc(cap + 1);
    if (!buf) {
        plat_log("state %s: no memory for its %u KB", name, (unsigned)(cap >> 10));
        g_state_error = "Not enough memory to load the state";
        return false;
    }
    if (!plat_save_read(name, buf, cap + 1, &len) || len != cap) {
        plat_log("state %s: read %u of %u bytes", name, (unsigned)len, (unsigned)cap);
        g_state_error = "Could not read the state file";
        free(buf);
        return false;
    }
    Rd r = {(const uint8_t *)buf, len, 0, false};
    if (get32(&r) != MAGIC || get32(&r) != VERSION) {
        plat_log("state %s: not a state of this version", name);
        g_state_error = "This state is from an older version";
        free(buf);
        return false;
    }
    if (get32(&r) != build_sig() && !g_state_any_build) {
        plat_log("state %s: made by another build", name);
        g_state_error = "This state is from an older version";
        free(buf);
        return false;
    }
    g_gc_locked = true;
    int32_t e0 = (int32_t)get32(&r), e1 = (int32_t)get32(&r);
    uint16_t root_idx = get16(&r);
    int pool_hint = (int)get32(&r);
    uint32_t exec_counter = get32(&r), frame_counter = get32(&r), rng = get32(&r);
    bool mouse_shown = get8(&r) != 0;
    static uint16_t gens[POOL_N];
    get(&r, gens, sizeof gens);

    static Clip *pool[POOL_N];
    static uint16_t *kid_idx[POOL_N];
    static int kid_n[POOL_N];
    static uint16_t parent_idx[POOL_N];
    memset(pool, 0, sizeof pool);
    memset(kid_idx, 0, sizeof kid_idx);
    uint32_t nclips = get32(&r);
    if (nclips > POOL_N)
        r.bad = true;
    for (uint32_t i = 0; i < nclips && !r.bad; i++) {
        uint16_t idx = get16(&r);
        if (idx == 0 || idx >= POOL_N || pool[idx]) {
            r.bad = true;
            break;
        }
        Clip *c = calloc(1, sizeof(Clip));
        pool[idx] = c;
        c->idx = idx;
        c->alive = true;
        c->gen = get16(&r);
        c->type = get8(&r);
        c->ch = get16(&r);
        c->depth = (int32_t)get32(&r);
        c->clipdepth = get16(&r);
        c->ratio = get16(&r);
        c->place_frame = get16(&r);
        c->fx = get8(&r);
        c->cflags = get8(&r);
        c->name = get_str(&r);
        parent_idx[idx] = get16(&r);
        c->m.a = getf(&r); c->m.b = getf(&r); c->m.c = getf(&r);
        c->m.d = getf(&r); c->m.tx = getf(&r); c->m.ty = getf(&r);
        get(&r, &c->cx, sizeof c->cx);
        c->visible = get8(&r) != 0;
        c->script_moved = get8(&r) != 0;
        c->xscale = getd(&r); c->yscale = getd(&r); c->rotation = getd(&r);
        c->have_cached = get8(&r) != 0;
        if (c->have_cached)
            clip_skew_from_matrix(c); /* not saved: it follows from the matrix */
        c->frame = (int)get32(&r);
        c->nframes = (int)get32(&r);
        c->playing = get8(&r) != 0;
        c->loaded = get8(&r) != 0;
        c->born = get32(&r);
        c->ev_first = get16(&r);
        c->ev_count = get16(&r);
        c->ev_mask = get16(&r);
        c->bstate = get8(&r);
        c->text = get_str(&r);
        c->exec_order = get32(&r);
        get_props(&r, &c->vars);
        uint32_t nk = get32(&r);
        if (nk > POOL_N) {
            r.bad = true;
            break;
        }
        kid_n[idx] = (int)nk;
        kid_idx[idx] = malloc(sizeof(uint16_t) * (nk ? nk : 1));
        for (uint32_t k = 0; k < nk; k++)
            kid_idx[idx][k] = get16(&r);
        if (c->ch >= g_nchars || (c->type == DO_SPRITE && c->ch && g_chars[c->ch].kind != CH_SPRITE))
            r.bad = true;
        if (c->type == DO_SPRITE) {
            if (c->ch == 0 && idx != root_idx)
                c->spr = &g_empty_sprite;
            else
                c->spr = &g_sprites[c->ch ? g_chars[c->ch].idx : 0];
        }
    }

    /* objects */
    uint32_t nobj = get32(&r);
    if (nobj > MAX_OBJS || nobj < (uint32_t)g_nperm)
        r.bad = true;
    Obj **objs = calloc(nobj ? nobj : 1, sizeof *objs);
    Pending *pend = calloc(nobj ? nobj : 1, sizeof *pend);
    for (uint32_t i = 0; i < nobj && !r.bad; i++) {
        int k = get8(&r);
        pend[i].kind = (uint8_t)k;
        Obj *o = NULL;
        switch (k) {
        case OK_PERM: {
            uint16_t pi = get16(&r);
            if (pi >= g_nperm)
                r.bad = true;
            else
                o = g_perm[pi];
            break;
        }
        case OK_NATIVE: {
            uint16_t id = get16(&r);
            if (id >= B_COUNT)
                r.bad = true;
            else
                o = native_fn(id).u.o;
            break;
        }
        case OK_SO: {
            Str *n = get_str(&r);
            o = n ? so_get(n) : NULL;
            break;
        }
        case OK_SO_DATA: {
            Str *n = get_str(&r);
            Obj *so = n ? so_get(n) : NULL;
            Value *dv = so ? props_get(&so->props, str_c("data")) : NULL;
            o = dv && dv->t == V_OBJ ? dv->u.o : NULL;
            break;
        }
        case OK_ARRAY: {
            uint32_t n = get32(&r);
            if (n > MAX_OBJS) {
                r.bad = true;
                break;
            }
            o = arr_new((int)n);
            for (uint32_t j = 0; j < n && !r.bad; j++)
                o->u.arr.v[j] = get_value(&r);
            break;
        }
        case OK_FUNC:
            o = obj_new(OBJ_FUNC);
            o->u.fn.fi = get16(&r);
            o->u.fn.base_idx = get16(&r);
            o->u.fn.base_gen = get16(&r);
            pend[i].scope = get32(&r);
            if (o->u.fn.fi >= g_nfuncs)
                r.bad = true;
            break;
        case OK_ACT:
            o = obj_new(OBJ_ACT);
            pend[i].scope = get32(&r);
            break;
        case OK_COLOR:
            o = obj_new(OBJ_COLOR);
            o->u.clip.idx = get16(&r);
            o->u.clip.gen = get16(&r);
            if (o->u.clip.idx >= POOL_N)
                r.bad = true;
            break;
        case OK_BOXED:
            o = obj_new(OBJ_BOXED);
            o->u.boxed = get_value(&r);
            break;
        case OK_PLAIN:
            o = obj_new(OBJ_PLAIN);
            break;
        default:
            r.bad = true;
        }
        if (k != OK_NATIVE && k != OK_SO && k != OK_SO_DATA && !r.bad) {
            pend[i].proto = get32(&r);
            get_props(&r, &pend[i].props);
        }
        objs[i] = o;
        if (!o)
            r.bad = true;
    }
    if (get32(&r) != MAGIC)
        r.bad = true;
    g_objs = objs;
    g_nobj = nobj;

    /* link the tree, and resolve object references */
    for (int i = 0; i < POOL_N && !r.bad; i++) {
        Clip *c = pool[i];
        if (!c)
            continue;
        if (parent_idx[i]) {
            if (!pool[parent_idx[i]])
                r.bad = true;
            else
                c->parent = pool[parent_idx[i]];
        }
        c->nkids = c->capkids = kid_n[i];
        c->kids = malloc(sizeof(Clip *) * (kid_n[i] ? kid_n[i] : 1));
        for (int k = 0; k < kid_n[i]; k++) {
            uint16_t ki = kid_idx[i][k];
            if (ki >= POOL_N || !pool[ki])
                r.bad = true;
            c->kids[k] = ki < POOL_N ? pool[ki] : NULL;
        }
        fix_props(&c->vars, &r.bad);
    }
    for (uint32_t i = 0; i < nobj && !r.bad; i++) {
        Obj *o = objs[i];
        fix_props(&pend[i].props, &r.bad);
        if (pend[i].kind == OK_ARRAY)
            for (int j = 0; j < o->u.arr.n; j++)
                fix_value(&o->u.arr.v[j], &r.bad);
        else if (pend[i].kind == OK_BOXED)
            fix_value(&o->u.boxed, &r.bad);
    }
    if (root_idx >= POOL_N || !pool[root_idx])
        r.bad = true;

    for (int i = 0; i < POOL_N; i++)
        free(kid_idx[i]);
    free(buf);
    if (r.bad) {
        plat_log("state %s is damaged: not loaded", name);
        g_state_error = "This state is damaged: not loaded";
        free_unlinked(pool);
        for (uint32_t i = 0; i < nobj; i++)
            props_clear(&pend[i].props);
        free(pend);
        free(objs);   /* the objects made for it are garbage now */
        g_gc_locked = false;
        return false;
    }

    /* the file is good: swap it in */
    player_stop_sounds();
    player_state_reset();
    clip_reap();
    clip_free(P.root);
    for (int i = 0; i < POOL_N; i++)
        if (P.pool[i]) {   /* nothing should be left, but be safe */
            free(P.pool[i]->kids);
            props_clear(&P.pool[i]->vars);
            free(P.pool[i]);
            P.pool[i] = NULL;
        }
    for (uint32_t i = 0; i < nobj; i++) {
        Obj *o = objs[i];
        int k = pend[i].kind;
        if (k == OK_NATIVE || k == OK_SO || k == OK_SO_DATA)
            continue;
        bool bad = false;
        o->proto = fix_obj(pend[i].proto, &bad);
        if (k == OK_FUNC)
            o->u.fn.scope = fix_obj(pend[i].scope, &bad);
        else if (k == OK_ACT)
            o->u.act.parent = fix_obj(pend[i].scope, &bad);
        props_clear(&o->props);
        o->props = pend[i].props;
    }
    clip_name_index_reset();
    memcpy(P.pool, pool, sizeof pool);
    memcpy(P.gens, gens, sizeof gens);
    buttons_rebuild();
    clip_bounds_reset();
    /* the names the loaded clips hold, as their variables and instance names */
    for (int i = 0; i < POOL_N; i++)
        if (pool[i]) {
            str_onclip(pool[i]->name);
            for (int j = 0; j < pool[i]->vars.n; j++)
                str_onclip(pool[i]->vars.p[j].name);
        }
    P.root = pool[root_idx];
    g_exec_dirty = true;
    P.pool_hint = pool_hint;
    P.exec_counter = exec_counter;
    P.frame_counter = frame_counter;
    P.rng = rng;
    P.mouse_shown = mouse_shown;
    free(pend);
    free(objs);
    g_gc_locked = false;
    *extra0 = e0;
    *extra1 = e1;
    plat_log("state loaded: %s, %u clips, %u objects", name, nclips, nobj);
    return true;
}

/* value.c: AVM1 values for a SWF 8 movie — interned strings, conversions (SWF 7+
 * rules: undefined and null are NaN as numbers and "undefined"/"null" as
 * strings, a non-empty string is true), equality, and property tables. */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"

#define INTERN_BUCKETS 8192
static Str *buckets[INTERN_BUCKETS];
Str **g_str;
static size_t str_live;

static uint32_t hash_bytes(const char *s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++)
        h = (h ^ (uint8_t)s[i]) * 16777619u;
    return h;
}

static const char *const PROP_NAMES[] = {
    "_x", "_y", "_xscale", "_yscale", "_currentframe", "_totalframes", "_alpha",
    "_visible", "_width", "_height", "_rotation", "_target", "_framesloaded", "_name",
    "_droptarget", "_url", "_highquality", "_focusrect", "_soundbuftime", "_quality",
    "_xmouse", "_ymouse",
};
#define NPROPS ((int)(sizeof PROP_NAMES / sizeof PROP_NAMES[0]))

/* display properties are never case-sensitive */
static int8_t prop_of(const char *s, size_t n)
{
    if (n < 2 || s[0] != '_')
        return -1;
    for (int i = 0; i < NPROPS; i++) {
        const char *p = PROP_NAMES[i];
        size_t k = 0;
        while (k < n && p[k] && tolower((unsigned char)s[k]) == p[k])
            k++;
        if (k == n && !p[k])
            return (int8_t)i;
    }
    return -1;
}

Str *str_intern(const char *s, size_t n)
{
    uint32_t h = hash_bytes(s, n);
    Str **b = &buckets[h & (INTERN_BUCKETS - 1)];
    for (Str *e = *b; e; e = e->next)
        if (e->hash == h && e->len == n && memcmp(e->s, s, n) == 0)
            return e;
    Str *e = malloc(sizeof(Str) + n + 1);
    memcpy(e->s, s, n);
    e->s[n] = 0;
    e->len = (uint32_t)n;
    e->hash = h;
    e->perm = 0;
    e->mark = 0;
    e->bid = -1;
    e->pid = prop_of(s, n);
    e->onclip = 0;
    e->next = *b;
    *b = e;
    str_live++;
    return e;
}

Str *str_c(const char *s)
{
    Str *e = str_intern(s, strlen(s));
    e->perm = 1;
    return e;
}

Str *str_cat(Str *a, Str *b)
{
    size_t n = a->len + b->len;
    char tmp[512];
    char *buf = n < sizeof tmp ? tmp : malloc(n + 1);
    memcpy(buf, a->s, a->len);
    memcpy(buf + a->len, b->s, b->len);
    Str *r = str_intern(buf, n);
    if (buf != tmp)
        free(buf);
    return r;
}

/* strings not marked since the last collection (and not permanent) go */
void str_sweep(void)
{
    size_t live = 0;
    for (int i = 0; i < INTERN_BUCKETS; i++) {
        Str **pp = &buckets[i];
        while (*pp) {
            Str *e = *pp;
            if (!e->perm && !e->mark) {
                *pp = e->next;
                free(e);
                continue;
            }
            e->mark = 0;
            live++;
            pp = &e->next;
        }
    }
    str_live = live;
}

size_t str_count(void) { return str_live; }

Value v_obj(Obj *o)
{
    Value v;
    if (!o)
        return v_undef();
    v.t = V_OBJ;
    v.u.o = o;
    return v;
}

Value v_clip(Clip *c)
{
    Value v;
    if (!c)
        return v_undef();
    v.t = V_CLIP;
    v.u.c.idx = c->idx;
    v.u.c.gen = c->gen;
    return v;
}

Clip *to_clip(Value v)
{
    if (v.t != V_CLIP)
        return NULL;
    Clip *c = P.pool[v.u.c.idx];
    if (!c || !c->alive || c->gen != v.u.c.gen)
        return NULL;
    return c;
}

static double str_to_num(Str *s)
{
    const char *p = s->s;
    while (isspace((unsigned char)*p))
        p++;
    if (!*p)
        return NAN;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        char *e;
        long v = strtol(p + 2, &e, 16);
        return *e ? NAN : (double)v;
    }
    char *e;
    double d = strtod(p, &e);
    if (e == p)
        return NAN;
    while (isspace((unsigned char)*e))
        e++;
    if (*e)
        return NAN;
    return d;
}

double to_num_slow(Value v)
{
    switch (v.t) {
    case V_UNDEF:
    case V_NULL:
        return NAN;     /* SWF 7+ */
    case V_BOOL:
        return v.u.b ? 1 : 0;
    case V_NUM:
        return v.u.n;
    case V_STR:
        return str_to_num(v.u.s);
    case V_OBJ:
        if (v.u.o->kind == OBJ_BOXED)
            return to_num_slow(v.u.o->u.boxed);
        return NAN;
    default:
        return NAN;
    }
}

int32_t to_int32(Value v)
{
    double d = to_num(v);
    if (isnan(d) || isinf(d))
        return 0;
    d = trunc(d);
    d = fmod(d, 4294967296.0);
    if (d < 0)
        d += 4294967296.0;
    return (int32_t)(uint32_t)d;
}

Str *num_to_str(double n)
{
    char buf[40];
    if (isnan(n))
        return str_c("NaN");
    if (isinf(n))
        return str_c(n > 0 ? "Infinity" : "-Infinity");
    if (n == floor(n) && fabs(n) < 1e15) {
        if (fabs(n) < 1e9) {
            /* small integers are the common case: no printf */
            long k = (long)n;
            char *p = buf + sizeof buf - 1;
            *p = 0;
            bool neg = k < 0;
            unsigned long u = neg ? (unsigned long)-k : (unsigned long)k;
            do {
                *--p = (char)('0' + u % 10);
                u /= 10;
            } while (u);
            if (neg)
                *--p = '-';
            return str_intern(p, strlen(p));
        }
        snprintf(buf, sizeof buf, "%.0f", n);
    } else {
        snprintf(buf, sizeof buf, "%.15g", n);
        /* Flash writes exponents as e+21 / e-7 */
    }
    if (strcmp(buf, "-0") == 0)
        strcpy(buf, "0");
    return str_intern(buf, strlen(buf));
}

static Str *s_undefined, *s_null, *s_true, *s_false, *s_object, *s_function, *s_empty;

static void init_names(void)
{
    if (s_undefined)
        return;
    s_undefined = str_c("undefined");
    s_null = str_c("null");
    s_true = str_c("true");
    s_false = str_c("false");
    s_object = str_c("[object Object]");
    s_function = str_c("[type Function]");
    s_empty = str_c("");
}

static Str *arr_join(Obj *a, Str *sep)
{
    size_t cap = 256, n = 0;
    char *buf = malloc(cap);
    for (int i = 0; i < a->u.arr.n; i++) {
        Value e = a->u.arr.v[i];
        Str *s = (e.t == V_UNDEF || e.t == V_NULL) ? s_empty : to_str(e);
        size_t need = n + s->len + sep->len + 1;
        if (need > cap) {
            while (need > cap)
                cap *= 2;
            buf = realloc(buf, cap);
        }
        if (i) {
            memcpy(buf + n, sep->s, sep->len);
            n += sep->len;
        }
        memcpy(buf + n, s->s, s->len);
        n += s->len;
    }
    Str *r = str_intern(buf, n);
    free(buf);
    return r;
}

Str *array_join(Obj *a, Str *sep)
{
    init_names();
    return arr_join(a, sep);
}

Str *to_str(Value v)
{
    init_names();
    switch (v.t) {
    case V_UNDEF:
        return s_undefined;
    case V_NULL:
        return s_null;
    case V_BOOL:
        return v.u.b ? s_true : s_false;
    case V_NUM:
        return num_to_str(v.u.n);
    case V_STR:
        return v.u.s;
    case V_CLIP: {
        Clip *c = to_clip(v);
        return c ? clip_dot_path(c) : s_empty;
    }
    case V_OBJ: {
        Obj *o = v.u.o;
        if (o->kind == OBJ_ARRAY)
            return arr_join(o, str_c(","));
        if (o->kind == OBJ_BOXED)
            return to_str(o->u.boxed);
        if (o->kind == OBJ_FUNC || o->kind == OBJ_NATIVE)
            return s_function;
        return s_object;
    }
    default:
        return s_empty;
    }
}

bool to_bool(Value v)
{
    switch (v.t) {
    case V_UNDEF:
    case V_NULL:
        return false;
    case V_BOOL:
        return v.u.b;
    case V_NUM:
        return v.u.n != 0 && !isnan(v.u.n);
    case V_STR:
        return v.u.s->len > 0;      /* SWF 7+ */
    case V_CLIP:
        return to_clip(v) != NULL;
    default:
        return true;
    }
}

/* ToPrimitive for == and <: objects become their string (or boxed value) */
static Value primitive(Value v)
{
    if (v.t == V_OBJ) {
        if (v.u.o->kind == OBJ_BOXED)
            return v.u.o->u.boxed;
        return v_str(to_str(v));
    }
    if (v.t == V_CLIP)
        return v_str(to_str(v));
    return v;
}

bool strict_eq(Value a, Value b)
{
    if (a.t != b.t)
        return false;
    switch (a.t) {
    case V_UNDEF:
    case V_NULL:
        return true;
    case V_BOOL:
        return a.u.b == b.u.b;
    case V_NUM:
        return a.u.n == b.u.n;
    case V_STR:
        return a.u.s == b.u.s;   /* interned */
    case V_OBJ:
        return a.u.o == b.u.o;
    case V_CLIP:
        return to_clip(a) == to_clip(b);
    default:
        return false;
    }
}

bool abstract_eq(Value a, Value b)
{
    if (a.t == b.t)
        return strict_eq(a, b);
    bool an = a.t == V_UNDEF || a.t == V_NULL, bn = b.t == V_UNDEF || b.t == V_NULL;
    if (an || bn)
        return an && bn;
    if ((a.t == V_OBJ || a.t == V_CLIP) && (b.t == V_OBJ || b.t == V_CLIP))
        return false;
    if (a.t == V_OBJ || a.t == V_CLIP)
        return abstract_eq(primitive(a), b);
    if (b.t == V_OBJ || b.t == V_CLIP)
        return abstract_eq(a, primitive(b));
    if (a.t == V_STR && b.t == V_STR)
        return a.u.s == b.u.s;
    return to_num(a) == to_num(b);
}

Value abstract_less(Value a, Value b)
{
    a = primitive(a);
    b = primitive(b);
    if (a.t == V_STR && b.t == V_STR)
        return v_bool(strcmp(a.u.s->s, b.u.s->s) < 0);
    double x = to_num(a), y = to_num(b);
    if (isnan(x) || isnan(y))
        return v_undef();
    return v_bool(x < y);
}

/* ------------------------------------------------------------------ properties */

#define HT_MIN 12

static void ht_rebuild(Props *ps)
{
    int cap = 32;
    while (cap < ps->n * 2)
        cap *= 2;
    free(ps->ht);
    ps->ht = malloc(sizeof(int32_t) * cap);
    ps->htcap = cap;
    for (int i = 0; i < cap; i++)
        ps->ht[i] = -1;
    for (int i = 0; i < ps->n; i++) {
        uint32_t h = ps->p[i].name->hash & (cap - 1);
        while (ps->ht[h] >= 0)
            h = (h + 1) & (cap - 1);
        ps->ht[h] = i;
    }
}

Value *props_get(Props *ps, Str *name)
{
    if (ps->ht) {
        int cap = ps->htcap;
        uint32_t h = name->hash & (cap - 1);
        for (;;) {
            int32_t i = ps->ht[h];
            if (i < 0)
                return NULL;
            if (ps->p[i].name == name)
                return &ps->p[i].v;
            h = (h + 1) & (cap - 1);
        }
    }
    for (int i = 0; i < ps->n; i++)
        if (ps->p[i].name == name)
            return &ps->p[i].v;
    return NULL;
}

void props_set(Props *ps, Str *name, Value v)
{
    Value *e = props_get(ps, name);
    if (e) {
        *e = v;
        return;
    }
    if (ps->n == ps->cap) {
        ps->cap = ps->cap ? ps->cap * 2 : 4;
        ps->p = realloc(ps->p, sizeof(Prop) * ps->cap);
    }
    ps->p[ps->n].name = name;
    ps->p[ps->n].v = v;
    ps->n++;
    if (ps->ht) {
        if (ps->n * 2 > ps->htcap)
            ht_rebuild(ps);
        else {
            uint32_t h = name->hash & (ps->htcap - 1);
            while (ps->ht[h] >= 0)
                h = (h + 1) & (ps->htcap - 1);
            ps->ht[h] = ps->n - 1;
        }
    } else if (ps->n > HT_MIN) {
        ht_rebuild(ps);
    }
}

bool props_del(Props *ps, Str *name)
{
    for (int i = 0; i < ps->n; i++)
        if (ps->p[i].name == name) {
            memmove(&ps->p[i], &ps->p[i + 1], sizeof(Prop) * (ps->n - i - 1));
            ps->n--;
            if (ps->ht)
                ht_rebuild(ps);
            return true;
        }
    return false;
}

void props_clear(Props *ps)
{
    free(ps->p);
    free(ps->ht);
    ps->p = NULL;
    ps->ht = NULL;
    ps->n = ps->cap = ps->htcap = 0;
}

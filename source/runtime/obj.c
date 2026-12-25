/* obj.c: AVM1 objects and arrays, and their collector.
 *
 * Every object is on one list. Collection is mark and sweep, and runs only
 * between ticks (player_tick calls gc_maybe first), when no script is running:
 * the roots are then the display tree's variables, the globals, the action
 * queue and the shared objects; nothing lives on the C stack. Strings made at
 * run time are collected in the same pass. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"

void str_sweep(void);
size_t str_count(void);

static Obj *gc_head;
static size_t gc_count, gc_since;
bool g_gc_locked;

Obj *obj_new(int kind)
{
    Obj *o = calloc(1, sizeof(Obj));
    o->kind = (uint8_t)kind;
    o->gc_next = gc_head;
    gc_head = o;
    gc_count++;
    gc_since++;
    return o;
}

Obj *arr_new(int n)
{
    Obj *a = obj_new(OBJ_ARRAY);
    if (n > 0) {
        a->u.arr.cap = n;
        a->u.arr.v = calloc(n, sizeof(Value));
        a->u.arr.n = n;
    }
    return a;
}

void arr_push(Obj *a, Value v)
{
    if (a->u.arr.n == a->u.arr.cap) {
        a->u.arr.cap = a->u.arr.cap ? a->u.arr.cap * 2 : 4;
        a->u.arr.v = realloc(a->u.arr.v, sizeof(Value) * a->u.arr.cap);
    }
    a->u.arr.v[a->u.arr.n++] = v;
}

void arr_set_length(Obj *a, int n)
{
    if (n < 0)
        n = 0;
    if (n > a->u.arr.cap) {
        a->u.arr.v = realloc(a->u.arr.v, sizeof(Value) * n);
        a->u.arr.cap = n;
    }
    for (int i = a->u.arr.n; i < n; i++)
        a->u.arr.v[i] = v_undef();
    a->u.arr.n = n;
}

/* "12" -> 12; anything else -> -1 */
int array_index(Str *name)
{
    if (name->len == 0 || name->len > 9)
        return -1;
    int v = 0;
    for (uint32_t i = 0; i < name->len; i++) {
        char c = name->s[i];
        if (c < '0' || c > '9')
            return -1;
        v = v * 10 + (c - '0');
    }
    if (name->len > 1 && name->s[0] == '0')
        return -1;
    return v;
}

static Str *s_length, *s_prototype, *s_proto;

static void names(void)
{
    if (!s_length) {
        s_length = str_c("length");
        s_prototype = str_c("prototype");
        s_proto = str_c("__proto__");
    }
}

Value obj_get(Obj *o, Str *name)
{
    names();
    if (o->kind == OBJ_ARRAY) {
        int i = array_index(name);
        if (i >= 0)
            return i < o->u.arr.n ? o->u.arr.v[i] : v_undef();
        if (name == s_length)
            return v_num(o->u.arr.n);
    }
    if (name == s_proto)
        return v_obj(o->proto);
    for (Obj *p = o; p; p = p->proto) {
        Value *v = props_get(&p->props, name);
        if (v)
            return *v;
        if (p->proto == p)
            break;
    }
    bool found = false;
    Value b = builtin_get(v_obj(o), name, &found);
    return found ? b : v_undef();
}

void obj_set(Obj *o, Str *name, Value v)
{
    names();
    if (o->kind == OBJ_ARRAY) {
        int i = array_index(name);
        if (i >= 0) {
            if (i >= o->u.arr.n)
                arr_set_length(o, i + 1);
            o->u.arr.v[i] = v;
            return;
        }
        if (name == s_length) {
            double d = to_num(v);
            if (!isnan(d))
                arr_set_length(o, (int)d);
            return;
        }
    }
    if (name == s_proto) {
        o->proto = v.t == V_OBJ ? v.u.o : NULL;
        return;
    }
    props_set(&o->props, name, v);
}

/* ------------------------------------------------------------------ collection */

static Obj **mstack;
static int msp, mcap;

static void mark_str(Str *s)
{
    if (s)
        s->mark = 1;
}

static void mark_obj(Obj *o)
{
    if (!o || o->mark)
        return;
    o->mark = 1;
    if (msp == mcap) {
        mcap = mcap ? mcap * 2 : 1024;
        mstack = realloc(mstack, sizeof(Obj *) * mcap);
    }
    mstack[msp++] = o;
}

static void mark_value(Value v)
{
    if (v.t == V_OBJ)
        mark_obj(v.u.o);
    else if (v.t == V_STR)
        mark_str(v.u.s);
}

static void mark_props(const Props *ps)
{
    for (int i = 0; i < ps->n; i++) {
        mark_str(ps->p[i].name);
        mark_value(ps->p[i].v);
    }
}

static void trace_obj(Obj *o)
{
    mark_props(&o->props);
    mark_obj(o->proto);
    switch (o->kind) {
    case OBJ_ARRAY:
        for (int i = 0; i < o->u.arr.n; i++)
            mark_value(o->u.arr.v[i]);
        break;
    case OBJ_FUNC:
        mark_obj(o->u.fn.scope);
        break;
    case OBJ_ACT:
        mark_obj(o->u.act.parent);
        break;
    case OBJ_SO:
        mark_str(o->u.so_name);
        break;
    case OBJ_BOXED:
        mark_value(o->u.boxed);
        break;
    default:
        break;
    }
}

static void free_obj(Obj *o)
{
    props_clear(&o->props);
    if (o->kind == OBJ_ARRAY)
        free(o->u.arr.v);
    free(o);
}

void gc_collect(void)
{
    if (g_gc_locked)
        return;
    msp = 0;
    /* roots */
    for (Obj *o = gc_head; o; o = o->gc_next)
        if (o->perm)
            mark_obj(o);
    for (int i = 0; i < POOL_N; i++) {
        Clip *c = P.pool[i];
        if (!c)
            continue;
        mark_props(&c->vars);
        mark_str(c->name);
        mark_str(c->text);
    }
    for (int i = 0; i < P.nshared; i++)
        mark_obj(P.shared[i]);
    player_gc_roots(mark_value);
    while (msp > 0)
        trace_obj(mstack[--msp]);
    /* sweep */
    size_t live = 0;
    Obj **pp = &gc_head;
    while (*pp) {
        Obj *o = *pp;
        if (!o->mark) {
            *pp = o->gc_next;
            free_obj(o);
            continue;
        }
        o->mark = 0;
        live++;
        pp = &o->gc_next;
    }
    gc_count = live;
    gc_since = 0;
    str_sweep();
}

void gc_maybe(void)
{
    /* objects made since the last collection; a tick makes a few hundred */
    if (gc_since > 20000 || (gc_since > 2000 && gc_since > gc_count))
        gc_collect();
}

size_t gc_live(void) { return gc_count; }

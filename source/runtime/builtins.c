/* builtins.c: the ActionScript classes and functions the movie uses — MovieClip
 * methods, Math, Key, Mouse, Stage, SharedObject, Array, String, Color, Object,
 * the global functions, and a stand-in for the Newgrounds API (no network on
 * the 3DS: medal unlocks go to the port, the rest does nothing). */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"
#include "builtins.h"

int array_index(Str *name);
Str *array_join(Obj *a, Str *sep);
void arr_set_length(Obj *a, int n);
int vm_frame_of(Clip *c, Value f);

static Obj *natives[B_COUNT];
static Obj *obj_proto;

/* the objects builtins_init makes, in order: a savestate names them by place */
Obj *g_perm[64];
int g_nperm;

static Obj *perm_obj(int kind)
{
    Obj *o = obj_new(kind);
    o->perm = 1;
    if (g_nperm < 64)
        g_perm[g_nperm++] = o;
    return o;
}

Value native_fn(int id)
{
    if (id < 0 || id >= B_COUNT)
        return v_undef();
    if (!natives[id]) {
        natives[id] = obj_new(OBJ_NATIVE);
        natives[id]->perm = 1;
        natives[id]->u.nat.id = (int16_t)id;
    }
    return v_obj(natives[id]);
}

static void set(Obj *o, const char *name, Value v) { props_set(&o->props, str_c(name), v); }

void builtins_init(void)
{
    static const char *const names[] = {
#define X(n) #n,
        BUILTIN_NAMES(X)
#undef X
    };
    for (int i = 0; i < B_COUNT; i++)
        str_c(names[i])->bid = (int16_t)i;

    obj_proto = perm_obj(OBJ_PLAIN);
    P.global = perm_obj(OBJ_GLOBAL);
    P.global_key = perm_obj(OBJ_KEY);
    P.global_mouse = perm_obj(OBJ_MOUSE);
    P.global_so = perm_obj(OBJ_SO_CLASS);
    P.global_math = perm_obj(OBJ_MATH);
    P.global_stage = perm_obj(OBJ_STAGE);
    P.global_ng = perm_obj(OBJ_NGAPI);
    Obj *g = P.global;
    set(g, "Key", v_obj(P.global_key));
    set(g, "Mouse", v_obj(P.global_mouse));
    set(g, "SharedObject", v_obj(P.global_so));
    set(g, "Math", v_obj(P.global_math));
    set(g, "Stage", v_obj(P.global_stage));
    Obj *sys = perm_obj(OBJ_PLAIN);
    Obj *sec = perm_obj(OBJ_SYSTEM);
    Obj *caps = perm_obj(OBJ_PLAIN);
    set(caps, "version", v_str(str_c("3DS 8,0,0,0")));
    set(caps, "os", v_str(str_c("Nintendo 3DS")));
    set(sys, "security", v_obj(sec));
    set(sys, "capabilities", v_obj(caps));
    set(g, "System", v_obj(sys));
    /* com.newgrounds.*: every class is the stand-in */
    Obj *com = perm_obj(OBJ_PLAIN);
    Obj *ng = perm_obj(OBJ_PLAIN);
    set(com, "newgrounds", v_obj(ng));
    set(ng, "API", v_obj(P.global_ng));
    set(g, "com", v_obj(com));
    static const int funcs[] = {
        B_getTimer, B_isNaN, B_isFinite, B_parseInt, B_parseFloat, B_Number, B_String, B_Boolean,
        B_int, B_trace, B_escape, B_unescape, B_setInterval, B_clearInterval, B_updateAfterEvent,
        B_ASSetPropFlags, B_getVersion, B_fscommand, B_chr, B_ord, B_targetPath, B_Array, B_Object,
        B_Color, B_MovieClip, B_Function, B_Sound, B_ContextMenu, B_ContextMenuItem, B_Date,
        B_TextField, B_Button, B_LocalConnection, B_XML, B_LoadVars, B_stopAllSounds, B_getURL,
        B_random,
    };
    for (unsigned i = 0; i < sizeof funcs / sizeof funcs[0]; i++)
        set(g, names[funcs[i]], native_fn(funcs[i]));
}

/* ------------------------------------------------------------------ helpers */

static double arg_num(int n, const Value *a, int i) { return i < n ? to_num(a[i]) : NAN; }
static Value arg(int n, const Value *a, int i) { return i < n ? a[i] : v_undef(); }

static bool is_clip_method(int id) { return id >= B_gotoAndStop && id <= B_clear; }
static bool is_math(int id) { return id >= B_abs && id <= B_max; }

static Str *substr_of(Str *s, int start, int len)
{
    if (start < 0)
        start = 0;
    if (start > (int)s->len)
        start = (int)s->len;
    if (len < 0 || start + len > (int)s->len)
        len = (int)s->len - start;
    return str_intern(s->s + start, len);
}

/* ------------------------------------------------------------------ get */

Value builtin_get(Value o, Str *name, bool *found)
{
    *found = false;
    int id = name->bid;
    if (o.t == V_CLIP) {
        if (is_clip_method(id)) {
            *found = true;
            return native_fn(id);
        }
        return v_undef();
    }
    if (o.t == V_STR) {
        if (id >= B_substr && id <= B_toLowerCase) {
            *found = true;
            return native_fn(id);
        }
        return v_undef();
    }
    if (o.t != V_OBJ)
        return v_undef();
    Obj *ob = o.u.o;
    const char *s = name->s;
    switch (ob->kind) {
    case OBJ_MATH:
        if (is_math(id)) {
            *found = true;
            return native_fn(id);
        }
        *found = true;
        if (!strcmp(s, "PI")) return v_num(M_PI);
        if (!strcmp(s, "E")) return v_num(M_E);
        if (!strcmp(s, "LN2")) return v_num(M_LN2);
        if (!strcmp(s, "LN10")) return v_num(M_LN10);
        if (!strcmp(s, "LOG2E")) return v_num(M_LOG2E);
        if (!strcmp(s, "LOG10E")) return v_num(M_LOG10E);
        if (!strcmp(s, "SQRT1_2")) return v_num(M_SQRT1_2);
        if (!strcmp(s, "SQRT2")) return v_num(M_SQRT2);
        *found = false;
        return v_undef();
    case OBJ_KEY: {
        static const struct { const char *n; int k; } keys[] = {
            {"BACKSPACE", 8}, {"TAB", 9}, {"ENTER", 13}, {"SHIFT", 16}, {"CONTROL", 17},
            {"CAPSLOCK", 20}, {"ESCAPE", 27}, {"SPACE", 32}, {"PGUP", 33}, {"PGDN", 34},
            {"END", 35}, {"HOME", 36}, {"LEFT", 37}, {"UP", 38}, {"RIGHT", 39}, {"DOWN", 40},
            {"INSERT", 45}, {"DELETEKEY", 46},
        };
        for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
            if (!strcmp(s, keys[i].n)) {
                *found = true;
                return v_num(keys[i].k);
            }
        if (id == B_isDown || id == B_getCode || id == B_getAscii || id == B_isToggled ||
            id == B_addListener || id == B_removeListener) {
            *found = true;
            return native_fn(id);
        }
        return v_undef();
    }
    case OBJ_STAGE:
        *found = true;
        if (!strcmp(s, "width")) return v_num(g_stage_w);
        if (!strcmp(s, "height")) return v_num(g_stage_h);
        if (!strcmp(s, "scaleMode")) return v_str(str_c("showAll"));
        if (!strcmp(s, "align")) return v_str(str_c(""));
        if (!strcmp(s, "showMenu")) return v_bool(false);
        *found = false;
        return v_undef();
    case OBJ_SO:
        return v_undef();
    case OBJ_NGAPI:
        /* not connected: every property is undefined */
        return v_undef();
    case OBJ_BOXED:
        if (ob->u.boxed.t == V_STR) {
            if (!strcmp(s, "length")) {
                *found = true;
                return v_num(ob->u.boxed.u.s->len);
            }
            if (id >= B_substr && id <= B_toLowerCase) {
                *found = true;
                return native_fn(id);
            }
        }
        return v_undef();
    case OBJ_ARRAY:
        if (id >= B_push && id <= B_sortOn) {
            *found = true;
            return native_fn(id);
        }
        break;
    default:
        break;
    }
    if (id == B_toString || id == B_valueOf || id == B_hasOwnProperty || id == B_addProperty) {
        *found = true;
        return native_fn(id);
    }
    return v_undef();
}

/* ------------------------------------------------------------------ construct */

static Obj *color_new(Value target)
{
    Obj *o = obj_new(OBJ_COLOR);
    Clip *c = to_clip(target);
    if (c) {
        o->u.clip.idx = c->idx;
        o->u.clip.gen = c->gen;
    }
    return o;
}

Value builtin_construct(Str *cls, int n, const Value *a, bool *handled)
{
    *handled = true;
    switch (cls->bid) {
    case B_Array: {
        if (n == 1 && a[0].t == V_NUM) {
            Obj *r = arr_new((int)a[0].u.n);
            return v_obj(r);
        }
        Obj *r = arr_new(n);
        for (int i = 0; i < n; i++)
            r->u.arr.v[i] = a[i];
        return v_obj(r);
    }
    case B_Object: {
        Obj *o = obj_new(OBJ_PLAIN);
        o->proto = obj_proto;
        return v_obj(o);
    }
    case B_Color:
        return v_obj(color_new(arg(n, a, 0)));
    case B_String: {
        Obj *o = obj_new(OBJ_BOXED);
        o->u.boxed = v_str(n ? to_str(a[0]) : str_c(""));
        return v_obj(o);
    }
    case B_Number: {
        Obj *o = obj_new(OBJ_BOXED);
        o->u.boxed = v_num(n ? to_num(a[0]) : 0);
        return v_obj(o);
    }
    case B_Boolean: {
        Obj *o = obj_new(OBJ_BOXED);
        o->u.boxed = v_bool(n ? to_bool(a[0]) : false);
        return v_obj(o);
    }
    case B_ContextMenu: {
        Obj *o = obj_new(OBJ_PLAIN);
        props_set(&o->props, str_c("customItems"), v_obj(arr_new(0)));
        return v_obj(o);
    }
    case B_ContextMenuItem:
    case B_Sound:
    case B_Date:
    case B_LocalConnection:
    case B_XML:
    case B_LoadVars:
        return v_obj(obj_new(OBJ_PLAIN));
    default:
        *handled = false;
        return v_undef();
    }
}

bool builtin_instanceof(Value v, Value ctor)
{
    if (ctor.t != V_OBJ)
        return false;
    Obj *f = ctor.u.o;
    if (f->kind == OBJ_NATIVE) {
        switch (f->u.nat.id) {
        case B_MovieClip: return to_clip(v) != NULL;
        case B_Array: return v.t == V_OBJ && v.u.o->kind == OBJ_ARRAY;
        case B_Object: return v.t == V_OBJ || to_clip(v) != NULL;
        case B_Color: return v.t == V_OBJ && v.u.o->kind == OBJ_COLOR;
        case B_String: return v.t == V_OBJ && v.u.o->kind == OBJ_BOXED && v.u.o->u.boxed.t == V_STR;
        case B_Number: return v.t == V_OBJ && v.u.o->kind == OBJ_BOXED && v.u.o->u.boxed.t == V_NUM;
        case B_Function: return v.t == V_OBJ && (v.u.o->kind == OBJ_FUNC || v.u.o->kind == OBJ_NATIVE);
        default: return false;
        }
    }
    if (v.t != V_OBJ)
        return false;
    Value pv = obj_get(f, str_c("prototype"));
    if (pv.t != V_OBJ)
        return false;
    for (Obj *p = v.u.o->proto; p; p = p->proto) {
        if (p == pv.u.o)
            return true;
        if (p->proto == p)
            break;
    }
    return false;
}

/* ------------------------------------------------------------------ SharedObject */

static void so_load(Obj *so)
{
    Obj *data = obj_new(OBJ_PLAIN);
    props_set(&so->props, str_c("data"), v_obj(data));
    char *buf = malloc(65536);
    size_t len;
    char fname[96];
    snprintf(fname, sizeof fname, "%s.sol", so->u.so_name->s);
    if (!plat_save_read(fname, buf, 65535, &len)) {
        free(buf);
        return;
    }
    buf[len] = 0;
    plat_log("so_load %s: %u bytes", fname, (unsigned)len);
    /* one property per line: name \t type \t value  (type: n number, s string, b bool, u undefined) */
    char *line = buf;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        if (nl)
            *nl = 0;
        char *t1 = strchr(line, '\t');
        char *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
        if (t1 && t2) {
            *t1 = 0;
            *t2 = 0;
            Str *name = str_c(line);
            char type = t1[1];
            const char *val = t2 + 1;
            Value v = v_undef();
            if (type == 'n')
                v = v_num(strtod(val, NULL));
            else if (type == 's') {
                /* \n and \\ escaped */
                char tmp[1024];
                size_t o = 0;
                for (const char *p = val; *p && o < sizeof tmp - 1; p++) {
                    if (*p == '\\' && p[1] == 'n') { tmp[o++] = '\n'; p++; }
                    else if (*p == '\\' && p[1] == '\\') { tmp[o++] = '\\'; p++; }
                    else tmp[o++] = *p;
                }
                v = v_str(str_intern(tmp, o));
            } else if (type == 'b')
                v = v_bool(val[0] == '1');
            else if (type == 'l')
                v = v_null();
            props_set(&data->props, name, v);
        }
        line = nl ? nl + 1 : NULL;
    }
    free(buf);
}

void so_flush(Obj *so)
{
    Value *dv = props_get(&so->props, str_c("data"));
    if (!dv || dv->t != V_OBJ)
        return;
    Obj *data = dv->u.o;
    size_t cap = 16384, len = 0;
    char *buf = malloc(cap);
    for (int i = 0; i < data->props.n; i++) {
        Prop *p = &data->props.p[i];
        char line[1200];
        int n;
        switch (p->v.t) {
        case V_NUM: n = snprintf(line, sizeof line, "%s\tn\t%.17g\n", p->name->s, p->v.u.n); break;
        case V_STR: {
            char esc[1024];
            size_t o = 0;
            for (uint32_t k = 0; k < p->v.u.s->len && o < sizeof esc - 3; k++) {
                char c = p->v.u.s->s[k];
                if (c == '\n') { esc[o++] = '\\'; esc[o++] = 'n'; }
                else if (c == '\\') { esc[o++] = '\\'; esc[o++] = '\\'; }
                else if (c != '\t' && c != '\r') esc[o++] = c;
            }
            esc[o] = 0;
            n = snprintf(line, sizeof line, "%s\ts\t%s\n", p->name->s, esc);
            break;
        }
        case V_BOOL: n = snprintf(line, sizeof line, "%s\tb\t%d\n", p->name->s, p->v.u.b); break;
        case V_NULL: n = snprintf(line, sizeof line, "%s\tl\t\n", p->name->s); break;
        default: n = snprintf(line, sizeof line, "%s\tu\t\n", p->name->s); break;
        }
        if (n > 0) {
            if (len + (size_t)n >= cap) {
                cap *= 2;
                buf = realloc(buf, cap);
            }
            memcpy(buf + len, line, n);
            len += n;
        }
    }
    char fname[96];
    snprintf(fname, sizeof fname, "%s.sol", so->u.so_name->s);
    plat_save_write(fname, buf, len);
    free(buf);
}

Obj *so_get(Str *name)
{
    name = str_c(name->s);
    for (int i = 0; i < P.nshared; i++)
        if (P.shared[i]->u.so_name == name)
            return P.shared[i];
    if (P.nshared >= 8)
        return P.shared[0];
    Obj *so = obj_new(OBJ_SO);
    so->perm = 1;
    so->u.so_name = name;
    so_load(so);
    P.shared[P.nshared++] = so;
    return so;
}

/* ------------------------------------------------------------------ Color */

static Clip *color_target(Obj *o)
{
    Clip *c = P.pool[o->u.clip.idx];
    if (!c || !c->alive || c->gen != o->u.clip.gen)
        return NULL;
    return c;
}

static Value color_call(Obj *o, int id, int n, const Value *a)
{
    Clip *c = color_target(o);
    switch (id) {
    case B_setTransform: {
        if (!c || n < 1 || a[0].t != V_OBJ)
            return v_undef();
        Obj *t = a[0].u.o;
        static const char *const keys[8] = {"ra", "ga", "ba", "aa", "rb", "gb", "bb", "ab"};
        for (int i = 0; i < 8; i++) {
            Value *v = props_get(&t->props, str_c(keys[i]));
            if (!v)
                continue;
            double d = to_num(*v);
            if (isnan(d))
                continue;
            if (i < 4)
                c->cx.mul[i] = (int16_t)(d * 256.0 / 100.0);
            else
                c->cx.add[i - 4] = (int16_t)d;
        }
        return v_undef();
    }
    case B_getTransform: {
        Obj *t = obj_new(OBJ_PLAIN);
        if (c) {
            static const char *const keys[8] = {"ra", "ga", "ba", "aa", "rb", "gb", "bb", "ab"};
            for (int i = 0; i < 8; i++)
                props_set(&t->props, str_c(keys[i]),
                          v_num(i < 4 ? c->cx.mul[i] * 100.0 / 256.0 : c->cx.add[i - 4]));
        }
        return v_obj(t);
    }
    case B_setRGB: {
        if (!c)
            return v_undef();
        uint32_t rgb = (uint32_t)to_int32(arg(n, a, 0));
        c->cx.mul[0] = c->cx.mul[1] = c->cx.mul[2] = 0;
        c->cx.add[0] = (int16_t)((rgb >> 16) & 255);
        c->cx.add[1] = (int16_t)((rgb >> 8) & 255);
        c->cx.add[2] = (int16_t)(rgb & 255);
        return v_undef();
    }
    case B_getRGB:
        if (!c)
            return v_num(0);
        return v_num(((c->cx.add[0] & 255) << 16) | ((c->cx.add[1] & 255) << 8) | (c->cx.add[2] & 255));
    default:
        return v_undef();
    }
}

/* ------------------------------------------------------------------ Array */

static int cmp_default(const void *x, const void *y)
{
    return strcmp(to_str(*(const Value *)x)->s, to_str(*(const Value *)y)->s);
}

static int cmp_numeric(const void *x, const void *y)
{
    double a = to_num(*(const Value *)x), b = to_num(*(const Value *)y);
    return a < b ? -1 : a > b ? 1 : 0;
}

static Value array_call(Obj *o, int id, int n, const Value *a, bool *handled)
{
    *handled = true;
    int len = o->u.arr.n;
    switch (id) {
    case B_push:
        for (int i = 0; i < n; i++)
            arr_push(o, a[i]);
        return v_num(o->u.arr.n);
    case B_pop: {
        if (!len)
            return v_undef();
        Value v = o->u.arr.v[len - 1];
        o->u.arr.n--;
        return v;
    }
    case B_shift: {
        if (!len)
            return v_undef();
        Value v = o->u.arr.v[0];
        memmove(o->u.arr.v, o->u.arr.v + 1, sizeof(Value) * (len - 1));
        o->u.arr.n--;
        return v;
    }
    case B_unshift: {
        arr_set_length(o, len + n);
        memmove(o->u.arr.v + n, o->u.arr.v, sizeof(Value) * len);
        for (int i = 0; i < n; i++)
            o->u.arr.v[i] = a[i];
        return v_num(o->u.arr.n);
    }
    case B_splice: {
        int start = (int)arg_num(n, a, 0);
        if (start < 0)
            start += len;
        if (start < 0)
            start = 0;
        if (start > len)
            start = len;
        int del = n >= 2 ? (int)to_num(a[1]) : len - start;
        if (del < 0)
            del = 0;
        if (start + del > len)
            del = len - start;
        Obj *removed = arr_new(del);
        for (int i = 0; i < del; i++)
            removed->u.arr.v[i] = o->u.arr.v[start + i];
        int ins = n > 2 ? n - 2 : 0;
        int nl = len - del + ins;
        Value *nv = malloc(sizeof(Value) * (nl ? nl : 1));
        memcpy(nv, o->u.arr.v, sizeof(Value) * start);
        for (int i = 0; i < ins; i++)
            nv[start + i] = a[2 + i];
        memcpy(nv + start + ins, o->u.arr.v + start + del, sizeof(Value) * (len - start - del));
        free(o->u.arr.v);
        o->u.arr.v = nv;
        o->u.arr.n = o->u.arr.cap = nl;
        return v_obj(removed);
    }
    case B_slice: {
        int s = n >= 1 ? (int)to_num(a[0]) : 0;
        int e = n >= 2 ? (int)to_num(a[1]) : len;
        if (s < 0) s += len;
        if (e < 0) e += len;
        if (s < 0) s = 0;
        if (e > len) e = len;
        Obj *r = arr_new(e > s ? e - s : 0);
        for (int i = s; i < e; i++)
            r->u.arr.v[i - s] = o->u.arr.v[i];
        return v_obj(r);
    }
    case B_join:
        return v_str(array_join(o, n >= 1 && a[0].t != V_UNDEF ? to_str(a[0]) : str_c(",")));
    case B_toString:
        return v_str(array_join(o, str_c(",")));
    case B_concat: {
        Obj *r = arr_new(0);
        for (int i = 0; i < len; i++)
            arr_push(r, o->u.arr.v[i]);
        for (int k = 0; k < n; k++) {
            if (a[k].t == V_OBJ && a[k].u.o->kind == OBJ_ARRAY)
                for (int i = 0; i < a[k].u.o->u.arr.n; i++)
                    arr_push(r, a[k].u.o->u.arr.v[i]);
            else
                arr_push(r, a[k]);
        }
        return v_obj(r);
    }
    case B_reverse:
        for (int i = 0; i < len / 2; i++) {
            Value t = o->u.arr.v[i];
            o->u.arr.v[i] = o->u.arr.v[len - 1 - i];
            o->u.arr.v[len - 1 - i] = t;
        }
        return v_obj(o);
    case B_sort: {
        int opts = 0;
        for (int i = 0; i < n; i++)
            if (a[i].t == V_NUM)
                opts = (int)a[i].u.n;
        qsort(o->u.arr.v, len, sizeof(Value), (opts & 16) ? cmp_numeric : cmp_default);
        if (opts & 2)   /* DESCENDING */
            for (int i = 0; i < len / 2; i++) {
                Value t = o->u.arr.v[i];
                o->u.arr.v[i] = o->u.arr.v[len - 1 - i];
                o->u.arr.v[len - 1 - i] = t;
            }
        return v_obj(o);
    }
    default:
        *handled = false;
        return v_undef();
    }
}

/* ------------------------------------------------------------------ String */

static Value string_call(Str *s, int id, int n, const Value *a, bool *handled)
{
    *handled = true;
    int len = (int)s->len;
    switch (id) {
    case B_substr: {
        int st = (int)arg_num(n, a, 0);
        if (st < 0)
            st += len;
        int l = n >= 2 && a[1].t != V_UNDEF ? (int)to_num(a[1]) : len;
        return v_str(substr_of(s, st, l));
    }
    case B_substring: {
        int st = (int)arg_num(n, a, 0), e = n >= 2 && a[1].t != V_UNDEF ? (int)to_num(a[1]) : len;
        if (st < 0) st = 0;
        if (e < 0) e = 0;
        if (st > e) { int t = st; st = e; e = t; }
        return v_str(substr_of(s, st, e - st));
    }
    case B_slice: {
        int st = (int)arg_num(n, a, 0), e = n >= 2 && a[1].t != V_UNDEF ? (int)to_num(a[1]) : len;
        if (st < 0) st += len;
        if (e < 0) e += len;
        if (st < 0) st = 0;
        return v_str(substr_of(s, st, e - st));
    }
    case B_charAt: {
        int i = (int)arg_num(n, a, 0);
        return v_str(i >= 0 && i < len ? str_intern(s->s + i, 1) : str_c(""));
    }
    case B_charCodeAt: {
        int i = (int)arg_num(n, a, 0);
        return v_num(i >= 0 && i < len ? (unsigned char)s->s[i] : NAN);
    }
    case B_indexOf: {
        Str *f = to_str(arg(n, a, 0));
        int from = n >= 2 ? (int)to_num(a[1]) : 0;
        if (from < 0)
            from = 0;
        if (from > len)
            return v_num(-1);
        const char *p = strstr(s->s + from, f->s);
        return v_num(p ? (double)(p - s->s) : -1);
    }
    case B_lastIndexOf: {
        Str *f = to_str(arg(n, a, 0));
        int best = -1;
        for (int i = 0; i + (int)f->len <= len; i++)
            if (!memcmp(s->s + i, f->s, f->len))
                best = i;
        return v_num(best);
    }
    case B_split: {
        Obj *r = arr_new(0);
        if (n < 1 || a[0].t == V_UNDEF) {
            arr_push(r, v_str(s));
            return v_obj(r);
        }
        Str *d = to_str(a[0]);
        if (!d->len) {
            for (int i = 0; i < len; i++)
                arr_push(r, v_str(str_intern(s->s + i, 1)));
            return v_obj(r);
        }
        const char *p = s->s;
        for (;;) {
            const char *q = strstr(p, d->s);
            if (!q) {
                arr_push(r, v_str(str_intern(p, strlen(p))));
                break;
            }
            arr_push(r, v_str(str_intern(p, q - p)));
            p = q + d->len;
        }
        return v_obj(r);
    }
    case B_toUpperCase:
    case B_toLowerCase: {
        char *t = malloc(len + 1);
        for (int i = 0; i < len; i++)
            t[i] = (char)(id == B_toUpperCase ? toupper((unsigned char)s->s[i]) : tolower((unsigned char)s->s[i]));
        Str *r = str_intern(t, len);
        free(t);
        return v_str(r);
    }
    case B_concat: {
        Str *r = s;
        for (int i = 0; i < n; i++)
            r = str_cat(r, to_str(a[i]));
        return v_str(r);
    }
    case B_toString:
    case B_valueOf:
        return v_str(s);
    default:
        *handled = false;
        return v_undef();
    }
}

/* ------------------------------------------------------------------ globals */

static Value global_call(int id, int n, const Value *a, bool *handled)
{
    *handled = true;
    switch (id) {
    case B_getTimer: return v_num(P.ms);
    case B_isNaN: return v_bool(isnan(arg_num(n, a, 0)));
    case B_isFinite: { double d = arg_num(n, a, 0); return v_bool(!isnan(d) && !isinf(d)); }
    case B_parseInt: {
        Str *s = to_str(arg(n, a, 0));
        int radix = n >= 2 ? (int)to_num(a[1]) : 10;
        const char *p = s->s;
        while (isspace((unsigned char)*p))
            p++;
        if (n < 2 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            radix = 16;
            p += 2;
        }
        char *e;
        long v = strtol(p, &e, radix ? radix : 10);
        return e == p ? v_num(NAN) : v_num((double)v);
    }
    case B_parseFloat: {
        Str *s = to_str(arg(n, a, 0));
        char *e;
        double d = strtod(s->s, &e);
        return e == s->s ? v_num(NAN) : v_num(d);
    }
    case B_Number: return v_num(n ? to_num(a[0]) : 0);
    case B_String: return v_str(to_str(arg(n, a, 0)));
    case B_Boolean: return v_bool(to_bool(arg(n, a, 0)));
    case B_int: { double d = arg_num(n, a, 0); return v_num(isnan(d) ? 0 : trunc(d)); }
    case B_random: {
        P.rng = P.rng * 1103515245u + 12345u;
        int m = (int)arg_num(n, a, 0);
        return v_num(m > 0 ? (double)(((P.rng >> 8) & 0xffffff) % (unsigned)m) : 0);
    }
    case B_trace: plat_log("trace %s", to_str(arg(n, a, 0))->s); return v_undef();
    case B_chr: { char c = (char)arg_num(n, a, 0); return v_str(str_intern(&c, 1)); }
    case B_ord: { Str *s = to_str(arg(n, a, 0)); return v_num(s->len ? (unsigned char)s->s[0] : 0); }
    case B_escape:
    case B_unescape:
        return v_str(to_str(arg(n, a, 0)));
    case B_getVersion: return v_str(str_c("3DS 8,0,0,0"));
    case B_stopAllSounds: player_stop_sounds(); return v_undef();
    case B_targetPath: { Clip *c = to_clip(arg(n, a, 0)); return c ? v_str(clip_dot_path(c)) : v_undef(); }
    case B_setInterval:
        plat_log("setInterval: not supported");
        return v_num(0);
    case B_Array: case B_Object: case B_Color: case B_ContextMenu: case B_ContextMenuItem:
    case B_Sound: case B_Date: case B_LocalConnection: case B_XML: case B_LoadVars: {
        static const char *const cls[] = {"Array"};
        (void)cls;
        bool h;
        Str *nm = NULL;
        switch (id) {
        case B_Array: nm = str_c("Array"); break;
        case B_Object: nm = str_c("Object"); break;
        case B_Color: nm = str_c("Color"); break;
        default: nm = str_c("Object"); break;
        }
        return builtin_construct(nm, n, a, &h);
    }
    case B_clearInterval: case B_updateAfterEvent: case B_ASSetPropFlags: case B_fscommand:
    case B_getURL: case B_MovieClip: case B_Function: case B_TextField: case B_Button:
        return v_undef();
    default:
        *handled = false;
        return v_undef();
    }
}

static Value math_call(int id, int n, const Value *a, bool *handled)
{
    *handled = true;
    double x = arg_num(n, a, 0), y = arg_num(n, a, 1);
    switch (id) {
    case B_abs: return v_num(fabs(x));
    case B_floor: return v_num(floor(x));
    case B_ceil: return v_num(ceil(x));
    case B_round: return v_num(floor(x + 0.5));
    case B_random: {
        P.rng = P.rng * 1103515245u + 12345u;
        return v_num(((P.rng >> 8) & 0xffffff) / 16777216.0);
    }
    case B_sqrt: return v_num(sqrt(x));
    case B_sin: return v_num(sin(x));
    case B_cos: return v_num(cos(x));
    case B_tan: return v_num(tan(x));
    case B_atan: return v_num(atan(x));
    case B_atan2: return v_num(atan2(x, y));
    case B_asin: return v_num(asin(x));
    case B_acos: return v_num(acos(x));
    case B_exp: return v_num(exp(x));
    case B_log: return v_num(log(x));
    case B_pow: return v_num(pow(x, y));
    case B_min: {
        if (!n) return v_num(INFINITY);
        double m = to_num(a[0]);
        for (int i = 1; i < n; i++) { double d = to_num(a[i]); if (isnan(d) || d < m) m = d; }
        return v_num(m);
    }
    case B_max: {
        if (!n) return v_num(-INFINITY);
        double m = to_num(a[0]);
        for (int i = 1; i < n; i++) { double d = to_num(a[i]); if (isnan(d) || d > m) m = d; }
        return v_num(m);
    }
    default:
        *handled = false;
        return v_undef();
    }
}

/* ------------------------------------------------------------------ MovieClip */

static Value bounds_obj(Clip *c, Clip *space)
{
    FlMatrix g, inv, m;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    clip_global_matrix(c, &g);
    if (space) {
        FlMatrix sg;
        clip_global_matrix(space, &sg);
        if (mat_invert(&sg, &inv))
            mat_mul(&g, &inv, &m);
        else
            m = g;
    } else {
        m = M_IDENT;
    }
    Obj *o = obj_new(OBJ_PLAIN);
    if (!clip_bounds(c, space ? &m : &M_IDENT, &x0, &y0, &x1, &y1))
        x0 = y0 = x1 = y1 = 6710886.4f;
    props_set(&o->props, str_c("xMin"), v_num(x0));
    props_set(&o->props, str_c("xMax"), v_num(x1));
    props_set(&o->props, str_c("yMin"), v_num(y0));
    props_set(&o->props, str_c("yMax"), v_num(y1));
    return v_obj(o);
}

static void point_xform(Obj *pt, const FlMatrix *m)
{
    Str *kx = str_c("x"), *ky = str_c("y");
    Value *vx = props_get(&pt->props, kx), *vy = props_get(&pt->props, ky);
    float x = vx ? (float)to_num(*vx) : 0, y = vy ? (float)to_num(*vy) : 0, ox, oy;
    mat_apply(m, x, y, &ox, &oy);
    props_set(&pt->props, kx, v_num(ox));
    props_set(&pt->props, ky, v_num(oy));
}

Value clip_method(Clip *c, int id, int n, const Value *a, bool *handled)
{
    *handled = true;
    switch (id) {
    case B_hitTest:
        if (n == 1) {
            Clip *o = to_clip(a[0]);
            if (!o && a[0].t == V_STR) {
                /* a target path */
                o = NULL;
            }
            return v_bool(clip_hittest(c, o));
        }
        return v_bool(clip_hittest_point(c, (float)arg_num(n, a, 0), (float)arg_num(n, a, 1), n >= 3 && to_bool(a[2])));
    case B_gotoAndStop: {
        int f = vm_frame_of(c, arg(n, a, 0));
        if (f > 0)
            clip_goto(c, f, false);
        return v_undef();
    }
    case B_gotoAndPlay: {
        int f = vm_frame_of(c, arg(n, a, 0));
        if (f > 0)
            clip_goto(c, f, true);
        return v_undef();
    }
    case B_play: c->playing = true; return v_undef();
    case B_stop: c->playing = false; return v_undef();
    case B_nextFrame: clip_goto(c, c->frame + 1, false); return v_undef();
    case B_prevFrame: clip_goto(c, c->frame - 1, false); return v_undef();
    case B_attachMovie: {
        Obj *init = n >= 4 && a[3].t == V_OBJ ? a[3].u.o : NULL;
        Clip *k = clip_attach(c, to_str(arg(n, a, 0)), to_str(arg(n, a, 1)), (int32_t)arg_num(n, a, 2), init);
        return k ? v_clip(k) : v_undef();
    }
    case B_duplicateMovieClip: {
        Obj *init = n >= 3 && a[2].t == V_OBJ ? a[2].u.o : NULL;
        Clip *k = clip_duplicate(c, to_str(arg(n, a, 0)), (int32_t)arg_num(n, a, 1), init);
        return k ? v_clip(k) : v_undef();
    }
    case B_createEmptyMovieClip: {
        Clip *k = clip_create_empty(c, to_str(arg(n, a, 0)), (int32_t)arg_num(n, a, 1));
        return k ? v_clip(k) : v_undef();
    }
    case B_swapDepths: {
        Clip *o = to_clip(arg(n, a, 0));
        if (o) {
            if (o->parent == c->parent)
                clip_swap_depths(c, o->depth);
        } else {
            double d = arg_num(n, a, 0);
            if (!isnan(d))
                clip_swap_depths(c, (int32_t)d);
        }
        return v_undef();
    }
    case B_getNextHighestDepth: return v_num(clip_next_depth(c));
    case B_getDepth: return v_num(c->depth);
    case B_getInstanceAtDepth: {
        Clip *k = clip_child_at(c, (int32_t)arg_num(n, a, 0));
        return k ? v_clip(k) : v_undef();
    }
    case B_removeMovieClip:
        if (c->depth >= 0 && c->parent)
            clip_remove(c);
        return v_undef();
    case B_unloadMovie:
        for (int i = c->nkids - 1; i >= 0; i--)
            clip_remove(c->kids[i]);
        c->playing = false;
        return v_undef();
    case B_getBytesLoaded:
    case B_getBytesTotal:
        return v_num(13162498);
    case B_getBounds:
    case B_getRect:
        return bounds_obj(c, to_clip(arg(n, a, 0)));
    case B_localToGlobal:
    case B_globalToLocal:
        if (n >= 1 && a[0].t == V_OBJ) {
            FlMatrix g, inv;
            clip_global_matrix(c, &g);
            if (id == B_localToGlobal)
                point_xform(a[0].u.o, &g);
            else if (mat_invert(&g, &inv))
                point_xform(a[0].u.o, &inv);
        }
        return v_undef();
    case B_getURL:
        plat_log("getURL %s: not on the 3DS", to_str(arg(n, a, 0))->s);
        return v_undef();
    case B_stopAllSounds:
        player_stop_sounds();
        return v_undef();
    case B_toString:
        return v_str(clip_dot_path(c));
    case B_valueOf:
        return v_clip(c);
    case B_getSWFVersion:
        return v_num(8);
    case B_startDrag: case B_stopDrag: case B_setMask: case B_createTextField: case B_loadMovie:
    case B_attachAudio: case B_clear:
        return v_undef();
    default:
        *handled = false;
        return v_undef();
    }
}

/* ------------------------------------------------------------------ dispatch */

Value builtin_call(int id, Value thisv, int n, const Value *a, bool *handled)
{
    *handled = false;
    if (id < 0)
        return v_undef();
    if (thisv.t == V_CLIP) {
        Clip *c = to_clip(thisv);
        if (c && is_clip_method(id))
            return clip_method(c, id, n, a, handled);
    }
    if (thisv.t == V_STR)
        return string_call(thisv.u.s, id, n, a, handled);
    if (thisv.t == V_NUM && id == B_toString) {
        *handled = true;
        int radix = n >= 1 ? (int)to_num(a[0]) : 10;
        if (radix != 10 && radix >= 2 && radix <= 36) {
            long v = (long)thisv.u.n;
            char buf[72];
            int p = 70;
            buf[71] = 0;
            bool neg = v < 0;
            unsigned long u = neg ? (unsigned long)-v : (unsigned long)v;
            do {
                buf[p--] = "0123456789abcdefghijklmnopqrstuvwxyz"[u % radix];
                u /= radix;
            } while (u && p > 1);
            if (neg)
                buf[p--] = '-';
            return v_str(str_c(buf + p + 1));
        }
        return v_str(to_str(thisv));
    }
    if (thisv.t == V_OBJ) {
        Obj *o = thisv.u.o;
        switch (o->kind) {
        case OBJ_MATH:
            return math_call(id, n, a, handled);
        case OBJ_KEY:
            *handled = true;
            if (id == B_isDown) {
                int k = (int)arg_num(n, a, 0);
                return v_bool(k >= 0 && k < 256 && P.keys[k]);
            }
            if (id == B_getCode)
                return v_num(P.last_key);
            if (id == B_getAscii)
                return v_num(P.last_key);
            return v_undef();
        case OBJ_MOUSE:
            *handled = true;
            if (id == B_show)
                P.mouse_shown = true;
            else if (id == B_hide)
                P.mouse_shown = false;
            return v_undef();
        case OBJ_SO_CLASS:
            if (id == B_getLocal) {
                *handled = true;
                return v_obj(so_get(to_str(arg(n, a, 0))));
            }
            break;
        case OBJ_SO:
            *handled = true;
            if (id == B_flush) {
                so_flush(o);
                return v_bool(true);
            }
            if (id == B_clear) {
                props_set(&o->props, str_c("data"), v_obj(obj_new(OBJ_PLAIN)));
                so_flush(o);
            }
            if (id == B_getSize)
                return v_num(1024);
            return v_undef();
        case OBJ_COLOR:
            *handled = true;
            return color_call(o, id, n, a);
        case OBJ_ARRAY: {
            Value r = array_call(o, id, n, a, handled);
            if (*handled)
                return r;
            break;
        }
        case OBJ_BOXED:
            if (o->u.boxed.t == V_STR)
                return string_call(o->u.boxed.u.s, id, n, a, handled);
            if (id == B_valueOf || id == B_toString) {
                *handled = true;
                return id == B_valueOf ? o->u.boxed : v_str(to_str(o->u.boxed));
            }
            break;
        case OBJ_SYSTEM:
            *handled = true;
            return v_undef();
        case OBJ_NGAPI:
            *handled = true;
            return v_undef();
        default:
            break;
        }
        if (id == B_hideBuiltInItems) {
            *handled = true;
            return v_undef();
        }
        if (id == B_hasOwnProperty) {
            *handled = true;
            return v_bool(props_get(&o->props, to_str(arg(n, a, 0))) != NULL);
        }
        if (id == B_toString) {
            *handled = true;
            return v_str(to_str(thisv));
        }
        if (id == B_valueOf) {
            *handled = true;
            return thisv;
        }
        if (id == B_addProperty || id == B_watch || id == B_unwatch || id == B_registerClass) {
            *handled = true;
            return v_bool(false);
        }
        if (id == B_call || id == B_apply) {
            *handled = true;
            if (o->kind == OBJ_FUNC || o->kind == OBJ_NATIVE) {
                Value self = arg(n, a, 0);
                if (id == B_call)
                    return vm_call(thisv, self, n > 0 ? n - 1 : 0, a + 1);
                Value list = arg(n, a, 1);
                if (list.t == V_OBJ && list.u.o->kind == OBJ_ARRAY)
                    return vm_call(thisv, self, list.u.o->u.arr.n, list.u.o->u.arr.v);
                return vm_call(thisv, self, 0, NULL);
            }
            return v_undef();
        }
        if (o->kind == OBJ_GLOBAL || o->kind == OBJ_NATIVE)
            return global_call(id, n, a, handled);
    }
    /* global functions called with some other `this` */
    return global_call(id, n, a, handled);
}

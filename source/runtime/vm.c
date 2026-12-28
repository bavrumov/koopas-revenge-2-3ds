#define VM_IMPL   /* defines the ops flash.h inlines for the scripts */
#include <time.h>
#include <stdlib.h>
/* vm.c: the operations the recompiled AVM1 scripts (source/gen/scripts.c) call.
 * Each script is a C function that drives this small value stack; branches are
 * C gotos; each function body is a script of its own.
 *
 * Scope, as in Flash Player for a SWF 6+ movie: a variable is looked up in the
 * running function's locals, then the locals of the functions it was defined
 * in (closures), then the target clip (the timeline the code belongs to: for a
 * function, the one that defined it), then _global. An assignment to a name no
 * local has goes to the target clip. A function called by name gets as `this`
 * the clip it was found on; a method call, the object. Names are
 * case-sensitive. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"
#include "builtins.h"

int array_index(Str *name);
Str *array_join(Obj *a, Str *sep);

static int call_depth;

static inline void push(Vm *vm, Value v)
{
    if (vm->sp < VM_STACK)
        vm->stack[vm->sp++] = v;
}

static inline Value pop(Vm *vm)
{
    if (vm->sp == 0)
        return v_undef();
    return vm->stack[--vm->sp];
}

static Str *k_root, *k_level0, *k_this, *k_parent, *k_global, *k_arguments, *k_super,
    *k_prototype, *k_constructor, *k_onEnterFrame, *k_length, *k_callee;

static void init_keys_now(void)
{
    k_root = str_c("_root");
    k_level0 = str_c("_level0");
    k_this = str_c("this");
    k_parent = str_c("_parent");
    k_global = str_c("_global");
    k_arguments = str_c("arguments");
    k_super = str_c("super");
    k_prototype = str_c("prototype");
    k_constructor = str_c("constructor");
    k_onEnterFrame = str_c("onEnterFrame");
    k_length = str_c("length");
    k_callee = str_c("callee");
}

/* on every lookup: only the first one makes the keys */
static inline void init_keys(void)
{
    if (__builtin_expect(!k_root, 0))
        init_keys_now();
}

#ifdef KOOPA_HOST
double g_script_us[65536];
unsigned g_script_n[65536];
uint16_t g_script_ch[65536];
#endif

#ifdef __3DS__
/* main.c turns this on for one frame in eight: each script's time, the
 * functions it calls included, into g_sprof_t (handlers run from the action
 * queue go in the last slot, g_nscripts) */
#include <3ds/types.h>
#include <3ds/svc.h>
bool g_sprof_on;
uint32_t *g_sprof_t, *g_sprof_n;

void sprof_add(int idx, uint32_t t)
{
    if (!g_sprof_t) {
        g_sprof_t = calloc(g_nscripts + 1, sizeof *g_sprof_t);
        g_sprof_n = calloc(g_nscripts + 1, sizeof *g_sprof_n);
        if (!g_sprof_t || !g_sprof_n)
            return;
    }
    g_sprof_t[idx] += t;
    g_sprof_n[idx]++;
}
#endif

/* Hand-written equivalents of a few hot scripts (port.c registers them,
 * after checking they belong where it expects): same reads, writes and calls
 * in the same order, with the repeated lookups done once */
static FlScript *natives;

void vm_set_native(int script, FlScript f)
{
    if (script < 0 || script >= g_nscripts)
        return;
    if (!natives)
        natives = calloc(g_nscripts, sizeof *natives);
    if (natives)
        natives[script] = f;
}

void vm_run(int script, Clip *self)
{
    init_keys();
    const FlScript run = natives && natives[script] ? natives[script] : g_scripts[script];
    Vm vm;
    vm.thisv = v_clip(self);
    vm.target = vm.orig = self;
    vm.act = vm.scope = NULL;
    vm.fn = NULL;
    vm.args = NULL;
    vm.nargs = 0;
    vm.ret = v_undef();
    vm.sp = 0;
    for (int i = 0; i < 8; i++)
        vm.regs[i] = v_undef();
    g_gc_locked = true;
#ifdef KOOPA_HOST
    /* KOOPA_SCRIPTPROF: time each script (functions it calls included) */
    static int prof = -1;
    if (prof < 0)
        prof = getenv("KOOPA_SCRIPTPROF") != NULL;
    if (prof) {
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        run(&vm);
        clock_gettime(CLOCK_MONOTONIC, &b);
        g_script_us[script] += (b.tv_sec - a.tv_sec) * 1e6 + (b.tv_nsec - a.tv_nsec) / 1e3;
        g_script_n[script]++;
        g_script_ch[script] = self->ch;
    } else
#endif
#ifdef __3DS__
    if (g_sprof_on) {
        u64 a = svcGetSystemTick();
        run(&vm);
        sprof_add(script, (uint32_t)(svcGetSystemTick() - a));
    } else
#endif
    run(&vm);
    g_gc_locked = false;
}

void vm_push_num(Vm *vm, double n) { push(vm, v_num(n)); }
void vm_push_str(Vm *vm, int s) { push(vm, v_str(g_str[s])); }
void vm_push_bool(Vm *vm, bool b) { push(vm, v_bool(b)); }
void vm_push_undef(Vm *vm) { push(vm, v_undef()); }
void vm_push_null(Vm *vm) { push(vm, v_null()); }
void vm_push_reg(Vm *vm, int r) { push(vm, r < 8 ? vm->regs[r] : v_undef()); }
void vm_store_reg(Vm *vm, int r)
{
    if (r < 8 && vm->sp > 0)
        vm->regs[r] = vm->stack[vm->sp - 1];
}
bool vm_pop_bool(Vm *vm) { return to_bool(pop(vm)); }

void vm_unimpl(Vm *vm, const char *what)
{
    (void)vm;
    static int n;
    if (n++ < 50)
        plat_log("unimplemented AVM1: %s", what);
}

/* ------------------------------------------------------------------ clip members */

/* vars, then child instances, then display properties */
static bool clip_get_member(Clip *c, Str *name, Value *out)
{
    /* a name no clip has held as a variable or an instance name (Math, _x,
     * most globals) cannot be found among them: skip both searches */
    if (name->onclip) {
        Value *v = props_get(&c->vars, name);
        if (v) {
            *out = *v;
            return true;
        }
        Clip *k = clip_child_by_name(c, name);
        if (k) {
            *out = v_clip(k);
            return true;
        }
    }
    if (name->pid >= 0) {
        clip_get_prop(c, name->pid, out);
        return true;
    }
    init_keys();
    if (name == k_parent) {
        *out = c->parent ? v_clip(c->parent) : v_undef();
        return true;
    }
    if (name == k_root || name == k_level0) {
        *out = v_clip(P.root);
        return true;
    }
    bool found = false;
    Value b = builtin_get(v_clip(c), name, &found);
    if (found) {
        *out = b;
        return true;
    }
    return false;
}

static void clip_set_member(Clip *c, Str *name, Value v)
{
    if (name->pid >= 0) {
        clip_set_prop(c, name->pid, v);
        return;
    }
    str_onclip(name);
    props_set(&c->vars, name, v);
}

static Value member_get(Value o, Str *name)
{
    if (o.t == V_CLIP) {
        Clip *c = to_clip(o);
        Value out;
        if (c && clip_get_member(c, name, &out))
            return out;
        return v_undef();
    }
    if (o.t == V_OBJ)
        return obj_get(o.u.o, name);
    if (o.t == V_STR || o.t == V_NUM || o.t == V_BOOL) {
        init_keys();
        if (o.t == V_STR && name == k_length)
            return v_num(o.u.s->len);
        bool found = false;
        Value b = builtin_get(o, name, &found);
        return found ? b : v_undef();
    }
    return v_undef();
}

static void member_set(Value o, Str *name, Value v)
{
    if (o.t == V_CLIP) {
        Clip *c = to_clip(o);
        if (c)
            clip_set_member(c, name, v);
    } else if (o.t == V_OBJ) {
        obj_set(o.u.o, name, v);
    }
}

/* ------------------------------------------------------------------ paths */

/* Resolves a target path: "/a/b", "_root.a.b", "a.b", "_parent", "..", "" (current). */
static Clip *resolve_path(Vm *vm, Str *path)
{
    init_keys();
    Clip *c = vm->target;
    const char *s = path->s;
    if (!*s)
        return c;
    if (*s == '/') {
        c = P.root;
        s++;
    }
    char part[128];
    bool first = true;
    while (*s && c) {
        int n = 0;
        while (*s && *s != '/' && *s != '.' && *s != ':' && n < 127)
            part[n++] = *s++;
        part[n] = 0;
        if (n == 0 && s[0] == '.' && s[1] == '.') {
            c = c->parent;
            s += 2;
            first = false;
            if (*s == '/')
                s++;
            continue;
        }
        if (n > 0) {
            Str *k = str_intern(part, n);
            if (k == k_root || k == k_level0)
                c = P.root;
            else if (k == k_parent)
                c = c->parent;
            else if (k == k_this)
                c = to_clip(vm->thisv) ? to_clip(vm->thisv) : vm->target;
            else {
                Value v = v_undef();
                if (first && vm->act) {
                    for (Obj *a = vm->act; a; a = a->u.act.parent) {
                        Value *lv = props_get(&a->props, k);
                        if (lv) {
                            v = *lv;
                            break;
                        }
                    }
                }
                if (v.t == V_UNDEF)
                    clip_get_member(c, k, &v);
                c = to_clip(v);
            }
        }
        first = false;
        if (*s == '/' || *s == '.' || *s == ':')
            s++;
    }
    return c;
}

static Clip *target_of(Vm *vm, Value t)
{
    if (t.t == V_CLIP)
        return to_clip(t);
    return resolve_path(vm, to_str(t));
}

/* ------------------------------------------------------------------ scope */

static Obj *ensure_act(Vm *vm)
{
    if (!vm->act) {
        vm->act = obj_new(OBJ_ACT);
        vm->act->u.act.parent = vm->scope;
    }
    return vm->act;
}

static Value arguments_obj(Vm *vm)
{
    Obj *a = arr_new(vm->nargs);
    for (int i = 0; i < vm->nargs; i++)
        a->u.arr.v[i] = vm->args[i];
    return v_obj(a);
}

/* Looks name up along the scope chain. *holder gets the object it was found on
 * (a clip or object, for `this` in a call), undefined for locals. */
static bool scope_lookup(Vm *vm, Str *name, Value *out, Value *holder)
{
    for (Obj *a = vm->act ? vm->act : vm->scope; a; a = a->u.act.parent) {
        Value *v = props_get(&a->props, name);
        if (v) {
            *out = *v;
            if (holder)
                *holder = v_undef();
            return true;
        }
    }
    Clip *t = vm->target;
    if (t && t->alive && clip_get_member(t, name, out)) {
        if (holder)
            *holder = v_clip(t);
        return true;
    }
    Value *g = props_get(&P.global->props, name);
    if (g) {
        *out = *g;
        if (holder)
            *holder = v_obj(P.global);
        return true;
    }
    return false;
}

static bool is_path(Str *name)
{
    for (uint32_t i = 0; i < name->len; i++) {
        char c = name->s[i];
        if (c == ':' || c == '/' || c == '.')
            return true;
    }
    return false;
}

static Value get_variable(Vm *vm, Str *name, Value *holder)
{
    init_keys();
    if (holder)
        *holder = v_undef();
    if (name == k_this)
        return vm->thisv;
    if (name == k_root || name == k_level0)
        return v_clip(P.root);
    if (name == k_global)
        return v_obj(P.global);
    if (name == k_arguments && vm->fn)
        return arguments_obj(vm);
    Value out;
    if (scope_lookup(vm, name, &out, holder))
        return out;
    if (is_path(name)) {
        const char *s = name->s;
        const char *colon = strrchr(s, ':');
        const char *dot = strrchr(s, '.');
        const char *sep = colon ? colon : dot;
        if (!sep && s[0] == '/') {
            Clip *c = resolve_path(vm, name);
            return c ? v_clip(c) : v_undef();
        }
        if (sep) {
            Str *path = str_intern(s, sep - s);
            Str *var = str_intern(sep + 1, strlen(sep + 1));
            Clip *c = resolve_path(vm, path);
            if (c) {
                if (holder)
                    *holder = v_clip(c);
                Value v;
                if (clip_get_member(c, var, &v))
                    return v;
            }
            return v_undef();
        }
    }
    return v_undef();
}

static void set_variable(Vm *vm, Str *name, Value v)
{
    if (is_path(name)) {
        const char *s = name->s;
        const char *colon = strrchr(s, ':');
        const char *dot = strrchr(s, '.');
        const char *sep = colon ? colon : dot;
        if (sep) {
            Clip *c = resolve_path(vm, str_intern(s, sep - s));
            if (c)
                clip_set_member(c, str_intern(sep + 1, strlen(sep + 1)), v);
            return;
        }
    }
    for (Obj *a = vm->act ? vm->act : vm->scope; a; a = a->u.act.parent) {
        Value *lv = props_get(&a->props, name);
        if (lv) {
            *lv = v;
            return;
        }
    }
    if (vm->target)
        clip_set_member(vm->target, name, v);
}

static void define_local(Vm *vm, Str *name, Value v)
{
    if (vm->fn)
        props_set(&ensure_act(vm)->props, name, v);
    else if (vm->target)
        clip_set_member(vm->target, name, v);
}

void vm_GetVariable(Vm *vm)
{
    Str *name = to_str(pop(vm));
    push(vm, get_variable(vm, name, NULL));
}

void vm_SetVariable(Vm *vm)
{
    Value v = pop(vm);
    Str *name = to_str(pop(vm));
    set_variable(vm, name, v);
}

void vm_DefineLocal(Vm *vm)
{
    Value v = pop(vm);
    Str *name = to_str(pop(vm));
    define_local(vm, name, v);
}

void vm_DefineLocal2(Vm *vm)
{
    Str *name = to_str(pop(vm));
    if (vm->fn) {
        Obj *a = ensure_act(vm);
        if (!props_get(&a->props, name))
            props_set(&a->props, name, v_undef());
    } else if (vm->target && !props_get(&vm->target->vars, name)) {
        str_onclip(name);
        props_set(&vm->target->vars, name, v_undef());
    }
}

/* gen.py's fused pairs: push_str s then GetVariable / GetMember. On a full
 * stack the push would be dropped, so do exactly the pair there */
void vm_getvar_s(Vm *vm, int s)
{
    if (vm->sp >= VM_STACK) {
        vm_push_str(vm, s);
        vm_GetVariable(vm);
        return;
    }
    push(vm, get_variable(vm, g_str[s], NULL));
}

void vm_getmem_s(Vm *vm, int s)
{
    if (vm->sp >= VM_STACK) {
        vm_push_str(vm, s);
        vm_GetMember(vm);
        return;
    }
    Value o = pop(vm);
    push(vm, member_get(o, g_str[s]));
}

/* getvar_s(a); getmem_s(b), fused: x.y */
void vm_getvm_ss(Vm *vm, int a, int b)
{
    if (vm->sp + 1 >= VM_STACK) {
        vm_getvar_s(vm, a);
        vm_getmem_s(vm, b);
        return;
    }
    push(vm, member_get(get_variable(vm, g_str[a], NULL), g_str[b]));
}

/* getmem_s(a); getmem_s(b), fused: .x.y */
void vm_getmem_ss(Vm *vm, int a, int b)
{
    if (vm->sp >= VM_STACK) {
        vm_getmem_s(vm, a);
        vm_getmem_s(vm, b);
        return;
    }
    Value o = pop(vm);
    push(vm, member_get(member_get(o, g_str[a]), g_str[b]));
}

/* push_reg(r); getmem_s(s), fused */
void vm_getmem_rs(Vm *vm, int r, int s)
{
    if (vm->sp >= VM_STACK) {
        vm_push_reg(vm, r);
        vm_getmem_s(vm, s);
        return;
    }
    push(vm, member_get(r < 8 ? vm->regs[r] : v_undef(), g_str[s]));
}

void vm_GetMember(Vm *vm)
{
    Value nv = pop(vm);
    Value o = pop(vm);
    if (o.t == V_OBJ && o.u.o->kind == OBJ_ARRAY && nv.t == V_NUM) {
        double d = nv.u.n;
        int i = (int)d;
        if (i == d && i >= 0) {
            Obj *a = o.u.o;
            push(vm, i < a->u.arr.n ? a->u.arr.v[i] : v_undef());
            return;
        }
    }
    push(vm, member_get(o, to_str(nv)));
}

void vm_SetMember(Vm *vm)
{
    Value v = pop(vm);
    Value nv = pop(vm);
    Value o = pop(vm);
    if (o.t == V_OBJ && o.u.o->kind == OBJ_ARRAY && nv.t == V_NUM) {
        double d = nv.u.n;
        int i = (int)d;
        if (i == d && i >= 0) {
            Obj *a = o.u.o;
            if (i < a->u.arr.n) {
                a->u.arr.v[i] = v;
                return;
            }
        }
    }
    member_set(o, to_str(nv), v);
}

/* ------------------------------------------------------------------ functions */

void vm_DefineFunction(Vm *vm, int fi)
{
    Obj *f = obj_new(OBJ_FUNC);
    f->u.fn.fi = (uint16_t)fi;
    Clip *base = vm->orig ? vm->orig : P.root;
    f->u.fn.base_idx = base->idx;
    f->u.fn.base_gen = base->gen;
    f->u.fn.scope = vm->act ? vm->act : vm->scope;
    const FlFunc *fn = &g_funcs[fi];
    if (fn->name)
        define_local(vm, g_str[fn->name], v_obj(f));
    else
        push(vm, v_obj(f));
}

void vm_Return(Vm *vm)
{
    vm->ret = pop(vm);
}

Value vm_call(Value fv, Value thisv, int nargs, const Value *args)
{
    init_keys();
    if (fv.t != V_OBJ)
        return v_undef();
    Obj *f = fv.u.o;
    if (f->kind == OBJ_NATIVE) {
        bool handled = false;
        return builtin_call(f->u.nat.id, thisv, nargs, args, &handled);
    }
    if (f->kind != OBJ_FUNC)
        return v_undef();
    if (call_depth > 120) {
        static int warned;
        if (!warned++)
            plat_log("AVM1: calls nested too deep");
        return v_undef();
    }
    const FlFunc *fi = &g_funcs[f->u.fn.fi];
    Vm vm;
    vm.thisv = thisv;
    vm.fn = fi;
    vm.scope = f->u.fn.scope;
    vm.act = NULL;
    vm.args = args;
    vm.nargs = nargs;
    vm.ret = v_undef();
    vm.sp = 0;
    for (int i = 0; i < 8; i++)
        vm.regs[i] = v_undef();
    Clip *base = P.pool[f->u.fn.base_idx];
    if (!base || base->gen != f->u.fn.base_gen)
        base = NULL;
    if (!base) {
        /* the timeline that made it is gone: it runs on the clip it is called on */
        base = to_clip(thisv);
        if (!base)
            base = P.root;
    }
    vm.target = vm.orig = base;
    if (fi->df2) {
        int r = 1;
        uint16_t fl = fi->flags;
        if (fl & 0x0001)
            vm.regs[r++ & 7] = thisv;
        if (fl & 0x0004)
            vm.regs[r++ & 7] = arguments_obj(&vm);
        if (fl & 0x0010)
            vm.regs[r++ & 7] = v_undef();
        if (fl & 0x0040)
            vm.regs[r++ & 7] = v_clip(P.root);
        if (fl & 0x0080)
            vm.regs[r++ & 7] = base->parent ? v_clip(base->parent) : v_undef();
        if (fl & 0x0100)
            vm.regs[r++ & 7] = v_obj(P.global);
        for (int i = 0; i < fi->nparams; i++) {
            const FlParam *p = &g_params[fi->param_first + i];
            Value a = i < nargs ? args[i] : v_undef();
            if (p->reg)
                vm.regs[p->reg & 7] = a;
            else
                props_set(&ensure_act(&vm)->props, g_str[p->name], a);
        }
    } else {
        for (int i = 0; i < fi->nparams; i++) {
            const FlParam *p = &g_params[fi->param_first + i];
            props_set(&ensure_act(&vm)->props, g_str[p->name], i < nargs ? args[i] : v_undef());
        }
    }
    call_depth++;
    (natives && natives[fi->script] ? natives[fi->script] : g_scripts[fi->script])(&vm);
    call_depth--;
    return vm.ret;
}

static void pop_args(Vm *vm, int n, Value *args, int cap)
{
    for (int i = 0; i < n; i++) {
        Value a = pop(vm);
        if (i < cap)
            args[i] = a;
    }
    for (int i = n; i < cap; i++)
        args[i] = v_undef();
}

#define MAXARGS 16

static void call_function(Vm *vm, Str *name)
{
    int n = (int)to_num(pop(vm));
    if (n < 0)
        n = 0;
    Value args[MAXARGS];
    for (int i = 0; i < n; i++) {
        Value a = pop(vm);
        if (i < MAXARGS)
            args[i] = a;
    }
    if (n > MAXARGS)
        n = MAXARGS;
    Value holder;
    Value f = get_variable(vm, name, &holder);
    Value thisv = holder.t == V_UNDEF || (holder.t == V_OBJ && holder.u.o == P.global)
                      ? v_clip(vm->target ? vm->target : P.root) : holder;
    if (f.t == V_OBJ) {
        /* a script function reads only its nargs arguments; the builtins
         * may read past them and get undefined there */
        if (f.u.o->kind != OBJ_FUNC)
            for (int i = n; i < MAXARGS; i++)
                args[i] = v_undef();
        push(vm, vm_call(f, thisv, n, args));
        return;
    }
    static int warned;
    if (warned++ < 40)
        plat_log("call to undefined function %s (in clip ch %d %s, %d vars, made frame %u)", name->s,
                 vm->target ? vm->target->ch : -1, vm->target && vm->target->name ? vm->target->name->s : "-",
                 vm->target ? vm->target->vars.n : 0, vm->target ? vm->target->born : 0);
    push(vm, v_undef());
}

void vm_CallFunction(Vm *vm)
{
    Str *name = to_str(pop(vm));
    call_function(vm, name);
}

/* push_str(s); CallFunction, fused */
void vm_callfunc_s(Vm *vm, int s)
{
    if (vm->sp >= VM_STACK) {
        vm_push_str(vm, s);
        vm_CallFunction(vm);
        return;
    }
    call_function(vm, g_str[s]);
}

Value vm_call_method(Value o, Str *name, int n, const Value *args)
{
    if (o.t == V_CLIP) {
        Clip *c = to_clip(o);
        if (!c)
            return v_undef();
        Value *v = name->onclip ? props_get(&c->vars, name) : NULL;
        if (v && v->t == V_OBJ)
            return vm_call(*v, o, n, args);
        bool handled = false;
        Value r = clip_method(c, name->bid, n, args, &handled);
        if (handled)
            return r;
        static int warned;
        if (warned++ < 40)
            plat_log("unknown clip method %s", name->s);
        return v_undef();
    }
    if (o.t == V_OBJ) {
        Obj *ob = o.u.o;
        if (ob->kind == OBJ_NGAPI) {
            port_ng_call(name, n, args);
            return v_undef();
        }
        for (Obj *p = ob; p; p = p->proto) {
            Value *v = props_get(&p->props, name);
            if (v) {
                if (v->t == V_OBJ)
                    return vm_call(*v, o, n, args);
                return v_undef();
            }
            if (p->proto == p)
                break;
        }
        bool handled = false;
        Value r = builtin_call(name->bid, o, n, args, &handled);
        if (!handled) {
            static int warned;
            if (warned++ < 40)
                plat_log("unknown method %s (object kind %d)", name->s, ob->kind);
        }
        return r;
    }
    if (o.t == V_STR || o.t == V_NUM || o.t == V_BOOL) {
        bool handled = false;
        return builtin_call(name->bid, o, n, args, &handled);
    }
    return v_undef();
}

static void call_method_on(Vm *vm, Value o, int n, Value nv)
{
    if (n < 0)
        n = 0;
    Value args[MAXARGS];
    pop_args(vm, n, args, MAXARGS);
    if (n > MAXARGS)
        n = MAXARGS;
    if (nv.t == V_UNDEF || (nv.t == V_STR && nv.u.s->len == 0)) {
        /* calling the value itself */
        push(vm, vm_call(o, v_undef(), n, args));
        return;
    }
    push(vm, vm_call_method(o, to_str(nv), n, args));
}

static void call_method(Vm *vm, Value nv)
{
    Value o = pop(vm);
    int n = (int)to_num(pop(vm));
    call_method_on(vm, o, n, nv);
}

void vm_CallMethod(Vm *vm)
{
    Value nv = pop(vm);
    call_method(vm, nv);
}

/* push_str(s); CallMethod, fused */
void vm_callmethod_s(Vm *vm, int s)
{
    if (vm->sp >= VM_STACK) {
        vm_push_str(vm, s);
        vm_CallMethod(vm);
        return;
    }
    call_method(vm, v_str(g_str[s]));
}

/* push_num(n); getvar_s(a); callmethod_s(s), fused: obj.method(...) with n
 * arguments, as in Math.abs(x) */
/* returns whether it was one of Math's own functions (which change no
 * variable or clip) */
static bool callmethod_ngs(Vm *vm, int n, int a, int s)
{
    if (vm->sp + 2 >= VM_STACK) {
        vm_push_num(vm, n);
        vm_getvar_s(vm, a);
        vm_callmethod_s(vm, s);
        return false;
    }
    Value o = get_variable(vm, g_str[a], NULL);
    if (o.t == V_OBJ && o.u.o->kind == OBJ_MATH && n >= 0 && n <= 2) {
        /* Math.abs(x) and the like: what vm_call_method does for the Math
         * object (a script's own Math.name first, then the builtin),
         * without filling 16 argument slots */
        Str *name = g_str[s];
        bool own = false;
        for (Obj *p = o.u.o; p; p = p->proto) {
            if (props_get(&p->props, name)) {
                own = true;
                break;
            }
            if (p->proto == p)
                break;
        }
        if (!own) {
            Value args[2];
            for (int i = 0; i < n; i++)
                args[i] = pop(vm);
            bool handled = false;
            push(vm, builtin_call(name->bid, o, n, args, &handled));
            return true;
        }
    }
    call_method_on(vm, o, n, v_str(g_str[s]));
    return false;
}

void vm_callmethod_ngs(Vm *vm, int n, int a, int s) { callmethod_ngs(vm, n, a, s); }
bool vm_callmethod_ngs_p(Vm *vm, int n, int a, int s) { return callmethod_ngs(vm, n, a, s); }

/* vm_callmethod_s, and whether the call was the builtin hitTest on a clip
 * (or a method of nothing): calls that change no variable or clip */
bool vm_callmethod_s_p(Vm *vm, int s)
{
    bool pure = false;
    Str *name = g_str[s];
    if (name->bid == B_hitTest && vm->sp >= 2 && vm->sp < VM_STACK) {
        Value o = vm->stack[vm->sp - 1];
        if (o.t == V_UNDEF || o.t == V_NULL)
            pure = true;
        else if (o.t == V_CLIP) {
            Clip *c = to_clip(o);
            Value *own = c && name->onclip ? props_get(&c->vars, name) : NULL;
            pure = !(own && own->t == V_OBJ);
        }
    }
    vm_callmethod_s(vm, s);
    return pure;
}

/* push_num(n); callfunc_s(s), fused */
void vm_callfunc_ns(Vm *vm, int n, int s)
{
    if (vm->sp >= VM_STACK) {
        vm_push_num(vm, n);
        vm_callfunc_s(vm, s);
        return;
    }
    vm->stack[vm->sp++] = v_num(n);
    call_function(vm, g_str[s]);
}

static Value construct(Value ctor, int n, const Value *args)
{
    init_keys();
    if (ctor.t != V_OBJ)
        return v_undef();
    Obj *f = ctor.u.o;
    if (f->kind == OBJ_NATIVE) {
        bool handled = false;
        Str *cls = NULL;
        switch (f->u.nat.id) {
#define X(nm) case B_##nm: cls = str_c(#nm); break;
            BUILTIN_NAMES(X)
#undef X
        default: break;
        }
        return cls ? builtin_construct(cls, n, args, &handled) : v_undef();
    }
    if (f->kind != OBJ_FUNC)
        return v_undef();
    Value *pv = props_get(&f->props, k_prototype);
    if (!pv) {
        props_set(&f->props, k_prototype, v_obj(obj_new(OBJ_PLAIN)));
        pv = props_get(&f->props, k_prototype);
    }
    Obj *o = obj_new(OBJ_PLAIN);
    o->proto = pv->t == V_OBJ ? pv->u.o : NULL;
    Value r = vm_call(ctor, v_obj(o), n, args);
    if (r.t == V_OBJ)
        return r;
    return v_obj(o);
}

void vm_NewObject(Vm *vm)
{
    Str *name = to_str(pop(vm));
    int n = (int)to_num(pop(vm));
    if (n < 0)
        n = 0;
    Value args[MAXARGS];
    pop_args(vm, n, args, MAXARGS);
    if (n > MAXARGS)
        n = MAXARGS;
    Value f = get_variable(vm, name, NULL);
    if (f.t == V_OBJ && f.u.o->kind == OBJ_FUNC) {
        push(vm, construct(f, n, args));
        return;
    }
    bool handled = false;
    Value r = builtin_construct(name, n, args, &handled);
    if (!handled) {
        static int warned;
        if (warned++ < 20)
            plat_log("new %s: unknown class", name->s);
        r = v_obj(obj_new(OBJ_PLAIN));
    }
    push(vm, r);
}

void vm_NewMethod(Vm *vm)
{
    Value nv = pop(vm);
    Value o = pop(vm);
    int n = (int)to_num(pop(vm));
    if (n < 0)
        n = 0;
    Value args[MAXARGS];
    pop_args(vm, n, args, MAXARGS);
    if (n > MAXARGS)
        n = MAXARGS;
    Value ctor = (nv.t == V_UNDEF || (nv.t == V_STR && nv.u.s->len == 0)) ? o : member_get(o, to_str(nv));
    push(vm, construct(ctor, n, args));
}

void vm_InitObject(Vm *vm)
{
    int n = (int)to_num(pop(vm));
    Obj *o = obj_new(OBJ_PLAIN);
    for (int i = 0; i < n; i++) {
        Value v = pop(vm);
        Str *name = to_str(pop(vm));
        props_set(&o->props, name, v);
    }
    push(vm, v_obj(o));
}

void vm_InitArray(Vm *vm)
{
    int n = (int)to_num(pop(vm));
    if (n < 0)
        n = 0;
    Obj *a = arr_new(n);
    for (int i = 0; i < n; i++)
        a->u.arr.v[i] = pop(vm);
    push(vm, v_obj(a));
}

void vm_InstanceOf(Vm *vm)
{
    Value ctor = pop(vm);
    Value o = pop(vm);
    push(vm, v_bool(builtin_instanceof(o, ctor)));
}

void vm_CastOp(Vm *vm)
{
    Value o = pop(vm);
    Value ctor = pop(vm);
    push(vm, builtin_instanceof(o, ctor) ? o : v_null());
}

void vm_Extends(Vm *vm)
{
    init_keys();
    Value sup = pop(vm);
    Value sub = pop(vm);
    if (sub.t != V_OBJ || sup.t != V_OBJ)
        return;
    Obj *p = obj_new(OBJ_PLAIN);
    Value sp = obj_get(sup.u.o, k_prototype);
    p->proto = sp.t == V_OBJ ? sp.u.o : NULL;
    props_set(&p->props, str_c("__constructor__"), sup);
    obj_set(sub.u.o, k_prototype, v_obj(p));
}

void vm_ImplementsOp(Vm *vm)
{
    pop(vm);
    int n = (int)to_num(pop(vm));
    for (int i = 0; i < n; i++)
        pop(vm);
}

void vm_Throw(Vm *vm)
{
    Value v = pop(vm);
    plat_log("AVM1 throw %s (ignored)", to_str(v)->s);
}

/* ------------------------------------------------------------------ properties */

void vm_GetProperty(Vm *vm)
{
    int idx = (int)to_num(pop(vm));
    Value t = pop(vm);
    Clip *c = target_of(vm, t);
    Value out = v_undef();
    if (c)
        clip_get_prop(c, idx, &out);
    push(vm, out);
}

void vm_SetProperty(Vm *vm)
{
    Value v = pop(vm);
    int idx = (int)to_num(pop(vm));
    Value t = pop(vm);
    Clip *c = target_of(vm, t);
    if (c)
        clip_set_prop(c, idx, v);
}

/* ------------------------------------------------------------------ stack and arithmetic */

void vm_Pop(Vm *vm) { pop(vm); }

/* PushDuplicate; if (!pop_bool) goto L; Pop: the left side of a && keeps its
 * value for L when false, is dropped when true */
bool vm_and_b(Vm *vm)
{
    if (vm->sp == 0 || vm->sp >= VM_STACK) {
        vm_PushDuplicate(vm);
        bool b = vm_pop_bool(vm);
        if (b)
            vm_Pop(vm);
        return b;
    }
    bool b = to_bool(vm->stack[vm->sp - 1]);
    if (b)
        vm->sp--;
    return b;
}

/* PushDuplicate; if (pop_bool) goto L; Pop: the left side of a || */
bool vm_or_b(Vm *vm)
{
    if (vm->sp == 0 || vm->sp >= VM_STACK) {
        vm_PushDuplicate(vm);
        bool b = vm_pop_bool(vm);
        if (!b)
            vm_Pop(vm);
        return b;
    }
    bool b = to_bool(vm->stack[vm->sp - 1]);
    if (!b)
        vm->sp--;
    return b;
}

void vm_PushDuplicate(Vm *vm)
{
    Value v = vm->sp ? vm->stack[vm->sp - 1] : v_undef();
    push(vm, v);
}

void vm_StackSwap(Vm *vm)
{
    Value a = pop(vm), b = pop(vm);
    push(vm, a);
    push(vm, b);
}

void vm_Trace(Vm *vm)
{
    Str *s = to_str(pop(vm));
    plat_log("trace %s", s->s);
}

void vm_Not(Vm *vm) { push(vm, v_bool(!to_bool(pop(vm)))); }

void vm_Equals2(Vm *vm)
{
    Value b = pop(vm), a = pop(vm);
    push(vm, v_bool(abstract_eq(a, b)));
}

void vm_StrictEquals(Vm *vm)
{
    Value b = pop(vm), a = pop(vm);
    push(vm, v_bool(strict_eq(a, b)));
}

static Value to_prim(Value v);

/* A comparison feeding an If (_b), a constant operand pushed just before (_n),
 * or both (_nb), fused: the same values, without the stack round trips. The
 * constant forms need the slot the push would have taken. */
bool vm_Less2_b(Vm *vm) { Value b = pop(vm), a = pop(vm); return to_bool(abstract_less(a, b)); }
bool vm_Greater_b(Vm *vm) { Value b = pop(vm), a = pop(vm); return to_bool(abstract_less(b, a)); }
bool vm_Equals2_b(Vm *vm) { Value b = pop(vm), a = pop(vm); return abstract_eq(a, b); }
bool vm_StrictEquals_b(Vm *vm) { Value b = pop(vm), a = pop(vm); return strict_eq(a, b); }

#define CMP_N(op, expr)                                \
    void vm_##op##_n(Vm *vm, double k)                 \
    {                                                  \
        if (vm->sp >= VM_STACK) {                      \
            vm_push_num(vm, k);                        \
            vm_##op(vm);                               \
            return;                                    \
        }                                              \
        Value b = v_num(k), a = pop(vm);               \
        push(vm, expr);                                \
    }                                                  \
    bool vm_##op##_nb(Vm *vm, double k)                \
    {                                                  \
        if (vm->sp >= VM_STACK) {                      \
            vm_push_num(vm, k);                        \
            return vm_##op##_b(vm);                    \
        }                                              \
        Value b = v_num(k), a = pop(vm);               \
        return to_bool(expr);                          \
    }
CMP_N(Less2, abstract_less(a, b))
CMP_N(Greater, abstract_less(b, a))
CMP_N(Equals2, v_bool(abstract_eq(a, b)))
CMP_N(StrictEquals, v_bool(strict_eq(a, b)))
#undef CMP_N

void vm_Add2_n(Vm *vm, double k)
{
    if (vm->sp >= VM_STACK) {
        vm_push_num(vm, k);
        vm_Add2(vm);
        return;
    }
    Value a = pop(vm);
    if (a.t == V_NUM) {
        push(vm, v_num(a.u.n + k));
        return;
    }
    a = to_prim(a);
    if (a.t == V_STR)
        push(vm, v_str(str_cat(to_str(a), to_str(v_num(k)))));
    else
        push(vm, v_num(to_num(a) + k));
}

void vm_Subtract_n(Vm *vm, double k)
{
    if (vm->sp >= VM_STACK) {
        vm_push_num(vm, k);
        vm_Subtract(vm);
        return;
    }
    double a = to_num(pop(vm));
    push(vm, v_num(a - k));
}

void vm_Multiply_n(Vm *vm, double k)
{
    if (vm->sp >= VM_STACK) {
        vm_push_num(vm, k);
        vm_Multiply(vm);
        return;
    }
    double a = to_num(pop(vm));
    push(vm, v_num(a * k));
}

void vm_Less2(Vm *vm)
{
    Value b = pop(vm), a = pop(vm);
    push(vm, abstract_less(a, b));
}

void vm_Greater(Vm *vm)
{
    Value b = pop(vm), a = pop(vm);
    push(vm, abstract_less(b, a));
}

static Value to_prim(Value v)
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

void vm_Add2(Vm *vm)
{
    Value b = to_prim(pop(vm)), a = to_prim(pop(vm));
    if (a.t == V_STR || b.t == V_STR)
        push(vm, v_str(str_cat(to_str(a), to_str(b))));
    else
        push(vm, v_num(to_num(a) + to_num(b)));
}

void vm_Subtract(Vm *vm) { double b = to_num(pop(vm)), a = to_num(pop(vm)); push(vm, v_num(a - b)); }
void vm_Multiply(Vm *vm) { double b = to_num(pop(vm)), a = to_num(pop(vm)); push(vm, v_num(a * b)); }
void vm_Divide(Vm *vm) { double b = to_num(pop(vm)), a = to_num(pop(vm)); push(vm, v_num(a / b)); }
void vm_Modulo(Vm *vm) { double b = to_num(pop(vm)), a = to_num(pop(vm)); push(vm, v_num(fmod(a, b))); }
void vm_Increment(Vm *vm) { push(vm, v_num(to_num(pop(vm)) + 1)); }
void vm_Decrement(Vm *vm) { push(vm, v_num(to_num(pop(vm)) - 1)); }
void vm_ToInteger(Vm *vm) { double d = to_num(pop(vm)); push(vm, v_num(isnan(d) ? 0 : trunc(d))); }
void vm_ToNumber(Vm *vm) { push(vm, v_num(to_num(to_prim(pop(vm))))); }
void vm_ToString(Vm *vm) { push(vm, v_str(to_str(pop(vm)))); }

void vm_BitAnd(Vm *vm) { int32_t b = to_int32(pop(vm)), a = to_int32(pop(vm)); push(vm, v_num(a & b)); }
void vm_BitOr(Vm *vm) { int32_t b = to_int32(pop(vm)), a = to_int32(pop(vm)); push(vm, v_num(a | b)); }
void vm_BitXor(Vm *vm) { int32_t b = to_int32(pop(vm)), a = to_int32(pop(vm)); push(vm, v_num(a ^ b)); }
void vm_BitLShift(Vm *vm) { int32_t b = to_int32(pop(vm)), a = to_int32(pop(vm)); push(vm, v_num((int32_t)((uint32_t)a << (b & 31)))); }
void vm_BitRShift(Vm *vm) { int32_t b = to_int32(pop(vm)), a = to_int32(pop(vm)); push(vm, v_num(a >> (b & 31))); }
void vm_BitURShift(Vm *vm) { int32_t b = to_int32(pop(vm)), a = to_int32(pop(vm)); push(vm, v_num((uint32_t)a >> (b & 31))); }

void vm_Or(Vm *vm) { bool b = to_bool(pop(vm)), a = to_bool(pop(vm)); push(vm, v_bool(a || b)); }
void vm_And(Vm *vm) { bool b = to_bool(pop(vm)), a = to_bool(pop(vm)); push(vm, v_bool(a && b)); }

void vm_RandomNumber(Vm *vm)
{
    double max = to_num(pop(vm));
    P.rng = P.rng * 1103515245u + 12345u;
    unsigned r = (P.rng >> 8) & 0xffffff;
    int m = (int)max;
    push(vm, v_num(m > 0 ? (double)(r % (unsigned)m) : 0));
}

void vm_GetTime(Vm *vm) { push(vm, v_num(P.ms)); }

void vm_TypeOf(Vm *vm)
{
    Value v = pop(vm);
    const char *t;
    switch (v.t) {
    case V_UNDEF: t = "undefined"; break;
    case V_NULL: t = "null"; break;
    case V_BOOL: t = "boolean"; break;
    case V_NUM: t = "number"; break;
    case V_STR: t = "string"; break;
    case V_CLIP: t = to_clip(v) ? "movieclip" : "undefined"; break;
    default:
        t = (v.u.o->kind == OBJ_FUNC || v.u.o->kind == OBJ_NATIVE) ? "function" : "object";
        break;
    }
    push(vm, v_str(str_c(t)));
}

/* ------------------------------------------------------------------ strings */

void vm_StringAdd(Vm *vm)
{
    Str *b = to_str(pop(vm)), *a = to_str(pop(vm));
    push(vm, v_str(str_cat(a, b)));
}

void vm_StringEquals(Vm *vm)
{
    Str *b = to_str(pop(vm)), *a = to_str(pop(vm));
    push(vm, v_bool(a == b));
}

void vm_StringLess(Vm *vm)
{
    Str *b = to_str(pop(vm)), *a = to_str(pop(vm));
    push(vm, v_bool(strcmp(a->s, b->s) < 0));
}

void vm_StringGreater(Vm *vm)
{
    Str *b = to_str(pop(vm)), *a = to_str(pop(vm));
    push(vm, v_bool(strcmp(a->s, b->s) > 0));
}

void vm_StringLength(Vm *vm) { push(vm, v_num(to_str(pop(vm))->len)); }
void vm_MBStringLength(Vm *vm) { vm_StringLength(vm); }

void vm_StringExtract(Vm *vm)
{
    int count = (int)to_num(pop(vm));
    int index = (int)to_num(pop(vm)) - 1;
    Str *s = to_str(pop(vm));
    if (index < 0)
        index = 0;
    if (index > (int)s->len)
        index = (int)s->len;
    if (count < 0 || index + count > (int)s->len)
        count = (int)s->len - index;
    push(vm, v_str(str_intern(s->s + index, count)));
}
void vm_MBStringExtract(Vm *vm) { vm_StringExtract(vm); }

void vm_CharToAscii(Vm *vm)
{
    Str *s = to_str(pop(vm));
    push(vm, v_num(s->len ? (unsigned char)s->s[0] : 0));
}
void vm_MBCharToAscii(Vm *vm) { vm_CharToAscii(vm); }

void vm_AsciiToChar(Vm *vm)
{
    char c = (char)to_num(pop(vm));
    push(vm, v_str(str_intern(&c, 1)));
}
void vm_MBAsciiToChar(Vm *vm) { vm_AsciiToChar(vm); }

/* ------------------------------------------------------------------ enumeration, delete */

static void push_names(Vm *vm, Value o)
{
    push(vm, v_null());
    if (o.t == V_CLIP) {
        Clip *c = to_clip(o);
        if (!c)
            return;
        for (int i = c->vars.n - 1; i >= 0; i--)
            push(vm, v_str(c->vars.p[i].name));
        for (int i = 0; i < c->nkids; i++)
            if (c->kids[i]->name)
                push(vm, v_str(c->kids[i]->name));
    } else if (o.t == V_OBJ) {
        Obj *ob = o.u.o;
        if (ob->kind == OBJ_ARRAY)
            for (int i = ob->u.arr.n - 1; i >= 0; i--)
                push(vm, v_str(num_to_str(i)));
        for (int i = ob->props.n - 1; i >= 0; i--)
            push(vm, v_str(ob->props.p[i].name));
    }
}

void vm_Enumerate(Vm *vm)
{
    Str *name = to_str(pop(vm));
    push_names(vm, get_variable(vm, name, NULL));
}

void vm_Enumerate2(Vm *vm)
{
    push_names(vm, pop(vm));
}

void vm_Delete(Vm *vm)
{
    Str *name = to_str(pop(vm));
    Value o = pop(vm);
    bool ok = false;
    if (o.t == V_OBJ)
        ok = props_del(&o.u.o->props, name);
    else if (o.t == V_CLIP && to_clip(o))
        ok = props_del(&to_clip(o)->vars, name);
    push(vm, v_bool(ok));
}

void vm_Delete2(Vm *vm)
{
    Str *name = to_str(pop(vm));
    bool ok = false;
    for (Obj *a = vm->act ? vm->act : vm->scope; a && !ok; a = a->u.act.parent)
        ok = props_del(&a->props, name);
    if (!ok && vm->target)
        ok = props_del(&vm->target->vars, name);
    push(vm, v_bool(ok));
}

/* ------------------------------------------------------------------ timeline */

static int frame_of(Clip *c, Value f)
{
    if (f.t == V_STR) {
        int l = clip_find_label(c, f.u.s);
        if (l)
            return l;
    }
    double d = to_num(f);
    return isnan(d) ? 0 : (int)d;
}

int vm_frame_of(Clip *c, Value f) { return frame_of(c, f); }

void vm_StopSounds(Vm *vm) { (void)vm; player_stop_sounds(); }
void vm_Play(Vm *vm) { if (vm->target) vm->target->playing = true; }
void vm_Stop(Vm *vm) { if (vm->target) vm->target->playing = false; }
void vm_NextFrame(Vm *vm) { if (vm->target) clip_goto(vm->target, vm->target->frame + 1, false); }
void vm_PrevFrame(Vm *vm) { if (vm->target) clip_goto(vm->target, vm->target->frame - 1, false); }
void vm_GotoFrame(Vm *vm, int frame) { if (vm->target) clip_goto(vm->target, frame + 1, false); }
void vm_ToggleQuality(Vm *vm) { (void)vm; }

void vm_GoToLabel(Vm *vm, int label)
{
    if (!vm->target)
        return;
    int f = clip_find_label(vm->target, g_str[label]);
    if (f)
        clip_goto(vm->target, f, false);
}

void vm_GotoFrame2(Vm *vm, bool play, int bias)
{
    Value f = pop(vm);
    Clip *c = vm->target;
    if (f.t == V_STR) {
        const char *colon = strrchr(f.u.s->s, ':');
        Str *fr = f.u.s;
        if (colon) {
            c = resolve_path(vm, str_intern(f.u.s->s, colon - f.u.s->s));
            fr = str_intern(colon + 1, strlen(colon + 1));
        }
        if (!c)
            return;
        int n = clip_find_label(c, fr);
        if (!n) {
            double d = to_num(v_str(fr));
            n = isnan(d) ? 0 : (int)d + bias;
        }
        if (n > 0)
            clip_goto(c, n, play);
        return;
    }
    if (!c)
        return;
    double d = to_num(f);
    if (!isnan(d))
        clip_goto(c, (int)d + bias, play);
}

void vm_SetTarget(Vm *vm, int path)
{
    Str *p = g_str[path];
    if (p->len == 0)
        vm->target = vm->orig;
    else {
        Clip *c = resolve_path(vm, p);
        vm->target = c ? c : vm->orig;
    }
}

void vm_SetTarget2(Vm *vm)
{
    Value t = pop(vm);
    if (t.t == V_STR && t.u.s->len == 0) {
        vm->target = vm->orig;
        return;
    }
    Clip *c = target_of(vm, t);
    vm->target = c ? c : vm->orig;
}

void vm_Call(Vm *vm)
{
    /* call(frame): run that frame's actions now */
    Value f = pop(vm);
    Clip *c = vm->target;
    if (!c || c->type != DO_SPRITE)
        return;
    int n = frame_of(c, f);
    if (n < 1 || n > c->nframes)
        return;
    const FlFrame *fr = &g_frames[c->spr->frame_first + n - 1];
    for (int i = 0; i < fr->act_count; i++) {
        Vm sub;
        memset(&sub, 0, sizeof sub);
        sub.thisv = v_clip(c);
        sub.target = sub.orig = c;
        g_scripts[g_frame_actions[fr->act_first + i]](&sub);
    }
}

void vm_TargetPath(Vm *vm)
{
    Value v = pop(vm);
    Clip *c = to_clip(v);
    push(vm, c ? v_str(clip_dot_path(c)) : v_undef());
}

void vm_CloneSprite(Vm *vm)
{
    int depth = (int)to_num(pop(vm));
    Str *name = to_str(pop(vm));
    Value src = pop(vm);
    Clip *c = target_of(vm, src);
    if (c)
        clip_duplicate(c, name, depth, NULL);
}

void vm_RemoveSprite(Vm *vm)
{
    Clip *c = target_of(vm, pop(vm));
    if (c && c->depth >= 0 && c->parent)
        clip_remove(c);
}

void vm_StartDrag(Vm *vm)
{
    pop(vm);
    pop(vm);
    if (to_bool(pop(vm))) {
        pop(vm); pop(vm); pop(vm); pop(vm);
    }
}

void vm_EndDrag(Vm *vm) { (void)vm; }

void vm_GetURL(Vm *vm, int url, int target)
{
    (void)vm;
    plat_log("getURL %s (%s): not on the 3DS", g_str[url]->s, g_str[target]->s);
}

void vm_GetURL2(Vm *vm)
{
    Value t = pop(vm);
    Value u = pop(vm);
    plat_log("getURL %s (%s): not on the 3DS", to_str(u)->s, to_str(t)->s);
}

/* ------------------------------------------------------------------ for native scripts */

/* what GetVariable, GetMember (a name), SetVariable, SetMember (a name),
 * Less2, Equals2 and Add2 do, for the hand-written scripts */
Value vm_get_var(Vm *vm, Str *name)
{
    /* an event script has no locals: a variable of its own clip is where
     * get_variable finds it first, unless the name is one it answers itself */
    if (!vm->act && !vm->scope && name->onclip && vm->target && vm->target->alive) {
        init_keys();
        if (name != k_this && name != k_root && name != k_level0 && name != k_global && name != k_arguments) {
            Value *v = props_get(&vm->target->vars, name);
            if (v)
                return *v;
        }
    }
    return get_variable(vm, name, NULL);
}
Value vm_get_mem(Value o, Str *name) { return member_get(o, name); }
int *vm_call_depth(void) { return &call_depth; }
void vm_set_var(Vm *vm, Str *name, Value v)
{
    /* the same for a variable the clip already has: set_variable would find
     * no local and set it on the clip */
    if (!vm->act && !vm->scope && name->onclip && name->pid < 0 && vm->target && !is_path(name)) {
        Value *lv = props_get(&vm->target->vars, name);
        if (lv) {
            *lv = v;
            return;
        }
    }
    set_variable(vm, name, v);
}
void vm_set_mem(Value o, Str *name, Value v) { member_set(o, name, v); }
Value vm_less(Value a, Value b) { return abstract_less(a, b); }
bool vm_eq(Value a, Value b) { return abstract_eq(a, b); }
Value vm_add2(Value a, Value b)
{
    a = to_prim(a);
    b = to_prim(b);
    if (a.t == V_STR || b.t == V_STR)
        return v_str(str_cat(to_str(a), to_str(b)));
    return v_num(to_num(a) + to_num(b));
}
/* obj.name(args) as CallMethod does it: n arguments, the rest undefined */
Value vm_method(Value o, Str *name, int n, const Value *a)
{
    Value args[MAXARGS];
    for (int i = 0; i < MAXARGS; i++)
        args[i] = i < n ? a[i] : v_undef();
    return vm_call_method(o, name, n, args);
}

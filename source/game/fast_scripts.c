/* fast_scripts.c: hand-written stand-ins for the sequel's hottest scripts.
 *
 * Each one does what its generated script (scripts.c) does: the same reads,
 * writes and calls, in the same order, with the same coercions. What changes
 * is the bookkeeping: a clip reference used many times (`_parent._parent`,
 * `_root.level`, `koopa`) is looked up once per run instead of at each use,
 * and no value goes through the VM stack. The generated script is the
 * reference: keep the two in step (tools/perf/ab.sh compares the game with
 * and without them, KOOPA_NONATIVE=1 on the host turns them off).
 *
 * fast_scripts_init registers them only when the movie is the one they were
 * written for: the scripts sit where expected and the strings they name are
 * the expected ones. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"

#define S(i) g_str[i]

static inline Value gv(Vm *vm, int s) { return vm_get_var(vm, S(s)); }
static inline Value gm(Value o, int s) { return vm_get_mem(o, S(s)); }
static inline void sv(Vm *vm, int s, Value v) { vm_set_var(vm, S(s), v); }
static inline void sm(Value o, int s, Value v) { vm_set_mem(o, S(s), v); }
static inline bool lt(Value a, Value b) { return to_bool(vm_less(a, b)); }
static inline Value sub(Value a, Value b) { return v_num(to_num(a) - to_num(b)); }

/* Math.abs(x), through the VM's own call (a script could replace Math.abs) */
static Value math_abs(Vm *vm, Value x)
{
    vm->stack[vm->sp++] = x;
    vm_callmethod_ngs(vm, 1, 34, 177); /* Math.abs */
    return vm->stack[--vm->sp];
}

/* obj.hitTest(arg) */
static inline bool hit_test(Value obj, Value arg) { return to_bool(vm_method(obj, S(306), 1, &arg)); }

/* The box of the script's own clip, for obj.hitTest(this) done many times in
 * one run: clip_hittest would compute it again each time, from the same
 * matrices and shapes. Only a call into game code (or a write) can change
 * those, so each one drops it. */
typedef struct {
    int state; /* 0 not known, 1 known, -1 no box */
    float b[4];
    /* in the same way, what n2338 reads again and again: _root.level, and
     * whether `enemy` is still the clip's own enemy() (0 not known) */
    bool level_ok;
    Value level;
    int ours;
} SelfBox;

static inline void box_drop(SelfBox *sb)
{
    sb->state = 0;
    sb->level_ok = false;
    sb->ours = 0;
}

/* obj.hitTest(self), as vm_call_method does it for a clip (its own hitTest
 * variable, if it has one, else the builtin: clip_hittest(obj, self)) */
static bool hit_self(Value obj, Value self, SelfBox *sb)
{
    if (obj.t == V_UNDEF || obj.t == V_NULL)
        return false; /* vm_call_method gives undefined */
    if (obj.t != V_CLIP)
        return hit_test(obj, self);
    Clip *c = to_clip(obj);
    if (!c)
        return false;
    Str *ht = S(306);
    Value *own = ht->onclip ? props_get(&c->vars, ht) : NULL;
    if (own && own->t == V_OBJ) {
        box_drop(sb);
        return hit_test(obj, self);
    }
    Clip *o = to_clip(self);
    if (!o)
        return false;
    float a[4];
    if (!clip_world_bounds(c, a))
        return false;
    if (sb->state == 0)
        sb->state = clip_world_bounds(o, sb->b) ? 1 : -1;
    if (sb->state < 0)
        return false;
    const float *b = sb->b;
    return a[0] <= b[2] && b[0] <= a[2] && a[1] <= b[3] && b[1] <= a[3];
}

/* enemy(e) (s2337, function 211), on the clip that defined it: reg1 this,
 * reg2 its _parent, reg3 e; no locals, no enclosing scope, so its names
 * resolve as the enterFrame script's do. Its heights are reg2._parent._y:
 * the platform's _parent._parent, as in the enterFrame script. */
static void enemy_body(Vm *vm, Value self, Value reg2, Value e, SelfBox *sb)
{
    if (!hit_self(gm(e, 579), self, sb)) /* e.foot.hitTest(this) */
        return;
    if (!lt(gm(e, 167), vm_add2(sub(gm(gm(reg2, 585), 167), gv(vm, 580)), v_num(15))))
        return;
    if (!lt(v_num(0), gm(gm(e, 249), 221))) /* e.hit.yspeed > 0 */
        return;
    sm(e, 167, sub(gm(gm(reg2, 585), 167), gv(vm, 580)));
    box_drop(sb);
    vm_method(gm(e, 249), S(41), 0, NULL); /* e.hit.floor() */
}

/* whether the `enemy` the script would call is still enemy() itself, made
 * by this clip's load script */
static bool enemy_is_ours(Vm *vm)
{
    Clip *t = vm->target;
    if (!t || !t->alive || vm->act || vm->scope)
        return false;
    Value *f = S(583)->onclip ? props_get(&t->vars, S(583)) : NULL;
    if (!f || f->t != V_OBJ || f->u.o->kind != OBJ_FUNC || f->u.o->u.fn.fi != 211 || f->u.o->u.fn.scope)
        return false;
    Clip *base = P.pool[f->u.o->u.fn.base_idx];
    return base == t && base->gen == f->u.o->u.fn.base_gen && t->parent;
}

/* ------------------------------------------------------------------
 * s2338: the smiling platforms' collisions (sprite 3431, depth 1,
 * enterFrame). On screen: the koopa lands on it, then each of
 * _root.level.enemy1..15 is passed to enemy() (s2337), then the mushroom,
 * the 1-up, the starman and the two fireballs.
 *
 * enemy(e) (s2337) begins `if (e.foot.hitTest(this))`: for an undefined
 * e, e.foot is undefined, the hitTest undefined, and the call does nothing
 * else. Those calls are skipped, and the others done here (enemy_body)
 * while `enemy` is still the function this clip made; else called. */
static Value level_of(Vm *vm, SelfBox *sb)
{
    if (!sb->level_ok) {
        sb->level = gm(gv(vm, 32), 184); /* _root.level */
        sb->level_ok = true;
    }
    return sb->level;
}

static void n2338(Vm *vm)
{
    if (to_bool(gm(gv(vm, 32), 180))) /* _root.gamepause */
        return;
    const Value par = gv(vm, 585);         /* _parent */
    const Value pp = gm(par, 585);         /* _parent._parent */
    const Value pp_par = gm(pp, 585);      /* _parent._parent._parent */
    Value c = vm_less(math_abs(vm, sub(gm(pp_par, 418), gm(pp, 171))), v_num(640)); /* xcam, _x */
    if (to_bool(c))
        c = vm_less(math_abs(vm, sub(gm(pp_par, 419), gm(pp, 167))), v_num(490)); /* ycam, _y */
    if (!to_bool(c))
        c = gm(par, 1159); /* nocull */
    if (!to_bool(c)) {
        sm(pp, 297, v_bool(false)); /* _visible */
        return;
    }
    sm(pp, 297, v_bool(true));
    const Value self = vm->thisv;
    const Value koopa = gv(vm, 587);
    SelfBox sb = {0};
    if (hit_self(gm(koopa, 249), self, &sb)) { /* koopa.hit */
        box_drop(&sb); /* what follows writes and calls */
        bool land = lt(gm(koopa, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(18))) ||
                    lt(gm(koopa, 589), sub(gm(pp, 167), gv(vm, 580))); /* _y, ysize, oldy */
        if (land && lt(sub(math_abs(vm, sub(gm(koopa, 171), gm(pp, 171))), gv(vm, 586)), v_num(10)) && /* xsize */
            lt(v_num(0), gm(koopa, 221))) {                                                          /* yspeed */
            Value st = gm(koopa, 591); /* statue */
            if (to_bool(st))
                st = gm(koopa, 188); /* air */
            Value k = koopa;
            if (to_bool(st)) {
                vm_callmethod_ngs(vm, 0, 32, 194); /* _root.groundshake() */
                vm->sp--;
                Value a = v_str(S(592)); /* "thwomp" */
                vm_method(gm(gv(vm, 32), 358), S(593), 1, &a); /* _root.usfxg.gotoAndPlay */
                k = gv(vm, 587); /* read again after game code, as the script does */
            }
            sm(k, 221, v_num(0));
            sm(gv(vm, 587), 188, v_bool(false));
            sm(gv(vm, 587), 167, sub(gm(pp, 167), gv(vm, 580)));
            sm(gm(pp, 249), 949, v_bool(true)); /* hit.stepping */
            if (vm_eq(gm(gv(vm, 587), 186), v_str(S(595)))) /* movement == "ladder" */
                sm(gv(vm, 587), 186, v_str(S(187)));       /* "standard" */
        }
    }
    /* _root.level, which the script reads at each use, is read again after
     * each write or call into game code (box_drop) */
#define LEVEL level_of(vm, &sb)
    static const short enemies[15] = {248, 252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265};
    for (int i = 0; i < 15; i++) {
        Value e = gm(LEVEL, enemies[i]);
        /* `enemy` is looked up at each call by the script: again here after
         * game code ran (floor() could replace it) */
        if (!sb.ours)
            sb.ours = enemy_is_ours(vm) ? 1 : -1;
        if (sb.ours > 0 && *vm_call_depth() <= 120) {
            if (e.t == V_UNDEF || e.t == V_NULL)
                continue; /* e.foot undefined: the hitTest fails */
            ++*vm_call_depth();
            enemy_body(vm, self, v_clip(vm->target->parent), e, &sb);
            --*vm_call_depth();
        } else {
            box_drop(&sb);
            vm->stack[vm->sp++] = e;
            vm_callfunc_ns(vm, 1, 583); /* enemy(e) */
            vm->sp--;
        }
    }
    /* the mushroom and the 1-up: stood on top */
    static const short riders[2] = {604, 605};
    for (int i = 0; i < 2; i++) {
        Value o = gm(LEVEL, riders[i]);
        if (hit_self(gm(o, 249), self, &sb) && lt(gm(o, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(15))) &&
            lt(v_num(0), gm(o, 221))) {
            sm(o, 221, v_num(0));
            sm(o, 167, sub(gm(pp, 167), gv(vm, 580)));
            box_drop(&sb);
        }
    }
    {
        Value o = gm(LEVEL, 606); /* starman */
        if (hit_self(gm(o, 249), self, &sb) && lt(gm(o, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(20)))) {
            vm_method(o, S(607), 0, NULL); /* bounce() */
            box_drop(&sb);
        }
    }
    static const short fireballs[2] = {608, 611};
    for (int i = 0; i < 2; i++) {
        Value o = gm(LEVEL, fireballs[i]);
        if (!hit_self(gm(o, 249), self, &sb) || !to_bool(gm(o, 609))) /* thrown */
            continue;
        if (lt(gm(o, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(7.5))) && lt(v_num(0), gm(o, 221))) {
            Value a = sub(gm(pp, 167), gv(vm, 580));
            vm_method(o, S(607), 1, &a); /* bounce(y) */
            box_drop(&sb);
        }
    }
}

/* ------------------------------------------------------------------
 * s3414: the falling platforms (sprite 4457, depth 5, enterFrame): stepped
 * on, they shake, fall, and come back. Runs for every one in the level,
 * every frame. */
/* the clip's own variables n3414 reads: kept between its reads, its own
 * writes go through to them, and anything else that runs (a write elsewhere,
 * a call) drops them all */
enum { V_FALL, V_TOUCH, V_FALLREADY, V_STEPPING, V_PULL, V_YSPEED, V_YMAX, V_ORIGX, V_ORIGY, V_N };
static const short own_names[V_N] = {285, 683, 1471, 949, 952, 221, 706, 707, 708};
typedef struct {
    Value v[V_N];
    bool ok[V_N];
} Own;

/* only for a live clip: a removed one's variables are not where reads look */
static inline bool own_keeps(Vm *vm) { return vm->target && vm->target->alive && !vm->act && !vm->scope; }

static Value og(Vm *vm, Own *o, int k)
{
    if (!o->ok[k]) {
        o->v[k] = gv(vm, own_names[k]);
        o->ok[k] = own_keeps(vm);
    }
    return o->v[k];
}

static void os(Vm *vm, Own *o, int k, Value v)
{
    sv(vm, own_names[k], v);
    /* now the variable of the clip (set_variable puts it there): read back as v */
    o->v[k] = v;
    o->ok[k] = own_keeps(vm);
}

static inline void own_drop(Own *o) { memset(o->ok, 0, sizeof o->ok); }

/* _parent.gotoAndStop(frame) when the parent already shows that frame: the
 * built-in only stops it (clip_goto returns before any change), so do just
 * that and say no game code ran; false means make the real call */
static bool goto_same(Value par, int frame)
{
    Clip *c = to_clip(par);
    if (!c || c->type != DO_SPRITE || c->nframes == 0)
        return false;
    Str *name = S(71);
    if (name->onclip && props_get(&c->vars, name)) /* its own gotoAndStop */
        return false;
    int t = frame < 1 ? 1 : frame > c->nframes ? c->nframes : frame;
    if (t != c->frame)
        return false;
    c->playing = false;
    return true;
}

static void n3414(Vm *vm)
{
    if (to_bool(gm(gv(vm, 32), 180))) /* _root.gamepause */
        return;
    Own o;
    own_drop(&o);
    const Value koopa = gv(vm, 587);
    const Value par = gv(vm, 585); /* _parent */
    if (lt(gm(koopa, 167), v_num(to_num(gm(par, 167)) - 10)) && hit_test(gm(koopa, 249), vm->thisv))
        os(vm, &o, V_STEPPING, v_bool(true));
    own_drop(&o); /* the hitTest could have been the game's own */
    if (to_bool(og(vm, &o, V_STEPPING))) {
        os(vm, &o, V_FALLREADY, vm_add2(og(vm, &o, V_FALLREADY), v_num(1))); /* fallready += 1 */
        os(vm, &o, V_PULL, v_bool(true));
    } else {
        os(vm, &o, V_FALLREADY, v_num(0));
    }
    os(vm, &o, V_STEPPING, v_bool(false));
    int frame = 0;
    if (!lt(v_num(-89), og(vm, &o, V_FALL))) /* !(fall > -89) */
        frame = 4;
    else if (lt(og(vm, &o, V_FALL), v_num(0)))
        frame = 5;
    else if (to_bool(og(vm, &o, V_TOUCH)))
        frame = 3;
    else if (lt(v_num(15), og(vm, &o, V_FALLREADY)))
        os(vm, &o, V_TOUCH, v_bool(true));
    else if (lt(v_num(0), og(vm, &o, V_FALLREADY)))
        frame = 2;
    else if (!to_bool(og(vm, &o, V_TOUCH)))
        frame = 1;
    Value koopa2 = koopa;
    if (frame && !goto_same(par, frame)) {
        Value a = v_num(frame);
        vm_method(par, S(71), 1, &a); /* _parent.gotoAndStop */
        own_drop(&o);
        koopa2 = gv(vm, 587);       /* read again after it, as the script does */
    }
    if (to_bool(og(vm, &o, V_TOUCH))) {
        os(vm, &o, V_FALL, v_num(to_num(og(vm, &o, V_FALL)) - 1));
        bool keep = false;
        if (to_bool(gm(koopa2, 188)))                       /* air */
            ;
        else if (!vm_eq(gm(koopa2, 186), v_str(S(187))))   /* movement != "standard" */
            ;
        else if (lt(vm_add2(vm_add2(gm(par, 171), v_num(to_num(gm(par, 181)) * 0.15)), v_num(10)), gm(koopa2, 171)))
            ;
        else if (lt(gm(koopa2, 171), v_num(to_num(gm(par, 171)) - to_num(gm(par, 181)) * 0.15 - 10)))
            ;
        else if (lt(gm(koopa2, 167), v_num(to_num(gm(par, 167)) - 15)))
            ;
        else
            keep = true;
        if (!keep)
            os(vm, &o, V_PULL, v_bool(false));
    }
    if (vm_eq(og(vm, &o, V_FALL), v_num(-90))) {
        Value ox = og(vm, &o, V_ORIGX);
        sm(par, 1435, ox); /* _parent.x = origx (sic: x, not _x) */
        own_drop(&o);
        sm(par, 167, og(vm, &o, V_ORIGY)); /* _parent._y = origy */
        own_drop(&o);
        os(vm, &o, V_YSPEED, v_num(0));
        return;
    }
    if (vm_eq(og(vm, &o, V_FALL), v_num(-100))) {
        os(vm, &o, V_FALL, v_num(15));
        os(vm, &o, V_TOUCH, v_bool(false));
        return;
    }
    if (lt(v_num(0), og(vm, &o, V_FALL)) || !lt(v_num(-90), og(vm, &o, V_FALL)))
        return;
    os(vm, &o, V_YSPEED, vm_add2(og(vm, &o, V_YSPEED), v_num(1))); /* yspeed += 1 */
    if (lt(og(vm, &o, V_YMAX), og(vm, &o, V_YSPEED)))               /* yspeed > ymax */
        os(vm, &o, V_YSPEED, og(vm, &o, V_YMAX));
    sm(par, 167, vm_add2(gm(par, 167), og(vm, &o, V_YSPEED)));
    own_drop(&o);
    if (to_bool(og(vm, &o, V_PULL)))
        sm(koopa2, 167, vm_add2(gm(koopa2, 167), og(vm, &o, V_YSPEED)));
}

/* ------------------------------------------------------------------
 * s7091: a raindrop (sprite 7587, depth 1, enterFrame): falls by its
 * scrollscale, follows the level sideways, wraps at 400 px, and is made
 * anew (newflake) below 450. The rain is only scenery: one drop in four
 * (by a fixed hash of its clip) is kept hidden and still, to spare the
 * Old 3DS; the rest do what the script does. */
static bool drop_skipped(const Clip *c)
{
#ifdef KOOPA_HOST
    static int all = -1;
    if (all < 0)
        all = getenv("KOOPA_RAINALL") != NULL; /* every drop, for the A/B */
    if (all)
        return false;
#endif
    return ((c->idx * 2654435761u) >> 30) == 0;
}

static void n7091(Vm *vm)
{
    if (to_bool(gm(gv(vm, 32), 180))) /* _root.gamepause */
        return;
    Clip *self = vm->target;
    if (self && drop_skipped(self)) {
        clip_set_prop(self, 7, v_bool(false)); /* _visible */
        return;
    }
    if (to_bool(gv(vm, 2223))) { /* delay: wait hidden */
        sv(vm, 2223, v_num(to_num(gv(vm, 2223)) - 1));
        if (self)
            clip_set_prop(self, 7, v_bool(false));
        return;
    }
    Value par = gv(vm, 585);
    sm(par, 167, vm_add2(gm(par, 167), v_num(to_num(gv(vm, 2220)) * 25))); /* _y += scrollscale*25 */
    if (lt(v_num(450), gm(gv(vm, 585), 167))) {
        vm_callfunc_ns(vm, 0, 2224); /* newflake() */
        vm->sp--;
    }
    par = gv(vm, 585);
    sm(par, 171, vm_add2(v_num(to_num(gm(gm(gv(vm, 32), 184), 171)) * to_num(gv(vm, 2220))), gv(vm, 2222))); /* level._x*scrollscale + xoffset */
    while (lt(v_num(400), gm(gv(vm, 585), 171)))
        sm(gv(vm, 585), 171, v_num(to_num(gm(gv(vm, 585), 171)) - 400));
    while (lt(gm(gv(vm, 585), 171), v_num(-0.0)))
        sm(gv(vm, 585), 171, vm_add2(gm(gv(vm, 585), 171), v_num(400)));
    if (self)
        clip_set_prop(self, 7, v_bool(true));
}

/* ------------------------------------------------------------------
 * s7096: a bubble (sprite 7592, depth 1, enterFrame), 55 of them in the
 * underwater levels: rises by 1.4*Math.exp(scale/100), keeps up with the
 * level's scrolling (slower the smaller it is), wraps at 400 px up and 550
 * across, and is made anew (newflake) when it leaves the top. Every read,
 * write and call is the script's, in its order, but for what nothing in
 * between can change: _root.level, read once (again after newflake), and
 * Math.exp(scale/100), when it is the builtin, worked out once (again after
 * newflake, which picks a new scale). They are only scenery: as with the
 * rain, one in four (the same fixed hash) is kept hidden and still. */
static bool math_is_builtin(Vm *vm, int name, Value *math)
{
    Value o = gv(vm, 34); /* Math */
    if (o.t != V_OBJ || o.u.o->kind != OBJ_MATH)
        return false;
    for (Obj *p = o.u.o; p; p = p->proto) {
        if (props_get(&p->props, S(name))) /* a script's own Math.name */
            return false;
        if (p->proto == p)
            break;
    }
    *math = o;
    return true;
}

/* Math.exp(scale/100, 2), as the script calls it */
static double bubble_exp(Vm *vm, bool builtin, Value math)
{
    Value args[2] = {v_num(to_num(gv(vm, 756)) / 100), v_num(2)}; /* scale */
    if (builtin) {
        bool handled = false;
        return to_num(builtin_call(S(2221)->bid, math, 2, args, &handled));
    }
    vm->stack[vm->sp++] = args[1];
    vm->stack[vm->sp++] = args[0];
    vm_callmethod_ngs(vm, 2, 34, 2221); /* Math.exp */
    return to_num(vm->stack[--vm->sp]);
}

static void n7096(Vm *vm)
{
    Clip *self = vm->target;
    if (self && drop_skipped(self)) { /* one bubble in four stays hidden and still, as the rain */
        clip_set_prop(self, 7, v_bool(false)); /* _visible */
        return;
    }
    Value math = v_undef();
    bool builtin = math_is_builtin(vm, 2221, &math);
    Value par = gv(vm, 585);
    Value root = gv(vm, 32);
    Value py = gm(par, 167);
    double e = bubble_exp(vm, builtin, math);
    sm(par, 167, v_num(to_num(py) - e * 1.4)); /* _y -= exp*1.4 */
    py = gm(par, 167);
    Value level = gm(root, 184); /* _root.level: only a call could change it */
    double d = to_num(gm(level, 167)) - to_num(gv(vm, 2228)); /* level._y - oldlevely */
    if (!builtin) /* the builtin's answer is the same: scale is unchanged */
        e = bubble_exp(vm, builtin, math);
    sm(par, 167, vm_add2(py, v_num(d * e / 2)));
    bool called = !builtin;
    if (lt(gm(par, 167), v_num(-400))) {
        sm(par, 167, v_num(0));
        vm_callfunc_ns(vm, 0, 2224); /* newflake() */
        vm->sp--;
        par = gv(vm, 585);
        root = gv(vm, 32);
        level = gm(root, 184);
        called = true;
    } else if (lt(v_num(0), gm(par, 167))) {
        sm(par, 167, v_num(to_num(gm(par, 167)) - 400));
    }
    Value basex = gv(vm, 2226);
    double lx = to_num(gm(level, 171));
    if (called) /* newflake picks a new scale */
        e = bubble_exp(vm, builtin, math);
    sm(par, 171, vm_add2(basex, v_num(lx * e / 2))); /* basex + level._x*exp/2 */
    Value hx = gm(par, 171);
    sv(vm, 620, hx);                                                    /* holdx = _parent._x */
    if (to_bool(gm(level, 1614)) && lt(gv(vm, 620), v_num(-500)))       /* level.bubblecut && holdx < -500 */
        sm(par, 397, v_num(0));                                         /* _alpha = 0 */
    while (lt(v_num(550), gm(par, 171)))
        sm(par, 171, v_num(to_num(gm(par, 171)) - 550));
    while (lt(gm(par, 171), v_num(-0.0)))
        sm(par, 171, vm_add2(gm(par, 171), v_num(550)));
    sv(vm, 2228, gm(level, 167)); /* oldlevely = _root.level._y */
}

/* ------------------------------------------------------------------
 * s7108: a snowflake (sprite 7600, depth 1, enterFrame), in the snow
 * levels: its own _xscale swings between 90 and -90 (the flake turning),
 * it spins by plusrot, falls by Math.exp(scale/100), keeps up with the
 * level sideways, wraps at 550 across, and is made anew (newflake) below
 * 400. The script's reads, writes and calls in its order, but for what
 * nothing in between can change, as in n7096; and one flake in four is kept
 * hidden and still, as the rain. */
static void n7108(Vm *vm)
{
    Clip *self = vm->target;
    if (self && drop_skipped(self)) {
        clip_set_prop(self, 7, v_bool(false)); /* _visible */
        return;
    }
    Value v;
    if (to_bool(gv(vm, 2227))) { /* scaleout: _xscale += plusscale until 90 */
        v = v_undef();
        if (self)
            clip_get_prop(self, 2, &v);
        v = vm_add2(v, gv(vm, 2225));
        if (self)
            clip_set_prop(self, 2, v);
        v = v_undef();
        if (self)
            clip_get_prop(self, 2, &v);
        if (!lt(v, v_num(90)))
            sv(vm, 2227, v_bool(false));
    } else { /* _xscale -= plusscale until -90 */
        v = v_undef();
        if (self)
            clip_get_prop(self, 2, &v);
        v = sub(v, gv(vm, 2225));
        if (self)
            clip_set_prop(self, 2, v);
        v = v_undef();
        if (self)
            clip_get_prop(self, 2, &v);
        if (!lt(v_num(-90), v))
            sv(vm, 2227, v_bool(true));
    }
    v = v_undef();
    if (self)
        clip_get_prop(self, 10, &v);
    v = vm_add2(v, gv(vm, 1419)); /* _rotation += plusrot */
    if (self)
        clip_set_prop(self, 10, v);
    Value math = v_undef();
    bool builtin = math_is_builtin(vm, 2221, &math);
    Value par = gv(vm, 585);
    Value py = gm(par, 167);
    double e = bubble_exp(vm, builtin, math);
    sm(par, 167, vm_add2(py, v_num(e))); /* _parent._y += exp */
    bool called = !builtin;
    if (lt(v_num(400), gm(par, 167))) {
        sm(par, 167, v_num(0));
        vm_callfunc_ns(vm, 0, 2224); /* newflake() */
        vm->sp--;
        par = gv(vm, 585);
        called = true;
    }
    Value basex = gv(vm, 2226);
    double lx = to_num(gm(gm(gv(vm, 32), 184), 171)); /* _root.level._x */
    if (called) /* newflake picks a new scale */
        e = bubble_exp(vm, builtin, math);
    sm(par, 171, vm_add2(basex, v_num(lx * e / 2))); /* basex + level._x*exp/2 */
    while (lt(v_num(550), gm(par, 171)))
        sm(par, 171, v_num(to_num(gm(par, 171)) - 550));
    while (lt(gm(par, 171), v_num(-0.0)))
        sm(par, 171, vm_add2(gm(par, 171), v_num(550)));
}

/* ------------------------------------------------------------------
 * The blocks' enemy(e) calls (fast_gen.c): a block calls enemy() for each
 * of 15 enemy slots every frame, and most calls do nothing: the enemy isn't
 * there, or is far away. When the function is still the one the block made
 * (s208 or s218), its first test is done here, as it does it; if that test
 * fails, the call would have changed nothing and returned undefined, so it
 * is not made. Returns true when it stood in for the call (the argument
 * replaced by the undefined result, as the call leaves it). */
#ifdef KOOPA_HOST
int fg_checking = -1; /* KOOPA_FGCHECK: make the call anyway, and see that it did nothing */
int fg_passed, fg_pending;
long fg_skips, fg_wrong;
/* after the call fg_enemy let through to be checked */
void fg_after(void)
{
    if (fg_pending && fg_passed)
        fg_wrong++;
    fg_pending = 0;
}
__attribute__((destructor)) static void fg_report(void)
{
    if (fg_checking > 0)
        fprintf(stderr, "fgcheck enemy: %ld calls it would skip, %ld of them did something\n", fg_skips, fg_wrong);
}
#endif

static bool math_abs_is_builtin(Vm *vm, Value *math)
{
    Value o = gv(vm, 34); /* Math */
    if (o.t != V_OBJ || o.u.o->kind != OBJ_MATH)
        return false;
    for (Obj *p = o.u.o; p; p = p->proto) {
        if (props_get(&p->props, S(177))) /* a script's own Math.abs */
            return false;
        if (p->proto == p)
            break;
    }
    *math = o;
    return true;
}

/* Math.abs(x), as vm_callmethod_ngs calls the builtin */
static Value builtin_abs(Value math, Value x)
{
    bool handled = false;
    return builtin_call(S(177)->bid, math, 1, &x, &handled);
}

static bool enemy_noop(Vm *vm, int script, Value e)
{
    Clip *t = vm->target;
    if (!t || !t->alive || vm->act || vm->scope || *vm_call_depth() > 120)
        return false;
    Value *f = S(583)->onclip ? props_get(&t->vars, S(583)) : NULL;
    if (!f || f->t != V_OBJ || f->u.o->kind != OBJ_FUNC || f->u.o->u.fn.scope)
        return false;
    const FlFunc *fi = &g_funcs[f->u.o->u.fn.fi];
    if (fi->script != script || !fi->df2 || fi->flags != 0xA9 || fi->nparams < 1 || g_params[fi->param_first].reg != 3)
        return false;
    Clip *base = P.pool[f->u.o->u.fn.base_idx];
    if (base != t || base->gen != f->u.o->u.fn.base_gen)
        return false;
    Value reg2 = t->parent ? v_clip(t->parent) : v_undef();  /* reg2: _parent */
    if (script == 208 || script == 3332) {
        /* Math.abs(reg2._x - e._x) < reg2._xscale*0.15 + 60 && (the same in y);
         * s3332, the ice block's enemy(), is s208 without its last step */
        Value math;
        if (!math_abs_is_builtin(vm, &math))
            return false;
        Value dx = builtin_abs(math, v_num(to_num(gm(reg2, 171)) - to_num(gm(e, 171))));
        Value lx = vm_add2(v_num(to_num(gm(reg2, 181)) * 0.15), v_num(60));
        if (!lt(dx, lx))
            return true;
        Value dy = builtin_abs(math, v_num(to_num(gm(reg2, 167)) - to_num(gm(e, 167))));
        Value ly = vm_add2(v_num(to_num(gm(reg2, 183)) * 0.15), v_num(60));
        return !lt(dy, ly);
    }
    if (script == 218) {
        /* e.foot.hitTest(this) */
        Value foot = gm(e, 579);
        if (foot.t == V_UNDEF || foot.t == V_NULL)
            return true;
        if (foot.t != V_CLIP)
            return false;
        Clip *c = to_clip(foot);
        if (!c)
            return true;
        Value *own = S(306)->onclip ? props_get(&c->vars, S(306)) : NULL;
        if (own && own->t == V_OBJ)
            return false;
        return !clip_hittest(c, t); /* reg1, this, is the block */
    }
    return false;
}

bool fg_enemy(Vm *vm, int script)
{
    if (vm->sp < 1 || vm->sp >= VM_STACK)
        return false;
    if (!enemy_noop(vm, script, vm->stack[vm->sp - 1]))
        return false;
#ifdef KOOPA_HOST
    if (fg_checking < 0)
        fg_checking = getenv("KOOPA_FGCHECK") != NULL;
    if (fg_checking) {
        fg_passed = 0;
        fg_pending = 1;
        fg_skips++;
        return false; /* make the call: fast_gen.c's copy sets fg_passed past its first test */
    }
#endif
    vm->stack[vm->sp - 1] = v_undef();
    return true;
}

/* ------------------------------------------------------------------ registration */

/* the strings the stand-ins name, by index, as this movie's table has them */
static const struct {
    short i;
    const char *s;
} names[] = {
    {32, "_root"}, {34, "Math"}, {71, "gotoAndStop"}, {167, "_y"}, {171, "_x"}, {177, "abs"}, {180, "gamepause"},
    {181, "_xscale"}, {183, "_yscale"}, {184, "level"}, {186, "movement"}, {187, "standard"}, {188, "air"}, {194, "groundshake"},
    {221, "yspeed"}, {248, "enemy1"}, {252, "enemy2"}, {253, "enemy3"}, {254, "enemy4"}, {255, "enemy5"},
    {256, "enemy6"}, {257, "enemy7"}, {258, "enemy8"}, {259, "enemy9"}, {260, "enemy10"}, {261, "enemy11"},
    {262, "enemy12"}, {263, "enemy13"}, {264, "enemy14"}, {265, "enemy15"}, {249, "hit"}, {285, "fall"},
    {297, "_visible"}, {306, "hitTest"}, {358, "usfxg"}, {418, "xcam"}, {419, "ycam"}, {580, "ysize"},
    {583, "enemy"}, {579, "foot"}, {41, "floor"}, {584, "guy"}, {585, "_parent"}, {586, "xsize"}, {587, "koopa"}, {589, "oldy"}, {591, "statue"},
    {592, "thwomp"}, {593, "gotoAndPlay"}, {595, "ladder"}, {604, "mushroom"}, {605, "up1"}, {606, "starman"},
    {607, "bounce"}, {608, "fireball1"}, {609, "thrown"}, {611, "fireball2"}, {683, "touch"}, {706, "ymax"},
    {707, "origx"}, {708, "origy"}, {949, "stepping"}, {952, "pull"}, {1159, "nocull"}, {1435, "x"},
    {1471, "fallready"}, {2220, "scrollscale"}, {2222, "xoffset"}, {2223, "delay"}, {2224, "newflake"},
    {756, "scale"}, {2221, "exp"}, {2226, "basex"}, {2228, "oldlevely"}, {620, "holdx"}, {1614, "bubblecut"}, {397, "_alpha"},
    {2225, "plusscale"}, {2227, "scaleout"}, {1419, "plusrot"},
};

/* whether sprite `ch`'s first frame places a clip at `depth` whose events
 * run script `load` on load and `enter` on enterFrame */
static bool placed_with(int ch, int depth, int load, int enter)
{
    if (ch <= 0 || ch >= g_nchars || g_chars[ch].kind != CH_SPRITE)
        return false;
    const FlSprite *sp = &g_sprites[g_chars[ch].idx];
    if (!sp->nframes)
        return false;
    const FlFrame *f = &g_frames[sp->frame_first];
    const uint8_t *p = g_opstream + f->op_off;
    for (uint32_t i = 0; i < f->op_count; i++) {
        FlOp op;
        p = op_decode(p, &op);
        if (op.depth != depth || op.type != OP_PLACE)
            continue;
        bool has_load = false, has_enter = false;
        for (int e = 0; e < op.ev_count; e++) {
            const FlEvent *ev = &g_events[op.ev_first + e];
            has_load |= ev->script == load && (ev->mask & EV_LOAD);
            has_enter |= ev->script == enter && (ev->mask & EV_ENTERFRAME);
        }
        return has_load && has_enter;
    }
    return false;
}

/* tools/fastgen.py's copies (source/gen/fast_gen.c) */
struct FgEntry {
    int script;
    FlScript fn;
};
extern const struct FgEntry g_fg[];
extern const int g_nfg;

static bool is_func_body(int script, int name)
{
    for (int i = 0; i < g_nfuncs; i++)
        if (g_funcs[i].script == script)
            return g_funcs[i].name == name;
    return false;
}

void fast_scripts_init(void)
{
#ifdef KOOPA_HOST
    if (getenv("KOOPA_NONATIVE"))
        return;
#endif
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (names[i].i >= g_nstrings || strcmp(g_str[names[i].i]->s, names[i].s)) {
            plat_log("fast scripts off: string %d is not %s", names[i].i, names[i].s);
            return;
        }
    /* enemy(): DefineFunction2, this in reg1, _parent in reg2, e in reg3 */
    const FlFunc *fe = 211 < g_nfuncs ? &g_funcs[211] : NULL;
    if (!fe || fe->script != 2337 || !fe->df2 || fe->flags != 0xA9 || fe->nparams != 1 ||
        g_params[fe->param_first].reg != 3 || g_params[fe->param_first].name != 584) {
        plat_log("fast scripts off: enemy() is not function 211");
        return;
    }
    if (placed_with(3431, 1, 2336, 2338))
        vm_set_native(2338, n2338);
    else
        plat_log("fast scripts: s2338 not where expected");
    /* the blocks (sprites 22 and 50) and the enemy() each defines */
    bool blocks = placed_with(22, 1, 207, 209) && placed_with(50, 1, 217, 219) && is_func_body(208, 583) &&
                  is_func_body(218, 583);
    /* and the ice block (sprite 4387) */
    bool ice = placed_with(4387, 1, 3331, 3333) && is_func_body(3332, 583);
    if (!blocks)
        plat_log("fast scripts: the blocks' scripts are not where expected");
    if (!ice)
        plat_log("fast scripts: the ice block's scripts are not where expected");
    for (int i = 0; i < g_nfg; i++)
        if (g_fg[i].script >= 3332 ? ice : blocks)
            vm_set_native(g_fg[i].script, g_fg[i].fn);
    if (placed_with(7587, 1, 7089, 7091))
        vm_set_native(7091, n7091);
    else
        plat_log("fast scripts: s7091 not where expected");
    if (placed_with(7592, 1, 7094, 7096))
        vm_set_native(7096, n7096);
    else
        plat_log("fast scripts: s7096 not where expected");
    if (placed_with(7600, 1, 7106, 7108))
        vm_set_native(7108, n7108);
    else
        plat_log("fast scripts: s7108 not where expected");
    if (placed_with(4457, 5, 3412, 3414))
        vm_set_native(3414, n3414);
    else
        plat_log("fast scripts: s3414 not where expected");
}

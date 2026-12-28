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

/* ------------------------------------------------------------------
 * s2338: the smiling platforms' collisions (sprite 3431, depth 1,
 * enterFrame). On screen: the koopa lands on it, then each of
 * _root.level.enemy1..15 is passed to enemy() (s2337), then the mushroom,
 * the 1-up, the starman and the two fireballs.
 *
 * enemy(e) begins `if (this.hitTest(e.foot))`: for an e that is neither a
 * clip nor an object, e.foot is undefined, the hitTest undefined, and the
 * call does nothing else. Those calls (most of the 15, most frames) are
 * skipped; the others are made as the script makes them. */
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
    if (hit_test(gm(koopa, 249), self)) { /* koopa.hit */
        bool land = lt(gm(koopa, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(18))) ||
                    lt(gm(koopa, 589), sub(gm(pp, 167), gv(vm, 580))); /* _y, ysize, oldy */
        if (land && lt(sub(math_abs(vm, sub(gm(koopa, 171), gm(pp, 171))), gv(vm, 586)), v_num(10)) && /* xsize */
            lt(v_num(0), gm(koopa, 221))) {                                                          /* yspeed */
            Value st = gm(koopa, 591); /* statue */
            if (to_bool(st))
                st = gm(koopa, 188); /* air */
            if (to_bool(st)) {
                vm_callmethod_ngs(vm, 0, 32, 194); /* _root.groundshake() */
                vm->sp--;
                Value a = v_str(S(592)); /* "thwomp" */
                vm_method(gm(gv(vm, 32), 358), S(593), 1, &a); /* _root.usfxg.gotoAndPlay */
            }
            sm(koopa, 221, v_num(0));
            sm(koopa, 188, v_bool(false));
            sm(koopa, 167, sub(gm(pp, 167), gv(vm, 580)));
            sm(gm(pp, 249), 949, v_bool(true)); /* hit.stepping */
            if (vm_eq(gm(koopa, 186), v_str(S(595)))) /* movement == "ladder" */
                sm(koopa, 186, v_str(S(187)));       /* "standard" */
        }
    }
    const Value level = gm(gv(vm, 32), 184); /* _root.level */
    static const short enemies[15] = {248, 252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265};
    for (int i = 0; i < 15; i++) {
        Value e = gm(level, enemies[i]);
        if (e.t != V_CLIP && e.t != V_OBJ)
            continue;
        vm->stack[vm->sp++] = e;
        vm_callfunc_ns(vm, 1, 583); /* enemy(e) */
        vm->sp--;
    }
    /* the mushroom and the 1-up: stood on top */
    static const short riders[2] = {604, 605};
    for (int i = 0; i < 2; i++) {
        Value o = gm(level, riders[i]);
        if (hit_test(gm(o, 249), self) && lt(gm(o, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(15))) &&
            lt(v_num(0), gm(o, 221))) {
            sm(o, 221, v_num(0));
            sm(o, 167, sub(gm(pp, 167), gv(vm, 580)));
        }
    }
    {
        Value o = gm(level, 606); /* starman */
        if (hit_test(gm(o, 249), self) && lt(gm(o, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(20))))
            vm_method(o, S(607), 0, NULL); /* bounce() */
    }
    static const short fireballs[2] = {608, 611};
    for (int i = 0; i < 2; i++) {
        Value o = gm(level, fireballs[i]);
        if (!hit_test(gm(o, 249), self) || !to_bool(gm(o, 609))) /* thrown */
            continue;
        if (lt(gm(o, 167), vm_add2(sub(gm(pp, 167), gv(vm, 580)), v_num(7.5))) && lt(v_num(0), gm(o, 221))) {
            Value a = sub(gm(pp, 167), gv(vm, 580));
            vm_method(o, S(607), 1, &a); /* bounce(y) */
        }
    }
}

/* ------------------------------------------------------------------
 * s3414: the falling platforms (sprite 4457, depth 5, enterFrame): stepped
 * on, they shake, fall, and come back. Runs for every one in the level,
 * every frame. */
static void n3414(Vm *vm)
{
    if (to_bool(gm(gv(vm, 32), 180))) /* _root.gamepause */
        return;
    const Value koopa = gv(vm, 587);
    const Value par = gv(vm, 585); /* _parent */
    if (lt(gm(koopa, 167), v_num(to_num(gm(par, 167)) - 10)) && hit_test(gm(koopa, 249), vm->thisv))
        sv(vm, 949, v_bool(true)); /* stepping */
    if (to_bool(gv(vm, 949))) {
        sv(vm, 1471, vm_add2(gv(vm, 1471), v_num(1))); /* fallready += 1 */
        sv(vm, 952, v_bool(true));                     /* pull */
    } else {
        sv(vm, 1471, v_num(0));
    }
    sv(vm, 949, v_bool(false));
    int frame = 0;
    if (!lt(v_num(-89), gv(vm, 285))) /* !(fall > -89) */
        frame = 4;
    else if (lt(gv(vm, 285), v_num(0)))
        frame = 5;
    else if (to_bool(gv(vm, 683))) /* touch */
        frame = 3;
    else if (lt(v_num(15), gv(vm, 1471)))
        sv(vm, 683, v_bool(true));
    else if (lt(v_num(0), gv(vm, 1471)))
        frame = 2;
    else if (!to_bool(gv(vm, 683)))
        frame = 1;
    if (frame) {
        Value a = v_num(frame);
        vm_method(par, S(71), 1, &a); /* _parent.gotoAndStop */
    }
    if (to_bool(gv(vm, 683))) {
        sv(vm, 285, v_num(to_num(gv(vm, 285)) - 1));
        bool keep = false;
        if (to_bool(gm(koopa, 188)))                       /* air */
            ;
        else if (!vm_eq(gm(koopa, 186), v_str(S(187))))   /* movement != "standard" */
            ;
        else if (lt(vm_add2(vm_add2(gm(par, 171), v_num(to_num(gm(par, 181)) * 0.15)), v_num(10)), gm(koopa, 171)))
            ;
        else if (lt(gm(koopa, 171), v_num(to_num(gm(par, 171)) - to_num(gm(par, 181)) * 0.15 - 10)))
            ;
        else if (lt(gm(koopa, 167), v_num(to_num(gm(par, 167)) - 15)))
            ;
        else
            keep = true;
        if (!keep)
            sv(vm, 952, v_bool(false)); /* pull */
    }
    if (vm_eq(gv(vm, 285), v_num(-90))) {
        sm(par, 1435, gv(vm, 707)); /* _parent.x = origx (sic: x, not _x) */
        sm(par, 167, gv(vm, 708));  /* _parent._y = origy */
        sv(vm, 221, v_num(0));
        return;
    }
    if (vm_eq(gv(vm, 285), v_num(-100))) {
        sv(vm, 285, v_num(15));
        sv(vm, 683, v_bool(false));
        return;
    }
    if (lt(v_num(0), gv(vm, 285)) || !lt(v_num(-90), gv(vm, 285)))
        return;
    sv(vm, 221, vm_add2(gv(vm, 221), v_num(1))); /* yspeed += 1 */
    if (lt(gv(vm, 706), gv(vm, 221)))             /* yspeed > ymax */
        sv(vm, 221, gv(vm, 706));
    sm(par, 167, vm_add2(gm(par, 167), gv(vm, 221)));
    if (to_bool(gv(vm, 952)))
        sm(koopa, 167, vm_add2(gm(koopa, 167), gv(vm, 221)));
}

/* ------------------------------------------------------------------ registration */

/* the strings the stand-ins name, by index, as this movie's table has them */
static const struct {
    short i;
    const char *s;
} names[] = {
    {32, "_root"}, {34, "Math"}, {71, "gotoAndStop"}, {167, "_y"}, {171, "_x"}, {177, "abs"}, {180, "gamepause"},
    {181, "_xscale"}, {184, "level"}, {186, "movement"}, {187, "standard"}, {188, "air"}, {194, "groundshake"},
    {221, "yspeed"}, {248, "enemy1"}, {252, "enemy2"}, {253, "enemy3"}, {254, "enemy4"}, {255, "enemy5"},
    {256, "enemy6"}, {257, "enemy7"}, {258, "enemy8"}, {259, "enemy9"}, {260, "enemy10"}, {261, "enemy11"},
    {262, "enemy12"}, {263, "enemy13"}, {264, "enemy14"}, {265, "enemy15"}, {249, "hit"}, {285, "fall"},
    {297, "_visible"}, {306, "hitTest"}, {358, "usfxg"}, {418, "xcam"}, {419, "ycam"}, {580, "ysize"},
    {583, "enemy"}, {585, "_parent"}, {586, "xsize"}, {587, "koopa"}, {589, "oldy"}, {591, "statue"},
    {592, "thwomp"}, {593, "gotoAndPlay"}, {595, "ladder"}, {604, "mushroom"}, {605, "up1"}, {606, "starman"},
    {607, "bounce"}, {608, "fireball1"}, {609, "thrown"}, {611, "fireball2"}, {683, "touch"}, {706, "ymax"},
    {707, "origx"}, {708, "origy"}, {949, "stepping"}, {952, "pull"}, {1159, "nocull"}, {1435, "x"},
    {1471, "fallready"},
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
    if (placed_with(3431, 1, 2336, 2338))
        vm_set_native(2338, n2338);
    else
        plat_log("fast scripts: s2338 not where expected");
    if (placed_with(4457, 5, 3412, 3414))
        vm_set_native(3414, n3414);
    else
        plat_log("fast scripts: s3414 not where expected");
}

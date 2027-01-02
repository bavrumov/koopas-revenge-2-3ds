/* fast_gen.c: made by tools/fastgen.py from scripts.c; do not edit.
 * The scripts below with repeated reads reused while nothing changed
 * (see the tool). */
#include "../runtime/flash.h"

/* the reuse bookkeeping: a slot is good while its stamp is the epoch */
#define FG_DECL(n) Value cv[n]; unsigned st[n] = {0}; unsigned ep = 1
#define FG_KEEP(k) do { if (sp0 < VM_STACK) { cv[k] = vm->stack[vm->sp - 1]; st[k] = ep; } } while (0)
#define FG_VAR(k, s) do { if (st[k] == ep && vm->sp < VM_STACK) vm->stack[vm->sp++] = cv[k]; else { int sp0 = vm->sp; vm_getvar_s(vm, s); FG_KEEP(k); } } while (0)
#define FG_VM(k, a, b) do { if (st[k] == ep && vm->sp < VM_STACK) vm->stack[vm->sp++] = cv[k]; else { int sp0 = vm->sp; vm_getvm_ss(vm, a, b); FG_KEEP(k); } } while (0)
#define FG_DROP() (ep++)
bool fg_enemy(Vm *vm, int script);
#ifdef KOOPA_HOST
extern int fg_passed;
void fg_after(void);
#define FG_PASSED() (fg_passed = 1)
#define FG_AFTER() fg_after()
#else
#define FG_PASSED() ((void)0)
#define FG_AFTER() ((void)0)
#endif

/* sprite 22 frame 1 depth 1 load / function enemy */
/* from s208 (87e8fb1f90ec) */
void fg208(Vm *vm)
{
    FG_DECL(1);
    vm_getmem_rs(vm, 2, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    vm_getmem_rs(vm, 2, 181); /* _xscale */
    vm_Multiply_n(vm, 0.15);
    vm_Add2_n(vm, 60.0);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L132;
    vm_getmem_rs(vm, 2, 167); /* _y */
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    vm_getmem_rs(vm, 2, 183); /* _yscale */
    vm_Multiply_n(vm, 0.15);
    vm_Add2_n(vm, 60.0);
    vm_Less2(vm);
L132:;
    if (!vm_pop_bool(vm)) goto L322;
    FG_PASSED();
    vm_push_reg(vm, 1);
    vm_push_num(vm, 1.0);
    vm_getmem_rs(vm, 3, 579); /* foot */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L322;
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto L1cc;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 221); /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L1c7;
    vm_push_reg(vm, 3);
    vm_push_str(vm, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 41)) FG_DROP(); /* floor */
    vm_Pop(vm);
L1c7:;
    goto L322;
L1cc:;
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 15.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L210;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 221); /* yspeed */
    vm_Less2_n(vm, 0.0);
L210:;
    if (!vm_pop_bool(vm)) goto L250;
    vm_push_reg(vm, 3);
    vm_push_str(vm, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    goto L322;
L250:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 290); /* direct */
    vm_Equals2_n(vm, 1.0);
    if (!vm_and_b(vm)) goto L280;
    vm_getmem_rs(vm, 2, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Greater(vm);
L280:;
    if (!vm_pop_bool(vm)) goto L2a3;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
    goto L322;
L2a3:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 290); /* direct */
    vm_Equals2_n(vm, -1.0);
    if (!vm_and_b(vm)) goto L2d3;
    vm_getmem_rs(vm, 2, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Less2(vm);
L2d3:;
    if (!vm_pop_bool(vm)) goto L2f6;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
    goto L322;
L2f6:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 582); /* ismini */
    if (!vm_pop_bool(vm)) goto L322;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L322:;

}

/* sprite 22 frame 1 depth 1 enterFrame */
/* from s209 (bb036969ffc7) */
void fg209(Vm *vm)
{
    FG_DECL(25);
    FG_VM(0, 32, 180); /* _root */ /* gamepause */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L135f;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 418); /* xcam */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 640.0);
    if (!vm_and_b(vm)) goto L2d0;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 419); /* ycam */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 490.0);
L2d0:;
    if (!vm_pop_bool(vm)) goto L135f;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(7, 587, 249); /* koopa */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L967;
    FG_VM(8, 587, 167); /* koopa */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    vm_Less2(vm);
    if (vm_or_b(vm)) goto L349;
    FG_VM(9, 587, 589); /* koopa */ /* oldy */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Less2(vm);
L349:;
    if (!vm_pop_bool(vm)) goto L493;
    FG_VM(10, 587, 590); /* koopa */ /* oldx */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    if (!vm_Less2_nb(vm, 9.0)) goto L48e;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L48e;
    FG_VM(12, 587, 591); /* koopa */ /* statue */
    if (!vm_and_b(vm)) goto L3ce;
    FG_VM(13, 587, 188); /* koopa */ /* air */
L3ce:;
    if (!vm_pop_bool(vm)) goto L404;
    if (!vm_callmethod_ngs_p(vm, 0, 32, 194)) FG_DROP(); /* groundshake */
    vm_Pop(vm);
    vm_push_str(vm, 592); /* thwomp */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
L404:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 188); /* air */
    vm_push_bool(vm, 0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 587, 594)) FG_DROP(); /* sethighground */
    vm_Pop(vm);
    FG_VM(16, 587, 186); /* koopa */ /* movement */
    vm_push_str(vm, 595); /* ladder */
    if (!vm_Equals2_b(vm)) goto L48e;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 186); /* movement */
    vm_push_str(vm, 187); /* standard */
    vm_SetMember(vm); FG_DROP();
L48e:;
    goto L967;
L493:;
    FG_VM(8, 587, 167); /* koopa */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 15.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L4dd;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L4dd:;
    if (!vm_and_b(vm)) goto L51f;
    FG_VM(10, 587, 590); /* koopa */ /* oldx */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 9.0);
L51f:;
    if (!vm_pop_bool(vm)) goto L5a0;
    FG_VM(17, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 8.0);
    if (!vm_and_b(vm)) goto L55a;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 175, 517); /* player */ /* water */
L55a:;
    if (!vm_pop_bool(vm)) goto L565;
    goto L576;
L565:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
L576:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    goto L967;
L5a0:;
    FG_VM(8, 587, 167); /* koopa */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L5e1;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L5e1:;
    if (!vm_and_b(vm)) goto L623;
    FG_VM(19, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Add2_n(vm, 5.0);
    vm_Less2(vm);
L623:;
    if (!vm_and_b(vm)) goto L665;
    FG_VM(10, 587, 590); /* koopa */ /* oldx */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 9.0);
L665:;
    if (!vm_pop_bool(vm)) goto L6e6;
    FG_VM(17, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 8.0);
    if (!vm_and_b(vm)) goto L6a0;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 175, 517); /* player */ /* water */
L6a0:;
    if (!vm_pop_bool(vm)) goto L6ab;
    goto L6bc;
L6ab:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
L6bc:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    goto L967;
L6e6:;
    FG_VM(19, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    if (!vm_Greater_b(vm)) goto L824;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 171); /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    FG_VAR(3, 586); /* xsize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(20, 587, 229); /* koopa */ /* slide */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L788;
    FG_VM(21, 32, 276); /* _root */ /* pressleft */
    if (!vm_pop_bool(vm)) goto L76e;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 596); /* pusher */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 597); /* pusherdirect */
    vm_push_str(vm, 172); /* left */
    vm_SetMember(vm); FG_DROP();
L76e:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    goto L7b7;
L788:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    FG_VM(22, 587, 598); /* koopa */ /* xmaxcore */
    vm_SetMember(vm); FG_DROP();
    vm_push_str(vm, 599); /* shell */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
L7b7:;
    FG_VM(23, 587, 596); /* koopa */ /* pusher */
    if (!vm_pop_bool(vm)) goto L81f;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 600); /* pusherx */
    FG_VM(19, 587, 171); /* koopa */ /* _x */
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 601); /* pusherylim */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 602); /* pusherylim2 */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
L81f:;
    goto L967;
L824:;
    FG_VM(19, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    if (!vm_Less2_b(vm)) goto L967;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 171); /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    vm_Subtract_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(20, 587, 229); /* koopa */ /* slide */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L8c6;
    FG_VM(24, 32, 277); /* _root */ /* pressright */
    if (!vm_pop_bool(vm)) goto L8ac;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 596); /* pusher */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 597); /* pusherdirect */
    vm_push_str(vm, 170); /* right */
    vm_SetMember(vm); FG_DROP();
L8ac:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    goto L8ff;
L8c6:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    FG_VM(22, 587, 598); /* koopa */ /* xmaxcore */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    vm_push_str(vm, 599); /* shell */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
L8ff:;
    FG_VM(23, 587, 596); /* koopa */ /* pusher */
    if (!vm_pop_bool(vm)) goto L967;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 600); /* pusherx */
    FG_VM(19, 587, 171); /* koopa */ /* _x */
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 601); /* pusherylim */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 602); /* pusherylim2 */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
L967:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 131); /* rush */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L9c7;
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 131, 249); /* rush */ /* hit */
    if (!vm_callmethod_s_p(vm, 603)) FG_DROP(); /* ground */
    vm_Pop(vm);
L9c7:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 248); /* enemy1 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 252); /* enemy2 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 253); /* enemy3 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 254); /* enemy4 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 255); /* enemy5 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 256); /* enemy6 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 257); /* enemy7 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 258); /* enemy8 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 259); /* enemy9 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 260); /* enemy10 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 261); /* enemy11 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 262); /* enemy12 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 263); /* enemy13 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 264); /* enemy14 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 265); /* enemy15 */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 249); /* mushroom */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto Ld4e;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto Lc6c;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 221); /* mushroom */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto Lc67;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
Lc67:;
    goto Ld4e;
Lc6c:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto Lcce;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 221); /* mushroom */ /* yspeed */
    vm_Less2_n(vm, 0.0);
Lcce:;
    if (!vm_pop_bool(vm)) goto Ld2c;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 167); /* _y */
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    goto Ld4e;
Ld2c:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
Ld4e:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 249); /* up1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto Lf13;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto Le31;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 221); /* up1 */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto Le2c;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
Le2c:;
    goto Lf13;
Le31:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto Le93;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 221); /* up1 */ /* yspeed */
    vm_Less2_n(vm, 0.0);
Le93:;
    if (!vm_pop_bool(vm)) goto Lef1;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 167); /* _y */
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    goto Lf13;
Lef1:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
Lf13:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 249); /* starman */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L1055;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 167); /* starman */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 20.0);
    if (!vm_Less2_b(vm)) goto Lfa4;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L1055;
Lfa4:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 167); /* starman */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L1006;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 221); /* starman */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L1006:;
    if (!vm_pop_bool(vm)) goto L1033;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    goto L1055;
L1033:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L1055:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 249); /* fireball1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_and_b(vm)) goto L109e;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 609); /* fireball1 */ /* thrown */
L109e:;
    if (!vm_pop_bool(vm)) goto L1168;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 167); /* fireball1 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 7.5);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L110a;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 221); /* fireball1 */ /* yspeed */
    vm_Greater_n(vm, 0.0);
L110a:;
    if (!vm_pop_bool(vm)) goto L1146;
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 608); /* fireball1 */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L1168;
L1146:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 608); /* fireball1 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L1168:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 249); /* fireball2 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_and_b(vm)) goto L11b1;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 609); /* fireball2 */ /* thrown */
L11b1:;
    if (!vm_pop_bool(vm)) goto L127b;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 167); /* fireball2 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 7.5);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L121d;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 221); /* fireball2 */ /* yspeed */
    vm_Greater_n(vm, 0.0);
L121d:;
    if (!vm_pop_bool(vm)) goto L1259;
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 611); /* fireball2 */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L127b;
L1259:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 611); /* fireball2 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L127b:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 612, 249); /* thunder1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L12cc;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 612); /* thunder1 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L12cc:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 613, 249); /* thunder2 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L131d;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 613); /* thunder2 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L131d:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 614, 284); /* tossed */ /* isegg */
    vm_push_bool(vm, 1);
    if (!vm_Equals2_b(vm)) goto L135f;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 614); /* tossed */
    if (!fg_enemy(vm, 208)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
L135f:;
    return;

}

/* sprite 50 frame 1 depth 1 load / function enemy */
/* from s218 (5497e5bf73ef) */
void fg218(Vm *vm)
{
    FG_DECL(1);
    vm_push_reg(vm, 1);
    vm_push_num(vm, 1.0);
    vm_getmem_rs(vm, 3, 579); /* foot */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L2cf;
    FG_PASSED();
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 625); /* isbombblock */
    if (!vm_and_b(vm)) goto Lf4;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 626); /* isbomb */
Lf4:;
    if (!vm_pop_bool(vm)) goto L112;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_push_str(vm, 627); /* downtimer */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    goto L2cf;
L112:;
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto L197;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 221); /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L192;
    vm_push_reg(vm, 3);
    vm_push_str(vm, 167); /* _y */
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 41)) FG_DROP(); /* floor */
    vm_Pop(vm);
L192:;
    goto L2cf;
L197:;
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 15.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L1e1;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 221); /* yspeed */
    vm_Less2_n(vm, 0.0);
L1e1:;
    if (!vm_pop_bool(vm)) goto L227;
    vm_push_reg(vm, 3);
    vm_push_str(vm, 167); /* _y */
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    goto L2cf;
L227:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 290); /* direct */
    vm_Equals2_n(vm, 1.0);
    if (!vm_and_b(vm)) goto L25d;
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Greater(vm);
L25d:;
    if (!vm_pop_bool(vm)) goto L27b;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L27b:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 290); /* direct */
    vm_Equals2_n(vm, -1.0);
    if (!vm_and_b(vm)) goto L2b1;
    vm_getmem_rs(vm, 2, 585); /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Less2(vm);
L2b1:;
    if (!vm_pop_bool(vm)) goto L2cf;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L2cf:;

}

/* sprite 50 frame 1 depth 1 enterFrame */
/* from s219 (ec0cd358d5e8) */
void fg219(Vm *vm)
{
    FG_DECL(26);
    FG_VM(0, 32, 180); /* _root */ /* gamepause */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L1b61;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 585, 418); /* _parent */ /* xcam */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    vm_Less2_n(vm, 640.0);
    if (!vm_and_b(vm)) goto L314;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 585, 419); /* _parent */ /* ycam */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    vm_Less2_n(vm, 490.0);
L314:;
    if (!vm_pop_bool(vm)) goto L1b4d;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_push_str(vm, 297); /* _visible */
    vm_push_bool(vm, 1);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(3, 587, 249); /* koopa */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L1050;
    FG_VM(4, 587, 628); /* koopa */ /* spacejump */
    if (!vm_and_b(vm)) goto L371;
    FG_VM(5, 32, 129); /* _root */ /* screw */
L371:;
    if (!vm_and_b(vm)) goto L391;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
L391:;
    if (!vm_pop_bool(vm)) goto L3be;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto L1050;
L3be:;
    FG_VM(4, 587, 628); /* koopa */ /* spacejump */
    if (!vm_and_b(vm)) goto L3de;
    FG_VM(5, 32, 129); /* _root */ /* screw */
L3de:;
    if (!vm_and_b(vm)) goto L3fe;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 630); /* hit */ /* ismembrane */
L3fe:;
    if (!vm_pop_bool(vm)) goto L42b;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto L1050;
L42b:;
    FG_VM(6, 587, 167); /* koopa */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 20.0);
    vm_Less2(vm);
    if (vm_or_b(vm)) goto L487;
    FG_VM(8, 587, 589); /* koopa */ /* oldy */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Less2(vm);
L487:;
    if (!vm_pop_bool(vm)) goto L6bc;
    FG_VM(9, 587, 590); /* koopa */ /* oldx */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(10, 586); /* xsize */
    vm_Subtract(vm);
    if (!vm_Less2_nb(vm, 10.0)) goto L6b7;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L6b7;
    FG_VM(12, 587, 591); /* koopa */ /* statue */
    if (!vm_and_b(vm)) goto L512;
    FG_VM(13, 587, 188); /* koopa */ /* air */
L512:;
    if (!vm_pop_bool(vm)) goto L5ce;
    if (!vm_callmethod_ngs_p(vm, 0, 32, 194)) FG_DROP(); /* groundshake */
    vm_Pop(vm);
    vm_push_str(vm, 592); /* thwomp */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto L58d;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto L5ce;
L58d:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L5ce;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
L5ce:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 587, 633)) FG_DROP(); /* floored */
    vm_Pop(vm);
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 0.01);
    vm_SetMember(vm); FG_DROP();
    FG_VM(16, 587, 186); /* koopa */ /* movement */
    vm_push_str(vm, 595); /* ladder */
    if (!vm_Equals2_b(vm)) goto L64e;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 186); /* movement */
    vm_push_str(vm, 187); /* standard */
    vm_SetMember(vm); FG_DROP();
L64e:;
    FG_VM(4, 587, 628); /* koopa */ /* spacejump */
    if (!vm_and_b(vm)) goto L66e;
    FG_VM(5, 32, 129); /* _root */ /* screw */
L66e:;
    if (!vm_and_b(vm)) goto L68f;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
L68f:;
    if (!vm_pop_bool(vm)) goto L6b7;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
L6b7:;
    goto L1050;
L6bc:;
    FG_VM(6, 587, 167); /* koopa */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 15.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L70c;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L70c:;
    if (!vm_and_b(vm)) goto L754;
    FG_VM(9, 587, 590); /* koopa */ /* oldx */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(10, 586); /* xsize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 10.0);
L754:;
    if (!vm_pop_bool(vm)) goto L881;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    if (!vm_callmethod_ngs_p(vm, 1, 587, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 634, 635); /* codebox */ /* crusher */
    if (!vm_pop_bool(vm)) goto L7d3;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 634); /* codebox */
    if (!vm_callmethod_s_p(vm, 636)) FG_DROP(); /* crush */
    vm_Pop(vm);
    goto L87c;
L7d3:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto L85a;
    FG_VM(17, 32, 74); /* _root */ /* colour */
    if (!vm_Equals2_nb(vm, 11.0)) goto L833;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
    goto L855;
L833:;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
L855:;
    goto L87c;
L85a:;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
L87c:;
    goto L1050;
L881:;
    FG_VM(6, 587, 167); /* koopa */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L8c8;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L8c8:;
    if (!vm_and_b(vm)) goto L910;
    FG_VM(18, 587, 171); /* koopa */ /* _x */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(10, 586); /* xsize */
    vm_Add2_n(vm, 5.0);
    vm_Less2(vm);
L910:;
    if (!vm_pop_bool(vm)) goto La3d;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    if (!vm_callmethod_ngs_p(vm, 1, 587, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 634, 635); /* codebox */ /* crusher */
    if (!vm_pop_bool(vm)) goto L98f;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 634); /* codebox */
    if (!vm_callmethod_s_p(vm, 636)) FG_DROP(); /* crush */
    vm_Pop(vm);
    goto La38;
L98f:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto La16;
    FG_VM(17, 32, 74); /* _root */ /* colour */
    if (!vm_Equals2_nb(vm, 11.0)) goto L9ef;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
    goto La11;
L9ef:;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
La11:;
    goto La38;
La16:;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
La38:;
    goto L1050;
La3d:;
    FG_VM(18, 587, 171); /* koopa */ /* _x */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    if (!vm_Greater_b(vm)) goto Ld3f;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 634, 635); /* codebox */ /* crusher */
    if (!vm_pop_bool(vm)) goto Laa2;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 634); /* codebox */
    if (!vm_callmethod_s_p(vm, 636)) FG_DROP(); /* crush */
    vm_Pop(vm);
Laa2:;
    FG_VM(19, 587, 217); /* koopa */ /* alive */
    if (!vm_pop_bool(vm)) goto Ld3a;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 171); /* _x */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    FG_VAR(10, 586); /* xsize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(20, 587, 229); /* koopa */ /* slide */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto Lb3d;
    FG_VM(21, 32, 276); /* _root */ /* pressleft */
    if (!vm_pop_bool(vm)) goto Lb23;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 596); /* pusher */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 597); /* pusherdirect */
    vm_push_str(vm, 172); /* left */
    vm_SetMember(vm); FG_DROP();
Lb23:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    goto Lc5d;
Lb3d:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto Lbed;
    FG_VM(17, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 5.0);
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto Lb91;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    FG_VM(22, 587, 598); /* koopa */ /* xmaxcore */
    vm_SetMember(vm); FG_DROP();
    goto Lbc6;
Lb91:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, -6.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    vm_Add2_n(vm, 15.0);
    vm_SetMember(vm); FG_DROP();
Lbc6:;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto Lc5d;
Lbed:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    FG_VM(22, 587, 598); /* koopa */ /* xmaxcore */
    vm_SetMember(vm); FG_DROP();
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto Lc43;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
Lc43:;
    vm_push_str(vm, 599); /* shell */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
Lc5d:;
    FG_VM(4, 587, 628); /* koopa */ /* spacejump */
    if (!vm_and_b(vm)) goto Lc7d;
    FG_VM(5, 32, 129); /* _root */ /* screw */
Lc7d:;
    if (!vm_and_b(vm)) goto Lc9e;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
Lc9e:;
    if (!vm_pop_bool(vm)) goto Lcc6;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
Lcc6:;
    FG_VM(23, 587, 596); /* koopa */ /* pusher */
    if (!vm_pop_bool(vm)) goto Ld3a;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 600); /* pusherx */
    FG_VM(18, 587, 171); /* koopa */ /* _x */
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 601); /* pusherylim */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 602); /* pusherylim2 */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
Ld3a:;
    goto L1050;
Ld3f:;
    FG_VM(18, 587, 171); /* koopa */ /* _x */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    if (!vm_Less2_b(vm)) goto L1050;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 634, 635); /* codebox */ /* crusher */
    if (!vm_pop_bool(vm)) goto Lda4;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 634); /* codebox */
    if (!vm_callmethod_s_p(vm, 636)) FG_DROP(); /* crush */
    vm_Pop(vm);
Lda4:;
    FG_VM(19, 587, 217); /* koopa */ /* alive */
    if (!vm_pop_bool(vm)) goto L1050;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 171); /* _x */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 171); /* _x */
    FG_VAR(10, 586); /* xsize */
    vm_Subtract(vm);
    vm_Subtract_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(20, 587, 229); /* koopa */ /* slide */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto Le3f;
    FG_VM(24, 32, 277); /* _root */ /* pressright */
    if (!vm_pop_bool(vm)) goto Le25;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 596); /* pusher */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 597); /* pusherdirect */
    vm_push_str(vm, 170); /* right */
    vm_SetMember(vm); FG_DROP();
Le25:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    goto Lf73;
Le3f:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto Lef9;
    FG_VM(17, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 5.0);
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto Le9d;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    FG_VM(22, 587, 598); /* koopa */ /* xmaxcore */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    goto Led2;
Le9d:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, -6.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    vm_Add2_n(vm, 15.0);
    vm_SetMember(vm); FG_DROP();
Led2:;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto Lf73;
Lef9:;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    FG_VM(22, 587, 598); /* koopa */ /* xmaxcore */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto Lf59;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
Lf59:;
    vm_push_str(vm, 599); /* shell */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
Lf73:;
    FG_VM(4, 587, 628); /* koopa */ /* spacejump */
    if (!vm_and_b(vm)) goto Lf93;
    FG_VM(5, 32, 129); /* _root */ /* screw */
Lf93:;
    if (!vm_and_b(vm)) goto Lfb4;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
Lfb4:;
    if (!vm_pop_bool(vm)) goto Lfdc;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
Lfdc:;
    FG_VM(23, 587, 596); /* koopa */ /* pusher */
    if (!vm_pop_bool(vm)) goto L1050;
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 600); /* pusherx */
    FG_VM(18, 587, 171); /* koopa */ /* _x */
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 601); /* pusherylim */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(15, 587); /* koopa */
    vm_push_str(vm, 602); /* pusherylim2 */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
L1050:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 131); /* rush */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L10b6;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 131, 249); /* rush */ /* hit */
    if (!vm_callmethod_s_p(vm, 603)) FG_DROP(); /* ground */
    vm_Pop(vm);
L10b6:;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 248); /* enemy1 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 252); /* enemy2 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 253); /* enemy3 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 254); /* enemy4 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 255); /* enemy5 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 256); /* enemy6 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 257); /* enemy7 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 258); /* enemy8 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 259); /* enemy9 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 260); /* enemy10 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 261); /* enemy11 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 262); /* enemy12 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 263); /* enemy13 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 264); /* enemy14 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 265); /* enemy15 */
    if (!fg_enemy(vm, 218)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 249); /* mushroom */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L1443;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto L1367;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 221); /* mushroom */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L1362;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 167); /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
L1362:;
    goto L1443;
L1367:;
    FG_VM(6, 587, 167); /* koopa */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L13c3;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 221); /* mushroom */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L13c3:;
    if (!vm_pop_bool(vm)) goto L1421;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 167); /* _y */
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    goto L1443;
L1421:;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L1443:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 249); /* up1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L160e;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto L1532;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 221); /* up1 */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L152d;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 167); /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
L152d:;
    goto L160e;
L1532:;
    FG_VM(6, 587, 167); /* koopa */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L158e;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 221); /* up1 */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L158e:;
    if (!vm_pop_bool(vm)) goto L15ec;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 167); /* _y */
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    goto L160e;
L15ec:;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L160e:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 249); /* starman */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L175c;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 167); /* starman */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 20.0);
    if (!vm_Less2_b(vm)) goto L16a5;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L175c;
L16a5:;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 167); /* starman */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L170d;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 221); /* starman */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L170d:;
    if (!vm_pop_bool(vm)) goto L173a;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    goto L175c;
L173a:;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L175c:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 249); /* fireball1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_and_b(vm)) goto L17a5;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 609); /* fireball1 */ /* thrown */
L17a5:;
    if (!vm_pop_bool(vm)) goto L187b;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 167); /* fireball1 */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 7.5);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L1817;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 221); /* fireball1 */ /* yspeed */
    vm_Greater_n(vm, 0.0);
L1817:;
    if (!vm_pop_bool(vm)) goto L1859;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 608); /* fireball1 */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L187b;
L1859:;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 608); /* fireball1 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L187b:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 249); /* fireball2 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_and_b(vm)) goto L18c4;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 609); /* fireball2 */ /* thrown */
L18c4:;
    if (!vm_pop_bool(vm)) goto L199a;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 167); /* fireball2 */ /* _y */
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 7.5);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L1936;
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 221); /* fireball2 */ /* yspeed */
    vm_Greater_n(vm, 0.0);
L1936:;
    if (!vm_pop_bool(vm)) goto L1978;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 167); /* _y */
    FG_VAR(7, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 611); /* fireball2 */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L199a;
L1978:;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 611); /* fireball2 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L199a:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 612, 249); /* thunder1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L1a71;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 612); /* thunder1 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto L1a30;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto L1a71;
L1a30:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L1a71;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
L1a71:;
    FG_VAR(2, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 613, 249); /* thunder2 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L1b48;
    vm_push_num(vm, 0.0);
    FG_VM(25, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 613); /* thunder2 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 629); /* hit */ /* isbrick */
    if (!vm_pop_bool(vm)) goto L1b07;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 307)) FG_DROP(); /* bust */
    vm_Pop(vm);
    goto L1b48;
L1b07:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_ss(vm, 249, 631); /* hit */ /* speaker */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L1b48;
    vm_push_num(vm, 0.0);
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 632)) FG_DROP(); /* bump */
    vm_Pop(vm);
L1b48:;
    goto L1b61;
L1b4d:;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_push_str(vm, 297); /* _visible */
    vm_push_bool(vm, 0);
    vm_SetMember(vm); FG_DROP();
L1b61:;
    return;

}

/* sprite 4387 frame 1 depth 1 load / function enemy */
/* from s3332 (50fa23fc78e4) */
void fg3332(Vm *vm)
{
    FG_DECL(1);
    vm_getmem_rs(vm, 2, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    vm_getmem_rs(vm, 2, 181); /* _xscale */
    vm_Multiply_n(vm, 0.15);
    vm_Add2_n(vm, 60.0);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L12b;
    vm_getmem_rs(vm, 2, 167); /* _y */
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    vm_getmem_rs(vm, 2, 183); /* _yscale */
    vm_Multiply_n(vm, 0.15);
    vm_Add2_n(vm, 60.0);
    vm_Less2(vm);
L12b:;
    if (!vm_pop_bool(vm)) goto L2e5;
    FG_PASSED();
    vm_push_reg(vm, 1);
    vm_push_num(vm, 1.0);
    vm_getmem_rs(vm, 3, 579); /* foot */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L2e5;
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto L1c5;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 221); /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L1c0;
    vm_push_reg(vm, 3);
    vm_push_str(vm, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 41)) FG_DROP(); /* floor */
    vm_Pop(vm);
L1c0:;
    goto L2e5;
L1c5:;
    vm_getmem_rs(vm, 3, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 15.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L209;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 221); /* yspeed */
    vm_Less2_n(vm, 0.0);
L209:;
    if (!vm_pop_bool(vm)) goto L249;
    vm_push_reg(vm, 3);
    vm_push_str(vm, 167); /* _y */
    vm_getmem_rs(vm, 2, 167); /* _y */
    FG_VAR(0, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    goto L2e5;
L249:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 290); /* direct */
    vm_Equals2_n(vm, 1.0);
    if (!vm_and_b(vm)) goto L279;
    vm_getmem_rs(vm, 2, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Greater(vm);
L279:;
    if (!vm_pop_bool(vm)) goto L297;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L297:;
    vm_getmem_rs(vm, 3, 249); /* hit */
    vm_getmem_s(vm, 290); /* direct */
    vm_Equals2_n(vm, -1.0);
    if (!vm_and_b(vm)) goto L2c7;
    vm_getmem_rs(vm, 2, 171); /* _x */
    vm_getmem_rs(vm, 3, 171); /* _x */
    vm_Less2(vm);
L2c7:;
    if (!vm_pop_bool(vm)) goto L2e5;
    vm_push_num(vm, 0.0);
    vm_getmem_rs(vm, 3, 249); /* hit */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
L2e5:;

}

/* sprite 4387 frame 1 depth 1 enterFrame */
/* from s3333 (7c7cc92d2df9) */
void fg3333(Vm *vm)
{
    FG_DECL(24);
    FG_VM(0, 32, 180); /* _root */ /* gamepause */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L128b;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 418); /* xcam */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 640.0);
    if (!vm_and_b(vm)) goto L2b4;
    FG_VM(1, 585, 585); /* _parent */ /* _parent */
    vm_getmem_s(vm, 419); /* ycam */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Less2_n(vm, 490.0);
L2b4:;
    if (!vm_pop_bool(vm)) goto L128b;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(7, 587, 249); /* koopa */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L8d5;
    FG_VM(8, 587, 167); /* koopa */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    vm_Less2(vm);
    if (vm_or_b(vm)) goto L32d;
    FG_VM(9, 587, 589); /* koopa */ /* oldy */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Less2(vm);
L32d:;
    if (!vm_pop_bool(vm)) goto L47c;
    FG_VM(10, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    if (!vm_Less2_nb(vm, 9.0)) goto L477;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto L477;
    FG_VM(12, 587, 591); /* koopa */ /* statue */
    if (!vm_and_b(vm)) goto L3b2;
    FG_VM(13, 587, 188); /* koopa */ /* air */
L3b2:;
    if (!vm_pop_bool(vm)) goto L3e8;
    if (!vm_callmethod_ngs_p(vm, 0, 32, 194)) FG_DROP(); /* groundshake */
    vm_Pop(vm);
    vm_push_str(vm, 592); /* thwomp */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
L3e8:;
    FG_VM(15, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 8.0);
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L412;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 226); /* ice */
    vm_push_bool(vm, 1);
    vm_SetMember(vm); FG_DROP();
L412:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 188); /* air */
    vm_push_bool(vm, 0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    FG_VM(17, 587, 186); /* koopa */ /* movement */
    vm_push_str(vm, 595); /* ladder */
    if (!vm_Equals2_b(vm)) goto L477;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 186); /* movement */
    vm_push_str(vm, 187); /* standard */
    vm_SetMember(vm); FG_DROP();
L477:;
    goto L8d5;
L47c:;
    FG_VM(8, 587, 167); /* koopa */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 15.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L4c6;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L4c6:;
    if (!vm_pop_bool(vm)) goto L547;
    FG_VM(15, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 8.0);
    if (!vm_and_b(vm)) goto L501;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 175, 517); /* player */ /* water */
L501:;
    if (!vm_pop_bool(vm)) goto L50c;
    goto L51d;
L50c:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
L51d:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    goto L8d5;
L547:;
    FG_VM(8, 587, 167); /* koopa */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto L588;
    FG_VM(11, 587, 221); /* koopa */ /* yspeed */
    vm_Less2_n(vm, 0.0);
L588:;
    if (!vm_and_b(vm)) goto L5ca;
    FG_VM(10, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    vm_Subtract(vm);
    if (!vm_callmethod_ngs_p(vm, 1, 34, 177)) FG_DROP(); /* abs */
    FG_VAR(3, 586); /* xsize */
    vm_Add2_n(vm, 5.0);
    vm_Less2(vm);
L5ca:;
    if (!vm_pop_bool(vm)) goto L64b;
    FG_VM(15, 32, 74); /* _root */ /* colour */
    vm_Equals2_n(vm, 8.0);
    if (!vm_and_b(vm)) goto L605;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 175, 517); /* player */ /* water */
L605:;
    if (!vm_pop_bool(vm)) goto L610;
    goto L621;
L610:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
L621:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 46.0);
    vm_SetMember(vm); FG_DROP();
    goto L8d5;
L64b:;
    FG_VM(10, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    if (!vm_Greater_b(vm)) goto L789;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 171); /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    FG_VAR(3, 586); /* xsize */
    vm_Add2(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(19, 587, 229); /* koopa */ /* slide */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L6ed;
    FG_VM(20, 32, 276); /* _root */ /* pressleft */
    if (!vm_pop_bool(vm)) goto L6d3;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 596); /* pusher */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 597); /* pusherdirect */
    vm_push_str(vm, 172); /* left */
    vm_SetMember(vm); FG_DROP();
L6d3:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    goto L71c;
L6ed:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    FG_VM(21, 587, 598); /* koopa */ /* xmaxcore */
    vm_SetMember(vm); FG_DROP();
    vm_push_str(vm, 599); /* shell */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
L71c:;
    FG_VM(22, 587, 596); /* koopa */ /* pusher */
    if (!vm_pop_bool(vm)) goto L784;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 600); /* pusherx */
    FG_VM(10, 587, 171); /* koopa */ /* _x */
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 601); /* pusherylim */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 20.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 602); /* pusherylim2 */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
L784:;
    goto L8d5;
L789:;
    FG_VM(10, 587, 171); /* koopa */ /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    if (!vm_Less2_b(vm)) goto L8d5;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 171); /* _x */
    FG_VM(2, 585, 171); /* _parent */ /* _x */
    FG_VAR(3, 586); /* xsize */
    vm_Subtract(vm);
    vm_Subtract_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(19, 587, 229); /* koopa */ /* slide */
    vm_Not(vm);
    if (!vm_pop_bool(vm)) goto L82b;
    FG_VM(23, 32, 277); /* _root */ /* pressright */
    if (!vm_pop_bool(vm)) goto L811;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 596); /* pusher */
    vm_push_num(vm, 2.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 597); /* pusherdirect */
    vm_push_str(vm, 170); /* right */
    vm_SetMember(vm); FG_DROP();
L811:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    goto L864;
L82b:;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 227); /* xspeed */
    vm_push_num(vm, 0.0);
    FG_VM(21, 587, 598); /* koopa */ /* xmaxcore */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
    vm_push_str(vm, 599); /* shell */
    vm_push_num(vm, 1.0);
    FG_VM(14, 32, 358); /* _root */ /* usfxg */
    if (!vm_callmethod_s_p(vm, 593)) FG_DROP(); /* gotoAndPlay */
    vm_Pop(vm);
L864:;
    FG_VM(22, 587, 596); /* koopa */ /* pusher */
    if (!vm_pop_bool(vm)) goto L8d5;
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 600); /* pusherx */
    FG_VM(10, 587, 171); /* koopa */ /* _x */
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 601); /* pusherylim */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 20.0);
    vm_SetMember(vm); FG_DROP();
    FG_VAR(16, 587); /* koopa */
    vm_push_str(vm, 602); /* pusherylim2 */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
L8d5:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 131); /* rush */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L935;
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 131, 249); /* rush */ /* hit */
    if (!vm_callmethod_s_p(vm, 603)) FG_DROP(); /* ground */
    vm_Pop(vm);
L935:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 248); /* enemy1 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 252); /* enemy2 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 253); /* enemy3 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 254); /* enemy4 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 255); /* enemy5 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 256); /* enemy6 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 257); /* enemy7 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 258); /* enemy8 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 259); /* enemy9 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 260); /* enemy10 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 261); /* enemy11 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 262); /* enemy12 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 263); /* enemy13 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 264); /* enemy14 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 265); /* enemy15 */
    if (!fg_enemy(vm, 3332)) { vm_callfunc_ns(vm, 1, 583); FG_DROP(); FG_AFTER(); } /* enemy */
    vm_Pop(vm);
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 249); /* mushroom */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto Lcbc;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto Lbda;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 221); /* mushroom */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto Lbd5;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
Lbd5:;
    goto Lcbc;
Lbda:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto Lc3c;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 221); /* mushroom */ /* yspeed */
    vm_Less2_n(vm, 0.0);
Lc3c:;
    if (!vm_pop_bool(vm)) goto Lc9a;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    vm_push_str(vm, 167); /* _y */
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 604, 167); /* mushroom */ /* _y */
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    goto Lcbc;
Lc9a:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 604); /* mushroom */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
Lcbc:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 249); /* up1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto Le81;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 15.0);
    if (!vm_Less2_b(vm)) goto Ld9f;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 221); /* up1 */ /* yspeed */
    if (!vm_Greater_nb(vm, 0.0)) goto Ld9a;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 0.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 167); /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_SetMember(vm); FG_DROP();
Ld9a:;
    goto Le81;
Ld9f:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto Le01;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 221); /* up1 */ /* yspeed */
    vm_Less2_n(vm, 0.0);
Le01:;
    if (!vm_pop_bool(vm)) goto Le5f;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 221); /* yspeed */
    vm_push_num(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    vm_push_str(vm, 167); /* _y */
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 605, 167); /* up1 */ /* _y */
    vm_Add2_n(vm, 10.0);
    vm_SetMember(vm); FG_DROP();
    goto Le81;
Le5f:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 605); /* up1 */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
Le81:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 249); /* starman */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto Lfc3;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 167); /* starman */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 20.0);
    if (!vm_Less2_b(vm)) goto Lf12;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto Lfc3;
Lf12:;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 167); /* starman */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Add2(vm);
    vm_Add2_n(vm, 5.0);
    vm_Greater(vm);
    if (!vm_and_b(vm)) goto Lf74;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 606, 221); /* starman */ /* yspeed */
    vm_Less2_n(vm, 0.0);
Lf74:;
    if (!vm_pop_bool(vm)) goto Lfa1;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 581)) FG_DROP(); /* ceiling */
    vm_Pop(vm);
    goto Lfc3;
Lfa1:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 606); /* starman */
    if (!vm_callmethod_s_p(vm, 291)) FG_DROP(); /* wall */
    vm_Pop(vm);
Lfc3:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 249); /* fireball1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_and_b(vm)) goto L100c;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 609); /* fireball1 */ /* thrown */
L100c:;
    if (!vm_pop_bool(vm)) goto L10d6;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 167); /* fireball1 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 7.5);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L1078;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 608, 221); /* fireball1 */ /* yspeed */
    vm_Greater_n(vm, 0.0);
L1078:;
    if (!vm_pop_bool(vm)) goto L10b4;
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 608); /* fireball1 */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L10d6;
L10b4:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 608); /* fireball1 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L10d6:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 249); /* fireball2 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_and_b(vm)) goto L111f;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 609); /* fireball2 */ /* thrown */
L111f:;
    if (!vm_pop_bool(vm)) goto L11e9;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 167); /* fireball2 */ /* _y */
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_Add2_n(vm, 7.5);
    vm_Less2(vm);
    if (!vm_and_b(vm)) goto L118b;
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 611, 221); /* fireball2 */ /* yspeed */
    vm_Greater_n(vm, 0.0);
L118b:;
    if (!vm_pop_bool(vm)) goto L11c7;
    FG_VM(4, 585, 167); /* _parent */ /* _y */
    FG_VAR(5, 580); /* ysize */
    vm_Subtract(vm);
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 611); /* fireball2 */
    if (!vm_callmethod_s_p(vm, 607)) FG_DROP(); /* bounce */
    vm_Pop(vm);
    goto L11e9;
L11c7:;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 611); /* fireball2 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L11e9:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 612, 249); /* thunder1 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L123a;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 612); /* thunder1 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L123a:;
    FG_VAR(6, 588); /* this */
    vm_push_num(vm, 1.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_ss(vm, 613, 249); /* thunder2 */ /* hit */
    if (!vm_callmethod_s_p(vm, 306)) FG_DROP(); /* hitTest */
    if (!vm_pop_bool(vm)) goto L128b;
    vm_push_num(vm, 0.0);
    FG_VM(18, 32, 184); /* _root */ /* level */
    vm_getmem_s(vm, 613); /* thunder2 */
    if (!vm_callmethod_s_p(vm, 610)) FG_DROP(); /* finish */
    vm_Pop(vm);
L128b:;
    return;

}

/* the scripts, for fast_scripts.c to register */
const struct FgEntry { int script; FlScript fn; } g_fg[] = {
    {208, fg208},
    {209, fg209},
    {218, fg218},
    {219, fg219},
    {3332, fg3332},
    {3333, fg3333},
};
const int g_nfg = 6;

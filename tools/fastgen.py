#!/usr/bin/env python3
"""fastgen.py: faster copies of a few hot generated scripts.

Reads source/gen/scripts.c and writes source/gen/fast_gen.c: for each script
named below, the same code with one change. A variable read (getvar_s) or a
variable's member read (getvm_ss) gives the value it gave the last time
the same read ran in this run, if nothing that can change the game's state
ran in between: a write (SetMember, SetVariable), or a call into game code
(CallFunction, CallMethod). Which reads are still good is tracked as the
script runs (an epoch counter), so every path through the script is covered
by construction. hitTest on a clip without a hitTest variable of its own,
and Math's own functions, change nothing, so they don't end the reuse.

Every other line is copied as it is. An op this tool doesn't know stops it:
add it to PURE only if it can't change any variable, member or clip.

Run after tools/gen.py: python3 tools/fastgen.py
"""
import re
import sys
import hashlib

SCRIPTS = [208, 209, 218, 219, 3332, 3333]  # the three kinds of block, and their enemy()
# a block's enemy(e) calls: the script of the function its clip defines (it
# is checked at run time), for fast_scripts.c's fg_enemy
ENEMY_OF = {209: 208, 219: 218, 3333: 3332}
ENEMY_FN = 583  # the string "enemy"
# copies that tell fg_enemy's check they got past their first test: which
# `if` of theirs decides it (s208's first is the && inside it)
FIRST_TEST = {208: 2, 218: 1, 3332: 2}

# ops that read or compute but change nothing a later read could see
PURE = {
    'vm_push_num', 'vm_push_str', 'vm_push_bool', 'vm_push_reg', 'vm_push_undef', 'vm_push_null',
    'vm_Pop', 'vm_pop_bool', 'vm_Not',
    'vm_Subtract', 'vm_Subtract_n', 'vm_Add2', 'vm_Add2_n', 'vm_Multiply', 'vm_Multiply_n',
    'vm_Less2', 'vm_Less2_n', 'vm_Less2_b', 'vm_Less2_nb',
    'vm_Greater', 'vm_Greater_n', 'vm_Greater_b', 'vm_Greater_nb',
    'vm_Equals2', 'vm_Equals2_n', 'vm_Equals2_b', 'vm_Equals2_nb',
    'vm_and_b', 'vm_or_b',
    'vm_getmem_s', 'vm_getmem_ss', 'vm_getmem_rs',
}
# ops after which nothing read before can be trusted
EFFECT = {'vm_SetMember', 'vm_SetVariable', 'vm_callfunc_ns', 'vm_callfunc_s'}
NO_CACHE_NAMES = {'arguments'}

src = open('source/gen/scripts.c').read()
strings_src = open('source/gen/movie.c').read()
i = strings_src.index('const char *const g_strings[] = {')
j = strings_src.index('};', i)
strs = re.findall(r'^\s*"((?:[^"\\]|\\.)*)",\s*$', strings_src[i:j], re.M)

out = ['/* fast_gen.c: made by tools/fastgen.py from scripts.c; do not edit.',
       ' * The scripts below with repeated reads reused while nothing changed',
       ' * (see the tool). */',
       '#include "../runtime/flash.h"', '',
       '/* the reuse bookkeeping: a slot is good while its stamp is the epoch */',
       '#define FG_DECL(n) Value cv[n]; unsigned st[n] = {0}; unsigned ep = 1',
       '#define FG_KEEP(k) do { if (sp0 < VM_STACK) { cv[k] = vm->stack[vm->sp - 1]; st[k] = ep; } } while (0)',
       '#define FG_VAR(k, s) do { if (st[k] == ep && vm->sp < VM_STACK) vm->stack[vm->sp++] = cv[k]; '
       'else { int sp0 = vm->sp; vm_getvar_s(vm, s); FG_KEEP(k); } } while (0)',
       '#define FG_VM(k, a, b) do { if (st[k] == ep && vm->sp < VM_STACK) vm->stack[vm->sp++] = cv[k]; '
       'else { int sp0 = vm->sp; vm_getvm_ss(vm, a, b); FG_KEEP(k); } } while (0)',
       '#define FG_DROP() (ep++)',
       'bool fg_enemy(Vm *vm, int script);',
       '#ifdef KOOPA_HOST',
       'extern int fg_passed;',
       'void fg_after(void);',
       '#define FG_PASSED() (fg_passed = 1)',
       '#define FG_AFTER() fg_after()',
       '#else',
       '#define FG_PASSED() ((void)0)',
       '#define FG_AFTER() ((void)0)',
       '#endif',
       '']
reg = []
for sid in SCRIPTS:
    m = re.search(r'^(/\*[^\n]*\*/\n)static void s%d\(Vm \*vm\)\n\{\n(.*?)^\}\n' % sid, src, re.M | re.S)
    if not m:
        sys.exit('s%d not found' % sid)
    head, body = m.group(1), m.group(2)
    keys = {}
    lines = []
    nif = 0
    for ln in body.split('\n'):
        t = ln.strip()
        if not t or t.startswith('L') and t.endswith(':;') or t.startswith('goto ') or t == 'return;':
            lines.append(ln)
            continue
        calls = re.findall(r'\b(vm_[A-Za-z0-9_]+)\(', t)
        if t.startswith('if ('):
            for c in calls:
                if c not in PURE:
                    sys.exit('s%d: %s in a condition: %s' % (sid, c, t))
            lines.append(ln)
            nif += 1
            if sid in FIRST_TEST and nif == FIRST_TEST[sid]:
                lines.append('%sFG_PASSED();' % ln[:len(ln) - len(ln.lstrip())])
            continue
        if len(calls) != 1:
            sys.exit('s%d: unexpected line: %s' % (sid, t))
        op = calls[0]
        args = re.match(r'vm_\w+\(vm(?:, ([^)]*))?\);', t)
        if not args:
            sys.exit('s%d: unexpected line: %s' % (sid, t))
        a = [x.strip() for x in (args.group(1) or '').split(',') if x.strip()]
        ind = ln[:len(ln) - len(ln.lstrip())]
        comment = t[t.index(';') + 1:].strip()
        if op == 'vm_getvar_s' and strs[int(a[0])] not in NO_CACHE_NAMES:
            k = keys.setdefault(('v', a[0]), len(keys))
            lines.append('%sFG_VAR(%d, %s); %s' % (ind, k, a[0], comment))
        elif op == 'vm_getvm_ss' and strs[int(a[0])] not in NO_CACHE_NAMES:
            k = keys.setdefault(('vm', a[0], a[1]), len(keys))
            lines.append('%sFG_VM(%d, %s, %s); %s' % (ind, k, a[0], a[1], comment))
        elif op in PURE or op == 'vm_getvar_s' or op == 'vm_getvm_ss':
            lines.append(ln)
        elif op == 'vm_callfunc_ns' and sid in ENEMY_OF and a == ['1', str(ENEMY_FN)]:
            lines.append('%sif (!fg_enemy(vm, %d)) { %s FG_DROP(); FG_AFTER(); } %s' % (ind, ENEMY_OF[sid], t[:t.index(';') + 1], comment))
        elif op in EFFECT:
            lines.append('%s%s FG_DROP();' % (ind, t))
        elif op == 'vm_callmethod_s':
            # CallMethod: the object on top, the count under it
            lines.append('%sif (!vm_callmethod_s_p(vm, %s)) FG_DROP(); %s' % (ind, a[0], comment))
        elif op == 'vm_callmethod_ngs':
            lines.append('%sif (!vm_callmethod_ngs_p(vm, %s, %s, %s)) FG_DROP(); %s' % (ind, a[0], a[1], a[2], comment))
        else:
            sys.exit('s%d: op %s not known to fastgen' % (sid, op))
    digest = hashlib.sha1(body.encode()).hexdigest()[:12]
    out.append(head.rstrip('\n'))
    out.append('/* from s%d (%s) */' % (sid, digest))
    out.append('void fg%d(Vm *vm)' % sid)
    out.append('{')
    out.append('    FG_DECL(%d);' % max(1, len(keys)))
    out.extend(lines)
    out.append('}')
    out.append('')
    reg.append(sid)

out.append('/* the scripts, for fast_scripts.c to register */')
out.append('const struct FgEntry { int script; FlScript fn; } g_fg[] = {')
for sid in reg:
    out.append('    {%d, fg%d},' % (sid, sid))
out.append('};')
out.append('const int g_nfg = %d;' % len(reg))
open('source/gen/fast_gen.c', 'w').write('\n'.join(out) + '\n')
print('wrote source/gen/fast_gen.c:', ', '.join('s%d' % s for s in reg))

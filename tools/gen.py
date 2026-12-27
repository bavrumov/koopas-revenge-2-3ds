"""gen.py: recompile the SWF into C tables, C scripts and a shape pack.

usage: tools/py tools/gen.py orig/akoopasrevenge2v2p9p0p4.swf [--no-images]

Writes:
  source/gen/movie.c     characters, timelines, placements, buttons, texts, images
  source/gen/scripts.c   every AVM1 blob translated to a C function
  romfs/shapes.pak       the shapes, rasterized at the largest scale they are drawn
                         at on the 3DS (stage * 0.6), zlib-compressed RGBA8
  build/gen_report.txt   sizes and anything the translator did not handle
"""
import html
import math
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from swf import SWF  # noqa: E402
from avm1 import decode, UNDEF, NULL, Reg, PROPS  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCREEN_SCALE = 0.6          # stage pixels -> top screen pixels
MAX_SCALE = 2.0             # never rasterize bigger than 2x the base scale
MAX_TEX = 1024              # GPU texture limit
TILE = 256                  # bigger images are cut in tiles of this size
EVBITS = {'load': 1, 'enterFrame': 2, 'rollOver': 4, 'unload': 8, 'construct': 16, 'mouseDown': 32,
          'mouseUp': 64, 'mouseMove': 128, 'keyDown': 256, 'keyUp': 512, 'press': 1024,
          'release': 2048, 'rollOut': 4096, 'releaseOutside': 8192}

report = []


class Strings:
    def __init__(self):
        self.idx = {'': 0}
        self.lst = ['']

    def __call__(self, s):
        if s is None:
            return 0
        if s not in self.idx:
            self.idx[s] = len(self.lst)
            self.lst.append(s)
        return self.idx[s]


def c_str(s):
    out = '"'
    for ch in s.encode('latin-1', 'replace'):
        if ch in (0x22, 0x5c):
            out += '\\' + chr(ch)
        elif 0x20 <= ch < 0x7f:
            out += chr(ch)
        else:
            out += '\\%03o' % ch
    return out + '"'


def c_num(x):
    if isinstance(x, bool):
        return '1' if x else '0'
    x = float(x)
    if math.isnan(x):
        return '(0.0/0.0)'
    if math.isinf(x):
        return '(1.0/0.0)' if x > 0 else '(-1.0/0.0)'
    r = repr(x)
    return r


# ------------------------------------------------------------------ scripts

class ScriptTable:
    """Every AVM1 blob becomes a C function; so does every function body inside
    one (DefineFunction/DefineFunction2), with an entry in the function table."""

    GENERIC = {
        'GetVariable', 'SetVariable', 'GetMember', 'SetMember', 'CallMethod', 'CallFunction',
        'GetProperty', 'SetProperty', 'Pop', 'Not', 'Equals2', 'Less2', 'Greater', 'Add2',
        'Subtract', 'Multiply', 'Divide', 'Modulo', 'Increment', 'Decrement', 'ToInteger',
        'RandomNumber', 'StopSounds', 'Play', 'Stop', 'NextFrame', 'PrevFrame', 'Trace',
        'PushDuplicate', 'StackSwap', 'NewObject', 'NewMethod', 'InitObject', 'InitArray',
        'StrictEquals', 'CastOp', 'InstanceOf', 'TypeOf', 'ToNumber', 'ToString', 'GetTime',
        'Enumerate', 'Enumerate2', 'Delete', 'Delete2', 'DefineLocal', 'DefineLocal2',
        'BitAnd', 'BitOr', 'BitXor', 'BitLShift', 'BitRShift', 'BitURShift', 'StringAdd',
        'StringEquals', 'StringLess', 'StringGreater', 'StringLength', 'StringExtract',
        'MBStringLength', 'MBStringExtract', 'CharToAscii', 'AsciiToChar', 'MBCharToAscii',
        'MBAsciiToChar', 'Or', 'And', 'Extends', 'ImplementsOp', 'Throw', 'TargetPath',
        'CloneSprite', 'RemoveSprite', 'StartDrag', 'EndDrag', 'GetURL2', 'Call',
        'ToggleQuality', 'Equals', 'Less', 'Add',
    }
    ALIAS = {'Equals': 'Equals2', 'Less': 'Less2', 'Add': 'Add2'}
    MAX_REGS = 8

    def __init__(self, strings):
        self.S = strings
        self.funcs = []     # C source per script
        self.fninfo = []    # (script, name, df2, nregs, flags, param_first, nparams, uses_args)
        self.params = []    # (name, reg)
        self.unhandled = {}

    def add(self, code, where):
        ops = decode(code)
        return self._func(ops, 0, len(code), where)

    def _func(self, ops, lo, hi, where):
        idx = len(self.funcs)
        self.funcs.append(None)
        sel = [op for op in ops if lo <= op.off < hi]
        targets = set()
        for op in sel:
            if op.name in ('If', 'Jump'):
                targets.add(op.args[0])
        S = self.S
        lines = ['/* %s */' % (where.replace('*/', '* /'),), 'static void s%d(Vm *vm)' % idx, '{']
        skip_to = -1
        for op in sel:
            if op.off < skip_to:
                continue
            if op.off in targets:
                lines.append('L%x:;' % op.off)
            n = op.name
            if n == 'Push':
                for v in op.args:
                    if isinstance(v, Reg):
                        if v < self.MAX_REGS:
                            lines.append('    vm_push_reg(vm, %d);' % v)
                        else:
                            lines.append('    vm_push_undef(vm); /* r%d */' % v)
                    elif v is UNDEF:
                        lines.append('    vm_push_undef(vm);')
                    elif v is NULL:
                        lines.append('    vm_push_null(vm);')
                    elif isinstance(v, bool):
                        lines.append('    vm_push_bool(vm, %d);' % v)
                    elif isinstance(v, str):
                        lines.append('    vm_push_str(vm, %d); /* %s */' % (S(v), v.replace('*/', '* /').replace('\n', ' ')[:40]))
                    elif isinstance(v, (int, float)):
                        lines.append('    vm_push_num(vm, %s);' % c_num(v))
                    else:
                        lines.append('    vm_unimpl(vm, "push %s");' % type(v).__name__)
            elif n == 'ConstantPool':
                pass
            elif n == 'If':
                lines.append('    if (vm_pop_bool(vm)) goto L%x;' % op.args[0])
            elif n == 'Jump':
                lines.append('    goto L%x;' % op.args[0])
            elif n == 'End':
                lines.append('    return;')
            elif n == 'Return':
                lines.append('    vm_Return(vm);')
                lines.append('    return;')
            elif n == 'StoreRegister':
                if op.args[0] < self.MAX_REGS:
                    lines.append('    vm_store_reg(vm, %d);' % op.args[0])
                else:
                    lines.append('    vm_unimpl(vm, "register %d");' % op.args[0])
            elif n == 'GotoFrame':
                lines.append('    vm_GotoFrame(vm, %d);' % op.args[0])
            elif n == 'GoToLabel':
                lines.append('    vm_GoToLabel(vm, %d); /* %s */' % (S(op.args[0]), op.args[0]))
            elif n == 'SetTarget':
                lines.append('    vm_SetTarget(vm, %d);' % S(op.args[0]))
            elif n == 'SetTarget2':
                lines.append('    vm_SetTarget2(vm);')
            elif n == 'GotoFrame2':
                lines.append('    vm_GotoFrame2(vm, %d, %d);' % (op.args[0], op.args[1]))
            elif n == 'GetURL':
                lines.append('    vm_GetURL(vm, %d, %d);' % (S(op.args[0]), S(op.args[1])))
            elif n in ('WaitForFrame', 'WaitForFrame2'):
                if n == 'WaitForFrame2':
                    lines.append('    vm_Pop(vm);')
                lines.append('    /* every frame is loaded */')
            elif n in ('DefineFunction', 'DefineFunction2'):
                if n == 'DefineFunction':
                    fname, params, body = op.args
                    nregs, flags, df2 = 4, 0, 0
                    params = [(0, p) for p in params]
                else:
                    fname, params, body, nregs, flags = op.args
                    df2 = 1
                    if nregs > self.MAX_REGS:
                        raise ValueError('%s: %d registers' % (where, nregs))
                blo = op.off + op.size
                bhi = blo + body
                body_ops = [o for o in ops if blo <= o.off < bhi]
                uses_args = any(o.name == 'Push' and 'arguments' in [a for a in o.args if isinstance(a, str)]
                                for o in body_ops)
                fscript = self._func(ops, blo, bhi, '%s / function %s' % (where, fname or '(anon)'))
                fi = len(self.fninfo)
                self.fninfo.append((fscript, S(fname), df2, max(nregs, 4) if not df2 else nregs, flags,
                                    len(self.params), len(params), int(uses_args)))
                for reg, pname in params:
                    self.params.append((S(pname), reg))
                lines.append('    vm_DefineFunction(vm, %d); /* %s */' % (fi, fname))
                skip_to = bhi
            elif n == 'With':
                lines.append('    vm_unimpl(vm, "With");')
            elif n in self.GENERIC:
                lines.append('    vm_%s(vm);' % self.ALIAS.get(n, n))
            else:
                self.unhandled[n] = self.unhandled.get(n, 0) + 1
                lines.append('    vm_unimpl(vm, "%s");' % n)
        # branches may point at the end of the blob or body
        for t in sorted(targets):
            if t >= hi or not any(op.off == t for op in sel):
                if t >= hi:
                    lines.append('L%x:;' % t)
                else:
                    lines.append('L%x:; /* inside an instruction */' % t)
        lines.append('}')
        self.funcs[idx] = '\n'.join(peephole(lines))
        return idx


PUSH_STR = re.compile(r'    vm_push_str\(vm, (\d+)\);( /\*.*\*/)?$')
PUSH_REG = re.compile(r'    vm_push_reg\(vm, (\d+)\);$')
GETMEM_S = re.compile(r'    vm_getmem_s\(vm, (\d+)\);( /\*.*\*/)?$')
IF_POP = re.compile(r'    if \(vm_pop_bool\(vm\)\) goto (L[0-9a-f]+);$')


def peephole(lines):
    """Fuse the commonest pairs of ops into one call: a name pushed and at once
    looked up, a Not that only feeds an If. Same results (vm.c's fused ops fall
    back to the pair on a full stack); fewer calls and less code, which the
    3DS's small instruction cache feels. Lines next to each other only, so no
    branch lands between the two."""
    out = []
    i = 0
    while i < len(lines):
        a = lines[i]
        b = lines[i + 1] if i + 1 < len(lines) else ''
        m = PUSH_STR.match(a)
        if m and b == '    vm_GetVariable(vm);':
            out.append('    vm_getvar_s(vm, %s);%s' % (m.group(1), m.group(2) or ''))
            i += 2
            continue
        if m and b == '    vm_GetMember(vm);':
            out.append('    vm_getmem_s(vm, %s);%s' % (m.group(1), m.group(2) or ''))
            i += 2
            continue
        if m and b == '    vm_CallMethod(vm);':
            out.append('    vm_callmethod_s(vm, %s);%s' % (m.group(1), m.group(2) or ''))
            i += 2
            continue
        if m and b == '    vm_CallFunction(vm);':
            out.append('    vm_callfunc_s(vm, %s);%s' % (m.group(1), m.group(2) or ''))
            i += 2
            continue
        m = IF_POP.match(b)
        if a == '    vm_Not(vm);' and m:
            out.append('    if (!vm_pop_bool(vm)) goto %s;' % m.group(1))
            i += 2
            continue
        out.append(a)
        i += 1
    # then a register's member: push_reg(r); getmem_s(s)
    lines, out, i = out, [], 0
    while i < len(lines):
        a = lines[i]
        b = lines[i + 1] if i + 1 < len(lines) else ''
        m, g = PUSH_REG.match(a), GETMEM_S.match(b)
        if m and g:
            out.append('    vm_getmem_rs(vm, %s, %s);%s' % (m.group(1), g.group(1), g.group(2) or ''))
            i += 2
            continue
        out.append(a)
        i += 1
    return peephole3(out)


PUSH_NUM = re.compile(r'    vm_push_num\(vm, ([^)]+)\);$')
GETVAR_S = re.compile(r'    vm_getvar_s\(vm, (\d+)\);( /\*.*\*/)?$')
CALLMETHOD_S = re.compile(r'    vm_callmethod_s\(vm, (\d+)\);( /\*.*\*/)?$')
CALLFUNC_S = re.compile(r'    vm_callfunc_s\(vm, (\d+)\);( /\*.*\*/)?$')
IF_POP_ANY = re.compile(r'    if \((!?)vm_pop_bool\(vm\)\) goto (L[0-9a-f]+);$')
CMP_OPS = ('Less2', 'Greater', 'Equals2', 'StrictEquals')
ARITH_OPS = ('Add2', 'Subtract', 'Multiply')


def small_count(lit):
    """a pushed argument count: a small whole number, as gen writes it"""
    try:
        v = float(lit)
    except ValueError:
        return None
    return int(v) if v == int(v) and 0 <= v <= 64 else None


def peephole3(lines):
    """Third round, on the second's output: the && / || tests, a call's
    argument count pushed with it, a constant operand or an If fused into the
    comparison or sum it feeds, chains of member reads (x.y, .y.z). Each fused
    op in vm.c falls back to the original sequence near a full stack."""
    out = []
    i = 0
    n = len(lines)
    while i < n:
        a = lines[i]
        b = lines[i + 1] if i + 1 < n else ''
        c = lines[i + 2] if i + 2 < n else ''
        # PushDuplicate; if (!pop_bool) goto L; Pop  ->  && ;  if (pop_bool): ||
        m = IF_POP_ANY.match(b)
        if a == '    vm_PushDuplicate(vm);' and m and c == '    vm_Pop(vm);':
            if m.group(1):
                out.append('    if (!vm_and_b(vm)) goto %s;' % m.group(2))
            else:
                out.append('    if (vm_or_b(vm)) goto %s;' % m.group(2))
            i += 3
            continue
        pn = PUSH_NUM.match(a)
        if pn:
            k = small_count(pn.group(1))
            g, cm = GETVAR_S.match(b), CALLMETHOD_S.match(c)
            if k is not None and g and cm:
                out.append('    vm_callmethod_ngs(vm, %d, %s, %s);%s' % (k, g.group(1), cm.group(1), cm.group(2) or ''))
                i += 3
                continue
            cf = CALLFUNC_S.match(b)
            if k is not None and cf:
                out.append('    vm_callfunc_ns(vm, %d, %s);%s' % (k, cf.group(1), cf.group(2) or ''))
                i += 2
                continue
            for op in CMP_OPS:
                if b == '    vm_%s(vm);' % op:
                    m = IF_POP_ANY.match(c)
                    if m:
                        out.append('    if (%svm_%s_nb(vm, %s)) goto %s;' % (m.group(1), op, pn.group(1), m.group(2)))
                        i += 3
                    else:
                        out.append('    vm_%s_n(vm, %s);' % (op, pn.group(1)))
                        i += 2
                    break
            else:
                for op in ARITH_OPS:
                    if b == '    vm_%s(vm);' % op:
                        out.append('    vm_%s_n(vm, %s);' % (op, pn.group(1)))
                        i += 2
                        break
                else:
                    out.append(a)
                    i += 1
            continue
        m = IF_POP_ANY.match(b)
        if m and any(a == '    vm_%s(vm);' % op for op in CMP_OPS):
            op = a.strip()[3:-5]
            out.append('    if (%svm_%s_b(vm)) goto %s;' % (m.group(1), op, m.group(2)))
            i += 2
            continue
        g, gm = GETVAR_S.match(a), GETMEM_S.match(b)
        if g and gm:
            out.append('    vm_getvm_ss(vm, %s, %s);%s%s' % (g.group(1), gm.group(1), g.group(2) or '', gm.group(2) or ''))
            i += 2
            continue
        g = GETMEM_S.match(a)
        if g and gm:
            out.append('    vm_getmem_ss(vm, %s, %s);%s%s' % (g.group(1), gm.group(1), g.group(2) or '', gm.group(2) or ''))
            i += 2
            continue
        out.append(a)
        i += 1
    return out


# ------------------------------------------------------------------ solid edges

PAD = 2     # shapes.render's transparent border, in pixels


def solid_edges(rgba, w, h):
    """Levels are walls of shapes that meet edge to edge (the airship's 30 px
    planks). Drawn at 0.6x they fall between pixels, and filtering blends each
    one's edge with its transparent border: the sky shows through as a grid of
    lines that Flash, drawing them on whole pixels, never had. Where a shape's
    fill reaches its bounds (a solid edge pixel, nothing drawn in the border),
    copy that edge into the border and inset the image by the border, so the
    edge is drawn whole and filtering blends it only with itself. Other edges
    keep their antialiased border. Returns the new bytes and the insets
    (left, top, right, bottom)."""
    if w <= 2 * PAD or h <= 2 * PAD:
        return rgba, (0, 0, 0, 0)
    a = memoryview(rgba)[3::4]

    def col(x):
        return a[x::w]

    def row(y):
        return a[y * w:(y + 1) * w]

    def solid(line, border):
        return max(line) >= 192 and all(max(b) == 0 for b in border)

    def colpart(x):
        return a[PAD * w + x:(h - PAD) * w:w]
    el = PAD if solid(colpart(PAD), [col(x) for x in range(PAD)]) else 0
    er = PAD if solid(colpart(w - PAD - 1), [col(x) for x in range(w - PAD, w)]) else 0
    et = PAD if solid(row(PAD)[PAD:w - PAD], [row(y) for y in range(PAD)]) else 0
    eb = PAD if solid(row(h - PAD - 1)[PAD:w - PAD], [row(y) for y in range(h - PAD, h)]) else 0
    if not (el or er or et or eb):
        return rgba, (0, 0, 0, 0)
    out = bytearray(rgba)
    stride = w * 4
    for y in range(h):
        o = y * stride
        if el:
            px = out[o + PAD * 4:o + PAD * 4 + 4]
            out[o:o + PAD * 4] = px * PAD
        if er:
            px = out[o + (w - PAD - 1) * 4:o + (w - PAD) * 4]
            out[o + (w - PAD) * 4:o + stride] = px * PAD
    if et:
        src = out[PAD * stride:(PAD + 1) * stride]
        for y in range(PAD):
            out[y * stride:(y + 1) * stride] = src
    if eb:
        src = out[(h - PAD - 1) * stride:(h - PAD) * stride]
        for y in range(h - PAD, h):
            out[y * stride:(y + 1) * stride] = src
    return bytes(out), (el, et, er, eb)


# ------------------------------------------------------------------ scale analysis

def mat_scale(m):
    a, b, c, d = m[0], m[1], m[2], m[3]
    return max(math.hypot(a, b), math.hypot(c, d))


def timelines(swf):
    yield 0, swf.frames
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] == 'sprite':
            yield cid, c['frames']


def placements(swf):
    """Yields (parent id, char id, matrix, op) for every placement and move, with the
    character known for moves (from the earlier placement at that depth)."""
    for tid, frames in timelines(swf):
        at = {}
        for f in frames:
            for op in f['ops']:
                if op['op'] == 'remove':
                    at.pop(op['depth'], None)
                    continue
                if 'char' in op:
                    at[op['depth']] = (op['char'], op.get('matrix', (1, 0, 0, 1, 0, 0)))
                if op['depth'] not in at:
                    continue
                ch, m = at[op['depth']]
                if 'matrix' in op:
                    m = op['matrix']
                    at[op['depth']] = (ch, m)
                yield tid, ch, m, op
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] == 'button':
            for r in c['records']:
                yield cid, r['char'], r['matrix'], r


def max_scales(swf):
    scale = {0: 1.0}
    edges = list(placements(swf))
    for _ in range(12):
        changed = False
        for parent, ch, m, op in edges:
            if parent not in scale:
                continue
            s = scale[parent] * mat_scale(m)
            if s > scale.get(ch, 0) + 1e-6:
                scale[ch] = s
                changed = True
        if not changed:
            break
    return scale


def morph_ratios(swf):
    used = {}
    for parent, ch, m, op in placements(swf):
        c = swf.chars.get(ch)
        if c and c['kind'] == 'morph':
            used.setdefault(ch, set()).add(op.get('ratio', 0))
    return used


# ------------------------------------------------------------------ text

def html_to_text(s):
    s = re.sub(r'(?i)<br\s*/?>', '\n', s)
    s = re.sub(r'(?i)</p>', '\n', s)
    s = re.sub(r'<[^>]*>', '', s)
    s = html.unescape(s)
    return s.rstrip('\n')


FONTS = {'_sans': 0, '_serif': 1, '_typewriter': 2}


# ------------------------------------------------------------------ main

def main():
    swf_path = sys.argv[1]
    no_images = '--no-images' in sys.argv
    swf = SWF(swf_path)
    S = Strings()
    scripts = ScriptTable(S)

    matrices = [(1, 0, 0, 1, 0, 0)]
    mat_idx = {matrices[0]: 0}
    cxforms = [((256, 256, 256, 256), (0, 0, 0, 0))]
    cx_idx = {cxforms[0]: 0}

    def M(m):
        key = tuple(m[:4]) + (m[4] / 20.0, m[5] / 20.0)
        if key not in mat_idx:
            mat_idx[key] = len(matrices)
            matrices.append(key)
        return mat_idx[key]

    def CX(c):
        if c not in cx_idx:
            cx_idx[c] = len(cxforms)
            cxforms.append(c)
        return cx_idx[c]

    events, ops, frames, frame_actions, sound_starts, sprites = [], [], [], [], [], []
    # placement effects (PlaceObject3 filters): glow outlines and colour matrices
    fx_list = [(0, 0.0, 0.0, -1)]     # (glow rgba, glow radius px, strength, colour matrix)
    fx_idx = {fx_list[0]: 0}
    cmats = []
    cm_idx = {}

    def FX(filters):
        glow = (0, 0.0, 0.0)
        cm = -1
        for f in filters:
            if f['type'] == 2 and not (f['flags'] & 0x80):       # outer glow
                c = f['color']
                glow = ((c[0] << 24) | (c[1] << 16) | (c[2] << 8) | c[3], max(f['bx'], f['by']), f['strength'])
            elif f['type'] == 0:                                   # drop shadow: a glow, offset ignored
                c = f['color']
                glow = ((c[0] << 24) | (c[1] << 16) | (c[2] << 8) | c[3], max(f['bx'], f['by']), f['strength'])
            elif f['type'] == 6:
                m = tuple(round(v, 4) for v in f['matrix'])
                ident = (1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0)
                if m != ident:
                    if m not in cm_idx:
                        cm_idx[m] = len(cmats)
                        cmats.append(m)
                    cm = cm_idx[m]
            else:
                report.append('filter type %d ignored' % f['type'])
        key = (glow[0], round(glow[1], 2), round(glow[2], 2), cm)
        if key not in fx_idx:
            fx_idx[key] = len(fx_list)
            fx_list.append(key)
        return fx_idx[key]
    fonts = {cid: c for cid, c in swf.chars.items() if c['kind'] == 'font'}

    def emit_timeline(tid, tframes):
        first = len(frames)
        for fi, f in enumerate(tframes):
            op_first = len(ops)
            for op in f['ops']:
                if op['op'] == 'remove':
                    ops.append(dict(type='OP_REMOVE', flags='0', depth=op['depth']))
                    continue
                fl = []
                o = dict(type='OP_MOVE' if op['move'] else 'OP_PLACE', depth=op['depth'])
                if 'char' in op:
                    fl.append('PF_CHAR')
                    o['ch'] = op['char']
                if 'matrix' in op:
                    fl.append('PF_MATRIX')
                    o['matrix'] = op['matrix']
                if 'cxform' in op:
                    fl.append('PF_CXFORM')
                    o['cxform'] = CX(op['cxform'])
                if 'ratio' in op:
                    fl.append('PF_RATIO')
                    o['ratio'] = op['ratio']
                if 'name' in op:
                    fl.append('PF_NAME')
                    o['name'] = S(op['name'])
                if 'clipdepth' in op:
                    fl.append('PF_CLIP')
                    o['clipdepth'] = op['clipdepth']
                if 'filters' in op:
                    fl.append('PF_FX')
                    o['fx'] = FX(op['filters'])
                if op.get('events'):
                    o['ev_first'] = len(events)
                    for ev in op['events']:
                        mask = 0
                        for e in ev['events']:
                            if e in EVBITS:
                                mask |= EVBITS[e]
                            else:
                                report.append('clip event %s ignored (%s frame %d)' % (e, tid, fi + 1))
                        sidx = scripts.add(ev['code'], '%s frame %d depth %d %s' % (
                            'root' if tid == 0 else 'sprite %d' % tid, fi + 1, op['depth'], '/'.join(ev['events'])))
                        events.append((mask, sidx))
                    o['ev_count'] = len(op['events'])
                o['flags'] = '|'.join(fl) or '0'
                ops.append(o)
            act_first = len(frame_actions)
            for k, a in enumerate(f['actions']):
                frame_actions.append(scripts.add(a, '%s frame %d action %d' % (
                    'root' if tid == 0 else 'sprite %d' % tid, fi + 1, k)))
            snd_first = len(sound_starts)
            for snd in f['sounds']:
                info = snd['info']
                sound_starts.append((snd['sound'], int(info['stop']), int(info['nomultiple']), info.get('loops', 1)))
            # where the actions sit among the frame's tags: Flash runs a frame's
            # tags in order, so clips placed after them load after them
            act_op = f['act_at'][0] if f.get('act_at') else len(ops) - op_first
            frames.append(dict(op_first=op_first, op_count=len(ops) - op_first, act_op=act_op, label=S(f['label']),
                               act_first=act_first, act_count=len(frame_actions) - act_first,
                               snd_first=snd_first, snd_count=len(sound_starts) - snd_first))
        sprites.append((first, len(tframes)))

    chars = {}  # id -> (kind, idx)
    emit_timeline(0, swf.frames)
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] == 'sprite':
            chars[cid] = ('CH_SPRITE', len(sprites))
            emit_timeline(cid, c['frames'])

    # buttons
    brecs, bacts, buttons = [], [], []
    hit_edges = []

    def hit_outline(ch):
        """A hit shape's outline as line segments (pixels): the boundaries
        between filled and empty, for an even-odd point test."""
        import shapes as sm
        c = swf.chars.get(ch)
        if not c or c['kind'] != 'shape':
            return 0, 0
        first = len(hit_edges)
        for layer in sm.edges_of(c['records']):
            for f0, f1, ln, (a, cp, b) in layer['edges']:
                if (f0 != 0) == (f1 != 0):
                    continue
                pts = [a]
                if cp is not None:
                    for k in range(1, 5):
                        t = k / 4.0
                        pts.append(((1 - t) ** 2 * a[0] + 2 * (1 - t) * t * cp[0] + t * t * b[0],
                                    (1 - t) ** 2 * a[1] + 2 * (1 - t) * t * cp[1] + t * t * b[1]))
                else:
                    pts.append(b)
                for p, q in zip(pts, pts[1:]):
                    hit_edges.append((p[0] / 20.0, p[1] / 20.0, q[0] / 20.0, q[1] / 20.0))
        return first, len(hit_edges) - first

    for cid, c in sorted(swf.chars.items()):
        if c['kind'] != 'button':
            continue
        chars[cid] = ('CH_BUTTON', len(buttons))
        rf = len(brecs)
        for r in c['records']:
            ef, en = hit_outline(r['char']) if r['states'] & 8 else (0, 0)
            brecs.append((r['states'], r['char'], r['depth'], M(r['matrix']), CX(r['cxform']), ef, en))
        af = len(bacts)
        for k, a in enumerate(c['actions']):
            bacts.append((a['cond'], scripts.add(a['code'], 'button %d cond %#x' % (cid, a['cond']))))
        buttons.append((rf, len(brecs) - rf, af, len(bacts) - af))

    # texts
    texts = []
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] != 'edittext':
            continue
        chars[cid] = ('CH_TEXT', len(texts))
        font = fonts.get(c.get('font'))
        fkind = FONTS.get(font['name'] if font else '_sans', 0)
        flags = []
        if c['multiline']:
            flags.append('TF_MULTILINE')
        if c['wordwrap']:
            flags.append('TF_WORDWRAP')
        if c['html']:
            flags.append('TF_HTML')
        if c['border']:
            flags.append('TF_BORDER')
        if font and font['bold']:
            flags.append('TF_BOLD')
        txt = c.get('text', '')
        if c['html']:
            txt = html_to_text(txt)
        col = c.get('color', (0, 0, 0, 255))
        texts.append(dict(bounds=c['bounds'], font=fkind, flags='|'.join(flags) or '0',
                          align=c.get('align', 0), height=c.get('height', 240),
                          color=(col[0] << 24) | (col[1] << 16) | (col[2] << 8) | col[3],
                          leading=c.get('leading', 0), var=S(c['var']) if c['var'] else 0,
                          text=S(txt)))

    # shapes, morphs and their images
    scales = max_scales(swf)
    ratios = morph_ratios(swf)
    images, shapes, morph_states, morphs = [], [], [], []
    pak = bytearray()
    total_px = 0
    if not no_images:
        import shapes as shapes_mod
        from shapes import render, morph_at, to_rgba_bytes, text_as_shape
        shapes_mod.JPEG_TABLES = swf.jpegtables

    def add_image_set(shape_def, k):
        nonlocal total_px
        first = len(images)
        if no_images:
            return first, 0
        surf, ox, oy = render(shape_def, k, swf.chars)
        w, h = surf.get_width(), surf.get_height()
        rgba, edge = solid_edges(to_rgba_bytes(surf), w, h)
        total_px += w * h
        px = 1.0 / k
        # images over TILE are cut in TILE-square tiles, so that only the tiles
        # on screen are drawn and uploaded. Neighbours overlap by 2 pixels and
        # each draws its inner part (insets), so filtering leaves no seams.
        # A shape's solid outer edges (see solid_edges) are inset by the pad too.
        el, et, er, eb = edge
        if w <= TILE and h <= TILE:
            xs, ys = [(0, w, el, er)], [(0, h, et, eb)]
        else:
            def cuts(n, e0, e1):
                out, p = [], 0
                while True:
                    end = min(n, p + TILE)
                    lo = e0 if p == 0 else 1
                    hi = e1 if end == n else 1
                    out.append((p, end - p, lo, hi))
                    if end == n:
                        return out
                    p = end - 2
            xs, ys = cuts(w, el, er), cuts(h, et, eb)
        for ty, th, it, ib in ys:
            for tx, tw, il, ir in xs:
                rows = b''.join(rgba[((ty + y) * w + tx) * 4:((ty + y) * w + tx + tw) * 4] for y in range(th))
                if not any(rows[3::4]):
                    continue    # fully transparent tile
                z = zlib.compress(rows, 9)
                images.append((tw, th, ox / 20.0 + tx * px, oy / 20.0 + ty * px, px, len(pak), len(z), il, it, ir, ib))
                pak.extend(z)
        return first, len(images) - first

    def kscale(cid):
        s = scales.get(cid, 1.0)
        return SCREEN_SCALE * min(max(s, 0.25), MAX_SCALE)

    nshapes = sum(1 for c in swf.chars.values() if c['kind'] in ('shape', 'morph', 'statictext'))
    done = 0
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] == 'shape':
            chars[cid] = ('CH_SHAPE', len(shapes))
            f, n = add_image_set(c, kscale(cid))
            shapes.append((c['bounds'], f, n))
        elif c['kind'] == 'statictext':
            chars[cid] = ('CH_SHAPE', len(shapes))
            st = text_as_shape(c, swf.chars) if not no_images else {'bounds': c['bounds']}
            f, n = add_image_set(st, kscale(cid))
            shapes.append((tuple(int(v) for v in st['bounds']), f, n))
        elif c['kind'] == 'morph':
            chars[cid] = ('CH_MORPH', len(morphs))
            sf = len(morph_states)
            for r in sorted(ratios.get(cid, {0})):
                st = morph_at(c, r) if not no_images else {'bounds': c['bounds']}
                f, n = add_image_set(st, kscale(cid))
                morph_states.append((r, len(shapes)))
                shapes.append((tuple(int(v) for v in st['bounds']), f, n))
            morphs.append((c['bounds'], sf, len(morph_states) - sf))
        else:
            continue
        done += 1
        if done % 50 == 0:
            print('shapes %d/%d' % (done, nshapes), file=sys.stderr)

    # fonts: one atlas per (face, bold, screen pixel size) the text fields need
    fonts_out, glyphs_out = [], []
    need = set()
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] != 'edittext':
            continue
        t = texts[chars[cid][1]]
        bold = 'TF_BOLD' in t['flags']
        sc = min(max(scales.get(cid, 1.0), 0.25), MAX_SCALE)
        px = int(round(t['height'] / 20.0 * SCREEN_SCALE * sc))
        need.add((t['font'], bold, max(6, min(px, 64))))
        # the same size at the base scale, for text shown unscaled elsewhere
        need.add((t['font'], bold, max(6, min(int(round(t['height'] / 20.0 * SCREEN_SCALE)), 64))))
    # the port's own screens (sans, regular and bold)
    for px in (10, 11, 13, 16, 22):
        need.add((0, False, px))
        need.add((0, True, px))
    if not no_images:
        from fonts import bake, CHARS
        for face, bold, px in sorted(need):
            rgba, fw, fh, asc, desc, gl = bake(face, bold, px)
            z = zlib.compress(rgba, 9)
            img = len(images)
            images.append((fw, fh, 0.0, 0.0, 1.0, len(pak), len(z)))
            pak.extend(z)
            fonts_out.append((face, int(bold), px, img, asc, desc, len(glyphs_out)))
            for c in CHARS:
                glyphs_out.append(gl[c])

    # sounds (romfs/sounds.pak, made by tools/audio.py)
    sounds = []
    snd_index = {}
    idx_path = os.path.join(ROOT, 'romfs', 'sounds.idx')
    if os.path.exists(idx_path):
        for line in open(idx_path):
            sid, off, ln, rate, samples, music = (int(x) for x in line.split())
            snd_index[sid] = (off, ln, rate, samples, music)
    for cid, c in sorted(swf.chars.items()):
        if c['kind'] == 'sound':
            chars[cid] = ('CH_SOUND', len(sounds))
            sounds.append(snd_index.get(cid, (0, 0, 11025, 0, 0)))

    # ------------------------------------------------------------ write movie.c
    os.makedirs(os.path.join(ROOT, 'source', 'gen'), exist_ok=True)
    o = []
    w = o.append
    w('/* Generated by tools/gen.py from the original SWF. Do not edit. */')
    w('#include "../runtime/flash.h"\n')
    w('const float g_stage_w = %s, g_stage_h = %s, g_fps = %s;' % (swf.width, swf.height, swf.fps))
    bg = swf.bg
    w('const uint32_t g_bgcolor = 0x%02x%02x%02xffu;\n' % (bg[0], bg[1], bg[2]))
    maxid = max(swf.chars) + 1
    w('const int g_nchars = %d;' % maxid)
    w('const FlChar g_chars[%d] = {' % maxid)
    for cid in sorted(chars):
        w('    [%d] = {%s, %d},' % (cid, chars[cid][0], chars[cid][1]))
    w('};\n')
    w('const FlMatrix g_matrices[] = {')
    for m in matrices:
        w('    {%sf, %sf, %sf, %sf, %sf, %sf},' % tuple(repr(float(x)) for x in m))
    w('};\n')
    w('const FlCxform g_cxforms[] = {')
    for mul, add in cxforms:
        w('    {{%d, %d, %d, %d}, {%d, %d, %d, %d}},' % (tuple(mul) + tuple(add)))
    w('};\n')
    w('const FlEvent g_events[] = {')
    for mask, sidx in events or [(0, 0)]:
        w('    {%d, %d},' % (mask, sidx))
    w('};\n')
    # the timelines' tags as a byte stream (see op_decode in clip.c)
    abcd, abcd_idx = [], {}
    stream = bytearray()
    PFB = {'PF_CHAR': 1, 'PF_MATRIX': 2, 'PF_CXFORM': 4, 'PF_RATIO': 8, 'PF_NAME': 16, 'PF_CLIP': 32, 'PF_FX': 64}
    TYPES = {'OP_PLACE': 1, 'OP_MOVE': 2, 'OP_REMOVE': 3}
    op_off = []
    for op in ops:
        op_off.append(len(stream))
        fl = 0
        for f in op.get('flags', '0').split('|'):
            fl |= PFB.get(f, 0)
        if op.get('ev_count'):
            fl |= 128
        stream += struct.pack('<BBH', fl, TYPES[op['type']], op['depth'])
        if fl & 1:
            stream += struct.pack('<H', op['ch'])
        if fl & 2:
            m = op['matrix']
            k = tuple(float(x) for x in m[:4])
            if k not in abcd_idx:
                abcd_idx[k] = len(abcd)
                abcd.append(k)
            tx, ty = int(m[4]), int(m[5])
            stream += struct.pack('<H', abcd_idx[k]) + (tx & 0xffffff).to_bytes(3, 'little') + (ty & 0xffffff).to_bytes(3, 'little')
        if fl & 4:
            stream += struct.pack('<H', op['cxform'])
        if fl & 8:
            stream += struct.pack('<H', op['ratio'])
        if fl & 16:
            stream += struct.pack('<H', op['name'])
        if fl & 32:
            stream += struct.pack('<H', op['clipdepth'])
        if fl & 64:
            stream += struct.pack('<B', op['fx'])
        if fl & 128:
            stream += struct.pack('<HB', op['ev_first'], op['ev_count'])
    op_off.append(len(stream))
    if len(abcd) > 65535 or len(cxforms) > 65535 or len(fx_list) > 255:
        raise ValueError('op stream fields overflow')
    w('const uint32_t g_opstream_len = %d;' % len(stream))
    w('const uint8_t g_opstream[] = {')
    for i in range(0, len(stream), 32):
        w('    ' + ','.join(str(b) for b in stream[i:i + 32]) + ',')
    w('};\n')
    w('const float g_abcd[][4] = {')
    for a in abcd or [(1.0, 0.0, 0.0, 1.0)]:
        w('    {%sf, %sf, %sf, %sf},' % tuple(repr(x) for x in a))
    w('};\n')
    w('const FlFx g_fx[] = {')
    for col, rad, st, cm in fx_list:
        w('    {0x%08xu, %sf, %sf, %d},' % (col, repr(float(rad)), repr(float(st)), cm))
    w('};\n')
    w('const int g_ncmats = %d;' % len(cmats))
    w('const float g_cmats[][20] = {')
    for m in cmats or [(0,) * 20]:
        w('    {%s},' % ', '.join(repr(float(v)) + 'f' for v in m))
    w('};\n')
    max_depth = max([op['depth'] for op in ops] + [1])
    w('const int g_max_depth = %d;\n' % max_depth)
    w('const int g_nexports = %d;' % len(swf.exports))
    w('const FlExport g_exports[] = {')
    for name, cid in sorted(swf.exports.items()) or [('', 0)]:
        w('    {%d, %d},' % (S(name), cid))
    w('};\n')
    w('const int g_nfuncs = %d;' % len(scripts.fninfo))
    w('const FlFunc g_funcs[] = {')
    for fi in scripts.fninfo or [(0, 0, 0, 0, 0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d, %d, %d, %d, %d},' % fi)
    w('};\n')
    w('const FlParam g_params[] = {')
    for pn, reg in scripts.params or [(0, 0)]:
        w('    {%d, %d},' % (pn, reg))
    w('};\n')
    w('const FlFrame g_frames[] = {')
    for f in frames:
        f = dict(f, op_first=op_off[f['op_first']])
        w('    {%(op_first)d, %(op_count)d, %(act_op)d, %(label)d, %(act_first)d, %(act_count)d, %(snd_first)d, %(snd_count)d},' % f)
    w('};\n')
    w('const uint16_t g_frame_actions[] = {%s};\n' % ', '.join(str(x) for x in frame_actions or [0]))
    w('const FlSoundStart g_sound_starts[] = {')
    for s in sound_starts or [(0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d},' % s)
    w('};\n')
    w('const FlSprite g_sprites[] = {')
    for f, n in sprites:
        w('    {%d, %d},' % (f, n))
    w('};\n')
    w('const FlButtonRec g_button_recs[] = {')
    for r in brecs or [(0, 0, 0, 0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d, %d, %d, %d},' % r)
    w('};\n')
    w('const float g_hit_edges[][4] = {')
    for e in hit_edges or [(0, 0, 0, 0)]:
        w('    {%sf, %sf, %sf, %sf},' % tuple(repr(float(v)) for v in e))
    w('};\n')
    w('const FlButtonAct g_button_acts[] = {')
    for a in bacts or [(0, 0)]:
        w('    {%d, %d},' % a)
    w('};\n')
    w('const FlButton g_buttons[] = {')
    for b in buttons or [(0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d},' % b)
    w('};\n')
    w('const FlText g_texts[] = {')
    for t in texts:
        b = t['bounds']
        w('    {{%d, %d, %d, %d}, %d, %s, %d, %d, 0x%08xu, %d, %d, %d},' % (
            b[0], b[1], b[2], b[3], t['font'], t['flags'], t['align'], t['height'], t['color'],
            t['leading'], t['var'], t['text']))
    w('};\n')
    w('const int g_nimages = %d;' % len(images))
    w('const FlImage g_images[] = {')
    for im in images or [(0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0)]:
        im = tuple(im) + (0,) * (11 - len(im))   # font atlases have no insets
        w('    {%d, %d, %sf, %sf, %sf, %d, %d, %d, %d, %d, %d},' % (im[0], im[1], repr(float(im[2])), repr(float(im[3])),
                                                           repr(float(im[4])), im[5], im[6], im[7], im[8], im[9], im[10]))
    w('};\n')
    w('const FlShape g_shapes[] = {')
    for b, f, n in shapes:
        w('    {{%d, %d, %d, %d}, %d, %d},' % (b[0], b[1], b[2], b[3], f, n))
    w('};\n')
    w('const FlMorphState g_morph_states[] = {')
    for r, s in morph_states or [(0, 0)]:
        w('    {%d, %d},' % (r, s))
    w('};\n')
    w('const FlMorph g_morphs[] = {')
    for b, f, n in morphs or [((0, 0, 0, 0), 0, 0)]:
        w('    {{%d, %d, %d, %d}, %d, %d},' % (b[0], b[1], b[2], b[3], f, n))
    w('};\n')
    w('const FlSound g_sounds[] = {')
    for off, ln, rate, samples, music in sounds or [(0, 0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d, %d},' % (off, ln, rate, samples, music))
    w('};\n')
    w('const int g_nfonts = %d;' % len(fonts_out))
    w('const FlFont g_fonts[] = {')
    for f in fonts_out or [(0, 0, 0, 0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d, %d, %d, %d},' % f)
    w('};\n')
    w('const FlGlyph g_glyphs[] = {')
    for x, y, gw, gh, l, t, adv in glyphs_out or [(0, 0, 0, 0, 0, 0, 0)]:
        w('    {%d, %d, %d, %d, %d, %d, %sf},' % (x, y, gw, gh, l, t, repr(float(adv))))
    w('};\n')
    w('const int g_nstrings = %d;' % len(S.lst))
    w('const char *const g_strings[] = {')
    for s in S.lst:
        w('    %s,' % c_str(s))
    w('};')
    open(os.path.join(ROOT, 'source', 'gen', 'movie.c'), 'w').write('\n'.join(o) + '\n')

    so = ['/* Generated by tools/gen.py: the movie\'s AVM1 bytecode, recompiled. Do not edit. */',
          '#include "../runtime/flash.h"', '']
    so.extend(scripts.funcs)
    so.append('')
    so.append('const int g_nscripts = %d;' % len(scripts.funcs))
    so.append('const FlScript g_scripts[] = {')
    for i in range(len(scripts.funcs)):
        so.append('    s%d,' % i)
    so.append('};')
    open(os.path.join(ROOT, 'source', 'gen', 'scripts.c'), 'w').write('\n'.join(so) + '\n')

    if not no_images:
        os.makedirs(os.path.join(ROOT, 'romfs'), exist_ok=True)
        open(os.path.join(ROOT, 'romfs', 'shapes.pak'), 'wb').write(pak)

    os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    rep = ['scripts: %d' % len(scripts.funcs), 'ops: %d' % len(ops), 'frames: %d' % len(frames),
           'images: %d, %.2f Mpx, pak %.1f MB' % (len(images), total_px / 1e6, len(pak) / 1e6),
           'morph states: %d' % len(morph_states), 'strings: %d' % len(S.lst),
           'functions: %d' % len(scripts.fninfo), 'fx: %d, colour matrices %d' % (len(fx_list), len(cmats)),
           'unhandled ops: %r' % scripts.unhandled] + report
    open(os.path.join(ROOT, 'build', 'gen_report.txt'), 'w').write('\n'.join(rep) + '\n')
    print('\n'.join(rep[:8]))


if __name__ == '__main__':
    main()

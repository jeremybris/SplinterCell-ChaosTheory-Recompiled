# Reads the engine's script functions out of a snapshot (tools/snap.sh).
# usage: python tools/ubc.py <snap> <class>[.<state>][.<function>] ...    no function: lists them;  also  <snap> grep <text>
import sys, struct
sys.path.insert(0, 'tools')
from uobj import Snap
s = Snap(sys.argv[1]); U = s.u
nm = lambda i: s.fname(i) if s.vs else s.rd(U(U(0x5cd588) + 4 * i) + 0xC, 64).split(b'\0')[0].decode('latin1')
native = {}
def on(o): return s.name(o) if o else 'None'
SCRIPT = None
class R:
    def __init__(r, b): r.b, r.p = b, 0
    def u8(r): r.p += 1; return r.b[r.p - 1]
    def u16(r): r.p += 2; return struct.unpack_from('<H', r.b, r.p - 2)[0]
    def u32(r): r.p += 4; return struct.unpack_from('<I', r.b, r.p - 4)[0]
    def f(r): r.p += 4; return round(struct.unpack_from('<f', r.b, r.p - 4)[0], 4)
    def parms(r):
        a = []
        while r.b[r.p] != 0x16: a.append(r.e())
        r.p += 1; return '(' + ', '.join(a) + ')'
    def e(r):
        t = r.u8(); e = r.e
        if t in (0, 1): return on(r.u32())
        if t == 2: return 'default.' + on(r.u32())
        if t == 4: return 'return ' + e()
        if t == 5: r.u8(); return 'switch ' + e()
        if t == 6: return 'goto %X' % r.u16()
        if t == 7: w = r.u16(); return 'if !(%s) goto %X' % (e(), w)
        if t == 8: return 'stop'
        if t == 9: r.u16(); return 'assert ' + e()
        if t == 0xA:
            w = r.u16(); return 'default:' if w == 0xFFFF else 'case %s: (next %X)' % (e(), w)
        if t == 0xB: return ''
        if t == 0xC:
            a = []
            while True:
                n, o = r.u32(), r.u32()
                if nm(n) == 'None': break
                a.append('%s@%X' % (nm(n), o))
            return 'labels ' + ' '.join(a)
        if t == 0xD: return 'goto label ' + e()
        if t == 0xE: return e()
        if t in (0xF, 0x14): a = e(); return a + ' = ' + e()
        if t in (0x10, 0x1A): i = e(); return e() + '[' + i + ']'
        if t == 0x11: return 'new(%s, %s, %s) %s' % (e(), e(), e(), e())
        if t in (0x12, 0x19): a = e(); r.u16(); r.u8(); return a + ('.static.' if t == 0x12 else '.') + e()
        if t == 0x13: c = on(r.u32()); return 'class<%s>(%s)' % (c, e())
        if t == 0x16: return ')'
        if t == 0x17: return 'self'
        if t == 0x18: r.u16(); return e()
        if t in (0x1B, 0x38): n = nm(r.u32()); return n + r.parms()
        if t == 0x1C: n = on(r.u32()); return n + r.parms()
        if t == 0x1D: return str(struct.unpack('<i', struct.pack('<I', r.u32()))[0])
        if t == 0x1E: return str(r.f())
        if t == 0x1F:
            z = r.b.index(0, r.p); v = r.b[r.p:z].decode('latin1'); r.p = z + 1; return '"' + v + '"'
        if t == 0x20: return on(r.u32())
        if t == 0x21: return "'" + nm(r.u32()) + "'"
        if t == 0x22: return 'rot(%d,%d,%d)' % (r.u32(), r.u32(), r.u32())
        if t == 0x23: return 'vect(%s,%s,%s)' % (r.f(), r.f(), r.f())
        if t in (0x24, 0x2C): return str(r.u8())
        if t in (0x25, 0x26): return str(t - 0x25)
        if t in (0x27, 0x28): return str(t == 0x27)
        if t == 0x29: return on(r.u32())
        if t == 0x2A: return 'None'
        if t == 0x2D: return e()
        if t == 0x2E: c = on(r.u32()); return '%s(%s)' % (c, e())
        if t == 0x2F: a = e(); return 'foreach %s until %X' % (a, r.u16())
        if t == 0x30: return 'iterator pop'
        if t == 0x31: return 'iterator next'
        if t in (0x32, 0x33): r.u32(); a = e(); return '(%s %s %s)' % (a, '==' if t == 0x32 else '!=', e())
        if t == 0x34:
            v = ''
            while (c := r.u16()): v += chr(c)
            return '"' + v + '"'
        if t == 0x36: m = on(r.u32()); return e() + '.' + m
        if t == 0x37: return e() + '.length'
        if t == 0x39: r.u8(); return e()
        if t in (0x40, 0x41): return '%s.%s(%s, %s)' % (e(), 'insert' if t == 0x40 else 'remove', e(), e())
        if s.vs and t == 0x43: a = on(r.u32()); return a + '<%s>' % nm(r.u32()) + r.parms()
        if s.vs and t == 0x44: return 'delegate ' + nm(r.u32())
        if s.vs and t == 0x45: a = e(); return a + ' = ' + e()
        if s.vs and t >= 0x46:  # calls by number begin lower than in the campaign
            i = t if t >= 0x56 else ((t - 0x46) << 8) + r.u8()
            if i in OPS:
                x, y = e(), e(); r.u8(); return '(%s %s %s)' % (x, OPS[i], y)
            return native.get(i, 'native%d' % i) + r.parms()
        if t >= 0x60:
            i = t if t >= 0x70 else ((t - 0x60) << 8) + r.u8()
            return native.get(i, 'native%d' % i) + r.parms()
        return '?%02X' % t
def script(o): return s.rd(U(o + 0x3C), U(o + 0x40)) if 0 < U(o + 0x40) < 60000 else b''
F = [o for o in s.O if o and s.cls(o) in ('Function', 'State')]
for o in F:
    if s.cls(o) == 'Function' and U(o + 0x5C) & 0xFFFF: native[U(o + 0x5C) & 0xFFFF] = s.name(o)
if s.vs:
    OPS = dict(zip(range(86, 98), '- << >> < > <= >= == != & ^ |'.split()))
    OPS.update({98: '*=', 99: '/=', 100: '+=', 101: '-=', 107: '&&', 108: '^^', 110: '==b', 111: '!=b', 112: '||', 113: '*=', 114: '/=', 115: '+=', 116: '-=', 122: '>>>', 124: '*', 125: '/', 126: '+',
        132: 'cross', 142: '==', 203: '!=', 150: '==', 155: '!=', 151: '<', 152: '>', 156: '<=', 157: '>=', 158: '==', 159: '!=', 168: '$', 148: '@', 170: '**', 171: '*', 172: '/', 173: '%', 174: '+', 175: '-', 176: '<', 177: '>', 178: '<=', 179: '>=',
        180: '==', 210: '~=', 181: '!=', 182: '*=', 183: '/=', 184: '+=', 185: '-=', 186: '>>', 187: '<<', 212: '*', 213: '*', 252: '*v', 214: '/', 215: '+', 216: '-', 217: '==', 218: '!=', 219: 'dot', 220: 'cross', 221: '*=', 222: '/=', 223: '+=', 224: '-=',
        225: '*', 226: '/', 227: '*=', 228: '/=', 245: '+', 246: '-', 247: '+=', 248: '-=', 254: '==', 255: '!='})
    native.update({102: 'preinc', 103: 'predec', 104: 'postinc', 105: 'postdec', 109: '!', 117: 'preinc', 118: 'predec', 119: 'postinc', 120: 'postdec', 121: '~', 123: '-', 106: 'Rand', 129: 'Lerp', 140: 'Min', 144: 'Max', 145: 'Clamp', 146: 'Abs', 147: 'Sin', 149: 'FMin', 244: 'FMax', 188: 'Cos', 189: 'Tan',
        190: 'Atan', 193: 'Sqrt', 195: 'FRand', 134: 'VSize', 135: 'Normal', 137: 'VRand', 169: '-', 211: '-v', 194: 'Square', 130: 'FClamp?', 131: 'FClamp2?', 141: 'IsA', 143: 'ClassIsChildOf', 153: 'Enable?', 154: 'Disable?', 196: 'Len', 197: 'InStr', 127: 'Mid', 128: 'Left', 234: 'Right', 231: 'Log', 232: 'Warn', 236: 'IsInState'})
def show(o):
    b = script(o); print('== %X %s %s, %d bytes' % (o, s.cls(o), s.full(o), len(b))); r = R(b)
    while r.p < len(b):
        a = r.p
        try: t = r.e()
        except Exception as x: print('  %X !! %r %s' % (a, x, b[a:a + 24].hex())); break
        if t: print('  %X %s' % (a, t))
if __name__ == '__main__':
    if sys.argv[2] == 'all':
        for o in F: show(o)
    elif sys.argv[2] == 'raw':
        o = int(sys.argv[3], 16)
        for i in range(0, 0xA0, 4): print('+%X %X' % (i, U(o + i)), end='  ')
        print()
    elif sys.argv[2] == 'grep':
        import io, contextlib
        for o in F:
            f = io.StringIO()
            with contextlib.redirect_stdout(f): show(o)
            for l in f.getvalue().splitlines():
                if any(t.lower() in l.lower() for t in sys.argv[3:]): print(s.full(o), l)
    else:
        for want in sys.argv[2:]:
            w = want.lower(); hit = [o for o in F if s.full(o).lower().endswith('.' + w)]
            for o in hit: show(o)
            if not hit or s.cls(hit[0]) == 'State':
                print(' '.join(s.full(o).split('.', 1)[1] for o in F if ('.' + w + '.') in s.full(o).lower() + '.'))

"""The open Versus menu page's widgets from a memory snapshot: python -P tools/vpage.py <name in analysis/mem>"""
import struct, sys
n = sys.argv[1]; b = open(f'analysis/mem/{n}.bin', 'rb').read()
R = [tuple(int(x, 16) for x in l.split()) for l in open(f'analysis/mem/{n}.txt').read().splitlines()[1:] if l.strip()]
def rd(a, k):
    for s, z, o in R:
        if s <= a < s + z: return b[o + a - s:o + a - s + min(k, s + z - a)].ljust(k, b'\0')
    return bytes(k)
u = lambda a: struct.unpack('<I', rd(a, 4))[0]
f = lambda a: struct.unpack('<f', rd(a, 4))[0]
def show(a, k):
    for i in range(0, k, 32): print('   %03X ' % i, ' '.join('%08X' % u(a + i + j) for j in range(0, 32, 4)), ' '.join('%.4g' % f(a + i + j) if 1e-3 < abs(f(a + i + j)) < 1e5 else '.' for j in range(0, 32, 4)))
if __name__ == '__main__':
    top = u(0x3a10c8); page = u(0x3de2b4 + 4 * top); ui = u(page + 0x28)
    print('page %X vtable %X ui %X enabled equipment %X' % (page, u(page), ui, u(0x3de2b0))); show(page, 0x120); print('ui'); show(ui, 0x80)
    for i, p in enumerate(range(u(ui + 12), u(ui + 16), 4)):
        w = u(p); print(i, '%X' % w, 'vt %X' % u(w), 'flags %02X' % rd(w + 0xb8, 1)[0], rd(u(w + 0xc), 48).replace(b'\0', b'')[:40] if u(w + 0xc) else '')
        if len(sys.argv) > 2 and str(i) in sys.argv[2].split(','): show(w, 0x100)

"""Writes one program's whole disassembly, a function after the other, to out/<which>.asm for grep: python tools/asm.py campaign"""
import sys
a = sys.argv; sys.argv = ['fn.py', a[1]]
exec(open('tools/fn.py').read().split('for a in sys.argv[2:]')[0])
with open(f'out/{a[1]}.asm', 'w') as f:
    for i, s in enumerate(starts):
        e = starts[i + 1] if i + 1 < len(starts) else s + 0x400
        o = off(s)
        if o is None: continue
        f.write(f'==== {s:06X}\n')
        for k in md.disasm_lite(d[o:o + e - s], s): f.write('%06X %s %s\n' % k[0:1] + () if 0 else '%06X %s %s\n' % (k[0], k[2], k[3]))

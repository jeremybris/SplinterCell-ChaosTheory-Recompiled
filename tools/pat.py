"""Finds PC code patterns in an Xbox program by likeness: python tools/pat.py campaign <regex on 'mnemonic operands'> ... prints functions by how many of the patterns each holds."""
import sys, re
a = sys.argv; pats = [re.compile(p) for p in a[2:]]; sys.argv = ['fn.py', a[1]]
exec(open('tools/fn.py').read().split('for a in sys.argv[2:]')[0])
R = []
for i, s in enumerate(starts):
    e = starts[i + 1] if i + 1 < len(starts) else s + 0x400
    o = off(s)
    if o is None or e - s > 0x8000: continue
    L = ['%s %s' % (k[2], k[3]) for k in md.disasm_lite(d[o:o + e - s], s)]
    n = sum(any(p.search(l) for l in L) for p in pats)
    if n: R.append((n, -(e - s), s))
R.sort(reverse=True)
for n, z, s in R[:14]: print('%06X size %d holds %d/%d' % (s, -z, n, len(pats)))

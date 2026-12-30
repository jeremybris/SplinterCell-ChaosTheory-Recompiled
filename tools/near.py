"""Finds runs of instructions: python tools/near.py campaign <span> <regex> <regex>... lists places where every pattern matches within <span> instructions of the first, with the lines."""
import sys, re
a = sys.argv; span = int(a[2]); pats = [re.compile(p) for p in a[3:]]; sys.argv = ['fn.py', a[1]]
exec(open('tools/fn.py').read().split('for a in sys.argv[2:]')[0])
for i, s in enumerate(starts):
    e = starts[i + 1] if i + 1 < len(starts) else s + 0x400
    o = off(s)
    if o is None or e - s > 0x8000: continue
    L = [(k[0], '%s %s' % (k[2], k[3])) for k in md.disasm_lite(d[o:o + e - s], s)]
    for n, (at, l) in enumerate(L):
        if pats[0].search(l) and all(any(p.search(x[1]) for x in L[max(0, n - span):n + span]) for p in pats[1:]):
            print('## in %06X at %06X' % (s, at))

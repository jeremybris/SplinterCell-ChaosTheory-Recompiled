"""Lists functions whose code holds all the given patterns (regex on 'mnemonic operands'): python tools/scan.py campaign <regex>..."""
import sys, re, bisect; a=sys.argv; pats=[re.compile(p) for p in a[2:]]
sys.argv=['fn.py',a[1]]
import io, contextlib
exec(open('tools/fn.py').read().split('for a in sys.argv[2:]')[0])
t=[(v,v+vs) for _,v,vs,r,rs in secs][0]
for i,s in enumerate(starts):
    e=starts[i+1] if i+1<len(starts) else s+0x400
    o=off(s)
    if o is None or e-s>0x8000: continue
    L=['%s %s'%(k[2],k[3]) for k in md.disasm_lite(d[o:o+e-s],s)]
    if all(any(p.search(l) for l in L) for p in pats): print('%06X %d'%(s,e-s))

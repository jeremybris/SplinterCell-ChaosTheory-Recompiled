"""Callers of a function or users of an address: python tools/xref.py campaign|versus|frontend <hex>..."""
import re,glob,sys
T=[t.upper().lstrip('0X').rjust(1,'0') for t in sys.argv[2:]]
pats={t:re.compile(r'0x0*'+t+r'\b',re.I) for t in T}
for f in sorted(glob.glob(f'generated/{sys.argv[1]}/x86_recomp.*.cpp'),key=lambda f:int(f.split('.')[-2])):
    fn=None
    for l in open(f):
        if l.startswith('X86_FUNC('): fn=re.search(r'sub_([0-9A-F]+)',l)[1]
        elif l.startswith('\t// '):
            for t,p in pats.items():
                if p.search(l): print(t,'in',fn,l[4:].strip())

"""Versus's classes: fields with offset, type and default. python tools/vclass.py <snap> all > file, or a class id"""
import sys,struct
sys.path.insert(0,'tools')
from uobj import Snap
s=Snap(sys.argv[1]);U=s.u
C=[o for o in s.O if s.cls(o)=='Class']
def default(c):
    z=U(c+0x34)
    for i in range(0x80,0x140,4):
        if U(c+i+4)==z and U(c+i)>0x400000: return U(c+i)
    return 0
def fields(c):
    f=U(c+0x30) if False else 0; r=[]
    for o in s.O:
        if U(o+0x18)==c and s.cls(o).endswith('Property'): r.append(o)
    return r
KIDS={}
for o in s.O: KIDS.setdefault(U(o+0x18),[]).append(o)
def show(c):
    d=default(c); print('== %X class %s extends %s size %X defaults %X'%(c,s.full(c),s.name(U(c+0x28)) if U(c+0x28) else '-',U(c+0x34),d))
    base=U(c+0x28)
    for o in sorted((o for o in KIDS.get(c,[]) if s.cls(o).endswith('Property')),key=lambda o:(U(o+0x3C),U(o+0x60))):
        t=s.cls(o)[:-8]; a=U(o+0x3C); n=U(o+0x30)&0xFFFF; v=[]
        for i in range(min(n,12)):
            if t=='Byte': v.append(s.rd(d+a+i,1)[0] if d else 0)
            elif t=='Float': v.append(round(struct.unpack('<f',s.rd(d+a+4*i,4))[0],4) if d else 0)
            elif t=='Bool': v.append(bool(U(d+a)&U(o+0x60)) if d else 0)
            elif t=='Int': v.append(struct.unpack('<i',struct.pack('<I',U(d+a+4*i)))[0] if d else 0)
            elif t in('Object','Class'): x=U(d+a+4*i) if d else 0; v.append(s.name(x) if x in s.S else hex(x))
            elif t=='Str': p=U(d+a); m=U(d+a+4); v.append(s.rd(p,min(m,60)*(2 if False else 1)))
            elif t=='Struct': v.append([round(x,3) if 1e-3<abs(x)<1e7 else hex(y) for x,y in zip(struct.unpack('<3f',s.rd(d+a+12*i,12)),struct.unpack('<3I',s.rd(d+a+12*i,12)))] if d else 0)
        print('  +%X%s %s %s%s = %s'%(a,'&%X'%U(o+0x60) if t=='Bool' else '',t,s.name(o),'[%d]'%n if n>1 else '',v if n>1 else (v[0] if v else '')))
if __name__=='__main__':
    if not hasattr(s,'S'): s.S=set(s.O)
    for c in C:
        if sys.argv[2]=='all' or s.name(c) in sys.argv[2:]: show(c)

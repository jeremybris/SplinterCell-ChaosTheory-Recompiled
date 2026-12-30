"""Engine objects of the campaign in a memory snapshot (tools/snap.sh).
uobj.py <snap> list <name part> [class part]  | dump <hex|name> [filter]  | props <class> [filter]  | funcs <class>  | vt <hex object> [count]"""
import struct,sys
from pathlib import Path
root=Path(__file__).resolve().parent.parent
GN,GO=0x5CD588,0x581ACC
KNOWN={0:'None',1:'ByteProperty',2:'IntProperty',3:'BoolProperty',4:'FloatProperty',5:'ObjectProperty',6:'NameProperty',7:'DelegateProperty',8:'ClassProperty',9:'ArrayProperty',0xA:'StructProperty',0xD:'StrProperty',0x56:'Struct',0x66:'State',0x67:'Function',0x281:'Enum',0x2A5:'Class',0x22D:'Texture'}
class Snap:
    def __init__(s,n):
        s.vs=n.startswith('vs')  # of Versus, whose names are numbers only
        GN,GO=(0,0x3B8C9C) if s.vs else (0x5CD588,0x581ACC)
        s.b=(root/f'analysis/mem/{n}.bin').read_bytes()
        s.R=[tuple(int(x,16) for x in l.split()) for l in (root/f'analysis/mem/{n}.txt').read_text().splitlines()[1:] if l.strip()]
        s.names,s.nn=(0,0) if s.vs else (s.u(GN),s.u(GN+4)); s.nc={}
        p,k=s.u(GO),s.u(GO+4); s.O=[o for o in struct.unpack(f'<{k}I',s.rd(p,4*k)) if o]; s.S=set(s.O)
    def rd(s,a,n):
        for g,k,o in s.R:
            if g<=a<g+k: return s.b[o+a-g:o+min(a-g+n,k)].ljust(n,b'\0')
        return b'\0'*n
    def u(s,a): return struct.unpack('<I',s.rd(a,4))[0]
    def fname(s,i):
        if s.vs: return KNOWN.get(i,'n%X'%i)
        if i not in s.nc: s.nc[i]=s.rd(s.u(s.names+4*i)+12,64).split(b'\0')[0].decode('latin1') if i<s.nn else '?%x'%i
        return s.nc[i]
    def name(s,o): return s.fname(s.u(o+0x20)) if o in s.S else ('0' if not o else '?%x'%o)
    def cls(s,o): return s.name(s.u(o+0x24))
    def full(s,o):
        n=s.name(o); p=s.u(o+0x18) if o in s.S else 0
        while p in s.S: n=s.name(p)+'.'+n; p=s.u(p+0x18)
        return n
    def find(s,n): return [int(n,16)] if n.lower().startswith('0x') else [o for o in s.O if s.name(o).lower()==n.lower()]
    def supers(s,c):
        while c in s.S: yield c; c=s.u(c+0x28)
    def children(s,c):
        k=s.u(c+0x34)
        for f in (0x34,0x4c,0x50):
            pass
        k=s.u(c+0x34); seen=set()
        while k in s.S and k not in seen: seen.add(k); yield k; k=s.u(k+0x2c)
    def props(s,c):
        for k in s.supers(c):
            for p in s.children(k):
                if s.cls(p).endswith('Property'): yield k,p
    def value(s,p,a):
        t=s.cls(p)
        if t=='BoolProperty': return bool(s.u(a)&s.u(p+0x4c))
        if t=='FloatProperty': return '%g'%struct.unpack('<f',s.rd(a,4))[0]
        if t=='IntProperty': return struct.unpack('<i',s.rd(a,4))[0]
        if t=='ByteProperty': return s.rd(a,1)[0]
        if t=='NameProperty': return s.fname(s.u(a))
        if t in('ObjectProperty','ClassProperty'): return s.name(s.u(a))+' %X'%s.u(a)+(' '+s.cls(s.u(a)) if s.u(a) in s.S else '')
        if t=='StructProperty': return ' '.join('%g'%x for x in struct.unpack('<3f',s.rd(a,12)))+' | %08X %08X %08X'%struct.unpack('<3I',s.rd(a,12))
        if t=='StrProperty': return repr(s.rd(s.u(a),120).decode('utf-16le','replace').split('\0')[0]) if s.u(a+4) else "''"
        return '%08X %08X %08X'%struct.unpack('<3I',s.rd(a,12))
if __name__=='__main__':
    s=Snap(sys.argv[1]); cmd=sys.argv[2]; a=sys.argv[3] if len(sys.argv)>3 else ''; f=(sys.argv[4] if len(sys.argv)>4 else '').lower()
    if cmd=='list':
        for o in s.O:
            if a.lower() in s.full(o).lower() and f in s.cls(o).lower(): print('%X'%o,s.cls(o),s.full(o),'vt %X'%s.u(o))
    if cmd=='vt':
        v=s.u(int(a,16)); n=int(f or 64)
        for i in range(0,n,8): print('+%X'%(i*4),' '.join('%06X'%s.u(v+4*(i+j)) for j in range(8)))
    if cmd in('dump','props'):
        for o in s.find(a):
            if cmd=='props' and s.cls(o)!='Class': continue
            print('== %X'%o,s.cls(o),s.full(o))
            for k,p in s.props(o if cmd=='props' else s.u(o+0x24)):
                if f and f not in s.name(p).lower() and f!=s.name(k).lower(): continue
                off=s.u(p+0x3c); dim=s.u(p+0x34)&0xffff; m=' &%X'%s.u(p+0x4c) if s.cls(p)=='BoolProperty' else ''
                print('+%X%s %s.%s %s%s'%(off,m,s.name(k),s.name(p),s.cls(p)[:-8],'[%d]'%dim if dim>1 else ''), '= '+str(s.value(p,o+off)) if cmd=='dump' else '')
    if cmd=='funcs':
        for o in s.find(a):
            if s.cls(o)!='Class': continue
            for k in s.children(o):
                if s.cls(k) in('Function','State'): print('%X'%k,s.cls(k),s.name(k),['%X'%s.u(k+i) for i in range(0x60,0x80,4)])

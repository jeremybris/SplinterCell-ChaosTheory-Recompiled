"""Finds state that tells play from pause in captures of tools/snap.sh.
usage: memdiff.py <update-input vtable slot, hex> [size]"""
import struct,sys,numpy as np
def load(n):
    b=open(f'analysis/mem/{n}.bin','rb').read()
    R=[tuple(int(x,16) for x in l.split()) for l in open(f'analysis/mem/{n}.txt').read().splitlines()[1:] if l.strip()]
    return b,R
def rd(M,a,n):
    for s,k,o in M[1]:
        if s<=a<s+k: return M[0][o+a-s:o+a-s+min(n,s+k-a)]
    return b''
def u(M,a):
    r=rd(M,a,4); return struct.unpack('<I',r)[0] if len(r)==4 else 0
slot=int(sys.argv[1],16); size=int(sys.argv[2],16) if len(sys.argv)>2 else 0x1400
A={n:load(n) for n in ('play1','pause1','play2','pause2','play3')}
P=A['play1']; vp=None
for s,k,o in P[1]:
    if s>=0x80000000: continue
    w=np.frombuffer(P[0][o:o+(k&~3)],'<u4')
    for i in np.nonzero((w<=slot)&(w>slot-0x140)&(w%4==0))[0]:
        a=s+int(i)*4
        if a<0x600000: continue
        cl=u(P,a+0x18); en=u(P,cl+0x28) if cl else 0; inp=u(P,a+0x5c)
        if cl and en and inp and u(P,inp+0xebc) in(0,1): vp=a; print('viewport %X vtable %X client %X engine %X input %X actor %X'%(a,w[i],cl,en,inp,u(P,a+0x30)))
if vp:
    cl=u(P,vp+0x18); en=u(P,cl+0x28)
    objs={'viewport':vp,'client':cl,'engine':en,'input':u(P,vp+0x5c),'actor':u(P,vp+0x30),'console':u(P,vp+0x34)}
    for off in (0x34,0x38,0x3c,0x40,0x44,0x48,0x4c,0x50): objs['engine+%X'%off]=u(P,en+off)
    for off in (0x60,0x64,0x68,0x6c,0x70): objs['viewport+%X'%off]=u(P,vp+off)
    for n,b in objs.items():
        if b<0x10000: continue
        V={k:np.frombuffer(rd(m,b,size).ljust(size,b'\0'),'<u4') for k,m in A.items()}
        same=(V['play1']==V['play2'])&(V['play2']==V['play3'])&(V['pause1']==V['pause2'])&(V['play1']!=V['pause1'])
        for i in np.nonzero(same)[0][:12]: print('%-13s %X +%X play %X pause %X'%(n,b,i*4,V['play1'][i],V['pause1'][i]))

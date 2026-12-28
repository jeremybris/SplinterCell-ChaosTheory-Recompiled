"""Versus: what a stick turn (w0 w1 w2), a look up (w3) and the pause menu (wp) change in the viewport's controller."""
src=open('tools/memdiff.py').read().split("slot=int")[0]; exec(src)
N=['w0','w1','w2','w3','wp']; M=[load(n) for n in N]; slot=0x346b44
P=M[0]; vp=None
for s,k,o in P[1]:
    if s>=0x80000000: continue
    w=np.frombuffer(P[0][o:o+(k&~3)],'<u4')
    for i in np.nonzero((w<=slot)&(w>slot-0x140)&(w%4==0))[0]:
        a=s+int(i)*4
        if a<0x480000: continue
        cl=u(P,a+0x18); en=u(P,cl+0x28) if cl else 0; ac=u(P,a+0x30)
        if cl and en and ac and u(P,a+0x68): vp=a; print('viewport %X vt %X client %X engine %X actor %X actor vt %X'%(a,w[i],cl,en,ac,u(P,ac)))
A=[u(m,vp+0x30) for m in M]; print('actors',[hex(a) for a in A])
V=[np.frombuffer(rd(m,a,0x1800).ljust(0x1800,b'\0'),'<i4') for m,a in zip(M,A)]; F=[v.view('<f4') for v in V]
for i in range(0x600):
    a,b,c,d,p=[int(v[i]) for v in V]
    if b!=a and c!=b and abs(a)<1<<20 and abs(b)<1<<20 and abs(c)<1<<20: print('turn int +%X'%(i*4),a,b,c,d,p)
    elif d!=c and a==b==c and abs(c)<1<<20 and abs(d)<1<<20: print('look int +%X'%(i*4),a,b,c,d,p)
    f=[float(x[i]) for x in F]
    if f[0]!=f[1]!=f[2] and all(1e-3<abs(x)<1e5 for x in f[:4]): print('float +%X'%(i*4),['%.4g'%x for x in f])
    if a==b==c==d!=p: print('pause +%X %X %X'%(i*4,a&0xffffffff,p&0xffffffff))
for nm,off in (('viewport',None),):
    W=[np.frombuffer(rd(m,vp,0x500),'<u4') for m in M]
    for i in range(0x140):
        if W[0][i]==W[1][i]==W[2][i]==W[3][i]!=W[4][i]: print('viewport pause +%X %X %X'%(i*4,W[0][i],W[4][i]))

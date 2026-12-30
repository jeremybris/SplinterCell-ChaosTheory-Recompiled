"""A Versus class's own native functions: what its virtual table has that its parent's hasn't. python tools/vvt.py n<id>..."""
import sys
sys.path.insert(0,'tools')
from uobj import Snap
s=Snap('vs1');U=s.u
C={s.name(o):o for o in s.O if s.cls(o)=='Class'}
import capstone
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
def vt(c,depth=0):
    a=U(c+0xA8) if depth==0 else c
    r=0
    for i in md.disasm(s.rd(a,400),a):
        if i.mnemonic=='mov' and 'ptr [' in i.op_str and i.op_str.split(', ')[-1].startswith('0x'):
            v=int(i.op_str.split(', ')[-1],16)
            if 0x320000<v<0x36F000 and 0x11000<U(v)<0x320000: r=v
        if i.mnemonic.startswith(('ret','int3')): break
        if i.mnemonic in('jmp','call') and i.op_str.startswith('0x') and depth<3 and i.mnemonic=='jmp': return vt(int(i.op_str,16),depth+1) or r
    return r
def own(n):
    c=C[n]; p=U(c+0x28); a,b=vt(c),vt(p); r=[]
    for i in range(0,0x400,4):
        x,y=U(a+i),U(b+i)
        if not 0x11000<=x<0x330000: break
        if x!=y: r.append('+%X:%X'%(i,x))
    return '%s vt %X parent %s: %s'%(n,a,s.name(p),' '.join(r))
if __name__=='__main__':
    for n in (sys.argv[1:] if sys.argv[1]!='all' else [k for k in C if U(C[k]+0x28)]):
        t=own(n)
        if ': ' in t and not t.endswith(': '): print(t)

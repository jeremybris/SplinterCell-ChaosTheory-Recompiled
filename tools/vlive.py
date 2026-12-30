"""The running Versus game of a test slot: objects by class and fields by id. from vlive import V; v=V(3)
command line: vlive.py <slot> rate | get <class> <field>... | set <class> <field> <value>"""
import ctypes as C, struct, subprocess, sys, time, re
from ctypes import wintypes as W
class M(C.Structure): _fields_=[('b',C.c_ulonglong),('ab',C.c_ulonglong),('ap',W.DWORD),('pt',W.DWORD),('n',C.c_ulonglong),('st',W.DWORD),('pr',W.DWORD),('ty',W.DWORD),('p2',W.DWORD)]
class V:
    def __init__(s,slot):
        ps=f"(Get-Process SplinterCellCT_Versus | Where-Object {{ $_.Path -like '*SplinterCellCT\\out\\sweep\\{slot}\\*' }}).Id"
        s.pid=int(subprocess.check_output(['powershell','-NoProfile','-Command',ps]).split()[0]); k=s.k=C.WinDLL('kernel32')
        k.OpenProcess.restype=C.c_void_p; s.h=C.c_void_p(k.OpenProcess(0x438,False,s.pid))
        k.VirtualQueryEx.argtypes=[C.c_void_p,C.c_ulonglong,C.c_void_p,C.c_size_t]
        k.ReadProcessMemory.argtypes=k.WriteProcessMemory.argtypes=[C.c_void_p,C.c_ulonglong,C.c_void_p,C.c_size_t,C.c_void_p]
        a=0; m=M(); s.base=None
        while k.VirtualQueryEx(s.h,a,C.byref(m),C.sizeof(m)):
            if m.st==0x1000 and s.raw(m.b,4)==b'XBEH':
                t=m.b-0x10000; g=s.raw(t+0x3B8CA0,4)
                if g and 1000<struct.unpack('<I',g)[0]<100000: s.base=t; break
            a=m.b+m.n
        s.scan()
    def raw(s,a,n):
        b=C.create_string_buffer(n); return b.raw if s.k.ReadProcessMemory(s.h,a,b,n,None) else b''
    def rd(s,a,n): return s.raw(s.base+a,n) or b'\0'*n
    def wr(s,a,b): return s.k.WriteProcessMemory(s.h,s.base+a,b,len(b),None)
    def u(s,a): return struct.unpack('<I',s.rd(a,4))[0]
    def f(s,a): return struct.unpack('<f',s.rd(a,4))[0]
    def scan(s):
        n=s.u(0x3B8CA0); O=[o for o in struct.unpack(f'<{n}I',s.rd(s.u(0x3B8C9C),4*n)) if o]
        s.H={o:struct.unpack('<11I',s.rd(o,44)) for o in O}
    def id(s,o): return s.H[o][8] if o in s.H else 0
    def cls(s,o): return s.id(s.H[o][9]) if o in s.H else 0
    def of(s,c,sub=True):
        r=[]
        for o in s.H:
            k=s.H[o][9]
            while k:
                if s.id(k)==c: r.append(o); break
                k=s.H[k][10] if sub and k in s.H else 0
        return r
    def level(s): return max(s.of(0x48D),key=lambda o:0) if s.of(0x48D) else 0
    def full(s,o):
        p=[]
        while o: p.append('n%X'%s.id(o)); o=s.H[o][6] if o in s.H else 0
        return '.'.join(p[::-1])
if __name__=='__main__':
    v=V(sys.argv[1]); w=sys.argv[2]
    if w=='rate':
        L=[o for o in v.H if v.cls(o)==0x48D]
        t0=time.time(); seen={o:[] for o in L}
        while time.time()-t0<3:
            for o in L:
                t=v.f(o+0x3B0)
                if not seen[o] or seen[o][-1]!=t: seen[o].append(t)
        for o in L: print('%X'%o,v.full(o),'time %.2f'%v.f(o+0x3B0),'steps a second %.1f'%((len(seen[o])-1)/3),'step %.4f'%v.f(o+0x54C))
    else:
        for o in v.of(int(sys.argv[3-0].lstrip('n'),16)): print('%X'%o,v.full(o),'n%X'%v.cls(o))

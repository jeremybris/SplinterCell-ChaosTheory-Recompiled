"""Unpacks Versus's linear packages from the disc image to out/versus/<name>.bin: python tools/lin.py common TSP20 ..."""
import json,zlib,struct,sys,subprocess,os
L={p:(s,z) for p,s,z in json.load(open('out/iso.json'))}
f=open('assets/SplinterCellCT.iso','rb'); os.makedirs('out/versus',exist_ok=True)
for n in sys.argv[1:]:
    s,z=L[f'adv/System/{n}.lin']; f.seek(s*2048); d=f.read(z); out=bytearray(); o=0
    while o+8<=len(d):
        a,b=struct.unpack_from('<II',d,o)
        if not b or o+8+b>len(d): break
        out+=zlib.decompress(d[o+8:o+8+b]); o+=8+b
    open(f'out/versus/{n}.bin','wb').write(out); print(n,len(d),'->',len(out),'left',len(d)-o)

"""Prints Versus functions of out/versus/script.txt. python tools/vfn.py <name part>... | -g <regex> (lines, with their function)"""
import re,sys
T=open('out/versus/script.txt',encoding='utf-8',errors='replace').read()
B=re.split(r'(?m)^(?=== )',T)[1:]
if sys.argv[1]=='-g':
    for b in B:
        h=b.split('\n',1)[0].split()
        for l in b.split('\n')[1:]:
            if re.search(sys.argv[2],l): print(h[3].rstrip(',')[3:],l[:int(sys.argv[3]) if len(sys.argv)>3 else 230])
else:
    for w in sys.argv[1:]:
        for b in B:
            if b.split()[3].rstrip(',').endswith('.'+w): print(b)

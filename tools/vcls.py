"""All of a Versus class: fields with defaults and code. python tools/vcls.py n<id> [max chars a line]"""
import re,sys
c=sys.argv[1]; w=int(sys.argv[2]) if len(sys.argv)>2 else 240
R=lambda p:re.split(r'(?m)^(?=== )',open(p,encoding='utf-8',errors='replace').read())[1:]
for b in R('out/versus/classes.txt'):
    if b.split()[3].endswith('.'+c): print('\n'.join(l[:110] for l in b.split('\n')))
for b in R('out/versus/script.txt'):
    if '.%s.'%c in b.split('\n',1)[0]: print('\n'.join(l[:w] for l in b.split('\n')))

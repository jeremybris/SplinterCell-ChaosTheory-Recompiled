"""Finds text of an xbe and the code that names it (needs out/<which>.asm of tools/asm.py): python tools/text.py campaign <text>..."""
import sys, re, struct
a = sys.argv; sys.argv = ['fn.py', a[1]]
exec(open('tools/fn.py').read().split('S = set(starts)')[0])
A = open(f'out/{a[1]}.asm').read().split('\n')
def va(o):
    for _, v, vs, r, rs in secs:
        if r <= o < r + rs: return v + o - r
for t in a[2:]:
    for enc in ('latin-1', 'utf-16le'):
        w = 2 if enc == 'utf-16le' else 1
        for m in re.finditer(re.escape(t.encode(enc)), d):
            s = m.start()
            while d[s - w:s].strip(b'\0') and 32 <= d[s - w] < 127 and m.start() - s < 400: s -= w
            e = m.end()
            while d[e:e + w].strip(b'\0'): e += w
            v = va(s); f = ''; hits = []
            key = '0x%x' % (v or 0)
            for l in A:
                if l.startswith('===='): f = l[5:]
                elif l.endswith(key) or key + ']' in l: hits.append(f + ':' + l)
            print('%X %r %s' % (v or 0, d[s:e].decode(enc, 'replace')[:80].encode('ascii', 'replace').decode(), hits[:5]))

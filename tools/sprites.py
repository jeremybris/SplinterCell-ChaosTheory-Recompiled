"""The campaign's HUD sprites in a frame capture: python -P tools/sprites.py <capture folder>. Prints x of each sprite's
left and right side on the 640 wide canvas."""
import re, sys
draw = None; c = {}; n = 0
def out():
    if not draw or not c: return
    s = []
    for k in range(min(n // 6, 24)):
        v = c.get(24 + 3 * k)
        if v: m = 320 + v[0] * 320; s.append('%.1f..%.1f(h%.0f)' % (m - v[2] / 2, m + v[2] / 2, v[3]))
    if s: print(draw, ' '.join(s))
for l in open(sys.argv[1] + '/frame.txt', errors='replace'):
    m = re.match(r'(\d+) draw .*prim 5 count (\d+) vs (B0101\w+) ps B0102340', l)
    if re.match(r'\d+ \w', l):
        out(); draw = None; c = {}
        if m: draw, n = m[1], int(m[2])
        continue
    m = re.match(r'\s+c(\d+) (\S+) (\S+) (\S+) (\S+)', l)
    if m and draw: c[int(m[1])] = [float(x) for x in m.groups()[1:]]
out()

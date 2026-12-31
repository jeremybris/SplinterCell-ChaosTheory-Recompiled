"""An input script that begins a mission (CT_LEVEL), then walks, looks and plays about in it. usage: roam.py <seconds> <seed> [exam|tutorial]
With the last, one of the two Versus maps a new Versus profile can start"""
import random, sys
end = float(sys.argv[1]); r = random.Random(sys.argv[2])
versus = sys.argv[3] if len(sys.argv) > 3 else ''
if versus:
    print('14 14.2 START\n18 18.2 START\n20 20.2 A\n' + ('23 23.2 RIGHT\n' if versus == 'exam' else '') + '24 24.2 A')
    t = 36.0
else:
    [print(f'{t} {t + .2} START') for t in (6, 9, 11)]; [print(f'{t} {t + .2} A') for t in range(12, 63, 3)]   # the menus, the briefing and the equipment; a profile has to be there
    t = 64.0
    for v in ('LEFT', 'RIGHT', 'UP'):   # look about in each vision first
        print(f'{t} {t + .2} {v}\n{t + .6} {t + 2.6} LS_UP\n{t + 1} {t + 3.4} RS_{r.choice(["LEFT", "RIGHT"])}\n{t + 3.6} {t + 3.8} {v}')
        t += 4.2
while t < end:
    d = r.uniform(.8, 3)
    print(f'{t:.2f} {t + d:.2f} LS_{r.choice(["UP"] * 5 + ["LEFT", "RIGHT", "DOWN"])}')
    if r.random() < .6: a = t + r.uniform(0, d / 2); print(f'{a:.2f} {a + r.uniform(.2, .9):.2f} RS_{r.choice(["LEFT", "RIGHT"] * 3 + ["UP", "DOWN"])}')
    if r.random() < .8: a = t + r.uniform(0, d); print(f'{a:.2f} {a + .2:.2f} {r.choice(["A", "A", "B", "X", "X", "Y", "RT", "RT", "LT", "LEFT", "RIGHT", "UP", "DOWN", "WHITE", "BLACK", "RTHUMB"])}')
    t += d

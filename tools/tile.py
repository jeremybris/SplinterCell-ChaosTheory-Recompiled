"""Tiles pictures of analysis\\ into one: tile.py <out> <name> [<name>...]"""
import sys
from PIL import Image
ims = [Image.open(f'analysis/{n}.png').convert('RGB').resize((640, 360)) for n in sys.argv[2:]]
o = Image.new('RGB', (1280, 360 * ((len(ims) + 1) // 2)))
for i, m in enumerate(ims): o.paste(m, (640 * (i % 2), 360 * (i // 2)))
o.save(f'analysis/{sys.argv[1]}.png')

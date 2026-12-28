"""Sheet of captures in their own shape: python -P tools/wsheet.py out.png a.png b.png ..."""
import sys
from PIL import Image
I=[Image.open(f).convert('RGB') for f in sys.argv[2:]]; W=800; H=max(round(W*i.height/i.width) for i in I)
o=Image.new('RGB',(W*2+4,(H+4)*((len(I)+1)//2)),(255,0,255))
for k,i in enumerate(I): o.paste(i.resize((W,round(W*i.height/i.width))),((k%2)*(W+4),(k//2)*(H+4)))
o.save(sys.argv[1])

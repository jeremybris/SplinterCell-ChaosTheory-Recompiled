#!/bin/bash
# Pictures of the same spot with different options: ab.sh <slot> <name> "<option>:<value>,..." ["<options>" ...]
cd "$(dirname "$0")/.."; slot=$1; name=$2; shift 2; n=0
for set in "$@"; do steps=$(echo "$set" | tr ',' '\n' | sed 's/^/1 SET:/' | paste -sd,); 
  powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1 do $slot "$steps,1300 WAIT" ${name}_$n; n=$((n+1)); done
python - "$name" $n <<'P'
import sys; from PIL import Image
n=int(sys.argv[2]); ims=[Image.open(f'analysis/{sys.argv[1]}_{i}.png').convert('RGB') for i in range(n)]; w,h=ims[0].size
c=2 if n>1 else 1; r=(n+c-1)//c; o=Image.new('RGB',(w*c,h*r))
for i,m in enumerate(ims): o.paste(m.point(lambda v:int((v/255)**.6*255)),(w*(i%c),h*(i//c)))
o.save(f'analysis/{sys.argv[1]}.png')
P

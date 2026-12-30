#!/bin/bash
# Steps in one test copy with a picture after each, side by side in analysis/<name>.png: look.sh <slot> <name> "<steps>" ["<steps>" ...]
cd "$(dirname "$0")/.."; slot=$1; name=$2; shift 2; n=0
for s in "$@"; do powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1 do $slot "$s" ${name}_$n | grep -v ": ${name}_"; n=$((n+1)); done
python - "$name" $n <<'P'
import sys; from PIL import Image
n=int(sys.argv[2]); ims=[Image.open(f'analysis/{sys.argv[1]}_{i}.png').convert('RGB') for i in range(n)]; w,h=ims[0].size
c=min(n,2); r=(n+c-1)//c; o=Image.new('RGB',(w*c,h*r))
for i,m in enumerate(ims): o.paste(m.resize((w,h)),(w*(i%c),h*(i//c)))
o.thumbnail((1600,1600)); o.save(f'analysis/{sys.argv[1]}.png')
P

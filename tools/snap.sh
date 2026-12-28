#!/bin/bash
# snap.sh <slot> <name> ["<steps>"]: plays the steps, then keeps the frame capture's guest memory as analysis/mem/<name>.bin/.txt
cd "$(dirname "$0")/.." || exit 1
F3=1 powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1 do "$1" "$3" "snap-$2"
for i in 1 2 3 4 5 6; do d=$(ls -d out/sweep/$1/capture/*/ | tail -1); [ -s "$d/memory.bin" ] && [ -s "$d/memory.txt" ] && break; sleep 0.5; done
cp "$d/memory.bin" "analysis/mem/$2.bin"; cp "$d/memory.txt" "analysis/mem/$2.txt"

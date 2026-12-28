#!/bin/bash
# live.sh <slot> <name> "<steps>" ["<steps>" ...]: plays each group of steps and pictures after it, then one sheet (see live.ps1)
cd "$(dirname "$0")/.." || exit 1
s=$1; n=$2; shift 2; f=(); i=0
for g in "$@"; do i=$((i+1)); powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1 do "$s" "$g" "$n-$i"; [ -f "analysis/$n-$i.png" ] && f+=("analysis/$n-$i.png"); done
[ ${#f[@]} -gt 0 ] && python -P tools/sheet.py "analysis/$n.png" "${f[@]}"

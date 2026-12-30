#!/bin/bash
# Plays the first mission's start in up to three slots at once, each with its own settings, and takes a picture of each.
# usage: tri.sh <name> "<steps after the start>" "<settings for slot 6>" ["<slot 7>" ["<slot 8>"]]   RENDERERS="d3d12 d3d11 vulkan" one per slot
cd "$(dirname "$0")/.."; name=$1; more=$2; shift 2; R=(${RENDERERS:-d3d12 d3d12 d3d12}); n=0; first=${FIRST:-6}
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"
for set in "$@"; do slot=$((first+n)); ( export RENDERER=${R[$n]}; $S start $slot SplinterCellCT "$set"
  $S do $slot "6000 WAIT,200 START,8000 WAIT,150 A,5500 WAIT,150 A,5500 WAIT,150 UP,700 WAIT,150 UP,900 WAIT,150 A,24000 WAIT${more:+,$more}" $name$slot ) & n=$((n+1)); sleep 1; done; wait

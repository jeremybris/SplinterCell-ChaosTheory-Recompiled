# joins, leaves and joins again on a slot. usage: bash tools/leavetest.sh <slot>
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"; bash tools/jointest.sh $1
$S do $1 "150 2START,2500 WAIT" so5; $S do $1 "600 LS_UP,150 2START,2500 WAIT" so6; $S do $1 "150 2START,1500 WAIT,150 2START,2500 WAIT,150 START,1500 WAIT" so7
grep -hE "split|error" out/sweep/$1/logs/* | cut -c1-150| tail -n 24; python -P tools/wsheet.py analysis/ws.png $(ls analysis/so[4-9].png)

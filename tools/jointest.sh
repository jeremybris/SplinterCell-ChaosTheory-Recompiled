# builds, loads the solo save on a slot and has the second player join. usage: bash tools/jointest.sh <slot>
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"; $S stop $1
cmd //c "tools\\build-lowprio.bat 8" > out/build.log 2>&1 || { grep -E "error" out/build.log | head; exit 1; }
rm -f analysis/so[1-9].png; bash tools/solo.sh $1; $S do $1 "50 2PLUG,3000 LS_UP,150 2START,2500 WAIT" so3; $S do $1 "1000 2LS_RIGHT,1200 WAIT" so4
grep -hE "split|error" out/sweep/$1/logs/* | cut -c1-150| head -30; python -P tools/wsheet.py analysis/ws.png $(ls analysis/so[3-9].png)

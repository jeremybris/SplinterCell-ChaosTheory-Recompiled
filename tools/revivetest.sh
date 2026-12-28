# has one player killed and the other revive. usage: bash tools/revivetest.sh <slot> <1|2 who dies> 
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"; bash tools/jointest.sh $1
D=out/sweep/$1; H=$([ $2 = 2 ] && echo "" || echo 2)
touch $D/kill$2; $S do $1 "1500 WAIT" so5; $S do $1 "4500 WAIT" so6; $S do $1 "2200 ${H}A,900 WAIT" so7; $S do $1 "4000 WAIT" so8
$S do $1 "1000 $([ $2 = 2 ] && echo 2)LS_UP,300 WAIT" so9
grep -hE "split|error|dbg" $D/logs/* | cut -c1-150| tail -n 24; python -P tools/wsheet.py analysis/ws.png $(ls analysis/so[4-9].png)

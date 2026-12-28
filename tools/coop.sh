# The checks that use kill1/kill2 (revive1 revive2 both pausedown leavedown unplug) need a debug hook in split_screen.cpp's tick that
# takes the player's health when that file appears in the slot's folder. It is not in the sources: put it back for these checks.
# two-player checks on a slot, without building. usage: bash tools/coop.sh <slot> <revive1|revive2|leave>   pictures: analysis/ws<slot>.png
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"; n=$1; D=out/sweep/$n; i=0
rm -f analysis/s${n}_*.png; $S stop $n; bash tools/solo.sh $n $3
shot() { i=$((i+1)); $S do $n "$1" s${n}_$i; }
shot "50 2PLUG,2500 LS_UP,150 2START,2500 WAIT"
case $2 in
revive1) touch $D/kill1; shot "1500 WAIT"; shot "3500 WAIT"; shot "2200 2A,900 WAIT"; shot "4000 WAIT"; shot "1000 LS_UP,300 WAIT";;
revive2) touch $D/kill2; shot "1500 WAIT"; shot "3500 WAIT"; shot "2200 A,900 WAIT"; shot "4000 WAIT"; shot "1000 2LS_UP,300 WAIT";;
both) touch $D/kill1; shot "700 WAIT"; touch $D/kill2; shot "1500 WAIT"; shot "3500 WAIT"; shot "4000 WAIT"; shot "150 A,9000 WAIT";;
goggles) shot "150 2UP,1500 WAIT"; shot "200 UP,1500 WAIT"; shot "250 X,1200 WAIT,250 2X,1500 WAIT"; shot "150 2BACK,2500 WAIT"; shot "150 BACK,2500 WAIT";;
opsat) shot "150 2BACK,2000 WAIT"; shot "150 2B,2000 WAIT"; shot "150 BACK,2000 WAIT"; shot "150 B,2000 WAIT"; shot "150 START,1500 WAIT,150 A,2000 WAIT";;
save) shot "150 START,1500 WAIT,150 DOWN,500 WAIT,150 A,4500 WAIT"; shot "150 A,1500 WAIT"; shot "150 START,1500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT"; shot "150 A,2000 WAIT"; shot "150 UP,600 WAIT,150 A,14000 WAIT"; shot "6000 WAIT";;
retry) shot "150 START,1500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT"; shot "150 A,2000 WAIT"; shot "150 UP,600 WAIT,150 A,14000 WAIT"; shot "6000 WAIT"; shot "1000 2LS_UP,500 WAIT";;
pausedown) touch $D/kill1; shot "2500 WAIT"; shot "150 START,2000 WAIT"; shot "150 START,1500 WAIT"; shot "2200 2A,900 WAIT"; shot "3000 WAIT";;
leavedown) touch $D/kill1; shot "2500 WAIT"; shot "150 2START,1500 WAIT"; shot "150 2START,2500 WAIT"; shot "6000 WAIT";;
unplug) shot "50 2UNPLUG,2500 WAIT"; shot "50 2PLUG,1500 WAIT"; shot "150 2START,2500 WAIT"; touch $D/kill2; shot "2500 WAIT"; shot "50 2UNPLUG,2500 WAIT"; shot "1000 LS_UP,1000 WAIT";;
restart) shot "150 START,1500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT,150 DOWN,500 WAIT"; shot "150 A,2000 WAIT"; shot "150 UP,600 WAIT,150 A,8000 WAIT"; shot "9000 WAIT"; shot "150 A,12000 WAIT"; shot "150 A,12000 WAIT";;
quit) shot "150 START,1500 WAIT,150 UP,700 WAIT"; shot "150 A,2000 WAIT"; shot "150 UP,600 WAIT,150 A,9000 WAIT"; shot "9000 WAIT"; shot "150 2START,3000 WAIT";;
leave) shot "150 2START,2000 WAIT"; shot "150 2START,2500 WAIT"; shot "150 START,1500 WAIT";;
esac
grep -hE "split|error|dbg" $D/logs/* | cut -c1-150| grep -v "\[esp" | tail -n 22; python -P tools/wsheet.py analysis/ws$n.png $(ls analysis/s${n}_*.png)

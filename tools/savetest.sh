# quick save, save list and load with a second player, on a slot, without building. usage: bash tools/savetest.sh <slot>   pictures: analysis/ws<slot>.png
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"; n=$1; D=out/sweep/$n; i=0; d="150 DOWN,500 WAIT"
rm -f analysis/s${n}_*.png; bash tools/solo.sh $n $2 >/dev/null
sums() { (cd $D/hdd; md5sum E/UDATA/*/*/*.sav Z/*.sav) | sed 's/^\(........\)[^ ]*/\1/;s#E/UDATA/[^/]*/[^/]*/##' | sort -k2 > analysis/sum${n}_$1.txt; }
shot() { i=$((i+1)); $S do $n "$1" s${n}_$i >/dev/null; }
sums 0; shot "50 2PLUG,2500 LS_UP,150 2START,2500 WAIT,150 START,1500 WAIT,$d"; shot "150 A,400 WAIT"; shot "5000 WAIT"; sums 1
echo "== $n files changed by quick save"; diff analysis/sum${n}_0.txt analysis/sum${n}_1.txt
shot "1500 LS_UP,500 WAIT,150 START,1500 WAIT,$d,$d"; shot "150 A,2500 WAIT"; shot "150 B,1500 WAIT,$d"; shot "150 A,2000 WAIT,150 A,2500 WAIT,150 A,2500 WAIT"
shot "150 UP,600 WAIT,150 A,14000 WAIT"; shot "6000 WAIT"
grep -hE "split|error|dbg" $D/logs/* | grep -v "\[esp" | cut -c1-150 | tail -n 40; python -P tools/wsheet.py analysis/ws$n.png $(ls analysis/s${n}_*.png)

# builds, then several two-player checks side by side, started one after the other. usage: bash tools/coops.sh <slot>:<check>[:settings]...
for n in 2 3 4 5; do powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1 stop $n; rm -f out/sweep/$n/kill?; done; sleep 1
cmd //c "tools\\build-lowprio.bat 8" > out/build.log 2>&1 || { grep -E "error|cannot" out/build.log | head; exit 1; }
rm -f analysis/ws[2-9].png; for x in "$@"; do (IFS=:; set -- $x; IFS=" "; if [ $2 = savetest ]; then bash tools/savetest.sh $1 $3; else bash tools/coop.sh "$@"; fi) > analysis/c${x%%:*}.txt 2>&1 & sleep 7; done; wait
for x in "$@"; do echo "===== $x"; grep -v "CT_Campaign: " analysis/c${x%%:*}.txt | cut -c1-150 | tail -n 16; done

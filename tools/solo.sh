# starts a slot and loads the solo quick save into play. usage: bash tools/solo.sh <slot> [settings]
S="powershell -NoProfile -ExecutionPolicy Bypass -File tools/live.ps1"; D="150 DOWN,600 WAIT"
$S stop $1; sleep 1; $S start $1 SplinterCellCT_Campaign $2; sleep 8
$S do $1 "200 START,7500 WAIT,150 A,4000 WAIT,150 A,4000 WAIT,$D,150 A,2500 WAIT,150 A,2000 WAIT,150 A,33000 WAIT"

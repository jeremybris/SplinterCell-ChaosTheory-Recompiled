#!/bin/bash
# Records the kinds of draw a program makes into src/<program>/shader_list.inc (see src/campaign/shader_list.cpp), in copies
# of the build under out/sweep/31 to 33 (FIRST=n: from n on), 3 at a time. What earlier runs left in analysis/list stays in the list.
#   tools/shader_list.sh play <seconds> <seed> <map>...             plays about in solo missions, or with exam or tutorial for a
#                                                                   map in Versus, another way for each seed
#   tools/shader_list.sh script <exe> <seconds> <input script>...   exe: SplinterCellCT, or with _Campaign or _Versus behind it
#   tools/shader_list.sh write                                      puts what was recorded into the lists, then build
# The copies take the profile in PROFILE, an hdd folder. After a change to PixelKey, FixedKey or PsoKey in sdk/runtime/gpu the
# lines no longer fit: empty analysis/list, record again
cd "$(dirname "$0")/.." || exit 1
here=$(cygpath -m "$PWD"); n=0; L=analysis/list; mkdir -p $L
run() {  # name, seconds, map, script, exe
    local slot=$((n % 3 + ${FIRST:-31})); n=$((n + 1))
    [ -n "$PROFILE" ] && mkdir -p out/sweep/$slot && rm -rf out/sweep/$slot/hdd && cp -rp "$PROFILE" out/sweep/$slot/hdd
    XBE_SHADER_LIST="$here/$L/$1" NOBUILD=1 SLOT=$slot EXE=$5 WINDOW=1 LINES_OUT=1 \
        bash tools/test.sh "sl-$1" "$2" "$3" "$4" > "analysis/sl-$1.out" 2>&1 &
    [ $((n % 3)) = 0 ] && wait
}
what=$1; shift
case $what in
play) secs=$1; seed=$2; shift 2
    for map in "$@"; do
        case $map in exam|tutorial) v=$map; exe=SplinterCellCT_Versus ;; *) v=; exe=SplinterCellCT ;; esac
        python -P tools/roam.py "$secs" "$seed-$map" $v > "$L/$map-$seed.pad"
        run "$map-$seed" "70,$secs" "$map" "$L/$map-$seed.pad" $exe
    done; wait ;;
script) exe=$1; secs=$2; shift 2
    for s in "$@"; do run "$(basename "$s" .txt)" "$secs" "" "$s" "$exe"; done; wait ;;
write) ;;
*) sed -n 2,10p "$0"; exit 1 ;;
esac
for p in frontend campaign versus; do   # each program writes its own file, <name>.<program>
    cat $L/*.$p 2>/dev/null | tr -d '\r' | LC_ALL=C sort -u > $L/$p.all
    [ "$what" = write ] && sed 's/.*/"&",/' $L/$p.all > src/$p/shader_list.inc
    echo "$p: $(wc -l < $L/$p.all) kinds of draw recorded, $(wc -l < src/$p/shader_list.inc) in the list"
done

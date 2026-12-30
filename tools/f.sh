#!/bin/sh
# Prints functions out of out/campaign.asm (tools/asm.py): tools/f.sh <addr> [first line] [last line]
awk -v a="==== $1" -v b="${2:-1}" -v c="${3:-9999}" '/^====/{p=($0==a)} p&&++n>=b&&n<=c' out/${W:-campaign}.asm

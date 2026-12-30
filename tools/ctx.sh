#!/bin/sh
# Prints an Xbox function's lines around a pattern: tools/ctx.sh <addr> <regex> [lines before] [lines after]
python tools/fn.py ${W:-campaign} $1 | grep -n -E -B${3:-8} -A${4:-8} "$2"

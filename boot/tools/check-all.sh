#!/bin/sh
# check-all.sh - build every example with -Werror, then run every lab
# on the NUCLEO-G431RB and check it. The board must be connected.
#   sh tools/check-all.sh
set -eu
BOOK=$(cd "$(dirname "$0")/.." && pwd)
PYTHON=${PYTHON:-python3}
sh "$BOOK/tools/fetch-sources.sh"
"$PYTHON" "$BOOK/tools/check_width.py"
n=0
export PYTHON
for mk in "$BOOK"/code/boot/Makefile "$BOOK"/code/ch*/*/Makefile; do
    dir=$(dirname "$mk")
    make -s -C "$dir" PYTHON="$PYTHON" > /dev/null
    n=$((n + 1))
done
echo "built $n examples"
"$PYTHON" "$BOOK/tools/labs.py"
echo "check-all: ok"

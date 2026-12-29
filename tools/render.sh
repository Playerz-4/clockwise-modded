#!/bin/sh
# Draw characters again, on Linux or a Mac:   sh tools/render.sh brandon trey     (or: all)
# Writes src/<name>_data.h and res/art/<name>.bin. SHEETS=<folder> also saves a picture with every pose of each of them.
# TRY=1 leaves the project alone and only makes the headers and pictures in SHEETS.
# Linux needs: sudo apt install gcc pkg-config libcairo2-dev
set -e
cd "$(dirname "$0")/.."
[ $# -gt 0 ] || { sed -n '2,5s/^# *//p' "$0"; exit 1; }
[ -z "$TRY" ] || [ -n "$SHEETS" ] || { echo "TRY needs SHEETS=<folder>"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "${T:?}"' EXIT
[ "$1" = all ] && set -- $(ls tools/*_render.m | sed 's,.*/,,; s/_render.m//' | grep -v '^evil$')

draw() {
    src=tools/$1_render.m; [ -f "$src" ] || { echo "there is no $src"; return 1; }
    if [ "$(uname)" = Darwin ]; then
        clang -O2 -fobjc-arc -framework Cocoa "$src" -o "$T/$1"
    else    # the three lines of Objective-C in them (saving the picture) become plain C
        sed -e 's/@autoreleasepool//; s/^#import/#include/; /NSBitmapImageRep \*rep/d; s/\[\[rep representationUsingType.*/cg_write_png(out, argv[2]);/' "$src" > "$T/$1.c"
        gcc -O2 -w -std=gnu11 -Itools/draw -Itools $(pkg-config --cflags cairo) "$T/$1.c" -o "$T/$1" $(pkg-config --libs cairo) -lm
    fi
    out=src/$1_data.h; [ -z "$TRY" ] || out=$SHEETS/$1_data.h
    if [ "$1" = evil ]; then "$T/$1" "$out"; else "$T/$1" "$T/$1.h" ${SHEETS:+"$SHEETS/$1.png"} && mv "$T/$1.h" "$out"; fi && echo "drew $1"
}
[ -z "$SHEETS" ] || mkdir -p "$SHEETS"
for n; do draw "$n" > "$T/$n.log" 2>&1 & echo $! > "$T/$n.pid"; done
bad=0
for n; do wait "$(cat "$T/$n.pid")" || { bad=1; echo "FAILED: $n"; }; cat "$T/$n.log"; done
[ $bad = 0 ] || exit 1
[ -n "$TRY" ] || python3 tools/pack.py

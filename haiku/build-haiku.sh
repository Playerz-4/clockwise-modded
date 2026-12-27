#!/bin/sh
# Builds Clockwise for Haiku.
# On Haiku:                sh haiku/build-haiku.sh                 -> ./Clockwise
# With the cross-compiler: CXX=x86_64-unknown-haiku-g++ CC=x86_64-unknown-haiku-gcc sh haiku/build-haiku.sh
# Pick the tools when they are not given.
if [ -z "$CXX" ]; then
    if command -v x86_64-unknown-haiku-g++ >/dev/null 2>&1; then
        CXX=x86_64-unknown-haiku-g++
    elif [ -x /tools/cross-tools-x86_64/bin/x86_64-unknown-haiku-g++ ]; then
        PATH="/tools/cross-tools-x86_64/bin:$PATH"; export PATH
        CXX=x86_64-unknown-haiku-g++
    else
        CXX=g++
    fi
fi
if [ -z "$CC" ]; then
    if [ -z "${CXX##*haiku*}" ]; then CC="${CXX%g++}gcc"; else CC=gcc; fi
fi
set -e
cd "$(dirname "$0")/.."

CFLAGS="-O2 -Isrc"
CXXFLAGS="-O2 -Wall -Wno-unused-function -Isrc"
LIBS="-lbe -lroot -lmedia -lnetwork -ltracker -lm"

# The shared C sources are compiled as C so their C linkage matches the headers.
$CC $CFLAGS -c src/frames_data.c -o frames_data.o
$CC $CFLAGS -c src/art_blobs.c -o art_blobs.o
$CC $CFLAGS -c src/puff.c -o puff.o

# The Haiku platform layer and the program are C++ (Interface Kit).
$CXX $CXXFLAGS haiku/main_haiku.cpp frames_data.o art_blobs.o puff.o $LIBS -o Clockwise

rm -f frames_data.o art_blobs.o puff.o

echo "Done: ./Clockwise  (Haiku desktop pets)"
echo "Run: ./Clockwise [tiny|medium|big] [--scale=F]"

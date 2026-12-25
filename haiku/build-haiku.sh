#!/bin/sh
# Builds Clockwise for Haiku.
# Run on Haiku from anywhere:  sh haiku/build-haiku.sh  ->  ./Clockwise (in the project root)
set -e
cd "$(dirname "$0")/.."

CXX="${CXX:-g++}"
CXXFLAGS="-O2 -Wall -Wno-unused-function -Isrc"
LIBS="-lbe -lroot -lmedia -lnetwork -lm"

# Compile the Haiku main file (C++) with the shared source files
$CXX $CXXFLAGS haiku/main_haiku.cpp src/frames_data.c src/art_blobs.c src/puff.c $LIBS -o Clockwise

echo "Done: ./Clockwise  (Haiku desktop pets)"
echo "Run: ./Clockwise [tiny|medium|big] [--scale=F]"
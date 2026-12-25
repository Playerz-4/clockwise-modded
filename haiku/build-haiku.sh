#!/bin/sh
# Builds Clockwise for Haiku.
# Needs: Haiku headers and libraries, gcc, make.
# Run from the project root:  sh build-haiku.sh  ->  Clockwise (executable)

set -e
cd "$(dirname "$0")/.."

# Find Haiku sysroot or headers
HAIKU_SYSROOT=""
for d in /Haiku /opt/Haiku /usr/local/Haiku; do
    if [ -d "$d/haiku" ]; then
        HAIKU_SYSROOT="$d/haiku"
        break
    fi
done

# Check for Haiku headers
if [ -z "$HAIKU_SYSROOT" ]; then
    echo "ERROR: Haiku SDK not found. Please install the Haiku operating system"
    echo "or set HAIKU_SYSROOT to the Haiku SDK path."
    exit 1
fi

CC="${CC:-gcc}"
CFLAGS="-I$HAIKU_SYSROOT/headers -I./src -I./linux"
LIBS="-L$HAIKU_SYSROOT/lib -lnetwork -linterface -lmedia -lc -lm"

CFLAGS="$CFLAGS $(pkg-config --cflags hail 2>/dev/null || echo "")"
LIBS="$LIBS $(pkg-config --libs hail 2>/dev/null || echo "")"

# Compile the Haiku main file with shared source files
$CC -O2 -Wall -Wno-unused-function -Isrc $CFLAGS src/main_haiku.c src/frames_data.c src/puff.c $LIBS -o Clockwise -lroot -lkit -lmedia -lnetwork -lm

echo "Done: ./Clockwise  (Haiku desktop pets)"
echo "Run: ./Clockwise [tiny|medium|big] [--scale=F]"
#!/bin/sh
# Builds the Linux (X11 / XWayland) version of Clockwise & family from source.
# Needs: a C compiler and the X11 / Xext / Xrandr / Xft / fontconfig development packages:
#   Debian/Ubuntu: sudo apt install build-essential pkg-config libx11-dev libxext-dev libxrandr-dev libxrender-dev libxft-dev libfontconfig1-dev libfreetype6-dev
#   Fedora:        sudo dnf install gcc pkgconf-pkg-config libX11-devel libXext-devel libXrandr-devel libXrender-devel libXft-devel fontconfig-devel freetype-devel
#   Arch:          sudo pacman -S base-devel libx11 libxext libxrandr libxrender libxft fontconfig freetype2
# Run from anywhere:  sh linux/build-linux.sh        -> ./Clockwise  (in the project root)
set -e
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
CFLAGS=$(pkg-config --cflags xrandr x11 xext xrender xft fontconfig freetype2 2>/dev/null || echo "")
LIBS=$(pkg-config --libs xrandr x11 xext xrender xft fontconfig freetype2 2>/dev/null || echo "-lXrandr -lX11 -lXext -lXrender -lXft -lfontconfig -lfreetype")
$CC -O2 ${VERSION:+-DCW_VERSION="\"$VERSION\""} -Wall -Wno-unused-function -Isrc $CFLAGS linux/main_linux.c src/frames_data.c src/art_blobs.c src/puff.c src/lua_all.c -lm -ldl $LIBS -o Clockwise
echo "Done: ./Clockwise   (big by default; ./Clockwise tiny|medium for smaller)"

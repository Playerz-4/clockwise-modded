#!/bin/sh
# Builds Clockwise.app for macOS (Apple Silicon native; universal arm64 + x86_64 by default).
# Needs Xcode Command Line Tools only:  xcode-select --install
#   ./build-macos.sh                  universal binary (arm64 + x86_64)
#   CLOCKWISE_ARCH=arm64 ./build-macos.sh
set -eu
cd "$(dirname "$0")"

ARCHS="${CLOCKWISE_ARCH:-}"
ARCHFLAGS=""
if [ -z "$ARCHS" ]; then
    ARCHFLAGS="-arch arm64 -arch x86_64"
else
    for a in $ARCHS; do ARCHFLAGS="$ARCHFLAGS -arch $a"; done
fi

# what the oldest Mac has to run (Big Sur; the same as in res/Info-macos.plist). Without it the program would want the version it is built on
export MACOSX_DEPLOYMENT_TARGET=11.0

APP="Clockwise.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"

# shellcheck disable=SC2086
clang $ARCHFLAGS -mmacosx-version-min=11.0 -Werror=unguarded-availability -Werror=unguarded-availability-new -O2 -std=gnu11 -fobjc-arc -Isrc ${VERSION:+-DCW_VERSION="\"$VERSION\""} \
    src/main_macos.m src/frames_data.c src/art_blobs.c src/puff.c src/lua_all.c \
    -framework Cocoa -framework QuartzCore -framework WebKit -framework UserNotifications -framework Carbon \
    -o "$APP/Contents/MacOS/Clockwise"

# the settings window (Rust, egui). Without cargo the app still works and shows the web page instead.
if command -v cargo >/dev/null 2>&1; then
    BUILT=""
    for a in ${ARCHS:-arm64 x86_64}; do
        t=x86_64-apple-darwin; [ "$a" = arm64 ] && t=aarch64-apple-darwin
        if rustup target list --installed 2>/dev/null | grep -qx "$t"; then
            cargo build --release --locked --manifest-path studio/Cargo.toml --target "$t"
            BUILT="$BUILT studio/target/$t/release/clockwise-studio"
        else
            echo "Settings window: no $a version (rustup target add $t)"
        fi
    done
    # shellcheck disable=SC2086
    if [ -n "$BUILT" ]; then
        lipo -create $BUILT -output "$APP/Contents/MacOS/ClockwiseStudio"
        codesign --force -s - "$APP/Contents/MacOS/ClockwiseStudio"
    fi
fi

cp res/Info-macos.plist "$APP/Contents/Info.plist"
if [ -f res/clockwise.icns ]; then
    cp res/clockwise.icns "$APP/Contents/Resources/clockwise.icns"
fi

# ad-hoc sign (required for arm64 to run outside a signed bundle; replace with a
# Developer ID identity + notarization for distribution)
# The requirement names the app by its ID instead of by the hash of this one build, so macOS keeps the Accessibility
# permission when the app is updated. (Without a paid Developer ID, that ID is all macOS has to go by.)
APPID="com.clockwise.desktop-pets"
codesign --force -s - -i "$APPID" -r="designated => identifier \"$APPID\"" "$APP"

echo "Done: $APP"
file "$APP/Contents/MacOS/Clockwise"
echo "Run:  open $APP        (menu-bar icon: click = open the window, right-click = menu)"
echo "      $APP/Contents/MacOS/Clockwise [tiny|medium|big] [--scale=F]"

#!/bin/sh
# Fetches the newest prebuilt Clockwise web engine (clockwise.js + clockwise.wasm) from the
# upstream release into windowsphone/www/engine/.  The engine files are not kept in git.
set -e
cd "$(dirname "$0")"
VERSION="${VERSION:-latest}"
case $VERSION in latest) WAY=latest/download;; *) WAY=download/$VERSION;; esac
REPO="${REPO:-gigachadtrey/clockwise-modded}"
mkdir -p www/engine
tmp=$(mktemp -d)
curl -fsSL "https://github.com/$REPO/releases/$WAY/Clockwise-web-wasm.zip" -o "$tmp/engine.zip"
unzip -q -o "$tmp/engine.zip" clockwise.js clockwise.wasm -d "$tmp"
cp "$tmp/clockwise.js" "$tmp/clockwise.wasm" www/engine/
rm -rf "$tmp"
ls -la www/engine

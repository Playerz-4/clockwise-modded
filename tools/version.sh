#!/bin/sh
# The version CI builds: the tag's, or on main the one in res/Info-macos.plist (a new one there is released by itself).
# Anywhere else that one with -test behind it: the app then says so, and offers the release once it is out.
v=$(sed -n 's/.*CFBundleShortVersionString<\/key><string>\([0-9.]*\)<.*/\1/p' "$(dirname "$0")/../res/Info-macos.plist")
case "$GITHUB_REF" in
    refs/tags/v*) echo "${GITHUB_REF#refs/tags/v}";;
    refs/heads/main) echo "$v";;
    *) echo "$v-test";;
esac

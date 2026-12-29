#!/bin/sh
# usage: win_res.sh <windres> <rc file in res/> <version> <output .o>
# Stamps the real release version into the exe's file properties.
set -e
v=${3:-0.0.1}; v=${v%-test}
n=$(echo "$v" | awk -F. '{printf "%d,%d,%d,0", $1, $2, $3}')
tmp="res/_stamped.rc"
sed "s/1,0,0,0/$n/g; s/\"2\.0\"/\"$v\"/g" "res/$2" > "$tmp"
"$1" -I res "$tmp" -O coff -o "$4"
rm "$tmp"

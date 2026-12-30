#!/bin/sh
# Builds the asm.js fallback engine (windowsphone/www/engine/clockwise.asm.js) from the same
# shared C source as the web build.  Use it for EdgeHTML 15 (Windows 10 Mobile 1709), which
# has no WebAssembly.  Needs Emscripten (emcc) and Node.js (npx, which fetches esbuild).
# Run from git Bash, WSL or Linux:  sh windowsphone/build-asmjs.sh
set -e
cd "$(dirname "$0")/.."
command -v emcc >/dev/null 2>&1 || { echo "emcc not found: install Emscripten first (for example apt install emscripten)"; exit 1; }
command -v npx >/dev/null 2>&1 || { echo "npx not found: install Node.js first (the output needs an ES2017 pass for EdgeHTML 15)"; exit 1; }
mkdir -p windowsphone/www/engine
raw=windowsphone/www/engine/.asm-raw.js
emcc -O2 -Isrc web/main_web.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o "$raw" \
  --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createClockwise -sENVIRONMENT=web \
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=201326592 -sMAXIMUM_MEMORY=2147483648 -sSTACK_SIZE=2097152 -sWASM=0 \
  -sEXPORTED_FUNCTIONS=_malloc,_free,_cw_boot,_cw_frame,_cw_resize,_cw_pointer,_cw_hit,_cw_down,_cw_context,_cw_menu_cmd,_cw_custom_image,_cw_do,_cw_dbg,_cw_key_r,_cw_ui,_cw_http_answer,_cw_talked,_cw_box_at \
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8,lengthBytesUTF8,HEAPU8,HEAP32 \
  --post-js web/cw_host.js --extern-pre-js web/cw_pre.js --extern-post-js web/cw_auto.js
# Emscripten 3.1 writes optional chaining and nullish coalescing, which EdgeHTML 15 cannot parse.
npx --yes esbuild "$raw" --target=es2017 --minify --outfile=windowsphone/www/engine/clockwise.asm.js
rm -f "$raw"
ls -la windowsphone/www/engine/clockwise.asm.js

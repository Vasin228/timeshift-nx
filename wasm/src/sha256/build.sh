#!/usr/bin/env bash
# Builds wasm/sha256.wasm: the disc image's SHA-256 for hash_worker.js (gears-nx-installer, 2026-12-02), from
#   sha256.c   this folder: sha_buffer, sha_init, sha_update, sha_final (a standalone module: no imports, no JS glue)
#
#   EMSDK  an emsdk folder (used when emcc is not on PATH; default: D:/GC Ports/emsdk)
#   OUT    output folder (default: the installer's wasm/)
# usage: wasm/src/sha256/build.sh   (Git Bash)
set -eu
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
INSTALLER=$(cd "$HERE/../../.." && pwd)
OUT=${OUT:-$INSTALLER/wasm}

if ! command -v emcc >/dev/null 2>&1; then
  EMSDK=${EMSDK:-"D:/GC Ports/emsdk"}
  command -v cygpath >/dev/null 2>&1 && EMSDK=$(cygpath -u "$EMSDK")  # Git Bash: PATH entries must be POSIX paths
  [ -f "$EMSDK/.emscripten" ] || { echo "emcc not found and no emsdk at $EMSDK: set EMSDK" >&2; exit 1; }
  export EM_CONFIG="$EMSDK/.emscripten"
  for d in "$EMSDK"/python/*/ "$EMSDK"/node/*/bin/; do PATH="$d:$PATH"; done
  PATH="$EMSDK/upstream/emscripten:$PATH"
  export PATH
fi
echo "emcc: $(emcc --version | head -1)"

# 32 MB of memory: the 16 MB chunk buffer and the rest; no growth, so the page's view of it never goes stale
emcc -O3 "$HERE/sha256.c" -o "$OUT/sha256.wasm" --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=33554432 \
  -sALLOW_MEMORY_GROWTH=0 -sERROR_ON_UNDEFINED_SYMBOLS=1
ls -l "$OUT/sha256.wasm"

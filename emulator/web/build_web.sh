#!/usr/bin/env bash
# Build the browser player: Ardens' player compiled to WebAssembly with
# Emscripten, then bundled with the ZabArduMaze .hex into one HTML page.
#
#   emulator/web/build_web.sh            -> build/web/zabardumaze-emulator.html
#
# Needs emsdk (fetched into $DEPS/emsdk if missing) and the game .hex
# (built with tools/build_hex.sh if missing).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DEPS=${DEPS:-$ROOT/build/deps}
EMSDK_VERSION=${EMSDK_VERSION:-7.0.3}
WBUILD=$ROOT/build/ardens-web
OUT=${1:-$ROOT/build/web/zabardumaze-emulator.html}
HEX=$ROOT/build/ZabArduMaze/ZabArduMaze.hex

[ -f "$DEPS/Ardens/CMakeLists.txt" ] || DEPS=$DEPS "$ROOT/emulator/fetch_ardens.sh"

if [ ! -x "$DEPS/emsdk/emsdk" ]; then
  git clone --depth 1 https://github.com/emscripten-core/emsdk.git "$DEPS/emsdk"
fi
if [ ! -x "$DEPS/emsdk/upstream/emscripten/emcc" ]; then
  "$DEPS/emsdk/emsdk" install "$EMSDK_VERSION"
  "$DEPS/emsdk/emsdk" activate "$EMSDK_VERSION"
fi
# shellcheck disable=SC1091
source "$DEPS/emsdk/emsdk_env.sh" > /dev/null 2>&1

[ -f "$HEX" ] || DEPS=$DEPS "$ROOT/tools/build_hex.sh" "$ROOT/ZabArduMaze" > /dev/null

# SINGLE_FILE embeds the wasm in the .js so the page works from file:// and
# as one artifact. EMCC_CFLAGS is appended last, so it overrides Ardens' own
# EXPORTED_RUNTIME_METHODS; the page needs HEAPU8 to hand the .hex to load_file.
emcmake cmake -S "$DEPS/Ardens" -B "$WBUILD" -DCMAKE_BUILD_TYPE=Release \
  -DARDENS_PLAYER=ON -DARDENS_DEBUGGER=OFF -DARDENS_LIB=OFF \
  -DARDENS_LIBRETRO=OFF -DARDENS_FLASHCART=OFF \
  -DCMAKE_EXE_LINKER_FLAGS=-sSINGLE_FILE=1 > /dev/null
EMCC_CFLAGS="-sEXPORTED_RUNTIME_METHODS=ccall,FS,HEAPU8" \
  cmake --build "$WBUILD" --target ArdensPlayer -j8

python3 "$ROOT/emulator/web/make_player.py" "$WBUILD/ArdensPlayer.js" "$HEX" "$OUT"

#!/bin/bash
set -e

LUA_VERSION="${LUA_VERSION:-5.4.4}"
WASI_SDK="$HOME/wasi-sdk-32.0-arm64-macos"
PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
OUTPUT="${PROJECT_DIR}/../src/main/resources/lua/lua.wasm"

CC="$WASI_SDK/bin/clang"
SYSROOT="$WASI_SDK/share/wasi-sysroot"

if [[ ! -d "lua-${LUA_VERSION}" ]]; then
    git clone --depth=1 --branch "v${LUA_VERSION}" https://github.com/lua/lua.git "lua-${LUA_VERSION}"
fi

if [[ ! -d "lua-cjson" ]]; then
    git clone --depth=1 https://github.com/mpx/lua-cjson.git lua-cjson
fi

cd "$PROJECT_DIR"

CFLAGS=(
    --sysroot "$SYSROOT"
    -target wasm32-wasip1
    -O2
    -I"$PROJECT_DIR"
    -I"lua-${LUA_VERSION}"
    -D_WASI_EMULATED_SIGNAL
    -D_WASI_EMULATED_GETPID
    -D_WASI_EMULATED_PROCESS_CLOCKS
    -DLUA_COMPAT_5_3
    -DL_tmpnam=64
    -mllvm -wasm-enable-sjlj -lsetjmp -mllvm -wasm-use-legacy-eh=false 
)

# Pre-compile stubs
"$CC" "${CFLAGS[@]}" -c wasi_stubs.c -o wasi_stubs.o

SRC="lua-${LUA_VERSION}"
CJSON="lua-cjson"

"$CC" "${CFLAGS[@]}" \
    -o "$OUTPUT" \
    "$SRC"/lapi.c "$SRC"/lauxlib.c "$SRC"/lbaselib.c "$SRC"/lcode.c \
    "$SRC"/lcorolib.c "$SRC"/lctype.c "$SRC"/ldblib.c "$SRC"/ldebug.c \
    "$SRC"/ldo.c "$SRC"/ldump.c "$SRC"/lfunc.c "$SRC"/lgc.c \
    "$SRC"/liolib.c "$SRC"/llex.c "$SRC"/lmathlib.c \
    "$SRC"/lmem.c "$SRC"/loadlib.c "$SRC"/lobject.c "$SRC"/lopcodes.c \
    "$SRC"/loslib.c "$SRC"/lparser.c "$SRC"/lstate.c "$SRC"/lstring.c \
    "$SRC"/lstrlib.c "$SRC"/ltable.c "$SRC"/ltablib.c "$SRC"/ltm.c \
    "$SRC"/lundump.c "$SRC"/lutf8lib.c "$SRC"/lvm.c "$SRC"/lzio.c \
    "$SRC"/lua.c \
    "$CJSON"/lua_cjson.c "$CJSON"/fpconv.c "$CJSON"/strbuf.c \
    linit_cjson.c lua_bridge.c wasi_stubs.c \
    -L"$SYSROOT/lib/wasm32-wasip1" \
    -lwasi-emulated-signal \
    -lwasi-emulated-getpid \
    -lwasi-emulated-process-clocks \
    -lm

echo "Built: $OUTPUT"

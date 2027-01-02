#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
S="$ROOT/studio-preview/media-workspace-next"
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
CC=${CC:-gcc}
mkdir -p "$B"; B=$(cd "$B" && pwd)
source "$HERE/lua-sdk.sh"
"$CC" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST "${LUAFLAGS[@]}" -I"$S/core" -I"$S/media/core" "$HERE/tests/test_lua_studio.c" "$HERE"/{studio_lua,office_lua,media_lua,midi_lua}.c "$S"/app/{document,page}.c "$S"/core/{fileio,story,sheet,geometry,vector_path,raster,flow,render,history,chart}.c "$S"/media/core/{timeline,framefx,song,midi}.c "${LUALIB[@]}" -lm -ldl -o "$B/test-lua-studio"
T=$(mktemp -d "$B/lua-test.XXXXXX");trap 'rm -rf "$T"' EXIT
(cd "$T"; "$B/test-lua-studio")
"$CC" -std=c11 -O2 "${LUAFLAGS[@]}" "$HERE/lua_cli.c" "$HERE/lua_debug.c" "$HERE/lua_analyze.c" "$HERE/debug_model.c" "${LUALIB[@]}" -lm -ldl -o "$B/arderius-lua"
"$B/arderius-lua" --version
printf 'assert(io and os and package); assert(arg[1]=="ok"); print("CLI_OK")\n' >"$T/program.lua"
"$B/arderius-lua" --check "$T/program.lua"
test "$("$B/arderius-lua" "$T/program.lua" ok)" = CLI_OK
echo "PASS: full Lua program and syntax check"

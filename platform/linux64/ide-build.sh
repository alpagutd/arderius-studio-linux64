#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
I="$ROOT/studio-preview/0.01/ide"
S="$ROOT/studio-preview/media-workspace-next"
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
CC=${CC:-gcc}
mkdir -p "$B/ide-assets" "$B/ide-assets/library"
B=$(cd "$B" && pwd)
cp -a "$I/library/." "$B/ide-assets/library/"
cp -a "$HERE/pascal" "$B/ide-assets/"
CAT=$(mktemp -d "$B/catalog.XXXXXX")
trap 'rm -rf "$CAT"' EXIT
python3 "$I/tools/build_wizard_catalog.py" "$CAT" >/dev/null
mv -f "$CAT/catalog.db" "$CAT/catalog.pack" "$B/ide-assets/library/"
CFLAGS=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DARD_LINUX_IDE -DARDERIUS_SHARED_FILEIO -DAR_HOST_TEST -DARTSQL_HOST -DARTSQL_DYNAMIC -I"$HERE" -I"$HERE/include" -I"$I/src" -I"$S/core")
CORE=("$I"/src/{editor,config,pascal,menu,sourcefile}.c "$I"/src/components/component.c "$I"/src/rad/{form,document,events}.c "$I"/src/sql/{engine,project}.c "$I"/src/wizard/catalog.c "$S/core/fileio.c" "$HERE/ide_host.c" "$HERE/db_model.c" "$HERE/db_workspace.c")
LUAFLAGS=();LUALIB=();LUA_SRC=()
if pkg-config --exists lua5.4;then
 read -r -a LUAFLAGS <<< "$(pkg-config --cflags lua5.4)"
 read -r -a LUALIB <<< "$(pkg-config --libs lua5.4)"
 LUA_SRC=("$I/src/lua/runtime.c")
elif [[ "${1:-}" == --test && "${CI:-}" != true ]];then
 LUAFLAGS=(-DARD_TEST_NO_LUA)
else
 echo "Missing Lua 5.4 development package (liblua5.4-dev on Debian/Ubuntu)." >&2;exit 1
fi
if [[ "${1:-}" == --test ]];then
 if [[ "${CI:-}" == true ]];then command -v fpc >/dev/null || { echo "Free Pascal missing";exit 1; };fi
 "$CC" "${CFLAGS[@]}" "${LUAFLAGS[@]}" "$HERE/tests/test_ide_menu.c" "${CORE[@]}" "${LUA_SRC[@]}" "${LUALIB[@]}" -ldl -lm -o "$B/test-ide-menus"
 T=$(mktemp -d "$B/ide-test.XXXXXX")
 (cd "$T" && "$B/test-ide-menus")
 "$CC" "${CFLAGS[@]}" "$HERE/tests/test_db_model.c" "$HERE/db_model.c" "$HERE/db_workspace.c" "$I/src/sql/engine.c" -ldl -o "$B/test-db-model"
 U=$(mktemp -d "$B/db-test.XXXXXX")
 (cd "$U" && "$B/test-db-model" "$B/ide-assets/library/catalog.db")
 exit
fi
read -r -a XFLAGS <<< "$(pkg-config --cflags x11 cairo cairo-xlib)"
read -r -a XLIBS <<< "$(pkg-config --libs x11 cairo cairo-xlib)"
"$CC" "${CFLAGS[@]}" "${LUAFLAGS[@]}" "${XFLAGS[@]}" -DAR_LINUX_FIXED_SIZE  "$I/src/ide.c" "${CORE[@]}" "${LUA_SRC[@]}" "$HERE/x11.c" "$HERE/input.c" "${LUALIB[@]}" "${XLIBS[@]}" -ldl -lm -o "$B/arderius-ide"

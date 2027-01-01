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
CORE=("$HERE/team/git_service.c" "$I"/src/{editor,config,pascal,menu,sourcefile}.c "$I"/src/components/component.c "$I"/src/rad/{form,document,events,design}.c "$I"/src/sql/{engine,project}.c "$I"/src/wizard/catalog.c "$S/core/fileio.c" "$S/core/filebrowse.c" "$S/core/history.c" "$HERE/ide_host.c" "$HERE/debug_model.c" "$HERE/db_model.c" "$HERE/db_workspace.c")
source "$HERE/lua-sdk.sh"
"$CC" -std=c11 -O2 -Wall -Wextra "${LUAFLAGS[@]}" "$HERE/lua_cli.c" "$HERE/lua_debug.c" "$HERE/lua_analyze.c" "$HERE/debug_model.c" "${LUALIB[@]}" -lm -ldl -o "$B/arderius-lua"
"$CC" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation "$HERE/verify_runner.c" -o "$B/arderius-verify"
LUA_SRC=("$I/src/lua/runtime.c")
if [[ "${1:-}" == --headless ]]; then exit 0; fi
if [[ "${1:-}" == --test ]];then
 if [[ "${CI:-}" == true ]];then command -v fpc >/dev/null || { echo "Free Pascal missing";exit 1; };command -v gdb >/dev/null || { echo "GDB missing";exit 1; };fi
 "$CC" "${CFLAGS[@]}" "${LUAFLAGS[@]}" "$HERE/tests/test_ide_menu.c" "${CORE[@]}" "${LUA_SRC[@]}" "${LUALIB[@]}" -ldl -lm -o "$B/test-ide-menus"
 T=$(mktemp -d "$B/ide-test.XXXXXX")
 (cd "$T" && "$B/test-ide-menus")
 "$CC" "${CFLAGS[@]}" "$HERE/tests/test_rad_runtime.c" "$HERE/rad_runtime.c" -o "$B/test-rad-runtime"
 "$CC" "${CFLAGS[@]}" "$HERE/tests/native_rad_fixture.c" "$I"/src/rad/{form,events}.c -o "$B/native-rad-fixture"
 (cd "$T" && "$B/native-rad-fixture" "$I/library" && grep -Fq "ard_rad_loop(@RadDispatch)" native-rad.pas && "$CC" -std=c11 -Wall -Wextra -I"$HERE" -fsyntax-only native-rad.c)
 echo "PASS: native Pascal template and compilable C template generation."
 "$B/test-rad-runtime"
 "$CC" "${CFLAGS[@]}" "$HERE/tests/test_db_model.c" "$HERE/db_model.c" "$HERE/db_workspace.c" "$I/src/sql/engine.c" -ldl -o "$B/test-db-model"
 U=$(mktemp -d "$B/db-test.XXXXXX")
 (cd "$U" && "$B/test-db-model" "$B/ide-assets/library/catalog.db")
 exit
fi
read -r -a XFLAGS <<< "$(pkg-config --cflags x11 cairo cairo-xlib)"
read -r -a XLIBS <<< "$(pkg-config --libs x11 cairo cairo-xlib)"
"$CC" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -fPIC -shared -DAR_LINUX_FIXED_SIZE -I"$HERE/include" "${XFLAGS[@]}" "$HERE/rad_runtime.c" "$HERE/x11.c" "$HERE/input.c" "${XLIBS[@]}" -lm -o "$B/ide-assets/libardrad.so"

"$CC" "${CFLAGS[@]}" "${LUAFLAGS[@]}" "${XFLAGS[@]}" -DAR_LINUX_FIXED_SIZE  "$I/src/ide.c" "${CORE[@]}" "${LUA_SRC[@]}" "$HERE/x11.c" "$HERE/input.c" "${LUALIB[@]}" "${XLIBS[@]}" -ldl -lm -o "$B/arderius-ide"

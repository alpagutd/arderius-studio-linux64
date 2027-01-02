#!/usr/bin/env bash
# Explicit opt-in. Standard X11 build neither downloads nor links Turbo Vision.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
I="$ROOT/studio-preview/0.01/ide/src"
S="$ROOT/studio-preview/media-workspace-next/core"
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
CC=${CC:-gcc}
CXX=${CXX:-g++}
mkdir -p "$B/tvision-obj"
B=$(cd "$B" && pwd)
export ARDERIUS_LINUX_BUILD="$B"
bash "$HERE/ide-build.sh" --headless
source "$HERE/lua-sdk.sh"
flags=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -DARTSQL_HOST -DARTSQL_DYNAMIC -DARDERIUS_SHARED_FILEIO -I"$HERE" -I"$I" -I"$S")
sources=("$HERE/team/git_service.c" "$HERE/tvision/session.c" "$HERE/ide_host.c" "$HERE/debug_model.c" "$I"/{editor,sourcefile}.c "$I"/sql/{engine,project}.c "$I"/rad/{form,document,events}.c "$S/fileio.c")
objs=()
for f in "${sources[@]}"; do
    obj="$B/tvision-obj/$(basename "$f" .c).o"
    "$CC" "${flags[@]}" "${LUAFLAGS[@]}" -c "$f" -o "$obj"
    objs+=("$obj")
done
if [[ "${1:-}" == --test-core || "${1:-}" == --test ]];then
    "$CC" "${flags[@]}" "$HERE/tvision/test_session.c" "${objs[@]}" "${LUALIB[@]}" -ldl -lm -o "$B/test-tvision-session"
    "$B/test-tvision-session"
    [[ "${1:-}" != --test-core ]] || exit 0
fi
source "$HERE/tvision-sdk.sh"
"$CXX" -std=c++14 -O2 -Wall -Wextra -Wno-deprecated -Wno-unknown-pragmas -ffunction-sections -fdata-sections -I"$TV/include" "$HERE/tvision/ide.cpp" "${objs[@]}" "$B/tvision-sdk/build/libtvision.a" "${curses_libs[@]}" "${LUALIB[@]}" -ldl -lm -Wl,--gc-sections -o "$B/arderius-ide-tui"
echo "Tvision IDE: $B/arderius-ide-tui"
if [[ "${1:-}" == --test ]];then
    py=python3
    if [[ -x /usr/bin/python3 ]] && /usr/bin/python3 -c "import pyte" 2>/dev/null;then py=/usr/bin/python3;fi
    "$py" "$HERE/tvision/test_terminal.py" "$B/arderius-ide-tui"
fi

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
sources=("$HERE/tvision/session.c" "$HERE/ide_host.c" "$HERE/debug_model.c" "$I"/{editor,sourcefile}.c "$I"/sql/{engine,project}.c "$I"/rad/{form,document,events}.c "$S/fileio.c")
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
for tool in cmake git "$CXX"; do
    command -v "$tool" >/dev/null || { echo "Missing Tvision build tool: $tool" >&2;exit 1; }
done
pkg-config --exists ncursesw || { echo "Install ncurses wide-character development headers (ncurses / libncurses-dev)." >&2;exit 1; }
# Reproducible upstream version. A local checkout may be supplied, but its
# actual commit must match, and it must not carry tracked modifications.
rev=a098e9a7b97254bb9f7a36f7b2b4e697561ba27a
TV=${ARDERIUS_TVISION_SOURCE:-"$B/tvision-sdk/source"}
if [[ ! -d "$TV/.git" ]]; then
    if [[ -n "${ARDERIUS_TVISION_SOURCE:-}" || -e "$TV" ]];then echo "Expected a clean Magiblot Tvision git checkout: $TV" >&2;exit 1;fi
    mkdir -p "$(dirname "$TV")"
    tmp=$(mktemp -d "$(dirname "$TV")/checkout.XXXXXX")
    trap 'rm -rf "$tmp"' EXIT
    git -C "$tmp" init -q
    git -C "$tmp" fetch --depth=1 https://github.com/magiblot/tvision.git "$rev"
    git -C "$tmp" checkout -q --detach FETCH_HEAD
    mv "$tmp" "$TV"
    trap - EXIT
fi
TV=$(cd "$TV" && pwd)
[[ "$(git -C "$TV" rev-parse HEAD)" == "$rev" && -z "$(git -C "$TV" status --porcelain --untracked-files=no)" ]] || { echo "Expected clean Tvision revision $rev" >&2;exit 1; }
cmake -S "$TV" -B "$B/tvision-sdk/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER="$CXX" -DTV_BUILD_EXAMPLES=OFF -DTV_BUILD_TESTS=OFF -DTV_BUILD_USING_GPM=OFF -DTV_REDUCE_APP_SIZE=ON
cmake --build "$B/tvision-sdk/build" --target tvision --parallel "${ARDERIUS_BUILD_JOBS:-2}"
read -r -a curses_libs <<< "$(pkg-config --libs ncursesw)"
"$CXX" -std=c++14 -O2 -Wall -Wextra -Wno-deprecated -Wno-unknown-pragmas -ffunction-sections -fdata-sections -I"$TV/include" "$HERE/tvision/ide.cpp" "${objs[@]}" "$B/tvision-sdk/build/libtvision.a" "${curses_libs[@]}" "${LUALIB[@]}" -ldl -lm -Wl,--gc-sections -o "$B/arderius-ide-tui"
echo "Tvision IDE: $B/arderius-ide-tui"
if [[ "${1:-}" == --test ]];then
    python3 "$HERE/tvision/test_terminal.py" "$B/arderius-ide-tui"
fi

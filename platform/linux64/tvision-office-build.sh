#!/usr/bin/env bash
# Optional native Office terminal frontend; no X11/Cairo link dependency.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
S="$ROOT/studio-preview/media-workspace-next"
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
IDE="$ROOT/studio-preview/0.01/ide/src"
CC=${CC:-gcc}
CXX=${CXX:-g++}
mkdir -p "$B/tvision-office-obj"
B=$(cd "$B" && pwd)
flags=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -DARD_LINUX_TYPOGRAPHY -DARD_LINUX_MATH -I"$HERE" -I"$S/core" -I"$S/app" -I"$IDE" -DARTSQL_HOST -DARTSQL_DYNAMIC)
sources=("$HERE"/tvision/{office_session,word,sheet_session,dtp_session}.c "$HERE/preview/preview.c" "$S"/core/{fileio,story,sheet,chart,geometry,vector_path,raster,flow,render,pdf,history}.c "$S"/app/{document,page,pagefile,render_page,export,changes,office_tools}.c "$HERE"/{typography,sheet_lapack,db_model,db_workspace,db_sheet,office_libraries}.c "$IDE/sql/engine.c")
objs=()
for f in "${sources[@]}";do
    obj="$B/tvision-office-obj/$(basename "$f" .c).o"
    "$CC" "${flags[@]}" -c "$f" -o "$obj"
    objs+=("$obj")
done
if [[ "${1:-}" == --test || "${1:-}" == --test-core ]];then
    "$CC" "${flags[@]}" "$HERE/tvision/test_word.c" "${objs[@]}" -ldl -lm -o "$B/test-tvision-word"
    "$B/test-tvision-word"
    "$CC" "${flags[@]}" "$HERE/tvision/test_sheet.c" "${objs[@]}" -ldl -lm -o "$B/test-tvision-sheet"
    "$B/test-tvision-sheet"
    "$CC" "${flags[@]}" "$HERE/tvision/test_dtp.c" "${objs[@]}" -ldl -lm -o "$B/test-tvision-dtp"
    "$B/test-tvision-dtp"
    "$CC" "${flags[@]}" "$HERE/preview/test_preview.c" "${objs[@]}" -ldl -lm -o "$B/test-preview"
    "$B/test-preview"
    [[ "${1:-}" != --test-core ]] || exit 0
fi
ARDERIUS_LINUX_BUILD="$B" bash "$HERE/preview-build.sh"
source "$HERE/tvision-sdk.sh"
"$CXX" -std=c++14 -O2 -Wall -Wextra -Wno-deprecated -Wno-unknown-pragmas -ffunction-sections -fdata-sections -I"$TV/include" -I"$HERE" -I"$S/core" -I"$IDE" -DARTSQL_HOST "$HERE/tvision/office.cpp" "${objs[@]}" "$B/tvision-sdk/build/libtvision.a" "${curses_libs[@]}" -ldl -lm -Wl,--gc-sections -o "$B/arderius-office-tui"
echo "Tvision Office: $B/arderius-office-tui"
if [[ "${1:-}" == --test ]];then
    py=python3
    if [[ -x /usr/bin/python3 ]] && /usr/bin/python3 -c "import pyte" 2>/dev/null;then py=/usr/bin/python3;fi
    "$py" "$HERE/tvision/test_word_terminal.py" "$B/arderius-office-tui"
    "$py" "$HERE/tvision/test_sheet_terminal.py" "$B/arderius-office-tui"
    "$py" "$HERE/tvision/test_dtp_terminal.py" "$B/arderius-office-tui"
fi

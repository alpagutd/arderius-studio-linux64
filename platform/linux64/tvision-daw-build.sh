#!/usr/bin/env bash
# The terminal DAW links the same portable project and timeline engine as X11.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
S="$ROOT/studio-preview/media-workspace-next"
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
CC=${CC:-gcc}
CXX=${CXX:-g++}
mkdir -p "$B/tvision-daw-obj"
B=$(cd "$B" && pwd)
flags=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -pthread -I"$S/core" -I"$S/media/core")
sources=("$S"/media/core/{timeline,media,framefx,analysis,kit,midi,synth,song,session}.c "$S"/core/{history,geometry,raster,fileio,filebrowse,timeview}.c "$HERE/audio_playback.c")
objs=()
for f in "${sources[@]}";do
    obj="$B/tvision-daw-obj/$(basename "$f" .c).o"
    "$CC" "${flags[@]}" -c "$f" -o "$obj"
    objs+=("$obj")
done
if [[ "${1:-}" == --test || "${1:-}" == --test-core ]];then
    "$CXX" -std=c++14 -O2 -Wall -Wextra -fPIE -pie "$HERE/vst3/catalog.cpp" "$HERE/vst3/test_catalog.cpp" -o "$B/test-vst3-catalog"
    "$B/test-vst3-catalog"
    "$CC" "${flags[@]}" "$HERE/tvision/test_daw.c" "${objs[@]}" -lm -ldl -pthread -o "$B/test-tvision-daw"
    tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
    (cd "$tmp"; "$B/test-tvision-daw")
    "$CC" "${flags[@]}" "$S/media/tests/test_media.c" "${objs[@]}" -lm -ldl -pthread -o "$B/test-daw-media"
    "$CC" "${flags[@]}" "$S/media/tests/test_session.c" "${objs[@]}" -lm -ldl -pthread -o "$B/test-daw-session"
    mkdir "$tmp/mix"
    "$CC" "${flags[@]}" "$HERE/tests/test_audio_playback.c" "${objs[@]}" -lm -ldl -pthread -o "$B/test-audio-playback"
    (cd "$tmp/mix"; "$B/test-daw-media"; "$B/test-daw-session"; "$B/test-audio-playback")
    [[ "${1:-}" != --test-core ]] || exit 0
    rm -rf "$tmp";trap - EXIT
fi
source "$HERE/tvision-sdk.sh"
"$CXX" -std=c++14 -O2 -Wall -Wextra -Wno-deprecated -Wno-unknown-pragmas -ffunction-sections -fdata-sections -I"$TV/include" -I"$S/core" -I"$S/media/core" "$HERE/tvision/daw.cpp" "$HERE/vst3/catalog.cpp" "$HERE/vst3/rack.cpp" "${objs[@]}" "$B/tvision-sdk/build/libtvision.a" "${curses_libs[@]}" -lm -ldl -pthread -Wl,--gc-sections -o "$B/arderius-daw-tui"
echo "Tvision DAW: $B/arderius-daw-tui"
if [[ "${1:-}" == --test ]];then
    py=python3
    if [[ -x /usr/bin/python3 ]] && /usr/bin/python3 -c "import pyte" 2>/dev/null;then py=/usr/bin/python3;fi
    "$py" "$HERE/tvision/test_daw_terminal.py" "$B/arderius-daw-tui"
fi

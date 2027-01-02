#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
S="$ROOT/studio-preview/media-workspace-next"
W=$(mktemp -d);trap 'rm -rf "$W"' EXIT
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -Werror -pthread \
    -DAR_HOST_TEST -DAR_UNIFIED=1 -DAR_MEDIA_MENUS -DAR_LINUX_SOUNDFONTS -DARD_LINUX_PCM \
    -I"$HERE/.." -I"$S/media/app" -I"$S/media/tests/mock" \
    "$HERE/test_media_menu.c" "$HERE/../soundfonts.c" "$HERE/../audio_playback.c" \
    "$S"/media/core/{timeline,media,framefx,analysis,kit,midi,synth,song,session}.c \
    "$S"/core/{history,geometry,raster,fileio,filebrowse,timeview,dropmenu}.c -lm -ldl -o "$W/test"
(cd "$W" && ./test)

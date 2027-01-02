#!/usr/bin/env bash
# Build directly from the existing common source snapshot; no copy or fork.
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
SRC=${ARDERIUS_STUDIO_SRC:-"$ROOT/studio-preview/media-workspace-next"}
OUT=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
CC=${CC:-gcc}
case "${1:---build}" in --build|--test|--smoke);;*) echo "Usage: bash $0 [--build|--test|--smoke]" >&2;exit 2;;esac
test -f "$SRC/app/main.c" && test -f "$SRC/media/app/main.c" || { echo "Studio source missing: $SRC" >&2;exit 1; }
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
SRC=$(cd "$SRC" && pwd)
FLAGS=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation)
"$CC" "${FLAGS[@]}" -Werror "$HERE/input.c" "$HERE/tests/test_input.c" -o "$OUT/test-input"
"$OUT/test-input"
if [[ "${1:-}" == --test ]]; then
    bash "$HERE/tests/shared-ide-fileio.sh"
    bash "$HERE/ide-build.sh" --test
    bash "$HERE/tests/lua-studio.sh"
    bash "$HERE/tests/db-office.sh"
    bash "$HERE/tests/office-libraries.sh"
    bash "$HERE/tests/sheet-math.sh"
    bash "$HERE/tests/typography.sh"
    bash "$HERE/tests/media-ffmpeg.sh"
    bash "$HERE/tests/media-menu.sh"
    bash "$HERE/tests/soundfonts.sh"
    bash "$SRC/build-host.sh"
    exit
fi
if [[ "$(uname -m)" != x86_64 ]];then echo "Linux64 target requires x86_64" >&2;exit 1;fi
if ! pkg-config --exists x11 cairo cairo-xlib;then
    echo "Install X11 and Cairo development packages (Arch/Velox: libx11 cairo; Debian: libx11-dev libcairo2-dev)." >&2
    exit 1
fi
read -r -a CFLAGS <<< "$(pkg-config --cflags x11 cairo cairo-xlib)"
read -r -a LIBS <<< "$(pkg-config --libs x11 cairo cairo-xlib)"
# AR_HOST_TEST currently selects the existing shared POSIX filesystem adapter.
# No mock headers or syscall stubs are linked; the X11 bridge supplies UI calls.
FLAGS+=(-DAR_HOST_TEST -I"$HERE/include" "${CFLAGS[@]}")
B="$OUT"
source "$HERE/lua-sdk.sh"
cd "$SRC"
OFFICE=(core/{fileio,story,filebrowse,dropmenu,viewport,sheet,chart,geometry,vector_path,raster,flow,render,pdf,history,recipe}.c app/{document,page,pagefile,render_page,export,changes,office_tools,wizard}.c app/main.c)
MEDIA=(-DAR_LINUX_FFMPEG -DAR_LINUX_SOUNDFONTS -I"$HERE" -I"$SRC/media/core" "$HERE/media_ffmpeg.c" "$HERE/soundfonts.c" media/core/{timeline,media,framefx,analysis,kit,midi,synth,song,session}.c core/{history,geometry,raster,fileio,filebrowse,timeview}.c)
PLATFORM=("$HERE/x11.c" "$HERE/input.c")
IDE="$ROOT/studio-preview/0.01/ide/src"
DB=("$HERE/db_model.c" "$HERE/db_workspace.c" "$HERE/db_sheet.c" "$IDE/sql/engine.c")
"$CC" "${FLAGS[@]}" -DARD_LINUX_DATABASE -DARD_LINUX_OFFICE_LIBS -DARD_LINUX_MATH -DARD_LINUX_TYPOGRAPHY -DARD_LINUX_LUA "${LUAFLAGS[@]}" -I"$SRC/core" -DARTSQL_HOST -DARTSQL_DYNAMIC -I"$HERE" -I"$IDE" "${OFFICE[@]}" "$HERE/office_lua.c" "$HERE/studio_lua.c" "${LUALIB[@]}" "$HERE/office_libraries.c" "$HERE/sheet_lapack.c" "$HERE/typography.c" "${DB[@]}" "${PLATFORM[@]}" "${LIBS[@]}" -ldl -lm -o "$OUT/arderius-office"
"$CC" "${FLAGS[@]}" -DAR_UNIFIED=1 -DAR_MEDIA_MENUS -DAR_LINUX_FIXED_SIZE -DARD_LINUX_PCM -DARD_LINUX_LUA "${LUAFLAGS[@]}" "${MEDIA[@]}" "$HERE/audio_playback.c" -pthread -ldl "$HERE/media_lua.c" "$HERE/midi_lua.c" "$HERE/studio_lua.c" "${LUALIB[@]}" core/dropmenu.c media/app/main.c "${PLATFORM[@]}" "${LIBS[@]}" -lm -o "$OUT/arderius-media"
"$CC" "${FLAGS[@]}" "${MEDIA[@]}" media/app/kit_cli.c -lm -o "$OUT/ardmedia"
"$CC" "${FLAGS[@]}" -Werror "$HERE/tests/test_x11.c" "${PLATFORM[@]}" "${LIBS[@]}" -o "$OUT/test-x11"
ARDERIUS_LINUX_BUILD="$OUT" bash "$HERE/ide-build.sh"
file "$OUT/arderius-office" "$OUT/arderius-media" "$OUT/arderius-ide"
echo "Linux64 executables: $OUT"
if [[ "${1:-}" == --smoke ]];then
    bash "$HERE/tests/smoke.sh" "$OUT"
fi

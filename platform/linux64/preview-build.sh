#!/usr/bin/env bash
# Optional direct Linux-console helper. No X11, Wayland or root requirement.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
B=${ARDERIUS_LINUX_BUILD:-"$HERE/../../build/linux64"}
mkdir -p "$B";B=$(cd "$B" && pwd)
flags=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation)
libs=()
if pkg-config --exists libdrm;then
    read -r -a drmflags <<< "$(pkg-config --cflags libdrm)"
    read -r -a libs <<< "$(pkg-config --libs libdrm)"
    flags+=(-DARD_PREVIEW_DRM "${drmflags[@]}")
    echo "Preview: optional DRM/KMS backend enabled"
else
    if [[ "${ARDERIUS_REQUIRE_DRM:-0}" == 1 ]];then echo "libdrm development package required" >&2;exit 1;fi
    echo "Preview: portable PDF raster helper (libdrm SDK not installed)"
fi
"${CC:-gcc}" "${flags[@]}" "$HERE"/preview/{main,preview,kms}.c "${libs[@]}" -o "$B/arderius-preview"

#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
S=${ARDERIUS_STUDIO_SRC:-"$ROOT/studio-preview/media-workspace-next"}
I=${ARDERIUS_IDE_SRC:-"$ROOT/studio-preview/0.01/ide"}
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -Werror \
    -DAR_HOST_TEST -DAR_FS_FAULT_TEST -DARDERIUS_SHARED_FILEIO \
    -I"$S/core" -I"$I/src" "$HERE/test_shared_ide_fileio.c" \
    "$I/src/sourcefile.c" "$S/core/fileio.c" -o "$W/test"
(cd "$W" && ./test)

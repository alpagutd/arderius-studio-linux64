#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
CORE="$ROOT/studio-preview/media-workspace-next/core"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
FLAGS=(-std=c11 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation -I"$CORE" -I"$HERE")
"${CC:-gcc}" "${FLAGS[@]}" "$HERE/tests/test_sheet_math.c" "$CORE/sheet.c" -lm -o "$TMP/portable"
"$TMP/portable"
"${CC:-gcc}" "${FLAGS[@]}" -DARD_LINUX_MATH "$HERE/tests/test_sheet_math.c" "$CORE/sheet.c" "$HERE/sheet_lapack.c" -ldl -lm -o "$TMP/native"
"$TMP/native"
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Werror -fPIC -shared "$HERE/tests/block_lapack.c" -ldl -o "$TMP/block.so"
ARD_TEST_EXPECT_MISSING=1 LD_PRELOAD="$TMP/block.so" "$TMP/native"
S="$ROOT/studio-preview/media-workspace-next"
COMMON=("$S"/core/{fileio,story,filebrowse,dropmenu,viewport,sheet,chart,geometry,vector_path,raster,flow,render,pdf,history,recipe}.c "$S"/app/{document,page,pagefile,render_page,export,changes,office_tools,wizard}.c)
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -DARD_LINUX_MATH -I"$CORE" -I"$HERE" -I"$S/tests/mock" \
    "$HERE/tests/test_sheet_math_ui.c" "$HERE/sheet_lapack.c" "${COMMON[@]}" -lm -ldl -o "$TMP/test-ui"
"$TMP/test-ui"

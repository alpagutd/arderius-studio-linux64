#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
S="$ROOT/studio-preview/media-workspace-next"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
export ARDERIUS_TEXT_FONT=Sans
unset ARDERIUS_DISABLE_TYPOGRAPHY
FLAGS=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -DARD_LINUX_TYPOGRAPHY -I"$S/core" -I"$S/app" -I"$HERE")
COMMON=("$S"/core/{fileio,story,filebrowse,dropmenu,viewport,sheet,chart,geometry,raster,flow,render,pdf,history,recipe}.c "$S"/app/{document,page,pagefile,render_page,export,changes,office_tools,wizard}.c "$HERE/typography.c")
"${CC:-gcc}" "${FLAGS[@]}" "$HERE/tests/test_typography.c" "${COMMON[@]}" -ldl -lm -o "$TMP/test"
"$TMP/test" "$TMP"
mkdir "$TMP/fallback" "$TMP/missing"
ARDERIUS_DISABLE_TYPOGRAPHY=1 "$TMP/test" "$TMP/fallback"
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Werror -fPIC -shared "$HERE/tests/block_pango.c" -ldl -o "$TMP/block.so"
ARD_TEST_MISSING_PANGO=1 LD_PRELOAD="$TMP/block.so" "$TMP/test" "$TMP/missing"
if [[ -f "$TMP/word.pdf" ]];then
    pdftotext "$TMP/word.pdf" "$TMP/word.txt"
    grep -F 'Café İstanbul' "$TMP/word.txt"
    pdftotext "$TMP/dtp.pdf" "$TMP/dtp.txt"
    grep -F 'linked text continues' "$TMP/dtp.txt"
    pdfinfo "$TMP/dtp.pdf" | grep -E '^Pages: +2$'
    pdftotext "$TMP/sheet.pdf" "$TMP/sheet.txt"
    grep -F 'Café' "$TMP/sheet.txt"
    grep -Fx '5' "$TMP/sheet.txt"
    pdfimages -list "$TMP/dtp.pdf" | grep -E 'image +2 +2 '
    echo "PASS: Word/DTP/Sheet PDFs have extractable Unicode, numeric formula values and embedded raster; DTP has two linked pages"
fi
"${CC:-gcc}" "${FLAGS[@]}" -I"$S/tests/mock" "$HERE/tests/test_typography_ui.c" "${COMMON[@]}" -ldl -lm -o "$TMP/test-ui"
"$TMP/test-ui"
ARDERIUS_DISABLE_TYPOGRAPHY=1 "$TMP/test-ui"

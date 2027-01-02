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
COMMON=("$S"/core/{fileio,story,filebrowse,dropmenu,viewport,sheet,chart,geometry,vector_path,raster,flow,render,pdf,history,recipe}.c "$S"/app/{document,page,pagefile,render_page,export,changes,office_tools,wizard}.c "$HERE/typography.c")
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

"${CC:-gcc}" "${FLAGS[@]}" "$HERE/tests/test_rich_story.c" "${COMMON[@]}" -ldl -lm -o "$TMP/test-rich"
"$TMP/test-rich" "$TMP"
ARDERIUS_DISABLE_TYPOGRAPHY=1 "$TMP/test-rich" "$TMP/fallback"
ARD_TEST_MISSING_PANGO=1 LD_PRELOAD="$TMP/block.so" "$TMP/test-rich" "$TMP/missing"
if [[ -f "$TMP/rich.pdf" ]];then
    pdftotext "$TMP/rich.pdf" "$TMP/rich.txt"
    grep -F 'Title' "$TMP/rich.txt"
    grep -F 'Café print' "$TMP/rich.txt"
    pdffonts "$TMP/rich.pdf" | tee "$TMP/fonts.txt"
    awk 'NR>2 && $(NF-4)=="yes" {n++} END {exit !(n>=2)}' "$TMP/fonts.txt"
    pdftotext "$TMP/rich-dtp.pdf" "$TMP/rich-dtp.txt"
    grep -F 'Second page continuation.' "$TMP/rich-dtp.txt"
    pdfinfo "$TMP/rich-dtp.pdf" | grep -E '^Pages: +2$'
fi

# Copy only local installed test font files into a temporary, isolated user library.
fixture=$(fc-list --format '%{file}\n' | grep -Ei '\.(ttf|otf)$' | sort -u | sed -n '1p')
test -n "$fixture"
mkdir -p "$TMP/font-src" "$TMP/font-extras" "$TMP/font-user" "$TMP/font-off" "$TMP/font-none"
ext="${fixture##*.}"
cp "$fixture" "$TMP/import.$ext"
cp "$fixture" "$TMP/font-src/second.$ext"
cp "$fixture" "$TMP/font-extras/extra.$ext"
printf 'not a font\n' > "$TMP/font-src/bad.ttf"
"${CC:-gcc}" "${FLAGS[@]}" "$HERE/tests/test_font_library.c" "${COMMON[@]}" -ldl -lm -o "$TMP/test-fonts"
XDG_DATA_HOME="$TMP/font-user" ARDERIUS_FONT_DIR="$TMP/font-extras" "$TMP/test-fonts" "$TMP" "$TMP/import.$ext" "$TMP/font-src"
XDG_DATA_HOME="$TMP/font-off" ARDERIUS_DISABLE_FONT_LIBRARY=1 "$TMP/test-fonts" "$TMP/font-off" "$TMP/import.$ext" "$TMP/font-src"
ARDERIUS_DISABLE_TYPOGRAPHY=1 "$TMP/test-fonts" "$TMP/font-none" "$TMP/import.$ext" "$TMP/font-src"
if [[ -f "$TMP/named.pdf" ]];then
 pdftotext "$TMP/named.pdf" "$TMP/named.txt"
 grep -F 'Example typeface' "$TMP/named.txt"
fi

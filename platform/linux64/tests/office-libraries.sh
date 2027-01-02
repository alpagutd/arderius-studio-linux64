#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
CORE="$ROOT/studio-preview/media-workspace-next/core"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
python3 - "$TMP" <<'PY'
from pathlib import Path
import struct,sys,zlib
d=Path(sys.argv[1])
# 2x2 opaque red BMP, padded rows.
rows=(b'\0\0\xff'*2+b'\0\0')*2
(d/'red.bmp').write_bytes(b'BM'+struct.pack('<IHHI',54+len(rows),0,0,54)+struct.pack('<IiiHHIIiiII',40,2,2,1,24,0,len(rows),0,0,0,0)+rows)
def chunk(k,b):
    return struct.pack('>I',len(b))+k+b+struct.pack('>I',zlib.crc32(k+b)&0xffffffff)
raw=bytes([0,255,0,0,255,0,0,255,0,0,0,255,0,128,0,0,0,255])
(d/'alpha.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',2,2,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
(d/'bad.png').write_bytes(b'\x89PNG\r\n\x1a\n' + b'invalid')
PY
ffmpeg -nostdin -hide_banner -loglevel error -i "$TMP/red.bmp" -frames:v 1 -pix_fmt yuvj444p "$TMP/red.jpg"
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation -DAR_HOST_TEST -DARD_LINUX_OFFICE_LIBS -I"$CORE" -I"$HERE" \
    "$HERE/tests/test_office_libraries.c" "$HERE/office_libraries.c" "$CORE/raster.c" "$CORE/geometry.c" "$CORE/fileio.c" -lm -ldl -o "$TMP/test"
"$TMP/test" "$TMP"
S="$ROOT/studio-preview/media-workspace-next"
COMMON=("$S"/core/{fileio,story,filebrowse,dropmenu,viewport,sheet,chart,geometry,vector_path,raster,flow,render,pdf,history,recipe}.c "$S"/app/{document,page,pagefile,render_page,export,changes,office_tools,wizard}.c)
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -DARD_LINUX_OFFICE_LIBS -I"$CORE" -I"$HERE" -I"$S/tests/mock" \
    "$HERE/tests/test_office_library_ui.c" "$HERE/office_libraries.c" "${COMMON[@]}" -lm -ldl -o "$TMP/test-ui"
ARDERIUS_SPELL_LANGUAGE=en_US "$TMP/test-ui" "$TMP"

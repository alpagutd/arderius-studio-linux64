#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
S="$ROOT/studio-preview/media-workspace-next"
I="$ROOT/studio-preview/0.01/ide/src"
P="$ROOT/platform/linux64"
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
CFLAGS=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DARD_LINUX_DATABASE -DARTSQL_HOST -DARTSQL_DYNAMIC -DAR_HOST_TEST -I"$P" -I"$I" -I"$P/include")
COMMON=("$S"/core/{fileio,story,filebrowse,dropmenu,viewport,sheet,chart,geometry,vector_path,raster,flow,render,pdf,history,recipe}.c "$S"/app/{document,page,pagefile,render_page,export,changes,office_tools,wizard}.c)
"${CC:-gcc}" "${CFLAGS[@]}" "$HERE/test_office_db.c" "${COMMON[@]}" "$P/db_model.c" "$P/db_workspace.c" "$P/db_sheet.c" "$I/sql/engine.c" -ldl -lm -o "$W/test-office-db"
(cd "$W" && ./test-office-db)

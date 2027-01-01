#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
IDE="$ROOT/studio-preview/0.01/ide/src"
CC=${CC:-gcc}
mkdir -p "$B"
B=$(cd "$B" && pwd)
source "$HERE/lua-sdk.sh"
"$CC" -std=c11 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation -DARTSQL_HOST -DARTSQL_DYNAMIC "${LUAFLAGS[@]}" "$HERE/debug-server/service.c" "$HERE/jobs/common.c" "$HERE/ide_host.c" "$HERE/debug_model.c" "$IDE/sql/engine.c" -ldl -lm -o "$B/arderius-debug"
echo "Debug Server: $B/arderius-debug"
if [[ "${1:-}" == --test ]];then
    python3 "$HERE/debug-server/test_debug.py" "$B"
fi

#!/usr/bin/env bash
set -euo pipefail
OUT=$(realpath "$1")
HERE=$(cd "$(dirname "$0")" && pwd)
"$OUT/test-x11"
WORK=$(mktemp -d)
pid=
cleanup(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null || true;wait "$pid" 2>/dev/null || true;fi;rm -rf "$WORK"; }
trap cleanup EXIT
cd "$WORK"
run(){
    "$OUT/$1" >"$1.log" 2>&1 & pid=$!
    if ! "$OUT/test-x11" --close "$2";then cat "$1.log";return 1;fi
    for n in {1..100};do
        if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;echo "PASS: $1 real X11 startup and normal close";return;fi
        sleep .05
    done
    cat "$1.log"
    echo "$1 failed to exit normally" >&2;return 1
}
run arderius-office "Arderius Office"
run arderius-media "Arderius Media Workspace"
run arderius-ide "Arderius IDE Linux64 Preview"
bash "$HERE/ide-x11.sh" "$OUT"
bash "$HERE/db-office-x11.sh" "$OUT"

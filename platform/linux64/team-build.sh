#!/usr/bin/env bash
# Optional unprivileged SSH session launcher, no daemon or SDK dependency.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
mkdir -p "$B"
B=$(cd "$B" && pwd)
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation "$HERE/team/session.c" "$HERE/team/git_service.c" -o "$B/arderius-session"
echo "Linux account workspace launcher: $B/arderius-session"
if [[ "${1:-}" == --test ]];then
    python3 "$HERE/team/test_session.py" "$B/arderius-session"
    python3 "$HERE/team/test_git.py" "$B/arderius-session"
fi

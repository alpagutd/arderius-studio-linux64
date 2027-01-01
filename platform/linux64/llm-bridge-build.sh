#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
mkdir -p "$B"
B=$(cd "$B" && pwd)
command -v python3 >/dev/null
install -m755 "$HERE/llm-bridge/bridge.py" "$B/arderius-llm"
echo "LLM Bridge: $B/arderius-llm"
if [[ "${1:-}" == --test ]]; then
    python3 "$HERE/llm-bridge/test_bridge.py" "$B"
fi

#!/usr/bin/env bash
# Optional VST3 MIT interface SDK; never required for ordinary editing.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
SDK=${ARDERIUS_VST3_SDK:-}
if [[ -z "$SDK" || ! -f "$SDK/pluginterfaces/base/ipluginbase.h" || ! -f "$SDK/LICENSE.txt" ]];then
    echo "Set ARDERIUS_VST3_SDK to an installed official MIT-licensed VST3 SDK 3.8+." >&2
    exit 2
fi
grep -qi 'MIT License' "$SDK/LICENSE.txt" || { echo "Use the MIT-licensed SDK; older SDK versions require separate license review." >&2;exit 2; }
mkdir -p "$B"
B=$(cd "$B" && pwd)
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -I"$SDK" "$HERE/vst3/probe.cpp" "$HERE/vst3/catalog.cpp" -ldl -o "$B/arderius-vst3-probe"
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wno-misleading-indentation -I"$SDK" "$HERE/vst3/worker.cpp" -ldl -o "$B/arderius-vst3-worker"
cp "$SDK/LICENSE.txt" "$B/VST3-SDK-LICENSE.txt"
echo "VST3 worker: $B/arderius-vst3-worker"
echo "VST3 probe: $B/arderius-vst3-probe"
echo "Use timeout 15s $B/arderius-vst3-probe /path/to/Plugin.vst3/Contents/x86_64-linux/Plugin.so"

if [[ "${1:-}" == --test ]];then
    bash "$HERE/tvision-daw-build.sh" --test-core
    "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wno-misleading-indentation -shared -fPIC -I"$SDK" "$HERE/vst3/test_effect.cpp" -o "$B/test-vst3-effect.so"
    "${CXX:-g++}" -std=c++14 -O2 -Wall -Wextra -Wno-misleading-indentation "$HERE/vst3/test_rack.cpp" "$HERE/vst3/rack.cpp" "$HERE/vst3/catalog.cpp" "$B"/tvision-daw-obj/*.o -lm -ldl -pthread -o "$B/test-vst3-rack"
    tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
    (cd "$tmp"; "$B/test-daw-media"; "$B/test-vst3-rack" "$B/test-vst3-effect.so")
fi

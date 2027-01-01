#!/usr/bin/env bash
# Optional VST3 3.8+ MIT SDK factory probe, never required by the DAW.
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
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -I"$SDK" "$HERE/vst3/probe.cpp" "$HERE/vst3/catalog.cpp" -ldl -o "$B/arderius-vst3-probe"
cp "$SDK/LICENSE.txt" "$B/VST3-SDK-LICENSE.txt"
echo "VST3 probe: $B/arderius-vst3-probe"
echo "Use timeout 15s $B/arderius-vst3-probe /path/to/Plugin.vst3/Contents/x86_64-linux/Plugin.so"

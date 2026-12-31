#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$HERE/.." "$HERE/test_soundfonts.c" "$HERE/../soundfonts.c" -o "$W/test"
mkdir -p "$W/data/sounds/sf2" "$W/system/soundfonts" "$W/custom" "$W/home"
# Header-only candidates simulate discovery, not valid playable instruments.
printf 'RIFF\004\000\000\000sfbk' > "$W/data/sounds/sf2/user.sf2"
printf 'RIFF\004\000\000\000sfbk' > "$W/system/soundfonts/system.sf3"
printf 'RIFF\004\000\000\000sfbk' > "$W/custom/custom.SF2"
printf 'bad' > "$W/custom/bad.sf2"
ln -s "$W/data/sounds/sf2/user.sf2" "$W/custom/alias.sf2"
HOME="$W/home" XDG_DATA_HOME="$W/data" XDG_DATA_DIRS="$W/system" ARDERIUS_SOUNDFONT_PATH="$W/custom" ARDERIUS_SOUNDFONT="$W/custom/alias.sf2" "$W/test" isolated
echo "PASS: XDG and extra SoundFont paths, header filter, canonical dedup, rescan and cleanup"
echo "SoundFont candidates in current system:"
"$W/test"

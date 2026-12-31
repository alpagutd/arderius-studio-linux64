#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
S=${ARDERIUS_STUDIO_SRC:-"$ROOT/studio-preview/media-workspace-next"}
for cmd in ffmpeg ffprobe; do
    if ! command -v "$cmd" >/dev/null; then echo "Install FFmpeg and ffprobe for Linux media tests" >&2;exit 1;fi
done
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
"${CC:-gcc}" -std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -Werror \
    -DAR_HOST_TEST -DAR_LINUX_FFMPEG -I"$S/media/core" \
    "$HERE/../media_ffmpeg.c" "$S"/media/core/{timeline,media,framefx}.c \
    "$S"/core/{history,fileio}.c "$S/media/tests/test_media.c" -lm -o "$W/test"
(cd "$W" && ./test)
ffmpeg -v error -i "$W/video.avi" -map 0:v -f rawvideo -pix_fmt bgr24 "$W/frames.raw"
ffmpeg -v error -i "$W/video.avi" -map 0:a -f s16le "$W/audio.raw"
ffmpeg -v error -i "$W/mix.wav" -f s16le "$W/mix.raw"
# Container must decode to exactly the original timeline video (all frames),
# and its embedded audio must be sample-identical to the separate mix.
tail -c +17 "$W/test.arv" > "$W/reference.raw"
cmp "$W/reference.raw" "$W/frames.raw"
cmp "$W/audio.raw" "$W/mix.raw"
if find "$W" -name '.arderius-media.*' -print -quit | grep -q .; then
    echo "Unexpected FFmpeg staging directory" >&2;exit 1
fi
echo "PASS: system FFmpeg export, decoded frames/sample equality, no overwrite and private staging cleanup"

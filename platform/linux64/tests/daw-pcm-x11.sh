#!/usr/bin/env bash
# Actual X11 input drives the common ALSA worker; independent render byte check.
set -euo pipefail
B=$(realpath "$1");W=$(mktemp -d);pid=
cleanup(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi;rm -rf "$W"; }
trap cleanup EXIT
cd "$W"
python3 - <<'PY'
import wave
with wave.open('source.wav','wb') as w:
    w.setnchannels(1);w.setsampwidth(2);w.setframerate(48000)
    w.writeframes(b'\xe8\x03\x18\xfc'*12000)
PY
"$B/test-tvision-daw" --fixture-pcm "$W/pcm.arm"
cat > alsa.conf <<'CFG'
pcm.null { type null }
pcm.capture { type file slave.pcm "null" file "captured.raw" format "raw" }
CFG
ALSA_CONFIG_PATH="$W/alsa.conf" ARDERIUS_AUDIO_DEVICE=capture ARDERIUS_AUDIO_LATENCY_MS=40  "$B/arderius-media" >media.log 2>&1 & pid=$!
WIN=
for i in {1..100};do WIN=$(xdotool search --onlyvisible --name 'Arderius Media Workspace' 2>/dev/null|head -1||true);[[ -n "$WIN" ]]&&break;sleep .1;done
[[ -n "$WIN" ]]||{ cat media.log;exit 1; }
xdotool windowfocus --sync "$WIN"
click(){ xdotool mousemove --window "$WIN" "$1" "$2" click 1;sleep .2; }
click 140 99 # Open unified fixture
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/pcm.arm";xdotool key Return
sleep .3
wait_pcm(){
    for i in {1..100};do
        if [[ -s captured.raw ]] && [[ $(stat -c %s captured.raw) -ge 96000 ]];then break;fi;sleep .1
    done
    cmp expected.raw captured.raw || { cat media.log;ls -la;exit 1; }
    sleep .3
}
click 575 99 # MIDI Play
wait_pcm
rm captured.raw
click 578 74 # Mixer workspace
click 55 99 # Mixer Play from end -> restart
wait_pcm
rm captured.raw
click 65 74 # Audio / DAW
click 330 99 # Audio transport
wait_pcm
rm captured.raw
click 320 74 # MIDI arrangement
click 130 222 # select part at tick 48
click 640 99 # Loop selected part
click 575 99 # Start loop from selected cursor
for i in {1..100};do [[ -s captured.raw ]] && [[ $(stat -c %s captured.raw) -ge 182400 ]] && break;sleep .05;done
click 575 99 # Stop
python3 - <<'PY2'
from pathlib import Path
ref=Path("expected.raw").read_bytes()
with open("captured.raw","rb") as f: got=f.read(182400)
assert got==ref[2400*4:]+ref, (len(got),len(ref))
PY2
click 640 99 # Loop off

"$B/test-x11" --close 'Arderius Media Workspace'
for i in {1..100};do if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;echo "PASS: native X11 MIDI, Mixer and Audio transports rendered identical ALSA PCM; clean close";exit 0;fi;sleep .1;done
cat media.log;exit 1

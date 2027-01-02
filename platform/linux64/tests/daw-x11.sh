#!/usr/bin/env bash
# Native X11 pointer dispatch and independent C project readback.
set -euo pipefail
B=$(realpath "$1")
W=$(mktemp -d)
pid=
cleanup(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi;rm -rf "$W"; }
trap cleanup EXIT
cd "$W"
"$B/test-x11"
"$B/arderius-media" >media.log 2>&1 & pid=$!
WIN=
for i in {1..100};do WIN=$(xdotool search --onlyvisible --name 'Arderius Media Workspace' 2>/dev/null|head -1||true);[[ -n "$WIN" ]]&&break;sleep .1;done
[[ -n "$WIN" ]]||{ cat media.log;exit 1; }
xdotool windowfocus --sync "$WIN"
click(){ xdotool mousemove --window "$WIN" "$1" "$2" click 1;sleep .2; }
# YOFF=54 in Linux64 GUI. Part creation and editor use the existing toolbar;
# batch changes use the common right dock (left=612).
click 645 507 # Next meter: 4/4 -> 3/4 at bar start
click 40 164
click 202 197 # Tick 480 in the arrangement ruler
click 700 99 # BPM- at cursor
click 120 164
click 130 204
click 645 277 # All pitch +1
click 645 333 # All velocity+
click 645 445 # Undo velocity
click 645 473 # Redo velocity
click 720 134 # Hide tools
click 720 134 # Restore
click 650 134 # MIDI control event editor
xdotool key F2;xdotool type --clearmodifiers --delay 10 "CC 7 80";xdotool key Return
sleep .2
click 185 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/daw-tools.arm";xdotool key Return
for i in {1..100};do [[ -s daw-tools.arm ]]&&break;sleep .1;done
if [[ ! -s daw-tools.arm ]];then cat media.log;ls -la;exit 1;fi
"$B/test-tvision-daw" --check-x11-tools "$W/daw-tools.arm"
click 320 99 # MIDI out defaults to SMF1
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/daw-tools.mid";xdotool key Return
for i in {1..100};do [[ -s daw-tools.mid ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-smf1-file "$W/daw-tools.mid"

click 748 164 # Step editor in Piano Roll toolbar
click 130 236 # first Kick cell, first step
click 461 99 # Undo
click 518 99 # Redo
click 185 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/daw-steps.arm";xdotool key Return
for i in {1..100};do [[ -s daw-steps.arm ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-step-x11 "$W/daw-steps.arm"
click 40 164 # arrangement
click 645 548 # linked copy, right palette
click 120 164 # open copy in piano roll
click 748 164 # step editor
click 130 265 # first Snare cell
click 185 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/daw-linked.arm";xdotool key Return
for i in {1..100};do [[ -s daw-linked.arm ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-link-x11 "$W/daw-linked.arm"
click 40 164 # arrangement
click 645 566 # make independent
click 120 164
click 748 164
click 130 265 # remove Snare only in the detached copy
click 185 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/daw-independent.arm";xdotool key Return
for i in {1..100};do [[ -s daw-independent.arm ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-unlink-x11 "$W/daw-independent.arm"
"$B/test-tvision-daw" --fixture-marks "$W/marks.arm"
click 140 99 # open workspace
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/marks.arm";xdotool key Return
sleep .35
click 130 222 # select the MIDI part at tick 0
click 120 164 # open Piano Roll
click 645 529 # Select notes
click 145 247 # off-grid note pitch 79
click 167 221 # off-grid note pitch 81
click 202 164 # Quantize marked
click 273 164 # Swing marked
click 400 164 # Velocity up
click 461 99 # Undo
click 518 99 # Redo
click 185 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/marks-result.arm";xdotool key Return
for i in {1..100};do [[ -s marks-result.arm ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-marks "$W/marks-result.arm"

click 578 74 # Mixer
click 500 99 # Automation cursor
xdotool key F2;xdotool type --clearmodifiers "0";xdotool key Return
click 740 458 # Master automation
xdotool key F2;xdotool type --clearmodifiers "G 0 L";xdotool key Return
click 500 99
xdotool key F2;xdotool type --clearmodifiers "12000";xdotool key Return
click 740 458
xdotool key F2;xdotool type --clearmodifiers "G 100 S";xdotool key Return
xdotool key F7 F8
click 260 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/automation.arm";xdotool key Return
for i in {1..100};do [[ -s automation.arm ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-auto "$W/automation.arm"
click 540 458 # Master DSP
xdotool key F2;xdotool type --clearmodifiers "80 12000 18 4 10 100";xdotool key Return
xdotool key F7 F8
click 260 99
xdotool key F2;xdotool type --clearmodifiers --delay 10 "$W/stock.arm";xdotool key Return
for i in {1..100};do [[ -s stock.arm ]]&&break;sleep .1;done
"$B/test-tvision-daw" --check-stock "$W/stock.arm"




"$B/test-x11" --close 'Arderius Media Workspace'
for i in {1..100};do if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;echo "PASS: native X11 DAW palette and normal close";exit 0;fi;sleep .1;done
cat media.log;exit 1

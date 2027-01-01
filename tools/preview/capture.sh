#!/usr/bin/env bash
# Record actual applications with fictional acceptance fixtures, never user data.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
B="$ROOT/build/linux64"
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
S="$ROOT/studio-preview/media-workspace-next"
P="$ROOT/platform/linux64"
TMP=$(mktemp -d)
pid=""
cleanup(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi;rm -rf "$TMP"; }
trap cleanup EXIT
cd "$TMP"
export LC_ALL=C.UTF-8
cat > inventory.c <<'C'
#include <stdio.h>

typedef struct {
    const char *part;
    int quantity;
    double price;
} Stock;

int main(void)
{
    Stock items[] = {
        {"Bearings", 12, 35.0},
        {"Belts",     8, 42.0},
        {"Filters",  15, 18.0},
        {"Seals",    24,  9.0}
    };
    double total = 0;
    for (int i = 0; i < 4; ++i)
        total += items[i].quantity * items[i].price;
    printf("Workshop stock: %.2f\n", total);
    return 0;
}
C
cat > inventory.lua <<'LUA'
-- Workshop inventory - example
local items = {
    {name = "Bearings", qty = 12, price = 35},
    {name = "Belts", qty = 8, price = 42},
    {name = "Filters", qty = 15, price = 18},
    {name = "Seals", qty = 24, price = 9}
}

local total = 0
for _, part in ipairs(items) do
    local value = part.qty * part.price
    total = total + value
end

print("Stock value: " .. total)
LUA
gcc -std=c11 -O2 -DAR_HOST_TEST -I"$S" "$P/acceptance/office.c" "$S"/app/{document,page,pagefile,render_page,export}.c "$S"/core/{fileio,story,sheet,chart,geometry,raster,flow,render,pdf}.c -lm -o office-fixture
python3 "$P/acceptance/prepare.py" image
./office-fixture
# Nonmusical, original test signal, purely for the media waveform screenshot.
python3 - <<'PY'
import math, struct, wave
with wave.open("source.wav","wb") as w:
    w.setparams((1,2,48000,0,"NONE","not compressed"))
    w.writeframes(b"".join(struct.pack("<h",int(12000*(0.2+0.8*abs(math.sin(i/19000)))*math.sin(2*math.pi*440*i/48000))) for i in range(48000*5)))
PY
window(){
    for n in {1..100};do
        WIN=$(xdotool search --onlyvisible --name "$1" 2>/dev/null|head -1 || true)
        if [[ -n "$WIN" ]];then xdotool windowfocus --sync "$WIN"; sleep .35;return;fi
        sleep .1
    done
    echo "Window not found: $1" >&2;cat ./*.log 2>/dev/null||true;return 1
}
start(){ "$B/$1" >"$1.log" 2>&1 & pid=$!;window "$2"; }
click(){ xdotool mousemove --window "$WIN" "$1" "$2" click 1;sleep .16; }
key(){ xdotool key --clearmodifiers "$@";sleep .15; }
type(){ xdotool type --clearmodifiers --delay 10 "$1";sleep .2; }
choose(){ key F2;type "$1";key Return;sleep .5; }
title(){ for n in {1..50};do if [[ "$(xdotool getwindowname "$WIN")" == *"$1"* ]];then return;fi;sleep .1;done;echo "Expected title $1" >&2;return 1; }
capture(){
    sleep .4
    import -window "$WIN" -strip "$OUT/$1.png"
    identify "$OUT/$1.png"
    echo "Screenshot: $1"
}
closeapp(){ kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;pid="";sleep .15; }
terminal(){
    # Actual xterm window displaying unmodified native Turbo Vision PTY bytes.
    local name="$1" mode="$2";shift 2
    ready="$TMP/$name-ready";advance="$TMP/$name-next"
    xterm -title "$name" -geometry 110x32+20+20 -fa 'DejaVu Sans Mono' -fs 13 -bg black -fg white -tn xterm-256color -e /usr/bin/python3 "$ROOT/tools/preview/drive_terminal.py" "$mode" "$@" "$ready" "$advance" >"$name.log" 2>&1 & pid=$!
    window "^$name$"
    wait_marker "$ready"
}
wait_marker(){
    for n in {1..150};do [[ -f "$1" ]]&&return;sleep .1;done
    echo "Missing verified screen marker: $1" >&2;return 1
}
if [[ "$1" == x11 ]];then
    start arderius-ide "Arderius IDE Linux64 Preview"
    click 16 32;click 28 80;type inventory.c;key Return;sleep .5
    click 205 66;sleep 1.3
    capture ide-x11
    closeapp
    start arderius-office "Arderius Office"
    click 100 330;choose inspection.arp;title inspection.arp
    capture word-x11
    click 100 63;choose inventory.arp;title inventory.arp
    capture spreadsheet-x11
    click 180 63;choose stock-layout.arp;title stock-layout.arp
    capture dtp-x11
    closeapp
    start arderius-media "Arderius Media Workspace"
    click 40 71;click 180 99;choose source.wav
    capture media-x11
    closeapp
elif [[ "$1" == tui ]];then
    terminal Arderius-IDE-TUI ide "$B/arderius-ide-tui" inventory.lua
    capture ide-tui
    closeapp
    terminal Arderius-Sheet-TUI sheet "$B/arderius-office-tui" inventory.arp
    capture spreadsheet-tui
    closeapp
    "$B/test-tvision-daw" --fixture "$TMP/session.arm"
    terminal Arderius-DAW-TUI daw "$B/arderius-daw-tui" session.arm
    capture daw-tui
    touch "$advance";wait_marker "$ready-mixer"
    capture mixer-tui
    closeapp
else
    exit 2
fi

#!/usr/bin/env bash
set -euo pipefail
B=$(realpath "$1")
W=$(mktemp -d)
pid=
cleanup(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi;rm -rf "$W"; }
trap cleanup EXIT
cd "$W"
cat > task.pas <<'PAS'
program Task;
var F: Text;
begin
  Assign(F, 'pascal-receipt.txt');
  Rewrite(F);
  Writeln(F,'IDE_PASCAL_NATIVE');
  Close(F)
end.
PAS
cat > task.c <<'C'
#include <stdio.h>
int main(void){
  FILE *f=fopen("c-receipt.txt","w");if(!f)return 1;
  fputs("IDE_C_NATIVE\n",f);return fclose(f)!=0;
}
C
"$B/arderius-ide" >ide.log 2>&1 & pid=$!
WIN=
for i in {1..100};do WIN=$(xdotool search --onlyvisible --name 'Arderius IDE Linux64 Preview' 2>/dev/null|head -1 || true);[[ -n "$WIN" ]]&&break;sleep .1;done
[[ -n "$WIN" ]]||{ cat ide.log;exit 1; }
xdotool windowfocus --sync "$WIN"
click(){ xdotool mousemove --window "$WIN" "$1" "$2" click 1;sleep .15; }
open_source(){ click 16 32;click 28 80;xdotool type --clearmodifiers --delay 20 "$1";xdotool key Return;sleep .3; }
await_receipt(){ for i in {1..100};do [[ -s "$1" ]]&&{ grep -Fx "$2" "$1";return; };sleep .1;done;cat ide.log;ls -la;return 1; }
open_source task.pas
click 205 66 # Run toolbar; the existing menu dispatcher starts FPC then runs
await_receipt pascal-receipt.txt IDE_PASCAL_NATIVE
sleep .5
open_source task.c
click 205 66
await_receipt c-receipt.txt IDE_C_NATIVE
sleep .5
"$B/test-x11" --close 'Arderius IDE Linux64 Preview'
for i in {1..100};do if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;echo "PASS: real X11 IDE open + Run dispatch produced Pascal and C receipts";exit 0;fi;sleep .1;done
cat ide.log;exit 1

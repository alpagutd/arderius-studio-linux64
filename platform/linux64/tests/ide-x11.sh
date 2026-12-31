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
# Use the source emitted by the actual Wizard menu test, compile/run it
# inside the real IDE, then exercise the generated app against SQLite.
fixture=$(find "$B" -path '*/ide-test.*/wizard_accounting.c' -print -quit)
test -n "$fixture";cp "$fixture" data_app.c
open_source data_app.c
click 205 66
IDEWIN=$WIN;APPWIN=
for i in {1..150};do APPWIN=$(xdotool search --onlyvisible --name '^Accounting$' 2>/dev/null|head -1 || true);[[ -n "$APPWIN" ]]&&break;sleep .1;done
[[ -n "$APPWIN" ]]||{ cat ide.log;exit 1; }
WIN=$APPWIN;xdotool windowfocus --sync "$WIN"
xdotool type --clearmodifiers "Test Customer";xdotool key Tab
xdotool type --clearmodifiers "INV-17";xdotool key Tab
xdotool type --clearmodifiers "1492";xdotool key Tab
xdotool type --clearmodifiers "2026-12-31"
click 48 202
sleep .3
python3 - <<'PYDB'
import sqlite3
with sqlite3.connect("invoices.db") as db:
 assert db.execute("SELECT customer,invoice_no,amount_cents,date FROM invoices").fetchall()==[("Test Customer","INV-17",1492,"2026-12-31")]
PYDB
click 90 256
click 100 157
xdotool key BackSpace BackSpace BackSpace BackSpace
xdotool type --clearmodifiers "3500"
click 130 202;sleep .3
python3 - <<'PYDB'
import sqlite3
with sqlite3.connect("invoices.db") as db: assert db.execute("SELECT amount_cents FROM invoices").fetchone()[0]==3500
PYDB
click 90 256;click 225 202;click 225 202;sleep .3
python3 - <<'PYDB'
import sqlite3
with sqlite3.connect("invoices.db") as db: assert db.execute("SELECT count(*) FROM invoices").fetchone()[0]==0
PYDB
"$B/test-x11" --close Accounting
WIN=$IDEWIN;xdotool windowfocus --sync "$WIN"
sleep .3
echo "PASS: IDE-generated data app built and launched in X11; actual Add, Update, and confirmed Delete persisted to SQLite."
"$B/test-x11" --close 'Arderius IDE Linux64 Preview' 
for i in {1..100};do if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;echo "PASS: real X11 IDE open + Run dispatch produced Pascal and C receipts";exit 0;fi;sleep .1;done
cat ide.log;exit 1

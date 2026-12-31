#!/usr/bin/env bash
set -euo pipefail
B=$(realpath "$1")
W=$(mktemp -d)
pid=
cleanup(){ if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi;rm -rf "$W"; }
trap cleanup EXIT
cd "$W"
python3 - <<'PYDB'
import sqlite3
with sqlite3.connect("records.db") as db:
 db.execute("CREATE TABLE records(dept TEXT,month TEXT,quantity INTEGER)")
 db.executemany("INSERT INTO records VALUES(?,?,?)",[("A","Jan",10),("A","Jan",5),("A","Feb",4),("B","Jan",6)])
PYDB
"$B/arderius-office" >office.log 2>&1 & pid=$!
WIN=
for i in {1..100};do WIN=$(xdotool search --onlyvisible --name 'Arderius Office' 2>/dev/null|head -1||true);[[ -n "$WIN" ]]&&break;sleep .1;done
[[ -n "$WIN" ]]||{ cat office.log;exit 1; }
xdotool windowfocus --sync "$WIN"
click(){ xdotool mousemove --window "$WIN" "$1" "$2" click 1;sleep .15; }
panel(){ click 600 $((145+27*$1)); }
type(){ xdotool type --clearmodifiers --delay 10 "$1"; }
enter(){ xdotool key Return;sleep .2; }
tab(){ xdotool key Tab;sleep .05; }
click 400 200 # Spreadsheet workspace
click 755 65 # Database on upper palette
panel 1;type records.db;enter
panel 5;type "SELECT dept,month,quantity FROM records";enter
panel 6;panel 8
click 75 407 # A10, empty destination
panel 9
type records;tab;type dept;tab;type month;tab;type quantity;enter
panel 10 # import pivot
click 27 36;click 30 194 # File > Export CSV (values)
xdotool key F2;type sql-pivot.csv;enter
for i in {1..100};do [[ -s sql-pivot.csv ]]&&break;sleep .1;done
python3 - <<'PYCSV'
import csv
with open("sql-pivot.csv",newline="") as f: rows=list(csv.reader(f))
assert rows[0][:3]==["dept","month","quantity"],rows
assert rows[9][:3]==["dept","Feb","Jan"],rows
assert rows[10][:3]==["A","4","15"],rows
assert rows[11][:3]==["B","","6"],rows
PYCSV
"$B/test-x11" --close 'Arderius Office'
# Unsaved document guard: explicitly discard the synthetic acceptance fixture.
sleep .2;xdotool key d
for i in {1..100};do if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;echo "PASS: native Spreadsheet Database palette SQL import + two-dimensional pivot and CSV verification";exit 0;fi;sleep .1;done
cat office.log;exit 1

"""Novel, reproducible application data; no third-party media or documents."""
from pathlib import Path
import re
import struct
import sqlite3
import sys

if sys.argv[1] == "image":
    w, h = 160, 100
    # Draw a stock-shelf illustration, not a one-pixel test picture.
    pixels = bytearray()
    for y in range(h):
        for x in range(w):
            edge = x % 40 < 3 or y % 25 < 3
            pixels.extend((30, 40, 45) if edge else ((60+y)%256, 95+x//3, 145+x//2))
    assert w*3 % 4 == 0
    Path("workshop.bmp").write_bytes(
        struct.pack("<2sIHHI", b"BM", 54+len(pixels), 0, 0, 54)
        +struct.pack("<IiiHHIIiiII",40,w,h,1,24,0,len(pixels),2835,2835,0,0)
        +pixels)
elif sys.argv[1] == "program":
    # User event bodies in the generator's exported C source. The generator,
    # form geometry, event dispatcher and painting code remain untouched.
    source = Path("stock.c").read_text()
    bodies = {
        "OpenStock": r'''if(!art_sql_open("ledger.db",1,&ledger)) exit(2);
    if(!art_sql_exec(ledger,"CREATE TABLE stock(part TEXT PRIMARY KEY,qty INTEGER NOT NULL,price INTEGER NOT NULL);"
        "INSERT INTO stock VALUES('Bearings',12,35),('Belts',8,42),('Filters',15,18),('Seals',24,9),('Bolts',50,2),('Grease',6,25);")) exit(3);''',
        "CalculateStock": r'''ArtStmt *stmt=NULL;
    if(!art_sql_prepare(ledger,"SELECT SUM(qty*price) FROM stock",&stmt)||art_sql_step(stmt)!=ARTSQL_ROW) exit(4);
    int total=art_sql_col_int(stmt,0);art_sql_finish(stmt);
    FILE *out=fopen("receipt.txt","w");if(!out)exit(5);
    fprintf(out,"%d\n",total);if(fclose(out))exit(6);
    char message[80];snprintf(message,sizeof message,"Total stock value: %d",total);
    _ksys1(SF_REDRAW,SSF_BEGIN_DRAW);
    bar(22,160,340,35,FORM_BG);text(28,168,330,message);
    _ksys1(SF_REDRAW,SSF_END_DRAW);''',
        "CloseStock": 'art_sql_close(ledger);ledger=NULL;',
    }
    for name, body in bodies.items():
        pattern = r"(static void rad_user_"+name+r"\([^)]*\)\s*\{[^}]*?)/\* User event code \*/"
        source, n = re.subn(pattern, lambda m:m.group(1)+body,source)
        assert n==1, name
    Path("stock.c").write_text('#include <stdio.h>\n#include <stdlib.h>\n#include "sql/engine.h"\nstatic ArtDb *ledger;\n'+source)
    # The Lua generator exports a form model/dispatcher, not a GUI window.
    lua = Path("stock-form.lua").read_text()
    lua, n = re.subn(r"(local function rad_user_CalculateStock\([^)]*\)\s*)-- User event code",
        lambda m:m.group(1)+'''local total=0
    for _,item in ipairs({{12,35},{8,42},{15,18},{24,9},{50,2},{6,25}}) do total=total+item[1]*item[2] end
    local out=assert(io.open("lua-receipt.txt","w"));out:write(total,"\\n");out:close()''',lua)
    assert n==1
    Path("stock-form.lua").write_text(lua)
    Path("run-form.lua").write_text('''local form=dofile("stock-form.lua")
assert(form.dispatch(0,"OnCreate"))
assert(form.dispatch(102,"OnClick"))
assert(form.dispatch(0,"OnClose"))
''')
    with sqlite3.connect("stock.db") as db:
        assert db.execute("PRAGMA integrity_check").fetchone()[0]=="ok"
elif sys.argv[1] == "arv":
    # Pack actual frames from the original application screencast.
    # Current editor accepts its 160x90 BGR24 10fps working format only.
    source=Path("workflow.bgr").read_bytes()
    assert len(source)>=5*10*160*90*3 and len(source)%(160*90*3)==0
    assert source[:160*90*3] != source[-160*90*3:], "recording must contain a screen change"
    Path("workflow.arv").write_bytes(b"ARDV01\0\0"+struct.pack("<II",160,90)+source)
else:
    raise SystemExit("Unknown preparation step")

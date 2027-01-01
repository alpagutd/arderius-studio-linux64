#!/usr/bin/env python3
"""Drive real spreadsheet editing and SQL import through a display-free PTY."""
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
from terminal_test import Terminal

binary = Path(sys.argv[1]).resolve()
fixture = binary.with_name("test-tvision-sheet")
word = binary.with_name("test-tvision-word")
with tempfile.TemporaryDirectory(prefix="ard-sheet-pty-") as tmp:
    doc = Path(tmp) / "sheet.arp"
    other = Path(tmp) / "word.arp"
    subprocess.run([str(fixture), "--fixture", str(doc)], check=True)
    subprocess.run([str(word), "--fixture", str(other)], check=True)
    with sqlite3.connect(Path(tmp) / "data.db") as db:
        db.execute("CREATE TABLE records(name TEXT,quantity INT)")
        db.execute("INSERT INTO records VALUES('Alpha',7)")
    with Terminal(binary, doc, tmp) as t:
        t.wait_for(b"Spreadsheet")
        # Tvision treats a burst of keyboard bytes as paste, including CR.
        # Send typing and control keys as separate real keyboard events.
        for cell in (b"20", b"22", b"=SUM(A1:A2)"):
            t.send(cell)
            t.pump(.2)
            t.send(b"\r")
            t.pump(.2)
        t.send(b"\x1b[A")  # A3
        t.pump(.15)
        t.send(b"\x03")    # Copy formula
        t.pump(.15)
        t.send(b"\x1b[C")  # B3
        t.pump(.15)
        t.send(b"\x16")    # Paste translated formula
        t.pump(.2)
        t.wait_for(b"Go to cell",t.send(b"\x07"))
        t.send(b"C1") # prefilled value is selected by the dialog
        t.pump(.2)
        t.send(b"\r")
        t.pump(.3)
        t.wait_for(b"Open SQLite database",t.send(b"\x1b[15~")) # F5
        t.send(b"\r")
        t.pump(.3)
        t.wait_for(b"Execute SQL",t.send(b"\x1b[17~")) # F6
        t.send(b"SELECT name,quantity FROM records;")
        t.pump(.2)
        t.send(b"\r")
        t.pump(.4)
        t.send(b"\x1b[18~") # F7 import
        t.pump(.3)
        original=doc.read_bytes()
        t.send(b"\x1bOQ") # F2
        t.wait_until(lambda: doc.exists() and doc.read_bytes()!=original,"changed spreadsheet ARP")
        assert doc.with_suffix(".arp.bak.1").read_bytes()==original
        subprocess.run([str(fixture),"--check",str(doc)],check=True)
        t.wait_for(b"Export PDF",t.send(b"\x1b[20;5~"))
        t.send(b"\r")
        pdf=Path(tmp)/"sheet.pdf"
        t.wait_until(lambda:pdf.exists() and pdf.read_bytes().rstrip().endswith(b"%%EOF"),"complete spreadsheet PDF")
        assert pdf.read_bytes().startswith(b"%PDF-")
        t.wait_for(b"Open document",t.send(b"\x1bOR")) # F3 switch workspace
        t.send(b"word.arp")
        t.pump(.2)
        t.wait_for(b"Font:",t.send(b"\r"))
        # A real edit/save proves that the active workspace is Word,
        # not merely a changed label in the terminal's ANSI redraw stream.
        old_word=other.read_bytes()
        t.send(b"Hello ")
        t.pump(.2)
        t.send(b"\x01")
        t.pump(.2)
        t.send(b"\x02")
        t.pump(.2)
        t.send(b"\x1bOQ")
        t.wait_until(lambda:other.exists() and other.read_bytes()!=old_word,"updated Word ARP after workspace switch")
        subprocess.run([str(word),"--check",str(other)],check=True)
        t.exit()
print("PASS: real terminal Spreadsheet keyboard formulas, relative copy/paste, SQLite import, ARP/PDF save and automatic Word workspace switch")

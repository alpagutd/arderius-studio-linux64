#!/usr/bin/env python3
"""Real keyboard edits and printable rich document, without DISPLAY."""
from pathlib import Path
from terminal_test import Terminal
import subprocess
import shutil
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
fixture = binary.with_name("test-tvision-word")
with tempfile.TemporaryDirectory(prefix="ard-word-pty-") as tmp:
    doc = Path(tmp) / "word.arp"
    subprocess.run([str(fixture), "--fixture", str(doc)], check=True)
    with Terminal(binary, doc, tmp) as t:
        t.wait_for(b"Word Processor")
        t.send(b"Hello ")
        t.pump(.2)
        t.send(b"\x01")  # Ctrl+A: Select All
        t.pump(.2)
        # Tvision emits only changed cells, so intervening ANSI cursor
        # moves may split a status phrase. The actual ARP is checked below.
        t.wait_for(b"applied", t.send(b"\x02"))  # Ctrl+B
        # Pick a real font name from the same Fontconfig/Pango catalogue used
        # by X11; no typed font substitution or mocked PDF.
        font_index = int(subprocess.check_output([str(fixture), "--font-index", "DejaVu Serif"], text=True))
        t.wait_for(b"Font family", t.send(b"\x1b[17~"))  # F6
        t.send(b"\x1b[H")  # Home: first font
        t.pump(.2)
        for _ in range(font_index):
            t.send(b"\x1b[B")
            t.pump(.08)
        t.send(b"\r")
        t.pump(.3)
        t.wait_for(b"Point size", t.send(b"\x1b[18~"))  # F7
        t.send(b"22")
        t.pump(.2)
        t.send(b"\r")
        t.pump(.3)
        t.wait_for(b"Paper size", t.send(b"\x1b[19~"))  # F8
        t.send(b"\x1b[H")  # A4, then A3, then A5
        t.pump(.1)
        t.send(b"\x1b[B")
        t.pump(.1)
        t.send(b"\x1b[B")
        t.pump(.1)
        t.send(b"\r")
        t.pump(.3)
        original = doc.read_bytes()
        t.send(b"\x1bOQ")  # F2
        t.wait_until(lambda: doc.exists() and doc.read_bytes() != original, "updated ARP")
        assert doc.with_suffix(".arp.bak.1").read_bytes() == original
        subprocess.run([str(fixture), "--check", str(doc)], check=True)
        subprocess.run([str(fixture), "--check-format", str(doc)], check=True)
        # A pseudo-terminal must not attempt to change the host graphics mode.
        mark = t.send(b"\x1b[20~")  # F9: preview
        t.wait_for(b"physical", mark)
        t.wait_for(b"TTY", mark)
        t.wait_for(b"exports", mark)
        t.send(b"\r")
        t.pump(.3)
        t.wait_for(b"Export PDF", t.send(b"\x1b[20;5~")) # Ctrl+F9
        t.send(b"\r")
        pdf = Path(tmp)/"document.pdf"
        t.wait_until(lambda: pdf.exists() and pdf.read_bytes().rstrip().endswith(b"%%EOF"), "complete PDF")
        assert pdf.read_bytes().startswith(b"%PDF-")
        pdfinfo = shutil.which("pdfinfo")
        if pdfinfo:
            import re
            size = re.search(r"Page size:\s+([\d.]+) x ([\d.]+) pts", subprocess.check_output([pdfinfo,str(pdf)],text=True))
            assert size and abs(float(size[1])-148*72/25.4)<.05 and abs(float(size[2])-210*72/25.4)<.05
        pdftotext = shutil.which("pdftotext")
        if pdftotext:
            assert "Hello" in subprocess.check_output([pdftotext, str(pdf), "-"], text=True)
        pdffonts = shutil.which("pdffonts")
        if pdffonts:
            assert "DejaVuSerif" in subprocess.check_output([pdffonts, str(pdf)], text=True)
        # Poppler renders the same vector PDF used by the real KMS preview.
        preview = binary.with_name("arderius-preview")
        image = Path(tmp)/"preview.ppm"
        subprocess.run([str(preview), "--raster", str(pdf), "1", "640", str(image)], check=True)
        assert image.read_bytes().startswith(b"P6\n") and image.stat().st_size > 1000
        t.exit()
print("PASS: real Tvision Word Processor, native keyboard edit, rich formatting, ARP save and printable PDF")

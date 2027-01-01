"""Real terminal track reordering, save and independent project verification."""
from pathlib import Path
import subprocess
import sys
import tempfile
from terminal_test import Terminal

binary = Path(sys.argv[1]).resolve()
fixture = binary.with_name("test-tvision-daw")
with tempfile.TemporaryDirectory(prefix="ard-daw-pty-") as tmp:
    doc = Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original = doc.read_bytes()
    with Terminal(binary,doc,tmp) as t:
        t.wait_for(b"Arrangement")
        t.send(b"\x1b[1;5B") # Ctrl+Down, audio track moves below MIDI track.
        t.pump(.3)
        t.send(b"\x1a") # Undo.
        t.pump(.2)
        t.send(b"\x19") # Redo.
        t.pump(.2)
        t.send(b"\x1bOQ") # F2 saves.
        t.wait_until(lambda:doc.read_bytes()!=original,"saved track order")
        subprocess.run([str(fixture),"--check",str(doc)],check=True)
        t.exit()
print("PASS: real terminal mixed track reorder, undo/redo, saved routing and clips")

with tempfile.TemporaryDirectory(prefix="ard-piano-pty-") as tmp:
    doc = Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original = doc.read_bytes()
    with Terminal(binary,doc,tmp) as t:
        t.wait_for(b"Arrangement")
        for _ in range(3):
            t.send(b"\x1b[B") # Audio 01 -> MIDI 01 -> Audio 02 -> MIDI 02
            t.pump(.15)
        t.send(b"\x1b[2~") # Insert part at timeline cursor.
        t.pump(.25)
        mark=t.send(b"\x1bOS") # F4.
        t.wait_for(b"Piano Roll | MIDI",mark)
        for key in (b" ",b"\x1b[C",b"\x1b[A",b" ",b"\x1b[1;5A",b"+",b"\x1a",b"\x19"):
            t.send(key)
            t.pump(.15)
        t.send(b"\x1b")
        t.pump(.8)
        t.send(b"\x1b[1;5C") # Move new part by one cell.
        t.pump(.2)
        t.send(b"\x1bOQ") # F2.
        t.wait_until(lambda:doc.read_bytes()!=original,"saved Piano Roll")
        subprocess.run([str(fixture),"--check-piano",str(doc)],check=True)
        t.exit()
print("PASS: real terminal part creation, Piano Roll insert/transpose/velocity/undo/redo, Esc and part move")

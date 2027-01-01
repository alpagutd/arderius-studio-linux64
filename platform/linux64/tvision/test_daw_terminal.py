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

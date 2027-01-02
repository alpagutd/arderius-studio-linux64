#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile
import sys
from terminal_test import Terminal

binary = Path(sys.argv[1]).resolve()
fixture = binary.with_name("test-tvision-dtp")
with tempfile.TemporaryDirectory(prefix="ard-dtp-pty-") as tmp:
    doc = Path(tmp)/"layout.arp"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    with Terminal(binary,doc,tmp) as t:
        t.wait_for(b"DTP")
        t.send(b"\x1bw") # Alt+W opens the Window menu.
        t.pump(.3)
        t.send(b"t");t.wait_screen("Object palette hidden")
        t.send(b"\x1bw");t.pump(.3)
        t.send(b"t");t.wait_screen("Object palette enabled")
        t.send(b"\x14") # Ctrl+T adds text frame
        t.pump(.3)
        t.send(b"\x1b[C") # move selected frame by 8 units
        t.pump(.2)
        # One frame: alignment uses page anchors. Undo restores x=18.
        t.send(b"\x1bw");t.pump(.3)
        t.send(b"a");t.wait_screen("Arrange / select objects")
        t.send(b"a");t.wait_screen("Selected: 1")
        t.send(b"1");t.wait_screen("Objects arranged")
        t.send(b"1");t.wait_screen("Objects already arranged")
        t.send(b"\x1b");t.pump(.3)
        t.send(b"\x1a");t.pump(.3) # Ctrl+Z
        mark=t.send(b"\x1bOS") # F4 edit story
        t.wait_for(b"Editing",mark)
        t.send(b"Hello DTP")
        t.pump(.2)
        t.send(b"\x01")
        t.pump(.2)
        t.send(b"\x02")
        t.pump(.2)
        t.send(b"\x1bOS") # F4 return to layout
        t.pump(.3)
        t.send(b"\x1b[15~") # F5 add page
        t.pump(.3)
        original=doc.read_bytes()
        t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved DTP ARP")
        subprocess.run([str(fixture),"--check",str(doc)],check=True)
        mark=t.send(b"\x1b[20~")
        t.wait_for(b"physical",mark)
        t.wait_for(b"TTY",mark)
        t.wait_for(b"exports",mark)
        t.send(b"\r")
        t.pump(.3)
        t.send(b"\x1b[20;5~") # Actual file checks below prove the export dialog worked.
        t.pump(.4)
        t.send(b"\r")
        pdf=Path(tmp)/"layout.pdf"
        t.wait_until(lambda:pdf.exists() and pdf.read_bytes().rstrip().endswith(b"%%EOF"),"DTP PDF")
        info=subprocess.check_output(["pdfinfo",str(pdf)],text=True)
        assert any(line.split() == ["Pages:","2"] for line in info.splitlines())
        assert "Hello DTP" in subprocess.check_output(["pdftotext",str(pdf),"-"],text=True)
        t.exit()
print("PASS: real Tvision DTP frame creation, move, story formatting, page add, ARP save, preview guard and PDF export")

with tempfile.TemporaryDirectory(prefix="ard-vector-pty-") as tmp:
    doc=Path(tmp)/"drawing.arp"
    subprocess.run([str(fixture),"--vector-fixture",str(doc)],check=True)
    with Terminal(binary,doc,tmp) as t:
        t.wait_screen("Vector Drawing")
        t.send(b"\x1bw");t.pump(.3)
        t.send(b"a");t.wait_screen("Arrange / select objects")
        t.send(b"a");t.wait_screen("Selected: 2")
        t.send(b"4");t.wait_screen("Objects arranged")
        t.send(b"\x1b");t.pump(.2)
        original=doc.read_bytes();t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved vector ARP")
        subprocess.run([str(fixture),"--check-vector",str(doc)],check=True)
        # Shared Path menu: Pen preview is committed once; Node Tool nudges the
        # initial anchor in the shared geometry, then the native ARP is checked.
        t.send(b"\x1bt");t.pump(.3)
        t.send(b"p");t.wait_screen("open/close/fill")
        t.send(b"\r");t.wait_screen("Layout updated")
        t.send(b"\x1bt");t.pump(.3)
        t.send(b"n");t.wait_screen("Node Tool | Tab cycles")
        t.send(b"\x1b[C");t.wait_screen("Node updated")
        t.send(b"\x1b");t.wait_screen("Object palette")
        original=doc.read_bytes();t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved edited path ARP")
        subprocess.run([str(fixture),"--check-vector-edit",str(doc)],check=True)
        t.exit()
print("PASS: real Tvision fourth vector workspace, multi-object arrangement, Pen and Node Tool, native document roundtrip")

with tempfile.TemporaryDirectory(prefix="ard-groups-pty-") as tmp:
    doc=Path(tmp)/"groups.arp"
    subprocess.run([str(fixture),"--vector-fixture",str(doc)],check=True)
    with Terminal(binary,doc,tmp) as t:
        t.wait_screen("Vector Drawing")
        t.send(b"\x1bw");t.pump(.3)
        t.send(b"a");t.wait_screen("Arrange / select objects")
        t.send(b"a");t.wait_screen("Selected: 2")
        t.send(b"g");t.wait_screen("Group created")
        t.send(b"\x1b[C");t.wait_screen("Selection transformed")
        t.send(b"\r");t.wait_screen("Inside group")
        t.send(b"\x1b");t.wait_screen("Parent scope")
        original=doc.read_bytes();t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved group ARP")
        subprocess.run([str(fixture),"--check-group",str(doc)],check=True)
        t.exit()
print("PASS: Tvision group creation, movement, scope entry/exit and persistent group ARP")

with tempfile.TemporaryDirectory(prefix="ard-precision-pty-") as tmp:
    doc=Path(tmp)/"precision.arp"
    subprocess.run([str(fixture),"--vector-fixture",str(doc)],check=True)
    with Terminal(binary,doc,tmp) as t:
        t.wait_screen("Vector Drawing")
        t.send(b"\x1br");t.pump(.3)
        t.send(b"m");t.wait_screen("Smart Snapping ON")
        t.send(b"\x1br");t.pump(.3)
        t.send(b"a");t.wait_screen("Arrange / select objects")
        t.send(b"a");t.wait_screen("Selected: 2")
        t.send(b"\x1br");t.pump(.3)
        t.send(b"u");t.wait_screen("Boolean result")
        t.send(b"\x1a");t.pump(.3)
        t.send(b"\x19");t.pump(.3)
        original=doc.read_bytes();t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved precision ARP")
        subprocess.run([str(fixture),"--check-precision",str(doc)],check=True)
        t.exit()
print("PASS: Tvision Precision menu, Smart Snapping, Union, Undo/Redo and persistent ARP")

with tempfile.TemporaryDirectory(prefix="ard-nodes-pty-") as tmp:
    doc=Path(tmp)/"nodes.arp"
    subprocess.run([str(fixture),"--nodes-fixture",str(doc)],check=True)
    with Terminal(binary,doc,tmp) as t:
        t.wait_screen("Vector Drawing")
        # Tab initially selects the only path; use Path menu to enter nodes.
        t.send(b"\t");t.pump(.2)
        t.send(b"\x1bt");t.pump(.3)
        t.send(b"n");t.wait_screen("Node Tool | Tab cycles")
        t.send(b"i");t.wait_screen("Segment split")
        t.send(b"\x1bt");t.pump(.3)
        t.send(b"y");t.wait_screen("Symmetric nodes")
        t.send(b"\x1b[3~");t.wait_screen("Node deleted")
        t.send(b"\x1a");t.pump(.3)
        original=doc.read_bytes();t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved node ARP")
        subprocess.run([str(fixture),"--check-nodes",str(doc)],check=True)
        t.exit()
print("PASS: Tvision Path menu, split, constrained node, Delete-node routing, undo and ARDPG14")

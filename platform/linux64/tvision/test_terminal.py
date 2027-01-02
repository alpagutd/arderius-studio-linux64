#!/usr/bin/env python3
"""Drive real Turbo Vision native source and project interactions via PTY."""
import sqlite3
import subprocess
import sys
import tempfile
from pathlib import Path
from terminal_test import Terminal
binary = Path(sys.argv[1]).resolve()
fixture_runner = binary.with_name("test-tvision-session")


with tempfile.TemporaryDirectory(prefix="ard-tvision-pty-") as tmp:
    source = Path(tmp) / "main.lua"
    source.write_text("local a=20\nlocal b=22\nprint(a+b)\n")
    with Terminal(binary, source, tmp) as t:
        t.wait_for(b"Arderius IDE")
        t.send(b"\x1bw") # Alt+W opens the Window menu.
        t.pump(.3)
        t.send(b"t");t.wait_screen("Workspace panel hidden")
        t.send(b"\x1bw");t.pump(.3)
        t.send(b"t");t.wait_screen("Workspace panel visible")
        t.send(b"\x1b[15~")
        t.pump(.3)
        t.wait_for(b"Paused", t.send(b"\x1b[20~"))
        t.wait_for(b"Idle", t.send(b"\x1b[20~"))
        t.send(b"--")
        t.pump(.3)
        t.wait_for(b"Source saved", t.send(b"\x1bOQ"))
        assert source.read_text().startswith("--local a=20")
        t.wait_for(b"Open source", t.send(b"\x1bOR"))
        t.send(b"\x1b")
        t.pump(.5)
        t.exit()
print("PASS: real Tvision, DISPLAY unset, Lua breakpoint/continue, text edit, save, open dialog and normal terminal exit")

with tempfile.TemporaryDirectory(prefix="ard-tvision-project-") as tmp:
    project = Path(tmp) / "project.db"
    (Path(tmp) / "main.lua").write_text("local a=20\nlocal b=22\nprint(a+b)\n")
    (Path(tmp) / "helper.c").write_text("int helper(void){return 42;}\n")
    subprocess.run([str(fixture_runner), "--fixture", tmp], check=True)
    with Terminal(binary, project, tmp) as t:
        t.wait_for(b"Project Explorer")
        # Project pane starts focused and has main selected. Down, Enter opens C.
        t.send(b"\x1b[B")
        t.pump(.2)
        t.wait_for(b"int helper", t.send(b"\r"))
        # Run/debug main Lua rather than the currently open helper C.
        t.wait_for(b"Paused", t.send(b"\x1b[20~"))
        t.wait_for(b"Idle", t.send(b"\x1b[20~"))
        # Cursor was moved to the main breakpoint. F5 removes it and dirties project.
        t.send(b"\x1b[15~")
        t.pump(.3)
        t.wait_for(b"SQLite project saved", t.send(b"\x1b[1;5S"))
        with sqlite3.connect(project) as db:
            assert db.execute("SELECT count(*) FROM ide_breakpoint").fetchone()[0] == 0
            assert db.execute("SELECT count(*) FROM ide_watch").fetchone()[0] == 1
            assert db.execute("SELECT count(*) FROM component").fetchone()[0] == 1
        t.exit()
print("PASS: real Tvision Project Explorer, main dispatch from C editor to Lua, cross-file stop navigation, project save with retained form and watch")

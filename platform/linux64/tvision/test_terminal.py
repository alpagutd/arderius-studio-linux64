#!/usr/bin/env python3
"""Drive real Turbo Vision native source and project interactions via PTY."""
import errno
import fcntl
import os
import pty
import select
import signal
import sqlite3
import struct
import subprocess
import sys
import tempfile
import termios
import time
from pathlib import Path

binary = Path(sys.argv[1]).resolve()
fixture_runner = binary.with_name("test-tvision-session")


class Terminal:
    def __init__(self, source, tmp):
        self.master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 32, 110, 0, 0))
        env = dict(os.environ, TERM="xterm-256color", LANG="C.UTF-8")
        env.pop("DISPLAY", None)
        env.pop("WAYLAND_DISPLAY", None)

        def child_setup():
            os.setsid()
            fcntl.ioctl(0, termios.TIOCSCTTY, 0)

        self.proc = subprocess.Popen([str(binary), str(source)], stdin=slave, stdout=slave,
                                     stderr=slave, cwd=tmp, env=env, preexec_fn=child_setup)
        os.close(slave)
        self.captured = bytearray()

    def pump(self, seconds=0.1):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            if select.select([self.master], [], [], max(0, until-time.monotonic()))[0]:
                try:
                    data = os.read(self.master, 65536)
                except OSError as exc:
                    if exc.errno == errno.EIO:
                        return
                    raise
                if not data:
                    return
                self.captured.extend(data)

    def wait_for(self, pattern, since=0, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.pump()
            if pattern in self.captured[since:]:
                return
            assert self.proc.poll() is None, f"TUI died: {self.proc.returncode}"
        raise AssertionError(f"Missing terminal output: {pattern!r}")

    def send(self, data):
        start = len(self.captured)
        os.write(self.master, data)
        return start

    def exit(self):
        self.send(b"\x1bx")
        deadline = time.monotonic() + 8
        while self.proc.poll() is None and time.monotonic() < deadline:
            self.pump(.1)
        assert self.proc.poll() == 0, "Terminal application did not exit normally"

    def __enter__(self):
        return self

    def __exit__(self, typ, value, tb):
        if typ:
            print("Terminal capture tail:", repr(bytes(self.captured[-3500:])), file=sys.stderr)
        if self.proc.poll() is None:
            os.killpg(self.proc.pid, signal.SIGTERM)
            try:
                self.proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                os.killpg(self.proc.pid, signal.SIGKILL)
                self.proc.wait()
        os.close(self.master)


with tempfile.TemporaryDirectory(prefix="ard-tvision-pty-") as tmp:
    source = Path(tmp) / "main.lua"
    source.write_text("local a=20\nlocal b=22\nprint(a+b)\n")
    with Terminal(source, tmp) as t:
        t.wait_for(b"Arderius IDE")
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
    with Terminal(project, tmp) as t:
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

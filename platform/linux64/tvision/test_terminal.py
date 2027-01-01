#!/usr/bin/env python3
"""Drive the actual Turbo Vision binary on a pseudo-terminal without X11."""
import errno
import fcntl
import os
import pty
import select
import signal
import struct
import subprocess
import sys
import tempfile
import termios
import time
from pathlib import Path

binary = str(Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix="ard-tvision-pty-") as tmp:
    source = Path(tmp) / "main.lua"
    source.write_text("local a=20\nlocal b=22\nprint(a+b)\n")
    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 32, 110, 0, 0))
    env = dict(os.environ, TERM="xterm-256color", LANG="C.UTF-8")
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    def child_setup():
        os.setsid()
        fcntl.ioctl(0, termios.TIOCSCTTY, 0)
    proc = subprocess.Popen([binary, str(source)], stdin=slave, stdout=slave,
                            stderr=slave, cwd=tmp, env=env, preexec_fn=child_setup)
    os.close(slave)
    captured = bytearray()
    def pump(seconds=0.1):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            if select.select([master], [], [], max(0, until-time.monotonic()))[0]:
                try:
                    data = os.read(master, 65536)
                except OSError as exc:
                    if exc.errno == errno.EIO:
                        return
                    raise
                if not data:
                    return
                captured.extend(data)
    def wait_for(pattern, since=0, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            pump()
            if pattern in captured[since:]:
                return
            assert proc.poll() is None, f"TUI died: {proc.returncode}"
        raise AssertionError(f"Missing terminal output: {pattern!r}")
    def send(data):
        start = len(captured)
        os.write(master, data)
        return start
    try:
        wait_for(b"Arderius IDE")
        # Real xterm F5 and F9 key sequences. Lua line 1 is executable.
        send(b"\x1b[15~")
        pump(.3)
        since = send(b"\x1b[20~")
        wait_for(b"Paused", since)
        since = send(b"\x1b[20~")
        wait_for(b"Idle", since)
        # Real terminal text edit and save (F2 = SS3 Q).
        send(b"--")
        pump(.3)
        since = send(b"\x1bOQ")
        wait_for(b"Source saved", since)
        assert source.read_text().startswith("--local a=20")
        # Native menu navigation: F3 opens the file dialog; Esc cancels it.
        since = send(b"\x1bOR")
        wait_for(b"Open source", since)
        send(b"\x1b")
        pump(.5)
        send(b"\x1bx")
        deadline = time.monotonic() + 8
        while proc.poll() is None and time.monotonic() < deadline:
            pump(.1)
        assert proc.poll() == 0, "Terminal application did not exit normally"
    except Exception:
        print("Terminal capture tail:", repr(bytes(captured[-3000:])), file=sys.stderr)
        raise
    finally:
        if proc.poll() is None:
            os.killpg(proc.pid, signal.SIGTERM)
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()
        os.close(master)
print("PASS: real Tvision, DISPLAY unset, Lua breakpoint/continue, text edit, save, open dialog and normal terminal exit")

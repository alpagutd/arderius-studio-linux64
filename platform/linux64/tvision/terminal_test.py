"""Shared native PTY driver for all terminal frontend acceptance tests."""
import errno
import fcntl
import os
import pty
import select
import signal
import struct
import subprocess
import sys
import termios
import time

class Terminal:
    def __init__(self, binary, source, tmp, rows=32, cols=110):
        self.rows,self.cols=rows,cols
        self.master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
        env = dict(os.environ, TERM="xterm-256color", LANG="C.UTF-8")
        env.pop("DISPLAY", None)
        env.pop("WAYLAND_DISPLAY", None)

        def child_setup():
            os.setsid()
            fcntl.ioctl(0, termios.TIOCSCTTY, 0)

        arguments=[str(x) for x in source] if isinstance(source,(list,tuple)) else [str(source)]
        self.proc = subprocess.Popen([str(binary), *arguments], stdin=slave, stdout=slave,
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

    def wait_until(self, predicate, description, timeout=15):
        """Wait for an observable side effect, not a fragmented ANSI status."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.pump()
            if predicate():
                return
            assert self.proc.poll() is None, f"TUI died: {self.proc.returncode}"
        raise AssertionError(f"Missing result: {description}")

    def wait_screen(self, pattern, timeout=15):
        # ANSI differential redraws may split even a single word with cursor
        # moves; assert against the reconstructed screen, not the byte stream.
        import pyte
        def visible():
            screen=pyte.Screen(self.cols,self.rows)
            pyte.Stream(screen).feed(self.captured.decode("utf-8","replace"))
            return pattern in "\n".join(screen.display)
        self.wait_until(visible,"screen text: "+pattern,timeout)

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


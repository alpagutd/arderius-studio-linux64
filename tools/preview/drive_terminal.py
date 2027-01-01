#!/usr/bin/env python3
"""Relay native PTY output unmodified to xterm, and use tested key sequences."""
import codecs
import os
from pathlib import Path
import sys
import time
import pyte

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "platform/linux64/tvision"))
from terminal_test import Terminal

mode, binary, source, ready, advance = sys.argv[1:]
rows, cols = 32, 110
screen = pyte.Screen(cols, rows)
stream = pyte.Stream(screen)
decoder = codecs.getincrementaldecoder("utf-8")("replace")
with Terminal(binary, source, os.getcwd(), rows=rows, cols=cols) as t:
    pos = 0
    def pump(seconds=.1):
        global pos
        t.pump(seconds)
        fresh = bytes(t.captured[pos:])
        pos += len(fresh)
        if fresh:
            stream.feed(decoder.decode(fresh))
            os.write(1, fresh)
    def state():
        return "\n".join(screen.display)
    def await_text(*texts):
        end = time.monotonic() + 12
        while time.monotonic() < end:
            pump(.12)
            if all(x in state() for x in texts):
                return
        raise RuntimeError("Missing observed screen state: " + repr(texts) + "\n" + state())
    if mode == "ide":
        await_text("Arderius IDE", "Stock value")
        for _ in range(10):
            t.send(b"\x1b[B")
            pump(.09)
        t.send(b"\x1b[15~") # toggle breakpoint
        pump(.2)
        t.send(b"\x1b[20~") # actual F9
        await_text("Paused", "Locals")
        pump(.4)
        Path(ready).touch()
    elif mode == "sheet":
        await_text("Spreadsheet", "1492", "Payable")
        Path(ready).touch()
    elif mode == "daw":
        await_text("Arrangement", "Audio 01", "MIDI 01")
        Path(ready).touch()
        end = time.monotonic() + 30
        while time.monotonic() < end and not Path(advance).exists():
            pump(.1)
        if not Path(advance).exists():
            raise RuntimeError("No mixer capture trigger")
        t.send(b"\x1b[18~") # actual F7
        await_text("AUX RETURN", "MASTER", "MUTE")
        pump(.3)
        Path(ready + "-mixer").touch()
    while t.proc.poll() is None:
        pump(.2)

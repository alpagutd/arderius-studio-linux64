"""Real terminal track reordering, save and independent project verification."""
from pathlib import Path
import subprocess
import sys
import tempfile
import wave
from terminal_test import Terminal

binary = Path(sys.argv[1]).resolve()
fixture = binary.with_name("test-tvision-daw")
with tempfile.TemporaryDirectory(prefix="ard-daw-pty-") as tmp:
    doc = Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original = doc.read_bytes()
    with Terminal(binary,doc,tmp) as t:
        t.wait_for(b"Arrangement")
        t.send(b"\x1bw") # Alt+W opens the Window menu.
        t.pump(.3)
        t.send(b"t");t.wait_screen("Compact track pane")
        t.send(b"\x1bw");t.pump(.3)
        t.send(b"t");t.wait_screen("Track pane visible")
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
        t.send(b"\x1bOS") # F4. ANSI output can split the title; verify the saved model instead.
        t.pump(.6)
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

# Shared context palette is actually rendered on a wide terminal. Exercise
# its note command through the same dispatcher used by mouse buttons.
with tempfile.TemporaryDirectory(prefix="ard-daw-tools-pty-") as tmp:
    doc = Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("PART TOOLS")
        t.send(b"\x1b[B");t.pump(.2)
        t.send(b"\t");t.pump(.2)
        t.send(b"\x1bOS");t.wait_screen("NOTE TOOLS")
        t.wait_screen("All pitch +1")
        t.send(b"\x1bn");t.pump(.3);t.send(b"p")
        t.wait_screen("All notes updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"batch pitch saved")
        subprocess.run([str(fixture),"--check-tools",str(doc)],check=True)
        t.exit()
print("PASS: real terminal DAW tool palettes, atomic pitch edit, undo/redo and save")

with tempfile.TemporaryDirectory(prefix="ard-step-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("PART TOOLS")
        t.send(b"\x1b[B");t.pump(.2);t.send(b"\t");t.pump(.2)
        t.send(b"\x1bOS");t.wait_screen("NOTE TOOLS")
        t.send(b"\x1bn");t.pump(.3);t.send(b"s");t.wait_screen("STEP TOOLS")
        t.send(b" ");t.wait_screen("Step toggled")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"saved step grid")
        subprocess.run([str(fixture),"--check-step-tui",str(doc)],check=True)
        t.exit()
print("PASS: terminal Step Editor, Undo/Redo and ARM readback")
with tempfile.TemporaryDirectory(prefix="ard-linked-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("PART TOOLS")
        t.send(b"\x1b[B");t.pump(.2);t.send(b"\t");t.pump(.2)
        t.send(b"\x1bp");t.pump(.3);t.send(b"l");t.wait_screen("Linked pattern copy created")
        t.send(b"\x1bOS");t.wait_screen("NOTE TOOLS")
        t.send(b"\x1bn");t.pump(.3);t.send(b"s");t.wait_screen("STEP TOOLS")
        t.send(b" ");t.wait_screen("Step toggled")
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"linked pattern saved")
        subprocess.run([str(fixture),"--check-link-tui",str(doc)],check=True)
        linked=doc.read_bytes()
        t.send(b"\x1b");t.wait_screen("PART TOOLS")
        t.send(b"\x1bp");t.pump(.3);t.send(b"i");t.wait_screen("Pattern made independent")
        t.send(b"\x1bOS");t.wait_screen("NOTE TOOLS")
        t.send(b"\x1bn");t.pump(.3);t.send(b"s");t.wait_screen("STEP TOOLS")
        t.send(b" ");t.wait_screen("Step toggled")
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=linked,"unlinked pattern saved")
        subprocess.run([str(fixture),"--check-unlink-tui",str(doc)],check=True)
        t.exit()
print("PASS: terminal linked pattern edits and independent copies")
with tempfile.TemporaryDirectory(prefix="ard-marks-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture-marks",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("PART TOOLS")
        t.send(b"\x1b[B");t.pump(.2);t.send(b"\t");t.pump(.2)
        t.send(b"\x1bOS");t.wait_screen("NOTE TOOLS")
        t.send(b"\x1bn");t.pump(.3);t.send(b"m");t.wait_screen("MARKED NOTES")
        t.send(b" ");t.wait_screen("1 notes marked")
        t.send(b"\x1b[C");t.pump(.15);t.send(b"\x1b[A");t.pump(.15);t.send(b"\x1b[A");t.pump(.15)
        t.send(b" ");t.wait_screen("2 notes marked")
        t.send(b"q");t.wait_screen("Marked notes quantized")
        t.send(b"w");t.wait_screen("Marked notes swung")
        t.send(b"+");t.wait_screen("Marked notes updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"marked edits saved")
        subprocess.run([str(fixture),"--check-marks",str(doc)],check=True)
        t.exit()
print("PASS: terminal multi-select, quantize, swing, velocity, undo/redo")



with tempfile.TemporaryDirectory(prefix="ard-tempo-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("PART TOOLS")
        for _ in range(4):t.send(b"\x1b[C");t.pump(.12)
        t.send(b"\x1br");t.pump(.3);t.send(b"p")
        t.wait_screen("Tempo map updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"saved tempo map")
        subprocess.run([str(fixture),"--check-tempo",str(doc)],check=True)
        t.exit()
print("PASS: terminal tempo control at cursor and Undo/Redo with project readback")

with tempfile.TemporaryDirectory(prefix="ard-meter-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("PART TOOLS");t.wait_screen("Next meter")
        t.send(b"\x1br");t.pump(.3);t.send(b"n")
        t.wait_screen("Time signature updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"saved meter map")
        subprocess.run([str(fixture),"--check-meter",str(doc)],check=True)
        t.exit()
print("PASS: terminal meter preset, Undo/Redo and ARM readback")

with tempfile.TemporaryDirectory(prefix="ard-smf1-pty-") as tmp:
    doc=Path(tmp)/"session.arm";empty=Path(tmp)/"empty.arm";mid=Path(tmp)/"song.mid"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    subprocess.run([str(fixture),"--fixture-empty",str(empty)],check=True)
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_for(b"Arrangement")
        t.send(b"\x1bf");t.pump(.3);t.send(b"e");t.wait_screen("Export MIDI SMF1")
        t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_until(mid.exists,"native SMF1 export")
        subprocess.run([str(fixture),"--check-smf1-file",str(mid)],check=True)
        t.exit()
    original=empty.read_bytes()
    with Terminal(binary,empty,tmp,rows=32,cols=110) as t:
        t.wait_for(b"Arrangement")
        t.send(b"\x1bf");t.pump(.3);t.send(b"i");t.wait_screen("Import MIDI")
        t.send(b"song.mid");t.pump(.2);t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_screen("MIDI arrangement imported")
        t.send(b"\x1bOQ");t.wait_until(lambda:empty.read_bytes()!=original,"native imported ARM save")
        subprocess.run([str(fixture),"--check-smf1-import",str(empty)],check=True)
        t.exit()
print("PASS: terminal SMF1 import/export and ARM readback")

with tempfile.TemporaryDirectory(prefix="ard-cc-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_for(b"Arrangement");t.send(b"\x1b[B");t.pump(.2)
        t.send(b"\x1bt");t.pump(.3);t.send(b"c");t.wait_screen("MIDI event")
        t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_screen("MIDI control updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"native CC saved")
        subprocess.run([str(fixture),"--check-cc",str(doc)],check=True)
        t.exit()
print("PASS: terminal MIDI CC editing, Undo/Redo and ARM readback")

with tempfile.TemporaryDirectory(prefix="ard-audio-pty-") as tmp:
    doc = Path(tmp)/"session.arm"
    source = Path(tmp)/"source.wav"
    with wave.open(str(source),"wb") as wav:
        wav.setnchannels(1);wav.setsampwidth(2);wav.setframerate(48000)
        # Non-musical PCM test pattern; checks original bytes are untouched.
        wav.writeframes((b"\x00\x18\x00\xe8")*24000)
    original_audio=source.read_bytes()
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp) as t:
        t.wait_for(b"Arrangement")
        t.send(b"\t") # Select the audio clip on first track.
        t.pump(.2)
        t.send(b"\x1bOS") # F4 opens Audio Editor.
        t.pump(.6)
        for _ in range(5):
            t.send(b"\x1b[C");t.pump(.12)
        t.send(b"s");t.pump(.2)
        for key in (b"+",b"\x1b[H",b"\x1b[C",b"f",b"\x1b[1;5C"):
            t.send(key);t.pump(.2)
        t.send(b"\x1b");t.pump(.8)
        t.send(b"\x1bOQ")
        t.wait_until(lambda:doc.read_bytes()!=original,"saved Audio Editor")
        subprocess.run([str(fixture),"--check-audio",str(doc)],check=True)
        assert source.read_bytes()==original_audio
        t.exit()
print("PASS: real terminal waveform editor split, gain, fade, move, ARM save and source protection")


# Test the screen people actually see as well as the saved project. pyte is
# test-only; ordinary ncurses builds never depend on it.
import os
try:
    import pyte
except ImportError:
    pyte=None
if os.environ.get("ARDERIUS_REQUIRE_TUI_SCREEN")=="1":
    assert pyte is not None, "Install python3-pyte for terminal screen validation"

with tempfile.TemporaryDirectory(prefix="ard-mixer-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    with wave.open(str(Path(tmp)/"source.wav"),"wb") as wav:
        wav.setnchannels(1);wav.setsampwidth(2);wav.setframerate(48000)
        wav.writeframes(b"\xe8\x03"*48000)
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=25,cols=80) as t:
        t.wait_for(b"Arrangement")
        t.send(b"\t");t.pump(.2) # cursor at existing Audio 01 clip
        t.send(b"\x1b[18~");t.pump(.6) # F7 opens mixer
        if pyte is not None:
            screen=pyte.Screen(80,25);pyte.Stream(screen).feed(t.captured.decode("utf-8","replace"))
            display="\n".join(screen.display)
            assert all(label in display for label in ("AUX RETURN","MASTER","AUDIO","MIDI","Gain","Send","MUTE","SOLO")),display
            print("80x25 actual mixer screen:\n"+display)
        for key in (b"\x1b[B",b"]",b"k",b"m",b"\x1b[C",b"\x1b[A",b"s",b"\x1b[F",b"\x1b[B",b"\x1a",b"\x19"):
            t.send(key);t.pump(.18)
        t.send(b"\x1b[19~");t.pump(.4) # F8 actual PCM meter
        if pyte is not None:
            screen=pyte.Screen(80,25);pyte.Stream(screen).feed(t.captured.decode("utf-8","replace"))
            display="\n".join(screen.display)
            assert "PCM snapshot" in display and "not live playback" in display,display
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"saved Mixer")
        subprocess.run([str(fixture),"--check-mixer",str(doc)],check=True)
        t.exit()
    # Wider terminal retains pinned buses and exposes more source strips.
    with Terminal(binary,doc,tmp,rows=43,cols=132) as t:
        t.wait_for(b"Arrangement");t.send(b"\x1b[18~");t.pump(.6)
        if pyte is not None:
            screen=pyte.Screen(132,43);pyte.Stream(screen).feed(t.captured.decode("utf-8","replace"))
            display="\n".join(screen.display)
            assert all(label in display for label in ("AUX RETURN","MASTER","Audio 04","MIDI 04","F = gain fader")),display
            print("PASS: actual 132x43 mixer layout")
        t.exit()
print("PASS: real terminal mixed faders, pan, send, mute/solo, master, undo/redo, PCM measurement and ARM save")

# Real ALSA PCM capture, not a mocked audio callback. The standard ALSA file
# plugin writes native interleaved samples while its null slave discards sound.
from unittest.mock import patch
with tempfile.TemporaryDirectory(prefix="ard-play-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    source=Path(tmp)/"source.wav"
    capture=Path(tmp)/"captured.raw"
    config=Path(tmp)/"alsa.conf"
    config.write_text('pcm.null { type null }\npcm.capture { type file slave.pcm "null" file "captured.raw" format "raw" }\n')
    with wave.open(str(source),"wb") as wav:
        wav.setnchannels(1);wav.setsampwidth(2);wav.setframerate(48000)
        wav.writeframes(b"\xe8\x03"*48000)
    subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
    original=doc.read_bytes()
    with patch.dict(os.environ, {"ALSA_CONFIG_PATH":str(config),"ARDERIUS_AUDIO_DEVICE":"capture"}):
        with Terminal(binary,doc,tmp,rows=25,cols=80) as t:
            t.wait_for(b"Arrangement")
            t.send(b"\x1b[15~") # F5, genuine PCM output.
            # Includes the video placeholder duration but never opens its source.
            t.wait_until(lambda:capture.exists() and capture.stat().st_size==96000*4,"ALSA captured all stereo frames")
            t.pump(.6)
            if pyte is not None:
                screen=pyte.Screen(80,25);pyte.Stream(screen).feed(t.captured.decode("utf-8","replace"))
                display="\n".join(screen.display)
                assert "Playback complete" in display,display
            assert any(capture.read_bytes()) and doc.read_bytes()==original
            t.exit()
print("PASS: F5 real terminal playback, ALSA PCM capture, clean completion and unchanged project")
# A/B clip range through the real menu, with repeat prefix proof. Capture only
# the first two loops; the fixture is generated non-musical PCM + one test note.
with tempfile.TemporaryDirectory(prefix="ard-loop-pty-") as tmp:
    doc=Path(tmp)/"session.arm";source=Path(tmp)/"source.wav"
    capture=Path(tmp)/"captured.raw";config=Path(tmp)/"alsa.conf"
    config.write_text('pcm.null { type null }\npcm.capture { type file slave.pcm "null" file "captured.raw" format "raw" }\n')
    with wave.open(str(source),"wb") as wav:
        wav.setnchannels(1);wav.setsampwidth(2);wav.setframerate(48000);wav.writeframes(b"\xe8\x03\x18\xfc"*12000)
    subprocess.run([str(fixture),"--fixture-pcm",str(doc)],cwd=tmp,check=True)
    expected=(Path(tmp)/"expected.raw").read_bytes()
    original=doc.read_bytes()
    with patch.dict(os.environ,{"ALSA_CONFIG_PATH":str(config),"ARDERIUS_AUDIO_DEVICE":"capture"}):
        with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
            t.wait_screen("Arrangement")
            t.send(b"\x1br");t.pump(.25);t.send(b"l");t.wait_screen("Loop enabled")
            t.send(b"\x1br");t.pump(.25);t.send(b"o");t.wait_screen("Loop off")
            t.send(b"\x1b[C");t.pump(.15)
            t.send(b"\x1br");t.pump(.25);t.send(b"a");t.wait_screen("Loop A set")
            t.send(b"\x1br");t.pump(.25);t.send(b"b");t.wait_screen("Loop B must be after A")
            for _ in range(2):t.send(b"\x1b[C");t.pump(.15)
            t.send(b"\x1br");t.pump(.25);t.send(b"b");t.wait_screen("Loop enabled")
            t.send(b"\x1b[15~")
            t.wait_until(lambda:capture.exists() and capture.stat().st_size>=96000,"two PCM loops")
            t.send(b"\x1b[15~");t.wait_screen("Playback stopped")
            with capture.open("rb") as f: prefix=f.read(96000)
            assert prefix==expected[6000*4:18000*4]*2
            t.send(b"\x1br");t.pump(.25);t.send(b"o");t.wait_screen("Loop off")
            assert doc.read_bytes()==original
            t.exit()
print("PASS: terminal A/B loop, reversed boundary rejection, exact repeated ALSA PCM and clean stop")

with tempfile.TemporaryDirectory(prefix="ard-auto-pty-") as tmp:
    doc=Path(tmp)/"session.arm"
    subprocess.run([str(fixture),"--fixture-marks",str(doc)],check=True)
    original=doc.read_bytes()
    with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
        t.wait_screen("Arrangement");t.send(b"\x1b[18~");t.wait_screen("Mixer")
        t.send(b"\x1b[F");t.pump(.2);t.send(b"a");t.wait_screen("Automation MASTER")
        t.send(b"\x1b[F"+b"\x7f"*16+b"G 0 L");t.pump(.2);t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_screen("Automation updated")
        t.send(b"c");t.wait_screen("Automation cursor")
        t.send(b"\x1b[F"+b"\x7f"*16+b"12000");t.pump(.2);t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_screen("Automation cursor set")
        t.send(b"a");t.wait_screen("Automation MASTER")
        t.send(b"\x1b[F"+b"\x7f"*16+b"G 100 S");t.pump(.2);t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_screen("Automation updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=original,"automation saved")
        subprocess.run([str(fixture),"--check-auto",str(doc)],check=True)
        old_stock=doc.read_bytes()
        t.send(b"d");t.wait_screen("Stock DSP MASTER")
        t.send(b"\x1b[F"+b"\x7f"*30+b"80 12000 18 4 10 100");t.pump(.2);t.send(b"\t");t.pump(.15);t.send(b"\r");t.wait_screen("Stock DSP updated")
        t.send(b"\x1a");t.pump(.2);t.send(b"\x19");t.pump(.2)
        t.send(b"\x1bOQ");t.wait_until(lambda:doc.read_bytes()!=old_stock,"stock DSP saved")
        subprocess.run([str(fixture),"--check-stock",str(doc)],check=True)
        t.exit()
print("PASS: real terminal mixer automation, exact cursor, Undo/Redo and ARM04")



# Actual terminal menu rack load and effect processing, enabled by optional SDK CI.
if os.environ.get("ARDERIUS_VST3_TEST_MODULE"):
    assert pyte is not None, "Install python3-pyte for VST3 terminal screen test"
    import array
    import json
    module=Path(os.environ["ARDERIUS_VST3_TEST_MODULE"]).resolve()
    probe=binary.with_name("arderius-vst3-probe")
    cid=next(line.rsplit(" | ",1)[1] for line in subprocess.check_output([str(probe),str(module)],text=True).splitlines() if line.startswith("Class:"))
    with tempfile.TemporaryDirectory(prefix="ard-vst-pty-") as tmp:
        doc=Path(tmp)/"session.arm";src=Path(tmp)/"source.wav";capture=Path(tmp)/"captured.raw"
        config=Path(tmp)/"alsa.conf";rack=Path(tmp)/"master.avr"
        config.write_text('pcm.null { type null }\npcm.capture {type file slave.pcm "null" file "captured.raw" format "raw"}\n')
        rack.write_text(f'ARDVST1 1\n26 0 0 {json.dumps(str(module))} "{cid}" "Arderius Test Gain" 1\n1 1 0 0.25 1 "Gain"\n')
        with wave.open(str(src),"wb") as wav:
            wav.setnchannels(1);wav.setsampwidth(2);wav.setframerate(48000);wav.writeframes(b"\xe8\x03"*48000)
        subprocess.run([str(fixture),"--fixture",str(doc)],check=True)
        with patch.dict(os.environ,{"ALSA_CONFIG_PATH":str(config),"ARDERIUS_AUDIO_DEVICE":"capture"}):
            with Terminal(binary,doc,tmp,rows=32,cols=110) as t:
                def screen_text():
                    screen=pyte.Screen(110,32);pyte.Stream(screen).feed(t.captured.decode("utf-8","replace"))
                    return "\n".join(screen.display)
                t.wait_for(b"Arrangement");t.send(b"\x1b[15~")
                t.wait_until(lambda:capture.exists() and capture.stat().st_size==96000*4,"dry PCM")
                t.wait_until(lambda:"Playback complete" in screen_text(),"dry playback completion")
                dry=array.array("h",capture.read_bytes());capture.unlink()
                t.send(b"\x1bi");t.pump(.3);t.send(b"l")
                t.wait_until(lambda:"Load VST3 rack" in screen_text(),"Inserts > Load Rack dialog")
                t.send(str(rack).encode());t.pump(.4)
                t.send(b"\t");t.pump(.2);t.send(b"\r")
                t.wait_until(lambda:"native module" in screen_text(),"native rack confirmation")
                t.send(b"\r");t.wait_until(lambda:"Rack loaded" in screen_text(),"loaded rack")
                t.send(b"\x1b[15~")
                t.wait_until(lambda:capture.exists() and capture.stat().st_size==96000*4,"wet PCM")
                t.wait_until(lambda:"Playback complete" in screen_text(),"wet playback completion")
                wet=array.array("h",capture.read_bytes())
                assert len(wet)==len(dry) and any(dry) and all(abs(a*.5-b)<=1.5 for a,b in zip(dry,wet))
                capture.unlink()
                t.send(b"\x1br");t.pump(.25);t.send(b"w");t.wait_screen("Loop enabled")
                t.send(b"\x1b[15~")
                t.wait_until(lambda:capture.exists() and capture.stat().st_size>=96000*8,"VST3 two exact loops")
                t.send(b"\x1b[15~");t.wait_screen("Playback stopped")
                with capture.open("rb") as f: prefix=f.read(96000*8)
                assert prefix==wet.tobytes()*2
                t.exit()
    print("PASS: real terminal VST3 rack load, native worker, half-gain ALSA playback and exact loop repeats")

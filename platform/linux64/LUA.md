# Studio Lua 5.5 (Linux64)

The Linux64 build uses a system Lua 5.5 SDK when available. Otherwise it
downloads Lua 5.5.1 from lua.org, verifies its pinned SHA-256 and builds
one shared runtime in `build/linux64/lua-runtime`. No bundled interpreter
source is committed. Keep this directory beside the binaries when moving them.
To use a local upstream source directory, set `ARDERIUS_LUA_SOURCE` to its
`src` directory. An explicit `ARDERIUS_LUA_SERIES=5.4` selects the system
5.4 SDK (or corresponding local source). KolibriOS is unchanged.

## IDE

Build > Run executes saved or unsaved Lua in a child process using the full
standard Lua libraries, with output and errors in Compiler Messages.
Build > Stop stops the child process group. Build > Compile runs a syntax
check without executing the code. The runner also works from a shell:

    build/linux64/arderius-lua --version
    build/linux64/arderius-lua --check program.lua
    build/linux64/arderius-lua program.lua argument

The IDE supports source-level Lua debugging of saved scripts through the
[Debugger panel](DEBUGGER.md). The normal process runner does not provide interactive stdin; the regression
runner accepts file-based stdin and expected combined output. Lua main-thread
line trace, instruction/call sampling and discovered-line coverage are available
in Build > Verify. Full Lua programs have normal user privileges; only run trusted code.

## Office

Open a document, then Tools > Run Lua Macro... and choose a text .lua file.
Sheet and DTP operations use the existing sparse spreadsheet and formula engine.
Rows and columns are 1-based. For DTP text edits, select a text frame or enter
its story editor first. Text offsets are zero-based UTF-8 byte positions.
Use utf8.offset when converting character positions. Changes preserve the
existing rich-text runs and share document undo/redo. For instance:

```lua
-- Spreadsheet or DTP
office.set_cell(1, 1, "Quantity")
office.set_cell(1, 2, "Price")
office.set_cell(2, 1, 12)
office.set_cell(2, 2, 35)
office.set_cell(2, 3, "=A2*B2")
print(office.cell(2, 3))
```

```lua
-- Word, or selected DTP linked text story
office.append("\nReviewed by accounting.")
print(office.mode())
```

API: `office.mode()`, `cell(row,col)` (number, text, nil or nil/error),
`input(row,col)` (raw formula/input), `set_cell(row,col,number|string|nil)`,
`text()`, `append(string)`, `replace(byte_offset,byte_count,string)`.
Edits are staged and committed as one history action only on success.

## Media

In DAW, Video Maker or Mixer, use Tools > Run Lua Macro... .
The timeline API uses integer 48 kHz ticks; tracks are 1-based.
`media.clips()` returns clip metadata, `selected()` returns a clip ID,
`playhead()` returns ticks, and `rate` is 48000.
Operations: `gain(id,0..200)`, `pan(id,-100..100)`,
`fade(id,in_ticks,out_ticks)`, `move(id,track,start_ticks)`,
`trim(id,from_ticks,to_ticks)`, `split(id,absolute_tick)` (returns new ID),
`mute(track,boolean)`, `solo(track,boolean)`.

```lua
for _, clip in ipairs(media.clips()) do
  if clip.kind == "audio" then
    media.gain(clip.id, 80)
    media.pan(clip.id, 0)
  end
end
print("Gain adjusted")
```

For video effects, inspect a video source in Media Kit and run the macro from
Tools or Video. The script prepares a non-destructive source recipe; existing
native frame processing applies it during preview and source export. Example:

```lua
media.clear_effects()
media.effect("gray")
media.effect("contrast", 130)
media.effect("brightness", 20)
```

Effects: gray, brightness (-255..255), contrast (0..300), invert, flip_x.
The existing source recipe has a 16-operation capacity; effects are not yet
persistent per-clip graphs and do not insert a Lua interpreter into frame or
audio callbacks.

## MIDI arrangement

Tools > Run Lua Macro... exposes the MIDI arrangement rather than the audio
timeline. `midi.parts()`, `notes(part_id)`, `selected()`, `ppqn`,
`transpose(part_id,semitones)`, `velocity(part_id,1..127)`,
`quantize(part_id,grid_ticks)`, and
`add_note(part_id,start,length,key,velocity,channel)` (channel 1..16).
Timing is MIDI ticks. Example for an existing selected part:

```lua
local part = midi.selected()
midi.transpose(part, 12)
midi.velocity(part, 90)
midi.quantize(part, 120)
```

## Runtime policy

Document macros create a fresh Lua state only when invoked. Standard
math, string, table, UTF-8 and basic functions are available. File, OS,
native module loading, dynamic code loading, debug and coroutine libraries
are not exposed to document macros. A cooperative 5-second Lua instruction
deadline guards ordinary runaway scripts. The engine performs heavy native
operations; a long native call can exceed this deadline. This is not a
security sandbox against malicious scripts or an unconditional resource
limit. No fixed heap cap is imposed. Macro errors discard staged edits;
successful Office, timeline and MIDI edits share the normal history. Media
Kit recipes use its existing source-level filter controls, not timeline undo.

Run `bash platform/linux64/tests/lua-studio.sh` to exercise both the actual
runtime and the domain operations. The main regression script also runs it.

"""Run the real Tvision IDE through the account launcher with a native PTY."""
from pathlib import Path
import sys
import tempfile
import subprocess
import os

binary=Path(sys.argv[1]).resolve()
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"tvision"))
from terminal_test import Terminal

with tempfile.TemporaryDirectory(prefix="ard-team-pty-") as tmp:
    root=Path(tmp)/"private"
    args=[str(binary),"--root",str(root)]
    subprocess.run(args+["init"],check=True)
    subprocess.run(args+["create","demo"],check=True)
    source=root/"workspaces"/"demo"/"main.lua"
    source.write_text('local value = 42\nprint(value)\n')
    original=source.read_bytes()
    with Terminal(binary,["--root",root,"enter","demo","main.lua"],tmp) as terminal:
        terminal.wait_for(b"main.lua")
        # The running native IDE inherited the launched personal workspace.
        assert Path(os.readlink(f"/proc/{terminal.proc.pid}/cwd"))==source.parent
        state=root/"state"
        terminal.wait_until(lambda:any(state.glob("arderius-ide.*")),"private IDE temporary directory")
        terminal.exit()
    assert source.read_bytes()==original
    assert not list(state.glob("arderius-ide.*"))
print("PASS: real terminal launch in isolated workspace, private temporary directory and clean exit")

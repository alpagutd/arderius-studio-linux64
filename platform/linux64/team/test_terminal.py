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

with tempfile.TemporaryDirectory(prefix="ard-team-git-pty-") as tmp:
    w=Path(tmp);root=w/"private";remote=w/"remote.git"
    args=[str(binary),"--root",str(root)]
    subprocess.run(["git","init","--bare","--initial-branch=main",str(remote)],check=True)
    subprocess.run(args+["init"],check=True)
    subprocess.run(args+["clone","demo",str(remote)],check=True)
    repo=root/"workspaces"/"demo"
    source=repo/"main.lua"
    source.write_text("local value = 42\nprint(value)\n")
    subprocess.run(["git","-C",str(repo),"config","user.name","Arderius PTY"],check=True)
    subprocess.run(["git","-C",str(repo),"config","user.email","pty@example.invalid"],check=True)
    subprocess.run(args+["git","demo","stage","main.lua"],check=True)
    subprocess.run(args+["git","demo","commit","Initial source"],check=True)
    source.write_text("local value = 43\nprint(value)\n")
    with Terminal(binary,["--root",root,"enter","demo","main.lua"],tmp) as t:
        t.wait_for(b"main.lua")
        t.send(b"\x1bt");t.pump(.3);t.send(b"s")
        t.wait_for(b"Team Git");t.wait_for(b"branch.head main")
        t.send(b"\x1bt");t.pump(.3);start=t.send(b"d")
        t.wait_for(b"+local value = 43",start)
        t.exit()
    assert source.read_text()=="local value = 43\nprint(value)\n"
print("PASS: real Tvision Team menu reads Git status and diff inside personal clone")

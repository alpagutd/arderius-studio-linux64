import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="ard-team-") as tmp:
    root=Path(tmp)/"data"
    def call(*args,ok=True,base=root):
        p=subprocess.run([str(binary),"--root",str(base),*args],text=True,capture_output=True)
        assert (p.returncode==0)==ok,(p.args,p.returncode,p.stdout,p.stderr)
        return json.loads(p.stdout) if ok else p.stderr
    call("status",ok=False)
    info=call("init")
    assert info["uid"]==os.getuid() and info["private"] and info["root"]==str(root)
    call("init")
    for p in [root,*[root/x for x in ("workspaces","state","jobs","logs")]]:
        assert p.stat().st_mode&0o777==0o700
    assert call("create","beta")["name"]=="beta"
    assert call("create","alpha")["path"]==str(root/"workspaces"/"alpha")
    call("create","alpha",ok=False)
    call("create","../escape",ok=False);call("create",".",ok=False);call("create","a/b",ok=False)
    assert not (Path(tmp)/"escape").exists()
    (root/"workspaces"/"crosslink").symlink_to(root/"workspaces"/"alpha",target_is_directory=True)
    call("inspect","crosslink",ok=False)
    bad=root/"workspaces"/"shared";bad.mkdir(mode=0o755)
    call("inspect","shared",ok=False)
    assert call("list")["workspaces"]==["alpha","beta"]
    assert call("inspect","alpha")["uid"]==os.getuid()
    # No permission repair or redirection on unsafe existing root.
    root.chmod(0o755);call("status",ok=False);assert root.stat().st_mode&0o777==0o755;root.chmod(0o700)
    link=Path(tmp)/"alias";link.symlink_to(root,target_is_directory=True);call("init",base=link,ok=False);call("init",base=str(link)+"/",ok=False)
    call("enter","alpha",ok=False) # No PTY, no accidental graphical launch
    print("PASS: private OS-account workspace, JSON identity, sorted listing, path traversal/symlink/mode rejection, idempotent init")

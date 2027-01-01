"""Real Git integration: two clones, remote, branch, conflict and recovery."""
import json
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="ard-git-team-") as tmp:
    w = Path(tmp)
    home = w / "home"
    home.mkdir(mode=0o700)
    env = dict(os.environ, HOME=str(home), XDG_CONFIG_HOME=str(home / ".config"))
    for k in list(env):
        if k.startswith("GIT_"):
            del env[k]

    def git(*args, cwd=w, ok=True):
        p = subprocess.run(["git", *map(str,args)], cwd=cwd, env=env, capture_output=True, text=True)
        assert (p.returncode == 0) == ok, (p.args,p.stdout,p.stderr)
        return p.stdout.strip()

    git("config","--global","user.name","Arderius integration")
    git("config","--global","user.email","integration@example.invalid")
    git("config","--global","commit.gpgsign","false")
    remote = w / "shared.git"
    git("init","--bare","--initial-branch=main",remote)
    root = w / "private"

    def call(*args, ok=True, extra_env=None, structured=True):
        p=subprocess.run([str(binary),"--root",str(root),*map(str,args)],
                         env=dict(env,**(extra_env or {})),capture_output=True,text=True)
        assert (p.returncode==0)==ok,(p.args,p.returncode,p.stdout,p.stderr)
        if structured:
            j=json.loads(p.stdout)
            assert j["schema"]==1
            if "exit" in j:
                assert j["exit"]==p.returncode and not j["truncated"],j
            return j
        return p.stderr

    def op(which, action, *args, **kwargs):
        return call("git",which,action,*args,**kwargs)["output"]

    call("init")
    call("clone","alpha",remote)
    a=root/"workspaces"/"alpha"
    assert a.stat().st_mode&0o777==0o700 and (a/".git").stat().st_mode&0o777==0o700
    (a/"main.lua").write_text("return 42\n")
    (a/"other.txt").write_text("untracked\n")
    assert "main.lua" in op("alpha","status")
    op("alpha","stage","main.lua");op("alpha","commit","First source")
    op("alpha","push")
    assert not git("ls-tree","--name-only","main","other.txt",cwd=remote)
    assert git("show","main:main.lua",cwd=remote)=="return 42"
    (a/"other.txt").unlink()
    call("clone","alpha",remote,ok=False,structured=False)
    assert (a/"main.lua").read_text()=="return 42\n"
    call("clone","beta",remote)
    b=root/"workspaces"/"beta"
    assert call("list")["workspaces"]==["alpha","beta"]
    assert (b/"main.lua").read_text()=="return 42\n"
    # Clones never import external Git environment's repo or index.
    out=op("alpha","status",extra_env={"GIT_DIR":str(b/".git"),"GIT_WORK_TREE":str(b),"GIT_INDEX_FILE":str(b/".git/index")})
    assert "# branch.head main" in out
    op("beta","branch","feature/change");op("beta","switch","feature/change")
    (b/"main.lua").write_text("return 43\n")
    assert "+return 43" in op("beta","diff")
    op("beta","switch","main",ok=False)
    assert git("branch","--show-current",cwd=b)=="feature/change"
    op("beta","stage","main.lua");assert "+return 43" in op("beta","staged-diff")
    op("beta","unstage","main.lua");assert "+return 43" in op("beta","diff")
    op("beta","stage","main.lua");op("beta","commit","Feature change")
    op("beta","push");op("alpha","fetch")
    assert "origin/feature/change" in op("alpha","branches")
    op("alpha","merge","origin/feature/change");op("alpha","push")
    op("beta","switch","main");op("beta","pull")
    assert (b/"main.lua").read_text()=="return 43\n"
    assert "Feature change" in op("beta","history")
    # Explicit merge conflict must leave conflict visible, no forced overwrite.
    op("beta","branch","conflict");op("beta","switch","conflict")
    (b/"main.lua").write_text("return 44\n")
    op("beta","stage","main.lua");op("beta","commit","Beta edit");op("beta","push")
    (a/"main.lua").write_text("return 45\n")
    op("alpha","stage","main.lua");op("alpha","commit","Alpha edit");op("alpha","push")
    op("alpha","fetch");op("alpha","merge","origin/conflict",ok=False)
    assert "<<<<<<<" in (a/"main.lua").read_text()
    assert "\nu " in op("alpha","status")
    op("alpha","abort-merge")
    assert (a/"main.lua").read_text()=="return 45\n"
    op("alpha","merge","origin/conflict",ok=False)
    (a/"main.lua").write_text("return 46\n");op("alpha","stage","main.lua");op("alpha","commit","Resolve conflict")
    op("alpha","push")
    assert git("show","main:main.lua",cwd=remote)=="return 46"
    # Stale branch cannot push over newer shared history.
    (b/"main.lua").write_text("return 47\n");op("beta","stage","main.lua");op("beta","commit","Stale edit")
    op("beta","push")  # conflict branch has its own upstream
    op("beta","switch","main")
    (b/"main.lua").write_text("return 48\n");op("beta","stage","main.lua");op("beta","commit","Divergent main")
    op("beta","push",ok=False);op("beta","pull",ok=False)
    assert (b/"main.lua").read_text()=="return 48\n"
    assert git("show","main:main.lua",cwd=remote)=="return 46"
    # Source paths and refs are literal arguments, never command strings.
    op("alpha","stage","../escape",ok=False)
    op("alpha","branch","--force",ok=False)
    op("alpha","branch","x;touch pwn",ok=False)
    op("alpha","not-a-command",ok=False)
    (a/"--example").write_text("proof\n");op("alpha","stage","--example")
    (a/"file[1]").write_text("literal\n");(a/"file1").write_text("not staged\n")
    op("alpha","stage","file[1]");op("alpha","commit","Literal pathspec")
    assert git("ls-tree","--name-only","HEAD","file1",cwd=a)==""
    assert git("show","HEAD:file[1]",cwd=a)=="literal"
    (a/"main.lua").write_bytes(b"return 46\n-- caf\xc3\xa9 \x80\n")
    assert "caf\xe9" in op("alpha","diff")
    call("clone","unsafe","ext::touch "+str(w/"pwn"),ok=False)
    call("clone","credentials","https://user:secret@example.invalid/repo",ok=False)
    call("clone","missing",w/"absent.git",ok=False)
    assert not (w/"pwn").exists()
    assert call("list")["workspaces"]==["alpha","beta"]
    # Real Git invoked through a test shim emulates a Git/template which
    # chooses 0755 for fresh metadata regardless of the caller's umask.
    shim=w/"git-shim";shim.mkdir()
    real_git=shutil.which("git");assert real_git
    import shlex
    wrapper=shim/"git"
    wrapper.write_text("#!/bin/sh\n"+shlex.quote(real_git)+' "$@" || exit $?\n'+
                       'for arg do if [ "$arg" = clone ]; then chmod 755 .git; break; fi; done\n')
    wrapper.chmod(0o700)
    call("clone","normalized",remote,extra_env={"PATH":str(shim)+os.pathsep+env["PATH"]})
    assert (root/"workspaces"/"normalized"/".git").stat().st_mode&0o777==0o700
    assert "# branch.head main" in op("normalized","status")
    # Do not use symlinked or shared .git directories.
    call("create","not-git");other=root/"workspaces"/"not-git"
    (other/".git").symlink_to(a/".git",target_is_directory=True)
    op("not-git","status",ok=False)
    (a/".git").chmod(0o755);op("alpha","status",ok=False);(a/".git").chmod(0o700)
    print("PASS: two real Git clones, branch/commit, stage/unstage, fetch/push/pull, conflicts and recovery, literal paths, private metadata, JSON and safe clone failure")

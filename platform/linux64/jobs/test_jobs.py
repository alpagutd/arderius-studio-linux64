import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time

b = pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="ard-j-") as tmp:
    t = pathlib.Path(tmp)
    root = t / "root"
    root.mkdir(mode=0o700)
    for name in ("state", "workspaces", "jobs"):
        (root / name).mkdir(mode=0o700)
    w = root / "workspaces" / "test"
    w.mkdir(mode=0o700)
    (w / "ok.c").write_text('#include <stdio.h>\nint main(void){puts("native C job");return 0;}\n')
    (w / "bad.c").write_text("invalid C code")
    (w / "slow.c").write_text("#include <unistd.h>\nint main(void){sleep(20);return 0;}\n")
    (w / "cpu.c").write_text("int main(void){volatile unsigned x=0;for(;;)x++;}\n")
    (w / "memory.c").write_text("#include <stdlib.h>\nint main(void){void *volatile p=malloc(2147483648ULL);if(!p)return 0;free(p);return 1;}\n")
    (w / "log.c").write_text('#include <stdio.h>\nint main(void){for(int i=0;i<150000;i++)puts("abcdefghijk");return 0;}\n')
    (w / "a.lua").write_text('print("native Lua job")\n')
    (w / "loop.lua").write_text("local n=0\nwhile true do n=n+1 end\n")
    (w / "test.pas").write_text("program p; begin writeln('native Pascal job'); end.\n")
    (w / "alias.c").symlink_to("ok.c")
    subprocess.run([b/"test-job-office-fixture", w/"word.arp", w/"sheet.arp", w/"dtp.arp"], check=True)
    if "--core" in sys.argv:
        # Populate a genuine version-1 queue to verify in-place migration.
        import sqlite3
        with sqlite3.connect(t/"direct.db") as old:
            old.executescript("""CREATE TABLE job(id INTEGER PRIMARY KEY AUTOINCREMENT,uid INTEGER NOT NULL,root TEXT NOT NULL,workspace TEXT NOT NULL,input TEXT NOT NULL,kind INTEGER NOT NULL,state INTEGER NOT NULL DEFAULT 1,cancel INTEGER NOT NULL DEFAULT 0,code INTEGER NOT NULL DEFAULT 0,wall_ms INTEGER NOT NULL DEFAULT 0,cpu_ms INTEGER NOT NULL DEFAULT 0,rss_kib INTEGER NOT NULL DEFAULT 0,truncated INTEGER NOT NULL DEFAULT 0,token TEXT NOT NULL DEFAULT '',result TEXT NOT NULL DEFAULT '',detail TEXT NOT NULL DEFAULT '',submitted TEXT NOT NULL DEFAULT (datetime('now')),started TEXT NOT NULL DEFAULT '',finished TEXT NOT NULL DEFAULT '',lease INTEGER NOT NULL DEFAULT 0); PRAGMA user_version=1;""")
            old.execute("INSERT INTO job(uid,root,workspace,input,kind,state,detail) VALUES(?,?,?,?,?,?,?)",(os.getuid(),str(root),"test","old.c",1,3,"legacy job"))
        p=subprocess.Popen([b/"test-job-core",t/"direct.db",root])
        try:
            until=time.monotonic()+40
            controlled=False
            while p.poll() is None and time.monotonic()<until:
                for dest in (root/"jobs").glob("job-*"):
                    try:s=json.loads((dest/"status.json").read_text())
                    except FileNotFoundError:continue
                    if s["state"]=="paused" and not controlled:
                        subprocess.run([b/"arderius-debug","--root",root,dest.name,"continue"],check=True,timeout=7)
                        controlled=True
                time.sleep(.03)
            assert controlled and p.wait(timeout=5)==0
        finally:
            if p.poll() is None:p.terminate();p.wait(timeout=6)
        # Validate outputs independently of the worker's return codes.
        with sqlite3.connect(t/"direct.db") as db:
            assert db.execute("PRAGMA user_version").fetchone()[0]==2
            assert db.execute("SELECT detail,start_line FROM job WHERE id=1").fetchone()==("legacy job",0)
            for name,location in db.execute("SELECT input,result FROM job WHERE kind=7 AND state=3"):
                pdf=root/"jobs"/location/"document.pdf"
                assert pdf.read_bytes().startswith(b"%PDF-")
                if shutil.which("pdftotext"):
                    s=subprocess.check_output(["pdftotext",pdf,"-"],text=True)
                    assert ("42" if name=="sheet.arp" else "DTP" if name=="dtp.arp" else "Word") in s,s
            assert db.execute("SELECT count(*) FROM job WHERE kind=7 AND state=3").fetchone()[0]==3
        sys.exit(0)
    base = [str(b/"arderius-job"), "--root", str(root)]
    def cli(*args, ok=True):
        p = subprocess.run(base+list(map(str,args)), capture_output=True, text=True, timeout=12)
        assert (p.returncode==0)==ok,(args,p.returncode,p.stdout,p.stderr)
        return json.loads(p.stdout) if p.stdout.startswith("{") else p.stdout
    def start():
        p = subprocess.Popen(base+["serve",str(t/"queue"),"--slots","2","--per-user","1","--wall","4","--cpu","1","--mem-mib","1024","--log-mib","1"])
        for _ in range(100):
            probe=subprocess.run(base+["ping"],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
            if probe.returncode==0:return p
            assert p.poll() is None
            time.sleep(.05)
        p.terminate();p.wait();raise AssertionError("Broker not ready")
    def submit(kind,name):return cli("submit","test",kind,name)["jobs"][0]["id"]
    def status(i):return cli("status",i)["jobs"][0]
    def result(i):return root/"jobs"/status(i)["result_dir"]
    def run(i,state="done"):
        cli("work","--once")
        j=status(i);assert j["state"]==state,j
        return j
    def running(i):
        for _ in range(100):
            if status(i)["state"]=="running":return
            time.sleep(.03)
        raise AssertionError(status(i))
    server=start()
    try:
        assert cli("ping")["policy"]["per_user"]==1
        cli("submit","test","c-test","../ok.c",ok=False)
        cli("submit","test","c-test","alias.c",ok=False)
        cli("submit","test","shell","ok.c",ok=False)
        a=submit("c-test","ok.c");run(a)
        assert "native C job" in (result(a)/"output.log").read_text()
        assert (result(a)/"program").is_file()
        assert not (result(a).stat().st_mode&0o077)
        a=submit("c-build","bad.c");assert run(a,"failed")["code"]!=0
        if (b/"arderius-lua").exists():
            a=submit("lua-test","a.lua");run(a);assert "native Lua job" in (result(a)/"output.log").read_text()
            a=submit("lua-check","a.lua");run(a)
        else:raise AssertionError("Build arderius-lua first")
        if shutil.which("fpc"):
            a=submit("pascal-test","test.pas");run(a);assert "native Pascal job" in (result(a)/"output.log").read_text()
            print("PASS: real Free Pascal")
        else:print("SKIP: Free Pascal not installed")
        for name in ("word","sheet","dtp"):
            a=submit("office-pdf",name+".arp");run(a)
            pdf=result(a)/"document.pdf"
            assert pdf.read_bytes().startswith(b"%PDF-")
            if shutil.which("pdftotext"):
                s=subprocess.check_output(["pdftotext",pdf,"-"],text=True)
                assert ("42" if name=="sheet" else name.upper() if name=="dtp" else "Word") in s,s
        a=submit("c-test","slow.c");c=submit("c-test","ok.c")
        p=subprocess.Popen(base+["work","--once"]);running(a)
        cli("work","--once");assert status(c)["state"]=="queued"
        cli("cancel",a);assert p.wait(timeout=10)==0;assert status(a)["state"]=="cancelled"
        run(c)
        a=submit("c-test","slow.c");j=run(a,"failed");assert j["code"]==124 and j["wall_ms"]>=3900,j
        a=submit("c-test","cpu.c");j=run(a,"failed");assert j["code"] in (137,152) and j["cpu_ms"]>500,j
        a=submit("c-test","memory.c");run(a)
        a=submit("c-test","log.c");j=run(a);assert j["log_truncated"] and (result(a)/"output.log").stat().st_size==1048576
        a=submit("c-test","ok.c");cli("cancel",a);assert status(a)["state"]=="cancelled"
        # Actual socket broker schedules an interactive debug job and cancels a second one.
        def debugger(kind,source,cancel=False):
            j=cli("submit","test",kind,source,1)["jobs"][0]
            a=j["id"];assert j["start_line"]==1
            p=subprocess.Popen(base+["work","--once"])
            try:
                running(a);dest=result(a)
                until=time.monotonic()+3
                while time.monotonic()<until:
                    try:d=json.loads((dest/"status.json").read_text())
                    except FileNotFoundError:d={}
                    if d.get("state")=="paused":break
                    time.sleep(.03)
                assert d.get("state")=="paused",d
                if cancel:cli("cancel",a)
                else:subprocess.run([b/"arderius-debug","--root",root,dest.name,"continue"],check=True,timeout=7)
                assert p.wait(timeout=10)==0
                assert status(a)["state"]==("cancelled" if cancel else "done"),status(a)
                assert (dest/"report.txt").exists()
                assert json.loads((dest/"status.json").read_text())["state"]==("stopped" if cancel else "exited")
            finally:
                if p.poll() is None:p.terminate();p.wait(timeout=6)
        debugger("lua-debug","a.lua")
        debugger("lua-debug","loop.lua",cancel=True)
        print("PASS: live Job Server debug scheduling, client control, cancellation and final report")
        a=submit("c-test","ok.c")
        server.terminate();server.wait(timeout=5)
        server=start()
        assert status(a)["state"]=="queued";run(a)
        listing=cli("list");assert len(listing["jobs"])==8 and listing["next_before"]>0
        assert all(j["id"]<listing["next_before"] for j in cli("list",listing["next_before"])["jobs"])
        print("PASS: persistent SQLite queue, real C/Lua/Office Word+Sheet+DTP, errors, per-user slot, cancellation, wall/CPU limits, bounded logs, pagination, private results, restart")
    finally:
        server.terminate();server.wait(timeout=5)

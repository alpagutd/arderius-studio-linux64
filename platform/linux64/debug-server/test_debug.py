"""Exercise actual debugger processes and the real private FIFO client."""
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time

binary=Path(sys.argv[1]).resolve()/"arderius-debug"
with tempfile.TemporaryDirectory(prefix="ard-debug-") as tmp:
    root=Path(tmp)/"root"
    root.mkdir(mode=0o700)
    jobs=root/"jobs"
    jobs.mkdir(mode=0o700)
    source=Path(tmp)/"program.lua"
    source.write_text("local total=40\nlocal function add(n)\n  local doubled=n*2\n  return doubled\nend\nlocal result=add(total)\nprint(result)\n")
    crash=Path(tmp)/"crash.lua"
    crash.write_text("local value=17\nerror('verification failure')\n")
    loop=Path(tmp)/"loop.lua"
    loop.write_text("local n=0\nwhile true do n=n+1 end\n")
    native=Path(tmp)/"main.c"
    native.write_text('#include <stdio.h>\nint main(void) {\n int total=40;\n total+=2;\n printf("*stopped,reason=\\\"exited-normally\\\"\\n");\n return total==42?0:1;\n}\n')
    pascal=Path(tmp)/"main.pas"
    pascal.write_text("program example;\nvar total: integer;\nbegin\n total:=40;\n total:=total+2;\n writeln(total);\nend.\n")
    processes=[]
    def start(lang,src,name,line=1):
        dest=jobs/name
        dest.mkdir(mode=0o700)
        p=subprocess.Popen([binary,"serve",lang,src,dest,str(line)],start_new_session=True)
        processes.append(p)
        return dest,p
    def call(dest,*args,ok=True):
        p=subprocess.run([binary,"--root",root,dest.name,*map(str,args)],capture_output=True,text=True,timeout=7)
        assert (p.returncode==0)==ok,(p.args,p.returncode,p.stdout,p.stderr)
        if p.stdout:return json.loads(p.stdout)
    def wait(dest,check,timeout=10):
        end=time.monotonic()+timeout
        last=None
        while time.monotonic()<end:
            try:
                last=json.loads((dest/"status.json").read_text())
                if check(last):return last
            except FileNotFoundError:pass
            if last and not last["active"] and last["state"]=="failed":break
            time.sleep(.03)
        raise AssertionError(last)
    def paused(dest,ln):
        return wait(dest,lambda s:s["state"]=="paused" and s["line"]==ln)
    def value(dest,collection,name,wanted):
        return wait(dest,lambda s:any(r["name"]==name and r["value"]==wanted for r in s[collection]))
    try:
        dest,p=start("lua",source,"job-lua")
        paused(dest,1)
        assert call(dest,"status")["language"]=="lua"
        call(dest,"break",4)
        call(dest,"continue")
        paused(dest,4)
        value(dest,"locals","doubled","80")
        call(dest,"watch","doubled")
        value(dest,"watches","doubled","80")
        wait(dest,lambda s:s["stack_count"]>=2)
        call(dest,"frame",1)
        value(dest,"locals","total","40")
        call(dest,"frame",0)
        value(dest,"locals","doubled","80")
        receipt=call(dest,"report")
        assert receipt["accepted"] and (dest/receipt["file"]).is_file()
        assert "doubled: 80" in (dest/receipt["file"]).read_text()
        call(dest,"registers",ok=False)
        call(dest,"break",7,"result==80",ok=False) # Lua does not fake conditional support
        call(dest,"finish")
        paused(dest,7)
        call(dest,"continue")
        assert p.wait(timeout=8)==0
        s=call(dest,"status")
        assert not s["active"] and s["state"]=="exited" and s["exit_code"]==0
        assert "Debuggee exit: 0" in (dest/"report.txt").read_text()
        call(dest,"continue",ok=False)
        assert (dest/"report.txt").stat().st_mode&0o077==0
        bad=jobs/"job-alias"
        bad.symlink_to(dest,target_is_directory=True)
        call(bad,"status",ok=False)
        dest,p=start("lua",crash,"job-crash")
        paused(dest,1)
        call(dest,"next")
        paused(dest,2)
        call(dest,"continue")
        wait(dest,lambda s:s["reason"]=="lua-error")
        value(dest,"locals","value","17")
        receipt=call(dest,"report")
        assert "lua-error" in (dest/receipt["file"]).read_text()
        call(dest,"continue")
        assert p.wait(timeout=8)==1
        assert call(dest,"status")["exit_code"]==1
        dest,p=start("lua",loop,"job-loop")
        paused(dest,1)
        call(dest,"continue")
        wait(dest,lambda s:s["state"]=="running")
        call(dest,"pause")
        wait(dest,lambda s:s["state"]=="paused" and s["reason"]=="interrupt")
        call(dest,"end")
        assert p.wait(timeout=8)==130
        assert call(dest,"status")["state"]=="stopped"
        dest,p=start("lua",loop,"job-cancel")
        paused(dest,1)
        p.terminate()
        assert p.wait(timeout=8)==130
        assert call(dest,"status")["state"]=="stopped" and (dest/"report.txt").exists()
        print("PASS: actual Lua breakpoint, stepping, watches, stack frames, runtime error, pause/end, private reports and cancelled process cleanup")
        if shutil.which("gdb"):
            dest,p=start("c",native,"job-c",3)
            s=wait(dest,lambda s:s["state"]=="paused",20)
            call(dest,"break",5,"total == 42")
            call(dest,"continue")
            paused(dest,5)
            value(dest,"locals","total","42")
            call(dest,"watch","total")
            value(dest,"watches","total","42")
            call(dest,"registers")
            wait(dest,lambda s:s["registers_count"]>0)
            call(dest,"threads")
            wait(dest,lambda s:s["threads_count"]>0)
            call(dest,"memory","&total")
            wait(dest,lambda s:s["memory_count"]>0)
            call(dest,"continue")
            assert p.wait(timeout=10)==0
            assert call(dest,"status")["exit_code"]==0
            evidence=(dest/"report.txt").read_text()
            assert "[Native inferior output (not MI records)]" in evidence and '*stopped,reason="exited-normally"' in evidence
            fail_native=Path(tmp)/"fail.c"
            fail_native.write_text("int main(void) {\n return 7;\n}\n")
            dest,p=start("c",fail_native,"job-native-exit",2)
            wait(dest,lambda s:s["state"]=="paused",20)
            call(dest,"continue")
            assert p.wait(timeout=10)==7
            assert call(dest,"status")["exit_code"]==7
            print("PASS: real GDB C conditional breakpoint, watch, register/thread/memory queries, separate inferior output and actual nonzero exit status")
            if shutil.which("fpc"):
                dest,p=start("pascal",pascal,"job-pascal",4)
                wait(dest,lambda s:s["state"]=="paused",20)
                call(dest,"break",6);call(dest,"continue");paused(dest,6)
                call(dest,"watch","total")
                wait(dest,lambda s:any(r["value"]=="42" for r in s["watches"]))
                call(dest,"continue");assert p.wait(timeout=10)==0
                assert call(dest,"status")["exit_code"]==0
                print("PASS: real Free Pascal GDB debug session")
            else:
                assert os.environ.get("ARDERIUS_REQUIRE_NATIVE_DEBUG")!="1","Free Pascal required"
                print("SKIP: Free Pascal not installed")
        else:
            assert os.environ.get("ARDERIUS_REQUIRE_NATIVE_DEBUG")!="1","GDB required"
            print("SKIP: GDB/Free Pascal unavailable")
    finally:
        for p in processes:
            if p.poll() is None:
                p.terminate()
                try:p.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    os.killpg(p.pid,signal.SIGKILL);p.wait()

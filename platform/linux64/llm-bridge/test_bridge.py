"""Exercise the real JSONL frontend and, in CI, its real broker and workers."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

b = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="ard-llm-") as tmp:
    t = Path(tmp)
    root = t / "root"
    session = [b / "arderius-session", "--root", root]
    subprocess.run(session + ["init"], check=True, stdout=subprocess.DEVNULL)
    subprocess.run(session + ["create", "demo"], check=True, stdout=subprocess.DEVNULL)
    w = root / "workspaces" / "demo"
    (w / "good.c").write_text('#include <stdio.h>\nint main(void){puts("bridge compiled C");return 0;}\n')
    (w / "bad.c").write_text("invalid C code")
    (w / "slow.c").write_text("#include <unistd.h>\nint main(void){sleep(20);return 0;}\n")
    (w / "debug.lua").write_text("local value=42\nprint(value)\n")
    (w / "alias.c").symlink_to("good.c")
    bridge = subprocess.Popen([b / "arderius-llm", "--root", root], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, text=True)
    counter = 0
    def raw(line):
        bridge.stdin.write(line + "\n")
        bridge.stdin.flush()
        return json.loads(bridge.stdout.readline())
    def call(method, params=None, ok=True):
        global counter
        counter += 1
        r = raw(json.dumps({"schema": 1, "id": str(counter), "method": method,
                            "params": params or {}}))
        assert r["id"] == str(counter) and r["schema"] == 1 and r["ok"] == ok, r
        return r["result"] if ok else r["error"]
    server = None
    worker = None
    try:
        cap = call("capabilities")
        assert "c-debug" in cap["job_kinds"] and "evidence.read" in cap["methods"]
        assert call("workspace.list")["workspaces"] == ["demo"]
        for line in ("{", "[]", '{"schema":1,"schema":1}', '{"schema":NaN}',
                     "x" * 70000):
            assert not raw(line)["ok"]
        assert call("capabilities")["transport"] == "jsonl-over-stdio"
        assert call("shell.exec", {"command": "echo no"}, ok=False)["code"] == "invalid_request"
        call("job.ping", {"socket": "/tmp/other"}, ok=False)
        call("job.status", {"job_id": True}, ok=False)
        call("job.submit", {"workspace": "demo", "kind": "shell", "input": "good.c"}, ok=False)
        call("job.submit", {"workspace": "demo", "kind": "c-build", "input": "good.c", "start_line": 1}, ok=False)
        call("job.submit", {"workspace": "demo", "kind": "c-build", "input": "x\u0000y"}, ok=False)
        alias = t / "alias"
        alias.symlink_to(root, target_is_directory=True)
        assert subprocess.run([b / "arderius-llm", "--root", alias], input="", text=True,
                              capture_output=True).returncode != 0
        root.chmod(0o755)
        assert subprocess.run([b / "arderius-llm", "--root", root], input="", text=True,
                              capture_output=True).returncode != 0
        root.chmod(0o700)
        print("PASS: real JSONL process, workspace listing, strict schema, malformed/oversized input recovery and private root validation")
        if "--unit" in sys.argv:
            sys.exit(0)

        base = [b / "arderius-job", "--root", root]
        server = subprocess.Popen(base + ["serve", t / "queue", "--wall", "30"])
        until = time.monotonic() + 5
        while time.monotonic() < until:
            p = subprocess.run(base + ["ping"], capture_output=True)
            if p.returncode == 0:
                break
            assert server.poll() is None
            time.sleep(.05)
        else:
            raise AssertionError("Broker not ready")
        assert call("job.ping")["ok"]
        def submit(kind, source, **extra):
            return call("job.submit", {"workspace": "demo", "kind": kind,
                                       "input": source, **extra})["jobs"][0]["id"]
        def get(job_id):
            return call("job.status", {"job_id": job_id})
        def run():
            subprocess.run(base + ["work", "--once"], check=True, timeout=20)
        def evidence(job_id, **params):
            return call("evidence.read", {"job_id": job_id, **params})
        for name in ("../good.c", "alias.c"):
            call("job.submit", {"workspace": "demo", "kind": "c-test", "input": name}, ok=False)
        a = submit("c-test", "good.c")
        assert get(a)["state"] == "queued"
        run()
        assert get(a)["state"] == "done"
        part = evidence(a, artifact="log", limit=6)
        second = evidence(a, artifact="log", offset=part["next_offset"])
        assert "bridge compiled C" in part["text"] + second["text"] and second["eof"]
        dest = root / "jobs" / get(a)["result_dir"]
        log = dest / "output.log"
        old = dest / "saved.log"
        log.rename(old)
        log.symlink_to(w / "good.c")
        call("evidence.read", {"job_id": a, "artifact": "log"}, ok=False)
        log.unlink()
        os.link(old, log)
        call("evidence.read", {"job_id": a, "artifact": "log"}, ok=False)
        log.unlink()
        old.rename(log)
        f = submit("c-build", "bad.c")
        run()
        assert get(f)["state"] == "failed" and get(f)["code"] != 0
        assert evidence(f, artifact="log")["text"]
        c = submit("c-test", "slow.c")
        call("job.cancel", {"job_id": c})
        assert get(c)["state"] == "cancelled"
        assert {a, f, c} <= {j["id"] for j in call("job.list")["jobs"]}

        # A different root in the same UID is not the configured bridge scope.
        other = t / "other"
        subprocess.run([b / "arderius-session", "--root", other, "init"], check=True)
        subprocess.run([b / "arderius-session", "--root", other, "create", "demo"], check=True)
        (other / "workspaces" / "demo" / "good.c").write_text("int main(void){return 0;}")
        alt = subprocess.check_output([b / "arderius-job", "--root", other, "--socket",
                                       root / "state" / "job.sock", "submit", "demo", "c-test", "good.c"])
        other_id = json.loads(alt)["jobs"][0]["id"]
        call("job.status", {"job_id": other_id}, ok=False)
        call("job.cancel", {"job_id": other_id}, ok=False)
        assert other_id not in {j["id"] for j in call("job.list")["jobs"]}

        j = submit("lua-debug", "debug.lua", start_line=1)
        worker = subprocess.Popen(base + ["work", "--once"])
        until = time.monotonic() + 8
        while time.monotonic() < until:
            try:
                snapshot = call("debug.status", {"job_id": j})
                if snapshot["debug"]["state"] == "paused":
                    break
            except AssertionError:
                pass
            time.sleep(.05)
        else:
            raise AssertionError("Debug session did not pause")
        call("debug.command", {"job_id": j, "action": "shell"}, ok=False)
        call("debug.command", {"job_id": j, "action": "continue", "expression": "bad"}, ok=False)
        assert call("debug.command", {"job_id": j, "action": "next"})["accepted"]
        until = time.monotonic() + 5
        while time.monotonic() < until:
            s = call("debug.status", {"job_id": j})["debug"]
            # The stop event and subsequent locals reply are independent
            # asynchronous debugger records. Wait for observed data, not
            # just the first paused snapshot.
            if (s["state"] == "paused" and s["line"] == 2
                    and any(r["name"] == "value" and r["value"] == "42" for r in s["locals"])):
                break
            time.sleep(.05)
        else:
            raise AssertionError(s)
        report = call("debug.command", {"job_id": j, "action": "report"})
        assert "value: 42" in evidence(j, artifact="report", report_name=report["file"])["text"]
        call("evidence.read", {"job_id": j, "artifact": "report", "report_name": "../output.log"}, ok=False)
        assert call("debug.command", {"job_id": j, "action": "continue"})["accepted"]
        assert worker.wait(timeout=10) == 0
        assert get(j)["state"] == "done"
        assert "Debuggee exit: 0" in evidence(j, artifact="report")["text"]
        call("debug.command", {"job_id": j, "action": "continue"}, ok=False)
        print("PASS: real bridge across C compiler/test, failed builds, queue cancellation, root scope, Lua debugger, reports, and safe evidence reads")
    finally:
        bridge.stdin.close()
        assert bridge.wait(timeout=5) == 0
        if worker is not None and worker.poll() is None:
            worker.terminate()
            worker.wait(timeout=7)
        if server is not None and server.poll() is None:
            server.terminate()
            server.wait(timeout=5)

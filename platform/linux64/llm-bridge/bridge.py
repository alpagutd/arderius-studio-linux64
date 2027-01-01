#!/usr/bin/env python3
"""Model-neutral JSON Lines adapter for the existing Linux account services."""
import argparse
import json
import os
from pathlib import Path
import pwd
import re
import stat
import subprocess
import sys

MAX_LINE = 65536
MAX_CHUNK = 32768
KINDS = (
    "c-build", "c-test", "pascal-build", "pascal-test", "lua-check", "lua-test",
    "office-pdf", "c-debug", "pascal-debug", "lua-debug",
)
ACTIONS = {
    "continue": (), "step": (), "next": (), "finish": (), "pause": (),
    "locals": (), "stack": (), "registers": (), "threads": (),
    "report": (), "end": (), "frame": ("number",), "break": ("number", "expression"),
    "watch": ("expression",), "memory": ("expression",),
}
SCHEMAS = {
    "capabilities": ((), ()),
    "workspace.list": ((), ()),
    "job.ping": ((), ()),
    "job.submit": (("workspace", "kind", "input"), ("start_line",)),
    "job.list": ((), ("before",)),
    "job.status": (("job_id",), ()),
    "job.cancel": (("job_id",), ()),
    "debug.status": (("job_id",), ()),
    "debug.command": (("job_id", "action"), ("number", "expression")),
    "evidence.read": (("job_id", "artifact"), ("offset", "limit", "report_name")),
}
ARTIFACTS = {"log": "output.log", "report": "report.txt"}


class BridgeError(Exception):
    def __init__(self, code, message, result=None):
        super().__init__(message)
        self.code = code
        self.result = result


def reject(message):
    raise BridgeError("invalid_request", message)


def integer(value, name, minimum=1, maximum=2147483647):
    if type(value) is not int or not minimum <= value <= maximum:
        reject(f"{name} must be an integer in [{minimum}, {maximum}]")
    return value


def string(value, name, maximum):
    if not isinstance(value, str) or not value:
        reject(f"{name} must be a nonempty string")
    if any(ord(ch) < 32 or ord(ch) == 127 or 0xD800 <= ord(ch) <= 0xDFFF for ch in value):
        reject(f"{name} contains invalid characters")
    if len(value.encode("utf-8")) > maximum:
        reject(f"{name} is too long")
    return value


def unique_object(pairs):
    obj = {}
    for key, value in pairs:
        if key in obj:
            reject("Duplicate JSON key")
        obj[key] = value
    return obj


def reject_constant(value):
    reject("Nonstandard JSON constant: " + value)


def parse(line):
    return json.loads(line.decode("utf-8"), object_pairs_hook=unique_object,
                      parse_constant=reject_constant)


def private_directory(path, parent=None):
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
                 dir_fd=parent)
    s = os.fstat(fd)
    if s.st_uid != os.getuid() or s.st_mode & 0o077:
        os.close(fd)
        raise BridgeError("access_denied", "Directory must be private and account-owned")
    return fd


class Bridge:
    def __init__(self, root, socket):
        self.tools = Path(__file__).absolute().parent
        self.root = os.path.realpath(root)
        # A direct symlink root is rejected before following anything.
        self.root_fd = private_directory(root)
        info = os.fstat(self.root_fd)
        resolved = os.stat(self.root)
        if (info.st_dev, info.st_ino) != (resolved.st_dev, resolved.st_ino):
            os.close(self.root_fd)
            raise BridgeError("access_denied", "Workspace root changed")
        self.socket = socket

    def close(self):
        os.close(self.root_fd)

    def call(self, tool, *args):
        argv = [str(self.tools / ("arderius-" + tool)), "--root", self.root]
        if tool == "job" and self.socket:
            argv += ["--socket", self.socket]
        try:
            p = subprocess.run(argv + [str(arg) for arg in args], capture_output=True,
                               timeout=15, check=False)
        except subprocess.TimeoutExpired:
            raise BridgeError("outcome_unknown", "Backend timed out; inspect current job/debug status before retrying")
        except OSError as exc:
            raise BridgeError("backend_unavailable", str(exc))
        try:
            data = parse(p.stdout)
        except (ValueError, UnicodeError, RecursionError, BridgeError):
            data = None
        if p.returncode != 0:
            if isinstance(data, dict):
                message = data.get("message", "Backend rejected operation")
            else:
                message = p.stderr[:4096].decode("utf-8", "replace").strip() or "Backend rejected operation"
            raise BridgeError("backend_error", message, data)
        if not isinstance(data, dict) or data.get("schema") != 1:
            raise BridgeError("backend_protocol", "Backend did not return schema-1 JSON")
        return data

    def job(self, job_id):
        data = self.call("job", "status", integer(job_id, "job_id"))
        jobs = data.get("jobs", [])
        if len(jobs) != 1 or jobs[0].get("root") != self.root:
            raise BridgeError("access_denied", "Job is outside the configured workspace root")
        return jobs[0]

    def session(self, job_id):
        job = self.job(job_id)
        if not job.get("kind", "").endswith("-debug"):
            reject("Job is not a debug session")
        return job, self.result_name(job)

    @staticmethod
    def result_name(job):
        name = job.get("result_dir", "")
        if not name:
            raise BridgeError("not_ready", "Job has not been claimed")
        if not re.fullmatch(r"job-[0-9]+-[0-9a-f]{12}", name):
            raise BridgeError("backend_protocol", "Invalid result directory from backend")
        return name

    def evidence(self, args):
        job = self.job(args["job_id"])
        artifact = string(args["artifact"], "artifact", 20)
        if artifact not in ARTIFACTS:
            reject("artifact must be log or report")
        filename = ARTIFACTS[artifact]
        if "report_name" in args:
            filename = string(args["report_name"], "report_name", 80)
            if artifact != "report" or not re.fullmatch(r"report-[0-9a-f]{16}\.txt", filename):
                reject("report_name must be a generated diagnostic report name")
        offset = integer(args.get("offset", 0), "offset", 0, 2147483647)
        limit = integer(args.get("limit", MAX_CHUNK), "limit", 1, MAX_CHUNK)
        name = self.result_name(job)
        fds = []
        try:
            fds.append(private_directory("jobs", self.root_fd))
            fds.append(private_directory(name, fds[-1]))
            fds.append(os.open(filename, os.O_RDONLY | os.O_NOFOLLOW |
                              os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=fds[-1]))
            info = os.fstat(fds[-1])
            if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid()
                    or info.st_nlink != 1 or info.st_mode & 0o077):
                raise BridgeError("access_denied", "Artifact must be a private, regular account-owned file")
            raw = os.pread(fds[-1], limit, offset)
            size = os.fstat(fds[-1]).st_size
            return {"job_id": job["id"], "artifact": artifact, "filename": filename, "offset": offset,
                    "next_offset": offset + len(raw), "size": size,
                    "eof": offset + len(raw) >= size, "text": raw.decode("utf-8", "replace"),
                    "job_state": job["state"], "log_truncated": job["log_truncated"]}
        except FileNotFoundError:
            raise BridgeError("not_ready", "Artifact is not available")
        except OSError:
            raise BridgeError("access_denied", "Cannot open private artifact")
        finally:
            for fd in reversed(fds):
                os.close(fd)

    def dispatch(self, req):
        if not isinstance(req, dict) or type(req.get("schema")) is not int or req["schema"] != 1:
            reject("Expected a schema-1 JSON object")
        if set(req) != {"schema", "id", "method", "params"}:
            reject("Expected exactly schema, id, method, params")
        string(req["id"], "id", 128)
        method = string(req["method"], "method", 64)
        if method not in SCHEMAS:
            reject("Unsupported method")
        args = req["params"]
        required, optional = SCHEMAS[method]
        if not isinstance(args, dict) or not set(required) <= set(args) <= set(required + optional):
            reject("Missing or unexpected parameters")
        if method == "capabilities":
            return {"methods": list(SCHEMAS), "job_kinds": KINDS, "debug_actions": list(ACTIONS),
                    "artifacts": list(ARTIFACTS), "max_request_bytes": MAX_LINE,
                    "max_evidence_bytes": MAX_CHUNK, "transport": "jsonl-over-stdio"}
        if method == "workspace.list":
            return self.call("session", "list")
        if method == "job.ping":
            return self.call("job", "ping")
        if method == "job.submit":
            workspace = string(args["workspace"], "workspace", 80)
            kind = string(args["kind"], "kind", 32)
            source = string(args["input"], "input", 4095)
            if kind not in KINDS:
                reject("Unsupported job kind")
            command = ["submit", workspace, kind, source]
            if "start_line" in args:
                if not kind.endswith("-debug"):
                    reject("start_line is only valid for debug jobs")
                command.append(integer(args["start_line"], "start_line"))
            return self.call("job", *command)
        if method == "job.list":
            command = ["list"]
            if "before" in args:
                command.append(integer(args["before"], "before"))
            result = self.call("job", *command)
            result["jobs"] = [j for j in result["jobs"] if j.get("root") == self.root]
            return result
        if method == "job.status":
            return self.job(args["job_id"])
        if method == "job.cancel":
            job = self.job(args["job_id"])
            return self.call("job", "cancel", job["id"])
        if method == "evidence.read":
            return self.evidence(args)
        job, name = self.session(args["job_id"])
        if method == "debug.status":
            return {"job": job, "debug": self.call("debug", name, "status")}
        action = string(args["action"], "action", 32)
        if action not in ACTIONS:
            reject("Unsupported debug action")
        # Action-specific argument schema; no generic CLI flags or raw MI.
        if set(args) - {"job_id", "action"} - set(ACTIONS[action]):
            reject("Unexpected debug action argument")
        command = [name, action]
        if action in ("frame", "break"):
            command.append(integer(args.get("number"), "number", 0 if action == "frame" else 1))
        if action in ("watch", "memory") or (action == "break" and "expression" in args):
            command.append(string(args.get("expression"), "expression", 2047))
        if job["state"] != "running":
            raise BridgeError("not_running", "Debug job is not running")
        return self.call("debug", *command)


def response(bridge, line):
    request_id = None
    try:
        if len(line) > MAX_LINE:
            reject("Request exceeds size limit")
        req = parse(line)
        if isinstance(req, dict):
            request_id = string(req.get("id"), "id", 128)
        result = bridge.dispatch(req)
        return {"schema": 1, "id": request_id, "ok": True, "result": result}
    except BridgeError as exc:
        error = {"code": exc.code, "message": str(exc)}
        if exc.result is not None:
            error["backend"] = exc.result
    except (ValueError, UnicodeError, RecursionError):
        error = {"code": "invalid_json", "message": "Invalid JSON or UTF-8"}
    return {"schema": 1, "id": request_id, "ok": False, "error": error}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=os.path.join(pwd.getpwuid(os.getuid()).pw_dir, ".arderius"))
    parser.add_argument("--socket", default=os.environ.get("ARDERIUS_JOB_SOCKET"))
    args = parser.parse_args()
    if not os.getuid() or os.getuid() != os.geteuid() or os.getgid() != os.getegid():
        parser.error("Run as an ordinary, non-setuid Linux account")
    if not os.path.isabs(args.root) or (args.socket and not os.path.isabs(args.socket)):
        parser.error("Root and socket must be absolute")
    os.umask(0o077)
    try:
        bridge = Bridge(args.root.rstrip("/") or "/", args.socket)
    except (OSError, BridgeError) as exc:
        parser.error(str(exc))
    try:
        while True:
            line = sys.stdin.buffer.readline(MAX_LINE + 1)
            if not line:
                break
            reply = response(bridge, line)
            if len(line) > MAX_LINE:
                while line and not line.endswith(b"\n"):
                    line = sys.stdin.buffer.readline(MAX_LINE + 1)
            print(json.dumps(reply, ensure_ascii=True, separators=(",", ":")), flush=True)
    finally:
        bridge.close()


if __name__ == "__main__":
    main()

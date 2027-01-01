#!/usr/bin/env bash
# Real multi-user/SSH integration on a disposable CI runner only.
# Creates two short-lived OS users and a separate loopback sshd. Never edits
# the system SSH configuration, authorized keys or running SSH service.
set -euo pipefail
BIN=$(realpath "$1")
[[ ${ARDERIUS_TEST_DISPOSABLE_SSH:-0} == 1 ]] || { echo 'Set ARDERIUS_TEST_DISPOSABLE_SSH=1 only on a disposable runner.' >&2;exit 2; }
command -v sudo >/dev/null
command -v ssh-keygen >/dev/null
[[ -x /usr/sbin/sshd ]] || { echo "Install openssh-server first" >&2;exit 2; }
W=$(mktemp -d /tmp/ard-ssh-ci.XXXXXX)
A="ardci${RANDOM}a";B="ardci${RANDOM}b"
G="ardci${RANDOM}g"
made_a=0;made_b=0;made_g=0
cleanup(){
    if [[ $made_a == 1 ]] && sudo -u "$A" test -f "$W/job-socket/pid";then
        sudo kill "$(sudo -u "$A" cat "$W/job-socket/pid")" 2>/dev/null || true
    fi
    if [[ -r "$W/sshd.pid" ]] ;then sudo kill "$(cat "$W/sshd.pid")" 2>/dev/null || true;fi
    if [[ $made_a == 1 ]];then sudo userdel -r "$A" >/dev/null 2>&1 || true;fi
    if [[ $made_b == 1 ]];then sudo userdel -r "$B" >/dev/null 2>&1 || true;fi
    if [[ $made_g == 1 ]];then sudo groupdel "$G" >/dev/null 2>&1 || true;fi
    sudo rm -rf "$W"
}
trap cleanup EXIT
chmod 755 "$W"
install -m755 "$BIN" "$W/arderius-session"
ssh-keygen -q -t ed25519 -N '' -f "$W/client"
ssh-keygen -q -t ed25519 -N '' -f "$W/host"
sudo useradd -m -s /bin/bash "$A";made_a=1
sudo useradd -m -s /bin/bash "$B";made_b=1
sudo groupadd "$G";made_g=1
sudo usermod -aG "$G" "$A"
sudo usermod -aG "$G" "$B"
for u in "$A" "$B";do
    # Unlock for public-key authentication with a random, unused secret.
    # Password and keyboard-interactive authentication are disabled below.
    sudo usermod -p "$(openssl passwd -6 "$(openssl rand -hex 32)")" "$u"
    home=$(getent passwd "$u" | cut -d: -f6)
    sudo install -d -o "$u" -g "$(id -gn "$u")" -m700 "$home/.ssh"
    sudo install -o "$u" -g "$(id -gn "$u")" -m600 "$W/client.pub" "$home/.ssh/authorized_keys"
done
port=$(python3 -c 'import socket;s=socket.socket();s.bind(("127.0.0.1",0));print(s.getsockname()[1]);s.close()')
cat > "$W/sshd.conf" <<CONF
Port $port
ListenAddress 127.0.0.1
HostKey $W/host
PidFile $W/sshd.pid
UsePAM no
PasswordAuthentication no
KbdInteractiveAuthentication no
PermitRootLogin no
PubkeyAuthentication yes
AuthorizedKeysFile .ssh/authorized_keys
AllowUsers $A $B
AllowTcpForwarding no
X11Forwarding no
PermitTunnel no
CONF
sudo install -d -m755 /run/sshd
sudo /usr/sbin/sshd -t -f "$W/sshd.conf"
sudo /usr/sbin/sshd -f "$W/sshd.conf" -E "$W/sshd.log"
printf '[127.0.0.1]:%s %s\n' "$port" "$(cat "$W/host.pub")" > "$W/known_hosts"
connect(){
    local user=$1;shift
    timeout 20s ssh -o ConnectTimeout=5 -o BatchMode=yes -o StrictHostKeyChecking=yes -o UserKnownHostsFile="$W/known_hosts" -o IdentitiesOnly=yes -i "$W/client" -p "$port" "$user@127.0.0.1" "$@"
}
connect "$A" "$W/arderius-session init" > "$W/a.json"
connect "$B" "$W/arderius-session init" > "$W/b.json"
connect "$A" "$W/arderius-session create alpha"
connect "$B" "$W/arderius-session create beta"
connect "$A" "$W/arderius-session list" > "$W/alist.json"
connect "$B" "$W/arderius-session list" > "$W/blist.json"
python3 - "$W" <<'PY'
import json,sys
from pathlib import Path
w=Path(sys.argv[1]);a=json.loads((w/"a.json").read_text());b=json.loads((w/"b.json").read_text())
assert a["uid"]!=b["uid"] and a["ssh_env"] and b["ssh_env"] and a["private"] and b["private"]
assert json.loads((w/"alist.json").read_text())["workspaces"]==["alpha"]
assert json.loads((w/"blist.json").read_text())["workspaces"]==["beta"]
PY
a_home=$(getent passwd "$A" | cut -d: -f6)
if connect "$B" "$W/arderius-session --root $a_home/.arderius list";then echo "Cross-account read was incorrectly allowed" >&2;exit 1;fi
connect "$B" "test ! -r $a_home/.arderius/workspaces/alpha"
echo "PASS: two real SSH accounts, distinct UID/workspaces, kernel-enforced cross-user access denial"

# The central repository is group-shared; workspaces stay strictly private.
remote="$W/shared.git"
sudo install -d -o "$A" -g "$G" -m2770 "$remote"
sudo -H -u "$A" git init --bare --shared=group --initial-branch=main "$remote"
for u in "$A" "$B";do
    connect "$u" "git config --global user.name $u && git config --global user.email $u@example.invalid"
    connect "$u" "git config --global --add safe.directory $remote"
done
connect "$A" "$W/arderius-session clone team $remote"
connect "$A" "git --version && stat -c '%a %u %g %n' ~/.arderius/workspaces/team/.git"
connect "$A" "printf 'return 42\\n' > ~/.arderius/workspaces/team/main.lua"
connect "$A" "$W/arderius-session git team stage main.lua"
connect "$A" "$W/arderius-session git team commit initial"
connect "$A" "$W/arderius-session git team push"
connect "$B" "$W/arderius-session clone team $remote"
connect "$B" "$W/arderius-session git team branch feature"
connect "$B" "$W/arderius-session git team switch feature"
connect "$B" "printf 'return 43\\n' > ~/.arderius/workspaces/team/main.lua"
connect "$B" "$W/arderius-session git team stage main.lua"
connect "$B" "$W/arderius-session git team commit feature"
connect "$B" "$W/arderius-session git team push"
connect "$A" "$W/arderius-session git team fetch"
connect "$A" "$W/arderius-session git team merge origin/feature"
connect "$A" "$W/arderius-session git team push"
[[ "$(connect "$A" "cat ~/.arderius/workspaces/team/main.lua")" == 'return 43' ]]
connect "$B" "test ! -r $a_home/.arderius/workspaces/team/main.lua"
echo "PASS: distinct real SSH identities collaborate via group-owned bare Git remote without reading each other's workspace"

# The same broker serves the two SSH accounts without seeing their private data.
if [[ $# -ge 2 ]];then
    install -m755 "$(realpath "$2")" "$W/arderius-job"
    sudo install -d -o "$A" -g "$G" -m2750 "$W/job-socket"
    sudo install -d -o "$A" -g "$G" -m700 "$W/job-state"
    socket="$W/job-socket/queue.sock"
    sudo -u "$A" sh -c 'echo $$ > "$1/job-socket/pid"; exec "$1/arderius-job" --socket "$2" serve "$1/job-state" --slots 1 --wall 15' sh "$W" "$socket" > "$W/queue.log" 2>&1 &
    # The CI runner is intentionally outside the socket group (directory 2750).
    # Probe as the broker account; do not relax group permissions.
    for i in {1..100};do sudo -u "$A" test -S "$socket" && break;sleep .1;done
    sudo -u "$A" test -S "$socket" || { cat "$W/queue.log";exit 1; }
    J="$W/arderius-job --socket $socket"
    connect "$A" "printf 'int main(void){return 0;}\n' > ~/.arderius/workspaces/alpha/main.c"
    connect "$B" "printf 'int main(void){return 0;}\n' > ~/.arderius/workspaces/beta/main.c"
    id_a=$(connect "$A" "$J submit alpha c-test main.c" | python3 -c 'import json,sys;print(json.load(sys.stdin)["jobs"][0]["id"])')
    if connect "$B" "$J status $id_a";then echo "Cross-user queue visibility" >&2;exit 1;fi
    if connect "$B" "$J cancel $id_a";then echo "Cross-user job cancellation" >&2;exit 1;fi
    connect "$B" "$J work --once"
    connect "$A" "$J status $id_a" | python3 -c 'import json,sys;assert json.load(sys.stdin)["jobs"][0]["state"]=="queued"'
    id_b=$(connect "$B" "$J submit beta c-test main.c" | python3 -c 'import json,sys;print(json.load(sys.stdin)["jobs"][0]["id"])')
    connect "$B" "$J work --once"
    connect "$A" "$J work --once"
    for pair in "$A:$id_a" "$B:$id_b";do
        u=${pair%:*};j=${pair#*:}
        connect "$u" "$J status $j" | python3 -c 'import json,sys;assert json.load(sys.stdin)["jobs"][0]["state"]=="done"'
    done
    connect "$B" "test ! -r $a_home/.arderius/jobs"
    echo "PASS: single broker, genuine separate SSH users, private job permissions and actual native builds"
    # Copy the actual installed debug helper and adjacent Lua runner/runtime
    # into the disposable test directory; users cannot traverse runner HOME.
    if [[ $# -ge 3 ]];then
        dbg=$(realpath "$3");tools_dir=$(dirname "$dbg")
        install -m755 "$dbg" "$W/arderius-debug"
        install -m755 "$tools_dir/arderius-lua" "$W/arderius-lua"
        if [[ -d "$tools_dir/lua-runtime" ]];then
            install -d -m755 "$W/lua-runtime"
            for lib in "$tools_dir"/lua-runtime/*.so;do install -m755 "$lib" "$W/lua-runtime/";done
        fi
        connect "$A" "printf 'local value=42\nprint(value)\n' > ~/.arderius/workspaces/alpha/debug.lua"
        id_d=$(connect "$A" "$J submit alpha lua-debug debug.lua 1" | python3 -c 'import json,sys;print(json.load(sys.stdin)["jobs"][0]["id"])')
        connect "$A" "$J work --once" &
        debug_worker=$!
        result=""
        for i in {1..40};do
            result=$(connect "$A" "$J status $id_d" | python3 -c 'import json,sys;print(json.load(sys.stdin)["jobs"][0]["result_dir"])')
            if [[ -n "$result" ]] && connect "$A" "$W/arderius-debug $result status" 2>/dev/null | python3 -c 'import json,sys;assert json.load(sys.stdin)["state"]=="paused"' 2>/dev/null;then break;fi
            sleep .1
        done
        [[ -n "$result" ]]
        connect "$A" "$W/arderius-debug $result status" | python3 -c 'import json,sys;assert json.load(sys.stdin)["state"]=="paused"'
        if connect "$B" "$W/arderius-debug --root $a_home/.arderius $result status";then echo "Cross-user debugger access" >&2;exit 1;fi
        if connect "$B" "$W/arderius-debug --root $a_home/.arderius $result continue";then echo "Cross-user debugger control" >&2;exit 1;fi
        connect "$A" "$W/arderius-debug $result continue"
        wait "$debug_worker"
        connect "$A" "$J status $id_d" | python3 -c 'import json,sys;assert json.load(sys.stdin)["jobs"][0]["state"]=="done"'
        connect "$A" "test -s ~/.arderius/jobs/$result/report.txt"
        echo "PASS: actual Lua debugger across SSH, private state, denial of cross-user status/control, and completed diagnostic report"
    fi
    # The JSONL bridge uses the same authenticated account and queue.
    if [[ $# -ge 4 ]];then
        install -m755 "$(realpath "$4")" "$W/arderius-llm"
        request=$(printf '{"schema":1,"id":"ssh","method":"job.status","params":{"job_id":%s}}' "$id_a")
        connect "$A" "printf '%s\n' '$request' | $W/arderius-llm --socket $socket" |
            python3 -c 'import json,sys;r=json.load(sys.stdin);assert r["ok"] and r["result"]["state"]=="done"'
        connect "$B" "printf '%s\n' '$request' | $W/arderius-llm --socket $socket" |
            python3 -c 'import json,sys;r=json.load(sys.stdin);assert not r["ok"]'
        request=$(printf '{"schema":1,"id":"ssh-log","method":"evidence.read","params":{"job_id":%s,"artifact":"log"}}' "$id_a")
        connect "$A" "printf '%s\n' '$request' | $W/arderius-llm --socket $socket" |
            python3 -c 'import json,sys;r=json.load(sys.stdin);assert r["ok"] and r["result"]["job_state"]=="done"'
        connect "$B" "printf '%s\n' '$request' | $W/arderius-llm --socket $socket" |
            python3 -c 'import json,sys;r=json.load(sys.stdin);assert not r["ok"]'
        echo "PASS: real JSONL LLM Bridge via SSH, owner status/evidence and cross-account denial"
    fi
fi

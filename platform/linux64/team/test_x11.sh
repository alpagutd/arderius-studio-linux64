#!/usr/bin/env bash
# Real native X11 launcher smoke. Git UI dispatch is also tested in
# test_ide_menu.c using actual repositories and the native menu event path.
set -euo pipefail
B=$(dirname "$(realpath "$1")")
W=$(mktemp -d)
pid=
cleanup(){
    if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi
    rm -rf "$W"
}
trap cleanup EXIT
S="$B/arderius-session"
"$S" --root "$W/private" init
git init --bare --initial-branch=main "$W/shared.git"
"$S" --root "$W/private" clone project "$W/shared.git"
"$S" --root "$W/private" enter-x11 project > "$W/ide.log" 2>&1 & pid=$!
title="Arderius IDE Linux64 Preview"
win=
for i in {1..100};do
    win=$(xdotool search --onlyvisible --name "$title" 2>/dev/null|head -1||true)
    [[ -z "$win" ]] || break
    if ! kill -0 "$pid" 2>/dev/null;then cat "$W/ide.log";exit 1;fi
    sleep .1
done
[[ -n "$win" ]] || { cat "$W/ide.log";exit 1; }
[[ "$(readlink "/proc/$pid/cwd")" == "$W/private/workspaces/project" ]]
tr '\0' '\n' < "/proc/$pid/environ" | grep -Fx "ARDERIUS_WORKSPACE=$W/private/workspaces/project"
tr '\0' '\n' < "/proc/$pid/environ" | grep -Fx "TMPDIR=$W/private/state"
"$B/test-x11" --close "$title"
for i in {1..100};do
    if ! kill -0 "$pid" 2>/dev/null;then wait "$pid";pid=;break;fi
    sleep .1
done
[[ -z "$pid" ]] || { echo "IDE did not exit normally";exit 1; }
echo "PASS: native X11 IDE launched from the same personal clone and private session state"

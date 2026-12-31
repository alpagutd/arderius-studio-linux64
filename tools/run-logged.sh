#!/usr/bin/env bash
# Deterministic compact output, with the original log preserved for diagnosis.
set -u
if (( $# < 2 )); then echo "Usage: bash $0 LOG COMMAND [ARGS...]" >&2; exit 2; fi
log=$1; shift
mkdir -p "$(dirname "$log")" || exit 2
"$@" >"$log" 2>&1
rc=$?
printf 'Exit: %s | Lines: %s | Log: %s\n' "$rc" "$(wc -l < "$log")" "$log"
awk '/^PASS:|^FAIL:|^ERROR:|^=====/{print}' "$log" | tail -30
if (( rc != 0 )); then
  echo '--- error context ---'
  tail -60 "$log"
fi
exit "$rc"

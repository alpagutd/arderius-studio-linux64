#!/usr/bin/env bash
# Shared unprivileged Linux64 job queue and real Office headless export.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
B=${ARDERIUS_LINUX_BUILD:-"$ROOT/build/linux64"}
S="$ROOT/studio-preview/media-workspace-next"
IDE="$ROOT/studio-preview/0.01/ide/src"
CC=${CC:-gcc}
mkdir -p "$B"
B=$(cd "$B" && pwd)
flags=(-std=c11 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation)
"$CC" "${flags[@]}" -DARTSQL_HOST -DARTSQL_DYNAMIC -I"$IDE/sql" "$HERE"/jobs/{main,common,broker,worker}.c "$IDE/sql/engine.c" -ldl -o "$B/arderius-job"
office_flags=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation -DAR_HOST_TEST -DARD_LINUX_TYPOGRAPHY -DARD_LINUX_MATH -I"$HERE" -I"$S/core" -I"$S/app")
sources=("$S"/core/{fileio,story,sheet,chart,geometry,raster,flow,render,pdf}.c "$S"/app/{document,page,pagefile,render_page,export}.c "$HERE"/{typography,sheet_lapack}.c)
"$CC" "${office_flags[@]}" "$HERE/jobs/office_job.c" "${sources[@]}" -ldl -lm -o "$B/arderius-office-job"
echo "Job Server: $B/arderius-job"
echo "Office PDF worker: $B/arderius-office-job"
if [[ "${1:-}" == --test || "${1:-}" == --test-core ]];then
    ARDERIUS_LINUX_BUILD="$B" bash "$HERE/debug-build.sh" --test
else
    ARDERIUS_LINUX_BUILD="$B" bash "$HERE/debug-build.sh"
fi
if [[ "${1:-}" == --test || "${1:-}" == --test-core ]];then
    "$CC" "${office_flags[@]}" "$HERE/jobs/test_office_fixture.c" "${sources[@]}" -ldl -lm -o "$B/test-job-office-fixture"
    "$CC" "${flags[@]}" -DARTSQL_HOST -DARTSQL_DYNAMIC -I"$IDE/sql" "$HERE"/jobs/{test_core,common}.c "$IDE/sql/engine.c" -ldl -o "$B/test-job-core"
    python3 "$HERE/jobs/test_jobs.py" "$B" --core
    if [[ "${1:-}" == --test ]];then python3 "$HERE/jobs/test_jobs.py" "$B";fi
fi

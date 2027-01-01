# Shared opt-in SDK setup; caller sets B and CXX.
for tool in cmake git "$CXX"; do
    command -v "$tool" >/dev/null || { echo "Missing Tvision build tool: $tool" >&2;exit 1; }
done
pkg-config --exists ncursesw || { echo "Install ncurses wide-character development headers (ncurses / libncurses-dev)." >&2;exit 1; }
# Reproducible upstream version. A local checkout may be supplied, but its
# actual commit must match, and it must not carry tracked modifications.
rev=a098e9a7b97254bb9f7a36f7b2b4e697561ba27a
TV=${ARDERIUS_TVISION_SOURCE:-"$B/tvision-sdk/source"}
if [[ ! -d "$TV/.git" ]]; then
    if [[ -n "${ARDERIUS_TVISION_SOURCE:-}" || -e "$TV" ]];then echo "Expected a clean Magiblot Tvision git checkout: $TV" >&2;exit 1;fi
    mkdir -p "$(dirname "$TV")"
    tmp=$(mktemp -d "$(dirname "$TV")/checkout.XXXXXX")
    trap 'rm -rf "$tmp"' EXIT
    git -C "$tmp" init -q
    git -C "$tmp" fetch --depth=1 https://github.com/magiblot/tvision.git "$rev"
    git -C "$tmp" checkout -q --detach FETCH_HEAD
    mv "$tmp" "$TV"
    trap - EXIT
fi
TV=$(cd "$TV" && pwd)
[[ "$(git -C "$TV" rev-parse HEAD)" == "$rev" && -z "$(git -C "$TV" status --porcelain --untracked-files=no)" ]] || { echo "Expected clean Tvision revision $rev" >&2;exit 1; }
cmake -S "$TV" -B "$B/tvision-sdk/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER="$CXX" -DTV_BUILD_EXAMPLES=OFF -DTV_BUILD_TESTS=OFF -DTV_BUILD_USING_GPM=OFF -DTV_REDUCE_APP_SIZE=ON
cmake --build "$B/tvision-sdk/build" --target tvision --parallel "${ARDERIUS_BUILD_JOBS:-2}"
read -r -a curses_libs <<< "$(pkg-config --libs ncursesw)"

# Shared Linux Lua SDK. Source this with B, CC set; exports LUAFLAGS and LUALIB.
lua_series=${ARDERIUS_LUA_SERIES:-5.5}
LUAFLAGS=(); LUALIB=()
case "$lua_series" in 5.5) lua_num=505;; 5.4) lua_num=504;; *) echo "Unsupported Lua series: $lua_series" >&2; return 1;; esac
lua_pkg=
if [[ -z "${ARDERIUS_LUA_SOURCE:-}" ]]; then
    for candidate in "lua$lua_series" "lua-$lua_series" lua; do
        if pkg-config --exists "$candidate" && [[ "$(pkg-config --modversion "$candidate")" == "$lua_series".* ]]; then lua_pkg=$candidate; break; fi
    done
fi
if [[ -n "$lua_pkg" ]]; then
    read -r -a LUAFLAGS <<< "$(pkg-config --cflags "$lua_pkg")"
    read -r -a LUALIB <<< "$(pkg-config --libs "$lua_pkg")"
else
    lua_src=${ARDERIUS_LUA_SOURCE:-}
    if [[ -z "$lua_src" ]]; then
        if [[ "$lua_series" != 5.5 ]]; then echo "Install Lua 5.4 development package or specify ARDERIUS_LUA_SOURCE" >&2; return 1; fi
        lua_cache="$B/lua-sdk"; mkdir -p "$lua_cache"
        lua_tar="$lua_cache/lua-5.5.1.tar.gz"
        lua_hash=1c4b4068d67061f2a2231ad2b5422e77acea1487ea9890f6320af614f4373dce
        if ! printf '%s  %s\n' "$lua_hash" "$lua_tar" | sha256sum -c --status; then
            curl -fL --retry 2 https://www.lua.org/ftp/lua-5.5.1.tar.gz -o "$lua_tar.part"
            printf '%s  %s\n' "$lua_hash" "$lua_tar.part" | sha256sum -c
            mv "$lua_tar.part" "$lua_tar"
        fi
        if [[ ! -f "$lua_cache/lua-5.5.1/src/lua.h" ]]; then tar -xzf "$lua_tar" -C "$lua_cache"; fi
        lua_src="$lua_cache/lua-5.5.1/src"
    fi
    lua_src=$(cd "$lua_src" && pwd)
    printf '#include "lua.h"\n#if LUA_VERSION_NUM != %s\n#error Wrong Lua version\n#endif\n' "$lua_num" | "$CC" -I"$lua_src" -x c -E - >/dev/null || { echo "Lua source series mismatch" >&2; return 1; }
    mkdir -p "$B/lua-runtime"
    lua_soname="libardlua${lua_num}.so"
    lua_sources=()
    for f in "$lua_src"/l*.c; do case "${f##*/}" in lua.c|luac.c|ltests.c) continue;; esac; lua_sources+=("$f"); done
    lua_stamp=$( { printf '%s\n' "$CC" "$lua_src"; "$CC" --version; sha256sum "${lua_sources[@]}" "$lua_src"/*.h; } | sha256sum )
    if [[ ! -f "$B/lua-runtime/$lua_soname" || "$(cat "$B/lua-runtime/$lua_soname.stamp" 2>/dev/null || true)" != "$lua_stamp" ]]; then
        "$CC" -std=c99 -O2 -DLUA_USE_LINUX -fPIC -shared -Wl,-soname,"$lua_soname" "${lua_sources[@]}" -lm -ldl -o "$B/lua-runtime/$lua_soname.tmp"
        mv "$B/lua-runtime/$lua_soname.tmp" "$B/lua-runtime/$lua_soname"
        printf '%s\n' "$lua_stamp" > "$B/lua-runtime/$lua_soname.stamp"
    fi
    LUAFLAGS=(-I"$lua_src")
    LUALIB=(-L"$B/lua-runtime" '-Wl,-rpath,$ORIGIN/lua-runtime' "-l:$lua_soname")
fi
echo "Arderius Lua SDK: $lua_series ${lua_pkg:-shared local runtime}"

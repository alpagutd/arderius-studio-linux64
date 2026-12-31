"""Exercise the generated C program with deterministic mocked Kolibri events.
The native SDK and OS are still needed for real GUI verification.
"""
from pathlib import Path
import subprocess
import sys
import tempfile
import re
import ctypes
import ctypes.util

output = Path(sys.argv[1]).resolve()
source = (output / "events.c").read_text()
source = "#include <stdio.h>\n" + re.sub(
    r"static void rad_user_(\w+)\(unsigned sender, int value\)\s*\{([^}]+)\}",
    lambda m: m.group(0).replace(
        "/* User event code */",
        f'printf("{m.group(1)} %u %d\\n", sender, value);'
    ), source
)
with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    (root / "kolibrios").mkdir()
    (root / "kolibrios/syscall.h").write_text(r'''
#ifndef KOLIBRIOS_SYSCALL_H
#define KOLIBRIOS_SYSCALL_H
enum {SF_CREATE_WINDOW=0,SF_GET_KEY=2,SF_DRAW_TEXT=4,SF_WAIT_EVENT=10,
      SF_REDRAW=12,SF_DRAW_RECT=13,SF_GET_BUTTON=17,SF_SET_EVENTS_MASK=40};
enum {SSF_BEGIN_DRAW=1,SSF_END_DRAW=2};
static int step;
static inline unsigned long _ksys0(unsigned long a) {
    static const unsigned long events[] = {6,2,6,3};
    if (a == SF_WAIT_EVENT) return events[step++];
    if (a == SF_GET_KEY) return (30UL<<16) | (97UL<<8);
    if (a == SF_GET_BUTTON) return 256;
    return 0;
}
static inline unsigned long _ksys1(unsigned long a, unsigned long b) {
    if (a == 48) return 24;
    if (a == 37 && b == 3) return 256;
    if (a == 37 && b == 1)
        return step == 1 ? (20UL<<16)|40 : (200UL<<16)|70;
    return 0;
}
static inline unsigned long _ksys(unsigned long a, ...) {(void)a;return 0;}
#define _ksys4 _ksys
#define _ksys5 _ksys
#endif
''')
    (root / "test.c").write_text(source)
    subprocess.run(["gcc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-I"+str(root), str(root/"test.c"), "-o", str(root/"test")], check=True)
    actual = subprocess.check_output([str(root/"test")], text=True, timeout=5).splitlines()
    expected = [
        "FormCreate 0 0", "ButtonFocus 100 0", "ButtonClick 100 0",
        "ButtonKey 100 7777", "ButtonBlur 100 0",
        "ButtonClick 0 0", "FormClose 0 0"
    ]
    assert actual == expected, (actual, expected)
    print("PASS: generated C lifecycle, click, focus, keyboard and close dispatch")

# Lua may not be installed on the development host. Test when a shared
# Lua 5.4 interpreter is available; the target IDE embeds Lua separately.
name = ctypes.util.find_library("lua5.4")
if not name:
    print("SKIP: host Lua 5.4 shared library not present")
else:
    lua = ctypes.CDLL(name)
    lua.luaL_newstate.restype = ctypes.c_void_p
    for fn in ("luaL_openlibs", "lua_close"):
        getattr(lua, fn).argtypes = [ctypes.c_void_p]
        getattr(lua, fn).restype = None
    lua.luaL_loadstring.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
    lua.lua_pcallk.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int,
                              ctypes.c_int, ctypes.c_ssize_t, ctypes.c_void_p]
    L = lua.luaL_newstate()
    assert L
    try:
        lua.luaL_openlibs(L)
        code = (output / "events.lua").read_text()
        code = code.replace("return form", """
assert(form.dispatch(0,"OnCreate"))
assert(form.dispatch(100,"OnClick"))
assert(form.dispatch(100,"OnKeyDown", 7777))
assert(form.dispatch(100,"OnFocus"))
assert(not form.dispatch(500,"OnClick"))
assert(not form.dispatch(100,"OnChange"))
return form
""")
        assert lua.luaL_loadstring(L, code.encode()) == 0
        assert lua.lua_pcallk(L, 0, 1, 0, 0, None) == 0
        print("PASS: generated Lua event dispatch (host Lua 5.4)")
    finally:
        lua.lua_close(L)

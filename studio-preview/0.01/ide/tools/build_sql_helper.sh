#!/usr/bin/env bash
set -euo pipefail
src="$(cd "$(dirname "$0")/../src/sql" && pwd)"
out="$1"
mkdir -p "$out"
for unit in helper_boot rpc_service; do
 gcc -m32 -march=i586 -Os -ffreestanding -fno-builtin -fno-stack-protector -fno-pie -fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -Wall -Wextra -Werror -c "$src/$unit.c" -o "$out/$unit.o"
done
as --32 "$src/helper_start.S" -o "$out/helper_start.o"
ld -m elf_i386 -T "$src/helper.ld" -o "$out/helper.elf" "$out/helper_start.o" "$out/helper_boot.o" "$out/rpc_service.o"
objcopy -O binary "$out/helper.elf" "$out/sql-helper.kex"
python3 - "$out/sql-helper.kex" <<'PY'
import struct,sys
d=open(sys.argv[1],'rb').read()
magic,ver,start,end,mem,stack,cmd,path,zero,imp,impend,main=struct.unpack_from('<8s11I',d)
assert magic==b'MENUET02' and ver==1 and end==len(d)
assert 52<=start<end<mem and stack==mem and end<=cmd<path<mem and imp<impend<=end and 52<=main<end
lookup,t1,t2,name,iat=struct.unpack_from('<5I',d,imp)
assert 52<=lookup<end and 52<=name<end and 52<=iat<end
assert d[imp+20:imp+40]==bytes(20)
assert b'sqlite3_open_v2\0' in d and b'sqlite3_libversion\0' in d
print('PASS: native 32-bit MENUET02 helper, PE import descriptors, size:',len(d))
PY

/* Run against the actual Office/Media fileio.c in a fresh test directory. */
#include "sourcefile.h"
#include "fileio.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int fail_commit;
int ar_test_fault(unsigned op, const char *path, const void *data)
{
    (void)data;
    if (fail_commit && op == 10 && !strcmp(path, "main.pas.new")) {
        fail_commit = 0;
        return 11;
    }
    return 0;
}

static void equal(const char *path, const char *expected)
{
    char *s = sourcefile_read(path, 65536);
    assert(s && !strcmp(s, expected));
    free(s);
}

int main(void)
{
    const char *pas = "program Inventory;\r\nbegin\r  writeln(42);\nend.";
    const char *normalized = "program Inventory;\nbegin\n  writeln(42);\nend.";
    assert(sourcefile_write("main.pas", pas, strlen(pas), 0) == 1);
    equal("main.pas", normalized);
    assert(sourcefile_write("main.pas", "new", 3, 0) == -1);
    equal("main.pas", normalized);
    assert(!sourcefile_read("main.pas", strlen(pas)));
    assert(sourcefile_write("main.pas", "new", 3, 1) == 1);
    equal("main.pas", "new");
    equal("main.pas.bak.1", normalized);
    assert(sourcefile_write("main.pas", "again", 5, 1) == 1);
    equal("main.pas.bak.2", "new");
    equal("main.pas.bak.1", normalized);
    fail_commit = 1;
    assert(sourcefile_write("main.pas", "recovery", 8, 1) == 0);
    assert(!fail_commit);
    equal("main.pas", "again");
    equal("main.pas.new", "recovery");
    assert(sourcefile_write("main.pas", "over", 4, 1) == -1);
    equal("main.pas.new", "recovery");
    assert(sourcefile_write("empty.lua", "", 0, 0) == 1);
    equal("empty.lua", "");
    FILE *binary = fopen("binary.c", "wb");
    assert(binary && fwrite("a\0b", 1, 3, binary) == 3 && !fclose(binary));
    assert(!sourcefile_read("binary.c", 100));
    assert(sourcefile_write("bad.c", "a\0b", 3, 0) == 0);
    assert(!ar_fs_exists("bad.c"));
    assert(!mkdir("folder.c", 0700));
    assert(!sourcefile_read("folder.c", 100));
    assert(sourcefile_write("folder.c", "x", 1, 1) == 0);
    assert(sourcefile_write("empty.lua", "print(42)", 9, 1) == 1);
    equal("empty.lua", "print(42)");
    equal("empty.lua.bak.1", "");
    char large[20001]; memset(large, 'x', 20000); large[20000] = 0;
    assert(sourcefile_write("large.c", large, 20000, 0) == 1);
    equal("large.c", large);
    puts("PASS: shared Office/IDE file storage, backups, rollback/recovery, binary/size guards, CRLF and multi-block source");
    return 0;
}

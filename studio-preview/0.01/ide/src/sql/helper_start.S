/* KolibriOS MENUET02 legacy application header and import table. */
.section .header,"a"
.ascii "MENUET02"
.long 1, _start, __file_end, __mem_end, __mem_end
.long command_line, program_path, 0
.long import_table, import_end, ard_service_main
.section .text,"ax"
.globl _start
_start:
    movl $68,%eax
    movl $11,%ebx
    int $0x40
    movl $68,%eax
    movl $12,%ebx
    movl $2097152,%ecx
    int $0x40
    testl %eax,%eax
    jz 1f
    addl %eax,%ecx
    movl %eax,%fs:8
    movl %ecx,%fs:12
    movl %ecx,%esp
    subl $1024,%esp
    movl $9,%eax
    movl %esp,%ebx
    movl $-1,%ecx
    int $0x40
    movl 30(%ebx),%eax
    movl %eax,%fs:0
    addl $1024,%esp
    cld
    call ard_boot
1:  movl $-1,%eax
    int $0x40
    jmp 1b
.globl sqlite3_open_v2
sqlite3_open_v2: jmp *iat_open_v2
.globl sqlite3_close
sqlite3_close: jmp *iat_close
.globl sqlite3_exec
sqlite3_exec: jmp *iat_exec
.globl sqlite3_prepare_v2
sqlite3_prepare_v2: jmp *iat_prepare_v2
.globl sqlite3_bind_int
sqlite3_bind_int: jmp *iat_bind_int
.globl sqlite3_bind_text
sqlite3_bind_text: jmp *iat_bind_text
.globl sqlite3_step
sqlite3_step: jmp *iat_step
.globl sqlite3_column_int
sqlite3_column_int: jmp *iat_column_int
.globl sqlite3_column_text
sqlite3_column_text: jmp *iat_column_text
.globl sqlite3_column_bytes
sqlite3_column_bytes: jmp *iat_column_bytes
.globl sqlite3_column_count
sqlite3_column_count: jmp *iat_column_count
.globl sqlite3_finalize
sqlite3_finalize: jmp *iat_finalize
.globl sqlite3_errmsg
sqlite3_errmsg: jmp *iat_errmsg
.globl sqlite3_libversion
sqlite3_libversion: jmp *iat_libversion
.section .data,"aw"
.balign 4
import_table:
.long lookup_table,0,0,sql_import_name,iat_table
.long 0,0,0,0,0
import_end:
lookup_table:
.long hint_open_v2
.long hint_close
.long hint_exec
.long hint_prepare_v2
.long hint_bind_int
.long hint_bind_text
.long hint_step
.long hint_column_int
.long hint_column_text
.long hint_column_bytes
.long hint_column_count
.long hint_finalize
.long hint_errmsg
.long hint_libversion
.long 0
iat_table:
iat_open_v2: .long hint_open_v2
iat_close: .long hint_close
iat_exec: .long hint_exec
iat_prepare_v2: .long hint_prepare_v2
iat_bind_int: .long hint_bind_int
iat_bind_text: .long hint_bind_text
iat_step: .long hint_step
iat_column_int: .long hint_column_int
iat_column_text: .long hint_column_text
iat_column_bytes: .long hint_column_bytes
iat_column_count: .long hint_column_count
iat_finalize: .long hint_finalize
iat_errmsg: .long hint_errmsg
iat_libversion: .long hint_libversion
.long 0
.balign 2
hint_open_v2: .short 0
.asciz "sqlite3_open_v2"
.balign 2
hint_close: .short 0
.asciz "sqlite3_close"
.balign 2
hint_exec: .short 0
.asciz "sqlite3_exec"
.balign 2
hint_prepare_v2: .short 0
.asciz "sqlite3_prepare_v2"
.balign 2
hint_bind_int: .short 0
.asciz "sqlite3_bind_int"
.balign 2
hint_bind_text: .short 0
.asciz "sqlite3_bind_text"
.balign 2
hint_step: .short 0
.asciz "sqlite3_step"
.balign 2
hint_column_int: .short 0
.asciz "sqlite3_column_int"
.balign 2
hint_column_text: .short 0
.asciz "sqlite3_column_text"
.balign 2
hint_column_bytes: .short 0
.asciz "sqlite3_column_bytes"
.balign 2
hint_column_count: .short 0
.asciz "sqlite3_column_count"
.balign 2
hint_finalize: .short 0
.asciz "sqlite3_finalize"
.balign 2
hint_errmsg: .short 0
.asciz "sqlite3_errmsg"
.balign 2
hint_libversion: .short 0
.asciz "sqlite3_libversion"
.globl sql_import_name
sql_import_name: .space 1024
.section .bss,"aw",@nobits
.balign 16
.globl command_line
command_line: .space 1024
.globl program_path
program_path: .space 4096
.section .note.GNU-stack,"",@progbits

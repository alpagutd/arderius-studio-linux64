OUTPUT_FORMAT(elf32-i386)
ENTRY(_start)
SECTIONS {
 . = 0;
 .header : { KEEP(*(.header)) }
 .text : { *(.text .text.*) }
 .rodata : { *(.rodata .rodata.*) }
 .data : { *(.data .data.*) }
 __file_end = .;
 .bss (NOLOAD) : { *(.bss .bss.* COMMON) . = ALIGN(16); }
 . = . + 65536;
 __mem_end = .;
 /DISCARD/ : { *(.comment .note* .eh_frame* .got* .rel*) }
}

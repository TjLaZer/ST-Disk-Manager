OUTPUT_FORMAT("elf32-m68k") OUTPUT_ARCH(m68k) ENTRY(_start)
SECTIONS { . = 0; .text : { *start.o(.text) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); } .data : { *(.data .data.*) . = ALIGN(4); } .bss : { *(.bss .bss.*) *(COMMON) . = ALIGN(4); bend = .; } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }

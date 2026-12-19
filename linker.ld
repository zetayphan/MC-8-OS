OUTPUT_FORMAT(elf32-i386)
ENTRY(offline_entry)
PHDRS { text PT_LOAD FLAGS(5); rodata PT_LOAD FLAGS(4); data PT_LOAD FLAGS(6); }
SECTIONS {
 . = 0x200000;
 __text_start = .;
 .text : { KEEP(*(.text.entry)) *(.text .text.*) } :text
 . = ALIGN(0x1000);
 .rodata : { *(.rodata .rodata.*) } :rodata
 . = ALIGN(0x1000);
 __ro_end = .;
 .limine_requests_start : { KEEP(*(.limine_requests_start)) } :data
 .limine_requests : { KEEP(*(.limine_requests)) } :data
 .limine_requests_end : { KEEP(*(.limine_requests_end)) } :data
 .data : { *(.data .data.*) } :data
 .bss : { *(.bss .bss.* COMMON) } :data
 ASSERT(. <= 0x300000, "kernel overlaps page tables")
}

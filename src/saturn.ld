OUTPUT_FORMAT("elf32-sh")
ENTRY(_start)
SECTIONS {
  . = 0x06004000;
  .text : { *(.start) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
  .bss : { . = ALIGN(4); __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; }
  .assets : { *(.assets) }              /* last, so that the program can be shared without it */
  /DISCARD/ : { *(.comment) *(.eh_frame) }
}

SECTIONS {
  . = FXROM_ADDR;
  .text : { *(.head) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); }
  .got : { *(.got.plt) *(.got) }      /* (one section, .got.plt first: libgcc's 64-bit division looks its table up from its start) */
  .data : { *(.data .data.*) }
  .bss : { *(.bss .bss.* COMMON) }
  ASSERT(SIZEOF(.data) + SIZEOF(.bss) == 0, "the engine has writable variables")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.gnu*) }
}

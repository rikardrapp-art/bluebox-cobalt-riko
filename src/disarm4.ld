/* Auto Disarm (M4, disarm_m4.c): zero flash in the tail of the cue icon M4
 * cave (0x0809C000, under 0x700 used), below track edits (0x0809E000). */
MEMORY { CAVE (rx) : ORIGIN = 0x0809DC00, LENGTH = 0x400 }
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

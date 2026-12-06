/* Auto Disarm (M4, disarm_m4.c): zero flash after the EDIT loop button code
 * (loop4, 0x0809A800..0x0809B800) and below the cue icon M4 payload
 * (0x0809C000). */
MEMORY { CAVE (rx) : ORIGIN = 0x0809B800, LENGTH = 0x800 }
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

/* Track edits (M4, clip_m4.c): zero flash after the cue icon M4 payload
 * (0x0809C000, under 0x2000 used) and below 0x080A0000. */
MEMORY { CAVE (rx) : ORIGIN = 0x0809E000, LENGTH = 0x2000 }
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

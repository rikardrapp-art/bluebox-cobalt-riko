/* Make WAV (M4, wav_m4.c): zero flash in the cue icon M4 cave (0x0809C000,
 * under 0x700 used, now 0x1000), before Auto Disarm (0x0809DC00). */
MEMORY { CAVE (rx) : ORIGIN = 0x0809D000, LENGTH = 0xC00 }
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

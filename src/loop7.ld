/* Transport loop (M7, loop_m7.c): zero flash after the M7 cue code
 * (0x08098000, ~1.4 KB) and below the cue icon M4 payload (0x0809C000).
 * build.sh checks that the cue code stays below 0x0809A000. */
MEMORY { CAVE (rx) : ORIGIN = 0x0809A000, LENGTH = 0x800 }  /* 0x0809A800: loop4 (EDIT column, M4) */
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

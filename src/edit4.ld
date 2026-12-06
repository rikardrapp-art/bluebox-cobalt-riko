/* EDIT page (M4, edit_page_m4.c): zero flash after
 * the M7 loop code (0x0809A000..0x0809A800) and below the cue icon M4
 * payload (0x0809C000); Auto Disarm from 0x0809BC00. */
MEMORY { CAVE (rx) : ORIGIN = 0x0809A800, LENGTH = 0x1400 }
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

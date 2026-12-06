/* FX duck engine (M7, duck_engine_m7.c): in the zero flash below the DJ EQ
 * M4 payload (0x0808A0D0-0x0808C000 is unused in stock; the patcher checks). */
MEMORY { CAVE (rx) : ORIGIN = 0x0808A100, LENGTH = 0x1F00 }
SECTIONS {
  .cave : { *(.text .text.* .rodata .rodata.*) } > CAVE
  /DISCARD/ : { *(.data .data.* .bss .bss.* COMMON .ARM.exidx* .comment) }
}

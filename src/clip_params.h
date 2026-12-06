/* EDIT page 2 track edits (CLIP.md): CUT and PASTE on one track, kept as a
 * list of operations in the project, applied when stock builds a track's
 * play list. Shared by clip_m4.c (payload clip4) and edit_page_m4.c. */
#ifndef BLUEBOX_CLIP_PARAMS_H
#define BLUEBOX_CLIP_PARAMS_H
#include <stdint.h>
/* 15 operations, three transport-set settings each (ids 0x86..0xb2: no
 * definitions and no use in stock or Cobalt; 0xe0.. would hit the stock
 * transport entries 0xf7 / 0xf8): positions in units of 15 ticks (1/64 note) in bits
 * 0..25, the rest in bits 26..29:
 *   w0: IN   | kind << 26   (1 CUT, 2 PASTE; 0: empty, the list ends)
 *   w1: OUT  | track << 26  (the track edited)
 *   w2: AT   | source << 26 (PASTE: where it goes, the track copied) */
#define CLIP_OPS     15u
#define CLIP_ID0     0x86u
#define CLIP_UNIT    15
#define CLIP_POS     0x03ffffffu
#define CLIP_CUT     1u
#define CLIP_PASTE   2u
#define CLIP_TRACKS  12u
/* The copy buffer (COPY), kept by the EDIT page. */
struct clip_copy {uint32_t valid,track;int64_t in,out;};
/* What the EDIT page buttons ask (clip_button). */
enum {CLIP_B_COPY,CLIP_B_CUT,CLIP_B_PASTE,CLIP_B_UNDO,CLIP_B_COUNT};
#endif

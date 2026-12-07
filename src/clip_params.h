/* EDIT page 2 track edits (CLIP.md): CUT and PASTE on one track, kept as a
 * list of operations in a file in the project folder and applied when
 * stock builds a track's play list. Shared by clip_m4.c (payload clip4) and
 * edit_page_m4.c (payload edit4). */
#ifndef BLUEBOX_CLIP_PARAMS_H
#define BLUEBOX_CLIP_PARAMS_H
#include <stdint.h>
#define CLIP_CUT     1u
#define CLIP_PASTE   2u
#define CLIP_TRACKS  12u
#define CLIP_MAX     512u            /* operations per project */
#define CLIP_MAGIC   0x44454242u     /* "BBED" */
#define CLIP_FILE    "edits.bin"
/* One operation, in ticks. CUT: silence over in..out on track. PASTE: what
 * track src sounded like between in and out (its layers below prio), at
 * at. prio places it among the takes: (take number + 1) * 1024 for a take; an
 * operation sits under the next take recorded after it. */
struct clip_op {uint8_t kind,track,src,pad;int32_t in,out,at,prio;};
/* What an edited track plays, for the timeline (filled when the track is
 * built; view_n CLIP_STOCK: not edited, the stock picture is right). */
#define CLIP_VIEW  64u
#define CLIP_STOCK 0xffffu
struct clip_piece {int32_t start,end;};
/* RAM copy of the project's list (SDRAM, allocated with the EDIT page):
 * project is the folder the list belongs to. File: magic, count, ops. */
struct clip_store {uint32_t magic,n;char project[64];uint16_t view_n[CLIP_TRACKS];
    struct clip_piece view[CLIP_TRACKS][CLIP_VIEW];struct clip_op op[CLIP_MAX];};
/* The copy buffer (COPY), kept by the EDIT page. */
struct clip_copy {uint32_t valid,track;int64_t in,out;};
/* Clip fields of a take (asset set, type 6), saved in assets.xml:
 * CLIP_ID_OFS, "trackofs": where in its file the take starts playing, in
 * ticks (0: the start, as stock);
 * CLIP_ID_LOOP, "trackloop": bits 0..29 the loop length in ticks (0: plays
 * through), bit 30 set for a clip that points into a file it shares (drawn
 * in its own colour). Takes with the same file name share the file. */
#define CLIP_ID_OFS   0x86u
#define CLIP_ID_LOOP  0x87u
#define CLIP_LOOP_LEN 0x3fffffffu
#define CLIP_POINTER  0x40000000u
/* What the EDIT page buttons ask (clip_button). */
enum {CLIP_B_COPY,CLIP_B_CUT,CLIP_B_PASTE,CLIP_B_UNDO,CLIP_B_COUNT};
/* The EDIT page's state follows its buttons in one arena block, whose
 * address is LOOP_LINE->ui_button (loop_params.h). */
#define EDIT_BUTTONS 11u
#define EDIT_BUTTON_BYTES 160u
/* zoom: timeline level (0 = the whole song, as stock); turn_*: knob
 * acceleration (last event in ms, direction, speed in raw units per ms). */
struct edit_state {uint32_t page;char play_title[32];struct clip_copy copy;struct clip_store *store;
    uint32_t zoom,turn_last;int32_t turn_dir;float turn_rate;};
#endif

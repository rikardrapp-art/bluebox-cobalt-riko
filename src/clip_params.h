/* Pointer clips (POINTER_CLIPS.md): takes that play a part of a file, and
 * the EDIT page 2 edits on them. Shared by clip_m4.c (payload clip4) and
 * edit_page_m4.c (payload edit4). */
#ifndef BLUEBOX_CLIP_PARAMS_H
#define BLUEBOX_CLIP_PARAMS_H
#include <stdint.h>
#define CLIP_TRACKS  12u
#define CLIP_MAGIC   0x50494c43u     /* "CLIP" */
/* The clipboard (COPY, CUT): what the track played between IN and OUT, as
 * pieces of files; at is from the start of the copied range. A piece from a
 * looping clip that starts on a lap keeps the loop (loop > 0). */
#define CLIP_BOARD 32u
struct clip_piece {int32_t at,len,ofs,loop;uint16_t name,pad;};
/* UNDO: the takes an edit changed, as they were before it (group = the
 * edit). name CLIP_NONE: the take did not exist (the edit made it). */
#define CLIP_UNDO  256u
#define CLIP_NONE  0xffffu
struct clip_undo {uint16_t asset,name;uint32_t group;int32_t track,start,end,take,play,ofs,loop;};
/* File names the clipboard and UNDO need (a cut take loses its own). */
#define CLIP_NAMES 32u
#define CLIP_NAME  128u
/* RAM only (SDRAM, allocated with the EDIT page); cleared when another
 * project is loaded. The takes themselves are saved by stock (assets.xml). */
struct clip_store {uint32_t magic;char project[64];
    uint32_t board_n,group,undo_n,names_n,touched;     /* touched: tracks to build again */
    /* B page highlight: its view and page, the last check (ms) and the take
     * heard on each track then (CLIP_NONE: none) */
    uint32_t b_view,b_page,b_last;uint16_t b_heard[CLIP_TRACKS];
    uint32_t k_asset,k_knob,k_time;                   /* B page knob turns: one UNDO */
    uint32_t b_rep;                                   /* B page REP buttons (-, value, +), 0: not made */
    uint32_t wav_buf;                                 /* Make WAV: two files and a copy buffer, 0: not made */
    struct clip_piece board[CLIP_BOARD];struct clip_undo undo[CLIP_UNDO];
    char names[CLIP_NAMES][CLIP_NAME];};
/* Unused since the pointer clips (kept so the EDIT page layout stays). */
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

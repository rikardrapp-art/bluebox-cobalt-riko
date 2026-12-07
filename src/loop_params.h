#ifndef BLUEBOX_LOOP_PARAMS_H
#define BLUEBOX_LOOP_PARAMS_H
/* Transport loop (LOOP.md): the loop plays between PUNCH IN and PUNCH OUT
 * (transport ids 0x184/0x185, M7 T+0x168/T+0x170, ticks) when Loop is On.
 * One setting in the transport set, so it saves with the project like the
 * punch enables. Id free in stock and Cobalt (tools/duck_free_ids.py), inside
 * the transport's own id range 0x17c..0x19b (the M7 node ignores it). */
#include <stdint.h>
#define LOOP_ID_ON   0x17du   /* Off / On */
#define SNAP_ID      0x180u   /* EDIT page 2 snap: Bar, 1/4, 1/8, 1/16, Off */
#define SNAP_COUNT   5u
#define SORT_ID      0x18au   /* B page list order: Take (by file), Time (by start) */
/* M4 -> M7: the M4 main loop copies Loop On here when it changes; the M7
 * transport step reads it. Backup-SRAM line 0xee0 (free in stock and Cobalt:
 * Freeze controls end at 0xee0, the CPU meter starts at 0xf00). Written only
 * by the M4 (no D-cache); the M7 invalidates before reading.
 * ui_button: M4-only, the EDIT page buttons (edit_page_m4.c); spare[1] the
 * EDIT view (timeline_m4.h), M4-only too. */
#define LOOP_BAR 3840          /* ticks per 4/4 bar, as the stock EDIT counts */
/* jump_to / jump_from: a marker jump while playing (MARKERS.md). jump_to =
 * target bar + 1 (0: none), jump_from = the bar it was asked in; the M7 jumps
 * when the play position leaves that bar, the M4 clears the request once the
 * position is in another bar or the transport stops. */
struct loop_line {uint32_t magic;uint32_t on;uint32_t seq;uint32_t ui_button;uint32_t jump_to;uint32_t jump_from;uint32_t spare[2];};
#define LOOP_LINE ((volatile struct loop_line *)0x38800ee0u)
#define LOOP_MAGIC 0x4c4f4f51u   /* "LOOQ": punch-point layout */
#ifdef __cplusplus
static_assert(sizeof(struct loop_line)==32,"loop line fills the 0xee0 line");
#else
_Static_assert(sizeof(struct loop_line)==32,"loop line fills the 0xee0 line");
#endif
/* M4: the transport set, one of the session's three sets at +0xe48 whose
 * type method answers 8 (as the transport setter 0x08125440 finds it). */
static inline void *loop_transport_set(void) {
    uint8_t *set=(uint8_t *)0x300173d0u+0xe48;
    for(unsigned k=0;k<3u;k++,set+=16) {
        uint32_t vt=*(uint32_t *)set;
        if(vt<0x08000000u || vt>=0x08200000u)return 0;
        if((*(unsigned (**)(void *))vt)(set)==8u)return set;
    }
    return 0;
}
#endif

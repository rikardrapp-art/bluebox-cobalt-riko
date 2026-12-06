#ifndef BLUEBOX_LOOP_PARAMS_H
#define BLUEBOX_LOOP_PARAMS_H
/* Transport loop (LOOP.md): three settings in the transport set, so they save
 * with the project like PLAY FROM / PUNCH. Ids free in stock and Cobalt
 * (tools/duck_free_ids.py), inside the transport's own id range 0x17c..0x19b. */
#include <stdint.h>
#define LOOP_ID_ON   0x17du   /* Off / On */
#define LOOP_ID_FROM 0x17eu   /* bar, 1-based: loop starts at its first beat */
#define LOOP_ID_TO   0x17fu   /* bar, 1-based: loop ends where this bar starts */
#define LOOP_BAR_MIN 1
#define LOOP_BAR_MAX 999
#define LOOP_FROM_DEFAULT 1
#define LOOP_TO_DEFAULT 5     /* four bars */
/* Positions are transport ticks, 960 per quarter note; EDIT counts 4/4. */
#define LOOP_TICKS_PER_BAR 3840
/* M4 -> M7: the M4 main loop copies the three settings here when they change;
 * the M7 transport step reads them. Backup-SRAM line 0xee0 (free in stock and
 * Cobalt: Freeze controls end at 0xee0, the CPU meter starts at 0xf00).
 * Written only by the M4 (no D-cache); the M7 invalidates before reading. */
/* ui_group/ui_mode/ui_knobs: M4-only state of the EDIT LOOP column (loop_edit_m4.c);
 * the M7 never reads them. */
struct loop_line {uint32_t magic;uint32_t on;int32_t from_bar,to_bar;uint32_t seq;uint32_t ui_group,ui_mode,ui_knobs;};
#define LOOP_LINE ((volatile struct loop_line *)0x38800ee0u)
#define LOOP_MAGIC 0x4c4f4f50u   /* "LOOP" */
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
static inline int64_t loop_bar_ticks(int32_t bar){return (int64_t)(bar-1)*LOOP_TICKS_PER_BAR;}
#endif

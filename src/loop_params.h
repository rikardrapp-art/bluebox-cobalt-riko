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
struct loop_line {uint32_t magic;uint32_t on;int32_t from_bar,to_bar;uint32_t seq;uint32_t pad[3];};
#define LOOP_LINE ((volatile struct loop_line *)0x38800ee0u)
#define LOOP_MAGIC 0x4c4f4f50u   /* "LOOP" */
#ifdef __cplusplus
static_assert(sizeof(struct loop_line)==32,"loop line fills the 0xee0 line");
#else
_Static_assert(sizeof(struct loop_line)==32,"loop line fills the 0xee0 line");
#endif
static inline int64_t loop_bar_ticks(int32_t bar){return (int64_t)(bar-1)*LOOP_TICKS_PER_BAR;}
#endif

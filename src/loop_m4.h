/* Transport loop, M4 part (LOOP.md). Included by pc_m4.c (PC map payload).
 * - loop_defs: the Loop definition (label, Off/On, project XML key).
 * - loop_set_defaults: chained on the transport set's last stock default
 *   (Clk Out R, 0x081209ce), so new and old projects get Loop Off.
 * - loop_sync: from the main loop; copies Loop On to the backup-SRAM line
 *   the M7 reads (loop_params.h) when it changes, and ends a marker jump
 *   request once it is done. */
#include "loop_params.h"
#include "markers_params.h"
typedef void (*loop_enum_fn)(void *,unsigned,const char *,const char *const *,unsigned,const char *);
void clip_defs(void *table);        /* clip fields (clip4, POINTER_CLIPS.md), --defsym */
void clip_tick(void);               /* B page highlight (clip4), --defsym */
void disarm_tick(void);             /* punch take end (disarm4), --defsym */
static void loop_defs(void *table) {
    clip_defs(table);
    static const char *const off_on[2]={"Off","On"};
    ((loop_enum_fn)0x08134c39u)(table,LOOP_ID_ON,"Loop:",off_on,2,"transloopen");
    /* Markers (MARKERS.md): two per setting, never shown in a list */
    typedef void (*def_fn)(void *,unsigned,unsigned,const char *,int,int,const char *);
    for(unsigned k=0;k<MARKERS_MAX/2u;k++)
        ((def_fn)0x08134c8du)(table,markers_ids[k],1,"Markers:",0,0x3fffffff,markers_keys[k]);
    static const char *const snap[SNAP_COUNT]={"Bar","1/4","1/8","1/16","Off"};
    ((loop_enum_fn)0x08134c39u)(table,SNAP_ID,"Snap:",snap,SNAP_COUNT,"transsnap");
    static const char *const sort[2]={"Take","Time"};
    ((loop_enum_fn)0x08134c39u)(table,SORT_ID,"Sort:",sort,2,"transsort");
}
void loop_set_defaults(void *set,unsigned id,int value) {
    void (*add)(void *,unsigned,int)=(void (*)(void *,unsigned,int))0x0812028fu;
    add(set,id,value);
    add(set,LOOP_ID_ON,0);
    for(unsigned k=0;k<MARKERS_MAX/2u;k++)add(set,markers_ids[k],0); /* no markers */
    add(set,SNAP_ID,0);                                              /* Bar */
    add(set,SORT_ID,0);                                              /* Take */
}
static void loop_sync(void) {
    void *set=loop_transport_set();
    if(!set)return;
    int (*get)(void *,unsigned)=(int (*)(void *,unsigned))0x08120235u;
    uint32_t on=get(set,LOOP_ID_ON)?1u:0u;
    volatile struct loop_line *l=LOOP_LINE;
    /* a marker jump request ends once the position left its bar (the M7
     * jumps there) or the transport stopped */
    if(l->jump_to) {
        uint8_t *session=(uint8_t *)0x300173d0u;
        uint8_t *e=*(uint8_t **)0x3000a894u;
        int64_t pos=session[0x7408] && e ? *(volatile int64_t *)(e+0x78b0u) : -1;
        if(pos<0 || (uint32_t)((int32_t)pos/LOOP_BAR)!=l->jump_from)l->jump_to=0;
    }
    if(l->magic==LOOP_MAGIC && l->on==on)return;
    l->magic=0;
    l->on=on;l->seq++;
    l->magic=LOOP_MAGIC;
}

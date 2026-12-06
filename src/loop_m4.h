/* Transport loop, M4 part (LOOP.md). Included by pc_m4.c (PC map payload).
 * - loop_defs: the Loop definition (label, Off/On, project XML key).
 * - loop_set_defaults: chained on the transport set's last stock default
 *   (Clk Out R, 0x081209ce), so new and old projects get Loop Off.
 * - loop_sync: from the main loop; copies Loop On to the backup-SRAM line
 *   the M7 reads (loop_params.h) when it changes. */
#include "loop_params.h"
#include "markers_params.h"
typedef void (*loop_enum_fn)(void *,unsigned,const char *,const char *const *,unsigned,const char *);
static void loop_defs(void *table) {
    static const char *const off_on[2]={"Off","On"};
    ((loop_enum_fn)0x08134c39u)(table,LOOP_ID_ON,"Loop:",off_on,2,"transloopen");
    /* Markers (MARKERS.md): two per setting, never shown in a list */
    typedef void (*def_fn)(void *,unsigned,unsigned,const char *,int,int,const char *);
    for(unsigned k=0;k<MARKERS_MAX/2u;k++)
        ((def_fn)0x08134c8du)(table,markers_ids[k],1,"Markers:",0,0x3fffffff,markers_keys[k]);
}
void loop_set_defaults(void *set,unsigned id,int value) {
    void (*add)(void *,unsigned,int)=(void (*)(void *,unsigned,int))0x0812028fu;
    add(set,id,value);
    add(set,LOOP_ID_ON,0);
    for(unsigned k=0;k<MARKERS_MAX/2u;k++)add(set,markers_ids[k],0); /* no markers */
}
static void loop_sync(void) {
    void *set=loop_transport_set();
    if(!set)return;
    int (*get)(void *,unsigned)=(int (*)(void *,unsigned))0x08120235u;
    uint32_t on=get(set,LOOP_ID_ON)?1u:0u;
    volatile struct loop_line *l=LOOP_LINE;
    if(l->magic==LOOP_MAGIC && l->on==on)return;
    l->magic=0;
    l->on=on;l->seq++;
    l->magic=LOOP_MAGIC;
}

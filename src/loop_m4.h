/* Transport loop, M4 part (LOOP.md). Included by pc_m4.c (PC map payload).
 * - loop_defs: the three definitions (label, range, project XML key).
 * - loop_set_defaults: chained on the transport set's last stock default
 *   (Clk Out R, 0x081209ce), so new and old projects get Loop Off, bars 1..5.
 * - loop_sync: from the main loop; copies the transport set's three values
 *   to the backup-SRAM line the M7 reads (loop_params.h) when they change. */
#include "loop_params.h"
#define LOOP_SESSION ((uint8_t *)0x300173d0u)
typedef void (*loop_def_fn)(void *,unsigned,unsigned,const char *,int,int,const char *);
typedef void (*loop_enum_fn)(void *,unsigned,const char *,const char *const *,unsigned,const char *);
static void loop_defs(void *table) {
    static const char *const off_on[2]={"Off","On"};
    ((loop_enum_fn)0x08134c39u)(table,LOOP_ID_ON,"Loop:",off_on,2,"transloopen");
    ((loop_def_fn)0x08134c8du)(table,LOOP_ID_FROM,1,"Loop From:",LOOP_BAR_MIN,LOOP_BAR_MAX,"transloopfrom");
    ((loop_def_fn)0x08134c8du)(table,LOOP_ID_TO,1,"Loop To:",LOOP_BAR_MIN,LOOP_BAR_MAX,"transloopto");
}
void loop_set_defaults(void *set,unsigned id,int value) {
    void (*add)(void *,unsigned,int)=(void (*)(void *,unsigned,int))0x0812028fu;
    add(set,id,value);
    add(set,LOOP_ID_ON,0);
    add(set,LOOP_ID_FROM,LOOP_FROM_DEFAULT);
    add(set,LOOP_ID_TO,LOOP_TO_DEFAULT);
}
/* The transport set: one of the session's three sets at +0xe48 whose type
 * method answers 8 (as the transport setter 0x08125440 finds it). */
static void *loop_transport_set(void) {
    uint8_t *set=LOOP_SESSION+0xe48;
    for(unsigned k=0;k<3u;k++,set+=16) {
        uint32_t vt=*(uint32_t *)set;
        if(vt<0x08000000u || vt>=0x08200000u)return 0;
        if((*(unsigned (**)(void *))vt)(set)==8u)return set;
    }
    return 0;
}
static void loop_sync(void) {
    void *set=loop_transport_set();
    if(!set)return;
    int (*get)(void *,unsigned)=(int (*)(void *,unsigned))0x08120235u;
    uint32_t on=get(set,LOOP_ID_ON)?1u:0u;
    int32_t from=get(set,LOOP_ID_FROM),to=get(set,LOOP_ID_TO);
    volatile struct loop_line *l=LOOP_LINE;
    if(l->magic==LOOP_MAGIC && l->on==on && l->from_bar==from && l->to_bar==to)return;
    l->magic=0;
    l->on=on;l->from_bar=from;l->to_bar=to;l->seq++;
    l->magic=LOOP_MAGIC;
}

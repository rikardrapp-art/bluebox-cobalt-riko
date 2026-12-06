/* Markers, M4 logic (MARKERS.md). Included by edit_page_m4.c.
 *
 * Positions are ticks (960 per quarter). Markers sit on beats. The play
 * position is the engine's while it plays (as the stock reader 0x08121fc4
 * picks it) and the stored cursor otherwise. */
#ifndef BLUEBOX_MARKERS_M4_H
#define BLUEBOX_MARKERS_M4_H
#include <stdint.h>
#include "loop_params.h"
#include "markers_params.h"
#define MK_SESSION ((uint8_t *)0x300173d0u)
#define MK_GET ((int (*)(void *,unsigned))0x08120235u)
#define MK_PUT ((void (*)(void *,unsigned,int))0x08120265u)
#define MK_BAR (4*MARKERS_BEAT)

/* beats[i] = beat of marker i, -1 when empty; returns the count. */
static unsigned markers_read(int32_t beats[MARKERS_MAX]) {
    void *set=loop_transport_set();
    unsigned n=0;
    for(unsigned k=0;k<MARKERS_MAX/2u;k++) {
        uint32_t v=set ? (uint32_t)MK_GET(set,markers_ids[k]) : 0u;
        for(unsigned h=0;h<2u;h++) {
            uint32_t f=(v>>(15u*h))&MARKERS_FIELD;
            beats[2u*k+h]=f ? (int32_t)f-1 : -1;
            if(f)n++;
        }
    }
    return n;
}
static void markers_write(const int32_t beats[MARKERS_MAX]) {
    void *set=loop_transport_set();
    if(!set)return;
    for(unsigned k=0;k<MARKERS_MAX/2u;k++) {
        uint32_t v=0;
        for(unsigned h=0;h<2u;h++) {
            int32_t b=beats[2u*k+h];
            if(b>=0 && b<(int32_t)MARKERS_FIELD-1)v|=(uint32_t)(b+1)<<(15u*h);
        }
        MK_PUT(set,markers_ids[k],(int)v);
    }
    MK_SESSION[0x73a1]=1;                       /* project changed */
}

/* The position the user hears: the engine's while playing, else the cursor
 * (session+0x73e0). */
static int64_t markers_position(void) {
    if(MK_SESSION[0x7408]) {
        uint8_t *e=*(uint8_t **)0x3000a894u;
        return *(volatile int64_t *)(e+0x78b0u);
    }
    return *(int64_t *)(MK_SESSION+0x73e0u);
}

/* MARK: a marker on the nearest bar (the transport page stays on whole bars
 * for gear on MIDI clock); one already there is removed. Stored as beats, so
 * finer markers can come later. */
static void markers_toggle(int64_t at) {
    int32_t beats[MARKERS_MAX];
    markers_read(beats);
    int32_t a=at<0 ? 0 : at>0x3fffffff ? 0x3fffffff : (int32_t)at;   /* ticks fit 32 bits */
    int32_t beat=(a+MK_BAR/2)/MK_BAR*4;
    for(unsigned i=0;i<MARKERS_MAX;i++)
        if(beats[i]==beat){beats[i]=-1;markers_write(beats);return;}
    for(unsigned i=0;i<MARKERS_MAX;i++)
        if(beats[i]<0){beats[i]=beat;markers_write(beats);return;}
}

/* The nearest marker after (dir > 0) or before (dir < 0) a position, in
 * ticks; -1 if none. */
static int64_t markers_next(int64_t from,int dir) {
    int32_t beats[MARKERS_MAX];
    markers_read(beats);
    int64_t best=-1;
    for(unsigned i=0;i<MARKERS_MAX;i++) {
        if(beats[i]<0)continue;
        int64_t t=(int64_t)beats[i]*MARKERS_BEAT;
        if(dir>0 ? t>from && (best<0 || t<best) : t<from && t>best)best=t;
    }
    return best;
}

/* One knob step for IN / OUT on the transport page: the next whole bar. */
static int64_t markers_step(int64_t from,int dir) {
    int32_t f=from<0 ? 0 : from>0x3fffffff ? 0x3fffffff : (int32_t)from;
    return dir>0 ? (int64_t)(f/MK_BAR+1)*MK_BAR : (f>0 ? (int64_t)((f-1)/MK_BAR)*MK_BAR : 0);
}

/* Snap grid in ticks for SNAP's value (Bar, 1/4, 1/8, 1/16); 0 = Off. */
static int32_t markers_grid(unsigned snap) {
    static const int32_t grid[SNAP_COUNT]={MK_BAR,MARKERS_BEAT,MARKERS_BEAT/2,MARKERS_BEAT/4,0};
    return snap<SNAP_COUNT ? grid[snap] : MK_BAR;
}
/* Off moves 1/64 note (15 ticks) per knob step, without a grid. */
#define MK_FINE 15
/* One knob step on page 2: the next grid line (or a fine step with Off). */
static int64_t markers_snap_step(int64_t from,int dir,unsigned snap) {
    int32_t f=from<0 ? 0 : from>0x3fffffff ? 0x3fffffff : (int32_t)from;
    int32_t g=markers_grid(snap);
    if(!g)return dir>0 ? (int64_t)f+MK_FINE : (f>MK_FINE ? (int64_t)f-MK_FINE : 0);
    return dir>0 ? (int64_t)(f/g+1)*g : (f>0 ? (int64_t)((f-1)/g)*g : 0);
}
/* The nearest whole bar (LOOP / PUNCH stay on bars for gear on MIDI clock). */
static int64_t markers_round_bar(int64_t at) {
    int32_t a=at<0 ? 0 : at>0x3fffffff ? 0x3fffffff : (int32_t)at;
    return (int64_t)((a+MK_BAR/2)/MK_BAR)*MK_BAR;
}
#endif

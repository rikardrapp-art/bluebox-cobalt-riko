/* Transport loop, EDIT screen (LOOP.md, L2). Own M4 payload (src/loop4.ld,
 * 0x0809A800).
 *
 * A fourth column LOOP after PLAY FROM / PUNCH IN / PUNCH OUT:
 * - its value shows "From-To" (bars); a tap switches LOOP mode on and off;
 * - its button On is Loop On/Off.
 * In LOOP mode the PUNCH IN / PUNCH OUT columns read LOOP FROM / LOOP TO:
 * the same knobs (encoders 2 and 3) set the loop in whole bars, shown as
 * the stock position text, and their Enable buttons are Loop On/Off. A tap
 * on their values does nothing (no punch editor). Tap LOOP again: back to
 * PUNCH, untouched.
 *
 * Stock EDIT view (built by 0x08130bbc into the UI root at +0x126000, exactly
 * 0x4538 bytes): three column groups of 516 bytes at +0x3188/+0x338c/+0x3590
 * (0x08130b20): title label +0x34, value button +0xc4 (event id +0xd8),
 * Enable button +0x164 (event id +0x178). The fourth group is allocated once
 * from the permanent arena when the view is built. Layout 0x08130e24 places
 * three 96 px columns in 290 px; this places four 73 px apart after it.
 *
 * Values live in the transport set (loop_params.h): saved with the project;
 * the PC map main loop sends them to the M7 (loop_sync). A change marks the
 * project changed (session +0x73a1, as the stock transport setter does). */
#include <stdint.h>
#include "loop_params.h"
#define SESSION ((uint8_t *)0x300173d0u)
#define DIRTY (SESSION[0x73a1])
#define GROUP_BYTES 516u
#define G_TITLE 0x34u
#define G_VALUE 0xc4u
#define G_ENABLE 0x164u
#define G_VALUE_ID 0xd8u
#define G_ENABLE_ID 0x178u
#define V_BUSY 0x4537u          /* stock: ignore buttons and knobs while set */
#define EV_BUTTON 2u
#define EV_KNOB 50u
/* Button event ids: the stock column buttons are 0x170..0x175. */
#define EV_LOOP_MODE 0x177u
#define EV_LOOP_ON   0x178u
/* Raw knob units per bar: the stock EDIT knob models step 400 (builder,
 * view +0x40/+0x60/+0x80; model 0x0813b694). Remainders per knob are kept in
 * ui_knobs (two int16), so LOOP FROM/TO turn like PUNCH. */
#define KNOB_STEP 400
#define STOCK_BUILD   ((void *(*)(uint8_t *))0x08130bbdu)
#define STOCK_LAYOUT  ((void (*)(uint8_t *))0x08130e25u)
#define STOCK_EVENT   ((int (*)(uint8_t *,const uint8_t *))0x0813041du)
#define STOCK_NOTIFY  ((int (*)(uint8_t *,const uint8_t *))0x08130ed9u)
#define STOCK_REFRESH ((void (*)(uint8_t *))0x081305cdu)
#define ALLOC         ((uint8_t *(*)(unsigned,unsigned))0x08103129u)
#define GROUP_CTOR    ((void (*)(uint8_t *))0x08130b21u)
#define ADD_CHILD     ((void (*)(uint8_t *,uint8_t *))0x0813a345u)
#define GROUP_RECT    ((void (*)(uint8_t *,const int *))0x08130da5u)
#define LABEL_TEXT    ((void (*)(uint8_t *,const char *))0x0813fe4bu)
#define BUTTON_TEXT   ((void (*)(uint8_t *,const char *))0x0813820du)
#define BUTTON_STATE  ((void (*)(uint8_t *,unsigned))0x08138221u)
#define TICK_TEXT     ((void (*)(uint8_t *,const int64_t *,char *))0x081302a9u)
#define SET_GET       ((int (*)(void *,unsigned))0x08120235u)
#define SET_PUT       ((void (*)(void *,unsigned,int))0x08120265u)
static const uint16_t columns[3]={0x3188u,0x338cu,0x3590u};
#define LOOP_UI LOOP_LINE

static uint8_t *loop_group(void){return (uint8_t *)LOOP_UI->ui_group;}

static char *put_int(char *p,int v) {
    char tmp[12];unsigned n=0,u=v<0?0u:(unsigned)v;
    do tmp[n++]=(char)('0'+u%10u); while(u/=10u);
    while(n)*p++=tmp[--n];
    return p;
}

/* Text and states; with punch=1 the stock refresh first puts PUNCH back. */
static void loop_edit_show(uint8_t *view,int punch) {
    uint8_t *g=loop_group();void *set=loop_transport_set();
    if(!g || !set)return;
    if(punch)STOCK_REFRESH(view);
    unsigned mode=LOOP_UI->ui_mode!=0;
    unsigned on=SET_GET(set,LOOP_ID_ON)!=0;
    int from=SET_GET(set,LOOP_ID_FROM),to=SET_GET(set,LOOP_ID_TO);
    char text[48],*p=put_int(text,from);
    *p++='-';p=put_int(p,to);*p=0;
    BUTTON_TEXT(g+G_VALUE,text);
    BUTTON_STATE(g+G_VALUE,mode);
    BUTTON_STATE(g+G_ENABLE,on);
    LABEL_TEXT(view+columns[1]+G_TITLE,mode?"LOOP FROM":"PUNCH IN");
    LABEL_TEXT(view+columns[2]+G_TITLE,mode?"LOOP TO":"PUNCH OUT");
    if(!mode)return;
    for(unsigned k=1;k<3u;k++) {
        int64_t tick=loop_bar_ticks(k==1u?from:to);
        char buf[128];buf[0]=0;
        TICK_TEXT(view,&tick,buf);
        BUTTON_TEXT(view+columns[k]+G_VALUE,buf);
        BUTTON_STATE(view+columns[k]+G_ENABLE,on);
    }
}

void *loop_edit_build(uint8_t *view) {
    LOOP_UI->ui_group=0;LOOP_UI->ui_mode=0;LOOP_UI->ui_knobs=0;
    STOCK_BUILD(view);
    uint8_t *g=ALLOC(GROUP_BYTES,1);
    if(!g)return view;
    for(unsigned i=0;i<GROUP_BYTES;i++)g[i]=0;
    GROUP_CTOR(g);
    ADD_CHILD(view,g);
    g[0x88]=8;g[0x85]=2;                       /* title style, as the builder */
    for(unsigned k=0;k<3u;k++)BUTTON_TEXT(view+columns[k]+G_ENABLE,"On");
    LABEL_TEXT(g+G_TITLE,"LOOP");
    BUTTON_TEXT(g+G_VALUE,"1-5");
    *(uint32_t *)(g+G_VALUE_ID)=EV_LOOP_MODE;
    BUTTON_TEXT(g+G_ENABLE,"On");
    *(uint32_t *)(g+G_ENABLE_ID)=EV_LOOP_ON;
    LOOP_UI->ui_group=(uint32_t)g;
    return view;
}

/* Four columns 73 px apart in 290: the stock three 72 px wide, LOOP the
 * last 71. Buttons use the stock font, 12 px a character: all four buttons
 * read "On" ("Enable" would fill 72 px edge to edge); the LOOP value fits 5
 * characters ("17-33"), longer ranges are cut by the stock text draw.
 * Titles use the 6 px font ("LOOP FROM" is 54 px). */
#define COLUMN_STEP 73
void loop_edit_layout(uint8_t *view) {
    STOCK_LAYOUT(view);
    uint8_t *g=loop_group();
    if(!g)return;
    int x=*(int *)(view+4),y=*(int *)(view+8);
    for(unsigned k=0;k<4u;k++) {
        int rect[4]={x+COLUMN_STEP*(int)k,y,k<3u?COLUMN_STEP-1:290-COLUMN_STEP*3,144};
        GROUP_RECT(k<3u?view+columns[k]:g,rect);
    }
}

static void loop_toggle_on(uint8_t *view) {
    void *set=loop_transport_set();
    if(!set)return;
    SET_PUT(set,LOOP_ID_ON,SET_GET(set,LOOP_ID_ON)?0:1);
    DIRTY=1;
    loop_edit_show(view,0);
}

/* Vtable slot 12 (0x0814b9fc): button events. */
int loop_edit_event(uint8_t *view,const uint8_t *ev) {
    if(loop_group() && *(const uint16_t *)ev==EV_BUTTON && !view[V_BUSY]) {
        unsigned id=*(const uint16_t *)(ev+12),mode=LOOP_UI->ui_mode!=0;
        if(id==EV_LOOP_MODE){LOOP_UI->ui_mode=!mode;LOOP_UI->ui_knobs=0;loop_edit_show(view,1);return 0;}
        if(id==EV_LOOP_ON || (mode && (id==0x174u || id==0x175u))){loop_toggle_on(view);return 0;}
        if(mode && (id==0x171u || id==0x172u))return 0;
    }
    return STOCK_EVENT(view,ev);
}

/* Vtable slot 13 (0x0814ba00): knobs and refresh notifications. */
int loop_edit_notify(uint8_t *view,const uint8_t *ev) {
    unsigned type=*(const uint16_t *)ev;
    if(type==EV_KNOB && LOOP_UI->ui_mode && loop_group() && !view[V_BUSY]) {
        int knob=*(const int16_t *)(ev+12),delta=*(const int16_t *)(ev+16);
        void *set=loop_transport_set();
        if(set && (knob==2 || knob==3)) {
            uint32_t acc=LOOP_UI->ui_knobs;
            unsigned shift=knob==2?0u:16u;
            int raw=(int16_t)(uint16_t)(acc>>shift)+delta;
            int steps=raw/KNOB_STEP;
            raw-=steps*KNOB_STEP;
            LOOP_UI->ui_knobs=(acc&~(0xffffu<<shift))|((uint32_t)(uint16_t)raw<<shift);
            if(!steps)return 0;
            delta=steps;
            int from=SET_GET(set,LOOP_ID_FROM),to=SET_GET(set,LOOP_ID_TO);
            if(knob==2) {
                from+=delta;
                if(from<LOOP_BAR_MIN)from=LOOP_BAR_MIN;
                if(from>LOOP_BAR_MAX-1)from=LOOP_BAR_MAX-1;
                if(to<=from)to=from+1;
            } else {
                to+=delta;
                if(to>LOOP_BAR_MAX)to=LOOP_BAR_MAX;
                if(to<=from)to=from+1;
            }
            SET_PUT(set,LOOP_ID_FROM,from);SET_PUT(set,LOOP_ID_TO,to);
            DIRTY=1;
            loop_edit_show(view,0);
            return 0;
        }
    }
    int r=STOCK_NOTIFY(view,ev);
    if(type==107u || type==108u || type==212u)loop_edit_show(view,0);
    return r;
}

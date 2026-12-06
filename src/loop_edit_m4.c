/* Transport loop, EDIT screen (LOOP.md). Own M4 payload (src/loop4.ld,
 * 0x0809A800).
 *
 * The loop plays between PUNCH IN and PUNCH OUT, so its button sits with
 * them: one wide LOOP button under the two punch columns, whose Enable
 * buttons take the upper half of their place. The stock three columns keep
 * their widths. LOOP lights while Loop is On; a tap toggles it.
 *
 * Stock EDIT view (built by 0x08130bbc into the UI root at +0x126000, exactly
 * 0x4538 bytes, no room left): three column groups at +0x3188/+0x338c/
 * +0x3590 (0x08130b20), each with its Enable button at +0x164. The LOOP
 * button (160 bytes, 0x08138154) is allocated once from the permanent arena
 * when the view is built. Layout 0x08130e24 places the columns; this then
 * splits the punch Enable space.
 *
 * Loop On lives in the transport set (loop_params.h): saved with the
 * project; the PC map main loop sends it to the M7 (loop_sync). A change
 * marks the project changed (session +0x73a1, as the stock transport setter
 * does). */
#include <stdint.h>
#include "loop_params.h"
#define SESSION ((uint8_t *)0x300173d0u)
#define DIRTY (SESSION[0x73a1])
#define BUTTON_BYTES 160u
#define BUTTON_ID 0x14u           /* event id, as +0xd8/+0x178 in a group */
#define G_ENABLE 0x164u
#define V_BUSY 0x4537u            /* stock: ignore buttons while set */
#define EV_BUTTON 2u
#define EV_LOOP_ON 0x178u         /* the stock column buttons are 0x170..0x175 */
#define STOCK_BUILD   ((void *(*)(uint8_t *))0x08130bbdu)
#define STOCK_LAYOUT  ((void (*)(uint8_t *))0x08130e25u)
#define STOCK_EVENT   ((int (*)(uint8_t *,const uint8_t *))0x0813041du)
#define STOCK_NOTIFY  ((int (*)(uint8_t *,const uint8_t *))0x08130ed9u)
#define ALLOC         ((uint8_t *(*)(unsigned,unsigned))0x08103129u)
#define BUTTON_CTOR   ((void (*)(uint8_t *))0x08138155u)
#define BUTTON_RECT   ((void (*)(uint8_t *,const int *))0x08137d05u)
#define ADD_CHILD     ((void (*)(uint8_t *,uint8_t *))0x0813a345u)
#define BUTTON_TEXT   ((void (*)(uint8_t *,const char *))0x0813820du)
#define BUTTON_STATE  ((void (*)(uint8_t *,unsigned))0x08138221u)
#define SET_GET       ((int (*)(void *,unsigned))0x08120235u)
#define SET_PUT       ((void (*)(void *,unsigned,int))0x08120265u)
#define PUNCH_IN  0x338cu
#define PUNCH_OUT 0x3590u

static uint8_t *loop_button(void){return (uint8_t *)LOOP_LINE->ui_button;}

static void loop_edit_show(void) {
    uint8_t *b=loop_button();void *set=loop_transport_set();
    if(b && set)BUTTON_STATE(b,SET_GET(set,LOOP_ID_ON)!=0);
}

void *loop_edit_build(uint8_t *view) {
    LOOP_LINE->ui_button=0;
    STOCK_BUILD(view);
    uint8_t *b=ALLOC(BUTTON_BYTES,1);
    if(!b)return view;
    for(unsigned i=0;i<BUTTON_BYTES;i++)b[i]=0;
    BUTTON_CTOR(b);
    ADD_CHILD(view,b);
    BUTTON_TEXT(b,"LOOP");
    *(uint32_t *)(b+BUTTON_ID)=EV_LOOP_ON;
    LOOP_LINE->ui_button=(uint32_t)b;
    return view;
}

/* Rects are {x, y from the bottom, width, height}. The punch Enable buttons
 * keep the upper half of their place; LOOP takes the lower half across both
 * columns, with the stock 1 px gaps. */
void loop_edit_layout(uint8_t *view) {
    STOCK_LAYOUT(view);
    uint8_t *b=loop_button();
    if(!b)return;
    const int *in=(const int *)(view+PUNCH_IN+G_ENABLE+4);
    const int *out=(const int *)(view+PUNCH_OUT+G_ENABLE+4);
    int x=in[0],y=in[1],h=in[3],right=out[0]+out[2];
    int upper=(h-1)/2,lower=h-upper-1,wi=in[2],xo=out[0],wo=out[2];
    int loop[4]={x,y,right-x,lower};
    int top_in[4]={x,y+lower+1,wi,upper};
    int top_out[4]={xo,y+lower+1,wo,upper};
    BUTTON_RECT(view+PUNCH_IN+G_ENABLE,top_in);
    BUTTON_RECT(view+PUNCH_OUT+G_ENABLE,top_out);
    BUTTON_RECT(b,loop);
}

/* Vtable slot 12 (0x0814b9fc): button events. */
int loop_edit_event(uint8_t *view,const uint8_t *ev) {
    if(loop_button() && *(const uint16_t *)ev==EV_BUTTON && !view[V_BUSY]
       && *(const uint16_t *)(ev+12)==EV_LOOP_ON) {
        void *set=loop_transport_set();
        if(set) {
            SET_PUT(set,LOOP_ID_ON,SET_GET(set,LOOP_ID_ON)?0:1);
            DIRTY=1;
            loop_edit_show();
        }
        return 0;
    }
    return STOCK_EVENT(view,ev);
}

/* Vtable slot 13 (0x0814ba00): after the stock refresh (107/108, layout
 * 212) the LOOP button shows the project's Loop On. */
int loop_edit_notify(uint8_t *view,const uint8_t *ev) {
    unsigned type=*(const uint16_t *)ev;
    int r=STOCK_NOTIFY(view,ev);
    if(type==107u || type==108u || type==212u)loop_edit_show();
    return r;
}

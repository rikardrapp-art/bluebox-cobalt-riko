/* EDIT page 1, TRANSPORT (EDIT_PAGE.md). Own M4 payload (src/edit4.ld,
 * 0x0809A800).
 *
 *   PLAY FROM  ┃      IN            OUT
 *   [ 9:1  ]   ┃  [ 17:1  ]     [ 25:1  ]
 *   [Enable]   ┃  [ PUNCH ]     [ LOOP  ]
 *   [  <   ]   [   MARK   ]     [   >   ]
 *
 * IN and OUT are the stock PUNCH IN / PUNCH OUT points: one range that
 * PUNCH and LOOP (and later the edits) use. PUNCH sets both stock punch
 * enables; LOOP is Loop On (loop_params.h). MARK sets a marker at the play
 * position, or removes the one there; < and > jump to the previous / next
 * marker (< with none before goes to the start): stopped at once, the way
 * a touch on the timeline moves the cursor; playing at the next bar line.
 * Everything here is on whole bars (gear on MIDI clock); the IN and OUT
 * knobs step whole bars from where the point is.
 *
 * Stock EDIT view (built by 0x08130bbc into the UI root at +0x126000, 0x4538
 * bytes, no room left): three column groups at +0x3188/+0x338c/+0x3590
 * (title label +0x34, value button +0xc4, Enable button +0x164). The five
 * buttons (160 bytes each, 0x08138154) are allocated once, together, from the
 * permanent arena; LOOP_LINE->ui_button holds the block. Layout 0x08130e24
 * places the stock columns; this then lays out three rows. The stock punch
 * Enable buttons are unlinked from their column group (children from +28,
 * next sibling at +36), so they are neither drawn nor touched; stock code
 * still sets their state.
 *
 * Transport block: 0x08122418(session, &t) reads cursor, play from, in, out
 * (int64 ticks) and the three enables; 0x08125440(session, &t) stores it,
 * sends it to the M7 and refreshes the page (stock: every column change). */
#include <stdint.h>
#include "loop_params.h"
#include "markers_m4.h"
#include "timeline_m4.h"
#define SESSION ((uint8_t *)0x300173d0u)
#define DIRTY (SESSION[0x73a1])
#define BUTTON_BYTES 160u
#define BUTTON_ID 0x14u
#define G_TITLE 0x34u
#define G_VALUE 0xc4u
#define G_ENABLE 0x164u
#define V_BUSY 0x4537u
#define EV_BUTTON 2u
#define EV_KNOB 50u
enum {B_LOOP,B_PUNCH,B_PREV,B_MARK,B_NEXT,B_COUNT};
#define EV_FIRST 0x178u           /* the stock column buttons are 0x170..0x175 */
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
#define LABEL_TEXT    ((void (*)(uint8_t *,const char *))0x0813fe4bu)
#define KNOB_MODEL    ((void (*)(uint8_t *,int))0x0813b695u)
#define T_READ        ((void (*)(uint8_t *,struct transport *))0x08122419u)
#define T_WRITE       ((void (*)(uint8_t *,struct transport *))0x08125441u)
#define EDIT_VIEW ((uint8_t *)LOOP_LINE->spare[1])   /* set when built */
#define COL_PLAY 0x3188u
#define COL_IN   0x338cu
#define COL_OUT  0x3590u
struct transport {int64_t cursor,play_from,in,out;uint8_t play_on,in_on,out_on,pad[5];};

static uint8_t *button(unsigned i) {
    uint32_t base=LOOP_LINE->ui_button;
    return base ? (uint8_t *)base+i*BUTTON_BYTES : 0;
}
static void unlink(uint8_t *group,uint8_t *child) {
    for(uint8_t **p=(uint8_t **)(group+28);*p;p=(uint8_t **)(*p+36))
        if(*p==child){*p=*(uint8_t **)(child+36);*(uint8_t **)(child+36)=0;return;}
}
static void read_t(struct transport *t) {
    uint8_t *p=(uint8_t *)t;
    for(unsigned i=0;i<sizeof *t;i++)p[i]=0;
    T_READ(SESSION,t);
}

static void edit_show(void) {
    if(!button(0))return;
    tl_redraw(EDIT_VIEW+TL_OFFSET);
    void *set=loop_transport_set();
    if(set)BUTTON_STATE(button(B_LOOP),MK_GET(set,LOOP_ID_ON)!=0);
    BUTTON_STATE(button(B_PUNCH),SESSION[0x7401] || SESSION[0x7402]);
}

void *edit_page_build(uint8_t *view) {
    static const char *const text[B_COUNT]={"LOOP","PUNCH","<","MARK",">"};
    LOOP_LINE->ui_button=0;
    STOCK_BUILD(view);
    uint8_t *b=ALLOC(B_COUNT*BUTTON_BYTES,1);
    if(!b)return view;
    for(unsigned i=0;i<B_COUNT*BUTTON_BYTES;i++)b[i]=0;
    for(unsigned i=0;i<B_COUNT;i++) {
        uint8_t *x=b+i*BUTTON_BYTES;
        BUTTON_CTOR(x);
        ADD_CHILD(view,x);
        BUTTON_TEXT(x,text[i]);
        *(uint32_t *)(x+BUTTON_ID)=EV_FIRST+i;
    }
    unlink(view+COL_IN,view+COL_IN+G_ENABLE);
    unlink(view+COL_OUT,view+COL_OUT+G_ENABLE);
    LABEL_TEXT(view+COL_IN+G_TITLE,"IN");
    LABEL_TEXT(view+COL_OUT+G_TITLE,"OUT");
    LOOP_LINE->ui_button=(uint32_t)b;
    LOOP_LINE->spare[1]=(uint32_t)view;
    return view;
}

/* Rects are {x, y from the bottom, width, height}. Below the stock titles,
 * three rows with the stock 1 px gaps. */
void edit_page_layout(uint8_t *view) {
    STOCK_LAYOUT(view);
    if(!button(0))return;
    const int *play=(const int *)(view+COL_PLAY+G_ENABLE+4);
    const int *out=(const int *)(view+COL_OUT+G_ENABLE+4);
    const int *title=(const int *)(view+COL_PLAY+G_TITLE+4);
    const int *in=(const int *)(view+COL_IN+G_ENABLE+4);
    int bottom=play[1],top=title[1];             /* rows from bottom to top-1 */
    int h=(top-bottom-2)/3,h1=top-bottom-2-2*h;
    int y3=bottom,y2=bottom+h+1,y1=y2+h+1;
    int xp=play[0],wp=play[2],xi=in[0],wi=in[2],xo=out[0],wo=out[2];
    int r[4];
    for(unsigned c=0;c<3u;c++) {
        unsigned col=c==0 ? COL_PLAY : c==1 ? COL_IN : COL_OUT;
        int x=c==0 ? xp : c==1 ? xi : xo,w=c==0 ? wp : c==1 ? wi : wo;
        r[0]=x;r[1]=y1;r[2]=w;r[3]=h1;BUTTON_RECT(view+col+G_VALUE,r);
    }
    r[0]=xp;r[1]=y2;r[2]=wp;r[3]=h;BUTTON_RECT(view+COL_PLAY+G_ENABLE,r);
    r[0]=xi;r[1]=y2;r[2]=wi;r[3]=h;BUTTON_RECT(button(B_PUNCH),r);
    r[0]=xo;r[1]=y2;r[2]=wo;r[3]=h;BUTTON_RECT(button(B_LOOP),r);
    r[0]=xp;r[1]=y3;r[2]=wp;r[3]=h;BUTTON_RECT(button(B_PREV),r);
    r[0]=xi;r[1]=y3;r[2]=wi;r[3]=h;BUTTON_RECT(button(B_MARK),r);
    r[0]=xo;r[1]=y3;r[2]=wo;r[3]=h;BUTTON_RECT(button(B_NEXT),r);
}

/* Stopped: the cursor moves now. Playing: the M7 jumps when the play
 * position leaves its bar, keeping its place in the bar (loop_params.h), so
 * gear on MIDI clock stays in time. < goes to the marker before the current
 * bar (or the start), > to the next marker. */
static void jump(int dir) {
    struct transport t;
    read_t(&t);
    if(!SESSION[0x7408]) {
        int64_t to=markers_next(t.cursor,dir);
        if(to<0) {
            if(dir>0)return;
            to=0;
        }
        t.cursor=to;
        T_WRITE(SESSION,&t);
        return;
    }
    int64_t at=markers_position();
    int32_t bar=(int32_t)(at<0 ? 0 : at>0x3fffffff ? 0x3fffffff : at)/MK_BAR;
    int64_t to=markers_next(dir<0 ? (int64_t)bar*MK_BAR : at,dir);
    if(to<0) {
        if(dir>0 || !bar)return;
        to=0;
    }
    volatile struct loop_line *l=LOOP_LINE;
    l->jump_to=0;
    l->jump_from=(uint32_t)bar;
    l->jump_to=(uint32_t)((int32_t)to/MK_BAR)+1u;
}

/* Vtable slot 12 (0x0814b9fc): button events. */
int edit_page_event(uint8_t *view,const uint8_t *ev) {
    unsigned id=*(const uint16_t *)(ev+12);
    if(!button(0) || *(const uint16_t *)ev!=EV_BUTTON || id<EV_FIRST || id>=EV_FIRST+B_COUNT)
        return STOCK_EVENT(view,ev);
    if(view[V_BUSY])return 0;
    switch(id-EV_FIRST) {
    case B_LOOP: {
        void *set=loop_transport_set();
        if(set){MK_PUT(set,LOOP_ID_ON,MK_GET(set,LOOP_ID_ON)?0:1);DIRTY=1;}
        break;
    }
    case B_PUNCH: {
        struct transport t;
        read_t(&t);
        uint8_t on=!(t.in_on || t.out_on);
        t.in_on=t.out_on=on;
        T_WRITE(SESSION,&t);
        break;
    }
    case B_MARK: markers_toggle(markers_position());break;
    case B_PREV: jump(-1);break;
    case B_NEXT: jump(1);break;
    }
    edit_show();
    return 0;
}

/* IN / OUT knobs (2, 3): the stock model counts the turn; each step moves
 * one whole bar from where the point is (stock sets the knob's own count). */
static void knob(uint8_t *view,unsigned k,int delta) {
    uint8_t *model=view+(k==2u ? 88u : 120u);
    KNOB_MODEL(model,delta);
    int32_t *value=(int32_t *)(model+12),*last=(int32_t *)(model+24);
    int d=*value-*last;
    if(!d)return;
    *last=*value;
    struct transport t;
    read_t(&t);
    int64_t *p=k==2u ? &t.in : &t.out;
    for(int dir=d>0 ? 1 : -1;d;d-=dir)*p=markers_step(*p,dir);
    T_WRITE(SESSION,&t);
}

/* Vtable slot 13 (0x0814ba00): knobs and refreshes. */
int edit_page_notify(uint8_t *view,const uint8_t *ev) {
    unsigned type=*(const uint16_t *)ev;
    if(type==EV_KNOB && button(0) && !view[V_BUSY]) {
        unsigned k=*(const uint16_t *)(ev+12);
        if(k==2u || k==3u){knob(view,k,*(const int16_t *)(ev+16));return 0;}
    }
    int r=STOCK_NOTIFY(view,ev);
    if(type==107u || type==108u || type==212u)edit_show();
    if(type==0x63u && button(0))tl_redraw(view+TL_OFFSET);   /* track selected */
    return r;
}

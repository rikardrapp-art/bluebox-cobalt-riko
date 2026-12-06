/* EDIT pages 1 (TRANSPORT) and 2 (EDIT) (EDIT_PAGE.md). Own M4 payload
 * (src/edit4.ld, 0x0809A800). A on EDIT switches between them (pc_m4.c
 * calls edit_page_flip through LOOP_LINE->spare[0]).
 *
 * Page 1:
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
 * sends it to the M7 and refreshes the page (stock: every column change).
 *
 * Page 2:
 *
 *   SNAP       ┃      IN            OUT
 *   [ 1/16 ]   ┃  [ 17:1  ]     [ 25:1  ]
 *   [ UNDO ]   ┃  [COPY] [ CUT ] [PASTE]
 *   [  <   ]   [   MARK   ]     [   >   ]
 *
 * COPY, CUT, PASTE and UNDO act on the selected track (clip_m4.c, CLIP.md).
 *
 * SNAP (Bar, 1/4, 1/8, 1/16, Off; project setting 0x180) is the step of the
 * IN and OUT knobs here; tap it or turn knob 0/1. Off steps 1/64 note. LOOP
 * and PUNCH stay on whole bars: turning one on, or going back to page 1 with
 * one on, moves IN and OUT to the nearest bar. The PLAY FROM value and
 * Enable, PUNCH and LOOP are unlinked while page 2 shows, SNAP while page 1
 * shows. */
#include <stdint.h>
#include "loop_params.h"
#include "markers_m4.h"
#include "timeline_m4.h"
#include "clip_params.h"
int clip_button(unsigned which,struct clip_copy *cb);   /* clip4, --defsym */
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
enum {B_LOOP,B_PUNCH,B_PREV,B_MARK,B_NEXT,B_SNAP,B_COPY,B_CUT,B_PASTE,B_UNDO,B_COUNT};
/* struct edit_state (clip_params.h) follows the buttons in the same block */
_Static_assert(B_COUNT==EDIT_BUTTONS && BUTTON_BYTES==EDIT_BUTTON_BYTES,"clip4 finds the edit list after the buttons");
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
void edit_page_layout(uint8_t *view);

static uint8_t *button(unsigned i) {
    uint32_t base=LOOP_LINE->ui_button;
    return base ? (uint8_t *)base+i*BUTTON_BYTES : 0;
}
static struct edit_state *state(void) {
    uint8_t *b=button(0);
    return b ? (struct edit_state *)(b+B_COUNT*BUTTON_BYTES) : 0;
}
/* The timeline shows what an edited track plays (CLIP.md): stock adds one
 * clip box per take (0x0812fe42(timeline, row, &start, &end) from the EDIT
 * refresh 0x081305cc, row = track); for an edited track those calls are
 * skipped and its pieces are added before the refresh sets the range. */
#define EDIT_REFRESH ((void (*)(uint8_t *))0x081305cdu)
#define TL_ADD_CLIP  ((void (*)(uint8_t *,int,const int64_t *,const int64_t *))0x0812fe43u)
#define TL_SET_RANGE ((void (*)(uint8_t *,const int64_t *,const int64_t *))0x0812fcf5u)
static const struct clip_store *edits(void) {
    struct edit_state *s=state();
    const struct clip_store *c=s ? s->store : 0;
    return c && c->magic==CLIP_MAGIC ? c : 0;
}
void edit_timeline_clip(uint8_t *tl,int row,const int64_t *start,const int64_t *end) {
    const struct clip_store *c=edits();
    if(c && (unsigned)row<CLIP_TRACKS && c->view_n[row]!=CLIP_STOCK)return;
    TL_ADD_CLIP(tl,row,start,end);
}
void edit_timeline_range(uint8_t *tl,const int64_t *start,const int64_t *span) {
    const struct clip_store *c=edits();
    for(unsigned t=0;c && t<CLIP_TRACKS;t++)
        for(unsigned i=0;c->view_n[t]!=CLIP_STOCK && i<c->view_n[t];i++) {
            int64_t a=c->view[t][i].start,b=c->view[t][i].end;
            TL_ADD_CLIP(tl,(int)t,&a,&b);
        }
    TL_SET_RANGE(tl,start,span);
}
static void unlink(uint8_t *group,uint8_t *child) {
    for(uint8_t **p=(uint8_t **)(group+28);*p;p=(uint8_t **)(*p+36))
        if(*p==child){*p=*(uint8_t **)(child+36);*(uint8_t **)(child+36)=0;return;}
}
static void link(uint8_t *group,uint8_t *child) {
    unlink(group,child);
    *(uint8_t **)(child+36)=*(uint8_t **)(group+28);
    *(uint8_t **)(group+28)=child;
}
static unsigned snap(void) {
    void *set=loop_transport_set();
    unsigned v=set ? (unsigned)MK_GET(set,SNAP_ID) : 0u;
    return v<SNAP_COUNT ? v : 0u;
}
static int loop_is_on(void) {
    void *set=loop_transport_set();
    return set && MK_GET(set,LOOP_ID_ON)!=0;
}
/* IN and OUT on the nearest bars, OUT at least a bar after IN. */
static void round_range(struct transport *t) {
    t->in=markers_round_bar(t->in);
    t->out=markers_round_bar(t->out);
    if(t->out<=t->in)t->out=t->in+MK_BAR;
}
static void read_t(struct transport *t) {
    uint8_t *p=(uint8_t *)t;
    for(unsigned i=0;i<sizeof *t;i++)p[i]=0;
    T_READ(SESSION,t);
}

static void edit_show(void) {
    if(!button(0))return;
    static const char *const names[SNAP_COUNT]={"BAR","1/4","1/8","1/16","OFF"};
    tl_redraw(EDIT_VIEW+TL_OFFSET);
    BUTTON_STATE(button(B_LOOP),loop_is_on());
    BUTTON_STATE(button(B_PUNCH),SESSION[0x7401] || SESSION[0x7402]);
    BUTTON_TEXT(button(B_SNAP),names[snap()]);
}

/* Show page 1 or 2: link the page's controls, unlink the other's. */
static void set_page(uint8_t *view,unsigned page) {
    struct edit_state *s=state();
    if(!s)return;
    uint8_t *pv=view+COL_PLAY+G_VALUE,*pe=view+COL_PLAY+G_ENABLE;
    if(page==2u) {
        unlink(view+COL_PLAY,pv);unlink(view+COL_PLAY,pe);
        unlink(view,button(B_PUNCH));unlink(view,button(B_LOOP));
        for(unsigned i=B_SNAP;i<B_COUNT;i++)link(view,button(i));
        LABEL_TEXT(view+COL_PLAY+G_TITLE,"SNAP");
    } else {
        link(view+COL_PLAY,pe);link(view+COL_PLAY,pv);
        link(view,button(B_PUNCH));link(view,button(B_LOOP));
        for(unsigned i=B_SNAP;i<B_COUNT;i++)unlink(view,button(i));
        LABEL_TEXT(view+COL_PLAY+G_TITLE,s->play_title);
        if(s->page==2u && (loop_is_on() || SESSION[0x7401] || SESSION[0x7402])) {
            struct transport t;
            read_t(&t);
            int64_t in=t.in,out=t.out;
            round_range(&t);
            if(t.in!=in || t.out!=out)T_WRITE(SESSION,&t);
        }
    }
    s->page=page;
}

/* A on EDIT (pc_m4.c, through LOOP_LINE->spare[0]): the other page. The
 * caller shows the view again, which draws it. */
void edit_page_flip(void) {
    struct edit_state *s=state();
    uint8_t *view=EDIT_VIEW;
    if(!s || !view)return;
    set_page(view,s->page==2u ? 1u : 2u);
    edit_page_layout(view);
    edit_show();
}

void *edit_page_build(uint8_t *view) {
    static const char *const text[B_COUNT]={"LOOP","PUNCH","<","MARK",">","BAR","COPY","CUT","PASTE","UNDO"};
    LOOP_LINE->ui_button=0;
    LOOP_LINE->spare[0]=0;
    STOCK_BUILD(view);
    unsigned bytes=B_COUNT*BUTTON_BYTES+sizeof(struct edit_state);
    uint8_t *b=ALLOC(bytes,1);
    if(!b)return view;
    for(unsigned i=0;i<bytes;i++)b[i]=0;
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
    struct edit_state *s=(struct edit_state *)(b+B_COUNT*BUTTON_BYTES);
    struct clip_store *cs=(struct clip_store *)ALLOC(sizeof(struct clip_store),1);   /* SDRAM */
    if(cs) {
        cs->magic=CLIP_MAGIC;cs->n=0;cs->project[0]=0;
        for(unsigned t=0;t<CLIP_TRACKS;t++)cs->view_n[t]=CLIP_STOCK;
        s->store=cs;
    }
    const char *pt=(const char *)(view+COL_PLAY+G_TITLE+0x31);
    for(unsigned i=0;i<31u && pt[i];i++)s->play_title[i]=pt[i];
    s->page=1;
    for(unsigned i=B_SNAP;i<B_COUNT;i++)unlink(view,b+i*BUTTON_BYTES);
    LOOP_LINE->ui_button=(uint32_t)b;
    LOOP_LINE->spare[1]=(uint32_t)view;
    LOOP_LINE->spare[0]=(uint32_t)edit_page_flip;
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
    r[0]=xp;r[1]=y1;r[2]=wp;r[3]=h1;BUTTON_RECT(button(B_SNAP),r);
    r[0]=xp;r[1]=y2;r[2]=wp;r[3]=h;BUTTON_RECT(button(B_UNDO),r);
    int wr=xo+wo-xi,w3=(wr-2)/3;                 /* COPY CUT PASTE across IN and OUT */
    r[1]=y2;r[3]=h;
    r[0]=xi;r[2]=w3;BUTTON_RECT(button(B_COPY),r);
    r[0]=xi+w3+1;BUTTON_RECT(button(B_CUT),r);
    r[0]=xi+2*w3+2;r[2]=xo+wo-r[0];BUTTON_RECT(button(B_PASTE),r);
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
        if(!set)break;
        int on=!MK_GET(set,LOOP_ID_ON);
        if(on){struct transport t;read_t(&t);round_range(&t);T_WRITE(SESSION,&t);}
        MK_PUT(set,LOOP_ID_ON,on);DIRTY=1;
        break;
    }
    case B_PUNCH: {
        struct transport t;
        read_t(&t);
        uint8_t on=!(t.in_on || t.out_on);
        t.in_on=t.out_on=on;
        if(on)round_range(&t);
        T_WRITE(SESSION,&t);
        break;
    }
    case B_COPY: case B_CUT: case B_PASTE: case B_UNDO:
        if(clip_button(id-EV_FIRST-B_COPY,&state()->copy))EDIT_REFRESH(view);
        break;
    case B_SNAP: {
        void *set=loop_transport_set();
        if(set){MK_PUT(set,SNAP_ID,(int)((snap()+1u)%SNAP_COUNT));DIRTY=1;}
        break;
    }
    case B_MARK: markers_toggle(markers_position());break;
    case B_PREV: jump(-1);break;
    case B_NEXT: jump(1);break;
    }
    edit_show();
    return 0;
}

/* Knobs: the stock model counts the turn (0/1 share the PLAY FROM model).
 * IN / OUT (2, 3): each step moves one whole bar from where the point is
 * (stock sets the knob's own count); on page 2 one snap step. Knob 0/1 on
 * page 2: SNAP. */
static void knob(uint8_t *view,unsigned k,int delta) {
    uint8_t *model=view+(k==2u ? 88u : k==3u ? 120u : 56u);
    KNOB_MODEL(model,delta);
    int32_t *value=(int32_t *)(model+12),*last=(int32_t *)(model+24);
    int d=*value-*last;
    if(!d)return;
    *last=*value;
    int dir=d>0 ? 1 : -1;
    unsigned page2=state()->page==2u,sn=snap();
    if(k<2u) {
        int v=(int)sn+d;
        v=v<0 ? 0 : v>=(int)SNAP_COUNT ? (int)SNAP_COUNT-1 : v;
        void *set=loop_transport_set();
        if(set && v!=(int)sn){MK_PUT(set,SNAP_ID,v);DIRTY=1;}
        edit_show();
        return;
    }
    struct transport t;
    read_t(&t);
    int64_t *p=k==2u ? &t.in : &t.out;
    for(;d;d-=dir)*p=page2 ? markers_snap_step(*p,dir,sn) : markers_step(*p,dir);
    T_WRITE(SESSION,&t);
}

/* Vtable slot 13 (0x0814ba00): knobs and refreshes. */
int edit_page_notify(uint8_t *view,const uint8_t *ev) {
    unsigned type=*(const uint16_t *)ev;
    if(type==EV_KNOB && button(0) && !view[V_BUSY]) {
        unsigned k=*(const uint16_t *)(ev+12);
        if(k==2u || k==3u || (k<2u && state()->page==2u)){knob(view,k,*(const int16_t *)(ev+16));return 0;}
    }
    int r=STOCK_NOTIFY(view,ev);
    if(type==107u || type==108u || type==212u)edit_show();
    if(type==0x63u && button(0))tl_redraw(view+TL_OFFSET);   /* track selected */
    return r;
}

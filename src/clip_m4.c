/* Track edits: COPY, CUT, PASTE, UNDO on EDIT page 2 (CLIP.md). Own M4
 * payload (src/clip4.ld, 0x0809E000).
 *
 * Nothing is written to the WAV files. Stock builds each track's play list
 * in 0x08124030(session, &track): every take of the track (asset sets at
 * session+0xef8, 20 bytes each, 1024: Track ID 0x164, Start / End Time
 * 0x166 / 0x167 in ticks, take number 0x169, Play 0x16d) becomes a segment
 * {start, end, file offset, priority = take, asset} in the list at
 * session+0x740c (insert 0x08120114, at most 255); the resolver 0x0811fe7e
 * then trims what lies under a newer take (higher priority) and orders the
 * segments by start; each segment goes to the M7 with its stream slot. The
 * track's lane (session + track*276 + 0x5f0c, count +0x5f10; 6-byte entries
 * {asset, slot, open, used}) maps assets to stream slots and is where files
 * are opened; entries left unused at the end are dropped and their asset's
 * Play set to 0.
 *
 * The call to the resolver (0x081241e4) comes here first. The project's
 * operations (clip_params.h) for this track are added as segments above
 * every take, in order (later on top):
 * - CUT: a silent segment over IN..OUT; after the resolver silent segments
 *   are taken out of the order, leaving a gap.
 * - PASTE: the takes of the copied track between its IN and OUT, moved to
 *   AT, with the copied track's earlier CUTs; their assets get lane entries
 *   on this track.
 * Lane entries of assets an operation covers, and of other tracks' assets,
 * are kept (marked used), so stock never turns their Play off: UNDO only
 * drops the last operation and builds the track again. */
#include "clip_params.h"
#include "loop_params.h"
#define SESSION ((uint8_t *)0x300173d0u)
#define GET ((int (*)(void *,unsigned))0x08120235u)
#define PUT ((void (*)(void *,unsigned,int))0x08120265u)
#define SEG_INSERT  ((void (*)(uint8_t *,const struct seg *))0x08120115u)
#define SEG_RESOLVE ((void (*)(uint8_t *))0x0811fe7fu)
#define TRACK_BUILD ((void (*)(uint8_t *,const uint16_t *))0x08124031u)
#define T_READ      ((void (*)(uint8_t *,struct transport *))0x08122419u)
#define ASSETS 1024u
#define ASSET(i) (SESSION+0xef8u+(i)*20u)
#define LANE(t)   (*(uint8_t **)(SESSION+(t)*276u+0x5f0cu))
#define LANE_N(t) (*(uint16_t *)(SESSION+(t)*276u+0x5f10u))
#define LANE_MAX 254u
#define A_TRACK 0x164u
#define A_START 0x166u
#define A_END   0x167u
#define A_TAKE  0x169u
#define A_PLAY  0x16du
#define SILENT 0x7fff
#define PRIO(k) (0x40000000+(int32_t)(k)*0x10000)
#define SELECTED (*(volatile uint16_t *)(SESSION+0x7398u))
#define PLAYING (SESSION[0x7408])
#define RECORDING (SESSION[0x73d7])
#define DIRTY (SESSION[0x73a1])
struct seg {int64_t start,end,offset;int32_t prio,asset,extra,pad;};
_Static_assert(sizeof(struct seg)==40,"stock segment");
struct op {unsigned kind,track,src;int64_t in,out,at;};
struct transport {int64_t cursor,play_from,in,out;uint8_t play_on,in_on,out_on,pad[5];};

static unsigned ops_read(struct op o[CLIP_OPS]) {
    void *set=loop_transport_set();
    if(!set)return 0;
    unsigned n=0;
    for(;n<CLIP_OPS;n++) {
        uint32_t w0=(uint32_t)GET(set,CLIP_ID0+3u*n),w1=(uint32_t)GET(set,CLIP_ID0+3u*n+1u),w2=(uint32_t)GET(set,CLIP_ID0+3u*n+2u);
        unsigned kind=(w0>>26)&3u;
        if(!kind)break;
        o[n].kind=kind;o[n].track=(w1>>26)&15u;o[n].src=(w2>>26)&15u;
        o[n].in=(int64_t)(w0&CLIP_POS)*CLIP_UNIT;
        o[n].out=(int64_t)(w1&CLIP_POS)*CLIP_UNIT;
        o[n].at=(int64_t)(w2&CLIP_POS)*CLIP_UNIT;
    }
    return n;
}
static uint32_t units(int64_t t) {
    int32_t v=t<0 ? 0 : t>(int64_t)CLIP_POS*CLIP_UNIT ? (int32_t)(CLIP_POS*CLIP_UNIT) : (int32_t)t;
    return (uint32_t)(v/CLIP_UNIT);
}
static void op_write(unsigned k,const struct op *o) {
    void *set=loop_transport_set();
    if(!set)return;
    uint32_t w0=0,w1=0,w2=0;
    if(o) {
        w0=units(o->in)|o->kind<<26;
        w1=units(o->out)|o->track<<26;
        w2=units(o->at)|o->src<<26;
    }
    PUT(set,CLIP_ID0+3u*k,(int)w0);PUT(set,CLIP_ID0+3u*k+1u,(int)w1);PUT(set,CLIP_ID0+3u*k+2u,(int)w2);
    DIRTY=1;
}

static void add_seg(uint8_t *list,int64_t start,int64_t end,int64_t offset,int32_t prio,int32_t asset) {
    if(end<=start)return;
    struct seg s={start,end,offset,prio,asset,0,0};
    SEG_INSERT(list,&s);
}
/* The lane entry of an asset on a track (appended if missing), or 0. */
static uint8_t *lane_entry(unsigned t,unsigned asset,int add) {
    uint8_t *e=LANE(t);
    unsigned n=LANE_N(t);
    if(!e)return 0;
    for(unsigned i=0;i<n;i++)
        if(*(uint16_t *)(e+6u*i)==asset)return e+6u*i;
    if(!add || n>=LANE_MAX)return 0;
    e+=6u*n;
    *(uint16_t *)e=(uint16_t)asset;*(uint16_t *)(e+2)=0xffffu;e[4]=0;e[5]=0;
    LANE_N(t)=(uint16_t)(n+1u);
    return e;
}
/* An asset a take of the track can play: on the track, Play on, ended. */
static int take(unsigned i,unsigned t,int64_t *start,int64_t *end,int32_t *prio) {
    uint8_t *a=ASSET(i);
    if((unsigned)GET(a,A_TRACK)!=t || !GET(a,A_PLAY))return 0;
    *start=GET(a,A_START);*end=GET(a,A_END);*prio=GET(a,A_TAKE)&0x3fff;
    return *end>*start;
}

void clip_resolve(uint8_t *list,const uint16_t *track) {
    unsigned t=*track;
    struct op o[CLIP_OPS];
    unsigned n=t<CLIP_TRACKS ? ops_read(o) : 0u;
    for(unsigned k=0;k<n;k++) {
        if(o[k].track!=t)continue;
        if(o[k].kind==CLIP_CUT){add_seg(list,o[k].in,o[k].out,0,PRIO(k),SILENT);continue;}
        int64_t in=o[k].in,out=o[k].out,shift=o[k].at-in;
        unsigned src=o[k].src;
        if(src>=CLIP_TRACKS || out<=in)continue;
        for(unsigned i=0;i<ASSETS;i++) {
            int64_t s,e;int32_t p;
            if(!take(i,src,&s,&e,&p))continue;
            int64_t a=s>in ? s : in,b=e<out ? e : out;
            if(a>=b)continue;
            if(src!=t && !lane_entry(t,i,1))continue;
            add_seg(list,a+shift,b+shift,a-s,PRIO(k)+p,(int32_t)i);
        }
        for(unsigned j=0;j<k;j++) {                     /* the copied track's cuts */
            if(o[j].track!=src || o[j].kind!=CLIP_CUT)continue;
            int64_t a=o[j].in>in ? o[j].in : in,b=o[j].out<out ? o[j].out : out;
            add_seg(list,a+shift,b+shift,0,PRIO(k)+0x8000+(int32_t)j,SILENT);
        }
    }
    SEG_RESOLVE(list);
    if(n) {                         /* silent segments out of the order: gaps */
        struct seg *segs=*(struct seg **)list;
        int16_t *idx=(int16_t *)(list+4);
        int32_t *used=(int32_t *)(list+0x208);
        int32_t w=0;
        for(int32_t r=0;r<*used;r++)
            if(segs[idx[r]].asset!=SILENT)idx[w++]=idx[r];
        *used=w;
    }
    /* Keep lane entries an operation covers, and other tracks' assets (left
     * by a paste, also after its UNDO): stock would turn their Play off.
     * Their stream slot stays until the project is loaded again. */
    if(t>=CLIP_TRACKS)return;
    uint8_t *e=LANE(t);
    for(unsigned i=0;e && i<LANE_N(t);i++) {
        unsigned asset=*(uint16_t *)(e+6u*i);
        int64_t s,x;int32_t p;
        if(asset>=ASSETS)continue;
        if(!take(asset,t,&s,&x,&p)){e[6u*i+5u]=1;continue;}
        for(unsigned k=0;k<n;k++) {
            if(o[k].track!=t)continue;
            int64_t a=o[k].kind==CLIP_PASTE ? o[k].at : o[k].in,b=a+(o[k].out-o[k].in);
            if(s<b && x>a){e[6u*i+5u]=1;break;}
        }
    }
}
__attribute__((naked)) void clip_resolve_shim(void) {
    __asm volatile("mov r1,r5\nb clip_resolve");      /* r5: &track (0x08124030) */
}

/* The 45 settings: never shown in a list, saved in the project XML as
 * transedit00a..transedit14c (pc_m4.c loop_defs / loop_set_defaults). */
static const char clip_keys[CLIP_OPS*3u][13]={
#define K(n) "transedit" #n "a","transedit" #n "b","transedit" #n "c"
    K(00),K(01),K(02),K(03),K(04),K(05),K(06),K(07),
    K(08),K(09),K(10),K(11),K(12),K(13),K(14)
#undef K
};
void clip_defs(void *table) {
    typedef void (*def_fn)(void *,unsigned,unsigned,const char *,int,int,const char *);
    for(unsigned i=0;i<CLIP_OPS*3u;i++)
        ((def_fn)0x08134c8du)(table,CLIP_ID0+i,1,"Edit:",0,0x3fffffff,clip_keys[i]);
}
void clip_defaults(void *set) {
    void (*add)(void *,unsigned,int)=(void (*)(void *,unsigned,int))0x0812028fu;
    for(unsigned i=0;i<CLIP_OPS*3u;i++)add(set,CLIP_ID0+i,0);
}

static void rebuild(unsigned t) {
    uint16_t tr=(uint16_t)t;
    TRACK_BUILD(SESSION,&tr);
}
/* EDIT page 2 buttons (edit_page_m4.c). On the selected track, with the
 * transport stopped. Returns 1 when something changed. */
int clip_button(unsigned which,struct clip_copy *cb) {
    if(PLAYING || RECORDING)return 0;
    struct op o[CLIP_OPS];
    unsigned n=ops_read(o);
    if(which==CLIP_B_UNDO) {
        if(!n)return 0;
        op_write(n-1u,0);
        rebuild(o[n-1u].track);
        return 1;
    }
    unsigned t=SELECTED;
    if(t>=CLIP_TRACKS)return 0;
    struct transport tr;
    uint8_t *p=(uint8_t *)&tr;
    for(unsigned i=0;i<sizeof tr;i++)p[i]=0;
    T_READ(SESSION,&tr);
    if(which==CLIP_B_COPY) {
        if(tr.out<=tr.in)return 0;
        cb->valid=1;cb->track=t;cb->in=tr.in;cb->out=tr.out;
        return 1;
    }
    if(n>=CLIP_OPS)return 0;
    struct op x={CLIP_CUT,t,t,tr.in,tr.out,tr.in};
    if(which==CLIP_B_PASTE) {
        if(!cb->valid || cb->track>=CLIP_TRACKS)return 0;
        x.kind=CLIP_PASTE;x.src=cb->track;x.in=cb->in;x.out=cb->out;x.at=tr.cursor;
    } else if(which!=CLIP_B_CUT || tr.out<=tr.in)return 0;
    op_write(n,&x);
    rebuild(t);
    return 1;
}

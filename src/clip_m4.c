/* Track edits: COPY, CUT, PASTE, UNDO on EDIT page 2 (CLIP.md). Own M4
 * payload (src/clip4.ld, 0x0809E000).
 *
 * Nothing is written to the WAV files. Stock builds each track's play list
 * in 0x08124030(session, &track): every take of the track (asset sets at
 * session+0xef8, 20 bytes each, 1024: Track ID 0x164, Start / End Time
 * 0x166 / 0x167 in ticks, take number 0x169, Play 0x16d) becomes a segment
 * {start, end, file offset, priority = take, asset} in the list at
 * session+0x740c (insert 0x08120114, at most 255); the resolver 0x0811fe7e
 * trims what lies under a newer take and orders the segments by start; each
 * segment goes to the M7 with its stream slot, where the player crossfades
 * from one segment to the next over 256 samples (0x08056e34 / 0x0805ce20:
 * two voices, linear gain ramps), so edit points do not click. The track's
 * lane (session + track*276 + 0x5f0c, count +0x5f10; 6-byte entries
 * {asset, slot, open, used}) maps assets to stream slots; entries left
 * unused at the end are dropped and their asset's Play set to 0.
 *
 * The call to the resolver (0x081241e4) comes here first. A track with no
 * edits builds as stock. Otherwise the list is rebuilt from the track's
 * layers, newest first (painter's order, everything disjoint):
 * - a take (priority take * 1024) plays its file;
 * - a CUT leaves silence;
 * - a PASTE plays what its source track sounded like when it was made (the
 *   source's layers below the paste), moved to its place.
 * Lane entries of an edited track's takes and of other tracks' takes are
 * kept (marked used), so stock never turns their Play off: UNDO only drops
 * the last operation and builds the track again.
 *
 * The list lives in SDRAM (struct clip_store, allocated with the EDIT page)
 * and in Projects/<project>/edits.bin, written on every change and when
 * the project is saved; read when a track is built for another project. */
#include "clip_params.h"
#include "loop_params.h"
#define SESSION ((uint8_t *)0x300173d0u)
#define GET ((int (*)(void *,unsigned))0x08120235u)
#define SEG_INSERT  ((void (*)(uint8_t *,const struct seg *))0x08120115u)
#define SEG_CLEAR   ((void (*)(uint8_t *))0x0811fe73u)
#define SEG_RESOLVE ((void (*)(uint8_t *))0x0811fe7fu)
#define TRACK_BUILD ((void (*)(uint8_t *,const uint16_t *))0x08124031u)
#define T_READ      ((void (*)(uint8_t *,struct transport *))0x08122419u)
#define PROJECT_NAME ((void (*)(uint8_t *,char *))0x08122459u)
#define PROJECT_DIR  ((void (*)(char *,unsigned,const char *))0x0811f0e1u)
#define PATH_JOIN    ((void (*)(char *,void *,const char *,const char *))0x081024e5u)
#define F_OPEN  ((int (*)(void *,const char *,unsigned))0x0811a191u)
#define F_READ  ((int (*)(void *,void *,unsigned,unsigned *))0x0811a4adu)
#define F_WRITE ((int (*)(void *,const void *,unsigned,unsigned *))0x0811a64du)
#define F_CLOSE ((int (*)(void *))0x0811a9bdu)
#define FIL_PTR (*(void **)0x3001eb38u)   /* stock XML file helper's FIL */
#define PATH_OBJ ((void *)0x30001f78u)
#define ASSETS 1024u
#define ASSET(i) (SESSION+0xef8u+(i)*20u)
#define TAKES   (SESSION+0xee8u)           /* take counter 0x165 */
#define LANE(t)   (*(uint8_t **)(SESSION+(t)*276u+0x5f0cu))
#define LANE_N(t) (*(uint16_t *)(SESSION+(t)*276u+0x5f10u))
#define LANE_MAX 254u
#define A_TRACK 0x164u
#define A_START 0x166u
#define A_END   0x167u
#define A_TAKE  0x169u
#define A_PLAY  0x16du
#define TOP     0x7fffffff
#define DEPTH   8
#define SELECTED (*(volatile uint16_t *)(SESSION+0x7398u))
#define PLAYING (SESSION[0x7408])
#define RECORDING (SESSION[0x73d7])
#define SET_ADD ((void (*)(void *,unsigned,int))0x0812028fu)
#define DEF_INT ((void (*)(void *,unsigned,unsigned,const char *,int,int,const char *))0x08134c8du)
#define SEG_MAX 255u
struct seg {int64_t start,end,offset;int32_t prio,asset,extra,pad;};
_Static_assert(sizeof(struct seg)==40,"stock segment");
struct transport {int64_t cursor,play_from,in,out;uint8_t play_on,in_on,out_on,pad[5];};

static struct clip_store *store(void) {
    uint32_t b=LOOP_LINE->ui_button;
    if(!b)return 0;
    struct clip_store *s=((struct edit_state *)(b+EDIT_BUTTONS*EDIT_BUTTON_BYTES))->store;
    return s && s->magic==CLIP_MAGIC ? s : 0;
}

/* ---- file ---- */
static int same(const char *a,const char *b) {
    unsigned i=0;
    for(;a[i] && a[i]==b[i];i++);
    return a[i]==b[i];
}
static void set_project(struct clip_store *s,const char *name) {
    unsigned i=0;
    for(;i<sizeof s->project-1u && name[i];i++)s->project[i]=name[i];
    s->project[i]=0;
}
/* Projects/<name>/edits.bin for the loaded project; 0 without a name. */
static int edits_path(char *path,char *name) {
    name[0]=0;
    PROJECT_NAME(SESSION,name);
    if(!name[0])return 0;
    char dir[256];
    PROJECT_DIR(dir,0,name);
    PATH_JOIN(path,PATH_OBJ,dir,CLIP_FILE);
    return 1;
}
static void store_save(struct clip_store *s) {
    char path[256],name[256];
    void *f=FIL_PTR;
    if(!f || !edits_path(path,name))return;
    if(F_OPEN(f,path,0x0au))return;                 /* create always, write */
    unsigned bw=0;
    uint32_t head[2]={CLIP_MAGIC,s->n};
    F_WRITE(f,head,sizeof head,&bw);
    if(s->n)F_WRITE(f,s->op,s->n*sizeof(struct clip_op),&bw);
    F_CLOSE(f);
    set_project(s,name);
}
/* The list of the loaded project: read again when the project changed. */
static struct clip_store *ops(void) {
    struct clip_store *s=store();
    if(!s)return 0;
    char path[256],name[256];
    if(!edits_path(path,name) || same(name,s->project))return s;
    s->n=0;
    for(unsigned t=0;t<CLIP_TRACKS;t++)s->view_n[t]=CLIP_STOCK;
    set_project(s,name);
    void *f=FIL_PTR;
    if(!f || F_OPEN(f,path,0x01u))return s;          /* no file: no edits */
    uint32_t head[2]={0,0};
    unsigned br=0;
    if(!F_READ(f,head,sizeof head,&br) && br==sizeof head && head[0]==CLIP_MAGIC && head[1]<=CLIP_MAX) {
        br=0;
        F_READ(f,s->op,head[1]*sizeof(struct clip_op),&br);
        s->n=br/sizeof(struct clip_op);
    }
    F_CLOSE(f);
    return s;
}
/* Project saved (pc_m4.c, after stock): a Save As keeps the edits. */
void clip_project_saved(void) {
    struct clip_store *s=store();
    char path[256],name[256];
    if(s && edits_path(path,name) && !same(name,s->project))store_save(s);
}

/* ---- play list ---- */
static void add_seg(uint8_t *list,int64_t start,int64_t end,int64_t offset,int32_t asset) {
    if(end<=start)return;
    struct seg s={start,end,offset,1,asset,0,0};
    SEG_INSERT(list,&s);
}
static uint8_t *lane_entry(unsigned t,unsigned asset) {
    uint8_t *e=LANE(t);
    unsigned n=LANE_N(t);
    if(!e)return 0;
    for(unsigned i=0;i<n;i++)
        if(*(uint16_t *)(e+6u*i)==asset)return e+6u*i;
    if(n>=LANE_MAX)return 0;
    e+=6u*n;
    *(uint16_t *)e=(uint16_t)asset;*(uint16_t *)(e+2)=0xffffu;e[4]=0;e[5]=0;
    LANE_N(t)=(uint16_t)(n+1u);
    return e;
}
/* A take of track t that can play: Play on, ended. */
static int take(unsigned i,unsigned t,int64_t *start,int64_t *end,int32_t *prio) {
    uint8_t *a=ASSET(i);
    if((unsigned)GET(a,A_TRACK)!=t || !GET(a,A_PLAY))return 0;
    *start=GET(a,A_START);*end=GET(a,A_END);
    *prio=((GET(a,A_TAKE)&0xfffff)+1)*1024;
    return *end>*start;
}
static void op_span(const struct clip_op *o,int64_t *s,int64_t *e) {
    *s=o->kind==CLIP_PASTE ? o->at : o->in;
    *e=*s+(o->out-o->in);
}
/* What track tr sounds like between a and b (its layers below limit),
 * played on track t moved by shift. Newest layer first; the rest of the
 * window goes to the layers under it. */
static void visible(uint8_t *list,const struct clip_store *s,unsigned tr,int32_t limit,
                    int64_t a,int64_t b,int64_t shift,unsigned t,int depth) {
    while(a<b) {
        int32_t best=-1;int64_t bs=0,be=0;int kind=0;unsigned idx=0;
        for(unsigned i=0;i<ASSETS;i++) {
            int64_t x,y;int32_t p;
            if(!take(i,tr,&x,&y,&p) || p>=limit || p<=best || x>=b || y<=a)continue;
            best=p;bs=x;be=y;kind=0;idx=i;
        }
        for(unsigned k=0;s && k<s->n;k++) {
            const struct clip_op *o=&s->op[k];
            int64_t x,y;
            if(o->track!=tr || o->prio>=limit || o->prio<=best)continue;
            op_span(o,&x,&y);
            if(x>=b || y<=a)continue;
            best=o->prio;bs=x;be=y;kind=(int)o->kind;idx=k;
        }
        if(best<0)return;
        int64_t x=bs>a ? bs : a,y=be<b ? be : b;
        visible(list,s,tr,limit,a,x,shift,t,depth);     /* before the layer */
        if(kind==0) {
            if(tr==t || lane_entry(t,idx))add_seg(list,x+shift,y+shift,x-bs,(int32_t)idx);
        } else if(kind==(int)CLIP_PASTE && depth<DEPTH) {
            const struct clip_op *o=&s->op[idx];
            if(o->src<CLIP_TRACKS)
                visible(list,s,o->src,o->prio,x-o->at+o->in,y-o->at+o->in,shift+o->at-o->in,t,depth+1);
        }
        a=y;                                            /* after the layer */
    }
}

/* ---- clip fields (step 1 of the pointer clips, CLIP.md) ---- */
/* Definitions with their assets.xml keys (from loop_defs, pc_m4.c). */
void clip_defs(void *table) {
    DEF_INT(table,CLIP_ID_OFS,1,"Clip:",0,0x3fffffff,"trackofs");
    DEF_INT(table,CLIP_ID_LOOP,1,"Clip:",0,0x7fffffff,"trackloop");
}
/* The defaults of a take set (0x081202b8, type 6; stock 0x081209d4, branched
 * here): the stock five, then the clip fields. Every take gets them, also
 * when a project loads (all 1024 reset with room for 68 before assets.xml
 * is read), so stock saves and reads them. */
void clip_take_defaults(void *set) {
    SET_ADD(set,A_TRACK,0);SET_ADD(set,A_TAKE,0);SET_ADD(set,A_START,0);
    SET_ADD(set,A_END,0);SET_ADD(set,A_PLAY,0);
    SET_ADD(set,CLIP_ID_OFS,0);SET_ADD(set,CLIP_ID_LOOP,0);
}
__attribute__((naked)) void clip_take_defaults_shim(void) {
    __asm volatile("mov r0,r4\nbl clip_take_defaults\nldr r0,=0x08120539\nbx r0");  /* r4: set; r5: type */
}
static const char *file_of(unsigned i) {return *(const char *const *)(ASSET(i)+16u);}
static int same_file(unsigned a,unsigned b) {
    const char *x=file_of(a),*y=file_of(b);
    return x && y && x[0] && same(x,y);
}
/* The take that opens the file for track t: the first one with Play on and
 * the same file, so clips of one file on one track share a stream. */
static unsigned file_owner(unsigned i,unsigned t) {
    for(unsigned j=0;j<i;j++) {
        int64_t s,e;int32_t p;
        if(take(j,t,&s,&e,&p) && same_file(i,j))return j;
    }
    return i;
}
/* Track t has a take that needs more than stock: a start in its file, a
 * loop, or a file another take on the track plays. */
static int clipped(unsigned t) {
    for(unsigned i=0;i<ASSETS;i++) {
        int64_t s,e;int32_t p;
        if(!take(i,t,&s,&e,&p))continue;
        if(GET(ASSET(i),CLIP_ID_OFS) || (GET(ASSET(i),CLIP_ID_LOOP)&CLIP_LOOP_LEN) || file_owner(i,t)!=i)return 1;
    }
    return 0;
}
/* The play list from the clips: each take from its start in its file,
 * lap after lap when it loops, priority = take number as stock; segments
 * name the file's owner take. Then the lane entries of the other takes of a
 * shared file are dropped before stock opens streams for them (not yet
 * open: no stream to free, and Play stays on). */
static void clip_list(uint8_t *list,unsigned t) {
    SEG_CLEAR(list);
    unsigned n=0;
    for(unsigned i=0;i<ASSETS;i++) {
        int64_t s,e;int32_t p;
        if(!take(i,t,&s,&e,&p))continue;
        int64_t ofs=GET(ASSET(i),CLIP_ID_OFS);
        int64_t len=(uint32_t)GET(ASSET(i),CLIP_ID_LOOP)&CLIP_LOOP_LEN;
        unsigned own=file_owner(i,t);
        for(int64_t a=s;a<e && n<SEG_MAX;n++) {
            int64_t b=len && a+len<e ? a+len : e;
            struct seg g={a,b,ofs,(int32_t)(GET(ASSET(i),A_TAKE)&0xfffff),(int32_t)own,0,0};
            SEG_INSERT(list,&g);
            a=b;
        }
    }
    uint8_t *e=LANE(t);
    unsigned m=LANE_N(t),k=0;
    for(unsigned i=0;e && i<m;i++) {
        uint8_t *x=e+6u*i;
        unsigned asset=*(uint16_t *)x;
        if(asset<ASSETS && !x[4] && file_owner(asset,t)!=asset)continue;   /* shares its owner's stream */
        if(k!=i)for(unsigned b=0;b<6u;b++)e[6u*k+b]=x[b];
        k++;
    }
    if(e)LANE_N(t)=(uint16_t)k;
}

void clip_resolve(uint8_t *list,const uint16_t *track) {
    unsigned t=*track;
    struct clip_store *s=t<CLIP_TRACKS ? ops() : 0;
    int edited=0;
    for(unsigned k=0;s && k<s->n;k++)if(s->op[k].track==t)edited=1;
    if(edited) {
        SEG_CLEAR(list);
        visible(list,s,t,TOP,0,0x3fffffff,0,t,0);
    }
    int clip=!edited && t<CLIP_TRACKS && clipped(t);
    if(clip)clip_list(list,t);
    SEG_RESOLVE(list);
    if(t>=CLIP_TRACKS)return;
    if(s) {                         /* what the timeline shows for this track */
        unsigned n=0;
        if(edited) {
            struct seg *segs=*(struct seg **)list;
            const int16_t *idx=(const int16_t *)(list+4);
            int32_t used=*(const int32_t *)(list+0x208);
            for(int32_t r=0;r<used;r++) {
                const struct seg *g=&segs[idx[r]];
                int32_t a=(int32_t)g->start,b=(int32_t)g->end;
                if(n && s->view[t][n-1u].end==a)s->view[t][n-1u].end=b;
                else if(n<CLIP_VIEW){s->view[t][n].start=a;s->view[t][n].end=b;n++;}
            }
        }
        s->view_n[t]=(uint16_t)(edited ? n : CLIP_STOCK);
    }
    /* Keep the lane entries of this track's takes once it is edited or has
     * clips (a take sharing a file whose stream is already open), and
     * of other tracks' takes (left by a paste, also after its UNDO): stock
     * would turn their Play off. A slot stays until the project loads. */
    uint8_t *e=LANE(t);
    for(unsigned i=0;e && i<LANE_N(t);i++) {
        unsigned asset=*(uint16_t *)(e+6u*i);
        if(asset<ASSETS && (edited || clip || (unsigned)GET(ASSET(asset),A_TRACK)!=t))e[6u*i+5u]=1;
    }
}
__attribute__((naked)) void clip_resolve_shim(void) {
    __asm volatile("mov r1,r5\nb clip_resolve");      /* r5: &track (0x08124030) */
}

static void rebuild(unsigned t) {
    uint16_t tr=(uint16_t)t;
    TRACK_BUILD(SESSION,&tr);
}
static int32_t clamp(int64_t v) {
    return v<0 ? 0 : v>0x3fffffff ? 0x3fffffff : (int32_t)v;
}
/* EDIT page 2 buttons (edit_page_m4.c). On the selected track, with the
 * transport stopped. Returns 1 when something changed. */
int clip_button(unsigned which,struct clip_copy *cb) {
    if(PLAYING || RECORDING)return 0;
    struct clip_store *s=ops();
    if(!s)return 0;
    if(which==CLIP_B_UNDO) {
        if(!s->n)return 0;
        unsigned t=s->op[--s->n].track;
        store_save(s);
        rebuild(t);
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
    if(s->n>=CLIP_MAX)return 0;
    struct clip_op o={CLIP_CUT,(uint8_t)t,(uint8_t)t,0,clamp(tr.in),clamp(tr.out),clamp(tr.in),0};
    if(which==CLIP_B_PASTE) {
        if(!cb->valid || cb->track>=CLIP_TRACKS || cb->out<=cb->in)return 0;
        o.kind=CLIP_PASTE;o.src=(uint8_t)cb->track;o.in=clamp(cb->in);o.out=clamp(cb->out);o.at=clamp(tr.cursor);
    } else if(which!=CLIP_B_CUT || tr.out<=tr.in)return 0;
    /* under the next take ((take counter + 1) * 1024), after earlier edits */
    int32_t base=((GET(TAKES,0x165)&0xfffff)+1)*1024-1000;
    o.prio=base;
    if(s->n && s->op[s->n-1u].prio>=base && s->op[s->n-1u].prio<base+999)o.prio=s->op[s->n-1u].prio+1;
    s->op[s->n++]=o;
    store_save(s);
    rebuild(t);
    return 1;
}

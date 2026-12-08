/* Pointer clips (POINTER_CLIPS.md): takes that play a part of a file, and
 * COPY, CUT, PASTE, UNDO on EDIT page 2. Own M4 payload (src/clip4.ld,
 * 0x0809E000).
 *
 * A take (asset set at session+0xef8, 20 bytes each, 1024: Track ID 0x164,
 * Start / End Time 0x166 / 0x167 in ticks, take number 0x169, Play 0x16d,
 * file name at +16) gets two fields: its start in the file (0x86) and a loop
 * length with a pointer flag (0x87). Nothing is written to the WAV files:
 * a cut or pasted clip is a take with the same file name as its source.
 * Stock saves and reads the takes (assets.xml); this file only changes them.
 *
 * Play list: stock builds each track's list in 0x08124030(session, &track):
 * every take becomes a segment {start, end, file offset, priority = take
 * number, asset} (insert 0x08120114, at most 255); the resolver 0x0811fe7e
 * trims what lies under a newer take; the M7 player crossfades 256 samples
 * at each segment switch (0x08056e34). The track's lane (session +
 * track*276 + 0x5f0c, count +0x5f10; 6-byte entries {asset, slot, open,
 * used}) maps assets to stream slots (64 for the project, 0x08124004).
 * The resolver call (0x081241e4) comes here first: a track whose takes use
 * the clip fields or share a file builds from the takes, each from its start
 * in its file, lap after lap when it loops; takes of one file on one track
 * play through one stream. */
#include "clip_params.h"
#include "loop_params.h"
#define SESSION ((uint8_t *)0x300173d0u)
#define GET ((int (*)(void *,unsigned))0x08120235u)
#define PUT ((void (*)(void *,unsigned,int))0x08120265u)
#define SET_ADD ((void (*)(void *,unsigned,int))0x0812028fu)
#define DEF_INT ((void (*)(void *,unsigned,unsigned,const char *,int,int,const char *))0x08134c8du)
#define SEG_INSERT  ((void (*)(uint8_t *,const struct seg *))0x08120115u)
#define SEG_CLEAR   ((void (*)(uint8_t *))0x0811fe73u)
#define SEG_RESOLVE ((void (*)(uint8_t *))0x0811fe7fu)
#define TRACK_BUILD ((void (*)(uint8_t *,const uint16_t *))0x08124031u)
#define T_READ      ((void (*)(uint8_t *,struct transport *))0x08122419u)
#define PROJECT_NAME ((void (*)(uint8_t *,char *))0x08122459u)
/* first free take (empty name): copies the name, sets the track; 0: full */
#define TAKE_NEW    ((int (*)(uint8_t *,const char *,const uint16_t *,uint32_t *))0x08123219u)
/* stock: drop a take from the lanes (closing its stream), clear it, save
 * assets.xml, tell the UI, build its track again; the file stays */
#define TAKE_DROP   ((void (*)(uint8_t *,const uint32_t *))0x08126195u)
#define NAME_SET    ((void (*)(void *,const char *))0x0810526du)
#define ASSETS_SAVE ((void (*)(uint8_t *))0x08123455u)
#define ASSETS 1024u
#define ASSET(i) (SESSION+0xef8u+(i)*20u)
#define TAKES   (SESSION+0xee8u)           /* take counter 0x165 */
#define LANE(t)   (*(uint8_t **)(SESSION+(t)*276u+0x5f0cu))
#define LANE_N(t) (*(uint16_t *)(SESSION+(t)*276u+0x5f10u))
#define A_TRACK 0x164u
#define A_START 0x166u
#define A_END   0x167u
#define A_TAKE  0x169u
#define A_PLAY  0x16du
#define SELECTED (*(volatile uint16_t *)(SESSION+0x7398u))
#define PLAYING (SESSION[0x7408])
#define RECORDING (SESSION[0x73d7])
#define SEG_MAX 255u
struct seg {int64_t start,end,offset;int32_t prio,asset,extra,pad;};
_Static_assert(sizeof(struct seg)==40,"stock segment");
struct transport {int64_t cursor,play_from,in,out;uint8_t play_on,in_on,out_on,pad[5];};

static int same(const char *a,const char *b) {
    unsigned i=0;
    for(;a[i] && a[i]==b[i];i++);
    return a[i]==b[i];
}

/* ---- clip fields ---- */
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
static int used(unsigned i) {const char *n=file_of(i);return n && n[0];}
static int same_file(unsigned a,unsigned b) {return used(a) && used(b) && same(file_of(a),file_of(b));}
static int pointer(unsigned i);
static int32_t loop_of(unsigned i) {return (int32_t)((uint32_t)GET(ASSET(i),CLIP_ID_LOOP)&CLIP_LOOP_LEN);}
/* A take of track t that can play: a file, Play on, ended. */
static int take(unsigned i,unsigned t,int32_t *start,int32_t *end) {
    uint8_t *a=ASSET(i);
    if(!used(i) || (unsigned)GET(a,A_TRACK)!=t || !GET(a,A_PLAY))return 0;
    *start=GET(a,A_START);*end=GET(a,A_END);
    return *end>*start;
}
/* The take that opens the file for track t: one with an open stream on the
 * track if there is one, else the first; clips of one file share it. */
static unsigned file_owner(unsigned i,unsigned t) {
    uint8_t *e=LANE(t);
    for(unsigned k=0;e && k<LANE_N(t);k++) {
        unsigned a=*(uint16_t *)(e+6u*k);
        int32_t s,x;
        if(a<ASSETS && e[6u*k+4u] && take(a,t,&s,&x) && same_file(i,a))return a;
    }
    for(unsigned j=0;j<i;j++) {
        int32_t s,x;
        if(take(j,t,&s,&x) && same_file(i,j))return j;
    }
    return i;
}
/* Track t has a take that needs more than stock: a start in its file, a
 * loop, or a file another take on the track plays. */
static int clipped(unsigned t) {
    for(unsigned i=0;i<ASSETS;i++) {
        int32_t s,e;
        if(!take(i,t,&s,&e))continue;
        if(GET(ASSET(i),CLIP_ID_OFS) || loop_of(i) || file_owner(i,t)!=i)return 1;
    }
    return 0;
}
/* The play list from the clips; segments name the file's owner take. Then
 * the lane entries of the other takes of a shared file are dropped before
 * stock opens streams for them (not open: no stream to free; Play stays). */
static void clip_list(uint8_t *list,unsigned t) {
    SEG_CLEAR(list);
    unsigned n=0;
    for(unsigned i=0;i<ASSETS;i++) {
        int32_t s,e;
        if(!take(i,t,&s,&e))continue;
        int32_t ofs=GET(ASSET(i),CLIP_ID_OFS),len=loop_of(i);
        unsigned own=file_owner(i,t);
        for(int32_t a=s;a<e && n<SEG_MAX;n++) {
            int32_t b=len && a+len<e ? a+len : e;
            struct seg g={a,b,ofs,GET(ASSET(i),A_TAKE)&0xfffff,(int32_t)own,0,0};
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
    int clip=t<CLIP_TRACKS && clipped(t);
    if(clip)clip_list(list,t);
    SEG_RESOLVE(list);
    /* With clips, keep every lane entry of the track: stock would turn Play
     * off for a take whose stream the list no longer uses (a clip's owner
     * changed). A slot stays until the track is built without it. */
    uint8_t *e=LANE(t);
    for(unsigned i=0;clip && e && i<LANE_N(t);i++)e[6u*i+5u]=1;
}
__attribute__((naked)) void clip_resolve_shim(void) {
    __asm volatile("mov r1,r5\nb clip_resolve");      /* r5: &track (0x08124030) */
}

/* ---- edits ---- */
static struct clip_store *store(void) {
    uint32_t b=LOOP_LINE->ui_button;
    if(!b)return 0;
    struct clip_store *s=((struct edit_state *)(b+EDIT_BUTTONS*EDIT_BUTTON_BYTES))->store;
    if(!s || s->magic!=CLIP_MAGIC)return 0;
    char name[256];
    name[0]=0;
    PROJECT_NAME(SESSION,name);
    if(!same(name,s->project)) {                   /* another project: start over */
        unsigned i=0;
        for(;i<sizeof s->project-1u && name[i];i++)s->project[i]=name[i];
        s->project[i]=0;
        s->board_n=0;s->undo_n=0;s->names_n=0;
    }
    return s;
}
/* The pool index of a file name; CLIP_NONE when the pool is full. */
static unsigned name_of(struct clip_store *s,const char *n) {
    for(unsigned i=0;i<s->names_n;i++)if(same(s->names[i],n))return i;
    if(s->names_n>=CLIP_NAMES)return CLIP_NONE;
    unsigned i=0;
    for(;i<CLIP_NAME-1u && n[i];i++)s->names[s->names_n][i]=n[i];
    s->names[s->names_n][i]=0;
    return n[i] ? CLIP_NONE : s->names_n++;    /* longer names are not kept */
}
/* Remember take i as it is now, for UNDO of the current edit. */
static int remember(struct clip_store *s,unsigned i,int made) {
    if(s->undo_n>=CLIP_UNDO) {                     /* drop the oldest edit */
        uint32_t g=s->undo[0].group;
        unsigned k=0;
        while(k<s->undo_n && s->undo[k].group==g)k++;
        if(k>=s->undo_n)return 0;                  /* one edit fills it all */
        for(unsigned j=k;j<s->undo_n;j++)s->undo[j-k]=s->undo[j];
        s->undo_n-=k;
    }
    uint8_t *a=ASSET(i);
    struct clip_undo u={(uint16_t)i,CLIP_NONE,s->group,GET(a,A_TRACK),GET(a,A_START),GET(a,A_END),
        GET(a,A_TAKE),GET(a,A_PLAY),GET(a,CLIP_ID_OFS),GET(a,CLIP_ID_LOOP)};
    if(!made && (u.name=(uint16_t)name_of(s,file_of(i)))==CLIP_NONE)return 0;
    s->undo[s->undo_n++]=u;
    if(u.track>=0 && (unsigned)u.track<CLIP_TRACKS)s->touched|=1u<<u.track;
    return 1;
}
static void fields(unsigned i,int32_t start,int32_t end,int32_t ofs,int32_t loop) {
    uint8_t *a=ASSET(i);
    PUT(a,A_START,start);PUT(a,A_END,end);PUT(a,CLIP_ID_OFS,ofs);PUT(a,CLIP_ID_LOOP,loop);
}
/* A new take on track t playing file name from ofs; CLIP_NONE if none free. */
static unsigned make(struct clip_store *s,const char *name,unsigned t,int32_t take_no,
                     int32_t start,int32_t end,int32_t ofs,int32_t loop) {
    uint16_t tr=(uint16_t)t;
    uint32_t i=CLIP_NONE;
    if(end<=start || !TAKE_NEW(SESSION,name,&tr,&i) || i>=ASSETS)return CLIP_NONE;
    uint8_t *a=ASSET(i);
    PUT(a,A_TAKE,take_no);PUT(a,A_PLAY,1);
    fields(i,start,end,ofs,(int32_t)CLIP_POINTER|loop);
    if(!remember(s,i,1)) {                         /* no room to undo it */
        TAKE_DROP(SESSION,&i);
        return CLIP_NONE;
    }
    s->touched|=1u<<t;
    return i;
}
static int pointer(unsigned i) {return i<ASSETS && used(i) && (GET(ASSET(i),CLIP_ID_LOOP)&(int32_t)CLIP_POINTER);}
/* An edit never changes a recorded take: it goes inactive (Play off) and a
 * clip with all of it takes its place, which the edit then changes. Turning
 * the take on again brings back what the edit took out. Returns the clip;
 * CLIP_NONE if none could be made. */
static unsigned to_clip(struct clip_store *s,unsigned i) {
    if(pointer(i))return i;
    if(!remember(s,i,0))return CLIP_NONE;
    uint8_t *a=ASSET(i);
    const char *name=s->names[s->undo[s->undo_n-1u].name];
    unsigned j=make(s,name,(unsigned)GET(a,A_TRACK),GET(a,A_TAKE),GET(a,A_START),GET(a,A_END),
                    GET(a,CLIP_ID_OFS),loop_of(i));
    if(j!=CLIP_NONE)PUT(a,A_PLAY,0);
    return j;
}
/* Where take i plays its file at position p (inside the take). */
static int32_t file_at(unsigned i,int32_t p) {
    int32_t s=GET(ASSET(i),A_START),len=loop_of(i);
    return GET(ASSET(i),CLIP_ID_OFS)+(len ? (p-s)%len : p-s);
}
/* The newest take of track t heard at p; -1 if none. *until: where it stops
 * being heard (its end or lap, or a newer take starting). */
static int heard_at(unsigned t,int32_t p,int32_t *until) {
    int best=-1,bt=-1;
    for(unsigned i=0;i<ASSETS;i++) {
        int32_t s,e;
        if(!take(i,t,&s,&e) || p<s || p>=e)continue;
        int n=GET(ASSET(i),A_TAKE)&0xfffff;
        if(n>bt){bt=n;best=(int)i;}
    }
    int32_t u=0x3fffffff;
    for(unsigned i=0;i<ASSETS;i++) {
        int32_t s,e;
        if(!take(i,t,&s,&e) || e<=p)continue;
        if(s>p && s<u && (best<0 || (GET(ASSET(i),A_TAKE)&0xfffff)>bt))u=s;   /* newer on top, or the next one */
    }
    if(best>=0) {
        int32_t e=GET(ASSET(best),A_END),len=loop_of((unsigned)best);
        if(e<u)u=e;
        if(len) {
            int32_t lap=p+len-(p-GET(ASSET(best),A_START))%len;
            if(lap<u)u=lap;
        }
    }
    *until=u;
    return best;
}
/* The clipboard: what track t plays between a and b. Laps of a looping
 * clip that start on a lap stay one looping piece. */
static int copy(struct clip_store *s,unsigned t,int32_t a,int32_t b) {
    s->board_n=0;
    for(int32_t p=a;p<b;) {
        int32_t u;
        int i=heard_at(t,p,&u);
        if(u>b)u=b;
        if(i<0){p=u;continue;}
        int32_t len=loop_of((unsigned)i),loop=0;
        if(len && (p-GET(ASSET(i),A_START))%len==0) {         /* on a lap: as far as it is heard */
            int32_t e=GET(ASSET(i),A_END),q=p;
            while(q<e && q<b) {
                int32_t v;
                if(heard_at(t,q,&v)!=i)break;
                q=v<b ? v : b;
            }
            if(q-p>len){u=q;loop=len;}
        }
        unsigned name=name_of(s,file_of((unsigned)i));
        if(name==CLIP_NONE || s->board_n>=CLIP_BOARD)return 0;
        struct clip_piece *x=s->board_n ? &s->board[s->board_n-1u] : 0;
        int32_t ofs=file_at((unsigned)i,p);
        if(x && !loop && !x->loop && x->name==name && x->at+x->len==p-a && x->ofs+x->len==ofs)x->len+=u-p;
        else s->board[s->board_n++]=(struct clip_piece){p-a,u-p,ofs,loop,(uint16_t)name,0};
        p=u;
    }
    return 1;
}
/* CUT: takes of track t lose a..b; a recorded take goes inactive and its
 * clip is cut (to_clip). A clip across it splits in two, a clip inside goes. A part after b keeps its place in the file (and its laps:
 * a part lap first, then the rest looping). */
static void cut(struct clip_store *s,unsigned t,int32_t a,int32_t b) {
    for(unsigned i=0;i<ASSETS;i++) {
        int32_t st,e;
        if(!take(i,t,&st,&e) || e<=a || st>=b)continue;
        if(!pointer(i)) {
            if(st>=a && e<=b) {                      /* all of it: the take goes inactive */
                if(!remember(s,i,0))return;
                PUT(ASSET(i),A_PLAY,0);
                continue;
            }
            unsigned j=to_clip(s,i);                 /* the clip made from it comes later */
            if(j==CLIP_NONE)return;
            if(j>i)continue;
            i=j;                                     /* in a lower slot: cut it now */
        }
        if(!remember(s,i,0))return;
        int32_t ofs=GET(ASSET(i),CLIP_ID_OFS),len=loop_of(i),flag=GET(ASSET(i),CLIP_ID_LOOP)&(int32_t)CLIP_POINTER;
        int32_t no=GET(ASSET(i),A_TAKE);
        const char *name=s->names[s->undo[s->undo_n-1u].name];
        if(e>b) {                                   /* the part after b */
            int32_t part=len && (b-st)%len ? len-(b-st)%len : 0;   /* the rest of a lap */
            int32_t e1=part && b+part<e ? b+part : e;
            int32_t o1=file_at(i,b),l1=part ? 0 : len;
            if(st<a) {
                if(make(s,name,t,no,b,e1,o1,l1)==CLIP_NONE)return;
                PUT(ASSET(i),A_END,a);
            } else fields(i,b,e1,o1,flag|l1);
            if(e1<e && make(s,name,t,no,e1,e,ofs,len)==CLIP_NONE)return;   /* the laps after it */
        } else if(st<a)PUT(ASSET(i),A_END,a);       /* the part before a */
        else {
            uint32_t k=i;
            TAKE_DROP(SESSION,&k);                  /* all of it */
        }
    }
}
/* PASTE at p: one new take per piece, all with the next take number, so
 * they play on top. */
static void paste(struct clip_store *s,unsigned t,int32_t p) {
    int32_t no=GET(TAKES,0x165);
    PUT(TAKES,0x165,no+1);
    for(unsigned k=0;k<s->board_n;k++) {
        const struct clip_piece *x=&s->board[k];
        if(make(s,s->names[x->name],t,no,p+x->at,p+x->at+x->len,x->ofs,x->loop)==CLIP_NONE)return;
    }
}
/* UNDO: the takes of the last edit as they were, newest change first. */
static int undo(struct clip_store *s) {
    if(!s->undo_n)return 0;
    uint32_t g=s->undo[s->undo_n-1u].group;
    while(s->undo_n && s->undo[s->undo_n-1u].group==g) {
        struct clip_undo *u=&s->undo[--s->undo_n];
        uint32_t i=u->asset;
        if(u->track>=0 && (unsigned)u->track<CLIP_TRACKS)s->touched|=1u<<u->track;
        if(i<ASSETS && used(i) && (unsigned)GET(ASSET(i),A_TRACK)<CLIP_TRACKS)s->touched|=1u<<GET(ASSET(i),A_TRACK);
        if(u->name==CLIP_NONE) {                   /* the edit made it */
            if(i<ASSETS && used(i))TAKE_DROP(SESSION,&i);
            continue;
        }
        if(i<ASSETS && used(i) && u->loop<0) {      /* Make WAV: its own name back */
            NAME_SET(ASSET(i)+16u,s->names[u->name]);
            u->loop&=0x7fffffff;
            goto put;
        }
        if(i>=ASSETS || used(i)) {
            if(i<ASSETS && same(file_of(i),s->names[u->name]))goto put;   /* still there */
            uint16_t tr=(uint16_t)u->track;           /* its place was taken: a new one */
            if(!TAKE_NEW(SESSION,s->names[u->name],&tr,&i) || i>=ASSETS)continue;
        } else {
            NAME_SET(ASSET(i)+16u,s->names[u->name]);
        }
    put:
        PUT(ASSET(i),A_TRACK,u->track);PUT(ASSET(i),A_TAKE,u->take);PUT(ASSET(i),A_PLAY,u->play);
        fields(i,u->start,u->end,u->ofs,u->loop);
    }
    return 1;
}
/* EDIT page 2 buttons (edit_page_m4.c). On the selected track, with the
 * transport stopped. Returns 1 when something changed. */
int clip_button(unsigned which,struct clip_copy *unused) {
    (void)unused;
    if(PLAYING || RECORDING)return 0;
    struct clip_store *s=store();
    if(!s)return 0;
    unsigned t=SELECTED;
    struct transport tr;
    uint8_t *p=(uint8_t *)&tr;
    for(unsigned i=0;i<sizeof tr;i++)p[i]=0;
    T_READ(SESSION,&tr);
    int32_t a=tr.in<0 ? 0 : tr.in>0x3fffffff ? 0x3fffffff : (int32_t)tr.in;
    int32_t b=tr.out<0 ? 0 : tr.out>0x3fffffff ? 0x3fffffff : (int32_t)tr.out;
    int32_t at=tr.cursor<0 ? 0 : tr.cursor>0x3fffffff ? 0x3fffffff : (int32_t)tr.cursor;
    s->touched=0;
    s->group++;
    int done=0;
    if(which==CLIP_B_UNDO)done=undo(s);
    else if(t<CLIP_TRACKS) {
        if(which==CLIP_B_COPY)return b>a && copy(s,t,a,b) && s->board_n;
        if(which==CLIP_B_CUT && b>a && copy(s,t,a,b)){cut(s,t,a,b);done=1;}
        if(which==CLIP_B_PASTE && s->board_n){paste(s,t,at);done=1;}
    }
    for(unsigned k=0;k<CLIP_TRACKS;k++)
        if(s->touched>>k&1u) {
            uint16_t x=(uint16_t)k;
            TRACK_BUILD(SESSION,&x);
        }
    if(done) {
        SESSION[0x73a1]=1;                          /* project changed */
        ASSETS_SAVE(SESSION);                       /* as stock after a take */
    }
    return done;
}

/* ---- B page (Edit Configuration, stock list builder 0x081293ac) ----
 * Stock lists per track a header row, then a row per take: name (col 0,
 * 0x081233b0), "ACTIVE" when Play is on (col 2), rows coloured 4 (header)
 * and 20 (take); columns: 0 track name (on the first row of the track),
 * 1 take name, 2 ACTIVE. Here: the takes of a file stay together (in the
 * order the files first appear) and by start time; a clip (pointer) is
 * indented and drawn in colour 23; after the name, where it plays and its
 * laps. */
#define B_TAKES    ((void (*)(uint8_t *,const uint16_t *,uint8_t *))0x08121f4du)
#define B_NAME     ((int (*)(uint8_t *,const uint32_t *,char *))0x081233b1u)
#define B_COLOR    ((void (*)(uint8_t *,int,int))0x0813f951u)
#define B_ROW_TAKE 20
#define B_CLIP     23
static int by_time(void) {
    void *set=loop_transport_set();
    return set && GET(set,SORT_ID);
}
/* The track's takes (indices at +32, count at +0x220), stock order first,
 * then grouped by file and sorted by start (Sort Take), or only by start,
 * the newest first at the same start (Sort Time). */
void b_takes(uint8_t *session,const uint16_t *track,uint8_t *out) {
    B_TAKES(session,track,out);
    uint16_t *x=(uint16_t *)(out+32);
    unsigned n=*(uint16_t *)(out+0x220u);
    uint16_t rank[256];
    if(n>256u)n=256u;
    int flat=by_time();
    for(unsigned k=0;k<n;k++) {                 /* rank: the first take with its file */
        unsigned r=0;
        if(flat){rank[k]=0;continue;}
        r=k;
        for(unsigned j=0;j<k;j++)if(x[j]<ASSETS && x[k]<ASSETS && same_file(x[j],x[k])){r=rank[j];break;}
        rank[k]=(uint16_t)r;
    }
    for(unsigned k=1;k<n;k++) {                 /* insertion sort, stable */
        uint16_t v=x[k],rv=rank[k];
        int32_t sv=v<ASSETS ? GET(ASSET(v),A_START) : 0;
        unsigned j=k;
        int32_t nv=v<ASSETS ? GET(ASSET(v),A_TAKE)&0xfffff : 0;
        while(j && (rank[j-1u]>rv || (rank[j-1u]==rv && x[j-1u]<ASSETS && (GET(ASSET(x[j-1u]),A_START)>sv
               || (flat && GET(ASSET(x[j-1u]),A_START)==sv && (GET(ASSET(x[j-1u]),A_TAKE)&0xfffff)<nv))))) {
            x[j]=x[j-1u];rank[j]=rank[j-1u];j--;
        }
        x[j]=v;rank[j]=rv;
    }
}
static char *b_time(char *p,int32_t t) {
    int32_t bar=t/3840+1,beat=t%3840/960+1;
    char d[8];unsigned n=0;
    do{d[n++]=(char)('0'+bar%10);bar/=10;}while(bar && n<7u);
    while(n)*p++=d[--n];
    *p++=':';*p++=(char)('0'+beat);
    return p;
}
/* The name column (1): a clip indented under its file; after the name where
 * it plays, "start-end", and "x<laps>" for a looping clip. */
int b_name(uint8_t *session,const uint32_t *asset,char *buf) {
    int r=B_NAME(session,asset,buf);
    unsigned i=*asset;
    if(!r || i>=ASSETS || !used(i))return r;
    unsigned n=0;
    while(n<200u && buf[n])n++;
    if(pointer(i) && !by_time()) {               /* Sort Time: a flat list */
        buf[n+2u]=0;
        for(unsigned k=n;k;k--)buf[k+1u]=buf[k-1u];
        buf[0]=' ';buf[1]=' ';n+=2u;
    }
    char *p=buf+n;
    int32_t s=GET(ASSET(i),A_START),e=GET(ASSET(i),A_END),len=loop_of(i);
    *p++=' ';*p++=' ';
    p=b_time(p,s);*p++='-';p=b_time(p,e);
    if(len && e>s) {
        int32_t laps=(e-s+len-1)/len;
        char d[8];unsigned m=0;
        *p++=' ';*p++='x';
        do{d[m++]=(char)('0'+laps%10);laps/=10;}while(laps && m<7u);
        while(m)*p++=d[--m];
    }
    *p=0;
    return r;
}
#define B_HEARD    15                  /* white: heard now */
#define B_VIEW_TABLE 0x1a38u           /* the list in the B view */
#define B_VIEW_STALE 0x1a30u           /* set: the view builds its list again */
#define MS_NOW (*(volatile uint32_t *)0x3001eb3cu)
/* Take rows: a clip in the clip colour, what is heard now while playing in
 * white (the row's take from the table's row links). */
void b_color(uint8_t *table,int row,int color) {
    struct clip_store *s=store();
    if(s){s->b_view=(uint32_t)(table-B_VIEW_TABLE);s->b_page=SESSION[0x739a];}
    if(color==B_ROW_TAKE) {
        unsigned n=*(uint32_t *)(table+0x90154u);
        const int32_t *rows=(const int32_t *)(table+0x8c154u),*takes=(const int32_t *)(table+0x8e154u);
        for(unsigned k=0;k<n && k<2048u;k++) {
            if(rows[k]!=row)continue;
            int32_t i=takes[k];
            if(i>=0 && (unsigned)i<ASSETS) {
                if(pointer((unsigned)i))color=B_CLIP;
                unsigned tr=(unsigned)GET(ASSET(i),A_TRACK);
                if(s && PLAYING && tr<CLIP_TRACKS && s->b_heard[tr]==(uint16_t)i)color=B_HEARD;
            }
            break;
        }
    }
    B_COLOR(table,row,color);
}
/* From the M4 main loop (pc_m4.c): while the B page shows, 10 times a second
 * the take heard on each track; when one changes, the list is built again
 * (stock rebuild flag), which colours it. */
void clip_tick(void) {
    uint32_t b=LOOP_LINE->ui_button;
    if(!b)return;
    struct clip_store *s=((struct edit_state *)(b+EDIT_BUTTONS*EDIT_BUTTON_BYTES))->store;
    if(!s || s->magic!=CLIP_MAGIC || !s->b_view || SESSION[0x739a]!=s->b_page)return;
    uint32_t now=MS_NOW;
    if(now-s->b_last<100u)return;
    s->b_last=now;
    int32_t pos=0;
    if(PLAYING) {
        uint8_t *e=*(uint8_t **)0x3000a894u;
        int64_t p=*(volatile int64_t *)(e+0x78b0u);
        pos=p<0 ? 0 : p>0x3fffffff ? 0x3fffffff : (int32_t)p;
    }
    int changed=0;
    for(unsigned t=0;t<CLIP_TRACKS;t++) {
        int32_t u;
        int i=PLAYING ? heard_at(t,pos,&u) : -1;
        uint16_t h=i<0 ? (uint16_t)CLIP_NONE : (uint16_t)i;
        if(h!=s->b_heard[t]){s->b_heard[t]=h;changed=1;}
    }
    if(changed)((uint8_t *)s->b_view)[B_VIEW_STALE]=1;
}

/* ---- B page knobs and REP (stock vtable slot 0x0814b544, notify 0x08129a08) ----
 * Stock: every knob (event 50: knob at +12, clicks at +16) moves the list
 * selection; the selected take is at view+0x1a2c. Here knob 0 stays the
 * selection; on a selected take knob 1 moves its start, knob 2 its end
 * (the sound stays where it is, more or less of the file shows), knob 3
 * moves the whole take; by SNAP. On a looping take the start goes by whole
 * laps. REP - and + in the button bar set the laps (a take that does not
 * loop starts looping its whole length). Turns of one knob, or REP presses,
 * on one take are one UNDO. */
#define B_STOCK_NOTIFY ((int (*)(uint8_t *,const uint8_t *))0x08129a09u)
#define B_SELECTED 0x1a2cu
#define B_BUSY     0x1752u
#define K_START 1u
#define K_END   2u
#define K_MOVE  3u
#define K_LAPS  4u
static int32_t snap_grid(void) {
    static const int32_t grid[SNAP_COUNT]={3840,960,480,240,15};   /* Off: 1/64 */
    void *set=loop_transport_set();
    unsigned v=set ? (unsigned)GET(set,SNAP_ID) : 0u;
    return grid[v<SNAP_COUNT ? v : 0u];
}
static int32_t on_grid(int32_t t,int32_t g,int dir) {
    int32_t r=t/g*g;
    if(dir<0 && r<t)return r;               /* a step back first goes to the line */
    return r+dir*g;
}
static int b_selected(uint8_t *view) {
    int32_t i=*(const int32_t *)(view+B_SELECTED);
    return i>=0 && (uint32_t)i<ASSETS && used((unsigned)i) ? i : -1;
}
static void rep_show(uint8_t *view);
/* One change of the selected take: knob k (K_*) by d steps. */
static int b_change(uint8_t *view,unsigned k,int32_t d) {
    int32_t i=b_selected(view);
    struct clip_store *s;
    if(!d || view[B_BUSY] || i<0 || PLAYING || RECORDING || !(s=store()))return 0;
    uint32_t now=MS_NOW;
    s->touched=0;
    if(!pointer((unsigned)i)) {                  /* a recorded take: its clip changes */
        s->group++;
        unsigned j=to_clip(s,(unsigned)i);
        if(j==CLIP_NONE)return 1;
        i=(int32_t)j;
        *(int32_t *)(view+B_SELECTED)=i;
        s->k_asset=(uint32_t)i;s->k_knob=k;s->k_time=now;
    }
    uint8_t *a=ASSET(i);
    int32_t st=GET(a,A_START),e=GET(a,A_END),len=loop_of((unsigned)i),g=snap_grid();
    int32_t ofs=GET(a,CLIP_ID_OFS),flag=GET(a,CLIP_ID_LOOP)&(int32_t)CLIP_POINTER;
    if(s->k_asset!=(uint32_t)i || s->k_knob!=k || now-s->k_time>1500u || !s->undo_n) {
        s->group++;
        if(!remember(s,(unsigned)i,0))return 1;
    }
    s->k_asset=(uint32_t)i;s->k_knob=k;s->k_time=now;
    int dir=d>0 ? 1 : -1;
    for(int32_t n=d>0 ? d : -d;n;n--) {
        if(k==K_LAPS) {
            if(!len)len=e-st;
            int32_t laps=(e-st+len-1)/len+dir;
            if(laps<1)laps=1;
            e=st+laps*len;
        } else if(k==K_MOVE) {
            int32_t to=on_grid(st,g,dir);
            if(to<0)to=0;
            e+=to-st;st=to;
        } else if(k==K_END) {
            int32_t to=on_grid(e,g,dir);
            if(to>st)e=to;
        } else if(len) {                     /* start of a loop: whole laps */
            int32_t to=st+dir*len;
            if(to>=0 && to<e)st=to;
        } else {                             /* start: the sound stays */
            int32_t to=on_grid(st,g,dir);
            if(to<0)to=0;
            if(to<e && ofs+(to-st)>=0){ofs+=to-st;st=to;}
        }
    }
    PUT(a,A_START,st);PUT(a,A_END,e);PUT(a,CLIP_ID_OFS,ofs);
    if(k==K_LAPS)PUT(a,CLIP_ID_LOOP,flag|len);
    uint16_t tr=(uint16_t)GET(a,A_TRACK);
    if(tr<CLIP_TRACKS)TRACK_BUILD(SESSION,&tr);
    SESSION[0x73a1]=1;
    ASSETS_SAVE(SESSION);
    view[B_VIEW_STALE]=1;                    /* the list shows it */
    rep_show(view);
    return 1;
}

/* REP in the stock button bar (y 182 from the bottom, 38 high): File 0..64,
 * - 64..112, the laps 112..176, + 176..224, Learn 224..320. The stock bar
 * lays out File and Learn on event 212 (through this notify); they are
 * placed again after it. The buttons are children of the view. */
#define B_FILE  0x16bcu
#define B_LEARN 0x175cu
#define B_LAYOUT_EV 212u
#define REP_MINUS 0x1b0u
#define REP_VALUE 0x1b1u
#define REP_PLUS  0x1b2u
#define BUTTON_BYTES 160u
#define BUTTON_ID 0x14u
#define ALLOC        ((uint8_t *(*)(unsigned,unsigned))0x08103129u)
#define BUTTON_CTOR  ((void (*)(uint8_t *))0x08138155u)
#define BUTTON_RECT  ((void (*)(uint8_t *,const int *))0x08137d05u)
#define BUTTON_TEXT  ((void (*)(uint8_t *,const char *))0x0813820du)
#define ADD_CHILD    ((void (*)(uint8_t *,uint8_t *))0x0813a345u)
static uint8_t *rep_button(unsigned n) {
    struct clip_store *s=store();
    return s && s->b_rep ? (uint8_t *)s->b_rep+n*BUTTON_BYTES : 0;
}
static void rep_show(uint8_t *view) {
    uint8_t *v=rep_button(1);
    if(!v)return;
    char t[8];char *p=t;
    int32_t i=b_selected(view);
    if(i>=0) {
        int32_t st=GET(ASSET(i),A_START),e=GET(ASSET(i),A_END),len=loop_of((unsigned)i);
        int32_t laps=len && e>st ? (e-st+len-1)/len : 1;
        char d[6];unsigned m=0;
        *p++='x';
        do{d[m++]=(char)('0'+laps%10);laps/=10;}while(laps && m<5u);
        while(m)*p++=d[--m];
    }
    *p=0;
    BUTTON_TEXT(v,t);
}
static void rep_layout(uint8_t *view) {
    struct clip_store *s=store();
    if(!s)return;
    if(!s->b_rep) {
        uint8_t *b=ALLOC(3u*BUTTON_BYTES,1);
        if(!b)return;
        for(unsigned n=0;n<3u*BUTTON_BYTES;n++)b[n]=0;
        static const char *const text[3]={"-","","+"};
        for(unsigned n=0;n<3u;n++) {
            uint8_t *x=b+n*BUTTON_BYTES;
            BUTTON_CTOR(x);
            ADD_CHILD(view,x);
            BUTTON_TEXT(x,text[n]);
            *(uint32_t *)(x+BUTTON_ID)=REP_MINUS+n;
        }
        s->b_rep=(uint32_t)b;
    }
    static const int r[5][4]={{0,182,64,38},{64,182,48,38},{112,182,64,38},{176,182,48,38},{224,182,96,38}};
    BUTTON_RECT(view+B_FILE,r[0]);
    for(unsigned n=0;n<3u;n++)BUTTON_RECT(rep_button(n),r[n+1u]);
    BUTTON_RECT(view+B_LEARN,r[4]);
    rep_show(view);
}
int b_notify(uint8_t *view,const uint8_t *ev) {
    unsigned type=*(const uint16_t *)ev,k=*(const uint16_t *)(ev+12);
    if(type==50u && k>=1u && k<=3u && b_change(view,k==1u ? K_START : k==2u ? K_END : K_MOVE,*(const int16_t *)(ev+16)))
        return 0;
    int r=B_STOCK_NOTIFY(view,ev);
    if(type==B_LAYOUT_EV)rep_layout(view);
    else rep_show(view);
    return r;
}

/* ---- B page File menu (stock: Add 17, Remove 0x12a, Rename 0x129, Delete
 * 0x128, added with 0x0813dd90; picks reach the event handler 0x08129790,
 * vtable slot 0x0814b540, as event 2 with the id at +12) ----
 * "Sort" after Delete switches the list between Take and Time; saved with
 * the project (transport set, "transsort"). */
#define MENU_ADD     ((void (*)(void *,const char *,unsigned,int))0x0813dd91u)
#define MENU_SHOW    ((void (*)(void *,int))0x0813dc67u)
#define PANEL_SHOW   ((void (*)(void *,int))0x08138221u)
#define B_STOCK_EVENT ((int (*)(uint8_t *,const uint8_t *))0x08129791u)
#define B_MENU_SORT  0x12bu
#define B_MENU_WAV   0x1b3u
void b_menu(void *menu,const char *label,unsigned id,int c) {
    MENU_ADD(menu,label,id,c);
    MENU_ADD(menu,"Sort",B_MENU_SORT,c);
    MENU_ADD(menu,"Make WAV",B_MENU_WAV,c);
}

/* ---- Make WAV (File menu): the selected clip gets a file of its own ----
 * The part of the file the clip plays (one lap of a looping clip) is copied
 * to "<file>-L<n>.wav" next to it, with the stock 512-byte header (fmt,
 * JUNK to 504, data at 512). The clip then plays it from its start, as an
 * ordinary take (no pointer colour, no indent; a looping clip keeps its
 * laps). Stock FatFs on the M4 main loop, which also runs the file work, so
 * the calls do not overlap it; take names are relative to the project
 * folder (".\01-DRUMS-00003.wav"). Ticks to samples at the project tempo
 * (0x85 in the set at session+0xe68), as playback: rate / (bpm * 16). UNDO
 * gives the clip back; the new file stays (Del unused WAVs). */
#define WAV_WORK 10240u               /* wav_copy's files and buffer */
int wav_copy(const char *src,char *name,int32_t ofs,int32_t len,int32_t bpm,uint8_t *work);   /* wav4, --defsym */
static int make_wav(struct clip_store *s,unsigned i) {
    if(!s->wav_buf && !(s->wav_buf=(uint32_t)ALLOC(WAV_WORK,1)))return 0;
    uint8_t *a=ASSET(i);
    int32_t st=GET(a,A_START),e=GET(a,A_END),len=loop_of(i);
    char name[CLIP_NAME];
    if(!wav_copy(file_of(i),name,GET(a,CLIP_ID_OFS),len ? len : e-st,GET(SESSION+0xe68u,0x85u),(uint8_t *)s->wav_buf))return 0;
    s->group++;
    if(!remember(s,i,0))return 0;
    s->undo[s->undo_n-1u].loop|=(int32_t)0x80000000;   /* UNDO renames it in place */
    NAME_SET(a+16,name);PUT(a,CLIP_ID_OFS,0);PUT(a,CLIP_ID_LOOP,len);
    return 1;
}
int b_event(uint8_t *view,const uint8_t *ev) {
    unsigned id=*(const uint16_t *)(ev+12);
    if(*(const uint16_t *)ev==2u && (id==REP_MINUS || id==REP_PLUS)) {
        b_change(view,K_LAPS,id==REP_PLUS ? 1 : -1);
        return 0;
    }
    if(*(const uint16_t *)ev==2u && id==REP_VALUE)return 0;
    if(*(const uint16_t *)ev==2u && id==B_MENU_WAV) {
        int32_t i=b_selected(view);
        struct clip_store *s=store();
        MENU_SHOW(view+0x3acu,1);
        PANEL_SHOW(view+0x16bcu,0);
        if(s && i>=0 && pointer((unsigned)i) && !PLAYING && !RECORDING && make_wav(s,(unsigned)i)) {
            uint16_t tr=(uint16_t)GET(ASSET(i),A_TRACK);
            if(tr<CLIP_TRACKS)TRACK_BUILD(SESSION,&tr);
            SESSION[0x73a1]=1;
            ASSETS_SAVE(SESSION);
            view[B_VIEW_STALE]=1;
        }
        return 0;
    }
    if(*(const uint16_t *)ev!=2u || id!=B_MENU_SORT)return B_STOCK_EVENT(view,ev);
    void *set=loop_transport_set();
    if(set) {
        PUT(set,SORT_ID,!GET(set,SORT_ID));
        SESSION[0x73a1]=1;                       /* project changed */
    }
    MENU_SHOW(view+0x3acu,1);                    /* closes the menu, as stock after a pick */
    PANEL_SHOW(view+0x16bcu,0);
    view[B_VIEW_STALE]=1;
    return 0;
}

/* ---- Del on the B page (stock 0x08126378: delete the file, then drop the
 * take) ----
 * The delete (0x0810a5d8, at 0x081263c8) comes here first: when another
 * take still plays the file (a clip), the file stays and only this take
 * goes. */
#define FILE_DELETE ((void (*)(void *,const char *))0x0810a5d9u)
#define STOCK_DEL   ((void (*)(uint8_t *,const uint32_t *))0x08126379u)
/* Delete on the B page (the call at 0x081299da): a recorded take that clips
 * still play stays, as the head of its clips, only turned off (its row
 * shows no ACTIVE); its file stays. Anything else as stock. */
void clip_del(uint8_t *session,const uint32_t *asset) {
    unsigned i=*asset;
    if(i<ASSETS && used(i) && !pointer(i)) {
        for(unsigned j=0;j<ASSETS;j++) {
            if(j==i || !pointer(j) || !same_file(i,j))continue;
            PUT(ASSET(i),A_PLAY,0);
            uint16_t t=(uint16_t)GET(ASSET(i),A_TRACK);
            if(t<CLIP_TRACKS)TRACK_BUILD(session,&t);
            session[0x73a1]=1;
            ASSETS_SAVE(session);
            return;
        }
    }
    STOCK_DEL(session,asset);
}
void clip_delete(void *fs,const char *path,const uint32_t *asset) {
    unsigned i=*asset;
    for(unsigned j=0;i<ASSETS && j<ASSETS;j++)
        if(j!=i && same_file(i,j))return;   /* still in use */
    FILE_DELETE(fs,path);
}
__attribute__((naked)) void clip_delete_shim(void) {
    __asm volatile("mov r2,r4\nb clip_delete");       /* r4: &take (0x08126378) */
}

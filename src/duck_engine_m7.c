/* FX return ducking, the audio-core part (duck_m7.h). Its own M7 payload
 * (src/duck7.ld, 0x0808A100), built before the delay, which calls it
 * (build.sh: --defsym, as the DJ EQ links to the gate and the delay). */
#include "duck_m7.h"
static inline void duck_keys(struct duck_bank *b) {
    uint32_t m=0;
    for(unsigned f=0;f<2;f++)if(duck_on(&b->fx[f]) && DUCK_SRC_IS_TRACK(b->fx[f].d_src))m|=1u<<(b->fx[f].d_src-DUCK_SRC_TRACK0);
    b->key_mask=m;
}
/* The link's flags: key tracks, and which FX need their block. */
static void duck_publish(struct duck_bank *b) {
    uint32_t f=b->key_mask&0xfffu;
    for(unsigned x=0;x<2u;x++)if(duck_on(&b->fx[x]) || b->fx[x].gain!=1.f)f|=DUCK_FLAG_FX(x);
    DUCK_LINK->flags=(uint16_t)f;
}
static inline void duck_keep(unsigned fx,unsigned which,int32_t v) {
    if(!which)DUCK_LINK->src[fx]=(int8_t)v;
    else if(which<DUCK_IDS)DUCK_LINK->keep[fx][which-1u]=duck_keep_value(which,v);
}
static inline int32_t duck_kept(unsigned fx,unsigned which) {
    volatile struct duck_link *k=DUCK_LINK;
    return which?duck_kept_value(which,k->keep[fx][which-1u]):(int32_t)k->src[fx];
}
static struct duck_bank *duck_bank_checked(void);
static void duck_param(struct duck_bank *b,unsigned fx,unsigned which,int32_t value) {
    struct duck_fx *d=&b->fx[fx];
    duck_set(d,which,value);
    if(which==0 && DUCK_SRC_IS_MIDI(d->d_src))d->midi_seen=b->midi_count[d->d_src-DUCK_SRC_MIDI0];
    if(which<DUCK_IDS)duck_keep(fx,which,d->p[which]);
    duck_keys(b);
    duck_publish(b);
}
/* An FX1 duck setting from the delay's queue. */
void duck_event1(unsigned id,int32_t value) {
    struct duck_bank *b=duck_bank_checked();
    int w=duck_which(0,id);
    if(b && w>=0)duck_param(b,0,(unsigned)w,value);
}
/* The block from the allocator, once per boot (delay constructor). Never
 * asks past the arena's limit: the stock allocator asserts there. Settings
 * kept in backup SRAM from before are applied until the project sends its
 * own (it does on load); without them the ducks start Off. */
static __attribute__((noinline,unused)) void duck_fill(struct duck_bank *b,int kept) {
    uint32_t *w=(uint32_t *)b;
    for(unsigned i=0;i<sizeof *b/4u;i++)w[i]=0;
    for(unsigned f=0;f<2;f++) {
        duck_reset(&b->fx[f]);
        if(kept)for(unsigned i=0;i<DUCK_IDS;i++)duck_set(&b->fx[f],i,duck_kept(f,i));
    }
    b->magic=DUCK_BANK_MAGIC;
    duck_keys(b);
    duck_publish(b);
}
void duck_allocate(void) {
    volatile struct duck_link *k=DUCK_LINK;
    int kept=k->magic==DUCK_LINK_MAGIC;
    k->magic=0;k->bank=0;k->flags=0;
    uint32_t cursor=*(volatile uint32_t *)0x24000004u;
    uint32_t limit=*(volatile uint32_t *)0x24000000u;
    if(cursor>=0xc0000000u && cursor<=limit && limit<=0xc3400000u && DUCK_ALLOC<=limit-cursor) {
        struct duck_bank *b=((struct duck_bank *(*)(unsigned))0x080412a5u)(DUCK_ALLOC);
        if(b) {
            duck_fill(b,kept);
            if(!kept)for(unsigned f=0;f<2;f++)for(unsigned i=0;i<DUCK_IDS;i++)duck_keep(f,i,b->fx[f].p[i]);
            k->bank=b;k->magic=DUCK_LINK_MAGIC;
        }
    }
}
/* A block found cleared after boot (the Freeze state's G8 case): set it up
 * again from the kept settings. Cheap check, once per delay block. */
static struct duck_bank *duck_bank_checked(void) {
    volatile struct duck_link *k=DUCK_LINK;
    if(k->magic!=DUCK_LINK_MAGIC)return 0;
    struct duck_bank *b=k->bank;
    if((uint32_t)b<0xc0000000u || (uint32_t)b>=0xc3400000u)return 0;
    if(b->magic!=DUCK_BANK_MAGIC)duck_fill(b,1);
    return b;
}
/* Clock steps from the transport, as the Out 2 clock and Stasis read it:
 * ctx[0] is the transport, +0x30 its tick at the block start (960 per
 * quarter), +0x38 nonzero while playing; 0x08058910 turns a tick into a
 * sample offset from the block start. Only while playing. */
static const uint16_t duck_ticks[5]={240,480,960,1920,3840};
static inline unsigned duck_mod(int64_t pos,unsigned step) {
    uint64_t a=pos<0?(uint64_t)-pos:(uint64_t)pos;
    unsigned hi=(unsigned)(a>>32)%step,lo=(unsigned)a%step;
    unsigned r=(hi*((0xffffffffu%step+1u)%step)+lo)%step;
    return pos<0 && r?step-r:r;
}
static __attribute__((noinline,unused)) void duck_clock(struct duck_fx *d,void *ctx,unsigned n) {
    uint32_t t0=*(uint32_t *)ctx;
    if(!((t0>=0x20000000u && t0<0x2001ffc0u) || (t0>=0x24000000u && t0<0x2407ffc0u) || (t0>=0x30000000u && t0<0x30047fc0u)))return;
    uint8_t *tr=(uint8_t *)t0;
    if(!tr[0x38]){d->trig_tick=0xffffffffu;return;}
    int64_t pos=*(const int64_t *)(tr+0x30);
    unsigned step=duck_ticks[d->d_src-DUCK_SRC_CLOCK0];
    unsigned r=duck_mod(pos,step);
    int64_t t=pos+(r?(int64_t)(step-r):0);
    int off=((int (*)(void *,const int64_t *))0x08058911u)(tr,&t);
    if(off>=0 && off<(int)n && (uint32_t)t!=d->trig_tick){d->trig_tick=(uint32_t)t;duck_trigger(d);}
}
/* One FX return block: triggers, envelope, gain on the bus. */
static __attribute__((noinline,unused)) void duck_run(struct duck_bank *b,unsigned fx,void *ctx,struct duck_bus *bus) {
    struct duck_fx *d=&b->fx[fx];
    if(!duck_on(d) && d->gain==1.f)return;
    unsigned n=((unsigned (*)(void *))0x0804cd41u)(bus);
    if(n>32u)n=32u;
    if(!n)return;
    if(duck_on(d)) {
        if(DUCK_SRC_IS_TRACK(d->d_src))duck_key(d,b->peak[d->d_src-DUCK_SRC_TRACK0]);
        else if(DUCK_SRC_IS_CLOCK(d->d_src))duck_clock(d,ctx,n);
        else if(DUCK_SRC_IS_MIDI(d->d_src)) {
            uint32_t c=b->midi_count[d->d_src-DUCK_SRC_MIDI0];
            if(c!=d->midi_seen){d->midi_seen=c;duck_trigger(d);}
        }
    }
    float g0,g1;
    int scale=duck_block(d,n,&g0,&g1);
    if(!duck_on(d) && d->gain==1.f)duck_publish(b);   /* settled: the node stops calling */
    if(!scale || bus->silent || !bus->l)return;
    duck_apply(bus->l,bus->stereo?bus->r:0,n,g0,g1);
}
/* FX1 return, at the end of the delay block. The reverb runs before the
 * delay, so the key peaks are cleared here, after both FX have read them; a
 * track that stops being measured cannot hold a duck. */
void duck_fx1(uint8_t *obj,void *ctx) {
    struct duck_bank *b=duck_bank_checked();
    if(!b)return;
    unsigned port=(*(unsigned (**)(void *))(*(uint32_t *)obj+0x54))(obj);
    duck_run(b,0,ctx,((struct duck_bus *(*)(void *,unsigned))0x0805331du)(ctx,port));
    for(uint32_t m=b->key_mask,ch=0;m;m>>=1,ch++)if(m&1u)b->peak[ch]=0.f;
}
/* FX2 return: the reverb (stock styles and Gazer) ends by calling its next
 * node through obj+8; for that call obj+8 points at a proxy node that ducks
 * the reverb's bus and then calls the real next node (the DJ EQ's
 * technique). With the duck Off and settled, the proxy is not linked. */
static unsigned duck_proxy_process(uint8_t *self,void *ctx) {
    struct duck_proxy *p=(struct duck_proxy *)self;
    struct duck_bank *b=duck_bank();
    if(b)duck_run(b,1,ctx,((struct duck_bus *(*)(void *,unsigned))0x0805331du)(ctx,p->port));
    uint8_t *next=p->next;
    return next?(*(duck_node_fn **)next)[3](next,ctx):1;
}
static const duck_node_fn duck_proxy_vtable[4]={0,0,0,duck_proxy_process};   /* slot 3 (+0xc): process */
struct duck_event {uint8_t type,pad[11];uint16_t id,reserved;int32_t value;uint32_t tail;};
unsigned duck_reverb(uint8_t *obj,void *ctx,duck_node_fn inner) {
    struct duck_bank *b=duck_bank_checked();
    if(b) {
        void *q=((void *(*)(void *,unsigned))0x080532d5u)(ctx,*(uint32_t *)(obj+0x18));
        struct duck_event ev;
        for(unsigned i=0;((int (*)(void *,unsigned,void *))0x0804e1b9u)(q,i,&ev);i++)
            if(ev.type==0x39){int w=duck_which(1,ev.id);if(w>=0)duck_param(b,1,(unsigned)w,ev.value);}
    }
    if(!b || (!duck_on(&b->fx[1]) && b->fx[1].gain==1.f))return inner(obj,ctx);
    struct duck_proxy *p=&b->proxy;
    p->vtable=duck_proxy_vtable;
    p->port=(*(unsigned (**)(void *))(*(uint32_t *)obj+0x54))(obj);
    uint8_t **link=(uint8_t **)(obj+8);
    p->next=*link;*link=(uint8_t *)p;
    unsigned result=inner(obj,ctx);
    *link=p->next;
    return result;
}

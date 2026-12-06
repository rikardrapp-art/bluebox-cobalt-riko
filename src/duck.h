#ifndef BLUEBOX_DUCK_H
#define BLUEBOX_DUCK_H
/* FX return ducking (FX1 delay and FX2 reverb), the DSP part. No hardware
 * access here: the audio core hooks (duck_m7.h) feed it key levels, clock
 * and MIDI triggers, and apply its gain to the FX return bus.
 *
 * Per block (at most 32 frames): triggers first, then duck_step moves the
 * envelope (linear attack, hold, exponential release) and gives the gain at
 * the end of the block; duck_apply ramps the bus from the previous block's
 * gain to that one, so a gain change never clicks. Off (Src Off or Depth 0)
 * settles at exactly 1 and then costs nothing. */
#include <stdint.h>
#include "duck_params.h"
#define DUCK_FS 48.f          /* samples per ms */
enum {DUCK_P_SRC,DUCK_P_THR,DUCK_P_DEPTH,DUCK_P_ATTACK,DUCK_P_HOLD,DUCK_P_RELEASE};
struct duck_fx {
    int32_t p[DUCK_IDS];      /* raw parameter values, as on the M4: Src, Thresh, Depth, Attack, Hold, Release */
    float thr_lin;            /* threshold as a linear peak level */
    float env;                /* 0..1 */
    float gain;               /* gain at the end of the last block */
    int32_t hold_left;        /* samples */
    uint32_t attacking;
    uint32_t midi_seen;       /* MIDI note count already acted on */
    uint32_t trig_tick;       /* last clock tick that fired (low 32 bits) */
};
#define d_src p[DUCK_P_SRC]
#define d_thr p[DUCK_P_THR]
#define d_depth p[DUCK_P_DEPTH]
#define d_attack p[DUCK_P_ATTACK]
#define d_hold p[DUCK_P_HOLD]
#define d_release p[DUCK_P_RELEASE]
/* Out of line: one copy per payload, whoever calls it. */
static __attribute__((noinline,unused)) float duck_exp2(float x) {
    if(x< -126.f)return 0.f;
    if(x>126.f)x=126.f;
    float fl=(float)(int)x;
    if(fl>x)fl-=1.f;
    float f=x-fl;
    float p=1.f+f*(.6931472f+f*(.2402265f+f*(.0555041f+f*(.0096181f+f*.0013334f))));
    union{float f;uint32_t u;} v={p};
    v.u+=(uint32_t)((int)fl)<<23;
    return v.f;
}
static const int32_t duck_range[DUCK_IDS][3]={   /* min, max, default */
    {0,DUCK_SRC_COUNT-1,DUCK_SRC_OFF},{DUCK_THR_MIN,DUCK_THR_MAX,DUCK_THR_DEFAULT},{0,1000,DUCK_DEPTH_DEFAULT},
    {DUCK_ATTACK_MIN,DUCK_ATTACK_MAX,DUCK_ATTACK_DEFAULT},{DUCK_HOLD_MIN,DUCK_HOLD_MAX,DUCK_HOLD_DEFAULT},
    {DUCK_RELEASE_MIN,DUCK_RELEASE_MAX,DUCK_RELEASE_DEFAULT}};
/* which: 0 Src, 1 Thresh, 2 Depth, 3 Attack, 4 Hold, 5 Release. */
static __attribute__((noinline,unused)) void duck_set(struct duck_fx *d,unsigned which,int32_t value) {
    if(which>=DUCK_IDS)return;
    const int32_t *r=duck_range[which];
    value=value<r[0]?r[0]:value>r[1]?r[1]:value;
    if(which==DUCK_P_SRC && value!=d->d_src){d->attacking=0;d->hold_left=0;d->trig_tick=0xffffffffu;}
    d->p[which]=value;
    /* 10^(dB/20) = 2^(dB*0.1660964) */
    if(which==DUCK_P_THR)d->thr_lin=duck_exp2((float)value*(.16609640f/1000.f));
}
static inline void duck_reset(struct duck_fx *d) {
    d->env=0.f;d->gain=1.f;d->hold_left=0;d->attacking=0;d->midi_seen=0;d->trig_tick=0xffffffffu;
    for(unsigned i=0;i<DUCK_IDS;i++){d->p[i]=0;duck_set(d,i,duck_range[i][2]);}
}
static inline int duck_on(const struct duck_fx *d){return d->d_src!=DUCK_SRC_OFF && d->d_depth>0;}
/* At least one sample, so a trigger always holds the floor for the block
 * it lands in (Hold 0 with an instant attack still reaches full depth). */
static inline int32_t duck_hold_samples(const struct duck_fx *d){int32_t h=(int32_t)((float)d->d_hold*DUCK_FS);return h>0?h:1;}
/* A clock step or MIDI note: duck, hold, release. */
static inline void duck_trigger(struct duck_fx *d) {
    if(!duck_on(d))return;
    if(d->d_attack<=0)d->env=1.f;
    d->attacking=d->env<1.f;
    d->hold_left=duck_hold_samples(d);
}
/* A track key: ducked while its peak is at or above the threshold, then
 * held and released. */
static inline void duck_key(struct duck_fx *d,float peak) {
    if(!duck_on(d) || !(peak>=d->thr_lin))return;
    if(d->env<1.f && !d->attacking) {
        if(d->d_attack<=0)d->env=1.f;
        else d->attacking=1;
    }
    d->hold_left=duck_hold_samples(d);
}
/* Advance n frames; returns the gain for the end of this block. */
static inline float duck_step(struct duck_fx *d,unsigned n) {
    if(!duck_on(d)){d->env=0.f;d->attacking=0;d->hold_left=0;return 1.f;}
    if(d->attacking) {
        d->env+=(float)n/((float)d->d_attack*DUCK_FS);
        if(!(d->env<1.f)){d->env=1.f;d->attacking=0;}
    } else if(d->hold_left>0) {
        d->hold_left-=(int32_t)n;
    } else if(d->env>0.f) {
        /* time constant release/4.6: about 99 % recovered after Release ms
         * (exp(-x) = 2^(-x*log2(e)), 4.6*log2(e) = 6.6365) */
        d->env*=duck_exp2(-(float)n*6.6365f/((float)d->d_release*DUCK_FS));
        if(d->env<1e-4f)d->env=0.f;
    }
    return 1.f-(float)d->d_depth*(1.f/1000.f)*d->env;
}
/* Ramp from g0 to g1 over the block; a settled unity block is left alone. */
static inline void duck_apply(float *l,float *r,unsigned n,float g0,float g1) {
    if(g0==1.f && g1==1.f)return;
    if(!n)return;
    float dg=(g1-g0)/(float)n,g=g0;
    for(unsigned i=0;i+1<n;i++){g+=dg;if(l)l[i]*=g;if(r)r[i]*=g;}
    if(l)l[n-1]*=g1;
    if(r)r[n-1]*=g1;   /* the block ends exactly on g1 */
}
/* One block: returns 1 when the bus must be scaled (*g0 -> *g1). */
static inline int duck_block(struct duck_fx *d,unsigned n,float *g0,float *g1) {
    *g0=d->gain;
    *g1=duck_step(d,n);
    d->gain=*g1;
    return !(*g0==1.f && *g1==1.f);
}
#endif

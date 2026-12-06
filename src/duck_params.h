#ifndef BLUEBOX_DUCK_PARAMS_H
#define BLUEBOX_DUCK_PARAMS_H
/* FX return ducking: six settings for FX1 (delay set, cell 0x14) and six for
 * FX2 (reverb set, cell 0x15). Ids free both in the stock definition table
 * (tools/duck_free_ids.py on the official 1.5.2 image; test_saturation.py
 * checks) and in Cobalt, below 0x20a so the audio core's MIDI learn table
 * holds them. Not contiguous: most of 0x1f2..0x209 is taken in stock. */
#define DUCK_IDS 6u
#define DUCK_ID1(w) ((w)==0?0x1e1u:(w)==1?0x1e2u:(w)==2?0x1e3u:(w)==3?0x1e4u:(w)==4?0x1e5u:0x1f5u)   /* FX1: Src, Thresh, Depth, Attack, Hold, Release */
#define DUCK_ID2(w) ((w)==0?0x1f6u:(w)==1?0x151u:(w)==2?0x152u:(w)==3?0x153u:(w)==4?0x154u:0x156u)   /* FX2 */
#define DUCK_ID(fx,w) ((fx)?DUCK_ID2(w):DUCK_ID1(w))   /* a constant expression with constant arguments */
static const unsigned short duck_ids[2][6]={
    {DUCK_ID1(0),DUCK_ID1(1),DUCK_ID1(2),DUCK_ID1(3),DUCK_ID1(4),DUCK_ID1(5)},
    {DUCK_ID2(0),DUCK_ID2(1),DUCK_ID2(2),DUCK_ID2(3),DUCK_ID2(4),DUCK_ID2(5)}};
/* Which setting an id is for this FX (0..5), or -1. */
static inline int duck_which(unsigned fx,unsigned id) {
    for(unsigned i=0;i<DUCK_IDS;i++)if(duck_ids[fx][i]==id)return (int)i;
    return -1;
}
#define DUCK_IS1(id) (duck_which(0,(id))>=0)
#define DUCK_IS2(id) (duck_which(1,(id))>=0)
#define DUCK_IS(id) (DUCK_IS1(id) || DUCK_IS2(id))
/* FX2's ids as a cheap test for hot audio-core loops (0x155, inside the
 * range, is the reverb Style: callers that see it handle it first). */
#define DUCK_IS2_FAST(id) ((unsigned)(id)-0x151u<6u || (unsigned)(id)==0x1f6u)
/* Src: Off, a track's level (T1..T12), the transport clock (1/16 .. 1 bar,
 * while it plays) or a MIDI note-on on one channel (stock sidechain's three
 * trigger kinds). */
#define DUCK_SRC_OFF 0
#define DUCK_SRC_TRACK0 1      /* 1..12: track 1..12 */
#define DUCK_SRC_CLOCK0 13     /* 13..17: 1/16, 1/8, 1/4, 1/2, 1 bar */
#define DUCK_SRC_MIDI0 18      /* 18..33: MIDI channel 1..16 */
#define DUCK_SRC_COUNT 34
#define DUCK_SRC_IS_TRACK(s) ((unsigned)(s)-DUCK_SRC_TRACK0<12u)
#define DUCK_SRC_IS_CLOCK(s) ((unsigned)(s)-DUCK_SRC_CLOCK0<5u)
#define DUCK_SRC_IS_MIDI(s) ((unsigned)(s)-DUCK_SRC_MIDI0<16u)
/* Thresh in millidecibels (as the Gate), for track keys only. */
#define DUCK_THR_MIN (-60000)
#define DUCK_THR_MAX 0
#define DUCK_ATTACK_MIN 0
#define DUCK_ATTACK_MAX 500
#define DUCK_HOLD_MIN 0
#define DUCK_HOLD_MAX 1000
#define DUCK_RELEASE_MIN 10
#define DUCK_RELEASE_MAX 2000
#define DUCK_THR_DEFAULT (-24000)
#define DUCK_DEPTH_DEFAULT 600
#define DUCK_ATTACK_DEFAULT 5
#define DUCK_HOLD_DEFAULT 30
#define DUCK_RELEASE_DEFAULT 250
#endif

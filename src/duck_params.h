#ifndef BLUEBOX_DUCK_PARAMS_H
#define BLUEBOX_DUCK_PARAMS_H
/* FX return ducking: six settings for FX1 (delay set, cell 0x14) and six for
 * FX2 (reverb set, cell 0x15). Ids 0x1fd..0x208: free in Cobalt (the DJ
 * kill / filter-reset buttons end at 0x1fc, the PC map tags start at 0x20b)
 * and below 0x20a, so the audio core's MIDI learn table holds them. Free in
 * the stock definition table: to be confirmed by tests/test_saturation.py
 * against the official image. */
#define DUCK1_SRC 0x1fdu
#define DUCK2_SRC 0x203u
#define DUCK_IDS 6u
#define DUCK_ID(fx,which) ((fx)?DUCK2_SRC+(which):DUCK1_SRC+(which))   /* which: Src, Thresh, Depth, Attack, Hold, Release */
#define DUCK_IS1(id) ((unsigned)(id)-DUCK1_SRC<DUCK_IDS)
#define DUCK_IS2(id) ((unsigned)(id)-DUCK2_SRC<DUCK_IDS)
#define DUCK_IS(id) (DUCK_IS1(id) || DUCK_IS2(id))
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

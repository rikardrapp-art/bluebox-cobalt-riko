#ifndef BLUEBOX_DUCK_M7_H
#define BLUEBOX_DUCK_M7_H
/* FX return ducking on the M7: where the DSP in duck.h meets the audio graph.
 * Shared by three payloads, all M7 code:
 * - delay7 (delay_m7.c): calls the engine (duck_engine_m7.c, its own
 *   payload at 0x0808A100), which owns the state, takes the FX1 / FX2 settings from their
 *   queues and ducks both returns. FX1 at the end of the delay node,
 *   before it calls the next node; FX2 through a proxy node that the reverb
 *   tail-calls instead of its real next node (as the DJ EQ does on tracks),
 *   so stock styles and Gazer are ducked alike, after their own processing.
 * - gate7 (gate_m7.c): measures the peak of a track that is a duck key
 *   (the scan it already does for the Gate), once per block.
 * - synth7 (synth_m7.cc): counts note-ons per MIDI channel.
 * State: one SDRAM block from the stock boot-time bump allocator (taken in
 * the delay constructor, as Granular, Gazer and Freeze do). The link and a
 * copy of the twelve settings live in the M7-only backup-SRAM line
 * 0xe60..0xe7f (free: the delay state ends at 0xe60, the Freeze link starts
 * at 0xe80), so a cleared block is set up again with the last settings. */
#include "duck.h"
struct duck_proxy {const void *vtable;uint8_t pad[4];uint8_t *next;uint32_t port;};
struct duck_bank {
    uint32_t magic;
    struct duck_fx fx[2];          /* 0 FX1 delay, 1 FX2 reverb */
    uint32_t key_mask;             /* tracks the gate node measures for us */
    float peak[12];                /* this block's key peaks (gate node) */
    uint32_t midi_count[16];       /* note-ons per channel (synth MIDI hook) */
    struct duck_proxy proxy;
};
/* flags: bits 0..11 key tracks (the gate node measures them), bit 12 FX1
 * needs its block (on, or not yet back at unity), bit 13 the same for FX2.
 * The audio nodes test only these, so an idle duck costs a few loads.
 * src / keep: the twelve settings (Thresh in centi-dB), for a cleared block. */
#define DUCK_FLAG_FX(fx) (1u<<(12u+(fx)))
struct duck_link {uint32_t magic;struct duck_bank *bank;uint16_t flags;int8_t src[2];int16_t keep[2][DUCK_IDS-1u];};
#define DUCK_LINK ((volatile struct duck_link *)0x38800e60u)
#define DUCK_LINK_MAGIC 0x4455434bu
#define DUCK_BANK_MAGIC 0x44434b31u
#define DUCK_ALLOC ((sizeof(struct duck_bank)+31u)&~31u)
#ifdef __cplusplus
static_assert(sizeof(struct duck_link)==32,"duck link fills the 0xe60 line");
#else
_Static_assert(sizeof(struct duck_link)==32,"duck link fills the 0xe60 line");
#endif
static inline struct duck_bank *duck_bank(void) {
    volatile struct duck_link *k=DUCK_LINK;
    struct duck_bank *b=k->magic==DUCK_LINK_MAGIC?k->bank:0;
    if((uint32_t)b<0xc0000000u || (uint32_t)b>=0xc3400000u)return 0;   /* SDRAM arena only */
    return b->magic==DUCK_BANK_MAGIC?b:0;
}
/* Settings are kept as int16: Thresh in centi-dB (-6000..0). */
static inline int16_t duck_keep_value(unsigned which,int32_t v){return (int16_t)(which==1?v/10:v);}
/* One load, no magic check: every flag only gates a call that validates the
 * link and the bank itself (duck_peak, duck_fx1), so stale backup-SRAM bits
 * cost at most a scan, never wrong audio. duck_allocate clears them at boot. */
static inline uint32_t duck_flags(void){return ((const struct duck_link *)0x38800e60u)->flags;}
/* Is track ch a key? Re-read where needed, so callers keep nothing live. */
static inline int duck_is_key(unsigned ch){return (int)(duck_flags()>>ch&1u);}
static inline int32_t duck_kept_value(unsigned which,int16_t v){return which==1?(int32_t)v*10:(int32_t)v;}
struct duck_bus {uint32_t cap,frames;float *l,*r;uint8_t silent,stereo;};
/* Track key, from the gate node (only for a track in duck_flags()). */
static inline void duck_peak(unsigned ch,float peak) {
    struct duck_bank *b=duck_bank();
    if(b && ch<12u)b->peak[ch]=peak;
}
/* MIDI note-on, from the synth's MIDI hook. */
static inline void duck_midi(const uint8_t *m) {
    if((m[0]&0xf0u)!=0x90u || !m[2])return;
    struct duck_bank *b=duck_bank();
    if(b)b->midi_count[m[0]&15u]++;
}
/* The rest lives in its own payload (duck_engine_m7.c, src/duck7.ld); the
 * delay payload links to it (build.sh: --defsym). */
typedef unsigned (*duck_node_fn)(uint8_t *,void *);
void duck_event1(unsigned id,int32_t value);
void duck_allocate(void);
void duck_fx1(uint8_t *obj,void *ctx);
unsigned duck_reverb(uint8_t *obj,void *ctx,duck_node_fn inner);
#endif

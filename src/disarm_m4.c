/* Auto Disarm (DISARM.md). Own M4 payload (src/disarm4.ld, 0x0809B800).
 *
 * Stock: 0x08126160(session, playing) is the transport's play-state change;
 * when playback stops while recording (session+0x73d7) it calls the record
 * stop 0x08125fe8, which closes the takes and clears the recording flag.
 * That one call is redirected here. After the stock stop, with Auto Disarm
 * On (User Settings, PC_SETTINGS), every armed channel (id 0x162
 * chrecenable) is set to 0 through the stock parameter setter 0x08124b44,
 * the path a tap on a track's arm takes: it stores the value, sends it to
 * the M7 and refreshes the screens. It refuses arm changes while recording,
 * which is why this runs after the stop.
 *
 * Channels: 0..11 tracks (sets at session+0xc08+ch*48), 12..14 the inputs
 * (session+0xe78+(ch-12)*16). The other record stop, 0x08122cf8 (an abort,
 * e.g. on a load or an SD error), is left alone. */
#include <stdint.h>
#include "disarm_params.h"
#define SESSION     ((uint8_t *)0x300173d0u)
#define SETTINGS    (SESSION+0x737cu)
#define ARM_ID      0x162u
#define REC_STOP    ((void (*)(uint8_t *))0x08125fe9u)
#define SET_GET     ((int (*)(void *,unsigned))0x08120235u)
#define PARAM_SET   ((void (*)(uint8_t *,uint16_t *,unsigned,int,int))0x08124b45u)

static void *channel_set(unsigned ch) {
    return ch<12u ? SESSION+0xc08u+ch*48u : SESSION+0xe78u+(ch-12u)*16u;
}

void disarm_rec_stop(uint8_t *session) {
    REC_STOP(session);
    if(!SET_GET(SETTINGS,DISARM_ID))return;
    for(unsigned ch=0;ch<15u;ch++) {
        if(!SET_GET(channel_set(ch),ARM_ID))continue;
        uint16_t c=(uint16_t)ch;
        PARAM_SET(session,&c,ARM_ID,0,0);
    }
}

/* A punch take done while playing (DISARM.md, LOOP.md): the transport
 * switches from recording to playing. From the M4 main loop (pc_m4.c).
 *
 * The M7 transport (T = engine + 0x7880, the engine at *0x3000a894; the
 * play tick T+0x30 is the position the M4 already reads) counts samples to
 * PUNCH IN (T+0x180) and PUNCH OUT (T+0x184) when punch is on (T+0x17b);
 * its gate records only between them, and the loop ends a take at the jump
 * by setting the PUNCH OUT count to 0, or parks a take for the next lap with
 * both counts far ahead. Both counts at or below 0 while recording: the take
 * is done, nothing more is written. Then the stock record stop runs, as on a
 * transport stop but with the transport still playing (it closes the takes,
 * clears the recording flags and tells the M7), and Auto Disarm after it.
 * The stock stop ends each take at the play position: past PUNCH OUT, or
 * after the loop's jump just past PUNCH IN. A done take always ended at
 * PUNCH OUT (the gate closed there, or the loop ended it at the jump, the
 * lap's end), so its end is set there and its track built again. */
#define ENGINE      (*(uint8_t *volatile *)0x3000a894u)
#define T_OF_ENGINE 0x7880u
#define PLAYING     (SESSION[0x7408])
#define RECORDING   (SESSION[0x73d7])
#define REC_SLOT(k) (SESSION+0x5f00u+(k)*276u)   /* [0] recording, +8 its take */
#define REC_SLOTS   19u
#define SET_PUT     ((void (*)(void *,unsigned,int))0x08120265u)
#define TRACK_BUILD ((void (*)(uint8_t *,const uint16_t *))0x08124031u)
#define ASSETS_SAVE ((void (*)(uint8_t *))0x08123455u)
#define ASSET(i)    (SESSION+0xef8u+(i)*20u)
void disarm_tick(void) {
    if(!RECORDING || !PLAYING)return;
    uint8_t *e=ENGINE;
    if(!e)return;
    volatile uint8_t *T=e+T_OF_ENGINE;
    if(!T[0x17b])return;
    if(*(volatile int32_t *)(T+0x180)>0 || *(volatile int32_t *)(T+0x184)>0)return;
    int64_t out=*(volatile int64_t *)(T+0x170);
    uint16_t took[REC_SLOTS];
    for(unsigned k=0;k<REC_SLOTS;k++)
        took[k]=REC_SLOT(k)[0] ? *(uint16_t *)(REC_SLOT(k)+8) : 0xffffu;
    disarm_rec_stop(SESSION);
    int fixed=0;
    for(unsigned k=0;k<REC_SLOTS;k++) {
        unsigned i=took[k];
        if(i>=1024u || out<0 || out>0x3fffffff)continue;
        int32_t s=SET_GET(ASSET(i),0x166),x=SET_GET(ASSET(i),0x167);
        if((int32_t)out<=s || x==(int32_t)out)continue;
        SET_PUT(ASSET(i),0x167,(int32_t)out);
        uint16_t t=(uint16_t)SET_GET(ASSET(i),0x164);
        if(t<12u)TRACK_BUILD(SESSION,&t);
        fixed=1;
    }
    if(fixed)ASSETS_SAVE(SESSION);
}

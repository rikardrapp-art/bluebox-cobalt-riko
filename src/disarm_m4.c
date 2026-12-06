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

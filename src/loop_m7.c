/* Transport loop, audio-core part (LOOP.md). Own M7 payload (src/loop7.ld,
 * 0x0809A000).
 *
 * Stock per-block transport step 0x08058230(T, frames) is called once per
 * block by the engine (0x08051ec4), before any node runs: it advances the
 * sample count and sets T+0x30, the tick at this block's start (960 per
 * quarter), while T+0x38 says the transport plays. The call is redirected
 * here. After the stock step, when the loop is on and this block crossed the
 * loop end, the transport is moved with the stock seek 0x08058718(T, &tick):
 * the same move a touch on the EDIT timeline makes (Cursor Pos, id 0x182).
 * So every node, track and stream sees the loop start in this very block.
 *
 * The seek ignores a target equal to its last one (T+0x158) while playing;
 * each lap usually lands on the same tick, so the last target is cleared
 * first. The ticks past the end are carried over, so laps keep time; the jump
 * itself is on a block boundary (at most 32 samples late). */
#include "shared.h"
#include "loop_params.h"
#define SCB_DCIMVAC (*(volatile uint32_t *)0xe000ef5cu)
#define TR_STEP ((void (*)(uint8_t *,int))0x08058231u)
#define TR_SEEK ((void (*)(uint8_t *,const int64_t *))0x08058719u)
/* Only an end crossed in this block loops (a block is at most ~3 ticks at
 * 250 BPM): playing on from a cursor already past the end does not jump. */
#define LOOP_CATCH 16
void loop_step(uint8_t *T,int frames) {
    TR_STEP(T,frames);
    if(!T[0x38])return;                       /* stopped: nothing more */
    backup_enable();
    SCB_DCIMVAC=(uint32_t)LOOP_LINE;          /* the M4 writes this line */
    __asm volatile("dsb\nisb":::"memory");
    volatile struct loop_line *l=LOOP_LINE;
    if(l->magic!=LOOP_MAGIC || !l->on)return;
    int64_t start=loop_bar_ticks(l->from_bar),end=loop_bar_ticks(l->to_bar);
    if(end<=start)return;
    int64_t tick=*(volatile int64_t *)(T+0x30);
    if(tick<end || tick-end>=LOOP_CATCH)return;
    int64_t to=start+(tick-end);
    *(volatile int64_t *)(T+0x158)=INT64_MIN;
    TR_SEEK(T,&to);
}

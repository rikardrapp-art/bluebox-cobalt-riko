/* Transport loop, audio-core part (LOOP.md). Own M7 payload (src/loop7.ld,
 * 0x0809A000).
 *
 * Loop On: playback loops between PUNCH IN and PUNCH OUT (T+0x168 and
 * T+0x170, ticks, 960 per quarter), whether the punch enables are on or not.
 *
 * Jump. Stock per-block transport step 0x08058230(T, frames) is called once
 * per block by the engine (0x08051ec4), before any node runs: it advances
 * the sample count T+0 and sets T+0x30, the tick at this block. The call is
 * redirected here. After the stock step, when the loop is on and this block
 * crossed PUNCH OUT, the transport moves with the stock seek
 * 0x08058718(T, &tick), the same move a touch on the EDIT timeline makes.
 * The ticks past the end are carried over, so laps keep time; the jump is
 * on a block boundary. The seek ignores a target equal to its last one
 * (T+0x158) while playing; each lap usually lands on the same tick, so the
 * last target is cleared first.
 *
 * Recording with punch on (T+0x17b: punch in or out enabled). Stock counts
 * samples to PUNCH IN (T+0x180) and PUNCH OUT (T+0x184) from the start of
 * playback (0x080585fc / 0x080589f0), down by the block length every step;
 * the gate 0x08058868, asked by the recorders every block, records only
 * between the two. The counts follow played time, not position, so after a
 * jump they keep going: one take, PUNCH IN to PUNCH OUT, then playback only.
 * With the loop on:
 * - started inside the window, the take waits for the next lap: both counts
 *   are parked (LOOP_WAIT) and set from the position at the jump;
 * - a take in progress ends at the jump, so it is exactly the lap played
 *   (the lap is whole blocks; PUNCH OUT's count may fall a few samples
 *   into the next lap);
 * - the gate uses both points even if only one enable is on.
 * Punch off: stock (records from the start, laps written one after another;
 * the overwrite-per-lap mode is a later step). */
#include "shared.h"
#include "loop_params.h"
#define SCB_DCIMVAC (*(volatile uint32_t *)0xe000ef5cu)
#define TR_STEP   ((void (*)(uint8_t *,int))0x08058231u)
#define TR_SEEK   ((void (*)(uint8_t *,const int64_t *))0x08058719u)
#define TR_GATE   ((int (*)(uint8_t *,int32_t *,int32_t *))0x08058869u)
#define TR_SAMPLE ((void (*)(int64_t *,const uint8_t *,const int64_t *))0x0804cba9u)
#define T_SAMPLES   0x000u   /* int64, advanced by the step */
#define T_TIMEBASE  0x008u
#define T_TICK      0x030u   /* int64 */
#define T_PLAYING   0x038u
#define T_LAST_SEEK 0x158u   /* int64 */
#define T_PUNCH_IN  0x168u   /* int64 ticks */
#define T_PUNCH_OUT 0x170u
#define T_PUNCH_ON  0x17bu   /* punch in or out enabled */
#define T_TO_IN     0x180u   /* int32 samples, counted down */
#define T_TO_OUT    0x184u
/* Only an end crossed in this block loops (a block is at most ~3 ticks at
 * 250 BPM): playing on from a cursor already past the end does not jump. */
#define LOOP_CATCH 16
/* A parked take: far beyond any count (2^30 samples is over 6 hours). */
#define LOOP_WAIT     0x7fffffff
#define LOOP_WAITING  0x40000000
#define I64(o) (*(volatile int64_t *)(T+(o)))
#define I32(o) (*(volatile int32_t *)(T+(o)))

static volatile struct loop_line *loop_line(void) {
    backup_enable();
    SCB_DCIMVAC=(uint32_t)LOOP_LINE;          /* the M4 writes this line */
    __asm volatile("dsb\nisb":::"memory");
    volatile struct loop_line *l=LOOP_LINE;
    return l->magic==LOOP_MAGIC ? l : 0;
}
static int loop_on(void) {
    volatile struct loop_line *l=loop_line();
    return l && l->on;
}
/* Playing, Loop On and a window PUNCH IN < PUNCH OUT. */
static int loop_active(uint8_t *T) {
    return T[T_PLAYING] && loop_on() && I64(T_PUNCH_IN)>=0 && I64(T_PUNCH_OUT)>I64(T_PUNCH_IN);
}
static int32_t samples_to(uint8_t *T,unsigned field) {
    int64_t s=0;
    TR_SAMPLE(&s,T+T_TIMEBASE,(const int64_t *)(T+field));
    return (int32_t)(s-I64(T_SAMPLES));
}

/* A marker jump asked while playing (MARKERS.md): when the position leaves
 * the bar it was asked in, it moves to the target bar, keeping its place in
 * the bar, so the beat and the clock run on. Ticks fit 32 bits. */
static int marker_jump(uint8_t *T,int64_t before) {
    volatile struct loop_line *l=loop_line();
    if(!l || !l->jump_to || !T[T_PLAYING])return 0;
    int32_t now=(int32_t)I64(T_TICK),was=(int32_t)before;
    if(was<0 || now<0 || (uint32_t)(was/LOOP_BAR)!=l->jump_from || now/LOOP_BAR==was/LOOP_BAR)return 0;
    int64_t to=(int64_t)(l->jump_to-1u)*LOOP_BAR+now%LOOP_BAR;
    I64(T_LAST_SEEK)=INT64_MIN;
    TR_SEEK(T,&to);
    return 1;
}

void loop_step(uint8_t *T,int frames) {
    int64_t before=I64(T_TICK);
    TR_STEP(T,frames);
    if(marker_jump(T,before))return;
    if(!loop_active(T))return;
    int64_t start=I64(T_PUNCH_IN),end=I64(T_PUNCH_OUT);
    int64_t tick=I64(T_TICK);
    if(tick<end || tick-end>=LOOP_CATCH)return;
    int64_t to=start+(tick-end);
    I64(T_LAST_SEEK)=INT64_MIN;
    TR_SEEK(T,&to);
    if(!T[T_PUNCH_ON])return;
    if(I32(T_TO_IN)>=LOOP_WAITING) {             /* the parked take starts */
        I32(T_TO_IN)=samples_to(T,T_PUNCH_IN);    /* <= 0: records from here */
        I32(T_TO_OUT)=samples_to(T,T_PUNCH_OUT);
    } else if(I32(T_TO_IN)<=0 && I32(T_TO_OUT)>0) {
        I32(T_TO_OUT)=0;    /* a take ends at the jump: exactly the lap played */
    }
}

/* After either stock start has set the counts (shim: the stock store of
 * T+0x184 is redone here, then this runs with T). Started inside the window
 * (PUNCH IN passed, PUNCH OUT not yet): park the take for the next lap. */
void loop_start(uint8_t *T) {
    if(!T[T_PUNCH_ON] || !loop_on())return;
    if(!(I64(T_PUNCH_OUT)>I64(T_PUNCH_IN) && I64(T_PUNCH_IN)>=0))return;
    if(I32(T_TO_IN)<=0 && I32(T_TO_OUT)>0)I32(T_TO_IN)=I32(T_TO_OUT)=LOOP_WAIT;
}
__attribute__((naked)) void loop_start_shim(void) {
    __asm volatile("str.w r3,[r4,#388]\nmov r0,r4\nb loop_start");
}

/* The recorders' punch gate: with the loop on and punch on, both points
 * bound the take, whichever enables are on. Otherwise stock. */
int loop_gate(uint8_t *T,int32_t *offset,int32_t *length) {
    if(!T[T_PUNCH_ON] || !loop_active(T))return TR_GATE(T,offset,length);
    int32_t to_in=I32(T_TO_IN),to_out=I32(T_TO_OUT);
    if(to_in>0) {
        if(to_in>=*length)return 0;
        *offset=to_in;*length-=to_in;return 1;
    }
    if(to_out<=0)return 0;
    if(to_out<*length)*length=to_out;
    return 1;
}

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../src/duck.h"
static unsigned checks;
#define CHECK(c,m) do{assert(c);checks++;puts("PASS " m);}while(0)
static struct duck_fx d;
static float l[40],r[40];
/* one 32-frame block of constant input through the duck */
static void block(float a,float b) {
    for(unsigned i=0;i<32;i++){l[i]=a;r[i]=b;}
    for(unsigned i=32;i<40;i++)l[i]=r[i]=1234.f;
    float g0,g1;
    if(duck_block(&d,32,&g0,&g1))duck_apply(l,r,32,g0,g1);
    for(unsigned i=0;i<32;i++)assert(isfinite(l[i])&&isfinite(r[i]));
    for(unsigned i=32;i<40;i++)assert(l[i]==1234.f&&r[i]==1234.f);
}
static unsigned blocks_ms(float ms){return (unsigned)(ms*48.f/32.f+.5f);}
int main(void) {
    duck_reset(&d);
    block(.3f,-.2f);CHECK(l[0]==.3f&&r[31]==-.2f,"Src Off leaves the return bit exact");
    duck_set(&d,2,1000);block(.3f,-.2f);CHECK(l[5]==.3f,"Depth without a source is still exact");
    duck_set(&d,1,-20000);CHECK(fabsf(d.thr_lin-.1f)<2e-4f,"-20 dB threshold is a 0.1 peak");
    duck_set(&d,1,-99000);CHECK(d.d_thr==DUCK_THR_MIN,"threshold clamps to its range");
    duck_set(&d,0,99);CHECK(d.d_src==DUCK_SRC_COUNT-1,"source clamps to its list");

    /* track key, Depth 100 %, instant attack */
    duck_reset(&d);duck_set(&d,0,DUCK_SRC_TRACK0+2);duck_set(&d,1,-20000);duck_set(&d,2,1000);
    duck_set(&d,3,0);duck_set(&d,4,0);duck_set(&d,5,100);
    duck_key(&d,.05f);block(.5f,.5f);CHECK(d.env==0.f&&l[31]==.5f,"a key below the threshold does nothing");
    duck_key(&d,.2f);block(.5f,.5f);
    CHECK(d.gain==0.f&&fabsf(l[31])<1e-6f,"a key above the threshold ducks fully within one block");
    CHECK(l[0]>l[15]&&l[15]>l[31],"the dip is ramped over the block, no step");
    CHECK(fabsf(l[7]-r[7])<1e-9f,"both channels get the same gain");
    for(unsigned b=0;b<blocks_ms(100.f);b++)block(.5f,.5f);
    CHECK(d.gain>.98f&&d.gain<1.f,"Release 100 ms: about 99 % back after 100 ms");
    for(unsigned b=0;b<blocks_ms(300.f);b++)block(.5f,.5f);
    CHECK(d.gain==1.f&&l[3]==.5f,"fully released: exact unity again");

    /* half depth, attack 10 ms, hold 50 ms */
    duck_set(&d,2,500);duck_set(&d,3,10);duck_set(&d,4,50);duck_set(&d,5,200);
    duck_key(&d,1.f);block(.5f,.5f);
    CHECK(d.attacking&&d.gain>.9f,"10 ms attack starts gently");
    for(unsigned b=0;b<blocks_ms(10.f);b++)block(.5f,.5f);
    CHECK(!d.attacking&&fabsf(d.gain-.5f)<1e-6f,"Depth 50 %: the floor is -6 dB after the attack");
    for(unsigned b=0;b<blocks_ms(45.f);b++)block(.5f,.5f);
    CHECK(fabsf(d.gain-.5f)<1e-6f,"hold keeps the floor");
    for(unsigned b=0;b<blocks_ms(10.f);b++)block(.5f,.5f);
    CHECK(d.gain>.5f,"after the hold it releases");
    float before=d.gain;duck_key(&d,1.f);block(.5f,.5f);
    CHECK(d.attacking&&d.gain<before,"a new key during the release ducks again from where it is");

    /* clock / MIDI triggers */
    duck_reset(&d);duck_set(&d,0,DUCK_SRC_CLOCK0+2);duck_set(&d,2,800);duck_set(&d,3,0);duck_set(&d,4,0);duck_set(&d,5,300);
    duck_trigger(&d);block(1.f,1.f);
    CHECK(fabsf(d.gain-.2f)<1e-6f,"a trigger ducks by Depth (80 %)");
    duck_set(&d,0,DUCK_SRC_OFF);block(1.f,1.f);
    CHECK(d.gain==1.f&&l[31]==1.f,"Src Off while ducked ramps back to unity in one block");
    block(.7f,.7f);CHECK(l[0]==.7f,"and is exact from then on");
    duck_set(&d,0,DUCK_SRC_MIDI0);duck_set(&d,2,0);duck_trigger(&d);block(1.f,1.f);
    CHECK(l[9]==1.f,"Depth 0 ignores triggers");

    /* long run: no denormal tail, gain stays in [0,1] */
    duck_reset(&d);duck_set(&d,0,DUCK_SRC_TRACK0);duck_set(&d,2,1000);duck_set(&d,5,DUCK_RELEASE_MAX);
    for(unsigned b=0;b<20000;b++) {
        if(b%700==0)duck_key(&d,1.f);
        block(.1f,.1f);
        assert(d.gain>=0.f&&d.gain<=1.f);
        assert(d.env==0.f||d.env>=1e-4f);
    }
    CHECK(1,"20000 blocks: gain stays within 0..1 and the envelope never goes denormal");
    printf("%u checks\n",checks);
    return 0;
}

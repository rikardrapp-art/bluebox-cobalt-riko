/* Make WAV (POINTER_CLIPS.md, B page File menu): copy the part of a take's
 * file a clip plays to a file of its own. Own M4 payload (src/wav4.ld,
 * 0x0809D000); clip_m4.c calls wav_copy and then points the clip at it.
 *
 * Stock FatFs on the M4 (f_open 0x0811a190, f_read 0x0811a4ac, f_write
 * 0x0811a64c, f_lseek 0x0811a9dc with a 64-bit offset, f_close 0x0811a86e).
 * There is no RTOS: the main loop runs the UI and the file work one after
 * the other, so these calls do not overlap stock's. Take file names are
 * relative to the project folder (".\01-DRUMS-00003.wav"); the new one is
 * "<file>-L<n>.wav", the first n not on the card.
 *
 * The new file has the stock recorder's 512-byte header (0x0810c7d4): RIFF,
 * WAVE, fmt (16 bytes, from the source; extensible becomes its subformat),
 * JUNK to 504, data at 512. ofs and len are ticks (960 a beat) in the
 * source, turned into sample frames at the project tempo as playback does:
 * rate / (bpm * 16). work: WAV_WORK bytes (two FIL objects and a buffer). */
#include <stdint.h>
#define F_OPEN  ((int (*)(void *,const char *,unsigned))0x0811a191u)
#define F_READ  ((int (*)(void *,void *,unsigned,unsigned *))0x0811a4adu)
#define F_WRITE ((int (*)(void *,const void *,unsigned,unsigned *))0x0811a64du)
#define F_LSEEK ((int (*)(void *,uint64_t))0x0811a9ddu)
#define F_CLOSE ((int (*)(void *))0x0811a86fu)
#define FA_READ 0x01u
#define FA_NEW  0x06u                  /* FA_WRITE | FA_CREATE_NEW */
#define FIL_BYTES 1024u
#define WAV_BUF   8192u
#define NAME_MAX  128u
static uint32_t u32le(const uint8_t *p) {return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t v) {p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static int tag(const uint8_t *p,const char *t) {return p[0]==t[0] && p[1]==t[1] && p[2]==t[2] && p[3]==t[3];}
/* ticks * rate / div without a 64-bit division (r * rate < 2^32 for
 * rates up to 192 kHz at 250 bpm) */
static uint64_t frames(uint32_t ticks,uint32_t rate,uint32_t div) {
    return (uint64_t)(ticks/div)*rate+(ticks%div)*rate/div;
}
static void put4(uint8_t *p,const char *t) {for(unsigned n=0;n<4u;n++)p[n]=(uint8_t)t[n];}

/* 1: name holds the new file, written and closed. 0: nothing written that
 * stays (a failed copy leaves its partial file). */
int wav_copy(const char *src,char *name,int32_t ofs,int32_t len,int32_t bpm,uint8_t *work) {
    uint8_t *fa=work,*fb=work+FIL_BYTES,*buf=work+2u*FIL_BYTES;
    for(unsigned n=0;n<2u*FIL_BYTES;n++)work[n]=0;
    if(ofs<0 || len<=0 || bpm<=0 || F_OPEN(fa,src,FA_READ))return 0;
    unsigned got=0,put=0;
    int ok=0;
    uint32_t fmt=0,data=0,size=0;
    if(!F_READ(fa,buf,512u,&got) && got>=44u && tag(buf,"RIFF") && tag(buf+8,"WAVE")) {
        for(uint32_t p=12;p+8u<=got;) {
            uint32_t n=u32le(buf+p+4);
            if(tag(buf+p,"fmt "))fmt=p+8u;
            if(tag(buf+p,"data")){data=p+8u;size=n;break;}
            p+=8u+n+(n&1u);
        }
    }
    uint32_t rate=fmt ? u32le(buf+fmt+4) : 0,block=fmt ? (uint32_t)(buf[fmt+12]|buf[fmt+13]<<8) : 0;
    if(data && fmt+16u<=got && rate && block) {
        uint64_t from=frames((uint32_t)ofs,rate,(uint32_t)bpm*16u)*block,count=frames((uint32_t)len,rate,(uint32_t)bpm*16u)*block;
        if(from>size)from=size;
        if(count>size-from)count=size-from;
        uint8_t h[512];
        for(unsigned n=0;n<512u;n++)h[n]=0;
        for(unsigned n=0;n<16u;n++)h[20+n]=buf[fmt+n];
        if(h[20]==0xfe && h[21]==0xff && fmt+26u<=got){h[20]=buf[fmt+24];h[21]=0;}
        put4(h,"RIFF");put4(h+8,"WAVE");put4(h+12,"fmt ");put4(h+36,"JUNK");put4(h+504,"data");
        put32(h+4,(uint32_t)(504u+count));put32(h+16,16u);put32(h+40,460u);put32(h+508,(uint32_t)count);
        /* the name: the source without its extension, then -L<n>.wav */
        unsigned k=0;
        while(src[k] && k<NAME_MAX-12u)k++;
        unsigned dot=k;
        while(dot && src[dot-1]!='.' && src[dot-1]!='\\' && src[dot-1]!='/')dot--;
        if(dot && src[dot-1]=='.')k=dot-1u;
        for(unsigned n=0;n<k;n++)name[n]=src[n];
        for(unsigned m=1;m<100u;m++) {
            char *p=name+k;
            *p++='-';*p++='L';
            if(m>=10u)*p++=(char)('0'+m/10u);
            *p++=(char)('0'+m%10u);
            *p++='.';*p++='w';*p++='a';*p++='v';*p=0;
            if(!F_OPEN(fb,name,FA_READ)){F_CLOSE(fb);continue;}   /* taken */
            if(F_OPEN(fb,name,FA_NEW))break;
            ok=!F_WRITE(fb,h,512u,&put) && put==512u && !F_LSEEK(fa,data+from);
            for(uint64_t left=count;ok && left;) {
                unsigned n=left>WAV_BUF ? WAV_BUF : (unsigned)left;
                ok=!F_READ(fa,buf,n,&got) && got==n && !F_WRITE(fb,buf,n,&put) && put==n;
                left-=n;
            }
            ok=!F_CLOSE(fb) && ok;
            break;
        }
    }
    F_CLOSE(fa);
    return ok;
}

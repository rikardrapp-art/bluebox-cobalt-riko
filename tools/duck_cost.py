"""Instructions per audio block: Cobalt's FX duck vs the stock track duck node.
Usage: python3 tools/duck_cost.py /path/to/BLUEBOX.BIN
Runs actual firmware code under Unicorn (32-frame stereo blocks). Counts are
executed instructions, not cycles; no hardware CPU claim."""
import sys,pathlib,struct,math
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tests'))
from firmware_harness import *
import delay_fixture as DF
import gate_fixture as GF
from delay_fixture import dsetup,dblock,DOBJ,BUF,ZERO
BLOCKS=64
def counted(u,fn,ranges=()):
    n=[0];inside=[0]*len(ranges)
    def h(u,a,size,d):
        n[0]+=1
        for i,(lo,hi) in enumerate(ranges):
            if lo<=a<hi:inside[i]+=1
    k=u.hook_add(UC_HOOK_CODE,h);u.ctl_remove_cache(0x8000000,0x8200000)
    r=fn();u.hook_del(k);return n[0],inside,r
def avg(xs):return sum(xs)/len(xs)
def sig(amp,b,hz=480):return signal(amp,b,hz)
D7=M['symbols'].get('duck7',{})
lo=0x0808A100;hi=0x0808C000
IDLE=M['symbols']['delay7']['duck_fx1_idle'];IDLE_END=IDLE+0x20
LINK=0x38800e60

def ours(src,key_peak,label):
    u,_,_=dsetup(double=True)
    totals=[];duck=[];outs=[]
    for b in range(BLOCKS+8):
        ev=[('on',0),(0x1e1,src),(0x1e3,800),(0x1e4,5),(0x1e5,30),(0x1f5,250)] if b==0 else []
        bank=u32(u,LINK+4)
        if key_peak is not None and bank and PEAK is not None:
            u.mem_write(bank+PEAK,struct.pack('<f',key_peak(b)))
        n,ins,r=counted(u,lambda:dblock(u,sig(.4,b),evs=ev),[(lo,hi),(IDLE,IDLE_END)])
        bank=u32(u,LINK+4)
        outs.append(struct.unpack('<f',u.mem_read(bank+GAIN,4))[0] if bank else 1.)
        if b>=8:totals.append(n);duck.append(ins[0]+ins[1])
    return avg(totals),avg(duck),outs
def ours_report(label,res,ref):
    t,d,outs=res
    dip=min(outs)   # the engine's FX1 gain after each block
    print(f'{label:48s} block {t:7.0f}   duck code {d:6.0f}   deepest dip {20*math.log10(max(dip,1e-6)):6.1f} dB')
    return t,d

# struct duck_bank layout (duck_m7.h): magic, fx[2], key_mask, peak[12], ...
# find peak offset from the engine's own symbol-free layout: ask the compiled
# engine via the host header size would need a C build; read it from the ELF.
PEAK=None;GAIN=None
try:
    import subprocess
    T=pathlib.Path.home()/'tools/arm-gnu-toolchain-13.2.Rel1-x86_64-arm-none-eabi/bin'
    src='#include "duck_m7.h"\nunsigned peak_off=__builtin_offsetof(struct duck_bank,peak);\nunsigned gain_off=__builtin_offsetof(struct duck_bank,fx[0].gain);\n'
    root=pathlib.Path(__file__).resolve().parents[1]
    p=subprocess.run([str(T/'arm-none-eabi-gcc'),'-mcpu=cortex-m7','-mthumb','-mfloat-abi=hard','-mfpu=fpv5-d16','-I',str(root/'src'),'-x','c','-','-S','-o','-'],input=src,capture_output=True,text=True)
    import re
    m=re.search(r'peak_off:\s*\n\s*\.word\s+(\d+)',p.stdout)
    PEAK=int(m.group(1)) if m else None
    m=re.search(r'gain_off:\s*\n\s*\.word\s+(\d+)',p.stdout)
    GAIN=int(m.group(1)) if m else None
except Exception as e:print('peak offset unknown',e)

def stock_node(trigger,bypass,key_amp,label,image=stock):
    u=machine(image,double=True);heap=[0xc0010000]
    def alloc(u):
        a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
    stub(u,0x8068980,alloc)
    obj=call(u,0x804d460)
    ch=13
    w32(u,obj+24,ch);u.mem_write(obj+30,struct.pack('<H',ch))
    w32(u,obj+8,DF.NEXT);w32(u,DF.NEXT,DF.VT);w32(u,DF.VT+12,DF.NEXT_FN|1)
    stub(u,DF.NEXT_FN,lambda u:u.reg_write(UC_ARM_REG_R0,7))
    w32(u,CTX,0x24040000)
    q=CTX+ch*0x604+4
    totals=[];dips=[]
    for b in range(BLOCKS+8):
        # stock times are in 0.1 ms: 5 / 30 / 250 ms as for Cobalt
        ev=[(0x2b,bypass),(0x23,trigger),(0x25,0),(0x26,300),(0x22,800),(0x1f,50),(0x20,300),(0x21,2500)] if b==0 else []
        for i,(pid,v) in enumerate(ev):u.mem_write(q+i*24,struct.pack('<B7xIHHiI',0x39,ch,pid,0,v,0))
        w32(u,q+0x600,len(ev))
        # the ducked bus (FX return, port 13) and the key track 1 (port 0)
        bus=CTX+0x150e4+ch*20
        u.mem_write(bus,struct.pack('<IIIIBBxx',32,32,BUF,BUF+0x100,0,1))
        u.mem_write(BUF,struct.pack('<32f',*sig(.4,b)));u.mem_write(BUF+0x100,struct.pack('<32f',*sig(.4,b)))
        kb=CTX+0x150e4
        u.mem_write(kb,struct.pack('<IIIIBBxx',32,32,BUF+0x400,BUF+0x500,0,1))
        k=sig(key_amp(b),b,60);u.mem_write(BUF+0x400,struct.pack('<32f',*k));u.mem_write(BUF+0x500,struct.pack('<32f',*k))
        n,_,_=counted(u,lambda:call(u,0x804dc80,obj,CTX))
        out=max(abs(x) for x in struct.unpack('<64f',u.mem_read(BUF,128)+u.mem_read(BUF+0x100,128)))
        ref=max(abs(x) for x in sig(.4,b))
        if ref>1e-3:dips.append(out/ref)
        if b>=8:totals.append(n)
    print(f'{label:48s} block {avg(totals):7.0f}   deepest dip {20*math.log10(max(min(dips),1e-6)):6.1f} dB')
    return avg(totals)

def gate_key(key):
    """Gate node with the Gate off: cost of being a duck key (the scan)."""
    u,_,_=GF.gsetup()
    if key:
        bank=0xc1000000
        u.mem_write(LINK,struct.pack('<II',0x4455434b,bank));u.mem_write(LINK+8,struct.pack('<H',1))
        w32(u,bank,0x44434b31)
    t=[]
    for b in range(BLOCKS+8):
        n,_,_=counted(u,lambda:GF.gblock(u,sig(.3,b),sig(.3,b)))
        if b>=8:t.append(n)
    return avg(t)

pulse=lambda b:1.0 if b%16<2 else 0.0
quiet=lambda b:0.0
print(f'{BLOCKS} blocks of 32 frames, instructions per block (average)\n')
print('Cobalt FX duck (FX1, inside the real delay node):')
off=ours(0,None,'')
a0,d0=ours_report('  Off (idle)',off,off[2])
a1,d1=ours_report('  Track 1 key, kick every 16 blocks',ours(1,pulse,''),off[2])
a2,d2=ours_report('  Track 1 key, held down (steady duck)',ours(1,lambda b:1.0,''),off[2])
g0=gate_key(False);g1=gate_key(True)
print(f'  + Gate node of the key track (Gate off): {g0:.0f} -> {g1:.0f}  (+{g1-g0:.0f} as a key)')
print('\nStock track duck node (0x0804dc80) on the same bus:')
s0=stock_node(1,1,quiet,'  Bypass (idle)')
s1=stock_node(1,0,pulse,'  Audio, Track 1, kick every 16 blocks')
s2=stock_node(1,0,lambda b:1.0,'  Audio, Track 1, held down (steady duck)')
print(f'\nSummary per FX, instructions per 32-frame block:')
print(f'  idle:   Cobalt {d0:5.0f} (duck code only)          stock {s0:5.0f} (whole node)')
print(f'  active: Cobalt {d1:5.0f} + key {g1-g0:4.0f} = {d1+g1-g0:5.0f}       stock {s1:5.0f}')

"""Transport loop (LOOP.md): the Loop On setting, project save/load, the M7
jump between PUNCH IN and PUNCH OUT, and recording with punch on. The stock
transport constructor, start (0x080585fc), per-block step, seek and punch
gate run as firmware code; Loop On is written to its backup-SRAM line as the
M4 sync does; the recorders are represented by their gate calls.
"""
from firmware_harness import *
import firmware_harness as H
LOOP_ON=0x17d
L7=M['symbols']['loop7']
LINE=0x38800ee0;MAGIC=0x4c4f4f51
def cs(u,a):return bytes(u.mem_read(a,64)).split(b'\0')[0]
def defs(image):
 u=machine(image);stub(u,0x8103128,lambda u:u.reg_write(UC_ARM_REG_R0,0xc0010000));call(u,0x8134cb8,0);return u
old=defs(stock);new=defs(patched)
a=0xc0010000+LOOP_ON*28
check(bytes(old.mem_read(a,28))==bytes(28),'parameter id 0x17d is unused in stock')
check(struct.unpack('<HB',new.mem_read(a,3))==(LOOP_ON,5) and cs(new,u32(new,a+4))==b'Loop:' and cs(new,u32(new,a+24))==b'transloopen','definition 0x17d Loop: Off/On, project key transloopen')
check(all(struct.unpack('<HB',new.mem_read(0xc0010000+i*28,3))==(i,1) and cs(new,u32(new,0xc0010000+i*28+24))==k for i,k in zip((0x17e,0x17f,0x181,0x189),(b'transmark12',b'transmark34',b'transmark56',b'transmark78'))),'markers: four settings, two markers each (MARKERS.md)')
del old,new
def kind8(image):
 u=machine(image);stub(u,0x8103128,lambda u:u.reg_write(UC_ARM_REG_R0,0xc0010000));u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,0x24020000,0x24010000)
 n=struct.unpack('<H',u.mem_read(0x2402000a,2))[0]
 return [struct.unpack('<H2xi',u.mem_read(0xc0010000+i*8,8)) for i in range(n)],struct.unpack('<H',u.mem_read(0x2402000c,2))[0]
a,_=kind8(stock);b,cap=kind8(patched)
check([i for i,_ in b[:-51]]==[i for i,_ in a] and b[-51:]==[(LOOP_ON,0),(0x17e,0),(0x17f,0),(0x181,0),(0x189,0),(0x180,0)]+[(0x86+i,0) for i in range(45)] and len(b)<=cap,'transport set: stock entries kept, then Loop Off, no markers, Snap Bar and no track edits (%d of %d)'%(len(b),cap))
# Native project save and load (XML objects stubbed as a storage boundary).
u=machine();heap=[0xc0010000]
def allocate(u):
 a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
stub(u,0x8103128,allocate);call(u,0x8134cb8,0);call(u,0x8120abc)
SET=0x24020000;XML=0x24050000;VTY=0x24021000;VXML=0x24051000
u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000);call(u,0x8120264,SET,LOOP_ON,1)
w32(u,SET,VTY);w32(u,VTY,0x80dfe01);stub(u,0x80dfe00,lambda u:u.reg_write(UC_ARM_REG_R0,8))
w32(u,XML,VXML);w32(u,VXML,0x80dfe11);stub(u,0x80dfe10,lambda u:u.reg_write(UC_ARM_REG_R0,XML))
saved={};last=['']
stub(u,0x8107b16,lambda u:u.reg_write(UC_ARM_REG_R0,XML));stub(u,0x8106c92,lambda u:u.reg_write(UC_ARM_REG_R0,XML))
def property_key(u):last[0]=cs(u,u.reg_read(UC_ARM_REG_R1)).decode();u.reg_write(UC_ARM_REG_R0,XML)
stub(u,0x81074dc,property_key);stub(u,0x8106dc6,lambda u:saved.update({last[0]:u.reg_read(UC_ARM_REG_R1)}));stub(u,0x8106dba,lambda u:None)
call(u,0x8120b84,XML,XML,SET)
check(saved.get('transloopen')==1 and 'transplayfrom' in saved,'project writer saves Loop next to the transport keys')
call(u,0x8120264,SET,LOOP_ON,0)
stub(u,0x81074a6,lambda u:u.reg_write(UC_ARM_REG_R0,0));stub(u,0x8106ae8,lambda u:u.reg_write(UC_ARM_REG_R0,XML))
def find_property(u):
 key=cs(u,u.reg_read(UC_ARM_REG_R1)).decode();last[0]=key;u.reg_write(UC_ARM_REG_R0,XML if key in saved else 0)
stub(u,0x810747c,find_property)
def read_integer(u):w32(u,u.reg_read(UC_ARM_REG_R1),saved[last[0]]);u.reg_write(UC_ARM_REG_R0,0)
stub(u,0x8106d9e,read_integer);call(u,0x8120c3c,XML,SET)
check(call(u,0x8120234,SET,LOOP_ON)==1,'project reader restores Loop On')
del u
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
check(bl_target(patched,0x8051ec4)==L7['loop_step'],'the engine calls the loop instead of the stock transport step')
check(all(bl_target(stock,a)==0x8058868 and bl_target(patched,a)==L7['loop_gate'] for a in (0x804fa24,0x804fb7e,0x8055902,0x805762e)),'all four recorder punch gates go through the loop')
check(all(bl_target(patched,a)==L7['loop_start_shim'] for a in (0x80586c0,0x8058aa2)),'both stock starts pass their punch counts through the loop')
# M7: stock transport at 120 BPM, 32-frame blocks; PUNCH IN/OUT as the
# transport node stores ids 0x184/0x185 (T+0x168/T+0x170, ticks).
T=0xc0100000;POS=0x24000100;OFF=0x24000200;LEN=0x24000204
BAR=3840
def line(u,on,magic=MAGIC,jump_to=0,jump_from=0):u.mem_write(LINE,struct.pack('<IIIIII8x',magic,on,1,0,jump_to,jump_from))
def transport(image=patched,pin=0,pout=0,punch=0,start=0,on=None,tempo=None,record=False):
 u=machine(image,double=True);call(u,0x805808c,T)
 if tempo:u.mem_write(T+0x13c,struct.pack('<f',tempo))
 u.mem_write(T+0x168,struct.pack('<qq',pin,pout));u.mem_write(T+0x179,bytes([punch,punch,punch]))
 u.mem_write(T+0x158,struct.pack('<q',start));u.mem_write(T+0x178,b'\0')
 if on is not None:line(u,*on) if isinstance(on,tuple) else line(u,on)
 call(u,0x80585fc,T)
 if record:u.mem_write(T+0x144,b'\1')   # recording: the step counts the punch samples down
 return u
def tick(u):return struct.unpack('<q',u.mem_read(T+0x30,8))[0]
def run(u,blocks,image=patched,gate=False):
 step=L7['loop_step'] if image is patched else 0x8058230
 g=L7['loop_gate'] if image is patched else 0x8058868
 out=[];rec=[]
 for b in range(blocks):
  call(u,step,T,32);out.append(tick(u))
  if gate:
   u.mem_write(OFF,struct.pack('<ii',0,32))
   if call(u,g,T,OFF,LEN):rec.append((b,)+struct.unpack('<ii',u.mem_read(OFF,8))+(out[-1],))
 return (out,rec) if gate else out
def laps(t):return [i for i in range(1,len(t)) if t[i]<t[i-1]]
ref=run(transport(stock,BAR,2*BAR),3200,stock)
for label,kw in [('no loop line',{}),('loop Off',{'on':0}),('bad magic',{'on':(1,0)}),('PUNCH OUT before PUNCH IN',{'on':1,'pin':3*BAR,'pout':2*BAR}),('equal points',{'on':1,'pin':2*BAR,'pout':2*BAR})]:
 args=dict(pin=BAR,pout=2*BAR);args.update(kw)
 check(run(transport(**args),3200)==ref,'transport ticks identical to stock with '+label)
t=run(transport(pin=0,pout=BAR,on=1),3*3000+10);l=laps(t)
check(len(l)==3 and all(b-a==3000 for a,b in zip(l,l[1:])) and max(t)<BAR and min(t[l[0]:])==0,'Loop On between PUNCH IN bar 1 and PUNCH OUT bar 2 at 120 BPM: a lap every 3000 blocks, never past PUNCH OUT')
t=run(transport(pin=2*BAR,pout=4*BAR,on=1),20000);l=laps(t)
check(l and all(2*BAR<=x<4*BAR for x in t[l[0]:]) and all(b-a==6000 for a,b in zip(l,l[1:])),'PUNCH IN bar 3 to PUNCH OUT bar 5: plays up to the end, then laps of 2 bars inside')
t=run(transport(pin=1000,pout=1000+2500,on=1),4000);l=laps(t)
check(l and all(1000<=x<3500 for x in t[l[0]:]),'punch points need not be on bars (ticks 1000..3500)')
u=transport(pin=0,pout=BAR,on=1);u.mem_write(T+0x38,b'\0');s=tick(u)
check(set(run(u,50))=={s},'stopped transport is left alone')
t=run(transport(pin=0,pout=BAR,on=1,start=4*BAR),500)
check(min(t)>=4*BAR and t==sorted(t),'started after PUNCH OUT: plays on without jumping back')
u=transport(pin=0,pout=BAR,on=1,tempo=127.);t=run(u,30000);l=laps(t)
bar=48000*60/127*4/32;lens=[b-a for a,b in zip(l,l[1:])]
check(len(lens)>=8 and all(abs(x-bar)<=1.5 for x in lens) and abs((l[-1]-l[0])/len(lens)-bar)<0.5,'127 BPM: laps %.2f blocks on average (bar %.2f), each within a block'%((l[-1]-l[0])/max(len(lens),1),bar))
# Recording, punch on: one take PUNCH IN..PUNCH OUT (bars 2..4, 192000 samples), then playback.
LAP=2*BAR*48000*60//120//960
def take(rec):return sum(r[2] for r in rec)
t,rec=run(transport(pin=BAR,pout=3*BAR,punch=1,on=1,record=True),30000,gate=True)
check(take(rec)==LAP and rec[0][3]==BAR and rec[-1][3]<3*BAR and len(laps(t))>=3,'punch on, started before PUNCH IN: records exactly one lap from PUNCH IN (%d samples), not again on later laps'%take(rec))
t,rec=run(transport(pin=BAR,pout=3*BAR,punch=1,on=1,record=True,start=2*BAR),30000,gate=True)
l=laps(t)
check(take(rec)==LAP and rec[0][0]==l[0] and rec[0][3]==BAR,'punch on, started inside the window: waits for the next lap, then records exactly one lap from PUNCH IN')
u=transport(pin=BAR,pout=3*BAR,punch=1,on=1,record=True,start=2*BAR,tempo=127.)
t,rec=run(u,40000,gate=True);l=laps(t);lap=2*BAR*48000*60/127/960
check(rec and rec[0][0]==l[0] and take(rec)==(l[1]-l[0])*32 and abs(take(rec)-lap)<=32 and all(r[0]<l[1] for r in rec),'127 BPM, started inside: the take is exactly the lap played, first jump to second (%d samples; exact bar %.0f)'%(take(rec),lap))
u=machine(patched,double=True);call(u,0x805808c,T)
u.mem_write(T+0x168,struct.pack('<qq',BAR,3*BAR));u.mem_write(T+0x179,b'\1\0\1');u.mem_write(T+0x158,struct.pack('<q',2*BAR));line(u,1)
call(u,0x80585fc,T);u.mem_write(T+0x144,b'\1');t,rec=run(u,30000,gate=True)
check(take(rec)==LAP and rec[0][0]==laps(t)[0],'only PUNCH IN enabled: the loop still ends the take at PUNCH OUT')
s_t,s_rec=run(transport(stock,pin=BAR,pout=3*BAR,punch=1,record=True,start=2*BAR),12000,stock,gate=True)
p_t,p_rec=run(transport(pin=BAR,pout=3*BAR,punch=1,on=0,record=True,start=2*BAR),12000,gate=True)
check((s_t,s_rec)==(p_t,p_rec),'Loop Off: punch recording identical to stock')
s_t,s_rec=run(transport(stock,pin=BAR,pout=3*BAR,punch=0,record=True),9000,stock,gate=True)
p_t,p_rec=run(transport(pin=BAR,pout=3*BAR,punch=0,on=1,record=True),9000,gate=True)
check(take(p_rec)==9000*32 and take(s_rec)==9000*32,'punch off: records every block, as stock (overwrite per lap is a later step)')
# Marker jumps while playing (MARKERS.md): asked in bar jump_from, done as the
# position leaves that bar, to the target bar at the same place in the bar.
ref=run(transport(stock,0,0),15000,stock)
cross=[i for i in range(1,len(ref)) if ref[i]//BAR!=ref[i-1]//BAR]
u=transport(pin=0,pout=0,on=(0,MAGIC));line(u,0,jump_to=6,jump_from=2)
t=run(u,12000);j=cross[2]
check(t[:j]==ref[:j] and t[j]==5*BAR+ref[j]%BAR and all(b>a for a,b in zip(t[j:],t[j+1:])),'jump asked in bar 3: leaving it, the position goes to bar 6 at the same place in the bar (%d -> %d)'%(ref[j],t[j]))
check(len([i for i in range(1,len(t)) if t[i]<t[i-1] or t[i]-t[i-1]>100])==1,'one jump only, even before the M4 clears the request')
u=transport(pin=0,pout=0,on=(0,MAGIC));line(u,0,jump_to=1,jump_from=3)
t=run(u,15000);j=cross[3]
check(t[:j]==ref[:j] and t[j]==ref[j]%BAR and t[j+1]>t[j],'back jump asked in bar 4: to bar 1 when bar 4 ends')
u=transport(pin=0,pout=2*BAR,on=(1,MAGIC));line(u,1,jump_to=8,jump_from=1)
t=run(u,9000);j=cross[1]
check(t[j]==7*BAR+ref[j]%BAR and max(t[j:])>=7*BAR,'a marker jump wins over the loop end in the same bar line')
u=transport(pin=0,pout=0);line(u,0,jump_to=6,jump_from=0);u.mem_write(T+0x38,b'\0');s0=tick(u)
check(set(run(u,4000))=={s0},'stopped: no jump on the M7 (the M4 moves the cursor itself)')
check(run(transport(stock,0,0),3000,stock)==run(transport(pin=0,pout=0,on=0),3000),'no request: ticks identical to stock')
print(H.checks,'transport loop checks passed; stream continuity, takes on SD and sound need hardware.')

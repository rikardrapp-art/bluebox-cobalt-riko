"""Transport loop (LOOP.md): definitions, project defaults and the M7 jump.
The stock transport constructor, per-block step and seek run as firmware code;
the loop settings are written to their backup-SRAM line as the M4 sync does.
"""
from firmware_harness import *
import firmware_harness as H
LOOP_ON,LOOP_FROM,LOOP_TO=0x17d,0x17e,0x17f
STEP=M['symbols']['loop7']['loop_step']
LINE=0x38800ee0;MAGIC=0x4c4f4f50
def cs(u,a):return bytes(u.mem_read(a,64)).split(b'\0')[0]
def defs(image):
 u=machine(image);stub(u,0x8103128,lambda u:u.reg_write(UC_ARM_REG_R0,0xc0010000));call(u,0x8134cb8,0);return u
old=defs(stock);new=defs(patched)
for id,typ,label,lo,hi,key in [(LOOP_ON,5,b'Loop:',0,0,b'transloopen'),(LOOP_FROM,1,b'Loop From:',1,999,b'transloopfrom'),(LOOP_TO,1,b'Loop To:',1,999,b'transloopto')]:
 a=0xc0010000+id*28
 check(bytes(old.mem_read(a,28))==bytes(28),'parameter id '+hex(id)+' is unused in stock')
 got=struct.unpack('<HB',new.mem_read(a,3))
 check(got==(id,typ) and cs(new,u32(new,a+4))==label and cs(new,u32(new,a+24))==key and (typ==5 or struct.unpack('<ii',new.mem_read(a+16,8))==(lo,hi)),'definition '+hex(id)+' label/range/project key '+key.decode())
del old,new
# The transport set (kind 8) keeps its stock entries and adds the loop's.
def kind8(image):
 u=machine(image);stub(u,0x8103128,lambda u:u.reg_write(UC_ARM_REG_R0,0xc0010000));u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,0x24020000,0x24010000)
 n=struct.unpack('<H',u.mem_read(0x2402000a,2))[0]
 return [struct.unpack('<H2xi',u.mem_read(0xc0010000+i*8,8)) for i in range(n)],struct.unpack('<H',u.mem_read(0x2402000c,2))[0]
a,_=kind8(stock);b,cap=kind8(patched)
check([i for i,_ in b[:14]]==[i for i,_ in a] and b[14:]==[(LOOP_ON,0),(LOOP_FROM,1),(LOOP_TO,5)],'transport set: stock entries kept, then Loop Off, From 1, To 5')
check(len(b)<cap,'transport set entries fit its allocation')
# Native project save and load of the transport set (XML objects stubbed as a
# storage boundary, as in test_delay_ui.py).
u=machine();heap=[0xc0010000]
def allocate(u):
 a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
stub(u,0x8103128,allocate);call(u,0x8134cb8,0);call(u,0x8120abc)
SET=0x24020000;XML=0x24050000;VTY=0x24021000;VXML=0x24051000
u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000)
for id,v in ((LOOP_ON,1),(LOOP_FROM,9),(LOOP_TO,17)):call(u,0x8120264,SET,id,v)
w32(u,SET,VTY);w32(u,VTY,0x80dfe01);stub(u,0x80dfe00,lambda u:u.reg_write(UC_ARM_REG_R0,8))
w32(u,XML,VXML);w32(u,VXML,0x80dfe11);stub(u,0x80dfe10,lambda u:u.reg_write(UC_ARM_REG_R0,XML))
saved={};last=['']
stub(u,0x8107b16,lambda u:u.reg_write(UC_ARM_REG_R0,XML));stub(u,0x8106c92,lambda u:u.reg_write(UC_ARM_REG_R0,XML))
def property_key(u):last[0]=cs(u,u.reg_read(UC_ARM_REG_R1)).decode();u.reg_write(UC_ARM_REG_R0,XML)
stub(u,0x81074dc,property_key);stub(u,0x8106dc6,lambda u:saved.update({last[0]:u.reg_read(UC_ARM_REG_R1)}));stub(u,0x8106dba,lambda u:None)
call(u,0x8120b84,XML,XML,SET)
check(saved.get('transloopen')==1 and saved.get('transloopfrom')==9 and saved.get('transloopto')==17 and 'transplayfrom' in saved,'project writer saves Loop, From and To next to the transport keys')
for id in (LOOP_ON,LOOP_FROM,LOOP_TO):call(u,0x8120264,SET,id,0)
stub(u,0x81074a6,lambda u:u.reg_write(UC_ARM_REG_R0,0));stub(u,0x8106ae8,lambda u:u.reg_write(UC_ARM_REG_R0,XML))
def find_property(u):
 key=cs(u,u.reg_read(UC_ARM_REG_R1)).decode();last[0]=key;u.reg_write(UC_ARM_REG_R0,XML if key in saved else 0)
stub(u,0x810747c,find_property)
def read_integer(u):w32(u,u.reg_read(UC_ARM_REG_R1),saved[last[0]]);u.reg_write(UC_ARM_REG_R0,0)
stub(u,0x8106d9e,read_integer);call(u,0x8120c3c,XML,SET)
check([call(u,0x8120234,SET,i) for i in (LOOP_ON,LOOP_FROM,LOOP_TO)]==[1,9,17],'project reader restores Loop On, From 9, To 17')
del u
check(bytes(patched[0x8051ec4-0x8040000:0x8051ec8-0x8040000])!=bytes(stock[0x8051ec4-0x8040000:0x8051ec8-0x8040000]),'the engine calls the loop instead of the stock transport step')
# M7: stock transport, started at tick 0, 120 BPM; 32-frame blocks.
T=0xc0100000;POS=0x24000100
def transport(image=patched):
 u=machine(image,double=True);call(u,0x805808c,T)
 u.mem_write(POS,bytes(8));call(u,0x80584d4,T,POS);return u
def tick(u):return struct.unpack('<q',u.mem_read(T+0x30,8))[0]
def line(u,on,fr,to,magic=MAGIC):u.mem_write(LINE,struct.pack('<IIiiI12x',magic,on,fr,to,1))
def run(u,blocks,step=STEP):
 out=[]
 for _ in range(blocks):call(u,step,T,32);out.append(tick(u))
 return out
ref=transport(stock);r=run(ref,3200,0x8058230)
for label,args in [('no loop line',None),('loop Off',(0,1,2)),('bad magic',(1,1,2,0)),('To before From',(1,3,2)),('To equal From',(1,2,2))]:
 u=transport()
 if args:line(u,*args)
 check(run(u,3200)==r,'transport ticks identical to stock with '+label)
 del u
u=transport();line(u,1,1,2);t=run(u,3*3000+10)
laps=[i for i in range(1,len(t)) if t[i]<t[i-1]]
check(len(laps)==3 and all(b-a==3000 for a,b in zip(laps,laps[1:])),'one-bar loop at 120 BPM: a lap every 3000 blocks (2.000 s), '+str(laps))
check(max(t)<3840 and min(t[laps[0]:])==0,'the position never reaches the end bar and restarts at bar 1')
del u
# Bars 3..5 (ticks 7680..15360): from the start, plays into the loop and stays.
u=transport();line(u,1,3,5);t=run(u,20000)
laps=[i for i in range(1,len(t)) if t[i]<t[i-1]]
check(laps and all(7680<=x<15360 for x in t[laps[0]:]) and all(b-a==6000 for a,b in zip(laps,laps[1:])),'bars 3..5: first plays up to bar 5, then laps of 2 bars stay inside')
del u
# Stopped: nothing moves; a cursor already past the end plays on.
u=transport();line(u,1,1,2);u.mem_write(T+0x38,b'\0');s=tick(u)
check(set(run(u,50))=={s},'stopped transport is left alone')
del u
u=transport();line(u,1,1,2);u.mem_write(POS,struct.pack('<q',3840*4));u.mem_write(T+0x158,struct.pack('<q',-1));call(u,0x8058718,T,POS)
t=run(u,500)
check(min(t)>=3840*4 and t==sorted(t),'cursor placed after the loop end plays on without jumping back')
del u
# Odd tempo (127 BPM): the jump is on a block boundary and the seek takes
# whole ticks, so a lap is the bar rounded to blocks; the fraction of a tick
# is dropped at each jump (LOOP.md: about 0.2 ms per lap, not cumulative
# within the loop: every lap starts again at From).
u=transport();u.mem_write(T+0x13c,struct.pack('<f',127.));u.mem_write(POS,bytes(8));u.mem_write(T+0x158,struct.pack('<q',-1));call(u,0x8058718,T,POS)
line(u,1,1,2);t=run(u,30000)
laps=[i for i in range(1,len(t)) if t[i]<t[i-1]]
bar=48000*60/127*4/32
lens=[b-a for a,b in zip(laps,laps[1:])]
check(len(lens)>=8 and all(abs(x-bar)<=1.5 for x in lens) and abs((laps[-1]-laps[0])/len(lens)-bar)<0.5,'127 BPM: laps %.2f blocks on average (bar %.2f), each within a block of the bar'%((laps[-1]-laps[0])/max(len(lens),1),bar))
print(H.checks,'transport loop checks passed; stream continuity and sound need hardware.')

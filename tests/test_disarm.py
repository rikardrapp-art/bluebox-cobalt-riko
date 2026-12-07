"""Auto Disarm (DISARM.md): the User Settings row, and disarming the armed
tracks after a record stop. The stock parameter setter 0x08124b44 runs as
firmware code on the real track sets; substituted: the record stop itself
(0x08125fe8, files), the M7 mailbox and the screen notifications.
"""
from firmware_harness import *
import firmware_harness as H
D=M['symbols']['disarm4'];PC=M['symbols']['pcm4']
ID=0x157;ARM=0x162;APP=0x300173d0;SETTINGS=APP+0x737c;TMP=0x24008000
def cs(u,a):return bytes(u.mem_read(a,64)).split(b'\0')[0]
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
check(bl_target(stock,0x8126188)==0x8125fe8 and bl_target(patched,0x8126188)==D['disarm_rec_stop'],'the record stop on a transport stop goes through Auto Disarm')
def defs(image):
 u=machine(image);stub(u,0x8103128,lambda u:u.reg_write(UC_ARM_REG_R0,0xc0010000));call(u,0x8134cb8,0);return u
old=defs(stock);new=defs(patched);a=0xc0010000+ID*28
check(bytes(old.mem_read(a,28))==bytes(28),'parameter id 0x157 is unused in stock')
check(struct.unpack('<HB',new.mem_read(a,3))==(ID,5) and cs(new,u32(new,a+4))==b'Auto Disarm:' and cs(new,u32(new,a+24))==b'autodisarm','definition 0x157 Auto Disarm: Off/On, settings key autodisarm')
del old,new
# settings.tml defaults
u=machine();entries=[]
stub(u,0x812028e,lambda q:entries.append((q.reg_read(UC_ARM_REG_R1),q.reg_read(UC_ARM_REG_R2))))
call(u,PC['pc_settings_defaults'],0x24020000,0x100,0)
check((ID,0) in entries,'settings default: Auto Disarm Off')
# The real setter on real track sets.
def session():
 u=machine();heap=[0xc0010000]
 def alloc(u):
  a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 for ch in range(12):
  u.mem_write(TMP,b'\1');call(u,0x81202b8,APP+0xc08+ch*0x30,TMP)
 w32(u,SETTINGS+4,0x24058000);u.mem_write(SETTINGS+10,struct.pack('<HH',1,8));u.mem_write(0x24058000,struct.pack('<H2xi',ID,0))
 log=[]
 stub(u,0x8125fe8,lambda q:(log.append('stop'),q.mem_write(APP+0x73d7,b'\0')))
 stub(u,0x8108784,lambda q:log.append(tuple(q.reg_read(r)&0xffffffff for r in (UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3))))
 stub(u,0x813c384,lambda q:None);stub(u,0x81247c8,lambda q:None)
 return u,log
def arm(u,ch):return call(u,0x8120234,APP+0xc08+ch*0x30,ARM)
u,log=session()
check(all(arm(u,ch)==0 for ch in range(12)) and any(struct.unpack('<H',u.mem_read(u32(u,APP+0xc08+4)+i*8,2))[0]==ARM for i in range(struct.unpack('<H',u.mem_read(APP+0xc08+10,2))[0])),'track sets hold the arm (0x162), all off')
for ch in (0,4,11):call(u,0x8120264,APP+0xc08+ch*0x30,ARM,1)
u.mem_write(APP+0x73d7,b'\1')
call(u,D['disarm_rec_stop'],APP)
check(log==['stop'] and [arm(u,ch) for ch in (0,4,11)]==[1,1,1],'Auto Disarm Off: the stock stop only, tracks stay armed')
call(u,0x8120264,SETTINGS,ID,1);log.clear();u.mem_write(APP+0x73d7,b'\1')
call(u,D['disarm_rec_stop'],APP)
check(log==['stop',(0,ARM,0),(4,ARM,0),(11,ARM,0)],'Auto Disarm On: after the stock stop, each armed track is disarmed through the stock setter, sent to the M7: '+str(log))
check(all(arm(u,ch)==0 for ch in range(12)),'all tracks disarmed in the project')
log.clear();call(u,D['disarm_rec_stop'],APP)
check(log==['stop'],'nothing armed: nothing sent')
# A punch take done while playing: record stop with the transport playing on
BAR=3840;ENG=0x24060000;T=ENG+0x7880
w32(u,0x3000a894,ENG);u.mem_write(T,bytes(0x200))
def tset(off,fmt,v):u.mem_write(T+off,struct.pack(fmt,v))
tset(0x170,'<q',8*BAR);tset(0x17b,'<B',1)
take=APP+0xef8+5*20                              # the take being recorded: track 2, from bar 5
u.mem_write(TMP,b'\x06');call(u,0x81202b8,take,TMP)
for k,v in ((0x164,2),(0x166,4*BAR),(0x167,0)):call(u,0x8120264,take,k,v)
slot=APP+0x5f00+2*276;u.mem_write(slot,b'\1');u.mem_write(slot+8,struct.pack('<H',5))
built=[];stub(u,0x8124030,lambda q:built.append(struct.unpack('<H',q.mem_read(q.reg_read(UC_ARM_REG_R1),2))[0]));saves=[]
stub(u,0x8123454,lambda q:saves.append(1))
STOP=[None]
def stop_takes(q):                               # stock: ends the takes at the play position (with the session's stop stub: 'stop')
 e=u32(q,take+4);n=struct.unpack('<H',q.mem_read(take+10,2))[0]
 for i in range(n):
  if struct.unpack('<H',q.mem_read(e+8*i,2))[0]==0x167:q.mem_write(e+8*i+4,struct.pack('<i',STOP[0]))
stub(u,0x8125fe8,stop_takes)
def stop_at(tick):STOP[0]=tick
def state(rec,play,to_in,to_out):
 u.mem_write(APP+0x73d7,bytes([rec]));u.mem_write(APP+0x7408,bytes([play]));tset(0x180,'<i',to_in);tset(0x184,'<i',to_out)
call(u,0x8120264,SETTINGS,ID,0)
for args in ((1,1,4800,96000),(1,1,0,9600),(1,1,0x7fffffff,0x7fffffff),(0,1,0,0),(1,0,0,0)):
 state(*args);log.clear();call(u,D['disarm_tick'])
 check(log==[],'no record stop while the take runs, waits for the next lap, or when not recording and playing: '+str(args))
tset(0x17b,'<B',0);state(1,1,0,0);call(u,D['disarm_tick'])
check(log==[],'punch off: records on as stock')
tset(0x17b,'<B',1);stop_at(4*BAR+20);call(u,0x8120264,ARM_SET:=APP+0xc08+2*0x30,ARM,1);state(1,1,0,0);log.clear()
call(u,D['disarm_tick'])
check(log==['stop'] and u.mem_read(APP+0x7408,1)==b'\1' and arm(u,2)==1 and call(u,0x8120234,take,0x167)==8*BAR and built==[2] and saves==[1],'punch take done (both counts at 0): the stock record stop with the transport playing; the take ending at the loop jump (just past PUNCH IN) is ended at PUNCH OUT and its track built again; Auto Disarm Off: still armed')
call(u,0x8120264,SETTINGS,ID,1);call(u,0x8120264,take,0x167,0);stop_at(9*BAR);u.mem_write(slot,b'\1');built.clear();saves.clear();state(1,1,-5,-5);log.clear()
call(u,D['disarm_tick'])
check(log==['stop',(2,ARM,0)] and arm(u,2)==0 and call(u,0x8120234,take,0x167)==8*BAR and built==[2],'Auto Disarm On: the track is disarmed too; a take ended past PUNCH OUT is ended at it: '+str(log))
take2=APP+0xef8+6*20;u.mem_write(TMP,b'\x06');call(u,0x81202b8,take2,TMP)
for k,v in ((0x164,3),(0x166,9*BAR),(0x167,0)):call(u,0x8120264,take2,k,v)
u.mem_write(slot,b'\0');u.mem_write(slot+276,b'\1');u.mem_write(slot+276+8,struct.pack('<H',6))
stop_at(10*BAR);built.clear();state(1,1,-9,-9);log.clear();call(u,D['disarm_tick'])
check(log[:1]==['stop'] and call(u,0x8120234,take2,0x167)==0 and built==[],'started after PUNCH OUT (nothing recorded): stopped, the take left as stock ended it')
print(H.checks,'Auto Disarm checks passed; the hardware stop path and the punch take end are untested.')

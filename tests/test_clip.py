"""Pointer clips (POINTER_CLIPS.md): COPY, CUT, PASTE, UNDO on EDIT page 2
change the takes themselves. Stock code runs for the take sets and their
file names, the new-take allocator 0x08123218, the take drop 0x08126194 and
the track build 0x08124030 (with the clip hook before its resolver);
substituted: stream open / close, the M7 mailbox (whose messages are the
result), the assets.xml save, the UI notification and the project name.
"""
from firmware_harness import *
import firmware_harness as H
L=M['symbols']['clip4']
APP=0x300173d0;BAR=3840;LINE=0x38800ee0;OFS=0x86;LOOP=0x87;PTR=0x40000000
HEAP=[0xc0010000]
def alloc(q):
 a=HEAP[0];HEAP[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
check(bl_target(stock,0x81241e4)==0x811fe7e and bl_target(patched,0x81241e4)==L['clip_resolve_shim'],'track play list resolver call goes through the clips')
def cstr(q,a):return bytes(q.mem_read(a,256)).split(b'\0')[0].decode()
SLOTS=40
def machine_with(image):
 u=machine(image);HEAP[0]=0xc0010000
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 for t in range(12):                               # lanes: 255 entries of 6 bytes
  buf=HEAP[0];HEAP[0]+=255*6+16;w32(u,APP+t*276+0x5f0c,buf);u.mem_write(APP+t*276+0x5f10,b'\0\0')
 segs=HEAP[0];HEAP[0]+=255*40+16;w32(u,APP+0x740c,segs);u.mem_write(APP+0x740c+0x204,bytes(8))
 u.mem_write(APP+0x7618,bytes(64))
 u.mem_write(0x24010000,b'\x06')
 for i in range(1024):                             # empty takes (a project load: type 6, empty name)
  a=APP+0xef8+i*20
  if i<SLOTS:call(u,0x81202b8,a,0x24010000);call(u,0x810523a,a+16)
  else:u.mem_write(a,bytes(20));nb=HEAP[0];HEAP[0]+=16;u.mem_write(nb,bytes(16));w32(u,a+16,nb)
 u.opened=0;u.closed=0;u.saves=0
 stub(u,0x810a470,lambda q:setattr(u,'opened',u.opened+1));stub(u,0x810a73c,lambda q:setattr(u,'closed',u.closed+1))
 stub(u,0x811f0fc,lambda q:None);stub(u,0x810311c,lambda q:None);stub(u,0x813c384,lambda q:None)
 stub(u,0x8123454,lambda q:setattr(u,'saves',u.saves+1))
 u.sent=[];stub(u,0x8108784,lambda q:u.sent.append((q.reg_read(UC_ARM_REG_R1),q.reg_read(UC_ARM_REG_R2),q.reg_read(UC_ARM_REG_R3))))
 u.mem_write(0x24010000,b'\x07');call(u,0x81202b8,APP+0xee8,0x24010000);call(u,0x8120264,APP+0xee8,0x165,3);u.mem_write(0x24010000,b'\x06')
 # EDIT page block: buttons, then struct edit_state {page, title[32], copy(24), store*}
 blk=HEAP[0];HEAP[0]+=11*160+96;w32(u,LINE+12,blk)
 st=HEAP[0];HEAP[0]+=16384;u.mem_write(st,struct.pack('<I',0x50494c43)+bytes(16380))
 w32(u,blk+1760+64,st);u.store=st
 u.name='Proj'
 stub(u,0x8122458,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R1),u.name.encode()+b'\0'))
 return u
def take(u,i,track,start,end,num,name,ofs=0,loop=0):
 a=APP+0xef8+i*20;nb=HEAP[0];HEAP[0]+=256;u.mem_write(nb,name.encode()+b'\0');call(u,0x810526c,a+16,nb)
 for k,v in ((0x164,track),(0x166,start),(0x167,end),(0x169,num),(0x16d,1),(OFS,ofs),(LOOP,loop)):call(u,0x8120264,a,k,v)
def get(u,i,k):return call(u,0x8120234,APP+0xef8+i*20,k)
def name(u,i):return cstr(u,u32(u,APP+0xef8+i*20+16))
def takes(u,t):
 out=[]
 for i in range(SLOTS):
  if name(u,i) and get(u,i,0x164)==t and get(u,i,0x16d):
   out.append((name(u,i),get(u,i,0x166)/BAR,get(u,i,0x167)/BAR,get(u,i,OFS)/BAR,(get(u,i,LOOP)&0x3fffffff)/BAR,bool(get(u,i,LOOP)&PTR),get(u,i,0x169)))
 return sorted(out,key=lambda x:(x[1],x[6]))
def build(u,t):
 u.sent=[];u.mem_write(0x24010010,struct.pack('<H',t));call(u,0x8124030,APP,0x24010010)
 out=[];cur=None
 for _,k,v in u.sent:
  if k==0x16b:cur={};out.append(cur)
  elif cur is not None and k in (0x16f,0x166,0x167,0x168):cur[k]=v
 return [(c[0x166]/BAR,c[0x167]/BAR,c[0x168]/BAR) for c in out]
def transport(u,cursor,i,o):u.mem_write(APP+0x73e0,struct.pack('<qqqq',cursor,0,i,o))
def select(u,t):u.mem_write(APP+0x7398,struct.pack('<H',t))
COPY,CUT,PASTE,UNDO=range(4)
def press(u,which):return call(u,L['clip_button'],which,0)

s=machine_with(stock);u=machine_with(patched)
for q in (s,u):take(q,0,0,0,16*BAR,1,'T1.WAV');take(q,1,1,0,8*BAR,2,'T2.WAV')
check(build(s,0)==build(u,0)==[(0,16,0)] and build(s,1)==build(u,1),'no clips: tracks build exactly as stock')
del s
select(u,0);transport(u,0,4*BAR,6*BAR)
check(press(u,CUT)==1,'CUT bars 5-7 on track 1 is done')
check(takes(u,0)==[('T1.WAV',0,4,0,0,True,1),('T1.WAV',6,16,6,0,True,1)],'CUT in the middle: two clips of the file (same take number, pointers): bars 1-5, and bars 7-17 from bar 7 of the file: '+str(takes(u,0)))
check(get(u,0,0x16d)==0 and name(u,0)=='T1.WAV' and get(u,0,0x166)==0 and get(u,0,0x167)==16*BAR and not get(u,0,LOOP)&PTR,'the recorded take stays as it was, inactive (Play off)')
check(build(u,0)==[(0,4,0),(6,16,6)] and u.saves>=1 and u.mem_read(APP+0x73a1,1)==b'\1','the track plays the two parts through one stream; assets.xml saved and the project marked changed as after a take')
check(press(u,UNDO)==1 and takes(u,0)==[('T1.WAV',0,16,0,0,False,1)] and build(u,0)==[(0,16,0)],'UNDO: one take again, the new clip gone: '+str(takes(u,0)))
transport(u,0,0,16*BAR)
check(press(u,CUT)==1 and takes(u,0)==[] and build(u,0)==[] and name(u,0)=='T1.WAV' and get(u,0,0x16d)==0,'CUT over a whole take: it goes inactive, nothing plays (the take and file stay)')
check(press(u,UNDO)==1 and takes(u,0)==[('T1.WAV',0,16,0,0,False,1)],'UNDO brings it back with its file name and fields: '+str(takes(u,0)))
# COPY to another track
transport(u,0,2*BAR,4*BAR)
check(press(u,COPY)==1,'COPY bars 3-5 of track 1')
select(u,1);transport(u,20*BAR,0,0)
check(press(u,PASTE)==1,'PASTE at bar 21 on track 2')
t1=takes(u,1)
check(t1[:1]==[('T2.WAV',0,8,0,0,False,2)] and [x[:6] for x in t1[1:]]==[('T1.WAV',20,22,2,0,True)] and t1[1][6]==3,'PASTE: a new clip of T1.WAV on track 2 at bar 21 from bar 3 of the file, with the next take number (on top): '+str(t1))
check(build(u,1)==[(0,8,0),(20,22,2)],'track 2 plays its take and the clip')
check(press(u,UNDO)==1 and takes(u,1)==[('T2.WAV',0,8,0,0,False,2)],'UNDO removes the pasted clip')
# move: CUT + PASTE
select(u,0);transport(u,0,8*BAR,16*BAR)
press(u,CUT);transport(u,24*BAR,0,0);press(u,PASTE)
check([x[:6] for x in takes(u,0)]==[('T1.WAV',0,8,0,0,True),('T1.WAV',24,32,8,0,True)] and build(u,0)==[(0,8,0),(24,32,8)],'CUT + PASTE moves bars 9-17 to bar 25: '+str(takes(u,0)))
press(u,UNDO);press(u,UNDO)
check(takes(u,0)==[('T1.WAV',0,16,0,0,False,1)],'two UNDOs: as before the move')
# paste on top: what is heard is copied (the newest take)
take(u,2,0,4*BAR,6*BAR,9,'T9.WAV')
transport(u,0,3*BAR,7*BAR);press(u,COPY);transport(u,30*BAR,0,0);press(u,PASTE)
got=[x[:5] for x in takes(u,0) if x[1]>=30]
check(got==[('T1.WAV',30,31,3,0),('T9.WAV',31,33,0,0),('T1.WAV',33,34,6,0)],'COPY copies what is heard: T1, then the newer T9 on top, then T1 again; PASTE makes one clip per piece: '+str(got))
press(u,UNDO)
# a looping clip: one bar of the file from bar 3, over bars 9-13
select(u,2);take(u,3,2,8*BAR,12*BAR,10,'T3.WAV',ofs=2*BAR,loop=PTR|BAR)
check(build(u,2)==[(8,9,2),(9,10,2),(10,11,2),(11,12,2)],'a looping clip plays four laps from the same place in the file')
transport(u,0,9*BAR+BAR//2,10*BAR+BAR//2)
press(u,CUT)
got=[x[:5] for x in takes(u,2)]
check(got==[('T3.WAV',8,9.5,2,1),('T3.WAV',10.5,11,2.5,0),('T3.WAV',11,12,2,1)],'CUT inside the laps: the loop ends at 10.5, then the rest of a lap (from 2.5 in the file), then whole laps again: '+str(got))
check(build(u,2)==[(8,9,2),(9,9.5,2),(10.5,11,2.5),(11,12,2)],'it plays the same audio around the gap')
press(u,UNDO)
transport(u,0,9*BAR,12*BAR);press(u,COPY);transport(u,40*BAR,0,0);press(u,PASTE)
got=[x[:5] for x in takes(u,2) if x[1]>=40]
check(got==[('T3.WAV',40,43,2,1)],'COPY of whole laps stays one looping clip: '+str(got))
press(u,UNDO)
# refused while playing, and a new project starts over
u.mem_write(APP+0x7408,b'\1');transport(u,0,0,4*BAR)
check(press(u,CUT)==0 and takes(u,2)==[('T3.WAV',8,12,2,1,True,10)],'nothing while playing')
u.mem_write(APP+0x7408,b'\0');u.name='Other'
check(press(u,UNDO)==0 and press(u,PASTE)==0,'another project: no UNDO and an empty clipboard')
print(H.checks,'pointer clip checks passed; sound at clip edges and the B page need hardware.')

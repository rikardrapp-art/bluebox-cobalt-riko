"""Clip fields (CLIP.md, pointer clips step 1): every take gets a start in
its file and a loop length, saved in assets.xml by the stock writer and read
back by the stock reader; the track play list uses them, and takes of one
file on one track share a stream. Stock code runs for the definitions, the
take defaults, the XML writer and reader (XML objects stubbed as a storage
boundary) and the track build (stream open, file name lookup and the M7
mailbox substituted).
"""
from firmware_harness import *
import firmware_harness as H
C=M['symbols']['clip4']
APP=0x300173d0;BAR=3840;OFS=0x86;LOOP=0x87;PTR=0x40000000
def cs(u,a):return bytes(u.mem_read(a,64)).split(b'\0')[0]
def defs(image):
 u=machine(image);stub(u,0x8103128,lambda u:u.reg_write(UC_ARM_REG_R0,0xc0010000));call(u,0x8134cb8,0);return u
old=defs(stock);new=defs(patched)
d=lambda u,i:0xc0010000+i*28
check(bytes(old.mem_read(d(old,OFS),28))==bytes(28) and bytes(old.mem_read(d(old,LOOP),28))==bytes(28),'parameter ids 0x86 and 0x87 are unused in stock')
check([cs(new,u32(new,d(new,i)+24)) for i in (OFS,LOOP)]==[b'trackofs',b'trackloop'] and all(struct.unpack('<H',new.mem_read(d(new,i),2))[0]==i for i in (OFS,LOOP)),'definitions 0x86 / 0x87 with the assets.xml keys trackofs and trackloop')
del old,new
def take_set(image):
 u=machine(image);heap=[0xc0010000]
 def alloc(q):
  a=heap[0];heap[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
 stub(u,0x8103128,alloc);u.mem_write(0x24010000,b'\x06');call(u,0x81202b8,0x24020000,0x24010000)
 n=struct.unpack('<H',u.mem_read(0x2402000a,2))[0];e=u32(u,0x24020004)
 return u,[struct.unpack('<H2xi',u.mem_read(e+i*8,8)) for i in range(n)]
_,a=take_set(stock);u,b=take_set(patched)
check(b==a+[(OFS,0),(LOOP,0)],'take defaults (type 6, as a project load resets all 1024): the stock five, then start 0 and no loop: '+str(b))
# assets.xml: the stock set writer / reader with the XML objects stubbed
SET=0x24020000;XML=0x24050000;VTY=0x24021000;VXML=0x24051000
call(u,0x8120264,SET,OFS,7*BAR+480);call(u,0x8120264,SET,LOOP,PTR|2*BAR)
w32(u,SET,VTY);w32(u,VTY,0x80dfe01);stub(u,0x80dfe00,lambda q:q.reg_write(UC_ARM_REG_R0,6))
w32(u,XML,VXML);w32(u,VXML,0x80dfe11);stub(u,0x80dfe10,lambda q:q.reg_write(UC_ARM_REG_R0,XML))
saved={};last=['']
call(u,0x8134cb8,0)
stub(u,0x8107b16,lambda q:q.reg_write(UC_ARM_REG_R0,XML));stub(u,0x8106c92,lambda q:q.reg_write(UC_ARM_REG_R0,XML))
def property_key(q):last[0]=cs(q,q.reg_read(UC_ARM_REG_R1)).decode();q.reg_write(UC_ARM_REG_R0,XML)
stub(u,0x81074dc,property_key);stub(u,0x8106dc6,lambda q:saved.update({last[0]:q.reg_read(UC_ARM_REG_R1)}));stub(u,0x8106dba,lambda q:None)
call(u,0x8120b84,XML,XML,SET)
check(saved.get('trackofs')==7*BAR+480 and saved.get('trackloop')==PTR|2*BAR and 'trackstarttm' in saved,'the stock writer saves trackofs and trackloop next to the take keys: '+str(sorted(saved)))
call(u,0x8120264,SET,OFS,0);call(u,0x8120264,SET,LOOP,0)
stub(u,0x81074a6,lambda q:q.reg_write(UC_ARM_REG_R0,0));stub(u,0x8106ae8,lambda q:q.reg_write(UC_ARM_REG_R0,XML))
def find_property(q):
 key=cs(q,q.reg_read(UC_ARM_REG_R1)).decode();last[0]=key;q.reg_write(UC_ARM_REG_R0,XML if key in saved else 0)
stub(u,0x810747c,find_property)
def read_integer(q):w32(q,q.reg_read(UC_ARM_REG_R1),saved[last[0]]);q.reg_write(UC_ARM_REG_R0,0)
stub(u,0x8106d9e,read_integer);call(u,0x8120c3c,XML,SET)
check(call(u,0x8120234,SET,OFS)==7*BAR+480 and call(u,0x8120234,SET,LOOP)==PTR|2*BAR,'the stock reader restores them')
del u
# the play list
HEAP=[0xc0010000]
def alloc(q):
 a=HEAP[0];HEAP[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
def machine_with(image):
 u=machine(image);HEAP[0]=0xc0010000
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 for t in range(12):
  buf=HEAP[0];HEAP[0]+=255*6+16;w32(u,APP+t*276+0x5f0c,buf);u.mem_write(APP+t*276+0x5f10,b'\0\0')
 segs=HEAP[0];HEAP[0]+=255*40+16;w32(u,APP+0x740c,segs);u.mem_write(APP+0x740c+0x204,bytes(8))
 u.mem_write(APP+0x7618,bytes(64))
 u.opened=[]
 stub(u,0x81052aa,lambda q:q.reg_write(UC_ARM_REG_R0,u32(q,q.reg_read(UC_ARM_REG_R0)+0)))   # file name of the take (its buffer)
 stub(u,0x810a470,lambda q:u.opened.append((q.reg_read(UC_ARM_REG_R1),cs(q,q.reg_read(UC_ARM_REG_R2)))))
 for a in (0x811f0fc,0x81438ac,0x810311c,0x8123454):stub(u,a,lambda q:None)
 u.sent=[];stub(u,0x8108784,lambda q:u.sent.append((q.reg_read(UC_ARM_REG_R1),q.reg_read(UC_ARM_REG_R2),q.reg_read(UC_ARM_REG_R3))))
 call(u,0x8120202,APP+0xee8,8);call(u,0x812028e,APP+0xee8,0x165,9)
 u.mem_write(0x24010000,b'\x06')
 return u
def take(u,i,track,start,end,num,name,ofs=0,loop=0,play=1):
 a=APP+0xef8+i*20;call(u,0x81202b8,a,0x24010000)
 for k,v in ((0x164,track),(0x166,start),(0x167,end),(0x169,num),(0x16d,play),(OFS,ofs),(LOOP,loop)):call(u,0x8120264,a,k,v)
 nb=HEAP[0];HEAP[0]+=256;u.mem_write(nb,name+b'\0');w32(u,a+16,nb)
def build(u,t):
 u.sent=[];u.opened=[];u.mem_write(0x24010010,struct.pack('<H',t));call(u,0x8124030,APP,0x24010010)
 out=[];cur=None
 for _,k,v in u.sent:
  if k==0x16b:cur={};out.append(cur)
  elif cur is not None and k in (0x16f,0x166,0x167,0x168):cur[k]=v
 return [(c[0x166]/BAR,c[0x167]/BAR,c[0x168]/BAR,c[0x16f]) for c in out]
def lane(u,t):
 e=u32(u,APP+t*276+0x5f0c);n=struct.unpack('<H',u.mem_read(APP+t*276+0x5f10,2))[0]
 return [struct.unpack('<HHBB',u.mem_read(e+6*i,6)) for i in range(n)]
s=machine_with(stock);u=machine_with(patched)
for q in (s,u):take(q,0,0,0,8*BAR,1,b'T1.WAV');take(q,1,1,0,4*BAR,2,b'T2.WAV')
check(build(s,0)==build(u,0) and build(s,1)==build(u,1),'takes without clip fields: the play list as stock: '+str(build(u,0)))
# a clip: bars 5-7 of T1.WAV played at bar 13 of track 1, a pointer into the same file
take(u,2,0,12*BAR,14*BAR,3,b'T1.WAV',ofs=4*BAR,loop=PTR)
g=build(u,0)
check(g==[(0,8,0,g[0][3]),(12,14,4,g[0][3])],'a clip of T1.WAV at bar 13 from bar 5 of the file, through the stream of the take that owns the file: '+str(g))
check(len(u.opened)<=1 and [a for a,_,_,_ in lane(u,0)]==[0] and call(u,0x8120234,APP+0xef8+40,0x16d)==1,'one stream for the file on the track; the clip keeps Play on: '+str(lane(u,0))+' '+str(u.opened))
# a loop: a 1-bar snippet repeated 4 times
take(u,3,1,8*BAR,12*BAR,4,b'T2.WAV',ofs=2*BAR,loop=PTR|BAR)
g=build(u,1)
check([x[:3] for x in g]==[(0,4,0),(8,9,2),(9,10,2),(10,11,2),(11,12,2)] and len({x[3] for x in g})==1,'a clip looping 1 bar from bar 3 of T2.WAV over bars 9-13: four laps, each from the same place in the file, one stream: '+str(g))
# a later take over the clip wins, as stock
take(u,4,1,9*BAR,10*BAR,5,b'T5.WAV')
g=build(u,1)
check([x[:3] for x in g]==[(0,4,0),(8,9,2),(9,10,0),(10,11,2),(11,12,2)] and len({x[3] for x in g})==2,'a newer take over a lap plays on top (stock order by take number): '+str(g))
# a take that starts later in its file (start trimmed)
take(u,5,2,2*BAR,5*BAR,6,b'T6.WAV',ofs=BAR)
check([x[:3] for x in build(u,2)]==[(2,5,1)],'a take trimmed at its start plays from 1 bar into its file')
print(H.checks,'clip field checks passed; the stream jumps at clip edges and laps need hardware.')

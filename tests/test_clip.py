"""Track edits (CLIP.md): COPY, CUT, PASTE, UNDO on EDIT page 2. The stock
track build 0x08124030 runs on takes set up as asset sets (the stock set
code), with the edit hook before its resolver; substituted: stream file
open, file name lookup and the M7 mailbox, whose messages are the result.
"""
from firmware_harness import *
import firmware_harness as H
L=M['symbols']['clip4']
APP=0x300173d0;SET=APP+0xe48;BAR=3840
HEAP=[0xc0010000]
def alloc(q):
 a=HEAP[0];HEAP[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
check(bl_target(stock,0x81241e4)==0x811fe7e and bl_target(patched,0x81241e4)==L['clip_resolve_shim'],'track play list resolver call goes through the edits')

def machine_with(image):
 u=machine(image);HEAP[0]=0xc0010000
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000)
 w32(u,SET,0x080dfe20);w32(u,0x080dfe20,0x80dfe01);stub(u,0x80dfe00,lambda q:q.reg_write(UC_ARM_REG_R0,8))
 for t in range(12):                               # lanes: 255 entries of 6 bytes
  buf=HEAP[0];HEAP[0]+=255*6+16;w32(u,APP+t*276+0x5f0c,buf);u.mem_write(APP+t*276+0x5f10,b'\0\0')
 segs=HEAP[0];HEAP[0]+=255*40+16;w32(u,APP+0x740c,segs);u.mem_write(APP+0x740c+0x204,bytes(8))
 u.mem_write(APP+0x7618,bytes(64))
 name=HEAP[0];HEAP[0]+=16;u.mem_write(name,b'take.wav\0')
 stub(u,0x81052aa,lambda q:q.reg_write(UC_ARM_REG_R0,name))
 for a in (0x810a470,0x811f0fc,0x81438ac,0x810311c):stub(u,a,lambda q:None)
 u.sent=[];stub(u,0x8108784,lambda q:u.sent.append((q.reg_read(UC_ARM_REG_R1),q.reg_read(UC_ARM_REG_R2),q.reg_read(UC_ARM_REG_R3))))
 return u
def asset(u,i,track,start,end,take):
 a=APP+0xef8+i*20;call(u,0x8120202,a,8)
 for k,v in ((0x164,track),(0x166,start),(0x167,end),(0x169,take),(0x16d,1),(0x16e,i)):call(u,0x812028e,a,k,v)
def get(u,s,k):return call(u,0x8120234,s,k)
def build(u,t):
 u.sent=[];u.mem_write(0x24010010,struct.pack('<H',t));call(u,0x8124030,APP,0x24010010);return segments(u)
def segments(u):
 out=[];cur=None
 for _,k,v in u.sent:
  if k==0x16b:cur={};out.append(cur)
  elif cur is not None and k in (0x16f,0x166,0x167,0x168):cur[k]=v
 return [(c[0x166]//BAR*1.0 if c[0x166]%BAR==0 else c[0x166]/BAR,c[0x167]/BAR,c[0x168]/BAR,c[0x16f]!=0xffff) for c in out]
def transport(u,cursor,i,o):u.mem_write(APP+0x73e0,struct.pack('<qqqq',cursor,0,i,o))
CB=0x24010100
def press(u,which):
 u.sent=[];return call(u,L['clip_button'],which,CB)
COPY,CUT,PASTE,UNDO=range(4)

s=machine_with(stock);u=machine_with(patched)
for q in (s,u):asset(q,0,0,0,16*BAR,1);asset(q,1,1,0,8*BAR,2)
check(build(s,0)==build(u,0)==[(0,16,0,True)],'no edits: the track builds exactly as stock (one take, bars 1-17)')
check(build(s,1)==build(u,1),'no edits: another track as stock')
n,p=struct.unpack('<H',u.mem_read(SET+10,2))[0],u32(u,SET+4);ids=[struct.unpack('<H',u.mem_read(p+8*i,2))[0] for i in range(n)]
check(ids[-45:]==list(range(0x86,0xb3)) and len(set(ids))==n and all(get(u,SET,0x86+i)==0 for i in range(45)) and n<=struct.unpack('<H',u.mem_read(SET+12,2))[0],'transport set: 45 edit settings (0x86..0xb2), empty, no id twice (%d of %d)'%(n,struct.unpack('<H',u.mem_read(SET+12,2))[0]))
u.mem_write(APP+0x7398,b'\0\0');transport(u,0,4*BAR,6*BAR)
check(press(u,CUT)==1,'CUT on track 1, bars 5-7')
check(segments(u)==[(0,4,0,True),(6,16,6,True)],'CUT: a gap from bar 5 to 7; after it the take plays on at its own place: '+str(segments(u)))
w=[get(u,SET,0x86+i) for i in range(3)]
check(w==[(4*BAR//15)|1<<26,(6*BAR//15)|0<<26,(4*BAR//15)|0<<26],'CUT kept in the project: IN, OUT, track (units of 1/64 note)')
check(get(u,APP+0xef8,0x16d)==1,'the cut take keeps Play on')
transport(u,0,8*BAR,10*BAR);check(press(u,COPY)==1,'COPY bars 9-11 of track 1')
u.mem_write(APP+0x7398,b'\x01\0');transport(u,12*BAR,0,BAR)
check(press(u,PASTE)==1,'PASTE on track 2 at bar 13')
check(segments(u)==[(0,8,0,True),(12,14,8,True)],'PASTE: track 2 plays track 1\'s bars 9-11 from bar 13, from its own stream slot: '+str(segments(u)))
transport(u,2*BAR,0,BAR);press(u,PASTE)
check(segments(u)==[(0,2,0,True),(2,4,8,True),(4,8,4,True),(12,14,8,True)],'PASTE over the take: the paste on top, the take on each side: '+str(segments(u)))
u.mem_write(APP+0x7398,b'\0\0');transport(u,0,0,BAR);press(u,COPY)
transport(u,4*BAR,0,BAR);press(u,PASTE)
seg=segments(u)
check(seg[:2]==[(0,4,0,True),(4,5,0,True)] and seg[-1]==(6,16,6,True),'PASTE into the cut, same track: bar 1 again at bar 5, the rest of the gap silent: '+str(seg))
check(press(u,UNDO)==1 and segments(u)==[(0,4,0,True),(6,16,6,True)],'UNDO: the last paste gone')
check(press(u,UNDO)==1 and segments(u)==[(0,8,0,True),(12,14,8,True)],'next UNDO: the paste at bar 3 on track 2 gone (the track of that edit, whatever is selected): '+str(segments(u)))
press(u,UNDO);press(u,UNDO)
check(segments(u)==[(0,16,0,True)] and get(u,APP+0xef8,0x16d)==1 and get(u,APP+0xef8+20,0x16d)==1,'UNDO back to the start: track 1 as recorded; every take keeps Play on (the pasted take too, though track 2 no longer plays it)')
l1=u32(u,APP+276+0x5f0c);n1=struct.unpack('<H',u.mem_read(APP+276+0x5f10,2))[0]
check(n1==2 and u.mem_read(l1+6+5,1)[0]==1,'track 2 keeps the lane entry of track 1\'s take (its slot stays until the project loads again)')
check(press(u,UNDO)==0,'UNDO with no edits: nothing')
transport(u,0,4*BAR,6*BAR)
for i in range(15):press(u,CUT)
check(get(u,SET,0x86+42)!=0 and press(u,CUT)==0,'15 edits per project, then CUT does nothing')
for i in range(15):press(u,UNDO)
u.mem_write(APP+0x7408,b'\1');check(press(u,CUT)==0 and get(u,SET,0x86)==0,'no edits while playing')
print(H.checks,'track edit checks passed; SD streams of pasted parts, timeline display and sound need hardware.')

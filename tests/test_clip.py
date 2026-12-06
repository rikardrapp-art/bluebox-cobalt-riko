"""Track edits (CLIP.md): COPY, CUT, PASTE, UNDO on EDIT page 2. The stock
track build 0x08124030 runs on takes set up as asset sets (the stock set
code), with the edit hook before its resolver; substituted: stream file
open, file name lookup, the M7 mailbox (whose messages are the result), the
project name and path helpers and FatFs (an in-memory SD card).
"""
from firmware_harness import *
import firmware_harness as H
L=M['symbols']['clip4']
APP=0x300173d0;SET=APP+0xe48;BAR=3840;LINE=0x38800ee0
HEAP=[0xc0010000]
def alloc(q):
 a=HEAP[0];HEAP[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
check(bl_target(stock,0x81241e4)==0x811fe7e and bl_target(patched,0x81241e4)==L['clip_resolve_shim'],'track play list resolver call goes through the edits')

SD={}
def cstr(q,a):return bytes(q.mem_read(a,256)).split(b'\0')[0].decode()
def machine_with(image,name='Proj'):
 u=machine(image);HEAP[0]=0xc0010000
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000)
 w32(u,SET,0x080dfe20);w32(u,0x080dfe20,0x80dfe01);stub(u,0x80dfe00,lambda q:q.reg_write(UC_ARM_REG_R0,8))
 for t in range(12):                               # lanes: 255 entries of 6 bytes
  buf=HEAP[0];HEAP[0]+=255*6+16;w32(u,APP+t*276+0x5f0c,buf);u.mem_write(APP+t*276+0x5f10,b'\0\0')
 segs=HEAP[0];HEAP[0]+=255*40+16;w32(u,APP+0x740c,segs);u.mem_write(APP+0x740c+0x204,bytes(8))
 u.mem_write(APP+0x7618,bytes(64))
 fn=HEAP[0];HEAP[0]+=16;u.mem_write(fn,b'take.wav\0')
 stub(u,0x81052aa,lambda q:q.reg_write(UC_ARM_REG_R0,fn))
 for a in (0x810a470,0x811f0fc,0x81438ac,0x810311c,0x8123454):stub(u,a,lambda q:None)   # 0x08123454: UI refresh after lane changes
 u.sent=[];stub(u,0x8108784,lambda q:u.sent.append((q.reg_read(UC_ARM_REG_R1),q.reg_read(UC_ARM_REG_R2),q.reg_read(UC_ARM_REG_R3))))
 call(u,0x8120202,APP+0xee8,8);call(u,0x812028e,APP+0xee8,0x165,3)   # take counter: takes 1, 2 recorded
 # EDIT page block: buttons, then struct edit_state {page, title[32], copy(24), store*}
 blk=HEAP[0];HEAP[0]+=10*160+64+16;w32(u,LINE+12,blk)
 st=HEAP[0];HEAP[0]+=8+64+512*20+16;u.mem_write(st,struct.pack('<II',0x44454242,0)+bytes(64))
 w32(u,blk+1600+64,st);u.store=st       # copy is 8-aligned: store* at +64
 # project name, path helpers, FatFs on a dict
 u.name=name
 stub(u,0x8122458,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R1),u.name.encode()+b'\0'))
 stub(u,0x811f0e0,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R0),b'Projects/'+cstr(q,q.reg_read(UC_ARM_REG_R2)).encode()+b'\0'))
 stub(u,0x81024e4,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R0),(cstr(q,q.reg_read(UC_ARM_REG_R2))+'/'+cstr(q,q.reg_read(UC_ARM_REG_R3))).encode()+b'\0'))
 FIL=HEAP[0];HEAP[0]+=128;w32(u,0x3001eb38,FIL);u.open=None
 def f_open(q):
  path=cstr(q,q.reg_read(UC_ARM_REG_R1));mode=q.reg_read(UC_ARM_REG_R2)
  if mode&8:SD[path]=b''
  elif path not in SD:q.reg_write(UC_ARM_REG_R0,4);return
  u.open=[path,0];q.reg_write(UC_ARM_REG_R0,0)
 def f_read(q):
  p,pos=u.open;n=q.reg_read(UC_ARM_REG_R2);d=SD[p][pos:pos+n];q.mem_write(q.reg_read(UC_ARM_REG_R1),d);u.open[1]+=len(d)
  w32(q,q.reg_read(UC_ARM_REG_R3),len(d));q.reg_write(UC_ARM_REG_R0,0)
 def f_write(q):
  p,_=u.open;n=q.reg_read(UC_ARM_REG_R2);SD[p]+=bytes(q.mem_read(q.reg_read(UC_ARM_REG_R1),n))
  w32(q,q.reg_read(UC_ARM_REG_R3),n);q.reg_write(UC_ARM_REG_R0,0)
 stub(u,0x811a190,f_open);stub(u,0x811a4ac,f_read);stub(u,0x811a64c,f_write)
 stub(u,0x811a9bc,lambda q:(setattr(u,'open',None),q.reg_write(UC_ARM_REG_R0,0)))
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
 return [(c[0x166]/BAR,c[0x167]/BAR,c[0x168]/BAR,c[0x16f]!=0xffff) for c in out]
def transport(u,cursor,i,o):u.mem_write(APP+0x73e0,struct.pack('<qqqq',cursor,0,i,o))
def select(u,t):u.mem_write(APP+0x7398,struct.pack('<H',t))
CB=0x24010100
def press(u,which):
 u.sent=[];return call(u,L['clip_button'],which,CB)
COPY,CUT,PASTE,UNDO=range(4)
def nops(u):return struct.unpack('<I',u.mem_read(u.store+4,4))[0]

s=machine_with(stock);u=machine_with(patched)
for q in (s,u):asset(q,0,0,0,16*BAR,1);asset(q,1,1,0,8*BAR,2)
check(build(s,0)==build(u,0)==[(0,16,0,True)],'no edits: the track builds exactly as stock (one take, bars 1-17)')
check(build(s,1)==build(u,1),'no edits: another track as stock')
select(u,0);transport(u,0,4*BAR,6*BAR)
check(press(u,CUT)==1 and segments(u)==[(0,4,0,True),(6,16,6,True)],'CUT bars 5-7 on track 1: a gap, the take plays on after it at its own place: '+str(segments(u)))
E=M['symbols']['edit4']
def view(u,t):
 n=struct.unpack('<H',u.mem_read(u.store+72+2*t,2))[0]
 if n==0xffff:return None
 return [tuple(x/BAR for x in struct.unpack('<ii',u.mem_read(u.store+96+(t*64+i)*8,8))) for i in range(n)]
def timeline(u):
 got=[];stub(u,0x812fe42,lambda q:got.append((q.reg_read(UC_ARM_REG_R1),struct.unpack('<q',q.mem_read(q.reg_read(UC_ARM_REG_R2),8))[0]/BAR,struct.unpack('<q',q.mem_read(q.reg_read(UC_ARM_REG_R3),8))[0]/BAR)))
 stub(u,0x812fcf4,lambda q:None)
 u.mem_write(0x24010200,struct.pack('<qq',0,BAR))
 for t,(a,b) in ((0,(0,16)),(1,(0,8))):u.mem_write(0x24010210,struct.pack('<qq',a*BAR,b*BAR));call(u,E['edit_timeline_clip'],0x24020000,t,0x24010210,0x24010218)
 call(u,E['edit_timeline_range'],0x24020000,0x24010200,0x24010208)
 return got
check(view(u,0)==[(0,4),(6,16)] and view(u,1) is None,'timeline view: the cut track as two pieces, other tracks as stock')
check(timeline(u)==[(1,0,8),(0,0,4),(0,6,16)],'EDIT timeline: the stock box of the cut track\'s take is skipped, its two pieces drawn; track 2 as stock: '+str(timeline(u)))
f=SD.get('Projects/Proj/edits.bin',b'')
check(f[:8]==struct.pack('<II',0x44454242,1) and len(f)==8+20 and struct.unpack('<BBBxiiii',f[8:28])[:6]==(1,0,0,4*BAR,6*BAR,4*BAR),'saved at once: Projects/Proj/edits.bin, one operation in ticks')
check(get(u,APP+0xef8,0x16d)==1,'the cut take keeps Play on')
transport(u,0,8*BAR,10*BAR);check(press(u,COPY)==1,'COPY bars 9-11 of track 1')
select(u,1);transport(u,12*BAR,0,BAR)
check(press(u,PASTE)==1 and segments(u)==[(0,8,0,True),(12,14,8,True)],'PASTE on track 2 at bar 13: track 1\'s bars 9-11, from its own stream slot: '+str(segments(u)))
transport(u,2*BAR,0,BAR);press(u,PASTE)
check(segments(u)==[(0,2,0,True),(2,4,8,True),(4,8,4,True),(12,14,8,True)],'PASTE over the take: the paste on top, the take on each side: '+str(segments(u)))
# copy what track 2 sounds like (with its pastes) onto track 3
transport(u,0,0,16*BAR);press(u,COPY);select(u,2);transport(u,0,0,BAR)
check(press(u,PASTE)==1 and segments(u)==[(0,2,0,True),(2,4,8,True),(4,8,4,True),(12,14,8,True)],'COPY of a track with pastes, PASTE on track 3: what track 2 plays, pastes included: '+str(segments(u)))
press(u,UNDO)
# same track: copy bar 1, paste into the cut
select(u,0);transport(u,0,0,BAR);press(u,COPY);transport(u,4*BAR,0,BAR);press(u,PASTE)
check(segments(u)==[(0,4,0,True),(4,5,0,True),(6,16,6,True)],'PASTE into the cut, same track: bar 1 again at bar 5, the rest of the gap silent: '+str(segments(u)))
# a take recorded after the edits plays over them
asset(u,2,0,3*BAR,7*BAR,3);call(u,0x8120264,APP+0xee8,0x165,4)
check(build(u,0)==[(0,3,0,True),(3,7,0,True),(7,16,7,True)],'a take recorded after the edits plays over the cut and the paste: '+str(segments(u)))
call(u,0x8120264,APP+0xef8+40,0x16d,0);call(u,0x8120264,APP+0xee8,0x165,3)
check(build(u,0)==[(0,4,0,True),(4,5,0,True),(6,16,6,True)],'(that take off again)')
# another project, and back: the list follows the project folder
n=nops(u);u.name='Other'
check(build(u,0)==[(0,16,0,True)] and nops(u)==0,'another project: its own (empty) list, track 1 as recorded')
u.name='Proj'
check(build(u,0)==[(0,4,0,True),(4,5,0,True),(6,16,6,True)] and nops(u)==n,'back to the project: the list read from edits.bin, the same play list')
check(press(u,UNDO)==1 and segments(u)==[(0,4,0,True),(6,16,6,True)],'UNDO: the last paste gone')
check(press(u,UNDO)==1 and segments(u)==[(0,8,0,True),(12,14,8,True)],'next UNDO: the paste at bar 3 on track 2 gone (the track of that edit, whatever is selected): '+str(segments(u)))
press(u,UNDO);press(u,UNDO)
check(segments(u)==[(0,16,0,True)] and nops(u)==0 and SD['Projects/Proj/edits.bin']==struct.pack('<II',0x44454242,0),'UNDO back to the start: track 1 as recorded, the file empty')
check(get(u,APP+0xef8,0x16d)==1 and get(u,APP+0xef8+20,0x16d)==1,'every take keeps Play on')
l1=u32(u,APP+276+0x5f0c);n1=struct.unpack('<H',u.mem_read(APP+276+0x5f10,2))[0]
check(n1==2 and u.mem_read(l1+6+5,1)[0]==1,'track 2 keeps the lane entry of track 1\'s take (its slot stays until the project loads again)')
check(press(u,UNDO)==0,'UNDO with no edits: nothing')
u.mem_write(u.store+4,struct.pack('<I',512));transport(u,0,4*BAR,6*BAR)
check(press(u,CUT)==0,'512 edits per project, then CUT does nothing')
u.mem_write(u.store+4,struct.pack('<I',0));u.mem_write(APP+0x7408,b'\1')
check(press(u,CUT)==0 and nops(u)==0,'no edits while playing')
print(H.checks,'track edit checks passed; SD files, streams of pasted parts, timeline display and sound need hardware.')

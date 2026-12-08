"""B page list (POINTER_CLIPS.md step 3): the stock Edit Configuration list
builder 0x081293ac runs as firmware code over takes and clips set up with
the stock set code; the hooks group a file's takes and sort them by start,
indent clips, show where each plays (and its laps) in column 1 and colour
clips. Substituted: the two settings it reads (0x08121b50), the file name
lookup for the take rows and the table layout pass (drawing).
"""
from firmware_harness import *
import firmware_harness as H
L=M['symbols']['clip4']
APP=0x300173d0;BAR=3840;OFS=0x86;LOOP=0x87;PTR=0x40000000
HEAP=[0xc0010000]
def alloc(q):
 a=HEAP[0];HEAP[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
def cstr(q,a,n=84):return bytes(q.mem_read(a,n)).split(b'\0')[0].decode()
def machine_with(image):
 u=machine(image);HEAP[0]=0xc0010000
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0)
 u.mem_write(0x24010000,b'\x06')
 for i in range(1024):
  a=APP+0xef8+i*20
  if i<16:call(u,0x81202b8,a,0x24010000);call(u,0x810523a,a+16)
  else:u.mem_write(a,bytes(20));nb=HEAP[0];HEAP[0]+=16;u.mem_write(nb,bytes(16));w32(u,a+16,nb)
 calls=[0]
 def setting(q):
  w32(q,q.reg_read(UC_ARM_REG_R3),0 if calls[0]%2==0 else 2);calls[0]+=1   # then: 2 tracks
 stub(u,0x8121b50,setting)
 def name(q):                                     # the row name: the file name
  i=u32(q,q.reg_read(UC_ARM_REG_R1));q.mem_write(q.reg_read(UC_ARM_REG_R2),cstr(q,u32(q,APP+0xef8+i*20+16),64).encode()+b'\0');q.reg_write(UC_ARM_REG_R0,1)
 stub(u,0x81233b0,name)
 stub(u,0x813fa1a,lambda q:None)                  # the table's layout (drawing)
 u.view=HEAP[0];HEAP[0]+=0xa0000;u.mem_write(u.view,bytes(0xa0000))
 return u
def take(u,i,track,start,end,num,name,ofs=0,loop=0,play=1):
 a=APP+0xef8+i*20;nb=HEAP[0];HEAP[0]+=256;u.mem_write(nb,name.encode()+b'\0');call(u,0x810526c,a+16,nb)
 for k,v in ((0x164,track),(0x166,start),(0x167,end),(0x169,num),(0x16d,play),(OFS,ofs),(LOOP,loop)):call(u,0x8120264,a,k,v)
def rows(u):
 T=u.view+0x1a38;n=u32(u,T+0x8c13c);out={}
 for k in range(n):
  c=T+0x11c+k*272;r,col=struct.unpack('<HH',u.mem_read(c+50,4));out.setdefault(r,{})[col]=cstr(u,c+109)
 return [(out[r].get(1,''),out[r].get(2,''),u32(u,T+(0x22046+r)*4+4)) for r in sorted(out) if out[r].get(1,'')!='(NO FILES)']
s=machine_with(stock);u=machine_with(patched)
for q in (s,u):
 take(q,0,0,0,16*BAR,1,'T1.WAV');take(q,1,0,0,8*BAR,2,'T2.WAV',play=0);take(q,2,1,0,4*BAR,3,'T3.WAV')
call(s,0x81293ac,s.view);call(u,0x81293ac,u.view)
a=rows(s);b=rows(u)
check([x[1:] for x in a]==[x[1:] for x in b] and [x[0] for x in a]==['T1.WAV','T2.WAV','T3.WAV'],'takes without clips: the stock rows, ACTIVE and colours: '+str(a))
check([x[0] for x in b]==['T1.WAV  1:1-17:1','T2.WAV  1:1-9:1','T3.WAV  1:1-5:1'],'each take shows where it plays after its name: '+str(b))
del s
# clips: a cut T1 (two parts), a paste of T3 on track 1 looping, a later take
u=machine_with(patched)
take(u,0,0,0,4*BAR,1,'T1.WAV');take(u,1,0,20*BAR,24*BAR,4,'T3.WAV',ofs=BAR,loop=PTR|BAR)
take(u,2,0,6*BAR,16*BAR,1,'T1.WAV',ofs=6*BAR,loop=PTR);take(u,3,0,8*BAR,9*BAR+BAR//2,5,'T5.WAV')
take(u,4,1,0,4*BAR,3,'T3.WAV')
call(u,0x81293ac,u.view)
b=rows(u)
check([x[0] for x in b]==['T1.WAV  1:1-5:1','  T1.WAV  7:1-17:1','  T3.WAV  21:1-25:1 x4','T5.WAV  9:1-10:3','T3.WAV  1:1-5:1'],'track 1: T1 with its clip under it, the T3 clip, then T5 (files in the order they first come, takes by start); clips indented, laps shown: '+str(b))
check([x[2] for x in b]==[20,23,23,20,20],'clips in their own colour (23), takes as stock (20)')
# Sort (File menu): Time lists by start only, flat, newest first at one start
TS=APP+0xe48;u.mem_write(0x24018000,b'\x08');call(u,0x81202b8,TS,0x24018000)   # the transport set (type 8)
w32(u,TS,0x80dfe28);w32(u,0x80dfe28,0x80dfe21);stub(u,0x80dfe20,lambda q:q.reg_write(UC_ARM_REG_R0,8))   # its type method (the C++ constructor sets the vtable; a flash address as loop_transport_set checks)
check(TS and call(u,0x8120234,TS,0x18a)==0,'Sort is Take by default (transport setting 0x18a, saved with the project)')
def bl_at(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4]);s_=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s_<<24)|((1-(j1^s_))<<23)|((1-(j2^s_))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s_ else off)
check(bl_at(stock,0x8129c66)==0x813dd90 and bl_at(patched,0x8129c66)==L['b_menu'] and struct.unpack('<I',patched[0x814b540-0x8040000:0x814b544-0x8040000])[0]==L['b_event']|1,'the File menu add of Delete goes through b_menu; the menu picks through b_event')
added=[];stub(u,0x813dd90,lambda q:added.append((cstr(q,q.reg_read(UC_ARM_REG_R1)),q.reg_read(UC_ARM_REG_R2))))
call(u,L['b_menu'],0x24019000,0x8146adc,0x128,15)
check(added==[('Delete',0x128),('Sort',0x12b),('Make WAV',0x1b3)],'the File menu: Add, Remove, Rename, Delete, then Sort (event 0x12b) and Make WAV (0x1b3): '+str(added))
shown=[];stub(u,0x813dc66,lambda q:shown.append(q.reg_read(UC_ARM_REG_R1)));stub(u,0x8138220,lambda q:None)
stockev=[];stub(u,0x8129790,lambda q:(stockev.append(1),q.reg_write(UC_ARM_REG_R0,1)))
ev=0x24017200;u.mem_write(ev,struct.pack('<H10xH',2,0x128)+bytes(8))
call(u,L['b_event'],u.view,ev)
u.mem_write(ev,struct.pack('<H10xH',2,0x12b)+bytes(8));u.mem_write(APP+0x73a1,b'\0')
r_=call(u,L['b_event'],u.view,ev)
check(stockev==[1] and r_==0 and call(u,0x8120234,TS,0x18a)==1 and shown==[1] and u.mem_read(APP+0x73a1,1)==b'\1' and u.mem_read(u.view+0x1a30,1)==b'\1','Sort: other picks go to stock; Sort switches to Time, closes the menu, marks the project changed and rebuilds the list')
u.mem_write(u.view,bytes(0xa0000));call(u,0x81293ac,u.view);b=rows(u)
check([x[0] for x in b]==['T1.WAV  1:1-5:1','T1.WAV  7:1-17:1','T5.WAV  9:1-10:3','T3.WAV  21:1-25:1 x4','T3.WAV  1:1-5:1'] and [x[2] for x in b]==[20,23,20,23,20],'Sort Time: each track flat by start, no indent, clip colour kept: '+str(b))
take(u,5,0,8*BAR,9*BAR,7,'T7.WAV');u.mem_write(u.view,bytes(0xa0000));call(u,0x81293ac,u.view)
check([x[0] for x in rows(u)][2:4]==['T7.WAV  9:1-10:1','T5.WAV  9:1-10:3'],'same start: the newest take first (the one heard)')
u.mem_write(u32(u,APP+0xef8+5*20+16),b'\0')   # T7 gone again
u.mem_write(u.view+0x1a30,b'\0');call(u,L['b_event'],u.view,ev)
check(call(u,0x8120234,TS,0x18a)==0,'Sort again: back to Take')
# highlight: what is heard while playing (the store as the EDIT page makes it)
LINE=0x38800ee0;blk=HEAP[0];HEAP[0]+=11*160+96;w32(u,LINE+12,blk)
st=HEAP[0];HEAP[0]+=16384;u.mem_write(st,struct.pack('<I',0x50494c43)+bytes(16380));w32(u,blk+1760+64,st)
u.mem_write(st+4+64+20+12,b'\xff'*24)            # b_heard: none
stub(u,0x8122458,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R1),b'\0'))
def rebuild(u):                                   # a fresh table (stock clears the cells' drawing objects)
 u.mem_write(u.view,bytes(0xa0000));call(u,0x81293ac,u.view)
rebuild(u)
check(u32(u,st+4+64+20)==u.view and [x[2] for x in rows(u)]==[20,23,23,20,20],'stopped: no highlight; the list remembers its view')
eng=HEAP[0];HEAP[0]+=0x8000;w32(u,0x3000a894,eng);u.mem_write(eng+0x78b0,struct.pack('<q',21*BAR));u.mem_write(APP+0x7408,b'\1')
w32(u,0x3001eb3c,1000);u.mem_write(u.view+0x1a30,b'\0');call(u,L['clip_tick'])
check(u.mem_read(u.view+0x1a30,1)==b'\1','playing: a change of what is heard asks the view to build its list again')
rebuild(u)
check([x[2] for x in rows(u)]==[20,23,15,20,20],'at bar 22 the looping T3 clip on track 1 is heard (white); track 2 plays nothing there: '+str(rows(u)))
u.mem_write(u.view+0x1a30,b'\0');w32(u,0x3001eb3c,1050);u.mem_write(eng+0x78b0,struct.pack('<q',2*BAR));call(u,L['clip_tick'])
check(u.mem_read(u.view+0x1a30,1)==b'\0','checked 10 times a second, not more')
w32(u,0x3001eb3c,1100);call(u,L['clip_tick']);rebuild(u)
check([x[2] for x in rows(u)]==[15,23,23,20,15],'at bar 3: T1 on track 1 and T3 on track 2 are heard: '+str(rows(u)))
# knobs on the selected take (stopped): 1 start, 2 end, 3 move; REP - and +; UNDO
u.mem_write(APP+0x7408,b'\0')
builds=[];stub(u,0x8124030,lambda q:builds.append(struct.unpack('<H',q.mem_read(q.reg_read(UC_ARM_REG_R1),2))[0]))
stub(u,0x8123454,lambda q:None);stub(u,0x8129a08,lambda q:q.reg_write(UC_ARM_REG_R0,7))
def knob(k,d):
 ev=0x24017000;u.mem_write(ev,struct.pack('<H10xHxxh',50,k,d)+bytes(8));u.mem_write(u.view+0x1a30,b'\0')
 return call(u,L['b_notify'],u.view,ev)
def tk(i):return (call(u,0x8120234,APP+0xef8+i*20,0x166)/BAR,call(u,0x8120234,APP+0xef8+i*20,0x167)/BAR,(call(u,0x8120234,APP+0xef8+i*20,LOOP)&0x3fffffff)/BAR)
w32(u,u.view+0x1a2c,1)                            # the looping T3 clip, bars 21-25, 1-bar laps
evq=0x24017400
def rep(id_):
 u.mem_write(evq,struct.pack('<H10xH',2,id_)+bytes(8));u.mem_write(u.view+0x1a30,b'\0');return call(u,L['b_event'],u.view,evq)
check(knob(0,1)==7,'knob 0 stays the stock list selection')
check(rep(0x1b2)==0 and rep(0x1b2)==0 and tk(1)==(20,26,1) and builds[-1]==0 and u.mem_read(u.view+0x1a30,1)==b'\1','REP + twice: two more laps (x6, to bar 27); the track is built again and the list shows it: '+str(tk(1)))
w32(u,0x3001eb3c,5000);knob(3,1)
check(tk(1)==(21,27,1),'knob 3 +1: the clip moves a bar (SNAP Bar), keeping its length: '+str(tk(1)))
w32(u,0x3001eb3c,9000);knob(2,-1)
check(tk(1)==(21,26,1),'knob 2 -1: its end a bar earlier: '+str(tk(1)))
w32(u,0x3001eb3c,9500);knob(2,-1)
w32(u,0x3001eb3c,9800);knob(1,1)
check(tk(1)==(22,25,1),'knob 1 +1 on a looping clip: its start a whole lap later (the laps stay in place): '+str(tk(1)))
w32(u,u.view+0x1a2c,3)                            # T5: bars 9-10:3, no loop
w32(u,0x3001eb3c,12000);knob(1,-1)
j=u32(u,u.view+0x1a2c);play=lambda i:call(u,0x8120234,APP+0xef8+i*20,0x16d);ofs=lambda i:call(u,0x8120234,APP+0xef8+i*20,OFS)
check(j!=3 and tk(j)==(8,9.5,0) and ofs(j)==0 and play(3)==0 and play(j)==1,'knob 1 -1 on a recorded take (T5): it goes inactive, a clip of it is selected; its start cannot go before the file: '+str((j,tk(j),ofs(j))))
knob(1,1)
check(tk(j)==(9,9.5,0) and ofs(j)==BAR,'knob 1 +1: the start a bar later, the file read from a bar in, so the sound stays in place: '+str((tk(j),ofs(j))))
u.mem_write(APP+0x73e0,bytes(32));u.mem_write(APP+0x7398,b'\0\0')
for n in range(4):call(u,L['clip_button'],3,0)
check(tk(3)==(8,9.5,0) and play(3)==1 and call(u,0x8120234,APP+0xef8+j*20,0x16d)==0 and tk(1)==(20,26,1),'four UNDOs (T5 active again, its clip gone): T5, the lap start, both end turns (one UNDO) and the move: '+str((tk(1),tk(3))))
call(u,L['clip_button'],3,0)
check(tk(1)==(20,24,1),'one more UNDO: the two REP presses, as it was')
# REP buttons in the bar: made on the stock layout event, File and Learn narrowed
stub(u,0x8137d04,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R0)+4,bytes(q.mem_read(q.reg_read(UC_ARM_REG_R1),16))))
texts={};stub(u,0x813820c,lambda q:texts.update({q.reg_read(UC_ARM_REG_R0):cstr(q,q.reg_read(UC_ARM_REG_R1))}))
kids=[];stub(u,0x813a344,lambda q:kids.append(q.reg_read(UC_ARM_REG_R1)));stub(u,0x8138154,lambda q:None)
w32(u,u.view+0x1a2c,1);ev=0x24017000;u.mem_write(ev,struct.pack('<H30x',212));call(u,L['b_notify'],u.view,ev)
R=lambda a:struct.unpack('<4i',u.mem_read(a+4,16))
bp=u32(u,st+4+64+20+12+24+12)
check(bp and kids==[bp,bp+160,bp+320] and [u32(u,bp+n*160+0x14) for n in range(3)]==[0x1b0,0x1b1,0x1b2],'the layout event makes the three buttons (-, value, +) as children of the view, once')
check([R(u.view+0x16bc),R(bp),R(bp+160),R(bp+320),R(u.view+0x175c)]==[(0,182,64,38),(64,182,48,38),(112,182,64,38),(176,182,48,38),(224,182,96,38)],'File 64, - 48, the laps 64, + 48, Learn 96 px wide, in the stock bar (38 high, 8 mm)')
check(texts.get(bp)=='-' and texts.get(bp+320)=='+' and texts.get(bp+160)=='x4','the value shows the laps of the selected clip: '+texts.get(bp+160,''))
call(u,L['b_notify'],u.view,ev);w32(u,u.view+0x1a2c,0xffffffff);knob(0,1)
check(len(kids)==3 and texts.get(bp+160)=='','made once; no take selected: the value is empty')
u.mem_write(APP+0x7408,b'\1')
check(knob(1,1)==7,'playing: the knobs move the selection as stock')
# Del: the stock delete keeps a file another take (a clip) plays
u.mem_write(APP+0x7408,b'\0')
gone=[];stub(u,0x810a5d8,lambda q:gone.append(cstr(q,q.reg_read(UC_ARM_REG_R1))))
stub(u,0x8126194,lambda q:None);stub(u,0x81052aa,lambda q:q.reg_write(UC_ARM_REG_R0,u32(q,q.reg_read(UC_ARM_REG_R0))))
stub(u,0x811f0fc,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R0),cstr(q,q.reg_read(UC_ARM_REG_R2)).encode()+b'\0'))
check(bl_at(stock,0x81299da)==0x8126378 and bl_at(patched,0x81299da)==L['clip_del'],'B page Delete goes through clip_del first')
P=lambda i:call(u,0x8120234,APP+0xef8+i*20,0x16d)
u.mem_write(0x24017100,struct.pack('<I',0));call(u,0x8120264,APP+0xef8,0x16d,1);u.mem_write(APP+0x73a1,b'\0')
call(u,L['clip_del'],APP,0x24017100)
check(gone==[] and cstr(u,u32(u,APP+0xef8+16))=='T1.WAV' and P(0)==0 and u.mem_read(APP+0x73a1,1)==b'\1','Delete on the recorded T1, whose clip plays at bar 7: the row and file stay, T1 only turns off')
u.mem_write(0x24017100,struct.pack('<I',2));call(u,L['clip_del'],APP,0x24017100)
check(gone==[],'Delete on the clip: the clip goes (stock), the file stays for T1')
u.mem_write(0x24017100,struct.pack('<I',3));call(u,L['clip_del'],APP,0x24017100)
check(gone==['T5.WAV'],'Delete on T5, used by nothing else: the file is deleted as in stock: '+str(gone))
print(H.checks,'B page checks passed; the B page look on the device needs hardware.')

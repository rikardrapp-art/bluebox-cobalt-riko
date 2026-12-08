"""Make WAV (POINTER_CLIPS.md step 10): the B page File menu entry copies the
part of a file a selected clip plays to a file of its own, and the clip then
plays that as an ordinary take. Firmware code: the hooks (clip4, wav4) and
the stock set code; the stock FatFs calls (f_open, f_read, f_write, f_lseek,
f_close) are replaced by an SD card in memory, the menu and track build by
stubs.
"""
from firmware_harness import *
import firmware_harness as H
L=M['symbols']['clip4'];W=M['symbols']['wav4']
APP=0x300173d0;BAR=3840;OFS=0x86;LOOP=0x87;PTR=0x40000000
HEAP=[0xc0010000]
def alloc(q):
 a=HEAP[0];HEAP[0]=(a+q.reg_read(UC_ARM_REG_R0)+15)&~15;q.reg_write(UC_ARM_REG_R0,a)
def cstr(q,a,n=200):return bytes(q.mem_read(a,n)).split(b'\0')[0].decode()
u=machine(patched);stub(u,0x8103128,alloc);call(u,0x8134cb8,0)
u.mem_write(0x24010000,b'\x06')
for i in range(1024):
 a=APP+0xef8+i*20
 if i<4:call(u,0x81202b8,a,0x24010000);call(u,0x810523a,a+16)
 else:u.mem_write(a,bytes(20));nb=HEAP[0];HEAP[0]+=16;u.mem_write(nb,bytes(16));w32(u,a+16,nb)
call(u,0x8120202,APP+0xe68,8);call(u,0x812028e,APP+0xe68,0x85,120)   # tempo 120
def take(i,track,start,end,num,name,ofs=0,loop=0,play=1):
 a=APP+0xef8+i*20;nb=HEAP[0];HEAP[0]+=256;u.mem_write(nb,name.encode()+b'\0');call(u,0x810526c,a+16,nb)
 for k,v in ((0x164,track),(0x166,start),(0x167,end),(0x169,num),(0x16d,play),(OFS,ofs),(LOOP,loop)):call(u,0x8120264,a,k,v)
G=lambda i,k:call(u,0x8120234,APP+0xef8+i*20,k)
# the store, as the EDIT page makes it
LINE=0x38800ee0;blk=HEAP[0];HEAP[0]+=11*160+96;w32(u,LINE+12,blk)
st=HEAP[0];HEAP[0]+=16384;u.mem_write(st,struct.pack('<I',0x50494c43)+bytes(16380));w32(u,blk+1760+64,st)
stub(u,0x8122458,lambda q:q.mem_write(q.reg_read(UC_ARM_REG_R1),b'P\0'))
for a in (0x813dc66,0x8138220,0x8123454):stub(u,a,lambda q:None)
built=[];stub(u,0x8124030,lambda q:built.append(1))
view=HEAP[0];HEAP[0]+=0xa0000;u.mem_write(view,bytes(0xa0000))
# the SD card: a 48 kHz stereo 24-bit file with a 44-byte header, frame k = k
def wav44(frames):
 data=b''.join((k&0xffffff).to_bytes(3,'little')*2 for k in range(frames))
 fmt=struct.pack('<HHIIHH',1,2,48000,48000*6,6,24)
 return b'RIFF'+struct.pack('<I',36+len(data))+b'WAVE'+b'fmt '+struct.pack('<I',16)+fmt+b'data'+struct.pack('<I',len(data))+data
SRC='.\\01-DR-00001.wav'
card={SRC:wav44(4*96000)}
fil={}
def f_open(q):
 fp,path,mode=q.reg_read(UC_ARM_REG_R0),cstr(q,q.reg_read(UC_ARM_REG_R1)),q.reg_read(UC_ARM_REG_R2)
 if mode&2:
  if path in card and mode&4:q.reg_write(UC_ARM_REG_R0,8);return   # FR_EXIST
  card[path]=b'';fil[fp]=[path,0,True]
 else:
  if path not in card:q.reg_write(UC_ARM_REG_R0,4);return          # FR_NO_FILE
  fil[fp]=[path,0,False]
 q.reg_write(UC_ARM_REG_R0,0)
def f_read(q):
 fp,buf,n,br=(q.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3))
 f=fil[fp];b=card[f[0]][f[1]:f[1]+n];f[1]+=len(b);q.mem_write(buf,b);w32(q,br,len(b));q.reg_write(UC_ARM_REG_R0,0)
def f_write(q):
 fp,buf,n,bw=(q.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3))
 f=fil[fp];c=card[f[0]];card[f[0]]=c[:f[1]]+bytes(q.mem_read(buf,n))+c[f[1]+n:];f[1]+=n;w32(q,bw,n);q.reg_write(UC_ARM_REG_R0,0)
def f_lseek(q):
 fp=q.reg_read(UC_ARM_REG_R0);fil[fp][1]=q.reg_read(UC_ARM_REG_R2)|q.reg_read(UC_ARM_REG_R3)<<32;q.reg_write(UC_ARM_REG_R0,0)
closed=[]
def f_close(q):
 fp=q.reg_read(UC_ARM_REG_R0);closed.append(fil.pop(fp,[None])[0]);q.reg_write(UC_ARM_REG_R0,0)
for a,f in ((0x811a190,f_open),(0x811a4ac,f_read),(0x811a64c,f_write),(0x811a9dc,f_lseek),(0x811a86e,f_close)):stub(u,a,f)
# the recorded take and a clip of it: bars 3-4 of the file, looping at bar 9 for 4 laps
take(0,0,0,4*BAR,1,SRC);take(1,0,8*BAR,12*BAR,1,SRC,ofs=2*BAR,loop=PTR|BAR)
def bl_at(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4]);s_=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s_<<24)|((1-(j1^s_))<<23)|((1-(j2^s_))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s_ else off)
added=[];stub(u,0x813dd90,lambda q:added.append(cstr(q,q.reg_read(UC_ARM_REG_R1))))
call(u,L['b_menu'],0x24019000,0x8146adc,0x128,15)
check(added==['Delete','Sort','Make WAV'],'the File menu: ... Delete, Sort, Make WAV: '+str(added))
ev=0x24017200
def menu_wav():u.mem_write(ev,struct.pack('<H10xH',2,0x1b3)+bytes(8));u.mem_write(view+0x1a30,b'\0');return call(u,L['b_event'],view,ev)
w32(u,view+0x1a2c,0);menu_wav()
check(len(card)==1 and G(0,0x16d)==1,'on a recorded take (not a clip): nothing')
w32(u,view+0x1a2c,1);u.mem_write(APP+0x73a1,b'\0');menu_wav()
NEW='.\\01-DR-00001-L1.wav'
f=card.get(NEW,b'')
check(len(f)==512+96000*6,'one lap (1 bar at 120 bpm, 96000 frames) copied to '+NEW+': '+str(len(f)))
check(f[:4]==b'RIFF' and struct.unpack('<I',f[4:8])[0]==504+96000*6 and f[8:16]==b'WAVEfmt ' and f[20:36]==card[SRC][20:36] and f[36:40]==b'JUNK' and struct.unpack('<I',f[40:44])[0]==460 and f[504:508]==b'data' and struct.unpack('<I',f[508:512])[0]==96000*6,'the stock 512-byte header: fmt from the source, JUNK to 504, data at 512')
check(f[512:]==card[SRC][44+2*96000*6:44+3*96000*6],'the data: frames 192000..287999 of the source (bar 3)')
check(cstr(u,u32(u,APP+0xef8+20+16))==NEW and G(1,OFS)==0 and G(1,LOOP)==BAR and (G(1,0x166),G(1,0x167))==(8*BAR,12*BAR),'the clip plays the new file from its start, no longer a pointer (ordinary colour, no indent), still 4 laps')
check(cstr(u,u32(u,APP+0xef8+16))==SRC and G(0,0x16d)==1,'the recorded take is untouched')
check(built and u.mem_read(APP+0x73a1,1)==b'\1' and u.mem_read(view+0x1a30,1)==b'\1' and not fil,'the track is built again, the project marked changed, the list rebuilt; every file closed')
call(u,L['clip_button'],3,0)
check(cstr(u,u32(u,APP+0xef8+20+16))==SRC and G(1,OFS)==2*BAR and G(1,LOOP)==PTR|BAR,'UNDO: the clip points into the source again (the new file stays on the card)')
menu_wav()
check('.\\01-DR-00001-L2.wav' in card,'again: -L1 is taken, so -L2')
u.mem_write(APP+0x7408,b'\1');n=len(card);menu_wav();u.mem_write(APP+0x7408,b'\0')
check(len(card)==n,'while playing: nothing')
print(H.checks,'Make WAV checks passed; the SD card itself, speed and the stock file work alongside need hardware.')

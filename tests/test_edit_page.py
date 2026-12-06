"""EDIT page 1 (EDIT_PAGE.md, MARKERS.md): IN / OUT, PUNCH, LOOP and the
markers. The stock EDIT view is built, laid out, refreshed and drawn by
firmware code, and the stock transport writer 0x08125440 runs; substituted:
arena allocation, clip-name lookup (no SD), the M7 mailbox, UI notifications,
the hardware fill (DMA2D) and the transport set's type method. Writes
tests/edit-page-preview.png.
"""
from firmware_harness import *
import firmware_harness as H
from PIL import Image
L=M['symbols']['edit4']
LINE=0x38800ee0;APP=0x300173d0;SET=APP+0xe48;V=0xc0300000;EV=0x24011000
COL=[0x3188,0x338c,0x3590];CUR=APP+0x73e0;IN=APP+0x73f0;OUT=APP+0x73f8
BAR=3840;BEAT=960;MARK_IDS=(0x17e,0x17f,0x181,0x189)
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
sent=[]
def view(image,build):
 u=machine(image);heap=[0xc0010000]
 u.mem_write(0x30000000,bytes(image[0x814d230-0x8040000:0x814d230-0x8040000+0x1000])) # M4 .data: palette, font
 def alloc(u):
  a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 stub(u,0x8121f4c,lambda u:u.reg_write(UC_ARM_REG_R0,0))
 u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000)
 w32(u,SET,0x080dfe20);w32(u,0x080dfe20,0x80dfe01);stub(u,0x80dfe00,lambda u:u.reg_write(UC_ARM_REG_R0,8))
 stub(u,0x8108784,lambda q:sent.append((q.reg_read(UC_ARM_REG_R2),q.reg_read(UC_ARM_REG_R3))))
 stub(u,0x813c384,lambda q:None)
 call(u,build,V);u.mem_write(V+4,struct.pack('<4i',0,20,290,220))
 u.mem_write(EV,struct.pack('<H30x',212));call(u,u32(u,u32(u,V)+52),V,EV)
 return u
def rect(u,a):return struct.unpack('<4i',u.mem_read(a+4,16))
def txt(u,a):return bytes(u.mem_read(a+0x31,32)).split(b'\0')[0].decode()
check([bl_target(stock,a) for a in (0x8134a98,0x8130f20)]==[0x8130bbc,0x8130e24] and [bl_target(patched,a) for a in (0x8134a98,0x8130f20)]==[L['edit_page_build'],L['edit_page_layout']],'EDIT view build and layout calls go through the page')
check(struct.unpack('<II',stock[0x814b9fc-0x8040000:0x814ba04-0x8040000])==(0x813041d,0x8130ed9) and struct.unpack('<II',patched[0x814b9fc-0x8040000:0x814ba04-0x8040000])==(L['edit_page_event']|1,L['edit_page_notify']|1),'EDIT view vtable: button, knob and refresh methods go through the page')
s=view(stock,0x8130bbc);u=view(patched,L['edit_page_build'])
base=u32(u,LINE+12);B=[base+i*160 for i in range(5)]  # LOOP PUNCH < MARK >
kids=[];c=u32(u,V+28)
while c:kids.append(c);c=u32(u,c+36)
check(base and all(b in kids for b in B) and [txt(u,b+0x34) for b in B]==['LOOP','PUNCH','<','MARK','>'] and [u32(u,b+0x14) for b in B]==[0x178,0x179,0x17a,0x17b,0x17c],'five buttons: children of the EDIT view, events 0x178..0x17c')
# titles: 6 px label text
lab=lambda q,o:bytes(q.mem_read(V+o+0x34+0x31,32)).split(b'\0')[0]
check(lab(u,COL[0])==lab(s,COL[0]) and lab(u,COL[1])==b'IN' and lab(u,COL[2])==b'OUT','titles PLAY FROM, IN, OUT: '+str([lab(u,o) for o in COL]))
check(all(rect(u,V+o+0x34)==rect(s,V+o+0x34) for o in COL),'titles keep their place')
t0=rect(s,V+COL[0]+0x34);bottom=rect(s,V+COL[0]+0x164)[1]
vals=[rect(u,V+o+0xc4) for o in COL];pe=rect(u,V+COL[0]+0x164)
rows=sorted({r[1] for r in vals+[pe]+[rect(u,b) for b in B]})
check(len(rows)==3 and rows[0]==bottom and vals[0][1]+vals[0][3]==t0[1] and all(r[3]>=40 for r in vals+[pe]+[rect(u,b) for b in B]),'three rows at least 40 px high (9 mm) between the bottom and the titles: '+str(rows))
check([rect(u,b)[0] for b in B[2:]]==[v[0] for v in vals] and [rect(u,b)[2] for b in B[2:]]==[v[2] for v in vals] and rect(u,B[1])[0]==vals[1][0] and rect(u,B[0])[0]==vals[2][0] and rect(u,B[1])[1]==rect(u,B[0])[1]==pe[1] and pe[0]==vals[0][0],'PLAY FROM value / Enable; IN, OUT values over PUNCH, LOOP; < MARK > along the bottom')
def children(q,g):
 out=[];c=u32(q,g+28)
 while c:out.append(c);c=u32(q,c+36)
 return out
check(V+COL[1]+0x164 in children(s,V+COL[1]) and V+COL[1]+0x164 not in children(u,V+COL[1]) and V+COL[2]+0x164 not in children(u,V+COL[2]) and V+COL[0]+0x164 in children(u,V+COL[0]),'stock punch Enable buttons unlinked: not drawn, not touched (PUNCH sets both)')
def get(id):return call(u,0x8120234,SET,id)
def button(id):u.mem_write(EV,struct.pack('<H10xIi',2,id,0)+bytes(16));return call(u,L['edit_page_event'],V,EV)
lit=lambda b:u.mem_read(b+0x96,1)[0]
check(get(0x17d)==0 and not lit(B[0]),'Loop Off by default, LOOP not lit')
u.mem_write(APP+0x73a1,b'\0');button(0x178)
check(get(0x17d)==1 and lit(B[0]) and u.mem_read(APP+0x73a1,1)==b'\1','LOOP tap: Loop On, lit, project marked changed')
sent.clear();button(0x179)
check(u.mem_read(APP+0x7401,2)==b'\1\1' and lit(B[1]) and (0x187,1) in sent and (0x188,1) in sent,'PUNCH tap: both stock punch enables on, sent to the M7, lit')
button(0x179);check(u.mem_read(APP+0x7401,2)==b'\0\0' and not lit(B[1]),'PUNCH tap again: both off')
u.mem_write(APP+0x7402,b'\1');u.mem_write(EV,struct.pack('<H30x',107));call(u,L['edit_page_notify'],V,EV)
check(lit(B[1]),'PUNCH lit when either stock enable is on (old projects)')
u.mem_write(APP+0x7402,b'\0')
# markers
def marks():
 out=[]
 for k in MARK_IDS:
  v=get(k);out+=[f-1 for f in (v&0x7fff,(v>>15)&0x7fff) if f]
 return sorted(out)
def at(t):u.mem_write(CUR,struct.pack('<q',t))
check(marks()==[] and all(i in [x for x,_ in kind] for i in MARK_IDS) if (kind:=[struct.unpack('<H2xi',u.mem_read(u32(u,SET+4)+8*i,8)) for i in range(struct.unpack('<H',u.mem_read(SET+10,2))[0])]) else False,'marker settings in the transport set, none set')
at(16*BAR+2*BEAT+400);u.mem_write(APP+0x73a1,b'\0');button(0x17b)
check(marks()==[16*4+2] and u.mem_read(APP+0x73a1,1)==b'\1','MARK sets a marker on the nearest beat (17:3), project changed')
at(16*BAR+3*BEAT-300);button(0x17b);check(marks()==[16*4+2,16*4+3],'MARK elsewhere adds one')
at(16*BAR+2*BEAT-100);button(0x17b);check(marks()==[16*4+3],'MARK on a marker removes it')
for b in (4,9,13,21,26,30,34,40):at(b*BEAT);button(0x17b)
check(len(marks())==8 and 40 not in marks(),'at most 8 markers: '+str(marks()))
at(13*BEAT+10);button(0x17b);at(40*BEAT);button(0x17b);check(len(marks())==8 and 40 in marks() and 13 not in marks(),'with 8, removing one makes room')
# jumps (stopped: the cursor)
sent.clear();at(23*BEAT);button(0x17c);check(struct.unpack('<q',u.mem_read(CUR,8))[0]==26*BEAT and (0x182,26*BEAT) in sent,'> jumps to the next marker, sent to the M7 as a cursor move')
button(0x17a);check(struct.unpack('<q',u.mem_read(CUR,8))[0]==21*BEAT,'< just on a marker goes to the one before')
at(21*BEAT+300);button(0x17a);check(struct.unpack('<q',u.mem_read(CUR,8))[0]==9*BEAT,'< within half a beat after a marker skips it')
at(3*BEAT);button(0x17a);check(struct.unpack('<q',u.mem_read(CUR,8))[0]==0,'< before every marker goes to the start')
at(16*BAR+3*BEAT+1);button(0x17c);check(struct.unpack('<q',u.mem_read(CUR,8))[0]==16*BAR+3*BEAT+1,'> after the last marker does nothing')
# playing: the engine position
ENG=0x24070000;w32(u,0x3000a894,ENG);u.mem_write(APP+0x7408,b'\1');u.mem_write(ENG+0x78b0,struct.pack('<q',27*BEAT+100))
at(0);button(0x17c);check(struct.unpack('<q',u.mem_read(CUR,8))[0]==30*BEAT,'playing: > jumps from the play position')
u.mem_write(APP+0x7408,b'\0')
# IN / OUT knobs stop at bars and markers
def knob(k,delta):
 u.mem_write(EV,struct.pack('<H10xIh14x',50,k,delta));call(u,L['edit_page_notify'],V,EV)
def pin():return struct.unpack('<q',u.mem_read(IN,8))[0]
def pout():return struct.unpack('<q',u.mem_read(OUT,8))[0]
DELTAS=(400,400,400,400,100,100,-400,-400,-400)
def knob_run(q,fn,k,start,addr):
 q.mem_write(addr,struct.pack('<q',start));out=[];model=V+(88 if k==2 else 120)
 for d in DELTAS:
  q.mem_write(EV,struct.pack('<H10xIh14x',50,k,d));call(q,fn,V,EV);out.append((struct.unpack('<q',q.mem_read(addr,8))[0],struct.unpack('<i',q.mem_read(model+12,4))[0]))
 return out
def stops(start,n,dir,marks_):
 p=start
 for _ in range(abs(n)):
  bar=(p//BAR+1)*BAR if dir>0 else (max(p-1,0)//BAR)*BAR
  ms=[m*BEAT for m in marks_ if (m*BEAT>p if dir>0 else m*BEAT<p)]
  if ms:bar=min(bar,min(ms)) if dir>0 else max(bar,max(ms))
  p=max(bar,0)
 return p
ref=knob_run(s,0x8130ed9,2,4*BAR,IN)  # stock: IN = the model's bar count
m=marks()
got=[p for p,_ in knob_run(u,L['edit_page_notify'],2,4*BAR,IN)]
steps=[b-a for a,b in zip([0]+[v for _,v in ref],[v for _,v in ref])]
exp=[];p=4*BAR
for n in steps:p=stops(p,n,1 if n>0 else -1,m);exp.append(p)
check(got==exp and any(x%BAR for x in got),'IN knob: as many steps as stock, each to the next bar or marker: '+str([(x//BAR+1,x%BAR//BEAT+1) for x in got]))
for i,k in enumerate(MARK_IDS):call(u,0x8120264,SET,k,0)
# no markers: stock sets the knob's bar count (the model starts at bar 1 when the page opens);
# the page steps from the stored point, the same steps
fresh=view(patched,L['edit_page_build']);s2=view(stock,0x8130bbc)
r_in=knob_run(s2,0x8130ed9,2,0,IN);g_in=knob_run(fresh,L['edit_page_notify'],2,0,IN)
r_out=knob_run(s2,0x8130ed9,3,0,OUT);g_out=knob_run(fresh,L['edit_page_notify'],3,0,OUT)
check(g_in==r_in and g_out==r_out,'no markers, from bar 1: IN and OUT knobs exactly as stock: '+str([p//BAR for p,_ in r_in]))
u.mem_write(IN,struct.pack('<q',3*BAR));u.mem_write(EV,struct.pack('<H10xIh14x',50,0,800));call(u,L['edit_page_notify'],V,EV)
check(struct.unpack('<q',u.mem_read(IN,8))[0]==3*BAR,'Play From knob leaves IN alone (stock path)')
# draw
call(u,0x8120264,SET,MARK_IDS[0],(9+1)|((21+1)<<15))
FB=0xc0180000;CTX=0x24012000;SURF=CTX+0x100
def fill(q):
 col=q.reg_read(UC_ARM_REG_R1);r=q.reg_read(UC_ARM_REG_R2)
 w,h,x,y=struct.unpack('<HHHH',q.mem_read(r+4,8));row=struct.pack('<I',col|0xff000000)*w
 for yy in range(240-y-h,240-y):
  if 0<=yy<240:q.mem_write(FB+(yy*320+x)*4,row[:max(0,min(w,320-x))*4])
stub(u,0x8101408,fill)
u.mem_write(CTX,b'\1\1\0\0'+struct.pack('<I',SURF));u.mem_write(SURF,struct.pack('<IHHBBH',FB,320,240,1,1,4))
u.mem_write(FB,bytes(320*240*4));call(u,0x813a1f8,V,CTX)
Image.frombytes('RGBA',(320,240),bytes(u.mem_read(FB,320*240*4)),'raw','BGRA').convert('RGB').resize((960,720),Image.Resampling.NEAREST).save(ROOT/'tests/edit-page-preview.png')
print(H.checks,'EDIT page checks passed; the 6 px titles are not drawn by this harness; hardware look and feel untested.')

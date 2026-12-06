"""Transport loop: the LOOP button on EDIT (LOOP.md, src/loop_edit_m4.c).
The stock EDIT view is built, laid out, refreshed and drawn by firmware code;
substituted: arena allocation, clip-name lookup (no SD), the hardware fill
(DMA2D) and the transport set's type method. Writes tests/loop-edit-preview.png.
"""
from firmware_harness import *
import firmware_harness as H
from PIL import Image
L=M['symbols']['loop4']
LINE=0x38800ee0;APP=0x300173d0;SET=APP+0xe48;V=0xc0300000;EV=0x24011000
COL=[0x3188,0x338c,0x3590]
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
def view(image,build):
 u=machine(image);heap=[0xc0010000]
 u.mem_write(0x30000000,bytes(image[0x814d230-0x8040000:0x814d230-0x8040000+0x1000])) # M4 .data: palette, font
 def alloc(u):
  a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
 stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
 stub(u,0x8121f4c,lambda u:u.reg_write(UC_ARM_REG_R0,0))
 u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000)
 w32(u,SET,0x080dfe20);w32(u,0x080dfe20,0x80dfe01);stub(u,0x80dfe00,lambda u:u.reg_write(UC_ARM_REG_R0,8))
 call(u,build,V);u.mem_write(V+4,struct.pack('<4i',0,20,290,220))
 u.mem_write(EV,struct.pack('<H30x',212));call(u,u32(u,u32(u,V)+52),V,EV)
 return u
def rect(u,a):return struct.unpack('<4i',u.mem_read(a+4,16))
def txt(u,a):return bytes(u.mem_read(a+0x31,32)).split(b'\0')[0].decode()
check([bl_target(stock,a) for a in (0x8134a98,0x8130f20)]==[0x8130bbc,0x8130e24] and [bl_target(patched,a) for a in (0x8134a98,0x8130f20)]==[L['loop_edit_build'],L['loop_edit_layout']],'EDIT view build and layout calls go through the loop button')
check(struct.unpack('<II',stock[0x814b9fc-0x8040000:0x814ba04-0x8040000])==(0x813041d,0x8130ed9) and struct.unpack('<II',patched[0x814b9fc-0x8040000:0x814ba04-0x8040000])==(L['loop_edit_event']|1,L['loop_edit_notify']|1),'EDIT view vtable: button and refresh methods go through the loop button')
s=view(stock,0x8130bbc);u=view(patched,L['loop_edit_build'])
b=u32(u,LINE+12)
kids=[];c=u32(u,V+28)
while c:kids.append(c);c=u32(u,c+36)
check(b and b in kids and txt(u,b+0x34)=='LOOP' and u32(u,b+0x14)==0x178,'LOOP button: allocated once, a child of the EDIT view, event 0x178')
check(all(rect(u,V+o+k)==rect(s,V+o+k) for o in COL for k in (0x8c,0x34,0xc4)) and rect(u,V+COL[0]+0x164)==rect(s,V+COL[0]+0x164),'stock columns keep their widths, titles, values and the PLAY FROM Enable')
check(all(txt(u,V+o+0x164+0x34)==txt(s,V+o+0x164+0x34)=='Enable' for o in COL),'Enable buttons keep their stock text')
ein,eout=[rect(s,V+o+0x164) for o in COL[1:]]
nin,nout,lp=rect(u,V+COL[1]+0x164),rect(u,V+COL[2]+0x164),rect(u,b)
check(nin[0]==ein[0] and nin[2]==ein[2] and nout[0]==eout[0] and nout[2]==eout[2] and nin[1]+nin[3]==ein[1]+ein[3] and lp[1]==ein[1] and lp[1]+lp[3]+1==nin[1] and lp[0]==ein[0] and lp[0]+lp[2]==eout[0]+eout[2],
 'PUNCH IN/OUT Enable keep the upper half, LOOP spans both columns below with a 1 px gap: '+str((nin,nout,lp)))
def get():return call(u,0x8120234,SET,0x17d)
def button(id):u.mem_write(EV,struct.pack('<H10xIi',2,id,0)+bytes(16));return call(u,L['loop_edit_event'],V,EV)
check(get()==0 and u.mem_read(b+0x96,1)==b'\0','Loop Off by default, LOOP not lit')
u.mem_write(APP+0x73a1,b'\0');button(0x178)
check(get()==1 and u.mem_read(b+0x96,1)==b'\1' and u.mem_read(APP+0x73a1,1)==b'\1','LOOP tap: Loop On, lit, project marked changed')
def tapped():
 f=bytes(u.mem_read(V+0x4534,3));u.mem_write(V+0x4534,bytes(3));return f
button(0x171);check(tapped()==b'\0\1\0','PUNCH IN value tap is the stock one')
punch=[];stub(u,0x8125440,lambda q:punch.append(1))
button(0x174);check(punch==[1] and get()==1,'PUNCH IN Enable is the stock toggle and leaves Loop alone')
call(u,0x8120264,SET,0x17d,0);u.mem_write(EV,struct.pack('<H30x',107));call(u,L['loop_edit_notify'],V,EV)
check(u.mem_read(b+0x96,1)==b'\0','a refresh (project load) shows the project Loop state')
call(u,0x8120264,SET,0x17d,1);call(u,L['loop_edit_notify'],V,EV)
FB=0xc0180000;CTX=0x24012000;SURF=CTX+0x100
def fill(q):
 col=q.reg_read(UC_ARM_REG_R1);r=q.reg_read(UC_ARM_REG_R2)
 w,h,x,y=struct.unpack('<HHHH',q.mem_read(r+4,8));row=struct.pack('<I',col|0xff000000)*w
 for yy in range(240-y-h,240-y):
  if 0<=yy<240:q.mem_write(FB+(yy*320+x)*4,row[:max(0,min(w,320-x))*4])
stub(u,0x8101408,fill)
u.mem_write(CTX,b'\1\1\0\0'+struct.pack('<I',SURF));u.mem_write(SURF,struct.pack('<IHHBBH',FB,320,240,1,1,4))
u.mem_write(FB,bytes(320*240*4));call(u,0x813a1f8,V,CTX)
Image.frombytes('RGBA',(320,240),bytes(u.mem_read(FB,320*240*4)),'raw','BGRA').convert('RGB').resize((960,720),Image.Resampling.NEAREST).save(ROOT/'tests/loop-edit-preview.png')
print(H.checks,'EDIT LOOP button checks passed; the 6 px titles are not drawn by this harness; hardware look and feel untested.')

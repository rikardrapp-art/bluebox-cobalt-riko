"""Transport loop L2: the LOOP column on EDIT (LOOP.md, src/loop_edit_m4.c).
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
u=machine();heap=[0xc0010000]
u.mem_write(0x30000000,bytes(patched[0x814d230-0x8040000:0x814d230-0x8040000+0x1000])) # M4 .data: palette, font
def alloc(u):
 a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
stub(u,0x8103128,alloc);call(u,0x8134cb8,0);call(u,0x8120abc)
stub(u,0x8121f4c,lambda u:u.reg_write(UC_ARM_REG_R0,0))
u.mem_write(0x24010000,b'\x08');call(u,0x81202b8,SET,0x24010000)
w32(u,SET,0x080dfe20);w32(u,0x080dfe20,0x80dfe01);stub(u,0x80dfe00,lambda u:u.reg_write(UC_ARM_REG_R0,8))
def get(id):return call(u,0x8120234,SET,id)
def txt(a):return bytes(u.mem_read(a+0x31,32)).split(b'\0')[0].decode()
def title(o):return txt(o+0x34)
def value(o):return txt(o+0xc4+0x34)
def state(o):return u.mem_read(o+0x164+0x96,1)[0]
def ev(type,a=0,b=0):u.mem_write(EV,struct.pack('<H10xIi',type,a,b)+bytes(16))
def button(id):ev(2,id);return call(u,L['loop_edit_event'],V,EV)
def knob(k,d):  # the event carries an int16 delta: long turns are many events
 while d:
  step=max(-20000,min(20000,d));d-=step;ev(50,k,step);call(u,L['loop_edit_notify'],V,EV)
def bl_target(image,a):
 h1,h2=struct.unpack('<HH',image[a-0x8040000:a-0x8040000+4])
 s=(h1>>10)&1;j1=(h2>>13)&1;j2=(h2>>11)&1
 off=(s<<24)|((1-(j1^s))<<23)|((1-(j2^s))<<22)|((h1&0x3ff)<<12)|((h2&0x7ff)<<1)
 return a+4+(off-(1<<25) if s else off)
check([bl_target(stock,a) for a in (0x8134a98,0x8130f20)]==[0x8130bbc,0x8130e24] and [bl_target(patched,a) for a in (0x8134a98,0x8130f20)]==[L['loop_edit_build'],L['loop_edit_layout']],'EDIT view build and layout calls go through the loop column')
check(u32(u,0x814b9fc)==L['loop_edit_event']|1 and u32(u,0x814ba00)==L['loop_edit_notify']|1,'EDIT view vtable: button and knob/refresh methods go through the loop column')
check(struct.unpack('<I',stock[0x814b9fc-0x8040000:0x814ba04-0x8040000][:4])[0]==0x813041d,'stock EDIT button method is 0x0813041c')
call(u,L['loop_edit_build'],V)
g=u32(u,LINE+20)
kids=[];c=u32(u,V+28)
while c:kids.append(c);c=u32(u,c+36)
check(g and g in kids and all(V+o in kids for o in COL),'the fourth column group is allocated once and is a child of the EDIT view')
check(title(g)=='LOOP' and u32(u,g+0xd8)==0x177 and u32(u,g+0x178)==0x178,'LOOP column: title, value tap event 0x177, On event 0x178')
check([title(V+o) for o in COL]==['PLAY FROM','PUNCH IN','PUNCH OUT'],'stock titles kept')
check(all(txt(V+o+0x164+0x34)=='On' for o in COL) and txt(g+0x164+0x34)=='On','all four buttons read On')
u.mem_write(V+4,struct.pack('<4i',0,20,290,220));ev(212);call(u,L['loop_edit_notify'],V,EV)
rects=[struct.unpack('<4i',u.mem_read(a+0x8c+4,16)) for a in [V+o for o in COL]+[g]]
check(rects==[(0,143,72,20),(73,143,72,20),(146,143,72,20),(219,143,71,20)],'layout: four columns 73 px apart in 290 px '+str(rects))
check([value(V+o) for o in COL]==['1:1']*3 and value(g)=='1-5','refresh: stock values, LOOP shows the default bars 1-5')
# Normal mode: knobs and taps are the stock ones.
punch=[];stub(u,0x8125440,lambda u:punch.append(1))
def tapped():
 f=bytes(u.mem_read(V+0x4534,3));u.mem_write(V+0x4534,bytes(3));return f  # stock: value tap pending (PLAY FROM, PUNCH IN, PUNCH OUT)
button(0x171);check(tapped()==b'\0\1\0','PUNCH IN value tap is the stock one outside LOOP mode')
# LOOP mode.
button(0x177)
check(u32(u,LINE+24)==1 and [title(V+o) for o in COL]==['PLAY FROM','LOOP FROM','LOOP TO'] and [value(V+o) for o in COL]==['1:1','1:1','5:1'] and u.mem_read(g+0xc4+0x96,1)[0]==1,'LOOP tap: PUNCH IN/OUT become LOOP FROM 1:1 / LOOP TO 5:1, LOOP value lit')
knob(2,399);check(get(0x17e)==1,'less than one stock knob step (400) does not move the loop')
knob(2,801);check(get(0x17e)==4 and value(V+COL[1])=='4:1','knob 2: three steps move LOOP FROM to bar 4')
knob(3,4000);check(get(0x17f)==15 and value(V+COL[2])=='15:1' and value(g)=='4-15','knob 3: ten steps move LOOP TO to bar 15')
knob(3,-400*20);check(get(0x17f)==5,'LOOP TO stops one bar after LOOP FROM')
knob(2,400*3);check((get(0x17e),get(0x17f))==(7,8),'LOOP FROM past LOOP TO pushes LOOP TO along')
knob(2,-400*50);check(get(0x17e)==1,'LOOP FROM stops at bar 1')
knob(3,400*1200);check(get(0x17f)==999,'LOOP TO stops at bar 999')
knob(3,-400*991);knob(2,400*3)
check(punch==[] and u.mem_read(APP+0x73a1,1)==b'\1','LOOP mode knobs leave punch alone and mark the project changed')
button(0x171);button(0x172);check(tapped()==bytes(3),'LOOP mode: taps on LOOP FROM/TO values open no punch editor')
check(get(0x17d)==0,'loop is off by default');button(0x178)
check(get(0x17d)==1 and state(g)==1 and state(V+COL[1])==1 and state(V+COL[2])==1,'On: loop on, shown on LOOP and on LOOP FROM/TO')
button(0x174);check(get(0x17d)==0,'LOOP FROM On button toggles the loop in LOOP mode')
button(0x175);check(get(0x17d)==1,'LOOP TO On button toggles the loop in LOOP mode')
FB=0xc0180000;CTX=0x24012000;SURF=CTX+0x100
def fill(u):
 col=u.reg_read(UC_ARM_REG_R1);r=u.reg_read(UC_ARM_REG_R2)
 w,h,x,y=struct.unpack('<HHHH',u.mem_read(r+4,8));row=struct.pack('<I',col|0xff000000)*w
 for yy in range(240-y-h,240-y):
  if 0<=yy<240:u.mem_write(FB+(yy*320+x)*4,row[:max(0,min(w,320-x))*4])
stub(u,0x8101408,fill)
u.mem_write(CTX,b'\1\1\0\0'+struct.pack('<I',SURF));u.mem_write(SURF,struct.pack('<IHHBBH',FB,320,240,1,1,4))
u.mem_write(FB,bytes(320*240*4));call(u,0x813a1f8,V,CTX)
Image.frombytes('RGBA',(320,240),bytes(u.mem_read(FB,320*240*4)),'raw','BGRA').convert('RGB').resize((960,720),Image.Resampling.NEAREST).save(ROOT/'tests/loop-edit-preview.png')
# Back to PUNCH: stock values and titles return; knobs are stock again.
f,t=get(0x17e),get(0x17f);button(0x177)
check(u32(u,LINE+24)==0 and [title(V+o) for o in COL]==['PLAY FROM','PUNCH IN','PUNCH OUT'] and [value(V+o) for o in COL]==['1:1']*3 and value(g)=='%d-%d'%(f,t),'LOOP tap again: PUNCH IN/OUT and their values back, LOOP keeps showing the range')
seen=[];h=u.hook_add(UC_HOOK_CODE,lambda q,a,n,d:seen.append(1),begin=0x8130ed8,end=0x8130ed8)
knob(2,400);u.hook_del(h);check(seen==[1] and (get(0x17e),get(0x17f))==(f,t),'outside LOOP mode knob 2 goes to the stock handler')
button(0x172);check(tapped()==b'\0\0\1','outside LOOP mode the PUNCH OUT tap is stock again')
print(H.checks,'EDIT loop column checks passed; the 6 px titles are not drawn by this harness; hardware look and feel untested.')

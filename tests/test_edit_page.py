"""EDIT pages 1 and 2 (EDIT_PAGE.md, MARKERS.md): IN / OUT, SEL, PUNCH, LOOP,
the markers, the knobs (zoom, cursor, IN, OUT) and SNAP. The stock EDIT view is built, laid out, refreshed and drawn by
firmware code, and the stock transport writer 0x08125440 runs; substituted:
arena allocation, clip-name lookup (no SD), the M7 mailbox, UI notifications,
the hardware fill (DMA2D) and the transport set's type method. Writes
tests/edit-page-preview.png and tests/edit-page2-preview.png.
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
SELB=base+5*160;ST=base+11*160                            # SEL; struct edit_state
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
check(rect(u,B[2])[0]==vals[0][0] and rect(u,B[3])[0]==vals[1][0] and rect(u,B[4])[0]+rect(u,B[4])[2]==vals[2][0]+vals[2][2] and rect(u,B[1])[0]==vals[1][0] and rect(u,B[0])[0]+rect(u,B[0])[2]==vals[2][0]+vals[2][2] and rect(u,B[1])[1]==rect(u,B[0])[1]==pe[1] and pe[0]==vals[0][0],'PLAY FROM value / Enable; IN, OUT values over PUNCH, LOOP; < MARK > along the bottom')
sr=rect(u,SELB)
check(txt(u,SELB+0x34)=='SEL' and u32(u,SELB+0x14)==0x17d and SELB in kids and sr[0]==vals[1][0]+vals[1][2]+1 and sr[0]+sr[2]==vals[2][0]-1 and 38<=sr[2]<=40 and sr[1]==vals[1][1] and sr[1]+sr[3]==t0[1]+t0[3],'SEL (event 0x17d) stands between the IN and OUT values, about 40 px wide (9 mm) with 1 px gaps, over the value row and the titles (%d px, %.0f mm high)'%(sr[3],sr[3]*.22))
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
check(marks()==[17*4] and u.mem_read(APP+0x73a1,1)==b'\1','MARK sets a marker on the nearest bar (17:3 -> 18:1), project changed')
at(16*BAR+BEAT);button(0x17b);check(marks()==[16*4,17*4],'MARK elsewhere adds one (17:2 -> 17:1)')
at(17*BAR-300);button(0x17b);check(marks()==[16*4],'MARK on a marker (nearest bar) removes it')
for b in (1,2,3,5,6,7,8,9):at(b*BAR);button(0x17b)
check(len(marks())==8 and 36 not in marks(),'at most 8 markers: '+str(marks()))
at(3*BAR+10);button(0x17b);at(9*BAR);button(0x17b);check(len(marks())==8 and 36 in marks() and 12 not in marks(),'with 8, removing one makes room')
M_=lambda: struct.unpack('<q',u.mem_read(CUR,8))[0]
# stopped: the cursor moves at once (markers at bars 2,3,6,7,8,9,10,17)
sent.clear();at(3*BAR+5);button(0x17c);check(M_()==5*BAR and (0x182,5*BAR) in sent,'stopped: > moves the cursor to the next marker now, sent to the M7')
button(0x17a);check(M_()==2*BAR,'stopped: < goes to the marker before')
at(BAR//2);button(0x17a);check(M_()==0,'< before every marker goes to the start')
at(16*BAR+1);button(0x17c);check(M_()==16*BAR+1,'> after the last marker does nothing')
# playing: a request for the M7, done at the next bar line
ENG=0x24070000;w32(u,0x3000a894,ENG);u.mem_write(APP+0x7408,b'\1')
def req():return struct.unpack('<II',u.mem_read(LINE+16,8))
u.mem_write(ENG+0x78b0,struct.pack('<q',3*BAR+2*BEAT));at(0);sent.clear();button(0x17c)
check(req()==(5+1,3) and M_()==0 and not sent,'playing in bar 4: > asks the M7 for bar 6 when bar 4 ends; no cursor move now')
button(0x17a);check(req()==(2+1,3),'playing in bar 4: < asks for the marker before bar 4 (bar 3)')
u.mem_write(ENG+0x78b0,struct.pack('<q',1*BAR+BEAT));button(0x17a);check(req()==(0+1,1),'playing in bar 2, no marker before: < asks for the start')
u.mem_write(APP+0x7408,b'\0')
# knobs (both pages): 0 zoom, 1 cursor, 2 IN, 3 OUT, in SNAP steps from where the point is
NOW=0x3001eb3c;clock=[0]
def knob(k,delta,ms=300):
 clock[0]+=ms;w32(u,NOW,clock[0])
 u.mem_write(EV,struct.pack('<H10xIh14x',50,k,delta));call(u,L['edit_page_notify'],V,EV)
def model(k):return struct.unpack('<i',u.mem_read(V+(88 if k==2 else 120 if k==3 else 56)+12,4))[0]
def pin():return struct.unpack('<q',u.mem_read(IN,8))[0]
def pout():return struct.unpack('<q',u.mem_read(OUT,8))[0]
def steps_of(k,deltas,ms=300):
 out=[]
 for d in deltas:
  m=model(k);knob(k,d,ms);out.append(model(k)-m)
 return out
DELTAS=(400,400,400,400,100,100,-400,-400,-400)
# knob 3: the IN-OUT range slides by SNAP steps, keeping its length
u.mem_write(IN,struct.pack('<qq',4*BAR+BEAT,6*BAR));moves=[]
for d in DELTAS:
 a=pin();m=model(3);knob(3,d);moves.append((model(3)-m,pin()-a,pout()-pin()))
check(moves[1][:2]==(2,2*BAR-BEAT) and all(mv==n*BAR for n,mv,_ in moves[2:]) and all(l==2*BAR-BEAT for _,_,l in moves) and pin()%BAR==0,'knob 3, slow turn, SNAP Bar: IN-OUT slides, IN to the bar line then a bar per step, the length kept: '+str(moves))
# fast turns: the move is in pixels on the screen, so the same turn moves
# 4x the time when the view shows 4x as much; on the SNAP grid
TLG=V+0x98;tw=rect(u,TLG)[2]-15
def fast_run(span_bars,clicks=6):
 u.mem_write(TLG+0x30c0,struct.pack('<qq',0,span_bars*BAR))
 u.mem_write(IN,struct.pack('<qq',100*BAR,104*BAR));knob(3,400,ms=1000)   # slow first click
 a=pin()
 for _ in range(clicks):knob(3,400,ms=1)
 return pin()-a
wide=fast_run(64);narrow=fast_run(16)
px=lambda ticks,span:ticks*tw/(span*BAR)
check(wide>0 and narrow>0 and wide%BAR==0 and narrow%BAR==0 and abs(px(wide,64)-px(narrow,16))<=.1*px(wide,64) and wide>=3*narrow,'fast turn: about the same distance on screen (within 10%%: each click lands on the grid) at 64 and 16 bars wide (%.0f px / %.0f px), so %d vs %d bars; on the grid'%(px(wide,64),px(narrow,16),wide//BAR,narrow//BAR))
u.mem_write(TLG+0x30c0,struct.pack('<qq',0,4*BAR));call(u,0x8120264,SET,0x180,3)
u.mem_write(IN,struct.pack('<qq',100*BAR,104*BAR));knob(3,400,ms=1000);a=pin()
for _ in range(4):knob(3,400,ms=1)
mv=pin()-a
check(mv%240==0 and mv>0,'zoomed in to 4 bars, SNAP 1/16: a fast turn still lands on sixteenths (%d of them)'%(mv//240))
call(u,0x8120264,SET,0x180,0);u.mem_write(TLG+0x30c0,struct.pack('<qq',0,64*BAR))
u.mem_write(IN,struct.pack('<qq',4*BAR,8*BAR))
knob(3,400,ms=1000);a=pin();m=model(3);knob(3,400,ms=1000)
check(pin()-a==(model(3)-m)*BAR,'after a pause, one bar per step again')
# knob 2: the track (stock selection), one per step
TSEL=APP+0x7398;u.mem_write(TSEL,struct.pack('<H',0));tr=[]
for d in (400,400,400,-400)+(-400,)*6:m=model(2);knob(2,d);tr.append((model(2)-m,struct.unpack('<H',u.mem_read(TSEL,2))[0]))
check(any(n for n,_ in tr) and all(0<=t<12 for _,t in tr) and tr[-1][1]==0 and max(t for _,t in tr)==sum(n for n,_ in tr[:3]),'knob 2 selects the track, one per step, 1..12: '+str(tr))
at(5*BAR);u.mem_write(APP+0x73e8,struct.pack('<q',9*BAR));m=model(1);knob(1,400)
check(M_()==5*BAR+(model(1)-m)*BAR and struct.unpack('<q',u.mem_read(APP+0x73e8,8))[0]==9*BAR,'knob 1 moves the cursor by SNAP steps, PLAY FROM untouched')
refresh=[];stub(u,0x81305cc,lambda q:refresh.append(1))
def zoom():return u32(u,ST+68)
z=[]
for d in (400,)*12+(-400,)*2:knob(0,d);z.append(zoom())
check(z[0]>=1 and max(z)==5 and z[-1]<5 and refresh,'knob 0 zooms: levels 1..5 (64..4 bars), back out; the page is built again: '+str(z))
rng=[];stub(u,0x812fcf4,lambda q:rng.append(struct.unpack('<qq',q.mem_read(q.reg_read(UC_ARM_REG_R1),8)+q.mem_read(q.reg_read(UC_ARM_REG_R2),8))))
u.mem_write(0x24015000,struct.pack('<qq',0,30*BAR))
w32(u,ST+68,0);call(u,L['edit_timeline_range'],TL0:=V+0x98,0x24015000,0x24015008)
w32(u,ST+68,4);at(21*BAR+BEAT);call(u,L['edit_timeline_range'],TL0,0x24015000,0x24015008)
w32(u,ST+68,5);at(BAR);call(u,L['edit_timeline_range'],TL0,0x24015000,0x24015008)
check(rng==[(0,30*BAR),(19*BAR,8*BAR),(0,4*BAR)],'timeline range: zoom 0 as stock (the whole song); 8 bars from 2 bars before the cursor (from a bar line); never before the start: '+str([(a//BAR,b//BAR) for a,b in rng]))
w32(u,ST+68,0)
# timeline: touch on a row selects the track; the stock touch still moves the cursor
TL=V+0x98
check(struct.unpack('<II',patched[0x814b950-0x8040000:0x814b954-0x8040000]+patched[0x814b960-0x8040000:0x814b964-0x8040000])==(L['edit_timeline_draw']|1,L['edit_timeline_touch']|1) and struct.unpack('<I',stock[0x814b950-0x8040000:0x814b954-0x8040000])[0]==0x812f721,'timeline draw and touch go through the overlay')
u.mem_write(TL+0x30d8,struct.pack('<i',12))   # the stock refresh sets the track count (no tracks here)
tr=rect(u,TL);rows,rowh=struct.unpack('<ii',u.mem_read(TL+0x30d8,8));top=tr[1]+tr[3]-1
SEL=APP+0x7398;u.mem_write(SEL,struct.pack('<H',0))
check(rowh==4 and rows*(rowh+2)<=tr[3],'stock rows: %d px each, %d px apart (too thin to aim at; selection follows the stock selected track)'%(rowh,rowh+2))
posted=[];stub(u,0x813a414,lambda q:posted.append(struct.unpack('<H10xi',q.mem_read(q.reg_read(UC_ARM_REG_R1),16))))
PT=0x24014000
def touch(x,y):u.mem_write(PT,struct.pack('<ii',x,y));call(u,L['edit_timeline_touch'],TL,PT)
row=min(2,rows-1);y=top-(row+1)*(rowh+2)+rowh//2
u.mem_write(TL+0x30d0,b'\0\0');touch(tr[0]+60,y)
check(struct.unpack('<H',u.mem_read(SEL,2))[0]==row and u.mem_read(TL+0x30d0,2)==b'\1\1' and posted and posted[-1][0]==0x176,'touch on row %d: stock selected track %d (0x08121c90), timeline redrawn, stock cursor event 0x176 still sent'%(row,row+1))
touch(tr[0]+60,top);check(struct.unpack('<H',u.mem_read(SEL,2))[0]==row,'touch above the rows keeps the selection')
u.mem_write(TL+0x30d0,b'\0\0');u.mem_write(EV,struct.pack('<H30x',0x63));call(u,L['edit_page_notify'],V,EV)
check(u.mem_read(TL+0x30d0,2)==b'\1\1','a track selected elsewhere (notification 0x63) redraws the timeline')
# page 2 (A on EDIT): SNAP, IN / OUT on the snap grid; LOOP / PUNCH stay on bars
check(u32(u,LINE+24)==L['edit_page_flip']|1 and base+6*160 not in children(u,V),'A hook left for pc_m4 (LOOP_LINE spare[0]); SNAP hidden on page 1')
SN=base+6*160;play_val=rect(u,V+COL[0]+0xc4)
def page():return u32(u,ST)
E=[base+i*160 for i in range(7,11)]   # COPY CUT PASTE UNDO
call(u,L['edit_page_flip'])
kp=children(u,V);kc=children(u,V+COL[0])
check(all(e in kp for e in E) and [txt(u,e+0x34) for e in E]==['COPY','CUT','PASTE','UNDO'] and [u32(u,e+0x14) for e in E]==[0x17f,0x180,0x181,0x182],'page 2: COPY CUT PASTE UNDO (events 0x17f..0x182)')
re=[rect(u,e) for e in E];pv=rect(u,V+COL[1]+0xc4);ov=rect(u,V+COL[2]+0xc4)
check(re[3][0]==play_val[0] and re[3][2]==play_val[2] and re[0][0]==pv[0] and re[2][0]+re[2][2]==ov[0]+ov[2] and re[0][1]==re[1][1]==re[2][1]==re[3][1] and min(r[2] for r in re[:3])>=60 and all(r[3]>=40 for r in re),'UNDO under SNAP; COPY CUT PASTE across IN and OUT, each at least 60 px (13 mm) wide: '+str(re))
check(page()==2 and SN in kp and B[0] not in kp and B[1] not in kp and V+COL[0]+0xc4 not in kc and V+COL[0]+0x164 not in kc and lab(u,COL[0])==b'SNAP' and rect(u,SN)==play_val and all(b in kp for b in B[2:]+[SELB]),'page 2: SNAP where PLAY FROM was; PLAY FROM, PUNCH and LOOP hidden; IN, OUT, SEL and < MARK > stay')
names=[]
for i in range(5):names.append(txt(u,SN+0x34));button(0x17e)
check(names==['BAR','1/4','1/8','1/16','OFF'] and get(0x180)==0,'SNAP steps Bar, 1/4, 1/8, 1/16, Off (project setting 0x180): '+str(names))
def turn(k,d):knob(k,d)
call(u,0x8120264,SET,0x180,3);u.mem_write(IN,struct.pack('<q',3*BAR))
for d in DELTAS[:6]:turn(3,d)
v=struct.unpack('<q',u.mem_read(IN,8))[0]
check(v!=3*BAR and (v-3*BAR)%240==0 and abs(v-3*BAR)<BAR,'SNAP 1/16: the range steps sixteenths (%d ticks moved)'%(v-3*BAR))
call(u,0x8120264,SET,0x180,4);u.mem_write(IN,struct.pack('<q',3*BAR+7));turn(3,800)
v=struct.unpack('<q',u.mem_read(IN,8))[0]
check(v>3*BAR+7 and (v-3*BAR-7)%15==0,'SNAP Off: fine steps of 1/64 note, off the grid')
call(u,0x8120264,SET,0x180,2)
call(u,0x8120264,SET,0x17d,1);u.mem_write(IN,struct.pack('<qq',3*BAR+BEAT,5*BAR+3*BEAT))
ui=[];stub(u,0x8123818,lambda q:None);stub(u,0x813c384,lambda q:ui.append(struct.unpack('<H',q.mem_read(q.reg_read(UC_ARM_REG_R1),2))[0]))
u.mem_write(APP+0x739a,bytes([8]));call(u,M['symbols']['pcm4']['pc_button_a'],APP,0)
check(page()==2,'A on another page (MAIN) leaves EDIT alone')
u.mem_write(APP+0x739a,bytes([29]));call(u,M['symbols']['pcm4']['pc_button_a'],APP,0)
check(page()==1 and ui[-1]==0xce,'A on EDIT (page 29): pc_button_a flips the page and shows the view again (UI event 0xce)')
kp=children(u,V)
check(not any(e in kp for e in E),'page 1: no edit buttons')
check(page()==1 and SN not in kp and B[0] in kp and B[1] in kp and V+COL[0]+0xc4 in children(u,V+COL[0]) and lab(u,COL[0])==lab(s,COL[0]),'A again: page 1 as before')
check(struct.unpack('<qq',u.mem_read(IN,16))==(3*BAR+BEAT,5*BAR+3*BEAT),'back on page 1 with LOOP on: IN / OUT stay exact (no rounding to bars)')
call(u,0x8120264,SET,0x17d,0);u.mem_write(IN,struct.pack('<qq',3*BAR+BEAT,3*BAR+2*BEAT));u.mem_write(APP+0x7401,b'\0\0')
button(0x179);button(0x178)
check(u.mem_read(APP+0x7401,2)==b'\1\1' and get(0x17d)==1 and struct.unpack('<qq',u.mem_read(IN,16))==(3*BAR+BEAT,3*BAR+2*BEAT),'PUNCH and LOOP on: IN / OUT untouched')
button(0x179);button(0x178)
# taps on the values: the play position on the SNAP grid (stock opened a time entry box)
call(u,0x8120264,SET,0x180,1);at(6*BAR+BEAT+300);button(0x171)
at(9*BAR+2*BEAT+500);button(0x172);at(2*BAR+100);button(0x170)
check(struct.unpack('<qq',u.mem_read(IN,16))==(6*BAR+BEAT,9*BAR+3*BEAT) and struct.unpack('<q',u.mem_read(APP+0x73e8,8))[0]==2*BAR,'tap IN / OUT / PLAY FROM: set to the cursor on the 1/4 grid (7:2, 10:4, 3:1)')
u.mem_write(APP+0x7408,b'\1');u.mem_write(ENG+0x78b0,struct.pack('<q',12*BAR+10));button(0x171)
check(pin()==12*BAR,'playing: tap IN takes where it plays')
u.mem_write(APP+0x7408,b'\0');call(u,0x8120264,SET,0x180,0)
# SEL: the edges of the take heard at the cursor on the selected track
def asset(i,track,start,end,take,play=1):
 a=APP+0xef8+i*20;call(u,0x8120202,a,8)
 for k,v in ((0x164,track),(0x166,start),(0x167,end),(0x169,take),(0x16d,play),(0x16e,i)):call(u,0x812028e,a,k,v)
 nb=0x24016000+i*16;u.mem_write(nb,b'T%d.WAV\0'%i);w32(u,a+16,nb)   # its file name (a free take has none)
asset(0,0,4*BAR,9*BAR,1);asset(1,0,5*BAR+BEAT,7*BAR,2);asset(2,1,0,20*BAR,3);asset(3,0,6*BAR,8*BAR,4,play=0)
u.mem_write(SEL,struct.pack('<H',0));at(6*BAR+500);button(0x17d)
check(struct.unpack('<qq',u.mem_read(IN,16))==(5*BAR+BEAT,7*BAR),'SEL: IN / OUT on the newest take heard at the cursor (take 2, exact edges 6:2-8:1); a take with Play off is skipped')
at(8*BAR);button(0x17d);check(struct.unpack('<qq',u.mem_read(IN,16))==(4*BAR,9*BAR),'SEL after it: the take under it (5:1-10:1)')
at(12*BAR);button(0x17d);check(struct.unpack('<qq',u.mem_read(IN,16))==(4*BAR,9*BAR),'SEL in a gap on the selected track: nothing (track 2 is not selected)')
# draw
call(u,0x8120264,SET,MARK_IDS[0],(8+1)|((20+1)<<15));u.mem_write(IN,struct.pack('<qq',4*BAR,6*BAR));call(u,0x8120264,SET,0x17d,1)
u.mem_write(TL+0x30c0,struct.pack('<qq',0,16*BAR));u.mem_write(TL+0x30d0,b'\1\1')
for q in range(8):call(u,0x8120264,APP+0xc08+q*0x30,0x162,0)
u.mem_write(TL+0x30e0,bytes([0,1,0,0,0,0,0,0,0,0,0,0]))
FB=0xc0180000;CTX=0x24012000;SURF=CTX+0x100
def fill(q):
 col=q.reg_read(UC_ARM_REG_R1);r=q.reg_read(UC_ARM_REG_R2)
 w,h,x,y=struct.unpack('<HHHH',q.mem_read(r+4,8));row=struct.pack('<I',col|0xff000000)*w
 for yy in range(240-y-h,240-y):
  if 0<=yy<240:q.mem_write(FB+(yy*320+x)*4,row[:max(0,min(w,320-x))*4])
stub(u,0x8101408,fill)
u.mem_write(CTX,b'\1\1\0\0'+struct.pack('<I',SURF));u.mem_write(SURF,struct.pack('<IHHBBH',FB,320,240,1,1,4))
asset(4,2,10*BAR,14*BAR,5);call(u,0x812028e,APP+0xef8+4*20,0x87,0x40000000|BAR)   # a clip looping 1 bar, 4 laps, track 3
fills=[]
def fill2(q):
 fill(q);r=q.reg_read(UC_ARM_REG_R2);fills.append(struct.unpack('<HHHH',q.mem_read(r+4,8)))
stub(u,0x8101408,fill2)
u.mem_write(FB,bytes(320*240*4));call(u,0x813a1f8,V,CTX)
tr=struct.unpack('<4i',u.mem_read(TL+4,16));rh=u32(u,TL+0x30dc);x0=tr[0]+10;wd=tr[2]-15
xs=[x0+int(b*BAR*wd/(16*BAR)) for b in (11,12,13)]
ticks=sorted(x for w,h,x,y in fills if w==1 and h==rh)
check(all(x in ticks for x in xs) and len([x for x in ticks if x0+int(10*BAR*wd/(16*BAR))<x<x0+int(14*BAR*wd/(16*BAR))])==3,'a looping clip (bars 11-15, 1-bar laps) gets a line across its row at each lap: '+str((xs,ticks)))
Image.frombytes('RGBA',(320,240),bytes(u.mem_read(FB,320*240*4)),'raw','BGRA').convert('RGB').resize((960,720),Image.Resampling.NEAREST).save(ROOT/'tests/edit-page-preview.png')
call(u,0x8120264,SET,0x180,3);call(u,L['edit_page_flip']);u.mem_write(TL+0x30d0,b'\1\1')
u.mem_write(FB,bytes(320*240*4));call(u,0x813a1f8,V,CTX)
Image.frombytes('RGBA',(320,240),bytes(u.mem_read(FB,320*240*4)),'raw','BGRA').convert('RGB').resize((960,720),Image.Resampling.NEAREST).save(ROOT/'tests/edit-page2-preview.png')
print(H.checks,'EDIT page checks passed; the 6 px titles are not drawn by this harness; hardware look and feel untested.')

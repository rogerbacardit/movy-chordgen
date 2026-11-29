from PIL import Image, ImageDraw, ImageFont
import os
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","docs","img")+os.sep
A="/System/Library/Fonts/Supplemental/Arial.ttf"; AB="/System/Library/Fonts/Supplemental/Arial Bold.ttf"; M="/System/Library/Fonts/Menlo.ttc"
SS=2
def F(p,s): return ImageFont.truetype(p,int(s*SS))
BG=(24,26,31); FG=(235,237,242); DIM=(150,156,168); BODY=(30,30,33); GREY=(58,58,62); GTXT=(105,105,110)
ACC=(255,214,64)
class C:
    def __init__(s,w,h):
        s.im=Image.new("RGB",(w*SS,h*SS),BG); s.d=ImageDraw.Draw(s.im)
    def rr(s,b,r,**k): s.d.rounded_rectangle([v*SS for v in b],r*SS,**k)
    def el(s,b,**k): s.d.ellipse([v*SS for v in b],**k)
    def t(s,xy,txt,f,fill=FG,anchor="mm"): s.d.text((xy[0]*SS,xy[1]*SS),txt,font=f,fill=fill,anchor=anchor)
    def ln(s,pts,fill,w=2): s.d.line([v*SS for p in pts for v in p],fill=fill,width=int(w*SS))
    def save(s,p): 
        w,h=s.im.size; s.im.resize((w//SS,h//SS),Image.LANCZOS).save(p)
# photo geometry (Ableton product photo, 208..960 x 139..490), scale K, offset
K=2.25
def P(x,y,ox,oy): return ((x-208)*K+ox,(y-139)*K+oy)
EX=[376+64*i for i in range(8)]; RY=[242,290,338,388]
NN=["Maj","Min","Sus2","Sus4","7","Maj7","m7","mMaj7","Dim","m7b5","Aug","Dim7"]
IV=["0 4 7","0 3 7","0 2 7","0 5 7","0 4 7 10","0 4 7 11","0 3 7 10","0 3 7 11","0 3 6","0 3 6 10","0 4 8","0 3 6 9"]
CH=[(255,214,64),(70,215,230),(255,120,180)]
def note(r,c): return 36+(r-1)*4+(c%4)+16*(c//4)
def dim(c): return tuple(int(v*.8) for v in c)
KEYF=(172,176,186); BLK=(10,10,10); WTXT=(235,237,242); OFFP=(44,44,48)
QC={"Dim":dim((255,120,180)),"Min":dim((80,120,255)),"Maj":dim((255,214,64)),"Sus":dim((170,225,70)),"Aug":dim((255,150,40))}
EXTC=dim((70,215,230)); INVC=(205,185,45); TOG=(70,76,86)
PIANO={}
for (r,c),(nm,iv) in {(4,0):("Dim","0 3 6"),(4,1):("Min","0 3 7"),(4,2):("Maj","0 4 7"),(4,3):("Sus","0 5 7"),(3,4):("Aug","0 4 8")}.items():
    PIANO[(r,c)]=(QC[nm],nm,iv,BLK)
for (r,c),(nm,iv) in {(3,0):("6","+9"),(3,1):("m7","+10"),(3,2):("M7","+11"),(3,3):("9","+14"),(3,5):("add11","+17"),(3,6):("13","+21")}.items():
    PIANO[(r,c)]=(EXTC,nm,iv,BLK)
PIANO[(4,4)]=(INVC,"Inv-","inv -1",BLK); PIANO[(4,5)]=(INVC,"Inv+","inv +1",BLK)
PIANO[(4,6)]=(TOG,"Oct-","oct -1",WTXT); PIANO[(4,7)]=(TOG,"Oct+","oct +1",WTXT)
PIANO[(3,7)]=(TOG,"STRUM","on/off",WTXT)
for c,(nm,pn) in enumerate([("C","C3"),("D","D3"),("E","E3"),("F","F3"),("G","G3"),("A","A3"),("B","B3"),("C'","C4")]):
    PIANO[(1,c)]=(KEYF,nm,pn,BLK)
for c,(nm,pn) in {0:("C#","C#3"),1:("D#","D#3"),3:("F#","F#3"),4:("G#","G#3"),5:("A#","A#3")}.items():
    PIANO[(2,c)]=(KEYF,nm,pn,BLK)
for c in (2,6,7): PIANO[(2,c)]=(OFFP,"--","",(150,150,155))
# escala left 4x4: chromatic keyboard (C = C3), shown with root C and major scale colours
LEFT={(1,0):"C",(1,1):"D",(1,2):"E",(1,3):"F",(2,0):"C#",(2,1):"D#",(2,3):"F#",(3,0):"G",(3,1):"A",(3,2):"B",(3,3):"C'",(4,0):"G#",(4,1):"A#"}
LEFTPC={(1,0):0,(1,1):2,(1,2):4,(1,3):5,(2,0):1,(2,1):3,(2,3):6,(3,0):7,(3,1):9,(3,2):11,(3,3):12,(4,0):8,(4,1):10}
ROOT=0; INSC={0,2,4,5,7,9,11}
def body(c,ox,oy,full=True):
    p=lambda x,y:P(x,y,ox,oy)
    x0,y0=p(208,139); x1,y1=p(960,490)
    c.rr([x0,y0,x1,y1],14,fill=BODY,outline=(70,70,75),width=2)
def unused_btn(c,ox,oy,x,y,r,label=None,rect=None):
    cx,cy=P(x,y,ox,oy); R=r*K
    c.el([cx-R,cy-R,cx+R,cy+R],fill=GREY,outline=(80,80,84),width=1)
    return cx,cy
def move(c,ox,oy,pads=True,k_labels=True,layout='escala'):
    p=lambda x,y:P(x,y,ox,oy)
    body(c,ox,oy)
    # display
    a=p(225,160); b=p(302,200); c.rr([a[0],a[1],b[0],b[1]],4,fill=(6,6,8),outline=(90,90,95),width=2)
    c.t(((a[0]+b[0])/2,(a[1]+b[1])/2),"OLED 128x64",F(A,13),(120,120,125))
    # encoders
    for i,x in enumerate(EX):
        cx,cy=p(x,168); R=14*K
        c.el([cx-R,cy-R,cx+R,cy+R],fill=(50,50,56),outline=ACC,width=3)
        c.ln([(cx,cy),(cx+R*.5,cy-R*.6)],ACC,3)
        c.t((cx,cy+R+24),"K%d"%(i+1),F(AB,17),ACC)
    cx,cy=p(929,177); R=16*K
    c.el([cx-R,cy-R,cx+R,cy+R],fill=GREY,outline=(80,80,84),width=2); c.t((cx,cy+R+22),"Volume",F(A,13),GTXT)
    # wheel, back, menu, play, rec
    cx,cy=p(261,265); R=31*K; c.el([cx-R,cy-R,cx+R,cy+R],fill=GREY,outline=(80,80,84),width=2); c.t((cx,cy),"Wheel",F(A,14),GTXT)
    for x,y,l in [(240,340,"<"),(283,340,"="),(240,444,">"),(284,444,"o")]:
        cx,cy=unused_btn(c,ox,oy,x,y,17)
    c.t(p(240,340),"Back",F(A,11),GTXT); c.t(p(283,340),"Menu",F(A,11),GTXT)
    c.t(p(240,444),"Play",F(A,11),GTXT); c.t(p(284,444),"Rec",F(A,11),GTXT)
    # track buttons
    cols=[(70,90,255),(170,70,220),(235,80,50),(70,200,70)]
    for i,y in enumerate(RY):
        cx,cy=p(325,y); c.rr([cx-12,cy-26,cx+12,cy+26],8,fill=GREY,outline=(80,80,84),width=1)
        c.t((cx,cy),"T%d"%(i+1),F(A,11),GTXT)
    # step buttons
    for i in range(16):
        cx,cy=unused_btn(c,ox,oy,360+32*i,444,8.5)
    c.t(p(600,466),"16 step buttons (not used)",F(A,12),GTXT)
    # right buttons
    for x in (881,925):
        for y in RY: unused_btn(c,ox,oy,x,y,15)
    for x,y in [(876,444),(931,444),(904,431),(904,460)]: unused_btn(c,ox,oy,x,y,10)
    c.t(p(903,290),"Capture, Loop, Delete, Undo, Shift ... (not used)",F(A,12),GTXT,"mm") if False else None
    # pads
    if pads:
        for r in range(1,5):
            for col in range(8):
                x,y=p(EX[col],RY[4-r]); w=56*K; h=40*K
                n=note(r,col)
                if layout=='piano':
                    fill,a1,b1,tc=PIANO[(r,col)]
                elif col<4:
                    nm=LEFT.get((r,col))
                    if nm is None: fill,a1,b1,tc=OFFP,"--","",(150,150,155)
                    else:
                        pc=LEFTPC[(r,col)]
                        if pc==ROOT: fill=(65,105,225)
                        elif pc in INSC: fill=(172,176,186)
                        else: fill=(88,88,94)
                        a1=nm; b1="C%d"%(3+(pc>=12)) if False else ""; tc=(235,237,242) if pc==ROOT else (10,10,10)
                elif r>=2:
                    i=(4-r)*4+(col-4); fill=tuple(int(v*.8) for v in CH[i//4]); a1=NN[i]; b1=IV[i]; tc=(10,10,10)
                else:
                    k=col-4; a1=["INV","STRUM","ARP","BASS\nDROP"][k]; b1=["cycle 0-3","on/off","on/off","off,-1,-2"][k]
                    fill=(205,185,45) if k==0 else (70,76,86); tc=(10,10,10) if k==0 else (235,237,242)
                c.rr([x-w/2,y-h/2,x+w/2,y+h/2],9,fill=fill)
                big=len(a1)<=5
                if "\n" in a1: 
                    c.t((x,y-14),a1.split("\n")[0],F(AB,15),tc); c.t((x,y+2),a1.split("\n")[1],F(AB,15),tc)
                    c.t((x,y+20),b1,F(A,12),tc)
                else:
                    c.t((x,y-12),a1,F(AB,22 if big else 18),tc)
                    if b1: c.t((x,y+9),b1,F(A,15 if len(b1)<9 else 12),tc)
                c.t((x+w/2-17,y+h/2-9),str(n),F(M,11),(60,60,60) if tc[0]<100 else (170,170,170))
# ---------- image 1: whole Move
W,H=1860,1130
c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"escala\" (default, v0.5)",F(AB,30))
c.t((W/2,68),"Layout traced from Ableton's product photo; labels from chordgen source. Pad notes 36-67, row 1 = bottom.",F(A,17),DIM)
ox,oy=100,140
move(c,ox,oy)
# annotations
p=lambda x,y:P(x,y,ox,oy)
bx,by=p(208,490); by+=30
c.t((p(376,140)[0]+0,p(0,139)[1]-14),"",F(A,10))
c.t(p(480,226),"",F(A,10))
# legend
ly=by+30
def sw(x,y,col,txt,outline=None):
    c.rr([x,y,x+30,y+22],5,fill=col,outline=outline,width=2 if outline else 0); c.t((x+42,y+11),txt,F(A,16),FG,"lm")
sw(ox,ly,(172,176,186),"Left 4x4: chromatic piano keys C3-C4 (shown: in major scale)")
sw(ox,ly+34,(65,105,225),"Root pitch class (here C); out-of-scale keys dark grey")
sw(ox+560,ly,tuple(int(v*.8) for v in CH[0]),"Triads (Maj Min Sus2 Sus4)")
sw(ox+560,ly+34,tuple(int(v*.8) for v in CH[1]),"7ths (7 Maj7 m7 mMaj7)")
sw(ox+560,ly+68,tuple(int(v*.8) for v in CH[2]),"Dim / Aug (Dim m7b5 Aug Dim7)")
sw(ox+1130,ly,(205,185,45),"INV: cycle inversion 0-3")
sw(ox+1130,ly+34,(70,76,86),"STRUM / ARP / BASS DROP toggles")
sw(ox+1130,ly+68,ACC,"Knobs K1-K8: parameters (see knob map)")
sw(ox,ly+68,GREY,"Grey: not read by ChordGen (buttons, wheel, steps)",(80,80,84))
c.t((ox,ly+110),"Chord pads: hold = momentary, last pressed wins. Root/scale only colour the left LEDs; they never change pitch. Dark pads = unused. Small number = pad MIDI note.",F(A,15),DIM,"lm")
c.save(OUT+"layout-escala.png")
# ---------- image 1b: piano layout
W,H=1860,1130
c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"piano\" (v0.2 grid)",F(AB,30))
c.t((W/2,68),"Layout traced from Ableton's product photo; labels from chordgen source. Pad notes 36-67, row 1 = bottom.",F(A,17),DIM)
ox,oy=100,140
move(c,ox,oy,layout='piano')
p=lambda x,y:P(x,y,ox,oy)
bx,by=p(208,490); by+=30
ly=by+30
sw(ox,ly,KEYF,"Rows 1-2: piano keys C3-C4 at Octave 0 (black keys lit like white)")
sw(ox,ly+34,QC["Maj"],"Qualities, hold: Dim Min Maj Sus Aug (Sus > Dim > Min > Aug > Maj)")
sw(ox,ly+68,EXTC,"Extensions, hold, combine: 6 m7 M7 9 add11 13 (+semitones)")
sw(ox+1010,ly,INVC,"Inv- / Inv+: inversion 0-3 (inv_cycle)")
sw(ox+1010,ly+34,TOG,"Oct- / Oct+: octave -3..3; STRUM: on/off")
sw(ox+1010,ly+68,OFFP,"--: unused pad (LED off)",(80,80,84))
c.t((ox,ly+110),"No quality held = single note; extension alone = Maj. Sus+9 = sus2, Dim+6 = dim7, M7 wins over m7. Root/scale ignored. Small number = pad MIDI note.",F(A,15),DIM,"lm")
c.save(OUT+"layout-piano.png")
# ---------- image 2: knob map
W,H=1860,640
c=C(W,H); c.t((W/2,36),"ChordGen - the eight encoders (K1-K8)",F(AB,30))
c.t((W/2,66),"Top edge of the Move: eight encoders above the pad columns, volume encoder at the top right.",F(A,17),DIM)
ox,oy=100,120
body_h=215
# draw only top strip of Move
p=lambda x,y:P(x,y,ox,oy)
x0,y0=p(208,139); x1,y1=p(960,215)
c.rr([x0,y0,x1,y1+240],14,fill=BODY,outline=(70,70,75),width=2)
a=p(225,160); b=p(302,200); c.rr([a[0],a[1],b[0],b[1]],4,fill=(6,6,8),outline=(90,90,95),width=2); c.t(((a[0]+b[0])/2,(a[1]+b[1])/2),"OLED",F(A,13),(120,120,125))
INFO=[("Voicing","root inv1 inv2\nopen drop2\nspread"),("Perform","off strum slop\narp pattern"),("Rate","1/4 1/8 1/8T\n1/16 1/16T\n1/32 1/32T"),
("Time / Gate","strum, slop:\n5-150 ms\narp, pattern:\n5-100%"),("Bass","off unison\n-1 oct -2 oct"),("FX type","reverb CC91\nchorus CC93\ndelay CC94\nphaser CC95\ndrive CC77"),
("FX amount","0-100% to\nCC 0-127\nsmoothed\n30 CC/s max"),("Detune","0-25 cents\nNOT implemented")]
for i,x in enumerate(EX):
    cx,cy=p(x,168); R=14*K
    un=(i==7)
    c.el([cx-R,cy-R,cx+R,cy+R],fill=(50,50,56),outline=DIM if un else ACC,width=3)
    c.ln([(cx,cy),(cx+R*.5,cy-R*.6)],DIM if un else ACC,3)
    c.t((cx,cy+R+30),"K%d"%(i+1),F(AB,30),DIM if un else ACC)
    c.t((cx,cy+R+70),INFO[i][0],F(AB,19),DIM if un else FG)
    for j,l in enumerate(INFO[i][1].split("\n")): c.t((cx,cy+R+104+j*22),l,F(A,15),DIM if un else FG)
cx,cy=p(929,177); R=16*K; c.el([cx-R,cy-R,cx+R,cy+R],fill=GREY,outline=(80,80,84),width=2)
c.t((cx,cy+R+26),"Volume",F(A,15),GTXT); c.t((cx,cy+R+48),"(not used)",F(A,13),GTXT)
c.t((ox,H-70),"Menu-only params: octave (-3..3), root (C..B), scale (major, minor, dorian, mixolydian, harm minor), bpm (40-240, used without MIDI clock), inv_cycle, vel_tilt, bass_drop, layout (escala, piano).",F(A,16),DIM,"lm")
c.t((ox,H-40),"Knobs map to the eight module knobs in module.json: voicing, mode, rate, ctx, bass, fx_type, fx_amount, detune.",F(A,16),DIM,"lm")
c.save(OUT+"knob-map.png")
# ---------- image 3: status on the OLED
sc=[("Cm7 /1","key pressed"),("Voicing: drop2","K1 turned"),("Perform: arp","K2 / ARP pad"),("Gate: 60%","K4 in arp/pattern"),("Scale: dorian","menu param"),("FX amt: 35%","K7 turned")]
def oled(txt):
    im=Image.new("1",(128,64),0); d=ImageDraw.Draw(im); d.fontmode="1"
    f=ImageFont.truetype(M,13); d.text((64,32),txt,font=f,fill=1,anchor="mm"); return im
TW,TH=860,420
W=TW*2+80; H=100+3*(TH+30)+10
c=C(W,H); c.t((W/2,36),"ChordGen status text on the Move's 128x64 OLED (simulated)",F(AB,30))
c.t((W/2,66),"ChordGen only exposes a status_text string; Movy draws it. Pixel font and position here are simulated, not a device capture.",F(A,16),DIM)
for i,(txt,cap) in enumerate(sc):
    tx=30+(i%2)*(TW+20); ty=100+(i//2)*(TH+30)
    c.rr([tx,ty,tx+TW,ty+TH],16,fill=BODY,outline=(70,70,75),width=2)
    # display bezel: 128x64 pixels at 4x +gap, centered-left
    px=4; dx,dy=tx+40,ty+40
    c.rr([dx-12,dy-12,dx+128*px+12,dy+64*px+12],6,fill=(6,6,8),outline=(90,90,95),width=2)
    im=oled(txt)
    for yy in range(64):
        for xx in range(128):
            if im.getpixel((xx,yy)):
                c.d.rectangle([ (dx+xx*px)*SS,(dy+yy*px)*SS,(dx+xx*px+px-1)*SS,(dy+yy*px+px-1)*SS],fill=(240,244,255))
    # wheel + encoders hints
    wx,wy=dx+128*px+110,ty+150
    c.el([wx-60,wy-60,wx+60,wy+60],fill=GREY,outline=(80,80,84),width=2); c.t((wx,wy),"Wheel",F(A,14),GTXT)
    c.t((tx+TW-110,ty+TH-40),cap,F(A,17),DIM,"mm")
c.save(OUT+"status-screen.png")

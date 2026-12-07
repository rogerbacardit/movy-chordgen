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
def _kn(scl): return ["LAY: layout","SCL: scale\n(%s)"%scl,"SET: chord bank\n(chordset)","VOI: voicing","PERF: mode\n(strum/arp/harp...)","RATE\n(arp/pattern)","MOD: last pressed\nStrum/Arp/BDrop/Inv","TILT\n(velocity slope)"]
KNOBN={"escala":_kn("LED colours"),"piano":_kn("ignored"),"ocr":_kn("ignored"),"harmonizer":_kn("chord quality"),"chordset":_kn("character")}
KNOBN["chordset-jazz"]=KNOBN["chordset"]
GRN=(70,200,90); PUR=(150,90,220); YEL=(255,214,64); BLU=(90,150,255)
RED=(215,40,40)
LASTCOL={4:("STRUM","on/off"),3:("ARP","on/off"),2:("BASS\nDROP","off,-1,-2"),1:("HOLD","latch chord")}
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
EXTC=dim((70,215,230)); INVC=(205,150,160); TOG=(70,76,86)
PIANO={}
for (r,c),(nm,iv) in {(4,0):("Dim","0 3 6"),(4,1):("Min","0 3 7"),(4,2):("Maj","0 4 7"),(4,3):("Sus","0 5 7"),(3,4):("Aug","0 4 8")}.items():
    PIANO[(r,c)]=(QC[nm],nm,iv,BLK)
for (r,c),(nm,iv) in {(3,0):("6","+9"),(3,1):("m7","+10"),(3,2):("M7","+11"),(3,3):("9","+14"),(3,5):("add11","+17"),(3,6):("13","+21")}.items():
    PIANO[(r,c)]=(EXTC,nm,iv,BLK)
PIANO[(4,4)]=(OFFP,"--","",(150,150,155)); PIANO[(4,5)]=(OFFP,"--","",(150,150,155))
PIANO[(4,6)]=(OFFP,"--","",(150,150,155)); PIANO[(4,7)]=(OFFP,"--","",(150,150,155))
for c,(nm,pn) in enumerate([("C","C3"),("D","D3"),("E","E3"),("F","F3"),("G","G3"),("A","A3"),("B","B3"),("C'","C4")]):
    PIANO[(1,c)]=(KEYF,nm,pn,BLK)
for c,(nm,pn) in {0:("C#","C#3"),1:("D#","D#3"),3:("F#","F#3"),4:("G#","G#3"),5:("A#","A#3")}.items():
    PIANO[(2,c)]=(KEYF,nm,pn,BLK)
for c in (2,):
    PIANO[(2,c)]=(OFFP,"--","",(150,150,155))
for rc in ((4,6),(4,7),(2,7)): PIANO[rc]=(OFFP,"--","",(150,150,155))
# escala left 4x4: chromatic keyboard (C = C3), shown with root C and major scale colours
LEFT={(1,0):"C",(1,1):"D",(1,2):"E",(1,3):"F",(2,0):"C#",(2,1):"D#",(2,3):"F#",(3,0):"G",(3,1):"A",(3,2):"B",(3,3):"C'",(4,0):"G#",(4,1):"A#"}
LEFTPC={(1,0):0,(1,1):2,(1,2):4,(1,3):5,(2,0):1,(2,1):3,(2,3):6,(3,0):7,(3,1):9,(3,2):11,(3,3):12,(4,0):8,(4,1):10}
ROOT=0; INSC={0,2,4,5,7,9,11}
# harmonizer / chordset layouts (chords shown for root C, major scale)
NOTES12=["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"]
SCM=[0,2,4,5,7,9,11]; ROMAN=["I","II","III","IV","V","VI","VII","I'"]
QUAL={(0,4,7):"",(0,3,7):"m",(0,3,6):"dim",(0,4,8):"aug",(0,4,7,10):"7",(0,4,7,11):"maj7",(0,3,7,10):"m7",(0,3,6,10):"m7b5",(0,3,7,11):"mMaj7",(0,3,6,9):"dim7"}
KT,KS,KU,KV,KN=range(5)
def dchord(deg,kind):
    """chord notes (semitones, absolute from C) + display name for scale degree deg (0..7) in C major"""
    sc=lambda i: SCM[i%7]+12*(i//7)
    r=sc(deg)
    if kind in (KU,KV): iv=(0,2 if kind==KU else 5,7); nm=NOTES12[r%12]+("sus2" if kind==KU else "sus4"); return [(r+i)%12 for i in iv],nm
    n={KT:3,KS:4,KN:5}[kind]; iv=[sc(deg+2*k)-r for k in range(n)]
    nm=NOTES12[r%12]+QUAL.get(tuple(iv[:4]),"")+("+9" if kind==KN else "")
    return [(r+i)%12 for i in iv],nm
def dlabel(deg,kind,up=False):
    ns,nm=dchord(deg,kind); return nm," ".join(NOTES12[x] for x in ns[:4])+("+" if len(ns)>4 else "")
# colours as photographed on a real Move (chordset): triad cream, 7th cyan, sus2 magenta, sus4 blue, nine orange, tonic bright blue
KC={KT:(236,214,150),KS:(40,200,215),KU:(225,60,225),KV:(40,95,240),KN:(220,100,20)}
HARM={}
for r in range(1,5):
    for col in range(8):
        kind=[KT,KS,KU,KV][r-1]; nm,sub=dlabel(col,kind)
        tonic=(col%7==0 and kind<=KS)
        HARM[(r,col)]=((65,105,225) if tonic else KC[kind],nm,ROMAN[col]+["","7","sus2","sus4"][r-1],(235,237,242) if tonic else BLK)
BANKS=[("pop",[[(0,KT),(5,KT),(3,KT),(4,KT)],[(1,KT),(2,KT),(3,KU),(4,KV)],[(0,KS),(3,KS),(5,KS),(4,KS)],[(1,KS),(2,KS),(6,KT),(0,KU)]]),
 ("jazz",[[(0,KS),(5,KS),(3,KS),(4,KS)],[(1,KS),(2,KS),(4,KN),(6,KS)],[(0,KN),(3,KN),(1,KN),(5,KN)],[(2,KN),(6,KN),(4,KV),(0,KV)]])]
def setdict(rows):
    D={}
    for ri,row in enumerate(rows):                       # ri 0 = stable (row 2) .. 2 = colour (row 4), 3 = extras (row 1, left half only)
        for ci,(deg,kind) in enumerate(row):
            nm,sub=dlabel(deg,kind)
            f=(65,105,225) if (deg%7==0 and kind<=KS) else KC[kind]
            if ri==3: D[(1,ci)]=(f,nm,ROMAN[deg]+["","7","sus2","sus4","9"][kind],BLK); continue
            for half in (0,1): D[(2+ri,ci+4*half)]=(f,nm,("" if half==0 else "+8va ")+ROMAN[deg]+["","7","sus2","sus4","9"][kind],BLK)
    for k in range(3): D[(1,4+k)]=D[(2+k,7)]               # octave-up copies of slots 3, 7, 11 moved to row 1
    return D
SETS={n:setdict(r) for n,r in BANKS}
OCR=dict(PIANO)       # OCR: KEY keys + last column, only 8 buttons on top (Dim Min Maj Sus / 6 m7 M7 9)
for rc in ((3,4),(3,5),(3,6),(4,4),(4,5),(4,6),(4,7)): OCR[rc]=(OFFP,"--","",(150,150,155))
for rc,(nm,iv) in {(3,1):("m7","+10")}.items(): OCR[rc]=(EXTC,nm,iv,BLK)
LAYS={"piano":PIANO,"ocr":OCR,"harmonizer":HARM,"chordset":SETS["pop"],"chordset-jazz":SETS["jazz"]}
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
        c.t((cx,cy+R+22),"K%d"%(i+1),F(AB,17),ACC)
        kn=KNOBN.get(layout,KNOBN["escala"])[i]
        for j,l in enumerate(kn.split("\n")): c.t((cx,cy+R+44+j*16),l,F(A,13),FG)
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
    NT=["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"]
    for i in range(16):
        cx,cy=unused_btn(c,ox,oy,360+32*i,444,8.5)
        if i<12:
            R=8.5*K; col=BLU if i==0 else (200,204,214) if "#" not in NT[i] else (95,98,108)
            c.el([cx-R,cy-R,cx+R,cy+R],fill=col,outline=(235,237,242),width=2)
            c.t((cx,cy+R+16),NT[i],F(AB,12),FG)
    c.t(p(530,478),"Steps 1-12: root note (C = selected, blue)",F(AB,12),BLU); c.t(p(850,478),"Steps 13-16: not used",F(A,12),GTXT)
    # right buttons
    for x in (881,925):
        for y in RY: unused_btn(c,ox,oy,x,y,15)
    for x,y,l,sub,col in [(876,444,"<","INV -1",YEL),(931,444,">","INV +1",YEL),(904,431,"+","OCTAVE +1",BLU),(904,460,"-","OCTAVE -1",BLU)]:
        cx,cy=unused_btn(c,ox,oy,x,y,10); R=10*K
        c.el([cx-R,cy-R,cx+R,cy+R],fill=col,outline=(235,237,242),width=2)
        c.t((cx,cy-1),l,F(AB,22),BLK)
        pos={"<":(cx+4,cy+R+12,"rm"),">":(cx-4,cy+R+12,"lm"),"+":(cx,cy-R-12,"mm"),"-":(cx,cy+R+12,"mm")}[l]
        c.t((pos[0],pos[1]),sub,F(AB,12),col,pos[2])
    c.t(p(903,290),"Capture, Loop, Delete, Undo, Shift ... (not used)",F(A,12),GTXT,"mm") if False else None
    # pads
    if pads:
        for r in range(1,5):
            for col in range(8):
                x,y=p(EX[col],RY[4-r]); w=56*K; h=40*K
                n=note(r,col)
                if col==7:
                    fill=RED; a1,b1=LASTCOL[r]; tc=WTXT
                elif layout in LAYS:
                    fill,a1,b1,tc=LAYS[layout].get((r,col),(OFFP,"--","",(150,150,155)))
                elif col<4:
                    nm=LEFT.get((r,col))
                    if nm is None: fill,a1,b1,tc=OFFP,"--","",(150,150,155)
                    else:
                        pc=LEFTPC[(r,col)]
                        if pc==ROOT: fill=(65,105,225)
                        elif pc in INSC: fill=(172,176,186)
                        else: fill=(88,88,94)
                        a1=nm; b1="C%d"%(3+(pc>=12)) if False else ""; tc=(235,237,242) if pc==ROOT else (10,10,10)
                elif r==1:
                    i=[3,7,11][col-4]; fill=tuple(int(v*.8) for v in CH[i//4]); a1=NN[i]; b1=IV[i]; tc=(10,10,10)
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
c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"escala\" (default, v0.14)",F(AB,30))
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
sw(ox+1130,ly,RED,"Last column (red): Strum, Arp, Bass Drop, Hold")
sw(ox+1130,ly+34,BLU,"Steps 1-12 = root; < > = inversion; + - = octave")
sw(ox+1130,ly+68,ACC,"Knobs K1-K8: parameters (see knob map); K1 = PRF (layout)")
sw(ox,ly+68,GREY,"Grey: not read by ChordGen (buttons, wheel, steps)",(80,80,84))
c.t((ox,ly+110),"Chord pads: hold = momentary, last pressed wins. Root/scale only colour the left LEDs; they never change pitch. Dark pads = unused. Small number = pad MIDI note.",F(A,15),DIM,"lm")
c.save(OUT+"layout-escala.png")
# ---------- image 1b: piano layout
W,H=1860,1130
c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"piano\" (v0.2 grid, v0.14 controls)",F(AB,30))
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
sw(ox+1010,ly+34,RED,"Last column (red): Strum, Arp, Bass Drop, Hold")
sw(ox+1010,ly+68,OFFP,"--: unused pad (LED off)",(80,80,84))
c.t((ox,ly+110),"No quality held = single note; extension alone = Maj. Sus+9 = sus2, Dim+6 = dim7, M7 wins over m7. Root/scale ignored. Small number = pad MIDI note.",F(A,15),DIM,"lm")
c.save(OUT+"layout-piano.png")
# ---------- image 1b2: OCR layout
W,H=1860,1170
c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"OCR\" (Orchid-style, v0.18)",F(AB,30))
c.t((W/2,68),"Layout traced from Ableton's product photo; labels from chordgen source. Pad notes 36-67, row 1 = bottom.",F(A,17),DIM)
ox,oy=100,140
move(c,ox,oy,layout='ocr')
p=lambda x,y:P(x,y,ox,oy)
by=p(208,490)[1]+30; ly=by+30
sw(ox,ly,KEYF,"Rows 1-2: piano keys C3-C4 (root of the chord)")
sw(ox,ly+34,QC["Maj"],"Row 4, hold: Dim Min Maj Sus (the chord type)")
sw(ox,ly+68,EXTC,"Row 3, hold, combine: 6 m7 M7 9 (extensions)")
sw(ox+800,ly,RED,"Last column (red): Strum, Arp, Bass Drop, Hold")
sw(ox+800,ly+34,OFFP,"--: unused pad (LED off)",(80,80,84))
sw(ox+800,ly+68,QC["Min"],"Secret chords: hold two types (see below)")
c.t((ox,ly+110),"Maj+M7 = maj7, Min+m7 = m7, Min+M7 = mMaj7, Sus+m7 = 7sus4, Dim+m7 = dim7, Maj+m7 = dominant 7. Extension alone = Maj. Screen: triad + held extensions, 3 = JAZZ, 4 = WTF.",F(A,15),DIM,"lm")
c.t((ox,ly+134),"Secret chords: Sus+Maj = sus2+sus4, Dim+Min = half-diminished, Maj+Min = hybrid (minor + major third), Dim+Sus = altered 11th/13th. Extensions stack on top.",F(A,15),DIM,"lm")
c.save(OUT+"layout-ocr.png")
# ---------- image 1c: harmonizer layout
W,H=1860,1130
c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"harmonizer\" (v0.14)",F(AB,30))
c.t((W/2,68),"Shown for root C, scale major. Column = scale degree, row = chord type; names follow root/scale.",F(A,17),DIM)
ox,oy=100,140
move(c,ox,oy,layout='harmonizer')
p=lambda x,y:P(x,y,ox,oy)
by=p(208,490)[1]+30; ly=by+30
sw(ox,ly,KC[KT],"Row 1: triads (1-3-5 stacked inside the scale)")
sw(ox,ly+34,KC[KS],"Row 2: sevenths (1-3-5-7 inside the scale)")
sw(ox,ly+68,(65,105,225),"Tonic chords I / I' (rows 1-2)")
sw(ox+700,ly,KC[KU],"Row 3: sus2 (1-2-5 from the degree's note)")
sw(ox+700,ly+34,KC[KV],"Row 4: sus4 (1-4-5 from the degree's note)")
c.t((ox,ly+110),"Big text = chord for root C major; small text = degree. Quality (major, minor, dim, m7b5...) comes from the scale. Small number = pad MIDI note.",F(A,15),DIM,"lm")
c.save(OUT+"layout-harmonizer.png")
# ---------- image 1d: chordset layout (pop bank)
for name,lay,desc in (("pop","chordset","bank pop"),("jazz","chordset-jazz","bank jazz")):
    c=C(W,H); c.t((W/2,36),"ChordGen on the Ableton Move - layout \"chordset\", %s (v0.16)"%desc,F(AB,30))
    c.t((W/2,68),"Shown for root C, scale major. 16 chords on the left (row 1 = extras); rows 2-4 repeated one octave higher on the right.",F(A,17),DIM)
    move(c,ox,oy,layout=lay)
    sw(ox,ly,(65,105,225),"Tonic chords (I)")
    sw(ox,ly+34,KC[KT],"Triads")
    sw(ox,ly+68,KC[KS],"7th chords")
    sw(ox+350,ly,KC[KU],"sus2")
    sw(ox+350,ly+34,KC[KV],"sus4")
    sw(ox+350,ly+68,KC[KN],"9th (jazz bank)")
    sw(ox+700,ly,(65,105,225),"Row 1 left: 4 extra chords")
    sw(ox+700,ly+34,RED,"Last column (red): Strum, Arp, Bass Drop, Hold")
    c.t((ox,ly+110),"Banks: pop, jazz, ambient, drama (param chordset). root transposes the bank, scale changes its character. Small number = pad MIDI note.",F(A,15),DIM,"lm")
    c.save(OUT+"layout-chordset-%s.png"%name)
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
INFO=[("LAY (layout)","SCL HAR\nKEY CHO"),("SCL (scale)","MAJ MIN DOR\nMIX HMIN"),("SET (bank)","pop jazz\nambient drama"),("VOI (voicing)","root inv1 inv2\nopen drop2\nspread"),
("PERF","off strum slop\narp pattern harp"),("RATE","1/4 1/8 1/8T\n1/16 1/16T\n1/32 1/32T"),("MOD","last pressed:\nStrum 5-150 ms\nArp gate %\nBDrop 0-2, Inv 0-3"),("TILT","-50..+50\nvelocity slope\nacross notes")]
for i,x in enumerate(EX):
    cx,cy=p(x,168); R=14*K
    un=False
    c.el([cx-R,cy-R,cx+R,cy+R],fill=(50,50,56),outline=DIM if un else ACC,width=3)
    c.ln([(cx,cy),(cx+R*.5,cy-R*.6)],DIM if un else ACC,3)
    c.t((cx,cy+R+30),"K%d"%(i+1),F(AB,30),DIM if un else ACC)
    c.t((cx,cy+R+70),INFO[i][0],F(AB,19),DIM if un else FG)
    for j,l in enumerate(INFO[i][1].split("\n")): c.t((cx,cy+R+104+j*22),l,F(A,15),DIM if un else FG)
cx,cy=p(929,177); R=16*K; c.el([cx-R,cy-R,cx+R,cy+R],fill=GREY,outline=(80,80,84),width=2)
c.t((cx,cy+R+26),"Volume",F(A,15),GTXT); c.t((cx,cy+R+48),"(not used)",F(A,13),GTXT)
c.t((ox,H-70),"Page 2: BASS, BD (bass drop), HOLD, OCT (octave), BPM. Root = steps 1-12, always shown at the top of the screen. Inversion = < > buttons.",F(A,16),DIM,"lm")
c.t((ox,H-40),"K2 Root and K3 Scale drive the chords in the Harmonizer and Chordset layouts (and the LED colours in Escala).",F(A,16),DIM,"lm")
c.save(OUT+"knob-map.png")
# ---------- image 3: status on the OLED
sc=[("STRUM | BASS DROP 1 | INV 2","footer: always on screen"),("NORMAL","footer: no mode active"),("Octave: 1","Move + button"),("Voicing: drop2","K4 turned"),("Layout: harmonizer","K1 turned"),("Scale: dorian","K2 turned")]
def oled(txt):
    im=Image.new("1",(128,64),0); d=ImageDraw.Draw(im); d.fontmode="1"
    f=ImageFont.truetype(M,max(7,min(13,int(118/(len(txt)*0.6))))); d.text((64,32),txt,font=f,fill=1,anchor="mm"); return im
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

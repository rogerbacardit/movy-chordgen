#!/usr/bin/env python3
"""Generate module.json for ChordGen (id chordgen): pad levels v01..v32 (notes 36..67) + K1..K8."""
import argparse, json, sys
ap = argparse.ArgumentParser()
ap.add_argument("--target", choices=["movy","schwung"], default="movy")
ap.add_argument("-o", "--out", help="output file (default: stdout)")
args = ap.parse_args()
def note_of(r, c): return 36 + (r-1)*4 + (c % 4) + 16*(c//4)
lab = {}
# escala left 4x4: chromatic piano keyboard, one octave + C'
left = {(1,0):"C",(1,1):"D",(1,2):"E",(1,3):"F",(2,0):"C#",(2,1):"D#",(2,3):"F#",
        (3,0):"G",(3,1):"A",(3,2):"B",(3,3):"C'",(4,0):"G#",(4,1):"A#"}
for (r, c), n in left.items(): lab[note_of(r, c)] = n
chords = [["Maj","Min","Sus2","Sus4"],["7","Maj7","m7","mMaj7"],["Dim","m7b5","Aug","Dim7"],["Inv","Strum","Arp","BassDrop"]]
for i, row in enumerate(chords):
    for c, n in enumerate(row): lab[note_of(4-i, 4+c)] = n
# layout "piano" (v0.2 grid): each pad name shows "escala / piano"
piano = {(4,0):"Dim",(4,1):"Min",(4,2):"Maj",(4,3):"Sus",(3,0):"6",(3,1):"m7",(3,2):"M7",(3,3):"9",
         (4,4):"Inv-",(4,5):"Inv+",(4,6):"Oct-",(4,7):"Oct+",(3,4):"Aug",(3,5):"add11",(3,6):"13",(3,7):"Strum",
         (2,0):"C#",(2,1):"D#",(2,3):"F#",(2,4):"G#",(2,5):"A#"}
for c, n in enumerate(["C","D","E","F","G","A","B","C'"]): piano[(1, c)] = n
plab = {note_of(r, c): n for (r, c), n in piano.items()}
# layout "harmonizer": col = scale degree I..VII + I', row 1..4 = triad / 7th / sus2 / sus4
rom = ["I","II","III","IV","V","VI","VII","I'"]
hk = ["","7","sus2","sus4"]
hlab = {note_of(r, c): rom[c] + hk[r-1] for r in range(1, 5) for c in range(8)}
# layout "chordset": rows 2-4 = stable / movement / colour, 12 slots, right half = same one octave up
slab = {note_of(r, c): "Set %s%d%s" % ("ABC"[r-2], c % 4 + 1, "'" if c >= 4 else "") for r in range(2, 5) for c in range(8)}
for c, n in enumerate(["Inv-","Inv+","Oct-","Oct+","Strum","Arp","BassDrop"]): slab[note_of(1, c)] = n
def E(key, name, short, opts, d=0, so=None):
    e = dict(key=key,name=name,short_name=short,type="enum",options_as_string=True,options=opts,default=d)
    if so: e["short_options"] = so
    e["peek"] = False          # turning an enum changes it in place: no option-list panel over the page
    return e
def P(key, name, short, mn, mx, d, step=1): return dict(key=key,name=name,short_name=short,type="int",min=mn,max=mx,default=d,step=step)
# Page 1 (the 8 knobs): PRF (the layout / profile) first, so it is the first thing to reach.
# Perform is knob 4 (PERF); Root moved off the knobs onto step buttons 1-12 (kept as a menu param).
knob_params = [
  E("layout","Layout","LAY",["SCL","KEY","HAR","CHO","OCR"]),
  E("scale","Scale","SCL",["major","minor","dorian","mixolydian","harm minor"],0,["MAJ","MIN","DOR","MIX","HMIN"]),
  E("chordset","Chord Set","SET",["pop","jazz","ambient","drama"]),
  E("voicing","Voicing","VOI",["root","inv1","inv2","open","drop2","spread"]),
  E("mode","Perform","PERF",["off","strum","slop","arp","pattern","harp"]),
  E("rate","Rate","RATE",["1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"],3),
  P("mod","Mod: last pressed Strum / Arp / Bass Drop / Inv","MOD",0,60,24),
  P("vel_tilt","Velocity Tilt","TILT",-50,50,0,5),
]
# Page 2. Root (steps 1-12, shown in the header), Inv (< > buttons, MOD) and ctx (MOD) are not knobs in the Movy package.
menu_params = [
  E("bass","Bass","BASS",["off","unison","-1 oct","-2 oct"]),
  P("bass_drop","Bass Drop","BD",0,2,0),
  E("hold","Hold (last pad)","HOLD",["off","on"]),
  P("octave","Octave","OCT",-3,3,0),
  E("usb_out","USB Out (notes to computer)","USB",["off","on"]),
  E("usb_chan","USB Channel","UCH",["auto"]+[str(i) for i in range(1,17)]),
  P("bpm","BPM (no clock)","BPM",40,240,120),
]
if args.target == "schwung":      # no step buttons / arrows there: keep these reachable as plain parameters
    menu_params += [
      E("root","Root","ROOT",["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"]),
      P("inv_cycle","Inv Cycle","INV",0,3,0),
      P("ctx","Strum ms / Gate %","T/G",0,100,40),
    ]
params = knob_params + menu_params
knobs = [p["key"] for p in knob_params]
levels = {"root": {"name":"ChordGen","params": params + [{"level":"v%02d"%(i+1),"label":"Pad %02d"%(i+1)} for i in range(32)],"knobs":knobs}}
for i in range(32):
    levels["v%02d"%(i+1)] = {"name": "", "note": 36+i, "knobs": []}
m = {"id":"chordgen","name":"ChordGen","abbrev":"CG","version":"0.21.0",
     "description":"ChordGen chord engine: four pad layouts (harmonizer: scale-degree chords from root/scale; chordset: 12-chord banks pop/jazz/ambient/drama; escala: chromatic piano keyboard (1 octave + C') + chord pads; piano: v0.2 keys + quality/extension buttons), voicing, strum/slop/arp/pattern, bass (Movy drums layout, needs ui-module-leds-v14)",
     "dsp":"dsp.so","api_version":1,"component_type":"midi_fx",
     "capabilities":{"chainable":True,"component_type":"midi_fx","midi_in":True,"midi_out":True,
       "ui_hierarchy":{"pad_layout":"drums","pad_leds_param":"pad_leds","status_text_param":"status_text","levels":levels}},
     "author":"movy"}
if args.target == "schwung":
    m["id"] = "chordgen-schwung"
    m["name"] = "ChordGen (Schwung)"
    m["description"] = ("ChordGen chord engine for plain Schwung, no Movy needed: four pad layouts (harmonizer, chordset, escala, piano) "
                        "selected with the Profile knob, voicing, strum/slop/arp/pattern, bass. Same dsp.so and parameters as the Movy package, "
                        "without the Movy pad layout and pad LEDs.")
    ui = m["capabilities"]["ui_hierarchy"]
    del ui["pad_layout"], ui["pad_leds_param"]
else:
    # Move's own buttons, owned by the module (Movy ui module-feedback): steps 1-12 = root C..B, Move + / - buttons = octave +/-, < > = inversion -/+, footer_param = persistent mode line, header_param = root at the top, clip_notes_param = the clip's pads read back as the notes they sound (Loop view)
    m["capabilities"]["ui_hierarchy"].update(step_buttons_param="step_press", step_up_param="step_up",
                                             step_leds_param="step_leds", plus_minus_param="octave_step",
                                             step_bank_param="step_bank", footer_param="footer", header_param="hdr_text",
                                             clip_notes_param="clip_notes")
out = json.dumps(m, indent=2) + "\n"
if args.out: open(args.out, "w").write(out)
else: sys.stdout.write(out)

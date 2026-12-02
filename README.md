# ChordGen

**Illustrated manual: https://rogerbacardit.github.io/movy-chordgen/**

**MIDI FX** module for [Movy](https://github.com/rogerbacardit/movy-brain) on the Ableton Move (Schwung). It is a chord engine with four pad layouts (parameter `layout`): **Escala** (chromatic piano keyboard on the left, chord buttons and toggles on the right), **Piano** (chromatic keyboard with quality and extension buttons), **Harmonizer** (diatonic chords from root/scale) and **Chordset** (banks of 12 chords for pop, jazz, ambient or drama). In all layouts the knobs control voicing, perform mode (strum, slop, arp, pattern), bass and FX CCs.

The module id, the folder and the `dsp.so` are still `chordgen`, so existing installs (`modules/midi_fx/chordgen`) keep working.

![ChordGen on the Ableton Move, Escala layout](docs/img/layout-escala.png)

*Top view of the Move with the Escala layout: the pads and the 8 encoders are all ChordGen uses; the other controls (grey) are not read. Generated illustration, proportions taken from Ableton's product photo.*

## Requirements

* Ableton Move with Schwung and Movy.
* Movy with **`ui-module-leds-v14.js`** (branch `module-leds`, commit `22279ed1`), which lets `midi_fx1` control the pads and their LEDs. Without that version the module still sounds the same but has no lit pads and no status text.
* To build: `make` and a C compiler; for ARM, `aarch64-linux-gnu-gcc` or Docker.

## Knobs

**How to reach them:** in Movy, select the ChordGen effect on the track and **press the jog** to enter its parameters; then turn the jog to change page. Page 1 = K1-K8 below; page 2 = PERF, SET (chordset bank: pop / jazz / ambient / drama), FX, OCT, BPM, INV, TILT, BD.

![Knob map](docs/img/knob-map.png)

| Knob | Parameter | Values |
|------|-----------|--------|
| K1 | layout (**PRF**) | escala, piano, harmonizer, chordset: what each pad does. First knob so the layout is the first thing you reach |
| K2 | root | C, C#, D ... B. Drives the chords in Harmonizer and Chordset (transposes everything, held chords revoice in place); colours the left-pad LEDs in Escala |
| K3 | scale | major, minor, dorian, mixolydian, harm minor. Same effect as root |
| K4 | voicing | root, inv1, inv2, open, drop2, spread |
| K5 | rate | 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T (Arp/Pattern) |
| K6 | ctx | Strum/Slop: 5-150 ms delay between notes; Arp/Pattern: gate 5-100% |
| K7 | bass | off, unison (pressed root at its own pitch), -1 oct, -2 oct (extra voice) |
| K8 | fx_amount | 0-100% to CC 0-127, smoothed, max 30 CC/s; the effect type is the page-2 parameter `fx_type` (reverb CC91, chorus CC93, delay CC94, phaser CC95, drive CC77); the previous type returns to 0 |

**Page 2** starts with **PERF** and **SET** (the Chordset bank: pop, jazz, ambient, drama; second knob of page 2). PERF is the Perform `mode` (it used to be K4 and was called PRF): off (block), strum, slop (random offsets 0-20 ms, +-12 velocity), arp (ascending), pattern (fixed 8-step rhythm: x.xx.xx.). The `key` names are unchanged, so saved sets keep working.

Other page-2+ parameters: `fx_type`, `octave` (-3..3), `bpm` (40-240, used when there is no MIDI clock), `inv_cycle`, `vel_tilt`, `bass_drop`, `detune` (stored, not implemented). In Piano, `root`/`scale` are ignored.

## Pads

4 rows x 8 columns (row 1 = bottom), two 4x4 halves. MIDI notes run from 36 (bottom left) to 67.

### Layouts: the `layout` parameter

The `layout` parameter (**PRF**, knob K1) chooses what each pad does. The other knobs are the same in every layout.

| `layout` | Arrangement | History |
|----------|-------------|---------|
| `escala` (default) | chromatic piano keyboard + 12 chord pads | chord pads from ChordGen v0.3, keyboard from v0.5 |
| `piano` | piano keyboard + quality and extension buttons | the ChordGen v0.2 one |
| `harmonizer` | every pad is a diatonic chord of `root`/`scale` (degrees I-VII + I' x triad/7th/sus2/sus4) | v0.6 |
| `chordset` | bank of 12 chords (`chordset` param: pop, jazz, ambient, drama), repeated an octave higher on the right | v0.6 |

All layouts use the same engine: voicing (K4), Perform (PERF, page 2) with rate (K5) and ctx (K6), bass (K7), Bass Drop, `vel_tilt` and FX work the same. Switching layout releases every sounding note, forgets held buttons, and the pad LEDs switch to the new layout's colours.

### Escala layout

**Left, columns 1-4: chromatic piano keyboard**, one octave + C'. It is the Piano layout's two keyboard rows folded into 4 columns; C = C3 (MIDI note 48) + 12 * `octave`:

| row | col 1 | col 2 | col 3 | col 4 |
|-----|-------|-------|-------|-------|
| 4 (top) | G# | A# | -- | -- |
| 3 | G | A | B | C' |
| 2 | C# | D# | -- | F# |
| 1 (bottom) | C | D | E | F |

With no chord pad held it plays single notes; with a chord pad held, the pressed note is the chord root. The `--` pads are unused (LED off). `root` and `scale` no longer change pitches: they only colour the left-pad LEDs (root pitch class in royal blue, in-scale notes light grey, out-of-scale notes dark grey, pressed key white).

**Right, columns 5-8: chords** (hold = momentary, no latch; the last pressed wins):

| row | col 5 | col 6 | col 7 | col 8 |
|-----|-------|-------|-------|-------|
| 4 (top) | Maj 0,4,7 | Min 0,3,7 | Sus2 0,2,7 | Sus4 0,5,7 |
| 3 | 7 0,4,7,10 | Maj7 0,4,7,11 | m7 0,3,7,10 | mMaj7 0,3,7,11 |
| 2 | Dim 0,3,6 | m7b5 0,3,6,10 | Aug 0,4,8 | Dim7 0,3,6,9 |
| 1 (bottom) | Inversion (cycles 0-3) | Strum on/off | Arp on/off | Bass Drop (off / -1 / -2 oct) |

The Strum and Arp pads set the Perform mode (PERF, page 2): they light up while that mode is active, and pressing them again returns to Off. Changing chord, voicing or bass while keys are held **revoices in place** (shared notes keep sounding).

LED colours: chords in yellow (triads), cyan (7ths) and pink (dim/aug), brighter while pressed; toggles in green (Strum/Arp) and purple (Bass Drop) when active; left-pad colours as described above. The colours in the image are approximate.

### Piano layout

![ChordGen on the Ableton Move, Piano layout](docs/img/layout-piano.png)

The v0.2 arrangement, now on top of the current engine:

| row | col 1 | col 2 | col 3 | col 4 | col 5 | col 6 | col 7 | col 8 |
|-----|-------|-------|-------|-------|-------|-------|-------|-------|
| 4 (top) | Dim | Min | Maj | Sus | Inv- | Inv+ | Oct- | Oct+ |
| 3 | 6 | m7 | M7 | 9 | Aug | add11 | 13 | Strum |
| 2 | C# | D# | -- | F# | G# | A# | -- | -- |
| 1 (bottom) | C | D | E | F | G | A | B | C' |

* **Rows 1-2: piano keyboard**, white keys below and black keys above. With `octave` = 0 it runs from C3 (note 48) to C4; `root` and `scale` are not used in this layout. The three `--` pads do nothing (LED off).
* **Qualities (hold):** Dim 0,3,6 · Min 0,3,7 · Maj 0,4,7 · Sus 0,5,7 · Aug 0,4,8. If several are held, Sus > Dim > Min > Aug > Maj wins. With no quality or extension, the key plays a single note.
* **Extensions (hold, they combine):** 6 (+9 semitones), m7 (+10), M7 (+11), 9 (+14), add11 (+17), 13 (+21). An extension without a quality uses Maj. M7 beats m7; Sus + 9 = sus2; Dim + 6 = dim7; Dim + m7 = m7b5.
* **Inv- / Inv+** decrease or increase `inv_cycle` (0-3); **Oct- / Oct+** decrease or increase `octave` (-3..3). **Strum** turns strum mode on or off, like the Strum pad in the Escala layout.
* Changing quality, extension, inversion or octave while keys are held revoices in place.

LED colours: keys light grey and white when pressed (black keys light up the same as white ones); Dim pink, Min blue, Maj yellow, Sus lime, Aug orange; extensions cyan; all brighter while held. Inv- lights only when the inversion is above 0 and Inv+ only below 3 (lit = that direction does something); Oct- lights purple when the octave is below 0 and Oct+ when it is above 0, and Strum is green when active.

### Harmonizer layout

![Harmonizer layout](docs/img/layout-harmonizer.png)

Every pad plays a chord built from the scale degrees of `root` + `scale` (major, minor, dorian, mixolydian, harm minor). Column = degree, row = chord type (row 1 = bottom):

```
row 4:  Isus4  IIsus4 IIIsus4 IVsus4 Vsus4 VIsus4 VIIsus4 I'sus4
row 3:  Isus2  IIsus2 IIIsus2 IVsus2 Vsus2 VIsus2 VIIsus2 I'sus2
row 2:  I7     II7    III7    IV7    V7    VI7    VII7    I'7
row 1:  I      II     III     IV     V     VI     VII     I'
```

- **Triads (row 1) and sevenths (row 2)** stack thirds *inside the scale*, so the quality (major, minor, diminished, m7b5, maj7, 7, m7...) comes out right for each degree. In C major: I = C, ii = Dm, vii = Bdim; V7 = G7, vii7 = Bm7b5.
- **sus2 / sus4 (rows 3-4)** use fixed intervals (1-2-5 / 1-4-5) on the note of that degree.
- LEDs: tonic chords (I, I') bright blue; the rest coloured by chord type, not by row: triad cream, 7th cyan, sus2 magenta, sus4 blue; white while pressed. Colours checked against a photo of a real Move.
- `octave` shifts everything; voicing (K4), `inv_cycle`, bass, `bass_drop`, Perform (PERF, page 2 / K5-K6) and FX apply as in the other layouts. Strum, Arp and Inv are not pads here: use PERF (page 2) and the `inv_cycle` / `bass_drop` menu parameters.

### Chordset layout

![Chordset layout, pop bank](docs/img/layout-chordset-pop.png)

![Chordset layout, jazz bank](docs/img/layout-chordset-jazz.png)

12 curated chords per bank, chosen with the `chordset` parameter, laid out in 3 rows x 4 pads on the left half (rows 2-4); the right half repeats the same 12 one octave higher. Rows are grouped by function: **row 2 = stable** (base), **row 3 = movement** (passing / sub-dominant / dominant), **row 4 = colour** (extensions, for turnarounds and endings).

Chords are built from scale degrees, so `root` transposes the whole bank and `scale` changes its character. Roman numerals below are for major; in minor the same degrees give i, iv, v...

| Bank | Row 2 (stable) | Row 3 (movement) | Row 4 (colour) |
|------|----------------|------------------|----------------|
| `pop` | I, vi, IV, V | ii, iii, IVsus2, Vsus4 | I7, IV7, vi7, V7 |
| `jazz` | I7, vi7, IV7, V7 | ii7, iii7, V9, vii7 | I9, IV9, ii9, vi9 |
| `ambient` | Isus2, IVsus2, vi7, Isus4 | iisus2, Vsus2, iii7, IVsus4 | I9, IV9, vi9, Vsus4 |
| `drama` | I, vi, IV, iii | vii, V, ii, IV7 | I7, vi7, V7, ii7 |

(Row 4 "9" chords are five-note stacks: 1-3-5-7-9 inside the scale.)

Row 1 holds buttons: `Inv-`, `Inv+`, `Oct-`, `Oct+` (left), `Strum`, `Arp`, `BassDrop` (right, last pad unused).

### Hot changes

Changing `root`, `scale`, `chordset`, voicing, `inv_cycle`, `octave`, bass or `bass_drop` while pads are held **revoices in place**: notes shared by the old and new chord keep sounding, only the changed ones get note-off / note-on. Switching `layout` or Perform mode releases and restarts everything cleanly. Stop (0xFC), CC123, CC120 and `panic` release every note.

## Screen

The module does not draw the screen: it exposes `status_text` and the host (Movy) displays it. It shows the chord name (e.g. `Cm7 /1`) when a key is pressed and `Name: value` when a knob is turned.

![Status texts](docs/img/status-screen.png)

*The images in this repository are illustrations generated from code, not captures of the device.*

## Tempo

Arp and Pattern use the tempo of the incoming MIDI clock (0xF8, 24 PPQN, averaged per beat) if the host forwards it; otherwise the `bpm` parameter.

## Installation

    make arm        # produces build/chordgen-module.tar.gz
    tar -xzf build/chordgen-module.tar.gz
    scp -r chordgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/

Then load ChordGen as MIDI FX 1 of a Movy track.

## Two packages from one source

`make arm` builds the same `src/chordgen.c` into two packages, with module.json files generated by `scripts/gen-module-json.py --target movy|schwung` from a single parameter list:

* `build/movy/` (id `chordgen`, `build/chordgen-module.tar.gz`): for Movy, with `pad_layout` and `pad_leds`.
* `build/schwung/` (id `chordgen-schwung`, name "ChordGen (Schwung)", `build/chordgen-schwung-module.tar.gz`): for plain Schwung, no Movy required. Same `dsp.so`, knobs and pages, but without `pad_layout` and `pad_leds` (`status_text` is kept).

## Module API limits

* The host does not expose scale/root or tempo to MIDI FX: scale and root are module parameters (and only colour LEDs).
* Detune: a MIDI FX can only send channel pitch bend (which moves all notes) and has no per-voice channels, so `detune` is stored but emits nothing.
* Stuck notes: every note-on is counted per (channel, note). Note-offs are sent on pad release, on mode/chord/voicing change, on MIDI stop (0xFC), CC123/CC120 and the `panic` parameter. `destroy_instance` has no output buffer, so when the module is unloaded the host must send all-notes-off.
* At most 16 messages per call; the rest wait in a 1024-event queue.

## Move buttons (Movy package, all layouts)

The Movy package owns the Move's step buttons and the Left/Right arrows while a ChordGen track is selected, so these work in every layout (escala, piano, harmonizer, chordset) without using pads:

| Button | Action | LED |
|---|---|---|
| Step 1 | Strum on/off | green when active, grey otherwise |
| Step 2 | Arp on/off (replaces Strum) | green when active, grey otherwise |
| Step 3 | Bass drop (cycles 0-2) | purple when on, grey otherwise |
| Step 4 | Inversion cycle (0-3) | yellow when above 0 |
| Left / Right arrows | `octave` -1 / +1 (-3..3, revoices held notes, status "Octave: N") | - |

Steps 5-16 do nothing while ChordGen owns the step row. The Up/Down buttons are not forwarded to modules by the Movy ui (it only exposes step buttons and the Left/Right arrows), so the arrows are used instead. The Schwung package does not declare these params; use the `octave` parameter there.

Implementation: `step_press`, `step_up`, `step_leds`, `step_bank` params (declared as `step_buttons_param`, `step_up_param`, `step_leds_param`, `step_bank_param` in the Movy `ui_hierarchy`).

## Build and test

    make test                            # host build + test/smoke.c
    make arm                             # cross-compile for the Move
    python3 scripts/gen-module-json.py --target movy -o module.json   # regenerates module.json (or --target schwung)

Current version: 0.7.0 (v0.7.0 added step-button toggles and Left/Right-arrow octave in every layout; v0.6.1 moved the layout to K1 as PRF and Perform to page 2 as PERF; v0.6 added the Harmonizer and Chordset layouts and the `chordset` parameter; the Escala layout's left side is now a chromatic piano keyboard; v0.4 added the `layout` parameter; v0.3 = Escala layout, v0.2 = Piano layout).

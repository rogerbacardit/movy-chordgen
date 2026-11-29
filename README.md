# ChordGen

**Illustrated manual: https://rogerbacardit.github.io/movy-chordgen/**

**MIDI FX** module for [Movy](https://github.com/rogerbacardit/movy-brain) on the Ableton Move (Schwung). It is a chord engine with two pad layouts (parameter `layout`): **Escala** (chromatic piano keyboard on the left, chord buttons and toggles on the right) and **Piano** (chromatic keyboard with quality and extension buttons). In both layouts the knobs control voicing, perform mode (strum, slop, arp, pattern), bass and FX CCs.

The module id, the folder and the `dsp.so` are still `chordgen`, so existing installs (`modules/midi_fx/chordgen`) keep working.

![ChordGen on the Ableton Move, Escala layout](docs/img/layout-escala.png)

*Top view of the Move with the Escala layout: the pads and the 8 encoders are all ChordGen uses; the other controls (grey) are not read. Generated illustration, proportions taken from Ableton's product photo.*

## Requirements

* Ableton Move with Schwung and Movy.
* Movy with **`ui-module-leds-v14.js`** (branch `module-leds`, commit `22279ed1`), which lets `midi_fx1` control the pads and their LEDs. Without that version the module still sounds the same but has no lit pads and no status text.
* To build: `make` and a C compiler; for ARM, `aarch64-linux-gnu-gcc` or Docker.

## Pads

4 rows x 8 columns (row 1 = bottom), two 4x4 halves. MIDI notes run from 36 (bottom left) to 67.

### Layouts: the `layout` parameter

The `layout` menu parameter chooses what each pad does. It is not on any knob: K1-K8 are the same in both layouts.

| `layout` | Arrangement | History |
|----------|-------------|---------|
| `escala` (default) | chromatic piano keyboard + 12 chord pads | chord pads from ChordGen v0.3, keyboard from v0.5 |
| `piano` | piano keyboard + quality and extension buttons | the ChordGen v0.2 one |

Both layouts use the same engine: voicing (K1), Perform modes (K2-K4), bass (K5), Bass Drop, `vel_tilt` and FX work the same. Switching layout releases every sounding note, forgets held buttons, and the pad LEDs switch to the new layout's colours.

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

The Strum and Arp pads set the Perform mode (K2): they light up while that mode is active, and pressing them again returns to Off. Changing chord, voicing or bass while keys are held **revoices in place** (shared notes keep sounding).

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

LED colours: keys light grey and white when pressed (black keys light up the same as white ones); Dim pink, Min blue, Maj yellow, Sus lime, Aug orange; extensions cyan; all brighter while held. Inv-/Inv+ light up if the inversion is not 0, Oct-/Oct+ light purple if the octave is not 0, and Strum is green when active.

## Knobs

![Knob map](docs/img/knob-map.png)

| Knob | Parameter | Values |
|------|-----------|--------|
| K1 | voicing | root, inv1, inv2, open, drop2, spread |
| K2 | mode | off (block), strum, slop (random offsets 0-20 ms, +-12 velocity), arp (ascending), pattern (fixed 8-step rhythm: x.xx.xx.) |
| K3 | rate | 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T (Arp/Pattern) |
| K4 | ctx | Strum/Slop: 5-150 ms delay between notes; Arp/Pattern: gate 5-100% |
| K5 | bass | off, unison (pressed root at its own pitch), -1 oct, -2 oct (extra voice) |
| K6 | fx_type | reverb CC91, chorus CC93, delay CC94, phaser CC95, drive CC77 |
| K7 | fx_amount | 0-100% to CC 0-127, smoothed, max 30 CC/s; the previous type returns to 0 |
| K8 | detune | 0-25 cents. **Parameter only, not implemented** (see limits) |

Menu-only parameters: `octave` (-3..3), `root` (C..B), `scale` (major, minor, dorian, mixolydian, harm minor), `bpm` (40-240, used when there is no MIDI clock), `inv_cycle`, `vel_tilt`, `bass_drop`, `layout` (escala, piano). `root` and `scale` only affect the Escala layout's left-pad LED colours.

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

## Module API limits

* The host does not expose scale/root or tempo to MIDI FX: scale and root are module parameters (and only colour LEDs).
* Detune: a MIDI FX can only send channel pitch bend (which moves all notes) and has no per-voice channels, so K8 is stored but emits nothing.
* Stuck notes: every note-on is counted per (channel, note). Note-offs are sent on pad release, on mode/chord/voicing change, on MIDI stop (0xFC), CC123/CC120 and the `panic` parameter. `destroy_instance` has no output buffer, so when the module is unloaded the host must send all-notes-off.
* At most 16 messages per call; the rest wait in a 1024-event queue.

## Build and test

    make test                            # host build + test/smoke.c
    make arm                             # cross-compile for the Move
    python3 scripts/gen-module-json.py   # regenerates module.json

Current version: 0.5.0 (the Escala layout's left side is now a chromatic piano keyboard; v0.4 added the `layout` parameter; v0.3 = Escala layout, v0.2 = Piano layout).

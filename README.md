# ChordGen

**Illustrated page: https://rogerbacardit.github.io/movy-chordgen/**

Chord engine **MIDI FX** for [Movy](https://github.com/rogerbacardit/movy-brain) on the Ableton Move. Play full chords from one pad, with five pad layouts, strum / arp / harp, bass voices, and USB MIDI out to Ableton Live.

## Layouts

The last column is always Strum, Arp, Mode and Hold. The Mode pad steps through off, strum, slop, arp, pattern and harp (it lights for slop, pattern and harp). Bass Drop is now a menu parameter.

**SCL: Scale.** Chromatic keyboard on the left, chord pads on the right.

<img src="docs/img/layout-escala.png">

**KEY: Piano.** Piano keys plus quality and extension buttons.

<img src="docs/img/layout-piano.png">

**HAR: Harmonizer.** Every pad is a chord of the scale: triad, seventh, sus2, sus4.

<img src="docs/img/layout-harmonizer.png">

**CHO: Chord set.** 12 ready-made chords per bank (plus 4 extras on the bottom row), repeated an octave up.

<img src="docs/img/layout-chordset-pop.png">

**OCR: Orchid-style.** Same piano keys and last column as KEY, but only 8 buttons on top: Dim / Min / Maj / Sus (row 4) and 6 / m7 / M7 / 9 (row 3), the first four pads of each row. Hold a type and extensions, press a key. The block of four pads in rows 4 and 3, columns 6 and 7, picks the inversion directly: Normal and Inv 1 on the top row, Inv 2 and Inv 3 below (the lit one is the current inversion). CHO has the same four pads. In SCL the three free black-key spots (row 4 columns 3 and 4, row 2 column 3) are Inv 1, 2 and 3; press the lit one again to go back to Normal.

<img src="docs/img/layout-ocr.png">

| Hold | Chord |
|---|---|
| Maj + M7 | maj7 |
| Min + m7 | m7 |
| Min + M7 | mMaj7 |
| Sus + m7 | 7sus4 |
| Dim + m7 | dim7 |
| Maj + m7 | dominant 7 |

An extension alone plays as Maj. The screen shows the triad plus the extensions you hold (`Cm m7`, `C M7+9`); three extensions read `JAZZ`, four read `WTF`.

**Secret chords:** hold two types together.

| Hold | Chord |
|---|---|
| Sus + Maj | sus2 + sus4 together |
| Dim + Min | half-diminished |
| Maj + Min | hybrid (minor and major third) |
| Dim + Sus | altered, with 11th and 13th |

Extensions still stack on top of a secret chord. Other pairs, or three types, play the highest-priority type only.

## Pad colors

A pad is brighter when it is active or sounding, and dimmer at rest. A sounding chord or key pad is white.

- **All layouts:** the last column (Strum, Arp, Mode, Hold, top to bottom) is always red: bright when the function is on, dark when off.
- **SCL:** on the left, the root note is royal blue, notes in the scale are light grey and notes outside it are dark grey. Chord pads on the right are colored in groups of four (yellow, cyan, pink when pressed, dimmer tones at rest).
- **KEY:** piano keys are light grey (black keys are lit too). Quality buttons dim, min, maj, sus, aug are pink, blue, yellow, lime, orange while held and dark tones at rest. Extension buttons are cyan while held and teal at rest. Inversion -/+ pads are bright yellow when that direction does something, off otherwise.
- **OCR:** same colors as KEY for the keys, the four types and the extensions; unused pads are off.
- **HAR:** column = degree I to VII, row = chord type (bottom to top: triad, seventh, sus2, sus4). Each chord type has its own color at rest. The tonic (degree I) triad and seventh are royal blue.
- **CHO:** same colors per chord type as HAR, but each pad is a slot of the selected chord set.

## Screens

Select ChordGen as MIDI FX on a Movy track, press the jog to enter it, turn the jog to switch page.

| Page 1 | Page 2 |
|---|---|
| <img src="docs/img/screens/page1.png" width="380"> | <img src="docs/img/screens/page2-usb.png" width="380"> |

### Page 1

| Knob | Name | What it does |
|---|---|---|
| LAY | Layout | What the pads do: SCL, KEY, HAR, CHO, OCR |
| SCL | Scale | MAJ, MIN, DOR, MIX, HMIN. Drives the chords in HAR and CHO |
| SET | Chord set | Bank of 12 chords for CHO: pop, jazz, ambient, drama |
| VOI | Voicing | root, inv1, inv2, open, drop2, spread |
| PERF | Perform | off, strum, slop, arp, pattern, harp |
| RATE | Rate | 1/4 to 1/32T, for arp, pattern and harp |
| MOD | Modifier | Edits the last pressed of Strum (time), Arp (gate), Bass Drop or Inversion |
| TILT | Velocity tilt | -50 to +50: louder top notes (positive) or louder bottom notes (negative) |

### Page 2

| Control | Name | What it does |
|---|---|---|
| BASS | Bass | Adds a bass note: off, unison, -1 oct, -2 oct |
| BD | Bass drop | Drops the root of the chord by 0, 1 or 2 octaves |
| HOLD | Hold | The chord keeps sounding after you release the pad |
| OCT | Octave | -3 to +3. Also the + and - buttons |
| USB | USB out | On: every note ChordGen generates is also sent to your computer. Default off |
| UCH | USB channel | auto keeps the track's channel, or force 1 to 16 |
| BPM | Tempo | 40 to 240. Used by arp and pattern when no MIDI clock arrives |

The root note is on the step buttons 1 to 12. Inversion is on the < and > buttons.

## How it plays

Real output of the engine for one Cmaj7 pad at 120 BPM, drawn as a clip in Live. Each column is one setting.

### Perform modes

**Strum: notes start one after another (MOD = time between notes)**

<img src="docs/img/sim/strum.png">

**Slop: random offset of up to 20 ms on every note**

<img src="docs/img/sim/slop.png">

**Arp: one note at a time, RATE 1/4 to 1/32T**

<img src="docs/img/sim/arp.png">

**Pattern: the whole chord on a fixed rhythm with rests**

<img src="docs/img/sim/pattern.png">

**Harp: up through the chord and back down**

<img src="docs/img/sim/harp.png">

### Voicing, octave and bass

**VOI: arrangement of the chord notes**

<img src="docs/img/sim/voicing.png">

**< and > buttons: inversion 0 to 3**

<img src="docs/img/sim/inversion.png">

**+ and - buttons: octave -3 to +3**

<img src="docs/img/sim/octave.png">

**BASS: an extra bass note**

<img src="docs/img/sim/bass.png">

**BD: drops the root of the chord**

<img src="docs/img/sim/bass-drop.png">

## Record in Ableton Live

Movy plays its own sounds, so Live does not see your pads. ChordGen can send the notes it generates to Live over USB-C.

1. On the Move, open ChordGen page 2 and set **USB** to on. Choose **UCH**: auto keeps the track's channel, or pick 1 to 16.
2. In Live, open Preferences, Link/Tempo/MIDI, and turn **Track** on for `Ableton Move (External Port)` in Input Ports.
3. Create a MIDI track. Set MIDI From to `Ableton Move (External Port)`, pick the channel, arm it, and set Monitor to In.
4. Press record and play chords on the Move.

For a track without ChordGen, use the separate **USB Out** MIDI FX (module `usbout`) (same USB and channel controls). A track has one MIDI FX slot, so use one or the other.

## Install

    make arm
    tar -xzf build/chordgen-module.tar.gz
    scp -r chordgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/

Then load ChordGen as MIDI FX on a Movy track. Needs Movy with `ui-module-leds-v14`. A plain Schwung package (`chordgen-schwung`, no pad layout) is built from the same source: `make test` builds both.

Current version: 0.20.0 (idle safety net: once ChordGen has been silent for 0.4 s it sends All Notes Off on the channels it used, so a note-off lost downstream can no longer hang until a reboot). Full history of the module is in git.

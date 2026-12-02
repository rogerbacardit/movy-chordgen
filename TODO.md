# TODO

- [x] **Octave +/- with the Move's own buttons in every layout.** Today Oct-/Oct+ are pads and only exist in some layouts. Use the Move's Up/Down (octave) buttons instead: Movy ui forwards them to `midi_fx1` (CC) while ChordGen owns the pads; the engine maps them to `octave` (-3..3) + `revoice_held` + status text. Schwung package: same CC if the host passes it, else keep the `octave` knob/menu param.
- [x] **Strum / Arp / Bass / Drop available in every layout** (harmonizer and chordset have no free pads for them). Candidates: the first 4 step buttons below the pads (LEDs show state), or Shift + pad, or the 4 buttons right of the pads. Engine side is already there (`R_STRUM`, `R_ARP`, `R_BDROP`, bass); only the input mapping and LEDs are new.
- Both items go in the shared engine and need `make test` for both packages (see `chordgen-dos-paquetes`).

- Done in 0.7.0 (Movy package only): steps 1-4 = Strum/Arp/BassDrop/Inv, Left/Right arrows = octave (Up/Down are not forwarded by the Movy ui).

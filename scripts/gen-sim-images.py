#!/usr/bin/env python3
"""Piano-roll style images (Ableton clip look) of what ChordGen plays, from the real engine.
Output: docs/img/sim/<name>.png"""
import os, sys
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sim import run
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "img", "sim"); os.makedirs(OUT, exist_ok=True)
S = 2
BG = (237, 77, 68); LINE = (200, 56, 51); BAR = (14, 8, 8); TXT = (70, 18, 16)
FONT = "/System/Library/Fonts/Supplemental/Arial.ttf"; FB = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
def f(sz, b=False): return ImageFont.truetype(FB if b else FONT, sz * S)
NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
RATES = ["1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"]

def render(name, title, cells, window, semitone=False, W=1840, H=320):
    """cells = [(label, notes)]; notes = [(pitch, t_on, t_off, vel)]; window = seconds shown per cell."""
    im = Image.new("RGB", (W * S, H * S), BG); d = ImageDraw.Draw(im)
    TB, LB = 34, 30                                           # title bar, label bar
    d.line([0, TB * S, W * S, TB * S], fill=LINE, width=2 * S)
    d.text((10 * S, TB / 2 * S), title, font=f(17), fill=TXT, anchor="lm")
    n = len(cells); cw = W / n
    allp = sorted({p for _, ns in cells for p, *_ in ns}, reverse=True)
    if semitone: lo, hi = min(allp), max(allp); rows = list(range(hi, lo - 1, -1))
    else: rows = allp
    top, bot = TB + 12, H - LB - 8; rh = (bot - top) / len(rows)
    for k, (label, ns) in enumerate(cells):
        x0 = k * cw
        beat = 0.5                                              # 120 BPM
        t = 0.0
        while t < window:                                       # beat lines
            x = (x0 + t / window * cw) * S; d.line([x, (TB + 1) * S, x, (H - LB) * S], fill=LINE, width=S); t += beat
        if k: d.line([x0 * S, (TB + 1) * S, x0 * S, H * S], fill=LINE, width=2 * S)
        for p, a, b, v in ns:
            r = rows.index(p); y = top + r * rh
            bh = max(rh - 2, 7) if semitone else min(rh * 0.5, 26)
            yy = y + (rh - bh) / 2
            xa = x0 + a / window * cw; xb = x0 + min(b, window) / window * cw
            d.rectangle([xa * S, yy * S, max(xb, xa + 2.5) * S, (yy + bh) * S], fill=BAR)
        d.text(((x0 + cw / 2) * S, (H - LB / 2) * S), label, font=f(15, True), fill=TXT, anchor="mm")
    d.line([0, (H - LB) * S, W * S, (H - LB) * S], fill=LINE, width=S)
    d.rectangle([0, 0, W * S - 1, H * S - 1], outline=LINE, width=2 * S)
    im.resize((W, H), Image.LANCZOS).save(os.path.join(OUT, name + ".png")); print(name)

def timed(name, title, mode, extra=None, vary="rate", values=None, hold=1.0, window=1.0, labels=None):
    cells = []
    for i, v in enumerate(values):
        ns = run({"mode": mode, **(extra or {}), vary: v}, hold=hold, total=window + 0.05)
        cells.append((labels[i], ns))
    render(name, title, cells, window)

def pitched(name, title, key, values, labels, extra=None, hold=0.9, H=420):
    cells = [(labels[i], run({**(extra or {}), key: v}, hold=hold, total=1.0)) for i, v in enumerate(values)]
    render(name, title, cells, 1.0, semitone=True, H=H)

only = set(sys.argv[1:])
def want(n): return not only or n in only
if want("arp"): timed("arp", "ARP   rate 1/4 > 1/32T", 3, values=range(7), labels=RATES)
if want("pattern"): timed("pattern", "PATTERN   rate 1/4 > 1/32T", 4, values=range(7), labels=RATES, window=1.0)
if want("harp"): timed("harp", "HARP   rate 1/4 > 1/32T", 5, values=range(7), labels=RATES, window=1.0)
if want("strum"):
    vals = [0, 10, 25, 40, 70, 100]
    cells = []
    for v in vals:
        ns = run({"mode": 1, "ctx": v}, hold=0.6, total=0.65)
        gap = (ns[1][1] - ns[0][1]) * 1000 if len(ns) > 1 else 0
        cells.append(("%d ms" % round(gap), ns))
    render("strum", "STRUM   time between notes (MOD)", cells, 0.65)
if want("slop"):
    cells = []
    for k in range(6):
        ns = run({"mode": 2}, presses=[(0.0, 0.25)] * 1, hold=0.25, total=0.3)
        cells.append(("press %d" % (k + 1), ns))
    # a single instance with several presses gives different random offsets each time
    allns = run({"mode": 2}, presses=[(k * 0.3, k * 0.3 + 0.25) for k in range(6)], total=1.85)
    cells = [("press %d" % (k + 1), [(p, a - k * 0.3, b - k * 0.3, v) for p, a, b, v in allns if k * 0.3 - 0.001 <= a < k * 0.3 + 0.299]) for k in range(6)]
    render("slop", "SLOP   0-20 ms random offsets, each press different", cells, 0.3)
if want("voicing"): pitched("voicing", "VOICING", "voicing", range(6), ["root", "inv1", "inv2", "open", "drop2", "spread"])
if want("inversion"): pitched("inversion", "INVERSION   < >", "inv_cycle", range(4), ["inv 0", "inv 1", "inv 2", "inv 3"])
if want("octave"): pitched("octave", "OCTAVE   + / -", "octave", range(-3, 4), ["-3", "-2", "-1", "0", "+1", "+2", "+3"], H=640)
if want("bass"): pitched("bass", "BASS", "bass", range(4), ["off", "unison", "-1 oct", "-2 oct"])
if want("bass-drop"): pitched("bass-drop", "BASS DROP", "bass_drop", range(3), ["0", "1 octave", "2 octaves"])

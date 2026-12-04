#!/usr/bin/env python3
"""Grab one frame of the Move display (SSE stream) and save it as an upscaled PNG.
usage: capture-screen.py <name>   -> docs/img/screens/<name>.png  (128x64 mono, 6x, white on black)"""
import base64, json, os, sys, urllib.request
from PIL import Image
name = sys.argv[1]
req = urllib.request.urlopen("http://move.local:7700/stream-auto?v=2", timeout=5)
for line in req:
    if line.startswith(b"data:"):
        j = json.loads(line[5:]); break
raw = base64.b64decode(j["data"]); w, h = j["width"], j["height"]
im = Image.new("RGB", (w, h), (0, 0, 0))
for p in range(h // 8):
    for x in range(w):
        b = raw[p * w + x]
        for bit in range(8):
            if b >> bit & 1: im.putpixel((x, p * 8 + bit), (255, 255, 255))
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "img", "screens", name + ".png")
im.resize((w * 6, h * 6), Image.NEAREST).save(out); print(out)

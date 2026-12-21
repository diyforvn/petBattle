#!/usr/bin/env python3
"""Đội G: đóng gói asset cho board -> firmware/assets.bin (flash partition 'assets', mmap).
Định dạng (little-endian):
  header : magic 'LTAS' | u16 ver=1 | u16 count | u32 data_off
  entry  : char name[28] | u32 off | u32 size | u16 w | u16 h | u8 fmt | u8 pad[3]   (44 byte)
  fmt 0 = I8 (LVGL: 256 x BGRA palette + w*h chỉ số)   fmt 1 = RGB565 (w*h*2)
"""
import os, struct, sys
from PIL import Image
ROOT = os.path.join(os.path.dirname(__file__), '..')
OUT = os.path.join(ROOT, 'art', 'out')

def i8(im):
    im = im.convert('RGBA'); px = im.load(); w, h = im.size
    pal = {(0, 0, 0, 0): 0}; idx = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            if c[3] < 128: c = (0, 0, 0, 0)
            if c not in pal:
                if len(pal) >= 256: raise SystemExit('quá 256 màu')
                pal[c] = len(pal)
            idx[y * w + x] = pal[c]
    pb = bytearray(1024)
    for c, i in pal.items(): pb[i * 4:i * 4 + 4] = bytes((c[2], c[1], c[0], c[3]))
    return bytes(pb) + bytes(idx), w, h, len(pal)

def rgb565(im):
    im = im.convert('RGB'); w, h = im.size; out = bytearray()
    for r, g, b in im.getdata(): out += struct.pack('<H', ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    return bytes(out), w, h

items = []   # (name, fmt, data, w, h)
for f in sorted(os.listdir(OUT + '/sprites')):
    d, w, h, nc = i8(Image.open(f'{OUT}/sprites/{f}')); items.append((f[:-4], 0, d, w, h))
for f in ['dawn', 'day', 'dusk', 'evening', 'night', 'arena']:
    d, w, h = rgb565(Image.open(f'{OUT}/bg/{f}.png')); items.append(('bg_' + f, 1, d, w, h))
for f in sorted(os.listdir(OUT + '/icons')):
    d, w, h, nc = i8(Image.open(f'{OUT}/icons/{f}')); items.append(('icon_' + f[:-4], 0, d, w, h))
HDR, ENT = 12, 44
data_off = HDR + ENT * len(items); blob = bytearray(); table = bytearray()
for name, fmt, d, w, h in items:
    nb = name.encode()[:27].ljust(28, b'\0'); table += nb + struct.pack('<IIHHB3x', data_off + len(blob), len(d), w, h, fmt); blob += d + b'\0' * (-len(d) % 4)
out = b'LTAS' + struct.pack('<HHI', 1, len(items), data_off) + bytes(table) + bytes(blob)
os.makedirs(ROOT + '/firmware', exist_ok=True)
open(ROOT + '/firmware/assets.bin', 'wb').write(out)
print(f'assets.bin: {len(items)} mục, {len(out)/1024:.0f} KB')

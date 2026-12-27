#!/usr/bin/env python3
"""Đóng gói asset cho board -> assets.bin (flash partition 'assets', mmap).
Định dạng (little-endian):
  header : magic 'LTAS' | u16 ver=1 | u16 count | u32 data_off
  entry  : char name[28] | u32 off | u32 size | u16 w | u16 h | u8 fmt | u8 pad[3]   (44 byte)
  fmt 0 = I8 (LVGL: 256 x BGRA palette + w*h chỉ số; index 0 = trong suốt)
  fmt 1 = RGB565 (w*h*2)

Tối ưu:
- Tự động lượng tử hóa sprite có > 255 màu về <= 255 màu (giữ alpha index 0).
- Sắp xếp bảng entry theo tên để firmware tìm kiếm nhị phân O(log N).
"""
import os, struct
from PIL import Image

ROOT = os.path.join(os.path.dirname(__file__), '..')
OUT = os.path.join(ROOT, 'art', 'out')
DEST = os.path.join(ROOT, 'assets.bin')

def i8(im):
    im = im.convert('RGBA')
    w, h = im.size
    px = list(im.getdata())
    # Gom màu không trong suốt
    opaque = {(r, g, b, 255) for (r, g, b, a) in px if a >= 128}
    if len(opaque) > 255:
        # Lượng tử hóa màu RGB về tối đa 255 màu (giữ nền trong suốt ở index 0)
        rgb = im.convert('RGB')
        q = rgb.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        qpal = q.getpalette() or []
        qpx = list(q.getdata())
        pal = {(0, 0, 0, 0): 0}
        idx = bytearray(w * h)
        for k, (r, g, b, a) in enumerate(px):
            if a < 128:
                idx[k] = 0
                continue
            qi = qpx[k]
            c = (qpal[qi * 3], qpal[qi * 3 + 1], qpal[qi * 3 + 2], 255)
            if c not in pal:
                if len(pal) >= 256:
                    # hiếm khi xảy ra: fallback về màu gần nhất đã có
                    idx[k] = 1
                    continue
                pal[c] = len(pal)
            idx[k] = pal[c]
    else:
        pal = {(0, 0, 0, 0): 0}
        idx = bytearray(w * h)
        for k, (r, g, b, a) in enumerate(px):
            c = (0, 0, 0, 0) if a < 128 else (r, g, b, 255)
            if c not in pal:
                pal[c] = len(pal)
            idx[k] = pal[c]
    pb = bytearray(1024)
    for c, i in pal.items():
        pb[i * 4:i * 4 + 4] = bytes((c[2], c[1], c[0], c[3]))
    return bytes(pb) + bytes(idx), w, h, len(pal)

def rgb565(im):
    im = im.convert('RGB')
    w, h = im.size
    out = bytearray()
    for r, g, b in im.getdata():
        out += struct.pack('<H', ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    return bytes(out), w, h

items = []   # (name, fmt, data, w, h)
for f in sorted(os.listdir(OUT + '/sprites')):
    if not f.endswith('.png'): continue
    d, w, h, _ = i8(Image.open(f'{OUT}/sprites/{f}'))
    items.append((f[:-4], 0, d, w, h))
for f in ['dawn', 'day', 'dusk', 'evening', 'night', 'arena']:
    d, w, h = rgb565(Image.open(f'{OUT}/bg/{f}.png'))
    items.append(('bg_' + f, 1, d, w, h))
for f in sorted(os.listdir(OUT + '/icons')):
    if not f.endswith('.png'): continue
    d, w, h, _ = i8(Image.open(f'{OUT}/icons/{f}'))
    items.append(('icon_' + f[:-4], 0, d, w, h))

# Sắp xếp tăng dần theo tên để firmware binary search O(log N)
items.sort(key=lambda x: x[0].encode('ascii'))

HDR, ENT = 12, 44
data_off = HDR + ENT * len(items)
blob = bytearray()
table = bytearray()
for name, fmt, d, w, h in items:
    nb = name.encode('ascii')[:27].ljust(28, b'\0')
    table += nb + struct.pack('<IIHHB3x', data_off + len(blob), len(d), w, h, fmt)
    blob += d + b'\0' * (-len(d) % 4)

out = b'LTAS' + struct.pack('<HHI', 1, len(items), data_off) + bytes(table) + bytes(blob)
with open(DEST, 'wb') as fp:
    fp.write(out)
print(f'assets.bin: {len(items)} mục, {len(out)/1024:.0f} KB ({len(out)/1024/1024:.2f} MB) -> {DEST}')

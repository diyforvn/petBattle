'''Thư viện vẽ pixel art: mask hình học + đổ bóng tự động + viền. Dùng chung cho thú, trứng, nền.'''
import math
import numpy as np
from PIL import Image, ImageDraw

def hexc(h):
    h = h.lstrip('#'); return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), 255)

class Canvas:
    def __init__(self, w=64, h=64):
        self.w, self.h = w, h
        self.a = np.zeros((h, w, 4), np.uint8)
    def px(self, x, y, col):
        x, y = int(x), int(y)
        if 0 <= x < self.w and 0 <= y < self.h: self.a[y, x] = col
    def pxs(self, pts, col):
        for x, y in pts: self.px(x, y, col)
    def fill(self, mask, col): self.a[mask] = col
    def image(self): return Image.fromarray(self.a, 'RGBA')

def _mask(w, h, fn):
    im = Image.new('L', (w, h), 0); fn(ImageDraw.Draw(im)); return np.array(im) > 0

def ell(cx, cy, rx, ry, rot=0, w=64, h=64):
    if rot == 0:
        return _mask(w, h, lambda d: d.ellipse([cx - rx + 0.5, cy - ry + 0.5, cx + rx - 0.5, cy + ry - 0.5], fill=255))
    pts = []
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    for i in range(64):
        t = i / 64 * 2 * math.pi; x, y = rx * math.cos(t), ry * math.sin(t)
        pts.append((cx + x * c - y * s, cy + x * s + y * c))
    return _mask(w, h, lambda d: d.polygon(pts, fill=255))

def poly(pts, w=64, h=64): return _mask(w, h, lambda d: d.polygon([(x, y) for x, y in pts], fill=255))

def cap(p0, p1, w0, w1, w=64, h=64):
    (x0, y0), (x1, y1) = p0, p1
    dx, dy = x1 - x0, y1 - y0; L = math.hypot(dx, dy) or 1
    nx, ny = -dy / L, dx / L
    quad = poly([(x0 + nx * w0 / 2, y0 + ny * w0 / 2), (x1 + nx * w1 / 2, y1 + ny * w1 / 2),
                 (x1 - nx * w1 / 2, y1 - ny * w1 / 2), (x0 - nx * w0 / 2, y0 - ny * w0 / 2)], w, h)
    return quad | ell(x0, y0, w0 / 2, w0 / 2, 0, w, h) | ell(x1, y1, w1 / 2, w1 / 2, 0, w, h)

def shift(m, dx, dy):
    out = np.zeros_like(m)
    H, W = m.shape
    ys, yd = (slice(0, H - dy), slice(dy, H)) if dy >= 0 else (slice(-dy, H), slice(0, H + dy))
    xs, xd = (slice(0, W - dx), slice(dx, W)) if dx >= 0 else (slice(-dx, W), slice(0, W + dx))
    out[yd, xd] = m[ys, xs]; return out

def dilate(m):
    return m | shift(m, 1, 0) | shift(m, -1, 0) | shift(m, 0, 1) | shift(m, 0, -1)

def part(c, m, base, light=None, dark=None, line=None, band=2, texture=None):
    '''Vẽ 1 bộ phận: tô màu, dải sáng (trên-trái), dải tối (dưới-phải), viền 1px ngoài (đè lên phần phía sau).'''
    c.fill(m, base)
    if light is not None: c.fill(m & ~shift(m, band, band), light)
    if dark is not None: c.fill(m & ~shift(m, -band, -band), dark)
    if texture is not None: texture(c, m)
    if line is not None: c.fill(dilate(m) & ~m, line)
    return m

class Pal(dict):
    def __init__(self, **k): super().__init__({n: hexc(v) for n, v in k.items()})
    __getattr__ = dict.__getitem__

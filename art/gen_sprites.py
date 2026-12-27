'''Đội F: sinh sprite pixel art 64x64 cho 18 dạng thú + 6 trứng, mọi tư thế. Phong cách thống nhất:
viền 1px đậm theo hệ, 3 mức sáng (sáng/gốc/tối), nguồn sáng trên-trái, mắt chibi có điểm sáng.'''
import json, math, os, sys
import numpy as np
from PIL import Image
from pxl import *

OUT = os.path.join(os.path.dirname(__file__), 'out')
os.makedirs(OUT + '/sprites', exist_ok=True)
EYE = hexc('#241a2e'); WHITE = hexc('#ffffff'); BLUSH = hexc('#ff9aa8'); MOUTH = hexc('#8a2a3a'); TEAR = hexc('#9fdcff')
GY = 58  # mặt đất

P = {
 'fire': Pal(base='#f2672a', light='#ff9d4a', dark='#c2411c', line='#4a1d1a', belly='#ffe9c4', belly_d='#e7c79a', f1='#ff5a1f', f2='#ffb42e', f3='#fff3a0', ear='#ffb98a'),
 'water': Pal(base='#4aa8f0', light='#8fd3ff', dark='#2f6fc0', line='#17325c', belly='#e8f6ff', belly_d='#b9dcf2', fin='#2a63c0', fin_l='#5a8fe6', bub='#d6f2ff', pearl='#ffffff'),
 'wood': Pal(base='#d9a066', light='#f0c48a', dark='#a8723e', line='#3b2410', belly='#fff1d0', belly_d='#e6cfa0', leaf='#5cc95a', leaf_l='#9be07a', leaf_d='#2f8f3f', wood='#8a5a2b', wood_l='#b07a42', flower='#ff8fb8'),
 'electric': Pal(base='#ffd93a', light='#fff08a', dark='#e0a21f', line='#4a3410', belly='#fff2c0', belly_d='#ecd48a', spike='#c98516', spike_l='#e9ae2e', spark='#9fe8ff', spark_w='#ffffff', cheek='#ff8a3a'),
 'earth': Pal(base='#a37a4a', light='#c9a066', dark='#7b5532', line='#33210f', belly='#e3cfa4', belly_d='#c4aa7a', cr='#7ee0c8', cr_l='#c9fff0', cr_d='#3fa890', claw='#f4ead0'),
 'wind': Pal(base='#9be0d8', light='#d5fff8', dark='#5fb3ab', line='#1d4b52', belly='#ffffff', belly_d='#d3ece9', beak='#ffb23f', beak_d='#d98414', wing='#6aa5ff', wing_l='#a3c7ff', wing_d='#3f6fcf', tip='#ffffff'),
}

def flame(c, x, y, s, t, p, big=True):
    sw = 1 if t else -1
    pts = [(x - s, y), (x - s * 0.7, y - s * 1.1), (x - s * 0.2 + sw, y - s * 1.6), (x + sw * 1.5, y - s * 2.5), (x + s * 0.4 + sw, y - s * 1.6), (x + s * 0.8, y - s * 1.0), (x + s, y)]
    m = poly(pts); part(c, m, p.f1, None, None, p.line)
    m2 = poly([(x - s * .55, y), (x - s * .3, y - s * .9), (x + sw, y - s * 1.7), (x + s * .35, y - s * .9), (x + s * .55, y)]); c.fill(m2, p.f2)
    m3 = poly([(x - s * .25, y), (x + sw * .5, y - s * .9), (x + s * .25, y)]); c.fill(m3, p.f3)

# ---------------- các dòng thú (nhìn trước, đối xứng; trả về điểm neo khuôn mặt) ----------------
def fox(s, t):
    p = P['fire']; c = Canvas(); r = [13, 14, 15][s]; hy = [26, 25, 24][s]
    # đuôi (phía sau)
    for k, (ex, ey, fx, fy) in enumerate([(54, 36, 56, 31)] + ([(50, 27, 51, 22)] if s >= 1 else []) + ([(58, 44, 61, 40)] if s >= 2 else [])):
        part(c, cap((44, 48), (ex, ey), 7, 4), p.base, p.light, p.dark, p.line)
        flame(c, fx, fy + 3, [3, 4, 4.5][s], t ^ (k & 1), p)
    part(c, ell(32, 46, [11, 12, 13][s], [10, 11, 12][s]), p.base, p.light, p.dark, p.line)             # thân
    for fx in (24, 40): part(c, ell(fx, 56, 5, 3), p.dark, p.base, None, p.line, 1)                      # chân
    part(c, ell(32, 47, 7, 7), p.belly, None, p.belly_d, None, 1)                                          # bụng
    for sx in (-1, 1):                                                                                    # tai
        part(c, poly([(32 + sx * (r - 1), hy - 2), (32 + sx * (r - 3), hy - r - 6), (32 + sx * 4, hy - r + 3)]), p.base, p.light, p.dark, p.line, 1)
        c.fill(poly([(32 + sx * (r - 3), hy - 4), (32 + sx * (r - 4), hy - r - 3), (32 + sx * 7, hy - r + 3)]) , p.ear)
    part(c, ell(32, hy, r, r - 2), p.base, p.light, p.dark, p.line)                                       # đầu
    if s >= 1:                                                                                            # lông má
        for sx in (-1, 1): part(c, poly([(32 + sx * (r - 1), hy + 2), (32 + sx * (r + 4), hy + 6), (32 + sx * (r - 5), hy + 8)]), p.belly, None, p.belly_d, p.line, 1)
    part(c, ell(32, hy + 6, 7, 5), p.belly, None, p.belly_d, None, 1)                                    # mõm
    c.fill(ell(32, hy + 4, 1.6, 1.2), EYE)                                                                # mũi
    if s >= 2: flame(c, 32, hy - r + 4, 4, t, p)                                                          # mào lửa
    elif s == 1: flame(c, 32, hy - r + 1, 3, t, p)
    return c, dict(ex=6.5 + s * .5, ey=hy - 1, my=hy + 7, mx=32, bl=(r - 3, hy + 4))

def otter(s, t):
    p = P['water']; c = Canvas(); hy = [27, 26, 25][s]
    part(c, cap((43, 52), (55, 46 - s * 2), 7, 5), p.base, p.light, p.dark, p.line)                       # đuôi
    if s >= 1: part(c, poly([(52, 44 - s * 2), (60, 36 - s * 2), (58, 48 - s * 2)]), p.fin, p.fin_l, None, p.line, 1)
    if s >= 2: part(c, poly([(48, 40), (53, 30), (55, 42)]), p.fin, p.fin_l, None, p.line, 1)
    part(c, ell(32, 46, [12, 13, 14][s], [10, 11, 11][s]), p.base, p.light, p.dark, p.line)
    for fx in (24, 40): part(c, ell(fx, 56, 5, 3), p.dark, p.base, None, p.line, 1)
    for fx in (21, 43): part(c, ell(fx, 50, 3, 4), p.base, p.light, p.dark, p.line, 1)                   # tay
    part(c, ell(32, 48, 8, 7), p.belly, None, p.belly_d, None, 1)
    if s >= 1: part(c, ell(32, 38, 12, 3), p.fin_l, p.bub, p.fin, p.line, 1)                              # khăn nước
    if s >= 2: part(c, ell(32, 49, 3, 3), p.pearl, p.bub, p.fin_l, p.line, 1)
    for sx in (-1, 1): part(c, ell(32 + sx * 11, hy - 9, 3.5, 3.5), p.base, p.light, p.dark, p.line, 1)   # tai
    if s >= 1:
        for sx in (-1, 1): part(c, poly([(32 + sx * 12, hy - 2), (32 + sx * 19, hy - 7 - s), (32 + sx * 14, hy + 4)]), p.fin, p.fin_l, None, p.line, 1)
    part(c, ell(32, hy, 14, 12), p.base, p.light, p.dark, p.line)
    if s >= 2:
        for k, (dx, h) in enumerate([(-6, 9), (0, 13), (6, 9)]): part(c, poly([(32 + dx - 3, hy - 9), (32 + dx, hy - 9 - h), (32 + dx + 3, hy - 9)]), p.fin, p.fin_l, None, p.line, 1)
    if s == 0:                                                                                            # bong bóng trên đầu
        yb = 11 + t; part(c, ell(37, yb, 5, 5), p.bub, None, None, p.line, 1); c.px(35, yb - 2, WHITE); c.px(36, yb - 2, WHITE); c.px(35, yb - 1, WHITE)
    part(c, ell(32, hy + 6, 7, 5), p.belly, None, p.belly_d, None, 1)
    c.fill(ell(32, hy + 3.5, 2, 1.3), EYE)
    for sx in (-1, 1): c.pxs([(32 + sx * 11, hy + 6), (32 + sx * 12, hy + 5), (32 + sx * 11, hy + 8)], p.dark)  # ria
    return c, dict(ex=7, ey=hy - 1, my=hy + 8, mx=32, bl=(10, hy + 4))

def deer(s, t):
    p = P['wood']; c = Canvas(); hy = [29, 28, 28][s]
    part(c, ell(46, 48, 3, 3), p.belly, None, p.belly_d, p.line, 1)                                      # đuôi bông
    for fx in (26, 38): part(c, cap((fx, 52), (fx, 57), 5, 5), p.dark, p.base, None, p.line, 1)           # chân
    part(c, ell(32, 46, [12, 13, 14][s], [10, 10, 11][s]), p.base, p.light, p.dark, p.line)
    for (sx_, sy_) in [(24, 43), (40, 43), (32, 40)] if s < 2 else [(24, 43), (40, 43), (32, 40), (28, 50), (36, 50)]: c.fill(ell(sx_, sy_, 1.6, 1.6), p.belly)
    # sừng/chồi
    if s == 0:
        part(c, cap((32, hy - 9), (32, hy - 16), 2, 2), p.leaf_d, None, None, p.line, 1)
        for sx in (-1, 1): part(c, ell(32 + sx * 5, hy - 17 + (t if sx > 0 else 0), 5, 2.5, sx * -35), p.leaf, p.leaf_l, p.leaf_d, p.line, 1)
    else:
        n = s
        for sx in (-1, 1):
            part(c, cap((32 + sx * 5, hy - 8), (32 + sx * (9 + 3 * n), hy - 19 - 4 * n), 3, 2), p.wood, p.wood_l, None, p.line, 1)
            part(c, cap((32 + sx * 8, hy - 13), (32 + sx * (15 + 2 * n), hy - 15 - 2 * n), 2, 2), p.wood, p.wood_l, None, p.line, 1)
            for (lx, ly) in [(32 + sx * (9 + 3 * n), hy - 20 - 4 * n), (32 + sx * (15 + 2 * n), hy - 16 - 2 * n)]:
                part(c, ell(lx + sx * 1, ly, 4, 2.6, sx * -40 + t * 6), p.leaf, p.leaf_l, p.leaf_d, p.line, 1)
            if s == 2: c.fill(ell(32 + sx * (15 + 2 * n), hy - 22, 1.6, 1.6), p.flower)
    for sx in (-1, 1): part(c, ell(32 + sx * 12, hy - 5, 6, 3, sx * 30), p.base, p.light, p.dark, p.line, 1); c.fill(ell(32 + sx * 12, hy - 5, 3.5, 1.4, sx * 30), p.belly_d)
    part(c, ell(32, hy, 12, 11), p.base, p.light, p.dark, p.line)
    if s == 2:                                                                                            # cổ áo lá
        for k in range(-3, 4): part(c, poly([(32 + k * 4 - 3, hy + 9), (32 + k * 4, hy + 15 - abs(k)), (32 + k * 4 + 3, hy + 9)]), p.leaf, p.leaf_l, p.leaf_d, p.line, 1)
    part(c, ell(32, hy + 6, 7, 5), p.belly, None, p.belly_d, None, 1)
    c.fill(ell(32, hy + 4.5, 2, 1.4), EYE)
    return c, dict(ex=6.5, ey=hy - 1, my=hy + 8, mx=32, bl=(9, hy + 4))

def hedgehog(s, t):
    p = P['electric']; c = Canvas(); cy = 36
    n = [7, 9, 11][s]; tip = [25, 28, 30][s]
    for i in range(n):                                                                                    # gai quanh phía sau
        a = math.radians(200 + 140 * i / (n - 1)); w = 0.20
        ax, ay = 32 + 13 * math.cos(a), cy + 3 + 13 * math.sin(a)
        tx = 32 + (tip + (3 if i % 2 else 0)) * math.cos(a) * 0.95; ty = cy + 3 + (tip + (3 if i % 2 else 0)) * math.sin(a) * 0.88
        bx, by = -math.sin(a) * 5, math.cos(a) * 5
        part(c, poly([(ax - bx, ay - by), (tx, ty), (ax + bx, ay + by)]), p.spike, p.spike_l, None, p.line, 1)
        if s >= 2 and i % 2 == 0: c.fill(ell(tx, ty, 1.5, 1.5), p.spark_w)
    if s >= 1: part(c, poly([(44, 50), (52, 44), (49, 48), (57, 42), (50, 55), (50, 51)]), p.base, p.light, p.dark, p.line, 1)  # đuôi sét
    part(c, ell(32, 47, [12, 13, 13][s], [10, 11, 11][s]), p.base, p.light, p.dark, p.line)
    for fx in (24, 40): part(c, ell(fx, 56, 5, 3), p.dark, p.base, None, p.line, 1)
    for sx in (-1, 1): part(c, ell(32 + sx * 13, 22, 3.5, 3.5), p.base, p.light, p.dark, p.line, 1); c.fill(ell(32 + sx * 13, 22, 1.8, 1.8), p.belly_d)
    part(c, ell(32, 33, 15, 13), p.base, p.light, p.dark, p.line)
    part(c, ell(32, 36, 11, 8), p.belly, None, p.belly_d, None, 1)                                       # mặt kem
    part(c, ell(32, 49, 7, 6), p.belly, None, p.belly_d, None, 1)
    c.fill(ell(32, 35, 2, 1.4), EYE)
    for sx in (-1, 1):                                                                                    # má điện
        c.fill(ell(32 + sx * 11, 38, 3, 3), p.cheek)
        if s >= 1: c.pxs([(32 + sx * 11, 37), (32 + sx * 11 + sx, 38), (32 + sx * 11, 39)], p.spark_w)
    if s >= 2:                                                                                            # tia điện trên đầu
        c.fill(poly([(30, 21), (34, 14), (33, 19), (37, 17), (31, 25), (32, 21)]), p.spark); c.pxs([(34, 15)], p.spark_w)
    return c, dict(ex=6.5, ey=32, my=39, mx=32, bl=(10, 36))

def pangolin(s, t):
    p = P['earth']; c = Canvas()
    def scales(c_, m):
        ys, xs = np.nonzero(m)
        for y, x in zip(ys, xs):
            row = y // 5; off = 2 if row % 2 else 0
            if y % 5 == 0 or (x + off) % 5 == 0: c_.a[y, x] = p.dark
            elif (y % 5 == 1) and ((x + off) % 5 == 1): c_.a[y, x] = p.light
    part(c, cap((44, 52), (55, 57), 8, 3), p.base, p.light, p.dark, p.line, 2, scales)                   # đuôi
    part(c, ell(32, 44, [14, 15, 16][s], [13, 14, 14][s]), p.base, p.light, p.dark, p.line, 2, scales)   # thân vảy
    if s == 1:                                                                                            # tấm giáp vai
        for sx in (-1, 1): part(c, poly([(32 + sx * 11, 36), (32 + sx * 17, 30), (32 + sx * 19, 40)]), p.light, None, p.dark, p.line, 1)
    if s >= 2:                                                                                            # tinh thể hai bên lưng
        for sx in (-1, 1):
            for (cx_, cy_, h_) in [(32 + sx * 18, 42, 11), (32 + sx * 13, 35, 9)]:
                part(c, poly([(cx_ - 3, cy_ + 4), (cx_ - 2 + sx, cy_ - h_ + 3), (cx_ + sx * 2, cy_ - h_), (cx_ + 2 + sx, cy_ - h_ + 3), (cx_ + 3, cy_ + 4)]), p.cr, p.cr_l, p.cr_d, p.line, 1)
    for fx in (25, 39): part(c, ell(fx, 57, 5, 3), p.dark, p.base, None, p.line, 1)
    part(c, ell(32, 48, 8, 7), p.belly, None, p.belly_d, None, 1)
    for sx in (-1, 1):
        part(c, ell(32 + sx * 17, 48, 4, 5), p.base, p.light, p.dark, p.line, 1)
        c.pxs([(32 + sx * 17 - 1, 53), (32 + sx * 17, 53), (32 + sx * 17 + 1, 53)], p.claw)
    part(c, ell(32, 27, 11, 10), p.belly, p.belly, p.belly_d, p.line)                                   # đầu
    for sx in (-1, 1): part(c, ell(32 + sx * 9, 19, 3, 3), p.base, p.light, p.dark, p.line, 1)
    part(c, ell(32, 33, 5, 5), p.belly_d, p.belly, p.dark, p.line, 1)                                    # mõm dài
    c.fill(ell(32, 36, 1.8, 1.3), EYE)
    return c, dict(ex=6, ey=26, my=39, mx=32, bl=(8, 31))

def bird(s, t):
    p = P['wind']; c = Canvas(); by = 38
    if s >= 2:                                                                                            # đuôi dải gió
        for sx in (-1, 1): part(c, poly([(32 + sx * 6, 50), (32 + sx * 20, 60 + t), (32 + sx * 14, 52), (32 + sx * 24, 55 + t), (32 + sx * 9, 46)]), p.wing, p.wing_l, p.wing_d, p.line, 1)
    for sx in (-1, 1):                                                                                    # cánh
        L = [7, 10, 13][s]; H = [9, 12, 15][s]
        wpts = [(32 + sx * 12, by - 6), (32 + sx * (18 + L), by - 2 + t), (32 + sx * (14 + L), by + 4), (32 + sx * (18 + L - 3), by + 9 + t), (32 + sx * 13, by + 8)]
        if s == 0: part(c, ell(32 + sx * 16, by + 2, 5, 8, sx * 15), p.wing, p.wing_l, p.wing_d, p.line, 1)
        else:
            part(c, poly(wpts), p.wing, p.wing_l, p.wing_d, p.line, 1)
            c.pxs([(32 + sx * (18 + L - 1), by - 1 + t), (32 + sx * (14 + L - 1), by + 4)], p.tip)
    part(c, ell(32, by, 16, 15), p.base, p.light, p.dark, p.line)
    part(c, ell(32, by + 6, 10, 9), p.belly, None, p.belly_d, None, 1)
    for fx in (27, 37):
        c.pxs([(fx, 54), (fx, 55), (fx, 56), (fx - 2, 57), (fx - 1, 57), (fx, 57), (fx + 1, 57), (fx + 2, 57)], p.beak_d)
    # mào lông
    nf = [1, 3, 5][s]
    for k in range(nf):
        o = (k - (nf - 1) / 2); part(c, poly([(32 + o * 3 - 3, by - 13), (32 + o * 4 + (t if k % 2 else 0), by - 14 - [5, 9, 12][s] + abs(o) * 2), (32 + o * 3 + 3, by - 13)]), p.light if s < 2 else p.wing_l, None, p.dark if s < 2 else p.wing, p.line, 1)
    part(c, poly([(29, 32), (35, 32), (32, 38)]), p.beak, None, p.beak_d, p.line, 1)                    # mỏ
    return c, dict(ex=8, ey=28, my=40, mx=32, bl=(11, 33))

DRAW = dict(fire=fox, water=otter, wood=deer, electric=hedgehog, earth=pangolin, wind=bird)

# ---------------- khuôn mặt & tư thế ----------------
def eye(c, x, y, mode, side):
    x, y = int(round(x)), int(round(y))
    if mode == 'open':
        pat = ['.XX.', 'XXXX', 'XXXX', 'XXXX', '.XX.']
        for j, row in enumerate(pat):
            for i, ch in enumerate(row):
                if ch == 'X': c.px(x - 2 + i, y - 2 + j, EYE)
        c.px(x - 1, y - 1, WHITE); c.px(x, y - 1, WHITE)
    elif mode == 'blink': c.pxs([(x - 2 + i, y) for i in range(4)], EYE)
    elif mode == 'happy': c.pxs([(x - 2, y + 1), (x - 1, y), (x, y), (x + 1, y + 1), (x - 2, y + 2), (x + 1, y + 2)][:4], EYE); c.pxs([(x - 2, y + 2), (x + 1, y + 2)], EYE)
    elif mode == 'sleep': c.pxs([(x - 2, y), (x - 1, y + 1), (x, y + 1), (x + 1, y)], EYE)
    elif mode == 'sad':
        eye(c, x, y + 1, 'open', side); c.pxs([(x - 2 * side, y - 4), (x - side, y - 3), (x, y - 3)][:3], EYE)
        if side < 0: c.px(x - 2, y + 4, TEAR); c.px(x - 2, y + 5, TEAR)
    elif mode == 'angry':
        eye(c, x, y + 1, 'open', side); c.pxs([(x - 2 * side - 0, y - 3 + (0 if side > 0 else 0)), (x - side, y - 2), (x, y - 1 - 0), (x + side, y - 1)][:3], EYE)
    elif mode == 'hurt':
        c.pxs([(x - 2, y - 2), (x - 1, y - 1), (x, y), (x + 1, y + 1), (x + 1, y - 2), (x, y - 1), (x - 1, y), (x - 2, y + 1)], EYE)

def mouth(c, x, y, mode):
    x, y = int(x), int(y)
    if mode == 'smile': c.pxs([(x - 2, y), (x - 1, y + 1), (x, y + 1), (x + 1, y)], MOUTH)
    elif mode == 'open': c.fill(ell(x + .5, y + 1.5, 3, 2.5), MOUTH); c.pxs([(x, y + 3), (x + 1, y + 3)], hexc('#ff7a8a'))
    elif mode == 'frown': c.pxs([(x - 2, y + 1), (x - 1, y), (x, y), (x + 1, y + 1)], MOUTH)
    elif mode == 'flat': c.pxs([(x - 1, y), (x, y)], MOUTH)

def zed(c, x, y, sz):
    col = hexc('#dff3ff'); ln = hexc('#2a3b6a')
    pts = [(x + i, y) for i in range(sz)] + [(x + sz - 1 - i, y + i) for i in range(sz)] + [(x + i, y + sz - 1) for i in range(sz)]
    for px_, py_ in pts:
        for ox, oy in [(1, 0), (-1, 0), (0, 1), (0, -1)]: c.px(px_ + ox, py_ + oy, ln)
    for px_, py_ in pts: c.px(px_, py_, col)

def star(c, x, y, r, col):
    for i in range(-r, r + 1): c.px(x + i, y, col); c.px(x, y + i, col)
    c.px(x - 1, y - 1, col); c.px(x + 1, y - 1, col); c.px(x - 1, y + 1, col); c.px(x + 1, y + 1, col)

POSES = ['idle0', 'idle1', 'blink', 'happy', 'sad', 'eat', 'sleep', 'attack', 'hurt', 'win']
CFG = {  # dx, dy, sy, lean, t, eyes, mouth
 'idle0': (0, 0, 1.0, 0, 0, 'open', 'smile'), 'idle1': (0, 1, 0.97, 0, 1, 'open', 'smile'), 'blink': (0, 0, 1.0, 0, 0, 'blink', 'smile'),
 'happy': (0, -2, 1.02, 0, 1, 'happy', 'open'), 'sad': (0, 1, 0.96, 0, 0, 'sad', 'frown'), 'eat': (0, 0, 1.0, 0, 1, 'open', 'open'),
 'sleep': (0, 2, 0.92, 0, 0, 'sleep', 'flat'), 'attack': (7, 0, 1.0, 3, 1, 'angry', 'open'), 'hurt': (-4, 0, 0.97, -3, 0, 'hurt', 'frown'),
 'win': (0, -4, 1.03, 0, 1, 'happy', 'open')}

def xform(img, dx, dy, sy, lean):
    '''Biến đổi nearest-neighbor: co giãn theo trục đứng (neo ở mặt đất), nghiêng, dịch.'''
    H, W = img.shape[:2]; out = np.zeros_like(img)
    ys, xs = np.nonzero(img[..., 3])
    ny = np.round(GY + (ys - GY) * sy + dy).astype(int)
    nx = np.round(xs + dx + lean * (GY - ys) / 30.0).astype(int)
    ok = (ny >= 0) & (ny < H) & (nx >= 0) & (nx < W)
    out[ny[ok], nx[ok]] = img[ys[ok], xs[ok]]
    # lấp lỗ do co giãn: nếu pixel trống có hai hàng xóm dọc cùng màu
    for y in range(1, H - 1):
        hole = (out[y, :, 3] == 0) & (out[y - 1, :, 3] > 0) & (out[y + 1, :, 3] > 0)
        out[y, hole] = out[y - 1, hole]
    return out

def render(species_line, stage, pose):
    dx, dy, sy, lean, t, em, mm = CFG[pose]
    c, f = DRAW[species_line](stage, t)
    img = xform(c.a, dx, dy, sy, lean)
    k = Canvas(); k.a = img
    ay = lambda y: GY + (y - GY) * sy + dy
    ax = lambda x, y: x + dx + lean * (GY - y) / 30.0
    ey = ay(f['ey']); 
    for side in (-1, 1): eye(k, ax(32 + side * f['ex'], f['ey']), ey, em, side)
    for side in (-1, 1):
        if pose in ('happy', 'win', 'eat', 'idle0', 'idle1', 'blink', 'attack'): 
            if pose != 'attack': k.fill(ell(ax(32 + side * f['bl'][0], f['bl'][1]), ay(f['bl'][1]), 2.2, 1.4), BLUSH)
    mouth(k, ax(f['mx'], f['my']), ay(f['my']), mm)
    if pose == 'sleep': zed(k, 46, 10, 5); zed(k, 53, 4, 4)
    if pose in ('happy', 'win'): star(k, 12, 14, 2, hexc('#fff3a0')); star(k, 54, 10, 3, hexc('#fff3a0')); star(k, 50, 24, 1, WHITE)
    if pose == 'eat':
        k.fill(ell(ax(f['mx'] + 9, f['my'] - 2), ay(f['my'] - 2), 3.4, 3.4), hexc('#e8344a')); k.px(ax(f['mx'] + 9, f['my']) - 1, ay(f['my'] - 5), hexc('#5cc95a')); k.px(ax(f['mx'] + 9, f['my']), ay(f['my'] - 5), hexc('#5cc95a')); k.px(ax(f['mx'] + 8, 0), ay(f['my'] - 3), WHITE)
    if pose == 'attack':
        cx_, cy_ = 56, 30; col = hexc('#fff3a0')
        k.fill(poly([(cx_ - 7, cy_), (cx_ - 2, cy_ - 2), (cx_, cy_ - 8), (cx_ + 2, cy_ - 2), (cx_ + 7, cy_), (cx_ + 2, cy_ + 2), (cx_, cy_ + 8), (cx_ - 2, cy_ + 2)]), col)
        k.fill(poly([(cx_ - 3, cy_), (cx_, cy_ - 3), (cx_ + 3, cy_), (cx_, cy_ + 3)]), WHITE)
    if pose == 'hurt':
        m = k.a[..., 3] > 0; k.a[m, :3] = (k.a[m, :3] * 0.65 + np.array([255, 255, 255]) * 0.35).astype(np.uint8)
        star(k, 10, 12, 2, hexc('#ffe66a')); star(k, 52, 14, 2, hexc('#ffe66a'))
    return k.image()

def egg(type_key, state):
    p = P[type_key]; c = Canvas(); rot = {'idle': 0, 'wobble_l': -8, 'wobble_r': 8, 'crack': 0}[state]
    dxs = {'idle': 0, 'wobble_l': -1, 'wobble_r': 1, 'crack': 0}[state]
    m = ell(32 + dxs, 36, 15, 20, rot)
    shell = hexc('#fdf3dc'); sl = hexc('#ffffff'); sd = hexc('#dcc9a4'); accent = p.base; acc_d = p.dark
    c.fill(m, shell); c.fill(m & ~shift(m, 2, 2), sl); c.fill(m & ~shift(m, -2, -2), sd)
    yy, xx = np.nonzero(m)
    for y, x in zip(yy, xx):                                                                              # hoa văn theo hệ
        if type_key == 'fire' and ((x + y) % 10 < 3) and 30 < y < 50: c.a[y, x] = p.f2
        elif type_key == 'water' and abs(y - (40 + 3 * math.sin(x / 3.0))) < 1.1: c.a[y, x] = accent
        elif type_key == 'wood' and ((x - 32) ** 2 / 14 + (y - 40) ** 2 / 5 < 1 or (x - 26) ** 2 / 6 + (y - 32) ** 2 / 3 < 1): c.a[y, x] = p.leaf
        elif type_key == 'electric' and ((x + 2 * y) % 13 == 0 and 28 < y < 54): c.a[y, x] = p.dark
        elif type_key == 'earth' and ((y % 9 == 0 and (x + y) % 3) or (x % 11 == 0 and y > 34)): c.a[y, x] = p.dark
        elif type_key == 'wind' and abs(math.hypot(x - 32, y - 40) - 9) < 1.0 and math.atan2(y - 40, x - 32) > -2: c.a[y, x] = accent
    if type_key == 'electric': c.fill(poly([(30, 28), (36, 28), (33, 35), (38, 35), (28, 48), (31, 38), (26, 38)]) & m, p.cheek)
    if type_key == 'fire': c.fill(poly([(32, 30), (28, 38), (32, 44), (36, 38)]) & m, p.f1); c.fill(poly([(32, 35), (30, 40), (32, 44), (34, 40)]) & m, p.f3)
    c.fill(dilate(m) & ~m, p.line)
    if state == 'crack':
        for (x, y) in [(32, 17), (31, 19), (33, 21), (30, 23), (34, 25), (31, 27), (33, 29)]: c.px(x, y, p.line); c.px(x + 1, y, hexc('#fff3a0'))
        for (x, y) in [(40, 30), (39, 32), (41, 34)]: c.px(x, y, p.line)
    return c.image()

def main():
    sp = json.load(open(os.path.join(os.path.dirname(__file__), '..', 'data', 'species.json'), encoding='utf-8'))['species']
    n = len(sp); W = 64 * len(POSES)
    atlas = Image.new('RGBA', (W, 64 * n + 64 * 6), (0, 0, 0, 0)); meta = {'cell': 64, 'poses': POSES, 'rows': {}, 'eggs': {}, 'egg_states': ['idle', 'wobble_l', 'wobble_r', 'crack']}
    for r, s in enumerate(sp):
        for ci, pose in enumerate(POSES):
            im = render(s['line'], s['stage'] - 1, pose); atlas.paste(im, (ci * 64, r * 64)); im.save(f"{OUT}/sprites/{s['art']}_{pose}.png")
        meta['rows'][str(s['id'])] = r
    keys = ['fire', 'water', 'wood', 'electric', 'earth', 'wind']
    for ti, k in enumerate(keys):
        for si, st in enumerate(meta['egg_states']):
            im = egg(k, st); atlas.paste(im, (si * 64, (n + ti) * 64)); im.save(f"{OUT}/sprites/egg_{k}_{st}.png")
        meta['eggs'][str(ti)] = n + ti
    atlas.save(OUT + '/atlas.png'); json.dump(meta, open(OUT + '/atlas.json', 'w'))
    # tờ xem trước (phóng 2x, nền xám caro)
    sheet = Image.new('RGBA', (W * 2, (64 * n + 64 * 6) * 2), (58, 62, 78, 255)); sheet.alpha_composite(atlas.resize((atlas.width * 2, atlas.height * 2), Image.NEAREST))
    sheet.save(OUT + '/preview_sheet.png')
    print('OK', n, 'dạng ×', len(POSES), 'tư thế + 6 trứng')
if __name__ == '__main__':
    import gen_all; gen_all.main()

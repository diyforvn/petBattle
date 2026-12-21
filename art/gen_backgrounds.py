'''Đội F: nền 320x240 theo giờ thực (5 cảnh) + sàn đấu + icon 16x16. Bố cục chung, chỉ đổi bảng màu => chuyển cảnh mượt, ít flash.'''
import json, math, os, random
import numpy as np
from PIL import Image
from pxl import hexc

OUT = os.path.join(os.path.dirname(__file__), 'out'); os.makedirs(OUT + '/bg', exist_ok=True)
W, H, HOR = 320, 240, 150
# (giờ bắt đầu, tên)
SCENES = {
 'dawn':    dict(sky=['#2b2f66', '#5a4a8e', '#a8648e', '#f08e8a', '#ffc088', '#ffe0a0'], hill1='#7a6aa8', hill2='#5c5496', tree='#3d3a78', grass=('#5a9a6a', '#4a8458'), grass_l='#7cb87c', sun=('#ffd890', 0.82, 114), stars=0, cloud='#ffc6b0', fire=0, flower=0),
 'day':     dict(sky=['#3a9cf0', '#5cb2f6', '#86c8fa', '#aedcfc', '#cdeeff', '#e4f6ff'], hill1='#8ec9a0', hill2='#5fae6a', tree='#2f8a4a', grass=('#6cc45a', '#58ae4a'), grass_l='#9ae07a', sun=('#fff3a0', 0.28, 40), stars=0, cloud='#ffffff', fire=0, flower=1),
 'dusk':    dict(sky=['#2a2a6a', '#6a3a7e', '#b04a7a', '#ee7a5a', '#ffa860', '#ffd080'], hill1='#8a5a8e', hill2='#5e3e78', tree='#3a2a5a', grass=('#4a7a58', '#3c6a4a'), grass_l='#6a9a68', sun=('#ffb050', 0.18, 112), stars=0, cloud='#ff9a8a', fire=0, flower=0),
 'evening': dict(sky=['#0a0e2c', '#141c4a', '#1e2a62', '#2a3a78', '#3a4a8a', '#4a5a98'], hill1='#2a3470', hill2='#1e2860', tree='#141c48', grass=('#2a4a58', '#223e4c'), grass_l='#3a6070', sun=('#e8eeff', 0.72, 46), stars=1, cloud='#3a4a88', fire=1, flower=0),
 'night':   dict(sky=['#04061a', '#080c2a', '#0c1236', '#101a44', '#162250', '#1c2c5c'], hill1='#18204a', hill2='#101838', tree='#0a1028', grass=('#1c3240', '#162a36'), grass_l='#2a4658', sun=('#f4f6ff', 0.74, 40), stars=2, cloud='#202c60', fire=2, flower=0),
}
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0

def lerp(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))

def sky(sc):
    img = np.zeros((H, W, 3), np.uint8); cols = [hexc(c)[:3] for c in sc['sky']]; n = len(cols) - 1
    for y in range(HOR + 20):
        f = min(1.0, y / HOR) * n; i = min(n - 1, int(f)); t = f - i
        for x in range(W):                                                                    # dither Bayer giữa 2 màu liền kề
            img[y, x] = cols[i + 1] if t > BAYER[y % 4, x % 4] else cols[i]
    return img

def blobs(img, cx, cy, rx, ry, col):
    yy, xx = np.ogrid[:H, :W]; m = ((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2 <= 1; img[m] = col

def cloud(img, x, y, s, col):
    for dx, dy, rx, ry in [(0, 0, 14, 7), (-12, 3, 10, 5), (12, 3, 11, 5), (4, -5, 9, 6)]: blobs(img, x + dx * s, y + dy * s, rx * s, ry * s, col)

def hills(img, col, base, amp, freq, ph):
    for x in range(W):
        top = int(base + amp * math.sin(x / freq + ph) + amp * 0.5 * math.sin(x / (freq * 0.43) + ph * 2))
        img[top:HOR + 28, x] = col

def tree(img, x, base, h, col):
    for i in range(h // 3 + 3):                                                                # cây thông pixel
        w = 2 + i * 2 if i < h // 3 else 2; y = base - h + i * 3
        img[y:y + 3, max(0, x - w // 2): x + w // 2 + 1] = col
    img[base - 3:base, x - 1:x + 2] = col

def scene(name, seed=7):
    sc = SCENES[name]; random.seed(seed); np.random.seed(seed)
    img = sky(sc)
    # sao
    if sc['stars']:
        n = 70 if sc['stars'] == 2 else 30
        for _ in range(n):
            x, y = random.randint(0, W - 1), random.randint(0, 110); c = (255, 255, 230) if random.random() < .7 else (160, 200, 255)
            img[y, x] = c
            if random.random() < .15: img[y, max(0, x - 1):x + 2] = c; img[max(0, y - 1):y + 2, x] = c
    # mặt trời / trăng
    col, fx, fy = sc['sun']; sx = int(W * fx); sy = fy; cc = hexc(col)[:3]
    if name in ('evening', 'night'):
        blobs(img, sx, sy, 15, 15, cc); blobs(img, sx + 7, sy - 4, 13, 13, lerp(hexc(sc['sky'][1])[:3], hexc(sc['sky'][2])[:3], .5))   # trăng lưỡi liềm
        for (dx, dy) in [(-4, 3), (-6, -2)]: img[sy + dy, sx + dx] = (210, 214, 232)
    else:
        blobs(img, sx, sy, 17 if name == 'day' else 20, 17 if name == 'day' else 20, cc)
        if name != 'day': blobs(img, sx, sy, 28, 28, lerp(img[min(H - 1, sy), sx], cc, .25))
    # mây
    for (x, y, s) in [(60, 40, 1.0), (200, 28, 1.3), (270, 70, 0.8)] if name != 'night' else [(90, 44, .9), (230, 64, 1.0)]: cloud(img, x, y, s, hexc(sc['cloud'])[:3])
    # đồi
    hills(img, hexc(sc['hill1'])[:3], 118, 10, 38, 1.0); hills(img, hexc(sc['hill2'])[:3], 132, 8, 27, 2.5)
    for x in range(8, W, 23): tree(img, x + random.randint(-4, 4), 146, random.randint(20, 32), hexc(sc['tree'])[:3])
    # mặt cỏ
    g1, g2 = hexc(sc['grass'][0])[:3], hexc(sc['grass'][1])[:3]
    for y in range(HOR, H):
        for x in range(W): img[y, x] = g1 if ((x // 8 + (y - HOR) // 6) % 2 == 0 or y < HOR + 4) else g2
    gl = hexc(sc['grass_l'])[:3]
    for _ in range(260):
        x, y = random.randint(2, W - 3), random.randint(HOR + 6, H - 3); img[y, x] = gl; img[y - 1, x] = gl; img[y - 2, x - 1] = gl
    img[HOR:HOR + 2] = gl
    if sc['flower']:
        for _ in range(22):
            x, y = random.randint(4, W - 5), random.randint(HOR + 14, H - 6); c = random.choice([(255, 140, 180), (255, 240, 120), (255, 255, 255)])
            img[y, x] = c; img[y - 1, x] = c; img[y + 1, x] = c; img[y, x - 1] = c; img[y, x + 1] = c; img[y, x] = (255, 200, 60)
    # hồ nước nhỏ bên trái
    pond = hexc(sc['sky'][3])[:3]; blobs(img, 44, 214, 30, 9, lerp(pond, (30, 60, 110), .35)); blobs(img, 44, 212, 26, 6, lerp(pond, (255, 255, 255), .15))
    # đom đóm / lửa trại
    if sc['fire']:
        for _ in range(14 if sc['fire'] == 2 else 7):
            x, y = random.randint(10, W - 10), random.randint(HOR + 10, H - 20); img[y, x] = (255, 244, 150); img[y, x + 1] = (200, 220, 90)
    return Image.fromarray(img, 'RGB')

def arena():
    random.seed(3); img = np.zeros((H, W, 3), np.uint8)
    for y in range(H):
        t = y / H; img[y, :] = lerp((26, 18, 54), (88, 50, 96), min(1, t * 1.6))
    for x in range(0, W, 6): img[40:96, x:x + 3] = (34, 24, 66)                                 # khán đài tối
    for _ in range(120):                                                                         # khán giả (chấm)
        x, y = random.randint(4, W - 5), random.randint(48, 92); c = random.choice([(255, 210, 120), (255, 150, 150), (150, 210, 255), (200, 255, 170)]); img[y:y + 2, x:x + 2] = c
    for y in range(96, 112): img[y, :] = (74, 58, 104) if y % 4 else (56, 42, 84)               # tường đấu trường
    for x in (30, 130, 190, 290):                                                                # cột + cờ
        img[60:118, x:x + 8] = (120, 100, 150); img[60:118, x:x + 2] = (160, 140, 190); img[60:64, x - 2:x + 10] = (150, 130, 180)
    for x, c in ((34, (230, 70, 70)), (134, (70, 130, 230))): img[70:92, x:x + 4] = c
    for y in range(112, H):                                                                      # nền đá phối cảnh
        t = (y - 112) / (H - 112); cell = int(14 + 22 * t)
        for x in range(W): img[y, x] = (118, 104, 140) if (x // cell + (y - 112) // max(6, cell // 2)) % 2 == 0 else (104, 90, 126)
    blobs(img, 160, 190, 120, 34, (150, 130, 176)); blobs(img, 160, 190, 112, 30, (118, 100, 144))   # võ đài oval
    for a in range(0, 360, 20):
        x = 160 + 100 * math.cos(math.radians(a)); y = 190 + 24 * math.sin(math.radians(a)); img[int(y) - 1:int(y) + 2, int(x) - 1:int(x) + 2] = (255, 214, 110)
    return Image.fromarray(img, 'RGB')

ICONS = {   # 16x16, '#' = chính, 'o' = phụ, '.' = trong suốt
 'food':  ['................', '......oo........', '.....oooo.......', '....##..##......', '...#######......', '..#########.....', '.###########....', '.###########....', '.###########....', '..#########.....', '...#######......', '....#####.......', '................', '................', '................', '................'],
 'bath':  ['................', '....o...o.......', '...ooo.ooo......', '....o...o.......', '................', '..##########....', '.############...', '.############...', '.############...', '..##########....', '...########.....', '...#......#.....', '................', '................', '................', '................'],
 'play':  ['................', '.....#####......', '...#########....', '..###ooo#####...', '.###ooooo####...', '.##ooooooo###...', '.##ooooooo###...', '.###ooooo####...', '..####ooo###....', '...#########....', '.....#####......', '................', '................', '................', '................', '................'],
 'train': ['................', '................', '.##..........##.', '.##..........##.', '.##.########.##.', '.##.########.##.', '.##.########.##.', '.##..........##.', '.##..........##.', '................', '................', '................', '................', '................', '................', '................'],
 'battle':['................', '..#........#....', '.###......###...', '..###....###....', '...###..###.....', '....######......', '.....####.......', '....######......', '...###..###.....', '..###....###....', '.###......###...', '..#........#....', '................', '................', '................', '................'],
 'sleep': ['................', '................', '....#####.......', '........#.......', '.......#........', '......#.........', '.....#####......', '................', '..........###...', '............#...', '...........#....', '..........###...', '................', '................', '................', '................'],
}
def icon(rows, c1, c2):
    im = Image.new('RGBA', (16, 16), (0, 0, 0, 0)); px = im.load()
    for y, r in enumerate(rows):
        for x, ch in enumerate(r[:16]): px[x, y] = {'#': c1, 'o': c2}.get(ch, (0, 0, 0, 0))
    return im

if __name__ == '__main__':
    for n in SCENES: scene(n).save(f'{OUT}/bg/{n}.png')
    arena().save(f'{OUT}/bg/arena.png')
    os.makedirs(OUT + '/icons', exist_ok=True)
    pal = {'food': ((232, 52, 74, 255), (92, 201, 90, 255)), 'bath': ((120, 200, 255, 255), (255, 255, 255, 255)), 'play': ((255, 138, 58, 255), (255, 240, 160, 255)),
           'train': ((180, 190, 210, 255), (255, 255, 255, 255)), 'battle': ((255, 220, 90, 255), (255, 255, 255, 255)), 'sleep': ((170, 190, 255, 255), (255, 255, 255, 255))}
    for k, rows in ICONS.items(): icon(rows, *pal[k]).save(f'{OUT}/icons/{k}.png')
    # tờ xem trước 5 cảnh
    sheet = Image.new('RGB', (W * 3, H * 2))
    for i, n in enumerate(list(SCENES) + ['arena']): sheet.paste(Image.open(f'{OUT}/bg/{n}.png'), ((i % 3) * W, (i // 3) * H))
    sheet.save(OUT + '/bg_preview.png'); print('OK backgrounds')

import math, os, random
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))

N = 19
C = N // 2

PAL = {}
def col(name, rgb):
    PAL[name] = rgb
    return name

O = col('out', (10, 12, 22))
NV = col('navy', (38, 48, 82))
NM = col('navym', (54, 68, 112))
NH = col('navyh', (86, 108, 160))
ND = col('navyd', (26, 32, 56))
LG = col('leg', (28, 36, 62))
LT = col('legt', (96, 116, 168))
GL = col('glass', (18, 20, 34))
BR = col('brass', (178, 140, 62))
BH = col('brassh', (222, 192, 110))
BD = col('brassd', (120, 90, 38))
BO = col('brasso', (54, 38, 16))
BLG = col('brleg', (96, 72, 32))
BLT = col('brlegt', (206, 172, 96))
RD = col('red', (206, 40, 36))
RH = col('redh', (252, 110, 96))
RW = col('redw', (255, 196, 186))
RDK = col('redd', (120, 20, 20))
ST = col('steel', (150, 156, 172))
SD = col('steeld', (76, 80, 96))
SK = col('steelk', (34, 36, 44))
F1 = col('f1', (150, 34, 18))
F2 = col('f2', (226, 92, 26))
F3 = col('f3', (250, 160, 40))
F4 = col('f4', (255, 214, 80))
F5 = col('f5', (255, 246, 206))
CU = col('cu', (196, 116, 52))
CUH = col('cuh', (236, 164, 92))
CUD = col('cud', (116, 62, 28))
EB = col('eb', (120, 210, 255))
EW = col('ew', (226, 250, 255))
EY = col('ey', (255, 244, 150))
WB = col('wb', (128, 206, 250))
WB2 = col('wb2', (70, 140, 220))
WB3 = col('wb3', (190, 236, 255))
MB = col('mb', (58, 104, 190))
MH = col('mbh', (110, 160, 236))
MD = col('mbd', (34, 62, 124))
MO = col('mbo', (12, 20, 44))
BK = col('black', (6, 6, 12))
PU = col('pu', (120, 64, 206))
PH = col('puh', (196, 150, 255))
PD = col('pud', (62, 30, 110))
PW = col('puw', (244, 230, 255))
GN = col('gn', (110, 220, 90))
GH = col('gnh', (200, 255, 150))
PK = col('pk', (240, 90, 220))
PKH = col('pkh', (255, 190, 245))
GD = col('gold', (230, 184, 64))
GDH = col('goldh', (255, 228, 128))
GDD = col('goldd', (150, 108, 34))
MS = col('moss', (48, 140, 52))
MSH = col('mossh', (96, 190, 64))
MSD = col('mossd', (28, 76, 34))
GLS = col('glass_g', (158, 220, 176))
GLH = col('glass_gh', (226, 252, 226))
GLD = col('glass_gd', (104, 170, 128))

def blank():
    return [[None] * N for _ in range(N)]

def P(c, x, y, k):
    if 0 <= x < N and 0 <= y < N:
        c[y][x] = k

def rect(c, x0, y0, x1, y1, k):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            P(c, x, y, k)

def line(c, x0, y0, x1, y1, k):
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    e = dx + dy
    while True:
        P(c, x0, y0, k)
        if x0 == x1 and y0 == y1:
            break
        e2 = 2 * e
        if e2 >= dy:
            e += dy; x0 += sx
        if e2 <= dx:
            e += dx; y0 += sy

def disk(c, cx, cy, r, k):
    for y in range(N):
        for x in range(N):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                P(c, x, y, k)

def ring(c, cx, cy, r0, r1, k):
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if r0 <= d <= r1:
                P(c, x, y, k)

def outline(c, k=O):
    add = []
    for y in range(N):
        for x in range(N):
            if c[y][x] is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 0 <= xx < N and 0 <= yy < N and c[yy][xx] is not None and c[yy][xx] not in (O, BO, MO):
                    add.append((x, y))
                    break
    for x, y in add:
        c[y][x] = k

NOLEGS = False
def legs(c, leg=LG, tip=LT, hi=None):
    if NOLEGS:
        return
    hi = hi or tip
    for sx in (-1, 1):
        for sy in (-1, 1):
            for i in range(2, 9):
                x = C + sx * i
                y = C + sy * i
                P(c, x, y, leg)
                P(c, x + (1 if sx < 0 else -1) * 0 + (1 if sx > 0 else -1) * 0, y - sy, leg)
                P(c, x - sx, y, leg)
            P(c, C + sx * 6, C + sy * 6 - sy, hi)
            P(c, C + sx * 8, C + sy * 8, tip)
            P(c, C + sx * 9, C + sy * 8, tip)
            P(c, C + sx * 8, C + sy * 9, tip)

def coffin(c, fill, hi, lo, x0=4, x1=14, half=4):
    for x in range(x0, x1 + 1):
        taper = 0
        if x <= x0 + 1:
            taper = 1 + (x0 + 1 - x)
        if x >= x1 - 1:
            taper = 1 + (x - (x1 - 1))
        h = half - taper + 1
        for y in range(C - h, C + h + 1):
            P(c, x, y, fill)
        P(c, x, C - h, hi)
        P(c, x, C + h, lo)

def capsule(c, fill, hi, lo, x0, x1, half):
    for x in range(x0, x1 + 1):
        e = min(x - x0, x1 - x)
        h = half - (2 if e == 0 else 1 if e == 1 else 0)
        for y in range(C - h, C + h + 1):
            P(c, x, y, fill)
        P(c, x, C - h, hi)
        if e > 1:
            P(c, x, C - h + 1, hi)
        P(c, x, C + h, lo)

def mk_repeater(build, fr):
    c = blank()
    legs(c, BLG, BLT)
    coffin(c, BR, BH, BD, 2, 13, 4)
    rect(c, 5, C - 2, 10, C + 2, BD)
    rect(c, 6, C - 1, 9, C + 1, RD)
    P(c, 6, C - 1, RH)
    P(c, 7, C - 1, RW if fr % 2 == 0 else RH)
    for x in (4, 11):
        P(c, x, C - 3, BO); P(c, x, C + 3, BO)
    rect(c, 2, C - 1, 3, C + 1, BD)
    if build == 0:
        rows = (C - 2, C, C + 2)
        for y in rows:
            line(c, 13, y, 16, y, SD)
            P(c, 17, y, SK)
            P(c, 14, y - 0 if y != C else y, ST)
        rect(c, 12, C - 2, 13, C + 2, SD)
    elif build == 1:
        rect(c, 12, C - 3, 13, C + 3, SD)
        for i, y in enumerate((C - 2, C - 1, C + 1, C + 2)):
            line(c, 14, y, 17, y, ST if (i + fr) % 2 else SD)
        P(c, 18, C - 2, SK); P(c, 18, C + 2, SK)
        rect(c, 14, C, 17, C, SK)
    else:
        for x in range(12, 17):
            h = 1 + (x - 12) // 2
            for y in range(C - h, C + h + 1):
                P(c, x, y, SD)
            P(c, x, C - h, ST)
        rect(c, 17, C - 3, 17, C + 3, SK)
    outline(c)
    return c

def mk_scorcher(build, fr):
    c = blank()
    legs(c)
    coffin(c, NV, NH, ND, 2, 14, 4 if build != 1 else 5)
    x0, x1 = 4, 12
    h = 2 if build != 1 else 3
    rect(c, x0 - 1, C - h - 1, x1 + 1, C + h + 1, GL)
    ramp = [F1, F2, F3, F4, F5] if build != 2 else [RDK, RD, F2, F3, F4]
    rnd = random.Random(fr * 31 + build)
    for x in range(x0, x1 + 1):
        k = (x - x0) / (x1 - x0)
        for y in range(C - h, C + h + 1):
            edge = abs(y - C) / (h + 0.5)
            v = k * 4.2 - edge * 1.6 + rnd.uniform(-0.6, 0.6)
            i = max(0, min(4, int(v)))
            P(c, x, y, ramp[i])
    rect(c, 15, C - 1, 16, C + 1, ST)
    P(c, 16, C, SK)
    P(c, 17, C, F4 if fr % 2 == 0 else F3)
    if build == 1:
        P(c, 17, C - 1, F3); P(c, 17, C + 1, F3)
    outline(c)
    return c

def mk_arc(build, fr):
    c = blank()
    disk(c, C + 0.5, C + 0.5, 8.2, NV)
    ring(c, C + 0.5, C + 0.5, 7.2, 8.3, NH)
    ring(c, C + 0.5, C + 0.5, 7.2, 8.3, ND)
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + 0.5 - C - 0.5, y + 0.5 - C - 0.5)
            a = math.atan2(y + 0.5 - C - 0.5, x + 0.5 - C - 0.5)
            if 7.0 <= d <= 8.3:
                P(c, x, y, NH if math.sin(a) < -0.2 else ND if math.sin(a) > 0.4 else NV)
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + 0.5 - C - 0.5, y + 0.5 - C - 0.5)
            if d <= 6.2:
                band = int(d * 1.15) % 2
                P(c, x, y, CU if band == 0 else CUD)
                if d < 6.2 and int(d * 1.15) % 2 == 0 and (x + y) % 5 == 0:
                    P(c, x, y, CUH)
    arms = 3 if build == 0 else 5 if build == 1 else 3
    colA = EB if build != 2 else EY
    colB = EW
    rnd = random.Random(fr * 17 + build * 5)
    base = fr * (2 * math.pi / arms) / 4
    for i in range(arms):
        a = base + i * 2 * math.pi / arms
        px, py = C + 0.5, C + 0.5
        for s in range(1, 7):
            r = s
            j = rnd.uniform(-0.45, 0.45)
            x = C + 0.5 + math.cos(a + j * 0.5) * r
            y = C + 0.5 + math.sin(a + j * 0.5) * r
            line(c, int(px), int(py), int(x), int(y), colA)
            px, py = x, y
    disk(c, C + 0.5, C + 0.5, 1.9, colB)
    P(c, C, C, colA)
    outline(c)
    return c

def mk_lance(build, fr):
    c = blank()
    legs(c)
    coffin(c, NV, NH, ND, 2, 15, 4)
    zz = RD if build != 2 else PK
    lens = RD if build != 2 else PK
    lensh = RW if build != 2 else PKH
    rect(c, 3, C - 2, 11, C + 2, GL)
    ys = [C - 1, C + 1]
    for i, x in enumerate(range(3, 12)):
        y = ys[(i + fr) % 2]
        P(c, x, y, zz)
        if i % 2:
            P(c, x, C, zz)
    if build == 1:
        for y in (C - 3, C, C + 3):
            rect(c, 13, y - 1, 14, y + 1, lens)
            P(c, 13, y - 1, lensh)
    else:
        disk(c, 14.0, C + 0.5, 2.7, lens)
        P(c, 13, C - 1, lensh)
        P(c, 14, C - 1, lensh if fr % 2 == 0 else lens)
        P(c, 16, C, RH if build != 2 else PKH)
    outline(c)
    return c

def mk_gust(build, fr):
    c = blank()
    legs(c)
    capsule(c, NV, NH, ND, 2, 16, 5)
    rect(c, 4, C - 3, 14, C + 3, GL)
    if build == 1:
        for y in range(N):
            for x in range(N):
                dx, dy = x + 0.5 - C - 0.5, y + 0.5 - C - 0.5
                d = math.hypot(dx, dy)
                a = math.atan2(dy, dx) + fr * math.pi / 4
                if 1.0 < d < 3.4 and math.sin(a * 2 + d * 1.4) > 0.2:
                    P(c, x, y, WB if d < 2.4 else WB2)
        P(c, C, C, WB3)
    else:
        for y in range(N):
            for x in range(4, 8):
                dx, dy = x + 0.5 - 6, y + 0.5 - C - 0.5
                d = math.hypot(dx, dy)
                a = math.atan2(dy, dx) + fr * math.pi / 2
                if d < 2.6 and math.sin(a + d * 2.2) > 0:
                    P(c, x, y, WB)
        n = 3 if build == 2 else 2
        for k in range(n):
            x0 = 9 + k * 2 + (fr % 2)
            for i in range(3):
                P(c, x0 + i - 1, C - 2 + i, WB if k % 2 == 0 else WB3)
                P(c, x0 + i - 1, C + 2 - i, WB if k % 2 == 0 else WB3)
    outline(c)
    return c

def mk_howitzer(build, fr):
    c = blank()
    legs(c)
    big = build == 2
    rb = 6.2 if big else 5.6
    disk(c, C + 0.5, C + 0.5, rb, MD)
    disk(c, C + 0.2, C + 0.2, rb - 0.9, MB)
    for y in range(N):
        for x in range(N):
            if c[y][x] == MB and (x + 0.5 - C) + (y + 0.5 - C) < -rb * 0.95:
                c[y][x] = MH
    ck = 11 if big else 10
    for sy in (-1, 1):
        y0, y1 = sorted((C + sy * 3, C + sy * 4))
        rect(c, 6, y0, ck, y1, MD)
        rect(c, 6, C + sy * 4, ck, C + sy * 4, MH if sy < 0 else MO)
        P(c, 8, C + sy * 3, ST)
    rect(c, 5, C - 2, 10, C + 2, SD)
    rect(c, 5, C - 2, 10, C - 2, ST)
    rect(c, 5, C - 1, 10, C, ST)
    P(c, 10, C - 2, MO); P(c, 10, C + 2, MO)
    br = (3, 4, 5, 6)[fr]
    rect(c, br, C - 2, br + 1, C + 2, MO)
    P(c, br, C - 2, SD); P(c, br + 1, C - 2, ST)
    L = (5, 3, 2, 1)[fr]
    x0 = 11
    x1 = x0 + L - 1 + (1 if fr < 3 else 0)
    rect(c, x0, C - 1, x1, C + 1, ST)
    rect(c, x0, C + 1, x1, C + 1, SD)
    if big:
        rect(c, x0, C - 2, min(x1, x0 + 1), C - 2, SD)
        rect(c, x0, C + 2, min(x1, x0 + 1), C + 2, SD)
    m = x1 + 1
    if fr == 3:
        r = 2.6 if big else 2.2
        cx, cy = m + r - 0.4, C + 0.5
        disk(c, cx, cy, r + 0.6, SD)
        disk(c, cx - 0.3, cy - 0.3, r, ST)
        disk(c, cx, cy, r - 0.9, BK)
    else:
        h = (2, 2, 3)[fr] + (1 if big else 0)
        rect(c, m, C - h, m + 1, C + h, SD)
        rect(c, m, C - h, m + 1, C - h, ST)
        P(c, m + 1, C, BK if fr == 2 else MO)
        if build == 1:
            for y in range(C - h + 1, C + h, 2):
                P(c, m, y, MO)
    if build == 1:
        for (x, y) in ((11, C - 5), (11, C + 5)):
            rect(c, x, y, x + 2, y, BR)
            P(c, x + 2, y, BH)
            P(c, x, y, BD)
    outline(c)
    return c

def mk_void(build, fr):
    c = blank()
    legs(c)
    disk(c, C + 0.5, C + 0.5, 6.6, ND)
    ring(c, C + 0.5, C + 0.5, 5.6, 6.7, NH)
    rr = 5.2 if build == 1 else 4.6
    disk(c, C + 0.5, C + 0.5, rr, PD)
    ring(c, C + 0.5, C + 0.5, rr - 1.2, rr, PU)
    disk(c, C + 0.5, C + 0.5, 2.6, BK)
    for k in range(3):
        a = fr * math.pi / 6 + k * 2 * math.pi / 3
        for t in range(3):
            d = 2.8 + t * 0.7
            x = C + 0.5 + math.cos(a + t * 0.5) * d
            y = C + 0.5 + math.sin(a + t * 0.5) * d
            P(c, int(x), int(y), PH if t < 2 else PU)
    P(c, C, C, PW if build == 2 else BK)
    outline(c)
    return c

def mk_cryo(build, fr):
    c = blank()
    legs(c)
    capsule(c, NV, NH, ND, 2, 15, 5)
    r = 4.4 if build == 1 else 3.6
    cx, cy = C + 0.5 - 1, C + 0.5
    disk(c, cx, cy, r + 1.0, NH)
    disk(c, cx, cy, r, WB2)
    disk(c, cx - 0.8, cy - 0.8, r * 0.62, WB)
    for k in range(3):
        a = k * math.pi / 3 + fr * math.pi / 12
        for t in (-2.2, -1.2, 1.2, 2.2):
            P(c, int(math.floor(cx + math.cos(a) * t)), int(math.floor(cy + math.sin(a) * t)), WB3)
    P(c, int(cx), int(cy), EW)
    if build == 2:
        for yy in (C - 3, C, C + 3):
            rect(c, 13, yy, 16, yy, ST)
            P(c, 13, yy, SD)
            P(c, 17, yy, EB if (fr + yy) % 2 else EW)
    else:
        rect(c, 13, C - 1, 16, C + 1, ST)
        rect(c, 13, C + 1, 16, C + 1, SD)
        P(c, 17, C - 1, WB3)
        P(c, 17, C, EW if fr % 2 else EB)
        P(c, 17, C + 1, WB3)
    if build == 1:
        for yy in (C - 4, C + 4):
            P(c, 12, yy, WB3)
            P(c, 13, yy, WB)
    outline(c)
    return c

def mk_seed(build, fr):
    c = blank()
    legs(c)
    capsule(c, NV, NH, ND, 2, 15, 5)
    r = 4.4 if build == 1 else 3.6
    cx, cy = C + 0.5 - 1.5, C + 0.5
    disk(c, cx, cy, r + 1.0, SD)
    disk(c, cx - 0.4, cy - 0.4, r + 0.6, ST)
    disk(c, cx, cy, r, GLS)
    disk(c, cx + 1.2, cy + 1.2, r - 0.6, GLS)
    for y in range(N):
        for x in range(N):
            if c[y][x] == GLS and (x + 0.5 - cx) + (y + 0.5 - cy) > r * 0.9:
                c[y][x] = GLD
    x0, y0 = int(cx), int(cy)
    s = fr % 2
    P(c, x0, y0, MSD)
    P(c, x0, y0 + 1, MSD)
    P(c, x0 - 1, y0 - 1, MSH)
    P(c, x0 - 2, y0 - 1, MSH)
    P(c, x0 - 2, y0 - 2 + s, MSH)
    P(c, x0 + 1, y0 - 1, MS)
    P(c, x0 + 2, y0 - 1, MS)
    P(c, x0 + 2, y0 - 1 - s, MS)
    if build == 1:
        P(c, x0, y0 - 1, MSD)
        P(c, x0 - 1, y0 + 1, MSH)
        P(c, x0 + 1, y0 + 1, MS)
        P(c, x0 - 2, y0 + 2 - s, MSH)
        P(c, x0 + 2, y0 + 1 + s, MS)
    P(c, x0 - 2, y0 - 3, GLH)
    P(c, x0 - 3, y0 - 2, GLH)
    if build == 2:
        for yy in (C - 3, C, C + 3):
            rect(c, 13, yy, 16, yy, ST)
            P(c, 13, yy, SD)
            P(c, 17, yy, GH if (fr + yy) % 2 else GN)
    else:
        rect(c, 13, C - 1, 16, C + 1, ST)
        rect(c, 13, C + 1, 16, C + 1, SD)
        rect(c, 17, C - 2, 17, C + 2, MS)
        P(c, 17, C - 2, MSH)
        P(c, 17, C + 2, MSD)
        P(c, 17, C, GH if fr % 2 else GN)
    if build == 1:
        for (x, y, k) in ((4, C - 5, MS), (5, C - 5, MSH), (11, C + 5, MS), (12, C + 5, MSD), (13, C - 4, MSH), (3, C + 4, MS)):
            P(c, x, y, k)
    outline(c)
    return c

MAKERS = [mk_repeater, mk_scorcher, mk_arc, mk_lance, mk_gust, mk_howitzer, mk_void, mk_cryo, mk_seed]
FRAMES = 4

def to_img(c):
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    for y in range(N):
        for x in range(N):
            if c[y][x] is not None:
                im.putpixel((x, y), PAL[c[y][x]] + (255,))
    return im

def scale2x(src, w, h):
    dst = [[None] * (w * 2) for _ in range(h * 2)]
    for y in range(h):
        for x in range(w):
            E = src[y][x]
            B = src[y - 1][x] if y > 0 else E
            D = src[y][x - 1] if x > 0 else E
            F = src[y][x + 1] if x < w - 1 else E
            H = src[y + 1][x] if y < h - 1 else E
            if B != H and D != F:
                e0 = D if D == B else E
                e1 = F if B == F else E
                e2 = D if D == H else E
                e3 = F if H == F else E
            else:
                e0 = e1 = e2 = e3 = E
            dst[2 * y][2 * x] = e0; dst[2 * y][2 * x + 1] = e1
            dst[2 * y + 1][2 * x] = e2; dst[2 * y + 1][2 * x + 1] = e3
    return dst

def rotate(c8, ang, R=13):
    out = Image.new('RGBA', (2 * R + 1, 2 * R + 1), (0, 0, 0, 0))
    ca, sa = math.cos(ang), math.sin(ang)
    S8 = N * 8
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            rx, ry = dx + 0.5 - 0.5, dy + 0.5 - 0.5
            sx = rx * ca + ry * sa
            sy = -rx * sa + ry * ca
            u = int((sx + C + 0.5) * 8)
            v = int((sy + C + 0.5) * 8)
            if 0 <= u < S8 and 0 <= v < S8:
                k = c8[v][u]
                if k is not None:
                    out.putpixel((dx + R, dy + R), PAL[k] + (255,))
    return out

if __name__ == '__main__':
    random.seed(1)
    angs = [0, -0.5, -math.pi / 4, -1.2, math.pi * 0.62]
    cell = 27
    sheet = Image.new('RGBA', (cell * (len(angs) + FRAMES) , cell * 21), (52, 96, 52, 255))
    row = 0
    for t, mk in enumerate(MAKERS):
        for b in range(3):
            frames = [mk(b, f) for f in range(FRAMES)]
            for f in range(FRAMES):
                sheet.paste(to_img(frames[f]), (f * cell + 4, row * cell + 4), to_img(frames[f]))
            c8 = frames[0]
            for _ in range(3):
                c8 = scale2x(c8, len(c8[0]), len(c8))
            for i, a in enumerate(angs):
                im = rotate(c8, a)
                sheet.paste(im, ((FRAMES + i) * cell, row * cell), im)
            row += 1
    sheet = sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST)
    sheet.save(os.path.join(HERE, 'turret_sheet.png'))
    print(sheet.size)

def dump(out, name):
    global NOLEGS
    out.append('static const char *%s[%d][3][SPR_FR][SPR_N] = {' % (name, len(MAKERS)))
    for t, mk in enumerate(MAKERS):
        out.append(' {')
        for b in range(3):
            out.append('  {')
            for f in range(FRAMES):
                c = mk(b, f)
                rows = []
                for y in range(N):
                    rows.append('"' + ''.join('.' if c[y][x] is None else IDX[c[y][x]] for x in range(N)) + '"')
                out.append('   {' + ', '.join(rows) + '},')
            out.append('  },')
        out.append(' },')
    out.append('};')

IDX = {}
def export(path):
    global NOLEGS
    random.seed(1)
    names = list(PAL.keys())
    chars = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'
    assert len(names) <= len(chars)
    idx = {n: chars[i] for i, n in enumerate(names)}
    IDX.update(idx)
    out = []
    out.append('#define SPR_N %d' % N)
    out.append('#define SPR_FR %d' % FRAMES)
    out.append('#define SPR_NPAL %d' % (len(names) + 1))
    out.append('static const char SPR_CHARS[] = "%s";' % chars[:len(names)])
    out.append('static const uint8_t SPR_PAL[SPR_NPAL][3] = {{0, 0, 0}, ' + ', '.join('{%d, %d, %d}' % PAL[n] for n in names) + '};')
    for i, n in enumerate(names):
        out.append('#define SPR_I_%s %d' % (n.upper(), i + 1))
    NOLEGS = False
    dump(out, 'SPR_DATA')
    NOLEGS = True
    dump(out, 'SPR_ICON')
    NOLEGS = False
    open(path, 'w').write('\n'.join(out) + '\n')

if __name__ == '__main__':
    export(os.path.join(HERE, '..', 'src', 'sprites.h'))
    print('exported')

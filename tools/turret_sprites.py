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
YL = col('yel', (236, 196, 58))
YLD = col('yeld', (170, 128, 30))
SE = col('seed', (214, 176, 104))
SED = col('seedd', (74, 50, 30))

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
    coffin(c, BR, BH, BD, 2, 11 if build == 1 else 13, 5 if build == 2 else 4)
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
        rect(c, 2, C + 4, 7, C + 7, SD)
        rect(c, 2, C + 4, 7, C + 4, ST)
        rect(c, 3, C + 6, 6, C + 6, SK)
        for x in range(8, 12):
            P(c, x, C + 3 + (x + fr) % 2, BH if (x + fr) % 2 else BD)
        rect(c, 10, C - 3, 12, C + 3, SD)
        rect(c, 10, C - 3, 12, C - 3, ST)
        rect(c, 10, C + 3, 12, C + 3, SK)
        for i, y in enumerate((C - 2, C - 1, C, C + 1, C + 2)):
            line(c, 13, y, 17, y, ST if (i + fr) % 2 else SD)
        rect(c, 18, C - 2, 18, C + 2, SK)
        rect(c, 15, C - 3, 15, C + 3, SK)
    else:
        for x in range(4, 11, 2):
            P(c, x, C - 4, RD); P(c, x + 1, C - 4, BH)
            P(c, x, C + 4, RD); P(c, x + 1, C + 4, BH)
        rect(c, 12, C - 1, 14, C + 1, SD)
        rect(c, 12, C - 1, 14, C - 1, ST)
        for x in range(15, 18):
            h = x - 13
            rect(c, x, C - h, x, C + h, SD)
            P(c, x, C - h, ST)
        rect(c, 17, C - 3, 17, C + 3, SK)
    outline(c)
    return c

def mk_scorcher(build, fr):
    c = blank()
    legs(c)
    if build == 2:
        coffin(c, NV, NH, ND, 6, 15, 3)
        disk(c, 4.5, C + 0.5, 3.9, RDK)
        disk(c, 4.2, C + 0.2, 3.0, RD)
        disk(c, 3.6, C - 0.4, 1.2, RH)
        rect(c, 4, C - 4, 4, C + 4, SD)
        rect(c, 8, C - 1, 12, C + 1, GL)
        ramp = [RDK, RD, F1, F2, F3]
        rnd = random.Random(fr * 31 + 7)
        for x in range(8, 13):
            for y in range(C - 1, C + 2):
                P(c, x, y, ramp[max(0, min(4, int((x - 8) * 0.9 + rnd.uniform(-0.6, 0.6))))])
        rect(c, 14, C, 17, C, ST)
        P(c, 14, C + 1, SD); P(c, 15, C + 1, SD)
        P(c, 18, C, F3 if fr % 2 == 0 else F2)
        P(c, 16, C + 1 + fr % 2, F1)
    else:
        coffin(c, NV, NH, ND, 2, 14, 5 if build == 1 else 4)
        x0, x1 = 4, 12
        h = 3 if build == 1 else 2
        rect(c, x0 - 1, C - h - 1, x1 + 1, C + h + 1, GL)
        ramp = [F1, F2, F3, F4, F5]
        rnd = random.Random(fr * 31 + build)
        for x in range(x0, x1 + 1):
            k = (x - x0) / (x1 - x0)
            for y in range(C - h, C + h + 1):
                edge = abs(y - C) / (h + 0.5)
                v = k * 4.2 - edge * 1.6 + rnd.uniform(-0.6, 0.6)
                i = max(0, min(4, int(v)))
                P(c, x, y, ramp[i])
        if build == 1:
            for y in (C - 2, C + 2):
                rect(c, 15, y - 1, 16, y, ST)
                P(c, 16, y, SK)
                P(c, 17, y, F4 if (fr + y) % 2 == 0 else F3)
            for x in (4, 6, 8, 10, 12):
                P(c, x, C - 6, ST); P(c, x, C + 6, SD)
                P(c, x, C - 7, SD); P(c, x, C + 7, SD)
        else:
            rect(c, 15, C - 1, 16, C + 1, ST)
            P(c, 16, C, SK)
            P(c, 17, C, F4 if fr % 2 == 0 else F3)
    outline(c)
    return c

def mk_arc(build, fr):
    c = blank()
    R0 = 7.2 if build == 1 else 8.2
    disk(c, C + 0.5, C + 0.5, R0, NV)
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + 0.5 - C - 0.5, y + 0.5 - C - 0.5)
            a = math.atan2(y + 0.5 - C - 0.5, x + 0.5 - C - 0.5)
            if R0 - 1.2 <= d <= R0 + 0.1:
                P(c, x, y, NH if math.sin(a) < -0.2 else ND if math.sin(a) > 0.4 else NV)
    Ri = R0 - 2.0
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + 0.5 - C - 0.5, y + 0.5 - C - 0.5)
            if d <= Ri:
                band = int(d * 1.15) % 2
                P(c, x, y, CU if band == 0 else CUD)
                if band == 0 and (x + y) % 5 == 0:
                    P(c, x, y, CUH)
    if build == 1:
        for k in range(4):
            a = math.pi / 4 + k * math.pi / 2
            for t in range(5):
                r = R0 - 1.0 + t * 0.75
                x, y = int(C + 0.5 + math.cos(a) * r), int(C + 0.5 + math.sin(a) * r)
                P(c, x, y, ST if t < 3 else (EW if (fr + k + t) % 2 else EB))
                if t < 3:
                    P(c, x + (1 if math.cos(a) > 0 else -1), y, SD)
        ring(c, C + 0.5, C + 0.5, R0 + 0.6, R0 + 1.2, EB) if fr % 2 == 0 else None
    if build == 2:
        for k in range(6):
            a = k * math.pi / 3 + math.pi / 6
            x, y = int(C + 0.5 + math.cos(a) * 6.9), int(C + 0.5 + math.sin(a) * 6.9)
            rect(c, x - 1, y - 1, x, y, YL if (k + fr) % 2 else EY)
            P(c, x - 1, y - 1, EY)
        ring(c, C + 0.5, C + 0.5, 3.4, 4.2, EY)
    arms = 5 if build == 1 else 3
    colA = EY if build == 2 else EB
    colB = EW
    rnd = random.Random(fr * 17 + build * 5)
    base = fr * (2 * math.pi / arms) / 4
    reach = 3 if build == 2 else int(Ri) + 1
    for i in range(arms):
        a = base + i * 2 * math.pi / arms
        px, py = C + 0.5, C + 0.5
        for s2 in range(1, reach + 1):
            j = rnd.uniform(-0.45, 0.45)
            x = C + 0.5 + math.cos(a + j * 0.5) * s2
            y = C + 0.5 + math.sin(a + j * 0.5) * s2
            line(c, int(px), int(py), int(x), int(y), colA)
            px, py = x, y
    disk(c, C + 0.5, C + 0.5, 2.6 if build == 2 else 1.9, colB)
    P(c, C, C, colA)
    outline(c)
    return c

def mk_lance(build, fr):
    c = blank()
    legs(c)
    zz = RD if build != 2 else PK
    if build == 1:
        coffin(c, NV, NH, ND, 2, 12, 4)
        rect(c, 3, C - 2, 10, C + 2, GL)
        ys = [C - 1, C + 1]
        for i, x in enumerate(range(3, 11)):
            P(c, x, ys[(i + fr) % 2], zz)
            if i % 2:
                P(c, x, C, zz)
        for x in range(11, 18):
            h = int((17 - x) * 0.75) + 1
            rect(c, x, C - h, x, C + h, WB2)
            P(c, x, C - h, EW)
            P(c, x, C + h, WB)
        line(c, 12, C - 3, 16, C, EW)
        P(c, 13 + fr % 3, C, EW)
        for y in (C - 3, C, C + 3):
            P(c, 18 if y == C else 17, y, RH)
    elif build == 2:
        coffin(c, NV, NH, ND, 2, 11, 4)
        rect(c, 3, C - 2, 9, C + 2, GL)
        ys = [C - 1, C + 1]
        for i, x in enumerate(range(3, 10)):
            P(c, x, ys[(i + fr) % 2], zz)
            if i % 2:
                P(c, x, C, zz)
        for y in (C - 3, C + 3):
            rect(c, 10, y, 18, y, SD)
            rect(c, 10, y - 1 if y < C else y + 1, 17, y - 1 if y < C else y + 1, ST)
        for x in range(11, 18):
            P(c, x, C + ((x + fr) % 3) - 1, PKH if (x + fr) % 2 else PK)
            P(c, x, C, PK)
    else:
        coffin(c, NV, NH, ND, 2, 15, 4)
        rect(c, 3, C - 2, 11, C + 2, GL)
        ys = [C - 1, C + 1]
        for i, x in enumerate(range(3, 12)):
            P(c, x, ys[(i + fr) % 2], zz)
            if i % 2:
                P(c, x, C, zz)
        disk(c, 14.0, C + 0.5, 2.7, RD)
        P(c, 13, C - 1, RW)
        P(c, 14, C - 1, RW if fr % 2 == 0 else RD)
        P(c, 16, C, RH)
    outline(c)
    return c

def fan(c, cx, cy, r, fr, blades, col1, col2):
    for y in range(N):
        for x in range(N):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = math.hypot(dx, dy)
            if d > r:
                continue
            a = math.atan2(dy, dx) - fr * math.pi / (2 * blades) - d * 0.35
            if math.cos(a * blades) > 0.35:
                P(c, x, y, col1 if d < r * 0.65 else col2)
            else:
                P(c, x, y, GL)
    P(c, int(cx), int(cy), ST)

def mk_gust(build, fr):
    c = blank()
    legs(c)
    if build == 1:
        disk(c, C + 0.5, C + 0.5, 7.8, NV)
        ring(c, C + 0.5, C + 0.5, 6.8, 7.9, NH)
        for y in range(N):
            for x in range(N):
                d = math.hypot(x + 0.5 - C - 0.5, y + 0.5 - C - 0.5)
                if 6.8 <= d <= 7.9 and y > C + 2:
                    P(c, x, y, ND)
        fan(c, C + 0.5, C + 0.5, 6.2, fr, 4, WB, WB2)
        rect(c, 16, C - 2, 17, C + 2, SD)
        rect(c, 17, C - 1, 17, C + 1, WB3)
    elif build == 2:
        capsule(c, NV, NH, ND, 2, 12, 7)
        fan(c, 6.5, C - 2.0, 3.1, fr, 3, WB, WB2)
        fan(c, 6.5, C + 3.0, 3.1, fr + 2, 3, WB, WB2)
        for x in range(12, 18):
            h = 3 + (x - 12) // 2 + (1 if x >= 16 else 0)
            rect(c, x, C - h, x, C + h, SD)
            rect(c, x, C - h + 1, x, C + h - 1, GL)
            P(c, x, C - h, ST)
        for k in range(2):
            x0 = 13 + k * 2 + (fr % 2)
            for i in range(3):
                P(c, x0 + i - 1, C - 2 + i, WB3)
                P(c, x0 + i - 1, C + 2 - i, WB3)
    else:
        capsule(c, NV, NH, ND, 2, 16, 5)
        rect(c, 4, C - 3, 14, C + 3, GL)
        for y in range(N):
            for x in range(4, 8):
                dx, dy = x + 0.5 - 6, y + 0.5 - C - 0.5
                d = math.hypot(dx, dy)
                a = math.atan2(dy, dx) + fr * math.pi / 2
                if d < 2.6 and math.sin(a + d * 2.2) > 0:
                    P(c, x, y, WB)
        for k in range(2):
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
    rb = 6.4 if big else 5.6
    disk(c, C + 0.5, C + 0.5, rb, MD)
    disk(c, C + 0.2, C + 0.2, rb - 0.9, MB)
    for y in range(N):
        for x in range(N):
            if c[y][x] == MB and (x + 0.5 - C) + (y + 0.5 - C) < -rb * 0.95:
                c[y][x] = MH
    if big:
        for y0 in (C - 7, C + 6):
            rect(c, 4, y0, 13, y0 + 1, MD)
            rect(c, 4, y0, 13, y0, MH)
            P(c, 6, y0 + 1, SK); P(c, 11, y0 + 1, SK)
    if build == 1:
        x1 = (15, 13, 12, 10)[fr]
        rect(c, 5, C - 3, x1, C + 3, MD)
        rect(c, 5, C - 3, x1, C - 3, MH)
        rect(c, 5, C - 3, 5, C + 3, SD)
        if fr == 3:
            rect(c, 9, C - 3, 15, C + 3, SD)
            rect(c, 9, C - 3, 15, C - 3, ST)
            for yy in (C - 2, C + 1):
                for xx in (10, 12, 14):
                    P(c, xx, yy, BK); P(c, xx, yy + 1, BK)
        else:
            rect(c, x1 + 1, C - 3, x1 + 1, C + 3, SD)
            for yy in (C - 2, C, C + 2):
                P(c, x1 + 1, yy, BK)
            for yy in (C - 2, C, C + 2):
                rect(c, 7, yy, x1 - 1, yy, MB)
        outline(c)
        return c
    h = 2 if big else 1
    x1 = (16, 14, 13, 10)[fr]
    rect(c, 6, C - h, x1, C + h, ST)
    rect(c, 6, C + h, x1, C + h, SD)
    rect(c, 6, C - h, 6, C + h, SD)
    if big:
        rect(c, 7, C - h, min(x1, 9), C - h, SK)
    if fr == 3:
        r = 3.0 if big else 2.4
        cx, cy = x1 + r, C + 0.5
        disk(c, cx, cy, r + 0.5, SD)
        disk(c, cx - 0.3, cy - 0.3, r, ST)
        disk(c, cx, cy, r - 1.0, BK)
    else:
        m = h + 1 + (1 if big else 0)
        rect(c, x1 + 1, C - m, x1 + 1, C + m, SD)
        rect(c, x1 + 1, C - m, x1 + 1, C - m, ST)
        if big:
            rect(c, x1 + 2, C - m + 1, x1 + 2, C + m - 1, SK)
    outline(c)
    return c

def mk_void(build, fr):
    c = blank()
    legs(c)
    disk(c, C + 0.5, C + 0.5, 6.6, ND)
    ring(c, C + 0.5, C + 0.5, 5.6, 6.7, NH)
    if build == 2:
        disk(c, C + 0.5, C + 0.5, 5.0, PD)
        ring(c, C + 0.5, C + 0.5, 2.6, 4.4, PH if fr % 2 else PU)
        ring(c, C + 0.5, C + 0.5, 3.3, 3.9, PW)
        disk(c, C + 0.5, C + 0.5, 1.9, BK)
        for t in range(2, 9):
            k = PW if t < 5 else PH
            if (t + fr) % 3 == 0:
                k = PU
            P(c, C, C - t, k); P(c, C, C + t, k)
            if t < 6:
                P(c, C + 1, C - t, PH); P(c, C + 1, C + t, PH)
        P(c, C, C, PW)
        outline(c)
        return c
    rr = 5.6 if build == 1 else 4.6
    disk(c, C + 0.5, C + 0.5, rr, PD)
    ring(c, C + 0.5, C + 0.5, rr - 1.2, rr, PU)
    disk(c, C + 0.5, C + 0.5, 3.4 if build == 1 else 2.6, BK)
    for k in range(3):
        a = fr * math.pi / 6 + k * 2 * math.pi / 3
        for t in range(3):
            d = (3.6 if build == 1 else 2.8) + t * 0.7
            x = C + 0.5 + math.cos(a + t * 0.5) * d
            y = C + 0.5 + math.sin(a + t * 0.5) * d
            P(c, int(x), int(y), PH if t < 2 else PU)
    if build == 1:
        for k in range(4):
            a = math.pi / 4 + k * math.pi / 2
            for t in range(3):
                r = 6.2 + t * 0.9
                P(c, int(C + 0.5 + math.cos(a) * r), int(C + 0.5 + math.sin(a) * r), ST if t else (PW if (fr + k) % 2 else PH))
            rr2 = 8.6
            P(c, int(C + 0.5 + math.cos(a) * rr2), int(C + 0.5 + math.sin(a) * rr2), SD)
    P(c, C, C, BK)
    outline(c)
    return c

def mk_cryo(build, fr):
    c = blank()
    legs(c)
    if build == 2:
        capsule(c, NV, NH, ND, 2, 13, 4)
        for (cx, cy) in ((6.0, C - 1.6), (6.0, C + 2.6)):
            disk(c, cx, cy, 2.6, NH)
            disk(c, cx, cy, 1.9, WB2)
            P(c, int(cx) - 1, int(cy) - 1, WB3)
            P(c, int(cx), int(cy), EW if fr % 2 else WB)
        rect(c, 10, C - 1, 14, C + 1, ST)
        rect(c, 10, C + 1, 14, C + 1, SD)
        rect(c, 15, C, 17, C, ST)
        P(c, 18, C, EW if fr % 2 else EB)
        P(c, 12, C - 2, SD); P(c, 12, C + 2, SD)
        outline(c)
        return c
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
    if build == 1:
        rect(c, 13, C - 1, 15, C + 1, ST)
        rect(c, 13, C + 1, 15, C + 1, SD)
        rect(c, 16, C - 2, 16, C + 2, ST)
        rect(c, 17, C - 3, 17, C + 3, SD)
        rect(c, 17, C - 2, 17, C + 2, WB3)
        P(c, 17, C, EW if fr % 2 else EB)
        for (x0, y0, dx, dy) in ((4, C - 5, -1, -1), (7, C - 6, 0, -1), (10, C - 5, 1, -1), (4, C + 5, -1, 1), (7, C + 6, 0, 1), (10, C + 5, 1, 1), (2, C, -1, 0)):
            P(c, x0, y0, WB3)
            P(c, x0 + dx, y0 + dy, EW)
            if dx == 0 or dy == 0:
                P(c, x0 + 2 * dx, y0 + 2 * dy, WB)
    else:
        rect(c, 13, C - 1, 16, C + 1, ST)
        rect(c, 13, C + 1, 16, C + 1, SD)
        P(c, 17, C - 1, WB3)
        P(c, 17, C, EW if fr % 2 else EB)
        P(c, 17, C + 1, WB3)
    outline(c)
    return c

def mk_seed(build, fr):
    c = blank()
    legs(c)
    for y in range(C - 5, C + 6):
        e = abs(y - C)
        x0 = 3 + max(0, e - 3)
        x1 = 14 - max(0, e - 3)
        rect(c, x0, y, x1, y, NV)
        P(c, x0, y, NM)
    rect(c, 4, C - 5, 13, C - 5, NH)
    rect(c, 4, C + 5, 13, C + 5, ND)
    if build == 2:
        disk(c, 7.5, C + 0.5, 4.3, RDK)
        disk(c, 7.3, C + 0.3, 3.6, RD)
        for (x, y) in ((6, C - 2), (9, C - 1), (7, C + 1), (5, C + 1), (9, C + 2), (7, C - 3)):
            P(c, x, y, RW)
        P(c, 6, C - 1, RH)
    else:
        rect(c, 4, C - 3, 10, C + 3, YLD)
        rect(c, 4, C - 3, 10, C - 3, YL)
        rect(c, 4, C - 3, 4, C + 3, YL)
        rect(c, 5, C - 2, 9, C + 2, SED)
        for y in range(C - 2, C + 3):
            for x in range(5, 10):
                if (x * 7 + y * 13 + fr * 5) % 5 < 2:
                    P(c, x, y, SE)
    if build == 1:
        s2 = fr % 2
        for (x, y, k) in ((6, C - 1, MSH), (8, C, MSH), (6, C + 2, MS), (9, C + 1 - s2, MS)):
            P(c, x, y, k)
        for (x, y, k) in ((5, C - 4, MS), (6, C - 5, MSH), (6, C - 6, MSH), (7, C - 7, MS), (5, C - 6, MS), (8, C - 6, MSH),
                          (8, C + 4, MS), (9, C + 5, MSH), (9, C + 6, MS), (10, C + 7, MSH), (2, C - 1, MS), (1, C - 2, MSH),
                          (12, C - 5, MS), (13, C - 6, MSH), (3, C + 4, MSH)):
            P(c, x, y, k)
        P(c, 7, C - 8 + s2, YL); P(c, 6, C - 8 + s2, PK)
        P(c, 10, C + 8 - s2, PKH)
    if build == 2:
        rect(c, 11, C - 1, 14, C + 1, ST)
        rect(c, 11, C + 1, 14, C + 1, SD)
        rect(c, 15, C - 2, 15, C + 2, ST)
        rect(c, 16, C - 3, 17, C + 3, ST)
        rect(c, 16, C + 2, 17, C + 3, SD)
        rect(c, 17, C - 2, 17, C + 2, BK)
        P(c, 17, C - 1 + fr % 3, RW)
    else:
        for y0 in (C - 2, C + 1):
            rect(c, 11, y0, 17, y0, ST)
            rect(c, 11, y0 + 1, 17, y0 + 1, SD)
            P(c, 17, y0, SD); P(c, 17, y0 + 1, BK)
        rect(c, 11, C, 15, C, SK)
        rect(c, 11, C - 2, 11, C + 2, SD)
        if build == 1:
            for x in (12, 14, 16):
                P(c, x, C - 2 + (x // 2) % 2 * 3, MSH)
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

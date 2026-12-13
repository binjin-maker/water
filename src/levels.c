#include "game.h"

const LevelInfo LEVELS[NLEVELS] = {
    {"MEADOW CREEK", "The lazy creek.", THEME_MEADOW, "FLASH FLOOD", "Surges are 50% bigger"},
    {"TWIN FORKS", "A stream split by a big island. Why build there?", THEME_MEADOW, "SOFT BANKS", "Erosion x3"},
    {"HEX ISLES", "An odd formation of hexagonal islands. Good luck.", THEME_MARSH, "SHORT SUPPLY", "-1 of every turret"},
    {"CANYON RUN", "A lazy creek, with rocky land all around. Limited build space.", THEME_CANYON, "HEAVY WATER", "Drops have +60% HP"},
    {"SANDBAR DELTA", "A delta made of sand, which melts away fast.", THEME_SAND, "QUICKSAND", "Erosion x2.5, turrets -25% HP"},
    {"OLD DAM", "Someone built barricades. Badly.", THEME_MEADOW, "NO MASONRY", "No bank reinforcing or walls"},
    {"THE MIRE", "Like a big river, but slower. Very annoying to defend.", THEME_MARSH, "DOWNPOUR", "Drops +40% and 25% faster"},
    {"MAGMA VENT", "forbidden kool-aid", THEME_LAVA, "MOLTEN CORE", "Lava has +50% HP"},
    {"SPIRAL BASIN", "Funny spiral.", THEME_CANYON, "RAPIDS", "The flood moves 40% faster"},
    {"GLACIER MELT", "Double trouble. Glacier ice turns to more water as it erodes.", THEME_SNOW, "WHITEOUT", "Abilities are disabled"},
    {"ARCHIPELAGO", "The middle of a massive river! You'll need some long range.", THEME_MARSH, "KING TIDE", "Camp HP halved"},
    {"THE DELUGE", "Everything at once.", THEME_MEADOW, "ENDLESS RAIN", "+3 extra surges"},
    {"SWITCHBACKS", "Hairpin turns. The flood cuts corners.", THEME_CANYON, "LANDSLIDE", "Erosion x3"},
    {"OXBOW BEND", "A lazy meander full of old lakes.", THEME_MARSH, "HIGH WATER", "Drops +50%"},
    {"DUNE SEA", "Braided channels in soft sand.", THEME_SAND, "SIROCCO", "The flood moves 30% faster"},
    {"FROZEN FALLS", "Two glaciers feed one lake.", THEME_SNOW, "AVALANCHE", "Erosion x2.5, turrets -25% HP"},
    {"CALDERA", "Lava circles the camp. Then it doesn't.", THEME_LAVA, "ERUPTION", "Lava +40% HP, +2 surges"},
    {"THE FLOODGATE", "The reservoir is full. The dam isn't.", THEME_MEADOW, "DAM BREAK", "Surges are twice as big"},
    {"CONFLUENCE", "Two rivers meet. Neither one slows down.", THEME_MEADOW, "DOUBLE TROUBLE", "Drops +40%"},
    {"THE CANALS", "Stone canals cut up the farmland. Water takes every route.", THEME_CANYON, "OPEN SLUICES", "The flood moves 35% faster"},
    {"MUDFLATS", "Braided channels in soft mud. They wander.", THEME_MARSH, "SINKHOLES", "Erosion x3"},
    {"PERMAFROST", "Three glaciers and a sheet of ice. All of it melts.", THEME_SNOW, "DEEP FREEZE", "Drops have +50% HP"},
    {"OBSIDIAN FLATS", "Two vents pour lava across the glass plains.", THEME_LAVA, "SUPERHEATED", "Lava +40% HP and 20% faster"},
    {"THE NILE", "A dirt dam holds back a LOT of water. Don't let it through.", THEME_SAND, "FLOOD SEASON", "Drops +50% and 25% tougher"},
};

const int END_LV[NEND] = {0, 2, 3, 4, 7, 9, 10, 18};

typedef struct { float x, y, w; } PP;

static int gseed;
static float hash2(int x, int y, int s) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / 16777216.f;
}
static float vnoise(float x, float y, int s) {
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = hash2(ix, iy, s), b = hash2(ix + 1, iy, s), c = hash2(ix, iy + 1, s), d = hash2(ix + 1, iy + 1, s);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy);
}
static float fbm(float x, float y, int s) {
    return vnoise(x, y, s) * 0.55f + vnoise(x * 2.1f, y * 2.1f, s + 7) * 0.3f + vnoise(x * 4.3f, y * 4.3f, s + 13) * 0.15f;
}

static void g_fill(int mat) {
    for (int p = 0; p < NPIX; p++) {
        S->mat[p] = (uint8_t)mat;
        S->land[p] = 1;
        S->solid[p] = 0;
        S->deco[p] = 0;
        S->obj[p] = -1;
    }
}
static void g_setbed(int x, int y) {
    if (x < 0 || y < 0 || x >= MW || y >= MH) return;
    int p = y * MW + x;
    S->land[p] = 0;
    S->mat[p] = MAT_BED;
    S->solid[p] = 0;
}
static void g_setland(int x, int y, int mat) {
    if (x < 0 || y < 0 || x >= MW || y >= MH) return;
    int p = y * MW + x;
    S->land[p] = 1;
    S->mat[p] = (uint8_t)mat;
    S->solid[p] = mat == MAT_ROCK ? SO_ROCK : 0;
}

static void g_path(const PP *pts, int n, float wob) {
    for (int i = 0; i < n - 1; i++) {
        PP a = pts[i], b = pts[i + 1];
        float mw = fmaxf(a.w, b.w) * 0.5f + wob + 2;
        int x0 = (int)(fminf(a.x, b.x) - mw), x1 = (int)(fmaxf(a.x, b.x) + mw);
        int y0 = (int)(fminf(a.y, b.y) - mw), y1 = (int)(fmaxf(a.y, b.y) + mw);
        float dx = b.x - a.x, dy = b.y - a.y, L2 = dx * dx + dy * dy;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
                float t = L2 > 0 ? ((x - a.x) * dx + (y - a.y) * dy) / L2 : 0;
                t = clampf(t, 0, 1);
                float qx = a.x + dx * t - x, qy = a.y + dy * t - y;
                float d = sqrtf(qx * qx + qy * qy);
                float w = lerpf(a.w, b.w, t) * 0.5f + (fbm(x * 0.045f, y * 0.045f, gseed + 3) - 0.5f) * wob * 2;
                if (d < w) g_setbed(x, y);
            }
    }
}
static void g_disk(float cx, float cy, float r, int mat, float wob) {
    int R = (int)(r + wob + 2);
    for (int y = (int)cy - R; y <= (int)cy + R; y++)
        for (int x = (int)cx - R; x <= (int)cx + R; x++) {
            float d = sqrtf(sq(x - cx) + sq(y - cy));
            float rr = r + (fbm(x * 0.07f, y * 0.07f, gseed + 11) - 0.5f) * wob * 2;
            if (d < rr) {
                if (mat == MAT_BED) g_setbed(x, y);
                else g_setland(x, y, mat);
            }
        }
}
static void g_patch(float cx, float cy, float r, int mat, float wob) {
    int R = (int)(r + wob + 2);
    for (int y = (int)cy - R; y <= (int)cy + R; y++)
        for (int x = (int)cx - R; x <= (int)cx + R; x++) {
            if (x < 0 || y < 0 || x >= MW || y >= MH || !S->land[y * MW + x]) continue;
            float d = sqrtf(sq(x - cx) + sq(y - cy));
            float rr = r + (fbm(x * 0.07f, y * 0.07f, gseed + 11) - 0.5f) * wob * 2;
            if (d < rr) S->mat[y * MW + x] = (uint8_t)mat;
        }
}
static void g_rect_noise(int x0, int y0, int x1, int y1, int mat, float wob) {
    for (int y = y0 - (int)wob; y <= y1 + (int)wob; y++)
        for (int x = x0 - (int)wob; x <= x1 + (int)wob; x++) {
            float n = (fbm(x * 0.06f, y * 0.06f, gseed + 21) - 0.5f) * wob * 2;
            float dx = fmaxf(x0 - x, x - x1), dy = fmaxf(y0 - y, y - y1);
            if (fmaxf(dx, dy) < n) {
                if (mat == MAT_BED) g_setbed(x, y);
                else g_setland(x, y, mat);
            }
        }
}
static void g_hex(float cx, float cy, float R, int mat) {
    int r = (int)R + 2;
    for (int y = (int)cy - r; y <= (int)cy + r; y++)
        for (int x = (int)cx - r; x <= (int)cx + r; x++) {
            float dx = fabsf(x + 0.5f - cx), dy = fabsf(y + 0.5f - cy);
            if (dy <= 0.866f * R && 0.866f * dx + 0.5f * dy <= 0.866f * R) g_setland(x, y, mat);
        }
}
static void g_beach(int mat, int width) {
    static uint8_t near[NPIX];
    memset(near, 0, sizeof near);
    for (int it = 0; it < width; it++) {
        for (int y = 1; y < MH - 1; y++)
            for (int x = 1; x < MW - 1; x++) {
                int p = y * MW + x;
                if (!S->land[p] || S->mat[p] == MAT_ROCK || near[p]) continue;
                int hit = 0;
                for (int k = 0; k < 4 && !hit; k++) {
                    int q = p + (k == 0 ? 1 : k == 1 ? -1 : k == 2 ? MW : -MW);
                    if (!S->land[q] || near[q] == it + 1) hit = 1;
                }
                if (hit && !near[p]) near[p] = (uint8_t)(it + 2);
            }
        for (int p = 0; p < NPIX; p++)
            if (near[p] == it + 2) near[p] = (uint8_t)(it + 1);
    }
    for (int p = 0; p < NPIX; p++)
        if (near[p] && S->land[p] && S->mat[p] != MAT_ROCK) {
            int x = p % MW, y = p / MW;
            (void)x; (void)y;
            S->mat[p] = (uint8_t)mat;
        }
}
static void g_rockify_border(int wob) {
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int p = y * MW + x;
            if (!S->land[p]) continue;
            float n = fbm(x * 0.05f, y * 0.05f, gseed + 40);
            if (n > 0.70f + wob * 0.001f) g_setland(x, y, MAT_ROCK);
        }
}

static const char *STAMP_TREE[] = {".aaa.", "abbba", "abbca", "aaaca", ".ddd."};
static const char *STAMP_BUSH[] = {".a.", "aba", ".d."};
static const char *STAMP_PINE[] = {"..a..", ".aba.", "aabaa", ".aca.", "..d.."};
static const char *STAMP_ROCK[] = {".ef", "eef", ".f."};
static const char *STAMP_DEAD[] = {"g.g", ".g.", ".g."};

static int stamp_ok(int x, int y, int w, int h) {
    for (int j = -2; j < h + 2; j++)
        for (int i = -2; i < w + 2; i++) {
            int xx = x + i, yy = y + j;
            if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) return 0;
            int p = yy * MW + xx;
            if (!S->land[p] || S->solid[p] || S->deco[p]) return 0;
        }
    return 1;
}
static void stamp(const char **st, int w, int h, int x, int y) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            char c = st[j][i];
            if (c == '.') continue;
            S->deco[(y + j) * MW + x + i] = (uint8_t)(c - 'a' + 1);
        }
}
static void g_decorate(int theme, int count) {
    for (int k = 0; k < count; k++) {
        int x = (int)(frand() * (MW - 8)) + 2, y = (int)(frand() * (MH - 8)) + 2;
        int p = y * MW + x;
        if (!S->land[p] || S->mat[p] == MAT_ROCK) continue;
        if (S->dist[p] < 30) continue;
        int m = S->mat[p];
        float r = frand();
        if (theme == THEME_SNOW) {
            if (m == MAT_SNOW && stamp_ok(x, y, 5, 5)) stamp(STAMP_PINE, 5, 5, x, y);
        } else if (theme == THEME_LAVA) {
            if (r < 0.5f && stamp_ok(x, y, 3, 3)) stamp(STAMP_DEAD, 3, 3, x, y);
            else if (stamp_ok(x, y, 3, 3)) stamp(STAMP_ROCK, 3, 3, x, y);
        } else if (theme == THEME_SAND) {
            if ((r < 0.25f || (m == MAT_GRASS && r < 0.7f)) && stamp_ok(x, y, 3, 3)) stamp(STAMP_BUSH, 3, 3, x, y);
            else if (r < 0.5f && stamp_ok(x, y, 3, 3)) stamp(STAMP_ROCK, 3, 3, x, y);
        } else if (theme == THEME_CANYON) {
            if (m == MAT_GRASS && r < 0.6f && stamp_ok(x, y, 5, 5)) stamp(STAMP_TREE, 5, 5, x, y);
            else if (stamp_ok(x, y, 3, 3)) stamp(STAMP_ROCK, 3, 3, x, y);
        } else {
            if (m == MAT_GRASS && r < 0.55f && stamp_ok(x, y, 5, 5)) stamp(STAMP_TREE, 5, 5, x, y);
            else if (m == MAT_GRASS && r < 0.85f && stamp_ok(x, y, 3, 3)) stamp(STAMP_BUSH, 3, 3, x, y);
            else if (stamp_ok(x, y, 3, 3)) stamp(STAMP_ROCK, 3, 3, x, y);
        }
    }
    for (int k = 0; k < count * 3; k++) {
        int x = (int)(frand() * MW), y = (int)(frand() * MH), p = y * MW + x;
        if (!S->land[p] || S->deco[p] || S->mat[p] == MAT_ROCK) continue;
        if (theme == THEME_MEADOW || theme == THEME_MARSH || (theme == THEME_SAND && S->mat[p] == MAT_GRASS)) S->deco[p] = (uint8_t)(frand() < 0.5f ? 8 : 9);
        else if (theme == THEME_LAVA && (xr() & 7) == 0) S->deco[p] = 10;
    }
}

static const float DURB[MAT_COUNT] = {10, 50, 22, 40, 1e9f, 32, 170, 220};

static void g_finish(LevelRun *L) {
    S->ncamp = L->ncamps;
    S->nsx = L->nsrc;
    for (int k = 0; k < L->nsrc; k++) { S->sx[k] = L->src[k].x; S->sy[k] = L->src[k].y; }
    for (int k = 0; k < L->ncamps; k++) {
        S->cx[k] = L->camps[k].x; S->cy[k] = L->camps[k].y; S->cr[k] = L->camps[k].r;
    }
    sim_compute_fields();
    for (int p = 0; p < NPIX; p++) {
        int x = p % MW, y = p / MW;
        float d = S->dist[p];
        float fl = 2.f + 0.08f * d;
        S->fl[p] = fl;
        if (S->mat[p] == MAT_ROCK) {
            S->h[p] = fl + 60.f + fbm(x * 0.1f, y * 0.1f, gseed + 50) * 20.f;
            S->dur[p] = 1e9f;
            S->land[p] = 1;
            S->solid[p] = SO_ROCK;
        } else if (S->land[p]) {
            S->h[p] = fl + 12.f + fbm(x * 0.03f, y * 0.03f, gseed + 60) * 5.f;
            S->dur[p] = DURB[S->mat[p]] * ST.landDur * (0.8f + 0.4f * hash2(x, y, gseed + 70));
        } else {
            S->h[p] = fl + hash2(x, y, gseed + 80) * 0.3f;
            S->dur[p] = 0;
        }
        S->dirty[p] = 0;
    }
    S->ndirty = 0;
    sim_all_cells();
}

static void add_camp(LevelRun *L, float x, float y, float r) {
    L->camps[L->ncamps].x = x; L->camps[L->ncamps].y = y; L->camps[L->ncamps].r = r;
    L->ncamps++;
    g_disk(x, y, r + 8, MAT_BED, 2);
}
static void add_src(LevelRun *L, float x, float y, float r, float dx, float dy) {
    float m = sqrtf(dx * dx + dy * dy);
    L->src[L->nsrc].x = x; L->src[L->nsrc].y = y; L->src[L->nsrc].r = r;
    L->src[L->nsrc].dx = dx / m; L->src[L->nsrc].dy = dy / m;
    L->nsrc++;
    g_disk(x, y, r + 3, MAT_BED, 1);
}

static void sched(LevelRun *L, int n, float d0, float g, float dur, float gap, float hp, int type) {
    float t = 4.f;
    L->nsurges = n;
    for (int i = 0; i < n && i < 24; i++) {
        Surge *s = &L->surges[i];
        s->t0 = t; s->dur = dur + i * 0.6f;
        s->drops = (int)(d0 * powf(g, (float)i));
        s->hp = hp; s->type = (uint8_t)type;
        s->srcMask = 0xFF;
        t += s->dur + gap;
        L->spawnAcc[i] = 0;
    }
}

typedef struct { int n; float d0, g, dur, gap, hp; int camp; } SchT;
static const SchT SCH[NLEVELS] = {
    {6, 1000, 1.25f, 18, 7, 30, 1700},
    {7, 1800, 1.24f, 19, 7, 30, 1500},
    {7, 1400, 1.21f, 20, 7, 30, 2600},
    {8, 3200, 1.23f, 20, 7, 34, 2400},
    {8, 4000, 1.23f, 21, 7, 38, 2800},
    {8, 4800, 1.22f, 21, 7, 42, 3200},
    {9, 5200, 1.22f, 22, 7, 48, 3800},
    {8, 3600, 1.21f, 22, 8, 150, 3000},
    {9, 6400, 1.21f, 22, 7, 60, 4400},
    {10, 10000, 1.21f, 22, 7, 80, 5000},
    {10, 12000, 1.21f, 23, 7, 100, 5800},
    {12, 13000, 1.20f, 24, 6, 130, 7200},
    {10, 9000, 1.21f, 22, 7, 140, 6800},
    {10, 11000, 1.21f, 23, 7, 150, 7400},
    {11, 11000, 1.20f, 23, 7, 160, 8000},
    {11, 12000, 1.20f, 23, 7, 170, 8400},
    {10, 7000, 1.20f, 24, 7, 330, 8400},
    {13, 14000, 1.19f, 25, 6, 180, 10000},
    {12, 15000, 1.19f, 25, 7, 220, 10500},
    {12, 15000, 1.19f, 25, 7, 250, 11000},
    {12, 16000, 1.18f, 26, 7, 290, 11500},
    {12, 15000, 1.18f, 26, 7, 330, 12000},
    {12, 12000, 1.19f, 26, 7, 660, 12000},
    {12, 20000, 1.17f, 28, 7, 700, 14000},
};

static void lv_meadow(LevelRun *L) {
    g_fill(MAT_GRASS);
    PP p[] = {{-12, 62, 22}, {80, 66, 24}, {170, 122, 26}, {262, 108, 26}, {352, 160, 28}, {440, 204, 28}, {520, 208, 30}, {586, 192, 30}};
    g_path(p, 8, 3);
    add_src(L, 5, 62, 9, 1, 0.1f);
    add_camp(L, 586, 192, 15);
    g_beach(MAT_SAND, 2);
}
static void lv_forks(LevelRun *L) {
    g_fill(MAT_GRASS);
    PP m[] = {{150, -12, 24}, {158, 50, 26}, {190, 96, 28}};
    PP a[] = {{190, 96, 22}, {252, 60, 22}, {362, 54, 22}, {452, 100, 24}, {502, 152, 26}};
    PP b[] = {{190, 96, 22}, {222, 182, 22}, {332, 236, 22}, {442, 216, 24}, {502, 160, 26}};
    PP o[] = {{502, 156, 28}, {562, 172, 28}, {590, 176, 26}};
    g_path(m, 3, 3); g_path(a, 5, 3); g_path(b, 5, 3); g_path(o, 3, 3);
    add_src(L, 152, 5, 9, 0, 1);
    add_camp(L, 588, 176, 15);
    g_beach(MAT_SAND, 2);
}
static void lv_hex(LevelRun *L) {
    g_fill(MAT_GRASS);
    g_rect_noise(0, 8, MW, MH - 9, MAT_BED, 0);
    float R = 23.f, sx = R * 1.5f + 10.f, sy = R * 1.732f + 11.f;
    for (int c = -1; c < 16; c++)
        for (int r = -1; r < 10; r++) {
            float x = 18 + c * sx, y = 10 + r * sy + ((c & 1) ? sy * 0.5f : 0);
            if (sq(x - 320) + sq(y - 156) < sq(46)) continue;
            if (x < 26 && fabsf(y - 156) < 40) continue;
            if (x > 614 && fabsf(y - 156) < 40) continue;
            g_hex(x, y, R, MAT_GRASS);
        }
    g_disk(320, 156, 44, MAT_GRASS, 2);
    add_src(L, 5, 156, 9, 1, 0);
    add_src(L, 634, 156, 9, -1, 0);
    add_camp(L, 320, 156, 15);
    PP gl[] = {{262, 156, 14}, {300, 156, 14}};
    PP gr[] = {{340, 156, 14}, {378, 156, 14}};
    g_path(gl, 2, 1); g_path(gr, 2, 1);
}
static void lv_canyon(LevelRun *L) {
    g_fill(MAT_ROCK);
    g_rect_noise(-10, 92, 604, 222, MAT_GRASS, 10);
    g_rect_noise(540, 180, 625, 290, MAT_GRASS, 8);
    PP p[] = {{-12, 156, 30}, {200, 150, 30}, {420, 160, 30}, {520, 156, 30}, {566, 198, 28}, {590, 244, 26}};
    g_path(p, 6, 2);
    add_src(L, 5, 156, 10, 1, 0);
    add_camp(L, 590, 252, 15);
    g_beach(MAT_DIRT, 3);
}
static void lv_delta(LevelRun *L) {
    g_fill(MAT_SAND);
    PP m[] = {{-12, 16, 26}, {90, 60, 28}, {150, 92, 30}};
    PP b1[] = {{150, 92, 16}, {262, 78, 14}, {382, 130, 14}, {482, 200, 14}, {580, 262, 16}};
    PP b2[] = {{150, 92, 16}, {232, 150, 14}, {352, 182, 14}, {472, 242, 14}, {580, 262, 16}};
    PP b3[] = {{150, 92, 14}, {196, 220, 12}, {330, 272, 12}, {482, 278, 14}, {580, 262, 16}};
    PP x1[] = {{262, 78, 9}, {232, 150, 9}};
    PP x2[] = {{382, 130, 9}, {352, 182, 9}, {330, 272, 9}};
    g_path(m, 3, 3); g_path(b1, 5, 3); g_path(b2, 5, 3); g_path(b3, 5, 3); g_path(x1, 2, 2); g_path(x2, 3, 2);
    add_src(L, 5, 16, 9, 1, 0.4f);
    add_camp(L, 586, 262, 15);
}
static void lv_dam(LevelRun *L) {
    g_fill(MAT_GRASS);
    PP r[] = {{560, -12, 30}, {520, 60, 30}, {430, 110, 32}, {330, 150, 34}, {230, 172, 30}, {150, 212, 28}, {90, 244, 26}};
    PP s[] = {{430, 110, 15}, {400, 42, 14}, {300, 32, 14}, {200, 62, 14}, {150, 132, 14}, {150, 212, 16}};
    g_path(r, 7, 3); g_path(s, 6, 2);
    add_src(L, 560, 5, 10, -0.3f, 1);
    add_camp(L, 80, 250, 15);
    g_beach(MAT_SAND, 2);
}
static void lv_mire(LevelRun *L) {
    g_fill(MAT_GRASS);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            float n = fbm(x * 0.012f, y * 0.012f, gseed + 90);
            float band = fabsf(y - 156.f) / 150.f;
            if (n - band * 0.55f > 0.18f) g_setbed(x, y);
        }
    for (int k = 0; k < 70; k++) {
        float x = 30 + frand() * 540, y = 20 + frand() * 272;
        if (sq(x - 590) + sq(y - 156) < sq(50)) continue;
        g_disk(x, y, 4 + frand() * 9, frand() < 0.5f ? MAT_GRASS : MAT_DIRT, 3);
    }
    PP a[] = {{-12, 60, 22}, {80, 80, 22}, {200, 120, 20}};
    PP b[] = {{-12, 252, 22}, {80, 240, 22}, {200, 200, 20}};
    PP c[] = {{200, 120, 18}, {400, 150, 18}, {590, 156, 20}};
    PP d[] = {{200, 200, 18}, {400, 170, 18}, {590, 156, 20}};
    g_path(a, 3, 3); g_path(b, 3, 3); g_path(c, 3, 3); g_path(d, 3, 3);
    add_src(L, 5, 60, 9, 1, 0.2f);
    add_src(L, 5, 252, 9, 1, -0.1f);
    add_camp(L, 590, 156, 15);
    g_beach(MAT_DIRT, 1);
}
static void lv_lava(LevelRun *L) {
    g_fill(MAT_BASALT);
    for (int k = 0; k < 14; k++) g_disk(40 + frand() * 560, 30 + frand() * 250, 8 + frand() * 18, MAT_ROCK, 5);
    PP a[] = {{320, -12, 26}, {320, 40, 26}, {250, 82, 22}, {170, 152, 22}, {200, 232, 22}, {290, 272, 24}, {320, 284, 24}};
    PP b[] = {{320, 40, 22}, {402, 92, 22}, {470, 162, 22}, {440, 232, 22}, {350, 274, 24}};
    g_path(a, 7, 2); g_path(b, 5, 2);
    add_src(L, 320, 6, 10, 0, 1);
    add_camp(L, 320, 286, 15);
}
static void lv_spiral(LevelRun *L) {
    g_fill(MAT_ROCK);
    g_rect_noise(10, 6, 630, 306, MAT_DIRT, 6);
    PP p[200];
    int n = 0;
    float cx = 320, cy = 160;
    p[n++] = (PP){-12, 12, 20};
    for (int i = 0; i <= 120; i++) {
        float t = i / 120.f;
        float th = PI * 1.15f + t * PI * 2 * 2.25f;
        float r = 140.f - 124.f * t;
        p[n++] = (PP){cx + 1.85f * r * cosf(th), cy + r * sinf(th), 20};
    }
    g_path(p, n, 2);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (S->land[q] && S->mat[q] == MAT_DIRT && fbm(x * 0.05f, y * 0.05f, gseed + 31) > 0.62f) S->mat[q] = MAT_GRASS;
        }
    add_src(L, 5, 12, 9, 1, 0.3f);
    add_camp(L, cx, cy, 15);
}
static void lv_glacier(LevelRun *L) {
    g_fill(MAT_SNOW);
    for (int k = 0; k < 10; k++) g_disk(30 + frand() * 580, 30 + frand() * 250, 6 + frand() * 14, MAT_ICE, 4);
    for (int k = 0; k < 6; k++) g_disk(30 + frand() * 580, 30 + frand() * 250, 6 + frand() * 10, MAT_ROCK, 4);
    PP a[] = {{200, -12, 22}, {190, 60, 22}, {232, 120, 22}, {180, 192, 22}, {132, 250, 22}, {120, 272, 22}};
    PP b[] = {{440, -12, 22}, {450, 60, 22}, {400, 120, 22}, {462, 192, 22}, {510, 250, 22}, {520, 272, 22}};
    PP c[] = {{232, 120, 14}, {320, 152, 14}, {400, 120, 14}};
    g_path(a, 6, 3); g_path(b, 6, 3); g_path(c, 3, 2);
    add_src(L, 200, 5, 9, 0, 1);
    add_src(L, 440, 5, 9, 0, 1);
    add_camp(L, 118, 280, 13);
    add_camp(L, 522, 280, 13);
}
static void lv_archi(LevelRun *L) {
    g_fill(MAT_GRASS);
    g_rect_noise(0, 0, MW, MH, MAT_BED, 0);
    for (int k = 0; k < 46; k++) {
        float x = 20 + frand() * 600, y = 16 + frand() * 260;
        if (sq(x - 320) + sq(y - 282) < sq(56)) continue;
        if (sq(x - 5) + sq(y - 80) < sq(40) || sq(x - 330) + sq(y - 5) < sq(40) || sq(x - 634) + sq(y - 90) < sq(40)) continue;
        g_disk(x, y, 9 + frand() * 15, MAT_GRASS, 5);
    }
    add_src(L, 5, 80, 9, 1, 0.2f);
    add_src(L, 330, 5, 9, 0, 1);
    add_src(L, 634, 90, 9, -1, 0.2f);
    add_camp(L, 320, 282, 15);
    g_beach(MAT_SAND, 2);
}
static void lv_deluge(LevelRun *L) {
    g_fill(MAT_GRASS);
    for (int k = 0; k < 9; k++) g_disk(40 + frand() * 560, 30 + frand() * 250, 7 + frand() * 12, MAT_ROCK, 4);
    PP a[] = {{-12, 30, 24}, {100, 50, 24}, {220, 100, 24}, {300, 160, 22}};
    PP b[] = {{652, 30, 24}, {540, 60, 24}, {440, 110, 24}, {372, 160, 22}};
    PP c[] = {{-12, 240, 24}, {100, 236, 24}, {220, 214, 24}, {300, 196, 22}};
    PP d[] = {{220, 100, 14}, {330, 70, 14}, {440, 110, 14}};
    PP e[] = {{440, 110, 14}, {520, 200, 14}, {420, 250, 14}, {360, 196, 14}};
    g_path(a, 4, 3); g_path(b, 4, 3); g_path(c, 4, 3); g_path(d, 3, 2); g_path(e, 4, 2);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (S->land[q] && S->mat[q] == MAT_GRASS && fbm(x * 0.02f, y * 0.02f, gseed + 33) > 0.63f) S->mat[q] = MAT_SAND;
        }
    add_src(L, 5, 30, 9, 1, 0.2f);
    add_src(L, 634, 30, 9, -1, 0.2f);
    add_src(L, 5, 240, 9, 1, 0);
    add_camp(L, 336, 180, 16);
    g_beach(MAT_SAND, 2);
}

static void lv_switch(LevelRun *L) {
    g_fill(MAT_ROCK);
    g_rect_noise(4, 8, 636, 304, MAT_DIRT, 5);
    PP p[] = {{-12, 34, 20}, {300, 30, 20}, {596, 40, 20}, {604, 104, 20}, {320, 110, 20}, {40, 106, 20}, {34, 176, 20}, {320, 180, 20}, {604, 176, 20}, {600, 246, 20}, {300, 250, 20}, {86, 254, 20}};
    g_path(p, 12, 2);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (S->land[q] && S->mat[q] == MAT_DIRT && fbm(x * 0.05f, y * 0.05f, gseed + 31) > 0.6f) S->mat[q] = MAT_GRASS;
        }
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int w = y >= 66 && y <= 76 ? 0 : y >= 137 && y <= 147 ? 1 : y >= 208 && y <= 218 ? 2 : -1;
            if (w < 0) continue;
            float cy = w == 0 ? 71.f : w == 1 ? 142.f : 213.f;
            if (fabsf(y - cy) > 2.5f + (fbm(x * 0.09f, y * 0.09f, gseed + 55) - 0.5f) * 3.f) continue;
            if (w == 0 && (x > 560 || (x > 446 && x < 456))) continue;
            if (w == 1 && x < 82) continue;
            if (w == 2 && (x > 560 || (x > 150 && x < 160))) continue;
            if (S->land[y * MW + x]) g_setland(x, y, MAT_ROCK);
        }
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < 20; x++)
            if (S->land[y * MW + x] && y > 50) g_setland(x, y, MAT_ROCK);
    add_src(L, 5, 34, 9, 1, 0);
    add_camp(L, 64, 266, 15);
}
static void lv_oxbow(LevelRun *L) {
    g_fill(MAT_GRASS);
    PP p[70];
    int n = 0;
    p[n++] = (PP){-12, 156, 22};
    float ye = 156;
    for (int i = 0; i <= 60; i++) {
        float t = i / 60.f, x = 10 + t * 570, amp = 70 + 22 * sinf(t * 7.f);
        ye = 156 + sinf(t * PI * 3.2f) * amp;
        p[n++] = (PP){x, ye, 21 + 4 * sinf(t * 11.f)};
    }
    g_path(p, n, 3);
    for (int k = 0; k < 3; k++) {
        float t = (0.5f + k) / 3.2f, amp = 70 + 22 * sinf(t * 7.f), sg = sinf(t * PI * 3.2f) > 0 ? 1.f : -1.f;
        g_disk(10 + t * 570, 156 + sg * (amp + 36), 13 + frand() * 5, MAT_BED, 4);
        g_disk(10 + t * 570 + 46, 156 + sg * (amp - 8), 8 + frand() * 4, MAT_BED, 3);
    }
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (S->land[q] && fbm(x * 0.03f, y * 0.03f, gseed + 37) > 0.62f) S->mat[q] = MAT_DIRT;
        }
    add_src(L, 5, 156, 9, 1, 0);
    add_camp(L, 594, ye, 15);
    g_beach(MAT_DIRT, 1);
}
static void lv_dunes(LevelRun *L) {
    g_fill(MAT_SAND);
    PP a[] = {{150, -12, 16}, {130, 60, 15}, {190, 130, 15}, {300, 190, 15}, {440, 250, 16}, {560, 280, 18}};
    PP b[] = {{150, -12, 16}, {206, 70, 13}, {160, 150, 13}, {262, 232, 13}, {420, 272, 14}, {560, 284, 18}};
    PP c[] = {{420, -12, 16}, {432, 60, 15}, {360, 122, 14}, {420, 200, 14}, {520, 242, 15}, {560, 280, 18}};
    PP d[] = {{420, -12, 16}, {500, 80, 13}, {560, 160, 13}, {592, 230, 13}, {566, 280, 16}};
    PP x1[] = {{190, 130, 9}, {360, 122, 9}};
    PP x2[] = {{160, 150, 9}, {300, 190, 9}};
    PP x3[] = {{420, 200, 9}, {560, 160, 9}};
    g_path(a, 6, 3); g_path(b, 6, 3); g_path(c, 6, 3); g_path(d, 5, 3);
    g_path(x1, 2, 2); g_path(x2, 2, 2); g_path(x3, 2, 2);
    for (int k = 0; k < 6; k++) g_patch(60 + frand() * 520, 40 + frand() * 230, 4 + frand() * 6, MAT_ROCK, 3);
    add_src(L, 150, 5, 9, 0, 1);
    add_src(L, 420, 5, 9, 0, 1);
    add_camp(L, 562, 282, 15);
}
static void lv_falls(LevelRun *L) {
    g_fill(MAT_SNOW);
    for (int k = 0; k < 9; k++) g_disk(30 + frand() * 580, 40 + frand() * 240, 6 + frand() * 12, MAT_ICE, 4);
    for (int k = 0; k < 5; k++) g_disk(30 + frand() * 580, 40 + frand() * 240, 6 + frand() * 9, MAT_ROCK, 4);
    PP a[] = {{60, -12, 22}, {90, 50, 22}, {170, 100, 22}, {268, 140, 22}};
    PP b[] = {{580, -12, 22}, {550, 50, 22}, {470, 100, 22}, {372, 140, 22}};
    PP o[] = {{320, 190, 24}, {296, 236, 24}, {320, 282, 24}};
    g_path(a, 4, 3); g_path(b, 4, 3);
    g_disk(320, 148, 52, MAT_BED, 6);
    g_path(o, 3, 3);
    for (int k = 0; k < 6; k++) {
        float an = k * PI / 3 + frand() * 0.5f, r = 18 + frand() * 18;
        g_disk(320 + cosf(an) * r * 1.2f, 148 + sinf(an) * r * 0.8f, 4 + frand() * 4, MAT_ICE, 2);
    }
    add_src(L, 60, 5, 9, 0.3f, 1);
    add_src(L, 580, 5, 9, -0.3f, 1);
    add_camp(L, 320, 284, 15);
}
static void lv_caldera(LevelRun *L) {
    g_fill(MAT_BASALT);
    for (int k = 0; k < 12; k++) {
        float x = 30 + frand() * 580, y = 30 + frand() * 250;
        if (sq((x - 320) / 1.6f) + sq(y - 156) < sq(125)) continue;
        g_disk(x, y, 8 + frand() * 14, MAT_ROCK, 5);
    }
    PP ring[40];
    for (int i = 0; i <= 36; i++) {
        float an = i * 2 * PI / 36;
        ring[i] = (PP){320 + cosf(an) * 172, 156 + sinf(an) * 104, 22};
    }
    g_path(ring, 37, 2);
    PP s1[] = {{320, 52, 15}, {320, 128, 15}};
    PP s2[] = {{320, 260, 15}, {320, 184, 15}};
    PP in1[] = {{-12, 70, 22}, {80, 96, 22}, {148, 156, 22}};
    PP in2[] = {{652, 244, 22}, {560, 216, 22}, {492, 156, 22}};
    g_path(s1, 2, 2); g_path(s2, 2, 2); g_path(in1, 3, 2); g_path(in2, 3, 2);
    add_src(L, 5, 70, 10, 1, 0.3f);
    add_src(L, 634, 244, 10, -1, -0.3f);
    add_camp(L, 320, 156, 15);
}
static void lv_gate(LevelRun *L) {
    g_fill(MAT_GRASS);
    g_rect_noise(14, -10, 626, 62, MAT_BED, 7);
    g_rect_noise(14, 70, 626, 92, MAT_DIRT, 2);
    PP s1[] = {{120, 50, 16}, {120, 108, 16}};
    PP s2[] = {{320, 50, 16}, {320, 108, 16}};
    PP s3[] = {{520, 50, 16}, {520, 108, 16}};
    PP l[] = {{120, 100, 22}, {96, 170, 22}, {180, 240, 22}, {300, 282, 22}};
    PP c[] = {{320, 100, 20}, {352, 168, 20}, {296, 222, 20}, {320, 272, 22}};
    PP r[] = {{520, 100, 22}, {560, 170, 22}, {460, 240, 22}, {344, 282, 22}};
    g_path(s1, 2, 1); g_path(s2, 2, 1); g_path(s3, 2, 1);
    g_path(l, 4, 3); g_path(c, 4, 3); g_path(r, 4, 3);
    for (int k = 0; k < 6; k++) g_disk(40 + frand() * 560, 120 + frand() * 160, 5 + frand() * 8, MAT_ROCK, 3);
    add_src(L, 100, 5, 10, 0, 1);
    add_src(L, 320, 5, 10, 0, 1);
    add_src(L, 540, 5, 10, 0, 1);
    add_camp(L, 320, 286, 16);
    g_beach(MAT_SAND, 2);
}

static float pl_dist(float x, float y, const PP *pts, int n) {
    float best = 1e18f;
    for (int i = 0; i < n - 1; i++) {
        float ax = pts[i].x, ay = pts[i].y, dx = pts[i + 1].x - ax, dy = pts[i + 1].y - ay, L2 = dx * dx + dy * dy;
        float t = L2 > 0 ? clampf(((x - ax) * dx + (y - ay) * dy) / L2, 0, 1) : 0;
        float d = sq(ax + dx * t - x) + sq(ay + dy * t - y);
        if (d < best) best = d;
    }
    return sqrtf(best);
}
static void rocks_away(int n, float rmin, float rmax, float clear, const PP *const *paths, const int *np, int npaths, float cx, float cy) {
    for (int k = 0, tries = 0; k < n && tries < 400; tries++) {
        float x = 30 + frand() * 580, y = 24 + frand() * 264, r = rmin + frand() * (rmax - rmin), d = 1e9f;
        for (int q = 0; q < npaths; q++) d = fminf(d, pl_dist(x, y, paths[q], np[q]));
        if (d < r + clear || sq(x - cx) + sq(y - cy) < sq(r + 50)) continue;
        g_disk(x, y, r, MAT_ROCK, 4);
        k++;
    }
}

static void lv_confluence(LevelRun *L) {
    g_fill(MAT_GRASS);
    PP a[] = {{96, -12, 22}, {104, 46, 22}, {160, 96, 24}, {236, 138, 26}, {296, 162, 28}};
    PP b[] = {{-12, 252, 22}, {64, 248, 22}, {146, 226, 24}, {226, 194, 26}, {296, 172, 28}};
    PP m[] = {{296, 166, 30}, {360, 150, 34}, {430, 118, 36}, {500, 110, 36}, {556, 130, 34}, {592, 160, 32}};
    g_path(a, 5, 3); g_path(b, 5, 3); g_path(m, 6, 4);
    const PP *ps[3] = {a, b, m};
    int np[3] = {5, 5, 6};
    rocks_away(8, 6, 13, 22, ps, np, 3, 592, 160);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (S->land[q] && S->mat[q] == MAT_GRASS && fbm(x * 0.03f, y * 0.03f, gseed + 35) > 0.64f) S->mat[q] = MAT_DIRT;
        }
    g_disk(394, 138, 7, MAT_SAND, 2);
    g_disk(470, 114, 6, MAT_SAND, 2);
    add_src(L, 96, 5, 10, 0.1f, 1);
    add_src(L, 5, 252, 10, 1, -0.05f);
    add_camp(L, 592, 162, 15);
    g_beach(MAT_SAND, 2);
}

static void lv_canals(LevelRun *L) {
    g_fill(MAT_ROCK);
    g_rect_noise(8, 8, 632, 304, MAT_DIRT, 5);
    static const int VX[5] = {70, 190, 310, 430, 550}, HY[4] = {42, 118, 194, 270};
    PP seg[2];
    for (int i = 0; i < 5; i++) { seg[0] = (PP){(float)VX[i], (float)HY[0], 12}; seg[1] = (PP){(float)VX[i], (float)HY[3], 12}; g_path(seg, 2, 0.6f); }
    for (int j = 0; j < 4; j++) { seg[0] = (PP){(float)VX[0], (float)HY[j], 12}; seg[1] = (PP){(float)VX[4], (float)HY[j], 12}; g_path(seg, 2, 0.6f); }
    PP in[] = {{-12, (float)HY[0], 14}, {(float)VX[0], (float)HY[0], 12}};
    PP out[] = {{(float)VX[4], (float)HY[3], 12}, {604, (float)HY[3], 14}};
    g_path(in, 2, 0.6f); g_path(out, 2, 0.6f);
    static const float GAP[10][2] = {{130, 49}, {250, 111}, {183, 160}, {317, 236}, {370, 187}, {423, 80}, {490, 125}, {557, 230}, {110, 201}, {490, 263}};
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (!S->land[q] || S->mat[q] == MAT_ROCK) continue;
            float d = 1e9f;
            for (int i = 0; i < 5; i++) if (y >= HY[0] - 9 && y <= HY[3] + 9) d = fminf(d, fabsf(x - VX[i]));
            for (int j = 0; j < 4; j++) if (x >= VX[0] - 9 && x <= VX[4] + 9) d = fminf(d, fabsf(y - HY[j]));
            if (y > HY[0] - 9 && y < HY[0] + 9 && x < VX[0]) d = fminf(d, fabsf(y - HY[0]));
            if (y > HY[3] - 9 && y < HY[3] + 9 && x > VX[4]) d = fminf(d, fabsf(y - HY[3]));
            if (d < 6.f || d > 9.5f) continue;
            int gap = 0;
            for (int k = 0; k < 10 && !gap; k++) if (sq(x - GAP[k][0]) + sq(y - GAP[k][1]) < 30.f) gap = 1;
            if (!gap) g_setland(x, y, MAT_ROCK);
        }
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            if (S->land[q] && S->mat[q] == MAT_DIRT && fbm(x * 0.05f, y * 0.05f, gseed + 31) > 0.6f) S->mat[q] = MAT_GRASS;
        }
    add_src(L, 5, (float)HY[0], 9, 1, 0);
    add_camp(L, 604, (float)HY[3], 15);
}

static void lv_mudflats(LevelRun *L) {
    g_fill(MAT_DIRT);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int q = y * MW + x;
            float n = fbm(x * 0.025f, y * 0.025f, gseed + 41);
            if (n > 0.6f) S->mat[q] = MAT_SAND;
            else if (n < 0.36f) S->mat[q] = MAT_GRASS;
        }
    PP br[6][12];
    for (int k = 0; k < 6; k++) {
        int n = 0;
        br[k][n++] = (PP){-12, 152 + (k - 2.5f) * 5, 12};
        for (int i = 1; i <= 9; i++) {
            float t = i / 10.f, spread = sinf(t * PI) * 128;
            br[k][n++] = (PP){t * 590, 156 + (k - 2.5f) / 2.5f * spread + frands() * 12, 8 + frand() * 5};
        }
        br[k][n++] = (PP){596, 158, 14};
        g_path(br[k], 11, 3);
    }
    for (int c = 0; c < 9; c++) {
        int k = (int)(frand() * 5), i = 2 + (int)(frand() * 6), up = frand() < 0.5f;
        PP x[2] = {br[k + up][i], br[k + 1 - up][i + 1]};
        x[0].w = x[1].w = 7;
        g_path(x, 2, 2);
    }
    for (int k = 0; k < 16; k++) {
        float x = 60 + frand() * 480, y = 30 + frand() * 252;
        g_disk(x, y, 4 + frand() * 6, MAT_BED, 3);
    }
    add_src(L, 5, 152, 11, 1, 0);
    add_camp(L, 596, 158, 15);
    g_beach(MAT_SAND, 1);
}

static void lv_permafrost(LevelRun *L) {
    g_fill(MAT_SNOW);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            float n = fbm(x * 0.018f, y * 0.018f, gseed + 43), band = fabsf(y - 146.f) / 110.f;
            if (n - band * band * 0.3f > 0.5f) g_setland(x, y, MAT_ICE);
        }
    PP a[] = {{100, -12, 20}, {108, 50, 20}, {164, 118, 20}, {214, 196, 22}, {286, 268, 24}};
    PP b[] = {{320, -12, 20}, {328, 62, 20}, {300, 136, 20}, {336, 206, 22}, {320, 268, 24}};
    PP c[] = {{540, -12, 20}, {532, 50, 20}, {476, 118, 20}, {426, 196, 22}, {354, 268, 24}};
    g_path(a, 5, 3); g_path(b, 5, 3); g_path(c, 5, 3);
    const PP *ps[3] = {a, b, c};
    int np[3] = {5, 5, 5};
    rocks_away(7, 5, 11, 18, ps, np, 3, 320, 286);
    add_src(L, 100, 5, 9, 0.1f, 1);
    add_src(L, 320, 5, 9, 0, 1);
    add_src(L, 540, 5, 9, -0.1f, 1);
    add_camp(L, 320, 286, 16);
}

static void lv_obsidian(LevelRun *L) {
    g_fill(MAT_BASALT);
    PP a[] = {{-12, 44, 26}, {90, 62, 26}, {168, 118, 28}, {228, 192, 28}, {292, 266, 28}};
    PP b[] = {{652, 44, 26}, {550, 62, 26}, {472, 118, 28}, {412, 192, 28}, {348, 266, 28}};
    g_path(a, 5, 2); g_path(b, 5, 2);
    const PP *ps[2] = {a, b};
    int np[2] = {5, 5};
    rocks_away(12, 7, 16, 20, ps, np, 2, 320, 284);
    for (int q = 0; q < 2; q++)
        for (int i = 1; i < 4; i++) {
            PP p0 = ps[q][i], p1 = ps[q][i + 1];
            g_disk(p0.x + (p1.x - p0.x) * 0.5f, p0.y + (p1.y - p0.y) * 0.5f, 4, MAT_ROCK, 1);
        }
    add_src(L, 5, 44, 10, 1, 0.2f);
    add_src(L, 634, 44, 10, -1, 0.2f);
    add_camp(L, 320, 284, 16);
}

static float nile_dam_x(float y, float *th) {
    float fy = y / (MH - 1);
    *th = 20.f + 14.f * (1.f - sinf(PI * fy));
    return 488.f - 16.f * sinf(PI * fy);
}
static void lv_nile(LevelRun *L) {
    g_fill(MAT_SAND);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            float th, dx = nile_dam_x((float)y, &th);
            float n = (fbm(x * 0.05f, y * 0.05f, gseed + 5) - 0.5f) * 10.f;
            int rim = y < 9 + n || y > MH - 10 + n;
            if (x < dx - th * 0.5f) { if (!rim) g_setbed(x, y); else g_setland(x, y, MAT_ROCK); }
            else if (x <= dx + th * 0.5f) g_setland(x, y, MAT_DIRT);
        }
    PP ch[] = {{502, 156, 30}, {544, 159, 30}, {590, 156, 28}};
    g_path(ch, 3, 2);
    for (int k = 0; k < 11; k++) g_disk(70 + frand() * 320, 40 + frand() * 232, 8 + frand() * 13, MAT_DIRT, 3);
    for (int k = 0; k < 5; k++) add_src(L, 5, 40 + k * 58, 10, 1, 0);
    add_camp(L, 590, 156, 15);
}
static void nile_harden(void) {
    for (int y = 0; y < MH; y++)
        for (int x = 400; x < 520; x++) {
            int p = y * MW + x;
            float th, dx = nile_dam_x((float)y, &th);
            if (S->land[p] && S->mat[p] == MAT_DIRT && fabsf(x - dx) <= th * 0.5f + 1.f) S->dur[p] *= 3.f;
        }
}

void level_generate_preview(LevelRun *L) {
    memset(L, 0, sizeof *L);
    L->hpMult = 1; L->dropMult = 1; L->turretHPMult = 1;
    gseed = 4321;
    rng_seed(9191u);
    S->theme = THEME_MEADOW;
    S->erosionMult = 0.f;
    S->speedMult = 1.f;
    S->meltHP = 0;
    g_fill(MAT_GRASS);
    PP p[] = {{-14, 31, 13}, {28, 32, 14}, {62, 30, 14}, {104, 31, 13}};
    g_path(p, 4, 1.2f);
    add_src(L, 3, 31, 6, 1, 0);
    add_camp(L, PVW - 7, 31, 6);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++)
            if (x >= PVW || y >= PVH) { int q = y * MW + x; S->mat[q] = MAT_ROCK; S->land[q] = 1; }
    g_beach(MAT_SAND, 1);
    g_finish(L);
    rng_seed(5150u);
    g_decorate(S->theme, 2200);
    Surge *s = &L->surges[0];
    s->dur = 1e5f; s->t0 = -s->dur * 0.5f; s->drops = (int)(55.f * 2.f * s->dur / PI); s->hp = 60.f; s->type = PT_WATER; s->srcMask = 0;
    L->nsurges = 1;
    L->campHPMax = L->campHP = 1e9f;
    L->endT = s->t0 + s->dur;
    L->totalDrops = 1; L->totalHP = 1;
}

void level_generate(int level, int mode, LevelRun *L) {
    memset(L, 0, sizeof *L);
    L->level = level;
    L->mode = mode;
    L->hpMult = 1; L->dropMult = 1; L->turretHPMult = 1;
    gseed = 1000 + level * 77;
    rng_seed(4242u + (uint32_t)level * 999u);
    S->theme = LEVELS[level].theme;
    S->erosionMult = 1.f;
    S->speedMult = 1.f;
    switch (level) {
    case 0: lv_meadow(L); break;
    case 1: lv_forks(L); break;
    case 2: lv_hex(L); break;
    case 3: lv_canyon(L); break;
    case 4: lv_delta(L); break;
    case 5: lv_dam(L); break;
    case 6: lv_mire(L); break;
    case 7: lv_lava(L); break;
    case 8: lv_spiral(L); break;
    case 9: lv_glacier(L); break;
    case 10: lv_archi(L); break;
    case 12: lv_switch(L); break;
    case 13: lv_oxbow(L); break;
    case 14: lv_dunes(L); break;
    case 15: lv_falls(L); break;
    case 16: lv_caldera(L); break;
    case 17: lv_gate(L); break;
    case 18: lv_confluence(L); break;
    case 19: lv_canals(L); break;
    case 20: lv_mudflats(L); break;
    case 21: lv_permafrost(L); break;
    case 22: lv_obsidian(L); break;
    case LV_NILE: lv_nile(L); break;
    default: lv_deluge(L); break;
    }
    g_finish(L);
    if (level == LV_NILE) nile_harden();
    rng_seed(777u + (uint32_t)level * 31u);
    g_decorate(S->theme, level == 3 || level == 8 || level == 12 || level == 19 ? 260 : 420);
    const SchT *sc = &SCH[level];
    int type = LEVELS[level].theme == THEME_LAVA ? PT_LAVA : PT_WATER;
    int n = sc->n;
    float gap = sc->gap, d0 = sc->d0;
    if (mode == MODE_CHALLENGE && level == 11) n += 3;
    if (mode == MODE_CHALLENGE && level == 16) n += 2;
    if (mode == MODE_HORDE) gap *= 0.5f;
    sched(L, n, d0, sc->g, sc->dur, gap, sc->hp, type);
    L->campHPMax = (float)sc->camp;
    L->scrapPerDrop = 0.01f;
    L->clearBonus = 30 + 25 * level;
    if (level == LV_NILE)
        for (int i = 0; i < L->nsurges; i++) L->surges[i].srcMask = 0xFF;
    else if (L->nsrc > 1)
        for (int i = 0; i < L->nsurges; i++) {
            int m = 0;
            if (i % 3 == 2) m = 0xFF;
            else m = 1 << (i % L->nsrc);
            L->surges[i].srcMask = (uint8_t)m;
        }
    if (mode == MODE_HORDE) {
        L->dropMult = 2.5f; L->hpMult = 1.f; L->campHPMax *= 1.6f;
    } else if (mode == MODE_CHALLENGE) {
        switch (level) {
        case 0: L->dropMult = 1.5f; break;
        case 1: S->erosionMult = 3.f; break;
        case 2: L->countPenalty = 1; break;
        case 3: L->hpMult = 1.6f; break;
        case 4: S->erosionMult = 2.5f; L->turretHPMult = 0.75f; break;
        case 5: L->noWalls = 1; break;
        case 6: L->dropMult = 1.4f; S->speedMult = 1.25f; break;
        case 7: L->hpMult = 1.5f; break;
        case 8: S->speedMult = 1.4f; break;
        case 9: L->noAbilities = 1; break;
        case 10: L->campHPMax *= 0.5f; break;
        case 12: S->erosionMult = 3.f; break;
        case 13: L->dropMult = 1.5f; break;
        case 14: S->speedMult = 1.3f; break;
        case 15: S->erosionMult = 2.5f; L->turretHPMult = 0.75f; break;
        case 16: L->hpMult = 1.4f; break;
        case 17: L->dropMult = 2.f; break;
        case 18: L->dropMult = 1.4f; break;
        case 19: S->speedMult = 1.35f; break;
        case 20: S->erosionMult = 3.f; break;
        case 21: L->hpMult = 1.5f; break;
        case 22: L->hpMult = 1.4f; S->speedMult = 1.2f; break;
        case LV_NILE: L->dropMult = 1.5f; L->hpMult = 1.25f; break;
        default: break;
        }
    }
    if (level == LV_NILE) {
        float hp = L->surges[0].hp * L->hpMult;
        for (int y = 0; y < MH; y++)
            for (int x = 300; x < 470; x++) {
                int p = y * MW + x;
                if (S->land[p] || S->solid[p] || hash2(x, y, 913) > 0.5f) continue;
                sim_spawn(x + 0.5f, y + 0.5f, 0, 0, hp, PT_WATER);
            }
        sim_refresh_grid();
    }
    L->campHPMax *= ST.campHP;
    L->campHP = L->campHPMax;
    double tot = 0, thp = 0;
    for (int i = 0; i < L->nsurges; i++) { tot += L->surges[i].drops * L->dropMult; thp += L->surges[i].drops * L->dropMult * L->surges[i].hp * L->hpMult; }
    L->totalDrops = tot;
    L->totalHP = thp;
    S->meltHP = tot > 0 ? (float)(thp / tot) * 0.8f : 10.f;
    Surge *last = &L->surges[L->nsurges - 1];
    L->endT = last->t0 + last->dur;
}

static void end_fill(LevelRun *L, int i, float t0) {
    Surge *s = &L->surges[i];
    int k = L->eBase + i;
    float drops = L->eD0 * powf(1.12f, (float)k), hp = L->eHP * powf(1.11f, (float)k);
    if (drops > 90000.f) { hp *= drops / 90000.f; drops = 90000.f; }
    s->t0 = t0;
    s->dur = fminf(L->eDur + 0.4f * k, 36.f);
    s->drops = (int)drops;
    s->hp = hp;
    s->type = (uint8_t)L->eType;
    s->srcMask = (uint8_t)(L->nsrc > 1 && k % 3 != 2 ? 1 << (k % L->nsrc) : 0xFF);
    L->spawnAcc[i] = 0;
}

void level_generate_endless(int level, LevelRun *L) {
    level_generate(level, MODE_NORMAL, L);
    const SchT *sc = &SCH[level];
    L->endless = 1;
    L->eD0 = sc->d0 * 0.5f;
    L->eHP = sc->hp * 0.85f;
    L->eDur = sc->dur;
    L->eGap = sc->gap;
    L->eType = LEVELS[level].theme == THEME_LAVA ? PT_LAVA : PT_WATER;
    L->nsurges = 6;
    float t = 4.f;
    for (int i = 0; i < L->nsurges; i++) { end_fill(L, i, t); t += L->surges[i].dur + L->eGap; }
    L->campHPMax = sc->camp * 1.5f * ST.campHP;
    L->campHP = L->campHPMax;
    L->clearBonus = 0;
    L->endT = 1e30f;
    L->totalDrops = L->totalHP = 0;
    for (int k = 0; k < 10; k++) L->totalHP += (double)L->eD0 * powf(1.12f, (float)k) * L->eHP * powf(1.11f, (float)k);
    S->meltHP = L->surges[0].hp * 0.8f;
}

static void end_advance(LevelRun *L) {
    L->eDone++;
    L->ePay += (10.f + 3.f * L->level) * (1.f + 0.3f * (L->eDone - 1)) * (1.f + ST.bounty);
    double heal = 0.1 * L->campHPMax / fmax(0.05, 1.0 - ST.sandbag);
    S->campDmg = S->campDmg > heal ? S->campDmg - heal : 0;
    int n = L->nsurges;
    memmove(L->surges, L->surges + 1, sizeof(Surge) * (size_t)(n - 1));
    memmove(L->spawnAcc, L->spawnAcc + 1, sizeof(float) * (size_t)(n - 1));
    L->eBase++;
    Surge *pv = &L->surges[n - 2];
    end_fill(L, n - 1, pv->t0 + pv->dur + L->eGap);
    S->meltHP = L->surges[0].hp * L->hpMult * 0.8f;
}

void level_spawn_update(LevelRun *L, float dt) {
    if (!L->started || L->finished) return;
    L->t += dt;
    if (L->endless && L->t > L->surges[0].t0 + L->surges[0].dur) end_advance(L);
    for (int i = 0; i < L->nsurges; i++) {
        Surge *s = &L->surges[i];
        float lt = L->t - s->t0;
        if (lt < 0 || lt > s->dur) continue;
        float rate = s->drops * L->dropMult * (PI / (2.f * s->dur)) * sinf(PI * lt / s->dur);
        L->spawnAcc[i] += rate * dt;
        int guard = 0;
        while (L->spawnAcc[i] >= 1.f && guard++ < 4000) {
            L->spawnAcc[i] -= 1.f;
            int cands[8], nc = 0;
            for (int k = 0; k < L->nsrc; k++)
                if (s->srcMask & (1 << k)) cands[nc++] = k;
            if (!nc) cands[nc++] = 0;
            Source *so = &L->src[cands[xr() % (uint32_t)nc]];
            for (int tries = 0; tries < 6; tries++) {
                float a = frand() * 2 * PI, r = sqrtf(frand()) * so->r;
                float x = so->x + cosf(a) * r, y = so->y + sinf(a) * r;
                float sp = 22.f + frand() * 10.f;
                if (sim_spawn(x, y, so->dx * sp + frands() * 6, so->dy * sp + frands() * 6, s->hp * L->hpMult, s->type) >= 0) break;
            }
        }
    }
}

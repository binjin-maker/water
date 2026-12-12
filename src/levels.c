#include "game.h"

const LevelInfo LEVELS[NLEVELS] = {
    {"MEADOW CREEK", "A lazy creek. It won't stay lazy.", THEME_MEADOW, "FLASH FLOOD", "Surges are 50% bigger"},
    {"TWIN FORKS", "The river splits around a long island.", THEME_MEADOW, "SOFT BANKS", "Erosion x3"},
    {"HEX ISLES", "The flood comes from both sides.", THEME_MARSH, "SHORT SUPPLY", "-1 of every turret"},
    {"CANYON RUN", "Rock walls, one long straight.", THEME_CANYON, "HEAVY WATER", "Drops have +60% HP"},
    {"SANDBAR DELTA", "Sand banks melt like sugar.", THEME_SAND, "QUICKSAND", "Erosion x2.5, turrets -25% HP"},
    {"OLD DAM", "Someone built barricades. Badly.", THEME_MEADOW, "NO MASONRY", "No bank reinforcing or walls"},
    {"THE MIRE", "Wide, slow, everywhere at once.", THEME_MARSH, "DOWNPOUR", "Drops +40% and 25% faster"},
    {"MAGMA VENT", "It isn't water. It burns.", THEME_LAVA, "MOLTEN CORE", "Lava has +50% HP"},
    {"SPIRAL BASIN", "Thin walls between every ring.", THEME_CANYON, "RAPIDS", "The flood moves 40% faster"},
    {"GLACIER MELT", "Two camps. One meltwater.", THEME_SNOW, "WHITEOUT", "Abilities are disabled"},
    {"ARCHIPELAGO", "Islands everywhere. For now.", THEME_MARSH, "KING TIDE", "Camp HP halved"},
    {"THE DELUGE", "Everything at once.", THEME_MEADOW, "ENDLESS RAIN", "+3 extra surges"},
};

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
            if (r < 0.25f && stamp_ok(x, y, 3, 3)) stamp(STAMP_BUSH, 3, 3, x, y);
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
        if (theme == THEME_MEADOW || theme == THEME_MARSH) S->deco[p] = (uint8_t)(frand() < 0.5f ? 8 : 9);
        else if (theme == THEME_LAVA && (xr() & 7) == 0) S->deco[p] = 10;
    }
}

static const float DURB[MAT_COUNT] = {10, 70, 30, 55, 1e9f, 42, 200, 260};

static void g_finish(LevelRun *L) {
    S->ncamp = L->ncamps;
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
    {6, 1000, 1.26f, 18, 7, 30, 1200},
    {7, 1800, 1.24f, 19, 7, 30, 1500},
    {7, 2400, 1.24f, 20, 7, 32, 1800},
    {8, 3200, 1.23f, 20, 7, 34, 2400},
    {8, 4000, 1.23f, 21, 7, 38, 2800},
    {8, 4800, 1.22f, 21, 7, 42, 3200},
    {9, 5200, 1.22f, 22, 7, 48, 3800},
    {8, 3600, 1.21f, 22, 8, 150, 3000},
    {9, 6400, 1.21f, 22, 7, 60, 4400},
    {10, 10000, 1.21f, 22, 7, 80, 5000},
    {10, 12000, 1.21f, 23, 7, 100, 5800},
    {12, 13000, 1.20f, 24, 6, 130, 7200},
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
    add_src(L, 5, 156, 9, 1, 0);
    add_src(L, 634, 156, 9, -1, 0);
    add_camp(L, 320, 156, 15);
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
    for (int k = 0; k < 18; k++) {
        float x = 200 + frand() * 400, y = 20 + frand() * 260;
        g_disk(x, y, 6 + frand() * 10, MAT_GRASS, 3);
    }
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
    default: lv_deluge(L); break;
    }
    g_finish(L);
    rng_seed(777u + (uint32_t)level * 31u);
    g_decorate(S->theme, level == 3 || level == 8 ? 260 : 420);
    const SchT *sc = &SCH[level];
    int type = level == 7 ? PT_LAVA : PT_WATER;
    int n = sc->n;
    float gap = sc->gap, d0 = sc->d0;
    if (mode == MODE_CHALLENGE && level == 11) n += 3;
    if (mode == MODE_HORDE) gap *= 0.5f;
    sched(L, n, d0, sc->g, sc->dur, gap, sc->hp, type);
    L->campHPMax = (float)sc->camp;
    L->scrapPerDrop = 0.01f;
    L->clearBonus = 30 + 25 * level;
    if (L->nsrc > 1)
        for (int i = 0; i < L->nsurges; i++) {
            int m = 0;
            if (i % 3 == 2) m = 0xFF;
            else m = 1 << (i % L->nsrc);
            L->surges[i].srcMask = (uint8_t)m;
        }
    if (mode == MODE_HORDE) {
        L->dropMult = 2.5f; L->hpMult = 0.75f; L->campHPMax *= 1.6f;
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
        default: break;
        }
    }
    L->campHPMax *= ST.campHP;
    L->campHP = L->campHPMax;
    double tot = 0;
    for (int i = 0; i < L->nsurges; i++) tot += L->surges[i].drops * L->dropMult;
    L->totalDrops = tot;
    Surge *last = &L->surges[L->nsurges - 1];
    L->endT = last->t0 + last->dur;
}

void level_spawn_update(LevelRun *L, float dt) {
    if (!L->started || L->finished) return;
    L->t += dt;
    for (int i = 0; i < L->nsurges; i++) {
        Surge *s = &L->surges[i];
        float lt = L->t - s->t0;
        if (lt < 0 || lt > s->dur) continue;
        float rate = s->drops * L->dropMult * (PI / (2.f * s->dur)) * sinf(PI * lt / s->dur);
        L->spawnAcc[i] += rate * dt;
        int guard = 0;
        while (L->spawnAcc[i] >= 1.f && guard++ < 4000) {
            L->spawnAcc[i] -= 1.f;
            int cands[4], nc = 0;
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

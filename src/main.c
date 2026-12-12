#include <stdarg.h>
#include "raylib.h"
#include "game.h"
#include "sprites.h"

void sfx_init(void);
void audio_frame(float wet);
void upd_boot(void);
void music_init(void);
void music_level(int pair);
void music_stinger(int win);
void music_frame(float dt, int mode, float inten, float duck);
void upd_start(void);
int upd_state(void);
const char *upd_remote(void);
void upd_restart(void);
int par_threads(void);
extern int g_sfxMute;

static const char VERSION_MARK[] = "FLVERSION:" GAME_VERSION ":END";
static const char *volatile vmark = VERSION_MARK;
const char *upd_local_version(void) { return GAME_VERSION; }

enum { U_IDLE, U_CHECKING, U_UPTODATE, U_DOWNLOADING, U_READY, U_FAILED, U_OFFLINE };
enum { SC_TITLE, SC_LEVELS, SC_TREE, SC_PLAY };
enum { TOOL_NONE, TOOL_TURRET, TOOL_AIM, TOOL_WALL, TOOL_ABIL, TOOL_WOOD };

#define BAR_Y (MAPY + MH)
static const Color UI_PANEL = {26, 36, 56, 255}, UI_PANEL2 = {36, 50, 78, 255}, UI_BG = {12, 18, 30, 255},
                   UI_EDGE = {6, 8, 14, 255}, UI_TEXT = {228, 236, 248, 255}, UI_DIM = {126, 144, 170, 255},
                   UI_GOOD = {120, 226, 132, 255}, UI_BAD = {242, 96, 84, 255}, UI_GOLD = {255, 206, 72, 255},
                   UI_SEAL = {96, 178, 255, 255}, UI_SCRAP = {232, 232, 238, 255}, UI_WATER = {70, 150, 230, 255};
static const Color TT_COL[TT_COUNT] = {{196, 202, 216, 255}, {246, 128, 52, 255}, {96, 214, 255, 255}, {240, 56, 56, 255}, {214, 240, 252, 255}, {170, 180, 96, 255}, {170, 110, 250, 255}};

static RenderTexture2D screenRT, worldRT;
static Texture2D mapTex;
static uint32_t *frameBuf, *tcol;
static Texture2D thumbs[NLEVELS];
static Font F;
static int scene = SC_TITLE, quitReq;
static float T;
static int frameNo;
static int mx, my, mdown, mpress, rpress, rrel, uiUsed;
static float wheel;
static float scaleS = 2, offX, offY;
static char toast[96];
static float toastT;
static char devBuf[8];

static float camZ = 1, camX = MW / 2.f, camY = MH / 2.f;
static int panDrag, rMoved;
static float panSX, panSY, panCX, panCY;
static float shakeX, shakeY;

static int tool, toolType, toolBuild, aimTurret = -1, selTurret = -1, abSel, wallStage, freeWall;
static int pendX, pendY;
static float carryHP = -1;
static int wx0, wy0;
static int paused, pauseMenu, settingsOpen, helpOpen, resultsDone;
static int speedIdx;
static const float SPEEDS[3] = {1, 2, 3};
static float simAcc;
static float rwScrap;
static int rwSeal, rwStar, rwMile;
static int prevSurge = -1;
static int selLevel = -1, selMode;
static float treeX = 0, treeY = 0;
static int treeDrag;
static float dragSX, dragSY;
static int buyMax;
static int curLevel, curMode;
static float updReadyT;
static float warnT;
static uint32_t warned;
static int warnSurge;
static int shotMode;
static char shotDir[256];
static int lastWX, lastWY;

static Color C(uint32_t c) { return (Color){(unsigned char)(c >> 24), (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c}; }
static Color CA(Color c, float a) { c.a = (unsigned char)(c.a * clampf(a, 0, 1)); return c; }
static Color LIT(Color c, int d) { return (Color){(unsigned char)clampi(c.r + d, 0, 255), (unsigned char)clampi(c.g + d, 0, 255), (unsigned char)clampi(c.b + d, 0, 255), c.a}; }
static inline uint32_t PK(int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}
static inline uint32_t hsh(int x, int y, int s) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 1274126177u;
    h = (h ^ (h >> 13)) * 1103515245u;
    return h ^ (h >> 16);
}

static void R(int x, int y, int w, int h, Color c) { DrawRectangle(x, y, w, h, c); }
static void T1(const char *s, int x, int y, Color c) { DrawTextEx(F, s, (Vector2){(float)x, (float)y}, 10, 1, c); }
static void TS(const char *s, int x, int y, Color c) { T1(s, x + 1, y + 1, (Color){0, 0, 0, (unsigned char)(c.a * 0.7f)}); T1(s, x, y, c); }
static int TW(const char *s) { return (int)MeasureTextEx(F, s, 10, 1).x; }
static void TC(const char *s, int cx, int y, Color c) { TS(s, cx - TW(s) / 2, y, c); }
static void TBIG(const char *s, int x, int y, int size, Color c) { DrawTextEx(F, s, (Vector2){(float)x, (float)y}, (float)size, (float)(size / 10), c); }
static int TWB(const char *s, int size) { return (int)MeasureTextEx(F, s, (float)size, (float)(size / 10)).x; }
static void panel(int x, int y, int w, int h, Color f) {
    R(x, y, w, h, UI_EDGE);
    R(x + 1, y + 1, w - 2, h - 2, f);
    R(x + 1, y + 1, w - 2, 1, LIT(f, 28));
    R(x + 1, y + h - 2, w - 2, 1, LIT(f, -18));
}
static int uiBlock;
static int in(int x, int y, int w, int h) { return !uiBlock && mx >= x && my >= y && mx < x + w && my < y + h; }
static const char *fmtn(double v) {
    static char b[4][24];
    static int k;
    k = (k + 1) & 3;
    if (v >= 1e6) snprintf(b[k], 24, "%.2fM", v / 1e6);
    else if (v >= 1e4) snprintf(b[k], 24, "%.1fk", v / 1e3);
    else snprintf(b[k], 24, "%.0f", v);
    return b[k];
}

static int button(int x, int y, int w, int h, const char *label, int enabled, Color base) {
    int hov = in(x, y, w, h);
    if (hov) uiUsed = 1;
    Color f = !enabled ? (Color){38, 42, 54, 255} : hov ? (mdown ? LIT(base, -20) : LIT(base, 22)) : base;
    panel(x, y, w, h, f);
    TC(label, x + w / 2, y + (h - 9) / 2 + (hov && mdown ? 1 : 0), enabled ? UI_TEXT : UI_DIM);
    if (hov && mpress) {
        mpress = 0;
        if (enabled) { sfx_play(SFX_CLICK); return 1; }
        sfx_play(SFX_DENY);
    }
    return 0;
}

static char tipL[10][100];
static Color tipC[10];
static int tipN;
static void tip(Color c, const char *fmt, ...) {
    if (tipN >= 10) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tipL[tipN], 100, fmt, ap);
    va_end(ap);
    tipC[tipN++] = c;
}
static void tip_draw(void) {
    if (!tipN) return;
    int w = 0;
    for (int i = 0; i < tipN; i++) { int tw = TW(tipL[i]); if (tw > w) w = tw; }
    w += 10;
    int h = tipN * 11 + 6, x = mx + 10, y = my + 10;
    if (x + w > SW - 2) x = mx - w - 6;
    if (y + h > SH - 2) y = my - h - 6;
    if (x < 2) x = 2;
    if (y < 2) y = 2;
    panel(x, y, w, h, (Color){18, 26, 42, 245});
    for (int i = 0; i < tipN; i++) TS(tipL[i], x + 5, y + 4 + i * 11, tipC[i]);
    tipN = 0;
}

static void spr(const char **rows, int n, int x, int y, const Color *pal) {
    for (int j = 0; j < n; j++)
        for (int i = 0; rows[j][i]; i++) {
            char c = rows[j][i];
            if (c >= 'a' && c <= 'f') R(x + i, y + j, 1, 1, pal[c - 'a']);
        }
}
static const char *ICO_SCRAP[] = {"..aaa..", ".abbba.", "abbbbca", "abbbbca", "abbbcca", ".accca.", "..aaa.."};
static const char *ICO_SEAL[] = {"...a...", "..aba..", "..aba..", ".abbba.", ".abbca.", "abbbcca", "aaaaaaa"};
static const char *ICO_STAR[] = {"...a...", "..aba..", "aabbbaa", "abbbbca", ".abbca.", ".abaca.", ".aa.aa."};
static const char *ICO_LOCK[] = {"..aaa..", ".a...a.", ".a...a.", "aaaaaaa", "abbbbba", "abbabba", "abbbbba", "aaaaaaa"};
static void ico_cur(int cur, int x, int y) {
    static const Color ps[3][3] = {{{40, 40, 48, 255}, {236, 236, 242, 255}, {170, 172, 184, 255}},
                                   {{16, 36, 70, 255}, {110, 186, 255, 255}, {60, 130, 220, 255}},
                                   {{80, 50, 8, 255}, {255, 214, 80, 255}, {226, 160, 40, 255}}};
    spr(cur == CUR_SCRAP ? ICO_SCRAP : cur == CUR_SEAL ? ICO_SEAL : ICO_STAR, 7, x, y, ps[cur]);
}
static void ico_lock(int x, int y) {
    static const Color p[2] = {{20, 22, 30, 255}, {170, 176, 190, 255}};
    spr(ICO_LOCK, 8, x, y, p);
}

typedef struct { uint8_t r, g, b; } C3;
static const C3 MTOP[MAT_COUNT][3] = {
    {{60, 44, 32}, {54, 40, 28}, {66, 50, 36}},
    {{54, 96, 52}, {48, 88, 48}, {62, 106, 58}},
    {{204, 174, 122}, {194, 164, 114}, {214, 186, 134}},
    {{120, 92, 64}, {110, 84, 58}, {130, 100, 70}},
    {{116, 112, 110}, {102, 98, 98}, {132, 128, 124}},
    {{218, 224, 234}, {206, 212, 226}, {230, 236, 244}},
    {{66, 58, 60}, {56, 50, 54}, {78, 70, 70}},
    {{150, 200, 230}, {134, 186, 220}, {176, 218, 242}},
};
static const C3 MBANK[MAT_COUNT] = {{60, 44, 32}, {96, 72, 46}, {160, 128, 86}, {94, 70, 46}, {84, 80, 80}, {150, 160, 182}, {40, 34, 36}, {96, 150, 196}};
static const C3 BED[6] = {{58, 42, 30}, {94, 72, 50}, {66, 52, 42}, {52, 48, 36}, {34, 26, 26}, {34, 40, 58}};

static uint32_t deco_color(int d, int theme, int br, int bg, int bb) {
    if (theme == THEME_SNOW) {
        switch (d) {
        case 1: return PK(34, 70, 58);
        case 2: return PK(46, 92, 70);
        case 3: return PK(232, 240, 246);
        case 4: return PK(br * 0.78f, bg * 0.8f, bb * 0.86f);
        }
    }
    if (theme == THEME_SAND && d <= 4) {
        switch (d) {
        case 1: return PK(92, 116, 58);
        case 2: return PK(120, 144, 72);
        case 3: return PK(146, 168, 90);
        case 4: return PK(br * 0.8f, bg * 0.76f, bb * 0.7f);
        }
    }
    switch (d) {
    case 1: return PK(30, 68, 36);
    case 2: return PK(42, 88, 44);
    case 3: return PK(72, 122, 60);
    case 4: return PK(br * 0.7f, bg * 0.7f, bb * 0.68f);
    case 5: return PK(150, 146, 140);
    case 6: return PK(98, 94, 92);
    case 7: return theme == THEME_LAVA ? PK(30, 24, 24) : PK(86, 64, 46);
    case 8: return PK(210, 200, 226);
    case 9: return PK(226, 196, 86);
    case 10: return PK(200 + (int)(hsh(br, bg, 3) & 40), 90, 34);
    }
    return PK(br, bg, bb);
}

static uint32_t terrain_color(int p) {
    int x = p % MW, y = p / MW, m = S->mat[p];
    uint32_t h = hsh(x, y, 7);
    int v = (h & 255) < 60 ? 1 : (h & 255) > 215 ? 2 : 0;
    float r, g, b;
    int L1 = y < MH - 1 ? S->land[p + MW] : 1, L2 = y < MH - 2 ? S->land[p + 2 * MW] : 1, L3 = y < MH - 3 ? S->land[p + 3 * MW] : 1;
    int U1 = y > 0 ? S->land[p - MW] : 1;
    if (m == MAT_ROCK) {
        C3 c = MTOP[MAT_ROCK][v];
        r = c.r; g = c.g; b = c.b;
        float dh = (x > 1 && y > 1) ? S->h[p] - S->h[p - 2 * MW - 2] : 0;
        float sh = clampf(dh * 3.f, -18, 18);
        r += sh; g += sh; b += sh;
        int R1 = y < MH - 1 && S->mat[p + MW] != MAT_ROCK, R2 = y < MH - 2 && S->mat[p + 2 * MW] != MAT_ROCK, R3 = y < MH - 3 && S->mat[p + 3 * MW] != MAT_ROCK;
        if (R1) { r = 44; g = 42; b = 44; }
        else if (R2 || R3) { r = 74 + (v * 6); g = 70 + v * 6; b = 70 + v * 6; }
        else if (y > 0 && S->mat[p - MW] != MAT_ROCK) { r += 30; g += 30; b += 28; }
        if ((h >> 9 & 63) == 0) { r -= 14; g -= 14; b -= 14; }
    } else if (S->land[p] && S->reinf[p]) {
        int bx = (x + ((y / 3) & 1) * 2) & 3, by = y % 3;
        float s = (bx == 0 || by == 0) ? 0.7f : 1.f, base = 118.f + (float)(hsh(x >> 2, y / 3, 11) & 15);
        r = base * s + 8; g = (base - 4) * s + 4; b = (base - 9) * s;
        if (!L1) { r *= 0.6f; g *= 0.6f; b *= 0.62f; }
        else if (!L2) { r *= 0.82f; g *= 0.82f; b *= 0.84f; }
        else if (!U1) { r += 36; g += 35; b += 32; }
    } else if (S->land[p]) {
        C3 c = MTOP[m][v];
        r = c.r; g = c.g; b = c.b;
        float rise = S->h[p] - S->fl[p];
        if (rise > 15.3f) { r += 9; g += 11; b += 7; }
        else if (rise < 13.0f) { r -= 4; g -= 4; b -= 3; }
        if (S->theme == THEME_SNOW && m == MAT_SNOW && (h >> 12 & 15) == 0) { r -= 40; g -= 36; b -= 30; }
        if (S->deco[p]) {
            uint32_t dc = deco_color(S->deco[p], S->theme, (int)r, (int)g, (int)b);
            r = (float)(dc & 255); g = (float)(dc >> 8 & 255); b = (float)(dc >> 16 & 255);
        }
        C3 bk = MBANK[m];
        if (!L1) { r = bk.r * 0.62f; g = bk.g * 0.62f; b = bk.b * 0.64f; }
        else if (!L2 || !L3) { float k = !L2 ? 0.86f : 1.f; r = bk.r * k + (v - 1) * 4; g = bk.g * k + (v - 1) * 4; b = bk.b * k + (v - 1) * 3; }
        else if (!U1) { r = fminf(255, r * 1.22f + 10); g = fminf(255, g * 1.22f + 10); b = fminf(255, b * 1.2f + 8); }
        else if ((x > 0 && !S->land[p - 1]) || (x < MW - 1 && !S->land[p + 1])) { r = r * 0.78f + bk.r * 0.22f; g = g * 0.78f + bk.g * 0.22f; b = b * 0.78f + bk.b * 0.22f; }
    } else {
        C3 bc = BED[S->theme];
        r = bc.r; g = bc.g; b = bc.b;
        if (m != MAT_BED) {
            C3 mc = MBANK[m];
            r = r * 0.75f + mc.r * 0.25f; g = g * 0.75f + mc.g * 0.25f; b = b * 0.75f + mc.b * 0.25f;
        }
        float vv = v == 1 ? -4.f : v == 2 ? 4.f : 0.f;
        r += vv; g += vv; b += vv;
        float band = S->dist[p] * 0.42f + (float)(hsh(x >> 3, y >> 3, 5) & 15) * 0.18f;
        int bi = (int)band % 7;
        if (bi == 0) { r *= 0.84f; g *= 0.84f; b *= 0.86f; }
        else if (bi == 3) { r *= 1.06f; g *= 1.06f; b *= 1.05f; }
        if (S->theme == THEME_LAVA && (h & 127) == 0) { r = 150; g = 50; b = 20; }
        if (U1) { r *= 0.55f; g *= 0.55f; b *= 0.6f; }
        else if (y > 1 && S->land[p - 2 * MW]) { r *= 0.72f; g *= 0.72f; b *= 0.76f; }
        else if (y > 2 && S->land[p - 3 * MW]) { r *= 0.88f; g *= 0.88f; b *= 0.9f; }
    }
    return PK((int)r, (int)g, (int)b);
}

static void terrain_all(void) {
    for (int p = 0; p < NPIX; p++) tcol[p] = terrain_color(p);
    for (int i = 0; i < S->ndirty; i++) S->dirty[S->dirtyList[i]] = 0;
    S->ndirty = 0;
}
static void terrain_update(void) {
    for (int i = 0; i < S->ndirty; i++) {
        int p = S->dirtyList[i];
        S->dirty[p] = 0;
        for (int k = -2; k <= 3; k++) {
            int q = p + k * MW;
            if (q >= 0 && q < NPIX) tcol[q] = terrain_color(q);
        }
    }
    S->ndirty = 0;
}

static uint32_t wall_color(int p, int so, int x, int y) {
    int id = S->obj[p];
    Wall *w = (id >= 0 && id < MAXWALLS) ? &G.walls[id] : NULL;
    int edge = 0;
    if (x > 0 && S->solid[p - 1] != so) edge = 1;
    if (x < MW - 1 && S->solid[p + 1] != so) edge = 1;
    if (y > 0 && S->solid[p - MW] != so) edge = 2;
    if (y < MH - 1 && S->solid[p + MW] != so) edge = 3;
    int r, g, b;
    uint32_t hh = hsh(x, y, 9);
    if (so == SO_WALL) {
        r = 168; g = 166; b = 172;
        if (((x + (y / 2) * 3) % 5) == 0 || ((y % 2) == 0 && (hh & 3) == 0)) { r = 136; g = 134; b = 142; }
        if (edge == 2) { r = 214; g = 212; b = 220; }
        else if (edge == 3) { r = 70; g = 68; b = 78; }
        else if (edge == 1) { r = 104; g = 102; b = 112; }
    } else if (so == SO_BARR) {
        r = 150; g = 104; b = 60;
        if ((x + y) % 4 == 0) { r = 112; g = 76; b = 44; }
        if (edge) { r = 74; g = 50; b = 30; }
        if (edge == 2) { r = 184; g = 136; b = 84; }
    } else {
        r = 196; g = 236; b = 252;
        if ((hh & 15) == 0) { r = 255; g = 255; b = 255; }
        if (edge) { r = 130; g = 196; b = 232; }
        if (w && w->lifeMax > 0) {
            float k = clampf(w->life / w->lifeMax, 0, 1), a = 0.45f + 0.55f * k;
            uint32_t t = tcol[p];
            r = (int)(r * a + (t & 255) * (1 - a)); g = (int)(g * a + (t >> 8 & 255) * (1 - a)); b = (int)(b * a + (t >> 16 & 255) * (1 - a));
        }
    }
    if (w && w->hitT > 0) { r += 40; g += 40; b += 40; }
    if (w && w->hpMax > 0 && w->hp < w->hpMax * 0.35f && (hh & 7) == 0) { r -= 40; g -= 40; b -= 40; }
    return PK(r, g, b);
}

static void heat_col(int type, float k, uint32_t hh, float *r, float *g, float *b) {
    switch (type) {
    case HT_FIRE:
        if (k > 0.75f && (hh & 7) < 3) { *r = 255; *g = 244; *b = 196; }
        else if (k > 0.55f) { *r = 252; *g = 206; *b = 76; }
        else if (k > 0.3f) { *r = 246; *g = 150; *b = 44; }
        else { *r = 214; *g = 90; *b = 36; }
        break;
    case HT_LASER:
        if (k > 0.7f && (hh & 7) < 2) { *r = 255; *g = 150; *b = 140; }
        else { *r = 150 + 90 * k; *g = 24 + 20 * k; *b = 28 + 14 * k; }
        break;
    case HT_ELEC:
        if (k > 0.7f && (hh & 7) < 2) { *r = 220; *g = 255; *b = 250; }
        else { *r = 50 + 70 * k; *g = 170 + 60 * k; *b = 170 + 50 * k; }
        break;
    default:
        if ((hh & 3) == 0) { *r = 255; *g = 250; *b = 222; }
        else { *r = 240; *g = 220; *b = 110 + 60 * k; }
        break;
    }
}

static float wTmp[NCELL], wD[NCELL];
static uint8_t wMask[NPIX];

static void water_field(void) {
    const Cell *g = S->g;
    for (int y = 0; y < GH; y++) {
        const Cell *r = g + y * GW;
        float *o = wTmp + y * GW;
        for (int x = 0; x < GW; x++) {
            float a = r[x > 1 ? x - 2 : 0].n, b = r[x > 0 ? x - 1 : 0].n, c = r[x].n, d = r[x < GW - 1 ? x + 1 : GW - 1].n, e = r[x < GW - 2 ? x + 2 : GW - 1].n;
            o[x] = (a + 2 * b + 3 * c + 2 * d + e) * (1.f / 9.f);
        }
    }
    for (int y = 0; y < GH; y++) {
        const float *a = wTmp + (y > 1 ? y - 2 : 0) * GW, *b = wTmp + (y > 0 ? y - 1 : 0) * GW, *c = wTmp + y * GW;
        const float *d = wTmp + (y < GH - 1 ? y + 1 : GH - 1) * GW, *e = wTmp + (y < GH - 2 ? y + 2 : GH - 1) * GW;
        float *o = wD + y * GW;
        for (int x = 0; x < GW; x++) o[x] = (a[x] + 2 * b[x] + 3 * c[x] + 2 * d[x] + e[x]) * (1.f / 9.f);
    }
}

static inline float wd_at(int x, int y) {
    float fx = (x + 0.5f) * 0.5f - 0.5f, fy = (y + 0.5f) * 0.5f - 0.5f;
    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
    float tx = fx - x0, ty = fy - y0;
    int x1 = clampi(x0 + 1, 0, GW - 1), y1 = clampi(y0 + 1, 0, GH - 1);
    x0 = clampi(x0, 0, GW - 1); y0 = clampi(y0, 0, GH - 1);
    float t = wD[y0 * GW + x0] * (1 - tx) + wD[y0 * GW + x1] * tx, u = wD[y1 * GW + x0] * (1 - tx) + wD[y1 * GW + x1] * tx;
    return t * (1 - ty) + u * ty;
}

#define WT 0.15f
static void compose(void) {
    int lava = S->theme == THEME_LAVA;
    static const uint8_t PW[6][3] = {{156, 212, 248}, {96, 166, 230}, {66, 134, 214}, {48, 108, 198}, {38, 88, 178}, {30, 70, 156}};
    static const uint8_t PL[6][3] = {{255, 220, 130}, {252, 168, 64}, {240, 128, 42}, {220, 96, 32}, {196, 70, 26}, {168, 50, 22}};
    const uint8_t (*PAL)[3] = lava ? PL : PW;
    const Cell *gg = S->g;
    int fno = frameNo;
    water_field();
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int p = y * MW + x;
            uint8_t m = 0;
            if (!S->land[p] && S->solid[p] < SO_WALL) {
                float d = wd_at(x, y);
                if (d >= WT) m = 2;
                else if (d >= WT * 0.6f) m = ((x ^ y) & 1) ? 1 : 0;
                if (!m && S->pc[p]) m = 1;
            }
            wMask[p] = m;
        }
    for (int y = 0; y < MH; y++) {
        for (int x = 0; x < MW; x++) {
            int p = y * MW + x;
            int so = S->solid[p];
            if (so >= SO_WALL && so != SO_TURRET) { frameBuf[p] = wall_color(p, so, x, y); continue; }
            uint32_t c = tcol[p];
            int m = wMask[p];
            if (!m) { frameBuf[p] = c; continue; }
            int ci = (y >> 1) * GW + (x >> 1);
            int pc = S->pc[p];
            uint32_t hh = hsh(x, y, fno >> 2);
            float wr, wg, wb, alpha = 1;
            if (m == 1) {
                const uint8_t *k = PAL[1];
                wr = k[0]; wg = k[1]; wb = k[2];
                alpha = pc ? 0.95f : 0.7f;
            } else {
                float d = wd_at(x, y);
                int band = d < 0.3f ? 1 : d < 0.55f ? 2 : d < 0.95f ? 3 : d < 1.6f ? 4 : 5;
                int edge = (x > 0 && wMask[p - 1] != 2) || (x < MW - 1 && wMask[p + 1] != 2) || (y > 0 && wMask[p - MW] != 2) || (y < MH - 1 && wMask[p + MW] != 2);
                if (edge) band = 0;
                else if (band > 1 && ((x > 1 && wMask[p - 2] != 2) || (x < MW - 2 && wMask[p + 2] != 2) || (y > 1 && wMask[p - 2 * MW] != 2) || (y < MH - 2 && wMask[p + 2 * MW] != 2))) band = 1;
                const uint8_t *k = PAL[band];
                wr = k[0]; wg = k[1]; wb = k[2];
                if (pc && !edge) {
                    if ((hh & 7) == 0) { wr = PAL[0][0]; wg = PAL[0][1]; wb = PAL[0][2]; }
                    else { wr = (wr + PAL[band - 1][0]) * 0.5f; wg = (wg + PAL[band - 1][1]) * 0.5f; wb = (wb + PAL[band - 1][2]) * 0.5f; }
                } else if (!edge && (hh & 63) == 0) { wr += 10; wg += 10; wb += 8; }
                const Cell *a = &gg[ci];
                if (a->n > 0.3f && !edge) {
                    float vx = a->mx / a->n, vy = a->my / a->n, sp2 = vx * vx + vy * vy;
                    if (sp2 > 1400.f) {
                        float foam = (sp2 - 1400.f) / 3000.f;
                        if ((float)(hh & 1023) < foam * 260.f) { wr = PAL[0][0]; wg = PAL[0][1]; wb = PAL[0][2]; }
                    }
                }
            }
            int hv = S->cheat[ci];
            if (hv > 8) {
                float k = hv / 255.f, hr, hg, hb;
                heat_col(S->chtype[ci], k, hh, &hr, &hg, &hb);
                float mm = clampf(k * 1.8f, 0, 1);
                wr = lerpf(wr, hr, mm); wg = lerpf(wg, hg, mm); wb = lerpf(wb, hb, mm);
                alpha = fmaxf(alpha, 0.85f * mm);
            }
            float ia = 1.f - alpha;
            frameBuf[p] = PK((int)((c & 255) * ia + wr * alpha), (int)((c >> 8 & 255) * ia + wg * alpha), (int)((c >> 16 & 255) * ia + wb * alpha));
        }
    }
    UpdateTexture(mapTex, frameBuf);
}

#define SPR_ANG 64
#define SPR_R 13
#define SPR_CELL (2 * SPR_R + 1)
static Texture2D sprAtlas, iconAtlas;
static int sprCols, angIdx[MAXTUR];
static Color sprTint = {255, 255, 255, 255};

static void spr_decode(const char *const *rows, uint8_t *out) {
    for (int y = 0; y < SPR_N; y++)
        for (int x = 0; x < SPR_N; x++) {
            const char *q = rows[y][x] == '.' ? NULL : strchr(SPR_CHARS, rows[y][x]);
            out[y * SPR_N + x] = q ? (uint8_t)(q - SPR_CHARS + 1) : 0;
        }
}

static void scale2x(const uint8_t *s, int w, int h, uint8_t *d) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t E = s[y * w + x], B = y > 0 ? s[(y - 1) * w + x] : E, H = y < h - 1 ? s[(y + 1) * w + x] : E;
            uint8_t D = x > 0 ? s[y * w + x - 1] : E, Fr = x < w - 1 ? s[y * w + x + 1] : E;
            uint8_t e0 = E, e1 = E, e2 = E, e3 = E;
            if (B != H && D != Fr) {
                e0 = D == B ? D : E; e1 = B == Fr ? Fr : E;
                e2 = D == H ? D : E; e3 = H == Fr ? Fr : E;
            }
            int o = 4 * y * w + 2 * x;
            d[o] = e0; d[o + 1] = e1; d[o + 2 * w] = e2; d[o + 2 * w + 1] = e3;
        }
}

static Image sprImg, iconImg;
static int visLv[TT_COUNT][5], visSig[TT_COUNT];
static uint8_t fg[SPR_N * SPR_N];
#define FC (SPR_N / 2)
static uint8_t fgget(int x, int y) { return (x >= 0 && y >= 0 && x < SPR_N && y < SPR_N) ? fg[y * SPR_N + x] : 0; }
static void fgset(int x, int y, uint8_t c) { if (x >= 0 && y >= 0 && x < SPR_N && y < SPR_N) fg[y * SPR_N + x] = c; }
static int c_leg(uint8_t q) { return q == SPR_I_LEG || q == SPR_I_LEGT || q == SPR_I_BRLEG || q == SPR_I_BRLEGT; }
static int c_out(uint8_t q) { return q == SPR_I_OUT || q == SPR_I_BRASSO || q == SPR_I_MBO; }
static int c_body(uint8_t q) { return q && !c_out(q) && !c_leg(q); }
static int disc_type(int t) { return t == TT_ARC || t == TT_SINGULARITY; }
static void fg_remap(uint8_t from, uint8_t to) {
    for (int i = 0; i < SPR_N * SPR_N; i++)
        if (fg[i] == from) fg[i] = to;
}
static void fg_outline(void) {
    uint8_t o[SPR_N * SPR_N];
    memcpy(o, fg, sizeof o);
    for (int y = 0; y < SPR_N; y++)
        for (int x = 0; x < SPR_N; x++) {
            if (o[y * SPR_N + x]) continue;
            static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int k = 0; k < 4; k++) {
                int xx = x + D[k][0], yy = y + D[k][1];
                if (xx < 0 || yy < 0 || xx >= SPR_N || yy >= SPR_N) continue;
                uint8_t q = o[yy * SPR_N + xx];
                if (q && !c_out(q)) { fg[y * SPR_N + x] = SPR_I_OUT; break; }
            }
        }
}

static void ft_armor(int t, int lvl) {
    if (disc_type(t)) {
        float r0 = t == TT_ARC ? 7.0f : 5.6f, r1 = t == TT_ARC ? 8.5f : 6.8f, hi = lvl == 1 ? 0.55f : 0.84f;
        for (int y = 0; y < SPR_N; y++)
            for (int x = 0; x < SPR_N; x++) {
                float dx = x - FC + 0.f, dy = y - FC + 0.f, d = sqrtf(dx * dx + dy * dy);
                if (d < r0 || d > r1 || !c_body(fgget(x, y))) continue;
                float sec = fmodf(atan2f(dy, dx) + 2 * PI + PI / 4, PI / 2) / (PI / 2);
                if (sec > 0.16f && sec < hi) fgset(x, y, (sec < 0.23f || sec > hi - 0.07f) ? SPR_I_STEELK : (dy < 0 ? SPR_I_STEEL : SPR_I_STEELD));
            }
        return;
    }
    int x0 = lvl == 1 ? 6 : 4, x1 = lvl == 1 ? 11 : 12;
    for (int x = x0; x <= x1; x++) {
        int yt = 0, yb = SPR_N - 1, edge = x == x0 || x == x1;
        while (yt < FC && !c_body(fgget(x, yt))) yt++;
        while (yb > FC && !c_body(fgget(x, yb))) yb--;
        if (yt < FC - 1) { fgset(x, yt, edge ? SPR_I_STEELK : SPR_I_STEEL); if (lvl == 2) fgset(x, yt + 1, SPR_I_STEELD); }
        if (yb > FC + 1) { fgset(x, yb, edge ? SPR_I_STEELK : SPR_I_STEELD); if (lvl == 2) fgset(x, yb - 1, SPR_I_STEELD); }
    }
    if (lvl == 2) { fg_remap(SPR_I_LEGT, SPR_I_STEEL); fg_remap(SPR_I_BRLEGT, SPR_I_STEEL); }
}

static void ft_speed(int t, int lvl) {
    if (disc_type(t)) {
        float rr = t == TT_ARC ? 7.6f : 6.1f;
        int n = lvl == 1 ? 4 : 8;
        for (int k = 0; k < n; k++) {
            float a = (k + 0.5f) * 2 * PI / n;
            int x = (int)lroundf(FC + cosf(a) * rr), y = (int)lroundf(FC + sinf(a) * rr);
            if (c_body(fgget(x, y))) fgset(x, y, SPR_I_STEELK);
            int x2 = (int)lroundf(FC + cosf(a) * (rr - 1)), y2 = (int)lroundf(FC + sinf(a) * (rr - 1));
            if (lvl == 2 && c_body(fgget(x2, y2))) fgset(x2, y2, SPR_I_F3);
        }
        return;
    }
    int bx = 0;
    while (bx < FC && !c_body(fgget(bx, FC))) bx++;
    for (int y = FC - 2; y <= FC + 2; y++)
        if (c_body(fgget(bx, y))) fgset(bx, y, ((y - FC) & 1) ? SPR_I_STEELK : SPR_I_STEEL);
    if (lvl == 2) {
        for (int y = FC - 2; y <= FC + 2; y += 2) fgset(bx - 1, y, SPR_I_STEELD);
        if (c_body(fgget(bx + 1, FC))) fgset(bx + 1, FC, SPR_I_F3);
    }
}

static void ft_range(int t, int lvl) {
    if (t == TT_ARC) {
        int k0 = 0;
        while (k0 < FC && !fgget(k0, k0)) k0++;
        if (k0 < 3) return;
        fgset(k0 - 1, k0 - 1, SPR_I_STEELD);
        fgset(k0 - 2, k0 - 2, SPR_I_STEEL);
        if (lvl == 1) fgset(k0 - 3, k0 - 3, SPR_I_RED);
        else { fgset(k0 - 3, k0 - 3, SPR_I_REDH); fgset(k0 - 2, k0 - 3, SPR_I_STEEL); fgset(k0 - 3, k0 - 2, SPR_I_STEEL); }
        return;
    }
    int ax = t == TT_SINGULARITY ? FC : FC - 2, yt = 0;
    while (yt < FC && !fgget(ax, yt)) yt++;
    if (yt < 2) return;
    fgset(ax, yt - 1, SPR_I_STEELD);
    if (yt >= 3) fgset(ax, yt - 2, SPR_I_STEEL);
    int top = yt >= 3 ? yt - 3 : yt - 2;
    if (lvl == 1) fgset(ax, top, SPR_I_RED);
    else { fgset(ax - 1, top, SPR_I_STEEL); fgset(ax, top, SPR_I_REDH); fgset(ax + 1, top, SPR_I_STEEL); }
}

static void ft_power(int t, int lvl) {
    switch (t) {
    case TT_REPEATER: fg_remap(SPR_I_REDH, SPR_I_REDW); fg_remap(SPR_I_RED, SPR_I_REDH); break;
    case TT_SCORCHER: fg_remap(SPR_I_F4, SPR_I_F5); fg_remap(SPR_I_F3, SPR_I_F4); fg_remap(SPR_I_F2, SPR_I_F3); fg_remap(SPR_I_F1, SPR_I_F2); break;
    case TT_ARC: fg_remap(SPR_I_CU, SPR_I_CUH); fg_remap(SPR_I_CUD, SPR_I_CU); if (lvl == 2) { fg_remap(SPR_I_EB, SPR_I_EW); fg_remap(SPR_I_EY, SPR_I_F5); } break;
    case TT_LANCE: fg_remap(SPR_I_RED, SPR_I_REDH); fg_remap(SPR_I_REDD, SPR_I_RED); fg_remap(SPR_I_PK, SPR_I_PKH); break;
    case TT_GUST: fg_remap(SPR_I_WB, SPR_I_WB3); fg_remap(SPR_I_WB2, SPR_I_WB); break;
    case TT_HOWITZER:
        for (int y = 0; y < SPR_N; y++)
            for (int x = 0; x < SPR_N; x++)
                if (fgget(x, y) == SPR_I_MBH && sq(x - 11.f) + sq(y - (float)FC) < 4.8f * 4.8f) fgset(x, y, SPR_I_STEEL);
        break;
    case TT_SINGULARITY: fg_remap(SPR_I_PU, SPR_I_PUH); fg_remap(SPR_I_PUD, SPR_I_PU); break;
    }
    if (lvl < 2) return;
    static const uint8_t ACC[TT_COUNT] = {SPR_I_REDW, SPR_I_F4, SPR_I_EW, SPR_I_REDW, SPR_I_WB3, SPR_I_F4, SPR_I_PUW};
    if (disc_type(t)) {
        float rr = t == TT_ARC ? 6.4f : 4.8f;
        for (int k = 0; k < 4; k++) {
            float a = PI / 4 + k * PI / 2;
            int x = (int)lroundf(FC + cosf(a) * rr), y = (int)lroundf(FC + sinf(a) * rr);
            if (c_body(fgget(x, y))) fgset(x, y, ACC[t]);
        }
        return;
    }
    int x = 13, yt = 0, yb = SPR_N - 1;
    while (yt < FC && !c_body(fgget(x, yt))) yt++;
    while (yb > FC && !c_body(fgget(x, yb))) yb--;
    if (yt < FC - 1) fgset(x, yt + 1, ACC[t]);
    if (yb > FC + 1) fgset(x, yb - 1, ACC[t]);
}

static void ft_mastery(void) {
    fg_remap(SPR_I_NAVYH, SPR_I_GOLDH);
    fg_remap(SPR_I_BRASSH, SPR_I_GOLDH);
    fg_remap(SPR_I_MBH, SPR_I_GOLDH);
    fg_remap(SPR_I_LEGT, SPR_I_GOLD);
    fg_remap(SPR_I_BRLEGT, SPR_I_GOLD);
    fg_remap(SPR_I_STEELK, SPR_I_GOLDD);
}

static void spr_compose(int t, int b, int f, int legs) {
    spr_decode(legs ? SPR_DATA[t][b][f] : SPR_ICON[t][b][f], fg);
    const int *v = visLv[t];
    if (v[1]) ft_power(t, v[1]);
    if (v[0]) ft_armor(t, v[0]);
    if (v[2]) ft_speed(t, v[2]);
    if (v[3]) ft_range(t, v[3]);
    fg_outline();
    if (v[4]) ft_mastery();
}

static int nrank(const char *pre, const char *suf) {
    char k[32];
    snprintf(k, sizeof k, "%s%s", pre, suf);
    for (int i = 0; i < NNODES; i++)
        if (!strcmp(NODES[i].key, k)) return NODES[i].rank;
    return 0;
}

static void vis_compute(int t, int v[5]) {
    static const char *TK[TT_COUNT] = {"rep", "sco", "arc", "lan", "gus", "how", "sin"};
    int hp = nrank(TK[t], "_hp") + nrank(TK[t], "_hp2"), dm = nrank(TK[t], "_dmg") + nrank(TK[t], "_dmg2");
    int rt = nrank(TK[t], "_rate") + nrank(TK[t], "_rate2"), rg = nrank(TK[t], "_rng") + nrank(TK[t], "_rng2");
    v[0] = hp >= 5 ? 2 : hp >= 2 ? 1 : 0;
    v[1] = dm >= 9 ? 2 : dm >= 3 ? 1 : 0;
    v[2] = rt >= 7 ? 2 : rt >= 2 ? 1 : 0;
    v[3] = rg >= 6 ? 2 : rg >= 2 ? 1 : 0;
    v[4] = nrank(TK[t], "_mast") > 0;
}

static void spr_build_type(int t) {
    const int S8 = SPR_N * 8;
    Color *ap = sprImg.data, *ip = iconImg.data;
    static uint8_t b2[4 * SPR_N * SPR_N], b4[16 * SPR_N * SPR_N], b8[64 * SPR_N * SPR_N];
    for (int b = 0; b < 3; b++)
        for (int f = 0; f < SPR_FR; f++) {
            spr_compose(t, b, f, 1);
            scale2x(fg, SPR_N, SPR_N, b2);
            scale2x(b2, SPR_N * 2, SPR_N * 2, b4);
            scale2x(b4, SPR_N * 4, SPR_N * 4, b8);
            for (int k = 0; k < SPR_ANG; k++) {
                double an = k * 2 * 3.14159265358979 / SPR_ANG, ca = cos(an), sa = sin(an);
                int ci = ((t * 3 + b) * SPR_FR + f) * SPR_ANG + k, ox = ci % sprCols * SPR_CELL, oy = ci / sprCols * SPR_CELL;
                for (int dy = -SPR_R; dy <= SPR_R; dy++)
                    for (int dx = -SPR_R; dx <= SPR_R; dx++) {
                        double sx = dx * ca + dy * sa, sy = -dx * sa + dy * ca;
                        int u = (int)floor((sx + SPR_N / 2 + 0.5) * 8), v = (int)floor((sy + SPR_N / 2 + 0.5) * 8);
                        uint8_t q = (u < 0 || v < 0 || u >= S8 || v >= S8) ? 0 : b8[v * S8 + u];
                        ap[(oy + dy + SPR_R) * sprImg.width + ox + dx + SPR_R] = q ? (Color){SPR_PAL[q][0], SPR_PAL[q][1], SPR_PAL[q][2], 255} : BLANK;
                    }
            }
            spr_compose(t, b, f, 0);
            int ii = ((t * 3 + b) * SPR_FR + f) * SPR_N;
            for (int y = 0; y < SPR_N; y++)
                for (int x = 0; x < SPR_N; x++) {
                    uint8_t q = fg[y * SPR_N + x];
                    ip[y * iconImg.width + ii + x] = q ? (Color){SPR_PAL[q][0], SPR_PAL[q][1], SPR_PAL[q][2], 255} : BLANK;
                }
        }
}

static int vis_sig(const int v[5]) { return v[0] | v[1] << 2 | v[2] << 4 | v[3] << 6 | v[4] << 8; }

static void spr_build(void) {
    const int total = TT_COUNT * 3 * SPR_FR * SPR_ANG;
    sprCols = 2048 / SPR_CELL;
    sprImg = GenImageColor(sprCols * SPR_CELL, (total + sprCols - 1) / sprCols * SPR_CELL, BLANK);
    iconImg = GenImageColor(TT_COUNT * 3 * SPR_FR * SPR_N, SPR_N, BLANK);
    for (int t = 0; t < TT_COUNT; t++) {
        vis_compute(t, visLv[t]);
        visSig[t] = vis_sig(visLv[t]);
        spr_build_type(t);
    }
    sprAtlas = LoadTextureFromImage(sprImg);
    iconAtlas = LoadTextureFromImage(iconImg);
    SetTextureFilter(sprAtlas, TEXTURE_FILTER_POINT);
    SetTextureFilter(iconAtlas, TEXTURE_FILTER_POINT);
}

static void spr_refresh(void) {
    int changed = 0;
    for (int t = 0; t < TT_COUNT; t++) {
        vis_compute(t, visLv[t]);
        int sg = vis_sig(visLv[t]);
        if (sg == visSig[t]) continue;
        visSig[t] = sg;
        spr_build_type(t);
        changed = 1;
    }
    if (!changed) return;
    UpdateTexture(sprAtlas, sprImg.data);
    UpdateTexture(iconAtlas, iconImg.data);
}

static int turret_frame(int type, int build, float spin, int firing) {
    switch (type) {
    case TT_REPEATER: return firing ? (frameNo / 2) & 3 : (frameNo / 24) & 3;
    case TT_SCORCHER: return firing ? (frameNo / 2) & 3 : (frameNo / 6) & 3;
    case TT_ARC: return (frameNo / 4) & 3;
    case TT_LANCE: return firing ? (frameNo / 3) & 3 : (frameNo / 12) & 3;
    case TT_GUST: return (int)floorf(spin / (build == 1 ? PI / 4 : PI / 2)) & 3;
    case TT_SINGULARITY: return (int)floorf(spin / (PI / 6)) & 3;
    }
    return 0;
}

static int ang_index(float ang) {
    int k = (int)lroundf(ang / (2 * PI) * SPR_ANG) % SPR_ANG;
    return k < 0 ? k + SPR_ANG : k;
}

static void turret_blit(int type, int build, int fr, int k, int ix, int iy, float alpha) {
    int ci = ((type * 3 + build) * SPR_FR + fr) * SPR_ANG + k;
    Rectangle src = {(float)(ci % sprCols * SPR_CELL), (float)(ci / sprCols * SPR_CELL), SPR_CELL, SPR_CELL};
    alpha = clampf(alpha, 0, 1);
    DrawTextureRec(sprAtlas, src, (Vector2){(float)(ix - SPR_R + 1), (float)(iy - SPR_R + 1)}, (Color){0, 0, 0, (unsigned char)(80 * alpha)});
    DrawTextureRec(sprAtlas, src, (Vector2){(float)(ix - SPR_R), (float)(iy - SPR_R)}, CA(sprTint, alpha));
}

static void draw_turret(int type, int build, float x, float y, float ang, float spin, float alpha, int firing, int legs) {
    int ix = (int)floorf(x), iy = (int)floorf(y), fr = turret_frame(type, build, spin, firing);
    if (legs) { turret_blit(type, build, fr, ang_index(ang), ix, iy, alpha); return; }
    Rectangle src = {(float)(((type * 3 + build) * SPR_FR + fr) * SPR_N), 0, SPR_N, SPR_N};
    DrawTextureRec(iconAtlas, src, (Vector2){(float)(ix - SPR_N / 2), (float)(iy - SPR_N / 2)}, CA(sprTint, alpha));
}

static void draw_ability_icon(int a, int x, int y, float alpha) {
    switch (a) {
    case AB_METEOR:
        R(x + 7, y + 1, 2, 2, CA((Color){255, 220, 120, 255}, alpha * 0.6f));
        R(x + 6, y + 3, 2, 2, CA((Color){255, 170, 60, 255}, alpha * 0.8f));
        DrawCircle(x + 4, y + 6, 3.f, CA((Color){255, 120, 40, 255}, alpha));
        R(x + 3, y + 5, 2, 2, CA((Color){255, 230, 150, 255}, alpha));
        break;
    case AB_ICEDAM:
        DrawTriangle((Vector2){(float)x + 5, (float)y}, (Vector2){(float)x + 1, (float)y + 5}, (Vector2){(float)x + 9, (float)y + 5}, CA((Color){200, 240, 255, 255}, alpha));
        DrawTriangle((Vector2){(float)x + 1, (float)y + 5}, (Vector2){(float)x + 5, (float)y + 10}, (Vector2){(float)x + 9, (float)y + 5}, CA((Color){120, 196, 236, 255}, alpha));
        break;
    case AB_SKYBOLT: {
        Vector2 a0 = {(float)x + 6, (float)y}, a1 = {(float)x + 3, (float)y + 5}, a2 = {(float)x + 6, (float)y + 5}, a3 = {(float)x + 3, (float)y + 10};
        DrawLineEx(a0, a1, 2, CA((Color){255, 240, 120, 255}, alpha));
        DrawLineEx(a1, a2, 2, CA((Color){255, 240, 120, 255}, alpha));
        DrawLineEx(a2, a3, 2, CA((Color){255, 250, 200, 255}, alpha));
        break;
    }
    case AB_BACKWASH:
        for (int k = 0; k < 7; k++) {
            float an = PI * 0.15f + k * 0.2f;
            R(x + 5 + (int)(cosf(an) * 4), y + 5 - (int)(sinf(an) * 4), 2, 2, CA((Color){120, 200, 255, 255}, alpha));
        }
        R(x, y + 4, 3, 1, CA((Color){200, 240, 255, 255}, alpha));
        R(x + 1, y + 3, 1, 3, CA((Color){200, 240, 255, 255}, alpha));
        break;
    }
}

static const char *HOUSE[] = {"..aaa..", ".abbba.", "abbbbba", "acccccc", ".ddedd.", ".ddedd."};
static const char *WELL[] = {"aaaaa", ".b.b.", "cdddc", "ceeec", ".ccc."};
static void draw_camp(float fx, float fy, float rr, float hit, float flood) {
    int cx = (int)fx, cy = (int)fy, r = (int)rr;
    float fl = clampf(flood, 0, 1), panic = clampf(hit * 4 + fl * 1.2f, 0, 1);
    DrawCircle(cx, cy + 1, r + 2.f, (Color){52, 36, 22, 255});
    DrawCircle(cx, cy, r + 1.f, (Color){120, 88, 54, 255});
    DrawCircle(cx, cy, r - 0.5f, (Color){206, 178, 128, 255});
    for (int k = 0; k < 9; k++) {
        int px = cx + (int)((hsh(k, cx, 1) % (unsigned)(2 * r)) - r) * 2 / 3, py = cy + (int)((hsh(k, cy, 2) % (unsigned)(2 * r)) - r) * 2 / 3;
        R(px, py, 2, 1, (Color){190, 160, 112, 255});
    }
    int lava = S->theme == THEME_LAVA;
    Color wc = lava ? (Color){214, 70, 24, 255} : (Color){38, 98, 198, 255}, hc = lava ? (Color){255, 196, 80, 255} : (Color){168, 214, 250, 255};
    if (fl > 0.01f) {
        DrawCircle(cx, cy, r - 0.5f, CA(wc, (40 + 190 * fl) / 255.f));
        int nr = 3 + (int)(fl * 9);
        for (int k = 0; k < nr; k++) {
            float a = (hsh(k, cx, 7) % 628) / 100.f + T * 0.4f * ((k & 1) ? 1 : -1), d = (hsh(k, cy, 8) % 100) / 100.f * (r - 4);
            int px = cx + (int)(cosf(a) * d), py = cy + (int)(sinf(a) * d), len = 2 + (int)(1.5f + 1.5f * sinf(T * 2.3f + k));
            R(px - len / 2, py, len, 1, CA(hc, (80 + 110 * fl) / 255.f));
        }
    }
    int posts = r * 3;
    for (int k = 0; k < posts; k++) {
        float a = k * 2 * PI / posts;
        int px = cx + (int)roundf(cosf(a) * r), py = cy + (int)roundf(sinf(a) * r);
        R(px - 1, py - 1, 2, 2, (Color){96, 66, 38, 255});
        R(px - 1, py - 1, 1, 1, (Color){168, 128, 82, 255});
    }
    static const Color hp[5] = {{122, 84, 34, 255}, {206, 160, 78, 255}, {160, 116, 50, 255}, {128, 92, 60, 255}, {50, 34, 24, 255}};
    int hx[4] = {-8, 1, -3, 5}, hy[4] = {-8, -9, 0, -1};
    int nh = r >= 14 ? 4 : 3;
    for (int k = 0; k < nh; k++) spr(HOUSE, 6, cx + hx[k], cy + hy[k] + (k >= 2 ? 1 : 0), hp);
    static const Color wp[5] = {{96, 66, 38, 255}, {120, 88, 54, 255}, {132, 132, 140, 255}, {92, 92, 100, 255}, {70, 140, 220, 255}};
    spr(WELL, 5, cx - 9, cy + 4, wp);
    if (((frameNo / 20) & 3) == 0) R(cx - 7, cy + 7, 1, 1, (Color){190, 230, 255, 255});
    static const Color shirt[5] = {{200, 60, 50, 255}, {60, 120, 200, 255}, {70, 160, 80, 255}, {220, 190, 60, 255}, {230, 230, 230, 255}};
    for (int k = 0; k < 5; k++) {
        float sp = 1 + panic * 3.5f, a = T * (0.25f + k * 0.07f) * sp + k * 1.7f, rr2 = (r - 5) * (0.4f + 0.5f * sinf(T * 0.3f * sp + k));
        int vx = cx + (int)(cosf(a) * rr2), vy = cy + 3 + (int)(sinf(a * 1.3f) * rr2 * 0.6f);
        if (panic > 0.3f && ((frameNo / 3 + k) & 1)) vy--;
        R(vx, vy, 1, 1, (Color){240, 200, 160, 255});
        R(vx, vy + 1, 1, 1, shirt[k]);
    }
    int fx2 = cx + r - 3, fy2 = cy - r - 5;
    R(fx2, fy2, 1, 9, (Color){60, 44, 30, 255});
    int wv = (frameNo / 8) % 2;
    R(fx2 + 1, fy2, 5, 3, (Color){230, 60, 50, 255});
    R(fx2 + 5, fy2 + wv, 1, 2, (Color){180, 40, 36, 255});
    if (fl > 0.45f) {
        float k = (fl - 0.45f) / 0.55f;
        DrawCircle(cx, cy, r - 1.f, CA(LIT(wc, -8), 170 * k / 255.f));
        for (int q = 0; q < 4; q++) {
            float a = q * 1.57f + T * 0.5f;
            R(cx + (int)(cosf(a) * (r - 5)), cy + (int)(sinf(a) * (r - 6)), 3, 1, CA(hc, 160 * k / 255.f));
        }
    }
    if (hit > 0) {
        float k = clampf(hit / 0.25f, 0, 1);
        DrawCircleLines(cx, cy, r + 2 + (1 - k) * 4, CA(lava ? hc : (Color){196, 234, 255, 255}, k * 0.75f));
    }
}

static void world_to_screen(float wx, float wy, float *sx, float *sy) {
    *sx = (wx - camX) * camZ + SW / 2.f;
    *sy = (wy - camY) * camZ + MAPY + MH / 2.f;
}
static void screen_to_world(float sx, float sy, float *wx, float *wy) {
    *wx = (sx - SW / 2.f) / camZ + camX;
    *wy = (sy - MAPY - MH / 2.f) / camZ + camY;
}
static void cam_clamp(void) {
    float hw = MW / 2.f / camZ, hh = MH / 2.f / camZ;
    camX = clampf(camX, hw, MW - hw);
    camY = clampf(camY, hh, MH - hh);
    camX = roundf(camX * camZ) / camZ;
    camY = roundf(camY * camZ) / camZ;
}

static void draw_world_objects(void) {
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive || t->type != TT_SINGULARITY || t->act <= 0 || t->fall > 0) continue;
        float k = clampf(t->act / 0.4f, 0, 1);
        DrawCircle((int)t->tx, (int)t->ty, 5.f + k * 1.5f, (Color){12, 4, 22, 255});
        DrawCircleLines((int)t->tx, (int)t->ty, 6.f + sinf(T * 12) * 0.8f, (Color){200, 140, 255, 255});
        DrawCircleLines((int)t->tx, (int)t->ty, t->s2 * (0.7f + 0.3f * fmodf(T * 1.7f, 1.f)), (Color){160, 110, 240, 70});
    }
    for (int k = 0; k < G.L.ncamps; k++) {
        float flood = G.L.campHPMax > 0 ? 1 - G.L.campHP / G.L.campHPMax : 0;
        draw_camp(G.L.camps[k].x, G.L.camps[k].y, G.L.camps[k].r, G.campHitT, flood);
    }
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive) continue;
        float al = 1, dy = 0;
        if (t->fall > 0) { al = 1 - t->fall; dy = t->fall * 3; }
        float af = t->ang / (2 * PI) * SPR_ANG, d = af - angIdx[i];
        d -= SPR_ANG * floorf(d / SPR_ANG + 0.5f);
        if (fabsf(d) > 0.75f) angIdx[i] = ang_index(t->ang);
        int ix = (int)floorf(t->x), iy = (int)floorf(t->y);
        turret_blit(t->type, t->build, turret_frame(t->type, t->build, t->spin, t->firing), angIdx[i], ix, (int)floorf(t->y + dy), al);
        if (t->fall > 0) DrawCircle(ix, (int)(t->y + dy), 9.f * t->fall + 3, CA((Color){120, 190, 255, 255}, 0.5f * (1 - t->fall)));
        if (t->hitT > 0 && t->fall <= 0) DrawCircle(ix, iy, 6.f, (Color){180, 220, 255, 70});
        if (t->fall <= 0 && t->hp < t->hpMax * 0.999f) {
            float k = clampf(t->hp / t->hpMax, 0, 1);
            R(ix - 6, iy + 10, 12, 2, (Color){20, 20, 24, 255});
            R(ix - 6, iy + 10, (int)(12 * k + 0.5f), 2, k > 0.5f ? UI_GOOD : k > 0.25f ? UI_GOLD : UI_BAD);
        }
        if (t->warm > 0 && t->fall <= 0 && G.L.started) {
            float k = 1 - clampf(t->warm / (1.0f * ST.moveTime), 0, 1);
            R(ix - 6, iy - 12, 12, 2, (Color){20, 20, 24, 255});
            R(ix - 6, iy - 12, (int)(12 * k), 2, UI_GOLD);
        }
    }
    for (int i = 0; i < G.npel; i++) {
        Pellet *p = &G.pel[i];
        R((int)p->x, (int)p->y, 1, 1, (Color){255, 248, 190, 255});
        R((int)(p->x - p->vx * 0.008f), (int)(p->y - p->vy * 0.008f), 1, 1, (Color){255, 220, 120, 140});
    }
    for (int i = 0; i < G.nsh; i++) {
        Shell *s = &G.sh[i];
        float k = s->t / s->T, x = lerpf(s->sx, s->tx, k), y = lerpf(s->sy, s->ty, k), hgt = sinf(k * PI) * (10 + s->T * 14);
        R((int)x, (int)y, 2, 1, (Color){0, 0, 0, 90});
        DrawCircle((int)x, (int)(y - hgt), 1.6f, (Color){40, 40, 40, 255});
        R((int)x - 1, (int)(y - hgt) - 1, 1, 1, (Color){150, 150, 150, 255});
    }
    for (int i = 0; i < G.nst; i++) {
        Strike *s = &G.st[i];
        float k = s->t / s->T;
        DrawCircleLines((int)s->x, (int)s->y, s->r * (s->kind ? 0.4f : 1.f), CA(s->kind ? (Color){255, 255, 180, 255} : (Color){255, 120, 40, 255}, 0.5f + 0.5f * sinf(T * 30)));
        if (s->kind == 0) {
            float x = s->x + (1 - k) * 90, y = s->y - (1 - k) * 160;
            DrawCircle((int)x, (int)y, 3.5f, (Color){255, 140, 40, 255});
            DrawCircle((int)x, (int)y, 2.f, (Color){255, 230, 150, 255});
        }
    }
    for (int i = 0; i < G.nrg; i++) {
        Ring *g = &G.rg[i];
        float k = 1 - g->life / g->lifeMax;
        if (g->kind == 4) {
            float rr = g->r * (0.55f + 0.6f * k);
            Color c = k < 0.25f ? (Color){255, 252, 230, 255} : k < 0.55f ? (Color){255, 226, 110, 255} : (Color){246, 160, 60, 255};
            c.a = (unsigned char)(255 * (1 - k * k));
            int R0 = (int)ceilf(rr);
            for (int yy = -R0; yy <= R0; yy++)
                for (int xx = -R0; xx <= R0; xx++) {
                    float d2 = (float)(xx * xx + yy * yy);
                    if (d2 > rr * rr) continue;
                    if (d2 > (rr - 1.5f) * (rr - 1.5f) && (hsh(xx, yy, i) & 1)) continue;
                    R((int)g->x + xx, (int)g->y + yy, 1, 1, c);
                }
            continue;
        }
        Color c = g->kind == 0 ? (Color){255, 170, 70, 255} : g->kind == 1 ? (Color){200, 236, 255, 255} : g->kind == 2 ? (Color){255, 255, 200, 255} : (Color){190, 130, 255, 255};
        DrawCircleLines((int)g->x, (int)g->y, g->r * (0.3f + 0.7f * k), CA(c, 1 - k));
    }
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        if (f->kind != 9) continue;
        float k = f->life / f->lifeMax;
        DrawCircle((int)f->x, (int)f->y, 1.5f + (1 - k) * 2.5f, (Color){62, 56, 58, (unsigned char)(110 * fminf(1, k * 1.5f) * fminf(1, (1 - k) * 6))});
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive || t->type != TT_SCORCHER || !t->firing || t->fall > 0) continue;
        float ca = cosf(t->ang), sa = sinf(t->ang), ox = t->x + ca * 8, oy = t->y + sa * 8;
        float Lmax = t->range;
        for (int k = 0; k < S->ncamp; k++) {
            float dx = S->cx[k] - ox, dy = S->cy[k] - oy, along = dx * ca + dy * sa, perp2 = dx * dx + dy * dy - along * along, rr = S->cr[k] + 4;
            if (along > 0 && perp2 < rr * rr) Lmax = fminf(Lmax, along - sqrtf(rr * rr - perp2));
        }
        if (Lmax < 3) continue;
        for (int q = 0; q < 2; q++) {
            float L = fminf(Lmax, t->range * (q ? 0.42f : 0.72f) * (0.9f + 0.1f * sinf(T * 41 + i * 3 + q))), h = t->s1 * PI / 180 * (q ? 0.32f : 0.6f);
            Vector2 a = {ox, oy}, b = {ox + cosf(t->ang - h) * L, oy + sinf(t->ang - h) * L}, c = {ox + cosf(t->ang + h) * L, oy + sinf(t->ang + h) * L};
            Color col = q ? (Color){255, 220, 140, 70} : (Color){255, 110, 30, 46};
            DrawTriangle(a, b, c, col);
            DrawTriangle(a, c, b, col);
        }
    }
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        if (f->kind != 3 && f->kind != 8) continue;
        float k = f->life / f->lifeMax;
        if (f->kind == 3) DrawCircle((int)f->x, (int)f->y, 1.5f + (1 - k) * 2.5f, (Color){255, 100, 24, (unsigned char)(10 + 34 * k)});
        else DrawCircle((int)f->x, (int)f->y, 1.5f, (Color){255, 160, 50, (unsigned char)(70 * k)});
    }
    EndBlendMode();
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        if (f->kind == 9) continue;
        float k = f->life / f->lifeMax;
        Color c = C(f->col);
        int sz = 1;
        if (f->kind == 3) {
            c = k > 0.75f ? (Color){255, 248, 206, 255} : k > 0.5f ? (Color){255, 216, 84, 255} : k > 0.28f ? (Color){255, 142, 40, 255} : (Color){206, 66, 28, 255};
            c.a = (unsigned char)(255 * fminf(1, k / 0.28f));
            sz = k > 0.75f ? 1 : 2;
        } else if (f->kind == 8) {
            c = ((frameNo + i) & 2) ? (Color){255, 244, 180, 255} : (Color){255, 170, 60, 255};
            c.a = (unsigned char)(255 * fminf(1, k * 2));
        } else if (f->kind == 1) c.a = (unsigned char)(c.a * k);
        else if (f->kind == 6 || f->kind == 7) c.a = (unsigned char)(c.a * fminf(1, k * 2));
        else c.a = (unsigned char)(c.a * fminf(1, k * 3));
        if (f->kind == 1 && k > 0.5f) sz = 2;
        R((int)f->x - sz / 2, (int)f->y - sz / 2, sz, sz, c);
    }
    for (int i = 0; i < G.nln; i++) {
        Line *l = &G.ln[i];
        float k = l->life / l->lifeMax;
        Color c = C(l->col);
        Vector2 a = {l->x0, l->y0}, b = {l->x1, l->y1};
        if (l->kind == 0) {
            DrawLineEx(a, b, 3.f * k + 1.5f, CA(c, 0.55f * k));
            DrawLineEx(a, b, 1.f, CA((Color){255, 236, 230, 255}, k));
        } else {
            float dx = b.x - a.x, dy = b.y - a.y, L = sqrtf(dx * dx + dy * dy) + 0.01f;
            int segs = (int)(L / 5) + 1;
            Vector2 prev = a;
            uint32_t s = (uint32_t)l->seed * 2654435761u;
            for (int q = 1; q <= segs; q++) {
                float t = (float)q / segs;
                s ^= s << 13; s ^= s >> 17; s ^= s << 5;
                float j = (q == segs) ? 0 : ((s & 255) / 255.f - 0.5f) * (l->kind == 2 ? 8.f : 4.f);
                Vector2 cur = {a.x + dx * t - dy / L * j, a.y + dy * t + dx / L * j};
                if (l->kind == 2) DrawLineEx(prev, cur, 3, CA(c, 0.3f * k));
                DrawLineEx(prev, cur, 1, CA(c, k));
                prev = cur;
            }
        }
    }
    if (G.backwashT > 0) R(0, 0, MW, MH, (Color){120, 200, 255, (unsigned char)(26 + 18 * sinf(T * 10))});
    if (G.flash > 0) R(0, 0, MW, MH, (Color){255, 255, 240, (unsigned char)(clampf(G.flash, 0, 0.4f) * 300)});
}

static void present_world(void) {
    float vw = MW / camZ, vh = MH / camZ;
    Rectangle src = {camX - vw / 2, MH - (camY + vh / 2), vw, -vh};
    BeginScissorMode(0, MAPY, SW, MH);
    DrawTexturePro(worldRT.texture, src, (Rectangle){shakeX, MAPY + shakeY, (float)SW, (float)MH}, (Vector2){0, 0}, 0, WHITE);
    EndScissorMode();
}

static void ui_currency_bar(int right, int y) {
    char b[3][32];
    int w[3], tot = 0;
    for (int c = 0; c < 3; c++) {
        snprintf(b[c], 32, "%s", fmtn(SV.cur[c]));
        w[c] = TW(b[c]) + 12;
        tot += w[c] + 6;
    }
    int x = right - tot;
    for (int c = 0; c < 3; c++) {
        ico_cur(c, x, y + 1);
        TS(b[c], x + 10, y, c == CUR_SCRAP ? UI_SCRAP : c == CUR_SEAL ? UI_SEAL : UI_GOLD);
        x += w[c] + 6;
    }
}

static void say(const char *s) { snprintf(toast, sizeof toast, "%s", s); toastT = 2.5f; }
static int level_unlocked(int l) { return l == 0 || SV.clr[l - 1][0] || SV.dev; }

static void build_thumbs(void) {
    LevelRun tmp;
    for (int l = 0; l < NLEVELS; l++) {
        level_generate(l, 0, &tmp);
        terrain_all();
        Image im = GenImageColor(128, 62, BLACK);
        Color *px = (Color *)im.data;
        for (int y = 0; y < 62; y++)
            for (int x = 0; x < 128; x++) {
                int p = (y * 5 + 2) * MW + x * 5 + 2;
                uint32_t c = tcol[p];
                Color cc = {(unsigned char)(c & 255), (unsigned char)(c >> 8 & 255), (unsigned char)(c >> 16 & 255), 255};
                if (!S->land[p] && !S->solid[p]) cc = l == 7 ? (Color){220, 100, 34, 255} : (Color){52, 100, 172, 255};
                px[y * 128 + x] = cc;
            }
        for (int k = 0; k < tmp.ncamps; k++) {
            int cx = (int)(tmp.camps[k].x / 5), cy = (int)(tmp.camps[k].y / 5);
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++)
                    if (dx * dx + dy * dy <= 5 && cx + dx >= 0 && cx + dx < 128 && cy + dy >= 0 && cy + dy < 62)
                        px[(cy + dy) * 128 + cx + dx] = dx * dx + dy * dy >= 4 ? (Color){90, 62, 36, 255} : (Color){214, 186, 132, 255};
        }
        thumbs[l] = LoadTextureFromImage(im);
        UnloadImage(im);
    }
}

static float autoTarget = 80;
static int auto_spot(int type, float *ox, float *oy, float *aim) {
    float best = 1e9f;
    int found = 0;
    for (int k = 0; k < 2500; k++) {
        int x = 8 + (int)(frand() * (MW - 16)), y = 8 + (int)(frand() * (MH - 16));
        int p = y * MW + x;
        if (!S->land[p] || S->solid[p]) continue;
        float d = S->dist[p];
        if (d > 2000) continue;
        int nearW = 0, bx = 0, by = 0;
        float bdist = 1e9f;
        for (int q = 0; q < 24; q++) {
            float a = q * 2 * PI / 24;
            for (float r = 7; r <= 14; r += 3.5f) {
                int xx = x + (int)(cosf(a) * r), yy = y + (int)(sinf(a) * r);
                if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) continue;
                int pp = yy * MW + xx;
                if (!S->land[pp] && !S->solid[pp]) {
                    nearW++;
                    if (r < bdist) { bdist = r; bx = xx; by = yy; }
                }
            }
        }
        if (nearW < 4) continue;
        if (!turret_can_place(type, x, y)) continue;
        float sc = fabsf(d - autoTarget) + frand() * 30;
        if (type == TT_HOWITZER) sc = fabsf(d - autoTarget * 0.6f) + frand() * 40;
        if (sc < best) {
            best = sc; *ox = (float)x; *oy = (float)y;
            int bp = by * MW + bx;
            if (type == TT_LANCE || type == TT_GUST) {
                float ux = (float)bx, uy = (float)by;
                for (int q = 0; q < (type == TT_LANCE ? 70 : 30); q++) {
                    int pp = (int)uy * MW + (int)ux;
                    float fx2 = S->fdx[pp], fy2 = S->fdy[pp];
                    if (fx2 == 0 && fy2 == 0) break;
                    float nx2 = ux - fx2, ny2 = uy - fy2;
                    if (nx2 < 1 || ny2 < 1 || nx2 >= MW - 1 || ny2 >= MH - 1) break;
                    ux = nx2; uy = ny2;
                }
                *aim = atan2f(uy - y, ux - x);
            } else *aim = atan2f((float)by - y, (float)bx - x);
            (void)bp;
            found = 1;
        }
    }
    return found;
}

static void auto_place(const int *types, int n) {
    for (int i = 0; i < n; i++) {
        float x = 0, y = 0, aim = 0;
        autoTarget = 50.f + (float)(i % 6) * 45.f;
        if (auto_spot(types[i], &x, &y, &aim)) {
            int id = turret_place(types[i], 0, (int)x, (int)y, aim);
            if (id >= 0 && types[i] == TT_SINGULARITY) {
                Turret *t = &G.tur[id];
                float bx = x, by = y;
                for (float r = 6; r < 40; r += 1) {
                    int xx = (int)(x + cosf(aim) * r), yy = (int)(y + sinf(aim) * r);
                    if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) break;
                    bx = (float)xx; by = (float)yy;
                    if (!S->land[yy * MW + xx] && r > 10) { bx += cosf(aim) * 5; by += sinf(aim) * 5; break; }
                }
                t->tx = bx; t->ty = by;
            }
        }
    }
}

static void demo_start(void) {
    game_start_level(11, MODE_NORMAL);
    terrain_all();
    rng_seed(99);
    int types[] = {TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_HOWITZER, TT_SCORCHER, TT_LANCE, TT_REPEATER};
    auto_place(types, 8);
    G.L.started = 1;
    G.L.t = 60;
    sim_build_lists();
    int mute = g_sfxMute;
    g_sfxMute = 1;
    for (int i = 0; i < 60 * 14; i++) game_update(1 / 60.f);
    g_sfxMute = mute;
    terrain_update();
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
}

static void enter_level(int l, int mode) {
    warned = 0; warnT = 0;
    music_level(l);
    spr_refresh();
    curLevel = l; curMode = mode;
    game_start_level(l, mode);
    terrain_all();
    scene = SC_PLAY;
    tool = TOOL_NONE; selTurret = -1; aimTurret = -1; wallStage = 0; freeWall = 0; carryHP = -1;
    paused = 0; pauseMenu = 0; resultsDone = 0; speedIdx = 0; simAcc = 0; prevSurge = -1;
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    if (!SV.seenTips) helpOpen = 1;
}

static void grant_rewards(void) {
    LevelRun *L = &G.L;
    int lv = L->level, md = L->mode;
    double kills = S->killed;
    rwScrap = (float)(kills * L->scrapPerDrop * ST.scrap * (md == MODE_HORDE ? 1.4 : 1.0));
    if (L->won) rwScrap += L->clearBonus * (1 + ST.bounty) * (md == MODE_CHALLENGE ? 1.5f : md == MODE_HORDE ? 1.3f : 1.f);
    rwSeal = rwStar = rwMile = 0;
    if (L->won && !SV.clr[lv][md]) { SV.clr[lv][md] = 1; rwSeal = 1; }
    if (L->perfect && !SV.perf[lv][md]) { SV.perf[lv][md] = 1; rwStar = 1; }
    float pct = L->campHPMax > 0 ? L->campHP / L->campHPMax : 0;
    if (L->won && pct > SV.best[lv][md]) SV.best[lv][md] = pct;
    SV.totalKilled += kills;
    static const double MS[6] = {2e5, 1e6, 3e6, 6e6, 1e7, 2e7};
    while (SV.milestones < 6 && SV.totalKilled >= MS[SV.milestones]) { SV.milestones++; rwMile++; }
    SV.cur[CUR_SCRAP] += rwScrap;
    SV.cur[CUR_SEAL] += rwSeal;
    SV.cur[CUR_STAR] += rwStar + rwMile;
    save_write();
}

static void slider(int x, int y, int w, const char *label, float *v) {
    TS(label, x, y, UI_TEXT);
    int tx = x + 90, tw = w - 90;
    R(tx, y + 4, tw, 3, UI_EDGE);
    R(tx, y + 4, (int)(tw * *v), 3, UI_WATER);
    R(tx + (int)(tw * *v) - 2, y + 1, 5, 9, UI_TEXT);
    if (in(tx - 3, y - 2, tw + 6, 14)) {
        uiUsed = 1;
        if (mdown) { *v = clampf((float)(mx - tx) / tw, 0, 1); mpress = 0; }
    }
}
static int toggle(int x, int y, const char *label, int v) {
    TS(label, x, y, UI_TEXT);
    int bx = x + 150;
    panel(bx, y - 1, 30, 11, v ? (Color){50, 130, 70, 255} : (Color){70, 40, 44, 255});
    TC(v ? "ON" : "OFF", bx + 15, y, UI_TEXT);
    if (in(bx, y - 1, 30, 11)) {
        uiUsed = 1;
        if (mpress) { mpress = 0; sfx_play(SFX_CLICK); return !v; }
    }
    return v;
}
static void apply_fullscreen(void) {
    if ((int)IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) != SV.fullscreen) ToggleBorderlessWindowed();
}
static void draw_settings(void) {
    uiBlock = 0;
    int w = 280, h = 188, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 140});
    panel(x, y, w, h, UI_PANEL);
    TC("SETTINGS", x + w / 2, y + 6, UI_GOLD);
    slider(x + 14, y + 26, w - 28, "MASTER", &SV.volMaster);
    slider(x + 14, y + 44, w - 28, "MUSIC", &SV.volMusic);
    slider(x + 14, y + 62, w - 28, "EFFECTS", &SV.volSfx);
    slider(x + 14, y + 80, w - 28, "WATER", &SV.volAmb);
    int fs = toggle(x + 14, y + 102, "FULLSCREEN (F11)", SV.fullscreen);
    if (fs != SV.fullscreen) { SV.fullscreen = fs; apply_fullscreen(); }
    SV.shake = toggle(x + 14, y + 118, "SCREEN SHAKE", SV.shake);
    SV.showFps = toggle(x + 14, y + 134, "SHOW FPS", SV.showFps);
    static double wipeT = -10;
    int armed = GetTime() - wipeT < 3.0;
    if (button(x + 14, y + h - 24, 110, 16, armed ? "CLICK TO CONFIRM" : "WIPE SAVE DATA", 1, armed ? (Color){170, 50, 44, 255} : (Color){90, 40, 44, 255})) {
        if (!armed) wipeT = GetTime();
        else {
            float vm = SV.volMaster, vs = SV.volSfx, va = SV.volAmb, vu = SV.volMusic;
            int fs2 = SV.fullscreen, sh = SV.shake, fp = SV.showFps;
            save_defaults();
            SV.volMaster = vm; SV.volSfx = vs; SV.volAmb = va; SV.volMusic = vu;
            SV.fullscreen = fs2; SV.shake = sh; SV.showFps = fp;
            tree_build();
            stats_compute();
            spr_refresh();
            save_write();
            wipeT = -10;
            settingsOpen = 0; pauseMenu = 0; helpOpen = 0; selLevel = -1;
            scene = SC_TITLE;
            demo_start();
            say("Save data wiped");
            return;
        }
    }
    if (button(x + w - 94, y + h - 24, 80, 16, "BACK", 1, UI_PANEL2) || IsKeyPressed(KEY_ESCAPE)) { settingsOpen = 0; save_write(); }
    uiUsed = 1;
}

static const char *upd_text(Color *c) {
    static char b[96];
    *c = UI_DIM;
    switch (upd_state()) {
    case U_CHECKING: return "checking for updates...";
    case U_UPTODATE: *c = (Color){120, 190, 140, 255}; return "up to date";
    case U_DOWNLOADING: snprintf(b, sizeof b, "downloading v%s...", upd_remote()); *c = UI_GOLD; return b;
    case U_READY: snprintf(b, sizeof b, "v%s downloaded - restarting...", upd_remote()); *c = UI_GOOD; return b;
    case U_FAILED: *c = UI_BAD; return "update failed - will retry next launch";
    case U_OFFLINE: return "offline";
    }
    return "";
}

static void world_pass_begin(void) {
    BeginTextureMode(worldRT);
    ClearBackground(BLACK);
    DrawTexture(mapTex, 0, 0, WHITE);
    draw_world_objects();
}

static void title_update(float dt) {
    g_sfxMute = 1;
    if (G.L.finished) demo_start();
    simAcc += dt;
    int steps = 0;
    while (simAcc >= 1 / 60.f && steps < 2) { game_update(1 / 60.f); simAcc -= 1 / 60.f; steps++; }
    if (simAcc > 0.1f) simAcc = 0;
    terrain_update();
    compose();
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    shakeX = shakeY = 0;
    world_pass_begin();
    EndTextureMode();
}

static void scene_title(float dt) {
    uiBlock = settingsOpen;
    present_world();
    R(0, 0, SW, MAPY, UI_BG);
    R(0, MAPY + MH, SW, SH - MAPY - MH, UI_BG);
    R(0, 0, SW, SH, (Color){6, 12, 24, 90});
    const char *title = GAME_NAME;
    int sz = 50, tw = TWB(title, sz), tx = (SW - tw) / 2, ty = 52;
    TBIG(title, tx + 3, ty + 4, sz, (Color){0, 0, 0, 160});
    TBIG(title, tx, ty, sz, (Color){30, 90, 170, 255});
    int wl = (int)(ty + 14 + sinf(T * 1.5f) * 2);
    BeginScissorMode(tx, wl, tw, 60);
    TBIG(title, tx, ty, sz, (Color){110, 200, 255, 255});
    EndScissorMode();
    for (int k = 0; k < tw; k += 3) R(tx + k, (int)(wl + sinf(k * 0.15f + T * 3) * 1.5f), 3, 1, (Color){220, 244, 255, 200});
    TC("TOWER DEFENSE AGAINST A REAL FLOOD", SW / 2, ty + 56, UI_TEXT);
    int bx = SW / 2 - 70, by = 156;
    if (button(bx, by, 140, 20, "PLAY", 1, (Color){40, 110, 70, 255})) { g_sfxMute = 0; scene = SC_LEVELS; }
    if (button(bx, by + 26, 140, 18, "SKILL TREE", 1, UI_PANEL2)) { g_sfxMute = 0; scene = SC_TREE; }
    if (button(bx, by + 50, 140, 18, "SETTINGS", 1, UI_PANEL2)) settingsOpen = 1;
    if (button(bx, by + 74, 140, 18, "QUIT", 1, (Color){90, 40, 44, 255})) quitReq = 1;
    char vb[64];
    snprintf(vb, sizeof vb, "v%s", vmark + 10);
    char *e = strchr(vb, ':');
    if (e) *e = 0;
    TS(vb, 6, SH - 24, UI_DIM);
    Color uc;
    const char *ut = upd_text(&uc);
    if (upd_state() == U_READY) {
        updReadyT += dt;
        if (updReadyT > 1.5f) upd_restart();
    }
    TS(ut, 6, SH - 13, uc);
    if (SV.dev) TS("DEV MODE", SW - 56, SH - 24, UI_GOLD);
    TS("music by Komiku (CC0)", SW - 6 - TW("music by Komiku (CC0)"), SH - 13, UI_DIM);
    if (settingsOpen) draw_settings();
}

static void menu_bg(void) {
    R(0, 0, SW, SH, UI_BG);
    for (int y = 20; y < SH; y += 6) {
        int off = (int)(sinf(T * 0.8f + y * 0.05f) * 20);
        for (int x = -40 + off % 12; x < SW; x += 12) R(x, y, 5, 1, (Color){22, 36, 60, 255});
    }
}

static int tab(int x, int y, int w, const char *label, int active) {
    int hov = in(x, y, w, 13);
    if (hov) uiUsed = 1;
    Color f = active ? (Color){60, 96, 150, 255} : hov ? (Color){44, 62, 96, 255} : (Color){30, 42, 66, 255};
    panel(x, y, w, 13, f);
    TC(label, x + w / 2, y + 2, active ? UI_TEXT : UI_DIM);
    if (hov && mpress) { mpress = 0; sfx_play(SFX_CLICK); return 1; }
    return 0;
}

static void topbar_menu(void) {
    R(0, 0, SW, 16, UI_EDGE);
    R(0, 0, SW, 15, UI_PANEL);
    if (tab(2, 1, 92, "< LEVEL SELECT", scene == SC_LEVELS)) { scene = SC_LEVELS; selLevel = -1; }
    if (tab(96, 1, 74, "SKILL TREE", scene == SC_TREE)) scene = SC_TREE;
    if (tab(172, 1, 40, "MENU", 0)) { scene = SC_TITLE; demo_start(); }
    ui_currency_bar(SW - 4, 3);
    if (SV.dev) TS("DEV", 218, 3, UI_GOLD);
}

static void mode_badges(int l, int x, int y) {
    static const char *MN[3] = {"N", "C", "H"};
    for (int m = 0; m < 3; m++) {
        int bx = x + m * 40;
        TS(MN[m], bx, y, SV.clr[l][0] || m == 0 ? UI_DIM : (Color){70, 80, 96, 255});
        if (SV.clr[l][m]) ico_cur(CUR_SEAL, bx + 8, y + 1);
        else R(bx + 10, y + 4, 3, 1, (Color){60, 70, 90, 255});
        if (SV.perf[l][m]) ico_cur(CUR_STAR, bx + 17, y + 1);
        else R(bx + 19, y + 4, 3, 1, (Color){60, 70, 90, 255});
    }
}

static void scene_levels(void) {
    uiBlock = selLevel >= 0;
    menu_bg();
    int cw = 150, ch = 98, gx = 8, gy = 22, sp = 8;
    for (int l = 0; l < NLEVELS; l++) {
        int c = l % 4, r = l / 4, x = gx + c * (cw + sp), y = gy + r * (ch + 6);
        int un = level_unlocked(l), hov = in(x, y, cw, ch) && selLevel < 0;
        if (hov) uiUsed = 1;
        panel(x, y, cw, ch, hov && un ? (Color){44, 62, 96, 255} : UI_PANEL);
        char nm[48];
        snprintf(nm, sizeof nm, "%d  %s", l + 1, LEVELS[l].name);
        TS(nm, x + 6, y + 4, un ? UI_TEXT : UI_DIM);
        R(x + 10, y + 16, 130, 64, UI_EDGE);
        DrawTexture(thumbs[l], x + 11, y + 17, un ? WHITE : (Color){90, 90, 100, 255});
        if (!un) { R(x + 11, y + 17, 128, 62, (Color){0, 0, 0, 120}); ico_lock(x + cw / 2 - 3, y + 40); }
        mode_badges(l, x + 14, y + 84);
        if (hov && mpress) {
            mpress = 0;
            if (un) { selLevel = l; selMode = 0; sfx_play(SFX_CLICK); }
            else sfx_play(SFX_DENY);
        }
    }
    if (selLevel >= 0) {
        uiBlock = 0;
        int l = selLevel, w = 380, h = 240, x = (SW - w) / 2, y = 22 + (SH - 22 - h) / 2;
        R(0, 16, SW, SH - 16, (Color){0, 0, 0, 150});
        panel(x, y, w, h, UI_PANEL);
        char nm[64];
        snprintf(nm, sizeof nm, "LEVEL %d", l + 1);
        TS(nm, x + 10, y + 8, UI_DIM);
        TBIG(LEVELS[l].name, x + 10, y + 19, 20, UI_TEXT);
        TS(LEVELS[l].blurb, x + 10, y + 42, UI_DIM);
        R(x + 9, y + 56, 258, 126, UI_EDGE);
        DrawTextureEx(thumbs[l], (Vector2){(float)x + 10, (float)y + 57}, 0, 2, WHITE);
        int mx0 = x + 274;
        static const char *MN[3] = {"NORMAL", "CHALLENGE", "HORDE"};
        for (int m = 0; m < 3; m++) {
            int ok = m == 0 || SV.clr[l][0] || SV.dev, by = y + 56 + m * 30;
            if (button(mx0, by, 96, 16, MN[m], ok, selMode == m ? (Color){60, 96, 150, 255} : UI_PANEL2)) selMode = m;
            if (SV.clr[l][m]) ico_cur(CUR_SEAL, mx0 + 2, by + 18);
            if (SV.perf[l][m]) ico_cur(CUR_STAR, mx0 + 11, by + 18);
            if (!ok) TS("clear normal", mx0 + 22, by + 18, (Color){90, 100, 120, 255});
            else if (SV.best[l][m] > 0) {
                char b[32];
                snprintf(b, sizeof b, "best %d%%", (int)(SV.best[l][m] * 100));
                TS(b, mx0 + 22, by + 18, UI_DIM);
            }
        }
        char mt[120];
        if (selMode == 1) snprintf(mt, sizeof mt, "%s: %s", LEVELS[l].chName, LEVELS[l].chDesc);
        else snprintf(mt, sizeof mt, "%s", selMode == 0 ? "The standard flood." : "2.5x the drops. Weaker, but relentless.");
        TS(mt, x + 10, y + 188, UI_TEXT);
        TS("First clear: +1", x + 10, y + 202, UI_DIM);
        ico_cur(CUR_SEAL, x + 10 + TW("First clear: +1") + 3, y + 203);
        TS("Perfect (camp 99%+): +1", x + 10, y + 214, UI_DIM);
        ico_cur(CUR_STAR, x + 10 + TW("Perfect (camp 99%+): +1") + 3, y + 215);
        if (button(x + w - 92, y + h - 24, 82, 18, "PLAY", 1, (Color){40, 110, 70, 255}) || IsKeyPressed(KEY_ENTER)) enter_level(l, selMode);
        else if (button(x + w - 176, y + h - 24, 78, 18, "BACK", 1, UI_PANEL2) || IsKeyPressed(KEY_ESCAPE)) selLevel = -1;
        uiUsed = 1;
    } else {
        TC("Pick a level. Each clear unlocks the next one.", SW / 2, SH - 12, UI_DIM);
        if (IsKeyPressed(KEY_ESCAPE)) { scene = SC_TITLE; demo_start(); }
    }
    topbar_menu();
}

static const char *GLY_DMG[] = {"..a..", ".aaa.", "..a..", "..a..", ".aaa."};
static const char *GLY_RATE[] = {"a.a..", ".a.a.", "..a.a", ".a.a.", "a.a.."};
static const char *GLY_RNG[] = {".aaa.", "a...a", "a.a.a", "a...a", ".aaa."};
static const char *GLY_CNT[] = {"..a..", "..a..", "aaaaa", "..a..", "..a.."};
static const char *GLY_HP[] = {"aaaaa", "aaaaa", "aaaaa", ".aaa.", "..a.."};
static const char *GLY_SPC[] = {"a.a.a", ".aaa.", "aaaaa", ".aaa.", "a.a.a"};
static const char *GLY_MAST[] = {"a...a", "aa.aa", "a.a.a", "a...a", "a...a"};

static void node_screen(int i, int *sx, int *sy) {
    *sx = (int)(NODES[i].x + treeX) + 120;
    *sy = (int)(NODES[i].y + treeY) + 170;
}

static float node_rad(const Node *n) { return n->shape == 3 ? 14.f : n->shape == 1 ? (n->eff == 0 ? 13.f : 10.f) : n->shape == 2 ? 9.f : 7.f; }
static int label_dy(int i, int w) {
    static int cache[MAXNODES], done[MAXNODES];
    if (done[i]) return cache[i];
    const Node *n = &NODES[i];
    int base = n->shape == 3 ? 16 : n->eff == 0 ? 19 : 12, r = (int)node_rad(n);
    int cand[4] = {base, -(r + 11), base + 20, -(r + 30)}, pick = base;
    for (int c = 0; c < 4; c++) {
        float x0 = n->x - w / 2.f, x1 = n->x + w / 2.f, y0 = n->y + cand[c] - 1, y1 = y0 + 10;
        int hit = 0;
        for (int j = 0; j < NNODES && !hit; j++) {
            if (j == i) continue;
            float rr = node_rad(&NODES[j]) + 1;
            if (NODES[j].x + rr > x0 && NODES[j].x - rr < x1 && NODES[j].y + rr > y0 && NODES[j].y - rr < y1) hit = 1;
        }
        if (!hit) { pick = cand[c]; break; }
    }
    done[i] = 1;
    return cache[i] = pick;
}

static void draw_node(int i, int sx, int sy, int hov) {
    Node *n = &NODES[i];
    int owned = n->rank > 0, avail = node_available(i), maxed = n->maxr >= 0 && n->rank >= n->maxr;
    int afford = SV.cur[n->cur] + 1e-6 >= node_cost(i);
    Color cc = n->cur == CUR_SCRAP ? UI_SCRAP : n->cur == CUR_SEAL ? UI_SEAL : UI_GOLD;
    Color fill = owned ? (maxed ? (Color){150, 116, 40, 255} : (Color){46, 92, 140, 255}) : avail ? (Color){30, 40, 60, 255} : (Color){18, 22, 30, 255};
    Color edge = owned ? (maxed ? UI_GOLD : (Color){140, 200, 255, 255}) : avail ? (afford ? cc : (Color){90, 100, 120, 255}) : (Color){44, 48, 60, 255};
    if (avail && !owned && afford && !maxed) edge = CA(edge, 0.6f + 0.4f * sinf(T * 5));
    if (hov) edge = WHITE;
    switch (n->shape) {
    case 1: {
        float big = n->eff == 0 ? 3.f : 0.f;
        DrawPoly((Vector2){(float)sx, (float)sy}, 8, 10 + big, 22.5f, UI_EDGE);
        DrawPoly((Vector2){(float)sx, (float)sy}, 8, 9 + big, 22.5f, edge);
        DrawPoly((Vector2){(float)sx, (float)sy}, 8, 8 + big, 22.5f, fill);
        if (n->eff == 0) draw_turret(n->tt, 0, sx + 0.5f, sy + 0.5f, 0, T * 3, owned || avail ? 1 : 0.4f, 0, 0);
        else if (n->eff == 11) draw_ability_icon(n->tt, sx - 5, sy - 5, owned || avail ? 1 : 0.4f);
        else { Color w = WHITE; spr(GLY_SPC, 5, sx - 2, sy - 2, &w); }
        break;
    }
    case 2:
        DrawPoly((Vector2){(float)sx, (float)sy}, 4, 9, 0, UI_EDGE);
        DrawPoly((Vector2){(float)sx, (float)sy}, 4, 8, 0, edge);
        DrawPoly((Vector2){(float)sx, (float)sy}, 4, 7, 0, fill);
        R(sx - 1, sy - 1, 3, 3, owned ? UI_GOLD : (Color){90, 80, 50, 255});
        break;
    case 3:
        DrawCircle(sx, sy, 14, UI_EDGE);
        DrawCircle(sx, sy, 13, edge);
        draw_camp((float)sx, (float)sy, 11, 0, 0);
        break;
    default: {
        R(sx - 6, sy - 6, 13, 13, UI_EDGE);
        R(sx - 5, sy - 6, 11, 13, edge);
        R(sx - 6, sy - 5, 13, 11, edge);
        R(sx - 5, sy - 5, 11, 11, fill);
        const char **gly = GLY_SPC;
        switch (n->eff) {
        case 1: case 12: case 24: gly = GLY_DMG; break;
        case 2: case 13: gly = GLY_RATE; break;
        case 3: case 14: case 23: gly = GLY_RNG; break;
        case 4: case 19: gly = GLY_CNT; break;
        case 5: case 16: gly = GLY_HP; break;
        case 10: gly = GLY_MAST; break;
        }
        Color gc = owned ? WHITE : avail ? (Color){170, 180, 200, 255} : (Color){70, 76, 90, 255};
        spr(gly, 5, sx - 2, sy - 2, &gc);
        break;
    }
    }
    if (n->maxr > 1 && (owned || hov)) {
        int pw = n->maxr * 2 - 1, px = sx - pw / 2;
        for (int k = 0; k < n->maxr; k++) R(px + k * 2, sy + 8, 1, 2, k < n->rank ? UI_GOLD : (Color){50, 56, 70, 255});
    } else if (n->maxr < 0 && owned) {
        char b[8];
        snprintf(b, sizeof b, "%d", n->rank);
        TC(b, sx, sy + 8, UI_GOLD);
    }
}

static void scene_tree(void) {
    uiBlock = 0;
    menu_bg();
    if (!mdown) treeDrag = 0;
    for (int i = 0; i < NNODES; i++)
        for (int k = 0; k < 2; k++) {
            int pa = NODES[i].par[k];
            if (pa < 0) continue;
            int x0, y0, x1, y1;
            node_screen(pa, &x0, &y0);
            node_screen(i, &x1, &y1);
            int lit = NODES[pa].rank > 0 && NODES[i].rank > 0, half = NODES[pa].rank > 0;
            Color c = lit ? (Color){120, 190, 255, 255} : half ? (Color){60, 84, 120, 255} : (Color){34, 40, 54, 255};
            DrawLineEx((Vector2){(float)x0, (float)y0}, (Vector2){(float)x1, (float)y1}, lit ? 2.f : 1.f, c);
        }
    int hovN = -1;
    for (int i = 0; i < NNODES; i++) {
        int sx, sy;
        node_screen(i, &sx, &sy);
        if (sx < -20 || sy < 0 || sx > SW + 20 || sy > SH + 20) continue;
        int r = NODES[i].shape == 1 ? (NODES[i].eff == 0 ? 12 : 10) : NODES[i].shape == 3 ? 14 : 7;
        int hov = my > 16 && my < SH - 18 && abs(mx - sx) <= r && abs(my - sy) <= r;
        if (hov) hovN = i;
        draw_node(i, sx, sy, hov);
    }
    for (int i = 0; i < NNODES; i++) {
        Node *n = &NODES[i];
        if (n->shape != 1 && n->shape != 3) continue;
        int sx, sy;
        node_screen(i, &sx, &sy);
        const char *nm = n->shape == 3 ? "BASE" : n->name;
        Color c = n->shape == 3 ? UI_TEXT : n->eff == 0 ? TT_COL[n->tt] : n->eff == 11 ? UI_SEAL : UI_DIM;
        int w = TW(nm) + 6, ly = sy + label_dy(i, w);
        R(sx - w / 2, ly - 1, w, 10, (Color){8, 12, 20, 210});
        TC(nm, sx, ly, c);
    }
    if (hovN >= 0) {
        Node *n = &NODES[hovN];
        uiUsed = 1;
        const char *tn = n->eff >= 1 && n->eff <= 10 ? TT_NAME[n->tt] : (n->eff >= 12 && n->eff <= 15) ? AB_NAME[n->tt] : NULL;
        if (tn) tip(n->eff <= 10 ? TT_COL[n->tt] : UI_SEAL, "%s", tn);
        tip(UI_TEXT, "%s", n->name);
        tip(UI_DIM, "%s", n->desc);
        if (n->maxr > 1) tip(UI_DIM, "Rank %d / %d", n->rank, n->maxr);
        else if (n->maxr < 0) tip(UI_DIM, "Rank %d (no cap)", n->rank);
        int maxed = n->maxr >= 0 && n->rank >= n->maxr;
        if (maxed) tip(UI_GOLD, n->maxr == 1 ? "OWNED" : "MAXED");
        else if (!node_available(hovN)) tip(UI_BAD, "Buy the node it branches from first");
        else {
            static const char *CN[3] = {"SCRAP", "SEALS", "STARS"};
            float c = node_cost(hovN);
            int ok = SV.cur[n->cur] + 1e-6 >= c;
            tip(ok ? UI_GOOD : UI_BAD, "Cost: %s %s%s", fmtn(c), CN[n->cur], ok ? "  (click)" : "");
        }
        if (mpress) {
            mpress = 0;
            int bought = 0, many = buyMax || IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            while (node_buy(hovN)) { bought++; if (!many) break; }
            if (bought) spr_refresh();
            if (bought) {
                sfx_play(SFX_BUY);
                int sx, sy;
                node_screen(hovN, &sx, &sy);
                for (int k = 0; k < 12; k++) {
                    float a = k * PI / 6;
                    fx_add((float)sx, (float)sy, cosf(a) * 30, sinf(a) * 30, 0.4f, RGBA(255, 220, 120, 255), 4);
                }
            } else sfx_play(SFX_DENY);
        }
    } else if (mpress && my > 16 && my < SH - 20) {
        treeDrag = 1;
        dragSX = mx - treeX; dragSY = my - treeY;
        mpress = 0;
    }
    if (treeDrag && mdown) { treeX = mx - dragSX; treeY = my - dragSY; }
    float pan = 220 * GetFrameTime();
    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) treeX += pan;
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) treeX -= pan;
    if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) treeY += pan;
    if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) treeY -= pan;
    treeX = clampf(treeX, -580, 220);
    treeY = clampf(treeY, -320, 240);
    float fdt = GetFrameTime();
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        R((int)f->x, (int)f->y, 1, 1, CA(C(f->col), f->life / f->lifeMax));
        f->life -= fdt;
        f->x += f->vx * fdt; f->y += f->vy * fdt;
        if (f->life <= 0) G.fx[i--] = G.fx[--G.nfx];
    }
    R(0, SH - 18, SW, 18, (Color){10, 14, 24, 230});
    if (button(4, SH - 16, 70, 14, buyMax ? "BUY: MAX" : "BUY: x1", 1, buyMax ? (Color){120, 90, 30, 255} : UI_PANEL2)) buyMax = !buyMax;
    if (button(78, SH - 16, 70, 14, "RECENTER", 1, UI_PANEL2)) { treeX = 0; treeY = 0; }
    int owned = 0;
    for (int i = 0; i < NNODES; i++) owned += NODES[i].rank > 0;
    char b[96];
    snprintf(b, sizeof b, "%d / %d upgrades owned   drag to pan   shift+click buys max", owned, NNODES);
    TS(b, 156, SH - 13, UI_DIM);
    if (IsKeyPressed(KEY_ESCAPE)) scene = SC_LEVELS;
    topbar_menu();
}

static int card_x(int i) { return 4 + i * 31; }
static int turret_cap(int t) { int c = ST.t[t].count - G.L.countPenalty; return c < 1 ? 1 : c; }
static int turret_avail(int t) { return turret_cap(t) - G.used[t]; }

static void select_turret_tool(int t) {
    if (!ST.t[t].unlocked) { sfx_play(SFX_DENY); say("Unlock it in the skill tree"); return; }
    if (tool == TOOL_TURRET && toolType == t) {
        int b = toolBuild;
        for (int k = 0; k < 3; k++) { b = (b + 1) % 3; if (ST.t[t].buildOwned[b]) break; }
        toolBuild = b;
        SV.buildSel[t] = b;
        sfx_play(SFX_CLICK);
        return;
    }
    if (turret_avail(t) <= 0) { sfx_play(SFX_DENY); say("None left - raise the count in the skill tree"); return; }
    tool = TOOL_TURRET; toolType = t;
    toolBuild = ST.t[t].buildOwned[SV.buildSel[t]] ? SV.buildSel[t] : 0;
    selTurret = -1;
    sfx_play(SFX_CLICK);
}
static void select_ability(int a) {
    if (!ST.a[a].unlocked) { sfx_play(SFX_DENY); say("Unlock it in the skill tree"); return; }
    if (G.L.noAbilities) { sfx_play(SFX_DENY); say("Abilities are disabled here"); return; }
    if (!G.L.started) { sfx_play(SFX_DENY); say("Start the flood first"); return; }
    if (!ability_ready(a)) { sfx_play(SFX_DENY); return; }
    if (a == AB_BACKWASH) { ability_cast(a, 0, 0, 0, 0); return; }
    tool = TOOL_ABIL; abSel = a; wallStage = 0; selTurret = -1;
    sfx_play(SFX_CLICK);
}
static void select_wood(void) {
    if (!ST.woodWalls) { sfx_play(SFX_DENY); say("Wood walls are locked - CARPENTRY in the skill tree"); return; }
    if (G.L.noWalls) { sfx_play(SFX_DENY); say("Walls are disabled here"); return; }
    if (G.woodUsed >= ST.woodWalls) { sfx_play(SFX_DENY); say("No wood walls left"); return; }
    tool = TOOL_WOOD; wallStage = 0; selTurret = -1;
    sfx_play(SFX_CLICK);
}

static void select_wall(void) {
    if (G.L.noWalls) { sfx_play(SFX_DENY); say("Reinforcing is disabled here"); return; }
    if (G.wallsUsed >= ST.walls) { sfx_play(SFX_DENY); say("No reinforcements left"); return; }
    tool = TOOL_WALL; wallStage = 0; selTurret = -1;
    sfx_play(SFX_CLICK);
}

static void turret_info_lines(int t, int b) {
    TStat *s = &ST.t[t];
    tip(TT_COL[t], "%s  %s", TT_NAME[t], b ? TT_BUILD[t][b] : "");
    tip(UI_DIM, "%s", b ? TT_BUILD_DESC[t][b] : TT_DESC[t]);
    switch (t) {
    case TT_SCORCHER: tip(UI_TEXT, "Burn %.0f/s   Range %.0f", s->dmg, s->range); break;
    case TT_GUST: tip(UI_TEXT, "Push %.0f   Range %.0f", s->dmg, s->range); break;
    case TT_SINGULARITY: tip(UI_TEXT, "Swallows %.0f/s  Lasts %.1fs  Every %.1fs", s->dmg, s->s1, 1.f / s->rate); break;
    default: tip(UI_TEXT, "Damage %.1f   Rate %.2f/s   Range %.0f", s->dmg, s->rate, s->range); break;
    }
    if (s->buildOwned[1] || s->buildOwned[2]) tip(UI_GOLD, "Press again to switch build");
}

static void hud_bottom(void) {
    R(0, BAR_Y, SW, SH - BAR_Y, UI_EDGE);
    R(0, BAR_Y + 1, SW, SH - BAR_Y - 1, (Color){20, 28, 44, 255});
    for (int t = 0; t < TT_COUNT; t++) {
        int x = card_x(t), y = BAR_Y + 3, un = ST.t[t].unlocked, av = un ? turret_avail(t) : 0;
        int sel = tool == TOOL_TURRET && toolType == t, hov = in(x, y, 29, 27);
        panel(x, y, 29, 27, sel ? (Color){60, 96, 150, 255} : hov ? (Color){44, 60, 92, 255} : (Color){30, 42, 64, 255});
        if (un) {
            int bs = sel ? toolBuild : (ST.t[t].buildOwned[SV.buildSel[t]] ? SV.buildSel[t] : 0);
            draw_turret(t, bs, x + 14.5f, y + 10.f, 0, T * 3, av > 0 ? 1 : 0.35f, 0, 0);
            char b[16];
            snprintf(b, sizeof b, "%d/%d", av, turret_cap(t));
            TS(b, x + 15 - TW(b) / 2, y + 18, av > 0 ? UI_TEXT : UI_BAD);
            if (ST.t[t].buildOwned[1] || ST.t[t].buildOwned[2])
                for (int k = 0; k < 3; k++)
                    if (ST.t[t].buildOwned[k]) R(x + 2 + k * 3, y + 2, 2, 2, k == bs ? UI_GOLD : (Color){70, 80, 100, 255});
        } else ico_lock(x + 11, y + 9);
        char hk[4];
        snprintf(hk, sizeof hk, "%d", t + 1);
        T1(hk, x + 23, y + 1, (Color){120, 140, 170, 255});
        if (hov) {
            uiUsed = 1;
            if (un) {
                turret_info_lines(t, sel ? toolBuild : SV.buildSel[t]);
                if (G.lost[t]) tip(UI_BAD, "Lost this level: %d", G.lost[t]);
            } else tip(UI_DIM, "%s - locked (skill tree)", TT_NAME[t]);
            if (mpress) { mpress = 0; select_turret_tool(t); }
        }
    }
    {
        int x = card_x(7) + 3, y = BAR_Y + 3, sel = tool == TOOL_WALL, hov = in(x, y, 29, 27);
        int left = ST.walls - G.wallsUsed;
        panel(x, y, 29, 27, sel ? (Color){60, 96, 150, 255} : hov ? (Color){44, 60, 92, 255} : (Color){30, 42, 64, 255});
        R(x + 5, y + 4, 19, 11, (Color){70, 150, 230, 255});
        R(x + 5, y + 4, 19, 2, (Color){150, 210, 250, 255});
        for (int k = 0; k < 9; k++) {
            int bx = x + 5 + (k % 3) * 7 - ((k / 3) & 1) * 3, by = y + 8 + (k / 3) * 3;
            Color sc = (k * 7 % 3) ? (Color){150, 144, 136, 255} : (Color){126, 120, 114, 255};
            for (int q = 0; q < 6; q++) if (bx + q >= x + 5 && bx + q < x + 24) R(bx + q, by, 1, 2, sc);
        }
        R(x + 5, y + 14, 19, 1, (Color){84, 78, 74, 255});
        char b[16];
        snprintf(b, sizeof b, "%d", G.L.noWalls ? 0 : left);
        TS(b, x + 15 - TW(b) / 2, y + 18, left > 0 && !G.L.noWalls ? UI_TEXT : UI_BAD);
        T1("F", x + 23, y + 1, (Color){120, 140, 170, 255});
        if (hov) {
            uiUsed = 1;
            tip(UI_TEXT, "REINFORCE BANK");
            tip(UI_DIM, "Click two points along a bank to stone-line it.");
            tip(UI_DIM, "Reinforced land barely erodes. It can't block water.");
            if (mpress) { mpress = 0; select_wall(); }
        }
    }
    {
        int x = card_x(7) + 34, y = BAR_Y + 3, sel = tool == TOOL_WOOD, hov = in(x, y, 29, 27), un = ST.woodWalls > 0;
        int left = ST.woodWalls - G.woodUsed;
        panel(x, y, 29, 27, sel ? (Color){60, 96, 150, 255} : hov ? (Color){44, 60, 92, 255} : (Color){30, 42, 64, 255});
        if (un) {
            for (int k = 0; k < 4; k++) {
                R(x + 6 + k * 4, y + 4 + (k & 1), 4, 11, (k & 1) ? (Color){128, 88, 50, 255} : (Color){156, 110, 64, 255});
                R(x + 6 + k * 4, y + 4 + (k & 1), 1, 11, (Color){92, 62, 36, 255});
            }
            R(x + 5, y + 7, 19, 2, (Color){104, 70, 40, 255});
            R(x + 5, y + 12, 19, 2, (Color){104, 70, 40, 255});
            char b[16];
            snprintf(b, sizeof b, "%d", G.L.noWalls ? 0 : left);
            TS(b, x + 15 - TW(b) / 2, y + 18, left > 0 && !G.L.noWalls ? UI_TEXT : UI_BAD);
        } else ico_lock(x + 11, y + 9);
        T1("G", x + 23, y + 1, (Color){120, 140, 170, 255});
        if (hov) {
            uiUsed = 1;
            tip(UI_TEXT, "WOOD WALL");
            if (un) {
                tip(UI_DIM, "Click two points to block or steer the flood.");
                tip(UI_DIM, "Weak - the flood breaks it. Z picks it back up.");
                tip(UI_TEXT, "HP %.0f", ST.woodHP);
            } else tip(UI_DIM, "Locked - unlock CARPENTRY in the skill tree");
            if (mpress) { mpress = 0; select_wood(); }
        }
    }
    static const char *AK[4] = {"Q", "W", "E", "R"};
    for (int a = 0; a < AB_COUNT; a++) {
        int x = card_x(8) + 41 + a * 31, y = BAR_Y + 3, un = ST.a[a].unlocked;
        int sel = tool == TOOL_ABIL && abSel == a, hov = in(x, y, 29, 27), rdy = ability_ready(a);
        panel(x, y, 29, 27, sel ? (Color){60, 96, 150, 255} : hov ? (Color){44, 60, 92, 255} : (Color){30, 42, 64, 255});
        if (un) {
            draw_ability_icon(a, x + 9, y + 4, rdy ? 1 : 0.4f);
            if (G.abCharges[a] < ST.a[a].charges && G.abCd[a] > 0) {
                char b[16];
                snprintf(b, sizeof b, "%.0f", ceilf(G.abCd[a]));
                TS(b, x + 15 - TW(b) / 2, y + 17, UI_DIM);
            } else TS("RDY", x + 15 - TW("RDY") / 2, y + 17, G.L.started ? UI_GOOD : UI_DIM);
            if (ST.a[a].charges > 1)
                for (int k = 0; k < ST.a[a].charges; k++) R(x + 2 + k * 3, y + 2, 2, 2, k < G.abCharges[a] ? UI_GOLD : (Color){70, 80, 100, 255});
        } else ico_lock(x + 11, y + 9);
        T1(AK[a], x + 23, y + 1, (Color){120, 140, 170, 255});
        if (hov) {
            uiUsed = 1;
            tip(UI_SEAL, "%s", AB_NAME[a]);
            tip(UI_DIM, "%s", AB_DESC[a]);
            if (!un) tip(UI_DIM, "Locked (skill tree)");
            if (mpress) { mpress = 0; select_ability(a); }
        }
    }
    int rx = card_x(8) + 41 + 4 * 31 + 4;
    if (!G.L.started) {
        if (button(rx, BAR_Y + 4, SW - rx - 4, 24, "START FLOOD  [SPACE]", 1, (Color){40, 120, 70, 255})) G.L.started = 1;
    } else {
        for (int k = 0; k < 3; k++) {
            char b[8];
            snprintf(b, sizeof b, "x%d", k + 1);
            if (button(rx + k * 25, BAR_Y + 4, 23, 12, b, 1, speedIdx == k && !paused ? (Color){60, 96, 150, 255} : UI_PANEL2)) { speedIdx = k; paused = 0; }
        }
        if (button(rx, BAR_Y + 17, 73, 11, paused ? "RESUME" : "PAUSE", 1, paused ? (Color){120, 90, 30, 255} : UI_PANEL2)) paused = !paused;
        char zb[24];
        snprintf(zb, sizeof zb, "ZOOM x%d", (int)camZ);
        if (button(rx + 77, BAR_Y + 4, 70, 24, zb, 1, UI_PANEL2)) {
            camZ = camZ >= 3 ? 1 : camZ + 1;
            cam_clamp();
        }
        if (button(rx + 151, BAR_Y + 4, SW - rx - 155, 24, "MENU", 1, UI_PANEL2)) pauseMenu = 1;
    }
}

static void hud_top(void) {
    LevelRun *L = &G.L;
    R(0, 0, SW, MAPY, UI_EDGE);
    R(0, 0, SW, MAPY - 1, (Color){20, 28, 44, 255});
    char b[96];
    static const char *MN[3] = {"", " CHALLENGE", " HORDE"};
    snprintf(b, sizeof b, "%d %s%s", L->level + 1, LEVELS[L->level].name, MN[L->mode]);
    TS(b, 4, 3, UI_TEXT);
    int si = -1;
    for (int i = 0; i < L->nsurges; i++)
        if (L->t >= L->surges[i].t0) si = i;
    int sx = 164;
    if (!L->started) snprintf(b, sizeof b, "PREPARE");
    else if (L->t > L->endT) snprintf(b, sizeof b, "RECEDING");
    else snprintf(b, sizeof b, "SURGE %d/%d", si + 1, L->nsurges);
    TS(b, sx, 3, L->t > L->endT ? UI_GOOD : UI_SEAL);
    int px = sx + 66, pw = 74;
    R(px, 5, pw, 6, UI_EDGE);
    float prog = L->started ? clampf(L->t / L->endT, 0, 1) : 0;
    R(px + 1, 6, (int)((pw - 2) * prog), 4, UI_WATER);
    for (int i = 0; i < L->nsurges; i++) R(px + 1 + (int)((pw - 2) * L->surges[i].t0 / L->endT), 6, 1, 4, (Color){20, 40, 70, 255});
    int cx = 320, cw = 140;
    float k = L->campHPMax > 0 ? clampf(L->campHP / L->campHPMax, 0, 1) : 0;
    R(cx, 3, cw, 10, UI_EDGE);
    R(cx + 1, 4, (int)((cw - 2) * k), 8, (Color){196, 52, 44, 255});
    R(cx + 1, 4, (int)((cw - 2) * k), 1, (Color){236, 96, 80, 255});
    if (G.campHitT > 0) R(cx + 1, 4, cw - 2, 8, (Color){255, 220, 200, (unsigned char)(G.campHitT * 240)});
    snprintf(b, sizeof b, "%.0f/%.0f", ceilf(L->campHP), L->campHPMax);
    TS(b, cx + cw / 2 - TW(b) / 2, 3, UI_TEXT);
    snprintf(b, sizeof b, "%s", fmtn(S->np));
    R(470, 4, 3, 1, (Color){120, 190, 255, 255}); R(469, 5, 5, 5, (Color){70, 150, 235, 255}); R(470, 10, 3, 1, (Color){50, 120, 210, 255});
    TS(b, 478, 3, (Color){150, 200, 250, 255});
    ico_cur(CUR_SCRAP, 540, 4);
    snprintf(b, sizeof b, "%s", fmtn(S->killed));
    TS(b, 550, 3, UI_SCRAP);
    if (in(466, 0, 70, 16)) { uiUsed = 1; tip(UI_TEXT, "Drops alive: %d", S->np); tip(UI_DIM, "Total this level: %s", fmtn(L->totalDrops)); }
    if (in(538, 0, 100, 16)) { uiUsed = 1; tip(UI_TEXT, "Drops destroyed: %s", fmtn(S->killed)); tip(UI_DIM, "Scrap this run: ~%s", fmtn(S->killed * L->scrapPerDrop * ST.scrap)); }
}

static void world_mouse(int *lx, int *ly) {
    float wx, wy;
    screen_to_world((float)mx, (float)my, &wx, &wy);
    *lx = (int)floorf(wx);
    *ly = (int)floorf(wy);
}

static void draw_tool_overlay_world(void) {
    int lx = lastWX, ly = lastWY;
    int inMap = lx >= 0 && ly >= 0 && lx < MW && ly < MH && my >= MAPY && my < BAR_Y;
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive || t->fall > 0) continue;
        int show = i == selTurret || (tool == TOOL_NONE && inMap && turret_at(lx, ly) == i);
        if (!show) continue;
        if (TT_AIMED[t->type] == 1) {
            if (t->type == TT_LANCE) DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->x + cosf(t->aim) * t->range, t->y + sinf(t->aim) * t->range}, 1, (Color){255, 90, 90, 120});
            else if (t->s3 > 0) DrawCircleLines((int)t->x, (int)t->y, t->range, (Color){255, 255, 255, 90});
            else {
                float h = t->s1 * PI / 180;
                for (int s = -1; s <= 1; s += 2) DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->x + cosf(t->aim + s * h) * t->range, t->y + sinf(t->aim + s * h) * t->range}, 1, (Color){255, 255, 255, 110});
            }
        } else DrawCircleLines((int)t->x, (int)t->y, t->range, (Color){255, 255, 255, 90});
        if (t->type == TT_SINGULARITY) DrawCircleLines((int)t->tx, (int)t->ty, t->s2, (Color){190, 130, 255, 140});
    }
    if (!inMap) return;
    if (tool == TOOL_TURRET) {
        int ok = turret_can_place(toolType, lx, ly);
        R(lx - 5, ly - 5, TFOOT, TFOOT, ok ? (Color){80, 255, 120, 70} : (Color){255, 60, 60, 100});
        sprTint = ok ? WHITE : (Color){255, 120, 110, 255};
        draw_turret(toolType, toolBuild, (float)lx, (float)ly, -PI / 4, T * 3, 0.8f, 0, 1);
        sprTint = WHITE;
        if (TT_AIMED[toolType] == 0) DrawCircleLines(lx, ly, ST.t[toolType].range, ok ? (Color){255, 255, 255, 110} : (Color){255, 90, 90, 110});
    } else if (tool == TOOL_AIM) {
        float px, py, rng;
        int type;
        if (aimTurret >= 0) { Turret *t = &G.tur[aimTurret]; px = t->x; py = t->y; type = t->type; rng = t->range; }
        else { px = pendX + 0.f; py = pendY + 0.f; type = toolType; rng = ST.t[toolType].range; if (type == TT_GUST && toolBuild == 2) rng *= 2; }
        float a = atan2f(ly - py, lx - px);
        if (aimTurret < 0) draw_turret(type, toolBuild, px, py, a, T * 3, 0.8f, 0, 1);
        if (type == TT_LANCE) DrawLineEx((Vector2){px, py}, (Vector2){px + cosf(a) * rng, py + sinf(a) * rng}, 1, (Color){255, 80, 80, 210});
        else if (type == TT_GUST) {
            float h = ST.t[TT_GUST].s1 * (toolBuild == 2 ? 0.6f : 1) * PI / 180;
            for (int s = -1; s <= 1; s += 2) DrawLineEx((Vector2){px, py}, (Vector2){px + cosf(a + s * h) * rng, py + sinf(a + s * h) * rng}, 1, (Color){255, 255, 255, 170});
        } else if (type == TT_SINGULARITY) {
            float d = fminf(sqrtf(sq(lx - px) + sq(ly - py)), rng);
            DrawCircleLines((int)px, (int)py, rng, (Color){255, 255, 255, 60});
            DrawCircleLines((int)(px + cosf(a) * d), (int)(py + sinf(a) * d), ST.t[TT_SINGULARITY].s2 * (toolBuild == 1 ? 1.5f : 1), (Color){190, 130, 255, 200});
        }
    } else if (tool == TOOL_WALL || tool == TOOL_WOOD || (tool == TOOL_ABIL && abSel == AB_ICEDAM)) {
        float mxl = tool == TOOL_WALL ? 40 : tool == TOOL_WOOD ? 32 : 70 * ST.a[AB_ICEDAM].radius;
        Color c = tool == TOOL_WALL ? (Color){170, 164, 156, 120} : tool == TOOL_WOOD ? (Color){170, 120, 70, 200} : (Color){190, 236, 255, 200};
        float wdt = tool == TOOL_WALL ? 7.f : 3.f;
        if (wallStage) {
            float dx = (float)(lx - wx0), dy = (float)(ly - wy0), L = sqrtf(dx * dx + dy * dy);
            int ex = lx, ey = ly;
            if (L > mxl) { ex = wx0 + (int)(dx / L * mxl); ey = wy0 + (int)(dy / L * mxl); }
            DrawLineEx((Vector2){wx0 + 0.5f, wy0 + 0.5f}, (Vector2){ex + 0.5f, ey + 0.5f}, wdt, c);
            if (tool == TOOL_WALL) { DrawCircle(wx0, wy0, 3.5f, c); DrawCircle(ex, ey, 3.5f, c); }
        } else if (tool == TOOL_WALL) DrawCircle(lx, ly, 3.5f, c);
        else R(lx - 1, ly - 1, 3, 3, c);
    } else if (tool == TOOL_ABIL) {
        AStat *a = &ST.a[abSel];
        if (abSel == AB_METEOR) DrawCircleLines(lx, ly, 24 * a->radius, (Color){255, 140, 60, 220});
        else if (abSel == AB_SKYBOLT) DrawCircleLines(lx, ly, 48 * a->radius, (Color){255, 255, 160, 200});
    }
}

static void tool_labels(void) {
    int lx = lastWX, ly = lastWY;
    int inMap = lx >= 0 && ly >= 0 && lx < MW && ly < MH && my >= MAPY && my < BAR_Y;
    if (!inMap) return;
    const char *m = NULL;
    if (tool == TOOL_TURRET) m = TT_AIMED[toolType] ? "click to place, then aim" : "click to place";
    else if (tool == TOOL_AIM) m = "click to aim";
    else if (tool == TOOL_WALL || tool == TOOL_WOOD || (tool == TOOL_ABIL && abSel == AB_ICEDAM)) m = wallStage ? "click the end point" : "click the start point";
    else if (tool == TOOL_ABIL) m = "click to cast";
    if (m) TS(m, mx + 10, my - 14, (Color){230, 240, 250, 220});
    if (tool == TOOL_NONE) {
        int wi = wall_at(lx, ly);
        if (wi >= 0 && G.walls[wi].type != SO_ICE) {
            tip(UI_TEXT, G.walls[wi].type == SO_BARR ? (G.walls[wi].user ? "WOOD WALL" : "BARRICADE") : "STONE WALL");
            tip(UI_DIM, "HP %.0f / %.0f", G.walls[wi].hp, G.walls[wi].hpMax);
            if (G.walls[wi].type == SO_BARR) tip(UI_GOLD, G.walls[wi].user ? "Press Z to pick up and move" : "Press Z to remove");
        }
    }
}

static void turret_panel(void) {
    if (selTurret < 0) return;
    Turret *t = &G.tur[selTurret];
    if (!t->alive || t->fall > 0) { selTurret = -1; return; }
    float sx, sy;
    world_to_screen(t->x, t->y, &sx, &sy);
    int w = 132, h = 64, x = (int)sx + 12, y = (int)sy - h / 2;
    if (x + w > SW - 2) x = (int)sx - w - 12;
    if (y < MAPY + 2) y = MAPY + 2;
    if (y + h > BAR_Y - 2) y = BAR_Y - 2 - h;
    panel(x, y, w, h, (Color){20, 30, 48, 240});
    if (in(x, y, w, h)) uiUsed = 1;
    char b[64];
    snprintf(b, sizeof b, "%s", TT_NAME[t->type]);
    TS(b, x + 5, y + 4, TT_COL[t->type]);
    if (t->build) TS(TT_BUILD[t->type][t->build], x + 5 + TW(b) + 6, y + 4, UI_GOLD);
    float k = clampf(t->hp / t->hpMax, 0, 1);
    R(x + 5, y + 16, w - 10, 4, UI_EDGE);
    R(x + 5, y + 16, (int)((w - 10) * k), 4, k > 0.5f ? UI_GOOD : k > 0.25f ? UI_GOLD : UI_BAD);
    snprintf(b, sizeof b, "Drops: %s", fmtn(S->kills[selTurret]));
    TS(b, x + 5, y + 23, UI_TEXT);
    int bw = TT_AIMED[t->type] ? 40 : 60;
    if (button(x + 4, y + h - 18, bw, 14, "MOVE", 1, UI_PANEL2) || IsKeyPressed(KEY_M)) {
        tool = TOOL_TURRET; toolType = t->type; toolBuild = t->build;
        carryHP = t->hp / t->hpMax;
        turret_remove(selTurret, 1);
        selTurret = -1;
        return;
    }
    if (TT_AIMED[t->type] && button(x + 4 + bw + 2, y + h - 18, bw, 14, "AIM", 1, UI_PANEL2)) { tool = TOOL_AIM; aimTurret = selTurret; return; }
    int rx = x + 4 + (bw + 2) * (TT_AIMED[t->type] ? 2 : 1);
    if (button(rx, y + h - 18, x + w - 4 - rx, 14, "REMOVE", 1, (Color){90, 40, 44, 255}) || IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_X)) {
        turret_remove(selTurret, 1);
        selTurret = -1;
    }
}

static void cancel_tool(void) {
    tool = TOOL_NONE; wallStage = 0; aimTurret = -1;
    carryHP = -1;
}

static void world_input(void) {
    int lx = lastWX, ly = lastWY;
    int inMap = lx >= 0 && ly >= 0 && lx < MW && ly < MH && my >= MAPY && my < BAR_Y;
    if (rrel && !rMoved) {
        if (tool != TOOL_NONE) cancel_tool();
        else selTurret = -1;
    }
    if (IsKeyPressed(KEY_Z) && inMap) {
        int wi = wall_at(lx, ly);
        if (wi >= 0) {
            Wall *w = &G.walls[wi];
            if (w->type == SO_BARR) {
                int mine = w->user;
                wall_remove(wi);
                sfx_play(SFX_CRUMBLE);
                for (int k = 0; k < 12; k++) fx_add(lx + frands() * 6, ly + frands() * 6, frands() * 20, frands() * 20, 0.6f, RGBA(130, 90, 52, 255), 5);
                if (mine) { G.woodUsed--; tool = TOOL_WOOD; wallStage = 0; }
            }
        }
    }
    if (!inMap || uiUsed || !mpress) return;
    if (tool == TOOL_TURRET) {
        if (!turret_can_place(toolType, lx, ly)) { sfx_play(SFX_DENY); return; }
        if (TT_AIMED[toolType]) { tool = TOOL_AIM; aimTurret = -1; pendX = lx; pendY = ly; return; }
        int id = turret_place(toolType, toolBuild, lx, ly, -PI / 2);
        if (id >= 0 && carryHP >= 0) { G.tur[id].hp = G.tur[id].hpMax * carryHP; carryHP = -1; }
        if (id >= 0 && !(IsKeyDown(KEY_LEFT_SHIFT) && turret_avail(toolType) > 0)) tool = TOOL_NONE;
    } else if (tool == TOOL_AIM) {
        if (aimTurret >= 0) {
            Turret *t = &G.tur[aimTurret];
            float a = atan2f(ly - t->y, lx - t->x);
            t->aim = a; t->ang = a;
            if (t->type == TT_SINGULARITY) {
                float d = fminf(sqrtf(sq(lx - t->x) + sq(ly - t->y)), t->range);
                t->tx = t->x + cosf(a) * d; t->ty = t->y + sinf(a) * d;
            }
            sfx_play(SFX_CLICK);
            tool = TOOL_NONE; aimTurret = -1;
        } else {
            float a = atan2f((float)(ly - pendY), (float)(lx - pendX));
            int id = turret_place(toolType, toolBuild, pendX, pendY, a);
            if (id >= 0) {
                Turret *t = &G.tur[id];
                if (carryHP >= 0) { t->hp = t->hpMax * carryHP; carryHP = -1; }
                if (t->type == TT_SINGULARITY) {
                    float d = fminf(sqrtf(sq(lx - t->x) + sq(ly - t->y)), t->range);
                    t->tx = t->x + cosf(a) * d; t->ty = t->y + sinf(a) * d;
                }
            } else sfx_play(SFX_DENY);
            tool = TOOL_NONE;
        }
    } else if (tool == TOOL_WALL) {
        if (!wallStage) { wallStage = 1; wx0 = lx; wy0 = ly; sfx_play(SFX_CLICK); }
        else {
            float dx = (float)(lx - wx0), dy = (float)(ly - wy0), L = sqrtf(dx * dx + dy * dy);
            int ex = lx, ey = ly;
            if (L > 40) { ex = wx0 + (int)(dx / L * 40); ey = wy0 + (int)(dy / L * 40); }
            if (reinforce_bank(wx0, wy0, ex, ey) > 0) {
                G.wallsUsed++;
                sfx_play(SFX_WALL);
                tool = TOOL_NONE;
            } else { sfx_play(SFX_DENY); say("Reinforce along land, next to the water"); }
            wallStage = 0;
        }
    } else if (tool == TOOL_WOOD) {
        if (!wallStage) { wallStage = 1; wx0 = lx; wy0 = ly; sfx_play(SFX_CLICK); }
        else {
            float dx = (float)(lx - wx0), dy = (float)(ly - wy0), L = sqrtf(dx * dx + dy * dy);
            int ex = lx, ey = ly;
            if (L > 32) { ex = wx0 + (int)(dx / L * 32); ey = wy0 + (int)(dy / L * 32); }
            if (wall_place(wx0, wy0, ex, ey, SO_BARR, 1, ST.woodHP, 0) >= 0) {
                G.woodUsed++;
                sfx_play(SFX_WALL);
                tool = TOOL_NONE;
            } else sfx_play(SFX_DENY);
            wallStage = 0;
        }
    } else if (tool == TOOL_ABIL) {
        if (abSel == AB_ICEDAM) {
            if (!wallStage) { wallStage = 1; wx0 = lx; wy0 = ly; return; }
            ability_cast(AB_ICEDAM, (float)wx0, (float)wy0, (float)lx, (float)ly);
            wallStage = 0;
        } else ability_cast(abSel, (float)lx, (float)ly, 0, 0);
        tool = TOOL_NONE;
    } else {
        selTurret = turret_at(lx, ly);
        if (selTurret >= 0) sfx_play(SFX_CLICK);
    }
}

static void draw_results(void) {
    uiBlock = 0;
    LevelRun *L = &G.L;
    int w = 300, h = 196, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 140});
    panel(x, y, w, h, UI_PANEL);
    const char *ttl = L->won ? (L->perfect ? "PERFECT HOLD!" : "CAMP HELD!") : "CAMP FLOODED";
    TBIG(ttl, x + w / 2 - TWB(ttl, 20) / 2, y + 10, 20, L->won ? (L->perfect ? UI_GOLD : UI_GOOD) : UI_BAD);
    char b[96];
    snprintf(b, sizeof b, "Drops destroyed   %s", fmtn(S->killed));
    TS(b, x + 20, y + 40, UI_TEXT);
    snprintf(b, sizeof b, "Reached the camp  %s", fmtn(S->absorbed));
    TS(b, x + 20, y + 52, UI_TEXT);
    snprintf(b, sizeof b, "Camp left         %d%%", (int)ceilf(clampf(L->campHP / L->campHPMax, 0, 1) * 100));
    TS(b, x + 20, y + 64, UI_TEXT);
    int lost = 0;
    for (int t = 0; t < TT_COUNT; t++) lost += G.lost[t];
    snprintf(b, sizeof b, "Turrets lost      %d", lost);
    TS(b, x + 20, y + 76, UI_TEXT);
    R(x + 16, y + 92, w - 32, 1, UI_PANEL2);
    int ry = y + 100;
    ico_cur(CUR_SCRAP, x + 20, ry + 1);
    snprintf(b, sizeof b, "+%s scrap", fmtn(rwScrap));
    TS(b, x + 31, ry, UI_SCRAP);
    ry += 12;
    if (rwSeal) { ico_cur(CUR_SEAL, x + 20, ry + 1); TS("+1 seal  (first clear)", x + 31, ry, UI_SEAL); ry += 12; }
    if (rwStar) { ico_cur(CUR_STAR, x + 20, ry + 1); TS("+1 star  (perfect)", x + 31, ry, UI_GOLD); ry += 12; }
    if (rwMile) {
        ico_cur(CUR_STAR, x + 20, ry + 1);
        snprintf(b, sizeof b, "+%d star  (lifetime drops milestone)", rwMile);
        TS(b, x + 31, ry, UI_GOLD);
    }
    if (!L->won) TS("Spend scrap in the skill tree, then try again.", x + 20, y + h - 40, UI_DIM);
    int by = y + h - 24;
    if (button(x + 10, by, 66, 16, "RETRY", 1, UI_PANEL2) || IsKeyPressed(KEY_R)) { enter_level(curLevel, curMode); return; }
    if (button(x + 80, by, 70, 16, "SKILLS", 1, UI_PANEL2)) { scene = SC_TREE; return; }
    if (button(x + 154, by, 66, 16, "LEVELS", 1, UI_PANEL2)) { scene = SC_LEVELS; selLevel = -1; return; }
    int nx = curLevel + 1;
    if (L->won && nx < NLEVELS && button(x + 224, by, 66, 16, "NEXT", 1, (Color){40, 110, 70, 255})) { selLevel = nx; selMode = 0; scene = SC_LEVELS; return; }
    uiUsed = 1;
}

static void draw_pause(void) {
    uiBlock = 0;
    int w = 180, h = 150, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 120});
    panel(x, y, w, h, UI_PANEL);
    TC("PAUSED", x + w / 2, y + 8, UI_GOLD);
    if (button(x + 20, y + 24, w - 40, 18, "RESUME", 1, (Color){40, 110, 70, 255}) || IsKeyPressed(KEY_ESCAPE)) pauseMenu = 0;
    else if (button(x + 20, y + 46, w - 40, 18, "RESTART", 1, UI_PANEL2)) enter_level(curLevel, curMode);
    else if (button(x + 20, y + 68, w - 40, 18, "HOW TO PLAY", 1, UI_PANEL2)) { helpOpen = 1; pauseMenu = 0; }
    else if (button(x + 20, y + 90, w - 40, 18, "SETTINGS", 1, UI_PANEL2)) settingsOpen = 1;
    else if (button(x + 20, y + 112, w - 40, 18, "QUIT LEVEL", 1, (Color){90, 40, 44, 255})) { scene = SC_LEVELS; selLevel = -1; pauseMenu = 0; }
    uiUsed = 1;
}

static void draw_help(void) {
    uiBlock = 0;
    int w = 404, h = 256, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 140});
    panel(x, y, w, h, UI_PANEL);
    TC("HOW TO HOLD THE LINE", x + w / 2, y + 8, UI_GOLD);
    static const char *L[] = {
        "The flood is real water: every speck of blue is a drop.",
        "It runs downhill to your camp. Don't let it in.",
        "",
        "1-7     pick a turret (press again to switch build)",
        "Click   place it on solid ground. Lance/Gust/Void: click to aim",
        "F       reinforce a bank - click start, click end",
        "G       wood wall (unlock CARPENTRY) - start, end",
        "Z       remove a barricade / pick up a wood wall",
        "Q W E R abilities (unlocked in the skill tree)",
        "Space   start the flood / pause    Tab  game speed",
        "Wheel   zoom    right-drag / arrows  pan",
        "Right   cancel   M move   X remove selected turret",
        "",
        "Water eats the banks. Turrets on crumbling ground fall in,",
        "and turrets the flood swallows drown. Build a step back.",
        "Every drop destroyed earns scrap, even when you lose.",
    };
    for (int i = 0; i < (int)(sizeof L / sizeof L[0]); i++) TS(L[i], x + 14, y + 24 + i * 12, i < 2 || i > 12 ? UI_TEXT : (Color){180, 200, 230, 255});
    if (button(x + w / 2 - 40, y + h - 22, 80, 16, "GOT IT", 1, (Color){40, 110, 70, 255}) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
        helpOpen = 0;
        SV.seenTips = 1;
        save_write();
    }
    uiUsed = 1;
}

static void play_keys(void) {
    if (helpOpen || pauseMenu || settingsOpen || G.L.finished) return;
    for (int t = 0; t < TT_COUNT; t++)
        if (IsKeyPressed(KEY_ONE + t)) select_turret_tool(t);
    if (IsKeyPressed(KEY_Q)) select_ability(0);
    if (IsKeyPressed(KEY_W)) select_ability(1);
    if (IsKeyPressed(KEY_E)) select_ability(2);
    if (IsKeyPressed(KEY_R)) select_ability(3);
    if (IsKeyPressed(KEY_F)) select_wall();
    if (IsKeyPressed(KEY_G)) select_wood();
    if (IsKeyPressed(KEY_SPACE)) {
        if (!G.L.started) G.L.started = 1;
        else paused = !paused;
    }
    if (IsKeyPressed(KEY_TAB)) { speedIdx = (speedIdx + 1) % 3; paused = 0; }
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (tool != TOOL_NONE) cancel_tool();
        else if (selTurret >= 0) selTurret = -1;
        else pauseMenu = 1;
    }
    if (SV.dev && IsKeyPressed(KEY_K)) { G.L.finished = 1; G.L.won = 1; G.L.perfect = 1; }
}

static void camera_input(void) {
    if (helpOpen || pauseMenu || settingsOpen || G.L.finished) { panDrag = 0; return; }
    int inMap = my >= MAPY && my < BAR_Y;
    if (wheel != 0 && inMap) {
        float wx, wy;
        screen_to_world((float)mx, (float)my, &wx, &wy);
        float nz = clampf(camZ + (wheel > 0 ? 1 : -1), 1, 3);
        if (nz != camZ) {
            camZ = nz;
            camX = wx - (mx - SW / 2.f) / camZ;
            camY = wy - (my - MAPY - MH / 2.f) / camZ;
        }
    }
    int rdown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    if ((rpress || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) && inMap) { panDrag = 1; rMoved = 0; panSX = (float)mx; panSY = (float)my; panCX = camX; panCY = camY; }
    if (panDrag && rdown) {
        float dx = mx - panSX, dy = my - panSY;
        if (fabsf(dx) + fabsf(dy) > 3) rMoved = 1;
        if (rMoved) { camX = panCX - dx / camZ; camY = panCY - dy / camZ; }
    }
    if (!rdown) panDrag = 0;
    float pan = 260 * GetFrameTime() / camZ;
    if (IsKeyDown(KEY_LEFT)) camX -= pan;
    if (IsKeyDown(KEY_RIGHT)) camX += pan;
    if (IsKeyDown(KEY_UP)) camY -= pan;
    if (IsKeyDown(KEY_DOWN)) camY += pan;
    cam_clamp();
}

static void play_update(float dt) {
    LevelRun *L = &G.L;
    g_sfxMute = 0;
    play_keys();
    camera_input();
    world_mouse(&lastWX, &lastWY);
    int frozen = paused || pauseMenu || helpOpen || settingsOpen || L->finished;
    if (!frozen) {
        simAcc += dt * SPEEDS[speedIdx];
        if (simAcc > 0.25f) simAcc = 0.25f;
        int steps = 0;
        while (simAcc >= 1 / 60.f && steps < 6) { game_update(1 / 60.f); simAcc -= 1 / 60.f; steps++; }
    }
    if (warnT > 0) warnT -= dt;
    if (L->started && !L->finished)
        for (int i = 0; i < L->nsurges && i < 32; i++) {
            if (warned & (1u << i)) continue;
            if (L->t >= L->surges[i].t0 - 3.5f) { warned |= 1u << i; warnT = 3.4f; warnSurge = i; sfx_play(SFX_SURGE); }
            break;
        }
    if (L->finished && !resultsDone) { resultsDone = 1; grant_rewards(); tool = TOOL_NONE; selTurret = -1; music_stinger(L->won); }
    terrain_update();
    compose();
    shakeX = shakeY = 0;
    if (SV.shake && G.shake > 0) { shakeX = (float)(int)(frands() * G.shake); shakeY = (float)(int)(frands() * G.shake); }
    world_pass_begin();
    if (!L->finished) draw_tool_overlay_world();
    EndTextureMode();
}

static void draw_flood_warning(void) {
    float k = warnT, a = fminf(1, fminf(k / 0.4f, (3.4f - k) / 0.15f));
    if (a <= 0) return;
    int on = ((int)(k * 4)) & 1, y = MAPY + 22, sz = 20;
    const char *m = "!! FLOOD INCOMING !!";
    int tw = TWB(m, sz), w = tw + 40, x = (SW - w) / 2;
    R(x, y, w, 30, CA((Color){14, 10, 16, 215}, a));
    for (int i = 0; i < w; i += 8) {
        Color hz = ((i / 8 + (int)(T * 6)) & 1) ? (Color){240, 70, 50, 255} : (Color){26, 20, 24, 255};
        R(x + i, y, 4, 3, CA(hz, a));
        R(x + i + 4, y + 27, 4, 3, CA(hz, a));
    }
    Color tc = on ? (Color){255, 236, 220, 255} : (Color){255, 76, 56, 255};
    TBIG(m, x + 20 + 2, y + 6 + 2, sz, CA((Color){0, 0, 0, 255}, a * 0.6f));
    TBIG(m, x + 20, y + 6, sz, CA(tc, a));
    char b[40];
    snprintf(b, sizeof b, "SURGE %d OF %d", warnSurge + 1, G.L.nsurges);
    TC(b, SW / 2, y + 33, CA(UI_GOLD, a));
}

static void scene_play(void) {
    LevelRun *L = &G.L;
    uiBlock = L->finished || helpOpen || pauseMenu || settingsOpen;
    R(0, 0, SW, SH, UI_BG);
    present_world();
    if (!L->finished) tool_labels();
    hud_top();
    hud_bottom();
    if (!L->finished && !pauseMenu && !helpOpen) turret_panel();
    if (!L->started && !helpOpen) {
        const char *m = "Place turrets beside the river, then START FLOOD (Space)";
        int w = TW(m) + 12;
        panel(SW / 2 - w / 2, MAPY + 4, w, 14, (Color){20, 30, 48, 220});
        TC(m, SW / 2, MAPY + 7, UI_TEXT);
    }
    if (warnT > 0 && !L->finished) draw_flood_warning();
    if (paused && !pauseMenu && !L->finished) TC("PAUSED - Space to resume", SW / 2, MAPY + 6, UI_GOLD);
    if (L->finished) draw_results();
    else if (helpOpen) draw_help();
    else if (pauseMenu && !settingsOpen) draw_pause();
    if (settingsOpen) draw_settings();
    if (scene != SC_PLAY) return;
    if (!L->finished && !pauseMenu && !helpOpen && !settingsOpen) world_input();
}

static void dev_keys(void) {
    static double devT[4];
    int c;
    while ((c = GetCharPressed()) > 0) {
        if (c < 32 || c > 126) continue;
        if (scene == SC_PLAY) { memset(devBuf, 0, sizeof devBuf); continue; }
        memmove(devBuf, devBuf + 1, 3);
        memmove(devT, devT + 1, 3 * sizeof devT[0]);
        devBuf[3] = (char)c;
        devBuf[4] = 0;
        devT[3] = GetTime();
        if (!strcmp(devBuf, "2323") && devT[3] - devT[0] < 2.0) {
            SV.dev = !SV.dev;
            if (SV.dev) {
                SV.cur[CUR_SCRAP] += 50000; SV.cur[CUR_SEAL] += 30; SV.cur[CUR_STAR] += 30;
                say("DEV MODE ON  (+resources, all levels, K = win level)");
            } else say("DEV MODE OFF");
            save_write();
            memset(devBuf, 0, sizeof devBuf);
        }
    }
}

static RenderTexture2D upRT;
static int upN;
static float scaleX = 2, scaleY = 2;
static void present(void) {
    int W = GetScreenWidth(), H = GetScreenHeight();
    float s = fminf((float)W / SW, (float)H / SH);
    if (s < 1) s = 1;
    float si = floorf(s + 1e-3f);
    int whole = s - si < 1e-3f;
    if (whole) s = si;
    float dw = whole ? SW * s : roundf(SW * s), dh = whole ? SH * s : roundf(SH * s);
    if (W - dw < 3) dw = (float)W;
    if (H - dh < 3) dh = (float)H;
    scaleS = s;
    scaleX = dw / SW;
    scaleY = dh / SH;
    offX = floorf((W - dw) * 0.5f);
    offY = floorf((H - dh) * 0.5f);
    int N = whole && dw == SW * s && dh == SH * s ? 0 : (int)ceilf(fmaxf(scaleX, scaleY));
    if (N > 6) N = 6;
    if (N >= 2 && N != upN) {
        if (upN) UnloadRenderTexture(upRT);
        upRT = LoadRenderTexture(SW * N, SH * N);
        SetTextureFilter(upRT.texture, TEXTURE_FILTER_BILINEAR);
        upN = N;
    }
    if (N >= 2) {
        BeginTextureMode(upRT);
        DrawTexturePro(screenRT.texture, (Rectangle){0, 0, SW, -SH}, (Rectangle){0, 0, (float)(SW * N), (float)(SH * N)}, (Vector2){0, 0}, 0, WHITE);
        EndTextureMode();
    }
    BeginDrawing();
    ClearBackground(UI_BG);
    if (N >= 2) DrawTexturePro(upRT.texture, (Rectangle){0, 0, (float)(SW * N), (float)(-SH * N)}, (Rectangle){offX, offY, dw, dh}, (Vector2){0, 0}, 0, WHITE);
    else DrawTexturePro(screenRT.texture, (Rectangle){0, 0, SW, -SH}, (Rectangle){offX, offY, dw, dh}, (Vector2){0, 0}, 0, WHITE);
    EndDrawing();
}

static void shot(const char *name) {
    Image im = LoadImageFromTexture(screenRT.texture);
    ImageFlipVertical(&im);
    char p[400];
    snprintf(p, sizeof p, "%s/%s.png", shotDir, name);
    ExportImage(im, p);
    UnloadImage(im);
}

static void frame_draw(float dt) {
    uiUsed = 0;
    if (scene == SC_TITLE) title_update(dt);
    else if (scene == SC_PLAY) play_update(dt);
    else g_sfxMute = 0;
    BeginTextureMode(screenRT);
    ClearBackground(UI_BG);
    if (scene == SC_TITLE) scene_title(dt);
    else if (scene == SC_LEVELS) scene_levels();
    else if (scene == SC_TREE) scene_tree();
    else scene_play();
    if (toastT > 0) {
        int w = TW(toast) + 14;
        panel(SW / 2 - w / 2, SH / 2 - 60, w, 16, (Color){30, 40, 64, 235});
        TC(toast, SW / 2, SH / 2 - 56, UI_GOLD);
    }
    tip_draw();
    if (SV.showFps) {
        char b[48];
        snprintf(b, sizeof b, "%d FPS  %d thr", GetFPS(), par_threads());
        TS(b, SW - 90, MAPY + 2, UI_GOOD);
    }
    EndTextureMode();
}

static void run_sim(float secs) {
    int n = (int)(secs * 60);
    for (int i = 0; i < n && !G.L.finished; i++) game_update(1 / 60.f);
}

static void shots_run(void) {
    SV.dev = 1;
    SV.cur[0] = 4000; SV.cur[1] = 8; SV.cur[2] = 5;
    for (int k = 0; k < 30; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("01_title");
    scene = SC_LEVELS; selLevel = -1;
    frame_draw(0); shot("02_levels");
    selLevel = 2; selMode = 1;
    frame_draw(0); shot("03_modal");
    selLevel = -1;
    for (int i = 0; i < NNODES; i++) {
        const char *k = NODES[i].key;
        if (!strncmp(k, "rep", 3) || !strcmp(k, "base") || !strcmp(k, "salv") || !strcmp(k, "sco_unl") || !strcmp(k, "met_unl") || !strcmp(k, "found"))
            NODES[i].rank = NODES[i].maxr > 0 ? NODES[i].maxr / 2 + 1 : 1;
    }
    stats_compute();
    scene = SC_TREE;
    mx = 262; my = 168;
    frame_draw(0); shot("04_tree");
    for (int i = 0; i < NNODES; i++) NODES[i].rank = NODES[i].maxr > 0 ? NODES[i].maxr : 1;
    stats_compute();
    mx = -100; my = -100;
    struct { int lv, md; float secs; int types[10]; int nt; const char *nm; float zoom, zx, zy; } runs[] = {
        {0, 0, 50, {TT_REPEATER, TT_REPEATER, TT_REPEATER, TT_SCORCHER}, 4, "05_meadow", 1, 0, 0},
        {2, 0, 60, {TT_SCORCHER, TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_LANCE, TT_GUST, TT_HOWITZER}, 8, "06_hex_zoom", 2, 320, 156},
        {3, 0, 55, {TT_LANCE, TT_LANCE, TT_REPEATER, TT_REPEATER, TT_SCORCHER}, 5, "07_canyon", 1, 0, 0},
        {7, 0, 60, {TT_GUST, TT_HOWITZER, TT_HOWITZER, TT_ARC, TT_LANCE}, 5, "08_lava", 1, 0, 0},
        {9, 0, 65, {TT_SCORCHER, TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_SINGULARITY, TT_HOWITZER}, 6, "09_glacier", 1, 0, 0},
        {11, 2, 70, {TT_SCORCHER, TT_SCORCHER, TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_SINGULARITY, TT_HOWITZER, TT_LANCE}, 9, "10_deluge_horde", 1, 0, 0},
        {11, 2, 70, {TT_SCORCHER, TT_SCORCHER, TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_SINGULARITY, TT_HOWITZER, TT_LANCE}, 9, "11_deluge_zoom3", 3, 336, 170},
        {4, 0, 75, {TT_REPEATER, TT_REPEATER, TT_SCORCHER}, 3, "12_delta_erosion", 1, 0, 0},
    };
    for (int r = 0; r < (int)(sizeof runs / sizeof runs[0]); r++) {
        enter_level(runs[r].lv, runs[r].md);
        helpOpen = 0;
        rng_seed(1234 + r);
        auto_place(runs[r].types, runs[r].nt);
        G.L.started = 1;
        run_sim(runs[r].secs);
        warned = ~0u;
        camZ = runs[r].zoom;
        if (camZ > 1) { camX = runs[r].zx; camY = runs[r].zy; cam_clamp(); }
        if (r == 1) { tool = TOOL_TURRET; toolType = TT_ARC; mx = 300; my = 120; }
        T += 1;
        frameNo += 7;
        paused = 1;
        frame_draw(0);
        paused = 0;
        shot(runs[r].nm);
        tool = TOOL_NONE; mx = -100; my = -100;
        printf("%s: killed %.0f absorbed %.0f alive %d camp %.0f/%.0f collapses %d\n", runs[r].nm, S->killed, S->absorbed, S->np, G.L.campHP, G.L.campHPMax, S->collapses);
    }
    G.L.finished = 1; G.L.won = 1; G.L.perfect = 0;
    resultsDone = 0;
    frame_draw(0); shot("13_results");
    resultsDone = 1;
    enter_level(0, 0);
    helpOpen = 0;
    for (int t = 0; t < TT_COUNT; t++)
        for (int b = 0; b < 3; b++) {
            int id = turret_place(t, b, 30 + t * 30, 190 + b * 36, -PI / 4 + t * 0.45f + b * 0.3f);
            if (id >= 0) { G.tur[id].ang = G.tur[id].aim; G.tur[id].warm = 0; }
        }
    camZ = 2; camX = 130; camY = 226; cam_clamp();
    for (int k = 0; k < 20; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("14_turrets");
    for (int i = 0; i < NNODES; i++)
        if (NODES[i].eff != 0 && NODES[i].shape != 1) NODES[i].rank = 0;
    stats_compute();
    enter_level(0, 0);
    helpOpen = 0;
    for (int t = 0; t < TT_COUNT; t++)
        for (int b = 0; b < 3; b++) {
            int id = turret_place(t, b, 30 + t * 30, 190 + b * 36, -PI / 4 + t * 0.45f + b * 0.3f);
            if (id >= 0) { G.tur[id].ang = G.tur[id].aim; G.tur[id].warm = 0; }
        }
    camZ = 2; camX = 130; camY = 226; cam_clamp();
    for (int k = 0; k < 20; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("16_turrets_base");
    for (int i = 0; i < NNODES; i++) NODES[i].rank = NODES[i].maxr > 0 ? NODES[i].maxr : 1;
    stats_compute();
    enter_level(0, 0);
    helpOpen = 0;
    G.L.started = 1;
    for (int k = 0; k < 160 && G.L.campHP > G.L.campHPMax * 0.35f; k++) run_sim(1);
    camZ = 3; camX = G.L.camps[0].x; camY = G.L.camps[0].y; cam_clamp();
    for (int k = 0; k < 6; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
    paused = 1;
    frame_draw(0);
    paused = 0;
    shot("15_camp_flood");
    enter_level(2, 0);
    helpOpen = 0;
    G.L.started = 1;
    run_sim(0.8f);
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    for (int k = 0; k < 12; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("17_flood_warning");
}


#include <time.h>
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void set_rank(const char *k, int r) {
    for (int i = 0; i < NNODES; i++)
        if (!strcmp(NODES[i].key, k)) { NODES[i].rank = r; return; }
    printf("no node %s\n", k);
}
static void profile(int p) {
    for (int i = 0; i < NNODES; i++) NODES[i].rank = 0;
    set_rank("rep_unl", 1);
    if (p >= 1) { set_rank("base", 1); set_rank("rep_dmg", 2); set_rank("rep_cnt", 1); }
    if (p >= 2) { set_rank("rep_dmg", 4); set_rank("rep_rate", 2); set_rank("rep_cnt", 2); set_rank("sco_unl", 1); set_rank("sco_dmg", 1); set_rank("salv", 1); }
    if (p >= 3) {
        set_rank("rep_dmg", 6); set_rank("rep_rate", 4); set_rank("rep_rng", 2); set_rank("rep_cnt", 3); set_rank("rep_hp", 2); set_rank("rep_s1", 2);
        set_rank("sco_dmg", 4); set_rank("sco_rate", 2); set_rank("sco_cnt", 1); set_rank("sco_hp", 2);
        set_rank("gus_unl", 1); set_rank("lan_unl", 1); set_rank("lan_dmg", 2); set_rank("met_unl", 1); set_rank("base", 3); set_rank("found", 1); set_rank("salv", 3); set_rank("mason", 1);
    }
    if (p >= 4) {
        for (int i = 0; i < NNODES; i++) {
            Node *n = &NODES[i];
            if (n->cur == CUR_STAR) continue;
            if (n->eff == 10) continue;
            if (n->cur == CUR_SCRAP) n->rank = n->maxr > 0 ? (n->maxr + 1) / 2 : 0;
            else n->rank = 1;
        }
    }
    if (p >= 5) for (int i = 0; i < NNODES; i++) NODES[i].rank = NODES[i].maxr > 0 ? NODES[i].maxr : 3;
    stats_compute();
}
static void bench(int lv, int mode, int prof, int verbose) {
    profile(prof);
    game_start_level(lv, mode);
    int types[40], nt = 0;
    int order[TT_COUNT] = {TT_SCORCHER, TT_REPEATER, TT_ARC, TT_HOWITZER, TT_LANCE, TT_GUST, TT_SINGULARITY};
    for (int k = 0; k < TT_COUNT; k++) {
        int t = order[k];
        if (!ST.t[t].unlocked) continue;
        int c = ST.t[t].count - G.L.countPenalty;
        if (c < 1) c = 1;
        for (int q = 0; q < c && nt < 40; q++) types[nt++] = t;
    }
    rng_seed(777 + lv);
    auto_place(types, nt);
    int placed = 0;
    for (int i = 0; i < G.ntur; i++) placed += G.tur[i].alive;
    G.L.started = 1;
    double t0 = now_s(), simT = 0;
    int maxp = 0, steps = 0;
    while (!G.L.finished && steps < 60 * 900) {
        double a = now_s();
        game_update(1 / 60.f);
        simT += now_s() - a;
        steps++;
        if (S->np > maxp) maxp = S->np;
        if (verbose && steps % (60 * 5) == 0) {
            printf("  t=%4.0f np=%6d killed=%7.0f absorbed=%6.0f camp=%5.1f%% pel=%d\n", G.L.t, S->np, S->killed, S->absorbed, 100 * G.L.campHP / G.L.campHPMax, G.npel);
            for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive) printf("    tur %d type %d at %.0f,%.0f warm %.2f cd %.2f hasT %d tgt %.0f,%.0f rate %.2f dmg %.1f range %.0f hp %.0f\n", i, G.tur[i].type, G.tur[i].x, G.tur[i].y, G.tur[i].warm, G.tur[i].cd, G.tur[i].hasT, G.tur[i].tx, G.tur[i].ty, G.tur[i].rate, G.tur[i].dmg, G.tur[i].range, G.tur[i].hp);
        }
    }
    int lost = 0;
    for (int t = 0; t < TT_COUNT; t++) lost += G.lost[t];
    float scrap = (float)(S->killed * G.L.scrapPerDrop * ST.scrap) + (G.L.won ? G.L.clearBonus * (1 + ST.bounty) : 0);
    printf("L%-2d m%d p%d | %s camp %5.1f%% | t %5.0fs | drops %7.0f killed %7.0f absorbed %6.0f | turrets %d lost %d | maxalive %6d | step %.2fms | scrap %.0f\n",
           lv + 1, mode, prof, G.L.won ? "WIN " : "LOSS", 100 * G.L.campHP / G.L.campHPMax, G.L.t, S->spawned, S->killed, S->absorbed, placed, lost, maxp, simT / steps * 1000, scrap);
    double bt[TT_COUNT] = {0};
    int ct[TT_COUNT] = {0};
    for (int i = 0; i < MAXTUR; i++) if (G.tur[i].type >= 0 && G.tur[i].type < TT_COUNT && (G.tur[i].alive || S->kills[i])) { bt[G.tur[i].type] += S->kills[i]; ct[G.tur[i].type] += G.tur[i].alive; }
    printf("      kills by type:");
    for (int t = 0; t < TT_COUNT; t++) if (ct[t] || bt[t] > 0) printf(" %s(x%d)=%.0f", TT_NAME[t], ct[t], bt[t]);
    printf(" napalm=%u abil=%u\n", S->kills[90], S->kills[64] + S->kills[66]);
    (void)t0;
}

int main(int argc, char **argv) {
    if (!vmark[0]) return 1;
    if (argc >= 3 && !strcmp(argv[1], "--cost")) {
        sim_alloc(); tree_build(); save_defaults();
        for (int pr = 0; pr <= 5; pr++) {
            profile(pr);
            double sc = 0, se = 0, stv = 0;
            for (int i = 0; i < NNODES; i++) {
                Node *n = &NODES[i];
                int r = n->rank;
                if (n->eff == 0 && n->tt == 0) continue;
                for (int k = 0; k < r; k++) {
                    n->rank = k;
                    float c = node_cost(i);
                    if (n->cur == CUR_SCRAP) sc += c; else if (n->cur == CUR_SEAL) se += c; else stv += c;
                }
                n->rank = r;
            }
            int tur = 0;
            for (int t = 0; t < TT_COUNT; t++) if (ST.t[t].unlocked) tur += ST.t[t].count;
            printf("profile %d: scrap %.0f seals %.0f stars %.0f turrets %d\n", pr, sc, se, stv, tur);
        }
        return 0;
    }
    if (argc >= 5 && !strcmp(argv[1], "--bench")) {
        sim_alloc(); tree_build(); save_defaults(); g_sfxMute = 1;
        bench(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argc > 5);
        return 0;
    }
    upd_boot();
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--shots") && i + 1 < argc) { shotMode = 1; snprintf(shotDir, sizeof shotDir, "%s", argv[i + 1]); }
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1280, 720, GAME_NAME " v" GAME_VERSION);
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL);
    {
        Image ic = GenImageColor(32, 32, BLANK);
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) {
                float dx = (x - 15.5f) / 11.f, dy = (y - 19.f) / 11.f;
                int inside = dx * dx + dy * dy < 1 || (y < 19 && y > 3 && fabsf(x - 15.5f) < (y - 3) * 0.72f);
                if (inside) ImageDrawPixel(&ic, x, y, (x + y) % 9 == 0 ? (Color){200, 236, 255, 255} : (y > 22 ? (Color){30, 90, 190, 255} : (Color){70, 150, 235, 255}));
            }
        SetWindowIcon(ic);
        UnloadImage(ic);
    }
    F = GetFontDefault();
    sim_alloc();
    tree_build();
    save_read();
    stats_compute();
    sfx_init();
    music_init();
    screenRT = LoadRenderTexture(SW, SH);
    worldRT = LoadRenderTexture(MW, MH);
    spr_build();
    SetTextureFilter(screenRT.texture, TEXTURE_FILTER_POINT);
    SetTextureFilter(worldRT.texture, TEXTURE_FILTER_POINT);
    Image im = GenImageColor(MW, MH, BLACK);
    mapTex = LoadTextureFromImage(im);
    UnloadImage(im);
    frameBuf = malloc(sizeof(uint32_t) * NPIX);
    tcol = malloc(sizeof(uint32_t) * NPIX);
    build_thumbs();
    if (SV.fullscreen) apply_fullscreen();
    upd_start();
    demo_start();
    if (shotMode) {
        shots_run();
        CloseWindow();
        return 0;
    }
    while (!WindowShouldClose() && !quitReq) {
        float dt = GetFrameTime();
        if (dt > 0.1f) dt = 0.1f;
        T += dt;
        frameNo++;
        if (toastT > 0) toastT -= dt;
        Vector2 m = GetMousePosition();
        mx = (int)floorf((m.x - offX) / scaleX);
        my = (int)floorf((m.y - offY) / scaleY);
        mdown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        mpress = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        rpress = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
        rrel = IsMouseButtonReleased(MOUSE_BUTTON_RIGHT);
        wheel = GetMouseWheelMove();
        if (IsKeyPressed(KEY_F11)) { SV.fullscreen = !SV.fullscreen; apply_fullscreen(); }
        dev_keys();
        float wet = (scene == SC_PLAY || scene == SC_TITLE) ? clampf(S->np / 30000.f, 0, 1) * (scene == SC_TITLE ? 0.5f : 1.f) : 0;
        if (scene == SC_PLAY && (paused || pauseMenu || G.L.finished)) wet *= 0.4f;
        audio_frame(wet);
        {
            int mm = scene == SC_PLAY ? (G.L.finished ? 2 : 1) : 0;
            float inten = 0;
            if (scene == SC_PLAY && G.L.started && !G.L.finished) {
                int surge = 0;
                for (int i = 0; i < G.L.nsurges; i++)
                    if (G.L.t >= G.L.surges[i].t0 && G.L.t < G.L.surges[i].t0 + G.L.surges[i].dur) surge = 1;
                inten = surge ? 1.f : clampf((S->np - 600) / 3000.f, 0, 1);
            }
            float duck = scene == SC_PLAY && (paused || pauseMenu || helpOpen || settingsOpen) ? 0.5f : 1.f;
            music_frame(dt, mm, inten, duck);
        }
        frame_draw(dt);
        present();
    }
    save_write();
    CloseWindow();
    return 0;
}

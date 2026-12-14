#include <stdarg.h>
#include <time.h>
#include "raylib.h"
#include "game.h"
#include "sprites.h"

void sfx_init(void);
void audio_frame(float wet, float fan, float frost);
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

enum { U_IDLE, U_CHECKING, U_UPTODATE, U_DOWNLOADING, U_READY, U_FAILED, U_OFFLINE, U_MANUAL };
enum { SC_TITLE, SC_LEVELS, SC_TREE, SC_PLAY, SC_SAVES };
enum { TOOL_NONE, TOOL_TURRET, TOOL_AIM, TOOL_WALL, TOOL_ABIL, TOOL_WOOD };

#define BAR_Y (MAPY + MH)
static const Color UI_PANEL = {26, 36, 56, 255}, UI_PANEL2 = {36, 50, 78, 255}, UI_BG = {12, 18, 30, 255},
                   UI_EDGE = {6, 8, 14, 255}, UI_TEXT = {228, 236, 248, 255}, UI_DIM = {126, 144, 170, 255},
                   UI_GOOD = {120, 226, 132, 255}, UI_BAD = {242, 96, 84, 255}, UI_GOLD = {255, 206, 72, 255},
                   UI_SEAL = {96, 178, 255, 255}, UI_SCRAP = {232, 232, 238, 255}, UI_WATER = {70, 150, 230, 255};
static const Color TT_COL[TT_COUNT] = {{196, 202, 216, 255}, {246, 128, 52, 255}, {96, 214, 255, 255}, {240, 56, 56, 255}, {214, 240, 252, 255}, {170, 180, 96, 255}, {170, 110, 250, 255}, {150, 230, 255, 255}, {136, 220, 96, 255}, {226, 178, 104, 255}};

static RenderTexture2D screenRT, worldRT;
static Texture2D mapTex;
static uint32_t *frameBuf, *tcol;
static Texture2D thumbs[NMAPS];
static Font F;
static int scene = SC_TITLE, quitReq;
static float T;
static int frameNo;
static int mx, my, mdown, mpress, rpress, rrel, uiUsed;
static float wheel;
static float scaleS = 2, offX, offY;
static char toast[96];
static float toastT;

static float camZ = 1, camX = MW / 2.f, camY = MH / 2.f;
static int panDrag, rMoved;
static float panSX, panSY, panCX, panCY;
static float shakeX, shakeY;

static int tool, toolType, toolBuild, aimTurret = -1, selTurret = -1, abSel, wallStage, freeWall;
static int pendX, pendY;
static float carryHP = -1;
static int carryFlv, carryMode = -1;
static float carryMpx, carryMpy, carryAim;
static int need_aim(int type) { return carryMode >= 0 ? carryMode == AIM_MANUAL : aim_default(type) == AIM_MANUAL; }
static void turret_card_panel(int t, int b, int x, int y, int alignBottom);
static int wx0, wy0;
static int paused, pauseMenu, settingsOpen, helpOpen, resultsDone;
static int escUsed;
static int esc_pressed(void) {
    if (escUsed || !IsKeyPressed(KEY_ESCAPE)) return 0;
    escUsed = 1;
    return 1;
}
static int speedIdx;
static const float SPEEDS[3] = {1, 2, 3};
static float simAcc;
static float rwScrap;
static int rwSeal, rwStar, rwMile;
static int prevSurge = -1;
static int selLevel = -1, selMode, levPage;
static float treeX = 0, treeY = 0;
static int treeDrag;
static float dragSX, dragSY;
static int buyMax;
static int curLevel, curMode, curEnd, selEnd = -1;
static int seenDone, warnBase, rwBest;
static float seenPay, heldT;
static char heldMsg[64];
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

static int curHov;
static int button(int x, int y, int w, int h, const char *label, int enabled, Color base) {
    int hov = in(x, y, w, h);
    if (hov) { uiUsed = 1; if (enabled) curHov = 1; }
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
    if (so == SO_WALL && w && w->dam && w->style == 1) {
        int bx = (x + ((y / 3) & 1) * 3) % 6, by = y % 3;
        r = 200; g = 174; b = 120;
        if (by == 0 || bx == 0) { r = 150; g = 124; b = 80; }
        else if (by == 1 && bx < 3) { r = 222; g = 198; b = 146; }
        if (edge == 2) { r = 232; g = 210; b = 160; }
        else if (edge == 3 || edge == 1) { r = 112; g = 90; b = 58; }
    } else if (so == SO_WALL && w && w->dam && w->style == 2) {
        r = 196; g = 232; b = 250;
        if ((hh & 31) == 0) { r = 250; g = 254; b = 255; }
        if (((x * 3 + y * 5) % 11) == 0) { r = 150; g = 206; b = 240; }
        if (edge == 2) { r = 236; g = 250; b = 255; }
        else if (edge) { r = 110; g = 172; b = 220; }
    } else if (so == SO_WALL && w && w->dam) {
        int bw = 5, row = y / 3, bx = (x + (row & 1) * 2) % bw, by = y % 3;
        r = 188; g = 168; b = 132;
        if (by == 0 || bx == 0) { r = 118; g = 100; b = 76; }
        else if ((hh & 7) == 0) { r = 206; g = 188; b = 150; }
        if (edge == 2) { r = 226; g = 210; b = 172; }
        else if (edge == 3) { r = 84; g = 70; b = 52; }
        else if (edge == 1) { r = 108; g = 92; b = 70; }
    } else if (so == SO_WALL) {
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
    float dmg = (w && w->hpMax > 0) ? clampf(1.f - w->hp / w->hpMax, 0, 1) : 0;
    if (dmg > 0.12f) {
        float j = (float)((hh >> 4) & 3) * 0.3f;
        float c1 = fabsf(fmodf(x * 0.61f + y * 0.37f + (float)(id * 7 % 13) + j, 7.f) - 3.5f);
        float c2 = fabsf(fmodf(x * 0.29f - y * 0.71f + 200.f + (float)(id * 3 % 11) + j, 9.f) - 4.5f);
        float thr = (dmg - 0.12f) * 1.3f;
        int crack = c1 < thr * 0.8f || (dmg > 0.45f && c2 < (thr - 0.42f) * 0.8f);
        int hole = dmg > 0.62f && (int)(hh % 100) < (int)((dmg - 0.62f) * 110);
        float dk = 1.f - dmg * 0.28f;
        if (so == SO_BARR) { r = (int)(r * dk * 0.94f + 6 * dmg); g = (int)(g * dk * 0.94f + 4 * dmg); b = (int)(b * dk); }
        else { r = (int)(r * dk); g = (int)(g * dk); b = (int)(b * dk); }
        if (crack) { r = r * 45 / 100; g = g * 45 / 100; b = b * 50 / 100; }
        if (hole) { r = 26; g = 22; b = 24; }
    }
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
    case HT_CHILL:
        if ((hh & 15) < 2) { *r = 236; *g = 250; *b = 255; }
        else { *r = 168 + 40 * k; *g = 214 + 20 * k; *b = 248; }
        break;
    case HT_SEED:
        if ((hh & 15) < 2) { *r = 196; *g = 238; *b = 122; }
        else if ((hh & 7) < 3) { *r = 98; *g = 176; *b = 72; }
        else { *r = 72 + 30 * k; *g = 150 + 20 * k; *b = 64; }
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
static void compose_rect(int RW, int RH, const uint32_t *tc, uint32_t *out, int ostride) {
    int lava = S->theme == THEME_LAVA;
    static const uint8_t PW[6][3] = {{156, 212, 248}, {96, 166, 230}, {66, 134, 214}, {48, 108, 198}, {38, 88, 178}, {30, 70, 156}};
    static const uint8_t PL[6][3] = {{255, 220, 130}, {252, 168, 64}, {240, 128, 42}, {220, 96, 32}, {196, 70, 26}, {168, 50, 22}};
    const uint8_t (*PAL)[3] = lava ? PL : PW;
    const Cell *gg = S->g;
    int fno = frameNo;
    water_field();
    for (int c = 0; c < NCELL; c++)
        if (S->mud[c]) S->mud[c] = (uint8_t)(S->mud[c] * 63 / 64);
    int MY = RH + 2 < MH ? RH + 2 : MH, MX = RW + 2 < MW ? RW + 2 : MW;
    for (int y = 0; y < MY; y++)
        for (int x = 0; x < MX; x++) {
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
    for (int y = 0; y < RH; y++) {
        for (int x = 0; x < RW; x++) {
            int p = y * MW + x, o = y * ostride + x;
            int so = S->solid[p];
            if (so >= SO_WALL && so != SO_TURRET) { out[o] = wall_color(p, so, x, y); continue; }
            uint32_t c = tc[p];
            int m = wMask[p];
            if (!m) { out[o] = c; continue; }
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
            if (!lava && S->mud[ci] > 6) {
                float mk = S->mud[ci] / 255.f * 0.65f;
                wr = lerpf(wr, 128 + (hh & 15), mk); wg = lerpf(wg, 100 + (hh & 15), mk); wb = lerpf(wb, 66 + (hh & 7), mk);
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
            out[o] = PK((int)((c & 255) * ia + wr * alpha), (int)((c >> 8 & 255) * ia + wg * alpha), (int)((c >> 16 & 255) * ia + wb * alpha));
        }
    }
}
static void compose(void) {
    compose_rect(MW, MH, tcol, frameBuf, MW);
    UpdateTexture(mapTex, frameBuf);
}

#define SPR_ANG 64
#define SPR_R 13
#define SPR_CELL (2 * SPR_R + 1)
static Texture2D sprAtlas, iconAtlas;
static int sprCols, angIdx[MAXTUR];
static Color sprTint = {255, 255, 255, 255};
#define TIER_I(lv, s) (SPR_NPAL + ((lv) - 1) * 4 + (s))
#define PALX_N (SPR_NPAL + 20)
static uint8_t PALX[PALX_N][3];
static const uint8_t TIERC[5][4][3] = {
    {{248, 190, 116}, {206, 128, 54}, {140, 78, 30}, {84, 44, 16}},
    {{252, 253, 255}, {204, 212, 230}, {130, 140, 164}, {74, 80, 102}},
    {{255, 242, 150}, {246, 196, 58}, {178, 124, 24}, {104, 68, 12}},
    {{212, 252, 255}, {74, 218, 250}, {22, 136, 196}, {10, 70, 122}},
    {{255, 204, 255}, {234, 94, 252}, {152, 40, 186}, {82, 16, 110}},
};
static int composeFlv;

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
        for (int y = FC - 1; y <= FC + 1; y++)
            if (fgget(12, y) == SPR_I_STEEL || fgget(12, y) == SPR_I_STEELD) fgset(12, y, y == FC + 1 ? SPR_I_BRASS : SPR_I_BRASSH);
        if (lvl == 2) fg_remap(SPR_I_MBD, SPR_I_MB);
        break;
    case TT_SINGULARITY: fg_remap(SPR_I_PU, SPR_I_PUH); fg_remap(SPR_I_PUD, SPR_I_PU); break;
    case TT_CRYO: fg_remap(SPR_I_WB, SPR_I_WB3); fg_remap(SPR_I_WB2, SPR_I_WB); break;
    case TT_SEED: fg_remap(SPR_I_YELD, SPR_I_YEL); break;
    }
    if (lvl < 2) return;
    static const uint8_t ACC[TT_COUNT] = {SPR_I_REDW, SPR_I_F4, SPR_I_EW, SPR_I_REDW, SPR_I_WB3, SPR_I_F4, SPR_I_PUW, SPR_I_EW, SPR_I_GNH, SPR_I_REDW};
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

static const uint8_t FACC[TT_COUNT] = {SPR_I_REDH, SPR_I_F4, SPR_I_EW, SPR_I_REDH, SPR_I_WB3, SPR_I_F4, SPR_I_PUH, SPR_I_EW, SPR_I_GNH, SPR_I_REDH};

static void ft_field_shape(int t, int lv) {
    int gold = lv >= 5;
    uint8_t H = gold ? SPR_I_GOLDH : SPR_I_STEEL, B = gold ? SPR_I_GOLD : SPR_I_STEELD, D = gold ? SPR_I_GOLDD : SPR_I_STEELK;
    if (disc_type(t)) {
        float r0 = t == TT_ARC ? 7.6f : 5.4f, r1 = t == TT_ARC ? 9.1f : 6.9f;
        for (int y = 0; y < SPR_N; y++)
            for (int x = 0; x < SPR_N; x++) {
                float dx = x - FC + 0.f, dy = y - FC + 0.f, d = sqrtf(dx * dx + dy * dy);
                if (d < r0 || d > r1 || !c_body(fgget(x, y))) continue;
                float sec = fmodf(atan2f(dy, dx) + 2 * PI, PI / 4) / (PI / 4);
                if (sec < 0.62f) fgset(x, y, dy < -1.5f ? H : dy > 1.5f ? D : B);
            }
    } else {
        for (int x = 3; x <= 12; x++) {
            int yt = 0, yb = SPR_N - 1, e = x == 3 || x == 12;
            while (yt < FC && !c_body(fgget(x, yt))) yt++;
            while (yb > FC && !c_body(fgget(x, yb))) yb--;
            if (yt < FC - 1) fgset(x, yt, e ? B : H);
            if (yb > FC + 1) fgset(x, yb, e ? D : B);
        }
    }
    if (lv < 2) return;
    if (disc_type(t)) {
        float rr = t == TT_ARC ? 8.3f : 6.1f;
        for (int k = 0; k < 8; k++) {
            float a = k * PI / 4 + PI / 8;
            int x = (int)lroundf(FC + cosf(a) * rr), y = (int)lroundf(FC + sinf(a) * rr);
            if (c_body(fgget(x, y))) fgset(x, y, H);
        }
    } else {
        for (int x = 4; x <= 11; x += 7) {
            int yt = 0, yb = SPR_N - 1;
            while (yt < FC && !c_body(fgget(x, yt))) yt++;
            while (yb > FC && !c_body(fgget(x, yb))) yb--;
            if (yt < FC - 2) fgset(x, yt + 1, H);
            if (yb > FC + 2) fgset(x, yb - 1, H);
        }
    }
    if (lv < 3 || t == TT_ARC) return;
    int yt = 0, yb = SPR_N - 1;
    while (yt < FC && !c_body(fgget(FC, yt))) yt++;
    while (yb > FC && !c_body(fgget(FC, yb))) yb--;
    for (int x = FC - 3; x <= FC + 3; x++) {
        int e = x == FC - 3 || x == FC + 3;
        if (yt >= 3) { fgset(x, yt - 2, e ? B : H); fgset(x, yt - 1, e ? D : B); }
        if (yb <= SPR_N - 4) { fgset(x, yb + 1, e ? D : B); fgset(x, yb + 2, D); }
    }
    uint8_t L = gold ? SPR_I_EW : FACC[t];
    if (yt >= 3) fgset(FC, yt - 1, L);
    if (yb <= SPR_N - 4) fgset(FC, yb + 1, L);
    if (lv >= 5) {
        if (yt >= 4) { fgset(FC, yt - 3, H); fgset(FC - 2, yt - 3, B); fgset(FC + 2, yt - 3, B); }
        if (yb <= SPR_N - 5) fgset(FC, yb + 3, D);
    }
    if (lv < 4) return;
    for (int y = FC - 2; y <= FC + 2; y++) {
        int bx = 0;
        while (bx < FC && !c_body(fgget(bx, y))) bx++;
        if (bx >= 2 && bx < FC) fgset(bx - 1, y, ((y - FC) & 1) ? D : B);
    }
    uint8_t o[SPR_N * SPR_N];
    memcpy(o, fg, sizeof o);
    for (int y = 0; y < SPR_N; y++)
        for (int x = 0; x < SPR_N; x++) {
            if (!c_leg(o[y * SPR_N + x])) continue;
            int nx = x < FC ? x + 1 : x - 1;
            if (nx >= 0 && nx < SPR_N && !o[y * SPR_N + nx]) fgset(nx, y, SPR_I_LEG);
        }
}

static void ft_field_color(int t, int lv) {
    int gold = lv >= 5;
    if (lv >= 2) {
        fg_remap(SPR_I_LEG, SPR_I_STEELK); fg_remap(SPR_I_BRLEG, SPR_I_STEELK);
        uint8_t tip = gold ? SPR_I_GOLDH : SPR_I_STEEL;
        fg_remap(SPR_I_LEGT, tip); fg_remap(SPR_I_BRLEGT, tip); fg_remap(SPR_I_GOLD, tip);
    }
    if (lv >= 4) {
        switch (t) {
        case TT_REPEATER: fg_remap(SPR_I_RED, SPR_I_REDH); break;
        case TT_SCORCHER: fg_remap(SPR_I_F1, SPR_I_F2); fg_remap(SPR_I_F2, SPR_I_F3); break;
        case TT_ARC: fg_remap(SPR_I_CUD, SPR_I_CU); break;
        case TT_LANCE: fg_remap(SPR_I_REDD, SPR_I_RED); break;
        case TT_GUST: fg_remap(SPR_I_WB2, SPR_I_WB); break;
        case TT_SINGULARITY: fg_remap(SPR_I_PUD, SPR_I_PU); break;
        case TT_CRYO: fg_remap(SPR_I_WB2, SPR_I_WB); break;
        case TT_SEED: fg_remap(SPR_I_SEEDD, SPR_I_YELD); break;
        }
    }
    if (gold) { fg_remap(SPR_I_STEELK, SPR_I_GOLDD); fg_remap(SPR_I_NAVYH, SPR_I_GOLDH); fg_remap(SPR_I_BRASSH, SPR_I_GOLDH); fg_remap(SPR_I_MBH, SPR_I_GOLDH); }
}

static void ft_mastery(void) {
    fg_remap(SPR_I_NAVYH, SPR_I_GOLDH);
    fg_remap(SPR_I_BRASSH, SPR_I_GOLDH);
    fg_remap(SPR_I_MBH, SPR_I_GOLDH);
    fg_remap(SPR_I_LEGT, SPR_I_GOLD);
    fg_remap(SPR_I_BRLEGT, SPR_I_GOLD);
    fg_remap(SPR_I_STEELK, SPR_I_GOLDD);
}

static void gun_restore(const uint8_t *keep) {
    for (int y = FC - 3; y <= FC + 3; y++)
        for (int x = 3; x < SPR_N; x++) {
            uint8_t q = keep[y * SPR_N + x];
            if (q == SPR_I_STEEL || q == SPR_I_STEELD || q == SPR_I_MBO || q == SPR_I_BLACK || q == SPR_I_BRASS || q == SPR_I_BRASSH) fg[y * SPR_N + x] = q;
        }
}

static void spr_compose(int t, int b, int f, int legs) {
    spr_decode(legs ? SPR_DATA[t][b][f] : SPR_ICON[t][b][f], fg);
    const int *v = visLv[t];
    if (v[1]) ft_power(t, v[1]);
    uint8_t keep[SPR_N * SPR_N];
    memcpy(keep, fg, sizeof keep);
    if (v[0]) ft_armor(t, v[0]);
    if (v[2]) ft_speed(t, v[2]);
    if (v[3]) ft_range(t, v[3]);
    if (composeFlv) ft_field_shape(t, composeFlv);
    if (t == TT_HOWITZER) gun_restore(keep);
    fg_outline();
    if (v[4]) ft_mastery();
    if (composeFlv) ft_field_color(t, composeFlv);
}

static int nrank(const char *pre, const char *suf) {
    char k[32];
    snprintf(k, sizeof k, "%s%s", pre, suf);
    for (int i = 0; i < NNODES; i++)
        if (!strcmp(NODES[i].key, k)) return NODES[i].rank;
    return 0;
}

static void vis_compute(int t, int v[5]) {
    static const char *TK[TT_COUNT] = {"rep", "sco", "arc", "lan", "gus", "how", "sin", "cry", "see", "bas"};
    int hp = nrank(TK[t], "_hp") + nrank(TK[t], "_hp2"), dm = nrank(TK[t], "_dmg") + nrank(TK[t], "_dmg2");
    int rt = nrank(TK[t], "_rate") + nrank(TK[t], "_rate2"), rg = nrank(TK[t], "_rng") + nrank(TK[t], "_rng2");
    v[0] = hp >= 5 ? 2 : hp >= 2 ? 1 : 0;
    v[1] = dm >= 9 ? 2 : dm >= 3 ? 1 : 0;
    v[2] = rt >= 7 ? 2 : rt >= 2 ? 1 : 0;
    v[3] = rg >= 6 ? 2 : rg >= 2 ? 1 : 0;
    v[4] = nrank(TK[t], "_mast") > 0;
}

static uint8_t b8[64 * SPR_N * SPR_N];
static void spr_up8(void) {
    static uint8_t b2[4 * SPR_N * SPR_N], b4[16 * SPR_N * SPR_N];
    scale2x(fg, SPR_N, SPR_N, b2);
    scale2x(b2, SPR_N * 2, SPR_N * 2, b4);
    scale2x(b4, SPR_N * 4, SPR_N * 4, b8);
}
static void spr_rot(Color *dst, int stride, int ox, int oy, int k) {
    const int S8 = SPR_N * 8;
    double an = k * 2 * 3.14159265358979 / SPR_ANG, ca = cos(an), sa = sin(an);
    for (int dy = -SPR_R; dy <= SPR_R; dy++)
        for (int dx = -SPR_R; dx <= SPR_R; dx++) {
            double sx = dx * ca + dy * sa, sy = -dx * sa + dy * ca;
            int u = (int)floor((sx + SPR_N / 2 + 0.5) * 8), v = (int)floor((sy + SPR_N / 2 + 0.5) * 8);
            uint8_t q = (u < 0 || v < 0 || u >= S8 || v >= S8) ? 0 : b8[v * S8 + u];
            dst[(oy + dy + SPR_R) * stride + ox + dx + SPR_R] = q ? (Color){PALX[q][0], PALX[q][1], PALX[q][2], 255} : BLANK;
        }
}

static void spr_build_type(int t) {
    Color *ap = sprImg.data, *ip = iconImg.data;
    for (int b = 0; b < 3; b++)
        for (int f = 0; f < SPR_FR; f++) {
            spr_compose(t, b, f, 1);
            spr_up8();
            for (int k = 0; k < SPR_ANG; k++) {
                int ci = ((t * 3 + b) * SPR_FR + f) * SPR_ANG + k;
                spr_rot(ap, sprImg.width, ci % sprCols * SPR_CELL, ci / sprCols * SPR_CELL, k);
            }
            spr_compose(t, b, f, 0);
            int ii = ((t * 3 + b) * SPR_FR + f) * SPR_N;
            for (int y = 0; y < SPR_N; y++)
                for (int x = 0; x < SPR_N; x++) {
                    uint8_t q = fg[y * SPR_N + x];
                    ip[y * iconImg.width + ii + x] = q ? (Color){PALX[q][0], PALX[q][1], PALX[q][2], 255} : BLANK;
                }
        }
}

#define FV_SLOTS 24
#define FV_W (16 * SPR_CELL)
static Texture2D fvAtlas;
static int fvKey[FV_SLOTS], fvStamp[FV_SLOTS], fvClock;
static Color fvBuf[FV_W * FV_W];
static void fv_reset(void) { memset(fvKey, 0, sizeof fvKey); memset(fvStamp, 0, sizeof fvStamp); }
static int fv_get(int t, int b, int lv) {
    int key = 1 + t * 64 + b * 8 + lv, s = 0;
    for (int i = 0; i < FV_SLOTS; i++)
        if (fvKey[i] == key) { fvStamp[i] = ++fvClock; return i; }
    for (int i = 1; i < FV_SLOTS; i++)
        if (fvStamp[i] < fvStamp[s]) s = i;
    composeFlv = lv;
    for (int f = 0; f < SPR_FR; f++) {
        spr_compose(t, b, f, 1);
        spr_up8();
        for (int k = 0; k < SPR_ANG; k++) {
            int c = f * SPR_ANG + k;
            spr_rot(fvBuf, FV_W, c % 16 * SPR_CELL, c / 16 * SPR_CELL, k);
        }
    }
    composeFlv = 0;
    UpdateTextureRec(fvAtlas, (Rectangle){(float)(s % 4 * FV_W), (float)(s / 4 * FV_W), FV_W, FV_W}, fvBuf);
    fvKey[s] = key; fvStamp[s] = ++fvClock;
    return s;
}

static int vis_sig(const int v[5]) { return v[0] | v[1] << 2 | v[2] << 4 | v[3] << 6 | v[4] << 8; }

static void spr_build(void) {
    const int total = TT_COUNT * 3 * SPR_FR * SPR_ANG;
    memcpy(PALX, SPR_PAL, sizeof SPR_PAL);
    for (int l = 0; l < 5; l++)
        for (int s = 0; s < 4; s++) memcpy(PALX[SPR_NPAL + l * 4 + s], TIERC[l][s], 3);
    Image fvi = GenImageColor(4 * FV_W, (FV_SLOTS / 4) * FV_W, BLANK);
    fvAtlas = LoadTextureFromImage(fvi);
    UnloadImage(fvi);
    SetTextureFilter(fvAtlas, TEXTURE_FILTER_POINT);
    sprCols = 2048 / SPR_CELL;
    sprImg = GenImageColor(sprCols * SPR_CELL, (total + sprCols - 1) / sprCols * SPR_CELL, BLANK);
    iconImg = GenImageColor(TT_COUNT * 3 * SPR_FR * SPR_N, SPR_N, BLANK);
    for (int t = 0; t < TT_COUNT; t++) {
        vis_compute(t, visLv[t]);
        visSig[t] = vis_sig(visLv[t]);
        if (t < TT_BASE) spr_build_type(t);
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
        if (t >= TT_BASE) continue;
        spr_build_type(t);
        changed = 1;
    }
    if (!changed) return;
    fv_reset();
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
    case TT_CRYO: return (frameNo / 10) & 3;
    case TT_HOWITZER: return (int)lroundf(clampf(spin, 0, 1) * 3);
    case TT_SEED: return (frameNo / 16) & 3;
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
static void turret_blit_fv(int type, int build, int lv, int fr, int k, int ix, int iy, float alpha) {
    int s = fv_get(type, build, lv), c = fr * SPR_ANG + k;
    Rectangle src = {(float)(s % 4 * FV_W + c % 16 * SPR_CELL), (float)(s / 4 * FV_W + c / 16 * SPR_CELL), SPR_CELL, SPR_CELL};
    alpha = clampf(alpha, 0, 1);
    DrawTextureRec(fvAtlas, src, (Vector2){(float)(ix - SPR_R + 1), (float)(iy - SPR_R + 1)}, (Color){0, 0, 0, (unsigned char)(90 * alpha)});
    DrawTextureRec(fvAtlas, src, (Vector2){(float)(ix - SPR_R), (float)(iy - SPR_R)}, CA(sprTint, alpha));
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

static Color field_col(int lv, int dark) {
    if (lv >= 5) return dark ? (Color){170, 120, 30, 255} : (Color){255, 222, 110, 255};
    return dark ? (Color){110, 116, 132, 255} : (Color){222, 228, 240, 255};
}

static void field_extras(const Turret *t, int i, int ix, int iy) {
    if (t->flv >= 5) {
        for (int k = 0; k < 2; k++) {
            uint32_t h = hsh((int)floorf((float)T * 2.5f) + k * 7, i, 41);
            float ph = fmodf((float)T * 2.5f, 1.f), a = (h & 255) / 255.f * 2 * PI, r = 7.f + (h >> 8 & 7);
            int x = ix + (int)lroundf(cosf(a) * r), y = iy + (int)lroundf(sinf(a) * r * 0.8f);
            Color c = CA((Color){255, 236, 160, 255}, sinf(PI * ph));
            R(x, y, 1, 1, c);
            if (ph > 0.3f && ph < 0.7f) { R(x - 1, y, 1, 1, CA(c, 0.5f)); R(x + 1, y, 1, 1, CA(c, 0.5f)); R(x, y - 1, 1, 1, CA(c, 0.5f)); R(x, y + 1, 1, 1, CA(c, 0.5f)); }
        }
    }
    int w = t->flv * 3 - 1, x0 = ix - w / 2;
    R(x0 - 1, iy + 12, w + 2, 4, (Color){10, 12, 22, 200});
    for (int k = 0; k < t->flv; k++) {
        R(x0 + k * 3, iy + 13, 2, 1, field_col(t->flv, 0));
        R(x0 + k * 3, iy + 14, 2, 1, field_col(t->flv, 1));
    }
}

static void muzzle_flash(const Turret *t, int ix, int iy) {
    if (t->flashT <= 0) return;
    float ca = cosf(t->ang), sa = sinf(t->ang);
    BeginBlendMode(BLEND_ADDITIVE);
    switch (t->type) {
    case TT_REPEATER: {
        float k = clampf(t->flashT / 0.06f, 0, 1), d = 10.5f, L;
        float x = t->x + ca * d, y = t->y + sa * d;
        int wide = t->s3 > 0;
        DrawCircleGradient((int)x, (int)y, 3.5f + 2.5f * k + (wide ? 2.f : 0.f), (Color){255, 214, 110, (unsigned char)(210 * k)}, (Color){255, 120, 30, 0});
        L = 3.f + 4.f * k + (wide ? 1.5f : 0.f);
        if (wide) {
            Vector2 a = {x, y}, b = {x + cosf(t->ang - 0.5f) * L, y + sinf(t->ang - 0.5f) * L}, c = {x + cosf(t->ang + 0.5f) * L, y + sinf(t->ang + 0.5f) * L};
            Color fc = {255, 200, 90, (unsigned char)(150 * k)};
            DrawTriangle(a, b, c, fc);
            DrawTriangle(a, c, b, fc);
        }
        DrawLineEx((Vector2){x, y}, (Vector2){x + ca * L, y + sa * L}, 1.5f, (Color){255, 250, 220, (unsigned char)(255 * k)});
        DrawLineEx((Vector2){x - sa * 2.5f, y + ca * 2.5f}, (Vector2){x + sa * 2.5f, y - ca * 2.5f}, 1.f, (Color){255, 226, 150, (unsigned char)(200 * k)});
        R((int)x, (int)y, 1, 1, (Color){255, 255, 240, (unsigned char)(255 * k)});
        break;
    }
    case TT_LANCE: {
        float k = clampf(t->flashT / 0.1f, 0, 1), d = 9.5f;
        float x = t->x + ca * d, y = t->y + sa * d;
        Color c = t->s3 < 0 ? (Color){255, 110, 230, 255} : (Color){255, 74, 60, 255};
        DrawCircleGradient((int)x, (int)y, 4.f + 5.f * k, CA(c, 0.85f * k), CA(c, 0));
        DrawLineEx((Vector2){x - sa * 8 * k, y + ca * 8 * k}, (Vector2){x + sa * 8 * k, y - ca * 8 * k}, 1.f, CA((Color){255, 226, 226, 255}, k));
        DrawLineEx((Vector2){x, y}, (Vector2){x + ca * 6 * k, y + sa * 6 * k}, 1.f, CA((Color){255, 226, 226, 255}, k));
        DrawCircleLines((int)x, (int)y, 2.f + (1 - k) * 6.f, CA(c, 0.8f * k));
        R((int)x - 1, (int)y - 1, 2, 2, CA(WHITE, k));
        break;
    }
    case TT_HOWITZER: {
        float k = clampf(t->flashT / 0.14f, 0, 1);
        float x = t->x + ca * 5.5f, y = t->y + sa * 5.5f;
        DrawCircleGradient((int)x, (int)y, 4.f + 5.f * k, (Color){255, 196, 100, (unsigned char)(170 * k)}, (Color){255, 90, 20, 0});
        DrawCircle((int)x, (int)y, 0.8f + 1.6f * k, CA((Color){255, 250, 222, 255}, 0.9f * k));
        for (int j = 0; j < 8; j++) {
            float a = j * PI / 4 + 0.39f, r0 = 4.f + (1 - k) * 4.f, r1 = r0 + 1.5f + 3.f * k;
            DrawLineEx((Vector2){x + cosf(a) * r0, y + sinf(a) * r0}, (Vector2){x + cosf(a) * r1, y + sinf(a) * r1}, 1.f, CA((Color){255, 226, 140, 255}, k));
        }
        DrawCircleLines((int)x, (int)y, 4.f + (1 - k) * 10.f, CA((Color){255, 230, 170, 255}, 0.6f * k));
        break;
    }
    case TT_SEED: {
        float k = clampf(t->flashT / 0.1f, 0, 1), x = t->x + ca * 10.f, y = t->y + sa * 10.f;
        DrawCircleGradient((int)x, (int)y, 2.5f + 3.5f * k, CA((Color){170, 240, 110, 255}, 0.7f * k), CA((Color){90, 200, 70, 255}, 0));
        R((int)x, (int)y, 1, 1, CA((Color){230, 255, 190, 255}, k));
        break;
    }
    case TT_CRYO: {
        float k = clampf(t->flashT / 0.1f, 0, 1), x = t->x + ca * 10.f, y = t->y + sa * 10.f;
        DrawCircleGradient((int)x, (int)y, 3.f + 4.f * k, CA((Color){170, 236, 255, 255}, 0.8f * k), CA((Color){120, 200, 255, 255}, 0));
        R((int)x, (int)y, 1, 1, CA(WHITE, k));
        break;
    }
    case TT_ARC: {
        float k = clampf(t->flashT / 0.08f, 0, 1);
        DrawCircleGradient(ix, iy - 3, 4.f + 3.f * k, CA((Color){140, 214, 255, 255}, 0.45f * k), CA((Color){140, 214, 255, 255}, 0));
        break;
    }
    }
    EndBlendMode();
}

#define GUSH_REF 2000.f
static void draw_geysers(void) {
    LevelRun *L = &G.L;
    for (int k = 0; k < L->nsrc; k++) {
        Source *so = &L->src[k];
        float off = (so->y < 12 || so->y > MH - 12) ? 11.f : 8.f;
        float vx = so->x + so->dx * off, vy = so->y + so->dy * off;
        float gush = 0, warn = 0;
        int lava = S->theme == THEME_LAVA, have = 0;
        for (int i = 0; i < L->nsurges; i++) {
            Surge *s = &L->surges[i];
            int m = s->srcMask ? s->srcMask : 0xFF;
            if (!(m & (1 << k))) continue;
            float lt = L->t - s->t0;
            if (!L->started) lt = -99;
            if (lt >= 0 && lt <= s->dur) { lava = s->type == PT_LAVA; have = 1; }
            else if (lt < 0 && lt > -3.5f) warn = fmaxf(warn, 1.f + lt / 3.5f);
            if (!have && lt < 0) { lava = s->type == PT_LAVA; have = 1; }
        }
        if (L->started) gush = clampf(sqrtf(fmaxf(L->srcFlow[k], 0.f) / GUSH_REF), 0, 1.4f);
        uint32_t gh = hsh(k + 3, L->level + 11, 77);
        float pSize = 0.95f + (gh & 255) / 255.f * 0.1f, pRate = 0.7f + (gh >> 8 & 255) / 255.f * 0.7f, pSpd = 0.75f + (gh >> 16 & 255) / 255.f * 0.6f;
        float tt = (float)T * pSpd + k * 3.7f + (gh >> 24 & 255) * 0.13f;
        if (gush > 0.05f) gush *= 0.9f + 0.1f * sinf(tt * (0.8f + 0.6f * pRate) + k);
        float rate = (!L->started ? 0.f : gush > 0.05f ? 1.1f + 1.2f * gush : warn > 0 ? 2.4f : 0.5f) * pRate;
        float amp = !L->started ? 0.f : gush > 0.05f ? 0.7f + 0.7f * gush : warn > 0 ? 0.6f + 0.5f * warn : 0.6f;
        float since = 9.f, burst = 0;
        int sn = 0;
        if (rate > 0) {
            float ph = tt * rate;
            sn = (int)floorf(ph);
            since = (ph - sn) / rate;
            amp *= 0.55f + 0.45f * ((hsh(sn, k, 5) & 255) / 255.f);
            burst = expf(-since * 7.f) * amp;
        }
        float vib = (L->started ? 0.35f : 0.f) + warn + gush * 0.9f + burst * 1.6f;
        int shake = (int)lroundf(sinf(tt * 57.f) * vib), shy = (int)lroundf(sinf(tt * 43.f + 1.3f) * vib * 0.5f);
        float wn = 0;
        int wc = 0, gx0 = (int)vx >> 1, gy0 = (int)vy >> 1;
        for (int dy = -3; dy <= 3; dy++)
            for (int dx = -3; dx <= 3; dx++) {
                int gx = gx0 + dx, gy = gy0 + dy;
                if (gx < 0 || gy < 0 || gx >= GW || gy >= GH) continue;
                wn += S->g[gy * GW + gx].n; wc++;
            }
        float sub = wc ? clampf((wn / wc - 0.1f) / 0.25f, 0, 1) : 0, ra = 1.f - sub;
        Color dk = lava ? (Color){150, 40, 14, 255} : (Color){30, 84, 160, 255};
        Color md = lava ? (Color){240, 110, 30, 255} : (Color){64, 140, 222, 255};
        Color lt = lava ? (Color){255, 200, 90, 255} : (Color){160, 214, 255, 255};
        Color wt = lava ? (Color){255, 244, 200, 255} : (Color){236, 248, 255, 255};
        if (ra > 0.01f) {
            DrawEllipse((int)vx, (int)vy + 1, 10.f, 6.5f, (Color){8, 16, 28, (unsigned char)(70 * ra)});
            for (int j = 0; j < 11; j++) {
                float a = j * 2 * PI / 11 + (hsh(j, k, 7) & 7) * 0.05f;
                int rx = (int)lroundf(vx + cosf(a) * 6.5f) + shake, ry = (int)lroundf(vy + sinf(a) * 4.2f) + ((j & 1) ? shy : 0);
                int big = (hsh(j, k, 3) & 3) == 0;
                Color rc = lava ? (Color){58, 48, 48, 255} : (Color){104, 98, 90, 255};
                Color rh = lava ? (Color){96, 78, 72, 255} : (Color){156, 148, 136, 255};
                Color rd = lava ? (Color){30, 24, 24, 255} : (Color){60, 56, 52, 255};
                R(rx - 1, ry - 1, big ? 3 : 2, 2, CA(rc, ra));
                R(rx - 1, ry - 1, big ? 2 : 1, 1, CA(rh, ra));
                R(rx - 1, ry + 1, big ? 3 : 2, 1, CA(rd, ra));
            }
        }
        DrawEllipse((int)vx + shake, (int)vy, 4.6f, 3.f, CA(dk, 0.35f + 0.65f * ra));
        DrawEllipse((int)vx + shake, (int)vy - 1, 3.4f, 1.8f, md);
        for (int j = 0; j < 2 + (sub > 0.2f ? 2 : 0); j++) {
            float ph = fmodf(tt * (0.7f + gush + warn * 1.5f + sub * 0.6f) + j * 0.5f, 1.f), rr = sub > 0.2f ? 7.f : 4.f;
            DrawEllipseLines((int)vx + shake, (int)vy, 1.f + ph * rr, 0.6f + ph * rr * 0.65f, CA(sub > 0.2f ? wt : lt, (0.6f + 0.2f * sub) * (1 - ph)));
        }
        if (since < 0.5f && burst > 0.05f) DrawEllipseLines((int)vx, (int)vy + 1, 3.f + since * 26.f, 2.f + since * 16.f, CA(wt, 0.7f * (1.f - since * 2.f) * fminf(1.f, burst * 1.5f)));
        for (int j = 0; j < 4; j++) {
            uint32_t h = hsh((int)floorf(tt * (5.f + 10.f * warn + 8.f * gush) + j * 0.25f), j, k);
            R((int)vx - 3 + (int)(h % 7u) + shake, (int)vy - 2 + (int)((h >> 4) % 4u), 1, 1, CA(wt, 0.8f));
        }
        float H = (1.5f + 15.f * gush + 5.f * warn * (0.6f + 0.4f * sinf(tt * 31.f)) + burst * 11.f + (L->started ? 0.f : 1.5f + sinf(tt * (1.4f + pRate)))) * pSize;
        H = fminf(H, vy - 2.f);
        float W = (1.2f + 1.8f * gush + 0.6f * warn + 0.9f * burst) * (0.85f + 0.3f * (pSize - 0.8f) / 0.45f);
        if (gush > 0.05f || burst > 0.2f) DrawEllipse((int)vx + shake, (int)vy, 2.5f + 2.f * gush + burst, 1.4f + gush + burst * 0.5f, CA(wt, 0.55f));
        for (int yy = 0; yy < (int)H; yy++) {
            float q = (float)yy / fmaxf(H, 1.f), hw = W * (1.f - 0.25f * q) * (0.8f + 0.2f * sinf(yy * 1.3f + tt * 20.f));
            if (H > 5 && yy >= (int)H - 2) hw += 1.2f + gush + burst;
            Color c = q > 0.8f ? wt : q > 0.4f ? lt : md;
            int wob = (int)lroundf(sinf(yy * 0.7f - tt * 14.f) * vib * 0.6f);
            int x0 = (int)lroundf(vx - hw) + shake + wob, w = (int)lroundf(hw * 2) + 1;
            R(x0, (int)vy - 1 - yy, w, 1, c);
            R(x0, (int)vy - 1 - yy, 1, 1, CA(wt, 0.75f));
            if (w > 2) R(x0 + w - 1, (int)vy - 1 - yy, 1, 1, CA(dk, 0.6f));
        }
        if (H > 3) {
            for (int j = 0; j < 8; j++) {
                uint32_t h = hsh((int)floorf(tt * 12.f), j, k + 11);
                int sx = (int)(h % 9u) - 4;
                R((int)vx + sx + shake, (int)(vy - 1 - H) - (int)((h >> 3) % 3u) + abs(sx) / 2, 1, 1, CA(wt, 0.9f));
            }
        }
        int nd = 5 + (int)((18 * gush + 6 * warn) * pSize);
        float v0 = (7.f + 28.f * gush + 8.f * warn) * (0.85f + 0.3f * pSize), top = vy - 1 - H * 0.85f;
        for (int j = 0; j < nd; j++) {
            uint32_t h = hsh(j, k, 99);
            float ph = fmodf(tt * 1.1f + (h & 255) / 255.f, 1.f), age = ph * 1.1f;
            float sx = ((float)((h >> 8) & 255) / 255.f - 0.5f) * (12.f + 26.f * gush);
            float x = vx + sx * age, y = top - (v0 * age - 0.5f * 70.f * age * age);
            if (y > vy + 3) continue;
            R((int)x, (int)y, 1, 1, CA(j & 1 ? lt : wt, 0.9f * (1.f - ph)));
        }
        if (rate > 0 && since < 1.1f && amp > 0.05f) {
            int ns = 8 + (int)(16 * amp);
            float sy0 = vy - 2 - fminf(H, 4.f + 6.f * amp);
            for (int j = 0; j < ns; j++) {
                uint32_t h = hsh(j, sn, k + 31);
                float a = -PI / 2 + (((h & 255) / 255.f) - 0.5f) * 2.6f, v = (16.f + 30.f * ((h >> 8 & 255) / 255.f)) * (0.55f + amp);
                float x = vx + cosf(a) * v * since, y = sy0 + sinf(a) * v * since + 45.f * since * since;
                if (y > vy + 5 || since > 1.f) continue;
                Color c = (h >> 16) & 1 ? wt : lt;
                int big = since < 0.25f && ((h >> 17) & 3) == 0;
                R((int)x, (int)y, big ? 2 : 1, big ? 2 : 1, CA(c, 0.95f * (1.f - since)));
            }
        }
        if (!L->started) {
            for (int j = 0; j < 3; j++) {
                float ph = fmodf(tt * 0.55f + j / 3.f, 1.f), d = 12.f + ph * 26.f;
                float cx = vx + so->dx * d, cy = vy + so->dy * d, al = 0.75f * sinf(PI * ph);
                float px = -so->dy, py = so->dx;
                Color cc = CA(lava ? (Color){255, 180, 90, 255} : (Color){180, 224, 255, 255}, al);
                for (int q = 0; q <= 2; q++) {
                    R((int)lroundf(cx - so->dx * q + px * q), (int)lroundf(cy - so->dy * q + py * q), 1, 1, cc);
                    if (q) R((int)lroundf(cx - so->dx * q - px * q), (int)lroundf(cy - so->dy * q - py * q), 1, 1, cc);
                }
            }
        }
        if (lava && (gush > 0 || warn > 0 || burst > 0.1f)) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleGradient((int)vx, (int)(vy - H * 0.5f), 6.f + H * 0.5f, (Color){255, 120, 30, (unsigned char)(90 * fmaxf(fmaxf(gush, warn), burst))}, (Color){255, 80, 20, 0});
            EndBlendMode();
        }
    }
}

static void draw_tower(int bx, int by, float ang, int L, int twin, int gold, Color flag, float al, float flash, int side) {
    static const char *TOWER[] = {"ccccccccc", "dbbbdbbbd", "dbbbdbbbd", "aaaaaaaaa", ".dc...cd.", ".d.c.c.d.", ".d..c..d.", ".d.c.c.d.", ".dc...cd.", "dd.....dd"};
    Color pal[4] = {{60, 44, 30, 255}, {142, 102, 64, 255}, {176, 136, 88, 255}, {116, 82, 50, 255}};
    for (int k = 0; k < 4; k++) pal[k] = CA(pal[k], al);
    Color sh = {28, 20, 12, (unsigned char)(110 * al)};
    R(bx - 5, by + 1, 3, 1, sh);
    R(bx + 3, by + 1, 3, 1, sh);
    spr(TOWER, 10, bx - 4, by - 9, pal);
    int wv = (frameNo / 8) & 1, fx = side > 0 ? bx + 4 : bx - 4;
    R(fx, by - 14, 1, 5, pal[0]);
    R(fx + 1, by - 14, 3, 2, CA(flag, al));
    R(fx + 3, by - 14 + wv, 1, 1, CA(LIT(flag, -40), al));
    R(bx - 1, by - 11, 3, 2, CA((Color){78, 80, 90, 255}, al));
    float ca = cosf(ang), sa = sinf(ang), px = bx + 0.5f, py = by - 9.5f, len = L - (flash > 0 ? 1.f : 0.f);
    Color ir = CA((Color){44, 46, 54, 255}, al), hi = CA((Color){150, 154, 166, 255}, al), gd = CA((Color){236, 196, 90, 255}, al);
    for (int b = 0; b < (twin ? 2 : 1); b++) {
        float o = twin ? (b ? 0.9f : -0.9f) : 0.f, ox = px - sa * o, oy = py + ca * o;
        for (float q = 0.5f; q <= len; q += 0.5f) R((int)floorf(ox + ca * q), (int)floorf(oy + sa * q) + 1, 1, 1, ir);
        for (float q = 0.5f; q <= len; q += 0.5f) R((int)floorf(ox + ca * q), (int)floorf(oy + sa * q), 1, 1, gold && q > len - 2.1f && q < len - 0.9f ? gd : hi);
    }
    if (flash > 0) {
        float k = clampf(flash / 0.06f, 0, 1), tx = px + ca * (len + 1.5f), ty = py + sa * (len + 1.5f), fl = 2.f + 3.f * k;
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient((int)tx, (int)ty, 2.5f + 2.f * k, (Color){255, 214, 110, (unsigned char)(200 * k * al)}, (Color){255, 120, 30, 0});
        DrawLineEx((Vector2){tx, ty}, (Vector2){tx + ca * fl, ty + sa * fl}, 1.2f, (Color){255, 250, 220, (unsigned char)(255 * k * al)});
        EndBlendMode();
    }
}

static void draw_base_tower(const Turret *t, int i) {
    int bx = (int)floorf(t->x), by = (int)floorf(t->y + 9.5f);
    const int *v = visLv[TT_BASE];
    int side = -1;
    for (int k = 0; k < G.L.ncamps; k++)
        if (sq(t->x - G.L.camps[k].x) + sq(t->y - G.L.camps[k].y) < sq(G.L.camps[k].r + 16) && t->x > G.L.camps[k].x + 4) side = 1;
    draw_tower(bx, by, t->ang, 4 + v[1], v[2] >= 2, v[4], t->flv > 0 ? field_col(t->flv, 0) : (Color){230, 60, 50, 255}, 1.f, t->flashT, side);
    if (t->flv > 0) field_extras(t, i, bx, by - 10);
    if (t->rld > 0) {
        float k = 1 - clampf(t->rld / fmaxf(t->rldMax, 0.01f), 0, 1);
        R(bx - 6, by - 18, 12, 2, (Color){20, 20, 24, 255});
        R(bx - 6, by - 18, (int)(12 * k), 2, UI_GOLD);
    }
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
    draw_geysers();
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive) continue;
        if (t->type == TT_BASE) { draw_base_tower(t, i); continue; }
        float al = 1, dy = 0;
        if (t->fall > 0) { al = 1 - t->fall; dy = t->fall * 3; }
        float af = t->ang / (2 * PI) * SPR_ANG, d = af - angIdx[i];
        d -= SPR_ANG * floorf(d / SPR_ANG + 0.5f);
        if (fabsf(d) > 0.75f) angIdx[i] = ang_index(t->ang);
        int ix = (int)floorf(t->x), iy = (int)floorf(t->y), fr = turret_frame(t->type, t->build, t->type == TT_HOWITZER ? t->elev : t->spin, t->firing);
        if (t->type == TT_HOWITZER && t->elev > 0.05f && t->fall <= 0) {
            float ca = cosf(t->ang), sa = sinf(t->ang), e = t->elev * 1.05f, L = 9.f, h = L * sinf(e);
            float px0 = t->x - ca, py0 = t->y - sa;
            Vector2 a = {px0 + 0.5f, py0 + 0.5f}, b = {px0 + ca * L * cosf(e) + h * 0.55f + 0.5f, py0 + sa * L * cosf(e) + h * 0.75f + 0.5f};
            DrawLineEx(a, b, 3.f, (Color){0, 0, 0, (unsigned char)(105 * fminf(1.f, t->elev * 3))});
        }
        if (t->flv > 0) turret_blit_fv(t->type, t->build, t->flv, fr, angIdx[i], ix, (int)floorf(t->y + dy), al);
        else turret_blit(t->type, t->build, fr, angIdx[i], ix, (int)floorf(t->y + dy), al);
        if (t->fall <= 0) {
            muzzle_flash(t, ix, iy);
            if (t->flv > 0) field_extras(t, i, ix, iy);
        }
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
        if (t->rld > 0 && t->fall <= 0 && t->warm <= 0) {
            float k = 1 - clampf(t->rld / fmaxf(t->rldMax, 0.01f), 0, 1);
            R(ix - 6, iy - 12, 12, 2, (Color){20, 20, 24, 255});
            R(ix - 6, iy - 12, (int)(12 * k), 2, UI_GOLD);
        }
    }
    for (int i = 0; i < G.npel; i++) {
        Pellet *p = &G.pel[i];
        if (p->kind == 1) {
            R((int)(p->x - p->vx * 0.012f), (int)(p->y - p->vy * 0.012f), 1, 1, (Color){120, 196, 84, 150});
            R((int)p->x, (int)p->y, 1, 1, (Color){226, 194, 118, 255});
            continue;
        }
        R((int)p->x, (int)p->y, 1, 1, (Color){255, 248, 190, 255});
        R((int)(p->x - p->vx * 0.008f), (int)(p->y - p->vy * 0.008f), 1, 1, (Color){255, 220, 120, 140});
    }
    for (int i = 0; i < G.nsh; i++) {
        Shell *s = &G.sh[i];
        float k = s->t / s->T, x = lerpf(s->sx, s->tx, k), y = lerpf(s->sy, s->ty, k), hm = 10 + s->T * 14, hgt = sinf(k * PI) * hm;
        int tx = (int)s->tx, ty = (int)s->ty;
        Color mc = {255, 150, 70, (unsigned char)(90 + 140 * k * (0.6f + 0.4f * sinf((float)T * 24.f)))};
        float mr = fmaxf(2.5f, s->rad * 0.55f);
        DrawCircleLines(tx, ty, mr, mc);
        R(tx - (int)mr - 3, ty, 2, 1, mc); R(tx + (int)mr + 2, ty, 2, 1, mc);
        R(tx, ty - (int)mr - 3, 1, 2, mc); R(tx, ty + (int)mr + 2, 1, 2, mc);
        float sh = 1.f + 1.2f * k * k;
        DrawEllipse((int)x, (int)y, 1.2f * sh, 0.7f * sh, (Color){0, 0, 0, (unsigned char)(70 + 60 * k)});
        BeginBlendMode(BLEND_ADDITIVE);
        for (int j = 1; j <= 7; j++) {
            float kk = k - j * 0.025f;
            if (kk < 0) break;
            float px = lerpf(s->sx, s->tx, kk), py = lerpf(s->sy, s->ty, kk) - sinf(kk * PI) * hm;
            R((int)px, (int)py, 1, 1, (Color){255, 150 - j * 12, 50, (unsigned char)(220 - j * 28)});
        }
        int bx = (int)x, by = (int)(y - hgt);
        DrawCircleGradient(bx, by, 4.5f, (Color){255, 170, 70, 120}, (Color){255, 120, 30, 0});
        EndBlendMode();
        R(bx - 1, by - 2, 3, 5, (Color){16, 16, 22, 255});
        R(bx - 2, by - 1, 5, 3, (Color){16, 16, 22, 255});
        R(bx - 1, by - 1, 3, 3, (Color){178, 180, 192, 255});
        R(bx - 1, by - 1, 1, 1, (Color){246, 248, 255, 255});
        R(bx + 1, by + 1, 1, 1, (Color){96, 98, 112, 255});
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
            float rr = g->r * (0.5f + 0.65f * sqrtf(k));
            unsigned char al = (unsigned char)(255 * (1 - k * k * k));
            int R0 = (int)ceilf(rr), gx = (int)g->x, gy = (int)g->y;
            for (int yy = -R0; yy <= R0; yy++)
                for (int xx = -R0; xx <= R0; xx++) {
                    float d2 = (float)(xx * xx + yy * yy);
                    if (d2 > rr * rr) continue;
                    float d = sqrtf(d2) / rr, n = (hsh(xx + gx, yy + gy, i) & 255) / 255.f;
                    if (d < k * 1.15f - 0.3f + n * 0.3f) continue;
                    if (d > 1.f - n * 0.3f * k) continue;
                    float heat = (1 - k) * (1.25f - d * 0.65f) + n * 0.15f;
                    Color c = heat > 0.85f ? (Color){255, 252, 230, al} : heat > 0.66f ? (Color){255, 226, 110, al} : heat > 0.46f ? (Color){252, 158, 50, al} : heat > 0.28f ? (Color){206, 78, 30, al} : (Color){84, 58, 54, al};
                    R(gx + xx, gy + yy, 1, 1, c);
                }
            continue;
        }
        if (g->kind == 6) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleGradient((int)g->x, (int)g->y, g->r, (Color){255, 246, 210, (unsigned char)(190 * (1 - k))}, (Color){255, 170, 60, 0});
            EndBlendMode();
            continue;
        }
        if (g->kind == 7) {
            float rr = g->r * (0.5f + 1.2f * k);
            DrawCircleLines((int)g->x, (int)g->y, rr, (Color){255, 240, 214, (unsigned char)(120 * (1 - k))});
            continue;
        }
        Color c = g->kind == 0 ? (Color){255, 170, 70, 255} : g->kind == 1 ? (Color){200, 236, 255, 255} : g->kind == 2 ? (Color){255, 255, 200, 255} : g->kind == 5 ? (Color){150, 228, 255, 255} : g->kind == 8 ? (Color){160, 240, 110, 255} : (Color){190, 130, 255, 255};
        DrawCircleLines((int)g->x, (int)g->y, g->r * (0.3f + 0.7f * k), CA(c, 1 - k));
    }
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        if (f->kind != 9) continue;
        float k = f->life / f->lifeMax;
        DrawCircle((int)f->x, (int)f->y, 1.5f + (1 - k) * 2.5f, (Color){62, 56, 58, (unsigned char)(110 * fminf(1, k * 1.5f) * fminf(1, (1 - k) * 6))});
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (int z = 0; z < G.nfz; z++) {
        FireZone *f = &G.fz[z];
        float k = f->life / f->lifeMax, fl = 0.75f + 0.25f * sinf((float)T * 23.f + z * 1.9f);
        DrawCircleGradient((int)f->x, (int)f->y, f->r * 1.2f, (Color){255, 130, 40, (unsigned char)(80 * fminf(1.f, k * 3.f) * fl)}, (Color){255, 80, 20, 0});
    }
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive || (t->type != TT_SCORCHER && t->type != TT_CRYO) || !t->firing || t->fall > 0) continue;
        float ca = cosf(t->ang), sa = sinf(t->ang), ox = t->x + ca * 8, oy = t->y + sa * 8;
        float Lmax = t->range;
        for (int k = 0; k < S->ncamp; k++) {
            float dx = S->cx[k] - ox, dy = S->cy[k] - oy, along = dx * ca + dy * sa, perp2 = dx * dx + dy * dy - along * along, rr = S->cr[k] + 4;
            if (along > 0 && perp2 < rr * rr) Lmax = fminf(Lmax, along - sqrtf(rr * rr - perp2));
        }
        if (Lmax < 3) continue;
        int cryo = t->type == TT_CRYO;
        float L = fminf(Lmax, t->range * 0.97f), h = t->s1 * PI / 180 * 0.6f;
        Color hot = cryo ? (Color){214, 246, 255, 255} : (Color){255, 236, 160, 255};
        Color mid = cryo ? (Color){150, 214, 255, 255} : (Color){255, 140, 40, 255};
        Color edge = cryo ? (Color){60, 120, 230, 255} : (Color){230, 70, 20, 255};
        for (int b = 0; b < (cryo ? 28 : 24); b++) {
            float sp = 2.2f + (hsh(i, b, 3) & 255) / 255.f * 1.4f, ph0 = (hsh(i, b, 5) & 1023) / 1023.f;
            float cyc = T * sp + ph0, u = cyc - floorf(cyc);
            uint32_t hb = hsh(i * 37 + b, (int)floorf(cyc), 11);
            float d = 2.f + u * L, lat = ((hb & 1023) / 1023.f - 0.5f) * 2.f * h * d * (0.35f + 0.65f * u);
            float x = ox + ca * d - sa * lat, y = oy + sa * d + ca * lat;
            float r = 1.8f + u * (cryo ? 5.2f : 5.f), a = (1.f - u * u * u) * (0.55f + 0.45f * ((hb >> 10 & 255) / 255.f));
            Color in = u < 0.35f ? hot : mid;
            DrawCircleGradient((int)x, (int)y, r, CA(in, a * (cryo ? 0.9f : 0.6f)), CA(edge, 0));
            if (cryo && u < 0.7f) DrawCircleGradient((int)x, (int)y, r * 0.45f, CA(hot, a * 0.7f), CA(mid, 0));
        }
        DrawCircleGradient((int)(ox + ca * 2), (int)(oy + sa * 2), 3.5f + 0.8f * sinf(T * 37.f + i), CA(hot, cryo ? 0.55f : 0.7f), CA(mid, 0));
    }
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        if (f->kind != 3 && f->kind != 8 && f->kind != 18) continue;
        float k = f->life / f->lifeMax;
        if (f->kind == 18) DrawCircle((int)f->x, (int)f->y, 1.2f + (1 - k) * 2.f, (Color){60, 130, 230, (unsigned char)(8 + 26 * k)});
        else if (f->kind == 3) DrawCircle((int)f->x, (int)f->y, 1.5f + (1 - k) * 2.5f, (Color){255, 100, 24, (unsigned char)(10 + 34 * k)});
        else DrawCircle((int)f->x, (int)f->y, 1.5f, (Color){255, 160, 50, (unsigned char)(70 * k)});
    }
    EndBlendMode();
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        if (f->kind == 9) continue;
        float k = f->life / f->lifeMax;
        Color c = C(f->col);
        int sz = 1;
        if (f->kind == 10) {
            float age = f->lifeMax - f->life, sp = sqrtf(f->vx * f->vx + f->vy * f->vy) + 0.01f, ux = f->vx / sp, uy = f->vy / sp;
            float Ls = fminf(8.f, sp * 0.13f), bend = sinf(f->ph + age * 6.5f) * 1.3f;
            c.a = (unsigned char)(c.a * sinf(PI * k));
            Vector2 p0 = {f->x - ux * Ls, f->y - uy * Ls}, p1 = {f->x - ux * Ls * 0.5f - uy * bend, f->y - uy * Ls * 0.5f + ux * bend}, p2 = {f->x, f->y};
            DrawLineEx(p0, p1, 1, CA(c, 0.6f));
            DrawLineEx(p1, p2, 1, c);
            continue;
        }
        if (f->kind == 11) {
            float age = f->lifeMax - f->life;
            c.a = (unsigned char)(c.a * sinf(PI * k));
            for (int j = 0; j < 7; j++) {
                float a = f->ph + age * 9.f + j * 0.9f, r = 1.f + j * 0.45f;
                R((int)(f->x + cosf(a) * r), (int)(f->y + sinf(a) * r), 1, 1, CA(c, 0.4f + j * 0.09f));
            }
            continue;
        }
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
        if (f->kind == 13 && k > 0.45f) sz = 2;
        if (f->kind == 14 && k > 0.3f) sz = 2;
        if (f->kind == 15) { sz = 2; c.a = (unsigned char)(110 * fminf(1.f, k * 2.f)); R((int)f->x - 1, (int)f->y - 1, 2, 2, c); continue; }
        if (f->kind == 16) { DrawCircle((int)f->x, (int)f->y, 1.2f + (1 - k) * 3.f, (Color){230, 236, 242, (unsigned char)(120 * fminf(1, k * 1.5f) * fminf(1, (1 - k) * 5))}); continue; }
        if (f->kind == 17) { DrawCircle((int)f->x, (int)f->y, 1.f + (1 - k) * 3.f, (Color){196, 230, 255, (unsigned char)(60 * fminf(1, k * 1.5f) * fminf(1, (1 - k) * 5))}); continue; }
        R((int)f->x - sz / 2, (int)f->y - sz / 2, sz, sz, c);
    }
    if (G.flash > 0) R(0, 0, MW, MH, (Color){255, 255, 240, (unsigned char)(clampf(G.flash, 0, 0.4f) * 300)});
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
                float j = (q == segs) ? 0 : ((s & 255) / 255.f - 0.5f) * (l->kind == 4 ? 12.f : l->kind == 2 ? 8.f : 4.f);
                Vector2 cur = {a.x + dx * t - dy / L * j, a.y + dy * t + dx / L * j};
                if (l->kind == 4) {
                    BeginBlendMode(BLEND_ADDITIVE);
                    DrawLineEx(prev, cur, 7, CA((Color){120, 150, 255, 255}, 0.35f * k));
                    DrawLineEx(prev, cur, 4, CA((Color){190, 210, 255, 255}, 0.5f * k));
                    EndBlendMode();
                    DrawLineEx(prev, cur, 2, CA((Color){255, 255, 255, 255}, k));
                    if (q < segs && ((s >> 9) & 3) == 0) {
                        float fa = ((s >> 12) & 255) / 255.f * 2 * PI;
                        DrawLineEx(cur, (Vector2){cur.x + cosf(fa) * 7.f, cur.y + sinf(fa) * 7.f}, 1, CA((Color){220, 230, 255, 255}, k));
                    }
                    prev = cur;
                    continue;
                }
                if (l->kind == 2) DrawLineEx(prev, cur, 3, CA(c, 0.3f * k));
                if (l->kind == 3) {
                    BeginBlendMode(BLEND_ADDITIVE);
                    DrawLineEx(prev, cur, 3, CA(c, 0.32f * k));
                    EndBlendMode();
                    DrawLineEx(prev, cur, 1, CA((Color){226, 248, 255, 255}, k));
                    if (q < segs && ((s >> 9) & 3) == 0) {
                        float fa = ((s >> 12) & 255) / 255.f * 2 * PI;
                        DrawLineEx(cur, (Vector2){cur.x + cosf(fa) * 3.f, cur.y + sinf(fa) * 3.f}, 1, CA(c, 0.8f * k));
                    }
                } else DrawLineEx(prev, cur, 1, CA(c, k));
                prev = cur;
            }
        }
    }
    if (G.backwashT > 0) R(0, 0, MW, MH, (Color){120, 200, 255, (unsigned char)(26 + 18 * sinf(T * 10))});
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
static int level_unlocked(int l) { return l == 0 || SV.clr[l - 1][0] || SV.clr[l][0] || SV.dev; }

static void build_thumbs(void) {
    LevelRun tmp;
    for (int l = 0; l < NMAPS; l++) {
        level_generate(l, 0, &tmp);
        terrain_all();
        Image im = GenImageColor(128, 62, BLACK);
        Color *px = (Color *)im.data;
        for (int y = 0; y < 62; y++)
            for (int x = 0; x < 128; x++) {
                int p = (y * 5 + 2) * MW + x * 5 + 2;
                uint32_t c = tcol[p];
                Color cc = {(unsigned char)(c & 255), (unsigned char)(c >> 8 & 255), (unsigned char)(c >> 16 & 255), 255};
                if (!S->land[p] && !S->solid[p]) cc = LEVELS[l].theme == THEME_LAVA ? (Color){220, 100, 34, 255} : (Color){52, 100, 172, 255};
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

static int auto_place_one(int type, float target) {
    float x = 0, y = 0, aim = 0;
    autoTarget = target;
    if (!auto_spot(type, &x, &y, &aim)) return -1;
    int id = turret_place(type, 0, (int)x, (int)y, aim);
    if (id >= 0 && type == TT_SINGULARITY) {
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
    return id;
}

static void auto_place(const int *types, int n) {
    for (int i = 0; i < n; i++) auto_place_one(types[i], 50.f + (float)(i % 6) * 45.f);
}

static void profile(int p);
enum { DS_RUN, DS_OUT, DS_LOAD, DS_IN };
static Stats demoST;
static int demoInit, demoState = DS_LOAD, demoLoad, demoRot = -1, demoPlaced, demoNext, demoBuys, demoCasts;
static float demoFade = 1, demoThink;
static const int DEMO_MAPS[] = {11, 24, 18, 10, 7, 13, 25, 1, 26, 0};
#define NDEMO ((int)(sizeof DEMO_MAPS / sizeof DEMO_MAPS[0]))
static const int DEMO_Q[] = {TT_REPEATER, TT_REPEATER, TT_SCORCHER, TT_ARC, TT_REPEATER, TT_HOWITZER, TT_SCORCHER, TT_LANCE,
                             TT_CRYO, TT_ARC, TT_GUST, TT_REPEATER, TT_HOWITZER, TT_SINGULARITY, TT_SEED, TT_SCORCHER,
                             TT_ARC, TT_LANCE, TT_REPEATER, TT_CRYO, TT_HOWITZER, TT_ARC, TT_SCORCHER, TT_REPEATER,
                             TT_SINGULARITY, TT_HOWITZER, TT_ARC, TT_REPEATER};
#define NDEMOQ ((int)(sizeof DEMO_Q / sizeof DEMO_Q[0]))
#define DEMO_START 3
#define DEMO_SURGES 40

static void demo_stats(void) {
    static int keep[MAXNODES];
    Stats was = ST;
    for (int i = 0; i < NNODES; i++) keep[i] = NODES[i].rank;
    profile(5);
    demoST = ST;
    for (int i = 0; i < NNODES; i++) NODES[i].rank = keep[i];
    ST = was;
    demoInit = 1;
}

static int demo_type_ok(int t) {
    if (!ST.t[t].unlocked) return 0;
    if (S->theme == THEME_LAVA && (t == TT_SCORCHER || t == TT_CRYO || t == TT_SEED)) return 0;
    int n = 0;
    for (int i = 0; i < G.ntur; i++) n += G.tur[i].alive && G.tur[i].type == t;
    return n < ST.t[t].count;
}

static int demo_place(void) {
    while (demoNext < NDEMOQ) {
        int t = DEMO_Q[demoNext++];
        if (!demo_type_ok(t)) continue;
        if (auto_place_one(t, 40.f + (float)(demoPlaced % 7) * 38.f) < 0) continue;
        demoPlaced++;
        return 1;
    }
    return 0;
}

static int demo_hot(int ab, float rmin, float rmax, float need, float *x, float *y) {
    float best = 0;
    for (int k = 0; k < G.L.ncamps; k++) {
        float tx, ty, rr = rmax < 0 ? G.L.camps[k].r - rmax : rmax;
        float sc = find_dense_score(G.L.camps[k].x, G.L.camps[k].y, rmin, rr, &tx, &ty);
        if (sc > best) { best = sc; *x = tx; *y = ty; }
    }
    return ability_ready(ab) && best >= need;
}

static void demo_bot(float dt) {
    demoThink -= dt;
    if (demoThink > 0) return;
    demoThink = 0.6f;
    int allow = DEMO_START + 2 * G.L.eDone;
    if (demoPlaced < allow) demo_place();
    if (ST.field) {
        int best = -1;
        double bk = -1, av = field_avail();
        for (int i = 0; i < G.ntur; i++) {
            Turret *t = &G.tur[i];
            if (!t->alive || t->fall > 0 || t->flv >= 5 || t->type == TT_BASE || field_cost(t) > av) continue;
            if (S->kills[i] > bk) { bk = S->kills[i]; best = i; }
        }
        if (best >= 0 && turret_field_up(best)) demoBuys++;
    }
    float x = 0, y = 0;
    if (demo_hot(AB_METEOR, 20, 110, 7, &x, &y)) { ability_cast(AB_METEOR, x, y, 0, 0); demoCasts++; }
    if (demo_hot(AB_SKYBOLT, 20, 130, 6, &x, &y)) { ability_cast(AB_SKYBOLT, x, y, x, y); demoCasts++; }
    if (demo_hot(AB_BACKWASH, 0, -24, 4, &x, &y)) { ability_cast(AB_BACKWASH, 0, 0, 0, 0); demoCasts++; }
    if (demo_hot(AB_ICEDAM, 50, 110, 5, &x, &y)) {
        int p = clampi((int)y, 0, MH - 1) * MW + clampi((int)x, 0, MW - 1);
        float fx = S->fdx[p], fy = S->fdy[p], l = sqrtf(fx * fx + fy * fy);
        if (l > 0.01f) {
            fx /= l; fy /= l;
            int was = G.abCharges[AB_ICEDAM];
            ability_cast(AB_ICEDAM, x - fy * 22, y + fx * 22, x + fy * 22, y - fx * 22);
            demoCasts += G.abCharges[AB_ICEDAM] < was;
        }
    }
}

static void demo_begin(int map) {
    g_keepStats = 1;
    game_start_level(map, MODE_ENDLESS);
    g_keepStats = 0;
    demoPlaced = demoNext = demoBuys = demoCasts = 0;
    demoThink = 0;
}

static void demo_kickoff(void) {
    for (int i = 0; i < DEMO_START; i++) demo_place();
    G.L.started = 1;
    G.L.t = fmaxf(0.f, G.L.surges[0].t0 - 1.5f);
    sim_build_lists();
}

static void demo_start(void) {
    demoState = DS_LOAD;
    demoLoad = 0;
    demoFade = 1;
}

static void demo_load_step(void) {
    Stats keep = ST;
    if (!demoInit) demo_stats();
    ST = demoST;
    if (demoLoad == 0) {
        if (demoRot < 0) demoRot = (int)((unsigned)time(NULL) % NDEMO);
        else demoRot = (demoRot + 1) % NDEMO;
        rng_seed(1234u + (unsigned)time(NULL));
        demo_begin(DEMO_MAPS[demoRot]);
        demoLoad = 1;
    } else if (demoLoad == 1) {
        terrain_all();
        demoLoad = 2;
    } else {
        demo_kickoff();
        camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
        demoState = DS_IN;
    }
    ST = keep;
}

static void enter_level(int l, int mode) {
    warned = 0; warnT = 0; warnBase = 0; seenDone = 0; seenPay = 0; heldT = 0;
    music_level(l);
    spr_refresh();
    curLevel = l; curMode = mode;
    game_start_level(l, mode);
    terrain_all();
    scene = SC_PLAY;
    tool = TOOL_NONE; selTurret = -1; aimTurret = -1; wallStage = 0; freeWall = 0; carryHP = -1; carryFlv = 0;
    fv_reset();
    paused = 0; pauseMenu = 0; resultsDone = 0; speedIdx = 0; simAcc = 0; prevSurge = -1;
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    if (!SV.seenTips) helpOpen = 1;
}

static void enter_endless(int e) {
    curEnd = e;
    enter_level(END_LV[e], MODE_ENDLESS);
}

static void grant_rewards(void) {
    LevelRun *L = &G.L;
    int lv = L->level, md = L->mode;
    double kills = S->killed;
    static const double MS[6] = {2e5, 1e6, 3e6, 6e6, 1e7, 2e7};
    if (L->endless) {
        int e = curEnd, n = L->eDone;
        rwScrap = (float)(kills * L->scrapPerDrop * ST.scrap) + L->ePay;
        rwSeal = rwStar = rwMile = 0;
        if (n >= 10 && !(SV.endMs[e] & 1)) { SV.endMs[e] |= 1; rwSeal++; }
        if (n >= 20 && !(SV.endMs[e] & 2)) { SV.endMs[e] |= 2; rwSeal++; }
        if (n >= 30 && !(SV.endMs[e] & 4)) { SV.endMs[e] |= 4; rwStar++; }
        rwBest = n > SV.endBest[e];
        if (rwBest) SV.endBest[e] = n;
        SV.totalKilled += kills;
        while (SV.milestones < 6 && SV.totalKilled >= MS[SV.milestones]) { SV.milestones++; rwMile++; }
        SV.cur[CUR_SCRAP] += rwScrap;
        SV.cur[CUR_SEAL] += rwSeal;
        SV.cur[CUR_STAR] += rwStar + rwMile;
        save_write();
        return;
    }
    rwScrap = (float)(kills * L->scrapPerDrop * ST.scrap * (md == MODE_HORDE ? 1.4 : 1.0));
    if (L->won) rwScrap += L->clearBonus * (1 + ST.bounty) * (md == MODE_CHALLENGE ? 1.5f : md == MODE_HORDE ? 1.3f : 1.f);
    rwSeal = rwStar = rwMile = 0;
    if (L->won && !SV.clr[lv][md]) { SV.clr[lv][md] = 1; rwSeal = 1; }
    if (L->perfect && !SV.perf[lv][md]) { SV.perf[lv][md] = 1; rwStar = 1; }
    float pct = L->campHPMax > 0 ? L->campHP / L->campHPMax : 0;
    if (L->won && pct > SV.best[lv][md]) SV.best[lv][md] = pct;
    SV.totalKilled += kills;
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
    {
        char pt[48];
        int mins = (int)(g_playSecs / 60.0);
        if (mins < 60) snprintf(pt, sizeof pt, "%dm", mins);
        else snprintf(pt, sizeof pt, "%dh %02dm", mins / 60, mins % 60);
        TS("TIME PLAYED", x + 14, y + 151, UI_DIM);
        TS(pt, x + 14 + TW("TIME PLAYED") + 8, y + 151, UI_GOLD);
    }
    char sv[40];
    snprintf(sv, sizeof sv, "Playing on SAVE %d", g_slot);
    TS(sv, x + 14, y + h - 20, UI_DIM);
    if (button(x + w - 94, y + h - 24, 80, 16, "BACK", 1, UI_PANEL2) || esc_pressed()) { settingsOpen = 0; save_write(); }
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
    case U_MANUAL: snprintf(b, sizeof b, "v%s is out - download it from GitHub", upd_remote()); *c = UI_GOLD; return b;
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
    if (demoState == DS_LOAD) { demo_load_step(); simAcc = 0; return; }
    Stats keep = ST;
    ST = demoST;
    if (demoState == DS_RUN && (G.L.finished || G.L.eDone >= DEMO_SURGES)) demoState = DS_OUT;
    if (demoState == DS_IN && (demoFade -= dt / 1.2f) <= 0) { demoFade = 0; demoState = DS_RUN; }
    if (demoState == DS_OUT && (demoFade += dt / 1.4f) >= 1) { demoFade = 1; demoState = DS_LOAD; demoLoad = 0; }
    simAcc += dt;
    int steps = 0;
    double t0 = GetTime();
    while (simAcc >= 1 / 60.f && steps < 2) {
        if (demoState == DS_OUT) G.L.finished = 0;
        game_update(1 / 60.f);
        if (demoState == DS_OUT) G.L.finished = 1;
        else if (!G.L.finished) demo_bot(1 / 60.f);
        simAcc -= 1 / 60.f;
        steps++;
        if (GetTime() - t0 > 0.010) break;
    }
    if (simAcc > 0.1f) simAcc = 0;
    G.flash = 0;
    terrain_update();
    compose();
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    shakeX = shakeY = 0;
    world_pass_begin();
    EndTextureMode();
    ST = keep;
}

static void scene_title(float dt) {
    uiBlock = settingsOpen;
    present_world();
    if (demoFade > 0) R(0, MAPY, SW, MH, CA(UI_BG, demoFade * demoFade * (3 - 2 * demoFade)));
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
    TC("TOWER DEFENSE AGAINST A FLOOD", SW / 2, ty + 56, UI_TEXT);
    int bx = SW / 2 - 70, by = 156;
    if (button(bx, by, 140, 20, "PLAY", 1, (Color){40, 110, 70, 255})) { g_sfxMute = 0; scene = SC_LEVELS; }
    if (button(bx, by + 26, 140, 18, "SKILL TREE", 1, UI_PANEL2)) { g_sfxMute = 0; scene = SC_TREE; }
    char sb[24];
    snprintf(sb, sizeof sb, "SAVES  (SAVE %d)", g_slot);
    if (button(bx, by + 50, 140, 18, sb, 1, (Color){44, 80, 130, 255})) { g_sfxMute = 0; save_write(); scene = SC_SAVES; }
    if (button(bx, by + 74, 140, 18, "SETTINGS", 1, UI_PANEL2)) settingsOpen = 1;
    if (button(bx, by + 98, 140, 18, "QUIT", 1, (Color){90, 40, 44, 255})) quitReq = 1;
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
    if (hov) { uiUsed = 1; curHov = 1; }
    Color f = active ? (Color){60, 96, 150, 255} : hov ? (Color){44, 62, 96, 255} : (Color){30, 42, 66, 255};
    panel(x, y, w, 13, f);
    TC(label, x + w / 2, y + 2, active ? UI_TEXT : UI_DIM);
    if (hov && mpress) { mpress = 0; sfx_play(SFX_CLICK); return 1; }
    return 0;
}

static void topbar_menu(void) {
    R(0, 0, SW, 16, UI_EDGE);
    R(0, 0, SW, 15, UI_PANEL);
    if (tab(2, 1, 92, "< LEVEL SELECT", scene == SC_LEVELS)) { scene = SC_LEVELS; selLevel = -1; selEnd = -1; }
    if (tab(96, 1, 74, "SKILL TREE", scene == SC_TREE)) scene = SC_TREE;
    if (tab(172, 1, 40, "MENU", 0)) { scene = SC_TITLE; demo_start(); }
    char sl[16];
    snprintf(sl, sizeof sl, "SAVE %d", g_slot);
    TS(sl, 218, 3, UI_DIM);
    ui_currency_bar(SW - 4, 3);
    if (SV.dev) TS("DEV", 262, 3, UI_GOLD);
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

static void endless_page(void);
static void level_pages_nav(int pages, int modal) {
    static const char *PN[3] = {"LEVELS 1-12", "LEVELS 13-24", "ENDLESS"};
    int x = SW - 4;
    for (int k = pages - 1; k >= 0; k--) {
        int w = TW(PN[k]) + 14;
        x -= w + 2;
        if (!modal && tab(x, SH - 15, w, PN[k], levPage == k)) { levPage = k; selLevel = -1; selEnd = -1; }
        else if (modal) { panel(x, SH - 15, w, 13, levPage == k ? (Color){60, 96, 150, 255} : (Color){30, 42, 66, 255}); TC(PN[k], x + w / 2, SH - 13, levPage == k ? UI_TEXT : UI_DIM); }
    }
    if (!modal) {
        if (IsKeyPressed(KEY_LEFT) && levPage > 0) levPage--;
        if (IsKeyPressed(KEY_RIGHT) && levPage < pages - 1) levPage++;
    }
}

static void scene_levels(void) {
    int lp = (NLEVELS + 11) / 12, pages = lp + 1;
    if (levPage >= pages) levPage = pages - 1;
    menu_bg();
    if (levPage == lp) {
        endless_page();
        if (selEnd < 0) {
            TS("Clear a level on Normal to unlock its endless map.", 10, SH - 12, UI_DIM);
            level_pages_nav(pages, 0);
            if (esc_pressed()) { scene = SC_TITLE; demo_start(); }
        }
        topbar_menu();
        return;
    }
    uiBlock = selLevel >= 0;
    int cw = 150, ch = 98, gx = 8, gy = 22, sp = 8;
    for (int i = 0; i < 12; i++) {
        int l = levPage * 12 + i;
        if (l >= NLEVELS) break;
        int c = i % 4, r = i / 4, x = gx + c * (cw + sp), y = gy + r * (ch + 6);
        int un = level_unlocked(l), hov = in(x, y, cw, ch) && selLevel < 0;
        if (hov) { uiUsed = 1; if (un) curHov = 1; }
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
        int l = selLevel, w = 400, h = 240, x = (SW - w) / 2, y = 22 + (SH - 22 - h) / 2;
        R(0, 16, SW, SH - 16, (Color){0, 0, 0, 150});
        panel(x, y, w, h, UI_PANEL);
        char nm[64];
        snprintf(nm, sizeof nm, "LEVEL %d", l + 1);
        TS(nm, x + 10, y + 8, UI_DIM);
        TBIG(LEVELS[l].name, x + 10, y + 19, 20, UI_TEXT);
        TS(LEVELS[l].blurb, x + 10, y + 42, UI_DIM);
        R(x + 9, y + 56, 258, 126, UI_EDGE);
        DrawTextureEx(thumbs[l], (Vector2){(float)x + 10, (float)y + 57}, 0, 2, WHITE);
        int mx0 = x + w - 106;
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
        else snprintf(mt, sizeof mt, "%s", selMode == 0 ? "The standard flood." : "2.5x the drops at full strength. Relentless.");
        TS(mt, x + 10, y + 188, UI_TEXT);
        TS("First clear: +1", x + 10, y + 202, UI_DIM);
        ico_cur(CUR_SEAL, x + 10 + TW("First clear: +1") + 3, y + 203);
        TS("Perfect (camp 99%+): +1", x + 10, y + 214, UI_DIM);
        ico_cur(CUR_STAR, x + 10 + TW("Perfect (camp 99%+): +1") + 3, y + 215);
        if (button(x + w - 92, y + h - 24, 82, 18, "PLAY", 1, (Color){40, 110, 70, 255}) || IsKeyPressed(KEY_ENTER)) enter_level(l, selMode);
        else if (button(x + w - 176, y + h - 24, 78, 18, "BACK", 1, UI_PANEL2) || esc_pressed()) selLevel = -1;
        uiUsed = 1;
    } else {
        TS("Pick a level. Each clear unlocks the next one.", 10, SH - 12, UI_DIM);
        level_pages_nav(pages, 0);
        if (esc_pressed()) { scene = SC_TITLE; demo_start(); }
    }
    topbar_menu();
}


static void end_marks(int e, int x, int y) {
    static const char *MK[3] = {"10", "20", "30"};
    for (int m = 0; m < 3; m++) {
        int got = SV.endMs[e] >> m & 1, bx = x + m * 24;
        TS(MK[m], bx, y, got ? UI_TEXT : (Color){70, 80, 96, 255});
        if (got) ico_cur(m < 2 ? CUR_SEAL : CUR_STAR, bx + 12, y + 1);
        else R(bx + 14, y + 4, 3, 1, (Color){60, 70, 90, 255});
    }
}

static void endless_page(void) {
    uiBlock = selEnd >= 0;
    TS("ENDLESS", 10, 22, UI_GOLD);
    TS("The flood never stops. Every surge is bigger, and pays more.", 62, 22, UI_DIM);
    int cw = 150, ch = 98, gx = 8, gy = 36, sp = 8;
    for (int e = 0; e < NEND; e++) {
        int l = END_LV[e], c = e % 4, r = e / 4, x = gx + c * (cw + sp), y = gy + r * (ch + 8);
        int un = SV.clr[END_UNL[e]][0] || SV.dev, hov = in(x, y, cw, ch) && selEnd < 0;
        if (hov) { uiUsed = 1; if (un) curHov = 1; }
        panel(x, y, cw, ch, hov && un ? (Color){44, 62, 96, 255} : UI_PANEL);
        TS(LEVELS[l].name, x + 6, y + 4, un ? UI_TEXT : UI_DIM);
        R(x + 10, y + 16, 130, 64, UI_EDGE);
        DrawTexture(thumbs[l], x + 11, y + 17, un ? WHITE : (Color){90, 90, 100, 255});
        char b[48];
        if (!un) {
            R(x + 11, y + 17, 128, 62, (Color){0, 0, 0, 120});
            ico_lock(x + cw / 2 - 3, y + 40);
            snprintf(b, sizeof b, "Clear level %d", END_UNL[e] + 1);
            TS(b, x + 8, y + 84, UI_DIM);
        } else {
            if (SV.endBest[e] > 0) snprintf(b, sizeof b, "BEST %d", SV.endBest[e]);
            else snprintf(b, sizeof b, "NEW");
            TS(b, x + 8, y + 84, SV.endBest[e] > 0 ? UI_GOLD : UI_DIM);
            end_marks(e, x + 76, y + 84);
        }
        if (hov && mpress) {
            mpress = 0;
            if (un) { selEnd = e; sfx_play(SFX_CLICK); }
            else sfx_play(SFX_DENY);
        }
    }
    if (selEnd >= 0) {
        uiBlock = 0;
        int e = selEnd, l = END_LV[e], w = 400, h = 240, x = (SW - w) / 2, y = 22 + (SH - 22 - h) / 2;
        R(0, 16, SW, SH - 16, (Color){0, 0, 0, 150});
        panel(x, y, w, h, UI_PANEL);
        TS("ENDLESS", x + 10, y + 8, UI_GOLD);
        TBIG(LEVELS[l].name, x + 10, y + 19, 20, UI_TEXT);
        TS("Surges keep coming, each one bigger and tougher.", x + 10, y + 42, UI_DIM);
        R(x + 9, y + 56, 258, 126, UI_EDGE);
        DrawTextureEx(thumbs[l], (Vector2){(float)x + 10, (float)y + 57}, 0, 2, WHITE);
        int cx = x + w - 120;
        TS("BEST", cx, y + 58, UI_DIM);
        char b[64];
        snprintf(b, sizeof b, "%d", SV.endBest[e]);
        TBIG(b, cx, y + 70, 20, SV.endBest[e] > 0 ? UI_GOLD : UI_DIM);
        TS("surges", cx + TWB(b, 20) + 4, y + 78, UI_DIM);
        static const char *ML[3] = {"Survive 10: +1", "Survive 20: +1", "Survive 30: +1"};
        for (int m = 0; m < 3; m++) {
            int got = SV.endMs[e] >> m & 1, my0 = y + 100 + m * 14;
            TS(ML[m], cx, my0, got ? UI_GOOD : UI_TEXT);
            ico_cur(m < 2 ? CUR_SEAL : CUR_STAR, cx + TW(ML[m]) + 3, my0 + 1);
        }
        TS("Each surge you survive pays scrap, more every time.", x + 10, y + 188, UI_TEXT);
        TS("The camp patches up between surges. Cash out from the menu.", x + 10, y + 200, UI_DIM);
        if (button(x + w - 92, y + h - 24, 82, 18, "PLAY", 1, (Color){40, 110, 70, 255}) || IsKeyPressed(KEY_ENTER)) enter_endless(e);
        else if (button(x + w - 176, y + h - 24, 78, 18, "BACK", 1, UI_PANEL2) || esc_pressed()) selEnd = -1;
        uiUsed = 1;
    } else {
        int bx = 8, by = gy + 2 * (ch + 8) + 2, bw = SW - 16, bh = 86;
        panel(bx, by, bw, bh, UI_PANEL);
        TS("HOW IT WORKS", bx + 8, by + 6, UI_GOLD);
        TS("Surges never stop. Each one brings more water, and tougher water.", bx + 8, by + 20, UI_TEXT);
        TS("Every surge you survive banks scrap, and the pay grows each surge.", bx + 8, by + 32, UI_TEXT);
        TS("The camp patches up 10% between surges. Your run ends when it floods,", bx + 8, by + 44, UI_DIM);
        TS("or cash out any time with END RUN in the menu.", bx + 8, by + 56, UI_DIM);
        TS("First time on each map: 10 surges +1", bx + 8, by + 70, UI_TEXT);
        int ix = bx + 8 + TW("First time on each map: 10 surges +1") + 3;
        ico_cur(CUR_SEAL, ix, by + 71);
        TS("20 surges +1", ix + 12, by + 70, UI_TEXT);
        ix += 12 + TW("20 surges +1") + 3;
        ico_cur(CUR_SEAL, ix, by + 71);
        TS("30 surges +1", ix + 12, by + 70, UI_TEXT);
        ico_cur(CUR_STAR, ix + 12 + TW("30 surges +1") + 3, by + 71);
    }
}

static void scene_saves(void) {
    menu_bg();
    TS("SAVES", 10, 22, UI_GOLD);
    TS("Each save has its own levels, upgrades, currencies and records.", 50, 22, UI_DIM);
    static double armT[4] = {-10, -10, -10, -10};
    int cw = 198, ch = 262, gy = 38;
    for (int k = 1; k <= 3; k++) {
        SlotInfo o;
        save_peek(k, &o);
        int x = 13 + (k - 1) * (cw + 12), y = gy, cur = k == g_slot;
        panel(x, y, cw, ch, cur ? (Color){34, 52, 84, 255} : UI_PANEL);
        char b[64];
        snprintf(b, sizeof b, "SAVE %d", k);
        TBIG(b, x + 10, y + 8, 20, UI_TEXT);
        if (cur) { int bw = TW("PLAYING") + 10; panel(x + cw - bw - 8, y + 12, bw, 13, (Color){120, 90, 30, 255}); TC("PLAYING", x + cw - bw / 2 - 8, y + 14, UI_GOLD); }
        int ly = y + 40;
        if (o.used) {
            snprintf(b, sizeof b, "Furthest level    %d / %d", o.furthest, NLEVELS);
            TS(b, x + 10, ly, UI_TEXT); ly += 14;
            snprintf(b, sizeof b, "Levels cleared    %d", o.cleared);
            TS(b, x + 10, ly, UI_TEXT); ly += 14;
            snprintf(b, sizeof b, "Badges earned     %d", o.badges);
            TS(b, x + 10, ly, UI_TEXT); ly += 14;
            snprintf(b, sizeof b, "Upgrades bought   %d", o.nodes);
            TS(b, x + 10, ly, UI_TEXT); ly += 14;
            snprintf(b, sizeof b, "Best endless      %d", o.endBest);
            TS(b, x + 10, ly, UI_TEXT); ly += 20;
            ico_cur(CUR_SCRAP, x + 10, ly + 1);
            TS(fmtn(o.scrap), x + 20, ly, UI_SCRAP);
            ico_cur(CUR_SEAL, x + 80, ly + 1);
            snprintf(b, sizeof b, "%d", o.seals);
            TS(b, x + 90, ly, UI_SEAL);
            ico_cur(CUR_STAR, x + 130, ly + 1);
            snprintf(b, sizeof b, "%d", o.stars);
            TS(b, x + 140, ly, UI_GOLD);
            ly += 20;
            int mins = (int)(o.secs / 60.0);
            if (mins < 60) snprintf(b, sizeof b, "Played %dm", mins);
            else snprintf(b, sizeof b, "Played %dh %02dm", mins / 60, mins % 60);
            TS(b, x + 10, ly, UI_DIM);
        } else {
            TC("EMPTY", x + cw / 2, y + 100, UI_DIM);
            TC("A fresh start.", x + cw / 2, y + 116, (Color){90, 104, 128, 255});
        }
        const char *pl = cur ? "CONTINUE" : o.used ? "LOAD" : "NEW GAME";
        if (button(x + 10, y + ch - 50, cw - 20, 18, pl, 1, (Color){40, 110, 70, 255})) {
            if (!cur) { save_switch(k); spr_refresh(); say(o.used ? "Save loaded" : "New game started"); }
            scene = SC_LEVELS; selLevel = -1; selEnd = -1; levPage = 0;
            return;
        }
        if (o.used) {
            int armed = GetTime() - armT[k] < 3.0;
            if (button(x + 10, y + ch - 26, cw - 20, 16, armed ? "CLICK AGAIN TO WIPE" : "WIPE SAVE", 1, armed ? (Color){170, 50, 44, 255} : (Color){90, 40, 44, 255})) {
                if (!armed) armT[k] = GetTime();
                else {
                    armT[k] = -10;
                    save_wipe(k);
                    if (cur) { spr_refresh(); demo_start(); }
                    snprintf(b, sizeof b, "Save %d wiped", k);
                    say(b);
                }
            }
        }
    }
    if (button(SW - 90, SH - 18, 82, 15, "BACK", 1, UI_PANEL2) || esc_pressed()) { scene = SC_TITLE; demo_start(); }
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

static const char *const IC_BULLET[7] = {"...w...", "..wll..", "..lll..", "..lll..", "..yyy..", "..yYy..", "..YYY.."};
static const char *const IC_SHELL[7] = {"..wll..", ".wllll.", ".lllll.", ".ggggg.", ".yyyyy.", ".yYyYy.", ".YYYYY."};
static const char *const IC_TRIPLE[7] = {".w.w.w.", ".l.l.l.", ".l.l.l.", ".g.g.g.", ".y.y.y.", ".y.y.y.", ".Y.Y.Y."};
static const char *const IC_TUNG[7] = {"...w...", "..wgg..", "..ggg..", "..gkg..", "..ggg..", "..YYY..", "..YYY.."};
static const char *const IC_CHEV[7] = {".......", "y..y...", ".y..y..", "..y..y.", ".y..y..", "y..y...", "......."};
static const char *const IC_BOLT[7] = {"...yy..", "..yy...", ".yyyyy.", "...yy..", "..yy...", ".yy....", ".y....."};
static const char *const IC_RANGE[7] = {"..lll..", ".l...l.", "l..r..l", "l.rrr.l", "l..r..l", ".l...l.", "..lll.."};
static const char *const IC_ARROW[7] = {".......", "....w..", ".....w.", "l.l.lww", ".....w.", "....w..", "......."};
static const char *const IC_PLUS1[7] = {".....w.", "....ww.", ".n...w.", "nnn..w.", ".n...w.", ".....w.", "....www"};
static const char *const IC_CRATE[7] = {".MMMMM.", "MmmmmmM", "MmMnMmM", "MmnnnmM", "MmMnMmM", "MmmmmmM", ".MMMMM."};
static const char *const IC_SHIELD[7] = {".lllll.", "lwllllg", "lwllllg", "lllllgg", ".lllgg.", "..lgg..", "...g..."};
static const char *const IC_BULWARK[7] = {".bbbbb.", "bcbbbbB", "bcbybbB", "bbyyybB", ".bbybB.", "..bbB..", "...B..."};
static const char *const IC_CROWN[7] = {".......", "y..y..y", "yy.y.yy", "yyyyyyy", "yYrYrYy", "YYYYYYY", "......."};
static const char *const IC_TURN[7] = {".wwwww.", "w.....w", "ww...ww", ".......", "...c...", "..ccc..", "...c..."};
static const char *const IC_RELOAD[7] = {"..ccc.c", ".c...cc", "c...ccc", "c......", "c.....c", ".c...c.", "..ccc.."};
static const char *const IC_BURST[7] = {"y..y..y", ".y.y.y.", "..yoy..", "yyowoyy", "..yoy..", ".y.y.y.", "y..y..y"};
static const char *const IC_PIERCE[7] = {"...M...", "...M.w.", "...M..w", "lllllll", "...M..w", "...M.w.", "...M..."};
static const char *const IC_CONE[7] = {"......o", "....ooo", "..oooyo", "llooyyy", "..oooyo", "....ooo", "......o"};
static const char *const IC_FLAME[7] = {"...o...", "..oo...", "..ooo.o", ".ooyoo.", ".oyyyo.", ".oyyyo.", "..ooo.."};
static const char *const IC_BATTERY[7] = {"..ggg..", ".lllll.", ".lcccl.", ".lcwcl.", ".lcccl.", ".lcccl.", ".lllll."};
static const char *const IC_ZIGZAG[7] = {".......", ".......", "w...w..", "cw.wcw.", ".cwc.cw", "..c...c", "......."};
static const char *const IC_LENS[7] = {"...c...", "..ccc..", "..cwc..", "rrcwcrr", "..cwc..", "..ccc..", "...c..."};
static const char *const IC_TWIN[7] = {".......", "rwwwwr.", ".......", ".......", ".rwwwwr", ".......", "......."};
static const char *const IC_BLADES[7] = {"..bb...", "..bbb..", "...b.bb", ".bbwbb.", "bb.b...", "..bbb..", "...bb.."};
static const char *const IC_SPIRAL[7] = {"ccccccc", "c......", "c.cccc.", "c.c..c.", "c.c.cc.", "c.c....", "c.ccccc"};
static const char *const IC_BOMB[7] = {".....y.", "....o..", "..gg...", ".gwggg.", ".gggggg", ".gggggg", "..gggg."};
static const char *const IC_FUSE[7] = {"......y", ".....o.", "....g..", "...g...", "..ggg..", ".ggggg.", "..ggg.."};
static const char *const IC_HOURGL[7] = {"ppppppp", ".p...p.", "..ppp..", "...p...", "..p.p..", ".ppppp.", "ppppppp"};
static const char *const IC_WELL[7] = {"..PPP..", ".P...P.", "P..p..P", "P.pwp.P", "P..p..P", ".P...P.", "..PPP.."};
static const char *const IC_OVERLD[7] = {"r..o..r", ".r.o.r.", "..ooo..", "oooyooo", "..ooo..", ".r.o.r.", "r..o..r"};
static const char *const IC_CLOCK[7] = {"..lll..", ".l...l.", "l..w..l", "l..w..l", "l...w.l", ".l...l.", "..lll.."};
static const char *const IC_HGLASS[7] = {"lllllll", ".c...c.", "..ccc..", "...c...", "..c.c..", ".ccccc.", "lllllll"};
static const char *const IC_RADIUS[7] = {"..ccc..", ".c...c.", "c..w..c", "c.www.c", "c..w..c", ".c...c.", "..ccc.."};
static const char *const IC_COG[7] = {"..l.l..", ".lllll.", "llgggll", ".lg.gl.", "llgggll", ".lllll.", "..l.l.."};
static const char *const IC_MAGNET[7] = {"ww...ww", "rr...rr", "rr...rr", "rr...rr", ".rr.rr.", "..rrr..", "......."};
static const char *const IC_FOUND[7] = {"..lll..", ".lllll.", "..lll..", "sssssss", "sSsSsSs", "SSSSSSS", "......."};
static const char *const IC_PILE[7] = {".m.m.m.", ".m.m.m.", "nnnnnnn", ".m.m.m.", ".m.m.m.", ".M.M.M.", "......."};
static const char *const IC_ROCKS[7] = {".....n.", "....nnn", ".....n.", "..ss...", ".sssS..", "ssSssS.", "sSSSSSS"};
static const char *const IC_PICK[7] = {".lllll.", "l..m..l", "...m...", "...m...", "...m...", "...m...", "...M..."};
static const char *const IC_BRICK[7] = {".......", "sssSsss", "SSSSSSS", "sSssSss", "SSSSSSS", "sssSsss", "......."};
static const char *const IC_GRANITE[7] = {"SSSSSSS", "SwssSsS", "SssssSS", "SsSsssS", "SsssSsS", "SSsssSS", "SSSSSSS"};
static const char *const IC_WRENCH[7] = {".l...l.", ".ll.ll.", "..lll..", "...l...", "...l...", "...l...", "...l..."};
static const char *const IC_MED[7] = {"..nnn..", "..nwn..", "nnnwnnn", "nwwwwwn", "nnnwnnn", "..nwn..", "..nnn.."};
static const char *const IC_SAND[7] = {".......", "..ttt..", "..TTT..", "ttt.ttt", "TTT.TTT", "ttttttt", "TTTTTTT"};
static const char *const IC_TARGET[7] = {"...c...", "...c...", "..c.c..", "cc.w.cc", "..c.c..", "...c...", "...c..."};
static const char *const IC_COINS[7] = {".......", ".yyyyy.", ".YYYYY.", ".yyyyy.", ".YYYYY.", ".yyyyy.", ".YYYYY."};
static const char *const IC_GRASS[7] = {".......", ".n.n.n.", ".nNnNn.", "nnnnnnn", "mmmmmmm", "mMmMmMm", "MMMMMMM"};
static const char *const IC_ROOTS[7] = {"...n...", "..nnn..", "mmmmmmm", "...M...", ".M.M.M.", "M..M..M", "...M..."};
static const char *const IC_FF[7] = {".......", "y...y..", "yy..yy.", "yyy.yyy", "yy..yy.", "y...y..", "......."};
static const char *const IC_PACK[7] = {"..MMM..", ".M...M.", "mmmmmmm", "mmmnmmm", "mmnnnmm", "mmmnmmm", ".mmmmm."};
static const char *const IC_LEVEE[7] = {".......", ".......", "...nn..", "..mmmm.", "bbmmmmm", "bBmmmmm", "MMMMMMM"};
static const char *const IC_HAMMER[7] = {".lllll.", ".lllll.", "...m...", "...m...", "...m...", "...m...", "...M..."};
static const char *const IC_LOG[7] = {"..mmm..", ".mtttm.", "mtTtTtm", "mtTMTtm", "mtTtTtm", ".mtttm.", "..mmm.."};
static const char *const IC_LEAF[7] = {"...N...", "..nnn..", ".nnNnn.", "nnnNnnn", ".nnNnn.", "..nNn..", "...m..."};
static const char *const IC_UP[7] = {"...h...", "..hwh..", ".h...h.", "...h...", "..hwh..", ".h...h.", "......."};

static Color icon_pal(char c) {
    switch (c) {
    case 'w': return (Color){244, 246, 255, 255};
    case 'l': return (Color){176, 186, 204, 255};
    case 'g': return (Color){112, 120, 140, 255};
    case 'k': return (Color){30, 34, 46, 255};
    case 'r': return (Color){232, 72, 60, 255};
    case 'o': return (Color){252, 152, 52, 255};
    case 'y': return (Color){255, 222, 92, 255};
    case 'Y': return (Color){190, 146, 40, 255};
    case 'b': return (Color){96, 164, 240, 255};
    case 'B': return (Color){50, 96, 170, 255};
    case 'c': return (Color){150, 226, 255, 255};
    case 'n': return (Color){112, 212, 104, 255};
    case 'N': return (Color){54, 140, 62, 255};
    case 'm': return (Color){166, 110, 60, 255};
    case 'M': return (Color){104, 66, 34, 255};
    case 's': return (Color){156, 150, 138, 255};
    case 'S': return (Color){98, 94, 86, 255};
    case 't': return (Color){214, 184, 122, 255};
    case 'T': return (Color){156, 128, 78, 255};
    case 'p': return (Color){200, 130, 255, 255};
    case 'P': return (Color){120, 64, 190, 255};
    case 'h': return (Color){246, 120, 255, 255};
    }
    return BLANK;
}

static void draw_icon7(const char *const *rows, int x, int y, float br) {
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++)
            if (rows[j][i] != '.') R(x + i + 1, y + j + 1, 1, 1, (Color){10, 12, 20, 150});
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++) {
            char c = rows[j][i];
            if (c == '.') continue;
            Color q = icon_pal(c);
            float gr = (q.r + q.g + q.b) / 3.f, de = br < 0.5f ? 0.6f : 0.f;
            q.r = (unsigned char)((q.r + (gr - q.r) * de) * br);
            q.g = (unsigned char)((q.g + (gr - q.g) * de) * br);
            q.b = (unsigned char)((q.b + (gr - q.b) * de) * br);
            R(x + i, y + j, 1, 1, q);
        }
}

static const char *const *node_icon(int idx) {
    const Node *n = &NODES[idx];
    static const struct { const char *k; const char *const *ic; } G1[] = {
        {"salv", IC_COG}, {"scav", IC_MAGNET}, {"found", IC_FOUND}, {"pile", IC_PILE}, {"mason", IC_ROCKS}, {"quarry", IC_PICK},
        {"stone", IC_BRICK}, {"gran", IC_GRANITE}, {"hands", IC_WRENCH}, {"repair", IC_MED}, {"sandb", IC_SAND}, {"targ", IC_TARGET},
        {"shell", IC_TRIPLE}, {"tung", IC_TUNG}, {"bounty", IC_COINS}, {"ero", IC_GRASS}, {"roots", IC_ROOTS}, {"head", IC_FF},
        {"deep", IC_PACK}, {"levee", IC_LEVEE}, {"carp", IC_HAMMER}, {"timber", IC_LOG}, {"oak", IC_LEAF}, {"field", IC_UP},
    };
    for (int i = 0; i < (int)(sizeof G1 / sizeof G1[0]); i++)
        if (!strcmp(n->key, G1[i].k)) return G1[i].ic;
    const char *u = strchr(n->key, '_');
    if (!u) return NULL;
    u++;
    if (node_ttype(idx) >= 0) {
        static const char *const *SP[TT_COUNT][2] = {{IC_BURST, IC_PIERCE}, {IC_CONE, IC_FLAME}, {IC_BATTERY, IC_ZIGZAG}, {IC_LENS, IC_TWIN}, {IC_BLADES, IC_SPIRAL}, {IC_BOMB, IC_FUSE}, {IC_HOURGL, IC_WELL}, {IC_RADIUS, IC_HGLASS}, {IC_RADIUS, IC_LEAF}, {IC_BURST, IC_PIERCE}};
        static const struct { const char *k; const char *const *ic; } T1[] = {
            {"dmg", IC_BULLET}, {"dmg2", IC_SHELL}, {"rate", IC_CHEV}, {"rate2", IC_BOLT}, {"rng", IC_RANGE}, {"rng2", IC_ARROW},
            {"cnt", IC_PLUS1}, {"cnt2", IC_CRATE}, {"hp", IC_SHIELD}, {"hp2", IC_BULWARK}, {"mast", IC_CROWN}, {"rld", IC_RELOAD}, {"fire", IC_FLAME}, {"turn", IC_TURN},
        };
        if (!strcmp(u, "s1")) return SP[n->tt][0];
        if (!strcmp(u, "s2")) return SP[n->tt][1];
        for (int i = 0; i < (int)(sizeof T1 / sizeof T1[0]); i++)
            if (!strcmp(u, T1[i].k)) return T1[i].ic;
        return NULL;
    }
    if (!strcmp(u, "pow")) return IC_BURST;
    if (!strcmp(u, "pow2")) return IC_OVERLD;
    if (!strcmp(u, "cd")) return IC_CLOCK;
    if (!strcmp(u, "rad")) return (n->tt == AB_ICEDAM || n->tt == AB_BACKWASH) ? IC_HGLASS : IC_RADIUS;
    return NULL;
}

static void draw_node(int i, int sx, int sy, int hov) {
    Node *n = &NODES[i];
    int owned = n->rank > 0, avail = node_available(i), maxed = n->maxr >= 0 && n->rank >= n->maxr;
    int afford = SV.cur[n->cur] + 1e-6 >= node_cost(i);
    Color cc = n->cur == CUR_SCRAP ? UI_SCRAP : n->cur == CUR_SEAL ? UI_SEAL : UI_GOLD;
    Color fill = owned ? (maxed ? (Color){122, 92, 30, 255} : (Color){46, 92, 140, 255}) : avail ? (Color){30, 40, 60, 255} : (Color){18, 22, 30, 255};
    Color edge = owned ? (maxed ? UI_GOLD : (Color){140, 200, 255, 255}) : avail ? (afford ? cc : (Color){90, 100, 120, 255}) : (Color){44, 48, 60, 255};
    if (avail && !owned && afford && !maxed) edge = CA(edge, 0.6f + 0.4f * sinf(T * 5));
    if (hov) edge = WHITE;
    switch (n->shape) {
    case 1: {
        float big = n->eff == 0 ? 3.f : 0.f;
        DrawPoly((Vector2){(float)sx, (float)sy}, 8, 10 + big, 22.5f, UI_EDGE);
        DrawPoly((Vector2){(float)sx, (float)sy}, 8, 9 + big, 22.5f, edge);
        DrawPoly((Vector2){(float)sx, (float)sy}, 8, 8 + big, 22.5f, fill);
        if (n->eff == 0 && n->tt == TT_BASE) draw_tower(sx, sy + 6, -0.6f, 5, 0, 0, (Color){230, 60, 50, 255}, owned || avail ? 1 : 0.4f, 0, -1);
        else if (n->eff == 0) draw_turret(n->tt, 0, sx + 0.5f, sy + 0.5f, 0, T * 3, owned || avail ? 1 : 0.4f, 0, 0);
        else if (n->eff == 11) draw_ability_icon(n->tt, sx - 5, sy - 5, owned || avail ? 1 : 0.4f);
        else {
            const char *const *ic = node_icon(i);
            if (ic) draw_icon7(ic, sx - 3, sy - 3, owned ? 1.f : avail ? 0.8f : 0.4f);
            else { Color w = WHITE; spr(GLY_SPC, 5, sx - 2, sy - 2, &w); }
        }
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
        const char *const *ic = node_icon(i);
        if (ic) { draw_icon7(ic, sx - 3, sy - 3, owned ? 1.f : avail ? 0.8f : 0.4f); break; }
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
        if (hov) { hovN = i; curHov = 1; }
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
        int ntt = node_ttype(hovN);
        const char *tn = ntt >= 0 && n->eff != 0 ? TT_NAME[ntt] : (n->eff >= 12 && n->eff <= 15) ? AB_NAME[n->tt] : NULL;
        if (tn) tip(ntt >= 0 ? TT_COL[ntt] : UI_SEAL, "%s", tn);
        if (ntt >= 0) {
            int nb = node_build(hovN);
            if (nb < 0) nb = ST.t[ntt].buildOwned[SV.buildSel[ntt]] ? SV.buildSel[ntt] : 0;
            turret_card_panel(ntt, nb, mx < SW / 2 ? SW - PVW * 2 - 12 : 4, 20, 0);
        }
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
    treeY = clampf(treeY, -320, 330);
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
    if (esc_pressed()) scene = SC_LEVELS;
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

static Sim *pvSim;
static Game *pvGame, *pvHold;
static RenderTexture2D pvRT;
static Texture2D pvTex;
static uint32_t *pvTc, *pvBuf;
static int pvReqT = -1, pvReqB, pvCurT = -1, pvCurB = -1, pvReady, pvMapT = -1, pvAng[MAXTUR], pvAngHold[MAXTUR];
static PvSpot pvSpot;
static float pvDps, pvKps, pvLps, pvSig;
static double pvD0, pvK0, pvA0;

static uint8_t pvSnapB[5][PVW * PVH];
static int16_t pvSnapO[PVW * PVH];
static float pvSnapF[3][PVW * PVH];

static void pv_terrain(int save) {
    for (int y = 0; y < PVH; y++)
        for (int x = 0; x < PVW; x++) {
            int p = y * MW + x, k = y * PVW + x;
            uint8_t *b[5] = {&S->mat[p], &S->land[p], &S->solid[p], &S->deco[p], &S->reinf[p]};
            float *f[3] = {&S->h[p], &S->fl[p], &S->dur[p]};
            for (int j = 0; j < 5; j++) { if (save) pvSnapB[j][k] = *b[j]; else *b[j] = pvSnapB[j][k]; }
            for (int j = 0; j < 3; j++) { if (save) pvSnapF[j][k] = *f[j]; else *f[j] = pvSnapF[j][k]; }
            if (save) pvSnapO[k] = S->obj[p]; else S->obj[p] = pvSnapO[k];
        }
    if (save) return;
    for (int cy = 0; cy < (PVH + 1) / 2; cy++)
        for (int cx = 0; cx < (PVW + 1) / 2; cx++) sim_cell_update(cx, cy);
    for (int i = 0; i < MAXWALLS; i++) G.walls[i].alive = 0;
    G.nwalls = 0;
    G.nfx = 0;
    for (int i = 0; i < S->np; i++) { S->seed[i] = 0; S->heat[i] = 0; }
}

static void pv_frame(float dt) {
    int t = pvReqT, b = pvReqB;
    pvReqT = -1;
    if (t < 0) return;
    if (!pvSim) {
        pvSim = sim_new();
        pvGame = calloc(1, sizeof(Game));
        pvHold = malloc(sizeof(Game));
        pvRT = LoadRenderTexture(PVW, PVH);
        SetTextureFilter(pvRT.texture, TEXTURE_FILTER_POINT);
        Image im = GenImageColor(PVW, PVH, BLACK);
        pvTex = LoadTextureFromImage(im);
        UnloadImage(im);
        pvTc = calloc(NPIX, sizeof(uint32_t));
        pvBuf = calloc(PVW * PVH, sizeof(uint32_t));
    }
    Sim *ms = S;
    int mute = g_sfxMute;
    memcpy(pvHold, &G, sizeof G);
    memcpy(&G, pvGame, sizeof G);
    S = pvSim;
    memcpy(pvAngHold, angIdx, sizeof angIdx);
    memcpy(angIdx, pvAng, sizeof angIdx);
    g_sfxMute = 1;
    if (!pvReady || t != pvMapT) {
        preview_begin(t, &pvSpot);
        pv_terrain(1);
        for (int i = 0; i < 150; i++) game_update(1 / 60.f);
        pvReady = 1; pvCurT = -1; pvMapT = t;
    }
    Turret q;
    turret_calc(t, b, &q);
    float sig = q.dmg * 1.3f + q.rate * 7.1f + q.range * 0.37f + q.s1 * 3.3f + q.s2 * 5.9f + q.s3 * 11.f + q.magMax * 0.17f + q.rldMax * 2.3f;
    if (t != pvCurT || b != pvCurB || fabsf(sig - pvSig) > 1e-3f) {
        if (pvCurT >= 0) pv_terrain(0);
        preview_turret(t, b, (int)pvSpot.x, (int)pvSpot.y, pvSpot.aim, pvSpot.tx, pvSpot.ty);
        pvCurT = t; pvCurB = b; pvSig = sig;
        pvDps = pvKps = pvLps = 0;
        pvD0 = S->dealt; pvK0 = S->killed; pvA0 = S->absorbed;
    }
    float st = fminf(dt, 1 / 30.f);
    if (st > 0) {
        game_update(st);
        float a = 1.f - expf(-st / 1.5f);
        pvDps += ((float)(S->dealt - pvD0) / st - pvDps) * a;
        pvKps += ((float)(S->killed - pvK0) / st - pvKps) * a;
        pvLps += ((float)(S->absorbed - pvA0) / st - pvLps) * a;
        pvD0 = S->dealt; pvK0 = S->killed; pvA0 = S->absorbed;
    }
    for (int y = 0; y < PVH; y++)
        for (int x = 0; x < PVW; x++) pvTc[y * MW + x] = terrain_color(y * MW + x);
    for (int i = 0; i < S->ndirty; i++) S->dirty[S->dirtyList[i]] = 0;
    S->ndirty = 0;
    compose_rect(PVW, PVH, pvTc, pvBuf, PVW);
    UpdateTexture(pvTex, pvBuf);
    BeginTextureMode(pvRT);
    ClearBackground(BLACK);
    DrawTexture(pvTex, 0, 0, WHITE);
    draw_world_objects();
    EndTextureMode();
    memcpy(pvGame, &G, sizeof G);
    memcpy(&G, pvHold, sizeof G);
    S = ms;
    memcpy(pvAng, angIdx, sizeof angIdx);
    memcpy(angIdx, pvAngHold, sizeof angIdx);
    g_sfxMute = mute;
}

static void stat_cell(int x, int y, const char *lab, const char *val, float pct, int isAbs, float absv) {
    TS(lab, x, y, UI_DIM);
    TS(val, x + 46, y, UI_TEXT);
    char b[24] = "";
    if (isAbs) { if (absv > 0.001f) snprintf(b, sizeof b, "+%g", roundf(absv * 100) / 100); }
    else if (fabsf(pct) >= 0.5f) snprintf(b, sizeof b, "%+.0f%%", pct);
    if (b[0]) TS(b, x + 46 + TW(val) + 4, y, UI_GOOD);
}

static void turret_card_panel(int t, int b, int x, int y, int alignBottom) {
    pvReqT = t; pvReqB = b;
    TStat *s = &ST.t[t], bs;
    tstat_base(t, &bs);
    Turret qq;
    turret_calc(t, b, &qq);
    Turret *q = &qq;
    const int w = PVW * 2 + 8;
    char v[8][16];
    const char *lab[8];
    float pc[8], ab[8];
    int ia[8], n = 0;
#define ST_ADD(L, F, V, P, IA, AB) do { lab[n] = L; snprintf(v[n], 16, F, V); pc[n] = P; ia[n] = IA; ab[n] = AB; n++; } while (0)
#define PCT(a, b0) ((b0) > 0 ? ((a) / (b0) - 1.f) * 100.f : 0.f)
    if (t == TT_SCORCHER) ST_ADD("BURN", "%.0f/s", q->dmg, PCT(s->dmg, bs.dmg), 0, 0);
    else if (t == TT_GUST) ST_ADD("PUSH", "%.0f", q->dmg, PCT(s->dmg, bs.dmg), 0, 0);
    else if (t == TT_SINGULARITY) ST_ADD("EATS", "%.0f/s", q->dmg, PCT(s->dmg, bs.dmg), 0, 0);
    else if (t == TT_CRYO) ST_ADD("FREEZE", "%.0f", q->dmg * q->rate, PCT(s->dmg * s->rate, bs.dmg * bs.rate), 0, 0);
    else if (t == TT_SEED) ST_ADD("SOWS", "%.0f", q->dmg, PCT(s->dmg, bs.dmg), 0, 0);
    else ST_ADD("DAMAGE", "%.0f", q->dmg, PCT(s->dmg, bs.dmg), 0, 0);
    if (t == TT_SINGULARITY) ST_ADD("EVERY", "%.1fs", 1.f / q->rate, -PCT(s->rate, bs.rate), 0, 0);
    else if (t != TT_SCORCHER && t != TT_GUST && t != TT_CRYO) ST_ADD("RATE", "%.1f/s", q->rate, PCT(s->rate, bs.rate), 0, 0);
    ST_ADD("RANGE", "%.0f", q->range, PCT(s->range, bs.range), 0, 0);
    if (t == TT_BASE) ST_ADD("TOWERS", "%d", s->count, 0, 1, (float)(s->count - 1));
    else ST_ADD("HP", "%.0f", s->hp, PCT(s->hp, bs.hp), 0, 0);
    switch (t) {
    case TT_REPEATER: case TT_BASE: ST_ADD("SPLASH", "%.2f", q->s1, 0, 1, s->s1 - bs.s1); ST_ADD("PIERCE", "%.0f", q->s2, 0, 1, s->s2 - bs.s2); break;
    case TT_SCORCHER: ST_ADD("CONE", "%.0f", q->s1, PCT(s->s1, bs.s1), 0, 0); ST_ADD("IGNITE", "%.0f%%", q->s2 * 100, 0, 1, (s->s2 - bs.s2) * 100); break;
    case TT_ARC: ST_ADD("CHAINS", "%.0f", q->s1, 0, 1, s->s1 - bs.s1); ST_ADD("JUMP", "%.1f", q->s2, PCT(s->s2, bs.s2), 0, 0); break;
    case TT_LANCE: ST_ADD("BEAM", "%.0fpx", q->s1, 0, 1, s->s1 - bs.s1); ST_ADD("TWIN", "%.0f%%", q->s2 * 100, 0, 1, (s->s2 - bs.s2) * 100); break;
    case TT_GUST: ST_ADD("CONE", "%.0f", q->s1, PCT(s->s1, bs.s1), 0, 0); break;
    case TT_HOWITZER:
        ST_ADD("BLAST", "%.1f", q->s1, PCT(s->s1, bs.s1), 0, 0);
        if (s->incend > 0) ST_ADD("FIRE", "%.0fs", s->incend, 0, 1, s->incend);
        else ST_ADD("FLIGHT", "-%.0f%%", q->s2 * 100, 0, 1, 0);
        break;
    case TT_SINGULARITY: ST_ADD("LASTS", "%.1fs", q->s1, PCT(s->s1, bs.s1), 0, 0); ST_ADD("PULL", "%.0f", q->s2, PCT(s->s2, bs.s2), 0, 0); break;
    case TT_CRYO: ST_ADD("CONE", "%.0f", q->s1, PCT(s->s1, bs.s1), 0, 0); ST_ADD("LASTS", "%.1fs", q->s2, PCT(s->s2, bs.s2), 0, 0); break;
    case TT_SEED: ST_ADD("SEEDS", "x%.0f", q->s3, 0, 0, 0); ST_ADD("SPREAD", "%.1fpx", q->s1, 0, 1, s->s1 - bs.s1); ST_ADD("GROWS", "%.1fs", q->s2, -PCT(s->s2, bs.s2), 0, 0); break;
    }
    if (q->magMax > 0 && n < 8) ST_ADD("RELOAD", "%.1fs", q->rldMax, -(float)s->reload * 15.f, 0, 0);
#undef ST_ADD
#undef PCT
    int rows = (n + 1) / 2, h = 18 + rows * 10 + 4 + PVH * 2 + 14 + ((s->buildOwned[1] || s->buildOwned[2]) ? 10 : 0);
    if (alignBottom) y -= h;
    if (x + w > SW - 2) x = SW - 2 - w;
    if (x < 2) x = 2;
    if (y < 18) y = 18;
    panel(x, y, w, h, (Color){16, 24, 40, 248});
    char hb[64];
    snprintf(hb, sizeof hb, "%s%s%s", TT_NAME[t], b ? "  " : "", b ? TT_BUILD[t][b] : "");
    TS(hb, x + 5, y + 4, TT_COL[t]);
    if (q->magMax > 0) { snprintf(hb, sizeof hb, "MAG %d", (int)q->magMax); TS(hb, x + w - 5 - TW(hb), y + 4, UI_DIM); }
    for (int i = 0; i < n; i++) stat_cell(x + 5 + (i & 1) * 110, y + 17 + (i / 2) * 10, lab[i], v[i], pc[i], ia[i], ab[i]);
    int py = y + 18 + rows * 10 + 4, live = pvReady && pvCurT == t && pvCurB == b;
    R(x + 3, py - 1, PVW * 2 + 2, PVH * 2 + 2, UI_EDGE);
    if (live) DrawTexturePro(pvRT.texture, (Rectangle){0, 0, PVW, -PVH}, (Rectangle){(float)x + 4, (float)py, PVW * 2, PVH * 2}, (Vector2){0, 0}, 0, WHITE);
    else { R(x + 4, py, PVW * 2, PVH * 2, (Color){24, 34, 30, 255}); TC("...", x + 4 + PVW, py + PVH - 4, UI_DIM); }
    char mb[96];
    snprintf(mb, sizeof mb, "DPS %s   KILLS %.1f/s   LEAKS %.1f/s", fmtn(live ? pvDps : 0), live ? pvKps : 0.f, live ? pvLps : 0.f);
    TS(mb, x + 5, py + PVH * 2 + 3, live && pvLps > pvKps ? UI_BAD : UI_TEXT);
    if (s->buildOwned[1] || s->buildOwned[2]) { snprintf(mb, sizeof mb, "Click again or press %d: next build", t + 1); TS(mb, x + 5, py + PVH * 2 + 13, UI_GOLD); }
}

static void hud_bottom(void) {
    R(0, BAR_Y, SW, SH - BAR_Y, UI_EDGE);
    R(0, BAR_Y + 1, SW, SH - BAR_Y - 1, (Color){20, 28, 44, 255});
    for (int t = 0; t < TT_BASE; t++) {
        int x = card_x(t), y = BAR_Y + 3, un = ST.t[t].unlocked, av = un ? turret_avail(t) : 0;
        int sel = tool == TOOL_TURRET && toolType == t, hov = in(x, y, 29, 27);
        panel(x, y, 29, 27, sel ? (Color){60, 96, 150, 255} : hov ? (Color){44, 60, 92, 255} : (Color){30, 42, 64, 255});
        if (un) {
            int bs = sel ? toolBuild : (ST.t[t].buildOwned[SV.buildSel[t]] ? SV.buildSel[t] : 0);
            draw_turret(t, bs, x + 14.5f, y + 10.f, 0, T * 3, av > 0 ? 1 : 0.35f, 0, 0);
            char b[24];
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
            curHov = 1;
            int pb = sel ? toolBuild : (ST.t[t].buildOwned[SV.buildSel[t]] ? SV.buildSel[t] : 0);
            turret_card_panel(t, pb, card_x(t) - 40, BAR_Y - 3, 1);
            if (un) {
                if (G.lost[t]) tip(UI_BAD, "Lost this level: %d", G.lost[t]);
            } else tip(UI_DIM, "%s - locked (skill tree)", TT_NAME[t]);
            if (mpress) { mpress = 0; select_turret_tool(t); }
        }
    }
    {
        int x = card_x(TT_BASE) + 3, y = BAR_Y + 3, sel = tool == TOOL_WALL, hov = in(x, y, 29, 27);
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
            curHov = 1;
            tip(UI_TEXT, "REINFORCE BANK");
            tip(UI_DIM, "Click two points along a bank to stone-line it.");
            tip(UI_DIM, "Reinforced land barely erodes. It can't block water.");
            if (mpress) { mpress = 0; select_wall(); }
        }
    }
    {
        int x = card_x(TT_BASE) + 34, y = BAR_Y + 3, sel = tool == TOOL_WOOD, hov = in(x, y, 29, 27), un = ST.woodWalls > 0;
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
            curHov = 1;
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
        int x = card_x(TT_BASE + 1) + 41 + a * 31, y = BAR_Y + 3, un = ST.a[a].unlocked;
        int sel = tool == TOOL_ABIL && abSel == a, hov = in(x, y, 29, 27), rdy = ability_ready(a);
        panel(x, y, 29, 27, sel ? (Color){60, 96, 150, 255} : hov ? (Color){44, 60, 92, 255} : (Color){30, 42, 64, 255});
        if (un) {
            draw_ability_icon(a, x + 9, y + 4, rdy ? 1 : 0.4f);
            if (G.abCharges[a] <= 0 && G.abCd[a] > 0) {
                char b[16];
                snprintf(b, sizeof b, "%.0f", ceilf(G.abCd[a]));
                TS(b, x + 15 - TW(b) / 2, y + 17, UI_DIM);
            } else {
                TS("RDY", x + 15 - TW("RDY") / 2, y + 17, G.L.started ? UI_GOOD : UI_DIM);
                if (G.abCharges[a] < ST.a[a].charges && G.abCd[a] > 0) {
                    float fr = 1.f - clampf(G.abCd[a] / fmaxf(ability_cd_max(a), 0.01f), 0, 1);
                    R(x + 3, y + 25, 23, 1, (Color){50, 60, 80, 255});
                    R(x + 3, y + 25, (int)(23 * fr), 1, UI_GOLD);
                }
            }
            if (ST.a[a].charges > 1)
                for (int k = 0; k < ST.a[a].charges; k++) R(x + 2 + k * 3, y + 2, 2, 2, k < G.abCharges[a] ? UI_GOLD : (Color){70, 80, 100, 255});
        } else ico_lock(x + 11, y + 9);
        T1(AK[a], x + 23, y + 1, (Color){120, 140, 170, 255});
        if (hov) {
            uiUsed = 1;
            curHov = 1;
            tip(UI_SEAL, "%s", AB_NAME[a]);
            tip(UI_DIM, "%s", AB_DESC[a]);
            if (!un) tip(UI_DIM, "Locked (skill tree)");
            else if (ST.a[a].charges > 1 && G.abCharges[a] < ST.a[a].charges && G.abCd[a] > 0) tip(UI_TEXT, "Next charge in %.0fs", ceilf(G.abCd[a]));
            if (mpress) { mpress = 0; select_ability(a); }
        }
    }
    int rx = card_x(TT_BASE + 1) + 41 + 4 * 31 + 4;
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
        if (button(rx + 77, BAR_Y + 4, SW - rx - 81, 12, zb, 1, UI_PANEL2)) {
            camZ = camZ >= 3 ? 1 : camZ + 1;
            cam_clamp();
        }
        if (button(rx + 77, BAR_Y + 17, SW - rx - 81, 11, "MENU", 1, UI_PANEL2)) pauseMenu = 1;
    }
}

static void hud_top(void) {
    LevelRun *L = &G.L;
    R(0, 0, SW, MAPY, UI_EDGE);
    R(0, 0, SW, MAPY - 1, (Color){20, 28, 44, 255});
    char b[96];
    static const char *MN[3] = {"", " CHALLENGE", " HORDE"};
    if (L->endless) snprintf(b, sizeof b, "ENDLESS %s", LEVELS[L->level].name);
    else snprintf(b, sizeof b, "%d %s%s", L->level + 1, LEVELS[L->level].name, MN[L->mode]);
    TS(b, 4, 3, L->endless ? UI_GOLD : UI_TEXT);
    int si = -1;
    for (int i = 0; i < L->nsurges; i++)
        if (L->t >= L->surges[i].t0) si = i;
    int sx = 164, px = sx + 66, pw = 74;
    char pb[24];
    int pl = (int)ceilf(PREP_MAX - L->prep);
    if (pl < 0) pl = 0;
    snprintf(pb, sizeof pb, "PREPARE %d:%02d", pl / 60, pl % 60);
    if (!L->started) {
        TS(pb, sx, 3, pl <= 10 ? UI_BAD : UI_GOLD);
        R(px + 12, 5, pw - 12, 6, UI_EDGE);
        R(px + 13, 6, (int)((pw - 14) * clampf(1.f - L->prep / PREP_MAX, 0, 1)), 4, pl <= 10 ? UI_BAD : UI_GOLD);
    } else if (L->endless) {
        Surge *s0 = &L->surges[0];
        float cs = L->eDone ? s0->t0 - L->eGap : 0, ce = s0->t0 + s0->dur;
        snprintf(b, sizeof b, "SURGE %d", L->eDone + 1);
        TS(b, sx, 3, UI_SEAL);
        R(px, 5, pw, 6, UI_EDGE);
        float prog = clampf((L->t - cs) / (ce - cs), 0, 1);
        R(px + 1, 6, (int)((pw - 2) * prog), 4, UI_WATER);
        R(px + 1 + (int)((pw - 2) * (s0->t0 - cs) / (ce - cs)), 6, 1, 4, (Color){20, 40, 70, 255});
        if (in(sx, 0, px + pw - sx, 16)) {
            uiUsed = 1;
            tip(UI_TEXT, "Surges survived: %d", L->eDone);
            tip(UI_SCRAP, "Surge pay banked: %s scrap", fmtn(L->ePay));
            tip(UI_DIM, "Best on this map: %d", SV.endBest[curEnd]);
        }
    } else {
        if (L->t > L->endT) snprintf(b, sizeof b, "RECEDING");
        else snprintf(b, sizeof b, "SURGE %d/%d", si + 1, L->nsurges);
        TS(b, sx, 3, L->t > L->endT ? UI_GOOD : UI_SEAL);
        R(px, 5, pw, 6, UI_EDGE);
        float prog = clampf(L->t / L->endT, 0, 1);
        R(px + 1, 6, (int)((pw - 2) * prog), 4, UI_WATER);
        for (int i = 0; i < L->nsurges; i++) R(px + 1 + (int)((pw - 2) * L->surges[i].t0 / L->endT), 6, 1, 4, (Color){20, 40, 70, 255});
    }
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
    if (in(466, 0, 70, 16)) { uiUsed = 1; tip(UI_TEXT, "Drops alive: %d", S->np); if (!L->endless) tip(UI_DIM, "Total this level: %s", fmtn(L->totalDrops)); }
    if (ST.field) {
        snprintf(b, sizeof b, "%s", fmtn(field_avail()));
        int fx = SW - 4 - TW(b);
        R(fx - 7, 3, 3, 1, (Color){255, 120, 255, 255}); R(fx - 8, 4, 3, 1, (Color){255, 120, 255, 255}); R(fx - 9, 5, 5, 1, (Color){255, 190, 255, 255});
        R(fx - 7, 6, 3, 1, (Color){236, 96, 252, 255}); R(fx - 8, 7, 3, 1, (Color){236, 96, 252, 255}); R(fx - 9, 8, 2, 1, (Color){180, 60, 210, 255});
        TS(b, fx, 3, (Color){240, 150, 255, 255});
        if (in(fx - 10, 0, SW - fx + 10, 16)) { uiUsed = 1; tip((Color){240, 150, 255, 255}, "Field damage: %s to spend", fmtn(field_avail())); tip(UI_DIM, "Dealt %s this level", fmtn(S->dealt)); tip(UI_DIM, "Select a turret and press U to upgrade it"); }
    }
    if (in(538, 0, 70, 16)) { uiUsed = 1; tip(UI_TEXT, "Drops destroyed: %s", fmtn(S->killed)); tip(UI_DIM, "Scrap this run: ~%s", fmtn(S->killed * L->scrapPerDrop * ST.scrap)); }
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
        if (t->aimMode == AIM_MANUAL && !TT_AIMED[t->type]) {
            if (aim_is_point(t->type)) {
                DrawCircleLines((int)t->x, (int)t->y, t->range, (Color){255, 255, 255, 60});
                DrawCircleLines((int)t->mpx, (int)t->mpy, aim_focus_of(t), (Color){255, 190, 90, 190});
                DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->mpx, t->mpy}, 1, (Color){255, 190, 90, 90});
            } else {
                float h = aim_cone_of(t);
                for (int s2 = -1; s2 <= 1; s2 += 2) DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->x + cosf(t->aim + s2 * h) * t->range, t->y + sinf(t->aim + s2 * h) * t->range}, 1, (Color){255, 190, 90, 150});
                DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->x + cosf(t->aim) * t->range, t->y + sinf(t->aim) * t->range}, 1, (Color){255, 190, 90, 70});
            }
        } else if (TT_AIMED[t->type] == 1 && t->aimMode == AIM_MANUAL) {
            if (t->type == TT_LANCE) DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->x + cosf(t->aim) * t->range, t->y + sinf(t->aim) * t->range}, 1, (Color){255, 90, 90, 120});
            else if (t->s3 > 0) DrawCircleLines((int)t->x, (int)t->y, t->range, (Color){255, 255, 255, 90});
            else {
                float h = t->s1 * PI / 180;
                for (int s = -1; s <= 1; s += 2) DrawLineEx((Vector2){t->x, t->y}, (Vector2){t->x + cosf(t->aim + s * h) * t->range, t->y + sinf(t->aim + s * h) * t->range}, 1, (Color){255, 255, 255, 110});
            }
        } else DrawCircleLines((int)t->x, (int)t->y, t->range, (Color){255, 255, 255, 90});
        if (t->type == TT_SINGULARITY) DrawCircleLines((int)t->tx, (int)t->ty, t->s2, (Color){190, 130, 255, 140});
    }
    if (tool == TOOL_TURRET && S->nbR > 0)
        for (int k = 0; k < S->nsx; k++) {
            float pulse = 0.75f + 0.25f * sinf(T * 4.f + k);
            DrawCircle((int)S->sx[k], (int)S->sy[k], S->nbR, (Color){255, 60, 50, (unsigned char)(26 * pulse)});
            for (int a = 0; a < 40; a += 2) {
                float a0 = a * PI / 20 + T * 0.4f, a1 = a0 + PI / 40;
                DrawLineEx((Vector2){S->sx[k] + cosf(a0) * S->nbR, S->sy[k] + sinf(a0) * S->nbR}, (Vector2){S->sx[k] + cosf(a1) * S->nbR, S->sy[k] + sinf(a1) * S->nbR}, 1, (Color){255, 90, 70, (unsigned char)(170 * pulse)});
            }
        }
    if (!inMap) return;
    if (tool == TOOL_TURRET) {
        int ok = turret_can_place(toolType, lx, ly);
        R(lx - 5, ly - 5, TFOOT, TFOOT, ok ? (Color){80, 255, 120, 70} : (Color){255, 60, 60, 100});
        sprTint = ok ? WHITE : (Color){255, 120, 110, 255};
        draw_turret(toolType, toolBuild, (float)lx, (float)ly, -PI / 4, T * 3, 0.8f, 0, 1);
        sprTint = WHITE;
        Turret pv;
        turret_calc(toolType, toolBuild, &pv);
        if (TT_AIMED[toolType] == 0 || (toolType == TT_GUST && pv.s3 > 0)) DrawCircleLines(lx, ly, pv.range, ok ? (Color){255, 255, 255, 110} : (Color){255, 90, 90, 110});
    } else if (tool == TOOL_AIM) {
        Turret pv;
        float px, py;
        if (aimTurret >= 0) { pv = G.tur[aimTurret]; px = pv.x; py = pv.y; }
        else { turret_calc(toolType, toolBuild, &pv); px = pendX + 0.f; py = pendY + 0.f; }
        int type = pv.type;
        float rng = pv.range, a = atan2f(ly - py, lx - px);
        if (aimTurret < 0) draw_turret(type, toolBuild, px, py, a, T * 3, 0.8f, 0, 1);
        if (!TT_AIMED[type]) {
            if (aim_is_point(type)) {
                float d = fminf(sqrtf(sq(lx - px) + sq(ly - py)), rng);
                DrawCircleLines((int)px, (int)py, rng, (Color){255, 255, 255, 70});
                DrawCircleLines((int)(px + cosf(a) * d), (int)(py + sinf(a) * d), aim_focus_of(&pv), (Color){255, 190, 90, 220});
            } else {
                float h = aim_cone_of(&pv);
                for (int s2 = -1; s2 <= 1; s2 += 2) DrawLineEx((Vector2){px, py}, (Vector2){px + cosf(a + s2 * h) * rng, py + sinf(a + s2 * h) * rng}, 1, (Color){255, 190, 90, 210});
            }
        } else if (type == TT_LANCE) DrawLineEx((Vector2){px, py}, (Vector2){px + cosf(a) * rng, py + sinf(a) * rng}, 1, (Color){255, 80, 80, 210});
        else if (type == TT_GUST) {
            if (pv.s3 > 0) DrawCircleLines((int)px, (int)py, rng, (Color){255, 255, 255, 170});
            else {
                float h = pv.s1 * PI / 180;
                for (int s = -1; s <= 1; s += 2) DrawLineEx((Vector2){px, py}, (Vector2){px + cosf(a + s * h) * rng, py + sinf(a + s * h) * rng}, 1, (Color){255, 255, 255, 170});
            }
        } else if (type == TT_SINGULARITY) {
            float d = fminf(sqrtf(sq(lx - px) + sq(ly - py)), rng);
            DrawCircleLines((int)px, (int)py, rng, (Color){255, 255, 255, 60});
            DrawCircleLines((int)(px + cosf(a) * d), (int)(py + sinf(a) * d), pv.s2, (Color){190, 130, 255, 200});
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
    if (tool == TOOL_TURRET) m = need_aim(toolType) ? "click to place, then aim" : "click to place";
    else if (tool == TOOL_AIM) m = "click to aim";
    else if (tool == TOOL_WALL || tool == TOOL_WOOD || (tool == TOOL_ABIL && abSel == AB_ICEDAM)) m = wallStage ? "click the end point" : "click the start point";
    else if (tool == TOOL_ABIL) m = "click to cast";
    if (m) TS(m, mx + 10, my - 14, (Color){230, 240, 250, 220});
    if (tool == TOOL_NONE) {
        int wi = wall_at(lx, ly);
        if (wi >= 0 && G.walls[wi].dam) {
            Wall *w = &G.walls[wi];
            static const char *DN[3] = {"STONE DAM", "SANDBAG DIKE", "ICE DAM"};
            tip(UI_TEXT, DN[w->style % 3]);
            tip(w->hp < w->hpMax * 0.35f ? UI_BAD : UI_DIM, "Integrity %d%%", (int)ceilf(100 * w->hp / w->hpMax));
            if (G.L.endless && w->brk >= G.L.eDone) tip(UI_GOLD, "Gives way around surge %d", w->brk + 1);
            tip(UI_DIM, "When it breaks, the flood takes this shortcut.");
        } else if (wi >= 0 && G.walls[wi].type != SO_ICE) {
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
    int am = t->magMax > 0, fl = ST.field, fixed = t->type == TT_BASE;
    int w = 160, h = 80 + (am ? 10 : 0) + (fl ? 28 : 0) - (fixed ? 16 : 0), x = (int)sx + 12, y = (int)sy - h / 2;
    if (x + w > SW - 2) x = (int)sx - w - 12;
    if (y < MAPY + 2) y = MAPY + 2;
    if (y + h > BAR_Y - 2) y = BAR_Y - 2 - h;
    panel(x, y, w, h, (Color){20, 30, 48, 240});
    if (in(x, y, w, h)) uiUsed = 1;
    char b[64];
    snprintf(b, sizeof b, "%s", TT_NAME[t->type]);
    TS(b, x + 5, y + 4, TT_COL[t->type]);
    if (t->build) TS(TT_BUILD[t->type][t->build], x + 5 + TW(b) + 6, y + 4, UI_GOLD);
    if (fixed) TS("Built into the camp wall", x + 5, y + 13, UI_DIM);
    else {
        float k = clampf(t->hp / t->hpMax, 0, 1);
        R(x + 5, y + 16, w - 10, 4, UI_EDGE);
        R(x + 5, y + 16, (int)((w - 10) * k), 4, k > 0.5f ? UI_GOOD : k > 0.25f ? UI_GOLD : UI_BAD);
    }
    snprintf(b, sizeof b, "Drops: %s", fmtn(S->kills[selTurret]));
    TS(b, x + 5, y + 23, UI_TEXT);
    int yy = y + 33;
    if (am) {
        int bx = x + 76;
        if (t->rld > 0) {
            snprintf(b, sizeof b, "RELOAD %.1fs", t->rld);
            TS(b, x + 5, yy, UI_GOLD);
            if (x + 5 + TW(b) + 5 > bx) bx = x + 5 + TW(b) + 5;
            float q = 1 - clampf(t->rld / t->rldMax, 0, 1);
            R(bx, yy + 2, x + w - 5 - bx, 4, UI_EDGE);
            R(bx, yy + 2, (int)((x + w - 5 - bx) * q), 4, UI_GOLD);
        } else {
            snprintf(b, sizeof b, "AMMO %d/%d", (int)t->mag, (int)t->magMax);
            TS(b, x + 5, yy, UI_TEXT);
            if (x + 5 + TW(b) + 5 > bx) bx = x + 5 + TW(b) + 5;
            float q = clampf(t->mag / t->magMax, 0, 1);
            R(bx, yy + 2, x + w - 5 - bx, 4, UI_EDGE);
            R(bx, yy + 2, (int)((x + w - 5 - bx) * q), 4, (Color){230, 200, 110, 255});
        }
        yy += 10;
    }
    if (fl) {
        snprintf(b, sizeof b, "FIELD LV %d", t->flv);
        TS(b, x + 5, yy, t->flv ? field_col(t->flv, 0) : UI_DIM);
        for (int q = 0; q < 5; q++) {
            int px = x + w - 46 + q * 8;
            R(px, yy + 1, 6, 6, UI_EDGE);
            if (q < t->flv) { R(px + 1, yy + 2, 4, 2, field_col(t->flv, 0)); R(px + 1, yy + 4, 4, 2, field_col(t->flv, 1)); }
        }
        yy += 11;
        if (t->flv < 5) {
            double c = field_cost(t);
            int ok = field_avail() >= c;
            snprintf(b, sizeof b, "UPGRADE %s [U]", fmtn(c));
            if (button(x + 4, yy, w - 8, 14, b, ok, ok ? (Color){70, 54, 120, 255} : UI_PANEL2) || IsKeyPressed(KEY_U)) {
                if (!turret_field_up(selTurret)) { sfx_play(SFX_DENY); say("Not enough damage dealt yet"); }
            }
            if (in(x + 4, yy, w - 8, 14)) {
                tip(field_col(t->flv + 1, 0), "FIELD LV %d", t->flv + 1);
                tip(UI_TEXT, "+25%% damage  +12%% fire rate  +25%% HP");
                tip(UI_TEXT, "+5%% range  faster reload  new look");
                tip(UI_DIM, "Costs %s damage dealt. Lasts this level.", fmtn(c));
            }
        } else TS("MAXED OUT", x + w / 2 - TW("MAXED OUT") / 2, yy + 3, field_col(5, 0));
    }
    {
        static const char *MN[AIM_COUNT] = {"AIM", "FRONT", "LAST", "DEEP"};
        static const char *MD[AIM_COUNT] = {"Shoots only where you point it", "Water closest to your camp", "Water furthest from your camp", "Wherever the water is deepest"};
        int ty = y + h - (fixed ? 18 : 34), tw = (w - 8 - 6) / AIM_COUNT;
        for (int m = 0; m < AIM_COUNT; m++) {
            int ok = m == AIM_MANUAL || ST.autoAim, bx = x + 4 + m * (tw + 2);
            Color c = t->aimMode == m ? (Color){60, 96, 150, 255} : UI_PANEL2;
            if (button(bx, ty, tw, 14, MN[m], ok, c)) {
                if (m == AIM_MANUAL) { tool = TOOL_AIM; aimTurret = selTurret; return; }
                t->aimMode = m; t->retarget = 0; t->scanT = 0; t->tgtT = 9.f;
                SV.aimSel[t->type] = m + 1;
            }
            if (in(bx, ty, tw, 14)) {
                tip(UI_TEXT, m == AIM_MANUAL ? "MANUAL AIM" : MN[m]);
                tip(UI_DIM, "%s", MD[m]);
                if (!ok) tip(UI_GOLD, "Unlock AUTO AIM in the skill tree");
                else if (m == AIM_MANUAL) tip(UI_DIM, "Click, then click where to aim (A)");
                else tip(UI_DIM, "T cycles targeting");
            }
        }
    }
    int bw = 72;
    if (!fixed && (button(x + 4, y + h - 18, bw, 14, "MOVE", 1, UI_PANEL2) || IsKeyPressed(KEY_M))) {
        tool = TOOL_TURRET; toolType = t->type; toolBuild = t->build;
        carryHP = t->hp / t->hpMax;
        carryFlv = t->flv;
        carryMode = t->aimMode; carryAim = t->aim; carryMpx = t->mpx - t->x; carryMpy = t->mpy - t->y;
        turret_remove(selTurret, 1);
        selTurret = -1;
        return;
    }
    if (IsKeyPressed(KEY_A)) { tool = TOOL_AIM; aimTurret = selTurret; return; }
    if (IsKeyPressed(KEY_T)) {
        if (!ST.autoAim) { sfx_play(SFX_DENY); say("Unlock AUTO AIM in the skill tree"); }
        else {
            int m = t->aimMode % (AIM_COUNT - 1) + 1;
            t->aimMode = m; t->retarget = 0; t->scanT = 0; t->tgtT = 9.f;
            SV.aimSel[t->type] = m + 1;
            sfx_play(SFX_CLICK);
        }
    }
    int rx = x + 4 + bw + 2;
    if (!fixed && (button(rx, y + h - 18, x + w - 4 - rx, 14, "REMOVE", 1, (Color){90, 40, 44, 255}) || IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_X))) {
        turret_remove(selTurret, 1);
        selTurret = -1;
    }
}

static void cancel_tool(void) {
    tool = TOOL_NONE; wallStage = 0; aimTurret = -1;
    carryHP = -1; carryFlv = 0; carryMode = -1;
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
        if (need_aim(toolType)) { tool = TOOL_AIM; aimTurret = -1; pendX = lx; pendY = ly; return; }
        int id = turret_place(toolType, toolBuild, lx, ly, carryMode >= 0 ? carryAim : -PI / 2);
        if (id >= 0 && carryFlv > 0) { turret_set_flv(id, carryFlv); carryFlv = 0; }
        if (id >= 0 && carryHP >= 0) { G.tur[id].hp = G.tur[id].hpMax * carryHP; carryHP = -1; }
        if (id >= 0 && carryMode >= 0) {
            Turret *t = &G.tur[id];
            t->aimMode = carryMode; t->mpx = t->x + carryMpx; t->mpy = t->y + carryMpy;
            carryMode = -1;
        }
        if (id >= 0 && !(IsKeyDown(KEY_LEFT_SHIFT) && turret_avail(toolType) > 0)) tool = TOOL_NONE;
    } else if (tool == TOOL_AIM) {
        Turret *t = NULL;
        if (aimTurret >= 0) t = &G.tur[aimTurret];
        else {
            int id = turret_place(toolType, toolBuild, pendX, pendY, atan2f((float)(ly - pendY), (float)(lx - pendX)));
            if (id >= 0) {
                t = &G.tur[id];
                if (carryFlv > 0) { turret_set_flv(id, carryFlv); carryFlv = 0; }
                if (carryHP >= 0) { t->hp = t->hpMax * carryHP; carryHP = -1; }
                carryMode = -1;
            } else sfx_play(SFX_DENY);
        }
        if (t) {
            float a = atan2f(ly - t->y, lx - t->x), d = fminf(sqrtf(sq(lx - t->x) + sq(ly - t->y)), t->range);
            t->aim = a; t->ang = a; t->aimMode = AIM_MANUAL;
            t->mpx = t->x + cosf(a) * d; t->mpy = t->y + sinf(a) * d;
            if (t->type == TT_SINGULARITY) { t->tx = t->mpx; t->ty = t->mpy; }
            if (t->type == TT_HOWITZER) t->tgtT = 9.f;
            sfx_play(SFX_CLICK);
        }
        tool = TOOL_NONE; aimTurret = -1;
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

static void draw_results_endless(void) {
    LevelRun *L = &G.L;
    int w = 300, h = 196, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 140});
    panel(x, y, w, h, UI_PANEL);
    const char *ttl = L->campHP > 0 ? "RUN ENDED" : "CAMP FLOODED";
    TBIG(ttl, x + w / 2 - TWB(ttl, 20) / 2, y + 10, 20, L->campHP > 0 ? UI_GOLD : UI_BAD);
    char b[96];
    snprintf(b, sizeof b, "Surges survived   %d", L->eDone);
    TS(b, x + 20, y + 40, UI_TEXT);
    if (rwBest && L->eDone > 0) TS("NEW BEST!", x + 34 + TW(b), y + 40, UI_GOLD);
    else { char bb[24]; snprintf(bb, sizeof bb, "best %d", SV.endBest[curEnd]); TS(bb, x + 34 + TW(b), y + 40, UI_DIM); }
    snprintf(b, sizeof b, "Drops destroyed   %s", fmtn(S->killed));
    TS(b, x + 20, y + 52, UI_TEXT);
    snprintf(b, sizeof b, "Surge pay         %s", fmtn(L->ePay));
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
    if (rwSeal) { ico_cur(CUR_SEAL, x + 20, ry + 1); snprintf(b, sizeof b, "+%d seal  (surge milestone)", rwSeal); TS(b, x + 31, ry, UI_SEAL); ry += 12; }
    if (rwStar) { ico_cur(CUR_STAR, x + 20, ry + 1); TS("+1 star  (30 surges)", x + 31, ry, UI_GOLD); ry += 12; }
    if (rwMile) {
        ico_cur(CUR_STAR, x + 20, ry + 1);
        snprintf(b, sizeof b, "+%d star  (lifetime drops milestone)", rwMile);
        TS(b, x + 31, ry, UI_GOLD);
    }
    int by = y + h - 24;
    if (button(x + 10, by, 66, 16, "RETRY", 1, UI_PANEL2) || IsKeyPressed(KEY_R)) { enter_endless(curEnd); return; }
    if (button(x + 80, by, 70, 16, "SKILLS", 1, UI_PANEL2)) { scene = SC_TREE; return; }
    if (button(x + 154, by, 80, 16, "ENDLESS", 1, (Color){44, 80, 130, 255})) { scene = SC_LEVELS; levPage = (NLEVELS + 11) / 12; selEnd = -1; selLevel = -1; return; }
    uiUsed = 1;
}

static void draw_results(void) {
    uiBlock = 0;
    LevelRun *L = &G.L;
    if (L->endless) { draw_results_endless(); return; }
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
    if (L->won && nx < NLEVELS && button(x + 224, by, 66, 16, "NEXT", 1, (Color){40, 110, 70, 255})) { selLevel = nx; selMode = 0; levPage = nx / 12; scene = SC_LEVELS; return; }
    uiUsed = 1;
}

static void draw_pause(void) {
    uiBlock = 0;
    int w = 180, h = 150, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 120});
    panel(x, y, w, h, UI_PANEL);
    TC("PAUSED", x + w / 2, y + 8, UI_GOLD);
    if (button(x + 20, y + 24, w - 40, 18, "RESUME", 1, (Color){40, 110, 70, 255}) || esc_pressed()) pauseMenu = 0;
    else if (button(x + 20, y + 46, w - 40, 18, "RESTART", 1, UI_PANEL2)) enter_level(curLevel, curMode);
    else if (button(x + 20, y + 68, w - 40, 18, "HOW TO PLAY", 1, UI_PANEL2)) { helpOpen = 1; pauseMenu = 0; }
    else if (button(x + 20, y + 90, w - 40, 18, "SETTINGS", 1, UI_PANEL2)) settingsOpen = 1;
    else if (G.L.endless && button(x + 20, y + 112, w - 40, 18, "END RUN", 1, (Color){120, 90, 30, 255})) { G.L.finished = 1; G.L.won = 0; pauseMenu = 0; }
    else if (!G.L.endless && button(x + 20, y + 112, w - 40, 18, "QUIT LEVEL", 1, (Color){90, 40, 44, 255})) { scene = SC_LEVELS; selLevel = -1; pauseMenu = 0; }
    uiUsed = 1;
}

static void draw_help(void) {
    uiBlock = 0;
    int w = 404, h = 280, x = (SW - w) / 2, y = (SH - h) / 2;
    R(0, 0, SW, SH, (Color){0, 0, 0, 140});
    panel(x, y, w, h, UI_PANEL);
    TC("HOW TO HOLD THE LINE", x + w / 2, y + 8, UI_GOLD);
    static const char *L[] = {
        "The flood is real water: every speck of blue is a drop.",
        "It runs downhill to your camp. Don't let it in.",
        "",
        "1-9     pick a turret (press again to switch build)",
        "Click   place it, then click again to aim it",
        "F       reinforce a bank - click start, click end",
        "G       wood wall (unlock CARPENTRY) - start, end",
        "Z       remove a barricade / pick up a wood wall",
        "Q W E R abilities (unlocked in the skill tree)",
        "Space   start the flood / pause    Tab  game speed",
        "Wheel   zoom    right-drag / arrows  pan",
        "Right cancel  M move  X remove  A aim  T targeting",
        "U       field upgrade the selected turret (ON FIELD UPGRADES)",
        "",
        "Water eats the banks. Turrets on crumbling ground fall in,",
        "and turrets the flood swallows drown. Build a step back.",
        "Every drop destroyed earns scrap, even when you lose.",
        "Guns fire in bursts, then reload (the little yellow bar).",
        "Water gushes from the geysers - plan around them.",
    };
    for (int i = 0; i < (int)(sizeof L / sizeof L[0]); i++) TS(L[i], x + 14, y + 24 + i * 12, i < 2 || i > 13 ? UI_TEXT : (Color){180, 200, 230, 255});
    if (button(x + w / 2 - 40, y + h - 22, 80, 16, "GOT IT", 1, (Color){40, 110, 70, 255}) || IsKeyPressed(KEY_ENTER) || esc_pressed()) {
        helpOpen = 0;
        SV.seenTips = 1;
        save_write();
    }
    uiUsed = 1;
}

static void play_keys(void) {
    if (helpOpen || pauseMenu || settingsOpen || G.L.finished) return;
    for (int t = 0; t < TT_BASE; t++)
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
    if (esc_pressed()) {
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
    if (heldT > 0) heldT -= dt;
    if (L->endless && L->eBase != warnBase) {
        int d = L->eBase - warnBase;
        warned = d >= 32 ? 0 : warned >> d;
        warnBase = L->eBase;
    }
    if (L->endless && L->eDone > seenDone) {
        snprintf(heldMsg, sizeof heldMsg, "SURGE %d HELD   +%s SCRAP", L->eDone, fmtn(L->ePay - seenPay));
        seenDone = L->eDone; seenPay = L->ePay; heldT = 2.8f;
        sfx_play(SFX_BUY);
    }
    if (L->started && !L->finished)
        for (int i = 0; i < L->nsurges && i < 32; i++) {
            if (warned & (1u << i)) continue;
            if (L->t >= L->surges[i].t0 - 3.5f) { warned |= 1u << i; warnT = 3.4f; warnSurge = L->endless ? L->eBase + i : i; sfx_play(SFX_SURGE); }
            break;
        }
    if (L->finished && !resultsDone) { resultsDone = 1; grant_rewards(); tool = TOOL_NONE; selTurret = -1; music_stinger(L->won || (L->endless && L->campHP > 0)); }
    if (S->redraw) { S->redraw = 0; terrain_all(); }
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
    if (G.L.endless) snprintf(b, sizeof b, "SURGE %d", warnSurge + 1);
    else snprintf(b, sizeof b, "SURGE %d OF %d", warnSurge + 1, G.L.nsurges);
    TC(b, SW / 2, y + 33, CA(UI_GOLD, a));
}

static void draw_held(void) {
    float a = fminf(1, fminf(heldT / 0.4f, (2.8f - heldT) / 0.15f));
    if (a <= 0) return;
    int w = TW(heldMsg) + 20, x = (SW - w) / 2, y = MAPY + 24;
    R(x, y, w, 16, CA((Color){14, 30, 22, 220}, a));
    R(x, y, w, 1, CA(UI_GOOD, a));
    R(x, y + 15, w, 1, CA(UI_GOOD, a));
    TC(heldMsg, SW / 2, y + 4, CA(UI_GOOD, a));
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
        char m[96];
        int pl = (int)ceilf(PREP_MAX - L->prep);
        snprintf(m, sizeof m, "Place turrets, then START FLOOD (Space). It starts by itself in %d:%02d", pl / 60, pl % 60);
        int w = TW(m) + 12;
        panel(SW / 2 - w / 2, MAPY + 4, w, 14, (Color){20, 30, 48, 220});
        TC(m, SW / 2, MAPY + 7, UI_TEXT);
    }
    if (warnT > 0 && !L->finished) draw_flood_warning();
    else if (heldT > 0 && !L->finished) draw_held();

    if (paused && !pauseMenu && !L->finished) TC("PAUSED - Space to resume", SW / 2, MAPY + 6, UI_GOLD);
    if (L->finished) draw_results();
    else if (helpOpen) draw_help();
    else if (pauseMenu && !settingsOpen) draw_pause();
    if (settingsOpen) draw_settings();
    if (scene != SC_PLAY) return;
    if (!L->finished && !pauseMenu && !helpOpen && !settingsOpen) world_input();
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

static const char *CS_ARROW[13] = {
    "O.........", "OO........", "OWO.......", "OWWO......", "OWWWO.....", "OWWWWO....", "OWWWWWO...",
    "OWWWWWWO..", "OWWWWWWWO.", "OWWWOOOOOO", "OWWO......", "OWO.......", "OO........",
};
static const char *CS_HAND[14] = {
    "....OO........", "...OWWO.......", "...OWWO.......", "...OWWOOO.....", "...OWWOWWOO...", ".OOOWWOWWOWO..",
    "OWWOWWWWWWWWO.", "OWWWOWWWWWWWO.", ".OWWWWWWWWWWO.", "..OWWWWWWWWWO.", "...OWWWWWWWO..", "...OBBBBBBBO..",
    "....OBBBBBO...", "....OOOOOOO...",
};
static const char *CS_GRAB[11] = {
    "...OOOOOOO..", "..OWWOWWOWO.", ".OOWWOWWOWWO", "OWOWWWWWWWWO", "OWWWWWWWWWWO", "OWWWWWWWWWWO",
    ".OWWWWWWWWO.", ".OWWWWWWWWO.", "..OBBBBBBO..", "..OBBBBBBO..", "...OOOOOO...",
};
static int curState = -1;
static float curClickT, curCastT, curPopT, curTrX[8], curTrY[8], curTrT[8];
static int curCastAb, curTrN;
static Color curCastCol;

static void cur_spr(const char *const *spr, int rows, int x, int y, int water) {
    for (int yy = 0; yy < rows; yy++)
        for (int xx = 0; spr[yy][xx]; xx++)
            if (spr[yy][xx] != '.') R(x + xx + 1, y + yy + 1, 1, 1, (Color){0, 0, 0, 90});
    for (int yy = 0; yy < rows; yy++)
        for (int xx = 0; spr[yy][xx]; xx++) {
            char ch = spr[yy][xx];
            if (ch == '.') continue;
            Color c = ch == 'O' ? (Color){10, 12, 22, 255} : ch == 'B' ? (Color){70, 140, 220, 255} : (Color){236, 244, 255, 255};
            if (water && ch == 'W') {
                float wl = 7.2f + sinf(T * 3.1f + xx * 0.9f) * 0.7f;
                if (yy > wl) c = (Color){70, 140, 220, 255};
                else if (yy > wl - 1) c = (Color){150, 206, 250, 255};
            }
            R(x + xx, y + yy, 1, 1, c);
        }
}

static void cur_brackets(int x, int y, float r, float rot, Color c) {
    for (int k = 0; k < 4; k++) {
        float a = rot + k * PI / 2, ca = cosf(a), sa = sinf(a);
        float px = x + ca * r, py = y + sa * r;
        Vector2 p0 = {px - sa * 3, py + ca * 3}, p1 = {px, py}, p2 = {px + sa * 3, py - ca * 3};
        p0.x -= ca * 2; p0.y -= sa * 2; p2.x -= ca * 2; p2.y -= sa * 2;
        DrawLineEx((Vector2){p0.x + 1, p0.y + 1}, (Vector2){p1.x + 1, p1.y + 1}, 2, (Color){0, 0, 0, 120});
        DrawLineEx((Vector2){p1.x + 1, p1.y + 1}, (Vector2){p2.x + 1, p2.y + 1}, 2, (Color){0, 0, 0, 120});
        DrawLineEx(p0, p1, 1, c);
        DrawLineEx(p1, p2, 1, c);
    }
}

static void draw_cursor(float dt) {
    if (mx < 0 || my < 0 || mx >= SW || my >= SH) return;
    static const Color ABC[4] = {{255, 150, 60, 255}, {150, 226, 255, 255}, {255, 240, 140, 255}, {110, 180, 255, 255}};
    int inMap = scene == SC_PLAY && my >= MAPY && my < BAR_Y;
    int st = 0;
    if (scene == SC_PLAY && !G.L.finished && !pauseMenu) {
        if (tool == TOOL_ABIL) st = 5;
        else if (tool == TOOL_TURRET && carryHP >= 0) st = 2;
        else if (tool == TOOL_TURRET) st = 3;
        else if (tool == TOOL_AIM) st = 4;
        else if (tool == TOOL_WALL || tool == TOOL_WOOD) st = 6;
    }
    if (!st && (curHov || (scene == SC_PLAY && tool == TOOL_NONE && inMap && !G.L.finished && !pauseMenu && turret_at(lastWX, lastWY) >= 0))) st = 1;
    if (st != curState) { if (st == 1 || st == 2) curPopT = 0.22f; curState = st; }
    int press = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    if (press) curClickT = 0.35f;
    if (press && st == 5 && inMap && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { curCastT = 0.45f; curCastAb = abSel; curCastCol = ABC[abSel & 3]; }
    if (curCastT > 0) {
        float k = curCastT / 0.45f, r = 4 + (1 - k) * 22;
        DrawCircleLines(mx, my, r, CA(curCastCol, k));
        DrawCircleLines(mx, my, r * 0.6f, CA(curCastCol, k * 0.6f));
        for (int i = 0; i < 8; i++) {
            float a = i * PI / 4 + 0.3f;
            DrawLineEx((Vector2){mx + cosf(a) * r * 0.7f, my + sinf(a) * r * 0.7f}, (Vector2){mx + cosf(a) * r, my + sinf(a) * r}, 1, CA(curCastCol, k));
        }
        curCastT -= dt;
    }
    if (curClickT > 0) {
        float k = curClickT / 0.35f;
        DrawCircleLines(mx, my, 2.f + (1.f - k) * 8.f, (Color){150, 206, 250, (unsigned char)(200 * k)});
        if (k < 0.7f) DrawCircleLines(mx, my, 1.f + (0.7f - k) * 8.f, (Color){236, 244, 255, (unsigned char)(160 * k)});
        curClickT -= dt;
    }
    int down = curClickT > 0.27f ? 1 : 0;
    if (st == 2) {
        float mvx = GetMouseDelta().x, mvy = GetMouseDelta().y;
        if (fabsf(mvx) + fabsf(mvy) > 2.f && curTrN < 8) { curTrX[curTrN] = (float)mx; curTrY[curTrN] = (float)my; curTrT[curTrN] = 0.4f; curTrN++; }
    }
    for (int i = 0; i < curTrN; i++) {
        curTrT[i] -= dt;
        if (curTrT[i] <= 0) { curTrX[i] = curTrX[curTrN - 1]; curTrY[i] = curTrY[curTrN - 1]; curTrT[i] = curTrT[curTrN - 1]; curTrN--; i--; continue; }
        R((int)curTrX[i], (int)(curTrY[i] + (0.4f - curTrT[i]) * 10), 1, 2, (Color){110, 180, 250, (unsigned char)(curTrT[i] / 0.4f * 220)});
    }
    if (curPopT > 0) {
        float k = curPopT / 0.22f, r = 6 + (1 - k) * 5;
        for (int i = 0; i < 4; i++) {
            float a = i * PI / 2 + PI / 4;
            R(mx + (int)(cosf(a) * r), my + (int)(sinf(a) * r), 1, 1, (Color){236, 244, 255, (unsigned char)(255 * k)});
        }
        curPopT -= dt;
    }
    switch (st) {
    case 1: {
        int bob = (int)lroundf(sinf(T * 7.f) * 1.f);
        cur_spr(CS_HAND, 14, mx - 4 + down, my + bob + down, 0);
        break;
    }
    case 2: {
        int sway = (int)lroundf(sinf(T * 5.f) * 1.f);
        cur_spr(CS_GRAB, 11, mx - 6 + sway, my - 5 + down, 0);
        break;
    }
    case 4: {
        float rot = T * 1.5f;
        DrawCircleLines(mx + 1, my + 1, 5, (Color){0, 0, 0, 110});
        DrawCircleLines(mx, my, 5, (Color){236, 244, 255, 230});
        for (int k = 0; k < 4; k++) {
            float a = rot + k * PI / 2;
            DrawLineEx((Vector2){mx + cosf(a) * 6.5f, my + sinf(a) * 6.5f}, (Vector2){mx + cosf(a) * 9.f, my + sinf(a) * 9.f}, 1, (Color){150, 206, 250, 255});
        }
        R(mx, my, 1, 1, (Color){255, 255, 255, 255});
        break;
    }
    case 5: {
        Color c = ABC[abSel & 3];
        float pulse = 0.5f + 0.5f * sinf(T * 6.f);
        cur_brackets(mx, my, 7.f + pulse * 1.5f - down, T * 1.2f, c);
        DrawCircleLines(mx, my, 2.5f + pulse, CA(c, 0.6f));
        R(mx, my, 1, 1, (Color){255, 255, 255, 255});
        break;
    }
    default:
        cur_spr(CS_ARROW, 13, mx + down, my + down, 1);
        if (st == 3 || st == 6) {
            Color bc = st == 3 ? (Color){90, 210, 120, 255} : (Color){214, 150, 80, 255};
            float pulse = 0.5f + 0.5f * sinf(T * 6.f);
            int bx = mx + 8 + down, by = my + 10 + down;
            R(bx - 1, by - 3, 7, 7, (Color){10, 12, 22, 255});
            R(bx, by - 2, 5, 5, LIT(bc, (int)(pulse * 30)));
            if (st == 3) { R(bx + 2, by - 1, 1, 3, (Color){236, 244, 255, 255}); R(bx + 1, by, 3, 1, (Color){236, 244, 255, 255}); }
            else { R(bx, by, 5, 1, (Color){10, 12, 22, 200}); R(bx + 2, by - 2, 1, 2, (Color){10, 12, 22, 200}); R(bx + 1, by + 1, 1, 2, (Color){10, 12, 22, 200}); R(bx + 3, by + 1, 1, 2, (Color){10, 12, 22, 200}); }
        }
        break;
    }
}

static void frame_draw(float dt) {
    uiUsed = 0;
    curHov = 0;
    escUsed = 0;
    if (scene == SC_TITLE) title_update(dt);
    else if (scene == SC_PLAY) play_update(dt);
    else g_sfxMute = 0;
    pv_frame(dt);
    BeginTextureMode(screenRT);
    ClearBackground(UI_BG);
    if (scene == SC_TITLE) scene_title(dt);
    else if (scene == SC_LEVELS) scene_levels();
    else if (scene == SC_TREE) scene_tree();
    else if (scene == SC_SAVES) scene_saves();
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
    draw_cursor(dt);
    EndTextureMode();
}

static void run_sim(float secs) {
    int n = (int)(secs * 60);
    for (int i = 0; i < n && !G.L.finished; i++) game_update(1 / 60.f);
}

static int place_near(int type, int x, int y, float ang) {
    for (int r = 0; r < 16; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (abs(dx) != r && abs(dy) != r) continue;
                if (turret_can_place(type, x + dx, y + dy)) return turret_place(type, 0, x + dx, y + dy, ang);
            }
    return -1;
}

static void profile(int p);
static void shots_new(void) {
    SV.dev = 1;
    if (getenv("SHOTS_SPRAY")) goto spray_shots;
    SV.cur[0] = 4000; SV.cur[1] = 8; SV.cur[2] = 5;
    mx = my = -100;
    for (int k = 0; k < 30; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("50_title");
    scene = SC_LEVELS; selLevel = -1; levPage = 1;
    frame_draw(0); shot("51_levels_p2");
    selLevel = 19; selMode = 1;
    frame_draw(0); shot("52_canals_modal");
    selLevel = -1; levPage = 0;
    SV.dev = 0;
    for (int l = 0; l < NLEVELS; l++) SV.clr[l][0] = l < 11;
    SV.endBest[0] = 27; SV.endMs[0] = 3; SV.endBest[1] = 12; SV.endMs[1] = 1; SV.endBest[3] = 4;
    scene = SC_LEVELS; levPage = (NLEVELS + 11) / 12; selEnd = -1;
    frame_draw(0); shot("53_endless_page");
    save_write();
    scene = SC_SAVES;
    frame_draw(0); shot("53b_saves");
    scene = SC_LEVELS;
    selEnd = 0;
    frame_draw(0); shot("54_endless_modal");
    selEnd = -1;
    SV.dev = 1;
    profile(4);
    enter_endless(0);
    helpOpen = 0;
    {
        int types[] = {TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_LANCE, TT_REPEATER};
        rng_seed(5);
        auto_place(types, 6);
    }
    G.L.started = 1;
    while (G.L.eDone < 2 && !G.L.finished) game_update(1 / 60.f);
    for (int k = 0; k < 20; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
    terrain_update();
    paused = 1; frame_draw(0); paused = 0;
    shot("55_endless_held");
    run_sim(G.L.surges[0].t0 - G.L.t - 2.f);
    for (int k = 0; k < 12; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
    paused = 1; frame_draw(0); paused = 0;
    shot("56_endless_warning");
    pauseMenu = 1; frame_draw(0); shot("57_endless_pause");
    pauseMenu = 0;
    G.L.finished = 1; G.L.won = 0;
    resultsDone = 0;
    for (int k = 0; k < 3; k++) frame_draw(1 / 60.f);
    shot("58_endless_results");
    spray_shots:
    for (int v = 0; v < 2; v++) {
        profile(4);
        enter_level(0, 0);
        helpOpen = 0;
        rng_seed(71 + v);
        place_near(v ? TT_CRYO : TT_SCORCHER, 172, 148, -PI / 2);
        place_near(v ? TT_CRYO : TT_SCORCHER, 262, 128, -PI / 2);
        G.L.started = 1;
        run_sim(G.L.surges[0].t0 + 12.f);
        int f = -1, streak[MAXTUR] = {0};
        for (int guard = 0; guard < 3600 && f < 0; guard++) {
            T += 1 / 60.f; frameNo++; game_update(1 / 60.f);
            for (int i = 0; i < G.ntur; i++) {
                streak[i] = G.tur[i].alive && G.tur[i].firing ? streak[i] + 1 : 0;
                if (streak[i] >= 14) { f = i; break; }
            }
        }
        if (f >= 0) { camZ = 3; camX = G.tur[f].x + cosf(G.tur[f].ang) * 20; camY = G.tur[f].y + sinf(G.tur[f].ang) * 20; cam_clamp(); }
        paused = 1; frame_draw(0); paused = 0;
        shot(v ? "60_cryo_spray" : "60_scorcher_spray");
        camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    }
    if (getenv("SHOTS_SPRAY")) return;
    for (int l = 12; l < NLEVELS; l++) {
        profile(4);
        enter_level(l, 0);
        helpOpen = 0;
        int types[] = {TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_HOWITZER, TT_SCORCHER, TT_LANCE, TT_REPEATER, TT_ARC, TT_CRYO};
        rng_seed(9 + l);
        auto_place(types, 10);
        G.L.started = 1;
        run_sim(G.L.surges[2].t0 + 12.f);
        terrain_update();
        paused = 1; frame_draw(0); paused = 0;
        char nm[32];
        snprintf(nm, sizeof nm, "59_level_%02d", l + 1);
        shot(nm);
    }
}

static void shots_dams(void) {
    SV.dev = 1;
    mx = my = -100;
    static const int EI[4] = {0, 2, 3, 5};
    for (int q = 0; q < 4; q++) {
        profile(3);
        enter_endless(EI[q]);
        helpOpen = 0;
        int types[] = {TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_LANCE, TT_REPEATER, TT_HOWITZER, TT_SCORCHER};
        rng_seed(31 + q);
        auto_place(types, 8);
        G.L.started = 1;
        while (G.L.eDone < 2 && !G.L.finished) game_update(1 / 60.f);
        for (int k = 0; k < 8; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
        paused = 1; frame_draw(0); paused = 0;
        char nm[40];
        snprintf(nm, sizeof nm, "61_end%d_a", q);
        shot(nm);
        int b0 = G.damBroke;
        for (int g = 0; g < 60 * 600 && G.damBroke == b0 && !G.L.finished; g++) game_update(1 / 60.f);
        run_sim(1.5f);
        for (int k = 0; k < 8; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
        paused = 1; frame_draw(0); paused = 0;
        snprintf(nm, sizeof nm, "61_end%d_b", q);
        shot(nm);
        run_sim(12.f);
        for (int k = 0; k < 8; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
        paused = 1; frame_draw(0); paused = 0;
        snprintf(nm, sizeof nm, "61_end%d_c", q);
        shot(nm);
    }
}

static void set_rank(const char *k, int r);
static void shots_aim(void) {
    SV.dev = 1;
    profile(2);
    set_rank("aim", 0);
    stats_compute();
    enter_level(0, 0);
    helpOpen = 0;
    G.L.started = 1;
    run_sim(G.L.surges[0].t0 + 8.f);
    int id = place_near(TT_REPEATER, 300, 150, PI / 2);
    int id2 = place_near(TT_HOWITZER, 210, 150, 0.6f);
    run_sim(3.f);
    selTurret = id;
    mx = -100; my = -100;
    for (int k = 0; k < 4; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
    paused = 1; frame_draw(0); paused = 0;
    shot("64_panel_manual");
    selTurret = id2;
    paused = 1; frame_draw(0); paused = 0;
    shot("64b_howitzer_manual");
    set_rank("aim", 1);
    stats_compute();
    G.tur[id].aimMode = AIM_FRONT;
    selTurret = id;
    paused = 1; frame_draw(0); paused = 0;
    shot("65_panel_auto");
    selTurret = -1;
    tool = TOOL_AIM; aimTurret = id;
    mx = 360; my = MAPY + 120;
    for (int k = 0; k < 3; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
    paused = 1; frame_draw(0); paused = 0;
    shot("66_aim_preview");
    tool = TOOL_NONE; aimTurret = -1;
    profile(5);
    for (int b = 0; b < 3; b += 2) {
        tool = TOOL_TURRET; toolType = TT_CRYO; toolBuild = b;
        mx = 400; my = MAPY + 230;
        for (int k = 0; k < 3; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
        paused = 1; frame_draw(0); paused = 0;
        shot(b ? "67_cryo_jet_range" : "67_cryo_base_range");
    }
    tool = TOOL_NONE;
    mx = my = -100;
}

static void shots_ui(void) {
    SV.dev = 1;
    profile(4);
    enter_level(19, 0);
    helpOpen = 0;
    tool = TOOL_TURRET; toolType = TT_REPEATER; toolBuild = 0;
    G.L.prep = 25.f;
    mx = 40; my = MAPY + 60;
    for (int k = 0; k < 6; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
    shot("62_prep_ring");
    tool = TOOL_NONE;
    profile(3);
    enter_endless(0);
    helpOpen = 0;
    int types[] = {TT_SCORCHER, TT_REPEATER, TT_REPEATER, TT_ARC, TT_LANCE, TT_REPEATER, TT_HOWITZER, TT_SCORCHER};
    rng_seed(31);
    auto_place(types, 8);
    G.L.started = 1;
    while (G.L.eDone < 5 && !G.L.finished) game_update(1 / 60.f);
    mx = 420; my = MAPY + 104;
    for (int k = 0; k < 6; k++) { T += 1 / 60.f; frame_draw(1 / 60.f); }
    paused = 1; frame_draw(0); paused = 0;
    shot("63_dam_tooltip");
    mx = my = -100;
}

static void shots_pv(void) {
    SV.dev = 1;
    profile(4);
    enter_level(0, 0);
    helpOpen = 0;
    Image grid = GenImageColor(PVW * 3 + 8, PVH * 3 + 8, BLACK);
    for (int t = 0; t < TT_BASE; t++) {
        for (int k = 0; k < 220; k++) { pvReqT = t; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
        Image im = LoadImageFromTexture(pvRT.texture);
        ImageFlipVertical(&im);
        ImageDraw(&grid, im, (Rectangle){0, 0, PVW, PVH}, (Rectangle){(float)((t % 3) * (PVW + 4)), (float)((t / 3) * (PVH + 4)), PVW, PVH}, WHITE);
        UnloadImage(im);
    }
    char pth[400];
    snprintf(pth, sizeof pth, "%s/70_previews.png", shotDir);
    ImageResizeNN(&grid, grid.width * 3, grid.height * 3);
    ExportImage(grid, pth);
    UnloadImage(grid);
    pvReqT = -1;
}

static void shots_base(void) {
    SV.dev = 1;
    profile(4);
    set_rank("bas_unl", 1); set_rank("bas_cnt", 2); set_rank("bas_dmg", 4); set_rank("bas_rate", 3);
    stats_compute(); spr_refresh();
    int lvs[2] = {0, 9};
    for (int q = 0; q < 2; q++) {
        enter_level(lvs[q], 0);
        helpOpen = 0;
        mx = my = -100;
        G.L.started = 1;
        run_sim(G.L.surges[0].t0 - G.L.t + (q ? 30.f : 22.f));
        for (int k = 0; k < 8; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
        for (int k = 0; k < G.L.ncamps; k++) {
            camZ = 4; camX = G.L.camps[k].x; camY = G.L.camps[k].y - 6; cam_clamp();
            paused = 1; frame_draw(0); paused = 0;
            char nm[40]; snprintf(nm, sizeof nm, "80_base_l%d_c%d", lvs[q], k); shot(nm);
        }
        camZ = 2; camX = G.L.camps[0].x - 40; camY = G.L.camps[0].y - 20; cam_clamp();
        paused = 1; frame_draw(0); paused = 0;
        { char nm[40]; snprintf(nm, sizeof nm, "81_base_wide_l%d", lvs[q]); shot(nm); }
        camZ = 1; camX = MW / 2.f; camY = MH / 2.f; cam_clamp();
        paused = 1; frame_draw(0); paused = 0;
        { char nm[40]; snprintf(nm, sizeof nm, "81b_base_z1_l%d", lvs[q]); shot(nm); }
        if (q == 0) {
            for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive && G.tur[i].type == TT_BASE) { selTurret = i; break; }
            camZ = 2; camX = G.L.camps[0].x - 60; camY = G.L.camps[0].y - 20; cam_clamp();
            paused = 1; frame_draw(0); paused = 0;
            shot("82_base_panel");
            selTurret = -1;
        }
        int nb = 0; double kills = 0;
        for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive && G.tur[i].type == TT_BASE) { nb++; kills += S->kills[i]; }
        printf("level %d: base towers %d kills %.0f camp %.0f/%.0f\n", lvs[q], nb, kills, G.L.campHP, G.L.campHPMax);
    }
    scene = SC_TREE;
    treeX = 220; treeY = -250;
    int bi = -1;
    for (int i = 0; i < NNODES; i++) if (!strcmp(NODES[i].key, "bas_unl")) bi = i;
    int sx, sy;
    node_screen(bi, &sx, &sy);
    mx = sx; my = sy;
    for (int k = 0; k < 240; k++) { pvReqT = TT_BASE; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0); shot("83_tree_base");
    mx = my = -100;
    frame_draw(0); shot("84_tree_base_nohover");
    NODES[bi].rank = 0;
    for (int i = 0; i < NNODES; i++) if (!strncmp(NODES[i].key, "bas_", 4)) NODES[i].rank = 0;
    stats_compute();
    frame_draw(0); shot("85_tree_base_locked");
    scene = SC_PLAY;
}

static double now_s(void);
static void shots_demo(void) {
    scene = SC_TITLE;
    demo_start();
    char nm[48];
    double worst = 0;
    int wf = -1;
    for (int f = 0; f < 60 * 75; f++) {
        T += 1 / 60.f; frameNo++;
        int st = demoState, ld = demoLoad;
        double a = now_s();
        frame_draw(1 / 60.f);
        double e = now_s() - a;
        if (f < 8) printf("  f%d state %d load %d: %.1fms\n", f, st, ld, e * 1000);
        if (f > 8 && e > worst) { worst = e; wf = f; }
        if (f == 30 || f == 60 * 20 || f == 60 * 74) { snprintf(nm, sizeof nm, "90_title_f%d", f); shot(nm); }
    }
    printf("run worst frame %.1fms at %d | placed %d surge %d np %d\n", worst * 1000, wf, demoPlaced, G.L.eDone, S->np);
    Stats keep = ST;
    ST = demoST;
    for (int k = 0; k < 60 * 330 && !G.L.finished; k++) { game_update(1 / 60.f); demo_bot(1 / 60.f); }
    ST = keep;
    for (int f = 0; f < 3; f++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("91_title_built");
    printf("built: placed %d surge %d buys %d casts %d np %d\n", demoPlaced, G.L.eDone, demoBuys, demoCasts, S->np);
    S->campDmg += 1e12;
    worst = 0;
    for (int f = 0; f < 60 * 6; f++) {
        T += 1 / 60.f; frameNo++;
        int st = demoState, ld = demoLoad;
        double a = now_s();
        frame_draw(1 / 60.f);
        double e = now_s() - a;
        if (st == DS_LOAD || e > 0.03) printf("  f%d state %d load %d: %.1fms\n", f, st, ld, e * 1000);
        if (e > worst) { worst = e; wf = f; }
        if (f == 45 || f == 140 || f == 300) { snprintf(nm, sizeof nm, "92_trans_f%d", f); shot(nm); }
    }
    printf("transition worst frame %.1fms at %d, state %d map %d\n", worst * 1000, wf, demoState, DEMO_MAPS[demoRot]);
}

static void shots_gey(void) {
    static const int LV[3] = {0, 5, 11};
    static const float FR[3] = {0.5f, 0.5f, 0.5f};
    for (int q = 0; q < 3; q++) {
        enter_level(LV[q], 0);
        helpOpen = 0;
        int last = G.L.nsurges - 1;
        for (int pass = 0; pass < 2; pass++) {
            int si = pass ? last : 0;
            enter_level(LV[q], 0);
            helpOpen = 0;
            G.L.started = 1;
            run_sim(G.L.surges[si].t0 + G.L.surges[si].dur * FR[q]);
            for (int k = 0; k < 4; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
            camZ = 3; camX = G.L.src[0].x + G.L.src[0].dx * 30; camY = G.L.src[0].y + G.L.src[0].dy * 30 - 10; cam_clamp();
            paused = 1; frame_draw(0); paused = 0;
            char nm[48];
            snprintf(nm, sizeof nm, "95_gey_l%d_s%d", LV[q], si + 1);
            shot(nm);
            printf("%s flow %.0f/s gush %.2f\n", nm, G.L.srcFlow[0], clampf(sqrtf(G.L.srcFlow[0] / GUSH_REF), 0, 1.4f));
        }
    }
}

static void shots_quick(void) {
    scene = SC_TITLE;
    demo_start();
    for (int f = 0; f < 240; f++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("q1_title");
    scene = SC_PLAY;
    enter_level(0, 0);
    helpOpen = 0;
    G.L.started = 1;
    run_sim(28);
    for (int f = 0; f < 3; f++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("q2_level");
    printf("quick shots done\n");
}

static void shots_site(void) {
    mx = my = -100;
    scene = SC_TITLE;
    demo_start();
    for (int f = 0; f < 200; f++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    Stats keep = ST;
    ST = demoST;
    for (int k = 0; k < 60 * 320 && !G.L.finished; k++) { game_update(1 / 60.f); demo_bot(1 / 60.f); }
    ST = keep;
    for (int f = 0; f < 3; f++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("s1_title");
    profile(4);
    spr_refresh();
    enter_level(10, 0);
    helpOpen = 0;
    int types[] = {TT_REPEATER, TT_SCORCHER, TT_ARC, TT_REPEATER, TT_HOWITZER, TT_LANCE, TT_SCORCHER, TT_CRYO, TT_ARC, TT_GUST,
                   TT_REPEATER, TT_SINGULARITY, TT_SEED, TT_HOWITZER, TT_SCORCHER, TT_ARC, TT_REPEATER, TT_CRYO, TT_LANCE, TT_REPEATER};
    auto_place(types, 20);
    G.L.started = 1;
    run_sim(G.L.surges[2].t0 + G.L.surges[2].dur * 0.55f - G.L.t);
    for (int k = 0; k < 4; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    frame_draw(0);
    shot("s2_battle");
    int bt = 0;
    for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive && G.tur[i].type != TT_BASE && S->kills[i] > S->kills[bt]) bt = i;
    camZ = 2; camX = G.tur[bt].x; camY = G.tur[bt].y; cam_clamp();
    frame_draw(0);
    shot("s3_close");
    scene = SC_TREE;
    frame_draw(0);
    shot("s4_tree");
    printf("site shots done\n");
}

static void shots_run(void) {
    if (getenv("SHOTS_SITE")) { shots_site(); return; }
    if (getenv("SHOTS_QUICK")) { shots_quick(); return; }
    if (getenv("SHOTS_GEY")) { shots_gey(); return; }
    if (getenv("SHOTS_DEMO")) { shots_demo(); return; }
    if (getenv("SHOTS_BASE")) { shots_base(); return; }
    if (getenv("SHOTS_PV")) { shots_pv(); return; }
    if (getenv("SHOTS_UI")) { shots_ui(); return; }
    if (getenv("SHOTS_AIM")) { shots_aim(); return; }
    if (getenv("SHOTS_NEW")) { shots_new(); return; }
    if (getenv("SHOTS_DAMS")) { shots_dams(); return; }
    SV.dev = 1;
    SV.cur[0] = 4000; SV.cur[1] = 8; SV.cur[2] = 5;
    for (int k = 0; k < 30; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("01_title");
    scene = SC_LEVELS; selLevel = -1;
    frame_draw(0); shot("02_levels");
    selLevel = 2; selMode = 1;
    frame_draw(0); shot("03_modal");
    selLevel = -1;
    SV.dev = 1; levPage = 1;
    frame_draw(0); shot("02b_levels_page2");
    levPage = 0;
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
        {5, 0, 50, {TT_REPEATER, TT_REPEATER, TT_SCORCHER, TT_GUST}, 4, "18_dam_walls", 2, 330, 120},
        {12, 0, 40, {TT_REPEATER, TT_REPEATER, TT_SCORCHER, TT_LANCE}, 4, "19_switchbacks", 1, 0, 0},
        {16, 0, 45, {TT_SCORCHER, TT_REPEATER, TT_HOWITZER, TT_ARC}, 4, "20_caldera", 1, 0, 0},
        {17, 0, 45, {TT_SCORCHER, TT_REPEATER, TT_GUST, TT_HOWITZER, TT_LANCE}, 5, "21_floodgate", 1, 0, 0},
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
    for (int t = 0; t < TT_BASE; t++)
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
    for (int t = 0; t < TT_BASE; t++)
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
    enter_level(0, 0);
    helpOpen = 0;
    camZ = 3; camX = G.L.src[0].x + 30; camY = G.L.src[0].y; cam_clamp();
    for (int k = 0; k < 20; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("22_geyser_prep");
    G.L.started = 1;
    run_sim(G.L.surges[0].t0 + G.L.surges[0].dur * 0.5f);
    for (int k = 0; k < 3; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
    paused = 1; frame_draw(0); paused = 0;
    shot("23_geyser_gush");
    run_sim(G.L.surges[0].dur * 0.5f + 2.5f);
    T = (300.f + 0.06f) / 0.45f;
    paused = 1; frame_draw(0); paused = 0;
    shot("23b_geyser_spit");
    T = (300.f + 0.14f) / 0.45f;
    paused = 1; frame_draw(0); paused = 0;
    shot("23c_geyser_spit2");
    enter_level(0, 0);
    helpOpen = 0;
    ST.field = 1;
    for (int t = 0; t < TT_BASE; t++)
        for (int lv = 0; lv <= 5; lv++) {
            int id = place_near(t, 440 + lv * 24, 140 + t * 19, 0.f);
            if (id < 0) continue;
            G.tur[id].ang = G.tur[id].aim = 0.f; G.tur[id].warm = 0;
            if (lv) turret_set_flv(id, lv);
        }
    camZ = 2; camX = 500; camY = 234; cam_clamp();
    for (int k = 0; k < 30; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    paused = 1; frame_draw(0); paused = 0;
    shot("24_field_levels");
    enter_level(0, 0);
    helpOpen = 0;
    {
        int ids[4], ty[4] = {TT_REPEATER, TT_LANCE, TT_HOWITZER, TT_ARC};
        float fl[4] = {0.04f, 0.07f, 0.1f, 0.06f};
        for (int q = 0; q < 4; q++) {
            ids[q] = place_near(ty[q], 470 + q * 28, 232, -0.4f);
            if (ids[q] >= 0) { G.tur[ids[q]].ang = G.tur[ids[q]].aim = -0.4f; G.tur[ids[q]].warm = 0; G.tur[ids[q]].flashT = fl[q]; }
        }
        if (ids[2] >= 0) {
            Shell *sh = &G.sh[G.nsh++];
            Turret *t = &G.tur[ids[2]];
            sh->sx = t->x; sh->sy = t->y; sh->tx = t->x + 40; sh->ty = t->y - 30; sh->t = 0.35f; sh->T = 0.8f; sh->rad = 7; sh->dmg = 1; sh->src = ids[2]; sh->cluster = 0;
        }
        if (ids[0] >= 0) { selTurret = ids[0]; G.tur[ids[0]].rld = 1.3f; G.tur[ids[0]].mag = 0; ST.field = 1; S->dealt = 5000; }
        camZ = 3; camX = 520; camY = 228; cam_clamp();
        paused = 1; frame_draw(0); paused = 0;
        shot("25_muzzle_reload");
        selTurret = -1;
    }
    enter_level(2, 0);
    helpOpen = 0;
    {
        int gt[3] = {TT_GUST, TT_GUST, TT_GUST};
        auto_place(gt, 3);
        G.L.started = 1;
        run_sim(G.L.surges[0].t0 + 12.f);
        int g = -1;
        for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive && G.tur[i].type == TT_GUST) { g = i; break; }
        if (g >= 0) { camZ = 3; camX = G.tur[g].x + cosf(G.tur[g].aim) * 22; camY = G.tur[g].y + sinf(G.tur[g].aim) * 22; cam_clamp(); }
        for (int k = 0; k < 4; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        paused = 1; frame_draw(0); paused = 0;
        shot("26_gust");
    }
    enter_level(0, 0);
    helpOpen = 0;
    camZ = 1; cam_clamp();
    mx = card_x(TT_ARC) + 12; my = BAR_Y + 12;
    for (int k = 0; k < 150; k++) { pvReqT = TT_ARC; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0);
    shot("27_card_preview_arc");
    mx = card_x(TT_HOWITZER) + 12;
    for (int k = 0; k < 150; k++) { pvReqT = TT_HOWITZER; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0);
    shot("28_card_preview_howitzer");
    mx = card_x(TT_REPEATER) + 12;
    for (int k = 0; k < 150; k++) { pvReqT = TT_REPEATER; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0);
    shot("28b_card_preview_repeater");
    scene = SC_TREE;
    for (int i = 0; i < NNODES; i++)
        if (!strcmp(NODES[i].key, "lan_dmg")) {
            int sx, sy;
            treeX = -200; treeY = -60;
            node_screen(i, &sx, &sy);
            mx = sx; my = sy;
        }
    for (int k = 0; k < 120; k++) { pvReqT = TT_LANCE; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0);
    shot("29_tree_preview");
    scene = SC_PLAY;
    mx = -100; my = -100;
    g_playSecs = 5 * 3600 + 17 * 60;
    settingsOpen = 1;
    frame_draw(0);
    shot("34_settings");
    settingsOpen = 0;
    enter_level(LV_NILE, 0);
    helpOpen = 0;
    camZ = 1; camX = MW / 2.f; camY = MH / 2.f;
    for (int k = 0; k < 10; k++) { T += 1 / 60.f; frameNo++; frame_draw(1 / 60.f); }
    shot("32_nile_prep");
    G.L.started = 1;
    run_sim(G.L.surges[2].t0 + G.L.surges[2].dur);
    paused = 1; frame_draw(0); paused = 0;
    shot("33_nile_flood");
    printf("nile: alive %d absorbed %.0f camp %.0f/%.0f collapses %d t %.0f\n", S->np, S->absorbed, G.L.campHP, G.L.campHPMax, S->collapses, G.L.t);
    enter_level(2, 0);
    helpOpen = 0;
    G.L.started = 1;
    run_sim(G.L.surges[1].t0 + G.L.surges[1].dur * 0.5f);
    {
        int e0 = G.osEvents, guard = 0;
        while (G.osEvents == e0 && guard++ < 600) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        for (int k = 0; k < 5; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        camZ = 3; camX = G.osX; camY = G.osY; cam_clamp();
        paused = 1; frame_draw(0); paused = 0;
        shot("31_oversplash");
        printf("oversplash shot at %.0f,%.0f events %d\n", G.osX, G.osY, G.osEvents);
    }
    enter_level(0, 0);
    helpOpen = 0;
    G.L.started = 1;
    run_sim(G.L.surges[0].t0 + 9.f);
    {
        float bx = 262, by = 112;
        int hid = place_near(TT_HOWITZER, 262, 82, 0);
        if (G.nsh < MAXSHELL) {
            Shell *sh = &G.sh[G.nsh++];
            sh->sx = bx - 30; sh->sy = by - 30; sh->tx = bx; sh->ty = by; sh->T = 0.6f; sh->t = 0.599f; sh->dmg = 200; sh->rad = ST.t[TT_HOWITZER].s1; sh->src = hid >= 0 ? hid : 0; sh->cluster = 0;
        }
        camZ = 3; camX = bx; camY = by; cam_clamp();
        const char *nm[3] = {"30_boom_a", "30_boom_b", "30_boom_c"};
        int st[3] = {3, 9, 40};
        for (int q = 0; q < 3; q++) {
            int n = q ? st[q] - st[q - 1] : st[0];
            for (int k = 0; k < n; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
            paused = 1; frame_draw(0); paused = 0;
            shot(nm[q]);
        }
    }
    for (int v = 0; v < 3; v++) {
        enter_level(v == 2 ? 7 : 0, 0);
        helpOpen = 0;
        rng_seed(77 + v);
        int ty[3][3] = {{TT_SEED, TT_SEED, TT_SEED}, {TT_CRYO, TT_CRYO, TT_CRYO}, {TT_CRYO, TT_CRYO, TT_CRYO}};
        auto_place(ty[v], 3);
        G.L.started = 1;
        run_sim(G.L.surges[0].t0 + (v ? 32.f : 30.f));
        int f = -1, want = v ? TT_CRYO : TT_SEED;
        if (v == 2) run_sim(G.L.surges[0].t0 + 20.f);
        for (int guard = 0; guard < 900 && f < 0; guard++) {
            for (int i = 0; i < G.ntur; i++)
                if (G.tur[i].alive && G.tur[i].type == want && (v ? G.tur[i].firing : G.tur[i].flashT > 0.07f)) { f = i; break; }
            if (f < 0) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        }
        if (f >= 0 && !v) for (int k = 0; k < 6; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        if (f >= 0 && v) for (int k = 0; k < 14 && G.tur[f].firing; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        if (f >= 0) { camZ = 3; camX = G.tur[f].x + cosf(G.tur[f].ang) * 22; camY = G.tur[f].y + sinf(G.tur[f].ang) * 22; cam_clamp(); }
        paused = 1; frame_draw(0); paused = 0;
        shot(v == 2 ? "43_cryo_lava" : v ? "36_cryo_frost" : "35_seeder");

        long sd = 0, gr = 0;
        for (int i = 0; i < S->np; i++) sd += S->seed[i] != 0;
        for (int p = 0; p < NPIX; p++) gr += S->land[p] && S->mat[p] == MAT_GRASS && S->fl[p] < 1e8f && S->h[p] > S->fl[p] + 11.f && S->h[p] < S->fl[p] + 12.5f;
        printf("shot %d: seeded drops %ld grown %u ice walls %d\n", v, sd, S->kills[91], G.nwalls);
    }
    scene = SC_TREE;
    treeX = -420; treeY = 230; frame_draw(0); shot("37_tree_cryo");
    treeX = -420; treeY = -230; frame_draw(0); shot("38_tree_seed");
    scene = SC_PLAY;
    enter_level(0, 0);
    helpOpen = 0;
    mx = card_x(TT_SEED) + 12; my = BAR_Y + 12;
    for (int k = 0; k < 240; k++) { pvReqT = TT_SEED; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0);
    shot("39_card_preview_seed");
    mx = card_x(TT_CRYO) + 12;
    for (int k = 0; k < 240; k++) { pvReqT = TT_CRYO; pvReqB = 0; T += 1 / 60.f; pv_frame(1 / 60.f); }
    pvReqT = -1;
    frame_draw(0);
    shot("40_card_preview_cryo");
    mx = -100; my = -100;
    enter_level(0, 0);
    helpOpen = 0;
    for (int t = 0; t < TT_BASE; t++)
        for (int b = 0; b < 3; b++) {
            int id = place_near(t, 200 + t * 26, 200 + b * 26, 0.f);
            if (id < 0) continue;
            G.tur[id].build = b; turret_set_flv(id, 0);
            G.tur[id].ang = G.tur[id].aim = 0; G.tur[id].warm = 0; G.tur[id].elev = 0;
        }
    camZ = 2; camX = 304; camY = 226; cam_clamp();
    paused = 1; frame_draw(0); paused = 0;
    shot("45_all_builds");
    {
        int tid = -1;
        for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive) { tid = i; break; }
        const char *cn[7] = {"46_cur_arrow", "46_cur_hand", "46_cur_grab", "46_cur_build", "46_cur_aim", "46_cur_abil", "46_cur_wall"};
        for (int st = 0; st < 7; st++) {
            tool = TOOL_NONE; carryHP = -1;
            float wx = 120, wy = 80;
            if (st == 1 && tid >= 0) { wx = G.tur[tid].x; wy = G.tur[tid].y; }
            if (st == 2) { tool = TOOL_TURRET; toolType = 0; carryHP = 0.5f; }
            if (st == 3) { tool = TOOL_TURRET; toolType = 0; }
            if (st == 4) tool = TOOL_AIM;
            if (st == 5) { tool = TOOL_ABIL; abSel = 2; }
            if (st == 6) tool = TOOL_WALL;
            camZ = 2; camX = 304; camY = 226; cam_clamp();
            float vw = MW / camZ, vh = MH / camZ;
            mx = (int)((wx - (camX - vw / 2)) * camZ); my = (int)((wy - (camY - vh / 2)) * camZ) + MAPY;
            if (st != 1) { mx = 200; my = 120; }
            lastWX = (int)wx; lastWY = (int)wy;
            T += 0.3f;
            paused = 1; frame_draw(1 / 60.f); paused = 0;
            shot(cn[st]);
        }
        tool = TOOL_NONE; carryHP = -1; mx = my = -100;
    }
    for (int sk = 0; sk < 2; sk++) {
        enter_level(0, 0);
        helpOpen = 0;
        rng_seed(9);
        int ty[4] = {TT_ARC, TT_ARC, TT_REPEATER, TT_LANCE};
        auto_place(ty, 4);
        G.L.started = 1;
        run_sim(G.L.surges[0].t0 + 26.f);
        float bx = 0, by = 0;
        find_dense_pub(320, 156, 0, 400, &bx, &by);
        ability_cast(AB_SKYBOLT, bx, by, bx, by);
        int steps = sk ? 14 : 12;
        for (int k = 0; k < steps; k++) { T += 1 / 60.f; frameNo++; game_update(1 / 60.f); }
        printf("skybolt at %.0f,%.0f lines %d strikes %d\n", bx, by, G.nln, G.nst);
        camZ = 2; camX = bx; camY = by; cam_clamp();
        paused = 1; frame_draw(0); paused = 0;
        shot(sk ? "44_skybolt_b" : "44_skybolt_a");
    }
    enter_level(0, 0);
    helpOpen = 0;
    for (int b = 0; b < 3; b++)
        for (int q = 0; q < 4; q++) {
            int id = place_near(TT_HOWITZER, 430 + q * 26, 200 + b * 26, 0.f);
            if (id < 0) continue;
            Turret *t = &G.tur[id];
            t->build = b; turret_set_flv(id, 0);
            t->ang = t->aim = b == 1 ? -0.35f : 0.f; t->warm = 0; t->elev = q / 3.f;
        }
    camZ = 3; camX = 470; camY = 226; cam_clamp();
    paused = 1; frame_draw(0); paused = 0;
    shot("41_howitzer_elev");
    enter_level(2, 0);
    helpOpen = 0;
    rng_seed(5);
    {
        int ty[3] = {TT_HOWITZER, TT_HOWITZER, TT_HOWITZER};
        auto_place(ty, 3);
        G.L.started = 1;
        run_sim(G.L.surges[0].t0 + 16.f);
        int h = -1;
        for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive && G.tur[i].type == TT_HOWITZER && G.tur[i].elev > 0.9f) { h = i; break; }
        if (h < 0) h = 0;
        camZ = 3; camX = G.tur[h].x; camY = G.tur[h].y; cam_clamp();
        paused = 1; frame_draw(0); paused = 0;
        shot("42_howitzer_fire");
    }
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
    if (p >= 1) { set_rank("aim", 1); set_rank("base", 1); set_rank("rep_dmg", 2); set_rank("rep_cnt", 1); }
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
    if (getenv("BENCH_MANUAL")) set_rank("aim", 0);
    if (getenv("BENCH_NOBASE")) set_rank("bas_unl", 0);
    stats_compute();
}
static int benchOnly = -1, benchN = 4;
static void bench(int lv, int mode, int prof, int verbose) {
    profile(prof);
    game_start_level(lv, mode);
    int capS = G.L.endless ? 5400 : 900;
    int types[40], nt = 0;
    int order[TT_COUNT] = {TT_SCORCHER, TT_REPEATER, TT_ARC, TT_HOWITZER, TT_LANCE, TT_GUST, TT_SINGULARITY, TT_CRYO, TT_SEED};
    for (int k = 0; k < TT_BASE; k++) {
        int t = order[k];
        if (!ST.t[t].unlocked) continue;
        int c = ST.t[t].count - G.L.countPenalty;
        if (c < 1) c = 1;
        for (int q = 0; q < c && nt < 40; q++) types[nt++] = t;
    }
    if (benchOnly >= 0) { nt = 0; for (int q = 0; q < benchN; q++) types[nt++] = benchOnly; }
    if (getenv("BENCH_MIX")) { nt = 0; for (const char *p = getenv("BENCH_MIX"); *p && nt < 40; p++) if (*p >= '0' && *p <= '9') types[nt++] = *p - '0'; }
    rng_seed(777 + lv);
    auto_place(types, nt);
    int placed = 0;
    for (int i = 0; i < G.ntur; i++) placed += G.tur[i].alive;
    G.L.started = 1;
    double t0 = now_s(), simT = 0;
    int maxp = 0, steps = 0, fbuys = 0;
    float flow1 = 0, flowMax = 0;
    while (!G.L.finished && steps < 60 * capS) {
        double a = now_s();
        if (ST.field && steps % 60 == 0)
            for (int i = 0; i < G.ntur; i++)
                if (turret_field_up(i)) { fbuys++; break; }
        int ed = G.L.eDone;
        game_update(1 / 60.f);
        simT += now_s() - a;
        steps++;
        if (getenv("BENCH_EV") && steps % 600 == 0) { printf("    t=%.0f np=%d eDone=%d s0=(%.0f,%.0f) step %.2fms\n", G.L.t, S->np, G.L.eDone, G.L.surges[0].t0, G.L.surges[0].dur, simT / steps * 1000); fflush(stdout); }
        static int lastDam = 0;
        if (G.damBroke != lastDam) { if (getenv("BENCH_EV")) printf("    DAM BROKE (#%d) at t=%.0f surge %d\n", G.damBroke, G.L.t, G.L.eDone + 1); lastDam = G.damBroke; }
        if (G.L.endless && G.L.eDone != ed && getenv("BENCH_EV")) { printf("    surge %d done t=%.0f np=%d camp=%.0f%% next %d x %.0f step %.2fms\n", G.L.eDone, G.L.t, S->np, 100 * G.L.campHP / G.L.campHPMax, G.L.surges[0].drops, G.L.surges[0].hp, simT / steps * 1000); fflush(stdout); }
        if (S->np > maxp) maxp = S->np;
        for (int k = 0; k < G.L.nsrc; k++) {
            flowMax = fmaxf(flowMax, G.L.srcFlow[k]);
            if (G.L.t < G.L.surges[0].t0 + G.L.surges[0].dur + 1 && G.L.eDone == 0) flow1 = fmaxf(flow1, G.L.srcFlow[k]);
        }
        if (getenv("BENCH_FLOW") && steps % 600 == 0) { printf("    t=%.0f flow", G.L.t); for (int k = 0; k < G.L.nsrc; k++) printf(" %.0f", G.L.srcFlow[k]); printf(" eDone %d\n", G.L.eDone); }
        if (verbose && steps % (60 * 5) == 0) {
            printf("  t=%4.0f np=%6d killed=%7.0f absorbed=%6.0f camp=%5.1f%% pel=%d\n", G.L.t, S->np, S->killed, S->absorbed, 100 * G.L.campHP / G.L.campHPMax, G.npel);
            for (int i = 0; i < G.ntur; i++) if (G.tur[i].alive) printf("    tur %d type %d at %.0f,%.0f warm %.2f cd %.2f hasT %d rate %.2f dmg %.1f range %.0f hp %.0f mag %.0f/%.0f rld %.2f/%.2f idle %.1f\n", i, G.tur[i].type, G.tur[i].x, G.tur[i].y, G.tur[i].warm, G.tur[i].cd, G.tur[i].hasT, G.tur[i].rate, G.tur[i].dmg, G.tur[i].range, G.tur[i].hp, G.tur[i].mag, G.tur[i].magMax, G.tur[i].rld, G.tur[i].rldMax, G.tur[i].idleT);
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
    printf(" napalm=%u abil=%u fieldbuys=%d dealt=%.0f oversplash=%d eroded=%d\n", S->kills[90], S->kills[64] + S->kills[66], fbuys, S->dealt, G.osEvents, S->collapses);
    printf("      geyser flow: first surge peak %.0f/s, max %.0f/s, %d geysers\n", flow1, flowMax, G.L.nsrc);
    if (G.L.endless) printf("      endless: survived %d surges, surge pay %.0f, next surge %d drops x %.0f hp\n", G.L.eDone, G.L.ePay, G.L.surges[0].drops, G.L.surges[0].hp);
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
    if (argc >= 2 && !strcmp(argv[1], "--savetest")) {
        sim_alloc(); tree_build();
        save_read();
        printf("slot %d scrap %.0f seals %.0f nile %d lv17 %d nodes", g_slot, SV.cur[0], SV.cur[1], SV.clr[LV_NILE][0], SV.clr[17][0]);
        int nr = 0;
        for (int i = 0; i < NNODES; i++) nr += NODES[i].rank;
        printf(" %d vol %.2f\n", nr, SV.volMusic);
        save_switch(2);
        nr = 0;
        for (int i = 0; i < NNODES; i++) nr += NODES[i].rank;
        printf("after switch to 2: slot %d scrap %.0f nodes %d nile %d vol %.2f\n", g_slot, SV.cur[0], nr, SV.clr[LV_NILE][0], SV.volMusic);
        SV.cur[0] = 123; SV.clr[0][0] = 1;
        save_write();
        save_switch(1);
        nr = 0;
        for (int i = 0; i < NNODES; i++) nr += NODES[i].rank;
        printf("back to 1: slot %d scrap %.0f nodes %d nile %d\n", g_slot, SV.cur[0], nr, SV.clr[LV_NILE][0]);
        SlotInfo o;
        for (int k = 1; k <= 3; k++) { int u = save_peek(k, &o); printf("peek %d: used %d cleared %d furthest %d scrap %.0f nodes %d secs %.0f\n", k, u, o.cleared, o.furthest, o.scrap, o.nodes, o.secs); }
        save_wipe(2);
        printf("after wipe 2: used %d, current slot %d scrap %.0f\n", save_peek(2, &o), g_slot, SV.cur[0]);
        save_wipe(1);
        printf("after wipe 1 (current): used %d, slot %d scrap %.0f clr0 %d\n", save_peek(1, &o), g_slot, SV.cur[0], SV.clr[0][0]);
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "--mapdump")) {
        sim_alloc(); tree_build(); save_defaults();
        tcol = malloc(sizeof(uint32_t) * NPIX);
        LevelRun tmp;
        for (int l = argc > 3 ? atoi(argv[3]) : 0; l < (argc > 4 ? atoi(argv[4]) + 1 : NMAPS); l++) {
            level_generate(l, 0, &tmp);
            terrain_all();
            Image im = GenImageColor(MW, MH, BLACK);
            Color *px = (Color *)im.data;
            for (int p = 0; p < NPIX; p++) {
                uint32_t c = tcol[p];
                Color cc = {(unsigned char)(c & 255), (unsigned char)(c >> 8 & 255), (unsigned char)(c >> 16 & 255), 255};
                if (!S->land[p] && !S->solid[p]) cc = LEVELS[l].theme == THEME_LAVA ? (Color){220, 100, 34, 255} : (Color){52, 100, 172, 255};
                px[p] = cc;
            }
            for (int k = 0; k < tmp.ncamps; k++) ImageDrawCircleLines(&im, (int)tmp.camps[k].x, (int)tmp.camps[k].y, (int)tmp.camps[k].r, (Color){255, 230, 120, 255});
            for (int k = 0; k < tmp.nsrc; k++) ImageDrawCircleLines(&im, (int)tmp.src[k].x, (int)tmp.src[k].y, (int)tmp.src[k].r, (Color){255, 80, 255, 255});
            char fn[300];
            snprintf(fn, sizeof fn, "%s/map_%02d.png", argv[2], l + 1);
            ExportImage(im, fn);
            UnloadImage(im);
        }
        return 0;
    }
    if (argc >= 2 && !strcmp(argv[1], "--demotest")) {
        sim_alloc(); tree_build(); save_defaults(); g_sfxMute = 1;
        demo_stats();
        ST = demoST;
        int only = argc >= 3 ? atoi(argv[2]) : -1;
        for (int d = 0; d < NDEMO; d++) {
            if (only >= 0 && d != only) continue;
            rng_seed(1234u + (unsigned)d);
            double a = now_s();
            demo_begin(DEMO_MAPS[d]);
            double genMs = (now_s() - a) * 1000;
            demo_kickoff();
            double worst = 0, tot = 0;
            int steps = 0, maxp = 0;
            while (!G.L.finished && G.L.eDone < DEMO_SURGES && steps < 60 * 3600) {
                double b = now_s();
                game_update(1 / 60.f);
                demo_bot(1 / 60.f);
                double e = now_s() - b;
                tot += e;
                if (e > worst) worst = e;
                steps++;
                if (S->np > maxp) maxp = S->np;
                if (getenv("DEMO_EV") && steps % 1800 == 0) { printf("    t=%.0f surge %d camp %.0f%% turrets %d np %d\n", G.L.t, G.L.eDone, 100 * G.L.campHP / G.L.campHPMax, demoPlaced, S->np); fflush(stdout); }
            }
            printf("demo %d map %2d %-15s | %s surges %2d t %5.0fs | turrets %2d buys %3d casts %3d | gen %5.1fms step %.2fms max %5.1fms | maxalive %d\n", d, DEMO_MAPS[d], LEVELS[DEMO_MAPS[d]].name,
                   G.L.finished ? "FELL" : "CAP ", G.L.eDone, G.L.t, demoPlaced, demoBuys, demoCasts, genMs, tot / steps * 1000, worst * 1000, maxp);
            fflush(stdout);
        }
        return 0;
    }
    if (argc >= 5 && !strcmp(argv[1], "--bench")) {
        sim_alloc(); tree_build(); save_defaults(); g_sfxMute = 1;
        if (getenv("BENCH_ONLY")) { benchOnly = atoi(getenv("BENCH_ONLY")); if (getenv("BENCH_N")) benchN = atoi(getenv("BENCH_N")); }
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
    HideCursor();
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
    playtime_load();
    double ptSaved = g_playSecs;
    while (!WindowShouldClose() && !quitReq) {
        float dt = GetFrameTime();
        if (dt > 0.1f) dt = 0.1f;
        static const float HZ[] = {60.f, 120.f, 144.f, 75.f, 165.f, 240.f, 30.f};
        for (int k = 0; k < 7; k++)
            if (fabsf(dt - 1.f / HZ[k]) < 0.06f / HZ[k]) { dt = 1.f / HZ[k]; break; }
        if (IsWindowFocused()) g_playSecs += dt;
        if (g_playSecs - ptSaved > 30.0) { playtime_save(); ptSaved = g_playSecs; }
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
        float wet = (scene == SC_PLAY || scene == SC_TITLE) ? clampf(S->np / 30000.f, 0, 1) * (scene == SC_TITLE ? 0.5f : 1.f) : 0;
        if (scene == SC_PLAY && (paused || pauseMenu || G.L.finished)) wet *= 0.4f;
        float fan = 0, frost = 0;
        if (scene == SC_PLAY && G.L.started && !G.L.finished && !paused && !pauseMenu) {
            float fl = 0, fc = 0;
            for (int i = 0; i < G.ntur; i++) {
                Turret *t = &G.tur[i];
                if (t->alive && t->type == TT_GUST && t->fall <= 0 && t->warm <= 0) fl += t->firing ? 1.f : 0.55f;
                if (t->alive && t->type == TT_CRYO && t->firing && t->fall <= 0) fc += 1.f;
            }
            fan = fl > 0 ? fminf(1.f, 0.55f + 0.1f * fl) : 0;
            frost = fc > 0 ? fminf(1.f, 0.7f + 0.1f * fc) : 0;
        }
        audio_frame(wet, fan, frost);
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
    playtime_save();
    CloseWindow();
    return 0;
}

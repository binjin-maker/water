#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define GAME_NAME "FLOODLINE"
#define GAME_VERSION "1.3.6"
#define REPO_RAW "https://raw.githubusercontent.com/binjin-maker/water/main/"
#define EXE_ASSET "FloodlineTD.ex_"

#define SW 640
#define SH 360
#define MW 640
#define MH 312
#define MAPY 16
#define GS 2
#define GW (MW / GS)
#define GH (MH / GS)
#define NPIX (MW * MH)
#define NCELL (GW * GH)
#define MAXP 380000

#ifndef PI
#define PI 3.14159265358979f
#endif

enum { MAT_BED, MAT_GRASS, MAT_SAND, MAT_DIRT, MAT_ROCK, MAT_SNOW, MAT_BASALT, MAT_ICE, MAT_COUNT };
enum { SO_NONE, SO_ROCK, SO_WALL, SO_BARR, SO_ICE, SO_TURRET };
enum { THEME_MEADOW, THEME_SAND, THEME_CANYON, THEME_MARSH, THEME_LAVA, THEME_SNOW };
enum { PT_WATER, PT_LAVA };
enum { HT_FIRE, HT_LASER, HT_ELEC, HT_BLAST, HT_SEED, HT_CHILL };
enum { TT_REPEATER, TT_SCORCHER, TT_ARC, TT_LANCE, TT_GUST, TT_HOWITZER, TT_SINGULARITY, TT_CRYO, TT_SEED, TT_BASE, TT_COUNT };
enum { AB_METEOR, AB_ICEDAM, AB_SKYBOLT, AB_BACKWASH, AB_COUNT };
enum { CUR_SCRAP, CUR_SEAL, CUR_STAR };
enum { MODE_NORMAL, MODE_CHALLENGE, MODE_HORDE, MODE_COUNT };
enum { AIM_MANUAL, AIM_FRONT, AIM_LAST, AIM_DEEP, AIM_COUNT };
#define NLEVELS 24
#define LV_NILE (NLEVELS - 1)
#define MODE_ENDLESS 9
#define NEND 8
#define NMAPS (NLEVELS + 4)
#define PREP_MAX 90.f
#define CAMP_BASE 2000.f

typedef struct { float n, mx, my, ax, ay, sp, pad0, pad1; } Cell;
typedef struct {
    uint8_t mat[NPIX], land[NPIX], solid[NPIX], deco[NPIX], dirty[NPIX], reinf[NPIX];
    int16_t obj[NPIX];
    float h[NPIX], fl[NPIX], dur[NPIX], dist[NPIX], fdx[NPIX], fdy[NPIX];
    int head[NPIX];
    uint8_t pc[NPIX];
    int dirtyList[NPIX];
    int ndirty;
    Cell g[NCELL];
    float gT[NCELL], gS[NCELL];
    uint8_t gSolid[NCELL];
    int np;
    float *px, *py, *vx, *vy, *hp, *burn, *heat, *seed;
    uint8_t *pt, *alive, *htype, *sown;
    uint8_t cheat[NCELL], chtype[NCELL], mud[NCELL];
    int *nxt;
    double killed, absorbed, spawned, campDmg;
    float erosionMult, speedMult, meltHP;
    int theme;
    float cx[2], cy[2], cr[2]; int ncamp;
    float sx[8], sy[8]; int nsx;
    uint32_t kills[96];
    int collapses;
    double dealt;
    float spl[32][4];
    uint8_t splLava[32];
    int nspl;
    float fire[32][2];
    int nfire;
    int redraw;
    float nbR;
} Sim;
extern Sim *S;

typedef struct { float x, y, r; } Camp;
typedef struct { float x, y, r, dx, dy; } Source;
typedef struct { float t0, dur; int drops; float hp; uint8_t type, srcMask; } Surge;

typedef struct {
    const char *name, *blurb;
    int theme;
    const char *chName, *chDesc;
} LevelInfo;
extern const LevelInfo LEVELS[NMAPS];
extern const int END_LV[NEND], END_UNL[NEND];
typedef struct { float x0, y0, x1, y1; int brk; } DamDef;

typedef struct {
    int level, mode;
    Camp camps[2]; int ncamps;
    Source src[8]; int nsrc;
    Surge surges[24]; int nsurges;
    float spawnAcc[24];
    float srcFlow[8];
    float campHP, campHPMax;
    float scrapPerDrop; int clearBonus;
    float hpMult, dropMult;
    int noWalls, noAbilities, countPenalty;
    float turretHPMult;
    double totalDrops, totalHP;
    float t, endT, recede;
    int started, finished, won, perfect;
    int endless, eBase, eDone, eType, eTier;
    float prep;
    float eD0, eHP, eDur, eGap, ePay;
} LevelRun;

#define MAXWALLS 128
#define WALLPIX 400
typedef struct {
    int alive, type, user, stage;
    float hp, hpMax, life, lifeMax, hitT;
    int x0, y0, x1, y1, n, frz, own;
    float frzHp;
    int dam, style, brk;
    float decayAt, decay;
    int pix[WALLPIX];
} Wall;

#define MAXTUR 64
#define TFOOT 10
typedef struct {
    int alive, type, build;
    float x, y; int fx, fy;
    float ang, aim; int aimed;
    float cd, hp, hpMax, warm, hitT;
    float fall; int drowned;
    float tx, ty; int hasT;
    float act, actCd, sfxT, spin, retarget, pend;
    float dmg, rate, range, s1, s2, s3;
    int footCheck, firing, flv;
    float flashT, mag, magMax, rld, rldMax, idleT, spray, magJ, gsc;
    float elev, scanT, tgtT, tgx, tgy, frost, iceT;
    int iceW, aimMode;
    float mpx, mpy;
} Turret;
#define RGBA(r, g, b, a) (((uint32_t)(r) << 24) | ((uint32_t)(g) << 16) | ((uint32_t)(b) << 8) | (uint32_t)(a))

typedef struct {
    float dmg, rate, range, hp; int count;
    float s1, s2;
    int unlocked;
    int buildOwned[3]; int buildUp[3];
    float mastery;
    int reload;
    float incend, turn;
} TStat;
typedef struct { int unlocked; float power, cd, radius; int charges; } AStat;
typedef struct {
    TStat t[TT_COUNT];
    AStat a[AB_COUNT];
    float campHP, scrap, reinforce, wallHP, moveTime, sandbag, grange, gdmg, regen, bounty, landDur, riprap, woodHP;
    int walls, headStart, secondWind, deep, woodWalls, field, autoAim;
} Stats;
extern Stats ST;

typedef struct {
    char key[24], name[30], desc[96];
    int cur, maxr;
    float c0, cm;
    int par[2];
    float x, y;
    int shape, eff, tt;
    float val;
    int rank;
} Node;
#define MAXNODES 260
extern Node NODES[MAXNODES];
extern int NNODES;

typedef struct {
    double cur[3];
    uint8_t clr[NLEVELS][MODE_COUNT], perf[NLEVELS][MODE_COUNT];
    float best[NLEVELS][MODE_COUNT];
    double totalKilled;
    int milestones;
    float volMaster, volSfx, volAmb, volMusic;
    int fullscreen, showFps, shake;
    int buildSel[TT_COUNT];
    int dev, seenTips;
    int endBest[NEND];
    uint8_t endMs[NEND];
    int aimSel[TT_COUNT];
} Save;
extern Save SV;

typedef struct { float x, y, vx, vy, life, dmg, splash, tdist, trav; int pierce, src, kind; } Pellet;
typedef struct { float sx, sy, tx, ty, t, T, dmg, rad; int src, cluster; } Shell;
typedef struct { float x0, y0, x1, y1, life, lifeMax; uint32_t col; int kind, seed; } Line;
typedef struct { float x, y, vx, vy, life, lifeMax, ph; uint32_t col; int kind; } Fx;
typedef struct { float x, y, r, life, lifeMax; int kind; } Ring;
typedef struct { float x, y, r, life, lifeMax, acc; } FireZone;
#define MAXFZ 48
typedef struct { float x, y, t, T, r, dmg; int kind; } Strike;

#define MAXPEL 512
#define MAXSHELL 128
#define MAXLINE 512
#define MAXFX 6000
#define MAXRING 256
#define MAXSTRIKE 16

typedef struct {
    LevelRun L;
    Turret tur[MAXTUR]; int ntur;
    Wall walls[MAXWALLS]; int nwalls;
    int used[TT_COUNT], lost[TT_COUNT];
    int wallsUsed, woodUsed;
    float abCd[AB_COUNT]; int abCharges[AB_COUNT];
    float backwashT, secondWindUsed;
    Pellet pel[MAXPEL]; int npel;
    Shell sh[MAXSHELL]; int nsh;
    Line ln[MAXLINE]; int nln;
    Fx fx[MAXFX]; int nfx;
    FireZone fz[MAXFZ]; int nfz;
    Ring rg[MAXRING]; int nrg;
    Strike st[MAXSTRIKE]; int nst;
    double runKilled, runAbsorbed, fieldSpent;
    float shake, flash, campHitT;
    int osEvents, damBroke;
    float osX, osY;
    float sfxCd[32];
    int sfxReq[32];
} Game;
extern Game G;

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static inline float sq(float v) { return v * v; }

uint32_t xr(void);
float frand(void);
float frands(void);
void rng_seed(uint32_t s);

void sim_alloc(void);
void sim_clear_particles(void);
void sim_cell_update(int cx, int cy);
void sim_all_cells(void);
void sim_step(float dt);
int sim_spawn(float x, float y, float vx, float vy, float hp, int type);
void sim_build_lists(void);
void terrain_collapse(int p);
void terrain_dirty(int p);
void sim_grow(int i);
float ability_cd_max(int ab);
int find_dense_pub(float x, float y, float rmin, float rmax, float *tx, float *ty);
float find_dense_score(float x, float y, float rmin, float rmax, float *tx, float *ty);
float erod_of(int mat);
void sim_compute_fields(void);
void sim_refield(void);
int level_dams(int level, const DamDef **out, int *style);
float end_t0(const LevelRun *L, int k);
int wall_place_r(int x0, int y0, int x1, int y1, int type, int user, float hp, float life, float rad);

void obj_impact(int so, int id, int pix, float sp, int ptype);
void on_collapse(int p);
int dmg_particle(int i, float d, int src);

void level_generate(int level, int mode, LevelRun *L);
void level_spawn_update(LevelRun *L, float dt);
void level_generate_endless(int level, LevelRun *L);

void tree_build(void);
void stats_compute(void);
float node_cost(int i);
int node_available(int i);
int node_buy(int i);
const char *node_desc(int i, char *buf, int n);

typedef struct { int used, cleared, badges, furthest, seals, stars, endBest, nodes; double scrap, secs; } SlotInfo;
extern int g_slot;
void save_read(void);
void save_write(void);
void save_switch(int slot);
void save_wipe(int slot);
int save_peek(int slot, SlotInfo *o);
extern double g_playSecs;
void playtime_load(void);
void playtime_save(void);
void save_defaults(void);

void game_start_level(int level, int mode);
void game_update(float dt);
void combat_update(float dt);
int turret_can_place(int type, int cx, int cy);
int turret_place(int type, int build, int cx, int cy, float aim);
void turret_remove(int i, int refund);
int wall_place(int x0, int y0, int x1, int y1, int type, int user, float hp, float life);
double field_cost(const Turret *t);
void turret_set_flv(int i, int flv);
int aim_default(int type);
int aim_is_point(int type);
float aim_cone_of(const Turret *t);
float aim_focus_of(const Turret *t);
void turret_calc(int type, int build, Turret *t);
void tstat_base(int t, TStat *o);
int node_ttype(int i);
Sim *sim_new(void);
void sim_refresh_grid(void);
#define PVW 108
#define PVH 46
typedef struct { float x, y, aim, tx, ty; } PvSpot;
void level_generate_preview(LevelRun *L, int type, PvSpot *sp);
void preview_begin(int type, PvSpot *sp);
void preview_turret(int type, int build, int x, int y, float aim, float tx, float ty);
int base_place(int k, int g);
extern int g_keepStats;
int node_build(int i);
extern const uint32_t TIER_RGBA[6];
double field_avail(void);
int turret_field_up(int i);
int reinforce_bank(int x0, int y0, int x1, int y1);
void wall_remove(int i);
int wall_at(int x, int y);
int turret_at(int x, int y);
void ability_cast(int ab, float x, float y, float x2, float y2);
int ability_ready(int ab);
void fx_add(float x, float y, float vx, float vy, float life, uint32_t col, int kind);
void ring_add(float x, float y, float r, float life, int kind);
void line_add(float x0, float y0, float x1, float y1, float life, uint32_t col, int kind);
void sfx_play(int id);

extern const char *TT_NAME[TT_COUNT];
extern const char *TT_BUILD[TT_COUNT][3];
extern const char *TT_BUILD_DESC[TT_COUNT][3];
extern const char *TT_DESC[TT_COUNT];
extern const char *AB_NAME[AB_COUNT];
extern const char *AB_DESC[AB_COUNT];
extern const int TT_AIMED[TT_COUNT];

enum {
    SFX_PELLET, SFX_FLAME, SFX_ZAP, SFX_LASER, SFX_MORTAR, SFX_BOOM, SFX_GUST, SFX_VOID,
    SFX_PLACE, SFX_REMOVE, SFX_WALL, SFX_FALL, SFX_METEOR, SFX_ICE, SFX_THUNDER, SFX_BACKWASH,
    SFX_SURGE, SFX_WIN, SFX_LOSE, SFX_CLICK, SFX_BUY, SFX_DENY, SFX_CAMP, SFX_CRUMBLE, SFX_HOVER, SFX_RELOAD, SFX_POWER, SFX_SPLASH, SFX_STEAM, SFX_FROST, SFX_SEEDGUN, SFX_COUNT
};

#endif

#include "game.h"
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

Node NODES[MAXNODES];
int NNODES;
Save SV;

enum {
    EF_TUNLOCK, EF_TDMG, EF_TRATE, EF_TRANGE, EF_TCOUNT, EF_THP, EF_TS1, EF_TS2, EF_TBUILD, EF_TBUILDUP, EF_TMASTERY,
    EF_AUNLOCK, EF_APOW, EF_ACD, EF_ARAD, EF_ACHG,
    EF_CAMPHP, EF_SCRAP, EF_REINF, EF_WALLS, EF_WALLHP, EF_MOVE, EF_SANDBAG, EF_GRANGE, EF_GDMG, EF_REGEN, EF_BOUNTY,
    EF_LANDDUR, EF_HEADSTART, EF_DEEP, EF_SECONDWIND, EF_WOOD, EF_WOODN, EF_WOODHP, EF_FIELD, EF_TRELOAD, EF_TINCEND, EF_TTURN, EF_AUTOAIM
};
enum { SH_STAT, SH_UNLOCK, SH_BUILD, SH_ROOT };

#ifndef BASE_TCX
#define BASE_TCX -110.f
#define BASE_TCY 300.f
#endif
static const float TBASE[TT_COUNT][6] = {
    {40, 7.6f, 64, 100, 5.0f, 0},
    {150, 1, 34, 150, 26, 0},
    {58, 2.8f, 72, 100, 16, 12},
    {86, 1.25f, 300, 100, 2, 0},
    {760, 1, 56, 130, 24, 0},
    {120, 0.5f, 160, 110, 8.0f, 0},
    {320, 1.f / 9.f, 100, 130, 4, 30},
    {780, 1.f, 62, 160, 20.f, 4.0f},
    {2400, 1.4f, 80, 110, 5.0f, 3.4f},
    {26, 6.0f, 68, 100, 5.0f, 0},
};
static const int TCOUNT0[TT_COUNT] = {4, 2, 1, 1, 1, 1, 1, 1, 1, 1};
static const int TSEAL[TT_COUNT] = {0, 1, 2, 2, 1, 2, 3, 2, 2, 1};
static const int ASEAL[AB_COUNT] = {1, 1, 2, 2};
static const float TF[TT_COUNT] = {1.0f, 1.25f, 1.5f, 1.5f, 1.3f, 1.8f, 2.4f, 1.6f, 1.6f, 1.1f};
static const float AF[AB_COUNT] = {1.2f, 1.3f, 1.6f, 1.9f};
static const float TCX[TT_COUNT] = {140, 270, 420, 340, 270, 430, 580, 640, 640, BASE_TCX};
static const float TCY[TT_COUNT] = {0, -165, -245, 20, 160, 235, 0, -300, 300, BASE_TCY};
static const float ACX[AB_COUNT] = {20, 140, 270, 420};
static const float ACY[AB_COUNT] = {250, 310, 360, 400};
static const char *TKEY[TT_COUNT] = {"rep", "sco", "arc", "lan", "gus", "how", "sin", "cry", "see", "bas"};
static const char *AKEY[AB_COUNT] = {"met", "ice", "sky", "bwa"};

typedef struct { const char *n1, *d1; float v1; int m1; const char *n2, *d2; float v2; int m2; } Spec;
static const Spec TSPEC[TT_COUNT] = {
    {"HOLLOW POINTS", "Pellet splash radius +0.25", 0.25f, 5, "PENETRATOR", "Pellets burst again further on (+1)", 1, 3},
    {"WIDE NOZZLE", "Flame cone +12% wider", 0.12f, 5, "AFTERBURN", "Chance to set drops burning", 0.12f, 4},
    {"CAPACITORS", "+2 chain jumps", 2, 5, "LONG ARC", "Jump distance +1.5", 1.5f, 4},
    {"FOCUS LENS", "Beam +1 pixel wider", 1, 2, "TWIN PULSE", "+15% chance to fire a second beam", 0.15f, 4},
    {"WIDE BLADES", "Fan cone +12% wider", 0.12f, 5, "TURBINE", "Push strength +15%", 0.15f, 5},
    {"PAYLOAD", "Blast radius +10%", 0.10f, 5, "QUICK FUSE", "Shell flight time -10%", 0.10f, 3},
    {"STABLE VOID", "Void lasts 12% longer", 0.12f, 5, "GRAVITY WELL", "Pull radius +10%", 0.10f, 5},
    {"WIDE SPRAY", "Frost cone +2 degrees", 2.f, 5, "PERMAFROST", "Ice lasts 15% longer", 0.15f, 5},
    {"WIDE SPREAD", "Each seed spreads +0.5 wider", 0.5f, 5, "FERTILIZER", "Seeded water turns to grass 10% faster", 0.10f, 5},
    {"HOLLOW POINTS", "Pellet splash radius +0.25", 0.25f, 5, "PENETRATOR", "Pellets burst again further on (+1)", 1, 3},
};

static int addn(const char *key, const char *name, const char *desc, int cur, int maxr, float c0, float cm,
                int p0, int p1, float x, float y, int shape, int eff, int tt, float val) {
    Node *n = &NODES[NNODES];
    memset(n, 0, sizeof *n);
    snprintf(n->key, sizeof n->key, "%s", key);
    snprintf(n->name, sizeof n->name, "%s", name);
    snprintf(n->desc, sizeof n->desc, "%s", desc);
    n->cur = cur; n->maxr = maxr; n->c0 = c0; n->cm = cm;
    n->par[0] = p0; n->par[1] = p1;
    n->x = x; n->y = y; n->shape = shape; n->eff = eff; n->tt = tt; n->val = val;
    return NNODES++;
}

static int findk(const char *k) {
    for (int i = 0; i < NNODES; i++)
        if (!strcmp(NODES[i].key, k)) return i;
    return -1;
}

void tree_build(void) {
    NNODES = 0;
    char k[32], nm[40], d[96];
    int base = addn("base", "CAMP", "Camp HP +15% per rank", CUR_SCRAP, 6, 40, 1.45f, -1, -1, 0, 0, SH_ROOT, EF_CAMPHP, 0, 0.15f);
    int salv = addn("salv", "SALVAGE", "Scrap from drops +10% per rank", CUR_SCRAP, 10, 60, 1.35f, base, -1, -40, -62, SH_STAT, EF_SCRAP, 0, 0.10f);
    int found = addn("found", "REINFORCE", "Ground under turrets is 40% tougher", CUR_SCRAP, 4, 80, 1.6f, base, -1, -70, 0, SH_STAT, EF_REINF, 0, 0.4f);
    int mason = addn("mason", "REVETMENT", "+1 bank reinforcement per level", CUR_SCRAP, 5, 70, 1.5f, base, -1, -40, 62, SH_STAT, EF_WALLS, 0, 1);
    int stone = addn("stone", "STONEWORK", "Reinforced banks 30% tougher", CUR_SCRAP, 5, 120, 1.45f, mason, -1, -80, 100, SH_STAT, EF_WALLHP, 0, 0.3f);
    int hands = addn("hands", "QUICK HANDS", "Turrets warm up 25% faster", CUR_SCRAP, 3, 90, 1.6f, found, -1, -120, -30, SH_STAT, EF_MOVE, 0, 0.25f);
    int sandb = addn("sandb", "SANDBAGS", "Drops reaching camp hit 6% softer", CUR_SCRAP, 4, 150, 1.6f, base, -1, 30, 50, SH_STAT, EF_SANDBAG, 0, 0.06f);
    int targ = addn("targ", "TARGETING", "All turrets +3% range", CUR_SCRAP, 5, 140, 1.5f, salv, -1, -70, -110, SH_STAT, EF_GRANGE, 0, 0.03f);
    int shell = addn("shell", "HARDENED", "All turrets +4% damage", CUR_SCRAP, 10, 160, 1.35f, targ, -1, -120, -150, SH_STAT, EF_GDMG, 0, 0.04f);
    int repair = addn("repair", "FIELD REPAIR", "Turrets regain 1% HP per second", CUR_SCRAP, 3, 200, 1.7f, found, -1, -125, 22, SH_STAT, EF_REGEN, 0, 1.0f);
    int bounty = addn("bounty", "BOUNTY", "Level clear bonus +25%", CUR_SCRAP, 4, 180, 1.5f, salv, -1, 10, -110, SH_STAT, EF_BOUNTY, 0, 0.25f);
    int ero = addn("ero", "EROSION CONTROL", "All land is 12% tougher", CUR_SCRAP, 5, 160, 1.5f, found, -1, -115, 70, SH_STAT, EF_LANDDUR, 0, 0.12f);
    addn("head", "HEAD START", "Abilities start every level ready", CUR_SEAL, 1, 1, 1, base, -1, 10, -60, SH_UNLOCK, EF_HEADSTART, 0, 1);
    addn("aim", "AUTO AIM", "Turrets aim themselves: FRONT, LAST or DEEPEST (T)", CUR_SCRAP, 1, 25, 1, base, -1, -36, 24, SH_UNLOCK, EF_AUTOAIM, 0, 1);
    addn("deep", "DEEP POCKETS", "+1 of every turret", CUR_SEAL, 1, 3, 1, salv, -1, -20, -150, SH_UNLOCK, EF_DEEP, 0, 1);
    addn("wind", "SECOND WIND", "Free Backwash when the camp drops below 25%", CUR_STAR, 1, 2, 1, sandb, -1, 60, 100, SH_BUILD, EF_SECONDWIND, 0, 1);
    addn("levee", "LEVEE", "Camp HP +20% per rank", CUR_SCRAP, 4, 220, 1.6f, sandb, -1, 20, 110, SH_STAT, EF_CAMPHP, 0, 0.2f);
    addn("scav", "SCAVENGER", "Scrap from drops +15% per rank", CUR_SCRAP, 5, 400, 1.5f, bounty, -1, 40, -170, SH_STAT, EF_SCRAP, 0, 0.15f);
    addn("tung", "TUNGSTEN", "All turrets +6% damage", CUR_SCRAP, 5, 450, 1.5f, shell, -1, -170, -190, SH_STAT, EF_GDMG, 0, 0.06f);
    addn("gran", "GRANITE", "Reinforced banks 50% tougher", CUR_SCRAP, 3, 380, 1.6f, stone, -1, -120, 140, SH_STAT, EF_WALLHP, 0, 0.5f);
    int carp = addn("carp", "CARPENTRY", "Unlocks wood walls (G): 2 per level, weak", CUR_SEAL, 1, 1, 1, mason, -1, 0, 172, SH_UNLOCK, EF_WOOD, 0, 1);
    addn("timber", "TIMBER", "+1 wood wall per level", CUR_SCRAP, 3, 150, 1.6f, carp, -1, -42, 205, SH_STAT, EF_WOODN, 0, 1);
    addn("oak", "OAK BEAMS", "Wood walls +25% HP", CUR_SCRAP, 3, 180, 1.5f, carp, -1, 44, 196, SH_STAT, EF_WOODHP, 0, 0.25f);
    addn("quarry", "QUARRY", "+2 bank reinforcements", CUR_SCRAP, 2, 500, 2.0f, mason, -1, -10, 120, SH_STAT, EF_WALLS, 0, 2);
    addn("pile", "DEEP PILINGS", "Ground under turrets 60% tougher", CUR_SCRAP, 3, 420, 1.6f, hands, -1, -170, -60, SH_STAT, EF_REINF, 0, 0.6f);
    addn("field", "ON FIELD UPGRADES", "Spend damage dealt to water on 5 temporary levels per turret (U)", CUR_SEAL, 1, 2, 1, repair, -1, -212, 24, SH_UNLOCK, EF_FIELD, 0, 1);
    addn("roots", "ROOTWEAVE", "All land is 20% tougher", CUR_SCRAP, 3, 460, 1.6f, ero, -1, -165, 100, SH_STAT, EF_LANDDUR, 0, 0.2f);

    int prevUnl[TT_COUNT];
    int repRate = -1, repRng = -1, repHp = -1;
    for (int t = 0; t < TT_BASE; t++) {
        float cx = TCX[t], cy = TCY[t], f = TF[t];
        int parent = base;
        if (t == TT_SCORCHER) parent = repRate;
        if (t == TT_LANCE) parent = repRng;
        if (t == TT_GUST) parent = repHp;
        if (t == TT_ARC) parent = prevUnl[TT_SCORCHER];
        if (t == TT_HOWITZER) parent = prevUnl[TT_GUST];
        if (t == TT_SINGULARITY) parent = prevUnl[TT_LANCE];
        if (t == TT_CRYO) parent = prevUnl[TT_ARC];
        if (t == TT_SEED) parent = prevUnl[TT_HOWITZER];
        snprintf(k, sizeof k, "%s_unl", TKEY[t]);
        snprintf(d, sizeof d, "%s", TT_DESC[t]);
        int unl = addn(k, TT_NAME[t], d, CUR_SEAL, 1, (float)TSEAL[t], 1, parent, -1, cx, cy, SH_UNLOCK, EF_TUNLOCK, t, 1);
        prevUnl[t] = unl;
        const char *dn = "DAMAGE", *rn = "FIRE RATE", *dd = "Damage +12% per rank", *rd = "Fire rate +8% per rank";
        if (t == TT_SCORCHER) { dn = "FUEL MIX"; rn = "HEAT"; dd = "Burn damage +12% per rank"; rd = "Burn damage +8% per rank"; }
        if (t == TT_GUST) { dn = "PUSH"; rn = "MOTOR"; dd = "Push strength +12% per rank"; rd = "Push strength +8% per rank"; }
        if (t == TT_SINGULARITY) { dn = "APPETITE"; rn = "RECHARGE"; dd = "Swallows 12% more per second"; rd = "Void reopens 8% sooner"; }
        if (t == TT_CRYO) { dn = "FREEZE"; rn = "CHILL"; dd = "Freezes 12% more water per second"; rd = "Freezes 8% faster per rank"; }
        if (t == TT_SEED) { dn = "SEEDS"; dd = "Seeds 12% more water per blast"; }
        float R1 = 42, R2 = 70, R3 = 98;
        float ang[7];
        float sg = t == TT_SEED ? -1.f : 1.f;
        for (int i = 0; i < 7; i++) ang[i] = sg * (-PI / 2 + i * (2 * PI / 7));
        snprintf(k, sizeof k, "%s_dmg", TKEY[t]);
        int dmg = addn(k, dn, dd, CUR_SCRAP, 8, 40 * f, 1.35f, unl, -1, cx + cosf(ang[0]) * R1, cy + sinf(ang[0]) * R1, SH_STAT, EF_TDMG, t, 0.12f);
        snprintf(k, sizeof k, "%s_rate", TKEY[t]);
        int rate = addn(k, rn, rd, CUR_SCRAP, 6, 45 * f, 1.4f, unl, -1, cx + cosf(ang[1]) * R1, cy + sinf(ang[1]) * R1, SH_STAT, EF_TRATE, t, 0.08f);
        snprintf(k, sizeof k, "%s_rng", TKEY[t]);
        int rng = addn(k, "RANGE", "Range +7% per rank", CUR_SCRAP, 5, 50 * f, 1.4f, unl, -1, cx + cosf(ang[2]) * R1, cy + sinf(ang[2]) * R1, SH_STAT, EF_TRANGE, t, 0.07f);
        snprintf(k, sizeof k, "%s_cnt", TKEY[t]);
        snprintf(nm, sizeof nm, "+1 %s", TT_NAME[t]);
        int cnt = addn(k, nm, "Place one more per level", CUR_SCRAP, 2, 110 * f, 2.2f, unl, -1, cx + cosf(ang[3]) * R1, cy + sinf(ang[3]) * R1, SH_STAT, EF_TCOUNT, t, 1);
        snprintf(k, sizeof k, "%s_hp", TKEY[t]);
        int hp = addn(k, "PLATING", "Turret HP +25% per rank", CUR_SCRAP, 4, 40 * f, 1.4f, unl, -1, cx + cosf(ang[4]) * R1, cy + sinf(ang[4]) * R1, SH_STAT, EF_THP, t, 0.25f);
        snprintf(k, sizeof k, "%s_s1", TKEY[t]);
        int s1 = addn(k, TSPEC[t].n1, TSPEC[t].d1, CUR_SCRAP, TSPEC[t].m1, 110 * f, 1.45f, unl, -1, cx + cosf(ang[5]) * R1, cy + sinf(ang[5]) * R1, SH_STAT, EF_TS1, t, TSPEC[t].v1);
        snprintf(k, sizeof k, "%s_s2", TKEY[t]);
        int s2 = addn(k, TSPEC[t].n2, TSPEC[t].d2, CUR_SCRAP, TSPEC[t].m2, 120 * f, 1.5f, unl, -1, cx + cosf(ang[6]) * R1, cy + sinf(ang[6]) * R1, SH_STAT, EF_TS2, t, TSPEC[t].v2);
        if (t == TT_REPEATER) { repRate = rate; repRng = rng; repHp = hp; }
        snprintf(k, sizeof k, "%s_dmg2", TKEY[t]);
        int dmg2 = addn(k, t == TT_GUST ? "HURRICANE" : "HEAVY", t == TT_GUST ? "Push strength +20% per rank" : "Damage +20% per rank", CUR_SCRAP, 5, 260 * f, 1.4f, dmg, -1, cx + cosf(ang[0]) * R2, cy + sinf(ang[0]) * R2, SH_STAT, EF_TDMG, t, 0.20f);
        snprintf(k, sizeof k, "%s_rate2", TKEY[t]);
        int rate2 = addn(k, "OVERCLOCK", t == TT_SCORCHER || t == TT_GUST || t == TT_CRYO ? "Output +12% per rank" : "Fire rate +12% per rank", CUR_SCRAP, 4, 260 * f, 1.45f, rate, -1, cx + cosf(ang[1]) * R2, cy + sinf(ang[1]) * R2, SH_STAT, EF_TRATE, t, 0.12f);
        snprintf(k, sizeof k, "%s_rng2", TKEY[t]);
        int rng2 = addn(k, "LONG REACH", "Range +10% per rank", CUR_SCRAP, 3, 280 * f, 1.5f, rng, -1, cx + cosf(ang[2]) * R2, cy + sinf(ang[2]) * R2, SH_STAT, EF_TRANGE, t, 0.10f);
        snprintf(k, sizeof k, "%s_cnt2", TKEY[t]);
        snprintf(nm, sizeof nm, "LOGISTICS");
        addn(k, nm, "Place one more per level", CUR_SCRAP, 1, 900 * f, 2.0f, cnt, -1, cx + cosf(ang[3]) * R2, cy + sinf(ang[3]) * R2, SH_STAT, EF_TCOUNT, t, 1);
        snprintf(k, sizeof k, "%s_hp2", TKEY[t]);
        addn(k, "BULWARK", "Turret HP +40% per rank", CUR_SCRAP, 3, 260 * f, 1.5f, hp, -1, cx + cosf(ang[4]) * R2, cy + sinf(ang[4]) * R2, SH_STAT, EF_THP, t, 0.4f);
        float ba = (ang[5] + ang[6]) * 0.5f, bb = ang[6] + sg * (2 * PI / 7) * 0.5f;
        snprintf(k, sizeof k, "%s_ba", TKEY[t]);
        int bA = addn(k, TT_BUILD[t][1], TT_BUILD_DESC[t][1], CUR_STAR, 1, 2, 1, s1, -1, cx + cosf(ba) * R2, cy + sinf(ba) * R2, SH_BUILD, EF_TBUILD, t, 1);
        snprintf(k, sizeof k, "%s_bb", TKEY[t]);
        int bB = addn(k, TT_BUILD[t][2], TT_BUILD_DESC[t][2], CUR_STAR, 1, 2, 1, s2, -1, cx + cosf(bb) * R2, cy + sinf(bb) * R2, SH_BUILD, EF_TBUILD, t, 2);
        snprintf(k, sizeof k, "%s_bau", TKEY[t]);
        snprintf(nm, sizeof nm, "%s+", TT_BUILD[t][1]);
        addn(k, nm, "Strengthens this build by 25%", CUR_STAR, 1, 1, 1, bA, -1, cx + cosf(ba) * R3, cy + sinf(ba) * R3, SH_BUILD, EF_TBUILDUP, t, 1);
        snprintf(k, sizeof k, "%s_bbu", TKEY[t]);
        snprintf(nm, sizeof nm, "%s+", TT_BUILD[t][2]);
        addn(k, nm, "Strengthens this build by 25%", CUR_STAR, 1, 1, 1, bB, -1, cx + cosf(bb) * R3, cy + sinf(bb) * R3, SH_BUILD, EF_TBUILDUP, t, 2);
        if (t == TT_HOWITZER) {
            snprintf(k, sizeof k, "%s_turn", TKEY[t]);
            addn(k, "TRAVERSE", "Turns 25% faster per rank", CUR_SCRAP, 5, 150 * f, 1.45f, rng2, -1, cx + cosf(ang[3]) * R3, cy + sinf(ang[3]) * R3, SH_STAT, EF_TTURN, t, 0.25f);
            snprintf(k, sizeof k, "%s_fire", TKEY[t]);
            addn(k, "INCENDIARY", "Blasts set the zone on fire for 2s (+1s per rank)", CUR_SCRAP, 3, 300 * f, 1.5f, s1, -1, cx + cosf(ang[5]) * R2, cy + sinf(ang[5]) * R2, SH_STAT, EF_TINCEND, t, 1);
        }
        if (t == TT_REPEATER || t == TT_LANCE || t == TT_HOWITZER) {
            snprintf(k, sizeof k, "%s_rld", TKEY[t]);
            addn(k, "QUICK RELOAD", "Reloads 15% faster per rank", CUR_SCRAP, 3, 200 * f, 1.5f, rate2, -1, cx + cosf(ang[1]) * R3, cy + sinf(ang[1]) * R3, SH_STAT, EF_TRELOAD, t, 0.15f);
        }
        snprintf(k, sizeof k, "%s_mast", TKEY[t]);
        addn(k, "MASTERY", "+5% damage per rank. Never caps.", CUR_SCRAP, -1, 700 * f, 1.25f, dmg2, -1, cx + cosf(ang[0]) * R3, cy + sinf(ang[0]) * R3, SH_STAT, EF_TMASTERY, t, 0.05f);
    }
    {
        int t = TT_BASE;
        float cx = TCX[t], cy = TCY[t], f = TF[t], R1 = 42, R2 = 70, R3 = 98;
        float ang[7];
        for (int i = 0; i < 7; i++) ang[i] = -PI / 2 + i * (2 * PI / 7);
#define BP(a, r) cx + cosf(ang[a]) * (r), cy + sinf(ang[a]) * (r)
        int unl = addn("bas_unl", TT_NAME[t], TT_DESC[t], CUR_SEAL, 1, (float)TSEAL[t], 1, base, -1, cx, cy, SH_UNLOCK, EF_TUNLOCK, t, 1);
        int dmg = addn("bas_dmg", "DAMAGE", "Damage +12% per rank", CUR_SCRAP, 8, 40 * f, 1.35f, unl, -1, BP(4, R1), SH_STAT, EF_TDMG, t, 0.12f);
        int rate = addn("bas_rate", "FIRE RATE", "Fire rate +8% per rank", CUR_SCRAP, 6, 45 * f, 1.4f, unl, -1, BP(3, R1), SH_STAT, EF_TRATE, t, 0.08f);
        int rng = addn("bas_rng", "RANGE", "Range +7% per rank", CUR_SCRAP, 5, 50 * f, 1.4f, unl, -1, BP(5, R1), SH_STAT, EF_TRANGE, t, 0.07f);
        addn("bas_cnt", "WATCHTOWER", "+1 gun tower on the camp wall", CUR_SCRAP, 2, 400 * f, 2.2f, unl, -1, BP(2, R1), SH_STAT, EF_TCOUNT, t, 1);
        addn("bas_s1", TSPEC[t].n1, TSPEC[t].d1, CUR_SCRAP, TSPEC[t].m1, 110 * f, 1.45f, unl, -1, BP(6, R1), SH_STAT, EF_TS1, t, TSPEC[t].v1);
        addn("bas_s2", TSPEC[t].n2, TSPEC[t].d2, CUR_SCRAP, TSPEC[t].m2, 120 * f, 1.5f, unl, -1, BP(1, R1), SH_STAT, EF_TS2, t, TSPEC[t].v2);
        int dmg2 = addn("bas_dmg2", "HEAVY", "Damage +20% per rank", CUR_SCRAP, 5, 260 * f, 1.4f, dmg, -1, BP(4, R2), SH_STAT, EF_TDMG, t, 0.20f);
        int rate2 = addn("bas_rate2", "OVERCLOCK", "Fire rate +12% per rank", CUR_SCRAP, 4, 260 * f, 1.45f, rate, -1, BP(3, R2), SH_STAT, EF_TRATE, t, 0.12f);
        addn("bas_rng2", "LONG REACH", "Range +10% per rank", CUR_SCRAP, 3, 280 * f, 1.5f, rng, -1, BP(5, R2), SH_STAT, EF_TRANGE, t, 0.10f);
        addn("bas_rld", "QUICK RELOAD", "Reloads 15% faster per rank", CUR_SCRAP, 3, 200 * f, 1.5f, rate2, -1, BP(3, R3), SH_STAT, EF_TRELOAD, t, 0.15f);
        addn("bas_mast", "MASTERY", "+5% damage per rank. Never caps.", CUR_SCRAP, -1, 700 * f, 1.25f, dmg2, -1, BP(4, R3), SH_STAT, EF_TMASTERY, t, 0.05f);
#undef BP
    }
    int prevA = base;
    for (int a = 0; a < AB_COUNT; a++) {
        float cx = ACX[a], cy = ACY[a], f = AF[a];
        snprintf(k, sizeof k, "%s_unl", AKEY[a]);
        int unl = addn(k, AB_NAME[a], AB_DESC[a], CUR_SEAL, 1, (float)ASEAL[a], 1, prevA, -1, cx, cy, SH_UNLOCK, EF_AUNLOCK, a, 1);
        prevA = unl;
        float R1 = 34;
        snprintf(k, sizeof k, "%s_pow", AKEY[a]);
        int pw = addn(k, "POWER", a == AB_ICEDAM ? "Ice HP +25% per rank" : a == AB_BACKWASH ? "Push +25% per rank" : "Damage +25% per rank", CUR_SCRAP, 5, 60 * f, 1.4f, unl, -1, cx - R1, cy, SH_STAT, EF_APOW, a, 0.25f);
        snprintf(k, sizeof k, "%s_cd", AKEY[a]);
        int cd = addn(k, "COOLDOWN", "Cooldown -8% per rank", CUR_SCRAP, 5, 110 * f, 1.45f, unl, -1, cx + R1, cy, SH_STAT, EF_ACD, a, 0.08f);
        snprintf(k, sizeof k, "%s_rad", AKEY[a]);
        addn(k, a == AB_ICEDAM || a == AB_BACKWASH ? "DURATION" : "RADIUS", a == AB_ICEDAM ? "Longer wall, lasts longer (+12%)" : a == AB_BACKWASH ? "Lasts 12% longer" : "Radius +12% per rank", CUR_SCRAP, 4, 120 * f, 1.5f, unl, -1, cx, cy + R1, SH_STAT, EF_ARAD, a, 0.12f);
        snprintf(k, sizeof k, "%s_pow2", AKEY[a]);
        addn(k, "OVERLOAD", "Power +35% per rank", CUR_SCRAP, 3, 300 * f, 1.5f, pw, -1, cx - R1 * 1.6f, cy + R1 * 0.9f, SH_STAT, EF_APOW, a, 0.35f);
        snprintf(k, sizeof k, "%s_chg", AKEY[a]);
        addn(k, "TWIN CAST", "Holds a second charge", CUR_STAR, 1, 2, 1, cd, -1, cx + R1 * 1.6f, cy + R1 * 0.9f, SH_BUILD, EF_ACHG, a, 1);
    }
    NODES[findk("rep_unl")].rank = 1;
}

int node_ttype(int i) { Node *n = &NODES[i]; return (n->eff <= EF_TMASTERY || n->eff == EF_TRELOAD || n->eff == EF_TINCEND || n->eff == EF_TTURN) ? n->tt : -1; }
int node_build(int i) { Node *n = &NODES[i]; return (n->eff == EF_TBUILD || n->eff == EF_TBUILDUP) ? (int)n->val : -1; }

void tstat_base(int t, TStat *o) {
    memset(o, 0, sizeof *o);
    o->dmg = TBASE[t][0]; o->rate = TBASE[t][1]; o->range = TBASE[t][2]; o->hp = TBASE[t][3]; o->s1 = TBASE[t][4]; o->s2 = TBASE[t][5];
    if (t == TT_SCORCHER || t == TT_GUST) o->rate = 1;
}

float node_cost(int i) {
    Node *n = &NODES[i];
    if (n->cur != CUR_SCRAP) return n->c0;
    return floorf(n->c0 * 0.7f * powf(n->cm, (float)n->rank));
}

int node_available(int i) {
    Node *n = &NODES[i];
    for (int k = 0; k < 2; k++)
        if (n->par[k] >= 0 && NODES[n->par[k]].rank < 1) return 0;
    return 1;
}

int node_buy(int i) {
    Node *n = &NODES[i];
    if (n->maxr >= 0 && n->rank >= n->maxr) return 0;
    if (!node_available(i)) return 0;
    float c = node_cost(i);
    if (SV.cur[n->cur] + 1e-6 < c) return 0;
    SV.cur[n->cur] -= c;
    n->rank++;
    stats_compute();
    save_write();
    return 1;
}

const char *node_desc(int i, char *buf, int sz) {
    snprintf(buf, (size_t)sz, "%s", NODES[i].desc);
    return buf;
}

void stats_compute(void) {
    memset(&ST, 0, sizeof ST);
    ST.campHP = 1; ST.scrap = 1; ST.reinforce = 1; ST.wallHP = 700; ST.moveTime = 1; ST.grange = 1; ST.gdmg = 1;
    ST.landDur = 1; ST.walls = 2; ST.riprap = 1;
    float dm[TT_COUNT], rm[TT_COUNT], gm[TT_COUNT], hm[TT_COUNT], s1n[TT_COUNT], s2n[TT_COUNT];
    for (int t = 0; t < TT_COUNT; t++) {
        dm[t] = rm[t] = gm[t] = hm[t] = 1; s1n[t] = s2n[t] = 0;
        ST.t[t].count = TCOUNT0[t];
    }
    float wallMul = 1, woodMul = 1;
    int woodN = 0;
    for (int a = 0; a < AB_COUNT; a++) { ST.a[a].power = 1; ST.a[a].cd = 1; ST.a[a].radius = 1; ST.a[a].charges = 1; }
    for (int i = 0; i < NNODES; i++) {
        Node *n = &NODES[i];
        if (n->rank <= 0) continue;
        float r = (float)n->rank, v = n->val;
        int t = n->tt;
        switch (n->eff) {
        case EF_TUNLOCK: ST.t[t].unlocked = 1; break;
        case EF_TDMG: dm[t] += v * r; break;
        case EF_TRATE: rm[t] += v * r; break;
        case EF_TRANGE: gm[t] += v * r; break;
        case EF_TCOUNT: ST.t[t].count += (int)(v * r); break;
        case EF_THP: hm[t] += v * r; break;
        case EF_TS1: s1n[t] += r; break;
        case EF_TS2: s2n[t] += r; break;
        case EF_TBUILD: ST.t[t].buildOwned[(int)v] = 1; break;
        case EF_TBUILDUP: ST.t[t].buildUp[(int)v] = 1; break;
        case EF_TMASTERY: ST.t[t].mastery += v * r; break;
        case EF_AUNLOCK: ST.a[t].unlocked = 1; break;
        case EF_APOW: ST.a[t].power += v * r; break;
        case EF_ACD: ST.a[t].cd *= powf(1.f - v, r); break;
        case EF_ARAD: ST.a[t].radius += v * r; break;
        case EF_ACHG: ST.a[t].charges += 1; break;
        case EF_CAMPHP: ST.campHP += v * r; break;
        case EF_SCRAP: ST.scrap += v * r; break;
        case EF_REINF: ST.reinforce += v * r; break;
        case EF_WALLS: ST.walls += (int)(v * r); break;
        case EF_WALLHP: wallMul += v * r; break;
        case EF_MOVE: ST.moveTime *= powf(1.f - v, r); break;
        case EF_SANDBAG: ST.sandbag += v * r; break;
        case EF_GRANGE: ST.grange += v * r; break;
        case EF_GDMG: ST.gdmg += v * r; break;
        case EF_REGEN: ST.regen += v * r; break;
        case EF_BOUNTY: ST.bounty += v * r; break;
        case EF_LANDDUR: ST.landDur += v * r; break;
        case EF_HEADSTART: ST.headStart = 1; break;
        case EF_AUTOAIM: ST.autoAim = 1; break;
        case EF_DEEP: ST.deep = 1; break;
        case EF_SECONDWIND: ST.secondWind = 1; break;
        case EF_WOOD: ST.woodWalls += 2; break;
        case EF_WOODN: woodN += (int)(v * r); break;
        case EF_WOODHP: woodMul += v * r; break;
        case EF_FIELD: ST.field = 1; break;
        case EF_TRELOAD: ST.t[t].reload += n->rank; break;
        case EF_TINCEND: ST.t[t].incend = 1.f + r; break;
        case EF_TTURN: ST.t[t].turn = v * r; break;
        }
    }
    ST.riprap = wallMul;
    if (ST.woodWalls) ST.woodWalls += woodN;
    ST.woodHP = 260.f * woodMul;
    for (int t = 0; t < TT_COUNT; t++) {
        TStat *s = &ST.t[t];
        s->buildOwned[0] = 1;
        s->dmg = TBASE[t][0] * dm[t] * ST.gdmg * (1 + s->mastery);
        s->rate = TBASE[t][1] * rm[t];
        s->range = TBASE[t][2] * gm[t] * ST.grange;
        s->hp = TBASE[t][3] * hm[t];
        s->s1 = TBASE[t][4];
        s->s2 = TBASE[t][5];
        if (t == TT_SCORCHER || t == TT_GUST) { s->dmg *= rm[t]; s->rate = 1; }
        const Spec *sp = &TSPEC[t];
        switch (t) {
        case TT_REPEATER: s->s1 += sp->v1 * s1n[t]; s->s2 += sp->v2 * s2n[t]; break;
        case TT_SCORCHER: s->s1 *= 1 + sp->v1 * s1n[t]; s->s2 += sp->v2 * s2n[t]; break;
        case TT_ARC: s->s1 += sp->v1 * s1n[t]; s->s2 += sp->v2 * s2n[t]; break;
        case TT_LANCE: s->s1 += sp->v1 * s1n[t]; s->s2 += sp->v2 * s2n[t]; break;
        case TT_GUST: s->s1 *= 1 + sp->v1 * s1n[t]; s->dmg *= 1 + sp->v2 * s2n[t]; break;
        case TT_HOWITZER: s->s1 *= 1 + sp->v1 * s1n[t]; s->s2 = fminf(0.5f, sp->v2 * s2n[t]); break;
        case TT_SINGULARITY: s->s1 *= 1 + sp->v1 * s1n[t]; s->s2 *= 1 + sp->v2 * s2n[t]; break;
        case TT_CRYO: s->s1 += sp->v1 * s1n[t]; s->s2 *= 1 + sp->v2 * s2n[t]; break;
        case TT_SEED: s->s1 += sp->v1 * s1n[t]; s->s2 *= fmaxf(0.4f, 1 - sp->v2 * s2n[t]); break;
        case TT_BASE: s->s1 += sp->v1 * s1n[t]; s->s2 += sp->v2 * s2n[t]; break;
        }
        if (ST.deep && t != TT_BASE) s->count += 1;
    }
    ST.sandbag = fminf(ST.sandbag, 0.5f);
}

static void data_path(char *buf, int n, const char *file) {
#ifdef _WIN32
    const char *ad = getenv("APPDATA");
    if (!ad) ad = ".";
    snprintf(buf, (size_t)n, "%s\\Floodline", ad);
    _mkdir(buf);
    snprintf(buf, (size_t)n, "%s\\Floodline\\%s", ad, file);
#else
    const char *hd = getenv("HOME");
    if (!hd) hd = ".";
    snprintf(buf, (size_t)n, "%s/.floodline", hd);
    mkdir(buf, 0755);
    snprintf(buf, (size_t)n, "%s/.floodline/%s", hd, file);
#endif
}
int g_slot = 1;
static void slot_path(char *buf, int n, int slot) {
    char f[32];
    snprintf(f, sizeof f, "save%d.txt", slot);
    data_path(buf, n, f);
}

double g_playSecs;
static void pt_path(char *buf, int n, int slot) {
    char f[32];
    snprintf(f, sizeof f, "playtime%d.txt", slot);
    data_path(buf, n, f);
}
static double pt_read(int slot) {
    char p[512];
    pt_path(p, sizeof p, slot);
    FILE *f = fopen(p, "r");
    double v = 0;
    if (f) {
        if (fscanf(f, "%lf", &v) != 1 || v < 0 || v > 1e9) v = 0;
        fclose(f);
    }
    return v;
}
void playtime_load(void) { g_playSecs = pt_read(g_slot); }
void playtime_save(void) {
    char p[512];
    pt_path(p, sizeof p, g_slot);
    FILE *f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "%.1f\n", g_playSecs);
    fclose(f);
}

void save_defaults(void) {
    memset(&SV, 0, sizeof SV);
    SV.volMaster = 0.8f; SV.volSfx = 0.8f; SV.volAmb = 0.6f; SV.volMusic = 0.6f;
    SV.shake = 1;
}

static void settings_write(void) {
    char path[512];
    data_path(path, sizeof path, "settings.txt");
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "set %.3f %.3f %.3f %d %d %d\n", SV.volMaster, SV.volSfx, SV.volAmb, SV.fullscreen, SV.showFps, SV.shake);
    fprintf(f, "mus %.3f\n", SV.volMusic);
    fprintf(f, "slot %d\n", g_slot);
    fclose(f);
}

void save_write(void) {
    settings_write();
    char path[512];
    slot_path(path, sizeof path, g_slot);
    char tmp[540];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "v 2\n");
    fprintf(f, "cur %.3f %.0f %.0f\n", SV.cur[0], SV.cur[1], SV.cur[2]);
    for (int l = 0; l < NLEVELS; l++)
        fprintf(f, "lv %d %d %d %d %d %d %d %.3f %.3f %.3f\n", l, SV.clr[l][0], SV.clr[l][1], SV.clr[l][2], SV.perf[l][0], SV.perf[l][1], SV.perf[l][2], SV.best[l][0], SV.best[l][1], SV.best[l][2]);
    for (int i = 0; i < NNODES; i++)
        if (NODES[i].rank > 0) fprintf(f, "node %s %d\n", NODES[i].key, NODES[i].rank);
    fprintf(f, "bsel");
    for (int t = 0; t < TT_COUNT; t++) fprintf(f, " %d", SV.buildSel[t]);
    fprintf(f, "\n");
    fprintf(f, "stat %.0f %d %d %d\n", SV.totalKilled, SV.milestones, SV.dev, SV.seenTips);
    fprintf(f, "asel");
    for (int t = 0; t < TT_COUNT; t++) fprintf(f, " %d", SV.aimSel[t]);
    fprintf(f, "\n");
    for (int e = 0; e < NEND; e++)
        if (SV.endBest[e] || SV.endMs[e]) fprintf(f, "end %d %d %d\n", e, SV.endBest[e], SV.endMs[e]);
    fclose(f);
    remove(path);
    rename(tmp, path);
}

static void parse_file(const char *path, int progress, int settings) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[512];
    int ver = 1;
    while (fgets(line, sizeof line, f)) {
        char key[64];
        int a, b, c, d, e, g, h;
        float x, y, z;
        double dd;
        if (sscanf(line, "v %d", &a) == 1) ver = a;
        else if (sscanf(line, "mus %f", &x) == 1) { if (settings) SV.volMusic = clampf(x, 0, 1); }
        else if (sscanf(line, "slot %d", &a) == 1) { if (settings && a >= 1 && a <= 3) g_slot = a; }
        else if (sscanf(line, "set %f %f %f %d %d %d", &x, &y, &z, &a, &b, &c) == 6) {
            if (settings) { SV.volMaster = x; SV.volSfx = y; SV.volAmb = z; SV.fullscreen = a; SV.showFps = b; SV.shake = c; }
        } else if (!progress) continue;
        else if (sscanf(line, "cur %lf %f %f", &dd, &x, &y) == 3) { SV.cur[0] = dd; SV.cur[1] = x; SV.cur[2] = y; }
        else if (sscanf(line, "lv %d %d %d %d %d %d %d %f %f %f", &a, &b, &c, &d, &e, &g, &h, &x, &y, &z) == 10) {
            if (ver < 2 && a == 18) a = LV_NILE;
            if (a >= 0 && a < NLEVELS) {
                SV.clr[a][0] = (uint8_t)b; SV.clr[a][1] = (uint8_t)c; SV.clr[a][2] = (uint8_t)d;
                SV.perf[a][0] = (uint8_t)e; SV.perf[a][1] = (uint8_t)g; SV.perf[a][2] = (uint8_t)h;
                SV.best[a][0] = x; SV.best[a][1] = y; SV.best[a][2] = z;
            }
        } else if (sscanf(line, "node %63s %d", key, &a) == 2) {
            int i = findk(key);
            if (i >= 0) {
                if (NODES[i].maxr >= 0 && a > NODES[i].maxr) a = NODES[i].maxr;
                NODES[i].rank = a;
            }
        } else if (!strncmp(line, "asel", 4)) {
            char *p = line + 4;
            for (int t = 0; t < TT_COUNT; t++) {
                SV.aimSel[t] = (int)strtol(p, &p, 10);
                if (SV.aimSel[t] < 0 || SV.aimSel[t] > AIM_COUNT) SV.aimSel[t] = 0;
            }
        } else if (!strncmp(line, "bsel", 4)) {
            char *p = line + 4;
            for (int t = 0; t < TT_COUNT; t++) {
                SV.buildSel[t] = (int)strtol(p, &p, 10);
                if (SV.buildSel[t] < 0 || SV.buildSel[t] > 2) SV.buildSel[t] = 0;
            }
        } else if (sscanf(line, "stat %lf %d %d %d", &dd, &a, &b, &c) == 4) {
            SV.totalKilled = dd; SV.milestones = a; SV.dev = b; SV.seenTips = c;
        } else if (sscanf(line, "end %d %d %d", &a, &b, &c) == 3) {
            if (a >= 0 && a < NEND) { SV.endBest[a] = b > 0 ? b : 0; SV.endMs[a] = (uint8_t)(c & 7); }
        }
    }
    fclose(f);
}

static void progress_load(void) {
    char path[512];
    slot_path(path, sizeof path, g_slot);
    parse_file(path, 1, 0);
    int r = findk("rep_unl");
    if (r >= 0 && NODES[r].rank < 1) NODES[r].rank = 1;
    SV.dev = 0;
}

void save_read(void) {
    save_defaults();
    char sp[512], old[512];
    data_path(sp, sizeof sp, "settings.txt");
    data_path(old, sizeof old, "save.txt");
    FILE *t = fopen(sp, "r");
    if (t) { fclose(t); parse_file(sp, 0, 1); }
    else parse_file(old, 0, 1);
    char s1[512];
    slot_path(s1, sizeof s1, 1);
    FILE *a = fopen(s1, "r"), *b = fopen(old, "r");
    if (a) fclose(a);
    if (b) fclose(b);
    if (!a && b) {
        int keep = g_slot;
        g_slot = 1;
        parse_file(old, 1, 0);
        save_write();
        char op[512], np[512];
        data_path(op, sizeof op, "playtime.txt");
        pt_path(np, sizeof np, 1);
        FILE *o = fopen(op, "r");
        if (o) {
            double v = 0;
            if (fscanf(o, "%lf", &v) == 1) { FILE *n = fopen(np, "w"); if (n) { fprintf(n, "%.1f\n", v); fclose(n); } }
            fclose(o);
            remove(op);
        }
        remove(old);
        g_slot = keep;
        save_defaults();
        parse_file(sp, 0, 1);
        tree_build();
    }
    progress_load();
}

static void progress_reset(void) {
    float vm = SV.volMaster, vs = SV.volSfx, va = SV.volAmb, vu = SV.volMusic;
    int fs = SV.fullscreen, sh = SV.shake, fp = SV.showFps;
    save_defaults();
    SV.volMaster = vm; SV.volSfx = vs; SV.volAmb = va; SV.volMusic = vu;
    SV.fullscreen = fs; SV.shake = sh; SV.showFps = fp;
    tree_build();
    progress_load();
    stats_compute();
}

void save_switch(int slot) {
    if (slot < 1 || slot > 3) return;
    save_write();
    playtime_save();
    g_slot = slot;
    progress_reset();
    playtime_load();
    save_write();
}

void save_wipe(int slot) {
    char p[512];
    slot_path(p, sizeof p, slot);
    remove(p);
    pt_path(p, sizeof p, slot);
    remove(p);
    if (slot == g_slot) {
        progress_reset();
        g_playSecs = 0;
        settings_write();
    }
}

int save_peek(int slot, SlotInfo *o) {
    memset(o, 0, sizeof *o);
    char p[512];
    slot_path(p, sizeof p, slot);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    char line[512];
    int ver = 1;
    while (fgets(line, sizeof line, f)) {
        int a, b, c, d, e, g, h;
        float x, y, z;
        double dd;
        if (sscanf(line, "v %d", &a) == 1) ver = a;
        else if (sscanf(line, "cur %lf %f %f", &dd, &x, &y) == 3) { o->scrap = dd; o->seals = (int)x; o->stars = (int)y; }
        else if (sscanf(line, "lv %d %d %d %d %d %d %d %f %f %f", &a, &b, &c, &d, &e, &g, &h, &x, &y, &z) == 10) {
            if (ver < 2 && a == 18) a = LV_NILE;
            if (a >= 0 && a < NLEVELS) {
                if (b) o->cleared++;
                o->badges += b + c + d + e + g + h;
                if (b && a + 1 > o->furthest) o->furthest = a + 1;
            }
        } else if (sscanf(line, "end %d %d %d", &a, &b, &c) == 3) { if (b > o->endBest) o->endBest = b; }
        else if (!strncmp(line, "node ", 5)) o->nodes++;
    }
    fclose(f);
    o->secs = pt_read(slot);
    o->used = 1;
    return 1;
}

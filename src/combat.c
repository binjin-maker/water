#include "game.h"

Game G;
Stats ST;

const char *TT_NAME[TT_COUNT] = {"REPEATER", "SCORCHER", "ARC COIL", "LANCE", "GUST", "HOWITZER", "SINGULARITY", "CRYOGEN", "SEEDER", "BASE TURRET"};
const char *TT_BUILD[TT_COUNT][3] = {
    {"STANDARD", "MINIGUN", "SCATTERGUN"},
    {"STANDARD", "INFERNO", "NAPALM"},
    {"STANDARD", "STORM COIL", "OVERCHARGE"},
    {"STANDARD", "PRISM", "PHASE"},
    {"STANDARD", "CYCLONE", "GALE"},
    {"STANDARD", "CLUSTER", "SIEGE"},
    {"STANDARD", "EVENT HORIZON", "QUASAR"},
    {"STANDARD", "GLACIER", "SLEET"},
    {"STANDARD", "OVERGROWTH", "SPORES"},
    {"WATCHTOWER", "", ""},
};
const char *TT_BUILD_DESC[TT_COUNT][3] = {
    {"Balanced rapid fire.", "Fire rate x2.2, damage x0.65.", "6-pellet spread, short range."},
    {"Steady cone of fire.", "Cone x1.7, burn x1.3, range x0.85.", "Sets drops on fire. Range x1.25."},
    {"Chains through nearby drops.", "Double the chains, damage x0.75.", "Damage x2.6, stalls drops, half chains."},
    {"One beam, stops at walls.", "Splits into 3 beams.", "Passes through walls. Damage x1.4."},
    {"Pushes water away in a cone.", "Blows outward in every direction.", "Range x2, push x1.5, narrow cone."},
    {"One heavy shell.", "Shell bursts into 5 bomblets.", "Radius x1.6, damage x1.6, slower."},
    {"Pulls and swallows the flood.", "Pull radius x1.5, lasts x1.5 longer.", "Collapses in a blast. Faster cycle."},
    {"Sprays a cone of frost.", "Wide cone. Ice lasts 60% longer.", "Long narrow jet. Range x1.6."},
    {"Shotgun blast of 7 seeds.", "5 big seeds that grow 40% faster.", "12 small seeds per blast."},
    {"A small gun on a watchtower.", "", ""},
};
const char *TT_DESC[TT_COUNT] = {
    "Cheap, fast pellets. Each hit splashes a few drops.",
    "Short flame cone. Boils every drop it touches.",
    "Zaps a drop, then chains through its neighbours.",
    "Aimed beam. Hits every drop in a line until a wall.",
    "Aimed fan. No damage - pushes the flood back.",
    "Lobs shells into the densest water.",
    "Opens a void at an aimed spot that swallows water.",
    "Frost cone. Freezes water into ice that melts.",
    "Seed shotgun: slows water, grows grass. Not lava.",
    "A watchtower gun on your camp wall. Fires like a small Repeater.",
};
const int TT_AIMED[TT_COUNT] = {0, 0, 0, 1, 1, 0, 2, 0, 0, 0};
const char *AB_NAME[AB_COUNT] = {"METEOR", "ICE DAM", "SKYBOLT", "BACKWASH"};
const char *AB_DESC[AB_COUNT] = {
    "Drop a meteor that vaporises a patch of flood.",
    "Drag to raise a wall of ice that melts away.",
    "Lightning that forks through hundreds of drops.",
    "Shove the whole flood back the way it came.",
};
static const float AB_CD[AB_COUNT] = {22, 28, 30, 60};
float ability_cd_max(int ab) { return AB_CD[ab] * ST.a[ab].cd; }

static float turn_to(float a, float b, float mx) {
    float d = b - a;
    while (d > PI) d -= 2 * PI;
    while (d < -PI) d += 2 * PI;
    if (d > mx) d = mx;
    if (d < -mx) d = -mx;
    return a + d;
}

void fx_add(float x, float y, float vx, float vy, float life, uint32_t col, int kind) {
    if (G.nfx >= MAXFX) return;
    Fx *f = &G.fx[G.nfx++];
    f->x = x; f->y = y; f->vx = vx; f->vy = vy; f->life = f->lifeMax = life; f->col = col; f->kind = kind;
    f->ph = frand() * 2 * PI;
}
void ring_add(float x, float y, float r, float life, int kind) {
    if (G.nrg >= MAXRING) return;
    Ring *g = &G.rg[G.nrg++];
    g->x = x; g->y = y; g->r = r; g->life = g->lifeMax = life; g->kind = kind;
}
void line_add(float x0, float y0, float x1, float y1, float life, uint32_t col, int kind) {
    if (G.nln >= MAXLINE) return;
    Line *l = &G.ln[G.nln++];
    l->x0 = x0; l->y0 = y0; l->x1 = x1; l->y1 = y1; l->life = l->lifeMax = life; l->col = col; l->kind = kind;
    l->seed = (int)(xr() & 0xFFFF);
}

static int fxBudget;
static void steam(float x, float y) {
    if (fxBudget <= 0) return;
    fxBudget--;
    fx_add(x + frands(), y + frands(), frands() * 6, -6 - frand() * 10, 0.6f + frand() * 0.6f, RGBA(230, 236, 240, 200), 1);
}
static void spray(float x, float y) {
    if (fxBudget <= 0) return;
    fxBudget--;
    fx_add(x, y, frands() * 30, frands() * 30, 0.25f + frand() * 0.2f, RGBA(200, 236, 255, 255), 2);
}

static int curHT = HT_BLAST;
static float curHA = 0;
static void heat_set(int t, float a) { curHT = t; curHA = a; }
static int dmg_pix(int p, float d, int src, float lavam, float ignite, int slow, int *steamed) {
    int k = 0;
    for (int i = S->head[p]; i >= 0; i = S->nxt[i]) {
        if (!S->alive[i]) continue;
        if (curHA > 0) {
            if (curHT == HT_FIRE) { float h = S->heat[i] + curHA; S->heat[i] = h > 1 ? 1 : h; S->htype[i] = HT_FIRE; }
            else if (S->heat[i] < curHA) { S->heat[i] = curHA; S->htype[i] = (uint8_t)curHT; }
        }
        int lv = S->pt[i] == PT_LAVA;
        if (ignite > 0 && !lv && S->burn[i] <= 0 && frand() < ignite) S->burn[i] = 3.f;
        if (slow) { S->vx[i] *= 0.1f; S->vy[i] *= 0.1f; }
        if (dmg_particle(i, lv ? d * lavam : d, src)) {
            k++;
            if (steamed && *steamed > 0 && frand() < 0.08f) { (*steamed)--; steam(S->px[i], S->py[i]); }
        }
    }
    return k;
}

static float diskFall = 0.5f;
static int dmg_disk(float cx, float cy, float r, float d, int src, float lavam, float push, int vis) {
    int x0 = clampi((int)(cx - r), 0, MW - 1), x1 = clampi((int)(cx + r), 0, MW - 1);
    int y0 = clampi((int)(cy - r), 0, MH - 1), y1 = clampi((int)(cy + r), 0, MH - 1);
    int k = 0, st = vis;
    float r2 = r * r;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d2 = dx * dx + dy * dy;
            if (d2 > r2) continue;
            int p = y * MW + x;
            if (S->head[p] < 0) continue;
            float dd = sqrtf(d2);
            float f = 1.f - diskFall * dd / r;
            if (push > 0 && dd > 0.1f)
                for (int i = S->head[p]; i >= 0; i = S->nxt[i]) {
                    S->vx[i] += dx / dd * push * f;
                    S->vy[i] += dy / dd * push * f;
                }
            k += dmg_pix(p, d * f, src, lavam, 0, 0, &st);
        }
    return k;
}

static int find_first(float x, float y, float rmin, float rmax, float *tx, float *ty) {
    int c0 = clampi((int)((x - rmax) / GS), 0, GW - 1), c1 = clampi((int)((x + rmax) / GS), 0, GW - 1);
    int r0 = clampi((int)((y - rmax) / GS), 0, GH - 1), r1 = clampi((int)((y + rmax) / GS), 0, GH - 1);
    float best = 1e9f, r2a = rmin * rmin, r2b = rmax * rmax;
    int step = rmax > 120 ? 2 : 1;
    for (int cy = r0; cy <= r1; cy += step)
        for (int cx = c0; cx <= c1; cx += step) {
            int c = cy * GW + cx;
            if (S->g[c].n < 0.5f) continue;
            float px = cx * GS + 1.f, py = cy * GS + 1.f;
            float d2 = sq(px - x) + sq(py - y);
            if (d2 > r2b || d2 < r2a) continue;
            float n = S->g[c].n;
            float dv = S->dist[(int)py * MW + (int)px] - 5.f * (n > 7.f ? 7.f : n);
            if (dv < best) { best = dv; *tx = px; *ty = py; }
        }
    return best < 1e9f;
}

static float dense_best(float x, float y, float rmin, float rmax, float *tx, float *ty) {
    int c0 = clampi((int)((x - rmax) / GS), 1, GW - 2), c1 = clampi((int)((x + rmax) / GS), 1, GW - 2);
    int r0 = clampi((int)((y - rmax) / GS), 1, GH - 2), r1 = clampi((int)((y + rmax) / GS), 1, GH - 2);
    float best = 0, r2a = rmin * rmin, r2b = rmax * rmax;
    for (int cy = r0; cy <= r1; cy += 2)
        for (int cx = c0; cx <= c1; cx += 2) {
            int c = cy * GW + cx;
            float n = S->g[c].n;
            if (n < 0.5f) continue;
            float px = cx * GS + 1.f, py = cy * GS + 1.f;
            float d2 = sq(px - x) + sq(py - y);
            if (d2 > r2b || d2 < r2a) continue;
            float sc = n + S->g[c - 1].n + S->g[c + 1].n + S->g[c - GW].n + S->g[c + GW].n;
            sc *= 1.f + 0.3f / (1.f + S->dist[(int)py * MW + (int)px] * 0.01f);
            if (sc > best) { best = sc; *tx = px; *ty = py; }
        }
    return best;
}
static int find_dense(float x, float y, float rmin, float rmax, float *tx, float *ty) { return dense_best(x, y, rmin, rmax, tx, ty) > 0; }

static int particle_near(float x, float y, int r) {
    int bx = (int)x, by = (int)y;
    for (int rr = 0; rr <= r; rr++)
        for (int dy = -rr; dy <= rr; dy++)
            for (int dx = -rr; dx <= rr; dx++) {
                if (abs(dx) != rr && abs(dy) != rr) continue;
                int xx = bx + dx, yy = by + dy;
                if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) continue;
                for (int i = S->head[yy * MW + xx]; i >= 0; i = S->nxt[i])
                    if (S->alive[i]) return i;
            }
    return -1;
}

static void turret_finalize_fall(int ti) {
    Turret *t = &G.tur[ti];
    for (int y = t->fy; y < t->fy + TFOOT; y++)
        for (int x = t->fx; x < t->fx + TFOOT; x++) {
            int p = y * MW + x;
            if (S->solid[p] == SO_TURRET && S->obj[p] == ti) {
                S->solid[p] = 0;
                S->obj[p] = -1;
                if (!S->land[p]) S->h[p] = S->fl[p];
                terrain_dirty(p);
            }
        }
    for (int cy = t->fy >> 1; cy <= (t->fy + TFOOT) >> 1 && cy < GH; cy++)
        for (int cx = t->fx >> 1; cx <= (t->fx + TFOOT) >> 1 && cx < GW; cx++) sim_cell_update(cx, cy);
    t->alive = 0;
}

static void turret_start_fall(int ti, int drowned) {
    Turret *t = &G.tur[ti];
    if (t->fall > 0) return;
    t->fall = 0.0001f;
    t->drowned = drowned;
    G.lost[t->type]++;
    sfx_play(SFX_FALL);
    ring_add(t->x, t->y, 10, 0.8f, 1);
    for (int k = 0; k < 24; k++) fx_add(t->x + frands() * 5, t->y + frands() * 5, frands() * 25, frands() * 25, 0.5f + frand() * 0.4f, RGBA(210, 240, 255, 255), 2);
}

void on_collapse(int p) {
    if (S->solid[p] == SO_TURRET) {
        int id = S->obj[p];
        if (id >= 0 && id < MAXTUR) G.tur[id].footCheck = 1;
    }
    int cx = (p % MW) >> 1, cy = (p / MW) >> 1;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int xx = cx + dx, yy = cy + dy;
            if (xx < 0 || yy < 0 || xx >= GW || yy >= GH) continue;
            uint8_t *m = &S->mud[yy * GW + xx];
            int v = *m + (dx || dy ? 40 : 110);
            *m = (uint8_t)(v > 255 ? 255 : v);
        }
    if ((xr() & 3) == 0 && G.nfx < MAXFX - 100) {
        float x = (float)(p % MW) + 0.5f, y = (float)(p / MW) + 0.5f;
        fx_add(x, y, frands() * 10, frands() * 10, 0.5f + frand() * 0.3f, (xr() & 1) ? RGBA(120, 92, 60, 255) : RGBA(150, 118, 78, 255), 5);
    }
}

void obj_impact(int so, int id, int pix, float sp, int lava) {
    if (so == SO_TURRET) {
        if (id < 0 || id >= MAXTUR) return;
        Turret *t = &G.tur[id];
        if (!t->alive || t->fall > 0) return;
        t->hp -= sp * 0.0014f * (lava ? 6.f : 1.f);
        t->hitT = 0.15f;
        S->dur[pix] -= sp * 0.4f * erod_of(S->mat[pix]) * S->erosionMult * (S->reinf[pix] ? 0.18f : 1.f);
        if (S->dur[pix] <= 0 && S->land[pix]) terrain_collapse(pix);
    } else {
        if (id < 0 || id >= MAXWALLS) return;
        Wall *w = &G.walls[id];
        if (!w->alive) return;
        w->hp -= sp * 0.00022f * (lava ? 4.f : 1.f) * (so == SO_ICE ? (lava ? 3.f : 1.f) : 2.f) * (w->dam ? 0.35f : 1.f);
        w->hitT = 0.1f;
        uint32_t dc = so == SO_BARR ? RGBA(150, 104, 60, 255) : so == SO_ICE ? RGBA(214, 242, 255, 255) : RGBA(150, 150, 158, 255);
        if ((xr() & 255) == 0 && G.nfx < MAXFX - 100) {
            float px = (float)(pix % MW) + 0.5f, py = (float)(pix / MW) + 0.5f;
            fx_add(px, py, frands() * 14, frands() * 14, 0.5f + frand() * 0.4f, dc, 5);
        }
        int stg = w->hpMax > 0 ? (int)((1.f - w->hp / w->hpMax) * 4.f) : 0;
        if (stg > w->stage && stg < 4) {
            w->stage = stg;
            for (int k = 0; k < 10 + stg * 4 && w->n > 0; k++) {
                int q = w->pix[xr() % (uint32_t)w->n];
                fx_add((float)(q % MW) + 0.5f, (float)(q / MW) + 0.5f, frands() * 24, frands() * 24, 0.6f + frand() * 0.4f, dc, 5);
            }
            if (G.sfxCd[SFX_CRUMBLE] <= 0) { sfx_play(SFX_CRUMBLE); G.sfxCd[SFX_CRUMBLE] = 0.3f; }
        }
    }
}

int wall_at(int x, int y) {
    if (x < 0 || y < 0 || x >= MW || y >= MH) return -1;
    for (int r = 0; r <= 2; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) continue;
                int p = yy * MW + xx, so = S->solid[p];
                if (so == SO_WALL || so == SO_BARR || so == SO_ICE) return S->obj[p];
            }
    return -1;
}
int turret_at(int x, int y) {
    int best = -1;
    float bd = 8.5f * 8.5f;
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive || t->fall > 0) continue;
        float d = sq(x + 0.5f - t->x) + sq(y + 0.5f - t->y);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

int reinforce_bank(int x0, int y0, int x1, int y1) {
    float dx = (float)(x1 - x0), dy = (float)(y1 - y0), L2 = dx * dx + dy * dy;
    int bx0 = clampi((x0 < x1 ? x0 : x1) - 4, 0, MW - 1), bx1 = clampi((x0 > x1 ? x0 : x1) + 4, 0, MW - 1);
    int by0 = clampi((y0 < y1 ? y0 : y1) - 4, 0, MH - 1), by1 = clampi((y0 > y1 ? y0 : y1) + 4, 0, MH - 1);
    int cnt = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int y = by0; y <= by1; y++)
            for (int x = bx0; x <= bx1; x++) {
                int p = y * MW + x;
                if (!S->land[p] || S->mat[p] == MAT_ROCK || S->solid[p] == SO_ROCK) continue;
                float px = x - x0 + 0.f, py = y - y0 + 0.f, t = L2 > 0 ? clampf((px * dx + py * dy) / L2, 0, 1) : 0;
                if (sq(px - dx * t) + sq(py - dy * t) > 3.6f * 3.6f) continue;
                if (pass == 0) { cnt += !S->reinf[p]; continue; }
                if (S->reinf[p]) continue;
                S->reinf[p] = 1;
                S->dur[p] = (S->dur[p] + 30.f) * 3.f * ST.riprap;
                terrain_dirty(p);
            }
        if (pass == 0 && cnt < 10) return 0;
    }
    for (int k = 0; k < 16; k++) {
        float t = frand();
        fx_add(x0 + dx * t + frands() * 3, y0 + dy * t + frands() * 3, frands() * 10, frands() * 10, 0.5f, RGBA(150, 146, 140, 255), 5);
    }
    return cnt;
}

int wall_place(int x0, int y0, int x1, int y1, int type, int user, float hp, float life) { return wall_place_r(x0, y0, x1, y1, type, user, hp, life, 1.6f); }
int wall_place_r(int x0, int y0, int x1, int y1, int type, int user, float hp, float life, float rad) {
    int id = -1;
    for (int i = 0; i < MAXWALLS; i++)
        if (!G.walls[i].alive) { id = i; break; }
    if (id < 0) return -1;
    Wall *w = &G.walls[id];
    memset(w, 0, sizeof *w);
    float dx = (float)(x1 - x0), dy = (float)(y1 - y0), L2 = dx * dx + dy * dy;
    int R0 = (int)ceilf(rad) + 1;
    int bx0 = clampi((x0 < x1 ? x0 : x1) - R0, 0, MW - 1), bx1 = clampi((x0 > x1 ? x0 : x1) + R0, 0, MW - 1);
    int by0 = clampi((y0 < y1 ? y0 : y1) - R0, 0, MH - 1), by1 = clampi((y0 > y1 ? y0 : y1) + R0, 0, MH - 1);
    for (int y = by0; y <= by1 && w->n < WALLPIX; y++)
        for (int x = bx0; x <= bx1 && w->n < WALLPIX; x++) {
            float t = L2 > 0 ? ((x - x0) * dx + (y - y0) * dy) / L2 : 0;
            t = clampf(t, 0, 1);
            float qx = x0 + dx * t - x, qy = y0 + dy * t - y;
            if (qx * qx + qy * qy > rad * rad) continue;
            int p = y * MW + x;
            if (S->solid[p]) continue;
            int bad = 0;
            for (int k = 0; k < S->ncamp; k++)
                if (sq(x - S->cx[k]) + sq(y - S->cy[k]) < sq(S->cr[k] + 3)) bad = 1;
            if (bad) continue;
            w->pix[w->n++] = p;
        }
    if (w->n < 3) return -1;
    for (int k = 0; k < w->n; k++) {
        int p = w->pix[k];
        for (int i = S->head[p]; i >= 0; i = S->nxt[i]) S->alive[i] = 0;
        S->solid[p] = (uint8_t)type;
        S->obj[p] = (int16_t)id;
        terrain_dirty(p);
        sim_cell_update((p % MW) >> 1, (p / MW) >> 1);
    }
    w->alive = 1; w->type = type; w->user = user;
    w->hp = w->hpMax = hp;
    w->life = w->lifeMax = life;
    w->x0 = x0; w->y0 = y0; w->x1 = x1; w->y1 = y1;
    if (id >= G.nwalls) G.nwalls = id + 1;
    return id;
}

void wall_remove(int id) {
    Wall *w = &G.walls[id];
    if (!w->alive) return;
    for (int k = 0; k < w->n; k++) {
        int p = w->pix[k];
        if (S->obj[p] == id && S->solid[p] == w->type) {
            S->solid[p] = 0;
            S->obj[p] = -1;
            terrain_dirty(p);
            sim_cell_update((p % MW) >> 1, (p / MW) >> 1);
        }
    }
    w->alive = 0;
}

static void wall_break(int id) {
    Wall *w = &G.walls[id];
    if (w->type == SO_ICE && w->frz > 0 && w->n > 0) {
        int rel = (w->frz + 1) / 2;
        for (int k = 0; k < rel; k++) {
            int p = w->pix[xr() % (uint32_t)w->n];
            S->solid[p] = 0;
            sim_spawn((float)(p % MW) + frand(), (float)(p / MW) + frand(), frands() * 6, frands() * 6, w->frzHp, PT_WATER);
            S->solid[p] = SO_ICE;
        }
        w->frz = 0;
    }
    for (int k = 0; k < w->n; k += w->dam ? 1 : 3) {
        int p = w->pix[k];
        uint32_t c = w->type == SO_ICE || w->style == 2 ? RGBA(200, 240, 255, 255) : w->type == SO_BARR ? RGBA(120, 84, 50, 255) : w->style == 1 ? RGBA(196, 168, 112, 255) : RGBA(150, 150, 150, 255);
        float sp = w->dam ? 34.f : 15.f;
        fx_add((float)(p % MW), (float)(p / MW), frands() * sp, frands() * sp, w->dam ? 1.1f : 0.7f, c, 5);
    }
    if (w->dam && w->style == 2 && S->meltHP > 0)
        for (int k = 0; k < w->n; k += 2) {
            int p = w->pix[k];
            S->solid[p] = 0;
            sim_spawn((float)(p % MW) + frand(), (float)(p / MW) + frand(), frands() * 10, frands() * 10, S->meltHP, PT_WATER);
            S->solid[p] = SO_WALL;
        }
    if (w->type != SO_ICE) sfx_play(SFX_CRUMBLE);
    wall_remove(id);
}

static void ice_vaporize(int id) {
    Wall *w = &G.walls[id];
    if (!w->alive) return;
    for (int k = 0; k < w->n; k += 2) {
        int p = w->pix[k];
        fx_add((float)(p % MW) + frand(), (float)(p / MW) + frand(), frands() * 6, -10 - frand() * 14, 0.9f + frand() * 0.8f, RGBA(232, 238, 244, 170), 16);
    }
    if (G.sfxCd[SFX_STEAM] <= 0) { sfx_play(SFX_STEAM); G.sfxCd[SFX_STEAM] = 0.3f; }
    w->frz = 0;
    wall_remove(id);
}

static int seedable(int cx, int cy) {
    for (int y = cy * GS; y < cy * GS + GS; y++)
        for (int x = cx * GS; x < cx * GS + GS; x++)
            for (int i = S->head[y * MW + x]; i >= 0; i = S->nxt[i])
                if (S->alive[i] && S->seed[i] == 0 && S->pt[i] != PT_LAVA) return 1;
    return 0;
}

int find_dense_pub(float x, float y, float rmin, float rmax, float *tx, float *ty) { return find_dense(x, y, rmin, rmax, tx, ty); }
float find_dense_score(float x, float y, float rmin, float rmax, float *tx, float *ty) { return dense_best(x, y, rmin, rmax, tx, ty); }

static int find_front(float x, float y, float rmin, float rmax, int skipSeed, float *tx, float *ty) {
    int c0 = clampi((int)((x - rmax) / GS), 0, GW - 1), c1 = clampi((int)((x + rmax) / GS), 0, GW - 1);
    int r0 = clampi((int)((y - rmax) / GS), 0, GH - 1), r1 = clampi((int)((y + rmax) / GS), 0, GH - 1);
    float best = 1e9f, r2a = rmin * rmin, r2b = rmax * rmax;
    for (int cy = r0; cy <= r1; cy++)
        for (int cx = c0; cx <= c1; cx++) {
            int c = cy * GW + cx;
            if (S->g[c].n < 0.5f || (skipSeed && S->chtype[c] == HT_SEED && S->cheat[c] > 40)) continue;
            float px = cx * GS + 1.f, py = cy * GS + 1.f;
            float d2 = sq(px - x) + sq(py - y);
            if (d2 > r2b || d2 < r2a) continue;
            float n = S->g[c].n;
            float dv = S->dist[(int)py * MW + (int)px] - 10.f * (n > 8.f ? 8.f : n);
            if (dv < best && (!skipSeed || seedable(cx, cy))) { best = dv; *tx = px; *ty = py; }
        }
    return best < 1e9f;
}

int aim_is_point(int type) { return type == TT_ARC || type == TT_HOWITZER; }
float aim_cone_of(const Turret *t) {
    if (t->type == TT_SCORCHER || t->type == TT_CRYO) return (t->s1 + 4.f) * PI / 180.f;
    return (t->type == TT_SEED ? 24.f : 22.f) * PI / 180.f;
}
float aim_focus_of(const Turret *t) { return t->type == TT_HOWITZER ? t->s1 * 1.4f + 6.f : 26.f; }
int aim_default(int type) {
    if (!ST.autoAim) return AIM_MANUAL;
    int s = SV.aimSel[type];
    if (s > 0 && s <= AIM_COUNT) return s - 1;
    if (TT_AIMED[type]) return AIM_MANUAL;
    return type == TT_HOWITZER ? AIM_DEEP : AIM_FRONT;
}

static int pick_target(Turret *t, float rmin, float rmax, int skipSeed, float *tx, float *ty) {
    int mode = t->aimMode;
    float x = t->x, y = t->y;
    int c0 = clampi((int)((x - rmax) / GS), 1, GW - 2), c1 = clampi((int)((x + rmax) / GS), 1, GW - 2);
    int r0 = clampi((int)((y - rmax) / GS), 1, GH - 2), r1 = clampi((int)((y + rmax) / GS), 1, GH - 2);
    float r2a = rmin * rmin, r2b = rmax * rmax;
    int man = mode == AIM_MANUAL, pt = man && aim_is_point(t->type), deep = mode == AIM_DEEP || (pt && t->type == TT_HOWITZER);
    float ca = cosf(t->aim), sa = sinf(t->aim), ch = cosf(aim_cone_of(t)), fr = aim_focus_of(t);
    float best = -1e30f;
    int step = rmax > 120 ? 2 : 1;
    for (int cy = r0; cy <= r1; cy += step)
        for (int cx = c0; cx <= c1; cx += step) {
            int c = cy * GW + cx;
            float n = S->g[c].n;
            if (n < 0.5f) continue;
            if (skipSeed && S->chtype[c] == HT_SEED && S->cheat[c] > 40) continue;
            float px = cx * GS + 1.f, py = cy * GS + 1.f, dx = px - x, dy = py - y, d2 = dx * dx + dy * dy;
            if (d2 > r2b || d2 < r2a) continue;
            if (pt) { if (sq(px - t->mpx) + sq(py - t->mpy) > fr * fr) continue; }
            else if (man) {
                float d = sqrtf(d2);
                if (d > 0.5f && dx * ca + dy * sa < d * ch) continue;
            }
            float dist = S->dist[(int)py * MW + (int)px], sc;
            if (deep) {
                sc = n + S->g[c - 1].n + S->g[c + 1].n + S->g[c - GW].n + S->g[c + GW].n;
                sc *= 1.f + 0.3f / (1.f + dist * 0.01f);
            } else if (mode == AIM_LAST) sc = dist + 5.f * fminf(n, 7.f);
            else sc = -(dist - (skipSeed ? 10.f * fminf(n, 8.f) : 5.f * fminf(n, 7.f)));
            if (sc > best && (!skipSeed || seedable(cx, cy))) { best = sc; *tx = px; *ty = py; }
        }
    return best > -1e30f;
}

static int ice_new(int ti, float life) {
    for (int i = 0; i < MAXWALLS; i++)
        if (!G.walls[i].alive) {
            Wall *w = &G.walls[i];
            memset(w, 0, sizeof *w);
            w->alive = 1; w->type = SO_ICE; w->user = 7; w->own = ti;
            w->hp = w->hpMax = 1.f;
            w->life = w->lifeMax = life;
            w->x0 = -1;
            if (i >= G.nwalls) G.nwalls = i + 1;
            return i;
        }
    return -1;
}

static void ice_add(int id, int p, float hpPix) {
    Wall *w = &G.walls[id];
    w->pix[w->n++] = p;
    S->solid[p] = SO_ICE;
    S->obj[p] = (int16_t)id;
    terrain_dirty(p);
    sim_cell_update((p % MW) >> 1, (p / MW) >> 1);
    w->hp += hpPix; w->hpMax += hpPix;
    int x = p % MW, y = p / MW;
    if (w->x0 < 0) { w->x0 = w->x1 = x; w->y0 = w->y1 = y; }
    else { w->x0 = x < w->x0 ? x : w->x0; w->x1 = x > w->x1 ? x : w->x1; w->y0 = y < w->y0 ? y : w->y0; w->y1 = y > w->y1 ? y : w->y1; }
}

static int ice_ok(int p) {
    int x = p % MW, y = p / MW;
    if (x < 1 || y < 1 || x >= MW - 1 || y >= MH - 1 || S->solid[p] || S->land[p]) return 0;
    for (int k = 0; k < S->ncamp; k++)
        if (sq(x - S->cx[k]) + sq(y - S->cy[k]) < sq(S->cr[k] + 3)) return 0;
    for (int k = 0; k < S->nsx; k++)
        if (sq(x - S->sx[k]) + sq(y - S->sy[k]) < 12 * 12) return 0;
    return 1;
}

static void t_cryo(Turret *t, int ti, float dt) {
    t->iceT += dt;
    t->retarget -= dt;
    if (t->retarget <= 0) { t->retarget = 0.15f; t->hasT = pick_target(t, 0, t->range + 4, 0, &t->tx, &t->ty); }
    t->firing = t->hasT;
    if (!t->hasT) { t->frost = 0; if (t->aimMode == AIM_MANUAL) t->ang = turn_to(t->ang, t->aim, 4 * dt); return; }
    t->ang = turn_to(t->ang, t->aimMode == AIM_MANUAL ? t->aim : atan2f(t->ty - t->y, t->tx - t->x), 5 * dt);
    float ca = cosf(t->ang), sa = sinf(t->ang);
    float ox = t->x + ca * 8, oy = t->y + sa * 8;
    float R = t->range, half = t->s1 * PI / 180.f, ch = cosf(half), fr = t->dmg * t->rate;
    t->frost = fminf(t->frost + fr * dt, fr * 0.3f + 120.f);
    int x0 = clampi((int)(ox - R), 0, MW - 1), x1 = clampi((int)(ox + R), 0, MW - 1);
    int y0 = clampi((int)(oy - R), 0, MH - 1), y1 = clampi((int)(oy + R), 0, MH - 1);
    static int cand[8192], ord[8192], cnt[132];
    static uint8_t cb[8192];
    int nc = 0, Ri = (int)R + 1;
    if (Ri > 128) Ri = 128;
    memset(cnt, 0, sizeof(int) * (Ri + 2));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int p = y * MW + x;
            if (S->head[p] < 0 || S->solid[p]) continue;
            float dx = x + 0.5f - ox, dy = y + 0.5f - oy, d2 = dx * dx + dy * dy;
            if (d2 > R * R) continue;
            float d = sqrtf(d2);
            if (d > 0.5f && dx * ca + dy * sa < d * ch) continue;
            if (nc >= 8192) continue;
            int b = (int)d;
            if (b > Ri) b = Ri;
            cand[nc] = p; cb[nc] = (uint8_t)b; cnt[b + 1]++; nc++;
        }
    for (int b = 0; b <= Ri; b++) cnt[b + 1] += cnt[b];
    for (int k = 0; k < nc; k++) ord[cnt[cb[k]]++] = cand[k];
    const float hpPix = 3.f;
    int icePix = 0;
    for (int i = 0; i < G.nwalls; i++)
        if (G.walls[i].alive && G.walls[i].user == 7 && G.walls[i].own == ti) icePix += G.walls[i].n;
    for (int k = 0; k < nc && t->frost > 0; k++) {
        int p = ord[k], froze = 0, left = 0, lava = 0;
        double h0 = 0;
        for (int i = S->head[p]; i >= 0; i = S->nxt[i]) {
            if (!S->alive[i]) continue;
            if (t->frost <= 0) { left = 1; break; }
            float h = S->hp[i];
            if (S->pt[i] == PT_LAVA) {
                float d = fminf(h + 1.f, t->frost);
                t->frost -= d;
                dmg_particle(i, d, ti);
                lava = 1;
                continue;
            }
            if (h <= t->frost) { t->frost -= h; h0 += h; froze++; dmg_particle(i, h + 1.f, ti); }
            else { dmg_particle(i, t->frost, ti); t->frost = 0; left = 1; }
        }
        if (lava && (xr() & 7) == 0) fx_add((float)(p % MW) + 0.5f, (float)(p / MW) + 0.5f, frands() * 6, -4 - frand() * 6, 0.6f + frand() * 0.4f, RGBA(230, 236, 242, 255), 16);
        if (!froze || left || lava || !ice_ok(p) || icePix >= 700) continue;
        Wall *w = t->iceW >= 0 ? &G.walls[t->iceW] : NULL;
        if (!w || !w->alive || w->type != SO_ICE || w->user != 7 || w->own != ti || w->n >= WALLPIX - 4 || t->iceT > 0.7f) {
            t->iceW = ice_new(ti, t->s2);
            t->iceT = 0;
            if (t->iceW < 0) continue;
            w = &G.walls[t->iceW];
        }
        ice_add(t->iceW, p, hpPix);
        icePix++;
        static const int NX[4] = {1, -1, 0, 0}, NY[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4 && w->n < WALLPIX; d++) {
            int qx = p % MW + NX[d], qy = p / MW + NY[d], q = qy * MW + qx, busy = 0;
            if (qx < 1 || qy < 1 || qx >= MW - 1 || qy >= MH - 1 || !ice_ok(q)) continue;
            for (int j = S->head[q]; j >= 0 && !busy; j = S->nxt[j]) busy = S->alive[j];
            if (busy) continue;
            ice_add(t->iceW, q, hpPix);
            icePix++;
        }
        w->frzHp = (w->frzHp * w->frz + (float)h0) / (float)(w->frz + froze);
        w->frz += froze;
    }
    const float damp = 1.f - 3.f * dt;
    for (int k = 0; k < nc; k++)
        for (int i = S->head[ord[k]]; i >= 0; i = S->nxt[i]) {
            if (!S->alive[i] || S->pt[i] == PT_LAVA) continue;
            S->vx[i] *= damp; S->vy[i] *= damp;
            if (S->heat[i] < 0.32f) { S->heat[i] = 0.32f; S->htype[i] = HT_CHILL; }
        }
    for (int k = 0; k < 8; k++) {
        float a = t->ang + frands() * half * 0.9f, sp = R * (2.2f + frand() * 1.3f), o = frand() * 2;
        fx_add(ox + ca * o, oy + sa * o, cosf(a) * sp, sinf(a) * sp, 0.35f + frand() * 0.3f, (k & 1) ? RGBA(236, 250, 255, 255) : RGBA(150, 214, 255, 255), 18);
    }
    if ((xr() & 3) == 0) {
        float a = t->ang + frands() * half, sp = R * (1.2f + frand());
        fx_add(ox, oy, cosf(a) * sp, sinf(a) * sp, 0.7f + frand() * 0.5f, RGBA(255, 255, 255, 255), 2);
    }
    t->flashT = 0.06f;
}

static void seed_disk(float tx, float ty, float r, float bud, float grow, int ti) {
    int R = (int)ceilf(r), n = 0;
    for (int ring = 0; ring <= R && bud > 0; ring++)
        for (int y = (int)ty - ring; y <= (int)ty + ring && bud > 0; y++)
            for (int x = (int)tx - ring; x <= (int)tx + ring && bud > 0; x++) {
                if (abs(x - (int)tx) != ring && abs(y - (int)ty) != ring) continue;
                if (x < 0 || y < 0 || x >= MW || y >= MH || sq(x + 0.5f - tx) + sq(y + 0.5f - ty) > r * r) continue;
                for (int i = S->head[y * MW + x]; i >= 0 && bud > 0; i = S->nxt[i]) {
                    if (!S->alive[i] || S->seed[i] != 0 || S->pt[i] == PT_LAVA) continue;
                    S->seed[i] = grow; S->heat[i] = 0.4f; S->htype[i] = HT_SEED; S->sown[i] = (uint8_t)ti;
                    bud -= fmaxf(S->hp[i], 1.f);
                    n++;
                }
            }
    if (n) {
        ring_add(tx, ty, r + 1.f, 0.25f, 8);
        for (int k = 0; k < 3; k++) {
            float a = frand() * 2 * PI, sp = 6 + frand() * 12;
            fx_add(tx, ty, cosf(a) * sp, sinf(a) * sp - 3, 0.45f + frand() * 0.3f, (k & 1) ? RGBA(200, 255, 150, 255) : RGBA(110, 210, 80, 255), 5);
        }
    } else
        for (int k = 0; k < 2; k++) {
            float a = frand() * 2 * PI, sp = 5 + frand() * 8;
            fx_add(tx, ty, cosf(a) * sp, sinf(a) * sp, 0.3f, RGBA(150, 120, 80, 255), 5);
        }
}

static void fire_seed(Turret *t, int ti, float a, float dist, float bud) {
    if (G.npel >= MAXPEL) return;
    Pellet *p = &G.pel[G.npel++];
    p->x = t->x + cosf(a) * 9; p->y = t->y + sinf(a) * 9;
    p->vx = cosf(a) * 190; p->vy = sinf(a) * 190;
    p->life = t->range / 190.f * 1.3f;
    p->tdist = clampf(dist, 6.f, t->range);
    p->trav = 0;
    p->dmg = bud; p->splash = t->s1; p->pierce = 0; p->src = ti; p->kind = 1;
}

static void t_seeder(Turret *t, int ti, float dt) {
    t->retarget -= dt;
    if (t->retarget <= 0) { t->retarget = 0.15f; t->hasT = pick_target(t, 10, t->range, 1, &t->tx, &t->ty); }
    if (!t->hasT) return;
    float want = atan2f(t->ty - t->y, t->tx - t->x), da = want - t->ang;
    while (da > PI) da -= 2 * PI;
    while (da < -PI) da += 2 * PI;
    t->ang = turn_to(t->ang, want, 9 * dt);
    if (t->cd > 0 || fabsf(da) > 0.35f) return;
    t->cd += 1.f / t->rate;
    int n = t->s3 > 0 ? (int)t->s3 : 1;
    float d = sqrtf(sq(t->tx - t->x) + sq(t->ty - t->y)), spread = n > 8 ? 0.55f : 0.42f;
    for (int k = 0; k < n; k++) {
        float a = t->ang + (n > 1 ? (k / (float)(n - 1) - 0.5f) * spread : 0.f) + frands() * 0.04f;
        fire_seed(t, ti, a, d * (0.8f + frand() * 0.4f), t->dmg / n);
    }
    float ca = cosf(t->ang), sa = sinf(t->ang);
    for (int k = 0; k < 6; k++) {
        float a = t->ang + frands() * 0.6f, sp = 14 + frand() * 22;
        fx_add(t->x + ca * 10, t->y + sa * 10, cosf(a) * sp, sinf(a) * sp, 0.25f + frand() * 0.2f, (k & 1) ? RGBA(214, 190, 130, 255) : RGBA(170, 220, 120, 255), 2);
    }
    t->flashT = 0.1f;
    sfx_play(SFX_SEEDGUN);
}

static void tstats(int type, int build, Turret *t) {
    TStat *s = &ST.t[type];
    float up = s->buildUp[build] ? 1.25f : 1.f;
    t->dmg = s->dmg; t->rate = s->rate; t->range = s->range; t->s1 = s->s1; t->s2 = s->s2; t->s3 = 0;
    t->hpMax = s->hp * G.L.turretHPMult;
    switch (type) {
    case TT_REPEATER:
        if (build == 1) { t->rate *= 2.2f * up; t->dmg *= 0.65f; }
        if (build == 2) { t->rate *= 0.6f; t->range *= 0.75f; t->dmg *= 0.85f; t->s3 = 6 + (up > 1 ? 2 : 0); }
        break;
    case TT_SCORCHER:
        if (build == 1) { t->s1 *= 1.7f * up; t->dmg *= 1.3f; t->range *= 0.85f; }
        if (build == 2) { t->range *= 1.25f * up; t->dmg *= 0.8f; t->s3 = 1; }
        break;
    case TT_ARC:
        if (build == 1) { t->s1 *= 2.f * up; t->dmg *= 0.75f; }
        if (build == 2) { t->dmg *= 2.6f * up; t->s1 *= 0.5f; t->range *= 1.3f; t->s3 = 1; }
        break;
    case TT_LANCE:
        if (build == 1) { t->s3 = 3; t->dmg *= 0.85f * up; }
        if (build == 2) { t->s3 = -1; t->dmg *= 1.4f * up; t->range *= 1.2f; }
        break;
    case TT_GUST:
        if (build == 1) { t->s3 = 1; t->range *= 0.72f * up; t->dmg *= 1.2f; }
        if (build == 2) { t->range *= 2.f; t->s1 *= 0.6f; t->dmg *= 1.5f * up; }
        break;
    case TT_HOWITZER:
        if (build == 1) { t->s3 = 5 + (up > 1 ? 2 : 0); }
        if (build == 2) { t->s1 *= 1.6f * up; t->dmg *= 1.6f; t->rate *= 0.6f; }
        break;
    case TT_SINGULARITY:
        if (build == 1) { t->s2 *= 1.5f * up; t->s1 *= 1.5f; }
        if (build == 2) { t->s3 = 1; t->rate *= 1.25f * up; }
        break;
    case TT_CRYO:
        if (build == 1) { t->s1 *= 1.5f * up; t->s2 *= 1.6f; t->range *= 0.85f; }
        if (build == 2) { t->range *= 1.6f * up; t->s1 *= 0.5f; t->dmg *= 1.1f; }
        break;
    case TT_SEED:
        t->s3 = 7;
        if (build == 1) { t->s3 = 5; t->s1 *= 1.3f * up; t->s2 *= 0.6f; t->dmg *= 1.2f; t->rate *= 0.8f; }
        if (build == 2) { t->s3 = 12 + (up > 1 ? 3 : 0); t->s1 *= 0.75f; t->dmg *= 1.1f; }
        break;
    }
    if (t->flv > 0) {
        float l = (float)t->flv;
        t->dmg *= 1.f + 0.25f * l; t->rate *= 1.f + 0.12f * l; t->range *= 1.f + 0.05f * l; t->hpMax *= 1.f + 0.25f * l;
    }
    static const float FIRE_T[TT_COUNT] = {10.f, 0, 0, 8.f, 0, 12.f, 0, 0, 0, 10.f};
    static const float RELOAD_T[TT_COUNT] = {2.0f, 0, 0, 2.8f, 0, 3.4f, 0, 0, 0, 2.0f};
    t->magMax = 0;
    if (FIRE_T[type] > 0) {
        t->magMax = fmaxf(2.f, roundf(t->rate * FIRE_T[type] * (t->magJ > 0 ? t->magJ : 1.f)));
        t->rldMax = RELOAD_T[type] * (1.f - 0.15f * s->reload) / (1.f + 0.15f * t->flv);
    }
}

const uint32_t TIER_RGBA[6] = {0, RGBA(214, 220, 236, 255), RGBA(214, 220, 236, 255), RGBA(230, 236, 250, 255), RGBA(240, 244, 255, 255), RGBA(255, 220, 110, 255)};
void turret_calc(int type, int build, Turret *t) {
    memset(t, 0, sizeof *t);
    t->type = type; t->build = build;
    tstats(type, build, t);
    t->mag = t->magMax;
}

static void use_ammo(Turret *t) {
    t->idleT = 0;
    if (t->magMax <= 0) return;
    t->mag -= 1.f;
    if (t->mag < 0.999f) { t->mag = 0; t->rld = t->rldMax; }
}

void turret_set_flv(int i, int flv) {
    Turret *t = &G.tur[i];
    float frac = t->hpMax > 0 ? t->hp / t->hpMax : 1;
    t->flv = flv;
    tstats(t->type, t->build, t);
    t->hp = t->hpMax * frac;
    t->mag = t->magMax; t->rld = 0;
}

static const float FIELD_FC[5] = {0.006f, 0.012f, 0.022f, 0.036f, 0.055f};
static const float FIELD_TF[TT_COUNT] = {1.0f, 1.2f, 1.4f, 1.4f, 1.1f, 1.6f, 2.0f, 1.5f, 1.5f, 1.0f};
double field_avail(void) { return S->dealt - G.fieldSpent; }
double field_cost(const Turret *t) {
    if (t->flv >= 5) return 1e30;
    double c = G.L.totalHP * FIELD_FC[t->flv] * FIELD_TF[t->type];
    return c < 200 ? 200 : c;
}
int turret_field_up(int i) {
    Turret *t = &G.tur[i];
    if (!t->alive || t->fall > 0 || !ST.field || t->flv >= 5) return 0;
    double c = field_cost(t);
    if (field_avail() < c) return 0;
    G.fieldSpent += c;
    float frac = t->hpMax > 0 ? t->hp / t->hpMax : 1;
    t->flv++;
    tstats(t->type, t->build, t);
    t->hp = t->hpMax * fminf(1.f, frac + 0.25f);
    t->mag = t->magMax; t->rld = 0;
    for (int k = 0; k < 30; k++) {
        float a = frand() * 2 * PI, sp = 20 + frand() * 45;
        fx_add(t->x + cosf(a) * 6, t->y + sinf(a) * 6, cosf(a) * sp, sinf(a) * sp - 10, 0.5f + frand() * 0.4f, TIER_RGBA[t->flv], 5);
    }
    ring_add(t->x, t->y, 16, 0.45f, 1);
    sfx_play(SFX_POWER);
    return 1;
}

int turret_can_place(int type, int cx, int cy) {
    (void)type;
    int fx = cx - TFOOT / 2, fy = cy - TFOOT / 2;
    if (fx < 2 || fy < 2 || fx + TFOOT > MW - 2 || fy + TFOOT > MH - 2) return 0;
    for (int k = 0; k < S->ncamp; k++)
        if (sq(cx - S->cx[k]) + sq(cy - S->cy[k]) < sq(S->cr[k] + 10)) return 0;
    if (S->nbR > 0)
        for (int k = 0; k < S->nsx; k++)
            if (sq(cx - S->sx[k]) + sq(cy - S->sy[k]) < sq(S->nbR)) return 0;
    for (int i = 0; i < MAXTUR; i++) {
        Turret *o = &G.tur[i];
        if (!o->alive || o->fall > 0) continue;
        if (sq(cx - o->x) + sq(cy - o->y) < 13.f * 13.f) return 0;
        if (o->type == TT_BASE && sq(cx - o->x) + sq(cy - o->y - 5.f) < 16.f * 16.f) return 0;
    }
    for (int y = fy; y < fy + TFOOT; y++)
        for (int x = fx; x < fx + TFOOT; x++) {
            int p = y * MW + x;
            if (!S->land[p] || S->solid[p] || S->pc[p]) return 0;
        }
    return 1;
}

int turret_place(int type, int build, int cx, int cy, float aim) {
    if (!turret_can_place(type, cx, cy)) return -1;
    int id = -1;
    for (int i = 0; i < MAXTUR; i++)
        if (!G.tur[i].alive) { id = i; break; }
    if (id < 0) return -1;
    Turret *t = &G.tur[id];
    memset(t, 0, sizeof *t);
    t->alive = 1; t->type = type; t->build = build;
    t->fx = cx - TFOOT / 2; t->fy = cy - TFOOT / 2;
    t->x = t->fx + TFOOT * 0.5f; t->y = t->fy + TFOOT * 0.5f;
    t->magJ = 0.72f + 0.56f * frand();
    t->tgtT = 9.f;
    t->iceW = -1;
    tstats(type, build, t);
    t->hp = t->hpMax;
    t->mag = t->magMax;
    t->ang = t->aim = aim;
    t->aimMode = aim_default(type);
    {
        float d = fminf(t->range * 0.6f, 40.f);
        t->mpx = t->x + cosf(aim) * d; t->mpy = t->y + sinf(aim) * d;
    }
    t->warm = 1.0f * ST.moveTime;
    t->actCd = 1.5f;
    if (TT_AIMED[type] == 2) {
        float d = t->range * 0.7f;
        t->tx = t->x + cosf(aim) * d; t->ty = t->y + sinf(aim) * d;
    }
    for (int y = t->fy; y < t->fy + TFOOT; y++)
        for (int x = t->fx; x < t->fx + TFOOT; x++) {
            int p = y * MW + x;
            S->solid[p] = SO_TURRET;
            S->obj[p] = (int16_t)id;
            S->deco[p] = 0;
            S->dur[p] *= ST.reinforce;
            terrain_dirty(p);
        }
    for (int cy2 = t->fy >> 1; cy2 <= (t->fy + TFOOT) >> 1 && cy2 < GH; cy2++)
        for (int cx2 = t->fx >> 1; cx2 <= (t->fx + TFOOT) >> 1 && cx2 < GW; cx2++) sim_cell_update(cx2, cy2);
    if (id >= G.ntur) G.ntur = id + 1;
    G.used[type]++;
    sfx_play(SFX_PLACE);
    for (int k = 0; k < 14; k++) {
        float a = frand() * 2 * PI, d = 6 + frand() * 4;
        fx_add(t->x + cosf(a) * d, t->y + sinf(a) * d, cosf(a) * 14, sinf(a) * 14, 0.4f, RGBA(170, 150, 110, 255), 5);
    }
    return id;
}

void turret_remove(int i, int refund) {
    Turret *t = &G.tur[i];
    if (!t->alive) return;
    for (int y = t->fy; y < t->fy + TFOOT; y++)
        for (int x = t->fx; x < t->fx + TFOOT; x++) {
            int p = y * MW + x;
            if (S->obj[p] == i && S->solid[p] == SO_TURRET) {
                S->solid[p] = 0;
                S->obj[p] = -1;
                if (S->land[p]) S->dur[p] /= ST.reinforce;
                else S->h[p] = S->fl[p];
                terrain_dirty(p);
            }
        }
    for (int cy = t->fy >> 1; cy <= (t->fy + TFOOT) >> 1 && cy < GH; cy++)
        for (int cx = t->fx >> 1; cx <= (t->fx + TFOOT) >> 1 && cx < GW; cx++) sim_cell_update(cx, cy);
    t->alive = 0;
    if (refund) G.used[t->type]--;
    sfx_play(SFX_REMOVE);
}

static void fire_pellet(Turret *t, int ti, float a) {
    if (G.npel >= MAXPEL) return;
    Pellet *p = &G.pel[G.npel++];
    float mo = t->type == TT_BASE ? 5.f : 9.f;
    p->x = t->x + cosf(a) * mo; p->y = t->y + sinf(a) * mo;
    p->vx = cosf(a) * 320; p->vy = sinf(a) * 320;
    p->life = t->range / 320.f * 1.2f;
    float d = sqrtf(sq(t->tx - t->x) + sq(t->ty - t->y)) - 6.f;
    p->tdist = clampf(d + frands() * 2.f, 4.f, t->range);
    p->trav = 0;
    p->dmg = t->dmg; p->splash = t->s1; p->pierce = (int)t->s2; p->src = ti; p->kind = 0;
}

static void t_repeater(Turret *t, int ti, float dt) {
    t->retarget -= dt;
    if (t->retarget <= 0) { t->retarget = 0.12f; t->hasT = pick_target(t, 0, t->range, 0, &t->tx, &t->ty); }
    if (!t->hasT) { if (t->aimMode == AIM_MANUAL) t->ang = turn_to(t->ang, t->aim, 4 * dt); return; }
    float want = atan2f(t->ty - t->y, t->tx - t->x);
    t->ang = turn_to(t->ang, want, 10 * dt);
    if (t->cd > 0 || t->rld > 0) return;
    t->cd += 1.f / t->rate;
    use_ammo(t);
    if (t->s3 > 0) {
        int n = (int)t->s3;
        for (int k = 0; k < n; k++) fire_pellet(t, ti, t->ang + (k - (n - 1) * 0.5f) * 0.11f + frands() * 0.03f);
    } else fire_pellet(t, ti, t->ang + frands() * (t->build == 1 ? 0.09f : 0.03f));
    if (t->sfxT <= 0) { sfx_play(SFX_PELLET); t->sfxT = 0.07f; }
    t->flashT = 0.06f;
}

static void t_scorcher(Turret *t, int ti, float dt) {
    t->retarget -= dt;
    if (t->retarget <= 0) { t->retarget = 0.15f; t->hasT = pick_target(t, 0, t->range + 4, 0, &t->tx, &t->ty); }
    t->firing = t->hasT;
    if (!t->hasT) { if (t->aimMode == AIM_MANUAL) t->ang = turn_to(t->ang, t->aim, 4 * dt); return; }
    float want = t->aimMode == AIM_MANUAL ? t->aim : atan2f(t->ty - t->y, t->tx - t->x);
    t->ang = turn_to(t->ang, want, 5 * dt);
    float ca = cosf(t->ang), sa = sinf(t->ang);
    float ox = t->x + ca * 8, oy = t->y + sa * 8;
    float R = t->range, half = t->s1 * PI / 180.f, ch = cosf(half);
    int x0 = clampi((int)(ox - R), 0, MW - 1), x1 = clampi((int)(ox + R), 0, MW - 1);
    int y0 = clampi((int)(oy - R), 0, MH - 1), y1 = clampi((int)(oy + R), 0, MH - 1);
    int st = 6;
    float ign = t->s3 > 0 ? 1.f : t->s2 * dt * 3.f;
    heat_set(HT_FIRE, 3.f * dt);
    static int cone[4096];
    int nc = 0, cnt = 0;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int p = y * MW + x, ice = S->solid[p] == SO_ICE;
            if (S->head[p] < 0 && !ice) continue;
            float dx = x + 0.5f - ox, dy = y + 0.5f - oy, d2 = dx * dx + dy * dy;
            if (d2 > R * R) continue;
            float d = sqrtf(d2);
            if (d > 0.5f && dx * ca + dy * sa < d * ch) continue;
            if (ice) {
                int wi = S->obj[p];
                if (wi >= 0 && wi < MAXWALLS && G.walls[wi].alive && G.walls[wi].user == 7) ice_vaporize(wi);
                continue;
            }
            if (nc < 4096) cone[nc++] = p;
            cnt += S->pc[p];
        }
    float per = t->dmg * dt;
    float budget = t->dmg * 16.f * dt;
    if (cnt > 0 && per * cnt > budget) per = budget / cnt;
    for (int k = 0; k < nc; k++) dmg_pix(cone[k], per, ti, 0.1f, ign, 0, &st);
    for (int k = 0; k < 7; k++) {
        float a = t->ang + frands() * half * 0.85f, sp = R * (3.4f + frand() * 1.6f), o = frand() * 2;
        fx_add(ox + ca * o, oy + sa * o, cosf(a) * sp, sinf(a) * sp, 0.34f + frand() * 0.24f, RGBA(255, 200, 60, 255), 3);
    }
    if ((xr() & 3) == 0) {
        float a = t->ang + frands() * half, sp = R * (2.2f + frand());
        fx_add(ox, oy, cosf(a) * sp, sinf(a) * sp, 0.45f + frand() * 0.4f, RGBA(255, 226, 130, 255), 8);
    }
    if ((xr() & 7) == 0) {
        float d = R * (0.6f + frand() * 0.4f), a = t->ang + frands() * half * 0.7f;
        fx_add(ox + cosf(a) * d, oy + sinf(a) * d, frands() * 5, -6 - frand() * 6, 0.9f + frand() * 0.7f, RGBA(64, 58, 60, 150), 9);
    }
    if (t->sfxT <= 0) { sfx_play(SFX_FLAME); t->sfxT = 0.22f; }
}

static int arc_hit[96];
static void t_arc(Turret *t, int ti, float dt) {
    (void)dt;
    if (t->cd > 0) return;
    float tx, ty;
    if (!pick_target(t, 0, t->range, 0, &tx, &ty)) { t->cd = 0.1f; return; }
    t->cd += 1.f / t->rate;
    int cur = particle_near(tx, ty, 3);
    if (cur < 0) return;
    int nh = 0, chains = (int)t->s1;
    if (chains > 90) chains = 90;
    float lx = t->x, ly = t->y - 4;
    float J = t->s2;
    int slow = t->s3 > 0;
    for (int k = 0; k < chains && cur >= 0; k++) {
        float cx = S->px[cur], cy = S->py[cur];
        arc_hit[nh++] = cur;
        line_add(lx, ly, cx, cy, 0.16f, RGBA(150, 220, 255, 255), 3);
        if ((k & 3) == 0) ring_add(cx, cy, 3.f + frand() * 2.f, 0.25f, 5);
        int st = 1, ix = (int)cx, iy = (int)cy;
        heat_set(HT_ELEC, 1.f);
        dmg_pix(iy * MW + ix, t->dmg, ti, 1.f, 0, slow, &st);
        static const int N4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int q = 0; q < 4; q++) {
            int xx = ix + N4[q][0], yy = iy + N4[q][1];
            if (xx >= 0 && yy >= 0 && xx < MW && yy < MH && S->head[yy * MW + xx] >= 0) dmg_pix(yy * MW + xx, t->dmg * 0.35f, ti, 1.f, 0, slow, &st);
        }
        if (frand() < 0.5f) {
            float a = frand() * 2 * PI;
            fx_add(cx, cy, cosf(a) * 30, sinf(a) * 30, 0.16f, RGBA(190, 240, 255, 255), 5);
        }
        lx = cx; ly = cy;
        int best = -1;
        float bd = 1e9f;
        int r = (int)J;
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                int xx = (int)cx + dx, yy = (int)cy + dy;
                if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) continue;
                float d2 = (float)(dx * dx + dy * dy);
                if (d2 < 4 || d2 > J * J || d2 >= bd) continue;
                for (int i = S->head[yy * MW + xx]; i >= 0; i = S->nxt[i]) {
                    if (!S->alive[i]) continue;
                    int seen = 0;
                    for (int q = 0; q < nh; q++)
                        if (arc_hit[q] == i) { seen = 1; break; }
                    if (seen) continue;
                    bd = d2; best = i;
                    break;
                }
            }
        cur = best;
    }
    fx_add(t->x, t->y - 5, 0, 0, 0.1f, RGBA(220, 250, 255, 255), 4);
    t->flashT = 0.08f;
    if (t->sfxT <= 0) { sfx_play(SFX_ZAP); t->sfxT = 0.1f; }
}

static void lance_beam(Turret *t, int ti, float a) {
    float ca = cosf(a), sa = sinf(a);
    float x = t->x + ca * 6, y = t->y + sa * 6;
    float ex = x, ey = y;
    int w = (int)t->s1, phase = t->s3 < 0;
    float px = -sa, py = ca;
    int st = 3;
    heat_set(HT_LASER, 1.f);
    for (float d = 0; d < t->range; d += 1.f) {
        float cx = x + ca * d, cy = y + sa * d;
        int ix = (int)cx, iy = (int)cy;
        if (ix < 0 || iy < 0 || ix >= MW || iy >= MH) break;
        int p = iy * MW + ix;
        if (!phase && S->solid[p] && S->solid[p] != SO_ICE && !(S->solid[p] == SO_TURRET && S->obj[p] == ti)) { ex = cx; ey = cy; break; }
        ex = cx; ey = cy;
        for (int k = 0; k < w; k++) {
            float off = (k - (w - 1) * 0.5f);
            int qx = (int)(cx + px * off), qy = (int)(cy + py * off);
            if (qx < 0 || qy < 0 || qx >= MW || qy >= MH) continue;
            int q = qy * MW + qx;
            if (S->head[q] >= 0) dmg_pix(q, t->dmg, ti, 1.f, 0, 0, &st);
        }
    }
    line_add(x, y, ex, ey, 0.2f, phase ? RGBA(255, 120, 230, 255) : RGBA(255, 50, 50, 255), 0);
}

static void t_lance(Turret *t, int ti, float dt) {
    if (t->aimMode != AIM_MANUAL) {
        t->retarget -= dt;
        if (t->retarget <= 0) { t->retarget = 0.2f; t->hasT = pick_target(t, 8, t->range, 0, &t->tx, &t->ty); }
        if (t->hasT) t->aim = turn_to(t->aim, atan2f(t->ty - t->y, t->tx - t->x), 1.4f * dt);
    }
    t->ang = t->aim;
    if (t->pend > 0) {
        t->pend -= dt;
        if (t->pend <= 0) { lance_beam(t, ti, t->aim); t->flashT = 0.1f; }
    }
    if (t->cd > 0 || t->rld > 0) return;
    int any = 0;
    float ca = cosf(t->aim), sa = sinf(t->aim);
    for (float d = 8; d < t->range && !any; d += 6) {
        int ix = (int)(t->x + ca * d), iy = (int)(t->y + sa * d);
        if (ix < 0 || iy < 0 || ix >= MW || iy >= MH) break;
        if (S->g[(iy >> 1) * GW + (ix >> 1)].n > 0.3f) any = 1;
    }
    if (!any) { t->cd = 0.15f; return; }
    t->cd += 1.f / t->rate;
    use_ammo(t);
    if (t->s3 == 3) {
        for (int k = -1; k <= 1; k++) lance_beam(t, ti, t->aim + k * 0.17f);
    } else lance_beam(t, ti, t->aim);
    if (t->s2 > 0 && frand() < t->s2) t->pend = 0.15f;
    t->flashT = 0.1f;
    sfx_play(SFX_LASER);
}

static void t_gust(Turret *t, int ti, float dt) {
    (void)ti;
    t->spin += dt * 20;
    if (t->aimMode != AIM_MANUAL && t->s3 <= 0) {
        t->retarget -= dt;
        if (t->retarget <= 0) { t->retarget = 0.2f; t->hasT = pick_target(t, 4, t->range, 0, &t->tx, &t->ty); }
        if (t->hasT) t->aim = turn_to(t->aim, atan2f(t->ty - t->y, t->tx - t->x), 1.6f * dt);
    }
    float R = t->range, half = t->s1 * PI / 180.f, ch = cosf(half);
    float ca = cosf(t->aim), sa = sinf(t->aim);
    int radial = t->s3 > 0;
    t->ang = t->aim;
    int x0 = clampi((int)(t->x - R), 0, MW - 1), x1 = clampi((int)(t->x + R), 0, MW - 1);
    int y0 = clampi((int)(t->y - R), 0, MH - 1), y1 = clampi((int)(t->y + R), 0, MH - 1);
    float W = 22.f + 26.f * log2f(1.f + t->dmg / 760.f), kr = fminf(1.f, 5.f * dt);
    float scl = t->gsc > 0 ? t->gsc : 1.f, demand = 0;
    int any = 0, nsm = 0, nearSrc = 0;
    for (int k = 0; k < G.L.nsrc; k++)
        if (sq(G.L.src[k].x - t->x) + sq(G.L.src[k].y - t->y) < sq(R + 45.f)) nearSrc = 1;
    uint32_t nw = 0;
    float sm[4][4];
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int p = y * MW + x;
            if (S->head[p] < 0) continue;
            float dx = x + 0.5f - t->x, dy = y + 0.5f - t->y, d2 = dx * dx + dy * dy;
            if (d2 > R * R || d2 < 1) continue;
            float d = sqrtf(d2);
            float ux, uy;
            if (radial) { ux = dx / d; uy = dy / d; }
            else {
                if (dx * ca + dy * sa < d * ch) continue;
                ux = ca; uy = sa;
            }
            float tw = W * (1.f - 0.5f * d / R), vent = 1.f;
            if (nearSrc)
                for (int k = 0; k < G.L.nsrc; k++) {
                    float ds = sqrtf(sq(G.L.src[k].x - x) + sq(G.L.src[k].y - y));
                    vent = fminf(vent, clampf((ds - 12.f) / 33.f, 0.f, 1.f));
                }
            if (vent <= 0.f) continue;
            for (int i = S->head[p]; i >= 0; i = S->nxt[i]) {
                float along = S->vx[i] * ux + S->vy[i] * uy;
                if (along < tw) {
                    float dv = (tw - along) * kr;
                    demand += dv;
                    dv *= scl * vent;
                    S->vx[i] += ux * dv; S->vy[i] += uy * dv;
                }
            }
            any = 1;
            nw++;
            uint32_t j = nsm < 4 ? (uint32_t)nsm++ : xr() % nw;
            if (j < 4) { sm[j][0] = x + 0.5f; sm[j][1] = y + 0.5f; sm[j][2] = ux; sm[j][3] = uy; }
        }
    float cap = t->dmg * 28.f * dt, want = demand > cap ? fmaxf(0.04f, cap / demand) : 1.f;
    t->gsc = scl + (want - scl) * 0.5f;
    t->pend += dt * (radial ? 26.f : 17.f) * fmaxf(1.f, R / 56.f);
    while (t->pend >= 1.f) {
        t->pend -= 1.f;
        float a = radial ? frand() * 2 * PI : t->aim + frands() * half * 0.85f;
        float sp = fminf(105.f, W * 1.5f) * (1.f + frand() * 0.35f), o = 7 + frand() * 4;
        int curl = frand() < 0.2f;
        float m = curl ? 0.55f : 1.f;
        fx_add(t->x + cosf(a) * o, t->y + sinf(a) * o, cosf(a) * sp * m, sinf(a) * sp * m, (curl ? 0.55f : 0.85f) * R / sp, RGBA(238, 247, 255, curl ? 130 : 160), curl ? 11 : 10);
    }
    if (nsm) {
        t->spray += dt * (14.f + fminf(30.f, nw * 0.25f));
        while (t->spray >= 1.f) {
            t->spray -= 1.f;
            float *q = sm[xr() % (uint32_t)nsm];
            float sp = fminf(70.f, W) * (1.1f + frand() * 0.8f);
            fx_add(q[0] + frands() * 2, q[1] + frands() * 2, q[2] * sp + frands() * 6, q[3] * sp + frands() * 6 - 5, 0.35f + frand() * 0.3f, RGBA(214, 238, 255, 210), 12);
        }
    }
    t->firing = any;
}

static int water_near(float x, float y) {
    int cx = (int)(x / GS), cy = (int)(y / GS);
    for (int j = cy - 2; j <= cy + 2; j++)
        for (int i = cx - 2; i <= cx + 2; i++)
            if (i >= 0 && j >= 0 && i < GW && j < GH && S->g[j * GW + i].n >= 1.f) return 1;
    return 0;
}

static void t_howitzer(Turret *t, int ti, float dt) {
    t->scanT -= dt;
    t->tgtT += dt;
    float tx, ty;
    if (t->scanT <= 0) {
        t->scanT = 0.5f;
        if (t->tgtT < 1.4f && water_near(t->tgx, t->tgy) && sq(t->tgx - t->x) + sq(t->tgy - t->y) <= sq(t->range)) t->tgtT = 0;
        else if (pick_target(t, 22, t->range, 0, &tx, &ty)) { t->tgx = tx; t->tgy = ty; t->tgtT = 0; }
    }
    int want = t->tgtT < 1.4f;
    t->elev = want ? fminf(1.f, t->elev + dt / 0.55f) : fmaxf(0.f, t->elev - dt / 0.8f);
    float ta = atan2f(t->tgy - t->y, t->tgx - t->x), da = ta - t->ang;
    while (da > PI) da -= 2 * PI;
    while (da < -PI) da += 2 * PI;
    if (want) t->ang = turn_to(t->ang, ta, 0.8f * (1.f + ST.t[TT_HOWITZER].turn) * (1.f + 0.1f * t->flv) * (t->build == 2 ? 0.8f : 1.f) * dt);
    if (!want || t->elev < 1.f || t->cd > 0 || t->rld > 0 || fabsf(da) > 0.06f) return;
    if (!water_near(t->tgx, t->tgy)) { t->scanT = 0; return; }
    tx = t->tgx; ty = t->tgy;
    t->cd += 1.f / t->rate;
    use_ammo(t);
    if (G.nsh >= MAXSHELL) return;
    Shell *s = &G.sh[G.nsh++];
    float mxp = t->x + cosf(t->ang) * 5.f, myp = t->y + sinf(t->ang) * 5.f;
    float d = sqrtf(sq(tx - mxp) + sq(ty - myp));
    s->sx = mxp; s->sy = myp; s->tx = tx + frands() * 3; s->ty = ty + frands() * 3;
    s->t = 0; s->T = (0.55f + d / 260.f) * (1.f - t->s2);
    s->dmg = t->dmg; s->rad = t->s1; s->src = ti; s->cluster = (int)t->s3;
    sfx_play(SFX_MORTAR);
    t->flashT = 0.14f;
    for (int k = 0; k < 10; k++) {
        float a = frand() * 2 * PI, sp = 8 + frand() * 16;
        fx_add(mxp + cosf(a) * 3, myp + sinf(a) * 3, cosf(a) * sp, sinf(a) * sp - 6, 0.6f + frand() * 0.4f, RGBA(190, 186, 180, 255), 9);
    }
    for (int k = 0; k < 6; k++) {
        float a = frand() * 2 * PI, sp = 30 + frand() * 40;
        fx_add(mxp, myp, cosf(a) * sp, sinf(a) * sp, 0.18f + frand() * 0.15f, RGBA(255, 210, 120, 255), 8);
    }
}

static void t_singularity(Turret *t, int ti, float dt) {
    t->spin += dt * 4;
    if (t->aimMode != AIM_MANUAL) {
        t->retarget -= dt;
        if (t->retarget <= 0) {
            float gx, gy;
            t->retarget = 0.3f;
            t->hasT = pick_target(t, 0, t->range, 0, &gx, &gy);
            if (t->hasT) { t->tgx = gx; t->tgy = gy; }
        }
        if (t->hasT) {
            float dx = t->tgx - t->tx, dy = t->tgy - t->ty, d = sqrtf(dx * dx + dy * dy), mv = 50.f * dt;
            if (d > mv) { t->tx += dx / d * mv; t->ty += dy / d * mv; } else { t->tx = t->tgx; t->ty = t->tgy; }
        }
    }
    if (t->act > 0) {
        t->act -= dt;
        float R = t->s2, cx = t->tx, cy = t->ty;
        int x0 = clampi((int)(cx - R), 0, MW - 1), x1 = clampi((int)(cx + R), 0, MW - 1);
        int y0 = clampi((int)(cy - R), 0, MH - 1), y1 = clampi((int)(cy + R), 0, MH - 1);
        float budget = t->dmg * dt;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                int p = y * MW + x;
                if (S->head[p] < 0) continue;
                float dx = cx - (x + 0.5f), dy = cy - (y + 0.5f), d2 = dx * dx + dy * dy;
                if (d2 > R * R) continue;
                float d = sqrtf(d2) + 0.01f;
                for (int i = S->head[p]; i >= 0; i = S->nxt[i]) {
                    if (!S->alive[i]) continue;
                    if (d < 7.f && budget > 0) {
                        if (S->hp[i] > 0) S->dealt += S->hp[i];
                        S->alive[i] = 0; S->killed += 1; S->kills[ti]++;
                        budget -= 1;
                        continue;
                    }
                    float f = 1900.f * dt * (0.5f + 0.5f * (1 - d / R));
                    float sw = d > 10.f ? 0.4f : 0.f;
                    S->vx[i] += dx / d * f - dy / d * f * sw;
                    S->vy[i] += dy / d * f + dx / d * f * sw;
                }
            }
        if (frand() < 0.7f) {
            float a = frand() * 2 * PI, r = R * (0.6f + frand() * 0.4f);
            fx_add(cx + cosf(a) * r, cy + sinf(a) * r, -cosf(a) * r * 1.8f, -sinf(a) * r * 1.8f, 0.5f, RGBA(190, 120, 255, 255), 7);
        }
        if (t->act <= 0) {
            t->actCd = 1.f / t->rate;
            if (t->s3 > 0) {
                heat_set(HT_ELEC, 1.f);
                dmg_disk(cx, cy, R * 1.4f, 320, ti, 1.f, 40, 20);
                ring_add(cx, cy, R * 1.4f, 0.5f, 3);
                sfx_play(SFX_BOOM);
                G.shake = fmaxf(G.shake, 2);
            }
        }
        return;
    }
    if (t->actCd > 0) { t->actCd -= dt; return; }
    float R = t->s2;
    int any = 0;
    for (int dy = -(int)R; dy <= (int)R && !any; dy += 2)
        for (int dx = -(int)R; dx <= (int)R && !any; dx += 2) {
            int x = (int)t->tx + dx, y = (int)t->ty + dy;
            if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
            if (S->g[(y >> 1) * GW + (x >> 1)].n > 0.4f) any = 1;
        }
    if (!any) { t->actCd = 0.3f; return; }
    t->act = t->s1;
    sfx_play(SFX_VOID);
    ring_add(t->tx, t->ty, R, 0.4f, 3);
}

static void foot_check(int ti) {
    Turret *t = &G.tur[ti];
    int land = 0, tot = 0, rl = 0, rt = 0;
    for (int y = t->fy - 1; y <= t->fy + TFOOT; y++)
        for (int x = t->fx - 1; x <= t->fx + TFOOT; x++) {
            if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
            int p = y * MW + x;
            int in = x >= t->fx && y >= t->fy && x < t->fx + TFOOT && y < t->fy + TFOOT;
            if (in) { tot++; land += S->land[p]; }
            else { rt++; if (S->land[p] || S->solid[p] == SO_ROCK || S->solid[p] == SO_TURRET || S->solid[p] == SO_WALL) rl++; }
        }
    if (land < tot * 0.62f || rl < rt * 0.22f) turret_start_fall(ti, 0);
}

#define OS_T 2.6f
static uint8_t osCd[NCELL];
static int osScan;
static float osTok;

static void oversplash_event(float wx, float wy, float dx, float dy, float str, int lava) {
    G.osEvents++;
    float px = -dy, py = dx, lx = wx + dx * 4.f, ly = wy + dy * 4.f;
    G.osX = lx; G.osY = ly;
    int n = 10 + (int)(14 * str);
    uint32_t c0 = lava ? RGBA(255, 200, 100, 255) : RGBA(236, 248, 255, 255), c1 = lava ? RGBA(240, 110, 40, 255) : RGBA(130, 196, 252, 255);
    for (int k = 0; k < n && G.nfx < MAXFX - 120; k++) {
        float sp = 22.f + frand() * (24.f + 30.f * str), j = frands() * 18.f;
        fx_add(wx + frands() * 2.f, wy + frands() * 2.f, dx * sp + px * j, dy * sp + py * j - 34.f - frand() * (26.f + 30.f * str), 0.45f + frand() * 0.3f, (k % 3) ? c0 : c1, 14);
    }
    for (int k = 0; k < 4; k++) fx_add(wx + frands() * 2.f, wy + frands() * 2.f, frands() * 10.f + dx * 8.f, frands() * 10.f + dy * 8.f, 0.3f, c0, 2);
    ring_add(lx, ly, 3.f + 3.f * str, 0.35f, 1);
    float R = 3.f + 3.f * str, mul = (0.5f + str) * (lava ? 3.f : 1.f);
    for (int k = 0; k < 4 + (int)(6 * str) && G.nfx < MAXFX - 120; k++) {
        float a = frand() * 2 * PI, d = sqrtf(frand()) * (R + 2.f);
        int qx = (int)(lx + cosf(a) * d), qy = (int)(ly + sinf(a) * d);
        if (qx >= 0 && qy >= 0 && qx < MW && qy < MH && S->land[qy * MW + qx]) fx_add((float)qx, (float)qy, 0, 0, 1.2f + frand() * 0.8f, lava ? RGBA(120, 40, 20, 255) : RGBA(24, 56, 110, 255), 15);
    }
    for (int i = 0; i < G.ntur; i++) {
        Turret *t = &G.tur[i];
        if (!t->alive || t->fall > 0 || sq(t->x - lx) + sq(t->y - ly) > sq(R + 6.f)) continue;
        t->hp -= (3.f + 0.02f * t->hpMax) * mul;
        t->hitT = 0.15f;
    }
    int lastWall = -1, R0 = (int)ceilf(R);
    for (int yy = (int)ly - R0; yy <= (int)ly + R0; yy++)
        for (int xx = (int)lx - R0; xx <= (int)lx + R0; xx++) {
            if (xx < 0 || yy < 0 || xx >= MW || yy >= MH || sq(xx - lx) + sq(yy - ly) > R * R) continue;
            int p = yy * MW + xx, so = S->solid[p];
            if ((so == SO_WALL || so == SO_BARR || so == SO_ICE) && S->obj[p] != lastWall) { lastWall = S->obj[p]; obj_impact(so, S->obj[p], p, 9000.f * mul, lava); continue; }
            if (!S->land[p] || so) continue;
            S->dur[p] -= (2.f + 5.f * str) * erod_of(S->mat[p]) * S->erosionMult * (S->reinf[p] ? 0.18f : 1.f);
            if (S->dur[p] <= 0) terrain_collapse(p);
        }
    if (G.sfxCd[SFX_SPLASH] <= 0) { sfx_play(SFX_SPLASH); G.sfxCd[SFX_SPLASH] = 0.18f; }
}

static void oversplash_update(float dt) {
    osTok = fminf(6.f, osTok + dt * 4.f);
    int rows = GH / 3 + 1, lava = S->theme == THEME_LAVA;
    for (int r = 0; r < rows && osTok >= 1.f; r++) {
        int cy = (osScan + r) % GH;
        if (cy < 1 || cy >= GH - 1) continue;
        for (int cx = 1; cx < GW - 1; cx++) {
            int c = cy * GW + cx;
            if (osCd[c]) { osCd[c]--; continue; }
            const Cell *g = &S->g[c];
            if (g->n < 0.9f) continue;
            float vx = g->mx / g->n, vy = g->my / g->n;
            float bi = -1e9f, bx = 0, by = 0;
            int nland = 0;
            for (int ny = -1; ny <= 1; ny++)
                for (int nx = -1; nx <= 1; nx++) {
                    if (!nx && !ny) continue;
                    int q = (cy + ny) * 2 * MW + (cx + nx) * 2, nl = S->land[q] + S->land[q + 1] + S->land[q + MW] + S->land[q + MW + 1];
                    if (nl < 3) continue;
                    nland++;
                    float il = 1.f / sqrtf((float)(nx * nx + ny * ny)), ux = nx * il, uy = ny * il, imp = ux * vx + uy * vy;
                    if (imp > bi) { bi = imp; bx = ux; by = uy; }
                }
            if (!nland) continue;
            float P = g->n * (1.f + fmaxf(0.f, bi) / 22.f) * (nland >= 5 ? 1.25f : 1.f);
            if (P < OS_T || frand() > (P - OS_T) * 0.6f) continue;
            osTok -= 1.f;
            float str = clampf((P - OS_T) / 3.f, 0, 1);
            oversplash_event(cx * 2 + 1.f, cy * 2 + 1.f, bx, by, str, lava);
            osCd[c] = 40;
            for (int ny = -2; ny <= 2; ny++)
                for (int nx = -2; nx <= 2; nx++) {
                    int q = (cy + ny) * GW + cx + nx;
                    if (cy + ny >= 0 && cy + ny < GH && cx + nx >= 0 && cx + nx < GW && osCd[q] < 20) osCd[q] = 20;
                }
        }
    }
    osScan = (osScan + rows) % GH;
}

void firezone_add(float x, float y, float r, float life) {
    int id = G.nfz;
    if (id >= MAXFZ) {
        id = 0;
        for (int i = 1; i < MAXFZ; i++) if (G.fz[i].life < G.fz[id].life) id = i;
    } else G.nfz++;
    G.fz[id] = (FireZone){x, y, r, life, life, 0};
}

static void firezones_update(float dt) {
    for (int z = 0; z < G.nfz; z++) {
        FireZone *f = &G.fz[z];
        f->life -= dt;
        if (f->life <= 0) { G.fz[z--] = G.fz[--G.nfz]; continue; }
        int R = (int)ceilf(f->r);
        for (int yy = (int)f->y - R; yy <= (int)f->y + R; yy++)
            for (int xx = (int)f->x - R; xx <= (int)f->x + R; xx++) {
                if (xx < 0 || yy < 0 || xx >= MW || yy >= MH || sq(xx - f->x) + sq(yy - f->y) > f->r * f->r) continue;
                if (S->solid[yy * MW + xx] == SO_ICE) {
                    int wi = S->obj[yy * MW + xx];
                    if (wi >= 0 && wi < MAXWALLS && G.walls[wi].alive && G.walls[wi].user == 7) ice_vaporize(wi);
                    continue;
                }
                for (int i = S->head[yy * MW + xx]; i >= 0; i = S->nxt[i])
                    if (S->alive[i] && S->burn[i] < 0.6f) S->burn[i] = 0.9f;
            }
        float k = f->life / f->lifeMax;
        f->acc += dt * f->r * 5.f * (0.4f + 0.6f * k);
        while (f->acc >= 1.f && G.nfx < MAXFX - 200) {
            f->acc -= 1.f;
            float a = frand() * 2 * PI, d = sqrtf(frand()) * f->r;
            fx_add(f->x + cosf(a) * d, f->y + sinf(a) * d, frands() * 4, -12 - frand() * 14, 0.3f + frand() * 0.3f, RGBA(255, 190, 70, 255), 3);
            if (frand() < 0.12f) fx_add(f->x + cosf(a) * d, f->y + sinf(a) * d, frands() * 3, -6 - frand() * 6, 0.9f + frand() * 0.6f, RGBA(60, 54, 56, 140), 9);
        }
    }
}

static void explode(float x, float y, float r, float dmg, int src, int big) {
    heat_set(HT_BLAST, 1.f);
    int k = dmg_disk(x, y, r, dmg, src, 1.f, 50.f, big ? 30 : 12);
    (void)k;
    ring_add(x, y, r * (big ? 1.3f : 0.95f), big ? 0.09f : 0.07f, 6);
    ring_add(x, y, r * (big ? 1.0f : 0.85f), big ? 0.45f : 0.36f, 4);
    ring_add(x, y, r, 0.3f, 0);
    ring_add(x, y, r * 0.9f, 0.24f, 7);
    for (int i = 0; i < (big ? 12 : 7); i++) {
        float a = frand() * 2 * PI, sp = 30 + frand() * 50;
        int land = (int)x >= 0 && (int)y >= 0 && (int)x < MW && (int)y < MH && S->head[(int)y * MW + (int)x] < 0;
        fx_add(x + cosf(a) * r * 0.3f, y + sinf(a) * r * 0.3f, cosf(a) * sp, sinf(a) * sp - 40, 0.45f + frand() * 0.3f, land ? RGBA(110, 84, 56, 255) : RGBA(170, 214, 250, 255), 13);
    }
    G.shake = fminf(G.shake + (big ? 0.2f : 0.06f), 0.5f);
    if (src >= 0 && src < MAXTUR && G.tur[src].type == TT_HOWITZER && ST.t[TT_HOWITZER].incend > 0) firezone_add(x, y, r * 0.85f, ST.t[TT_HOWITZER].incend);
    for (int i = 0; i < (big ? 40 : 10); i++) {
        float a = frand() * 2 * PI, sp = 20 + frand() * (big ? 90 : 45);
        fx_add(x, y, cosf(a) * sp, sinf(a) * sp, 0.3f + frand() * 0.35f, RGBA(255, 170, 60, 255), 3);
    }
    for (int i = 0; i < (big ? 10 : 4); i++) {
        float a = frand() * 2 * PI, sp = 30 + frand() * 70;
        fx_add(x, y, cosf(a) * sp, sinf(a) * sp, 0.5f + frand() * 0.5f, RGBA(255, 226, 130, 255), 8);
    }
    for (int i = 0; i < (big ? 8 : 3); i++) fx_add(x + frands() * r * 0.5f, y + frands() * r * 0.5f, frands() * 6, -5 - frand() * 6, 1.0f + frand() * 0.8f, RGBA(64, 58, 60, 150), 9);
    for (int i = 0; i < (big ? 14 : 6); i++) spray(x + frands() * r, y + frands() * r);
}

static int hitbuf[6000];
static float hitd[6000];
static int cmp_hit(const void *a, const void *b) {
    float da = hitd[*(const int *)a], db = hitd[*(const int *)b];
    return da < db ? -1 : da > db;
}
static int order[6000];

static void skybolt_fire(float x, float y, float R, int maxHits, float dmg) {
    int n = 0;
    for (int yy = (int)(y - R); yy <= (int)(y + R); yy++)
        for (int xx = (int)(x - R); xx <= (int)(x + R); xx++) {
            if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) continue;
            float d2 = sq(xx - x) + sq(yy - y);
            if (d2 > R * R) continue;
            int p = yy * MW + xx;
            if (S->head[p] < 0 || n >= 6000) continue;
            hitbuf[n] = p; hitd[n] = d2 + frand() * 30; order[n] = n; n++;
        }
    qsort(order, (size_t)n, sizeof(int), cmp_hit);
    int hits = 0, lines = 0;
    float lx = x, ly = y;
    for (int k = 0; k < n && hits < maxHits; k++) {
        int p = hitbuf[order[k]];
        for (int i = S->head[p]; i >= 0 && hits < maxHits; i = S->nxt[i]) {
            if (!S->alive[i]) continue;
            S->heat[i] = 1.f; S->htype[i] = HT_ELEC;
            dmg_particle(i, dmg, 66);
            hits++;
        }
        if (lines < 40 && (k % 7) == 0) {
            float px = (float)(p % MW), py = (float)(p / MW);
            line_add(lx, ly, px, py, 0.3f, RGBA(170, 200, 255, 255), 3);
            if (lines % 2 == 0) ring_add(px, py, 3 + frand() * 2, 0.35f, 5);
            lines++;
            if (lines % 3 == 0) { lx = x; ly = y; } else { lx = px; ly = py; }
        }
    }
    line_add(x + frands() * 30, -MAPY - 5.f, x, y, 0.4f, RGBA(255, 255, 255, 255), 4);
    ring_add(x, y, 10, 0.3f, 2);
    G.flash = 0.22f;
    G.shake = fmaxf(G.shake, 3);
}

int ability_ready(int ab) {
    return ST.a[ab].unlocked && !G.L.noAbilities && G.abCharges[ab] > 0 && G.L.started && !G.L.finished;
}

void ability_cast(int ab, float x, float y, float x2, float y2) {
    if (!ability_ready(ab)) return;
    AStat *a = &ST.a[ab];
    switch (ab) {
    case AB_METEOR:
        if (G.nst < MAXSTRIKE) {
            Strike *s = &G.st[G.nst++];
            s->x = x; s->y = y; s->t = 0; s->T = 0.75f; s->r = 24 * a->radius; s->dmg = 520 * a->power; s->kind = 0;
        }
        sfx_play(SFX_METEOR);
        break;
    case AB_ICEDAM: {
        float dx = x2 - x, dy = y2 - y, L = sqrtf(dx * dx + dy * dy), mx = 70 * a->radius;
        if (L < 4) { x2 = x + 10; L = 10; dx = 10; dy = 0; }
        if (L > mx) { x2 = x + dx / L * mx; y2 = y + dy / L * mx; }
        if (wall_place((int)x, (int)y, (int)x2, (int)y2, SO_ICE, 0, 520 * a->power, 11 * a->radius) < 0) return;
        sfx_play(SFX_ICE);
        break;
    }
    case AB_SKYBOLT:
        if (G.nst < MAXSTRIKE) {
            Strike *s = &G.st[G.nst++];
            s->x = x; s->y = y; s->t = 0; s->T = 0.18f; s->r = 48 * a->radius; s->dmg = 460 * a->power; s->kind = 1;
        }
        sfx_play(SFX_THUNDER);
        break;
    case AB_BACKWASH:
        G.backwashT = 3.2f * a->radius;
        sfx_play(SFX_BACKWASH);
        break;
    }
    int maxc = a->charges;
    if (G.abCharges[ab] == maxc) G.abCd[ab] = AB_CD[ab] * a->cd;
    G.abCharges[ab]--;
}

static void ability_tick(float dt) {
    for (int k = 0; k < AB_COUNT; k++) {
        if (!ST.a[k].unlocked) continue;
        if (G.abCharges[k] < ST.a[k].charges && G.L.started) {
            G.abCd[k] -= dt;
            if (G.abCd[k] <= 0) {
                G.abCharges[k]++;
                if (G.abCharges[k] < ST.a[k].charges) G.abCd[k] += AB_CD[k] * ST.a[k].cd;
                else G.abCd[k] = 0;
            }
        }
    }
    for (int i = 0; i < G.nst; i++) {
        Strike *s = &G.st[i];
        s->t += dt;
        if (s->kind == 0 && frand() < 0.8f) {
            float k = s->t / s->T, sx = s->x + (1 - k) * 90, sy = s->y - (1 - k) * 160;
            fx_add(sx, sy, frands() * 10, frands() * 10, 0.4f, RGBA(255, 150, 40, 255), 3);
        }
        if (s->t >= s->T) {
            if (s->kind == 0) {
                heat_set(HT_FIRE, 1.f);
                dmg_disk(s->x, s->y, s->r, s->dmg, 64, 0.4f, 110, 40);
                ring_add(s->x, s->y, s->r * 0.9f, 0.6f, 4);
                ring_add(s->x, s->y, s->r, 0.6f, 0);
                ring_add(s->x, s->y, s->r * 1.4f, 0.8f, 1);
                for (int k = 0; k < 40; k++) {
                    float a = frand() * 2 * PI, sp = 30 + frand() * 80;
                    fx_add(s->x, s->y, cosf(a) * sp, sinf(a) * sp, 0.5f + frand() * 0.4f, RGBA(255, 160, 50, 255), 3);
                }
                for (int k = 0; k < 30; k++) steam(s->x + frands() * s->r, s->y + frands() * s->r);
                sfx_play(SFX_BOOM);
                G.shake = fmaxf(G.shake, 5);
                G.flash = 0.2f;
            } else {
                skybolt_fire(s->x, s->y, s->r, (int)(260 * ST.a[AB_SKYBOLT].power), s->dmg);
            }
            G.st[i--] = G.st[--G.nst];
        }
    }
    if (G.backwashT > 0) {
        G.backwashT -= dt;
        float str = 700.f * ST.a[AB_BACKWASH].power * dt;
        for (int i = 0; i < S->np; i++) {
            int p = (int)S->py[i] * MW + (int)S->px[i];
            S->vx[i] -= S->fdx[p] * str;
            S->vy[i] -= S->fdy[p] * str;
        }
        if (frand() < 0.9f) {
            int i = S->np ? (int)(xr() % (uint32_t)S->np) : -1;
            if (i >= 0) {
                int p = (int)S->py[i] * MW + (int)S->px[i];
                fx_add(S->px[i], S->py[i], -S->fdx[p] * 80, -S->fdy[p] * 80, 0.4f, RGBA(220, 245, 255, 200), 6);
            }
        }
    }
}

static void update_projectiles(float dt) {
    for (int i = 0; i < G.npel; i++) {
        Pellet *p = &G.pel[i];
        int dead = 0;
        float spd = sqrtf(p->vx * p->vx + p->vy * p->vy), steps = spd * dt;
        int ns = (int)ceilf(steps);
        float sx = p->vx * dt / ns, sy = p->vy * dt / ns, sl = steps / ns;
        for (int k = 0; k < ns && !dead; k++) {
            p->x += sx; p->y += sy; p->trav += sl;
            int ix = (int)p->x, iy = (int)p->y;
            if (ix < 0 || iy < 0 || ix >= MW || iy >= MH) { dead = 1; break; }
            int q = iy * MW + ix;
            if (S->solid[q] && S->solid[q] != SO_TURRET && S->solid[q] != SO_ICE) { dead = 1; fx_add(p->x, p->y, 0, 0, 0.1f, RGBA(255, 255, 200, 255), 4); break; }
            if (p->trav >= p->tdist && p->kind == 1) {
                seed_disk(p->x, p->y, p->splash, p->dmg, G.tur[p->src].s2, p->src);
                dead = 1;
                break;
            }
            if (p->trav >= p->tdist) {
                int st = 1;
                heat_set(HT_BLAST, 0.45f);
                diskFall = 0.3f;
                dmg_disk(p->x, p->y, p->splash, p->dmg, p->src, 1.f, 0, 1);
                diskFall = 0.5f;
                (void)st;
                if (S->pc[q] || S->g[(iy >> 1) * GW + (ix >> 1)].n > 0.3f) {
                    if ((xr() & 1) == 0) spray(p->x, p->y);
                    ring_add(p->x, p->y, p->splash * 0.6f, 0.18f, 4);
                }
                if (--p->pierce < 0) dead = 1;
                else p->tdist += p->splash * 2.2f;
            }
        }
        p->life -= dt;
        if (p->life <= 0) dead = 1;
        if (dead) G.pel[i--] = G.pel[--G.npel];
    }
    for (int i = 0; i < G.nsh; i++) {
        Shell *s = &G.sh[i];
        s->t += dt;
        if (s->t >= s->T) {
            if (s->cluster > 0) {
                for (int k = 0; k < s->cluster; k++) {
                    float a = frand() * 2 * PI, r = 4 + frand() * 12;
                    explode(s->tx + cosf(a) * r, s->ty + sinf(a) * r, s->rad * 0.6f, s->dmg * 0.75f, s->src, 0);
                }
            } else explode(s->tx, s->ty, s->rad, s->dmg, s->src, s->rad > 14);
            sfx_play(SFX_BOOM);
            G.shake = fmaxf(G.shake, s->rad > 14 ? 2.5f : 1.2f);
            G.sh[i--] = G.sh[--G.nsh];
        }
    }
}

static void update_fx(float dt) {
    for (int i = 0; i < G.nfx; i++) {
        Fx *f = &G.fx[i];
        f->life -= dt;
        if (f->life <= 0) { G.fx[i--] = G.fx[--G.nfx]; continue; }
        f->x += f->vx * dt; f->y += f->vy * dt;
        if (f->kind == 3 || f->kind == 8 || f->kind == 9) {
            int in = 0;
            for (int k = 0; k < S->ncamp; k++)
                if (sq(f->x - S->cx[k]) + sq(f->y - S->cy[k]) < sq(S->cr[k] + 2)) in = 1;
            if (in) { G.fx[i--] = G.fx[--G.nfx]; continue; }
        }
        switch (f->kind) {
        case 1: f->vx *= 0.97f; f->vy -= 4 * dt; break;
        case 2: f->vx *= 0.9f; f->vy *= 0.9f; break;
        case 3: f->vx *= 0.92f; f->vy *= 0.92f; break;
        case 5: f->vx *= 0.9f; f->vy *= 0.9f; break;
        case 8: f->vx *= 0.95f; f->vy = f->vy * 0.95f - 6 * dt; break;
        case 9: f->vx *= 0.96f; f->vy = f->vy * 0.97f - 3 * dt; break;
        case 7: break;
        case 10: {
            float w = sinf(f->ph + (f->lifeMax - f->life) * 6.5f) * 1.1f * dt, c = cosf(w), s = sinf(w);
            float vx = f->vx * c - f->vy * s;
            f->vy = f->vx * s + f->vy * c; f->vx = vx;
            break;
        }
        case 11: f->vx *= 0.985f; f->vy *= 0.985f; break;
        case 12: f->vx *= 0.96f; f->vy = f->vy * 0.96f + 14 * dt; break;
        case 13: f->vx *= 0.97f; f->vy += 160 * dt; break;
        case 14: f->vx *= 0.985f; f->vy += 150 * dt; break;
        case 15: break;
        case 16: f->vx *= 0.96f; f->vy = f->vy * 0.97f - 4 * dt; break;
        case 17: f->vx *= 0.93f; f->vy *= 0.93f; break;
        case 18: f->vx *= 0.965f; f->vy *= 0.965f; break;
        default: break;
        }
    }
    for (int i = 0; i < G.nln; i++) {
        G.ln[i].life -= dt;
        if (G.ln[i].life <= 0) G.ln[i--] = G.ln[--G.nln];
    }
    for (int i = 0; i < G.nrg; i++) {
        G.rg[i].life -= dt;
        if (G.rg[i].life <= 0) G.rg[i--] = G.rg[--G.nrg];
    }
}

void combat_update(float dt) {
    fxBudget = 160;
    for (int i = 0; i < 32; i++)
        if (G.sfxCd[i] > 0) G.sfxCd[i] -= dt;
    for (int ti = 0; ti < G.ntur; ti++) {
        Turret *t = &G.tur[ti];
        if (!t->alive) continue;
        if (t->fall > 0) {
            t->fall += dt;
            if (t->fall > 1.0f) turret_finalize_fall(ti);
            continue;
        }
        if (t->hitT > 0) t->hitT -= dt;
        if (t->sfxT > 0) t->sfxT -= dt;
        if (t->flashT > 0) t->flashT -= dt;
        if (t->flv >= 5 && frand() < dt * 2.5f) fx_add(t->x + frands() * 7, t->y + frands() * 5, frands() * 3, -8 - frand() * 6, 0.7f + frand() * 0.4f, TIER_RGBA[5], 1);
        if (ST.regen > 0 && t->hp < t->hpMax) t->hp = fminf(t->hpMax, t->hp + t->hpMax * 0.01f * ST.regen * dt);
        if (t->type == TT_BASE) { t->hp = t->hpMax; t->hitT = 0; t->footCheck = 0; }
        if (t->hp <= 0) { turret_start_fall(ti, 1); continue; }
        if (t->type != TT_BASE && (t->footCheck || ((ti + (int)(G.L.t * 4)) % 8 == 0))) { t->footCheck = 0; foot_check(ti); if (t->fall > 0) continue; }
        if (!G.L.started) { t->firing = 0; continue; }
        if (t->magMax > 0) {
            if (t->rld > 0) {
                t->rld -= dt;
                if (t->rld <= 0) { t->rld = 0; t->mag = t->magMax; sfx_play(SFX_RELOAD); }
            } else if (t->idleT > 0.4f && t->mag < t->magMax) t->mag = fminf(t->magMax, t->mag + t->magMax / fmaxf(0.3f, t->rldMax) * dt);
        }
        t->idleT += dt;
        if (t->warm > 0) { t->warm -= dt; continue; }
        if (t->cd > 0) t->cd -= dt;
        t->firing = 0;
        switch (t->type) {
        case TT_REPEATER: case TT_BASE: t_repeater(t, ti, dt); break;
        case TT_SCORCHER: t_scorcher(t, ti, dt); break;
        case TT_ARC: t_arc(t, ti, dt); break;
        case TT_LANCE: t_lance(t, ti, dt); break;
        case TT_GUST: t_gust(t, ti, dt); break;
        case TT_HOWITZER: t_howitzer(t, ti, dt); break;
        case TT_SINGULARITY: t_singularity(t, ti, dt); break;
        case TT_CRYO: t_cryo(t, ti, dt); break;
        case TT_SEED: t_seeder(t, ti, dt); break;
        }
    }
    int damGone = 0;
    for (int i = 0; i < G.nwalls; i++) {
        Wall *w = &G.walls[i];
        if (!w->alive) continue;
        if (w->hitT > 0) w->hitT -= dt;
        if (w->lifeMax > 0) {
            w->life -= dt;
            if (w->life <= 0) { wall_break(i); continue; }
        }
        if (w->dam && w->decay > 0 && G.L.started && !G.L.finished && G.L.t >= w->decayAt) {
            w->hp -= w->decay * dt;
            int stg = (int)((1.f - w->hp / w->hpMax) * 4.f);
            if (stg > w->stage && stg < 4) {
                w->stage = stg;
                uint32_t dc = w->style == 2 ? RGBA(214, 242, 255, 255) : w->style == 1 ? RGBA(196, 168, 112, 255) : RGBA(150, 150, 158, 255);
                for (int k = 0; k < 14 + stg * 6 && w->n > 0; k++) {
                    int q = w->pix[xr() % (uint32_t)w->n];
                    fx_add((float)(q % MW) + 0.5f, (float)(q / MW) + 0.5f, frands() * 24, frands() * 24, 0.6f + frand() * 0.4f, dc, 5);
                }
                if (G.sfxCd[SFX_CRUMBLE] <= 0) { sfx_play(SFX_CRUMBLE); G.sfxCd[SFX_CRUMBLE] = 0.3f; }
            }
            if (w->hp < w->hpMax * 0.25f && (xr() & 7) == 0 && w->n > 0 && G.nfx < MAXFX - 200) {
                int q = w->pix[xr() % (uint32_t)w->n];
                fx_add((float)(q % MW) + 0.5f, (float)(q / MW) + 0.5f, frands() * 10, frands() * 10 - 6, 0.5f, w->style == 2 ? RGBA(214, 242, 255, 255) : RGBA(140, 130, 120, 255), 5);
            }
        }
        if (w->hp <= 0) {
            if (w->dam) {
                damGone = 1;
                float cx = (w->x0 + w->x1) * 0.5f, cy = (w->y0 + w->y1) * 0.5f;
                ring_add(cx, cy, 34, 0.7f, 7);
                ring_add(cx, cy, 20, 0.5f, w->style == 2 ? 1 : 0);
            }
            wall_break(i);
        }
    }
    if (damGone) {
        sim_refield();
        G.damBroke++;
        G.shake = fmaxf(G.shake, 6.f);
        sfx_play(SFX_BOOM);
    }
    update_projectiles(dt);
    ability_tick(dt);
    firezones_update(dt);
    update_fx(dt);
    if (G.shake > 0) G.shake = fmaxf(0, G.shake - dt * 12);
    if (G.flash > 0) G.flash -= dt;
    if (G.campHitT > 0) G.campHitT -= dt;
}

static const float BASE_ANG[3] = {-PI / 2, 0.26f, PI - 0.26f};

static float base_aim(const Camp *c, float x, float y) {
    int best = 1 << 30;
    float ax = 0, ay = 0, stop = sq(c->r + 26.f);
    for (int s = 0; s < S->nsx; s++) {
        int px = clampi((int)S->sx[s], 0, MW - 1), py = clampi((int)S->sy[s], 0, MH - 1), n = 0;
        while (n < 4000 && sq(px - c->x) + sq(py - c->y) > stop) {
            int nx = px, ny = py;
            float bd = S->dist[py * MW + px];
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int qx = px + dx, qy = py + dy;
                    if ((!dx && !dy) || qx < 0 || qy < 0 || qx >= MW || qy >= MH) continue;
                    float d = S->dist[qy * MW + qx];
                    if (d < bd) { bd = d; nx = qx; ny = qy; }
                }
            if (nx == px && ny == py) break;
            px = nx; py = ny; n++;
        }
        if (sq(px - c->x) + sq(py - c->y) <= stop + 1.f && n < best) { best = n; ax = (float)px; ay = (float)py; }
    }
    if (best == 1 << 30) return atan2f(y - c->y, x - c->x);
    return atan2f(ay - y, ax - x);
}

int base_place(int k, int g) {
    if (k < 0 || k >= G.L.ncamps || g < 0 || g > 2) return -1;
    int id = -1;
    for (int i = 0; i < MAXTUR; i++)
        if (!G.tur[i].alive) { id = i; break; }
    if (id < 0) return -1;
    const Camp *c = &G.L.camps[k];
    float d = c->r + 2.f;
    int bx = (int)floorf(c->x + cosf(BASE_ANG[g]) * d), by = (int)floorf(c->y + sinf(BASE_ANG[g]) * d);
    Turret *t = &G.tur[id];
    memset(t, 0, sizeof *t);
    t->alive = 1; t->type = TT_BASE;
    t->x = bx + 0.5f; t->y = by - 9.5f;
    t->fx = bx - TFOOT / 2; t->fy = by - TFOOT / 2;
    t->magJ = 0.72f + 0.56f * frand();
    t->tgtT = 9.f;
    t->iceW = -1;
    tstats(TT_BASE, 0, t);
    t->hp = t->hpMax;
    t->mag = t->magMax;
    t->ang = t->aim = base_aim(c, t->x, t->y);
    t->aimMode = aim_default(TT_BASE);
    t->mpx = t->x + cosf(t->aim) * 40.f; t->mpy = t->y + sinf(t->aim) * 40.f;
    if (id >= G.ntur) G.ntur = id + 1;
    return id;
}

void preview_begin(int type, PvSpot *sp) {
    S->dealt = 0;
    memset(S->mud, 0, sizeof S->mud);
    memset(S->reinf, 0, sizeof S->reinf);
    sim_clear_particles();
    for (int i = 0; i < MAXTUR; i++) G.tur[i].alive = 0;
    for (int i = 0; i < MAXWALLS; i++) G.walls[i].alive = 0;
    G.ntur = G.nwalls = 0;
    level_generate_preview(&G.L, type, sp);
    G.npel = G.nsh = G.nln = G.nfx = G.nrg = G.nst = G.nfz = 0;
    G.backwashT = 0; G.secondWindUsed = 1;
    G.shake = G.flash = G.campHitT = 0;
    G.L.started = 1;
}

void preview_turret(int type, int build, int x, int y, float aim, float tx, float ty) {
    for (int i = 0; i < MAXTUR; i++)
        if (G.tur[i].alive) turret_remove(i, 0);
    G.npel = G.nsh = G.nln = G.nrg = G.nst = G.nfz = 0;
    if (type == TT_BASE) {
        int id = base_place(0, 0);
        if (id >= 0) { G.tur[id].aimMode = AIM_FRONT; G.tur[id].ang = G.tur[id].aim; }
        return;
    }
    int id = turret_place(type, build, x, y, aim);
    if (id < 0) return;
    Turret *t = &G.tur[id];
    t->warm = 0; t->ang = aim;
    t->aimMode = TT_AIMED[type] ? AIM_MANUAL : type == TT_HOWITZER ? AIM_DEEP : AIM_FRONT;
    if (type == TT_SINGULARITY) { t->tx = tx; t->ty = ty; }
}

int g_keepStats;

void game_start_level(int level, int mode) {
    S->dealt = 0;
    G.fieldSpent = 0;
    memset(S->mud, 0, sizeof S->mud);
    memset(S->reinf, 0, sizeof S->reinf);
    if (!g_keepStats) stats_compute();
    sim_clear_particles();
    for (int i = 0; i < MAXTUR; i++) G.tur[i].alive = 0;
    for (int i = 0; i < MAXWALLS; i++) G.walls[i].alive = 0;
    G.ntur = G.nwalls = 0;
    if (mode == MODE_ENDLESS) level_generate_endless(level, &G.L);
    else level_generate(level, mode, &G.L);
    memset(G.used, 0, sizeof G.used);
    memset(G.lost, 0, sizeof G.lost);
    G.wallsUsed = 0;
    G.woodUsed = 0;
    G.npel = G.nsh = G.nln = G.nfx = G.nrg = G.nst = G.nfz = 0;
    G.osEvents = 0;
    osTok = 0;
    memset(osCd, 0, sizeof osCd);
    G.backwashT = 0;
    G.secondWindUsed = 0;
    G.runKilled = G.runAbsorbed = 0;
    G.shake = G.flash = G.campHitT = 0;
    for (int k = 0; k < AB_COUNT; k++) {
        G.abCharges[k] = ST.headStart ? ST.a[k].charges : 0;
        G.abCd[k] = ST.headStart ? 0 : AB_CD[k] * ST.a[k].cd * 0.5f;
    }
    float bh = 500 * (1 + (level * 0.1f));
    if (level == 1) wall_place(193, 144, 219, 134, SO_BARR, 0, bh, 0);
    if (level == 5) {
        wall_place(318, 128, 326, 146, SO_BARR, 0, bh, 0);
        wall_place(333, 154, 342, 172, SO_BARR, 0, bh, 0);
        wall_place(393, 34, 404, 52, SO_WALL, 0, ST.wallHP, 0);
        wall_place(196, 52, 206, 72, SO_WALL, 0, ST.wallHP, 0);
        if (mode == MODE_CHALLENGE) {
            wall_place(280, 150, 290, 180, SO_BARR, 0, bh, 0);
            wall_place(160, 196, 178, 222, SO_BARR, 0, bh, 0);
        }
    }
    if (level == 8) {
        wall_place(300, 30, 300, 50, SO_BARR, 0, bh, 0);
        wall_place(470, 160, 490, 160, SO_BARR, 0, bh, 0);
    }
    if (level == 11) {
        wall_place(330, 60, 330, 80, SO_WALL, 0, ST.wallHP, 0);
        wall_place(250, 205, 262, 222, SO_BARR, 0, bh, 0);
    }
    if (level == 17) {
        wall_place(108, 80, 132, 80, SO_BARR, 0, bh * 1.5f, 0);
        wall_place(508, 80, 532, 80, SO_BARR, 0, bh * 1.5f, 0);
    }
    G.damBroke = 0;
    const DamDef *dd;
    int dstyle, nd = level_dams(level, &dd, &dstyle);
    for (int k = 0; k < nd; k++) {
        int id = wall_place_r((int)dd[k].x0, (int)dd[k].y0, (int)dd[k].x1, (int)dd[k].y1, SO_WALL, 0, 3000.f, 0, 3.6f);
        if (id < 0) continue;
        Wall *w = &G.walls[id];
        w->dam = k + 1; w->style = dstyle; w->brk = dd[k].brk;
        if (G.L.endless) {
            float t1 = end_t0(&G.L, dd[k].brk), t0 = end_t0(&G.L, dd[k].brk - 3);
            w->decayAt = t0;
            w->decay = w->hpMax / fmaxf(10.f, t1 - t0);
        }
    }
    if (nd > 0) sim_refield();
    if (ST.t[TT_BASE].unlocked)
        for (int k = 0; k < G.L.ncamps; k++)
            for (int g = 0; g < ST.t[TT_BASE].count && g < 3; g++) base_place(k, g);
    sim_build_lists();
}

static void finish(int won) {
    G.L.finished = 1;
    G.L.won = won;
    G.L.perfect = won && (G.L.campHP >= G.L.campHPMax * 0.99f);
    sfx_play(won ? SFX_WIN : SFX_LOSE);
}

void game_update(float dt) {
    LevelRun *L = &G.L;
    if (L->started && !L->finished) {
        level_spawn_update(L, dt);
        double ab0 = S->absorbed;
        sim_step(dt);
        if (S->absorbed > ab0) { G.campHitT = 0.25f; if (G.sfxCd[SFX_CAMP] <= 0) { sfx_play(SFX_CAMP); G.sfxCd[SFX_CAMP] = 0.6f; } }
        for (int k = 0; k < S->nfire && G.nfx < MAXFX - 300; k++)
            if (xr() & 1) fx_add(S->fire[k][0] + frands(), S->fire[k][1], frands() * 4, -10 - frand() * 12, 0.25f + frand() * 0.25f, RGBA(255, 200, 60, 255), 3);
        for (int k = 0; k < S->nspl && k < 6 && G.nfx < MAXFX - 200; k++) {
            float *q = S->spl[k];
            uint32_t col = S->splLava[k] ? RGBA(255, 176, 70, 255) : ((xr() & 1) ? RGBA(206, 238, 255, 255) : RGBA(120, 190, 250, 255));
            for (int j = 0; j < 2; j++) fx_add(q[0], q[1], q[2] * 0.6f + frands() * 26, q[3] * 0.6f + frands() * 26, 0.25f + frand() * 0.25f, col, 2);
        }
        oversplash_update(dt);
        combat_update(dt);
        L->campHP = L->campHPMax - (float)S->campDmg * (1.f - ST.sandbag);
        G.runKilled = S->killed;
        G.runAbsorbed = S->absorbed;
        if (ST.secondWind && !G.secondWindUsed && L->campHP < L->campHPMax * 0.25f) {
            G.secondWindUsed = 1;
            G.backwashT = 3.f;
            sfx_play(SFX_BACKWASH);
        }
        if (L->campHP <= 0) { L->campHP = 0; finish(0); }
        else if (L->t > L->endT) {
            L->recede = L->t - L->endT;
            if (L->recede > 22.f && S->np > 0) {
                int kill = S->np / 30 + 20;
                for (int i = 0; i < S->np && kill > 0; i += 1 + (int)(xr() % 7u)) { S->alive[i] = 0; kill--; }
            }
            if (S->np == 0 || L->recede > 40.f) finish(1);
        }
    } else {
        if (!L->started && !L->finished) {
            L->prep += dt;
            if (L->prep >= PREP_MAX) { L->started = 1; sfx_play(SFX_SURGE); }
        }
        combat_update(dt);
    }
}

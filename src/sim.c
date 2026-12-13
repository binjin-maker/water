#include "game.h"

void par_init(void);
void par_run(void (*fn)(int, int, void *), void *arg);
int par_threads(void);

Sim *S;
static uint32_t rs = 2463534242u;
uint32_t xr(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
float frand(void) { return (xr() >> 8) * (1.0f / 16777216.0f); }
float frands(void) { return frand() * 2.f - 1.f; }
void rng_seed(uint32_t s) { rs = s ? s : 1; }

#define C_DEPTH 1.5f
#define GRAV 520.f
#define AMAX 2400.f
#define VMAX 95.f
#define FRICT 1.0f
#define PICB 0.12f
#define K_BANK 4.8f
#define K_SCOUR 0.54f
#define K_SHEAR 1.2f
#define LAVA_ERO 9.f
#define K_FIELD 1.65f

static const float ERODK[MAT_COUNT] = {1.0f, 1.0f, 2.2f, 1.35f, 0.0f, 1.5f, 0.35f, 0.3f};
float erod_of(int m) { return ERODK[m]; }

#define MAXTH 8
#define EROCAP 65536
#define OBCAP 16384
typedef struct { int p; float a; } EroEv;
typedef struct { int so, id, pix, lava; float sp; } ObEv;
typedef struct {
    EroEv ero[EROCAP]; int nero;
    ObEv ob[OBCAP]; int nob;
    double absorbed, campDmg, killed;
    float ab[8][4];
    uint8_t abLava[8];
    int nab;
    float fp[8][2];
    int nfp;
    uint32_t napalm;
    double dealt;
    int gr[64], ngr;
    float *pg;
    uint32_t rs;
} TLocal;
static TLocal *TL[MAXTH];
static float *tmpf[8];
static uint8_t *tmpb[4];
static int *cellCount;
static int stepNo;

Sim *sim_new(void) {
    Sim *s = calloc(1, sizeof(Sim));
    s->px = malloc(sizeof(float) * MAXP);
    s->py = malloc(sizeof(float) * MAXP);
    s->vx = malloc(sizeof(float) * MAXP);
    s->vy = malloc(sizeof(float) * MAXP);
    s->hp = malloc(sizeof(float) * MAXP);
    s->burn = malloc(sizeof(float) * MAXP);
    s->heat = malloc(sizeof(float) * MAXP);
    s->seed = calloc(MAXP, sizeof(float));
    s->pt = malloc(MAXP);
    s->alive = malloc(MAXP);
    s->htype = malloc(MAXP);
    s->sown = calloc(MAXP, 1);
    s->nxt = malloc(sizeof(int) * MAXP);
    s->erosionMult = 1.f;
    s->speedMult = 1.f;
    return s;
}

void sim_alloc(void) {
    S = calloc(1, sizeof(Sim));
    S->px = malloc(sizeof(float) * MAXP);
    S->py = malloc(sizeof(float) * MAXP);
    S->vx = malloc(sizeof(float) * MAXP);
    S->vy = malloc(sizeof(float) * MAXP);
    S->hp = malloc(sizeof(float) * MAXP);
    S->burn = malloc(sizeof(float) * MAXP);
    S->heat = malloc(sizeof(float) * MAXP);
    S->seed = calloc(MAXP, sizeof(float));
    S->pt = malloc(MAXP);
    S->alive = malloc(MAXP);
    S->htype = malloc(MAXP);
    S->sown = calloc(MAXP, 1);
    S->nxt = malloc(sizeof(int) * MAXP);
    for (int k = 0; k < 8; k++) tmpf[k] = malloc(sizeof(float) * MAXP);
    for (int k = 0; k < 4; k++) tmpb[k] = malloc(MAXP);
    cellCount = malloc(sizeof(int) * (NCELL + 1));
    S->erosionMult = 1.f;
    S->speedMult = 1.f;
    par_init();
    for (int t = 0; t < MAXTH; t++) {
        TL[t] = calloc(1, sizeof(TLocal));
        TL[t]->pg = malloc(sizeof(float) * NCELL * 3);
        TL[t]->rs = 0x9E3779B9u * (uint32_t)(t + 1);
    }
}

void sim_clear_particles(void) {
    S->np = 0;
    S->killed = S->absorbed = S->spawned = S->campDmg = 0;
    memset(S->kills, 0, sizeof S->kills);
    memset(S->head, 0xff, sizeof S->head);
    memset(S->pc, 0, sizeof S->pc);
    memset(S->g, 0, sizeof S->g);
    S->collapses = 0;
}

void terrain_dirty(int p) {
    if (!S->dirty[p]) {
        S->dirty[p] = 1;
        S->dirtyList[S->ndirty++] = p;
    }
}

void sim_cell_update(int cx, int cy) {
    int c = cy * GW + cx, ns = 0;
    float m = 1e9f;
    for (int dy = 0; dy < 2; dy++)
        for (int dx = 0; dx < 2; dx++) {
            int p = (cy * 2 + dy) * MW + cx * 2 + dx;
            if (S->solid[p]) ns++;
            else if (S->h[p] < m) m = S->h[p];
        }
    S->gSolid[c] = ns >= 3;
    S->gT[c] = m > 1e8f ? 1000.f : m;
}

void sim_all_cells(void) {
    for (int cy = 0; cy < GH; cy++)
        for (int cx = 0; cx < GW; cx++) sim_cell_update(cx, cy);
}

static int cstack[8192];
void terrain_collapse(int p0) {
    int sp = 0;
    cstack[sp++] = p0;
    while (sp) {
        int p = cstack[--sp];
        if (!S->land[p] || S->mat[p] == MAT_ROCK) continue;
        int so = S->solid[p];
        if (so && so != SO_TURRET) continue;
        if (S->mat[p] == MAT_ICE && S->meltHP > 0) {
            uint32_t r = xr();
            for (int k = 0; k < 2; k++)
                if ((r >> (k * 8) & 255) < 150) sim_spawn(p % MW + 0.5f, p / MW + 0.5f, (int)((r >> 16) & 15) - 7.5f, (int)((r >> 20) & 15) - 7.5f, S->meltHP, PT_WATER);
        }
        S->land[p] = 0;
        S->h[p] = S->fl[p];
        S->dur[p] = 0;
        S->deco[p] = 0;
        S->reinf[p] = 0;
        S->collapses++;
        int x = p % MW, y = p / MW;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int xx = x + dx, yy = y + dy;
                if (xx >= 0 && yy >= 0 && xx < MW && yy < MH) terrain_dirty(yy * MW + xx);
            }
        sim_cell_update(x >> 1, y >> 1);
        on_collapse(p);
        if (so == SO_TURRET) continue;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                if (!dx && !dy) continue;
                int xx = x + dx, yy = y + dy;
                if (xx < 1 || yy < 1 || xx >= MW - 1 || yy >= MH - 1) continue;
                int q = yy * MW + xx;
                if (!S->land[q] || S->solid[q] || S->mat[q] == MAT_ROCK || S->reinf[q]) continue;
                int cnt = 0;
                for (int ey = -1; ey <= 1; ey++)
                    for (int ex = -1; ex <= 1; ex++) {
                        if (!ex && !ey) continue;
                        if (S->land[q + ey * MW + ex]) cnt++;
                    }
                if (cnt <= 2 && sp < 8180) cstack[sp++] = q;
            }
    }
}

int sim_spawn(float x, float y, float vx, float vy, float hp, int type) {
    if (S->np >= MAXP) return -1;
    if (x < 0.5f || y < 0.5f || x > MW - 0.51f || y > MH - 0.51f) return -1;
    int p = (int)y * MW + (int)x;
    if (S->solid[p]) return -1;
    int i = S->np++;
    S->px[i] = x; S->py[i] = y; S->vx[i] = vx; S->vy[i] = vy;
    S->hp[i] = hp; S->burn[i] = 0; S->seed[i] = 0; S->pt[i] = (uint8_t)type; S->alive[i] = 1;
    S->heat[i] = 0; S->htype[i] = 0;
    S->spawned += 1;
    return i;
}

int dmg_particle(int i, float d, int src) {
    if (!S->alive[i]) return 0;
    float h = S->hp[i];
    S->dealt += d < h ? d : (h > 0 ? h : 0);
    S->hp[i] -= d;
    if (S->hp[i] <= 0) {
        S->alive[i] = 0;
        S->killed += 1;
        if (src >= 0 && src < 96) S->kills[src]++;
        return 1;
    }
    return 0;
}

void sim_build_lists(void) {
    memset(S->head, 0xff, sizeof S->head);
    memset(S->pc, 0, sizeof S->pc);
    memset(S->cheat, 0, sizeof S->cheat);
    for (int i = 0; i < S->np; i++) {
        int x = (int)S->px[i], y = (int)S->py[i], p = y * MW + x;
        S->nxt[i] = S->head[p];
        S->head[p] = i;
        if (S->pc[p] < 255) S->pc[p]++;
        float h = S->heat[i];
        if (h > 0.02f) {
            int c = (y >> 1) * GW + (x >> 1), hv = (int)(h * 255);
            if (hv > S->cheat[c]) { S->cheat[c] = (uint8_t)hv; S->chtype[c] = S->htype[i]; }
        }
    }
}

static inline void bil(float x, float y, int *c, float *w) {
    float fx = x * 0.5f - 0.5f, fy = y * 0.5f - 0.5f;
    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    if (fx > GW - 1.001f) fx = GW - 1.001f;
    if (fy > GH - 1.001f) fy = GH - 1.001f;
    int ix = (int)fx, iy = (int)fy;
    float tx = fx - ix, ty = fy - iy;
    *c = iy * GW + ix;
    w[0] = (1 - tx) * (1 - ty); w[1] = tx * (1 - ty); w[2] = (1 - tx) * ty; w[3] = tx * ty;
}

static inline int blk(int p, float surf) {
    if (S->solid[p]) return 2;
    if (S->land[p] && S->h[p] > surf + 0.25f) return 1;
    return 0;
}

static inline void split(int n, int tid, int nth, int *a, int *b) {
    *a = (int)((long long)n * tid / nth);
    *b = (int)((long long)n * (tid + 1) / nth);
}

static void ph_splat(int tid, int nth, void *arg) {
    (void)arg;
    float *pg = TL[tid]->pg;
    memset(pg, 0, sizeof(float) * NCELL * 3);
    int a, b;
    split(S->np, tid, nth, &a, &b);
    const float *X = S->px, *Y = S->py, *VX = S->vx, *VY = S->vy;
    for (int i = a; i < b; i++) {
        int c; float w[4];
        bil(X[i], Y[i], &c, w);
        float vx = VX[i], vy = VY[i];
        float *q = pg + c * 3;
        q[0] += w[0]; q[1] += w[0] * vx; q[2] += w[0] * vy;
        q[3] += w[1]; q[4] += w[1] * vx; q[5] += w[1] * vy;
        q += GW * 3;
        q[0] += w[2]; q[1] += w[2] * vx; q[2] += w[2] * vy;
        q[3] += w[3]; q[4] += w[3] * vx; q[5] += w[3] * vy;
    }
}

static void ph_reduce(int tid, int nth, void *arg) {
    (void)arg;
    int a, b, NTt = nth;
    split(NCELL, tid, nth, &a, &b);
    for (int c = a; c < b; c++) {
        float n = 0, mx = 0, my = 0;
        for (int t = 0; t < NTt; t++) {
            const float *q = TL[t]->pg + c * 3;
            n += q[0]; mx += q[1]; my += q[2];
        }
        S->g[c].n = n; S->g[c].mx = mx; S->g[c].my = my;
        S->gS[c] = S->gT[c] + C_DEPTH * n;
    }
}

static void ph_accel(int tid, int nth, void *arg) {
    (void)arg;
    int a, b;
    split(GH, tid, nth, &a, &b);
    const float *gS = S->gS, *gT = S->gT;
    const uint8_t *gs = S->gSolid;
    for (int cy = a; cy < b; cy++)
        for (int cx = 0; cx < GW; cx++) {
            int c = cy * GW + cx;
            Cell *g = &S->g[c];
            if (gs[c]) { g->ax = g->ay = 0; continue; }
            float Sc = gS[c];
            float Sl = Sc, Sr = Sc, Su = Sc, Sd = Sc;
            if (cx > 0 && !gs[c - 1]) Sl = gT[c - 1] > Sc ? Sc : gS[c - 1];
            if (cx < GW - 1 && !gs[c + 1]) Sr = gT[c + 1] > Sc ? Sc : gS[c + 1];
            if (cy > 0 && !gs[c - GW]) Su = gT[c - GW] > Sc ? Sc : gS[c - GW];
            if (cy < GH - 1 && !gs[c + GW]) Sd = gT[c + GW] > Sc ? Sc : gS[c + GW];
            float ax = -GRAV * (Sr - Sl) * 0.25f, ay = -GRAV * (Sd - Su) * 0.25f;
            float a2 = ax * ax + ay * ay;
            if (a2 > AMAX * AMAX) { float k = AMAX / sqrtf(a2); ax *= k; ay *= k; }
            g->ax = ax; g->ay = ay;
        }
}

typedef struct { float dt; } MoveArg;

static void ph_move(int tid, int nth, void *arg) {
    float dt = ((MoveArg *)arg)->dt;
    TLocal *T = TL[tid];
    T->nero = T->nob = 0;
    T->absorbed = T->campDmg = T->killed = 0;
    T->napalm = 0;
    T->dealt = 0;
    T->ngr = 0;
    T->nab = 0;
    T->nfp = 0;
    uint32_t r = T->rs;
    int a, b;
    split(S->np, tid, nth, &a, &b);
    float *X = S->px, *Y = S->py, *VX = S->vx, *VY = S->vy;
    const Cell *G = S->g;
    const float spm = S->speedMult;
    const float frW = 1.f - FRICT * dt, frL = 1.f - FRICT * 1.8f * dt;
    const float em = S->erosionMult;
    float ccx[2], ccy[2], ccr[2];
    int nc = S->ncamp;
    for (int k = 0; k < nc; k++) { ccx[k] = S->cx[k]; ccy[k] = S->cy[k]; ccr[k] = S->cr[k] * S->cr[k]; }
    for (int i = a; i < b; i++) {
        if (!S->alive[i]) continue;
        int lava = S->pt[i] == PT_LAVA;
        if (S->burn[i] > 0) {
            S->burn[i] -= dt;
            T->dealt += S->hp[i] > 0 ? fminf(55.f * dt, S->hp[i]) : 0;
            S->hp[i] -= 55.f * dt;
            if (S->heat[i] < 0.7f) { S->heat[i] = 0.7f; S->htype[i] = HT_FIRE; }
            if (S->hp[i] <= 0) { S->alive[i] = 0; T->killed += 1; T->napalm++; continue; }
            if (T->nfp < 8) {
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                if ((r >> 27) == 0) { T->fp[T->nfp][0] = X[i]; T->fp[T->nfp][1] = Y[i]; T->nfp++; }
            }
        }
        if (S->heat[i] > 0) S->heat[i] -= dt * 0.5f;
        float sd = S->seed[i];
        if (sd > 0) {
            sd -= dt;
            S->seed[i] = sd > 0 ? sd : -1.f;
            S->heat[i] = 0.36f + 0.3f * clampf(1.f - sd * 0.125f, 0, 1); S->htype[i] = HT_SEED;
        }
        const int sdd = S->seed[i] != 0;
        if (S->seed[i] < 0 && T->ngr < 64) T->gr[T->ngr++] = i;
        int c; float w[4];
        bil(X[i], Y[i], &c, w);
        const Cell *g0 = G + c, *g1 = g0 + 1, *g2 = g0 + GW, *g3 = g2 + 1;
        float ax = w[0] * g0->ax + w[1] * g1->ax + w[2] * g2->ax + w[3] * g3->ax;
        float ay = w[0] * g0->ay + w[1] * g1->ay + w[2] * g2->ay + w[3] * g3->ay;
        float ms = w[0] * g0->n + w[1] * g1->n + w[2] * g2->n + w[3] * g3->n;
        float am = (lava ? 0.45f : 1.f) * spm * (sdd ? 0.45f : 1.f);
        float vx = VX[i] + ax * dt * am, vy = VY[i] + ay * dt * am;
        if (ms > 0.25f) {
            float mx = w[0] * g0->mx + w[1] * g1->mx + w[2] * g2->mx + w[3] * g3->mx;
            float my = w[0] * g0->my + w[1] * g1->my + w[2] * g2->my + w[3] * g3->my;
            float im = 1.f / ms;
            const float pb = sdd ? PICB * 0.4f : PICB;
            vx += (mx * im - vx) * pb;
            vy += (my * im - vy) * pb;
        }
        float fr = (lava ? frL : frW) * (sdd ? 1.f - 3.5f * dt : 1.f);
        vx *= fr; vy *= fr;
        float vmax = VMAX * spm * (lava ? 0.55f : 1.f) * (sdd ? 0.2f : 1.f);
        float sp2 = vx * vx + vy * vy;
        if (sp2 > vmax * vmax) { float k = vmax / sqrtf(sp2); vx *= k; vy *= k; sp2 = vmax * vmax; }
        float x = X[i], y = Y[i];
        float nx = x + vx * dt, ny = y + vy * dt;
        if (nx < 0.5f) { nx = 0.5f; vx = -vx * 0.2f; }
        else if (nx > MW - 0.51f) { nx = MW - 0.51f; vx = -vx * 0.2f; }
        if (ny < 0.5f) { ny = 0.5f; vy = -vy * 0.2f; }
        else if (ny > MH - 0.51f) { ny = MH - 0.51f; vy = -vy * 0.2f; }
        int p0 = (int)y * MW + (int)x, p1 = (int)ny * MW + (int)nx;
        if (p1 != p0) {
            float surf = S->gS[((int)y >> 1) * GW + ((int)x >> 1)];
            int bk = blk(p1, surf);
            if (bk) {
                float sp = sqrtf(sp2);
                if (bk == 1) {
                    if (T->nero < EROCAP) {
                        T->ero[T->nero].p = p1;
                        T->ero[T->nero].a = sp * K_BANK * ERODK[S->mat[p1]] * em * (lava ? LAVA_ERO : 1.f) * (S->reinf[p1] ? 0.18f : 1.f);
                        T->nero++;
                    }
                } else if (S->solid[p1] >= SO_WALL && T->nob < OBCAP) {
                    ObEv *e = &T->ob[T->nob++];
                    e->so = S->solid[p1]; e->id = S->obj[p1]; e->pix = p1; e->sp = sp; e->lava = lava;
                }
                int pa = (int)y * MW + (int)nx, pb = (int)ny * MW + (int)x;
                int okA = (pa == p0) || !blk(pa, surf);
                int okB = (pb == p0) || !blk(pb, surf);
                if (okA && (fabsf(vx) >= fabsf(vy) || !okB)) { ny = y; vy = -vy * 0.15f; }
                else if (okB) { nx = x; vx = -vx * 0.15f; }
                else {
                    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                    float j1 = ((r & 0xFFFF) / 32768.f - 1.f) * 3.f, j2 = (((r >> 16) & 0xFFFF) / 32768.f - 1.f) * 3.f;
                    nx = x; ny = y; vx = -vx * 0.3f + j1; vy = -vy * 0.3f + j2;
                }
            }
        }
        int pn = (int)ny * MW + (int)nx;
        if (sp2 > 64.f && T->nero < EROCAP) {
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            int dir = r & 3, q = pn + (dir == 0 ? 1 : dir == 1 ? -1 : dir == 2 ? MW : -MW);
            if (q >= 0 && q < NPIX && S->land[q] && S->mat[q] != MAT_ROCK) {
                T->ero[T->nero].p = q;
                T->ero[T->nero].a = sqrtf(sp2) * dt * K_SHEAR * ERODK[S->mat[q]] * em * (lava ? LAVA_ERO : 1.f) * (S->reinf[q] ? 0.18f : 1.f);
                T->nero++;
            }
        }
        if (S->land[pn] && sp2 > 36.f && T->nero < EROCAP) {
            T->ero[T->nero].p = pn;
            T->ero[T->nero].a = sqrtf(sp2) * dt * K_SCOUR * ERODK[S->mat[pn]] * em * (lava ? LAVA_ERO : 1.f) * (S->reinf[pn] ? 0.18f : 1.f);
            T->nero++;
        }
        X[i] = nx; Y[i] = ny; VX[i] = vx; VY[i] = vy;
        for (int k = 0; k < nc; k++) {
            float dx = nx - ccx[k], dy = ny - ccy[k];
            if (dx * dx + dy * dy < ccr[k]) {
                S->alive[i] = 0;
                T->absorbed += 1;
                T->campDmg += lava ? 4.0 : 1.0;
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                if (T->nab < 8 && (T->nab < 2 || (r & 7) == 0)) {
                    T->ab[T->nab][0] = nx; T->ab[T->nab][1] = ny; T->ab[T->nab][2] = vx; T->ab[T->nab][3] = vy;
                    T->abLava[T->nab++] = (uint8_t)lava;
                }
                break;
            }
        }
    }
    T->rs = r;
}

static void spatial_sort(void) {
    int n = S->np;
    memset(cellCount, 0, sizeof(int) * (NCELL + 1));
    int *cid = S->nxt;
    for (int i = 0; i < n; i++) {
        int c = ((int)S->py[i] >> 1) * GW + ((int)S->px[i] >> 1);
        cid[i] = c;
        cellCount[c + 1]++;
    }
    for (int c = 0; c < NCELL; c++) cellCount[c + 1] += cellCount[c];
    float *src[8] = {S->px, S->py, S->vx, S->vy, S->hp, S->burn, S->heat, S->seed};
    for (int i = 0; i < n; i++) {
        int d = cellCount[cid[i]]++;
        for (int k = 0; k < 8; k++) tmpf[k][d] = src[k][i];
        tmpb[0][d] = S->pt[i];
        tmpb[1][d] = S->alive[i];
        tmpb[2][d] = S->htype[i];
        tmpb[3][d] = S->sown[i];
    }
    float *t;
    t = S->px; S->px = tmpf[0]; tmpf[0] = t;
    t = S->py; S->py = tmpf[1]; tmpf[1] = t;
    t = S->vx; S->vx = tmpf[2]; tmpf[2] = t;
    t = S->vy; S->vy = tmpf[3]; tmpf[3] = t;
    t = S->hp; S->hp = tmpf[4]; tmpf[4] = t;
    t = S->burn; S->burn = tmpf[5]; tmpf[5] = t;
    t = S->heat; S->heat = tmpf[6]; tmpf[6] = t;
    t = S->seed; S->seed = tmpf[7]; tmpf[7] = t;
    uint8_t *u;
    u = S->pt; S->pt = tmpb[0]; tmpb[0] = u;
    u = S->alive; S->alive = tmpb[1]; tmpb[1] = u;
    u = S->htype; S->htype = tmpb[2]; tmpb[2] = u;
    u = S->sown; S->sown = tmpb[3]; tmpb[3] = u;
}

static void field_erosion(float dt) {
    const float em = S->erosionMult * (S->theme == THEME_LAVA ? LAVA_ERO * 0.6f : 1.f);
    for (int c = 0; c < NCELL; c++) {
        const Cell *g = &S->g[c];
        if (g->n < 0.08f) continue;
        float vx = g->mx / g->n, vy = g->my / g->n, sp = sqrtf(vx * vx + vy * vy);
        if (sp < 6.f) continue;
        float base = K_FIELD * fminf(g->n, 2.f) * sp * dt * em;
        int cx = (c % GW) * 2, cy = (c / GW) * 2;
        for (int py = cy - 1; py <= cy + 2; py++) {
            if (py < 1 || py >= MH - 1) continue;
            for (int px = cx - 1; px <= cx + 2; px++) {
                if (px < 1 || px >= MW - 1) continue;
                if ((py == cy - 1 || py == cy + 2) && (px == cx - 1 || px == cx + 2)) continue;
                int p = py * MW + px;
                if (!S->land[p] || S->mat[p] == MAT_ROCK) continue;
                int so = S->solid[p];
                if (so && so != SO_TURRET) continue;
                S->dur[p] -= base * ERODK[S->mat[p]] * (S->reinf[p] ? 0.18f : 1.f) * (so == SO_TURRET ? 0.5f : 1.f);
                if (S->dur[p] <= 0) terrain_collapse(p);
            }
        }
    }
}

static int grow_ok(int x, int y, int empty) {
    if (x < 1 || y < 1 || x >= MW - 1 || y >= MH - 1) return 0;
    int p = y * MW + x;
    if (S->land[p] || S->solid[p]) return 0;
    for (int k = 0; k < S->ncamp; k++)
        if (sq(x - S->cx[k]) + sq(y - S->cy[k]) < sq(S->cr[k] + 5)) return 0;
    for (int k = 0; k < S->nsx; k++)
        if (sq(x - S->sx[k]) + sq(y - S->sy[k]) < 16 * 16) return 0;
    if (empty)
        for (int j = S->head[p]; j >= 0; j = S->nxt[j])
            if (S->alive[j] && S->seed[j] == 0) return 0;
    return 1;
}

static void grow_px(int x, int y) {
    int p = y * MW + x;
    S->land[p] = 1; S->mat[p] = MAT_GRASS; S->deco[p] = 0; S->reinf[p] = 0;
    S->h[p] = S->fl[p] + 12.f;
    S->dur[p] = 30.f * ST.landDur;
    terrain_dirty(p);
    sim_cell_update(x >> 1, y >> 1);
}

void sim_grow(int i) {
    if (!S->alive[i] || S->seed[i] >= 0) return;
    static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    int x = (int)S->px[i], y = (int)S->py[i];
    if (grow_ok(x, y, 0)) grow_px(x, y);
    for (int k = 0, a = i & 3; k < 2; k++) {
        int d = (a + k * 2 + (i >> 2 & 1)) & 3;
        if (grow_ok(x + DX[d], y + DY[d], 1)) grow_px(x + DX[d], y + DY[d]);
    }
    if (S->hp[i] > 0) S->dealt += S->hp[i];
    S->alive[i] = 0;
    S->killed += 1;
    S->kills[91]++;
    if (S->sown[i] < 64) S->kills[S->sown[i]]++;
}

void sim_refresh_grid(void) {
    sim_build_lists();
    par_run(ph_splat, 0);
    par_run(ph_reduce, 0);
}

void sim_step(float dt) {
    if ((stepNo++ & 31) == 0 && S->np > 2000) { spatial_sort(); sim_build_lists(); }
    par_run(ph_splat, 0);
    par_run(ph_reduce, 0);
    par_run(ph_accel, 0);
    MoveArg ma = {dt};
    par_run(ph_move, &ma);
    int nth = par_threads();
    S->nspl = 0;
    S->nfire = 0;
    for (int t = 0; t < nth; t++) {
        TLocal *T = TL[t];
        for (int k = 0; k < T->nfp && S->nfire < 32; k++) { S->fire[S->nfire][0] = T->fp[k][0]; S->fire[S->nfire][1] = T->fp[k][1]; S->nfire++; }
        for (int k = 0; k < T->nab && S->nspl < 32; k++) {
            memcpy(S->spl[S->nspl], T->ab[k], sizeof T->ab[k]);
            S->splLava[S->nspl++] = T->abLava[k];
        }
        S->absorbed += T->absorbed;
        S->campDmg += T->campDmg;
        S->killed += T->killed;
        S->kills[90] += T->napalm;
        S->dealt += T->dealt;
        for (int k = 0; k < T->ngr; k++) sim_grow(T->gr[k]);
        for (int k = 0; k < T->nero; k++) {
            int p = T->ero[k].p;
            if (!S->land[p]) continue;
            S->dur[p] -= T->ero[k].a;
            if (S->dur[p] <= 0) terrain_collapse(p);
        }
        for (int k = 0; k < T->nob; k++) {
            ObEv *e = &T->ob[k];
            if (S->solid[e->pix] == e->so && S->obj[e->pix] == e->id) obj_impact(e->so, e->id, e->pix, e->sp, e->lava);
        }
    }
    if (stepNo & 1) field_erosion(dt * 2);
    int n = S->np, j = 0;
    float *X = S->px, *Y = S->py, *VX = S->vx, *VY = S->vy;
    for (int i = 0; i < n; i++) {
        if (!S->alive[i]) continue;
        if (i != j) {
            X[j] = X[i]; Y[j] = Y[i]; VX[j] = VX[i]; VY[j] = VY[i];
            S->hp[j] = S->hp[i]; S->burn[j] = S->burn[i]; S->seed[j] = S->seed[i]; S->pt[j] = S->pt[i]; S->alive[j] = 1;
            S->heat[j] = S->heat[i]; S->htype[j] = S->htype[i]; S->sown[j] = S->sown[i];
        }
        j++;
    }
    S->np = j;
    sim_build_lists();
}

typedef struct { float d; int p; } HN;
static HN *heap;
static int hn;
static void hpush(float d, int p) {
    int i = hn++;
    while (i > 0) {
        int pa = (i - 1) >> 1;
        if (heap[pa].d <= d) break;
        heap[i] = heap[pa];
        i = pa;
    }
    heap[i].d = d; heap[i].p = p;
}
static HN hpop(void) {
    HN top = heap[0], last = heap[--hn];
    int i = 0;
    for (;;) {
        int l = i * 2 + 1;
        if (l >= hn) break;
        int r = l + 1, m = (r < hn && heap[r].d < heap[l].d) ? r : l;
        if (heap[m].d >= last.d) break;
        heap[i] = heap[m];
        i = m;
    }
    if (hn > 0) heap[i] = last;
    return top;
}

void sim_compute_fields(void) {
    if (!heap) heap = malloc(sizeof(HN) * NPIX * 8);
    hn = 0;
    for (int p = 0; p < NPIX; p++) S->dist[p] = 1e9f;
    for (int k = 0; k < S->ncamp; k++) {
        int r = (int)S->cr[k] + 1;
        for (int y = (int)S->cy[k] - r; y <= (int)S->cy[k] + r; y++)
            for (int x = (int)S->cx[k] - r; x <= (int)S->cx[k] + r; x++) {
                if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
                if (sq(x - S->cx[k]) + sq(y - S->cy[k]) > sq(S->cr[k])) continue;
                int p = y * MW + x;
                S->dist[p] = 0;
                hpush(0, p);
            }
    }
    static const int ox[8] = {1, -1, 0, 0, 1, 1, -1, -1}, oy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (hn) {
        HN t = hpop();
        if (t.d > S->dist[t.p]) continue;
        int x = t.p % MW, y = t.p / MW;
        for (int k = 0; k < 8; k++) {
            int xx = x + ox[k], yy = y + oy[k];
            if (xx < 0 || yy < 0 || xx >= MW || yy >= MH) continue;
            int q = yy * MW + xx;
            if (S->mat[q] == MAT_ROCK || S->solid[q] == SO_WALL) continue;
            float cst = S->land[q] ? 5.f : 1.f;
            if (k >= 4) cst *= 1.4142f;
            float nd = t.d + cst;
            if (nd < S->dist[q]) {
                S->dist[q] = nd;
                hpush(nd, q);
            }
        }
    }
    float mx = 0;
    for (int p = 0; p < NPIX; p++)
        if (S->dist[p] < 1e8f && S->dist[p] > mx) mx = S->dist[p];
    for (int p = 0; p < NPIX; p++)
        if (S->dist[p] >= 1e8f) S->dist[p] = mx + 40;
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            int p = y * MW + x;
            float dl = x > 0 ? S->dist[p - 1] : S->dist[p], dr = x < MW - 1 ? S->dist[p + 1] : S->dist[p];
            float du = y > 0 ? S->dist[p - MW] : S->dist[p], dd = y < MH - 1 ? S->dist[p + MW] : S->dist[p];
            if (x > 0 && (S->mat[p - 1] == MAT_ROCK || S->solid[p - 1] == SO_WALL)) dl = S->dist[p];
            if (x < MW - 1 && (S->mat[p + 1] == MAT_ROCK || S->solid[p + 1] == SO_WALL)) dr = S->dist[p];
            if (y > 0 && (S->mat[p - MW] == MAT_ROCK || S->solid[p - MW] == SO_WALL)) du = S->dist[p];
            if (y < MH - 1 && (S->mat[p + MW] == MAT_ROCK || S->solid[p + MW] == SO_WALL)) dd = S->dist[p];
            float gx = dl - dr, gy = du - dd, m = sqrtf(gx * gx + gy * gy);
            if (m > 1e-4f) { S->fdx[p] = gx / m; S->fdy[p] = gy / m; }
            else { S->fdx[p] = S->fdy[p] = 0; }
        }
}

void sim_refield(void) {
    static float off[NPIX];
    for (int p = 0; p < NPIX; p++) off[p] = S->h[p] - S->fl[p];
    sim_compute_fields();
    for (int p = 0; p < NPIX; p++) {
        float fl = 2.f + 0.08f * S->dist[p];
        S->fl[p] = fl;
        S->h[p] = fl + off[p];
    }
    sim_all_cells();
    S->redraw = 1;
}

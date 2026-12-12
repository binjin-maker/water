#include "raylib.h"
#include "game.h"

#define SR 22050
#define VOICES 4
static Sound snd[SFX_COUNT][VOICES];
static int sndNext[SFX_COUNT];
static float sndVol[SFX_COUNT];
static float sndGap[SFX_COUNT];
static double lastPlay[SFX_COUNT];
static int audioOK;
int g_sfxMute;
static AudioStream amb;
static volatile float ambTarget;
static float ambCur, ambLp1, ambLp2, ambPh;
static volatile float fanTarget, frostTarget;
static float fanCur, fanL1, fanL2, fanPh, fanH;
static float frCur, frL1, frL2, frL3;
static uint32_t arng = 12345;

static float an(void) { arng ^= arng << 13; arng ^= arng >> 17; arng ^= arng << 5; return (arng & 0xFFFF) / 32768.f - 1.f; }

static void ambCb(void *buf, unsigned int frames) {
    short *o = (short *)buf;
    for (unsigned int i = 0; i < frames; i++) {
        ambCur += (ambTarget - ambCur) * 0.0004f;
        float w = an();
        ambLp1 += (w - ambLp1) * 0.08f;
        ambLp2 += (ambLp1 - ambLp2) * 0.15f;
        ambPh += 1.f / SR;
        float mod = 0.75f + 0.25f * sinf(ambPh * 0.7f) * sinf(ambPh * 1.9f);
        float s = (ambLp2 * 2.6f + ambLp1 * 0.5f) * mod * ambCur;
        fanCur += (fanTarget - fanCur) * 0.00012f;
        if (fanCur > 0.0005f) {
            float w2 = an();
            fanL1 += (w2 - fanL1) * 0.2f;
            fanL2 += (fanL1 - fanL2) * 0.05f;
            fanPh += 1.f / SR;
            fanH += 2 * PI * 92.f / SR;
            if (fanH > 2 * PI) fanH -= 2 * PI;
            float bp = 0.84f + 0.16f * sinf(fanPh * 2 * PI * 19.f), air = (fanL1 - fanL2 * 0.9f) * 1.2f;
            s += (air * bp + sinf(fanH) * 0.07f + sinf(fanH * 2.f) * 0.03f) * fanCur;
        }
        frCur += (frostTarget - frCur) * 0.0003f;
        if (frCur > 0.0005f) {
            float w3 = an();
            frL1 += (w3 - frL1) * 0.55f;
            frL2 += (frL1 - frL2) * 0.12f;
            frL3 += (frL2 - frL3) * 0.02f;
            float hiss = (frL1 - frL2) * 0.9f + (frL2 - frL3) * 0.7f;
            s += hiss * (0.9f + 0.1f * sinf(ambPh * 23.f)) * frCur;
        }
        if (s > 1) s = 1;
        if (s < -1) s = -1;
        o[i] = (short)(s * 30000);
    }
}

static Sound mk(float *b, int n) {
    short *d = MemAlloc(sizeof(short) * n);
    float pk = 0.0001f;
    for (int i = 0; i < n; i++) pk = fmaxf(pk, fabsf(b[i]));
    for (int i = 0; i < n; i++) d[i] = (short)(b[i] / pk * 0.9f * 32000);
    Wave w = {(unsigned int)n, SR, 16, 1, d};
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

static float env(float t, float a, float d) { return t < a ? t / a : expf(-(t - a) * d); }

static void gen(int id, float dur, int kind) {
    int n = (int)(dur * SR);
    float *b = calloc((size_t)n, sizeof(float));
    float lp = 0, lp2 = 0, ph = 0, ph2 = 0, hp = 0, prev = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR, k = t / dur, w = an(), s = 0;
        switch (kind) {
        case SFX_PELLET:
            hp = w - prev; prev = w;
            ph += 2 * PI * (1100 - 600 * k) / SR;
            s = (hp * 0.6f + sinf(ph) * 0.5f) * expf(-t * 70);
            break;
        case SFX_FLAME:
            lp += (w - lp) * 0.25f;
            s = lp * env(t, 0.02f, 9) * (1 + (an() > 0.97f ? 3 : 0));
            break;
        case SFX_ZAP:
            ph += 2 * PI * (2000 - 1500 * k) / SR;
            s = ((sinf(ph) > 0 ? 1 : -1) * 0.5f + w * 0.4f) * expf(-t * 25);
            break;
        case SFX_LASER:
            ph += 2 * PI * (1500 * expf(-t * 9) + 260) / SR;
            s = (sinf(ph) + 0.3f * sinf(ph * 2.01f)) * expf(-t * 14);
            break;
        case SFX_MORTAR:
            ph += 2 * PI * (110 - 60 * k) / SR;
            lp += (w - lp) * 0.1f;
            s = (sinf(ph) * 0.8f + lp * 1.5f) * expf(-t * 18);
            break;
        case SFX_BOOM:
            lp += (w - lp) * 0.06f;
            lp2 += (lp - lp2) * 0.2f;
            ph += 2 * PI * (60 - 25 * k) / SR;
            s = (lp2 * 3.f + sinf(ph) * 0.6f) * env(t, 0.005f, 5.5f);
            break;
        case SFX_GUST:
            lp += (w - lp) * 0.12f;
            lp2 += (lp - lp2) * 0.3f;
            s = (lp - lp2) * 2 * sinf(PI * k);
            break;
        case SFX_VOID:
            ph += 2 * PI * (55 + 25 * sinf(t * 18)) / SR;
            lp += (w - lp) * 0.03f;
            s = (sinf(ph) * 0.8f + lp * 2) * sinf(PI * k);
            break;
        case SFX_PLACE:
            ph += 2 * PI * (190 - 90 * k) / SR;
            s = sinf(ph) * expf(-t * 30) + w * 0.3f * expf(-t * 120);
            break;
        case SFX_REMOVE:
            ph += 2 * PI * (300 + 500 * k) / SR;
            s = sinf(ph) * expf(-t * 25);
            break;
        case SFX_WALL:
            lp += (w - lp) * 0.4f;
            ph += 2 * PI * 240 / SR;
            s = (lp + sinf(ph) * 0.4f) * expf(-t * 40);
            break;
        case SFX_FALL:
            lp += (w - lp) * (0.3f - 0.25f * k);
            ph += 2 * PI * (500 + 300 * sinf(t * 40)) / SR;
            s = lp * 2 * env(t, 0.01f, 5) + sinf(ph) * 0.15f * expf(-t * 8);
            break;
        case SFX_METEOR:
            ph += 2 * PI * (1400 - 1100 * k) / SR;
            lp += (w - lp) * 0.2f;
            s = (sinf(ph) * 0.4f + lp * 0.8f) * k;
            break;
        case SFX_ICE:
            ph += 2 * PI * 1900 / SR;
            ph2 += 2 * PI * 2530 / SR;
            s = (sinf(ph) + sinf(ph2) * 0.7f) * expf(-t * 7) + w * 0.4f * expf(-t * 30);
            break;
        case SFX_THUNDER:
            lp += (w - lp) * 0.05f;
            lp2 += (lp - lp2) * 0.3f;
            s = w * expf(-t * 40) * 1.5f + lp2 * 4 * env(t, 0.03f, 2.5f);
            break;
        case SFX_BACKWASH:
            lp += (w - lp) * (0.02f + 0.2f * sinf(PI * k));
            s = lp * 2 * sinf(PI * k);
            break;
        case SFX_SURGE: {
            float t2 = t - 0.36f, d1, d2 = 0, ck = 0;
            ph += 2 * PI * (46 + 74 * expf(-t * 20)) / SR;
            d1 = sinf(ph) * expf(-t * 5.f) * fminf(1, t * 500);
            if (t2 > 0) {
                ph2 += 2 * PI * (43 + 70 * expf(-t2 * 20)) / SR;
                d2 = sinf(ph2) * expf(-t2 * 4.f) * fminf(1, t2 * 500) * 0.95f;
                if (t2 < 0.015f) ck += w * (1 - t2 / 0.015f) * 0.8f;
            }
            if (t < 0.015f) ck += w * (1 - t / 0.015f);
            float cut = 0.015f + 0.22f * fminf(1, t / 1.05f);
            lp += (w - lp) * cut;
            lp2 += (lp - lp2) * cut;
            float sw = t < 1.05f ? t / 1.05f : expf(-(t - 1.05f) * 5.f);
            s = tanhf((d1 + d2) * 1.6f) * 0.85f + ck * 0.3f + (lp - lp2 * 0.6f) * sw * sw * 1.5f;
            break;
        }
        case SFX_WIN: {
            static const float NT[4] = {523, 659, 784, 1047};
            int q = (int)(k * 4);
            if (q > 3) q = 3;
            ph += 2 * PI * NT[q] / SR;
            s = ((sinf(ph) > 0 ? 1.f : -1.f) * 0.35f + sinf(ph) * 0.5f) * expf(-fmodf(t, dur / 4) * 6);
            break;
        }
        case SFX_LOSE: {
            static const float NT[3] = {392, 311, 262};
            int q = (int)(k * 3);
            if (q > 2) q = 2;
            ph += 2 * PI * NT[q] / SR;
            s = ((sinf(ph) > 0 ? 1.f : -1.f) * 0.3f + sinf(ph) * 0.5f) * expf(-fmodf(t, dur / 3) * 4);
            break;
        }
        case SFX_CLICK:
            ph += 2 * PI * 1800 / SR;
            s = sinf(ph) * expf(-t * 220);
            break;
        case SFX_BUY:
            ph += 2 * PI * (k < 0.4f ? 880 : 1320) / SR;
            s = sinf(ph) * expf(-fmodf(t, dur * 0.4f) * 12);
            break;
        case SFX_DENY:
            ph += 2 * PI * 110 / SR;
            s = (sinf(ph) > 0 ? 1 : -1) * 0.5f * expf(-t * 14);
            break;
        case SFX_CAMP:
            lp += (w - lp) * 0.15f;
            ph += 2 * PI * 660 / SR;
            s = lp * 1.5f * expf(-t * 10) + sinf(ph) * 0.25f * expf(-t * 20);
            break;
        case SFX_CRUMBLE:
            lp += (w - lp) * 0.3f;
            s = lp * (an() > 0.9f ? 2.f : 0.6f) * expf(-t * 9);
            break;
        case SFX_HOVER:
            ph += 2 * PI * 2400 / SR;
            s = sinf(ph) * expf(-t * 300);
            break;
        case SFX_RELOAD: {
            float t2 = t - 0.085f;
            lp += (w - lp) * 0.55f;
            ph += 2 * PI * 170 / SR;
            s = (lp * 1.4f + sinf(ph) * 0.5f) * expf(-t * 90);
            if (t2 > 0) s += (w * 0.9f + sinf(ph * 1.9f) * 0.4f) * expf(-t2 * 70);
            break;
        }
        case SFX_SPLASH: {
            lp += (w - lp) * (0.45f - 0.3f * k);
            lp2 += (lp - lp2) * 0.5f;
            s = (lp2 * 1.8f + w * 0.25f * expf(-t * 40)) * env(t, 0.004f, 9) * (1 + (an() > 0.96f ? 1.5f : 0));
            break;
        }
        case SFX_STEAM: {
            hp = w - prev; prev = w;
            lp += (hp - lp) * 0.6f;
            s = lp * 1.6f * env(t, 0.02f, 3.5f) * (0.7f + 0.3f * sinf(t * 90.f));
            break;
        }
        case SFX_FROST: {
            hp = w - prev; prev = w;
            lp += (hp - lp) * 0.8f;
            ph += 2 * PI * (2900.f + 700.f * sinf(t * 17.f)) / SR;
            lp2 += ((an() > 0.992f ? 1.f : 0.f) - lp2) * 0.05f;
            s = (lp * 0.9f + sinf(ph) * lp2 * 0.6f) * env(t, 0.04f, 4.f);
            break;
        }
        case SFX_SEEDGUN: {
            lp += (w - lp) * 0.2f;
            ph += 2 * PI * (160.f * expf(-t * 22.f) + 60.f) / SR;
            hp = w - prev; prev = w;
            s = (lp * 0.8f + sinf(ph) * 0.9f) * expf(-t * 18.f) + hp * 0.25f * expf(-t * 60.f);
            break;
        }
        case SFX_POWER: {
            static const float NT[4] = {523.3f, 659.3f, 784.f, 1046.5f};
            int q = (int)(k * 4); if (q > 3) q = 3;
            float lt = t - q * dur / 4;
            ph += 2 * PI * NT[q] / SR;
            ph2 += 2 * PI * NT[q] * 2.01f / SR;
            s = (sinf(ph) * 0.7f + sinf(ph2) * 0.25f) * expf(-lt * 9) * (q == 3 ? 1.2f : 0.9f) + w * 0.05f * (1 - k);
            break;
        }
        }
        b[i] = s;
    }
    for (int v = 0; v < VOICES; v++) snd[id][v] = mk(b, n);
    free(b);
}

void sfx_init(void) {
    InitAudioDevice();
    audioOK = IsAudioDeviceReady();
    if (!audioOK) return;
    static const float D[SFX_COUNT] = {0.07f, 0.28f, 0.14f, 0.24f, 0.22f, 0.7f, 0.5f, 0.8f, 0.14f, 0.12f, 0.12f, 0.7f, 0.8f, 0.5f, 1.3f, 1.3f, 1.7f, 1.1f, 1.1f, 0.04f, 0.32f, 0.16f, 0.35f, 0.4f, 0.03f, 0.2f, 0.5f, 0.35f, 0.7f, 0.32f, 0.25f};
    static const float V[SFX_COUNT] = {0.22f, 0.28f, 0.3f, 0.35f, 0.45f, 0.55f, 0.25f, 0.45f, 0.45f, 0.35f, 0.4f, 0.6f, 0.4f, 0.4f, 0.65f, 0.5f, 0.62f, 0.45f, 0.45f, 0.3f, 0.4f, 0.35f, 0.32f, 0.4f, 0.1f, 0.3f, 0.32f, 0.26f, 0.3f, 0.18f, 0.36f};
    static const float GP[SFX_COUNT] = {0.05f, 0.18f, 0.06f, 0.07f, 0.1f, 0.09f, 0.4f, 0.3f, 0.05f, 0.05f, 0.05f, 0.2f, 0.1f, 0.1f, 0.2f, 0.2f, 0.5f, 0.5f, 0.5f, 0.03f, 0.05f, 0.1f, 0.4f, 0.12f, 0.05f, 0.09f, 0.1f, 0.12f, 0.25f, 0.2f, 0.12f};
    for (int i = 0; i < SFX_COUNT; i++) {
        sndVol[i] = V[i];
        sndGap[i] = GP[i];
        gen(i, D[i], i);
    }
    SetAudioStreamBufferSizeDefault(2048);
    amb = LoadAudioStream(SR, 16, 1);
    SetAudioStreamCallback(amb, ambCb);
    PlayAudioStream(amb);
}

void sfx_play(int id) {
    if (!audioOK || id < 0 || id >= SFX_COUNT) return;
    if (g_sfxMute && id != SFX_CLICK && id != SFX_DENY && id != SFX_HOVER) return;
    double t = GetTime();
    if (t - lastPlay[id] < sndGap[id]) return;
    lastPlay[id] = t;
    Sound s = snd[id][sndNext[id]];
    sndNext[id] = (sndNext[id] + 1) % VOICES;
    SetSoundVolume(s, sndVol[id] * SV.volSfx * SV.volMaster);
    SetSoundPitch(s, 0.94f + 0.12f * (float)GetRandomValue(0, 100) / 100.f);
    PlaySound(s);
}

void audio_frame(float wet, float fan, float frost) {
    if (!audioOK) return;
    ambTarget = clampf(wet, 0, 1) * SV.volAmb * SV.volMaster * 0.55f;
    fanTarget = clampf(fan, 0, 1) * SV.volSfx * SV.volMaster * 0.13f;
    frostTarget = clampf(frost, 0, 1) * SV.volSfx * SV.volMaster * 0.16f;
}

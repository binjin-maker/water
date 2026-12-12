#include "raylib.h"
#include "game.h"

#ifdef _WIN32
#define FL_RSEC ".section .rdata,\"dr\"\n"
#else
#define FL_RSEC ".section .rodata\n"
#endif
#define INCBIN(sym, file)                                                                                         \
    __asm__(FL_RSEC ".balign 16\n.globl " #sym "\n" #sym ":\n.incbin \"" file "\"\n.globl " #sym "_end\n" #sym \
            "_end:\n.byte 0\n.text\n");                                                                            \
    extern const unsigned char sym[], sym##_end[];

INCBIN(mu_menu, "res/music/menu.ogg")
INCBIN(mu_r1c, "res/music/r1c.ogg")
INCBIN(mu_r1f, "res/music/r1f.ogg")
INCBIN(mu_r3c, "res/music/r3c.ogg")
INCBIN(mu_r3f, "res/music/r3f.ogg")
INCBIN(mu_r4c, "res/music/r4c.ogg")
INCBIN(mu_r4f, "res/music/r4f.ogg")
INCBIN(mu_clc, "res/music/clc.ogg")
INCBIN(mu_clf, "res/music/clf.ogg")
INCBIN(mu_test, "res/music/test.ogg")
INCBIN(mu_spell, "res/music/spell.ogg")
INCBIN(mu_pop, "res/music/pop.ogg")
INCBIN(mu_dance, "res/music/dance.ogg")
INCBIN(mu_win, "res/music/win.ogg")
INCBIN(mu_lose, "res/music/lose.ogg")

enum { M_MENU, M_PAIR, M_SINGLE = M_PAIR + 8, M_WIN = M_SINGLE + 4, M_LOSE, M_COUNT };
enum { NPAIR = 4, NSONG = 8 };
static const unsigned char *const MDATA[M_COUNT] = {mu_menu, mu_r1c, mu_r1f, mu_r3c, mu_r3f, mu_r4c, mu_r4f, mu_clc, mu_clf,
                                                    mu_test, mu_spell, mu_pop, mu_dance, mu_win, mu_lose};
static const unsigned char *const MEND[M_COUNT] = {mu_menu_end, mu_r1c_end, mu_r1f_end, mu_r3c_end, mu_r3f_end, mu_r4c_end, mu_r4f_end, mu_clc_end, mu_clf_end,
                                                   mu_test_end, mu_spell_end, mu_pop_end, mu_dance_end, mu_win_end, mu_lose_end};
static const int LEVEL_SONG[18] = {0, 1, 2, 3, 6, 7, 4, 5, 1, 2, 0, 3, 4, 6, 2, 7, 3, 5};

static Music mus[M_COUNT];
static int ok[M_COUNT], live[M_COUNT], musOK;
static float vol[M_COUNT];
static int song = -1, sting = -1;

static volatile float lpTarget = 1.f;
static float lpCur = 1.f, lpS[3][2];
static void lp_proc(void *buf, unsigned int frames) {
    float *b = (float *)buf, a = lpTarget;
    for (unsigned int i = 0; i < frames; i++) {
        lpCur += (a - lpCur) * 0.0004f;
        for (int c = 0; c < 2; c++) {
            float x = b[2 * i + c];
            lpS[0][c] += (x - lpS[0][c]) * lpCur;
            lpS[1][c] += (lpS[0][c] - lpS[1][c]) * lpCur;
            lpS[2][c] += (lpS[1][c] - lpS[2][c]) * lpCur;
            b[2 * i + c] = lpS[2][c];
        }
    }
}

void music_init(void) {
    if (!IsAudioDeviceReady()) return;
    SetAudioStreamBufferSizeDefault(8192);
    for (int i = 0; i < M_COUNT; i++) {
        mus[i] = LoadMusicStreamFromMemory(".ogg", MDATA[i], (int)(MEND[i] - MDATA[i]));
        ok[i] = IsMusicValid(mus[i]);
        if (!ok[i]) continue;
        mus[i].looping = i < M_WIN;
        if (i >= M_SINGLE && i < M_WIN) AttachAudioStreamProcessor(mus[i].stream, lp_proc);
    }
    SetAudioStreamBufferSizeDefault(2048);
    musOK = 1;
}

static void stop(int i) {
    if (ok[i] && live[i]) StopMusicStream(mus[i]);
    live[i] = 0;
}

static int song_first(int s) { return s < NPAIR ? M_PAIR + s * 2 : M_SINGLE + (s - NPAIR); }
static int song_count(int s) { return s < NPAIR ? 2 : 1; }
static int song_of(int i) {
    if (i >= M_PAIR && i < M_SINGLE) return (i - M_PAIR) / 2;
    if (i >= M_SINGLE && i < M_WIN) return NPAIR + i - M_SINGLE;
    return -1;
}

void music_level(int level) {
    if (!musOK) return;
    for (int i = M_PAIR; i < M_WIN; i++) { stop(i); vol[i] = 0; }
    song = LEVEL_SONG[level % 18] % NSONG;
    for (int k = 0; k < song_count(song); k++) {
        int i = song_first(song) + k;
        if (!ok[i]) continue;
        SetMusicVolume(mus[i], 0);
        PlayMusicStream(mus[i]);
        live[i] = 1;
    }
    stop(M_WIN); stop(M_LOSE);
    sting = -1;
}

void music_stinger(int win) {
    if (!musOK) return;
    int i = win ? M_WIN : M_LOSE;
    if (!ok[i]) return;
    stop(M_WIN); stop(M_LOSE);
    vol[i] = 1;
    PlayMusicStream(mus[i]);
    live[i] = 1;
    sting = i;
}

void music_frame(float dt, int mode, float inten, float duck) {
    if (!musOK) return;
    float tgt[M_COUNT] = {0};
    int stingOn = sting >= 0 && live[sting] && IsMusicStreamPlaying(mus[sting]);
    static float ia;
    float a0 = clampf(inten, 0, 1);
    ia += a0 > ia ? fminf(a0 - ia, 0.7f * dt) : fmaxf(a0 - ia, -0.35f * dt);
    float a = ia;
    if (mode == 0) tgt[M_MENU] = 1;
    else if (song >= 0) {
        int f = song_first(song);
        if (song < NPAIR) {
            if (mode == 1) { tgt[f] = cosf(a * 1.5707963f); tgt[f + 1] = sinf(a * 1.5707963f); }
            else if (!stingOn) tgt[f] = 0.35f;
        } else {
            if (mode == 1) tgt[f] = 0.85f + 0.15f * a;
            else if (!stingOn) tgt[f] = 0.35f;
            lpTarget = mode == 1 ? 0.05f * powf(20.f, a) : 0.05f;
        }
    }
    float g = SV.volMaster * SV.volMusic * duck * 0.8f;
    for (int i = 0; i < M_COUNT; i++) {
        if (!ok[i]) continue;
        if (i >= M_WIN) {
            if (!live[i]) continue;
            if (!IsMusicStreamPlaying(mus[i])) { stop(i); continue; }
            SetMusicVolume(mus[i], g);
            UpdateMusicStream(mus[i]);
            continue;
        }
        float sp = i == M_MENU ? (tgt[i] > vol[i] ? 0.45f : 0.9f) : (mode == 1 ? 0.5f : 0.8f);
        float d = tgt[i] - vol[i];
        vol[i] += d > 0 ? fminf(d, sp * dt) : fmaxf(d, -sp * dt);
        int songLive = song_of(i) >= 0 && song_of(i) == song && mode != 0;
        if (vol[i] <= 0.0005f && tgt[i] <= 0 && !songLive) {
            if (live[i]) {
                if (i == M_MENU) PauseMusicStream(mus[i]);
                else StopMusicStream(mus[i]);
                live[i] = i == M_MENU ? 2 : 0;
            }
            vol[i] = 0;
            continue;
        }
        if (live[i] != 1) {
            if (live[i] == 2) ResumeMusicStream(mus[i]);
            else PlayMusicStream(mus[i]);
            live[i] = 1;
        }
        SetMusicVolume(mus[i], vol[i] * g);
        UpdateMusicStream(mus[i]);
    }
}

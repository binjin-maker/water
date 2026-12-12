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
INCBIN(mu_win, "res/music/win.ogg")
INCBIN(mu_lose, "res/music/lose.ogg")

enum { M_MENU, M_PAIR, M_WIN = M_PAIR + 8, M_LOSE, M_COUNT };
static const unsigned char *const MDATA[M_COUNT] = {mu_menu, mu_r1c, mu_r1f, mu_r3c, mu_r3f, mu_r4c, mu_r4f, mu_clc, mu_clf, mu_win, mu_lose};
static const unsigned char *const MEND[M_COUNT] = {mu_menu_end, mu_r1c_end, mu_r1f_end, mu_r3c_end, mu_r3f_end, mu_r4c_end, mu_r4f_end, mu_clc_end, mu_clf_end, mu_win_end, mu_lose_end};

static Music mus[M_COUNT];
static int ok[M_COUNT], live[M_COUNT], musOK;
static float vol[M_COUNT];
static int pairCur = -1, sting = -1;

void music_init(void) {
    if (!IsAudioDeviceReady()) return;
    SetAudioStreamBufferSizeDefault(8192);
    for (int i = 0; i < M_COUNT; i++) {
        mus[i] = LoadMusicStreamFromMemory(".ogg", MDATA[i], (int)(MEND[i] - MDATA[i]));
        ok[i] = IsMusicValid(mus[i]);
        if (ok[i]) mus[i].looping = i < M_WIN;
    }
    SetAudioStreamBufferSizeDefault(2048);
    musOK = 1;
}

static void stop(int i) {
    if (ok[i] && live[i]) StopMusicStream(mus[i]);
    live[i] = 0;
}

void music_level(int pair) {
    if (!musOK) return;
    for (int k = 0; k < 8; k++) { stop(M_PAIR + k); vol[M_PAIR + k] = 0; }
    pairCur = pair & 3;
    for (int k = 0; k < 2; k++) {
        int i = M_PAIR + pairCur * 2 + k;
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
    if (mode == 0) tgt[M_MENU] = 1;
    else if (pairCur >= 0) {
        float a = clampf(inten, 0, 1) * 1.5707963f;
        if (mode == 1) { tgt[M_PAIR + pairCur * 2] = cosf(a); tgt[M_PAIR + pairCur * 2 + 1] = sinf(a); }
        else if (!stingOn) tgt[M_PAIR + pairCur * 2] = 0.35f;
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
        int pairLive = i >= M_PAIR && i < M_WIN && (i - M_PAIR) / 2 == pairCur && mode != 0;
        if (vol[i] <= 0.0005f && tgt[i] <= 0 && !pairLive) {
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

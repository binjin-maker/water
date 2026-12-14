#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UPD_RAW "https://raw.githubusercontent.com/binjin-maker/water/main/"
#define UPD_ASSET "FloodlineTD.ex_"
#define UPD_MAC_VER "macversion.txt"
#define UPD_MAC_ASSET "FloodlineMac.bin"

enum { U_IDLE, U_CHECKING, U_UPTODATE, U_DOWNLOADING, U_READY, U_FAILED, U_OFFLINE, U_MANUAL };
static volatile int ustate = U_IDLE;
static char remoteVer[32];
const char *upd_local_version(void);

static int vparse(const char *s, int *a, int *b, int *c) {
    *a = *b = *c = 0;
    return sscanf(s, "%d.%d.%d", a, b, c) >= 1;
}
static int vcmp(const char *x, const char *y) {
    int a1, b1, c1, a2, b2, c2;
    vparse(x, &a1, &b1, &c1);
    vparse(y, &a2, &b2, &c2);
    if (a1 != a2) return a1 < a2 ? -1 : 1;
    if (b1 != b2) return b1 < b2 ? -1 : 1;
    if (c1 != c2) return c1 < c2 ? -1 : 1;
    return 0;
}

int upd_state(void) { return ustate; }
const char *upd_remote(void) { return remoteVer; }

static int find_mark(const char *d, size_t n, char *ver, int vn) {
    const char *key = "FLVERSION:";
    size_t kl = strlen(key);
    for (size_t i = 0; i + kl + 8 < n; i++) {
        if (d[i] == 'F' && !memcmp(d + i, key, kl) && d[i + kl] >= '0' && d[i + kl] <= '9') {
            int k = 0;
            const char *p = d + i + kl;
            while (k < vn - 1 && p < d + n && *p != ':') ver[k++] = *p++;
            ver[k] = 0;
            return 1;
        }
    }
    return 0;
}

static int read_ver(const char *d, size_t n) {
    int k = 0;
    for (size_t i = 0; i < n && k < 31; i++)
        if ((d[i] >= '0' && d[i] <= '9') || d[i] == '.') remoteVer[k++] = d[i];
    remoteVer[k] = 0;
    return k;
}

#ifdef _WIN32
#include <windows.h>
#include <wininet.h>

static WCHAR exePath[MAX_PATH], newPath[MAX_PATH + 8], oldPath[MAX_PATH + 8], tmpPath[MAX_PATH + 8];

static int http_get(const char *url, char **out, DWORD *outLen) {
    *out = NULL;
    *outLen = 0;
    HINTERNET hi = InternetOpenA("Floodline-Updater", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hi) return 0;
    DWORD to = 12000;
    InternetSetOptionA(hi, INTERNET_OPTION_CONNECT_TIMEOUT, &to, sizeof to);
    to = 30000;
    InternetSetOptionA(hi, INTERNET_OPTION_RECEIVE_TIMEOUT, &to, sizeof to);
    HINTERNET hu = InternetOpenUrlA(hi, url, "Cache-Control: no-cache\r\nPragma: no-cache\r\n", (DWORD)-1,
                                    INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_PRAGMA_NOCACHE | INTERNET_FLAG_NO_UI, 0);
    if (!hu) { InternetCloseHandle(hi); return 0; }
    DWORD code = 0, sz = sizeof code;
    if (!HttpQueryInfoA(hu, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &sz, NULL) || code != 200) {
        InternetCloseHandle(hu);
        InternetCloseHandle(hi);
        return 0;
    }
    DWORD cap = 1 << 16, len = 0;
    char *buf = malloc(cap);
    for (;;) {
        if (len + 65536 > cap) { cap *= 2; buf = realloc(buf, cap); }
        DWORD got = 0;
        if (!InternetReadFile(hu, buf + len, 65536, &got)) { free(buf); buf = NULL; break; }
        if (!got) break;
        len += got;
    }
    InternetCloseHandle(hu);
    InternetCloseHandle(hi);
    if (!buf) return 0;
    *out = buf;
    *outLen = len;
    return 1;
}

static DWORD WINAPI upd_thread(LPVOID arg) {
    (void)arg;
    ustate = U_CHECKING;
    char url[600];
    snprintf(url, sizeof url, "%sversion.txt?t=%lu", UPD_RAW, (unsigned long)GetTickCount());
    char *d = NULL;
    DWORD n = 0;
    if (!http_get(url, &d, &n) || n == 0 || n > 64) { free(d); ustate = U_OFFLINE; return 0; }
    int k = read_ver(d, n);
    free(d);
    if (!k || vcmp(remoteVer, upd_local_version()) <= 0) { ustate = U_UPTODATE; return 0; }
    ustate = U_DOWNLOADING;
    snprintf(url, sizeof url, "%s%s?t=%lu", UPD_RAW, UPD_ASSET, (unsigned long)GetTickCount());
    if (!http_get(url, &d, &n) || n < 200000 || d[0] != 'M' || d[1] != 'Z') { free(d); ustate = U_FAILED; return 0; }
    char mv[32];
    if (!find_mark(d, n, mv, sizeof mv) || vcmp(mv, remoteVer) != 0) { free(d); ustate = U_FAILED; return 0; }
    HANDLE f = CreateFileW(tmpPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { free(d); ustate = U_FAILED; return 0; }
    DWORD wr = 0;
    BOOL ok = WriteFile(f, d, n, &wr, NULL) && wr == n;
    CloseHandle(f);
    free(d);
    if (!ok || !MoveFileExW(tmpPath, newPath, MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmpPath); ustate = U_FAILED; return 0; }
    ustate = U_READY;
    return 0;
}

static int apply_and_relaunch(void) {
    if (GetFileAttributesW(newPath) == INVALID_FILE_ATTRIBUTES) return 0;
    DeleteFileW(oldPath);
    if (!MoveFileExW(exePath, oldPath, MOVEFILE_REPLACE_EXISTING)) return 0;
    if (!MoveFileExW(newPath, exePath, MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(oldPath, exePath, MOVEFILE_REPLACE_EXISTING);
        return 0;
    }
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    if (CreateProcessW(exePath, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        ExitProcess(0);
    }
    return 1;
}

void upd_boot(void) {
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    wcscpy(newPath, exePath); wcscat(newPath, L".new");
    wcscpy(oldPath, exePath); wcscat(oldPath, L".old");
    wcscpy(tmpPath, exePath); wcscat(tmpPath, L".dl");
    DeleteFileW(oldPath);
    DeleteFileW(tmpPath);
    apply_and_relaunch();
}

void upd_start(void) {
    HANDLE h = CreateThread(NULL, 0, upd_thread, NULL, 0, NULL);
    if (h) CloseHandle(h);
    else ustate = U_FAILED;
}

void upd_restart(void) {
    if (ustate == U_READY) apply_and_relaunch();
}
#elif defined(__APPLE__)
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdint.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
static char exePath[PATH_MAX], newPath[PATH_MAX + 8], oldPath[PATH_MAX + 8], tmpPath[PATH_MAX + 8];

static int http_get(const char *url, char **out, size_t *outLen) {
    *out = NULL;
    *outLen = 0;
    char cmd[900];
    snprintf(cmd, sizeof cmd, "/usr/bin/curl -fsSL --connect-timeout 12 --max-time 300 -H 'Cache-Control: no-cache' '%s' 2>/dev/null", url);
    FILE *p = popen(cmd, "r");
    if (!p) return 0;
    size_t cap = 1 << 16, len = 0;
    char *buf = malloc(cap);
    for (;;) {
        if (len + 65536 > cap) { cap *= 2; buf = realloc(buf, cap); }
        size_t got = fread(buf + len, 1, 65536, p);
        if (!got) break;
        len += got;
    }
    if (pclose(p) != 0) { free(buf); return 0; }
    *out = buf;
    *outLen = len;
    return 1;
}

static int macho(const unsigned char *d, size_t n) {
    if (n < 4) return 0;
    return (d[0] == 0xCA && d[1] == 0xFE && d[2] == 0xBA && d[3] == 0xBE) || (d[0] == 0xCF && d[1] == 0xFA && d[2] == 0xED && d[3] == 0xFE);
}

static int dir_writable(void) {
    if (!exePath[0] || strstr(exePath, "/AppTranslocation/")) return 0;
    char dir[PATH_MAX];
    snprintf(dir, sizeof dir, "%s", exePath);
    char *s = strrchr(dir, '/');
    if (!s) return 0;
    *s = 0;
    return access(dir, W_OK) == 0;
}

static void *upd_thread(void *arg) {
    (void)arg;
    ustate = U_CHECKING;
    char url[600];
    snprintf(url, sizeof url, "%s%s?t=%ld", UPD_RAW, UPD_MAC_VER, (long)time(NULL));
    char *d = NULL;
    size_t n = 0;
    if (!http_get(url, &d, &n) || n == 0 || n > 64) { free(d); ustate = U_OFFLINE; return 0; }
    int k = read_ver(d, n);
    free(d);
    if (!k || vcmp(remoteVer, upd_local_version()) <= 0) { ustate = U_UPTODATE; return 0; }
    if (!dir_writable()) { ustate = U_MANUAL; return 0; }
    ustate = U_DOWNLOADING;
    snprintf(url, sizeof url, "%s%s?t=%ld", UPD_RAW, UPD_MAC_ASSET, (long)time(NULL));
    if (!http_get(url, &d, &n) || n < 200000 || !macho((const unsigned char *)d, n)) { free(d); ustate = U_FAILED; return 0; }
    char mv[32];
    if (!find_mark(d, n, mv, sizeof mv) || vcmp(mv, remoteVer) != 0) { free(d); ustate = U_FAILED; return 0; }
    FILE *f = fopen(tmpPath, "wb");
    if (!f) { free(d); ustate = U_MANUAL; return 0; }
    int ok = fwrite(d, 1, n, f) == n;
    ok = (fclose(f) == 0) && ok;
    free(d);
    if (!ok || chmod(tmpPath, 0755) != 0 || rename(tmpPath, newPath) != 0) { unlink(tmpPath); ustate = U_MANUAL; return 0; }
    ustate = U_READY;
    return 0;
}

static int apply_and_relaunch(void) {
    struct stat st;
    if (!exePath[0] || stat(newPath, &st) != 0) return 0;
    unlink(oldPath);
    if (rename(exePath, oldPath) != 0) return 0;
    if (rename(newPath, exePath) != 0) {
        rename(oldPath, exePath);
        return 0;
    }
    chmod(exePath, 0755);
    char app[PATH_MAX];
    snprintf(app, sizeof app, "%s", exePath);
    char *c = strstr(app, ".app/Contents/MacOS/");
    pid_t pid;
    if (c) {
        c[4] = 0;
        char *xv[] = {"/usr/bin/xattr", "-dr", "com.apple.quarantine", app, NULL};
        if (posix_spawn(&pid, "/usr/bin/xattr", NULL, NULL, xv, environ) == 0) {
            int st;
            waitpid(pid, &st, 0);
        }
        char *av[] = {"/usr/bin/open", "-n", app, NULL};
        if (posix_spawn(&pid, "/usr/bin/open", NULL, NULL, av, environ) == 0) exit(0);
    } else {
        char *av[] = {exePath, NULL};
        execv(exePath, av);
    }
    return 1;
}

void upd_boot(void) {
    char raw[PATH_MAX];
    uint32_t sz = sizeof raw;
    if (_NSGetExecutablePath(raw, &sz) != 0 || !realpath(raw, exePath)) { exePath[0] = 0; return; }
    snprintf(newPath, sizeof newPath, "%s.new", exePath);
    snprintf(oldPath, sizeof oldPath, "%s.old", exePath);
    snprintf(tmpPath, sizeof tmpPath, "%s.dl", exePath);
    unlink(oldPath);
    unlink(tmpPath);
    apply_and_relaunch();
}

void upd_start(void) {
    pthread_t t;
    if (pthread_create(&t, NULL, upd_thread, NULL) == 0) pthread_detach(t);
    else ustate = U_FAILED;
}

void upd_restart(void) {
    if (ustate == U_READY) apply_and_relaunch();
}
#else
void upd_boot(void) {}
void upd_start(void) { ustate = U_UPTODATE; snprintf(remoteVer, sizeof remoteVer, "%s", upd_local_version()); }
void upd_restart(void) {}
#endif

#include <stdint.h>
#include <stdlib.h>

typedef void (*ParFn)(int tid, int nth, void *arg);
static ParFn jobfn;
static void *jobarg;
static int NT = 1;

#ifdef _WIN32
#include <windows.h>
static HANDLE go[16], done[16];
static DWORD WINAPI worker(LPVOID p) {
    int id = (int)(intptr_t)p;
    for (;;) {
        WaitForSingleObject(go[id], INFINITE);
        jobfn(id, NT, jobarg);
        SetEvent(done[id]);
    }
    return 0;
}
void par_init(void) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int n = (int)si.dwNumberOfProcessors - 1;
    if (n < 1) n = 1;
    if (n > 8) n = 8;
    NT = n;
    for (int i = 1; i < NT; i++) {
        go[i] = CreateEventA(NULL, FALSE, FALSE, NULL);
        done[i] = CreateEventA(NULL, FALSE, FALSE, NULL);
        HANDLE h = CreateThread(NULL, 0, worker, (LPVOID)(intptr_t)i, 0, NULL);
        if (h) CloseHandle(h);
    }
}
void par_run(ParFn fn, void *arg) {
    jobfn = fn;
    jobarg = arg;
    for (int i = 1; i < NT; i++) SetEvent(go[i]);
    fn(0, NT, arg);
    if (NT > 1) WaitForMultipleObjects((DWORD)(NT - 1), &done[1], TRUE, INFINITE);
}
#else
#include <pthread.h>
#include <unistd.h>
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER, cvd = PTHREAD_COND_INITIALIZER;
static int gen, pending;
static void *worker(void *p) {
    int id = (int)(intptr_t)p, my = 0;
    for (;;) {
        pthread_mutex_lock(&mu);
        while (gen == my) pthread_cond_wait(&cv, &mu);
        my = gen;
        pthread_mutex_unlock(&mu);
        jobfn(id, NT, jobarg);
        pthread_mutex_lock(&mu);
        if (--pending == 0) pthread_cond_signal(&cvd);
        pthread_mutex_unlock(&mu);
    }
    return 0;
}
void par_init(void) {
    long n = sysconf(_SC_NPROCESSORS_ONLN) - 1;
    const char *e = getenv("FL_THREADS");
    if (e) n = atoi(e);
    if (n < 1) n = 1;
    if (n > 8) n = 8;
    NT = (int)n;
    for (int i = 1; i < NT; i++) {
        pthread_t t;
        pthread_create(&t, 0, worker, (void *)(intptr_t)i);
        pthread_detach(t);
    }
}
void par_run(ParFn fn, void *arg) {
    pthread_mutex_lock(&mu);
    jobfn = fn;
    jobarg = arg;
    pending = NT - 1;
    gen++;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mu);
    fn(0, NT, arg);
    pthread_mutex_lock(&mu);
    while (pending) pthread_cond_wait(&cvd, &mu);
    pthread_mutex_unlock(&mu);
}
#endif
int par_threads(void) { return NT; }

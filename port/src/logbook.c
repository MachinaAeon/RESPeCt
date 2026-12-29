/* resurv.log, what a report needs that no one thinks to write in it: the PC,
 * the settings that aren't the default, the rooms as they're entered, where
 * the player stood when F12 was pressed, a crash's and a freeze's place in
 * the program, and the last lines of a run that didn't end properly (the log
 * is a new one every start, and the player has started again by the time
 * they send it). */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <sys/utsname.h>
#include <unistd.h>
#endif
#include "rt.h"
#include "config.h"
#include "logbook.h"

#ifndef RESPECT_VERSION
#define RESPECT_VERSION "dev"
#endif
extern uint32_t g_poll_pc;
void rt_set_log(FILE *f);

/* ------------------------------------------------------------ the player's name
 * The log is posted in public, and its paths have the PC's user name in
 * them: the home folder is written as ~. */
static char home[512];
static size_t home_n;
static void find_home(void) {
#ifdef _WIN32
    const char *h = getenv("USERPROFILE");
#else
    const char *h = getenv("HOME");
#endif
    if (!h || strlen(h) < 4 || strlen(h) >= sizeof home) return;   /* ("/", or none) */
    strcpy(home, h);
    home_n = strlen(home);
    while (home_n > 1 && (home[home_n - 1] == '/' || home[home_n - 1] == '\\')) home[--home_n] = 0;
}
static int same_text(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char x = a[i], y = b[i];
#ifdef _WIN32
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x == '/') x = '\\';
        if (y == '/') y = '\\';
#endif
        if (x != y || !x) return 0;
    }
    return 1;
}
#ifdef _WIN32
static char *strcasestr(const char *s, const char *w) {
    size_t n = strlen(w);
    for (; *s; s++) if (!_strnicmp(s, w, n)) return (char *)s;
    return NULL;
}
#endif
static char name[2][80];                         /* the achievements account's: as written in the settings, as shown */
void log_hide_name(int k, const char *s) { snprintf(name[k], sizeof name[k], "%s", s ? s : ""); }
void log_private(char *s) {
    for (int k = 0; k < 2; k++) {
        size_t n = strlen(name[k]);
        for (char *p = s; n >= 2 && (p = strcasestr(p, name[k])) != NULL;) {
            size_t rest = strlen(p + n);
            if ((p > s && isalnum((unsigned char)p[-1])) || isalnum((unsigned char)p[n])) { p++; continue; }   /* (a part of a word) */
            if ((size_t)(p - s) + 9 + rest + 1 > LOG_LINE) break;
            memmove(p + 9, p + n, rest + 1);
            memcpy(p, "(account)", 9);
            p += 9;
        }
    }
    for (char *p = s; home_n && *p; p++) {
        if (!same_text(p, home, home_n)) continue;
        char after = p[home_n];
        if (after && after != '/' && after != '\\' && after != '"' && after != ' ' && after != '\n') continue;   /* (another's: bob, bobby) */
        *p = '~';
        memmove(p + 1, p + home_n, strlen(p + home_n) + 1);
    }
    static const char *const homes[] = {"\\Users\\", "/Users/", "/home/", "\\home\\"};   /* (another account's, or by Wine's name) */
    for (size_t i = 0; i < sizeof homes / sizeof *homes; i++)
        for (char *p = s; (p = strcasestr(p, homes[i])) != NULL;) {
            p += strlen(homes[i]);
            size_t n = strcspn(p, "\\/\"");
            if (n < 1 || !strncmp(p, "Public", 6)) continue;
            *p = '~';
            memmove(p + 1, p + n, strlen(p + n) + 1);
        }
}

static void clock_text(char *out, size_t n, const char *how) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    if (!tm || !strftime(out, n, how, tm)) snprintf(out, n, "?");
}

/* ------------------------------------------------------------ opening it */
#define KEPT 60
#define LINE 400
#define STARTED "log: RESPeCt "
#define CLOSED "log: closed"

static int closed, went_wrong;
void log_went_wrong(void) { went_wrong = 1; }
void log_close(void) {
    if (closed || went_wrong) return;            /* (a crash's log isn't one that was closed) */
    closed = 1;
    char now[32];
    clock_text(now, sizeof now, "%H:%M:%S");
    rt_log(CLOSED " at %s", now);
}

static char (*kept)[LINE];
static int nkept;
static char kept_first[LINE];
static int read_last(const char *path) {         /* the last run's lines, if it didn't end properly */
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char s[2048];
    int ours = 0, clean = 0;
    kept = calloc(KEPT, sizeof *kept);
    while (kept && fgets(s, sizeof s, f)) {
        s[strcspn(s, "\r\n")] = 0;
        if (strstr(s, "]   | ")) continue;       /* (what it had of the one before) */
        if (!ours && strstr(s, STARTED)) { ours = 1; snprintf(kept_first, sizeof kept_first, "%.390s", s); }
        clean = strstr(s, CLOSED) != NULL;
        if (*s) snprintf(kept[nkept++ % KEPT], LINE, "%.390s", s);
    }
    fclose(f);
    return ours && !clean;
}

static void log_system(void);
void log_open(const char *path) {
    find_home();
    char old[1300];
    snprintf(old, sizeof old, "%s", path);
    char *dot = strrchr(old, '.');
    if (dot) snprintf(dot, sizeof old - (size_t)(dot - old), "-previous.log");
    int unclean = read_last(path);
    if (nkept) { remove(old); rename(path, old); }
    FILE *f = fopen(path, "w");
    rt_set_log(f ? f : stderr);
    char now[64];
    clock_text(now, sizeof now, "%Y-%m-%d %H:%M:%S");
#ifdef _WIN32
    rt_log(STARTED "%s for Windows, started %s", RESPECT_VERSION, now);
#else
    rt_log(STARTED "%s for Linux, started %s", RESPECT_VERSION, now);
#endif
    log_system();
    if (unclean) {
        rt_log("last run: it didn't end properly (a crash, closed by force, or the PC went off). Its last lines (all of it is in resurv-previous.log):");
        if (nkept > KEPT) rt_log("  | %s", kept_first);
        for (int i = nkept > KEPT ? nkept - KEPT : 0; i < nkept; i++) rt_log("  | %s", kept[i % KEPT]);
        rt_log("last run: that's all of it");
    }
    free(kept);
    kept = NULL;
    atexit(log_close);
}

/* ------------------------------------------------------------ the PC */
#ifdef _WIN32
static void log_system(void) {
    char cpu[128] = "?";
    DWORD n = sizeof cpu;
    RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", RRF_RT_REG_SZ, NULL, cpu, &n);
    for (size_t l = strlen(cpu); l && cpu[l - 1] == ' ';) cpu[--l] = 0;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    MEMORYSTATUSEX m = {.dwLength = sizeof m};
    GlobalMemoryStatusEx(&m);
    typedef LONG(WINAPI * Ver)(OSVERSIONINFOW *);
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    Ver ver = nt ? (Ver)(void *)GetProcAddress(nt, "RtlGetVersion") : NULL;
    OSVERSIONINFOW v = {.dwOSVersionInfoSize = sizeof v};
    if (ver) ver(&v);
    const char *(*wine)(void) = nt ? (const char *(*)(void))(void *)GetProcAddress(nt, "wine_get_version") : NULL;
    rt_log("system: Windows %s (%lu.%lu.%lu)%s%s; %s, %u threads; %llu GB of memory, %llu free",
           v.dwMajorVersion == 10 ? (v.dwBuildNumber >= 22000 ? "11" : "10") : "older", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber,
           wine ? ", Wine " : "", wine ? wine() : "", cpu, (unsigned)si.dwNumberOfProcessors,
           (unsigned long long)(m.ullTotalPhys + (1 << 29)) >> 30, (unsigned long long)m.ullAvailPhys >> 30);
}
#else
static void file_value(const char *path, const char *key, char *out, size_t n) {   /* "key<...>=/: value" */
    FILE *f = fopen(path, "r");
    char s[512];
    while (f && fgets(s, sizeof s, f)) {
        if (strncmp(s, key, strlen(key))) continue;
        char *p = s + strlen(key);
        p += strspn(p, " \t=:\"");
        p[strcspn(p, "\"\n")] = 0;
        snprintf(out, n, "%s", p);
        break;
    }
    if (f) fclose(f);
}
static void log_system(void) {
    char os[128] = "Linux", cpu[128] = "?", mem[64] = "0", avail[64] = "0";
    struct utsname u;
    file_value("/etc/os-release", "PRETTY_NAME", os, sizeof os);
    file_value("/proc/cpuinfo", "model name", cpu, sizeof cpu);
    file_value("/proc/meminfo", "MemTotal", mem, sizeof mem);
    file_value("/proc/meminfo", "MemAvailable", avail, sizeof avail);
    const char *ses = getenv("XDG_SESSION_TYPE"), *desk = getenv("XDG_CURRENT_DESKTOP");
    rt_log("system: %s (%s %s), %s, %s; %s, %ld threads; %ld GB of memory, %ld free", os, uname(&u) ? "" : u.sysname, uname(&u) ? "" : u.release,
           desk ? desk : "no desktop named", ses ? ses : "no session type", cpu, sysconf(_SC_NPROCESSORS_ONLN), (atol(mem) + (1 << 19)) >> 20, atol(avail) >> 20);
}
#endif

/* ------------------------------------------------------------ where the game is */
static uint32_t ram32(uint32_t a) {
    uint32_t v = 0, o = a & 0x7FFFFFu;
    if ((a >> 24) == 0x80 && o <= RAM_SIZE - 4) memcpy(&v, g_ram + o, 4);
    return v;
}
static int16_t ram16(uint32_t a) { return (int16_t)(ram32(a & ~3u) >> ((a & 2) * 8)); }
#define MODULE 0x8006C118u                       /* 6: playing */
#define STAGE  0x800B4BA0u
#define ROOM   0x800B3E20u
static int in_control(void) { return (ram32(0x80062DECu) & 0xFF) != 0; }

void log_spot(const char *why) {
    char now[32];
    clock_text(now, sizeof now, "%H:%M:%S");
    if (ram32(MODULE) != 6) { rt_log("%s: at %s, not in a room (the game's part %u)", why, now, ram32(MODULE)); return; }
    uint32_t en = ram32(0x800AB510u), n = ram32(0x800AF530u) & 0xFFFF;
    char types[128] = "";
    size_t at = 0;
    for (uint32_t i = 0; i < n && i < 16; i++) at += (size_t)snprintf(types + at, sizeof types - at, " %u", ram32((en + i * 0x8C4u + 0x315u) & ~3u) >> 8 & 0xFF);
    rt_log("%s: at %s, stage %u room %u (from %u), standing at %d, %d, %d, facing %d degrees (%d up or down); %s; enemies%s", why, now, ram32(STAGE), ram32(ROOM),
           ram32(0x800B3F08u), (int)ram32(0x800A85D8u), (int)ram32(0x800A85DCu), (int)ram32(0x800A85E0u), (ram16(0x800A8606u) & 0xFFF) * 360 / 4096,
           ram16(0x800A865Cu) * 360 / 4096, in_control() ? "the player's in control" : "not in the player's control", at ? types : " none");
}

/* Once a frame of the game's (not while the settings or the pause menu are
 * open). */
static volatile unsigned beats;
void log_beat(void) { beats++; }
void log_frame(void) {
    static uint32_t part = ~0u, stage, room;
    static unsigned lost, told;
    log_beat();
    uint32_t p = ram32(MODULE), s = ram32(STAGE), r = ram32(ROOM);
    if (p == 6 && (part != 6 || s != stage || r != room)) {
        if (in_control()) {                      /* (once it's in, not on the way) */
            log_spot("room");
            part = p; stage = s; room = r;
        }
    } else if (p != 6) part = p;
    /* The player stuck: a cutscene that never ends, a door that doesn't
     * open. (Long ones are said too: no harm.) */
    if (p != 6 || in_control()) {
        if (told) rt_log("stuck?: the player's in control again, %u s after", lost / 60);
        lost = told = 0;
    } else if (++lost >= 3600 * (told + 1) && told < 5) {
        told++;
        rt_log("stuck?: the player hasn't been in control for %u s (mode %u, event %08X %08X, last loop %08X)", lost / 60, ram32(0x800BB19Cu),
               ram32(0x800BBB58u), ram32(0x800BBB60u), g_poll_pc);
        log_spot("stuck?");
    }
}

/* ------------------------------------------------------------ where the program is
 * As places in the program's file: RESPeCt.map (kept for each release)
 * has the functions they're in. */
#define DEEP 14
#ifdef _WIN32
static uintptr_t text_lo, text_hi, exe_base;
static void find_text(void) {
    exe_base = (uintptr_t)GetModuleHandleA(NULL);
    const IMAGE_NT_HEADERS *nt = (const void *)(exe_base + (uintptr_t)((const IMAGE_DOS_HEADER *)exe_base)->e_lfanew);
    const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    text_lo = exe_base + s->VirtualAddress;
    text_hi = text_lo + s->Misc.VirtualSize;
}
static int after_call(uintptr_t a) {
    if (a < text_lo + 8 || a >= text_hi) return 0;
    const uint8_t *p = (const uint8_t *)a;
    return p[-5] == 0xE8 || (p[-2] == 0xFF && (p[-1] & 0x38) == 0x10) || (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10) || (p[-6] == 0xFF && (p[-5] & 0x38) == 0x10);
}
static size_t stack_copy(uintptr_t sp, uintptr_t *out, size_t max) {
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((void *)sp, &mi, sizeof mi) || mi.State != MEM_COMMIT || mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return 0;
    size_t n = ((uintptr_t)mi.BaseAddress + mi.RegionSize - sp) / sizeof *out;
    if (n > max) n = max;
    memcpy(out, (void *)sp, n * sizeof *out);
    return n;
}
static void place(uintptr_t a, char *out, size_t n) {
    HMODULE m = NULL;
    char name[MAX_PATH] = "?";
    if (a >= text_lo && a < text_hi) { snprintf(out, n, "exe+%llX", (unsigned long long)(a - exe_base)); return; }
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char *)a, &m) && m)
        GetModuleFileNameA(m, name, sizeof name);
    char *b = strrchr(name, '\\');
    snprintf(out, n, "%.60s+%llX", b ? b + 1 : name, (unsigned long long)(a - (uintptr_t)m));
}
static void log_calls(const char *what, uintptr_t pc, const uintptr_t *stack, size_t n) {
    char s[600], p[100];
    place(pc, p, sizeof p);
    int l = snprintf(s, sizeof s, "%s: in %s, called from", what, p);
    int k = 0;
    for (size_t i = 0; i < n && k < DEEP; i++)
        if (after_call(stack[i])) { l += snprintf(s + l, sizeof s - (size_t)l, " %llX", (unsigned long long)(stack[i] - exe_base)); k++; }
    rt_log("%s%s", s, k ? "" : " (not known)");
}

static uintptr_t deep[4096];
void log_crash(void *exception) {
    EXCEPTION_POINTERS *ep = exception;
    const EXCEPTION_RECORD *e = ep->ExceptionRecord;
    went_wrong = 1;
    find_text();
    if (e->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->NumberParameters >= 2)
        rt_log("crash: it %s %p", e->ExceptionInformation[0] == 1 ? "wrote to" : e->ExceptionInformation[0] == 8 ? "ran" : "read", (void *)e->ExceptionInformation[1]);
    size_t n = stack_copy((uintptr_t)ep->ContextRecord->Rsp, deep, sizeof deep / sizeof *deep);
    log_calls("crash", (uintptr_t)ep->ContextRecord->Rip, deep, n);
    log_spot("crash");
}

static HANDLE game_thread;
static HWND game_window;
static void look_at_game(const char *what) {
    CONTEXT c;
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (SuspendThread(game_thread) == (DWORD)-1) return;
    size_t n = 0;                                /* (nothing in here may take a lock: the thread could hold it) */
    int ok = GetThreadContext(game_thread, &c);
    if (ok) n = stack_copy((uintptr_t)c.Rsp, deep, sizeof deep / sizeof *deep);
    ResumeThread(game_thread);
    if (ok) log_calls(what, (uintptr_t)c.Rip, deep, n);
}
static int waits_for_player(void) { return game_window && !IsHungAppWindow(game_window); }   /* (a message box, the window being dragged) */
static double secs(void) { return (double)GetTickCount64() / 1000; }
static void nap(void) { Sleep(500); }
#else
static void *trail[DEEP + 4];
static volatile int trail_n;
static uintptr_t exe_base;
static void log_trail(const char *what, int skip) {
    char s[900];
    int l = snprintf(s, sizeof s, "%s: in", what);
    for (int i = skip; i < trail_n && l < (int)sizeof s - 90; i++) {
        Dl_info d;
        if (!dladdr(trail[i], &d) || !d.dli_fname) { l += snprintf(s + l, sizeof s - (size_t)l, " ?"); continue; }
        const char *b = strrchr(d.dli_fname, '/');
        if ((uintptr_t)d.dli_fbase == exe_base) l += snprintf(s + l, sizeof s - (size_t)l, " %s%llX", i == skip ? "exe+" : "", (unsigned long long)((uintptr_t)trail[i] - exe_base));
        else l += snprintf(s + l, sizeof s - (size_t)l, " %.40s+%llX", b ? b + 1 : d.dli_fname, (unsigned long long)((uintptr_t)trail[i] - (uintptr_t)d.dli_fbase));
    }
    rt_log("%s", s);
}
static void on_crash(int sig, siginfo_t *si, void *u) {
    (void)u;
    went_wrong = 1;
    trail_n = backtrace(trail, DEEP + 4);
    rt_log("CRASH: signal %d (%s) at %p, game frame %u, last loop %08X", sig, strsignal(sig), si->si_addr, g_frame, g_poll_pc);
    log_trail("crash", 2);
    log_spot("crash");
    signal(sig, SIG_DFL);
    raise(sig);
}
static void on_look(int sig) { (void)sig; trail_n = backtrace(trail, DEEP + 4); }
static pthread_t game_thread;
static void look_at_game(const char *what) {
    trail_n = 0;
    if (pthread_kill(game_thread, SIGUSR2)) return;
    for (int i = 0; i < 100 && !trail_n; i++) usleep(10000);
    if (trail_n) log_trail(what, 2);
}
static int waits_for_player(void) { return 0; }
static double secs(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
}
static void nap(void) { usleep(500000); }
#endif

/* ------------------------------------------------------------ freezes
 * No frame for a while, and it isn't waiting for the player: where it is,
 * twice (is it going round in a loop?), and when it goes on. */
#define FROZEN 6.0
static void watch(void) {
    unsigned was = beats;
    double since = secs(), last = since;
    int told = 0, reports = 0;
    for (;;) {
        nap();
        double now = secs();
        if (now - last > 4) since += now - last;  /* (the PC was asleep: this thread too) */
        last = now;
        if (beats != was) {
            if (told) rt_log("freeze: it goes on, after %.0f s", now - since);
            was = beats;
            since = now;
            told = 0;
            continue;
        }
        if (!was || now - since < (told ? FROZEN * 3 : FROZEN) || told >= 2 || reports >= 12 || waits_for_player()) continue;
        told++;
        reports++;
        rt_log("FREEZE: no picture for %.0f s, game frame %u, last loop %08X", now - since, g_frame, g_poll_pc);
        look_at_game("freeze");
        if (told == 1) log_spot("freeze");
    }
}
#ifdef _WIN32
static DWORD WINAPI watcher(LPVOID a) { (void)a; watch(); return 0; }
#else
static void *watcher(void *a) { (void)a; watch(); return NULL; }
#endif

/* From the game's own thread, once there's a window (Windows: its handle). */
void log_watch(void *window) {
#ifdef _WIN32
    find_text();
    game_window = window;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &game_thread, 0, FALSE, DUPLICATE_SAME_ACCESS)) return;
    HANDLE t = CreateThread(NULL, 0, watcher, NULL, 0, NULL);
    if (t) CloseHandle(t);
#else
    (void)window;
    Dl_info d;
    if (dladdr((void *)log_watch, &d)) exe_base = (uintptr_t)d.dli_fbase;
    void *warm[2];
    backtrace(warm, 2);                          /* (the first call loads a library: not in a signal) */
    static char other[65536];                    /* (a stack that ran out can't take the report) */
    stack_t ss = {.ss_sp = other, .ss_size = sizeof other};
    sigaltstack(&ss, NULL);
    struct sigaction s;
    memset(&s, 0, sizeof s);
    s.sa_sigaction = on_crash;
    s.sa_flags = SA_SIGINFO | SA_ONSTACK;
    static const int sigs[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};
    for (size_t i = 0; i < sizeof sigs / sizeof *sigs; i++) sigaction(sigs[i], &s, NULL);
    memset(&s, 0, sizeof s);
    s.sa_handler = on_look;
    s.sa_flags = SA_RESTART;
    sigaction(SIGUSR2, &s, NULL);
    game_thread = pthread_self();
    pthread_t t;
    if (!pthread_create(&t, NULL, watcher, NULL)) pthread_detach(t);
#endif
}

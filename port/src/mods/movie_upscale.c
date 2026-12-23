/* Mods menu, "Build the HD movies mod": the game's movies made four times as big,
 * from the player's own disc and on their own graphics card, as a mod in
 * mods/hd-movies (M/OPENING.STR/0042.jpg ...: modfs_movies.inc shows a
 * picture like that in place of the movie's own).
 *
 * The movies are read off the disc image and decoded here, on a thread
 * of their own (nothing of the running game's is touched). Their
 * pictures go in batches to Real-ESRGAN (realesrgan-ncnn-vulkan, a
 * separate program in the upscaler folder), and come back to be saved as
 * JPEGs. A movie goes into the mod when all of it is done; until then
 * its pictures wait in the upscaling folder, so a stop, or closing the
 * game, loses no more than the batch it was at. */
#include "movie_upscale.h"
#include "pal_disc.h"

#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#define SEP "\\"
#define UPSCALER "realesrgan-ncnn-vulkan.exe"
#else
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0777)
#define RMDIR(p) rmdir(p)
#define SEP "/"
#define UPSCALER "realesrgan-ncnn-vulkan"
#endif

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include "stb/stb_image_write.h"
#pragma GCC diagnostic pop

unsigned char *port_decode_image(const void *data, size_t n, int *w, int *h);   /* texpack.c */
void rt_log(const char *fmt, ...);

enum { UP = 4, BATCH = 120, QUALITY = 90, SCREEN_H = 240, MAX_W = 640, MAX_H = 512, WORKERS = 4, MAX_MOVIES = 32 };

/* ---- the PS1's movie pictures ("BS" version 2) --------------------------- */

/* MPEG-1's codes for the run of zeros before a coefficient and its size;
 * the sign follows. {code, its length, run, size} */
static const struct { uint16_t code; uint8_t len, run, level; } codes[] = {
    {0x3, 2, 0, 1}, {0x3, 3, 1, 1}, {0x4, 4, 0, 2}, {0x5, 4, 2, 1}, {0x5, 5, 0, 3}, {0x6, 5, 4, 1}, {0x7, 5, 3, 1}, {0x4, 6, 7,
    1}, {0x5, 6, 6, 1}, {0x6, 6, 1, 2}, {0x7, 6, 5, 1}, {0x4, 7, 2, 2}, {0x5, 7, 9, 1}, {0x6, 7, 0, 4}, {0x7, 7, 8, 1}, {0x20,
    8, 13, 1}, {0x21, 8, 0, 6}, {0x22, 8, 12, 1}, {0x23, 8, 11, 1}, {0x24, 8, 3, 2}, {0x25, 8, 1, 3}, {0x26, 8, 0, 5}, {0x27, 8,
    10, 1}, {0x8, 10, 16, 1}, {0x9, 10, 5, 2}, {0xA, 10, 0, 7}, {0xB, 10, 2, 3}, {0xC, 10, 1, 4}, {0xD, 10, 15, 1}, {0xE, 10,
    14, 1}, {0xF, 10, 4, 2}, {0x10, 12, 0, 11}, {0x11, 12, 8, 2}, {0x12, 12, 4, 3}, {0x13, 12, 0, 10}, {0x14, 12, 2, 4}, {0x15,
    12, 7, 2}, {0x16, 12, 21, 1}, {0x17, 12, 20, 1}, {0x18, 12, 0, 9}, {0x19, 12, 19, 1}, {0x1A, 12, 18, 1}, {0x1B, 12, 1, 5},
    {0x1C, 12, 3, 3}, {0x1D, 12, 0, 8}, {0x1E, 12, 6, 2}, {0x1F, 12, 17, 1}, {0x10, 13, 10, 2}, {0x11, 13, 9, 2}, {0x12, 13, 5,
    3}, {0x13, 13, 3, 4}, {0x14, 13, 2, 5}, {0x15, 13, 1, 7}, {0x16, 13, 1, 6}, {0x17, 13, 0, 15}, {0x18, 13, 0, 14}, {0x19, 13,
    0, 13}, {0x1A, 13, 0, 12}, {0x1B, 13, 26, 1}, {0x1C, 13, 25, 1}, {0x1D, 13, 24, 1}, {0x1E, 13, 23, 1}, {0x1F, 13, 22, 1},
    {0x10, 14, 0, 31}, {0x11, 14, 0, 30}, {0x12, 14, 0, 29}, {0x13, 14, 0, 28}, {0x14, 14, 0, 27}, {0x15, 14, 0, 26}, {0x16, 14,
    0, 25}, {0x17, 14, 0, 24}, {0x18, 14, 0, 23}, {0x19, 14, 0, 22}, {0x1A, 14, 0, 21}, {0x1B, 14, 0, 20}, {0x1C, 14, 0, 19},
    {0x1D, 14, 0, 18}, {0x1E, 14, 0, 17}, {0x1F, 14, 0, 16}, {0x10, 15, 0, 40}, {0x11, 15, 0, 39}, {0x12, 15, 0, 38}, {0x13, 15,
    0, 37}, {0x14, 15, 0, 36}, {0x15, 15, 0, 35}, {0x16, 15, 0, 34}, {0x17, 15, 0, 33}, {0x18, 15, 0, 32}, {0x19, 15, 1, 14},
    {0x1A, 15, 1, 13}, {0x1B, 15, 1, 12}, {0x1C, 15, 1, 11}, {0x1D, 15, 1, 10}, {0x1E, 15, 1, 9}, {0x1F, 15, 1, 8}, {0x10, 16,
    1, 18}, {0x11, 16, 1, 17}, {0x12, 16, 1, 16}, {0x13, 16, 1, 15}, {0x14, 16, 6, 3}, {0x15, 16, 16, 2}, {0x16, 16, 15, 2},
    {0x17, 16, 14, 2}, {0x18, 16, 13, 2}, {0x19, 16, 12, 2}, {0x1A, 16, 11, 2}, {0x1B, 16, 31, 1}, {0x1C, 16, 30, 1}, {0x1D, 16,
    29, 1}, {0x1E, 16, 28, 1}, {0x1F, 16, 27, 1}
};
static uint16_t code_at[1 << 16];                    /* the next 16 bits -> which code + 1 */
static uint8_t zigzag[64];
static float cosines[8][8];

static const uint8_t mpeg_quant[64] = {              /* MPEG-1's default for a whole picture, as the standard lists it */
    8, 16, 19, 22, 26, 27, 29, 34,
    16, 16, 22, 24, 27, 29, 34, 37,
    19, 22, 26, 27, 29, 34, 34, 38,
    22, 22, 26, 27, 29, 34, 37, 40,
    22, 26, 27, 29, 32, 35, 40, 48,
    26, 27, 29, 32, 35, 40, 48, 58,
    26, 27, 29, 34, 38, 46, 56, 69,
    27, 29, 35, 38, 46, 56, 69, 83};
static uint8_t quant[64];                            /* in the zigzag's order; the PS1's first is 2, not 8 */

static void tables(void) {
    if (code_at[0x8000 | 0x4000]) return;
    for (size_t i = 0; i < sizeof codes / sizeof codes[0]; i++) {
        uint32_t first = (uint32_t)codes[i].code << (16 - codes[i].len), n = 1u << (16 - codes[i].len);
        for (uint32_t k = 0; k < n; k++) code_at[first + k] = (uint16_t)(i + 1);
    }
    for (int s = 0, k = 0; s < 15; s++)
        for (int j = 0; j <= s; j++) {
            int y = s & 1 ? j : s - j, x = s - y;    /* odd diagonals go down, even ones up */
            if (x < 8 && y < 8) zigzag[k++] = (uint8_t)(y * 8 + x);
        }
    for (int k = 0; k < 64; k++) quant[k] = k ? mpeg_quant[zigzag[k]] : 2;
    for (int u = 0; u < 8; u++)
        for (int x = 0; x < 8; x++) cosines[u][x] = (float)((u ? 0.5 : sqrt(0.125)) * cos((2 * x + 1) * u * 3.14159265358979 / 16));
}

typedef struct { const uint8_t *d; uint32_t bit, bits; } Bits;   /* halfwords, their top bit first */
static uint32_t peek(const Bits *b, int n) {         /* n <= 16; zeros past the end */
    uint32_t v = 0, h = b->bit >> 4;
    for (uint32_t i = 0; i < 2; i++) v = v << 16 | ((h + i) * 16 + 16 <= b->bits ? rd16(b->d + (h + i) * 2) : 0u);
    return v << (b->bit & 15) >> (32 - n);
}
static uint32_t take(Bits *b, int n) { uint32_t v = peek(b, n); b->bit += (uint32_t)n; return v; }
static int sign10(uint32_t v) { return v & 0x200 ? (int)v - 0x400 : (int)v; }

static int block(Bits *b, int q, float out[64]) {
    float c[64] = {0}, t[64];
    c[0] = (float)(sign10(take(b, 10)) * quant[0]);
    for (int k = 0;;) {
        int run, level;
        if (b->bit >= b->bits) return 0;
        if (peek(b, 2) == 2) { b->bit += 2; break; }             /* the block's end */
        if (peek(b, 6) == 1) {                                   /* written out in full */
            b->bit += 6;
            run = (int)take(b, 6);
            level = sign10(take(b, 10));
        } else {
            int i = code_at[peek(b, 16)] - 1;
            if (i < 0) return 0;
            b->bit += codes[i].len;
            run = codes[i].run;
            level = take(b, 1) ? -codes[i].level : codes[i].level;
        }
        k += run + 1;
        if (k > 63) return 0;
        c[zigzag[k]] = (float)(level * quant[k] * q) / 8;
    }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            float s = 0;
            for (int u = 0; u < 8; u++) s += c[y * 8 + u] * cosines[u][x];
            t[y * 8 + x] = s;
        }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            float s = 0;
            for (int v = 0; v < 8; v++) s += t[v * 8 + x] * cosines[v][y];
            out[y * 8 + x] = s;
        }
    return 1;
}

static uint8_t clamp8(float v) { return v <= 0 ? 0 : v >= 255 ? 255 : (uint8_t)(v + 0.5f); }

/* A picture's bitstream (n bytes) to RGB, w x h; 0 if it isn't one. */
static int decode(const uint8_t *d, uint32_t n, int w, int h, uint8_t *rgb) {
    static float Y[MAX_W * MAX_H], C[2][MAX_W * MAX_H / 4];       /* (one thread decodes) */
    int mw = (w + 15) / 16, mh = (h + 15) / 16, cw = mw * 8, ch = mh * 8, ok = 1;
    if (n < 8 || rd16(d + 2) != 0x3800 || rd16(d + 6) != 2) return 0;
    int q = rd16(d + 4);
    Bits b = {d + 8, 0, (n - 8) * 8};
    memset(Y, 0, sizeof Y);
    memset(C, 0, sizeof C);
    for (int mx = 0; mx < mw && ok; mx++)            /* in columns */
        for (int my = 0; my < mh && ok; my++)
            for (int k = 0; k < 6 && ok; k++) {      /* Cr, Cb, then the four Y */
                float px[64];
                if (!(ok = block(&b, q, px))) break;
                float *o = k < 2 ? C[k] + my * 8 * cw + mx * 8 : Y + (my * 16 + (k >= 4 ? 8 : 0)) * mw * 16 + mx * 16 + (k & 1 ? 8 : 0);
                for (int y = 0; y < 8; y++) memcpy(o + y * (k < 2 ? cw : mw * 16), px + y * 8, 8 * sizeof *px);
            }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            /* the colour, half the size each way, between its four nearest */
            int x0 = (x - 1) >> 1, y0 = (y - 1) >> 1, x1 = x0 + 1, y1 = y0 + 1;
            float fx = x & 1 ? 0.25f : 0.75f, fy = y & 1 ? 0.25f : 0.75f, c[2];
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            if (x1 >= cw) x1 = cw - 1;
            if (y1 >= ch) y1 = ch - 1;
            for (int k = 0; k < 2; k++)
                c[k] = (C[k][y0 * cw + x0] * (1 - fx) + C[k][y0 * cw + x1] * fx) * (1 - fy) +
                       (C[k][y1 * cw + x0] * (1 - fx) + C[k][y1 * cw + x1] * fx) * fy;
            float l = Y[y * mw * 16 + x] + 128;
            uint8_t *p = rgb + (y * w + x) * 3;
            p[0] = clamp8(l + 1.402f * c[0]);
            p[1] = clamp8(l - 0.3437f * c[1] - 0.7143f * c[0]);
            p[2] = clamp8(l + 1.772f * c[1]);
        }
    return ok;
}

/* ---- the movies on the disc ----------------------------------------------- */

typedef struct { char name[24]; uint32_t lba, sectors; int w, h, frames; } Movie;

static int movie_sector(const uint8_t *s) { return rd32(s) == 0x80010160u; }

/* Is this file a movie, and how many pictures has it? */
static int movie_look(Disc *d, const DFile *f, Movie *m) {
    uint8_t raw[2352];
    const uint8_t *s = raw + 24;
    memset(m, 0, sizeof *m);
    snprintf(m->name, sizeof m->name, "%s", f->name + 2);         /* (after "M/") */
    m->lba = f->lba;
    m->sectors = (f->size + 2047) / 2048;
    int first = 0;
    for (uint32_t i = 0; i < m->sectors && i < 32 && !first; i++)
        if (pal_disc_sector(d, f->lba + i, raw) && movie_sector(s)) {
            m->w = rd16(s + 16);
            m->h = rd16(s + 18);
            first = 1;
        }
    if (!first || m->w < 16 || m->h < 16 || m->w > MAX_W || m->h > MAX_H) return 0;
    for (uint32_t i = m->sectors; i-- > 0;)          /* the last picture's number */
        if (pal_disc_sector(d, f->lba + i, raw) && movie_sector(s)) { m->frames = (int)rd32(s + 8); break; }
    return m->frames > 0 && m->frames < 10000;
}

/* The next whole picture from sector *at on: its number, its bitstream in
 * out (cap bytes, *n of them used); 0 at the movie's end. */
static int next_frame(Disc *d, const Movie *m, uint32_t *at, uint8_t *out, uint32_t cap, uint32_t *n) {
    uint8_t raw[2352];
    const uint8_t *s = raw + 24;
    int frame = 0;
    uint32_t got = 0;
    for (; *at < m->sectors; ++*at) {
        if (!pal_disc_sector(d, m->lba + *at, raw)) return 0;
        if (!movie_sector(s)) continue;
        uint32_t k = rd16(s + 4), all = rd16(s + 6), f = rd32(s + 8);
        if ((int)f != frame) {
            if (k) continue;                         /* (the middle of one) */
            frame = (int)f;
            got = 0;
            *n = rd32(s + 12);
        }
        if ((k + 1) * 2016 > cap) return 0;
        memcpy(out + k * 2016, s + 32, 2016);
        if (++got == all) {
            ++*at;
            if (*n > all * 2016) *n = all * 2016;
            return frame;
        }
    }
    return 0;
}

/* ---- threads, files, the upscaler ----------------------------------------- */

#ifdef _WIN32
typedef HANDLE Thread;
#define THREAD_FN(name) static DWORD WINAPI name(LPVOID arg)
static int thread_start(Thread *t, LPTHREAD_START_ROUTINE fn) { *t = CreateThread(NULL, 0, fn, NULL, 0, NULL); return *t != NULL; }
static void thread_join(Thread t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }
static void nap(void) { Sleep(50); }
#else
typedef pthread_t Thread;
#define THREAD_FN(name) static void *name(void *arg)
static int thread_start(Thread *t, void *(*fn)(void *)) { return !pthread_create(t, NULL, fn, NULL); }
static void thread_join(Thread t) { pthread_join(t, NULL); }
static void nap(void) { usleep(50000); }
#endif

static int exists(const char *p) { struct stat st; return !stat(p, &st); }

static uint8_t *slurp(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long l = ftell(f);
    rewind(f);
    uint8_t *b = l > 0 ? malloc((size_t)l) : NULL;
    if (b && fread(b, 1, (size_t)l, f) != (size_t)l) { free(b); b = NULL; }
    fclose(f);
    *n = b ? (size_t)l : 0;
    return b;
}

/* what the menu sees */
static volatile int running, stop_asked, percent, minutes_left;
static volatile int have_news;                       /* (set last, once news is written) */
static char news[320];
static char disc_path[1024], base[1024], work[1060], mod[1060];

static void announce(const char *fmt, ...) {
    va_list ap;
    if (have_news) return;                           /* (the last one not shown yet) */
    va_start(ap, fmt);
    vsnprintf(news, sizeof news, fmt, ap);
    va_end(ap);
    rt_log("movies: %s", news);
    __atomic_store_n(&have_news, 1, __ATOMIC_RELEASE);
}

/* Runs the upscaler over work/in into work/up; 1 if it ran to its end. */
#ifdef _WIN32
static int upscale(void) {
    char exe[1200], cmd[1600], logp[1200];
    snprintf(exe, sizeof exe, "%supscaler\\" UPSCALER, base);
    snprintf(cmd, sizeof cmd, "\"%s\" -i in -o up -n realesr-animevideov3 -s 4 -f jpg", exe);
    snprintf(logp, sizeof logp, "%s\\log.txt", work);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE lf = CreateFileA(logp, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = lf;
    HANDLE job = CreateJobObjectA(NULL, NULL);       /* it closes with the game */
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    DWORD code = 1;
    if (CreateProcessA(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, NULL, work, &si, &pi)) {
        if (job) AssignProcessToJobObject(job, pi.hProcess);
        ResumeThread(pi.hThread);
        while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT)
            if (stop_asked) TerminateProcess(pi.hProcess, 1);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (job) CloseHandle(job);
    if (lf != INVALID_HANDLE_VALUE) CloseHandle(lf);
    return code == 0;
}
#else
static int upscale(void) {
    char exe[1200], logp[1200];
    snprintf(exe, sizeof exe, "%supscaler/" UPSCALER, base);
    snprintf(logp, sizeof logp, "%s/log.txt", work);
    chmod(exe, 0755);                                /* (some unpackers drop it) */
    pid_t parent = getpid(), pid = fork();
    if (pid < 0) return 0;
    if (!pid) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);            /* it closes with the game */
        if (getppid() != parent || chdir(work)) _exit(1);
        int f = open(logp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (f >= 0) { dup2(f, 1); dup2(f, 2); }
        setpriority(PRIO_PROCESS, 0, 10);
        execl(exe, exe, "-i", "in", "-o", "up", "-n", "realesr-animevideov3", "-s", "4", "-f", "jpg", (char *)NULL);
        _exit(1);
    }
    int st = 0;
    for (;;) {
        pid_t r = waitpid(pid, &st, WNOHANG);
        if (r == pid) break;
        if (r < 0 && errno != EINTR) return 1;       /* (someone else's wait took it: the pictures tell) */
        if (stop_asked) kill(pid, SIGKILL);
        nap();
    }
    return WIFEXITED(st) && !WEXITSTATUS(st);
}
#endif

/* ---- a batch --------------------------------------------------------------- */

static int batch[BATCH], nbatch;                     /* the pictures' numbers */
static volatile int batch_at, batch_bad;
static const Movie *cur;

static void done_path(char *p, size_t n, int frame) { snprintf(p, n, "%s" SEP "done" SEP "%s" SEP "%04d.jpg", work, cur->name, frame); }

typedef struct { uint8_t *d; size_t n, cap; } Out;
static void put(void *ctx, void *data, int n) {
    Out *o = ctx;
    if (o->n + (size_t)n > o->cap) {
        size_t cap = (o->n + (size_t)n) * 2;
        uint8_t *d = realloc(o->d, cap);
        if (!d) { o->cap = 0; o->n = 0; return; }
        o->d = d;
        o->cap = cap;
    }
    memcpy(o->d + o->n, data, (size_t)n);
    o->n += (size_t)n;
}

/* An upscaled picture to its place: with the black above and below it
 * the game shows it with, as the picture put in its place fills the
 * whole screen. */
static int finish(int frame) {
    char p[1300], part[1320];
    size_t n;
    int w, h, ok = 0;
    snprintf(p, sizeof p, "%s" SEP "up" SEP "%04d.jpg", work, frame);
    uint8_t *f = slurp(p, &n), *img = f ? port_decode_image(f, n, &w, &h) : NULL, *full = NULL;
    free(f);
    if (img && w == cur->w * UP && h == cur->h * UP) {
        int H = cur->h < SCREEN_H ? SCREEN_H * UP : h, top = (H - h) / 2;
        if (H != h && (full = calloc((size_t)w * H, 4))) memcpy(full + (size_t)top * w * 4, img, (size_t)w * h * 4);
        Out o = {0};
        if ((H == h || full) && stbi_write_jpg_to_func(put, &o, w, H, 4, full ? full : img, QUALITY) && o.n) {
            done_path(p, sizeof p, frame);
            snprintf(part, sizeof part, "%s.part", p);
            ok = pal_write(part, o.d, o.n) && !rename(part, p);
        }
        free(o.d);
    }
    free(full);
    free(img);
    return ok;
}

THREAD_FN(finisher) {
    (void)arg;
    for (;;) {
        int i = __atomic_fetch_add(&batch_at, 1, __ATOMIC_RELAXED);
        if (i >= nbatch || stop_asked) return 0;
        if (!finish(batch[i])) __atomic_store_n(&batch_bad, 1, __ATOMIC_RELAXED);
    }
}

static void leftovers(void) {                        /* a batch the game was closed at */
    char p[1300];
    for (int i = 1; i < 10000; i++) {
        snprintf(p, sizeof p, "%s" SEP "in" SEP "%04d.png", work, i);
        remove(p);
        snprintf(p, sizeof p, "%s" SEP "up" SEP "%04d.jpg", work, i);
        remove(p);
    }
}

static void batch_clear(void) {
    char p[1300];
    for (int i = 0; i < nbatch; i++) {
        snprintf(p, sizeof p, "%s" SEP "in" SEP "%04d.png", work, batch[i]);
        remove(p);
        snprintf(p, sizeof p, "%s" SEP "up" SEP "%04d.jpg", work, batch[i]);
        remove(p);
    }
    nbatch = 0;
}

/* The upscaler's own last words, for the log. */
static void upscaler_log(void) {
    char p[1300];
    size_t n;
    snprintf(p, sizeof p, "%s" SEP "log.txt", work);
    uint8_t *t = slurp(p, &n);
    if (t) rt_log("movies: the upscaler said: %.*s", (int)(n > 600 ? 600 : n), (char *)t + (n > 600 ? n - 600 : 0));
    free(t);
}

static int batch_run(char *why, size_t wn) {
    if (!nbatch) return 1;
    char p[1300];
    int ran = upscale();
    if (stop_asked) return 0;
    snprintf(p, sizeof p, "%s" SEP "up" SEP "%04d.jpg", work, batch[0]);
    if (!ran || !exists(p)) {
        upscaler_log();
        snprintf(why, wn, "the upscaler didn't run: it needs a graphics card with Vulkan (more in resurv.log)");
        return 0;
    }
    Thread t[WORKERS];
    int nt = 0;
    batch_at = batch_bad = 0;
    while (nt < WORKERS && thread_start(&t[nt], finisher)) nt++;
    if (!nt) finisher(NULL);
    while (nt) thread_join(t[--nt]);
    if (stop_asked) return 0;
    if (batch_bad) {
        upscaler_log();
        snprintf(why, wn, "couldn't save the pictures (is the disk full?)");
        return 0;
    }
    return 1;
}

/* ---- all of it ------------------------------------------------------------- */

static double now_s(void) {
#ifdef _WIN32
    return GetTickCount64() / 1000.0;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
#endif
}

static int total, had, made;                         /* pictures: all, done before, done now */
static double began;
static void progress(void) {
    percent = total ? (int)(100.0 * (had + made) / total) : 0;
    if (made) minutes_left = (int)((now_s() - began) / made * (total - had - made) / 60) + 1;
}

static int one_movie(Disc *d, const Movie *m, char *why, size_t wn) {
    static uint8_t bits[256 * 1024], rgb[MAX_W * MAX_H * 3];
    char p[1300], to[1300];
    cur = m;
    snprintf(p, sizeof p, "%s" SEP "done" SEP "%s", work, m->name);
    MKDIR(p);
    uint32_t at = 0, n = 0;
    for (int f; (f = next_frame(d, m, &at, bits, sizeof bits, &n));) {
        if (stop_asked) return 0;
        done_path(p, sizeof p, f);
        if (exists(p)) continue;
        if (!decode(bits, n, m->w, m->h, rgb)) rt_log("movies: %s: picture %d isn't whole", m->name, f);
        snprintf(p, sizeof p, "%s" SEP "in" SEP "%04d.png", work, f);
        batch[nbatch++] = f;
        Out o = {0};                                 /* (no alpha: with one, the upscaler won't write JPEGs) */
        int ok = stbi_write_png_to_func(put, &o, m->w, m->h, 3, rgb, m->w * 3) && o.n && pal_write(p, o.d, o.n);
        free(o.d);
        if (!ok) { snprintf(why, wn, "couldn't write the pictures (is the disk full?)"); return 0; }
        if (nbatch == BATCH) {
            if (!batch_run(why, wn)) return 0;
            made += nbatch;
            batch_clear();
            progress();
        }
    }
    if (!batch_run(why, wn)) return 0;
    made += nbatch;
    batch_clear();
    progress();
    snprintf(p, sizeof p, "%s" SEP "done" SEP "%s", work, m->name);
    snprintf(to, sizeof to, "%s" SEP "M" SEP "%s", mod, m->name);
    int moved = 0;
    for (int i = 0; i < 40 && !moved; i++) {         /* (Windows: a virus scanner may still be in it) */
        moved = !rename(p, to);
        if (!moved) nap();
    }
    if (!moved) { snprintf(why, wn, "couldn't put %s in the mods folder", m->name); return 0; }
    rt_log("movies: %s done", m->name);
    return 1;
}

THREAD_FN(all_movies) {
    (void)arg;
    static Movie list[MAX_MOVIES];
    char p[1300], why[300] = "";
    int nl = 0, ok = 0, left = 0;
    Disc d;
    tables();
    cur = NULL;
    total = had = made = 0;
    began = now_s();
    int again = exists(work);
    stbi_write_png_compression_level = 5;
    if (!pal_disc_open(&d, disc_path, "SLUS_010.87", "USA, SLUS-01087", why, sizeof why)) goto end;
    MKDIR(work);
    static const char *const subs[] = {"in", "up", "done"};
    for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s" SEP "%s", work, subs[i]); MKDIR(p); }
    if (again) leftovers();
    snprintf(p, sizeof p, "%s", mod);
    for (char *c = p + 1; *c; c++) if (*c == SEP[0]) { *c = 0; MKDIR(p); *c = SEP[0]; }
    MKDIR(mod);
    snprintf(p, sizeof p, "%s" SEP "M", mod);
    MKDIR(p);
    for (int i = 0; i < d.n && nl < MAX_MOVIES; i++) {
        size_t l = strlen(d.files[i].name);
        if (strncmp(d.files[i].name, "M/", 2) || l < 6 || strcmp(d.files[i].name + l - 4, ".STR")) continue;
        if (!movie_look(&d, &d.files[i], &list[nl])) continue;
        total += list[nl].frames;
        snprintf(p, sizeof p, "%s" SEP "M" SEP "%s", mod, list[nl].name);
        if (exists(p)) { had += list[nl].frames; list[nl].frames = 0; }   /* in the mod already */
        else {
            left++;
            cur = &list[nl];
            for (int f = 1; f <= cur->frames; f++) { done_path(p, sizeof p, f); had += exists(p); }
        }
        nl++;
    }
    progress();
    if (!nl) snprintf(why, sizeof why, "no movies on this disc");
    else if (!left) snprintf(why, sizeof why, "they're all in mods" SEP "hd-movies already (delete that folder to make them again)");
    else {
        rt_log("movies: %d to upscale, %d of %d pictures done before", left, had, total);
        ok = 1;
        for (int i = 0; i < nl && ok; i++)
            if (list[i].frames) ok = one_movie(&d, &list[i], why, sizeof why);
    }
end:
    pal_disc_close(&d);
    batch_clear();
    snprintf(p, sizeof p, "%s" SEP "log.txt", work); remove(p);
    snprintf(p, sizeof p, "%s" SEP "in", work); RMDIR(p);
    snprintf(p, sizeof p, "%s" SEP "up", work); RMDIR(p);
    if (cur) { snprintf(p, sizeof p, "%s" SEP "done" SEP "%s", work, cur->name); RMDIR(p); }
    snprintf(p, sizeof p, "%s" SEP "done", work); RMDIR(p);       /* (stays while it has something) */
    RMDIR(work);
    if (ok) rt_log("movies: %d pictures in %.0f seconds", made, now_s() - began);
    have_news = 0;
    if (ok) announce("The HD movies are done: they show from the next start (mods" SEP "hd-movies)");
    else if (stop_asked) announce("HD movies: stopped at %d%%. Build it again to go on from there", percent);
    else announce("HD movies: %s", why);
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
    return 0;
}

int movie_upscale_start(const char *disc, const char *dir, char *why, size_t wn) {
    char p[1200];
    if (running) return 1;
    snprintf(disc_path, sizeof disc_path, "%s", disc);
    snprintf(base, sizeof base, "%s", dir);
    snprintf(work, sizeof work, "%supscaling", dir);
    snprintf(mod, sizeof mod, "%smods" SEP "hd-movies", dir);
    snprintf(p, sizeof p, "%supscaler" SEP UPSCALER, dir);
    if (!exists(p)) { snprintf(why, wn, "the upscaler folder from RESPeCt's download isn't next to it"); return 0; }
    stop_asked = percent = minutes_left = 0;
    running = 1;
    Thread t;
    if (!thread_start(&t, all_movies)) { running = 0; snprintf(why, wn, "couldn't start it"); return 0; }
#ifdef _WIN32
    CloseHandle(t);
#else
    pthread_detach(t);
#endif
    return 1;
}

void movie_upscale_stop(void) { stop_asked = 1; }
int movie_upscale_running(void) { return __atomic_load_n(&running, __ATOMIC_ACQUIRE); }

void movie_upscale_label(char *out, size_t n) {
    if (!movie_upscale_running()) snprintf(out, n, "Build");
    else if (stop_asked) snprintf(out, n, "Stopping");
    else if (minutes_left) snprintf(out, n, "Stop (%d%%, %d min left)", percent, minutes_left);
    else snprintf(out, n, "Stop (%d%%)", percent);
}

int movie_upscale_news(char *out, size_t n) {
    if (!__atomic_load_n(&have_news, __ATOMIC_ACQUIRE)) return 0;
    snprintf(out, n, "%s", news);
    __atomic_store_n(&have_news, 0, __ATOMIC_RELEASE);
    return 1;
}

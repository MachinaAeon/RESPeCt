/* HD texture packs: replacement images for the game's textures, in the
 * format Beetle PSX HW (and so most PS1 texture packs) uses.
 *
 * A pack is a folder of images named <texture hash>-<palette hash>.png:
 *   texture hash  CRC-32 of the 16-bit VRAM words of one upload to VRAM
 *                 (the rectangle the game sent, as sent)
 *   palette hash  CRC-32 of the CLUT the texture is drawn with (16 entries
 *                 for 4-bit textures, 256 for 8-bit), 0 for 16-bit ones
 * The image covers that upload in texels (4 per word at 4 bits, 2 at 8),
 * scaled up by a whole factor, with the tri-alpha convention: alpha 0 is
 * transparent, about half is a semi-transparent texel (the PS1's STP
 * bit), full is opaque.
 *
 * Uploads are hashed as the game makes them (only when the pack has a
 * texture with that hash) and remembered with where they are; a fill or a
 * copy over one forgets it, a copy of one moves it along. A textured
 * primitive whose texels all lie in a remembered upload, drawn with a CLUT
 * the pack has an image for, is drawn from that image (render.c) at the
 * high resolution. Images load on background threads as soon as their
 * texture is uploaded (a lone one drawn before it is in is waited for) and are
 * kept up to a memory budget.
 *
 * A mod's textures/ folder, its images named the same way, goes over the
 * open pack (a translation's text in HD, say): its images win over the
 * pack's, a later mod's over an earlier one's. Without a pack it's unused.
 *
 * Only the high-resolution picture changes: the PS1's own VRAM, and so
 * everything the game sees, stays the same. */
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <unistd.h>
#endif

#include "rt.h"
#include "render.h"
#include "savestate.h"
#include "texpack.h"
#include "audio_out.h"
#include "smooth.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_NO_STDIO
#define STBI_FAILURE_USERMSG
#include "stb/stb_image.h"
#pragma GCC diagnostic pop
#include <time.h>

/* An image in memory to RGBA (the title picture); free() it. */
unsigned char *port_decode_image(const void *data, size_t n, int *w, int *h) {
    int c;
    return stbi_load_from_memory((const stbi_uc *)data, (int)n, w, h, &c, 4);
}

unsigned long mz_crc32(unsigned long crc, const unsigned char *ptr, size_t buf_len);   /* miniz */

int g_hd_textures = 1;                     /* setting */
size_t g_hd_budget = (size_t)1536 << 20;    /* decoded images kept, bytes */

enum { E_NONE, E_QUEUED, E_READY, E_BAD };

typedef struct Entry {
    uint64_t key;                           /* texture hash << 32 | palette hash */
    char *name;
    const char *dir;                        /* its folder: NULL the pack's, or a mod's textures/ */
    int rank;                               /* the same texture and palette twice: the higher wins (the pack 0, mods' folders after) */
    volatile int state;
    HdImg img;
    unsigned last_used;
    struct Entry *next_done;
    int mod;                                /* a mod's (texpack_add_image): in memory, never let go */
    int filled;                             /* fill_gaps done */
    /* "<hash>-index.png": palette indices (red) and cover (alpha, half up
     * drawn), coloured with whatever palette the texture is drawn with
     * (games change some palettes as they go: a map's rooms seen); the
     * coloured ones, a few palettes at a time */
    int indexed;
    struct { uint32_t pal; unsigned used; HdImg img; } col[4];
    unsigned late;                               /* seen without its HD picture since this frame (0: no) */
} Entry;

#define PAL_INDEX 0xFFFFFFFFu                /* the key's palette for an index image */
#define RANK_MOD_PICTURE 0x7FFFFFFF          /* a mod's picture (in memory) wins over any file */

static char pack_dir[1024];
static Entry *entries;
static int nentries, entries_cap;
static uint32_t *tex_hashes;               /* sorted, unique */
static int ntex;
static char *folders[64];                    /* mods' textures/ folders, in the mods' order */
static int nfolders;

/* uploads remembered (newest last): the part of the upload still in VRAM
 * (x, y, w, h; part of it can be overwritten by a later upload), and the
 * whole upload, which the pack's image covers */
typedef struct { int32_t x, y, w, h, ox, oy, ow, oh; uint32_t hash, live_crc; } Tracked;
static Tracked *tracked;
static uint32_t ntracked, cap_tracked;
#define MAX_TRACKED 4096

static size_t bytes_ready;
static struct { unsigned lookups, in_upload, found, drawn, loads, evicted, recoloured; } st;

/* ------------------------------------------------------------ index */

static int cmp_entry(const void *a, const void *b) {
    uint64_t x = ((const Entry *)a)->key, y = ((const Entry *)b)->key;
    return x < y ? -1 : x > y;
}

static int cmp_u32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static void add_name(const char *dir, int rank, const char *name) {
    unsigned h, p;
    int n = 0, indexed = 0;
    if (sscanf(name, "%x-index.%n", &h, &n) == 1 && n) p = PAL_INDEX, indexed = 1;
    else if (sscanf(name, "%x-%x.%n", &h, &p, &n) != 2 || n == 0) {
        p = 0;                                       /* "<hash>.png": a 16-bit texture (older dumps) */
        if (sscanf(name, "%x.%n", &h, &n) != 1 || n == 0) return;
    }
    const char *ext = name + n;
    if (strcasecmp(ext, "png") && strcasecmp(ext, "jpg") && strcasecmp(ext, "jpeg") && strcasecmp(ext, "bmp") &&
        strcasecmp(ext, "tga"))
        return;
    if (nentries >= entries_cap) {
        entries_cap = entries_cap ? entries_cap * 2 : 1024;
        entries = realloc(entries, (size_t)entries_cap * sizeof *entries);
    }
    Entry *e = &entries[nentries++];
    memset(e, 0, sizeof *e);
    e->key = (uint64_t)h << 32 | p;
    e->name = strdup(name);
    e->dir = dir;
    e->rank = rank;
    e->indexed = indexed;
}

static void add_folder(const char *dir, int rank) {   /* its images (dir is kept, not copied) */
#ifdef _WIN32
    char pat[1100];
    snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) add_name(dir, rank, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d))) add_name(dir, rank, de->d_name);
    closedir(d);
#endif
}

/* Images mods give (modfs.c), added to whatever pack is open. */
static struct { uint64_t key; HdImg img; } *mod_imgs;
static int nmod_imgs;

static void add_mod_images(void) {
    for (int i = 0; i < nmod_imgs; i++) {
        if (nentries >= entries_cap) {
            entries_cap = entries_cap ? entries_cap * 2 : 1024;
            entries = realloc(entries, (size_t)entries_cap * sizeof *entries);
        }
        Entry *e = &entries[nentries++];
        memset(e, 0, sizeof *e);
        e->key = mod_imgs[i].key;
        e->name = strdup("a mod's picture");
        e->rank = RANK_MOD_PICTURE;
        e->img = mod_imgs[i].img;
        e->state = E_READY;
        e->mod = 1;
        /* fill_gaps is for packs made from the USA game that leave pieces
         * out. A mod's picture is made from extract's, so what it leaves
         * see-through it means to: a page typed again would show the
         * original's letters behind its own, a font's holes would fill. */
        e->filled = 1;
    }
}

static void build_index(void) {
    add_mod_images();
    qsort(entries, (size_t)nentries, sizeof *entries, cmp_entry);
    /* the same texture and palette twice (two formats, a mod's over the pack's): the higher rank, else either */
    int k = 0;
    for (int i = 0; i < nentries; i++) {
        if (k && entries[k - 1].key == entries[i].key) {
            if (entries[i].rank > entries[k - 1].rank) { free(entries[k - 1].name); entries[k - 1] = entries[i]; } else free(entries[i].name);
            continue;
        }
        entries[k++] = entries[i];
    }
    nentries = k;
    tex_hashes = malloc((size_t)(nentries ? nentries : 1) * sizeof *tex_hashes);
    ntex = 0;
    for (int i = 0; i < nentries; i++) {
        uint32_t h = (uint32_t)(entries[i].key >> 32);
        if (!ntex || tex_hashes[ntex - 1] != h) tex_hashes[ntex++] = h;
    }
}

static Entry *find_entry(uint32_t hash, uint32_t pal) {
    uint64_t key = (uint64_t)hash << 32 | pal;
    int lo = 0, hi = nentries;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (entries[mid].key < key) lo = mid + 1;
        else hi = mid;
    }
    return lo < nentries && entries[lo].key == key ? &entries[lo] : NULL;
}

static int has_texture(uint32_t hash) {
    return bsearch(&hash, tex_hashes, (size_t)ntex, sizeof *tex_hashes, cmp_u32) != NULL;
}

/* ------------------------------------------------------------ loading */

static Entry **lq;                          /* load requests (ring) */
static int lq_head, lq_tail, lq_cap;
static Entry *done_list;
static int loader_started;
static int nqueued;                        /* entries E_QUEUED (main thread) */
#ifdef _WIN32
static CRITICAL_SECTION mtx;
static CONDITION_VARIABLE cv;
#define LOCK() EnterCriticalSection(&mtx)
#define UNLOCK() LeaveCriticalSection(&mtx)
#define WAIT() SleepConditionVariableCS(&cv, &mtx, INFINITE)
#define WAKE() WakeConditionVariable(&cv)
#else
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
#define LOCK() pthread_mutex_lock(&mtx)
#define UNLOCK() pthread_mutex_unlock(&mtx)
#define WAIT() pthread_cond_wait(&cv, &mtx)
#define WAKE() pthread_cond_signal(&cv)
#endif

static void load_one(Entry *e) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", e->dir ? e->dir : pack_dir, e->name);
    FILE *f = fopen(path, "rb");
    uint8_t *data = NULL;
    long n = 0;
    if (f) {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        fseek(f, 0, SEEK_SET);
        data = malloc((size_t)(n > 0 ? n : 1));
        if (fread(data, 1, (size_t)n, f) != (size_t)n) n = 0;
        fclose(f);
    }
    int w = 0, h = 0, c = 0;
    uint8_t *px = n > 0 ? stbi_load_from_memory(data, (int)n, &w, &h, &c, 4) : NULL;
    free(data);
    e->img.w = w;
    e->img.h = h;
    e->img.px = (uint32_t *)px;
}

/* Main thread: a decoded image (or a failed one) ready to draw. */
static void take_in(Entry *e) {
    if (!e->img.px) {
        rt_log("texpack: couldn't read %s: %s", e->name, stbi_failure_reason());
        e->state = E_BAD;
        return;
    }
    e->state = E_READY;
    bytes_ready += (size_t)e->img.w * e->img.h * 4;
}

/* Main thread: whatever the loader threads have finished. */
static void take_done(void) {
    if (!nqueued) return;
    LOCK();
    Entry *d = done_list;
    done_list = NULL;
    UNLOCK();
    for (; d; d = d->next_done) {
        nqueued--;
        take_in(d);
    }
}

#ifdef _WIN32
static DWORD WINAPI loader(LPVOID arg) {
#else
static void *loader(void *arg) {
#endif
    (void)arg;
    for (;;) {
        LOCK();
        while (lq_head == lq_tail) WAIT();
        Entry *e = lq[lq_head];
        lq_head = (lq_head + 1) % lq_cap;
        UNLOCK();
        load_one(e);
        LOCK();
        e->next_done = done_list;
        done_list = e;
        UNLOCK();
    }
    return 0;
}

/* Decoding a big PNG takes a while: half the cores (2 to 8) at it, so a
 * room's textures are in soon after it loads. */
static int loader_threads(void) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int n = (int)si.dwNumberOfProcessors / 2;
#else
    int n = (int)sysconf(_SC_NPROCESSORS_ONLN) / 2;
#endif
    return n < 2 ? 2 : n > 8 ? 8 : n;
}

static void start_loader(void) {
    if (loader_started) return;
    loader_started = 1;
    lq_cap = 8192;
    lq = malloc((size_t)lq_cap * sizeof *lq);
    int nt = loader_threads();
#ifdef _WIN32
    InitializeCriticalSection(&mtx);
    InitializeConditionVariable(&cv);
    for (int i = 0; i < nt; i++) CloseHandle(CreateThread(NULL, 0, loader, NULL, 0, NULL));
#else
    for (int i = 0; i < nt; i++) {
        pthread_t t;
        pthread_create(&t, NULL, loader, NULL);
        pthread_detach(t);
    }
#endif
}

/* now: being drawn, so ahead of the ones fetched in advance */
static void request_at(Entry *e, int now) {
    e->last_used = g_frame;                      /* (about to be: a new room's aren't the first thrown out for being unused so far) */
    if (e->state != E_NONE) return;
    start_loader();
    LOCK();
    if ((lq_tail + 1) % lq_cap != lq_head) {
        if (now) {
            lq_head = (lq_head + lq_cap - 1) % lq_cap;
            lq[lq_head] = e;
        } else {
            lq[lq_tail] = e;
            lq_tail = (lq_tail + 1) % lq_cap;
        }
        e->state = E_QUEUED;
        nqueued++;
        st.loads++;
        WAKE();
    }
    UNLOCK();
}

static void request(Entry *e) { request_at(e, 0); }

/* ------------------------------------------------------------ setup */

int texpack_open(const char *dir) {
    smooth_reset();                              /* (its images move) */
    nentries = 0;
    snprintf(pack_dir, sizeof pack_dir, "%s", dir);
    add_folder(pack_dir, 0);
    for (int i = 0; i < nfolders; i++) add_folder(folders[i], i + 1);
    build_index();
    rt_log("texpack: %s: %d images for %d textures", dir, nentries, ntex);
    return nentries > 0;
}

/* Testing without the images: names from a listing (one per line). */
int texpack_open_listing(const char *list, const char *dir) {
    FILE *f = fopen(list, "r");
    if (!f) return 0;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char name[256];
        if (sscanf(line, "%255s", name) == 1) add_name(NULL, 0, name);
    }
    fclose(f);
    snprintf(pack_dir, sizeof pack_dir, "%s", dir ? dir : ".");
    build_index();
    rt_log("texpack: listing %s: %d images for %d textures", list, nentries, ntex);
    return nentries > 0;
}

int texpack_loaded(void) { return nentries > 0; }

/* The index again: the files' entries as they are, the mods' pictures added
 * anew. (The entries move: mods come in at boot, before anything loads.) */
static void reindex(void) {
    int k = 0;
    for (int i = 0; i < nentries; i++) {
        if (entries[i].mod) { free(entries[i].name); continue; }
        entries[k++] = entries[i];
    }
    nentries = k;
    free(tex_hashes);
    build_index();
}

/* A mod's picture for a texture (its upload's hash, its palette's): kept
 * in memory, whatever pack is open (or none). */
void texpack_add_image(uint32_t hash, uint32_t pal, int w, int h, uint32_t *px) {
    uint64_t key = (uint64_t)hash << 32 | pal;
    for (int i = 0; i < nmod_imgs; i++)          /* the same texture and palette again: the later one wins */
        if (mod_imgs[i].key == key) {
            free(mod_imgs[i].img.px);
            mod_imgs[i].img = (HdImg){w, h, px};
            for (int j = 0; j < nentries; j++)
                if (entries[j].mod && entries[j].key == key) entries[j].img = mod_imgs[i].img;
            return;
        }
    mod_imgs = realloc(mod_imgs, (size_t)(nmod_imgs + 1) * sizeof *mod_imgs);
    mod_imgs[nmod_imgs].key = (uint64_t)hash << 32 | pal;
    mod_imgs[nmod_imgs].img = (HdImg){w, h, px};
    nmod_imgs++;
    reindex();
}

/* A mod's textures/ folder (modfs.c): over the pack, when one is open. */
void texpack_add_folder(const char *dir) {
    if (nfolders == (int)(sizeof folders / sizeof *folders)) return;
    folders[nfolders++] = strdup(dir);
    if (!pack_dir[0]) return;
    int before = nentries;
    add_folder(folders[nfolders - 1], nfolders);
    rt_log("texpack: %s: %d images over the pack's", dir, nentries - before);
    reindex();
}

/* ------------------------------------------------------------ VRAM writes */

static struct { int x, y, n; uint32_t hash; } clut_cache[64];
static int nclut;

static int overlaps(const Tracked *t, int x, int y, int w, int h) {
    return x < t->x + t->w && t->x < x + w && y < t->y + t->h && t->y < y + h;
}

static uint32_t hash_rect(int x, int y, int w, int h);

static void push(Tracked t) {
    if (ntracked == MAX_TRACKED) {
        memmove(tracked, tracked + 1, (MAX_TRACKED - 1) * sizeof *tracked);
        ntracked--;
    }
    if (ntracked == cap_tracked) {
        cap_tracked = cap_tracked ? cap_tracked * 2 : 256;
        tracked = realloc(tracked, cap_tracked * sizeof *tracked);
    }
    t.live_crc = hash_rect(t.x, t.y, t.w, t.h);
    tracked[ntracked++] = t;
}

/* VRAM rewritten: what's left of each upload there stays (up to four
 * pieces around the rewritten area), like Beetle PSX HW's tracker. */
static uint32_t hash_rect(int x, int y, int w, int h);
static void forget_written(int x, int y, int w, int h, int written) {
    Tracked keep[4 * 64];
    int nk = 0;
    uint32_t k = 0;
    for (uint32_t i = 0; i < ntracked; i++) {
        Tracked t = tracked[i];
        if (!overlaps(&t, x, y, w, h)) { tracked[k++] = t; continue; }
        /* (an upload of what was there already, a part of a texture sent
         * again as it was: the whole upload is still there) */
        if (written && t.x == t.ox && t.y == t.oy && t.w == t.ow && t.h == t.oh && !(x <= t.x && y <= t.y && x + w >= t.x + t.w && y + h >= t.y + t.h) &&
            hash_rect(t.x, t.y, t.w, t.h) == t.hash) { tracked[k++] = t; continue; }
        int x2 = x + w, y2 = y + h, tx2 = t.x + t.w, ty2 = t.y + t.h;
        int my0 = y > t.y ? y : t.y, my1 = y2 < ty2 ? y2 : ty2;
        Tracked piece[4];
        int np = 0;
        if (y > t.y) { piece[np] = t; piece[np].h = y - t.y; np++; }                         /* above */
        if (y2 < ty2) { piece[np] = t; piece[np].y = y2; piece[np].h = ty2 - y2; np++; }       /* below */
        if (x > t.x) { piece[np] = t; piece[np].y = my0; piece[np].h = my1 - my0; piece[np].w = x - t.x; np++; }   /* left */
        if (x2 < tx2) { piece[np] = t; piece[np].x = x2; piece[np].w = tx2 - x2; piece[np].y = my0; piece[np].h = my1 - my0; np++; }
        for (int j = 0; j < np && nk < 4 * 64; j++)
            if (piece[j].w > 0 && piece[j].h > 0) keep[nk++] = piece[j];
    }
    ntracked = k;
    for (int j = 0; j < nk; j++) push(keep[j]);
}
static void forget(int x, int y, int w, int h) { forget_written(x, y, w, h, 0); }

static void remember(int x, int y, int w, int h, uint32_t hash) {
    push((Tracked){x, y, w, h, x, y, w, h, hash, 0});
}

static uint32_t hash_rect(int x, int y, int w, int h) {
    static uint16_t *buf;
    static size_t cap;
    size_t n = (size_t)w * h;
    if (n > cap) { cap = n; buf = realloc(buf, cap * sizeof *buf); }
    size_t k = 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) buf[k++] = g_vram[(y + j) & 511][(x + i) & 1023];
    return (uint32_t)mz_crc32(0, (const unsigned char *)buf, n * 2);
}

/* Every upload lately (in the pack or not), for the log's report of what
 * a model was drawn from when the pack has nothing for it. */
static struct { short x, y, w, h; uint32_t hash, frame; } recent[512];
static int recent_at, nrecent;

void texpack_upload(int x, int y, int w, int h) {
    if (!nentries || w <= 0 || h <= 0) return;
    nclut = 0;
    forget_written(x, y, w, h, !(w == 1024 && h == 512));   /* (called once the upload is in VRAM) */
    if (w == 1024 && h == 512) return;               /* all of VRAM (a save state's) */
    uint32_t hash = hash_rect(x, y, w, h);
    if (h > 1) {
        recent[recent_at].x = (short)x; recent[recent_at].y = (short)y; recent[recent_at].w = (short)w; recent[recent_at].h = (short)h;
        recent[recent_at].hash = hash; recent[recent_at].frame = g_frame;
        recent_at = (recent_at + 1) % 512;
        if (nrecent < 512) nrecent++;
    }
    { static int ul = -1; if (ul < 0) ul = getenv("RT_TEXPACK_UPLOADS") != NULL;
      if (ul) rt_log("texpack upload %d,%d %dx%d hash %x%s", x, y, w, h, hash, has_texture(hash) ? " (in pack)" : ""); }
    if (!has_texture(hash)) return;
    remember(x, y, w, h, hash);
    /* fetch all its palettes now: it's about to be drawn */
    if (g_hd_textures) {
        Entry *e = find_entry(hash, 0);
        int i = e ? (int)(e - entries) : 0;
        if (!e) {
            uint64_t key = (uint64_t)hash << 32;
            int lo = 0, hi = nentries;
            while (lo < hi) { int mid = (lo + hi) / 2; if (entries[mid].key < key) lo = mid + 1; else hi = mid; }
            i = lo;
        }
        for (; i < nentries && (uint32_t)(entries[i].key >> 32) == hash; i++) request(&entries[i]);
    }
}

void texpack_fill(int x, int y, int w, int h) {
    if (!ntracked) return;
    nclut = 0;
    forget(x, y, w, h);
}

void texpack_copy(int sx, int sy, int dx, int dy, int w, int h) {
    if (!ntracked) return;
    nclut = 0;
    Tracked moved[64];
    int nm = 0;
    for (uint32_t i = 0; i < ntracked && nm < 64; i++) {
        Tracked *t = &tracked[i];
        if (t->x >= sx && t->y >= sy && t->x + t->w <= sx + w && t->y + t->h <= sy + h) {
            moved[nm] = *t;
            moved[nm].x += dx - sx;
            moved[nm].y += dy - sy;
            moved[nm].ox += dx - sx;
            moved[nm].oy += dy - sy;
            nm++;
        }
    }
    forget(dx, dy, w, h);
    for (int i = 0; i < nm; i++) push(moved[i]);
}

/* ------------------------------------------------------------ drawing */

static uint32_t clut_hash(int x, int y, int n) {
    for (int i = 0; i < nclut; i++)
        if (clut_cache[i].x == x && clut_cache[i].y == y && clut_cache[i].n == n) return clut_cache[i].hash;
    uint32_t h = hash_rect(x, y, n, 1);
    if (nclut < 64) clut_cache[nclut++] = (typeof(clut_cache[0])){x, y, n, h};
    return h;
}

static unsigned freed_gen;                   /* bumped whenever an image's pixels go (see texpack_generation) */
unsigned texpack_generation(void) { return freed_gen; }

/* ------------------------------------------------------------ recolouring */

/* A palette the game sets as it plays (a room's lights going off, a flash)
 * has no image of its own: the mod's image is recoloured through it, each
 * HD pixel by the change its native texel's colour went through. Made as
 * drawn, a few each frame (a fade can't hold up a frame); kept while used. */
typedef struct { uint32_t hash; int tw, th, colors, npal; uint8_t *ni, *ni_orig; RecolourPal *pals; } Recolour;
static Recolour *recs;
static int nrecs, recs_sorted = 1;
typedef struct Made { uint32_t hash, pal; HdImg img; unsigned last_used; struct Made *next; } Made;
#define MADE_BUCKETS 4096
static Made *made[MADE_BUCKETS];
static size_t made_bytes;
static unsigned made_frame;
static uint64_t made_px;                     /* pixels made this frame */

static int cmp_rec(const void *a, const void *b) {
    uint32_t x = ((const Recolour *)a)->hash, y = ((const Recolour *)b)->hash;
    return x < y ? -1 : x > y;
}

static void rec_free(Recolour *r) { free(r->ni); free(r->ni_orig); free(r->pals); }

void texpack_add_recolour(uint32_t hash, int colors, int tw, int th, const uint8_t *ni, const uint8_t *ni_orig, int npal, const RecolourPal *pals) {
    if (tw <= 0 || th <= 0 || npal <= 0 || (colors != 16 && colors != 256)) return;
    Recolour n = {hash, tw, th, colors, npal, malloc((size_t)tw * th), ni_orig ? malloc((size_t)tw * th) : NULL, malloc((size_t)npal * sizeof *pals)};
    Recolour *r = realloc(recs, (size_t)(nrecs + 1) * sizeof *r);
    if (!n.ni || !n.pals || (ni_orig && !n.ni_orig) || !r) { rec_free(&n); if (r) recs = r; return; }
    recs = r;
    memcpy(n.ni, ni, (size_t)tw * th);
    if (ni_orig) memcpy(n.ni_orig, ni_orig, (size_t)tw * th);
    memcpy(n.pals, pals, (size_t)npal * sizeof *pals);
    for (int i = 0; i < nrecs; i++)
        if (recs[i].hash == hash) { rec_free(&recs[i]); recs[i] = n; return; }   /* (a later mod's) */
    recs[nrecs++] = n;
    recs_sorted = 0;
}

static uint8_t chan(uint8_t a, uint32_t o, uint32_t l) {   /* authored a; native o -> live l (0-255 each) */
    uint32_t v = o >= 16 ? (uint32_t)a * l / o : (uint32_t)a + l > o ? a + l - o : 0;
    return (uint8_t)(v > 255 ? 255 : v);
}
static uint32_t c15(uint16_t v, int sh) { uint32_t c = ((v >> sh) & 31) << 3; return c | c >> 5; }

static HdImg *recoloured(uint32_t hash, uint32_t pal, const RPrim *p) {
    Made *m;
    for (m = made[(hash ^ pal * 2654435761u) % MADE_BUCKETS]; m; m = m->next)
        if (m->hash == hash && m->pal == pal) { m->last_used = g_frame; return &m->img; }
    if (!nrecs) return NULL;
    if (!recs_sorted) { qsort(recs, (size_t)nrecs, sizeof *recs, cmp_rec); recs_sorted = 1; }
    Recolour key = {.hash = hash};
    const Recolour *r = bsearch(&key, recs, (size_t)nrecs, sizeof *recs, cmp_rec);
    if (!r || r->colors != (p->depth == 0 ? 16 : 256)) return NULL;
    uint16_t live[256];
    for (int i = 0; i < r->colors; i++) live[i] = g_vram[p->clut_y & 511][(p->clut_x + i) & 1023];
    /* the palette the live one is most like a tint of (darker, lighter,
     * coloured): per channel, the best scale and what it leaves over */
    const RecolourPal *best = NULL;
    double best_err = 0, tint[3] = {1, 1, 1};
    for (int c = 0; c < r->npal; c++) {
        const RecolourPal *cp = &r->pals[c];
        double err = 0, total = 1, t[3];
        for (int sh = 0; sh <= 10; sh += 5) {
            double ol = 0, oo = 0, ll = 0;
            for (int i = 0; i < r->colors; i++) {
                double o = (cp->pal[i] >> sh) & 31, l = (live[i] >> sh) & 31;
                ol += o * l; oo += o * o; ll += l * l;
            }
            err += oo > 0 ? ll - ol * ol / oo : ll;
            t[sh / 5] = oo > 0 ? ol / oo : 1;
            total += ll;
        }
        err /= total;
        if (!best || err < best_err) { best = cp; best_err = err; memcpy(tint, t, sizeof tint); }
    }
    Entry *base = best ? find_entry(hash, best->base_key) : NULL;
    if (!base || !base->mod || !base->img.px || base->img.w % r->tw || base->img.h % r->th) return NULL;
    const uint8_t *ni = best->orig && r->ni_orig ? r->ni_orig : r->ni;
    const uint16_t *pal0 = best->pal;
    int W = base->img.w, H = base->img.h, kx = W / r->tw, ky = H / r->th;
    if (made_frame != g_frame) { made_frame = g_frame; made_px = 0; }
    if (made_px && made_px + (uint64_t)W * H > 4u << 20) return NULL;   /* enough this frame: next frame's */
    uint32_t *px = malloc((size_t)W * H * 4);
    m = px ? malloc(sizeof *m) : NULL;
    if (!m) { free(px); return NULL; }
    made_px += (uint64_t)W * H;
    for (int y = 0; y < H; y++) {
        const uint8_t *row = ni + (size_t)(y / ky) * r->tw;
        const uint32_t *src = base->img.px + (size_t)y * W;
        for (int x = 0; x < W; x++) {
            int i = row[x / kx];
            uint16_t o = pal0[i], l = live[i];
            uint32_t a = src[x];
            if (!l && !o && a >> 24) {                                     /* the image's own, past the original's outline: the tint alone */
                uint32_t v = a & 0xFF000000u;
                for (int k = 0; k < 3; k++) { double d = (a >> (8 * k) & 255) * tint[k] + 0.5; v |= (uint32_t)(d > 255 ? 255 : d) << (8 * k); }
                px[(size_t)y * W + x] = v;
                continue;
            }
            if (!l) { px[(size_t)y * W + x] = 0; continue; }               /* see-through on the PS1 */
            if (!(a >> 24)) {                                              /* see-through in the image: */
                px[(size_t)y * W + x] = o ? 0 : c15(l, 0) | c15(l, 5) << 8 | c15(l, 10) << 16 | 0xFFu << 24;
                continue;                                                  /* (shown if the game's colour now is) */
            }
            px[(size_t)y * W + x] = chan((uint8_t)a, c15(o, 0), c15(l, 0)) | (uint32_t)chan((uint8_t)(a >> 8), c15(o, 5), c15(l, 5)) << 8 |
                                    (uint32_t)chan((uint8_t)(a >> 16), c15(o, 10), c15(l, 10)) << 16 | (a & 0xFF000000u);
        }
    }
    m->hash = hash; m->pal = pal; m->img = (HdImg){W, H, px}; m->last_used = g_frame;
    Made **b = &made[(hash ^ pal * 2654435761u) % MADE_BUCKETS];
    m->next = *b;
    *b = m;
    made_bytes += (size_t)W * H * 4;
    st.recoloured++;
    return &m->img;
}

/* Recoloured images not drawn for a while (or any, over budget) go. */
static void made_trim(void) {
    if (!made_bytes) return;
    int over = made_bytes > g_hd_budget / 2;
    for (int i = 0; i < MADE_BUCKETS; i++)
        for (Made **pm = &made[i]; *pm;) {
            Made *m = *pm;
            if (m->last_used + 2 < g_frame && (over || m->last_used + 600 < g_frame) && !smooth_holds(&m->img)) {
                *pm = m->next;
                made_bytes -= (size_t)m->img.w * m->img.h * 4;
                free(m->img.px);
                free(m);
                freed_gen++;
            } else pm = &m->next;
        }
}

/* A pack made from the USA game can leave out what that never shows, such
 * as the font's accented letters a translation uses. A missing piece: 4x4
 * texel blocks with ink in the original texture that the image leaves
 * see-through, except past the last it draws in a row where it draws a
 * quarter of the original's ink or more (the end of a line of text the
 * image typed again narrower, like the files' pages: the line is there,
 * the original's longer one would show behind it), starting from one with the image see-through over the blocks round it
 * too (not an edge the image draws otherwise), and the ones joined to it.
 * The original goes there, scaled up smoothly (colour and cover between
 * the texels' centres, drawn where at least half covered). Once per image,
 * the first time it's drawn (the part of the upload still in VRAM). */
static int texels_per_word(int depth) { return depth == 0 ? 4 : depth == 1 ? 2 : 1; }   /* 4, 8, 16 bits */

static int gap_texel(const Tracked *t, int depth, int cx, int cy, int tx, int ty, uint16_t *c) {
    int ppp = texels_per_word(depth), vx = t->ox + tx / ppp, vy = t->oy + ty;
    *c = 0;
    if (tx < 0 || ty < 0 || tx >= t->ow * ppp || ty >= t->oh) return 1;
    if (vx < t->x || vx >= t->x + t->w || vy < t->y || vy >= t->y + t->h) return 0;   /* overwritten since */
    uint16_t hw = g_vram[vy & 511][vx & 1023];
    *c = depth == 2 ? hw : g_vram[cy & 511][(cx + (depth == 0 ? hw >> (4 * (tx & 3)) & 15 : hw >> (8 * (tx & 1)) & 255)) & 1023];
    return 1;
}
static int gap_clear(const Entry *e, int x0, int y0, int x1, int y1) {   /* image pixels, see-through */
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < e->img.h; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < e->img.w; x++)
            if (e->img.px[(size_t)y * e->img.w + x] >> 24) return 0;
    return 1;
}
static void fill_gaps(Entry *e, const Tracked *t, int depth, int cx, int cy, int kx, int ky) {
    int ppp = texels_per_word(depth), nbx = (t->ow * ppp + 3) / 4, nby = (t->oh + 3) / 4, filled = 0;
    uint8_t *blk = calloc((size_t)nbx * nby, 1);     /* 1 a gap, 2 to fill */
    int *todo = malloc(sizeof *todo * (size_t)nbx * nby), n = 0;
    if (!blk || !todo) { free(blk); free(todo); return; }
    for (int j = 0; j < nby; j++) {
        int inked = 0, drawn = 0, last = -1;        /* the row's blocks with ink; of those, the image draws; its last */
        for (int i = 0; i < nbx; i++) {
            int ink = 0, live = 1;
            uint16_t c;
            for (int y = 0; y < 4; y++)
                for (int x = 0; x < 4; x++) {
                    live &= gap_texel(t, depth, cx, cy, i * 4 + x, j * 4 + y, &c);
                    ink |= c != 0;
                }
            if (!ink || !live) continue;
            inked++;
            if (!gap_clear(e, i * 4 * kx, j * 4 * ky, (i + 1) * 4 * kx, (j + 1) * 4 * ky)) { drawn++; last = i; continue; }
            blk[j * nbx + i] = gap_clear(e, (i - 1) * 4 * kx, (j - 1) * 4 * ky, (i + 2) * 4 * kx, (j + 2) * 4 * ky) ? 2 : 1;
        }
        for (int i = 0; i < nbx; i++) {
            uint8_t *b = &blk[j * nbx + i];
            if (*b && drawn * 4 >= inked && i > last) *b = 0;
            if (*b == 2) todo[n++] = j * nbx + i;
        }
    }
    while (n) {                                     /* the gaps joined to those */
        int b = todo[--n], i = b % nbx, j = b / nbx;
        static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int k = 0; k < 4; k++) {
            int u = i + d[k][0], v = j + d[k][1];
            if (u < 0 || v < 0 || u >= nbx || v >= nby || blk[v * nbx + u] != 1) continue;
            blk[v * nbx + u] = 2;
            todo[n++] = v * nbx + u;
        }
    }
    for (int bj = 0; bj < nby; bj++)
        for (int bi = 0; bi < nbx; bi++) {
            if (blk[bj * nbx + bi] != 2) continue;
            int bx = bi * 4, by = bj * 4;
            uint16_t col[6][6];                     /* the block and the texels round it */
            for (int j = 0; j < 6; j++)
                for (int i = 0; i < 6; i++) gap_texel(t, depth, cx, cy, bx + i - 1, by + j - 1, &col[j][i]);
            for (int y = by * ky; y < (by + 4) * ky && y < e->img.h; y++)
                for (int x = bx * kx; x < (bx + 4) * kx && x < e->img.w; x++) {
                    /* where it falls between the texels' centres (block texel 0 is col 1) */
                    float fx = (x + 0.5f) / kx - 0.5f - bx + 1, fy = (y + 0.5f) / ky - 0.5f - by + 1;
                    int i0 = (int)fx, j0 = (int)fy;
                    float ax = fx - i0, ay = fy - j0, cover = 0, r = 0, g = 0, b = 0;
                    for (int q = 0; q < 4; q++) {
                        int i = i0 + (q & 1), j = j0 + (q >> 1);
                        uint16_t c = col[j < 5 ? j : 5][i < 5 ? i : 5];
                        float wgt = ((q & 1) ? ax : 1 - ax) * ((q >> 1) ? ay : 1 - ay);
                        if (!c) continue;
                        cover += wgt;
                        r += wgt * (c & 31); g += wgt * (c >> 5 & 31); b += wgt * (c >> 10 & 31);
                    }
                    uint32_t out = 0;
                    if (cover >= 0.5f) {
                        uint32_t r8 = (uint32_t)(r / cover * 255 / 31 + 0.5f), g8 = (uint32_t)(g / cover * 255 / 31 + 0.5f),
                                 b8 = (uint32_t)(b / cover * 255 / 31 + 0.5f);
                        out = r8 | g8 << 8 | b8 << 16 | 0xFFu << 24;
                    }
                    e->img.px[(size_t)y * e->img.w + x] = out;
                }
            filled++;
        }
    free(blk);
    free(todo);
    if (filled) rt_log("texpack: %s: %d blocks of 4x4 texels it leaves out, filled from the original", e->name, filled);
}

/* An index image coloured with the palette p is drawn with: one made
 * before for it, or made now in a place not drawn from lately (NULL if none
 * is free: the original this time). PS1 colours: 0 see-through, the STP
 * bit half alpha. */
static const HdImg *coloured(Entry *e, uint32_t pal, const RPrim *p) {
    int free_k = -1;
    for (int k = 0; k < 4; k++) {
        if (e->col[k].img.px && e->col[k].pal == pal) { e->col[k].used = g_frame; return &e->col[k].img; }
        if (!e->col[k].img.px || (e->col[k].used + 2 < g_frame && !smooth_holds(&e->col[k].img)))
            if (free_k < 0 || (e->col[free_k].img.px && !e->col[k].img.px)) free_k = k;
    }
    if (free_k < 0) return NULL;
    int n = p->depth == 0 ? 16 : 256;
    uint32_t rgba[256];
    for (int i = 0; i < n; i++) {
        uint16_t c = g_vram[p->clut_y & 511][(p->clut_x + i) & 1023];
        uint32_t r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
        rgba[i] = c ? (r << 3 | r >> 2) | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2) << 16 | (c & 0x8000 ? 0x80u : 0xFFu) << 24 : 0;
    }
    size_t np = (size_t)e->img.w * e->img.h;
    uint32_t *px = malloc(np * 4);
    if (!px) return NULL;
    for (size_t i = 0; i < np; i++) {
        uint32_t s = e->img.px[i];
        px[i] = s >> 24 >= 0x80 ? rgba[(s & 0xFF) % (uint32_t)n] : 0;
    }
    if (e->col[free_k].img.px) { free(e->col[free_k].img.px); freed_gen++; }
    e->col[free_k].img = (HdImg){e->img.w, e->img.h, px};
    e->col[free_k].pal = pal;
    e->col[free_k].used = g_frame;
    return &e->col[free_k].img;
}

static void nap(void) {                      /* a millisecond */
#ifdef _WIN32
    Sleep(1);
#else
    struct timespec ts = {0, 1000000};
    nanosleep(&ts, NULL);
#endif
}

/* For the log: pictures seen with the original texture first, the longest
 * wait for one, and HD pictures dropped to make room for others (they may
 * have to be loaded again). */
static unsigned pops, pop_most, pop_dropped;
static char pop_name[64];
void texpack_log_pops(void) {
    if (pops) rt_log("texpack: %u textures were seen before their HD picture was in; the longest for %u frames (%s)", pops, pop_most, pop_name);
    if (pop_dropped) rt_log("texpack: %u HD pictures dropped to make room for others (the limit: %zu MB)", pop_dropped, g_hd_budget >> 20);
    pops = pop_most = pop_dropped = 0;
}

/* Being drawn and not loaded yet: games often draw a still picture once
 * (a text on a black screen) and keep it on screen, so drawing the original
 * this time would keep it for good. When it's the only picture coming, wait
 * for it a little; a room's many come in over the next frames instead,
 * the game (and its sound) not held up. */
static void draw_wait(Entry *e) {
    int ms = 0;
    for (; ms < 250 && nqueued == 1 && e->state == E_QUEUED; ms++) {
        nap();
        texpack_frame();
    }
    if (ms) aout_waited("an HD picture", ms);
}

/* An area whose pack pictures aren't gap-filled: the files' pages (the
 * file viewer, decomp/file_viewer.c). A page's picture can leave its paper
 * see-through; filled from the original, the old page's lettering showed
 * through the new one. */
static int nofill_x = -1, nofill_y, nofill_w, nofill_h;
static unsigned nofill_frame;                    /* (said each frame the viewer is up; a while after, it's over) */
void texpack_no_gap_fill(int x, int y, int w, int h) { nofill_x = x; nofill_y = y; nofill_w = w; nofill_h = h; nofill_frame = g_frame; }

/* The log, while a pack is open: a texture (an enemy, the player, a room,
 * the HUD) drawn with no HD picture, once for each texture and palette: the upload it came
 * from (its hash, as a pack would name it) and the palette, and the
 * palettes the pack has for that texture if any. For a pack's author: the
 * names the pack would need. */
static void log_model_miss(const RPrim *p, int ax, int ay, int aw, int ah) {
    static uint64_t seen[2000];
    static int nseen;
    if (nseen >= 2000 || p->depth == 2) return;
    {   /* (a quick look first: the same place and palette seen before) */
        static uint32_t quick[1024];
        uint32_t q = ((uint32_t)ax * 73856093u) ^ ((uint32_t)ay * 19349663u) ^ ((uint32_t)aw * 83492791u) ^ ((uint32_t)ah * 2654435761u)
                   ^ ((uint32_t)p->clut_x * 40503u) ^ ((uint32_t)p->clut_y * 2246822519u) ^ (uint32_t)p->depth;
        q |= 1;
        if (quick[q & 1023] == q) return;
        quick[q & 1023] = q;
    }
    uint32_t pal = clut_hash(p->clut_x, p->clut_y, p->depth == 0 ? 16 : 256);
    int k = -1;                                          /* the newest upload holding what it draws */
    for (int n = 0; n < nrecent; n++) {
        int i = (recent_at - 1 - n + 1024) % 512;
        if (ax >= recent[i].x && ay >= recent[i].y && ax + aw <= recent[i].x + recent[i].w && ay + ah <= recent[i].y + recent[i].h) { k = i; break; }
    }
    uint32_t hash = k >= 0 ? recent[k].hash : 0;
    uint64_t key = (uint64_t)hash << 32 | pal;
    for (int i = 0; i < nseen; i++) if (seen[i] == key) return;
    seen[nseen++] = key;
    char pals[200] = "";
    if (k >= 0) {
        uint64_t lo_key = (uint64_t)hash << 32;
        int lo = 0, hi = nentries, n = 0, m = 0;
        while (lo < hi) { int mid = (lo + hi) / 2; if (entries[mid].key < lo_key) lo = mid + 1; else hi = mid; }
        for (int i = lo; i < nentries && (uint32_t)(entries[i].key >> 32) == hash && n < 6; i++, n++)
            m += snprintf(pals + m, sizeof pals - (size_t)m, " %s", entries[i].name);
    }
    if (k < 0)
        rt_log("texpack: no HD for a %s texture: VRAM %d,%d %dx%d, palette %08x (its upload isn't known: from before a save state?)", (p->zt || p->obj) ? "3D" : "flat", ax, ay, aw, ah, pal);
    else
        rt_log("texpack: no HD for a %s texture: from upload %d,%d %dx%d (frame %u), would be %08x-%08x.png;%s%s", (p->zt || p->obj) ? "3D" : "flat", recent[k].x, recent[k].y, recent[k].w, recent[k].h,
               recent[k].frame, hash, pal, pals[0] ? " the pack has" : " the pack has nothing for that upload", pals);
}

void texpack_attach(RPrim *p, int ax, int ay, int aw, int ah) {
    p->hd = NULL;
    if (!g_hd_textures || !p->textured || p->twmx || p->twmy) return;
    if (!ntracked) {                                 /* (nothing of the pack's in VRAM: a model's texture logged) */
        if (nentries) log_model_miss(p, ax, ay, aw, ah);
        return;
    }
    st.lookups++;
    const Tracked *t = NULL;
    /* the texels it draws all in one upload; or all but the last column or
     * row (the edge ones the PS1 hardly draws, often just past it) */
    for (int pass = 0; pass < 2 && !t; pass++) {
        int w = aw - (pass && aw > 1), h = ah - (pass && ah > 1);
        for (int i = (int)ntracked - 1; i >= 0; i--) {
            const Tracked *c = &tracked[i];
            if (ax >= c->x && ay >= c->y && ax + w <= c->x + c->w && ay + h <= c->y + c->h) { t = c; break; }
        }
    }
    /* Or in the pieces left of one upload after a write over part of it
     * (forget): pieces of the same upload that cover it between them,
     * none of the area rewritten (an area across two pieces drew the
     * original though the pack had the picture). */
    static Tracked whole;
    for (int pass = 0; pass < 2 && !t; pass++) {
        int w = aw - (pass && aw > 1), h = ah - (pass && ah > 1);
        for (int i = (int)ntracked - 1; i >= 0 && !t; i--) {
            const Tracked *c = &tracked[i];
            if (c->x == c->ox && c->y == c->oy && c->w == c->ow && c->h == c->oh) continue;   /* (whole: done above) */
            if (!(ax >= c->ox && ay >= c->oy && ax + w <= c->ox + c->ow && ay + h <= c->oy + c->oh) || !overlaps(c, ax, ay, w, h)) continue;
            long cover = 0;
            for (uint32_t j = 0; j < ntracked; j++) {
                const Tracked *d = &tracked[j];
                if (d->hash != c->hash || d->ox != c->ox || d->oy != c->oy || d->ow != c->ow || d->oh != c->oh) continue;
                int x0 = ax > d->x ? ax : d->x, y0 = ay > d->y ? ay : d->y;
                int x1 = ax + w < d->x + d->w ? ax + w : d->x + d->w, y1 = ay + h < d->y + d->h ? ay + h : d->y + d->h;
                if (x1 > x0 && y1 > y0) cover += (long)(x1 - x0) * (y1 - y0);
            }
            if (cover >= (long)w * h) {
                whole = *c;
                whole.x = c->ox; whole.y = c->oy; whole.w = c->ow; whole.h = c->oh;
                t = &whole;
            }
        }
    }
    if (!t) {
        log_model_miss(p, ax, ay, aw, ah);
        static int miss = -1;
        if (miss < 0) miss = getenv("RT_TEXPACK_MISS") != NULL;
        if (miss) {
            char buf[512];
            int n = snprintf(buf, sizeof buf, "texpack miss: depth %d tp %d,%d area %d,%d %dx%d uv (%d,%d)(%d,%d)(%d,%d) over:", p->depth, p->tx, p->ty, ax, ay, aw, ah,
                             p->v[0].u, p->v[0].v, p->v[1].u, p->v[1].v, p->v[2].u, p->v[2].v);
            for (uint32_t i = 0; i < ntracked && n < 480; i++)
                if (overlaps(&tracked[i], ax, ay, aw, ah))
                    n += snprintf(buf + n, sizeof buf - (size_t)n, " [%d,%d %dx%d]", tracked[i].x, tracked[i].y, tracked[i].w, tracked[i].h);
            rt_log("%s", buf);
        }
        return;
    }
    st.in_upload++;
    if (p->depth != 2) {
        /* A palette that's all see-through draws nothing on the PS1 (a room's
         * lights off: stage 3's cockroach room until its switch). Some packs
         * have pictures for it anyway, lit ones; they'd show the dark room
         * half lit, so none is drawn. */
        int n = p->depth == 0 ? 16 : 256, i = 0;
        const uint16_t *c = &g_vram[p->clut_y & 511][0];
        while (i < n && !c[(p->clut_x + i) & 1023]) i++;
        if (i == n) return;
    }
    uint32_t pal = p->depth == 2 ? 0 : clut_hash(p->clut_x, p->clut_y, p->depth == 0 ? 16 : 256);
    Entry *e = find_entry(t->hash, pal);
    if (!e && p->depth != 2) e = find_entry(t->hash, PAL_INDEX);
    if (!e) {
        HdImg *im = p->depth != 2 ? recoloured(t->hash, pal, p) : NULL;
        int ppp = p->depth == 0 ? 4 : 2, tw = t->ow * ppp, th = t->oh;
        if (im && !(im->w % tw) && !(im->h % th)) {
            float kx = (float)(im->w / tw), ky = (float)(im->h / th);
            p->hd = im;
            p->hd_kx = kx;
            p->hd_ky = ky;
            p->hd_ox = (float)((p->tx - t->ox) * ppp) * kx;
            p->hd_oy = (float)(p->ty - t->oy) * ky;
            st.drawn++;
            return;
        }
        static int miss = -1;
        if (miss < 0) miss = getenv("RT_TEXPACK_MISS") != NULL;
        if (miss) rt_log("texpack nopal: upload %08x at %d,%d %dx%d, palette %08x (clut %d,%d depth %d)", t->hash, t->x, t->y, t->w, t->h, pal, p->clut_x, p->clut_y, p->depth);
        log_model_miss(p, ax, ay, aw, ah);
        return;
    }
    st.found++;
    {
        static int hitlog = -1;
        if (hitlog < 0) hitlog = getenv("RT_TEXPACK_HITS") != NULL;
        if (hitlog && e->last_used != 0xFFFFFFFFu) {
            static Entry *seen[4096]; static int nseen; int k;
            for (k = 0; k < nseen && seen[k] != e; k++) {}
            if (k == nseen && nseen < 4096) { seen[nseen++] = e; rt_log("texpack hit: %s upload %d,%d %dx%d depth %d ", e->name, t->x, t->y, t->w, t->h, p->depth); }
        }
    }
    e->last_used = g_frame;
    static int sync_load = -1;                       /* testing: RT_TEXPACK_SYNC loads right away */
    if (sync_load < 0) sync_load = getenv("RT_TEXPACK_SYNC") != NULL;
    if (sync_load && (e->state == E_NONE || e->state == E_QUEUED)) {
        if (e->state == E_QUEUED) texpack_wait();
        else {
            load_one(e);
            take_in(e);
        }
    }
    if (e->state == E_NONE) request_at(e, 1);
    if (e->state == E_QUEUED) take_done();           /* (loaded while nothing was drawn, a black screen: texpack_frame hasn't run) */
    if (e->state == E_QUEUED) draw_wait(e);
    if (e->state == E_QUEUED && !e->late) e->late = g_frame;
    if (e->state != E_READY) return;
    if (e->late) {
        unsigned n = g_frame - e->late;
        e->late = 0;
        if (n && n < 600) {                      /* (longer: it was off the screen in between) */
            pops++;
            if (n > pop_most) { pop_most = n; snprintf(pop_name, sizeof pop_name, "%s", e->name); }
        }
    }
    int ppp = texels_per_word(p->depth);
    int tw = t->ow * ppp, th = t->oh;
    if (e->img.w % tw || e->img.h % th) {
        rt_log("texpack: %s is %dx%d, not a multiple of the texture's %dx%d: not used", e->name, e->img.w, e->img.h, tw, th);
        free(e->img.px);
        e->img.px = NULL;
        freed_gen++;
        e->state = E_BAD;
        return;
    }
    const HdImg *img = &e->img;
    if (e->indexed) {
        if (!(img = coloured(e, pal, p))) return;
    } else if (!e->filled) {
        int nofill = nofill_x >= 0 && g_frame - nofill_frame < 30 && t->ox < nofill_x + nofill_w && nofill_x < t->ox + t->ow && t->oy < nofill_y + nofill_h && nofill_y < t->oy + t->oh;
        if (!nofill) fill_gaps(e, t, p->depth, p->clut_x, p->clut_y, e->img.w / tw, e->img.h / th);
        e->filled = 1;
    }
    float kx = (float)(e->img.w / tw), ky = (float)(e->img.h / th);
    p->hd = img;
    p->hd_kx = kx;
    p->hd_ky = ky;
    p->hd_ox = (float)((p->tx - t->ox) * ppp) * kx;
    p->hd_oy = (float)(p->ty - t->oy) * ky;
    st.drawn++;
}

/* Main thread, nothing queued for drawing: take in loaded images, keep to
 * the memory budget (least recently drawn go first). */
void texpack_frame(void) {
    made_trim();
    take_done();
    while (bytes_ready > g_hd_budget) {
        Entry *old = NULL;
        for (int i = 0; i < nentries; i++)
            if (entries[i].state == E_READY && !entries[i].mod && entries[i].last_used + 2 < g_frame && !smooth_holds(&entries[i].img) &&
                (!old || entries[i].last_used < old->last_used))
                old = &entries[i];
        if (!old) break;
        bytes_ready -= (size_t)old->img.w * old->img.h * 4;
        stbi_image_free(old->img.px);
        old->img.px = NULL;
        freed_gen++;
        for (int k = 0; k < 4; k++) { free(old->col[k].img.px); old->col[k].img.px = NULL; }
        old->state = E_NONE;
        old->filled = 0;
        st.evicted++;
        pop_dropped++;
    }
    static unsigned last;
    static int stats = -1;
    if (stats < 0) stats = getenv("RT_TEXPACK_STATS") != NULL;
    if (stats && g_frame >= last + 300) {
        last = g_frame;
        rt_log("texpack: %u prims, %u in a known upload, %u with an image, %u drawn HD; %u tracked, %u loads, %u evicted, %zu MB; %u recoloured (%zu MB)",
               st.lookups, st.in_upload, st.found, st.drawn, ntracked, st.loads, st.evicted, bytes_ready >> 20, st.recoloured, made_bytes >> 20);
        memset(&st, 0, sizeof st);
    }
}

/* A room change's step (room_change.c, 0x800B3D2C) each frame: as the new
 * room is about to fade in, the screen still black, the pictures it asked
 * for are waited for, so it isn't seen with its original textures first. */
void texpack_room_step(int step) {
    static int was;
    int fade_in = step == 14 && was != 14;
    was = step;
    if (!fade_in || !g_hd_textures) return;
    int ms = 0;
    for (take_done(); nqueued > 0 && ms < 1000; ms++) {
        nap();
        take_done();
    }
    if (ms) aout_waited("a new room's HD textures", ms);
    if (ms > 100) rt_log("texpack: a new room's HD textures waited for: %d ms%s", ms, nqueued ? " (not all in yet)" : "");
}

/* Waits for every requested image (testing: screenshots with no pop-in). */
void texpack_wait(void) {
    for (;;) {
        LOCK();
        int idle = lq_head == lq_tail;
        UNLOCK();
        int pending = 0;
        for (int i = 0; i < nentries; i++) pending |= entries[i].state == E_QUEUED;
        if (!pending && idle) break;
        nap();
        texpack_frame();
    }
    texpack_frame();
}

/* ------------------------------------------------------------ save states */

void texpack_state(StateIO *io) {
    ss_module(io, "texpack");
    ss_buffer(io, "uploads2", (void **)&tracked, &ntracked, &cap_tracked, sizeof *tracked);
}

/* After loading a save state: keep the uploads whose VRAM still matches. */
void texpack_reload(void) {
    nclut = 0;
    uint32_t k = 0;
    for (uint32_t i = 0; i < ntracked; i++) {
        Tracked t = tracked[i];
        if (nentries && hash_rect(t.x, t.y, t.w, t.h) == t.live_crc) tracked[k++] = t;
    }
    ntracked = k;
}

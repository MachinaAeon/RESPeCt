/* The European disc (SLES-02732), shown to the game as the USA one.
 *
 * The port is made from the USA release (SLUS-01087): its C works on that
 * release's memory, address for address. The European release is the same
 * game a few bytes further on: its programs are the USA ones with the
 * addresses moved, some code for its 50 Hz picture and its own texts. So
 * its disc is laid out here as the USA disc is, as it's opened:
 *
 * - every file is at the USA disc's sectors (disc_ids.h), its folders
 *   made up to say so;
 * - the data files (pictures, rooms, sounds, movies) are the player's own
 *   disc's, untouched;
 * - the program files are rebuilt: the blocks they share put where the
 *   USA release has them, the addresses in them corrected, and the disc's
 *   own texts put in the USA texts' places. A text that's longer than its
 *   place is given to the menus as a mod's would be (eur_disc_texts, see
 *   text/SCREENS.txt in modfs_texts.inc).
 *
 * How is in res/sles02732.bin (tools/eur_layout.py makes it from the two discs):
 * places, lengths and differences between numbers; nothing of the game.
 * The rebuilt code is then the USA release's to the byte (its hash is
 * checked), so it runs at that release's 60 frames a second, and mods, HD
 * packs, saves and the quick saves' code are the same with either disc.
 *
 * Discs with a fan translation work too: their texts are found the way
 * the game finds them, by the pointers and code that use them. */
#include "rt.h"
#include "disc_eur.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "miniz.h"
#include "disc_ids.h"

#define NFILES ((int)(sizeof disc_files / sizeof disc_files[0]))

static inline uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

#include "mods/modfs_lzss.inc"

#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#define ENDDATA ".text\n"
#else
#define RODATA ".pushsection .rodata\n"
#define ENDDATA ".popsection\n"
#endif
__asm__(RODATA ".balign 16\n.globl eur_layout_data\neur_layout_data:\n.incbin \"res/sles02732.bin\"\n"
        ".globl eur_layout_end\neur_layout_end:\n.byte 0\n" ENDDATA);
extern const uint8_t eur_layout_data[], eur_layout_end[];

static EurReader rd_sector;                      /* the image's own sectors */
static struct { uint32_t lba, size; uint8_t *data; } pf[sizeof disc_files / sizeof disc_files[0]];   /* the disc's files, in disc_files' order; data: rebuilt */
#define DIR_LBA 17
static uint8_t (*dirs)[2048];                    /* sectors 16 on: the volume and its folders */
static int ndirs;
static int on;

int eur_disc_on(void) { return on; }

/* The long texts, as the lines of a text/SCREENS.txt. */
static char *texts;
static size_t ntexts;
const char *eur_disc_texts(size_t *n) { *n = ntexts; return on ? texts : NULL; }
static void text_add(const char *file, uint32_t addr, const uint8_t *d, uint32_t n) {
    char *t = realloc(texts, ntexts + 64 + 2 * (size_t)n);
    if (!t) return;
    texts = t;
    ntexts += (size_t)(file ? sprintf(t + ntexts, "@%s %08X\n", file, addr) : sprintf(t + ntexts, "@%08X\n", addr));
    for (uint32_t i = 0; i < n; i++) ntexts += (size_t)sprintf(t + ntexts, "%02X", d[i]);
    t[ntexts++] = '\n';
    t[ntexts] = 0;
}

void eur_disc_close(void) {
    for (int i = 0; i < NFILES; i++) { free(pf[i].data); pf[i].data = NULL; pf[i].size = 0; }
    free(texts); texts = NULL; ntexts = 0;
    free(dirs); dirs = NULL;
    on = 0;
}

/* ------------------------------------------------------------ the disc's files */

static int same_name(const char *a, const char *b) {
    for (; *a && *b; a++, b++) if ((*a & 0xDF) != (*b & 0xDF) && *a != *b) return 0;
    return *a == *b;
}
static int walk(uint32_t lba, uint32_t size, const char *path, int depth, const char *boot) {
    uint8_t s[2352];
    if (depth > 3 || size > 64 * 2048) return 0;
    for (uint32_t k = 0; k * 2048 < size; k++) {
        if (!rd_sector(lba + k, s)) return 0;
        uint8_t d[2048];
        memcpy(d, s + 24, 2048);
        for (int o = 0; o < 2048 - 33 && d[o] >= 34 && o + d[o] <= 2048; o += d[o]) {
            const uint8_t *r = d + o;
            int nl = r[32];
            if ((nl == 1 && r[33] <= 1) || 33 + nl > r[0]) continue;
            char full[128];
            int p = snprintf(full, 80, "%s", path);
            for (int j = 0; j < nl && r[33 + j] != ';' && p < 120; j++) full[p++] = (char)r[33 + j];
            full[p] = 0;
            uint32_t at = rd32(r + 2), n = rd32(r + 10);
            if (r[25] & 2) {
                full[p++] = '/'; full[p] = 0;
                walk(at, n, full, depth + 1, boot);
                continue;
            }
            const char *want = same_name(full, boot) ? "SLUS_010.87" : full;
            for (int i = 0; i < NFILES; i++)
                if (same_name(disc_files[i].name, want)) { pf[i].lba = at; pf[i].size = n; }
        }
    }
    return 1;
}

static int file_index(const char *name) {
    for (int i = 0; i < NFILES; i++) if (!strcmp(disc_files[i].name, name)) return i;
    return -1;
}

/* A whole file of the image, to at least `least` bytes (zeros). */
static uint8_t *file_read(int i, uint32_t least) {
    uint32_t ns = (pf[i].size + 2047) / 2048, room = ns * 2048 > least ? ns * 2048 : least;
    uint8_t *d = calloc(1, room + 4), s[2352];
    for (uint32_t k = 0; d && k < ns; k++) {
        if (!rd_sector(pf[i].lba + k, s)) { free(d); return NULL; }
        memcpy(d + k * 2048, s + 24, 2048);
    }
    return d;
}

/* ------------------------------------------------------------ rebuilding */

static int unbcd(uint32_t v) { return (int)((v >> 4 & 15) * 10 + (v & 15)); }
static uint32_t bcd(uint32_t v) { return v / 10 << 4 | v % 10; }

/* A place on the disc as the game's tables keep it (minute, second,
 * sector; the top byte its own), moved to the USA disc's. */
static uint32_t place(uint32_t v) {
    uint32_t l = (uint32_t)((unbcd(v & 255) * 60 + unbcd(v >> 8 & 255)) * 75 + unbcd(v >> 16 & 255));
    if (l < 150) return v;
    l -= 150;
    for (int i = 0; i < NFILES; i++)
        if (l >= pf[i].lba && l < pf[i].lba + (pf[i].size + 2047) / 2048) {
            uint32_t t = disc_files[i].lba + (l - pf[i].lba) + 150;
            return bcd(t / 4500) | bcd(t / 75 % 60) << 8 | bcd(t % 75) << 16 | (v & 0xFF000000u);
        }
    return v;
}

typedef struct { const uint8_t *p, *end; } Rd;
static uint32_t get(Rd *r) { if (r->end - r->p < 4) { r->p = r->end; return 0; } r->p += 4; return rd32(r->p - 4); }

#define PLACES_LO 0x80058510u                    /* KERNEL.BIN: where the disc's files are */
#define PLACES_HI 0x80058D04u
enum { TEXT8 = 1, TEXT16, SMALL8, SCORE16 };     /* an object's kind: a text of 8- or 16-bit codes (one in the small font; the results'), else data */
enum { BY_CODE, BY_POINTER, BY_OBJECT, BY_PLACE };   /* how the disc's own is found */

/* The Spanish translation's font (Tio Victor's v1.0.1) keeps its letters
 * where the USA font has German and French ones, a few of them in the small
 * font too. Known by that font. */
static int spanish;
int eur_disc_spanish(void) { return on && spanish; }
static int translation;                          /* EUR_...: by its font */
int eur_disc_translation(void) { return on ? translation : EUR_ENGLISH; }
/* This release writes the options' small words in the menus' font; the USA
 * one has a font of small capitals for them (ASCII - 0x20). */
static uint8_t small_code(uint8_t g) {
    static const char usa[] = "AaOoUusAaAaEeEeEeIiIiOoUuUuCc";
    if (g >= 29 && g <= 54) return (uint8_t)('A' + g - 29 - 0x20);
    if (g >= 61 && g <= 86) return (uint8_t)('a' + g - 61 - 0x20);
    if (g >= 12 && g <= 21) return (uint8_t)('0' + g - 12 - 0x20);
    if (g >= 87 && g < 87 + 29) {
        if (spanish) {
            static const uint8_t t[29] = {'[', '[', '{', '{', '\\', '\\', '|', '|', '?', '!', 'N', 'n', ']', '@', ']', ' ', ' ', '"', '"', 'U', 'u', 'N', 'O', ' ', 'U', 'u', 'C', 'c', ' '};
            return (uint8_t)(t[g - 87] - 0x20);
        }
        return (uint8_t)(usa[g - 87] - 0x20);
    }
    return g == 59 || g == 60 ? (uint8_t)((g == 59 ? '-' : '.') - 0x20) : g == 56 ? '/' - 0x20 : g == 26 ? '!' - 0x20 : g == 27 ? '?' - 0x20 : g == 121 ? '.' - 0x20 : g >= 0xF0 ? g : 0;
}
/* The results' font is the USA one: a Spanish letter without its accent. */
static uint16_t plain_code(uint16_t g) {
    static const uint8_t t[] = {'A', 'a', 'I', 'i', 'O', 'o', 'U', 'u', 0, 0, 'N', 'n', 'e', 'E', 'e'};
    if (!spanish || g < 87 || g >= 87 + sizeof t || !t[g - 87]) return g;
    return (uint16_t)(t[g - 87] >= 'a' ? 61 + t[g - 87] - 'a' : 29 + t[g - 87] - 'A');
}

/* One program: the disc's bytes (pal) to the USA release's layout. The
 * code came out as the USA release's: *ok 1; a translation's own changes in
 * it (the port runs its own code, so they do nothing, but its texts and
 * pictures are used): 2; another program: 0. NULL if there's no memory. */
static uint32_t fold(uint64_t h) { return (uint32_t)(h ^ h >> 32); }
static uint8_t *rebuild(Rd *r, char name[17], const uint8_t *pal, uint32_t pal_n, uint32_t *size, int *ok) {
    static const uint32_t small_adjust[2] = {0x800CCA9Cu - 0x800C4008u, 0x8007FEA0u - 0x8006C108u};   /* STEREO in OPTION.BIN and TITLE.BIN */
    uint32_t usn = get(r), pn = get(r), base = get(r), pbase = get(r);
    uint64_t want = get(r);
    want |= (uint64_t)get(r) << 32;
    uint32_t nseg = get(r), nrun = get(r), nfix = get(r), nval = get(r), ncg = get(r), nhead = get(r), nobj = get(r);
    (void)pn;
    if (usn > 4u << 20 || nobj > 4096) return NULL;
    uint32_t uw = usn / 4, pw = pal_n / 4;
    uint8_t *out = calloc(1, usn + 4);
    uint32_t *obj = calloc(nobj + 1, 4);
    if (!out || !obj) { free(out); free(obj); return NULL; }
    #define PAL(i) ((i) < pw ? rd32(pal + 4 * (size_t)(i)) : 0)
    for (uint32_t i = 0; i < nseg; i++) {
        uint32_t u = get(r), p = get(r), n = get(r);
        if (u > uw || n > uw - u || p > pw) continue;
        if (n > pw - p) n = pw - p;
        memcpy(out + 4 * (size_t)u, pal + 4 * (size_t)p, 4 * (size_t)n);
    }
    const uint8_t *runs = r->p;
    r->p += (size_t)nrun * 8;
    if (r->p > r->end) r->p = r->end;
    for (uint32_t i = 0, q = 0; i < nfix; i++) {
        q += get(r);
        uint32_t d = get(r);
        if (q < uw) wr32(out + 4 * (size_t)q, rd32(out + 4 * (size_t)q) + d);
    }
    /* (its S or T, in the menus' font: the USA small font's codes for them are 0x33 and 0x34) */
    int small_font = 1;
    for (int k = 0; k < 2; k++)
        if (!strcmp(name, k ? "TITLE.BIN" : "OPTION.BIN") && small_adjust[k] + 2 < pal_n)
            small_font = !(pal[small_adjust[k]] == 0x33 && pal[small_adjust[k] + 1] == 0x34);
    const uint8_t *vals = r->p;                  /* (last: over the data that comes next) */
    r->p += (size_t)nval * 8;
    if (r->p > r->end) r->p = r->end;
    for (uint32_t i = 0; i < ncg; i++) {
        uint32_t q = get(r), p = get(r), d = get(r);
        if (q < uw) wr32(out + 4 * (size_t)q, PAL(p) + d);
    }
    for (uint32_t i = 0; i < nhead; i++) {
        uint32_t q = get(r), p = get(r), n = get(r);
        if (q <= uw && n <= uw - q && p <= pw && n <= pw - p) memcpy(out + 4 * (size_t)q, pal + 4 * (size_t)p, 4 * (size_t)n);
    }
    for (uint32_t i = 0; i < nobj; i++) {
        uint32_t ua = get(r), slot = get(r), k = get(r), a = get(r), b = get(r), at = 0, kind = k & 255;
        switch (k >> 8 & 255) {
        case BY_CODE: {                          /* lui, then an instruction with the low half */
            uint32_t w = PAL(b);
            at = PAL(a) << 16;
            at += w >> 26 == 13 ? (w & 0xFFFF) : (uint32_t)(int32_t)(int16_t)w;
            break;
        }
        case BY_POINTER: at = PAL(a); break;
        case BY_PLACE: at = a; break;
        case BY_OBJECT: if (a < i && obj[a] >= pbase && obj[a] - pbase + b + 4 <= pal_n) at = rd32(pal + (obj[a] - pbase) + b); break;
        }
        if (ua < base || ua - base > usn || slot > usn - (ua - base)) continue;
        if (at < pbase || at - pbase >= pal_n) {     /* (a translation finds it another way: blank) */
            if (kind) memset(out + (ua - base), 0xFF, slot);
            continue;
        }
        obj[i] = at;
        const uint8_t *s = pal + (at - pbase);
        uint32_t room = pal_n - (at - pbase);
        uint8_t *t = out + (ua - base);
        memset(t, 0, slot);
        if (!kind) { memcpy(t, s, slot < room ? slot : room); continue; }
        /* a text, or up to three on end (a label's lines), each where the
         * USA release looks for it: past the first, blank if this disc has
         * one line there */
        const char *file = !strcmp(name, "STATUS") ? NULL : name;
        uint32_t wide = kind == TEXT16 || kind == SCORE16 ? 2 : 1;
        uint32_t from[4] = {0, k >> 16 & 255, k >> 24, 0};
        for (int part = 0; part < 3 && (!part || from[part]); part++) {
            uint32_t f = from[part], most = room > f ? (room - f < 1000 ? room - f : 1000) : 0, n = 0, end = from[part + 1] ? from[part + 1] : slot;
            uint8_t b[1002];
            int here = !part || (f <= room && s[f - 1] == 0xFF && (wide == 1 || s[f - 2] == 0xFF));
            if (here) {
                while (n + wide <= most && !(s[f + n] == 0xFF && (wide == 1 || s[f + n + 1] == 0xFF))) n += wide;
                if (n + wide > most) break;
                memcpy(b, s + f, n);
                for (uint32_t c = 0; c < n; c += wide) {
                    if (kind == SMALL8 && small_font) b[c] = small_code(b[c]);
                    if (kind == SCORE16) wr16(b + c, plain_code(rd16(b + c)));
                }
            } else for (; n < wide; n++) b[n] = 0;
            for (uint32_t c = 0; c < wide; c++) b[n++] = 0xFF;
            if (end <= f) break;
            if (n <= end - f) memcpy(t + f, b, n);
            else {                               /* longer than its place: cut there, whole for the menus */
                memcpy(t + f, b, end - f);
                memset(t + end - wide, 0xFF, wide);
                text_add(file, ua + f, b, n);
            }
        }
    }
    Rd v = {vals, r->end};
    for (uint32_t i = 0; i < nval; i++) {
        uint32_t q = get(&v), w = get(&v);
        if (q < uw) wr32(out + 4 * (size_t)q, w);
    }
    if (!strcmp(name, "KERNEL.BIN"))
        for (uint32_t a = PLACES_LO; a < PLACES_HI; a += 4)
            if (a - base + 4 <= usn && a - pbase + 4 <= pal_n && a != 0x8005851Cu) wr32(out + (a - base), place(rd32(pal + (a - 16 - pbase))));
    uint32_t sig_at = get(r), sig_n = get(r), sig = get(r), nparts = get(r), part = 0, same = 0, in = 0, from = 0, shown = 0;
    const uint8_t *parts = r->p;
    if (nparts > (uint32_t)(r->end - r->p) / 4) nparts = 0;
    r->p += (size_t)nparts * 4;
    uint64_t h = 0xCBF29CE484222325ull, ph = h, sh = h;
    Rd c = {runs, r->end};
    static char differ[400];
    size_t dn = 0;
    differ[0] = 0;
    #define PART_END() do { \
        if (part < nparts && fold(ph) == rd32(parts + 4 * (size_t)part)) same++; \
        else if (shown++ < 24) dn += (size_t)snprintf(differ + dn, sizeof differ - dn, " %08X", from); \
        part++; in = 0; ph = 0xCBF29CE484222325ull; } while (0)
    for (uint32_t i = 0; i < nrun; i++) {
        uint32_t q = get(&c), n = get(&c);
        if (q > uw || n > uw - q) break;
        for (uint32_t k = 4 * q; k < 4 * (q + n); k++) {
            if (!in) from = base + k;
            h = (h ^ out[k]) * 0x100000001B3ull;
            ph = (ph ^ out[k]) * 0x100000001B3ull;
            if (++in == 256) PART_END();
        }
    }
    if (in) PART_END();
    #undef PART_END
    for (uint32_t k = sig_at; k < usn && k - sig_at < sig_n; k++) sh = (sh ^ out[k]) * 0x100000001B3ull;
    #undef PAL
    *ok = h == want ? 1 : nparts && part == nparts && fold(sh) == sig && same * 4 >= nparts * 3 ? 2 : 0;
    if (*ok != 1)
        rt_log("disc: %s: %u of %u parts of its code aren't the European release's%s:%s%s", name, (unsigned)(nparts - same), (unsigned)nparts,
               *ok ? " (a translation's changes; its texts are used)" : "", differ, shown > 24 ? " ..." : "");
    *size = usn;
    free(obj);
    return out;
}

/* The pause and status screens' program is packed inside STAGPROG.BIN. */
#define STATUS_AT 0x21800u
#define STATUS_ROOM 0x7000u

/* Whose letters the menus' font (the first in OPTTIM.BIN) has: by its rows
 * from the fourth on, the letters. */
#define FONT_FIRST 0xD3130u
#define FONT_TEXELS 16128u                       /* 256x126, 4-bit */
static void fonts_known(void) {
    static const struct { uint64_t h; int who; } known[] = {
        {0x940D03116BAEF751ULL, EUR_ENGLISH}, {0xCCB39029ADAAAA20ULL, EUR_SPANISH},   /* as it was sold; Tio Victor's */
        {0xD67785B93C3A33CCULL, EUR_POLISH}, {0xC4EDBEED563BA8CAULL, EUR_RUSSIAN},    /* krzys837's; Failing Forward's */
    };
    int oi = file_index("OPTTIM.BIN");
    uint8_t *o = pf[oi].size >= FONT_FIRST + FONT_TEXELS ? file_read(oi, 0) : NULL;
    uint64_t h = 0xCBF29CE484222325ull;
    for (uint32_t k = 42 * 128; o && k < FONT_TEXELS; k++) h = (h ^ o[FONT_FIRST + k]) * 0x100000001B3ull;
    free(o);
    translation = EUR_OTHER;
    for (size_t k = 0; k < sizeof known / sizeof *known; k++) if (known[k].h == h) translation = known[k].who;
    spanish = translation == EUR_SPANISH;
    if (translation == EUR_OTHER) rt_log("disc: a translation with its own font (%08X%08X): the game's inventory screen is used", (unsigned)(h >> 32), (unsigned)h);
}

static int rebuild_all(char *err, size_t n) {
    uint32_t len = (uint32_t)(eur_layout_end - eur_layout_data);
    if (len < 8 || memcmp(eur_layout_data, "RPL2", 4)) { snprintf(err, n, "this build can't read the European disc"); return 0; }
    mz_ulong size = rd32(eur_layout_data + 4);
    uint8_t *lay = malloc(size), *status = NULL;
    uint32_t status_n = 0;
    fonts_known();
    int stag = file_index("STAGPROG.BIN"), good = 0;
    uint8_t *sp = file_read(stag, disc_files[stag].size);
    if (!lay || !sp || mz_uncompress(lay, &size, eur_layout_data + 8, len - 8) != MZ_OK) goto done;
    Rd r = {lay, lay + size};
    for (uint32_t m = get(&r); m; m--) {
        char name[17] = {0};
        if (r.end - r.p < 16) goto done;
        memcpy(name, r.p, 16);
        r.p += 16;
        int fi = -1, ok = 0;
        uint32_t pn = 0, un = 0;
        uint8_t *pal;
        if (!strcmp(name, "STATUS")) pal = lz_unpack(sp + STATUS_AT, disc_files[stag].size - STATUS_AT, &pn);
        else { fi = file_index(name); pal = fi < 0 ? NULL : file_read(fi, 0); pn = fi < 0 ? 0 : pf[fi].size; }
        uint8_t *us = pal ? rebuild(&r, name, pal, pn, &un, &ok) : NULL;
        free(pal);
        if (!us) { snprintf(err, n, "its %s couldn't be read", name); goto done; }
        if (!ok) {
            snprintf(err, n, "its program (%s) isn't one this port knows: a good copy of the European disc (SLES-02732) is needed", name);
            free(us);
            goto done;
        }
        if (fi < 0) { status = us; status_n = un; }
        else {
            uint32_t full = (disc_files[fi].size + 2047) / 2048 * 2048;
            uint8_t *d = calloc(1, full);
            if (d) memcpy(d, us, un < full ? un : full);
            free(us);
            if (!d) goto done;
            pf[fi].data = d;
        }
    }
    for (uint32_t m = get(&r); m; m--) {
        char name[17] = {0};
        if (r.end - r.p < 16) goto done;
        memcpy(name, r.p, 16);
        r.p += 16;
        int fi = file_index(name);
        uint8_t *d = fi == stag ? sp : fi < 0 ? NULL : file_read(fi, disc_files[fi].size);
        if (!d) goto done;
        for (uint32_t k = get(&r), q = 0; k; k--) {
            q += get(&r);
            uint32_t x = get(&r);
            if (q < disc_files[fi].size / 4) wr32(d + 4 * (size_t)q, rd32(d + 4 * (size_t)q) + x);
        }
        for (uint32_t k = get(&r); k; k--) {     /* (a number of its own: enemy 19's programs, which the port knows by their first bytes) */
            uint32_t q = get(&r), x = get(&r);
            if (q < disc_files[fi].size / 4) wr32(d + 4 * (size_t)q, x);
        }
        pf[fi].data = d;
        if (fi == stag) sp = NULL;
    }
    if (status && pf[stag].data) {
        uint32_t pn = 0;
        uint8_t *pk = lz_pack(status, status_n, &pn);
        if (!pk || pn > STATUS_ROOM) { free(pk); snprintf(err, n, "its menus don't fit (%u bytes)", (unsigned)pn); goto done; }
        memset(pf[stag].data + STATUS_AT, 0, STATUS_ROOM);
        memcpy(pf[stag].data + STATUS_AT, pk, pn);
        free(pk);
        good = 1;
    }
done:
    free(lay);
    free(sp);
    free(status);
    return good;
}

/* ------------------------------------------------------------ the menus' pictures */


/* OPTTIM.BIN has the menus' pictures three times; the USA release's menus
 * show the last set. Its two pad screens are the only ones it keeps
 * otherwise: each with a strip of its own last 66 columns for the next
 * texture page (46 sectors), alone (38) on this disc: made so here. The
 * menus' font is in each set, and packed in TITTIM.BIN (the memory card
 * screens'): all alike on the disc as it was sold, but a translation may
 * have put its letters in the first only, the one this release shows. So
 * the first goes over the others. */
#define PAD_FIRST 1496u
#define PAD_EUR 38u
#define PAD_USA 46u
#define FONT_HEAD 64u
#define TITLE_EUR 0x6D800u
#define TITLE_USA 0xD7000u
#define TITLE_SET 0x34800u
static void menus_pictures(void) {
    static const uint32_t fonts[] = {FONT_FIRST, 0x19C930u, 0x266130u};
    int oi = file_index("OPTTIM.BIN"), ti = file_index("TITTIM.BIN");
    uint32_t full = disc_files[oi].size;
    uint8_t *o = file_read(oi, full), *t = file_read(ti, disc_files[ti].size);
    if (o && pf[oi].size == (PAD_FIRST + 2 * PAD_EUR) * 2048 && full >= (PAD_FIRST + 2 * PAD_USA) * 2048) {
        uint8_t *pads = malloc(2 * PAD_EUR * 2048);
        if (pads) memcpy(pads, o + PAD_FIRST * 2048, 2 * PAD_EUR * 2048);
        for (uint32_t k = 0; pads && k < 2; k++) {
            const uint8_t *part = pads + k * PAD_EUR * 2048, *tim = part + 8;
            uint32_t cl = rd32(tim + 8);
            if (rd32(part) != 1 || rd32(part + 4) != 8 || rd32(tim) != 0x10 || cl > 4096) continue;
            uint32_t w = rd16(tim + 8 + cl + 8), h = rd16(tim + 8 + cl + 10), tl = 8 + cl + rd32(tim + 8 + cl);
            if (w * 2 < 320 || 8 + tl > PAD_EUR * 2048 || 8 + cl + 12 + (uint64_t)w * 2 * h > tl || 12 + tl + 8 + cl + 12 + 66 * h > PAD_USA * 2048) continue;
            uint8_t *d = o + (PAD_FIRST + k * PAD_USA) * 2048, *s = d + 12 + tl;
            memset(d, 0, PAD_USA * 2048);
            wr32(d, 2); wr32(d + 4, 12); wr32(d + 8, 12 + tl);
            memcpy(d + 12, tim, tl);
            memcpy(s, tim, 8 + cl);
            s += 8 + cl;
            wr32(s, 12 + 66 * h);
            wr16(s + 4, 832); wr16(s + 6, 256); wr16(s + 8, 33); wr16(s + 10, (uint16_t)h);
            for (uint32_t y = 0; y < h; y++) memcpy(s + 12 + 66 * y, tim + 8 + cl + 12 + (size_t)y * w * 2 + 254, 66);
        }
        free(pads);
        /* the last set's other pictures: the first set's are the same on the
         * disc as sold (a translation has its words there), but for the pad
         * screens and the lines 9 to 67 of two of them (tim) */
        static const struct { uint16_t from, to, n; int8_t tim; } sets[] = {
            {394, 1200, 37, -1}, {509, 1315, 40, -1}, {549, 1355, 59, 2}, {608, 1414, 6, -1}, {614, 1420, 38, -1}, {652, 1458, 38, 0},
        };
        for (size_t k = 0; k < sizeof sets / sizeof *sets; k++) {
            uint8_t *to = o + sets[k].to * 2048u, keep[59 * 320];
            uint32_t at = 0;
            if (sets[k].tim >= 0) {
                at = rd32(to + 4 + 4 * sets[k].tim);
                if (at > 30 * 2048u || rd32(to + at) != 0x10 || rd32(to + at + 8) > 2048) continue;
                at += 8 + rd32(to + at + 8) + 12;
                if (at + 68 * 320 > sets[k].n * 2048u || rd16(to + at - 4) != 160) continue;
                memcpy(keep, to + at + 9 * 320, sizeof keep);
            }
            memcpy(to, o + sets[k].from * 2048u, sets[k].n * 2048u);
            if (at) memcpy(to + at + 9 * 320, keep, sizeof keep);
        }
        const uint8_t *font = o + fonts[0];
        /* the title screen's pictures: four sets, this release showing the
         * second (a translation's menu words are there), the USA one the last */
        if (t && disc_files[ti].size >= TITLE_USA + TITLE_SET) memcpy(t + TITLE_USA, t + TITLE_EUR, TITLE_SET);
        for (int k = 1; k < 3; k++) memcpy(o + fonts[k], font, FONT_TEXELS);
        /* (packed: wherever the font is, a translation's pictures being
         * packed to other lengths before it; known by its digits' row) */
        for (uint32_t at = 0; t && at + 4 < disc_files[ti].size; at += 4) {
            uint32_t n = 0, used = 0, pn = 0, end;
            if (rd32(t + at) != FONT_HEAD + FONT_TEXELS) continue;
            uint8_t *u = lz_unpack_size(t + at, disc_files[ti].size - at, &n, &used), *pk = NULL;
            if (u && n == FONT_HEAD + FONT_TEXELS && rd32(u) == 0x10 && !memcmp(u + FONT_HEAD, font, 14 * 128) && memcmp(u + FONT_HEAD, font, FONT_TEXELS)) {
                memcpy(u + FONT_HEAD, font, FONT_TEXELS);
                pk = lz_pack(u, n, &pn);
                end = (at + used + 2047) & ~2047u;   /* in the sectors it had, over nothing else */
                int fits = pk && at + pn <= end;
                for (uint32_t i = at + used; fits && i < at + pn; i++) fits = !t[i];
                if (fits) { memset(t + at, 0, used); memcpy(t + at, pk, pn); }
                else if (at >= TITLE_USA) rt_log("disc: %05X: the memory card screens keep the disc's first font (%u bytes for %u)", (unsigned)at, (unsigned)pn, (unsigned)(end - at));
            }
            free(pk);
            free(u);
        }
        pf[oi].data = o; o = NULL;
        if (t) { pf[ti].data = t; t = NULL; }
    }
    free(o);
    free(t);
}

/* ------------------------------------------------------------ its folders, as the USA disc's */

static uint8_t *dir_rec(uint8_t *p, const char *name, int nl, uint32_t lba, uint32_t size, int folder) {
    int l = (33 + nl + 1) & ~1;
    memset(p, 0, (size_t)l);
    p[0] = (uint8_t)l;
    for (int k = 0; k < 4; k++) {
        p[2 + k] = (uint8_t)(lba >> (8 * k)); p[9 - k] = p[2 + k];
        p[10 + k] = (uint8_t)(size >> (8 * k)); p[17 - k] = p[10 + k];
    }
    p[25] = folder ? 2 : 0;
    p[28] = p[31] = 1;
    p[32] = (uint8_t)nl;
    memcpy(p + 33, name, (size_t)nl);
    return p + l;
}
static int make_dirs(void) {
    static const char *const names[] = {"", "B/", "M/", "X/", "X/VC/", "X/VC2/"};
    enum { N = sizeof names / sizeof names[0] };
    ndirs = 1 + N;
    dirs = calloc((size_t)ndirs, 2048);
    if (!dirs) return 0;
    uint8_t *v = dirs[0];
    v[0] = 1;
    memcpy(v + 1, "CD001\1", 6);
    dir_rec(v + 156, "", 1, DIR_LBA, 2048, 1);
    for (int d = 0; d < N; d++) {
        uint8_t *p = dirs[1 + d], *end = p + 2048;
        size_t dl = strlen(names[d]);
        p = dir_rec(p, "", 1, DIR_LBA + (uint32_t)d, 2048, 1);
        p = dir_rec(p, "\1", 1, DIR_LBA, 2048, 1);
        for (int k = 1; k < N; k++) {            /* folders right inside */
            const char *s = names[k];
            if (strncmp(s, names[d], dl) || !s[dl]) continue;
            const char *e = strchr(s + dl, '/');
            if (e[1]) continue;
            p = dir_rec(p, s + dl, (int)(e - s - (ptrdiff_t)dl), DIR_LBA + (uint32_t)k, 2048, 1);
        }
        for (int i = 0; i < NFILES; i++) {
            const char *s = disc_files[i].name;
            if (strncmp(s, names[d], dl) || strchr(s + dl, '/')) continue;
            char nm[64];
            int l = snprintf(nm, sizeof nm, "%s;1", s + dl);
            if (p + 34 + l > end) return 0;
            p = dir_rec(p, nm, l, disc_files[i].lba, disc_files[i].size, 0);
        }
    }
    return 1;
}

/* A sector of the disc as the USA one has it. */
int eur_disc_sector_at(uint32_t lba, uint8_t out[2352]) {
    const uint8_t *data = NULL;
    int ok = 1, i = 0, empty = 0;
    if (lba >= 16 && lba < 16u + (uint32_t)ndirs) data = dirs[lba - 16];
    else {
        static int last;                         /* (reads mostly go on in the same file) */
        for (int k = 0; k < NFILES; k++) {
            i = (last + k) % NFILES;
            if (lba - disc_files[i].lba < (disc_files[i].size + 2047) / 2048) break;
            i = -1;
        }
        if (i >= 0) {
            last = i;
            uint32_t o = lba - disc_files[i].lba;
            if (pf[i].data) data = pf[i].data + (size_t)o * 2048;
            else if (o < (pf[i].size + 2047) / 2048) ok = rd_sector(pf[i].lba + o, out);
            else empty = 1;
        } else if (lba < 16) ok = rd_sector(lba, out);
        else empty = 1;
    }
    if (data || empty) {
        memset(out, 0, 2352);
        memset(out + 1, 0xFF, 10);
        out[15] = 2;
        out[18] = out[22] = 8;                   /* (a data sector) */
        if (data) memcpy(out + 24, data, 2048);
    }
    uint32_t t = lba + 150;
    out[12] = (uint8_t)bcd(t / 4500);
    out[13] = (uint8_t)bcd(t / 75 % 60);
    out[14] = (uint8_t)bcd(t % 75);
    return ok;
}

/* The image's boot file is `boot` (SLES_027.32). */
int eur_disc_layout(EurReader read, const char *boot, char *err, size_t n) {
    eur_disc_close();
    rd_sector = read;
    uint8_t s[2352];
    if (!read(16, s)) return 0;
    walk(rd32(s + 24 + 156 + 2), rd32(s + 24 + 156 + 10), "", 0, boot);
    for (int i = 0; i < NFILES; i++)
        if (!pf[i].size) { snprintf(err, n, "%s isn't on it", disc_files[i].name); return 0; }
    if (!rebuild_all(err, n) || !make_dirs()) { if (!*err) snprintf(err, n, "there isn't enough memory"); eur_disc_close(); return 0; }
    menus_pictures();
    on = 1;
    return 1;
}

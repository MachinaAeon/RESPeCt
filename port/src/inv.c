/* RESPeCt's inventory (respect_inventory): the status screen's Items page
 * drawn by the port, in the manner of the original trilogy's: the
 * condition and the weapon held on the left, the items in a grid of
 * framed slots, the chosen one's name and commands along the bottom.
 *
 * The game's own status screen still runs underneath and does all the
 * work: what a choice here does is handed to it as the choice it would
 * have read from the pad (decomp/status_screen.c, item_check.c: the place
 * in its item list, the command in its menu), and while it carries it
 * out (its panels sliding about) the front end runs it as fast as it goes
 * (inv_busy). So using, equipping, combining and checking are the game's
 * own, sounds and all. The File and Map pages are the game's own too: the
 * picture is the game's while they're up.
 *
 * Drawn here into a canvas (0xAARRGGBB) that the front ends show: fonts
 * by stb_truetype (Anton, PT Serif: built in, title_art.c), the items'
 * pictures from the game's own, in its video memory. */
#include "inv.h"
#include "config.h"
#include "rt.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb/stb_truetype.h"
#pragma GCC diagnostic pop

extern uint16_t g_vram[512][1024];                 /* gpu.c */
int modfs_text_utf8(uint32_t addr, char *out, size_t cap);
const uint8_t *title_font_data(size_t *n);
const uint8_t *inv_serif_data(size_t *n, int bold);

/* ---- the game's ---- */
#define ITEMS_B       0x800AF580u                  /* item entries, 8 bytes: s16 id, s16 count (-1 no limit), s16 rounds' kind, s16 */
#define GLIST         0x800CF6B8u                  /* the screen's item list: places (0xFF a "Return", 0xFE empty), count +0xE0, cursor +0xE2 */
#define WEAPON_TABLE  0x800A09C8u                  /* 8 bytes per item id; +6 flags (0x10 a weapon, 0x70 has a count) */
#define SPRITES       0x800A5BF0u                  /* sprite definitions, 0x14 bytes */
#define NAME_TAB      0x800A6D5Cu                  /* name text per item id */
#define CHECK_SPRITE  0x800A6168u                  /* the Check picture's sprite */
#define MSG_SHOWN     0x800CF690u                  /* the status screen's message (Check's text), 0 none */
#define HELD          0x800A8580u                  /* the held weapon's entry */
#define HEALTH        0x800A8584u                  /* s16, 200 full */
#define POISONED      0x800A8587u

enum { ACT_ITEMS = 0, ACT_FILE = 1, ACT_MAP = 2, ACT_EQUIP = 4, ACT_USE = 5, ACT_COMBINE = 6, ACT_CHECK = 7 };

static int g_status_frame = -100, g_status_mode;   /* the status screen's last frame, its kind (1: Start's) */
static int list_frame = -100, menu_frame = -100, menu_id = -1, check_frame = -100;
static int tab;                                    /* 0 items, 1 the game's File, 2 its Map */
static int want_close;
static int snd = -1;

/* What's asked of the game, in order: a step a frame where it fits. */
enum { ST_LIST, ST_MENU, ST_CHECK_OFF };
static struct { int kind, arg; } steps[8];
static int nsteps;
static int idle_frames;                            /* frames the game has been waiting on the list with nothing asked */

static void push(int kind, int arg) {
    if (nsteps < 8) { steps[nsteps].kind = kind; steps[nsteps].arg = arg; nsteps++; }
}
static void pop(void) {
    memmove(steps, steps + 1, sizeof steps[0] * (size_t)--nsteps);
}

static int msg_box(void);
/* The status screen (Start's) is up: seen lately (it can miss frames while it loads: a weapon's sounds), not closing. */
static int checking;                               /* Check: asked for, until the list is back */
static int status_on(void) {
    if (!g_cfg.respect_inventory || g_status_mode != 1) return 0;
    if ((int)g_frame < g_status_frame || (int)g_frame - g_status_frame >= 20) return 0;
    int st = MEM_R8(0x800CF668u);                  /* its state: 3, 4 closing */
    return st != 3 && st != 4;
}

/* Leaving it (closing, or on to the game's File or Map page): the screen
 * stays covered, run fast, until the game is through its own sliding about
 * (closing: until it's gone; a page: a moment after it's asked for). */
static int closing_seen, tab_frame = -100, back_frame = -1000;
static int session;                                /* the status screen opened by Start, until the game has its request back (0x800B3D38) */
static int status_alive(void) {
    if (MEM_R32(0x800B3D38u) != 1) session = 0;
    return g_cfg.respect_inventory && session && g_status_mode == 1;
}
static int leaving(void) {
    if (!status_alive()) return 0;
    if (closing_seen) return 1;                    /* (closing: until the game has its request back; the overlay's memory goes to others meanwhile) */
    int st = MEM_R8(0x800CF668u);
    if (st == 3 || st == 4) return 1;              /* closing */
    if (tab == 1 || tab == 2) return 1;            /* asked for a page: the list going away */
    if (tab >= 4 && (int)g_frame - tab_frame < 24) return 1;   /* the page coming in */
    if (tab >= 4 && (int)g_frame - back_frame < 90) return 1;  /* (Esc on the page: on the way back to the items) */
    return 0;
}

/* After the status screen: its last picture stays up until the field is
 * drawn again (a few frames on), so the cover does too. */
static int tail_frames, tail_until = -100;
void port_inv_field_frame(void) {
    if (tail_until > (int)g_frame && --tail_frames <= 0) tail_until = (int)g_frame + 2;   /* (and the frame it's shown in) */
}

int inv_shown(void) {
    if (session && MEM_R32(0x800B3D38u) != 1 && g_cfg.respect_inventory && tab == 0) {   /* (just closed) */
        session = 0;
        tail_frames = 2;
        tail_until = (int)g_frame + 120;
    }
    if ((int)g_frame < tail_until) return 1;
    if (leaving()) return 1;
    if (!status_on()) return 0;
    return tab == 0;
}

int inv_busy(void) {
    if (!inv_shown()) return 0;
    if (leaving()) return 1;
    if (msg_box() && !nsteps) return 0;            /* (a message of the game's: the player reads it) */
    if (nsteps || want_close) return 1;
    if ((int)g_frame - check_frame < 2) return 0;   /* (the Check picture waits for the player) */
    return (int)g_frame - list_frame > 4;           /* the list not reading the pad (the game runs at 30: every other frame): something's moving */
}

void port_inv_status_frame(int mode) {
    static int running;                            /* (seen past its loading: a 3 or 4 after it is its closing) */
    int gap = (int)g_frame - g_status_frame, st = MEM_R8(0x800CF668u);
    if (!session || gap >= 20) {                   /* opened: the items, nothing asked yet */
        tab = 0;
        nsteps = 0;
        want_close = 0;
        idle_frames = 0;
        closing_seen = 0;
        running = 0;
    }
    if (st == 2) running = 1;
    if (running && (st == 3 || st == 4)) closing_seen = 1;
    g_status_frame = (int)g_frame;
    g_status_mode = mode;
    session = 1;
}

int port_inv_sound(void) {
    int s = snd;
    snd = -1;
    return inv_shown() ? s : -1;
}

int port_inv_list(int *place, int *cancel) {
    *place = 0;
    *cancel = 0;
    if (!status_on()) return 0;
    list_frame = (int)g_frame;
    if (tab != 0) { *cancel = 1; return 0; }        /* (to the top menu, for the File or Map page) */
    if (nsteps && steps[0].kind == ST_LIST) {
        *place = steps[0].arg;
        pop();
        idle_frames = 0;
        return 1;
    }
    if (nsteps && steps[0].kind == ST_MENU) nsteps = 0;   /* (the menu didn't come: the command can't be had) */
    idle_frames++;
    checking = 0;
    return 0;
}

int port_inv_menu(int menu, int *index, int *cancel) {
    *index = 0;
    *cancel = 0;
    if (!status_on()) return 0;
    menu_frame = (int)g_frame;
    menu_id = menu;
    if (menu == 0) {                               /* the top menu: Item, File, Map, Exit */
        if (want_close) return 0;
        if (tab >= 4) tab = 0;                     /* (back from the game's File or Map page: the items) */
        if (tab == 0) { *index = 0; return 1; }
        *index = tab;
        tab += 3;                                  /* (asked: 4 File, 5 Map, until the top menu is back) */
        tab_frame = (int)g_frame;
        return 1;
    }
    if (nsteps && steps[0].kind == ST_MENU) {      /* a command: its place in this menu (12-byte definitions at 0x800CF064) */
        int act = steps[0].arg;
        pop();
        uint32_t def = 0x800CF064u + (uint32_t)menu * 12u;
        int n = MEM_R8(def);
        for (int i = 0; i < n && i < 4; i++)
            if ((int16_t)MEM_R16(def + 4 + (uint32_t)i * 2) == act) { *index = i; return 1; }
        nsteps = 0;
    }
    *cancel = 1;                                   /* (nothing asked: back to the list) */
    return 0;
}

int port_inv_close(void) {
    if (!status_on() || !want_close) return 0;
    want_close = 0;
    return 1;
}

int port_inv_check(void) {
    if (!status_on()) return 0;
    check_frame = (int)g_frame;                    /* (the game reads the pad itself here: its text's pages, then put away) */
    return 0;
}

/* A message box of the game's is up (0x800BA9F4: 1 opening, 2 showing). */
static int msg_box(void) { return MEM_R32(0x800BA9F4u) != 0; }
static int inject;                                 /* frames of a confirm for the game (a click on its message) */

uint16_t inv_game_pad(uint16_t pad) {
    if (!inv_shown()) return 0;
    if (msg_box() || (int)g_frame - check_frame < 3) {   /* (a message of its own, the Check picture: the game reads the buttons) */
        if (inject > 0) { inject--; if (inject < 3) pad |= 0x4000; }
        return pad;
    }
    return 0;
}

/* The page of the message the game shows: its text cut at the page breaks,
 * the page counted as the "more" prompt (0x800BA9FC 1, 6, 7) is answered. */
static int msg_page(uint32_t text) {
    static uint32_t last_text;
    static int page, was_more;
    int pr = (int16_t)MEM_R16(0x800BA9FCu) % 100;
    if (text != last_text || !msg_box()) { last_text = text; page = 0; was_more = 0; }
    int more = pr == 1 || pr == 6 || pr == 7;
    if (was_more && !more && msg_box()) page++;
    was_more = more;
    return page;
}

/* ---- the items ---- */
typedef struct {
    int place;                                     /* in the game's list */
    int slot, id, count, rounds;                   /* entry, item, count (-1 no limit), rounds' kind */
    int weapon, counted, group;                    /* group: 0 recovery, 1 weapons & rounds, 2 keys */
    char name[64];
} Item;
static Item items[96];
static int nitems;

static int item_flags(int id) { return MEM_R8(WEAPON_TABLE + (uint32_t)id * 8u + 6u); }

/* The three lists as the game makes its list of them (n_status_ListItems):
 * a "Return" place before every 8 from the third place on. */
static void read_items(void) {
    static const struct { uint32_t list, count_off, add; int group; } L[3] = {
        {0x800B3DA0u, 0x50, 0, 0}, {0x800A8880u, 0x40, 0x50, 1}, {0x800B4BE8u, 0x50, 0x90, 2}};
    Item tmp[96];
    int n = 0, pos = 0;
    for (int l = 0; l < 3; l++) {
        int c = (int16_t)MEM_R16(L[l].list + L[l].count_off);
        for (int i = 0; i < c && n < 96; i++) {
            if (((pos - 2) & 7) == 0) pos++;
            Item *it = &tmp[n++];
            memset(it, 0, sizeof *it);
            it->place = pos++;
            it->slot = MEM_R8(L[l].list + (uint32_t)i) + (int)L[l].add;
            uint32_t e = ITEMS_B + (uint32_t)it->slot * 8u;
            it->id = (int16_t)MEM_R16(e);
            it->count = (int16_t)MEM_R16(e + 2);
            it->rounds = (int16_t)MEM_R16(e + 4);
            it->group = L[l].group;
            int f = item_flags(it->id);
            it->weapon = (f & 0x10) != 0;
            it->counted = (f & 0x70) != 0;
            uint32_t txt = MEM_R32(NAME_TAB + (uint32_t)it->id * 4u);
            if (txt >= 0x80000000u && txt < 0x80200000u) modfs_text_utf8(txt, it->name, sizeof it->name);
            for (char *q = it->name; *q; q++) if (*q == '\n') *q = ' ';
        }
    }
    nitems = 0;                                    /* shown: the weapons first, then the rest, as the game lists them */
    for (int g = 0; g < 3; g++) {
        static const int order[3] = {1, 0, 2};
        for (int i = 0; i < n; i++) if (tmp[i].group == order[g]) items[nitems++] = tmp[i];
    }
}

static int held_slot(void) {
    uint32_t a = MEM_R32(HELD);
    if (a < ITEMS_B || a >= ITEMS_B + 0xD0u * 8u) return -1;
    return (int)((a - ITEMS_B) / 8u);
}

/* A sprite of the game's (its definition: +0 8-bit, +4/+6 video memory x/y,
 * +8/+A size, +C/+E colour table x/y) as RGBA, 0 alpha where it's clear. */
typedef struct { uint32_t key; int w, h; uint32_t *px; } Pic;
static Pic pics[64];
static const Pic *sprite_pic(uint32_t def) {
    int bpp8 = MEM_R16(def) != 0;
    int vx = MEM_R16(def + 4), vy = MEM_R16(def + 6), w = MEM_R16(def + 8), h = MEM_R16(def + 10);
    int cx = MEM_R16(def + 12), cy = MEM_R16(def + 14);
    if (w <= 0 || h <= 0 || w > 256 || h > 256) return NULL;
    uint32_t key = def ^ (uint32_t)(vx << 20) ^ (uint32_t)(vy << 10) ^ (uint32_t)(cx << 4) ^ (uint32_t)cy;
    Pic *p = NULL;
    for (int i = 0; i < 64; i++) if (pics[i].key == key && pics[i].px) p = &pics[i];
    if (!p) {
        static int next;
        p = &pics[next];
        next = (next + 1) % 64;
        free(p->px);
        p->px = malloc((size_t)w * (size_t)h * 4);
        if (!p->px) return NULL;
        p->key = key;
        p->w = w;
        p->h = h;
    }
    for (int y = 0; y < h; y++)                    /* (made again each time: what's in video memory can change) */
        for (int x = 0; x < w; x++) {
            int idx;
            if (bpp8) idx = (g_vram[(vy + y) & 511][(vx + x / 2) & 1023] >> ((x & 1) * 8)) & 0xFF;
            else idx = (g_vram[(vy + y) & 511][(vx + x / 4) & 1023] >> ((x & 3) * 4)) & 0xF;
            uint16_t c = g_vram[cy & 511][(cx + idx) & 1023];
            uint32_t r = (c & 31u) * 255u / 31u, g = ((c >> 5) & 31u) * 255u / 31u, b = ((c >> 10) & 31u) * 255u / 31u;
            p->px[y * w + x] = c ? 0xFF000000u | r << 16 | g << 8 | b : 0;
        }
    return p;
}
static const Pic *item_pic(int id) { return id >= 0 && id < 0x60 ? sprite_pic(SPRITES + (uint32_t)id * 0x14u) : NULL; }

/* ---- the canvas ---- */
static uint32_t *cv;
static int cw, ch;

static inline uint32_t blend(uint32_t d, uint32_t s, unsigned a) {
    if (a >= 255) return s | 0xFF000000u;
    unsigned ia = 255 - a;
    uint32_t r = (((s >> 16) & 255) * a + ((d >> 16) & 255) * ia) / 255;
    uint32_t g = (((s >> 8) & 255) * a + ((d >> 8) & 255) * ia) / 255;
    uint32_t b = ((s & 255) * a + (d & 255) * ia) / 255;
    return 0xFF000000u | r << 16 | g << 8 | b;
}
static void rect(int x, int y, int w, int h, uint32_t c, unsigned a) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > cw ? cw : x + w, y1 = y + h > ch ? ch : y + h;
    for (int j = y0; j < y1; j++) {
        uint32_t *row = cv + (size_t)j * cw;
        for (int i = x0; i < x1; i++) row[i] = blend(row[i], c, a);
    }
}
static void frame(int x, int y, int w, int h, int t, uint32_t c, unsigned a) {
    rect(x, y, w, t, c, a);
    rect(x, y + h - t, w, t, c, a);
    rect(x, y + t, t, h - 2 * t, c, a);
    rect(x + w - t, y + t, t, h - 2 * t, c, a);
}
/* A panel: dark steel with a pale edge and a darker one inside (the trilogy's boxes). */
static void panel(int x, int y, int w, int h, int lit, int s) {
    int t = s > 1 ? s / 2 + 1 : 1;
    rect(x, y, w, h, 0x0D1017, 255);
    for (int j = 0; j < h; j += 2) rect(x, y + j, w, 1, 0x161B24, (unsigned)(40 - 30 * j / (h ? h : 1)));   /* a faint sheen down it */
    frame(x, y, w, h, t, lit ? 0xE8EBF0 : 0x5A6270, 255);
    frame(x + t, y + t, w - 2 * t, h - 2 * t, 1, 0x05070A, 200);
}
/* A picture scaled into a box (keeping its shape; smooth), dimmed by a 0-255. */
static void picture(const Pic *p, int bx, int by, int bw, int bh, unsigned a) {
    if (!p || bw <= 0 || bh <= 0) return;
    double k = (double)bw / p->w < (double)bh / p->h ? (double)bw / p->w : (double)bh / p->h;
    int w = (int)(p->w * k), h = (int)(p->h * k), x0 = bx + (bw - w) / 2, y0 = by + (bh - h) / 2;
    for (int y = 0; y < h; y++) {
        int yy = y0 + y;
        if (yy < 0 || yy >= ch) continue;
        double sy = (y + 0.5) / k - 0.5;
        int iy = (int)floor(sy);
        double fy = sy - iy;
        for (int x = 0; x < w; x++) {
            int xx = x0 + x;
            if (xx < 0 || xx >= cw) continue;
            double sx = (x + 0.5) / k - 0.5;
            int ix = (int)floor(sx);
            double fx = sx - ix;
            double acc[4] = {0, 0, 0, 0};
            for (int q = 0; q < 4; q++) {
                int px = ix + (q & 1), py = iy + (q >> 1);
                if (px < 0) px = 0;
                if (py < 0) py = 0;
                if (px >= p->w) px = p->w - 1;
                if (py >= p->h) py = p->h - 1;
                uint32_t c = p->px[py * p->w + px];
                double wgt = ((q & 1) ? fx : 1 - fx) * ((q >> 1) ? fy : 1 - fy), al = (c >> 24) / 255.0 * wgt;
                acc[0] += ((c >> 16) & 255) * al;
                acc[1] += ((c >> 8) & 255) * al;
                acc[2] += (c & 255) * al;
                acc[3] += al;
            }
            if (acc[3] <= 0.01) continue;
            uint32_t c = (uint32_t)(acc[0] / acc[3]) << 16 | (uint32_t)(acc[1] / acc[3]) << 8 | (uint32_t)(acc[2] / acc[3]);
            uint32_t *d = cv + (size_t)yy * cw + xx;
            *d = blend(*d, c, (unsigned)(acc[3] * a));
        }
    }
}

/* Text: three faces, glyphs kept as they're made. */
enum { F_TITLE, F_SERIF, F_SERIF_BOLD };
static stbtt_fontinfo faces[3];
static int faces_ok[3];
static void fonts_init(void) {
    static int done;
    if (done) return;
    done = 1;
    size_t n;
    const uint8_t *d = title_font_data(&n);
    faces_ok[F_TITLE] = stbtt_InitFont(&faces[F_TITLE], d, stbtt_GetFontOffsetForIndex(d, 0));
    d = inv_serif_data(&n, 0);
    faces_ok[F_SERIF] = stbtt_InitFont(&faces[F_SERIF], d, stbtt_GetFontOffsetForIndex(d, 0));
    d = inv_serif_data(&n, 1);
    faces_ok[F_SERIF_BOLD] = stbtt_InitFont(&faces[F_SERIF_BOLD], d, stbtt_GetFontOffsetForIndex(d, 0));
}
typedef struct { int face, px, cp; int w, h, xo, yo, adv; unsigned char *bm; } Glyph;
static Glyph gcache[1024];
static const Glyph *glyph(int face, int px, int cp) {
    unsigned hsh = ((unsigned)cp * 31u + (unsigned)px * 7u + (unsigned)face * 131u) & 1023u;
    for (int k = 0; k < 8; k++) {
        Glyph *g = &gcache[(hsh + (unsigned)k) & 1023u];
        if (g->bm && g->face == face && g->px == px && g->cp == cp) return g;
        if (!g->bm || k == 7) {
            free(g->bm);
            stbtt_fontinfo *f = &faces[face];
            float sc = stbtt_ScaleForPixelHeight(f, (float)px);
            int adv, lsb;
            stbtt_GetCodepointHMetrics(f, cp, &adv, &lsb);
            g->bm = stbtt_GetCodepointBitmap(f, sc, sc, cp, &g->w, &g->h, &g->xo, &g->yo);
            if (!g->bm) { g->bm = calloc(1, 1); g->w = g->h = 0; }
            g->adv = (int)(adv * sc + 0.5f);
            g->face = face;
            g->px = px;
            g->cp = cp;
            return g;
        }
    }
    return NULL;
}
static int next_cp(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    int c = p[0], n = 1;
    if (c >= 0xF0) { c = ((p[0] & 7) << 18) | ((p[1] & 63) << 12) | ((p[2] & 63) << 6) | (p[3] & 63); n = 4; }
    else if (c >= 0xE0) { c = ((p[0] & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); n = 3; }
    else if (c >= 0xC0) { c = ((p[0] & 31) << 6) | (p[1] & 63); n = 2; }
    *s += n;
    return c;
}
static int text_w(int face, int px, const char *s) {
    if (!faces_ok[face]) return 0;
    int w = 0;
    while (*s) { int c = next_cp(&s); const Glyph *g = glyph(face, px, c); if (g) w += g->adv; }
    return w;
}
/* Text with its top at y; align 0 left, 1 centre, 2 right of x. Letter spacing sp. */
static int text(int face, int px, int x, int y, int align, uint32_t col, unsigned a, int sp, const char *s) {
    if (!faces_ok[face] || !*s) return 0;
    int w = text_w(face, px, s);
    for (const char *q = s; *q; ) { next_cp(&q); w += sp; }
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    stbtt_fontinfo *f = &faces[face];
    int asc, desc, gap;
    stbtt_GetFontVMetrics(f, &asc, &desc, &gap);
    int base = y + (int)(asc * stbtt_ScaleForPixelHeight(f, (float)px) + 0.5f);
    int pen = x;
    while (*s) {
        int c = next_cp(&s);
        const Glyph *g = glyph(face, px, c);
        if (!g) continue;
        for (int j = 0; j < g->h; j++) {
            int yy = base + g->yo + j;
            if (yy < 0 || yy >= ch) continue;
            for (int i = 0; i < g->w; i++) {
                int xx = pen + g->xo + i;
                if (xx < 0 || xx >= cw) continue;
                unsigned v = g->bm[j * g->w + i];
                if (v) { uint32_t *d = cv + (size_t)yy * cw + xx; *d = blend(*d, col, v * a / 255); }
            }
        }
        pen += g->adv + sp;
    }
    return w;
}
/* The text cut to fit w pixels (with an ellipsis). */
static void fit(int face, int px, const char *s, int w, char *out, size_t n) {
    snprintf(out, n, "%s", s);
    if (text_w(face, px, out) <= w) return;
    size_t len = strlen(out);
    while (len > 0) {
        do len--; while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80);
        snprintf(out + len, n - len, "\xE2\x80\xA6");
        if (text_w(face, px, out) <= w) return;
    }
}

/* A paragraph in a box w wide from (x, y): its words wrapped; the lines' height lh. Returns the height used. */
static int para(int face, int px, int x, int y, int w, int lh, uint32_t col, const char *s, int max_lines) {
    char line[400] = "", word[200];
    int lines = 0;
    const char *q = s;
    while (*q && lines < max_lines) {
        while (*q == ' ' || *q == '\n') q++;
        int n = 0;
        while (*q && *q != ' ' && *q != '\n' && n < 199) word[n++] = *q++;
        word[n] = 0;
        if (!n) break;
        char test[600];
        snprintf(test, sizeof test, "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] && text_w(face, px, test) > w) {
            text(face, px, x, y + lines * lh, 0, col, 255, 0, line);
            lines++;
            snprintf(line, sizeof line, "%s", word);
        } else snprintf(line, sizeof line, "%s", test);
    }
    if (line[0] && lines < max_lines) { text(face, px, x, y + lines * lh, 0, col, 255, 0, line); lines++; }
    return lines * lh;
}

/* The page of the game's message now up (Check's words...). */
static void msg_text(char *out, size_t n) {
    out[0] = 0;
    uint32_t msg = MEM_R32(MSG_SHOWN);
    if (msg < 0x80000000u || msg >= 0x80200000u) return;
    char t[1200];
    modfs_text_utf8(msg, t, sizeof t);
    int page = msg_page(msg);
    char *p = t;
    for (int k = 0; k < page; k++) { char *f = strchr(p, '\f'); if (!f) break; p = f + 1; }
    char *f = strchr(p, '\f');
    if (f) *f = 0;
    while (*p == '\n') p++;
    snprintf(out, n, "%s", p);
}

/* ---- the page ---- */
static int sel, top;                               /* the chosen item (in items[]), the first row shown */
static int combine_from = -1;                      /* Combine: the first item (place), choosing the second */
static int hover = -1, hover_btn = -1, hover_tab = -1;
static int drag_from = -1, drag_x, drag_y, dragging;
static int sb_drag = -1;
static uint32_t last_click_ms, last_click_item = 0xFFFFFFFFu;
static int px_ptr = -1, py_ptr = -1;
#define COLS 2
#define ROWS 4

typedef struct { int x, y, w, h; } Box;
static Box tile_box[COLS * ROWS], btn_box[4], tab_box[3], track_box, thumb_box, grid_box;
static int btn_act[4], nbtn;

static int rows_total(void) { return (nitems + COLS - 1) / COLS; }

static void keep_in_view(void) {
    if (nitems <= 0) { sel = 0; top = 0; return; }
    if (sel >= nitems) sel = nitems - 1;
    if (sel < 0) sel = 0;
    int r = sel / COLS;
    if (r < top) top = r;
    if (r >= top + ROWS) top = r - ROWS + 1;
    int maxtop = rows_total() - ROWS;
    if (maxtop < 0) maxtop = 0;
    if (top > maxtop) top = maxtop;
    if (top < 0) top = 0;
}

#define ACT_BACK 99
static void actions_for(const Item *it) {
    nbtn = 0;
    if (!it) return;
    if (combine_from >= 0) { btn_act[nbtn++] = ACT_COMBINE; btn_act[nbtn++] = ACT_BACK; return; }
    if (it->group == 1 && it->weapon) btn_act[nbtn++] = ACT_EQUIP;
    else btn_act[nbtn++] = ACT_USE;
    btn_act[nbtn++] = ACT_COMBINE;
    btn_act[nbtn++] = ACT_CHECK;
}
static const char *act_name(int a) {
    return a == ACT_EQUIP ? "EQUIP" : a == ACT_USE ? "USE" : a == ACT_COMBINE ? "COMBINE" : a == ACT_CHECK ? "CHECK" : a == ACT_BACK ? "BACK" : "";
}

/* A command on the chosen item, handed to the game. */
static void act(int a) {
    if (a == ACT_BACK) { combine_from = -1; snd = 3; return; }
    if (nsteps || nitems <= 0) return;
    const Item *it = &items[sel];
    if (a == ACT_COMBINE) {
        if (combine_from < 0) { combine_from = it->place; snd = 2; return; }
        if (combine_from == it->place) { combine_from = -1; snd = 3; return; }
        push(ST_LIST, combine_from);               /* the first item, Combine, then the second */
        push(ST_MENU, ACT_COMBINE);
        push(ST_LIST, it->place);
        combine_from = -1;
        return;
    }
    combine_from = -1;
    if (a == ACT_EQUIP && it->slot == held_slot()) { snd = 4; return; }
    push(ST_LIST, it->place);
    push(ST_MENU, a);
    if (a == ACT_CHECK) checking = 1;
}
static void primary(void) {
    if (nitems <= 0) return;
    if (combine_from >= 0) { act(ACT_COMBINE); return; }
    const Item *it = &items[sel];
    act(it->group == 1 && it->weapon ? ACT_EQUIP : ACT_USE);
}

static int in_box(const Box *b, int x, int y) { return x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h; }
static int tile_at(int x, int y) {
    for (int k = 0; k < COLS * ROWS; k++) {
        int i = (top + k / COLS) * COLS + k % COLS;
        if (i < nitems && in_box(&tile_box[k], x, y)) return i;
    }
    return -1;
}

static uint32_t now_ms(void) { return (uint32_t)(g_frame * 1000u / 60u); }

void inv_input(const InvInput *in) {
    static uint16_t prev = 0xFFFF;
    static int left_was, right_was;
    static uint16_t held_press;                    /* (presses kept while the game is busy, for when it's done) */
    if (!inv_shown()) { prev = 0xFFFF; left_was = right_was = 0; held_press = 0; return; }
    held_press |= in->pad & (uint16_t)~prev;
    prev = in->pad;
    int lclick = in->left && !left_was, lrel = !in->left && left_was, rclick = in->right && !right_was;
    left_was = in->left;
    right_was = in->right;
    px_ptr = in->x;
    py_ptr = in->y;
    if ((checking || msg_box()) && (lclick || rclick) && !inject) inject = 6;   /* (a click: the game's confirm, a moment later) */
    if (checking || msg_box()) held_press = 0;
    if (inv_busy() || checking || msg_box()) return;   /* (Check and the game's messages read the pad themselves) */
    uint16_t press = held_press;
    held_press = 0;
    int was = sel;
    if (press & 0x0010) { if (sel >= COLS) sel -= COLS; }             /* up */
    if (press & 0x0040) { if (sel + COLS < nitems) sel += COLS; }     /* down */
    if (press & 0x0080) { if (sel % COLS) sel--; }                    /* left */
    if (press & 0x0020) { if (sel % COLS < COLS - 1 && sel + 1 < nitems) sel++; }   /* right */
    if (sel != was) { keep_in_view(); snd = 0; }
    if (press & 0x4000) primary();                                    /* Cross: use / equip */
    if (press & 0x8000) act(ACT_COMBINE);                             /* Square: combine */
    if (press & 0x1000) act(ACT_CHECK);                               /* Triangle: check */
    if (press & 0x2000) {                                             /* Circle: back (a combine), else close */
        if (combine_from >= 0) { combine_from = -1; snd = 3; }
        else { want_close = 1; snd = 3; }
    }
    if (press & 0x0008) { want_close = 1; snd = 3; }                  /* Start: close */
    if (in->wheel) {
        top -= in->wheel;
        int maxtop = rows_total() - ROWS;
        if (top > maxtop) top = maxtop;
        if (top < 0) top = 0;
    }
    /* the pointer */
    int x = in->x, y = in->y;
    int h = x >= 0 ? tile_at(x, y) : -1;
    hover = h;
    hover_btn = -1;
    for (int b = 0; b < nbtn; b++) if (x >= 0 && in_box(&btn_box[b], x, y)) hover_btn = b;
    hover_tab = -1;
    for (int t = 0; t < 3; t++) if (x >= 0 && in_box(&tab_box[t], x, y)) hover_tab = t;
    if (sb_drag >= 0) {
        if (!in->left) sb_drag = -1;
        else {
            int room = track_box.h - thumb_box.h, maxtop = rows_total() - ROWS;
            if (room > 0 && maxtop > 0) top = ((y - sb_drag - track_box.y) * maxtop + room / 2) / room;
            if (top < 0) top = 0;
            if (top > maxtop) top = maxtop;
        }
        return;
    }
    if (lclick) {
        if (hover_tab >= 0) {
            if (hover_tab == 1 || hover_tab == 2) { tab = hover_tab; snd = 2; combine_from = -1; }
            return;
        }
        if (hover_btn >= 0) { act(btn_act[hover_btn]); return; }
        if (track_box.w && x >= track_box.x - track_box.w && x < track_box.x + track_box.w * 2 && y >= track_box.y && y < track_box.y + track_box.h) {
            if (y >= thumb_box.y && y < thumb_box.y + thumb_box.h) sb_drag = y - thumb_box.y;
            else top += y < thumb_box.y ? -ROWS : ROWS;
            int maxtop = rows_total() - ROWS;
            if (top > maxtop) top = maxtop;
            if (top < 0) top = 0;
            return;
        }
        if (h >= 0) {
            if (h != sel) snd = 0;
            sel = h;
            uint32_t t = now_ms();
            if (last_click_item == (uint32_t)h && t - last_click_ms < 400) { primary(); last_click_item = 0xFFFFFFFFu; }
            else { last_click_ms = t; last_click_item = (uint32_t)h; }
            drag_from = h;
            drag_x = x;
            drag_y = y;
            dragging = 0;
        }
    }
    if (in->left && drag_from >= 0 && !dragging && (abs(x - drag_x) > 6 || abs(y - drag_y) > 6)) dragging = 1;
    if (lrel) {
        if (dragging && h >= 0 && h != drag_from) {   /* one item dropped on another: combine them */
            sel = drag_from;
            combine_from = -1;
            act(ACT_COMBINE);
            sel = h;
            act(ACT_COMBINE);
        }
        drag_from = -1;
        dragging = 0;
    }
    if (rclick) {                                  /* right click: back from a combine, else close */
        if (combine_from >= 0) { combine_from = -1; snd = 3; }
        else { want_close = 1; snd = 3; }
    }
}

/* The condition monitor's trace. */
static void ecg(int x, int y, int w, int h, uint32_t col, int s, int speed) {
    static const int shape[] = {0, 0, 0, 0, 0, 1, -2, 9, -7, 2, 0, 0, 0, 1, 2, 1, 0, 0, 0, 0};
    int n = (int)(sizeof shape / sizeof shape[0]);
    int t = s > 1 ? s : 1;
    int head = (int)((g_frame * (unsigned)speed) % (unsigned)w);
    int prevy = y + h / 2;
    for (int i = 0; i < w; i++) {
        double f = (double)(i % (w / 2)) / (w / 2) * n;
        int k = (int)f;
        double fr = f - k;
        double v = shape[k % n] * (1 - fr) + shape[(k + 1) % n] * fr;
        int yy = y + h / 2 - (int)(v * h / 22);
        int age = (head - i + w) % w;
        unsigned a = age < w * 3 / 4 ? (unsigned)(255 - age * 255 / (w * 3 / 4)) : 0;
        if (a) {
            int y0 = prevy < yy ? prevy : yy, y1 = prevy < yy ? yy : prevy;
            rect(x + i, y0, t, y1 - y0 + t, col, a);
        }
        prevy = yy;
    }
}

static Box ecg_box;
static uint32_t ecg_col;
static int ecg_speed, ecg_live;
static void render_page(int w, int h) {
    /* layout: a 16:9 stage, centred */
    int sw = w, sh = w * 9 / 16;
    if (sh > h) { sh = h; sw = h * 16 / 9; }
    int ox = (w - sw) / 2, oy = (h - sh) / 2;
    double s = sh / 720.0;
#define S(v) ((int)((v) * s + 0.5))
    int si = S(1) > 1 ? S(1) : 1;
    for (int j = 0; j < h; j++) {                  /* the backdrop: near black, a little lighter in the middle */
        int d = abs(j - h / 2) * 255 / (h / 2 + 1);
        uint32_t c = (uint32_t)(10 - d * 6 / 255) * 0x010101u + 0x000102u;
        uint32_t *row = cv + (size_t)j * w;
        for (int i = 0; i < w; i++) row[i] = 0xFF000000u | c;
    }
    const Item *cur = nitems ? &items[sel] : NULL;
    int held = held_slot();
    /* the tabs */
    static const char *tabs[3] = {"ITEM", "FILE", "MAP"};
    int tx = ox + sw - S(48);
    for (int t = 2; t >= 0; t--) {
        int tw = S(118), th = S(40);
        tx -= tw;
        tab_box[t] = (Box){tx, oy + S(32), tw, th};
        int on = t == 0;
        rect(tx, oy + S(32), tw, th, on ? 0x2A303C : 0x0D1017, 255);
        frame(tx, oy + S(32), tw, th, si, on ? 0xE8EBF0 : hover_tab == t ? 0xB0B6C2 : 0x5A6270, 255);
        text(F_TITLE, S(22), tx + tw / 2, oy + S(39), 1, on ? 0xFFFFFF : hover_tab == t ? 0xD8DCE4 : 0x8A919E, 255, S(3), tabs[t]);
        tx -= S(6);
    }
    /* the condition */
    int lx = ox + S(48), ly = oy + S(96), lw = S(380);
    panel(lx, ly, lw, S(250), 0, si);
    text(F_TITLE, S(20), lx + S(18), ly + S(12), 0, 0x8A919E, 255, S(3), "CONDITION");
    int hp = (int16_t)MEM_R16(HEALTH), poison = MEM_R8(POISONED) != 0;
    const char *cond = poison ? "POISON" : hp < 45 ? "DANGER" : hp < 105 ? "CAUTION" : "FINE";
    uint32_t ccol = poison ? 0xB26CFF : hp < 45 ? 0xFF3A3A : hp < 105 ? 0xF0C040 : 0x3FD35A;
    rect(lx + S(18), ly + S(48), lw - S(36), S(140), 0x050807, 255);
    for (int gx = 0; gx < lw - S(36); gx += S(20)) rect(lx + S(18) + gx, ly + S(48), 1, S(140), 0x0E2A14, 255);
    for (int gy = 0; gy < S(140); gy += S(20)) rect(lx + S(18), ly + S(48) + gy, lw - S(36), 1, 0x0E2A14, 255);
    ecg_box = (Box){lx + S(18), ly + S(56), lw - S(36), S(124)};   /* (its trace drawn each frame, over this) */
    ecg_col = ccol;
    ecg_speed = hp < 45 ? 5 : hp < 105 ? 4 : 3;
    ecg_live = 1;
    text(F_TITLE, S(34), lx + S(20), ly + S(196), 0, ccol, 255, S(4), cond);
    /* the weapon held */
    int ey = ly + S(266);
    panel(lx, ey, lw, S(150), 1, si);
    text(F_TITLE, S(18), lx + S(18), ey + S(10), 0, 0x8A919E, 255, S(3), "EQUIPPED");
    const Item *hw = NULL;
    for (int i = 0; i < nitems; i++) if (items[i].slot == held) hw = &items[i];
    if (hw) {
        picture(item_pic(hw->id), lx + S(14), ey + S(40), S(190), S(96), 255);
        char nm[64];
        fit(F_SERIF, S(24), hw->name, lw - S(228), nm, sizeof nm);
        text(F_SERIF, S(24), lx + S(218), ey + S(52), 0, 0xE8EBF0, 255, 0, nm);
        if (hw->counted && hw->count >= 0) {
            char c[16];
            snprintf(c, sizeof c, "%d", hw->count);
            text(F_TITLE, S(34), lx + S(218), ey + S(86), 0, 0xC8E05A, 255, S(2), c);
        } else if (hw->count < 0) text(F_SERIF_BOLD, S(38), lx + S(218), ey + S(82), 0, 0xC8E05A, 255, 0, "\xE2\x88\x9E");
    } else text(F_SERIF, S(22), lx + S(18), ey + S(64), 0, 0x6A707C, 255, 0, "Nothing equipped");
    /* the items */
    int gx0 = lx + lw + S(28), gy0 = ly, gw = ox + sw - S(48) - gx0 - S(22), gh = S(416);
    grid_box = (Box){gx0, gy0, gw, gh};
    int gap = S(10), tw2 = (gw - gap) / COLS, th2 = (gh - gap * (ROWS - 1)) / ROWS;
    for (int k = 0; k < COLS * ROWS; k++) {
        int r = k / COLS, c = k % COLS, i = (top + r) * COLS + c;
        int x = gx0 + c * (tw2 + gap), y = gy0 + r * (th2 + gap);
        tile_box[k] = (Box){x, y, tw2, th2};
        if (i >= nitems) {
            rect(x, y, tw2, th2, 0x090B0F, 255);
            frame(x, y, tw2, th2, si, 0x262B34, 255);
            continue;
        }
        const Item *it = &items[i];
        int on = i == sel, picked = combine_from == it->place;
        panel(x, y, tw2, th2, on, on ? S(3) : si);
        if (hover == i && !on) frame(x, y, tw2, th2, si, 0x9AA1AE, 255);
        if (picked) frame(x + S(4), y + S(4), tw2 - S(8), th2 - S(8), si * 2, 0xC8E05A, 255);
        int pw = S(150);                           /* (the pictures in a column of their own: the names in line) */
        picture(item_pic(it->id), x + S(10), y + S(8), pw, th2 - S(16), (dragging && drag_from == i) ? 110 : 255);
        char nm[64];
        int nx = x + S(10) + pw + S(12);
        fit(F_SERIF, S(23), it->name, x + tw2 - nx - S(54), nm, sizeof nm);
        text(F_SERIF, S(23), nx, y + th2 / 2 - S(15), 0, on ? 0xFFFFFF : 0xC9CED8, 255, 0, nm);
        if (it->counted && it->count != 0) {
            char cnum[16];
            if (it->count < 0) text(F_SERIF_BOLD, S(30), x + tw2 - S(14), y + th2 / 2 - S(20), 2, 0xC8E05A, 255, 0, "\xE2\x88\x9E");
            else {
                snprintf(cnum, sizeof cnum, "%d", it->count);
                text(F_TITLE, S(26), x + tw2 - S(14), y + th2 / 2 - S(16), 2, 0xC8E05A, 255, S(1), cnum);
            }
        }
        if (it->slot == held) text(F_TITLE, S(15), x + tw2 - S(12), y + S(6), 2, 0xE6BE5A, 255, S(2), "E");
    }
    /* the scroll bar */
    track_box.w = 0;
    if (rows_total() > ROWS) {
        int bw = S(8) > 3 ? S(8) : 3;
        track_box = (Box){gx0 + gw + S(10), gy0, bw, gh};
        int tht = gh * ROWS / rows_total();
        if (tht < S(40)) tht = S(40);
        int maxtop = rows_total() - ROWS;
        thumb_box = (Box){track_box.x, gy0 + (gh - tht) * top / (maxtop ? maxtop : 1), bw, tht};
        rect(track_box.x, track_box.y, bw, gh, 0x161A22, 255);
        frame(track_box.x, track_box.y, bw, gh, 1, 0x3A414D, 255);
        rect(thumb_box.x, thumb_box.y, bw, tht, sb_drag >= 0 ? 0xE8EBF0 : 0x9AA1AE, 255);
    }
    /* the strip: the chosen item and its commands */
    int by = oy + S(540), bh = S(120), bx = lx, bwid = ox + sw - S(48) - lx;
    panel(bx, by, bwid, bh, 0, si);
    actions_for(cur);
    if (cur) {
        char nm[96];
        if (combine_from >= 0) {
            const char *a = "";
            for (int i = 0; i < nitems; i++) if (items[i].place == combine_from) a = items[i].name;
            snprintf(nm, sizeof nm, "Combine %s with\xE2\x80\xA6", a);
        } else snprintf(nm, sizeof nm, "%s", cur->name);
        char f[96];
        fit(F_SERIF_BOLD, S(30), nm, bwid - S(560), f, sizeof f);
        text(F_SERIF_BOLD, S(30), bx + S(24), by + S(18), 0, 0xFFFFFF, 255, 0, f);
        char info[96] = "";
        if (combine_from >= 0) snprintf(info, sizeof info, "Choose the second item, or press back to stop.");
        else if (cur->weapon && cur->count >= 0) snprintf(info, sizeof info, "%d round%s loaded%s", cur->count, cur->count == 1 ? "" : "s", cur->slot == held ? " \xC2\xB7 equipped" : "");
        else if (cur->weapon) snprintf(info, sizeof info, "Unlimited%s", cur->slot == held ? " \xC2\xB7 equipped" : "");
        else if (cur->counted && cur->count > 0) snprintf(info, sizeof info, "%d left", cur->count);
        else if (cur->group == 2) snprintf(info, sizeof info, "Key item");
        else if (cur->group == 0) snprintf(info, sizeof info, "Recovery");
        text(F_SERIF, S(21), bx + S(24), by + S(66), 0, 0x9AA1AE, 255, 0, info);
        int x = bx + bwid - S(24);
        for (int b = nbtn - 1; b >= 0; b--) {
            const char *n = act_name(btn_act[b]);
            int w2 = text_w(F_TITLE, S(22), n) + S(3) * (int)strlen(n) + S(36);
            x -= w2;
            btn_box[b] = (Box){x, by + S(36), w2, S(48)};
            int on = b == 0, hv = hover_btn == b;
            rect(x, by + S(36), w2, S(48), hv ? 0x2A303C : 0x10141B, 255);
            frame(x, by + S(36), w2, S(48), si, on || hv ? 0xE8EBF0 : 0x5A6270, 255);
            text(F_TITLE, S(22), x + w2 / 2, by + S(45), 1, on || hv ? 0xFFFFFF : 0x9AA1AE, 255, S(3), n);
            x -= S(10);
        }
    } else {
        text(F_SERIF, S(24), bx + S(24), by + S(44), 0, 0x6A707C, 255, 0, "You're not carrying anything.");
        nbtn = 0;
    }
    /* the keys */
    text(F_SERIF, S(17), ox + S(48), oy + S(676), 0, 0x6A707C, 255, 0,
         "Enter or double-click: use / equip     C, or drag onto another item: combine     X: check     Esc or right-click: back     Tab: close");
    /* Check: the game's picture of it, and its words */
    if (checking || (int)g_frame - check_frame < 2) {
        ecg_live = 0;
        ecg(ecg_box.x, ecg_box.y, ecg_box.w, ecg_box.h, ecg_col, S(3), ecg_speed);
        rect(0, 0, w, h, 0x000000, 190);
        const Pic *p = (int)g_frame - check_frame < 3 ? sprite_pic(CHECK_SPRITE) : NULL;
        int pw = S(600), ph = p ? pw * p->h / p->w : S(380);
        if (ph > S(400)) { ph = S(400); pw = p ? ph * p->w / p->h : pw; }
        int px0 = ox + (sw - pw) / 2, py0 = oy + S(60);
        panel(px0 - S(12), py0 - S(12), pw + S(24), ph + S(24), 1, si);
        if (p) picture(p, px0, py0, pw, ph, 255);
        char t[400] = "";
        msg_text(t, sizeof t);
        int my = py0 + ph + S(36);
        panel(ox + S(200), my, sw - S(400), S(150), 0, si);
        para(F_SERIF, S(26), ox + S(230), my + S(20), sw - S(460), S(36), 0xE8EBF0, t, 3);
    }
    /* the item being dragged */
    if (dragging && drag_from >= 0 && drag_from < nitems && px_ptr >= 0) {
        const Pic *p = item_pic(items[drag_from].id);
        picture(p, px_ptr - S(60), py_ptr - S(24), S(120), S(48), 200);
    }
    /* a message of the game's (a command that can't be done...) */
    if (msg_box() && !checking && (int)g_frame - check_frame >= 2) {
        char t[400] = "";
        msg_text(t, sizeof t);
        if (t[0]) {
            ecg_live = 0;
            ecg(ecg_box.x, ecg_box.y, ecg_box.w, ecg_box.h, ecg_col, S(3), ecg_speed);
            rect(0, 0, w, h, 0x000000, 150);
            int my = oy + S(270);
            panel(ox + S(200), my, sw - S(400), S(150), 1, si);
            para(F_SERIF, S(26), ox + S(230), my + S(20), sw - S(460), S(36), 0xE8EBF0, t, 3);
        }
    }
#undef S
}

/* The page is drawn again only when something on it changed (into base);
 * each frame it's copied out and the condition's trace drawn over it. */
static uint32_t *base;
const uint32_t *inv_render(int w, int h, int *dirty) {
    if (dirty) *dirty = 1;
    if (!inv_shown() || w <= 0 || h <= 0) return NULL;
    fonts_init();
    if (w != cw || h != ch || !cv || !base) {
        free(cv);
        free(base);
        cv = malloc((size_t)w * (size_t)h * 4);
        base = malloc((size_t)w * (size_t)h * 4);
        if (!cv || !base) { free(cv); free(base); cv = base = NULL; return NULL; }
        cw = w;
        ch = h;
    }
    read_items();
    if (sel >= nitems) sel = nitems > 0 ? nitems - 1 : 0;
    {   /* (the rows shown: in range; the wheel and the bar scroll freely, the keys keep the chosen one in sight) */
        int maxtop = rows_total() - ROWS;
        if (top > maxtop) top = maxtop;
        if (top < 0) top = 0;
    }
    uint32_t sig = 2166136261u;                    /* what the page shows */
#define MIX(v) (sig = (sig ^ (uint32_t)(v)) * 16777619u)
    MIX(w); MIX(h); MIX(nitems); MIX(sel); MIX(top); MIX(hover); MIX(hover_btn); MIX(hover_tab); MIX(combine_from);
    MIX(held_slot()); MIX(checking); MIX((int)g_frame - check_frame < 3); MIX(msg_box()); MIX(sb_drag);
    MIX(dragging); if (dragging) { MIX(px_ptr); MIX(py_ptr); }
    MIX((int16_t)MEM_R16(HEALTH)); MIX(MEM_R8(POISONED)); MIX(MEM_R32(MSG_SHOWN)); MIX(MEM_R16(0x800BA9FCu));
    for (int i = 0; i < nitems; i++) { MIX(items[i].id); MIX(items[i].count); MIX(items[i].slot); }
#undef MIX
    static uint32_t last_sig;
    static int last_check_pic;
    int check_pic = (int)g_frame - check_frame < 3;
    if (sig != last_sig || check_pic != last_check_pic || ((int)g_frame & 15) == 0) {   /* (and now and then: the pictures can arrive late) */
        uint32_t *keep = cv;
        cv = base;
        render_page(w, h);
        cv = keep;
        last_sig = sig;
        last_check_pic = check_pic;
    }
    memcpy(cv, base, (size_t)w * (size_t)h * 4);
    if (ecg_live) {
        double s = (h < w * 9 / 16 ? h : w * 9 / 16) / 720.0;
        ecg(ecg_box.x, ecg_box.y, ecg_box.w, ecg_box.h, ecg_col, (int)(3 * s + 0.5), ecg_speed);
    }
    return cv;
}

/* The status screen is on the game's own File or Map page (Esc: the
 * game's back, the cover up again for the way back). */
int inv_status_page(void) { return status_on() && tab != 0; }
void inv_page_back(void) { if (tab >= 4) back_frame = (int)g_frame; }

/* Esc (or the like) on the inventory: back from a combine, else close it. */
void inv_back(void) {
    if (!inv_shown()) return;
    if (checking) return;
    if (combine_from >= 0) { combine_from = -1; snd = 3; }
    else { want_close = 1; snd = 3; }
}

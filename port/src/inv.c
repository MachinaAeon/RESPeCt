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
#include "smooth.h"
#include "inv.h"
#include "lang.h"
#include "config.h"
#include "disc_eur.h"
#include "rt.h"
#include "render.h"                               /* (RPrim: a page's HD picture looked up as if drawn, texpack.c) */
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
int modfs_chars(void);
/* The port's inventory writes the disc's words in its own fonts: with a
 * translation whose letters it doesn't know (no mod's CHARS.txt says them)
 * the game's inventory is shown, in the disc's font. */
static int own_inventory(void) { return g_cfg.respect_inventory && (eur_disc_translation() != EUR_OTHER || modfs_chars()); }
const uint8_t *hud_art_data(const char *name, size_t *n);   /* hud_art.c */
const uint8_t *hud_font_data(size_t *n);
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
static int tab;                                    /* the page wanted: 0 items, 1 files (RESPeCt's, the game's file viewer underneath), 2 the game's map */
static int drop_presses;                           /* (presses kept while busy: dropped, the game's back from the map was one) */
static int on_map, map_frame = -100, map_next;   /* (map_next: the page after the map, a tab clicked on it) */               /* the game's map chosen (and when), until its top menu is back */
static int files_frame = -100, page_frame = -100;  /* the file viewer's last frames waiting: on its list (mode 6), on a page */
static int file_sel, file_top, file_sel_frame;    /* the file chosen (in the list of those found), the first row shown, when */
static int file_open = -1, page_want;              /* the file whose pages are up (-1 none), a page turn asked (+1 / -1) */
static int page_no, page_count;                    /* its page, of */
static uint32_t page_panel;                        /* the viewer's page (a panel: a sprite's definition at its start) */
#define FILE_SETTLE 8                              /* (frames on a file before its pages are opened) */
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
    if (!own_inventory() || g_status_mode != 1) return 0;
    if ((int)g_frame < g_status_frame || (int)g_frame - g_status_frame >= 20) return 0;
    int st = MEM_R8(0x800CF668u);                  /* its state: 3, 4 closing */
    return st != 3 && st != 4;
}

/* Leaving it (closing, or on to the game's File or Map page): the screen
 * stays covered, run fast, until the game is through its own sliding about
 * (closing: until it's gone; a page: a moment after it's asked for). */
static int closing_seen, back_frame = -1000;
static int session;                                /* the status screen opened by Start, until the game has its request back (0x800B3D38) */
static int status_alive(void) {
    if (MEM_R32(0x800B3D38u) != 1) session = 0;
    return own_inventory() && session && g_status_mode == 1;
}
static int leaving(void) {
    if (!status_alive()) return 0;
    if (closing_seen) return 1;                    /* (closing: until the game has its request back; the overlay's memory goes to others meanwhile) */
    int st = MEM_R8(0x800CF668u);
    if (st == 3 || st == 4) return 1;              /* closing */
    if (tab == 2 && !on_map) return 1;             /* asked for the map: the list going away */
    if (on_map && (int)g_frame - map_frame < 24) return 1;     /* the map coming in */
    if (on_map && (int)g_frame - back_frame < 90) return 1;    /* (Esc on the map: on the way back to the items) */
    return 0;
}

/* After the status screen: its last picture stays up until the field is
 * drawn again (a few frames on), so the cover does too. */
static int tail_frames, tail_until = -100;
void port_inv_field_frame(void) {
    if (tail_until > (int)g_frame && --tail_frames <= 0) tail_until = (int)g_frame + 2;   /* (and the frame it's shown in) */
}

static int hud_seen = -100;                        /* the frame the game last drew its HUD (in its place, nothing) */
static int reticle_seen = -100;                    /* and its reticle */

/* The frame count jumped (a save state loaded: back to the title's, or on
 * by thousands): every "when" here is forgotten, else the cover after
 * closing could last for hundreds of thousands of frames, and with it the
 * inventory over the title, the pad taken away. */
static void frames_check(void) {
    static unsigned last;
    if (g_frame < last || g_frame > last + 600) {
        g_status_frame = -100; g_status_mode = 0;
        list_frame = menu_frame = check_frame = -100;
        on_map = 0; map_frame = -100; map_next = 0;
        files_frame = page_frame = -100;
        closing_seen = 0; back_frame = -1000;
        session = 0; tail_frames = 0; tail_until = -100;
        hud_seen = reticle_seen = -100;
        nsteps = 0; want_close = 0; tab = 0;
        file_sel_frame = (int)g_frame - 1000;
    }
    last = g_frame;
}

int inv_shown(void) {
    frames_check();
    if (session && MEM_R32(0x800B3D38u) != 1 && own_inventory() && !on_map) {   /* (just closed) */
        session = 0;
        tail_frames = 2;
        tail_until = (int)g_frame + 120;
    }
    if ((int)g_frame < tail_until) return 1;
    if (leaving()) return 1;
    if (!status_on()) return 0;
    return !on_map && tab != 2;
}

static int files_found(void) { return MEM_R16(0x800CF98Cu) != 0; }   /* (counted by the status screen as it opens) */
static int files_idle(void) { return (int)g_frame - files_frame <= 4 || (int)g_frame - page_frame <= 4; }
static int file_wanted(void) { return (int)g_frame - file_sel_frame >= FILE_SETTLE ? file_sel : file_open; }   /* (the file to show) */

int inv_busy(void) {
    if (!inv_shown()) return 0;
    if (leaving()) return 1;
    if (msg_box() && !nsteps && tab != 1) return 0;   /* (a message of the game's: the player reads it) */
    if (nsteps || want_close) return 1;
    if ((int)g_frame - check_frame < 2) return 0;   /* (the Check picture waits for the player) */
    if (tab == 1 && files_found()) {               /* the files: their viewer waiting, or not */
        static int wait_from, seen = -100;         /* (waiting since; this asked last) */
        if (files_idle() || (int)g_frame - seen > 2) wait_from = (int)g_frame;
        seen = (int)g_frame;
        if ((int)g_frame - wait_from > 600) { tab = 0; snd = 4; return 1; }   /* (it never came: back to the items rather than stuck) */
        return !files_idle() || file_wanted() != file_open || page_want;
    }
    return (int)g_frame - list_frame > 4;           /* the list not reading the pad (the game runs at 30: every other frame): something's moving */
}

void port_inv_status_frame(int mode) {
    static int running;                            /* (seen past its loading: a 3 or 4 after it is its closing) */
    if (mode != 1) {                               /* (not Start's status screen: a file picked up and read, ... the game's own, untouched) */
        g_status_frame = (int)g_frame;
        g_status_mode = mode;
        session = 0;
        return;
    }
    int gap = (int)g_frame - g_status_frame, st = MEM_R8(0x800CF668u);
    if (!session || gap >= 20) {                   /* opened: the items, nothing asked yet */
        tab = 0;
        on_map = 0;
        file_open = -1;
        page_want = 0;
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
    if (tab == 2 || (tab == 1 && files_found())) { *cancel = 1; return 0; }   /* (to the top menu, for the files or the map; none found: the game opens no viewer, the list stays) */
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
        if (on_map) { on_map = 0; tab = map_next; map_next = 0; drop_presses = 1; }   /* (back from the game's map: the items, or the files) */
        *index = tab == 1 && !files_found() ? 0 : tab;   /* Item, File, Map */
        if (tab == 2) { on_map = 1; map_frame = (int)g_frame; }
        file_open = -1;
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

/* After the inventory: the buttons still held when it went away stay
 * away from the game until they're let go (a held Tab, its Start, would
 * open it again, the closing being run fast). Called each frame with the
 * pad as it would go to the game. */
static uint16_t pad_latch;
uint16_t inv_pad_latch(uint16_t pad) {
    if (inv_shown()) { pad_latch = 0xFFFF; return pad; }
    pad_latch &= pad;
    return (uint16_t)(pad & ~pad_latch);
}

uint16_t inv_game_pad(uint16_t pad) {
    if (!inv_shown()) return 0;
    if (on_map) return pad;                        /* (the game's map, covered on its way in or out: its back gets through) */
    if (tab == 1) return 0;                        /* (the files: the viewer's name box is no message for the player) */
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
    char name[128];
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
            if (txt >= 0x80000000u && txt < 0x80000000u + RAM_SIZE) modfs_text_utf8(txt, it->name, sizeof it->name);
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

/* Colour s at cover a over d. The canvases are premultiplied (the pages
 * are opaque; the HUD's start clear). */
static inline uint32_t blend(uint32_t d, uint32_t s, unsigned a) {
    if (a >= 255) return s | 0xFF000000u;
    unsigned ia = 255 - a;
    uint32_t r = (((s >> 16) & 255) * a + ((d >> 16) & 255) * ia) / 255;
    uint32_t g = (((s >> 8) & 255) * a + ((d >> 8) & 255) * ia) / 255;
    uint32_t b = ((s & 255) * a + (d & 255) * ia) / 255;
    uint32_t al = a + (d >> 24) * ia / 255;
    return al << 24 | r << 16 | g << 8 | b;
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
enum { F_TITLE, F_SERIF, F_SERIF_BOLD, F_LIGHT, F_CYRILLIC, NFACES };
static stbtt_fontinfo faces[NFACES];
static int faces_ok[NFACES];
const uint8_t *cyrillic_font_data(size_t *n);          /* hud_art.c */
static float cyrillic_k = 1;                         /* its capitals made as tall as the title font's */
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
    d = hud_font_data(&n);
    faces_ok[F_LIGHT] = stbtt_InitFont(&faces[F_LIGHT], d, stbtt_GetFontOffsetForIndex(d, 0));
    d = cyrillic_font_data(&n);
    faces_ok[F_CYRILLIC] = stbtt_InitFont(&faces[F_CYRILLIC], d, stbtt_GetFontOffsetForIndex(d, 0));
    int x0, y0, x1, y1, h;
    if (faces_ok[F_TITLE] && faces_ok[F_CYRILLIC] && stbtt_GetCodepointBox(&faces[F_TITLE], 'H', &x0, &y0, &x1, &y1)) {
        h = y1;
        if (stbtt_GetCodepointBox(&faces[F_CYRILLIC], 0x41D, &x0, &y0, &x1, &y1) && y1 > 0)
            cyrillic_k = (float)h * stbtt_ScaleForPixelHeight(&faces[F_TITLE], 1000) / ((float)y1 * stbtt_ScaleForPixelHeight(&faces[F_CYRILLIC], 1000));
    }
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
            if (face == F_TITLE && cp >= 0x400 && cp < 0x460 && faces_ok[F_CYRILLIC]) {   /* (Anton has no Russian letters) */
                f = &faces[F_CYRILLIC];
                sc = stbtt_ScaleForPixelHeight(f, (float)px) * cyrillic_k;
            }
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
    s = tr(s);
    int w = 0;
    while (*s) { int c = next_cp(&s); const Glyph *g = glyph(face, px, c); if (g) w += g->adv; }
    return w;
}
/* Text with its top at y; align 0 left, 1 centre, 2 right of x. Letter spacing sp. */
static int text(int face, int px, int x, int y, int align, uint32_t col, unsigned a, int sp, const char *s) {
    if (!faces_ok[face] || !*s) return 0;
    s = tr(s);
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
    if (msg < 0x80000000u || msg >= 0x80000000u + RAM_SIZE) return;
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

/* ---- the files ---- */
uint32_t modfs_screen_text(uint32_t original, int tag);
#define FILE_LIST 0x800B3E68u                      /* the files found (their ids; 0xFF ends it) */
#define FILE_NAMES 0x800CF420u                     /* the file viewer's name text per file id */
static int nfiles;
static char file_name[32][128];
static void read_files(void) {
    nfiles = 0;
    for (int i = 0; i < 32; i++) {
        int id = MEM_R8(FILE_LIST + (uint32_t)i);
        if (id == 0xFF) break;
        uint32_t t = MEM_R32(FILE_NAMES + (uint32_t)id * 4u);
        char *n = file_name[nfiles];
        n[0] = 0;
        if (t >= 0x80000000u && t < 0x80000000u + RAM_SIZE) {
            t = modfs_screen_text(t, 11);
            if (t >= 0x80000000u && t < 0x80000000u + RAM_SIZE) modfs_text_utf8(t, n, sizeof file_name[0]);
        }
        for (char *c = n; *c; c++) if (*c == '\f' || *c == '\n') *c = ' ';
        for (char *c = n; *c; ) if (c[0] == ' ' && (c == n || c[1] == ' ' || !c[1])) memmove(c, c + 1, strlen(c)); else c++;
        if (!n[0]) snprintf(n, sizeof file_name[0], tr("File %d"), nfiles + 1);
        nfiles++;
    }
    if (file_sel >= nfiles) file_sel = nfiles > 0 ? nfiles - 1 : 0;
}

/* The page shown: copied out of video memory while the viewer waits on it
 * (kept while the next is on its way). */
static uint32_t *page_px;
static int page_w, page_h, page_of = -1, page_is;
static int page_dw, page_dh;                       /* (its shape on screen: the game stretches it) */
static void snap_page(void) {
    if ((int)g_frame - page_frame > 2 || !page_panel || file_open < 0) return;
    /* the panel: +0 8-bit, +2 texture page, +4/+6 its x/y in it, +8/+A size,
     * +C/+E colour table x/y, +14/+16 the size drawn */
    uint32_t q = page_panel;
    int bpp8 = MEM_R16(q) != 0, tp = MEM_R16(q + 2), u = MEM_R16(q + 4), v = MEM_R16(q + 6);
    int w = MEM_R16(q + 8), h = MEM_R16(q + 10), cx = MEM_R16(q + 12), cy = MEM_R16(q + 14);
    int dw = MEM_R16(q + 0x14), dh = MEM_R16(q + 0x16);
    if (w <= 0 || h <= 0 || w > 512 || h > 512) return;
    int vx = (tp & 15) * 64 + u / (bpp8 ? 2 : 4), vy = ((tp >> 4) & 1) * 256 + v;
    /* the texture pack's picture of it, if it has one (looked up as the
     * game's drawing of the page would be) */
    RPrim pr;
    memset(&pr, 0, sizeof pr);
    pr.textured = 1;
    pr.depth = bpp8 ? 1 : 0;
    pr.tx = (tp & 15) * 64;
    pr.ty = ((tp >> 4) & 1) * 256;
    pr.clut_x = cx;
    pr.clut_y = cy;
    texpack_attach(&pr, vx, vy, bpp8 ? (w + 1) / 2 : (w + 3) / 4, h);
    const HdImg *hd = pr.hd;
    int ow = w, oh = h;
    if (hd) {
        ow = (int)(w * pr.hd_kx + 0.5f);
        oh = (int)(h * pr.hd_ky + 0.5f);
        int x0 = (int)(pr.hd_ox + u * pr.hd_kx + 0.5f), y0 = (int)(pr.hd_oy + v * pr.hd_ky + 0.5f);
        if (ow <= 0 || oh <= 0 || x0 < 0 || y0 < 0 || x0 + ow > hd->w || y0 + oh > hd->h) hd = NULL;
        else {
            static const HdImg *last_hd;
            static int last_x0, last_y0;
            if (hd == last_hd && last_x0 == x0 && last_y0 == y0 && page_w == ow && page_h == oh && page_of == file_open && page_is == page_no) return;
            last_hd = hd; last_x0 = x0; last_y0 = y0;
            if (ow != page_w || oh != page_h || !page_px) {
                free(page_px);
                page_px = malloc((size_t)ow * (size_t)oh * 4);
                if (!page_px) { page_w = page_h = 0; return; }
                page_w = ow;
                page_h = oh;
            }
            for (int y = 0; y < oh; y++)                /* (RGBA to the canvas's colours, opaque) */
                for (int x = 0; x < ow; x++) {
                    uint32_t c = hd->px[(size_t)(y0 + y) * hd->w + x0 + x];
                    uint32_t al = c >> 24;              /* (see-through paper: over black) */
                    uint32_t r = (c & 0xFF) * al / 255, g = (c >> 8 & 0xFF) * al / 255, bl = (c >> 16 & 0xFF) * al / 255;
                    page_px[y * ow + x] = 0xFF000000u | r << 16 | g << 8 | bl;
                }
        }
    }
    if (!hd) {
    if (w != page_w || h != page_h || !page_px) {
        free(page_px);
        page_px = malloc((size_t)w * (size_t)h * 4);
        if (!page_px) { page_w = page_h = 0; return; }
        page_w = w;
        page_h = h;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int idx;
            if (bpp8) idx = (g_vram[(vy + y) & 511][(vx + x / 2) & 1023] >> ((x & 1) * 8)) & 0xFF;
            else idx = (g_vram[(vy + y) & 511][(vx + x / 4) & 1023] >> ((x & 3) * 4)) & 0xF;
            uint16_t c = g_vram[cy & 511][(cx + idx) & 1023];
            uint32_t r = (c & 31u) * 255u / 31u, g = ((c >> 5) & 31u) * 255u / 31u, b = ((c >> 10) & 31u) * 255u / 31u;
            page_px[y * w + x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
    }
    page_dw = dw > 0 ? dw : w;
    page_dh = dh > 0 ? dh : h;
    page_of = file_open;
    page_is = page_no;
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
#define FROWS 10
static Box file_box[FROWS], ftrack_box, fthumb_box, flist_box, fpage_box, arrow_box[2];
static int hover_file = -1, hover_arrow = -1;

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

static void file_choose(int i) {
    if (i < 0 || i >= nfiles || i == file_sel) return;
    file_sel = i;
    file_sel_frame = (int)g_frame;
    snd = 0;
    if (file_sel < file_top) file_top = file_sel;
    if (file_sel >= file_top + FROWS) file_top = file_sel - FROWS + 1;
}
static void page_turn(int d) {
    if (file_open < 0 || file_open != file_sel) return;
    if ((d > 0 && page_no < page_count) || (d < 0 && page_no > 1)) page_want = d;
}
static void files_input(const InvInput *in, uint16_t press, int lclick, int rclick) {
    int x = in->x, y = in->y;
    if (press & 0x0010) file_choose(file_sel - 1);
    if (press & 0x0040) file_choose(file_sel + 1);
    if (press & 0x0080) page_turn(-1);
    if (press & 0x0020) page_turn(1);
    if (press & 0x4000) page_turn(1);                                 /* Cross: the next page */
    if (press & 0x2000) { tab = 0; snd = 3; }                         /* Circle: the items */
    if (press & 0x0008) { want_close = 1; snd = 3; }                  /* Start: close */
    if (in->wheel) {
        if (x >= 0 && in_box(&fpage_box, x, y)) page_turn(in->wheel > 0 ? -1 : 1);
        else file_top -= in->wheel;
    }
    hover_file = -1;
    for (int k = 0; k < FROWS; k++) if (x >= 0 && file_top + k < nfiles && in_box(&file_box[k], x, y)) hover_file = file_top + k;
    hover_arrow = -1;
    for (int a = 0; a < 2; a++) if (x >= 0 && arrow_box[a].w && in_box(&arrow_box[a], x, y)) hover_arrow = a;
    hover_tab = -1;
    for (int t = 0; t < 3; t++) if (x >= 0 && in_box(&tab_box[t], x, y)) hover_tab = t;
    if (lclick) {
        if (hover_tab >= 0 && hover_tab != tab) { tab = hover_tab; snd = 2; page_want = 0; return; }
        if (hover_arrow >= 0) { page_turn(hover_arrow ? 1 : -1); return; }
        if (hover_file >= 0) { file_choose(hover_file); file_sel_frame -= FILE_SETTLE; return; }
        if (ftrack_box.w && in_box(&ftrack_box, x, y)) file_top += y < fthumb_box.y ? -FROWS : FROWS;
        if (in_box(&fpage_box, x, y)) page_turn(x < fpage_box.x + fpage_box.w / 2 ? -1 : 1);
    }
    if (rclick) { tab = 0; snd = 3; }
}

void inv_input(const InvInput *in) {
    static uint16_t prev = 0xFFFF;
    static int left_was, right_was;
    static uint16_t held_press;                    /* (presses kept while the game is busy, for when it's done) */
    if (!inv_shown()) { prev = 0xFFFF; left_was = right_was = 0; held_press = 0; return; }
    held_press |= in->pad & (uint16_t)~prev;
    prev = in->pad;
    if (drop_presses) { held_press = 0; drop_presses = 0; }
    int lclick = in->left && !left_was, lrel = !in->left && left_was, rclick = in->right && !right_was;
    left_was = in->left;
    right_was = in->right;
    px_ptr = in->x;
    py_ptr = in->y;
    int game_msg = checking || (msg_box() && tab != 1);
    if (game_msg && (lclick || rclick) && !inject) inject = 6;   /* (a click: the game's confirm, a moment later) */
    if (game_msg) held_press = 0;
    if (inv_busy() || game_msg) return;   /* (Check and the game's messages read the pad themselves) */
    uint16_t press = held_press;
    held_press = 0;
    if (tab == 1) { files_input(in, press, lclick, rclick); return; }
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
            if (hover_tab != tab) { tab = hover_tab; snd = 2; combine_from = -1; page_want = 0; file_sel_frame = -1000; }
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

/* The files: the list of those found, the page of the one chosen. */
/* A picture stretched to a box (smooth, opaque). */
static void stretch(const Pic *p, int bx, int by, int bw, int bh) {
    if (!p || bw <= 0 || bh <= 0) return;
    for (int y = 0; y < bh; y++) {
        int yy = by + y;
        if (yy < 0 || yy >= ch) continue;
        double sy = (y + 0.5) * p->h / bh - 0.5;
        if (sy < 0) sy = 0;
        int y0 = (int)sy, y1 = y0 + 1 < p->h ? y0 + 1 : y0;
        unsigned fy = (unsigned)((sy - y0) * 256);
        for (int x = 0; x < bw; x++) {
            int xx = bx + x;
            if (xx < 0 || xx >= cw) continue;
            double sx = (x + 0.5) * p->w / bw - 0.5;
            if (sx < 0) sx = 0;
            int x0 = (int)sx, x1 = x0 + 1 < p->w ? x0 + 1 : x0;
            unsigned fx = (unsigned)((sx - x0) * 256);
            uint32_t a = p->px[y0 * p->w + x0], b = p->px[y0 * p->w + x1], c = p->px[y1 * p->w + x0], d = p->px[y1 * p->w + x1];
            uint32_t o = 0xFF000000u;
            for (int sh = 0; sh < 24; sh += 8) {
                unsigned top = ((a >> sh) & 255) * (256 - fx) + ((b >> sh) & 255) * fx;
                unsigned bot = ((c >> sh) & 255) * (256 - fx) + ((d >> sh) & 255) * fx;
                o |= (uint32_t)(((top * (256 - fy) + bot * fy) >> 16) & 255) << sh;
            }
            cv[(size_t)yy * cw + xx] = o;
        }
    }
}
static void render_files(int ox, int oy, int sw, double s, int si) {
#define S(v) ((int)((v) * s + 0.5))
    int lx = ox + S(48), ly = oy + S(96), lw = S(380), lh = S(564);
    panel(lx, ly, lw, lh, 0, si);
    text(F_TITLE, S(20), lx + S(18), ly + S(12), 0, 0x8A919E, 255, S(3), "FILES");
    int rx = lx + S(18), ry = ly + S(48), rw = lw - S(36), rh = S(48);
    flist_box = (Box){rx, ry, rw, rh * FROWS};
    int maxtop = nfiles - FROWS;
    if (maxtop < 0) maxtop = 0;
    if (file_top > maxtop) file_top = maxtop;
    if (file_top < 0) file_top = 0;
    int rwl = nfiles > FROWS ? rw - S(18) : rw;
    for (int k = 0; k < FROWS; k++) {
        int i = file_top + k, y = ry + k * rh;
        file_box[k] = (Box){rx, y, rwl, rh - S(4)};
        if (i >= nfiles) continue;
        int on = i == file_sel;
        if (on) { rect(rx, y, rwl, rh - S(4), 0x2A303C, 255); frame(rx, y, rwl, rh - S(4), si, 0xE8EBF0, 255); }
        else if (hover_file == i) frame(rx, y, rwl, rh - S(4), si, 0x5A6270, 255);
        char nm[128];
        fit(F_SERIF, S(22), file_name[i], rwl - S(24), nm, sizeof nm);
        text(F_SERIF, S(22), rx + S(12), y + S(9), 0, on ? 0xFFFFFF : 0xC9CED8, 255, 0, nm);
    }
    if (!nfiles) text(F_SERIF, S(22), rx + S(4), ry + S(8), 0, 0x6A707C, 255, 0, "No files found yet.");
    ftrack_box.w = 0;
    if (nfiles > FROWS) {
        int bw = S(8) > 3 ? S(8) : 3, th = rh * FROWS;
        ftrack_box = (Box){rx + rw - bw, ry, bw, th};
        int tht = th * FROWS / nfiles;
        fthumb_box = (Box){ftrack_box.x, ry + (th - tht) * file_top / (maxtop ? maxtop : 1), bw, tht};
        rect(ftrack_box.x, ry, bw, th, 0x161A22, 255);
        frame(ftrack_box.x, ry, bw, th, 1, 0x3A414D, 255);
        rect(fthumb_box.x, fthumb_box.y, bw, tht, 0x9AA1AE, 255);
    }
    /* the page */
    int gx = lx + lw + S(28), gw = ox + sw - S(48) - gx;
    panel(gx, ly, gw, lh, 1, si);
    fpage_box = (Box){gx + S(24), ly + S(24), gw - S(48), lh - S(110)};
    rect(fpage_box.x, fpage_box.y, fpage_box.w, fpage_box.h, 0x050608, 255);
    int showing = nfiles && page_px && page_of == file_sel && page_of == file_open;
    if (showing) {
        Pic pp = {0, page_w, page_h, page_px};    /* (in the shape the game draws it) */
        int bw = fpage_box.w - S(16), bh = fpage_box.h - S(16);
        if ((long)bw * page_dh > (long)bh * page_dw) bw = bh * page_dw / page_dh; else bh = bw * page_dh / page_dw;
        stretch(&pp, fpage_box.x + (fpage_box.w - bw) / 2, fpage_box.y + (fpage_box.h - bh) / 2, bw, bh);
    } else if (nfiles) text(F_SERIF, S(22), fpage_box.x + fpage_box.w / 2, fpage_box.y + fpage_box.h / 2 - S(14), 1, 0x6A707C, 255, 0, "\xE2\x80\xA6");
    int by = ly + lh - S(70);
    arrow_box[0].w = arrow_box[1].w = 0;
    if (showing && page_count > 0) {
        char pg[64];
        snprintf(pg, sizeof pg, tr("PAGE %d / %d"), page_is, page_count);
        text(F_TITLE, S(22), gx + gw / 2, by + S(12), 1, 0xE8EBF0, 255, S(3), pg);
        for (int a = 0; a < 2; a++) {
            int en = a == 0 ? page_is > 1 : page_is < page_count;
            int aw = S(110), ax = a == 0 ? gx + gw / 2 - S(130) - aw : gx + gw / 2 + S(130);
            arrow_box[a] = (Box){ax, by, aw, S(46)};
            int hv = hover_arrow == a && en;
            rect(ax, by, aw, S(46), hv ? 0x2A303C : 0x10141B, 255);
            frame(ax, by, aw, S(46), si, hv ? 0xE8EBF0 : en ? 0x5A6270 : 0x262B34, 255);
            text(F_TITLE, S(22), ax + aw / 2, by + S(10), 1, en ? (hv ? 0xFFFFFF : 0x9AA1AE) : 0x3A414D, 255, S(3), a == 0 ? "PREV" : "NEXT");
        }
    }
    text(F_SERIF, S(17), ox + S(48), oy + S(676), 0, 0x6A707C, 255, 0,
         "Up / Down or click: choose a file     Left / Right or wheel over the page: turn pages     Esc or right-click: items     Tab: close");
#undef S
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
        int on = t == tab;
        rect(tx, oy + S(32), tw, th, on ? 0x2A303C : 0x0D1017, 255);
        frame(tx, oy + S(32), tw, th, si, on ? 0xE8EBF0 : hover_tab == t ? 0xB0B6C2 : 0x5A6270, 255);
        text(F_TITLE, S(22), tx + tw / 2, oy + S(39), 1, on ? 0xFFFFFF : hover_tab == t ? 0xD8DCE4 : 0x8A919E, 255, S(3), tabs[t]);
        tx -= S(6);
    }
    if (tab == 1) {                                /* the files */
        ecg_live = 0;
        render_files(ox, oy, sw, s, si);
        return;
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
        char nm[128];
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
        char nm[128];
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
        char nm[192];
        if (combine_from >= 0) {
            const char *a = "";
            for (int i = 0; i < nitems; i++) if (items[i].place == combine_from) a = items[i].name;
            snprintf(nm, sizeof nm, tr("Combine %s with\xE2\x80\xA6"), a);
        } else snprintf(nm, sizeof nm, "%s", cur->name);
        char f[192];
        fit(F_SERIF_BOLD, S(30), nm, bwid - S(560), f, sizeof f);
        text(F_SERIF_BOLD, S(30), bx + S(24), by + S(18), 0, 0xFFFFFF, 255, 0, f);
        char info[192] = "";
        if (combine_from >= 0) snprintf(info, sizeof info, "Choose the second item, or press back to stop.");
        else if (cur->weapon && cur->count >= 0) snprintf(info, sizeof info, tr(cur->count == 1 ? "%d round loaded%s" : "%d rounds loaded%s"), cur->count, cur->slot == held ? tr(" \xC2\xB7 equipped") : "");
        else if (cur->weapon) snprintf(info, sizeof info, tr("Unlimited%s"), cur->slot == held ? tr(" \xC2\xB7 equipped") : "");
        else if (cur->counted && cur->count > 0) snprintf(info, sizeof info, tr("%d left"), cur->count);
        else if (cur->group == 2) snprintf(info, sizeof info, "Key item");
        else if (cur->group == 0) snprintf(info, sizeof info, "Recovery");
        text(F_SERIF, S(21), bx + S(24), by + S(66), 0, 0x9AA1AE, 255, 0, info);
        int x = bx + bwid - S(24);
        for (int b = nbtn - 1; b >= 0; b--) {
            const char *n = act_name(btn_act[b]);
            int letters = 0;
            for (const char *q = tr(n); *q; letters++) next_cp(&q);
            int w2 = text_w(F_TITLE, S(22), n) + S(3) * letters + S(36);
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
    read_files();
    snap_page();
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
    MIX(tab); MIX(nfiles); MIX(file_sel); MIX(file_top); MIX(hover_file); MIX(hover_arrow); MIX(file_open); MIX(page_of); MIX(page_is); MIX(page_count);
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
int inv_status_page(void) { return status_on() && on_map; }
void inv_page_back(void) { if (on_map) back_frame = (int)g_frame; }

/* The file viewer (decomp/file_viewer.c), its list (mode 1: opening it,
 * 6: choosing a file): 1 = OK (on *cursor, 1.. its count, in mode 6), 2 =
 * back. */
int port_inv_files(int mode, int count, int *cursor) {
    if (!status_on()) return 0;
    if (tab != 1 || want_close) return 2;          /* (the files left: the viewer closes) */
    if (mode == 1) {
        if (count <= 0) { files_frame = (int)g_frame; return 0; }   /* (none found: nothing to open) */
        return 1;                                  /* (on to the list of files, its models turning in: run fast) */
    }
    if (mode != 6) return 0;
    files_frame = (int)g_frame;
    file_open = -1;
    int f = file_wanted();
    if (f >= 0 && f < count) {
        *cursor = f + 1;
        file_open = f;
        page_want = 0;
        return 1;
    }
    return 0;
}

/* A file's page waits for the player (panel: the page's): +1 / -1 turn,
 * 2 close. */
int port_inv_page(int page, int pages, uint32_t panel) {
    if (!status_on()) return 0;
    page_frame = (int)g_frame;
    page_panel = panel;
    page_no = page;
    page_count = pages;
    if (tab != 1 || want_close || file_wanted() != file_open) { page_want = 0; return 2; }
    int w = page_want;
    page_want = 0;
    if (w > 0 && page < pages) return 1;
    if (w < 0 && page > 1) return -1;
    return 0;
}

/* Esc (or the like) on the inventory: back from a combine, from the files
 * to the items, else close it. */
void inv_back(void) {
    if (!inv_shown()) return;
    if (checking) return;
    if (combine_from >= 0) { combine_from = -1; snd = 3; }
    else if (tab == 1) { tab = 0; snd = 3; }
    else { want_close = 1; snd = 3; }
}

/* ---- the map: the game's own, its picture framed in RESPeCt's page ---- */

/* The page's layout for a window w x h: the stage (16:9, centred), its
 * scale, and the box the game's picture goes in (its shape: 16:9 in
 * widescreen, else 4:3). */
static void map_layout(int w, int h, int wide, int *ox, int *oy, int *sw, double *s, Box *pic) {
    int sw2 = w, sh = w * 9 / 16;
    if (sh > h) { sh = h; sw2 = h * 16 / 9; }
    *ox = (w - sw2) / 2;
    *oy = (h - sh) / 2;
    *sw = sw2;
    *s = sh / 720.0;
    int bx = *ox + (int)(64 * *s), by = *oy + (int)(108 * *s), bw = sw2 - (int)(128 * *s), bh = (int)(540 * *s);
    int an = wide ? 16 : 4, ad = wide ? 9 : 3;
    int pw = bw, ph = bw * ad / an;
    if (ph > bh) { ph = bh; pw = bh * an / ad; }
    *pic = (Box){bx + (bw - pw) / 2, by + (bh - ph) / 2, pw, ph};
}

/* The game's map is up, in RESPeCt's page: where its picture goes. */
int inv_map_area(int w, int h, int wide, int *x, int *y, int *pw, int *ph) {
    if (!own_inventory() || !on_map || !status_on() || inv_shown() || w <= 0 || h <= 0) return 0;
    int ox, oy, sw;
    double s;
    Box b;
    map_layout(w, h, wide, &ox, &oy, &sw, &s, &b);
    *x = b.x; *y = b.y; *pw = b.w; *ph = b.h;
    return 1;
}

static int map_hover_tab = -1;
static Box map_tab_box[3];

/* Its canvas: everything but the picture's box (clear there: alpha 0). */
const uint32_t *inv_map_render(int w, int h, int wide, int *hx, int *hy, int *hw, int *hh) {
    int x0, y0, w0, h0;
    if (!inv_map_area(w, h, wide, &x0, &y0, &w0, &h0)) return NULL;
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
    int ox, oy, sw;
    double s;
    Box pic;
    map_layout(w, h, wide, &ox, &oy, &sw, &s, &pic);
#define S(v) ((int)((v) * s + 0.5))
    int si = S(1) > 1 ? S(1) : 1;
    for (int j = 0; j < h; j++) {                  /* the backdrop (as the other pages) */
        int d = abs(j - h / 2) * 255 / (h / 2 + 1);
        uint32_t c = (uint32_t)(10 - d * 6 / 255) * 0x010101u + 0x000102u;
        uint32_t *row = cv + (size_t)j * w;
        for (int i = 0; i < w; i++) row[i] = 0xFF000000u | c;
    }
    static const char *tabs[3] = {"ITEM", "FILE", "MAP"};
    int tx = ox + sw - S(48);
    for (int t = 2; t >= 0; t--) {
        int tw = S(118), th = S(40);
        tx -= tw;
        map_tab_box[t] = (Box){tx, oy + S(32), tw, th};
        int on = t == 2;
        rect(tx, oy + S(32), tw, th, on ? 0x2A303C : 0x0D1017, 255);
        frame(tx, oy + S(32), tw, th, si, on ? 0xE8EBF0 : map_hover_tab == t ? 0xB0B6C2 : 0x5A6270, 255);
        text(F_TITLE, S(22), tx + tw / 2, oy + S(39), 1, on ? 0xFFFFFF : map_hover_tab == t ? 0xD8DCE4 : 0x8A919E, 255, S(3), tabs[t]);
        tx -= S(6);
    }
    text(F_TITLE, S(20), ox + S(64), oy + S(46), 0, 0x8A919E, 255, S(3), "MAP");
    int px = ox + S(48), py = oy + S(92), pw2 = sw - S(96), ph2 = S(572);
    panel(px, py, pw2, ph2, 1, si);
    rect(pic.x - si, pic.y - si, pic.w + 2 * si, pic.h + 2 * si, 0x05070A, 255);
    frame(pic.x - S(3), pic.y - S(3), pic.w + S(6), pic.h + S(6), si, 0x3A414D, 255);
    text(F_SERIF, S(17), ox + S(48), oy + S(676), 0, 0x6A707C, 255, 0,
         "Drag: move the map     Wheel: zoom     Left / Right, then Enter: Exit or Zoom     Esc or right-click: items     Tab: close");
#undef S
    for (int j = pic.y; j < pic.y + pic.h; j++) {  /* the game's picture shows through */
        if (j < 0 || j >= h) continue;
        uint32_t *row = cv + (size_t)j * w;
        for (int i = pic.x < 0 ? 0 : pic.x; i < pic.x + pic.w && i < w; i++) row[i] = 0;
    }
    *hx = pic.x; *hy = pic.y; *hw = pic.w; *hh = pic.h;
    return cv;
}

/* The pointer on the map's page: its tabs lit; a click on one leaves the
 * map for it (1: the front end does the game's back, as Esc). */
int inv_map_pointer(int x, int y, int click) {
    map_hover_tab = -1;
    if (!on_map || !status_on() || inv_shown()) return 0;
    for (int t = 0; t < 2; t++) if (in_box(&map_tab_box[t], x, y)) map_hover_tab = t;
    if (!click || map_hover_tab < 0) return 0;
    map_next = map_hover_tab;
    snd = 2;
    return 1;
}

/* ---- RESPeCt's HUD: the condition (its trace and word) bottom left, the
 * weapon and its rounds bottom right, in place of the game's panels ---- */

unsigned char *port_decode_image(const void *data, size_t n, int *w, int *h);   /* texpack.c */
#define HUD_ROUNDS_A  0x800C39C0u                  /* the rounds the game's HUD shows (s16) */
#define HUD_CTL_A     0x800C39ECu                  /* the weapon control panel's index (s16): flag 4 while reloading */
#define PANELS_A      0x800C09D8u

/* The game's HUD drawing (decomp/hud_draw.c): one of its panels (flag
 * 0x200) is about to be drawn: 1 = don't, RESPeCt's HUD is shown. */
int port_hud_hide(void) {
    if (!g_cfg.respect_hud) return 0;
    hud_seen = (int)g_frame;
    return 1;
}

/* Its pictures (art/hud), as RGBA straight (0xAARRGGBB). */
static Pic hud_icons[12];
static const char *const hud_icon_names[12] = {"handgun_a", "handgun_b", "handgun_c", "handgun_d", "shotgun", "magnum",
    "custom_magnum", "bazooka", "grenade_launcher", "grenade_round", "fire_round", "acid_round"};
static const Pic *hud_icon(int k) {
    if (k < 0 || k >= 12) return NULL;
    Pic *p = &hud_icons[k];
    if (p->px) return p;
    if (p->key) return NULL;                       /* (tried) */
    p->key = 1;
    size_t n;
    const uint8_t *d = hud_art_data(hud_icon_names[k], &n);
    int w, h;
    unsigned char *px = d ? port_decode_image(d, n, &w, &h) : NULL;
    if (!px) return NULL;
    uint32_t *o = (uint32_t *)px;
    for (int i = 0; i < w * h; i++) {
        uint32_t c = o[i];                         /* bytes R G B A */
        o[i] = (c & 0xFF000000u) | (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF);
    }
    p->w = w;
    p->h = h;
    p->px = o;
    return p;
}

/* A line from (x0,y0) to (x1,y1), t wide, its cover times a. */
static void hud_line(double x0, double y0, double x1, double y1, double t, uint32_t col, double a) {
    int minx = (int)floor((x0 < x1 ? x0 : x1) - t - 1), maxx = (int)ceil((x0 > x1 ? x0 : x1) + t + 1);
    int miny = (int)floor((y0 < y1 ? y0 : y1) - t - 1), maxy = (int)ceil((y0 > y1 ? y0 : y1) + t + 1);
    double dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    for (int y = miny < 0 ? 0 : miny; y <= maxy && y < ch; y++)
        for (int x = minx < 0 ? 0 : minx; x <= maxx && x < cw; x++) {
            double px = x + 0.5 - x0, py = y + 0.5 - y0;
            double k = l2 > 0 ? (px * dx + py * dy) / l2 : 0;
            if (k < 0) k = 0;
            if (k > 1) k = 1;
            double ex = px - k * dx, ey = py - k * dy, d = sqrt(ex * ex + ey * ey);
            double c = t / 2 + 0.5 - d;
            if (c <= 0) continue;
            if (c > 1) c = 1;
            uint32_t *p = cv + (size_t)y * cw + x;
            unsigned cov = (unsigned)(c * a * 255);
            if (cov) *p = blend(*p, col, cov);
        }
}

/* Text sized and placed by its capitals (or digits: ref '0'): their height
 * cap and top y. Returns the font size used. */
static int cap_px(int face, int cap, int ref) {
    if (!faces_ok[face] || cap <= 0) return cap;
    int x0, y0, x1, y1;
    stbtt_GetCodepointBox(&faces[face], ref, &x0, &y0, &x1, &y1);
    float k = stbtt_ScaleForPixelHeight(&faces[face], 1000.0f) / 1000.0f;   /* (per pixel of size) */
    double h1 = (y1 - y0) * k;
    return h1 > 0 ? (int)(cap / h1 + 0.5) : cap;
}
static int text_cap(int face, int px, int ref, int x, int top, int align, uint32_t col, unsigned a, int sp, const char *str) {
    if (!faces_ok[face]) return 0;
    int asc, desc, gap, x0, y0, x1, y1;
    stbtt_GetFontVMetrics(&faces[face], &asc, &desc, &gap);
    stbtt_GetCodepointBox(&faces[face], ref, &x0, &y0, &x1, &y1);
    float sc = stbtt_ScaleForPixelHeight(&faces[face], (float)px);
    int y = top - (int)(asc * sc + 0.5f) + (int)(y1 * sc + 0.5f);
    return text(face, px, x, y, align, col, a, sp, str);
}

/* The condition, as the inventory shows it. */
static void hud_condition(const char **word, uint32_t *col, double *period) {
    int hp = (int16_t)MEM_R16(HEALTH), poison = MEM_R8(POISONED) != 0;
    *word = poison ? "POISON" : hp < 45 ? "DANGER" : hp < 105 ? "CAUTION" : "FINE";
    *col = poison ? 0xB27CFF : hp < 45 ? 0xF04438 : hp < 105 ? 0xE8963A : 0x4CD964;
    *period = hp < 45 ? 0.55 : hp < 105 ? 0.85 : 1.25;   /* (seconds a beat) */
}

static uint32_t *hud_buf[2];
static int hud_bw[2], hud_bh[2];

/* ---- RESPeCt's aiming reticle, in place of the game's yellow cross ---- */

int port_reticle_hide(void) {
    if (!g_cfg.respect_reticle) return 0;
    reticle_seen = (int)g_frame;
    return 1;
}

/* How much of a point (in art/reticle/Standard.svg's units: 64 across, 0 the
 * middle) is the dark edge and the light inside: four arms from 24 out to 10,
 * each ending in a point, and a dot. (Focus and Open, beside it, aren't used.) */
static void reticle_at(double x, double y, int *edge, int *light) {
    double ax = fabs(x), ay = fabs(y), t = ax > ay ? ay : ax, r = ax > ay ? ax : ay, d = x * x + y * y;
    *edge = (r <= 24 && t <= 2 && r >= 8 + t) || d <= 9;     /* (the point: 2 further in at the middle) */
    *light = (r <= 23 && t <= 1 && r >= 9 + t) || d <= 1.9 * 1.9;
}

/* Its block for a picture pw x ph: drawn at the size it's shown, sharp at
 * any resolution; made again only when the size changes. */
static const uint32_t *reticle_block(int pw, int ph, int *x, int *y, int *w, int *h) {
    static uint32_t *buf;
    static int size;
    if (!g_cfg.respect_reticle || (int)g_frame - reticle_seen > 6 || inv_shown()) return NULL;
    int n = (int)(64 * ph / 1080.0 / 2 + 0.5) * 2;     /* (even: the middle between two pixels, as the picture's) */
    if (n < 24) n = 24;
    if (!buf || n != size) {
        uint32_t *b = realloc(buf, (size_t)n * (size_t)n * 4);
        if (!b) return NULL;
        buf = b;
        size = n;
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++) {
                int ne = 0, nl = 0;                 /* 8 x 8 points a pixel */
                for (int q = 0; q < 64; q++) {
                    int e, l;
                    reticle_at((i + (q % 8 + 0.5) / 8 - n / 2.0) * 64 / n, (j + (q / 8 + 0.5) / 8 - n / 2.0) * 64 / n, &e, &l);
                    nl += l;
                    ne += e && !l;
                }
                double al = nl / 64.0, ae = ne / 64.0 * 0.78;
                uint32_t ca = (uint32_t)((al + ae) * 255 + 0.5), cr = (uint32_t)(al * 0xF5 + ae * 5 + 0.5),
                         cg = (uint32_t)(al * 0xF6 + ae * 8 + 0.5), cb = (uint32_t)(al * 0xEF + ae * 10 + 0.5);
                buf[j * n + i] = ca << 24 | cr << 16 | cg << 8 | cb;
            }
    }
    /* where the game's is: its sprite's corner (0x800BBB98 +4, +6), from the
     * screen's middle; the picture is squeezed to 3/4 across in widescreen */
    extern int g_widescreen;
    double rx = (int16_t)MEM_R16(0x800BBB9Cu) + 8, ry = (int16_t)MEM_R16(0x800BBB9Eu) + 8;
    *x = (int)floor(pw * (0.5 + rx / 320 * (g_widescreen ? 0.75 : 1)) + 0.5) - n / 2;
    *y = (int)floor(ph * (0.5 + ry / 240) + 0.5) - n / 2;
    *w = *h = n;
    return buf;
}

/* The game's time in refreshes (60 a second), with its fraction by now when
 * pictures are drawn between them (smooth.c, a faster screen). */
static double hud_time(void) {
    static unsigned at;
    static double since;
    if (!g_smooth_camera && !g_smooth_motion) return g_frame;
    double now = smooth_clock();
    if (g_frame != at) { at = g_frame; since = now; }
    double f = (now - since) * 60;
    return g_frame + (f < 0 ? 0 : f > 1 ? 1 : f);
}

/* Block i of the HUD (0 the condition, 1 the weapon) for a picture pw x ph:
 * its place in the picture and its pixels (premultiplied), or NULL. */
const uint32_t *inv_hud_block(int i, int pw, int ph, int *x, int *y, int *w, int *h) {
    frames_check();
    if (i == 2 && pw > 0 && ph > 0) return reticle_block(pw, ph, x, y, w, h);
    if (!g_cfg.respect_hud || i < 0 || i > 1 || pw <= 0 || ph <= 0) return NULL;
    if ((int)g_frame - hud_seen > 12 || inv_shown()) return NULL;   /* (the game draws it at its own pace: 30 a second, slower in busy rooms) */
    double s = ph / 1080.0;
    /* the blocks, in a 1920x1080 picture's units: bottom left, bottom right */
    static const int bx[2] = {70, 1440}, by[2] = {890, 880}, bwu[2] = {360, 430}, bhu[2] = {150, 150};
    int W = (int)(bwu[i] * s + 0.5), H = (int)(bhu[i] * s + 0.5);
    if (W <= 0 || H <= 0) return NULL;
    *x = i == 0 ? (int)(bx[0] * s) : pw - (int)((1920 - bx[1]) * s);
    *y = (int)(by[i] * s);
    *w = W;
    *h = H;
    if (W != hud_bw[i] || H != hud_bh[i] || !hud_buf[i]) {
        free(hud_buf[i]);
        hud_buf[i] = malloc((size_t)W * (size_t)H * 4);
        if (!hud_buf[i]) { hud_bw[i] = hud_bh[i] = 0; return NULL; }
        hud_bw[i] = W;
        hud_bh[i] = H;
    }
    fonts_init();
    uint32_t *keep = cv;
    int kw = cw, kh = ch;
    cv = hud_buf[i];
    cw = W;
    ch = H;
    memset(cv, 0, (size_t)W * (size_t)H * 4);
#define U(v) ((v) * s)
    double ox = bx[i], oy = by[i];                 /* (the block's corner, in those units) */
    if (i == 0) {
        const char *word;
        uint32_t col;
        double period;
        hud_condition(&word, &col, &period);
        /* the trace: a flat line with a beat travelling along it, fading at both ends */
        double x0 = 101 - ox, x1 = 380 - ox, base = 958 - oy;
        double t = hud_time() / 60.0 / period;
        double beat = (t - floor(t)) * 1.6 - 0.3;  /* (its place along the line, 0..1, with a pause off the ends) */
        static const double shape[][2] = {{-0.05, 0}, {-0.02, 3}, {0, -6}, {0.018, 36}, {0.04, -9}, {0.06, 2}, {0.08, 0}};
        int nsh = (int)(sizeof shape / sizeof shape[0]);
        double px = x0, py = base;
        for (int k = 1; k <= 140; k++) {
            double f = k / 140.0, xx = x0 + (x1 - x0) * f, yy = base;
            double rel = f - beat;
            for (int j = 0; j < nsh - 1; j++)
                if (rel >= shape[j][0] && rel < shape[j + 1][0]) {
                    double q = (rel - shape[j][0]) / (shape[j + 1][0] - shape[j][0]);
                    yy = base - (shape[j][1] + (shape[j + 1][1] - shape[j][1]) * q);
                }
            double fade = f < 0.12 ? f / 0.12 : f > 0.55 ? (1 - f) / 0.45 : 1;
            if (fade < 0) fade = 0;
            hud_line(U(px), U(py), U(xx), U(yy), U(6), col, 0.18 * fade);      /* (a glow) */
            hud_line(U(px), U(py), U(xx), U(yy), U(2.2), col, fade);
            px = xx;
            py = yy;
        }
        int fs = cap_px(F_LIGHT, (int)(U(17) + 0.5), 'H'), sp = (int)(U(8.5) + 0.5);
        text_cap(F_LIGHT, fs, 'H', (int)U(102 - ox), (int)U(994 - oy) + 1, 0, 0x000000, 140, sp, word);   /* (its shadow) */
        text_cap(F_LIGHT, fs, 'H', (int)U(101 - ox), (int)U(993 - oy), 0, col, 255, sp, word);
    } else {
        uint32_t held = MEM_R32(HELD);
        int id = -1, kind = -1;
        if (held >= ITEMS_B && held < ITEMS_B + 0xD0u * 8u) { id = (int16_t)MEM_R16(held); kind = (int16_t)MEM_R16(held + 4); }
        if (id >= 0 && id <= 8) {
            int rounds = (int16_t)MEM_R16(HUD_ROUNDS_A), mag = (int16_t)MEM_R16(WEAPON_TABLE + (uint32_t)id * 8u + 4u);
            if (rounds < 0) rounds = 0;
            int ctl = (int16_t)MEM_R16(HUD_CTL_A);
            int reloading = ctl >= 0 && ctl < 0xB4 && (MEM_R16(PANELS_A + (uint32_t)ctl * 0x44u + 0x1Cu) & 4);
            /* the number's place: its group (rounds / magazine) ends where one digit's does */
            char big[16], small[16];
            snprintf(big, sizeof big, "%d", rounds);
            snprintf(small, sizeof small, "/ %d", mag);
            int bfs = cap_px(F_TITLE, (int)(U(50) + 0.5), '0'), sfs = cap_px(F_TITLE, (int)(U(33) + 0.5), '0');
            int one = text_w(F_TITLE, bfs, "0"), wbig = text_w(F_TITLE, bfs, big);
            double shift = (wbig - one) / s;       /* (wider numbers: all three move left together) */
            double wx = (id == 8 ? 1536 : 1560) - shift, nx = 1730 - shift;
            const Pic *icon = hud_icon(id);
            if (icon) picture(icon, (int)U(wx - ox), (int)U(932 - oy), (int)U(128), (int)U(72), 255);
            if (id == 8) {                         /* the grenade launcher: the round loaded */
                int r = kind == 0x0D ? 10 : kind == 0x0E ? 11 : 9;
                const Pic *ri = hud_icon(r);
                if (ri) picture(ri, (int)U(1666 - shift - ox), (int)U(952 - oy), (int)U(56), (int)U(32), 255);
            }
            unsigned na = 255;
            if (reloading) na = (unsigned)(150 + 105 * (0.5 + 0.5 * sin(g_frame * 0.25)));
            int ny = (int)U(943 - oy);             /* (the digits' tops; both rows' feet at 993) */
            text_cap(F_TITLE, bfs, '0', (int)U(nx - ox) + 2, ny + 2, 0, 0x000000, 120, 0, big);
            text_cap(F_TITLE, bfs, '0', (int)U(nx - ox), ny, 0, 0xFFFFFF, na, 0, big);
            int sx = (int)U(nx - ox) + wbig + (int)U(12);
            int sy = (int)U(960 - oy);
            text_cap(F_TITLE, sfs, '0', sx + 2, sy + 2, 0, 0x000000, 110, 0, small);
            text_cap(F_TITLE, sfs, '0', sx, sy, 0, 0x9AA1AE, 255, 0, small);
            if (reloading) {
                int fs = cap_px(F_LIGHT, (int)(U(13) + 0.5), 'H');
                text_cap(F_LIGHT, fs, 'H', sx + text_w(F_TITLE, sfs, small), (int)U(920 - oy), 2, 0xE8EBF0, 230, (int)(U(5) + 0.5), "RELOADING");
            }
        }
    }
#undef U
    cv = keep;
    cw = kw;
    ch = kh;
    return hud_buf[i];
}

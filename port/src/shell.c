/* The port's own title menu and pause menu.
 *
 * The title menu stands in for the game's wheel (NEW GAME / LOAD GAME /
 * OPTION) unless the game's own is asked for (respect_menu = 0): the game's
 * main menu screen keeps running underneath, without its wheel or PRESS
 * START, and a choice here is handed to it as the wheel choice it would
 * have made (decomp/title_menu.c), so what follows is the game's own.
 *
 * The pause menu opens with Esc while playing; the game waits meanwhile.
 *
 * Here: the entries, the selection, the input. The front ends draw them
 * (by shell_layout) and carry out what isn't the game's. */
#include "shell.h"
#include "config.h"
#include "rt.h"

static int title_seen = -100;          /* the game's main menu ran (g_frame) */
static int title_req = -1;
static int pause_open;
static int sel, sel_mode;
static uint16_t prev_pad;
static int have_save, have_title;

static ShellItem title_items[] = {
    {"Continue", SA_CONTINUE, 1},
    {"New Game", SA_NEW_GAME, 1},
    {"Load Game", SA_LOAD_GAME, 1},
    {"Options", SA_OPTIONS, 1},
    {"Settings", SA_SETTINGS, 1},
    {"Quit", SA_QUIT, 1},
};
static ShellItem pause_items[] = {
    {"Resume", SA_RESUME, 1},
    {"Items, Files & Map", SA_STATUS, 1},
    {"Quick Save", SA_QUICK_SAVE, 1},
    {"Quick Load", SA_QUICK_LOAD, 1},
    {"Options", SA_GAME_OPTIONS, 1},
    {"Settings", SA_SETTINGS, 1},
    {"Quit to Title", SA_TO_TITLE, 1},
    {"Quit Game", SA_QUIT, 1},
};
#define NTITLE ((int)(sizeof title_items / sizeof title_items[0]))
#define NPAUSE ((int)(sizeof pause_items / sizeof pause_items[0]))

static int title_any = -100;           /* the same, either menu */
int shell_title_up(void) { return (int)g_frame - title_any < 3 && (int)g_frame >= title_any; }

int port_title_menu(void) {
    title_any = (int)g_frame;
    if (!g_cfg.respect_menu) return 0;
    title_seen = (int)g_frame;
    return 1;
}

int port_title_enabled(void) { return g_cfg.respect_menu; }

int port_title_take(void) {
    int r = title_req;
    title_req = -1;
    return r;
}

int shell_mode(void) {
    if (pause_open) return SH_PAUSE;
    if (g_cfg.respect_menu && (int)g_frame - title_seen < 3 && (int)g_frame >= title_seen) return SH_TITLE;
    return SH_OFF;
}

static ShellItem *items(int *n) {
    if (shell_mode() == SH_PAUSE) { *n = NPAUSE; return pause_items; }
    if (!have_save) { *n = NTITLE - 1; return title_items + 1; }   /* Continue only with a quick save to go to */
    *n = NTITLE;
    return title_items;
}

int shell_count(void) { int n; items(&n); return n; }
const ShellItem *shell_item(int i) { int n; ShellItem *it = items(&n); return i >= 0 && i < n ? &it[i] : 0; }

static void fix_sel(void) {
    int n, m = shell_mode();
    ShellItem *it = items(&n);
    if (m != sel_mode) {                       /* a menu newly up: its first entry */
        sel_mode = m;
        sel = 0;
        prev_pad = 0xFFFF;                     /* (buttons still down from before don't count) */
    }
    for (int k = 0; k < n && !it[sel].enabled; k++) sel = (sel + 1) % n;
}

int shell_sel(void) { fix_sel(); return sel; }

void shell_set_have(int save, int title) {
    if (save != have_save && shell_mode() == SH_TITLE) sel = save ? sel + 1 : (sel > 0 ? sel - 1 : 0);   /* (the same entry kept) */
    have_save = save;
    have_title = title;
    title_items[0].enabled = save;
    pause_items[3].enabled = save;
    pause_items[6].enabled = title;
}

void shell_open_pause(void) { pause_open = 1; }
void shell_close(void) { pause_open = 0; }

enum { P_UP = 0x10, P_DOWN = 0x40, P_START = 0x8, P_TRI = 0x1000, P_CIRCLE = 0x2000, P_CROSS = 0x4000, P_SQUARE = 0x8000 };

static int choose(const ShellItem *it) {
    if (!it->enabled) return SA_NONE;
    switch (it->action) {
    case SA_NEW_GAME: title_req = 0x200; return SA_GAME;
    case SA_LOAD_GAME: title_req = 0; return SA_GAME;
    case SA_OPTIONS: title_req = 0x100; return SA_GAME;
    default: return it->action;
    }
}

int shell_input(uint16_t pad, int hover, int click) {
    int n;
    ShellItem *it = items(&n);
    fix_sel();
    uint16_t press = pad & ~prev_pad;
    prev_pad = pad;
    if (hover >= 0 && hover < n && it[hover].enabled) sel = hover;
    if (click && hover >= 0 && hover < n) return choose(&it[hover]);
    if (press & P_UP) {
        for (int k = 0; k < n; k++) { sel = (sel + n - 1) % n; if (it[sel].enabled) break; }
    }
    if (press & P_DOWN) {
        for (int k = 0; k < n; k++) { sel = (sel + 1) % n; if (it[sel].enabled) break; }
    }
    if (press & (P_CROSS | P_CIRCLE | P_START)) return choose(&it[sel]);
    if ((press & (P_TRI | P_SQUARE)) && shell_mode() == SH_PAUSE) return SA_RESUME;
    return SA_NONE;
}

void shell_layout(int i, int *x, int *y, int *w, int *h) {
    if (shell_mode() == SH_PAUSE) {            /* a column in the middle of a panel */
        *w = 300; *h = 34;
        *x = 320 - *w / 2;
        *y = 240 - NPAUSE * 36 / 2 + 24 + i * 36;
    } else {                                   /* down the left, under the logo */
        *w = 220; *h = 30;
        *x = 44;
        *y = 214 + i * 30;
    }
}

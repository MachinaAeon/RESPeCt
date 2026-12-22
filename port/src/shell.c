/* The port's own title menu and pause menu.
 *
 * The title menu stands in for the game's wheels (NEW GAME / LOAD GAME /
 * OPTION, then NEW GAME's difficulty) unless the game's own is asked for
 * (respect_menu = 0): the game's main menu screen keeps running underneath,
 * without its wheel or PRESS START, and a choice here is handed to it
 * (decomp/title_menu.c): LOAD GAME as the wheel's choice (the memory
 * card's saves follow, the game's own), NEW GAME with its difficulty as
 * the difficulty wheel's choice. The menu's sounds are the game's own,
 * played by the game.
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
    {"Settings", SA_SETTINGS, 1},
    {"Quit", SA_QUIT, 1},
};
static ShellItem diff_items[] = {      /* New Game: the difficulty */
    {"Normal", SA_NORMAL, 1},
    {"Easy", SA_EASY, 1},
    {"Back", SA_BACK, 1},
};
static ShellItem pause_items[] = {
    {"Resume", SA_RESUME, 1},
    {"Items, Files & Map", SA_STATUS, 1},
    {"Quick Save", SA_QUICK_SAVE, 1},
    {"Quick Load", SA_QUICK_LOAD, 1},
    {"Settings", SA_SETTINGS, 1},
    {"Quit to Title", SA_TO_TITLE, 1},
    {"Quit Game", SA_QUIT, 1},
};
static int title_sub;                  /* the difficulty's list is up */
static int leaving;                    /* a choice was handed to the game: the menu fades out with the title */
static int t_frame = -100, t_screen, t_state, t_fade = 0x80, t_done;   /* the title's last frame: when, its screen and step, brightness, save fade done */
static int sound;                      /* a menu sound for the game to play */
#define NTITLE ((int)(sizeof title_items / sizeof title_items[0]))
#define NDIFF ((int)(sizeof diff_items / sizeof diff_items[0]))
#define NPAUSE ((int)(sizeof pause_items / sizeof pause_items[0]))

static int title_any = -100;           /* the same, either menu */
int shell_title_up(void) { return (int)g_frame - title_any < 3 && (int)g_frame >= title_any; }

int port_title_menu(void) {
    title_any = (int)g_frame;
    if (!g_cfg.respect_menu) return 0;
    title_seen = (int)g_frame;
    if (leaving && title_req < 0) leaving = 0;   /* (back on the main menu: the choice was taken) */
    return 1;
}

void port_title_frame(int screen, int state, int fade, int load_done) {
    t_frame = (int)g_frame;
    t_screen = screen;
    t_state = state;
    t_fade = fade;
    t_done = load_done;
}

/* Fading out with the title: after a choice, while the game's leaving
 * screens run (0xE: into the game; 0xF: to the saves, until its fade is done). */
static int fading(void) {
    if (!leaving) return 0;
    int on = (int)g_frame - t_frame < 3 && (int)g_frame >= t_frame && (t_screen == 0xE || (t_screen == 0xF && !t_done));
    if (!on && (int)g_frame - title_seen > 3) leaving = 0;
    return on;
}

/* The game's title fading in (screen 9, once it's set up) before its main
 * menu runs, and out again after a while alone (0x12: to the demo): the
 * port's picture and menu do, in its place; nothing can be chosen yet. */
static int passing(void) {
    return (int)g_frame - t_frame < 3 && (int)g_frame >= t_frame && ((t_screen == 9 && t_state > 0) || t_screen == 0x12);
}

int shell_title_leaving(void) { return fading() || passing(); }

int shell_title_bright(void) {
    if (!fading() && !passing()) return 255;
    int f = t_fade < 0 ? 0 : t_fade > 0x80 ? 0x80 : t_fade;
    return f * 255 / 0x80;
}

int port_title_enabled(void) { return g_cfg.respect_menu; }

int port_title_take(void) {
    int r = title_req;
    title_req = -1;
    return r;
}

int port_title_sound(void) {
    int s = sound;
    sound = 0;
    return shell_mode() == SH_TITLE ? s : 0;
}

int shell_mode(void) {
    if (pause_open) return SH_PAUSE;
    if (g_cfg.respect_menu && (int)g_frame - title_seen < 3 && (int)g_frame >= title_seen) return SH_TITLE;
    if (g_cfg.respect_menu && (fading() || passing())) return SH_TITLE;
    return SH_OFF;
}

static int choose(const ShellItem *it);

static ShellItem *items(int *n) {
    if (shell_mode() == SH_PAUSE) { *n = NPAUSE; return pause_items; }
    if (title_sub) { *n = NDIFF; return diff_items; }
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
        title_sub = 0;
        prev_pad = 0xFFFF;                     /* (buttons still down from before don't count) */
    }
    for (int k = 0; k < n && !it[sel].enabled; k++) sel = (sel + 1) % n;
}

int shell_sel(void) { fix_sel(); return sel; }

void shell_set_have(int save, int title) {
    if (save != have_save && shell_mode() == SH_TITLE && !title_sub) sel = save ? sel + 1 : (sel > 0 ? sel - 1 : 0);   /* (the same entry kept) */
    have_save = save;
    have_title = title;
    title_items[0].enabled = save;
    pause_items[3].enabled = save;
    pause_items[6].enabled = title;
}

int shell_back(void) {
    if (shell_mode() != SH_TITLE || !title_sub) return 0;
    choose(&diff_items[NDIFF - 1]);
    return 1;
}

void shell_open_pause(void) { pause_open = 1; }
void shell_close(void) { pause_open = 0; }

enum { P_UP = 0x10, P_DOWN = 0x40, P_START = 0x8, P_TRI = 0x1000, P_CIRCLE = 0x2000, P_CROSS = 0x4000, P_SQUARE = 0x8000 };

static int choose(const ShellItem *it) {
    if (!it->enabled) return SA_NONE;
    sound = it->action == SA_BACK ? 3 : 2;
    switch (it->action) {
    case SA_NEW_GAME: title_sub = 1; sel = 0; return SA_NONE;
    case SA_BACK: title_sub = 0; sel = have_save ? 1 : 0; return SA_NONE;
    case SA_NORMAL: title_req = TITLE_NORMAL; leaving = 1; return SA_GAME;
    case SA_EASY: title_req = TITLE_EASY; leaving = 1; return SA_GAME;
    case SA_LOAD_GAME: title_req = TITLE_LOAD; leaving = 1; return SA_GAME;
    default: return it->action;
    }
}

int shell_input(uint16_t pad, int hover, int click) {
    if (leaving || passing()) { prev_pad = pad; return SA_NONE; }   /* (a choice made, or the title coming or going: the menu only fades now) */
    int n;
    ShellItem *it = items(&n);
    fix_sel();
    static int last_hover = -1;
    uint16_t press = pad & ~prev_pad;
    int was = sel;
    prev_pad = pad;
    if (hover != last_hover && hover >= 0 && hover < n && it[hover].enabled) sel = hover;   /* (the pointer moved onto it) */
    last_hover = hover;
    if (click && hover >= 0 && hover < n) return choose(&it[hover]);
    if (press & P_UP) {
        for (int k = 0; k < n; k++) { sel = (sel + n - 1) % n; if (it[sel].enabled) break; }
    }
    if (press & P_DOWN) {
        for (int k = 0; k < n; k++) { sel = (sel + 1) % n; if (it[sel].enabled) break; }
    }
    if (sel != was) sound = 1;
    if (press & (P_CROSS | P_CIRCLE | P_START)) return choose(&it[sel]);
    if (press & (P_TRI | P_SQUARE)) {
        if (shell_mode() == SH_PAUSE) return SA_RESUME;
        if (title_sub) return choose(&diff_items[NDIFF - 1]);   /* (Back) */
    }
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

/* The PC port's mouse pointer in the game's menus (the "Mouse in menus"
 * setting). Not Capcom's code.
 *
 * The game's menus only know a pad, so the pointer works them through it:
 * each frame the front end hands over where the pointer is in the game's
 * 320x240 picture, and gets back the pad buttons to hold. Pointing at an
 * entry taps the direction that brings the game's own cursor to it, a
 * click taps OK, a right click cancel, the wheel scrolls a list.
 *
 * A screen is known by its input function having run: the natives call
 * menu_mouse_mark() each frame they take input (a thread function resumed
 * from a save state would miss a hook, the panel callbacks and the frame
 * functions are called fresh). With no mark the front end keeps its old
 * way (mouse movement as d-pad taps).
 */
#include "status.h"
#include "menu_mouse.h"
#include "rt.h"

enum { B_UP = 0x10, B_RIGHT = 0x20, B_DOWN = 0x40, B_LEFT = 0x80, B_CROSS = 0x4000, B_SQUARE = 0x8000 };

static int mm_kind, mm_age = 99, mm_low;
static uint16_t tap_bits;
static int tap_t;                 /* a tap: held while above 2, then let go */
static int wait_t, wait_val;      /* after a direction: until the cursor has moved */
static int cool;                  /* ... and a few frames more: the move may start an animation */
static int steps;                 /* a list: places still to go (+ down) */
static int hover;                 /* the pointer has moved: the cursor follows it */
static int last_x = -1, last_y = -1, was_left, was_right;

void menu_mouse_mark(int kind) {
    mm_kind = kind;
    mm_age = 0;
    mm_low = 0;
}
void menu_mouse_mark_low(int kind) {
    if (!mm_low && mm_kind != MM_NONE && mm_age < 4) return;
    mm_kind = kind;
    mm_age = 0;
    mm_low = 1;
}

/* The title (title_Frame): the wheel once start has been pressed, the
 * cards' wheel, the options (0x80082478: 1 their wheel, else a page). */
void menu_mouse_title(void) {
    s32 scr = GV(s32, 0x800805D4);
    if (scr == 0xA) {                                /* PRESS START: a click is start; then the wheel */
        u32 f = GV(u32, 0x80080ED4);
        menu_mouse_mark(f & 8 ? MM_WHEEL : f & 4 ? MM_BUSY : MM_START);
    }
    else if (scr == 0xC) menu_mouse_mark(MM_WHEEL);
    else if (scr == 0x10) {
        /* the options: 0x80082478 the page, 0x8008247C its step (2 the
         * rows, 3 a value), 0x80082494 the row; the key page's own step
         * 0x80082490 (3: the pad's layouts) and choice 0x80082498 */
        u32 page = GV(u32, 0x80082478), sub = GV(u32, 0x8008247C);
        int mode = sub == 2 ? 1 : sub == 3 ? 2 : 0, row = GV(s32, 0x80082494);
        if (page == 1) menu_mouse_mark(sub == 2 ? MM_OPTWHEEL : MM_BUSY);
        else if (page == 6) menu_mouse_option_page(OP_SOUND, mode, row);
        else if (page == 3) menu_mouse_option_page(OP_ADJUST, mode, row);
        else if (page == 4) menu_mouse_option_page(OP_KEY, GV(u32, 0x80082490) == 3, GV(s32, 0x80082498));
        else menu_mouse_mark(MM_IDLE);               /* the monitor's picture, vibration: a click is OK */
    }
}

/* The in-game options (option.c): 0x800CCBCC the page, 0x800CCBD0 its
 * step, 0x800CCBE8 the row (the key page: step 0x800CCBE4, choice
 * 0x800CCBEC). */
void menu_mouse_option(void) {
    u32 page = GV(u32, 0x800CCBCC), st = GV(u32, 0x800CCBD0);
    int mode = st == 2 ? 1 : st == 3 ? 2 : 0, row = GV(s32, 0x800CCBE8);
    option_frame_mark();
    if (page == 0) return;
    if (page == 1) menu_mouse_mark(st == 2 ? MM_OPTWHEEL : MM_BUSY);
    else if (page == 6) menu_mouse_option_page(OP_SOUND, mode, row);
    else if (page == 3) menu_mouse_option_page(OP_ADJUST, mode, row);
    else if (page == 4) menu_mouse_option_page(OP_KEY, GV(u32, 0x800CCBE4) == 3, GV(s32, 0x800CCBEC));
    else if (page == 2) menu_mouse_option_page(OP_RESET, st == 2, row);
    else menu_mouse_mark(MM_IDLE);
}

/* ---- places given by the screen ---- */
typedef struct { short x, y, w, h; short idx; uint16_t bits; char hold; } Dyn;
static Dyn dyn[12];
static int dyn_n, dyn_cur, dyn_wrap, dyn_drag, dragging;
static int map_pan_x, map_pan_y, map_zoom;
uint32_t gte_read_ctrl(int r);
static uint16_t dyn_inc, dyn_dec, dyn_wheel_up, dyn_wheel_down;

static void dyn_begin(int cur, uint16_t inc, uint16_t dec, int wrap) {
    menu_mouse_mark(MM_DYN);
    dyn_n = 0; dyn_cur = cur; dyn_inc = inc; dyn_dec = dec; dyn_wrap = wrap; dyn_drag = 0;
    dyn_wheel_up = dyn_wheel_down = 0;
}
static void dyn_add(int idx, int x, int y, int w, int h, uint16_t bits, int hold) {
    if (dyn_n < 12) dyn[dyn_n++] = (Dyn){(short)x, (short)y, (short)w, (short)h, (short)idx, bits, (char)hold};
}
/* A value's box: its left part lowers, its right part raises (held:
 * the game's own repeat), the middle is OK; the wheel changes it too.
 * (The game itself raises a volume with left: the pointer puts that
 * right, the right arrow raises.) */
static void dyn_value(int x, int y, int w, int h, uint16_t up, uint16_t down) {   /* up: raises, on the right */
    dyn_begin(-1, 0, 0, 0);
    dyn_add(-1, x, y, w / 3, h, down, 1);
    dyn_add(-1, x + w / 3, y, w - 2 * (w / 3), h, B_CROSS, 0);
    dyn_add(-1, x + w - w / 3, y, w / 3, h, up, 1);
    dyn_wheel_up = up; dyn_wheel_down = down;
}

/* The file viewer: 1 the binder or EXIT, 6 the files to leaf through
 * (the arrows beside the book, EXIT before the first), 8 a file's pages. */
void menu_mouse_files(int mode) {
    if (mode == 1) {
        dyn_begin(-1, 0, 0, 0);
        dyn_add(-1, 92, 52, 62, 86, B_CROSS, 0);     /* the binder: open it */
        dyn_add(-1, 168, 82, 60, 30, B_SQUARE, 0);   /* EXIT */
    } else if (mode == 6) {
        dyn_begin(-1, 0, 0, 0);
        dyn_add(-1, 108, 72, 114, 62, B_CROSS, 0);   /* the book */
        dyn_add(-1, 56, 78, 52, 50, B_LEFT, 0);      /* the arrows beside it (and EXIT, left of the first) */
        dyn_add(-1, 222, 78, 52, 50, B_RIGHT, 0);
        dyn_wheel_up = B_LEFT; dyn_wheel_down = B_RIGHT;
    } else if (mode == 8) {                          /* reading: the sides turn the pages */
        dyn_begin(-1, 0, 0, 0);
        dyn_add(-1, 0, 40, 120, 200, B_LEFT, 0);
        dyn_add(-1, 200, 40, 120, 200, B_RIGHT, 0);
        dyn_add(-1, 120, 40, 80, 200, B_CROSS, 0);
        dyn_wheel_up = B_LEFT; dyn_wheel_down = B_RIGHT;
    } else menu_mouse_mark(MM_BUSY);
}

/* The map: the wheel goes through the floors; EXIT and ZOOM to click. */
void menu_mouse_map_floors(void) {
    dyn_begin(-1, 0, 0, 0);
    dyn_drag = 1;
}

/* The map looked around: dragged with the left button, the wheel zooms.
 * From status_MapModel with the model's place (x, y, z in the view): moved
 * for this frame's drawing only. Back to the game's own view each time the
 * map opens. */
static uint32_t map_frame;
void menu_mouse_map_view(s32 *t) {
    if (g_frame - map_frame > 30) map_pan_x = map_pan_y = map_zoom = 0;
    map_frame = g_frame;
    if (!map_pan_x && !map_pan_y && !map_zoom) return;
    double z = t[2];
    for (int i = 0; i < (map_zoom > 0 ? map_zoom : -map_zoom); i++) z = map_zoom > 0 ? z * 0.8 : z / 0.8;
    if (z < 220) z = 220;
    if (z > 2600) z = 2600;
    s32 h = (s32)(gte_read_ctrl(26) & 0xFFFF);
    if (h < 1) h = 1;
    t[2] = (s32)z;
    t[0] += (s32)(map_pan_x * z / h);
    t[1] += (s32)(map_pan_y * z / h);
}
void menu_mouse_map_choice(int choice) {
    (void)choice;
    dyn_begin(-1, 0, 0, 0);
    dyn_add(-1, 6, 114, 56, 28, B_SQUARE, 0);        /* EXIT: any button but OK closes the map */
    dyn_add(-1, 248, 114, 56, 28, B_CROSS, 0);       /* ZOOM (the choice it starts on) */
    dyn_drag = 1;
}

/* The load and save screens. A yes / no question (0 yes, 1 no): the two
 * words, under the question. A list of slots, laid out by the cards that
 * are in: the wheel moves the cursor, a click chooses. */
void menu_mouse_yesno(int cur) {
    dyn_begin(cur, B_RIGHT, B_LEFT, 0);
    dyn_add(0, 110, 150, 68, 84, 0, 0);
    dyn_add(1, 178, 150, 62, 84, 0, 0);
}
/* The list of saves (15 and EXIT, five rows shown from `top`, going
 * round): point at a row, click; the wheel goes through them. */
void menu_mouse_savelist(int sel, int top) {
    dyn_begin(sel, B_DOWN, B_UP, 16);
    for (int r = 0; r < 5; r++) dyn_add((top + r) & 15, 8, 45 + 30 * r, 304, 30, 0, 0);
    dyn_wheel_up = B_UP; dyn_wheel_down = B_DOWN;
}
void menu_mouse_slots(void) {
    dyn_begin(-1, 0, 0, 0);
    dyn_add(-1, 0, 0, 320, 240, B_CROSS, 0);
    dyn_wheel_up = B_UP; dyn_wheel_down = B_DOWN;
}

void menu_mouse_option_page(int page, int mode, int cur) {
    static const short adj[4][4] = {{118, 145, 84, 30}, {54, 105, 84, 30}, {118, 62, 84, 33}, {182, 105, 84, 30}};
    if (mode == 0) { menu_mouse_mark(MM_BUSY); return; }
    if (page == OP_SOUND) {                          /* four rows; the value's box beside its row */
        if (mode == 2) { dyn_value(135, 48 + 32 * cur + 4, 128, 24, B_LEFT, B_RIGHT); return; }
        dyn_begin(cur, B_DOWN, B_UP, 0);
        for (int i = 0; i < 4; i++) dyn_add(i, 49, 48 + 32 * i, 77, 32, 0, 0);
    } else if (page == OP_ADJUST) {                  /* EXIT, LEFT&RIGHT, UP&DOWN, DEFAULT: left goes on, wrapping */
        if (mode == 2 && cur >= 0 && cur < 4) { dyn_value(adj[cur][0], adj[cur][1], adj[cur][2], adj[cur][3], B_RIGHT, B_LEFT); return; }
        dyn_begin(cur, B_LEFT, B_RIGHT, 4);
        for (int i = 0; i < 4; i++) dyn_add(i, adj[i][0], adj[i][1], adj[i][2], adj[i][3], 0, 0);
    } else if (page == OP_KEY) {                     /* the layouts A, B, C and EXIT along the top */
        dyn_begin(cur, B_RIGHT, B_LEFT, 0);
        for (int i = 0; i < 4; i++) dyn_add(i, i == 3 ? 232 : 20 + 70 * i, 45, 68, 20, 0, 0);
    } else {                                         /* GAME RESET? YES / NO */
        dyn_begin(cur, B_RIGHT, B_LEFT, 0);
        dyn_add(0, 114, 124, 46, 20, 0, 0);
        dyn_add(1, 170, 124, 38, 20, 0, 0);
    }
}

/* ---- places to click ---- */
typedef struct { short x, y, w, h; uint16_t bits; char label, hold; } Zone;
static const Zone z_wheel[] = {
    {90, 117, 24, 22, B_LEFT, 0, 1}, {211, 117, 24, 22, B_RIGHT, 0, 1}, {116, 117, 93, 22, B_CROSS, 0, 0}, {0}};
static const Zone z_optwheel[] = {
    {90, 156, 24, 22, B_LEFT, 0, 1}, {203, 156, 24, 22, B_RIGHT, 0, 1}, {104, 104, 116, 44, B_CROSS, 0, 0},
    {0, 84, 102, 60, B_RIGHT, 0, 0}, {222, 84, 98, 60, B_LEFT, 0, 0}, {0}};   /* the items beside it: a click brings one to the front */
static const Zone z_pad[] = {                /* a row along the top, clear of the screens' own pictures */
    {185, 3, 18, 14, B_LEFT, 'L', 1}, {204, 3, 18, 14, B_UP, 'U', 1}, {223, 3, 18, 14, B_DOWN, 'D', 1},
    {242, 3, 18, 14, B_RIGHT, 'R', 1}, {261, 3, 24, 14, B_CROSS, 'O', 0}, {286, 3, 31, 14, B_SQUARE, 'B', 0}, {0}};
static const Zone *zones;
static int zone_hot = -1;

static const Zone *kind_zones(int kind) {
    return kind == MM_WHEEL ? z_wheel : kind == MM_OPTWHEEL ? z_optwheel : kind == MM_PAD ? z_pad : 0;
}

int menu_mouse_zone(int i, int *x, int *y, int *w, int *h, int *label, int *hot) {
    if (!zones || i < 0) return 0;
    for (int k = 0; k <= i; k++) if (!zones[k].w) return 0;
    *x = zones[i].x; *y = zones[i].y; *w = zones[i].w; *h = zones[i].h;
    *label = zones[i].label;
    *hot = i == zone_hot;
    return 1;
}

/* ---- the in-game options closed by their own key ---- */
static uint32_t opt_frame;
static int close_t;
static int option_up(void) { return opt_frame && g_frame - opt_frame < 8; }
void option_frame_mark(void) { opt_frame = g_frame ? g_frame : 1; }
void option_close_request(void) { if (option_up()) close_t = 300; }
int option_close_take(void) { int t = close_t; close_t = 0; return t != 0; }
uint16_t option_close_pad(void) {
    if (!close_t) return 0;
    if (!option_up()) { close_t = 0; return 0; }
    close_t--;
    return close_t % 20 >= 17 ? B_SQUARE : 0;      /* back out of a page, until the wheel is up */
}

static void tap(uint16_t bits) { tap_bits = bits; tap_t = 4; }
static void step(uint16_t bits, int cursor, int wait) { tap(bits); wait_val = cursor; wait_t = 40; cool = wait; }

/* A panel's place in the picture. */
static void panel_box(u32 p, int *x, int *y, int *w, int *h) {
    *x = 160 + GV(s16, p + 0x10) / 16;
    *y = 120 + GV(s16, p + 0x12) / 16;
    *w = GV(s16, p + 8);
    *h = GV(s16, p + 0xA);
}

/* The command menu's entry under the pointer, -1 none. */
static int menu_entry(int px, int py) {
    int n = MENU_COUNT;
    if (n > 8) n = 8;
    for (int i = 0; i < n; i++) {
        int x, y, w, h;
        panel_box(pnl_s(MENU_PANEL(i)), &x, &y, &w, &h);
        if (px >= x && px < x + w && py >= y - 2 && py < y + h + 2) return i;
    }
    return -1;
}

/* The item list: five rows, the cursor's always the middle one. Returns
 * the row under the pointer as places from the cursor (-2..2), 10/11 for
 * the scroll arrows (up, down), 99 for none. */
static int list_row(int px, int py) {
    if (INV_PANEL(1) == 0xFF) return 99;
    int x, y, w, h;
    panel_box(pnl(INV_PANEL(1)), &x, &y, &w, &h);     /* the cursor's bar */
    int top = y - 2 * 19;
    if (py < top || py >= top + 5 * 19) return 99;
    if (px >= x + w + 1 && px < x + w + 14) return py < y + h / 2 ? 10 : 11;
    if (px < x || px >= x + w) return 99;
    return (py - top) / 19 - 2;
}

int menu_mouse(int x, int y, int left, int right, int wheel, uint16_t *bits) {
    int kind = mm_kind;
    /* widescreen: the menus' 2D is drawn squeezed toward the centre (gpu.c),
     * so the pointer's place on the picture is that much further out on
     * the game's 320 */
    if (g_widescreen && x >= 0) x = 160 + (x - 160) * 4 / 3;
    int l_edge = left && !was_left, r_edge = right && !was_right;
    int moved = x != last_x || y != last_y;
    int move_x = last_x < 0 ? 0 : x - last_x, move_y = last_x < 0 ? 0 : y - last_y;
    was_left = left; was_right = right; last_x = x; last_y = y;
    *bits = 0;
    if (mm_age < 99) mm_age++;
    if (mm_age > 6) kind = mm_kind = MM_NONE;
    if (kind == MM_NONE || kind == MM_OLD) {
        tap_t = wait_t = steps = hover = cool = 0;
        zones = 0;
        return 0;
    }
    zones = kind_zones(kind);
    zone_hot = -1;
    if (moved) hover = 1;
    /* the wheel: a place a notch; nothing is kept for after it stops */
    if (wheel && kind == MM_LIST && !tap_t && !cool) steps = wheel > 0 ? -1 : 1;
    if (cool) cool--;
    if (tap_t) {
        if (tap_t > 2) *bits = tap_bits;
        tap_t--;
        return 1;
    }
    if (kind == MM_BUSY || cool) return 1;
    if (r_edge) { steps = 0; tap(B_SQUARE); return 1; }
    if (zones) {
        for (int i = 0; zones[i].w; i++)
            if (x >= zones[i].x && x < zones[i].x + zones[i].w && y >= zones[i].y && y < zones[i].y + zones[i].h) { zone_hot = i; break; }
        if (zone_hot >= 0) {
            const Zone *z = &zones[zone_hot];
            if (z->hold) { if (left) *bits = z->bits; }      /* held: the game's own repeat */
            else if (l_edge) tap(z->bits);
        }
        if (wheel && !left) {
            if (kind == MM_PAD) tap(wheel > 0 ? B_UP : B_DOWN);
            else tap(wheel > 0 ? B_LEFT : B_RIGHT);
        }
        return 1;
    }
    if (kind == MM_IDLE) {
        if (l_edge) tap(B_CROSS);
        return 1;
    }
    if (kind == MM_START) {
        if (l_edge) tap(0x8);
        return 1;
    }
    if (kind == MM_DYN) {
        int at = -1;
        for (int i = 0; i < dyn_n; i++)
            if (x >= dyn[i].x && x < dyn[i].x + dyn[i].w && y >= dyn[i].y && y < dyn[i].y + dyn[i].h) { at = i; break; }
        steps = 0;
        if (dyn_drag) {                              /* the map: drag it about, the wheel zooms */
            if (!left) dragging = 0;
            if (l_edge && at < 0) { dragging = 1; return 1; }
            if (dragging) {
                map_pan_x += move_x; map_pan_y += move_y;
                if (map_pan_x > 220) map_pan_x = 220;
                if (map_pan_x < -220) map_pan_x = -220;
                if (map_pan_y > 180) map_pan_y = 180;
                if (map_pan_y < -180) map_pan_y = -180;
                return 1;
            }
            if (wheel) {
                map_zoom += wheel > 0 ? 1 : -1;
                if (map_zoom > 5) map_zoom = 5;
                if (map_zoom < -4) map_zoom = -4;
            }
        } else dragging = 0;
        if (wheel && !left && dyn_wheel_up) { tap(wheel > 0 ? dyn_wheel_up : dyn_wheel_down); return 1; }
        if (at < 0) return 1;
        if (dyn[at].idx < 0) {                       /* a part that works a button */
            if (dyn[at].hold) { if (left) *bits = dyn[at].bits; }
            else if (l_edge) tap(dyn[at].bits);
            return 1;
        }
        if (wait_t && dyn_cur == wait_val) { wait_t--; return 1; }
        wait_t = 0;
        if (dyn[at].idx == dyn_cur) {
            hover = 0;
            if (l_edge) tap(B_CROSS);
        } else if (hover || l_edge) {
            int d = dyn[at].idx - dyn_cur;
            if (dyn_wrap && (d > dyn_wrap / 2 || d < -dyn_wrap / 2)) d = -d;   /* the short way round */
            step(d > 0 ? dyn_inc : dyn_dec, dyn_cur, 0);
        }
        return 1;
    }
    if (kind == MM_MENU) {
        int cur = MENU_CURSOR, at = menu_entry(x, y);
        steps = 0;
        if (wait_t && cur == wait_val) { wait_t--; return 1; }
        wait_t = 0;
        if (at < 0) return 1;
        if (at == cur) {
            hover = 0;
            if (l_edge) tap(B_CROSS);
        } else if (hover || l_edge) {
            step(at > cur ? B_RIGHT : B_LEFT, cur, 0);
        }
        return 1;
    }
    if (kind == MM_LIST) {
        int cur = LIST_CURSOR, row = list_row(x, y);
        if (l_edge) {
            if (row == 0) { steps = 0; tap(B_CROSS); return 1; }
            if (row == 10) steps = -1;
            else if (row == 11) steps = 1;
            else if (row != 99) steps = row;
        }
        if (wait_t && cur == wait_val) { wait_t--; return 1; }
        wait_t = 0;
        if (steps > 0) { steps--; step(B_DOWN, cur, 8); }
        else if (steps < 0) { steps++; step(B_UP, cur, 8); }
        return 1;
    }
    return 1;
}

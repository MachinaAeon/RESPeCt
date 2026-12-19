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

enum { B_UP = 0x10, B_RIGHT = 0x20, B_DOWN = 0x40, B_LEFT = 0x80, B_CROSS = 0x4000, B_SQUARE = 0x8000 };

static int mm_kind, mm_age = 99;
static uint16_t tap_bits;
static int tap_t;                 /* a tap: held while above 2, then let go */
static int wait_t, wait_val;      /* after a direction: until the cursor has moved */
static int cool;                  /* ... and a few frames more: the move may start an animation */
static int steps;                 /* a list: places still to go (+ down) */
static int hover;                 /* the pointer has moved: the cursor follows it */
static int last_x = -1, last_y = -1, was_left, was_right;

void menu_mouse_mark(int kind) {
    if (kind == MM_IDLE && mm_kind > MM_IDLE && mm_age < 4) return;
    mm_kind = kind;
    mm_age = 0;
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
    int l_edge = left && !was_left, r_edge = right && !was_right;
    int moved = x != last_x || y != last_y;
    was_left = left; was_right = right; last_x = x; last_y = y;
    *bits = 0;
    if (mm_age < 99) mm_age++;
    if (mm_age > 6) kind = mm_kind = MM_NONE;
    if (kind == MM_NONE || kind == MM_OLD) {
        tap_t = wait_t = steps = hover = cool = 0;
        return 0;
    }
    if (moved) hover = 1;
    if (wheel && (kind == MM_LIST || kind == MM_BUSY)) {
        steps -= wheel;
        if (steps > 6) steps = 6;
        if (steps < -6) steps = -6;
    }
    if (cool) cool--;
    if (tap_t) {
        if (tap_t > 2) *bits = tap_bits;
        tap_t--;
        return 1;
    }
    if (kind == MM_BUSY || cool) return 1;
    if (r_edge) { steps = 0; tap(B_SQUARE); return 1; }
    if (kind == MM_IDLE) {
        if (l_edge) tap(B_CROSS);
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

/* The PC port's mouse pointer in the game's menus: see menu_mouse.c. */
#ifndef MENU_MOUSE_H
#define MENU_MOUSE_H
#include <stdint.h>

enum {
    MM_NONE,    /* no screen with a layout is up */
    MM_IDLE,    /* a known screen, nothing to point at: a click is OK */
    MM_BUSY,    /* a known screen, moving: the buttons wait */
    MM_MENU,    /* the status screen's command menu */
    MM_LIST,    /* the status screen's item list */
    MM_OLD,     /* a screen left to the old way (movement as d-pad taps) */
    MM_WHEEL,   /* the title's wheel (NEW GAME / LOAD GAME / OPTION, the cards): its arrows and its word */
    MM_OPTWHEEL,/* the options' wheel: its arrows, the item in front, the ones beside it */
    MM_PAD,     /* a screen worked by buttons to click: arrows, OK, Back */
    MM_START,   /* PRESS START: a click is start */
    MM_DYN      /* places given this frame: entries to point at, parts that work a button */
};

/* From a screen's input function, each frame it runs. */
void menu_mouse_mark(int kind);

/* From the front end, once a frame: the pointer in the 320x240 picture,
 * the buttons held, the wheel's notches (+ up). Returns 0 when the screen
 * has no layout, else 1 with the pad buttons to hold in *bits. */
int menu_mouse(int x, int y, int left, int right, int wheel, uint16_t *bits);

/* The same, but a mark of this frame by the screen's own input function wins. */
void menu_mouse_mark_low(int kind);
/* An options page (the title's and the in-game menu's are drawn alike):
 * which, 1 picking a row / 2 changing its value / 0 neither, the row. */
enum { OP_SOUND, OP_ADJUST, OP_KEY, OP_RESET };
void menu_mouse_option_page(int page, int mode, int cur);
/* The status screen's file viewer (its step) and map (the floors; the
 * EXIT / ZOOM choice). */
void menu_mouse_files(int mode);
void menu_mouse_map_floors(void);
void menu_mouse_map_choice(int choice);
void menu_mouse_map_view(int32_t *t);
/* The load and save screens: a yes / no question (0 yes, 1 no), a list of slots. */
void menu_mouse_yesno(int cur);
void menu_mouse_slots(void);
void menu_mouse_savelist(int sel, int top);
/* From option_Frame: the in-game options. */
void menu_mouse_option(void);
/* From title_Frame: the title's screens. */
void menu_mouse_title(void);

/* The places to click on this screen, for the front end to draw: place i
 * (0 when there is none) with its box in the 320x240 picture, its label
 * ('L' 'R' 'U' 'D' arrows, 'O' OK, 'B' back; 0: the game draws it) and
 * whether the pointer is on it. */
int menu_mouse_zone(int i, int *x, int *y, int *w, int *h, int *label, int *hot);

/* The in-game options closed by the key that opens them: the request (from
 * the front end, when the key goes down), the pad buttons that back out of
 * a page (each frame), and the wheel taking it (option.c). */
void option_close_request(void);
uint16_t option_close_pad(void);
int option_close_take(void);
void option_frame_mark(void);

#endif

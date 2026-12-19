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
    MM_OLD      /* a screen without a layout yet */
};

/* From a screen's input function, each frame it runs. */
void menu_mouse_mark(int kind);

/* From the front end, once a frame: the pointer in the 320x240 picture,
 * the buttons held, the wheel's notches (+ up). Returns 0 when the screen
 * has no layout, else 1 with the pad buttons to hold in *bits. */
int menu_mouse(int x, int y, int left, int right, int wheel, uint16_t *bits);

#endif

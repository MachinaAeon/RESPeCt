/* RESPeCt's inventory: see inv.c. */
#ifndef INV_H
#define INV_H
#include <stdint.h>

/* The front end's side. */
int inv_shown(void);            /* RESPeCt's inventory covers the picture now */
int inv_busy(void);             /* the game is carrying out a choice: run it as fast as it goes */

typedef struct {
    uint16_t pad;               /* the pad's buttons (PS_* bits) this frame */
    int x, y;                   /* the pointer, in the canvas (-1: none) */
    int left, right;            /* buttons held */
    int wheel;                  /* notches, + up */
} InvInput;
void inv_input(const InvInput *in);
void inv_back(void);            /* Esc: back from a combine, else close */
int inv_status_page(void);      /* the game's own File or Map page is up (from the inventory's tabs) */
void inv_page_back(void);       /* Esc on it: the way back to the items (covered) */
uint16_t inv_game_pad(uint16_t pad);   /* what of the pad the game gets meanwhile (a message of its own waiting) */

/* The screen, drawn into a w x h canvas (0xAARRGGBB, rows w apart). Returns
 * the canvas (NULL: not shown), *dirty 1 when it changed. */
const uint32_t *inv_render(int w, int h, int *dirty);

/* The game's side (decomp/status_screen.c, item_check.c), each frame. */
void port_inv_status_frame(int mode);             /* the status screen runs (its g_statusRequest) */
int port_inv_list(int *place, int *cancel);       /* the item list reads the pad: 1 = choose *place now */
int port_inv_menu(int menu, int *index, int *cancel);   /* a command menu reads the pad: 1 = choose *index */
int port_inv_close(void);                         /* 1: close the screen now */
int port_inv_check(void);                         /* the Check picture waits: 1 = put it away */
int port_inv_sound(void);                         /* a menu sound to play (the game's own), -1 none */
uint16_t inv_pad_latch(uint16_t pad);
int port_hud_hide(void);                          /* the game's HUD panel about to be drawn: 1 = don't (RESPeCt's HUD is up) */
int port_reticle_hide(void);                       /* the game is about to draw its aiming reticle: 1 = don't, RESPeCt's is shown */
#define HUD_BLOCKS 3                               /* the condition, the weapon, the reticle */
const uint32_t *inv_hud_block(int i, int pw, int ph, int *x, int *y, int *w, int *h);   /* RESPeCt's HUD: block i in a picture pw x ph, premultiplied */
int inv_map_area(int w, int h, int wide, int *x, int *y, int *pw, int *ph);   /* the game's map in RESPeCt's page: its picture's box */
const uint32_t *inv_map_render(int w, int h, int wide, int *hx, int *hy, int *hw, int *hh);   /* that page (clear in the picture's box) */
int inv_map_pointer(int x, int y, int click);    /* the pointer there: 1 = a tab clicked, leave the map (the game's back) */             /* the game's pad after the inventory: buttons held from it kept back */
int port_inv_files(int mode, int count, int *cursor);   /* the file viewer's list: 1 = OK (on *cursor), 2 = back */
int port_inv_page(int page, int pages, uint32_t panel);           /* a file's page: +1 / -1 turn, 2 close */

#endif

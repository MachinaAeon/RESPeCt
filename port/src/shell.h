/* The port's own title menu and pause menu: see shell.c. */
#ifndef SHELL_H
#define SHELL_H
#include <stdint.h>

enum { SH_OFF, SH_TITLE, SH_PAUSE };

enum {                      /* what an entry does */
    SA_NONE,
    SA_CONTINUE,            /* load the newest quick save */
    SA_NEW_GAME, SA_LOAD_GAME, SA_OPTIONS,   /* the game's own (title) */
    SA_SETTINGS,            /* the port's settings */
    SA_QUIT,                /* close RESPeCt */
    SA_RESUME,              /* (pause) back to the game */
    SA_STATUS,              /* the status screen: items, files, map */
    SA_GAME_OPTIONS,        /* the game's options */
    SA_QUICK_SAVE, SA_QUICK_LOAD,
    SA_TO_TITLE,            /* back to the title screen */
    SA_GAME,                /* (handed to the game: nothing for the front end to do) */
    SA_NORMAL, SA_EASY,     /* (title, New Game's difficulty) */
    SA_BACK                 /* (title, from the difficulty back to the menu) */
};

typedef struct {
    const char *label;
    int action;
    int enabled;
} ShellItem;

/* What's up now: the title menu while the game's own main menu runs (and
 * the classic one isn't asked for), the pause menu while it's open. */
int shell_mode(void);
int shell_count(void);
const ShellItem *shell_item(int i);
int shell_sel(void);

/* The front end, each frame the menu is up: the pad's buttons (its
 * d-pad, Cross / Circle / Start to choose, Triangle / Square to go back),
 * the entry under the pointer (-1 none) and a click. Returns an action
 * the front end carries out (SA_NONE: nothing, or one the game takes). */
int shell_input(uint16_t pad, int hover, int click);

/* What the front end can tell: a quick save to continue from, the title
 * to go back to. */
void shell_set_have(int save, int title);

/* Esc on the title: back from New Game's difficulty (1), or nothing to go back from (0). */
int shell_back(void);
void shell_open_pause(void);
void shell_close(void);

/* Where entry i goes, in a 640 x 480 picture (the front end scales it). */
void shell_layout(int i, int *x, int *y, int *w, int *h);

/* The game's title (decomp/title_menu.c): whether ours stands in for the
 * game's wheel, and what it asks for: TITLE_LOAD (the wheel's LOAD GAME:
 * the memory card's saves), TITLE_NORMAL / TITLE_EASY (NEW GAME and its
 * difficulty, without the game's wheels); -1 none. port_title_sound: a
 * menu sound for the game to play (its own: 1 move, 2 choose, 3 back), 0
 * none. */
enum { TITLE_LOAD = 0x200, TITLE_NORMAL = 0x1000, TITLE_EASY = 0x1001 };
int port_title_menu(void);
int port_title_take(void);
int port_title_sound(void);
/* Each title frame (decomp/title_screen.c): its screen, its brightness
 * (0-0x80) and whether the save screen's fade is done. After a choice
 * here the menu stays up, fading with the game's picture, until the game's
 * next screen shows. */
void port_title_frame(int screen, int state, int fade, int load_done);
/* The title menu's brightness, 0-255 (255 but while it fades out). */
int shell_title_bright(void);
/* 1 while it fades out (a choice made): no pointer, no input. */
int shell_title_leaving(void);
int port_title_enabled(void);
/* The game's main menu is up (either kind): the title to go back to. */
int shell_title_up(void);   /* (no mark: the title's sprites ask) */

#endif

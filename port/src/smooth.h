/* Smooth camera (smooth.c): the game makes a picture 30 times a second;
 * between them, the last one is drawn again as the camera is now. */
#ifndef SMOOTH_H
#define SMOOTH_H

#include "render.h"

extern int g_smooth_camera, g_smooth_motion;      /* settings: the camera; what moves in the world */

/* render.c: what's queued for the high-resolution picture */
void smooth_prim(const RPrim *p);
int smooth_keeps(void);                          /* the camera's: pictures are kept to be drawn again */
extern int g_smooth_skip;                        /* set: what's drawn isn't kept (it's kept another way) */
void smooth_fill(int x, int y, int w, int h, uint16_t color);
void smooth_zclear(int x, int y, int w, int h);
void smooth_taint(int x, int y, int w, int h);    /* uploaded or copied into: not redrawn */
/* gpu.c: the display start set (a new picture shown) */
void smooth_flip(int x, int y);
/* sio.c: look motion the game took for a frame */
void smooth_reset(void);                          /* a load, a mode change: nothing to go on */

enum { SO_PRIM, SO_FILL, SO_ZCLEAR };
typedef struct {
    int kind;
    RPrim p;                                      /* SO_PRIM */
    int x, y, w, h;                               /* SO_FILL, SO_ZCLEAR */
    uint16_t color;
} SmoothOp;

/* The picture shown, redrawn for the camera f of a game frame after it was
 * shown (0: as it is), into ops (valid until the next call): 0 when it
 * can't be (no 3D in it, something put into it whole, no camera). */
int smooth_build(double f, const SmoothOp **ops, int *n, int *x, int *y, int *w, int *h);
/* f for now, from when the last pictures were shown (seconds, any clock) */
double smooth_fraction(double now);
void smooth_stale(int on);                        /* the room's textures are being replaced: don't redraw what's shown */
double smooth_clock(void);                        /* seconds */
void smooth_hold(double seconds);                 /* the game holds the picture shown this much longer */
/* How many pictures between two of the game's frames there's time for, and when each is made (smooth_pace.c) */
void smooth_pace(double card, int made, double late);
double smooth_phase(double work);
int smooth_extra_fits(double left, double to_refresh, double cost);
void smooth_even(double now);                     /* a picture's made now (ms): how evenly they come, for the log */
void smooth_even_text(char *out, size_t n);
void smooth_log_turns(void);
int smooth_pace_cap(void);
int smooth_pace_advice(int scale);               /* a render scale that leaves time for them, to tell the player once */
double smooth_pace_card(void);                   /* the card's work a frame, smoothed (ms; < 0: not known) */
extern double g_smooth_lead;                      /* the picture made now is seen this much later (display.c) */
void smooth_replaying(int on);
int render_smooth_draw(const SmoothOp *ops, int n, int y0);   /* render.c: on the card, into its own picture */
int smooth_holds(const struct HdImg *im);         /* texpack.c: an image the picture shown uses (not to be freed) */                    /* redrawing: what's drawn isn't recorded */

#endif

/* Achievement pop-ups (ra.c): what a front end draws over the picture. */
#ifndef RA_POPUP_H
#define RA_POPUP_H
#include <stdint.h>

typedef struct RaPopup {
    char header[48];             /* "Achievement unlocked", "Game mastered", ... */
    char title[128];
    char text[256];
    char points[24];             /* "5 points", or empty */
    const uint8_t *badge;        /* RGBA, 8 bits each (NULL: none came) */
    int bw, bh;
    unsigned serial;             /* a new pop-up (a new badge to take) */
} RaPopup;

/* The pop-up to show at now_ms (the front end's own clock, in ms) and how
 * far through it is: *t from 0 to 1 (slide in, stay, slide out). NULL: none. */
const RaPopup *ra_popup_current(uint32_t now_ms, float *t);

#endif

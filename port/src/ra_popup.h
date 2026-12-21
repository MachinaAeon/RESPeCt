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

/* The achievement list (the settings panel's Achievements page). */
typedef struct RaEntry {
    const char *section;         /* the group it's in ("Locked", "Unlocked", "Almost there", ...) */
    char title[128];
    char text[256];
    char progress[24];           /* "3/13", or empty */
    float percent;
    unsigned points;
    int unlocked;
    const uint8_t *badge;        /* RGBA (NULL: not fetched yet) */
    int bw, bh;
} RaEntry;

/* Up to max entries, in the list's order; summary: "3 of 45 achievements,
 * 15 of 400 points". 0: none (not logged in, no game). Badges are fetched
 * as the list is asked for. */
int ra_list(RaEntry *out, int max, char *summary, size_t n);
/* The same for Recomp Launcher's list (its achievements earned here; it
 * earns them only when started from Recomp Launcher). */
int rl_list(RaEntry *out, int max, char *summary, size_t n);

#endif

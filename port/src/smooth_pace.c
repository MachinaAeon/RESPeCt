/* When pictures are made (Smooth camera, Smooth movement): how many extra
 * ones between the game's own frames, and when in a frame its own is made.
 * Only arithmetic, so it can be tried on any screen and PC there is:
 * tools/tests/pace_test.c. */
#include <math.h>
#include <stdio.h>
#include "smooth.h"

#define FRAME (1000.0 / 59.83)                    /* a frame of the game's, ms */

/* ------------------------------------------------ how many extra pictures
 * On a screen faster than 60 Hz, pictures are made between the game's own
 * frames (main_*.c, smooth_extra). Each costs the card about as much as a
 * frame's own; made without a limit, they filled a busy card's time (a high
 * resolution, a full scene), and the game then waited for it: slow cutscenes,
 * gaps in the sound. So: only as many as leave the card a quarter of the time
 * free, fewer at once when the game falls behind, and more again slowly. */
static int pace_cap = 1, pace_calm, pace_hold, pace_wait = 120, pace_late, pace_n, pace_long;
static int even_n, even_made;
static double pace_card = -1;

int smooth_pace_cap(void) { return pace_cap; }
double smooth_pace_card(void) { return pace_card; }

static void fewer(int cap, int most) {
    pace_cap = cap;
    pace_hold = pace_wait;                        /* and longer each time, not to go up and down for good */
    if (pace_wait < most) pace_wait *= 2;
    pace_calm = pace_late = pace_n = pace_long = even_n = even_made = 0;
}

/* No time for one extra picture in 20 s: the highest resolution that would leave
 * some (the card's work goes with the pixels), once each time the game runs; 0: nothing to say. */
int smooth_pace_advice(int scale) {
    static int none, said, was; if (scale != was) { was = scale; none = 0; }
    none = pace_cap == 0 && pace_card > FRAME * 0.37 ? none + 1 : 0;
    if (said || none < 1200 || scale < 3) return 0;
    said = 1; int s = (int)(scale * sqrt(FRAME * 0.33 / pace_card)); if (s >= scale) s = scale - 1;
    return s < 2 ? 2 : s;
}

/* Once a frame. card: the card's work in a late frame (ms; < 0: not known),
 * made: the extra pictures made, late: how late this frame was finished (ms). */
void smooth_pace(double card, int made, double late) {
    if (card > 50) card = 50;                                  /* (one long hitch isn't how busy it is) */
    if (card >= 0) pace_card = pace_card < 0 ? card : pace_card + (card - pace_card) / 8;
    /* (a frame or more: a room coming in, the disc: not the extra pictures' doing) */
    pace_late += late > FRAME / 8 && late < FRAME;
    if (++pace_n >= 30) { pace_n = 0; pace_late = 0; }
    if (pace_hold > 0) pace_hold--;
    int over = pace_card > FRAME * 0.75 || pace_late >= 3;
    if (over && pace_cap > 0 && made > 0) {
        if (pace_card > 0) pace_card *= (1.0 + made / 2) / (1.0 + made);   /* (the timings come a few frames late) */
        fewer(made / 2, 1920);
        return;
    }
    /* None in one frame and some in the next (the game's own work comes every
     * second one, and there's no time left in those) is a stutter. Better
     * none at all, and each of the game's evenly (smooth_phase). */
    if (pace_cap > 0) {
        even_made += made > 0;
        if (++even_n >= 60) {
            int most = even_made * 10 >= even_n * 8;
            even_n = even_made = 0;
            if (!most) { fewer(0, 1920); return; }
        }
    }
    if (pace_cap > 0 && ++pace_long >= 1200) { pace_long = 0; pace_wait = 120; }   /* it went well for 20 s: what came before is forgotten */
    if (over || pace_hold) { pace_calm = 0; return; }
    if (made < pace_cap) return;                               /* no use for more */
    if (++pace_calm < 30) return;
    pace_calm = 0;
    if (pace_cap < 8 && (pace_card < 0 || pace_card * (made + 2) / (made + 1) < FRAME * (pace_cap ? 0.65 : 0.74))) pace_cap++;
}

/* ------------------------------------------------ when the game's own is made
 * The game works in every second frame and hardly at all in the others. A
 * picture made as soon as it's done came early, late, early, late: up to 8 ms
 * apart, on a 120 Hz screen one refresh and then three, on a 60 Hz one none
 * and then two. So it's made at the same moment of every frame, just after
 * the longest work of late. Returns that moment, ms from the frame's start;
 * work: what the game took in this one. */
double smooth_phase(double work) {
    static double at;
    if (work > FRAME * 0.65) return at;           /* (a hitch, or too slow a PC: nothing to wait for) */
    if (work + 0.3 > at) at = work + 0.3;
    else at -= 0.01;                              /* (down 0.6 ms a second) */
    return at;
}

/* Whether an extra picture is done before the game's next frame: left ms
 * till that, the screen's next refresh in to_refresh (waited for first),
 * then cost ms to make. */
int smooth_extra_fits(double left, double to_refresh, double cost) {
    return to_refresh + cost < left + FRAME / 16;
}

/* ------------------------------------------------ for the log
 * How evenly pictures come: told of each as it's made (ms, any clock). */
static double ev_last, ev_sum, ev_gap[4096];
static int ev_n, ev_long;
void smooth_even(double now) {
    double g = now - ev_last;
    ev_last = now;
    if (g <= 0 || g > 250) return;                /* (a pause, the settings, a room coming in) */
    ev_sum += g;
    ev_long += g > FRAME * 1.5;
    ev_gap[ev_n++ & 4095] = g;
}
/* "58.9 pictures a second, 0.4 ms off even, 3 long waits" since the last call */
void smooth_even_text(char *out, size_t n) {
    int k = ev_n < 4096 ? ev_n : 4096;
    double mean = ev_n ? ev_sum / ev_n : 0, off = 0;
    for (int i = 0; i < k; i++) off += fabs(ev_gap[i] - mean);
    if (!ev_n) snprintf(out, n, "no pictures");
    else snprintf(out, n, "%.1f pictures a second, %.1f ms off even on average, %d of %d more than %.0f ms after the last",
                  1000 / mean, off / k, ev_long, ev_n, FRAME * 1.5);
    ev_n = ev_long = 0;
    ev_sum = 0;
}

/* The sound on its way to the device.
 *
 * The game makes a frame's sound with every frame (about 737 samples); the
 * device takes it at its own steady pace. When the game stops for a moment
 * or runs slower than the PS1 for a while, the device runs out. Handed to
 * the device directly, that was a hard cut each time: a crackle, over and
 * over on a PC that can't quite keep up.
 *
 * Here it goes through a buffer the device's own thread reads:
 * - with enough in it, the samples as they are;
 * - running low, played slower at the same pitch: now and then it goes back
 *   by a stretch that looks like what comes next, one blended into the
 *   other (WSOLA). A game at 90% speed has sound at 90% speed, not gaps;
 * - with nothing left, faded out over what's repeated of the last moment,
 *   and faded in again once there's enough. */
#include "audio_out.h"
#include "rt.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define RING 32768u                              /* frames; a power of two */
#define KEEP 2048u                               /* played ones kept, to go back to */
#define HOP 256                                  /* frames made at a time */
#define BLEND 256                                /* one place into another */
#define BACK_MIN 160                             /* how far back it can go: 275 to 49 Hz */
#define BACK_MAX 900
#define LOW 2048                                 /* slowed below this many waiting */
#define LEAST 960                                /* as slow as it goes at this many (a frame's 737 come at once) */
#define SLOWEST 0.45
#define RESTART 3072                             /* after running out: this many first */

static int16_t ring[RING][2];
static atomic_uint wr, rd;                       /* free running */
static atomic_uint st_gaps, st_silent, st_slowed, st_slowest = 100, st_dropped;

void aout_push(const int16_t *s, int n) {
    unsigned w = atomic_load_explicit(&wr, memory_order_relaxed), r = atomic_load_explicit(&rd, memory_order_acquire);
    unsigned room = RING - KEEP - (w - r);
    if ((unsigned)n > room) { atomic_fetch_add(&st_dropped, (unsigned)n - room); n = (int)room; }
    for (int i = 0; i < n; i++, w++) { ring[w % RING][0] = s[2 * i]; ring[w % RING][1] = s[2 * i + 1]; }
    atomic_store_explicit(&wr, w, memory_order_release);
}

int aout_level(void) { return (int)(atomic_load(&wr) - atomic_load(&rd)); }

int aout_low(void) { return aout_level() < LOW; }

static int mono(unsigned p) { return ring[p % RING][0] + ring[p % RING][1]; }

/* How far back from p the sound looks most like what comes at p (over n
 * frames; every other one will do). */
static unsigned best_back(unsigned p, unsigned n) {
    double best = -2;
    unsigned at = BACK_MIN;
    for (unsigned b = BACK_MIN; b <= BACK_MAX; b += 2) {
        double xy = 0, xx = 1, yy = 1;
        for (unsigned i = 0; i < n; i += 2) {
            double x = mono(p + i), y = mono(p + i - b);
            xy += x * y; xx += x * x; yy += y * y;
        }
        double c = xy / sqrt(xx * yy);
        if (c > best) { best = c; at = b; }
    }
    return at;
}

/* HOP frames more, the device's thread. */
static void make(int16_t out[HOP][2]) {
    static double debt;                          /* frames it should have gone back by now */
    static int gain = 0, waiting = 1, begun;     /* gain: 0-4096 */
    unsigned w = atomic_load_explicit(&wr, memory_order_acquire), p = atomic_load_explicit(&rd, memory_order_relaxed);
    unsigned have = w - p;
    if (waiting && have >= RESTART) { waiting = 0; begun = 1; debt = 0; }
    if (waiting && !gain) {                      /* (nothing to play, or not enough yet) */
        memset(out, 0, HOP * sizeof *out);
        if (begun) atomic_fetch_add(&st_silent, HOP);
        return;
    }
    double speed = have >= LOW ? 1 : have <= LEAST ? SLOWEST : SLOWEST + (1 - SLOWEST) * (have - LEAST) / (LOW - LEAST);
    if (have >= LOW) { if (debt > 0) debt = 0; }
    else {
        debt += (1 - speed) * HOP;
        atomic_fetch_add(&st_slowed, HOP);
        unsigned pc = (unsigned)(speed * 100);
        if (pc < atomic_load(&st_slowest)) atomic_store(&st_slowest, pc);
    }
    unsigned back = 0;
    if (have < HOP + BLEND) {                        /* the end: once more over the last of it, going quiet */
        if (!waiting) { waiting = 1; atomic_fetch_add(&st_gaps, 1); }
        back = have > 32 ? best_back(p, have < BLEND ? have : BLEND) : BACK_MAX;
        while (back + have < HOP + BLEND) back += BACK_MIN;   /* (enough left to blend from, the next time) */
    } else if (debt >= BACK_MIN) back = best_back(p, have < BLEND ? have : BLEND);
    debt -= back;                                /* (further back than it was due: that much less from here) */
    unsigned q = p - back, blend = back ? (have < BLEND ? have : BLEND) : 0;
    for (unsigned i = 0; i < HOP; i++) {
        for (int c = 0; c < 2; c++) {
            int v = ring[(q + i) % RING][c];
            if (i < blend) v = (int)((v * (int)i + ring[(p + i) % RING][c] * (int)(blend - i)) / (int)blend);
            out[i][c] = (int16_t)(gain == 4096 && !waiting ? v : v * gain / 4096);
        }
        if (waiting) { if ((gain -= 3) < 0) gain = 0; }
        else if (gain < 4096 && (gain += 8) > 4096) gain = 4096;
    }
    atomic_store_explicit(&rd, q + HOP, memory_order_release);
}

void aout_pull(int16_t *dst, int n) {
    static int16_t part[HOP][2];
    static int left;                             /* of part, at its end */
    while (n > 0) {
        if (!left) { make(part); left = HOP; }
        int k = n < left ? n : left;
        memcpy(dst, part[HOP - left], (size_t)k * 4);
        dst += 2 * k; n -= k; left -= k;
    }
}

void aout_stats(AoutStats *st) {
    st->gaps = atomic_exchange(&st_gaps, 0);
    st->silent = atomic_exchange(&st_silent, 0);
    st->slowed = atomic_exchange(&st_slowed, 0);
    st->slowest = atomic_exchange(&st_slowest, 100);
    st->dropped = atomic_exchange(&st_dropped, 0);
}

/* ------------------------------------------------------------ the log
 * Every 10 seconds in which the sound had to be slowed or ran out: how
 * fast the game was going, and what its longest stops were spent on. */
#define FRAME_MS (263.0 * 2152 * 1000 / 33868800)
#define STOPS 3
static struct { double whole, game, picture, rest, waited; uint32_t frame; char what[32]; } stops[STOPS];
static double sum_whole, waited_ms, speed_was = 1;
static unsigned frames, late;
static char waited_for[32];

void aout_waited(const char *what, double ms) {
    waited_ms += ms;
    snprintf(waited_for, sizeof waited_for, "%s", what);
}

void aout_frame(double game, double picture, double rest, double whole) {
    if (whole > 0) { sum_whole += whole; frames++; late += whole > FRAME_MS * 1.5; }
    if (whole > 40) {
        int k = 0;
        for (int i = 1; i < STOPS; i++) if (stops[i].whole < stops[k].whole) k = i;
        if (whole > stops[k].whole) {
            stops[k].whole = whole; stops[k].game = game; stops[k].picture = picture; stops[k].rest = rest;
            stops[k].waited = waited_ms; stops[k].frame = g_frame;
            memcpy(stops[k].what, waited_for, sizeof waited_for);
        }
    }
    waited_ms = 0;
}

double aout_speed(void) { return speed_was; }

/* The start, a save state loaded, a skipped scene: the sound breaks off
 * there whatever the PC. Nothing's counted till a moment after. */
static uint32_t quiet_from;
static int quiet = 1;
void aout_quiet(void) { quiet = 1; quiet_from = g_frame; }

int aout_report(unsigned *device) {
    static uint32_t since, last;
    AoutStats st;
    if (g_frame < last || g_frame > last + 60) aout_quiet();
    last = g_frame;
    if (quiet) {
        if (g_frame - quiet_from < 90) return 0;
        quiet = 0;
        aout_stats(&st);
        *device = 0;
        memset(stops, 0, sizeof stops);
        sum_whole = 0;
        frames = late = 0;
        since = g_frame;
    }
    if (g_frame - since < 600) return 0;
    since = g_frame;
    unsigned device_gaps = *device;
    *device = 0;
    aout_stats(&st);
    speed_was = frames ? frames * FRAME_MS / sum_whole : 1;
    int gaps = st.gaps || device_gaps;
    if (gaps || st.slowed > AOUT_RATE / 4 || st.dropped > AOUT_RATE / 50) {
        char slow[96] = "", dev[64] = "", drop[64] = "";
        if (st.slowed) snprintf(slow, sizeof slow, "; slowed down for %u ms (to %u%% at the lowest)", st.slowed * 1000 / AOUT_RATE, st.slowest);
        if (device_gaps) snprintf(dev, sizeof dev, "; the sound device ran dry %u times", device_gaps);
        if (st.dropped) snprintf(drop, sizeof drop, "; %u ms thrown away", st.dropped * 1000 / AOUT_RATE);
        rt_log("audio: %u gaps in the last 10 s, %u ms of silence%s%s%s; the game ran at %.0f%% speed, %u of %u frames late",
               st.gaps, st.silent * 1000 / AOUT_RATE, slow, dev, drop, speed_was * 100, late, frames);
        for (int i = 0; i < STOPS; i++) {
            if (stops[i].whole <= 0) continue;
            char w[80] = "";
            if (stops[i].waited > 0) snprintf(w, sizeof w, "; %.0f of it waiting for %s", stops[i].waited, stops[i].what);
            rt_log("audio: frame %u took %.0f ms (the game %.0f, the picture %.0f, other work %.0f%s)",
                   stops[i].frame, stops[i].whole, stops[i].game, stops[i].picture, stops[i].rest, w);
        }
    }
    memset(stops, 0, sizeof stops);
    sum_whole = 0;
    frames = late = 0;
    return !gaps ? 0 : device_gaps > 1 ? 3 : 1;
}

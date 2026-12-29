/* The picture timing (port/src/smooth_pace.c) on made-up screens and PCs:
 *   cc -Iport/src -Iport/include tools/tests/pace_test.c port/src/smooth_pace.c -lm && ./a.out
 * Each line: extra pictures a frame, and how far the motion on the screen is
 * from even (ms, root mean square of each refresh's step against the average
 * step of that screen at that picture rate), first as v0.6.5.3 did it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "smooth.h"
#define T (1000.0 / 59.83)

static struct { int cap, calm, hold, wait, late, n; double card; } o;
static void old_pace(double card, int made, int late) {
    o.card += (card - o.card) / 8;
    o.late += late;
    if (++o.n >= 30) o.n = o.late = 0;
    if (o.hold > 0) o.hold--;
    int over = o.card > T * .75 || o.late >= 3;
    if (over && o.cap > 0 && made > 0) { o.cap = made / 2; o.hold = o.wait; if (o.wait < 1920) o.wait *= 2; o.calm = o.late = o.n = 0; return; }
    if (over || o.hold) { o.calm = 0; return; }
    if (made < o.cap || ++o.calm < 30) return;
    o.calm = 0;
    if (o.cap < 8 && o.card * (made + 2) / (made + 1) < T * .65) o.cap++;
}
static double rnd(void) { return rand() / (double)RAND_MAX; }
static double seen[400000], pos[400000];

static void run(int new_way, double hz, double heavy, double light, double cost, double card, double *extras, double *uneven) {
    double now = 0, next = 0, rp = 1000 / hz, start = 0;
    int made = 0, n = 0, total = 0, frames = 20000;
    srand(1);
    o.cap = 1; o.calm = o.hold = o.late = o.n = 0; o.wait = 120; o.card = card;
    for (int i = 0; i < frames; i++) {
        double work = (i & 1 ? light : heavy) * (0.85 + 0.3 * rnd());
        now += work;
        int cap = new_way ? smooth_pace_cap() : o.cap;
        if (new_way && (!cap || hz < 65)) { double at = start + smooth_phase(work); if (now < at) now = at; }
        double t = now;
        now += cost * (0.9 + 0.2 * rnd());
        seen[n] = now + card; pos[n++] = t;
        double late = next ? now - next : 0;
        if (new_way) smooth_pace(card * (1 + made), made, late - T);   /* (next: when this frame began) */
        else old_pace(card * (1 + made), made, late > T / 8);
        made = 0;
        if (!next || now - next > T * 4) next = now;
        next += T;
        while (now < next) {
            double left = next - now, to = rp - fmod(now, rp);
            cap = new_way ? smooth_pace_cap() : o.cap;
            if (hz >= 65 && made < cap && left >= (new_way ? 0 : rp) && (!new_way || smooth_extra_fits(left, to, cost))) {
                now += to;
                t = now + rp;
                now += cost;
                seen[n] = now + card; pos[n++] = t;
                made++;
                if (i > frames / 2) total++;
            } else now = next;
        }
        start = now;
    }
    /* what each refresh shows */
    double sum = 0, was = -1;
    int k = 0, m = 0;
    double mean = rp;
    for (double r = seen[n / 2]; r < seen[n - 1] - 100; r += rp) {
        while (k + 1 < n && seen[k + 1] <= r) k++;
        if (was >= 0) { double e = pos[k] - was - mean; sum += e * e; m++; }
        was = pos[k];
    }
    *extras = total / (frames / 2.0);
    *uneven = sqrt(sum / m);
}
int main(void) {
    static const struct { const char *pc; double heavy, light, cost, card; } pcs[] = {
        {"fast PC", 3, .3, 1, 2}, {"i5-10400F, GTX 1080 Ti, 6x", 8, .5, 3.5, 6}, {"the same at 4x", 6, .5, 2.5, 4}, {"slow PC", 11, 1, 4, 9}};
    static const double hz[] = {59.94, 120, 144, 165, 200};
    for (unsigned p = 0; p < 4; p++)
        for (unsigned h = 0; h < 5; h++) {
            double e0, u0, e1, u1, best = 1000 / hz[h];
            run(0, hz[h], pcs[p].heavy, pcs[p].light, pcs[p].cost, pcs[p].card, &e0, &u0);
            run(1, hz[h], pcs[p].heavy, pcs[p].light, pcs[p].cost, pcs[p].card, &e1, &u1);
            printf("%-28s %6.2f Hz | was: %.2f extra, uneven %5.2f | now: %.2f extra, uneven %5.2f | (60 even pictures a second here: %.2f)\n",
                   pcs[p].pc, hz[h], e0, u0, e1, u1, hz[h] < 65 ? 0 : sqrt(best * (T - best)));
        }
    return 0;
}

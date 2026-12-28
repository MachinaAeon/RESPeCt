/* Which 16x16 blocks of the picture an operation is drawn in: shared by the
 * two graphics card renderers (render_gpu.c, render_gl.c).
 *
 * The shader tries every operation listed for a block on each of its pixels,
 * and each try is a triangle's three edges in double precision, which most
 * cards are slow at. A long slanted triangle's bounding box is mostly blocks
 * it never touches (about two thirds of all tries in the restaurant), so
 * those are left out here: a block goes when its best pixel for one edge is
 * outside that edge, by the shader's own sums (tri in render_gpu.hlsl). The
 * edges are whole numbers well inside a double, so nothing drawn is lost. */
#ifndef RENDER_BINS_H
#define RENDER_BINS_H

#include <string.h>
#include "render_gpu.h"

typedef struct { double ex[3], ey[3], ec[3]; int on; } BinEdges;

static inline double bin_double(const uint32_t *w) { double d; memcpy(&d, w, 8); return d; }

static inline void bin_edges(const uint32_t *o, BinEdges *b) {
    b->on = o[GO_KIND] == GK_TRI;
    if (!b->on) return;
    for (int e = 0; e < 3; e++) {
        double slack = (double)(int32_t)o[GO_BIAS + e];
        if (o[GO_FLAGS] & GF_MARGIN) {
            double m = bin_double(o + GO_MB + 2 * e);
            if (m > slack) slack = m;
        }
        b->ex[e] = bin_double(o + GO_EX + 2 * e) * 256.0;
        b->ey[e] = bin_double(o + GO_EY + 2 * e) * 256.0;
        b->ec[e] = bin_double(o + GO_EC + 2 * e) + slack;
    }
}

/* The row's blocks *lo..*hi narrowed to those the triangle can touch. */
static inline void bin_span(const BinEdges *b, int ty, int *lo, int *hi) {
    if (!b->on) return;
    for (int e = 0; e < 3; e++) {
        double ex = b->ex[e];
        double c = b->ec[e] + b->ey[e] * (ty * 16 + (b->ey[e] > 0 ? 15 : 0)) + (ex > 0 ? ex * 15 : 0);
        if (ex > 0) while (*lo <= *hi && c + ex * (*lo * 16) < 0) ++*lo;
        else while (*lo <= *hi && c + ex * (*hi * 16) < 0) --*hi;
    }
}

#endif

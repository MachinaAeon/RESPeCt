/* The last few seconds, to look into something wrong seen for a moment (a
 * stretched polygon in a fight): the pictures shown, and every polygon and
 * rectangle drawn in them, with where each corner came from. F8 writes it
 * to saves/capture-N.rcap (tools/rcap.py reads it). Off (and costs nothing)
 * except in a build made with -DRESPECT_CAPTURE, or with RT_CAPTURE set.
 *
 * The file (100 MB or so): "RCAP1\n", then sections: 4-letter tag, size,
 * data. */
#ifdef _WIN32
#include <windows.h>                              /* (before rt.h: its register names) */
#else
#include <pthread.h>
#endif
#include "rt.h"
#include "render.h"
#include "smooth.h"
#include "capture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int g_widescreen, g_opt_fov, g_subpixel, g_persp;

#define NPIC 150                                 /* at most one in 30 ms: 4.5 s */
#define NPRIM 500000                              /* 6 s or so of a busy room */
typedef struct { uint32_t frame; int32_t w, h; float smooth; } PicHead;
typedef struct {
    uint32_t frame, obj;
    float x[3], y[3], z[3];
    uint8_t u[3], v[3], how[3], kind;            /* how: 1 found by its address, 2 by its value, 3 by value, unsure, 0 not the GTE's */
    uint16_t tx, ty, cx, cy;
    uint8_t depth, flags, zt, pad;               /* flags: 1 textured, 2 see-through, 8 cut at the near plane */
    uint16_t w, h, pad2;
} PrimRec;                                       /* 72 bytes */
static PicHead *heads;
static uint16_t *pics;                            /* CAP_W x CAP_H each */
static PrimRec *prims;
static uint32_t npic, nprim;                      /* ever */
static volatile int writing;

int capture_on(void) {
    static int on = -1;
    if (on < 0) {
#ifdef RESPECT_CAPTURE
        on = 1;
#else
        on = getenv("RT_CAPTURE") != NULL;
#endif
        if (on) {
            heads = calloc(NPIC, sizeof *heads);
            pics = malloc((size_t)NPIC * CAP_W * CAP_H * 2);
            prims = malloc((size_t)NPRIM * sizeof *prims);
            if (!heads || !pics || !prims) on = 0;
            rt_log("capture: %s", on ? "keeping the last seconds: F8 saves them" : "not enough memory");
        }
    }
    return on;
}

int capture_due(double now) {
    static double last;
    if (!capture_on() || writing || (now - last < 0.030 && now >= last)) return 0;
    last = now;
    return 1;
}

void capture_picture(const uint32_t *px, int w, int h, float smooth) {
    if (!capture_on() || writing || w <= 0 || h <= 0 || w > CAP_W || h > CAP_H) return;
    uint32_t k = npic % NPIC;
    uint16_t *o = pics + (size_t)k * CAP_W * CAP_H;
    for (int i = 0; i < w * h; i++) o[i] = (uint16_t)((px[i] >> 19 & 31) << 11 | (px[i] >> 10 & 63) << 5 | (px[i] >> 3 & 31));
    heads[k] = (PicHead){g_frame, w, h, smooth};
    npic++;
}

void capture_prim(const RPrim *p, const uint8_t how[3], int near_cut, uint32_t near_obj) {
    if (!capture_on() || writing) return;
    PrimRec *r = &prims[nprim++ % NPRIM];
    memset(r, 0, sizeof *r);
    r->frame = g_frame;
    r->obj = near_cut && !p->obj ? near_obj : p->obj;
    for (int i = 0; i < 3; i++) {
        r->x[i] = p->v[i].x; r->y[i] = p->v[i].y; r->z[i] = p->v[i].z;
        r->u[i] = (uint8_t)p->v[i].u; r->v[i] = (uint8_t)p->v[i].v;
        r->how[i] = how ? how[i] : 0;
    }
    r->kind = (uint8_t)p->kind;
    r->tx = (uint16_t)p->tx; r->ty = (uint16_t)p->ty; r->cx = (uint16_t)p->clut_x; r->cy = (uint16_t)p->clut_y;
    r->depth = (uint8_t)p->depth;
    r->flags = (uint8_t)((p->textured ? 1 : 0) | (p->semi ? 2 : 0) | (near_cut ? 8 : 0));
    r->zt = (uint8_t)p->zt;
    r->w = (uint16_t)p->w; r->h = (uint16_t)p->h;
    if (near_cut && r->obj) {                    /* an enemy's, at the camera, and on the screen: said in the log */
        uint32_t e = MEM_R32(0x800AB510u), n = MEM_R32(0x800AF530u);
        if (r->obj >= e && r->obj < e + n * 0x8C4u) {
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (int i = 0; i < 3; i++) {
                x0 = r->x[i] < x0 ? r->x[i] : x0; x1 = r->x[i] > x1 ? r->x[i] : x1;
                y0 = r->y[i] < y0 ? r->y[i] : y0; y1 = r->y[i] > y1 ? r->y[i] : y1;
            }
            x0 = x0 < p->dx1 ? p->dx1 : x0; x1 = x1 > p->dx2 ? p->dx2 : x1; y0 = y0 < p->dy1 ? p->dy1 : y0; y1 = y1 > p->dy2 ? p->dy2 : y1;
            float share = x1 > x0 && y1 > y0 ? 100 * (x1 - x0) * (y1 - y0) / ((p->dx2 - p->dx1 + 1.0f) * (p->dy2 - p->dy1 + 1)) : 0;
            static uint32_t said;
            if (share > 2 && g_frame - said > 30) {
                said = g_frame;
                rt_log("capture: enemy %u's polygon at the camera, drawn over up to %.0f%% of the screen: (%.0f,%.0f z%.0f) (%.0f,%.0f z%.0f) (%.0f,%.0f z%.0f)", (r->obj - e) / 0x8C4u, share,
                       r->x[0], r->y[0], r->z[0], r->x[1], r->y[1], r->z[1], r->x[2], r->y[2], r->z[2]);
            }
        }
    }
}

static char out_path[1024], info[512];
static uint8_t *mem_copy;                         /* the game's RAM and VRAM then */

static void section(FILE *f, const char *tag, const void *data, size_t n) {
    uint32_t len = (uint32_t)n;
    fwrite(tag, 1, 4, f);
    fwrite(&len, 4, 1, f);
    fwrite(data, 1, n, f);
}

static void write_all(void) {
    FILE *f = fopen(out_path, "wb");
    if (f) {
        fwrite("RCAP1\n", 1, 6, f);
        section(f, "INFO", info, strlen(info));
        for (uint32_t i = npic > NPIC ? npic - NPIC : 0; i < npic; i++) {
            const PicHead *h = &heads[i % NPIC];
            section(f, "PHED", h, sizeof *h);
            section(f, "PICT", pics + (size_t)(i % NPIC) * CAP_W * CAP_H, (size_t)h->w * h->h * 2);
        }
        uint32_t from = nprim > NPRIM ? nprim - NPRIM : 0;
        for (uint32_t i = from; i < nprim;) {    /* in runs that don't wrap */
            uint32_t k = i % NPRIM, n = NPRIM - k;
            if (n > nprim - i) n = nprim - i;
            if (n > 100000) n = 100000;
            section(f, "PRIM", prims + k, (size_t)n * sizeof *prims);
            i += n;
        }
        if (mem_copy) {
            section(f, "RAM ", mem_copy, RAM_GAME);
            section(f, "VRAM", mem_copy + RAM_GAME, 1024 * 512 * 2);
        }
        fclose(f);
    }
    rt_log("capture: %s %s", f ? "wrote" : "couldn't write", out_path);
    free(mem_copy);
    mem_copy = NULL;
    writing = 0;
}
#ifdef _WIN32
static DWORD WINAPI writer(LPVOID a) { (void)a; write_all(); return 0; }
#else
static void *writer(void *a) { (void)a; write_all(); return NULL; }
#endif

/* Write it out, on a thread (dir: the saves folder, with its slash).
 * 0: not on, or one is being written. */
int capture_save(const char *dir) {
    if (!capture_on() || writing) return 0;
    for (int i = 1; i < 1000; i++) {
        snprintf(out_path, sizeof out_path, "%scapture-%d.rcap", dir, i);
        FILE *f = fopen(out_path, "rb");
        if (!f) break;
        fclose(f);
    }
    snprintf(info, sizeof info, "frame %u scale %d gpu %d hd %d smooth_camera %d widescreen %d fov %d subpixel %d perspective %d",
             (unsigned)g_frame, render_scale(), render_on_gpu(), g_hd_textures, g_smooth_camera, g_widescreen, g_opt_fov, g_subpixel, g_persp);
    mem_copy = malloc(RAM_GAME + 1024 * 512 * 2);
    if (mem_copy) { memcpy(mem_copy, g_ram, RAM_GAME); memcpy(mem_copy + RAM_GAME, g_vram, 1024 * 512 * 2); }
    rt_log("capture: F8: %s", info);
    writing = 1;
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, writer, NULL, 0, NULL);
    if (t) { CloseHandle(t); return 1; }
#else
    pthread_t t;
    if (!pthread_create(&t, NULL, writer, NULL)) { pthread_detach(t); return 1; }
#endif
    write_all();
    return 1;
}

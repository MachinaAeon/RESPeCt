/* Smooth camera (#10): Resident Evil Survivor's game runs at 30 frames a
 * second (VSync(2)), and everything in it counts in those frames, so it
 * can't simply run faster. Instead the last picture is drawn again for
 * every screen refresh in between, from where the camera is by then:
 *
 * - each 3D corner goes back from the screen into the camera's space (its
 *   depth is known, gte.c), through the world, into the camera as it is
 *   now, and onto the screen again;
 * - the camera now: the look the game hasn't drawn yet (the mouse or right
 *   stick's turn, exactly as the game will apply it: yaw and pitch in its
 *   own units), and the step it's taking (its last step, continued);
 * - 2D (the HUD, menus, text) is drawn as it was.
 *
 * The world-to-screen matrix (GsWSMATRIX) is the camera: as it was when a
 * part was worked out (gte_view), not when the drawing comes. As the player
 * is hit it's the next picture's by then, and in a cutscene a picture can
 * have two: the room and the people from where the camera was, what the
 * scene moves itself (the subway train, the doors that fall) from where it
 * has gone. Each part goes its own way, from its view in the one picture to
 * its view in the next.
 *
 * Smooth movement (#31): the same for what moves in the world (enemies,
 * people, doors, smoke and blood). A model is a tree of parts, each with a matrix to its
 * parent; every corner is marked with its part's pose (gte.c). The next
 * picture's poses are known too, so each joint is put between the two and
 * the corners go along with their part. What has no pose in both (a
 * shot's flash, a model just come or gone, one put somewhere else) stays as it is
 * till the next picture.
 *
 * Fades (and the cinema bars) are see-through tiles, a shade darker each
 * picture: with smooth movement their shade goes from the one to the next
 * too. */
#ifdef _WIN32
#include <windows.h>                              /* (before rt.h: its register names) */
#else
#include <time.h>
#endif
#include "smooth.h"
#include "swapmodel.h"
#include "rt.h"

#include <math.h>
#include <stdio.h>

#include <stdlib.h>
#include <string.h>

int g_smooth_camera = 0, g_smooth_motion = 0;

#define WS_MATRIX 0x80065BB0u                     /* GsWSMATRIX: short m[3][3], long t[3] at +20 */
#define PLAYER_YAW_A (0x800A85C0u + 0x46)
#define CAM_PITCH_A 0x800A865Cu

static inline uint32_t ram32(uint32_t a) { uint32_t v; memcpy(&v, g_ram + (a & 0x1FFFFC), 4); return v; }
static inline uint16_t ram16(uint32_t a) { uint16_t v; memcpy(&v, g_ram + (a & 0x1FFFFE), 2); return v; }

typedef struct { double Rm[3][3], T[3], C[3], h; } Cam;   /* view = Rm world + T; position C; projection distance (0: not known) */

#define FROM 4
typedef struct {
    SmoothOp *ops;
    int n, cap;
    float *proj;                                  /* per op: centre x, y, projection distance, x squeeze */
    Cam then;                                     /* the camera when its drawing came: for corners of no known part */
    int cam, yaw, pitch;                          /* that's known; yaw and pitch then (game units) */
    double side, up;                              /* how far it can be turned: what's drawn past its edges (gs_drivers.c: past_edge) */
    int threed, tainted, fed;
    struct { uint32_t id; int n; } from[FROM];    /* the views its corners were drawn from (gte_view), how many each */
    uint32_t pose_to;                             /* the last pose worked out for it (the first: after the picture before's) */
    unsigned serial;
    double shown, ready;                          /* when it was shown; when its drawing began */
} Frame;

static Frame rec, shown[2];                       /* being drawn; shown (0 newest) */
static unsigned serial;
static double pace;                              /* how long a picture is shown (seconds) */
static int disp_x, disp_y, disp_w, disp_h;

static int feeds_back(const Frame *f);
static const HdImg **held;
static int nheld, capheld;
static int cmp_ptr(const void *a, const void *b) {
    uintptr_t x = (uintptr_t)*(const HdImg *const *)a, y = (uintptr_t)*(const HdImg *const *)b;
    return x < y ? -1 : x > y;
}
static const HdImg *held_next[1024];              /* the next picture's, of what's drawn of it already */
static int nheld_next;
int smooth_holds(const HdImg *im) {
    for (int i = 0; i < nheld_next; i++) if (held_next[i] == im) return 1;
    return nheld && bsearch(&im, held, (size_t)nheld, sizeof *held, cmp_ptr) != NULL;
}

/* The game loads a document's pictures and palettes over the room's as one is
 * picked up, with the room still shown (its last picture comes up during it),
 * and the room's back at the end (item_pickup.c). A picture can't be drawn
 * again from them meanwhile (it was a jumble): each stays as the game drew it,
 * until the first one drawn after. */
static int stale;                                 /* 2: during it, 1: until the next picture */
void smooth_stale(int on) { stale = on ? 2 : stale ? 1 : 0; }

void smooth_reset(void) {
    nheld = nheld_next = 0;
    rec.n = 0; rec.cam = 0; rec.threed = rec.tainted = 0;
    memset(rec.from, 0, sizeof rec.from);
    shown[0].n = shown[1].n = 0;
    shown[0].cam = shown[1].cam = 0;
    stale = 0;
}

static int replaying, why;                       /* RT_SMOOTH_WHY: say why a picture isn't redrawn */
void smooth_replaying(int on) { replaying = on; }

/* For the log: extra pictures not turned all the way (way_make). */
static unsigned far_turns;
static double far_most;
void smooth_log_turns(void) {
    if (far_turns) rt_log("smooth: %u extra pictures in quick turns (up to %.0f degrees at once) held at what was drawn past the edge", far_turns, far_most * 180 / M_PI);
    far_turns = 0;
    far_most = 0;
}

static int active(void) {
    static int test = -1;
    if (test < 0) {
        test = getenv("RT_SMOOTH") != NULL || getenv("RT_SMOOTH_TEST") != NULL;
        why = getenv("RT_SMOOTH_WHY") != NULL;
    }
    return (g_smooth_camera || g_smooth_motion || test) && !replaying;
}

static SmoothOp *push(void) {
    if (rec.n == rec.cap) {
        rec.cap = rec.cap ? rec.cap * 2 : 4096;
        rec.ops = realloc(rec.ops, (size_t)rec.cap * sizeof *rec.ops);
        rec.proj = realloc(rec.proj, (size_t)rec.cap * 4 * sizeof *rec.proj);
    }
    return &rec.ops[rec.n++];
}

static int camera_from(Cam *o, const DMat *ws) {
    double m[3][3], t[3];
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) m[r][c] = ws->r[r * 3 + c];
        t[r] = ws->t[r];
    }
    /* the camera's position: m C + t = 0 (m as it is: a touch off a pure turn) */
    double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                 m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (fabs(det) < 1e-6) return 0;
    double inv[3][3] = {
        {(m[1][1] * m[2][2] - m[1][2] * m[2][1]) / det, (m[0][2] * m[2][1] - m[0][1] * m[2][2]) / det, (m[0][1] * m[1][2] - m[0][2] * m[1][1]) / det},
        {(m[1][2] * m[2][0] - m[1][0] * m[2][2]) / det, (m[0][0] * m[2][2] - m[0][2] * m[2][0]) / det, (m[0][2] * m[1][0] - m[0][0] * m[1][2]) / det},
        {(m[1][0] * m[2][1] - m[1][1] * m[2][0]) / det, (m[0][1] * m[2][0] - m[0][0] * m[2][1]) / det, (m[0][0] * m[1][1] - m[0][1] * m[1][0]) / det}};
    for (int i = 0; i < 3; i++) o->C[i] = -(inv[i][0] * t[0] + inv[i][1] * t[1] + inv[i][2] * t[2]);
    /* the turn made exact (rows of unit length, at right angles), so turns
     * between two cameras come out right however small */
    double *r0 = m[0], *r1 = m[1], r2[3];
    double n0 = sqrt(r0[0] * r0[0] + r0[1] * r0[1] + r0[2] * r0[2]);
    for (int i = 0; i < 3; i++) r0[i] /= n0;
    double d = r1[0] * r0[0] + r1[1] * r0[1] + r1[2] * r0[2];
    for (int i = 0; i < 3; i++) r1[i] -= d * r0[i];
    double n1 = sqrt(r1[0] * r1[0] + r1[1] * r1[1] + r1[2] * r1[2]);
    for (int i = 0; i < 3; i++) r1[i] /= n1;
    r2[0] = r0[1] * r1[2] - r0[2] * r1[1];
    r2[1] = r0[2] * r1[0] - r0[0] * r1[2];
    r2[2] = r0[0] * r1[1] - r0[1] * r1[0];
    if (r2[0] * m[2][0] + r2[1] * m[2][1] + r2[2] * m[2][2] < 0) for (int i = 0; i < 3; i++) r2[i] = -r2[i];
    for (int i = 0; i < 3; i++) { o->Rm[0][i] = r0[i]; o->Rm[1][i] = r1[i]; o->Rm[2][i] = r2[i]; }
    for (int r = 0; r < 3; r++) o->T[r] = -(o->Rm[r][0] * o->C[0] + o->Rm[r][1] * o->C[1] + o->Rm[r][2] * o->C[2]);
    o->h = 0;
    return 1;
}
static void camera_now(Frame *f) {
    DMat ws;
    for (int i = 0; i < 9; i++) ws.r[i] = (int16_t)ram16(WS_MATRIX + (uint32_t)i * 2) / 4096.0;
    for (int i = 0; i < 3; i++) ws.t[i] = (int32_t)ram32(WS_MATRIX + 20 + (uint32_t)i * 4);
    if (!camera_from(&f->then, &ws)) return;
    f->yaw = (int16_t)ram16(PLAYER_YAW_A);
    f->pitch = (int16_t)ram16(CAM_PITCH_A);
    extern double port_edge_turn[2];
    f->side = port_edge_turn[0];
    f->up = port_edge_turn[1];
    f->cam = 1;
}

/* The view a triangle was drawn from: its corners' part's. */
static uint32_t view_of(const RPrim *p) {
    for (int k = 0; k < 3; k++) {
        const GtePose *q = gte_pose(p->v[k].part);
        if (q) return q->view;
    }
    return 0;
}
static void view_seen(Frame *f, uint32_t id) {
    if (!id) return;
    int k = 0, least = 0;
    for (; k < FROM && f->from[k].n; k++) {
        if (f->from[k].id == id) { f->from[k].n++; return; }
        if (f->from[k].n < f->from[least].n) least = k;
    }
    if (k == FROM) k = least;
    f->from[k].id = id;
    f->from[k].n = 1;
}
static int view_in(const Frame *f, uint32_t id) {
    for (int k = 0; k < FROM; k++) if (f->from[k].n && f->from[k].id == id) return 1;
    return 0;
}
static uint32_t view_most(const Frame *f) {
    int best = 0;
    for (int k = 1; k < FROM; k++) if (f->from[k].n > f->from[best].n) best = k;
    return f->from[best].n ? f->from[best].id : 0;
}
static const Cam *cam_of(uint32_t view) {         /* NULL: not known */
    static struct { uint32_t id; int ok; Cam c; } cams[32];
    int k = view % 32;
    if (!view) return NULL;
    if (cams[k].id != view) {
        const GteView *v = gte_view(view);
        cams[k].id = view;
        cams[k].ok = v && camera_from(&cams[k].c, &v->ws);
        if (cams[k].ok) cams[k].c.h = v->h;
    }
    return cams[k].ok ? &cams[k].c : NULL;
}

void gte_projection(double *h, double *ofx, double *ofy);   /* gte.c */
void gpu_draw_offset(int *x, int *y);                         /* gpu.c */
int gpu_an_enemys(uint32_t obj);
extern int g_widescreen;

int g_smooth_skip;
int smooth_keeps(void) { return g_smooth_camera && active(); }

/* A triangle with a corner at or behind the camera is kept whole (gpu.c,
 * near_tri): its corners as they are in the camera's space, the depth with
 * GTE_VIEW_Z added. Cut at the near plane once it's turned (put_cut). */
static int in_view_space(const RPrim *p) { return p->kind == RP_TRI && p->v[0].z < GTE_VIEW_Z / 2; }

void smooth_prim(const RPrim *p) {
    if (!active() || g_smooth_skip) return;
    if (!rec.cam) { rec.ready = smooth_clock(); camera_now(&rec); rec.pose_to = gte_pose_last(); }               /* the game's view for what it draws now */
    SmoothOp *o = push();
    o->kind = SO_PRIM;
    o->p = *p;
    float *pj = &rec.proj[(rec.n - 1) * 4];
    double h, ofx, ofy;
    int dx, dy;
    gte_projection(&h, &ofx, &ofy);
    gpu_draw_offset(&dx, &dy);
    pj[0] = (float)(dx + ofx);
    pj[1] = (float)(dy + ofy);
    pj[2] = (float)h;
    pj[3] = g_widescreen ? 0.75f : 1.0f;
    if (in_view_space(p) || (p->kind == RP_TRI && p->v[0].z > 0 && p->v[1].z > 0 && p->v[2].z > 0)) {
        rec.threed++;
        uint32_t view = view_of(p);
        const GteView *v = gte_view(view);
        view_seen(&rec, view);
        if (v) pj[2] = (float)v->h;
    }
}

void smooth_fill(int x, int y, int w, int h, uint16_t color) {
    if (!active()) return;
    SmoothOp *o = push();
    o->kind = SO_FILL;
    o->x = x; o->y = y; o->w = w; o->h = h; o->color = color;
}

void smooth_zclear(int x, int y, int w, int h) {
    if (!active()) return;
    SmoothOp *o = push();
    o->kind = SO_ZCLEAR;
    o->x = x; o->y = y; o->w = w; o->h = h;
}

static int over_display(int x, int y, int w, int h, int dx, int dy, int dw, int dh) {
    return x < dx + dw && dx < x + w && y < dy + dh && dy < y + h;
}

void smooth_taint(int x, int y, int w, int h) {
    if (!active()) return;
    rec.tainted |= w > 0 && h > 0;               /* (which buffer it went into is checked at the flip) */
    if (rec.tainted) {
        SmoothOp *o = push();                     /* kept as a marker: an empty fill */
        o->kind = SO_FILL;
        o->x = x; o->y = y; o->w = w; o->h = h; o->color = 0xFFFF;
    }
}

double smooth_clock(void) {
#ifdef _WIN32
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
#endif
}

void smooth_flip(int x, int y) {
    if (!active()) return;
    GpuDisplay d;
    gpu_display(&d);
    if (x == disp_x && y == disp_y && shown[0].n) return;   /* the same buffer again */
    disp_x = x; disp_y = y; disp_w = d.w; disp_h = d.h;
    /* what was drawn since the last flip, into the buffer now shown */
    Frame f = shown[1];
    shown[1] = shown[0];
    shown[0] = rec;
    rec = f;
    Frame *s = &shown[0];
    int k = 0, tainted = 0;
    for (int i = 0; i < s->n; i++) {
        SmoothOp *o = &s->ops[i];
        int in;
        if (o->kind == SO_PRIM) in = over_display(o->p.dx1, o->p.dy1, o->p.dx2 - o->p.dx1 + 1, o->p.dy2 - o->p.dy1 + 1, x, y, d.w, d.h);
        else in = over_display(o->x, o->y, o->w, o->h, x, y, d.w, d.h);
        if (!in) continue;
        if (o->kind == SO_FILL && o->color == 0xFFFF) {
            if (why && !tainted) rt_log("smooth: put into the picture: %d,%d %dx%d", o->x, o->y, o->w, o->h);
            tainted = 1;
            continue;
        }
        s->ops[k] = *o;
        memcpy(&s->proj[k * 4], &s->proj[i * 4], 4 * sizeof *s->proj);
        k++;
    }
    s->n = k;
    s->tainted = tainted;
    s->fed = feeds_back(s);
    /* the HD images it draws from: kept while it's shown */
    nheld = 0;
    for (int i = 0; i < k; i++) {
        const HdImg *im = s->ops[i].kind == SO_PRIM ? s->ops[i].p.hd : NULL;
        if (!im || (nheld && held[nheld - 1] == im)) continue;
        if (nheld == capheld) { capheld = capheld ? capheld * 2 : 256; held = realloc(held, (size_t)capheld * sizeof *held); }
        held[nheld++] = im;
    }
    qsort(held, (size_t)nheld, sizeof *held, cmp_ptr);
    s->serial = ++serial;
    if (stale == 1) stale = 0;
    static int rotcheck = -1;
    if (rotcheck < 0) rotcheck = getenv("RT_SMOOTH_ROTCHECK") != NULL;
    if (rotcheck && shown[1].cam && s->cam) {
        void smooth_rotcheck(const double a[3][3], const double b[3][3], int dyaw, int dpitch);
        smooth_rotcheck(shown[1].then.Rm, s->then.Rm, s->yaw - shown[1].yaw, s->pitch - shown[1].pitch);
    }
    {
        static int cl = -1;
        if (cl < 0) cl = getenv("RT_SMOOTH_CAMLOG") != NULL;
        if (cl && s->cam)
            rt_log("smooth: shown #%u yaw %d pitch %d | matrix yaw %.1f pitch %.1f | C %.0f %.0f %.0f | now yaw %d pitch %d look %d,%d",
                   s->serial, s->yaw, s->pitch, atan2(s->then.Rm[0][2], s->then.Rm[0][0]) * 4096 / (2 * M_PI),
                   asin(-s->then.Rm[1][2]) * 4096 / (2 * M_PI), s->then.C[0], s->then.C[1], s->then.C[2],
                   (int16_t)ram16(PLAYER_YAW_A), (int16_t)ram16(CAM_PITCH_A), g_input.look_dx, g_input.look_dy);
    }
    s->shown = smooth_clock();
    /* The game's pace: the shortest of the last few pictures' times. One
     * held longer (a shot's hit stops the game for a moment) says nothing
     * about the next: taken for its time, that one moved too slowly and
     * then jumped. */
    {
        static double was[4];
        static int at;
        was[at++ & 3] = s->shown - shown[1].shown;
        pace = was[0];
        for (int i = 1; i < 4; i++) if (was[i] < pace) pace = was[i];
    }
    rec.n = 0; rec.cam = 0; rec.threed = 0; rec.tainted = 0;
    memset(rec.from, 0, sizeof rec.from);
}

/* The way to the next picture begins when that's known: right after the
 * swap, or a refresh late after a shot's hit. */
static double begun(void) { return rec.ready > shown[0].shown ? rec.ready : shown[0].shown; }

static unsigned hold_of;                          /* the picture a hit holds up */
static double hold_at, hold_f, hold_end;

double smooth_fraction(double now) {
    if (!shown[0].n || !shown[1].n || !rec.cam) return 0;
    double period = pace;
    if (period < 1 / 70.0) period = 1 / 70.0;
    if (period > 1 / 14.0) period = 1 / 14.0;
    double f = (now - begun()) / period;
    if (hold_of == shown[0].serial && now > hold_at) f = hold_end > hold_at ? hold_f + (1 - hold_f) * (now - hold_at) / (hold_end - hold_at) : 1;
    return f < 0 ? 0 : f > 1 ? 1 : f;
}

/* The game stops for a moment (a shot's hit: mainloop.c, n_shot_HitPause):
 * the picture shown stays that much longer, so what's left of its way is
 * spread over it: slower, instead of there early and frozen. */
void smooth_hold(double seconds) {
    if (!active() || !shown[0].n || !rec.cam || hold_of == shown[0].serial) return;
    double now = smooth_clock(), f = smooth_fraction(now);
    hold_end = begun() + pace + seconds;
    if (hold_end <= now) return;
    hold_f = f;
    hold_at = now;
    hold_of = shown[0].serial;
}

/* ------------------------------------------------------------ the camera now */

static void mul(double a[3][3], double b[3][3], double out[3][3]) {
    double r[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    memcpy(out, r, sizeof r);
}

static void rot_x(double a, double m[3][3]) {
    double c = cos(a), s = sin(a);
    double r[3][3] = {{1, 0, 0}, {0, c, -s}, {0, s, c}};
    memcpy(m, r, sizeof r);
}
static void rot_y(double a, double m[3][3]) {
    double c = cos(a), s = sin(a);
    double r[3][3] = {{c, 0, s}, {0, 1, 0}, {-s, 0, c}};
    memcpy(m, r, sizeof r);
}

static double g_extra_yaw, g_extra_pitch;        /* testing: game units more than the game's */

/* The camera f of the way from its place in the picture shown to its place
 * in the next one. The game has made the next one already (its logic runs a
 * frame ahead of what's shown, and its drawing goes out right after the
 * swap), so that is known: the way between is the camera's real path, at
 * the moment the game itself would show it, with nothing guessed. */
typedef struct {
    uint32_t va, vb;                              /* from this view to that one */
    int cut;                                      /* that's somewhere else (a cut, a door): it stays as it is */
    double D[3][3], d[3];                         /* view now = D view then + d */
    double zoom;                                  /* the projection's distance now, against then */
    DMat view;                                    /* world to view, now */
} Way;
#define WAYS 8
static Way ways[WAYS];                            /* this redrawing's; the first: most corners' */
static int nways;
static double way_f, way_side, way_up;            /* (and how far the picture can be turned) */

static void way_make(Way *w, const Cam *a, const Cam *b) {
    double Rm[3][3], C[3], f = way_f;
    memcpy(Rm, a->Rm, sizeof Rm);
    memcpy(C, a->C, sizeof C);
    w->cut = 0;
    w->zoom = 1;
    if (b && f > 0) {
        /* the turn from one to the other, f of it (about its own axis) */
        double At[3][3], dR[3][3];
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) At[i][j] = a->Rm[j][i];
        mul((double (*)[3])b->Rm, At, dR);
        double cosang = (dR[0][0] + dR[1][1] + dR[2][2] - 1) / 2;
        cosang = cosang > 1 ? 1 : cosang < -1 ? -1 : cosang;
        double ang = acos(cosang), dist = 0;
        for (int i = 0; i < 3; i++) dist += (b->C[i] - a->C[i]) * (b->C[i] - a->C[i]);
        double z = a->h > 0 && b->h > 0 ? b->h / a->h : 1;
        w->cut = !(ang < M_PI / 4 && dist < 600.0 * 600.0 && z < 1.25 && z > 0.8);
        /* No further than what was drawn past the edges: a flick's first
         * picture has less there than the turn that comes. It waits there
         * for the next one (a moment of a turn too quick to follow), where
         * the sides had holes. */
        double turn = ang * f, side = fabs(atan2(dR[2][0], dR[2][2])), up = fabs(asin(dR[2][1] > 1 ? 1 : dR[2][1] < -1 ? -1 : dR[2][1]));
        double least = 1;
        if (side * f > way_side) least = way_side / (side * f);
        if (up * f > way_up && way_up / (up * f) < least) least = way_up / (up * f);
        if (!w->cut && least < 1) { turn *= least; far_turns++; if (ang > far_most) far_most = ang; }
        if (why) rt_log("smooth: camera %u->%u: turn %.2f deg, moved %.1f, f %.2f%s", w->va, w->vb, ang * 180 / M_PI, sqrt(dist), f, w->cut ? ": a cut" : "");
        if (!w->cut) {
            w->zoom = 1 + (z - 1) * f;
            double ax[3] = {dR[2][1] - dR[1][2], dR[0][2] - dR[2][0], dR[1][0] - dR[0][1]};
            double sn = sqrt(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
            if (sn > 1e-9 && ang > 1e-9) {
                for (int i = 0; i < 3; i++) ax[i] /= sn;
                double t = turn, c = cos(t), s = sin(t), k = 1 - c, x = ax[0], y = ax[1], z = ax[2];
                double r[3][3] = {{c + x * x * k, x * y * k - z * s, x * z * k + y * s},
                                  {y * x * k + z * s, c + y * y * k, y * z * k - x * s},
                                  {z * x * k - y * s, z * y * k + x * s, c + z * z * k}};
                mul(r, (double (*)[3])a->Rm, Rm);
            }
            for (int i = 0; i < 3; i++) C[i] = a->C[i] + f * (b->C[i] - a->C[i]);
        }
    }
    if (g_extra_yaw || g_extra_pitch) {
        double ry[3][3], rx[3][3], m[3][3];
        rot_y(-g_extra_yaw * (2 * M_PI / 4096), ry);
        rot_x(g_extra_pitch * (2 * M_PI / 4096), rx);
        mul(rx, Rm, m);
        mul(m, ry, Rm);
    }
    double Rt[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) { w->view.r[i * 3 + j] = Rm[i][j]; Rt[i][j] = a->Rm[j][i]; }
    for (int i = 0; i < 3; i++) w->view.t[i] = -(Rm[i][0] * C[0] + Rm[i][1] * C[1] + Rm[i][2] * C[2]);
    mul(Rm, Rt, w->D);
    for (int i = 0; i < 3; i++) w->d[i] = w->view.t[i] - (w->D[i][0] * a->T[0] + w->D[i][1] * a->T[1] + w->D[i][2] * a->T[2]);
}

/* ------------------------------------------------------------ what moves */

/* A picture's poses, by coordinate. A coordinate used for several things
 * in one picture (a local variable of the game's) says nothing about any
 * of them: its id is 0. */
#define NEXT 8192
typedef struct { struct { uint32_t coord, id, stamp; int unseen; } at[NEXT]; uint32_t now; int n, whole; unsigned serial; } Poses;
static Poses poses_next, poses_shown;

static void pose_put(Poses *t, uint32_t id, const GtePose *p, int unseen) {
    uint32_t h = (p->coord * 0x9E3779B1u) >> 19;
    for (int i = 0; i < 16; i++, h = (h + 1) % NEXT) {
        if (t->at[h].stamp != t->now || (t->at[h].coord == p->coord && t->at[h].unseen && !unseen)) {
            t->at[h].stamp = t->now;
            t->at[h].coord = p->coord;
            t->at[h].id = id;
            t->at[h].unseen = unseen;
            return;
        }
        if (t->at[h].coord != p->coord) continue;
        if (unseen && !t->at[h].unseen) return;   /* (drawn: that's the one) */
        const GtePose *q = gte_pose(t->at[h].id);
        if (!q || q->n != p->n || memcmp(q->local, p->local, sizeof *p->local * (size_t)p->n)) t->at[h].id = 0;
        return;
    }
}

/* Is this pose one worked out for the picture (from: the one before its
 * first)? A corner's part is found by its pixel at times, and a line of
 * the HUD's starting on the pixel a zombie's forearm had a picture ago was
 * taken for the forearm: in two places then, it stood still. */
static int pose_of(const Frame *f, uint32_t from, uint32_t id) { return !from || (id - from - 1 < f->pose_to - from); }

/* From the corners drawn for it (so far: the next one may not be whole
 * yet), then the parts worked out for it with nothing of them to be seen. */
static void poses_read(Poses *t, const Frame *f, unsigned of, uint32_t from) {
    if (t->serial != of || t->n > f->n || !t->now) {
        t->now++;
        t->n = 0;
        t->serial = of;
        t->whole = -1;
    }
    uint32_t last = 0;
    for (; t->n < f->n; t->n++) {
        const SmoothOp *o = &f->ops[t->n];
        if (o->kind != SO_PRIM || o->p.kind != RP_TRI || !(o->p.v[0].z > 0 && o->p.v[1].z > 0 && o->p.v[2].z > 0)) continue;
        for (int k = 0; k < 3; k++) {
            uint32_t id = o->p.v[k].part;
            if (!id || id == last || !pose_of(f, from, id)) continue;
            last = id;
            const GtePose *p = gte_pose(id);
            if (p) pose_put(t, id, p, 0);
        }
    }
    if (t->whole == t->n || !from || f->pose_to - from > 2000) return;
    t->whole = t->n;
    for (uint32_t id = from + 1; id != f->pose_to + 1; id++) {
        const GtePose *p = gte_pose(id);
        if (p && p->n && p->coord >= 0x80000000u && view_in(f, p->view)) pose_put(t, id, p, 1);
    }
}
static const GtePose *pose_in(const Poses *t, uint32_t coord) {
    uint32_t h = (coord * 0x9E3779B1u) >> 19;
    for (int i = 0; i < 16; i++, h = (h + 1) % NEXT) {
        if (t->at[h].stamp != t->now) return NULL;
        if (t->at[h].coord == coord) return gte_pose(t->at[h].id);
    }
    return NULL;
}

/* Which view of the next picture's goes with which of this one's: what most
 * of the parts drawn from it are drawn from there. */
static struct { uint32_t va, vb; int n; } pairs[16];
static int npairs, paired_n;
static unsigned paired_serial;
static void views_pair(void) {
    if (paired_serial == shown[0].serial && paired_n == rec.n) return;
    paired_serial = shown[0].serial;
    paired_n = rec.n;
    npairs = 0;
    for (int i = 0; i < NEXT; i++) {
        if (poses_shown.at[i].stamp != poses_shown.now) continue;
        const GtePose *a = gte_pose(poses_shown.at[i].id), *b = a ? pose_in(&poses_next, a->coord) : NULL;
        if (!b) continue;
        int k = 0;
        while (k < npairs && !(pairs[k].va == a->view && pairs[k].vb == b->view)) k++;
        if (k == 16) continue;
        if (k == npairs) { pairs[k].va = a->view; pairs[k].vb = b->view; pairs[k].n = 0; npairs++; }
        pairs[k].n += poses_shown.at[i].unseen ? 1 : 8;
    }
}
static uint32_t view_next(uint32_t va) {
    int best = -1;
    for (int k = 0; k < npairs; k++) if (pairs[k].va == va && (best < 0 || pairs[k].n > pairs[best].n)) best = k;
    return best < 0 ? 0 : pairs[best].vb;
}

static const Way *way_of(uint32_t va, uint32_t vb) {
    for (int i = 0; i < nways; i++) if (ways[i].va == va && ways[i].vb == vb) return &ways[i];
    const Cam *a = cam_of(va), *b = cam_of(vb);
    if (!a || !b || nways == WAYS) return &ways[0];
    Way *w = &ways[nways++];
    w->va = va;
    w->vb = vb;
    way_make(w, a, b);
    return w;
}
/* known: the next picture's drawing has come (and both pictures' poses are read) */
static void ways_start(double f, int known) {
    const Frame *a = &shown[0], *b = &rec;
    uint32_t va = view_most(a), vb = 0;
    if (known) { views_pair(); vb = view_next(va); if (!vb) vb = view_most(b); }
    const Cam *ca = cam_of(va), *cb = cam_of(vb);
    if (!ca || (known && !cb)) { va = vb = 0; ca = &a->then; cb = known ? &b->then : NULL; }
    way_f = f;
    ways[0].va = va;
    ways[0].vb = vb;
    way_make(&ways[0], ca, cb);
    nways = 1;
}

static void dm_mul(const DMat *a, const DMat *b, DMat *o) {
    DMat r;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) r.r[i * 3 + j] = a->r[i * 3] * b->r[j] + a->r[i * 3 + 1] * b->r[3 + j] + a->r[i * 3 + 2] * b->r[6 + j];
        r.t[i] = a->r[i * 3] * b->t[0] + a->r[i * 3 + 1] * b->t[1] + a->r[i * 3 + 2] * b->t[2] + a->t[i];
    }
    *o = r;
}
static int dm_inv(const DMat *m, DMat *o) {
    const double *a = m->r;
    double c0 = a[4] * a[8] - a[5] * a[7], c1 = a[5] * a[6] - a[3] * a[8], c2 = a[3] * a[7] - a[4] * a[6];
    double det = a[0] * c0 + a[1] * c1 + a[2] * c2;
    if (fabs(det) < 1e-9) return 0;
    double v[9] = {c0, a[2] * a[7] - a[1] * a[8], a[1] * a[5] - a[2] * a[4],
                   c1, a[0] * a[8] - a[2] * a[6], a[2] * a[3] - a[0] * a[5],
                   c2, a[1] * a[6] - a[0] * a[7], a[0] * a[4] - a[1] * a[3]};
    for (int i = 0; i < 9; i++) o->r[i] = v[i] / det;
    for (int i = 0; i < 3; i++) o->t[i] = -(o->r[i * 3] * m->t[0] + o->r[i * 3 + 1] * m->t[1] + o->r[i * 3 + 2] * m->t[2]);
    return 1;
}

/* A matrix's columns as a turn (a unit quaternion) and their lengths: 0 if
 * it isn't one (a slant, a mirror). */
static int to_turn(const double *r, double q[4], double len[3]) {
    double m[3][3];
    for (int c = 0; c < 3; c++) {
        len[c] = sqrt(r[c] * r[c] + r[3 + c] * r[3 + c] + r[6 + c] * r[6 + c]);
        if (len[c] < 1e-4) return 0;
        for (int i = 0; i < 3; i++) m[i][c] = r[i * 3 + c] / len[c];
    }
    for (int c = 0; c < 3; c++) {
        int d = (c + 1) % 3;
        if (fabs(m[0][c] * m[0][d] + m[1][c] * m[1][d] + m[2][c] * m[2][d]) > 0.02) return 0;
    }
    if (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
        m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]) < 0) return 0;
    double tr = m[0][0] + m[1][1] + m[2][2], s;
    if (tr > 0) {
        s = sqrt(tr + 1) * 2;
        q[0] = s / 4; q[1] = (m[2][1] - m[1][2]) / s; q[2] = (m[0][2] - m[2][0]) / s; q[3] = (m[1][0] - m[0][1]) / s;
    } else {
        int i = m[1][1] > m[0][0] ? 1 : 0;
        if (m[2][2] > m[i][i]) i = 2;
        int j = (i + 1) % 3, k = (i + 2) % 3;
        s = sqrt(1 + m[i][i] - m[j][j] - m[k][k]) * 2;
        q[1 + i] = s / 4;
        q[0] = (m[k][j] - m[j][k]) / s;
        q[1 + j] = (m[j][i] + m[i][j]) / s;
        q[1 + k] = (m[k][i] + m[i][k]) / s;
    }
    double n = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (int i = 0; i < 4; i++) q[i] /= n;
    return 1;
}

/* f of the way from a to b, along the turn between them. */
static void dm_between(const DMat *a, const DMat *b, double f, DMat *o) {
    double qa[4], qb[4], la[3], lb[3];
    for (int i = 0; i < 3; i++) o->t[i] = a->t[i] + (b->t[i] - a->t[i]) * f;
    if (!memcmp(a->r, b->r, sizeof a->r)) { memcpy(o->r, a->r, sizeof a->r); return; }
    if (!to_turn(a->r, qa, la) || !to_turn(b->r, qb, lb)) {
        for (int i = 0; i < 9; i++) o->r[i] = a->r[i] + (b->r[i] - a->r[i]) * f;
        return;
    }
    double d = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3], ka, kb, q[4];
    if (d < 0) { d = -d; for (int i = 0; i < 4; i++) qb[i] = -qb[i]; }
    if (d > 0.9999) { ka = 1 - f; kb = f; }
    else { double t = acos(d), s = sin(t); ka = sin((1 - f) * t) / s; kb = sin(f * t) / s; }
    double n = 0;
    for (int i = 0; i < 4; i++) { q[i] = qa[i] * ka + qb[i] * kb; n += q[i] * q[i]; }
    n = sqrt(n);
    double w = q[0] / n, x = q[1] / n, y = q[2] / n, z = q[3] / n;
    double m[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y),
                   2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x),
                   2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)};
    for (int i = 0; i < 9; i++) o->r[i] = m[i] * (la[i % 3] + (lb[i % 3] - la[i % 3]) * f);
}

#define FAR_STEP 1000.0                           /* further in one frame: put there, not walked */

/* Where a part stands f of the way from the one pose to the other: 0 if
 * its model has gone too far to have walked. (Not the part itself: the end
 * of a plant's arm goes further than that as it strikes.) */
static int pose_between(const GtePose *a, const GtePose *b, double f, DMat *w) {
    const double *ra = a->local[a->n - 1].t, *rb = b->local[b->n - 1].t;
    double dist = 0;
    for (int i = 0; i < 3; i++) dist += (rb[i] - ra[i]) * (rb[i] - ra[i]);
    if (dist > FAR_STEP * FAR_STEP) return 0;
    DMat l, bl = b->local[a->n - 1];
    if (a->art != b->art) {                       /* a sprite's next picture: this one only grows as the effect does */
        for (int c = 0; c < 3; c++) {
            double la = 0, lb = 0;
            for (int i = 0; i < 3; i++) { la += a->local[0].r[i * 3 + c] * a->local[0].r[i * 3 + c]; lb += bl.r[i * 3 + c] * bl.r[i * 3 + c]; }
            double grow = c < 2 && a->zoom[c] > 0 && b->zoom[c] > 0 ? b->zoom[c] / a->zoom[c] : 1;
            for (int i = 0; i < 3; i++) bl.r[i * 3 + c] *= lb > 1e-12 ? sqrt(la / lb) * grow : 1;
        }
    }
    dm_between(&a->local[a->n - 1], &bl, f, w);
    for (int k = a->n - 2; k >= 0; k--) { dm_between(&a->local[k], &b->local[k], f, &l); dm_mul(w, &l, w); }
    return 1;
}

/* A part's way in the world from the picture shown to f of the way to the
 * next: 0 if it stands still (or its way isn't known). */
static int part_moved(uint32_t id, double f, DMat *m) {
    const GtePose *a = gte_pose(id);
    if (!a || !a->n) return 0;
    const GtePose *b = pose_in(&poses_next, a->coord);
    if (!b || !pose_in(&poses_shown, a->coord) || b == a || b->n != a->n || memcmp(a->chain, b->chain, sizeof *a->chain * (size_t)a->n)) return 0;
    if (!memcmp(a->local, b->local, sizeof *a->local * (size_t)a->n)) return 0;
    DMat w, inv;
    if (!pose_between(a, b, f, &w) || !dm_inv(&a->w, &inv)) return 0;
    dm_mul(&w, &inv, m);
    return 1;
}

/* The same for a part as the next picture has it: from there back to f of
 * the way. 0 if its way isn't known (it stands still: 1, and m as it is). */
static int part_coming(uint32_t id, double f, DMat *m) {
    const GtePose *b = gte_pose(id);
    if (!b || !b->n || pose_in(&poses_next, b->coord) == NULL) return 0;
    const GtePose *a = pose_in(&poses_shown, b->coord);
    if (!a || a->n != b->n || memcmp(a->chain, b->chain, sizeof *a->chain * (size_t)a->n)) return 0;
    memset(m, 0, sizeof *m);
    m->r[0] = m->r[4] = m->r[8] = 1;
    if (!memcmp(a->local, b->local, sizeof *a->local * (size_t)a->n)) return 1;
    DMat w, inv;
    if (!pose_between(a, b, f, &w) || !dm_inv(&b->w, &inv)) return 0;
    dm_mul(&w, &inv, m);
    return 1;
}

/* The parts of the picture being redrawn, and of the next one's coming into
 * it, each worked out once. */
#define PARTS 4096
typedef struct { uint32_t id, stamp; int moved; const Way *w; DMat v; } Part;
static Part parts[PARTS], coming[PARTS];
static uint32_t parts_now;

static void cam_matrix(const Cam *c, DMat *m) {
    for (int r = 0; r < 3; r++) {
        for (int j = 0; j < 3; j++) m->r[r * 3 + j] = c->Rm[r][j];
        m->t[r] = c->T[r];
    }
}
/* A part as shown: the way its view goes; v: its own movement, in the view then. */
static const Part *part_now(uint32_t id, double f, int known, int motion) {
    Part *p = &parts[id % PARTS];
    if (p->id == id && p->stamp == parts_now) return p;
    p->id = id;
    p->stamp = parts_now;
    p->moved = 0;
    p->w = &ways[0];
    const GtePose *a = gte_pose(id);
    if (!a || !known) return p;
    const GtePose *b = pose_in(&poses_next, a->coord);
    uint32_t vb = b ? b->view : view_next(a->view);
    if (vb) p->w = way_of(a->view, vb);
    const Cam *c = cam_of(a->view);
    DMat m, ca, ci;
    if (!motion || !c || !part_moved(id, f, &m)) return p;
    cam_matrix(c, &ca);
    if (!dm_inv(&ca, &ci)) return p;
    dm_mul(&ca, &m, &m);                          /* in the view then: to the world, along, and back */
    dm_mul(&m, &ci, &p->v);
    p->moved = 1;
    return p;
}
/* A part as the next picture has it. v: out of its own view, back along its
 * way, into the view now; moved 0: not known. */
static const Part *part_to_come(uint32_t id, double f) {
    Part *p = &coming[id % PARTS];
    if (p->id == id && p->stamp == parts_now) return p;
    p->id = id;
    p->stamp = parts_now;
    p->moved = 0;
    const GtePose *b = gte_pose(id), *a = b ? pose_in(&poses_shown, b->coord) : NULL;
    const Cam *c = b ? cam_of(b->view) : NULL;
    DMat m, cb, ci;
    if (!a || !c || !part_coming(id, f, &m)) return p;
    p->w = way_of(a->view, b->view);
    if (p->w->vb != b->view || p->w->cut) return p;
    cam_matrix(c, &cb);
    if (!dm_inv(&cb, &ci)) return p;
    dm_mul(&m, &ci, &m);
    dm_mul(&p->w->view, &m, &p->v);
    p->moved = 1;
    return p;
}
static void along(const DMat *m, double v[3]) {
    double u[3] = {v[0], v[1], v[2]};
    for (int r = 0; r < 3; r++) v[r] = m->r[r * 3] * u[0] + m->r[r * 3 + 1] * u[1] + m->r[r * 3 + 2] * u[2] + m->t[r];
}

#define BIG_STEP 0x40                             /* a shade's step in one picture: more is a flash, a cut: as it is */

/* ------------------------------------------------------------ the same triangle in both pictures */

/* A triangle goes by the parts its corners belong to, the corners' places
 * in them (whole numbers, as the model has them: worked back from the
 * screen, exact to a hundredth) and its picture. Found in both pictures:
 *  - with its corners elsewhere in the part (Mr. X's coat, Ivy's vines,
 *    the dripping YOU DIED): they go from the one place to the other;
 *  - with other shades (light, fog): these too.
 * Only in the next one (it was turned away or off the screen: an arm's
 * other side, a body coming up from the edge): drawn already, on its way
 * there; left till the next picture it showed as a hole. */
typedef struct {
    uint32_t coord[3];
    int16_t v[3][3];
    uint8_t uv[3][2], depth, flags;
    int16_t tx, ty, cx, cy;
} TriId;
typedef struct { TriId id; int ok, link; uint32_t h; int next; } Tri;
typedef struct { int tri, first; int8_t morph, shade; float dv[3][3]; } Link;   /* tri: its op in the next picture; first: news to draw after it */

static Tri *tri_a, *tri_b;                        /* by op */
static int cap_a, cap_b;
static Link *links;                               /* by the shown picture's op */
static int cap_links;
static struct { int at, op, next; } *news;        /* the next one's own: its op, the shown one's op it comes after */
static int nnews, cap_news;
static unsigned linked_serial;
static int linked_n;

static void local_ls(const GtePose *p, const GteView *v, DMat *ls) { dm_mul(&v->ws, &p->w, ls); }

/* A corner in the camera's space (pj: the projection it was drawn with). */
static void to_view(const RVtx *v, const float *pj, double o[3]) {
    if (v->z < GTE_VIEW_Z / 2) { o[0] = v->x; o[1] = v->y; o[2] = v->z - GTE_VIEW_Z; return; }
    double z = v->z;
    o[0] = (v->x - pj[0]) / pj[3] * z / pj[2];
    o[1] = (v->y - pj[1]) * z / pj[2];
    o[2] = z;
}

#define INVS 1024
static struct { uint32_t id; int ok; DMat inv; } invs[INVS];
static int corner_local(const RVtx *v, const float *pj, int16_t out[3], uint32_t *coord, int bends) {
    const GtePose *p = gte_pose(v->part);
    if (!p || !p->n || p->coord < 0x80000000u) return 0;
    uint32_t k = v->part % INVS;
    if (invs[k].id != v->part) {
        const GteView *w = gte_view(p->view);
        DMat ls;
        invs[k].id = v->part;
        invs[k].ok = 0;
        if (w) { local_ls(p, w, &ls); invs[k].ok = dm_inv(&ls, &invs[k].inv); }
    }
    if (!invs[k].ok) return 0;
    double q[3];
    to_view(v, pj, q);
    const DMat *m = &invs[k].inv;
    for (int i = 0; i < 3; i++) {
        double x = m->r[i * 3] * q[0] + m->r[i * 3 + 1] * q[1] + m->r[i * 3 + 2] * q[2] + m->t[i], r = floor(x + 0.5);
        if ((!bends && fabs(x - r) > 0.1) || fabs(r) > 32767) return 0;   /* (cut at the near plane, or not by this matrix) */
        out[i] = (int16_t)r;
    }
    *coord = p->coord;
    return 1;
}

static uint32_t hash_bytes(const void *p, size_t n) {
    const uint8_t *b = p;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h ^ h >> 15;
}

static void tris_read(const Frame *f, Tri *t) {
    for (int i = 0; i < f->n; i++) {
        const SmoothOp *o = &f->ops[i];
        const RPrim *p = &o->p;
        t[i].ok = 0;
        t[i].link = -1;
        if (o->kind == SO_PRIM && p->own_hd < 0) continue;
        if (o->kind != SO_PRIM || p->kind != RP_TRI || !(in_view_space(p) || (p->v[0].z > 0 && p->v[1].z > 0 && p->v[2].z > 0))) continue;
        TriId *d = &t[i].id;
        memset(d, 0, sizeof *d);
        int ok = 1;
        for (int k = 0; k < 3 && ok; k++) ok = corner_local(&p->v[k], &f->proj[i * 4], d->v[k], &d->coord[k], p->own_hd > 0);
        if (!ok) continue;
        d->flags = (uint8_t)(p->textured | p->semi << 1 | p->abr << 2 | p->gouraud << 4);
        if (p->textured) {
            for (int k = 0; k < 3; k++) { d->uv[k][0] = (uint8_t)p->v[k].u; d->uv[k][1] = (uint8_t)p->v[k].v; }
            d->depth = (uint8_t)p->depth;
            d->tx = (int16_t)p->tx; d->ty = (int16_t)p->ty; d->cx = (int16_t)p->clut_x; d->cy = (int16_t)p->clut_y;
        }
        if (p->own_hd > 0) { memset(d->uv, 0, sizeof d->uv); d->tx = (int16_t)(p->own_hd & 0x7FFF); d->ty = (int16_t)(p->own_hd >> 15); d->cx = (int16_t)(p->obj >> 2 & 0x7FFF); d->cy = -1; }   /* (a swapped model's: by its number) */
        t[i].ok = 1;
    }
}

#define HEADS 32768
static int heads[HEADS];
#define MORPH 400                                 /* a corner's way in one picture, in the model's units: more is something else */

/* how: 0 the very same; 1 its corners may have moved; 2 its picture may
 * have changed (an animated texture) */
static TriId tri_key(const TriId *d, int how) {
    TriId k = *d;
    if (how == 1) memset(k.v, 0, sizeof k.v);
    if (how == 2) { memset(k.uv, 0, sizeof k.uv); k.tx = k.ty = k.cx = k.cy = 0; k.depth = 0; }
    return k;
}
static void tris_match(int na, int nb, int how) {
    memset(heads, -1, sizeof heads);
    for (int i = nb - 1; i >= 0; i--) {           /* (backwards: a chain goes in the order drawn) */
        Tri *t = &tri_b[i];
        if (!t->ok || t->link >= 0 || (how == 1 && !(t->id.flags & 1))) continue;
        TriId k = tri_key(&t->id, how);
        t->h = hash_bytes(&k, sizeof k);
        t->next = heads[t->h % HEADS];
        heads[t->h % HEADS] = i;
    }
    for (int i = 0; i < na; i++) {
        Tri *t = &tri_a[i];
        if (!t->ok || t->link >= 0 || (how == 1 && !(t->id.flags & 1))) continue;
        TriId k = tri_key(&t->id, how);
        uint32_t h = hash_bytes(&k, sizeof k);
        int best = -1, least = 0x7FFFFFFF;
        for (int j = heads[h % HEADS]; j >= 0; j = tri_b[j].next) {
            if (tri_b[j].h != h || tri_b[j].link >= 0) continue;
            TriId q = tri_key(&tri_b[j].id, how);
            if (memcmp(&q, &k, sizeof k)) continue;
            int off = 0;
            if (how == 1)
                for (int c = 0; c < 9; c++) {
                    int d = abs(t->id.v[c / 3][c % 3] - tri_b[j].id.v[c / 3][c % 3]);
                    if (d > off) off = d;
                }
            if (off > MORPH || off >= least) continue;
            best = j;
            least = off;
            if (!off) break;
        }
        if (best >= 0) { t->link = best; tri_b[best].link = i; }
    }
}

/* Once for each picture shown (and again if more of the next one comes). */
static void link_pictures(void) {
    const Frame *a = &shown[0], *b = &rec;
    if (linked_serial == a->serial && linked_n == b->n) return;
    linked_serial = a->serial;
    linked_n = b->n;
    if (a->n > cap_a) { cap_a = a->n * 3 / 2; tri_a = realloc(tri_a, (size_t)cap_a * sizeof *tri_a); }
    if (b->n > cap_b) { cap_b = b->n * 3 / 2; tri_b = realloc(tri_b, (size_t)cap_b * sizeof *tri_b); }
    if (a->n > cap_links) { cap_links = a->n * 3 / 2; links = realloc(links, (size_t)cap_links * sizeof *links); }
    tris_read(a, tri_a);
    tris_read(b, tri_b);
    for (int how = 0; how < 3; how++) tris_match(a->n, b->n, how);
    for (int i = 0; i < a->n; i++) {
        Link *l = &links[i];
        l->tri = !tri_a[i].ok ? -2 : tri_a[i].link;   /* -2: not known; -1: gone in the next */
        l->morph = l->shade = 0;
        l->first = -1;
        if (l->tri < 0) continue;
        const RPrim *p = &a->ops[i].p, *q = &b->ops[l->tri].p;
        int flash = 0;
        for (int k = 0; k < 3; k++) {
            const int16_t *va = tri_a[i].id.v[k], *vb = tri_b[l->tri].id.v[k];
            if (memcmp(va, vb, sizeof tri_a[i].id.v[k])) l->morph = 1;
            int dr = abs(p->v[k].r - q->v[k].r), dg = abs(p->v[k].g - q->v[k].g), db = abs(p->v[k].b - q->v[k].b);
            if (dr | dg | db) l->shade = 1;
            if (dr > BIG_STEP || dg > BIG_STEP || db > BIG_STEP) flash = 1;   /* (a light switched: at once, as it is) */
        }
        if (flash) l->shade = 0;
        if (!l->morph) continue;
        for (int k = 0; k < 3; k++) {             /* the way, in the view it was drawn from */
            const GtePose *ps = gte_pose(p->v[k].part);
            const GteView *vw = ps ? gte_view(ps->view) : NULL;
            DMat ls;
            if (!vw) { l->morph = 0; break; }
            local_ls(ps, vw, &ls);
            double d[3];
            for (int j = 0; j < 3; j++) d[j] = tri_b[l->tri].id.v[k][j] - tri_a[i].id.v[k][j];
            for (int j = 0; j < 3; j++) l->dv[k][j] = (float)(ls.r[j * 3] * d[0] + ls.r[j * 3 + 1] * d[1] + ls.r[j * 3 + 2] * d[2]);
        }
    }
    nnews = nheld_next = 0;
    int after = -1;
    for (int j = 0; j < b->n; j++) {
        const RPrim *p = &b->ops[j].p;
        if (tri_b[j].link >= 0) { after = tri_b[j].link; continue; }
        if (!tri_b[j].ok || p->semi || !p->zt) continue;
        if (p->hd) {
            int h = 0;
            while (h < nheld_next && held_next[h] != p->hd) h++;
            if (h == nheld_next) { if (h == 1024) continue; held_next[nheld_next++] = p->hd; }
        }
        if (nnews == cap_news) { cap_news = cap_news ? cap_news * 2 : 512; news = realloc(news, (size_t)cap_news * sizeof *news); }
        news[nnews].at = after;
        news[nnews++].op = j;
    }
    int first = 0;                                /* (before any known one: after the first 3D one) */
    while (first < a->n && !(a->ops[first].kind == SO_PRIM && a->ops[first].p.kind == RP_TRI &&
                               (in_view_space(&a->ops[first].p) || (a->ops[first].p.v[0].z > 0 && a->ops[first].p.v[1].z > 0 && a->ops[first].p.v[2].z > 0)))) first++;
    if (first == a->n) nnews = 0;
    for (int k = nnews - 1; k >= 0; k--) {        /* (backwards: each list ends up in the order drawn) */
        int at = news[k].at >= 0 ? news[k].at : first;
        news[k].next = links[at].first;
        links[at].first = k;
    }
}

/* ------------------------------------------------------------ fades */

/* A see-through tile across the picture (a fade: over all of it; the cinema
 * bars: 24 lines at the top and the bottom): its op, how it blends, where
 * it is in the picture, its shade. */
typedef struct { int at, abr, x, y, w, h, rgb[3]; } Cover;
#define COVERS 8

static int is_cover(const SmoothOp *o) {
    const RPrim *p = &o->p;
    if (o->kind != SO_PRIM || p->kind != RP_RECT || !p->semi || p->textured || p->abr == 0 || p->sqx1 > p->sqx0) return 0;
    /* (abr 0, half and half, has no shade that shows nothing) */
    return p->dx2 - p->dx1 + 1 >= disp_w && p->dy2 - p->dy1 + 1 >= disp_h * 9 / 10 && p->v[0].x <= p->dx1 && p->v[0].x + p->w > p->dx2;
}
static int same_place(const Cover *a, const Cover *b) {
    return a->abr == b->abr && a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h;
}
static int covers_in(const Frame *f, Cover *c) {
    int n = 0;
    for (int i = 0; i < f->n && n < COVERS; i++) {
        if (!is_cover(&f->ops[i]) || in_view_space(&f->ops[i].p)) continue;
        const RPrim *p = &f->ops[i].p;
        c[n++] = (Cover){i, p->abr, (int)p->v[0].x - p->dx1, (int)p->v[0].y - p->dy1, p->w, p->h, {p->v[0].r, p->v[0].g, p->v[0].b}};
    }
    return n;
}
static int small_step(const int *a, const int *b) {
    int any = 0;
    for (int i = 0; i < 3; i++) {
        if (abs(a[i] - b[i]) > BIG_STEP) return 0;
        any |= a[i] != b[i];
    }
    return any;
}

/* What the fades are f of the way to the next picture: for the shown one's
 * tiles their shades now; and tiles only the next one has (a fade's first
 * step), to be put in before op `at`. */
static struct { Cover c[COVERS]; int n; struct { int at; SmoothOp o; } add[COVERS]; int nadd; } fades;
static int fades_at(double f) {
    static const int none[3];
    Cover next[COVERS];
    int moved = 0, used[COVERS] = {0};
    fades.nadd = 0;
    fades.n = covers_in(&shown[0], fades.c);
    if (f <= 0 || !rec.cam) return 0;
    int nn = covers_in(&rec, next);
    for (int i = 0; i < fades.n; i++) {
        Cover *c = &fades.c[i];
        const int *to = none;                     /* gone in the next: the last step of a fade in */
        for (int k = 0; k < nn; k++)
            if (!used[k] && same_place(&next[k], c)) { used[k] = 1; to = next[k].rgb; break; }
        if (!small_step(c->rgb, to)) continue;
        for (int j = 0; j < 3; j++) c->rgb[j] += (int)lround((to[j] - c->rgb[j]) * f);
        moved++;
    }
    for (int k = 0; k < nn; k++) {
        if (used[k] || !small_step(none, next[k].rgb)) continue;
        SmoothOp o = rec.ops[next[k].at];
        o.p.v[0].x += (float)(disp_x - o.p.dx1);  /* (it was made for the other buffer) */
        o.p.v[0].y += (float)(disp_y - o.p.dy1);
        o.p.dx2 += disp_x - o.p.dx1; o.p.dx1 = disp_x;
        o.p.dy2 += disp_y - o.p.dy1; o.p.dy1 = disp_y;
        o.p.v[0].r = (int)lround(next[k].rgb[0] * f);
        o.p.v[0].g = (int)lround(next[k].rgb[1] * f);
        o.p.v[0].b = (int)lround(next[k].rgb[2] * f);
        int after = rec.n - 1 - next[k].at;       /* what's drawn over it, there as here */
        fades.add[fades.nadd].at = after < shown[0].n ? shown[0].n - after : shown[0].n;
        fades.add[fades.nadd++].o = o;
        moved++;
    }
    return moved;
}

/* Made from the screen itself (the death's swirl: the picture before, grown
 * and laid over this one): that's been drawn over since, so it can't be
 * drawn again. A small piece of the screen (water, glass) is let be. */
static int feeds_back(const Frame *f) {
    for (int i = 0; i < f->n; i++) {
        const RPrim *p = &f->ops[i].p;
        if (f->ops[i].kind != SO_PRIM || !p->textured || p->depth != 2 || p->kind == RP_LINE || in_view_space(p)) continue;
        if (p->tx >= disp_x + disp_w || p->tx + 256 <= disp_x || p->ty >= 480) continue;
        float x0 = p->v[0].x, y0 = p->v[0].y, x1 = x0, y1 = y0;
        if (p->kind == RP_RECT) { x1 += (float)p->w; y1 += (float)p->h; }
        else for (int k = 1; k < 3; k++) {
            x0 = fminf(x0, p->v[k].x); x1 = fmaxf(x1, p->v[k].x);
            y0 = fminf(y0, p->v[k].y); y1 = fmaxf(y1, p->v[k].y);
        }
        if ((x1 - x0) * (y1 - y0) > 0.4f * (float)(disp_w * disp_h)) return 1;
    }
    return 0;
}

/* ------------------------------------------------------------ redrawing */

static SmoothOp *out;
static int nout, capout;

static SmoothOp *emit(void) {
    if (nout == capout) {
        capout = capout ? capout * 2 : 8192;
        out = realloc(out, (size_t)capout * sizeof *out);
    }
    return &out[nout++];
}

#define NEAR 16.0

typedef struct { double p[3]; RVtx v; } CV;     /* a corner: in the camera now, and as drawn */

static CV cv_lerp(const CV *a, const CV *b, double t) {
    CV c;
    for (int i = 0; i < 3; i++) c.p[i] = a->p[i] + (b->p[i] - a->p[i]) * t;
    c.v = a->v;
    c.v.r = (int)lround(a->v.r + (b->v.r - a->v.r) * t);
    c.v.g = (int)lround(a->v.g + (b->v.g - a->v.g) * t);
    c.v.b = (int)lround(a->v.b + (b->v.b - a->v.b) * t);
    c.v.u = (int)lround(a->v.u + (b->v.u - a->v.u) * t);
    c.v.v = (int)lround(a->v.v + (b->v.v - a->v.v) * t);
    return c;
}

static void put_tri(const RPrim *src, const CV *c, const float *pj) {
    SmoothOp *o = emit();
    o->kind = SO_PRIM;
    o->p = *src;
    for (int i = 0; i < 3; i++) {
        double z = c[i].p[2], k = pj[2] / z;
        o->p.v[i] = c[i].v;
        o->p.v[i].x = (float)(pj[0] + pj[3] * k * c[i].p[0]);
        o->p.v[i].y = (float)(pj[1] + k * c[i].p[1]);
        o->p.v[i].z = (float)z;
    }
}

/* A triangle by its corners in the view now, cut at the near plane. */
static void put_cut(const RPrim *p, const CV *c, const float *pj) {
    int behind = 0;
    for (int k = 0; k < 3; k++) behind += c[k].p[2] < NEAR;
    if (behind == 3) return;
    if (!behind) { put_tri(p, c, pj); return; }
    CV poly[4];                                   /* the part in front: one or two triangles */
    int np = 0;
    for (int k = 0; k < 3; k++) {
        const CV *s = &c[k], *e = &c[(k + 1) % 3];
        int sin_ = s->p[2] >= NEAR, ein = e->p[2] >= NEAR;
        if (sin_) poly[np++] = *s;
        if (sin_ != ein) poly[np++] = cv_lerp(s, e, (NEAR - s->p[2]) / (e->p[2] - s->p[2]));
    }
    if (np >= 3) put_tri(p, poly, pj);
    if (np == 4) { CV t[3] = {poly[0], poly[2], poly[3]}; put_tri(p, t, pj); }
}

/* Is it turned the other way than as drawn? The game draws a side turned
 * away from the camera in neither picture; on the way it mustn't be. */
static double side_of(const double a[3], const double b[3], const double c[3]) {   /* which side the camera sees (the sign) */
    return a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0]);
}
static int turned(const RPrim *p, const CV *c, const float *pj) {
    double x[3], y[3];
    if (in_view_space(p)) {
        double v[3][3];
        for (int k = 0; k < 3; k++) to_view(&p->v[k], pj, v[k]);
        return side_of(c[0].p, c[1].p, c[2].p) * side_of(v[0], v[1], v[2]) < 0;
    }
    for (int k = 0; k < 3; k++) {
        if (c[k].p[2] < NEAR) return 0;
        x[k] = pj[3] * c[k].p[0] / c[k].p[2];
        y[k] = c[k].p[1] / c[k].p[2];
    }
    double now = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    double then = ((double)p->v[1].x - p->v[0].x) * ((double)p->v[2].y - p->v[0].y) - ((double)p->v[2].x - p->v[0].x) * ((double)p->v[1].y - p->v[0].y);
    return now * then < 0;
}

/* Would the GTE flag a corner here (nearer than half the projection's
 * distance; off its screen of 2048 by 2048)? The game leaves a model's
 * triangle out then: an arm that goes past the camera is gone in the next
 * picture, and on its way there it mustn't fill the screen first. Only
 * enemies' (gpu_an_enemys): a room's walls aren't left out any more, and
 * with this one taller than the screen vanished as the camera turned. */
static int off_limits(const double p[3], double h) {
    return p[2] * 2 <= h || fabs(p[0]) * h >= 1024 * p[2] || fabs(p[1]) * h >= 1024 * p[2];
}
static int gone_by(const RPrim *p, const CV *c, const float *pj, double h) {
    const RVtx *v = p->v;
    int now = 0;
    if (!gpu_an_enemys(p->obj)) return 0;
    for (int k = 0; k < 3; k++) {
        double then[3] = {(v[k].x - pj[0]) / pj[3] * v[k].z / pj[2], (v[k].y - pj[1]) * v[k].z / pj[2], v[k].z};
        if (off_limits(then, pj[2])) return 0;    /* (one it draws all the same) */
        now |= off_limits(c[k].p, h);
    }
    return now;
}

/* The next picture's own triangle, as far as it has come (at: the shown
 * one's projection, where it's put in). */
static void put_coming(int op, double f, const float *at) {
    const RPrim *p = &rec.ops[op].p;
    const float *pj = &rec.proj[op * 4];
    const Way *w = NULL;
    CV c[3];
    for (int k = 0; k < 3; k++) {
        const Part *q = part_to_come(p->v[k].part, f);
        if (!q->moved) return;
        if (!w) w = q->w;
        to_view(&p->v[k], pj, c[k].p);
        along(&q->v, c[k].p);
        c[k].v = p->v[k];
    }
    const Cam *a = cam_of(w->va);
    float now[4] = {at[0], at[1], (float)((a && a->h > 0 ? a->h : at[2]) * w->zoom), at[3]};
    if (turned(p, c, at) || gone_by(p, c, pj, now[2])) return;
    int from = nout;
    put_cut(p, c, now);
    int dx = (int)lroundf(at[0] - pj[0]), dy = (int)lroundf(at[1] - pj[1]);   /* (it was made for the other buffer) */
    for (int i = from; i < nout; i++) {
        out[i].p.dx1 += dx; out[i].p.dx2 += dx;
        out[i].p.dy1 += dy; out[i].p.dy2 += dy;
    }
}

int smooth_build(double f, const SmoothOp **ops, int *n, int *x, int *y, int *w, int *h) {
    const Frame *a = &shown[0];
    static int test = -1;                         /* (tests: both, or RT_SMOOTH_ONLY=camera / motion) */
    static const char *only;
    if (test < 0) { test = getenv("RT_SMOOTH") != NULL || getenv("RT_SMOOTH_TEST") != NULL; only = getenv("RT_SMOOTH_ONLY"); }
    int cam = test ? !only || !strcmp(only, "camera") : g_smooth_camera;
    int motion = test ? !only || !strcmp(only, "motion") : g_smooth_motion;
    if (!a->n || !a->threed || a->tainted || a->fed || stale) {
        if (why) rt_log("smooth: not redrawn: %d ops, %d 3D, tainted %d, made from the screen %d", a->n, a->threed, a->tainted, a->fed);
        return 0;
    }
    int nfades = fades_at(motion ? f : 0);
    if (why && nfades) rt_log("smooth: f %.2f, %d fades (%d 3D), shade %d, %d new", f, nfades, a->threed, fades.n ? fades.c[0].rgb[0] : -1, fades.nadd);
    if (!a->cam) return 0;
    if (why && !rec.cam) rt_log("smooth: next camera not known yet");
    int known = f > 0 && rec.cam;
    if (known) {
        poses_read(&poses_shown, a, a->serial, shown[1].pose_to);
        poses_read(&poses_next, &rec, a->serial, a->pose_to);
    } else motion = 0;
    way_side = a->side; way_up = a->up;
    ways_start(cam ? f : 0, known);
    parts_now++;
    int linked = motion && !ways[0].cut;
    if (linked) link_pictures();
    nout = 0;
    int ncover = 0, nadded = 0;
    for (int i = 0; i < a->n; i++) {
        const SmoothOp *o = &a->ops[i];
        const RPrim *p = &o->p;
        while (nadded < fades.nadd && fades.add[nadded].at <= i) *emit() = fades.add[nadded++].o;
        if (ncover < fades.n && fades.c[ncover].at == i) {
            SmoothOp *e = emit();
            *e = *o;
            e->p.v[0].r = fades.c[ncover].rgb[0];
            e->p.v[0].g = fades.c[ncover].rgb[1];
            e->p.v[0].b = fades.c[ncover++].rgb[2];
            continue;
        }
        if (o->kind == SO_PRIM && p->kind == RP_MESH) {       /* a whole character: its bones on their way */
            const MeshInst *A = p->mesh, *B = NULL;
            if (motion && known) for (int j = 0; j < rec.n && !B; j++) if (rec.ops[j].kind == SO_PRIM && rec.ops[j].p.kind == RP_MESH && rec.ops[j].p.mesh->enemy == A->enemy && rec.ops[j].p.mesh->model == A->model) B = rec.ops[j].p.mesh;
            MeshInst *M = mesh_new();
            *M = *A;
            const Way *w = part_now(A->id0, f, known, motion)->w;
            for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) M->d[r * 3 + c] = w->D[r][c]; M->dt[r] = w->d[r]; }
            M->h = A->h * w->zoom;
            double gone = 0;
            if (B) for (int r = 0; r < 3; r++) gone += (B->w[0].t[r] - A->w[0].t[r]) * (B->w[0].t[r] - A->w[0].t[r]);
            if (B && gone < FAR_STEP * FAR_STEP) {
                for (int j = 0; j < A->nj; j++) {
                    double sz = fabs(A->w[j].r[0]) + fabs(A->w[j].r[1]) + fabs(A->w[j].r[2]), to = fabs(B->w[j].r[0]) + fabs(B->w[j].r[1]) + fabs(B->w[j].r[2]);
                    if (sz > 0.01 && to > 0.01) dm_between(&A->w[j], &B->w[j], f, &M->w[j]);
                }
                for (int r = 0; r < 12; r++) M->light[r / 3][r % 3] += (B->light[r / 3][r % 3] - A->light[r / 3][r % 3]) * (float)f;
            }
            SmoothOp *e = emit();
            *e = *o;
            e->p.mesh = M;
            continue;
        }
        if (o->kind != SO_PRIM || p->kind != RP_TRI || !(in_view_space(p) || (p->v[0].z > 0 && p->v[1].z > 0 && p->v[2].z > 0))) {
            *emit() = *o;
            continue;
        }
        const float *pj = &a->proj[i * 4];
        const Link *l = linked ? &links[i] : NULL;
        CV c[3];
        uint32_t any = p->v[0].part ? p->v[0].part : p->v[1].part ? p->v[1].part : p->v[2].part;
        const Way *w = any ? part_now(any, f, known, motion)->w : &ways[0];
        for (int k = 0; k < 3; k++) {
            double v[3];
            to_view(&p->v[k], pj, v);
            if (l && l->morph) for (int r = 0; r < 3; r++) v[r] += f * l->dv[k][r];
            uint32_t id = p->v[k].part ? p->v[k].part : any;
            const Part *q = motion && id ? part_now(id, f, known, motion) : NULL;
            if (q && q->moved) along(&q->v, v);
            for (int r = 0; r < 3; r++) c[k].p[r] = w->D[r][0] * v[0] + w->D[r][1] * v[1] + w->D[r][2] * v[2] + w->d[r];
            c[k].v = p->v[k];
            if (l && l->shade) {
                const RVtx *to = &rec.ops[l->tri].p.v[k];
                c[k].v.r += (int)lround((to->r - c[k].v.r) * f);
                c[k].v.g += (int)lround((to->g - c[k].v.g) * f);
                c[k].v.b += (int)lround((to->b - c[k].v.b) * f);
            }
        }
        float now[4] = {pj[0], pj[1], (float)(pj[2] * w->zoom), pj[3]};
        if (!l || l->tri != -1 || !(turned(p, c, pj) || gone_by(p, c, pj, now[2]))) put_cut(p, c, now);
        for (int k = l ? l->first : -1; k >= 0; k = news[k].next) put_coming(news[k].op, f, pj);
    }
    while (nadded < fades.nadd) *emit() = fades.add[nadded++].o;
    if (why) {
        int moved = 0, effects = 0, on = 0;
        for (int i = 0; i < PARTS; i++) {
            if (parts[i].stamp != parts_now) continue;
            const GtePose *q = gte_pose(parts[i].id);
            moved += parts[i].moved;
            if (q && q->coord < 0x80000000u) { effects++; on += parts[i].moved; }
        }
        rt_log("smooth: f %.2f, %d ways, %d parts moved, effects %d (%d moved), next picture %d ops", f, nways, moved, effects, on, rec.n);
    }
    if (why && linked) {
        int known = 0, same = 0, morph = 0, shade = 0, gone = 0;
        for (int i = 0; i < a->n; i++) { known += links[i].tri != -2; same += links[i].tri >= 0; morph += links[i].morph; shade += links[i].shade; gone += links[i].tri == -1; }
        rt_log("smooth: triangles: %d 3D, %d known, %d in both (%d reshaped, %d reshaded), %d gone, %d new", a->threed, known, same, morph, shade, gone, nnews);
    }
    *ops = out;
    *n = nout;
    *x = disp_x; *y = disp_y; *w = disp_w; *h = disp_h;
    return 1;
}

/* testing (headless): the shown picture with the camera turned more */
void smooth_test_extra(double yaw, double pitch) { g_extra_yaw = yaw; g_extra_pitch = pitch; }

void smooth_rotcheck(const double a[3][3], const double b[3][3], int dyaw, int dpitch) {
    char line[256];
    int n = snprintf(line, sizeof line, "rotcheck dyaw %d dpitch %d:", dyaw, dpitch);
    for (int sy = -1; sy <= 1; sy += 2)
        for (int sp = -1; sp <= 1; sp += 2)
            for (int order = 0; order < 2; order++) {
                double ry[3][3], rx[3][3], m[3][3], r[3][3];
                rot_y(sy * dyaw * (2 * M_PI / 4096), ry);
                rot_x(sp * dpitch * (2 * M_PI / 4096), rx);
                if (!order) { mul(rx, (double (*)[3])a, m); mul(m, ry, r); }
                else { mul(ry, (double (*)[3])a, m); mul(m, rx, r); }
                double e = 0;
                for (int i = 0; i < 9; i++) e += fabs(r[i / 3][i % 3] - b[i / 3][i % 3]);
                n += snprintf(line + n, sizeof line - (size_t)n, " %c%c%d %.4f", sy > 0 ? '+' : '-', sp > 0 ? '+' : '-', order, e);
            }
    rt_log("%s", line);
}

/* EXPERIMENT: an enemy drawn with a modern model. The game moves, aims and
 * hits the enemy as ever; where its own polygons would be drawn, a skinned
 * mesh is, on the poses its body parts were drawn with (gte_pose). */
#include "rt.h"
#include "render.h"
#include "swapmodel.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
extern uint32_t g_frame;
#define JOINTS 32
static Model models[64];
static const Model *model(int i) { return i < 64 ? &models[i] : cast_model(i - 64); }   /* (from 64 on: a BioRand character) */
static int tried;
unsigned char *stbi_load_from_memory(const unsigned char *b, int len, int *x, int *y, int *c, int req);
static uint8_t *slurp(const char *p, long *n) {
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); rewind(f);
    uint8_t *d = malloc((size_t)*n + 1); if (d && fread(d, 1, (size_t)*n, f) != (size_t)*n) { free(d); d = NULL; }
    fclose(f); return d;
}
static void load(void) {
    tried = 1;
    extern char g_mods_dir[1024]; static char dflt[1100]; const char *dir = NULL;
    if (!dir) { if (!g_mods_dir[0]) return; snprintf(dflt, sizeof dflt, "%s/../swap", g_mods_dir); dir = dflt; }
    for (int t = 0; t < 64; t++) {
        char p[1200]; long n; snprintf(p, sizeof p, "%s/ENEM%02d.rsm", dir, t);
        uint8_t *d = slurp(p, &n); if (!d) continue;
        Model *m = &models[t]; uint32_t nl = 0; size_t at = 16, tot = 0;
        if (n > 16 && !memcmp(d, "RSM3", 4)) { memcpy(&m->nv, d + 4, 4); memcpy(&nl, d + 8, 4); memcpy(&m->nm, d + 12, 4); }
        if (!nl || nl > LODS || m->nm > MESH_JOINTS) { rt_log("swap: %s: not as expected", p); free(d); continue; }
        memcpy(m->nf, d + at, nl * 4); at += nl * 4; for (uint32_t i = 0; i < nl; i++) tot += (size_t)m->nf[i] * 12;
        if (at + m->nm * sizeof(MJointF) + (size_t)m->nv * sizeof(SVtx) + tot != (size_t)n) { rt_log("swap: %s: not as expected", p); free(d); continue; }
        for (uint32_t j = 0; j < m->nm; j++) memcpy(&m->mj[j], d + at + j * sizeof(MJointF), sizeof(MJointF));
        at += m->nm * sizeof(MJointF);
        m->v = (SVtx *)malloc(m->nv * sizeof(SVtx)); memcpy(m->v, d + at, m->nv * sizeof(SVtx)); at += m->nv * sizeof(SVtx);
        uint8_t *mark = malloc(m->nv);
        for (uint32_t i = 0; i < nl; i++) {
            m->f[i] = malloc((size_t)m->nf[i] * 12); memcpy(m->f[i], d + at, (size_t)m->nf[i] * 12); at += (size_t)m->nf[i] * 12;
            memset(mark, 0, m->nv); for (uint32_t k = 0; k < m->nf[i] * 3; k++) mark[m->f[i][k]] = 1;
            m->used[i] = malloc(m->nv * 4); for (uint32_t k = 0; k < m->nv; k++) if (mark[k]) m->used[i][m->nu[i]++] = k;
        }
        free(mark); free(d); m->nlod = (int)nl;
        snprintf(p, sizeof p, "%s/ENEM%02d.png", dir, t);
        d = slurp(p, &n); int c; if (d) m->img.px = (uint32_t *)stbi_load_from_memory(d, (int)n, &m->img.w, &m->img.h, &c, 4); free(d);
        m->ok = m->img.px != NULL; m->coat = m->mj[m->nm - 1].stride != 0;
        rt_log("swap: enemy type %d drawn as %s (%u triangles, texture %dx%d)", t, p, m->nf[0], m->img.w, m->img.h);
    }
}
typedef struct { uint32_t pic; double ata[4][4], atb[4][3]; int n; float light[4][3]; int lit; double wx, wz, phase, go; uint32_t frame; int skin; double grip[3]; int held; } Seen;
static Seen seen[64];
static void solve(Seen *s) {
    if (s->n < 20) { s->n = 0; memset(s->ata, 0, sizeof s->ata); memset(s->atb, 0, sizeof s->atb); return; }
    double a[4][7];
    for (int i = 0; i < 4; i++) { for (int j = 0; j < 4; j++) a[i][j] = s->ata[i][j]; for (int j = 0; j < 3; j++) a[i][4 + j] = s->atb[i][j]; if (i) a[i][i] += 0.04 * s->n; }
    for (int i = 0; i < 4; i++) { double d = a[i][i]; if (fabs(d) < 1e-9) d = 1e-9; for (int j = 0; j < 7; j++) a[i][j] /= d; for (int k = 0; k < 4; k++) if (k != i) { double q = a[k][i]; for (int j = 0; j < 7; j++) a[k][j] -= q * a[i][j]; } }
    for (int i = 0; i < 4; i++) for (int c = 0; c < 3; c++) s->light[i][c] = s->lit ? s->light[i][c] * 0.6f + (float)a[i][4 + c] * 0.4f : (float)a[i][4 + c];
    s->lit = 1; s->n = 0; memset(s->ata, 0, sizeof s->ata); memset(s->atb, 0, sizeof s->atb);
}
static void sample(Seen *s, const RPrim *p, double h, double ws, double cx, double cy) {
    double v[3][3];
    for (int i = 0; i < 3; i++) { double z = p->v[i].z; if (!(z > 1)) return; v[i][0] = (p->v[i].x - cx) * z / (h * ws); v[i][1] = (p->v[i].y - cy) * z / h; v[i][2] = z; }
    double a[3], b[3]; for (int i = 0; i < 3; i++) { a[i] = v[1][i] - v[0][i]; b[i] = v[2][i] - v[0][i]; }
    double n[4] = {1, a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]}, l = sqrt(n[1]*n[1]+n[2]*n[2]+n[3]*n[3]);
    if (l < 1e-6) return;
    if (n[1]*v[0][0]+n[2]*v[0][1]+n[3]*v[0][2] > 0) l = -l;
    for (int i = 1; i < 4; i++) n[i] /= l;
    double c[3] = {(p->v[0].r+p->v[1].r+p->v[2].r)/3.0, (p->v[0].g+p->v[1].g+p->v[2].g)/3.0, (p->v[0].b+p->v[1].b+p->v[2].b)/3.0};
    for (int i = 0; i < 4; i++) { for (int j = 0; j < 4; j++) s->ata[i][j] += n[i]*n[j]; for (int j = 0; j < 3; j++) s->atb[i][j] += n[i]*c[j]; }
    s->n++;
}

static uint32_t picture = 1;
/* A soldier's rifle stays the game's own, in the hand of whoever's in his place. It's part of his right forearm (joint 9), known by where
 * it is in his texture; his wrist is at GRIP seen from the elbow. */
enum { GUN_JOINT = 9 };
static const double GRIP[3] = {0, 470, 0};
static int is_gun(const RPrim *p, uint32_t e) {
    if (!p->textured || p->tx != 640) return 0;
    for (int i = 0; i < 3; i++) if (p->v[i].v < 214 || p->v[i].u < 18 || p->v[i].u > 52) return 0;
    const GtePose *q = gte_pose(p->v[0].part); uint32_t b = MEM_R32(e + 0x16C); return q && q->coord == b + GUN_JOINT * 0x50u;
}
static void gun_prim(const RPrim *p, const Seen *s, const GteView *v, double h, double ws, double cx, double cy, RPrim *out) {
    double d[3]; for (int i = 0; i < 3; i++) d[i] = v->ws.r[3*i]*s->grip[0] + v->ws.r[3*i+1]*s->grip[1] + v->ws.r[3*i+2]*s->grip[2];
    *out = *p; for (int i = 0; i < 3; i++) if (p->v[i].z < 200 || p->v[i].z + d[2] < 200) return;
    for (int i = 0; i < 3; i++) { double z = p->v[i].z, x = (p->v[i].x - cx) * z / (h * ws) + d[0], y = (p->v[i].y - cy) * z / h + d[1]; z += d[2]; out->v[i].x = (float)(x * h * ws / z + cx); out->v[i].y = (float)(y * h / z + cy); out->v[i].z = (float)z; }
}
void swap_new_picture(void) { picture++; }
MeshInst *mesh_new(void) { static MeshInst ring[512]; static int at; at = (at + 1) % 512; return &ring[at]; }
const HdImg *mesh_image(const RPrim *p) { return &model(p->mesh->model)->img; }

/* 0: not one of a swapped enemy's triangles; 1: one that isn't to be drawn; 2: the first of this picture: the model is drawn */
int swap_prim(const RPrim *p, int off_x, int off_y, RPrim *out) {
    if (render_scale() <= 1) return 0;             /* (the PS1's own resolution: the game's own model) */
    if (!tried) { load(); cast_look(); }
    if (p->kind != RP_TRI || p->semi || (p->textured && (!p->depth || p->ty != 256))) return 0;
    uint32_t E = MEM_R32(0x800AB510u), nE = MEM_R32(0x800AF530u);
    if (MEM_R32(0x8006C118) != 6 || nE > 64) return 0;
    if (p->obj < E || p->obj >= E + nE * 0x8C4u) {      /* a piece of a swapped enemy's drawn as a thing of its own (Mr. X's coat): by its skin */
        if (p->textured) for (uint32_t i = 0; i < nE; i++) if (seen[i].skin == (p->tx & ~127) + 1 && g_frame - seen[i].frame < 8 && (p->obj || MEM_R8(E + i * 0x8C4u + 0x315u) == 13 || MEM_R8(E + i * 0x8C4u + 0x315u) == 14)) return 1;   /* (the Licker's tongue: not known whose) */
        return 0;
    }
    uint32_t k = (p->obj - E) / 0x8C4u, e = E + k * 0x8C4u, type = MEM_R8(e + 0x315u);
    if (type >= 64) return 0;
    int who = (int)type;
    { int c = cast_for((int)type, k, e); if (c >= 0) who = 64 + c; else if (!models[type].ok) return 0; }   /* (BioRand's before the swap folder's) */
    const Model *m = model(who); Seen *s = &seen[k];
    if (!p->textured) return m->coat;
    double h, ofx, ofy; gte_projection(&h, &ofx, &ofy);
    double ws = g_widescreen ? 0.75 : 1.0;
    if (type == 30 && who >= 64 && is_gun(p, e)) {
        const GtePose *q = gte_pose(p->v[0].part); const GteView *gv = q ? gte_view(q->view) : NULL;
        if (!gv || !s->held) return 0;
        gun_prim(p, s, gv, h, ws, off_x + ofx, off_y + ofy, out); return 3;
    }
    if (s->pic == picture) { sample(s, p, h, ws, off_x + ofx, off_y + ofy); return 1; }
    uint32_t id = p->v[0].part; const GtePose *po = gte_pose(id);
    const GteView *view = po ? gte_view(po->view) : NULL;
    if (!view) return 1;
    s->pic = picture;
    solve(s);
    /* the poses its parts were worked out with for this picture: each part's nearest to this one, others' among them or not */
    uint32_t base = MEM_R32(e + 0x16C), ids[JOINTS] = {0}; int off[JOINTS]; DMat W[JOINTS];
    for (int j = 0; j < JOINTS; j++) off[j] = 1 << 30;
    for (int q = -400; q <= 400; q++) {
        const GtePose *x = gte_pose(id + (uint32_t)q);
        if (!x || x->root != po->root || x->coord < base) continue;
        uint32_t j = (x->coord - base) / 0x50u;
        int away = (q < 0 ? -q : q) + (x->frame != po->frame ? 1000 : 0);
        if (j < JOINTS && away < off[j]) { off[j] = away; ids[j] = x->id; W[j] = x->w; }
    }
    for (int j = 0; j < JOINTS; j++) if (!ids[j]) { ids[j] = ids[0] ? ids[0] : id; W[j] = ids[0] ? W[0] : po->w; }
    s->frame = g_frame; s->skin = m->coat ? (p->tx & ~127) + 1 : 0;
    double dx = W[0].t[0] - s->wx, dz = W[0].t[2] - s->wz, d = sqrt(dx*dx + dz*dz); if (d > 400) d = 0;
    s->wx = W[0].t[0]; s->wz = W[0].t[2]; s->go = s->go * 0.85 + (d > 40 ? 40 : d) * 0.15; s->phase = fmod(s->phase + d * 6.283185 / 1500, 6.283185);
    double amp = fmin(s->go / 18, 1);
    MeshInst *in = mesh_new(); memset(in, 0, sizeof *in);
    DMat *X = in->w; int own = who >= 64 && cast_pose(k, who - 64, m, X);
    for (uint32_t j = 0; j < m->nm && !own; j++) {
        const MJoint *q = &m->mj[j]; int up = q->par;
        if (q->src >= 0) X[j] = W[q->src];
        else {
            double side = q->stride & 1 ? 0 : 3.141593, a = q->stride > 4 || !q->stride ? 0 : q->stride <= 2 ? 0.21 * sin(s->phase + side) : -0.28 * fmax(0, sin(s->phase + side + 1.2)), c = cos(a * amp), t = sin(a * amp);
            X[j] = X[up];
            for (int i = 0; i < 3; i++) { double x = X[up].r[3*i], y = X[up].r[3*i+1]; X[j].r[3*i] = x*c - y*t; X[j].r[3*i+1] = x*t + y*c; }
        }
        if (up >= 0) for (int i = 0; i < 3; i++) X[j].t[i] = X[up].t[i] + X[up].r[3*i]*q->off[0] + X[up].r[3*i+1]*q->off[1] + X[up].r[3*i+2]*q->off[2];
    }
    if (type == 30 && who >= 64) {               /* from where his hand is to where this one's is */
        int hand = -1; for (uint32_t j = 1; j < m->nm; j++) if (m->mj[j].src == GUN_JOINT) hand = (int)j;
        s->held = hand > 0 && ids[GUN_JOINT] != ids[0]; for (int i = 0; i < 3 && s->held; i++) { const DMat *w = &W[GUN_JOINT]; s->grip[i] = X[hand].t[i] - (w->t[i] + w->r[3*i]*GRIP[0] + w->r[3*i+1]*GRIP[1] + w->r[3*i+2]*GRIP[2]); if (fabs(s->grip[i]) > 900) s->held = 0; }
    }
    in->model = who; in->nj = (int)m->nm; in->enemy = e; in->id0 = ids[0]; in->view = po->view; in->v = view->ws;
    in->d[0] = in->d[4] = in->d[8] = 1; in->h = h; in->ws = ws; in->cx = off_x + ofx; in->cy = off_y + ofy;
    if (s->lit) memcpy(in->light, s->light, sizeof in->light); else in->light[0][0] = in->light[0][1] = in->light[0][2] = 64;
    *out = *p; memset(out->v, 0, sizeof out->v);
    out->kind = RP_MESH; out->gouraud = 1; out->semi = 0; out->raw = 0; out->zt = 2; out->hd = &m->img; out->own_hd = 1; out->mesh = in;
    sample(s, p, h, ws, off_x + ofx, off_y + ofy);
    return 2;
}

void mesh_ready(MeshDraw *d, const RPrim *p) {
    const MeshInst *in = p->mesh; const Model *m = model(in->model);
    float L[MESH_JOINTS][12]; double root = 0;
    for (int j = 0; j < in->nj; j++) for (int i = 0; i < 3; i++) {
        double a[3];                              /* the turn, then the view: row i */
        for (int c = 0; c < 3; c++) a[c] = in->d[3*i]*in->v.r[c] + in->d[3*i+1]*in->v.r[3+c] + in->d[3*i+2]*in->v.r[6+c];
        double t = in->d[3*i]*in->v.t[0] + in->d[3*i+1]*in->v.t[1] + in->d[3*i+2]*in->v.t[2] + in->dt[i];
        for (int c = 0; c < 3; c++) L[j][4*i+c] = (float)(a[0]*in->w[j].r[c] + a[1]*in->w[j].r[3+c] + a[2]*in->w[j].r[6+c]);
        L[j][4*i+3] = (float)(a[0]*in->w[j].t[0] + a[1]*in->w[j].t[1] + a[2]*in->w[j].t[2] + t);
        if (j == 1 && i == 2) root = L[j][11];
    }
    int l = root > 0 && 2000 * in->h / root < 100 ? m->nlod - 1 : 0;   /* (its height in PS1 pixels) */
    d->in = in; d->f = m->f[l]; d->n = m->nf[l]; d->cut = 0;
    if (d->cv < m->nv) { d->cv = m->nv; d->v = realloc(d->v, d->cv * sizeof *d->v); }
    if (d->cn < d->n) { d->cn = d->n; d->ord = realloc(d->ord, d->cn * 4); }
    d->cx = in->cx + p->v[0].x; d->cy = in->cy + p->v[0].y;
    float zn = 1e9f, zf = -1e9f, h = (float)in->h, hw = (float)(in->h * in->ws);
    for (uint32_t u = 0; u < m->nu[l]; u++) {
        uint32_t i = m->used[l][u]; const SVtx *a = &m->v[i]; MeshV *o = &d->v[i];
        float q[3] = {0, 0, 0}, n[3] = {0, 0, 0};
        for (int b = 0; b < 4 && a->w[b] > 0.001f; b++) { const float *t = L[a->j[b]], w = a->w[b], *s = a->p[b], *r = a->n[b];
            for (int c = 0; c < 3; c++) { const float *x = t + 4*c; q[c] += w*(x[0]*s[0]+x[1]*s[1]+x[2]*s[2]+x[3]); n[c] += w*(x[0]*r[0]+x[1]*r[1]+x[2]*r[2]); } }
        float z = sqrtf(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]) + 1e-9f; if (n[0]*q[0]+n[1]*q[1]+n[2]*q[2] > 0) z = -z;
        for (int c = 0; c < 3; c++) n[c] /= z;
        float col[3]; for (int c = 0; c < 3; c++) { float x = in->light[0][c]+in->light[1][c]*n[0]+in->light[2][c]*n[1]+in->light[3][c]*n[2]; col[c] = x < 0 ? 0 : x > 255 ? 255 : x; }
        o->vx = q[0]; o->vy = q[1]; o->z = q[2]; o->r = col[0]; o->g = col[1]; o->b = col[2];
        if (q[2] >= (float)GTE_NEAR_Z) { o->x = q[0]*hw/q[2] + (float)d->cx; o->y = q[1]*h/q[2] + (float)d->cy; } else d->cut = 1;
        if (q[2] < zn) zn = q[2]; if (q[2] > zf) zf = q[2];
    }
    enum { BINS = 2048 }; uint32_t head[BINS + 1]; memset(head, 0, sizeof head);   /* far to near, as the game draws: the depth test forgives a little for a model's own parts */
    float kb = (BINS - 1) / (zf - zn + 1) / 3;
#define BIN(k) ((uint32_t)((3*zf - d->v[d->f[3*(k)]].z - d->v[d->f[3*(k)+1]].z - d->v[d->f[3*(k)+2]].z) * kb))
    for (uint32_t k = 0; k < d->n; k++) head[BIN(k) + 1]++;
    for (int i = 0; i < BINS; i++) head[i + 1] += head[i];
    for (uint32_t k = 0; k < d->n; k++) d->ord[head[BIN(k)]++] = k;
}

int mesh_tris(const MeshDraw *d, const RPrim *p, uint32_t i, RPrim out[2]) {
    const Model *m = model(d->in->model); const uint32_t *f = d->f + 3 * (size_t)d->ord[i];
    const MeshV *t[3] = {&d->v[f[0]], &d->v[f[1]], &d->v[f[2]]}; const float *uv[3] = {m->v[f[0]].uv, m->v[f[1]].uv, m->v[f[2]].uv};
    int in = 0; for (int c = 0; c < 3; c++) in += t[c]->z >= (float)GTE_NEAR_Z;
    if (!in) return 0;
    float W = (float)m->img.w, H = (float)m->img.h, u0 = fminf(uv[0][0], fminf(uv[1][0], uv[2][0]))*W, u1 = fmaxf(uv[0][0], fmaxf(uv[1][0], uv[2][0]))*W, v0 = fminf(uv[0][1], fminf(uv[1][1], uv[2][1]))*H, v1 = fmaxf(uv[0][1], fmaxf(uv[1][1], uv[2][1]))*H;
    float kx = fmaxf(u1-u0, 1)/255, ky = fmaxf(v1-v0, 1)/255;       /* (corners are whole steps: 255 of them over the triangle) */
    RPrim *o = &out[0]; *o = *p; o->kind = RP_TRI; o->mesh = NULL;
    o->hd_ox = u0; o->hd_oy = v0; o->hd_kx = kx; o->hd_ky = ky;
    if (in == 3) {
        float lo = fminf(t[0]->x, fminf(t[1]->x, t[2]->x)), hi = fmaxf(t[0]->x, fmaxf(t[1]->x, t[2]->x)), up = fminf(t[0]->y, fminf(t[1]->y, t[2]->y)), dn = fmaxf(t[0]->y, fmaxf(t[1]->y, t[2]->y));
        if (hi < p->dx1 || lo > p->dx2 + 1 || dn < p->dy1 || up > p->dy2 + 1) return 0;
        for (int c = 0; c < 3; c++) o->v[c] = (RVtx){t[c]->x, t[c]->y, (int)(t[c]->r+.5f), (int)(t[c]->g+.5f), (int)(t[c]->b+.5f), (int)((uv[c][0]*W-u0)/kx+.5f), (int)((uv[c][1]*H-v0)/ky+.5f), t[c]->z, 0};
        return 1;
    }
    RVtx q[4]; int n = 0; double h = d->in->h, ws = d->in->ws;
    for (int c = 0; c < 3; c++) {
        int e = (c + 1) % 3, ain = t[c]->z >= (float)GTE_NEAR_Z, bin = t[e]->z >= (float)GTE_NEAR_Z;
        for (int s = 0; s < 2; s++) {
            if (s ? ain == bin : !ain) continue;
            int a = s && !ain ? e : c, b = a == c ? e : c; double k = s ? (t[a]->z - GTE_NEAR_Z) / (t[a]->z - t[b]->z) : 0;
#define MIX(m) (t[a]->m + (t[b]->m - t[a]->m) * k)
            double z = s ? GTE_NEAR_Z : t[a]->z;
            q[n++] = (RVtx){(float)(MIX(vx)*h*ws/z + d->cx), (float)(MIX(vy)*h/z + d->cy), (int)(MIX(r)+.5), (int)(MIX(g)+.5), (int)(MIX(b)+.5),
                            (int)(((uv[a][0]+(uv[b][0]-uv[a][0])*k)*W-u0)/kx+.5), (int)(((uv[a][1]+(uv[b][1]-uv[a][1])*k)*H-v0)/ky+.5), (float)z, 0};
        }
    }
    if (n < 3) return 0;
    o->v[0] = q[0]; o->v[1] = q[1]; o->v[2] = q[2];
    if (n < 4) return 1;
    out[1] = *o; out[1].v[1] = q[2]; out[1].v[2] = q[3];
    return 2;
}

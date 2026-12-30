/* EXPERIMENT: characters from the player's own BioRand folder. BioRand keeps
 * people and enemies as RE2 files (PLD; EMD with a TIM beside it). They're
 * read where they are, fitted to Survivor's enemies by their joints, and
 * handed out by a seed. Nothing is copied, and nothing comes with RESPeCt.
 * File layouts: biohazard-utils, (c) 2022-2023 Ted John, MIT license. */
#include "rt.h"
#include "render.h"
#include "swapmodel.h"
#include "config.h"
#include "miniz.h"
#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>
/* what a file is: built like a person (each with its own numbering of the parts), or an animal */
enum { PERSON, ZOMBIE, GIANT, G1, HUNTER, CHIMERA, DOG, CROW, SNAKE, SPIDER, ROACH, MOTH, CLASSES };
/* Survivor's enemies, by the way they're built */
enum { T_ZOMBIE, T_MRX, T_SOLDIER, T_HUNTER, T_LICKER, T_IVY, T_BOSS, T_BOSS2, T_DOG, T_CROW, T_GATOR, T_SPIDER, T_ROACH, T_MOTH, TARGETS };
typedef struct { char *path, *tim, name[64], pack[48]; uint64_t hash; Model *m[TARGETS + 1]; uint32_t bad; int cls, tall, on, gone, nomv; struct Moves *mv; } Who;
static Who who[MAX_CAST]; static int nwho;
static int pool[TARGETS][MAX_CAST], npool[TARGETS];
static const char *pack_now = ""; static int nback;   /* (characters of a folder looked through before, found again) */
static int tried, nseen; static uint32_t casts;   /* (casts: goes up with every new hand-out) */
typedef struct { const uint8_t *d; uint32_t n; } Buf;
static int in(Buf b, uint32_t o, uint32_t n) { return o <= b.n && n <= b.n - o; }
static uint32_t u16(Buf b, uint32_t o) { return in(b, o, 2) ? (uint32_t)(b.d[o] | b.d[o+1] << 8) : 0; }
static int s16(Buf b, uint32_t o) { return (int16_t)u16(b, o); }
static uint32_t u32(Buf b, uint32_t o) { return in(b, o, 4) ? u16(b, o) | u16(b, o + 2) << 16 : 0; }
/* a pack still zipped: read where it is, one open at a time. A file in it goes by "<zip>\n<its number>". */
static mz_zip_archive zip; static FILE *zip_f; static char zip_p[1200];
static int zip_open(const char *p) {
    if (zip_f && !strcmp(zip_p, p)) return 1;
    if (zip_f) { mz_zip_reader_end(&zip); fclose(zip_f); zip_f = NULL; }
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    mz_zip_zero_struct(&zip); if (!mz_zip_reader_init_cfile(&zip, f, 0, 0)) { fclose(f); return 0; }
    zip_f = f; snprintf(zip_p, sizeof zip_p, "%s", p); return 1;
}
static uint8_t *slurp(const char *p, Buf *b) {
    const char *in_zip = strchr(p, '\n'); b->d = NULL; b->n = 0;
    if (in_zip) {
        char z[1200]; mz_zip_archive_file_stat st; mz_uint i = (mz_uint)strtoul(in_zip + 1, NULL, 10); snprintf(z, sizeof z, "%.*s", (int)(in_zip - p), p);
        if (!zip_open(z) || !mz_zip_reader_file_stat(&zip, i, &st) || st.m_uncomp_size <= 32 || st.m_uncomp_size >= 8 << 20) return NULL;
        uint8_t *d = malloc((size_t)st.m_uncomp_size); if (d && !mz_zip_reader_extract_to_mem(&zip, i, d, (size_t)st.m_uncomp_size, 0)) { free(d); d = NULL; }
        b->d = d; b->n = d ? (uint32_t)st.m_uncomp_size : 0; return d;
    }
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    uint8_t *d = n > 32 && n < 8 << 20 ? malloc((size_t)n) : NULL;
    if (d && fread(d, 1, (size_t)n, f) != (size_t)n) { free(d); d = NULL; }
    fclose(f); b->d = d; b->n = d ? (uint32_t)n : 0; return d;
}
static Buf chunk(Buf b, uint32_t i) {
    uint32_t o = u32(b, 0), n = u32(b, 4); Buf r = {NULL, 0};
    if (n > 32 || i >= n || !in(b, o, n * 4)) return r;
    uint32_t s = u32(b, o + 4*i), e = i + 1 < n ? u32(b, o + 4*i + 4) : o;
    if (s <= e && e <= b.n) { r.d = b.d + s; r.n = e - s; }
    return r;
}
#define PARTS 30
typedef struct { int n, par[PARTS]; double rel[PARTS][3], at[PARTS][3]; } Bones;
static int bones(Buf b, Bones *s) {
    uint32_t arm = u16(b, 0); s->n = (int)u16(b, 4);
    if (b.n < 60 || u16(b, 2) <= 8 || s->n < 8 || s->n > PARTS) return 0;
    for (int i = 0; i < s->n; i++) { s->par[i] = -1; for (int c = 0; c < 3; c++) s->rel[i][c] = s16(b, 8 + 6*(uint32_t)i + 2*(uint32_t)c); }
    for (int i = 0; i < s->n; i++) { uint32_t c = u16(b, arm + 4*(uint32_t)i), o = arm + u16(b, arm + 4*(uint32_t)i + 2); if (c > PARTS || !in(b, o, c)) return 0; for (uint32_t k = 0; k < c; k++) if (b.d[o+k] < s->n && b.d[o+k] > i) s->par[b.d[o+k]] = i; }
    for (int i = 0; i < s->n; i++) for (int c = 0; c < 3; c++) s->at[i][c] = s->rel[i][c] + (s->par[i] >= 0 ? s->at[s->par[i]][c] : 0);
    return 1;
}
/* waist, chest, head, jaw, then right and left: thigh, shin, foot, upper arm, forearm, hand */
enum { WAIST, CHEST, HEAD, JAW, THIGH, SHIN = THIGH + 2, FOOT = SHIN + 2, UPPER = FOOT + 2, FORE = UPPER + 2, HAND = FORE + 2, ROLES = HAND + 2 };
static const int8_t part_of[CHIMERA + 1][ROLES] = {
    [PERSON] = {1, 0, 8, -1, 2, 5, 3, 6, 4, 7, 9, 12, 10, 13, 11, 14}, [ZOMBIE] = {1, 0, 8, -1, 2, 5, 3, 6, 4, 7, 9, 12, 10, 13, 11, 14},
    [GIANT] = {7, 8, 9, -1, 1, 4, 2, 5, 3, 6, 10, 13, 11, 14, 12, 15}, [G1] = {1, 2, 3, -1, 10, 13, 11, 14, 12, 15, 4, 7, 5, 8, 6, 9},
    [HUNTER] = {0, 2, 8, 9, 14, 18, 15, 19, 16, 20, 11, 4, 12, 5, 13, 6}, [CHIMERA] = {0, 10, 11, -1, 2, 5, 3, 6, 4, 7, 14, 20, 15, 21, 16, 22} };
static const uint8_t parts_of[CLASSES] = {[PERSON] = 15, [ZOMBIE] = 15, [GIANT] = 16, [G1] = 16, [HUNTER] = 22, [CHIMERA] = 26};
/* the same on Survivor's, the joint it hangs from, and how high that is over the floor when it stands up straight */
static const struct { int8_t root, joint[ROLES]; int16_t up; } target[T_BOSS2 + 1] = {
    [T_ZOMBIE] = {1, {5, 1, 2, 2, 8, 9, 12, 13, 12, 13, 3, 4, 6, 7, 10, 11}, 1139}, [T_MRX] = {0, {1, 2, 3, 3, -1, -1, -1, -1, -1, -1, 4, 5, 6, 7, 6, 7}, 1198},
    [T_SOLDIER] = {1, {3, 1, 2, 2, 4, 6, 5, 7, 12, 13, 8, 10, 9, 11, 9, 11}, 1100}, [T_HUNTER] = {1, {1, 2, 6, 11, 3, 4, 8, 9, 13, 14, 5, 7, 10, 12, 15, 16}, 1143},
    [T_BOSS] = {15, {15, 1, 3, 22, 19, 16, 20, 17, 21, 18, 12, 4, 13, 5, 14, 6}, 1230},                      /* (it faces another way: see turn) */
    [T_BOSS2] = {5, {5, 1, 2, 3, 20, 17, 21, 18, 22, 19, 14, 6, 15, 7, 16, 8}, 1525},
    [T_LICKER] = {1, {1, 5, 13, 16, 3, 4, 6, 7, 11, 12, 9, 10, 14, 15, 17, 18}, 1224}, [T_IVY] = {1, {1, 2, 2, 2, 3, 4, 6, 7, 11, 12, 9, 10, 15, 16, 17, 18}, 1224} };
static int target_of(int type) {
    switch (type) {
    case 0: case 1: case 2: case 8: case 9: case 10: return T_ZOMBIE;
    case 22: case 23: return T_MRX;  case 30: return T_SOLDIER;  case 28: return T_HUNTER;  case 13: case 14: return T_LICKER;  case 19: case 20: return T_IVY;
    case 32: return T_BOSS;  case 33: return T_BOSS2;  case 11: return T_DOG;  case 12: return T_CROW;  case 18: return T_GATOR;  case 16: case 17: return T_SPIDER;  case 15: return T_ROACH;  case 26: return T_MOTH;
    }
    return -1;
}
/* who may play it: as it is, or with "anyone for anyone" */
static const uint16_t plays[TARGETS] = {[T_ZOMBIE] = 1<<PERSON | 1<<ZOMBIE, [T_MRX] = 1<<GIANT | 1<<G1, [T_SOLDIER] = 1<<PERSON, [T_HUNTER] = 1<<HUNTER, [T_LICKER] = 1<<HUNTER, [T_IVY] = 1<<CHIMERA, [T_BOSS] = 1<<GIANT | 1<<G1, [T_BOSS2] = 1<<GIANT | 1<<G1,
    [T_DOG] = 1<<DOG, [T_CROW] = 1<<CROW | 1<<MOTH, [T_GATOR] = 1<<SNAKE, [T_SPIDER] = 1<<SPIDER, [T_ROACH] = 1<<ROACH | 1<<SPIDER, [T_MOTH] = 1<<MOTH | 1<<CROW};
#define LIKE_PEOPLE (1<<PERSON | 1<<ZOMBIE | 1<<GIANT | 1<<G1 | 1<<HUNTER | 1<<CHIMERA)
/* the enemy's own skeleton, as it stands in the game's memory (its joints: 0x50 bytes each, the parent's at +0x4C) */
typedef struct { int n, par[32]; double at[32][3]; } Frame;
static void frame_of(uint32_t e, Frame *f) {
    uint32_t b = MEM_R32(e + 0x16C); f->n = 0;
    if (b < 0x80010000u || b >= 0x80800000u - 32 * 0x50) return;
    for (int j = 0; j < 32; j++) {
        uint32_t s = MEM_R32(b + (uint32_t)j * 0x50 + 0x4C); int p = -1;
        if (j) { if (s < b || (s - b) % 0x50 || (s - b) / 0x50 >= (uint32_t)j) break; p = (int)((s - b) / 0x50); }
        f->par[j] = p; f->n = j + 1;
        for (int c = 0; c < 3; c++) { int32_t t = (int32_t)MEM_R32(b + (uint32_t)j * 0x50 + 24 + 4 * (uint32_t)c); f->at[j][c] = j < 2 ? 0 : (abs(t) < 20000 ? t : 0) + f->at[p][c]; }
    }
}
static int parse(Buf b, Bones *s, Buf *mesh, Buf *tex) {
    uint32_t n = u32(b, 4);
    if (n == 4) { *mesh = chunk(b, 2); *tex = chunk(b, 3); return bones(chunk(b, 1), s); }
    if (n != 8) return 0;
    *mesh = chunk(b, 7); tex->d = NULL; tex->n = 0;
    for (uint32_t k = 2; k <= 6; k += 2) if (chunk(b, k).n > 8) return bones(chunk(b, k), s);
    return 0;
}
/* who the player has switched off (the Mods page): biorand_off.txt next to the exe, a name or "pack: <zip>" a line */
#define MAX_PACKS 64
static char packs[MAX_PACKS][48]; static int pack_on[MAX_PACKS], npacks; static char *listed[MAX_CAST + MAX_PACKS]; static int nlisted;
static void off_path(char *p, size_t n) { extern char g_mods_dir[1024]; if (g_mods_dir[0]) snprintf(p, n, "%s/../biorand_off.txt", g_mods_dir); else snprintf(p, n, "biorand_off.txt"); }
static void read_off(void) {
    char p[1200], l[200]; static int once; if (once) return;
    once = 1; off_path(p, sizeof p); FILE *f = fopen(p, "r");
    while (f && nlisted < MAX_CAST + MAX_PACKS && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (l[0] && l[0] != '#') listed[nlisted++] = strdup(l); }
    if (f) fclose(f);
}
static int is_listed(const char *name) { for (int i = 0; i < nlisted; i++) if (!strcmp(listed[i], name)) return 1; return 0; }
static int pack_is_on(const char *name) { for (int i = 0; i < npacks; i++) if (!strcmp(packs[i], name)) return pack_on[i]; return 1; }
static int bad_who(const Who *w, const char *why) { rt_log("biorand: %s: %s", w->name, why); return 0; }
/* which of the enemy's joints each part turns with (-1: none of them) and the size; 0: they can't be matched */
static double fit(const Who *w, const Bones *s, const Frame *f, int tg, double up, int *to) {
    int n = s->n;
    if (tg <= T_BOSS2) {
        if (w->cls > CHIMERA || n != parts_of[w->cls] || f->n < 8) return 0;
        for (int i = 0; i < n; i++) to[i] = i ? to[s->par[i] >= 0 ? s->par[i] : 0] : target[tg].joint[WAIST];   /* (the odd ones: with what they hang from) */
        int role[PARTS]; for (int i = 0; i < n; i++) role[i] = -1;
        for (int r = 0; r < ROLES; r++) if (part_of[w->cls][r] >= 0) role[part_of[w->cls][r]] = r;
        for (int i = 0; i < n; i++) { if (role[i] >= 0) to[i] = target[tg].joint[role[i]]; else if (i) to[i] = to[s->par[i] >= 0 ? s->par[i] : 0]; if (to[i] >= f->n) return 0; }
        return up < 300 ? 0 : target[tg].up / up;
    }
    if (f->n < 8) return 0;
    if (w->cls == DOG && n == 10) { for (int i = 0; i < n; i++) to[i] = 1; to[1] = 5; return 0.35; }   /* RE1's sharks */
    static const int8_t snake[22] = {1, 3, 7, 13, 19, 9, 9, 15, 8, 14, 20, 2, 4, 10, 16, 16, 5, 11, 17, 6, 12, 18}, crow[13] = {1, 2, 9, 3, 10, 12, 4, 11, 13, 5, 5, 7, 8};
    const int8_t *m = w->cls == SNAKE && n == 22 && f->n == 21 ? snake : w->cls == CROW && n == 13 && f->n == 14 ? crow : NULL;
    double lo[2][3], hi[2][3], S, a = 0, b = 0;      /* their boxes: joints of one, joints of the other */
    for (int c = 0; c < 3; c++) {
        lo[0][c] = hi[0][c] = s->at[0][c]; lo[1][c] = hi[1][c] = f->at[1][c];
        for (int i = 0; i < n; i++) { lo[0][c] = fmin(lo[0][c], s->at[i][c]); hi[0][c] = fmax(hi[0][c], s->at[i][c]); }
        for (int j = 1; j < f->n; j++) { lo[1][c] = fmin(lo[1][c], f->at[j][c]); hi[1][c] = fmax(hi[1][c], f->at[j][c]); }
        a += (hi[0][c] - lo[0][c]) * (hi[0][c] - lo[0][c]); b += (hi[1][c] - lo[1][c]) * (hi[1][c] - lo[1][c]);
    }
    S = a > 1 ? sqrt(b / a) : 0; if (S < 0.02 || S > 20) return 0;
    for (int i = 0; i < n; i++) {
        int from = i && s->par[i] >= 0 ? to[s->par[i]] : 1; to[i] = from; double best = 1e18;
        if (m) { to[i] = m[i]; continue; }
        if (i) for (int j = 1; j < f->n; j++) {             /* the nearest of those that hang from its parent's */
            int k = j; while (k > from) k = f->par[k]; if (k != from) continue;
            double d = 0; for (int c = 0; c < 3; c++) { double u = (s->at[i][c] - s->at[0][c]) * S - (f->at[j][c] - f->at[1][c]); d += u * u; }
            if (d < best) { best = d; to[i] = j; }
        }
    }
    return S;
}
static int build(Who *w, int type, const Frame *fr, Model **res) {
    Buf f, t, mesh, tex; Bones s; int ok = 0, tg = target_of(type); uint8_t *fd = slurp(w->path, &f), *td = NULL;
    Model *m = calloc(1, sizeof *m); if (!fd || !m) { free(fd); free(m); return bad_who(w, "can't be read"); }
    if (!parse(f, &s, &mesh, &tex)) { bad_who(w, "not a build I know"); goto out; }
    if (!tex.d && w->tim) { td = slurp(w->tim, &t); tex = t; }
    {   /* the picture: 256 colours, a palette for every 128 texels across */
        uint32_t cl = 8, cn = u32(tex, 8), cw = u16(tex, 16), ch = u16(tex, 18), o = cl + cn, W = u16(tex, o + 8) * 2, H = u16(tex, o + 10);
        if (u32(tex, 0) != 0x10 || (u32(tex, 4) & 15) != 9 || cw != 256 || !ch || !in(tex, 20, cw * ch * 2) || !in(tex, o, 12) || !W || W > 1024 || !H || H > 512 || !in(tex, o + 12, W * H)) { bad_who(w, "its texture isn't as expected"); goto out; }
        m->img.w = (int)W; m->img.h = (int)H; m->img.px = malloc((size_t)W * H * 4);
        for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W; x++) {
            uint32_t p = x / 128 < ch ? x / 128 : ch - 1, c = u16(tex, 20 + 2 * (p * 256 + tex.d[o + 12 + y*W + x]));
            m->img.px[y*W + x] = c ? 0xFF000000u | (c >> 10 & 31) * 255 / 31 << 16 | (c >> 5 & 31) * 255 / 31 << 8 | (c & 31) * 255 / 31 : 0;
        }
        /* black is "see-through" in these files. Where it's a speck (an eye, between the hair) it was only meant to be black. */
        uint32_t *px = m->img.px, *st = malloc((size_t)W * H * 4), n = W * H;
        for (uint32_t i = 0; st && i < n; i++) if (!px[i]) {
            uint32_t a = 0, z = 0; st[z++] = i; px[i] = 1;                          /* (1: looked at) */
            while (a < z) { uint32_t q = st[a++], x = q % W; if (x % 128 && !px[q-1]) { px[q-1] = 1; st[z++] = q-1; } if (x % 128 < 127 && x + 1 < W && !px[q+1]) { px[q+1] = 1; st[z++] = q+1; } if (q >= W && !px[q-W]) { px[q-W] = 1; st[z++] = q-W; } if (q + W < n && !px[q+W]) { px[q+W] = 1; st[z++] = q+W; } }
            if (z <= 80) for (a = 0; a < z; a++) px[st[a]] = 0xFF000000u;
        }
        for (uint32_t i = 0; i < n; i++) if (px[i] == 1) px[i] = 0;
        free(st);
    }
    {
        uint32_t np = u32(mesh, 8) / 2, tris = 0; if (np > (uint32_t)s.n) np = (uint32_t)s.n;
        double sole = -1e9; int to[PARTS];
        for (uint32_t i = 0; i < np; i++) {
            uint32_t q = 12 + 56 * i, vo = 12 + u32(mesh, q), vn = u32(mesh, q + 4), T = u32(mesh, q + 20), Q = u32(mesh, q + 48);
            if (vn > 4096 || T > 4096 || Q > 4096 || !in(mesh, vo, vn * 8) || !in(mesh, 12 + u32(mesh, q + 8), u32(mesh, q + 12) * 8) || !in(mesh, 12 + u32(mesh, q + 16), T * 12) || !in(mesh, 12 + u32(mesh, q + 24), T * 12)
                || !in(mesh, 12 + u32(mesh, q + 44), Q * 16) || !in(mesh, 12 + u32(mesh, q + 52), Q * 16)) { bad_who(w, "its shape isn't as expected"); goto out; }
            tris += T + 2 * Q;
            if (w->cls <= CHIMERA && s.n == parts_of[w->cls] && ((int)i == part_of[w->cls][FOOT] || (int)i == part_of[w->cls][FOOT+1])) for (uint32_t k = 0; k < vn; k++) sole = fmax(sole, s.at[i][1] + s16(mesh, vo + 8*k + 2));
        }
        double S = tris ? fit(w, &s, fr, tg, sole - s.at[0][1], to) : 0; if (S <= 0) { bad_who(w, "can't be matched to this enemy"); goto out; }
        int turn = tg == T_BOSS || tg == T_BOSS2;                          /* (its left is +x, not +z) */
        /* one joint a part, on the character's own bones; what it turns with is the enemy's */
        m->nm = (uint32_t)s.n + 1; m->mj[0] = (MJoint){tg <= T_BOSS2 ? target[tg].root : 1, -1, {0, 0, 0}, 0, 0};
        for (int i = 0; i < s.n; i++) {
            MJoint *q = &m->mj[i+1]; q->src = to[i]; q->par = i && s.par[i] >= 0 ? s.par[i] + 1 : 0; q->stride = 0;
            for (int c = 0; c < 3; c++) q->off[c] = i ? (float)((!turn || c == 1 ? s.rel[i][c] : c ? -s.rel[i][0] : s.rel[i][2]) * S) : 0;
            if (to[i] < 0) { q->stride = 5; for (int r = THIGH; r < FOOT; r++) if (part_of[w->cls][r] == i) q->stride = r < SHIN ? 1 + (r - THIGH) : 3 + (r - SHIN); }   /* (Mr. X has no legs, his coat's in the way: they get a stride of their own) */
        }
        m->coat = tg == T_MRX || tg == T_LICKER || tg == T_IVY; m->size = S; m->mj[1].turn = turn;   /* (pieces drawn apart: his coat, the tongue, her vines) */
        m->v = calloc(tris * 3, sizeof(SVtx)); m->f[0] = malloc(tris * 12); m->used[0] = malloc(tris * 12);
        for (uint32_t i = 0; i < np; i++) for (int quad = 0; quad < 2; quad++) {
            uint32_t q = 12 + 56 * i, vo = 12 + u32(mesh, q), vn = u32(mesh, q + 4), no = 12 + u32(mesh, q + 8), nn = u32(mesh, q + 12), z = q + (quad ? 28 : 0);
            uint32_t po = 12 + u32(mesh, z + 16), pn = u32(mesh, z + 20), tx = 12 + u32(mesh, z + 24), sz = quad ? 16 : 12;
            for (uint32_t k = 0; k < pn; k++) for (int h = 0; h < 1 + quad; h++) {
                static const uint8_t half[2][3] = {{0, 1, 2}, {1, 3, 2}}; uint32_t pg = u16(mesh, tx + sz*k + 6) & 15, base = m->nv, good = 1; int uu[3], vv[3];
                for (int c = 0; c < 3; c++) {
                    uint32_t e = half[h][c], ni = u16(mesh, po + sz*k + 4*e), vi = u16(mesh, po + sz*k + 4*e + 2), uv = tx + sz*k + 4*e; if (vi >= vn) { good = 0; break; }
                    SVtx *v = &m->v[base + (uint32_t)c]; v->j[0] = (uint8_t)(i + 1); v->w[0] = 1; uu[c] = (int)pg * 128 + mesh.d[uv]; vv[c] = mesh.d[uv + 1];
                    v->uv[0] = (float)((uu[c] + 0.5) / m->img.w); v->uv[1] = (float)((vv[c] + 0.5) / m->img.h);
                    for (int x = 0; x < 3; x++) { v->p[0][x] = (float)(s16(mesh, vo + 8*vi + 2*(uint32_t)x) * S); v->n[0][x] = ni < nn ? s16(mesh, no + 8*ni + 2*(uint32_t)x) / 4096.0f : 0; }
                    if (turn) { float a = v->p[0][0], b = v->n[0][0]; v->p[0][0] = v->p[0][2]; v->p[0][2] = -a; v->n[0][0] = v->n[0][2]; v->n[0][2] = -b; }
                }
                if (!good) continue;
                int seen = 0;                                   /* all see-through (a coat that's been painted out): left out */
                for (int a = 0; a <= 6 && !seen; a++) for (int b = 0; a + b <= 6 && !seen; b++) { int c = 6 - a - b, x = (a*uu[0] + b*uu[1] + c*uu[2]) / 6, y = (a*vv[0] + b*vv[1] + c*vv[2]) / 6; if (x >= m->img.w || y >= m->img.h || m->img.px[y * m->img.w + x]) seen = 1; }
                if (!seen) continue;
                for (int c = 0; c < 3; c++) { m->f[0][base + (uint32_t)c] = m->used[0][base + (uint32_t)c] = base + (uint32_t)c; } m->nv += 3; m->nf[0]++;
            }
        }
        m->nu[0] = m->nv; m->nlod = 1; m->ok = 1; ok = 1;
    }
out:
    free(fd); free(td);
    if (ok) *res = m; else { free(m->img.px); free(m); }
    return ok;
}
static uint64_t mix(uint64_t x) { x += 0x9E3779B97F4A7C15ull; x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull; x = (x ^ x >> 27) * 0x94D049BB133111EBull; return x ^ x >> 31; }
static int ends(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); return a >= b && !strcasecmp(s + a - b, e); }
/* by its number in RE2: the packs' people and monsters stand in the places of RE2's own */
static int class_of(const char *file) {
    if (ends(file, ".pld")) return PERSON;
    if (!ends(file, ".emd") || strncasecmp(file, "EM0", 3) || strlen(file) < 9) return -1;
    char x[3] = {file[3], file[4], 0}, *e; long n = strtol(x, &e, 16); if (*e || e == x) return -1;
    if (n >= 0x10 && n <= 0x1F) return ZOMBIE;
    switch (n) { case 0x20: return DOG; case 0x21: return CROW; case 0x22: case 0x24: return HUNTER; case 0x23: return SNAKE; case 0x25: case 0x26: return SPIDER; case 0x29: return ROACH; case 0x2A: case 0x2B: return GIANT; case 0x2E: case 0x39: return CHIMERA; case 0x30: return G1; case 0x3A: return MOTH; }
    return -1;
}
static int wanted(const char *file) { return nwho < MAX_CAST && class_of(file) >= 0; }
/* one file (p; an EMD's picture t) from the folder dir */
static void add_one(const char *dir, const char *file, const char *p, const char *t) {
    int emd = ends(file, ".emd"); if (emd && !t[0]) return;
    Buf b, me, te, tb = {NULL, 0}; Bones s; uint8_t *d = slurp(p, &b), *td = t[0] ? slurp(t, &tb) : NULL; double top = 0;
    int ok = d && parse(b, &s, &me, &te);
    if (ok) {
        uint64_t h = 14695981039346656037ull; if (!te.d) te = tb;
        for (uint32_t i = 0; i < me.n; i++) h = (h ^ me.d[i]) * 1099511628211ull;
        for (uint32_t i = 0; i < te.n; i++) h = (h ^ te.d[i]) * 1099511628211ull;
        for (int i = 0; i < nwho; i++) if (who[i].hash == h) { ok = 0; if (who[i].gone) { who[i].gone = 0; nback++; free(who[i].path); free(who[i].tim); who[i].path = strdup(p); who[i].tim = t[0] ? strdup(t) : NULL; memset(who[i].pack, 0, sizeof who[i].pack); snprintf(who[i].pack, sizeof who[i].pack, "%s", pack_now); } }   /* the same one again */
        int cls = class_of(file); if (cls <= CHIMERA && s.n != parts_of[cls]) { rt_log("biorand: %s: %s: %d parts, not %d: left out", dir, file, s.n, parts_of[cls]); ok = 0; }
        if (cls == PERSON) { uint32_t q = 12 + 56 * 8, vo = 12 + u32(me, q), vn = u32(me, q + 4); for (uint32_t k = 0; k < vn && k < 4096; k++) top = fmax(top, -(s.at[8][1] + s16(me, vo + 8*k + 2))); }
        if (ok) {
            Who *w = &who[nwho++]; const char *f = dir + strlen(dir); while (f > dir && f[-1] != '/' && f[-1] != '\\') f--;
            w->path = strdup(p); w->tim = t[0] ? strdup(t) : NULL; w->hash = h; snprintf(w->name, sizeof w->name, "%.40s%s%.8s", f, emd ? " " : "", emd ? file : ""); if (emd && strrchr(w->name, '.') > strrchr(w->name, ' ')) *strrchr(w->name, '.') = 0;
            snprintf(w->pack, sizeof w->pack, "%s", pack_now); w->cls = cls; w->tall = top > 3400; w->on = !is_listed(w->name);
        }
    }
    free(d); free(td);
}
static void add(const char *dir, const char *file) {
    if (!wanted(file)) return;
    char p[1200], t[1200] = ""; snprintf(p, sizeof p, "%s/%s", dir, file);
    if (ends(file, ".emd")) { DIR *d = opendir(dir); struct dirent *e; size_t n = strlen(file) - 4; while (d && (e = readdir(d))) if (!strncasecmp(e->d_name, file, n) && !strcasecmp(e->d_name + n, ".tim")) snprintf(t, sizeof t, "%s/%s", dir, e->d_name); if (d) closedir(d); }
    add_one(dir, file, p, t);
}
static void add_zip(const char *z) {
    const char *nm = z + strlen(z); while (nm > z && nm[-1] != '/' && nm[-1] != '\\') nm--;
    int was = nwho; if (!zip_open(z)) { rt_log("biorand: %s can't be read as a zip", nm); return; }
    mz_uint n = mz_zip_reader_get_num_files(&zip); pack_now = nm;
    for (mz_uint i = 0; i < n && nseen < 400000; i++) {
        char f[512], t[1200] = "", p[1200]; nseen++;
        if (mz_zip_reader_is_file_a_directory(&zip, i) || !mz_zip_reader_get_filename(&zip, i, f, sizeof f)) continue;
        char *b = f + strlen(f); while (b > f && b[-1] != '/' && b[-1] != '\\') b--;
        if (!wanted(b)) continue;
        if (ends(b, ".emd")) { char q[512]; mz_uint32 k; snprintf(q, sizeof q, "%.*s.tim", (int)strlen(f) - 4, f); if (!mz_zip_reader_locate_file_v2(&zip, q, NULL, 0, &k)) continue; snprintf(t, sizeof t, "%s\n%u", z, (unsigned)k); }
        snprintf(p, sizeof p, "%s\n%u", z, (unsigned)i);
        char file[64]; snprintf(file, sizeof file, "%s", b); if (b > f) b[-1] = 0; else snprintf(f, sizeof f, "%s", nm);
        add_one(f, file, p, t);
    }
    pack_now = "";
    rt_log("biorand: %s: %u files, %d characters not seen before", nm, (unsigned)n, nwho - was);
}
static void walk(const char *dir, int deep) {
    DIR *d = deep < 9 ? opendir(dir) : NULL; struct dirent *e; if (!d) return;
    while (nseen < 400000 && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        nseen++; char p[1100]; struct stat st;
        if ((size_t)snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= sizeof p) continue;
        if (ends(p, ".pld") || ends(p, ".emd")) add(dir, e->d_name);
        else if (ends(p, ".zip")) add_zip(p);
        else if (ends(p, ".7z") || ends(p, ".rar") || ends(p, ".gz")) rt_log("biorand: %s: only zips can be read as they are: unpack this one", e->d_name);
        else if (ends(p, ".wav") || ends(p, ".ogg") || ends(p, ".plw") || ends(p, ".png") || ends(p, ".tim")) continue;
        else if (!stat(p, &st) && S_ISDIR(st.st_mode)) walk(p, deep + 1);
    }
    closedir(d);
}
static int by_hash(const void *a, const void *b) { uint64_t x = who[*(const int *)a].hash, y = who[*(const int *)b].hash; return x < y ? -1 : x > y; }   /* (not by name or place: the same packs and seed are the same cast on any computer) */
static int people(const char *name) { return !strcasecmp(name, "biorand") || !strcasecmp(name, "datapacks") || !strcasecmp(name, "pld0") || !strcasecmp(name, "pld1") || !strcasecmp(name, "emd"); }
/* a folder that might hold them: whole, or only what's named like BioRand's */
static void place(const char *dir, int whole, const char *what) {
    static char tilde[8] = "~"; const char *h = getenv("HOME"), *u = getenv("USERPROFILE"); if (!h || !h[0]) h = u; if (!dir[0]) return;
    int was = nwho + nback, seen0 = nseen, found = 0;
    if (whole) { DIR *d = opendir(dir); if (d) { found = 1; closedir(d); } walk(dir, 0); }
    else { DIR *d = opendir(dir); struct dirent *e; char p[1200]; while (d && (e = readdir(d))) if (people(e->d_name)) { found = 1; snprintf(p, sizeof p, "%s/%s", dir, e->d_name); walk(p, 0); } if (d) closedir(d); }
    size_t hl = h ? strlen(h) : 0; int home = hl > 1 && !strncmp(dir, h, hl);
    rt_log("biorand: looked %s (%s%s): %s, %d files, %d characters", what, home ? tilde : "", home ? dir + hl : dir, found ? "there" : "no such folder", nseen - seen0, nwho + nback - was);
}
static char said[160]; static int cast_ready;
const char *cast_said(void) { return cast_ready == 1 ? (cast_ready = 2, said) : NULL; }
void cast_deal(void);
static void packs_list(void) {
    for (int i = 0; i < nwho; i++) {
        int k = 0; if (who[i].gone || !who[i].pack[0]) continue;
        while (k < npacks && strcmp(packs[k], who[i].pack)) k++;
        if (k == npacks && npacks < MAX_PACKS) { char l[64]; snprintf(packs[npacks], sizeof packs[0], "%s", who[i].pack); snprintf(l, sizeof l, "pack: %s", who[i].pack); pack_on[npacks++] = !is_listed(l); }
    }
}
void cast_look(void) {
    if (!g_cfg.biorand_on) return;
    extern char g_mods_dir[1024]; char p[1200], base[1100] = "."; const char *h;
    if (tried) return;
    struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
    tried = 1; read_off(); int again = nwho; nback = 0; for (int i = 0; i < nwho; i++) who[i].gone = 1;
    {
        if (g_mods_dir[0]) { snprintf(base, sizeof base, "%s", g_mods_dir); char *e = base + strlen(base); while (e > base && e[-1] != '/' && e[-1] != '\\') e--; if (e > base) e[-1] = 0; }
        if (g_cfg.biorand[0]) {
            h = getenv("HOME");
            if (g_cfg.biorand[0] == '~' && h) snprintf(p, sizeof p, "%s%s", h, g_cfg.biorand + 1); else snprintf(p, sizeof p, "%s", g_cfg.biorand);
            place(p, 1, "where resurv.ini says");
        }
        place(base, 0, "next to RESPeCt"); if (g_mods_dir[0]) place(g_mods_dir, 0, "in mods");
        if (nwho + nback == again && (h = getenv("APPDATA"))) { snprintf(p, sizeof p, "%s/biorand/datapacks", h); place(p, 1, "in BioRand's own folder"); }
        if (nwho + nback == again && (h = getenv("HOME"))) { snprintf(p, sizeof p, "%s/.config/biorand/datapacks", h); place(p, 1, "in BioRand's own folder"); }
    }
    cast_ready = 1;
    int now = 0; for (int i = 0; i < nwho; i++) now += !who[i].gone;
    packs_list(); clock_gettime(CLOCK_MONOTONIC, &b);
    rt_log("biorand: looking took %.1f s", (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9);
    if (!now) { snprintf(said, sizeof said, "BioRand: no characters found (resurv.log says where it looked)"); rt_log("biorand: no characters found"); cast_deal(); return; }
    snprintf(said, sizeof said, "BioRand: %d characters found", now);
    if (nwho >= MAX_CAST) rt_log("biorand: that's as many as there's room for");
    cast_deal();
}
static const char *const tname[TARGETS] = {"zombies", "Mr. X", "soldiers", "Hunters", "Lickers", "Ivy", "the last boss", "his second form", "dogs", "crows", "the alligator", "spiders", "cockroaches", "the moth"};
void cast_deal(void) {
    char l[400]; size_t n = 0; casts++;
    for (int g = 0; g < TARGETS; g++) {
        uint32_t ok = plays[g]; if (g_cfg.biorand_any && (ok & LIKE_PEOPLE)) ok = LIKE_PEOPLE;
        npool[g] = 0;
        for (int i = 0; i < nwho; i++) {
            Who *w = &who[i]; if (!w->on || w->gone || !pack_is_on(w->pack) || (w->cls == PERSON ? !g_cfg.biorand_people : w->cls == ZOMBIE ? !g_cfg.biorand_zombies : !g_cfg.biorand_monsters)) continue;
            int c = w->cls == PERSON && w->tall && !g_cfg.biorand_any ? GIANT : w->cls;              /* (Nemesis and Birkin come as people too) */
            if (ok >> c & 1) pool[g][npool[g]++] = i;
        }
        qsort(pool[g], (size_t)npool[g], sizeof(int), by_hash);
        for (int i = npool[g] - 1; i > 0; i--) { int j = (int)(mix((uint64_t)(uint32_t)g_cfg.biorand_seed * 977 + (uint64_t)g * 131 + (uint64_t)i) % (uint64_t)(i + 1)), t = pool[g][i]; pool[g][i] = pool[g][j]; pool[g][j] = t; }
        n += (size_t)snprintf(l + n, sizeof l - n, "%s%s %d", g ? ", " : "", tname[g], npool[g]);
    }
    rt_log("biorand: %d characters; for %s; seed %d", nwho, l, g_cfg.biorand_seed);
}
/* the k-th enemy of this room: who plays it (the same every time for a seed; no two alike in a room while there are enough) */
int cast_for(int type, uint32_t k, uint32_t e) {
    int g = target_of(type); if (g < 0 || !g_cfg.biorand_on) return -1;
    if (!tried) cast_look();
    if (!npool[g]) return -1;
    uint32_t room = MEM_R32(0x800B4BA0) * 32 + MEM_R32(0x800B3E20); static uint32_t told[64]; static struct { uint32_t room, casts; int type, who; } had[64];
    if (k < 64 && had[k].room == room && had[k].casts == casts && had[k].type == type) return had[k].who;
    Frame fr; frame_of(e, &fr); int slot = g == T_SPIDER && type == 17 ? TARGETS : g;   /* (the big spider: another size) */
    int r = -1;
    for (int go = 0; go < 6 && go < npool[g] && r < 0; go++) {                    /* (one that turns out unusable: the next) */
        int i = pool[g][(mix((uint64_t)(uint32_t)g_cfg.biorand_seed << 20 ^ room) + k + (uint64_t)go * 7) % (uint64_t)npool[g]]; Who *w = &who[i];
        if (!w->m[slot] && !(w->bad >> slot & 1) && !build(w, type, &fr, &w->m[slot])) w->bad |= 1u << slot;
        if (w->m[slot]) r = i * (TARGETS + 1) + slot;
        if (w->m[slot] && k < 64 && told[k] != room * 4000 + (uint32_t)i + 1) { told[k] = room * 4000 + (uint32_t)i + 1; rt_log("biorand: enemy %u (type %d) of stage %u room %u is %s (%u triangles)", k, type, room / 32, room % 32, w->name, w->m[slot]->nf[0]); }
    }
    if (k < 64) { had[k].room = room; had[k].casts = casts; had[k].type = type; had[k].who = r; }
    return r;
}
const Model *cast_model(int i) { return who[i / (TARGETS + 1)].m[i % (TARGETS + 1)]; }
static uint64_t g_frame_no(void) { extern uint32_t g_frame; return g_frame; }
#include "biomoves.inc"

/* ---- for the settings panel (biomenu.inc) */
int cast_count(void) { return nwho; }
/* the i-th: its name as shown, its switch and its kind (0 people, 1 zombies, 2 monsters); 0: not there now */
int cast_get(int i, char *name, size_t n, int **on, int *kind) {
    if (i < 0 || i >= nwho || who[i].gone) return 0;
    char b[64], tail[32] = ""; snprintf(b, sizeof b, "%s", who[i].name); char *sp = strrchr(b, ' ');
    if (sp && !strncasecmp(sp, " EM", 3)) { snprintf(tail, sizeof tail, " %.2s", strlen(sp) >= 6 ? sp + 4 : sp + 3); *sp = 0; }
    char *dot = strrchr(b, '.'), from[40] = ""; if (dot && dot > b && dot[-1] >= '0' && dot[-1] <= '9' && dot[1] >= '0' && dot[1] <= '9') { char *q = dot - 1; while (q > b && *q != '.') q--; if (*q == '.') dot = q; }   /* ("re1.5") */
    if (dot) { *dot = 0; char *v = strchr(dot + 1, '$'); if (v) *v = 0; for (char *q = dot + 1; *q; q++) *q = (char)toupper((unsigned char)*q); snprintf(from, sizeof from, " (%.24s%s%.10s)", dot + 1, v ? ", " : "", v ? v + 1 : ""); }
    for (char *q = b; *q; q++) { if (*q == '_') *q = ' '; if (q == b || q[-1] == ' ') *q = (char)toupper((unsigned char)*q); }
    snprintf(name, n, "%s%s%s", b, from, tail);
    *on = &who[i].on; *kind = who[i].cls == PERSON ? 0 : who[i].cls == ZOMBIE ? 1 : 2; return 1;
}
int cast_pack(int i, const char **name, int **on) { if (i < 0 || i >= npacks) return 0; int any = 0; for (int k = 0; k < nwho; k++) any |= !who[k].gone && !strcmp(who[k].pack, packs[i]); *name = packs[i]; *on = &pack_on[i]; return any ? 1 : -1; }
/* the panel is closed: what was changed there */
void cast_changed(int folder) {
    char p[1200]; read_off();
    if (nwho) {
        off_path(p, sizeof p); int any = 0; for (int i = 0; i < nwho; i++) any |= !who[i].on; for (int i = 0; i < npacks; i++) any |= !pack_on[i];
        FILE *f = any || nlisted ? fopen(p, "w") : NULL;
        if (f) { fputs("# BioRand characters switched off, from the Mods page of the settings.\n", f); for (int i = 0; i < npacks; i++) if (!pack_on[i]) fprintf(f, "pack: %s\n", packs[i]); for (int i = 0; i < nwho; i++) if (!who[i].on) fprintf(f, "%s\n", who[i].name); fclose(f); }
    }
    if (folder) tried = 0;
    if (!tried) cast_look(); else cast_deal();
}


/* The BioRand characters' own movements (part of biocast.c).
 *
 * Their files hold their animations too: a skeleton's turns for every frame
 * (EMR) and the clips made of them (EDD); people's walking and knife in the
 * PLW files beside them. The game goes on deciding what an enemy does: here
 * its animation's number says what that is (standing, walking, an attack...),
 * and the character does that in its own way. The pose is also written into
 * the enemy's joints, so that shots hit what is seen; it's taken out again
 * before the game works with them (port_cast_restore). */
enum { M_KEEP, M_IDLE, M_WALK, M_RUN, M_ATTACK, M_HURT, M_DIE, MOVES };
#define VARIANTS 3
typedef struct { float w, x, y, z; } Quat;
typedef struct { int n; float step; Quat *q; float *hip; } Clip;      /* q: n x parts, turns from the body's; step: how far it goes a frame */
struct Moves { Clip c[MOVES][VARIANTS]; int nv[MOVES], parts; };
/* where they are: the file's pair of animation chunks (0-2; people: 0 the PLD, 1 the PLW with their walk, 2 the knife's), the clip */
typedef struct { int8_t move, pair, clip; } Where;
static const Where where_person[] = {{M_IDLE, 1, 2}, {M_WALK, 1, 0}, {M_WALK, 1, 3}, {M_RUN, 1, 1}, {M_ATTACK, 2, 12}, {M_ATTACK, 2, 10}, {M_HURT, 0, 3}, {M_HURT, 0, 4}, {M_DIE, 0, 2}, {0, 0, -1}},
    where_zombie[] = {{M_IDLE, 1, 0}, {M_WALK, 0, 0}, {M_WALK, 0, 2}, {M_RUN, 0, 6}, {M_ATTACK, 1, 12}, {M_HURT, 1, 3}, {M_HURT, 1, 4}, {M_DIE, 1, 2}, {M_DIE, 1, 1}, {0, 0, -1}},
    where_giant[] = {{M_IDLE, 1, 0}, {M_WALK, 1, 1}, {M_ATTACK, 1, 6}, {M_ATTACK, 1, 7}, {M_ATTACK, 1, 16}, {M_HURT, 1, 4}, {M_HURT, 1, 5}, {M_DIE, 1, 10}, {0, 0, -1}},
    where_g1[] = {{M_IDLE, 0, 14}, {M_WALK, 0, 1}, {M_ATTACK, 0, 2}, {M_ATTACK, 0, 3}, {M_ATTACK, 0, 5}, {M_HURT, 0, 9}, {M_HURT, 0, 10}, {0, 0, -1}},
    where_hunter[] = {{M_IDLE, 0, 3}, {M_WALK, 0, 1}, {M_RUN, 0, 0}, {M_ATTACK, 0, 7}, {M_HURT, 0, 8}, {M_DIE, 0, 9}, {M_DIE, 0, 10}, {0, 0, -1}},
    where_chimera[] = {{M_IDLE, 0, 0}, {M_WALK, 0, 1}, {M_ATTACK, 0, 2}, {M_ATTACK, 0, 15}, {M_HURT, 0, 5}, {M_DIE, 0, 12}, {0, 0, -1}};
static const Where *const wheres[CHIMERA + 1] = {[PERSON] = where_person, [ZOMBIE] = where_zombie, [GIANT] = where_giant, [G1] = where_g1, [HUNTER] = where_hunter, [CHIMERA] = where_chimera};
/* what the enemy's animations are, by their numbers: i standing, w walking, a attacking, h hit, d dying or down, . its own (falls, leaps, getting up...) */
static const char *const does[T_BOSS2 + 1] = {
    [T_ZOMBIE]  = "iwwwwwhh..hh........a.w....aaaaaaa....wwww",
    [T_MRX]     = "iwahhahh.d.a....aa.haaa",
    [T_SOLDIER] = "iwi.....w..wi............",
    [T_HUNTER]  = "iwwdaaadahhdd.add",
    [T_LICKER]  = "iwawwaadddwawaaiiwaaaai",
    [T_IVY]     = "iwaahhdaaaa",
    [T_BOSS]    = "iwwaa.ahdaaa.aaaaaaa",
    [T_BOSS2]   = "iwwaa..hd.aa...........a" };

static Quat q_mul(Quat a, Quat b) { return (Quat){a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z, a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y, a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x, a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w}; }
static Quat q_axis(int ax, double a) { float s = (float)sin(a / 2); return (Quat){(float)cos(a / 2), ax == 0 ? s : 0, ax == 1 ? s : 0, ax == 2 ? s : 0}; }
static Quat q_mix(Quat a, Quat b, float t) {
    if (a.w*b.w + a.x*b.x + a.y*b.y + a.z*b.z < 0) { b.w = -b.w; b.x = -b.x; b.y = -b.y; b.z = -b.z; }
    Quat r = {a.w+(b.w-a.w)*t, a.x+(b.x-a.x)*t, a.y+(b.y-a.y)*t, a.z+(b.z-a.z)*t}; float l = sqrtf(r.w*r.w+r.x*r.x+r.y*r.y+r.z*r.z); if (l < 1e-6f) return b;
    r.w /= l; r.x /= l; r.y /= l; r.z /= l; return r;
}
static void q_mat(Quat q, double *r) {
    double w = q.w, x = q.x, y = q.y, z = q.z;
    r[0] = 1-2*(y*y+z*z); r[1] = 2*(x*y-z*w); r[2] = 2*(x*z+y*w); r[3] = 2*(x*y+z*w); r[4] = 1-2*(x*x+z*z); r[5] = 2*(y*z-x*w); r[6] = 2*(x*z-y*w); r[7] = 2*(y*z+x*w); r[8] = 1-2*(x*x+y*y);
}
static Quat mat_q(const double *r) {
    double t = r[0]+r[4]+r[8]; Quat q;
    if (t > 0) { double s = sqrt(t+1)*2; q = (Quat){(float)(s/4), (float)((r[7]-r[5])/s), (float)((r[2]-r[6])/s), (float)((r[3]-r[1])/s)}; }
    else if (r[0] > r[4] && r[0] > r[8]) { double s = sqrt(fmax(1+r[0]-r[4]-r[8], 1e-9))*2; q = (Quat){(float)((r[7]-r[5])/s), (float)(s/4), (float)((r[1]+r[3])/s), (float)((r[2]+r[6])/s)}; }
    else if (r[4] > r[8]) { double s = sqrt(fmax(1+r[4]-r[0]-r[8], 1e-9))*2; q = (Quat){(float)((r[2]-r[6])/s), (float)((r[1]+r[3])/s), (float)(s/4), (float)((r[5]+r[7])/s)}; }
    else { double s = sqrt(fmax(1+r[8]-r[0]-r[4], 1e-9))*2; q = (Quat){(float)((r[3]-r[1])/s), (float)((r[2]+r[6])/s), (float)((r[5]+r[7])/s), (float)(s/4)}; }
    return q;
}
static void m_mul(const double *a, const double *b, double *o) { double t[9]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) t[3*i+j] = a[3*i]*b[j] + a[3*i+1]*b[3+j] + a[3*i+2]*b[6+j]; memcpy(o, t, sizeof t); }

static int clip_read(Buf edd, Buf key, int which, const Bones *s, Clip *c) {
    uint32_t nclip = u16(edd, 2) / 4, cnt, at, ko = u16(key, 2), np = u16(key, 4), sz = u16(key, 6);
    if ((uint32_t)which >= nclip || !sz || np < (uint32_t)s->n || sz < 12 + ((uint32_t)s->n * 9 + 1) / 2) return 0;
    cnt = u16(edd, 4 * (uint32_t)which); at = u16(edd, 4 * (uint32_t)which + 2); if (!cnt || cnt > 400 || !in(edd, at, cnt * 4)) return 0;
    c->q = malloc(cnt * (size_t)s->n * sizeof(Quat)); c->hip = malloc(cnt * 3 * sizeof(float)); double go = 0; if (!c->q || !c->hip) return 0;
    for (uint32_t f = 0; f < cnt; f++) {
        uint32_t k = ko + (u32(edd, at + 4*f) & 0xFFF) * sz; if (!in(key, k, sz)) { free(c->q); free(c->hip); c->q = NULL; return 0; }
        for (uint32_t x = 0; x < 3; x++) c->hip[3*f+x] = (float)s16(key, k + 2*x);
        go += s16(key, k + 6); Quat *q = c->q + f * (uint32_t)s->n;
        for (int i = 0; i < s->n; i++) {
            Quat r = {1, 0, 0, 0};
            for (int x = 0; x < 3; x++) { uint32_t nb = (uint32_t)(i * 9 + x * 3), o = k + 12 + nb / 2, v = u16(key, o); r = q_mul(r, q_axis(x, ((nb & 1 ? v >> 4 : v) & 0xFFF) * 6.283185307179586 / 4096)); }
            q[i] = s->par[i] >= 0 ? q_mul(q[s->par[i]], r) : r;
        }
    }
    c->n = (int)cnt; c->step = (float)(fabs(go) / cnt / 16); return 1;
}
/* one of the weapon files beside a person's PLD */
static uint8_t *weapon(const Who *w, int id, Buf *b) {
    char p[1300], n[600]; const char *z = strchr(w->path, '\n');
    if (z) {
        char f[1200]; mz_uint32 k; snprintf(f, sizeof f, "%.*s", (int)(z - w->path), w->path);
        if (!zip_open(f) || !mz_zip_reader_get_filename(&zip, (mz_uint)strtoul(z + 1, NULL, 10), n, sizeof n) || strlen(n) < 8) return NULL;
        size_t l = strlen(n) - 4; snprintf(n + l, sizeof n - l, "W%02X.PLW", id); if (!mz_zip_reader_locate_file_v2(&zip, n, NULL, 0, &k)) return NULL;
        snprintf(p, sizeof p, "%s\n%u", f, (unsigned)k); return slurp(p, b);
    }
    for (int low = 0; low < 2; low++) { size_t l = strlen(w->path) - 4; snprintf(p, sizeof p, low ? "%.*sw%02x.plw" : "%.*sW%02X.PLW", (int)l, w->path, id); uint8_t *d = slurp(p, b); if (d) return d; }
    return NULL;
}
static int own_moves(const Who *w) { return w->cls <= CHIMERA; }
static struct Moves *moves_load(Who *w) {
    static const uint8_t walks[] = {0x01, 0x00, 0x03, 0x02, 0x09}; static int donor = -2;
    if (w->mv || w->nomv || !own_moves(w)) return w->mv;
    Buf f, wp[3] = {{NULL, 0}, {NULL, 0}, {NULL, 0}}, me, te; uint8_t *d = slurp(w->path, &f), *pd[3] = {NULL, NULL, NULL}; Bones s; struct Moves *m = calloc(1, sizeof *m); int any = 0;
    if (d && m && parse(f, &s, &me, &te) && s.n == parts_of[w->cls]) {
        if (w->cls == PERSON) {
            for (size_t i = 0; i < sizeof walks && !pd[1]; i++) pd[1] = weapon(w, walks[i], &wp[1]);
            pd[2] = weapon(w, 1, &wp[2]);
            if (!pd[1] || !pd[2]) {                             /* (a pack that leaves the usual ones out: someone else's) */
                if (donor == -2) { donor = -1; for (int i = 0; i < nwho && donor < 0; i++) if (who[i].cls == PERSON && !who[i].gone) { Buf t; uint8_t *x = weapon(&who[i], 1, &t); if (x) donor = i; free(x); } }
                if (donor >= 0) { if (!pd[2]) pd[2] = weapon(&who[donor], 1, &wp[2]); if (!pd[1]) pd[1] = weapon(&who[donor], 1, &wp[1]); }
            }
        }
        for (const Where *p = wheres[w->cls]; p->clip >= 0; p++) {
            Buf a, k; if (w->cls == PERSON) { Buf from = p->pair ? wp[p->pair] : f; if (!from.d) continue; a = chunk(from, 0); k = chunk(from, 1); } else { a = chunk(f, 1 + 2 * (uint32_t)p->pair); k = chunk(f, 2 + 2 * (uint32_t)p->pair); }
            if (m->nv[p->move] < VARIANTS && clip_read(a, k, p->clip, &s, &m->c[p->move][m->nv[p->move]])) { m->nv[p->move]++; any = 1; }
        }
        m->parts = s.n;
    }
    free(d); free(pd[1]); free(pd[2]);
    if (!any || !m->nv[M_IDLE] || !m->nv[M_WALK]) { rt_log("biorand: %s: no movements of its own to use: the enemy's", w->name); w->nomv = 1; free(m); return NULL; }
    return w->mv = m;
}

typedef struct {
    int up, cast, move, var, anim, on, n, still, joints; uint32_t e, room; float t, mix, go, lean; double x, z;
    Quat q[PARTS], from[PARTS]; double hip[3], fhip[3]; double pos[3], face[9]; uint8_t lost[PARTS];
    uint32_t had[32][8], put[32][8]; int wrote;            /* the enemy's own joints, and what stands there instead */
} Act;
static Act act[64];
static uint32_t acts_room;
void port_cast_restore(void) {
    for (int k = 0; k < 64; k++) if (act[k].wrote) {
        Act *a = &act[k]; a->wrote = 0; uint32_t b = MEM_R32(a->e + 0x16C); if (b < 0x80010000u || b >= 0x80800000u - 32*0x50 || MEM_R32(0x8006C118) != 6) continue;
        for (int j = 0; j < a->joints; j++) { int same = 1; for (uint32_t i = 0; i < 8; i++) same &= MEM_R32(b + (uint32_t)j*0x50 + 4 + 4*i) == a->put[j][i]; if (same) for (uint32_t i = 0; i < 8; i++) MEM_W32(b + (uint32_t)j*0x50 + 4 + 4*i, a->had[j][i]); }     /* (where they are in the world stays as drawn) */
    }
}
static void joint_get(const uint32_t *w, double *r, double *t) {
    for (int i = 0; i < 9; i++) r[i] = (int16_t)(w[i / 2] >> (i & 1 ? 16 : 0)) / 4096.0;
    for (int i = 0; i < 3; i++) t[i] = (int32_t)w[5 + i];
}
static void joint_put(uint32_t *w, const double *r, const double *t) {
    int16_t v[10] = {0}; for (int i = 0; i < 9; i++) v[i] = (int16_t)lrint(r[i] * 4096);
    v[9] = (int16_t)(w[4] >> 16); for (int i = 0; i < 5; i++) w[i] = (uint16_t)v[2*i] | (uint32_t)(uint16_t)v[2*i+1] << 16;
    for (int i = 0; i < 3; i++) w[5 + i] = (uint32_t)(int32_t)lrint(t[i]);
}
static const double turn_m[9] = {0, 0, 1, 0, 1, 0, -1, 0, 0};             /* the last boss's way round: x' = z, z' = -x */
double port_floor(uint32_t k); int port_wall(double x0, double z0, double x1, double z1);            /* encounters.c */
static void act_step(Act *a, uint32_t e, int type, uint32_t k) {
    int tg = target_of(type), c = tg >= 0 && tg <= T_BOSS2 ? cast_for(type, k, e) : -1; a->on = 0;
    if (c < 0) { a->cast = -1; return; }
    Who *w = &who[c / (TARGETS + 1)]; if (tg == T_SOLDIER && w->cls == PERSON) { a->cast = -1; return; }      /* (a soldier moves as people do, and holds the gun right) */
    const Model *m = cast_model(c); struct Moves *mv = moves_load(w); if (!mv || !m) { a->cast = -1; return; }
    Frame fr; frame_of(e, &fr); if (fr.n < 8) { a->cast = -1; return; }
    int turn = tg == T_BOSS || tg == T_BOSS2, n = mv->parts, fresh = a->cast != c; double S = m->size;
    /* where it is, which way it faces, how fast it goes */
    double x = (int32_t)MEM_R32(e + 0x198), y = (int32_t)MEM_R32(e + 0x19C), z = (int32_t)MEM_R32(e + 0x1A0), yaw = (int16_t)MEM_R16(e + 0x1C6) * 6.283185307179586 / 4096;
    double d = fresh ? 0 : hypot(x - a->x, z - a->z); if (d > 600) d = 0;
    a->go = fresh ? 0 : a->go * 0.7f + (float)d * 0.3f; a->x = x; a->z = z;
    /* what it does */
    int anim = (int16_t)MEM_R16(e + 0x85E), state = (int16_t)MEM_R16(e + 0x316), hp = (int16_t)MEM_R16(e + 0x31E), began = anim != a->anim; char what = anim >= 0 && anim < (int)strlen(does[tg]) ? does[tg][anim] : 'i'; a->anim = anim;
    int grab = (MEM_R32(e + 0x320) & 0x20000u) != 0, mo = what == '.' ? M_KEEP : what == 'a' ? M_ATTACK : what == 'h' ? M_HURT : what == 'd' ? M_DIE : M_IDLE;
    if (tg == T_LICKER) { if (mo != M_ATTACK && mo != M_DIE) mo = M_IDLE; if (grab) mo = M_ATTACK; }
    if (tg != T_ZOMBIE && tg != T_SOLDIER && (state == 3 || hp <= 0)) mo = M_DIE;
    if (mo == M_IDLE) { a->still = a->go < 3 ? a->still + 1 : 0; int going = a->still < 5 && a->go >= 3; if (going) mo = M_WALK; if (going && mv->nv[M_RUN] && a->go > mv->c[M_WALK][0].step * S * 1.45) mo = M_RUN; if (going && a->move == M_RUN && mv->nv[M_RUN] && a->go > mv->c[M_WALK][0].step * S * 1.2) mo = M_RUN; }
    if (mo == M_ATTACK && a->move == M_IDLE && !began && a->still < 0) mo = M_IDLE;                           /* (its blow is over, the game's still under way) */
    if (mo == M_KEEP && tg != T_ZOMBIE && tg != T_SOLDIER && !(tg == T_HUNTER && w->cls == HUNTER)) mo = M_IDLE;       /* (getting up as the enemy does bends the wrong things: just up) */
    if (!mv->nv[mo]) mo = mo == M_RUN ? M_WALK : mo == M_KEEP || mo == M_DIE ? M_KEEP : M_IDLE;
    /* the enemy's own pose, seen as this character's: for what it keeps and to go from one to the other */
    uint32_t b = MEM_R32(e + 0x16C); double gr[32][9], gt[32][3]; int gone[32]; Quat gq[PARTS]; double ghip[3], unturn[9], face[9];
    for (int i = 0; i < 9; i++) unturn[i] = turn_m[(i % 3) * 3 + i / 3];
    for (int j = 0; j < fr.n; j++) {
        uint32_t w[8]; for (uint32_t i = 0; i < 8; i++) w[i] = MEM_R32(b + (uint32_t)j*0x50 + 4 + 4*i);
        double r[9], t[3], s = 0; joint_get(w, r, t); for (int i = 0; i < 9; i++) s += fabs(r[i]);
        int p = fr.par[j]; gone[j] = s < 0.3 || (p >= 0 && gone[p]);
        if (p < 0) { memcpy(gr[j], r, sizeof r); memcpy(gt[j], t, sizeof t); }
        else { m_mul(gr[p], r, gr[j]); for (int i = 0; i < 3; i++) gt[j][i] = gt[p][i] + gr[p][3*i]*t[0] + gr[p][3*i+1]*t[1] + gr[p][3*i+2]*t[2]; }
    }
    for (int i = 0; i < n; i++) {
        int j = m->mj[i+1].src; double r[9]; a->lost[i] = j >= 0 && gone[j];
        if (j < 0) { gq[i] = (Quat){1, 0, 0, 0}; continue; }
        if (turn) { m_mul(unturn, gr[j], r); m_mul(r, turn_m, r); } else memcpy(r, gr[j], sizeof r);
        gq[i] = mat_q(r);
    }
    int root = m->mj[0].src; memcpy(ghip, gt[root], sizeof ghip); if (turn) { double h = ghip[0]; ghip[0] = -ghip[2]; ghip[2] = h; }
    if (fresh) { a->cast = c; a->move = mo; a->var = 0; a->t = 0; a->mix = 1; a->n = n; }
    else if (mo != a->move || (began && (mo == M_ATTACK || mo == M_HURT))) {
        memcpy(a->from, a->q, sizeof a->from); memcpy(a->fhip, a->hip, sizeof a->fhip); a->mix = 0;
        int cyc = (mo == M_WALK || mo == M_RUN) && (a->move == M_WALK || a->move == M_RUN); float at = cyc && mv->c[a->move][a->var].n ? a->t / (float)mv->c[a->move][a->var].n : 0;
        a->up = a->move == M_DIE; a->move = mo; a->var = mo == M_WALK ? (w->cls != PERSON ? (int)((k * 7 + (uint32_t)c) % (uint32_t)mv->nv[mo]) : mv->nv[mo] > 1 && a->go < mv->c[mo][0].step * S * 0.5) : mv->nv[mo] ? (int)(mix(g_frame_no() + k * 31) % (uint64_t)mv->nv[mo]) : 0;
        a->t = cyc ? at * (float)mv->c[mo][a->var].n : 0; a->still = 0;
    }
    Quat to[PARTS]; double hip[3];
    if (a->move == M_KEEP) { memcpy(to, gq, sizeof(Quat) * (size_t)n); memcpy(hip, ghip, sizeof hip); }
    else {
        const Clip *cl = &mv->c[a->move][a->var]; float rate = 1, much = 1;
        if (a->move == M_WALK || a->move == M_RUN) { rate = cl->step > 1 ? (float)(a->go / (cl->step * S)) : 1; if (rate < 0.5f) { much = fmaxf(rate / 0.5f, 0.35f); rate = 0.5f; } if (rate > 2.2f) rate = 2.2f; }   /* (slower: shorter steps, so that its feet stay where they stand) */
        int loop = a->move <= M_RUN, f0 = (int)a->t, f1 = f0 + 1; float u = a->t - (float)f0;
        if (loop) { f0 %= cl->n; f1 %= cl->n; } else { if (f0 >= cl->n) f0 = cl->n - 1; if (f1 >= cl->n) f1 = cl->n - 1; }
        for (int i = 0; i < n; i++) to[i] = q_mix(cl->q[f0 * n + i], cl->q[f1 * n + i], u);
        for (int i = 0; i < 3; i++) hip[i] = (cl->hip[3*f0+i] + (cl->hip[3*f1+i] - cl->hip[3*f0+i]) * u) * S;
        if (much < 1) { const Clip *id = &mv->c[M_IDLE][0]; for (int l = THIGH; l <= FOOT + 1; l++) { int i = part_of[w->cls][l]; if (i >= 0 && i < n) to[i] = q_mix(id->q[i], to[i], much); } for (int i = 0; i < 3; i++) hip[i] = id->hip[i] * S * (1 - much) + hip[i] * much; }
        if (!turn) { static const Quat side = {0.70710678f, 0, 0.70710678f, 0}; for (int i = 0; i < n; i++) to[i] = q_mul(side, to[i]); double h = hip[0]; hip[0] = hip[2]; hip[2] = -h; }   /* (in their files they look along x, the enemies along -z) */
        a->t += rate; if (loop && a->t >= (float)cl->n) a->t = fmodf(a->t, (float)cl->n);
        if (a->move == M_ATTACK && a->t >= (float)cl->n) { if (grab || tg == T_ZOMBIE) a->t = 0; else if (mv->nv[M_IDLE]) { memcpy(a->from, a->q, sizeof a->from); memcpy(a->fhip, a->hip, sizeof a->fhip); a->mix = 0; a->move = M_IDLE; a->var = 0; a->t = 0; a->still = -1000; } }
    }
    a->mix += a->up ? 0.05f : a->move == M_KEEP ? 0.2f : a->move == M_ATTACK || a->move == M_HURT ? 0.25f : 0.125f; if (a->mix > 1) a->mix = 1;
    float u = a->mix * a->mix * (3 - 2 * a->mix);
    for (int i = 0; i < n; i++) a->q[i] = u >= 1 ? to[i] : q_mix(a->from[i], to[i], u);
    for (int i = 0; i < 3; i++) a->hip[i] = u >= 1 ? hip[i] : a->fhip[i] + (hip[i] - a->fhip[i]) * u;
    if (a->move == M_KEEP && u >= 1) { a->on = 0; return; }                   /* (all its own again: drawn as ever) */
    /* on the floor, whatever it hangs from */
    double lvl = port_floor(k); if (((tg == T_LICKER) || (tg == T_HUNTER && (w->cls != HUNTER))) && y < lvl) y = lvl;   /* (nor in the air, walking, where a Hunter leaps) */
    face[0] = face[8] = cos(yaw); face[2] = sin(yaw); face[6] = -face[2]; face[4] = 1; face[1] = face[3] = face[5] = face[7] = 0;
    if (turn) m_mul(face, turn_m, face);
    /* a blow from further than its arms go (a Hunter's, a Licker's, in someone's place): it steps in, and back */
    double px = (int32_t)MEM_R32(0x800A85D8), pz = (int32_t)MEM_R32(0x800A85E0), far = hypot(px - x, pz - z), in = 0;
    if (a->move == M_ATTACK && tg != T_ZOMBIE && tg != T_SOLDIER && w->cls != HUNTER && far > 900 && far < 4500) {
        double n1 = mv->c[M_ATTACK][a->var].n, at = n1 > 1 ? a->t / n1 : 1, e1 = at < 0.35 ? at / 0.35 : at < 0.65 ? 1 : at < 1 ? (1 - at) / 0.35 : 0; in = (far - 850) * e1; if (in > 2600) in = 2600;
    }
    a->lean = fresh ? 0 : a->lean + (float)(in - a->lean) * 0.3f; if (a->lean > 5 && far > 1) { double k1 = fmin(a->lean, fmax(far - 800, 0)) / far; if (!port_wall(x, z, x + (px - x) * k1, z + (pz - z) * k1)) { x += (px - x) * k1; z += (pz - z) * k1; } }
    /* nor do its own steps take it through a wall */
    for (int i = 0; i < 4; i++) { double ox = face[0]*a->hip[0] + face[2]*a->hip[2], oz = face[6]*a->hip[0] + face[8]*a->hip[2]; if (hypot(ox, oz) < 60 || !port_wall(x, z, x + ox * 1.1, z + oz * 1.1)) break; double k1 = i == 3 ? 0 : 0.6; a->hip[0] *= k1; a->hip[2] *= k1; }
    memcpy(a->face, face, sizeof face); a->pos[0] = x; a->pos[1] = y; a->pos[2] = z; a->on = 1; a->e = e;
}
/* and into the enemy's joints, once the game has worked them out (while it draws it): what the shots and the shadow go by */
static void act_write(Act *a, uint32_t e, int type) {
    const Model *m = cast_model(a->cast); int tg = target_of(type), turn = tg == T_BOSS || tg == T_BOSS2, n = a->n; Frame fr; frame_of(e, &fr); if (!m || fr.n < 8 || fr.n > 32) return;
    uint32_t b = MEM_R32(e + 0x16C); int root = m->mj[0].src, gone[32]; double unturn[9]; const double *face = a->face; for (int i = 0; i < 9; i++) unturn[i] = turn_m[(i % 3) * 3 + i / 3];
    for (int j = 0; j < fr.n; j++) {
        uint32_t w[8]; for (uint32_t i = 0; i < 8; i++) w[i] = MEM_R32(b + (uint32_t)j*0x50 + 4 + 4*i);
        if (!a->wrote || memcmp(w, a->put[j], sizeof w)) memcpy(a->had[j], w, sizeof w);
        double q[9], t[3], s = 0; joint_get(a->had[j], q, t); for (int i = 0; i < 9; i++) s += fabs(q[i]); int p = fr.par[j]; gone[j] = s < 0.3 || (p >= 0 && gone[p]);
    }
    a->joints = fr.n;
    double ar[9], at[3], inv[9], want[32][9]; uint32_t aw[8]; for (uint32_t i = 0; i < 8; i++) aw[i] = MEM_R32(e + 0x184 + 4*i);
    joint_get(aw, ar, at); double s = 0; for (int i = 0; i < 9; i++) s += ar[i] * ar[i]; if (s < 2.5 || s > 3.5) return;
    for (int i = 0; i < 9; i++) inv[i] = ar[(i % 3) * 3 + i / 3];
    double wt[32][3]; int from_part[32]; for (int j = 0; j < 32; j++) from_part[j] = -1;
    for (int i = n - 1; i >= 0; i--) { int j = m->mj[i+1].src; if (j >= 0) from_part[j] = i; }
    if (root >= 0) from_part[root] = from_part[root] < 0 ? 0 : from_part[root];
    double hw[3]; for (int i = 0; i < 3; i++) hw[i] = a->pos[i] + face[3*i]*a->hip[0] + face[3*i+1]*a->hip[1] + face[3*i+2]*a->hip[2];
    for (int j = 0; j < fr.n; j++) {
        int p = fr.par[j]; double r[9], t[3], l[9], lt[3]; joint_get(a->had[j], r, t); const double *pr = p < 0 ? ar : want[p], *pt = p < 0 ? at : wt[p];
        if (from_part[j] >= 0) { double q[9]; q_mat(a->q[from_part[j]], q); m_mul(face, q, want[j]); if (turn) m_mul(want[j], unturn, want[j]); }
        else memcpy(want[j], p < 0 ? ar : want[p], sizeof want[j]);
        for (int i = 0; i < 9; i++) inv[i] = pr[(i % 3) * 3 + i / 3];
        if (j == root) { memcpy(wt[j], hw, sizeof hw); for (int i = 0; i < 3; i++) lt[i] = inv[3*i]*(hw[0]-pt[0]) + inv[3*i+1]*(hw[1]-pt[1]) + inv[3*i+2]*(hw[2]-pt[2]); }
        else { memcpy(lt, j == 0 ? (double[3]){0, 0, 0} : t, sizeof lt); for (int i = 0; i < 3; i++) wt[j][i] = pt[i] + pr[3*i]*lt[0] + pr[3*i+1]*lt[1] + pr[3*i+2]*lt[2]; }
        m_mul(inv, want[j], l); if (gone[j]) memset(l, 0, sizeof l);
        memcpy(a->put[j], a->had[j], sizeof a->put[j]); joint_put(a->put[j], l, lt);
        for (uint32_t i = 0; i < 8; i++) MEM_W32(b + (uint32_t)j*0x50 + 4 + 4*i, a->put[j][i]);
        MEM_W32(b + (uint32_t)j*0x50, 0);
    }
    a->wrote = 1;
}
void port_cast_moves(void) {
    if (!g_cfg.biorand_on || !g_cfg.biorand_moves || render_scale() <= 1 || MEM_R32(0x8006C118) != 6) { for (int k = 0; k < 64; k++) act[k].on = 0, act[k].cast = -1; return; }
    uint32_t E = MEM_R32(0x800AB510u), n = MEM_R32(0x800AF530u), room = MEM_R32(0x800B4BA0) * 32 + MEM_R32(0x800B3E20) + 1; if (n > 64) n = 0;
    if (room != acts_room) { acts_room = room; for (int k = 0; k < 64; k++) act[k].cast = -1; }
    for (uint32_t k = 0; k < 64; k++) {
        uint32_t e = E + k * 0x8C4u; if (k >= n || MEM_R8(e + 0x2A) != 1 || MEM_R8(e + 0x29) == 0) { act[k].on = 0; act[k].cast = -1; continue; }
        act_step(&act[k], e, MEM_R8(e + 0x315u), k);
    }
}
int cast_big(uint32_t k) { return k < 64 && act[k].cast >= 0 && (who[act[k].cast / (TARGETS + 1)].cls == GIANT || who[act[k].cast / (TARGETS + 1)].cls == G1); }
uint32_t g_cast_drawing;             /* the enemy being drawn (decomp/render.c) */
void port_cast_drawn(void) {         /* its animation has been stepped (decomp/anim.c) */
    uint32_t E = MEM_R32(0x800AB510u), k = (g_cast_drawing - E) / 0x8C4u;
    if (k < 64 && act[k].on && act[k].e == g_cast_drawing) act_write(&act[k], g_cast_drawing, MEM_R8(g_cast_drawing + 0x315u));
}
/* the k-th enemy's joints to the world, in its own movements; 0: it's in the enemy's */
int cast_pose(uint32_t k, int cast, const Model *m, DMat *X) {
    if (k >= 64 || !act[k].on || act[k].cast != cast) return 0;
    const Act *a = &act[k]; double t[PARTS + 1][3];
    for (int i = 0; i < 3; i++) t[0][i] = a->pos[i] + a->face[3*i]*a->hip[0] + a->face[3*i+1]*a->hip[1] + a->face[3*i+2]*a->hip[2];
    int turned = m->mj[1].turn; double un[9]; for (int i = 0; i < 9; i++) un[i] = turn_m[(i % 3) * 3 + i / 3];
    for (uint32_t j = 0; j < m->nm; j++) {
        double q[9], r[9]; const MJoint *mj = &m->mj[j]; q_mat(a->q[j ? j - 1 : 0], q); m_mul(a->face, q, r); if (turned) m_mul(r, un, r);
        if (j) { const DMat *p = &X[mj->par]; int whole = !(mj->par && a->lost[mj->par - 1]); for (int i = 0; i < 3; i++) t[j][i] = t[mj->par][i] + (whole ? p->r[3*i]*mj->off[0] + p->r[3*i+1]*mj->off[1] + p->r[3*i+2]*mj->off[2] : 0); }
        if (j && a->lost[j-1]) memset(r, 0, sizeof r);
        for (int i = 0; i < 9; i++) X[j].r[i] = r[i];
        for (int i = 0; i < 3; i++) X[j].t[i] = t[j][i];
    }
    return 1;
}

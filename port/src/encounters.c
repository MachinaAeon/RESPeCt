/* Random encounters: which enemies a room has, how many and where, rolled
 * from a seed instead of the disc's list. A dog in a zombie's place is a
 * dog: its own program, model, health and attacks (the game loads whatever
 * the list says).
 *
 * The list is made when a room loads (room_loader.c), in memory of its own,
 * and only the game's own data changes. The seed is kept in the story
 * flags the disc never uses (enemy flags 480-511), so a memory card save
 * keeps its game's; extra enemies are remembered as killed in 304-447. */
#include "rt.h"
#include "config.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int modmem_lent(void);
int modfs_model_request_size(uint32_t table, int index, uint32_t *packed, uint32_t *parts);
#include "encounter_spots.inc"

#define FLAGS   0x80062F60u
#define SEED_AT (FLAGS + 60)
#define LIST_AT 0x800BBB88u
#define ITEMS   0x800BBB78u
#define NROOMS  (int)(sizeof enc_rooms / sizeof *enc_rooms)
enum { SET_A = 1, SET_B = 2, SET_C = 4 };      /* where its picture goes: x 640, 768, 896 (a room's can't share one, but zombies' own) */
typedef struct { uint8_t type, group, threat, set, weight, boss; int16_t pose[2], anim[3]; uint32_t first, more; } Kind;
/* first, more: memory the first of its kind takes, and each other (measured) */
static const Kind kinds[] = {
    {0, 0, 2, SET_A, 5, 0, {2, 2}, {22, 1, 2}, 0x45C00, 0x3C00},  {1, 0, 2, SET_A, 5, 0, {2, 2}, {22, 2, 5}, 0x45C00, 0x3C00},
    {2, 0, 2, SET_A, 5, 0, {2, 2}, {2, 39, 22}, 0x45C00, 0x3C00}, {8, 0, 2, SET_A, 3, 0, {2, 2}, {22, 1, 38}, 0x46000, 0x3E00},
    {9, 0, 2, SET_A, 3, 0, {2, 2}, {38, 39, 22}, 0x46000, 0x3E00},
    {11, 11, 3, SET_C, 8, 0, {2, 0}, {1, 1, 0}, 0x2BD00, 0x4A00},
    {13, 13, 5, SET_C, 6, 0, {0, 0}, {1, 1, 1}, 0x45000, 0x5800}, {14, 13, 5, SET_B, 6, 0, {0, 0}, {1, 1, 1}, 0x45600, 0x5B00},
    {16, 16, 4, SET_C, 5, 0, {0, 0}, {0, 1, 0}, 0x18000, 0x4400}, {17, 16, 4, SET_C, 4, 0, {0, 0}, {0, 0, 0}, 0x18000, 0x4400},
    {19, 19, 5, SET_B | SET_C, 4, 0, {0, 0}, {0, 0, 0}, 0x3DC00, 0x5C00}, {20, 19, 5, SET_B | SET_C, 3, 0, {0, 0}, {0, 0, 0}, 0x3DC00, 0x5C00},
    {28, 28, 6, SET_A, 8, 0, {0, 0}, {0, 1, 0}, 0x2F600, 0x5D00}, {30, 30, 4, SET_A, 6, 0, {0, 0}, {0, 0, 0}, 0x51C00, 0x2C00},
    {22, 22, 14, SET_B, 6, 1, {0, 0}, {0, 0, 0}, 0x32000, 0x15000}, {23, 22, 14, SET_B, 5, 1, {0, 0}, {0, 0, 0}, 0x36000, 0x15000},
    {26, 26, 12, SET_B, 4, 1, {0, 0}, {0, 0, 0}, 0x14000, 0x4000} };
#define NKINDS (int)(sizeof kinds / sizeof *kinds)
static const Kind *kind_of(int type) { for (int i = 0; i < NKINDS; i++) if (kinds[i].type == type) return &kinds[i]; return NULL; }

static uint32_t plat_ticks(void) { static uint32_t c; return (uint32_t)time(NULL) * 1000u + (uint32_t)clock() + ++c * 7919u; }
static uint64_t rs;
static uint32_t rnd(void) { rs += 0x9E3779B97F4A7C15ull; uint64_t z = rs; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (uint32_t)((z ^ (z >> 31)) >> 32); }
static int upto(int n) { return n > 0 ? (int)(rnd() % (uint32_t)n) : 0; }
static int s16(uint32_t a) { return (int16_t)MEM_R16(a); }
static int ends(uint32_t e) { return (MEM_R16(e) & 0xF000) == 0xF000; }

typedef struct { int type, flag, x, y, z, yaw, pose, anim, hp; } Place;
static void place_get(uint32_t e, Place *p) { *p = (Place){s16(e), s16(e+2), (int32_t)MEM_R32(e+4), (int32_t)MEM_R32(e+8), (int32_t)MEM_R32(e+12), s16(e+16), s16(e+18), s16(e+20), s16(e+22)}; }
static void place_put(uint32_t e, const Place *p) {
    MEM_W16(e, p->type); MEM_W16(e+2, p->flag); MEM_W32(e+4, (uint32_t)p->x); MEM_W32(e+8, (uint32_t)p->y); MEM_W32(e+12, (uint32_t)p->z);
    MEM_W16(e+16, p->yaw); MEM_W16(e+18, p->pose); MEM_W16(e+20, p->anim); MEM_W16(e+22, p->hp);
}
static const EncRoom *room; static int room_is, moved_in, visits; static uint8_t ours[16]; static float last_in[16][2];
static uint32_t used_at;                       /* the list made for this room */

static int pinned(const Place *p) {
    if (p->type >= 34 || p->type == 15 || p->type == 12 || p->type == 18 || p->type == 32 || p->type == 33 || (p->anim & 0x8000)) return 1;   /* people; the birds, the alligator, the roaches' nest and the last boss live where they do; the hidden wait for their scene */
    for (size_t i = 0; i < sizeof enc_pinned / sizeof *enc_pinned; i++) if (p->flag == enc_pinned[i]) return 1;
    return 0;
}
/* could k join those (in memory, with its picture)? */
static int joins(const Kind *k, const Place *p, int n, uint32_t room_left, int behaviours) {
    int groups[8], ng = 0, sets = 0, zombies = 0; uint32_t mem = 0; const Kind *seen[16]; int ns = 0;
    for (int i = 0; i <= n; i++) {
        const Kind *q = i < n ? kind_of(p[i].type) : k; int had = 0, g = 0; if (!q) { if (p[i].type < 34) return 0; mem += 0x18000; continue; }
        for (int j = 0; j < ns; j++) had |= seen[j] == q;
        for (; g < ng && groups[g] != q->group; g++) {}
        if (g == ng) { if (ng == behaviours) return 0; groups[ng++] = q->group; }
        if (!had) { int clash = sets & q->set; if (clash && !(q->group == 0 && zombies)) return 0; sets |= q->set; seen[ns++] = q; if (q->group == 0) { zombies++; mem += zombies > 1 ? 0x20000 : q->first; } else mem += q->first; }
        else mem += q->more;
    }
    return zombies <= 3 && mem <= room_left;
}
static int spots_left; static int16_t spot[16][2];
static int spot_take(Place *p, const Place *all, int n, int apart) {
    for (int tries = 0; spots_left > 0; ) {
        int i = upto(spots_left), x = spot[i][0] * 16, z = spot[i][1] * 16, near = 0; memcpy(spot[i], spot[--spots_left], sizeof *spot);
        for (int j = 0; j < n; j++) near |= hypot(all[j].x - x, all[j].z - z) < apart;
        if (near && ++tries < 6 && spots_left) continue;
        p->x = x; p->y = 0; p->z = z; return 1;
    }
    return 0;
}
static void as_kind(Place *p, const Kind *k) { p->type = k->type; p->pose = k->pose[upto(2)]; p->anim = k->anim[upto(3)]; p->hp = 4; }
int items_state(void);                         /* items.c */
static uint32_t seed_now(void) {
    uint32_t s = MEM_R32(SEED_AT);
    if (!s) { s = items_state() > 0 ? (uint32_t)items_state() : g_cfg.random_seed ? (uint32_t)g_cfg.random_seed : 1 + (plat_ticks() * 2654435761u ^ (g_frame << 12)) % 999999u; MEM_W32(SEED_AT, s); rt_log("encounters: this game's seed is %u", s); }
    return s;
}
void encounters_roll(void) { if (MEM_R32(0x8006C118) == 6) MEM_W32(SEED_AT, 0); }
int encounters_seed(void) { return MEM_R32(0x8006C118) == 6 ? (int)MEM_R32(SEED_AT) : 0; }

int port_random_on(void) { return g_cfg.random_on; }
/* the loader's about to read the room's enemies: another list for it, in the memory the models had (they're past the PS1's now: modmem.c) */
void port_banks_begin(void);                   /* banks.c */
void port_encounters(void) {
    port_banks_begin();
    used_at = 0; room = NULL; moved_in = 1; memset(ours, 0, sizeof ours);
    if (!g_cfg.random_on || !modmem_lent()) return;
    int stage = (int)MEM_R32(0x800B4BA0), rm = (int)MEM_R32(0x800B3E20), id = stage * 30 + rm;
    for (int i = 0; i < NROOMS; i++) if (enc_rooms[i].room == id) room = &enc_rooms[i];
    if (!room || room->as_is) {                   /* as it is, but for enemies the disc has no model of (room 4,0's type 7: cut) */
        uint32_t was = MEM_R32(LIST_AT) + 4, h = 0x80160000u, n = 0, gone = 0, packed, parts[3]; Place p;
        for (uint32_t e = was; !ends(e) && n < 16; e += 0x18) {
            place_get(e, &p);
            if (p.type >= 0 && p.type < 0x1E && (!modfs_model_request_size(0x800A0CD8u, p.type, &packed, parts) || !packed)) { gone++; continue; }
            place_put(h + 4 + n++ * 0x18, &p);
        }
        if (gone) { MEM_W32(h, MEM_R32(was - 4)); for (uint32_t i = 0; i < 0x18; i += 4) MEM_W32(h + 4 + n * 0x18 + i, 0xFFFFFFFFu); MEM_W32(LIST_AT, h); }
        return;
    }
    room_is = id; visits++;
    uint32_t was = MEM_R32(LIST_AT) + 4; Place keep[16], out[16], old[16]; int nk = 0, no = 0, n = 0, items = 0, threat = 0, most = 0, bosses = 0;
    for (uint32_t e = was; !ends(e) && nk + no < 12; e += 0x18) {
        Place p; place_get(e, &p); if (pinned(&p)) { keep[nk++] = p; continue; }
        const Kind *k = kind_of(p.type); if (!k) { keep[nk++] = p; continue; }
        old[no++] = p; threat += k->threat; if (k->threat > most) most = k->threat; bosses += k->boss;
    }
    for (uint32_t e = MEM_R32(ITEMS); e >= 0x80000000u && s16(e) >= 0 && items < 10; e += 0x18) items++;
    int again = g_cfg.random_when == 1, hard = g_cfg.random_level; rs = (uint64_t)seed_now() << 20 ^ (uint64_t)id * 0x1000193u; if (again) rs ^= (uint64_t)(plat_ticks() ^ (uint32_t)visits * 977u) << 24;
    for (int i = 0; i < 3; i++) rnd();
    memcpy(out, keep, sizeof(Place) * (size_t)nk); n = nk;
    int people = 0; for (int i = 0; i < nk; i++) people += keep[i].type >= 34;
    int behaviours = hard == 0 ? 2 + (upto(4) == 0) : hard == 1 ? 3 : 5, slots = 7 - items; if (slots > 6) slots = 6; if (no + nk > slots) slots = no + nk;
    uint32_t mem = 0x300000u; spots_left = room->n; for (int i = 0; i < room->n; i++) { spot[i][0] = enc_xz[2 * (room->at + i)]; spot[i][1] = enc_xz[2 * (room->at + i) + 1]; }
    if (bosses) {                                 /* bosses for bosses, one for one, where they stood */
        for (int i = 0; i < no; i++) {
            Place p = old[i]; const Kind *k0 = kind_of(p.type); const Kind *c[NKINDS]; int nc = 0;
            for (int q = 0; q < NKINDS; q++) if (kinds[q].boss == k0->boss && (k0->boss || !again || 1) && joins(&kinds[q], out, n, mem, behaviours) && (k0->boss || kinds[q].threat <= k0->threat + 1 + hard * 2)) for (int w = 0; w < kinds[q].weight; w++) if (nc < NKINDS) c[nc++] = &kinds[q];
            if (nc && p.y == 0) as_kind(&p, c[upto(nc)]);
            out[n++] = p;
        }
    } else {
        /* what it's worth: the room's own, more the harder; an empty room may have someone */
        int budget, top = most ? most : 2;
        if (no) budget = threat * (hard == 0 ? 75 + upto(60) : hard == 1 ? 120 + upto(80) : 160 + upto(180)) / 100; else budget = upto(100) < (hard == 0 ? 30 : hard == 1 ? 55 : 85) ? (hard == 0 ? 2 + upto(3) : hard == 1 ? 4 + upto(5) : 6 + upto(10)) : 0;
        if (no && upto(100) < (hard == 0 ? 10 : hard == 1 ? 4 : 0)) budget = 0;
        top += hard == 0 ? 1 + upto(3) : hard == 1 ? 3 + upto(3) : 99; if (people || !room->n) { if (!no) budget = 0; }
        int cap = room->n ? slots - nk : no; if (people && cap > no) cap = no; if (cap > (hard == 0 ? 4 : hard == 1 ? 5 : 6)) cap = hard == 0 ? 4 : hard == 1 ? 5 : 6; if (cap < no && hard) cap = no; if (cap > 10) cap = 10;
        const Kind *cast[4]; int ncast = 0; int first = n;
        while (budget > 0 && n - first < cap) {
            const Kind *c[96]; int nc = 0;
            for (int q = 0; q < NKINDS; q++) if (!kinds[q].boss && kinds[q].threat <= top && kinds[q].threat <= budget + 1 && joins(&kinds[q], out, n, mem, behaviours)) {
                int w = kinds[q].weight, is = 0; for (int z = 0; z < ncast; z++) is |= cast[z]->group == kinds[q].group; if (is) w *= 2; while (w-- > 0 && nc < 96) c[nc++] = &kinds[q];
            }
            if (!nc) break;
            const Kind *k = c[upto(nc)]; Place p = {0}; int i = n - first;
            if (ncast < 4) cast[ncast++] = k;
            if (i < no && (!room->n || spots_left < 2)) p = old[i]; else if (!spot_take(&p, out, n, 1100)) break;
            p.yaw = upto(4096); as_kind(&p, k); p.y = 0;
            /* the disc's flags first; then those kept for more: a cleared room stays so */
            if (again) p.flag = 0; else if (i < no) p.flag = old[i].flag; else { int f = 304 + (int)(room - enc_rooms) + (i - no) * 126; p.flag = f < 448 ? f : 304 + (int)(room - enc_rooms); }   /* (past those: together with the room's first more) */
            out[n++] = p; budget -= k->threat;
        }
        /* the same kind together (the loader shares a kind's model with the next) */
        for (int i = first; i < n; i++) for (int j = i + 1; j < n; j++) if (out[j].type < out[i].type) { Place t = out[i]; out[i] = out[j]; out[j] = t; }
    }
    uint32_t h = 0x80160000u;
    MEM_W32(h, MEM_R32(was - 4)); for (int i = 0; i < n; i++) place_put(h + 4 + (uint32_t)i * 0x18, &out[i]);
    for (uint32_t i = 0; i < 0x18; i += 4) MEM_W32(h + 4 + (uint32_t)n * 0x18 + i, 0xFFFFFFFFu);
    MEM_W32(LIST_AT, h); used_at = h; moved_in = 0;
    char s[200]; int at = 0; s[0] = 0; for (int i = nk; i < n; i++) at += snprintf(s + at, sizeof s - (size_t)at, " %d", out[i].type);
    char s0[120]; at = 0; s0[0] = 0; for (int i = 0; i < no; i++) at += snprintf(s0 + at, sizeof s0 - (size_t)at, " %d", old[i].type);
    rt_log("encounters: stage %d room %d:%s instead of%s", stage, rm, n > nk ? s : " nobody", no ? s0 : " nobody");
}
/* the room's walls (collision.c): one between two points? w: which */
static int wall_between(double x0, double z0, double x1, double z1, double *w) {
    uint32_t at = MEM_R32(0x800B60CCu), n = MEM_R8(0x800B60C8u);
    for (uint32_t i = 0; i < n; i++, at += 16) {
        double a = (int32_t)MEM_R32(at), b = (int32_t)MEM_R32(at + 4), c = (int32_t)MEM_R32(at + 8), d = (int32_t)MEM_R32(at + 12);
        double s0 = (c - a) * (z0 - b) - (d - b) * (x0 - a), s1 = (c - a) * (z1 - b) - (d - b) * (x1 - a);
        if (s0 == 0 || (s0 > 0) == (s1 > 0)) continue;
        double t0 = (x1 - x0) * (b - z0) - (z1 - z0) * (a - x0), t1 = (x1 - x0) * (d - z0) - (z1 - z0) * (c - x0);
        if ((t0 > 0) == (t1 > 0)) continue;
        if (w) { w[0] = a; w[1] = b; w[2] = c; w[3] = d; }
        return 1;
    }
    return 0;
}
int port_wall(double x0, double z0, double x1, double z1) { return wall_between(x0, z0, x1, z1, NULL); }
static int in_room(double x, double z) { for (int i = 0; i < room->n; i++) if (!wall_between(enc_xz[2 * (room->at + i)] * 16.0, enc_xz[2 * (room->at + i) + 1] * 16.0, x, z, NULL)) return 1; return 0; }
/* a random enemy with a wall between it and the player: its blows only look at how far it is, in rooms never made for them */
int port_walled(uint32_t e) {
    if (!used_at || !room || MEM_R32(LIST_AT) != used_at) return 0;
    uint32_t k = (e - MEM_R32(0x800AB510u)) / 0x8C4u; if (k >= 16 || !ours[k]) return 0;
    double x = (int32_t)MEM_R32(e + 0x198), z = (int32_t)MEM_R32(e + 0x1A0), px = (int32_t)MEM_R32(0x800A85D8u), pz = (int32_t)MEM_R32(0x800A85E0u), d = hypot(px - x, pz - z);
    if (d < 100) return 0;
    double in = 60 / d; return wall_between(x, z, px + (x - px) * in, pz + (z - pz) * in, NULL);   /* (just short of the player, who may be right at one) */
}
/* room for its body: away from the walls as they're seen (the extra lines), the big ones further */
int cast_big(uint32_t k);
static void clear_of(uint32_t k, uint32_t e, double *x, double *z) {
    double need = cast_big(k) || MEM_R8(e + 0x315) == 22 || MEM_R8(e + 0x315) == 23 ? 620 : 430; uint32_t at = MEM_R32(0x800B60E4u), n = MEM_R8(0x800B60E0u);
    for (uint32_t i = 0; i < n; i++, at += 20) {
        double a = (int32_t)MEM_R32(at), b = (int32_t)MEM_R32(at + 4), dx = (int32_t)MEM_R32(at + 8) - a, dz = (int32_t)MEM_R32(at + 12) - b, l = dx * dx + dz * dz, t = l > 0 ? ((*x - a) * dx + (*z - b) * dz) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        double ox = *x - a - dx * t, oz = *z - b - dz * t, d = hypot(ox, oz); if (d >= need || d < 1) continue;
        double by = fmin(need - d, 30), nx = *x + ox / d * by, nz = *z + oz / d * by; if (!wall_between(*x, *z, nx, nz, NULL)) { *x = nx; *z = nz; }
    }
}
/* the place furthest from the player and the others */
static int spot_for(double px, double pz, uint32_t E, uint32_t n, uint32_t k) {
    double best = -1; int bi = room->at;
    for (int i = room->at; i < room->at + room->n; i++) {
        double sx = enc_xz[2 * i] * 16.0, sz = enc_xz[2 * i + 1] * 16.0, d = hypot(sx - px, sz - pz);
        for (uint32_t j = 0; j < n; j++) if (j != k && hypot(sx - (int32_t)MEM_R32(E + j * 0x8C4u + 0x198), sz - (int32_t)MEM_R32(E + j * 0x8C4u + 0x1A0)) < 900) d *= 0.3;
        if (d > best) { best = d; bi = i; }
    }
    return bi;
}
/* the floor: level in every room but two (the game works the player's out from what it draws; its enemies are only ever on level ones) */
static int floor_at(int id, double x, double z) {
    double y = 0;
    if (id == 8 * 30 + 2) y = z < -2000 ? -1000 : z < 500 ? -0.4 * (500 - z) : 0;                /* the steps down */
    if (id == 11 * 30 + 8 && z > 8608 && x < -6430) y = 0.296 * (x + 6430);                       /* the ramp out of the garage */
    return (int)y;
}
double port_floor(uint32_t k) { uint32_t e = MEM_R32(0x800AB510u) + k * 0x8C4u; return floor_at((int)(MEM_R32(0x800B4BA0) * 30 + MEM_R32(0x800B3E20)), (int32_t)MEM_R32(e + 0x198), (int32_t)MEM_R32(e + 0x1A0)); }
/* a quick save's been loaded: this room's enemies from the start again (first moments: where they are, if that's in the room) */
void encounters_loaded(void) {
    used_at = 0; room = NULL; memset(ours, 0, sizeof ours); moved_in = 1; if (MEM_R32(0x8006C118) != 6 || MEM_R32(LIST_AT) != 0x80160000u) return;
    room_is = (int)(MEM_R32(0x800B4BA0) * 30 + MEM_R32(0x800B3E20)); for (int i = 0; i < NROOMS; i++) if (enc_rooms[i].room == room_is) room = &enc_rooms[i];
    if (!room || room->as_is) { room = NULL; return; }
    used_at = 0x80160000u; uint32_t E = MEM_R32(0x800AB510u), n = MEM_R32(0x800AF530u);
    for (uint32_t k = 0; k < n && k < 16; k++) {
        uint32_t e = E + k * 0x8C4u, src = MEM_R32(e + 0x848), t = MEM_R8(e + 0x315); if (src < used_at || src > used_at + 0x200 || t >= 34) continue;
        Place p; place_get(src, &p); ours[k] = !(pinned(&p) || p.y || (kind_of((int)t) && kind_of((int)t)->boss));
    }
}
/* once a frame, once the enemies have moved: none at the door you came in by, none outside the walls */
void port_encounters_tick(void) {
    if (!used_at || !room || MEM_R32(LIST_AT) != used_at) return;
    uint32_t E = MEM_R32(0x800AB510u), n = MEM_R32(0x800AF530u); if (n > 16 || !room->n) return;
    double px = (int32_t)MEM_R32(0x800A85D8u), pz = (int32_t)MEM_R32(0x800A85E0u);
    int inside = px > room->box[0] * 16 && px < room->box[2] * 16 && pz > room->box[1] * 16 && pz < room->box[3] * 16;
    if (!moved_in) {
        if (!inside) return;
        moved_in = 1; double far = hypot((room->box[2] - room->box[0]) * 16.0, (room->box[3] - room->box[1]) * 16.0) * 0.4; if (far > 3200) far = 3200;
        for (uint32_t k = 0; k < n; k++) {
            uint32_t e = E + k * 0x8C4u, src = MEM_R32(e + 0x848), t = MEM_R8(e + 0x315); if (src < used_at || src > used_at + 0x200 || t >= 34) continue;
            Place p; place_get(src, &p); if (pinned(&p) || p.y || (kind_of((int)t) && kind_of((int)t)->boss)) continue;
            ours[k] = 1;
            double x = (int32_t)MEM_R32(e + 0x198), z = (int32_t)MEM_R32(e + 0x1A0);
            if (hypot(x - px, z - pz) >= far) continue;
            int i = spot_for(px, pz, E, n, k); MEM_W32(e + 0x198, (uint32_t)(enc_xz[2 * i] * 16)); MEM_W32(e + 0x1A0, (uint32_t)(enc_xz[2 * i + 1] * 16));
        }
    }
    if (!inside) return;
    if (room_is == 11 * 30 + 8) {                 /* under the ramp (a save from when it could be missing): up on it */
        int f = floor_at(room_is, px, pz), y = (int32_t)MEM_R32(0x800A85DCu); if (y - f > 400) { MEM_W32(0x800A85DCu, (uint32_t)f); MEM_W16(0x800B4D6Au, (uint16_t)f); rt_log("encounters: the player was under the ramp: put on it"); }
    }
    if (room_is == 8 * 30 + 2 || room_is == 11 * 30 + 8) for (uint32_t k = 0; k < n; k++) if (ours[k] && s16(E + k * 0x8C4u + 0x31E) > 0) { uint32_t e = E + k * 0x8C4u; MEM_W32(e + 0x19C, (uint32_t)floor_at(room_is, (int32_t)MEM_R32(e + 0x198), (int32_t)MEM_R32(e + 0x1A0))); }
    for (uint32_t k = 0; k < n; k++) if (ours[k]) {
        uint32_t e = E + k * 0x8C4u; double x = (int32_t)MEM_R32(e + 0x198), z = (int32_t)MEM_R32(e + 0x1A0); if (s16(e + 0x31E) <= 0) continue;
        int out = !(x > room->box[0] * 16 - 900 && x < room->box[2] * 16 + 900 && z > room->box[1] * 16 - 900 && z < room->box[3] * 16 + 900);
        if (ours[k] == 1) {                       /* its first moment: somewhere the room's own places are in sight of, or else put in one */
            if (!out && in_room(x, z)) { ours[k] = 2; last_in[k][0] = (float)x; last_in[k][1] = (float)z; continue; }
            int i = spot_for(px, pz, E, n, k);
            rt_log("encounters: enemy %u (type %u) began outside the walls at %.0f, %.0f: to %d, %d", k, MEM_R8(e + 0x315), x, z, enc_xz[2 * i] * 16, enc_xz[2 * i + 1] * 16);
            ours[k] = 2; last_in[k][0] = enc_xz[2 * i] * 16.0f; last_in[k][1] = enc_xz[2 * i + 1] * 16.0f;
        } else {                                  /* leaps, lunges and falls go past the game's own check (n_enemy_MoveStep) */
            double w[4], lx = last_in[k][0], lz = last_in[k][1]; if (!out && !wall_between(lx, lz, x, z, w)) { double cx = x, cz = z; clear_of(k, e, &cx, &cz); last_in[k][0] = (float)cx; last_in[k][1] = (float)cz; if (cx != x || cz != z) { MEM_W32(e + 0x198, (uint32_t)(int32_t)cx); MEM_W32(e + 0x1A0, (uint32_t)(int32_t)cz); MEM_W32(e + 0x180, 0); } continue; }
            static uint32_t said; if (g_frame - said > 600 && hypot(x - lx, z - lz) > 150) { rt_log("encounters: enemy %u (type %u) kept inside the walls at %.0f, %.0f", k, MEM_R8(e + 0x315), x, z); said = g_frame; }
            if (!out) {                           /* along the wall instead */
                double dx = w[2] - w[0], dz = w[3] - w[1], len = dx * dx + dz * dz, t = len > 0 ? ((x - lx) * dx + (z - lz) * dz) / len : 0, nx = lx + dx * t, nz = lz + dz * t;
                if (!wall_between(lx, lz, nx, nz, w)) { last_in[k][0] = (float)nx; last_in[k][1] = (float)nz; }
            }
        }
        MEM_W32(e + 0x198, (uint32_t)(int32_t)last_in[k][0]); MEM_W32(e + 0x1A0, (uint32_t)(int32_t)last_in[k][1]); MEM_W32(e + 0x180, 0);   /* (its matrix has moved) */
    }
}

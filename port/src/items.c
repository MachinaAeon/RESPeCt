/* Shuffled items: every pickup may hold another's. A room's list says what
 * lies where (room_loader.c, item_pickup.c); here another item is written
 * into it by the pickup's flag, before the room loads. The keys move too,
 * and the game can always be finished: the shuffle is made of swaps from the
 * disc's own layout, and one that moves a key is only kept if from every
 * situation a player can get into (whatever door a key's spent on, whatever
 * is left behind) the ending can still be reached (finishable).
 *
 * Kept in the story flags the disc never uses (enemy flags 448-479): whether
 * this game's items are shuffled, and its seed. Decided when a new game's
 * first room loads: items never change under a game that has begun. */
#include "rt.h"
#include "config.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "item_logic.inc"
#define N(a) (int)(sizeof(a) / sizeof *(a))
enum { ROOMS = N(il_room), WAYS = N(il_way), SLOTS = N(il_slot), ITEMS = N(il_item) };
typedef struct { uint64_t lo, hi; } Set;
static int has(const Set *s, int i) { return (int)((i < 64 ? s->lo >> i : s->hi >> (i - 64)) & 1); }
static void put(Set *s, int i) { if (i < 64) s->lo |= 1ull << i; else s->hi |= 1ull << (i - 64); }
/* where a player can be: the rooms gone about in freely, the locks open, the keys held (2 bits a kind), the key slots emptied */
typedef struct { Set here; uint64_t open, keys; uint32_t taken; int32_t next; } State;
enum { STATES = 4096, LINKS = 40000 };
static State *st; static int nst, nlk; static struct { int from, next; } *lk; static int *back_of, table[8192];
static uint8_t kind_at[64];                    /* 1-15: the lock kinds, close together */
static int kind_no(int key) { for (int i = 1; i < 32; i++) { if (kind_at[i] == key) return i; if (!kind_at[i]) { kind_at[i] = (uint8_t)key; return i; } } return 0; }
static struct { uint8_t room, kind; } ks[32]; static int nks; static uint8_t way_kind[WAYS], way_keep[WAYS];   /* the keys of the layout looked at; the ways' */
static const Item *item_of(int id) { for (int i = 0; i < ITEMS; i++) if (il_item[i].item == id) return &il_item[i]; return NULL; }

static int usable(const Way *w, uint64_t open) { return w->lock == LOCK_NONE || w->lock == LOCK_OPENS || (open >> w->flag & 1); }
/* about the place, picking up keys and opening what opens from this side, until there's nothing more to do without spending or leaving for good */
static State settle(int at, uint64_t open, uint64_t keys, uint32_t taken) {
    State s = {{0, 0}, open, keys, taken, -1};
    for (int more = 1; more; ) {
        Set out = {0, 0}, back = {0, 0}; put(&out, at); put(&back, at); more = 0;
        for (int ch = 1; ch; ) { ch = 0; for (int i = 0; i < WAYS; i++) if (has(&out, il_way[i].from) && !has(&out, il_way[i].to) && usable(&il_way[i], s.open)) { put(&out, il_way[i].to); ch = 1; } }
        for (int ch = 1; ch; ) { ch = 0; for (int i = 0; i < WAYS; i++) if (has(&out, il_way[i].from) && has(&back, il_way[i].to) && !has(&back, il_way[i].from) && usable(&il_way[i], s.open)) { put(&back, il_way[i].from); ch = 1; } }
        s.here = back;
        for (int b = 0; b < nks; b++) { if ((s.taken >> b & 1) || !has(&back, ks[b].room)) continue; s.taken |= 1u << b; s.keys += 1ull << (2 * ks[b].kind); more = 1; }
        for (int i = 0; i < WAYS; i++) if (il_way[i].lock == LOCK_OPENS && has(&back, il_way[i].from) && !(s.open >> il_way[i].flag & 1)) { s.open |= 1ull << il_way[i].flag; more = 1; }
    }
    return s;
}
static int state_no(const State *s) {
    uint64_t h = (s->here.lo ^ s->here.hi * 31) * 0x9E3779B97F4A7C15ull ^ s->open * 0xBF58476D1CE4E5B9ull ^ s->keys * 0x94D049BB133111EBull ^ s->taken; h ^= h >> 29; int *t = &table[h & 8191];
    for (int i = *t; i >= 0; i = st[i].next) if (st[i].here.lo == s->here.lo && st[i].here.hi == s->here.hi && st[i].open == s->open && st[i].keys == s->keys && st[i].taken == s->taken) return i;
    if (nst >= STATES) return -1;
    st[nst] = *s; st[nst].next = *t; *t = nst; back_of[nst] = -1; return nst++;
}
/* can the game be finished from everywhere it can lead to? item: what each slot holds */
static int finishable(const uint8_t *item) {
    if (!st) { st = malloc(STATES * sizeof *st); lk = malloc(LINKS * sizeof *lk); back_of = malloc(STATES * sizeof *back_of); if (!st || !lk || !back_of) return 0; }
    nks = 0; for (int i = 0; i < SLOTS; i++) { const Item *it = item_of(item[i]); if (it && it->key && nks < 32) { ks[nks].room = il_slot[i].room; ks[nks++].kind = (uint8_t)kind_no(it->key); } }
    if (!way_kind[0]) for (int i = 0; i < WAYS; i++) { way_kind[i] = (uint8_t)(il_way[i].lock == LOCK_KEY ? kind_no(il_way[i].key) : 31); for (int q = 0; q < ITEMS; q++) way_keep[i] |= il_way[i].lock == LOCK_KEY && il_item[q].key == il_way[i].key && il_item[q].keep; }
    memset(table, 0xFF, sizeof table); nst = nlk = 0; State s0 = settle(IL_START, 0, 0, 0); state_no(&s0);
    static uint8_t good[STATES]; static int todo[STATES]; int nt = 0;
    for (int c = 0; c < nst; c++) {
        good[c] = (uint8_t)has(&st[c].here, IL_END); if (good[c]) { todo[nt++] = c; continue; }
        for (int i = 0; i < WAYS; i++) {
            const Way *w = &il_way[i]; if (!has(&st[c].here, w->from)) continue;
            uint64_t open = st[c].open, keys = st[c].keys;
            if (usable(w, open)) { if (has(&st[c].here, w->to)) continue; }
            else if (w->lock == LOCK_KEY) { int k = 2 * way_kind[i]; if (!(keys >> k & 3)) continue; if (!way_keep[i]) keys -= 1ull << k; open |= 1ull << w->flag; }
            else continue;
            State n = settle(w->to, open, keys, st[c].taken); int j = state_no(&n); if (j < 0 || nlk >= LINKS) return 0;
            lk[nlk].from = c; lk[nlk].next = back_of[j]; back_of[j] = nlk++;
        }
    }
    int reached = nt; while (nt) for (int l = back_of[todo[--nt]]; l >= 0; l = lk[l].next) if (!good[lk[l].from]) { good[lk[l].from] = 1; todo[nt++] = lk[l].from; reached++; }
    return reached == nst;
}
static int clash(const Item *a, const Item *b) {
    return (a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h) || (a->cx < b->cx + b->cw && b->cx < a->cx + a->cw && (a->y < 300) == (b->y < 300));
}
static int fits(const uint8_t *item, int slot) { const Item *a = item_of(item[slot]); for (int i = 0; i < SLOTS; i++) if (i != slot && il_slot[i].room == il_slot[slot].room && item[i] != item[slot] && clash(a, item_of(item[i]))) return 0; return 1; }

static uint64_t rs; static uint32_t rnd(void) { rs += 0x9E3779B97F4A7C15ull; uint64_t z = rs; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (uint32_t)((z ^ (z >> 31)) >> 32); }
/* the seed's layout; 0: the disc's own can't be finished either (the tables are wrong) */
int items_layout(uint32_t seed, uint8_t *item) {
    int fr[SLOTS], nf = 0; for (int i = 0; i < SLOTS; i++) { item[i] = il_slot[i].item; if (!il_slot[i].pin) fr[nf++] = i; }
    if (!finishable(item)) return 0;
    rs = (uint64_t)seed * 0x100000001B3ull ^ 0x5265735075526521ull;
    for (int n = 0; n < 2400; n++) {
        int a = fr[rnd() % (uint32_t)nf], b = fr[rnd() % (uint32_t)nf]; uint8_t x = item[a], y = item[b]; if (x == y) continue;
        item[a] = y; item[b] = x; int key = item_of(x)->key || item_of(y)->key;
        if (!fits(item, a) || !fits(item, b) || (key && (n % 3 || !finishable(item)))) { item[a] = x; item[b] = y; }
    }
    return finishable(item);
}
int items_slots(void) { return SLOTS; }
int items_slot(int i, int *rm, int *flag, int *was) { if (i < 0 || i >= SLOTS) return 0; *rm = il_room[il_slot[i].room]; *flag = il_slot[i].flag; *was = il_slot[i].item; return 1; }

#define KEPT_AT (0x80062F60u + 56)             /* bit 31: decided; bit 30: shuffled; the seed */
#define SEED_AT (0x80062F60u + 60)             /* the random encounters': one seed for both */
#define TAKEN   0x80062FA0u
/* a room's about to load: its pickups (the list at 0x800BBB78) */
void port_items(void) {
    uint32_t kept = MEM_R32(KEPT_AT);
    if (!(kept >> 31)) {
        int begun = 0; for (uint32_t i = 0; i < 16; i += 4) begun |= MEM_R32(TAKEN + i) != 0;
        if (!g_cfg.random_items && !begun) return;                /* (still time to switch it on) */
        uint32_t seed = MEM_R32(SEED_AT) ? MEM_R32(SEED_AT) : g_cfg.random_seed ? (uint32_t)g_cfg.random_seed : 1 + ((uint32_t)time(NULL) * 2654435761u ^ (uint32_t)clock() * 7919u ^ g_frame << 7) % 999999u;
        kept = 1u << 31 | (g_cfg.random_items && !begun ? 1u << 30 | seed : 0); MEM_W32(KEPT_AT, kept);
        rt_log(kept >> 30 & 1 ? "items: shuffled in this game, seed %u" : "items: as on the disc in this game (it had begun)", kept & 0xFFFFFu);
    }
    if (!(kept >> 30 & 1)) return;
    static uint8_t item[SLOTS]; static uint32_t made; static int ok; uint32_t seed = kept & 0xFFFFFu;
    if (made != seed) { ok = items_layout(seed, item); made = seed; if (!ok) rt_log("items: no layout: as on the disc"); }
    if (!ok) return;
    for (uint32_t e = MEM_R32(0x800BBB78u), n = 0; e >= 0x80000000u && n < 16 && (int16_t)MEM_R16(e) >= 0; e += 0x18, n++) {
        int f = (int16_t)MEM_R16(e + 2), t = (int16_t)MEM_R16(e); if (t == 0x11 || (t >= 90 && t < 96)) continue;
        for (int i = 0; i < SLOTS; i++) if (il_slot[i].flag == f) { if (item[i] != (t & 0xFFF)) { rt_log("items: flag %d: %d instead of %d", f, item[i], il_slot[i].item); MEM_W16(e, (t & 0x4000) | item[i]); } break; }
    }
}
int items_state(void) { if (MEM_R32(0x8006C118) != 6) return 0; uint32_t k = MEM_R32(KEPT_AT); return k >> 30 & 1 ? (int)(k & 0xFFFFFu) : k >> 31 ? -1 : 0; }

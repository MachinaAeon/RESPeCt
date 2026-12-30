/* More than two kinds of enemies in a room. The game has two places for
 * enemy programs (slot A at 0x800F8000, B at 0x80100000), each with a hit
 * table, a type and sound banks. With random encounters the third kind on
 * shares A: its 32 KB, and what goes with it, are kept in memory the models
 * no longer use, and put in A whenever an enemy of that kind is to think,
 * be hit, bleed or be heard (port_bank). In the game's memory, so that a
 * quick save has them. */
#include "rt.h"
#include <string.h>
#define DESC   0x80168000u                     /* {count, current, 0, 0}, then 0x20 a bank: type slot, hit table, its two sound banks (12 bytes each) */
#define LOADING (DESC + 0x100)                /* 1 from a room's loading to its enemies' start: the loader's program is the one in A */
#define MADE    (DESC + 0x104)                /* says that what's here is this file's */
#define MAGIC   0x4B4E4142u
#define HEADS  0x80168400u                     /* the sound banks' headers, 0x1400 each */
#define IMAGES 0x80178000u
#define SIZE   0x8000u
#define PLACE  0x800F8000u
#define TYPES  0x800BB020u
#define HITS   0x800BBB80u
#define SOUNDS (0x800637C0u + 3 * 12)
enum { BANKS = 5 };
int modmem_active(void); int modmem_lent(void);
#define HOME   (DESC + 8)                      /* where the game has its own headers for slots 3 and 4 */
/* slot 4 is B's when that's the zombies (they have two banks) */
static uint32_t nsnd(void) { return MEM_R16(TYPES + 4) ? 2 : 1; }
static uint8_t *at(uint32_t a) { return ram_ptr(a); }
static uint32_t desc(uint32_t b) { return DESC + 0x10 + b * 0x20; }
static int norm(int t) { return t == 0x11 ? 0x10 : t == 14 ? 13 : t == 0x17 ? 0x16 : t < 11 ? 0 : t; }
static uint32_t count(void) { return modmem_active() && MEM_R32(MADE) == MAGIC ? MEM_R32(DESC) : 0; }
static void keep(uint32_t b) {
    memcpy(at(IMAGES + b * SIZE), at(PLACE), SIZE);
    MEM_W32(desc(b), MEM_R32(TYPES)); MEM_W32(desc(b) + 4, MEM_R32(HITS)); memcpy(at(desc(b) + 8), at(SOUNDS), nsnd() * 12);
}
static void put(uint32_t b) {
    memcpy(at(PLACE), at(IMAGES + b * SIZE), SIZE);
    MEM_W32(TYPES, MEM_R32(desc(b))); MEM_W32(HITS, MEM_R32(desc(b) + 4)); memcpy(at(SOUNDS), at(desc(b) + 8), nsnd() * 12);
    MEM_W32(DESC + 4, b);
}
static void go(uint32_t b) { uint32_t c = MEM_R32(DESC + 4); if (b != c) { keep(c); put(b); } }
/* the enemy's slot, with its own program in it */
int port_bank(uint32_t e) {
    int slot = (int16_t)MEM_R16(e + 0x84E), type = MEM_R8(e + 0x315); uint32_t n = count();
    if (n < 2 || slot || type >= 0x32 || MEM_R32(LOADING)) return slot;
    type = norm(type); uint32_t c = MEM_R32(DESC + 4);
    if ((int16_t)MEM_R16(TYPES) == type) return 0;
    for (uint32_t b = 0; b < n; b++) if (b != c && (int16_t)MEM_R16(desc(b)) == type) { go(b); break; }
    return 0;
}
/* Each program keeps notes on every enemy in a table by its place in the
 * room, with as many entries as the disc's rooms need: two for Lickers and
 * Ivies. A third writes over the program's own variables, then anything. So
 * with random encounters a table of 14 for each kind, in memory of its own. */
#define WORKS  0x801A0000u
#define WORKED 0x4B524F57u                     /* at DESC + 0x108: this room's have been there from its start */
uint32_t port_work(uint32_t table) {
    static const uint16_t kinds[] = {0x77F0, 0x41FC, 0x5B08, 0x5B48, 0x5C90, 0x2BF8, 0x5F30, 0x26AC};
    if (!modmem_active() || MEM_R32(MADE) != MAGIC || MEM_R32(DESC + 0x108) != WORKED) return table;
    for (uint32_t k = 0; k < sizeof kinds / sizeof *kinds; k++) if ((table & 0x7FFF) == kinds[k]) return WORKS + k * 0x1C00;
    return table;
}
/* a program slot for this type when B isn't it: 1 when it's in A now; 0: A is there to be loaded (-1: no more) */
int port_bank_slot(int type) {
    if (!modmem_active() || MEM_R32(MADE) != MAGIC) return -1;
    uint32_t n = count(); if (!n) { n = 1; MEM_W32(DESC, 1); MEM_W32(DESC + 4, 0); }
    uint32_t c = MEM_R32(DESC + 4);
    if ((int16_t)MEM_R16(TYPES) == type) return 1;
    for (uint32_t b = 0; b < n; b++) if (b != c && (int16_t)MEM_R16(desc(b)) == type) { go(b); return 1; }
    if (n >= BANKS) return -1;
    keep(c); MEM_W32(DESC, n + 1); MEM_W32(DESC + 4, n); MEM_W32(TYPES, 0); MEM_W32(HITS, 0);
    for (uint32_t i = 0; i < nsnd(); i++) { uint32_t s = SOUNDS + i * 12; if (n == 1) MEM_W32(HOME + i * 4, MEM_R32(s)); MEM_W32(s, HEADS + ((n - 1) * 2 + i) * 0x1400); MEM_W16(s + 8, 0xFFFF); }
    return 0;
}
/* a sound bank is opened in this slot: the number it takes in the sound library */
int port_bank_vab(int slot) { uint32_t n = count(); if (n < 2 || (slot != 3 && slot != 4) || (uint32_t)slot - 3 >= nsnd()) return slot; uint32_t c = MEM_R32(DESC + 4); return c ? 7 + (int)(c - 1) * 2 + slot - 3 : slot; }
/* the game closes its sound banks (sound.c): the others' too, and A is as ever */
void port_banks_close(void (*close)(uint32_t slot)) {
    uint32_t n = count(); if (n < 2) return;
    for (uint32_t b = 0; b < n; b++) { if (b == MEM_R32(DESC + 4)) continue; memcpy(at(SOUNDS), at(desc(b) + 8), nsnd() * 12); for (uint32_t i = 0; i < nsnd(); i++) close(3 + i); }
    for (uint32_t i = 0; i < nsnd(); i++) { MEM_W32(SOUNDS + i * 12, MEM_R32(HOME + i * 4)); MEM_W16(SOUNDS + i * 12 + 8, 0xFFFF); }
    MEM_W32(DESC, 0);
}
/* a room's enemies are about to be loaded */
void port_banks_begin(void) {
    if (modmem_lent()) { MEM_W32(DESC, 0); MEM_W32(DESC + 4, 0); MEM_W32(LOADING, 1); MEM_W32(MADE, MAGIC); MEM_W32(DESC + 0x108, WORKED); memset(at(WORKS), 0, 8 * 0x1C00); }
    else if (modmem_active() && MEM_R32(MADE) == MAGIC) MEM_W32(MADE, 0);
}
void port_banks_ready(void) { if (modmem_active() && MEM_R32(MADE) == MAGIC) MEM_W32(LOADING, 0); }

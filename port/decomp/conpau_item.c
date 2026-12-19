/* The pause screen's item list: opening it (with the turning model of
 * the item), using an item, and an item leaving the lists. Checked
 * against the translation with input recordings of the item list.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

#define IT_HUD       MEM_R32(0x800C39A8u)
#define IT_SPRITE(i) (0x800C09D8u + (u32)(i) * 0x44)
#define IT_ALLOC     0x80092E3Cu
#define IT_IMAGE     0x800945B4u
#define IT_SOUND     0x800805F4u
#define IT_NUMS      0x800CF998u                 /* the list screen's sprites' numbers */

static u32 it_sprite(u32 ra, u32 *num) {
    const u32 r = gcall_ra(ra, IT_ALLOC, R[4], R[5], R[6], R[7]);
    *num = r;
    return (s32)(s16)r == -1 ? 0 : IT_SPRITE((s32)(s16)r);
}

/* 800C8A98: item a0 gone: its record (0x800AF580, 8 each) emptied (kind
 * 0x1E) and its number moved to the end of its list - items below 80
 * (0x800B3DA0, count +0x50), files below 144 (0x800A8880, count +0x40),
 * the others (0x800B4BE8, count +0x50) - the count one less. */
void n_item_Remove(void) {
    const s32 id = (s16)A0;
    u32 key = A0, list, cnt;
    const u32 e = 0x800AF580u + (u32)(id << 3);
    MEM_W16(e, 0x1E);
    MEM_W32(e + 4, 0);
    MEM_W16(e + 2, 0);
    if (id < 80) { list = 0x800B3DA0u; cnt = list + 0x50; }
    else if (id < 144) { list = 0x800A8880u; cnt = list + 0x40; key = A0 - 0x50; }
    else { list = 0x800B4BE8u; cnt = list + 0x50; key = A0 - 0x90; }
    const s32 n = (s16)MEM_R16(cnt);
    s32 i = 0;
    if (n > 0) {
        for (;;) {
            if ((u32)(s32)(s16)key == MEM_R8(list + (u32)i)) break;
            i = (s16)(i + 1);
            if (!(i < n)) break;
            LOOP_POLL(0x800C8B4Cu);
        }
    }
    if (i < (s32)(s16)MEM_R16(cnt) - 1) {
        for (;;) {
            MEM_W8(list + (u32)i, MEM_R8(list + (u32)i + 1));
            i = (s16)(i + 1);
            if (!(i < (s32)(s16)MEM_R16(cnt) - 1)) break;
            LOOP_POLL(0x800C8BA0u);
        }
    }
    MEM_W8(list + (u32)i, key);
    V0 = MEM_R16(cnt) - 1;
    MEM_W16(cnt, V0);
}

/* 800C6228: five small sprites in a row (their numbers to the list's
 * slots 11-15): 8x14 cells of the picture at 0x170,0x1E3, the cell by
 * 0x800CF5D0 (18 to a row), update 0x800C6378. */
void n_item_Digits(void) {
    FRAME(0x28);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x20, R[20]);
    MEM_W32(sp + 0x1C, R[19]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x24, R[31]);
    for (u32 i = 0; i < 5; i++) {
        u32 num;
        const u32 s = it_sprite(0x800C626Cu, &num);
        if (s) {
            MEM_W16(IT_NUMS + ((i + 0xB) << 1), num);
            const u32 f = MEM_R16(s + 0x1C);
            MEM_W16(s + 2, 0x15);
            MEM_W16(s + 0xC, 0x170);
            MEM_W16(s + 0xE, 0x1E3);
            MEM_W16(s, 0);
            MEM_W16(s + 0x1C, f | 0x844);
            const u32 cell = MEM_R8(0x800CF5D0u + i);
            MEM_W16(s + 0x14, 8); MEM_W16(s + 8, 8);
            MEM_W16(s + 0x16, 0xE); MEM_W16(s + 0xA, 0xE);
            MEM_W16(s + 0x12, 0x140);
            MEM_W16(s + 0x18, 1);
            MEM_W16(s + 0x10, 0x6A0 + i * 0x80);
            MEM_W16(s + 0x22, i);
            MEM_W32(s + 0x3C, 0x800C6378u);
            MEM_W16(s + 4, (cell % 18) << 3);
            MEM_W16(s + 6, (cell / 18) * 14);
        }
        if (i + 1 < 5) LOOP_POLL(0x800C6350u);
    }
}

/* 800C860C: "Use" on the list's item. Not possible (sound 4, the message
 * 0x800A6F0C, back by 0x800CB060): not an item, at full health with
 * nothing else wrong, kind 0x17 with the condition (player +7) clear,
 * kind 0x16. Otherwise (sound 2; kind 0x14 counted in 0x80062E0C): the
 * kind's amount (0x800A09C8, 8 each) to the health, to 200 at most, the
 * condition cleared when its flag 0x80 says, the item removed and the
 * list and its icon made again; the sprite goes on with 0x800C8880. */
void n_item_Use(void) {
    FRAME(0x30);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x2C, R[31]);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x20, R[18]);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x18, R[16]);
    const u32 L = 0x800CF6B8u, P = 0x800A8580u;
    const u32 id = MEM_R8(L + (u32)(s32)(s16)MEM_R16(L + 0xE2));
    s32 kind = 0;
    int ok = (s32)id < 80;
    if (ok) {
        kind = (s16)MEM_R16(0x800AF580u + (id << 3));
        if ((MEM_R32(P + 4) & 0xFF00FFFFu) == 0xC8) ok = 0;
        else if (kind == 0x17 && MEM_R8(P + 7) == 0) ok = 0;
        else if (kind == 0x16) ok = 0;
    }
    if (!ok) {
        MEM_W32(0x800CF68Cu, MEM_R32(0x800A6F0Cu));
        MEM_W32(IT_HUD + 0x3C, 0x800CB060u);
        gcall_ra(0x800C8860u, IT_SOUND, 0, 4, 0x7F, 0x7F);
        return;
    }
    if (kind == 0x14) MEM_W8(0x80062E0Cu, MEM_R8(0x80062E0Cu) + 1);
    gcall_ra(0x800C86D8u, IT_SOUND, 0, 2, 0x7F, 0x7F);
    const u32 it = 0x800A09C8u + (u32)(kind << 3);
    if (MEM_R8(it + 6) & 0x80) MEM_W8(P + 7, 0);
    const u32 h = MEM_R16(P + 4) + MEM_R16(it);
    MEM_W16(P + 4, h);
    if (!((s32)(s16)h < 201)) MEM_W16(P + 4, 0xC8);
    gcall_ra(0x800C8734u, 0x800C8A98u, id, R[5], R[6], R[7]);
    gcall_ra(0x800C873Cu, 0x800C964Cu, R[4], R[5], R[6], R[7]);
    if (!((s32)(s16)MEM_R16(L + 0xE2) < (s32)(s16)MEM_R16(L + 0xE0))) MEM_W16(L + 0xE2, 0);
    const u32 S = 0x800CF6A8u;
    gcall_ra(0x800C8780u, 0x800C4858u, IT_SPRITE(MEM_R8(S + 6)), R[5], R[6], R[7]);
    MEM_W16(IT_SPRITE(MEM_R8(S + 6)) + 0x1C, 1);
    const u32 now = MEM_R8(L + (u32)(s32)(s16)MEM_R16(L + 0xE2));
    MEM_W8(S + 6, 0xFF);
    if (now != 0xFF) {
        const u32 r = gcall_ra(0x800C87CCu, 0x800C94C4u, now, 0x500, 0x2C0, 6);
        MEM_W8(S + 6, r);
        MEM_W16(IT_SPRITE(r & 0xFF) + 0xA, 0);
    }
    MEM_W32(0x800A8678u + 0x1A4, 0x50000000u);
    MEM_W8(0x800A8678u + 0x1AB, 0x50);
    const u32 hud = IT_HUD;
    MEM_W16(hud + 0x1A, 8);
    MEM_W16(hud + 0x22, 0xA);
    MEM_W32(hud + 0x3C, 0x800C8880u);
}

/* 800CB11C: a model file (a1) prepared for the item view's object (a2):
 * its blocks mapped, every unit's primitive headers given their drawing
 * routines by type (the table 0x800C3EE4), the coordinate list taken
 * (to +0x4C) and each unit after the first given its coordinate; the
 * last coordinate's parent is the object's own (+0x60), which is reset;
 * +0x7C = 0x32, +0x80 = 0. */
void n_item_ModelSetup(void) {
    FRAME(0x40);
    const u32 obj = R[6], hmd = R[5];
    MEM_W32(sp + 0x20, R[18]);
    MEM_W32(sp + 0x2C, R[21]);
    MEM_W32(sp + 0x38, R[31]);
    MEM_W32(sp + 0x34, R[23]);
    MEM_W32(sp + 0x30, R[22]);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x18, R[16]);
    gcall_ra(0x800CB154u, 0x80033508u, hmd, R[5], R[6], R[7]);
    const u32 n = MEM_R8(hmd + 0xC);
    MEM_W32(obj + 0xB0, 0);
    MEM_W32(obj + 0x4C, 0);
    MEM_W8(obj, n);
    for (u32 i = 0; i < n; i++) {
        const u32 unit = MEM_R32(hmd + 0x10 + i * 4);
        MEM_W32(obj + i * 8 + 0x10, unit);
        if (unit != 0) {
            gcall_ra(0x800CB1A4u, 0x80033208u, unit, 0, 0, 0);
            for (;;) {
                if (gcall_ra(0x800CB1BCu, 0x80033208u, 0, sp + 0x10, 0x800AFC88u, 0x1F800000u) == 0) {
                    MEM_W32(obj + i * 8 + 0xC, 0);
                    MEM_W8(obj + i + 2, 1);
                    break;
                }
                u32 t = MEM_R8(sp + 0x13);
                if (t < 2 || t == 5 || t == 6) {
                    if (MEM_R32(sp + 0x10) & 0x00800000u) {
                        MEM_W32(obj + 0x4C, gcall_ra(0x800CB208u, 0x800336A8u, hmd, MEM_R32(sp + 0x14), R[6], R[7]));
                        MEM_W32(sp + 0x10, MEM_R32(sp + 0x10) & 0xFF7FFFFFu);
                    }
                    t = MEM_R8(sp + 0x13);
                }
                if (!(t < 8)) { LOOP_POLL(0x800CB22Cu); continue; }
                const u32 to = MEM_R32(0x800C3EE4u + (t << 2));
                LOOP_POLL(0x800CB240u);
                u32 v;
                switch (to) {
                case 0x800CB1A4u: continue;
                case 0x800CB248u: {
                    const u32 head = MEM_R32(sp + 0x10);
                    v = gcall_ra(0x800CB258u, 0x8006EB78u, head, R[5], R[6], R[7]);
                    MEM_W32(MEM_R32(sp + 0x14), v);
                    if ((head & 0x00240000u) != 0x00040000u) { LOOP_POLL(0x800CB268u); continue; }
                    const u32 q = MEM_R32(sp + 0x14);
                    MEM_W32(q + 8, MEM_R32(q + 8) | 0x01000000u);
                    LOOP_POLL(0x800CB284u);
                    continue;
                }
                case 0x800CB28Cu: v = gcall_ra(0x800CB298u, 0x8006EB04u, MEM_R32(sp + 0x10), R[5], R[6], R[7]); break;
                case 0x800CB2A0u: v = gcall_ra(0x800CB2ACu, 0x8006F16Cu, MEM_R32(sp + 0x10), R[5], R[6], R[7]); break;
                case 0x800CB2B4u:
                    v = gcall_ra(0x800CB2C0u, 0x8006E9FCu, MEM_R32(sp + 0x10), R[5], R[6], R[7]);
                    MEM_W32(MEM_R32(sp + 0x14), v);
                    MEM_W32(obj + 0xB0, gcall_ra(0x800CB2D8u, 0x8002F9E0u, obj + 0xB4, MEM_R32(sp + 0x14), R[6], R[7]));
                    if (gcall_ra(0x800CB2E8u, 0x8002F938u, MEM_R32(sp + 0x14), 0, R[6], R[7]) == 0) { LOOP_POLL(0x800CB2E8u); continue; }
                    gcall_ra(0x800CB2F8u, 0x8006EA18u, 0, R[5], R[6], R[7]);
                    LOOP_POLL(0x800CB2F8u);
                    continue;
                case 0x800CB300u: v = gcall_ra(0x800CB30Cu, 0x8006E97Cu, MEM_R32(sp + 0x10), R[5], R[6], R[7]); break;
                case 0x800CB318u:
                    MEM_W32(MEM_R32(sp + 0x14), 0x8002FBF8u);
                    LOOP_POLL(0x800CB324u);
                    continue;
                default: rt_badjump(0x800CB240u, to); return;
                }
                MEM_W32(MEM_R32(sp + 0x14), v);
                LOOP_POLL(0x800CB310u);
            }
        }
        if (i + 1 < n) LOOP_POLL(0x800CB344u);
    }
    if (MEM_R32(obj + 0x4C) != 0) {
        for (s32 k = 1; k < (s32)n - 1; k++) {
            MEM_W32(obj + (u32)k * 8 + 0xC, MEM_R32(obj + 0x4C) + (u32)(k - 1) * 0x50);
            if (k + 1 < (s32)n - 1) LOOP_POLL(0x800CB388u);
        }
    }
    u32 last = 0;
    for (u32 c = MEM_R32(obj + 0x4C); MEM_R32(c + 0x4C) != 0; c += 0x50) { last++; LOOP_POLL(0x800CB3B0u); }
    MEM_W32(MEM_R32(obj + 0x4C) + last * 0x50 + 0x4C, obj + 0x60);
    gcall_ra(0x800CB3D8u, 0x8006F69Cu, obj + 0x60, 0, R[6], R[7]);
    MEM_W32(obj + 0x7C, 0x32);
    MEM_W32(obj + 0x80, 0);
}

/* 800CB410: the item list opened. The list's sprite slots emptied; the
 * view's model blocks (0x800CF7C8 +0xB4) put back to their first frame;
 * the frame sprite (picture 0x800A5E5C, its palette made opaque into the
 * row under 0x800CF338's, update 0x800CBAEC) and its copy (palette row
 * 0x210,0xFF, update 0x800CBC6C); two arrows (0x800A6050, update
 * 0x800CBCFC) and two smaller frames (three quarters, update
 * 0x800CBE20); the palettes 0x800CF34C and 0x800CF8C8 uploaded; the
 * view's light, its two files (the archive 0x800C3F04: 0 to 0x800D28B0,
 * which 0x800927D8 takes, and the model 1 to 0x800F0C48) and the model
 * prepared; and the three palette rows read back from 0x140,0x1E6 with a
 * half-bright copy made after them. */
void n_item_Open(void) {
    FRAME(0x68);
    MEM_W32(sp + 0x5C, R[23]);
    MEM_W32(sp + 0x60, R[31]);
    MEM_W32(sp + 0x58, R[22]);
    MEM_W32(sp + 0x54, R[21]);
    MEM_W32(sp + 0x50, R[20]);
    MEM_W32(sp + 0x4C, R[19]);
    MEM_W32(sp + 0x48, R[18]);
    MEM_W32(sp + 0x44, R[17]);
    MEM_W32(sp + 0x40, R[16]);
    const u32 O = 0x800CF7C8u, T = 0x800CF338u, PAL = 0x800CF8C8u;
    for (u32 i = 0; i < 16; i++) {
        MEM_W16(IT_NUMS + (i << 1), 0xFFFF);
        if (i + 1 < 16) LOOP_POLL(0x800CB46Cu);
    }
    if ((s32)MEM_R32(O + 0xB0) > 0) {
        for (s32 i = 0;;) {
            const u32 slot = O + 0xB4 + ((u32)i << 2);
            u32 b = MEM_R32(slot);
            MEM_W16(b + 0x16, MEM_R16(b + 0x18));
            b = MEM_R32(slot);
            MEM_W8(b + 0xC, MEM_R8(b + 0x1A));
            MEM_W8(MEM_R32(slot) + 0xD, 0);
            b = MEM_R32(slot);
            MEM_W16(b + 0x10, 0);
            MEM_W16(b + 0x12, 0);
            MEM_W16(MEM_R32(slot) + 0xA, 0xFFFF);
            i = (s16)(i + 1);
            if (!(i < (s32)MEM_R32(O + 0xB0))) break;
            LOOP_POLL(0x800CB504u);
        }
    }
    MEM_W32(0x800CF8BCu, 1);
    MEM_W32(O + 0x60, 0);
    MEM_W32(O + 0x78, 0xFFFFFF06u);
    MEM_W8(O + 5, 1);
    u32 num;
    const u32 s1 = it_sprite(0x800CB534u, &num);
    if (s1) {
        const u32 first = num;
        MEM_W16(IT_NUMS, num);
        MEM_W16(s1 + 0x1C, MEM_R16(s1 + 0x1C) | 0x5C);
        gcall_ra(0x800CB588u, IT_IMAGE, s1, 0x800A5E5Cu, R[6], R[7]);
        MEM_W16(sp + 0x18, MEM_R16(s1 + 0xC));
        MEM_W16(sp + 0x1C, 0x10);
        MEM_W16(sp + 0x1E, 1);
        MEM_W16(sp + 0x1A, MEM_R16(s1 + 0xE));
        gcall_ss(0x800CB5B4u, 0x80035680u, sp + 0x18, sp + 0x20, R[6], R[7]);
        for (u32 k = 0; k < 16; k++) {
            const u32 c = MEM_R16(sp + 0x20 + (k << 1));
            if ((s16)c != 0) MEM_W16(sp + 0x20 + (k << 1), c | 0x8000);
            if (k + 1 < 16) LOOP_POLL(0x800CB5F0u);
        }
        MEM_W16(sp + 0x1C, 0x10);
        MEM_W16(sp + 0x1E, 1);
        MEM_W16(sp + 0x18, MEM_R16(T + 0xC));
        MEM_W16(sp + 0x1A, MEM_R16(T + 0xE) + 3);
        gcall_ss(0x800CB630u, 0x80035620u, sp + 0x18, sp + 0x20, R[6], R[7]);
        gcall_ss(0x800CB638u, 0x80035374u, 0, R[5], R[6], R[7]);
        MEM_W16(s1 + 2, MEM_R16(s1 + 2) | 0x60);
        const u32 w = MEM_R16(s1 + 8);
        MEM_W16(s1 + 0xC, MEM_R16(T + 0xC));
        const u32 ty = MEM_R16(T + 0xE), h = MEM_R16(s1 + 0xA);
        MEM_W16(s1 + 0x10, (0x28 - (w >> 1)) << 4);
        MEM_W16(s1 + 0x12, 0u - (((h >> 1) + 0x18) << 4));
        MEM_W16(s1 + 0x18, 6);
        MEM_W32(s1 + 0x3C, 0x800CBAECu);
        MEM_W16(s1 + 0xE, ty + 3);
        const u32 s2 = it_sprite(0x800CB6A4u, &num);
        if (s2) {
            MEM_W16(IT_NUMS + 2, num);
            for (u32 o = 0; o < 0x44; o += 4) {
                MEM_W32(s2 + o, MEM_R32(s1 + o));
                if ((o & 0xF) == 0xC && o + 4 < 0x40) LOOP_POLL(0x800CB708u);
            }
            MEM_W32(s2 + 0x3C, 0x800CBC6Cu);
            MEM_W16(s2 + 0xC, 0x210);
            MEM_W16(s2 + 0xE, 0xFF);
            MEM_W16(s2 + 0x22, first);      /* the frame's number */
            MEM_W16(s2 + 0x18, 5);
        }
    }
    for (u32 i = 0; i < 2; i++) {
        const u32 s = it_sprite(0x800CB768u, &num);
        if (s) {
            MEM_W16(IT_NUMS + ((i + 8) << 1), num);
            gcall_ra(0x800CB7B8u, IT_IMAGE, s, 0x800A6050u, R[6], R[7]);
            MEM_W16(s + 0x14, 0x10); MEM_W16(s + 8, 0x10);
            MEM_W16(s + 0x16, 8); MEM_W16(s + 0xA, 8);
            MEM_W16(s + 0x10, i * 0xA00 - 0x510);
            MEM_W16(s + 0x28, i * 0xA00 - 0x510);
            MEM_W16(s + 0x12, 0xFE80);
            MEM_W16(s + 0x18, 3);
            const u32 x = MEM_R16(s + 4) + i * 24 + 0x38, y = MEM_R16(s + 6);
            MEM_W16(s + 0x24, i);
            MEM_W32(s + 0x3C, 0x800CBCFCu);
            const u32 f = MEM_R16(s + 0x1C);
            MEM_W16(s + 4, x);
            MEM_W16(s + 0x26, x);
            MEM_W16(s + 6, y + 0x60);
            MEM_W16(s + 0x22, x);
            MEM_W16(s + 0x1C, f | 0x40);
        }
        if (i + 1 < 2) LOOP_POLL(0x800CB850u);
    }
    for (u32 i = 0; i < 2; i++) {
        const u32 s = it_sprite(0x800CB878u, &num);
        if (s) {
            MEM_W16(IT_NUMS + (i << 1) + 4, num);
            gcall_ra(0x800CB8C0u, IT_IMAGE, s, 0x800A5E5Cu, R[6], R[7]);
            const u32 w = MEM_R16(s + 0x14), y = MEM_R16(s + 0xE);
            MEM_W16(s + 0x24, i);
            MEM_W16(s + 0x22, y);
            const u32 h = MEM_R16(s + 0x16);
            MEM_W16(s + 0x14, (w * 3) >> 2);
            const u32 f = MEM_R16(s + 0x1C);
            MEM_W16(s + 0x16, (h * 3) >> 2);
            MEM_W16(s + 0x12, 0xFF00);
            MEM_W32(s + 0x3C, 0x800CBE20u);
            MEM_W16(s + 0x18, 3);
            MEM_W16(s + 0x1C, f | 0x48);
        }
        if (i + 1 < 2) LOOP_POLL(0x800CB93Cu);
    }
    MEM_W16(sp + 0x18, 0x210);
    MEM_W16(sp + 0x1A, 0xFF);
    MEM_W16(sp + 0x1C, 0x10);
    MEM_W16(sp + 0x1E, 1);
    gcall_ss(0x800CB970u, 0x80035620u, sp + 0x18, 0x800CF34Cu, R[6], R[7]);
    MEM_W16(sp + 0x1C, 0x10);
    MEM_W16(sp + 0x1E, 3);
    MEM_W16(sp + 0x18, MEM_R16(T + 0xC));
    MEM_W16(sp + 0x1A, MEM_R16(T + 0xE));
    gcall_ss(0x800CB9ACu, 0x80035620u, sp + 0x18, PAL, R[6], R[7]);
    gcall_ra(0x800CB9BCu, 0x8002DE58u, 0x9F6, 0x9F6, 0x9F6, R[7]);
    MEM_W32(sp + 0x10, 0x800D28B0u);
    gcall_ss(0x800CB9F4u, 0x800115C0u, 0x800C3F04u, 0x80058560u, 0x800CF588u, 0);
    MEM_W32(sp + 0x10, 0x800F0C48u);
    gcall_ss(0x800CBA14u, 0x800115C0u, 0x800C3F04u, 0x80058560u, 0x800CF588u, 1);
    gcall_ss(0x800CBA20u, 0x800927D8u, 0x800D28B0u, 0xFFFFFFFFu, R[6], R[7]);
    gcall_ra(0x800CBA34u, 0x800CB11Cu, 0, 0x800F0C48u, O, R[7]);
    MEM_W16(sp + 0x18, 0x140);
    MEM_W16(sp + 0x1A, 0x1E6);
    MEM_W16(sp + 0x1C, 0x10);
    MEM_W16(sp + 0x1E, 3);
    gcall_ss(0x800CBA58u, 0x80035680u, sp + 0x18, PAL, R[6], R[7]);
    gcall_ss(0x800CBA60u, 0x80035374u, 0, R[5], R[6], R[7]);
    for (u32 k = 0; k < 48; k++) {
        const u32 at = PAL + (k << 1);
        const u32 c = MEM_R16(at);
        if ((s16)c == 0) MEM_W16(at + 0x60, c);
        else MEM_W16(at + 0x60, ((c & 0x1F) >> 1) | ((c >> 1) & 0x1E0) | ((c >> 1) & 0x3C00));
        if (k + 1 < 48) LOOP_POLL(0x800CBAB8u);
    }
}

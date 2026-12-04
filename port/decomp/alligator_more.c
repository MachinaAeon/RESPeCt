/* More of the alligator program (ENEMPROG 56, slot B; ENEMPROG 40 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* empty handlers */
void n_e56_80100664(void) { }
void n_e56_8010066C(void) { }
void n_e56_801014C0(void) { }
void n_e56_801014C8(void) { }
void n_e56_801014D0(void) { }

/* 801018AC: set the action phase (+0x316) to 1 */
void n_e56_801018AC(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80101A8C: a per-frame callback: once every 20 calls (A1 - 1 < 20) the
 * player's object (0x800AB518) counts down its turn timer (+0x350) and
 * on reaching zero turns by +0x354 */
void n_e56_80101A8C(void) {
    R[5] = A1 - 1;
    if (R[5] / 20 == 0) {
        R[4] = MEM_R32(0x800AB518u);
        V0 = MEM_R32(R[4] + 0x350);
        if (V0 != 0) {
            V0 -= 1;
            MEM_W32(R[4] + 0x350, V0);
            if (V0 == 0) {
                V0 = MEM_R16(R[4] + 0x1C6);
                R[3] = MEM_R16(R[4] + 0x354);
                MEM_W16(R[4] + 0x1C6, V0 + R[3]);
            }
        }
    }
    V0 = 0;
}

/* 80100440: which edge of the water's outline (count at 0x800B60C8,
 * 16-byte segments at its +4) the move from A0 to A1 crosses: the index of
 * the first segment the two points lie on opposite sides of (and that
 * the move crosses from its inner side), or -1 */
void n_e56_80100440(void) {
    FRAME(0x40);
    const u32 a = A0, b = A1;
    MEM_W32(sp + 0x2C, R[19]);
    MEM_W32(sp + 0x30, R[20]);
    MEM_W32(sp + 0x28, R[18]);
    MEM_W32(sp + 0x38, R[22]);
    MEM_W32(sp + 0x34, R[21]);
    MEM_W32(sp + 0x24, R[17]);
    MEM_W32(sp + 0x20, R[16]);
    const s32 n = MEM_R8(0x800B60C8u);
    u32 p = MEM_R32(0x800B60CCu);
    V0 = 0xFFFFFFFFu;
    for (s32 i = 0; i < n; i++, p += 0x10) {
        const u32 x0 = MEM_R32(p), z0 = MEM_R32(p + 4), x1 = MEM_R32(p + 8), z1 = MEM_R32(p + 0xC);
        MEM_W32(sp + 0x0, x0);
        MEM_W32(sp + 0x8, z0);
        MEM_W32(sp + 0x10, x1);
        MEM_W32(sp + 0x18, z1);
        const u32 ax = MEM_R32(a), az = MEM_R32(a + 8);
        const u32 bx = MEM_R32(b), bz = MEM_R32(b + 8);
        const u32 sa = (z1 - z0) * (ax - x0) - (x1 - x0) * (az - z0);
        const u32 sb = (z1 - z0) * (bx - x0) - (x1 - x0) * (bz - z0);
        const u32 dz = bz - az, dx = bx - ax;
        const u32 t0 = dz * (x0 - ax) - dx * (z0 - az);
        const u32 t1 = dz * (x1 - ax) - dx * (z1 - az);
        if ((s32)(sa * sb) < 0 && (s32)(t0 * t1) < 0 && (s32)sa <= 0) { V0 = i; break; }
        if (i + 1 < n) LOOP_POLL(0x80100584u);
    }
}

/* 801005B4: the edge crossed by a step of A1 along the facing (0x8008286C,
 * scaled by 20) from the position (+0x198) */
void n_e56_801005B4(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x20, s0); R[16] = e;
    MEM_W32(sp + 0x24, s1);
    MEM_W32(sp + 0x28, R[31]);
    R[17] = e + 0x198;
    gcall_ra(0x801005DCu, 0x8008286Cu, e + 0x1C4, sp + 0x10, 0u - A1, R[7]);
    const u32 x = MEM_R32(sp + 0x10) * 20, y = MEM_R32(sp + 0x14) * 20, z = MEM_R32(sp + 0x18) * 20;
    MEM_W32(sp + 0x10, x);
    MEM_W32(sp + 0x14, y);
    MEM_W32(sp + 0x18, z);
    MEM_W32(sp + 0x10, x + MEM_R32(e + 0x198));
    MEM_W32(sp + 0x14, y + MEM_R32(e + 0x19C));
    MEM_W32(sp + 0x18, z + MEM_R32(e + 0x1A0));
    V0 = gcall_ra(0x80100650u, 0x80100440u, e + 0x198, sp + 0x10, R[6], R[7]);
    R[16] = s0; R[17] = s1;
}

/* 801014D8: surfacing (table at 0x80100064): reset the speeds, wait for
 * the room's water flag (0x800B4B98 0x20, unless 0x800B3CE0 0x20), sink by
 * the rate at 0x8010204C to 2200, play clip 9, wait for its event, then
 * rise back to 7000 */
void n_e56_801014D8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    const u32 st = (u32)(s32)(s16)MEM_R16(e + 0x31C);
    R[3] = st;
    if (st >= 5) { V0 = 0x80100000u; goto out; }
    LOOP_POLL(0x80101510u);
    switch (st) {
    case 0: {
        const u32 o = MEM_R32(e + 0x8BC);
        MEM_W32(e + 0x178, 0);
        MEM_W32(e + 0x174, 0);
        MEM_W32(e + 0x170, 0);
        MEM_W16(o + 0xD4, 1);
        V0 = MEM_R16(e + 0x31C);
        MEM_W32(e + 0x8B4, 1);
        V0 += 1;
        MEM_W16(e + 0x31C, V0);
        break;
    }
    case 1:
        V0 = 0x800B0000u;
        if ((MEM_R32(0x800B4B98u) & 0x20) == 0) break;
        V0 = 0x1000;
        if (MEM_R32(0x800B3CE0u) & 0x20) break;
        R[3] = MEM_R16(e + 0x31C);
        MEM_W32(e + 0x178, V0);
        MEM_W32(e + 0x174, V0);
        MEM_W32(e + 0x170, V0);
        MEM_W16(e + 0x31C, R[3] + 1);
        break;
    case 2: {
        V0 = MEM_R32(0x8010204Cu);
        const u32 y = MEM_R32(e + 0x19C) - V0;
        MEM_W32(e + 0x19C, y);
        if ((s32)y >= 2200) break;
        MEM_W32(e + 0x19C, 0x898);
        gcall_ra(0x801015E8u, 0x80080268u, e, 9, R[6], R[7]);
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
        break;
    }
    case 3:
        V0 = gcall_ra(0x801015D4u, 0x80100078u, e, 1, 2, R[7]);
        if (V0 == 0) break;
        gcall_ra(0x801015E8u, 0x80080268u, e, 0, R[6], R[7]);
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
        break;
    case 4: {
        const u32 y = MEM_R32(e + 0x19C) + MEM_R32(0x8010204Cu);
        MEM_W32(e + 0x19C, y);
        V0 = 0x1B58;
        if ((s32)y < 7001) break;
        MEM_W32(e + 0x19C, V0);
        MEM_W16(e + 0x31C, 0);
        break;
    }
    }
out:
    R[16] = s0;
}

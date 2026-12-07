/* The "player and point on the same side of every wall" check that five
 * stage overlays carry their own copy of (stages 24, 26, 28, 30 and 31):
 * whether the line from the camera target (0x800A85C0 +0x18 / +0x20) to
 * the middle of the rectangle at A0 crosses none of the room's walls
 * (0x800B60C8: count at +8, 20-byte segments at +0xC). Sides are taken
 * with 0x8007C04C and reduced to signs by dividing by their magnitude (so
 * a zero side divides by zero, as in the game). Each copy is checked on
 * its own against the translation on a save with the stage loaded.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

static u32 zone_sign(u32 v) {
    rt_div(v, (s32)v < 0 ? 0u - v : v);
    return LO;
}

/* base: the copy's address; the return addresses inside it sit at the
 * same offsets in every copy */
static void zone_clear(u32 base, int high) {
    FRAME(0x80);
    const u32 sv[9] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23], R[30] };
    const u32 a = A0;
    MEM_W32(sp + 0x7C, R[31]);
    MEM_W32(sp + 0x78, R[30]);
    MEM_W32(sp + 0x74, R[23]);
    MEM_W32(sp + 0x70, R[22]);
    MEM_W32(sp + 0x6C, R[21]);
    MEM_W32(sp + 0x68, R[20]);
    MEM_W32(sp + 0x64, R[19]);
    MEM_W32(sp + 0x60, R[18]);
    MEM_W32(sp + 0x5C, R[17]);
    MEM_W32(sp + 0x58, R[16]);
    MEM_W32(sp + 0x14, 0);
    MEM_W32(sp + 0x10, MEM_R32(0x800A85D8u));
    MEM_W32(sp + 0x18, MEM_R32(0x800A85E0u));
    R[21] = 0;
    MEM_W32(sp + 0x24, 0);
    MEM_W32(sp + 0x20, (u32)(((s32)(s16)MEM_R16(a) + (s32)(s16)MEM_R16(a + 8)) >> 1));
    R[20] = MEM_R32(0x800B60D4u);
    const u32 n = MEM_R8(0x800B60D0u);
    MEM_W32(sp + 0x50, n);
    MEM_W32(sp + 0x28, (u32)(((s32)(s16)MEM_R16(a + 4) + (s32)(s16)MEM_R16(a + 0xC)) >> 1));
    V0 = 1;
    if (n != 0) {
        R[30] = sp + 0x30;
        R[23] = sp + 0x40;
        R[22] = sp + 0x20;
        R[19] = R[20] + (high ? 0x10 : 0xC);
        for (;;) {
            MEM_W32(sp + 0x30, MEM_R32(R[20]));
            MEM_W32(sp + 0x38, MEM_R32(R[20] + 4));
            MEM_W32(sp + 0x40, MEM_R32(R[20] + 8));
            MEM_W32(sp + 0x48, MEM_R32(R[20] + 0xC));
            R[18] = gcall_ra(base + 0xDC, 0x8007C04Cu, R[30], R[23], MEM_R32(sp + 0x10), MEM_R32(sp + 0x18));
            R[17] = gcall_ra(base + 0xF4, 0x8007C04Cu, R[30], R[23], MEM_R32(sp + 0x20), MEM_R32(sp + 0x28));
            R[16] = gcall_ra(base + 0x10C, 0x8007C04Cu, sp + 0x10, R[22], MEM_R32(sp + 0x30), MEM_R32(sp + 0x38));
            const u32 d = gcall_ra(base + 0x124, 0x8007C04Cu, sp + 0x10, R[22], MEM_R32(sp + 0x40), MEM_R32(sp + 0x48));
            const u32 s1 = zone_sign(R[18]);
            R[17] = zone_sign(R[17]);
            R[5] = zone_sign(R[16]);
            R[9] = s1 * R[17];
            R[16] = zone_sign(d);
            R[8] = R[5] * R[16];
            if ((s32)R[9] < 0 && (s32)R[8] < 0 && !((s32)R[18] > 0)) {
                if (!high) {
                    R[19] += 0x14;
                    V0 = 0;
                    break;
                }
                /* stage 23: only walls reaching down past -2999 (+0x10) */
                V0 = (s32)MEM_R32(R[19]) < -2999;
                if (V0 != 0) { V0 = 0; break; }
            }
            R[19] += 0x14;
            R[8] = MEM_R32(sp + 0x50);
            R[21] += 1;
            R[20] += 0x14;
            V0 = 1;
            if (!((s32)R[21] < (s32)R[8])) break;
            LOOP_POLL(base + (high ? 0x1C8 : 0x1BC));
        }
    }
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3];
    R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6]; R[23] = sv[7]; R[30] = sv[8];
}

void n_s24_800F321C(void) { zone_clear(0x800F321Cu, 0); }
void n_s26_800F3BB0(void) { zone_clear(0x800F3BB0u, 0); }
void n_s28_800F33C8(void) { zone_clear(0x800F33C8u, 0); }
void n_s30_800F3444(void) { zone_clear(0x800F3444u, 0); }
void n_s31_800F3530(void) { zone_clear(0x800F3530u, 0); }
void n_s23_800F32DC(void) { zone_clear(0x800F32DCu, 1); }

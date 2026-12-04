/* More of the stage 18 overlay: functions not reached by the eq
 * scenarios, each checked on its own against the translation on a save
 * with the stage loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* 800F3AF8: start a prop effect: a free slot (0x80092E3C) of the 68-byte
 * table at 0x800C09D8 at (A0 / 4, A1, A2 / 16), flags 0x424, scale 0x100,
 * A3 at +0x22, run by stage18_PropUpdate, with its model from
 * 0x800F4854 (0x8008F044) */
void n_s18_800F3AF8(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 x = A0, y = A1, z = A2, k = A3;
    MEM_W32(sp + 0x10, s0); R[16] = x;
    MEM_W32(sp + 0x18, s2); R[18] = y;
    MEM_W32(sp + 0x14, s1); R[17] = z;
    MEM_W32(sp + 0x1C, s3);
    MEM_W32(sp + 0x20, R[31]);
    R[19] = k;
    V0 = gcall_ra(0x800F3B24u, 0x80092E3Cu, x, y, z, k);
    const u32 i = (u32)(s32)(s16)V0;
    if (i == 0xFFFFFFFFu) { V0 = i; goto out; }
    {
        const u32 p = 0x800C09D8u + i * 68;
        MEM_W16(p + 0x34, 0x100);
        MEM_W16(p + 0x1C, MEM_R16(p + 0x1C) | 0x424);
        MEM_W16(p + 0x10, (u32)((s32)x / 4));
        MEM_W16(p + 0x12, y);
        MEM_W16(p + 0x18, (u32)((s32)z / 16));
        MEM_W16(p + 0x22, k);
        MEM_W16(p + 0x24, 0);
        MEM_W16(p + 0x26, 0);
        MEM_W16(p + 0x28, 0);
        MEM_W16(p + 0x2C, 0);
        MEM_W16(p + 0x2E, 0);
        MEM_W16(p + 0x30, 0);
        MEM_W16(p + 0x32, 0);
        MEM_W32(p + 0x3C, 0x800F3BE4u);
        V0 = gcall_ra(0x800F3BC8u, 0x8008F044u, i, 0x800F4854u, (s32)z < 0 ? z + 0xF : z, i);
    }
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

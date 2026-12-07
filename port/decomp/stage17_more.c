/* More of the stage 17 overlay: functions not reached by the eq
 * scenarios, each checked on its own against the translation on a save
 * with the stage loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

void n_s17_800F4BDC(void) { }

/* 800F4C58: two VRAM copies (libgpu_MoveImage, waiting for each): the
 * 10x64 block at (0x2F0, 0) to (0x3F6, 0x40) and the 16x1 strip at
 * (0x1B0, 0x1E1) to (0x1B0, 0x1E0) */
void n_s17_800F4C58(void) {
    FRAME(0x28);
    MEM_W16(sp + 0x10, 0x2F0);
    MEM_W16(sp + 0x14, 0xA);
    MEM_W32(sp + 0x20, R[31]);
    MEM_W16(sp + 0x12, 0);
    MEM_W16(sp + 0x16, 0x40);
    gcall_ra(0x800F4C8Cu, 0x800356E0u, sp + 0x10, 0x3F6, 0x40, A3);
    gcall_ra(0x800F4C94u, 0x80035374u, 0, R[5], R[6], R[7]);
    MEM_W16(sp + 0x18, 0x1B0);
    MEM_W16(sp + 0x1A, 0x1E1);
    MEM_W16(sp + 0x1C, 0x10);
    MEM_W16(sp + 0x1E, 1);
    gcall_ra(0x800F4CC4u, 0x800356E0u, sp + 0x18, 0x1B0, 0x1E0, R[7]);
    V0 = gcall_ra(0x800F4CCCu, 0x80035374u, 0, R[5], R[6], R[7]);
}

/* 800F4CDC: start a steam puff emitter: a free effect slot (0x80092E3C)
 * of the 68-byte table at 0x800C09D8 (kept at 0x800C39A8) at (A0 / 4,
 * A1), A2 / 16, rate A3, a random phase (0..59) and life (20..39), the
 * size and spread from the stack arguments, run by stage17_SteamEmit */
void n_s17_800F4CDC(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 x = A0, y = A1, z = A2, rate = A3;
    MEM_W32(sp + 0x10, s0); R[16] = x;
    MEM_W32(sp + 0x18, s2); R[18] = y;
    MEM_W32(sp + 0x14, s1); R[17] = z;
    MEM_W32(sp + 0x1C, s3);
    MEM_W32(sp + 0x20, R[31]);
    R[19] = rate;
    V0 = gcall_ra(0x800F4D08u, 0x80092E3Cu, x, y, z, rate);
    const s32 i = (s16)V0;
    if (i == -1) { V0 = 0xFFFFFFFFu; goto out; }
    {
        const u32 p = 0x800C09D8u + (u32)i * 68;
        R[16] = 0x800C0000u;
        MEM_W32(0x800C39A8u, p);
        MEM_W16(p + 0x1C, MEM_R16(p + 0x1C) | 0x400);
        MEM_W16(p + 0x10, (u32)((s32)x / 4));
        MEM_W16(p + 0x12, y);
        MEM_W16(p + 0x18, (u32)((s32)z / 16));
        MEM_W16(p + 0x22, 1);
        MEM_W16(p + 0x24, rate);
        V0 = gcall_ra(0x800F4D80u, 0x80011570u, R[4], R[5], R[6], R[7]);
        MEM_W16(MEM_R32(0x800C39A8u) + 0x26, (u32)((s32)V0 % 60));
        V0 = gcall_ra(0x800F4DBCu, 0x80011570u, R[4], R[5], R[6], R[7]);
        const u32 q = MEM_R32(0x800C39A8u);
        MEM_W16(q + 0x2A, MEM_R32(sp + 0x38));
        MEM_W16(q + 0x20, 0);
        MEM_W16(q + 0x2C, MEM_R32(sp + 0x3C));
        MEM_W32(q + 0x3C, 0x800F4E34u);
        V0 = (u32)((s32)V0 % 20) + 0x14;
        MEM_W16(q + 0x28, V0);
    }
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 800F53C4: the room's four steam vents, then the flag at 0x800F6332 */
void n_s17_800F53C4(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    MEM_W32(sp + 0x1C, s1); R[17] = 0x100;
    MEM_W32(sp + 0x20, s2); R[18] = 0x78;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x18, s0);
    MEM_W32(sp + 0x10, R[17]);
    MEM_W32(sp + 0x14, R[18]);
    gcall_ra(0x800F53FCu, 0x800F4CDCu, 0xFFFFFB70u, 0xFFFFFA24u, 0x28E0, 0x7F6);
    R[16] = 0x5A;
    MEM_W32(sp + 0x10, 0xC0);
    MEM_W32(sp + 0x14, R[16]);
    gcall_ra(0x800F5420u, 0x800F4CDCu, 0xFFFFF97Cu, 0xFFFFFA24u, 0x28E0, 0x80A);
    MEM_W32(sp + 0x10, R[17]);
    MEM_W32(sp + 0x14, R[16]);
    gcall_ra(0x800F543Cu, 0x800F4CDCu, 0x514, 0xFFFFF8F8u, 0xFFFFE0C0u, 0x400);
    MEM_W32(sp + 0x10, 0xE00);
    MEM_W32(sp + 0x14, R[18]);
    gcall_ra(0x800F545Cu, 0x800F4CDCu, 0xBB8, 0xFFFFF8F8u, 0xFFFFDE68u, 0xFC2);
    R[3] = 0x800F0000u;
    V0 = 1;
    MEM_W8(0x800F6332u, V0);
    R[16] = s0; R[17] = s1; R[18] = s2;
}

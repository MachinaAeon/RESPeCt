/* More of the main game module: larger functions the eq scenarios don't
 * reach, each checked on its own against the translation on a save in
 * play (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

/* 80076550: back up a room script (the script position 0x800AF530 and
 * the step 0x800B4D7C both back 3), branch (roomscript_Branch), then
 * reset the script state from the room's script (0x800BBB88 +4): its
 * first word, the mode (0x800A0CBC: 0x11 for an 0xFxxx opcode, else 2)
 * and the step's handler (0x800B3F10, 28 bytes a step, +0x14) */
void n_tl_80076550(void) {
    MEM_W32(0x800BAA30u, 0);
    MEM_W32(0x800B4D80u, 0);
    V0 = MEM_R32(0x800AF530u) - 3;
    R[3] = MEM_R32(0x800B4D7Cu) - 3;
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W32(0x800AF530u, V0);
    MEM_W32(0x800B4D7Cu, R[3]);
    gcall_ra(0x8007658Cu, 0x80073F88u, 0x800B0000u, 0x800B0000u, A2, A3);
    MEM_W32(0x800B4DC0u, 0);
    MEM_W32(0x800B4DC4u, 0);
    MEM_W32(0x800B4DACu, 0);
    const u32 p = MEM_R32(0x800BBB88u);
    MEM_W32(0x800B4DBCu, p + 4);
    R[5] = (u32)(s32)(s16)MEM_R16(p + 4);
    MEM_W32(0x800B4DB8u, 0xFFFFFFFFu);
    MEM_W32(0x800B4DB4u, R[5]);
    MEM_W32(0x800A0CBCu, (((u32)(s32)(s16)MEM_R16(p + 4)) & 0xF000) == 0xF000 ? 0x11 : 2);
    R[4] = 0x800B3F10u;
    R[3] = MEM_R32(0x800B4D7Cu) - 1;
    R[3] = MEM_R32(R[3] * 28 + R[4] + 0x14);
    MEM_W32(0x800B4D78u, R[3]);
    V0 = 0;
}

/* 80077E34: the screen position adjustment (debug pad 0x800B4B94): up and
 * down move 0x80062DDC by 8 between 0x40 and 0x100 (setting 0x800B4E01 and
 * the redraw flags 0x800B6080 at the ends), left and right move
 * 0x80062DE0 by 8 between 0x10 and 0xDF */
void n_tl_80077E34(void) {
    const u32 pad = MEM_R32(0x800B4B94u);
    V0 = pad;
    if (pad & 0x2000) {
        const u32 v = MEM_R32(0x80062DDCu);
        MEM_W32(0x80062DDCu, v + 8);
        if (!((s32)v < 249)) {
            MEM_W8(0x800B4E01u, 0xFF);
            MEM_W32(0x80062DDCu, 0x100);
            MEM_W32(0x800B6080u, MEM_R32(0x800B6080u) | 4);
        }
    }
    if (pad & 0x8000) {
        const u32 v = MEM_R32(0x80062DDCu);
        MEM_W32(0x80062DDCu, v - 8);
        if ((s32)v < 72) {
            MEM_W8(0x800B4E01u, 0);
            MEM_W32(0x80062DDCu, 0x40);
            MEM_W32(0x800B6080u, MEM_R32(0x800B6080u) | 8);
        }
    }
    if (pad & 0x4000) {
        u32 v = MEM_R32(0x80062DE0u);
        if (!((s32)v < 215)) v = 0xD7;
        MEM_W32(0x80062DE0u, v + 8);
    }
    if (pad & 0x1000) {
        u32 v = MEM_R32(0x80062DE0u);
        if (!(0x18 < (s32)v)) v = 0x18;
        MEM_W32(0x80062DE0u, v - 8);
        V0 = 0x80060000u;
    }
}

/* 800848BC: the absolute angle (gte_ratan2) of the point A1 (x at +0, z
 * at +8) as seen from the object A0 (+0x18, +0x20) in the frame given by
 * the two words left at sp+0x10 / sp+0x18 of its (unoptimised) frame */
void n_tl_800848BC(void) {
    FRAME(0x40);
    const u32 fp0 = R[30], a = A0, b = A1;
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, fp0);
    R[30] = sp;
    MEM_W32(sp + 0x40, a);
    MEM_W32(sp + 0x44, b);
    MEM_W16(sp + 0x20, MEM_R16(b) - MEM_R16(a + 0x18));
    MEM_W16(sp + 0x22, MEM_R16(b + 8) - MEM_R16(a + 0x20));
    const u32 dx = (u32)(s32)(s16)MEM_R16(sp + 0x20), dz = (u32)(s32)(s16)MEM_R16(sp + 0x22);
    R[6] = dx * MEM_R32(sp + 0x10);
    MEM_W32(sp + 0x30, R[6]);
    MEM_W32(sp + 0x24, R[6] + dz * MEM_R32(sp + 0x18));
    R[6] = dx * MEM_R32(sp + 0x18);
    MEM_W32(sp + 0x30, R[6]);
    MEM_W32(sp + 0x28, R[6] - dz * MEM_R32(sp + 0x10));
    V0 = gcall_ra(0x80084994u, 0x8002BB48u, MEM_R32(sp + 0x28), MEM_R32(sp + 0x24), R[6], A3);
    MEM_W32(sp + 0x24, V0);
    R[3] = (s32)V0 < 0 ? 0u - V0 : V0;
    V0 = R[3];
    R[30] = fp0;
}

/* 80087818: whether the player (0x800A85D8 / 0x800A85E0) is inside an
 * active area trigger (kinds 2 and 3 of the room's 36-byte list at
 * 0x800AB52C, count at +0x1C) with id A0: within its radius (+0x1E) and
 * not outside its shape (trigger_Outside) */
void n_tl_80087818(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], s5 = R[21];
    MEM_W32(sp + 0x14, s1); R[17] = MEM_R32(0x800AB52Cu);
    MEM_W32(sp + 0x24, s5); R[21] = A0;
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x20, s4);
    MEM_W32(sp + 0x1C, s3);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x10, s0);
    R[19] = (u32)(s32)(s16)MEM_R16(R[17] + 0x1C);
    R[18] = 0;
    V0 = 0;
    if ((s32)R[19] > 0) {
        R[20] = 0x800A85C0u;
        R[16] = R[17] + 0x1E;
        for (;;) {
            if (MEM_R16(R[17]) - 2 < 2) {
                const u32 id = (u32)(s32)(s16)MEM_R16(R[16] + 4);
                if (id != 0 && id == R[21]) {
                    const u32 dx = MEM_R32(R[20] + 0x18) - MEM_R32(R[16] - 0x1A);
                    const u32 dz = MEM_R32(R[20] + 0x20) - MEM_R32(R[16] - 0x12);
                    V0 = gcall_ra(0x800878C8u, 0x8002A3D8u, dx * dx + dz * dz, R[5], R[6], R[7]);
                    if ((s32)V0 < (s32)(s16)MEM_R16(R[16])) {
                        V0 = gcall_ra(0x800878E4u, 0x80079C4Cu, R[17], R[5], R[6], R[7]);
                        R[18] += 1;
                        if (V0 == 0) { V0 = 1; break; }
                        goto next;
                    }
                }
            }
            R[18] += 1;
        next:
            R[16] += 0x24;
            V0 = (s32)R[18] < (s32)R[19];
            R[17] += 0x24;
            if (V0 == 0) break;
            LOOP_POLL(0x80087900u);
        }
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4; R[21] = s5;
}

/* 80079918: whether the player is behind the object A0: a step of 0x78
 * along its facing moves its look point (+0x1B8..+0x1C0), it turns a
 * quarter (its yaw +0x1C6 is left turned), and the side of the line from
 * there 0x64 along the new facing the player is on (geom_SideOfLine) */
void n_tl_80079918(void) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x30, s0); R[16] = e;
    MEM_W32(sp + 0x34, s1); R[17] = e + 0x1C4;
    MEM_W32(sp + 0x38, R[31]);
    gcall_ra(0x80079940u, 0x8006F7A8u, e + 0x1C4, sp + 0x10, 0x78, A3);
    R[17] = sp + 0x20;
    MEM_W32(e + 0x1B8, MEM_R32(e + 0x1B8) + MEM_R32(sp + 0x10));
    MEM_W32(e + 0x1BC, MEM_R32(e + 0x1BC) + MEM_R32(sp + 0x14));
    MEM_W16(e + 0x1C6, (MEM_R16(e + 0x1C6) + 0x400) & 0xFFF);
    R[7] = MEM_R32(sp + 0x18);
    MEM_W32(e + 0x1C0, MEM_R32(e + 0x1C0) + R[7]);
    gcall_ra(0x80079994u, 0x8006F7A8u, e + 0x1C4, sp + 0x20, 0x64, R[7]);
    MEM_W32(sp + 0x10, MEM_R32(e + 0x1B8));
    MEM_W32(sp + 0x14, MEM_R32(e + 0x1BC));
    MEM_W32(sp + 0x18, MEM_R32(e + 0x1C0));
    MEM_W32(sp + 0x20, MEM_R32(sp + 0x20) + MEM_R32(e + 0x1B8));
    MEM_W32(sp + 0x24, MEM_R32(sp + 0x24) + MEM_R32(e + 0x1BC));
    R[8] = MEM_R32(e + 0x1C0);
    MEM_W32(sp + 0x28, MEM_R32(sp + 0x28) + R[8]);
    V0 = gcall_ra(0x80079A00u, 0x8007C04Cu, sp + 0x10, R[17], MEM_R32(0x800A85D8u), MEM_R32(0x800A85E0u));
    V0 >>= 31;
    R[16] = s0; R[17] = s1;
}

/* 8008B288: a script step (A0: the script pointer at +0, phase +4,
 * count +0xA): every 30 frames of the count (from the step's +0xA) the
 * actor (script_FindActor by +2) is hit (fx_Hit, kind 6) at the step's
 * point (+4, +6, +8); when the count runs out the script moves on 12 */
void n_tl_8008B288(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], p = A0;
    MEM_W32(sp + 0x1C, s1); R[17] = p;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s0);
    const s32 st = (s16)MEM_R16(p + 4);
    if (st == 0) {
        R[3] = MEM_R16(p + 4) + 1;
        V0 = MEM_R16(MEM_R32(p) + 0xA);
        MEM_W16(p + 4, R[3]);
        MEM_W16(p + 0xA, V0);
    } else if (st != 1) {
        goto next;
    }
    {
        const s32 k = (s32)(s16)MEM_R16(p + 0xA) - 1;
        if (k % 30 == 0) {
            R[16] = MEM_R32(0x800AB510u);
            const u32 i = gcall_ra(0x8008B32Cu, 0x800892D8u, (u32)(s32)(s16)MEM_R16(MEM_R32(p) + 2), A1, A2, A3);
            if ((s32)i >= 0) {
                R[16] += i * 0x8C4;
                const u32 s = MEM_R32(p);
                MEM_W32(sp + 0x10, 6);
                gcall_ra(0x8008B36Cu, 0x80099068u, R[16] + 0x180, (u32)(s32)(s16)MEM_R16(s + 4),
                         (u32)(s32)(s16)MEM_R16(s + 6), (u32)(s32)(s16)MEM_R16(s + 8));
            }
        }
        V0 = MEM_R16(p + 0xA) - 1;
        MEM_W16(p + 0xA, V0);
        if ((s32)(V0 << 16) > 0) { V0 = 1; goto out; }
    }
next:
    R[3] = MEM_R32(p) + 0xC;
    V0 = 0;
    MEM_W32(p, R[3]);
out:
    R[16] = s0; R[17] = s1;
}

/* 800867F8: a script step that moves the camera: the current camera
 * (0x800A85C0: position +0x18..+0x20, angles +0x44..+0x48, and the six
 * words at 0x800B3EE8) is kept in the script block (+0x2C..+0x50) and
 * the new one read from the step; the script moves on 0x1A */
void n_tl_800867F8(void) {
    const u32 cam = 0x800A85C0u, v = 0x800B3EE8u, p = A0;
    R[5] = MEM_R32(p);
    MEM_W16(p + 0x2C, MEM_R16(cam + 0x18));
    MEM_W16(p + 0x2E, MEM_R16(cam + 0x1C));
    MEM_W16(p + 0x30, MEM_R16(cam + 0x20));
    MEM_W16(p + 0x34, MEM_R16(cam + 0x44));
    MEM_W16(p + 0x36, MEM_R16(cam + 0x46));
    MEM_W16(p + 0x38, MEM_R16(cam + 0x48));
    for (u32 i = 0; i < 0x18; i += 4) MEM_W32(p + 0x3C + i, MEM_R32(v + i));
    MEM_W32(cam + 0x18, (u32)(s32)(s16)MEM_R16(R[5] + 2));
    MEM_W32(cam + 0x1C, (u32)(s32)(s16)MEM_R16(MEM_R32(p) + 4));
    MEM_W32(cam + 0x20, (u32)(s32)(s16)MEM_R16(MEM_R32(p) + 6));
    MEM_W16(cam + 0x44, MEM_R16(MEM_R32(p) + 8));
    MEM_W16(cam + 0x46, MEM_R16(MEM_R32(p) + 0xA));
    MEM_W16(cam + 0x48, MEM_R16(MEM_R32(p) + 0xC));
    for (u32 i = 0; i < 0x14; i += 4) MEM_W32(v + i, (u32)(s32)(s16)MEM_R16(MEM_R32(p) + 0xE + (i >> 1)));
    R[3] = (u32)(s32)(s16)MEM_R16(MEM_R32(p) + 0x18);
    MEM_W16(0x800A865Cu, 0);
    MEM_W32(v + 0x14, R[3]);
    MEM_W32(p, MEM_R32(p) + 0x1A);
    R[6] = v; R[7] = 0x800B0000u; R[4] = p;
    V0 = 0;
}

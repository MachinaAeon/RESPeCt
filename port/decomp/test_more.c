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

/* 800A0430: a spark: a HUD effect slot (hud_AllocPanel) of the 68-byte
 * table at 0x800C09D8 (kept at 0x800C39A8) with the sprite at 0x800A7088
 * at (A0 / 4, A1, A2 / 16), a random life (10..14) and size (0x60..0x9F),
 * animated (hud_StartAnimA from 0x800A8250) and run by 0x800A0568 */
void n_tl_800A0430(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 x = A0, y = A1, z = A2;
    MEM_W32(sp + 0x14, s1); R[17] = x;
    MEM_W32(sp + 0x1C, s3); R[19] = y;
    MEM_W32(sp + 0x18, s2); R[18] = z;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x10, s0);
    V0 = gcall_ra(0x800A0458u, 0x80092E3Cu, x, y, z, A3);
    const u32 i = (u32)(s32)(s16)V0;
    R[4] = i << 4;
    V0 = 0xFFFFFFFFu;
    if (i == V0) goto out;
    {
        const u32 p = 0x800C09D8u + i * 68;
        R[16] = 0x800C0000u;
        MEM_W32(0x800C39A8u, p);
        MEM_W16(p + 0x1C, MEM_R16(p + 0x1C) | 0x40C);
        gcall_ra(0x800A04A0u, 0x800945B4u, p, 0x800A7088u, R[6], R[7]);
        R[3] = MEM_R32(0x800C39A8u);
        MEM_W16(R[3] + 0x10, (u32)((s32)x / 4));
        MEM_W16(R[3] + 0x12, y);
        MEM_W16(R[3] + 0x18, (u32)((s32)z / 16));
        V0 = gcall_ra(0x800A04D4u, 0x80011570u, R[4], R[5], (s32)z < 0 ? z + 0xF : z, R[7]);
        MEM_W16(MEM_R32(0x800C39A8u) + 0x30, (u32)((s32)V0 % 5) + 0xA);
        V0 = gcall_ra(0x800A050Cu, 0x80011570u, R[4], R[5], R[6], R[7]);
        R[5] = MEM_R32(0x800C39A8u);
        MEM_W16(R[5] + 0x34, (u32)((s32)V0 % 64) + 0x60);
        gcall_ra(0x800A053Cu, 0x800947D4u, 0x800A8250u, R[5], R[6], R[7]);
        V0 = 0x800A0568u;
        MEM_W32(MEM_R32(0x800C39A8u) + 0x3C, V0);
    }
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 8008ABAC: a script step that glides the camera (0x800BB4D0 +0x18..
 * +0x20) to the step's point (+2, +6, +0xA) over its frame count (+0xE),
 * a share of the remaining distance (+0xC..+0x10) a frame; 2 when done
 * (the script moves on 16), else 1 */
void n_tl_8008ABAC(void) {
    const u32 p = A0, c = 0x800BB4D0u;
    R[7] = p;
    const s32 st = (s16)MEM_R16(p + 4);
    if (st == 0) {
        const u32 s = MEM_R32(p);
        MEM_W16(p + 0xC, MEM_R16(s + 2) - MEM_R16(c + 0x18));
        MEM_W16(p + 0xE, MEM_R16(s + 6) - MEM_R16(c + 0x1C));
        MEM_W16(p + 0x10, MEM_R16(s + 0xA) - MEM_R16(c + 0x20));
        R[3] = MEM_R32(p);
        MEM_W16(p + 4, MEM_R16(p + 4) + 1);
        MEM_W16(p + 0xA, MEM_R16(R[3] + 0xE));
    } else if (st != 1) {
        goto next;
    }
    for (u32 k = 0; k < 3; k++) {
        rt_div((u32)(s32)(s16)MEM_R16(p + 0xC + 2 * k), (u32)(s32)(s16)MEM_R16(p + 0xA));
        MEM_W32(c + 0x18 + 4 * k, MEM_R32(c + 0x18 + 4 * k) + LO);
    }
    rt_div((u32)(s32)(s16)MEM_R16(p + 0xC), (u32)(s32)(s16)MEM_R16(p + 0xA));
    R[3] = LO;
    rt_div((u32)(s32)(s16)MEM_R16(p + 0xE), (u32)(s32)(s16)MEM_R16(p + 0xA));
    R[6] = LO;
    rt_div((u32)(s32)(s16)MEM_R16(p + 0x10), (u32)(s32)(s16)MEM_R16(p + 0xA));
    R[5] = LO;
    R[4] = MEM_R16(p + 0xA) - 1;
    MEM_W16(p + 0xA, R[4]);
    MEM_W16(p + 0xC, MEM_R16(p + 0xC) - R[3]);
    MEM_W16(p + 0xE, MEM_R16(p + 0xE) - R[6]);
    R[3] = MEM_R16(p + 0x10) - R[5];
    MEM_W16(p + 0x10, R[3]);
    R[4] <<= 16;
    if ((s32)R[4] > 0) { V0 = 1; return; }
next:
    R[3] = MEM_R32(p) + 0x10;
    V0 = 2;
    MEM_W32(p, R[3]);
}

/* 80078EEC: turn the vector A1 by the angles A0 with an extra A2 x 4 about
 * z (gte_RotMatrix from the identity at 0x80065B90, gte_RotTrans), then
 * scale it to a quarter, rounding each part to nearest */
void n_tl_80078EEC(void) {
    FRAME(0x50);
    const u32 s0 = R[16], s1 = R[17], ang = A0, v = A1;
    MEM_W32(sp + 0x44, s1); R[17] = v;
    MEM_W32(sp + 0x40, s0); R[16] = sp + 0x10;
    MEM_W32(sp + 0x48, R[31]);
    R[10] = 0x80065B90u;
    for (u32 i = 0; i < 0x20; i += 4) MEM_W32(sp + 0x10 + i, MEM_R32(R[10] + i));
    R[7] = MEM_R32(R[10] + 0x18); R[8] = MEM_R32(R[10] + 0x1C); R[9] = MEM_R32(R[10] + 0x14);
    MEM_W16(sp + 0x30, 0);
    MEM_W16(sp + 0x32, 0);
    MEM_W16(sp + 0x34, A2 << 2);
    gcall_ra(0x80078F64u, 0x8002AA68u, ang, sp + 0x10, A2 << 2, R[7]);
    gcall_ra(0x80078F6Cu, 0x8002A778u, sp + 0x10, R[5], R[6], R[7]);
    gcall_ra(0x80078F74u, 0x8002A7A8u, sp + 0x10, R[5], R[6], R[7]);
    gcall_ra(0x80078F84u, 0x8002A958u, sp + 0x30, v, sp + 0x38, R[7]);
    MEM_W16(sp + 0x30, ((s32)MEM_R32(v) >> 1) & 0xF);
    MEM_W16(sp + 0x32, ((s32)MEM_R32(v + 4) >> 1) & 0xF);
    MEM_W16(sp + 0x34, ((s32)MEM_R32(v + 8) >> 1) & 0xF);
    {
        const u32 x = MEM_R32(v), z = MEM_R32(v + 8);
        MEM_W32(v, (u32)((s32)x >> 2));
        const u32 y = MEM_R32(v + 4);
        R[3] = (u32)((s32)z >> 2);
        MEM_W32(v + 8, R[3]);
        MEM_W32(v + 4, (u32)((s32)y >> 2));
    }
    if (!((s16)MEM_R16(sp + 0x30) < 8)) MEM_W32(v, MEM_R32(v) + 1);
    if (!((s16)MEM_R16(sp + 0x32) < 8)) MEM_W32(v + 4, MEM_R32(v + 4) + 1);
    V0 = (s16)MEM_R16(sp + 0x34) < 8;
    if (V0 == 0) { V0 = MEM_R32(v + 8) + 1; MEM_W32(v + 8, V0); }
    R[16] = s0; R[17] = s1;
}

/* 80091368: the height range of the floor grid (0x800A89B0: cells at +0,
 * the row base at +4) under the rows from the table 0x800BCFC8 (6 bytes
 * a row) picked by the two bytes at 0x800BCFB8: the lowest and highest
 * of each cell's two words over four columns, to A0..A3 */
void n_tl_80091368(void) {
    const u32 o0 = A0, o1 = A1, o2 = A2, o3 = A3;
    u32 mna = 0x7FFFFFFFu, mxa = 0x80000001u, mnb = 0x7FFFFFFFu, mxb = 0x80000001u;
    const u32 t = 0x800BCFC8u, g = MEM_R32(0x800A89B0u);
    const u32 i1 = (u32)(s32)(s8)MEM_R8(0x800BCFB9u), i0 = (u32)(s32)(s8)MEM_R8(0x800BCFB8u);
    const u32 base = MEM_R8(g + 4), arr = MEM_R32(g);
    u32 row = MEM_R16(t + i1 * 6) - base;
    const u32 lo = MEM_R16(t + i0 * 6) - base;
    V0 = (s32)(lo << 16) < (s32)(row << 16);
    if (V0 == 0) {
        const s32 last = (s16)lo;
        for (;;) {
            const u32 r5 = (u32)((s32)(row << 19) >> 16);
            for (u32 j = 0; j < 4; j++) {
                const u32 a = ((j << 1) + r5) * 4 + arr;
                const u32 v = MEM_R32(a);
                if ((s32)v < (s32)mna) mna = v;
                else if ((s32)mxa < (s32)v) mxa = v;
                const u32 w = MEM_R32(a + 4);
                if ((s32)w < (s32)mnb) mnb = w;
                else if ((s32)mxb < (s32)w) mxb = w;
                if (j < 3) LOOP_POLL(0x800914A4u);
            }
            row += 1;
            V0 = last < (s32)(s16)row;
            if (V0 != 0) break;
            LOOP_POLL(0x800914C0u);
        }
    }
    MEM_W32(o0, mna);
    MEM_W32(o1, mxa);
    MEM_W32(o2, mnb);
    MEM_W32(o3, mxb);
}

/* 8008B3AC: a script step that sets an effect's three corner points
 * (0x800BB2E0, 80 bytes each, by +2: +0x18..+0x20 from the step's
 * +4..+0xE) and, every 30 frames of the count (+0x10), hits it (fx_Hit,
 * kind 6); 2 when done (the script moves on 18), else 1 */
void n_tl_8008B3AC(void) {
    FRAME(0x20);
    const u32 s0 = R[16], p = A0, fx = 0x800BB2E0u;
    MEM_W32(sp + 0x18, s0); R[16] = p;
    MEM_W32(sp + 0x1C, R[31]);
    const s32 st = (s16)MEM_R16(p + 4);
    if (st == 0) {
        R[3] = MEM_R16(MEM_R32(p) + 0x10);
        MEM_W16(p + 4, MEM_R16(p + 4) + 1);
        MEM_W16(p + 0xA, R[3]);
        for (u32 k = 0; k < 3; k++) {
            const u32 s = MEM_R32(p);
            const u32 e = fx + (u32)(s32)(s16)MEM_R16(s + 2) * 80;
            const u32 hi = (u32)(s32)(s16)MEM_R16(s + 6 + 4 * k), lo = (u32)(s32)(s16)MEM_R16(s + 4 + 4 * k);
            MEM_W32(e + 0x18 + 4 * k, lo | (hi << 16));
        }
    } else if (st != 1) {
        goto next;
    }
    {
        const s32 k = (s32)(s16)MEM_R16(p + 0xA) - 1;
        R[5] = 0;
        if (k % 30 == 0) {
            MEM_W32(sp + 0x10, 6);
            gcall_ra(0x8008B500u, 0x80099068u, fx + (u32)(s32)(s16)MEM_R16(MEM_R32(p) + 2) * 80, 0, 0, 0);
        }
        V0 = MEM_R16(p + 0xA) - 1;
        MEM_W16(p + 0xA, V0);
        if ((s32)(V0 << 16) > 0) { V0 = 1; goto out; }
    }
next:
    R[3] = MEM_R32(p) + 0x12;
    V0 = 2;
    MEM_W32(p, R[3]);
out:
    R[16] = s0;
}

/* 8008A9E0: as 8008ABAC, gliding the camera to the step's point (+6,
 * +0xA, +0xE) over +0x12 frames while turning it by the step's +2 and +4
 * each frame (0x800BB564, 0x800BB516); the script moves on 20 */
void n_tl_8008A9E0(void) {
    const u32 p = A0, c = 0x800BB4D0u;
    R[7] = p;
    const s32 st = (s16)MEM_R16(p + 4);
    if (st == 0) {
        const u32 s = MEM_R32(p);
        MEM_W16(p + 0xC, MEM_R16(s + 6) - MEM_R16(c + 0x18));
        MEM_W16(p + 0xE, MEM_R16(s + 0xA) - MEM_R16(c + 0x1C));
        MEM_W16(p + 0x10, MEM_R16(s + 0xE) - MEM_R16(c + 0x20));
        R[3] = MEM_R32(p);
        MEM_W16(p + 4, MEM_R16(p + 4) + 1);
        MEM_W16(p + 0xA, MEM_R16(R[3] + 0x12));
    } else if (st != 1) {
        goto next;
    }
    MEM_W16(0x800BB564u, (MEM_R16(0x800BB564u) + MEM_R16(MEM_R32(p) + 2)) & 0xFFF);
    MEM_W16(c + 0x46, (MEM_R16(c + 0x46) + MEM_R16(MEM_R32(p) + 4)) & 0xFFF);
    for (u32 k = 0; k < 3; k++) {
        rt_div((u32)(s32)(s16)MEM_R16(p + 0xC + 2 * k), (u32)(s32)(s16)MEM_R16(p + 0xA));
        MEM_W32(c + 0x18 + 4 * k, MEM_R32(c + 0x18 + 4 * k) + LO);
    }
    rt_div((u32)(s32)(s16)MEM_R16(p + 0xC), (u32)(s32)(s16)MEM_R16(p + 0xA));
    R[5] = LO;
    rt_div((u32)(s32)(s16)MEM_R16(p + 0xE), (u32)(s32)(s16)MEM_R16(p + 0xA));
    R[4] = LO;
    rt_div((u32)(s32)(s16)MEM_R16(p + 0x10), (u32)(s32)(s16)MEM_R16(p + 0xA));
    R[6] = LO;
    MEM_W16(p + 0xC, MEM_R16(p + 0xC) - R[5]);
    MEM_W16(p + 0xE, MEM_R16(p + 0xE) - R[4]);
    V0 = MEM_R16(p + 0x10) - R[6];
    R[3] = MEM_R16(p + 0xA) - 1;
    MEM_W16(p + 0x10, V0);
    MEM_W16(p + 0xA, R[3]);
    R[3] <<= 16;
    if ((s32)R[3] > 0) { V0 = 1; return; }
next:
    R[3] = MEM_R32(p) + 0x14;
    V0 = 2;
    MEM_W32(p, R[3]);
}

/* 8009D460: a thrown object's frame (the current HUD effect slot at
 * 0x800C39A8): on its first flight it checks for a hit within 0x140
 * (proj_HitRoomObject, reach 0x578): an enemy hit (enemy_AddHit, 5, by
 * the hit part) gets a spark (fx_Spark) at the contact; it animates
 * (hud_AnimLoopA), falls (+0x12 by the speed +0x28, gaining 3 a frame,
 * landing at 0), and after 10 frames shrinks (+0x34) until it's done */
void n_tl_8009D460(void) {
    FRAME(0x68);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    MEM_W32(sp + 0x5C, s3); R[19] = 0x800C0000u;
    MEM_W32(sp + 0x64, R[31]);
    MEM_W32(sp + 0x60, s4);
    MEM_W32(sp + 0x58, s2);
    MEM_W32(sp + 0x54, s1);
    MEM_W32(sp + 0x50, s0);
    R[4] = sp + 0x48;
    if ((s16)MEM_R16(MEM_R32(0x800C39A8u) + 0x2C) == 0) {
        MEM_W32(sp + 0x20, 0xFFFFFEC0u);
        MEM_W32(sp + 0x1C, 0xFFFFFEC0u);
        MEM_W32(sp + 0x18, 0xFFFFFEC0u);
        MEM_W32(sp + 0x30, 0x140);
        MEM_W32(sp + 0x2C, 0x140);
        MEM_W32(sp + 0x28, 0x140);
        MEM_W32(sp + 0x10, 1);
        R[16] = gcall_ra(0x8009D4CCu, 0x8009C97Cu, sp + 0x48, sp + 0x38, sp + 0x18, 0x578);
        if (R[16] != 0) {
            R[16] -= 1;
            R[20] = 0x800B0000u;
            R[18] = (u32)((s32)R[16] / 16) * 0x8C4;
            gcall_ra(0x8009D51Cu, 0x800710FCu, MEM_R32(0x800AB510u) + R[18], 5, R[16] & 0xF, 0);
            const u32 h = MEM_R32(sp + 0x48);
            R[17] = MEM_R32(0x800C39A8u);
            const u32 x = MEM_R32(h + 0x38) + MEM_R32(sp + 0x38);
            const u32 y = MEM_R32(h + 0x3C) + MEM_R32(sp + 0x3C);
            const u32 z = MEM_R32(h + 0x40) + MEM_R32(sp + 0x40);
            MEM_W32(sp + 0x10, MEM_R32(0x800AB510u) + R[18]);
            gcall_ra(0x8009D560u, 0x80098608u, x, y, z, 0);
            MEM_W32(0x800C39A8u, R[17]);
        }
    }
    gcall_ra(0x8009D56Cu, 0x800940C4u, R[4], R[5], R[6], R[7]);
    {
        const u32 q = MEM_R32(0x800C39A8u);
        R[6] = q;
        const u32 y = (u32)(s32)(s16)MEM_R16(q + 0x12);
        R[5] = y;
        if ((s32)y < 0) {
            R[3] = MEM_R16(q + 0x30) + 3;
            const u32 v = MEM_R16(q + 0x28) + R[3];
            R[5] = y - (u32)(s32)(s16)MEM_R16(q + 0x28);
            MEM_W16(q + 0x28, v);
            MEM_W16(q + 0x12, v + R[5]);
            MEM_W16(q + 0x30, R[3]);
            if (!((s32)((v + R[5]) << 16) < 0)) {
                MEM_W16(q + 0x12, 0);
                MEM_W16(q + 0x28, 0u - R[5]);
            }
        }
    }
    {
        R[3] = MEM_R32(0x800C39A8u);
        V0 = MEM_R16(R[3] + 0x2C) + 1;
        MEM_W16(R[3] + 0x2C, V0);
        if (!((s16)V0 < 11)) {
            V0 = MEM_R16(R[3] + 0x34) + 0xFFFFFFE7u;
            MEM_W16(R[3] + 0x34, V0);
            if ((V0 & 0xFFFF) < 0x33) MEM_W16(R[3] + 0x1C, 1);
        }
        V0 = 1;
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

/* the high word of a signed 32x32 product (the game's divide-by-constant
 * sequences leave it in a register that is passed on) */
static u32 tm_mulhi(u32 a, u32 b) { return (u32)(((int64_t)(s32)a * (s32)b) >> 32); }

/* 80099554: eight bits of debris round the object A0: each a HUD effect
 * slot (hud_AllocPanel) with the sprite at 0x800A6F5C a little in front
 * (+0xE + 2), scattered up to 600 off its x and z (+0x18, +0x20) at its
 * height (+0x1C), sized 0xC0..0x227, animated from 0x800A7578 and run by
 * 0x8009414C */
void n_tl_80099554(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], o = A0;
    MEM_W32(sp + 0x1C, s3); R[19] = o;
    MEM_W32(sp + 0x14, s1); R[17] = 0;
    MEM_W32(sp + 0x10, s0); R[16] = 0x800C0000u;
    MEM_W32(sp + 0x20, s4); R[20] = 0x800C09D8u;
    MEM_W32(sp + 0x18, s2); R[18] = 0x1B4E81B5u;
    MEM_W32(sp + 0x24, R[31]);
    for (;;) {
        V0 = gcall_ra(0x80099594u, 0x80092E3Cu, R[4], R[5], R[6], R[7]);
        const u32 i = (u32)(s32)(s16)V0;
        R[4] = i << 4;
        if (i != 0xFFFFFFFFu) {
            const u32 p = R[20] + i * 68;
            MEM_W32(0x800C39A8u, p);
            MEM_W16(p + 0x1C, MEM_R16(p + 0x1C) | 0x41C);
            gcall_ra(0x800995D0u, 0x800945B4u, p, 0x800A6F5Cu, R[6], R[7]);
            R[3] = MEM_R32(0x800C39A8u);
            MEM_W16(R[3] + 0xE, MEM_R16(R[3] + 0xE) + 2);
            u32 r = gcall_ra(0x800995ECu, 0x80011570u, R[4], R[5], R[6], R[7]);
            R[6] = tm_mulhi(r, R[18]);
            u32 v = MEM_R32(o + 0x18) + (u32)((s32)r % 600);
            MEM_W16(MEM_R32(0x800C39A8u) + 0x10, (u32)((s32)v / 4));
            MEM_W16(MEM_R32(0x800C39A8u) + 0x12, MEM_R16(o + 0x1C));
            r = gcall_ra(0x80099644u, 0x80011570u, R[4], R[5], R[6], R[7]);
            R[6] = tm_mulhi(r, R[18]);
            v = MEM_R32(o + 0x20) + (u32)((s32)r % 600);
            MEM_W16(MEM_R32(0x800C39A8u) + 0x18, (u32)((s32)v / 16));
            r = gcall_ra(0x80099694u, 0x80011570u, R[4], R[5], R[6], R[7]);
            R[6] = tm_mulhi(r, 0xB60B60B7u);
            R[5] = (u32)((s32)r / 360) * 3;
            MEM_W16(MEM_R32(0x800C39A8u) + 0x34, (u32)((s32)r % 360) + 0xC0);
            gcall_ra(0x800996E4u, 0x800947D4u, 0x800A7578u, R[5], R[6], R[7]);
            R[3] = MEM_R32(0x800C39A8u);
            V0 = 0x8009414Cu;
            MEM_W32(R[3] + 0x3C, V0);
        }
        R[17] += 1;
        V0 = (s32)R[17] < 8;
        if (V0 == 0) break;
        LOOP_POLL(0x800996FCu);
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

/* 80079728: whether the object A0 can see the player: when the script
 * position (0x800AF530) is under A1 and the angle A2 under 1024 it must
 * first be facing them (0x80079918), then no tall wall (reaching under
 * -1700, the room's 20-byte list at 0x800B60D4, count 0x800B60D0) may
 * cross the line from its look point (+0x1B8 / +0x1C0) to the player */
void n_tl_80079728(void) {
    FRAME(0x50);
    const u32 sv[6] = { R[16], R[17], R[18], R[19], R[20], R[21] };
    const u32 e = A0;
    MEM_W32(sp + 0x34, R[17]); R[17] = 0x800A85D8u;
    MEM_W32(sp + 0x3C, R[19]);
    MEM_W32(sp + 0x48, R[31]);
    MEM_W32(sp + 0x44, R[21]);
    MEM_W32(sp + 0x40, R[20]);
    MEM_W32(sp + 0x38, R[18]);
    MEM_W32(sp + 0x30, R[16]);
    R[18] = MEM_R32(0x800B60D4u);
    R[20] = MEM_R8(0x800B60D0u);
    R[19] = e + 0x1B8;
    if ((s32)MEM_R32(0x800AF530u) < (s32)A1 && (s16)A2 < 1024) {
        V0 = gcall_ra(0x80079790u, 0x80079918u, e, A1, A2, A3);
        if (V0 == 0) { V0 = 0; goto out; }
    }
    R[16] = 0;
    V0 = 1;
    if (R[20] != 0) {
        const u32 px = MEM_R32(R[17]), pz = MEM_R32(R[17] + 8);
        R[13] = R[18] + 0x10;
        for (;;) {
            const u32 x0 = MEM_R32(R[18]), z0 = MEM_R32(R[13] - 0xC), x1 = MEM_R32(R[13] - 8), z1 = MEM_R32(R[13] - 4);
            MEM_W32(sp + 0x10, x0);
            MEM_W32(sp + 0x18, z0);
            MEM_W32(sp + 0x20, x1);
            MEM_W32(sp + 0x28, z1);
            const u32 ex = MEM_R32(R[19]), ez = MEM_R32(R[19] + 8);
            const u32 a = (z1 - z0) * (px - x0) - (x1 - x0) * (pz - z0);
            const u32 b = (z1 - z0) * (ex - x0) - (x1 - x0) * (ez - z0);
            const u32 c = (ez - pz) * (x0 - px) - (ex - px) * (z0 - pz);
            const u32 d = (ez - pz) * (x1 - px) - (ex - px) * (z1 - pz);
            const u32 sa = (s32)a > 0 ? 1 : 0xFFFFFFFFu, sb = (s32)b > 0 ? 1 : 0xFFFFFFFFu;
            const u32 sc = (s32)c > 0 ? 1 : 0xFFFFFFFFu, sd = (s32)d > 0 ? 1 : 0xFFFFFFFFu;
            R[21] = sa * sb;
            if ((s32)R[21] < 0) {
                R[21] = sc * sd;
                if ((s32)R[21] < 0 && (s32)MEM_R32(R[13]) < -1700) { V0 = 0; goto out; }
            }
            R[13] += 0x14;
            R[16] += 1;
            R[18] += 0x14;
            if (!((s32)R[16] < (s32)R[20])) break;
            LOOP_POLL(0x800798E8u);
        }
        V0 = 1;
    }
out:
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5];
}

/* 80077738: the debug pad's screen and view controls (0x800B4B94, the
 * flags 0x800B6080): with flag 0x80 clear and no aim button (8: the aim
 * mode instead), a door cue in rooms 13 / 14, the screen position, the
 * view distance (0x800B3D48: -0x50, -0x96 or 0x3C) and, on button 4,
 * the camera reset (0x800A85B8 0x100); then 0x80077968 */
void n_tl_80077738(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x14, R[31]);
    u32 pad = MEM_R32(0x800B4B94u);
    u32 fl = MEM_R32(0x800B6080u);
    if (fl & 0x80) goto tail;
    if (pad & 8) {
        gcall_ra(0x80077844u, 0x800779DCu, A0, A1, A2, A3);
        pad = MEM_R32(0x800B4B94u);
        goto tail;
    }
    {
        const u32 m = MEM_R16(MEM_R32(0x800A8580u));
        if (((m - 13) & 0xFFFF) < 2 && (MEM_R8(0x800B3CC4u) & 8) && MEM_R16(0x80062E2Eu) == 4) {
            u32 v = 8;
            if (m == 0xE) {
                gcall_ra(0x800777ECu, 0x800805F4u, 1, 3, 0x7F, 0x7F);
                fl = MEM_R32(0x800B6080u);
                v = 5;
            }
            MEM_W16(0x80062E2Eu, v);
        }
    }
    if (!(fl & 0xC)) {
        pad = MEM_R32(0x800B4B94u);
        int set = 0;
        u32 b = 0, f = 0;
        if (pad & 0x2000) { b = 0xFF; f = 4; set = 1; }
        else if (pad & 0x8000) { b = 0; f = 8; set = 1; }
        if (set) {
            MEM_W8(0x800B4E01u, b);
            fl |= f;
            MEM_W32(0x800B6080u, fl);
        }
    }
    {
        const u32 t = MEM_R16(0x80062DBCu);
        if (t & 0x7FFF) {
            fl &= 0xFFFFFFFCu;
            MEM_W32(0x800B6080u, fl);
            MEM_W16(0x80062DBCu, t - 2);
        }
    }
    pad = MEM_R32(0x800B4B94u);
    if (!(fl & 3)) {
        MEM_W32(0x800B3D48u, 0xFFFFFFB0u);
        u32 f = fl | 0x40;
        MEM_W32(0x800B6080u, f);
        if (pad & 0x1000) {
            f = fl | 0x41;
            MEM_W32(0x800B6080u, f);
            if (pad & 0x40) MEM_W32(0x800B3D48u, 0xFFFFFF6Au);
        }
        if (pad & 0x4000) {
            MEM_W32(0x800B3D48u, 0x3C);
            MEM_W32(0x800B6080u, f | 2);
        }
    }
tail:
    if ((pad & 4) && !(MEM_R8(0x800B3CC4u) & 4)) {
        MEM_W32(0x800A85B8u, MEM_R32(0x800A85B8u) | 0x100);
        MEM_W32(0x800A8670u, 0);
    }
    R[3] = pad;
    V0 = gcall_ra(0x80077958u, 0x80077968u, R[4], R[5], R[6], R[7]);
}

/* 80084114: the screen-shake / flash sequence by its step (0x800A28CC,
 * jump table at 0x8006C47C): set up (a cue, the swing +-0x100 at 0x64 a
 * frame), swing the screen offset (0x800A865E) back and forth, narrowing
 * by 16 each time, with a flash on the way out, until it is under 161,
 * then hand over (0x800BB19C) */
void n_tl_80084114(void) {
    FRAME(0x18);
    const u32 fp0 = R[30];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, fp0);
    R[30] = sp;
    const u32 STEP = 0x800A28CCu, DIR = 0x800BB074u, AMP = 0x800BB078u, SPD = 0x800BB07Cu, OFF = 0x800A865Eu;
    V0 = MEM_R32(STEP);
    if (V0 >= 6) goto out;
    R[3] = MEM_R32(0x8006C47Cu + (MEM_R32(STEP) << 2));
    LOOP_POLL(0x80084164u);
    switch (R[3]) {
    case 0x8008416Cu:
        MEM_W32(DIR, 0);
        MEM_W32(AMP, 0x100);
        MEM_W32(SPD, 0x64);
        MEM_W16(OFF, 0);
        MEM_W32(STEP, MEM_R32(STEP) + 1);
        gcall_ra(0x800841C4u, 0x800805F4u, 0, 8, 0x7F, 0x7F);
        MEM_W8(0x80062DECu, 0);
        /* fall through */
    case 0x800841CCu:
        if ((MEM_R32(DIR) & 1) == 0) {
            const u32 v = MEM_R16(OFF) + MEM_R16(SPD);
            MEM_W16(OFF, v);
            if (!((s32)(s16)v < (s32)MEM_R32(AMP))) {
                MEM_W16(OFF, MEM_R16(AMP));
                const u32 m = MEM_R32(AMP) - 0x10;
                MEM_W32(AMP, m);
                if (!((s32)m < 161)) MEM_W32(DIR, MEM_R32(DIR) + 1);
                else MEM_W32(STEP, MEM_R32(STEP) + 1);
            }
            V0 = gcall_ra(0x800842B4u, 0x800825E4u, R[4], R[5], R[6], R[7]);
        } else {
            const u32 v = MEM_R16(OFF) - MEM_R16(SPD);
            MEM_W16(OFF, v);
            V0 = (s32)(0u - MEM_R32(AMP)) < (s32)(s16)v;
            if (V0 == 0) {
                MEM_W16(OFF, 0u - MEM_R16(AMP));
                const u32 m = MEM_R32(AMP) - 0x10;
                MEM_W32(AMP, m);
                if (!((s32)m < 161)) { V0 = MEM_R32(DIR); MEM_W32(DIR, V0 + 1); }
                else { V0 = MEM_R32(STEP); MEM_W32(STEP, V0 + 1); }
            }
        }
        break;
    case 0x8008438Cu:
        if (MEM_R32(0x800BB070u) & 1) {
            MEM_W16(OFF, 0);
            MEM_W32(0x800BB19Cu, 1);
            MEM_W32(STEP, 0);
            V0 = 1;
            MEM_W8(0x80062DECu, V0);
            MEM_W32(0x800BB198u, 0);
        } else {
            MEM_W16(OFF, 0);
            V0 = MEM_R32(STEP);
            MEM_W32(STEP, V0 + 1);
        }
        break;
    case 0x80084404u:
        MEM_W32(0x800BB19Cu, 2);
        V0 = 8;
        MEM_W32(STEP, V0);
        break;
    default:
        break;
    }
out:
    R[30] = fp0;
}

/* 8009A4C0: a burst of 24 sparks round (A0, A1, A2): each a HUD effect
 * slot (hud_AllocPanel; stopping at the first that can't be had) with
 * flags 0x424, a random side, scattered up to 1000 either way in x and z
 * and 40 up, sized 0xC0..0xF7, drifting -30..29 / 0..59 / -30..29 a
 * frame, spun at random, a random frame (0..12, even), run by 0x8009A7D4 */
void n_tl_8009A4C0(void) {
    FRAME(0x38);
    const u32 sv[8] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23] };
    MEM_W32(sp + 0x24, R[21]); R[21] = A0;
    MEM_W32(sp + 0x28, R[22]); R[22] = A1;
    MEM_W32(sp + 0x2C, R[23]); R[23] = A2;
    MEM_W32(sp + 0x18, R[18]); R[18] = 0;
    MEM_W32(sp + 0x10, R[16]); R[16] = 0x800C0000u;
    MEM_W32(sp + 0x20, R[20]); R[20] = 0x10624DD3u;
    MEM_W32(sp + 0x1C, R[19]); R[19] = 0x92492493u;
    MEM_W32(sp + 0x14, R[17]); R[17] = 0x88888889u;
    MEM_W32(sp + 0x30, R[31]);
    MEM_W8(0x800C3A9Au, 0);
    MEM_W8(0x800C3B86u, 0);
#define TM_Q (MEM_R32(0x800C39A8u))
#define TM_RAND(ra) gcall_ra(ra, 0x80011570u, R[4], R[5], R[6], R[7])
    for (;;) {
        V0 = gcall_ra(0x8009A52Cu, 0x80092E3Cu, R[4], R[5], R[6], R[7]);
        const u32 i = (u32)(s32)(s16)V0;
        R[3] = i << 4;
        if (i == 0xFFFFFFFFu) break;
        {
            const u32 p = 0x800C09D8u + i * 68;
            MEM_W32(0x800C39A8u, p);
            MEM_W16(p + 0x1C, MEM_R16(p + 0x1C) | 0x424);
        }
        u32 r = gcall_ra(0x8009A568u, 0x800398A8u, R[4], R[5], R[6], R[7]);
        MEM_W16(TM_Q + 0x22, ((s32)r >> 3) & 1);
        r = TM_RAND(0x8009A57Cu); R[7] = tm_mulhi(r, R[20]);
        MEM_W16(TM_Q + 0x10, (u32)((s32)(R[21] + (u32)((s32)r % 2000) - 1000) / 4));
        r = TM_RAND(0x8009A5CCu); R[7] = tm_mulhi(r, 0x66666667u);
        MEM_W16(TM_Q + 0x12, R[22] + (u32)((s32)r % 40));
        r = TM_RAND(0x8009A608u); R[7] = tm_mulhi(r, R[20]);
        MEM_W16(TM_Q + 0x18, (u32)((s32)(R[23] + (u32)((s32)r % 2000) - 1000) / 16));
        r = TM_RAND(0x8009A658u); R[7] = tm_mulhi(r, R[19]);
        MEM_W16(TM_Q + 0x34, (u32)((s32)r % 56) + 0xC0);
        r = TM_RAND(0x8009A690u); R[7] = tm_mulhi(r, R[17]);
        MEM_W16(TM_Q + 0x2E, (u32)((s32)r % 60) - 30);
        r = TM_RAND(0x8009A6C8u); R[7] = tm_mulhi(r, R[17]);
        MEM_W16(TM_Q + 0x30, (u32)((s32)r % 60));
        r = TM_RAND(0x8009A6FCu); R[7] = tm_mulhi(r, R[17]);
        R[5] = TM_Q;
        MEM_W32(R[5] + 0x3C, 0x8009A7D4u);
        MEM_W16(R[5] + 0x32, (u32)((s32)r % 60) - 30);
        r = TM_RAND(0x8009A740u);
        MEM_W16(TM_Q + 0x24, ((s32)r >> 2) & 0xFFF);
        r = TM_RAND(0x8009A754u);
        MEM_W16(TM_Q + 0x26, ((s32)r >> 2) & 0xFFF);
        r = TM_RAND(0x8009A768u); R[7] = tm_mulhi(r, R[19]);
        R[18] += 1;
        MEM_W16(TM_Q + 0x2C, (u32)((s32)r % 7) << 1);
        V0 = (s32)R[18] < 24;
        if (V0 == 0) break;
        LOOP_POLL(0x8009A7A0u);
    }
#undef TM_Q
#undef TM_RAND
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3];
    R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6]; R[23] = sv[7];
}

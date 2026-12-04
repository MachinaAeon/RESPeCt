/* More of the zombie program (ENEMPROG 50, slot B; ENEMPROG 34 is the
 * same code for slot A): small functions not reached by the eq scenarios,
 * each checked on its own against the translation on a save with the
 * program loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* animation / sound ids */
void n_e50_80101274(void) { V0 = 0x10; }
void n_e50_80101298(void) { V0 = 0x2F; }
void n_e50_801012A0(void) { V0 = 0x11; }
void n_e50_801012A8(void) { V0 = 0x800E; }
void n_e50_801012B0(void) { V0 = 0xF; }
void n_e50_801012B8(void) { V0 = 0xE; }
/* returns its second argument */
void n_e50_80101D3C(void) { V0 = A1; }
void n_e50_801012C0(void) { V0 = A1; }
/* empty */
void n_e50_80103498(void) { }
void n_e50_80103F6C(void) { }
/* the zombie's +0x85E short */
void n_e50_80101268(void) { V0 = (u32)(s32)(s16)MEM_R16(A0 + 0x85E); }
/* +0x316 set to 1 */
void n_e50_801040FC(void) { V0 = 1; MEM_W16(A0 + 0x316, V0); }
/* 0x2F when +0x320 has bit 7, else 0x8010 */
void n_e50_8010127C(void) {
    R[3] = MEM_R32(A0 + 0x320) & 0x80;
    V0 = 0x2F;
    if (R[3] != 0) { LOOP_POLL(0x80101288u); return; }
    V0 = 0x8010;
}
/* 80103F74: a sound (0x8008035C with 4, 4, 4) */
void n_e50_80103F74(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80103F8Cu, 0x8008035Cu, A0, 4, 4, 4);
}
/* 80102770: past a wall (zombie_CrossedWall against the player) the
 * zombie turns back (0x8007F210), else it avoids walls */
void n_e50_80102770(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    V0 = gcall_ra(0x80102790u, 0x80100AE8u, e + 0x198, 0x800A85D8u, A2, A3);
    if ((s32)V0 < 0) V0 = gcall_ra(0x801027B0u, 0x8007F210u, e, R[5], R[6], R[7]);
    else V0 = gcall_ra(0x801027A0u, 0x80100E24u, e, R[5], R[6], R[7]);
    R[16] = s0;
}
/* 801034A0: a two-step sequence on +0x31C: step 0 sets mode 3; step 1
 * stops the zombie (+0x31E = -1, flags 0x4003, its model's three timers
 * from +0xD6 - 1, state byte 0); else -1 */
void n_e50_801034A0(void) {
    R[3] = (u32)(s32)(s16)MEM_R16(A0 + 0x31C);
    if (R[3] == 0) {
        V0 = MEM_R16(A0 + 0x31C);
        R[3] = 3;
        MEM_W16(A0 + 0x316, R[3]);
    } else if (R[3] == 1) {
        V0 = 0xFFFFFFFFu;
        MEM_W16(A0 + 0x31E, V0);
        V0 = MEM_R32(A0 + 0x320);
        R[3] = MEM_R32(A0 + 0x8BC);
        V0 |= 0x4003;
        MEM_W32(A0 + 0x320, V0);
        V0 = (u32)(s32)(s16)MEM_R16(R[3] + 0xD6) - 1;
        MEM_W32(R[3] + 0xA8, V0);
        MEM_W32(R[3] + 0xA4, V0);
        MEM_W32(R[3] + 0xA0, V0);
        V0 = MEM_R16(A0 + 0x31C);
        MEM_W8(A0, 0);
    } else { V0 = 0xFFFFFFFFu; return; }
    V0++;
    MEM_W16(A0 + 0x31C, V0);
}
/* 80104ADC: the zombie's sound slot (+0x354 into the five at 0x800B3EA8)
 * updated with its position and angle, then freed; a new one claimed
 * from the program's data in the far corner (x < -5215, z >= 7700) */
void n_e50_80104ADC(void) {
    R[5] = A0;
    R[3] = MEM_R32(R[5] + 0x354);
    if ((s32)R[3] >= 0) {
        R[6] = 0x800B3EA8u;
        R[4] = R[3] * 12 + R[6];
        R[3] = (u32)(s32)(s16)MEM_R16(R[4]);
        V0 = 1;
        if (R[3] == V0) MEM_W32(R[5] + 0x19C, (u32)(s32)(s16)MEM_R16(R[4] + 4));
        MEM_W16(MEM_R32(R[5] + 0x354) * 12 + R[6] + 2, MEM_R16(R[5] + 0x198));
        MEM_W16(MEM_R32(R[5] + 0x354) * 12 + R[6] + 6, MEM_R16(R[5] + 0x1A0));
        R[4] = MEM_R32(R[5] + 0x354);
        R[3] = MEM_R16(R[5] + 0x1C6);
        V0 = R[4] * 12 + R[6];
        MEM_W16(V0 + 8, R[3]);
    }
    R[3] = 0x800B3EA8u;
    R[4] = MEM_R32(R[5] + 0x354);
    MEM_W16(R[4] * 12 + R[3], 0);
    V0 = 0xFFFFFFFFu;
    if ((s32)MEM_R32(R[5] + 0x198) < -5215 && !((s32)MEM_R32(R[5] + 0x1A0) < 7700))
        V0 = MEM_R32(MEM_R32(0x80105FBCu) + 0xA4);
    MEM_W32(R[5] + 0x354, V0);
}
/* 80105030: the group's alert state (program data 0x80105FBC +4): while
 * alerted (-50), it ends unless this zombie is near (8007F4E8 < 6001) in
 * certain moves; otherwise once a second a near zombie that sees the
 * player (cone 0x28) raises it on a 1-in-9 roll */
void n_e50_80105030(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0;
    MEM_W32(sp + 0x18, s2); R[18] = 0x80100000u;
    R[3] = MEM_R32(0x80105FBCu);
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x14, s1);
    V0 = MEM_R32(R[3] + 4);
    R[17] = 0xFFFFFFCEu;
    R[16] = e;
    if (V0 == R[17]) {
        if ((MEM_R32(e + 0x320) & 0x40) == 0) goto endalert;
        V0 = gcall_ra(0x80105078u, 0x8007F4E8u, e, A1, A2, A3);
        if (!((s32)V0 < 6001)) goto endalert;
        R[4] = (u32)(s32)(s16)MEM_R16(e + 0x318);
        if (R[4] == 5 || R[4] == 0xB || R[4] == 0xC || R[4] == 0xD) goto endalert;
        V0 = 0x80100000u;
        goto out;
    }
    V0 = MEM_R32(R[3] + 0x9C) + 1;
    MEM_W32(R[3] + 0x9C, V0);
    V0 = (s32)V0 < 60;
    if (V0) goto out;
    MEM_W32(R[3] + 0x9C, 0);
    V0 = MEM_R32(e + 0x320) & 0x40;
    if (V0 == 0) goto out;
    V0 = gcall_ra(0x801050F0u, 0x8007F4E8u, e, A1, A2, A3);
    V0 = (s32)V0 < 6001;
    if (V0 == 0) goto out;
    V0 = gcall_ra(0x80105104u, 0x80100924u, e, 0x28, R[6], R[7]);
    if (V0 == 0) goto out;
    V0 = gcall_ra(0x80105114u, 0x80011570u, R[4], R[5], R[6], R[7]);
    V0 = (s32)(V0 & 0xFF) < 229;
    if (V0) goto out;
    V0 = MEM_R32(0x80105FBCu);
    MEM_W32(V0 + 4, R[17]);
    goto out;
endalert:
    R[3] = MEM_R32(0x80105FBCu);
    V0 = MEM_R32(R[3] + 8);
    MEM_W32(R[3] + 4, V0);
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80102648: the zombie's turn-around: step 0 starts a half turn (0x800)
 * left or right at random when flag 0x20 is set, else looks around
 * (0x8008286C); steps 1 / 2 turn 0x2C a frame until done */
void n_e50_80102648(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    R[3] = (u32)(s32)(s16)MEM_R16(e + 0x31C);
    R[17] = 1;
    if (R[3] == 0) {
        V0 = MEM_R32(e + 0x320) & 0x20;
        R[4] = e + 0x1C4;
        if (V0 == 0) {
            V0 = gcall_ra(0x801026FCu, 0x8008286Cu, R[4], e + 0x87C, (u32)(s32)(s16)MEM_R16(e + 0x866), A3);
        } else {
            V0 = gcall_ra(0x801026B4u, 0x80011570u, R[4], A1, A2, A3) & 1;
            if (V0 == 0) { V0 = 0x800; MEM_W32(e + 0x350, V0); MEM_W16(e + 0x31C, R[17]); }
            else if (V0 == R[17]) { V0 = 0x800; MEM_W32(e + 0x350, V0); V0 = 2; MEM_W16(e + 0x31C, V0); }
        }
    } else if (R[3] == 1 || R[3] == 2) {
        const u32 st = R[3];
        R[3] = MEM_R32(e + 0x350);
        if (R[3] == 0) {
            V0 = MEM_R32(e + 0x320);
            R[3] = 0xFFFFFFDFu;
            MEM_W16(e + 0x31C, 0);
            V0 &= R[3];
            MEM_W32(e + 0x320, V0);
        } else {
            V0 = MEM_R16(e + 0x1C6);
            R[3] -= 0x2C;
            MEM_W32(e + 0x350, R[3]);
            V0 = st == 1 ? V0 + 0x2C : V0 - 0x2C;
            MEM_W16(e + 0x1C6, V0);
        }
    } else V0 = (s32)R[3] < 2 ? 1 : 2;
    R[16] = s0; R[17] = s1;
}

/* More of the licker program (ENEMPROG 53, slot B; ENEMPROG 37 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define LK_ANIMEVENT 0x801004E8u
#define LK_SHOWPARTS 0x801004B4u
#define LK_WORK      0x801078D8u  /* the current licker's work block */

/* empty handlers */
void n_e53_801044A0(void) { }
void n_e53_80104894(void) { }
void n_e53_8010489C(void) { }
void n_e53_801049EC(void) { }
void n_e53_80104DE0(void) { }
void n_e53_80105720(void) { }
void n_e53_80106204(void) { }
void n_e53_8010620C(void) { }
void n_e53_80106704(void) { }

/* 801067E0: set the action phase (+0x316) to 1 */
void n_e53_801067E0(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 8010670C: a reset by step (+0x31C): step 0 zeroes the facing, raises a
 * flag on the model (+0x8BC), clears the part bytes 1..count(+0x28)-1 and
 * moves on; step 2 starts a clip (0x800802C8, 0x13) */
void n_e53_8010670C(void) {
    FRAME(0x18);
    const u32 e = A0;
    MEM_W32(sp + 0x10, R[31]);
    const s32 st = (s16)MEM_R16(e + 0x31C);
    R[5] = 1;
    if (st == 1) { V0 = 1; R[3] = 1; return; }
    if (st < 2) {
        R[3] = 1;
        V0 = 1;
        if (st != 0) return;
        V0 = MEM_R32(e + 0x8BC);
        MEM_W16(e + 0x1C4, 0);
        MEM_W16(e + 0x1C6, 0);
        MEM_W16(e + 0x1C8, 0);
        MEM_W16(V0 + 0xD4, 1);
        u32 i = 1;
        if ((s32)i < (s32)MEM_R8(e + 0x28)) {
            for (;;) {
                MEM_W8(e + i, 0);
                i++;
                if (!((s32)i < (s32)MEM_R8(e + 0x28))) break;
                LOOP_POLL(0x80106788u);
            }
        }
        V0 = MEM_R32(e + 0x320);
        R[3] = MEM_R16(e + 0x31C);
        MEM_W32(e + 0x170, 0);
        V0 |= 2;
        R[3] += 1;
        MEM_W32(e + 0x320, V0);
        MEM_W16(e + 0x31C, R[3]);
        return;
    }
    V0 = 0x1000;
    R[3] = st;
    if (st != 2) return;
    MEM_W32(e + 0x170, 0x1000);
    V0 = MEM_R32(e + 0x320) & 0xFFFFFFFDu;
    R[6] = (u32)(s32)(s16)MEM_R16(e + 0x85E);
    MEM_W32(e + 0x320, V0);
    V0 = gcall_ra(0x801067D0u, 0x800802C8u, e, 0x13, R[6], R[7]);
}

/* the last step shared by several actions: once the clip's event fires,
 * the licker is hidden (+0), flagged done (0x4001) and the step moves on */
static void e53_finish(u32 e, u32 ra) {
    V0 = gcall_ra(ra, LK_ANIMEVENT, e, 1, 1, R[7]);
    if (V0 == 0) return;
    V0 = MEM_R32(e + 0x320);
    R[3] = MEM_R16(e + 0x31C);
    MEM_W8(e, 0);
    V0 |= 0x4001;
    R[3] += 1;
    MEM_W32(e + 0x320, V0);
    MEM_W16(e + 0x31C, R[3]);
}

/* 80104DE8: a two-step action: with hit points (+0x31E) left it waits
 * for the clip's event, plays 3/0x11 and hands back to phase 1; without,
 * it plays the death clip (0x10, 0xB4) and finishes */
void n_e53_80104DE8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    const s32 st = (s16)MEM_R16(e + 0x31C);
    R[3] = st;
    V0 = 1;
    if (st == 0) {
        if ((s16)MEM_R16(e + 0x31E) > 0) {
            V0 = gcall_ra(0x80104E34u, LK_ANIMEVENT, e, 1, 1, R[7]);
            if (V0 != 0) {
                gcall_ra(0x80104E4Cu, 0x8008035Cu, e, 3, 0x11, 2);
                const u32 w = MEM_R32(LK_WORK);
                V0 = (MEM_R32(w + 0xC) | 2) & 0xFFFFFC7Fu;
                MEM_W32(w + 0xC, V0);
                V0 = 1;
                MEM_W16(e + 0x316, V0);
            }
        } else {
            V0 = gcall_ra(0x80104E84u, LK_ANIMEVENT, e, 1, 4, R[7]);
            if (V0 != 0) {
                gcall_ra(0x80104E98u, 0x80080334u, e, 0x10, 0xB4, R[7]);
                MEM_W16(e + 0x862, 0x31);
                V0 = MEM_R32(e + 0x320);
                MEM_W16(e + 0x31C, 1);
                V0 |= 2;
                MEM_W32(e + 0x320, V0);
            }
        }
    } else if (st == 1) {
        e53_finish(e, 0x80104EC4u);
    }
    R[16] = s0;
}

/* 801049F4: rising out of the floor (table at 0x8010011C): lowered 0x640
 * below the floor it climbs 0x320 a frame, shows itself, plays clip 9 and
 * finishes */
void n_e53_801049F4(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    const u32 st = (u32)(s32)(s16)MEM_R16(e + 0x31C);
    R[3] = st;
    if (st >= 6) { V0 = 0x80100000u; R[16] = s0; return; }
    LOOP_POLL(0x80104A2Cu);
    switch (st) {
    case 0:
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
        break;
    case 1:
        R[3] = MEM_R16(e + 0x31C);
        V0 = 0xFFFFF9C0u;
        MEM_W32(e + 0x19C, V0);
        MEM_W16(e + 0x1C4, 0);
        R[3] += 1;
        MEM_W16(e + 0x31C, R[3]);
        break;
    case 2:
        V0 = gcall_ra(0x80104A68u, LK_ANIMEVENT, e, 1, 6, R[7]);
        if (V0 == 0) break;
        V0 = MEM_R16(e + 0x31C);
        MEM_W8(e, 0);
        V0 += 1;
        MEM_W16(e + 0x31C, V0);
        break;
    case 3:
        V0 = MEM_R32(e + 0x19C) + 0x320;
        MEM_W32(e + 0x19C, V0);
        if ((s32)V0 < 0) break;
        R[4] = 0xFFFF7FFFu;
        MEM_W8(e, 1);
        V0 = MEM_R32(e + 0x320);
        R[3] = 0xFFFFFDFFu;
        MEM_W32(e + 0x19C, 0);
        V0 &= R[3];
        R[3] = MEM_R16(e + 0x31C);
        V0 &= R[4];
        MEM_W32(e + 0x320, V0);
        R[3] += 1;
        MEM_W16(e + 0x31C, R[3]);
        break;
    case 4:
        V0 = gcall_ra(0x80104ADCu, LK_ANIMEVENT, e, 1, 1, R[7]);
        if (V0 == 0) break;
        gcall_ra(0x80104AF0u, 0x80080334u, e, 9, 2, R[7]);
        V0 = MEM_R16(e + 0x31C);
        R[3] = MEM_R32(e + 0x320);
        V0 += 1;
        R[3] |= 2;
        MEM_W16(e + 0x31C, V0);
        MEM_W32(e + 0x320, R[3]);
        break;
    case 5:
        e53_finish(e, 0x80104B1Cu);
        break;
    }
    R[16] = s0;
}

/* 801044A8: dropping from the ceiling (table at 0x801000FC): the climb
 * up or down at 0x320 a frame (with the drop sound and the parts shown
 * when coming down from above), a step along its facing, the landing
 * clip, a wait for the support (+0x1D8) to give way, the slide off the
 * wall and the finish */
void n_e53_801044A8(void) {
    FRAME(0x28);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x20, s0); R[16] = e;
    MEM_W32(sp + 0x24, R[31]);
    const u32 st = (u32)(s32)(s16)MEM_R16(e + 0x31C);
    R[3] = st;
    if (st >= 8) { V0 = 0x80100000u; goto out; }
    LOOP_POLL(0x801044E0u);
    switch (st) {
    case 0:
        V0 = gcall_ra(0x801044F8u, LK_ANIMEVENT, e, 1, 2, R[7]);
        if (V0 == 0) goto out;
        V0 = MEM_R16(e + 0x31C);
        MEM_W8(e, 0);
        goto inc;
    case 1: {
        const u32 w = MEM_R32(LK_WORK);
        if (MEM_R32(w + 0xC) & 0x1000) {
            V0 = MEM_R32(e + 0x19C) + 0x320;
            MEM_W32(e + 0x19C, V0);
            R[7] = 0xFFFF0000u;
            if ((s32)V0 >= 2500) {
                MEM_W32(e + 0x19C, 0x9C4);
                MEM_W8(e, 1);
                V0 = MEM_R32(e + 0x320) & 0xFFFFFDFFu & 0xFFFF7FFFu;
                MEM_W32(e + 0x320, V0);
                gcall_ra(0x80104580u, 0x80080334u, e, 0xF, 2, 0xFFFF7FFFu);
                V0 = MEM_R16(e + 0x31C);
                MEM_W16(e + 0x862, 2);
                V0 += 1;
                MEM_W16(e + 0x31C, V0);
                gcall_ra(0x801045A8u, 0x800805F4u, 6, 1, 0x7F, 0x7F);
                gcall_ra(0x801045B8u, 0x8008F5F8u, 0x80062FC0u, 0x34, R[6], R[7]);
            }
            V0 = (s32)MEM_R32(e + 0x19C) < 1001;
            if (V0 != 0) goto out;
            V0 = gcall_ra(0x801045D4u, LK_SHOWPARTS, e, 0, R[6], R[7]);
            goto out;
        }
        V0 = MEM_R32(e + 0x19C) + 0x320;
        MEM_W32(e + 0x19C, V0);
        if ((s32)V0 < 0) goto out;
        MEM_W8(e, 1);
        V0 = MEM_R32(e + 0x320);
        MEM_W32(e + 0x19C, 0);
        V0 = V0 & 0xFFFFFDFFu & 0xFFFF7FFFu;
        MEM_W32(e + 0x320, V0);
        gcall_ra(0x80104628u, 0x80080334u, e, 0xF, 2, 0xFFFF7FFFu);
        V0 = MEM_R16(e + 0x31C);
        MEM_W16(e + 0x862, 2);
        goto inc;
    }
    case 2: {
        MEM_W16(e + 0x1C4, 0);
        gcall_ra(0x8010464Cu, 0x8008286Cu, e + 0x1C4, sp + 0x10, 0xA, R[7]);
        const u32 dx = MEM_R32(sp + 0x10) * 80, dz = MEM_R32(sp + 0x18) * 80;
        MEM_W32(sp + 0x10, dx);
        MEM_W32(sp + 0x18, dz);
        V0 = MEM_R32(e + 0x198) + dx;
        R[3] = MEM_R32(e + 0x1A0);
        MEM_W32(e + 0x198, V0);
        V0 = MEM_R16(e + 0x31C) + 1;
        R[3] += MEM_R32(sp + 0x18);
        MEM_W16(e + 0x31C, V0);
        MEM_W32(e + 0x1A0, R[3]);
        goto out;
    }
    case 3:
        V0 = gcall_ra(0x801046B4u, LK_ANIMEVENT, e, 1, 1, R[7]);
        if (V0 == 0) goto out;
        gcall_ra(0x801046C4u, 0x80080718u, e, 9, R[6], R[7]);
        if ((s16)MEM_R16(e + 0x31E) > 0) {
            const u32 w = MEM_R32(LK_WORK);
            if (MEM_R32(w + 0xC) & 0x1000) {
                V0 = gcall_ra(0x80104700u, 0x8008035Cu, e, 0x12, 0x13, 2);
                goto out;
            }
            gcall_ra(0x80104714u, 0x80080334u, e, 0xE, 2, R[7]);
            V0 = MEM_R16(e + 0x31C);
            goto inc;
        }
        gcall_ra(0x8010472Cu, 0x80080334u, e, 9, 2, R[7]);
        V0 = MEM_R32(e + 0x320);
        MEM_W16(e + 0x31C, 7);
        V0 |= 2;
        MEM_W32(e + 0x320, V0);
        goto out;
    case 4:
        V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(e + 0x1D8) + 0x10);
        if ((s32)V0 > 0) goto out;
        V0 = MEM_R16(e + 0x31C);
        goto inc;
    case 5:
        V0 = MEM_R16(e + 0x31C);
        goto inc;
    case 6: {
        V0 = gcall_ra(0x80104780u, LK_ANIMEVENT, e, 1, 2, R[7]);
        if (V0 == 0) goto out;
        gcall_ra(0x80104794u, 0x8008286Cu, e + 0x1C4, sp + 0x10, 1, R[7]);
        V0 = 0x80100000u;
        if (MEM_R32(sp + 0x10) != 0) {
            V0 = MEM_R32(MEM_R32(LK_WORK) + 0x2C);
            R[8] = MEM_R32(sp + 0x10) * V0;
            MEM_W32(sp + 0x10, R[8]);
        } else if (MEM_R32(sp + 0x18) != 0) {
            V0 = MEM_R32(MEM_R32(LK_WORK) + 0x2C);
            R[8] = MEM_R32(sp + 0x18) * V0;
            MEM_W32(sp + 0x18, R[8]);
        }
        V0 = MEM_R32(e + 0x198) + MEM_R32(sp + 0x10);
        MEM_W32(e + 0x198, V0);
        V0 = MEM_R32(e + 0x1A0) + MEM_R32(sp + 0x18);
        MEM_W32(e + 0x1A0, V0);
        gcall_ra(0x80104824u, 0x8008035Cu, e, 3, 0x11, 2);
        const u32 w = MEM_R32(LK_WORK);
        V0 = (MEM_R32(w + 0xC) | 2) & 0xFFFFFC7Fu;
        MEM_W32(w + 0xC, V0);
        V0 = 1;
        MEM_W16(e + 0x316, V0);
        goto out;
    }
    case 7:
        e53_finish(e, 0x80104860u);
        goto out;
    }
inc:
    V0 += 1;
    MEM_W16(e + 0x31C, V0);
out:
    R[16] = s0;
}

/* the aim at the player from 80105728: the player's position
 * (0x800A8604) pushed 100 ahead (0x8008286C), scaled by 20 and offset by
 * the camera origin (0x800A85C0); the heading to it (0x800849D0) goes to
 * the work block (+0x20, folded to the short way round), the distance
 * (0x8007BDDC) / 20 capped at 0x3FF to +0x18, and 18 turning frames to
 * +0x1C */
static void e53_aim(u32 e, u32 wreg) {
    const u32 sp = R[29];
    R[16] = 0x800A8604u;
    gcall_ra(wreg ? 0x80105814u : 0x801058E8u, 0x8008286Cu, R[16], sp + 0x10, 0xFFFFFF9Cu, R[7]);
    R[16] = 0x800A85C0u;
    const u32 x = MEM_R32(sp + 0x10), z = MEM_R32(sp + 0x18);
    MEM_W32(sp + 0x10, x * 20 + MEM_R32(R[16] + 0x18));
    MEM_W32(sp + 0x18, z * 20 + MEM_R32(R[16] + 0x20));
    V0 = gcall_ra(wreg ? 0x8010585Cu : 0x80105930u, 0x800849D0u, e + 0x180, 0x800A85D8u, z, R[7]);
    if (!wreg) R[16] = 0x80100000u;
    const s32 a = (s16)V0;
    u32 w = MEM_R32(LK_WORK);
    MEM_W32(w + 0x20, a);
    if (a >= 2049) MEM_W32(w + 0x20, (0u - a) & 0xFFF);
    V0 = gcall_ra(wreg ? 0x8010588Cu : 0x80105964u, 0x8007BDDCu, e + 0x198, sp + 0x10, R[6], R[7]);
    const s32 d = (s32)V0 / 20;
    w = MEM_R32(LK_WORK);
    MEM_W32(w + 0x18, d);
    if (d >= 1024) MEM_W32(w + 0x18, 0x3FF);
    V0 = MEM_R32(e + 0x320) | 0x8000;
    R[3] = MEM_R32(LK_WORK);
    MEM_W32(e + 0x320, V0);
    MEM_W32(R[3] + 0x1C, 0x12);
    V0 = MEM_R16(e + 0x1C6) - MEM_R16(R[3] + 0x20);
    MEM_W16(e + 0x1C6, V0);
}

/* the turn toward the aimed heading while frames are left (+0x1C) */
static void e53_turn(u32 e, u32 ra) {
    R[16] = 0x80100000u;
    const u32 w = MEM_R32(LK_WORK);
    V0 = MEM_R32(w + 0x1C);
    if (V0 == 0) return;
    gcall_ra(ra, 0x80100590u, e + 0x1C4, e + 0x87C, 0u - MEM_R32(w + 0x18), R[7]);
    R[3] = MEM_R32(LK_WORK);
    V0 = MEM_R32(R[3] + 0x1C) - 1;
    MEM_W32(R[3] + 0x1C, V0);
}

/* 80105728: turning to face the player from the wall: the clip's event
 * aims at the player (clearing the work block's 0x40 when the licker's
 * 0x40 flag is set), it turns over 18 frames, then waits on the shaft
 * floor (0x3DD) for the player to come within 3000 to grab them */
void n_e53_80105728(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0;
    MEM_W32(sp + 0x24, s1); R[17] = e;
    MEM_W32(sp + 0x20, s0); R[16] = 1;
    MEM_W32(sp + 0x2C, R[31]);
    MEM_W32(sp + 0x28, s2);
    const s32 st = (s16)MEM_R16(e + 0x31C);
    const u32 c = MEM_R16(e + 0x31C);
    R[3] = st;
    if (st == 0 || st == 1) {
        if (st == 0) MEM_W16(e + 0x31C, c + 1);
        V0 = gcall_ra(0x8010579Cu, LK_ANIMEVENT, e, 1, 2, R[7]);
        if (V0 == 0) goto out;
        gcall_ra(0x801057B0u, 0x8008127Cu, e, 0xA, 0, R[7]);
        gcall_ra(0x801057BCu, 0x80080718u, e, 2, R[6], R[7]);
        gcall_ra(0x801057CCu, 0x80080334u, e, 0x14, 2, R[7]);
        V0 = MEM_R16(e + 0x31C) + 1;
        R[3] = MEM_R32(e + 0x320) & 0x40;
        MEM_W16(e + 0x31C, V0);
        if (R[3] != 0) {
            R[18] = 0x80100000u;
            R[7] = MEM_R32(LK_WORK);
            MEM_W32(R[7] + 0xC, MEM_R32(R[7] + 0xC) & 0xFFFFFFBFu);
            e53_aim(e, 1);
        } else {
            e53_aim(e, 0);
        }
        goto out;
    }
    if (st < 0) { V0 = c + 1; goto out; }
    if (st == 2) {
        V0 = gcall_ra(0x801059D8u, LK_ANIMEVENT, e, 1, 3, R[7]);
        if (V0 != 0) {
            gcall_ra(0x801059ECu, 0x80080334u, e, 0x15, 2, R[7]);
            V0 = MEM_R16(e + 0x31C) + 1;
            MEM_W16(e + 0x31C, V0);
        }
        e53_turn(e, 0x80105A28u);
        goto out;
    }
    V0 = 3;
    if (st != 3) goto out;
    V0 = gcall_ra(0x80105A50u, LK_ANIMEVENT, e, 1, 1, R[7]);
    if (V0 != 0) {
        V0 = gcall_ra(0x80105A60u, 0x8007F4F4u, e, R[5], R[6], R[7]);
        if ((s32)V0 >= 6001) {
            gcall_ra(0x80105A7Cu, 0x80080334u, e, 0x13, 4, R[7]);
            MEM_W16(e + 0x31C, R[16]);
        } else {
            const u32 w = MEM_R32(LK_WORK);
            MEM_W32(e + 0x320, MEM_R32(e + 0x320) & 0xFFFF7FFFu);
            V0 = MEM_R32(w + 0xC) & 0xFFFDFFFFu & 0xFFFFFFFBu;
            MEM_W32(w + 0xC, V0);
            R[3] = 0xFFFFFFFBu; R[8] = 0xFFFDFFFFu;
            gcall_ra(0x80105AC8u, 0x800802C8u, e, 1, 4, w);
        }
    }
    e53_turn(e, 0x80105AF4u);
    V0 = MEM_R32(MEM_R32(LK_WORK) + 0xC) & 0x40;
    if (V0 != 0) goto out;
    V0 = MEM_R32(e + 0x1D8);
    R[3] = MEM_R16(V0 + 0x14);
    V0 = 0x3DD;
    if (R[3] != V0) goto out;
    V0 = MEM_R32(e + 0x320) & 0x40;
    if (V0 == 0) goto out;
    V0 = gcall_ra(0x80105B5Cu, 0x8007F4F4u, e, R[5], R[6], R[7]);
    V0 = (s32)V0 < 3001;
    if (V0 == 0) goto out;
    V0 = gcall_ra(0x80105B70u, 0x8010214Cu, e, R[5], R[6], R[7]);
    if (V0 == 0) goto out;
    gcall_ra(0x80105B84u, 0x80080718u, e, 3, R[6], R[7]);
    gcall_ra(0x80105B94u, 0x80084D84u, e, 7, 0, R[7]);
    V0 = gcall_ra(0x80105B9Cu, 0x8008445Cu, e, R[5], R[6], R[7]);
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

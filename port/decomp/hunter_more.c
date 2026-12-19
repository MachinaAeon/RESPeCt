/* More of the hunter program (ENEMPROG 60, slot B; ENEMPROG 44 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define HU_WORK       0x80105CB4u   /* the current hunter's work block */
#define HU_TURNTO     0x80100FC0u
#define HU_ANIMEVENT  0x80101464u
#define HU_ANIM       0x801015A0u

/* empty handlers */
void n_e60_80103A30(void) { }
void n_e60_801044B8(void) { }
void n_e60_801044C0(void) { }

/* 801050D8: set the action phase (+0x316) to 1 */
void n_e60_801050D8(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80105120 / 8010515C: the handler for the move (+0x318) from the table
 * at 0x80105AE8 */
static void e60_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x80105AE8u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_e60_80105120(void) { e60_dispatch(0x8010514Cu); }
void n_e60_8010515C(void) { e60_dispatch(0x80105188u); }

/* 801030D8: the leap: the first frame starts clip 10 (0x8008127C) and
 * sets the work block's +0x16; then turns to the player and steps */
void n_e60_801030D8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    if ((s16)MEM_R16(e + 0x31C) == 0) {
        gcall_ra(0x80103100u, 0x8008127Cu, e, 0xA, 0, A3);
        MEM_W16(MEM_R32(HU_WORK) + 0x16, 1);
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    }
    gcall_ra(0x80103130u, HU_TURNTO, e, 0, 0x80, R[7]);
    V0 = gcall_ra(0x80103138u, 0x80101FCCu, e, R[5], R[6], R[7]);
    R[16] = s0;
}

/* 80103CE8 / 80103D70: step 0 waits for the clip to pass its floor's
 * frame (+0x1D8: +0x14 reaching +0x16), step 1 for the clip's event, then
 * clip 0 */
static void e60_rise(u32 ra1, u32 ra2) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    const s32 st = (s16)MEM_R16(e + 0x31C);
    const u32 c = MEM_R16(e + 0x31C);
    V0 = 1;
    if (st == 0) {
        const u32 f = MEM_R32(e + 0x1D8);
        R[3] = MEM_R16(f + 0x14) < MEM_R16(f + 0x16);
        V0 = c + 1;
        if (R[3] != 0) MEM_W16(e + 0x31C, V0);
    } else if (st == 1) {
        V0 = gcall_ra(ra1, HU_ANIMEVENT, e, 1, 2, R[7]);
        if (V0 != 0) V0 = gcall_ra(ra2, HU_ANIM, e, 0, 0x80, R[7]);
    }
    R[16] = s0;
}
void n_e60_80103CE8(void) { e60_rise(0x80103D4Cu, 0x80103D60u); }
void n_e60_80103D70(void) { e60_rise(0x80103DD4u, 0x80103DE8u); }

/* 80103668: once the clip is past its floor's frame and its event fires,
 * clip 0 (mode 7 when the stage 0x800BB19C is 3) */
void n_e60_80103668(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    const u32 f = MEM_R32(e + 0x1D8);
    V0 = MEM_R16(f + 0x16) < MEM_R16(f + 0x14);
    if (V0 == 0) {
        const s32 st = (s16)MEM_R16(e + 0x31C);
        V0 = 1;
        if (st == 0 || st == 1) {
            V0 = gcall_ra(0x801036C0u, HU_ANIMEVENT, e, 1, 1, R[7]);
            if (V0 == 0) {
                V0 = 0x800C0000u;
            } else {
                if (MEM_R32(0x800BB19Cu) == 3) MEM_W8(MEM_R32(HU_WORK) + 2, 7);
                V0 = gcall_ra(0x801036F4u, HU_ANIM, e, 0, 0x80, R[7]);
            }
        }
    }
    R[16] = s0;
}

/* 80103148: the look round by the work block's +0xB: 0 turns to the
 * player's x (the camera target 0x800A85C0 +0x18 borrowed for it), 1
 * walks (clip 6) unless a wall is ahead; then turns by 0x50 */
void n_e60_80103148(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], e = A0;
    MEM_W32(sp + 0x1C, s3); R[19] = 0x80100000u;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    R[17] = e;
    const u32 m = MEM_R8(MEM_R32(HU_WORK) + 0xB);
    if (m == 0) {
        R[16] = 0x800A85C0u;
        R[18] = MEM_R32(R[16] + 0x18);
        MEM_W32(R[16] + 0x18, MEM_R32(e + 0x198));
        V0 = gcall_ra(0x801031B0u, HU_TURNTO, e, 0, 0x80, R[7]);
        if (V0 == 0) {
            R[3] = MEM_R32(HU_WORK);
            MEM_W8(R[3] + 0xB, MEM_R8(R[3] + 0xB) + 1);
        }
        MEM_W32(R[16] + 0x18, R[18]);
    } else if (m == 1) {
        V0 = gcall_ra(0x801031E4u, 0x801008C0u, e, 1, R[6], R[7]);
        if (V0 != 0xFFFFFFFFu) gcall_ra(0x801031FCu, HU_ANIM, e, 6, 0x80, R[7]);
    }
    V0 = gcall_ra(0x8010320Cu, 0x8006F7A8u, e + 0x1C4, e + 0x87C, 0xFFFFFFB0u, R[7]);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 801028E8: the half turn: turning by 0x14, it swings its yaw 0x20 a
 * frame through 0x800, then (mode 1) walks off (clip 2) unless a wall
 * stands between it and the player */
void n_e60_801028E8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    gcall_ra(0x80102908u, 0x8006F7A8u, e + 0x1C4, e + 0x87C, 0xFFFFFFECu, R[7]);
    const s32 st = (s16)MEM_R16(e + 0x31C);
    if (st < 0) { V0 = 0x80100000u; goto out; }
    if (st > 2) { V0 = 2; goto out; }
    if (st == 0) {
        MEM_W16(MEM_R32(HU_WORK) + 0x14, 0x20);
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    }
    if (st <= 1) {
        const u32 w = MEM_R32(HU_WORK);
        MEM_W16(e + 0x1C6, MEM_R16(e + 0x1C6) + 0x20);
        if ((s16)MEM_R16(w + 0x14) < 2048) {
            V0 = MEM_R16(w + 0x14) + 0x20;
            MEM_W16(w + 0x14, V0);
            goto out;
        }
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    }
    V0 = gcall_ra(0x801029A8u, 0x80101118u, e, R[5], R[6], R[7]);
    if (V0 != 0) {
        V0 = 1;
        MEM_W8(MEM_R32(HU_WORK) + 2, V0);
    } else {
        MEM_W8(MEM_R32(HU_WORK) + 2, 1);
        V0 = gcall_ra(0x801029DCu, HU_ANIM, e, 2, 0x80, R[7]);
    }
out:
    R[16] = s0;
}

/* 801001A4: the circling turn: on the first frame (work +0x14 and +0x16
 * clear) it picks a side from the work block's +0x20; the yaw swings 0x20
 * a frame that way while +0x14 counts up 0x20 a frame to A1, then clears */
void n_e60_801001A4(void) {
    R[6] = 0x80100000u;
    R[3] = MEM_R32(HU_WORK);
    if (MEM_R32(R[3] + 0x14) == 0) MEM_W16(R[3] + 0x16, (MEM_R16(R[3] + 0x20) & 1) + 1);
    R[3] = (u32)(s32)(s16)MEM_R16(MEM_R32(HU_WORK) + 0x16);
    if (R[3] == 1) V0 = MEM_R16(A0 + 0x1C6) + 0x20;
    else V0 = MEM_R16(A0 + 0x1C6) + 0xFFFFFFE0u;
    MEM_W16(A0 + 0x1C6, V0);
    R[4] = MEM_R32(HU_WORK);
    V0 = MEM_R16(R[4] + 0x14) + 0x20;
    R[3] = A1 << 16;
    MEM_W16(R[4] + 0x14, V0);
    V0 = (s32)(V0 << 16) < (s32)R[3];
    if (V0 == 0) MEM_W16(R[4] + 0x14, 0);
}

/* 80101B08: circling by the work block's +3 (1: a quarter turn 0x400,
 * 2: a half turn 0x800); before each turn it checks for a wall ahead and
 * then just turns by 0x1A instead; when it should act it goes into mode 2
 * (clip 2) */
void n_e60_80101B08(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = 0x80100000u;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x18, R[31]);
    R[3] = MEM_R32(HU_WORK);
    const u32 m = MEM_R8(R[3] + 3);
    if (m == 1 || m == 2) {
        const u32 turn = m == 1 ? 0x400 : 0x800;
        const u32 ra1 = m == 1 ? 0x80101B5Cu : 0x80101B94u;
        const u32 ra2 = m == 1 ? 0x80101B74u : 0x80101BACu;
        int wall = 0;
        if ((s16)MEM_R16(R[3] + 0x14) == 0) {
            V0 = gcall_ra(ra1, 0x801008C0u, e, 2, R[6], R[7]);
            wall = V0 == 0xFFFFFFFFu;
        }
        if (wall) {
            gcall_ra(0x80101BC0u, 0x8006F7A8u, e + 0x1C4, e + 0x87C, 0xFFFFFFE6u, R[7]);
            MEM_W16(MEM_R32(HU_WORK) + 0x16, 0);
        } else {
            gcall_ra(ra2, 0x801001A4u, e, turn, R[6], R[7]);
        }
    }
    V0 = gcall_ra(0x80101BD4u, 0x801019FCu, e, R[5], R[6], R[7]);
    if (V0 != 0) {
        MEM_W8(MEM_R32(HU_WORK) + 2, 2);
        gcall_ra(0x80101BF8u, HU_ANIM, e, 2, 2, R[7]);
    }
    V0 = 1;
    MEM_W16(e + 0x31C, V0);
    R[16] = s0; R[17] = s1;
}

/* 80103228: the leap off a wall: turning by 0x5A it moves 5x its facing;
 * step 0 starts clip 10 (flag 0x8000) with a lift of 0x320, step 1 lifts
 * by the work block's +0x14, halving it to under 11, step 2 drops by it,
 * doubling, until it lands; then mode 2, clip 2 */
void n_e60_80103228(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0;
    MEM_W32(sp + 0x24, s1); R[17] = e;
    MEM_W32(sp + 0x2C, R[31]);
    MEM_W32(sp + 0x28, s2);
    MEM_W32(sp + 0x20, s0);
    gcall_ra(0x80103250u, 0x8006F7A8u, e + 0x1C4, sp + 0x10, 0xFFFFFFA6u, R[7]);
    const u32 dx = MEM_R32(sp + 0x10) * 5, dz = MEM_R32(sp + 0x18) * 5;
    MEM_W32(sp + 0x10, dx);
    MEM_W32(sp + 0x18, dz);
    MEM_W32(e + 0x198, MEM_R32(e + 0x198) + dx);
    R[16] = (u32)(s32)(s16)MEM_R16(e + 0x31C);
    MEM_W32(e + 0x1A0, MEM_R32(e + 0x1A0) + MEM_R32(sp + 0x18));
    const s32 st = (s32)R[16];
    if (st < 0) { V0 = 1; goto out; }
    if (st >= 2) {
        R[18] = 0x80100000u;
        if (st != 2) { V0 = 2; goto out; }
        R[5] = 0u - (u32)(s32)(s16)MEM_R16(MEM_R32(HU_WORK) + 0x14);
        gcall_ra(0x8010337Cu, 0x80101940u, e, R[5], R[6], R[7]);
        R[3] = MEM_R32(HU_WORK);
        MEM_W16(R[3] + 0x14, (u32)(s32)(s16)MEM_R16(R[3] + 0x14) << 1);
        V0 = gcall_ra(0x80103398u, 0x8010196Cu, e, R[5], R[6], R[7]);
        if (V0 != 0) { V0 = 0xFFFF0000u; goto out; }
        R[7] = MEM_R32(HU_WORK);
        MEM_W32(e + 0x320, MEM_R32(e + 0x320) & 0xFFFF7FFFu);
        MEM_W8(R[7] + 2, R[16]);
        V0 = gcall_ra(0x801033C8u, HU_ANIM, e, 2, 0x10, R[7]);
        goto out;
    }
    if (st == 0) {
        MEM_W32(e + 0x320, MEM_R32(e + 0x320) | 0x8000);
        gcall_ra(0x801032E4u, 0x8008127Cu, e, 0xA, 0, R[7]);
        MEM_W16(MEM_R32(HU_WORK) + 0x14, 0x320);
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    }
    R[16] = 0x80100000u;
    gcall_ra(0x8010331Cu, 0x80101940u, e, (u32)(s32)(s16)MEM_R16(MEM_R32(HU_WORK) + 0x14), R[6], R[7]);
    {
        R[4] = MEM_R32(HU_WORK);
        const s32 v = (s16)MEM_R16(R[4] + 0x14);
        const s32 h = v / 2;
        MEM_W16(R[4] + 0x14, h);
        V0 = h < 11;
        if (V0 != 0) {
            V0 = MEM_R16(e + 0x31C) + 1;
            MEM_W16(e + 0x31C, V0);
        }
    }
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 801043C0 (e): an action in two phases (+0x31C). Phase 0 waits for the
 * clip's (+0x1D8) end. Phase 1, on part 1's event bit: in the work
 * block's mode 9 turn to the player (0x80101420), set flags 0x10007
 * (+0x320) and clear the partner's (+0x19C set: +0x8BC) +0xD6; in any
 * other mode start action 0xD */
void n_hum_801043C0(void) {
    const u32 w = MEM_R32(HU_WORK);
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x14, R[31]);
    const u32 mode9 = MEM_R8(w + 2) == 9;
    R[16] = e;
    const u32 phase = (u32)(s32)(s16)MEM_R16(e + 0x31C), uphase = MEM_R16(e + 0x31C);
    V0 = 1;
    if (phase == 0) {
        const u32 clip = MEM_R32(e + 0x1D8);
        const u32 more = MEM_R16(clip + 0x14) < MEM_R16(clip + 0x16);
        V0 = uphase + 1;
        if (more) MEM_W16(e + 0x31C, V0);
    } else if (phase == 1) {
        V0 = gcall_ra(mode9 ? 0x80104408u : 0x80104494u, HU_ANIMEVENT, e, 1, 2, A3);
        if (V0) {
            if (mode9) {
                gcall_ra(0x80104418u, 0x80101420u, e, 0, R[6], R[7]);
                V0 = 0x10007;
                const u32 partner = MEM_R32(e + 0x19C);
                MEM_W32(e + 0x320, MEM_R32(e + 0x320) | 0x10007);
                if (partner) { V0 = MEM_R32(e + 0x8BC); MEM_W16(V0 + 0xD6, 0); }
            } else {
                V0 = gcall_ra(0x801044A8u, HU_ANIM, e, 0xD, 0x80, R[7]);
            }
        }
    }
    R[16] = s0;
}

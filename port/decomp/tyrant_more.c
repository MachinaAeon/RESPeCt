/* More of the tyrant program (ENEMPROG 58, slot B; ENEMPROG 42 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define TY_WORK       0x801066D0u   /* the tyrant's work block */
#define TY_MORPHPUSH  0x801002F0u
#define TY_MORPHPICK  0x8010039Cu
#define TY_PARTSDIR   0x80100DC8u
#define TY_ANIMEVENT  0x80100E0Cu
#define TY_ANIM       0x80100ED0u
#define TY_SPOT       0x801067B4u   /* the spot picked for the next entrance */

/* empty handlers */
void n_e58_80102680(void) { }
void n_e58_80102A38(void) { }
void n_e58_80102BD0(void) { }
void n_e58_80102BD8(void) { }
void n_e58_80102BE0(void) { }
void n_e58_80102BE8(void) { }
void n_e58_80103104(void) { }

/* 801049F0: set the action phase (+0x316) to 1 */
void n_e58_801049F0(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80101AA0: play clip 0x11 (0x40) */
void n_e58_80101AA0(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80101AB4u, TY_ANIM, A0, 0x11, 0x40, A3);
}

/* 80104A38 / 80104A74: the handler for the move (+0x318) from the table
 * at 0x80105EC0 */
static void e58_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x80105EC0u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_e58_80104A38(void) { e58_dispatch(0x80104A64u); }
void n_e58_80104A74(void) { e58_dispatch(0x80104AA0u); }

/* on the first frame of a move (work +0x1E4 zero) push the move's morph
 * (0x80105E34 by +0x318) and keep its index (+0x1E0) */
static void e58_push(u32 e, u32 kind, u32 ra) {
    R[17] = 0x80100000u;
    if ((s16)MEM_R16(MEM_R32(TY_WORK) + 0x1E4) != 0) return;
    R[3] = (u32)(s32)(s16)MEM_R16(e + 0x318) + 0x80105E34u;
    V0 = gcall_ra(ra, TY_MORPHPUSH, kind, MEM_R8(R[3]), R[6], R[7]);
    R[3] = MEM_R32(TY_WORK);
    R[4] = MEM_R32(R[3] + 0x28);
    MEM_W16(R[3] + 0x1E0, V0);
    MEM_W32(R[4] + 0x1CC, 0);
    MEM_W8(R[3] + 6, 0);
}

/* 80102790: push morph 0x21, then off its floor pick from 0x80105C50 */
void n_e58_80102790(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0); R[16] = e;
    e58_push(e, 0x21, 0x801027D4u);
    V0 = MEM_R32(e + 0x1D8);
    R[3] = MEM_R16(V0 + 0x14);
    V0 = MEM_R16(V0 + 0xE);
    if (R[3] != V0) {
        MEM_W32(MEM_R32(TY_WORK) + 0x2C, 0x80105C50u);
        V0 = gcall_ra(0x8010281Cu, TY_MORPHPICK, e, R[5], R[6], R[7]);
    }
    R[16] = s0; R[17] = s1;
}

/* 80102688: push morph 0x1A; off its floor, step 0 waits for the clip's
 * event, step 1 sets the work block's mode (+2) to 1 and plays clip 1;
 * then picks from 0x80105C50 */
void n_e58_80102688(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0); R[16] = e;
    e58_push(e, 0x1A, 0x801026CCu);
    V0 = MEM_R32(e + 0x1D8);
    R[3] = MEM_R16(V0 + 0x14);
    V0 = MEM_R16(V0 + 0xE);
    if (R[3] != V0) {
        const s32 st = (s16)MEM_R16(e + 0x31C);
        if (st == 0) {
            V0 = gcall_ra(0x80102730u, TY_ANIMEVENT, e, 1, 1, R[7]);
            if (V0 != 0) MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
        } else if (st == 1) {
            MEM_W8(MEM_R32(TY_WORK) + 2, 1);
            gcall_ra(0x80102760u, TY_ANIM, e, 1, 0x40, R[7]);
        }
        R[3] = 0x80105C50u;
        MEM_W32(MEM_R32(TY_WORK) + 0x2C, R[3]);
        V0 = gcall_ra(0x8010277Cu, TY_MORPHPICK, e, R[5], R[6], R[7]);
    }
    R[16] = s0; R[17] = s1;
}

/* 80101D34: the stand-off on the bridge: step 0 clears the work block's
 * +3, faces the parts (0x20) and picks from 0x80105BB0; then while it is
 * off the middle (yaw past 3000 with x at -1500 or more, or under 3000
 * with x at 1500 or less) it starts over with mode 1; it turns by 0x34
 * (0x8006F7A8) and picks a morph */
void n_e58_80101D34(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    const s32 st = (s16)MEM_R16(e + 0x31C);
    if (st == 0) {
        R[16] = 0x80100000u;
        MEM_W8(MEM_R32(TY_WORK) + 3, 0);
        gcall_ra(0x80101D80u, TY_PARTSDIR, e, 0x20, R[6], R[7]);
        MEM_W32(MEM_R32(TY_WORK) + 0x2C, 0x80105BB0u);
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    }
    if (st == 0 || st == 1) {
        const s32 a = (s16)MEM_R16(e + 0x1C6);
        const s32 x = (s32)MEM_R32(e + 0x198);
        int reset;
        if (a >= 3001) reset = !(x < -1500);
        else if (a >= 3000) reset = 0;
        else reset = x < 1501;
        if (reset) {
            R[3] = MEM_R32(TY_WORK);
            MEM_W16(e + 0x31C, 0);
            MEM_W8(R[3] + 2, 1);
        }
    }
    gcall_ra(0x80101E08u, 0x8006F7A8u, e + 0x1C4, e + 0x87C, 0xFFFFFFCCu, R[7]);
    V0 = gcall_ra(0x80101E10u, TY_MORPHPICK, e, R[5], R[6], R[7]);
    R[16] = s0; R[17] = s1;
}

/* rand() % 5 (api_A0_2F) */
static u32 e58_rand5(u32 ra) {
    const u32 r = gcall_ra(ra, 0x800398A8u, R[4], R[5], R[6], R[7]);
    return (u32)((s32)r % 5);
}

/* 80103C40: the entrance by the work block's stage (+9): 0 waits for the
 * game flag 0x72 (set: mode 0, +8 = 1) else stops the body; 1 picks one of
 * five spots (a new one when it has been here before, +0x314) and places
 * it at the near or far end; 2 waits for the flag and plays clip 1 (mode
 * 15); 3 sets the body's speeds to 0x1000 and +8 */
void n_e58_80103C40(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], e = A0;
    MEM_W32(sp + 0x1C, s3); R[19] = e;
    MEM_W32(sp + 0x10, s0); R[16] = 0x80100000u;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x20, s4);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    const u32 m = MEM_R8(MEM_R32(TY_WORK) + 9);
    R[17] = 1;
    if (m == 0) {
        V0 = gcall_ra(0x80103CB8u, 0x8008F64Cu, 0x80062FC0u, 0x72, R[6], R[7]);
        if (V0 != 0) {
            MEM_W8(MEM_R32(TY_WORK) + 2, 0);
            V0 = MEM_R32(TY_WORK);
            MEM_W8(V0 + 8, R[17]);
            goto out;
        }
        R[3] = MEM_R32(TY_WORK);
        MEM_W32(MEM_R32(R[3] + 0x28) + 0x170, 0);
        MEM_W32(MEM_R32(R[3] + 0x28) + 0x174, 0);
        MEM_W32(MEM_R32(R[3] + 0x28) + 0x178, 0);
        MEM_W8(R[3] + 9, MEM_R8(R[3] + 9) + 1);
    } else if (m == 2) {
        goto flag;
    } else if (m == 3) {
        R[4] = MEM_R32(TY_WORK);
        R[3] = 0x1000;
        MEM_W32(MEM_R32(R[4] + 0x28) + 0x170, R[3]);
        MEM_W32(MEM_R32(R[4] + 0x28) + 0x174, R[3]);
        V0 = MEM_R32(R[4] + 0x28);
        MEM_W32(V0 + 0x178, R[3]);
        MEM_W8(R[4] + 8, R[17]);
        goto out;
    } else if (m != 1) {
        V0 = 3;
        goto out;
    }
    /* stage 1 */
    R[17] = 0x80100000u;
    if (MEM_R8(e + 0x314) == 0) {
        MEM_W32(TY_SPOT, e58_rand5(0x80103D2Cu));
    } else {
        R[18] = MEM_R32(TY_SPOT);
        V0 = gcall_ra(0x80103D6Cu, 0x80011570u, R[4], R[5], R[6], R[7]);
        R[16] = V0;
        if (MEM_R32(TY_SPOT) == R[18]) {
            R[20] = 0x80100000u;
            R[17] = 0x66666667u;
            while (R[16] != 0) {
                R[16] -= 1;
                const u32 r = e58_rand5(0x80103D98u);
                MEM_W32(TY_SPOT, r);
                if (r != R[18]) break;
                LOOP_POLL(0x80103DB8u);
            }
        }
    }
    if (MEM_R8(e + 0x314) == 0) {
        MEM_W32(e + 0x198, 0xDAC);
        V0 = 0x400;
    } else {
        MEM_W32(e + 0x198, 0xFFFFF254u);
        V0 = 0xC00;
    }
    MEM_W16(e + 0x1C6, V0);
    MEM_W32(e + 0x1A0, (u32)(s32)(s16)MEM_R16(0x80105EB4u + (MEM_R32(TY_SPOT) << 1)));
    MEM_W8(MEM_R32(TY_WORK) + 2, 0xE);
    R[3] = MEM_R32(TY_WORK);
    MEM_W8(R[3] + 9, MEM_R8(R[3] + 9) + 1);
flag:
    V0 = gcall_ra(0x80103E44u, 0x8008F64Cu, 0x80062FC0u, 0x72, R[6], R[7]);
    if (V0 == 0) goto out;
    R[16] = 0x80100000u;
    MEM_W8(MEM_R32(TY_WORK) + 2, 0xF);
    gcall_ra(0x80103E68u, TY_ANIM, e, 1, 0x10, R[7]);
    R[3] = MEM_R32(TY_WORK);
    V0 = MEM_R8(R[3] + 9) + 1;
    MEM_W8(R[3] + 9, V0);
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

/* 80104280: the switch between the two bodies: the current one's place
 * (+0x198, +0x1A0, yaw, hit points) is saved in slot A2 of 0x80105AA0
 * (28-byte entries) and slot A1's is loaded; the work block's two halves
 * (0x1E8 bytes at +0 and +0x3D0) swap through the scratchpad; the part
 * bytes are cleared, the body stopped, and clip 0 (dead: flags 0x8002,
 * mode 0x10) or clip 1 (mode 1) started */
void n_e58_80104280(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    u32 t = 0x80105AA0u + A2 * 28;
    MEM_W32(t + 4, MEM_R32(e + 0x198));
    MEM_W32(t + 8, MEM_R32(e + 0x1A0));
    MEM_W16(t + 0xC, MEM_R16(e + 0x1C6));
    MEM_W16(t + 0x12, MEM_R16(e + 0x31E));
    t = 0x80105AA0u + A1 * 28;
    MEM_W16(e + 0x850, MEM_R16(t + 2));
    MEM_W32(e + 0x198, MEM_R32(t + 4));
    MEM_W32(e + 0x1A0, MEM_R32(t + 8));
    const u32 w = MEM_R32(TY_WORK);
    MEM_W16(e + 0x1C6, MEM_R16(t + 0xC));
    V0 = MEM_R16(t + 0x12);
    MEM_W16(e + 0x31C, 0);
    MEM_W16(e + 0x31E, V0);
    MEM_W16(w + 0x1E4, 0);
    for (u32 i = 0; i < 0x1E8; i += 4) {
        MEM_W32(0x1F800000u + i, MEM_R32(w + i));
        if ((i & 0xF) == 0xC && i < 0x1D0) LOOP_POLL(0x80104358u);
    }
    const u32 w2 = MEM_R32(TY_WORK);
    for (u32 i = 0; i < 0x1E8; i += 4) {
        MEM_W32(w2 + i, MEM_R32(w2 + 0x3D0 + i));
        if ((i & 0xF) == 0xC && i < 0x1D0) LOOP_POLL(0x801043A4u);
    }
    const u32 w3 = MEM_R32(TY_WORK);
    for (u32 i = 0; i < 0x1E8; i += 4) {
        MEM_W32(w3 + 0x3D0 + i, MEM_R32(0x1F800000u + i));
        if ((i & 0xF) == 0xC && i < 0x1D0) LOOP_POLL(0x801043F8u);
    }
    const s32 n = (s32)MEM_R32(e + 0x1D0) - 1;
    for (s32 i = 0; i < n; i++) {
        MEM_W8(e + i + 2, 0);
        if (i + 1 < n) LOOP_POLL(0x80104434u);
    }
    MEM_W8(MEM_R32(MEM_R32(TY_WORK) + 0x28) + 0x29, 0);
    const u32 o = MEM_R32(e + 0x8BC);
    R[8] = MEM_R32(TY_WORK);
    R[9] = 1;
    MEM_W16(o + 0xD4, R[9]);
    MEM_W32(e + 0x170, 0);
    MEM_W32(e + 0x174, 0);
    MEM_W32(e + 0x178, 0);
    MEM_W32(MEM_R32(R[8] + 0x28) + 0x170, 0);
    MEM_W32(MEM_R32(R[8] + 0x28) + 0x174, 0);
    MEM_W32(MEM_R32(R[8] + 0x28) + 0x178, 0);
    if ((s16)MEM_R16(e + 0x31E) > 0) {
        MEM_W32(e + 0x320, MEM_R32(e + 0x320) & 0xFFFFFFFDu & 0xFFFF7FFFu);
        MEM_W8(R[8] + 2, R[9]);
        gcall_ra(0x801044FCu, TY_ANIM, e, 1, 2, 0xFFFFFFFDu);
        MEM_W16(e + 0x1C4, 0);
    } else {
        MEM_W32(e + 0x320, MEM_R32(e + 0x320) | 0x8002);
        MEM_W8(R[8] + 2, 0x10);
        gcall_ra(0x801044C8u, TY_ANIM, e, 0, 2, t);
    }
    R[16] = s0;
}

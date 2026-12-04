/* More of the cockroach program (ENEMPROG 54, slot B; ENEMPROG 38 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define CR_WORK 0x80103478u  /* the current cockroach's work block */

void n_e54_80102AD8(void) { }

/* 80102A18: set the action phase (+0x316) to 1 */
void n_e54_80102A18(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80102A60 / 80102A9C: the handler for the move (+0x318) from the table
 * at 0x80102DF8 */
static void e54_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x80102DF8u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_e54_80102A60(void) { e54_dispatch(0x80102A8Cu); }
void n_e54_80102A9C(void) { e54_dispatch(0x80102AC8u); }

/* the turn toward the work block's heading (+0x14) by 0x50 a frame
 * (0x8006F7A8); the yaw is kept in the stack vector unless the work
 * block's mode (+5) is past 2 */
static void e54_seek(u32 e, u32 sp, u32 ra) {
    const u32 m = MEM_R32(CR_WORK);
    MEM_W16(sp + 0x14, 0);
    MEM_W16(sp + 0x12, 0);
    MEM_W16(sp + 0x10, 0);
    R[3] = MEM_R8(m + 5);
    if (R[3] <= 2) MEM_W16(sp + 0x12, MEM_R16(e + 0x1C6));
    gcall_ra(ra, 0x8006F7A8u, e + 0x1C4, MEM_R32(CR_WORK) + 0x14, 0xFFFFFFB0u, R[7]);
}

/* raise the body (+0x8BC +0xB0) and the height (+0x19C) by d */
static u32 e54_rise(u32 e, u32 d) {
    const u32 o = MEM_R32(e + 0x8BC);
    MEM_W32(o + 0xB0, MEM_R32(o + 0xB0) + d);
    const u32 y = MEM_R32(e + 0x19C) + d;
    MEM_W32(e + 0x880, 0);
    MEM_W32(e + 0x19C, y);
    return y;
}

/* 80101744: dropping off the ceiling (table at 0x8010013C): a flip over,
 * a hop away from the wall (random, scaled by the distance to the player
 * +0x868), the fall with the turn, the landing, and the cling back onto
 * the ceiling when it lands on its back (0x40) high up */
void n_e54_80101744(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x1C, s1); R[17] = e;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s0);
    const u32 r = gcall_ra(0x80101764u, 0x801003FCu, e, 0, 0x80, R[7]);
    const u32 st = (u32)(s32)(s16)MEM_R16(e + 0x31C);
    R[3] = st;
    u32 m, v = 1;
    if (st >= 7) { V0 = 0x80100000u; goto out; }
    LOOP_POLL(0x8010178Cu);
    switch (st) {
    case 0:
        m = MEM_R32(CR_WORK);
        MEM_W16(m + 0xA, 0);
        MEM_W16(m + 0xC, (s16)MEM_R16(e + 0x1C4) < 2049 ? 0xFFFFFF80u : 0x80);
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
        /* fall through */
    case 1:
        e54_rise(e, 0x10);
        m = MEM_R32(CR_WORK);
        MEM_W16(e + 0x1C4, MEM_R16(e + 0x1C4) + MEM_R16(m + 0xC));
        V0 = MEM_R16(m + 0xA) + 0x80;
        MEM_W16(m + 0xA, V0);
        V0 = (s32)(s16)V0 < 1024;
        if (V0 != 0) goto out;
        MEM_W16(m + 0xA, 0);
        V0 = MEM_R16(e + 0x31C);
        MEM_W16(e + 0x1C4, 0);
        goto inc;
    case 2: {
        if (r != 0) { V0 = e54_rise(e, 8); goto out; }
        const u32 rnd = gcall_ra(0x80101858u, 0x80011570u, r, 0, 0x80, R[7]);
        const s32 rem = (s32)rnd % 40;
        const u32 div = MEM_R32(e + 0x868) / 80;
        s32 t = (s32)(0xFFFFF9C0u - MEM_R32(e + 0x19C));
        if (t < 0) t = -t;
        rt_div((u32)t + (u32)rem, div);
        m = MEM_R32(CR_WORK);
        MEM_W16(m + 0xC, 0x1F4);
        MEM_W16(m + 0xA, 0u - LO);
        V0 = MEM_R16(e + 0x31C);
        goto inc;
    }
    case 3: {
        R[16] = 0x80100000u;
        e54_seek(e, sp, 0x80101980u);
        m = MEM_R32(CR_WORK);
        const u32 d = (u32)(s32)(s16)MEM_R16(m + 0xA);
        const u32 o = MEM_R32(e + 0x8BC);
        MEM_W32(o + 0xB0, MEM_R32(o + 0xB0) - d);
        const u32 y = MEM_R32(e + 0x19C) - d;
        MEM_W32(e + 0x880, 0);
        MEM_W32(e + 0x19C, y);
        if (!((s32)y < -1500)) MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    }
        /* fall through */
    case 4:
        if (MEM_R32(e + 0x868) < 0x259) {
            MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
        } else {
            e54_seek(e, sp, 0x80101A54u);
        }
        m = MEM_R32(CR_WORK);
        if ((s16)MEM_R16(m + 0xC) <= 0) MEM_W16(e + 0x31C, 4);
        R[3] = MEM_R32(CR_WORK);
        V0 = MEM_R16(R[3] + 0xC) - 1;
        MEM_W16(R[3] + 0xC, V0);
        goto out;
    case 5:
        if ((MEM_R32(e + 0x320) & 0x40) && (s32)MEM_R32(e + 0x19C) < -1399) {
            v = 8;
            goto land;
        }
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
        /* fall through */
    case 6: {
        e54_rise(e, 0x50);
        const u32 o = MEM_R32(e + 0x8BC);
        V0 = o;
        if ((s32)MEM_R32(o + 0xB0) < 0) goto out;
        MEM_W32(e + 0x19C, 0);
        MEM_W32(o + 0xB0, 0);
        MEM_W32(e + 0x880, 0);
        goto land;
    }
    }
inc:
    V0 += 1;
    MEM_W16(e + 0x31C, V0);
    goto out;
land:
    MEM_W8(MEM_R32(CR_WORK) + 2, v);
    MEM_W8(e, 1);
    MEM_W16(e + 0x31A, 1);
    MEM_W16(e + 0x860, 1);
    MEM_W16(e + 0x85C, 1);
    MEM_W32(e + 0x8B0, 0x80);
    V0 = MEM_R32(e + 0x320) & 0xFFFF7FF3u;
    MEM_W32(e + 0x320, V0);
out:
    R[16] = s0; R[17] = s1;
}

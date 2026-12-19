/* More of ENEMPROG 62 (slot B; ENEMPROG 46 is the same code for slot A):
 * functions not reached by the eq scenarios, each checked on its own
 * against the translation on a save with the program loaded (function
 * tests). This program was built without optimisation: every function
 * keeps a frame pointer (r30) and spills its argument into the caller's
 * frame (entry sp + 0), which the versions here do too.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define E62_STARTANIM 0x80100004u

/* a frame-pointer frame of n bytes: r30 saved at n-8 (n-4 holds ra) or at
 * 0 for a leaf, the argument spilled at n */
#define FP_LEAF()  FRAME(8); MEM_W32(sp, R[30]); MEM_W32(sp + 8, A0)
#define FP_ENTER(n) FRAME(n); const u32 fp0 = R[30]; MEM_W32(sp + (n) - 4, R[31]); \
                    MEM_W32(sp + (n) - 8, fp0); R[30] = sp; MEM_W32(sp + (n), A0)
#define FP_LEAVE() R[30] = fp0

/* 801024F4 / 80102B60 / 80102B84: empty handlers */
void n_e62_801024F4(void) { FP_LEAF(); }
void n_e62_80102B60(void) { FP_LEAF(); }
void n_e62_80102B84(void) { FP_LEAF(); }

/* 80102BA8: set the action phase (+0x316) to 1 */
void n_e62_80102BA8(void) {
    FP_LEAF();
    V0 = A0;
    R[3] = 1;
    MEM_W16(V0 + 0x316, R[3]);
}

/* 801020EC: clip 11, move 6 */
void n_e62_801020EC(void) {
    FP_ENTER(0x18);
    const u32 e = A0;
    gcall_ra(0x80102114u, E62_STARTANIM, e, 0xB, 0x10, A3);
    V0 = e;
    R[3] = 6;
    MEM_W16(e + 0x318, R[3]);
    FP_LEAVE();
}

/* 80101DF8: back to standing (move 0): clip 1 unless it is playing, the
 * work block's (0x800FB3CC) +4 set to 4 */
void n_e62_80101DF8(void) {
    FP_ENTER(0x18);
    const u32 e = A0;
    if ((s16)MEM_R16(e + 0x85E) != 1) gcall_ra(0x80101E38u, E62_STARTANIM, e, 1, 0x10, A3);
    V0 = MEM_R32(0x800FB3CCu);
    R[3] = 4;
    MEM_W16(V0 + 4, R[3]);
    V0 = e;
    MEM_W16(e + 0x318, 0);
    FP_LEAVE();
}

/* 80102068: dying (move 5, phase 3): clip 10, the death (0x8007FD44 by
 * +0x850) and sound 7 */
void n_e62_80102068(void) {
    FP_ENTER(0x18);
    const u32 e = A0;
    gcall_ra(0x80102090u, E62_STARTANIM, e, 0xA, 0x10, A3);
    MEM_W16(e + 0x318, 5);
    MEM_W16(e + 0x316, 3);
    R[3] = (u32)(s32)(s16)MEM_R16(e + 0x850);
    gcall_ra(0x801020C4u, 0x8007FD44u, e, R[3], R[6], R[7]);
    V0 = gcall_ra(0x801020D4u, 0x80080718u, e, 7, R[6], R[7]);
    FP_LEAVE();
}

/* 80100E5C: which side of the player's facing line it is on (a point 100
 * ahead of 0x800A85D8 by its yaw, 0x8007C04C) */
void n_e62_80100E5C(void) {
    FP_ENTER(0x28);
    const u32 e = A0;
    gcall_ra(0x80100E88u, 0x8006F7A8u, 0x800A8604u, sp + 0x10, 0xFFFFFF9Cu, A3);
    V0 = gcall_ra(0x80100EACu, 0x8007C04Cu, 0x800A85D8u, sp + 0x10, MEM_R32(e + 0x198), MEM_R32(e + 0x1A0));
    R[3] = V0;
    FP_LEAVE();
}

/* 80100ED4: which side of its own facing line the player is on */
void n_e62_80100ED4(void) {
    FP_ENTER(0x28);
    const u32 e = A0;
    gcall_ra(0x80100F08u, 0x8006F7A8u, e + 0x1C4, sp + 0x10, 0xFFFFFF9Cu, A3);
    V0 = gcall_ra(0x80100F34u, 0x8007C04Cu, e + 0x198, sp + 0x10, MEM_R32(0x800A85D8u), MEM_R32(0x800A85E0u));
    R[3] = V0;
    FP_LEAVE();
}

/* 80102C64: the move's (+0x318) pre handler (0x80103370) then its step
 * (0x8010338C) */
void n_e62_80102C64(void) {
    FP_ENTER(0x18);
    const u32 e = A0;
    R[3] = (u32)(s32)(s16)MEM_R16(e + 0x318) << 2;
    R[1] = 0x80100000u + R[3];
    V0 = MEM_R32(R[1] + 0x3370);
    gcall_ra(0x80102CA8u, V0, e, A1, A2, A3);
    R[3] = (u32)(s32)(s16)MEM_R16(e + 0x318) << 2;
    R[1] = 0x80100000u + R[3];
    V0 = MEM_R32(R[1] + 0x338C);
    V0 = gcall_ra(0x80102CD8u, V0, e, R[5], R[6], R[7]);
    FP_LEAVE();
}

/* 801014DC: the distance from the position (+0x198) to segment A1 of the
 * room's wall list (0x800B60CC, 16 bytes each: x0 z0 x1 z1) by
 * 0x8007BE48 */
void n_e62_801014DC(void) {
    FP_ENTER(0x48);
    const u32 e = A0;
    MEM_W32(sp + 0x4C, A1);
    u32 p = MEM_R32(0x800B60CCu);
    MEM_W32(sp + 0x10, p);
    p += A1 << 4;
    MEM_W32(sp + 0x10, p);
    MEM_W32(sp + 0x18, MEM_R32(p));
    MEM_W32(sp + 0x20, MEM_R32(p + 4));
    MEM_W32(sp + 0x28, MEM_R32(p + 8));
    MEM_W32(sp + 0x30, MEM_R32(p + 0xC));
    MEM_W32(sp + 0x38, e + 0x198);
    V0 = gcall_ra(0x801015A0u, 0x8007BE48u, sp + 0x18, sp + 0x28, e + 0x198, A3);
    R[3] = V0;
    FP_LEAVE();
}

/* 801004EC: the wall (e62_CrossedWall) a step of 10 x A1 along its
 * facing from its position would cross, or -1 */
void n_e62_801004EC(void) {
    FP_ENTER(0x30);
    const u32 e = A0, k = A1;
    MEM_W32(sp + 0x34, k);
    const u32 pos = e + 0x198;
    MEM_W32(sp + 0x10, pos);
    gcall_ra(0x80100538u, 0x8006F7A8u, e + 0x1C4, sp + 0x18, 0xFFFFFF9Cu, A3);
    for (u32 o = 0x18; o <= 0x20; o += 4) {
        R[7] = MEM_R32(sp + o) * 10 * MEM_R32(sp + 0x34);
        MEM_W32(sp + o, R[7]);
    }
    MEM_W32(sp + 0x18, MEM_R32(sp + 0x18) + MEM_R32(pos));
    MEM_W32(sp + 0x1C, MEM_R32(sp + 0x1C) + MEM_R32(pos + 4));
    MEM_W32(sp + 0x20, MEM_R32(sp + 0x20) + MEM_R32(pos + 8));
    V0 = gcall_ra(0x80100618u, 0x801001B0u, pos, sp + 0x18, R[6], R[7]);
    R[3] = V0;
    FP_LEAVE();
}

/* 801009D8: which sides are open: bit 0 a quarter turn left, bit 1 a
 * quarter turn right (no wall within a step of A1) */
void n_e62_801009D8(void) {
    FP_ENTER(0x28);
    const u32 e = A0, k = A1;
    MEM_W32(sp + 0x2C, k);
    MEM_W16(sp + 0x1C, MEM_R16(e + 0x1C6));
    MEM_W16(e + 0x1C6, MEM_R16(e + 0x1C6) + 0x400);
    MEM_W16(e + 0x1C6, MEM_R16(e + 0x1C6) & 0xFFF);
    MEM_W32(sp + 0x10, gcall_ra(0x80100A4Cu, 0x801004ECu, e, k, A2, A3));
    MEM_W16(e + 0x1C6, MEM_R16(e + 0x1C6) + 0x800);
    MEM_W16(e + 0x1C6, MEM_R16(e + 0x1C6) & 0xFFF);
    MEM_W32(sp + 0x14, gcall_ra(0x80100A98u, 0x801004ECu, e, MEM_R32(sp + 0x2C), R[6], R[7]));
    MEM_W32(sp + 0x18, 0);
    if (MEM_R32(sp + 0x10) != 0xFFFFFFFFu) MEM_W32(sp + 0x18, MEM_R32(sp + 0x18) | 1);
    if (MEM_R32(sp + 0x14) != 0xFFFFFFFFu) MEM_W32(sp + 0x18, MEM_R32(sp + 0x18) | 2);
    MEM_W16(e + 0x1C6, MEM_R16(sp + 0x1C));
    R[3] = MEM_R32(sp + 0x18);
    V0 = R[3];
    FP_LEAVE();
}

/* 801015C8: steering round a wall ahead (within 2 steps): with the open
 * side (or, both or neither open, a wall within 1000: the side kept in
 * the work block's +2, else a random one) it turns by A1 that way and
 * marks the work block (+0 bit 0, bit 1 for the right); 1 if it turned */
void n_e62_801015C8(void) {
    FP_ENTER(0x20);
    const u32 e = A0;
    MEM_W32(sp + 0x24, A1);
    const u32 w = 0x800FB3CCu;
    MEM_W32(sp + 0x10, gcall_ra(0x801015F0u, 0x801004ECu, e, 2, A2, A3));
    if (MEM_R32(sp + 0x10) == 0xFFFFFFFFu) { V0 = 0; goto out; }
    MEM_W32(sp + 0x14, gcall_ra(0x80101614u, 0x801009D8u, e, 1, R[6], R[7]));
    int right;
    const u32 k = MEM_R32(sp + 0x14);
    if (k == 0 || k == 3) {
        V0 = gcall_ra(0x80101650u, 0x801014DCu, e, MEM_R32(sp + 0x10), R[6], R[7]);
        if (!((s32)V0 < 1000)) { V0 = 0; goto out; }
        if ((MEM_R16(MEM_R32(w) + 2) & 1) == 0) {
            V0 = gcall_ra(0x80101688u, 0x80011570u, R[4], R[5], R[6], R[7]);
            right = (s32)V0 % 100 < 50;
        } else {
            right = (MEM_R16(MEM_R32(w) + 2) & 2) != 0;
        }
    } else {
        right = k != 1;
    }
    if (right) {
        MEM_W16(e + 0x1C6, (MEM_R16(e + 0x1C6) + MEM_R16(sp + 0x24)) & 0xFFF);
        MEM_W16(MEM_R32(w), MEM_R16(MEM_R32(w)) | 3);
    } else {
        MEM_W16(e + 0x1C6, (MEM_R16(e + 0x1C6) - MEM_R16(sp + 0x24)) & 0xFFF);
        MEM_W16(MEM_R32(w), MEM_R16(MEM_R32(w)) | 1);
    }
    V0 = 1;
out:
    FP_LEAVE();
}

/* 80101978: walking round walls (0x10), turning by 0x14; at the clip's
 * events 2 and 10 a step sound (0x8008127C, 0, 8) */
void n_e62_80101978(void) {
    FP_ENTER(0x18);
    const u32 e = A0;
    gcall_ra(0x8010199Cu, 0x801015C8u, e, 0x10, A2, A3);
    gcall_ra(0x801019C8u, 0x8006F7A8u, e + 0x1C4, e + 0x87C, 0xFFFFFFECu, R[7]);
    V0 = gcall_ra(0x801019DCu, 0x80100088u, e, 1, 2, R[7]);
    if (V0 == 0) V0 = gcall_ra(0x801019F8u, 0x80100088u, e, 1, 0xA, R[7]);
    if (V0 != 0) V0 = gcall_ra(0x80101A1Cu, 0x8008127Cu, e, 0, 8, R[7]);
    FP_LEAVE();
}

/* 80102DA0 (spawn, e): set the enemy up: its program's entry
 * (0x80103248) in the table at 0x800BBB80 by the spawn record's number,
 * its handlers at +0x840 (0x80103154) and +0x844 (0x8010334C), +0x866
 * from 0x800829D8(e, 0), and the two counters at 0x800FB3C4/0x800FB3C8
 * cleared */
void n_e62_80102DA0(void) {
    FP_ENTER(0x20);
    const u32 e = A1;
    MEM_W32(sp + 0x24, e);
    MEM_W32(sp + 0x10, e);
    MEM_W32(0x800BBB80u + (MEM_R32(MEM_R32(sp + 0x20)) << 2), 0x80103248u);
    MEM_W32(MEM_R32(sp + 0x10) + 0x840, 0x80103154u);
    MEM_W32(MEM_R32(sp + 0x10) + 0x844, 0x8010334Cu);
    V0 = gcall_ra(0x80102E20u, 0x800829D8u, MEM_R32(sp + 0x10), 0, R[6], R[7]);
    MEM_W16(MEM_R32(sp + 0x10) + 0x866, V0);
    MEM_W16(0x800FB3C4u, 0);
    MEM_W16(0x800FB3C8u, 0);
    FP_LEAVE();
}

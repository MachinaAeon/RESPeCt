/* More of ENEMPROG 57 (slot B; ENEMPROG 41 is the same code for slot A):
 * functions not reached by the eq scenarios, each checked on its own
 * against the translation on a save with the program loaded (function
 * tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
u32 port_work(u32 table);               /* src/banks.c */
#include "libgs.h"
#include "poll.h"

#define E57_WORK       0x80102F60u   /* the current one's work block */
#define E57_MORPHPICK  0x8010025Cu
#define E57_MORPHPUSH  0x801001B0u
#define E57_ANIMDIR    0x80100CCCu
#define E57_ANIM       0x80100D30u

/* empty handlers */
void n_e57_80101604(void) { }
void n_e57_8010189C(void) { }
void n_e57_80101C64(void) { }

/* 80101BA4: set the action phase (+0x316) to 1 */
void n_e57_80101BA4(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 801018A4 / 801019C4: pick a morph entry unless the floor below
 * (+0x1D8) is the one it stands on */
static void e57_pick_off_floor(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = MEM_R32(A0 + 0x1D8);
    R[3] = MEM_R16(V0 + 0x14);
    V0 = MEM_R16(V0 + 0xE);
    if (R[3] == V0) return;
    V0 = gcall_ra(ra, E57_MORPHPICK, A0, A1, A2, A3);
}
void n_e57_801018A4(void) { e57_pick_off_floor(0x801018D0u); }
void n_e57_801019C4(void) { e57_pick_off_floor(0x801019F0u); }

/* 80101BEC / 80101C28: the handler for the move (+0x318) from the table
 * at 0x80102BB4 */
static void e57_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x80102BB4u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_e57_80101BEC(void) { e57_dispatch(0x80101C18u); }
void n_e57_80101C28(void) { e57_dispatch(0x80101C54u); }

/* off its floor: turn the animation (0x80100CCC, 2, 1), play clip 1
 * (0x80) when that says so, and pick a morph entry */
static void e57_off_floor(u32 e, u32 ra1, u32 ra2, u32 ra3) {
    V0 = MEM_R32(e + 0x1D8);
    R[3] = MEM_R16(V0 + 0x14);
    V0 = MEM_R16(V0 + 0xE);
    if (R[3] == V0) { R[5] = 2; return; }
    V0 = gcall_ra(ra1, E57_ANIMDIR, e, 2, 1, R[7]);
    if (V0 != 0) gcall_ra(ra2, E57_ANIM, e, 1, 0x80, R[7]);
    V0 = gcall_ra(ra3, E57_MORPHPICK, e, R[5], R[6], R[7]);
}

/* 801016B8 */
void n_e57_801016B8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    e57_off_floor(e, 0x801016ECu, 0x80101700u, 0x80101708u);
    R[16] = s0;
}

/* 8010160C: on the first frame of a move (work +0x1A0 zero) push the
 * move's morph (0x80102B70 by +0x318, 0x11) and keep its index in +0x19C,
 * then as 801016B8 */
void n_e57_8010160C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = 0x80100000u;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0); R[16] = e;
    V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(E57_WORK) + 0x1A0);
    if (V0 == 0) {
        R[3] = (u32)(s32)(s16)MEM_R16(e + 0x318) + 0x80102B70u;
        V0 = gcall_ra(0x80101650u, E57_MORPHPUSH, 0x11, MEM_R8(R[3]), R[6], R[7]);
        R[3] = MEM_R32(E57_WORK);
        MEM_W16(R[3] + 0x19C, V0);
        MEM_W8(R[3] + 0x20, 0);
    }
    e57_off_floor(e, 0x80101688u, 0x8010169Cu, 0x801016A4u);
    R[16] = s0; R[17] = s1;
}

/* 80101B34: set the ambient light (gs_SetAmbient) from the room's entry
 * (0x80102BF8, 436 bytes each, by the player's room 0x800AB518 +0x314) */
void n_e57_80101B34(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    R[3] = MEM_R8(MEM_R32(0x800AB518u) + 0x314);
    V0 = R[3] * 436 + port_work(0x80102BF8u);
    gcall_ra(0x80101B8Cu, 0x8002DE58u, MEM_R32(V0 + 0x28), MEM_R32(V0 + 0x2C), MEM_R32(V0 + 0x30), R[7]);
    MEM_W32(e + 0x89C, 0);
    V0 = 0;
    R[16] = s0;
}

/* 80101C6C: with the game flag 0x68 (0x8008F64C) set the work block's
 * mode (+1) goes to 0 and +0x21 to 1, otherwise the mode is 15 */
void n_e57_80101C6C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80101C84u, 0x8008F64Cu, 0x80062FC0u, 0x68, A2, A3);
    R[3] = 0x80100000u;
    if (V0 != 0) {
        MEM_W8(MEM_R32(E57_WORK) + 1, 0);
        R[3] = MEM_R32(E57_WORK);
        V0 = 1;
        MEM_W8(R[3] + 0x21, V0);
    } else {
        R[3] = MEM_R32(E57_WORK);
        V0 = 0xF;
        MEM_W8(R[3] + 1, V0);
    }
}

/* 80100D70: the look-around by the work block's step (+2): 0 turns to
 * face (0x80100AD0) and moves on, 1 looks for the player (wall ahead,
 * then within the cone 0x38E: step 2, else back to 0), 2 wanders until
 * it hits something (back to 1) */
void n_e57_80100D70(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = 0x80100000u;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    R[3] = MEM_R8(MEM_R32(E57_WORK) + 2);
    R[18] = 1;
    R[16] = e;
    if (R[3] == 1) {
        V0 = gcall_ra(0x80100E08u, 0x801007D0u, e, 2, R[6], R[7]);
        R[3] = 0xFFFFFFFFu;
        if (V0 == R[3]) goto out;
        V0 = gcall_ra(0x80100E1Cu, 0x801004B8u, e, 0x38E, R[6], R[7]);
        if (V0 != 0) {
            V0 = 2;
            R[3] = MEM_R32(E57_WORK);
            MEM_W8(R[3] + 2, V0);
        } else {
            V0 = MEM_R32(E57_WORK);
            MEM_W8(V0 + 2, 0);
        }
        goto out;
    }
    V0 = (s32)R[3] < 2;
    if (V0 != 0) {
        if (R[3] != 0) goto out;
        V0 = gcall_ra(0x80100DD8u, 0x80100AD0u, e, 0, 0x30, R[7]);
        if (V0 != 0) goto out;
        R[3] = MEM_R32(E57_WORK);
        V0 = MEM_R8(R[3] + 2) + 1;
        MEM_W8(R[3] + 2, V0);
        goto out;
    }
    V0 = 2;
    if (R[3] != 2) goto out;
    V0 = gcall_ra(0x80100E48u, 0x801008ACu, e, 1, 0x38, R[7]);
    R[3] = 0xFFFFFFFFu;
    if (V0 != R[3]) goto out;
    V0 = MEM_R32(E57_WORK);
    MEM_W8(V0 + 2, R[18]);
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

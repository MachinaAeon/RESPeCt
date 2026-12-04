/* More of the children program (ENEMPROG 61, slot B; ENEMPROG 45 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define CH_WORK       0x80106678u   /* the current one's work block */
#define CH_ANIMEVENT  0x80100700u
#define CH_WALLAHEAD  0x80100C54u
#define CH_STARTANIM  0x801006D0u
#define CH_TRACKPUT   0x801008B8u

/* empty handlers */
void n_e61_80104684(void) { }
void n_e61_80105858(void) { }

/* 801058F4: the idle step */
void n_e61_801058F4(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80105904u, 0x80103620u, A0, A1, A2, A3);
}

/* 801058BC: clear the work block's +0xA, set flag 0x800 and start idling */
void n_e61_801058BC(void) {
    V0 = MEM_R32(CH_WORK);
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W16(V0 + 0xA, 0);
    MEM_W32(A0 + 0x358, MEM_R32(A0 + 0x358) | 0x800);
    V0 = gcall_ra(0x801058E4u, 0x80103268u, A0, A1, A2, A3);
}

/* 80104618: when the clip's event fires: in call modes 2 and 3 (+0x350)
 * call the other child, otherwise walk (0x10); then the zone check */
void n_e61_80104618(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    V0 = gcall_ra(0x80104634u, CH_ANIMEVENT, e, 1, 1, A3);
    if (V0 != 0) {
        if (MEM_R32(e + 0x350) - 2 < 2) gcall_ra(0x8010465Cu, 0x801022C0u, e, R[5], R[6], R[7]);
        else gcall_ra(0x8010466Cu, 0x80101B0Cu, e, 0x10, R[6], R[7]);
    }
    V0 = gcall_ra(0x80104674u, 0x80101980u, e, R[5], R[6], R[7]);
    R[16] = s0;
}

/* 80100F6C: which sides are clear: bit 0 for a quarter turn left, bit 1
 * for a half turn further (children_WallAhead not -1), A1 the distance */
void n_e61_80100F6C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0, d = A1;
    MEM_W32(sp + 0x14, s1); R[17] = e;
    MEM_W32(sp + 0x10, s0); R[16] = d;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    R[18] = MEM_R16(e + 0x1C6);
    MEM_W16(e + 0x1C6, (R[18] + 0x400) & 0xFFF);
    const u32 r1 = gcall_ra(0x80100FA0u, CH_WALLAHEAD, e, d, A2, A3);
    MEM_W16(e + 0x1C6, (MEM_R16(e + 0x1C6) + 0x800) & 0xFFF);
    R[16] = r1;
    V0 = gcall_ra(0x80100FC0u, CH_WALLAHEAD, e, d, R[6], R[7]);
    u32 bits = r1 != 0xFFFFFFFFu;
    if (V0 != 0xFFFFFFFFu) bits |= 2;
    V0 = bits;
    MEM_W16(e + 0x1C6, R[18]);
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 80101C44 / 80101D30: try a turn: a random yaw off the player's
 * (0x800A8606, +0x338 or -0x4C8, plus 0..399); if it is clear ahead start
 * the turn (left / right) and answer 1, otherwise keep the yaw */
static void e61_try_turn(u32 off, u32 ra1, u32 ra2, u32 turn) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    R[17] = (u32)(s32)(s16)MEM_R16(e + 0x1C6);
    const u32 r = gcall_ra(ra1, 0x80011570u, A0, A1, A2, A3);
    const u32 rem = (u32)((s32)r % 400);
    MEM_W16(e + 0x1C6, (MEM_R16(0x800A8606u) + rem + off) & 0xFFF);
    V0 = gcall_ra(ra2, CH_WALLAHEAD, e, 2, 0x800B0000u, R[7]);
    if (V0 != 0xFFFFFFFFu) {
        V0 = 0;
        MEM_W16(e + 0x1C6, R[17]);
    } else {
        gcall_ra(ra2 == 0x80101CBCu ? 0x80101CD0u : 0x80101DBCu, turn, e, R[5], R[6], R[7]);
        V0 = 1;
    }
    R[16] = s0; R[17] = s1;
}
void n_e61_80101C44(void) { e61_try_turn(0x338, 0x80101C64u, 0x80101CBCu, 0x80101C10u); }
void n_e61_80101D30(void) { e61_try_turn(0xFFFFFB38u, 0x80101D50u, 0x80101DA8u, 0x80101CF0u); }

/* 80101F38: the sidestep (move 0x10): a random side (0x400) picks the
 * clip by the facing flag 8 (0x11 / 0x12 / 0x15 / 0x16) and flips flag
 * 0x10; +0x360 gets a random 0..3 */
void n_e61_80101F38(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    MEM_W16(e + 0x318, 0x10);
    V0 = gcall_ra(0x80101F54u, 0x80011570u, e, A1, A2, A3);
    const u32 f = MEM_R32(e + 0x358);
    u32 clip, nf;
    if (V0 & 0x400) {
        clip = (f & 8) ? 0x12 : 0x16;
        nf = f & 0xFFFFFFEFu;
    } else {
        clip = (f & 8) ? 0x11 : 0x15;
        nf = f | 0x10;
    }
    MEM_W32(e + 0x358, nf);
    MEM_W32(e + 0x35C, clip);
    gcall_ra(0x80101FB4u, CH_STARTANIM, e, clip, 0x10, R[7]);
    const u32 r = gcall_ra(0x80101FBCu, 0x80011570u, R[4], R[5], R[6], R[7]);
    V0 = (u32)((s32)r % 4);
    MEM_W32(e + 0x360, V0);
    R[16] = s0;
}

/* 80102300: the vanish (move 0x17): clip 10, all its parts shown, the
 * work block's step cleared */
void n_e61_80102300(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    MEM_W16(e + 0x318, 0x17);
    gcall_ra(0x80102324u, CH_STARTANIM, e, 0xA, 0x10, A3);
    u32 i = 1;
    if ((s32)i < (s32)MEM_R8(e + 0x28)) {
        for (;;) {
            MEM_W8(e + i, 1);
            i++;
            if (!((s32)i < (s32)MEM_R8(e + 0x28))) break;
            LOOP_POLL(0x80102350u);
        }
    }
    MEM_W16(MEM_R32(CH_WORK) + 8, 0);
    V0 = MEM_R32(e + 0x320);
    MEM_W32(e + 0x8B4, 1);
    V0 |= 2;
    MEM_W32(e + 0x320, V0);
    R[16] = s0;
}

/* 80101168: whether the child stands between the two lines from the
 * player's position (0x800A8650) at angles off their facing (A1 picks
 * the narrow 0x155..-0x155 or the wide 0x38E..-0x38E pair, 100 out) */
void n_e61_80101168(void) {
    FRAME(0x48);
    const u32 s0 = R[16], s1 = R[17], e = A0, wide = A1;
    MEM_W32(sp + 0x3C, s1); R[17] = e;
    MEM_W32(sp + 0x38, s0); R[16] = wide;
    MEM_W32(sp + 0x40, R[31]);
    MEM_W16(sp + 0x34, 0);
    MEM_W16(sp + 0x30, 0);
    MEM_W16(sp + 0x32, MEM_R16(0x800A8606u) + (wide ? 0x38E : 0x155));
    gcall_ra(0x801011C0u, 0x8006F7A8u, sp + 0x30, sp + 0x20, 0x64, A3);
    const u32 p = 0x800A8618u;
    MEM_W32(sp + 0x20, MEM_R32(sp + 0x20) + MEM_R32(p + 0x38));
    MEM_W32(sp + 0x28, MEM_R32(sp + 0x28) + MEM_R32(p + 0x40));
    MEM_W16(sp + 0x32, MEM_R16(sp + 0x32) + (wide ? 0xFFFFF8E4u : 0xFFFFFD56u));
    gcall_ra(0x80101218u, 0x8006F7A8u, sp + 0x30, sp + 0x10, 0x64, R[7]);
    R[16] = p + 0x38;
    MEM_W32(sp + 0x10, MEM_R32(sp + 0x10) + MEM_R32(p + 0x38));
    MEM_W32(sp + 0x18, MEM_R32(sp + 0x18) + MEM_R32(p + 0x40));
    V0 = gcall_ra(0x80101258u, 0x8007C04Cu, R[16], sp + 0x20, MEM_R32(e + 0x198), MEM_R32(e + 0x1A0));
    if ((s32)V0 > 0) {
        V0 = gcall_ra(0x80101270u, 0x8007C04Cu, R[16], sp + 0x10, MEM_R32(e + 0x198), MEM_R32(e + 0x1A0));
        R[3] = V0;
        V0 = (s32)R[3] < 0 ? 1 : 0;
    } else {
        V0 = 0;
    }
    R[16] = s0; R[17] = s1;
}

/* 801056DC: the fall by the work block's step (+8): 0 waits for the
 * clip's event (flag 4, the track updated), 1 falls 0x50 faster a frame
 * onto the floor (the room's floor table 0x800B3EA8 or the height under
 * it), bouncing at half speed until the bounce is under 80 (then
 * vanishing); under -1999 it is gone */
void n_e61_801056DC(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = 0x80100000u;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1); R[17] = e;
    const s32 st = (s16)MEM_R16(MEM_R32(CH_WORK) + 8);
    if (st == 0) {
        V0 = gcall_ra(0x80105728u, CH_ANIMEVENT, e, 1, 1, A3);
        if (V0 != 0) {
            gcall_ra(0x8010573Cu, 0x8010180Cu, e, 0, R[6], R[7]);
            R[3] = MEM_R32(CH_WORK);
            MEM_W32(e + 0x320, MEM_R32(e + 0x320) | 4);
            MEM_W16(R[3] + 8, MEM_R16(R[3] + 8) + 1);
            gcall_ra(0x80105760u, CH_TRACKPUT, e, R[5], R[6], R[7]);
            V0 = MEM_R32(CH_WORK);
            MEM_W32(V0 + 0x20, 0);
        }
        goto out;
    }
    if (st != 1) { V0 = 1; goto out; }
    {
        const u32 t = 0x800B3EA8u + MEM_R32(e + 0x354) * 12;
        s32 floor;
        if ((s16)MEM_R16(t) == 1) {
            floor = (s16)MEM_R16(t + 4);
        } else {
            R[16] = MEM_R32(e + 0x19C);
            gcall_ra(0x801057B0u, 0x80100764u, e, MEM_R32(e + 0x1A0), R[6], R[7]);
            floor = (s32)MEM_R32(e + 0x19C);
            MEM_W32(e + 0x19C, R[16]);
        }
        R[4] = MEM_R32(CH_WORK);
        const u32 v = MEM_R32(R[4] + 0x20) + 0x50;
        MEM_W32(R[4] + 0x20, v);
        const u32 y = MEM_R32(e + 0x19C) + v;
        MEM_W32(e + 0x19C, y);
        if (floor < (s32)y) {
            MEM_W32(e + 0x19C, floor);
            const s32 b = 0 - ((s32)MEM_R32(R[4] + 0x20) / 2);
            MEM_W32(R[4] + 0x20, b);
            if (!(b < -79)) gcall_ra(0x80105824u, 0x80101FECu, e, R[5], R[6], R[7]);
        }
        gcall_ra(0x8010582Cu, CH_TRACKPUT, e, R[5], R[6], R[7]);
        V0 = (s32)MEM_R32(e + 0x19C) < -1999;
        if (V0 == 0) MEM_W32(e + 0x8B4, 0);
    }
out:
    R[16] = s0; R[17] = s1;
}

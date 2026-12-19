/* More of the giant spider program (ENEMPROG 55, slot B; ENEMPROG 39 is
 * the same code for slot A): functions not reached by the eq scenarios,
 * each checked on its own against the translation on a save with the
 * program loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* what a lui of an address's high half leaves (the same in both slots) */
#define LUI_OF(a) ((u32)((((a) + 0x8000u) >> 16) << 16))
#define SPM_WORK   0x80105EA4u   /* the current spider's work block (spider.c: SW) */
#define SPM_RAND   0x80011570u

/* the pitch and heading (+0x1C4, +0x1C6 as one word) are square to the
 * room: the pitch a quarter turn with the heading a multiple of a
 * quarter, or both a multiple of half a turn */
static int spm_square(u32 angles) {
    V0 = 0x0FFF0000u;                    /* v0 as the original's compares leave it */
    if ((angles & 0x04000400u) == 0x04000000u) return 1;
    const u32 m = angles & 0x0FFF0FFFu;
    V0 = 0x800;
    if (m == 0) return 1;
    V0 = 0x08000000u;
    if (m == 0x800) return 1;
    V0 = 0x08000800u;
    return m == 0x08000000u || m == 0x08000800u;
}

/* clear the work block's counters (+0xC, +0x10, +0x14) and roll flags */
static u32 spm_settle(void) {
    const u32 w = MEM_R32(SPM_WORK);
    const u32 f = MEM_R16(w + 0x24);
    MEM_W32(w + 0x14, 0);
    MEM_W32(w + 0x10, 0);
    MEM_W32(w + 0xC, 0);
    MEM_W16(w + 0x24, f & 0x3FFF);
    return f & 0x3FFF;
}

/* 80100078 (line, -, pos): keep a point on its side of a wall. line: the
 * wall's two ends (x0, z0, x1, z1); pos: x, y, z. 0x8007BFF0 puts the
 * point's foot on the line into the locals; while that is still on the
 * line's left the point is stepped one unit diagonally away, by the
 * line's direction. The result goes to pos (y 0) and to the vector at
 * 0x80105ED0, and the count at 0x80105ED4 goes up. */
void n_spm_80100078(void) {
    FRAME(0x48);
    const u32 s0 = R[16], s1 = R[17], line = A0, pos = A2;
    MEM_W32(sp + 0x38, s0); R[16] = line;
    MEM_W32(sp + 0x40, R[31]);
    MEM_W32(sp + 0x3C, s1);
    R[17] = pos;
    MEM_W32(sp + 0x14, 0);
    MEM_W32(sp + 0x10, MEM_R32(line));
    MEM_W32(sp + 0x18, MEM_R32(line + 4));
    MEM_W32(sp + 0x24, 0);
    MEM_W32(sp + 0x20, MEM_R32(line + 8));
    MEM_W32(sp + 0x28, MEM_R32(line + 0xC));
    const u32 px = MEM_R32(pos), pz = MEM_R32(pos + 8);
    MEM_W32(sp + 0x30, px);
    MEM_W32(sp + 0x34, pz);
    gcall_ra(0x801000DCu, 0x8007BFF0u, sp + 0x10, sp + 0x20, sp + 0x30, sp + 0x34);
    const u32 dx = MEM_R32(line + 8) - MEM_R32(line);
    const u32 dz = MEM_R32(line + 0xC) - MEM_R32(line + 4);
    const u32 dir = (((u32)((s32)dx >> 31)) & 2) | ((s32)dz < 0 ? 1 : 0);
    for (;;) {
        const u32 x = MEM_R32(sp + 0x30);
        const u32 a = dz * (x - MEM_R32(line));
        const u32 z = MEM_R32(sp + 0x34);
        const u32 b = dx * (z - MEM_R32(line + 4));
        if ((s32)(a - b) <= 0) break;
        MEM_W32(sp + 0x10, x - MEM_R32(pos));
        MEM_W32(sp + 0x18, z - MEM_R32(pos + 8));
        if (dir == 1) { MEM_W32(sp + 0x30, x + 1); MEM_W32(sp + 0x34, z + 1); LOOP_POLL(0x801001ACu); }
        else if (dir == 0) { MEM_W32(sp + 0x30, x - 1); MEM_W32(sp + 0x34, z + 1); LOOP_POLL(0x801001ACu); }
        else if (dir == 2) { MEM_W32(sp + 0x30, x - 1); MEM_W32(sp + 0x34, z - 1); LOOP_POLL(0x801001C0u); }
        else { MEM_W32(sp + 0x30, x + 1); MEM_W32(sp + 0x34, z - 1); LOOP_POLL(0x801001C0u); }
    }
    const u32 x = MEM_R32(sp + 0x30), z = MEM_R32(sp + 0x34);
    const u32 out = MEM_R32(0x80105ED0u);
    V0 = MEM_R32(0x80105ED4u);
    MEM_W32(pos + 4, 0);
    MEM_W32(pos, x);
    MEM_W32(pos + 8, z);
    MEM_W32(out, x);
    MEM_W32(out + 8, z);
    V0 = V0 + 1;
    MEM_W32(0x80105ED4u, V0);
    R[16] = s0; R[17] = s1;
}

/* 80100510 (e): 0x8008286C with the enemy's +0x1C4, +0x87C and +0x866 */
void n_spm_80100510(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x8010052Cu, 0x8008286Cu, A0 + 0x1C4, A0 + 0x87C, (u32)(s32)(s16)MEM_R16(A0 + 0x866), A3);
}

/* 80100E20 (e): the roll (+0x1C8) of a spider turning over. Without flag
 * 0x400 (+0x1C4) 0x80100D08 does it. Else the work block's flags (+0x24)
 * 0x8000 and 0x4000 roll it one way or the other by 0x20 a frame while
 * the amount left (+0x22) lasts; then the roll keeps only its 0xE00 bits
 * and the flag is cleared. */
void n_spm_80100E20(void) {
    FRAME(0x28);
    const u32 e = A0;
    MEM_W32(sp + 0x20, R[31]);
    if (!(MEM_R16(e + 0x1C4) & 0x400)) {
        V0 = LUI_OF(SPM_WORK);          /* 0x80100D08 leaves v0 as it is */
        V0 = gcall_ra(0x80100E44u, 0x80100D08u, A0, A1, A2, A3);
        return;
    }
    u32 w = MEM_R32(SPM_WORK);
    if ((s32)(s16)MEM_R16(w + 0x24) & 0x8000) {
        const u32 left = MEM_R16(w + 0x22) - 0x20;
        MEM_W16(w + 0x22, left);
        if ((s16)left < 0) {
            MEM_W16(e + 0x1C8, MEM_R16(e + 0x1C8) & 0xE00);
            MEM_W16(w + 0x24, MEM_R16(w + 0x24) & 0x7FFF);
        } else {
            MEM_W16(e + 0x1C8, MEM_R16(e + 0x1C8) + 0x20);
        }
    }
    w = MEM_R32(SPM_WORK);
    V0 = MEM_R16(w + 0x24) & 0x4000;
    if (!V0) return;
    const u32 left = MEM_R16(w + 0x22) - 0x20;
    MEM_W16(w + 0x22, left);
    if ((s16)left < 0) {
        MEM_W16(e + 0x1C8, MEM_R16(e + 0x1C8) & 0xE00);
        V0 = MEM_R16(w + 0x24) & 0xBFFF;
        MEM_W16(w + 0x24, V0);
    } else {
        V0 = MEM_R16(e + 0x1C8) - 0x20;
        MEM_W16(e + 0x1C8, V0);
    }
}

/* 80100F38 (e): pick a roll at random: 103 times in 256 a quarter turn
 * back (flag 0x4000), 102 a quarter turn on and else a half turn on (flag
 * 0x8000); the amount goes to the work block's +0x22 and the roll to end
 * on to +0x20 */
void n_spm_80100F38(void) {
    FRAME(0x28);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x20, s0);
    MEM_W32(sp + 0x24, R[31]);
    R[16] = e;
    const u32 r = gcall_ra(0x80100F4Cu, SPM_RAND, A0, A1, A2, A3) & 0xFF;
    const u32 w = MEM_R32(SPM_WORK);
    if (r < 0x67) {
        MEM_W16(w + 0x24, MEM_R16(w + 0x24) | 0x4000);
        V0 = MEM_R16(e + 0x1C8);
        MEM_W16(w + 0x22, 0x400);
        V0 -= 0x400;
    } else if (r < 0xCD) {
        MEM_W16(w + 0x24, MEM_R16(w + 0x24) | 0x8000);
        V0 = MEM_R16(e + 0x1C8);
        MEM_W16(w + 0x22, 0x400);
        V0 += 0x400;
    } else {
        MEM_W16(w + 0x24, MEM_R16(w + 0x24) | 0x8000);
        V0 = MEM_R16(e + 0x1C8);
        MEM_W16(w + 0x22, 0x800);
        V0 += 0x800;
    }
    MEM_W16(w + 0x20, V0);
    R[16] = s0;
}

/* 80101310 (i): the +0x10 of record i (20 bytes each) of the room's wall
 * list at 0x800B60D4 */
void n_spm_80101310(void) {
    V0 = MEM_R32(MEM_R32(0x800B60D4u) + A0 * 20 + 0x10);
}

/* 80101334 (e, i): 0x8007BE48 with wall i's two ends (from the list at
 * 0x800B60D4, as x, 0, z vectors) and the enemy's position (+0x198) */
void n_spm_80101334(void) {
    FRAME(0x38);
    const u32 rec = MEM_R32(0x800B60D4u) + A1 * 20;
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x10, MEM_R32(rec));
    MEM_W32(sp + 0x18, MEM_R32(rec + 4));
    MEM_W32(sp + 0x20, MEM_R32(rec + 8));
    MEM_W32(sp + 0x28, MEM_R32(rec + 0xC));
    V0 = gcall_ra(0x80101388u, 0x8007BE48u, sp + 0x10, sp + 0x20, A0 + 0x198, A3);
}

/* 80101398 (e): the wall ahead: a point 20 times 0x8008286C's vector
 * (for the enemy's +0x1C4 and -100) from its position, and the wall
 * 0x801011A4 finds between the two. The work block gets the wall's
 * number (+0; negative: none, and 0 is returned), its distance (+8,
 * 0x80101334) and its +0x10 (+4, also returned). */
void n_spm_80101398(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x24, s1); R[17] = e;
    MEM_W32(sp + 0x20, s0); R[16] = e + 0x198;
    MEM_W32(sp + 0x28, R[31]);
    gcall_ra(0x801013C0u, 0x8008286Cu, e + 0x1C4, sp + 0x10, 0xFFFFFF9Cu, A3);
    u32 x = MEM_R32(sp + 0x10) * 20;
    const u32 y0 = MEM_R32(sp + 0x14);
    MEM_W32(sp + 0x10, x);
    u32 y = y0 * 20;
    const u32 z0 = MEM_R32(sp + 0x18);
    MEM_W32(sp + 0x14, y);
    u32 z = z0 * 20;
    MEM_W32(sp + 0x18, z);
    x += MEM_R32(e + 0x198);
    MEM_W32(sp + 0x10, x);
    y += MEM_R32(e + 0x198 + 4);
    MEM_W32(sp + 0x14, y);
    z += MEM_R32(e + 0x198 + 8);
    MEM_W32(sp + 0x18, z);
    V0 = gcall_ra(0x80101434u, 0x801011A4u, e + 0x198, sp + 0x10, R[6], R[7]);
    R[16] = LUI_OF(SPM_WORK);
    MEM_W32(MEM_R32(SPM_WORK), V0);
    if ((s32)V0 < 0) {
        V0 = 0;
    } else {
        V0 = gcall_ra(0x80101458u, 0x80101334u, e, V0, R[6], R[7]);
        const u32 w = MEM_R32(SPM_WORK);
        const u32 wall = MEM_R32(w);
        MEM_W32(w + 8, V0);
        V0 = gcall_ra(0x8010146Cu, 0x80101310u, wall, R[5], R[6], R[7]);
        MEM_W32(MEM_R32(SPM_WORK) + 4, V0);
    }
    R[16] = s0; R[17] = s1;
}

/* 80101524 (e): a heading (+0x1C6, quarter turns) with no new wall
 * ahead: the one it has, then a quarter turn on, then one back, each
 * tried with 0x80101398; a try counts when it finds a wall other than
 * the work block's current one, or none. The heading that counted is
 * returned (-1: none did); the enemy's heading and the work block's wall
 * (+0, +4) are left as they were. */
void n_spm_80101524(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x1C, s3); R[19] = LUI_OF(SPM_WORK);
    const u32 w = MEM_R32(SPM_WORK);
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x20, s4);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    const u32 heading = (u32)(s32)(s16)MEM_R16(e + 0x1C6);
    const u32 wall = MEM_R32(w), wall4 = MEM_R32(w + 4);
    R[18] = heading; R[17] = wall; R[20] = wall4;
    MEM_W16(e + 0x1C6, heading & 0xC00);
    V0 = gcall_ra(0x80101564u, 0x80101398u, A0, A1, A2, A3);
    if ((s32)V0 < 0 && wall == MEM_R32(MEM_R32(SPM_WORK))) goto done;
    MEM_W16(e + 0x1C6, (heading + 0x400) & 0xC00);
    V0 = gcall_ra(0x80101594u, 0x80101398u, e, R[5], R[6], R[7]);
    if ((s32)V0 < 0 && wall == MEM_R32(MEM_R32(SPM_WORK))) goto done;
    MEM_W16(e + 0x1C6, (heading - 0x400) & 0xC00);
    V0 = gcall_ra(0x801015C4u, 0x80101398u, e, R[5], R[6], R[7]);
    if ((s32)V0 < 0 && wall == MEM_R32(MEM_R32(SPM_WORK))) goto done;
    MEM_W16(e + 0x1C6, 0xFFFF);
done:;
    const u32 w2 = MEM_R32(SPM_WORK);
    V0 = (u32)(s32)(s16)MEM_R16(e + 0x1C6);
    MEM_W32(w2, wall);
    MEM_W32(w2 + 4, wall4);
    MEM_W16(e + 0x1C6, heading);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

/* 80101620 / 8010163C (e): 0x800 when the enemy's +0x1C4 (12 bits) is /
 * isn't 0x400 */
void n_spm_80101620(void) { V0 = ((MEM_R16(A0 + 0x1C4) & 0xFFF) == 0x400) << 11; }
void n_spm_8010163C(void) { V0 = ((MEM_R16(A0 + 0x1C4) & 0xFFF) != 0x400) << 11; }

#define SPM_PLAYER 0x800A85C0u   /* g_player */

/* the distance (0x8002A3D8: square root) from the player to the point
 * 0x8008286C puts ahead of the enemy (its +0x1C4, -100) */
static u32 spm_ahead_dist(u32 e, u32 sp, u32 ra1, u32 ra2, u32 a3) {
    gcall_ra(ra1, 0x8008286Cu, e + 0x1C4, sp + 0x10, 0xFFFFFF9Cu, a3);
    const u32 dx = MEM_R32(SPM_PLAYER + 0x18) - (MEM_R32(e + 0x198) + MEM_R32(sp + 0x10));
    const u32 sq = dx * dx;
    const u32 dz = MEM_R32(SPM_PLAYER + 0x20) - (MEM_R32(e + 0x1A0) + MEM_R32(sp + 0x18));
    return gcall_ra(ra2, 0x8002A3D8u, sq + dz * dz, sq, R[6], R[7]);
}

/* 80101718 (e): which way to roll to face the player: the point ahead
 * is measured from the player with the roll (+0x1C8) as it is and half a
 * turn on, and the work block gets the amount to roll (+0x22, 12 bits)
 * and the way (+0x24: 0x8000 on, 0x4000 back, neither when it is a
 * quarter turn off and already the nearer way up) */
void n_spm_80101718(void) {
    FRAME(0x38);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], e = A0;
    MEM_W32(sp + 0x20, s0); R[16] = e;
    MEM_W32(sp + 0x28, s2); R[18] = e + 0x1C4;
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x2C, s3);
    MEM_W32(sp + 0x24, s1);
    const u32 roll = (u32)(s32)(s16)MEM_R16(e + 0x1C8);
    R[19] = roll;
    MEM_W16(e + 0x1C8, roll);
    R[17] = s1;
    gcall_ra(0x80101750u, 0x8008286Cu, e + 0x1C4, sp + 0x10, 0xFFFFFF9Cu, A3);
    R[17] = SPM_PLAYER;
    u32 dx = MEM_R32(SPM_PLAYER + 0x18) - (MEM_R32(e + 0x198) + MEM_R32(sp + 0x10));
    u32 sq = dx * dx;
    u32 dz = MEM_R32(SPM_PLAYER + 0x20) - (MEM_R32(e + 0x1A0) + MEM_R32(sp + 0x18));
    const u32 d1 = gcall_ra(0x80101798u, 0x8002A3D8u, sq + dz * dz, sq, R[6], R[7]);
    R[18] = d1;
    MEM_W16(e + 0x1C8, roll + 0x800);
    const u32 d2 = spm_ahead_dist(e, sp, 0x801017B4u, 0x801017F4u, R[7]);
    const u32 nearer = (s32)d1 < (s32)d2;
    R[18] = nearer;
    MEM_W16(e + 0x1C8, roll);
    const u32 r = roll & 0xFFF;
    const u32 w = MEM_R32(SPM_WORK);
    if (r == 0x400 || r == 0xC00) {
        const u32 f = MEM_R16(w + 0x24);
        MEM_W16(w + 0x22, 0x800);
        MEM_W16(w + 0x24, nearer ? f & 0x3FFF : f | 0x8000);
    } else {
        const u32 amount = (roll & 0x800) - (r - (nearer ? 0x400 : 0xC00));
        MEM_W16(w + 0x22, amount);
        MEM_W16(w + 0x24, MEM_R16(w + 0x24) | ((s16)amount >= 0 ? 0x8000 : 0x4000));
    }
    const u32 w2 = MEM_R32(SPM_WORK);
    V0 = MEM_R16(w2 + 0x22) & 0xFFF;
    MEM_W16(w2 + 0x22, V0);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 8010256C: 0x80100D08 */
void n_spm_8010256C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x8010257Cu, 0x80100D08u, A0, A1, A2, A3);
}

/* 8010258C (e): an action that turns the spider to a free heading. Phase
 * 0 (+0x31C) asks 0x80101524 for one: none starts action 1 (0x800802C8);
 * else the work block gets the heading (+0x20), the amount to turn
 * (+0x22) and the way (+0x24: 0x8000 on, 0x4000 back), and the phase
 * goes to 1. Phase 1, once the turn is over (neither flag), sets flag
 * 0x8000 (+0x320) and starts action 3. */
void n_spm_8010258C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase == 1) {
        V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0xC000;
        if (!V0) {
            V0 = MEM_R32(e + 0x320) | 0x8000;
            MEM_W32(e + 0x320, V0);
            V0 = gcall_ra(0x80102698u, 0x800802C8u, e, 3, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
        }
    } else if (phase >= 2) {
        V0 = 0;
    } else if (phase != 0) {
        V0 = 1;
    } else {
        R[16] = LUI_OF(SPM_WORK);
        u32 w = MEM_R32(SPM_WORK);
        MEM_W16(w + 0x24, MEM_R16(w + 0x24) & 0x3FFF);
        const u32 found = gcall_ra(0x801025DCu, 0x80101524u, A0, A1, A2, A3);
        const s32 heading = (s16)found;
        w = MEM_R32(SPM_WORK);
        MEM_W16(w + 0x20, found);
        if (heading < 0) {
            V0 = found << 16;
            V0 = gcall_ra(0x80102698u, 0x800802C8u, e, 1, (u32)(s32)(s16)MEM_R16(e + 0x85E), found);
        } else {
            const s32 cur = MEM_R16(e + 0x1C6) & 0xFFF;
            if (cur < heading) {
                const u32 f = MEM_R16(w + 0x24);
                MEM_W16(w + 0x22, found - (u32)cur);
                MEM_W16(w + 0x24, f | 0x8000);
            } else if (heading < cur) {
                const u32 f = MEM_R16(w + 0x24);
                MEM_W16(w + 0x22, (u32)cur - found);
                MEM_W16(w + 0x24, f | 0x4000);
            }
            V0 = 1;
            MEM_W16(e + 0x31C, 1);
        }
    }
    R[16] = s0; R[17] = s1;
}

/* 801026AC: every 16th frame (0x80062E10) 0x80080718 with 2 */
void n_spm_801026AC(void) {
    V0 = MEM_R32(0x80062E10u) & 0xF;
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (!V0) V0 = gcall_ra(0x801026CCu, 0x80080718u, A0, 2, A2, A3);
}

/* 801026DC (e): the drop from a wall or ceiling, in phases (+0x31C).
 * 0: with a wall ahead (0x80101398) the phase goes to 4; else clip 0xA
 * starts and the work block gets the push off (+0x2C: 0x8008286C by a
 * 48th of the wall's distance, +8) and the pitch it started with
 * (+0x28). 1 waits for the clip's end. 2: from frame 180 the pitch
 * (+0x1C4) swings down by 0x63 a frame through a quarter turn (+0x354
 * counts it), the spider falls 0x18 a frame for 25 frames (+0x14) and,
 * before frame 183, moves by the push; flag 8 (+0x320) starts clip 1 and
 * the next phase. 3 clears the work block's counters and flags and
 * starts action 4.
 *
 * 801038C0 is the same from the floor up a wall: it rises 0x18 a frame,
 * and phase 3 first clears flag 0x200 (+0x320). */
static void spm_wall_drop(const u32 *ra, u32 fall, u32 clear320, u32 other) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    const u32 uphase = MEM_R16(e + 0x31C);
    if (phase == 1) {
        const u32 clip = MEM_R32(e + 0x1D8);
        const u32 more = MEM_R16(clip + 0x14) < MEM_R16(clip + 0x16);
        V0 = uphase + 1;
        if (!more) goto out;
        MEM_W16(e + 0x31C, V0);
    } else if (phase < 2) {
        if (phase != 0) { V0 = 1; goto out; }
        R[17] = LUI_OF(SPM_WORK);
        MEM_W32(MEM_R32(SPM_WORK) + 0x14, 0);
        V0 = gcall_ra(ra[0], 0x80101398u, e, A1, A2, A3);
        if ((s32)V0 >= 0) { V0 = 4; MEM_W16(e + 0x31C, 4); goto out; }
        V0 = 4;
        gcall_ra(ra[1], 0x80080334u, e, 0xA, 4, R[7]);
        u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x354, 0);
        const s32 dist = (s32)MEM_R32(w + 8);
        const u32 hi = (u32)(((long long)dist * 0x2AAAAAABll) >> 32);
        const u32 by = (u32)((s32)hi >> 3) - (u32)(dist >> 31);
        gcall_ra(ra[2], 0x8008286Cu, e + 0x1C4, w + 0x2C, 0u - by, hi);
        w = MEM_R32(SPM_WORK);
        MEM_W16(w + 0x28, MEM_R16(e + 0x1C4));
        goto next;
    } else if (phase == 3) {
        if (clear320) {
            MEM_W32(e + 0x320, MEM_R32(e + 0x320) & ~clear320);
            V0 = spm_settle();
        } else {
            const u32 w = MEM_R32(SPM_WORK);
            const u32 f = MEM_R16(w + 0x24);
            MEM_W32(w + 0x14, 0);
            MEM_W32(w + 0x10, 0);
            MEM_W32(w + 0xC, 0);
            MEM_W16(w + 0x26, 0);
            MEM_W16(w + 0x24, f & 0x3FFF);
            V0 = w;
        }
        V0 = gcall_ra(ra[4], 0x800802C8u, e, 4, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
        goto out;
    } else if (phase != 2) {
        V0 = other;
        goto out;
    }
    /* phase 2 (and 1 on the frame its clip ends) */
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) >= 0xB4) {
        if ((s32)MEM_R32(e + 0x354) < 0x400) {
            const u32 pitch = MEM_R16(e + 0x1C4), swung = MEM_R32(e + 0x354);
            MEM_W16(e + 0x1C4, pitch - 0x63);
            MEM_W32(e + 0x354, swung + 0x63);
        } else {
            MEM_W16(e + 0x1C4, MEM_R16(MEM_R32(SPM_WORK) + 0x28) - 0x400);
        }
    }
    if (MEM_R32(e + 0x320) & 8) {
        gcall_ra(ra[3], 0x80080334u, e, 1, 4, R[7]);
        goto next;
    }
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) >= 0xB4) {
        const u32 w = MEM_R32(SPM_WORK);
        if ((s32)MEM_R32(w + 0x14) < 0x19) {
            MEM_W32(e + 0x19C, MEM_R32(e + 0x19C) + fall);
            MEM_W32(w + 0x14, MEM_R32(w + 0x14) + 1);
        }
    }
    V0 = LUI_OF(SPM_WORK);
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) < 0xB7) {
        const u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x198, MEM_R32(e + 0x198) + (MEM_R32(w + 0x2C) << 2));
        V0 = MEM_R32(w + 0x34) << 2;
        MEM_W32(e + 0x1A0, MEM_R32(e + 0x1A0) + V0);
    }
    goto out;
next:
    V0 = MEM_R16(e + 0x31C) + 1;
    MEM_W16(e + 0x31C, V0);
out:
    R[16] = s0; R[17] = s1;
}

void n_spm_801026DC(void) {
    static const u32 ra[5] = {0x80102748u, 0x80102760u, 0x80102798u, 0x80102858u, 0x80102948u};
    spm_wall_drop(ra, 0xFFFFFFE8u, 0, LUI_OF(SPM_WORK));
}
void n_spm_801038C0(void) {
    static const u32 ra[5] = {0x8010392Cu, 0x80103944u, 0x8010397Cu, 0x80103A3Cu, 0x80103B34u};
    spm_wall_drop(ra, 0x18, 0x200, 3);
}

/* 8010295C (e): the roll (0x80100E20), then 0x80100AE0 */
void n_spm_8010295C(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x14, R[31]);
    R[16] = e;
    gcall_ra(0x80102970u, 0x80100E20u, A0, A1, A2, A3);
    V0 = gcall_ra(0x80102978u, 0x80100AE0u, e, R[5], R[6], R[7]);
    R[16] = s0;
}

/* 80102988 (e): crawling on a wall or the ceiling, in two phases
 * (+0x31C). Phase 1 counts the work block's timer (+0x14) down and goes
 * back to 0. Phase 0, while no roll is under way (+0x24 0xC000): the way
 * ahead (0x8008286C into +0x87C) climbing or descending (+0x880) ends at
 * the top (the floor limit +4 + 600: action 5) or the bottom (-600:
 * action 7) when the spider is square to the room or about half the
 * time, else with a random roll (0x80100F38); level, with flag 0x20
 * (+0x320) a wall ahead (0x80101398) means the random roll and none
 * action 0xB; otherwise, once 0x8010148C says so or after 60 frames
 * (+0x10), and unless it is square to the room, one of five things by a
 * random byte against the table at 0x80105B94 (in 20ths of 51): wait
 * 150..153 frames (phase 1), or roll back by one or two eighths, or on
 * by one or two. */
void n_spm_80102988(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase != 0) {
        V0 = LUI_OF(SPM_WORK);
        if (phase == 1) {
            const u32 w = MEM_R32(SPM_WORK);
            V0 = MEM_R32(w + 0x14) - 1;
            MEM_W32(w + 0x14, V0);
            if (!V0) MEM_W16(e + 0x31C, 0);
        }
        goto out;
    }
    R[16] = LUI_OF(SPM_WORK);
    V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0xC000;
    if (V0) goto out;
    gcall_ra(0x801029E8u, 0x8008286Cu, e + 0x1C4, e + 0x87C, (u32)(s32)(s16)MEM_R16(e + 0x866), A3);
    const s32 climb = (s32)MEM_R32(e + 0x880);
    if (climb != 0) {
        const int up = climb < 0;
        if (up) V0 = (s32)(MEM_R32(MEM_R32(SPM_WORK) + 4) + 0x258) < (s32)MEM_R32(e + 0x19C);
        else V0 = (s32)MEM_R32(e + 0x19C) < -0x257;
        if (V0) goto out;
        MEM_W32(e + 0x884, 0);
        MEM_W32(e + 0x880, 0);
        MEM_W32(e + 0x87C, 0);
        const u32 often = (gcall_ra(up ? 0x80102A30u : 0x80102B30u, SPM_RAND, R[4], R[5], R[6], R[7]) & 0xFF) < 0x7F;
        const int plain = often || (!up && (MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0x80));
        if (!plain && !spm_square(MEM_R32(e + 0x1C4))) goto roll;
        if (up) MEM_W32(e + 0x19C, MEM_R32(MEM_R32(SPM_WORK) + 4) + 0x258);
        else MEM_W32(e + 0x19C, 0xFFFFFDA8u);
        V0 = spm_settle();
        if (plain) V0 = MEM_R32(SPM_WORK);     /* v0 before the call: the two copies of this differ */
        V0 = gcall_ra(up ? 0x80102AFCu : 0x80102C00u, 0x800802C8u, e, up ? 5 : 7, (u32)(s32)(s16)MEM_R16(e + 0x85E), R[7]);
        goto out;
    }
    if (MEM_R32(e + 0x320) & 0x20) {
        MEM_W32(e + 0x884, 0);
        MEM_W32(e + 0x880, 0);
        MEM_W32(e + 0x87C, 0);
        V0 = gcall_ra(0x80102C2Cu, 0x80101398u, e, R[5], R[6], R[7]);
        if ((s32)V0 >= 0) goto roll;
        spm_settle();
        V0 = MEM_R32(SPM_WORK);
        V0 = gcall_ra(0x80102C60u, 0x800802C8u, e, 0xB, (u32)(s32)(s16)MEM_R16(e + 0x85E), R[7]);
        goto out;
    }
    V0 = MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0x80;
    if (V0) goto out;
    V0 = gcall_ra(0x80102C9Cu, 0x8010148Cu, e, R[5], R[6], R[7]);
    if (!V0) {
        const u32 w = MEM_R32(SPM_WORK);
        const u32 n = MEM_R32(w + 0x10) + 1;
        MEM_W32(w + 0x10, n);
        V0 = (s32)n < 0x3C;
        if (V0) goto out;
    }
    {
        const u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x884, 0);
        MEM_W32(e + 0x880, 0);
        MEM_W32(e + 0x87C, 0);
        MEM_W32(w + 0x10, 0);
        const u32 angles = MEM_R32(e + 0x1C4);
        V0 = 0x0FFF0000u;
        if ((angles & 0x04000400u) == 0x04000000u) goto out;
        const u32 m = angles & 0x0FFF0FFFu;
        V0 = 0x800;
        if (m == 0 || m == 0x800) goto out;
        V0 = 0x08000800u;
        if (m == 0x08000000u || m == 0x08000800u) goto out;
        R[16] = 0;
        const s32 r = (s32)(gcall_ra(0x80102D30u, SPM_RAND, angles, R[5], R[6], R[7]) & 0xFF);
        u32 i = 0, ptr = 0x80105B94u, hi = 0;
        for (;;) {
            const s32 v = (s32)(MEM_R32(ptr) * 51);
            hi = (u32)(((long long)v * 0x66666667ll) >> 32);
            if (!(((s32)hi >> 3) - (v >> 31) < r)) break;
            i++;
            if (!((s32)i < 4)) { ptr += 4; break; }
            ptr += 4;
            LOOP_POLL(0x80102D84u);
        }
        R[16] = i;
        LOOP_POLL(0x80102DACu);
        if (i == 0) {
            const u32 r2 = gcall_ra(0x80102DBCu, SPM_RAND, ptr, 0x66666667u, (u32)r, hi);
            MEM_W32(MEM_R32(SPM_WORK) + 0x14, (r2 & 3) + 0x96);
            V0 = MEM_R16(e + 0x31C) + 1;
            MEM_W16(e + 0x31C, V0);
        } else if (i < 3) {
            const u32 w2 = MEM_R32(SPM_WORK);
            MEM_W16(w2 + 0x24, MEM_R16(w2 + 0x24) | 0x4000);
            V0 = MEM_R16(e + 0x1C8);
            MEM_W16(w2 + 0x22, i << 9);
            V0 -= i << 9;
            MEM_W16(w2 + 0x20, V0);
        } else {
            const u32 w2 = MEM_R32(SPM_WORK);
            MEM_W16(w2 + 0x24, MEM_R16(w2 + 0x24) | 0x8000);
            V0 = (i - 2) << 9;
            const u32 roll = MEM_R16(e + 0x1C8);
            MEM_W16(w2 + 0x22, V0);
            MEM_W16(w2 + 0x20, roll + V0);
        }
        goto out;
    }
roll:
    V0 = gcall_ra(0x80102C70u, 0x80100F38u, e, R[5], R[6], R[7]);
out:
    R[16] = s0; R[17] = s1;
}

/* the roll, and the wrappers of 0x80100D08 */
static void spm_call1(u32 ra, u32 f) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(ra, f, A0, A1, A2, A3);
}
void n_spm_80102E84(void) { spm_call1(0x80102E94u, 0x80100E20u); }
void n_spm_801032C4(void) { spm_call1(0x801032D4u, 0x80100E20u); }
void n_spm_8010375C(void) { spm_call1(0x8010376Cu, 0x80100D08u); }
void n_spm_80103B48(void) { spm_call1(0x80103B58u, 0x80100D08u); }

/* every 16th frame (0x80062E10) 0x80080718 with 2 */
static void spm_every16(u32 ra) {
    V0 = MEM_R32(0x80062E10u) & 0xF;
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (!V0) V0 = gcall_ra(ra, 0x80080718u, A0, 2, A2, A3);
}
void n_spm_80102FB0(void) { spm_every16(0x80102FD0u); }
void n_spm_801033F0(void) { spm_every16(0x80103410u); }
void n_spm_80103890(void) { spm_every16(0x801038B0u); }
void n_spm_80103B8C(void) { spm_every16(0x80103BACu); }

/* 80103B68 (e): start action 0xC */
void n_spm_80103B68(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80103B7Cu, 0x800802C8u, A0, 0xC, (u32)(s32)(s16)MEM_R16(A0 + 0x85E), A3);
}

/* An action that turns one of the spider's angles (+angle) to the value
 * `probe` gives. Phase 0 (+0x31C) asks for it: a negative answer starts
 * action `none` (or, with none < 0, goes to phase 2); else the work block
 * gets the target (+0x20), the amount (+0x22) and the way (+0x24: 0x8000
 * on, 0x4000 back), and the phase goes to 1. Phase 1, once the turn is
 * over, starts action `done`. */
static void spm_turn_action(u32 probe, u32 ra_probe, u32 angle, s32 none, u32 done, u32 ra_act) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x14, s1); R[17] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase == 1) {
        V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0xC000;
        if (!V0) V0 = gcall_ra(ra_act, 0x800802C8u, e, done, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
    } else if (phase >= 2) {
        V0 = 0;
    } else if (phase != 0) {
        V0 = 1;
    } else {
        R[16] = LUI_OF(SPM_WORK);
        u32 w = MEM_R32(SPM_WORK);
        MEM_W16(w + 0x24, MEM_R16(w + 0x24) & 0x3FFF);
        const u32 found = gcall_ra(ra_probe, probe, A0, A1, A2, A3);
        const s32 target = (s16)found;
        w = MEM_R32(SPM_WORK);
        MEM_W16(w + 0x20, found);
        if (target < 0 && none >= 0) {
            V0 = found << 16;
            V0 = gcall_ra(ra_act, 0x800802C8u, e, (u32)none, (u32)(s32)(s16)MEM_R16(e + 0x85E), found);
        } else if (target < 0) {
            V0 = 2;
            MEM_W16(e + 0x31C, 2);
        } else {
            const s32 cur = MEM_R16(e + angle) & 0xFFF;
            if (cur < target) {
                const u32 f = MEM_R16(w + 0x24);
                MEM_W16(w + 0x22, found - (u32)cur);
                MEM_W16(w + 0x24, f | 0x8000);
            } else if (target < cur) {
                const u32 f = MEM_R16(w + 0x24);
                MEM_W16(w + 0x22, (u32)cur - found);
                MEM_W16(w + 0x24, f | 0x4000);
            }
            V0 = 1;
            MEM_W16(e + 0x31C, 1);
        }
    }
    R[16] = s0; R[17] = s1;
}
/* 80102EA4 / 801032E4: roll (+0x1C8) to 0x800 or 0 by the pitch
 * (0x80101620 / 0x8010163C), then action 6 / 8 */
void n_spm_80102EA4(void) { spm_turn_action(0x80101620u, 0x80102EF4u, 0x1C8, -1, 6, 0x80102F9Cu); }
void n_spm_801032E4(void) { spm_turn_action(0x8010163Cu, 0x80103334u, 0x1C8, -1, 8, 0x801033DCu); }
/* 8010377C: turn (+0x1C6) to a free heading (0x80101524; none: action
 * 1), then action 0xA */
void n_spm_8010377C(void) { spm_turn_action(0x80101524u, 0x801037CCu, 0x1C6, 1, 0xA, 0x8010387Cu); }

/* 80102FE0 (e): the drop from the ceiling, in phases (+0x31C), like
 * 0x801026DC. 0: flag 0x200 (+0x320), clip 0xA, and the work block gets
 * a push ahead (+0x2C: 0x8008286C by -16), the fall's step (+0x3C: the
 * same a quarter turn down in pitch, by a 25th of the wall's distance,
 * +8) and the pitch it started with (+0x28). 1 waits for the clip's
 * end. 2: from frame 180 the pitch swings down through a quarter turn
 * and the spider moves by the fall's step for 25 frames; before frame
 * 183 it also moves by the push; flag 8 starts clip 1 and the next
 * phase. 3 clears the work block's counters and flags and starts action
 * 1. */
void n_spm_80102FE0(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x1C, s1); R[17] = e;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    const u32 uphase = MEM_R16(e + 0x31C);
    if (phase == 1) {
        const u32 clip = MEM_R32(e + 0x1D8);
        const u32 more = MEM_R16(clip + 0x14) < MEM_R16(clip + 0x16);
        V0 = uphase + 1;
        if (!more) goto out;
        MEM_W16(e + 0x31C, V0);
    } else if (phase < 2) {
        if (phase != 0) { V0 = 1; goto out; }
        R[16] = LUI_OF(SPM_WORK);
        MEM_W32(MEM_R32(SPM_WORK) + 0x14, 0);
        MEM_W32(e + 0x320, MEM_R32(e + 0x320) | 0x200);
        gcall_ra(0x80103060u, 0x80080334u, e, 0xA, 4, A3);
        u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x354, 0);
        gcall_ra(0x80103078u, 0x8008286Cu, e + 0x1C4, w + 0x2C, 0xFFFFFFF0u, R[7]);
        const u32 pitch = MEM_R16(e + 0x1C4);
        w = MEM_R32(SPM_WORK);
        MEM_W16(sp + 0x10, pitch - 0x400);
        MEM_W16(sp + 0x12, MEM_R16(e + 0x1C6));
        MEM_W16(sp + 0x14, MEM_R16(e + 0x1C8));
        const s32 dist = (s32)MEM_R32(w + 8);
        const u32 hi = (u32)(((long long)dist * 0x51EB851Fll) >> 32);
        const u32 by = (u32)((s32)hi >> 3) - (u32)(dist >> 31);
        gcall_ra(0x801030CCu, 0x8008286Cu, sp + 0x10, w + 0x3C, 0u - by, hi);
        MEM_W16(MEM_R32(SPM_WORK) + 0x28, MEM_R16(e + 0x1C4));
        goto next;
    } else if (phase == 3) {
        spm_settle();
        V0 = MEM_R32(SPM_WORK);
        V0 = gcall_ra(0x801032B0u, 0x800802C8u, e, 1, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
        goto out;
    } else if (phase != 2) {
        V0 = LUI_OF(SPM_WORK);
        goto out;
    }
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) >= 0xB4) {
        if ((s32)MEM_R32(e + 0x354) < 0x400) {
            const u32 pitch = MEM_R16(e + 0x1C4), swung = MEM_R32(e + 0x354);
            MEM_W16(e + 0x1C4, pitch - 0x63);
            MEM_W32(e + 0x354, swung + 0x63);
        } else {
            MEM_W16(e + 0x1C4, MEM_R16(MEM_R32(SPM_WORK) + 0x28) - 0x400);
        }
    }
    if (MEM_R32(e + 0x320) & 8) {
        gcall_ra(0x80103184u, 0x80080334u, e, 1, 4, R[7]);
        goto next;
    }
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) >= 0xB4) {
        const u32 w = MEM_R32(SPM_WORK);
        if ((s32)MEM_R32(w + 0x14) < 0x19) {
            MEM_W32(e + 0x198, MEM_R32(e + 0x198) + MEM_R32(w + 0x3C));
            MEM_W32(e + 0x19C, MEM_R32(e + 0x19C) + MEM_R32(w + 0x40));
            MEM_W32(e + 0x1A0, MEM_R32(e + 0x1A0) + MEM_R32(w + 0x44));
            MEM_W32(w + 0x14, MEM_R32(w + 0x14) + 1);
        }
    }
    V0 = LUI_OF(SPM_WORK);
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) < 0xB7) {
        const u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x198, MEM_R32(e + 0x198) + (MEM_R32(w + 0x2C) << 2));
        MEM_W32(e + 0x19C, MEM_R32(e + 0x19C) + (MEM_R32(w + 0x30) << 2));
        V0 = MEM_R32(w + 0x34) << 2;
        MEM_W32(e + 0x1A0, MEM_R32(e + 0x1A0) + V0);
    }
    goto out;
next:
    V0 = MEM_R16(e + 0x31C) + 1;
    MEM_W16(e + 0x31C, V0);
out:
    R[16] = s0; R[17] = s1;
}

/* phase 2 of the drops to the floor (0x80103420, 0x80103BBC): from frame
 * 180 of the clip the pitch swings down through a quarter turn and the
 * spider moves by the fall's step (+0x3C) for 25 frames; before frame 183
 * it also moves by the push (+0x2C); flag 8 (+0x320) starts clip 1 and
 * the next phase. It stops at height 0. */
static void spm_floor_fall(u32 e, u32 ra) {
    if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) >= 0xB4) {
        if ((s32)MEM_R32(e + 0x354) < 0x400) {
            const u32 pitch = MEM_R16(e + 0x1C4), swung = MEM_R32(e + 0x354);
            MEM_W16(e + 0x1C4, pitch - 0x63);
            MEM_W32(e + 0x354, swung + 0x63);
        } else {
            MEM_W16(e + 0x1C4, MEM_R16(MEM_R32(SPM_WORK) + 0x28) - 0x400);
        }
    }
    if (MEM_R32(e + 0x320) & 8) {
        gcall_ra(ra, 0x80080334u, e, 1, 4, R[7]);
        MEM_W16(e + 0x31C, MEM_R16(e + 0x31C) + 1);
    } else {
        if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) >= 0xB4) {
            const u32 w = MEM_R32(SPM_WORK);
            if ((s32)MEM_R32(w + 0x14) < 0x19) {
                MEM_W32(e + 0x198, MEM_R32(e + 0x198) + MEM_R32(w + 0x3C));
                MEM_W32(e + 0x19C, MEM_R32(e + 0x19C) + MEM_R32(w + 0x40));
                MEM_W32(e + 0x1A0, MEM_R32(e + 0x1A0) + MEM_R32(w + 0x44));
                MEM_W32(w + 0x14, MEM_R32(w + 0x14) + 1);
            }
        }
        if (MEM_R16(MEM_R32(e + 0x1D8) + 0x16) < 0xB7) {
            const u32 w = MEM_R32(SPM_WORK);
            MEM_W32(e + 0x198, MEM_R32(e + 0x198) + (MEM_R32(w + 0x2C) << 2));
            MEM_W32(e + 0x19C, MEM_R32(e + 0x19C) + (MEM_R32(w + 0x30) << 2));
            MEM_W32(e + 0x1A0, MEM_R32(e + 0x1A0) + (MEM_R32(w + 0x34) << 2));
        }
    }
    V0 = MEM_R32(e + 0x19C);
    if ((s32)V0 > 0) MEM_W32(e + 0x19C, 0);
}

/* 80103420 (e): the drop to the floor, in phases (+0x31C), like
 * 0x80102FE0, but it stops at height 0 (+0x19C), and phase 3 also clears
 * flags 0x8000 and 0x200 (+0x320) and starts action 0x10 when the work
 * block's flag 0x80 was set (cleared with it), else action 1 */
void n_spm_80103420(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x1C, s1); R[17] = e;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    const u32 uphase = MEM_R16(e + 0x31C);
    if (phase == 1) {
        const u32 clip = MEM_R32(e + 0x1D8);
        const u32 more = MEM_R16(clip + 0x14) < MEM_R16(clip + 0x16);
        V0 = uphase + 1;
        if (!more) goto out;
        MEM_W16(e + 0x31C, V0);
    } else if (phase < 2) {
        if (phase != 0) { V0 = 1; goto out; }
        R[16] = LUI_OF(SPM_WORK);
        MEM_W32(MEM_R32(SPM_WORK) + 0x14, 0);
        gcall_ra(0x80103494u, 0x80080334u, e, 0xA, 4, A3);
        u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x354, 0);
        gcall_ra(0x801034ACu, 0x8008286Cu, e + 0x1C4, w + 0x2C, 0xFFFFFFF0u, R[7]);
        const u32 pitch = MEM_R16(e + 0x1C4);
        w = MEM_R32(SPM_WORK);
        MEM_W16(sp + 0x10, pitch - 0x400);
        MEM_W16(sp + 0x12, MEM_R16(e + 0x1C6));
        MEM_W16(sp + 0x14, MEM_R16(e + 0x1C8));
        const s32 dist = (s32)MEM_R32(w + 8);
        const u32 hi = (u32)(((long long)dist * 0x51EB851Fll) >> 32);
        const u32 by = (u32)((s32)hi >> 3) - (u32)(dist >> 31);
        gcall_ra(0x80103500u, 0x8008286Cu, sp + 0x10, w + 0x3C, 0u - by, hi);
        MEM_W16(MEM_R32(SPM_WORK) + 0x28, MEM_R16(e + 0x1C4));
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
        goto out;
    } else if (phase == 3) {
        MEM_W32(e + 0x320, MEM_R32(e + 0x320) & 0xFFFF7FFFu & 0xFFFFFDFFu);
        const u32 w = MEM_R32(SPM_WORK);
        const u32 f = MEM_R16(w + 0x24) & 0x3FFF;
        MEM_W32(w + 0x14, 0);
        MEM_W32(w + 0x10, 0);
        MEM_W32(w + 0xC, 0);
        MEM_W16(w + 0x24, f);
        if (f & 0x80) MEM_W16(w + 0x24, f & 0xFF7F);
        V0 = f & 0x80 ? f & 0xFF7F : 0;
        V0 = gcall_ra(0x80103748u, 0x800802C8u, e, f & 0x80 ? 0x10 : 1, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
        goto out;
    } else if (phase != 2) {
        V0 = 0xFFFF0000u;
        goto out;
    }
    spm_floor_fall(e, 0x801035CCu);
out:
    R[16] = s0; R[17] = s1;
}

/* 80103BBC (e): the drop to the floor from a wall, in phases (+0x31C),
 * like 0x80103420: the push is by a 48th of the wall's distance and the
 * fall's step -24 a quarter turn down in pitch; phase 3 starts action
 * 0x15 with the work block's flag 0x400, else action 4 */
void n_spm_80103BBC(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x1C, s1); R[17] = e;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    const u32 uphase = MEM_R16(e + 0x31C);
    if (phase == 1) {
        const u32 clip = MEM_R32(e + 0x1D8);
        const u32 more = MEM_R16(clip + 0x14) < MEM_R16(clip + 0x16);
        V0 = uphase + 1;
        if (!more) goto out;
        MEM_W16(e + 0x31C, V0);
    } else if (phase < 2) {
        if (phase != 0) { V0 = 1; goto out; }
        R[16] = LUI_OF(SPM_WORK);
        MEM_W32(MEM_R32(SPM_WORK) + 0x14, 0);
        gcall_ra(0x80103C30u, 0x80080334u, e, 0xA, 4, A3);
        u32 w = MEM_R32(SPM_WORK);
        MEM_W32(e + 0x354, 0);
        const s32 dist = (s32)MEM_R32(w + 8);
        const u32 hi = (u32)(((long long)dist * 0x2AAAAAABll) >> 32);
        const u32 by = (u32)((s32)hi >> 3) - (u32)(dist >> 31);
        gcall_ra(0x80103C68u, 0x8008286Cu, e + 0x1C4, w + 0x2C, 0u - by, hi);
        const u32 pitch = MEM_R16(e + 0x1C4);
        w = MEM_R32(SPM_WORK);
        MEM_W16(sp + 0x10, pitch - 0x400);
        MEM_W16(sp + 0x12, MEM_R16(e + 0x1C6));
        MEM_W16(sp + 0x14, MEM_R16(e + 0x1C8));
        gcall_ra(0x80103C98u, 0x8008286Cu, sp + 0x10, w + 0x3C, 0xFFFFFFE8u, R[7]);
        MEM_W16(MEM_R32(SPM_WORK) + 0x28, MEM_R16(e + 0x1C4));
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
        goto out;
    } else if (phase == 3) {
        const u32 w = MEM_R32(SPM_WORK);
        const u32 f = MEM_R16(w + 0x24);
        MEM_W16(w + 0x24, f & 0x3FFF);
        MEM_W32(w + 0x14, 0);
        MEM_W32(w + 0x10, 0);
        MEM_W32(w + 0xC, 0);
        V0 = f & 0x3FFF;
        V0 = gcall_ra(0x80103ED4u, 0x800802C8u, e, f & 0x400 ? 0x15 : 4, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
        goto out;
    } else if (phase != 2) {
        V0 = LUI_OF(SPM_WORK);
        goto out;
    }
    spm_floor_fall(e, 0x80103D64u);
out:
    R[16] = s0; R[17] = s1;
}

/* empty handlers */
void n_spm_801040F4(void) { }
void n_spm_80104CC4(void) { }
void n_spm_80104CCC(void) { }
void n_spm_80104E58(void) { }
void n_spm_80105114(void) { }
void n_spm_801052F8(void) { }
void n_spm_80105518(void) { }

/* 801040FC (e): get right way up, in phases (+0x31C). 0: with flag 0x80
 * set in the work block and the roll (+0x1C8) rounded, the up vector
 * (0x8008286C by -32) is taken with the roll 0 and half a turn; the
 * lower one says which roll to end on (+0x20), by how much (+0x22) and
 * which way (+0x24); both the same: flag 0x80 off and phase 2. 1 rolls
 * (0x80100E20) till it is over. 2 starts action 4. */
void n_spm_801040FC(void) {
    FRAME(0x48);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0;
    MEM_W32(sp + 0x3C, s1); R[17] = e;
    MEM_W32(sp + 0x44, R[31]);
    MEM_W32(sp + 0x40, s2);
    MEM_W32(sp + 0x38, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase == 1) {
        gcall_ra(0x801042D0u, 0x80100E20u, e, A1, A2, A3);
        V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0xC000;
        if (V0) goto out;
    } else if (phase >= 2) {
        V0 = 2;
        if (phase == 2) V0 = gcall_ra(0x80104310u, 0x800802C8u, e, 4, (u32)(s32)(s16)MEM_R16(e + 0x85E), A3);
        goto out;
    } else if (phase != 0) {
        V0 = 1;
        goto out;
    } else {
        R[18] = LUI_OF(SPM_WORK);
        R[16] = sp + 0x30;
        u32 w = MEM_R32(SPM_WORK);
        MEM_W16(w + 0x24, (MEM_R16(w + 0x24) | 0x80) & 0x3FFF);
        const u32 roll = MEM_R16(e + 0x1C8), pitch = MEM_R16(e + 0x1C4);
        MEM_W16(e + 0x1C8, roll & 0xEE0);
        MEM_W16(sp + 0x30, pitch);
        MEM_W16(sp + 0x34, 0);
        MEM_W16(sp + 0x32, MEM_R16(e + 0x1C6));
        gcall_ra(0x80104198u, 0x8008286Cu, sp + 0x30, sp + 0x10, 0xFFFFFFE0u, A3);
        R[16] = 0x800;
        MEM_W16(sp + 0x34, 0x800);
        gcall_ra(0x801041B0u, 0x8008286Cu, sp + 0x30, sp + 0x20, 0xFFFFFFE0u, R[7]);
        const s32 y0 = (s32)MEM_R32(sp + 0x14), y1 = (s32)MEM_R32(sp + 0x24);
        w = MEM_R32(SPM_WORK);
        if (y1 < y0) {
            MEM_W16(w + 0x20, 0);
            MEM_W16(w + 0x22, MEM_R16(e + 0x1C8) & 0xFFF);
            const u32 f = MEM_R16(w + 0x24) | 0x4000;
            s32 amount = (s16)MEM_R16(w + 0x22);
            if (amount < 0) amount = -amount;
            MEM_W16(w + 0x24, f);
            MEM_W16(w + 0x22, (u32)amount);
        } else if (y0 < y1) {
            MEM_W16(w + 0x20, 0x800);
            const u32 off = (MEM_R16(e + 0x1C8) & 0xFFF) - 0x800;
            MEM_W16(w + 0x22, off);
            u32 f;
            if ((s16)off < 0) f = MEM_R16(w + 0x24) | 0x4000;
            else if ((MEM_R16(e + 0x1C8) & 0xFFF) < 0x801) f = MEM_R16(w + 0x24) | 0x8000;
            else f = MEM_R16(w + 0x24) | 0x4000;
            MEM_W16(w + 0x24, f);
            const u32 w2 = MEM_R32(SPM_WORK);
            s32 amount = (s16)MEM_R16(w2 + 0x22);
            if (amount < 0) amount = -amount;
            MEM_W16(w2 + 0x22, (u32)amount);
        } else {
            MEM_W16(w + 0x24, MEM_R16(w + 0x24) & 0xFF7F);
            V0 = 2;
            MEM_W16(e + 0x31C, 2);
            goto out;
        }
    }
    V0 = MEM_R16(e + 0x31C) + 1;
    MEM_W16(e + 0x31C, V0);
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 80104828: 0x80100C80 */
void n_spm_80104828(void) { spm_call1(0x80104838u, 0x80100C80u); }

/* 80104848 (e): after a strike, in phases (+0x31C). 0: unless it came
 * from action 4 (+0x85E) straight to phase 1; from action 4, on flag 8
 * (+0x320), 0x80080268 with 6 first. 1, on flag 8: with flag 0x40, the
 * player in reach (0x80101D3C within 40, 0x8007F4E8 under 1001), the
 * game's state (0x800BB19C) 1 and 0x800A28D0 clear, the bite lands
 * (0x80084D84 with 6, 0x8008445C); then phase 2 with the timer (+0x14)
 * at 0. 2: after 15 frames +0x866 is set (0x800829D8) and action 0xD
 * starts with the work block's flag 0x200 (0x400 cleared), else action
 * 0x10. */
void n_spm_80104848(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    R[17] = (u32)phase; R[18] = 1;
    if (phase == 1) {
        const u32 flags = MEM_R32(e + 0x320);
        V0 = flags & 0x40;
        if (!(flags & 8)) goto out;
        if (V0) {
            V0 = gcall_ra(0x801048F8u, 0x80101D3Cu, e, 0x28, A2, A3);
            if (V0) {
                V0 = gcall_ra(0x80104908u, 0x8007F4E8u, e, R[5], R[6], R[7]);
                if ((s32)V0 < 0x3E9 && MEM_R32(0x800BB19Cu) == 1 && MEM_R32(0x800A28D0u) == 0) {
                    gcall_ra(0x80104948u, 0x80084D84u, e, 6, 0, R[7]);
                    gcall_ra(0x80104950u, 0x8008445Cu, e, R[5], R[6], R[7]);
                }
            }
        }
        MEM_W32(MEM_R32(SPM_WORK) + 0x14, 0);
        V0 = 2;
        MEM_W16(e + 0x31C, 2);
    } else if (phase >= 2) {
        R[17] = LUI_OF(SPM_WORK);
        V0 = 2;
        if (phase != 2) goto out;
        u32 w = MEM_R32(SPM_WORK);
        const u32 n = MEM_R32(w + 0x14) + 1;
        MEM_W32(w + 0x14, n);
        V0 = (s32)n < 0xF;
        if (V0) goto out;
        V0 = gcall_ra(0x80104998u, 0x800829D8u, e, 0, A2, A3);
        w = MEM_R32(SPM_WORK);
        MEM_W16(e + 0x866, V0);
        const u32 f = MEM_R16(w + 0x24);
        if (f & 0x200) {
            V0 = f & 0xFBFF;
            MEM_W16(w + 0x24, V0);
            V0 = gcall_ra(0x801049D8u, 0x800802C8u, e, 0xD, (u32)(s32)(s16)MEM_R16(e + 0x85E), R[7]);
        } else {
            V0 = 0;
            V0 = gcall_ra(0x801049D8u, 0x800802C8u, e, 0x10, 1, R[7]);
        }
    } else if (phase != 0) {
        V0 = 4;
    } else if ((s16)MEM_R16(e + 0x85E) != 4) {
        V0 = 4;
        MEM_W16(e + 0x31C, 1);
    } else {
        V0 = MEM_R32(e + 0x320) & 8;
        if (V0) {
            V0 = gcall_ra(0x801048CCu, 0x80080268u, e, 6, A2, A3);
            MEM_W16(e + 0x31C, 1);
        }
    }
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 80104AC0 (e): every 16th frame 0x80080718 with 2; then 0x80100C80 and
 * 0x8010053C; with the work block's flag 0x200 (0x400 cleared) action 4
 * starts */
void n_spm_80104AC0(void) {
    V0 = MEM_R32(0x80062E10u) & 0xF;
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    if (!V0) gcall_ra(0x80104AE8u, 0x80080718u, e, 2, A2, A3);
    gcall_ra(0x80104AF0u, 0x80100C80u, e, R[5], R[6], R[7]);
    gcall_ra(0x80104AF8u, 0x8010053Cu, e, R[5], R[6], R[7]);
    const u32 w = MEM_R32(SPM_WORK);
    const u32 f = MEM_R16(w + 0x24);
    V0 = f & 0xFBFF;
    if (f & 0x200) {
        MEM_W16(w + 0x24, V0);
        V0 = gcall_ra(0x80104B2Cu, 0x800802C8u, e, 4, 1, R[7]);
    }
    R[16] = s0;
}

/* 80104B3C (e): the chase on walls, in phases (+0x31C). 0: square to
 * the room: phase 2; else pick the roll that faces the player
 * (0x80101718). 1 rolls (0x80100E20) till it is over. 2 and 3: flag 0x20
 * (+0x320) sets the work block's flag 0x200 and +0x866 (0x800829D8);
 * else it moves (0x80100510, then 0x80100798 unless square to the room,
 * then 0x80100684). */
void n_spm_80104B3C(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase == 1) {
        gcall_ra(0x80104BECu, 0x80100E20u, e, A1, A2, A3);
        V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(SPM_WORK) + 0x24) & 0xC000;
        if (V0) goto out;
        goto next;
    } else if (phase >= 2) {
        V0 = phase < 4;
        if (!V0) goto out;
        if (MEM_R32(e + 0x320) & 0x20) {
            const u32 w = MEM_R32(SPM_WORK);
            V0 = MEM_R16(w + 0x24) | 0x200;
            MEM_W16(w + 0x24, V0);
            V0 = gcall_ra(0x80104C50u, 0x800829D8u, e, 0, A2, A3);
            MEM_W16(e + 0x866, V0);
            goto out;
        }
        gcall_ra(0x80104C60u, 0x80100510u, e, A1, A2, A3);
        if (!spm_square(MEM_R32(e + 0x1C4))) gcall_ra(0x80104CACu, 0x80100798u, e, R[5], R[6], R[7]);
        V0 = gcall_ra(0x80104CB4u, 0x80100684u, e, R[5], R[6], R[7]);
        goto out;
    } else if (phase != 0) {
        V0 = 1;
        goto out;
    }
    if (spm_square(MEM_R32(e + 0x1C4))) {
        V0 = 2;
        MEM_W16(e + 0x31C, 2);
        goto out;
    }
    gcall_ra(0x80104BDCu, 0x80101718u, e, A1, A2, A3);
next:
    V0 = MEM_R16(e + 0x31C) + 1;
    MEM_W16(e + 0x31C, V0);
out:
    R[16] = s0;
}

/* 80104E60 (e): the death, in phases (+0x31C). 0: two effects
 * (0x80099068, kinds 5 and 4) at the body's place (the model's matrix,
 * +0x16C's +0x50, moved to the enemy's position; the second 0x100
 * further on each axis); the work block's fall speed (+0x10) starts at
 * 0x80 and, without flag 0x200 (+0x320), its slide (+0xC, +0x14) is 8
 * times the way down the wall (0x8008286C a quarter turn down in pitch).
 * 1: it falls, half as fast again each frame, and slides, down to
 * height -300; there it lies flat (pitch 0x800, roll 0, +0 clear, flag
 * 0x10000), with effect 3 (kind 2). 2: 0x8007FD44 with its kind (+0x850),
 * flag 0x8000 off and flags 3 on. */
void n_spm_80104E60(void) {
    FRAME(0x90);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x84, s1); R[17] = e;
    MEM_W32(sp + 0x88, R[31]);
    MEM_W32(sp + 0x80, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase == 1) {
        const u32 w = MEM_R32(SPM_WORK);
        const u32 y = MEM_R32(e + 0x19C) + MEM_R32(w + 0x10);
        if ((s32)y < -0x12C) {
            MEM_W32(e + 0x19C, y);
            const u32 speed = MEM_R32(w + 0x10);
            MEM_W32(w + 0x10, speed + (u32)((s32)(speed + (speed >> 31)) >> 1));
            MEM_W32(e + 0x198, MEM_R32(e + 0x198) + MEM_R32(w + 0xC));
            V0 = MEM_R32(e + 0x1A0) + MEM_R32(w + 0x14);
            MEM_W32(e + 0x1A0, V0);
        } else {
            MEM_W32(e + 0x19C, 0xFFFFFED4u);
            MEM_W16(e + 0x1C4, 0x800);
            const u32 flags = MEM_R32(e + 0x320), ph = MEM_R16(e + 0x31C);
            MEM_W16(e + 0x1C8, 0);
            MEM_W8(e, 0);
            MEM_W32(e + 0x320, flags | 0x10000);
            MEM_W16(e + 0x31C, ph + 1);
            MEM_W32(sp + 0x10, 2);
            V0 = 2;
            V0 = gcall_ra(0x8010507Cu, 0x80099068u, e, 3, 0, 0);
        }
    } else if (phase >= 2) {
        V0 = 2;
        if (phase == 2) {
            gcall_ra(0x801050DCu, 0x8007FD44u, e, (u32)(s32)(s16)MEM_R16(e + 0x850), A2, A3);
            const u32 flags = (MEM_R32(e + 0x320) & 0xFFFF7FFFu) | 3;
            V0 = MEM_R16(e + 0x31C) + 1;
            MEM_W32(e + 0x320, flags);
            MEM_W16(e + 0x31C, V0);
        }
    } else if (phase != 0) {
        V0 = 1;
    } else {
        const u32 src = MEM_R32(e + 0x16C) + 0x50;
        for (u32 i = 0; i < 0x50; i += 0x10) {
            const u32 a = MEM_R32(src + i), b = MEM_R32(src + i + 4), c = MEM_R32(src + i + 8), d = MEM_R32(src + i + 0xC);
            MEM_W32(sp + 0x30 + i, a);
            MEM_W32(sp + 0x30 + i + 4, b);
            MEM_W32(sp + 0x30 + i + 8, c);
            MEM_W32(sp + 0x30 + i + 0xC, d);
            if (i + 0x10 < 0x50) LOOP_POLL(0x80104EE4u);
        }
        R[16] = sp + 0x30;
        MEM_W32(sp + 0x48, MEM_R32(sp + 0x48) + MEM_R32(e + 0x198));
        MEM_W32(sp + 0x4C, MEM_R32(sp + 0x4C) + MEM_R32(e + 0x19C));
        MEM_W32(sp + 0x50, MEM_R32(sp + 0x50) + MEM_R32(e + 0x1A0));
        MEM_W32(sp + 0x10, 5);
        gcall_ra(0x80104F3Cu, 0x80099068u, sp + 0x30, 0, 0, 0);
        const u32 x = MEM_R32(sp + 0x48), z = MEM_R32(sp + 0x50);
        MEM_W32(sp + 0x48, x + 0x100);
        const u32 y = MEM_R32(sp + 0x4C);
        MEM_W32(sp + 0x50, z + 0x100);
        MEM_W32(sp + 0x4C, y + 0x100);
        MEM_W32(sp + 0x10, 4);
        gcall_ra(0x80104F7Cu, 0x80099068u, sp + 0x30, 0, 0, 0);
        R[16] = LUI_OF(SPM_WORK);
        const u32 w = MEM_R32(SPM_WORK);
        MEM_W32(w + 0x10, 0x80);
        if (MEM_R32(e + 0x320) & 0x200) {
            MEM_W32(w + 0xC, 0);
            MEM_W32(w + 0x14, 0);
        } else {
            MEM_W16(sp + 0x18, MEM_R16(e + 0x1C4) - 0x400);
            MEM_W16(sp + 0x1A, MEM_R16(e + 0x1C6));
            MEM_W16(sp + 0x1C, MEM_R16(e + 0x1C8));
            gcall_ra(0x80104FE0u, 0x8008286Cu, sp + 0x18, sp + 0x20, (u32)(s32)(s16)MEM_R16(e + 0x866), R[7]);
            const u32 dx = MEM_R32(sp + 0x20);
            const u32 w2 = MEM_R32(SPM_WORK);
            MEM_W32(w2 + 0xC, dx << 3);
            MEM_W32(w2 + 0x14, MEM_R32(sp + 0x28) << 3);
        }
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
    }
    R[16] = s0; R[17] = s1;
}

/* 80105424 (e): the action's (+0x318) two handlers, from the tables at
 * 0x80105BAC and 0x80105C14; when the clip (+0x1D8) is at its frame
 * +0xE, +0x884 and +0x87C are cleared */
void n_spm_80105424(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    R[3] = 0x80105BACu;
    V0 = MEM_R32(((u32)(s32)(s16)MEM_R16(e + 0x318) << 2) + R[3]);
    gcall_ra(0x80105458u, V0, A0, A1, A2, A3);
    R[3] = 0x80105C14u;
    V0 = MEM_R32(((u32)(s32)(s16)MEM_R16(e + 0x318) << 2) + R[3]);
    gcall_ra(0x8010547Cu, V0, e, R[5], R[6], R[7]);
    const u32 clip = MEM_R32(e + 0x1D8);
    V0 = MEM_R16(clip + 0xE);
    if (MEM_R16(clip + 0x14) == V0) {
        MEM_W32(e + 0x884, 0);
        MEM_W32(e + 0x87C, 0);
    }
    R[16] = s0;
}

/* 8010511C (e): knocked off a wall, in phases (+0x31C). 0: the fall
 * speed (+0x10 of the work block) starts at 0x80 and the slide (+0xC,
 * +0x14) is 8 times the way down the wall. 1: it falls, half as fast
 * again each frame, and slides, down to height 0; there it is level
 * (pitch and roll 0), with effect 3 (kind 2) and clip 5. 2, on flag 8
 * (+0x320): flags 0x8000 and 0x200 off, the roll flags off, and action
 * 0x10 (0x8008035C). */
void n_spm_8010511C(void) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x34, s1); R[17] = e;
    MEM_W32(sp + 0x38, R[31]);
    MEM_W32(sp + 0x30, s0);
    const s32 phase = (s16)MEM_R16(e + 0x31C);
    if (phase == 1) {
        const u32 w = MEM_R32(SPM_WORK);
        const u32 y = MEM_R32(e + 0x19C) + MEM_R32(w + 0x10);
        if ((s32)y < 0) {
            MEM_W32(e + 0x19C, y);
            const u32 speed = MEM_R32(w + 0x10);
            MEM_W32(w + 0x10, speed + (u32)((s32)(speed + (speed >> 31)) >> 1));
            MEM_W32(e + 0x198, MEM_R32(e + 0x198) + MEM_R32(w + 0xC));
            V0 = MEM_R32(e + 0x1A0) + MEM_R32(w + 0x14);
            MEM_W32(e + 0x1A0, V0);
        } else {
            const u32 ph = MEM_R16(e + 0x31C);
            MEM_W32(e + 0x19C, 0);
            MEM_W16(e + 0x1C4, 0);
            MEM_W16(e + 0x1C8, 0);
            MEM_W16(e + 0x31C, ph + 1);
            MEM_W32(sp + 0x10, 2);
            V0 = 2;
            gcall_ra(0x80105230u, 0x80099068u, e, 3, 0, 0);
            V0 = gcall_ra(0x80105240u, 0x80080334u, e, 5, 4, R[7]);
        }
    } else if (phase >= 2) {
        V0 = 2;
        if (phase == 2) {
            const u32 flags = MEM_R32(e + 0x320);
            V0 = flags & 8;
            if (V0) {
                MEM_W32(e + 0x320, flags & 0xFFFF7FFFu & 0xFFFFFDFFu);
                const u32 w = MEM_R32(SPM_WORK);
                V0 = MEM_R16(w + 0x24) & 0x3FFF;
                MEM_W16(w + 0x24, V0);
                V0 = gcall_ra(0x801052E4u, 0x8008035Cu, e, 0x10, 1, 2);
            }
        }
    } else if (phase != 0) {
        V0 = 1;
    } else {
        R[16] = LUI_OF(SPM_WORK);
        MEM_W32(MEM_R32(SPM_WORK) + 0x10, 0x80);
        MEM_W16(sp + 0x18, MEM_R16(e + 0x1C4) - 0x400);
        MEM_W16(sp + 0x1A, MEM_R16(e + 0x1C6));
        MEM_W16(sp + 0x1C, MEM_R16(e + 0x1C8));
        gcall_ra(0x801051ACu, 0x8008286Cu, sp + 0x18, sp + 0x20, (u32)(s32)(s16)MEM_R16(e + 0x866), A3);
        const u32 dx = MEM_R32(sp + 0x20);
        const u32 w = MEM_R32(SPM_WORK);
        MEM_W32(w + 0xC, dx << 3);
        MEM_W32(w + 0x14, MEM_R32(sp + 0x28) << 3);
        V0 = MEM_R16(e + 0x31C) + 1;
        MEM_W16(e + 0x31C, V0);
    }
    R[16] = s0; R[17] = s1;
}

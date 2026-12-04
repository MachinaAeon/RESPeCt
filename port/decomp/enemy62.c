/* Enemy program ENEMPROG 62 (loaded in enemy slot B at 0x80100000).
 * Unlike the other enemy programs it was built without optimisation:
 * every argument and local lives in the stack frame, and the helpers
 * the others share (the animation start and event bit, the wall test)
 * are its own copies.
 *
 * Decompiled from the game's code; RAM-identical to the originals
 * (checked with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_e62_StartAnim(void);
void n_e62_AnimEvent(void);
void n_e62_CrossedWall(void);
void n_e62_Advance(void);
void n_e62_WallsAround(void);
void n_e62_WallToPlayer(void);
void n_e62_PlayerBetween(void);
void n_e62_NotFacing(void);
void n_e62_TurnTo(void);
void n_e62_PartsSet(void);
void n_e62_Grab(void);
void n_e62_Approach(void);
void n_e62_PlayerAhead(void);
void n_e62_CanAttack(void);
void n_e62_Walk(void);
void n_e62_Attack(void);
void n_e62_Stand(void);
void n_e62_OnHit(void);
void n_e62_IdleStep(void);
void n_e62_WalkStep(void);
void n_e62_Nop1(void);
void n_e62_AttackStep(void);
void n_e62_Nop2(void);
void n_e62_StandStep(void);
void n_e62_Nop3(void);
void n_e62_RecoilStep(void);
void n_e62_Nop4(void);
void n_e62_DieStep(void);
void n_e62_Nop5(void);
void n_e62_StateActive(void);
void n_e62_StateHit(void);
void n_e62_Nop6(void);
void n_e62_Update(void);

/* 80100004 (e, anim, blend): start animation `anim`: shown, wanted
 * (+0x860), +0x85C = 1, the blend frames, +0x320 bits 2, 3, 15 cleared. */
void n_e62_StartAnim(void) {
    const u32 e = A0;
    GV(u8, e) = 1;
    EN_FLAGS(e) &= 0xFFFF7FF3u;
    GV(u16, e + 0x860) = (u16)A1;
    GV(u16, e + 0x85C) = 1;
    GV(u32, e + 0x8B0) = A2;
}

/* 80100088 (e, part, k): the animation event bit of part `part`, k
 * frames ahead (back when playing backwards). */
void n_e62_AnimEvent(void) {
    V0 = en_anim_event(A0, A1, A2);
}

/* 80100108's caller: the sign the original takes of a side test (0 counts
 * as negative). */
static s32 e62_sign(s32 v) { return v == 0 ? -1 : v / (v < 0 ? -v : v); }

/* 801001B0 (from, to): the first wall the path from -> to crosses from
 * its front, or -1. */
void n_e62_CrossedWall(void) {
    FRAME(0x60);
    const u32 from = A0, to = A1;
    u32 w = GV(u32, 0x800B60CC);
    const s32 n = GV(u8, 0x800B60C8);
    for (s32 i = 0;; ) {
        if (!(i < n)) break;
        GS(u32, sp + 0x10) = GV(u32, w + 0);
        GS(u32, sp + 0x18) = GV(u32, w + 4);
        GS(u32, sp + 0x20) = GV(u32, w + 8);
        GS(u32, sp + 0x28) = GV(u32, w + 0xC);
        s32 a = (s32)GCALL4(0x8007C04Cu, sp + 0x10, sp + 0x20, MEM_R32(from), MEM_R32(from + 8));
        if (a <= 0) {
            s32 b = (s32)GCALL4(0x8007C04Cu, sp + 0x10, sp + 0x20, MEM_R32(to), MEM_R32(to + 8));
            a = e62_sign(a);
            b = e62_sign(b);
            if ((s32)((u32)a * (u32)b) < 0) {
                s32 c = (s32)GCALL4(0x8007C04Cu, from, to, GS(u32, sp + 0x10), GS(u32, sp + 0x18));
                s32 d = (s32)GCALL4(0x8007C04Cu, from, to, GS(u32, sp + 0x20), GS(u32, sp + 0x28));
                c = e62_sign(c);
                d = e62_sign(d);
                if ((s32)((u32)c * (u32)d) < 0) { V0 = (u32)i; return; }
            }
        }
        w += 0x10;
        i++;
        LOOP_POLL(0x801004C0u);
    }
    V0 = (u32)-1;
}

/* 80100640 (rot, out, dist): the step dist ahead along rot (the GTE's
 * rotation from template 0x80065B90), rounded to 1/32. */
void n_e62_Advance(void) {
    FRAME(0x48);
    const u32 rot = A0, out = A1;
    const u32 m = sp + 0x10, v = sp + 0x30;
    for (u32 k = 0; k < 0x20; k += 4) GS(u32, m + k) = GV(u32, 0x80065B90 + k);
    GS(u16, v + 0) = 0;
    GS(u16, v + 2) = 0;
    GS(u16, v + 4) = (u16)(A2 << 5);
    GCALL2(0x8002AA68u, rot, m);
    GCALL1(0x8002A778u, m);
    GCALL1(0x8002A7A8u, m);
    GCALL3(0x8002A958u, v, out, sp + 0x38);
    for (u32 k = 0; k < 3; k++) GS(u16, v + k * 2) = (u16)(((s32)MEM_R32(out + k * 4) >> 4) & 1);
    for (u32 k = 0; k < 3; k++) MEM_W32(out + k * 4, (u32)((s32)MEM_R32(out + k * 4) >> 5));
    for (u32 k = 0; k < 3; k++) MEM_W32(out + k * 4, MEM_R32(out + k * 4) + (u32)(s32)GS(s16, v + k * 2));
}

/* 80100824 (e): pushed off the walls round it: looking 400 out in four
 * directions (from 45 degrees round), each one that crosses a wall moves
 * it 30 back the other way. */
void n_e62_WallsAround(void) {
    FRAME(0x38);
    const u32 e = A0;
    const s16 keep = GV(s16, e + 0x1C6);
    GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + 0x200) & 0xFFF);
    for (s32 i = 0;; ) {
        if (!(i < 4)) break;
        const u32 v = sp + 0x18;
        A0 = EN_ROT(e); A1 = v; A2 = (u32)-400;
        n_e62_Advance();
        GS(s32, v + 0) += GV(s32, e + 0x1B8);
        GS(s32, v + 8) += GV(s32, e + 0x1C0);
        A0 = EN_POS(e); A1 = v;
        n_e62_CrossedWall();
        if (V0 != (u32)-1) {
            GCALL3(F_ROT_STEP, EN_ROT(e), v, 0x1E);
            GV(s32, e + 0x87C) += GS(s32, v + 0);
            GV(s32, e + 0x884) += GS(s32, v + 8);
        }
        GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + 0x400) & 0xFFF);
        i++;
        LOOP_POLL(0x801009A8u);
    }
    GV(u16, e + 0x1C6) = (u16)keep;
}

/* 80100B1C (e): is there a wall between it and the player? */
void n_e62_WallToPlayer(void) {
    FRAME(0x20);
    A0 = EN_POS(A0); A1 = PLAYER_POS_ADDR;
    n_e62_CrossedWall();
    V0 = V0 != (u32)-1;
}

/* 80100BA0 (e, k): is the player between two lines out of it 100 long,
 * spread by k (0 narrow, 1 wide, else very narrow)? */
void n_e62_PlayerBetween(void) {
    FRAME(0x40);
    const u32 e = A0, k = A1;
    const u32 r = sp + 0x30;
    GS(u16, r + 4) = 0;
    GS(u16, r + 0) = 0;
    GS(u16, r + 2) = GV(u16, e + 0x1C6);
    GS(u16, r + 2) = (u16)(GS(u16, r + 2) + (k == 0 ? 0x71u : k == 1 ? 0x3F9u : 0x22u));
    GCALL3(F_ROT_STEP, r, sp + 0x20, 0x64);
    GS(s32, sp + 0x20) += GV(s32, e + 0x198);
    GS(s32, sp + 0x28) += GV(s32, e + 0x1A0);
    GS(u16, r + 2) = (u16)(GS(u16, r + 2) + (k == 0 ? 0xFF1Eu : k == 1 ? 0xF80Eu : 0xFFBCu));
    GCALL3(F_ROT_STEP, r, sp + 0x10, 0x64);
    GS(s32, sp + 0x10) += GV(s32, e + 0x198);
    GS(s32, sp + 0x18) += GV(s32, e + 0x1A0);
    if ((s32)GCALL4(0x8007C04Cu, EN_POS(e), sp + 0x20, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z) <= 0) { V0 = 0; return; }
    if ((s32)GCALL4(0x8007C04Cu, EN_POS(e), sp + 0x10, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z) >= 0) { V0 = 0; return; }
    V0 = 1;
}

/* 80100DC4 (e): 1 unless it and the player face each other (their yaws
 * 0x47D..0xB83 apart). */
void n_e62_NotFacing(void) {
    const u32 e = A0;
    s32 d = (s32)GV(s16, 0x800A8606) - (s32)GV(s16, e + 0x1C6);
    if (d < 0) d = -d;
    const u16 a = (u16)d;
    V0 = (a < 0x47D || !(a < 0xB84)) ? 1 : 0;
}

#define E62_WORK        GV(u32, 0x800FB3CC)   /* the current one's work block */
#define g_gameMode_     GV(s32, 0x800BB19C)
#define E62_ANIM(e)     GV(s16, (e) + 0x85E)

static u32 e62_call(void (*f)(void), u32 a0, u32 a1, u32 a2) { A0 = a0; A1 = a1; A2 = a2; f(); return V0; }
static s32 e62_side(u32 e, u32 p, s32 x, s32 z) { return (s32)GCALL4(0x8007C04Cu, EN_POS(e), p, (u32)x, (u32)z); }

/* 80100F5C (e, mode, step, yaw off, [quick]): turn towards a target:
 * mode -1 a fixed point (0x1CC8, -0x684), 0 the player, else the point
 * mode x 1000 off the player at their yaw + yaw off. Unless quick, it
 * doesn't turn when the player is already ahead and faced. Turning by
 * step towards the target's side (work flags +3 or +1), then on the
 * odd/even frame for its slot once more (twice), each time halving the
 * turn while it stays on that side. Returns the turn. */
void n_e62_TurnTo(void) {
    FRAME(0x48);
    const u32 e = A0;
    const s32 mode = (s32)A1;
    const u16 step = (u16)A2;
    const u32 quick = GS(u32, sp + 0x58);
    const u32 t = sp + 0x18, v = sp + 0x28;
    GS(u16, sp + 0x38) = 0;
    if (mode == -1) {
        GS(u32, t + 0) = 0x1CC8;
        GS(u32, t + 4) = 0;
        GS(u32, t + 8) = (u32)-0x684;
    } else if (mode == 0) {
        GS(u32, t + 0) = GV(u32, 0x800A85D8);
        GS(u32, t + 4) = GV(u32, 0x800A85DC);
        GS(u32, t + 8) = GV(u32, 0x800A85E0);
    } else {
        GS(u16, sp + 0x10) = GV(u16, 0x800A8604);
        GS(u16, sp + 0x12) = (u16)((GV(u16, 0x800A8606) + (u16)A3) & 0xFFF);
        GS(u16, sp + 0x14) = GV(u16, 0x800A8608);
        GCALL3(F_ROT_STEP, sp + 0x10, t, (u32)-100);
        GS(s32, t + 0) = (s32)((u32)GS(s32, t + 0) * 10u * (u32)mode) + GV(s32, 0x800A85D8);
        GS(s32, t + 8) = (s32)((u32)GS(s32, t + 8) * 10u * (u32)mode) + GV(s32, 0x800A85E0);
    }
    if (quick == 0 && e62_call(n_e62_PlayerBetween, e, 2, 0) != 0 && e62_call(n_e62_NotFacing, e, 0, 0) == 0) {
        V0 = 0;
        return;
    }
    GCALL3(F_ROT_STEP, EN_ROT(e), v, (u32)-100);
    GS(s32, v + 0) += GV(s32, e + 0x198);
    GS(s32, v + 8) += GV(s32, e + 0x1A0);
    GS(u16, sp + 0x3A) = GV(u16, e + 0x1C6);
    GS(u16, sp + 0x3C) = ((GV(u8, e + 0x314) ^ GV(u32, 0x800C3A90)) & 1) ? 1 : 0;
    const s32 tx = GS(s32, t + 0), tz = GS(s32, t + 8);
    if (e62_side(e, v, tx, tz) >= 0) {
        GS(u16, sp + 0x38) = step;
        GV(u16, E62_WORK) |= 3;
        while (GS(s16, sp + 0x3C) >= 0) {
            GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + step) & 0xFFF);
            GCALL3(F_ROT_STEP, EN_ROT(e), v, (u32)-100);
            GS(s32, v + 0) += GV(s32, e + 0x198);
            GS(s32, v + 8) += GV(s32, e + 0x1A0);
            if (e62_side(e, v, GS(s32, t + 0), GS(s32, t + 8)) >= 0) break;
            GS(u16, sp + 0x38) = (u16)(GS(s16, sp + 0x38) / 2);
            GS(u16, sp + 0x3C) = (u16)(GS(u16, sp + 0x3C) - 1);
            LOOP_POLL(0x8010131Cu);
        }
    } else {
        GS(u16, sp + 0x38) = (u16)(0u - step);
        GV(u16, E62_WORK) |= 1;
        while (GS(s16, sp + 0x3C) >= 0) {
            GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) - step) & 0xFFF);
            GCALL3(F_ROT_STEP, EN_ROT(e), v, (u32)-100);
            GS(s32, v + 0) += GV(s32, e + 0x198);
            GS(s32, v + 8) += GV(s32, e + 0x1A0);
            if (e62_side(e, v, GS(s32, t + 0), GS(s32, t + 8)) < 0) break;
            GS(u16, sp + 0x38) = (u16)(GS(s16, sp + 0x38) / 2);
            GS(u16, sp + 0x3C) = (u16)(GS(u16, sp + 0x3C) - 1);
            LOOP_POLL(0x80101460u);
        }
    }
    GV(u16, e + 0x1C6) = (u16)((GS(u16, sp + 0x3A) + GS(u16, sp + 0x38)) & 0xFFF);
    V0 = (u32)(s32)GS(s16, sp + 0x38);
}

/* 80101824 (e, v): every animated part's mode to v, its time to 0. */
void n_e62_PartsSet(void) {
    const u32 e = A0;
    const u8 v = (u8)A1;
    const s32 n = EN_NPARTS(e);
    for (s32 i = 0;; ) {
        if (!(i < n)) break;
        GV(u8, EN_ANIMPART(e, i) + 0xD) = v;
        GV(u16, EN_ANIMPART(e, i) + 0x10) = 0;
        i++;
        LOOP_POLL(0x801018E4u);
    }
}

/* 80101900 (e, kind): grab the player when the game allows it. */
void n_e62_Grab(void) {
    FRAME(0x18);
    const u32 e = A0, k = A1;
    if (g_gameMode_ != 1 || GV(u32, 0x800A28D0) != 0) return;
    GCALL3(FN_EN_GRAB_PLAYER, e, k, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 80101A34 (e): closing in: turning to the player (to the fixed point
 * round a wall, faster); walking (animation 1, on at 20) or running (2,
 * 80); a footstep at the animation's events. */
void n_e62_Approach(void) {
    FRAME(0x28);
    const u32 e = A0;
    GS(u32, sp + 0x10) = 0;
    if (e62_call(n_e62_WallToPlayer, e, 0, 0)) { A0 = e; A1 = (u32)-1; A2 = 0xC0; A3 = 0; }
    else { A0 = e; A1 = 0; A2 = 0x60; A3 = 0; }
    n_e62_TurnTo();
    if (E62_ANIM(e) == 1) {
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-20);
        GS(u32, sp + 0x18) = 8;
        GS(u32, sp + 0x1C) = 0;
    } else if (E62_ANIM(e) == 2) {
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x50);
        GS(u32, sp + 0x18) = 9;
        GS(u32, sp + 0x1C) = 2;
    }
    if (e62_call(n_e62_AnimEvent, e, 1, 2) || e62_call(n_e62_AnimEvent, e, 1, 10))
        GCALL3(0x8008127Cu, e, GS(u32, sp + 0x1C), GS(u32, sp + 0x18));
}

/* 80101BB8 (e): is the player in its wide cone? */
void n_e62_PlayerAhead(void) {
    FRAME(0x18);
    V0 = e62_call(n_e62_PlayerBetween, A0, 1, 0);
}

/* 80101C04 (e): may it attack: within 1600 (or 2200, 19 times in 20),
 * faced, the player in its narrow cone, not in game mode 3? */
void n_e62_CanAttack(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u32 d = (u32)EN_DIST(e);
    if (!(d < 0x641)) {
        if (!(d < 0x899)) { V0 = 0; return; }
        const s32 r = (s32)GCALL0(0x80011570u);
        if (r % 20 == 0) { V0 = 0; return; }
    }
    if (e62_call(n_e62_NotFacing, e, 0, 0) != 0) { V0 = 0; return; }
    if (e62_call(n_e62_PlayerBetween, e, 0, 0) == 0) { V0 = 0; return; }
    V0 = g_gameMode_ == 3 ? 0 : 1;
}

/* 80101D08 (e, run): to walking (action 1): unless already walking or
 * running, animation 2 to run (asked, or farther than 80000), else 1;
 * the animation noted in the work block (+6). */
void n_e62_Walk(void) {
    FRAME(0x18);
    const u32 e = A0, run = A1;
    if (E62_ANIM(e) != 1 && E62_ANIM(e) != 2) {
        if (run != 0 || 0x13880u < (u32)EN_DIST(e)) e62_call(n_e62_StartAnim, e, 2, 0x10);
        else e62_call(n_e62_StartAnim, e, 1, 0x10);
    }
    GV(u16, e + 0x318) = 1;
    GV(u8, E62_WORK + 6) = GV(u8, e + 0x85E);
}

/* 80101E6C (e): an attack by distance (odds from 0x8010335C, 0x80103362
 * or 0x80103368, under 1800 / 2000 / beyond): animation 4, 3 or 5;
 * action 2, its speed not yet set (work +7). */
void n_e62_Attack(void) {
    FRAME(0x20);
    const u32 e = A0;
    const s32 r = (s32)GCALL0(0x80011570u);
    s32 m = (r >> 3) % 100;
    const u32 d = (u32)EN_DIST(e);
    const u32 t = d < 0x708 ? 0x8010335Cu : d < 0x7D0 ? 0x80103362u : 0x80103368u;
    GS(u32, sp + 0x10) = t;
    m -= GV(s16, t);
    if (m < 0) {
        e62_call(n_e62_StartAnim, e, 4, 0x10);
    } else {
        m -= GV(s16, t + 2);
        e62_call(n_e62_StartAnim, e, m < 0 ? 3 : 5, 0x10);
    }
    GS(s32, sp + 0x14) = m;
    GV(u16, e + 0x318) = 2;
    GV(u8, E62_WORK + 7) = 0;
}

/* 8010200C (e): standing (animation 0, action 3) for 15 frames. */
void n_e62_Stand(void) {
    FRAME(0x18);
    const u32 e = A0;
    e62_call(n_e62_StartAnim, e, 0, 0x10);
    GV(u16, E62_WORK + 4) = 0xF;
    GV(u16, e + 0x318) = 3;
}

/* 80102138 (e): shot: the hits off its health and onto its stagger
 * count (work +8); dead, 0x80102068; staggered (125 or more, unless
 * attacking) it recoils (by the weapon: 6/7 light, 8/9 heavy; facing or
 * not), action 4. */
void n_e62_OnHit(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (EN_STATE(e) == 3) return;
    s32 sum = 0;
    for (s32 i = 0;; ) {
        if (EN_NHITS(e) < i) break;
        sum += EN_HIT_DMG(e, i);
        GV(u16, e + 0x31E) = (u16)(GV(u16, e + 0x31E) - GV(u16, e + 0x330 + (u32)i * 2));
        GV(u16, E62_WORK + 8) = (u16)(GV(u16, E62_WORK + 8) + GV(u16, e + 0x330 + (u32)i * 2));
        i++;
        LOOP_POLL(0x80102248u);
    }
    GS(s32, sp + 0x10) = sum;
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
    if (EN_ACTION(e) == 2) return;
    if (EN_HP(e) <= 0) { GCALL1(0x80102068u, e); return; }
    if (GV(u16, E62_WORK + 8) < 0x7D) return;
    GV(u16, E62_WORK + 8) = (u16)(GV(u16, E62_WORK + 8) - 0x7D);
    const int nf = e62_call(n_e62_NotFacing, e, 0, 0) != 0;
    if (GV(s16, GV(u32, 0x800A8580)) < 4) e62_call(n_e62_StartAnim, e, nf ? 7 : 6, 0x10);
    else e62_call(n_e62_StartAnim, e, nf ? 9 : 8, 0x10);
    GV(u16, e + 0x318) = 4;
}

/* 801023D4 (e): standing about: after its wait, the player in its wide
 * cone sets it walking; standing (0) when it can, it walks off (1);
 * walking, 0x80101978. */
void n_e62_IdleStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (GV(u16, E62_WORK + 4) != 0) {
        GV(u16, E62_WORK + 4) = (u16)(GV(u16, E62_WORK + 4) - 1);
    } else if (e62_call(n_e62_PlayerAhead, e, 0, 0)) {
        e62_call(n_e62_Walk, e, 0, 0);
        return;
    }
    if (E62_ANIM(e) == 0) {
        if (EN_FLAGS(e) & 0x40) e62_call(n_e62_StartAnim, e, 1, 0x10);
    } else if (E62_ANIM(e) == 1) {
        GCALL1(0x80101978u, e);
    }
}

/* 80102518 (e): walking: in game mode 3, 0x801020EC; able to, it attacks;
 * beyond 8000 it runs (work +6 2); closing in. */
void n_e62_WalkStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (g_gameMode_ == 3) { GCALL1(0x801020ECu, e); return; }
    if (e62_call(n_e62_CanAttack, e, 0, 0)) { e62_call(n_e62_Attack, e, 0, 0); return; }
    if (!((u32)EN_DIST(e) < 0x1F41u) && GV(u8, E62_WORK + 6) != 2) {
        e62_call(n_e62_StartAnim, e, 2, 0x10);
        GV(u8, E62_WORK + 6) = 2;
    }
    e62_call(n_e62_Approach, e, 0, 0);
}

/* 801025FC / 801028E0 (e): nothing. */
void n_e62_Nop1(void) {}
void n_e62_Nop2(void) {}

/* 80102620 (e): attacking (animations 3-5): its speed at the event 9 (3)
 * or 5 ahead; at the end standing (or dead, 0x80102068); at the strike
 * (9 or 7 ahead) it grabs the player (kind 7, 8 or 6) within 2200 when
 * it can, faced and in its narrow cone. */
void n_e62_AttackStep(void) {
    FRAME(0x30);
    const u32 e = A0;
    GS(u32, sp + 0x20) = E62_ANIM(e) == 3 ? 9 : 5;
    if (e62_call(n_e62_AnimEvent, e, 1, GS(u32, sp + 0x20)) && GV(u8, E62_WORK + 7) == 0) {
        const s32 a = E62_ANIM(e);
        if (a == 3) GS(u32, sp + 0x18) = 4;
        else if (!(a < 3) && a < 6) GS(u32, sp + 0x18) = 5;
        GCALL2(0x80080718u, e, GS(u32, sp + 0x18));
        GV(u8, E62_WORK + 7) = 1;
    }
    GS(u32, sp + 0x1C) = E62_ANIM(e) == 3 ? 9 : 7;
    if (e62_call(n_e62_AnimEvent, e, 1, 1)) {
        if (EN_HP(e) <= 0) GCALL1(0x80102068u, e);
        else e62_call(n_e62_Stand, e, 0, 0);
        return;
    }
    if (!e62_call(n_e62_AnimEvent, e, 1, GS(u32, sp + 0x1C))) return;
    switch (E62_ANIM(e)) {
    case 3: GS(u32, sp + 0x10) = 7; GS(u32, sp + 0x14) = 0x898; break;
    case 4: GS(u32, sp + 0x10) = 8; GS(u32, sp + 0x14) = 0x898; break;
    case 5: GS(u32, sp + 0x10) = 6; GS(u32, sp + 0x14) = 0x898; break;
    }
    if (!((u32)EN_DIST(e) < GS(u32, sp + 0x14))) return;
    if (!(EN_FLAGS(e) & 0x40)) return;
    if (e62_call(n_e62_NotFacing, e, 0, 0) != 0) return;
    if (e62_call(n_e62_PlayerBetween, e, 0, 0) == 0) return;
    e62_call(n_e62_Grab, e, GS(u32, sp + 0x10), 0);
}

/* 80102904 (e): standing: when its wait runs out it attacks if it can,
 * else runs at the player. */
void n_e62_StandStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u16 w = (u16)(GV(u16, E62_WORK + 4) - 1);
    GV(u16, E62_WORK + 4) = w;
    if (w != 0) return;
    if (e62_call(n_e62_CanAttack, e, 0, 0)) e62_call(n_e62_Attack, e, 0, 0);
    else e62_call(n_e62_Walk, e, 1, 0);
}

/* 801029A4 / 80102A50 / 80102B3C / 80102D7C (e): nothing. */
void n_e62_Nop3(void) {}
void n_e62_Nop4(void) {}
void n_e62_Nop5(void) {}
void n_e62_Nop6(void) {}

/* 801029C8 (e): recoiling: at the animation's event (20 ahead for
 * animation 6, else 2) it runs at the player. */
void n_e62_RecoilStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    GS(u32, sp + 0x10) = E62_ANIM(e) == 6 ? 0x14 : 2;
    if (e62_call(n_e62_AnimEvent, e, 1, GS(u32, sp + 0x10))) e62_call(n_e62_Walk, e, 1, 0);
}

/* 80102A74 (e): dying: at the animation's end its parts still and it is
 * done (+0x320 | 0x10007). */
void n_e62_DieStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (!e62_call(n_e62_AnimEvent, e, 1, 1)) return;
    e62_call(n_e62_PartsSet, e, 0, 0);
    EN_FLAGS(e) |= 4;
    EN_FLAGS(e) |= 1;
    EN_FLAGS(e) |= 0x10000;
    EN_FLAGS(e) |= 2;
}

/* 80102BD8 / 80102CF0 (e): states 1 and 2: the action's two handlers
 * (0x80103370, 0x8010338C). */
static void e62_action(u32 e) {
    GCALL1(GV(u32, 0x80103370u + (u32)((s32)EN_ACTION(e) << 2)), e);
    GCALL1(GV(u32, 0x8010338Cu + (u32)((s32)EN_ACTION(e) << 2)), e);
}
void n_e62_StateActive(void) { FRAME(0x18); e62_action(A0); }
void n_e62_StateHit(void) { FRAME(0x18); e62_action(A0); }

/* 80102E54 (e): every frame: its work block (0x800FB3C0; last frame's
 * flags kept at +2), the state's handler (0x801033A8), the hits (then
 * 0x800800E0 and speed 6) and the push off the walls. */
void n_e62_Update(void) {
    FRAME(0x20);
    const u32 e = A0;
    GS(u32, sp + 0x10) = e;
    E62_WORK = 0x800FB3C0u;
    GV(u16, E62_WORK + 2) = GV(u16, E62_WORK);
    GV(u16, E62_WORK) = 0;
    GCALL1(GV(u32, 0x801033A8u + (u32)((s32)EN_STATE(e) << 2)), e);
    if (EN_FLAGS(e) & 0x10) {
        EN_FLAGS(e) &= ~0x10u;
        e62_call(n_e62_OnHit, e, 0, 0);
        GCALL1(0x800800E0u, e);
        GCALL2(0x80080718u, e, 6);
    }
    e62_call(n_e62_WallsAround, e, 0, 0);
}

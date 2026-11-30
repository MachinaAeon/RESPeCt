/* The final boss's second form (enemy program ENEMPROG 48, loaded in
 * enemy slot A at 0x800F8000; enemy type 0x21, 900 hit points). It comes
 * in when the first form (type 0x20, in slot B, final_boss.c) is beaten:
 * the tyrant Hypnos mutated. Much of its code is the first form's again
 * (the same source compiled into this program), with its own numbers.
 *
 * hypnos_Update (0x800FC220) runs every frame for each one: it picks the
 * work block, counts animation frames, runs the state's handler (table
 * 0x800FC888; state 1, hypnos_StateActive, runs the action's handler from
 * 0x800FC828), takes the hits (hypnos_TakeHits) and, once a grab is over
 * (HY_GRABBED), puts the player's record back from the copy it kept.
 * Actions (and the animation of the same number): 0 idle, 1 walk, 2 run,
 * 3 and 4 swipes, 5 take-off, 6 jump, 7 stagger, 8 dying, 9 crouch,
 * 10 lunge, 11 roar, 12 and 13 airborne, 14 and 15 landing, 16 jump
 * aside, 17 back up, 18 its landing, 20 closing in, 21 the close attack,
 * 22 before the grab, 23 the grab.
 *
 * What it is doing (HY_MODE): 0 idle, 1 stalking, 2 attacking, 3 player
 * dead, 4 dodging, 5 dying, 6 leaping in from far, 7 staggered, 8 turning
 * on the player from behind them, 9 closing in.
 *
 * Each one has a 0x1C-byte work block (0x800FC89C + slot * 0x1C; the
 * current one's address is kept at 0x800FC8F0, see HY_*).
 *
 * Left translated, as nothing in the game reaches them: the idle wake-up
 * (0x800F95D8, its first form's), the roar from idle (0x800F95A4: it
 * never idles in mode 0), states 0, 2 and 3 (0x800FC098: becomes
 * active; 0x800FC0E0, 0x800FC11C: copies of hypnos_StateActive), action
 * 19 (0x800FB6F8, nothing) and a model part hook (0x800FBFD8).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_hypnos_CrossedWall(void);
void n_hypnos_WallAhead(void);
void n_hypnos_SideWalls(void);
void n_hypnos_PlayerWalls(void);
void n_hypnos_PlayerInCone(void);
void n_hypnos_TurnTo(void);
void n_hypnos_BehindPlayer(void);
void n_hypnos_PlayerSide(void);
void n_hypnos_NotFacing(void);
void n_hypnos_Grab(void);
void n_hypnos_SetPartsDir(void);
void n_hypnos_AnimEvent(void);
void n_hypnos_Lift(void);
void n_hypnos_Land(void);
void n_hypnos_StepSound(void);
void n_hypnos_Anim(void);
void n_hypnos_Blocked(void);
void n_hypnos_PickAttack(void);
void n_hypnos_CheckClose(void);
void n_hypnos_CheckFar(void);
void n_hypnos_CheckFar2(void);
void n_hypnos_CheckLunge(void);
void n_hypnos_CheckMid(void);
void n_hypnos_TryGrab(void);
void n_hypnos_Dodge(void);
void n_hypnos_Evade(void);
void n_hypnos_StartMoving(void);
void n_hypnos_CheckBehind(void);
void n_hypnos_Roar(void);
void n_hypnos_IdleWait(void);
void n_hypnos_StalkStep(void);
void n_hypnos_RushStep(void);
void n_hypnos_LeapUp(void);
void n_hypnos_LeapIn(void);
void n_hypnos_Crouch(void);
void n_hypnos_Nop(void);
void n_hypnos_Sidestep(void);
void n_hypnos_HopUp(void);
void n_hypnos_HopDown(void);
void n_hypnos_BackUp(void);
void n_hypnos_BackDown(void);
void n_hypnos_ArcUp(void);
void n_hypnos_ArcIn(void);
void n_hypnos_StaggerWait(void);
void n_hypnos_FlipUp(void);
void n_hypnos_FlipDown(void);
void n_hypnos_IdleAct(void);
void n_hypnos_WalkAct(void);
void n_hypnos_RunAct(void);
void n_hypnos_SwipeAct(void);
void n_hypnos_Swipe2Act(void);
void n_hypnos_TakeOffAct(void);
void n_hypnos_JumpAct(void);
void n_hypnos_StaggerAct(void);
void n_hypnos_DieAct(void);
void n_hypnos_CrouchAct(void);
void n_hypnos_LungeAct(void);
void n_hypnos_RoarAct(void);
void n_hypnos_AirAct(void);
void n_hypnos_Air2Act(void);
void n_hypnos_LandAct(void);
void n_hypnos_Land2Act(void);
void n_hypnos_AsideAct(void);
void n_hypnos_BackAct(void);
void n_hypnos_BackLandAct(void);
void n_hypnos_CloseAct(void);
void n_hypnos_Close2Act(void);
void n_hypnos_PreGrabAct(void);
void n_hypnos_GrabAct(void);
void n_hypnos_OnHit(void);
void n_hypnos_TakeHits(void);
void n_hypnos_Init(void);
void n_hypnos_StateActive(void);
void n_hypnos_StateNone(void);
void n_hypnos_Setup(void);
void n_hypnos_Update(void);

/* ---- the work block ---- */
#define HY               GV(u32, 0x800FC8F0)
#define HY_MODE          GV(u8, HY + 0x01)    /* what it is doing (see the top) */
#define HY_STARTED       GV(u8, HY + 0x02)
#define HY_INIT          GV(u8, HY + 0x03)
#define HY_FAR           GV(u8, HY + 0x04)    /* leaping in from far */
#define HY_LUNGED        GV(u8, HY + 0x06)
#define HY_MID           GV(u8, HY + 0x07)
#define HY_GRABBED       GV(u8, HY + 0x08)    /* the player's record to put back */
#define HY_SIDE          GV(u8, HY + 0x09)    /* sidestep: 1 one way, 2 the other */
#define HY_HITS          GV(u8, HY + 0x0A)    /* hits towards a stagger */
#define HY_ROARED        GV(u8, HY + 0x0B)
#define HY_TIME          GV(s16, HY + 0x0C)   /* timer, or vertical speed */
#define HY_TIME2         GV(s16, HY + 0x0E)
#define HY_FRAME         GV(s16, HY + 0x10)   /* animation frame counter */
#define HY_PREV_FRAME    GV(s16, HY + 0x12)
#define HY_ANIM_FRAME    GV(s16, HY + 0x14)   /* last frame's animation frame */
#define HYPNOS_WORK_BASE 0x800FC89Cu
#define HYPNOS_WORK_SIZE 0x1C

#define HYPNOS_ACTIONS   0x800FC828u
#define HYPNOS_STATES    0x800FC888u
#define HYPNOS_PLAYER_COPY 0x800FCDACu        /* the player's record (0x50 bytes), kept during a grab */
#define HYPNOS_HIT_FACTORS  0x800FC620u
#define HYPNOS_PARAMS       0x800FC818u
#define HYPNOS_MODEL        0x800FC714u       /* its hit-part table */
#define g_hypnosGrabArg  GV(s16, 0x800FC62C)
#define g_gameMode       GV(s32, 0x800BB19C)
#define g_playerHp       GV(s16, 0x800A8584)
#define g_currentWeapon  GV(u32, 0x800A8580)   /* pointer: *it is the weapon ID */
#define FN_MODEL_RESET   0x80073C5Cu   /* (e) */
#define FN_MOVE_COLLIDE  0x8007CB9Cu   /* (pos, step, flag) */
#define FN_HY_START_ROAR 0x800F95A4u   /* (e): roar (action 11) once it sees the player; translated */

static u32 hy_call(void (*f)(void), u32 a0, u32 a1, u32 a2) {
    A0 = a0; A1 = a1; A2 = a2;
    f();
    return V0;
}

/* rand() % n (signed) */
static s32 hy_rand(s32 n) { return (s32)en_rand() % n; }

/* Its sound bank: 5 for the first of them (+0x84E 0), else 3. */
static u32 hy_bank(u32 e) { return GV(s16, e + 0x84E) == 0 ? 5 : 3; }

/* Has the animation reached its end (frame +0x16 not behind +0x14)? */
static int hy_anim_done(u32 e) {
    u32 an = EN_ANIMSTATE(e);
    return !(GV(u16, an + 0x16) < GV(u16, an + 0x14));
}

static s32 hy_sign(s32 v) {
    if (v == 0) return -1;
    return mips_div(v, v >= 0 ? v : (s32)(0u - (u32)v));
}

/* 800F805C (from, to): the first wall the path crosses coming from its
 * front, or -1 (each side taken as v / |v|, 0 counting as -1). The wall's
 * ends are copied to the stack for the side tests. */
void n_hypnos_CrossedWall(void) {
    FRAME(0x60);
    u32 from = A0, to = A1;
    u32 n = GV(u8, EP_WALLS_N);
    u32 w = GV(u32, EP_WALLS_N + 4);
    u32 a = sp + 0x10, b = sp + 0x20;
    GS(u32, sp + 0x30) = n;
    for (u32 i = 0; (s32)i < (s32)n; i++, w += 16) {
        GS(u32, a) = GV(u32, w);
        GS(u32, a + 8) = GV(u32, w + 4);
        GS(u32, b) = GV(u32, w + 8);
        GS(u32, b + 8) = GV(u32, w + 12);
        s32 s2 = (s32)gcall(FN_LINE_SIDE, a, b, MEM_R32(from), MEM_R32(from + 8));
        s32 s1 = (s32)gcall(FN_LINE_SIDE, a, b, MEM_R32(to), MEM_R32(to + 8));
        s32 s0 = (s32)gcall(FN_LINE_SIDE, from, to, GS(u32, a), GS(u32, a + 8));
        s32 s3 = (s32)gcall(FN_LINE_SIDE, from, to, GS(u32, b), GS(u32, b + 8));
        s32 g2 = hy_sign(s2), g1 = hy_sign(s1), g0 = hy_sign(s0), g3 = hy_sign(s3);
        if ((s32)((u32)g2 * (u32)g1) < 0 && (s32)((u32)g0 * (u32)g3) < 0 && s2 <= 0) { V0 = i; return; }
        if ((s32)(i + 1) < (s32)n) LOOP_POLL(0x800F8214);
    }
    V0 = (u32)-1;
}

/* 800F8250 (e, k): the wall between e and the point k x 1000 ahead of
 * it, or -1. */
void n_hypnos_WallAhead(void) {
    FRAME(0x30);
    V0 = en_wall_ahead(sp + 0x10, A0, A1, 0x800F805Cu);
}

/* 800F832C (e, k): walls beside e, k x 1000 out: bit 0 on one side (yaw
 * + 0x400), bit 1 on the other (yaw + 0xC00). */
void n_hypnos_SideWalls(void) {
    FRAME(0x20);
    u32 e = A0, k = A1;
    u16 yaw = GV(u16, e + 0x1C6);
    GV(u16, e + 0x1C6) = (u16)((yaw + 0x400) & 0xFFF);
    s32 r = (s32)hy_call(n_hypnos_WallAhead, e, k, 0);
    GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + 0x800) & 0xFFF);
    s32 l = (s32)hy_call(n_hypnos_WallAhead, e, k, 0);
    u32 bits = r != -1;
    if (l != -1) bits |= 2;
    GV(u16, e + 0x1C6) = yaw;
    V0 = bits;
}

/* 800F83B4 (k): walls beside the player, k x 1000 out: bit 1 on their
 * right (yaw + 0x400), bit 0 on their left (yaw + 0xC00). */
void n_hypnos_PlayerWalls(void) {
    FRAME(0x38);
    V0 = en_player_walls(sp + 0x10, A0, 0x800F805Cu);
}

/* 800F8588 (e, half): is the player within yaw +-half of e? */
void n_hypnos_PlayerInCone(void) {
    FRAME(0x50);
    V0 = en_player_in_cone_r(sp, A0, A1);
}

/* 800F869C (e, dist, step): unless the target is already in its cone
 * (+-0x71), turn by step towards it: the player (dist 0), or the point
 * dist x 1000 in front of them. Returns the turn made (0: none). */
void n_hypnos_TurnTo(void) {
    FRAME(0x48);
    V0 = en_turn_to(sp, A0, A1, A2, 0x800F8588u);
}

/* 800F87F4 (e): is e behind the player (their yaw + 0x800 +-0x226)? */
void n_hypnos_BehindPlayer(void) {
    FRAME(0x50);
    u32 e = A0;
    u32 rot = sp + 0x30, left = sp + 0x20, right = sp + 0x10;
    GS(u16, rot + 0) = GV(u16, g_player + 0x44);
    u16 yaw = GV(u16, g_player + 0x46);
    u16 rz = GV(u16, g_player + 0x48);
    GS(u16, rot + 2) = (u16)(yaw + 0x800);
    GS(u16, rot + 4) = rz;
    GS(u16, rot + 2) = (u16)((yaw + 0x5DA) & 0xFFF);
    gcall(F_ROT_STEP, rot, left, (u32)-100, 0);
    MEM_W32(left, MEM_R32(left) + GV(u32, PLAYER_POS_ADDR));
    MEM_W32(left + 8, MEM_R32(left + 8) + GV(u32, PLAYER_POS_ADDR + 8));
    GS(u16, rot + 2) = (u16)(GS(u16, rot + 2) + 0x44C);
    gcall(F_ROT_STEP, rot, right, (u32)-100, 0);
    MEM_W32(right, MEM_R32(right) + GV(u32, PLAYER_POS_ADDR));
    MEM_W32(right + 8, MEM_R32(right + 8) + GV(u32, PLAYER_POS_ADDR + 8));
    if ((s32)gcall(FN_LINE_SIDE, PLAYER_POS_ADDR, left, (u32)EN_X(e), (u32)EN_Z(e)) <= 0) { V0 = 0; return; }
    V0 = (s32)gcall(FN_LINE_SIDE, PLAYER_POS_ADDR, right, (u32)EN_X(e), (u32)EN_Z(e)) < 0;
}

/* 800F8910 (e): which side of the player's facing e is on: 0 straight
 * ahead or behind, 1 one side, 2 the other. */
void n_hypnos_PlayerSide(void) {
    FRAME(0x30);
    u32 e = A0, v = sp + 0x10;
    gcall(F_ROT_STEP, PLAYER_ROT_ADDR, v, (u32)-100, 0);
    MEM_W32(v + 0, MEM_R32(v + 0) + GV(u32, PLAYER_POS_ADDR));
    MEM_W32(v + 4, MEM_R32(v + 4) + GV(u32, PLAYER_POS_ADDR + 4));
    MEM_W32(v + 8, MEM_R32(v + 8) + GV(u32, PLAYER_POS_ADDR + 8));
    s32 s = (s32)gcall(FN_LINE_SIDE, PLAYER_POS_ADDR, v, (u32)EN_X(e), (u32)EN_Z(e));
    V0 = s == 0 ? 0 : s > 0 ? 1 : 2;
}

/* 800F89B4 (e): 1 unless e and the player face each other (yaws
 * 0x4E1..0xB1F apart). */
void n_hypnos_NotFacing(void) {
    V0 = en_not_facing(A0, 0x4E1, 0x63F);
}

/* 800F89E8 (e, arg): grab the player (argument kept at 0x800FC62C) if
 * the game allows it. */
void n_hypnos_Grab(void) {
    FRAME(0x18);
    u32 e = A0, arg = A1;
    if (g_gameMode != 1 || ep_grabLock != 0 || ep_grabLock2 != 0) return;
    g_hypnosGrabArg = (s16)arg;
    gcall(FN_EN_GRAB_PLAYER, e, 6, 0, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 800F8A54 (e, dir): every animated part played in direction dir (+0xD),
 * from its start (+0x10). */
void n_hypnos_SetPartsDir(void) {
    u32 e = A0;
    u8 dir = (u8)A1;
    s32 n = EN_NPARTS(e);
    if (n <= 0) { V0 = e + 0x1D4; return; }
    for (s32 i = 0;;) {
        u32 p = EN_ANIMPART(e, i);
        i++;
        GV(u8, p + 0xD) = dir;
        GV(u16, p + 0x10) = 0;
        if (!(i < n)) break;
        LOOP_POLL(0x800F8A88);
    }
    V0 = 0;
}
static void hy_parts_dir(u32 e, u32 dir) { hy_call(n_hypnos_SetPartsDir, e, dir, 0); }

/* 800F8A98 (e, part, k): the event bit of animated part `part`, k frames
 * ahead (or back when playing backwards). */
void n_hypnos_AnimEvent(void) {
    V0 = en_anim_event(A0, A1, A2);
}
static u32 hy_event(u32 e) { return hy_call(n_hypnos_AnimEvent, e, 1, 1); }

/* 800F8AFC (e, dy): rise by dy (model height +0xB0 and y). */
void n_hypnos_Lift(void) {
    en_lift(A0, A1);
}

/* 800F8B28 (e): 1 while still in the air; else land (height 0) with a
 * thud, 0. */
void n_hypnos_Land(void) {
    FRAME(0x18);
    u32 e = A0;
    if (GV(s32, GV(u32, e + 0x8BC) + 0xB0) < 0) { V0 = 1; return; }
    GV(u32, e + 0x19C) = 0;
    GV(u32, GV(u32, e + 0x8BC) + 0xB0) = 0;
    EN_VY(e) = 0;
    gcall(FN_EN_SOUND_EX, e, hy_bank(e), 0x1B, 0x23);
    V0 = 0;
}

/* 800F8B90 (e, f1, f2, run): a footstep on reaching animation frame f1
 * or f2 (sound 16 walking, 18 running). */
void n_hypnos_StepSound(void) {
    FRAME(0x18);
    u32 e = A0;
    s32 f1 = (s32)A1, f2 = (s32)A2;
    u32 run = A3;
    s32 f = HY_FRAME;
    if (!((f == f1 && HY_PREV_FRAME != f) || (f == f2 && HY_PREV_FRAME != f2))) return;
    if (run == 0) gcall(FN_EN_SOUND_EX, e, hy_bank(e), 0x10, 0x1E);
    else gcall(FN_EN_SOUND_EX, e, hy_bank(e), 0x12, 0x1F);
}

/* 800F8C34 (e, anim, blend): start an action / animation. */
void n_hypnos_Anim(void) {
    u32 e = A0;
    HY_FRAME = 0;
    HY_ROARED = 0;
    en_start_anim(e, A1, A2);
    V0 = 1;
}
static void hy_anim(u32 e, u32 anim, u32 blend) { hy_call(n_hypnos_Anim, e, anim, blend); }

/* Its sound by distance (bank by hy_bank). */
static void hy_sound(u32 e, u32 sound) { gcall(FN_EN_SOUND, e, hy_bank(e), sound, 0); }

/* 800F8C78 (e): what keeps it from attacking: 1 the player is over 2000
 * away, 2 a wall ahead, 3 walls beside it; 0 nothing. */
void n_hypnos_Blocked(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!((u32)EN_DIST(e) < 0x7D1)) { V0 = 1; return; }
    if ((s32)hy_call(n_hypnos_WallAhead, e, 1, 0) != -1) { V0 = 2; return; }
    V0 = hy_call(n_hypnos_SideWalls, e, 1, 0) != 0 ? 3 : 0;
}

/* 800F8CE8 (e): attack (mode 2): grab when nothing is in the way (22,
 * 40% of the time), else a swipe (3 or 4; within 2500, 3 70% of the
 * time). */
void n_hypnos_PickAttack(void) {
    FRAME(0x20);
    u32 e = A0;
    s32 r = hy_rand(100);
    u32 anim;
    if (hy_call(n_hypnos_Blocked, e, 0, 0) == 0 && r < 0x28) anim = 0x16;
    else if (!((u32)EN_DIST(e) < 0x9C5)) anim = 4;
    else anim = r < 0x46 ? 3 : 4;
    HY_MODE = 2;
    hy_anim(e, anim, 0x40);
}

/* 800F8DA0 (e): close enough to attack? 0 when it starts one, else why
 * not: 4 player not in its cone, 3 not seen, 2 not facing, 1 too far
 * (2000). */
void n_hypnos_CheckClose(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_call(n_hypnos_PlayerInCone, e, 0x71, 0)) { V0 = 4; return; }
    if (!(EN_FLAGS(e) & EF_SEES)) { V0 = 3; return; }
    if (hy_call(n_hypnos_NotFacing, e, 0, 0)) { V0 = 2; return; }
    if (!((u32)EN_DIST(e) < 0x7D0)) { V0 = 1; return; }
    A0 = e;
    n_hypnos_PickAttack();
    V0 = 0;
}
static u32 hy_close(u32 e) { return hy_call(n_hypnos_CheckClose, e, 0, 0); }

/* The checks the leap and lunge tests start with: 0 when they pass, else
 * `cone` not in its cone, 1 not facing, 2 not seen. */
static u32 hy_check_start(u32 e, u32 cone) {
    if (!hy_call(n_hypnos_PlayerInCone, e, 0x71, 0)) return cone;
    if (hy_call(n_hypnos_NotFacing, e, 0, 0)) return 1;
    if (!(EN_FLAGS(e) & EF_SEES)) return 2;
    return 0;
}

/* 800F8E14 (e): leap in from far (mode 6: 8001..8999 away, running, 40%
 * of the time)? 0 when it leaps, else 7 not in its cone, 1 not facing,
 * 2 not seen, 3 not running, 4 too far, 5 too close, 6 by chance. */
void n_hypnos_CheckFar(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 why = hy_check_start(e, 7);
    if (why) { V0 = why; return; }
    if (EN_ACTION(e) != 2) { V0 = 3; return; }
    u32 d = (u32)EN_DIST(e);
    if (!(d < 0x2328)) { HY_FAR = 0; V0 = 4; return; }
    if (d < 0x1F41) { V0 = 5; return; }
    if (hy_rand(100) < 0x3C) { V0 = 6; return; }
    HY_FAR = 1;
    HY_MODE = 6;
    hy_anim(e, 5, 0x20);
    V0 = 0;
}

/* 800F8F24 (e): the same from 6001..7999, staying in its mode. */
void n_hypnos_CheckFar2(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 why = hy_check_start(e, 7);
    if (why) { V0 = why; return; }
    if (EN_ACTION(e) != 2) { V0 = 3; return; }
    u32 d = (u32)EN_DIST(e);
    if (!(d < 0x1F40)) { HY_FAR = 0; V0 = 4; return; }
    if (d < 0x1771) { V0 = 5; return; }
    if (hy_rand(100) < 0x3C) { V0 = 6; return; }
    HY_FAR = 1;
    hy_anim(e, 5, 0x20);
    V0 = 0;
}

/* 800F9028 (e): crouch to lunge (action 9) from 5001..5999, 70% of the
 * time? 0 when it does, else 6 not in its cone, 1 not facing, 2 not
 * seen, 3 too far, 4 too close, 5 by chance. */
void n_hypnos_CheckLunge(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 why = hy_check_start(e, 6);
    if (why) { V0 = why; return; }
    u32 d = (u32)EN_DIST(e);
    if (!(d < 0x1770)) { HY_LUNGED = 0; V0 = 3; return; }
    if (d < 0x1389) { V0 = 4; return; }
    if (hy_rand(100) < 0x1E) { V0 = 5; return; }
    HY_LUNGED = 1;
    hy_anim(e, 9, 0x20);
    V0 = 0;
}

/* 800F911C (e): take off to close in (mode 9) from 4001..4999, 40% of
 * the time? 0 when it does, else as hypnos_CheckLunge. */
void n_hypnos_CheckMid(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 why = hy_check_start(e, 6);
    if (why) { V0 = why; return; }
    u32 d = (u32)EN_DIST(e);
    if (!(d < 0x1388)) { HY_MID = 0; V0 = 3; return; }
    if (d < 0xFA1) { V0 = 4; return; }
    if (hy_rand(100) < 0x3C) { V0 = 5; return; }
    HY_MID = 1;
    HY_MODE = 9;
    hy_anim(e, 5, 0x20);
    V0 = 0;
}

/* 800F921C (e, range, arg): grab the player if seen, facing, nearer than
 * range and in its cone (0); else 1 not seen, 2 not facing, 3 too far,
 * 4 not in its cone. */
void n_hypnos_TryGrab(void) {
    FRAME(0x20);
    u32 e = A0, range = A1, arg = A2;
    if (!(EN_FLAGS(e) & EF_SEES)) { V0 = 1; return; }
    if (hy_call(n_hypnos_NotFacing, e, 0, 0)) { V0 = 2; return; }
    if (!((u32)EN_DIST(e) < range)) { V0 = 3; return; }
    if (!hy_call(n_hypnos_PlayerInCone, e, 0x71, 0)) { V0 = 4; return; }
    hy_call(n_hypnos_Grab, e, (u32)(s32)(s16)arg, 0);
    V0 = 0;
}
static u32 hy_try_grab(u32 e, u32 range, u32 arg) { return hy_call(n_hypnos_TryGrab, e, range, arg); }

/* 800F92C0 (e, wall): get out of the way. With walls on both sides of the
 * player (or something else from their wall test) it jumps back (6), or
 * aside when there is a wall ahead of it (`wall` not -1: 16), 1. Else it
 * runs, sidestepping away from the wall beside the player, or from their
 * facing, or at random (action 2, HY_SIDE the way), 0. */
void n_hypnos_Dodge(void) {
    FRAME(0x20);
    u32 e = A0;
    s32 wall = (s32)A1;
    s32 walls = (s32)hy_call(n_hypnos_PlayerWalls, 1, 0, 0);
    u32 side;
    if (walls == 1) {
        side = 2;
    } else if (walls == 2) {
        side = 1;
    } else if (walls == 0) {
        s32 s = (s32)hy_call(n_hypnos_PlayerSide, e, 0, 0);
        if (s == 1) {
            side = hy_call(n_hypnos_NotFacing, e, 0, 0) == 0 ? 1 : 2;
        } else if (s == 0) {
            side = (en_rand() & 1) == 0 ? 2 : 1;
        } else if (s == 2) {
            side = hy_call(n_hypnos_NotFacing, e, 0, 0) != 0 ? 1 : (u32)s;
        } else {
            hy_anim(e, 2, 2);
            V0 = 0;
            return;
        }
    } else {
        hy_anim(e, wall == -1 ? 6 : 0x10, 0x20);
        V0 = 1;
        return;
    }
    HY_SIDE = (u8)side;
    hy_anim(e, 2, 2);
    V0 = 0;
}

/* 800F941C (e): after enough hits: with no wall 5000 ahead jump back (6,
 * 30% of the time), else jump aside (16, 60%), or dodge. */
void n_hypnos_Evade(void) {
    FRAME(0x20);
    u32 e = A0;
    s32 r = hy_rand(100);
    s32 wall = (s32)hy_call(n_hypnos_WallAhead, e, 5, 0);
    if (wall == -1) {
        if (r < 0x1E) hy_anim(e, 6, 0x20);
        else hy_call(n_hypnos_Dodge, e, (u32)wall, 0);
    } else {
        if (r < 0x3C) hy_anim(e, 0x10, 0x20);
        else hy_call(n_hypnos_Dodge, e, (u32)wall, 0);
    }
    V0 = 0;
}

/* 800F94D4 (e): run when it sees the player (1), else walk (0). */
void n_hypnos_StartMoving(void) {
    FRAME(0x18);
    u32 e = A0;
    if (EN_FLAGS(e) & EF_SEES) { hy_anim(e, 2, 0x10); V0 = 1; }
    else { hy_anim(e, 1, 0x10); V0 = 0; }
}

/* 800F9520 (e): behind the player within 5000 and facing them: turn on
 * them (jump back, action 6, mode 8), 0; else 1 too far, 2 not behind
 * them, 3 not in its cone. */
void n_hypnos_CheckBehind(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!((u32)EN_DIST(e) < 0x1389)) { V0 = 1; return; }
    if (!hy_call(n_hypnos_BehindPlayer, e, 0, 0)) { V0 = 2; return; }
    if (!hy_call(n_hypnos_PlayerInCone, e, 0x71, 0)) { V0 = 3; return; }
    HY_MODE = 8;
    hy_anim(e, 6, 0x10);
    V0 = 0;
}

/* 800F9628 (e): roar (action 11), then stalk (mode 1). */
void n_hypnos_Roar(void) {
    FRAME(0x18);
    u32 e = A0;
    HY_MODE = 1;
    hy_anim(e, 0xB, 0x80);
}

/* 800F965C (e): idle: wait 20..39 frames, then attack or move. */
void n_hypnos_IdleWait(void) {
    FRAME(0x18);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = (s16)(hy_rand(20) + 0x14);
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        HY_TIME -= 1;
        if (HY_TIME != -1) return;
        EN_STEP(e) += 1;
        /* fall through */
    case 2:
        if (hy_close(e)) hy_call(n_hypnos_StartMoving, e, 0, 0);
        return;
    }
}

/* 800F9764 (e): stalk: walk on (80 a frame), leap, crouch, turn on the
 * player or attack when it can, else turn to the player (and run once it
 * sees them). */
void n_hypnos_StalkStep(void) {
    FRAME(0x18);
    u32 e = A0;
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x50, 0);
    if (!hy_call(n_hypnos_CheckFar2, e, 0, 0)) return;
    if (!hy_call(n_hypnos_CheckLunge, e, 0, 0)) return;
    if (!hy_call(n_hypnos_CheckBehind, e, 0, 0)) return;
    if (!hy_close(e)) return;
    hy_call(n_hypnos_TurnTo, e, 6, 0x20);
    if (EN_FLAGS(e) & EF_SEES) hy_anim(e, 2, 0x80);
}

/* 800F9800 (e): run (180 a frame): leap, crouch or attack when it can,
 * else turn to the player; walk when it loses sight of them. */
void n_hypnos_RushStep(void) {
    FRAME(0x18);
    u32 e = A0;
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xB4, 0);
    if (!hy_call(n_hypnos_CheckFar, e, 0, 0)) return;
    if (!hy_call(n_hypnos_CheckFar2, e, 0, 0)) return;
    if (!hy_call(n_hypnos_CheckLunge, e, 0, 0)) return;
    if (!hy_call(n_hypnos_CheckMid, e, 0, 0)) return;
    if (!hy_close(e)) return;
    hy_call(n_hypnos_TurnTo, e, 0, 0x80);
    if (!(EN_FLAGS(e) & EF_SEES)) hy_anim(e, 1, 0x10);
}

/* The rise of the leaps: 0 set the speed (400), 1 rise by it, 50 less a
 * frame, until it runs out; 2 start `anim` (no blend). */
static void hy_rise(u32 e, u32 anim) {
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0x190;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        hy_call(n_hypnos_Lift, e, (u32)(s32)HY_TIME, 0);
        HY_TIME -= 0x32;
        if (HY_TIME > 0) return;
        EN_STEP(e) += 1;
        return;
    case 2:
        hy_anim(e, anim, 0);
        return;
    }
}

/* Moving 4 x `speed` a frame along its facing (negative: forwards). */
static void hy_move4(u32 e, s32 speed) {
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)speed, 0);
    EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
    EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
}

/* 800F98AC (e): leap up: forward 4 x 140 a frame turning to the player,
 * rising, then airborne (action 14). */
void n_hypnos_LeapUp(void) {
    FRAME(0x20);
    u32 e = A0;
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x8C, 0);
    hy_call(n_hypnos_TurnTo, e, 0, 0x80);
    EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
    EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
    hy_rise(e, 0xE);
}

/* The grab at the 5th and 6th frames after a landing (HY_TIME2, counted
 * here), with a roar at the 5th. */
static void hy_landing_grab(u32 e, u32 range, u32 arg) {
    if (HY_TIME2 == 5) {
        hy_sound(e, 0x14);
        hy_try_grab(e, range, arg);
    } else if (HY_TIME2 == 6) {
        hy_try_grab(e, range, arg);
    }
    HY_TIME2 += 1;
}

/* 800F99C0 (e): come down: forward 3 x 140 a frame, falling, land, then
 * attack or run; it can grab the player at its 5th and 6th frames. */
void n_hypnos_LeapIn(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0x190;
        HY_TIME2 = 0;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x8C, 0);
        EN_VX(e) = (s32)((u32)EN_VX(e) * 3);
        EN_VZ(e) = (s32)((u32)EN_VZ(e) * 3);
        hy_call(n_hypnos_Lift, e, 0u - (u32)(s32)HY_TIME, 0);
        HY_TIME += 0x32;
        if (hy_call(n_hypnos_Land, e, 0, 0)) break;
        EN_STEP(e) += 1;
        break;
    case 2:
        if (hy_event(e)) EN_STEP(e) += 1;
        break;
    case 3:
        if (hy_close(e)) hy_anim(e, 2, 0x80);
        break;
    }
    hy_landing_grab(e, 0x8FC, 0x14);
}

/* 800F9B7C (e): crouch: 5 frames or to the animation's event, then lunge
 * (action 10). */
void n_hypnos_Crouch(void) {
    FRAME(0x18);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 5;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        HY_TIME -= 1;
        if (HY_TIME == -1 || hy_event(e)) EN_STEP(e) += 1;
        return;
    case 2:
        hy_anim(e, 0xA, 0);
        return;
    }
}

/* 800F9C58: nothing. */
void n_hypnos_Nop(void) {
}

/* 800F9C60 (e): sidestep (4 x 100 a frame): turned an eighth (HY_SIDE 1:
 * +0x200, else -0x200) for 10..19 frames, or until there is a wall ahead
 * or it loses sight of the player; then stalk again. */
void n_hypnos_Sidestep(void) {
    FRAME(0x18);
    u32 e = A0;
    s16 step = EN_STEP(e);
    if (step == 0) {
        if (HY_SIDE == 1) GV(u16, e + 0x1C6) += 0x200;
        else GV(u16, e + 0x1C6) -= 0x200;
        HY_TIME = (s16)(hy_rand(10) + 0xA);
        EN_STEP(e) += 1;
        step = 1;
    }
    if (step == 1) {
        int done = 1;
        if ((s32)hy_call(n_hypnos_WallAhead, e, 1, 0) < 0 && (EN_FLAGS(e) & EF_SEES)) {
            HY_TIME -= 1;
            done = HY_TIME == -1;
        }
        if (done) {
            EN_STEP(e) = 0;
            HY_SIDE = 0;
            HY_TIME = 0;
            HY_MODE = 1;
        }
    }
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-100, 0);
    EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
    EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
}

/* 800F9DC4 (e): jump back (dodging): forward 4 x 100 a frame, rising,
 * then airborne (action 15). */
void n_hypnos_HopUp(void) {
    FRAME(0x20);
    u32 e = A0;
    hy_move4(e, -100);
    hy_rise(e, 0xF);
}

/* Falling: down by the speed, 50 more a frame. */
static void hy_come_down(u32 e) {
    hy_call(n_hypnos_Lift, e, 0u - (u32)(s32)HY_TIME, 0);
    HY_TIME += 0x32;
}

/* 800F9EC8 (e): its landing (action 15, dodging): come down where it is,
 * land; at the animation's event attack, or run (action 2). */
void n_hypnos_HopDown(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0x190;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        hy_come_down(e);
        if (!hy_call(n_hypnos_Land, e, 0, 0)) EN_STEP(e) += 1;
        /* fall through */
    case 2:
        if (!hy_event(e)) return;
        if (!hy_close(e)) return;
        EN_STEP(e) += 1;
        return;
    case 3:
        hy_anim(e, 2, 0x80);
        return;
    }
}

/* 800F9FE8 (e): back up (dodging): backwards 4 x 100 a frame, rising,
 * then airborne (action 18). */
void n_hypnos_BackUp(void) {
    FRAME(0x20);
    u32 e = A0;
    hy_move4(e, 0x64);
    hy_rise(e, 0x12);
}

/* 800FA0EC (e): its landing (action 18, dodging): as hypnos_HopDown,
 * stalking again (mode 1) when it runs. */
void n_hypnos_BackDown(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0x190;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        hy_come_down(e);
        if (!hy_call(n_hypnos_Land, e, 0, 0)) EN_STEP(e) += 1;
        /* fall through */
    case 2:
        if (!hy_event(e)) return;
        if (!hy_close(e)) return;
        EN_STEP(e) += 1;
        return;
    case 3:
        HY_MODE = 1;
        hy_anim(e, 2, 0x80);
        return;
    }
}

/* Moving 3 x 100 a frame along its facing, turning to the player (twice:
 * by 0x80 and by 0x20). */
static void hy_arc_move(u32 e) {
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-100, 0);
    hy_call(n_hypnos_TurnTo, e, 0, 0x80);
    EN_VX(e) = (s32)((u32)EN_VX(e) * 3);
    EN_VZ(e) = (s32)((u32)EN_VZ(e) * 3);
    hy_call(n_hypnos_TurnTo, e, 0, 0x20);
}

/* 800FA218 (e): the leap in from far (mode 6): forward 3 x 100 a frame,
 * rising (600, 40 less a frame), then up to y -3600 (from 400, 30 a frame
 * less), then airborne (action 14). */
void n_hypnos_ArcUp(void) {
    FRAME(0x20);
    u32 e = A0;
    hy_arc_move(e);
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0x258;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        hy_call(n_hypnos_Lift, e, (u32)(s32)HY_TIME, 0);
        HY_TIME -= 0x28;
        if (HY_TIME > 0) return;
        HY_TIME = 0x190;
        EN_STEP(e) += 1;
        return;
    case 2:
        hy_call(n_hypnos_Lift, e, 0u - (u32)(s32)HY_TIME, 0);
        HY_TIME += 0x1E;
        if (EN_Y(e) < -0xE10) return;
        EN_STEP(e) += 1;
        return;
    case 3:
        hy_anim(e, 0xE, 0);
        return;
    }
}

/* 800FA39C (e): the leap in from far, coming down (action 14): forward 3
 * x 100 a frame, falling faster by 30 a frame, land, then attack or run
 * (stalking again); it can grab the player at its 5th and 6th frames
 * after landing. */
void n_hypnos_ArcIn(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-100, 0);
        EN_VX(e) = (s32)((u32)EN_VX(e) * 3);
        EN_VZ(e) = (s32)((u32)EN_VZ(e) * 3);
        hy_call(n_hypnos_TurnTo, e, 0, 0x20);
        hy_call(n_hypnos_Lift, e, 0u - (u32)(s32)HY_TIME, 0);
        HY_TIME2 = 0;
        HY_TIME += 0x1E;
        if (hy_call(n_hypnos_Land, e, 0, 0)) break;
        EN_STEP(e) += 1;
        break;
    case 1:
        if (hy_event(e)) EN_STEP(e) += 1;
        break;
    case 2:
        HY_MODE = 1;
        if (hy_close(e)) hy_anim(e, 2, 0x80);
        break;
    }
    hy_landing_grab(e, 0x8FC, 0x14);
}

/* 800FA550 (e): staggered (action 9, mode 7): 10 frames, then stalk
 * again, attacking if it can. */
void n_hypnos_StaggerWait(void) {
    FRAME(0x18);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0xA;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        HY_TIME -= 1;
        if (HY_TIME != -1) return;
        HY_MODE = 1;
        if (hy_close(e)) hy_anim(e, 2, 0x80);
        return;
    }
}

/* Copy the animation wanted (+0x860) into the parts, from its start at
 * frame +0x862 (the model's table per part at +0x274: start frame and
 * kind), as the game's own animation start does. */
static void hy_start_parts(u32 e) {
    s32 n = EN_NPARTS(e);
    if (n > 0) {
        for (s32 i = 0;;) {
            u32 p = EN_ANIMPART(e, i);
            u16 blend = GV(u16, e + 0x8B0);
            GV(u16, p + 0x10) = blend;
            GV(u16, p + 0x12) = blend;
            GV(u16, EN_ANIMPART(e, i) + 0x8) = 0xFFFF;
            p = EN_ANIMPART(e, i);
            GV(u16, p + 0x14) = GV(u16, p + 0xE);
            u32 t = GV(u32, e + 0x274 + (u32)i * 4) + (u32)((s32)GV(s16, e + 0x860) << 2);
            GV(u16, EN_ANIMPART(e, i) + 0x16) = (u16)(GV(u16, t) + GV(u16, e + 0x862));
            t = GV(u32, e + 0x274 + (u32)i * 4) + (u32)((s32)GV(s16, e + 0x860) << 2);
            p = EN_ANIMPART(e, i);
            i++;
            GV(u8, p + 0xC) = GV(u8, t + 2);
            if (!(i < EN_NPARTS(e))) break;
            LOOP_POLL(0x800FA7F8);
        }
    }
    GV(u16, e + 0x862) = 0;
    GV(u16, e + 0x85E) = GV(u16, e + 0x860);
}

/* 800FA5FC (e): turning on the player (mode 8): face them, back away 4 x
 * 100 a frame rising (600, 50 less a frame), then come down (from 200,
 * 50 a frame more) to y -1000 and land straight into action 15. */
void n_hypnos_FlipUp(void) {
    FRAME(0x20);
    u32 e = A0;
    s16 step = EN_STEP(e);
    if (step == 0) {
        HY_TIME = 0x258;
        GV(u16, e + 0x1C6) = (u16)(GV(u16, g_player + 0x46) + 0x800);
        EN_STEP(e) += 1;
        step = 1;
    }
    if (step == 1) {
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), 0x64, 0);
        EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
        EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
        hy_call(n_hypnos_Lift, e, (u32)(s32)HY_TIME, 0);
        HY_TIME -= 0x32;
        if (HY_TIME > 0) return;
        HY_TIME = 0xC8;
        EN_STEP(e) += 1;
        return;
    }
    if (step != 2) return;
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), 0x64, 0);
    EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
    EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
    hy_call(n_hypnos_Lift, e, 0u - (u32)(s32)HY_TIME, 0);
    HY_TIME += 0x32;
    if (EN_Y(e) < -0x3E8) return;
    EN_STEP(e) = 0;
    GV(u16, e + 0x860) = 0xF;
    EN_ACTION(e) = 0xF;
    hy_start_parts(e);
}

/* 800FA820 (e): its landing (action 15, mode 8): backwards 4 x 100 a
 * frame, falling (from 200), land; at the animation's event attack, or
 * run stalking again. */
void n_hypnos_FlipDown(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        HY_TIME = 0xC8;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), 0x64, 0);
        EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
        EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
        hy_come_down(e);
        if (!hy_call(n_hypnos_Land, e, 0, 0)) EN_STEP(e) += 1;
        return;
    case 2:
        if (!hy_event(e)) return;
        if (!hy_close(e)) return;
        EN_STEP(e) += 1;
        return;
    case 3:
        HY_MODE = 1;
        hy_anim(e, 2, 0x80);
        return;
    }
}

/* 800FA968 (e): action 0, idle. */
void n_hypnos_IdleAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    switch (HY_MODE) {
    case 0: GCALL1(FN_HY_START_ROAR, e); return;
    case 2: HY_MODE = 1; /* fall through */
    case 1: A0 = e; n_hypnos_IdleWait(); return;
    }
}

/* 800FAA00 (e): action 1, walk. */
void n_hypnos_WalkAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    A0 = e; A1 = 3; A2 = 7; A3 = 0;
    n_hypnos_StepSound();
    if (HY_MODE == 1) { A0 = e; n_hypnos_StalkStep(); }
}

/* 800FAA70 (e): action 2, run. */
void n_hypnos_RunAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    A0 = e; A1 = 3; A2 = 7; A3 = 0;
    n_hypnos_StepSound();
    switch (HY_MODE) {
    case 2: HY_MODE = 1; /* fall through */
    case 1: A0 = e; n_hypnos_RushStep(); return;
    case 4: A0 = e; n_hypnos_Sidestep(); return;
    }
}

/* The swipes' first steps: 0 set the timer, 1 on; 2 back to stalking
 * (idle) at the animation's event. */
static void hy_swipe_steps(u32 e) {
    s16 step = EN_STEP(e);
    if (step == 1) {
        EN_STEP(e) = (s16)(step + 1);
    } else if (step == 0) {
        HY_TIME = 0;
        EN_STEP(e) += 1;
    } else if (step == 2) {
        if (hy_event(e)) {
            HY_MODE = 1;
            hy_anim(e, 0, 0x80);
        }
    }
}

/* 800FAB24 (e): action 3, the swipe: a roar at frame 16, grabs (2500)
 * from frame 17. */
void n_hypnos_SwipeAct(void) {
    FRAME(0x20);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    hy_swipe_steps(e);
    if (HY_TIME >= 0x11) hy_try_grab(e, 0x9C4, 0x19);
    if (HY_TIME == 0x10) hy_sound(e, 0x14);
    HY_TIME += 1;
}

/* 800FAC78 (e): action 4, the double swipe: grabs at frames 17 (1700,
 * with a roar), 18 (2200) and 19..23 (2900). */
void n_hypnos_Swipe2Act(void) {
    FRAME(0x20);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    hy_swipe_steps(e);
    s16 t = HY_TIME;
    if (t == 0x12) {
        hy_try_grab(e, 0x898, 0xF);
    } else if (t < 0x13) {
        if (t == 0x11) {
            hy_sound(e, 0x15);
            hy_try_grab(e, 0x6A4, 0x14);
        }
    } else if (t < 0x18) {
        hy_try_grab(e, 0xB54, 0xC);
    }
    HY_TIME += 1;
}

/* 800FADFC (e): action 5, the take-off: a roar, then up (12) or, closing
 * in (mode 9), the run in (20). */
void n_hypnos_TakeOffAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    if (EN_STEP(e) == 0) {
        gcall(FN_EN_SOUND_EX, e, hy_bank(e), 0x18, 0x22);
        EN_STEP(e) += 1;
    }
    if (HY_MODE == 9) {
        if (hy_event(e)) hy_anim(e, 0x14, 0x80);
    } else {
        if (hy_event(e)) hy_anim(e, 0xC, 0);
    }
}

/* 800FAEE0 (e): action 6, the jump: airborne (13) at the animation's
 * event. */
void n_hypnos_JumpAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    if (hy_event(e)) hy_anim(e, 0xD, 0);
}

/* 800FAF3C (e): action 7, stagger: at the animation's event, dodge
 * (mode 4) or attack, or run stalking again. */
void n_hypnos_StaggerAct(void) {
    FRAME(0x20);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    if (!hy_event(e)) return;
    if (HY_MODE == 4) { hy_call(n_hypnos_Evade, e, 0, 0); return; }
    if (!hy_close(e)) return;
    HY_MODE = 1;
    hy_anim(e, 2, 0x10);
}

/* 800FAFE4 (e): action 8, dying: a cry, another at the animation's event,
 * then the parts stop (+0x320 bits 0-2). */
void n_hypnos_DieAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    switch (EN_STEP(e)) {
    case 0:
        hy_sound(e, 0x17);
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        if (!hy_event(e)) return;
        hy_sound(e, 0x1A);
        EN_STEP(e) += 1;
        return;
    case 2:
        hy_parts_dir(e, 0);
        EN_FLAGS(e) |= 7;
        return;
    }
}

/* 800FB0F4 (e): action 9, by mode: 0 roar, 1 crouch to lunge, 7 the
 * stagger's wait. */
void n_hypnos_CrouchAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    switch (HY_MODE) {
    case 0: A0 = e; n_hypnos_Roar(); return;
    case 1: A0 = e; n_hypnos_Crouch(); return;
    case 7: A0 = e; n_hypnos_StaggerWait(); return;
    }
}

/* 800FB198 (e): action 10, the lunge: 6 frames, then charge (4 x 100 a
 * frame, turning to the player) grabbing (2000) until frame 20, roaring
 * while it misses; at the animation's event attack or run stalking
 * again. */
void n_hypnos_LungeAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    s16 step = EN_STEP(e);
    if ((u32)(s32)step < 5) {
        LOOP_POLL(0x800FB1F0);                     /* the jump table */
        switch (step) {
        case 0:
            HY_TIME = 0;
            EN_STEP(e) += 1;
            /* fall through */
        case 1:
            if (HY_TIME < 6) break;
            EN_STEP(e) += 1;
            break;
        case 2:
            gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-100, 0);
            hy_call(n_hypnos_TurnTo, e, 0, 0x80);
            EN_VX(e) = (s32)((u32)EN_VX(e) << 2);
            EN_VZ(e) = (s32)((u32)EN_VZ(e) << 2);
            if (HY_TIME >= 0x14) EN_STEP(e) += 1;
            if (hy_try_grab(e, 0x7D0, 0x14) == 0) hy_sound(e, 0x1D);
            break;
        case 3:
            if (hy_event(e)) EN_STEP(e) += 1;
            break;
        case 4:
            if (hy_close(e)) {
                HY_MODE = 1;
                hy_anim(e, 2, 0x10);
            }
            break;
        }
    }
    HY_TIME += 1;
}

/* 800FB364 (e): action 11, the roar: a cry once, then by mode: 0 roar
 * again, stalking; 1 run at the animation's event; 3 nothing. */
void n_hypnos_RoarAct(void) {
    FRAME(0x20);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    if (HY_ROARED == 0) {
        HY_ROARED = 1;
        gcall(FN_EN_SOUND_EX, e, hy_bank(e), 0x18, 0x22);
    }
    u8 mode = HY_MODE;
    switch (mode) {
    case 1:
        if (hy_event(e)) {
            HY_MODE = mode;
            hy_anim(e, 2, 0x80);
        }
        return;
    case 0: A0 = e; n_hypnos_Roar(); return;
    case 3: A0 = e; n_hypnos_Nop(); return;
    }
}

/* 800FB48C (e): action 12, airborne: the leap (mode 1) or the leap in
 * from far (6). */
void n_hypnos_AirAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    switch (HY_MODE) {
    case 1: A0 = e; n_hypnos_LeapUp(); return;
    case 6: A0 = e; n_hypnos_ArcUp(); return;
    }
}

/* 800FB504 (e): action 13, airborne: the jump back (dodging, mode 4) or
 * turning on the player (8). */
void n_hypnos_Air2Act(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    switch (HY_MODE) {
    case 4: A0 = e; n_hypnos_HopUp(); return;
    case 8: A0 = e; n_hypnos_FlipUp(); return;
    }
}

/* 800FB57C (e): action 14, landing from the leaps. */
void n_hypnos_LandAct(void) {
    FRAME(0x18);
    u32 e = A0;
    switch (HY_MODE) {
    case 1: A0 = e; n_hypnos_LeapIn(); return;
    case 6: A0 = e; n_hypnos_ArcIn(); return;
    }
}

/* 800FB5D4 (e): action 15, landing from the jumps. */
void n_hypnos_Land2Act(void) {
    FRAME(0x18);
    u32 e = A0;
    switch (HY_MODE) {
    case 4: A0 = e; n_hypnos_HopDown(); return;
    case 8: A0 = e; n_hypnos_FlipDown(); return;
    }
}

/* 800FB62C (e): action 16, jumping aside: back up (17) at the
 * animation's event. */
void n_hypnos_AsideAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    if (hy_event(e)) hy_anim(e, 0x11, 0x10);
}

/* 800FB688 (e): action 17, backing up (dodging). */
void n_hypnos_BackAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (HY_MODE == 4) { A0 = e; n_hypnos_BackUp(); }
}

/* 800FB6C0 (e): action 18, its landing (dodging). */
void n_hypnos_BackLandAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (HY_MODE == 4) { A0 = e; n_hypnos_BackDown(); }
}

/* 800FB700 (e): action 20, closing in (200 a frame, turning to the
 * player): the close attack (21) within 4000. */
void n_hypnos_CloseAct(void) {
    FRAME(0x18);
    u32 e = A0;
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xC8, 0);
    hy_call(n_hypnos_TurnTo, e, 0, 0x80);
    switch (EN_STEP(e)) {
    case 0:
        hy_call(n_hypnos_TurnTo, e, 0, 0x80);
        if (!hy_anim_done(e)) return;
        HY_TIME = 0xC8;
        EN_STEP(e) += 1;
        return;
    case 1:
        if ((u32)EN_DIST(e) < 0xFA1) hy_anim(e, 0x15, 0x20);
        return;
    }
}

/* 800FB7D0 (e): action 21, the close attack: on in (200 a frame) until
 * the animation's end, then attack or run at its event; grabs (2700) at
 * frames 5 (with a roar) and 6. */
void n_hypnos_Close2Act(void) {
    FRAME(0x20);
    u32 e = A0;
    hy_call(n_hypnos_TurnTo, e, 0, 0x40);
    s16 step = EN_STEP(e);
    if (step == 0) {
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xC8, 0);
        if (hy_anim_done(e)) {
            HY_TIME = 0;
            EN_STEP(e) += 1;
        }
    } else if (step == 1) {
        if (hy_event(e) && hy_close(e)) {
            HY_MODE = (u8)step;
            hy_anim(e, 2, 0x80);
        }
    }
    if (HY_TIME == 5) {
        hy_sound(e, 0x14);
        hy_try_grab(e, 0xA8C, 0x19);
    } else if (HY_TIME == 6) {
        hy_try_grab(e, 0xA8C, 0x19);
    }
    HY_TIME += 1;
}

/* 800FB92C (e): action 22, before the grab: unless the player is within
 * 2000, attack or run; the grab (23) at the animation's event. */
void n_hypnos_PreGrabAct(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    if (!((u32)EN_DIST(e) < 0x7D0) && hy_close(e)) {
        HY_MODE = 1;
        hy_anim(e, 2, 0x80);
    }
    if (hy_event(e)) hy_anim(e, 0x17, 0x10);
}

/* 800FB9D0 (e): action 23, the grab: a roar, the player's record kept
 * (HY_GRABBED: put back when it ends), held up in its hand (the model's
 * hand at +0x16C +0x538, 1000 up) facing it, the parts' playing changed at
 * frames 24 and 44; at 57 a roar and the throw (grab 50); then the
 * player is pushed away (200 a frame, against the walls) until the
 * animation's event; then attack, or run stalking again. The player
 * never goes below the floor (y 0). */
void n_hypnos_GrabAct(void) {
    FRAME(0x30);
    u32 e = A0;
    if (!hy_anim_done(e)) return;
    GCALL1(FN_EN_HIT_POST, e);
    s16 step = EN_STEP(e);
    if (step == 0) {
        gcall(FN_EN_SOUND_EX, e, hy_bank(e), 0x18, 0x22);
        EN_STEP(e) += 1;
        HY_TIME = 0;
        HY_GRABBED = 1;
        for (u32 k = 0;; k += 0x10) {
            for (u32 j = 0; j < 0x10; j += 4) GV(u32, HYPNOS_PLAYER_COPY + k + j) = GV(u32, g_player + k + j);
            if (k + 0x10 == 0x50) break;
            LOOP_POLL(0x800FBABC);
        }
        hy_parts_dir(e, 4);
        step = 1;
    }
    if (step == 1) {
        u32 m = GV(u32, e + 0x16C);
        GV(u32, g_player + 0x18) = GV(u32, m + 0x538);
        GV(u32, g_player + 0x1C) = GV(u32, GV(u32, e + 0x16C) + 0x53C) + 0x3E8;
        GV(u32, g_player + 0x20) = GV(u32, GV(u32, e + 0x16C) + 0x540);
        GV(u16, g_player + 0x46) = (u16)((GV(u16, e + 0x1C6) + 0x800) & 0xFFF);
        if (HY_TIME == 0x18) hy_parts_dir(e, 1);
        if (HY_TIME == 0x2C) hy_parts_dir(e, 0x10);
        if (HY_TIME >= 0x39) {
            EN_STEP(e) += 1;
            hy_sound(e, 0x14);
            hy_call(n_hypnos_Grab, e, 0x32, 0);
        }
    } else if (step == 2) {
        u32 v = sp + 0x10;
        gcall(F_ROT_STEP, PLAYER_ROT_ADDR, v, 0xC8, 0);
        GV(u32, g_player + 0x1C) = GV(u32, GV(u32, e + 0x16C) + 0x53C) + 0x3E8;
        GV(u16, g_player + 0x46) = (u16)((GV(u16, e + 0x1C6) + 0x800) & 0xFFF);
        u32 x, z;
        if (gcall(FN_MOVE_COLLIDE, PLAYER_POS_ADDR, v, 0, 0) == 0) {
            x = GV(u32, g_player + 0x18) + GS(u32, v);
            z = GV(u32, g_player + 0x20) + GS(u32, v + 8);
        } else {
            x = GS(u32, v);
            z = GS(u32, v + 8);
        }
        GV(u32, g_player + 0x18) = x;
        GV(u32, g_player + 0x20) = z;
        if (hy_event(e)) {
            HY_GRABBED = 0;
            GV(u32, g_player + 0x1C) = 0;
            if (hy_close(e)) {
                HY_MODE = 1;
                hy_anim(e, 2, 0x80);
            }
        }
    }
    if (GV(s32, g_player + 0x1C) >= 0) GV(u32, g_player + 0x1C) = 0;
    HY_TIME += 1;
}

/* 800FBCCC (e): the shots it took (not while dodging, nor in actions 5,
 * 6, 9, 10 or 12..18). In the other actions (and outside 3..18) first a
 * chance to stagger and turn round (action 9, mode 7: with a weapon above
 * the handguns 20%, the fourth weapon 60%). Unless grabbing (action 23)
 * lose their damage; die at 0 HP; else count the hits (handguns 1, others
 * 2) towards a dodge (6), staggering (7) on other weapons' hits to the
 * first part. */
void n_hypnos_OnHit(void) {
    FRAME(0x18);
    u32 e = A0;
    if (HY_MODE == 4) return;
    s16 k = (s16)(EN_ACTION(e) - 3);
    int damage_first = 0;
    if ((u32)(s32)k < 0x10) {
        LOOP_POLL(0x800FBD24);                     /* the jump table */
        if (k == 0 || k == 1) damage_first = 1;      /* swipes: straight to the damage */
        else if (!(k == 4 || k == 5 || k == 8)) return;
    }
    u32 flag = 0;
    if (!damage_first) {
        s32 r = hy_rand(100);
        s16 w = GV(s16, g_currentWeapon);
        if ((w == 4 && (u8)r < 0x3C) || (w >= 4 && (u8)r < 0x14)) {
            HY_MODE = 7;
            GV(u16, e + 0x862) = 2;
            hy_anim(e, 9, 2);
            return;
        }
        flag = (u32)r;                              /* (what the register holds if no damage is taken) */
    }
    if (EN_ACTION(e) != 0x17) {
        s16 n = EN_NHITS(e);
        if (n >= 0) {
            for (s32 i = 0;; ) {
                u16 d = GV(u16, e + 0x330 + (u32)i * 2);
                i++;
                GV(u16, e + 0x31E) = (u16)(GV(u16, e + 0x31E) - d);
                if (n < i) break;
                LOOP_POLL(0x800FBE14);
            }
        }
        flag = 0;
        if (EN_NHITS(e) > 0) {
            /* the loop's count is reset inside it: one pass (its branch back, 0x800FBE54, is never taken) */
            if (GV(u8, e + 0x326) == 0) flag = 1;
            EN_NHITS(e) = -1;
        }
        if (EN_HP(e) <= 0) {
            gcall(FN_EN_KILLED, e, (u32)(s32)EN_ROOMID(e), 0, 0);
            HY_MODE = 5;
            hy_anim(e, 8, 0x80);
            return;
        }
    }
    s16 weapon = GV(s16, g_currentWeapon);
    if (weapon < 4 && weapon >= 0) {
        HY_HITS += 1;
        if (HY_HITS < 6) return;
        hy_call(n_hypnos_Evade, e, 0, 0);
    } else {
        HY_HITS += 2;
        if (HY_HITS >= 6 || (flag & 0xFF) != 0) hy_anim(e, 7, 0x20);
    }
    if (HY_HITS < 6) return;
    HY_MODE = 4;
    HY_HITS = 0;
}

/* 800FBF94 (e): take this frame's shots. */
void n_hypnos_TakeHits(void) {
    FRAME(0x18);
    u32 e = A0;
    EN_FLAGS(e) &= ~(u32)EF_SHOT;
    A0 = e;
    n_hypnos_OnHit();
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
}

/* 800FC01C (e): once: reset the model, the parts played forwards, the
 * action from the animation, idle (mode 0). */
void n_hypnos_Init(void) {
    FRAME(0x20);
    u32 e = A0;
    if (HY_INIT == 0) {
        GCALL1(FN_MODEL_RESET, e);
        hy_parts_dir(e, 0);
        EN_ACTION(e) = (s16)GV(u16, e + 0x85E);
        HY_MODE = 0;
        HY_INIT += 1;
    }
    V0 = 0;
}

/* 800FC0A4 (e): state 1, active: the action's handler. */
void n_hypnos_StateActive(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, HYPNOS_ACTIONS + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 800FC158: state 4: nothing. */
void n_hypnos_StateNone(void) {
}

/* 800FC160 (spawn, e): set it up: its tables, walking speed, hit-part
 * table for its program slot, and its work bytes 2-11 cleared. */
void n_hypnos_Setup(void) {
    FRAME(0x20);
    u32 spawn = A0, e = A1;
    GV(u32, e + 0x840) = HYPNOS_HIT_FACTORS;
    u8 slot = EN_SLOT(e);
    GV(u32, e + 0x844) = HYPNOS_PARAMS;
    EN_SPEED(e) = (s16)gcall(FN_EN_BASE_SPEED, e, 0, 0, 0);
    GV(u32, D_800BBB80_ADDR + GS(u32, spawn) * 4) = HYPNOS_MODEL;
    u32 w = HYPNOS_WORK_BASE + (u32)slot * HYPNOS_WORK_SIZE;
    GV(u8, w + 3) = 0;
    GV(u8, w + 2) = 0;
    for (u32 k = 4; k < 0xC; k++) GV(u8, w + k) = 0;
    V0 = w;
}

/* 800FC220 (e): every frame. */
void n_hypnos_Update(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 w = HYPNOS_WORK_BASE + (u32)EN_SLOT(e) * HYPNOS_WORK_SIZE;
    HY = w;
    if ((s32)GV(u16, EN_ANIMSTATE(e) + 0x14) < (s32)GV(s16, w + 0x14)) {
        GV(s16, w + 0x10) = 0;
    } else {
        GV(s16, w + 0x12) = GV(s16, w + 0x10);
        if ((s32)GV(s16, w + 0x14) != (s32)GV(u16, EN_ANIMSTATE(e) + 0x14)) GV(s16, w + 0x10) += 1;
    }
    HY_ANIM_FRAME = (s16)GV(u16, EN_ANIMSTATE(e) + 0x14);
    if (HY_STARTED == 0) { A0 = e; n_hypnos_Init(); }
    GCALL1(GV(u32, HYPNOS_STATES + (u32)((s32)EN_STATE(e) << 2)), e);
    if (g_playerHp <= 0 && HY_MODE != 3) {
        HY_MODE = 3;
        hy_anim(e, 0xB, 0x80);
    }
    if (EN_FLAGS(e) & EF_SHOT) {
        hy_sound(e, 0x16);
        A0 = e;
        n_hypnos_TakeHits();
        GCALL1(FN_EN_HIT_POST, e);
    }
    if (HY_GRABBED != 0 && EN_ACTION(e) != 0x17) {
        HY_GRABBED = 0;
        for (u32 k = 0;; k += 0x10) {
            for (u32 j = 0; j < 0x10; j += 4) GV(u32, g_player + k + j) = GV(u32, HYPNOS_PLAYER_COPY + k + j);
            if (k + 0x10 == 0x50) break;
            LOOP_POLL(0x800FC3DC);
        }
    }
    if (EN_HP(e) <= 0 && EN_ACTION(e) != 8) {
        HY_MODE = 5;
        hy_anim(e, 8, 0x80);
    }
}

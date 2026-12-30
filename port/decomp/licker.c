/* The licker (enemy program ENEMPROG 53, loaded in enemy slot B at
 * 0x80100000; ENEMPROG 37 is the same code for slot A). Identified by
 * what it does: it clings to the ceiling (y below -3000: upside down) or
 * a wall, drops to the floor, and lashes out with a tongue that grabs the
 * player.
 *
 * licker_Update (0x80107094) runs every frame for each one: it picks the
 * licker's work block, runs the handler of its state (0x801077C4), the
 * tongue (licker_Tongue), the walking speed by distance, the hit check,
 * and keeps a shadow / ceiling marker object in step (licker_Marker).
 * In the active state (licker_StateActive) it runs an action, with a pair
 * of handlers per action (0x801076EC every frame, 0x80107758 while the
 * action's phase is negative), like the zombie.
 * Decompiled actions include 0 (waiting), 1 (getting up), 2 (crawling),
 * 3 (hunting: after the player round the walls, along the ceiling or the
 * floor), 4 (stalking), 5 (striking), 6 (pouncing), 7 (the tongue lash),
 * 8 (turning at an edge), 9 and 10 (dropping, falling), 11 (the leap up
 * to the ceiling), 14 (flipping over), 19 (dropping in), 22 (the shaft
 * entrance), 24 (wandering), 25 (lurking) and the intro (18, 20). The
 * functions the test scenarios don't reach stay translated: actions 12,
 * 13, 15, 16, 17, 21, 23 and 26, the wall distance (0x8010074C),
 * 0x80102380, 0x801067E0 and 0x80106938.
 *
 * Each licker has a 0x74-byte work block (0x801077F0 + slot * 0x74; the
 * current one's address is kept at 0x801078D8, see LW_*).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_licker_TryDrop(void);
void n_licker_StepSound(void);
void n_licker_ShowParts(void);
void n_licker_AnimEvent(void);
void n_licker_IdleThink(void);
void n_licker_IdlePre(void);
void n_licker_TurnStep(void);
void n_licker_IntroPre(void);
void n_licker_IntroStep(void);
void n_licker_RoomPre(void);
void n_licker_RoomSetup(void);
void n_licker_StateActive(void);
void n_licker_WallDist(void);
void n_licker_Die(void);
void n_licker_DropPre(void);
void n_licker_Drop(void);
void n_licker_StateHit(void);
void n_licker_Tongue(void);
void n_licker_SpeedByDistance(void);
void n_licker_Marker(void);
void n_licker_Setup(void);
void n_licker_Update(void);
void n_licker_TryLeap(void);
void n_licker_WakeHit(void);
void n_licker_PlayerInCone(void);
void n_licker_CrossedWall(void);
void n_licker_WallAhead(void);
void n_licker_CrossedEdge(void);
void n_licker_EdgeAhead(void);
void n_licker_CalmDown(void);
void n_licker_Spot(void);
void n_licker_AvoidWalls(void);
void n_licker_HuntPre(void);
void n_licker_HuntStep(void);
void n_licker_LeapPre(void);
void n_licker_LeapStep(void);
void n_licker_SetPartsDir(void);
void n_licker_RotToVec(void);
void n_licker_Dist2D(void);
void n_licker_PlayerSide(void);
void n_licker_WallAheadDist(void);
void n_licker_EdgeDist(void);
void n_licker_EdgeHeight(void);
void n_licker_TurnToEdge(void);
void n_licker_TurnTimed(void);
void n_licker_SteerTo(void);
void n_licker_Crawl(void);
void n_licker_TurnToward(void);
void n_licker_Lunge(void);
void n_licker_SleepTimer(void);
void n_licker_PickMove(void);
void n_licker_CanGrab(void);
void n_licker_HitReact(void);
void n_licker_TakeHits(void);
void n_licker_OnHit(void);
void n_licker_IdlePreWake(void);
void n_licker_SwayStep(void);
void n_licker_GetUpPre(void);
void n_licker_GetUpStep(void);
void n_licker_StalkPre(void);
void n_licker_StalkStep(void);
void n_licker_Act5Pre(void);
void n_licker_StrikeStep(void);
void n_licker_AngleTo(void);
void n_licker_Act6Pre(void);
void n_licker_PounceStep(void);
void n_licker_Act7Pre(void);
void n_licker_LashStep(void);
void n_licker_EdgeTurnPre(void);
void n_licker_EdgeTurnStep(void);
void n_licker_Act9Pre(void);
void n_licker_DropStep(void);
void n_licker_Act10Pre(void);
void n_licker_FallStep(void);
void n_licker_Act14Pre(void);
void n_licker_FlipStep(void);
void n_licker_Act19Pre(void);
void n_licker_DropInStep(void);
void n_licker_Act22Pre(void);
void n_licker_ShaftStep(void);
void n_licker_Act24Pre(void);
void n_licker_WanderStep(void);
void n_licker_Act25Pre(void);
void n_licker_LurkStep(void);
void n_licker_StateHurt(void);
void n_licker_State4(void);
void n_licker_HideTongue(void);

/* ---- the licker's work block ---- */
#define LW               GV(u32, 0x801078D8)
#define LW_BASE_SPEED    GV(s32, LW + 0x00)
#define LW_FLAGS         GV(u32, LW + 0x0C)   /* 1 asleep, 0x1000 on the ceiling, 0x4000 no drop, ... */
#define LW_VY            GV(s32, LW + 0x18)   /* intro: vertical speed */
#define LW_TIMER         GV(s32, LW + 0x1C)
#define LW_TONGUE        GV(u32, LW + 0x38)   /* the tongue's object (parts shown one by one) */
#define LW_TONGUE_STATE  GV(s32, LW + 0x3C)
#define LW_TONGUE_LEN    GV(s32, LW + 0x40)   /* the last part shown */
u32 port_work(u32 table);               /* src/banks.c: random encounters: a roomier one */
#define LICKER_WORK_BASE port_work(0x801077F0u)
#define LICKER_WORK_SIZE 0x74

#define LICKER_ACT_PRE   0x801076ECu
#define LICKER_ACT_STEP  0x80107758u
#define LICKER_STATES    0x801077C4u
#define FN_EN_DIST       0x8007F4E8u   /* (e): +0x868 */
#define FN_EN_ANIM_SOUND 0x8008127Cu   /* (e, bank, sound) */
#define FN_EN_SET_SPEED  0x80080718u   /* (e, k) */
#define F_PAD_RUMBLE         0x800731BCu   /* (small level, large level, small frames, large frames): vibrate the DualShock (pad_Rumble) */
#define FN_MUSIC_PLAY    0x8001209Cu
#define FN_OBJ_NEW       0x80077044u   /* (): a new model object */
#define FN_OBJ_ADD       0x8006D158u   /* (obj): to the draw list */
/* ovl53 functions (decompiled below: licker_EdgeAhead, licker_WallAhead,
 * licker_PlayerInCone, licker_WakeHit) */
#define FN_L_SEES_PLAYER 0x80100F10u   /* (e): the edge ahead's height, 0 if none */
#define FN_L_WALL_TURN   0x80100C34u   /* (e, dist) */
#define FN_L_FACING      0x80100830u   /* (e, spread) */
#define FN_L_WAKE_HIT    0x8010044Cu
#define FN_L_CAN_GRAB    0x8010214Cu
#define FN_L_ON_HIT      0x8010260Cu
#define FN_L_PLAYER_SIDE 0x801007A8u   /* (e): side of its facing line the player is on */
#define FN_L_EDGE_DIST   0x80100E88u   /* (e, edge) */
#define FN_L_EDGE_HEIGHT 0x80100EECu   /* (edge) */
#define FN_L_DIST2D      0x801006FCu   /* (a, b): x/z distance */
#define FN_L_PICK_MOVE   0x80101940u   /* (e): 0-3, what to do on seeing the player */
#define FN_L_LUNGE       0x80101680u   /* (e, target) */
#define FN_EN_HIT_ZONE   0x8008216Cu   /* (e): where the player is relative to it */
/* ovl53 functions not decompiled (not reached by the test scenarios) */
#define FN_L_WALL_DIST   0x8010074Cu   /* (e, wall) */
#define EVENT_FLAGS      0x80062FC0u

/* Is the player firing with the sight on screen? */
static int licker_PlayerFiring(void) {
    return g_fireRequest != 0 && g_reticleX >= 0 && g_reticleY >= 0;
}

static u32 licker_call2(void (*f)(void), u32 a0, u32 a1) {
    A0 = a0; A1 = a1;
    f();
    return V0;
}

static u32 licker_AnimEventCall(u32 e, u32 part, u32 k) {
    A0 = e; A1 = part; A2 = k;
    n_licker_AnimEvent();
    return V0;
}

/* 801001CC (e): on the ceiling with a clear view of the player, sometimes
 * (178/256) drop down (action 8) unless shot, held or told not to.
 * Returns 1 if it dropped. */
void n_licker_TryDrop(void) {
    FRAME(0x20);
    u32 e = A0;
    V0 = 0;
    if (EN_FLAGS(e) & EF_SEES) return;
    if ((s32)GCALL1(FN_L_SEES_PLAYER, e) >= 0) { V0 = 0; return; }
    if (!(GV(s32, LW + 0x28) < -0xB9F)) { V0 = 0; return; }
    if ((en_rand() & 0xFF) >= 0xB2) { V0 = 0; return; }
    if (EN_FLAGS(e) & 0x200) { V0 = 0; return; }
    if (LW_FLAGS & 0x4000) { V0 = 0; return; }
    GCALL3(FN_EN_SET_ACTION, e, 8, (s32)EN_ANIM(e));
    V0 = 1;
}

/* 801003CC (e): crawling sounds: every 32 frames in animation 1, every
 * 16 in animations 2 and 0x11. */
void n_licker_StepSound(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 mask;
    switch (EN_ANIM(e)) {
    case 1: mask = 0x1F; break;
    case 2: case 0x11: mask = 0xF; break;
    default: return;
    }
    if ((ep_frameCount & mask) == 0) GCALL3(FN_EN_ANIM_SOUND, e, 0xC, 5);
}

/* 801004B4 (obj, show): set the visible byte of parts 1.. (+0x28 of
 * them). */
void n_licker_ShowParts(void) {
    u32 o = A0;
    u32 i = 1;
    if ((s32)i < (s32)GV(u8, o + 0x28)) {
        for (;;) {
            GV(u8, o + i) = (u8)A1;
            i++;
            if (!((s32)i < (s32)GV(u8, o + 0x28))) break;
            LOOP_POLL(0x801004D8u);
        }
    }
    V0 = o + i;
}

/* 801004E8 (e, part, k): the animation event bit k frames ahead (see
 * zombie_AnimEvent; the same code). */
void n_licker_AnimEvent(void) {
    u32 e = A0, k = A2;
    u32 p = EN_ANIMPART(e, A1);
    u32 frames = GV(u32, EN_ANIMDATA(e) + 8) + 4;
    u32 w;
    if (GV(s8, p + 0xD) >= 0) w = GV(u32, frames + (u32)GV(u16, p + 0x16) * 4 + k * 4);
    else w = GV(u32, frames + (u32)GV(u16, p + 0x14) * 4 - k * 4);
    V0 = w >> 31;
}

/* 801016C8 (e): waiting: wake when shot, when the player fires, comes
 * within 2000 (5000 if LW +0xC & 0x2000) or runs (unless & 0x1000).
 * Awake, it drops from the ceiling (action 0xC) if up there, gets up
 * (action 1, from sleep: & 1), reacts to the shot, or sets off (action 1
 * with a random pause). */
void n_licker_IdleThink(void) {
    FRAME(0x20);
    u32 e = A0;
    int wake = (EN_FLAGS(e) & EF_SHOT) || licker_PlayerFiring();
    if (!wake) {
        if (EN_DIST(e) < 0x7D1) wake = 1;               /* FN_EN_DIST */
        else if ((LW_FLAGS & 0x2000) && EN_DIST(e) < 0x1389) wake = 1;
        else if (LW_FLAGS & 0x1000) return;
        else if (g_playerMoveSpeed < -0x50) wake = 1;
        else return;
    }
    if ((LW_FLAGS & 0x3000) && EN_Y(e) != 0) {
        GCALL4(FN_EN_SET_ACTION_B, e, 0xC, 0x12, 2);
        GV(s16, e + 0x862) = 6;
        EN_STATE(e) = 2;
        return;
    }
    if (LW_FLAGS & 1) {
        GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
        LW_FLAGS = ((LW_FLAGS | 8) & ~1u) | 2;
        GV(s16, e + 0x862) = 6;
        return;
    }
    if (EN_FLAGS(e) & EF_SHOT) {
        GCALL1(FN_L_WAKE_HIT, e);
        return;
    }
    u32 r = en_rand() & 1;
    u32 w = LW;
    GV(u32, w + 8) = r * 30 + 2;
    GV(u32, w + 0xC) |= 5;
    GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
}

/* 80102A40 (e): action 0 every frame: drop, or else wait. */
void n_licker_IdlePre(void) {
    FRAME(0x18);
    u32 e = A0;
    A0 = e;
    n_licker_TryDrop();
    if (V0 == 0) {
        A0 = e;
        n_licker_IdleThink();
    }
}

/* 80102A74 (e): crawling: when +0x320 & 0x20 (blocked), test a quarter
 * turn either way (0x80100C34) and turn (0x350 units, 11 a frame) to the
 * free side or a random one; otherwise crawl on, and at the end of a
 * stride sometimes (51/256) pause (step 3) and set off again at the
 * type's speed. */
void n_licker_TurnStep(void) {
    FRAME(0x28);
    u32 e = A0;
    LW_FLAGS &= ~0x400000u;
    switch (EN_STEP(e)) {
    case 0:
        if (EN_FLAGS(e) & 0x20) {
            u16 yaw = GV(u16, e + 0x1C6);
            GV(u16, e + 0x1C6) = (yaw + 0x400) & 0xFFF;
            s32 left = (s32)GCALL2(FN_L_WALL_TURN, e, -(s32)EN_SPEED(e));
            GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) - 0x800) & 0xFFF;
            s32 right = (s32)GCALL2(FN_L_WALL_TURN, e, -(s32)EN_SPEED(e));
            GV(u16, e + 0x1C6) = yaw;
            if (left >= 0 && right < 0) { GV(s32, e + 0x350) = 0x400; EN_STEP(e) = 2; return; }
            if (left < 0 && right >= 0) { GV(s32, e + 0x350) = 0x400; EN_STEP(e) = 1; return; }
            GV(s32, e + 0x350) = 0x7E8;
            EN_STEP(e) = (s16)((en_rand() & 1) + 1);
            return;
        }
        if (licker_AnimEventCall(e, 1, 1) != 0) {
            if ((en_rand() & 0xFF) >= 0x33) return;
            if (EN_ANIM(e) == 0x11) GCALL3(FN_EN_SET_ANIM_B, e, 3, 2);
            else GCALL2(FN_EN_SET_ANIM, e, 3);
            GCALL2(FN_EN_SET_SPEED, e, 6);
            EN_STEP(e) = 3;
            return;
        }
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (s32)EN_SPEED(e));
        return;
    case 1:
    case 2: {
        s32 left = GV(s32, e + 0x350);
        if (left > 0) {
            GV(s32, e + 0x350) = left - 0xB;
            GV(u16, e + 0x1C6) += EN_STEP(e) == 1 ? 0xB : (u16)-0xB;
            return;
        }
        EN_STEP(e) = 0;
        EN_FLAGS(e) &= ~0x20u;
        return;
    }
    case 3:
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        u32 fast;
        if ((en_rand() & 0xFF) < 0x19) { GCALL3(FN_EN_SET_ANIM_B, e, 0x11, 4); fast = 1; }
        else { GCALL2(FN_EN_SET_ANIM, e, 1); fast = 0; }
        EN_STEP(e) = 0;
        LW_BASE_SPEED = (s16)GCALL2(FN_EN_BASE_SPEED, e, fast);
        return;
    }
}

/* 80104EF8: the intro action, nothing every frame. */
void n_licker_IntroPre(void) {
}

/* 80104F00 (e): the intro in its room: wait on the ceiling until the
 * player fires or moves, then drop: shriek, flash, music, a leap up and a
 * fall to the floor, and land into action 3. */
void n_licker_IntroStep(void) {
    FRAME(0x20);
    u32 e = A0;
    if ((u32)EN_STEP(e) < 7) LOOP_POLL(0x80104F3Cu);
    switch ((u32)EN_STEP(e)) {
    case 0:
        LW_FLAGS |= 0x1000000;
        EN_X(e) = 0x1388;
        EN_Z(e) = -0x17E;
        GV(u16, e + 0x1C6) = 0x400;
        GV(u16, e + 0x1C8) = 0;
        EN_STEP(e) += 1;
        /* fall through */
    case 1:
        if (!licker_PlayerFiring() && !((g_playerMoveFlags & 1) | ((g_playerMoveFlags >> 1) & 1))) return;
        EN_STEP(e) += 1;
        return;
    case 2:
        if (licker_AnimEventCall(e, 1, 2) == 0) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 0x14, 2);
        EN_STEP(e) += 1;
        return;
    case 3:
        if (GV(u16, EN_ANIMSTATE(e) + 0x14) != 0x3D0) return;
        EN_ALIVE(e) = 0;
        LW_VY = 0x190;
        LW_TIMER = 0x14;
        EN_STEP(e) += 1;
        GCALL4(FN_SOUND_CUE2, 6, 2, 0x7F, 0x7F);
        GCALL4(FN_SOUND_CUE2, 6, 3, 0x7F, 0x7F);
        GCALL4(F_PAD_RUMBLE, 0xFF, 0xFF, 0x20, 9);
        GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x3E);
        GV(s16, 0x80062E78) = 0;
        GCALL1(FN_MUSIC_PLAY, 0);
        return;
    case 4: {
        if (EN_X(e) < 0x960) {
            LW_FLAGS &= ~0x1000u;
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
        }
        u32 w = LW;
        if (GV(s32, w + 0x1C) != 0) {
            GV(s32, w + 0x1C) -= 1;
            GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), -100);
            EN_VX(e) = (s32)((u32)EN_VX(e) << 1);
            EN_VZ(e) = (s32)((u32)EN_VZ(e) << 1);
            EN_VY(e) = (s32)((u32)EN_VY(e) << 1);
            w = LW;
            EN_Y(e) = (s32)((u32)EN_Y(e) - (u32)GV(s32, w + 0x18));
            s32 vy = GV(s32, w + 0x18);
            GV(s32, w + 0x18) = vy - vy / 8;
            if (EN_Y(e) < 0x5DC) GCALL2(0x801004B4u, e, 1);
            return;
        }
        GV(s32, w + 0x1C) = 10;
        GV(s32, w + 0x18) = 0x14;
        EN_ALIVE(e) = 1;
        EN_STEP(e) += 1;
        GCALL2(FN_EN_SET_SPEED, e, 2);
        return;
    }
    case 5: {
        u32 w = LW;
        if (GV(s32, w + 0x1C) != 0) {
            GV(s32, w + 0x1C) -= 1;
            GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), -100);
        }
        w = LW;
        EN_Y(e) = (s32)((u32)EN_Y(e) + (u32)GV(s32, w + 0x18));
        s32 vy = GV(s32, w + 0x18);
        GV(s32, w + 0x18) = vy + vy / 8;
        if (EN_Y(e) >= 0) {
            EN_Y(e) = 0;
            EN_ALIVE(e) = 1;
            EN_STEP(e) += 1;
            return;
        }
        if (EN_ANIM(e) == 0x15) {
            if (GV(u16, EN_ANIMSTATE(e) + 0x14) == 0x3D3) EN_ALIVE(e) = 0;
            return;
        }
        if (licker_AnimEventCall(e, 1, 3) == 0) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 0x15, 2);
        return;
    }
    case 6:
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
        LW_FLAGS = ((LW_FLAGS & ~0x1000000u) | 2) & ~0x380u;
        EN_STATE(e) = 1;
        return;
    }
}

/* 80105508: the room-setup action, nothing every frame. */
void n_licker_RoomPre(void) {
}

/* 80105510 (e): place the licker by its room (+0x850) and the event
 * flags: room 0x6D: on the ceiling for the intro (action 0x12) the first
 * time, else on the floor (action 2) or asleep (action 0); room 0x6E: on
 * the floor (action 2). */
void n_licker_RoomSetup(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_ROOMID(e)) {
    case 0x6D:
        GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x3B);
        GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x34);
        if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x3B) == 0) {
            LW_FLAGS |= 0x5001;
            GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x3B);
            GCALL3(FN_EN_SET_ACTION, e, 0, (s32)EN_ANIM(e));
            return;
        }
        LW_FLAGS |= 0x4000;
        s32 z;
        if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x34) != 0) {
            if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x3E) == 0) {
                LW_FLAGS |= 0x1000;
                GCALL2(0x801004B4u, e, 0);
                EN_X(e) = 0x1388;
                EN_Y(e) = 0x9C4;
                EN_Z(e) = -0x17E;
                GV(u16, e + 0x1C8) = 0;
                GV(u16, e + 0x1C4) = 0;
                GV(u16, e + 0x1C6) = 0x400;
                GCALL3(FN_EN_SET_ACTION, e, 0x12, 0x13);
                return;
            }
            EN_X(e) = -0x1F4;
            z = -0x180;
        } else {
            EN_X(e) = -0x1F4;
            z = 0x7D0;
        }
        EN_Y(e) = 0;
        EN_Z(e) = z;
        GV(u16, e + 0x1C8) = 0;
        GV(u16, e + 0x1C6) = 0;
        GV(u16, e + 0x1C4) = 0;
        GCALL3(FN_EN_SET_ACTION, e, 2, 1);
        return;
    case 0x6E:
        if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x3B) != 0) {
            EN_X(e) = -0x3E8;
            EN_Y(e) = 0;
            EN_Z(e) = 0x1388;
        } else {
            GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x3B);
        }
        GCALL3(FN_EN_SET_ACTION, e, 2, (s32)EN_ANIM(e));
        LW_FLAGS |= 0x4000;
        return;
    }
}

/* 801067EC (e): state 1, active: crawling sounds, the action's handlers;
 * at the end of the animation stop moving. */
void n_licker_StateActive(void) {
    FRAME(0x18);
    u32 e = A0;
    A0 = e;
    n_licker_StepSound();
    GCALL1(GV(u32, LICKER_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    if (EN_PHASE(e) < 0)
        GCALL1(GV(u32, LICKER_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
    u32 p = EN_ANIMSTATE(e);
    if (GV(u16, p + 0x14) == GV(u16, p + 0xE)) {
        EN_VZ(e) = 0;
        EN_VX(e) = 0;
    }
}

/* Grab the player with the tongue if it's facing them, close enough and
 * allowed. */
static void licker_TongueGrab(u32 e, s32 reach) {
    if (!(EN_FLAGS(e) & EF_SEES)) return;
    if (GCALL2(FN_L_FACING, e, 0xC) == 0) return;
    if (!((s32)GCALL1(FN_EN_DIST_UPDATE, e) < reach)) return;
    if (GCALL1(FN_L_CAN_GRAB, e) == 0) return;
    GCALL3(FN_EN_GRAB_PLAYER, e, 8, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 801069D8 (e): the tongue (LW +0x38, its parts shown one by one):
 * 1 aim it from the head, 2 shoot it out, 3 draw it back in a part a
 * frame (grabbing at length 4 within 2500), 6 grab within 3500,
 * 7 run it out again and stop. Then update its matrix. */
void n_licker_Tongue(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 w = LW;
    u32 state = GV(u32, w + 0x3C);
    u32 t = GV(u32, w + 0x38);
    if (state < 8) LOOP_POLL(0x80106A1Cu);
    switch (state) {
    case 1:
        GV(s32, t + 0x1CC) = GV(s32, e + 0x16C) + 0x500;
        GV(u16, t + 0x1C4) = GV(u16, 0x801077D8);
        GV(u16, t + 0x1C6) = GV(u16, 0x801077DA);
        GV(u16, t + 0x1C8) = GV(u16, 0x801077DC);
        LW_TONGUE_STATE += 1;
        break;
    case 2: {
        s32 n = GV(s32, t + 0x1D0);
        LW_TONGUE_LEN = n;
        GV(u8, t + (u32)n) = 1;
        LW_TONGUE_STATE += 1;
        break;
    }
    case 3: {
        if (EN_FLAGS(e) & EF_SHOT) {
            LW_TONGUE_STATE = 6;
            LW_TONGUE_LEN -= 1;
            break;
        }
        s32 n = LW_TONGUE_LEN;
        GV(u8, t + (u32)n) = 0;
        LW_TONGUE_LEN = n - 1;
        if (LW_TONGUE_LEN == 4) licker_TongueGrab(e, 0x9C5);
        if (LW_TONGUE_LEN == 0) {
            LW_TONGUE_LEN = 1;
            LW_TONGUE_STATE += 1;
        }
        GV(u8, t + (u32)LW_TONGUE_LEN) = 1;
        break;
    }
    case 4:
    case 5:
        LW_TONGUE_STATE += 1;
        break;
    case 6:
        licker_TongueGrab(e, 0xDAD);
        LW_TONGUE_STATE += 1;
        break;
    case 7: {
        s32 n = LW_TONGUE_LEN;
        GV(u8, t + (u32)n) = 0;
        LW_TONGUE_LEN = n + 1;
        if (LW_TONGUE_LEN == GV(s32, t + 0x1D0)) LW_TONGUE_STATE = 0;
        else GV(u8, t + (u32)LW_TONGUE_LEN) = 1;
        break;
    }
    default:
        break;
    }
    GCALL2(F_OBJ_MATRIX, t + 0x180, t + 0x170);
}

/* 80106CCC (e): walking speed from the base speed by distance to the
 * player (x1.2 to 10000, x1.5 to 15000, x1.75 to 20000, x2 farther);
 * never faster than -0x7F. */
void n_licker_SpeedByDistance(void) {
    FRAME(0x18);
    u32 e = A0;
    EN_SPEED(e) = (s16)GV(u16, LW);
    if (EN_DIST(e) >= 0x1389) {                       /* FN_EN_DIST */
        s32 v = EN_SPEED(e);
        if (EN_DIST(e) < 0x2711) v = v * 6 / 5;
        else if (EN_DIST(e) < 0x3A99) v = v * 3 / 2;
        else if (EN_DIST(e) < 0x4E21) v = v * 7 / 4;
        else v = v * 2;
        EN_SPEED(e) = (s16)v;
    }
    if (EN_SPEED(e) < -0x7F) EN_SPEED(e) = -0x7F;
}

/* 80106DE8 (e): keep the marker object (+0x8BC) at the licker's height
 * (3000 lower and shown while on the ceiling, & 0x1000; 0 when upside
 * down); count down LW +0x44 while +0x320 & 0x200. */
void n_licker_Marker(void) {
    u32 e = A0;
    u32 m = GV(u32, e + 0x8BC);
    if (LW_FLAGS & 0x1000) {
        GV(s32, m + 0xB0) = EN_Y(e) - 0xBB8;
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
    } else {
        GV(s32, m + 0xB0) = 0;
        if (EN_ROTX(e) != 0x800) GV(s32, GV(u32, e + 0x8BC) + 0xB0) = EN_Y(e);
    }
    V0 = 0;
    if (!(EN_FLAGS(e) & 0x200)) return;
    u32 w = LW;
    s32 c = GV(s32, w + 0x44);
    if (c == 0) return;
    GV(s32, w + 0x44) = c - 1;
    V0 = (u32)(c - 1);
    if (c - 1 < 0) GV(s32, w + 0x44) = 0;
}

/* 80106E94 (spawn, e): set a licker up: model, hit factors and
 * parameters (type 0xE has its own), upside down on the ceiling (y below
 * -3000) or sideways on a wall (y below 0), its work block, the tongue
 * object; in some rooms it never drops (LW +0xC & 0x4000). */
void n_licker_Setup(void) {
    FRAME(0x18);
    u32 spawn = A0, e = A1;
    GV(u32, D_800BBB80_ADDR + (u32)GV(s32, spawn) * 4) = 0x80107550u;
    GV(u32, e + 0x840) = EN_TYPE(e) == 0xE ? 0x8010745Cu : 0x80107368u;
    s32 y = EN_Y(e);
    GV(u32, e + 0x844) = 0x8010762Cu;
    if (y < -0xBB7) {
        GV(u16, e + 0x1C4) = 0x800;
        EN_FLAGS(e) |= 0x8200;
    } else if (y < 0) {
        GV(u16, e + 0x1C4) = (u16)-0x400;
        GV(u16, e + 0x1C8) = 0x400;
        EN_FLAGS(e) |= 0x8000;
    }
    LW = LICKER_WORK_BASE + (u32)EN_SLOT(e) * LICKER_WORK_SIZE;
    s16 speed = (s16)GCALL2(FN_EN_BASE_SPEED, e, 0);
    u32 w = LW;
    GV(s32, w + 0x00) = speed;
    for (u32 off = 4; off <= 0x2C; off += 4) GV(u32, w + off) = 0;
    GV(u16, w + 0x30) = 0;
    GV(u16, w + 0x32) = 0;
    GV(u32, w + 0x34) = 0;
    GV(u32, w + 0x44) = 0;
    GV(u32, w + 0x48) = 0;
    GV(u32, w + 0x4C) = 0;
    u32 t = GCALL0(FN_OBJ_NEW);
    w = LW;
    GV(u32, w + 0x38) = t;
    GV(u32, w + 0x40) = 0;
    GV(u32, w + 0x3C) = 0;
    GV(u32, w + 0x70) = 0;
    GCALL1(FN_OBJ_ADD, t);

    s32 stage = GV(s32, 0x800A866C), room = GV(s32, 0x800B3F08);
    int stay = (stage == 1 && room == 0) || (stage == 2 && (room == 6 || room == 9)) ||
               (stage == 0xB && room == 0) || (stage == 0xD && room == 2);
    if (stay) {
        LW_FLAGS |= 0x4000;
        V0 = LW_FLAGS;
    } else {
        V0 = stage == 0xD ? (u32)room : 0x800B0000u;
    }
}

/* 80107094 (e): a licker's frame (see the top of the file). */
void n_licker_Update(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 handler = GV(u32, LICKER_STATES + (u32)((s32)EN_STATE(e) << 2));
    LW = LICKER_WORK_BASE + (u32)EN_SLOT(e) * LICKER_WORK_SIZE;
    GCALL1(handler, e);
    A0 = e;
    n_licker_Tongue();
    A0 = e;
    n_licker_SpeedByDistance();
    int hit = (EN_FLAGS(e) & EF_SHOT) != 0;
    if (!hit) {
        u32 w = LW;
        if ((GV(u32, w + 0xC) & 0x3000000) == 0x2000000) {
            EN_HP(e) = 0;
            GV(u32, w + 0xC) &= ~0x2000000u;
            hit = 1;
        }
    }
    if (hit) {
        GCALL1(FN_L_ON_HIT, e);
        GCALL1(FN_EN_HIT_POST, e);
    }
    A0 = e;
    n_licker_Marker();
}

/* ------------------------------------------------------------------ */
/* Moving about: the hunt (action 3) and the leap to the ceiling (11). */

/* 80100294 (e): far from the player (5000 and more) with an edge ahead
 * whose height is low (a ceiling above -0xBA0) within 3000: now and then
 * (not on every 90th frame of its counter) leap: action 1 (76/256) or,
 * unless shot or told not to, drop (action 8). Returns 1 if it did. */
void n_licker_TryLeap(void) {
    FRAME(0x20);
    u32 e = A0;
    s32 d = (s32)GCALL1(FN_EN_DIST_UPDATE, e);
    V0 = 0;
    if (EN_FLAGS(e) & EF_SEES) return;
    if (d < 0x1389) return;
    A0 = e;
    n_licker_EdgeAhead();
    if (V0 == 0) return;
    u32 w = LW;
    V0 = 0;
    if (GV(s32, w + 0x2C) >= 0xBB9) return;
    if (GV(s32, w + 0x28) >= -0xB9F) return;
    s32 c = GV(s32, w + 8);
    if (c == c / 90 * 90) return;
    if ((en_rand() & 0xFF) < 0x4C) {
        GCALL3(FN_EN_SET_ACTION, e, 1, (s32)EN_ANIM(e));
    } else {
        if (EN_FLAGS(e) & 0x200) { V0 = 0; return; }
        if (LW_FLAGS & 0x4000) { V0 = 0; return; }
        GCALL3(FN_EN_SET_ACTION, e, 8, (s32)EN_ANIM(e));
    }
    V0 = 1;
}

/* 8010044C (e): woken by a shot: into action 3 (hunting) at the type's
 * fast speed. */
void n_licker_WakeHit(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
    s16 speed = (s16)GCALL2(FN_EN_BASE_SPEED, e, 1);
    u32 w = LW;
    GV(s32, w + 0) = speed;
    GV(u32, w + 8) = 0;
    GV(u32, w + 0xC) = (GV(u32, w + 0xC) | 2) & ~0x380u;
    V0 = (u32)-0x381;
}

/* 80100830 (e, spread): is the player in its view cone (turned round
 * when it is upside down)? */
void n_licker_PlayerInCone(void) {
    FRAME(0x50);
    V0 = en_player_in_cone(sp, A0, (s32)A1);
}

/* 801009B8 (from, to): the first wall the path crosses from its front, or
 * -1 (zombie_CrossedWall). */
void n_licker_CrossedWall(void) {
    FRAME(0x40);
    V0 = (u32)en_crossed_segment_poll(A0, A1, GV(u32, EP_WALLS_N + 4), GV(u8, EP_WALLS_N), 16, 1, 0x80100B30u);
}

/* 80100C34 (e, dist): the wall crossed walking `dist` x 20 ahead, or -1. */
void n_licker_WallAhead(void) {
    FRAME(0x30);
    u32 e = A0;
    u32 v = sp + 0x10;
    en_point_ahead(e, v, (s32)A1);
    A0 = EN_POS(e); A1 = v;
    n_licker_CrossedWall();
}

/* 80100CE4 (from, to): the first area edge (0x800B60D0 list) the path
 * crosses, either way, or -1. */
void n_licker_CrossedEdge(void) {
    FRAME(0x40);
    V0 = (u32)en_crossed_segment_poll(A0, A1, GV(u32, EP_EDGES_N + 4), GV(u8, EP_EDGES_N), 0x14, 0, 0x80100E58u);
}

/* 80100F10 (e): the area edge 2000 ahead (kept in LW +0x24, -1 none):
 * its distance (+0x2C) and height (+0x28, returned); 0 if none. */
void n_licker_EdgeAhead(void) {
    FRAME(0x30);
    u32 e = A0;
    u32 v = sp + 0x10;
    en_point_ahead(e, v, 100);
    A0 = EN_POS(e); A1 = v;
    n_licker_CrossedEdge();
    s32 edge = (s32)V0;
    GV(s32, LW + 0x24) = edge;
    if (edge < 0) { V0 = 0; return; }
    u32 d = GCALL2(FN_L_EDGE_DIST, e, (u32)edge);
    u32 w = LW;
    GV(u32, w + 0x2C) = d;
    u32 h = GCALL1(FN_L_EDGE_HEIGHT, GV(u32, w + 0x24));
    GV(u32, LW + 0x28) = h;
    V0 = h;
}

/* 80101B18 (e): while the player keeps still and quiet (not running
 * within 8000, walking within 3000, firing, nor this +0x40000), count
 * frames (LW +8); after 600 settle down to crawling (action 2). Returns 1
 * then. */
void n_licker_CalmDown(void) {
    FRAME(0x20);
    u32 e = A0;
    int reset = 0;
    if (g_playerMoveSpeed < -0x50 && (s32)GCALL1(FN_EN_DIST, e) < 0x1F41) reset = 1;
    else if (((g_playerMoveFlags & 1) | ((g_playerMoveFlags >> 1) & 1)) &&
             (s32)GCALL1(FN_EN_DIST, e) < 0xBB9) reset = 1;
    else if (licker_PlayerFiring()) reset = 1;
    else if (EN_FLAGS(e) & 0x40000) reset = 1;
    if (reset) {
        GV(u32, LW + 8) = 0;
        V0 = 0;
        return;
    }
    u32 w = LW;
    s32 n = GV(s32, w + 8) + 1;
    GV(s32, w + 8) = n;
    if (n < 600) { V0 = 0; return; }
    GV(u32, w + 0xC) &= ~2u & ~4u;
    GCALL4(FN_EN_SET_ACTION_B, e, 2, (s32)EN_ANIM(e), 2);
    LW_BASE_SPEED = (s16)GCALL2(FN_EN_BASE_SPEED, e, 0);
    V0 = 1;
}

/* 80101C68 (e): the player in view, in its cone (+-11*12) and it on or
 * above the floor (y >= 0): pick what to do (0x80101940): 0 rear up
 * (action 1, facing kept in LW +0x20), 1 attack (action 5), 2 rear up,
 * 3 go for the player (action 4 or 0x18). */
void n_licker_Spot(void) {
    FRAME(0x20);
    u32 e = A0;
    if (!(EN_FLAGS(e) & EF_SEES)) return;
    if (licker_call2(n_licker_PlayerInCone, e, 0xC) == 0) return;
    if (EN_Y(e) < 0) return;
    LW_FLAGS |= 0x800000;
    switch ((s32)GCALL1(FN_L_PICK_MOVE, e)) {
    case 0:
        LW_FLAGS |= 0x14;
        GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
        GV(s32, LW + 0x20) = (s16)GCALL2(FN_ANGLE_TO, g_player, EN_POS(e));
        return;
    case 1:
        GV(s32, LW + 0x70) += 1;
        GCALL4(FN_EN_SET_ACTION_B, e, 5, 0xD, 4);
        return;
    case 2:
        LW_FLAGS |= 0x24;
        GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
        return;
    case 3:
        GCALL3(FN_EN_SET_ACTION, e, (en_rand() & 0xFF) < 0x80 ? 4 : 0x18, (s32)EN_ANIM(e));
        LW_FLAGS &= ~0x10000u & ~0x40000u;
        return;
    }
}

/* Which way to turn round a wall (1, 2, 0 don't) from the walls ahead
 * (ahead, at 100), after a quarter turn either way (left, right, at 50)
 * and the player's side. */
static s32 licker_AvoidDirection(u32 e, s32 ahead, s32 left, s32 right, s32 side) {
    if (side >= 0) { if (left == -1) return 1; }
    else if (right == -1) return 2;
    if (ahead == left && ahead != -1) return 2;
    if (ahead == right && ahead != -1) { LOOP_POLL(0x80101F08u); return 1; }
    if (left != -1) {
        if (right == -1 && side < 0) return 2;
    } else {
        if (right != -1 && side >= 0) { LOOP_POLL(0x80101F3Cu); return 1; }
        if (right == -1) return side < 0 ? 2 : 1;
    }
    /* close to the wall ahead: look an eighth of a turn either way */
    if ((s32)GCALL2(FN_L_WALL_DIST, e, (u32)ahead) >= 500) return 0;
    u16 yaw = GV(u16, e + 0x1C6);
    GV(u16, e + 0x1C6) = (yaw + 0x200) & 0xFFF;
    s32 l2 = (s32)licker_call2(n_licker_WallAhead, e, 100);
    GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) - 0x400) & 0xFFF;
    s32 r2 = (s32)licker_call2(n_licker_WallAhead, e, 100);
    GV(u16, e + 0x1C6) = yaw;
    if (l2 == -1) { if (r2 != -1) return 1; }
    else if (r2 == -1) return 2;
    s32 dr = (s32)GCALL2(FN_L_WALL_DIST, e, (u32)right);
    s32 dl = (s32)GCALL2(FN_L_WALL_DIST, e, (u32)left);
    if (ahead == -1) return 0;
    return dl < dr ? 2 : 1;
}

/* 80101E18 (e): crawling towards the player: when a wall is in the way
 * (or the player is out of its cone), turn along it (0x58 a frame) until
 * the way ahead is clear; else crawl on (LW +0x10: 0 straight, 1, 2
 * turning). */
void n_licker_AvoidWalls(void) {
    FRAME(0x30);
    u32 e = A0;
    if (GV(s32, LW + 0x10) == 0) {
        s32 dir = 0;
        s32 ahead = (s32)licker_call2(n_licker_WallAhead, e, 100);
        if (ahead != -1 || licker_call2(n_licker_PlayerInCone, e, 0x5A) == 0) {
            u16 yaw = GV(u16, e + 0x1C6);
            GV(u16, e + 0x1C6) = (yaw + 0x400) & 0xFFF;
            s32 left = (s32)licker_call2(n_licker_WallAhead, e, 0x32);
            GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) - 0x800) & 0xFFF;
            s32 right = (s32)licker_call2(n_licker_WallAhead, e, 0x32);
            GV(u16, e + 0x1C6) = yaw;
            s32 side = (s32)GCALL1(FN_L_PLAYER_SIDE, e);
            dir = licker_AvoidDirection(e, ahead, left, right, side);
        }
        u32 w = LW;
        GV(s32, w + 0x10) = dir;
        if (dir == 1 || dir == 2) {
            u32 yaw = (GV(u16, e + 0x1C6) & 0xFFF) + 0x1000;
            GV(u16, e + 0x1C6) = (u16)yaw;
            GV(u32, w + 0x14) = dir == 1 ? yaw + 0x400 : yaw - 0x400;
        }
    }
    switch (GV(s32, LW + 0x10)) {
    case 0:
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (s32)EN_SPEED(e));
        return;
    case 1:
    case 2:
        GV(u16, e + 0x1C6) += GV(s32, LW + 0x10) == 1 ? 0x58 : (u16)-0x58;
        if ((s32)licker_call2(n_licker_WallAhead, e, 100) == -1) {
            GV(u16, e + 0x1C6) &= 0xFFF;
            GV(u32, LW + 0x10) = 0;
        }
        return;
    }
}

/* 80102D04 (e): action 3 every frame: drop from the ceiling, settle
 * down, or spot the player. */
void n_licker_HuntPre(void) {
    FRAME(0x18);
    u32 e = A0;
    A0 = e;
    n_licker_TryDrop();
    if (V0 != 0) return;
    A0 = e;
    n_licker_CalmDown();
    if (V0 != 0) return;
    A0 = e;
    n_licker_Spot();
}

/* 80102D48 (e): action 3, hunting: once the start animation is over,
 * crawl after the player round the walls; on the ceiling (+0x320 &
 * 0x200) aim at a point ahead of the player (LW +0x34 lead, shortened
 * while a wall is between) and lunge at it (0x80101680) when far, or
 * drop (action 0xE) or rear up when the player passes beneath; on the
 * floor lunge when it sees the player, else go for it (action 4) within
 * 3000 and stop within 6000. */
void n_licker_HuntStep(void) {
    FRAME(0x40);
    u32 e = A0;
    LW_FLAGS |= 0x400000;
    switch (EN_STEP(e)) {
    case 0: {
        u32 an = EN_ANIMSTATE(e);
        if (!(GV(u16, an + 0x14) < GV(u16, an + 0x16))) return;
        s16 speed = (s16)GCALL2(FN_EN_BASE_SPEED, e, 1);
        u32 w = LW;
        GV(s32, w + 0) = speed;
        GV(u32, w + 8) = 0;
        GV(u32, w + 0x34) = 600;
        EN_STEP(e) += 1;
        GV(u32, w + 0xC) &= ~0x1000000u;
        return;
    }
    case 1:
        break;
    default:
        return;
    }
    A0 = e;
    n_licker_TryLeap();
    if (V0 != 0) return;
    u32 ppos = PLAYER_POS_ADDR;
    if ((s32)licker_call2(n_licker_CrossedWall, EN_POS(e), ppos) >= 0) {
        A0 = e;
        n_licker_AvoidWalls();
        return;
    }
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (s32)EN_SPEED(e));
    u32 fl = EN_FLAGS(e);
    if (fl & 0x200) {
        u32 v = sp + 0x10, a = sp + 0x20;
        GCALL3(FN_ROT_VELOCITY, PLAYER_ROT_ADDR, v, (u32)-10);
        u32 lead = GV(u32, LW + 0x34);
        MEM_W32(a + 0, MEM_R32(v + 0) * lead + GV(u32, g_player + 0x18));
        MEM_W32(a + 4, MEM_R32(v + 4) * lead + GV(u32, g_player + 0x1C));
        MEM_W32(a + 8, MEM_R32(v + 8) * lead + GV(u32, g_player + 0x20));
        if ((s32)licker_call2(n_licker_CrossedWall, ppos, a) >= 0) {
            u32 w = LW;
            if (GV(s32, w + 0x34) != 0) GV(s32, w + 0x34) -= 100;
        }
        lead = GV(u32, LW + 0x34);
        MEM_W32(v + 0, MEM_R32(v + 0) * lead + GV(u32, g_player + 0x18));
        MEM_W32(v + 4, MEM_R32(v + 4) * lead + GV(u32, g_player + 0x1C));
        MEM_W32(v + 8, MEM_R32(v + 8) * lead + GV(u32, g_player + 0x20));
        if ((s32)GCALL2(FN_L_DIST2D, EN_POS(e), v) > 1000) {
            s32 d = (s32)GCALL1(FN_EN_DIST, e);
            if ((s32)(GV(u32, LW + 0x34) * 10) < d) {
                GCALL2(FN_L_LUNGE, e, v);
                return;
            }
        }
        u32 zone = GCALL1(FN_EN_HIT_ZONE, e) & 0xFF;
        if (zone >= 8) return;
        LOOP_POLL(0x80102FECu);
        if ((zone == 3 || zone == 4) && (en_rand() & 0xFF) >= 0x7F) {
            LW_FLAGS |= 0x24;
            GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
            return;
        }
        GCALL4(FN_EN_SET_ACTION_B, e, 0xE, 0xB, 4);
        GV(s16, e + 0x862) = 5;
        EN_STATE(e) = 2;
        return;
    }
    if (fl & EF_SEES) {
        GCALL2(FN_L_LUNGE, e, ppos);
        return;
    }
    if ((s32)GCALL1(FN_EN_DIST, e) < 0xBB8) {
        GCALL3(FN_EN_SET_ACTION, e, 4, (s32)EN_ANIM(e));
        LW_FLAGS &= ~0x10000u & ~0x40000u;
        return;
    }
    if ((s32)GCALL1(FN_EN_DIST, e) < 0x1770) {
        EN_VX(e) = 0;
        EN_VY(e) = 0;
        EN_VZ(e) = 0;
    }
}

/* 80104138: action 11 (the leap up), nothing every frame. */
void n_licker_LeapPre(void) {
}

/* 80104140 (e): action 11: leap up to the ceiling: crouch (anim 0xA),
 * jump at the edge ahead (LW +0x50 the step, from its distance over the
 * jump's frames, 0x80107688..0x8010768C), turning over frame by frame
 * (0x80107690) and stopping at the ceiling (LW +0x28); then crawl on
 * upside down (+0x320 | 0x200). */
void n_licker_LeapStep(void) {
    FRAME(0x28);
    u32 e = A0;
    if ((u32)(s32)EN_STEP(e) < 7) LOOP_POLL(0x8010417Cu);
    switch ((u32)(s32)EN_STEP(e)) {
    case 0:
        EN_STEP(e) += 1;
        /* fall through */
    case 1: {
        GCALL3(FN_EN_SET_ANIM_B, e, 0xA, 4);
        s32 f0 = GV(s32, 0x80107688), f1 = GV(s32, 0x8010768C);
        u32 w = LW;
        s32 step = mips_div(GV(s32, w + 0x2C), (s32)((u32)f1 - ((u32)f0 - 0x10)));
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), w + 0x50, (u32)-step);
        w = LW;
        GV(u32, w + 0x50) <<= 1;
        GV(u32, w + 0x58) <<= 1;
        GV(u32, w + 0x54) <<= 1;
        u32 rot = sp + 0x10;
        MEM_W16(rot + 4, 0);
        MEM_W16(rot + 0, 0);
        MEM_W16(rot + 2, GV(u16, e + 0x1C6));
        GCALL3(FN_ROT_VELOCITY, rot, w + 0x60, 0x1C);
        EN_STEP(e) += 1;
        return;
    }
    case 2: {
        u32 an = EN_ANIMSTATE(e);
        if (!(GV(u16, an + 0x14) < GV(u16, an + 0x16))) return;
        EN_FLAGS(e) |= 0x200;
        EN_STEP(e) += 1;
        GV(u16, LW + 0x30) = GV(u16, e + 0x1C4) - 0x400;
        return;
    }
    case 3: {
        if (licker_AnimEventCall(e, 1, 1) != 0) {
            GCALL3(FN_EN_SET_ANIM_B, e, 0x11, 2);
            u16 rx = GV(u16, LW + 0x30);
            EN_STEP(e) += 1;
            GV(u16, e + 0x1C4) = rx;
            return;
        }
        u32 f0 = GV(u32, 0x80107688);
        u32 frame = GV(u16, EN_ANIMSTATE(e) + 0x14);
        GV(u16, e + 0x1C4) -= GV(u8, 0x80107690 + frame - f0);
        u32 w = LW;
        EN_X(e) += GV(s32, w + 0x50);
        EN_Y(e) += GV(s32, w + 0x54);
        EN_Z(e) += GV(s32, w + 0x58);
        if (!((s32)GV(u16, EN_ANIMSTATE(e) + 0x14) < (s32)(f0 + 0x10))) {
            EN_X(e) += GV(s32, w + 0x60);
            EN_Z(e) += GV(s32, w + 0x68);
        }
        s32 top = GV(s32, LW + 0x28);
        if (EN_Y(e) < top) EN_Y(e) = top;
        return;
    }
    case 4: {
        u32 an = EN_ANIMSTATE(e);
        if (GV(u16, an + 0x14) < GV(u16, an + 0x16)) EN_STEP(e) += 1;
        return;
    }
    case 5: {
        u32 w = LW;
        u32 f = GV(u32, w + 0xC) & ~2u & ~1u;
        GV(u32, w + 0xC) = f;
        if (f & 0x400000) {
            A0 = e;
            n_licker_WakeHit();
            LW_FLAGS &= ~0x400000u;
        } else {
            GCALL4(FN_EN_SET_ACTION_B, e, 2, 1, 2);
            LW_BASE_SPEED = (s16)GCALL2(FN_EN_BASE_SPEED, e, 0);
        }
        return;
    }
    case 6: {
        u32 w = LW;
        EN_STEP(e) = 1;
        GV(u16, e + 0x1C4) = 0;
        EN_X(e) = GV(s32, w + 0x60);
        EN_Y(e) = GV(s32, w + 0x64);
        EN_Z(e) = GV(s32, w + 0x68);
        return;
    }
    }
}

/* 8010054C (e, dir): every animated part's direction (+0xD), +0x10
 * cleared. */
void n_licker_SetPartsDir(void) {
    const u32 e = A0;
    const s32 n = EN_NPARTS(e);
    for (s32 i = 0; i < n;) {
        const u32 p = EN_ANIMPART(e, i);
        GV(u8, p + 0xD) = (u8)A1;
        GV(s16, EN_ANIMPART(e, i) + 0x10) = 0;
        if (!(++i < n)) break;
        LOOP_POLL(0x80100580u);
    }
}

/* 80100590 (rot, out, n): the vector (0, 0, n * 32) turned by rot (its
 * matrix, 0x8002AE98) into out, /32 rounded (an eighth or more of a unit
 * up). */
void n_licker_RotToVec(void) {
    FRAME(0x50);
    const u32 out = A1;
    const u32 m = sp + 0x10, v = sp + 0x30;
    for (u32 k = 0; k < 0x20; k += 4) GS(u32, m + k) = GV(u32, 0x80065B90u + k);
    GS(u16, v) = 0;
    GS(u16, v + 2) = 0;
    GS(u16, v + 4) = (u16)(A2 << 5);
    GCALL2(0x8002AE98u, A0, m);
    GCALL1(0x8002A778u, m);
    GCALL1(0x8002A7A8u, m);
    GCALL3(0x8002A958u, v, out, sp + 0x38);
    GS(u16, v) = (u16)(GS(u8, out) >> 4);
    GS(u16, v + 2) = (u16)(GS(u8, out + 4) >> 4);
    GS(u16, v + 4) = (u16)(GS(u8, out + 8) >> 4);
    GS(s32, out) >>= 5;
    GS(s32, out + 8) >>= 5;
    GS(s32, out + 4) >>= 5;
    if (!((s16)GS(u16, v) < 8)) GS(s32, out) += 1;
    if (!((s16)GS(u16, v + 2) < 8)) GS(s32, out + 4) += 1;
    if (!((s16)GS(u16, v + 4) < 8)) GS(s32, out + 8) += 1;
}

/* 801006FC (a, b): the x/z distance between two points. */
void n_licker_Dist2D(void) {
    FRAME(0x18);
    const s32 dx = GS(s32, A0) - GS(s32, A1), dz = GS(s32, A0 + 8) - GS(s32, A1 + 8);
    V0 = GCALL1(0x8002A3D8u, (u32)dx * (u32)dx + (u32)dz * (u32)dz);
}

/* 801007A8 (e): which side of the licker's facing line the player is on. */
void n_licker_PlayerSide(void) {
    FRAME(0x30);
    const u32 e = A0;
    const u32 v = sp + 0x10;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), v, (u32)-100);
    GS(u32, v) = GS(u32, v) + (u32)EN_X(e);
    GS(u32, v + 4) = GS(u32, v + 4) + (u32)EN_Y(e);
    GS(u32, v + 8) = GS(u32, v + 8) + (u32)EN_Z(e);
    GCALL4(FN_LINE_SIDE, EN_POS(e), v, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z);
}

/* 80100B60 (e, dist, out): the point dist x 20 ahead: its distance from
 * the eye (0x800A85D8) into *out; the first wall crossed on the way there
 * (0x801009B8), or -1. */
void n_licker_WallAheadDist(void) {
    FRAME(0x30);
    const u32 e = A0, out = A2;
    const u32 v = sp + 0x10;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), v, (u32)-(s32)A1);
    GS(s32, v) = GS(s32, v) * 20 + EN_X(e);
    GS(s32, v + 4) = GS(s32, v + 4) * 20 + EN_Y(e);
    GS(s32, v + 8) = GS(s32, v + 8) * 20 + EN_Z(e);
    GS(u32, out) = GCALL2(0x8007BDDCu, 0x800A85D8u, v);
    V0 = GCALL2(0x801009B8u, EN_POS(e), v);
}

/* 80100E88 (e, edge): the licker's distance from area edge `edge` (the
 * 0x800B60D4 list, 0x14 bytes each). */
void n_licker_EdgeDist(void) {
    FRAME(0x38);
    const u32 w = GV(u32, 0x800B60D4) + A1 * 0x14;
    const u32 a = sp + 0x10;
    GS(u32, a) = GV(u32, w);
    GS(u32, a + 8) = GV(u32, w + 4);
    GS(u32, a + 0x10) = GV(u32, w + 8);
    GS(u32, a + 0x18) = GV(u32, w + 0xC);
    V0 = GCALL3(FN_LINE_DIST, a, a + 0x10, EN_POS(A0));
}

/* 80100EEC (edge): the area edge's height (+0x10). */
void n_licker_EdgeHeight(void) {
    V0 = GV(u32, GV(u32, 0x800B60D4) + A0 * 0x14 + 0x10);
}

/* 80101004 (e): the facing (a quarter turn) for which the edge ahead
 * (0x80100F10) is the one the licker is on: its facing rounded to a
 * quarter, then a quarter to the left, then to the right, else -1; the
 * facing and the edge kept as they were. Returns the one found. */
void n_licker_TurnToEdge(void) {
    FRAME(0x28);
    const u32 e = A0;
    const s16 yaw = EN_YAW(e);
    const u32 edge = GV(u32, LW + 0x24), h = GV(u32, LW + 0x28);
    static const s16 add[3] = { 0, 0x400, -0x400 };
    s16 found = -1;
    for (int k = 0; k < 3; k++) {
        EN_YAW(e) = (s16)((yaw + add[k]) & 0xC00);
        if ((s32)GCALL1(0x80100F10u, e) < 0 && edge == GV(u32, LW + 0x24)) { found = EN_YAW(e); goto out; }
    }
    found = -1;
out:
    GV(u32, LW + 0x24) = edge;
    GV(u32, LW + 0x28) = h;
    EN_YAW(e) = yaw;
    V0 = (u32)(s32)found;
}

/* 80101100 (e): a timed turn (LW +0x32 frames of 0x20 each, the facing
 * at the end at LW +0x30): left while LW flag 0x400, right while 0x800. */
void n_licker_TurnTimed(void) {
    const u32 e = A0;
    static const u32 bit[2] = { 0x400, 0x800 };
    for (int k = 0; k < 2; k++) {
        if (!(LW_FLAGS & bit[k])) continue;
        const u16 t = (u16)(GV(u16, LW + 0x32) - 0x20);
        GV(u16, LW + 0x32) = t;
        if ((s16)t < 0) {
            EN_YAW(e) = GV(s16, LW + 0x30);
            LW_FLAGS &= ~bit[k];
            if (k) return;
        } else {
            EN_YAW(e) = (s16)(EN_YAW(e) + (k ? -0x20 : 0x20));
        }
    }
}

/* 801011E0 (e, target): steer toward the target: the angle between the
 * way it's moving (its speed forward, into +0x87C) and the target, as a
 * cosine; when it's not straight ahead, turn by a step (0x24 for nearly
 * behind down to 6 for nearly ahead, 0x28 for more than a right angle)
 * toward its side. */
void n_licker_SteerTo(void) {
    FRAME(0x38);
    const u32 e = A0, t = A1;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)(s32)EN_SPEED(e));
    const s32 vx = EN_VX(e), vz = EN_VZ(e);
    const s32 dx = (s16)(GS(u16, t) - GV(u16, e + 0x198));
    const s32 dz = (s16)(GS(u16, t + 8) - GV(u16, e + 0x1A0));
    const s32 l1 = (s32)GCALL1(0x8002A3D8u, (u32)vx * (u32)vx + (u32)vz * (u32)vz);
    const s32 l2 = (s32)GCALL1(0x8002A3D8u, (u32)dx * (u32)dx + (u32)dz * (u32)dz);
    const s32 c = mips_div((s32)(((u32)EN_VX(e) * (u32)dx + (u32)EN_VZ(e) * (u32)dz) << 12), (s32)((u32)l1 * (u32)l2));
    if (!(c < 0x1001)) return;
    static const s16 steps[10] = { 0x28, 0x24, 0x20, 0x1C, 0x18, 0x14, 0x10, 0xC, 8, 6 };
    const s32 k = (c * 10) >> 12;
    if ((u32)k < 10) LOOP_POLL(0x801012FCu);
    s32 step = (u32)k < 10 ? steps[k] : 0x28;
    const u32 v = sp + 0x10;
    GS(s32, v) = EN_X(e) + EN_VX(e);
    GS(s32, v + 4) = 0;
    GS(s32, v + 8) = EN_Z(e) + EN_VZ(e);
    if ((s32)GCALL4(FN_LINE_SIDE, EN_POS(e), v, GS(u32, t), GS(u32, t + 8)) <= 0) step = -step;
    EN_YAW(e) = (s16)((EN_YAW(e) + step) & 0xFFF);
}

/* 801013C8 (e): crawling when not blocked: on (+0x87C) at its speed, or
 * with flag 0x80000 into LW +4 = 2 (and LW flag 0x40000). Blocked (0x20):
 * the walls a quarter turn either way (licker_WallAheadDist; a clear way
 * farther than the player counts only without LW flag 0x4000): turn
 * 0x2C toward the clear side; with both blocked, at an edge high on the
 * ceiling (not held, 0x200) drop (action 8), or with LW flag 0x4000 near
 * the player (3000) LW +4 = 2 and LW flag 0x40000. */
void n_licker_Crawl(void) {
    FRAME(0x30);
    const u32 e = A0;
    s32 turn = 0;
    if (EN_FLAGS(e) & 0x20) {
        const s32 d = (s32)GCALL1(FN_EN_DIST_UPDATE, e);
        const u16 yaw = (u16)EN_YAW(e);
        EN_YAW(e) = (s16)((yaw + 0x400) & 0xFFF);
        s32 w1 = (s32)GCALL3(0x80100B60u, e, (u32)-(s32)EN_SPEED(e), sp + 0x10);
        EN_YAW(e) = (s16)((EN_YAW(e) - 0x800) & 0xFFF);
        s32 w2 = (s32)GCALL3(0x80100B60u, e, (u32)-(s32)EN_SPEED(e), sp + 0x14);
        EN_YAW(e) = (s16)yaw;
        if (!(LW_FLAGS & 0x4000)) {
            if (w1 == -1 && GS(s32, sp + 0x10) < d) w1 = 0;
            if (w2 == -1 && GS(s32, sp + 0x14) < d) w2 = 0;
        }
        if (w1 == -1) turn = 0x2C;
        else if (w2 == -1) turn = -0x2C;
        else if ((s32)GCALL1(0x80100F10u, e) < 0 && GV(s32, LW + 0x28) < -0xB9F && !(EN_FLAGS(e) & 0x200)) {
            if (!(LW_FLAGS & 0x4000)) {
                GCALL3(FN_EN_SET_ACTION, e, 8, (u32)(s32)EN_ANIM(e));
            } else if ((s32)GCALL1(FN_EN_DIST, e) < 0xBB9) {
                GV(s32, LW + 4) = 2;
                LW_FLAGS |= 0x40000;
            }
        }
    } else if (EN_FLAGS(e) & 0x80000) {
        GV(s32, LW + 4) = 2;
        LW_FLAGS |= 0x40000;
    } else {
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)(s32)EN_SPEED(e));
    }
    EN_YAW(e) = (s16)(EN_YAW(e) + turn);
}

/* 801015D0 (e, target): turn 0x60 toward the side of its facing the
 * target is on; the turn (+-0x60). */
void n_licker_TurnToward(void) {
    FRAME(0x38);
    const u32 e = A0, t = A1;
    const u32 r = sp + 0x20, v = sp + 0x10;
    GS(u16, r) = GV(u16, e + 0x1C4);
    GS(u16, r + 2) = GV(u16, e + 0x1C6);
    GS(u16, r + 4) = GV(u16, e + 0x1C8);
    GCALL3(FN_ROT_VELOCITY, r, v, (u32)-0x64);
    GS(s32, v) = GS(s32, v) + EN_X(e);
    GS(s32, v + 8) = GS(s32, v + 8) + EN_Z(e);
    const s32 turn = (s32)GCALL4(FN_LINE_SIDE, EN_POS(e), v, GS(u32, t), GS(u32, t + 8)) < 0 ? -0x60 : 0x60;
    EN_YAW(e) = (s16)((EN_YAW(e) + turn) & 0xFFF);
    V0 = (u32)turn;
}

/* 80101680 (e, target): unless the player is in its cone (+-12), turn
 * toward the target (licker_TurnToward); the turn, or 0. */
void n_licker_Lunge(void) {
    FRAME(0x20);
    const u32 e = A0, t = A1;
    if (GCALL2(FN_L_FACING, e, 0xC) != 0) { V0 = 0; return; }
    V0 = GCALL2(0x801015D0u, e, t);
}

/* 801018C0 (e): unless clinging up high (LW flags 0x3000 off the floor),
 * count LW +8 down; at 0 it wakes (LW flags 1, 4 off; action 1). */
void n_licker_SleepTimer(void) {
    FRAME(0x18);
    const u32 e = A0;
    if ((LW_FLAGS & 0x3000) && EN_Y(e) != 0) return;
    if (GV(s32, LW + 8) == 0) return;
    const s32 t = GV(s32, LW + 8) - 1;
    GV(s32, LW + 8) = t;
    if (t > 0) return;
    LW_FLAGS = LW_FLAGS & ~1u & ~4u;
    GCALL3(FN_EN_SET_ACTION, e, 1, 4);
}

/* 80101940 (e): what to do on seeing the player, by distance, each band
 * decided once (LW flags 0x80, 0x100, 0x200 until it leaves, 6000 on
 * clears them): 3000-5999: mostly 0 (watch) when nothing is between
 * the eye and it, else -1; 1000-2999: 2 or 3 (and, nearer than 1500, 1
 * unless LW +0x70 is set), the odds changed by LW flag 0x200000; below
 * 1000: 3. -1 for nothing. */
void n_licker_PickMove(void) {
    FRAME(0x20);
    const u32 e = A0;
    const s32 d = (s32)GCALL1(FN_EN_DIST_UPDATE, e);
    if (!(d < 0x1771)) {
        LW_FLAGS &= ~0x380u;
        V0 = (u32)-1;
        return;
    }
    if ((u32)(d - 0xBB8) < 0xBB8 && !(LW_FLAGS & 0x80)) {
        LW_FLAGS |= 0x80;
        if (!((GCALL0(FN_RAND) & 0xFF) < 0xFF)) { V0 = (u32)-1; return; }
        if (EN_FLAGS(e) & 0x200) { V0 = (u32)-1; return; }
        V0 = (s32)GCALL2(0x801009B8u, EN_POS(e), 0x800A85D8u) < 0 ? 0 : (u32)-1;
        return;
    }
    if ((u32)(d - 0x3E8) < 0x7D0) {
        if (LW_FLAGS & 0x100) { V0 = (u32)-1; return; }
        LW_FLAGS |= 0x100;
        const s32 r = (s32)(GCALL0(FN_RAND) & 0xFF);
        if (LW_FLAGS & 0x200000) {
            LW_FLAGS &= ~0x200000u;
            if (r < 0xB3) { V0 = 2; return; }
        } else {
            if (r < 0x80) { V0 = 2; return; }
        }
        if (!(d < 0x5DC)) { V0 = 3; return; }
        if (!(GV(s32, LW + 0x70) > 0)) { V0 = 1; return; }
        LW_FLAGS &= ~0x800000u;
        V0 = 2;
        return;
    }
    if (d < 0x3E8 && !(LW_FLAGS & 0x200)) {
        LW_FLAGS |= 0x200;
        LOOP_POLL(0x80101AF8u);
        V0 = 3;
        return;
    }
    V0 = (u32)-1;
}

/* 8010214C: can the player be grabbed (0x800BB19C 1, 0x800A28D0 clear)? */
void n_licker_CanGrab(void) {
    V0 = GV(s32, 0x800BB19C) == 1 ? GV(u32, 0x800A28D0) == 0 : 0;
}

/* 80102174 (e): reacting to a hit: held (0x200): with LW flag 0x8000
 * action 0xE (state 2); off the floor: drop (action 0xC) unless already;
 * in animations 8 or 0xE: nothing unless in state 2 or 3; in 0x14, 0x15:
 * now and then (1/8) recoil (action 0x10); else by the hit's side
 * (0x801077E0 into +0x32B): front or back sometimes recoil (0x10), the
 * sides sometimes stagger (0x11). LW flag 0x8000 cleared. */
void n_licker_HitReact(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (EN_FLAGS(e) & 0x200) {
        if (!(LW_FLAGS & 0x8000)) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 0xE, 0xB, 4);
        GV(u16, e + 0x862) = 5;
        EN_STATE(e) = 2;
        return;
    }
    if (EN_Y(e) < 0) {
        if (EN_ACTION(e) == 0x12) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 0xC, 0x12, 2);
        GV(u16, e + 0x862) = 6;
        EN_STATE(e) = 2;
        return;
    }
    const s16 anim = EN_ANIM(e);
    if (anim == 0xE || anim == 8) {
        if (EN_STATE(e) == 2 || EN_STATE(e) == 3) return;
    } else if (anim == 0x14 || anim == 0x15) {
        if ((GCALL0(FN_RAND) & 7) == 0) {
            GCALL4(FN_EN_SET_ACTION_B, e, 0x10, 0xE, 0x10);
            GV(u16, e + 0x862) = 8;
            EN_STATE(e) = 2;
        }
    } else {
        const u8 side = GV(u8, e + GV(u32, 0x801077E0) + 0x32B);
        if (side < 8) {
            LOOP_POLL(0x801022DCu);
            if (side == 0 || side == 7) {
                if ((s32)(GCALL0(FN_RAND) & 0xFF) < 0xC) {
                    GCALL4(FN_EN_SET_ACTION_B, e, 0x10, 0xE, 0x10);
                    GV(u16, e + 0x862) = 8;
                    EN_STATE(e) = 2;
                }
            } else if (side == 3 || side == 4) {
                if ((s32)(GCALL0(FN_RAND) & 0xFF) < 0xC) {
                    GCALL4(FN_EN_SET_ACTION_B, e, 0x11, 8, GV(u32, 0x8010767C));
                    GV(u16, e + 0x862) = 2;
                    EN_STATE(e) = 2;
                }
            } else {
                return;
            }
        }
    }
    LW_FLAGS &= ~0x8000u;
}

/* 801024A8 (e): this frame's hits: the strongest (by +0x33A, as the game
 * compares them pairwise) into 0x801077E0; each one's damage off the
 * health; while held (0x200) the damage adds up (LW +0x48, over 0x3C
 * frames from the first, LW +0x44) and at 100 sets LW flag 0x8000, as a
 * hit of 0x1F or more does. 1 while it's alive. */
void n_licker_TakeHits(void) {
    const u32 e = A0;
    LW_FLAGS &= ~0x8000u;
    s32 best = 0;
    const s32 n = EN_NHITS(e);
    for (s32 i = 0; i < n;) {
        best = EN_HIT_VAL(e, i + 1) < EN_HIT_VAL(e, i) ? i + 1 : i;
        if (!(++i < n)) break;
        LOOP_POLL(0x80102518u);
    }
    GV(s32, 0x801077E0) = best;
    if (EN_NHITS(e) < 0) { V0 = EN_HP(e) > 0; return; }
    for (s32 i = 0;;) {
        if (EN_FLAGS(e) & 0x200) {
            if (GV(s32, LW + 0x44) == 0) {
                GV(s32, LW + 0x44) = 0x3C;
                GV(s32, LW + 0x48) = 0;
            } else {
                const s32 sum = GV(s32, LW + 0x48) + EN_HIT_DMG(e, i);
                GV(s32, LW + 0x48) = sum;
                if (!(sum < 0x64)) {
                    GV(s32, LW + 0x44) = 0;
                    LW_FLAGS |= 0x8000;
                }
            }
        }
        if (!(EN_HIT_DMG(e, i) < 0x1F)) LW_FLAGS |= 0x8000;
        EN_HP(e) = (s16)(EN_HP(e) - EN_HIT_DMG(e, i));
        i++;
        if (EN_HP(e) <= 0) { V0 = 0; return; }
        if (EN_NHITS(e) < i) break;
        LOOP_POLL(0x801025F8u);
    }
    V0 = EN_HP(e) > 0;
}

/* 8010260C (e): hit: the hits taken (licker_TakeHits); alive: speed 1
 * and the reaction (licker_HitReact); dead: with LW flag 0x1000000 kept
 * at 1 health (LW flag 0x2000000), else speed 2 and its death
 * (0x80102380). The hits cleared, 0x8008159C, 0x80106C84. */
void n_licker_OnHit(void) {
    FRAME(0x18);
    const u32 e = A0;
    EN_FLAGS(e) &= ~0x10u;
    if (GCALL1(0x801024A8u, e) != 0) {
        GCALL2(FN_EN_SET_SPEED, e, 1);
        GCALL1(0x80102174u, e);
    } else if (LW_FLAGS & 0x1000000) {
        EN_HP(e) = 1;
        LW_FLAGS |= 0x2000000;
    } else {
        GCALL2(FN_EN_SET_SPEED, e, 2);
        GCALL1(0x80102380u, e);
    }
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
    GCALL1(0x80106C84u, e);
}

/* 801026C4 (e): action 0 (waiting) every frame: asleep (LW flag 1): the sleep timer, and while still
 * asleep, licker_IdleThink. */
void n_licker_IdlePreWake(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (!(LW_FLAGS & 1)) return;
    GCALL1(0x801018C0u, e);
    if (!(LW_FLAGS & 1)) return;
    GCALL1(0x801016C8u, e);
}

/* 80102730 (e): action 0: in animation 0, sway: the parts' direction turned at
 * frames 0x1AF and 0x1AA (LW +4 0, 1). */
void n_licker_SwayStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (EN_ANIM(e) != 0) return;
    const s32 st = GV(s32, LW + 4);
    const u16 f = GV(u16, EN_ANIMSTATE(e) + 0x14);
    if (st == 0) {
        if (f != 0x1AF) return;
        licker_call2(n_licker_SetPartsDir, e, (u32)-0x10);
        GV(s32, LW + 4) = 1;
    } else if (st == 1) {
        if (f != 0x1AA) return;
        licker_call2(n_licker_SetPartsDir, e, 0x10);
        GV(s32, LW + 4) = 0;
    }
}

/* 801027E0 (e): action 1 (getting up) every frame: drop if it can
 * (licker_TryDrop). */
void n_licker_GetUpPre(void) {
    FRAME(0x18);
    V0 = GCALL1(0x801001CCu, A0);
}

/* After getting up: on to the move LW flag 2 says (hunting, action 3)
 * or crawling (action 2). */
static void getup_next(u32 e) {
    if (LW_FLAGS & 2) {
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 4);
        LW_FLAGS &= ~0x381u;
    } else {
        GCALL3(FN_EN_SET_ACTION, e, 2, 1);
    }
}

/* 80102800 (e): action 1, getting up, by step: 0 when the animation has
 * settled: on (LW flag 4: step 1), or turn first (LW flag 8: step 4), or
 * step 3; 1 on; 2 at the animation's event: the action LW flags ask for
 * (0x100000: 0x19, 0x10: 6, 0x20: 7, 0x20000: 0x15) or waiting (0); 3 at
 * its event: on (getup_next); 4 the parts turned, step 5; 5 at the event:
 * on. */
void n_licker_GetUpStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    if ((u32)(s32)EN_STEP(e) < 6) LOOP_POLL(0x8010283Cu);
    switch ((u32)(s32)EN_STEP(e)) {
    case 0:
        if (GV(s16, EN_ANIMSTATE(e) + 0x10) > 0) return;
        if (LW_FLAGS & 4) {
            LW_FLAGS &= ~4u;
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        } else if (LW_FLAGS & 8) {
            LW_FLAGS &= ~8u;
            EN_STEP(e) = 4;
        } else {
            EN_STEP(e) = 3;
        }
        return;
    case 1:
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 2: {
        if (licker_AnimEventCall(e, 1, 2) == 0) return;
        const u32 f = LW_FLAGS;
        if (f & 0x100000) GCALL4(FN_EN_SET_ACTION_B, e, 0x19, 0, 4);
        else if (f & 0x10) GCALL4(FN_EN_SET_ACTION_B, e, 6, 0x13, 4);
        else if (f & 0x20) GCALL4(FN_EN_SET_ACTION_B, e, 7, 5, 4);
        else if (f & 0x20000) GCALL4(FN_EN_SET_ACTION_B, e, 0x15, 0x13, 4);
        else {
            GCALL4(FN_EN_SET_ACTION_B, e, 0, 0, 4);
            GV(s32, LW + 4) = 0;
        }
        return;
    }
    case 3:
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        getup_next(e);
        return;
    case 4:
        licker_call2(n_licker_SetPartsDir, e, (u32)-0x10);
        EN_STEP(e) = 5;
        return;
    case 5:
        if (licker_AnimEventCall(e, 1, 2) == 0) return;
        getup_next(e);
        return;
    }
}

/* 801030FC (e): action 4 (stalking) every frame: with the player in view
 * (0x40), 0x80101C68. */
void n_licker_StalkPre(void) {
    FRAME(0x18);
    if (EN_FLAGS(A0) & 0x40) V0 = GCALL1(0x80101C68u, A0);
    else V0 = 0;
}

/* 80103130 (e): action 4, stalking: step 0 when the animation has run,
 * the base speed (LW +0) and counters reset; step 1 a side (LW +4,
 * random); then each frame: in view (or LW flag 0x40000): with LW flag
 * 0x10000 and nothing between it and the eye, far (8000 on) up to the
 * ceiling (action 1, LW flags 0x20004), else woken; otherwise steer to a
 * point 8000 from the player at an angle from the camera by LW +4; when
 * blocked and 0x80000 (0x80020 both), LW flag 0x40000 and LW +4 3 or 4.
 * Out of view: LW flag 0x10000, crawling (licker_Crawl). Woken (0x8010044C)
 * after 150 frames near (5000), at once far, when shot, or after 60 more
 * frames near (LW +0x4C). */
void n_licker_StalkStep(void) {
    FRAME(0x38);
    const u32 e = A0;
    const s16 step = EN_STEP(e);
    if (step == 0) {
        const u32 a = EN_ANIMSTATE(e);
        if (!(GV(u16, a + 0x14) < GV(u16, a + 0x16))) return;
        GV(s32, LW) = (s16)GCALL2(FN_EN_BASE_SPEED, e, 1);
        GV(s32, LW + 8) = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        GV(s32, LW + 0x4C) = 0;
        return;
    }
    if (step == 1) {
        GV(u32, LW + 4) = GCALL0(FN_RAND) & 1;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    } else if (step != 2) {
        return;
    }
    if ((EN_FLAGS(e) & 0x40) || (LW_FLAGS & 0x40000)) {
        int steer = 1;
        if ((LW_FLAGS & 0x10000) && (s32)GCALL2(0x801009B8u, EN_POS(e), 0x800A85D8u) < 0) {
            steer = 0;
            if (!((s32)GCALL1(FN_EN_DIST, e) < 0x1F41)) {
                LW_FLAGS |= 0x20004;
                GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
            } else {
                GCALL1(FN_L_WAKE_HIT, e);
            }
        }
        if (steer) {
            const u32 r = sp + 0x20, v = sp + 0x10;
            GS(u16, r + 4) = 0;
            GS(u16, r) = 0;
            const u16 cam = GV(u16, 0x800A8606);
            if (GV(u32, LW + 4) < 5) LOOP_POLL(0x801032F4u);
            switch (GV(u32, LW + 4)) {
            case 0: GS(u16, r + 2) = (u16)(cam - 0x5CD); break;
            case 1: GS(u16, r + 2) = (u16)(cam + 0x5CD); break;
            case 2: GS(u16, r + 2) = cam; break;
            case 3: GS(u16, r + 2) = (u16)(cam - 0x1EF); break;
            case 4: GS(u16, r + 2) = (u16)(cam + 0x1EF); break;
            }
            GCALL3(FN_ROT_VELOCITY, r, v, (u32)-0x64);
            GS(s32, v) = GS(s32, v) * 80 + EP_PLAYER_X;
            GS(s32, v + 8) = GS(s32, v + 8) * 80 + EP_PLAYER_Z;
            GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)(s32)EN_SPEED(e));
            GCALL2(0x801011E0u, e, v);
        }
        if ((EN_FLAGS(e) & 0x80020) == 0x80020) {
            LW_FLAGS |= 0x40000;
            GV(u32, LW + 4) = (GCALL0(FN_RAND) & 1) + 3;
        }
    } else {
        if (!(LW_FLAGS & 0x10000)) LW_FLAGS |= 0x10000;
        GCALL1(0x801013C8u, e);
    }
    if ((s32)GCALL1(FN_EN_DIST, e) < 0x1388) {
        const s32 t = GV(s32, LW + 8) + 1;
        GV(s32, LW + 8) = t;
        if (!(t < 0x96)) GCALL1(FN_L_WAKE_HIT, e);
    } else {
        GCALL1(FN_L_WAKE_HIT, e);
    }
    if (EN_FLAGS(e) & 0x10) GCALL1(FN_L_WAKE_HIT, e);
    if (!((s32)GCALL1(FN_EN_DIST, e) < 0x1388)) {
        GV(s32, LW + 0x4C) = 0;
        return;
    }
    const s32 t = GV(s32, LW + 0x4C) + 1;
    GV(s32, LW + 0x4C) = t;
    if (!(t < 0x3C)) GCALL1(FN_L_WAKE_HIT, e);
}

/* 801034D8: action 5 every frame: nothing. */
void n_licker_Act5Pre(void) {
}

/* 801034E0 (e): action 5, a strike: speed 8, a frame counter (+0x354);
 * at the frame 0x80107680 says, with the player in view within 1500 and
 * grabbable, it grabs (0x80084D84 kind 6, 0x8008445C); at the animation's
 * event, on hunting (action 3; LW flag 2, 0x381 off). */
void n_licker_StrikeStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    const s16 step = EN_STEP(e);
    if (step == 0) {
        GCALL2(FN_EN_SET_SPEED, e, 8);
        GV(u32, e + 0x354) = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    } else if (step != 1) {
        return;
    }
    if (GV(u32, e + 0x354) == GV(u32, 0x80107680) && (EN_FLAGS(e) & 0x40) &&
        (s32)GCALL1(FN_EN_DIST_UPDATE, e) < 0x5DD && GCALL1(0x8010214Cu, e) != 0) {
        GCALL3(FN_EN_GRAB_PLAYER, e, 6, 0);
        GCALL1(FN_EN_GRAB_START, e);
    }
    GV(u32, e + 0x354) += 1;
    if (licker_AnimEventCall(e, 1, 2) == 0) return;
    GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
    LW_FLAGS = (LW_FLAGS | 2) & ~0x381u;
}

/* 801035F4 (obj, target): how far the target is from straight ahead of
 * the object (its facing at +0x44, position at +0x18): the angle (0 to
 * 0x800), as 0x1063 less it on its left, less 0x64 on its right. */
void n_licker_AngleTo(void) {
    FRAME(0x30);
    const u32 o = A0, t = A1;
    const u32 v = sp + 0x10;
    GCALL3(0x8006F7A8u, o + 0x44, v, (u32)-0x50);
    const s32 dx = (s16)(GS(u16, t) - GV(u16, o + 0x18));
    const s32 dz = (s16)(GS(u16, t + 8) - GV(u16, o + 0x20));
    const u32 vx = GS(u32, v), vz = GS(u32, v + 8);
    s32 a = (s32)GCALL2(0x8002BB48u, vz * (u32)dx - vx * (u32)dz, vx * (u32)dx + vz * (u32)dz);
    GS(s32, v) = GS(s32, v) + GV(s32, o + 0x18);
    GS(s32, v + 8) = GS(s32, v + 8) + GV(s32, o + 0x20);
    if (a < 0) a = -a;
    const s32 r = (s32)GCALL4(FN_LINE_SIDE, o + 0x18, v, GS(u32, t), GS(u32, t + 8)) < 0 ? a - 0x64 : 0x1063 - a;
    V0 = (u32)(s32)(s16)r;
}

/* The pounce's flight: while LW +0x1C frames are left, on by LW +0x18
 * (licker_RotToVec into +0x87C). */
static void pounce_fly(u32 e) {
    if (GV(s32, LW + 0x1C) == 0) return;
    GCALL3(0x80100590u, EN_ROT(e), EN_VEL(e), (u32)-GV(s32, LW + 0x18));
    GV(s32, LW + 0x1C) -= 1;
}

/* 801036FC: action 6 every frame: nothing. */
void n_licker_Act6Pre(void) {
}

/* 80103704 (e): action 6, the pounce: step 0 at the animation's event: a
 * cry, speed 2, the leap (animation 0x14), aimed at a point 2000 ahead of
 * the player (with the player in view the angle by licker_AngleTo, else
 * 0x800849D0; turned by it at once), the distance /20 (at most 0x3FF) a
 * frame for 0x12 frames, shots let through (0x8000); step 1 the landing
 * (0x15) at the event, flying meanwhile; step 2 at the event on hunting
 * (action 3; LW flags 0x10, 4 off, 0x200000 on, 0x381 off), flying;
 * at frame 0x3DD near (3000) with the player in view it grabs (kind 7). */
void n_licker_PounceStep(void) {
    FRAME(0x30);
    const u32 e = A0;
    const s16 step = EN_STEP(e);
    if (step == 0) {
        if (licker_AnimEventCall(e, 1, 2) == 0) return;
        GCALL3(FN_EN_ANIM_SOUND, e, 0xA, 0);
        GCALL2(FN_EN_SET_SPEED, e, 2);
        GCALL3(FN_EN_SET_ANIM_B, e, 0x14, 2);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        const u32 v = sp + 0x10;
        const int seen = (EN_FLAGS(e) & 0x40) != 0;
        if (seen) LW_FLAGS &= ~0x40u;
        GCALL3(FN_ROT_VELOCITY, 0x800A8604u, v, (u32)-0x64);
        GS(s32, v) = GS(s32, v) * 20 + EP_PLAYER_X;
        GS(s32, v + 8) = GS(s32, v + 8) * 20 + EP_PLAYER_Z;
        const s32 a = (s16)GCALL2(seen ? 0x801035F4u : FN_ANGLE_TO, e + 0x180, PLAYER_POS_ADDR);
        GV(s32, LW + 0x20) = a;
        if (!(a < 0x801)) GV(s32, LW + 0x20) = (-a) & 0xFFF;
        const s32 d = (s32)GCALL2(0x8007BDDCu, EN_POS(e), v) / 20;
        GV(s32, LW + 0x18) = d;
        if (!(d < 0x400)) GV(s32, LW + 0x18) = 0x3FF;
        EN_FLAGS(e) |= 0x8000;
        GV(s32, LW + 0x1C) = 0x12;
        EN_YAW(e) = (s16)(EN_YAW(e) + GV(u16, LW + 0x20));
        return;
    }
    if (step == 1) {
        if (licker_AnimEventCall(e, 1, 3) != 0) {
            GCALL3(FN_EN_SET_ANIM_B, e, 0x15, 2);
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
        pounce_fly(e);
        return;
    }
    if (step != 2) return;
    if (licker_AnimEventCall(e, 1, 1) != 0) {
        EN_FLAGS(e) &= ~0x8000u;
        LW_FLAGS = (LW_FLAGS & ~0x10u & ~4u) | 0x200000;
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 4);
        LW_FLAGS &= ~0x381u;
    }
    pounce_fly(e);
    if (LW_FLAGS & 0x40) return;
    if (GV(u16, EN_ANIMSTATE(e) + 0x14) != 0x3DD) return;
    if (!(EN_FLAGS(e) & 0x40)) return;
    if (!((s32)GCALL1(FN_EN_DIST_UPDATE, e) < 0xBB9)) return;
    if (GCALL1(0x8010214Cu, e) == 0) return;
    GCALL2(FN_EN_SET_SPEED, e, 3);
    GCALL3(FN_EN_GRAB_PLAYER, e, 7, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 80103B70: action 7 every frame: nothing. */
void n_licker_Act7Pre(void) {
}

/* 80103B78 (e): action 7, the tongue lash: LW +0x70 cleared; once the
 * animation has run, at the frame 0x80107684 says, speed 4 and the
 * tongue out (LW +0x3C 1); at the animation's event, on hunting (action
 * 3; LW flag 2 on, 0x381 and 0x20 off). */
void n_licker_LashStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    const s16 step = EN_STEP(e);
    if (step == 0) {
        GV(s32, LW + 0x70) = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    } else if (step == 1) {
        const u32 a = EN_ANIMSTATE(e);
        if (GV(u16, a + 0x14) < GV(u16, a + 0x16)) EN_STEP(e) = (s16)(step + 1);
    } else if (step == 2) {
        if ((s32)GV(u16, EN_ANIMSTATE(e) + 0x14) < GV(s32, 0x80107684)) return;
        GCALL2(FN_EN_SET_SPEED, e, 4);
        GV(s32, LW + 0x3C) = 1;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    } else if (step == 3) {
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
        LW_FLAGS = ((LW_FLAGS | 2) & ~0x381u) & ~0x20u;
    }
}

/* 80103CB4 (e): action 8 every frame: the timed turn (licker_TurnTimed). */
void n_licker_EdgeTurnPre(void) {
    FRAME(0x18);
    GCALL1(0x80101100u, A0);
}

/* 80103CD4 (e): action 8, turning to the edge to drop from: step 0 the
 * facing for the edge (licker_TurnToEdge; none: woken, step -1) and a
 * timed turn toward it the short way (LW flags 0x400 / 0x800, LW +0x30,
 * +0x32); step 1 once turned, shots let through (0x8000) and the drop
 * (action 9). */
void n_licker_EdgeTurnStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    const s16 step = EN_STEP(e);
    if (step == 0) {
        LW_FLAGS &= ~0xC00u;
        const u32 f = GCALL1(0x80101004u, e);
        GV(u16, LW + 0x30) = (u16)f;
        if ((s16)f < 0) {
            GCALL1(FN_L_WAKE_HIT, e);
            EN_STEP(e) = -1;
            return;
        }
        const s32 want = (s32)(f & 0xFFF) + 0x1000;
        const u32 now = (u32)GV(u16, e + 0x1C6) & 0xFFF;
        const s32 have = (s32)(now | 0x1000);
        if (have < want) {
            GV(u16, LW + 0x32) = (u16)(f - now);
            LW_FLAGS |= 0x400;
        } else if (want < have) {
            GV(u16, LW + 0x32) = (u16)(now - f);
            LW_FLAGS |= 0x800;
        }
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    } else if (step == 1) {
        if (LW_FLAGS & 0xC00) return;
        EN_FLAGS(e) |= 0x8000;
        GCALL3(FN_EN_SET_ACTION, e, 9, (u32)(s32)EN_ANIM(e));
    }
}

/* 80103DFC: action 9 every frame: nothing. */
void n_licker_Act9Pre(void) {
}

/* 80103E04 (e): action 9, dropping off an edge: step 0 the fall (anim
 * 0xA), a forward step (LW +0x50: the edge's distance LW +0x2C over the
 * frames 0x8010768C less 0x80107688 - 0x10, doubled) and the start kept
 * (LW +0x60); step 1 once the animation has run, the pitch to end at
 * (LW +0x30, a quarter down); step 2 tipping over the edge (by the table
 * at 0x80107690 per frame from 0x80107688, moving, dropping 0x1C a frame
 * from 0x10 frames on) until the event: anim 0x11 and the pitch set;
 * step 3 once that has run; step 4 falling (action 10, base speed); step
 * 6 back to the start (step 1). */
void n_licker_DropStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    const u32 a = EN_ANIMSTATE(e);
    if ((u32)(s32)EN_STEP(e) < 7) LOOP_POLL(0x80103E40u);
    switch ((u32)(s32)EN_STEP(e)) {
    case 0: {
        GCALL3(FN_EN_SET_ANIM_B, e, 0xA, 4);
        const s32 frames = GV(s32, 0x8010768C) - (GV(s32, 0x80107688) - 0x10);
        const s32 d = mips_div(GV(s32, LW + 0x2C), frames);
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), LW + 0x50, (u32)-d);
        GV(s32, LW + 0x50) <<= 1;
        GV(s32, LW + 0x58) <<= 1;
        GV(s32, LW + 0x54) <<= 1;
        GV(s32, LW + 0x60) = EN_X(e);
        GV(s32, LW + 0x64) = EN_Y(e);
        GV(s32, LW + 0x68) = EN_Z(e);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    }
    case 1:
        if (!(GV(u16, a + 0x14) < GV(u16, a + 0x16))) return;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        GV(u16, LW + 0x30) = (u16)(GV(u16, e + 0x1C4) - 0x400);
        return;
    case 2: {
        if (licker_AnimEventCall(e, 1, 1) != 0) {
            GCALL3(FN_EN_SET_ANIM_B, e, 0x11, 2);
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            GV(u16, e + 0x1C4) = GV(u16, LW + 0x30);
            return;
        }
        const s32 start = GV(s32, 0x80107688);
        const u32 f = GV(u16, EN_ANIMSTATE(e) + 0x14);
        GV(u16, e + 0x1C4) = (u16)(GV(u16, e + 0x1C4) - GV(u8, 0x80107690u + f - (u32)start));
        EN_X(e) += GV(s32, LW + 0x50);
        EN_Z(e) += GV(s32, LW + 0x58);
        if (!((s32)GV(u16, EN_ANIMSTATE(e) + 0x14) < start + 0x10)) EN_Y(e) -= 0x1C;
        return;
    }
    case 3:
        if (!(GV(u16, a + 0x14) < GV(u16, a + 0x16))) return;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 4:
        GCALL3(FN_EN_SET_ACTION, e, 0xA, (u32)(s32)EN_ANIM(e));
        GV(s32, LW) = (s16)GCALL2(FN_EN_BASE_SPEED, e, 1);
        return;
    case 6:
        EN_STEP(e) = 1;
        GV(u16, e + 0x1C4) = 0;
        EN_X(e) = GV(s32, LW + 0x60);
        EN_Y(e) = GV(s32, LW + 0x64);
        EN_Z(e) = GV(s32, LW + 0x68);
        return;
    }
}

/* 801040AC: action 10 every frame: nothing. */
void n_licker_Act10Pre(void) {
}

/* 801040B4 (e): action 10, falling: on at its speed until it's down to
 * 600 below the edge's height (LW +0x28), then stopped there and onto the
 * landing (action 11). */
void n_licker_FallStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (EN_STEP(e) != 0) return;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)(s32)EN_SPEED(e));
    if (GV(s32, LW + 0x28) + 0x258 < EN_Y(e)) return;
    EN_VZ(e) = 0;
    EN_VY(e) = 0;
    EN_VX(e) = 0;
    EN_Y(e) = GV(s32, LW + 0x28) + 0x258;
    GCALL3(FN_EN_SET_ACTION, e, 0xB, (u32)(s32)EN_ANIM(e));
}

/* 801048A4: action 14 every frame: nothing. */
void n_licker_Act14Pre(void) {
}

/* 801048AC (e): action 14, flipping down off the ceiling: at the event
 * (7 ahead) anim 0xC; speed 7; then turned about, on the floor (y 0, no
 * pitch, 0x200 and 0x8000 off); at the event on hunting (action 3, state
 * 1). */
void n_licker_FlipStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    switch ((u32)(s32)EN_STEP(e)) {
    case 0:
        if (licker_AnimEventCall(e, 1, 7) == 0) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 0xC, 2);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 1:
        GCALL2(FN_EN_SET_SPEED, e, 7);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 2:
        EN_YAW(e) = (s16)((EN_YAW(e) + 0x800) & 0xFFF);
        EN_Y(e) = 0;
        EN_ROTX(e) = 0;
        EN_FLAGS(e) = EN_FLAGS(e) & ~0x200u & ~0x8000u;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 3:
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
        LW_FLAGS = (LW_FLAGS | 2) & ~0x381u;
        EN_STATE(e) = 1;
        return;
    }
}

/* 80105330: action 19 every frame: nothing. */
void n_licker_Act19Pre(void) {
}

/* 80105338 (e): action 19, dropping in from above: anim 0xC, the marker
 * cleared (+0x8BC +0xD4), state 1, kept alive (LW flag 0x1000000); once
 * the animation has run its parts shown and a fall speed of 100 (LW +8);
 * hidden from the frame 0x801076E8 says while it falls, faster by an
 * eighth a frame, down to the floor (shown again); at the event woken
 * (0x8010044C; 0x200, 0x8000 and LW flag 0x1000000 off). */
void n_licker_DropInStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u32 a = EN_ANIMSTATE(e);
    if ((u32)(s32)EN_STEP(e) < 5) LOOP_POLL(0x80105370u);
    switch ((u32)(s32)EN_STEP(e)) {
    case 0:
        GCALL3(FN_EN_SET_ANIM_B, e, 0xC, 2);
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
        EN_STATE(e) = 1;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        LW_FLAGS |= 0x1000000;
        return;
    case 1:
        if (!(GV(u16, a + 0x14) < GV(u16, a + 0x16))) return;
        licker_call2(n_licker_ShowParts, e, 1);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        GV(s32, LW + 8) = 0x64;
        return;
    case 2:
        if ((s32)GV(u16, a + 0x14) < GV(s32, 0x801076E8)) return;
        EN_ALIVE(e) = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 3:
        if (EN_Y(e) >= 0) {
            EN_Y(e) = 0;
            EN_ALIVE(e) = 1;
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            return;
        }
        EN_Y(e) += GV(s32, LW + 8);
        GV(s32, LW + 8) += GV(s32, LW + 8) / 8;
        return;
    case 4:
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        GCALL1(FN_L_WAKE_HIT, e);
        EN_FLAGS(e) = EN_FLAGS(e) & ~0x200u & ~0x8000u;
        LW_FLAGS &= ~0x1000000u;
        return;
    }
}

#define LICKER_CUE       GV(u32, 0x801078DC)   /* room 0xEB: set when its licker has come down */

/* 80105BB4: action 22 every frame: nothing. */
void n_licker_Act22Pre(void) {
}

/* 80105BBC (e): action 22, a scripted entrance through a shaft (rooms
 * 0x97, 0x98, 0xEB, 0xEC): hidden and held (LW flag 0x1000000) until the
 * room's event flag (0x44, 0x60) or the cue (0x801078DC, room 0xEC) says
 * so; then anim 0x14 rising out of sight, LW +0x1C frames of travel back
 * along its facing at double speed, slowing by an eighth a frame, with the
 * room's flags (0x64 and a rumble, 0x65/0x66 and 0xB0) set halfway; then
 * falling back down onto the floor (anim 0x15), and on to hunting (action
 * 3, state 1). */
void n_licker_ShaftStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    const s32 room = EN_ROOMID(e);
    if ((u32)(s32)EN_STEP(e) < 7) LOOP_POLL(0x80105BF8u);
    switch ((u32)(s32)EN_STEP(e)) {
    case 0:
        if (room == 0xEB) LICKER_CUE = 0;
        else if (room == 0xEC) EN_FLAGS(e) |= 0x8000;
        licker_call2(n_licker_ShowParts, e, 0);
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
        GV(u32, e + 0x8B4) = 1;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        LW_FLAGS |= 0x1000000;
        GV(u32, e + 0x170) = 0;
        return;
    case 1:
        if (room == 0xEB) {
            if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x44) == 0) return;
        } else if (room >= 0xEC) {
            if (room != 0xEC || LICKER_CUE == 0) return;
        } else {
            if (!(room < 0x99) || room < 0x97) return;
            if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x60) == 0) return;
        }
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 2:
        if (licker_AnimEventCall(e, 1, 2) == 0) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 0x14, 2);
        GV(u32, e + 0x170) = 0x1000;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 3:
        if (GV(u16, EN_ANIMSTATE(e) + 0x14) != 0x3D0) return;
        EN_ALIVE(e) = 0;
        LW_VY = 0x190;
        LW_TIMER = 0x14;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 4: {
        if (room == 0xEC) {
            if (LW_TIMER == 5) {
                EN_FLAGS(e) &= ~0x8000u;
                GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
                GV(u32, e + 0x8B4) = 0;
            }
        } else if (room == 0xEB || room == 0x97 || room == 0x98) {
            if (LW_TIMER == 5) {
                GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
                GV(u32, e + 0x8B4) = 0;
            }
            if (LW_TIMER == 10) {
                if (room == 0xEB) {
                    if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, 0x4A) == 0) {
                        GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x64);
                        GCALL4(F_PAD_RUMBLE, 0xFF, 0xFF, 0x16, 9);
                    } else {
                        GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0x64);
                    }
                } else {
                    const u32 tested = room == 0x97 ? 0x4E : 0x4F;
                    if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS, tested) == 0)
                        GCALL2(FN_FLAG_SET, EVENT_FLAGS, room == 0x97 ? 0x65 : 0x66);
                    GCALL2(FN_FLAG_SET, EVENT_FLAGS, 0xB0);
                }
            }
        } else if (LW_TIMER == 5) {
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
            GV(u32, e + 0x8B4) = 0;
        }
        const s32 t = LW_TIMER;
        if (t == 0) {
            LW_TIMER = 10;
            LW_VY = 0x14;
            EN_ALIVE(e) = 1;
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            GCALL2(FN_EN_SET_SPEED, e, 2);
            return;
        }
        LW_TIMER = t - 1;
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)-100);
        EN_VX(e) <<= 1;
        EN_VZ(e) <<= 1;
        EN_VY(e) <<= 1;
        EN_Y(e) -= LW_VY;
        LW_VY = LW_VY - LW_VY / 8;
        if (EN_Y(e) < 0x5DC) licker_call2(n_licker_ShowParts, e, 1);
        return;
    }
    case 5:
        if (LW_TIMER != 0) {
            LW_TIMER = LW_TIMER - 1;
            GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)-100);
        }
        EN_Y(e) += LW_VY;
        LW_VY = LW_VY + LW_VY / 8;
        if (EN_Y(e) >= 0) {
            EN_Y(e) = 0;
            EN_ALIVE(e) = 1;
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            return;
        }
        if (EN_ANIM(e) == 0x15) {
            if (GV(u16, EN_ANIMSTATE(e) + 0x14) == 0x3D3) EN_ALIVE(e) = 0;
            return;
        }
        if (licker_AnimEventCall(e, 1, 3) == 0) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 0x15, 2);
        return;
    case 6:
        if (licker_AnimEventCall(e, 1, 1) == 0) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
        LW_FLAGS = ((LW_FLAGS & ~0x1000000u) | 2) & ~0x381u;
        EN_STATE(e) = 1;
        if (EN_ROOMID(e) == 0xEB) LICKER_CUE = 1;
        return;
    }
}

/* 80106214: action 24 every frame: nothing. */
void n_licker_Act24Pre(void) {
}

/* 8010621C (e): action 24, wandering off: once the animation has started
 * its walking speed (LW +0, the type's speed 1); a point 60 steps ahead
 * of the player along its facing (LW +0x60, +0x68) as the target; steering
 * to it (licker_SteerTo) until within 2000 (checked every 4th frame).
 * Blocked (0x20): the walls a quarter turn either way, a clear side kept
 * only 78/256 of the time unless LW flag 0x4000: turn 0x2C toward the
 * clear side; with both blocked it wakes on seeing the player
 * (0x8010044C), or high on the ceiling (not held) drops (action 8) or,
 * with LW flag 0x4000, moves on. Then back to waiting (action 1, LW flags
 * 0x100004). */
void n_licker_WanderStep(void) {
    FRAME(0x40);
    const u32 e = A0;
    switch ((u32)(s32)EN_STEP(e)) {
    case 0: {
        const u32 a = EN_ANIMSTATE(e);
        if (!(GV(u16, a + 0x14) < GV(u16, a + 0x16))) return;
        const s32 s = (s16)GCALL2(FN_EN_BASE_SPEED, e, 1);
        GV(s32, LW + 0) = s;
        GV(s32, LW + 8) = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        GV(s32, LW + 0x4C) = 0;
        return;
    }
    case 1: {
        const u32 v = sp + 0x10;
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), v, (u32)-0x64);
        const s32 x = GS(s32, v) * 60 + GV(s32, g_player + 0x18);
        GS(s32, v) = x;
        const s32 z = GS(s32, v + 8) * 60 + GV(s32, g_player + 0x20);
        GS(s32, v + 8) = z;
        GV(s32, LW + 0x60) = x;
        GV(s32, LW + 0x68) = z;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    }
    case 2: {
        GCALL2(0x801011E0u, e, LW + 0x60);              /* licker_SteerTo */
        if ((ep_frameCount & 3) == 0 &&
            (s32)GCALL2(0x8007BDDCu, EN_POS(e), LW + 0x60) < 0x7D0)
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        if (!(EN_FLAGS(e) & 0x20)) return;
        GCALL1(FN_EN_DIST_UPDATE, e);
        const u16 yaw = (u16)EN_YAW(e);
        EN_YAW(e) = (s16)((yaw + 0x400) & 0xFFF);
        s32 w1 = (s32)GCALL3(0x80100B60u, e, (u32)-(s32)EN_SPEED(e), sp + 0x20);
        EN_YAW(e) = (s16)((EN_YAW(e) - 0x800) & 0xFFF);
        s32 w2 = (s32)GCALL3(0x80100B60u, e, (u32)-(s32)EN_SPEED(e), sp + 0x24);
        EN_YAW(e) = (s16)yaw;
        if (!(LW_FLAGS & 0x4000)) {
            if (!((w1 == -1 || w2 == -1) && (en_rand() & 0xFF) >= 0xB2)) { w1 = 0; w2 = 0; }
        }
        s32 turn = 0;
        if (w1 == -1) turn = 0x2C;
        else if (w2 == -1) turn = -0x2C;
        else if ((s32)GCALL1(FN_L_SEES_PLAYER, e) >= 0) {
            GCALL1(FN_L_WAKE_HIT, e);
            return;
        } else if (GV(s32, LW + 0x28) < -0xB9F && !(EN_FLAGS(e) & 0x200)) {
            if (!(LW_FLAGS & 0x4000)) GCALL3(FN_EN_SET_ACTION, e, 8, (u32)(s32)EN_ANIM(e));
            else EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
        EN_YAW(e) = (s16)(EN_YAW(e) + turn);
        return;
    }
    case 3:
        LW_FLAGS |= 0x100004;
        GCALL4(FN_EN_SET_ACTION_B, e, 1, 0x16, 4);
        return;
    }
}

/* 80106570: action 25 every frame: nothing. */
void n_licker_Act25Pre(void) {
}

/* 80106578 (e): action 25, lurking: 150 frames (LW +8, LW flag 0x100000
 * off), woken early when hit (0x40); at the end, half the time (127/256)
 * stalking (action 4; LW flags 0x10000, 0x40000 off), else woken
 * (0x8010044C). Meanwhile its head swings (licker_SetPartsDir by -16 at
 * frame 0x1AF, back by 16 at 0x1AA; LW +4 the side). */
void n_licker_LurkStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    switch ((u32)(s32)EN_STEP(e)) {
    case 0:
        GV(s32, LW + 8) = 0x96;
        LW_FLAGS &= ~0x100000u;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        /* fall through */
    case 1:
        if (EN_FLAGS(e) & 0x40) {
            GCALL1(FN_L_WAKE_HIT, e);
        } else {
            const s32 t = GV(s32, LW + 8) - 1;
            GV(s32, LW + 8) = t;
            if (t <= 0) {
                if ((en_rand() & 0xFF) < 0x7F) {
                    GCALL4(FN_EN_SET_ACTION_B, e, 4, 0x11, 4);
                    LW_FLAGS = LW_FLAGS & ~0x10000u & ~0x40000u;
                } else {
                    GCALL1(FN_L_WAKE_HIT, e);
                }
            }
        }
        switch (GV(s32, LW + 4)) {
        case 0:
            if (GV(u16, EN_ANIMSTATE(e) + 0x14) != 0x1AF) return;
            GCALL2(0x8010054Cu, e, (u32)-0x10);       /* licker_SetPartsDir */
            GV(s32, LW + 4) = 1;
            return;
        case 1:
            if (GV(u16, EN_ANIMSTATE(e) + 0x14) != 0x1AA) return;
            GCALL2(0x8010054Cu, e, 0x10);
            GV(s32, LW + 4) = 0;
            return;
        }
        return;
    }
}

/* 80106888 (e): state 2: hits cleared (+0x324 = -1, flag 0x10 off), the
 * action's handlers (as in state 1, without the crawling sounds); at the
 * end of the animation stop moving. */
void n_licker_StateHurt(void) {
    FRAME(0x18);
    const u32 e = A0;
    EN_NHITS(e) = -1;
    EN_FLAGS(e) &= ~0x10u;
    GCALL1(GV(u32, LICKER_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    if (EN_PHASE(e) < 0)
        GCALL1(GV(u32, LICKER_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
    const u32 p = EN_ANIMSTATE(e);
    if (GV(u16, p + 0x14) == GV(u16, p + 0xE)) {
        EN_VZ(e) = 0;
        EN_VX(e) = 0;
    }
}

/* 801069D0: state 4: nothing. */
void n_licker_State4(void) {
}

/* 80106C84: hide every part of the tongue (LW +0x38). */
void n_licker_HideTongue(void) {
    const u32 o = LW_TONGUE;
    u32 i = 0;
    if (GV(u8, o + 0x28) != 0) {
        for (;;) {
            GV(u8, o + i) = 0;
            i++;
            if (!((s32)i < (s32)GV(u8, o + 0x28))) break;
            LOOP_POLL(0x80106CBCu);
        }
    }
    V0 = i ? o + i : 0;
}

/* 8010074C (e, wall): its distance from the wall's line. */
void n_licker_WallDist(void) {
    FRAME(0x38);
    u32 w = GV(u32, 0x800B60CC) + (A1 << 4);
    GS(u32, sp + 0x10) = GV(u32, w + 0x0);
    GS(u32, sp + 0x18) = GV(u32, w + 0x4);
    GS(u32, sp + 0x20) = GV(u32, w + 0x8);
    GS(u32, sp + 0x28) = GV(u32, w + 0xC);
    V0 = gcall(FN_LINE_DIST, sp + 0x10, sp + 0x20, EN_POS(A0), 0);
}

/* 80102380 (e): killed (once: state 3): the room's kill noted; held
 * (0x200): action 0xF; off the floor: drop (action 0xC); else by the
 * hit's side (0x801077E0 into +0x32B): front and back recoil (0x10),
 * the sides stagger (0x11). */
void n_licker_Die(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (EN_STATE(e) == 3) return;
    GCALL2(FN_EN_KILLED, e, (u32)(s32)EN_ROOMID(e));
    if (EN_FLAGS(e) & 0x200) {
        GCALL4(FN_EN_SET_ACTION_B, e, 0xF, 0xF, 2);
        GV(u16, e + 0x862) = 0;
        EN_STATE(e) = 3;
        return;
    }
    if (EN_Y(e) < 0) {
        GCALL4(FN_EN_SET_ACTION_B, e, 0xC, 0x12, 2);
        GV(u16, e + 0x862) = 6;
        EN_STATE(e) = 3;
        return;
    }
    const u8 side = GV(u8, e + GV(u32, 0x801077E0) + 0x32B);
    if (side < 8) {
        LOOP_POLL(0x80102448u);
        if (side >= 2 && side <= 5) {
            GCALL4(FN_EN_SET_ACTION_B, e, 0x11, 8, GV(u32, 0x8010767C));
            GV(u16, e + 0x862) = 2;
        } else {
            GCALL4(FN_EN_SET_ACTION_B, e, 0x10, 0xE, 0x10);
            GV(u16, e + 0x862) = 8;
        }
    }
    EN_STATE(e) = 3;
}

/* 80104B50 (e): action 0xC's every-frame part: nothing. */
void n_licker_DropPre(void) {
}

/* 80104B58 (e): action 0xC, dropping off the ceiling: its parts turned
 * (-0x30) and the fall (speed 20, 16 frames); until frame 0x337 it lands
 * (alive: hidden 4 frames; dead: animation 9, step 6) while moving on its
 * fall, slowing by 2 a frame, until frame 0x33C; shown again with
 * animation 0xE; once the animation has run back to its start, at its
 * event it gets up (action 3, LW flags +2 -0x380, state 1), or dead at
 * the event it's gone (+0x320 | 0x4001). */
void n_licker_Drop(void) {
    FRAME(0x20);
    const u32 e = A0;
    const u32 step = (u32)(s32)EN_STEP(e);
    if (!(step < 7)) return;
    LOOP_POLL(0x80104B94u);
    switch (step) {
    case 1:
        A0 = e; A1 = (u32)-0x30;
        n_licker_SetPartsDir();
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        GV(s32, LW + 0x18) = 0x14;
        GV(s32, LW + 0x1C) = 0x10;
        return;
    case 2: {
        if (GV(u16, EN_ANIMSTATE(e) + 0x14) < 0x337) {
            if (EN_HP(e) > 0) {
                EN_ALIVE(e) = 0;
                GV(s32, LW + 0x8) = 4;
                EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            } else {
                GCALL3(FN_EN_SET_ANIM_B, e, 9, GV(u32, 0x801076C4));
                EN_STEP(e) = 6;
                EN_FLAGS(e) |= 2;
            }
        }
        if (!(GV(u16, EN_ANIMSTATE(e) + 0x14) < 0x33C)) return;
        const s32 t = GV(s32, LW + 0x1C);
        if (t == 0) return;
        A0 = EN_ROT(e); A1 = EN_VEL(e); A2 = (u32)(GV(s32, LW + 0x18) * t);
        n_licker_RotToVec();
        const u32 w = LW;
        const s32 left = GV(s32, w + 0x1C) - 2;
        GV(s32, w + 0x1C) = left < 0 ? 0 : left;
        return;
    }
    case 3:
        if (GV(s32, LW + 0x8) <= 0) {
            EN_ALIVE(e) = 1;
            GCALL3(FN_EN_SET_ANIM_B, e, 0xE, 2);
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
        GV(s32, LW + 0x8) -= 1;
        return;
    case 0:
    case 4:
        if (GV(s16, EN_ANIMSTATE(e) + 0x10) > 0) return;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 5:
        A0 = e; A1 = 1; A2 = 2;
        n_licker_AnimEvent();
        if (V0 == 0) return;
        GCALL4(FN_EN_SET_ACTION_B, e, 3, 0x11, 2);
        LW_FLAGS = (LW_FLAGS | 2) & 0xFFFFFC7Fu;
        EN_STATE(e) = 1;
        return;
    case 6:
        A0 = e; A1 = 1; A2 = 1;
        n_licker_AnimEvent();
        if (V0 == 0) return;
        EN_ALIVE(e) = 0;
        EN_FLAGS(e) |= 0x4001;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    }
}

/* 80106938 (e): state 2, hit: the action's handlers; at the end of the
 * animation stop moving. */
void n_licker_StateHit(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, LICKER_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    if (EN_PHASE(e) < 0)
        GCALL1(GV(u32, LICKER_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
    u32 p = EN_ANIMSTATE(e);
    if (GV(u16, p + 0x14) == GV(u16, p + 0xE)) {
        EN_VZ(e) = 0;
        EN_VX(e) = 0;
    }
}

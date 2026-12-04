/* The children, Lott and Lily (enemy program ENEMPROG 61, loaded in enemy
 * slot B at 0x80100000): the non-player characters run as enemy records.
 * Identified by how they look in the area scenario that loads it
 * (area21: stage 17 room 0, the two children on the catwalk) and by what
 * the code does: they follow scripted moves by stage and room, keep off
 * the walls, can be hurt (+0x31E) and, in stage 5, follow the player.
 * +0x350 is which one (1, 2; 0 for others).
 *
 * children_Update (0x80105CB8) runs every frame for each one: it picks
 * the work block, runs the state's handler (0x80106528; state 1,
 * children_StateActive, runs both of the action's handlers, 0x80106458
 * and 0x801064C0), takes hits, and in stage 5 follows the player.
 *
 * Each one has a 0x28-byte work block (0x80106560 + slot * 0x28; the
 * current one's address is kept at 0x80106678).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_children_VoiceTimer(void);
void n_children_CrossedWall(void);
void n_children_Offset(void);
void n_children_KeepOffWalls(void);
void n_children_IdlePre(void);
void n_children_IdleStep(void);
void n_children_StateActive(void);
void n_children_Update(void);

#define CH               GV(u32, 0x80106678)
#define CHILDREN_WORK_BASE 0x80106560u
#define CHILDREN_WORK_SIZE 0x28
#define CHILDREN_ACT_PRE  0x80106458u
#define CHILDREN_ACT_STEP 0x801064C0u
#define CHILDREN_STATES   0x80106528u
#define g_childrenLost    0x8010667Cu   /* u16 per child: times left behind */
#define CHILD_ID(e)       GV(s32, (e) + 0x350)   /* 1 Lott, 2 Lily, 0 other */
#define CHILD_FLAGS(e)    GV(u32, (e) + 0x358)
#define FN_SOUND_STOP     0x8001F6A4u   /* (voice) */
#define F_ROT_MATRIX2     0x8002AA68u   /* (rotation, matrix) */
#define F_SET_ROT_MATRIX  0x8002A778u
#define F_SET_TRANS_MATRIX 0x8002A7A8u
#define F_ROT_TRANS       0x8002A958u   /* (short vector, long vector out, flag out) */
#define FN_C_SCRIPT_LIFT  0x80102484u   /* ovl61, not decompiled */
#define FN_C_SCRIPT_ROOM  0x8010238Cu
#define FN_C_SCRIPT_MOVE  0x801006D0u   /* (e, a, b) */
#define FN_C_SCRIPT_END   0x8010219Cu
#define FN_C_WANTS_GO     0x80102B78u
#define FN_C_GO           0x80101B0Cu   /* (e, speed) */
#define FN_C_WANTS_STOP   0x80102C1Cu
#define FN_C_STOP         0x80101AE0u
#define FN_C_HIT          0x80102D90u
#define FN_C_LEFT_BEHIND  0x80102060u
#define FN_C_FOLLOW_A     0x8010093Cu
#define FN_C_FOLLOW_B     0x8010096Cu
#define FN_C_FOLLOW_ME    0x801008B8u
#define FN_PART_UPDATE    0x800339E8u   /* (part, scratch) */
#define FN_EN_DIST_UPD    0x8007F4F4u

void n_children_CatchUp(void);
void n_children_DuckStep(void);
void n_children_Nop1(void);
void n_children_WalkOn(void);
void n_children_Nop2(void);
void n_children_DodgeStep(void);
void n_children_Nop3(void);
void n_children_ChaseStep(void);
void n_children_Nop4(void);
void n_children_HangStep(void);
void n_children_Nop5(void);
void n_children_WaitLeft(void);
void n_children_Nop6(void);
void n_children_StairStep(void);
void n_children_Nop7(void);
void n_children_BoxStep(void);
void n_children_Nop8(void);
void n_children_SetActive(void);
void n_children_ShadowNew(void);
void n_children_HeightAt(void);
void n_children_TrackSync(void);
void n_children_TrackPut(void);
void n_children_FollowA(void);
void n_children_FollowB(void);
void n_children_FindArea(void);
void n_children_DuckB(void);
void n_children_EventFrame(void);
void n_children_ScriptEnd(void);
void n_children_CallLott(void);
void n_children_Reappear(void);
void n_children_ScriptLift(void);
void n_children_CatchUp2(void);

static u32 children_call(void (*f)(void), u32 a0, u32 a1, u32 a2) {
    A0 = a0; A1 = a1; A2 = a2;
    f();
    return V0;
}
static u32 children_call4(void (*f)(void), u32 a0, u32 a1, u32 a2, u32 a3) {
    A0 = a0; A1 = a1; A2 = a2; A3 = a3;
    f();
    return V0;
}

/* Show (1) or hide (0) the model's parts from `from` on (+0x28 of them). */
static void children_ShowParts(u32 e, u32 from, u8 show, u32 poll_pc) {
    for (u32 i = from; (s32)i < (s32)GV(u8, e + 0x28); i++) {
        if (i != from) LOOP_POLL(poll_pc);
        GV(u8, e + i) = show;
    }
}

/* 8010062C (e): the voice playing (+0x36C, -1 none) stops when its timer
 * (+0x370) runs out. */
void n_children_VoiceTimer(void) {
    FRAME(0x20);
    u32 e = A0;
    if (GV(s32, e + 0x36C) == -1) return;
    s32 t = GV(s32, e + 0x370) - 1;
    GV(s32, e + 0x370) = t;
    if (t > 0) return;
    GCALL1(FN_SOUND_STOP, (s32)GV(s16, e + 0x36C));
    GV(s32, e + 0x36C) = -1;
}

static s32 children_Sign(s32 v) {
    if (v == 0) return -1;
    return mips_div(v, v >= 0 ? v : (s32)(0u - (u32)v));
}

/* 80100A84 (from, to): the first wall the path crosses coming from behind
 * it, or -1 (each end's side taken as v / |v|, 0 counting as -1). */
void n_children_CrossedWall(void) {
    FRAME(0x28);
    u32 from = A0, to = A1;
    u32 n = GV(u8, EP_WALLS_N);
    u32 w = GV(u32, EP_WALLS_N + 4);
    for (u32 i = 0; i < n; i++, w += 16) {
        if (i) LOOP_POLL(0x80100C3Cu);
        s32 ax = GV(s32, w), az = GV(s32, w + 4), bx = GV(s32, w + 8), bz = GV(s32, w + 12);
        u32 ez = (u32)bz - (u32)az, ex = (u32)bx - (u32)ax;
        s32 sp_ = (s32)(ez * (MEM_R32(from) - (u32)ax) - ex * (MEM_R32(from + 8) - (u32)az));
        if (sp_ > 0) continue;
        s32 sq = (s32)(ez * (MEM_R32(to) - (u32)ax) - ex * (MEM_R32(to + 8) - (u32)az));
        if ((s32)((u32)children_Sign(sp_) * (u32)children_Sign(sq)) >= 0) continue;
        u32 px = MEM_R32(from), pz = MEM_R32(from + 8), qx = MEM_R32(to), qz = MEM_R32(to + 8);
        u32 mz = qz - pz, mx = qx - px;
        s32 sa = (s32)(mz * ((u32)ax - px) - mx * ((u32)az - pz));
        s32 sb = (s32)(mz * ((u32)bx - px) - mx * ((u32)bz - pz));
        if ((sa > 0 ? 1 : -1) * (sb > 0 ? 1 : -1) < 0) { V0 = i; return; }
    }
    V0 = (u32)-1;
}

/* 80100D30 (rot, out, dist): the point dist ahead along rot (the GTE's
 * rotation and translation from template 0x80065B90), rounded to 1/32
 * (out = round(v / 32)). */
void n_children_Offset(void) {
    FRAME(0x50);
    u32 rot = A0, out = A1;
    u32 m = sp + 0x10, v = sp + 0x30;
    for (u32 k = 0; k < 0x20; k += 4) GS(u32, m + k) = GV(u32, 0x80065B90 + k);
    GS(u16, v + 0) = 0;
    GS(u16, v + 2) = 0;
    GS(u16, v + 4) = (u16)(A2 << 5);
    gcall(F_ROT_MATRIX2, rot, m, 0, 0);
    gcall(F_SET_ROT_MATRIX, m, 0, 0, 0);
    gcall(F_SET_TRANS_MATRIX, m, 0, 0, 0);
    gcall(F_ROT_TRANS, v, out, sp + 0x38, 0);
    for (u32 k = 0; k < 3; k++) GS(u16, v + k * 2) = (u16)(((s32)MEM_R32(out + k * 4) >> 4) & 1);
    MEM_W32(out + 0, (u32)((s32)MEM_R32(out + 0) >> 5));
    MEM_W32(out + 8, (u32)((s32)MEM_R32(out + 8) >> 5));
    MEM_W32(out + 4, (u32)((s32)MEM_R32(out + 4) >> 5));
    for (u32 k = 0; k < 3; k++) MEM_W32(out + k * 4, MEM_R32(out + k * 4) + (u32)(s32)GS(s16, v + k * 2));
}

/* 80100E78 (e): keep off the walls: look 600 out diagonally all four
 * ways and step away (100 back along its facing) from each wall there. */
void n_children_KeepOffWalls(void) {
    FRAME(0x38);
    u32 e = A0;
    s16 yaw = EN_YAW(e);
    GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) + 0x200) & 0xFFF;
    u32 v = sp + 0x10;
    for (int i = 0; i < 4; i++) {
        if (i) LOOP_POLL(0x80100F44u);
        children_call(n_children_Offset, EN_ROT(e), v, (u32)-0x258);
        MEM_W32(v + 0, MEM_R32(v + 0) + GV(u32, e + 0x1B8));
        MEM_W32(v + 8, MEM_R32(v + 8) + GV(u32, e + 0x1C0));
        if ((s32)children_call(n_children_CrossedWall, EN_POS(e), v, 0) != -1) {
            gcall(F_ROT_STEP, EN_ROT(e), v, 100, 0);
            EN_VX(e) += (s32)MEM_R32(v + 0);
            EN_VZ(e) += (s32)MEM_R32(v + 8);
        }
        GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) + 0x400) & 0xFFF;
    }
    GV(s16, e + 0x1C6) = yaw;
}

/* 80103268 (e): action 0 every frame: the scripted moves by stage and
 * room (hidden in stage 17 room 0 until event 0x74; the lift in stage 2
 * room 16; stage 10 room 3; stage 17 below -3000 until event 0xAC; the
 * end of stage 5), else go or stop when asked; in stage 5 shown and
 * following. Counting it as killed (to update the area's tally) is undone
 * for 0x80063450. */
void n_children_IdlePre(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 keep = GV(u32, 0x80063450);
    GCALL2(FN_EN_KILLED, e, (s32)EN_ROOMID(e));
    s32 stage = GV(s32, 0x800A866C);
    GV(u32, 0x80063450) = keep;
    if (stage == 0x11 && GV(s32, 0x800B3F08) == 0) {
        if (GCALL2(FN_FLAG_TEST, ep_eventFlags, 0x74) == 0) {
            if (CHILD_FLAGS(e) & 0x1000) return;
            EN_FLAGS(e) |= 0x8002;
            children_ShowParts(e, 0, 0, 0x80103314u);
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
            GV(u16, CH + 0x10) = GV(u16, e + 0x31E);
            EN_HP(e) = -1;
            CHILD_FLAGS(e) |= 0x1000;
            return;
        }
        if (CHILD_FLAGS(e) & 0x1000) {
            EN_FLAGS(e) = EN_FLAGS(e) & 0xFFFF7FFFu & ~2u;
            children_ShowParts(e, 0, 1, 0x801033A4u);
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
            GV(u16, e + 0x31E) = GV(u16, CH + 0x10);
            CHILD_FLAGS(e) &= ~0x1000u;
        }
    }
    stage = GV(s32, 0x800A866C);
    s32 room = GV(s32, 0x800B3F08);
    if (stage == 2 && room == 0x10) {
        if (GCALL2(FN_FLAG_TEST, ep_eventFlags, 0x72) == 0) return;
        if (ep_grabLock != 0) return;
        GCALL1(FN_C_SCRIPT_LIFT, e);
        return;
    }
    if (stage == 0xA && room == 3 && EN_X(e) >= -0x289 && EN_X(e) < 0x1964 &&
        EN_Z(e) >= 0x547 && EN_Z(e) < 0x11F8) {
        GCALL1(FN_C_SCRIPT_ROOM, e);
        return;
    }
    if (stage == 0x11 && EN_Y(e) < -0xBB8) {
        if (GCALL2(FN_FLAG_TEST, ep_eventFlags, 0xAC) != 0) return;
        u32 w = CH;
        CHILD_ID(e) = 2;
        GV(s32, w + 0x18) = EN_X(e);
        GV(s32, w + 0x1C) = EN_Z(e);
        EN_ACTION(e) = 0x15;
        GCALL3(FN_C_SCRIPT_MOVE, e, 2, 0x10);
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
        return;
    }
    if (GV(s32, 0x800A866C) == 5 && 0x14C07 < EN_Z(e)) {
        GCALL1(FN_C_SCRIPT_END, e);
        return;
    }
    if (GCALL1(FN_C_WANTS_GO, e) != 0) GCALL2(FN_C_GO, e, 0x10);
    else if (GCALL1(FN_C_WANTS_STOP, e) != 0) GCALL1(FN_C_STOP, e);
    if (GV(s32, 0x800A866C) != 5) return;
    GV(u32, e + 0x8B0) = 0;
    CHILD_FLAGS(e) &= ~0x200u;
    children_ShowParts(e, 1, 1, 0x801035E4u);
    GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
    GCALL1(FN_EN_DIST_UPD, e);
    GV(u32, e + 0x8A8) = 0;
    GV(u32, e + 0x8A4) = 0;
    GV(u32, e + 0x8A0) = 0;
}

/* 80103620: action 0's second handler, nothing. */
void n_children_IdleStep(void) {
}

/* 80105920 (e): state 1: both of the action's handlers, unless event
 * 0xAC is set. */
void n_children_StateActive(void) {
    FRAME(0x18);
    u32 e = A0;
    if (GCALL2(FN_FLAG_TEST, ep_eventFlags, 0xAC) != 0) return;
    GCALL1(GV(u32, CHILDREN_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    GCALL1(GV(u32, CHILDREN_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 80105CB8 (e): a child's frame (see the top of the file): the hurt
 * timer (work +4, up to 60), the state's handler, hits (+0x358 | 4 when
 * hit again within 60 frames), in stage 5 left behind (9000 away: counted
 * per child and handled) or following, the turn easing (+0x368), the
 * voice, keeping off the walls (other NPCs, every other frame) and
 * Lott's parts. */
void n_children_Update(void) {
    FRAME(0x40);
    u32 e = A0;
    u32 w = CHILDREN_WORK_BASE + (u32)EN_SLOT(e) * CHILDREN_WORK_SIZE;
    s16 t = GV(s16, w + 4);
    CH = w;
    if (t < 0x3C) GV(u16, w + 4) = (u16)(t + 1);
    GCALL1(GV(u32, CHILDREN_STATES + (u32)((s32)EN_STATE(e) << 2)), e);
    u32 fl = EN_FLAGS(e);
    if (fl & EF_SHOT) {
        EN_FLAGS(e) = fl & ~0x10u;
        GCALL1(FN_C_HIT, e);
        GCALL1(FN_EN_HIT_POST, e);
        if (GV(s16, CH + 4) < 0x3C) CHILD_FLAGS(e) |= 4;
        GV(u16, CH + 4) = 0;
    }
    if (GV(s32, 0x800A866C) == 5 && (u32)EN_DIST(e) >= 0x2135 && EN_ACTION(e) != 0x11 && EN_HP(e) > 0) {
        EN_HP(e) = -1;
        if (CHILD_ID(e) == 1) GV(u16, g_childrenLost + 2) += 1;
        else GV(u16, g_childrenLost) += 1;
        GCALL1(FN_C_LEFT_BEHIND, e);
    }
    if (CHILD_ID(e) != 1 && EN_ACTION(e) != 0x11) {
        if (GV(s32, 0x800A866C) == 5) {
            GCALL1(FN_C_FOLLOW_A, e);
            GCALL1(FN_C_FOLLOW_B, e);
            CHILD_FLAGS(e) |= 0x200;
        }
    } else if (GV(s32, 0x800A866C) == 5 && EN_HP(e) > 0) {
        GCALL1(FN_C_FOLLOW_ME, e);
    }
    s32 turn = GV(s32, e + 0x368);
    if (turn != 0) GV(s32, e + 0x368) = turn > 0 ? turn - 0x20 : turn + 0x20;
    A0 = e;
    n_children_VoiceTimer();
    if (CHILD_ID(e) == 0 && EN_ACTION(e) != 0x18 && ((GV(u32, 0x800C3A90) ^ EN_SLOT(e)) & 1)) {
        A0 = e;
        n_children_KeepOffWalls();
    }
    if (CHILD_ID(e) == 1 && EN_HP(e) > 0) {
        u32 p = e + 0x2C;
        for (u32 i = 0; (s32)i < (s32)GV(u8, e + 0x28); i++, p += 8) {
            if (i) LOOP_POLL(0x80105F80u);
            if (GV(u32, p + 4) == 0) continue;
            if (GV(u32, p) == 0) continue;
            gcall(FN_PART_UPDATE, GV(u32, p), sp + 0x10, 0, 0);
        }
    }
}

/* ---- the rest of ENEMPROG 61 the later-area scenarios reach (the
 * freezer, restaurant, library, prison ...: Lott and Lily as they follow,
 * hide, call out and get hurt) ---- */

void n_children_SpawnMark(void);
void n_children_PuffAnim(void);
void n_children_SpawnPuff(void);
void n_children_PlayVoice(void);
void n_children_VoiceStop(void);
void n_children_StartAnim(void);
void n_children_AnimEvent(void);
void n_children_WallAhead(void);
void n_children_PlayerInCone(void);
void n_children_NotFacing(void);
void n_children_TurnTo(void);
void n_children_WallDistance(void);
void n_children_SideOfPlayer(void);
void n_children_PlayerSide(void);
void n_children_SteerAroundWall(void);
void n_children_WallToPlayer(void);
void n_children_SetAnimDir(void);
void n_children_ZoneCheck(void);
void n_children_JointHook(void);
void n_children_HoldPlayer(void);
void n_children_StartWalk(void);
void n_children_StartSidestep(void);
void n_children_StartCall(void);
void n_children_StartVanish(void);
void n_children_LeftBehind(void);
void n_children_PickMove(void);
void n_children_OnHit(void);
void n_children_WalkPre(void);
void n_children_WalkStep(void);
void n_children_Act3Pre(void);
void n_children_Act3Step(void);
void n_children_SidestepPre(void);
void n_children_SidestepStep(void);
void n_children_Act5Step(void);
void n_children_Act5Pre(void);
void n_children_CallPre(void);
void n_children_CallStep(void);
void n_children_Act8Pre(void);
void n_children_Act8Step(void);
void n_children_Act12Pre(void);
void n_children_Act12Step(void);
void n_children_VanishPre(void);
void n_children_VanishStep(void);
void n_children_ReturnPre(void);
void n_children_ReturnStep(void);
void n_children_StateHit(void);
void n_children_StateDying(void);
void n_children_WantsGo(void);
void n_children_Act11Pre(void);
void n_children_Act11Step(void);
void n_children_State4(void);
void n_children_InBox(void);
void n_children_Reset(void);
void n_children_Stop(void);
void n_children_StartTurnL(void);
void n_children_StartTurnR(void);
void n_children_StartTurn(void);
void n_children_Hug(void);
void n_children_CallOther(void);
void n_children_ScriptRoom(void);
void n_children_GetUp(void);
void n_children_WantsStop(void);
void n_children_WanderPre(void);
void n_children_WanderStep(void);
void n_children_TurnPre(void);
void n_children_Act6Step(void);
void n_children_HurtPre(void);
void n_children_Act9Step(void);
void n_children_WaitPre(void);
void n_children_Act22Step(void);
void n_children_Init(void);

#define g_effectCur       GV(u32, 0x800C39A8)   /* the effect record being set up / updated */
#define EFFECTS           0x800C09D8u           /* 0x44-byte effect records */
#define EFFECT_SIZE       0x44
#define F_EFFECT_ALLOC    0x80092E3Cu   /* (): a free record's index, or -1 */
#define F_EFFECT_INIT     0x800945B4u   /* (record, template) */
#define F_START_ANIM_A    0x800947D4u   /* (animation) */
#define F_ANIM_ONCE_A     0x8009414Cu   /* the effect's per-frame step */
#define F_GS_GET_LS       0x800339E8u   /* (coord, ls) */
#define F_SOUND_MOVE      0x8001F200u   /* (voice, sound, pan l, pan r, [frames]) */
#define F_PAD_HELD        0x80019268u   /* (mask): zero when that channel is free */
#define FN_EN_DIST        0x8007F4E8u   /* (e): distance to the player */
#define F_PAN_FOR         0x800122C4u   /* (0, volume, &pan[2]) */
#define F_SOUND_NOTE       0x80080670u   /* (bank, sound, l, r, [voice]) */
#define F_ISQRT           0x8002A3D8u   /* (n): integer square root */
#define FN_EN_CUE         0x80080718u   /* (e, k): the type's sound k */
#define FN_EN_ANIM_SOUND  0x8008127Cu   /* (e, bank, sound) */
#define FN_C_IN_BOX       0x80101850u   /* (e, x0, x1, z0, [z1, h]): children_InBox */
#define FN_C_HUG          0x80101EBCu
#define FN_C_EVENT_FRAME  0x801020F4u
#define FN_C_LIE_DOWN     0x80102300u
#define FN_C_GETUP        0x80102648u
#define FN_C_DUCK_A       0x80101F38u
#define FN_C_DUCK_B       0x80101EFCu
#define FN_C_CALL_LOTT    0x801022A4u
#define FN_C_CALL_OTHER   0x801022C0u
#define FN_C_REAPPEAR     0x801023A0u
#define FN_C_CATCH_UP     0x80102904u
#define FN_C_CATCH_UP2    0x8010267Cu
#define FN_C_CAN_RETURN   0x80101168u
#define HIT_REACTIONS     0x80106440u   /* 3 x s16 per reaction: action, anim facing, anim not */
#define REACT_ODDS_LOW    0x80106428u   /* s16 odds per reaction (light, medium, heavy damage) */
#define REACT_ODDS_MID    0x80106430u
#define REACT_ODDS_HIGH   0x80106438u
#define g_childrenBack    0x8010667Cu   /* s16 x 2: children still to come back */
#define PLAYER_PREV_X     GV(s32, 0x800A8650)
#define PLAYER_PREV_Z     GV(s32, 0x800A8658)
#define CHILD_TURN(e)     GV(s32, (e) + 0x35C)
#define CHILD_COUNT(e)    GV(s32, (e) + 0x360)
#define CHILD_STEP(e)     GV(s32, (e) + 0x364)

static u32 children_frame_odd(u32 e) { return (EN_SLOT(e) ^ GV(u32, 0x800C3A90)) & 1; }
static s32 children_rand(void) { return (s32)en_rand(); }

/* 80100074 (e): a mark over the child's head (effect template 0x800A704C,
 * animation 0x800A70E4): at the point (-0x80, 0x4E0, -0x20) of its body
 * part's coordinates (+0x16C +0x2D0), or for Lott 1500 above its
 * position; 50 to the right in stage 5. */
void n_children_SpawnMark(void) {
    FRAME(0x90);
    u32 e = A0;
    u32 i = gcall(F_EFFECT_ALLOC, e, A1, A2, A3);
    if ((s16)i == -1) return;
    u32 r = EFFECTS + (u32)(s16)i * EFFECT_SIZE;
    g_effectCur = r;
    GV(u16, r + 0x1C) |= 0x41C;
    GCALL2(F_EFFECT_INIT, r, 0x800A704C);
    r = g_effectCur;
    GV(u16, r + 0xE) += 2;
    if (CHILD_ID(e) != 1) {
        GS(s32, sp + 0x28) = -0x80;
        GS(s32, sp + 0x2C) = 0x4E0;
        GS(s32, sp + 0x30) = -0x20;
        GS(u16, sp + 0x58) = 0;
        GS(u16, sp + 0x56) = 0;
        GS(u16, sp + 0x54) = 0;
        GS(u32, sp + 0x10) = 0;
        GS(u32, sp + 0x5C) = GV(u32, e + 0x16C) + 0x2D0;
        gcall(F_GS_GET_LS, sp + 0x10, sp + 0x60, 0, 0);
        s32 x = GS(s32, sp + 0x48) / 4;
        u32 m = g_effectCur;
        GV(u16, m + 0x10) = (u16)x;
        if (GV(s32, 0x800A866C) == 5) GV(u16, m + 0x10) = (u16)(x + 0x32);
        m = g_effectCur;
        GV(u16, m + 0x12) = GS(u16, sp + 0x4C);
        GV(u16, m + 0x18) = (u16)(GS(s32, sp + 0x50) / 16);
    } else {
        GV(u16, r + 0x10) = (u16)(EN_X(e) / 4);
        GV(u16, r + 0x12) = (u16)(GV(u16, e + 0x19C) - 0x5DC);
        GV(u16, r + 0x18) = (u16)(EN_Z(e) / 16);
    }
    GV(u16, g_effectCur + 0x34) = 0x80;
    GCALL1(F_START_ANIM_A, 0x800A70E4);
    GV(u32, g_effectCur + 0x3C) = F_ANIM_ONCE_A;
}

/* 80100224: a puff's frame: its animation, and unless held (+0x1C bit 0)
 * it moves by its speed (+0x28, gaining +0x30 a frame: y +0x12) and grows
 * (+0x34 by +0x2C). */
void n_children_PuffAnim(void) {
    FRAME(0x18);
    gcall(F_ANIM_ONCE_A, A0, A1, A2, A3);
    u32 r = g_effectCur;
    if (GV(u16, r + 0x1C) & 1) { V0 = 1; return; }
    u32 y = (u32)(s32)GV(s16, r + 0x12);
    u32 v = (u32)GV(u16, r + 0x28) + GV(u16, r + 0x30);
    u32 d = y - (u32)(s32)GV(s16, r + 0x28);
    u32 s = (u32)GV(u16, r + 0x34) + GV(u16, r + 0x2C);
    GV(u16, r + 0x28) = (u16)v;
    GV(u16, r + 0x12) = (u16)(v + d);
    GV(u16, r + 0x34) = (u16)s;
    V0 = v + d;
}

/* 80100298 (e): a puff (effect template 0x800A6FAC, animation 0x800A7BE0)
 * at one of the body parts 1-11 at random, with a random size (32-63),
 * rising speed (-50..-89) and growth (16-31). */
void n_children_SpawnPuff(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 i = gcall(F_EFFECT_ALLOC, e, A1, A2, A3);
    if ((s16)i == -1) return;
    u32 r = EFFECTS + (u32)(s16)i * EFFECT_SIZE;
    g_effectCur = r;
    GV(u16, r + 0x1C) |= 0x41C;
    GCALL2(F_EFFECT_INIT, r, 0x800A6FAC);
    s32 v = children_rand();
    u32 off = (u32)((v >> 4) % 11 + 1) * 0x50;
    u32 m = g_effectCur;
    GV(u16, m + 0x10) = (u16)(GV(s32, GV(u32, e + 0x16C) + off + 0x38) / 4);
    GV(u16, m + 0x12) = GV(u16, e + 0x19C);
    GV(u16, m + 0x18) = (u16)(GV(s32, GV(u32, e + 0x16C) + off + 0x40) / 16);
    v = children_rand();
    GV(u16, g_effectCur + 0x34) = (u16)(v % 32 + 0x20);
    v = children_rand();
    GV(u16, g_effectCur + 0x30) = (u16)(0 - (v % 40 + 0x32));
    v = children_rand();
    GV(u16, g_effectCur + 0x2C) = (u16)(v % 16 + 0x10);
    GCALL1(F_START_ANIM_A, 0x800A7BE0);
    GV(u32, g_effectCur + 0x3C) = 0x80100224u;
}

/* 80100460 (sound, frames, e): say sound (bank by the type, +0x84E): the
 * voice still playing (+0x36C) moves on to it; on voice channel 0x10 or
 * 0x11 (none free: no voice), panned and quieter with distance past 1000.
 * The voice stops after `frames` (+0x370). */
void n_children_PlayVoice(void) {
    FRAME(0x38);
    u32 snd = A0, frames = A1, e = A2;
    u32 bank = (u32)((s32)GV(s16, e + 0x84E) * 2 + 3);
    if (GV(s32, e + 0x36C) != -1) {
        GS(u32, sp + 0x10) = 0x3C;
        gcall(F_SOUND_MOVE, (u32)(s32)GV(s16, e + 0x36C), (u32)(s32)GV(s16, 0x800637C0 + bank * 12 + 8),
              GV(u8, e + 0x374) >> 4, GV(u16, e + 0x374) & 0xF);
    }
    u32 ch;
    if (GCALL1(F_PAD_HELD, 0x10000) == 0) ch = 0x10;
    else if (GCALL1(F_PAD_HELD, 0x20000) == 0) ch = 0x11;
    else { GV(s32, e + 0x36C) = -1; return; }
    if ((s32)GCALL1(FN_EN_DIST, e) >= 0x3E9) {
        s32 d = (s32)GCALL1(FN_EN_DIST, e) - 0x3E8;
        u32 q = (u32)mips_div(d, GV(s32, 0x80062E08));
        if ((s16)q >= 0xFF) q = 0xFF;
        gcall(F_PAN_FOR, 0, (u32)(s32)(s16)(0xFF - q), sp + 0x18, 0);
        GV(s32, e + 0x36C) = (s32)ch;
        s32 l = GS(s16, sp + 0x18) / 64, rr = GS(s16, sp + 0x1A) / 64;
        GS(u32, sp + 0x10) = ch;
        gcall(F_SOUND_NOTE, bank, snd, (u32)l, (u32)rr);
    } else {
        GV(s32, e + 0x36C) = (s32)ch;
        s32 vol = (s32)GV(s16, 0x80062DB6) * 127 / 100;
        GS(u32, sp + 0x10) = ch;
        gcall(F_SOUND_NOTE, bank, snd, (u32)vol, (u32)vol);
    }
    GV(u32, e + 0x370) = frames;
    GV(u32, e + 0x374) = snd;
}

/* 80100688 (e): stop the voice playing (+0x36C, -1 none). */
void n_children_VoiceStop(void) {
    FRAME(0x20);
    u32 e = A0;
    if (GV(s32, e + 0x36C) == -1) return;
    GCALL1(FN_SOUND_STOP, (s32)GV(s16, e + 0x36C));
    GV(s32, e + 0x36C) = -1;
}

/* 801006D0 (e, anim, blend): queue animation anim (+0x860, +0x85C = 1)
 * with blend frames (+0x8B0); clear +0x320 bits 2, 3 and 15. Returns 1. */
void n_children_StartAnim(void) {
    u32 e = A0;
    EN_ALIVE(e) = 1;
    GV(u16, e + 0x860) = (u16)A1;
    GV(u16, e + 0x85C) = 1;
    GV(u32, e + 0x8B0) = A2;
    EN_FLAGS(e) &= 0xFFFF7FF3u;
    V0 = 1;
}

/* 80100700 (e, part, k): the event bit of animated part `part`, k frames
 * ahead. */
void n_children_AnimEvent(void) {
    V0 = en_anim_event(A0, A1, A2);
}

/* 80100C54 (e, k): the wall (children_CrossedWall) within k x 1000 ahead,
 * or -1. */
void n_children_WallAhead(void) {
    FRAME(0x30);
    V0 = en_wall_ahead(sp + 0x10, A0, A1, 0x80100A84u);
}

/* 80100FF4 (e, mode): is the player inside the child's view cone? Mode 0
 * yaw -0x71..+0x71, 1 the wide one (-0x3F9..+0x3F9), 2 -0x22..+0x22,
 * 3 -0x153..+0x153 (the second end taken from the first). */
void n_children_PlayerInCone(void) {
    FRAME(0x48);
    u32 e = A0, mode = A1;
    u32 rot = sp + 0x30, l = sp + 0x20, r = sp + 0x10;
    GS(u16, rot + 4) = 0;
    GS(u16, rot + 0) = 0;
    u16 yaw = GV(u16, e + 0x1C6);
    u16 a;
    if (mode == 0) a = yaw + 0x71;
    else if (mode == 1) a = yaw + 0x3F9;
    else if (mode == 2) a = yaw + 0x22;
    else a = yaw + 0x153;
    GS(u16, rot + 2) = a;
    gcall(F_ROT_STEP, rot, l, 100, 0);
    MEM_W32(l, MEM_R32(l) + (u32)EN_X(e));
    MEM_W32(l + 8, MEM_R32(l + 8) + (u32)EN_Z(e));
    u16 b = GS(u16, rot + 2);
    if (mode == 0) b -= 0xE2;
    else if (mode == 1) b -= 0x7F2;
    else if (mode == 2) b -= 0x44;
    else b -= 0x2A6;
    GS(u16, rot + 2) = b;
    gcall(F_ROT_STEP, rot, r, 100, 0);
    MEM_W32(r, MEM_R32(r) + (u32)EN_X(e));
    MEM_W32(r + 8, MEM_R32(r + 8) + (u32)EN_Z(e));
    if ((s32)gcall(FN_LINE_SIDE, EN_POS(e), l, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z) <= 0) { V0 = 0; return; }
    V0 = (s32)gcall(FN_LINE_SIDE, EN_POS(e), r, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z) >= 0 ? 0 : 1;
}

/* 80101294 (e): 1 unless the child and the player face each other. */
void n_children_NotFacing(void) {
    V0 = en_not_facing(A0, 0x47D, 0x707);
}

/* 801012C8 (e, dist, step, angle, [mode]): turn towards the player (dist
 * 0) or the point dist x 1000 from them at their yaw + angle: by step,
 * and on a frame of its own parity (the slot against the frame counter)
 * once more by step while the target stays on the same side, each turn
 * halving the result. Mode 0 doesn't turn when the player is already in
 * the narrow cone facing it. Returns the turn left (0: none). */
void n_children_TurnTo(void) {
    FRAME(0x58);
    u32 e = A0, dist = A1, step = A2, ang = A3;
    u32 mode = GS(u32, sp + 0x68);
    u32 t = sp + 0x18;
    if (dist == 0) {
        GS(u32, t + 0) = GV(u32, PLAYER_POS_ADDR);
        GS(u32, t + 4) = GV(u32, PLAYER_POS_ADDR + 4);
        GS(u32, t + 8) = GV(u32, PLAYER_POS_ADDR + 8);
    } else {
        u32 rot = sp + 0x10;
        GS(u16, rot + 0) = GV(u16, g_player + 0x44);
        GS(u16, rot + 2) = (u16)((GV(u16, g_player + 0x46) + ang) & 0xFFF);
        GS(u16, rot + 4) = GV(u16, g_player + 0x48);
        gcall(F_ROT_STEP, rot, t, (u32)-100, 0);
        u32 x = GS(u32, t + 0) * 10 * dist, z = GS(u32, t + 8) * 10 * dist;
        GS(u32, t + 0) = x + GV(u32, PLAYER_POS_ADDR);
        GS(u32, t + 8) = z + GV(u32, PLAYER_POS_ADDR + 8);
    }
    if (mode == 0 && GCALL2(0x80100FF4u, e, 2) != 0 && GCALL1(0x80101294u, e) == 0) { V0 = 0; return; }
    u32 v = sp + 0x28;
    gcall(F_ROT_STEP, EN_ROT(e), v, (u32)-100, 0);
    GS(u32, v + 0) += (u32)EN_X(e);
    GS(u32, v + 8) += (u32)EN_Z(e);
    u16 yaw0 = GV(u16, e + 0x1C6);
    u32 n = children_frame_odd(e);
    s32 side = (s32)gcall(FN_LINE_SIDE, EN_POS(e), v, GS(u32, t + 0), GS(u32, t + 8));
    int pos = side >= 0;
    u32 turn = pos ? step : 0u - step;
    for (;;) {
        if (pos) GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + step) & 0xFFF);
        else GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) - step) & 0xFFF);
        gcall(F_ROT_STEP, EN_ROT(e), v, (u32)-100, 0);
        GS(u32, v + 0) += (u32)EN_X(e);
        GS(u32, v + 8) += (u32)EN_Z(e);
        side = (s32)gcall(FN_LINE_SIDE, EN_POS(e), v, GS(u32, t + 0), GS(u32, t + 8));
        if (pos ? side >= 0 : side < 0) break;
        s32 h = (s16)turn;
        turn = (u32)((h + (h < 0)) >> 1);
        n -= 1;
        if ((s16)n < 0) break;
        LOOP_POLL(pos ? 0x801014C8u : 0x8010155Cu);
    }
    GV(u16, e + 0x1C6) = (u16)((yaw0 + turn) & 0xFFF);
    V0 = (u32)(s32)(s16)turn;
}

/* 801015A0 (e, wall): the distance from the child to wall segment `wall`. */
void n_children_WallDistance(void) {
    FRAME(0x38);
    u32 w = GV(u32, EP_WALLS_N + 4) + A1 * 16;
    GS(u32, sp + 0x10) = GV(u32, w + 0);
    GS(u32, sp + 0x18) = GV(u32, w + 4);
    GS(u32, sp + 0x20) = GV(u32, w + 8);
    GS(u32, sp + 0x28) = GV(u32, w + 12);
    V0 = gcall(FN_LINE_DIST, sp + 0x10, sp + 0x20, EN_POS(A0), 0);
}

/* 801015FC (e): which side of the player's facing the child is on (the
 * line's side test against the direction alone). */
void n_children_SideOfPlayer(void) {
    FRAME(0x30);
    u32 e = A0;
    gcall(F_ROT_STEP, PLAYER_ROT_ADDR, sp + 0x10, (u32)-100, 0);
    V0 = gcall(FN_LINE_SIDE, PLAYER_POS_ADDR, sp + 0x10, (u32)EN_X(e), (u32)EN_Z(e));
}

/* 80101650 (e): which side of the child's facing the player is on. */
void n_children_PlayerSide(void) {
    FRAME(0x28);
    u32 e = A0;
    gcall(F_ROT_STEP, EN_ROT(e), sp + 0x10, (u32)-100, 0);
    V0 = gcall(FN_LINE_SIDE, EN_POS(e), sp + 0x10, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z);
}

/* 8010169C (e, turn, k, wall): steer round the wall ahead: away from the
 * side with a wall k x 1000 out (left at yaw + 0x400, right at - 0x400);
 * with walls both sides or neither, and the wall ahead nearer than 1000,
 * towards the player when within 3000, else either way at random. */
void n_children_SteerAroundWall(void) {
    FRAME(0x28);
    u32 e = A0, turn = A1, k = A2, wall = A3;
    u16 yaw = GV(u16, e + 0x1C6);
    GV(u16, e + 0x1C6) = (yaw + 0x400) & 0xFFF;
    s32 l = (s32)GCALL2(0x80100C54u, e, k);
    GV(u16, e + 0x1C6) = (yaw - 0x400) & 0xFFF;
    s32 r = (s32)GCALL2(0x80100C54u, e, k);
    GV(u16, e + 0x1C6) = yaw;
    u32 to;
    if (l == -1 && r != -1) to = yaw + turn;
    else if (l != -1 && r == -1) to = yaw - turn;
    else {
        if ((s32)GCALL2(0x801015A0u, e, wall) >= 0x3E9) return;
        if ((u32)EN_DIST(e) < 0xBB8) {
            if ((s32)GCALL1(0x80101650u, e) > 0) { LOOP_POLL(0x80101760u); to = yaw - turn; }
            else { LOOP_POLL(0x80101768u); to = yaw + turn; }
        } else {
            if (children_rand() % 100 < 0x32) { LOOP_POLL(0x801017B0u); to = yaw - turn; }
            else { LOOP_POLL(0x801017B8u); to = yaw + turn; }
        }
    }
    GV(u16, e + 0x1C6) = (u16)(to & 0xFFF);
}

/* 801017E0 (e): is there a wall between the child and the player? */
void n_children_WallToPlayer(void) {
    FRAME(0x18);
    V0 = (s32)GCALL2(0x80100A84u, EN_POS(A0), PLAYER_POS_ADDR) != -1;
}

/* 8010180C (e, dir): every animated part plays in direction dir (+0xD)
 * from its start (+0x10 = 0). */
void n_children_SetAnimDir(void) {
    u32 e = A0;
    s32 n = GV(s32, e + 0x1D0);
    for (s32 i = 0; i < n; i++) {
        if (i) LOOP_POLL(0x80101840u);
        u32 p = GV(u32, e + 0x1D4 + (u32)i * 4);
        GV(u8, p + 0xD) = (u8)A1;
        GV(u16, GV(u32, e + 0x1D4 + (u32)i * 4) + 0x10) = 0;
    }
}

/* 80101980 (e): +0x320 bit 1 (out of play) for Lily while within 2000 in
 * x of the player's last position, and for child 3 while in its box. */
void n_children_ZoneCheck(void) {
    FRAME(0x20);
    u32 e = A0;
    s32 id = CHILD_ID(e);
    u32 in;
    if (id == 2) in = (u32)(EN_X(e) - PLAYER_PREV_X) + 0x7CF < 0xF9F;
    else if (id == 3) {
        GS(u32, sp + 0x10) = 0x1004;
        GS(u32, sp + 0x14) = 0x992;
        in = GCALL4(FN_C_IN_BOX, e, 0, 0x17D4, 0x8FC) != 0;
    } else return;
    if (in) EN_FLAGS(e) |= 2;
    else EN_FLAGS(e) &= ~2u;
}

/* 80101A2C (joint, n): the joint hook: joints 1-20 turn by the child's
 * turn easing (+0x368 of the enemy being updated). Returns 0. */
void n_children_JointHook(void) {
    if ((A1 - 1) / 20 == 0)
        GV(u16, A0 + 0x48) += GV(u16, ep_enemyCur + 0x368);
    V0 = 0;
}

/* 80101A6C (e, k): in event mode 1 with no grab running, take hold of
 * the player (k) and start the grab. */
void n_children_HoldPlayer(void) {
    FRAME(0x18);
    u32 e = A0;
    if (D_800BB19C != 1 || ep_grabLock2 != 0) return;
    GCALL3(FN_EN_GRAB_PLAYER, e, A1, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 80101B0C (e, blend): walk (action 2, animation 2) on a random bend
 * (+0x35C: -682..+681). */
void n_children_StartWalk(void) {
    FRAME(0x18);
    u32 e = A0;
    EN_ACTION(e) = 2;
    GCALL3(0x801006D0u, e, 2, A1);
    CHILD_FLAGS(e) &= ~1u;
    s32 r = children_rand() % 120;
    CHILD_TURN(e) = (s32)((u32)r << 12) / 360 - 0x2AA;
}

/* 80101BB0 (e): side step (action 4) away from the player's line of
 * sight (+0x35C = +-600). */
void n_children_StartSidestep(void) {
    FRAME(0x18);
    u32 e = A0;
    EN_ACTION(e) = 4;
    CHILD_TURN(e) = (s32)GCALL1(0x801015FCu, e) >= 0 ? 0x258 : -0x258;
    GCALL3(0x801006D0u, e, 2, 0x10);
    CHILD_COUNT(e) = 0;
    CHILD_FLAGS(e) &= ~4u;
}

/* 80101E58 (e): call out (action 7, animation 3, sound 4; the work
 * block's timer 6). */
void n_children_StartCall(void) {
    FRAME(0x18);
    u32 e = A0;
    EN_ACTION(e) = 7;
    GCALL3(0x801006D0u, e, 3, 0x10);
    CHILD_STEP(e) = 0;
    CHILD_FLAGS(e) &= ~6u;
    GCALL2(FN_EN_CUE, e, 4);
    GV(u16, CH + 0) = 6;
}

/* 80101FEC (e): vanish (action 15: out of play, blinking out; sound
 * 0xC); the other children's animation stops. */
void n_children_StartVanish(void) {
    FRAME(0x18);
    u32 e = A0;
    if (CHILD_ID(e) != 1) GCALL2(0x8010180Cu, e, 0);
    EN_ACTION(e) = 0xF;
    EN_FLAGS(e) |= 6;
    EN_FLAGS(e) |= 0x8000;
    GCALL2(FN_EN_CUE, e, 0xC);
    CHILD_STEP(e) = 0;
    EN_NHITS(e) = -1;
    GCALL1(0x80100688u, e);
}

/* 80102060 (e): left behind (action 0x11, state 2): hidden; Lott's mark
 * (work +0xE) goes. Returns 1. */
void n_children_LeftBehind(void) {
    u32 e = A0;
    for (u32 i = 0; (s32)i < (s32)GV(u8, e + 0x28); i++) {
        if (i) LOOP_POLL(0x80102084u);
        GV(u8, e + i) = 0;
    }
    EN_ACTION(e) = 0x11;
    EN_STATE(e) = 2;
    s32 id = CHILD_ID(e);
    if (id == 1) {
        u32 w = CH;
        s32 n = GV(s16, w + 0xE);
        if (n > 0) {
            GV(u16, EFFECTS + (u32)n * EFFECT_SIZE + 0x1C) = (u16)id;
            GV(u16, w + 0xE) = 0xFFFF;
        }
    }
    GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
    V0 = 1;
}

/* 80102C40 (e): seeing the player (no wall between, inside the narrow
 * cone; past 0x898 only once, +0x358 bit 0), pick a move: 10% scared
 * (half of those: 0x80101DDC), 40% action 3, the rest half scared. Returns
 * 1 when one was picked. */
void n_children_PickMove(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!(EN_FLAGS(e) & EF_SEES)) { CHILD_FLAGS(e) &= ~1u; V0 = 0; return; }
    if (GCALL1(0x801017E0u, e) != 0) { V0 = 0; return; }
    if (GCALL2(0x80100FF4u, e, 0) == 0) { V0 = 0; return; }
    if ((u32)EN_DIST(e) >= 0x899 && (CHILD_FLAGS(e) & 1)) { V0 = 0; return; }
    CHILD_FLAGS(e) |= 1;
    s32 r = children_rand() % 100;
    if (r >= 10 && r < 0x32) { EN_ACTION(e) = 3; V0 = 1; return; }
    if (r >= 0x32) LOOP_POLL(0x80102D70u);
    if (children_rand() % 100 < 0x32) GCALL1(0x80101DDCu, e);
    V0 = 1;
}

/* 80102D90 (e): hit by shots: (not while out of play, +0x358 bit 5, or
 * dying) sound 0xB; Lott and child 0x15 can't be hurt (health -1);
 * others lose the damage, noting hits on parts of kind 7-10. Dead: state
 * 3, lying down (+0x358 bit 10) or left behind, sound 0xC, counted
 * killed; Lily falls (action 0xC); others by damage (light hits on action
 * 0xB: 0xD). Alive: Lott flinches (work +2 = 151 frames); Lily and child 3
 * sway; others react by damage at random (HIT_REACTIONS, the animation by
 * whether they face the player, flipped for those part hits). */
void n_children_OnHit(void) {
    FRAME(0x28);
    u32 e = A0;
    if (CHILD_FLAGS(e) & 0x20) { EN_NHITS(e) = -1; return; }
    if (EN_STATE(e) == 3) return;
    GCALL2(FN_EN_CUE, e, 0xB);
    EN_FLAGS(e) &= 0xFFFF7FFFu;
    s32 dmg = 0;
    u32 parts = 0;
    if (CHILD_ID(e) == 1 || EN_ACTION(e) == 0x15) {
        EN_HP(e) = -1;
    } else {
        s32 n = EN_NHITS(e);
        for (s32 i = 0; i <= n; i++) {
            if (i) LOOP_POLL(0x80102EB8u);
            GV(u16, e + 0x31E) = (u16)(GV(u16, e + 0x31E) - GV(u16, e + 0x330 + (u32)i * 2));
            dmg += GV(s16, e + 0x330 + (u32)i * 2);
            s16 kind = EN_BODY_KIND(e, GV(u8, e + 0x326 + (u32)i));
            if (kind == 7 || kind == 9 || kind == 8 || kind == 10) parts = 1;
        }
    }
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
    if (EN_ACTION(e) == 0x10 || EN_ACTION(e) == 9) return;
    if (EN_HP(e) <= 0) {
        s32 id = CHILD_ID(e);
        EN_STATE(e) = 3;
        if (id == 1) {
            u32 w = CH;
            s32 m = GV(s16, w + 0xE);
            if (m > 0) {
                GV(u16, EFFECTS + (u32)m * EFFECT_SIZE + 0x1C) = (u16)id;
                GV(u16, w + 0xE) = 0xFFFF;
            }
            if (CHILD_FLAGS(e) & 0x400) GCALL1(FN_C_LIE_DOWN, e);
            else GCALL1(0x80102060u, e);
            s32 r = children_rand() % 30;
            GV(u16, CH + 6) = (u16)(r << 2);
            GCALL2(FN_EN_CUE, e, 0xC);
            EN_FLAGS(e) |= 2;
            GCALL2(FN_EN_KILLED, e, 0);
            GCALL1(0x80100688u, e);
            return;
        }
        u16 act = GV(u16, e + 0x318);
        if ((u32)(act - 0xC) >= 2) {
            if (id == 2) {
                EN_ACTION(e) = 0xC;
                GCALL2(FN_EN_KILLED, e, 0);
                u32 nf = GCALL1(0x80101294u, e);
                GCALL3(0x801006D0u, e, nf ? 9 : 10, 0x10);
                GCALL1(0x80100688u, e);
                return;
            }
            EN_ACTION(e) = ((s16)act == 0xB && dmg < 0x29) ? 0xD : 0xC;
            u32 nf = GCALL1(0x80101294u, e);
            GCALL3(0x801006D0u, e, nf ? 9 : 10, 0x10);
        }
        if (CHILD_FLAGS(e) & 0x800) GCALL2(FN_EN_KILLED, e, (s32)EN_ROOMID(e));
        else GCALL2(FN_EN_KILLED, e, 0);
        return;
    }
    s32 id = CHILD_ID(e);
    if (id == 1) { GV(u16, CH + 2) = 0x97; return; }
    u32 react;
    if ((u32)(id - 2) < 2) react = 3;
    else {
        u32 odds = dmg < 0x29 ? REACT_ODDS_LOW : dmg < 0x79 ? REACT_ODDS_MID : REACT_ODDS_HIGH;
        react = 0;
        s32 r = children_rand() % 100;
        for (;;) {
            s32 o = GV(s16, odds);
            if (r < o) break;
            r -= o;
            react++;
            odds += 2;
            LOOP_POLL(0x801031A0u);
        }
    }
    u32 nf = GCALL1(0x80101294u, e);
    if (parts && react != 0) nf ^= 1;
    if (react == 3) { GV(s32, e + 0x368) = nf ? 0x180 : -0x180; return; }
    u32 t = HIT_REACTIONS + react * 6;
    GV(u16, e + 0x318) = GV(u16, t);
    if (nf == 0) {
        GCALL3(0x801006D0u, e, (s32)GV(s16, t + 2), 0x10);
        CHILD_FLAGS(e) &= ~8u;
    } else {
        GCALL3(0x801006D0u, e, (s32)GV(s16, t + 4), 0x10);
        CHILD_FLAGS(e) |= 8;
    }
}

/* Action handlers' common end: the step sound on the animation's event. */
static void children_step_sound(u32 e) {
    if (GCALL3(0x80100700u, e, 1, 1) != 0) GCALL3(FN_EN_ANIM_SOUND, e, 1, 0);
}

/* 80103800 (e): action 2, walking: in event mode 3 the event's moves;
 * else a move when it sees the player, a hug when close and facing, the
 * walls ahead steered round; turning to the player (faster further off)
 * or wandering on its bend, walking on; kept near its last spot (work
 * +0x12, +0x14) by weaving every other frame. */
void n_children_WalkPre(void) {
    FRAME(0x28);
    u32 e = A0;
    u32 speed = R[17];          /* the caller's $s1 when no case sets it */
    if (D_800BB19C == 3) {
        gcall(FN_C_EVENT_FRAME, e, A1, A2, A3);
    } else if (GCALL1(0x80102C40u, e) == 0) {
        if ((EN_FLAGS(e) & EF_SEES) && (u32)EN_DIST(e) < 0x898 && GCALL1(0x80101294u, e) == 0 &&
            GCALL2(0x80100FF4u, e, 0) != 0) {
            GCALL1(FN_C_HUG, e);
            return;
        }
        if (!((u32)EN_DIST(e) < 0x9C5 && (GV(u8, e + 0x2B) & 0x40))) {
            speed = (u32)-0xA0;
            u32 k = GCALL1(0x801017E0u, e) != 0 ? 2 : 1;
            s32 w = (s32)GCALL2(0x80100C54u, e, k);
            if (w != -1) {
                GCALL4(0x8010169Cu, e, 0x71, 1, w);
                speed = (u32)-0x50;
            }
        }
        if (EN_FLAGS(e) & EF_SEES) {
            u32 d = (u32)EN_DIST(e);
            GS(u32, sp + 0x10) = 0;
            if (d < 0x579) {
                GCALL4(0x801012C8u, e, 0, 0x80, 0);
                speed = (u32)-0x14;
            } else if (d < 0xAF1) {
                GCALL4(0x801012C8u, e, 0, children_frame_odd(e) ? 0x100 : 0x80, 0);
            } else {
                GCALL4(0x801012C8u, e, 0, children_frame_odd(e) ? 0xC0 : 0x80, 0);
            }
        } else {
            if ((u32)EN_DIST(e) >= 0xBB8 && GCALL2(0x80100FF4u, e, 1) == 0) {
                GS(u32, sp + 0x10) = 0;
                GCALL4(0x801012C8u, e, 8, 0x20, GV(u32, e + 0x35C));
            } else {
                if ((s32)GCALL1(0x80101650u, e) > 0) GV(u16, e + 0x1C6) -= 0x60;
                else GV(u16, e + 0x1C6) += 0x60;
                GV(u16, e + 0x1C6) &= 0xFFF;
            }
            speed = (u32)-0xF0;
        }
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), speed, 0);
    }
    children_step_sound(e);
    if ((EN_FLAGS(e) & EF_SEES) && children_frame_odd(e)) {
        u32 w = CH;
        u32 dx = (u32)EN_X(e) - (u32)(s32)GV(s16, w + 0x12);
        u32 dz = (u32)EN_Z(e) - (u32)(s32)GV(s16, w + 0x14);
        u32 q = GCALL1(F_ISQRT, dx * dx + dz * dz);
        if ((s32)(0u - q) < -0x4F) {
            CHILD_FLAGS(e) &= ~0x40u;
        } else {
            if (!(CHILD_FLAGS(e) & 0x40)) {
                if ((s32)GCALL1(0x80101650u, e) < 0) CHILD_FLAGS(e) |= 0x80;
                else CHILD_FLAGS(e) &= ~0x80u;
                if ((u32)EN_DIST(e) < 0x898) CHILD_FLAGS(e) ^= 0x80;
                CHILD_FLAGS(e) |= 0x40;
            }
            if (CHILD_FLAGS(e) & 0x80) {
                GV(u16, e + 0x1C6) += 0x40;
                CHILD_FLAGS(e) &= ~0x80u;
            } else {
                GV(u16, e + 0x1C6) -= 0x40;
                CHILD_FLAGS(e) |= 0x80;
            }
            GV(u16, e + 0x1C6) &= 0xFFF;
        }
    }
    u32 w = CH;
    GV(u16, w + 0x12) = GV(u16, e + 0x198);
    GV(u16, w + 0x14) = GV(u16, e + 0x1A0);
}

/* 80103C0C: action 2's second handler, nothing. */
void n_children_WalkStep(void) {
}

/* 80103C14 (e): action 3, going to the player: in event mode 3 the
 * event's moves; walk on when it can't see them; a hug when close and
 * facing; else turn to them (facing away) and step on (but walk off when
 * past 6000 and in the narrow cone: call out). */
void n_children_Act3Pre(void) {
    FRAME(0x20);
    u32 e = A0;
    if (D_800BB19C == 3) {
        gcall(FN_C_EVENT_FRAME, e, A1, A2, A3);
    } else if (GCALL1(0x801017E0u, e) != 0 || !(EN_FLAGS(e) & EF_SEES)) {
        GCALL2(0x80101B0Cu, e, 0x10);
    } else {
        if (GCALL1(0x80101294u, e) == 0 && (u32)EN_DIST(e) < 0x898 && GCALL2(0x80100FF4u, e, 0) != 0) {
            GCALL1(FN_C_HUG, e);
            return;
        }
        int step = 1;
        if (GCALL1(0x80101294u, e) != 0) {
            GS(u32, sp + 0x10) = 0;
            GCALL4(0x801012C8u, e, 0, 0x20, 0);
        } else if ((u32)EN_DIST(e) >= 0x1770 && GCALL2(0x80100FF4u, e, 0) != 0) {
            GCALL1(0x80101E58u, e);
            step = 0;
        }
        if (step) gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xA0, 0);
    }
    children_step_sound(e);
}

/* 80103D60: action 3's second handler, nothing. */
void n_children_Act3Step(void) {
}

/* 80103D68 (e): action 4, side step: for 8 frames (16 while it sees the
 * player; then walk on), steering round walls 2000 ahead, else turning to
 * the side of the player (closer than 0x1130: 6000 out at the side; else
 * 4000 out on its turn, +0x35C); slower when close. Pushed off the player
 * within 2000. */
void n_children_SidestepPre(void) {
    FRAME(0x28);
    u32 e = A0;
    u32 speed;
    int go = 1;
    if (D_800BB19C != 3) {
        s32 c = CHILD_COUNT(e) + 1;
        CHILD_COUNT(e) = c;
        if ((c >= 9 && !(EN_FLAGS(e) & EF_SEES)) || c >= 0x11) {
            GCALL2(0x80101B0Cu, e, 0x10);
            go = 0;
        }
    }
    if (go) {
        speed = (u32)-0xA0;
        s32 w = (s32)GCALL2(0x80100C54u, e, 2);
        if (w != -1) {
            GCALL4(0x8010169Cu, e, 0x71, 1, w);
            speed = (u32)-0x50;
        } else {
            GS(u32, sp + 0x10) = 1;
            if ((u32)EN_DIST(e) < 0x1130) GCALL4(0x801012C8u, e, 6, 0x20, 0);
            else GCALL4(0x801012C8u, e, 4, 0x40, GV(u32, e + 0x35C));
        }
        if ((u32)EN_DIST(e) < 0xAF0 && D_800BB19C != 3) speed = (u32)-0xA0;
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), speed, 0);
    }
    children_step_sound(e);
    if ((u32)EN_DIST(e) < 0x7D0) {
        EN_VX(e) += PLAYER_PREV_X < EN_X(e) ? 0x12C : -0x12C;
        EN_VZ(e) += PLAYER_PREV_Z < EN_Z(e) ? 0x12C : -0x12C;
    }
}

/* 80103F44: action 4's second handler, nothing. */
void n_children_SidestepStep(void) {
}

/* 8010400C: action 5's second handler, nothing. */
void n_children_Act5Step(void) {
}

/* 80104014 (e): action 5: on the animation's event go to the player
 * (seen, in the narrow cone, facing: action 3) or walk on; step on
 * slowly while past 2000 with no wall 1000 ahead. */
void n_children_Act5Pre(void) {
    FRAME(0x18);
    u32 e = A0;
    if (GCALL3(0x80100700u, e, 1, 1) != 0) {
        if ((EN_FLAGS(e) & EF_SEES) && GCALL2(0x80100FF4u, e, 2) != 0 && GCALL1(0x80101294u, e) == 0) {
            GCALL3(0x801006D0u, e, 2, 0x10);
            EN_ACTION(e) = 3;
        } else {
            GCALL2(0x80101B0Cu, e, 0x10);
        }
    }
    if ((s32)GCALL2(0x80100C54u, e, 1) == -1 && (u32)EN_DIST(e) >= 0x7D1)
        gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x64, 0);
}

/* 801040DC (e): action 7, calling out (+0x364 the phase): phase 0 on the
 * animation's event: the call (animation 4 or 5 by child and distance,
 * voice 0x30); phase 1 while the work block's timer runs: the mark over
 * its head, and seeing the player face to face (not too far for Lott:
 * odds 30, 15 or 5%) maybe holding on to them; then walking off by who it
 * is. Phase 2 plays the parts backwards once the animation is past its
 * end. */
void n_children_CallPre(void) {
    FRAME(0x28);
    u32 e = A0;
    GCALL1(0x80101980u, e);
    if (CHILD_STEP(e) == 2) {
        u32 a = EN_ANIMSTATE(e);
        if (GV(u16, a + 0x14) < GV(u16, a + 0x16)) {
            GCALL2(0x8010180Cu, e, (u32)-0x10);
            CHILD_STEP(e) += 1;
            CHILD_FLAGS(e) &= ~0x20u;
        }
        return;
    }
    if (GCALL3(0x80100700u, e, 1, 2) == 0) {
        if (CHILD_STEP(e) == 1 && GCALL3(0x80100700u, e, 1, 8) != 0) GCALL1(0x80100074u, e);
        return;
    }
    s32 c = CHILD_STEP(e);
    if (c == 0) {
        u32 anim;
        s32 id = CHILD_ID(e);
        if (D_800BB19C == 3 || id == 2) anim = 4;
        else if (id != 1) anim = 5;
        else anim = (u32)EN_DIST(e) < 0x1388 ? 4 : 5;
        GCALL3(0x801006D0u, e, anim, 2);
        CHILD_FLAGS(e) |= 2;
        GCALL3(0x80100460u, 3, 0x30, e);
    } else if (c == 1) {
        u32 w = CH;
        u16 t = (u16)(GV(u16, w + 0) - 1);
        GV(u16, w + 0) = t;
        if ((s16)t > 0) {
            CHILD_STEP(e) -= 1;
        } else {
            GCALL3(0x801006D0u, e, 3, 2);
            GV(u16, e + 0x862) = 6;
            CHILD_FLAGS(e) |= 0x20;
        }
        if (D_800BB19C != 3 && (EN_FLAGS(e) & EF_SEES) && GCALL1(0x80101294u, e) == 0) {
            s32 odds = 0x1E;
            if (CHILD_ID(e) != 1) {
                s32 d = EN_DIST(e);
                if (d >= 0x1770) odds = d < 0x2710 ? 0xF : 5;
            }
            if (!(EN_FLAGS(e) & 2)) {
                int boxed = 0;
                if (CHILD_ID(e) == 3) {
                    GS(u32, sp + 0x10) = 0x1004;
                    GS(u32, sp + 0x14) = 0xB22;
                    boxed = GCALL4(FN_C_IN_BOX, e, 0, 0x17D4, 0x8FC) != 0;
                }
                if (!boxed && !(odds < children_rand() % 100) && GCALL1(0x801017E0u, e) == 0 &&
                    GCALL2(0x80100FF4u, e, 3) != 0) {
                    GCALL2(0x80101A6Cu, e, 8);
                    GCALL2(FN_EN_CUE, e, 5);
                }
            }
        }
        GCALL1(0x80100074u, e);
    } else {
        s32 id = CHILD_ID(e);
        if (id == 1) GCALL1(FN_C_CALL_LOTT, e);
        else if ((u32)(id - 2) < 2) GCALL1(FN_C_CALL_OTHER, e);
        else GCALL1(0x80101BB0u, e);
    }
    CHILD_STEP(e) += 1;
}

/* 8010441C: action 7's second handler, nothing. */
void n_children_CallStep(void) {
}

/* 80104424 (e): action 8, holding on: on the first event let go
 * (0x80102648); on event 0x10 with the player seen within 0x961 and the
 * work count (+0x24) 1, hold them (6) and sound 8; at event 0x12 with the
 * count 0 sound 6; each sound counts. */
void n_children_Act8Pre(void) {
    FRAME(0x20);
    u32 e = A0;
    if (GCALL3(0x80100700u, e, 1, 1) != 0) { GCALL1(FN_C_GETUP, e); return; }
    u32 k;
    if (GCALL3(0x80100700u, e, 1, 0x10) != 0) {
        if (!(EN_FLAGS(e) & EF_SEES)) return;
        if ((u32)EN_DIST(e) >= 0x961) return;
        if (GV(s32, CH + 0x24) != 1) return;
        GCALL2(0x80101A6Cu, e, 6);
        k = 8;
    } else {
        if (GV(s32, CH + 0x24) != 0) return;
        if (GCALL3(0x80100700u, e, 1, 0x12) == 0) return;
        k = 6;
    }
    GCALL2(FN_EN_CUE, e, k);
    GV(s32, CH + 0x24) += 1;
}

/* 80104528: action 8's second handler, nothing. */
void n_children_Act8Step(void) {
}

/* 801046D0 (e): action 12, hurt: sound 9 at event 3; at event 2 vanish
 * when dead, else duck one way or the other at random. */
void n_children_Act12Pre(void) {
    FRAME(0x18);
    u32 e = A0;
    if (GCALL3(0x80100700u, e, 1, 3) != 0) GCALL2(FN_EN_CUE, e, 9);
    if (GCALL3(0x80100700u, e, 1, 2) == 0) return;
    if (EN_HP(e) <= 0) GCALL1(0x80101FECu, e);
    else if (children_rand() & 0x20) GCALL1(FN_C_DUCK_A, e);
    else GCALL1(FN_C_DUCK_B, e);
}

/* 80104770: action 12's second handler, nothing. */
void n_children_Act12Step(void) {
}

/* 80104840 (e): action 15, vanishing: first sinking (+0x174 by 0x40 to
 * 0x41); then (sound 0xD at frame 10) blinking every other frame, puffs
 * at frames 11-20, and at 21 gone (left behind; the work timer 0-116). */
void n_children_VanishPre(void) {
    FRAME(0x18);
    u32 e = A0;
    s32 h = GV(s32, e + 0x174);
    if (h >= 0x42) { GV(s32, e + 0x174) = h - 0x40; return; }
    if (CHILD_STEP(e) == 10) GCALL3(FN_EN_ANIM_SOUND, e, 0xD, 10);
    u32 c = (u32)CHILD_TURN(e) + 1;
    CHILD_TURN(e) = (s32)c;
    if (!(c & 1)) {
        u32 show = (c & 2) == 0;
        for (u32 i = 0; (s32)i < (s32)GV(u8, e + 0x28); i++) {
            if (i) LOOP_POLL(0x801048D0u);
            GV(u8, e + i) = (u8)show;
        }
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = (u16)(show ^ 1);
    }
    s32 s = CHILD_STEP(e) + 1;
    CHILD_STEP(e) = s;
    if (s >= 0xB) {
        if (s >= 0x15) goto gone;
        GCALL1(0x80100298u, e);
    }
    if (CHILD_STEP(e) < 0x15) return;
gone:
    GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
    GCALL1(0x80102060u, e);
    {
        s32 r = children_rand() % 30;
        GV(u16, CH + 6) = (u16)(r << 2);
    }
}

/* 8010498C: action 15's second handler, nothing. */
void n_children_VanishStep(void) {
}

/* 80104E64: action 17's second handler, nothing. */
void n_children_ReturnStep(void) {
}

/* 80104A7C (e): action 17, left behind, while children are still to come
 * back (g_childrenBack): the lift in stage 2 room 16 after the work
 * timer; Lily back at her spot (work +0x18, +0x1C) after the timer; in
 * stage 5 by where the player is; child 3 when it can; others every 4th
 * frame at a random point 30-49 x 100 from the player, off their line of
 * sight, when there is no wall in between. */
void n_children_ReturnPre(void) {
    FRAME(0x38);
    u32 e = A0;
    if (GV(s16, g_childrenBack) == 0 && GV(s16, g_childrenBack + 2) == 0) return;
    if (GV(s32, 0x800A866C) == 2 && GV(s32, 0x800B3F08) == 0x10) {
        u32 w = CH;
        if (GV(s16, w + 6) == 0) {
            GCALL1(FN_C_SCRIPT_LIFT, e);
            GV(u16, g_childrenBack) -= 1;
        } else {
            GV(u16, w + 6) -= 1;
        }
        return;
    }
    s32 id = CHILD_ID(e);
    if (id == 2) {
        u32 w = CH;
        u16 t = (u16)(GV(u16, w + 6) - 1);
        GV(u16, w + 6) = t;
        if ((s16)t > 0) return;
        GCALL1(FN_C_REAPPEAR, e);
        w = CH;
        CHILD_ID(e) = id;
        EN_X(e) = GV(s32, w + 0x18);
        s32 z = GV(s32, w + 0x1C);
        EN_Z(e) = z;
        GV(u16, e + 0x1C6) = z > 0 ? 0 : 0x800;
        EN_ACTION(e) = 0x15;
        GCALL3(0x801006D0u, e, 2, 0x10);
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
        GV(u16, g_childrenBack) -= 1;
        return;
    }
    if (GV(s32, 0x800A866C) == 5) {
        s32 pz = PLAYER_PREV_Z;
        if (pz <= 0x1481F) {
            if (GV(s16, g_childrenBack) > 0) GCALL1(FN_C_CATCH_UP, e);
            return;
        }
        if ((u32)pz + 0xFFFEB3F7u > 0xB796) return;
        u32 w = CH;
        u16 t = (u16)(GV(u16, w + 6) - 1);
        GV(u16, w + 6) = t;
        if ((s16)t >= 0) return;
        if (GV(s16, g_childrenBack + 2) > 0) GCALL1(FN_C_CATCH_UP2, e);
        return;
    }
    if (id == 3) {
        u32 w = CH;
        s16 t = GV(s16, w + 6);
        if (t > 0) {
            GV(u16, w + 6) = (u16)(t - 1);
            if ((s16)(t - 1) > 0) return;
        }
        if (GCALL2(FN_C_CAN_RETURN, e, 1) != 0) return;
        GCALL1(FN_C_REAPPEAR, e);
        GCALL1(FN_C_SCRIPT_ROOM, e);
        GV(u16, g_childrenBack) -= 1;
        return;
    }
    s32 c = CHILD_STEP(e) + 1;
    CHILD_STEP(e) = c;
    if (c & 3) return;
    u32 rot = sp + 0x10, v = sp + 0x18;
    GS(u16, rot + 4) = 0;
    GS(u16, rot + 0) = 0;
    s32 a = children_rand() % 948;
    if (a >= 0x1DB) a += 0x4E0;
    GS(u16, rot + 2) = (u16)((GV(u16, g_player + 0x46) + (u32)a + 0x3B6) & 0xFFF);
    gcall(F_ROT_STEP, rot, v, (u32)-100, 0);
    s32 k = children_rand() % 20 + 0x1E;
    u32 x = GS(u32, v + 0) * (u32)k, z = GS(u32, v + 8) * (u32)k;
    GS(u32, v + 4) = GV(u32, PLAYER_POS_ADDR + 4);
    GS(u32, v + 0) = x + GV(u32, PLAYER_POS_ADDR);
    GS(u32, v + 8) = z + GV(u32, PLAYER_POS_ADDR + 8);
    if ((s32)GCALL2(0x80100A84u, PLAYER_POS_ADDR, v) != -1) return;
    EN_X(e) = GS(s32, v + 0);
    EN_Z(e) = GS(s32, v + 8);
    u32 d = (u32)((s32)GS(s16, rot + 2) - (s32)GV(s16, g_player + 0x46)) & 0xFFF;
    u16 y = GS(u16, rot + 2);
    GV(u16, e + 0x1C6) = (u16)(((s32)d < 0x800 ? y - 0x270 : y + 0x270) & 0xFFF);
    GCALL1(FN_C_REAPPEAR, e);
    GV(u16, g_childrenBack) -= 1;
}

/* 8010599C (e): state 2: both of the action's handlers. */
void n_children_StateHit(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, CHILDREN_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    GCALL1(GV(u32, CHILDREN_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 80105A04 (e): state 3: the same. */
void n_children_StateDying(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, CHILDREN_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    GCALL1(GV(u32, CHILDREN_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 80102B78 (e): should the child set off walking? Always in stage 5;
 * else when the player runs (move speed below -0x73), +0x320 bit 6 is
 * set, the player is in the wide view cone, or a shot is fired with the
 * reticle on screen. */
void n_children_WantsGo(void) {
    FRAME(0x18);
    u32 e = A0;
    if (GV(s32, 0x800A866C) == 5 || g_playerMoveSpeed < -0x73 || (EN_FLAGS(e) & 0x40) ||
        GCALL2(0x80100FF4u, e, 1) != 0) { V0 = 1; return; }
    V0 = (g_fireRequest != 0 && g_reticleX >= 0 && g_reticleY >= 0) ? 1 : 0;
}

/* 8010468C (e): action 11 (a hit reaction): walk on at the animation's
 * event. */
void n_children_Act11Pre(void) {
    FRAME(0x18);
    u32 e = A0;
    if (GCALL3(0x80100700u, e, 1, 1) != 0) GCALL2(0x80101B0Cu, e, 0x10);
}

/* 801046C8: action 11's second handler, nothing. */
void n_children_Act11Step(void) {
}

/* 80105A6C: state 4, nothing. */
void n_children_State4(void) {
}

/* 80101850 (e, x0, x1, z0, [z1, h]): is the player out of sight of it
 * behind the box x0..x1, z0..z1 of height h (above the player's eye,
 * 0x800A8654 / 0x800A8634, + 0x708)? 1 if seen past it, 0 if hidden. */
void n_children_InBox(void) {
    const u32 e = A0;
    const s32 x0 = (s32)A1, x1 = (s32)A2, z0 = (s32)A3;
    const s32 z1 = GS(s32, R[29] + 0x10);
    const s32 h = GS(s32, R[29] + 0x14) + GV(s32, 0x800A8654);
    const s32 px = GV(s32, 0x800A8650);
    s32 num, den;
    int check = 1;
    if (px < x0) {
        num = x0 - px;
        den = EN_X(e) - px;
    } else if (x1 < px) {
        num = px - x1;
        den = px - EN_X(e);
    } else {
        check = 0;
        num = den = 0;
    }
    if (check) {
        const s32 v = mips_div((s32)((u32)(GV(s32, 0x800A8654) - EN_Y(e) + 0x708) * (u32)num), den);
        if (h < v) { V0 = 0; return; }
    }
    const s32 pz = GV(s32, 0x800A8658);
    if (pz < z0) {
        num = z0 - pz;
        den = EN_Z(e) - pz;
    } else if (z1 < pz) {
        num = pz - z1;
        den = pz - EN_Z(e);
    } else {
        V0 = 1;
        return;
    }
    const s32 v = mips_div((s32)((u32)(GV(s32, 0x800A8634) - EN_Y(e) + 0x708) * (u32)num), den);
    V0 = v < h ? 1 : 0;
}

/* 80101AC0 (e): not a child (+0x350 0), its flags cleared, CH +4 0x3D. */
void n_children_Reset(void) {
    const u32 e = A0;
    CHILD_ID(e) = 0;
    GV(u16, CH + 4) = 0x3D;
    CHILD_FLAGS(e) = 0;
    GV(u32, e + 0x368) = 0;
}

/* 80101AE0 (e): stop: action 1, animation 1. */
void n_children_Stop(void) {
    FRAME(0x18);
    const u32 e = A0;
    EN_ACTION(e) = 1;
    children_call(n_children_StartAnim, e, 1, 0x10);
}

/* 80101C10 (e): turn one way: action 5 (facing kept at +0x360),
 * animation 0x13. */
void n_children_StartTurnL(void) {
    FRAME(0x18);
    const u32 e = A0;
    EN_ACTION(e) = 5;
    GV(s32, e + 0x360) = EN_YAW(e);
    children_call(n_children_StartAnim, e, 0x13, 0x10);
}

/* 80101CF0 (e): turn the other way: action 6, animation 0x14 (facing
 * kept at +0x360). */
void n_children_StartTurnR(void) {
    FRAME(0x18);
    const u32 e = A0;
    EN_ACTION(e) = 6;
    children_call(n_children_StartAnim, e, 0x14, 0x10);
    GV(s32, e + 0x360) = EN_YAW(e);
}

/* 80101DDC (e): turn one way or the other at random. */
void n_children_StartTurn(void) {
    FRAME(0x18);
    const u32 e = A0;
    if ((s32)GCALL0(FN_RAND) % 100 < 0x32) children_call(n_children_StartTurnL, e, 0, 0);
    else children_call(n_children_StartTurnR, e, 0, 0);
}

/* 80101EBC (e): hug: animation 0x17, action 8, CH +0x24 cleared. */
void n_children_Hug(void) {
    FRAME(0x18);
    const u32 e = A0;
    children_call(n_children_StartAnim, e, 0x17, 0x10);
    EN_ACTION(e) = 8;
    GV(u32, CH + 0x24) = 0;
}

/* 801022C0 (e): action 0x16 (+0x35C cleared), animation 1 for Lily,
 * else 0. */
void n_children_CallOther(void) {
    FRAME(0x18);
    const u32 e = A0;
    EN_ACTION(e) = 0x16;
    GV(u32, e + 0x35C) = 0;
    children_call(n_children_StartAnim, e, CHILD_ID(e) == 2 ? 1 : 0, 0x10);
}

/* 8010238C (e): action 0x16 as the third kind (+0x350 3). */
void n_children_ScriptRoom(void) {
    const u32 e = A0;
    EN_ACTION(e) = 0x16;
    CHILD_ID(e) = 3;
}

/* 80102648 (e): get up: animation 0x18, action 9. */
void n_children_GetUp(void) {
    FRAME(0x18);
    const u32 e = A0;
    children_call(n_children_StartAnim, e, 0x18, 0x10);
    EN_ACTION(e) = 9;
}

/* 80102C1C (e): the player within its stop distance (0x8010641C by
 * which child)? */
void n_children_WantsStop(void) {
    const u32 e = A0;
    V0 = (u32)EN_DIST(e) < GV(u32, 0x8010641C + (u32)CHILD_ID(e) * 4);
}

/* 80103628 (e): action 1 every frame, walking: on (walk at 0x10) when it
 * wants to go; in stage 5 past z 90000 sidestep; else round a wall ahead
 * (by the player's side, or near it a random or the remembered way:
 * +0x358 flags 0x40 turning, 0x80 the way), a footstep at each event. */
void n_children_WanderPre(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (children_call(n_children_WantsGo, e, 0, 0) != 0) {
        children_call(n_children_StartWalk, e, 0x10, 0);
        return;
    }
    if (GV(s32, 0x800A866C) == 5 && 0x15F90 < EN_Z(e)) {
        children_call(n_children_StartSidestep, e, 0, 0);
        return;
    }
    const s32 w = (s32)children_call(n_children_WallAhead, e, 1, 0);
    int move = 1;
    if (w == -1) {
        CHILD_FLAGS(e) &= ~0x40u;
    } else {
        const s32 s = (s32)GCALL2(0x80100F6Cu, e, 1);
        int way;                                /* 1: -0x20 (A), 0: +0x20 (B) */
        if (s == 0 || s == 3) {
            if (!((s32)children_call(n_children_WallDistance, e, (u32)w, 0) < 0x3E8)) {
                way = -1;
            } else {
                const u32 f = CHILD_FLAGS(e);
                if (!(f & 0x40)) way = (s32)GCALL0(FN_RAND) % 100 < 0x32 ? 0 : 1;
                else way = (f & 0x80) ? 1 : 0;
            }
        } else {
            way = s == 1 ? 1 : 0;
        }
        if (way == 1) {
            GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) - 0x20) & 0xFFF;
            CHILD_FLAGS(e) |= 0xC0;
        } else if (way == 0) {
            GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) + 0x20) & 0xFFF;
            CHILD_FLAGS(e) = (CHILD_FLAGS(e) | 0x40) & ~0x80u;
        }
    }
    (void)move;
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x50);
    if (children_call(n_children_AnimEvent, e, 1, 1) != 0) GCALL3(FN_EN_ANIM_SOUND, e, 1, 0);
}

/* 801037F8: action 1: nothing more. */
void n_children_WanderStep(void) {
}

/* 80103F4C (e): action 6 every frame, turning: at the event, seen (0x40),
 * the player in its cone (2) and facing it: wave (action 3, animation
 * 2), else walk on (0x10); then forward unless a wall is ahead or the
 * player is within 2000. */
void n_children_TurnPre(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (children_call(n_children_AnimEvent, e, 1, 1) != 0) {
        if ((EN_FLAGS(e) & 0x40) && children_call(n_children_PlayerInCone, e, 2, 0) != 0 &&
            children_call(n_children_NotFacing, e, 0, 0) == 0) {
            children_call(n_children_StartAnim, e, 2, 0x10);
            EN_ACTION(e) = 3;
        } else {
            children_call(n_children_StartWalk, e, 0x10, 0);
        }
    }
    if ((s32)children_call(n_children_WallAhead, e, 1, 0) != -1) return;
    if ((u32)EN_DIST(e) < 0x7D1) return;
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x64);
}

/* 801040D4: action 6: nothing more. */
void n_children_Act6Step(void) {
}

/* 80104530 (e): action 9 every frame, knocked back: at the event, out of
 * health fall (action 0xC, animation 9); else half the time (or the
 * player out of its cone) sidestep, else call out; meanwhile pushed back
 * (100). */
void n_children_HurtPre(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (children_call(n_children_AnimEvent, e, 1, 1) == 0) {
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), 0x64);
        return;
    }
    if (EN_HP(e) <= 0) {
        children_call(n_children_StartAnim, e, 9, 0x10);
        EN_ACTION(e) = 0xC;
        return;
    }
    if ((s32)GCALL0(FN_RAND) % 100 < 0x32 || children_call(n_children_PlayerInCone, e, 1, 0) == 0)
        children_call(n_children_StartSidestep, e, 0, 0);
    else
        children_call(n_children_StartCall, e, 0, 0);
}

/* 80104610: action 9: nothing more. */
void n_children_Act9Step(void) {
}

/* 8010553C (e): action 22 every frame, waiting: turn to the player
 * (0x20); Lily keeps between x -0x2BB and 0x2BC on the player's side
 * (walking, animation 1) or stands (animation 0); now and then (1 in 13)
 * facing the player in its cone with no wall between, call out; the zone
 * check. */
void n_children_WaitPre(void) {
    FRAME(0x30);
    const u32 e = A0;
    GS(u32, sp + 0x10) = 0;
    children_call4(n_children_TurnTo, e, 0, 0x20, 0);
    int moving = 0;
    if (CHILD_ID(e) == 2) {
        if (!(GV(s32, 0x800A8650) < -0x125)) {
            if (EN_X(e) < 0x2BC) { GS(u16, sp + 0x1A) = 0xC00; moving = 1; }
        } else {
            if (!(EN_X(e) < -0x2BB)) { GS(u16, sp + 0x1A) = 0x400; moving = 1; }
        }
        if (moving) {
            if (EN_ANIM(e) != 1) children_call(n_children_StartAnim, e, 1, 0x10);
            GS(u16, sp + 0x1C) = 0;
            GS(u16, sp + 0x18) = 0;
            GCALL3(F_ROT_STEP, sp + 0x18, EN_VEL(e), (u32)-0x50);
        } else if (EN_ANIM(e) != 0) {
            children_call(n_children_StartAnim, e, 0, 0x10);
        }
    }
    if (!moving && !(EN_FLAGS(e) & 2)) {
        const s32 r = (s32)GCALL0(FN_RAND) >> 5;
        if (r % 13 == 0 && children_call(n_children_NotFacing, e, 0, 0) == 0 &&
            children_call(n_children_PlayerInCone, e, 0, 0) != 0 &&
            children_call(n_children_WallToPlayer, e, 0, 0) == 0)
            children_call(n_children_StartCall, e, 0, 0);
    }
    children_call(n_children_ZoneCheck, e, 0, 0);
}

/* 801056D4: action 22: nothing more. */
void n_children_Act22Step(void) {
}

/* 80105A74 (spawn, e): set up a child: its work block (made current),
 * model and hooks, speed, joint hook, reset (children_Reset), +0x36C -1;
 * in stage 5 its tracking slot and area; CH +0xA (0 in stage 14 rooms 2
 * and 0, the latter with flag 0x800; else 3); and the times it may be
 * left behind from the 0x8010653C table by stage and room (0xFF ends
 * it). */
void n_children_Init(void) {
    FRAME(0x28);
    const u32 spawn = A0, e = A1;
    const u32 w = CHILDREN_WORK_BASE + (u32)EN_SLOT(e) * CHILDREN_WORK_SIZE;
    CH = w;
    GV(u32, 0x800BBB80 + GS(u32, spawn) * 4) = 0x801062A0;
    GV(u32, e + 0x840) = 0x801061AC;
    GV(u32, e + 0x844) = 0x8010618C;
    GV(u16, e + 0x866) = (u16)GCALL2(FN_EN_BASE_SPEED, e, 0);
    GV(u32, e + 0x894) = 0x80101A2C;
    children_call(n_children_Reset, e, 0, 0);
    GV(s32, e + 0x36C) = -1;
    const s32 stage = GV(s32, 0x800A866C);
    if (stage == 5) {
        CH = CHILDREN_WORK_BASE + (u32)EN_SLOT(e) * CHILDREN_WORK_SIZE;
        const s32 t = (s32)GCALL1(0x80082708u, e);
        GV(s32, e + 0x354) = t;
        if (t < 0) {
            GV(s32, e + 0x354) = -1;
        } else {
            u32 a = GV(u8, GV(u32, 0x800A89B0) + 4);
            if (!((s32)GV(u8, GV(u32, 0x800A89B0) + 5) < (s32)a)) {
                for (;;) {
                    if (GCALL3(0x80082CD0u, (u32)EN_X(e), (u32)EN_Z(e), a) != 0) {
                        GV(u16, e + 0x854) = (u16)a;
                        GV(u16, e + 0x856) = (u16)a;
                        break;
                    }
                    a++;
                    if ((s32)GV(u8, GV(u32, 0x800A89B0) + 5) < (s32)a) break;
                    LOOP_POLL(0x80105BA4u);
                }
            }
        }
    }
    if (GV(s32, 0x800A866C) == 0xE) {
        const s32 room = GV(s32, 0x800B3F08);
        if (room == 2) {
            GV(u16, CH + 0xA) = 0;
        } else if (room == 0) {
            GV(u16, CH + 0xA) = 0;
            CHILD_FLAGS(e) |= 0x800;
        } else {
            GV(u16, CH + 0xA) = 3;
        }
    } else {
        GV(u16, CH + 0xA) = 3;
    }
    const s32 st = GV(s32, 0x800A866C), rm = GV(s32, 0x800B3F08);
    for (u32 t = 0x8010653C;; t += 4) {
        const u32 s0 = GV(u8, t);
        if ((st == (s32)s0 && rm == (s32)GV(u8, t + 1)) || s0 == 0xFF) {
            GV(u16, g_childrenLost) = GV(u8, t + 2);
            GV(u16, g_childrenLost + 2) = GV(u8, t + 3);
            break;
        }
        LOOP_POLL(0x80105C94u);
    }
}

/* ---- the rest the playthroughs reached ---- */
#define CH_TRACK         0x800B3EA8u          /* 12-byte position-tracking records */
#define g_stageNo        GV(s32, 0x800A866C)
#define F_IN_AREA        0x80082CD0u          /* (x, z, area) */
#define F_RANDOM         0x80011570u

static s32 ch_mul(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }
static void ch_step_anim(u32 e, u32 a, u32 b) { children_call(n_children_StartAnim, e, a, b); }

/* 80100004: a shadow effect (0x80 wide, 0x10 x 0x10, flags 0x8500);
 * its index, or -1. */
void n_children_ShadowNew(void) {
    FRAME(0x18);
    const s32 idx = (s16)GCALL0(F_EFFECT_ALLOC);
    if (idx != -1) {
        const u32 p = EFFECTS + (u32)idx * EFFECT_SIZE;
        GV(u16, p + 0x28) = 0x80;
        g_effectCur = p;
        GV(u16, p + 0x2A) = 0x10;
        GV(u16, p + 0x2C) = 0x10;
        GV(u16, p + 0x1C) |= 0x8500;
    }
    V0 = (u32)idx;
}

/* 80100764 (e, x): its height on the slope (0x8010637C: x, y points, -1
 * ends) at x: 0 before the first point, the player's past the last. */
void n_children_HeightAt(void) {
    const u32 e = A0;
    const s32 x = (s32)A1;
    u32 r = 0x8010637Cu;
    if (x < GV(s32, r)) { GV(s32, e + 0x19C) = 0; return; }
    s32 nx;
    for (;; ) {
        nx = GV(s32, r + 8);
        if (nx == -1) {
            LOOP_POLL(0x801007A8u);
            GV(s32, e + 0x19C) = GV(s32, 0x800A8654);
            return;
        }
        if (x < nx) break;
        r += 8;
        LOOP_POLL(0x801007B8u);
    }
    const s32 y0 = GV(s32, r + 4), x0 = GV(s32, r);
    GV(s32, e + 0x19C) = ch_mul(GV(s32, r + 0xC) - y0, x - x0) / (nx - x0) + y0;
}

/* 801007FC (e): its tracking record (+0x354): a pending height taken
 * (and cleared), then its place and facing written back. */
void n_children_TrackSync(void) {
    const u32 e = A0;
    if (GV(s32, e + 0x354) < 0) return;
    const u32 r = CH_TRACK + (u32)GV(s32, e + 0x354) * 12;
    if (GV(s16, r) == 1) {
        GV(s32, e + 0x19C) = GV(s16, r + 4);
        GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12) = 0;
    }
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 2) = GV(u16, e + 0x198);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 6) = GV(u16, e + 0x1A0);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 8) = GV(u16, e + 0x1C6);
}

/* 801008B8 (e): its place and facing into its tracking record, no height
 * pending. */
void n_children_TrackPut(void) {
    const u32 e = A0;
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 2) = GV(u16, e + 0x198);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 6) = GV(u16, e + 0x1A0);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 8) = GV(u16, e + 0x1C6);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12) = 0;
}

/* 8010093C (e): stage 5: children_TrackSync. */
void n_children_FollowA(void) {
    FRAME(0x18);
    if (g_stageNo == 5) n_children_TrackSync();
}

/* 8010096C (e): stage 5: its area (+0x856) moved to the one it is in,
 * looking from the one before to the one after. */
void n_children_FollowB(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (g_stageNo != 5) return;
    for (s32 i = GV(s16, e + 0x856) - 1;; ) {
        if (GCALL3(F_IN_AREA, GV(u32, e + 0x198), GV(u32, e + 0x1A0), (u32)i) != 0) {
            GV(u16, e + 0x856) = (u16)i;
            return;
        }
        i++;
        if (GV(s16, e + 0x856) + 1 < i) return;
        LOOP_POLL(0x801009D8u);
    }
}

/* 801009F4 (e): the area it is in (+0x854, +0x856), from the room's
 * list (0x800A89B0: first +4, last +5). */
void n_children_FindArea(void) {
    FRAME(0x20);
    const u32 e = A0;
    s32 i = GV(u8, GV(u32, 0x800A89B0) + 4);
    if ((s32)GV(u8, GV(u32, 0x800A89B0) + 5) < i) return;
    for (;; ) {
        if (GCALL3(F_IN_AREA, GV(u32, e + 0x198), GV(u32, e + 0x1A0), (u32)i) != 0) {
            GV(u16, e + 0x854) = (u16)i;
            GV(u16, e + 0x856) = (u16)i;
            return;
        }
        i++;
        if ((s32)GV(u8, GV(u32, 0x800A89B0) + 5) < i) return;
        LOOP_POLL(0x80100A64u);
    }
}

/* 80101EFC (e): action 14, ducking (animation 16 with flag 8, else 15). */
void n_children_DuckB(void) {
    FRAME(0x18);
    const u32 e = A0;
    GV(u16, e + 0x318) = 0xE;
    ch_step_anim(e, (CHILD_FLAGS(e) & 8) ? 0x10 : 0xF, 0x10);
}

/* 801020F4 (e): action 18 (animation 2), a random turn (+0x35C) and the
 * work's step 5. */
void n_children_EventFrame(void) {
    FRAME(0x18);
    const u32 e = A0;
    GV(u16, e + 0x318) = 0x12;
    ch_step_anim(e, 2, 0x10);
    const s32 r = (s32)GCALL0(F_RANDOM);
    GV(s32, e + 0x35C) = ((r % 30) << 12) / 360 - 0xAA;
    GV(u16, CH) = 5;
}

/* 8010219C (e): hidden up high (1000-1199 above), action 19 with a
 * shadow, a random spin, a timer of 3000 and a wait (0-74). */
void n_children_ScriptEnd(void) {
    FRAME(0x20);
    const u32 e = A0;
    ch_step_anim(e, 0, 0x10);
    const u32 m = GV(u32, e + 0x8BC);
    GV(u8, e) = 0;
    GV(u16, m + 0xD4) = 1;
    GV(u16, e + 0x318) = 0x13;
    s32 r = (s32)GCALL0(F_RANDOM);
    GV(s32, e + 0x350) = 1;
    GV(s32, e + 0x19C) = GV(s32, e + 0x19C) - 1000 - r % 200;
    n_children_ShadowNew();
    GV(u16, CH + 0xE) = (u16)V0;
    r = (s32)GCALL0(F_RANDOM);
    GV(u32, e + 0x360) = (u32)(r >> 2) & 0xFFF;
    GV(u32, e + 0x364) = 0xBB8;
    r = (s32)GCALL0(F_RANDOM);
    GV(u16, CH + 2) = (u16)(r % 75);
    GV(u32, e + 0x894) = 0;
}

/* 801022A4 (e): action 20, the work's wait 8. */
void n_children_CallLott(void) {
    const u32 e = A0;
    GV(u16, e + 0x318) = 0x14;
    GV(u16, CH + 2) = 8;
}

/* 801023A0 (e): back in play: full size, action 0 state 0, reset,
 * standing, health from the type, shown (in stage 5 by its model). */
void n_children_Reappear(void) {
    FRAME(0x18);
    const u32 e = A0;
    GV(u32, e + 0x178) = 0x1000;
    GV(u32, e + 0x174) = 0x1000;
    GV(u32, e + 0x170) = 0x1000;
    GV(u16, e + 0x318) = 0;
    GV(u16, e + 0x316) = 0;
    A0 = e;
    n_children_Reset();
    EN_FLAGS(e) &= 0xFFFE7FF8u;
    ch_step_anim(e, 0, 0x10);
    GV(u16, e + 0x31E) = 4;
    GV(u16, e + 0x31E) = (u16)GCALL2(0x800829D8u, e, 2);
    GCALL1(0x80073C0Cu, e);
    if (g_stageNo == 5) {
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
    } else {
        if (GV(u8, e + 0x28) != 0) {
            for (s32 j = 0;; ) {
                GV(u8, e + (u32)j) = 1;
                j++;
                if (!(j < (s32)GV(u8, e + 0x28))) break;
                LOOP_POLL(0x8010244Cu);
            }
        }
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
    }
    GV(u16, e + 0x316) = 0;
    GV(u32, e + 0x8B4) = 0;
}

/* 80102484 (e): reappears (action 24) at one of five places on either
 * side (x +-3000) at least 8000 from the player, if no other child is
 * close; four tries. */
void n_children_ScriptLift(void) {
    FRAME(0x30);
    const u32 e = A0;
    s32 x = 0, z = 0;
    s32 tries = 0;
    for (;; ) {
        s32 r = (s32)GCALL0(F_RANDOM);
        z = GV(s16, 0x80106410u + (u32)(r % 5) * 2);
        r = (s32)GCALL0(F_RANDOM);
        if (r & 0x800) { x = -0xBB8; GV(u16, e + 0x1C6) = 0xC00; }
        else { x = 0xBB8; GV(u16, e + 0x1C6) = 0x400; }
        s32 d = z - PLAYER_PREV_Z;
        if (d < 0) d = -d;
        if (!(d < 8000)) {
            u32 en = GV(u32, 0x800AB510);
            s32 j = 0;
            for (;; ) {
                if (j != (s32)GV(u8, e + 0x314) && GV(u8, e + 0x315) == 0x1E && GV(u8, e + 1) != 0) {
                    s32 dz = GV(s32, en + 0x1A0) - z;
                    if (dz < 0) dz = -dz;
                    if (dz < 3800) {
                        s32 dx = GV(s32, en + 0x198) - x;
                        if (dx < 0) dx = -dx;
                        if (dx < 2500) break;
                    }
                }
                j++;
                en += 0x8C4;
                if (!(j < 7)) break;
                LOOP_POLL(0x801025D0u);
            }
            if (j == 7) break;
        }
        tries++;
        if (!(tries < 4)) break;
        LOOP_POLL(0x801025ECu);
    }
    if (tries == 4) return;
    GV(s32, e + 0x198) = x;
    GV(s32, e + 0x1A0) = z;
    A0 = e;
    n_children_Reappear();
    GV(u16, e + 0x318) = 0x18;
    ch_step_anim(e, 2, 0x10);
}

/* 8010267C (e): every 4th frame, catching up with the player: in the
 * stretch past z 0x16B35 put somewhere along the far slope; else behind
 * the player (70-79 steps back, turned up to 90 degrees off) with room
 * to stand, past z 0x14C07. Then on again: seen, its area, one fewer
 * left behind. */
void n_children_CatchUp2(void) {
    FRAME(0x38);
    const u32 e = A0;
    const u32 c = GV(u32, e + 0x364) + 1;
    GV(u32, e + 0x364) = c;
    if (c & 3) return;
    if ((u32)(GV(s32, 0x800A8658) - 0x16B35) < 0x2935u) {
        const s32 r = (s32)GCALL0(F_RANDOM);
        const s32 m = r % 2194;
        const s32 v = (m * 1471) / 2194;
        GV(s32, e + 0x19C) = -0xCE4;
        GV(s32, e + 0x198) = m + 0x2401;
        GV(s32, e + 0x1A0) = 0x180E2 - v;
        A0 = e;
        n_children_Reappear();
        CHILD_FLAGS(e) |= 0x400;
    } else {
        GV(u16, e + 0x1C8) = 0;
        GV(u16, e + 0x1C4) = 0;
        s32 r = (s32)GCALL0(F_RANDOM);
        const u32 pl = 0x800A85C0u;
        GV(u16, e + 0x1C6) = (u16)((GV(u16, pl + 0x46) + ((u32)(r >> 2) & 0x7FF) - 0x400) & 0xFFF);
        GCALL3(F_ROT_STEP, EN_ROT(e), sp + 0x10, (u32)-100);
        r = (s32)GCALL0(F_RANDOM);
        const s32 k = r % 10 + 0x46;
        GV(s32, e + 0x198) = ch_mul(GS(s32, sp + 0x10), k) + GV(s32, pl + 0x18);
        GV(s32, e + 0x19C) = GV(s32, pl + 0x1C) - 500;
        const s32 yaw = GV(s16, e + 0x1C6);
        const s32 z = ch_mul(GS(s32, sp + 0x18), k) + GV(s32, pl + 0x20);
        GV(s32, e + 0x1A0) = z;
        if (!(0x14C07 < z)) return;
        s32 t = 0;
        for (;; ) {
            if ((s32)children_call(n_children_WallAhead, e, 1, 0) != -1) break;
            t++;
            GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + 0x400) & 0xFFF);
            if (!(t < 4)) break;
            LOOP_POLL(0x80102878u);
        }
        if (t == 4) return;
        if ((s32)children_call(n_children_CrossedWall, 0x800A85D8u, e + 0x198, 0) != -1) return;
        GV(u16, e + 0x1C6) = (u16)((yaw + 0x800) & 0xFFF);
        A0 = e;
        n_children_Reappear();
    }
    EN_FLAGS(e) |= 0x8000;
    GCALL1(0x8007F4F4u, e);
    A0 = e;
    n_children_FindArea();
    GV(u16, 0x8010667C + 2) = (u16)(GV(u16, 0x8010667C + 2) - 1);
}

/* 80102904 (e): every 4th frame, catching up: put somewhere round the
 * player (a random direction, nearer when ahead of them), on the slope,
 * facing past them, if there's room and it's short of z 0x14C07; back in
 * play, tracked, one fewer to come back. */
void n_children_CatchUp(void) {
    FRAME(0x38);
    const u32 e = A0;
    const u32 c = GV(u32, e + 0x364) + 1;
    GV(u32, e + 0x364) = c;
    if (c & 3) return;
    GS(u16, sp + 0x14) = 0;
    GS(u16, sp + 0x10) = 0;
    s32 r = (s32)GCALL0(F_RANDOM);
    u32 a;
    if (r & 0x80) {
        r = (s32)GCALL0(F_RANDOM);
        a = (u32)(r % 1800 - 900);
    } else {
        r = (s32)GCALL0(F_RANDOM);
        a = (u32)(r >> 2);
    }
    u32 off = a & 0xFFF;
    const u32 pl = 0x800A85C0u;
    GS(u16, sp + 0x12) = (u16)((GV(u16, pl + 0x46) + off) & 0xFFF);
    GCALL3(F_ROT_STEP, sp + 0x10, sp + 0x18, (u32)-100);
    const int side = (u32)(off - 900) < 0x8F9u;
    s32 k;
    if (side) { r = (s32)GCALL0(F_RANDOM); k = r % 20 + 0x1E; }
    else { r = (s32)GCALL0(F_RANDOM); k = r % 4 + 0x50; }
    const s32 dx = ch_mul(GS(s32, sp + 0x18), k);
    const s32 dz = ch_mul(GS(s32, sp + 0x20), k);
    GS(u32, sp + 0x1C) = GV(u32, pl + 0x1C);
    GS(s32, sp + 0x18) = dx + GV(s32, pl + 0x18);
    const s32 z = dz + GV(s32, pl + 0x20);
    GS(s32, sp + 0x20) = z;
    if (0x14C07 < z) return;
    if ((s32)children_call(n_children_CrossedWall, pl + 0x18, sp + 0x18, 0) != -1) return;
    GV(u32, e + 0x198) = GS(u32, sp + 0x18);
    children_call(n_children_HeightAt, e, GS(u32, sp + 0x20), 0);
    GV(u32, e + 0x1A0) = GS(u32, sp + 0x20);
    u16 yaw;
    if (side) {
        off = (u32)((s32)GS(s16, sp + 0x12) - (s32)GV(s16, pl + 0x46)) & 0xFFF;
        yaw = (s32)off < 2048 ? (u16)(GS(u16, sp + 0x12) - 0x270) : (u16)(GS(u16, sp + 0x12) + 0x270);
    } else {
        yaw = (u16)(GS(u16, sp + 0x12) + 0x800);
    }
    GV(u16, e + 0x1C6) = yaw & 0xFFF;
    A0 = e;
    n_children_Reappear();
    GV(u32, e + 0x894) = 0x80101A2Cu;
    A0 = e;
    n_children_TrackPut();
    A0 = e;
    n_children_FindArea();
    GCALL1(0x8007F4F4u, e);
    GV(u16, 0x8010667C) = (u16)(GV(u16, 0x8010667C) - 1);
}

/* 80104778 (e): ducking: speed 9 at the event 3 ahead; at the next,
 * gone if dead, else on ducking (children_DuckB). */
void n_children_DuckStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (children_call(n_children_AnimEvent, e, 1, 3)) GCALL2(FN_EN_CUE, e, 9);
    if (!children_call(n_children_AnimEvent, e, 1, 1)) return;
    if (EN_HP(e) <= 0) children_call(n_children_StartVanish, e, 0, 0);
    else children_call(n_children_DuckB, e, 0, 0);
}

/* Empty handlers. */
void n_children_Nop1(void) {}
void n_children_Nop2(void) {}
void n_children_Nop3(void) {}
void n_children_Nop4(void) {}
void n_children_Nop5(void) {}
void n_children_Nop6(void) {}
void n_children_Nop7(void) {}
void n_children_Nop8(void) {}

/* 801047FC (e): at the animation's event, walk on (0x10). */
void n_children_WalkOn(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (children_call(n_children_AnimEvent, e, 1, 2)) children_call(n_children_StartWalk, e, 0x10, 0);
}

/* 80104994 (e): dodging sideways (a quarter turn off its facing, the way
 * flag 0x10 says) at 83 a frame; each event (unless already counted,
 * +0x360 bit 7) uses up a step of +0x360, and with none left it ducks
 * (or is gone if dead). */
void n_children_DodgeStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (!children_call(n_children_AnimEvent, e, 1, 2)) {
        GV(u32, e + 0x360) &= 0xFFFFFF7Fu;
    } else {
        const u32 f = GV(u32, e + 0x360);
        if (!(f & 0x80)) {
            GV(s32, e + 0x360) = (s32)f - 1;
            if ((s32)f - 1 < 0) {
                if (EN_HP(e) <= 0) children_call(n_children_StartVanish, e, 0, 0);
                else children_call(n_children_DuckB, e, 0, 0);
                return;
            }
        }
        GV(u32, e + 0x360) |= 0x80;
    }
    const u16 yaw = GV(u16, e + 0x1C6);
    const s16 keep = GV(s16, e + 0x1C6);
    GV(u16, e + 0x1C6) = (u16)(((CHILD_FLAGS(e) & 0x10) ? yaw - 0x400 : yaw + 0x400) & 0xFFF);
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x53);
    GV(u16, e + 0x1C6) = (u16)keep;
}

/* 80104E6C (e): chasing the player: close, faced and seen, it calls out;
 * a wall in the way, round it; else turning to them (or its own turn
 * when far) and on at 160. */
void n_children_ChaseStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    if ((u32)EN_DIST(e) < 0xBB8u && children_call(n_children_NotFacing, e, 0, 0) == 0 &&
        children_call(n_children_PlayerInCone, e, 0, 0) != 0) {
        children_call(n_children_StartCall, e, 0, 0);
        return;
    }
    if (children_call(n_children_WallToPlayer, e, 0, 0) != 0) {
        const u32 w = children_call(n_children_WallAhead, e, 2, 0);
        if (w != (u32)-1) {
            children_call4(n_children_SteerAroundWall, e, 0x71, 1, w);
            GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xA0);
            return;
        }
    }
    GS(u32, sp + 0x10) = 0;
    if ((u32)EN_DIST(e) < 0xBB8u) children_call4(n_children_TurnTo, e, 0, 0x20, 0);
    else children_call4(n_children_TurnTo, e, 3, 0x20, GV(u32, e + 0x35C));
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xA0);
}

/* 80104F64 (e): hanging over the player (stage 5's ledge): its parts
 * hidden once; too far or below them, left behind; else turned to them,
 * its swing timer (180 frames), and its shadow following its swinging
 * place, written to its tracking record; within 1000 of the player when
 * it can, it calls out and drops its shadow. */
void n_children_HangStep(void) {
    FRAME(0x70);
    const u32 e = A0;
    if (GV(u8, e) == 1 && GV(u8, e + 0x28) != 0) {
        for (s32 j = 0;; ) {
            GV(u8, e + (u32)j) = 0;
            j++;
            if (!(j < (s32)GV(u8, e + 0x28))) break;
            LOOP_POLL(0x80104FB0u);
        }
    }
    if (!((u32)EN_DIST(e) < 0x2711u) || GV(s32, 0x800A85DC) - 1000 < GV(s32, e + 0x19C)) {
        children_call(n_children_LeftBehind, e, 0, 0);
        GV(u16, e + 0x31E) = 0xFFFF;
        GV(u16, 0x8010667C + 2) = (u16)(GV(u16, 0x8010667C + 2) + 1);
        return;
    }
    GS(u32, sp + 0x10) = 0;
    children_call4(n_children_TurnTo, e, 0, 4, 0);
    {
        const u32 w = CH;
        const u16 c = (u16)(GV(u16, w + 2) + 1);
        GV(u16, w + 2) = c;
        if (!((s16)c < 181)) {
            GV(u16, w + 2) = 0;
            GV(u32, e + 0x364) = 0xBB8;
        }
    }
    const s32 sh = GV(s16, CH + 0xE);
    if (sh <= 0) return;
    const u32 q = EFFECTS + (u32)sh * EFFECT_SIZE;
    if (!(GV(s16, CH + 2) < 150)) { GV(u16, q + 0x1C) &= 0xFFFB; return; }
    GV(u16, q + 0x1C) |= 4;
    GV(u16, q + 0x10) = (u16)(GV(s32, e + 0x198) / 4);
    GV(u16, q + 0x12) = (u16)(GV(u16, e + 0x19C) - 0x5DC);
    GV(u16, q + 0x18) = (u16)(GV(s32, e + 0x1A0) / 16);
    s32 d = EN_DIST(e) - 500;
    GV(u32, e + 0x360) += 0x40;
    if (!(d < 7001)) d = 0x1B58;
    const s32 cur = GV(s32, e + 0x364);
    if (cur < d) { if (!(d - cur < 21)) GV(s32, e + 0x364) = cur + 20; }
    else { if (!(cur - d < 21)) GV(s32, e + 0x364) = cur - 20; }
    for (u32 k = 0; k < 0x20; k += 4) GS(u32, sp + 0x40 + k) = GV(u32, 0x80065B90 + k);
    const s32 sn = (s32)GCALL1(0x80029FF8u, GV(u32, e + 0x360) & 0xFFF);
    GCALL2(0x8002ACF8u, (u32)((GV(s16, e + 0x1C6) + sn / 8) & 0xFFF), sp + 0x40);
    GS(u16, sp + 0x18) = 0;
    GS(u16, sp + 0x1A) = 0;
    GS(u16, sp + 0x1C) = (u16)(0u - GV(u16, e + 0x364));
    GCALL3(0x8002A5B8u, sp + 0x40, sp + 0x18, sp + 0x20);
    GV(u16, q + 0x22) = (u16)((GV(s32, e + 0x198) + GS(s32, sp + 0x20)) / 4);
    {
        const u32 t = CH_TRACK + (u32)GV(s32, e + 0x354) * 12;
        GV(u16, q + 0x24) = GV(s16, t) == 1 ? GV(u16, t + 4) : GV(u16, 0x800A85DC);
    }
    GV(u16, q + 0x26) = (u16)((GV(s32, e + 0x1A0) + GS(s32, sp + 0x28)) / 16);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 2) = (u16)(GV(u16, e + 0x198) + GS(u16, sp + 0x20));
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 6) = (u16)(GV(u16, e + 0x1A0) + GS(u16, sp + 0x28));
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12 + 8) = GV(u16, e + 0x1C6);
    GV(u16, CH_TRACK + (u32)GV(s32, e + 0x354) * 12) = 0;
    GS(s32, sp + 0x30) = (s32)GV(s16, q + 0x22) << 2;
    GS(u32, sp + 0x34) = GV(u32, 0x800A8618 + 0x3C);
    GS(s32, sp + 0x38) = (s32)GV(s16, q + 0x26) << 4;
    if (!(EN_FLAGS(e) & 0x40)) return;
    if (!((s32)GCALL2(0x8007BDDCu, 0x800A8650u, sp + 0x30) < 1001)) return;
    children_call(n_children_StartCall, e, 0, 0);
    GV(u16, q + 0x1C) = 1;
    GV(u16, CH + 0xE) = 0xFFFF;
}

/* 801053B0 (e): waiting its turn; when the work's wait runs out, left
 * behind. */
void n_children_WaitLeft(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u16 c = (u16)(GV(u16, CH + 2) - 1);
    GV(u16, CH + 2) = c;
    if ((s16)c > 0) return;
    GV(u16, e + 0x31E) = 0xFFFF;
    children_call(n_children_LeftBehind, e, 0, 0);
    GV(u16, 0x8010667C + 2) = (u16)(GV(u16, 0x8010667C + 2) + 1);
}

/* 80105414 (e): on the stairs (until event 0xAC): a step sound at the
 * event; near the top or bottom (by its facing) it calls the other
 * child, in the stretch before it now and then (1 in 12); else on at
 * 160. Then its zone check. */
void n_children_StairStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (GCALL2(FN_FLAG_TEST, 0x80062FC0u, 0xAC)) return;
    if (children_call(n_children_AnimEvent, e, 1, 1)) GCALL3(FN_EN_ANIM_SOUND, e, 1, 0);
    int call = 0, maybe = 0;
    GV(u32, e + 0x8B4) = 1;
    const s32 z = GV(s32, e + 0x1A0);
    if (GV(s16, e + 0x1C6) < 2048) {
        if (z < 1000) call = 1;
        else if (z < 1500) maybe = 1;
    } else {
        if (!(z < -1999)) call = 1;
        else if (!(z < -2499)) maybe = 1;
    }
    if (maybe) {
        const s32 r = (s32)GCALL0(F_RANDOM);
        if (r % 12 == 0) call = 1;
    }
    if (call) children_call(n_children_CallOther, e, 0, 0);
    else GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xA0);
    children_call(n_children_ZoneCheck, e, 0, 0);
}

/* 80105860 (e): stops in the box round x 0 (+-1199); else on at 160. */
void n_children_BoxStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if ((u32)(GV(s32, e + 0x198) + 0x4AF) < 0x95Fu) children_call(n_children_Stop, e, 0, 0);
    else GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xA0);
}

/* 80105914 (e): active (state 1). */
void n_children_SetActive(void) {
    GV(u16, A0 + 0x316) = 1;
}

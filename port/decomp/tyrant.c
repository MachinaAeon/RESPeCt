/* The Tyrant, "Mr. X" (enemy program ENEMPROG 58, loaded in enemy slot B
 * at 0x80100000). Identified by how it looks in the area scenarios that
 * load it (area26: stage 12 room 5, area28 and area29: stage 11, area31
 * and area32: stage 2: the giant in the long coat) and by what the code
 * does: it strides after the player round the walls, punches and swings
 * (grabbing the player), sidesteps when they run past, staggers under
 * heavy fire and, in the scripted stages, walks set paths. Its face is
 * animated by a filter over recent "morph" samples (tyrant_MorphFilter).
 *
 * tyrant_Update (0x80105270) runs every frame for each one: it picks the
 * work block, the first time sets up (tyrant_Setup), runs the stage's
 * check (tyrant_StageCheck), counts animation frames, runs the state's
 * handler (0x80105F1C; state 1, tyrant_StateActive, runs the action's
 * handler from 0x80105EC0), filters the morph weights, takes the hits
 * (tyrant_OnHit), and when the player dies holds them in front of it.
 * The action handlers act by what it is doing (TW_MODE: 0 / 1 walking, 2
 * attacking, 7 / 8 the player dead, 10 dying, ...), through jump tables
 * in the overlay's first words.
 *
 * Each one has a 0x1E8-byte work block (0x80105F30 + slot * 0x1E8; the
 * current one's address is kept at 0x801066D0, see TW_*). Animations are
 * started like the Cerberus' (en_start_anim), also restarting the morph
 * sampling (+0x1E4).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_tyrant_MorphFilter(void);
void n_tyrant_MorphPush(void);
void n_tyrant_MorphPick(void);
void n_tyrant_PlayerFiring(void);
void n_tyrant_Grab(void);
void n_tyrant_PlayerInCone(void);
void n_tyrant_WallDist(void);
void n_tyrant_CrossedWall(void);
void n_tyrant_WallAhead(void);
void n_tyrant_Wander(void);
void n_tyrant_TurnTo(void);
void n_tyrant_NotFacing(void);
void n_tyrant_WallToPlayer(void);
void n_tyrant_SetPartsDir(void);
void n_tyrant_AnimEvent(void);
void n_tyrant_Anim(void);
void n_tyrant_CanCharge(void);
void n_tyrant_PlayerSide(void);
void n_tyrant_Steer(void);
void n_tyrant_LiftBy(void);
void n_tyrant_Landed(void);
void n_tyrant_ToPoint(void);
void n_tyrant_LungeStep(void);
void n_tyrant_Mode7(void);
void n_tyrant_WanderMode(void);
void n_tyrant_PounceStep(void);
void n_tyrant_Mode13(void);
void n_tyrant_DropStep(void);
void n_tyrant_DieAct(void);
void n_tyrant_AttackAct(void);
void n_tyrant_RoarAct(void);
void n_tyrant_Stage16Drop(void);
void n_tyrant_Stage6Side(void);
void n_tyrant_Stage11Room(void);
void n_tyrant_Stage5Zone(void);
void n_tyrant_ScriptCheck(void);
void n_tyrant_PickAttack(void);
void n_tyrant_WalkStep(void);
void n_tyrant_Standoff(void);
void n_tyrant_IdleAct(void);
void n_tyrant_WalkAct(void);
void n_tyrant_PunchAct(void);
void n_tyrant_Flinch1Act(void);
void n_tyrant_Flinch2Act(void);
void n_tyrant_SwingAct(void);
void n_tyrant_SlamAct(void);
void n_tyrant_LungeAct(void);
void n_tyrant_ReelAct(void);
void n_tyrant_DodgeAct(void);
void n_tyrant_OnHit(void);
void n_tyrant_JointHook(void);
void n_tyrant_Stage2Check(void);
void n_tyrant_StageCheck(void);
void n_tyrant_StateActive(void);
void n_tyrant_StateNone(void);
void n_tyrant_Setup(void);
void n_tyrant_Update(void);
void n_tyrant_Stage12Drop(void);
void n_tyrant_ScriptAct(void);
void n_tyrant_Stage12Room5(void);
void n_tyrant_Stage16Room10(void);
void n_tyrant_Stage12Check(void);
void n_tyrant_Stage15Check(void);
void n_tyrant_Stage16Check(void);
void n_tyrant_LoadSamples(void);
void n_tyrant_Init(void);

/* ---- the work block ---- */
#define TW               GV(u32, 0x801066D0)
#define TW_TURN          GV(u8, TW + 0x01)    /* steering round a wall (en_wander) */
#define TW_MODE          GV(u8, TW + 0x02)    /* what it is doing (see the top) */
#define TW_CHARGED       GV(u8, TW + 0x03)    /* tried a charge since last far off */
#define TW_STEER         GV(u8, TW + 0x04)    /* 0 turning to the player, 1 striding, 2 round a wall */
#define TW_STARTED       GV(u8, TW + 0x05)
#define TW_MORPH_HOLD    GV(u8, TW + 0x06)    /* the sub-object keeps its place */
#define TW_DODGED        GV(u8, TW + 0x07)
#define TW_STAGE_DONE    GV(u8, TW + 0x08)
#define TW_SLOT          GV(u8, TW + 0x0A)    /* which (its own slot, or slot + 2 for the copy) */
#define TW_HIT           GV(u8, TW + 0x0C)    /* hit and the player standing still */
#define TW_MORPH         GV(s16, TW + 0x0E)   /* morph entry picked this frame (-1 none) */
#define TW_TIME          GV(s16, TW + 0x14)
#define TW_FRAME         GV(s16, TW + 0x16)   /* animation frame counter */
#define TW_PREV_FRAME    GV(s16, TW + 0x18)
#define TW_ANIM_FRAME    GV(s16, TW + 0x1A)   /* last frame's animation frame */
#define TW_DAMAGE        GV(s16, TW + 0x1C)   /* damage since it last reeled */
#define TW_TICK          GV(u16, TW + 0x1E)
#define TW_SEED          GV(u16, TW + 0x20)
#define TW_YAW_OFS       GV(u16, TW + 0x24)
#define TW_SUB           GV(u32, TW + 0x28)   /* the sub-object's enemy record */
#define TW_MORPH_SET     GV(u32, TW + 0x2C)   /* the morph target set */
#define TW_MORPHS        GV(u32, TW + 0x30)   /* 16 morph entries (16 bytes: weights, period, target, sum) */
#define TW_MORPH_OUT(i)  GV(u32, TW + 0x34 + (u32)(i) * 4)
#define TW_HISTORY       GV(u32, TW + 0x1D4)  /* 16 x 40 words */
#define TW_RING          GV(u32, TW + 0x1DC)  /* 16 words */
#define TW_RING_BASE     GV(s16, TW + 0x1E0)
#define TW_RING_POS      GV(s16, TW + 0x1E2)
#define TW_SAMPLED       GV(s16, TW + 0x1E4)  /* the action's morph samples were pushed */
u32 port_work(u32 table);               /* src/banks.c: random encounters: a roomier one */
#define TYRANT_WORK_BASE port_work(0x80105F30u)
#define TYRANT_WORK_SIZE 0x1E8

#define TYRANT_ACTIONS   0x80105EC0u
#define TYRANT_STATES    0x80105F1Cu
#define TYRANT_ACT_SAMPLES 0x80105E34u        /* u8 per action: morph samples */
#define TYRANT_ACT_THRESH  0x80105E4Cu        /* per action: thresholds (u8 x n) */
#define TYRANT_SAMPLES   0x801066E0u          /* s16 */
#define TYRANT_MORPH_A   0x80105B10u          /* morph target sets */
#define TYRANT_MORPH_B   0x80105BB0u
#define TYRANT_MORPH_C   0x80105C50u
#define TYRANT_MORPH_D   0x80105CF0u
#define g_tyrantMorphQ   GA(s32, 0x800BAA38)  /* 16 queued morph entries (-1 none) */
#define g_tyrantMorphN   GV(s32, 0x800BAA78)
#define g_tyrantGrabArg  GV(s16, 0x80105904)
#define g_tyrantNoRise   GV(u8, 0x801067B0)
#define g_tyrantAmmoLeft GV(u8, 0x801067B2)
#define g_tyrantSaved    GV(u32, 0x801067B8)
#define D_800AB51C       GV(u32, 0x800AB51C)
#define g_gameMode       GV(s32, 0x800BB19C)
#define g_playerHp       GV(s16, 0x800A8584)
#define g_currentWeapon  GV(u32, 0x800A8580)   /* pointer: *it is the weapon ID */
#define g_stage          GV(s32, 0x800A866C)
#define g_room           GV(s32, 0x800B3F08)
#define g_playerZone     GV(s32, 0x800A8614)
#define g_playerAction   GV(s16, 0x800A1324)
#define g_areaTable      GV(u32, 0x800A89B0)
#define FN_EN_ANIM_SOUND 0x8008127Cu   /* (e, bank, sound) */
#define FN_EN_SET_SPEED  0x80080718u   /* (e, k) */
#define FN_TRACK_SLOT    0x80082708u   /* (e): its position-tracking slot, or < 0 */
#define FN_IN_AREA       0x80082CD0u   /* (x, z, area) */
/* translated (not reached by the scenarios) */
#define FN_TY_TO_POINT   0x8010118Cu   /* (e, point) */
#define FN_TY_STAGE2_R16 0x80103C40u
#define FN_TY_STAGE5     0x80104DB0u

static u32 ty_call(void (*f)(void), u32 a0, u32 a1, u32 a2) {
    A0 = a0; A1 = a1; A2 = a2;
    f();
    return V0;
}
static void ty_anim(u32 e, u32 anim, u32 blend) { ty_call(n_tyrant_Anim, e, anim, blend); }

/* MIPS div remainder (x / 0 leaves x). */
static s32 ty_rem(s32 x, s32 y) {
    if (y == 0) return x;
    if (x == INT32_MIN && y == -1) return 0;
    return x % y;
}

/* 80100160 (e): the morph weights: each entry's target weight (0x1000
 * for the entries queued this frame) goes into its history at the
 * current tick, and its output is the history filtered with its 40
 * weights (>> 12). */
void n_tyrant_MorphFilter(void) {
    u32 w = TW;
    u32 hist = GV(u32, w + 0x1D4), ent = GV(u32, w + 0x30);
    u32 t = GV(u16, w + 0x1E);
    for (s32 i = 15;; ) {
        GV(u32, ent + (u32)i * 16 + 8) = 0;
        i--;
        if (i < 0) break;
        LOOP_POLL(0x80100184);
    }
    for (u32 i = 0;; ) {
        s32 q = g_tyrantMorphQ[i];
        if (q != -1) {
            GV(u32, ent + ((u32)q << 4) + 8) += 0x1000;
            g_tyrantMorphQ[i] = -1;
        }
        i++;
        if (!(i < 16)) break;
        LOOP_POLL(0x801001CC);
    }
    for (u32 i = 0;; ) {
        u32 en = ent + i * 16;
        s32 rem = ty_rem((s32)t, GV(s32, en + 4));
        GV(u32, hist + i * 0xA0 + ((u32)rem << 2)) = GV(u32, en + 8);
        GV(u32, en + 0xC) = 0;
        for (u32 j = 0;; ) {
            s32 k = ((s32)t - (s32)j) % 40;
            u32 h = GV(u32, hist + ((u32)k + i * 40) * 4);
            if (h != 0) GV(u32, en + 0xC) += h * GV(u32, GV(u32, en) + j * 4);
            j++;
            if (!((s32)j < 0x28)) break;
            LOOP_POLL(0x8010028C);
        }
        GV(s32, en + 0xC) >>= 12;
        i++;
        if (!(i < 16)) break;
        LOOP_POLL(0x801002B0);
    }
    for (u32 i = 0;; ) {
        TW_MORPH_OUT(i) = GV(u32, ent + i * 16 + 0xC);
        i++;
        if (!(i < 16)) break;
        LOOP_POLL(0x801002DC);
    }
    g_tyrantMorphN = 0;
}

/* 801002F0 (first, n): push n morph samples (from 0x801066E0 + first) into
 * the ring; returns the ring position they start at. */
void n_tyrant_MorphPush(void) {
    u32 src = TYRANT_SAMPLES + A0 * 2;
    s32 n = (s32)A1;
    s16 start = TW_RING_POS;
    for (s32 i = 0; i < n; ) {
        u32 w = TW;
        GV(s32, GV(u32, w + 0x1DC) + (u32)(s32)GV(s16, w + 0x1E2) * 4) = GV(s16, src);
        GV(u16, w + 0x1E2) += 1;
        if (GV(s16, w + 0x1E2) >= 0x10) GV(u16, w + 0x1E2) = 0;
        i++;
        src += 2;
        if (!(i < n)) break;
        LOOP_POLL(0x80100370);
    }
    GV(u16, TW + 0x1E4) += 1;
    V0 = (u32)(s32)start;
}

/* 8010039C (e): queue the morph entry for this animation frame (the first
 * of the action's thresholds the frame reaches, counted from the ring
 * base) and set its target set. */
void n_tyrant_MorphPick(void) {
    u32 e = A0;
    u32 w = TW;
    GV(s16, w + 0xE) = -1;
    s32 act = EN_ACTION(e);
    u32 th = GV(u32, TYRANT_ACT_THRESH + (u32)act * 4);
    u32 n = GV(u8, TYRANT_ACT_SAMPLES + (u32)act);
    if (n != 0) {
        s32 f = GV(s16, w + 0x16);
        for (u32 i = 0;; ) {
            if (!((s32)(GV(u8, th + i) >> 1) < f)) {
                GV(u16, w + 0xE) = (GV(u16, w + 0x1E0) + i) & 0xF;
                i = n;
            }
            i++;
            if (!((s32)i < (s32)n)) break;
            LOOP_POLL(0x80100420);
        }
    }
    s32 m = TW_MORPH;
    if (m >= 0) {
        g_tyrantMorphQ[g_tyrantMorphN] = m;
        g_tyrantMorphN += 1;
    }
    w = TW;
    u32 en = GV(u32, w + 0x30) + ((u32)(s32)GV(s16, w + 0xE) << 4);
    if (GV(u32, en) != GV(u32, w + 0x2C)) GV(u32, en) = GV(u32, w + 0x2C);
}

/* 8010049C (): 0 when the player fires a weapon of type 7 or 8 (with ammo,
 * by pad type: the button or, with the mouse, the reticle on screen);
 * else 1. */
void n_tyrant_PlayerFiring(void) {
    u32 r;
    if (GV(s16, g_currentWeapon + 2) <= 0 && g_tyrantAmmoLeft == 0) { V0 = 1; return; }
    u32 pad = GV(u32, 0x80062E38);
    if (pad == 0x200000) {
        r = 1;
        if (GV(u8, 0x80062E40) != 0 && GV(s32, 0x80062DDC) >= 0) r = GV(u32, 0x80062DE0) >> 31;
    } else if ((s32)pad > 0x200000) {
        r = 1;
        if (pad == 0x400000) r = GV(u8, 0x80062E40) == 0;
    } else {
        r = 1;
        if (pad == 0x80000) r = GV(u8, 0x80062E40) == 0;
    }
    if (r == 0) {
        s32 wid = GV(s16, g_currentWeapon);
        r = wid < 9 ? (u32)(wid < 7) : 1;
    }
    V0 = r;
}

/* 8010057C (e, arg): grab the player (argument kept at 0x80105904) if the
 * game allows it. */
void n_tyrant_Grab(void) {
    FRAME(0x20);
    u32 e = A0, arg = A1;
    if (g_gameMode != 1 || ep_grabLock != 0 || ep_grabLock2 != 0) return;
    gcall(FN_EN_SET_SPEED, e, 0, 0, 0);
    g_tyrantGrabArg = (s16)arg;
    gcall(FN_EN_GRAB_PLAYER, e, 6, 0, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 80100604 (e, half): is the player within yaw +-half of e? */
void n_tyrant_PlayerInCone(void) {
    FRAME(0x50);
    u32 e = A0;
    V0 = en_point_in_cone(sp + 0x30, sp + 0x20, sp + 0x10, e, (s32)A1, 100, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z);
}

/* 80100718 (e, wall): its distance to wall `wall`. */
void n_tyrant_WallDist(void) {
    FRAME(0x38);
    u32 e = A0;
    u32 w = GV(u32, EP_WALLS_N + 4) + (A1 << 4);
    GS(u32, sp + 0x10) = GV(u32, w + 0);
    GS(u32, sp + 0x18) = GV(u32, w + 4);
    GS(u32, sp + 0x20) = GV(u32, w + 8);
    GS(u32, sp + 0x28) = GV(u32, w + 12);
    V0 = gcall(FN_LINE_DIST, sp + 0x10, sp + 0x20, EN_POS(e), 0);
}

/* 80100774 (from, to): the first wall the path crosses from its front,
 * or -1. */
void n_tyrant_CrossedWall(void) {
    FRAME(0x40);
    V0 = (u32)en_crossed_segment_poll(A0, A1, GV(u32, EP_WALLS_N + 4), GV(u8, EP_WALLS_N), 16, 1, 0x801008EC);
}

/* 8010091C (e, k): the wall within k x 1000 ahead, or -1. */
void n_tyrant_WallAhead(void) {
    FRAME(0x30);
    V0 = en_wall_ahead(sp + 0x10, A0, A1, 0x80100774u);
}

/* 801009F8 (e, k, turn): steer round the wall ahead (en_wander). */
void n_tyrant_Wander(void) {
    FRAME(0x30);
    V0 = (u32)en_wander(A0, A1, A2, TW, 0x8010091Cu, 0x80100718u);
}

/* 80100C1C (e, dist): turn 0x30 towards the player (en_turn_to). */
void n_tyrant_TurnTo(void) {
    FRAME(0x40);
    V0 = en_turn_to(sp, A0, A1, 0x30, 0x80100604u);
}

/* 80100D68 (e): 1 unless it and the player face each other. */
void n_tyrant_NotFacing(void) {
    V0 = en_not_facing(A0, 0x47D, 0x707);
}

/* 80100D9C (e): is there a wall between it and the player? */
void n_tyrant_WallToPlayer(void) {
    FRAME(0x18);
    V0 = (s32)ty_call(n_tyrant_CrossedWall, EN_POS(A0), PLAYER_POS_ADDR, 0) != -1;
}

/* 80100DC8 (e, dir): play every animated part in direction dir (+0xD),
 * restarting (+0x10). */
void n_tyrant_SetPartsDir(void) {
    u32 e = A0;
    s32 n = EN_NPARTS(e);
    for (s32 i = 0; i < n; ) {
        u32 p = EN_ANIMPART(e, i);
        GV(u8, p + 0xD) = (u8)A1;
        GV(u16, EN_ANIMPART(e, i) + 0x10) = 0;
        i++;
        if (!(i < n)) break;
        LOOP_POLL(0x80100DFC);
    }
}

/* 80100E0C (e, part, k): the animation event bit (en_anim_event). */
void n_tyrant_AnimEvent(void) {
    V0 = en_anim_event(A0, A1, A2);
}

/* 80100ED0 (e, anim, blend): start an action / animation (and the morph
 * sampling). */
void n_tyrant_Anim(void) {
    GV(s16, TW + 0x1E4) = 0;
    en_start_anim(A0, A1, A2);
    V0 = 1;
}

/* 80100F10 (e): charge now? Once per approach, within 6000, a quarter of
 * the time, seeing the player in its cone, not already striding (parts'
 * direction 0x10). */
void n_tyrant_CanCharge(void) {
    FRAME(0x18);
    u32 e = A0;
    V0 = 0;
    if (TW_CHARGED != 0) return;
    TW_CHARGED = 1;
    if (!((u32)EN_DIST(e) < 0x1771)) return;
    int ok = (s32)en_rand() % 100 < 0x19;
    V0 = 0;
    if (!ok) return;
    if (!(EN_FLAGS(e) & EF_SEES)) return;
    if (GV(s8, EN_ANIMSTATE(e) + 0xD) == 0x10) return;
    V0 = ty_call(n_tyrant_PlayerInCone, e, 0x71, 0);
}

/* 80100FE8 (e): which side of its facing the player is: 0 straight, 1, 2. */
void n_tyrant_PlayerSide(void) {
    FRAME(0x30);
    u32 e = A0, v = sp + 0x10;
    gcall(F_ROT_STEP, EN_ROT(e), v, (u32)-100, 0);
    MEM_W32(v + 0, MEM_R32(v + 0) + (u32)EN_X(e));
    MEM_W32(v + 4, MEM_R32(v + 4) + (u32)EN_Y(e));
    MEM_W32(v + 8, MEM_R32(v + 8) + (u32)EN_Z(e));
    s32 s = (s32)gcall(FN_LINE_SIDE, EN_POS(e), v, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z);
    V0 = s == 0 ? 0 : s > 0 ? 1 : 2;
}

/* 80101088 (e): steer when a wall is between it and the player: turn to
 * them, stride on until a wall is ahead, then round it. */
void n_tyrant_Steer(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (TW_STEER) {
    case 0:
        if (!ty_call(n_tyrant_TurnTo, e, 0, 0)) TW_STEER += 1;
        return;
    case 1:
        if ((s32)ty_call(n_tyrant_WallAhead, e, 2, 0) == -1) return;
        TW_STEER = ty_call(n_tyrant_PlayerInCone, e, 0x38E, 0) ? 2 : 0;
        return;
    case 2:
        if ((s32)ty_call(n_tyrant_Wander, e, 1, 0x38) == -1) TW_STEER = 1;
        return;
    }
}

/* 80101228 (e): stage 6's scripted walk: 1 to act freely (other stages;
 * once dead it collapses), 0 while it walks its path (by the player's
 * zone and position, which part of the path: TW_SLOT). */
void n_tyrant_ScriptCheck(void) {
    FRAME(0x18);
    u32 e = A0;
    if (g_stage != 6) { V0 = 1; return; }
    if (EN_HP(e) <= 0) {
        TW_MODE = 0xA;
        ty_anim(e, 9, 0x10);
        V0 = 1;
        return;
    }
    int free_ = 0;
    switch (TW_SLOT) {
    case 0: free_ = g_playerZone < 5; break;
    case 1: free_ = (u32)(g_playerZone - 4) < 4; break;
    case 2: free_ = !(g_playerZone < 7) && !(0x2AB34 < GV(s32, PLAYER_POS_ADDR + 8)); break;
    case 3: free_ = 0x2C04B < GV(s32, PLAYER_POS_ADDR + 8); break;
    }
    if (free_) { V0 = 1; return; }
    gcall(FN_TY_TO_POINT, e, TW_SLOT, 0, 0);
    V0 = 0;
}

/* 80101368 (e): attack (mode 2): 2 punch (10%), 16 lunge (10%), 5 swing
 * (40%), 11 slam (40%). */
void n_tyrant_PickAttack(void) {
    FRAME(0x18);
    u32 e = A0;
    TW_MODE = 2;
    s32 r = (s32)en_rand() % 100;
    u32 a = r < 0xA ? 2 : r < 0x14 ? 0x10 : r < 0x3C ? 5 : 0xB;
    ty_anim(e, a, 0x40);
}

/* 80101404 (e): walk (26 a frame, 52 striding): stop to aim when the
 * player fires a heavy weapon; attack when close (1500); stride when far
 * (3000), else maybe charge; up close sidestep when the player runs past;
 * steer round walls; turn to the player and keep the morphs going. */
void n_tyrant_WalkStep(void) {
    FRAME(0x28);
    u32 e = A0;
    s32 speed = -0x1A;
    int steered = 0;
    if (EN_STEP(e) == 0) {
        EN_STEP(e) += 1;
        TW_STEER = 0;
    }
    if (!ty_call(n_tyrant_ScriptCheck, e, 0, 0)) return;
    if (ty_call(n_tyrant_WallToPlayer, e, 0, 0)) {
        if (!((u32)EN_DIST(e) < 0xBB9) && GV(s8, EN_ANIMSTATE(e) + 0xD) != 0x20) {
            TW_CHARGED = 0;
            ty_call(n_tyrant_SetPartsDir, e, 0x20, 0);
        }
        ty_call(n_tyrant_Steer, e, 0, 0);
        steered = 1;
    } else {
        TW_STEER = 0;
        A0 = 0;
        n_tyrant_PlayerFiring();
        if (V0 == 0) {
            ty_anim(e, 0x13, 8);
            return;
        }
        if ((u32)EN_DIST(e) < 0x5DD && ty_call(n_tyrant_PlayerInCone, e, 0x71, 0)) {
            if (EN_FLAGS(e) & EF_SEES) ty_call(n_tyrant_PickAttack, e, 0, 0);
            return;
        }
        if (!((u32)EN_DIST(e) < 0xBB9) && GV(s8, EN_ANIMSTATE(e) + 0xD) != 0x20) {
            TW_CHARGED = 0;
            ty_call(n_tyrant_SetPartsDir, e, 0x20, 0);
        } else {
            if (TW_CHARGED == 0 && ty_call(n_tyrant_CanCharge, e, 0, 0)) {
                TW_MODE = 2;
                ty_anim(e, 0x11, 0x40);
                return;
            }
            if ((u32)EN_DIST(e) < 0xBB9) {
                if (GV(s8, EN_ANIMSTATE(e) + 0xD) != 0x10) {
                    ty_call(n_tyrant_SetPartsDir, e, 0x10, 0);
                } else if (!ty_call(n_tyrant_NotFacing, e, 0, 0) && (g_playerMoveFlags & 1)) {
                    TW_DODGED = 1;
                    u32 side = ty_call(n_tyrant_PlayerSide, e, 0, 0);
                    if (side == 1) {
                        TW_MODE = 2;
                        ty_anim(e, 5, 0x40);
                    } else if (side == 2) {
                        TW_MODE = 2;
                        ty_anim(e, 0x15, 0x40);
                    }
                }
            }
        }
    }
    if (GV(s8, EN_ANIMSTATE(e) + 0xD) == 0x20) {
        speed <<= 1;
        TW_MORPH_SET = TYRANT_MORPH_B;
    } else {
        TW_MORPH_SET = TYRANT_MORPH_A;
    }
    gcall(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)speed, 0);
    if (!steered) ty_call(n_tyrant_TurnTo, e, 0, 0);
    A0 = e;
    n_tyrant_MorphPick();
}

/* 80101708 (e): mode 2 idle: a standoff of 15 frames, then attack when
 * close (or stand), else walk on (mode 0). */
void n_tyrant_Standoff(void) {
    FRAME(0x18);
    u32 e = A0;
    s16 step = EN_STEP(e);
    if (step == 0) {
        TW_TIME = 0xF;
        EN_STEP(e) += 1;
    } else if (step != 1) {
        return;
    }
    if (TW_TIME == 0) {
        if ((u32)EN_DIST(e) < 0x5DD && ty_call(n_tyrant_PlayerInCone, e, 0x71, 0)) {
            if (EN_FLAGS(e) & EF_SEES) ty_call(n_tyrant_PickAttack, e, 0, 0);
            else ty_anim(e, 0, 0x40);
        } else {
            TW_MODE = 0;
            EN_STEP(e) = 0;
        }
    }
    TW_TIME -= 1;
}

/* An action's first frame: push its morph samples (from `first`; how many
 * by action) and reset the sub-object's offset (+0x1CC). */
static void ty_begin(u32 e, u32 first, u32 hold) {
    if (TW_SAMPLED != 0) return;
    s16 base = (s16)ty_call(n_tyrant_MorphPush, first, GV(u8, TYRANT_ACT_SAMPLES + (u32)(s32)EN_ACTION(e)), 0);
    u32 w = TW;
    GV(s16, w + 0x1E0) = base;
    GV(u32, GV(u32, w + 0x28) + 0x1CC) = 0;
    GV(u8, w + 6) = (u8)hold;
}

/* The animation hasn't moved this frame (+0x14 at +0xE)? */
static int ty_anim_still(u32 e) {
    u32 an = EN_ANIMSTATE(e);
    return GV(u16, an + 0x14) == GV(u16, an + 0xE);
}

/* Set the speed to k on reaching frame f. */
static void ty_speed_at(u32 e, s32 f, u32 k) {
    if (TW_FRAME == f && TW_PREV_FRAME != f) gcall(FN_EN_SET_SPEED, e, k, 0, 0);
}

/* 80101E24 (e): action 0, idle, by mode. */
void n_tyrant_IdleAct(void) {
    FRAME(0x20);
    u32 e = A0;
    ty_begin(e, 0, 0);
    if (ty_anim_still(e)) return;
    u32 m = TW_MODE;
    if (!(m < 0x11)) return;
    LOOP_POLL(0x80101ECC);
    switch (m) {
    case 0: TW_MODE = 1; ty_anim(e, 1, 0x40); return;
    case 2: A0 = e; n_tyrant_Standoff(); return;
    case 7: GCALL1(0x801019F4u, e); return;
    case 8: ty_anim(e, 1, 0x40); return;
    case 10: TW_MODE = 0xA; ty_anim(e, 9, 0x10); return;
    case 12: GCALL1(0x80101AA0u, e); return;
    case 13: GCALL1(0x80101BE8u, e); return;
    case 16:
        GV(u32, TW_SUB + 0x1CC) = GV(u32, e + 0x16C) + 0x50;
        GV(u16, e + 0x1C4) = 0x400;
        EN_FLAGS(e) |= 0x8002;
        return;
    }
}

/* 80101FB0 (e): action 1, walk: footsteps, by mode. */
void n_tyrant_WalkAct(void) {
    FRAME(0x20);
    u32 e = A0;
    ty_begin(e, 0, 0);
    if (ty_anim_still(e)) return;
    s32 f = TW_FRAME;
    if ((f == 0xE && TW_PREV_FRAME != f) || (f == 0x22 && TW_PREV_FRAME != f))
        gcall(FN_EN_ANIM_SOUND, e, 3, 8, 0);
    u32 m = TW_MODE;
    if (!(m < 0x10)) return;
    LOOP_POLL(0x801020AC);
    switch (m) {
    case 0: TW_MODE = 1; /* fall through */
    case 1: A0 = e; n_tyrant_WalkStep(); return;
    case 8: GCALL1(0x80101A18u, e); return;
    case 10: TW_MODE = 0xA; ty_anim(e, 9, 0x10); return;
    case 15: GCALL1(0x80101D34u, e); return;
    }
}

/* The attacks' steps: step 0 grab (arg) at frame `at` when seen (if
 * `seen`) and close (2000), on to step 1 at the animation's event (k
 * frames ahead); step 1 back to idle. */
static void ty_attack_steps(u32 e, s32 at, u32 arg, int seen, u32 k) {
    s16 step = EN_STEP(e);
    if (step == 0) {
        if (TW_FRAME == at && (!seen || (EN_FLAGS(e) & EF_SEES)) && (u32)EN_DIST(e) < 0x7D1)
            ty_call(n_tyrant_Grab, e, arg, 0);
        if (ty_call(n_tyrant_AnimEvent, e, 1, k)) EN_STEP(e) += 1;
    } else if (step == 1) {
        ty_anim(e, 0, 0x40);
    }
}

/* 80102128 (e): action 2, the punch: speed 1 and a grab at frame 28. */
void n_tyrant_PunchAct(void) {
    FRAME(0x20);
    u32 e = A0;
    ty_begin(e, 5, 0);
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 0x1C, 1);
    ty_attack_steps(e, 0x1C, 0x28, 1, 1);
    TW_MORPH_SET = TYRANT_MORPH_D;
    A0 = e;
    n_tyrant_MorphPick();
}

/* A flinch: back to walking (mode 1) at the animation's event. */
static void ty_flinch(u32 e, u32 first) {
    ty_begin(e, first, 0);
    if (ty_anim_still(e)) return;
    s16 step = EN_STEP(e);
    if (step == 0) {
        if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) EN_STEP(e) += 1;
    } else if (step == 1) {
        TW_MODE = 1;
        ty_anim(e, 1, 0x40);
    }
    TW_MORPH_SET = TYRANT_MORPH_C;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 801022A4 (e): action 3, flinching (one way). */
void n_tyrant_Flinch1Act(void) {
    FRAME(0x20);
    ty_flinch(A0, 0xD);
}

/* 801023AC (e): action 4, flinching (the other way). */
void n_tyrant_Flinch2Act(void) {
    FRAME(0x20);
    ty_flinch(A0, 0x10);
}

/* 801024B4 (e): action 5, the swing (also the sidestep's: grab at frame
 * 5, else 7 when seen): speed 1 at frame 6. */
void n_tyrant_SwingAct(void) {
    FRAME(0x20);
    u32 e = A0;
    ty_begin(e, 0x14, 0);
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 6, 1);
    s16 step = EN_STEP(e);
    if (TW_DODGED == 0) {
        if (step == 0) {
            if (TW_FRAME == 7 && (EN_FLAGS(e) & EF_SEES) && (u32)EN_DIST(e) < 0x7D1)
                ty_call(n_tyrant_Grab, e, 0xF, 0);
            if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) EN_STEP(e) += 1;
        } else if (step == 1) {
            ty_anim(e, 0, 0x40);
        }
    } else {
        if (step == 0) {
            if (TW_FRAME == 5 && (u32)EN_DIST(e) < 0x7D1) ty_call(n_tyrant_Grab, e, 0xF, 0);
            if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) EN_STEP(e) += 1;
        } else if (step == 1) {
            TW_DODGED = 0;
            ty_anim(e, 0, 0x40);
        }
    }
    TW_MORPH_SET = TYRANT_MORPH_C;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 80102A40 (e): action 11, the slam: speed 2 at frame 30, grab at 31,
 * on at the event 8 frames ahead (the sub-object let go). */
void n_tyrant_SlamAct(void) {
    FRAME(0x30);
    u32 e = A0;
    if (TW_SAMPLED == 0) {
        s16 base = (s16)ty_call(n_tyrant_MorphPush, 0x32, GV(u8, TYRANT_ACT_SAMPLES + (u32)(s32)EN_ACTION(e)), 0);
        u32 w = TW;
        GV(s16, w + 0x1E0) = base;
        GV(u32, GV(u32, w + 0x28) + 0x1CC) = 0;
        GV(u8, w + 6) = 1;
    }
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 0x1E, 2);
    s16 step = EN_STEP(e);
    if (step == 0) {
        if (TW_FRAME == 0x1F && (EN_FLAGS(e) & EF_SEES) && (u32)EN_DIST(e) < 0x7D1)
            ty_call(n_tyrant_Grab, e, 0x1E, 0);
        if (ty_call(n_tyrant_AnimEvent, e, 1, 8)) EN_STEP(e) += 1;
    } else if (step == 1) {
        GV(u16, TW_SUB + 0x1C8) = 0;
        ty_anim(e, 0, 0x40);
    }
    TW_MORPH_SET = TYRANT_MORPH_C;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 80102BF0 (e): action 16, the lunge: speed 1 at frame 7, grab at 8 (the
 * sub-object follows its model). */
void n_tyrant_LungeAct(void) {
    FRAME(0x20);
    u32 e = A0;
    if (TW_SAMPLED == 0) {
        s16 base = (s16)ty_call(n_tyrant_MorphPush, 0x3C, GV(u8, TYRANT_ACT_SAMPLES + (u32)(s32)EN_ACTION(e)), 0);
        u32 w = TW;
        GV(s16, w + 0x1E0) = base;
        GV(u32, GV(u32, w + 0x28) + 0x1CC) = GV(u32, e + 0x16C) + 0x50;
        GV(u8, w + 6) = 0;
    }
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 7, 1);
    ty_attack_steps(e, 8, 0x14, 1, 1);
    TW_MORPH_SET = TYRANT_MORPH_C;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 80102FC8 (e): action 19, reeling (aimed at): 30 frames still, then walk
 * on. */
void n_tyrant_ReelAct(void) {
    FRAME(0x20);
    u32 e = A0;
    ty_begin(e, 0, 0);
    if (ty_anim_still(e)) return;
    s16 step = EN_STEP(e);
    if (step == 0) {
        ty_call(n_tyrant_SetPartsDir, e, 0, 0);
        TW_TIME = 0x1E;
        EN_STEP(e) += 1;
    } else if (step == 1) {
        TW_TIME -= 1;
        if (TW_TIME == -1) {
            ty_call(n_tyrant_SetPartsDir, e, 0x10, 0);
            ty_anim(e, 1, 0x80);
        }
    }
    TW_MORPH_SET = TYRANT_MORPH_C;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 8010310C (e): action 21, the swing from a sidestep the other way: speed
 * 1 at frame 6, grab at 5. */
void n_tyrant_DodgeAct(void) {
    FRAME(0x20);
    u32 e = A0;
    ty_begin(e, 0x52, 0);
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 6, 1);
    s16 step = EN_STEP(e);
    if (step == 0) {
        if (TW_FRAME == 5 && (u32)EN_DIST(e) < 0x7D1) ty_call(n_tyrant_Grab, e, 0xF, 0);
        if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) EN_STEP(e) += 1;
    } else if (step == 1) {
        TW_DODGED = 0;
        ty_anim(e, 0, 0x40);
    }
    TW_MORPH_SET = TYRANT_MORPH_C;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 8010385C (e): the shots it took (unless the sub-object is off, +0x29;
 * reeling only between animations): lose and count their damage; die at
 * 0 HP; else after 300 damage flinch by where it was hit (facing the
 * player) or now and then reel (25%, not facing). */
void n_tyrant_OnHit(void) {
    FRAME(0x20);
    u32 e = A0;
    EN_FLAGS(e) &= ~(u32)EF_SHOT;
    if (EN_HP(e) > 0 && !(EN_ACTION(e) == 0x13 && !ty_anim_still(e)) && GV(u8, TW_SUB + 0x29) != 0) {
        u32 w = TW;
        u8 parts = 0;
        if (EN_NHITS(e) >= 0) {
            for (s32 i = 0;; ) {
                u16 d = GV(u16, e + 0x330 + (u32)i * 2);
                GV(u16, e + 0x31E) = (u16)(GV(u16, e + 0x31E) - d);
                GV(u16, w + 0x1C) = (u16)(GV(u16, w + 0x1C) + GV(u16, e + 0x330 + (u32)i * 2));
                u8 p = GV(u8, e + 0x326 + (u32)i);
                if (p < 6) {
                    LOOP_POLL(0x80103944);
                    if (p == 0 || p == 2) parts |= 1;
                    else if (p == 1 || p == 3) parts |= 2;
                    else if (p == 5) parts |= 3;
                }
                i++;
                if (EN_NHITS(e) < i) break;
                LOOP_POLL(0x80103974);
            }
        }
        if (EN_HP(e) <= 0) {
            TW_MODE = 0xA;
            ty_anim(e, 9, 0x10);
            gcall(FN_EN_KILLED, e, (u32)(s32)EN_ROOMID(e), 0, 0);
        } else if (!ty_call(n_tyrant_NotFacing, e, 0, 0)) {
            if (TW_DAMAGE >= 0x12C && parts != 0) {
                u32 which;
                if (parts == 1) which = 0;
                else if (parts == 2) which = 1;
                else which = (en_rand() >> 2) & 1;
                if (which == 0) ty_anim(e, 3, 0x10);
                else if (which == 1) ty_anim(e, 4, 0x10);
                TW_DAMAGE = 0;
            }
        } else if (TW_DAMAGE >= 0x12C) {
            if ((s32)en_rand() % 100 < 0x19) {
                ty_anim(e, 7, 0x10);
                TW_DAMAGE = 0;
            }
        }
    }
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
}

/* 80103B08 (coord): the model's joint hook: its root keeps no rotation
 * (none either once dead); its joint 1 carries the sub-object (+0x28 of
 * the work block): placed at the joint (not while held, nor its height
 * while 0x801067B0 is set), turned with it, unless the sub-object has an
 * offset of its own. */
void n_tyrant_JointHook(void) {
    FRAME(0x18);
    u32 c = A0;
    u32 cur = ep_enemyCur;
    if (c == GV(u32, cur + 0x16C)) {
        GV(u32, c + 0x20) = 0;
        if (EN_HP(cur) <= 0) GV(u32, c + 0x18) = 0;
    }
    cur = ep_enemyCur;
    u32 root = GV(u32, cur + 0x16C);
    if (c == root + 0xA0) {
        u32 sub = GV(u32, TYRANT_WORK_BASE + (u32)EN_SLOT(cur) * TYRANT_WORK_SIZE + 0x28);
        if (GV(u32, sub + 0x1CC) == 0) {
            if (GV(u8, TW + 6) == 0) {
                GV(u32, sub + 0x198) = GV(u32, root + 0x88);
                GV(u32, sub + 0x1A0) = GV(u32, GV(u32, cur + 0x16C) + 0x90);
            }
            if (g_tyrantNoRise == 0) GV(u32, sub + 0x19C) = GV(u32, GV(u32, cur + 0x16C) + 0x8C);
            GV(u16, sub + 0x1C6) = (u16)(GV(u16, cur + 0x1C6) + GV(u16, TW + 0x24) + 0x400);
        } else {
            GV(u32, sub + 0x198) = 0;
            GV(u32, sub + 0x19C) = 0;
            GV(u32, sub + 0x1A0) = 0;
            GV(u16, sub + 0x1C6) = 0;
        }
        gcall(F_OBJ_MATRIX, sub + 0x180, sub + 0x170, 0, 0);
    }
    V0 = 0;
}

/* 801041F8 (e): stage 2: in room 4 keep 0x800AB51C (cleared while the
 * player is held, restored after); room 16's check. */
void n_tyrant_Stage2Check(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (g_room == 4) {
        if (ep_grabLock == 0) {
            D_800AB51C = g_tyrantSaved;
        } else if (D_800AB51C != 0) {
            g_tyrantSaved = D_800AB51C;
            D_800AB51C = 0;
        }
    } else if (g_room == 0x10) {
        GCALL1(FN_TY_STAGE2_R16, e);
    }
}

/* 80104940 (e): the stage's check (stages 2, 6, 11, 12, 15, 16): 0 to
 * skip the frame. */
void n_tyrant_StageCheck(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 s = (u32)g_stage - 2;
    if (!(s < 0xF)) { V0 = 1; return; }
    LOOP_POLL(0x80104974);
    switch (s + 2) {
    case 2: A0 = e; n_tyrant_Stage2Check(); V0 = 1; return;
    case 6: GCALL1(0x80104510u, e); return;
    case 11: GCALL1(0x80104604u, e); V0 = 1; return;
    case 12: GCALL1(0x80104778u, e); V0 = 1; return;
    case 15: GCALL1(0x801047A8u, e); V0 = 1; return;
    case 16: GCALL1(0x80104910u, e); return;
    default: V0 = 1; return;
    }
}

/* 801049FC (e): state 1, active: the action's handler. */
void n_tyrant_StateActive(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, TYRANT_ACTIONS + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 80104AB0: state 4: nothing. */
void n_tyrant_StateNone(void) {
}

/* 80105080 (e): set up: a lunge start (animation 17) goes straight to
 * mode 12; in stages 5 and 6 find its tracking slot and area, and copy
 * its work block for the copy two slots on. */
void n_tyrant_Setup(void) {
    FRAME(0x28);
    u32 e = A0;
    u32 slot = EN_SLOT(e);
    if (EN_ANIM(e) == 0x11) {
        TW_MODE = 0xC;
        ty_anim(e, 0, 0x40);
        V0 = 1;
        return;
    }
    if (!((u32)(g_stage - 5) < 2)) { V0 = 0; return; }
    s32 t = (s32)GCALL1(FN_TRACK_SLOT, e);
    GV(s32, e + 0x354) = t;
    if (t < 0) {
        GV(s32, e + 0x354) = -1;
    } else {
        u32 a = GV(u8, g_areaTable + 4);
        if (!((s32)GV(u8, g_areaTable + 5) < (s32)a)) {
            for (;;) {
                if (gcall(FN_IN_AREA, (u32)EN_X(e), (u32)EN_Z(e), a, 0)) {
                    GV(u16, e + 0x854) = (u16)a;
                    GV(u16, e + 0x856) = (u16)a;
                    break;
                }
                a++;
                if ((s32)GV(u8, g_areaTable + 5) < (s32)a) break;
                LOOP_POLL(0x8010514C);
            }
        }
    }
    if (!(EN_SLOT(e) < 3)) GV(u8, e + 0x2B) |= 2;
    u32 src = TYRANT_WORK_BASE + slot * TYRANT_WORK_SIZE;
    u32 dst = TYRANT_WORK_BASE + (slot + 2) * TYRANT_WORK_SIZE;
    for (u32 k = 0;; k += 0x10) {
        for (u32 j = 0; j < 0x10; j += 4) GV(u32, dst + k + j) = GV(u32, src + k + j);
        if (k + 0x10 == 0x1E0) break;
        LOOP_POLL(0x801051F4);
    }
    GV(u32, dst + 0x1E0) = GV(u32, src + 0x1E0);
    GV(u32, dst + 0x1E4) = GV(u32, src + 0x1E4);
    GV(u8, src + 0xA) = (u8)slot;
    GV(u8, dst + 0xA) = (u8)(slot + 2);
    V0 = 0;
}

/* 80105270 (e): every frame. */
void n_tyrant_Update(void) {
    FRAME(0x30);
    u32 e = A0;
    g_tyrantNoRise = 0;
    u32 w = TYRANT_WORK_BASE + (u32)EN_SLOT(e) * TYRANT_WORK_SIZE;
    TW = w;
    GV(u16, w + 0x24) = 0;
    if (GV(u8, w + 5) == 0) {
        GV(u8, w + 5) = 1;
        GV(u32, TW_SUB + 0x1CC) = GV(u32, e + 0x16C) + 0x50;
        gcall(F_OBJ_MATRIX, EN_OBJ(e), 0, 0, 0);
        gcall(F_OBJ_MATRIX, TW_SUB + 0x180, 0, 0, 0);
        GV(u8, TW_SUB + 0x29) = GV(u8, e + 0x29);
        A0 = e;
        n_tyrant_Setup();
        return;
    }
    if (GV(u8, w + 8) == 0) {
        A0 = e;
        n_tyrant_StageCheck();
        if (V0 == 0) return;
    }
    if ((u32)(g_stage - 5) < 2) GCALL1(FN_TY_STAGE5, e);
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x16) < GV(u16, an + 0x14)) {
        TW_FRAME = 0;
    } else {
        TW_PREV_FRAME = TW_FRAME;
        if ((s32)TW_ANIM_FRAME != (s32)GV(u16, EN_ANIMSTATE(e) + 0x14)) TW_FRAME += 1;
        TW_ANIM_FRAME = (s16)GV(u16, EN_ANIMSTATE(e) + 0x14);
    }
    GCALL1(GV(u32, TYRANT_STATES + (u32)((s32)EN_STATE(e) << 2)), e);
    A0 = e;
    n_tyrant_MorphFilter();
    TW_TICK += 1;
    if (EN_FLAGS(e) & EF_SHOT) {
        gcall(FN_EN_SET_SPEED, e, 7, 0, 0);
        A0 = e;
        n_tyrant_OnHit();
        TW_HIT = 1;
    }
    if (TW_HIT != 0) {
        if (g_playerMoveFlags & 0x3F) TW_HIT = 0;
        else if (g_playerAction == 2) GCALL1(FN_EN_HIT_POST, e);
    }
    if (g_playerHp <= 0 && TW_MODE != 7 && TW_MODE != 8) {
        u32 v = sp + 0x10;
        gcall(F_ROT_STEP, EN_ROT(e), v, (u32)-0xA, 0);
        u32 x = MEM_R32(v + 0) * 200, y = MEM_R32(v + 4) * 200, z = MEM_R32(v + 8) * 200;
        MEM_W32(v + 0, x);
        MEM_W32(v + 4, y);
        MEM_W32(v + 8, z);
        GV(u32, PLAYER_POS_ADDR + 0) = (u32)EN_X(e) + x;
        GV(u32, PLAYER_POS_ADDR + 4) = (u32)EN_Y(e) + y;
        GV(u32, PLAYER_POS_ADDR + 8) = (u32)EN_Z(e) + z;
        TW_MODE = 7;
        ty_anim(e, 0, 0x40);
    }
    TW_SEED += 1;
    g_tyrantAmmoLeft = GV(u8, g_currentWeapon + 2);
}

#define TY_SOUND_AT      0x800805F4u   /* (bank, sound, volume, volume) */
#define TY_EVENT_FLAGS2  0x80062FA0u   /* another set of flag bits */

/* 80103280 (e): stage 12's entrance, by step: 0 at the 31st frame the
 * parts played forward (step 1); 1 once it has a fall speed (TW +0x14);
 * 2 up high (above -3000): the hole in the ceiling drawn (a VRAM copy
 * 0x370,0x40 16x64 to 0x370,0), a crash, debris (0x8009A4C0), a rumble,
 * it shown full size, the marker off; 3 below -2500 the sub-object full
 * size; below -1500 the parts played back (0x10); 4 falling by the
 * speed onto the floor (a thud, step 5); 5 the fall's shake from
 * 0x80105EAC into 0x800A85DC (step 6 at its end); 5, 6 at the event
 * walk (mode 1, animation 1). */
void n_tyrant_Stage12Drop(void) {
    FRAME(0x28);
    const u32 e = A0;
    const u32 step = (u32)(s32)EN_STEP(e);
    if (step < 7) LOOP_POLL(0x801032BCu);
    switch (step) {
    case 0:
        if (TW_FRAME != 0x1F) return;
        ty_call(n_tyrant_SetPartsDir, e, 0, 0);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 1:
        if (TW_TIME == 0) return;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        /* fall through */
    case 2:
        if (!(EN_Y(e) < -0xBB8)) {
            const u32 r = sp + 0x10;
            GS(u16, r + 0) = 0x370;
            GS(u16, r + 2) = 0x40;
            GS(u16, r + 4) = 0x10;
            GS(u16, r + 6) = 0x40;
            GCALL3(0x800356E0u, r, 0x370, 0);
            GCALL1(0x80035374u, 0);
            GCALL4(TY_SOUND_AT, 6, 7, 0x7F, 0x7F);
            GCALL3(0x8009A4C0u, (u32)EN_X(e), (u32)EN_Y(e), (u32)EN_Z(e));
            GCALL4(0x800731BCu, 0xFF, 0xFF, 0x16, 9);
            GV(u32, e + 0x170) = 0x1000;
            GV(u32, e + 0x174) = 0x1000;
            GV(u32, e + 0x178) = 0x1000;
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
        /* fall through */
    case 3:
        if (!(EN_Y(e) < -0x9C4)) {
            const u32 w = TW;
            GV(u32, GV(u32, w + 0x28) + 0x170) = 0x1000;
            GV(u32, GV(u32, w + 0x28) + 0x174) = 0x1000;
            GV(u32, GV(u32, w + 0x28) + 0x178) = 0x1000;
        }
        if (!(EN_Y(e) < -0x5DC)) {
            ty_call(n_tyrant_SetPartsDir, e, 0x10, 0);
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
        /* fall through */
    case 4: {
        const s32 y = EN_Y(e) + TW_TIME;
        EN_Y(e) = y;
        if (y < 0) return;
        GCALL4(TY_SOUND_AT, 6, 6, 0x7F, 0x7F);
        EN_Y(e) = 0;
        TW_TIME = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    }
    case 5: {
        const u32 w = TW;
        const s16 t = GV(s16, w + 0x14);
        GV(s16, w + 0x14) = (s16)(t + 1);
        GV(u32, 0x800A85DC) = GV(u8, 0x80105EAC + (u32)(s32)t);
        if (GV(u8, 0x80105EAC + (u32)(s32)GV(s16, w + 0x14)) == 0) EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    }
        /* fall through */
    case 6:
        if (ty_call(n_tyrant_AnimEvent, e, 1, 2) == 0) return;
        TW_MODE = 1;
        ty_anim(e, 1, 0x10);
        return;
    }
}

/* 80103750 (e): action 22, scripted (its samples from 0x52): unless the
 * animation is still, shown: stage 12's entrance or stage 16's
 * (0x8010353C); then the morph target set 0x80105CF0 and the morph
 * entry. */
void n_tyrant_ScriptAct(void) {
    FRAME(0x20);
    const u32 e = A0;
    ty_begin(e, 0x52, 0);
    if (ty_anim_still(e)) return;
    if (EN_ALIVE(e) != 0) {
        if (g_stage == 0xC) ty_call(n_tyrant_Stage12Drop, e, 0, 0);
        else if (g_stage == 0x10) GCALL1(0x8010353Cu, e);
    }
    TW_MORPH_SET = 0x80105CF0;
    A0 = e;
    n_tyrant_MorphPick();
}

/* 80103ECC (e): stage 12 room 5's scene, until event 0x26: hidden (it,
 * the sub-object, the marker shown) in mode 0xE; then animation 0x16;
 * then once flag 0x1F of the other set is on (not with 0x800A55A2 = 4)
 * event 0x26 and a 300-frame fall (TW +0x14), else none. */
void n_tyrant_Stage12Room5(void) {
    FRAME(0x28);
    const u32 e = A0;
    if (GCALL2(FN_FLAG_TEST, ep_eventFlags, 0x26) != 0) {
        TW_STAGE_DONE = 1;
        return;
    }
    u32 w = TW;
    switch (GV(u8, w + 9)) {
    case 0:
        GV(u32, e + 0x170) = 0;
        GV(u32, e + 0x174) = 0;
        GV(u32, e + 0x178) = 0;
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
        GV(u32, GV(u32, w + 0x28) + 0x170) = 0;
        GV(u32, GV(u32, w + 0x28) + 0x174) = 0;
        GV(u32, GV(u32, w + 0x28) + 0x178) = 0;
        GV(u8, w + 2) = 0xE;
        GV(u8, TW + 9) += 1;
        return;
    case 1:
        ty_anim(e, 0x16, 0x10);
        GV(u8, TW + 9) += 1;
        return;
    case 2:
        if (GCALL2(FN_FLAG_TEST, TY_EVENT_FLAGS2, 0x1F) != 0 && GV(s16, 0x800A55A2) != 4) {
            GCALL2(FN_FLAG_SET, ep_eventFlags, 0x26);
            w = TW;
            GV(u16, w + 0x14) = 0x12C;
            GV(u8, w + 8) = 1;
        } else {
            GV(u16, TW + 0x14) = 0;
        }
        return;
    }
}

/* 80104034 (e): stage 16 room 10's scene: after event 0x6B placed at
 * 0x820,-0x970 standing (mode 0, animation 0) and done (0); else 0: the
 * player and the camera set for the scene, it and the sub-object
 * marked, animation 0x16 (0); 1 at the 30th frame event 0x6B, the
 * camera on the player, it at 0x81E facing 0, done (1). */
void n_tyrant_Stage16Room10(void) {
    FRAME(0x28);
    const u32 e = A0;
    if (GCALL2(FN_FLAG_TEST, ep_eventFlags, 0x6B) != 0) {
        EN_X(e) = 0x820;
        EN_Y(e) = 0;
        EN_Z(e) = -0x970;
        TW_MODE = 0;
        ty_anim(e, 0, 0xA0);
        TW_STAGE_DONE = 1;
        V0 = 0;
        return;
    }
    const u32 w = TW;
    const u8 s = GV(u8, w + 9);
    if (s == 1) {
        if (GV(s16, w + 0x16) == 0x1E) {
            GCALL2(FN_FLAG_SET, ep_eventFlags, 0x6B);
            GV(u32, 0x800B3EE8 + 0x10) = 0x1F4;
            GV(u32, 0x800B3EE8 + 4) = 0;
            GV(u32, 0x800B3EE8 + 0x1C) = 0x800A8618;
            GV(u16, 0x800A8606) = 0x800;
            GV(u32, e + 0x8B4) = 0;
            GV(u32, GV(u32, TW + 0x28) + 0x8B4) = 0;
            EN_X(e) = 0x81E;
            EN_YAW(e) = 0;
            GV(u8, TW + 8) = s;
        }
        V0 = 1;
        return;
    }
    if (s != 0) { V0 = 1; return; }
    GV(u32, 0x80105E4C + 0x58) = 0x80105D90;
    GV(u32, 0x80105E4C + 0x5C) = 0x80105D90;
    GV(u32, 0x800BB790 + 0x18) = 0xC80;
    GV(u32, 0x800BB790 + 0x20) = (u32)-0xBB8;
    GV(u16, 0x800BB790 + 0x46) = 0x570;
    GV(u32, 0x800BB790 + 0x1C) = 0;
    GV(u16, 0x800BB790 + 0x44) = 0;
    GV(u16, 0x800BB790 + 0x48) = 0;
    GV(u32, 0x800B3EE8 + 4) = (u32)-0xD0C;
    GV(u32, 0x800B3EE8 + 0x10) = 0x230;
    GV(u32, 0x800B3EE8 + 0x1C) = 0x800BB790;
    GV(u32, e + 0x8B4) = 1;
    GV(u32, GV(u32, w + 0x28) + 0x8B4) = 1;
    ty_anim(e, 0x16, 0x40);
    GV(u8, TW + 9) += 1;
    V0 = 0;
}

/* 80104778 (e): stage 12: room 5's scene. */
void n_tyrant_Stage12Check(void) {
    FRAME(0x18);
    if (g_room == 5) ty_call(n_tyrant_Stage12Room5, A0, 0, 0);
    else V0 = 5;
}

/* 801047A8 (e): stage 15: in room 1 (done) it and the sub-object hidden
 * until flag 0x1E of the other set; in room 2 first hidden likewise, or
 * placed at -0x770,-0x22A facing 0 with the sub-object shown (done);
 * then shown once the flag is on (done). */
void n_tyrant_Stage15Check(void) {
    FRAME(0x28);
    const u32 e = A0;
    if (g_room == 1) {
        TW_STAGE_DONE = 1;
        if (GCALL2(FN_FLAG_TEST, TY_EVENT_FLAGS2, 0x1E) != 0) return;
        GV(u8, e + 0x29) = 0;
        GV(u8, GV(u32, TW + 0x28) + 0x29) = 0;
        return;
    }
    if (g_room != 2) return;
    const u8 s = GV(u8, TW + 9);
    if (s == 0) {
        if (GCALL2(FN_FLAG_TEST, TY_EVENT_FLAGS2, 0x1E) == 0) {
            GV(u8, e + 0x29) = 0;
            GV(u8, GV(u32, TW + 0x28) + 0x29) = 0;
        } else {
            EN_X(e) = -0x770;
            EN_Z(e) = -0x22A;
            EN_YAW(e) = 0;
            GV(u8, GV(u32, TW + 0x28) + 0x29) = 1;
            TW_STAGE_DONE = 1;
        }
        GV(u8, TW + 9) += 1;
    } else if (s == 1) {
        if (GCALL2(FN_FLAG_TEST, TY_EVENT_FLAGS2, 0x1E) == 0) return;
        GV(u8, GV(u32, TW + 0x28) + 0x29) = s;
        TW_STAGE_DONE = s;
    }
}

/* 80104910 (e): stage 16: room 10's scene (its result), else 10. */
void n_tyrant_Stage16Check(void) {
    FRAME(0x18);
    if (g_room == 0xA) ty_call(n_tyrant_Stage16Room10, A0, 0, 0);
    else V0 = 0xA;
}

/* 80104AB8 (slot): the morph samples of the sub-object's model (its
 * animation set's +0x10: a count at +2, then 4-byte entries from +8)
 * into 0x801066E0; TW +0x1DC the entries. */
void n_tyrant_LoadSamples(void) {
    const u32 w = TYRANT_WORK_BASE + A0 * TYRANT_WORK_SIZE;
    const u32 t = GV(u32, GV(u32, GV(u32, GV(u32, w + 0x28) + 0x35C) - 8) + 0x10);
    const s32 n = GV(u16, t + 2);
    u32 p = t + 8;
    GV(u32, w + 0x1DC) = p;
    for (s32 i = 0; i < n; ) {
        GV(u16, TYRANT_SAMPLES + (u32)i * 2) = GV(u16, p);
        i++;
        p += 4;
        if (!(i < n)) break;
        LOOP_POLL(0x80104B24u);
    }
}

/* 80104B34 (spawn, e): set up a Tyrant: its joint hook, the work block
 * (+0x22 from 0x800BAA30; +0 set for stage 16 room 10), the sub-object
 * (0x80076D88: model 0x76 there, else 0x72, the morph target set
 * 0x80105B10) and the work block's state cleared; its model and hooks,
 * speed, the samples, the sub-object drawn; 0x800AB51C and the player's
 * area kept; in stage 6 two table entries set to 1000. */
void n_tyrant_Init(void) {
    FRAME(0x48);
    const u32 spawn = A0, e = A1;
    const u32 slot = EN_SLOT(e);
    GV(u32, e + 0x894) = 0x80103B08;
    const u32 w = TYRANT_WORK_BASE + slot * TYRANT_WORK_SIZE;
    GV(u16, w + 0x22) = GV(u16, 0x800BAA30);
    u32 model = 0x72;
    if (g_stage == 0x10 && g_room == 0xA) {
        model = 0x76;
        GV(u8, w) = 1;
    } else {
        GV(u8, w) = 0;
    }
    GS(u32, sp + 0x10) = 0x28;
    GS(u32, sp + 0x14) = w + 0x34;
    GS(u32, sp + 0x18) = w + 0x1D8;
    GS(u32, sp + 0x1C) = w + 0x1D4;
    const u32 sub = GCALL4(0x80076D88u, e, model, sp + 0x20, 0x80105B10);
    GV(u32, w + 0x28) = sub;
    GV(u32, w + 0x2C) = 0x80105B10;
    GV(u8, w + 2) = 0;
    GV(u8, w + 5) = 0;
    GV(u8, w + 6) = 0;
    GV(u16, w + 0x1E0) = 0;
    GV(u16, w + 0x1E2) = 0;
    GV(u16, w + 0x1E4) = 0;
    GV(u8, w + 8) = 0;
    GV(u8, w + 9) = 0;
    GV(u16, w + 0x1E) = 0xA0;
    GV(u8, w + 0xC) = 0;
    GV(u32, w + 0x30) = GS(u32, sp + 0x20);
    for (u32 i = 0;; ) {
        GV(u32, w + 0x34 + i * 4) = 0;
        i++;
        if (!(i < 0x68)) break;
        LOOP_POLL(0x80104CB4u);
    }
    GV(u32, 0x800BBB80 + GS(u32, spawn) * 4) = 0x801059EC;
    GV(u32, e + 0x840) = 0x801058F8;
    GV(u32, e + 0x844) = 0x801057C8;
    GV(u16, e + 0x866) = (u16)GCALL2(FN_EN_BASE_SPEED, e, 0);
    ty_call(n_tyrant_LoadSamples, slot, 0, 0);
    GCALL1(0x8006D158u, GV(u32, w + 0x28));
    g_tyrantSaved = D_800AB51C;
    GV(u32, 0x801067BC) = (u32)g_playerZone;
    if (g_stage == 6) {
        const u32 t = 0x80105AA0 + slot * 0x1C;
        GV(u16, t + 0x12) = 0x3E8;
        GV(u16, t + 0x4A) = 0x3E8;
    }
}

static void ty_step(u32 e) { GV(u16, e + 0x31C) = (u16)(GV(u16, e + 0x31C) + 1); }
#define EVENT_FLAGS_ 0x80062FC0u
#define TW_F16   GV(s16, TW + 0x16)   /* the frame counter (TW_FRAME) */
#define TW_U14   GV(u16, TW + 0x14)

/* 80100E70 (e, dy): up by dy (its model's height and y), no vertical
 * movement this frame. */
void n_tyrant_LiftBy(void) {
    const u32 e = A0, dy = A1;
    const u32 m = GV(u32, e + 0x8BC);
    GV(u32, m + 0xB0) -= dy;
    GV(u32, e + 0x880) = 0;
    GV(u32, e + 0x19C) -= dy;
}

/* 80100E9C (e): still in the air (1)? Else put on the ground (0). */
void n_tyrant_Landed(void) {
    const u32 e = A0;
    if (GV(s32, GV(u32, e + 0x8BC) + 0xB0) < 0) { V0 = 1; return; }
    const u32 m = GV(u32, e + 0x8BC);
    GV(u32, e + 0x19C) = 0;
    GV(u32, m + 0xB0) = 0;
    GV(u32, e + 0x880) = 0;
    V0 = 0;
}

/* 8010118C (e, k): steer to point k (0x80105AA0, 28 bytes each) as if the
 * player were there, on at 26, its morph entry. */
void n_tyrant_ToPoint(void) {
    FRAME(0x28);
    const u32 e = A0;
    const u32 pl = 0x800A85C0u;
    const u32 t = 0x80105AA0u + A1 * 28;
    GS(u32, sp + 0x10) = GV(u32, pl + 0x18);
    GS(u32, sp + 0x14) = GV(u32, pl + 0x20);
    GV(u32, pl + 0x18) = GV(u32, t + 0x14);
    GV(u32, pl + 0x20) = GV(u32, t + 0x18);
    ty_call(n_tyrant_Steer, e, A1, A2);
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x1A);
    ty_call(n_tyrant_MorphPick, e, 0, 0);
    GV(u32, pl + 0x18) = GS(u32, sp + 0x10);
    GV(u32, pl + 0x20) = GS(u32, sp + 0x14);
}

/* 80101810 (e): the lunge (mode 2): turned to the player; from the frame
 * counter's 12th frame thrown forward (80, then 50 growing by 40 to 250,
 * then easing by 20); from frame 23 it grabs the player within 1500;
 * at the animation's event it stands. */
void n_tyrant_LungeStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    ty_call(n_tyrant_TurnTo, e, 0, A2);
    const u32 step = (u32)(s32)EN_STEP(e);
    if (!(step < 6)) return;
    LOOP_POLL(0x80101854u);
    switch (step) {
    case 0:
        if (TW_F16 < 12) return;
        TW_U14 = 0xFFB0;
        ty_step(e);
        return;
    case 1:
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)(s32)GV(s16, TW + 0x14));
        if (TW_F16 < 15) return;
        TW_U14 = 0xFFCE;
        ty_step(e);
        return;
    case 2: {
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)(s32)GV(s16, TW + 0x14));
        const u32 w = TW;
        const u16 v = (u16)(GV(u16, w + 0x14) - 0x28);
        GV(u16, w + 0x14) = v;
        if ((s16)v < -249) GV(u16, w + 0x14) = 0xFF06;
        if (!(TW_F16 < 23)) ty_step(e);
        break;
    }
    case 3: {
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)(s32)GV(s16, TW + 0x14));
        const u32 w = TW;
        const s32 f = GV(s16, w + 0x16);
        GV(u16, w + 0x14) = (u16)(GV(u16, w + 0x14) + 0x14);
        if (!(f < 29)) ty_step(e);
        break;
    }
    case 4:
        if (!ty_call(n_tyrant_AnimEvent, e, 1, 1)) return;
        ty_step(e);
        /* fall through */
    case 5:
        ty_anim(e, 0, 0x40);
        return;
    }
    if (!((u32)EN_DIST(e) < 0x5DDu)) return;
    ty_call(n_tyrant_Grab, e, 0x19, A2);
    ty_anim(e, 0, 0x40);
}

/* 801019F4 / 80101BE8 (e): modes 7 and 13: animations 0x12 and 0x11. */
void n_tyrant_Mode7(void) {
    FRAME(0x18);
    ty_anim(A0, 0x12, 0x10);
}
void n_tyrant_Mode13(void) {
    FRAME(0x18);
    ty_anim(A0, 0x11, 0x10);
}

/* 80101A18 (e): wandering (mode 8): first its parts turned and morph set
 * A; on at 26, wandering, its morph entry. */
void n_tyrant_WanderMode(void) {
    FRAME(0x20);
    const u32 e = A0;
    if (EN_STEP(e) == 0) {
        ty_step(e);
        GV(u8, TW + 4) = 0;
        ty_call(n_tyrant_SetPartsDir, e, 0x10, A2);
        TW_MORPH_SET = 0x80105B10u;
    }
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x1A);
    ty_call(n_tyrant_Wander, e, 2, 0x38);
    ty_call(n_tyrant_MorphPick, e, 0, 0);
}

/* 80101AC4 (e): the pounce (mode 12): at frame 20 parts still; with the
 * player in its view (0x200) leaping on at 250 to frame 27; at the event
 * back to mode 0. */
void n_tyrant_PounceStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u32 step = (u32)(s32)EN_STEP(e);
    if (!(step < 5)) return;
    LOOP_POLL(0x80101AFCu);
    switch (step) {
    case 0:
        if (TW_F16 < 20) return;
        ty_call(n_tyrant_SetPartsDir, e, 0, A2);
        ty_step(e);
        return;
    case 1:
        if (!ty_call(n_tyrant_PlayerInCone, e, 0x200, A2)) return;
        ty_call(n_tyrant_SetPartsDir, e, 0x10, A2);
        ty_step(e);
        return;
    case 2:
        GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0xFA);
        if (!(TW_F16 < 27)) ty_step(e);
        return;
    case 3:
        if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) ty_step(e);
        return;
    case 4:
        TW_MODE = 0;
        ty_anim(e, 0, 0x40);
        return;
    }
}

/* 80101C0C (e): dropping in (mode 13): at frame 20 parts still; once
 * started (+8) its parts turn and it falls (z by 400) to frame 27; at
 * the event back to mode 0. */
void n_tyrant_DropStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u32 step = (u32)(s32)EN_STEP(e);
    if (!(step < 5)) return;
    LOOP_POLL(0x80101C44u);
    switch (step) {
    case 0:
        if (TW_F16 < 20) return;
        ty_call(n_tyrant_SetPartsDir, e, 0, A2);
        ty_step(e);
        return;
    case 1:
        if (GV(u8, TW + 8) == 0) return;
        GV(u32, e + 0x8B4) = 0;
        ty_call(n_tyrant_SetPartsDir, e, 0x10, A2);
        ty_step(e);
        return;
    case 2:
        GV(u32, e + 0x1A0) += 0x190;
        if (!(TW_F16 < 27)) ty_step(e);
        return;
    case 3:
        if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) ty_step(e);
        return;
    case 4:
        TW_MODE = 0;
        ty_anim(e, 0, 0x40);
        return;
    }
}

/* 80102830 (e): dying (its samples from 0x2B): still alive, back to mode
 * 1; at frame 63 speed 5; from frame 45 its sub-object's offset; at the
 * event hidden; then (mode 10) parts still and done (+0x320: 4, 5 unless
 * stage 6, 0x8002). Morph set C. */
void n_tyrant_DieAct(void) {
    FRAME(0x30);
    const u32 e = A0;
    ty_begin(e, 0x2B, 0);
    if (EN_HP(e) > 0) {
        TW_MODE = 1;
        ty_anim(e, 1, 0x10);
        return;
    }
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 0x3F, 5);
    switch (EN_STEP(e)) {
    case 0:
        if (TW_F16 < 45) break;
        GV(u32, GV(u32, TW + 0x28) + 0x1CC) = GV(u32, e + 0x16C) + 0x50;
        ty_step(e);
        break;
    case 1:
        if (!ty_call(n_tyrant_AnimEvent, e, 1, 1)) break;
        GV(u8, e) = 0;
        ty_step(e);
        break;
    case 2:
        if (TW_MODE != 0xA) break;
        ty_call(n_tyrant_SetPartsDir, e, 0, A2);
        {
            const u32 f = EN_FLAGS(e);
            EN_FLAGS(e) = f | 4;
            if (g_stage != 6) EN_FLAGS(e) = f | 5;
            EN_FLAGS(e) |= 0x8002;
        }
        break;
    }
    TW_MORPH_SET = 0x80105C50u;
    ty_call(n_tyrant_MorphPick, e, 0, 0);
}

/* 80102D74 (e): the attack action (samples from 0x42): by mode the lunge
 * (2), the pounce (12), the drop (13); morph set C. */
void n_tyrant_AttackAct(void) {
    FRAME(0x20);
    const u32 e = A0;
    ty_begin(e, 0x42, 0);
    if (ty_anim_still(e)) return;
    switch (TW_MODE) {
    case 2: A0 = e; n_tyrant_LungeStep(); break;
    case 0xC: A0 = e; n_tyrant_PounceStep(); break;
    case 0xD: A0 = e; n_tyrant_DropStep(); break;
    }
    TW_MORPH_SET = 0x80105C50u;
    ty_call(n_tyrant_MorphPick, e, 0, 0);
}

/* 80102E88 (e): the roar (samples from 0x48): at frame 38 speed 6; at
 * the event mode 8, standing. Morph set C. */
void n_tyrant_RoarAct(void) {
    FRAME(0x20);
    const u32 e = A0;
    ty_begin(e, 0x48, 0);
    if (ty_anim_still(e)) return;
    ty_speed_at(e, 0x26, 6);
    switch (EN_STEP(e)) {
    case 0:
        if (ty_call(n_tyrant_AnimEvent, e, 1, 1)) ty_step(e);
        break;
    case 1:
        TW_MODE = 8;
        ty_anim(e, 0, 0x80);
        break;
    }
    TW_MORPH_SET = 0x80105C50u;
    ty_call(n_tyrant_MorphPick, e, 0, 0);
}

/* 8010353C (e): stage 16's drop: held high (1700) until frame 10; then
 * by the frame from 27 lowered in steps (1450, 1000, 600, 200, 0 and up
 * 1500); falling 200 a frame to the ground: a crash, a flash; the camera
 * shake from 0x80105EAC; at the event standing (mode 0). */
void n_tyrant_Stage16Drop(void) {
    FRAME(0x18);
    const u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
        GV(s32, e + 0x19C) = 0x6A4;
        if (TW_F16 == 10) ty_step(e);
        return;
    case 1: {
        const u32 k = (u32)(s32)(s16)(u16)(GV(u16, TW + 0x16) - 27);
        if (!(k < 5)) return;
        LOOP_POLL(0x80103600u);
        switch (k) {
        case 0: GV(s32, e + 0x19C) = 0x5AA; return;
        case 1: GV(s32, e + 0x19C) = 0x3E8; return;
        case 2: GV(s32, e + 0x19C) = 0x258; return;
        case 3: GV(s32, e + 0x19C) = 0xC8; return;
        case 4:
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
            GV(s32, e + 0x19C) = 0;
            ty_call(n_tyrant_LiftBy, e, 0x5DC, A2);
            ty_step(e);
            return;
        }
        return;
    }
    case 2:
        ty_call(n_tyrant_LiftBy, e, (u32)-200, A2);
        if (ty_call(n_tyrant_Landed, e, A1, A2) != 0) return;
        GCALL4(FN_SOUND_CUE2, 6, 3, 0x7F, 0x7F);
        GCALL4(0x800731BCu, 0xFF, 0xFF, 0x16, 9);
        TW_U14 = 0;
        ty_step(e);
        return;
    case 3: {
        const u32 w = TW;
        const u16 t = GV(u16, w + 0x14);
        GV(u16, w + 0x14) = (u16)(t + 1);
        GV(u32, 0x800A85DC) = GV(u8, 0x80105EAC + (u32)(s32)(s16)t);
        if (GV(u8, 0x80105EAC + (u32)(s32)GV(s16, w + 0x14)) == 0) ty_step(e);
        return;
    }
    }
    if (!ty_call(n_tyrant_AnimEvent, e, 1, 2)) return;
    TW_MODE = 0;
    ty_anim(e, 0, 0xA0);
}

/* 80104510 (e): stage 6: which side of the line it should be on by the
 * player's z (0x1F798, or 0x2620A on its odd sides); if not there
 * already, moved over (0x80104280) and 0 returned, else 1. */
void n_tyrant_Stage6Side(void) {
    FRAME(0x18);
    const u32 e = A0;
    const u32 w = TW;
    const s32 pz = GV(s32, 0x800A85E0);
    u32 a1, a2;
    if (!(GV(u8, w + 0xA) & 1)) {
        const u32 k = (u32)(0x1F798 < pz) << 1;
        if (GV(u8, w + 0xA) == k) { V0 = 1; return; }
        if (k == 0) { a1 = 0; a2 = 2; } else { a1 = 2; a2 = 0; }
    } else {
        const u32 k = 0x2620A < pz ? 3 : 1;
        if (GV(u8, w + 0xA) == k) { V0 = 1; return; }
        if (k == 1) { a1 = 1; a2 = 3; } else { a1 = 3; a2 = 1; }
    }
    GCALL3(0x80104280u, e, a1, a2);
    V0 = 0;
}

/* 80104604 (e): stage 11's rooms 4 and 7: back where it was if it was
 * already met (events 0x47, 0x48); else room 4 waits (mode 13) until the
 * player is within 5700, room 7 starts with a roar and a flash. */
void n_tyrant_Stage11Room(void) {
    FRAME(0x20);
    const u32 e = A0;
    const s32 r = g_room;
    if (r == 4) {
        if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS_, 0x47)) {
            TW_MODE = 0;
            GV(s32, e + 0x1A0) = -0x1318;
            ty_anim(e, 0, 0x10);
            GV(u8, TW + 8) = 1;
            GV(u8, TW + 5) = 1;
        } else {
            TW_MODE = 0xD;
            GV(u32, e + 0x8B4) = 1;
            if ((u32)EN_DIST(e) < 0x1644u) {
                GV(u8, TW + 8) = 1;
                GCALL2(FN_FLAG_SET, EVENT_FLAGS_, 0x47);
            }
        }
    } else if (r == 7) {
        if (GCALL2(FN_FLAG_TEST, EVENT_FLAGS_, 0x48)) {
            GV(s32, e + 0x198) = 0x540;
            GV(s32, e + 0x1A0) = -0x584;
            GV(u16, e + 0x1C6) = 0x400;
            TW_MODE = 0;
            ty_anim(e, 0, 0x10);
        } else {
            GCALL2(FN_FLAG_SET, EVENT_FLAGS_, 0x48);
            GCALL4(FN_EN_SOUND_EX, e, 6, 1, 1);
            GCALL4(0x800731BCu, 0xFF, 0xFF, 0x16, 9);
        }
        GV(u8, TW + 8) = 1;
    }
}

/* 80104DB0 (e): stages 5 and 6: its tracking record (+0x354 into
 * 0x800B3EA8) kept up; which area it is in; outside the player's area
 * or the next one it and its sub-object are hidden and shrunk to
 * nothing, else shown and grown back one axis a frame. */
void n_tyrant_Stage5Zone(void) {
    FRAME(0x20);
    const u32 e = A0;
    const u32 tbl = 0x800B3EA8u;
    if (GV(s32, e + 0x354) >= 0) {
        const u32 r = tbl + (u32)GV(s32, e + 0x354) * 12;
        if (GV(s16, r) == 1) GV(s32, e + 0x19C) = GV(s16, r + 4);
        GV(u16, tbl + (u32)GV(s32, e + 0x354) * 12 + 2) = GV(u16, e + 0x198);
        GV(u16, tbl + (u32)GV(s32, e + 0x354) * 12 + 6) = GV(u16, e + 0x1A0);
        GV(u16, tbl + (u32)GV(s32, e + 0x354) * 12 + 8) = GV(u16, e + 0x1C6);
    }
    GV(u16, tbl + (u32)GV(s32, e + 0x354) * 12) = 0;
    {
        const u32 g = GV(u32, 0x800A89B0);
        s32 i = GV(u8, g + 4);
        if (!((s32)GV(u8, g + 5) < i)) {
            for (;; ) {
                if (GCALL3(0x80082CD0u, GV(u32, e + 0x198), GV(u32, e + 0x1A0), (u32)i) != 0) {
                    GV(u16, e + 0x856) = (u16)i;
                    LOOP_POLL(0x80104F8Cu);
                    break;
                }
                i++;
                if ((s32)GV(u8, GV(u32, 0x800A89B0) + 5) < i) break;
                LOOP_POLL(0x80104ED8u);
            }
        }
    }
    const s32 n = EN_NPARTS(e) - 1;
    const s32 zone = GV(s32, 0x800A8614);
    const s32 k = GV(s16, e + 0x856);
    const u32 sub = GV(u32, TW + 0x28);
    if (k < zone - 1 || zone + 1 < k) {
        if (n > 0) {
            for (s32 j = 0;; ) {
                GV(u8, e + 2 + (u32)j) = 0;
                j++;
                if (!(j < n)) break;
                LOOP_POLL(0x80104F2Cu);
            }
        }
        GV(u8, GV(u32, TW + 0x28) + 0x29) = 0;
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
        GV(u32, e + 0x170) = 0;
        GV(u32, e + 0x174) = 0;
        GV(u32, e + 0x178) = 0;
        GV(u32, GV(u32, TW + 0x28) + 0x170) = 0;
        GV(u32, GV(u32, TW + 0x28) + 0x174) = 0;
        GV(u32, GV(u32, TW + 0x28) + 0x178) = 0;
        return;
    }
    (void)sub;
    if (GV(u8, e + 2) == 0) {
        if (n > 0) {
            for (s32 j = 0;; ) {
                GV(u8, e + 2 + (u32)j) = 1;
                j++;
                if (!(j < n)) break;
                LOOP_POLL(0x80104FC0u);
            }
        }
        GV(u8, GV(u32, TW + 0x28) + 0x29) = 1;
    } else if (GV(u32, e + 0x170) == 0) {
        GV(u32, e + 0x170) = 0x1000;
    } else if (GV(u32, e + 0x174) == 0) {
        GV(u32, e + 0x174) = 0x1000;
    } else if (GV(u32, e + 0x178) == 0) {
        GV(u32, e + 0x178) = 0x1000;
    } else {
        const u32 w = TW;
        GV(u32, GV(u32, w + 0x28) + 0x170) = 0x1000;
        GV(u32, GV(u32, w + 0x28) + 0x174) = 0x1000;
        GV(u32, GV(u32, w + 0x28) + 0x178) = 0x1000;
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 0;
    }
}

/* ENEMPROG 57 (loaded in enemy slot B at 0x80100000; ENEMPROG 41 is the
 * same code for slot A), met in stage 2 (rooms 8 and 10 in the test
 * scenarios). Not identified yet: it isn't on screen in the scenarios that
 * load it. It is built on the Tyrant's code (the same morph filter, wall
 * tests, steering and facing checks as tyrant.c) but draws three models
 * from its own file, ..\..\CD\OBJ.DAT, each with its own set of morph
 * weights (e57_Setup), and tints them by the weapon fired at it (work
 * block +0x24: 1 for weapon 7, or 8 with ammo 0xD / 0xF; 2 for ammo 0xE).
 *
 * e57_Update (0x80102270) runs every frame for each one: it picks the work
 * block, checks the weapon, runs the stage's check until it's done
 * (e57_StageCheck), counts animation frames, runs the state's handler
 * (0x80102BE0; state 1, e57_StateActive, runs the action's handler from
 * 0x80102BB4), filters the morph weights, takes the hits, and updates the
 * three models' matrices. The action handlers act by what it is doing
 * (EW_MODE: 0 resting, 1 wandering, 2 closing in, 4 rearing up (anim 0)
 * before closing in; 0xC dead, 0xF held by the stage).
 *
 * Each one has a 0x1B4-byte work block (0x80102BF8 + slot * 0x1B4; the
 * current one's address is kept at 0x80102F60, see EW_*).
 *
 * The functions the test scenarios don't reach stay translated: the
 * actions other than 0 and 1, states 0, 2 and 3, the hits (0x80101A00),
 * the stage 2 room 6 and 13 checks (0x80101C6C, 0x80101CC8), the wall
 * distance (0x801005CC) and the rest of the program's helpers.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "enemprog.h"
#include "poll.h"
#include "libgs.h"

void n_e57_MorphFilter(void);
void n_e57_MorphPush(void);
void n_e57_MorphPick(void);
void n_e57_PlayerFiring(void);
void n_e57_PlayerInCone(void);
void n_e57_CrossedWall(void);
void n_e57_WallAhead(void);
void n_e57_Wander(void);
void n_e57_TurnTo(void);
void n_e57_NotFacing(void);
void n_e57_WallToPlayer(void);
void n_e57_Anim(void);
void n_e57_CheckNear(void);
void n_e57_CheckFar(void);
void n_e57_TryRear(void);
void n_e57_TryStrike(void);
void n_e57_RestStep(void);
void n_e57_WanderStep(void);
void n_e57_CloseInLook(void);
void n_e57_CloseInStep(void);
void n_e57_RearStep(void);
void n_e57_Act0(void);
void n_e57_Act1(void);
void n_e57_GrabStep(void);
void n_e57_WallDist(void);
void n_e57_PartsSet(void);
void n_e57_AnimDir(void);
void n_e57_ActStrike(void);
void n_e57_ActDie(void);
void n_e57_ActLunge(void);
void n_e57_OnHit(void);
void n_e57_Room13(void);
void n_e57_StateActive(void);
void n_e57_RoomCheck(void);
void n_e57_StageCheck(void);
void n_e57_Setup(void);
void n_e57_Update(void);

/* ---- the work block ---- */
#define EW               GV(u32, 0x80102F60)
#define EW_WAY           (EW + 0x00)          /* u8: steering round a wall (en_wander_at) */
#define EW_MODE          GV(u8, EW + 0x01)    /* what it is doing (see the top) */
#define EW_COUNT         GV(u8, EW + 0x03)    /* frames since it last tried to rear up */
#define EW_MORPH         GV(s16, EW + 0x06)   /* morph entry picked this frame (-1 none) */
#define EW_TIMER         GV(u16, EW + 0x0A)
#define EW_FRAME         GV(s16, EW + 0x0C)   /* animation frame counter */
#define EW_PREV_FRAME    GV(s16, EW + 0x0E)
#define EW_ANIM_FRAME    GV(s16, EW + 0x10)   /* last frame's animation frame */
#define EW_TICK          GV(u16, EW + 0x12)
#define EW_SEED          (EW + 0x14)          /* u16 frame counter (random steering) */
#define EW_SAMPLED_FLAG  GV(u8, EW + 0x20)
#define EW_STAGE_DONE    GV(u8, EW + 0x21)
#define EW_WEAPON        GV(u32, EW + 0x24)   /* the weapon fired at it (see the top) */
#define EW_MORPHS        GV(u32, EW + 0x34)   /* 16 morph entries (16 bytes: weights, period, target, sum) */
#define EW_MORPH_OUT(m, i) GV(u32, EW + 0x40 + (u32)(m) * 0x70 + (u32)(i) * 4)
#define EW_HISTORY       GV(u32, EW + 0x190)  /* 16 x 40 words */
#define EW_RING          GV(u32, EW + 0x198)  /* 16 words */
#define EW_RING_BASE     GV(s16, EW + 0x19C)
#define EW_RING_POS      GV(s16, EW + 0x19E)
#define EW_SAMPLED       GV(s16, EW + 0x1A0)  /* the action's morph samples were pushed */
#define EW_MODELS        GV(u32, EW + 0x1B0)  /* the three model objects (0x8C4 each) */
u32 port_work(u32 table);               /* src/banks.c: random encounters: a roomier one */
#define E57_WORK_BASE    port_work(0x80102BF8u)
#define E57_WORK_SIZE    0x1B4

#define E57_ACTIONS      0x80102BB4u
#define E57_STATES       0x80102BE0u
#define E57_ACT_SAMPLES  0x80102B70u          /* u8 per action: morph samples */
#define E57_ACT_THRESH   0x80102B88u          /* per action: thresholds (u8 x n) */
#define E57_SAMPLES      0x80102F68u          /* s16 */
#define g_morphQ         GA(s32, 0x800BAA38)  /* 16 queued morph entries (-1 none) */
#define g_morphN         GV(s32, 0x800BAA78)
#define g_playerHp       GV(s16, 0x800A8584)
#define g_currentWeapon  GV(u32, 0x800A8580)  /* pointer: weapon ID, +4 ammo kind */
#define g_stage          GV(s32, 0x800A866C)
#define g_room           GV(s32, 0x800B3F08)
#define FN_EN_ANIM_SOUND 0x8008127Cu          /* (e, bank, sound) */
#define FN_EN_SET_SPEED  0x80080718u          /* (e, k) */
#define g_gameMode       GV(s32, 0x800BB19C)
#define g_threads        GV(s32, 0x800BBB58)  /* running script threads */
#define g_actLock        GV(s32, 0x800A28D0)  /* frames until the player can act */
#define E57_WALLS        GV(u32, 0x800B60CC)  /* 16 bytes each: x0, z0, x1, z1 */
#define FN_E57_WALL_DIST 0x801005CCu          /* (e, wall) */

static u32 e57_call(void (*f)(void), u32 a0, u32 a1, u32 a2) {
    A0 = a0; A1 = a1; A2 = a2;
    f();
    return V0;
}
static void e57_anim(u32 e, u32 anim, u32 blend) { e57_call(n_e57_Anim, e, anim, blend); }

/* MIPS div remainder (x / 0 leaves x). */
static s32 e57_rem(s32 x, s32 y) {
    if (y == 0) return x;
    if (x == INT32_MIN && y == -1) return 0;
    return x % y;
}

/* 80100018 (e): the morph weights (as tyrant_MorphFilter), the outputs
 * copied to all three models' sets. */
void n_e57_MorphFilter(void) {
    u32 w = EW;
    u32 hist = GV(u32, w + 0x190), ent = GV(u32, w + 0x34);
    u32 t = GV(u16, w + 0x12);
    for (s32 i = 15;; ) {
        GV(u32, ent + (u32)i * 16 + 8) = 0;
        i--;
        if (i < 0) break;
        LOOP_POLL(0x8010003C);
    }
    for (u32 i = 0;; ) {
        s32 q = g_morphQ[i];
        if (q != -1) {
            GV(u32, ent + ((u32)q << 4) + 8) += 0x1000;
            g_morphQ[i] = -1;
        }
        i++;
        if (!(i < 16)) break;
        LOOP_POLL(0x80100084);
    }
    for (u32 i = 0;; ) {
        u32 en = ent + i * 16;
        s32 rem = e57_rem((s32)t, GV(s32, en + 4));
        GV(u32, hist + i * 0xA0 + ((u32)rem << 2)) = GV(u32, en + 8);
        GV(u32, en + 0xC) = 0;
        for (u32 j = 0;; ) {
            s32 k = ((s32)t - (s32)j) % 40;
            u32 h = GV(u32, hist + ((u32)k + i * 40) * 4);
            if (h != 0) GV(u32, en + 0xC) += h * GV(u32, GV(u32, en) + j * 4);
            j++;
            if (!((s32)j < 0x28)) break;
            LOOP_POLL(0x80100144);
        }
        GV(s32, en + 0xC) >>= 12;
        i++;
        if (!(i < 16)) break;
        LOOP_POLL(0x80100168);
    }
    for (u32 i = 0;; ) {
        u32 v = GV(u32, ent + i * 16 + 0xC);
        EW_MORPH_OUT(2, i) = v;
        EW_MORPH_OUT(1, i) = v;
        EW_MORPH_OUT(0, i) = v;
        i++;
        if (!(i < 16)) break;
        LOOP_POLL(0x8010019C);
    }
    g_morphN = 0;
}

/* 801001B0 (first, n): push n morph samples (from 0x80102F68 + first)
 * into the ring; returns the ring position they start at. */
void n_e57_MorphPush(void) {
    u32 src = E57_SAMPLES + A0 * 2;
    s32 n = (s32)A1;
    s16 start = EW_RING_POS;
    for (s32 i = 0; i < n; ) {
        u32 w = EW;
        GV(s32, GV(u32, w + 0x198) + (u32)(s32)GV(s16, w + 0x19E) * 4) = GV(s16, src);
        GV(u16, w + 0x19E) += 1;
        if (GV(s16, w + 0x19E) >= 0x10) GV(u16, w + 0x19E) = 0;
        i++;
        src += 2;
        if (!(i < n)) break;
        LOOP_POLL(0x80100230);
    }
    GV(u16, EW + 0x1A0) += 1;
    V0 = (u32)(s32)start;
}

/* 8010025C (e): queue the morph entry for this animation frame (the first
 * of the action's thresholds the frame reaches, counted from the ring
 * base). */
void n_e57_MorphPick(void) {
    u32 e = A0;
    u32 w = EW;
    GV(s16, w + 6) = -1;
    s32 act = EN_ACTION(e);
    u32 th = GV(u32, E57_ACT_THRESH + (u32)act * 4);
    u32 n = GV(u8, E57_ACT_SAMPLES + (u32)act);
    if (n != 0) {
        s32 f = GV(s16, w + 0xC);
        for (u32 i = 0;; ) {
            if (!((s32)(GV(u8, th + i) >> 1) < f)) {
                GV(u16, w + 6) = (GV(u16, w + 0x19C) + i) & 0xF;
                i = n;
            }
            i++;
            if (!((s32)i < (s32)n)) break;
            LOOP_POLL(0x801002E0);
        }
    }
    s32 m = EW_MORPH;
    if (m >= 0) {
        g_morphQ[g_morphN] = m;
        g_morphN += 1;
    }
}

/* 8010032C (): is the player not firing (1)? Firing (by pad type: the
 * button or, with the mouse, the reticle on screen): which weapon, into
 * work block +0x24 (see the top); 0, or 1 for a weapon other than 7 / 8. */
void n_e57_PlayerFiring(void) {
    u32 r;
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
    if (r != 0) { V0 = r; return; }
    u32 wp = g_currentWeapon;
    s32 id = GV(s16, wp);
    if (id == 7) {
        EW_WEAPON = 1;
    } else if (id == 8) {
        u32 ammo = GV(u16, wp + 4);
        if (ammo == 0xE) EW_WEAPON = 2;
        else if (ammo == 0xD || ammo == 0xF) EW_WEAPON = 1;
    } else {
        EW_WEAPON = 0;
        r = 1;
    }
    V0 = r;
}

/* 801004B8 (e, half): is the player within yaw +-half of e? */
void n_e57_PlayerInCone(void) {
    FRAME(0x50);
    u32 e = A0;
    V0 = en_point_in_cone(sp + 0x30, sp + 0x20, sp + 0x10, e, (s32)A1, 100, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z);
}

/* 80100628 (from, to): the first wall the path crosses from its front,
 * or -1. */
void n_e57_CrossedWall(void) {
    FRAME(0x40);
    V0 = (u32)en_crossed_segment_poll(A0, A1, GV(u32, EP_WALLS_N + 4), GV(u8, EP_WALLS_N), 16, 1, 0x801007A0);
}

/* 801007D0 (e, k): the wall within k x 1000 ahead, or -1. */
void n_e57_WallAhead(void) {
    FRAME(0x30);
    V0 = en_wall_ahead(sp + 0x10, A0, A1, 0x80100628u);
}

/* 801008AC (e, k, turn): steer round the wall ahead (en_wander_at: the way
 * at work block +0, the seed at +0x14). */
void n_e57_Wander(void) {
    FRAME(0x30);
    V0 = (u32)en_wander_at(A0, A1, A2, EW_WAY, EW_SEED, 0x801007D0u, FN_E57_WALL_DIST);
}

/* 80100AD0 (e, dist, step): turn by step towards the player (en_turn_to;
 * not when it's within a cone of 0x38). */
void n_e57_TurnTo(void) {
    FRAME(0x48);
    V0 = en_turn_to_h(sp, A0, A1, A2, 0x801004B8u, 0x38);
}

/* 80100C28 (e): 1 unless it and the player face each other. */
void n_e57_NotFacing(void) {
    V0 = en_not_facing(A0, 0x47D, 0x707);
}

/* 80100C5C (e): is there a wall between it and the player? */
void n_e57_WallToPlayer(void) {
    FRAME(0x18);
    V0 = (s32)e57_call(n_e57_CrossedWall, EN_POS(A0), PLAYER_POS_ADDR, 0) != -1;
}

/* 80100D30 (e, anim, blend): start an action / animation (and the morph
 * sampling). */
void n_e57_Anim(void) {
    GV(s16, EW + 0x1A0) = 0;
    en_start_anim(A0, A1, A2);
    V0 = 1;
}

/* 80100E78 (e): the player alive and it hurt or within 8000: close in
 * (mode 2). */
void n_e57_CheckNear(void) {
    u32 e = A0;
    if (g_playerHp <= 0) return;
    if ((EN_FLAGS(e) & 0x10) || (u32)EN_DIST(e) < 0x1F41) EW_MODE = 2;
}

/* 80100EC8 (e): the player 10000 or more away: wander (mode 1). */
void n_e57_CheckFar(void) {
    if (!((u32)EN_DIST(A0) < 0x2710)) EW_MODE = 1;
}

/* 80100EF0 (e): every 60 frames, seeing the player in its cone (0x200),
 * the way clear and the flag 0x40: rear up (mode 4, animation 0).
 * Returns 1 if it did. */
void n_e57_TryRear(void) {
    FRAME(0x20);
    u32 e = A0;
    EW_COUNT += 1;
    V0 = 0;
    if (EW_COUNT < 0x3C) return;
    EW_COUNT = 0;
    s32 r = (s32)GCALL0(FN_RAND) % 100;
    if (r < 0) return;
    if (e57_call(n_e57_PlayerInCone, e, 0x200, 0) == 0) { V0 = 0; return; }
    if (!(EN_FLAGS(e) & 0x40)) { V0 = 0; return; }
    if (e57_call(n_e57_WallToPlayer, e, 0, 0) != 0) { V0 = 0; return; }
    EW_MODE = 4;
    e57_anim(e, 0, 0x80);
    V0 = 1;
}

/* 80100FE4 (e): with the flag 0x40, facing the player, within 2500 and
 * already turned to them, unless 0x800A28D0: strike (animation 9 within
 * 1500 half the time, else 2). Returns 1 if it did. */
void n_e57_TryStrike(void) {
    FRAME(0x18);
    u32 e = A0;
    V0 = 0;
    if (!(EN_FLAGS(e) & 0x40)) return;
    if (e57_call(n_e57_NotFacing, e, 0, 0) != 0) { V0 = 0; return; }
    if (!((u32)EN_DIST(e) < 0x9C5)) { LOOP_POLL(0x8010102Cu); V0 = 0; return; }
    if (e57_call(n_e57_TurnTo, e, 0, 0x20) != 0) { V0 = 0; return; }
    if (GV(u32, 0x800A28D0) != 0) { V0 = 0; return; }
    u32 anim = 2;
    if ((GCALL0(FN_RAND) & 1) == 0 && (u32)EN_DIST(e) < 0x5DC) anim = 9;
    e57_anim(e, anim, 0x80);
    V0 = 1;
}

/* 801010A4 (e): resting (mode 0): with the flag 0x40, set off wandering
 * (mode 1, animation 1). */
void n_e57_RestStep(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!(EN_FLAGS(e) & 0x40)) return;
    EW_MODE = 1;
    e57_anim(e, 1, 0x80);
}

/* 801010E8 (e): wandering (mode 1): on at 30, round the walls 2000 ahead
 * (turning 0x38), until the player is near. */
void n_e57_WanderStep(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x1E);
    e57_call(n_e57_Wander, e, 2, 0x38);
    e57_call(n_e57_CheckNear, e, 0, 0);
}

/* 80101130 (e): closing in, standing (mode 2, action 0): rear up or
 * strike, else move (animation 1). */
void n_e57_CloseInLook(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 a = e57_call(n_e57_TryRear, e, 0, 0);
    u32 b = e57_call(n_e57_TryStrike, e, 0, 0);
    if ((a | b) == 0) e57_anim(e, 1, 0x80);
}

/* 80101180 (e): closing in (mode 2, action 1): on at 30, turning to the
 * player (0x10 a frame); far off, back to wandering; rear up or strike. */
void n_e57_CloseInStep(void) {
    FRAME(0x18);
    u32 e = A0;
    if (EN_STEP(e) == 0) {
        EW_COUNT = 0;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    }
    GCALL3(F_ROT_STEP, EN_ROT(e), EN_VEL(e), (u32)-0x1E);
    e57_call(n_e57_TurnTo, e, 0, 0x10);
    e57_call(n_e57_CheckFar, e, 0, 0);
    e57_call(n_e57_TryRear, e, 0, 0);
    e57_call(n_e57_TryStrike, e, 0, 0);
}

/* 80101204 (e): rearing up (mode 4): stopped, drawn with mode 9; after 20
 * frames close in (mode 2). */
void n_e57_RearStep(void) {
    FRAME(0x20);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        GCALL2(FN_EN_SET_SPEED, e, 7);
        GS(u32, sp + 0x10) = 9;
        GCALL4(FN_EN_DRAW, e, 0, 0, 0);
        EW_TIMER = 0x14;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 1:
        EW_TIMER -= 1;
        if (EW_TIMER == 0) EW_MODE = 2;
        return;
    }
}

/* Push the action's morph samples once per action (from `first`). */
static void e57_sample(u32 e, u32 first) {
    if (EW_SAMPLED != 0) return;
    u32 r = e57_call(n_e57_MorphPush, first, GV(u8, E57_ACT_SAMPLES + (u32)(s32)EN_ACTION(e)), 0);
    u32 w = EW;
    GV(u16, w + 0x19C) = (u16)r;
    GV(u8, w + 0x20) = 0;
}

/* 801012B8 (e): action 0 (standing): its samples (from 0); unless the
 * animation is at its end, by mode: 0 resting, 2 rear up or strike, 4
 * rearing up; then the morph entry. */
void n_e57_Act0(void) {
    FRAME(0x20);
    u32 e = A0;
    e57_sample(e, 0);
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x14) == GV(u16, an + 0xE)) return;
    switch (EW_MODE) {
    case 0: e57_call(n_e57_RestStep, e, 0, 0); break;
    case 2: e57_call(n_e57_CloseInLook, e, 0, 0); break;
    case 4: e57_call(n_e57_RearStep, e, 0, 0); break;
    }
    e57_call(n_e57_MorphPick, e, 0, 0);
}

/* 801013AC (e): action 1 (moving): its samples (from 6); unless the
 * animation is at its end: a step sound at the frame counter's 16th and
 * 46th frames; by mode: 1 wander, 2 close in, 4 (back to 2) close in;
 * then the morph entry. */
void n_e57_Act1(void) {
    FRAME(0x20);
    u32 e = A0;
    e57_sample(e, 6);
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x14) == GV(u16, an + 0xE)) return;
    u32 fr = GV(u32, EW + 0xC);              /* the counter and last frame's */
    if (fr == 0x100010 || fr == 0x2E002E) GCALL3(FN_EN_ANIM_SOUND, e, 1, 0);
    switch (EW_MODE) {
    case 1: e57_call(n_e57_WanderStep, e, 0, 0); break;
    case 4: EW_MODE = 2; /* fall through */
    case 2: e57_call(n_e57_CloseInStep, e, 0, 0); break;
    }
    e57_call(n_e57_MorphPick, e, 0, 0);
}

/* 80100454 (e, kind): grab the player (kind + 6) when the game allows it. */
void n_e57_GrabStep(void) {
    FRAME(0x18);
    u32 e = A0, k = A1;
    if (g_gameMode != 1 || g_threads != 0) return;
    if (g_actLock == 0) GCALL3(FN_EN_GRAB_PLAYER, e, k + 6, 0);
    GCALL1(FN_EN_GRAB_START, e);
}

/* 801005CC (e, wall): its distance from the wall's line. */
void n_e57_WallDist(void) {
    FRAME(0x38);
    u32 w = E57_WALLS + (A1 << 4);
    GS(u32, sp + 0x10) = GV(u32, w + 0x0);
    GS(u32, sp + 0x18) = GV(u32, w + 0x4);
    GS(u32, sp + 0x20) = GV(u32, w + 0x8);
    GS(u32, sp + 0x28) = GV(u32, w + 0xC);
    V0 = gcall(FN_LINE_DIST, sp + 0x10, sp + 0x20, EN_POS(A0), 0);
}

/* 80100C88 (e, v): every animated part's mode to v, its time to 0. */
void n_e57_PartsSet(void) {
    u32 e = A0;
    u8 v = (u8)A1;
    s32 n = EN_NPARTS(e);
    if (n <= 0) return;
    for (s32 i = 0;; ) {
        u32 p = EN_ANIMPART(e, i);
        GV(u8, p + 0xD) = v;
        GV(u16, EN_ANIMPART(e, i) + 0x10) = 0;
        i++;
        if (!(i < n)) break;
        LOOP_POLL(0x80100CBC);
    }
}

/* 80100CCC (e, part, k): the sign bit of the part's animation entry k
 * frames on (backwards when it plays in reverse). */
void n_e57_AnimDir(void) {
    u32 e = A0, k = A2;
    u32 p = EN_ANIMPART(e, A1);
    u32 d = GV(u32, EN_ANIMDATA(e) + 8) + 4;
    if (GV(s8, p + 0xD) >= 0)
        V0 = GV(u32, d + (u32)GV(u16, p + 0x16) * 4 + k * 4) >> 31;
    else
        V0 = GV(u32, d + (u32)GV(u16, p + 0x14) * 4 - k * 4) >> 31;
}

static u32 e57_anim_dir(u32 e) { return e57_call(n_e57_AnimDir, e, 2, 1); }

/* 801014D0 (e): striking: at frame 57 on at speed 6; from frame 58 to 66
 * it grabs the player (kind 1) when it can (+0x40), within 3000 and faced;
 * past that the step moves on; back to moving when the animation turns. */
void n_e57_ActStrike(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x14) == GV(u16, an + 0xE)) { V0 = 1; return; }
    s32 st = EN_STEP(e);
    if (st == 0 || st == 1) {
        if (st == 0 && EW_FRAME == 0x39) {
            GCALL2(FN_EN_SET_SPEED, e, 6);
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
        s32 fr = EW_FRAME;
        if (fr >= 58) {
            if (fr < 67) {
                if (!(EN_FLAGS(e) & 0x40) || !((u32)EN_DIST(e) < 0xBB8u)) goto dir;
                if (e57_call(n_e57_NotFacing, e, 0, 0) != 0) goto dir;
                e57_call(n_e57_GrabStep, e, 1, 0);
            }
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        }
    }
dir:
    if (e57_anim_dir(e)) e57_anim(e, 1, 0x80);
    e57_call(n_e57_MorphPick, e, 0, 0);
}

/* 80101718 (e): dying: its samples (from 20); at speed 5, then shrinking
 * (weapon 1, down to 20) or swelling (weapon 2, up to 240) by 10 a frame;
 * when the animation turns, its parts stopped and it is done (0x10006). */
void n_e57_ActDie(void) {
    FRAME(0x20);
    u32 e = A0;
    e57_sample(e, 0x14);
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x14) == GV(u16, an + 0xE)) { V0 = GV(u16, an + 0xE); return; }
    s32 st = EN_STEP(e);
    if (st == 0) {
        GCALL2(FN_EN_SET_SPEED, e, 5);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
    } else if (st == 1) {
        u32 w = EW;
        u32 c = GV(u32, w + 0x28);
        if (EW_WEAPON == 1) {
            if (!(c < 0x15)) {
                GV(u32, w + 0x28) = c - 10;
                GV(u32, w + 0x2C) -= 10;
                GV(u32, w + 0x30) -= 10;
                EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            }
        } else if (EW_WEAPON == 2) {
            if (c < 0xF0) {
                GV(u32, w + 0x28) = c + 10;
                GV(u32, w + 0x2C) += 10;
                GV(u32, w + 0x30) -= 10;
                EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            }
        }
    }
    if (e57_anim_dir(e)) {
        e57_call(n_e57_PartsSet, e, 0, 0);
        EN_FLAGS(e) |= 0x10006;
    }
    e57_call(n_e57_MorphPick, e, 0, 0);
}

/* 801018E0 (e): lunging: grabs the player (kind 2) at speed 3; standing
 * again at frame 53 or (step 2) when the animation turns. */
void n_e57_ActLunge(void) {
    FRAME(0x18);
    u32 e = A0;
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x14) == GV(u16, an + 0xE)) { V0 = 1; return; }
    s32 st = EN_STEP(e);
    if (st == 0) {
        e57_call(n_e57_GrabStep, e, 2, 0);
        GCALL2(FN_EN_SET_SPEED, e, 3);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        st = 1;
    }
    if (st == 1) {
        if (EW_FRAME == 0x35) e57_anim(e, 0, 0x80);
    } else if (st == 2) {
        if (e57_anim_dir(e)) e57_anim(e, 0, 0x80);
    }
    e57_call(n_e57_MorphPick, e, 0, 0);
}

/* 80101A00 (e): shot: the hits' damage (at most 200) off its health; a
 * hit under 200 slows it (speed 4); dead, mode 12 and the death
 * animation; else 100 or more makes it recoil (facing the player or not);
 * dead, the room's kill noted. */
void n_e57_OnHit(void) {
    FRAME(0x20);
    u32 e = A0;
    EN_FLAGS(e) &= ~0x10u;
    if (EN_HP(e) > 0) {
        s32 dmg = 0;
        s32 n = EN_NHITS(e);
        if (n >= 0) {
            for (s32 i = 0;; ) {
                dmg += EN_HIT_DMG(e, i);
                i++;
                if (n < i) break;
                LOOP_POLL(0x80101A58);
            }
        }
        if (dmg < 201) GCALL2(FN_EN_SET_SPEED, e, 4);
        else dmg = 200;
        GV(u16, e + 0x31E) = (u16)(GV(u16, e + 0x31E) - (u32)dmg);
        if (EN_HP(e) <= 0) {
            EW_MODE = 0xC;
            GV(u16, EW_MODELS + 0x1C8) = 0;
            e57_anim(e, 6, 0x20);
        } else if (!(dmg < 100)) {
            e57_anim(e, e57_call(n_e57_NotFacing, e, 0, 0) != 0 ? 4 : 5, 0x20);
        }
        if (EN_HP(e) <= 0) GCALL2(FN_EN_KILLED, e, (u32)(s32)EN_ROOMID(e));
    }
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
}

/* 80101CC8: stage 2's room 13: with the room's flag (0x6E) it rests and
 * the check is done, else it waits (mode 15). Room 6's (80101C6C, flag
 * 0x68) is the same but no scenario reaches it, so it stays translated. */
static void e57_room(u32 flag) {
    if (GCALL2(FN_FLAG_TEST, 0x80062FC0u, flag)) {
        EW_MODE = 0;
        EW_STAGE_DONE = 1;
    } else {
        EW_MODE = 0xF;
    }
}
void n_e57_Room13(void) { FRAME(0x18); e57_room(0x6E); }

/* 80101BB0 (e): state 1, active: the action's handler. */
void n_e57_StateActive(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, E57_ACTIONS + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 80101D24: stage 2's rooms 6 and 13 (their checks). */
void n_e57_RoomCheck(void) {
    FRAME(0x18);
    if (g_room == 6) gcall_ra(0x80101D58u, 0x80101C6Cu, A0, A1, A2, A3);
    else if (g_room == 0xD) n_e57_Room13();
}

/* 80101D78 (e): the stage's check (stage 2 only). */
void n_e57_StageCheck(void) {
    FRAME(0x18);
    if (g_stage == 2) GCALL0(0x80101D24u);
}

/* 80101DB0 (rec, e): set up: its update (0x80102990) in the enemies'
 * table, its hooks (+0x840, +0x844), its speed; its file (OBJ.DAT) read
 * to the heap and copied twice (one copy per model); three model objects
 * (from the template at 0x800B42D0), each with a morph target set (at
 * 0x80102AA8, its parts' textures from +0x16C by 0x80102BF4) and 16 morph
 * entries; then the work block reset and the models added to the draw
 * list, shown. */
void n_e57_Setup(void) {
    FRAME(0x40);
    u32 rec = A0, e = A1;
    u32 slot = EN_SLOT(e);
    GV(u32, 0x800BBB80 + GS(u32, rec) * 4) = 0x80102990;
    GV(u32, e + 0x840) = 0x801027A8;
    GV(u32, e + 0x844) = 0x80102678;
    GV(u16, e + 0x866) = (u16)GCALL2(FN_EN_BASE_SPEED, e, 0);
    u32 heap = GCALL0(0x800735A4u);
    u32 w = E57_WORK_BASE + slot * E57_WORK_SIZE;
    GV(u32, w + 0x1A4) = heap;
    GS(u32, sp + 0x10) = heap;
    u32 n = GCALL4(0x800115C0u, 0x80100004, 0x80058530u, 0x8010248C, 0x77);
    u32 c1 = heap + n * 4;
    GV(u32, w + 0x1A8) = c1;
    for (u32 i = 0; i < n; ) {
        GV(u32, c1 + i * 4) = GV(u32, heap + i * 4);
        i++;
        if (!(i < n)) break;
        LOOP_POLL(0x80101EBC);
    }
    u32 c2 = c1 + n * 4;
    GV(u32, w + 0x1AC) = c2;
    for (u32 i = 0; i < n; ) {
        GV(u32, c2 + i * 4) = GV(u32, heap + i * 4);
        i++;
        if (!(i < n)) break;
        LOOP_POLL(0x80101F20);
    }
    GV(u32, w + 0x1B0) = heap + n * 12;
    GCALL1(0x800735B4u, n * 3 + 0x1A4C);
    u32 mem = GCALL0(0x800735A4u);
    for (u32 i = 0;; ) {
        GCALL2(0x8007EB48u, w + 0x40 + i * 0x70, w + 0x194);
        u32 o = GV(u32, w + 0x1B0) + i * 0x8C4;
        copy_record_polled(o, 0x800B42D0u, 0x80101FE0);
        GCALL3(0x8006E304u, 0, GV(u32, w + i * 4 + 0x1A4), o);
        GCALL1(0x80076C80u, o);
        GV(u8, o + 0x29) = 1;
        GV(u32, o + 0x1CC) = GV(u32, e + 0x16C) + (u32)GV(u8, 0x80102BF4 + i) * 0x50;
        GV(u32, o + 0x170) = 0x1000;
        GV(u32, o + 0x174) = 0x1000;
        GV(u32, o + 0x178) = 0x1000;
        GV(u32, w + i * 4 + 0x34) = mem;
        GV(u32, 0x800BAA18 + (u32)GV(s32, 0x800BAA30) * 4) = mem;
        mem += 0x1C0;
        GV(u32, w + 0x190) = mem;
        GCALL4(0x80076FFCu, 0x80102AA8, 0x28, w + 0x190, 0x1C);
        mem += 0x4600;
        GV(s32, 0x800BAA30) += 1;
        i++;
        if (!(i < 3)) break;
        LOOP_POLL(0x801020F8);
    }
    u32 o0 = GV(u32, w + 0x1B0);
    GV(u16, o0 + 0x1C6) = 0x800;
    GV(u16, GV(u32, w + 0x1B0) + 0x1C8) = 0xDAC;
    GV(u16, GV(u32, w + 0x1B0) + 0x134E) = 0x800;
    gcall(0x800735E8u, mem, 0x800, 0, 0);
    GV(u16, w + 0x12) = 0xA0;
    GV(u32, w + 0x1C) = 0x80102AA8;
    GV(u8, w + 0x20) = 0;
    GV(u16, w + 0x19C) = 0;
    GV(u16, w + 0x19E) = 0;
    GV(u16, w + 0x1A0) = 0;
    GV(u8, w + 1) = 0;
    GV(u8, w + 0x21) = 0;
    GV(u32, w + 0x30) = 0x400;
    GV(u32, w + 0x2C) = 0x400;
    GV(u32, w + 0x28) = 0x400;
    for (u32 m = 0;; ) {
        for (u32 k = 0;; ) {
            GV(u32, w + 0x40 + m * 0x70 + k * 4) = 0;
            k++;
            if (!(k < 0x1C)) break;
            LOOP_POLL(0x801021D0);
        }
        u32 o = GV(u32, w + 0x1B0) + m * 0x8C4;
        GCALL1(0x8006D158u, o);
        GV(u8, o + 0x29) = 1;
        for (s32 p = 2;; ) {
            GV(u8, o + (u32)p) = 1;
            p--;
            if (p < 0) break;
            LOOP_POLL(0x8010221C);
        }
        m++;
        if (!(m < 3)) break;
        LOOP_POLL(0x80102230);
    }
    V0 = 0;
}

/* 80102270 (e): every frame. */
void n_e57_Update(void) {
    FRAME(0x28);
    u32 e = A0;
    EW = E57_WORK_BASE + (u32)EN_SLOT(e) * E57_WORK_SIZE;
    e57_call(n_e57_PlayerFiring, e, 0, 0);
    if (EN_FLAGS(e) & 0x10000) {
        EN_FLAGS(e) |= 0x8000;
    } else {
        if (EW_STAGE_DONE == 0) e57_call(n_e57_StageCheck, e, 0, 0);
        u32 an = EN_ANIMSTATE(e);
        if (GV(u16, an + 0x16) < GV(u16, an + 0x14)) {
            EW_FRAME = 0;
        } else {
            EW_PREV_FRAME = EW_FRAME;
            if ((s32)EW_ANIM_FRAME != (s32)GV(u16, EN_ANIMSTATE(e) + 0x14)) EW_FRAME += 1;
            EW_ANIM_FRAME = (s16)GV(u16, EN_ANIMSTATE(e) + 0x14);
        }
        GCALL1(GV(u32, E57_STATES + (u32)((s32)EN_STATE(e) << 2)), e);
        A0 = e;
        n_e57_MorphFilter();
        EW_TICK += 1;
        if (EN_FLAGS(e) & 0x10) {
            A0 = e;
            n_e57_OnHit();
            GCALL1(FN_EN_HIT_POST, e);
        }
    }
    for (u32 i = 0;; ) {
        u32 o = GV(u32, EW + 0x1B0) + i * 0x8C4;
        GCALL2(0x8006F69Cu, o + 0x180, o + 0x170);
        i++;
        if (!(i < 3)) break;
        LOOP_POLL(0x8010241C);
    }
    if (g_playerHp <= 0 && EW_MODE != 1) {
        EW_MODE = 1;
        e57_anim(e, 1, 0x80);
    }
    GV(u32, e + 0x89C) = 0x80101B34;
}

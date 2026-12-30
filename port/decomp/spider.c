/* The giant spider (enemy program ENEMPROG 55, loaded in enemy slot B at
 * 0x80100000). Identified by what it does and how it looks in the area
 * scenario that loads it (area12: stage 16 room 2, two of them): it
 * crawls on the floor, walls and ceiling with a swaying gait, spits and
 * strikes at the player, and its legs (body parts) can be shot off.
 *
 * spider_Update (0x8010569C) runs every frame for each one: it picks the
 * work block, runs the state's handler (0x80105C7C; state 1,
 * spider_StateActive, runs the action's pair of handlers from 0x80105BAC
 * (every frame) and 0x80105C14 (while the phase is negative), like the
 * zombie), takes the shots (spider_OnHit), keeps its shadow at its height
 * and stops it at the room's edges (spider_MoveStep).
 *
 * Decompiled here: actions 16 (crawl at the player), 18 (landing) and 22
 * (death), the hits, the movement checks.
 *
 * Each one has a 0x4C-byte work block (0x80105C90 + slot * 0x4C; the
 * current one's address is kept at 0x80105EA4, see SW_*).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_spider_EdgeCheck(void);
void n_spider_MoveCheck(void);
void n_spider_MoveStep(void);
void n_spider_Attack(void);
void n_spider_Sway(void);
void n_spider_Wake(void);
void n_spider_CrossedWall(void);
void n_spider_TakeHits(void);
void n_spider_OnHit(void);
void n_spider_PlayerInCone(void);
void n_spider_CrawlPre(void);
void n_spider_CrawlStep(void);
void n_spider_LandPre(void);
void n_spider_LandStep(void);
void n_spider_DiePre(void);
void n_spider_DieStep(void);
void n_spider_StateActive(void);
void n_spider_StateBoth(void);
void n_spider_ShadowHeight(void);
void n_spider_Update(void);
void n_spider_LegsLeft(void);
void n_spider_Stopped(void);
void n_spider_Rouse(void);
void n_spider_Turn(void);
void n_spider_CrossedEdge(void);
void n_spider_MoveBlocked(void);
void n_spider_TurnTo(void);
void n_spider_WallDist(void);
void n_spider_PlayerSide(void);
void n_spider_WallAhead(void);
void n_spider_AroundWall(void);
void n_spider_RestPre(void);
void n_spider_RestStep(void);
void n_spider_WanderPre(void);
void n_spider_WanderStep(void);
void n_spider_Act13Pre(void);
void n_spider_TurnStep(void);
void n_spider_Act14Pre(void);
void n_spider_FlipStep(void);
void n_spider_Act17Pre(void);
void n_spider_Act17Step(void);
void n_spider_StrikePre(void);
void n_spider_StrikeStep(void);
void n_spider_Init(void);

/* ---- the work block ---- */
#define SW               GV(u32, 0x80105EA4)
#define SW_FLOOR         GV(s32, SW + 0x04)   /* height limit on walls (+0x258) */
#define SW_IDLE          GV(s32, SW + 0x0C)   /* frames since it last moved on */
#define SW_TIMER         GV(s32, SW + 0x14)
#define SW_FLAGS         GV(u16, SW + 0x24)   /* 0x40 stopped, 0x200 roused, 0x400, 0x1000 wall in the way, 0x2000 strike */
#define SW_GAIT          GV(u16, SW + 0x2A)   /* sway: 0x8000 the side, low bits the count */
u32 port_work(u32 table);               /* src/banks.c: random encounters: a roomier one */
#define SPIDER_WORK_BASE port_work(0x80105C90u)
#define SPIDER_WORK_SIZE 0x4C

#define SPIDER_ACT_PRE   0x80105BACu
#define SPIDER_ACT_STEP  0x80105C14u
#define SPIDER_STATES    0x80105C7Cu
/* the move being checked (spider_MoveCheck) */
#define MC_FROM          0x80105EB0u   /* position (16 bytes) */
#define MC_TO            0x80105EC0u   /* position + step */
#define MC_STEP_PTR      GV(u32, 0x80105ED0)
#define MC_HITS          GV(s32, 0x80105ED4)
#define FN_S_EDGE_HIT    0x80100078u   /* (edge, from, to): stop at the edge, counts MC_HITS */
#define FN_S_STOPPED     0x8010053Cu   /* (e) */
#define FN_S_LEGS_LEFT   0x80100030u   /* (e) */
#define FN_S_AROUND_WALL 0x80101F74u   /* (e) */
#define FN_EN_SET_SPEED  0x80080718u   /* (e, k) */
#define FN_PART_BLOW     0x8009FE14u   /* (slot, k) */
#define FN_PART_SEVER    0x8009FE24u   /* (slot, a, b): 0 when cut off */
#define FN_EN_DIST       0x8007F4E8u   /* (e): +0x868 */
#define HIT_SPARK_TEMPLATE 0x80065B90u  /* 0x20 bytes */

static u32 spider_call(void (*f)(void), u32 a0, u32 a1) {
    A0 = a0; A1 = a1;
    f();
    return V0;
}

/* ------------------------------------------------------------------ */
/* Moving */

/* 8010020C: does the move MC_FROM -> MC_TO run into one of the room's
 * area edges (0x800B60D0, those within 60000 in z)? Each one it touches
 * from the inside goes to 0x80100078, which stops the move there and
 * counts it (MC_HITS, at most two). */
void n_spider_EdgeCheck(void) {
    FRAME(0x30);
    MC_HITS = 0;
    u32 n = GV(u8, EP_EDGES_N);
    u32 w = GV(u32, EP_EDGES_N + 4);
    for (u32 i = 0; i < n; i++, w += 0x14) {
        if (i) LOOP_POLL(0x801003ECu);
        s32 px = GV(s32, MC_FROM), pz = GV(s32, MC_FROM + 8);
        s32 x0 = GV(s32, w), z0 = GV(s32, w + 4), x1 = GV(s32, w + 8), z1 = GV(s32, w + 12);
        s32 qz = GV(s32, MC_TO + 8);
        s32 dz = (s32)((u32)qz - (u32)z0);
        s32 adz = dz < 0 ? (s32)(0u - (u32)dz) : dz;
        if (0xEA60 < adz) continue;
        s32 qx = GV(s32, MC_TO);
        u32 mz = (u32)qz - (u32)pz, mx = (u32)qx - (u32)px;
        /* the edge's ends either side of the move, the move's ends either side of the edge */
        s32 a = (s32)(mz * ((u32)x0 - (u32)px) - mx * ((u32)z0 - (u32)pz));
        s32 b = (s32)(mz * ((u32)x1 - (u32)px) - mx * ((u32)z1 - (u32)pz));
        u32 ez = (u32)z1 - (u32)z0, ex = (u32)x1 - (u32)x0;
        s32 c = (s32)(ez * ((u32)qx - (u32)x0) - ex * (u32)dz);
        if (c < 0) continue;
        s32 d = (s32)(((u32)px - (u32)x0) * ez - ex * ((u32)pz - (u32)z0));
        int straddle = (a < 0) != (b < 0) || a == 0 || b == 0;
        if (straddle && (d <= 0 || c == 0) && (u32)a + (u32)b + (u32)c + (u32)d != 0)
            GCALL3(FN_S_EDGE_HIT, w, MC_FROM, MC_TO);
        if (MC_HITS >= 2) return;
    }
}

/* 8010041C (pos, step): check the move pos -> pos + step against the
 * edges (spider_EdgeCheck); returns how many it ran into. */
void n_spider_MoveCheck(void) {
    FRAME(0x18);
    u32 pos = A0, step = A1;
    for (u32 k = 0; k < 16; k += 4) GV(u32, MC_FROM + k) = GV(u32, pos + k);
    GV(u32, MC_TO + 0) = GV(u32, pos + 0) + GV(u32, step + 0);
    GV(u32, MC_TO + 4) = GV(u32, pos + 4) + GV(u32, step + 4);
    MC_STEP_PTR = step;
    GV(u32, MC_TO + 8) = GV(u32, pos + 8) + GV(u32, step + 8);
    n_spider_EdgeCheck();
    V0 = (u32)MC_HITS;
}

/* 801004AC (e): at an edge: stop (no movement, SW_FLAGS | 0x40) and go
 * to state 4. */
void n_spider_MoveStep(void) {
    FRAME(0x18);
    u32 e = A0;
    if ((u16)spider_call(n_spider_MoveCheck, EN_POS(e), EN_VEL(e)) == 0) return;
    u32 w = SW;
    EN_VZ(e) = 0;
    EN_VY(e) = 0;
    EN_VX(e) = 0;
    GV(u16, w + 0x24) |= 0x40;
    GCALL1(FN_S_STOPPED, e);
    EN_STATE(e) = 4;
}

/* 80100684 (e): seeing the player in its cone (+-11*0x28): strike
 * (action 0x13) within 1000 if SW_FLAGS & 0x2000, else (not 0x20) spit
 * (action 0x12) within 6000. */
void n_spider_Attack(void) {
    FRAME(0x18);
    u32 e = A0;
    if (!(EN_FLAGS(e) & EF_SEES)) return;
    if (spider_call(n_spider_PlayerInCone, e, 0x28) == 0) return;
    u16 f = SW_FLAGS;
    if (f & 0x2000) {
        if ((s32)GCALL1(FN_EN_DIST, e) >= 0x3E9) return;
        GCALL3(FN_EN_SET_ACTION, e, 0x13, EN_ANIM(e) == 3 ? 4 : 6);
        return;
    }
    if (f & 0x20) return;
    if ((s32)GCALL1(FN_EN_DIST, e) >= 0x1771) return;
    if (EN_ANIM(e) == 3) GCALL3(FN_EN_SET_ACTION, e, 0x12, 3);
    else GCALL4(FN_EN_SET_ACTION_B, e, 0x12, 2, 2);
}

/* The sway's sideways step (the result is unused, only the call is
 * kept): rot (8 bytes) at sp+0x10, out at sp+0x18. */
static void spider_SwayStep(u32 e, u32 sp, s32 dyaw, s32 drz, s32 speed) {
    u32 rot = sp + 0x10;
    MEM_W16(rot + 0, GV(u16, e + 0x1C4));
    MEM_W16(rot + 2, (u32)GV(u16, e + 0x1C6) + (u32)dyaw);
    MEM_W16(rot + 4, (u32)GV(u16, e + 0x1C8) + (u32)drz);
    gcall(FN_ROT_VELOCITY, rot, sp + 0x18, (u32)speed, 0);
}

/* 80100798 (e): the swaying gait: a step to one side then the other
 * (SW_GAIT, 0x10 frames on the floor, 0x40 on walls); on a wall keep it
 * between -0x258 and SW_FLOOR + 0x258 high. */
void n_spider_Sway(void) {
    FRAME(0x38);
    u32 e = A0;
    u32 w = SW;
    s32 side = (GV(s16, w + 0x2A) & 0x8000) ? 0x400 : -0x400;
    s32 lean = 0x40 - (s32)(GV(u16, w + 0x2A) & 0x7FFF);
    if (EN_Y(e) == 0 || (EN_FLAGS(e) & 0x200)) {
        if (EN_FLAGS(e) & 0x200) spider_SwayStep(e, sp, side, 0, lean);
        else spider_SwayStep(e, sp, side, 0, 0x40);
    } else {
        spider_SwayStep(e, sp, 0, side, lean);
        s32 y = (s32)((u32)EN_Y(e) + GV(u32, e + 0x880));
        if (!(y < -0x257)) {
            EN_Y(e) = -0x258;
            GV(u32, e + 0x880) = 0;
        } else {
            s32 lim = (s32)((u32)GV(s32, SW + 4) + 0x258);
            if (y < lim) {
                EN_Y(e) = lim;
                GV(u32, e + 0x880) = 0;
            }
        }
    }
    u32 w2 = SW;
    u32 g = (u32)GV(u16, w2 + 0x2A) + 1;
    int more = (s32)(g & 0x7FFF) < (EN_Y(e) == 0 ? 0x11 : 0x41);
    GV(u16, w2 + 0x2A) = (u16)g;
    if (!more) GV(u16, w2 + 0x2A) = (u16)((g ^ 0x8000) & 0x8000);
}

/* 80100C80 (e): after 600 frames of the same, with the player 3000 away
 * or more: rouse (SW_FLAGS | 0x200) at the type's speed. */
void n_spider_Wake(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 w = SW;
    s32 n = GV(s32, w + 0xC) + 1;
    if (n < 0x258) {
        GV(s32, w + 0xC) = n;
        return;
    }
    if ((s32)GCALL1(FN_EN_DIST, e) < 0xBB9) return;
    w = SW;
    GV(u32, w + 0xC) = 0;
    GV(u16, w + 0x24) |= 0x200;
    EN_SPEED(e) = (s16)GCALL2(FN_EN_BASE_SPEED, e, 0);
}

/* 80100FFC (from, to): the first wall the path crosses from its front, or
 * -1 (zombie_CrossedWall). */
void n_spider_CrossedWall(void) {
    FRAME(0x40);
    V0 = (u32)en_crossed_segment_poll(A0, A1, GV(u32, EP_WALLS_N + 4), GV(u8, EP_WALLS_N), 16, 1, 0x80101174u);
}

/* 80101918 (e): take this frame's hits: shots at a leg (body parts of
 * kind 2) blow it off on a big hit or at random when weak, legs of kinds
 * 3 and 4 are cut off (part kind -1); returns 0 if it died (action 0x17
 * on the floor, 0x18 elsewhere, state 3). */
void n_spider_TakeHits(void) {
    FRAME(0x28);
    u32 e = A0;
    for (s32 i = 0; i <= EN_NHITS(e); i++) {
        if (i) LOOP_POLL(0x80101B1Cu);
        u32 part = e + (u32)EN_HIT_PART(e, i) * 0x5C;
        s16 kind = GV(s16, part + 0x39A);
        s16 dmg = EN_HIT_DMG(e, i);
        switch (kind) {
        case 2: {
            s16 hp = EN_HP(e);
            int blow = 1;
            if ((s32)hp - (s32)dmg > 0 && dmg < 0x64) {
                if (hp >= 0xC8) blow = 0;
                else if ((en_rand() & 0xFF) < 0xB2) blow = 0;
            }
            if (blow) {
                GCALL2(FN_PART_BLOW, EN_SLOT(e), 5);
                EN_HP(e) = -1;
            }
            break;
        }
        case 3:
        case 4: {
            int cut = 1;
            if (dmg < 0x64) {
                if ((s32)GCALL1(FN_S_LEGS_LEFT, e) < 2) cut = 0;
                else if ((en_rand() & 0xFF) < 0x99) cut = 0;
            }
            if (cut) {
                u32 r = kind == 3 ? GCALL3(FN_PART_SEVER, EN_SLOT(e), 6, 0xE)
                                  : GCALL3(FN_PART_SEVER, EN_SLOT(e), 0xA, 0x12);
                if (r == 0) GV(s16, part + 0x39A) = -1;
            }
            break;
        }
        }
        EN_HP(e) = (s16)(GV(u16, e + 0x31E) - GV(u16, e + 0x330 + (u32)i * 2));
        if (EN_HP(e) <= 0) {
            EN_STATE(e) = 3;
            if (EN_Y(e) == 0) GCALL4(FN_EN_SET_ACTION_B, e, 0x17, 8, 2);
            else GCALL4(FN_EN_SET_ACTION_B, e, 0x18, 0, 2);
            V0 = 0;
            return;
        }
    }
    V0 = 1;
}

/* 80101B48 (e): shot: take the hits (alive: SW_FLAGS | 0x40), a spark at
 * the first part hit (template 0x80065B90 at the part's position). */
void n_spider_OnHit(void) {
    FRAME(0x70);
    u32 e = A0;
    EN_FLAGS(e) &= ~0x10u;
    if (spider_call(n_spider_TakeHits, e, 0) != 0) SW_FLAGS |= 0x40;
    u32 p = EN_HIT_PART(e, 0);
    u32 s = sp + 0x18;
    for (u32 k = 0; k < 0x20; k += 4) GS(u32, s + 4 + k) = GV(u32, HIT_SPARK_TEMPLATE + k);
    u32 obj = EN_BODY_OBJ(e, p);
    GS(u32, s + 0x18) = GV(u32, obj + 0x38);
    GS(u32, s + 0x1C) = GV(u32, EN_BODY_OBJ(e, p) + 0x3C);
    GS(u32, s + 0x20) = GV(u32, EN_BODY_OBJ(e, p) + 0x40);
    gcall5(sp, FN_EN_DRAW, s, 0, 0, 0, 4);
    EN_NHITS(e) = -1;
    GCALL1(FN_EN_HIT_PRE, e);
}

/* 80101D3C (e, spread): is the player in its view cone (turned round
 * when it is upside down)? (licker_PlayerInCone) */
void n_spider_PlayerInCone(void) {
    FRAME(0x50);
    V0 = en_player_in_cone(sp, A0, (s32)A1);
}

/* ------------------------------------------------------------------ */
/* Actions */

/* 80104328 (e): action 16 every frame: its sound now and then, the wake
 * timer, and once roused (SW_FLAGS 0x200) in steps 1-3 rear up (action
 * 0xD). */
void n_spider_CrawlPre(void) {
    FRAME(0x18);
    u32 e = A0;
    if ((ep_frameCount & 0xF) == 0) GCALL2(FN_EN_SET_SPEED, e, 2);
    A0 = e;
    n_spider_Wake();
    s16 step = EN_STEP(e);
    if (step >= 4 || step <= 0) return;
    u16 f = SW_FLAGS;
    if (!(f & 0x200)) return;
    SW_FLAGS = f & 0xFBFF;
    GCALL3(FN_EN_SET_ACTION, e, 0xD, (s32)EN_ANIM(e));
}

/* 801043B4 (e): action 16, crawling at the player: pick strike or not
 * (SW_FLAGS 0x2000) and set off (straight, or after anim 2); then turn to
 * the player (or round the wall between) with the swaying gait, and
 * attack when it can. */
void n_spider_CrawlStep(void) {
    FRAME(0x18);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0: {
        s16 step;
        if ((en_rand() & 0xFF) < 0x7F) {
            if ((en_rand() & 0xFF) < 0x4C) SW_FLAGS |= 0x2000;
            else SW_FLAGS &= 0xDFFF;
            step = 1;
        } else {
            if ((en_rand() & 0xFF) < 0x4C) SW_FLAGS |= 0x2000;
            else SW_FLAGS &= 0xDFFF;
            GCALL2(FN_EN_SET_ANIM, e, 2);
            step = 2;
        }
        EN_STEP(e) = step;
        EN_SPEED(e) = (s16)GCALL2(FN_EN_BASE_SPEED, e, 1);
        return;
    }
    case 1:
        if ((s32)spider_call(n_spider_CrossedWall, EN_POS(e), PLAYER_POS_ADDR) >= 0) {
            SW_FLAGS |= 0x1000;
            GCALL1(FN_S_AROUND_WALL, e);
        } else {
            u32 w = SW;
            if (GV(u16, w + 0x24) & 0x1000) GV(u16, w + 0x2A) = 0;
            SW_FLAGS &= 0xEFFF;
            GCALL1(FN_EN_TURN_TO_PLAYER, e);
            A0 = e;
            n_spider_Sway();
        }
        break;
    case 2:
        if (!(EN_FLAGS(e) & 8)) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 3, 4);
        EN_STEP(e) = 3;
        return;
    case 3:
        if ((s32)spider_call(n_spider_CrossedWall, EN_POS(e), PLAYER_POS_ADDR) >= 0)
            GCALL1(FN_S_AROUND_WALL, e);
        else
            GCALL1(FN_EN_TURN_TO_PLAYER, e);
        break;
    default:
        return;
    }
    A0 = e;
    n_spider_Attack();
}

/* 8010463C (e): action 18 every frame: the wake timer. */
void n_spider_LandPre(void) {
    FRAME(0x18);
    n_spider_Wake();
}

/* 8010465C (e): action 18, landing: the landing animation (3), the
 * landing thud (spark mode 9, sound 3), a pause of 15 frames, then rear
 * up (action 0xD, if roused) or move on: action 0x10 on the floor, 0x14
 * upside down, else 0x15 (4 if roused). */
void n_spider_LandStep(void) {
    FRAME(0x28);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        if (EN_ANIM(e) != 2) { EN_STEP(e) = 1; return; }
        if (!(EN_FLAGS(e) & 8)) return;
        GCALL3(FN_EN_SET_ANIM_B, e, 3, 2);
        EN_STEP(e) = 1;
        return;
    case 1:
        gcall5(sp, FN_EN_DRAW, e, 0, 0, 0, 9);
        GCALL2(FN_EN_SET_SPEED, e, 3);
        SW_TIMER = 0;
        GCALL2(FN_EN_SET_ANIM, e, 1);
        EN_STEP(e) = 2;
        return;
    case 2: {
        u32 w = SW;
        s32 t = GV(s32, w + 0x14) + 1;
        GV(s32, w + 0x14) = t;
        if (t < 0xF) return;
        u16 f = GV(u16, w + 0x24);
        u32 act, anim;
        if (EN_Y(e) >= 0) {
            if (f & 0x200) { GV(u16, w + 0x24) = f & 0xFBFF; act = 0xD; anim = (u32)(s32)EN_ANIM(e); }
            else { act = 0x10; anim = 1; }
        } else if (EN_FLAGS(e) & 0x200) {
            if (f & 0x200) { GV(u16, w + 0x24) = f & 0xFBFF; act = 0xD; anim = (u32)(s32)EN_ANIM(e); }
            else { act = 0x14; anim = 1; }
        } else {
            if (f & 0x200) { GV(u16, w + 0x24) = f & 0xFBFF; act = 4; }
            else act = 0x15;
            anim = 1;
        }
        GCALL3(FN_EN_SET_ACTION, e, act, anim);
        return;
    }
    }
}

/* 80104CD4: action 22 (death), nothing every frame. */
void n_spider_DiePre(void) {
}

/* 80104CDC (e): action 22, dying: two bursts at its body (+0x16C's
 * 0x50 bytes from +0x50, at its position and 0x100 off), counted as
 * killed, its death animation; at the end lie still (+0x320 | 1). */
void n_spider_DieStep(void) {
    FRAME(0x70);
    u32 e = A0;
    switch (EN_STEP(e)) {
    case 0: {
        u32 s = sp + 0x18;
        u32 src = GV(u32, e + 0x16C) + 0x50;
        for (u32 k = 0; k < 0x50; k += 0x10) {
            if (k) LOOP_POLL(0x80104D40u);
            for (u32 j = 0; j < 0x10; j += 4) GS(u32, s + k + j) = GV(u32, src + k + j);
        }
        GS(u32, s + 0x18) += (u32)EN_X(e);
        GS(u32, s + 0x1C) += (u32)EN_Y(e);
        GS(u32, s + 0x20) += (u32)EN_Z(e);
        gcall5(sp, FN_EN_DRAW, s, 0, 0, 0, 5);
        GS(u32, s + 0x18) += 0x100;
        GS(u32, s + 0x20) += 0x100;
        GS(u32, s + 0x1C) += 0x100;
        gcall5(sp, FN_EN_DRAW, s, 0, 0, 0, 4);
        GCALL2(FN_EN_KILLED, e, (s32)EN_ROOMID(e));
        EN_FLAGS(e) |= 0x10006;
        EN_STEP(e) += 1;
        gcall5(sp, FN_EN_DRAW, e, 3, 0, 0, 2);
        return;
    }
    case 1:
        if (!(EN_FLAGS(e) & 8)) return;
        EN_FLAGS(e) |= 1;
        EN_STEP(e) += 1;
        return;
    }
}

/* ------------------------------------------------------------------ */
/* Per frame */

/* 80105300 (e): state 1: the action's handlers; its footsteps (spark
 * mode 2) while it moves or turns, not upside down; no movement once the
 * animation ends or in anim 0. */
void n_spider_StateActive(void) {
    FRAME(0x28);
    u32 e = A0;
    u16 yaw = GV(u16, e + 0x1C6);
    GCALL1(GV(u32, SPIDER_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    if (EN_PHASE(e) < 0)
        GCALL1(GV(u32, SPIDER_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
    if ((EN_VX(e) != 0 || EN_VY(e) != 0 || EN_VZ(e) != 0 || EN_YAW(e) != (s16)yaw) &&
        !(EN_FLAGS(e) & 0x200))
        gcall5(sp, FN_EN_DRAW, e, 2, 0, 0, 2);
    u32 an = EN_ANIMSTATE(e);
    if (GV(u16, an + 0x14) == GV(u16, an + 0xE)) {
        EN_VZ(e) = 0;
        EN_VX(e) = 0;
    }
    if (EN_ANIM(e) == 0) {
        EN_VZ(e) = 0;
        EN_VX(e) = 0;
    }
}

/* 801054B0 (e): states 2/3: both of the action's handlers. */
void n_spider_StateBoth(void) {
    FRAME(0x18);
    u32 e = A0;
    GCALL1(GV(u32, SPIDER_ACT_PRE + (u32)((s32)EN_ACTION(e) << 2)), e);
    GCALL1(GV(u32, SPIDER_ACT_STEP + (u32)((s32)EN_ACTION(e) << 2)), e);
}

/* 80105520 (e): its shadow object (+0x8BC) at its height. */
void n_spider_ShadowHeight(void) {
    u32 e = A0;
    V0 = (u32)EN_Y(e);
    GV(u32, GV(u32, e + 0x8BC) + 0xB0) = V0;
}

/* 8010569C (e): a spider's frame (see the top of the file). */
void n_spider_Update(void) {
    FRAME(0x20);
    u32 e = A0;
    u32 handler = GV(u32, SPIDER_STATES + (u32)((s32)EN_STATE(e) << 2));
    SW = SPIDER_WORK_BASE + (u32)EN_SLOT(e) * SPIDER_WORK_SIZE;
    GCALL1(handler, e);
    if (EN_FLAGS(e) & EF_SHOT) {
        GCALL2(FN_EN_SET_SPEED, e, 1);
        A0 = e;
        n_spider_OnHit();
        GCALL1(FN_EN_HIT_POST, e);
    }
    A0 = e;
    n_spider_ShadowHeight();
    A0 = e;
    n_spider_MoveStep();
}

/* 80100030 (e): how many of its body parts are legs still on (kind 3 or
 * 4), up to the list's end (+0x392 < 0). */
void n_spider_LegsLeft(void) {
    u32 p = A0;
    u32 n = 0;
    if (GV(s16, p + 0x392) >= 0) {
        for (;;) {
            if ((u32)(GV(u16, p + 0x39A) - 3) < 2) n++;
            p += 0x5C;
            if (GV(s16, p + 0x392) < 0) break;
            LOOP_POLL(0x80100068u);
        }
    }
    V0 = n;
}

/* 8010053C (e): stopped (SW flag 0x40, cleared): on the ceiling drop
 * (action 0xE), else action 0x19; else within 4000, once per approach
 * (SW flag 0x800, cleared farther off), 76/256 of the time: on the
 * ceiling drop, else on a wall (not upright or upside down, not on its
 * side the usual way) action 0xF. */
void n_spider_Stopped(void) {
    FRAME(0x20);
    const u32 e = A0;
    const u16 f = SW_FLAGS;
    if (f & 0x40) {
        SW_FLAGS = f & 0xFFBF;
        if (EN_FLAGS(e) & 0x200) GCALL4(FN_EN_SET_ACTION_B, e, 0xE, 0, 4);
        else GCALL4(FN_EN_SET_ACTION_B, e, 0x19, (u32)(s32)EN_ANIM(e), 4);
        return;
    }
    if (!((s32)GCALL1(FN_EN_DIST, e) < 0xFA1)) {
        SW_FLAGS &= 0xF7FF;
        return;
    }
    const u16 g = SW_FLAGS;
    if (g & 0x800) return;
    SW_FLAGS = g | 0x800;
    if (!((s32)(en_rand() & 0xFF) < 0x4C)) return;
    if (EN_FLAGS(e) & 0x200) {
        GCALL4(FN_EN_SET_ACTION_B, e, 0xE, 0, 4);
        return;
    }
    const u32 rot = GV(u32, e + 0x1C4);
    if ((rot & 0x04000400u) == 0x04000000u) return;
    const u32 r = rot & 0x0FFF0FFFu;
    if (r == 0 || r == 0x800 || r == 0x08000000u || r == 0x08000800u) return;
    GCALL4(FN_EN_SET_ACTION_B, e, 0xF, (u32)(s32)EN_ANIM(e), 4);
}

/* 80100AE0 (e): roused (SW flag 0x100; shot, half the time; firing or
 * the player running within 8000; seen (0x40); or now and then after
 * 150 idle frames): on the floor action 0x10, else 0x11 (flags 0x800,
 * 0x2000 off); shot the other half of the time: action 0x12 (SW flags
 * 0xC400 on, 0x200 off). */
void n_spider_Rouse(void) {
    FRAME(0x20);
    const u32 e = A0;
    int roused = 0;
    if (SW_FLAGS & 0x100) {
        roused = 1;
    } else if (EN_FLAGS(e) & 0x10) {
        if ((s32)(en_rand() & 0xFF) < 0x7F) roused = 1;
        else {
            const u32 w = SW;
            const u16 f = GV(u16, w + 0x24);
            GV(s32, w + 0xC) = 0;
            GV(u16, w + 0x24) = (u16)((f & 0xFDFF) | 0xC400);
            GCALL3(FN_EN_SET_ACTION, e, 0x12, (u32)(s32)EN_ANIM(e));
            return;
        }
    } else {
        if (g_fireRequest != 0 && (s32)GCALL1(FN_EN_DIST, e) < 0x1F41) roused = 1;
        else if (g_playerMoveSpeed < -0x50 && (s32)GCALL1(FN_EN_DIST, e) < 0x1F41) roused = 1;
        else {
            const u32 w = SW;
            const s32 n = GV(s32, w + 0xC) + 1;
            GV(s32, w + 0xC) = n;
            if (!(n < 0x96)) {
                GV(s32, w + 0xC) = 0;
                if ((s32)(en_rand() & 0xFF) < 0x7F) roused = 1;
            }
            if (!roused && (EN_FLAGS(e) & 0x40)) roused = 1;
            if (!roused) return;
        }
    }
    const u32 w = SW;
    const u16 f = GV(u16, w + 0x24);
    GV(s32, w + 0xC) = 0;
    GV(u16, w + 0x24) = (u16)((f | 0x400) & 0x3CFF);
    if (EN_Y(e) >= 0) {
        GCALL3(FN_EN_SET_ACTION, e, 0x10, (u32)(s32)EN_ANIM(e));
        return;
    }
    GCALL3(FN_EN_SET_ACTION, e, 0x11, (u32)(s32)EN_ANIM(e));
    SW_FLAGS &= 0xD7FF;
}

/* 80100D08 (e): turning on the spot (SW +0x22 left of the turn, 0x20 a
 * frame: SW flag 0x8000 one way, 0x4000 the other; at the end the
 * facing snapped to an eighth); on a wall (rot.x & 0x400) 0x80100E20. */
void n_spider_Turn(void) {
    FRAME(0x28);
    const u32 e = A0;
    if (GV(u16, e + 0x1C4) & 0x400) {
        GCALL1(0x80100E20u, e);
        return;
    }
    u32 w = SW;
    if (GV(s16, w + 0x24) & 0x8000) {
        GV(u16, w + 0x22) -= 0x20;
        if (GV(s16, w + 0x22) < 0) {
            GV(u16, e + 0x1C6) &= 0xE00;
            GV(u16, w + 0x24) &= 0x7FFF;
        } else {
            GV(u16, e + 0x1C6) += 0x20;
        }
    }
    w = SW;
    if (!(GV(u16, w + 0x24) & 0x4000)) return;
    GV(u16, w + 0x22) -= 0x20;
    if (GV(s16, w + 0x22) < 0) {
        GV(u16, e + 0x1C6) &= 0xE00;
        GV(u16, w + 0x24) &= 0xBFFF;
    } else {
        GV(u16, e + 0x1C6) -= 0x20;
    }
}

/* 801011A4 (from, to): the first area edge (0x800B60D0 count, list at
 * 0x800B60D4, 20 bytes each) the path crosses, or -1 (the products'
 * signs, as the game takes them). */
void n_spider_CrossedEdge(void) {
    FRAME(0x40);
    const u32 from = A0, to = A1;
    const u32 n = GV(u8, 0x800B60D0);
    u32 w = GV(u32, 0x800B60D4);
    for (u32 i = 0; i < n; ) {
        const s32 ax = GV(s32, w), az = GV(s32, w + 4), bx = GV(s32, w + 8), bz = GV(s32, w + 0xC);
        GS(s32, sp + 0) = ax;
        GS(s32, sp + 8) = az;
        GS(s32, sp + 0x10) = bx;
        GS(s32, sp + 0x18) = bz;
        const u32 px = GS(u32, from), pz = GS(u32, from + 8), qx = GS(u32, to), qz = GS(u32, to + 8);
        const u32 ex = (u32)(bx - ax), ez = (u32)(bz - az);
        const u32 s1 = ez * (px - (u32)ax) - ex * (pz - (u32)az);
        const u32 s2 = ez * (qx - (u32)ax) - ex * (qz - (u32)az);
        const u32 dx = qx - px, dz = qz - pz;
        const u32 s3 = dz * ((u32)ax - px) - dx * ((u32)az - pz);
        const u32 s4 = dz * ((u32)bx - px) - dx * ((u32)bz - pz);
        if ((s32)(s1 * s2) < 0 && (s32)(s3 * s4) < 0) { V0 = i; return; }
        i++;
        w += 0x14;
        if (!(i < n)) break;
        LOOP_POLL(0x801012E0u);
    }
    V0 = (u32)-1;
}

/* 8010148C (e): a step on at its speed (+0x87C): crossing an area edge,
 * it stops (1); else 0. */
void n_spider_MoveBlocked(void) {
    FRAME(0x30);
    const u32 e = A0;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)(s32)EN_SPEED(e));
    const u32 v = sp + 0x10;
    GS(s32, v) = EN_X(e) + EN_VX(e);
    GS(s32, v + 4) = EN_Y(e) + EN_VY(e);
    GS(s32, v + 8) = EN_Z(e) + EN_VZ(e);
    if ((s32)spider_call(n_spider_CrossedEdge, EN_POS(e), v) >= 0) {
        EN_VZ(e) = 0;
        EN_VY(e) = 0;
        EN_VX(e) = 0;
        V0 = 1;
        return;
    }
    V0 = 0;
}

/* 80101658 (e, done): unless `done`, round its facing (& 0xEE0) and turn
 * the rest of the way to the eighth (SW +0x22, SW flag 0x4000 or 0x8000
 * by the side; under 0x20: none, 1). */
void n_spider_TurnTo(void) {
    const u32 e = A0;
    if (A1 != 0) { V0 = 1; return; }
    const u16 yaw = GV(u16, e + 0x1C6);
    const u16 a = yaw & 0xEE0;
    GV(u16, e + 0x1C6) = a;
    const u32 w = SW;
    GV(u16, w + 0x22) = (u16)((yaw & 0xE00) - a);
    const s32 d = GV(s16, w + 0x22);
    const s32 ad = d < 0 ? -d : d;
    if (ad < 0x20 || d == 0) {
        GV(u16, w + 0x24) &= 0x3FFF;
        V0 = 1;
        return;
    }
    GV(u16, w + 0x24) |= d < 0 ? 0x4000 : 0x8000;
    const u32 w2 = SW;
    s32 t = GV(s16, w2 + 0x22);
    if (t < 0) t = -t;
    GV(u16, w2 + 0x22) = (u16)t;
    V0 = 0;
}

/* 80101C58 (e, wall): its distance to wall `wall`. */
void n_spider_WallDist(void) {
    FRAME(0x38);
    const u32 e = A0;
    const u32 w = GV(u32, 0x800B60CC) + (A1 << 4);
    GS(u32, sp + 0x10) = GV(u32, w + 0);
    GS(u32, sp + 0x18) = GV(u32, w + 4);
    GS(u32, sp + 0x20) = GV(u32, w + 8);
    GS(u32, sp + 0x28) = GV(u32, w + 12);
    V0 = GCALL3(FN_LINE_DIST, sp + 0x10, sp + 0x20, EN_POS(e));
}

/* 80101CB4 (e): which side of its facing line the player is on. */
void n_spider_PlayerSide(void) {
    FRAME(0x30);
    const u32 e = A0;
    const u32 v = sp + 0x10;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), v, (u32)-0x64);
    GS(s32, v) += EN_X(e);
    GS(s32, v + 4) += EN_Y(e);
    GS(s32, v + 8) += EN_Z(e);
    V0 = GCALL4(FN_LINE_SIDE, EN_POS(e), v, GV(u32, g_player + 0x18), GV(u32, g_player + 0x20));
}

/* 80101EC4 (e, k): the wall within k x 20 steps ahead, or -1. */
void n_spider_WallAhead(void) {
    FRAME(0x30);
    const u32 e = A0;
    const u32 v = sp + 0x10;
    GCALL3(FN_ROT_VELOCITY, EN_ROT(e), v, (u32)-(s32)A1);
    GS(s32, v) = GS(s32, v) * 20 + EN_X(e);
    GS(s32, v + 4) = GS(s32, v + 4) * 20 + EN_Y(e);
    GS(s32, v + 8) = GS(s32, v + 8) * 20 + EN_Z(e);
    V0 = spider_call(n_spider_CrossedWall, EN_POS(e), v);
}

/* 80101F74 (e): crawling round a wall in the way (SW +0x18: 0 straight
 * on, 1 turning left, 2 right; SW +0x1C the facing aimed for): pick the
 * way from the walls ahead and a quarter turn either way, the player's
 * side and the wall's distance; then turn 0x16 a frame until the way
 * ahead is clear, or step on. */
void n_spider_AroundWall(void) {
    FRAME(0x30);
    const u32 e = A0;
    if (GV(s32, SW + 0x18) == 0) {
        s32 way = 0;
        const s32 A = (s32)spider_call(n_spider_WallAhead, e, 0x64);
        int decided = 0;
        if (A == -1 && spider_call(n_spider_PlayerInCone, e, 0x28) != 0) decided = 1;
        if (!decided) {
            const u16 yaw = GV(u16, e + 0x1C6);
            GV(u16, e + 0x1C6) = (yaw + 0x400) & 0xFFF;
            const s32 wl = (s32)spider_call(n_spider_WallAhead, e, 0x64);
            GV(u16, e + 0x1C6) = (GV(u16, e + 0x1C6) - 0x800) & 0xFFF;
            const s32 wr = (s32)spider_call(n_spider_WallAhead, e, 0x64);
            GV(u16, e + 0x1C6) = yaw;
            const s32 side = (s32)spider_call(n_spider_PlayerSide, e, 0);
            if (side >= 0 && wl == -1) way = 1;
            else if (side < 0 && wr == -1) way = 2;
            else if (A == wl && A != -1) way = 2;
            else if (A == wr && A != -1) { LOOP_POLL(0x80102064u); way = 1; }
            else if (wl != -1 && wr == -1 && side < 0) way = 2;
            else if (wl == -1 && wr != -1 && side >= 0) { LOOP_POLL(0x80102098u); way = 1; }
            else if (wl == -1 && wr == -1) way = side < 0 ? 2 : 1;
            else if ((s32)spider_call(n_spider_WallDist, e, (u32)A) < 0x1F4) {
                if (A != -1) way = side < 0 ? 2 : 1;
            }
        }
        const u32 w = SW;
        GV(s32, w + 0x18) = way;
        if (way == 1 || way == 2) {
            const u32 y = (GV(u16, e + 0x1C6) & 0xFFF) + 0x1000;
            GV(u16, e + 0x1C6) = (u16)y;
            GV(u32, w + 0x1C) = way == 1 ? y + 0x400 : y - 0x400;
        }
    }
    const s32 m = GV(s32, SW + 0x18);
    if (m == 0) {
        GCALL3(FN_ROT_VELOCITY, EN_ROT(e), EN_VEL(e), (u32)(s32)EN_SPEED(e));
        return;
    }
    if (m != 1 && m != 2) return;
    GV(u16, e + 0x1C6) += m == 1 ? 0x16 : (u16)-0x16;
    if ((s32)spider_call(n_spider_WallAhead, e, 0x64) != -1) return;
    GV(u16, e + 0x1C6) &= 0xFFF;
    GV(s32, SW + 0x18) = 0;
}

/* 80102230 (e): action 0 every frame: roused? */
void n_spider_RestPre(void) {
    FRAME(0x18);
    n_spider_Rouse();
}

/* 80102250 (e): action 0: the player within 8000: wander (action 1),
 * counters cleared. */
void n_spider_RestStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (!((s32)GCALL1(FN_EN_DIST, e) < 0x1F41)) return;
    GCALL3(FN_EN_SET_ACTION, e, 1, 1);
    const u32 w = SW;
    GV(s32, w + 0xC) = 0;
    GV(s32, w + 0x10) = 0;
}

/* 801022A0 (e): action 1 every frame: the turn, roused? */
void n_spider_WanderPre(void) {
    FRAME(0x18);
    const u32 e = A0;
    spider_call(n_spider_Turn, e, 0);
    spider_call(n_spider_Rouse, e, 0);
}

/* 801022CC (e): action 1, wandering: step 0 not turning: blocked by a
 * wall (0x20), the second kind (type 0x10) half the time high on the
 * ceiling over no edge (0x80101398) drops (action 2, or 9 upside down);
 * else round the wall (0x80100F38); free: on (stopped at the edges), and
 * every 60 frames (or when stopped) at random by 0x80105B94's odds: rest
 * 150-153 frames (step 1), or turn an eighth or a quarter either way;
 * step 1 the rest. */
void n_spider_WanderStep(void) {
    FRAME(0x20);
    const u32 e = A0;
    switch (EN_STEP(e)) {
    case 0: {
        if (GV(s16, SW + 0x24) & 0xC000) return;
        if (EN_FLAGS(e) & 0x20) {
            if (EN_TYPE(e) == 0x10 && (s32)(en_rand() & 0xFF) < 0x7F &&
                (s32)GCALL1(0x80101398u, e) < 0 && GV(s32, SW + 4) < -0xB9F) {
                if (!(EN_FLAGS(e) & 0x200)) GCALL3(FN_EN_SET_ACTION, e, 2, (u32)(s32)EN_ANIM(e));
                else GCALL3(FN_EN_SET_ACTION, e, 9, (u32)(s32)EN_ANIM(e));
                return;
            }
            GCALL1(0x80100F38u, e);
            return;
        }
        if (spider_call(n_spider_MoveBlocked, e, 0) == 0) {
            const u32 w = SW;
            const s32 n = GV(s32, w + 0x10) + 1;
            GV(s32, w + 0x10) = n;
            if (n < 0x3C) return;
        }
        GV(s32, SW + 0x10) = 0;
        const s32 r = (s32)(en_rand() & 0xFF);
        u32 k = 0;
        for (;;) {
            const s32 t = GV(s32, 0x80105B94 + k * 4) * 51 / 20;
            if (!(t < r)) break;
            k++;
            if (!((s32)k < 4)) break;
            LOOP_POLL(0x8010246Cu);
        }
        if (!(k < 5)) return;
        LOOP_POLL(0x80102494u);
        const u32 w = SW;
        switch (k) {
        case 0:
            GV(s32, w + 0x14) = (s32)(en_rand() & 3) + 0x96;
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            return;
        case 1: case 2:
            GV(u16, w + 0x24) |= 0x4000;
            GV(u16, w + 0x22) = (u16)(k << 9);
            GV(u16, w + 0x20) = (u16)(GV(u16, e + 0x1C6) - (k << 9));
            return;
        default:
            GV(u16, w + 0x24) |= 0x8000;
            GV(u16, w + 0x22) = (u16)((k - 2) << 9);
            GV(u16, w + 0x20) = (u16)(GV(u16, e + 0x1C6) + ((k - 2) << 9));
            return;
        }
    }
    case 1: {
        const u32 w = SW;
        const s32 t = GV(s32, w + 0x14) - 1;
        GV(s32, w + 0x14) = t;
        if (t == 0) EN_STEP(e) = 0;
        return;
    }
    }
}

/* 80103EE8: action 13 every frame: nothing. */
void n_spider_Act13Pre(void) {
}

/* 80103EF0 (e): action 13, squaring up: step 0 the turn to the nearest
 * eighth (spider_TurnTo); then turning, and done, wander (action 1). */
void n_spider_TurnStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    switch (EN_STEP(e)) {
    case 0:
        spider_call(n_spider_TurnTo, e, 0);
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    case 1:
        spider_call(n_spider_Turn, e, 0);
        if (GV(s16, SW + 0x24) & 0xC000) return;
        GCALL3(FN_EN_SET_ACTION, e, 1, 1);
        return;
    }
}

/* 80103F84: action 14 every frame: nothing. */
void n_spider_Act14Pre(void) {
}

/* 80103F8C (e): action 14, dropping off the ceiling and righting itself
 * (rot.z half a turn, 0x100 a frame, falling half again faster each
 * frame from 0x50); on the floor animation 5; at its end upright
 * (0x8000, 0x200 off, SW flags 0xC000 off), action 0x10. */
void n_spider_FlipStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    switch (EN_STEP(e)) {
    case 0: {
        const u32 w = SW;
        GV(s32, w + 0x10) = 0x50;
        GV(u16, w + 0x22) = 0x800;
        GV(u16, w + 0x20) = (GV(u16, e + 0x1C8) + 0x800) & 0xFFF;
        EN_STEP(e) = (s16)(EN_STEP(e) + 1);
        return;
    }
    case 1: {
        const u32 w = SW;
        const s32 y = EN_Y(e) + GV(s32, w + 0x10);
        if (y >= 0) {
            EN_Y(e) = 0;
            GV(u16, e + 0x1C8) = GV(u16, w + 0x20);
            GCALL3(FN_EN_SET_ANIM_B, e, 5, 4);
            EN_STEP(e) = (s16)(EN_STEP(e) + 1);
            return;
        }
        EN_Y(e) = y;
        const s32 v = GV(s32, w + 0x10);
        GV(s32, w + 0x10) = v + v / 2;
        if (GV(s16, w + 0x22) - 0x100 < 0) return;
        GV(u16, w + 0x22) -= 0x100;
        GV(u16, e + 0x1C8) += 0x100;
        return;
    }
    case 2:
        if (!(EN_FLAGS(e) & 8)) return;
        EN_FLAGS(e) = EN_FLAGS(e) & 0xFFFF7FFFu & ~0x200u;
        SW_FLAGS &= 0x3FFF;
        GCALL4(FN_EN_SET_ACTION_B, e, 0x10, 1, 2);
        return;
    }
}

/* 801045DC: action 17 every frame: nothing. */
void n_spider_Act17Pre(void) {
}

/* 801045E4 (e): action 17: at once action 0x14 on the ceiling, else
 * 0x15. */
void n_spider_Act17Step(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (EN_STEP(e) != 0) return;
    GCALL3(FN_EN_SET_ACTION, e, (EN_FLAGS(e) & 0x200) ? 0x14 : 0x15, (u32)(s32)EN_ANIM(e));
}

/* 801049F0 (e): action 20 every frame: speed 2 every 16th frame, the
 * wake check, stopped?; at step 0 roused (SW flag 0x200): action 0xD
 * (SW flag 0x400 off). */
void n_spider_StrikePre(void) {
    FRAME(0x18);
    const u32 e = A0;
    if ((ep_frameCount & 0xF) == 0) GCALL2(FN_EN_SET_SPEED, e, 2);
    spider_call(n_spider_Wake, e, 0);
    spider_call(n_spider_Stopped, e, 0);
    if (EN_STEP(e) != 0) return;
    const u32 w = SW;
    const u16 f = GV(u16, w + 0x24);
    if (!(f & 0x200)) return;
    GV(u16, w + 0x24) = f & 0xFBFF;
    GCALL3(FN_EN_SET_ACTION, e, 0xD, (u32)(s32)EN_ANIM(e));
}

/* 80104A78 (e): action 20: at step 0 turn to the player, sway, attack. */
void n_spider_StrikeStep(void) {
    FRAME(0x18);
    const u32 e = A0;
    if (EN_STEP(e) != 0) return;
    GCALL1(FN_EN_TURN_TO_PLAYER, e);
    spider_call(n_spider_Sway, e, 0);
    spider_call(n_spider_Attack, e, 0);
}

/* 80105530 (spawn, e): set up a spider: its model and hooks (type 0x11's
 * own), speed; above the floor upside down (rot.x 0x800, flags 0x8200);
 * its work block cleared and made current (flag 0x20 in stage 0 room 5,
 * and for odd slots in stage 3 room 7). */
void n_spider_Init(void) {
    FRAME(0x18);
    const u32 spawn = A0, e = A1;
    GV(u32, 0x800BBB80 + GS(u32, spawn) * 4) = 0x80105B20;
    GV(u32, e + 0x898) = 0;
    GV(u32, e + 0x840) = EN_TYPE(e) == 0x11 ? 0x80105A2C : 0x80105938;
    GV(u32, e + 0x844) = 0x80105B84;
    GV(u16, e + 0x866) = (u16)GCALL2(FN_EN_BASE_SPEED, e, 0);
    if (EN_Y(e) < 0) {
        GV(u16, e + 0x1C4) = 0x800;
        EN_FLAGS(e) |= 0x8200;
    }
    const u32 w = SPIDER_WORK_BASE + (u32)EN_SLOT(e) * SPIDER_WORK_SIZE;
    SW = w;
    GV(u32, w + 0) = 0;
    GV(u32, w + 4) = 0;
    GV(u32, w + 0xC) = 0;
    GV(u32, w + 0x10) = 0;
    GV(u32, w + 0x14) = 0;
    GV(u32, w + 0x18) = 0;
    GV(u32, w + 0x1C) = 0;
    GV(u16, w + 0x20) = 0;
    GV(u16, w + 0x24) = 0;
    const s32 stage = GV(s32, 0x800A866C);
    if (stage == 0 && GV(s32, 0x800B3F08) == 5) GV(u16, w + 0x24) = 0x20;
    if (GV(s32, 0x800A866C) == 3 && GV(s32, 0x800B3F08) == 7 && (EN_SLOT(e) & 1)) SW_FLAGS |= 0x20;
}

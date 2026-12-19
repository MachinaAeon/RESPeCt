/* Stage program 27 (STAGPROG overlay 27: stage 12): the per-frame room
 * hook (rooms 2, 5, 8 and 10) and its "not shooting" test.
 *
 * Rooms 2, 5 and 10 have breakable things (0x5C-byte records from
 * 0x800F5784, the same records numbered on from room to room): while the
 * player shoots, each one not yet broken (its event flag) that the shot
 * reached (stage27_TargetHit) breaks: two sounds, its VRAM patch copied over the
 * intact picture (MoveImage), the flag, debris (F_EN_DRAW) and, for some,
 * its target record's depth changed. Room 2 also sets its light levels by
 * an event flag, room 5 shows a message once two flags are set, room 8
 * cycles a palette.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"
#include "poll.h"

void n_stage27_Room5Clear(void);
void n_stage27_InReach(void);
void n_stage27_TargetHit(void);
void n_stage27_NotFiring(void);
void n_stage27_RoomFrame(void);
void n_stage27_InitHooks(void);
void n_stage27_RoomTable(void);
void n_stage27_RoomEnter(void);
void n_stage27_MusicCheck(void);
void n_stage27_Room10Frame(void);
void n_stage27_Room10Near(void);
void n_stage27_Room8Frame(void);
void n_stage27_OpSlide(void);

#define g_lastButtons   0x800F5960u           /* u16 */
#define g_lightIdx      GV(u16, 0x800F5956)   /* s16, room 8 */
#define g_room5Message  GV(u8, 0x800F576C)
#define TARGETS         0x800F5784u           /* 0x5C-byte records */
#define TARGET_SIZE     0x5C
#define F_TARGET_HIT    0x800F3BE4u           /* stage27_TargetHit (target, target id) */
#define F_NOT_FIRING    0x800F3EB8u
#define F_ROOM8_FRAME   0x800F4978u           /* stage27_Room8Frame (0) */
#define F_ROOM10_FRAME  0x800F4704u           /* stage27_Room10Frame */

/* 800F37E4 (target): room 5: is the way from the player to the target
 * clear (stage_Room5Clear)? */
void n_stage27_Room5Clear(void) { stage_Room5Clear(0x800F39A0u); }

/* 800F39DC (target): is the target's edge in reach (stage_InReach)? */
void n_stage27_InReach(void) { stage_InReach(); }

/* 800F3BE4 (target, id): did the shot reach the breakable thing
 * (stage_TargetHit)? */
void n_stage27_TargetHit(void) { stage_TargetHit(0x800F39DCu, 0x800F37E4u, 0x800F3BE4u); }

/* 800F3EB8 (result): *result = is the player not shooting
 * (stage_NotFiring, last buttons at 0x800F5960). */
void n_stage27_NotFiring(void) {
    V0 = stage_NotFiringResult(A0, g_lastButtons);
}

/* Breakable thing n (its event flag, target id at `id`, patch place at
 * `place`: u16 x, y): if not broken and the shot reached it, break it
 * (sounds in bank b and b+1, patch `rect`). 1 if it broke. */
static u32 target_try(u32 sp, u32 n, u32 flag, u32 id, u32 rect, u32 place, u32 bank) {
    u32 t = TARGETS + n * TARGET_SIZE;
    if (flag_test(EVENT_FLAGS, flag)) return 0;
    if (GCALL2(F_TARGET_HIT, t, (u32)(s32)GV(s16, id)) == 0) return 0;
    sound_at(6, bank);
    sound_at(6, bank + 1);
    GCALL3(F_MOVE_IMAGE, rect, GV(u16, place), GV(u16, place + 2));
    GCALL1(F_DRAW_SYNC, 0);
    flag_set(EVENT_FLAGS, flag);
    GS(u32, sp + 0x10) = 0xE;
    GCALL4(F_EN_DRAW, t, 0, 0, 0);
    return 1;
}

/* Its target record's depth (+0x10 of the 0x14-byte record). */
static void target_depth(u32 list, u32 id, s32 depth) {
    GV(s32, list + (u32)(s32)GV(s16, id) * 0x14 + 0x10) = depth;
}

/* 800F3FC4: every frame, by room. Returns 0. */
void n_stage27_RoomFrame(void) {
    FRAME(0x60);
    u32 idle = sp + 0x30;
    switch (g_room) {
    case 2:
        GCALL1(F_NOT_FIRING, idle);
        if (GS(u32, idle) == 0) {
            u32 list = g_targetList;
            stage_Rect(sp + 0x18, 0x300, 0x68, 0xF, 0x3F);
            for (u32 i = 0; i < 5; i++) {
                u32 id = 0x800F56D4u + i * 2;
                if (target_try(sp, i, 0x19 + i, id, sp + 0x18, 0x800F56C0u + i * 4, 2))
                    target_depth(list, id, -0x4F7);
            }
        }
        {
            u8 l = flag_test(EVENT_FLAGS, 0x96) ? 0x1B : 0x18;
            GV(u8, LIGHTS) = l;
            GV(u8, LIGHTS + 8) = l;
        }
        break;
    case 5:
        GCALL1(F_NOT_FIRING, idle);
        if (GS(u32, idle) == 0) {
            u32 list = g_targetList;
            u32 rect = sp + 0x20;
            stage_Rect(rect, 0x370, 0x40, 0x10, 0x40);
            target_try(sp, 0, 0x1E, 0x800F5730u, rect, 0x800F5720u, 1);
            stage_Rect(rect, 0x354, 0x80, 0x14, 0x50);
            for (u32 i = 1; i < 3; i++)
                target_try(sp, i, 0x1E + i, 0x800F5730u + i * 2, rect, 0x800F5720u + i * 4, 1);
            stage_Rect(rect, 0x370, 0x40, 0x10, 0x40);
            if (!flag_test(EVENT_FLAGS, 0x94)) {
                u32 id = 0x800F5730u + 3 * 2;
                if (GCALL2(F_TARGET_HIT, TARGETS + 3 * TARGET_SIZE, (u32)(s32)GV(s16, id)) != 0) {
                    sound_at(6, 1);
                    sound_at(6, 2);
                    GCALL3(F_MOVE_IMAGE, rect, GV(u16, 0x800F5720u + 3 * 4), GV(u16, 0x800F5722u + 3 * 4));
                    GCALL1(F_DRAW_SYNC, 0);
                    flag_set(EVENT_FLAGS, 0x94);
                    GS(u32, sp + 0x10) = 0xE;
                    GCALL4(F_EN_DRAW, TARGETS + 3 * TARGET_SIZE, 0, 0, 0);
                    target_depth(list, id, 0);
                }
            }
        }
        if (!flag_test(EVENT_FLAGS, 0x8A)) break;
        if (!flag_test(ROOM_FLAGS, 0xB3)) break;
        if (g_room5Message != 0) break;
        g_room5Message = 1;
        GV(u32, 0x800A85B8) = 0;
        GCALL2(F_MESSAGE, 0, 1);
        break;
    case 8:
        g_lightIdx = (u16)(g_lightIdx + 1);
        if ((s16)g_lightIdx >= 9) g_lightIdx = 1;
        clut_anim(0x2E0, 0xF7, (s16)g_lightIdx);
        GCALL1(F_ROOM8_FRAME, 0);
        break;
    case 10:
        GCALL0(F_ROOM10_FRAME);
        GCALL1(F_NOT_FIRING, idle);
        if (GS(u32, idle) != 0) break;
        {
            u32 list = g_targetList;
            stage_Rect(sp + 0x28, 0x2A4, 0, 0x11, 0x7F);
            for (u32 i = 0; i < 2; i++) {
                u32 id = 0x800F5760u + i * 2;
                if (target_try(sp, i, 0x21 + i, id, sp + 0x28, 0x800F5758u + i * 4, 2))
                    target_depth(list, id, -0x45D);
            }
        }
        break;
    }
    V0 = 0;
}

/* 800F2CCC: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage27_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F5778u;
    GV(u32, 0x800BBB5C) = 0x800F5770u;
}

/* 800F2CF0: the room table and this room's entry (enemy layout list and
 * its length). Returns 0. */
void n_stage27_RoomTable(void) {
    u32 table = 0x800F54F8u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    GV(u32, 0x800B3D14) = 0x800F5628u;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    V0 = 0;
}

#define ROOM_MODEL      0x800A8FF0u
#define g_room10Fade    GV(u16, 0x800F5954)   /* s16: room 10's lamp, per frame */
#define g_room10Near    GV(u8, 0x800F5950)
#define g_room2Obj      GV(u32, 0x800F595C)   /* room 2: the layout record raised with the platform */
#define g_room5Lamp     GV(s32, 0x800F5764)

/* The broken ones of n things (event flags flag0 on): their patches put
 * back (rect at r) and their target records' depth (set before the draw
 * sync when depth_first); the loop polls at pc. */
static void things_restore(u32 r, s32 n, u32 flag0, u32 places, u32 ids, s32 depth, int depth_first, u32 poll_pc) {
    const u32 list = g_targetList;
    for (s32 i = 0;;) {
        if (flag_test(EVENT_FLAGS, flag0 + (u32)i)) {
            GCALL3(F_MOVE_IMAGE, r, GV(u16, places + (u32)i * 4), GV(u16, places + (u32)i * 4 + 2));
            if (depth_first) GV(s32, list + (u32)(s32)GV(s16, ids + (u32)i * 2) * 0x14 + 0x10) = depth;
            GCALL1(F_DRAW_SYNC, 0);
            if (!depth_first) GV(s32, list + (u32)(s32)GV(s16, ids + (u32)i * 2) * 0x14 + 0x10) = depth;
        }
        if (!(++i < n)) break;
        LOOP_POLL(poll_pc);
    }
}

/* 800F2D44: entering a room (0 to 13). Room 0: message 4 the first time
 * (event flag 0x9B). Room 2: the platform raised once event flag 0x96 is
 * set (with the layout record whose flag is 0x51, unless that flag of the
 * bank before is set), its five things. Room 5: its four things (the last
 * one, flag 0x94, also its target record's depth 0), the zombies (0xB3)
 * set going after event flag 0x26, the lamp (lit once room flag 0xB3 is
 * set). Room 6: broken parts and patches after event flag 0x8A. Room 8: a
 * sound started. Room 10: the lamps at the bottom and its two things.
 * Room 13: a record moved once flag 0x5C (bank after) is set. The music
 * check except in rooms 0, 6 and 8; 0x800F5958 cleared. Returns 0. */
void n_stage27_RoomEnter(void) {
    FRAME(0x60);
    switch ((u32)g_room) {
    case 0:
        if (!flag_test(EVENT_FLAGS, 0x9B)) {
            flag_set(EVENT_FLAGS, 0x9B);
            GV(u32, 0x800A8954) = 1;
            GCALL2(F_MESSAGE, 0, 4);
        }
        goto out;
    case 2:
        g_room2Obj = 0;
        if (!flag_test(FLAGS_2FA0, 0x51)) {
            u32 v = 0x800BBC18u;
            for (s32 k = 0;;) {
                k++;
                if (GV(s16, v + 2) == 0x51) { g_room2Obj = GV(u32, v + 4); break; }
                if (!(k < 4)) break;
                v += 0x14;
                LOOP_POLL(0x800F2E2Cu);
            }
        }
        if (flag_test(EVENT_FLAGS, 0x96)) {
            GV(s32, ROOM_MODEL + 0x1A0) = -0x8FC;
            GV(s32, ROOM_MODEL + 0x318 + 0x1A0) = -0xA8C;
            u32 o = g_room2Obj;
            if (o != 0) {
                GV(s32, o + 0x1A0) -= 0x8FC;
                GV(s32, g_playerObj + 0xE4) = -0x64;
            }
            GV(u8, ROOM_MODEL + 0x318 + 0x2A) = 2;
        }
        stage_TargetsBuild(TARGETS, 0x800F5670u, 5, 0x800F2F60u);
        stage_Rect(sp + 0x20, 0x300, 0x68, 0xF, 0x3F);
        things_restore(sp + 0x20, 5, 0x19, 0x800F56C0u, 0x800F56D4u, -0x4F7, 0, 0x800F300Cu);
        GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
        GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
        break;
    case 5: {
        GV(u8, 0x800F5951) = 0;
        g_room5Message = 0;
        stage_TargetsBuild(TARGETS, 0x800F56E0u, 4, 0x800F3114u);
        const u32 list = g_targetList;
        const u32 r = sp + 0x28;
        stage_Rect(r, 0x370, 0x40, 0x10, 0x40);
        if (flag_test(EVENT_FLAGS, 0x1E)) {
            GCALL3(F_MOVE_IMAGE, r, GV(u16, 0x800F5720u), GV(u16, 0x800F5722u));
            GCALL1(F_DRAW_SYNC, 0);
        }
        stage_Rect(r, 0x354, 0x80, 0x14, 0x50);
        for (s32 i = 1;;) {
            if (flag_test(EVENT_FLAGS, 0x1E + (u32)i)) {
                GCALL3(F_MOVE_IMAGE, r, GV(u16, 0x800F5720u + (u32)i * 4), GV(u16, 0x800F5722u + (u32)i * 4));
                GCALL1(F_DRAW_SYNC, 0);
            }
            if (!(++i < 3)) break;
            LOOP_POLL(0x800F320Cu);
        }
        stage_Rect(r, 0x370, 0x40, 0x10, 0x40);
        if (flag_test(EVENT_FLAGS, 0x94)) {
            GCALL3(F_MOVE_IMAGE, r, GV(u16, 0x800F572Cu), GV(u16, 0x800F572Eu));
            GV(s32, list + (u32)(s32)GV(s16, 0x800F5736u) * 0x14 + 0x10) = 0;
            GCALL1(F_DRAW_SYNC, 0);
        }
        GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
        GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
        u32 e = GV(u32, 0x800AB510);
        if (flag_test(EVENT_FLAGS, 0x26) && GV(s32, 0x800AF530) > 0) {
            for (s32 k = 0;;) {
                if (GV(u8, e + 0x2A) == 1 && GV(s16, e + 0x850) == 0xB3) {
                    GV(s32, e + 0x198) = 0x5DC;
                    GV(s32, e + 0x19C) = 0;
                    GV(s32, e + 0x1A0) = -0xFA0;
                    GV(u16, e + 0x316) = 1;
                    GV(u8, e + 0x29) = 1;
                }
                k++;
                e += 0x8C4;
                if (!(k < GV(s32, 0x800AF530))) break;
                LOOP_POLL(0x800F334Cu);
            }
        }
        g_room5Lamp = 0;
        clut_anim(0x230, 0x1E0, 2);
        if (flag_test(EVENT_FLAGS, 0x26)) {
            if (flag_test(ROOM_FLAGS, 0xB3)) {
                GS(u32, sp + 0x30) = GV(u32, 0x800F2C54u);
                GS(u32, sp + 0x34) = GV(u32, 0x800F2C58u);
                g_room5Lamp = 2;
                clut_anim(0x230, 0x1E0, 1);
                GCALL3(F_MOVE_IMAGE, sp + 0x30, 0x320, 0xC0);
                g_room5Message = 1;
            } else {
                g_room5Lamp = 1;
            }
        }
        break;
    }
    case 6:
        if (!flag_test(EVENT_FLAGS, 0x8A)) goto out;
        {
            s32 n = GV(s32, ROOM_MODEL + 0x1D0);
            for (s32 j = 0; j < n;) {
                const u32 pp = ROOM_MODEL + 0x1D4 + (u32)j * 4;
                const u32 tb = 0x800F5768u + (u32)j;
                GV(u32, ROOM_MODEL + 0x274 + (u32)j * 4) = GV(u32, pp) + 0x18;
                GV(u16, GV(u32, pp) + 8) = 0xFFFF;
                GV(u16, GV(u32, pp) + 0x16) = GV(u8, tb);
                GV(u16, GV(u32, pp) + 0x14) = (u16)(GV(u8, tb) - 1);
                GV(u16, GV(u32, pp) + 0xA) = 0xFFFF;
                { const u32 q = GV(u32, pp); GV(u8, q + 0xC) = GV(u8, q + 0x1A); }
                GV(u8, GV(u32, pp) + 0xD) = 0x10;
                j++;
                if (!(j < n)) break;
                LOOP_POLL(0x800F34B4u);
            }
        }
        stage_Rect(sp + 0x30, 0x32C, 0x58, 0x10, 0x70);
        GCALL3(F_MOVE_IMAGE, sp + 0x30, 0x31C, 0x58);
        GCALL1(F_DRAW_SYNC, 0);
        stage_Rect(sp + 0x38, 0x200, 0x1E0, 0x10, 1);
        GCALL3(F_MOVE_IMAGE, sp + 0x38, 0x200, 0x1E1);
        GCALL1(F_DRAW_SYNC, 0);
        goto out;
    case 8:
        g_lightIdx = 0;
        GS(u32, sp + 0x10) = 0x3C;
        GS(u32, sp + 0x14) = 0x7F;
        GS(u32, sp + 0x18) = 0xA;
        GS(u32, sp + 0x1C) = 0xA;
        GCALL4(0x8001F348u, 0x10, (u32)(s32)GV(s16, 0x80062E7Au), 0, 0);
        goto out;
    case 10: {
        GV(s32, ROOM_MODEL + 0x198) = -0x5DC;
        GV(s32, ROOM_MODEL + 0x1A0) = -0x3E8;
        g_room10Near = 0;
        g_room10Fade = 0;
        GV(s32, ROOM_MODEL + 0x318 + 0x198) = -0x5DC;
        GV(s32, ROOM_MODEL + 0x318 + 0x1A0) = 0x3E8;
        stage_TargetsBuild(TARGETS, 0x800F5738u, 2, 0x800F3670u);
        stage_Rect(sp + 0x30, 0x2A4, 0, 0x11, 0x7F);
        things_restore(sp + 0x30, 2, 0x21, 0x800F5758u, 0x800F5760u, -0x45D, 1, 0x800F3714u);
        GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
        GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
        break;
    }
    case 13:
        if (flag_test(FLAGS_2FE0, 0x5C)) GV(s32, GV(u32, 0x800A915C) + 0x20) = -0x3E8;
        break;
    }
    n_stage27_MusicCheck();
out:
    GV(u16, 0x800F5958) = 0;
    V0 = 0;
}

/* 800F3780: the music check (stage_MusicCheck). */
void n_stage27_MusicCheck(void) { stage_MusicCheck(0x800F3780u); }

/* 800F4704: room 10, every frame: when the player (or an active enemy)
 * comes near (stage27_Room10Near) or leaves, a sound and the lamps start
 * to move (0x800F5954 by -0xFF or 0xFF, easing by a sixteenth); while it
 * moves, the two models' height (+0x178, 20 to 0x1000) and two of the
 * room's lights follow. */
void n_stage27_Room10Frame(void) {
    FRAME(0x18);
    if ((u16)GCALL0(0x800F488Cu) != 0) {
        if (g_room10Near == 0) {
            g_room10Near = 3;
            sound_at(6, 4);
            g_room10Fade = (u16)-0xFF;
        }
    } else if (g_room10Near == 3) {
        g_room10Near = 0;
        sound_at(6, 4);
        g_room10Fade = 0xFF;
    }
    u16 f = g_room10Fade;
    if (f == 0) return;
    u32 h = (u32)GV(u16, ROOM_MODEL + 0x178) + f;
    s16 v = (s16)h;
    if (v >= 0x1000) { h = 0x1000; g_room10Fade = 0; }
    else if (v < 0x15) { h = 0x14; g_room10Fade = 0; }
    else g_room10Fade = (u16)(f - ((s32)((u32)f << 16) >> 20));
    s32 s0 = (s16)h;
    s32 a = s0 * 0x420;
    u32 l = GV(u32, LIGHTS + 0xC) + (u32)GV(u8, LIGHTS + 8) * 0x14 - 0x28;
    s32 q = a / 4096;
    GV(s32, l + 0xC) = q - 0x420;
    GV(s32, l + 0x20) = 0x420 - q;
    GV(s32, ROOM_MODEL + 0x178) = s0;
    GCALL2(0x8006F69Cu, ROOM_MODEL + 0x180, ROOM_MODEL + 0x170);
    GV(s32, ROOM_MODEL + 0x318 + 0x178) = s0;
    GCALL2(0x8006F69Cu, ROOM_MODEL + 0x318 + 0x180, ROOM_MODEL + 0x318 + 0x170);
}

/* 800F488C: room 10: is the player, or an active enemy (+0x29, +0x2A 1),
 * within the area at 0x800F5650 (0x800926FC)? 1 or 0. */
void n_stage27_Room10Near(void) {
    FRAME(0x28);
    u32 e = GV(u32, 0x800AB510);
    s16 r = (s16)GCALL3(0x800926FCu, (u32)PLAYER_POS[0], (u32)PLAYER_POS[2], 0x800F5650u);
    if (r != 0) { V0 = 1; return; }
    if (!(r < GV(s32, 0x800AF530))) { V0 = 0; return; }
    for (s16 k = 0;;) {
        if (GV(u8, e + 0x29) != 0 && GV(u8, e + 0x2A) == 1 &&
            (u16)GCALL3(0x800926FCu, GV(u32, e + 0x198), GV(u32, e + 0x1A0), 0x800F5650u) != 0) {
            V0 = 1;
            return;
        }
        k = (s16)(k + 1);
        if (!(k < GV(s32, 0x800AF530))) break;
        e += 0x8C4;
        LOOP_POLL(0x800F4950u);
    }
    V0 = 0;
}

/* 800F4978 (n): room 8: sound n's volume (its handle at 0x80062E7A +
 * n * 2, if any) every fourth frame by the eye's distance from (0, -0x320,
 * 0x8CA) (stage_DistVolume), on voice 0x10. */
void n_stage27_Room8Frame(void) {
    FRAME(0x30);
    u32 h = 0x80062E7Au + A0 * 2;
    if (GV(s16, h) < 0) return;
    if (GV(u32, 0x80062E10u) & 3) return;
    stage_DistVolume(sp + 0x18, sp + 0x10, 0, -0x320, 0x8CA);
    s32 l = (s16)GS(u16, sp + 0x10), r = (s16)GS(u16, sp + 0x12);
    GCALL3(0x800206B4u, 0x10, (u32)(l / 64), (u32)(r / 64));
}

/* 800F4A6C (thread): script op: the two models at 0x800A8FF0 / 0x800A9308
 * and the object at 0x800F595C slide (z) together. 0: a sound, speeds 23
 * and 27 (the object keeps the first model's), the object's start noted;
 * 1: sliding until the first model passes -2069; 2: slowing by a
 * quarter a frame (at least 10 / 11) until it passes -2299, then all put
 * at their ends; 3: a second sound, the stage's +0xE4 to -100; 4: done,
 * on to the next op. Until then their +0x180 cleared and 1 returned. */
#define SLIDE_A         0x800A8FF0u
#define SLIDE_B         0x800A9308u
#define SLIDE_OBJ       g_room2Obj
void n_stage27_OpSlide(void) {
    FRAME(0x20);
    u32 t = A0;
    const u32 step = (u32)(s32)GV(s16, t + 4);
    if (step < 5) LOOP_POLL(0x800F4AB8u);
    switch (step) {
    case 0:
        GV(u16, t + 0xA) = 0x17;
        GV(u16, t + 0xC) = 0x1B;
        GCALL4(0x800731BCu, 0, 0x90, 0, 0xFFFF);
        GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        GV(u16, t + 0xE) = GV(u16, SLIDE_OBJ + 0x1A0);
        GV(u8, SLIDE_B + 0x2A) = 2;
        break;
    case 1:
        GV(s32, SLIDE_B + 0x1A0) -= GV(s16, t + 0xC);
        GV(s32, SLIDE_OBJ + 0x1A0) -= GV(s16, t + 0xA);
        GV(s32, SLIDE_A + 0x1A0) -= GV(s16, t + 0xA);
        if (GV(s32, SLIDE_A + 0x1A0) < -2069) GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        break;
    case 2: {
        u16 c = GV(u16, t + 0xC), a = GV(u16, t + 0xA);
        u16 c2 = (u16)(c - (u32)((s32)(s16)c >> 2));
        u16 a2 = (u16)(a - (u32)((s32)(s16)a >> 2));
        GV(u16, t + 0xA) = a2;
        GV(u16, t + 0xC) = c2;
        if ((s16)a2 < 11) {
            GV(u16, t + 0xA) = 10;
            GV(u16, t + 0xC) = 11;
        }
        GV(s32, SLIDE_B + 0x1A0) -= GV(s16, t + 0xC);
        GV(s32, SLIDE_OBJ + 0x1A0) -= GV(s16, t + 0xA);
        GV(s32, SLIDE_A + 0x1A0) -= GV(s16, t + 0xA);
        if (GV(s32, SLIDE_A + 0x1A0) < -2299) {
            GV(s32, SLIDE_A + 0x1A0) = -2300;
            GV(s32, SLIDE_B + 0x1A0) = -2700;
            GV(s32, SLIDE_OBJ + 0x1A0) = GV(s16, t + 0xE) - 2300;
            GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        }
        break;
    }
    case 3:
        GCALL4(0x800731BCu, 0, 0x90, 0, 0);
        GV(s32, GV(u32, 0x800AB52C) + 0xE4) = -100;
        GV(u8, SLIDE_B + 0x2A) = 2;
        GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        break;
    case 4:
        GV(u32, t) += 4;
        V0 = 0;
        return;
    }
    GV(u32, SLIDE_A + 0x180) = 0;
    GV(u32, SLIDE_B + 0x180) = 0;
    GV(u32, SLIDE_OBJ + 0x180) = 0;
    V0 = 1;
}

/* The active enemy of kind 0xB3 (+0x850), or 0: the loop the two cases
 * below share (pc: its backward branch) */
static u32 s27_find_b3(u32 pc) {
    u32 e = MEM_R32(0x800AB510u);
    const s32 n = (s32)MEM_R32(0x800AF530u);
    if (n <= 0) return 0;
    for (u32 i = 0;; e += 0x8C4) {
        if (MEM_R8(e + 0x2A) == 1 && (s16)MEM_R16(e + 0x850) == 0xB3) return e;
        i++;
        if ((s16)i >= n) return 0;
        LOOP_POLL(pc);
    }
}

/* 800F4CA0: script op: a sequence in steps (0x800F5951; 0x800F5952 a
 * countdown of 20 frames, 0x800F5953 the step after it). Step 0 wakes
 * the kind 0xB3 enemy (+0x29 = 1, phase 4) and cues note 5; 1 and 2 copy
 * a palette row (0x80092D44) and wait; 2 then stops voice 0x10 and plays
 * sound 4; 3 rewinds the sequence at 0x800A8FF0 and plays sound 3; 4
 * waits for the music's (0x800A91C4) +0x16 to pass 300; 5 sets the
 * enemy's phase to 1; 6 (and anything else) ends the op (4 bytes). 1
 * while it runs. */
void n_s27_800F4CA0(void) {
    const u32 step = MEM_R8(0x800F5951u);
    FRAME(0x20);
    MEM_W32(sp + 0x18, R[31]);
    if (step < 8) LOOP_POLL(0x800F4CD0u);
    switch (step) {
    case 0: {
        const u32 e = s27_find_b3(0x800F4D44u);
        if (e) { MEM_W8(e + 0x29, 1); MEM_W16(e + 0x316, 4); }
        MEM_W8(0x800F5951u, 1);
        MEM_W32(sp + 0x10, 0x10);
        gcall_ra(0x800F4D74u, 0x80080670u, 6, 5, 0x7F, 0x7F);
        break;
    }
    case 1:
        gcall_ra(0x800F4D8Cu, 0x80092D44u, 0x340, 0xF8, 2, A3);
        MEM_W8(0x800F5951u, 7);
        MEM_W8(0x800F5953u, 2);
        MEM_W8(0x800F5952u, 0x14);
        gcall_ra(0x800F4DB8u, 0x80035374u, 0, R[5], R[6], R[7]);
        break;
    case 2:
        gcall_ra(0x800F4DD0u, 0x80092D44u, 0x340, 0xF8, 3, A3);
        MEM_W8(0x800F5951u, 7);
        MEM_W8(0x800F5953u, 3);
        MEM_W8(0x800F5952u, 0x14);
        gcall_ra(0x800F4DFCu, 0x8001F6A4u, 0x10, R[5], R[6], R[7]);
        gcall_ra(0x800F4E34u, 0x800805F4u, 6, 4, 0x7F, 0x7F);
        break;
    case 3:
        gcall_ra(0x800F4E14u, 0x800925C4u, 0x800A8FF0u, A1, A2, A3);
        MEM_W8(0x800F5951u, 4);
        gcall_ra(0x800F4E34u, 0x800805F4u, 6, 3, 0x7F, 0x7F);
        break;
    case 4:
        if (MEM_R16(MEM_R32(0x800A91C4u) + 0x16) >= 0x12D) MEM_W8(0x800F5951u, 5);
        break;
    case 5: {
        const u32 e = s27_find_b3(0x800F4EC8u);
        if (e) MEM_W16(e + 0x316, 1);
        MEM_W8(0x800F5951u, 6);
        break;
    }
    case 7: {
        const u32 left = MEM_R8(0x800F5952u) - 1;
        MEM_W8(0x800F5952u, left);
        if ((left & 0xFF) == 0) MEM_W8(0x800F5951u, MEM_R8(0x800F5953u));
        break;
    }
    default:
        MEM_W32(A0, MEM_R32(A0) + 4);
        V0 = 0;
        return;
    }
    V0 = 1;
}

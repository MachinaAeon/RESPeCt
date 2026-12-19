/* Stage program 31 (STAGPROG overlay 31: stage 16): its hooks, the room
 * table, the room entry, the music check, the per-frame room hook (rooms
 * 6-8) and the reach and hit tests of its breakable things.
 *
 * Room 6 repeats a message every 30 frames once event flag 0xA4 is set;
 * room 7 starts a script on the player's model; room 8 has two breakable
 * things (0x5C-byte records at 0x800F4C38 and 0x800F4C94) broken by a
 * shot (stage31_TargetHit says whether it reached one) or, the second, at once
 * by event flag 0x64, like stage 11's (stage26.c).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"
#include "poll.h"

void n_stage31_RoomFrame(void);
void n_stage31_InitHooks(void);
void n_stage31_RoomTable(void);
void n_stage31_RoomEnter(void);
void n_stage31_MusicCheck(void);
void n_stage31_InReach(void);
void n_stage31_TargetHit(void);
void n_stage31_OpCamera(void);
void n_stage31_OpLiftA(void);
void n_stage31_OpLiftB(void);
void n_stage31_OpWaitFlag(void);

#define g_msgTimer      GV(s32, 0x800F4C00)
#define g_room7Script   GV(s32, 0x800F4DA8)
#define g_room8State    GV(s32, 0x800F4BFC)
#define g_lastButtons   0x800F4DACu
#define TARGET_1        0x800F4C38u
#define TARGET_2        0x800F4C94u
#define TARGET_IDS      0x800F4BD4u           /* s16 x 2 */
#define PATCH_PLACES    0x800F4BCCu           /* (x, y) u16 x 2 */
#define F_TARGET_HIT    0x800F3930u           /* stage31_TargetHit (target, range) */
#define F_MUSIC_CHECK   0x800F34CCu           /* stage31_MusicCheck */
#define F_MODEL_SCRIPT  0x8008D51Cu           /* (slot, script, model) */

/* Break target i (its patch, sounds, flag 0x49 + i, debris in `mode`,
 * target record pushed away). */
static void target_break(u32 sp, u32 list, u32 i, u32 t, u32 mode_flag) {
    sound_at(6, 2);
    sound_at(6, 3);
    GCALL3(F_MOVE_IMAGE, sp + 0x18, GV(u16, PATCH_PLACES + i * 4), GV(u16, PATCH_PLACES + i * 4 + 2));
    GCALL1(F_DRAW_SYNC, 0);
    flag_set(EVENT_FLAGS, 0x49 + i);
    u32 mode = 0xE;
    if (mode_flag && flag_test(EVENT_FLAGS, 0x64)) mode = 0x11;
    GS(u32, sp + 0x10) = mode;
    GCALL4(F_EN_DRAW, t, 0, 0, 0);
    GV(s32, list + (u32)(s32)GV(s16, TARGET_IDS + i * 2) * 20 + 0x10) = -1000;
}

/* 800F3C04: every frame, by room. Returns 0. */
void n_stage31_RoomFrame(void) {
    FRAME(0x38);
    switch (g_room) {
    case 6:
        if (flag_test(EVENT_FLAGS, 0xA4)) {
            if (g_msgTimer % 30 == 0) GCALL2(F_MESSAGE, 0, 6);
            g_msgTimer = g_msgTimer + 1;
        }
        if (!flag_test(EVENT_FLAGS, 0xA4)) break;
        if (flag_test(EVENT_FLAGS, 0x46)) break;
        flag_set(EVENT_FLAGS, 0x46);
        break;
    case 7:
        if (g_room7Script == 0) break;
        if (g_eventBusy != 0) break;
        GCALL3(F_MODEL_SCRIPT, 0, 0x800F4BF8u, g_playerObj + 0x6C);
        break;
    case 8: {
        if (g_room8State == 0) {
            if (flag_test(EVENT_FLAGS, 0x64)) {
                GCALL0(F_MUSIC_CHECK);
                g_room8State = 1;
            }
        } else if (g_room8State == 1) {
            if (flag_test(ROOM_FLAGS, 0xEB) && flag_test(ROOM_FLAGS, 0xEC)) {
                GCALL1(F_MUSIC_STOP, 0);
                g_room8State = 2;
            }
        }
        u32 idle = stage_NotFiring(g_lastButtons);
        if (idle != 0 && !flag_test(EVENT_FLAGS, 0x64)) break;
        stage_Rect(sp + 0x18, 0x380, 0x70, 0x2A, 0x70);
        u32 list = g_targetList;
        if (!flag_test(EVENT_FLAGS, 0x49) &&
            GCALL2(F_TARGET_HIT, TARGET_1, (s32)GV(s16, TARGET_IDS)) != 0 && idle == 0)
            target_break(sp, list, 0, TARGET_1, 0);
        if (flag_test(EVENT_FLAGS, 0x4A)) break;
        if (GCALL2(F_TARGET_HIT, TARGET_2, (s32)GV(s16, TARGET_IDS + 2)) == 0 &&
            !flag_test(EVENT_FLAGS, 0x64))
            break;
        target_break(sp, list, 1, TARGET_2, 1);
        break;
    }
    }
    V0 = 0;
}

/* 800F2C88: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage31_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F4C1Cu;
    GV(u32, 0x800BBB5C) = 0x800F4C04u;
}

/* 800F2CAC: the room table and this room's entry (enemy layout list and
 * its length); 0x80089010 (0x2F); 0x800B3D14 by room (below 3, the
 * others). Returns 0. */
void n_stage31_RoomTable(void) {
    FRAME(0x18);
    u32 table = 0x800F49B4u;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)g_roomIndex * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    GCALL1(0x80089010u, 0x2F);
    GV(u32, 0x800B3D14) = g_roomIndex < 3 ? (0x800F4A78u & 0x7FFFFFFFu) : 0x800F4B08u;
    V0 = 0;
}

#define ROOM_MODEL      0x800A8FF0u
#define LAMP_B          0x800A9308u

/* One broken thing's patch put back (rect at r) and its target record's
 * depth. */
static void thing_restore(u32 r, u32 flag, u32 place, u32 id, u32 list) {
    if (!flag_test(EVENT_FLAGS, flag)) return;
    GCALL3(F_MOVE_IMAGE, r, GV(u16, place), GV(u16, place + 2));
    GCALL1(F_DRAW_SYNC, 0);
    GV(s32, list + (u32)(s32)GV(s16, id) * 0x14 + 0x10) = -0x3E8;
}

/* 800F2D4C: entering a room (0 to 10). Room 0: a message (and 0x800A8954
 * until event flag 0x9C), then as rooms 1 and 2: the music check and the
 * model reset. Room 3: after event flag 0x46 its enemies placed (0xE1 and
 * 0xE2 from the table at 0x800F4BD8, made 0xE3 and 0xE4; 0xE5 and 0xE6
 * made active) and its lights; else the lights the other way. Room 6:
 * message 8 the first time (event flag 0xB7). Room 7: broken parts and
 * lights after event flag 0x42, the lamp by flags 0x44 and 0x75 (or the
 * room's script), its patches after flag 0x49. Room 8: its lamp by flag
 * 0x75, its two things, the music state by flag 0x64 and room flags 0xEB,
 * 0xEC. Room 9: the lamp (or the room's script) by event flag 0x41. Room
 * 10: a script from the record at 0x800BBB6C. The music check where the
 * room's code doesn't call it already. Returns 0. */
void n_stage31_RoomEnter(void) {
    FRAME(0x38);
    u32 e = GV(u32, 0x800AB510);
    switch ((u32)g_room) {
    case 0:
        if (!flag_test(EVENT_FLAGS, 0x9C)) GV(u32, 0x800A8954) = 1;
        GV(u32, 0x800A8610) = 1;
        GCALL2(F_MESSAGE, 0, 1);
        /* fall through */
    case 1:
    case 2:
        n_stage31_MusicCheck();
        GCALL1(0x800925C4u, ROOM_MODEL);
        goto out;
    case 3:
        n_stage31_MusicCheck();
        if (flag_test(EVENT_FLAGS, 0x46)) {
            if (GV(s32, 0x800AF530) > 0) {
                const u32 tb = 0x800F4BD8u;
                for (s32 k = 0;;) {
                    s16 kind = GV(s16, e + 0x850);
                    if (kind == 0xE1 || kind == 0xE2) {
                        const u32 src = kind == 0xE1 ? tb : tb + 0x10;
                        GV(u32, e + 0x198) = GV(u32, src);
                        GV(u32, e + 0x19C) = GV(u32, src + 4);
                        GV(u32, e + 0x1A0) = GV(u32, src + 8);
                        GV(u16, e + 0x850) = kind == 0xE1 ? 0xE3 : 0xE4;
                        GV(u16, e + 0x1C6) = GV(u16, src + 0xC);
                    } else if (kind >= 0xE5 && kind < 0xE7) {
                        GV(u8, e + 0x29) = 1;
                    }
                    k++;
                    if (!(k < GV(s32, 0x800AF530))) break;
                    e += 0x8C4;
                    LOOP_POLL(0x800F2EF4u);
                }
            }
            GV(u8, 0x800A89C0u + 0x659) = 1;
            GV(u8, 0x800A89C0u + 0x971) = 0;
            u32 l = GV(u32, LIGHTS + 4);
            GV(u32, l + 0x288) = GV(u32, l + 0x280);
            l = GV(u32, LIGHTS + 4);
            GV(u32, l + 0x298) = GV(u32, l + 0x290);
        } else {
            GV(u8, 0x800A89C0u + 0x659) = 0;
            GV(u8, 0x800A89C0u + 0x971) = 1;
        }
        goto out;
    case 6:
        if (!flag_test(EVENT_FLAGS, 0xA4)) GV(u32, 0x800A8954) = 1;
        GV(u32, 0x800A8610) = 1;
        if (!flag_test(EVENT_FLAGS, 0xB7)) {
            GCALL2(F_MESSAGE, 0, 8);
            flag_set(EVENT_FLAGS, 0xB7);
        }
        break;
    case 7:
        n_stage31_MusicCheck();
        g_room7Script = 0;
        if (flag_test(EVENT_FLAGS, 0x42)) {
            s32 n = GV(s32, ROOM_MODEL + 0x1D0);
            for (s32 j = 0; j < n;) {
                const u32 pp = ROOM_MODEL + 0x1D4 + (u32)j * 4;
                GV(u32, ROOM_MODEL + 0x274 + (u32)j * 4) = GV(u32, pp) + 0x18;
                GV(u16, GV(u32, pp) + 8) = 0xFFFF;
                GV(u16, GV(u32, pp) + 0xA) = 0xFFFF;
                { const u32 q = GV(u32, pp); GV(u8, q + 0xC) = GV(u8, q + 0x1A); }
                GV(u8, GV(u32, pp) + 0xD) = 0x10;
                j++;
                if (!(j < n)) break;
                LOOP_POLL(0x800F3054u);
            }
            const u32 pp = ROOM_MODEL + 0x1D4;
            GV(u16, GV(u32, pp) + 0x14) = 0xE;
            GV(u16, GV(u32, pp) + 0x16) = 0xD;
            GV(u16, GV(u32, pp + 4) + 0x14) = 0x13;
            GV(u16, GV(u32, pp + 4) + 0x16) = 0x12;
            GV(u8, LIGHTS) = 0xE;
            GV(u8, LIGHTS + 8) = 0xD;
            GV(u8, LIGHTS + 0x10) = 4;
        }
        GV(u32, 0x800A8610) = 1;
        GV(u8, LAMP_B + 0x2B) = 1;
        if (flag_test(EVENT_FLAGS, 0x44)) {
            if (flag_test(EVENT_FLAGS, 0x75)) {
                GV(u8, LAMP_B + 0x343) = 1;
                GV(u8, LAMP_B + 0x2B) = 2;
            } else {
                GV(u32, 0x800A8610) = 0;
                GCALL2(F_EVENT_SCRIPT, 0, 0x800F4B5Cu);
                GV(u32, 0x800A8954) = 1;
            }
        } else {
            GV(u8, LAMP_B + 0x343) = 1;
        }
        if (flag_test(EVENT_FLAGS, 0x49)) {
            GS(u32, sp + 0x10) = GV(u32, 0x800F2C54u);
            GS(u32, sp + 0x14) = GV(u32, 0x800F2C58u);
            GCALL3(F_MOVE_IMAGE, sp + 0x10, 0x280, 0);
            stage_Rect(sp + 0x10, 0x1F0, 0x1E0, 0x10, 1);
            GCALL3(F_MOVE_IMAGE, sp + 0x10, 0x1F0, 0x1E1);
        }
        goto out;
    case 8: {
        if (!flag_test(EVENT_FLAGS, 0x75)) {
            GV(u8, 0x800B60D0) = 0xB;
            GV(u8, ROOM_MODEL + 0x2B) |= 4;
        } else {
            GV(u8, 0x800B60D0) = 0xD;
        }
        stage_TargetsBuild(TARGET_1, 0x800F4BACu, 2, 0x800F32ACu);
        const u32 r = sp + 0x18;
        stage_Rect(r, 0x380, 0x70, 0x2A, 0x70);
        const u32 list = g_targetList;
        thing_restore(r, 0x49, PATCH_PLACES, TARGET_IDS, list);
        thing_restore(r, 0x4A, PATCH_PLACES + 4, TARGET_IDS + 2, list);
        GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
        GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
        g_room8State = 0;
        if (!flag_test(EVENT_FLAGS, 0x64)) goto out;
        if (flag_test(ROOM_FLAGS, 0xEB) && flag_test(ROOM_FLAGS, 0xEC)) {
            g_room8State = 2;
            goto out;
        }
        n_stage31_MusicCheck();
        g_room8State = 1;
        goto out;
    }
    case 9:
        n_stage31_MusicCheck();
        if (!flag_test(EVENT_FLAGS, 0x41)) {
            GV(u8, 0x800F4C28) = 0;
            GV(u8, ROOM_MODEL + 0x2B) |= 4;
            GCALL2(F_EVENT_SCRIPT, 0, 0x800F4B30u);
        } else {
            GV(u32, 0x800A8610) = 1;
            GV(u8, LAMP_B + 0x2B) = 1;
        }
        goto out;
    case 10: {
        const u32 rec = GV(u32, 0x800BBB6Cu);
        s32 h = GV(s16, rec + 8);
        GCALL2(F_EVENT_SCRIPT, 0, rec + (u32)((h / 2) * 2));
        break;
    }
    }
    n_stage31_MusicCheck();
out:
    V0 = 0;
}

/* 800F34CC: the music check (stage_MusicCheck). */
void n_stage31_MusicCheck(void) { stage_MusicCheck(0x800F34CCu); }

/* 800F3728 (target): is the target's edge in reach (stage_InReach)? */
void n_stage31_InReach(void) { stage_InReach(); }

/* 800F3930 (target, id): did the shot reach the breakable thing
 * (stage_TargetHit; its room 5 test 0x800F3530)? */
void n_stage31_TargetHit(void) { stage_TargetHit(0x800F3728u, 0x800F3530u, 0x800F3930u); }

/* ---- script ops (thread: +0 pc, +4 step); each returns 1 while it runs
 * and 0 with the pc past it when it's done ---- */
#define CAM_REC         0x800BB790u           /* a fixed camera record */
#define g_camDist       GV(s32, 0x800B3EF8)
#define g_camTarget     GV(u32, 0x800B3F04)   /* the record the camera follows */
#define PLAYER_CAM      0x800A8618u           /* the player's (the usual one) */
#define g_playerFree    GV(u32, 0x800A8610)   /* 1: the player can move */
#define ENEMY_COUNT_    GV(s32, 0x800AF530)
#define LIFT_A          0x800A9620u           /* scene models */
#define LIFT_B          0x800A9308u
#define g_liftBStep     GV(u8, 0x800F4C28)
#define F_MODEL_START   0x800925C4u           /* (model) */

/* Back to the player's camera, from 500 away. */
static void stage31_player_camera(void) {
    g_camDist = 500;
    g_camTarget = PLAYER_CAM;
}

/* 800F40D8 (thread): a fixed camera (1182, -1800, -3468, facing -520,
 * from 700 closer) until every enemy is gone, then the player's. */
void n_stage31_OpCamera(void) {
    u32 t = A0;
    switch (GV(s16, t + 4)) {
    case 0: {
        u32 c = CAM_REC;
        GV(s32, c + 0x18) = 0x49E;
        GV(s32, c + 0x1C) = -0x708;
        GV(s32, c + 0x20) = -0xD8C;
        GV(u16, c + 0x46) = 0xFDF8;
        GV(u16, c + 0x44) = 0;
        GV(u16, c + 0x48) = 0;
        g_camDist = -700;
        g_camTarget = c;
        GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        V0 = 1;
        return;
    }
    case 1:
        if (ENEMY_COUNT_ != 0) { V0 = 1; return; }
        stage31_player_camera();
        GV(u32, t) += 4;
        V0 = 0;
        return;
    }
    V0 = 1;
}

/* 800F41C4 (thread): model LIFT_A's animation started with a rumble; at
 * its 9th frame on; then the rumble stopped, the player free, 0x80092D98
 * (4), done. */
void n_stage31_OpLiftA(void) {
    FRAME(0x20);
    u32 t = A0;
    switch (GV(s16, t + 4)) {
    case 0:
        gcall_ra(0x800F4234u, F_PAD_RUMBLE, 0, 0x85, 0, 0xFFFF);
        gcall_ra(0x800F423Cu, F_MODEL_START, LIFT_A, A1, A2, A3);
        GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        V0 = 1;
        return;
    case 1:
        if (GV(u16, GV(u32, LIFT_A + 0x1D4) + 0x16) < 9) { V0 = 1; return; }
        GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        V0 = 1;
        return;
    case 2:
        gcall_ra(0x800F428Cu, F_PAD_RUMBLE, 0, 0x85, 0, 0);
        g_playerFree = 1;
        gcall_ra(0x800F429Cu, 0x80092D98u, 4, A1, A2, A3);
        GV(u32, t) += 4;
        V0 = 0;
        return;
    }
    V0 = 1;
}

/* 800F42CC (thread): model LIFT_B's animation started with a rumble (its
 * own step at g_liftBStep); at frame 270 the rumble stops; then LIFT_B
 * shown (+0x2B = 1), the model before it no longer hidden (+0x2B bit 2),
 * the player free, done. */
void n_stage31_OpLiftB(void) {
    FRAME(0x20);
    u32 t = A0;
    switch (g_liftBStep) {
    case 0:
        gcall_ra(0x800F4338u, F_PAD_RUMBLE, 0, 0x85, 0, 0xFFFF);
        gcall_ra(0x800F4340u, F_MODEL_START, LIFT_B, A1, A2, A3);
        g_liftBStep = 1;
        V0 = 1;
        return;
    case 1:
        if (GV(u16, GV(u32, LIFT_B + 0x1D4) + 0x16) >= 0x10E) {
            g_liftBStep = 2;
            gcall_ra(0x800F4384u, F_PAD_RUMBLE, 0, 0x85, 0, 0);
        }
        V0 = 1;
        return;
    case 2:
        GV(u8, LIFT_B + 0x2B) = 1;
        g_playerFree = 1;
        GV(u8, LIFT_B - 0x318 + 0x2B) &= 0xFB;
        break;
    }
    GV(u32, t) += 4;
    V0 = 0;
}

/* 800F4420 (thread): a frame, then wait for event 0x6B: the player's
 * camera again, done. */
void n_stage31_OpWaitFlag(void) {
    FRAME(0x18);
    u32 t = A0;
    switch (GV(s16, t + 4)) {
    case 0:
        GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1);
        V0 = 1;
        return;
    case 1:
        if (!flag_test(EVENT_FLAGS, 0x6B)) { V0 = 1; return; }
        stage31_player_camera();
        GV(u32, t) += 4;
        V0 = 0;
        return;
    }
    V0 = 1;
}

/* 800F41A4: script op: set room 7's script flag (0x800F4DA8) and step
 * past the op (4 bytes) */
void n_stage31_OpSetRoom7Script(void) {
    g_room7Script = 1;
    MEM_W32(A0, MEM_R32(A0) + 4);
    V0 = 0;
}

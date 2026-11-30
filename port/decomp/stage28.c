/* Stage program 28 (STAGPROG overlay 28: stage 13): its hooks, the room
 * table, the room entry, the music check, the per-frame room hook (rooms
 * 0, 3, 4 and 5), its "not shooting" test, the reach and hit tests of its
 * breakable things, and room 4's hanging lamp (an effect that falls when
 * shot, the lights going out).
 *
 * Room 0 has three breakable things (event flags 0x30-0x32, 0x5C-byte
 * records at 0x800F4B3C, 0x800F4B98, 0x800F4BF4): while the player shoots,
 * one the shot reached (stage28_TargetHit) breaks: two sounds, its broken
 * picture (MoveImage), its flag, debris and its target record's depth.
 * When the room's first enemy (room id 0xC0) is up and room flag 0xC7 is
 * set, event flag 0x33: music track 1, and the second and third things
 * break by themselves (other debris). Music back to track 0 with room
 * flags 0xC0 and 0xC1. Room 3 has six more (flags 0x58-0x5D, records from
 * 0x800F4B3C). Room 4 notes event flag 0x39; room 5 swaps the music by
 * flags.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "poll.h"

void n_stage28_NotFiring(void);
void n_stage28_RoomFrame(void);
void n_stage28_InitHooks(void);
void n_stage28_RoomTable(void);
void n_stage28_RoomEnter(void);
void n_stage28_MusicCheck(void);
void n_stage28_InReach(void);
void n_stage28_TargetHit(void);
void n_stage28_LampSpawn(void);
void n_stage28_LampUpdate(void);

#define g_lastButtons   0x800F4DC0u           /* u16 */
#define g_musicState    GV(s32, 0x800F4B18)   /* 1 track 1 on (room 0) / swapped (room 5), 2 waiting */
#define g_room4Flag     GV(s32, 0x800F48E8)
#define TARGET_SIZE     0x5C
#define ENEMIES          GV(u32, 0x800AB510)   /* 0x8C4-byte records */
#define ENEMY_COUNT      GV(s32, 0x800AF530)
#define ENEMY_SIZE       0x8C4u
#define TARGETS         0x800F4B3Cu           /* 0x5C-byte records */
#define ROOM0_IDS       0x800F4A74u           /* s16 target ids of room 0's three */
#define ROOM0_PLACES    0x800F4A68u           /* u16 x, y each */
#define ROOM3_IDS       0x800F4B08u
#define ROOM3_PLACES    0x800F4AECu
#define F_TARGET_HIT    0x800F37C8u           /* stage28_TargetHit (target, id) */
#define F_NOT_FIRING    0x800F3A9Cu

/* 800F3A9C (result): *result = is the player not shooting
 * (stage_NotFiring, last buttons at 0x800F4DC0). */
void n_stage28_NotFiring(void) {
    V0 = stage_NotFiringResult(A0, g_lastButtons);
}

/* Break target t (id at `id`, place at `place`) with flag `flag`, sounds
 * in banks b and b + 1, the patch at `rect`, debris `mode`. */
static void stage28_break(u32 sp, u32 t, u32 flag, u32 rect, u32 place, u32 bank, u32 mode) {
    sound_at(6, bank);
    sound_at(6, bank + 1);
    GCALL3(F_MOVE_IMAGE, rect, GV(u16, place), GV(u16, place + 2));
    GCALL1(F_DRAW_SYNC, 0);
    flag_set(EVENT_FLAGS, flag);
    GS(u32, sp + 0x10) = mode;
    GCALL4(F_EN_DRAW, t, 0, 0, 0);
}

/* 800F3BA8: every frame, by room. Returns 0. */
void n_stage28_RoomFrame(void) {
    FRAME(0x58);
    u32 idle = sp + 0x28;
    switch (g_room) {
    case 0: {
        GCALL1(F_NOT_FIRING, idle);
        u32 calm = 1;
        u32 e = ENEMIES;
        if (GV(s16, e + 0x850) == 0xC0 && !flag_test(EVENT_FLAGS, 0x33) && flag_test(ROOM_FLAGS, 0xC7)) {
            e = ENEMIES;
            if (GV(u8, e + 0x29) != 0 && GV(u32, e + 0x170) != 0) {
                flag_set(EVENT_FLAGS, 0x33);
                GCALL1(F_MUSIC_STOP, 0);
                g_musicTrack = 1;
                GCALL1(F_MUSIC_PLAY, 1);
                calm = 0;
                g_musicState = 1;
                GS(u32, idle) = 0;
            }
        }
        if (GS(u32, idle) == 0) {
            u32 r = sp + 0x18;
            stage_Rect(r, 0x380, 0x88, 0x1D, 0x3F);
            u32 list = g_targetList;
            if (!flag_test(EVENT_FLAGS, 0x30) &&
                GCALL2(F_TARGET_HIT, TARGETS, (s32)GV(s16, ROOM0_IDS)) != 0) {
                stage28_break(sp, TARGETS, 0x30, r, ROOM0_PLACES, 4, 0xE);
                GV(s32, list + (u32)(s32)GV(s16, ROOM0_IDS) * 0x14 + 0x10) = -0x3E8;
            }
            stage_Rect(r, 0x3A0, 0x98, 0xF, 0x67);
            for (u32 k = 1; k < 3; k++) {
                if (flag_test(EVENT_FLAGS, 0x30 + k)) continue;
                u32 t = TARGETS + k * TARGET_SIZE;
                if (GCALL2(F_TARGET_HIT, t, (s32)GV(s16, ROOM0_IDS + k * 2)) == 0 && calm) continue;
                stage28_break(sp, t, 0x30 + k, r, ROOM0_PLACES + k * 4, 4, calm ? 0xE : 0x11);
                GV(s32, list + (u32)(s32)GV(s16, ROOM0_IDS + k * 2) * 0x14 + 0x10) = -0x3E8;
            }
        }
        if (g_musicState != 1) break;
        if (!flag_test(ROOM_FLAGS, 0xC0)) break;
        if (!flag_test(ROOM_FLAGS, 0xC1)) break;
        GCALL1(F_MUSIC_STOP, 1);
        g_musicTrack = 0;
        GCALL1(F_MUSIC_PLAY, 0);
        g_musicState = 0;
        break;
    }
    case 3: {
        GCALL1(F_NOT_FIRING, idle);
        if (GS(u32, idle) != 0) break;
        u32 r = sp + 0x20;
        stage_Rect(r, 0x2E8, 0x80, 0xC, 0x20);
        for (u32 k = 0; k < 6; k++) {
            if (k == 3) stage_Rect(r, 0x2F2, 0x40, 0xC, 0x20);
            else if (k) LOOP_POLL(k < 3 ? 0x800F40FCu : 0x800F421Cu);
            u32 t = TARGETS + k * TARGET_SIZE;
            if (flag_test(EVENT_FLAGS, 0x58 + k)) continue;
            if (GCALL2(F_TARGET_HIT, t, (s32)GV(s16, ROOM3_IDS + k * 2)) == 0) continue;
            stage28_break(sp, t, 0x58 + k, r, ROOM3_PLACES + k * 4, 2, 0xE);
        }
        break;
    }
    case 4:
        if (flag_test(EVENT_FLAGS, 0x39)) g_room4Flag = 1;
        break;
    case 5:
        if (flag_test(ROOM_FLAGS, 0xC7) && !flag_test(EVENT_FLAGS, 0x9F)) flag_set(EVENT_FLAGS, 0x9F);
        if (g_musicState == 0) {
            if (!flag_test(ROOM_FLAGS, 0xC7)) break;
            GCALL1(F_MUSIC_STOP, (s32)g_musicTrack);
            g_musicTrack = 0;
            GCALL1(F_MUSIC_PLAY, 0);
            g_musicState = 1;
        } else if (g_musicState == 2) {
            if (!flag_test(EVENT_FLAGS, 0x90)) break;
            GCALL1(F_MUSIC_STOP, 0);
            g_musicTrack = 1;
            GCALL1(F_MUSIC_PLAY, 1);
            g_musicState = 0;
        }
        break;
    }
    V0 = 0;
}

/* 800F2C70: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage28_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F4B20u;
    GV(u32, 0x800BBB5C) = 0x800F4B1Cu;
}

/* 800F2C94: the room table and this room's entry (enemy layout list and
 * its length); 0x800B3D14 by room (room 6 its own). Returns 0. */
void n_stage28_RoomTable(void) {
    u32 table = 0x800F496Cu;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    GV(u32, 0x800B3D14) = idx == 6 ? (0x800F4A30u & 0x7FFFFFFFu) : 0x800F49F0u;
    GV(u32, 0x800A89B0) = 0;
    V0 = 0;
}

/* One broken thing's patch put back (rect at r) and its target record's
 * depth. */
static void thing_restore(u32 r, u32 flag, u32 place, u32 id, u32 list) {
    if (!flag_test(EVENT_FLAGS, flag)) return;
    GCALL3(F_MOVE_IMAGE, r, GV(u16, place), GV(u16, place + 2));
    GCALL1(F_DRAW_SYNC, 0);
    GV(s32, list + (u32)(s32)GV(s16, id) * 0x14 + 0x10) = -0x3E8;
}

/* Room 3's broken ones from i to end (patch only); the loop polls at pc. */
static void room3_restore(u32 r, s32 i, s32 end, u32 poll_pc) {
    for (;;) {
        if (flag_test(EVENT_FLAGS, 0x58 + (u32)i)) {
            GCALL3(F_MOVE_IMAGE, r, GV(u16, ROOM3_PLACES + (u32)i * 4), GV(u16, ROOM3_PLACES + (u32)i * 4 + 2));
            GCALL1(F_DRAW_SYNC, 0);
        }
        if (!(++i < end)) break;
        LOOP_POLL(poll_pc);
    }
}

#define ROOM_MODEL      0x800A8FF0u
#define F_LAMP_SPAWN    0x800F4350u
#define F_LIGHTS_OUT    0x800F454Cu   /* (): three palette rows cleared (the lights out); ovl28 */

/* 800F2D0C: entering a room (0 to 6). Room 0: its three things (built,
 * the broken ones put back), the sounds, the lamp off until event flag
 * 0x39, the music (track 1 after flag 0x33 until room flags 0xC0 and
 * 0xC1), a message. Room 3: its six things. Room 4: its hanging lamp
 * (until event flag 0x39, else the lights out), a message. Room 5: a message,
 * the music state by event flag 0x90. Room 6: a record moved once flag
 * 0x42 (bank after) is set. The music check except in rooms 0 and 5.
 * Returns 0. */
void n_stage28_RoomEnter(void) {
    FRAME(0x38);
    switch ((u32)g_room) {
    case 0: {
        GV(u32, 0x800A8610) = 1;
        stage_TargetsBuild(TARGETS, 0x800F4A38u, 3, 0x800F2E2Cu);
        const u32 r = sp + 0x10;
        stage_Rect(r, 0x380, 0x88, 0x1D, 0x3F);
        const u32 list = g_targetList;
        thing_restore(r, 0x30, ROOM0_PLACES, ROOM0_IDS, list);
        stage_Rect(r, 0x3A0, 0x98, 0xF, 0x67);
        thing_restore(r, 0x31, ROOM0_PLACES + 4, ROOM0_IDS + 2, list);
        thing_restore(r, 0x32, ROOM0_PLACES + 8, ROOM0_IDS + 4, list);
        GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
        GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
        if (!flag_test(EVENT_FLAGS, 0x39)) {
            GV(u8, LIGHTS + 0x10) = 0;
            GV(u8, ROOM_MODEL + 0x2B) |= 4;
        }
        g_musicState = 0;
        if (flag_test(EVENT_FLAGS, 0x33) &&
            !(flag_test(ROOM_FLAGS, 0xC0) && flag_test(ROOM_FLAGS, 0xC1))) {
            GCALL1(F_MUSIC_STOP, 0);
            g_musicTrack = 1;
            GCALL1(F_MUSIC_PLAY, 1);
            g_musicState = 1;
        } else {
            n_stage28_MusicCheck();
        }
        if (!flag_test(EVENT_FLAGS, 0x86)) GV(u32, 0x800A8954) = 1;
        GCALL2(F_MESSAGE, 0, 5);
        V0 = 0;
        return;
    }
    case 3:
        stage_TargetsBuild(TARGETS, 0x800F4A7Cu, 6, 0x800F3140u);
        stage_Rect(sp + 0x18, 0x2E8, 0x80, 0xC, 0x20);
        room3_restore(sp + 0x18, 0, 3, 0x800F31B8u);
        stage_Rect(sp + 0x18, 0x2F2, 0x40, 0xC, 0x20);
        room3_restore(sp + 0x18, 3, 6, 0x800F3238u);
        GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
        GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
        break;
    case 4:
        if (!flag_test(EVENT_FLAGS, 0x39)) {
            GCALL2(F_LOAD_SOUNDS, 0xB, SOUND_BUFFER);
            GCALL3(F_LAMP_SPAWN, 0, 0, 0);
        } else {
            GCALL0(F_LIGHTS_OUT);
        }
        GCALL2(F_MESSAGE, 0, 1);
        break;
    case 5:
        GCALL2(F_MESSAGE, 0, 3);
        g_musicState = 0;
        if (flag_test(EVENT_FLAGS, 0x90)) {
            n_stage28_MusicCheck();
            g_musicState = 1;
        } else {
            n_stage28_MusicCheck();
            g_musicState = 2;
        }
        V0 = 0;
        return;
    case 6:
        if (flag_test(FLAGS_2FE0, 0x42)) GV(s32, GV(u32, 0x800A915C) + 0x20) = -0x3E8;
        break;
    }
    n_stage28_MusicCheck();
    V0 = 0;
}

/* 800F3364: the music check (stage_MusicCheck). */
void n_stage28_MusicCheck(void) { stage_MusicCheck(0x800F3364u); }

/* 800F35C0 (target): is the target's edge in reach (stage_InReach)? */
void n_stage28_InReach(void) { stage_InReach(); }

/* 800F37C8 (target, id): did the shot reach the breakable thing
 * (stage_TargetHit; its room 5 test 0x800F33C8)? */
void n_stage28_TargetHit(void) { stage_TargetHit(0x800F35C0u, 0x800F33C8u, 0x800F37C8u); }

#define EFFECTS          0x800C09D8u           /* 0x44-byte records */
#define EFFECT_SIZE      0x44
#define EF_CUR           GV(u32, 0x800C39A8)   /* the record being run */
#define F_EFFECT_ALLOC   0x80092E3Cu           /* (): a free record's index, or -1 */

/* 800F4350 (x, y, z): room 4's hanging lamp (stage28_LampUpdate) at x,
 * y, z: in room 4 started from the sprite at 0x800F4B2C (0x800C3A9A set),
 * elsewhere already down (state 2). */
void n_stage28_LampSpawn(void) {
    FRAME(0x20);
    s32 x = (s32)A0, z = (s32)A2;
    u32 y = A1;
    s16 idx = (s16)GCALL0(F_EFFECT_ALLOC);
    if (idx == -1) return;
    u32 p = EFFECTS + (u32)(s32)idx * EFFECT_SIZE;
    GV(u16, p + 0x34) = 0x100;
    GV(u16, p + 0x1C) |= 0x420;
    GV(u16, p + 0x10) = (u16)(x / 4);
    GV(u16, p + 0x12) = (u16)y;
    GV(u16, p + 0x18) = (u16)(z / 16);
    GV(u32, p + 0x3C) = 0x800F4458u;          /* stage28_LampUpdate */
    GV(u16, p + 0x22) = 0;
    GV(u16, p + 0x24) = 0;
    GV(u16, p + 0x26) = 0;
    GV(u16, p + 0x28) = 0;
    if (g_room == 4) {
        GV(u8, 0x800C3A9A) = 1;
        GCALL2(0x8008F044u, (u32)(s32)idx, 0x800F4B2Cu);
        GV(u16, p + 0x2C) = 0;
    } else {
        GV(u16, p + 0x2C) = 2;
        GV(u16, p + 0x1C) |= 4;
    }
}

/* 800F4458: the hanging lamp's frame. Shot (0x4000) while up: event flag
 * 0x39, the lights out (0x800F454C) and it starts to fall. Falling: speed
 * +0x16 a frame; past the floor (0x2EE0) it lands (state 2) with two
 * sounds. */
void n_stage28_LampUpdate(void) {
    FRAME(0x18);
    u32 p = EF_CUR;
    if (GV(s16, p + 0x2C) == 0 && (GV(u16, p + 0x1C) & 0x4000)) {
        u16 f = GV(u16, p + 0x1C);
        GV(u16, p + 0x2C) = 1;
        GV(u16, p + 0x30) = 0;
        GV(u16, p + 0x1C) = (u16)(f | 4);
        flag_set(EVENT_FLAGS, 0x39);
        GCALL0(F_LIGHTS_OUT);
    }
    p = EF_CUR;
    if (GV(s16, p + 0x2C) != 1) return;
    u16 v = (u16)(GV(u16, p + 0x30) + 0x16);
    u16 y = (u16)(GV(u16, p + 0x12) + v);
    GV(u16, p + 0x12) = y;
    GV(u16, p + 0x30) = v;
    if ((s16)y < 0x2EE1) return;
    GV(u16, p + 0x1C) &= 0xFFFB;
    GV(u16, p + 0x2C) = (u16)(GV(u16, p + 0x2C) + 1);
    sound_at(6, 1);
    sound_at(6, 2);
}

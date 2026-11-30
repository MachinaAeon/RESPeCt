/* Stage program 30 (STAGPROG overlay 30: stage 15): its hooks, the room
 * table, the room entry, the music check, the per-frame room hook and the
 * reach tests of its breakable things.
 *
 * Rooms 1 and 2 each have four breakable things (0x5C-byte records at
 * 0x800F4B4C, built on entry from a table of boxes; event flags 0x2C to
 * 0x2F, numbered the other way round in room 2). The entry puts the
 * broken ones' VRAM patches back and their target records' depth; while
 * the player shoots, each one not yet broken that the shot reached breaks
 * (as in stage 12). Room 1 also cycles two palette rows. The music: the
 * alarm track (1) while event flag 0x1E of the bank before is set and the
 * room's own flag isn't; room 2 sounds the alarm (once) when its first
 * enemy's record reads 0x16 at +0x315; the normal track back once the
 * room's flag is set or (rooms 2, 3) the enemy has no life left.
 *
 * Two stay translated: the room 5 test the hit test calls (800F3444,
 * stage_Room5Clear; the stage has no room 5) and room 2's alarm (800F3B18:
 * a sound, the screen shaken, the alarm track; the test scenarios don't
 * set it off).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"
#include "poll.h"

void n_stage30_InitHooks(void);
void n_stage30_RoomTable(void);
void n_stage30_RoomEnter(void);
void n_stage30_MusicCheck(void);
void n_stage30_InReach(void);
void n_stage30_TargetHit(void);
void n_stage30_RoomFrame(void);

#define g_musicOn       GV(u32, 0x800F4B38)   /* the normal track is on */
#define g_alarmCount    GV(u32, 0x800F4CC0)
#define g_lastButtons   0x800F4CC4u           /* u16 */
#define TARGETS         0x800F4B4Cu           /* 4 records of 0x5C bytes */
#define TARGET_SIZE     0x5C
#define F_TARGET_HIT    0x800F3844u           /* stage30_TargetHit (target, id) */
#define F_ENEMY_INDEX   0x800892D8u           /* (id): the enemy's index, or -1 */
#define ENEMIES         GV(u32, 0x800AB510)   /* 0x8C4-byte records; +0x31E life */

/* Room 1's palette rows: index, timer and table for rows 0x88 and 0x8C. */
#define CLUT1_IDX       0x800F4CBCu
#define CLUT2_IDX       0x800F4CBDu
#define CLUT1_TIMER     0x800F4CBEu
#define CLUT2_TIMER     0x800F4CBFu

/* Each room's things: the boxes (0x10 bytes each, copied into the
 * records), the patches' places (u16 x, y) and the target ids (s16). */
struct room_things { u32 boxes, places, ids; s32 depth; u16 rect_y; u8 flag0; s8 step; };
static const struct room_things ROOM1 = { 0x800F4A64u, 0x800F4AA4u, 0x800F4AB4u, -0x97C, 0, 0x2C, 1 };
static const struct room_things ROOM2 = { 0x800F4ABCu, 0x800F4AFCu, 0x800F4B0Cu, -0x3E8, 0x80, 0x2F, -1 };

/* 800F2C54: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage30_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F4B40u;
    GV(u32, 0x800BBB5C) = 0x800F4B3Cu;
}

/* 800F2C78: the room table and this room's entry (enemy layout list and
 * its length); room 1 sets 0x800B3D3C. Returns 0. */
void n_stage30_RoomTable(void) {
    u32 table = 0x800F4A08u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    GV(u32, 0x800B3D14) = 0x800F4A54u;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    if (idx == 1) GV(u16, 0x800B3D3C) = (u16)idx;
    V0 = 0;
}

/* The broken ones' patches put back (patch rect on the stack at r) and
 * their target records' depth (list read before). */
static void things_restore(const struct room_things *rt, u32 r, u32 list) {
    for (s32 i = 0; i < 4; i++) {
        if (!flag_test(EVENT_FLAGS, (u32)(rt->flag0 + rt->step * i))) continue;
        GCALL3(F_MOVE_IMAGE, r, GV(u16, rt->places + (u32)i * 4), GV(u16, rt->places + (u32)i * 4 + 2));
        GCALL1(F_DRAW_SYNC, 0);
        GV(s32, list + (u32)(s32)GV(s16, rt->ids + (u32)i * 2) * 0x14 + 0x10) = rt->depth;
    }
}

/* The music on entering rooms 1 and 2: the alarm track while flag 0x1E
 * (bank before) is set and the room's flag (`done`) isn't, else the music
 * check. */
static void enter_music(u32 done) {
    GCALL2(F_LOAD_SOUNDS, 0, SOUND_BUFFER);
    GCALL2(F_LOAD_SOUNDS, 6, SOUND_BUFFER);
    g_musicOn = 0;
    if (flag_test(FLAGS_2FA0, 0x1E) && !flag_test(ROOM_FLAGS, done)) {
        GCALL1(F_MUSIC_STOP, 0);
        g_musicTrack = 1;
        GCALL1(F_MUSIC_PLAY, 1);
        g_musicOn = 0;
    } else {
        n_stage30_MusicCheck();
        g_musicOn = 1;
    }
}

/* 800F2CDC: entering a room. Rooms 1 and 2: their breakable things
 * (above), the sounds, the music; room 1 its palette rows (two rows
 * swapped once event flag 0xA5 is set) and message 7 in one case; both
 * then set 0x800A8954. Room 3: the normal music once room flag 0xD8 is
 * set, else the alarm track. Others: the music check. Returns 0. */
void n_stage30_RoomEnter(void) {
    FRAME(0x28);
    const u32 r = sp + 0x10;
    s32 room = g_room;
    if (room == 1) {
        if (flag_test(EVENT_FLAGS, 0xA5)) {
            clut_anim(0x280, 0x85, 2);
            clut_anim(0x280, 0x82, 2);
        }
        GV(u8, CLUT1_TIMER) = 0;
        GV(u8, CLUT1_IDX) = 0;
        GV(u8, CLUT2_TIMER) = 0;
        GV(u8, CLUT2_IDX) = 0;
        GV(u32, 0x800A89C0u + 0x62C) = 0;
        stage_TargetsBuild(TARGETS, ROOM1.boxes, 4, 0x800F2E4Cu);
        stage_Rect(r, 0x3A0, 0, 0x10, 0x7F);
        things_restore(&ROOM1, r, g_targetList);
        enter_music(0xD6);
        if (GV(s32, 0x800B3D4C) == 0xF && GV(s32, 0x800B3CB8) == 2) GCALL2(F_MESSAGE, 0, 7);
        GV(u32, 0x800A8954) = 1;
    } else if (room == 2) {
        stage_TargetsBuild(TARGETS, ROOM2.boxes, 4, 0x800F3154u);
        stage_Rect(r, 0x3A0, 0x80, 0x10, 0x7F);
        things_restore(&ROOM2, r, g_targetList);
        enter_music(0xD7);
        GV(u32, 0x800A8954) = 1;
    } else if (room == 3) {
        g_musicOn = 0;
        if (flag_test(ROOM_FLAGS, 0xD8)) {
            n_stage30_MusicCheck();
            g_musicOn = 1;
        } else {
            GCALL1(F_MUSIC_STOP, 0);
            g_musicTrack = 1;
            GCALL1(F_MUSIC_PLAY, 1);
        }
    } else {
        n_stage30_MusicCheck();
    }
    V0 = 0;
}

/* 800F33E0: the music back to track 0 when it was swapped (track 1 on)
 * or the track wanted (0x80062E7C) isn't the one playing (0x8008FB40). */
void n_stage30_MusicCheck(void) { stage_MusicCheck(0x800F33E0u); }

/* 800F363C (target): is the target's edge in reach (stage_InReach)? */
void n_stage30_InReach(void) { stage_InReach(); }

/* 800F3844 (target, id): did the shot reach the breakable thing
 * (stage_TargetHit)? */
void n_stage30_TargetHit(void) { stage_TargetHit(0x800F363Cu, 0x800F3444u, 0x800F3844u); }

/* The normal track back (track 1 stopped). */
static void music_back(void) {
    GCALL1(F_MUSIC_STOP, 1);
    g_musicTrack = 0;
    GCALL1(F_MUSIC_PLAY, 0);
    g_musicOn = 1;
}

/* While the player shoots: each thing not yet broken that the shot
 * reached breaks (two sounds, its patch, its flag, debris, its target
 * record's depth). */
static void things_shoot(u32 sp, const struct room_things *rt) {
    const u32 r = sp + 0x18;
    stage_Rect(r, 0x3A0, rt->rect_y, 0x10, 0x7F);
    u32 list = g_targetList;
    for (s32 i = 0; i < 4; i++) {
        u32 flag = (u32)(rt->flag0 + rt->step * i);
        u32 t = TARGETS + (u32)i * TARGET_SIZE, id = rt->ids + (u32)i * 2;
        if (flag_test(EVENT_FLAGS, flag)) continue;
        if (GCALL2(F_TARGET_HIT, t, (u32)(s32)GV(s16, id)) == 0) continue;
        sound_at(6, 3);
        sound_at(6, 4);
        GCALL3(F_MOVE_IMAGE, r, GV(u16, rt->places + (u32)i * 4), GV(u16, rt->places + (u32)i * 4 + 2));
        GCALL1(F_DRAW_SYNC, 0);
        flag_set(EVENT_FLAGS, flag);
        GS(u32, sp + 0x10) = 0xE;
        GCALL4(F_EN_DRAW, t, 0, 0, 0);
        GV(s32, list + (u32)(s32)GV(s16, id) * 0x14 + 0x10) = rt->depth;
    }
}

/* Step one of room 1's palette rows when its timer runs out. */
static void clut_step(u32 idx, u32 timer, u32 table, u32 y) {
    u8 t = (u8)(GV(u8, timer) - 1);
    GV(u8, timer) = t;
    if ((s8)t > 0) return;
    stage_ClutTableStep(idx, timer, table, 0x280, y);
}

/* 800F3BAC: every frame, by room. Room 1: its palette rows; the normal
 * track back once room flag 0xD6 is set; 0x800A85DC from 0x800B4D6A while
 * 0x800AF56A is set; its things while the player shoots; the music again.
 * Room 2: the alarm (800F3B18; its count cleared while flag 0x1E is clear),
 * the normal track back once the first enemy has no life left, its things. Room 3: the normal
 * track back once enemy 0xD8 has no life left. Returns 0. */
void n_stage30_RoomFrame(void) {
    FRAME(0x38);
    s32 room = g_room;
    if (room == 1) {
        clut_step(CLUT1_IDX, CLUT1_TIMER, 0x800F4B14u, 0x88);
        clut_step(CLUT2_IDX, CLUT2_TIMER, 0x800F4B2Cu, 0x8C);
        if (g_musicOn == 0 && flag_test(ROOM_FLAGS, 0xD6)) music_back();
        if (GV(s16, 0x800AF56A) != 0) GV(s32, 0x800A85DC) = GV(s16, 0x800B4D6A);
        if (stage_NotFiring(g_lastButtons) == 0) things_shoot(sp, &ROOM1);
        if (g_musicOn == 0 && flag_test(ROOM_FLAGS, 0xD6)) music_back();
    } else if (room == 2) {
        u32 p = ENEMIES;
        if (GV(u8, p + 0x315) == 0x16 && GV(u8, p + 0x29) == 0 && flag_test(FLAGS_2FA0, 0x1E)) {
            GCALL0(0x800F3B18u);   /* the alarm, once */
        } else if (!flag_test(FLAGS_2FA0, 0x1E)) {
            g_alarmCount = 0;
        }
        if (g_musicOn == 0 && GV(s16, ENEMIES + 0x31E) <= 0) music_back();
        if (stage_NotFiring(g_lastButtons) == 0) things_shoot(sp, &ROOM2);
    } else if (room == 3) {
        if (g_musicOn == 0) {
            s32 i = (s32)GCALL1(F_ENEMY_INDEX, 0xD8);
            if (i >= 0 && GV(s16, ENEMIES + (u32)i * 0x8C4 + 0x31E) <= 0) music_back();
        }
    }
    V0 = 0;
}

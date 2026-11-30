/* Stage program 19 (STAGPROG overlay 19: stage 4): its hooks, the room
 * table, the room entry, the music check and the per-frame room hook
 * (rooms 2 and 5).
 *
 * Room 2 turns one of its room objects (object 2: held at height -1500,
 * spinning about x). In room 5, once event flag 0x40 is set its event
 * (0x800F3584) runs once with a white flash (flag 0x5F); once room flags
 * 0x63 and 0x64 are both set the music stops (once) and event flag 0xA0
 * is set.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "poll.h"

void n_stage19_RoomFrame(void);
void n_stage19_InitHooks(void);
void n_stage19_RoomTable(void);
void n_stage19_RoomEnter(void);
void n_stage19_MusicCheck(void);

#define g_musicStopped  GV(s32, 0x800F3808)   /* room 5 (reset at room start) */
#define ROOM_OBJ2       (0x800A89C0u + 2 * 0x318 + 0x180)   /* its 3D object */
#define F_ROOM5_EVENT   0x800F3584u           /* ovl19, not decompiled */
#define F_COORD_SET_MATRIX 0x8006F69Cu        /* coord_SetMatrix (object, 0) */

/* 800F30D4: every frame, by room. Returns 0. */
void n_stage19_RoomFrame(void) {
    FRAME(0x20);
    switch (g_room) {
    case 2:
        GV(s32, ROOM_OBJ2 + 0x1C) = -0x5DC;
        GV(u16, ROOM_OBJ2 + 0x44) = (u16)(GV(u16, ROOM_OBJ2 + 0x44) + 8);
        GCALL2(F_COORD_SET_MATRIX, ROOM_OBJ2, 0);
        break;
    case 5:
        if (flag_test(EVENT_FLAGS, 0x40) && !flag_test(EVENT_FLAGS, 0x5F)) {
            GCALL0(F_ROOM5_EVENT);
            screen_flash();
            flag_set(EVENT_FLAGS, 0x5F);
        }
        if (g_musicStopped == 0 && flag_test(ROOM_FLAGS, 0x63) && flag_test(ROOM_FLAGS, 0x64)) {
            GCALL1(F_MUSIC_STOP, 0);
            g_musicStopped = 1;
        }
        if (flag_test(ROOM_FLAGS, 0x63) && flag_test(ROOM_FLAGS, 0x64) &&
            !flag_test(EVENT_FLAGS, 0xA0))
            flag_set(EVENT_FLAGS, 0xA0);
        break;
    }
    V0 = 0;
}

/* 800F2C54: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage19_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F3ACCu;
    GV(u32, 0x800BBB5C) = 0x800F3AC8u;
}

/* 800F2C78: the room table and this room's entry (enemy layout list and
 * its length). Returns 0. */
void n_stage19_RoomTable(void) {
    u32 table = 0x800F39ECu;
    GV(u32, ROOM_INFO) = table;
    GV(u32, 0x800B3D14) = 0x800F3AC0u & 0x7FFFFFFF;
    u32 entry = table + (u32)g_roomIndex * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    V0 = 0;
}

/* 800F2CD8: entering a room. Room 2: the music check; 20 of the room's
 * points (the record at 0x800A915C, +0x5C) raised by 1500 and object 2
 * lowered to -1500. Room 4: the music check; its patches after event
 * flag 0x40. Room 5: its broken parts after event flag 0x3F; after flag
 * 0x40 its patches and, the first time room flag 0x63 is set without
 * 0x64, a message, the music back and its enemy (0x64) woken; else the
 * sound set 0xC; then message 1. Others: the music check. Returns 0. */
void n_stage19_RoomEnter(void) {
    FRAME(0x30);
    switch (g_room) {
    case 2: {
        n_stage19_MusicCheck();
        u32 v = GV(u32, GV(u32, 0x800A915C) + 0x5C) + 2;
        for (s32 i = 0;;) {
            GV(u16, v) = (u16)(GV(u16, v) + 0x5DC);
            i++;
            v += 8;
            if (!(i < 0x14)) break;
            LOOP_POLL(0x800F2D5Cu);
        }
        GV(s32, 0x800A89C0u + 0x7CC) = -0x5DC;
        GCALL2(F_COORD_SET_MATRIX, 0x800A89C0u + 0x7B0, 0);
        break;
    }
    case 4:
        n_stage19_MusicCheck();
        if (!flag_test(EVENT_FLAGS, 0x40)) break;
        stage_Rect(sp + 0x10, 0x396, 0, 0x2A, 0x80);
        GCALL3(F_MOVE_IMAGE, sp + 0x10, 0x396, 0x80);
        stage_Rect(sp + 0x10, 0x160, 0x1E1, 0x10, 1);
        GCALL3(F_MOVE_IMAGE, sp + 0x10, 0x170, 0x1E1);
        GCALL1(F_DRAW_SYNC, 0);
        break;
    case 5:
        if (flag_test(EVENT_FLAGS, 0x3F)) {
            stage_PartsSet(0x800A8FF0u, 0, 0x10, 0xF, 0x10, 0x800F2EB4u);
            GV(u8, 0x800A8D02) = 0;
        }
        if (flag_test(EVENT_FLAGS, 0x40)) {
            stage_Rect(sp + 0x18, 0x340, 0, 0x30, 0x80);
            GCALL3(F_MOVE_IMAGE, sp + 0x18, 0x300, 0);
            stage_Rect(sp + 0x18, 0x1B0, 0x1E2, 0x10, 1);
            GCALL3(F_MOVE_IMAGE, sp + 0x18, 0x1B0, 0x1E1);
            if (flag_test(ROOM_FLAGS, 0x63) && !flag_test(ROOM_FLAGS, 0x64)) {
                GCALL2(F_MESSAGE, 0, 7);
                flag_set(EVENT_FLAGS, 0x40);
                g_musicTrack = 0;
                GCALL1(F_MUSIC_PLAY, 0);
                s32 i = (s32)GCALL1(0x800892D8u, 0x64);
                if (i >= 0) {
                    u32 o = (u32)i * 0x8C4;
                    u32 e = GV(u32, 0x800AB510) + o;
                    GCALL3(0x800802C8u, e, 3, (u32)(s32)GV(s16, e + 0x85E));
                    e = o + GV(u32, 0x800AB510);
                    GV(u16, e + 0x392) = 0x9C4;
                    GV(u16, e + 0x616) = 0x7D0;
                    GV(u16, e + 0x672) = 0x7D0;
                }
            }
            GCALL1(F_DRAW_SYNC, 0);
            GV(u8, 0x800A8D02) = 0;
        } else {
            GCALL2(F_LOAD_SOUNDS, 0xC, 0);
        }
        g_musicStopped = 0;
        if (flag_test(ROOM_FLAGS, 0x63) && flag_test(ROOM_FLAGS, 0x64)) g_musicStopped = 1;
        GCALL2(F_MESSAGE, 0, 1);
        break;
    default:
        n_stage19_MusicCheck();
        break;
    }
    V0 = 0;
}

/* 800F3070: the music check (stage_MusicCheck). */
void n_stage19_MusicCheck(void) { stage_MusicCheck(0x800F3070u); }

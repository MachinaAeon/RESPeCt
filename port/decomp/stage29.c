/* Stage program 29 (STAGPROG overlay 29: stage 14, the arcade and the
 * casino, area57 / area58): its hooks, the room table, the room entry
 * (messages and event flags in rooms 0 and 1, a record moved in room 4),
 * the music check, and its per-frame update (the third entry of its
 * function table, 0x800F2FE0), which does nothing.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"

void n_stage29_InitHooks(void);
void n_stage29_RoomTable(void);
void n_stage29_RoomEnter(void);
void n_stage29_MusicCheck(void);
void n_stage29_Update(void);

/* 800F2C54: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage29_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F2FE0u;
    GV(u32, 0x800BBB5C) = 0x800F2FDCu;
}

/* 800F2C78: the room table and this room's entry (enemy layout list and
 * its length). Returns 0. */
void n_stage29_RoomTable(void) {
    u32 table = 0x800F2F4Cu;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    GV(u32, 0x800B3D14) = 0x800F2FC0u;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    V0 = 0;
}

/* 800F2CCC: entering a room. Room 0: event flag 0x8E set, message 5, and
 * the music check only once flag 0x93 is set. Room 1: 0x800A8610 set,
 * 0x800A8954 set until flag 0x8F, message 1, the music check. Room 4:
 * once flag 0x5B (0x80062FE0) is set, +0x20 of the record at 0x800A915C
 * to -1000; the music check. Others: the music check. Returns 0. */
void n_stage29_RoomEnter(void) {
    FRAME(0x18);
    s32 room = g_room;
    if (room == 0) {
        flag_set(EVENT_FLAGS, 0x8E);
        GCALL2(F_MESSAGE, 0, 5);
        if (!flag_test(EVENT_FLAGS, 0x93)) { V0 = 0; return; }
    } else if (room == 1) {
        GV(u32, 0x800A8610) = 1;
        if (!flag_test(EVENT_FLAGS, 0x8F)) GV(u32, 0x800A8954) = 1;
        GCALL2(F_MESSAGE, 0, 1);
    } else if (room == 4) {
        if (flag_test(FLAGS_2FE0, 0x5B)) GV(u32, GV(u32, 0x800A915C) + 0x20) = (u32)-0x3E8;
    }
    n_stage29_MusicCheck();
    V0 = 0;
}

/* 800F2DC0: the music back to track 0 when it was swapped (track 1 on)
 * or the track wanted (0x80062E7C) isn't the one playing (0x8008FB40). */
void n_stage29_MusicCheck(void) { stage_MusicCheck(0x800F2DC0u); }

/* 800F2E24: nothing; returns 0. */
void n_stage29_Update(void) {
    V0 = 0;
}

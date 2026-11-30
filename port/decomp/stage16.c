/* Stage program 16 (STAGPROG overlay 16: stage 1): its hooks, the room
 * table, the music check and the per-frame room hook (rooms 0 and 1).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"

void n_stage16_InitHooks(void);
void n_stage16_RoomTable(void);
void n_stage16_RoomEnter(void);
void n_stage16_MusicCheck(void);
void n_stage16_RoomFrame(void);

/* 800F2C54: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage16_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F3250u;
    GV(u32, 0x800BBB5C) = 0x800F324Cu;
}

/* 800F2C78: the room table and this room's entry (enemy layout list and
 * its length), the bytes at 0x800B3D0C cleared. Rooms 0 and 1 also set
 * 0x800B3CC2, 0x800AF564 (6500) and 0x800A8848 (8500), call 0x80092CF0
 * (20 or 21) and keep a pointer at 0x800A89B0. Returns 0. */
void n_stage16_RoomTable(void) {
    FRAME(0x18);
    u32 table = 0x800F3178u;
    GV(u32, 0x800B3D14) = 0x800F3244u & 0x7FFFFFFFu;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, 0x800A89B0) = 0;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u8, 0x800B3D0C) = 0;
    GV(u8, 0x800B3D0D) = 0;
    GV(u8, 0x800B3D0E) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    if (idx == 0 || idx == 1) {
        GV(u16, 0x800B3CC2) = 1;
        GV(u32, 0x800AF564) = 0x1964;
        GV(u32, 0x800A8848) = 0x2134;
        GCALL1(0x80092CF0u, idx == 0 ? 0x14 : 0x15);
        GV(u32, 0x800A89B0) = idx == 0 ? 0x800F3060u : 0x800F3068u;
    }
    V0 = 0;
}

/* 800F2D84: entering a room: the music check. Returns 0. */
void n_stage16_RoomEnter(void) {
    FRAME(0x18);
    n_stage16_MusicCheck();
    V0 = 0;
}

/* 800F2DA4: the music back to track 0 when it was swapped (track 1 on)
 * or the track wanted (0x80062E7C) isn't the one playing (0x8008FB40). */
void n_stage16_MusicCheck(void) { stage_MusicCheck(0x800F2DA4u); }

/* 800F2E08: every frame: rooms 0 and 1 run 0x800911CC. Returns 0. */
void n_stage16_RoomFrame(void) {
    FRAME(0x18);
    s32 room = g_room;
    if (room < 2 && room >= 0) GCALL0(0x800911CCu);
    V0 = 0;
}

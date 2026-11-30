/* Stage program 21 (STAGPROG overlay 21: stage 6): its hooks and the room
 * table.
 *
 * The rest (the room entry, which until event flag 0x89 starts a script
 * with a quake; the music check; the per-frame hook; the quake's script
 * op) stays translated: it is only reached once its rooms are entered,
 * which the warps in the test scenarios don't get past.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"

void n_stage21_InitHooks(void);
void n_stage21_RoomTable(void);

/* 800F2C68: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage21_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F3310u;
    GV(u32, 0x800BBB5C) = 0x800F330Cu;
}

/* 800F2C8C: the room table and this room's entry (enemy layout list and
 * its length); 0x80092CF0 (15); 0x800AF568, 0x800B3D3C and 0x800B3CC2
 * set, 0x800AF564 (6500), 0x800A8848 (9500), the bytes at 0x800B3D0C
 * cleared; the pointer at 0x800A89B0 once event flag 0x89 is set, else 0.
 * Returns 0. */
void n_stage21_RoomTable(void) {
    FRAME(0x18);
    u32 table = 0x800F32C4u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800B3D14) = 0x800F32F0u & 0x7FFFFFFFu;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    GCALL1(0x80092CF0u, 0xF);
    GV(u16, 0x800AF568) = 1;
    GV(u32, 0x800AF564) = 0x1964;
    GV(u32, 0x800A8848) = 0x251C;
    GV(u8, 0x800B3D0C) = 0;
    GV(u8, 0x800B3D0D) = 0;
    GV(u8, 0x800B3D0E) = 0;
    GV(u16, 0x800B3D3C) = 1;
    GV(u16, 0x800B3CC2) = 1;
    if (flag_test(EVENT_FLAGS, 0x89)) GV(u32, 0x800A89B0) = 0x800F328Cu;
    else GV(u32, 0x800A89B0) = 0;
    V0 = 0;
}


/* Stage program 20 (STAGPROG overlay 20: stage 5): its hooks and the room
 * table.
 *
 * The rest (the room entry, the music check, the per-frame hook, a line
 * drawn for an effect) stays translated: it is only reached
 * once its rooms are entered, which the warps in the test scenarios don't
 * get past (room 0 waits in the last step of loading).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"

void n_stage20_InitHooks(void);
void n_stage20_RoomTable(void);

/* 800F2C54: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage20_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F36D8u;
    GV(u32, 0x800BBB5C) = 0x800F36D4u;
}

/* 800F2C78: the room table and this room's entry (enemy layout list and
 * its length); 0x80092CF0 (0); the bytes at 0x800B3D0C cleared;
 * 0x800B3CC2, 0x800B3D3C and 0x800AF568 set, 0x800AF564 (5500),
 * 0x800A8848 (7500) and the pointer at 0x800A89B0. Returns 0. */
void n_stage20_RoomTable(void) {
    FRAME(0x18);
    u32 table = 0x800F36A0u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800B3D14) = 0x800F36CCu & 0x7FFFFFFFu;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    GCALL1(0x80092CF0u, 0);
    GV(u8, 0x800B3D0C) = 0;
    GV(u8, 0x800B3D0D) = 0;
    GV(u8, 0x800B3D0E) = 0;
    GV(u16, 0x800B3CC2) = 1;
    GV(u16, 0x800B3D3C) = 1;
    GV(u16, 0x800AF568) = 1;
    GV(u32, 0x800AF564) = 0x157C;
    GV(u32, 0x800A8848) = 0x1D4C;
    GV(u32, 0x800A89B0) = 0x800F3668u;
    V0 = 0;
}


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
void n_stage20_RoomFrame(void);
void n_stage20_LineDraw(void);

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


/* 800F2DC8: per frame: 0x800911CC. */
void n_stage20_RoomFrame(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x800F2DD8u, 0x800911CCu, A0, A1, A2, A3);
    V0 = 0;
}

/* 800F2DE8 (ot): the running effect (0x800C39A8) drawn as a flat line
 * from its place (+0x10, +0x12, +0x18) to its end (+0x22, +0x24, +0x26),
 * in its colour (+0x28, +0x2A, +0x2C), when its depth is in range. */
void n_stage20_LineDraw(void) {
    FRAME(0xE0);
    MEM_W32(sp + 0xD0, R[18]);
    MEM_W32(sp + 0xD8, R[31]);
    MEM_W32(sp + 0xD4, R[19]);
    MEM_W32(sp + 0xCC, R[17]);
    MEM_W32(sp + 0xC8, R[16]);
    const u32 in_s0 = R[16], in_s1 = R[17], in_s2 = R[18], in_s3 = R[19];
    R[18] = 0x800C0000u;
    R[19] = A0;
    const u32 ot = A0;
    u32 e = GV(u32, 0x800C39A8u);
    GS(u32, sp + 0x38) = (u32)((s32)GV(s16, e + 0x10) << 2);
    GS(u32, sp + 0x3C) = (u32)(s32)GV(s16, e + 0x12);
    GS(u32, sp + 0x64) = 0;
    GS(u16, sp + 0x68) = 0;
    GS(u32, sp + 0x6C) = 0;
    GS(u32, sp + 0x40) = (u32)((s32)GV(s16, e + 0x18) << 4);
    gcall_ra(0x800F2E44u, 0x8006F69Cu, sp + 0x20, 0, A2, A3);
    R[16] = sp + 0x70;
    gcall_ra(0x800F2E54u, 0x800339E8u, sp + 0x20, sp + 0x70, A2, A3);     /* gs_GetLs */
    gcall_ra(0x800F2E5Cu, 0x8002CF14u, sp + 0x70, A1, A2, A3);           /* gte_SetLsMatrix */
    e = GV(u32, 0x800C39A8u);
    GS(u16, sp + 0x94) = 0;
    {
        const u16 dx = (u16)(((s32)GV(s16, e + 0x22) - (s32)GV(s16, e + 0x10)) << 2);
        GS(u16, sp + 0xA0) = dx;
        GS(u16, sp + 0x98) = dx;
        const u16 dy = (u16)(GV(u16, e + 0x24) - GV(u16, e + 0x12));
        GS(u16, sp + 0xA2) = dy;
        GS(u16, sp + 0x9A) = dy;
        GS(u32, sp + 0x90) = 0;
        const u16 dz = (u16)(((s32)GV(s16, e + 0x26) - (s32)GV(s16, e + 0x18)) << 4);
        GS(u16, sp + 0xA4) = dz;
        GS(u16, sp + 0x9C) = dz;
    }
    GS(u32, sp + 0x10) = sp + 0xB0;
    GS(u32, sp + 0x14) = sp + 0xB8;
    GS(u32, sp + 0x18) = sp + 0xC0;
    GS(u32, sp + 0x1C) = sp + 0xC4;
    const u32 z = gcall_ra(0x800F2EE0u, 0x8002A988u, sp + 0x90, sp + 0x98, sp + 0xA0, sp + 0xA8);   /* gte_RotTransPers3 */
    R[17] = z;
    if (z - 0x10 < 0x3FF0) {
        const u32 prim = GV(u32, ot);
        R[16] = prim;
        gcall_ra(0x800F2F00u, 0x80038368u, prim, A1, A2, A3);
        GV(u16, prim + 0x8) = GS(u16, sp + 0xA8);
        GV(u16, prim + 0xA) = GS(u16, sp + 0xAA);
        GV(u16, prim + 0xC) = GS(u16, sp + 0xB8);
        GV(u16, prim + 0xE) = GS(u16, sp + 0xBA);
        GV(u8, prim + 4) = GV(u8, GV(u32, 0x800C39A8u) + 0x28);
        GV(u8, prim + 5) = GV(u8, GV(u32, 0x800C39A8u) + 0x2A);
        GV(u8, prim + 6) = GV(u8, GV(u32, 0x800C39A8u) + 0x2C);
        R[16] = prim + 0x10;
        const u32 slot = (u32)(((s32)z >> 3) << 2) + 0x800AFCB8u + ((u32)GV(u8, 0x80062D1Cu) << 13);
        gcall_ra(0x800F2F88u, 0x800381E8u, slot, prim, A2, A3);           /* libgpu_AddPrim */
        GV(u32, ot) = prim + 0x10;
    }
    R[16] = in_s0; R[17] = in_s1; R[18] = in_s2; R[19] = in_s3;
}

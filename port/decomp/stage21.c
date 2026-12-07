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
#include "poll.h"

void n_stage21_InitHooks(void);
void n_stage21_RoomTable(void);
void n_stage21_RoomEnter(void);
void n_stage21_MusicCheck(void);
void n_stage21_RoomFrame(void);
void n_stage21_OpQuake(void);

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


/* 800F2DCC: the music check (stage_MusicCheck). */
void n_stage21_MusicCheck(void) { stage_MusicCheck(0x800F2DCCu); }

/* 800F2D74: room entry: until event flag 0x89, the enemies are held back
 * (their count kept at 0x800F331C, 0 meanwhile) and the quake's script
 * (0x800F32F8) starts; then the music check. */
void n_stage21_RoomEnter(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    const u32 v = gcall_ra(0x800F2D8Cu, 0x8008F64Cu, 0x80062FC0u, 0x89, A2, A3);
    A0 = 0;
    if (v == 0) {
        const u16 n = GV(u16, 0x800AF530u);
        GV(u32, 0x800AF530u) = 0;
        GV(u16, 0x800F331Cu) = n;
        gcall_ra(0x800F2DB4u, 0x8008D4BCu, 0, 0x800F32F8u, A2, A3);
    }
    R[31] = 0x800F2DBCu;
    n_stage21_MusicCheck();
    V0 = 0;
}

/* 800F2E30: per frame: once event flag 0x89 is set, 0x800911CC. */
void n_stage21_RoomFrame(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (gcall_ra(0x800F2E48u, 0x8008F64Cu, 0x80062FC0u, 0x89, A2, A3)) gcall_ra(0x800F2E58u, 0x800911CCu, A0, A1, A2, A3);
    V0 = 0;
}

#define QUAKE_TIME GV(u16, 0x800F331E)

/* 800F2E68: the quake's script op (A0 = its thread), by step: 0 starts the
 * scene model, stops the player (0x800A8610 = 0) and starts a rumble; 1
 * rumbles in turns (every 6 frames, weaker from 180) up to frame 310; 2
 * waits to frame 417; 3 wakes the 14 objects of 0x800A89C0 (+0x2B = 1,
 * +0x314 = -1), lets the player go again, runs 0x80090DC4 and puts the
 * player at its place; 4 brings the enemies back (their count from
 * 0x800F331C) and the script goes on (+4, 0). 1 otherwise. */
void n_stage21_OpQuake(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x14, R[31]);
    const u32 in_s0 = R[16];
    const u32 th = A0;
    R[16] = th;
    const u32 step = (u32)(s32)GV(s16, th + 4);
    V0 = 1;
    if (step >= 5) goto out;
    LOOP_POLL(0x800F2EA0u);
    switch (step) {
    case 0:
        GV(u32, 0x800A8610u) = 0;
        gcall_ra(0x800F2EBCu, 0x800925C4u, 0x800A8FF0u, A1, A2, A3);
        gcall_ra(0x800F2ED0u, 0x800731BCu, 0, 0xFF, 0, 0xFFFF);
        QUAKE_TIME = 0;
        break;
    case 1: {
        const u16 t16 = (u16)(QUAKE_TIME + 1);
        QUAKE_TIME = t16;
        const s32 t = (s16)t16;
        if (t >= 310) {
            gcall_ra(0x800F2FACu, 0x800731BCu, 1, 0xC0, 0, 0xFFFF);
            break;
        }
        const s32 odd = (t / 6) & 1;
        if (t >= 180) {
            if (odd) gcall_ra(0x800F2F90u, 0x800731BCu, 1, 0x70, 0, 0xFFFF);
            else gcall_ra(0x800F2F78u, 0x800731BCu, 0x70, 1, 0xFFFF, 0);
        } else {
            if (odd) gcall_ra(0x800F2F90u, 0x800731BCu, 1, 0x40, 0, 0xFFFF);
            else gcall_ra(0x800F2F78u, 0x800731BCu, 1, 1, 0, 0);
        }
        V0 = 1;
        goto out;
    }
    case 2: {
        const u16 t16 = (u16)(QUAKE_TIME + 1);
        QUAKE_TIME = t16;
        if ((s16)t16 < 417) goto out;
        break;
    }
    case 3: {
        u32 p = 0x800A89C0u + 0x314;
        for (s32 i = 0;;) {
            i++;
            GV(u8, p - 0x2E9) = 1;
            GV(u32, p) = 0xFFFFFFFFu;
            p += 0x318;
            if (!(i < 14)) break;
            LOOP_POLL(0x800F3018u);
        }
        gcall_ra(0x800F3034u, 0x800731BCu, 1, 1, 0, 0);
        GV(u32, 0x800A8610u) = 1;
        GV(u32, 0x800A89B0u) = 0x800F328Cu;
        gcall_ra(0x800F3054u, 0x80090DC4u, A0, A1, A2, A3);
        const u32 pl = 0x800A85C0u;
        GV(u32, pl + 0x18) = 0x29CE;
        GV(u32, pl + 0x1C) = 0xFFFFD120u;
        GV(u32, pl + 0x20) = 0x14946;
        GV(u16, pl + 0x46) = 0x84D;
        break;
    }
    case 4:
        GV(u32, 0x800AF530u) = (u32)(s32)GV(s16, 0x800F331Cu);
        GV(u32, th) += 4;
        V0 = 0;
        goto out;
    }
    GV(u16, th + 4) = (u16)(GV(u16, th + 4) + 1);
    V0 = 1;
out:
    R[16] = in_s0;
}

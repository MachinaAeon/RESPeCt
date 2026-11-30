/* Stage program 25 (STAGPROG overlay 25: stage 10): its hooks, the room
 * table, the room entry (room 4: its fires lit from a table, a message),
 * the music check, the per-frame room hook (nothing) and the fires (the
 * flames of stage 7, without their smoke).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"
#include "poll.h"

void n_stage25_InitHooks(void);
void n_stage25_RoomTable(void);
void n_stage25_RoomEnter(void);
void n_stage25_MusicCheck(void);
void n_stage25_RoomFrame(void);
void n_stage25_SpawnFlame(void);
void n_stage25_FlameUpdate(void);

/* ---- the game's effect records ---- */
#define EFFECTS          0x800C09D8u           /* 0x44-byte records */
#define EFFECT_SIZE      0x44
#define EF_CUR           GV(u32, 0x800C39A8)   /* the record being run */
#define EF_FLAGS2(p)     GV(u16, (p) + 0x02)
#define EF_SIZE_W(p)     GV(u16, (p) + 0x08)   /* base width, height */
#define EF_SIZE_H(p)     GV(u16, (p) + 0x0A)
#define EF_X(p)          GV(u16, (p) + 0x10)
#define EF_Y(p)          GV(u16, (p) + 0x12)
#define EF_W(p)          GV(u16, (p) + 0x14)   /* drawn width, height */
#define EF_H(p)          GV(u16, (p) + 0x16)
#define EF_Z(p)          GV(u16, (p) + 0x18)
#define EF_LIFE(p)       GV(u16, (p) + 0x1A)
#define EF_FLAGS(p)      GV(u16, (p) + 0x1C)
#define EF_FRAME(p)      GV(u16, (p) + 0x1E)
#define EF_Y0(p)         GV(u16, (p) + 0x28)
#define EF_ANGLE(p)      GV(u16, (p) + 0x2C)
#define EF_SCALE_X(p)    GV(u16, (p) + 0x2E)
#define EF_VY(p)         GV(u16, (p) + 0x30)   /* height scale */
#define EF_SWAY(p)       GV(u16, (p) + 0x32)
#define EF_UPDATE(p)     GV(u32, (p) + 0x3C)   /* run every frame */
#define F_EFFECT_ALLOC   0x80092E3Cu   /* (): a free record's index, or -1 */
#define F_EFFECT_INIT    0x800945B4u   /* (record, template) */
#define F_EFFECT_SPRITE  0x800947D4u   /* (sprite def): start it (uses EF_CUR) */
#define F_EFFECT_ANIM    0x800940C4u   /* (): animate EF_CUR */
#define F_RAND_SDK       0x800398A8u   /* rand() */
#define FLAME_TEMPLATE   0x800A7038u
#define FLAME_SPRITE     0x800A7B00u
#define FIRES            0x800F33F4u   /* room 4's fires: 0x14 bytes each (x, y, z, -, scale), ended by -1 */

static s32 sdk_rand(void) { return (s32)GCALL0(F_RAND_SDK); }

/* 800F2C54: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage25_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F345Cu;
    GV(u32, 0x800BBB5C) = 0x800F3458u;
}

/* 800F2C78: the room table and this room's entry (enemy layout list and
 * its length); 0x800B3D14 by room (rooms 1 and 3 their own). Returns 0. */
void n_stage25_RoomTable(void) {
    u32 table = 0x800F3324u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    if (idx == 1 || idx == 3) GV(u32, 0x800B3D14) = 0x800F33D8u;
    else GV(u32, 0x800B3D14) = 0x800F33B0u & 0x7FFFFFFFu;
    V0 = 0;
}

/* 800F2CF8: entering a room. Room 4: 0x800A8610 set; once flag 0x4A
 * (0x80062FE0) is set, +0x18 of the record at 0x800A915C to -1000; its
 * fires lit; the music check; 0x800A8954 set until event flag 0x88;
 * message 1. The other rooms: the music check. Returns 0. */
void n_stage25_RoomEnter(void) {
    FRAME(0x28);
    if (g_room == 4) {
        GV(u32, 0x800A8610) = 1;
        if (flag_test(FLAGS_2FE0, 0x4A)) GV(u32, GV(u32, 0x800A915C) + 0x18) = (u32)-0x3E8;
        for (u32 f = FIRES; GV(s32, f) != -1; f += 0x14) {
            GS(u32, sp + 0x10) = GV(u32, f + 0x10);
            gcall(0x800F2E70u, GV(u32, f), GV(u32, f + 4), GV(u32, f + 8), GV(u32, f + 0xC));
            LOOP_POLL(0x800F2D90);
        }
        n_stage25_MusicCheck();
        if (!flag_test(EVENT_FLAGS, 0x88)) GV(u32, 0x800A8954) = 1;
        GV(u32, 0x800A8610) = 1;
        GCALL2(F_MESSAGE, 0, 1);
    } else {
        n_stage25_MusicCheck();
    }
    V0 = 0;
}

/* 800F2E04: the music back to track 0 when it was swapped (track 1 on)
 * or the track wanted (0x80062E7C) isn't the one playing (0x8008FB40). */
void n_stage25_MusicCheck(void) { stage_MusicCheck(0x800F2E04u); }

/* 800F2E68: every frame: nothing. Returns 0. */
void n_stage25_RoomFrame(void) {
    V0 = 0;
}

/* 800F2E70 (x, y, z, -, scale): light a flame (stage25_FlameUpdate) at
 * x, y, z; scale (the fifth argument, on the stack) is two halves. */
void n_stage25_SpawnFlame(void) {
    FRAME(0x18);
    s32 x = (s32)A0, z = (s32)A2;
    u32 y = A1;
    u32 arg5 = sp + 0x18 + 0x10;      /* in the caller's frame */
    GS(u32, sp + 0x18) = A0;          /* the arguments' home slots */
    GS(u32, sp + 0x1C) = A1;
    GS(u32, sp + 0x20) = A2;
    GS(u32, sp + 0x24) = A3;
    s16 idx = (s16)GCALL0(F_EFFECT_ALLOC);
    if (idx == -1) return;
    u32 p = EFFECTS + (u32)(s32)idx * EFFECT_SIZE;
    EF_CUR = p;
    EF_FLAGS(p) |= 0x418;
    GCALL2(F_EFFECT_INIT, p, FLAME_TEMPLATE);
    p = EF_CUR;
    EF_FLAGS2(p) |= 0x20;
    EF_X(p) = (u16)(x / 4);
    EF_Y(p) = (u16)y;
    EF_Z(p) = (u16)(z / 16);
    GCALL1(F_EFFECT_SPRITE, FLAME_SPRITE);
    s32 r = sdk_rand() >> 5;
    p = EF_CUR;
    EF_FRAME(p) = (u16)(r % 12);
    EF_SCALE_X(p) = GS(u16, arg5);
    EF_VY(p) = GS(u16, arg5 + 2);
    r = sdk_rand();
    p = EF_CUR;
    EF_UPDATE(p) = 0x800F2FECu;           /* stage25_FlameUpdate */
    EF_SWAY(p) = (u16)((r >> 3) % 20 + 0x10);
}

/* 800F2FEC: a flame's frame: animate (holding a frame now and then),
 * sway, scale, the bottom kept where it was. */
void n_stage25_FlameUpdate(void) {
    FRAME(0x20);
    u32 p = EF_CUR;
    u16 life = EF_LIFE(p);
    if ((s16)life >= 2) {
        EF_LIFE(p) = 1;
        EF_FRAME(p) -= 1;
        GCALL1(F_EFFECT_ANIM, p);
        EF_LIFE(EF_CUR) = (u16)(life - 1);
    } else {
        GCALL1(F_EFFECT_ANIM, p);
    }
    if ((sdk_rand() >> 5) % 19 == 0) EF_LIFE(EF_CUR) += 1;
    EF_FLAGS(EF_CUR) |= 4;
    s32 r = sdk_rand();
    p = EF_CUR;
    u32 sway = (u32)EF_SWAY(p) - 4 + (u32)(r % 8);
    s32 w = (s32)EF_SIZE_W(p) * GV(s16, p + 0x2E);
    s32 h = (s32)EF_SIZE_H(p) * (s16)EF_VY(p);
    EF_SWAY(p) = (u16)sway;
    EF_ANGLE(p) += (u16)sway;
    u32 baseH = EF_SIZE_H(p);
    EF_W(p) = (u16)(w >> 7);
    EF_H(p) = (u16)(h >> 7);
    EF_Y(p) = (u16)(EF_Y0(p) + baseH * 10 - (u32)EF_H(p) * 10);
}

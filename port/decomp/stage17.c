/* Stage program 17 (STAGPROG overlay 17: stage 2): its hooks, the room
 * table, the room entry, the music check and the per-frame room hook.
 *
 * Most rooms animate their lights by palette: a row of a CLUT in VRAM is
 * replaced every frame or few by one of the rows below it (F_CLUT_ANIM),
 * flickering or cycling, faster or brighter once an event flag says the
 * power is on. Some rooms also set event flags (and show their message)
 * when the player crosses a line or an event is done, and the last room
 * plays a timed sequence of sounds and flashes after its script starts.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "poll.h"

void n_stage17_RoomFrame(void);
void n_stage17_InitHooks(void);
void n_stage17_RoomTable(void);
void n_stage17_RoomEnter(void);
void n_stage17_MusicCheck(void);
void n_stage17_Room9Update(void);

#define g_lightIdx      GV(u8, 0x800F632C)   /* s8: animation frame */
#define g_lightIdx2     GV(u8, 0x800F632D)   /* s8: a second one */
#define g_lightTimer    GV(u8, 0x800F632E)   /* s8: frames to the next step; room 16: sequence state */
#define g_lightTimer2   GV(u16, 0x800F6330)  /* s16 */
#define g_room7Done     GV(s8, 0x800F6332)
#define g_messageShown  GV(s32, 0x800F63FC)  /* room 9 */
#define D_800A901A      GV(u8, 0x800A901A)
#define D_800A901B      GV(u8, 0x800A901B)
#define F_ROOM7_EVENT   0x800F53C4u          /* ovl17, not decompiled */
#define F_ROOM9_UPDATE  0x800F4488u          /* stage17_Room9Update */
#define F_EVENT_8D8F4   0x8008D8F4u
#define LIGHT_TABLE     0x800F61A8u          /* room 14: (frames, row) pairs */
#define ROOM16_SCRIPT   0x800F6194u

static s32 idx(void) { return (s8)g_lightIdx; }
static s32 idx2(void) { return (s8)g_lightIdx2; }

/* Count the timer down; when it runs out, restart it at `reload` and
 * toggle the frame between 0 and 1. */
static void flicker(u8 reload) {
    g_lightTimer = (u8)(g_lightTimer - 1);
    if ((s8)g_lightTimer > 0) return;
    g_lightTimer = reload;
    g_lightIdx = idx() == 0;
}

/* The frame + 1, wrapping from `end` back to 1. */
static void cycle(s32 end) {
    g_lightIdx = (u8)(g_lightIdx + 1);
    if (idx() >= end) g_lightIdx = 1;
}

static void set_lights(u8 a, u8 b) {
    GV(u8, LIGHTS) = a;
    GV(u8, LIGHTS + 8) = b;
}

/* Room 16, after the script has started: what each frame of the sequence
 * (counted by g_lightTimer2 from 0x42) does: 1 sound 4, 2 a white flash,
 * 3 sound 3, 4 sound 5. */
static const u8 room16_seq[0x22] = {
    1, 2, 0, 0, 0, 0, 0, 2, 0, 2, 3, 0, 3, 1, 0, 2, 0,
    3, 3, 3, 3, 0, 3, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 4,
};

/* 800F38B0: every frame, by room (2-16). Returns 0. */
void n_stage17_RoomFrame(void) {
    FRAME(0x18);
    switch (g_room) {
    case 2:
        flag_test(EVENT_FLAGS, 0x6A);
        break;
    case 3:
        if (player_line_side(0x800F61D4u, 0x800F61E4u) >= 0) break;
        if (flag_test(EVENT_FLAGS, 0x91)) break;
        flag_set(EVENT_FLAGS, 0x91);
        GCALL2(F_MESSAGE, 0, 2);
        break;
    case 6:
        flicker(2);
        if (flag_test(EVENT_FLAGS, 0x6A) && flag_test(EVENT_FLAGS, 0x68)) {
            set_lights(9, 9);
            clut_anim(0x240, 0x1F0, s16v(idx() + 3));
        } else {
            clut_anim(0x240, 0x1F0, s16v(idx() + 1));
        }
        clut_anim(0x240, 0x1F5, s16v(idx() + (flag_test(EVENT_FLAGS, 0x69) ? 3 : 1)));
        break;
    case 7:
        if (flag_test(EVENT_FLAGS, 0x6A)) {
            clut_anim(0x230, 0x1E0, idx());
            cycle(3);
            if (g_room7Done == 0) GCALL0(F_ROOM7_EVENT);
            if (g_eventBusy == 0) D_800A901B = 1;
        }
        if (flag_test(EVENT_FLAGS, 0xA6)) {
            D_800A901A = 0;
            set_lights(0x17, 0x32);
        }
        break;
    case 8:
        cycle(3);
        clut_anim(0x240, 0x1F0, idx());
        clut_anim(0x240, 0x1F3, idx());
        clut_anim(0x240, 0x1F6, idx());
        break;
    case 9: {
        u32 on = idx() == 0;
        g_lightIdx = (u8)on;
        clut_anim(0x1E0, 0x1E0, (s32)on + 1);
        GCALL0(F_ROOM9_UPDATE);
        if (g_messageShown != 0) break;
        if (!flag_test(FLAGS_2FA0, 0x40)) break;
        g_messageShown = 1;
        GCALL2(F_MESSAGE, 0, 0);
        break;
    }
    case 10:
        flicker(2);
        clut_anim(0x2C0, 0xCD, s16v(idx() + 1));
        if (flag_test(EVENT_FLAGS, 0x71)) {
            if (g_eventBusy == 0) {
                D_800A901B = 1;
                set_lights(8, 8);
            }
            clut_anim(0x2C0, 0xC8, s16v(idx() + 3));
        } else {
            clut_anim(0x2C0, 0xC8, s16v(idx() + 1));
        }
        break;
    case 11:
        g_lightTimer = (u8)(g_lightTimer - 1);
        if ((s8)g_lightTimer <= 0) {
            g_lightTimer = 7;
            cycle(13);
            /* 1..7 up, then 8..12 back down (6..2) */
            u8 f = g_lightIdx;
            s32 i = (s8)f;
            if (i >= 8) f = (u8)(7 - i % 7);
            clut_anim(0x240, 0x1F0, f);
            clut_anim(0x240, 0x1F8, f);
        }
        if (g_eventMode != 1) break;
        if (!flag_test(ROOM_FLAGS, 0x33)) break;
        if (flag_test(EVENT_FLAGS, 0x98)) break;
        flag_set(EVENT_FLAGS, 0x98);
        GCALL2(F_MESSAGE, 0, 4);
        break;
    case 12:
        if (g_eventMode != 1) break;
        if (!flag_test(ROOM_FLAGS, 0xF5)) break;
        if (flag_test(EVENT_FLAGS, 0xAF)) break;
        GCALL2(F_EVENT_8D8F4, 3, 0);
        flag_set(EVENT_FLAGS, 0xAF);
        GCALL2(F_MESSAGE, 0, 7);
        break;
    case 13:
        if (flag_test(EVENT_FLAGS, 0x6E)) set_lights(8, 8);
        if (!flag_test(FLAGS_2FA0, 0x3C)) break;
        if (player_line_side(0x800F6284u, 0x800F6274u) < 0) break;
        if (flag_test(EVENT_FLAGS, 0x86)) {
            if (!flag_test(EVENT_FLAGS, 0x8E)) {
                if (flag_test(EVENT_FLAGS, 0xA9)) break;
                flag_set(EVENT_FLAGS, 0xA9);
                GCALL2(F_MESSAGE, 0, 6);
            } else {
                if (flag_test(EVENT_FLAGS, 0xAA)) break;
                flag_set(EVENT_FLAGS, 0xAA);
                GCALL2(F_MESSAGE, 0, 0xA);
            }
        } else {
            if (flag_test(EVENT_FLAGS, 0xA8)) break;
            flag_set(EVENT_FLAGS, 0xA8);
            GCALL2(F_MESSAGE, 0, 2);
        }
        break;
    case 14:
        if (flag_test(EVENT_FLAGS, 0x70)) {
            g_lightTimer = (u8)(g_lightTimer - 1);
            if ((s8)g_lightTimer <= 0)
                stage_ClutTableStep(0x800F632Cu, 0x800F632Eu, LIGHT_TABLE, 0x350, 0xF7);
        }
        if (flag_test(FLAGS_2FA0, 0x3C)) flag_set(EVENT_FLAGS, 0xAB);
        break;
    case 15:
        g_lightTimer = (u8)(g_lightTimer - 1);
        if ((s8)g_lightTimer <= 0) {
            g_lightTimer = 2;
            cycle(3);
            clut_anim(0x1C0, 0x1E0, idx());
        }
        if (flag_test(EVENT_FLAGS, 0x70)) {
            g_lightTimer2 = (u16)(g_lightTimer2 - 1);
            if ((s16)g_lightTimer2 > 0) break;
            g_lightTimer2 = 8;
            g_lightIdx2 = (u8)(g_lightIdx2 + 1);
            if (idx2() >= 9) g_lightIdx2 = 1;
            clut_anim(0x2F0, 0x40, idx2());
        } else {
            clut_anim(0x1B0, 0x1E0, idx());
            g_lightTimer2 = (u16)(g_lightTimer2 - 1);
            if ((s16)g_lightTimer2 > 0) break;
            g_lightTimer2 = 2;
            g_lightIdx2 = (u8)(g_lightIdx2 + 1);
            if (idx2() >= 4) g_lightIdx2 = 1;
            clut_anim(0x2F0, 0x50, idx2());
        }
        break;
    case 16:
        cycle(5);
        clut_anim(0x230, 0x1E0, s16v((s8)(idx() / 3) + 1));
        if (!flag_test(EVENT_FLAGS, 0x72)) {
            s8 state = (s8)g_lightTimer;
            if (state == 0) {
                GCALL2(F_EVENT_SCRIPT, 0, ROOM16_SCRIPT);
                g_lightTimer = (u8)(g_lightTimer + 1);
            } else if (state == 1) {
                u16 t = g_lightTimer2;
                g_lightTimer2 = (u16)(t + 1);
                u32 k = (u32)(s32)(s16)(t - 0x42);
                if (k < 0x22) {
                    switch (room16_seq[k]) {
                    case 1: sound_at(6, 4); break;
                    case 2: screen_flash(); break;
                    case 3: sound_at(6, 3); break;
                    case 4: sound_at(6, 5); break;
                    }
                }
            }
        }
        if ((s8)g_lightTimer >= 100) g_lightTimer = 100;
        break;
    }
    V0 = 0;
}

/* 800F2D80: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage17_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F6300u;
    GV(u32, 0x800BBB5C) = 0x800F62E4u;
}

/* 800F2DA4: the room table and this room's entry (enemy layout list and
 * its length); 0x800B3D14 by room (rooms 0-3, 4-9, the others). Returns
 * 0. */
void n_stage17_RoomTable(void) {
    u32 table = 0x800F5F20u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    u32 v;
    if (idx >= 0 && idx < 4) v = 0x800F6184u & 0x7FFFFFFFu;
    else if (idx >= 0 && idx < 10) v = 0x800F6000u;
    else v = 0x800F618Cu & 0x7FFFFFFFu;
    GV(u32, 0x800B3D14) = v;
    V0 = 0;
}

/* A VRAM patch: the rect (x, y, w, h) on the stack at r copied to dx, dy. */
static void patch(u32 r, u16 x, u16 y, u16 w, u16 h, u32 dx, u32 dy) {
    stage_Rect(r, x, y, w, h);
    GCALL3(F_MOVE_IMAGE, r, dx, dy);
    GCALL1(F_DRAW_SYNC, 0);
}

#define ROOM_MODEL      0x800A8FF0u
#define ENEMY_REC(i)    (GV(u32, 0x800AB510) + (u32)(i) * 0x8C4)
#define F_MODEL_RESET   0x800925C4u   /* (model) */
#define F_SPAWN_SPARK   0x800F4CDCu   /* (x, y, z, ?, on the stack: two more); ovl17 */

/* 800F2E40: entering a room: the music check, then by room (4 to 16)
 * what the events so far have changed: broken parts, VRAM patches and
 * palette rows, the lights, messages, effects. Returns 0. */
void n_stage17_RoomEnter(void) {
    FRAME(0x70);
    n_stage17_MusicCheck();
    switch (g_room) {
    case 4:
        if (flag_test(EVENT_FLAGS, 0x67)) {
            stage_PartsSet(0x800A9308u, 0, 0x21, 0x20, 0x10, 0x800F2F40u);
            static const u16 xs[8] = { 0x220, 0x1C0, 0x1D0, 0x1F0, 0x210, 0x230, 0x200, 0x1E0 };
            for (int i = 0; i < 8; i++) clut_anim(xs[i], 0x1E0, 1);
        } else {
            GV(u8, ROOM_MODEL + 0x2B) |= 4;
        }
        break;
    case 5:
        if (!flag_test(EVENT_FLAGS, 0x6A)) break;
        patch(sp + 0x18, 0x36E, 0x80, 0x12, 0x80, 0x38E, 0x80);
        patch(sp + 0x20, 0x150, 0x1E1, 0x10, 1, 0x190, 0x1E0);
        clut_anim(0x230, 0x1E0, 2);
        GCALL1(F_MODEL_RESET, ROOM_MODEL);
        GS(u32, sp + 0x10) = 0x200; GS(u32, sp + 0x14) = 0x3C;
        GCALL4(F_SPAWN_SPARK, (u32)-0x898, (u32)-0x1F4, 0xED8, 0x7F6);
        GS(u32, sp + 0x10) = 0x180; GS(u32, sp + 0x14) = 0x64;
        GCALL4(F_SPAWN_SPARK, (u32)-0x9C4, (u32)-0x1F4, 0x1068, 0x936);
        GS(u32, sp + 0x10) = 0x600; GS(u32, sp + 0x14) = 0x28;
        GCALL4(F_SPAWN_SPARK, (u32)-0xED8, (u32)-0x64, 0x1388, 0x7A6);
        sound_at(6, 2);
        break;
    case 6:
        g_lightIdx = 0;
        g_lightTimer = 0;
        if (flag_test(EVENT_FLAGS, 0x69)) clut_anim(0x140, 0x1E0, 2);
        if (flag_test(EVENT_FLAGS, 0x68)) {
            stage_PartsSet(ROOM_MODEL, 0, 0x2C, 0x2B, 0x10, 0x800F31F0u);
            set_lights(9, 9);
        }
        GV(u32, 0x800F63F8) = 0;
        GV(u32, 0x800F63F4) = 0;
        break;
    case 7:
        g_lightIdx = 1;
        g_room7Done = 0;
        if (!flag_test(EVENT_FLAGS, 0x6A)) break;
        patch(sp + 0x28, 0x2D4, 0x40, 0x14, 0x40, 0x2DC, 0xC0);
        patch(sp + 0x30, 0x150, 0x1E0, 0x10, 1, 0x210, 0x1E2);
        patch(sp + 0x38, 0x2CE, 0x80, 0x14, 0x40, 0x2EC, 0);
        patch(sp + 0x40, 0x140, 0x1E2, 0x10, 1, 0x1B0, 0x1E1);
        GCALL0(F_ROOM7_EVENT);
        D_800A901B = 1;
        break;
    case 8:
        g_lightTimer = 0;
        g_lightIdx = 0;
        if (flag_test(FLAGS_2FA0, 0x40)) {
            GCALL0(0x800F4C58u);
            u32 e = ENEMY_REC(0);
            if (GV(s32, 0x800AF530) <= 0) break;
            for (s32 i = 0;;) {
                if (GV(u8, e + 0x315) == 0x5F) GV(u8, e + 0x29) = 0;
                i++;
                e += 0x8C4;
                if (!(i < GV(s32, 0x800AF530))) break;
                LOOP_POLL(0x800F339Cu);
            }
        } else {
            u32 base = GV(u32, 0x800AB510);
            s32 i = (s32)GCALL1(0x800892D8u, 0x30);
            if (i >= 0) GV(u8, base + (u32)i * 0x8C4 + 0x29) = 0;
            i = (s32)GCALL1(0x800892D8u, 0x31);
            if (i >= 0) GV(u8, base + (u32)i * 0x8C4 + 0x29) = 0;
        }
        break;
    case 9:
        g_lightIdx = 0;
        g_lightTimer = 0;
        GCALL0(0x800F42F0u);
        g_messageShown = 0;
        if (flag_test(FLAGS_2FA0, 0x40)) g_messageShown = 1;
        break;
    case 10:
        g_lightIdx = 0;
        g_lightTimer = 0;
        if (!flag_test(EVENT_FLAGS, 0x71)) break;
        D_800A901B = 1;
        clut_anim(0x2C0, 0xC8, 3);
        set_lights(8, 8);
        break;
    case 11:
        g_lightTimer = 0;
        g_lightIdx = 0;
        GCALL2(F_MESSAGE, 0, 1);
        break;
    case 12:
        if (!flag_test(EVENT_FLAGS, 0xA2)) GV(u32, 0x800A8954) = 1;
        GV(u32, 0x800A8610) = 1;
        GCALL2(F_MESSAGE, 0, 1);
        GCALL2(0x8008D8ACu, 3, 0);
        break;
    case 13:
        g_lightTimer = 0;
        g_lightIdx = 0;
        if (!flag_test(EVENT_FLAGS, 0x70)) {
            if (flag_test(EVENT_FLAGS, 0x6F)) clut_anim(0x1B0, 0x1E0, 2);
            if (flag_test(EVENT_FLAGS, 0x6E)) {
                D_800A901B = 1;
                set_lights(8, 8);
            }
        }
        if (!flag_test(EVENT_FLAGS, 0xB1)) GV(u32, 0x800A8954) = 1;
        GV(u32, 0x800A8610) = 1;
        GCALL2(F_MESSAGE, 0, 0xF);
        if (flag_test(FLAGS_2FA0, 0x3C)) {
            GCALL2(F_LOAD_SOUNDS, 0xD, SOUND_BUFFER);
            GCALL2(F_LOAD_SOUNDS, 0xE, SOUND_BUFFER);
        }
        break;
    case 14:
        GCALL1(F_MODEL_RESET, ROOM_MODEL);
        break;
    case 15:
        g_lightTimer = 0;
        g_lightIdx = 0;
        g_lightTimer2 = 0;
        g_lightIdx2 = 0;
        if (flag_test(FLAGS_2FA0, 0x3C) && !flag_test(EVENT_FLAGS, 0x70)) GCALL2(F_MESSAGE, 0, 1);
        if (flag_test(EVENT_FLAGS, 0x6F)) {
            patch(sp + 0x48, 0x360, 0x90, 0x1A, 0x38, 0x360, 0x58);
            patch(sp + 0x50, 0x170, 0x1E0, 0x10, 1, 0x170, 0x1E1);
        }
        if (!flag_test(EVENT_FLAGS, 0xB4)) GV(u32, 0x800A8954) = 1;
        GCALL2(F_MESSAGE, 0, 5);
        break;
    case 16:
        g_lightIdx = 0;
        if (flag_test(EVENT_FLAGS, 0x72)) {
            stage_PartsSet(ROOM_MODEL, 0x800F61C8u, 0, 0, 0x20, 0x800F37E8u);
            GCALL1(0x80092D98u, 2);
            GV(u32, 0x800A8610) = 1;
        } else {
            g_lightTimer = 0;
            g_lightTimer2 = 0;
            GV(u32, 0x800BBB60) = 1;
        }
        GCALL0(0x800F57F4u);
        break;
    }
    V0 = 0;
}

/* 800F384C: the music check (stage_MusicCheck). */
void n_stage17_MusicCheck(void) { stage_MusicCheck(0x800F384Cu); }

/* 800F4488: room 9: once flag 0x40 (bank before) is set and until event
 * flag 0x6C, the player past two lines: the model reset, light 8 to 9,
 * and the room's script started (event flag 0x6C once it has). */
void n_stage17_Room9Update(void) {
    FRAME(0x20);
    if (!flag_test(FLAGS_2FA0, 0x40)) return;
    if (flag_test(EVENT_FLAGS, 0x6C)) return;
    if (player_line_side(0x800F6294u, 0x800F62A4u) < 0) return;
    if (player_line_side(0x800F62B4u, 0x800F62C4u) < 0) return;
    GCALL1(F_MODEL_RESET, ROOM_MODEL);
    GV(u8, 0x800B60D8) = 9;
    if (GCALL2(F_EVENT_SCRIPT, 1, 0x800F62D4u) == 0) return;
    flag_set(EVENT_FLAGS, 0x6C);
}

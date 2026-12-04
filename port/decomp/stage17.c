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
void n_stage17_Room9Start(void);
void n_stage17_OpBreakIn(void);
void n_stage17_OpLiftDown(void);
void n_stage17_OpLiftUp(void);
void n_stage17_OpLiftAnim(void);
void n_stage17_OpHoldEnemy(void);
void n_stage17_SteamEmit(void);
void n_stage17_SteamMove(void);
void n_stage17_DripMove(void);
void n_stage17_DripEmit(void);
void n_stage17_DripSetup(void);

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
        n_stage17_Room9Start();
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
        n_stage17_DripSetup();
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

/* ---- room 9 and the lift (script ops: thread +0 pc, +4 step, +0xA a
 * counter; 1 while running, 0 with the pc past them when done) ---- */
#define g_scriptThreads GV(s32, 0x800BBB58)
#define g_playerFree    GV(u32, 0x800A8610)
#define ENEMY_COUNT_    GV(s32, 0x800AF530)
#define g_heldEnemy     GV(u32, 0x800AB51C)
#define g_heldSave      GV(u32, 0x800F6400)
#define F_SOUND_CUE2    0x800805F4u          /* (a, b, vol l, vol r) */
#define F_HUM_SOUND     0x80080670u          /* (sound, bank, l, r, 5th on the stack) */
#define g_effectCur     GV(u32, 0x800C39A8)
#define EFFECTS         0x800C09D8u          /* 0x44-byte records */
#define EFFECT_SIZE     0x44
#define F_EFFECT_ALLOC  0x80092E3Cu
#define F_EFFECT_MOVE   0x8009414Cu
#define F_RANDOM_BYTE   0x80011570u
#define F_RSIN          0x80029FF8u
#define F_RCOS          0x8002A0C8u
#define F_SQRT          0x8002A3D8u

static void s17_step(u32 t) { GV(u16, t + 4) = (u16)(GV(u16, t + 4) + 1); }
static void s17_voice_off(void) {
    A0 = 0x10; A1 = 0; A2 = 0;
    GCALL3(0x800206B4u, 0x10, 0, 0);
    GCALL1(0x8001F6A4u, 0x10);
}
/* The crashes at 10, 14, 21 and 26 counts. */
static int s17_crash_count(s32 k) { return k == 10 || k == 14 || k == 21 || k == 26; }

/* 800F42F0: room 9's start: with event 0x6C the room model's parts put at
 * their last frames (0x800F62DC) and edge list 9 chosen; every enemy with
 * room id 50 laid down (state 4, its parts but the first hidden). The
 * one counter serves both loops, as in the original. */
void n_stage17_Room9Start(void) {
    FRAME(0x20);
    u32 e = GV(u32, 0x800AB510);
    s32 i = 0;
    if (flag_test(EVENT_FLAGS, 0x6C)) {
        const u32 m = ROOM_MODEL;
        const s32 n = GV(s32, m + 0x1D0);
        if (0 < n) {
            for (s32 k = 0;; ) {
                const u32 a = m + 0x1D4 + (u32)k * 4;
                GV(u32, m + 0x274 + (u32)k * 4) = GV(u32, a) + 0x18;
                GV(u16, GV(u32, a) + 8) = 0xFFFF;
                GV(u16, GV(u32, a) + 0x16) = GV(u8, 0x800F62DC + (u32)k);
                GV(u16, GV(u32, a) + 0x14) = (u16)(GV(u8, 0x800F62DC + (u32)k) - 1);
                GV(u16, GV(u32, a) + 0xA) = 0xFFFF;
                GV(u8, GV(u32, a) + 0xC) = GV(u8, GV(u32, a) + 0x1A);
                GV(u8, GV(u32, a) + 0xD) = 0x10;
                k++;
                if (!(k < n)) break;
                LOOP_POLL(0x800F43C4u);
            }
        }
        GV(u8, 0x800B60D8) = 9;
    }
    i = 0;
    if (ENEMY_COUNT_ <= 0) return;
    for (;; ) {
        const int match = GV(s16, e + 0x850) == 0x32;
        i++;
        if (match) {
            const u32 m8 = GV(u32, e + 0x8BC);
            GV(u16, e + 0x316) = 4;
            GV(u16, e + 0x1C4) = 0;
            GV(u16, e + 0x1C6) = 0;
            GV(u16, e + 0x1C8) = 0;
            GV(u16, m8 + 0xD4) = 1;
            i = 1;
            if (i < (s32)GV(u8, e + 0x28)) {
                for (;; ) {
                    GV(u8, e + (u32)i) = 0;
                    i++;
                    if (!(i < (s32)GV(u8, e + 0x28))) break;
                    LOOP_POLL(0x800F444Cu);
                }
            }
            GV(u8, e + 0x29) = 0;
            i++;
        }
        if (!(i < ENEMY_COUNT_)) break;
        e += 0x8C4;
        LOOP_POLL(0x800F446Cu);
    }
}

/* 800F4558 (thread): an enemy breaks in: when the room model at
 * 0x800A89C0's +0x80C animation reaches 0x800F62E0's frame the first
 * enemy is shown; then action 0x13, active, done. Each frame counts on,
 * with a crash (a flash too, the first time round) at 10, 14, 21, 26. */
void n_stage17_OpBreakIn(void) {
    FRAME(0x20);
    const u32 t = A0;
    const u32 first = GV(u32, 0x800AB510);
    switch (GV(s16, t + 4)) {
    case 0:
        s17_step(t);
        GV(u16, t + 0xA) = 0;
        /* fall through */
    case 1: {
        if ((u32)GV(u16, GV(u32, 0x800A89C0 + 0x80C) + 0x14) == GV(u32, 0x800F62E0)) {
            GV(u8, first + 0x29) = 1;
            s17_step(t);
        }
        const u16 k = (u16)(GV(u16, t + 0xA) + 1);
        GV(u16, t + 0xA) = k;
        if (s17_crash_count((s16)k)) {
            GCALL4(F_PAD_RUMBLE, 0xFF, 0xFF, 0x16, 9);
            GCALL4(F_SOUND_CUE2, 6, 3, 0x7F, 0x7F);
        }
        V0 = 1;
        return;
    }
    case 2: {
        GCALL3(0x800802C8u, first, 0x13, (u32)(s32)GV(s16, first + 0x85E));
        GV(u16, first + 0x316) = 1;
        GV(u32, t) += 4;
        const u16 k = (u16)(GV(u16, t + 0xA) + 1);
        GV(u16, t + 0xA) = k;
        if (s17_crash_count((s16)k)) GCALL4(F_SOUND_CUE2, 6, 3, 0x7F, 0x7F);
        V0 = 0;
        return;
    }
    }
    V0 = 1;
}

/* 800F4714 (thread): the lift (ROOM_MODEL) comes down: put up at 2000
 * and shown; a fixed camera and the motor's hum; down at 50 a frame to
 * 200, slowing by 10 (at least 10) to -20, then back up at 4 to 0: the
 * hum stops. Until done its +0x180 is cleared each frame. */
void n_stage17_OpLiftDown(void) {
    FRAME(0x28);
    const u32 t = A0, m = ROOM_MODEL;
    const u32 step = (u32)(s32)GV(s16, t + 4);
    if (step < 6) {
        LOOP_POLL(0x800F4754u);
        switch (step) {
        case 0:
            GV(u8, m + 0x2A) = 0;
            GV(s32, m + 0x19C) = 0x7D0;
            GV(u8, m + 0x2B) &= 0xFB;
            s17_step(t);
            break;
        case 1: {
            const u32 c = 0x800BB790u;
            GV(s32, c + 0x18) = 0x10CC;
            GV(s32, c + 0x1C) = -0x640;
            GV(s32, c + 0x20) = 0x960;
            GV(u16, c + 0x44) = 0;
            GV(u16, c + 0x46) = 0xA10;
            GV(u16, c + 0x48) = 0;
            GV(u16, t + 0xA) = 0x32;
            GS(u32, sp + 0x10) = 0x10;
            GCALL4(F_HUM_SOUND, 6, 4, 0x7F, 0x7F);
            s17_step(t);
            break;
        }
        case 2:
            GV(s32, m + 0x19C) -= GV(s16, t + 0xA);
            if (GV(s32, m + 0x19C) < 201) s17_step(t);
            break;
        case 3: {
            const u16 v = (u16)(GV(u16, t + 0xA) - 10);
            GV(u16, t + 0xA) = v;
            if ((s16)v < 11) GV(u16, t + 0xA) = 10;
            GV(s32, m + 0x19C) -= GV(s16, t + 0xA);
            if (GV(s32, m + 0x19C) < -19) {
                GV(s32, m + 0x19C) = -20;
                GV(u16, t + 0xA) = 4;
                s17_step(t);
            }
            break;
        }
        case 4:
            GV(s32, m + 0x19C) += GV(s16, t + 0xA);
            if (GV(s32, m + 0x19C) >= 0) {
                GV(s32, m + 0x19C) = 0;
                GV(u8, m + 0x2A) = 2;
                s17_voice_off();
                s17_step(t);
            }
            break;
        case 5:
            GV(u32, t) += 4;
            V0 = 0;
            return;
        }
    }
    GV(u32, m + 0x180) = 0;
    V0 = 1;
}

/* 800F48D8 (thread): the lift goes up: its animation started with the
 * motor and a rumble; the counter runs (several steps a frame) with the
 * rumble changing at 6 and 231 and on at 241; then a last rumble, the
 * model shown, the hum stopped, done. */
void n_stage17_OpLiftUp(void) {
    FRAME(0x28);
    const u32 t = A0;
    const u32 step = (u32)(s32)GV(s16, t + 4);
    if (!(step < 5)) { V0 = 1; return; }
    LOOP_POLL(0x800F4918u);
    switch (step) {
    case 0:
        GV(u8, 0x800A8D02) = 2;
        GCALL1(F_MODEL_RESET, ROOM_MODEL);
        GS(u32, sp + 0x10) = 0x10;
        GCALL4(F_HUM_SOUND, 6, 3, 0x7F, 0x7F);
        g_lightTimer2 = 0;
        s17_step(t);
        GCALL4(F_PAD_RUMBLE, 0xFF, 0, 5, 0);
        V0 = 1;
        return;
    case 1:
        g_lightTimer2 = (u16)(g_lightTimer2 + 1);
        if (!((s16)g_lightTimer2 < 6)) {
            s17_step(t);
            GCALL4(F_PAD_RUMBLE, 0, 0x90, 0, 0xFFFF);
        }
        /* fall through */
    case 2:
        g_lightTimer2 = (u16)(g_lightTimer2 + 1);
        if (!((s16)g_lightTimer2 < 231)) {
            s17_step(t);
            GCALL4(F_PAD_RUMBLE, 0, 0x90, 0, 0);
        }
        /* fall through */
    case 3:
        g_lightTimer2 = (u16)(g_lightTimer2 + 1);
        if (!((s16)g_lightTimer2 < 241)) s17_step(t);
        V0 = 1;
        return;
    case 4:
        GCALL4(F_PAD_RUMBLE, 0xFF, 0, 5, 0);
        GV(u8, ROOM_MODEL + 0x2B) = 1;
        GV(u8, 0x800A8D02) = 0;
        GV(u32, t) += 4;
        s17_voice_off();
        V0 = 0;
        return;
    }
}

/* 800F4AB0 (thread): the room model's animation with the player held; 30
 * frames on a flash; at its frame 75 the player free again, 0x80092D98
 * (2), done. */
void n_stage17_OpLiftAnim(void) {
    FRAME(0x18);
    const u32 t = A0;
    switch (GV(s16, t + 4)) {
    case 0:
        g_playerFree = 0;
        GCALL1(F_MODEL_RESET, ROOM_MODEL);
        g_lightIdx2 = 0;
        s17_step(t);
        V0 = 1;
        return;
    case 1:
        g_lightIdx2 = (u8)(g_lightIdx2 + 1);
        if (!((s8)g_lightIdx2 < 31)) {
            GCALL4(F_PAD_RUMBLE, 0xFF, 0xFF, 0x16, 9);
            s17_step(t);
        }
        /* fall through */
    case 2:
        if (GV(u16, GV(u32, ROOM_MODEL + 0x1D4) + 0x16) >= 0x4B) s17_step(t);
        V0 = 1;
        return;
    case 3:
        g_playerFree = 1;
        GCALL1(0x80092D98u, 2);
        GV(u32, t) += 4;
        V0 = 0;
        return;
    }
    V0 = 1;
}

/* 800F4BE4 (thread): script op (+2: 5 or 6): put the held enemy aside
 * (5) or back (6); on to the next op. */
void n_stage17_OpHoldEnemy(void) {
    const u32 t = A0;
    const s16 k = GV(s16, GV(u32, t) + 2);
    if (k == 5) {
        const u32 v = g_heldEnemy;
        g_heldEnemy = 0;
        g_heldSave = v;
    } else if (k == 6) {
        g_heldEnemy = g_heldSave;
    } else {
        V0 = 6;
        return;
    }
    GV(u32, t) += 4;
    V0 = 0;
}

/* 800F4E34: room 7's steam vent (an effect): when its burst starts, the
 * room's hiss (0x800F630C) by its distance from the camera unless another
 * vent is already bursting (then it waits 4 more frames); between bursts
 * a random wait (90-149, the burst 20-49 of it); while bursting a puff
 * (stage17_SteamMove) every 3 frames. */
void n_stage17_SteamEmit(void) {
    FRAME(0x20);
    {
        const u32 p = g_effectCur;
        if (GV(s16, p + 0x26) == GV(s16, p + 0x28)) {
            const u8 snd = GV(u8, 0x800F630C + (u32)GV(s32, 0x800B3F08));
            if (snd != 0xFF) {
                u32 r = EFFECTS + 0x20;
                for (s32 k = 0;; ) {
                    if (GV(u32, r + 0x1C) == 0x800F4E34u && GV(s16, r) != 0) {
                        u32 q = g_effectCur;
                        GV(u16, q + 0x26) = (u16)(GV(u16, q + 0x26) + 4);
                        LOOP_POLL(0x800F51E8u);
                        goto burst;
                    }
                    k++;
                    r += 0x44;
                    if (!(k < 180)) break;
                    LOOP_POLL(0x800F4EC0u);
                }
                const u32 q = g_effectCur;
                const u32 cam = 0x800A8618u;
                const s32 dx = (s32)GV(s16, q + 0x10) * 4 - GV(s32, cam + 0x38);
                const s32 dz = (s32)GV(s16, q + 0x18) * 16 - GV(s32, cam + 0x40);
                const s32 d = (s32)GCALL1(F_SQRT, (u32)dx * (u32)dx + (u32)dz * (u32)dz);
                const s32 vol = 0x80 - (d >> 7);
                if (vol > 0)
                    GCALL4(F_SOUND_CUE2, 6, GV(u8, 0x800F630C + (u32)GV(s32, 0x800B3F08)), (u32)vol, (u32)vol);
            }
        }
    }
    {
        const u32 p = g_effectCur;
        const u16 w = (u16)(GV(u16, p + 0x26) - 1);
        GV(u16, p + 0x26) = w;
        if ((s16)w <= 0) {
            s32 r = (s32)GCALL0(F_RANDOM_BYTE);
            GV(u16, g_effectCur + 0x28) = (u16)(r % 30 + 0x14);
            r = (s32)GCALL0(F_RANDOM_BYTE);
            const u32 q = g_effectCur;
            GV(u16, q + 0x26) = (u16)(GV(u16, q + 0x28) + (u32)(r % 60 + 0x5A));
        }
    }
burst: {
        const u32 p = g_effectCur;
        if (!(GV(s16, p + 0x26) < GV(s16, p + 0x28))) { GV(u16, p + 0x20) = 0; return; }
        GV(u16, p + 0x20) = 1;
        const u16 c = (u16)(GV(u16, p + 0x22) - 1);
        GV(u16, p + 0x22) = c;
        if ((s16)c > 0) return;
        GV(u16, p + 0x22) = 3;
        const s32 idx = (s16)GCALL0(F_EFFECT_ALLOC);
        if (idx == -1) return;
        const u32 q = EFFECTS + (u32)idx * EFFECT_SIZE;
        const u32 src = g_effectCur;
        g_effectCur = q;
        GV(u16, q + 0x1C) |= 0x41C;
        GCALL2(0x800945B4u, q, 0x800A6FACu);
        u32 c2 = g_effectCur;
        GV(u16, c2 + 0x10) = GV(u16, src + 0x10);
        GV(u16, c2 + 0x12) = GV(u16, src + 0x12);
        GV(u16, c2 + 0x34) = 0x30;
        GV(u16, c2 + 0x18) = GV(u16, src + 0x18);
        s32 r = (s32)GCALL0(F_RANDOM_BYTE);
        GV(u16, g_effectCur + 0x2E) = (u16)(GV(u16, src + 0x2C) + (u32)(r % 7));
        r = (s32)GCALL0(F_RANDOM_BYTE);
        GV(u16, g_effectCur + 0x32) = (u16)((GV(u16, src + 0x24) + (u32)((r >> 3) % 208) - 0x68) & 0xFFF);
        r = (s32)GCALL0(F_RANDOM_BYTE);
        GV(u16, g_effectCur + 0x30) = (u16)(r % 20 + 0x1E);
        r = (s32)GCALL0(F_RANDOM_BYTE);
        c2 = g_effectCur;
        GV(u16, c2 + 0x2C) = (u16)((GV(u16, src + 0x2A) + (u32)(r % 32) - 0x10) & 0xFFF);
        GCALL3(0x800947D4u, 0x800A7BE0u, (u32)r, c2);
        const u32 last = g_effectCur;
        g_effectCur = src;
        GV(u32, last + 0x3C) = 0x800F5208u;
    }
}

static s32 s17_mul(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }

/* 800F5208: a puff of steam: the common step; unless done, carried along
 * its heading (+0x32) by its speed (+0x2E, slowing by 4 a frame) times
 * the cosine of its climb (+0x2C), rising by the sine, then falling
 * (+0x30) and growing (+0x34 by 10). */
void n_stage17_SteamMove(void) {
    FRAME(0x20);
    GCALL0(F_EFFECT_MOVE);
    u32 p = g_effectCur;
    if (GV(u16, p + 0x1C) & 1) return;
    if (GV(s16, p + 0x2E) > 0) {
        const s32 c = (s32)GCALL1(F_RCOS, (u32)(s32)GV(s16, p + 0x2C));
        p = g_effectCur;
        const s32 m = s17_mul(c, GV(s16, p + 0x2E)) >> 12;
        if (m != 0) {
            const s32 x0 = (s32)GV(s16, p + 0x10) - (s32)GV(s16, p + 0x26);
            const s32 sn = (s32)GCALL1(F_RSIN, (u32)(s32)GV(s16, p + 0x32));
            p = g_effectCur;
            const s32 dx = (s17_mul(sn, m) >> 12) / 4;
            const u16 nx = (u16)(GV(u16, p + 0x26) + (u32)dx);
            GV(u16, p + 0x26) = nx;
            GV(u16, p + 0x10) = (u16)(nx + (u32)x0);
            const s32 z0 = (s32)GV(s16, p + 0x18) - (s32)GV(s16, p + 0x2A);
            const s32 cs = (s32)GCALL1(F_RCOS, (u32)(s32)GV(s16, p + 0x32));
            p = g_effectCur;
            const s32 dz = (s17_mul(cs, m) >> 12) / 16;
            const u16 nz = (u16)(GV(u16, p + 0x2A) + (u32)dz);
            GV(u16, p + 0x2A) = nz;
            GV(u16, p + 0x18) = (u16)(nz + (u32)z0);
        }
        p = g_effectCur;
        const s32 y0 = (s32)GV(s16, p + 0x12) - (s32)GV(s16, p + 0x28);
        const s32 sn = (s32)GCALL1(F_RSIN, (u32)(s32)GV(s16, p + 0x2C));
        p = g_effectCur;
        const s32 dy = s17_mul(sn, GV(s16, p + 0x2E)) >> 12;
        GV(u16, p + 0x2E) = (u16)(GV(u16, p + 0x2E) - 4);
        const u16 ny = (u16)(GV(u16, p + 0x28) - (u32)dy);
        GV(u16, p + 0x28) = ny;
        GV(u16, p + 0x12) = (u16)(ny + (u32)y0);
    }
    p = g_effectCur;
    const s32 y0 = (s32)GV(s16, p + 0x12) - (s32)GV(s16, p + 0x28);
    const u16 ny = (u16)(GV(u16, p + 0x28) - GV(u16, p + 0x30));
    GV(u16, p + 0x28) = ny;
    GV(u16, p + 0x12) = (u16)(ny + (u32)y0);
    GV(u16, p + 0x34) = (u16)(GV(u16, p + 0x34) + 10);
}

/* 800F5480: a drip: the common step every 4th frame; unless done, drifting
 * sideways (+0x2E, losing an eighth a frame) and swaying up and down by
 * the sine of +0x2C (turning by +0x30), growing by 2. */
void n_stage17_DripMove(void) {
    FRAME(0x20);
    u32 p = g_effectCur;
    const u16 n = (u16)(GV(u16, p + 0x32) + 1);
    GV(u16, p + 0x32) = n;
    if (!(n & 3)) GCALL0(F_EFFECT_MOVE);
    p = g_effectCur;
    if (GV(u16, p + 0x1C) & 1) return;
    const s32 x0 = (s32)GV(s16, p + 0x10) - (s32)GV(s16, p + 0x26);
    const u16 v = (u16)(GV(u16, p + 0x2E) - (u32)(GV(s16, p + 0x2E) / 8));
    GV(u16, p + 0x2E) = v;
    const u16 a = (u16)(GV(u16, p + 0x2C) + GV(u16, p + 0x30));
    GV(u16, p + 0x2C) = a;
    const u16 nx = (u16)(GV(u16, p + 0x26) + v);
    GV(u16, p + 0x26) = nx;
    GV(u16, p + 0x10) = (u16)(nx + (u32)x0);
    const s32 y0 = (s32)GV(s16, p + 0x12) - (s32)GV(s16, p + 0x28);
    const s32 sn = (s32)GCALL1(F_RSIN, (u32)(a & 0xFFF));
    p = g_effectCur;
    const u16 ny = (u16)(GV(u16, p + 0x28) + (u32)(s17_mul(sn, 20) >> 12));
    GV(u16, p + 0x28) = ny;
    GV(u16, p + 0x12) = (u16)(ny + (u32)y0);
    GV(u16, p + 0x34) = (u16)(GV(u16, p + 0x34) + 2);
}

/* 800F5580: a drip source (an effect): with no script running it ends
 * once it has dripped; otherwise, the player free, a drip
 * (stage17_DripMove) every 8-19 frames, off its side of the room. */
void n_stage17_DripEmit(void) {
    FRAME(0x20);
    if (g_scriptThreads == 0) {
        const u32 p = g_effectCur;
        if (GV(s16, p + 0x24) != 0) GV(u16, p + 0x1C) = 1;
        return;
    }
    {
        const u32 p = g_effectCur;
        GV(u16, p + 0x24) = 1;
        if (g_playerFree == 0) return;
        const u16 c = (u16)(GV(u16, p + 0x22) - 1);
        GV(u16, p + 0x22) = c;
        if ((s16)c > 0) return;
    }
    const s32 idx = (s16)GCALL0(F_EFFECT_ALLOC);
    if (idx == -1) return;
    const u32 q = EFFECTS + (u32)idx * EFFECT_SIZE;
    const u32 src = g_effectCur;
    g_effectCur = q;
    GV(u16, q + 0x1C) |= 0x41C;
    GCALL2(0x800945B4u, q, 0x800A6FACu);
    u32 c = g_effectCur;
    GV(u16, c + 0x10) = GV(u16, src + 0x10);
    GV(u16, c + 0x12) = 0x64;
    s32 r = (s32)GCALL0(F_RANDOM_BYTE);
    GV(u16, g_effectCur + 0x18) = (u16)(GV(u16, src + 0x18) + (u32)((r % 400 - 200) / 16));
    GV(u16, g_effectCur + 0x2E) = GV(s16, src + 0x10) > 0 ? 0xFFD8 : 0x28;
    r = (s32)GCALL0(F_RANDOM_BYTE);
    c = g_effectCur;
    GV(u16, c + 0x2E) = (u16)(GV(u16, c + 0x2E) - 6 + (u32)(r % 12));
    r = (s32)GCALL0(F_RANDOM_BYTE);
    GV(u16, g_effectCur + 0x2C) = (u16)(r % 4096);
    r = (s32)GCALL0(F_RANDOM_BYTE);
    c = g_effectCur;
    GV(u16, c + 0x34) = 0xF0;
    GV(u16, c + 0x30) = (u16)(r % 48 + 0x20);
    GCALL3(0x800947D4u, 0x800A7BE0u, (u32)(r / 48), c);
    const u32 last = g_effectCur;
    g_effectCur = src;
    GV(u32, last + 0x3C) = 0x800F5480u;
    r = (s32)GCALL0(F_RANDOM_BYTE);
    GV(u16, g_effectCur + 0x22) = (u16)(r % 12 + 8);
}

/* 800F57F4: the drip sources: two (x +-550) on each of five rows (z from
 * 0x800F6320), each a stage17_DripEmit. */
void n_stage17_DripSetup(void) {
    FRAME(0x28);
    for (s32 row = 0;; ) {
        for (s32 k = 0;; ) {
            const s32 idx = (s16)GCALL0(F_EFFECT_ALLOC);
            if (idx != -1) {
                const u32 q = EFFECTS + (u32)idx * EFFECT_SIZE;
                g_effectCur = q;
                GV(u16, q + 0x1C) |= 0x400;
                GV(u16, q + 0x10) = k != 0 ? 0xFDDA : 0x226;
                GV(u16, q + 0x18) = (u16)(GV(s16, 0x800F6320 + (u32)row * 2) / 16);
                GV(u16, q + 0x22) = 2;
                GV(u32, q + 0x3C) = 0x800F5580u;
                GV(u16, q + 0x24) = 0;
                GV(u16, q + 0x34) = 0xF0;
            }
            k++;
            if (!(k < 2)) break;
            LOOP_POLL(0x800F58C4u);
        }
        row++;
        if (!(row < 5)) break;
        LOOP_POLL(0x800F58D4u);
    }
}

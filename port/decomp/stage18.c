/* Stage program 18 (STAGPROG overlay 18: stage 3): its hooks, the room
 * table, the room entry, the music check, the per-frame room hook (rooms
 * 11-16), a script op, and the frame of room 5's two props (effects that
 * fly off when shot, bounce and come to rest).
 *
 * The props' spawn (800F3AF8) and bounce sound (800F3F4C) stay translated:
 * the test scenarios don't reach them (the props come from the room's
 * save state).
 *
 * Room 11 starts an alarm when the player moves or shoots (a flash, the
 * second music track, a countdown of flashes and sounds); the music goes
 * back once four room flags are set. Room 13 runs a short scripted
 * sequence (stage18_Room13Sequence). Rooms 15 and 16 set event flags (a
 * message, a script once the player crosses a line).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "poll.h"

void n_stage18_Room13Sequence(void);
void n_stage18_RoomFrame(void);
void n_stage18_InitHooks(void);
void n_stage18_RoomTable(void);
void n_stage18_RoomEnter(void);
void n_stage18_MusicCheck(void);
void n_stage18_OpEnemyWake(void);
void n_stage18_PropUpdate(void);

void n_stage18_SeqWait(void);
void n_libgpu_MoveImage(void);
void n_libgpu_DrawSync(void);
#define g_seqStep       GV(u16, 0x800F4864)   /* s16: room 13's step; 100 = done */
#define g_seqWait       GV(u16, 0x800F4866)
#define g_musicSwapped  GV(s32, 0x800F4814)
#define g_alarmTimer    GV(s32, 0x800F4818)   /* -1 once over */
#define F_SEQ_WAIT      0x800F3338u           /* stage18_SeqWait (kind): nonzero while waiting */
#define F_ALARM_START   0x800925C4u           /* (0x800A8FF0) */
#define LIGHT_8         GV(u8, 0x800B60D8)

/* 800F3474: room 13, every frame: step through a sequence (each step
 * waits on 0x800F3338) until step 100; then the player model's state and
 * two of the room's distances follow event flag 0x7A. */
void n_stage18_Room13Sequence(void) {
    FRAME(0x18);
    if ((s16)g_seqStep < 100 && flag_test(EVENT_FLAGS, 0x7A)) {
        switch ((u32)(s32)(s16)g_seqStep) {
        case 0:
            g_seqWait = 3;
            g_seqStep = (u16)(g_seqStep + 1);
            /* fall through */
        case 1:
            if ((s16)GCALL1(F_SEQ_WAIT, 0) != 0) return;
            g_seqWait = 5;
            g_seqStep = (u16)(g_seqStep + 1);
            return;
        case 2:
        case 3:
            if ((s16)GCALL1(F_SEQ_WAIT, g_seqStep == 2 ? 1 : 0) != 0) return;
            g_seqWait = 2;
            g_seqStep = (u16)(g_seqStep + 1);
            return;
        case 4:
            if ((s16)GCALL1(F_SEQ_WAIT, 1) != 0) return;
            g_seqStep = (u16)(g_seqStep + 1);
            return;
        case 5:
            GCALL1(F_SEQ_WAIT, 0);
            g_seqStep = 100;
            return;
        }
        return;
    }
    u32 dist;
    if (flag_test(EVENT_FLAGS, 0x7A)) {
        GV(u16, g_playerObj + 0x24) = 3;
        dist = 0x1C20;
    } else {
        GV(u16, g_playerObj + 0x24) = 2;
        dist = 0x18E0;
    }
    GV(u32, GV(u32, LIGHTS + 0xC) + 0x3C) = dist;
    GV(u32, GV(u32, LIGHTS + 0xC) + 0x44) = dist;
}

/* RESPeCt: room 13 with its lights off. The room's palettes come from the
 * disc with the rows its walls, floor, ceiling and door draw through (y 480,
 * 250 and 253) all see-through, until the switch's lights-on sequence
 * copies the lit rows (two below each) over them. So the room was drawn as
 * nothing at all, and HD packs that have pictures for those palettes showed
 * it half lit. Here those rows are the lit ones at a third, so the room is
 * properly dark and its switch can be found. Rows already set are left
 * alone. */
extern uint16_t g_vram[512][1024];
void gpu_load_image(int x, int y, int w, int h, const uint16_t *pixels);
static void room13_dark(void) {
    static const short rows[3][2] = {{480, 482}, {250, 252}, {253, 255}};   /* (off, lit) */
    for (int k = 0; k < 3; k++)
    for (int x = 0; x < 1024; x += 16) {
        const uint16_t *off = &g_vram[rows[k][0]][x], *lit = &g_vram[rows[k][1]][x];
        int any_off = 0, any_lit = 0;
        for (int i = 0; i < 16; i++) { any_off |= off[i]; any_lit |= lit[i]; }
        if (any_off || !any_lit) continue;
        uint16_t row[16];
        for (int i = 0; i < 16; i++) {
            uint16_t c = lit[i];
            if (!c) { row[i] = 0; continue; }   /* see-through stays so */
            uint16_t r = (uint16_t)((c & 31) / 3), g = (uint16_t)(((c >> 5) & 31) / 3), b = (uint16_t)(((c >> 10) & 31) / 3);
            row[i] = (uint16_t)((c & 0x8000) | b << 10 | g << 5 | r);
            if (!row[i]) row[i] = 1;          /* black, not see-through */
        }
        gpu_load_image(x, rows[k][0], 16, 1, row);
    }
}

/* The music back to track 0 (stopping the track playing). */
static void music_back(u32 stop) {
    GCALL1(F_MUSIC_STOP, stop);
    g_musicTrack = 0;
    GCALL1(F_MUSIC_PLAY, 0);
}

/* 800F360C: every frame, by room (11-16). Returns 0. */
void n_stage18_RoomFrame(void) {
    FRAME(0x20);
    switch (g_room) {
    case 11:
        if (!flag_test(EVENT_FLAGS, 0x85)) {
            if ((g_playerMoveFlags & 3) != 0 ||
                (g_fireRequest != 0 && g_reticleX >= 0 && g_reticleY >= 0)) {
                GCALL1(F_ALARM_START, 0x800A8FF0u);
                LIGHT_8 = 8;
                flag_set(EVENT_FLAGS, 0x85);
                screen_flash();
                GCALL1(F_MUSIC_STOP, 0);
                g_musicTrack = 1;
                GCALL1(F_MUSIC_PLAY, 1);
                g_musicSwapped = 0;
                g_alarmTimer = 0;
            }
        }
        if (g_musicSwapped == 0 && flag_test(ROOM_FLAGS, 0x51) && flag_test(ROOM_FLAGS, 0x52) &&
            flag_test(ROOM_FLAGS, 0x53) && flag_test(ROOM_FLAGS, 0x54)) {
            music_back((u32)(s32)g_musicTrack);
            g_musicSwapped = 1;
        }
        if (g_alarmTimer < 0) break;
        g_alarmTimer = g_alarmTimer + 1;
        if (g_alarmTimer == 20) flag_set(EVENT_FLAGS, 0xB8);
        if (g_alarmTimer == 0x24) {
            screen_flash();
            sound_at(6, 4);
        }
        if (g_alarmTimer == 0x2B) {
            screen_flash();
            sound_at(6, 4);
            g_alarmTimer = -1;
        }
        break;
    case 12:
        if (g_musicSwapped != 0) break;
        if (!flag_test(ROOM_FLAGS, 0x55)) break;
        if (!flag_test(ROOM_FLAGS, 0x56)) break;
        music_back(1);
        g_musicSwapped = 1;
        break;
    case 13:
        if (!flag_test(EVENT_FLAGS, 0x7A)) room13_dark();
        n_stage18_Room13Sequence();
        break;
    case 15:
        if (!flag_test(FLAGS_2FA0, 0xD)) break;
        if (flag_test(EVENT_FLAGS, 0x8B)) break;
        GCALL2(F_MESSAGE, 0, 1);
        flag_set(EVENT_FLAGS, 0x8B);
        break;
    case 16:
        if (!flag_test(EVENT_FLAGS, 0x35) && player_line_side(0x800F4824u, 0x800F4834u) >= 0 &&
            GCALL2(F_EVENT_SCRIPT, 1, 0x800F481Cu) != 0) {
            flag_set(EVENT_FLAGS, 0x35);
            break;
        }
        if (g_musicSwapped == 0) break;
        if (!flag_test(ROOM_FLAGS, 0x5D)) break;
        GCALL1(F_MUSIC_STOP, (u32)(s32)g_musicTrack);
        g_musicSwapped = 0;
        break;
    }
    V0 = 0;
}

/* 800F2CB4: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage18_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F4848u;
    GV(u32, 0x800BBB5C) = 0x800F4844u;
}

/* 800F2CD8: the room table and this room's entry (enemy layout list and
 * its length); 0x800B3D14 by room (below 13, the others). Returns 0. */
void n_stage18_RoomTable(void) {
    u32 table = 0x800F4628u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    GV(u32, 0x800B3D14) = idx < 0xD ? 0x800F4760u : (0x800F480Cu & 0x7FFFFFFFu);
    V0 = 0;
}

/* The alarm track (1), the one playing stopped first when `stop`. */
static void alarm_music(int stop) {
    if (stop) GCALL1(F_MUSIC_STOP, 0);
    g_musicTrack = 1;
    GCALL1(F_MUSIC_PLAY, 1);
}

#define ROOM_MODEL      0x800A8FF0u
#define LAYOUT_FIND     0x800F32C4u   /* (): this room's layout entry's +6, or -1; ovl18 */
#define F_PROP_SPAWN    0x800F3AF8u   /* (x, y, z, k); ovl18 */

/* One of the room model's parts set to its broken frames (f16, f14). */
static void part_set(u32 k, u16 f16, u16 f14) {
    const u32 pp = ROOM_MODEL + 0x1D4 + k * 4;
    const u32 q = GV(u32, pp);
    GV(u32, ROOM_MODEL + 0x274 + k * 4) = q + 0x18;
    GV(u16, q + 0x16) = f16;
    GV(u16, q + 8) = 0xFFFF;
    GV(u16, q + 0x14) = f14;
    GV(u16, q + 0xA) = 0xFFFF;
    GV(u8, q + 0xC) = GV(u8, q + 0x1A);
    GV(u8, GV(u32, pp) + 0xD) = 0x10;
}

/* 800F2D50: entering a room (5 to 16). Room 5: its props (unless shot
 * already: event flags 0x37, 0x38). Room 11: once event flag 0x85 is
 * set, two broken parts and the alarm music until room flags 0x51-0x54.
 * Room 12: the alarm music until room flags 0x55 and 0x56. Room 13: its
 * patches after event flag 0x7A. Room 14: the model reset, the alarm
 * music. Room 15: event flag 0x8B once flag 0xD (bank before) is set.
 * Room 16: its enemy placed by event flag 0x35 and room flag 0x5D. The
 * others: the music check. Returns 0. */
void n_stage18_RoomEnter(void) {
    FRAME(0x38);
    const u32 e = GV(u32, 0x800AB510);
    const u32 st = 0x800A89C0u;
    switch (g_room) {
    case 5:
        GCALL2(F_LOAD_SOUNDS, 9, SOUND_BUFFER);
        if (!flag_test(EVENT_FLAGS, 0x37)) GCALL4(F_PROP_SPAWN, 0x15E0, (u32)-0x352, (u32)-0xA28, 0);
        if (!flag_test(EVENT_FLAGS, 0x38)) GCALL4(F_PROP_SPAWN, 0xD48, (u32)-0x352, (u32)-0xA78, 1);
        break;
    case 11:
        g_musicSwapped = 0;
        if (flag_test(EVENT_FLAGS, 0x85)) {
            flag_set(EVENT_FLAGS, 0xB8);
            part_set(0, 6, 5);
            part_set(1, 0x10, 0xF);
            LIGHT_8 = 8;
            if (flag_test(ROOM_FLAGS, 0x51) && flag_test(ROOM_FLAGS, 0x52) &&
                flag_test(ROOM_FLAGS, 0x53) && flag_test(ROOM_FLAGS, 0x54)) {
                n_stage18_MusicCheck();
                g_musicSwapped = 1;
            } else {
                alarm_music(1);
            }
        } else {
            n_stage18_MusicCheck();
        }
        g_alarmTimer = -1;
        V0 = 0;
        return;
    case 12:
        g_musicSwapped = 0;
        if (flag_test(ROOM_FLAGS, 0x55) && flag_test(ROOM_FLAGS, 0x56)) {
            g_musicSwapped = 1;
            break;
        }
        alarm_music(1);
        V0 = 0;
        return;
    case 13:
        if (flag_test(EVENT_FLAGS, 0x7A)) {
            stage_Rect(sp + 0x10, 0x140, 0x1E2, 0x100, 1);
            GCALL3(F_MOVE_IMAGE, sp + 0x10, 0x140, 0x1E0);
            stage_Rect(sp + 0x18, 0x280, 0xFC, 0x80, 1);
            GCALL3(F_MOVE_IMAGE, sp + 0x18, 0x280, 0xFA);
            stage_Rect(sp + 0x20, 0x280, 0xFF, 0x30, 1);
            GCALL3(F_MOVE_IMAGE, sp + 0x20, 0x280, 0xFD);
            g_seqStep = 100;
            GCALL1(F_DRAW_SYNC, 0);
        } else {
            g_seqWait = 0;
            g_seqStep = 0;
        }
        break;
    case 14:
        GCALL1(F_ALARM_START, ROOM_MODEL);
        alarm_music(0);
        V0 = 0;
        return;
    case 15:
        GV(u32, 0x800A8610) = 1;
        n_stage18_MusicCheck();
        if (flag_test(FLAGS_2FA0, 0xD)) flag_set(EVENT_FLAGS, 0x8B);
        V0 = 0;
        return;
    case 16:
        if (flag_test(EVENT_FLAGS, 0x35)) {
            GV(u32, st + 0x7CC) = 0xBB8;
            GV(u32, st + 0x7B0) = 0;
            if (!flag_test(ROOM_FLAGS, 0x5D)) {
                s32 r = (s32)GCALL0(LAYOUT_FIND);
                if (r == 0 || r == 0xE) {
                    if (r == 0) {
                        GV(u32, e + 0x198) = 0x1C20;
                        GV(u32, e + 0x1A0) = 0x5DC;
                        GV(u16, e + 0x1C6) = 0x400;
                    } else {
                        GV(u32, e + 0x198) = 0x5DC;
                        GV(u32, e + 0x1A0) = 0x1E78;
                        GV(u16, e + 0x1C6) = 0;
                    }
                    GV(u16, e + 0x318) = 2;
                    GV(u32, e + 0x19C) = 0;
                    GV(u16, e + 0x1C4) = 0;
                    GV(u16, e + 0x1C8) = 0;
                    GV(u32, e + 0x320) &= ~0x200u & 0xFFFF7FFFu;
                }
            }
        } else if (!flag_test(ROOM_FLAGS, 0x5D)) {
            GV(u16, e + 0x316) = 4;
            GV(u16, e + 0x1C4) = 0;
            GV(u16, e + 0x1C6) = 0;
            GV(u16, e + 0x1C8) = 0;
            GV(u16, GV(u32, e + 0x8BC) + 0xD4) = 1;
            for (s32 k = 1; k < (s32)GV(u8, e + 0x28);) {
                GV(u8, e + (u32)k) = 0;
                k++;
                if (!(k < (s32)GV(u8, e + 0x28))) break;
                LOOP_POLL(0x800F3224u);
            }
            GV(u8, e + 0x29) = 0;
        }
        g_musicSwapped = 0;
        V0 = 0;
        return;
    }
    n_stage18_MusicCheck();
    V0 = 0;
}

/* 800F3260: the music check (stage_MusicCheck). */
void n_stage18_MusicCheck(void) { stage_MusicCheck(0x800F3260u); }

/* 800F39BC (op): a script op, by its step (+4): 0 the first enemy made
 * active (+0x29) and a wait of 600 (+0xA); 0 and 1 then raise 0x800A89C0
 * +0x7CC by 600 a frame up to 3000, where a sound, the screen shaken, the
 * music back (track 0) and the step on; 2 the enemy's sound 0x13 and its
 * state (+0x316) 1, the script on by one op (returns 0). Returns 1 while
 * waiting. */
void n_stage18_OpEnemyWake(void) {
    FRAME(0x28);
    const u32 op = A0;
    const u32 st = 0x800A89C0u;
    s16 step = GV(s16, op + 4);
    const u32 e = GV(u32, 0x800AB510);
    if (step == 2) {
        GCALL3(0x800802C8u, e, 0x13, (u32)(s32)GV(s16, e + 0x85E));
        GV(u16, e + 0x316) = 1;
        GV(u32, op) += 4;
        V0 = 0;
        return;
    }
    if (step != 0 && step != 1) { V0 = 1; return; }
    if (step == 0) {
        GV(u8, e + 0x29) = 1;
        GV(u16, op + 0xA) = 0x258;
        GV(u16, op + 4) = (u16)(GV(u16, op + 4) + 1);
    }
    s32 v = GV(s32, st + 0x7CC) + 0x258;
    GV(s32, st + 0x7CC) = v;
    if (v >= 0xBB8) {
        GV(s32, st + 0x7CC) = 0xBB8;
        GV(u16, op + 4) = (u16)(GV(u16, op + 4) + 1);
        sound_at(6, 2);
        screen_flash();
        g_musicTrack = 0;
        GCALL1(F_MUSIC_PLAY, 0);
        g_musicSwapped = 1;
    }
    GV(u32, st + 0x7B0) = 0;
    V0 = 1;
}

#define EFFECTS          0x800C09D8u           /* 0x44-byte records */
#define EFFECT_SIZE      0x44
#define EF_CUR           GV(u32, 0x800C39A8)   /* the record being run */
#define F_EFFECT_ALLOC   0x80092E3Cu           /* (): a free record's index, or -1 */

/* A prop's bounce: its vertical speed (+0x30) halved and turned back. */
static s16 half_back(u32 p) {
    s16 v = (s16)GV(u16, p + 0x30);
    return (s16)-(v / 2);
}

/* 800F3BE4: a prop's frame. When shot (0x4000) while still (+0x2C below
 * 2): its event flag (0x37, 0x38 by +0x22; +0x22 then +2), it flies off
 * away from the player (speed 0x50 up, a push from the player's facing
 * into +0x2E/+0x32), a sound. While flying (+0x2C 1): gravity, the room's
 * walls (the way ahead blocked: bounce back, a sound; the way down: onto
 * the floor), a spin; at the floor it bounces (a sound, 800F3F4C) and
 * stops once slow. */
void n_stage18_PropUpdate(void) {
    FRAME(0x70);
    u32 p = EF_CUR;
    if ((s16)GV(u16, p + 0x2C) < 2 && (GV(u16, p + 0x1C) & 0x4000)) {
        s16 k = (s16)GV(u16, p + 0x22);
        if (k < 2) {
            flag_set(EVENT_FLAGS, k == 0 ? 0x37 : 0x38);
            GV(u16, EF_CUR + 0x22) = (u16)(GV(u16, EF_CUR + 0x22) + 2);
        }
        p = EF_CUR;
        GV(u16, p + 0x30) = (u16)-0x50;
        GV(u16, p + 0x2C) = 1;
        GV(u16, p + 0x1C) &= 0xBFFF;
        GS(u32, sp + 0x30) = 0;
        GV(u16, p + 0x26) = GV(u16, g_player + 0x46);
        for (u32 j = 0; j < 0x20; j += 4) GS(u32, sp + 0x10 + j) = GV(u32, 0x80065B90u + j);
        GS(u16, sp + 0x34) = (u16)-0x28;
        GCALL2(0x8002ACF8u, (u32)(s32)GV(s16, g_player + 0x46), sp + 0x10);
        GCALL3(0x8002A5B8u, sp + 0x10, sp + 0x30, sp + 0x38);
        p = EF_CUR;
        GV(u16, p + 0x2E) = GS(u16, sp + 0x38);
        GV(u16, p + 0x32) = GS(u16, sp + 0x40);
        sound_at(6, 1);
    }
    p = EF_CUR;
    if ((s16)GV(u16, p + 0x2C) != 1) return;
    GV(u16, p + 0x30) = (u16)(GV(u16, p + 0x30) + 6);
    const u32 a = sp + 0x38, b = sp + 0x48;
    GS(s32, a) = GV(s16, p + 0x10) * 4;
    GS(s32, b) = GS(s32, a) + GV(s16, p + 0x2E);
    GS(s32, a + 4) = GV(s16, p + 0x12);
    GS(s32, b + 4) = GS(s32, a + 4) + GV(s16, p + 0x30);
    GS(s32, a + 8) = GV(s16, p + 0x18) * 16;
    GS(s32, b + 8) = GS(s32, a + 8) + GV(s16, p + 0x32);
    if ((s32)GCALL2(0x800822C4u, a, b) != -1) {
        GS(s32, b + 4) = -0x3E8;
        if ((s32)GCALL2(0x800822C4u, a, b) != -1) {
            p = EF_CUR;
            GV(u16, p + 0x2E) = (u16)-GV(s16, p + 0x2E);
            GV(u16, p + 0x32) = (u16)-GV(s16, p + 0x32);
            sound_at(6, 2);
        } else {
            p = EF_CUR;
            GV(u16, p + 0x12) = (u16)-0x370;
            s16 v = half_back(p);
            GV(u16, p + 0x30) = (u16)v;
            if (!(v < -0x13)) goto stop;
        }
    }
    p = EF_CUR;
    GV(u16, p + 0x24) = (u16)((GV(u16, p + 0x24) + 0x60) & 0xFFF);
    {
        s32 dx = GV(s16, p + 0x2E) / 4, dz = GV(s16, p + 0x32) / 16;
        GV(u16, p + 0x10) = (u16)(GV(u16, p + 0x10) + dx);
        GV(u16, p + 0x12) = (u16)(GV(u16, p + 0x12) + GV(u16, p + 0x30));
        GV(u16, p + 0x18) = (u16)(GV(u16, p + 0x18) + dz);
    }
    if (GV(s16, p + 0x12) <= 0) return;
    GV(u16, p + 0x12) = 0;
    GV(u16, p + 0x30) = (u16)half_back(p);
    GCALL0(0x800F3F4Cu);            /* the bounce sound */
    if (GV(s16, EF_CUR + 0x30) < -0x13) return;
stop:
    p = EF_CUR;
    GV(u16, p + 0x2C) = 0;
    GV(u16, p + 0x24) = 0x400;
}

static void move_rect(u32 r, u16 x, u16 y, u16 w, u32 to_x, u32 to_y, u32 ra) {
    GS(u16, r) = x; GS(u16, r + 2) = y; GS(u16, r + 4) = w; GS(u16, r + 6) = 1;
    A0 = r; A1 = to_x; A2 = to_y;
    R[31] = ra;
    n_libgpu_MoveImage();
}

/* 800F3338 (kind): room 13's lights: VRAM rows copied into place (kind 0
 * the one set of rows, else the other), then the wait counted down: its
 * value before (nonzero while waiting). */
void n_stage18_SeqWait(void) {
    FRAME(0x38);
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x2C, R[17]);
    MEM_W32(sp + 0x28, R[16]);
    const u32 in_s0 = R[16], in_s1 = R[17];
    R[16] = 1;
    R[17] = 0x280;
    if (A0 == 0) {
        move_rect(sp + 0x10, 0x140, 0x1E2, 0x100, 0x140, 0x1E0, 0x800F337Cu);
        move_rect(sp + 0x18, 0x280, 0xFC, 0x80, 0x280, 0xFA, 0x800F33A8u);
        move_rect(sp + 0x20, 0x280, 0xFF, 0x30, 0x280, 0xFD, 0x800F3440u);
    } else {
        move_rect(sp + 0x10, 0x140, 0x1E1, 0x100, 0x140, 0x1E0, 0x800F33ECu);
        move_rect(sp + 0x18, 0x280, 0xFB, 0x80, 0x280, 0xFA, 0x800F3418u);
        move_rect(sp + 0x20, 0x280, 0xFE, 0x30, 0x280, 0xFD, 0x800F3440u);
    }
    A0 = 0;
    R[31] = 0x800F3448u;
    n_libgpu_DrawSync();
    const u16 w = g_seqWait;
    g_seqWait = (u16)(w - 1);
    V0 = (u32)(s32)(s16)w;
    R[16] = in_s0;
    R[17] = in_s1;
}

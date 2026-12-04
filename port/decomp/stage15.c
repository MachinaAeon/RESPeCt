/* Stage program 15 (STAGPROG overlay 15: stage 0, the hospital): its
 * hooks, the room table, the room entry, the music check, the per-frame
 * room hook (rooms 2, 4 and 6), room 2's breakable things (their reach
 * and hit tests, breaking one), room 4's ambience by distance, and room
 * 1's light (an effect whose frame shows the light on or off).
 *
 * Room 2 has four breakable things (0x5C-byte records from 0x800F5270):
 * while the player shoots, each one not yet broken (event flags 7-10)
 * that the shot reached (0x800F3948) breaks (0x800F3BF8: sounds, its VRAM
 * patch, the flag, debris). Its music (track 1) fades out once three of
 * the room's enemies are dead and then goes back to track 0. Rooms 4 and
 * 6 stop or swap the music by event and room flags.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "stagprog.h"
#include "libgs.h"
#include "poll.h"

void n_stage15_RoomFrame(void);
void n_stage15_InitHooks(void);
void n_stage15_RoomTable(void);
void n_stage15_RoomEnter(void);
void n_stage15_MusicCheck(void);
void n_stage15_Room5Clear(void);
void n_stage15_InReach(void);
void n_stage15_TargetHit(void);
void n_stage15_TargetBreak(void);
void n_stage15_Room4Frame(void);
void n_stage15_LightSpawn(void);
void n_stage15_LightUpdate(void);
void n_stage15_OpClearObjs(void);
void n_sound_SeqStop(void);
void n_sound_SeqPlay(void);
void n_stage15_OpTrainArrive(void);
void n_stage15_OpPlaceEnemies(void);

#define g_lastButtons   0x800F53E0u           /* u16 */
#define g_musicState    GV(s32, 0x800F51F8)   /* room 2: -1 track 1 on, -2 fading; room 4: 1 stopped */
#define g_room6Music    GV(s32, 0x800F51FC)   /* room 6: music swapped */
#define g_enemies       GV(u32, 0x800AB510)   /* 0x8C4-byte records; +0x31E s16 health */
#define g_lightObj      GV(u32, 0x800B60CC)
#define TARGETS         0x800F5270u           /* 0x5C-byte records */
#define TARGET_SIZE     0x5C
#define F_TARGET_HIT    0x800F3948u           /* stage15_TargetHit (target, i) */
#define F_TARGET_BREAK  0x800F3BF8u           /* stage15_TargetBreak (i, flag, debris mode) */
#define F_ROOM4_FRAME   0x800F4134u           /* stage15_Room4Frame (0) */
#define F_MUSIC_FADE    0x80011EC4u           /* (track, speed) */
#define F_MUSIC_FADING  0x80011FE8u           /* nonzero while a fade runs */
#define TARGET_IDS      0x800F51F0u           /* s16 each: the targets' ids */
#define TARGET_PLACES   0x800F51E0u           /* u16 x, y each: the patches' places */

/* 800F3D34: every frame, by room. Returns 0. */
void n_stage15_RoomFrame(void) {
    FRAME(0x20);
    switch (g_room) {
    case 2:
        if (stage_NotFiring(g_lastButtons) == 0) {
            for (u32 i = 0; i < 4; i++) {
                if (flag_test(EVENT_FLAGS, 7 + i)) continue;
                if (GCALL2(F_TARGET_HIT, TARGETS + i * TARGET_SIZE, i) == 0) continue;
                GCALL3(F_TARGET_BREAK, i, 7 + i, 0xE);
            }
        }
        if (g_musicTrack == 1) {
            if (g_musicState == -1) {
                s32 dead = 0;
                u32 e = g_enemies;
                for (s32 i = 0; i < 3; i++, e += 0x8C4)
                    if (GV(s16, e + 0x31E) <= 0) dead++;
                if (dead >= 3) {
                    g_musicState = -2;
                    GCALL2(F_MUSIC_FADE, (u32)(s32)g_musicTrack, 0x100);
                }
            } else if (g_musicState == -2) {
                if (GCALL0(F_MUSIC_FADING) == 0) {
                    GCALL1(F_MUSIC_STOP, 1);
                    g_musicTrack = 0;
                    GCALL1(F_MUSIC_PLAY, 0);
                }
            }
        }
        if (flag_test(EVENT_FLAGS, 0x23)) GV(u32, g_lightObj + 0xC8) = 0xD00;
        break;
    case 4:
        if (!flag_test(EVENT_FLAGS, 0x28)) flag_set(EVENT_FLAGS, 0x28);
        if (flag_test(EVENT_FLAGS, 4)) {
            if (g_musicState != 0) break;
            GCALL1(F_MUSIC_STOP, (u32)(s32)g_musicTrack);
            g_musicState = 1;
        } else {
            GCALL1(F_ROOM4_FRAME, 0);
        }
        break;
    case 6:
        if (g_room6Music != 0) break;
        if (!flag_test(ROOM_FLAGS, 0x1F)) break;
        if (!flag_test(ROOM_FLAGS, 0x20)) break;
        if (!flag_test(ROOM_FLAGS, 0x21)) break;
        GCALL1(F_MUSIC_STOP, (u32)(s32)g_musicTrack);
        g_musicTrack = 0;
        GCALL1(F_MUSIC_PLAY, 0);
        g_room6Music = 1;
        break;
    }
    V0 = 0;
}

/* 800F2C70: the stage's hooks (0x800B4BAC, 0x800BBB5C). */
void n_stage15_InitHooks(void) {
    GV(u32, 0x800B4BAC) = 0x800F5254u;
    GV(u32, 0x800BBB5C) = 0x800F5240u;
}

/* 800F2C94: the room table and this room's entry (enemy layout list and
 * its length). Returns 0. */
void n_stage15_RoomTable(void) {
    u32 table = 0x800F50F0u;
    s32 idx = g_roomIndex;
    GV(u32, ROOM_INFO) = table;
    GV(u32, 0x800B3D14) = 0x800F5184u;
    u32 entry = table + (u32)idx * 8;
    GV(u32, ROOM_INFO + 8) = GV(u32, entry);
    GV(u32, 0x800A89B0) = 0;
    GV(u16, ROOM_INFO + 0xE) = GV(u16, entry + 4);
    V0 = 0;
}

/* 800F2CE8: entering a room (by g_room). Room 1: an effect slot, a
 * light ramp, the music check and a message unless continuing. Room 2:
 * the four targets' records built; the broken ones (event flags 7-10)
 * patched in VRAM and pushed far back; after event flag 0x23 the model
 * at 0x800A8FF0's parts set to their broken frames (else a light
 * copied); after flag 3 the window patch and the room's enemies already
 * gone (room flags 0x11A-0x11C) put down; effect slots; the music (track
 * 1 after flag 0x23, else the room's ambience). Room 4: the music by
 * flag 0x4E of 0x80062FA0. Room 6: the music by room flags 0x1F-0x21.
 * Others: the music check (0x800F34E4). Returns 0. */
void n_stage15_RoomEnter(void) {
    FRAME(0x30);
    u32 in_s[5];
    for (int i = 0; i < 5; i++) { in_s[i] = R[16 + i]; GS(u32, sp + 0x18 + 4 * i) = R[16 + i]; }
    GS(u32, sp + 0x2C) = R[31];
    const s32 room = g_room;
    R[16] = (u32)room;
    switch (room) {
    case 1:
        gcall_ra(0x800F2D58u, 0x8009806Cu, 8, 0x800C3E50u, A2, A3);
        gcall_ra(0x800F2D68u, 0x800F4AF0u, 8, (u32)-0x40, 0x40, A3);
        gcall_ra(0x800F2D70u, 0x800F34E4u, A0, A1, A2, A3);
        if (GV(u8, 0x80062DF4u) != 3) {
            GV(u32, 0x800A8954u) = (u32)room;
            gcall_ra(0x800F2D94u, F_MESSAGE, 0, 3, A2, A3);
        }
        goto out;
    case 2: {
        const u32 ev = EVENT_FLAGS;
        R[17] = ev;
        for (u32 k = 0; k < 4; k++)
            for (u32 b = 0; b < 0x10; b++) GV(u8, TARGETS + k * TARGET_SIZE + b) = GV(u8, 0x800F51A0u + k * 0x10 + b);
        GS(u16, sp + 0x10) = 0x3E0;
        GS(u16, sp + 0x12) = 0x80;
        R[18] = 0x800A89C0u;
        const u32 mtx = GV(u32, 0x800A89C0u + 0x16C);
        GS(u16, sp + 0x14) = 0x1F;
        for (u32 k = 0; k < 4; k++) GV(u32, TARGETS + k * TARGET_SIZE + 0x30) = mtx;
        for (u32 k = 0; k < 4; k++)
            for (u32 b = 0; b < 0x20; b += 4) GV(u32, TARGETS + k * TARGET_SIZE + 0x10 + b) = GV(u32, 0x80065B90u + b);
        R[19] = LIGHTS;
        const u32 list = GV(u32, LIGHTS + 0xC);
        R[16] = list;
        GS(u16, sp + 0x16) = 0x7F;
        static const u32 brk[4][7] = {   /* flag, x, y, id, ra test, ra move, ra sync */
            {7, 0x340, 0, 0x800F51F0u, 0x800F3024u, 0x800F3038u, 0x800F3060u},
            {8, 0x360, 0x80, 0x800F51F2u, 0x800F306Cu, 0x800F3080u, 0x800F30A8u},
            {9, 0x3A0, 0x80, 0x800F51F4u, 0x800F30B4u, 0x800F30C8u, 0x800F30F0u},
            {10, 0x3A0, 0, 0x800F51F6u, 0x800F30FCu, 0x800F3110u, 0x800F3138u},
        };
        for (int k = 0; k < 4; k++) {
            if (gcall_ra(brk[k][4], F_FLAG_TEST, ev, brk[k][0], A2, A3) == 0) continue;
            gcall_ra(brk[k][5], 0x800356E0u, sp + 0x10, brk[k][1], brk[k][2], A3);
            GV(u32, list + (u32)(s32)GV(s16, brk[k][3]) * 20 + 0x10) = (u32)-0x3E8;
            gcall_ra(brk[k][6], 0x80035374u, 0, A1, A2, A3);
        }
        if (gcall_ra(0x800F3144u, F_FLAG_TEST, ev, 0x23, A2, A3) != 0) {
            const u32 obj = 0x800A89C0u + 0x630;
            const s32 n = GV(s32, obj + 0x1D0);
            if (n > 0) {
                for (s32 j = 0;;) {
                    const u32 pp = 0x800A89C0u + 0x804 + (u32)j * 4;
                    GV(u32, obj + 0x274 + (u32)j * 4) = GV(u32, pp) + 0x18;
                    GV(u16, GV(u32, pp) + 8) = 0xFFFF;
                    GV(u16, GV(u32, pp) + 0x16) = 0xC8;
                    GV(u16, GV(u32, pp) + 0x14) = 0xC7;
                    GV(u16, GV(u32, pp) + 0xA) = 0xFFFF;
                    { const u32 q = GV(u32, pp); GV(u8, q + 0xC) = GV(u8, q + 0x1A); }
                    GV(u8, GV(u32, pp) + 0xD) = 0x10;
                    j++;
                    if (!(j < n)) break;
                    LOOP_POLL(0x800F31D8u);
                }
            }
        } else {
            const u32 l = GV(u32, LIGHTS + 4);
            GV(u32, l + 0xC8) = GV(u32, l + 0xC0);
        }
        if (gcall_ra(0x800F320Cu, F_FLAG_TEST, EVENT_FLAGS, 3, A2, A3) != 0) {
            GS(u16, sp + 0x10) = 0x3E0;
            GS(u16, sp + 0x12) = 0x80;
            GS(u16, sp + 0x14) = 0x1F;
            GS(u16, sp + 0x16) = 0x7F;
            gcall_ra(0x800F3240u, 0x800356E0u, sp + 0x10, 0x3A0, 0x80, A3);
            const u32 lay = GV(u32, 0x800BBB88u);
            R[16] = lay;
            gcall_ra(0x800F3250u, 0x80035374u, 0, A1, A2, A3);
            u32 e = lay + 4;
            if (GV(s16, e) != -1) {
                R[17] = 0x800A0000u; R[20] = 1; R[19] = (u32)-0x5DC;
                u32 f = lay + 6;
                for (;;) {
                    R[16] = f; R[18] = e;
                    if (gcall_ra(0x800F3284u, F_FLAG_TEST, ROOM_FLAGS, (u32)(s32)GV(s16, f), A2, A3) == 0) {
                        const s32 id = GV(s16, f);
                        u32 o = 0xFFFFFFFFu;
                        if (id == 0x11A) o = 0;
                        else if (id == 0x11B) o = 0x8C4;
                        else if (id == 0x11C) o = 0x1188;
                        if (o != 0xFFFFFFFFu) {
                            GV(u8, g_enemies + o + 0x29) = 1;
                            const u32 b = g_enemies;
                            GV(u32, b + o + 0x198) = (u32)-0x5DC;
                            GV(u16, b + o + 0x85E) = 0;
                            GV(u16, b + o + 0x860) = 0;
                        }
                    }
                    f += 0x18;
                    e += 0x18;
                    if (GV(s16, e) == -1) break;
                    LOOP_POLL(0x800F3340u);
                }
            }
            gcall_ra(0x800F3350u, 0x8006DB40u, A0, A1, A2, A3);
        }
        R[16] = 0x800C3E50u;
        gcall_ra(0x800F3360u, 0x8009806Cu, 0, 0x800C3E50u, A2, A3);
        gcall_ra(0x800F336Cu, 0x8009806Cu, 6, 0x800C3E50u, A2, A3);
        if (gcall_ra(0x800F3380u, F_FLAG_TEST, EVENT_FLAGS, 0x23, A2, A3) != 0) {
            R[16] = 0x80060000u;
            const s32 t = g_musicTrack;
            if (t != 0) gcall_ra(0x800F33A0u, F_MUSIC_STOP, (u32)t, A1, A2, A3);
            g_musicTrack = 1;
            goto play1;
        }
        R[17] = 0x80060000u;
        {
            const s32 t = g_musicTrack;
            if (t != 0) gcall_ra(0x800F33C8u, F_MUSIC_STOP, (u32)t, 0x46, A2, A3);
        }
        R[16] = 0x80060000u;
        g_musicTrack = 0;
        gcall_ra(0x800F33E0u, 0x8001DDA8u, (u32)(s32)GV(s16, 0x80062E70u), 0x46, 0x46, A3);
        gcall_ra(0x800F33F0u, 0x8001D118u, (u32)(s32)GV(s16, 0x80062E70u), 1, 3, A3);
        goto out;
    }
    case 4:
        if (gcall_ra(0x800F3408u, F_FLAG_TEST, FLAGS_2FA0, 0x4E, A2, A3) != 0) {
            g_musicState = 1;
            goto out;
        }
        R[16] = 0x80060000u;
        {
            const s32 t = g_musicTrack;
            if (t != 0) gcall_ra(0x800F3438u, F_MUSIC_STOP, (u32)t, A1, A2, A3);
        }
        g_musicTrack = 0;
        gcall_ra(0x800F3444u, F_MUSIC_PLAY, 0, A1, A2, A3);
        goto out;
    case 6:
        R[17] = 0x800F0000u;
        g_room6Music = 0;
        R[16] = ROOM_FLAGS;
        if (gcall_ra(0x800F3464u, F_FLAG_TEST, ROOM_FLAGS, 0x1F, A2, A3) != 0
            && gcall_ra(0x800F3474u, F_FLAG_TEST, ROOM_FLAGS, 0x20, A2, A3) != 0
            && gcall_ra(0x800F3484u, F_FLAG_TEST, ROOM_FLAGS, 0x21, A2, A3) != 0) {
            g_room6Music = 1;
            break;
        }
        gcall_ra(0x800F349Cu, F_MUSIC_STOP, 0, A1, A2, A3);
        g_musicTrack = 1;
        goto play1;
    default:
        break;
    }
    gcall_ra(0x800F34C0u, 0x800F34E4u, A0, A1, A2, A3);
    goto out;
play1:
    gcall_ra(0x800F34B0u, F_MUSIC_PLAY, 1, A1, A2, A3);
out:
    for (int i = 0; i < 5; i++) R[16 + i] = in_s[i];
    V0 = 0;
}

/* 800F34E4: the music check (stage_MusicCheck). */
void n_stage15_MusicCheck(void) { stage_MusicCheck(0x800F34E4u); }

/* 800F3548 (target): is the way from the player to the target clear
 * (stage_Room5Clear)? Here for every room. */
void n_stage15_Room5Clear(void) { stage_Room5Clear(0x800F3704u); }

/* 800F3740 (target): is the target's edge in reach (stage_InReach)? */
void n_stage15_InReach(void) { stage_InReach(); }

/* 800F3948 (target, i): did the shot reach target i? With weapons 7 and
 * 8: a hit mark on its line (its id) within its height. Else: in reach,
 * a clear way, and the reticle on one of the 8 boxes its box splits into
 * (2 by 2 by 2). 1 or 0. */
void n_stage15_TargetHit(void) {
    FRAME(0x98);
    u32 t = A0;
    s32 id = GV(s16, TARGET_IDS + A1 * 2);
    s16 weapon = GV(s16, g_currentWeaponAddr);
    if (weapon < 9 && weapon >= 7) {
        V0 = stage_HitMarkOn(t, id, 0x800F3A10u);
        return;
    }
    if (GCALL1(0x800F3740u, t) == 0) { V0 = 0; return; }
    if (GCALL1(0x800F3548u, t) == 0) { V0 = 0; return; }
    V0 = stage_ReticleOnBoxN(sp, t, 2, 0x800F3A74u, 0x800F3B68u, 0x800F3B90u, 0x800F3BBCu, 0);
}

/* 800F3BF8 (i, flag, debris mode): break target i: two sounds, its patch
 * over the intact picture, its event flag, debris, its target record
 * pushed far back. */
void n_stage15_TargetBreak(void) {
    FRAME(0x38);
    u32 i = A0, flag = A1, mode = A2;
    const u32 r = sp + 0x18;
    stage_Rect(r, 0x3E0, 0x80, 0x1F, 0x7F);
    u32 list = g_targetList;
    sound_at(6, 2);
    sound_at(6, 3);
    GCALL3(F_MOVE_IMAGE, r, GV(u16, TARGET_PLACES + i * 4), GV(u16, TARGET_PLACES + i * 4 + 2));
    flag_set(EVENT_FLAGS, flag);
    GCALL1(F_DRAW_SYNC, 0);
    GS(u32, sp + 0x10) = mode;
    GCALL4(F_EN_DRAW, TARGETS + i * TARGET_SIZE, 0, 0, 0);
    GV(s32, list + (u32)(s32)GV(s16, TARGET_IDS + i * 2) * 0x14 + 0x10) = -0x3E8;
}

/* 800F4134 (n): room 4: sound n's volume (its handle at 0x80062E70 +
 * n * 2, if any) every fourth frame by the eye's distance from (-0xB86,
 * 0, 0x1518) (stage_DistVolume). */
void n_stage15_Room4Frame(void) {
    FRAME(0x30);
    u32 h = 0x80062E70u + A0 * 2;
    if (GV(s16, h) < 0) return;
    if (GV(u32, 0x80062E10u) & 3) return;
    stage_DistVolume(sp + 0x18, sp + 0x10, -0xB86, 0, 0x1518);
    s32 l = (s16)GS(u16, sp + 0x10), r = (s16)GS(u16, sp + 0x12);
    GCALL3(0x8001DDA8u, (u32)(s32)GV(s16, h), (u32)(l / 64), (u32)(r / 64));
}

/* ---- the game's effect records ---- */
#define EFFECTS          0x800C09D8u           /* 0x44-byte records */
#define EFFECT_SIZE      0x44
#define EF_CUR           GV(u32, 0x800C39A8)   /* the record being run */
#define F_EFFECT_ALLOC   0x80092E3Cu           /* (): a free record's index, or -1 */
#define PARTS            0x800C3A98u           /* the room model's parts */

/* 800F4AF0 (x, y, z): room 1's light at x, y, z (stage15_LightUpdate):
 * shown on (frame 2, the parts' frames set) once event flag 0x27 is set,
 * else started from the sprite at 0x800F5260. */
void n_stage15_LightSpawn(void) {
    FRAME(0x28);
    s32 x = (s32)A0, z = (s32)A2;
    u32 y = A1;
    s16 idx = (s16)GCALL0(F_EFFECT_ALLOC);
    if (idx == -1) return;
    u32 p = EFFECTS + (u32)(s32)idx * EFFECT_SIZE;
    EF_CUR = p;
    GV(u16, p + 0x34) = 0x100;
    GV(u16, p + 0x22) = 0;
    GV(u16, p + 0x24) = 0;
    GV(u16, p + 0x26) = 0;
    GV(u16, p + 0x28) = 0;
    GV(u16, p + 0x1C) |= 0x424;
    GV(u16, p + 0x10) = (u16)(x / 4);
    GV(u16, p + 0x12) = (u16)y;
    GV(u16, p + 0x18) = (u16)(z / 16);
    GV(u32, p + 0x3C) = 0x800F4C4Cu;          /* stage15_LightUpdate */
    GV(u16, p + 0x2A) = 0;
    GV(u16, p + 0x2C) = 0;
    if (flag_test(EVENT_FLAGS, 0x27)) {
        GV(u16, GV(u32, PARTS + 0xAC) + 0x16) = 0x37;
        GV(u16, GV(u32, PARTS + 0xAC) + 0x14) = 0x38;
        GV(u16, GV(u32, PARTS + 0xB0) + 0x16) = 0x71;
        GV(u16, GV(u32, PARTS + 0xB0) + 0x14) = 0x72;
        GV(u16, GV(u32, PARTS + 0xB4) + 0x16) = 0xAB;
        GV(u16, GV(u32, PARTS + 0xB4) + 0x14) = 0xAC;
        GV(u16, EF_CUR + 0x2A) = 2;
    } else {
        GCALL2(0x8008F044u, (u32)(s32)idx, 0x800F5260u);
    }
}

/* 800F4C4C: the light's frame. Until event flag 0x27: once the effect
 * is hit (0x4000), the flag set and 0x800C3A1C to 0x70. Its state (+0x2A)
 * goes 0 to 1 to 2 as the frame at 0x800C3B44 (+0x16) passes 0x12 and
 * 0x23, with a sound each time. */
void n_stage15_LightUpdate(void) {
    FRAME(0x20);
    if (!flag_test(EVENT_FLAGS, 0x27) && (GV(u16, EF_CUR + 0x1C) & 0x4000)) {
        GV(u32, 0x800C3A1Cu) = 0x70;
        flag_set(EVENT_FLAGS, 0x27);
        GV(u16, EF_CUR + 0x1C) &= 0xBFFF;
    }
    u32 p = EF_CUR;
    u16 st = GV(u16, p + 0x2A);
    if ((s16)st == 1 && GV(u16, GV(u32, 0x800C3B44u) + 0x16) >= 0x23) {
        GV(u16, p + 0x2A) = (u16)(st + 1);
    } else {
        p = EF_CUR;
        st = GV(u16, p + 0x2A);
        if ((s16)st != 0) return;
        if (GV(u16, GV(u32, 0x800C3B44u) + 0x16) < 0x12) return;
        GV(u16, p + 0x2A) = (u16)(st + 1);
    }
    sound_at(6, 2);
}

/* 800F4758: script op (A0 = the script's thread): with its step clear,
 * byte +0x29 of every enemy record is cleared and the script goes on (+4);
 * 0 either way. */
void n_stage15_OpClearObjs(void) {
    const u32 th = A0;
    V0 = 0;
    if (GV(s16, th + 4) != 0) return;
    u32 p = g_enemies;
    for (s32 i = 0; i < GV(s32, 0x800AF530u);) {
        if (i) LOOP_POLL(0x800F4790u);
        i++;
        GV(u8, p + 0x29) = 0;
        p += 0x8C4;
    }
    GV(u32, th) += 4;
}

/* 800F47B4: script op, by its step: 0 starts the scene model over
 * (0x800A8FF0), rumbles (0xFF, 0x90, 5, 0xFFFF), stops sequence 0 and
 * plays sequence 1 (0x80062E78 = 1), sound 6/5, and counts on (1); 1, while
 * the model (its +0x1D4) is short of frame 0xC8, sound 6/5 every 60
 * frames (1), then rumbles (0xFF, 0x90, 5, 5) and the script goes on (+4,
 * 0). Any other step: 1. */
void n_stage15_OpTrainArrive(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x14, R[31]);
    const u32 in_s0 = R[16];
    const u32 th = A0;
    R[16] = th;
    const s32 step = GV(s16, th + 4);
    V0 = 1;
    if (step == 0) {
        gcall_ra(0x800F47F4u, 0x800925C4u, 0x800A8FF0u, A1, A2, A3);
        gcall_ra(0x800F4808u, 0x800731BCu, 0xFF, 0x90, 5, 0xFFFF);
        gcall_ra(0x800F4810u, 0x8001215Cu, 0, A1, A2, A3);   /* sound_SeqStop */
        GV(u16, 0x80062E78u) = 1;
        gcall_ra(0x800F4824u, 0x8001209Cu, 1, A1, A2, A3);   /* sound_SeqPlay */
        gcall_ra(0x800F4838u, 0x800805F4u, 6, 5, 0x7F, 0x7F);
        GV(u16, th + 0xA) = 0;
        GV(u16, th + 4) = (u16)(GV(u16, th + 4) + 1);
        V0 = 1;
    } else if (step == 1) {
        if (GV(u16, GV(u32, 0x800A8FF0u + 0x1D4) + 0x16) >= 0xC8) {
            gcall_ra(0x800F4878u, 0x800731BCu, 0xFF, 0x90, 5, 5);
            GV(u32, th) += 4;
            V0 = 0;
        } else {
            const u16 t = (u16)(GV(u16, th + 0xA) + 1);
            GV(u16, th + 0xA) = t;
            if ((s16)t >= 60) {
                GV(u16, th + 0xA) = 0;
                gcall_ra(0x800F48C8u, 0x800805F4u, 6, 5, 0x7F, 0x7F);
            }
            V0 = 1;
        }
    }
    R[16] = in_s0;
}

/* 800F48DC: script op: with its step clear, every enemy not out (+0x320
 * bit 0) is woken (+0x29 = 1), and the first four of them still short of
 * the line (x < 3041 or z < -10431 skip it) go to the places of the table
 * at 0x800F5200 (x, y, z, then the heading; 16 bytes each). The script
 * goes on (+4, 0); else 1. */
void n_stage15_OpPlaceEnemies(void) {
    const u32 th = A0;
    if (GV(s16, th + 4) != 0) { V0 = 1; return; }
    u32 p = g_enemies;
    s32 moved = 0;
    const u32 tab = 0x800F5200u;
    for (s32 i = 0; i < GV(s32, 0x800AF530u); i++, p += 0x8C4) {
        if (i) LOOP_POLL(0x800F49C0u);
        if (GV(u32, p + 0x320) & 1) continue;
        if (moved >= 4) continue;
        if (GV(s32, p + 0x198) >= 3041 && GV(s32, p + 0x1A0) >= -10431) {
            const u32 t = tab + (u32)moved * 0x10;
            GV(u32, p + 0x198) = GV(u32, t);
            GV(u32, p + 0x19C) = GV(u32, t + 4);
            GV(u32, p + 0x1A0) = GV(u32, t + 8);
            GV(u16, p + 0x1C6) = GV(u16, t + 0xC);
            moved++;
        }
        GV(u8, p + 0x29) = 1;
    }
    GV(u32, th) += 4;
    V0 = 0;
}

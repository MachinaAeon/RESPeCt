/* What the stage programs (STAGPROG overlays, loaded in the stage slot at
 * 0x800F2C50; stage s is overlay 15 + s) share: the game's flag banks and
 * the TEST-module functions their room hooks call, and the few routines
 * the overlays each carry a copy of (compiled into each overlay, same
 * instructions). Used by the stageNN.c files (stage22.c and stage23.c
 * keep their own definitions). */
#ifndef STAGPROG_H
#define STAGPROG_H

#include "game_vars.h"
#include "libgs.h"

/* ---- flags (bit banks; F_FLAG_* take the bank and a bit number) ---- */
#define EVENT_FLAGS      0x80062FC0u
#define FLAGS_2FA0       0x80062FA0u           /* the bank before EVENT_FLAGS */
#define FLAGS_2FE0       0x80062FE0u           /* the bank after EVENT_FLAGS */
#define ROOM_FLAGS       0x80062F60u
#define F_FLAG_TEST      0x8008F64Cu
#define F_FLAG_SET       0x8008F5F8u
#define F_FLAG_CLEAR     0x8008F620u

/* ---- stage state ---- */
#define g_room           GV(s32, 0x800B3F08)
#define g_roomIndex      GV(s32, 0x800B3E20)
#define ROOM_INFO        0x800B3D28u           /* room table, entry, enemy layout */
#define g_musicTrack     GV(s16, 0x80062E78)
#define g_eventBusy      GV(s32, 0x800BBB58)   /* an event (script) is running */
#define g_eventMode      GV(s32, 0x800BB19C)
#define g_weaponFiring   GV(s32, 0x800C3A20)   /* -1 while weapons 7/8 fire */
#define g_targetList     GV(u32, 0x800B60D4)   /* 0x14-byte records; +0x10 depth */
#define g_playerObj      GV(u32, 0x800AB52C)   /* the player's model record */
#define LIGHTS           0x800B60C8u           /* bytes at +0 and +8: room light levels */

/* ---- TEST functions ---- */
#define F_LINE_SIDE      0x8007C04Cu   /* (a, b, x, z): which side of line a-b */
#define F_MESSAGE        0x8008D390u   /* (a, b): room message / event */
#define F_EVENT_SCRIPT   0x8008D4BCu   /* (slot, script): start a script; 0 if none free */
#define F_MUSIC_PLAY     0x8001209Cu   /* (track) */
#define F_MUSIC_STOP     0x8001215Cu   /* (track) */
#define F_CLUT_ANIM      0x80092D44u   /* (x, y, n): copy VRAM row y+n (16 px) to row y */
#define F_SOUND_AT       0x800805F4u   /* (sound, bank, left, right) */
#define F_PAD_RUMBLE   0x800731BCu   /* (small level, large level, small frames, large frames): vibrate the DualShock (pad_Rumble) */
#define F_EN_DRAW        0x80099068u   /* (obj, a, b, c, mode on the stack) */
#define F_LOAD_SOUNDS    0x8009806Cu   /* (kind, buffer) */
#define F_MOVE_IMAGE     0x800356E0u   /* (rect, x, y) */
#define F_DRAW_SYNC      0x80035374u
#define SOUND_BUFFER     0x800C3E50u

static inline u32 flag_test(u32 bank, u32 bit) { return GCALL2(F_FLAG_TEST, bank, bit); }
static inline void flag_set(u32 bank, u32 bit) { GCALL2(F_FLAG_SET, bank, bit); }
static inline void clut_anim(u32 x, u32 y, s32 n) { GCALL3(F_CLUT_ANIM, x, y, (u32)n); }
static inline void sound_at(u32 sound, u32 bank) { GCALL4(F_SOUND_AT, sound, bank, 0x7F, 0x7F); }
static inline void screen_flash(void) { GCALL4(F_PAD_RUMBLE, 0xFF, 0xFF, 0x16, 9); }
/* Has the player crossed the line (a, a + 0x10)? The line test's result. */
static inline s32 player_line_side(u32 a, u32 b) {
    return (s32)GCALL4(F_LINE_SIDE, a, b, (u32)PLAYER_POS[0], (u32)PLAYER_POS[2]);
}
/* A 16-bit value as the original passes it after sll/sra 16. */
static inline s32 s16v(s32 x) { return (s16)x; }

/* Step a palette animation from a table of (frames, row) byte pairs,
 * ending with -1: the index (s8 at idx) moves on, wrapping at the end; the
 * timer (byte) gets the entry's frame count; row y+entry's row is copied
 * to row y. */
static inline void stage_ClutTableStep(u32 idx, u32 timer, u32 table, u32 x, u32 y) {
    u8 i = (u8)(GV(u8, idx) + 1);
    u32 e = table + (u32)((s32)(s8)i * 2);
    GV(u8, idx) = i;
    if (GV(s8, e) == -1) {
        GV(u8, idx) = 0;
        e = table;
    }
    GV(u8, timer) = GV(u8, e);
    clut_anim(x, y, GV(s8, e + 1));
}

/* Is the player not shooting this frame (1), by the pad type's rule: the
 * light gun (0x200000) shoots with the sight on screen, DualShock and
 * digital pads by the fire button; any other pad counts as shooting (0).
 * Weapons 7 and 8 go by their own firing state instead; for the others a
 * press of button 4 held from last frame (kept at lastButtons) also counts
 * as not shooting. */
static inline u32 stage_NotFiring(u32 lastButtons) {
    u32 t = g_padTypeBit, idle;
    if (t == 0x200000) {
        if (g_fireRequest == 0 || g_reticleX < 0) idle = 1;
        else idle = (u32)g_reticleY >> 31;
    } else if (t == 0x400000 || t == 0x80000) {
        idle = g_fireRequest == 0;
    } else {
        idle = 0;
    }
    s16 weapon = GV(s16, g_currentWeaponAddr);
    if (weapon < 9 && weapon >= 7) return g_weaponFiring == -1;
    if (GV(u16, lastButtons) & 4) idle = 1;
    GV(u16, lastButtons) = D_800AFCB0;
    return idle;
}

/* The breakable things' VRAM patch: a RECT on the game's stack. */
static inline void stage_Rect(u32 r, u16 x, u16 y, u16 w, u16 h) {
    GS(u16, r + 0) = x;
    GS(u16, r + 2) = y;
    GS(u16, r + 4) = w;
    GS(u16, r + 6) = h;
}

/* ---- the breakable things' "did the shot reach it" test (stage27_
 * TargetHit, stage23_TargetHit: the same code after each one's own reach
 * checks) ---- */
#define F_HITBOX_PROJECT 0x80070930u
#define F_HITBOX_RETICLE 0x80070CF4u
#define HIT_MARKS        0x800C3A20u           /* {panel (-1 ends), x, y, z, line}, 0x14 bytes */

/* Weapons 7 and 8: is there a hit mark on line `id` within the target's
 * height (s16 y0 +2, y1 +0xA)? Polls at the loop's branch (poll_pc). */
static inline u32 stage_HitMarkOn(u32 t, s32 id, u32 poll_pc) {
    u32 mk = HIT_MARKS;
    if (GV(s32, mk) == -1) return 0;
    for (;;) {
        if (GV(s32, mk + 0x10) == id) {
            s32 y = GV(s32, mk + 8);
            if (!(y < GV(s16, t + 2)) && !(GV(s16, t + 0xA) < y)) return 1;
        }
        mk += 0x14;
        if (GV(s32, mk) == -1) break;
        RT_POLL_NOSAVE(poll_pc);
    }
    return 0;
}

/* Is the reticle on one of the n * n * n boxes the target's box (s16 x0,
 * y0, z0, -, x1, y1, z1 from +0 of a copy of the 0x5C-byte record at
 * sp + 0x10) splits into? The copy loop polls at poll_copy, the three box
 * loops at poll_z, poll_y and poll_x. With y_from_z (stage24's copy), each
 * step in x puts the top back to the box's last z instead of its last y,
 * as that copy does. */
static inline u32 stage_ReticleOnBoxN(u32 sp, u32 t, s32 n, u32 poll_copy, u32 poll_z, u32 poll_y, u32 poll_x, int y_from_z) {
    const u32 box = sp + 0x10;
    for (u32 k = 0;; k += 0x10) {
        for (u32 j = 0; j < 0x10; j += 4) GS(u32, box + k + j) = GV(u32, t + k + j);
        if (k + 0x10 == 0x50) break;
        RT_POLL_NOSAVE(poll_copy);
    }
    for (u32 j = 0; j < 0xC; j += 4) GS(u32, box + 0x50 + j) = GV(u32, t + 0x50 + j);
    s32 dy = ((s16)GS(u16, box + 0xA) - (s16)GS(u16, box + 2) + n - 1) / n;
    s32 dz = ((s16)GS(u16, box + 0xC) - (s16)GS(u16, box + 4) + n - 1) / n;
    s32 dx = ((s16)GS(u16, box + 8) - (s16)GS(u16, box) + n - 1) / n;
    GS(u16, box + 0xA) = (u16)(GS(u16, box + 0xA) - dy * (n - 1));
    s16 y1 = (s16)GS(u16, box + 0xA);
    GS(u16, box + 0xC) = (u16)(GS(u16, box + 0xC) - dz * (n - 1));
    s16 z1 = (s16)GS(u16, box + 0xC);
    GS(u16, box + 8) = (u16)(GS(u16, box + 8) - dx * (n - 1));
    for (s32 ix = 0;;) {
        for (s32 iy = 0;;) {
            for (s32 iz = 0;;) {
                GCALL3(F_HITBOX_PROJECT, box, 0, 0);
                if (GCALL1(F_HITBOX_RETICLE, box)) return 1;
                if (dz == 0) break;
                iz++;
                u16 zz = GS(u16, box + 0xC);
                GS(u16, box + 4) = zz;
                GS(u16, box + 0xC) = (u16)(zz + dz);
                if (!(iz < n)) break;
                RT_POLL_NOSAVE(poll_z);
            }
            iy++;
            u16 yy = GS(u16, box + 0xA);
            GS(u16, box + 0xC) = (u16)z1;
            GS(u16, box + 2) = yy;
            GS(u16, box + 0xA) = (u16)(yy + dy);
            GS(u16, box + 4) = GV(u16, t + 4);
            if (!(iy < n)) break;
            RT_POLL_NOSAVE(poll_y);
        }
        if (dx == 0) break;
        ix++;
        u16 xx = GS(u16, box + 8);
        GS(u16, box + 0xA) = (u16)(y_from_z ? z1 : y1);
        GS(u16, box) = xx;
        GS(u16, box + 8) = (u16)(xx + dx);
        GS(u16, box + 2) = GV(u16, t + 2);
        if (!(ix < n)) break;
        RT_POLL_NOSAVE(poll_x);
    }
    return 0;
}

/* The 27 boxes (3 by 3 by 3): the copy loop polls at poll_pc, the box
 * loops at poll_pc + 0x114, + 0x13C and + 0x168. */
static inline u32 stage_ReticleOnBox(u32 sp, u32 t, u32 poll_pc) {
    return stage_ReticleOnBoxN(sp, t, 3, poll_pc, poll_pc + 0x114, poll_pc + 0x13C, poll_pc + 0x168, 0);
}

/* *result = is the player not shooting (stage_NotFiring with the stage's
 * last buttons); returns what the copies leave in $v0. */
static inline u32 stage_NotFiringResult(u32 res, u32 lastButtons) {
    GS(u32, res) = stage_NotFiring(lastButtons);
    s16 weapon = GV(s16, g_currentWeaponAddr);
    return (weapon < 9 && weapon >= 7) ? 1 : (u32)GV(u16, lastButtons);
}

/* The music check (each overlay's copy at fn: stage16 800F2DA4, stage30
 * 800F33E0, ...): the music back to track 0 when it was swapped (track 1
 * on) or the track wanted (0x80062E7C) isn't the one playing (0x8008FB40).
 * The original's $s0 and $s1 (and its return addresses, fn + 0x3C and
 * + 0x50) as it has them during the calls. stage_MusicCheckEx takes the
 * return addresses, and with ra_room0 first starts track 1 in room 0 (as
 * stage 17's copy does). */
static inline void stage_MusicCheckEx(u32 ra_which, u32 ra_play, u32 ra_room0) {
    FRAME(0x20);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, R[16]);
    const u32 in_s0 = R[16], in_s1 = R[17];
    if (ra_room0 && g_room == 0) gcall_ra(ra_room0, 0x8001209Cu, 1, A1, A2, A3);
    R[17] = 0x80060000u;
    if (g_musicTrack == 0) {
        R[16] = (u32)(s32)GV(s16, 0x80062E7Cu);
        const u32 v = gcall_ra(ra_which, 0x8008FB40u, GV(u32, 0x800B3D4Cu), GV(u32, 0x800B3CB8u), A2, A3);
        if (R[16] == v) goto out;
    }
    g_musicTrack = 0;
    gcall_ra(ra_play, 0x8001209Cu, 0, A1, A2, A3);
out:
    R[16] = in_s0;
    R[17] = in_s1;
}

static inline void stage_MusicCheck(u32 fn) { stage_MusicCheckEx(fn + 0x3C, fn + 0x50, 0); }

/* A model's parts (the room model at obj: count at +0x1D0, part pointers
 * from +0x1D4) set to their broken frames: frame f16 (+0x16) and f14
 * (+0x14), from `table` (byte n, n - 1) when given; +0xC from +0x1A,
 * +0xD to d. The loop polls at pc. */
static inline void stage_PartsSet(u32 obj, u32 table, u16 f16, u16 f14, u8 d, u32 poll_pc) {
    s32 n = GV(s32, obj + 0x1D0);
    if (n <= 0) return;
    for (s32 j = 0;;) {
        const u32 pp = obj + 0x1D4 + (u32)j * 4;
        GV(u32, obj + 0x274 + (u32)j * 4) = GV(u32, pp) + 0x18;
        GV(u16, GV(u32, pp) + 8) = 0xFFFF;
        if (table) {
            GV(u16, GV(u32, pp) + 0x16) = (u16)(GV(u8, table + (u32)j) - 1);
            GV(u16, GV(u32, pp) + 0x14) = GV(u8, table + (u32)j);
        } else {
            GV(u16, GV(u32, pp) + 0x16) = f16;
            GV(u16, GV(u32, pp) + 0x14) = f14;
        }
        GV(u16, GV(u32, pp) + 0xA) = 0xFFFF;
        { const u32 q = GV(u32, pp); GV(u8, q + 0xC) = GV(u8, q + 0x1A); }
        GV(u8, GV(u32, pp) + 0xD) = d;
        j++;
        if (!(j < n)) break;
        RT_POLL_NOSAVE(poll_pc);
    }
}

/* ---- the breakable things' reach tests (stage27, stage30: the same
 * code in each) ---- */
/* The room's collision lines: count (byte) and records (0x14 bytes: s32
 * x0, z0, x1, z1, depth). */
#define LINE_COUNT      GV(u8, 0x800B60D0)
#define LINE_LIST       GV(u32, 0x800B60D4)
#define EYE_POS         0x800A85D8u           /* where shots come from */
#define F_ROT_STEP      0x8006F7A8u           /* rot_Step (rot, out, n) */
#define F_SEGMENTS_CROSS_XZ 0x8007C290u

static inline s32 stage_sign(s32 x) { return mips_div(x, x < 0 ? -x : x); }

/* (target): room 5's extra test (stage27 800F37E4, stage30 800F3444): is
 * the way from the player to the middle of the target's edge (s16 x, z at +0/+4 and +8/+0xC) clear of the room's
 * lines (none crossing it from its far side)? 1 clear, 0 not. */
static inline void stage_Room5Clear(u32 poll_pc) {
    FRAME(0x80);
    u32 t = A0;
    const u32 p = sp + 0x10, m = sp + 0x20, a = sp + 0x30, b = sp + 0x40;
    GS(s32, sp + 0x14) = 0;
    GS(u32, p) = GV(u32, PLAYER_POS_ADDR);
    GS(u32, p + 8) = GV(u32, PLAYER_POS_ADDR + 8);
    GS(s32, m + 4) = 0;
    GS(s32, m) = (GV(s16, t) + GV(s16, t + 8)) >> 1;
    u32 line = LINE_LIST;
    u32 n = LINE_COUNT;
    GS(u32, sp + 0x50) = n;
    GS(s32, m + 8) = (GV(s16, t + 4) + GV(s16, t + 0xC)) >> 1;
    for (s32 k = 0; k < (s32)n;) {
        GS(u32, a) = GV(u32, line);
        GS(u32, a + 8) = GV(u32, line + 4);
        GS(u32, b) = GV(u32, line + 8);
        GS(u32, b + 8) = GV(u32, line + 0xC);
        s32 sp_ = (s32)GCALL4(F_LINE_SIDE, a, b, GS(u32, p), GS(u32, p + 8));
        s32 sm = (s32)GCALL4(F_LINE_SIDE, a, b, GS(u32, m), GS(u32, m + 8));
        s32 sa = (s32)GCALL4(F_LINE_SIDE, p, m, GS(u32, a), GS(u32, a + 8));
        s32 sb = (s32)GCALL4(F_LINE_SIDE, p, m, GS(u32, b), GS(u32, b + 8));
        s32 d1 = stage_sign(sp_), d2 = stage_sign(sm), d3 = stage_sign(sa), d4 = stage_sign(sb);
        if ((s32)((u32)d1 * (u32)d2) < 0 && (s32)((u32)d3 * (u32)d4) < 0 && sp_ <= 0) {
            V0 = 0;
            return;
        }
        k++;
        line += 0x14;
        if (!(k < (s32)GS(u32, sp + 0x50))) break;
        RT_POLL_NOSAVE(poll_pc);
    }
    V0 = 1;
}

/* (target) (stage27 800F39DC, stage30 800F363C): is the target's edge in
 * reach of the player: either of two rays from the player (yaw +0x155 and -0x155, 10000 units long)
 * crossing it, or its first end between them as seen from the player, or
 * its second end between them as seen from the eye (0x800A85D8). */
static inline void stage_InReach(void) {
    FRAME(0x70);
    u32 t = A0;
    const u32 rot = sp + 0x50, r1 = sp + 0x20, r2 = sp + 0x10, e1 = sp + 0x30, e2 = sp + 0x40;
    GS(u16, rot + 4) = 0;
    GS(u16, rot) = 0;
    GS(u16, rot + 2) = (u16)(GV(u16, g_player + 0x46) + 0x155);
    GCALL3(F_ROT_STEP, rot, r1, (u32)-0x64);
    GS(u32, r1) = GV(u32, PLAYER_POS_ADDR) + GS(u32, r1) * 100;
    GS(u32, r1 + 8) = GV(u32, PLAYER_POS_ADDR + 8) + GS(u32, r1 + 8) * 100;
    GS(u16, rot + 2) = (u16)(GS(u16, rot + 2) - 0x2AA);
    GCALL3(F_ROT_STEP, rot, r2, (u32)-0x64);
    GS(u32, r2) = GV(u32, PLAYER_POS_ADDR) + GS(u32, r2) * 100;
    GS(u32, r2 + 8) = GV(u32, PLAYER_POS_ADDR + 8) + GS(u32, r2 + 8) * 100;
    GS(s32, e1 + 4) = 0;
    GS(s32, e1) = GV(s16, t);
    GS(s32, e1 + 8) = GV(s16, t + 4);
    GS(s32, e2 + 4) = 0;
    GS(s32, e2) = GV(s16, t + 8);
    GS(s32, e2 + 8) = GV(s16, t + 0xC);
    u32 pos = PLAYER_POS_ADDR;
    if (GCALL4(F_SEGMENTS_CROSS_XZ, pos, r1, e1, e2)) { V0 = 1; return; }
    if (GCALL4(F_SEGMENTS_CROSS_XZ, pos, r2, e1, e2)) { V0 = 1; return; }
    u32 x = (u32)(s32)GV(s16, t), z = (u32)(s32)GV(s16, t + 4);
    if ((s32)GCALL4(F_LINE_SIDE, pos, r1, x, z) < 0 &&
        (s32)GCALL4(F_LINE_SIDE, pos, r2, x, z) > 0) { V0 = 1; return; }
    x = (u32)(s32)GV(s16, t + 8);
    z = (u32)(s32)GV(s16, t + 0xC);
    if ((s32)GCALL4(F_LINE_SIDE, EYE_POS, r1, x, z) < 0 &&
        (s32)GCALL4(F_LINE_SIDE, EYE_POS, r2, x, z) > 0) { V0 = 1; return; }
    V0 = 0;
}

/* (target, id) (stage27 800F3BE4, stage30 800F3844): did the shot reach
 * the breakable thing? With weapons 7 and 8: a hit mark on its line (id) within its height. Else:
 * in reach (and in room 5 with a clear way), and the reticle on one of
 * the 27 boxes its box (s16 x0, y0, z0, -, x1, y1, z1 from +0x10 of a
 * copy of the record) splits into, 3 by 3 by 3. 1 or 0. */
static inline void stage_TargetHit(u32 f_in_reach, u32 f_room5_clear, u32 poll_pc) {
    FRAME(0x98);
    u32 t = A0;
    s32 id = (s16)A1;
    s16 weapon = GV(s16, g_currentWeaponAddr);
    if (weapon < 9 && weapon >= 7) {
        V0 = stage_HitMarkOn(t, id, poll_pc + 0xBC);
        return;
    }
    if (GCALL1(f_in_reach, t) == 0) { V0 = 0; return; }
    if (g_room == 5 && GCALL1(f_room5_clear, t) == 0) { V0 = 0; return; }
    V0 = stage_ReticleOnBox(sp, t, poll_pc + 0x130);
}

/* The volume of a sound at x, y, z heard from the eye: (0xFF less the
 * distance less 1000 over 0x80062E08, at least 0) through 0x800122C4 into
 * the s16 left, right at out (each /64 for the callers). The point goes
 * on the stack at v. */
static inline void stage_DistVolume(u32 v, u32 out, s32 x, s32 y, s32 z) {
    GS(s32, v) = x;
    GS(s32, v + 4) = y;
    GS(s32, v + 8) = z;
    s32 d = (s16)GCALL2(0x8007BDDCu, EYE_POS, v);
    s32 q = mips_div(d - 1000, GV(s32, 0x80062E08u));
    if ((s16)q >= 0x100) q = 0xFF;
    GCALL3(0x800122C4u, 0, (u32)(s32)(s16)(0xFF - q), out);
}

/* n breakable things' 0x5C-byte records at dst built from their boxes
 * (0x10 bytes each from src), each with the depth at 0x800A89C0 + 0x16C
 * and the 0x20 bytes at 0x80065B90 at +0x10. The loop polls at pc. */
static inline void stage_TargetsBuild(u32 dst, u32 src, s32 n, u32 poll_pc) {
    for (s32 i = 0;;) {
        u32 d = dst + (u32)i * 0x5C, s = src + (u32)i * 0x10;
        for (u32 k = 0; k < 0x10; k += 4) GV(u32, d + k) = GV(u32, s + k);
        GV(u32, d + 0x30) = GV(u32, 0x800A89C0u + 0x16C);
        for (u32 k = 0; k < 0x20; k += 4) GV(u32, d + 0x10 + k) = GV(u32, 0x80065B90u + k);
        if (!(++i < n)) break;
        RT_POLL_NOSAVE(poll_pc);
    }
}

#endif

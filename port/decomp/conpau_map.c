/* The pause screen's map: opening it, and the picture map (the maps
 * that are one picture, 0x800B3D14 without its top bit). Checked against
 * the translation with input recordings that open both kinds of map.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

#define MP_HUD      MEM_R32(0x800C39A8u)          /* the sprite whose update is running */
#define MP_SPRITE(i) (0x800C09D8u + (u32)(i) * 0x44)
#define MP_ALLOC    0x80092E3Cu                   /* a free sprite's number, or -1 */
#define MP_IMAGE    0x800945B4u                   /* (sprite, picture record) */
#define MP_SOUND    0x800805F4u
#define MP_MAP      MEM_R32(0x800B3D14u)          /* the room's map record; top bit: a drawn map */
#define MP_Q        0x800CFE90u                   /* the picture map's view */

/* 800CD6C8: the picture map's file (its number the record's first word)
 * read to 0x800D28B0: its two tables copied to the work area
 * (0x800B3D54, and +0x900) and its picture uploaded (0x8006F370). */
void n_map_LoadPicture(void) {
    FRAME(0x28);
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x18, R[16]);
    const u32 buf = 0x800D28B0u;
    const u32 rec = MP_MAP | 0x80000000u;
    MEM_W32(sp + 0x10, buf);
    gcall_ss(0x800CD71Cu, 0x800115C0u, 0x800C3F24u, 0x80058578u, 0x800CF4CCu, (u32)(s32)(s16)MEM_R16(rec));
    gcall_ra(0x800CD744u, 0x80039888u, MEM_R32(0x800B3D54u), buf + MEM_R32(buf + 4),
             (u32)(s32)(s16)(MEM_R16(buf + 8) - MEM_R16(buf + 4)), R[7]);
    gcall_ra(0x800CD76Cu, 0x80039888u, MEM_R32(0x800B3D54u) + 0x900, buf + MEM_R32(buf + 8),
             (u32)(s32)(s16)(MEM_R16(buf + 0xC) - MEM_R16(buf + 8)), R[7]);
    gcall_ss(0x800CD778u, 0x8006F370u, buf + MEM_R32(buf + 0xC), R[5], R[6], R[7]);
}

/* 800CD50C: the drawn map's two arrows: sprites (their numbers to
 * 0x800CFDF8) with the picture 0x800A6050, placed left and right, their
 * rectangle by the pad (a light gun 0x800CF140, a pad 0x800CF150). */
void n_map_ArrowSprites(void) {
    FRAME(0x28);
    MEM_W32(sp + 0x1C, R[19]);
    MEM_W32(sp + 0x20, R[20]);
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    for (u32 i = 0; i < 2; i++) {
        const u32 r = gcall_ra(0x800CD53Cu, MP_ALLOC, R[4], R[5], R[6], R[7]);
        if ((s32)(s16)r != -1) {
            MEM_W16(0x800CFDF8u + i * 2, r);
            const u32 s = MP_SPRITE((s32)(s16)r);
            u32 t = 0x800A6050u;
            MEM_W16(s + 0x1C, MEM_R16(s + 0x1C) | 0x1100);
            gcall_ra(0x800CD5A0u, MP_IMAGE, s, t, R[6], R[7]);
            MEM_W16(s + 0x18, 0);
            MEM_W16(s + 0x12, 0xFF60);
            MEM_W16(s + 0x10, i == 0 ? 0xF740 : 0x8C0);
            const u32 pad = MEM_R32(0x80062E38u);
            if (pad == 0x200000) t = 0x800CF140u + i * 8;
            else if (pad == 0x400000 || pad == 0x80000) t = 0x800CF150u + i * 8;
            MEM_W16(s + 4, MEM_R16(s + 4) + MEM_R16(t));
            MEM_W16(s + 6, MEM_R16(s + 6) + MEM_R16(t + 2));
            MEM_W16(s + 8, MEM_R16(t + 4));
            MEM_W16(s + 0xA, MEM_R16(t + 6));
            if (i != 0) MEM_W16(s + 0x10, MEM_R16(s + 0x10) - (MEM_R16(s + 8) << 4));
            const u32 x = MEM_R16(s + 4);
            MEM_W32(s + 0x38, 0);
            MEM_W16(s + 0x1A, 0);
            MEM_W16(s + 0x22, x);
        }
        if (i + 1 < 2) LOOP_POLL(0x800CD6A0u);
    }
}

/* 800CC150: the pause menu's "Map" (sound 2). No map: sound 5 and back
 * to the menu (0x800C50A8). A drawn map: its sprite set up (0x800CC250),
 * the arrows, and the floor's model loaded; a picture map: its file, and
 * the sprite's update becomes the picture map's start (0x800CDBC8). */
void n_map_Open(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x14, R[17]);
    u32 h = MP_HUD;
    MEM_W16(0x800C09D4u, 0x1000);
    MEM_W16(h + 0x1C, MEM_R16(h + 0x1C) | 0x1000);
    gcall_ra(0x800CC198u, MP_SOUND, 0, 2, 0x7F, 0x7F);
    const u32 m = MP_MAP;
    if (m == 0) {
        gcall_ra(0x800CC1BCu, MP_SOUND, 0, 5, 0x7F, 0x7F);
        MEM_W16(0x800C09D4u, 0x40);
        MEM_W32(MP_HUD + 0x3C, 0x800C50A8u);
    } else if ((s32)m < 0) {
        gcall_ra(0x800CC1E4u, 0x800CC250u, 0, R[5], R[6], R[7]);
        h = MP_HUD;
        const u32 floor = MEM_R16(h + 0x22);
        MEM_W16(h + 0x2C, 0);
        MEM_W16(h + 0x24, floor);
        gcall_ra(0x800CC1FCu, 0x800CD50Cu, R[4], R[5], R[6], R[7]);
        gcall_ss(0x800CC210u, 0x800CC8F4u, (u32)(s32)(s16)MEM_R16(MP_HUD + 0x24), R[5], R[6], R[7]);
    } else {
        MEM_W16(0x800CFE00u, 1);
        gcall_ra(0x800CC224u, 0x800CD6C8u, 0, R[5], R[6], R[7]);
        const u32 hh = MP_HUD;
        MEM_W16(0x800CFE00u, 1);
        MEM_W32(hh + 0x3C, 0x800CDBC8u);
    }
}

/* 800CD928: the picture map's tiles: for both frames' primitives
 * (view +0x7C), every cell a textured quad, its 16x16 texture the one
 * the cell's number (the grid 0x800CFE78 +0x14, its width +0) picks in
 * the table (+0x10). */
void n_map_PictureTiles(void) {
    FRAME(0x50);
    MEM_W32(sp + 0x4C, R[31]);
    MEM_W32(sp + 0x48, R[30]);
    MEM_W32(sp + 0x44, R[23]);
    MEM_W32(sp + 0x40, R[22]);
    MEM_W32(sp + 0x3C, R[21]);
    MEM_W32(sp + 0x38, R[20]);
    MEM_W32(sp + 0x34, R[19]);
    MEM_W32(sp + 0x30, R[18]);
    MEM_W32(sp + 0x2C, R[17]);
    MEM_W32(sp + 0x28, R[16]);
    const u32 uvs = MEM_R32(0x800CFE78u + 0x10), width = MEM_R32(0x800CFE78u), grid = MEM_R32(0x800CFE78u + 0x14);
    const s32 cols = (s32)MEM_R32(MP_Q + 0x14) - 1, rows = (s32)MEM_R32(MP_Q + 0x10) - 1;
    MEM_W32(sp + 0x18, uvs);
    MEM_W32(sp + 0x20, width);
    MEM_W32(sp + 0x1C, grid);
    MEM_W32(sp + 0x10, (u32)rows);
    for (u32 f = 0; f < 2; f++) {
        const u32 prims = MEM_R32(MP_Q + 0x7C + f * 4);
        MEM_W32(sp + 0x14, prims);
        u32 at = 0, cell = 0;
        for (s32 r = 0; r < rows; r++) {
            for (s32 c = 0; c < cols; c++) {
                const u32 p = prims + (at + (u32)c) * 0x28;
                const u32 e = uvs + (MEM_R16(grid + ((cell + (u32)c) << 1)) << 3);
                const u32 u = MEM_R8(e), v = MEM_R8(e + 1);
                gcall_ra(0x800CDA18u, 0x800382C8u, p, R[5], R[6], R[7]);
                gcall_ra(0x800CDA24u, 0x80038278u, p, 1, R[6], R[7]);
                MEM_W16(p + 0x16, gcall_ra(0x800CDA38u, 0x80038188u, 1, 0, 0x200, 0));
                MEM_W16(p + 0xE, gcall_ra(0x800CDA48u, 0x800381C8u, 0x140, 0x1EF, R[6], R[7]));
                MEM_W8(p + 0xD, v); MEM_W8(p + 0x15, v);
                MEM_W8(p + 0x14, u + 0xF); MEM_W8(p + 0x24, u + 0xF);
                MEM_W8(p + 0xC, u); MEM_W8(p + 0x1C, u);
                MEM_W8(p + 0x1D, v + 0xF); MEM_W8(p + 0x25, v + 0xF);
                if (c + 1 < cols) LOOP_POLL(0x800CDA74u);
            }
            cell += width;
            at += (u32)cols;
            if (r + 1 < rows) LOOP_POLL(0x800CDA94u);
        }
        if (f + 1 < 2) LOOP_POLL(0x800CDAA4u);
    }
}

/* 800CE5D0: the picture map's view (+0x5C, +0x60) a step (0x800CFE08,
 * 0x800CFE0A) toward where it is going (+0x6C, +0x70), not past it.
 * Returns 4 once there (one less for each way it still moved). */
void n_map_PictureScroll(void) {
    s32 n = 4;
    for (u32 k = 0; k < 2; k++) {
        const u32 at = MP_Q + 0x5C + k * 4, to_at = MP_Q + 0x6C + k * 4;
        const s32 step = (s16)MEM_R16(0x800CFE08u + k * 2);
        s32 v = (s32)MEM_R32(at);
        const s32 to = (s32)MEM_R32(to_at);
        if (v < to) {
            v += step;
            MEM_W32(at, (u32)v);
            if (to < v) MEM_W32(at, (u32)to); else n--;
        } else if (to < v) {
            v -= step;
            MEM_W32(at, (u32)v);
            if (v < to) MEM_W32(at, (u32)to); else n--;
        }
    }
    V0 = (u32)n;
}

/* 800CE72C: the picture map's "you are here" arrow: the quad 0x800CF644
 * turned by the player's facing (0x800A8606) at the place (0x800CFE0C,
 * 0x800CFE10) into this frame's primitive (0x800CFE28), its palette
 * cycling through five (the sprite's +0x28, from +0x2A), and drawn. */
void n_map_PictureArrow(void) {
    FRAME(0x68);
    MEM_W32(sp + 0x58, R[18]);
    MEM_W32(sp + 0x60, R[31]);
    MEM_W32(sp + 0x5C, R[19]);
    MEM_W32(sp + 0x54, R[17]);
    MEM_W32(sp + 0x50, R[16]);
    const u32 x = MEM_R16(0x800CFE0Cu), y = MEM_R16(0x800CFE10u);
    const u32 ot = (MEM_R8(0x80062D1Cu) << 13) + 0x800AB530u;
    MEM_W16(sp + 0x34, 0);
    MEM_W16(sp + 0x38, 0);
    MEM_W16(sp + 0x3A, 0);
    MEM_W16(sp + 0x44, 0);
    MEM_W16(sp + 0x30, x);
    MEM_W16(sp + 0x40, x);
    MEM_W16(sp + 0x32, y);
    MEM_W16(sp + 0x3C, MEM_R16(0x800A8606u));
    MEM_W16(sp + 0x42, y);
    gcall_ra(0x800CE7ACu, 0x8002A928u, sp + 0x40, sp + 0x48, 0, 0);
    gcall_ra(0x800CE7B4u, 0x8002A468u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CE7C4u, 0x8002A958u, sp + 0x30, sp + 0x24, 0, R[7]);
    gcall_ra(0x800CE7D0u, 0x8002AA68u, sp + 0x38, sp + 0x10, R[6], R[7]);
    gcall_ra(0x800CE7D8u, 0x8002A778u, sp + 0x10, R[5], R[6], R[7]);
    gcall_ra(0x800CE7E0u, 0x8002A7A8u, sp + 0x10, R[5], R[6], R[7]);
    for (u32 k = 0; k < 4; k++)
        gcall_ra(0x800CE810u + k * 0x28, 0x8002A928u, 0x800CF644u + k * 8,
                 MEM_R8(0x80062D1Cu) * 0x28 + 0x800CFE30u + k * 8, 0, 0);
    u32 h = MP_HUD;
    const u32 c = MEM_R16(h + 0x28) + 1;
    MEM_W16(h + 0x28, c);
    if (!((s32)(s16)c < 5)) MEM_W16(h + 0x28, 0);
    h = MP_HUD;
    const u32 clut = gcall_ra(0x800CE8D8u, 0x800381C8u, 0x1A0,
                              (u32)((s32)(s16)MEM_R16(h + 0x28) + (s32)(s16)MEM_R16(h + 0x2A)), R[6], R[7]);
    const u32 p = MEM_R8(0x80062D1Cu) * 0x28 + 0x800CFE28u;
    MEM_W16(p + 0xE, clut);
    gcall_ra(0x800CE8FCu, 0x800381E8u, ot, p, R[6], R[7]);
    gcall_ra(0x800CE904u, 0x8002A50Cu, R[4], R[5], R[6], R[7]);
}

/* 800CEC08: where the player is on the picture map: the room's entry in
 * the map record's list (+4, 0x20 each, the room 0x800B3F08) gives the
 * way the room lies on the picture (+0x14, 0-4), its corner in the world
 * (+4, +8) and on the picture (+0xC, +0x10); the place (world units to
 * 1/250) to 0x800CFE0C/0x800CFE10, then the view centred (0x800CE438). */
void n_map_PictureWhere(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    const u32 room = MEM_R32(0x800B3F08u);
    u32 e = MEM_R32((MP_MAP | 0x80000000u) + 4);
    if (MEM_R32(e) != room) {
        e += 0x20;
        for (;;) {
            const u32 v = MEM_R32(e);
            e += 0x20;
            if (v == room) break;
            LOOP_POLL(0x800CEC48u);
        }
        e -= 0x20;
    }
    MEM_W16(0x800CFF20u, MEM_R16(e + 0x1C));
    MEM_W16(0x800CFE26u, MEM_R16(e + 0x18));
    const u32 way = MEM_R32(e + 0x14);
    u32 a = R[5], b = R[4];
    if (way < 5) {
        const u32 px = MEM_R32(0x800A85D8u), pz = MEM_R32(0x800A85E0u);
        const u32 ex = MEM_R32(e + 4), ez = MEM_R32(e + 8);
        const u32 to = MEM_R32(0x800C3F44u + (way << 2));
        LOOP_POLL(0x800CEC90u);
        switch (to) {
        case 0x800CEC98u: a = px - ex; b = ez - pz; break;
        case 0x800CECB8u: a = ez - pz; b = ex - px; break;
        case 0x800CECD8u: a = px - ex; b = pz - ez; break;
        case 0x800CECF0u: a = pz - ez; b = px - ex; break;
        case 0x800CED10u: a = ex - px; b = pz - ez; break;
        default: rt_badjump(0x800CEC90u, to); return;
        }
    }
    MEM_W32(0x800CFE0Cu, (u32)((s32)(a << 3) / 2000) + MEM_R32(e + 0xC));
    MEM_W32(0x800CFE10u, (u32)((s32)(b << 3) / 2000) + MEM_R32(e + 0x10));
    gcall_ra(0x800CED90u, 0x800CE438u, R[4], R[5], R[6], R[7]);
}

/* a sprite for the picture map, or 0 when none is free */
static u32 mp_sprite(u32 ra) {
    const s32 r = (s16)gcall_ra(ra, MP_ALLOC, R[4], R[5], R[6], R[7]);
    return r == -1 ? 0 : MP_SPRITE(r);
}

/* 800CDBC8: the picture map's start (the map sprite's update once the
 * file is in): the screen cleared (the rectangle 0x800C3F3C) with the
 * display off, the projection set (centre 160,120, distance 0x200), the
 * map's tables, view and tiles prepared and the view put on the player;
 * the sprite's update becomes the map's own (0x800CE200). Then its
 * sprites: the arrow (0x800CDADC), the two labels (0x800CF5F4,
 * 0x800CF608; update 0x800CE1A4), each run once as the current sprite,
 * and the two pictures 0x800CF61C and 0x800CF630. */
void n_map_PictureStart(void) {
    FRAME(0x38);
    MEM_W32(sp + 0x24, R[17]);
    MEM_W32(sp + 0x30, R[20]);
    MEM_W32(sp + 0x34, R[31]);
    MEM_W32(sp + 0x2C, R[19]);
    MEM_W32(sp + 0x28, R[18]);
    MEM_W32(sp + 0x20, R[16]);
    const u32 self = MP_HUD;
    MEM_W32(sp + 0x18, MEM_R32(0x800C3F3Cu));
    MEM_W32(sp + 0x1C, MEM_R32(0x800C3F40u));
    MEM_W16(0x800CFE24u, 0);
    gcall_ra(0x800CDC24u, 0x800352DCu, 0, R[5], R[6], R[7]);
    gcall_ss(0x800CDC38u, 0x800354F8u, sp + 0x18, 0, 0, 0);
    gcall_ss(0x800CDC40u, 0x80035374u, 0, R[5], R[6], R[7]);
    {
        const u32 h = MP_HUD;
        MEM_W16(0x800C09D4u, 0x1000);
        MEM_W16(h + 0x1C, MEM_R16(h + 0x1C) | 0x1000);
    }
    gcall_ra(0x800CDC60u, 0x8002A350u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CDC6Cu, 0x8002A8F8u, 0xA0, 0x78, R[6], R[7]);
    gcall_ra(0x800CDC74u, 0x8002A918u, 0x200, R[5], R[6], R[7]);
    MEM_W32(sp + 0x10, 0);
    gcall_ra(0x800CDC8Cu, 0x8002C7C8u, 0x140, 0xF0, 4, 1);
    gcall_ra(0x800CDC94u, 0x800CDBA8u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CDCA0u, 0x800CD80Cu, 0x800CFE78u, R[5], R[6], R[7]);
    gcall_ra(0x800CDCACu, 0x800CD78Cu, MP_Q, R[5], R[6], R[7]);
    gcall_ra(0x800CDCB4u, 0x800CD860u, MP_Q, R[5], R[6], R[7]);
    gcall_ra(0x800CDCBCu, 0x800CD928u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CDCC4u, 0x800CD8A0u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CDCCCu, 0x800CEC08u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CDCD4u, 0x800CE920u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CDCDCu, 0x800CE6F8u, R[4], R[5], R[6], R[7]);
    MEM_W32(MP_HUD + 0x3C, 0x800CE200u);
    u32 s = mp_sprite(0x800CDCF0u);
    if (s) {
        MEM_W32(s + 0x3C, 0x800CDADCu);
        MEM_W16(s + 0x1C, 0x1000);
        MEM_W16(s + 0x28, 0);
        MEM_W16(s + 0x2A, 0x1E3);
        MEM_W32(0x800C39A8u, s);
        gcall_ra(0x800CDD3Cu, 0x800CDADCu, 0x800CDADCu, R[5], R[6], R[7]);
    }
    for (u32 k = 0; k < 2; k++) {
        s = mp_sprite(k ? 0x800CDDC0u : 0x800CDD44u);
        if (!s) continue;
        MEM_W16(s + 0x1C, 0x1004);
        gcall_ra(k ? 0x800CDDFCu : 0x800CDD80u, MP_IMAGE, s, k ? 0x800CF608u : 0x800CF5F4u, R[6], R[7]);
        MEM_W16(s + 0x10, k ? 0x1000 : 0x100);
        MEM_W32(s + 0x3C, 0x800CE1A4u);
        const u32 y = MEM_R16(s + 6);
        MEM_W16(s + 0x22, k);
        MEM_W16(s + 0x12, 0x780);
        MEM_W16(s + 0x18, 0);
        MEM_W32(0x800C39A8u, s);
        MEM_W16(s + 0x24, y);
        gcall_ra(k ? 0x800CDE34u : 0x800CDDB8u, 0x800CE1A4u, 0x800CE1A4u, R[5], R[6], R[7]);
    }
    for (u32 k = 0; k < 2; k++) {
        s = mp_sprite(k ? 0x800CDE9Cu : 0x800CDE3Cu);
        if (!s) continue;
        MEM_W16(s + 0x1C, 0x1084);
        gcall_ra(k ? 0x800CDED8u : 0x800CDE78u, MP_IMAGE, s, k ? 0x800CF630u : 0x800CF61Cu, R[6], R[7]);
        MEM_W16(s + 4, k ? 0xA0 : 0xE0);
        MEM_W16(s + 0x10, k ? 0x300 : 0xF00);
        MEM_W16(s + 0x12, 0x100);
        MEM_W16(s + 0x18, 0);
    }
    MEM_W32(0x800C39A8u, self);
    gcall_ra(0x800CDF00u, 0x800352DCu, 1, R[5], R[6], R[7]);
}

/* The streamed scenery of stages 1, 5 and 6 (TEST overlay): the stage's
 * area record (pointer at 0x800A89B0: +0 the areas' quads, 32 bytes each;
 * +4 the first area, +5 the last, +6 how many blocks are kept, +7 a
 * block's size in sectors) splits the walk into areas, each with a block
 * of the stage's file holding its models. The blocks around the player's
 * area are kept in slots from the rooms' window (g_room_win_base, the
 * PS1's 0x80108000 unless mods moved it; see modfs.c), their objects in
 * the room object pool; as the player walks into the next area, the far
 * block is replaced by streaming the next one from the disc.
 *
 * State: 0x800BCFB8 (+0 the last slot, +1, +3 the streaming slot, +4..+0xC
 * the player's last position inside an area), 0x800BCFC8 (6 bytes a
 * block: s16 area, u8 slot, the objects' indices), 0x800BBD18 (the two
 * streaming slots, 0x950 bytes each: s16 area, u8 slot, u8 state 0 idle,
 * 1 reading, 2 read), 0x800BD010 set when the player was put back.
 *
 * The block swaps as the player crosses into the next area or the one
 * before (80091554, 80091938, and what they call) stay translated: the
 * test scenarios don't walk from one area into the next.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "game_vars.h"
#include "poll.h"
void n_scenery_SetArea(void);
void n_scenery_Stream(void);

void n_scenery_Init(void);
void n_scenery_Frame(void);
void n_scenery_InArea(void);
void n_scenery_Stream(void);

#define AREA_REC         GV(u32, 0x800A89B0)
#define g_curArea        GV(s32, 0x800A8614)
#define STATE            0x800BCFB8u
#define BLOCKS           0x800BCFC8u
#define STREAMS          0x800BBD18u
#define STREAM_SIZE      0x950u
#define OBJECTS          0x800A89C0u
#define OBJECT_SIZE      0x318u
#define OBJ_TEMPLATE     0x800B3FB8u           /* a room object's template */
#define F_LOAD_FILE      0x800115C0u
#define F_OBJ_ALLOC      0x8009256Cu           /* room_AllocObject */
#define F_MODEL_INIT     0x8006E304u
#define F_COORD_MATRIX   0x8006F69Cu
#define g_fileDir        GV(u32, 0x800BD018)   /* the stage's file: directory, name, sector table */
#define g_fileName       GV(u32, 0x800BD01C)
#define g_fileSectors    GV(u32, 0x800BD020)

/* 80090DC4: the scenery set up for the area the player starts in
 * (0x800A8614): the kept blocks around it (from the first area on, or
 * ending at the last, else centred), each read into its slot and its
 * models made room objects; the two streaming slots aimed at the areas
 * just outside; the room's memory end (0x800B3D54) past the slots. */
void n_scenery_Init(void) {
    FRAME(0x48);
    u32 rec = AREA_REC;
    const s32 cur = g_curArea;
    const u16 cur16 = GV(u16, 0x800A8614);
    u32 base = g_room_win_base;
    u16 first, last;
    if ((u32)cur == GV(u8, rec + 4)) {
        const u16 v = (u16)(cur16 + GV(u8, rec + 6));
        GV(u16, STREAMS + STREAM_SIZE) = 0xFFFF;
        last = (u16)(v - 1);
        first = cur16;
        GV(u16, STREAMS) = v;
    } else if ((u32)cur == GV(u8, rec + 5)) {
        last = cur16;
        GV(u16, STREAMS) = 0xFFFF;
        const u16 v = (u16)(last - GV(u8, rec + 6));
        first = (u16)(v + 1);
        GV(u16, STREAMS + STREAM_SIZE) = v;
    } else {
        const u32 h = GV(u8, rec + 6) >> 1;
        last = (u16)(cur16 + h);
        first = (u16)(cur16 - h);
        GV(u16, STREAMS) = (u16)(last + 1);
        GV(u16, STREAMS + STREAM_SIZE) = (u16)(first - 1);
    }
    u32 area = first;
    s32 slot = 0;
    GV(u8, STATE + 1) = 0;
    GV(u8, STATE) = (u8)(GV(u8, AREA_REC + 6) - 1);
    while (!((s16)last < (s16)area)) {
        GS(u32, sp + 0x10) = base;             /* argument 5: destination */
        GCALL4(F_LOAD_FILE, g_fileDir, g_fileName, g_fileSectors, (u32)(s32)(s16)area);
        const u32 blk = BLOCKS + (u32)((s32)(s16)slot * 6);
        GV(u16, blk) = (u16)area;
        GV(u8, blk + 2) = (u8)slot;
        GV(u8, blk + 3) = 0xFF;
        GV(u8, blk + 4) = 0xFF;
        GV(u8, blk + 5) = 0xFF;
        const s32 n = GV(s32, base) - 1;
        u32 kinds = base + GV(u32, base + 4);
        for (s32 m = 0; m < n;) {
            const u32 k = GCALL0(F_OBJ_ALLOC);
            GV(u8, blk + (u32)m + 3) = (u8)k;
            const u32 o = OBJECTS + (u32)((s32)(s16)k * OBJECT_SIZE);
            for (u32 q = 0;; q += 0x10) {
                for (u32 j = 0; j < 0x10; j += 4) GV(u32, o + q + j) = GV(u32, OBJ_TEMPLATE + q + j);
                if (q + 0x10 == 0x310) break;
                LOOP_POLL(0x80090FF0u);
            }
            GV(u32, o + 0x310) = GV(u32, OBJ_TEMPLATE + 0x310);
            GV(u32, o + 0x314) = GV(u32, OBJ_TEMPLATE + 0x314);
            GCALL3(F_MODEL_INIT, 0, base + GV(u32, base + (u32)m * 4 + 8), o);
            GV(s32, o + 0x170) = 0x1000;
            GV(s32, o + 0x174) = 0x1000;
            GV(s32, o + 0x178) = 0x1000;
            GCALL2(F_COORD_MATRIX, o + 0x180, o + 0x170);
            const u8 kind = GV(u8, kinds);
            kinds += 2;
            GV(s32, o + 0x314) = (s16)area;
            GV(u8, o + 0x2A) = kind;
            if (GV(u8, o + 0x28) != 0) {
                for (s16 p = 0;;) {
                    GV(u8, o + (u32)(s32)p) = 1;
                    p = (s16)(p + 1);
                    if (!(p < (s32)GV(u8, o + 0x28))) break;
                    LOOP_POLL(0x80091090u);
                }
            }
            m++;
            if (!(m < n)) break;
            LOOP_POLL(0x800910A4u);
        }
        area++;
        slot++;
        base += (u32)GV(u8, AREA_REC + 7) << 11;
    }
    for (s32 i = 0;;) {
        const u32 s = STREAMS + (u32)i * STREAM_SIZE;
        GV(u8, s + 2) = (u8)slot;
        slot++;
        GV(u8, s + 3) = 0;
        GV(u8, s + 4) = 0;
        GV(u8, s + 5) = 0xFF;
        GV(u8, s + 6) = 0xFF;
        GV(u8, s + 7) = 0xFF;
        if (!(++i < 2)) break;
        LOOP_POLL(0x8009114Cu);
    }
    GV(u8, 0x800BCFBB) = 0;
    rec = AREA_REC;
    GV(u16, 0x800BD010) = 1;
    GV(u32, 0x800B3D54) = (u32)GV(u8, rec + 7) * (((u32)GV(u8, rec + 6) + 2) << 11) + g_room_win_base;
}

/* 80091E10: the streaming slot's step: idle with an area to read: its
 * block's read started into its slot (state 1); reading: when the drive
 * is free (0x80014B14), finished (state 2); read (or no area, for slot
 * 0): 0x800BCFBB set (slot 0) or the next slot (no area). */
void n_scenery_Stream(void) {
    FRAME(0x28);
    const s32 k = (s8)GV(u8, STATE + 3);
    const u32 s = STREAMS + (u32)(k * (s32)STREAM_SIZE);
    const s8 st = (s8)GV(u8, s + 4);
    if (st == 1) {
        if (GCALL1(0x80014B14u, 0x40) != 0) return;
        GCALL1(0x80015AE8u, 0);
        GV(u8, s + 4) = 2;
    } else if (st == 0) {
        const s32 f = GV(s16, s);
        if (f < 0) {
            if (k == 0) GV(u8, STATE + 3) = (u8)(k + 1);
            return;
        }
        const u32 dest = (u32)GV(u8, AREA_REC + 7) * (u32)((s32)(s8)GV(u8, s + 2) << 11) + g_room_win_base;
        const u32 v = GCALL1(0x80029F0Cu, g_fileName);
        const u32 pos = GCALL2(0x80029E08u, v + GV(u32, g_fileSectors + (u32)f * 4), 0x80062F44u);
        const u32 t = (u32)f * 4 + g_fileSectors;
        GCALL3(0x80015D44u, dest, GV(u32, t + 4) - GV(u32, t), pos);
        GV(u8, s + 4) = 1;
        return;
    } else if (st != 2) {
        return;
    }
    if (k != 0) return;
    GV(u8, 0x800BCFBB) = 1;
}

/* 800914DC (area): is the player inside area `area` (its quad from the
 * area record; areas outside first..last: no)? 1 or 0. */
void n_scenery_InArea(void) {
    FRAME(0x18);
    const u32 rec = AREA_REC;
    const s32 a = (s32)A0;
    const s32 lo = GV(u8, rec + 4);
    if (a < lo || (s32)GV(u8, rec + 5) < a) { V0 = 0; return; }
    V0 = (u32)(s32)(s16)GCALL3(0x800926FCu, (u32)PLAYER_POS[0], (u32)PLAYER_POS[2],
                                GV(u32, rec) + (u32)((a - lo) << 5));
}

/* 800911CC: every frame (stages 1, 5, 6): with 0x800AF56A set, the
 * camera's height (0x800B3EF8) eased toward the player's (0x800B4B9C),
 * an eighth at a time unless the player stood still; the streaming step;
 * then the player's area: still inside, its position kept; in the next
 * or the one before, that block swapped in (80091554, 80091938) and the
 * position kept unless that failed; outside all, put back to the last
 * position. */
void n_scenery_Frame(void) {
    FRAME(0x20);
    if (GV(s16, 0x800AF56A) != 0) {
        const s32 h = -(s32)GV(s16, 0x800B4B9C);
        s32 d = ((s32)((u32)h * 375u) >> 9) - (GV(s32, 0x800B3EF8) - 0x1F4);
        if (!(GV(s32, g_player + 0x1C) == GV(s16, 0x800B4D6A) &&
              GV(s32, g_player + 0x18) == GV(s32, STATE + 4) &&
              GV(s32, g_player + 0x20) == GV(s32, STATE + 0xC))) {
            d >>= 3;
            GV(s32, 0x800A85DC) = GV(s16, 0x800B4D6A);
        }
        GV(s32, 0x800B3EF8) += d;
    }
    GCALL0(0x80091E10u);
    const s32 cur = g_curArea;
    if (GCALL1(0x800914DCu, (u32)cur) == 0) {
        u32 r;
        if (GCALL1(0x800914DCu, (u32)(cur + 1)) != 0) {
            r = GCALL1(0x80091554u, (u32)(cur + 1));
        } else if (GCALL1(0x800914DCu, (u32)(cur - 1)) != 0) {
            r = GCALL1(0x80091938u, (u32)(cur - 1));
        } else {
            GV(u32, g_player + 0x18) = GV(u32, STATE + 4);
            GV(u32, g_player + 0x1C) = GV(u32, STATE + 8);
            GV(u32, g_player + 0x20) = GV(u32, STATE + 0xC);
            return;
        }
        if (r != 0) return;
        GV(u16, 0x800BD010) = 1;
    }
    GV(u32, STATE + 4) = GV(u32, g_player + 0x18);
    GV(u32, STATE + 8) = GV(u32, g_player + 0x1C);
    GV(u32, STATE + 0xC) = GV(u32, g_player + 0x20);
}

/* 80091554 (area): the player moved to area `area`: unless it is inside
 * the streamed window (1 returned), the stream's objects swapped: the
 * last block's hidden ones shown again, the coming block's marked (+0x2B
 * | 4); a pending block (+3) is taken as it is, else the stream is
 * finished (scenery_Stream until +4 is 2) and the block loaded
 * (0x80091F98) from the area's data; the block table updated and the
 * next stream started (0x80091D08). */
void n_scenery_SetArea(void) {
    FRAME(0x30);
    const s32 area = (s32)A0;
    const u32 prev = (u32)g_curArea;
    g_curArea = area;
    GV(u32, 0x800B3D44) = prev;
    const u32 a = AREA_REC;
    const u32 half = (u32)GV(u8, a + 6) >> 1;
    const s32 lo = (s32)(GV(u8, a + 5) - half);
    const s32 hi = (s32)(half + GV(u8, a + 4));
    if (!(hi < area) || lo < area) { V0 = 1; return; }
    const u32 S = STREAMS;
    for (s32 k = 0;; ) {
        const s32 j = GV(s8, S + 0x955 + (u32)k);
        if (j != -1) {
            GV(u8, OBJECTS + (u32)j * OBJECT_SIZE + 0x2B) = 1;
            GV(u8, S + 0x955 + (u32)k) = 0xFF;
        }
        k++;
        if (!(k < 3)) break;
        LOOP_POLL(0x80091634u);
    }
    const u32 B = BLOCKS;
    const s32 keep = GV(s8, S + 0x952);
    const s32 cur = GV(s8, STATE + 1);
    const u32 r = B + (u32)cur * 6;
    GV(u16, S + 0x950) = GV(u16, r);
    const u8 v = GV(u8, r + 2);
    GV(u8, S + 0x954) = 2;
    GV(u8, S + 0x953) = 1;
    GV(u8, S + 0x952) = v;
    for (s32 k = 0;; ) {
        const s32 j = GV(s8, r + 3 + (u32)k);
        if (j != -1) {
            GV(u8, S + 0x955 + (u32)k) = (u8)j;
            GV(u8, OBJECTS + (u32)j * OBJECT_SIZE + 0x2B) |= 4;
        }
        k++;
        if (!(k < 3)) break;
        LOOP_POLL(0x80091724u);
    }
    GV(u8, r + 3) = 0xFF;
    GV(u8, r + 4) = 0xFF;
    GV(u8, r + 5) = 0xFF;
    if (GV(s8, S + 3) != 0) {
        for (s32 k = 0;; ) {
            const s32 j = GV(s8, S + 5 + (u32)k);
            if (j != -1) {
                GV(u8, r + 3 + (u32)k) = GV(u8, S + 5 + (u32)k);
                GV(u8, OBJECTS + (u32)j * OBJECT_SIZE + 0x2B) &= 0xFB;
                GV(u8, S + 5 + (u32)k) = 0xFF;
            }
            k++;
            if (!(k < 3)) break;
            LOOP_POLL(0x800917F8u);
        }
    } else {
        if (GV(s8, S + 4) != 2) {
            for (;; ) {
                n_scenery_Stream();
                if (GV(s8, S + 4) == 2) break;
                LOOP_POLL(0x8009182Cu);
            }
        }
        const u32 off = (u32)GV(u8, AREA_REC + 7) * ((u32)(s32)GV(s8, S + 2) << 11);
        GCALL3(0x80091F98u, off + g_room_win_base, (u32)cur, (u32)(s32)GV(s16, S));
    }
    GV(u16, r) = GV(u16, S);
    GV(u8, r + 2) = GV(u8, S + 2);
    GV(u8, STATE) = (u8)cur;
    GV(u8, S + 4) = 0;
    GV(u8, S + 3) = 0;
    if (area == (s32)(s16)lo) {
        GV(u16, S) = 0xFFFF;
        GV(u8, S + 2) = (u8)keep;
        GV(u8, STATE + 3) = 0;
    } else {
        const u16 n = GV(u16, r);
        GV(u8, S + 2) = (u8)keep;
        GV(u8, STATE + 3) = 0;
        GV(u16, S) = (u16)(n + 1);
    }
    GV(u8, STATE + 1) = (u8)GCALL0(0x80091D08u);
    V0 = 0;
}

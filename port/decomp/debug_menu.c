/* DEBUG (mode 0, a leftover the game never loads): a two-stage choice
 * screen ("A: CHURCH STAGE", "B: A MOUNTAIN PATH AND SEWAGE STAGE") with
 * a hidden stage and room select and a movie test, which then starts
 * the game. Its code is unoptimized: everything lives in the stack
 * frame, with the frame pointer register set, and the natives keep the
 * frames as the original has them (its main is a thread that is
 * switched away every frame).
 *
 * Decompiled from the game's code; RAM-identical to the originals
 * (checked with tools/eq, the mode table pointed at it). */
#include "libgs.h"
#include "poll.h"

#define DB_BUF      MEM_R32(0x80079984u)          /* the drawing buffer in use (0/1) */
#define DB_OT       (DB_BUF * 20 + 0x8006DD54u)
#define DB_GO       0x80079988u                   /* set: start the game */
#define DB_STAGE    0x80062DB8u
#define DB_ROOM     0x80062D9Cu
#define DB_RECT     0x8006DD44u

/* the frame: ra and the caller's frame pointer kept, fp = sp */
#define DB_ENTER(size, ra_at, fp_at) \
    FRAME(size); \
    const u32 db_fp_ = R[30]; \
    MEM_W32(sp + (ra_at), R[31]); \
    MEM_W32(sp + (fp_at), R[30]); \
    R[30] = sp
#define DB_LEAVE() (R[30] = db_fp_)

/* 8006C150 (-, table, index, dest): the file `index` of the sector table
 * read to dest through the CD queue, a vertical blank at a time until
 * it is in. Returns its size in words. */
void n_debug_ReadFile(void) {
    DB_ENTER(0x28, 0x24, 0x20);
    MEM_W32(sp + 0x28, A0);
    MEM_W32(sp + 0x2C, A1);
    MEM_W32(sp + 0x30, R[6]);
    MEM_W32(sp + 0x34, R[7]);
    const u32 e = MEM_R32(sp + 0x2C) + (MEM_R32(sp + 0x30) << 2);
    MEM_W32(sp + 0x10, MEM_R32(e) << 11);
    MEM_W32(sp + 0x14, MEM_R32(e + 4) << 11);
    MEM_W32(sp + 0x18, (u32)((s32)(MEM_R32(sp + 0x14) - MEM_R32(sp + 0x10)) >> 2));
    const u32 base = gcall_ra(0x8006C200u, 0x80029F0Cu, 0x80058530u, R[5], R[6], R[7]);
    const u32 pos = gcall_ra(0x8006C23Cu, 0x80029E08u, base + MEM_R32(e), 0x80062F44u, R[6], R[7]);
    gcall_ra(0x8006C29Cu, 0x80015D44u, MEM_R32(sp + 0x34), MEM_R32(e + 4) - MEM_R32(e), pos, R[7]);
    for (;;) {
        if (gcall_ra(0x8006C2A8u, 0x80014B14u, 0x40, R[5], R[6], R[7]) == 0) break;
        gcall_ra(0x8006C2C4u, 0x800255F8u, 0, R[5], R[6], R[7]);
        LOOP_POLL(0x8006C2C4u);
    }
    gcall_ra(0x8006C2D8u, 0x80015AE8u, 0, R[5], R[6], R[7]);
    V0 = MEM_R32(sp + 0x18);
    DB_LEAVE();
}

/* 8006C304 (file): a TIM (its first word 0x10) uploaded: the picture,
 * and the palette when it has one. */
void n_debug_LoadTim(void) {
    DB_ENTER(0x40, 0x3C, 0x38);
    MEM_W32(sp + 0x40, A0);
    MEM_W32(sp + 0x10, MEM_R32(MEM_R32(sp + 0x40)));
    if (MEM_R32(sp + 0x10) == 0x10) {
        MEM_W32(sp + 0x14, MEM_R32(sp + 0x40));
        MEM_W32(sp + 0x14, MEM_R32(sp + 0x14) + 4);
        gcall_ra(0x8006C36Cu, 0x8002E048u, MEM_R32(sp + 0x14), sp + 0x18, R[6], R[7]);
        gcall_ra(0x8006C384u, 0x80035620u, sp + 0x1C, MEM_R32(sp + 0x24), R[6], R[7]);
        gcall_ra(0x8006C390u, 0x80035374u, 0, R[5], R[6], R[7]);
        if (((MEM_R32(sp + 0x18) >> 3) & 1) && (s16)(MEM_R16(sp + 0x28) | MEM_R16(sp + 0x2A)) != 0)
            gcall_ra(0x8006C3E0u, 0x80035620u, sp + 0x28, MEM_R32(sp + 0x30), R[6], R[7]);
        gcall_ra(0x8006C3ECu, 0x80035374u, 0, R[5], R[6], R[7]);
    }
    DB_LEAVE();
}

/* 8006C404: the screen's three sprites (the picture in three 128-wide
 * strips), for both drawing buffers. */
void n_debug_InitSprites(void) {
    DB_ENTER(0x20, 0x1C, 0x18);
    MEM_W32(sp + 0x10, 0);
    while ((s32)MEM_R32(sp + 0x10) < 2) {
        const u32 b = MEM_R32(sp + 0x10) * 108 + 0x800799A4u;      /* three sprites of 36 bytes */
        MEM_W32(b, 0x01000000u); MEM_W32(b + 0x24, 0x01000000u); MEM_W32(b + 0x48, 0x01000000u);
        MEM_W16(b + 4, 0xFF60); MEM_W16(b + 0x28, 0xFFE0); MEM_W16(b + 0x4C, 0x60);
        MEM_W16(b + 0x4E, 0xFF88); MEM_W16(b + 0x2A, 0xFF88); MEM_W16(b + 6, 0xFF88);
        MEM_W16(b + 0x2C, 0x80); MEM_W16(b + 8, 0x80); MEM_W16(b + 0x50, 0x40);
        MEM_W16(b + 0x52, 0xFF); MEM_W16(b + 0x2E, 0xFF); MEM_W16(b + 0xA, 0xFF);
        MEM_W8(b + 0x56, 0); MEM_W8(b + 0x32, 0); MEM_W8(b + 0xE, 0);
        MEM_W8(b + 0x57, 0); MEM_W8(b + 0x33, 0); MEM_W8(b + 0xF, 0);
        MEM_W16(b + 0xC, gcall_ra(0x8006C84Cu, 0x80038188u, 1, 0, 0x340, 0));
        MEM_W16(b + 0x30, gcall_ra(0x8006C890u, 0x80038188u, 1, 0, 0x380, 0));
        MEM_W16(b + 0x54, gcall_ra(0x8006C8D4u, 0x80038188u, 1, 0, 0x3C0, 0));
        MEM_W16(b + 0x10, 0x140); MEM_W16(b + 0x12, 0x1E0);
        MEM_W16(b + 0x34, 0x140); MEM_W16(b + 0x36, 0x1E1);
        MEM_W16(b + 0x58, 0x140); MEM_W16(b + 0x5A, 0x1E2);
        MEM_W8(b + 0x5E, 0x80); MEM_W8(b + 0x5D, 0x80); MEM_W8(b + 0x5C, 0x80);
        MEM_W8(b + 0x3A, 0x80); MEM_W8(b + 0x39, 0x80); MEM_W8(b + 0x38, 0x80);
        MEM_W8(b + 0x16, 0x80); MEM_W8(b + 0x15, 0x80); MEM_W8(b + 0x14, 0x80);
        MEM_W32(sp + 0x10, MEM_R32(sp + 0x10) + 1);
        LOOP_POLL(0x8006CC00u);
    }
    DB_LEAVE();
}

/* 8006CC20: the mode set up: the display (320x240, two buffers), the
 * debug text (0x800345B8 and its window), the two ordering tables, the
 * frame callback (0x8006CE48), and the screen's picture (file 0x6E of
 * the table 0x8006DB44, to 0x80180000) and sprites. */
void n_debug_Init(void) {
    DB_ENTER(0x20, 0x1C, 0x18);
    gcall_ra(0x8006CC3Cu, 0x80034FF8u, 0, R[5], R[6], R[7]);
    gcall_ra(0x8006CC48u, 0x800352DCu, 0, R[5], R[6], R[7]);
    gcall_ra(0x8006CC50u, 0x8002A350u, R[4], R[5], R[6], R[7]);
    MEM_W16(DB_RECT, 0); MEM_W16(DB_RECT + 2, 0); MEM_W16(DB_RECT + 4, 0x400); MEM_W16(DB_RECT + 6, 0x200);
    gcall_ra(0x8006CC94u, 0x800354F8u, DB_RECT, 0, 0, 0);
    gcall_ra(0x8006CCA0u, 0x80035374u, 0, R[5], R[6], R[7]);
    gcall_ra(0x8006CCA8u, 0x8002D798u, R[4], R[5], R[6], R[7]);
    MEM_W32(sp + 0x10, 0);
    gcall_ra(0x8006CCC4u, 0x8002C638u, 0x140, 0xF0, 4, 0);
    gcall_ra(0x8006CCDCu, 0x8002D6F8u, 0, 0, 0, 0x100);
    gcall_ra(0x8006CCE4u, 0x8002D798u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x8006CCF4u, 0x800345B8u, 0x300, 0x100, R[6], R[7]);
    MEM_W32(sp + 0x10, 0);
    MEM_W32(sp + 0x14, 0x100);
    const u32 w = gcall_ra(0x8006CD18u, 0x80034658u, 0xFFFFFF60u, 0xFFFFFFA0u, 0x140, 0xF0);
    gcall_ra(0x8006CD24u, 0x80034578u, w, R[5], R[6], R[7]);
    MEM_W16(0x800637B0u, 0); MEM_W16(0x800637B2u, 0); MEM_W16(0x800637B4u, 0x140); MEM_W16(0x800637B6u, 0xF0);
    MEM_W16(0x800637B8u, 0); MEM_W16(0x800637BAu, 0xF0); MEM_W16(0x800637BCu, 0x140); MEM_W16(0x800637BEu, 0xF0);
    MEM_W32(0x8006DD54u, 4);
    MEM_W32(0x8006DD58u, 0x8006DD84u);
    MEM_W32(0x8006DD68u, 4);
    MEM_W32(0x8006DD6Cu, 0x8006DDC4u);
    gcall_ra(0x8006CDC8u, 0x8002DED8u, 0, 0, 0x8006DD54u, R[7]);
    gcall_ra(0x8006CDE0u, 0x8002DED8u, 0, 0, 0x8006DD68u, R[7]);
    gcall_ra(0x8006CDF0u, 0x80011558u, 0x8006CE48u, R[5], R[6], R[7]);
    gcall_ss(0x8006CE10u, 0x8006C150u, 0x8006C11Cu, 0x8006DB44u, 0x6E, 0x80180000u);
    gcall_ss(0x8006CE1Cu, 0x8006C304u, 0x80180000u, R[5], R[6], R[7]);
    gcall_ra(0x8006CE24u, 0x8006C404u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x8006CE30u, 0x800352DCu, 1, R[5], R[6], R[7]);
    DB_LEAVE();
}

/* 8006CE48: the frame callback: when a frame is ready (0x80062D1E), the
 * buffers swapped, the screen cleared and the frame drawn. */
void n_debug_Frame(void) {
    DB_ENTER(0x18, 0x14, 0x10);
    if (MEM_R16(0x80062D1Eu) != 0) {
        gcall_ra(0x8006CE74u, 0x8002CDA8u, R[4], R[5], R[6], R[7]);
        gcall_ra(0x8006CEB4u, 0x8002CA50u, 0, 0, 0, DB_OT);
        gcall_ra(0x8006CEE8u, 0x8002DEA8u, DB_OT, R[5], R[6], R[7]);
        MEM_W16(0x80062D1Eu, 0);
        MEM_W32(0x80079984u, gcall_ra(0x8006CEF8u, 0x8002CB88u, R[4], R[5], R[6], R[7]));
    }
    DB_LEAVE();
}

/* the stage and room select, with `cur` held 8 (R1): up/down the stage
 * (0-17), right/left the room (to the stage's last, 0x8006DD30), both
 * shown; circle starts (stage 5's rooms below 4 start at 10). */
static void db_select(u32 cur_at, u32 old_at, u32 ra) {
#define DB_EDGE(b) ((MEM_R32(cur_at) & (b)) && !(MEM_R32(old_at) & (b)))
    if (DB_EDGE(0x1000)) {
        MEM_W32(DB_STAGE, MEM_R32(DB_STAGE) + 1);
        if (!((s32)MEM_R32(DB_STAGE) < 18)) MEM_W32(DB_STAGE, 0);
    }
    if (DB_EDGE(0x4000)) {
        MEM_W32(DB_STAGE, MEM_R32(DB_STAGE) - 1);
        if ((s32)MEM_R32(DB_STAGE) < 0) MEM_W32(DB_STAGE, 0x11);
    }
    if (DB_EDGE(0x2000)) MEM_W32(DB_ROOM, MEM_R32(DB_ROOM) + 1);
    if (DB_EDGE(0x8000)) MEM_W32(DB_ROOM, MEM_R32(DB_ROOM) - 1);
    if ((s32)MEM_R32(DB_ROOM) < 0) MEM_W32(DB_ROOM, MEM_R8(0x8006DD30u + MEM_R32(DB_STAGE)));
    if ((s32)MEM_R8(0x8006DD30u + MEM_R32(DB_STAGE)) < (s32)MEM_R32(DB_ROOM)) MEM_W32(DB_ROOM, 0);
    gcall_ra(ra, 0x80034C2Cu, 0x8006C130u, MEM_R32(DB_STAGE), R[6], R[7]);
    gcall_ra(ra + 0x18, 0x80034C2Cu, 0x8006C140u, MEM_R32(DB_ROOM), R[6], R[7]);
    MEM_W32(0x80062DD0u, MEM_R32(DB_ROOM) != 0 ? 0xFFFFFFFFu : 0);
    if (DB_EDGE(0x20)) {
        if (MEM_R32(DB_STAGE) == 5 && (s32)MEM_R32(DB_ROOM) < 4) MEM_W32(DB_ROOM, 0xA);
        MEM_W32(DB_GO, MEM_R32(DB_GO) + 1);
    }
}

/* 8006CF18: the screen's frame. The second pad, then the first: with R1
 * held the stage and room select; otherwise (first pad) circle starts
 * the church (stage 0), cross the mountain path (stage 4), and Start
 * plays a movie (0x800586B4, 0xD2 frames, at 0x1C0 down the frame
 * buffer). A light gun: B the church, A the mountain path. Then the
 * picture's three sprites. */
void n_debug_Menu(void) {
    { extern void debug_menu_frame(void); debug_menu_frame(); }   /* the port's key hints (cheats.c) */
    DB_ENTER(0x38, 0x34, 0x30);
    if (MEM_R32(0x80062E3Cu) == 0x80000 || MEM_R32(0x80062E3Cu) == 0x400000) {
        if (MEM_R32(0x80079990u) & 8) db_select(0x80079990u, 0x80079998u, 0x8006D134u);
    }
    const u32 pad = MEM_R32(0x80062E38u);
    if (pad == 0x200000) {
        MEM_W32(0x80062DCCu, (MEM_R32(0x80062DC4u) & 0x20) ? 1 : 0);
        if ((MEM_R32(0x80062DC4u) & 0x800) && !(MEM_R32(0x80062DA0u) & 0x800)) {
            MEM_W32(DB_ROOM, 0);
            MEM_W32(DB_STAGE, 0);
            MEM_W32(0x80062DD0u, 0);
            MEM_W32(DB_GO, MEM_R32(DB_GO) + 1);
        } else if ((MEM_R32(0x80062DC4u) & 0x40) && !(MEM_R32(0x80062DA0u) & 0x40)) {
            MEM_W32(DB_STAGE, 4);
            MEM_W32(DB_ROOM, 0);
            MEM_W32(0x80062DD0u, 0);
            MEM_W32(DB_GO, MEM_R32(DB_GO) + 1);
        }
    } else if (pad == 0x80000 || pad == 0x400000) {
        const u32 c = 0x8007998Cu, o = 0x80079994u;
        if (MEM_R32(c) & 8) db_select(c, o, 0x8006D42Cu);
        else if ((MEM_R32(c) & 0x20) && !(MEM_R32(o) & 0x20)) {
            MEM_W32(DB_STAGE, 0);
            MEM_W32(DB_ROOM, 0);
            MEM_W32(DB_GO, MEM_R32(DB_GO) + 1);
        } else if ((MEM_R32(c) & 0x40) && !(MEM_R32(o) & 0x40)) {
            MEM_W32(DB_STAGE, 4);
            MEM_W32(DB_ROOM, 0);
            MEM_W32(DB_GO, MEM_R32(DB_GO) + 1);
        } else if ((MEM_R32(c) & 0x800) && !(MEM_R32(o) & 0x800)) {
            gcall_ra(0x8006D5FCu, 0x80014124u, 0, R[5], R[6], R[7]);
            gcall_ra(0x8006D608u, 0x80038E88u, 0x801A0000u, R[5], R[6], R[7]);
            MEM_W16(DB_RECT, 0); MEM_W16(DB_RECT + 2, 0); MEM_W16(DB_RECT + 4, 0); MEM_W16(DB_RECT + 6, 0x100);
            MEM_W32(sp + 0x10, 0); MEM_W32(sp + 0x14, 0); MEM_W32(sp + 0x18, 0);
            MEM_W32(sp + 0x1C, 0); MEM_W32(sp + 0x20, 0); MEM_W32(sp + 0x24, 2);
            gcall_ra(0x8006D664u, 0x80013DDCu, 0x140, 0xF0, DB_RECT, 1);
            const u32 m = 0x80079A84u;
            MEM_W32(m, 0x800586B4u);
            MEM_W32(m + 8, 1);
            MEM_W32(m + 0xC, 0xD2);
            MEM_W16(m + 0x10, 0);
            MEM_W16(m + 0x12, 0);
            MEM_W32(m + 4, 0x1C0);
            MEM_W32(m + 0x14, 0);
            MEM_W32(m + 0x1C, 0x80190000u);
            MEM_W32(m + 0x18, 0x20);
            MEM_W32(m + 0x20, 0x801A0000u);
            MEM_W32(m + 0x24, 0x801B1000u);
            MEM_W32(m + 0x28, 0x801C1000u);
            MEM_W32(m + 0x2C, 0x801D1000u);
            MEM_W32(m + 0x30, 0x801D5000u);
            const u32 buf = gcall_ra(0x8006D71Cu, 0x8002CB88u, R[4], R[5], R[6], R[7]);
            gcall_ss(0x8006D738u, 0x80014134u, m, 2, buf, 1);
            MEM_W16(DB_RECT, 0); MEM_W16(DB_RECT + 2, 0); MEM_W16(DB_RECT + 4, 0); MEM_W16(DB_RECT + 6, 0xF0);
            MEM_W32(sp + 0x10, 1); MEM_W32(sp + 0x14, 0); MEM_W32(sp + 0x18, 0);
            MEM_W32(sp + 0x1C, 0); MEM_W32(sp + 0x20, 0); MEM_W32(sp + 0x24, 0);
            gcall_ra(0x8006D794u, 0x80013DDCu, 0x140, 0xF0, DB_RECT, 0);
        }
    }
    MEM_W32(sp + 0x28, 0);
    while ((s32)MEM_R32(sp + 0x28) < 3) {
        gcall_ra(0x8006D94Cu, 0x8002C4B8u, DB_BUF * 108 + MEM_R32(sp + 0x28) * 36 + 0x800799A4u, DB_OT, 0, R[7]);
        MEM_W32(sp + 0x28, MEM_R32(sp + 0x28) + 1);
        LOOP_POLL(0x8006D95Cu);
    }
    DB_LEAVE();
}

/* 8006D97C: DEBUG's main, the mode's thread: set up, then every frame
 * the work area and ordering table for the buffer, the screen's frame,
 * the debug text flushed (0x80034910), the frame marked ready; once a
 * stage is chosen the game (mode 1) is loaded as a new game; the pads
 * read (the first's buttons to 0x8007998C, the second's to 0x80079990,
 * the frame before's kept) and a vertical blank by a mode switch. */
void n_debug_Main(void) {
    DB_ENTER(0x18, 0x14, 0x10);
    (void)db_fp_;                                   /* it never leaves */
    gcall_ss(0x8006D994u, 0x8006CC20u, R[4], R[5], R[6], R[7]);
    for (;;) {
        MEM_W8(0x80062DECu, 1);
        MEM_W16(0x80062DBCu, 0x10);
        gcall_ra(0x8006DA00u, 0x8002E208u, DB_BUF * 24000 + 0x8006DE04u, R[5], R[6], R[7]);
        gcall_ra(0x8006DA3Cu, 0x8002DED8u, 0, 0, DB_OT, R[7]);
        gcall_ss(0x8006DA44u, 0x8006CF18u, R[4], R[5], R[6], R[7]);
        gcall_ra(0x8006DA50u, 0x80034910u, 0xFFFFFFFFu, R[5], R[6], R[7]);
        MEM_W16(0x80062D1Eu, 1);
        if (MEM_R32(DB_GO) != 0) {
            gcall_ra(0x8006DA7Cu, 0x800352DCu, 0, R[5], R[6], R[7]);
            gcall_ra(0x8006DA88u, 0x80011558u, 0, R[5], R[6], R[7]);
            MEM_W8(0x80062DF4u, 0);
            gcall_ra(0x8006DA9Cu, 0x80012FF4u, 1, R[5], R[6], R[7]);
        }
        MEM_W32(0x80079994u, MEM_R32(0x8007998Cu));
        MEM_W32(0x80079998u, MEM_R32(0x80079990u));
        MEM_W32(0x8007998Cu, gcall_ra(0x8006DAC8u, 0x80013A5Cu, 0, R[5], R[6], R[7]));
        MEM_W32(0x80079990u, MEM_R32(0x8007998Cu) >> 16);
        MEM_W32(0x8007998Cu, MEM_R32(0x8007998Cu) & 0xFFFF);
        gcall_ra(0x8006DB0Cu, 0x8001306Cu, 1, R[5], R[6], R[7]);
        LOOP_POLL(0x8006DB0Cu);
    }
}

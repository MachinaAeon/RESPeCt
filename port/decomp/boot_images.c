/* Images TEST sets up when it starts (TEST overlay): the aiming reticle's
 * sprite, and the text strip of the opening lines (shown by 0x8008F3BC).
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "game_vars.h"
#include "libgs.h"
#include "poll.h"

void n_reticle_LoadImage(void);
void n_opening_SetupText(void);
void n_hint_LoadImage(void);
void n_opening_ShowLine(void);

#define ENEMY_FILES  0x800A3EDCu
#define F_TIM_LOAD   0x8006F370u
#define F_VRAM_CLEAR 0x8006F40Cu   /* (x, y, w) */
#define OFF_X        GV(u16, 0x80062E18)   /* screen offset */
#define OFF_Y        GV(u16, 0x80062E1A)

/* 8008F0E0: load the reticle's image (file 0x50) and set up its GsSPRITE
 * (0x800BBB98): 16x16 at texture 0xA0 in page (512, 416), clut (0x150,
 * 0x1E8). */
void n_reticle_LoadImage(void) {
    FRAME(0x20);
    const u32 buf = 0x800C3E50u;
    GS(u32, sp + 0x10) = buf;
    GCALL4(F_FILE_LOAD, 0x8006C6A8u, 0x8005855Cu, ENEMY_FILES, 0x50);
    GCALL1(F_TIM_LOAD, buf);
    const u32 s = 0x800BBB98u;
    GV(u32, s) = 0;
    GV(u16, s + 0xA) = 0x10;
    GV(u16, s + 0x8) = 0x10;
    GV(u16, s + 0xC) = (u16)GCALL4(F_GET_TPAGE, 0, 0, 0x200, 0x1A0);
    GV(u8, s + 0xF) = 0xA0;
    GV(u16, s + 0x10) = 0x150;
    GV(u16, s + 0x12) = 0x1E8;
    GV(u8, s + 0xE) = 0;
    GV(u8, s + 0x16) = 0x80;
    GV(u8, s + 0x15) = 0x80;
    GV(u8, s + 0x14) = 0x80;
    GV(u16, s + 0x1A) = 0;
    GV(u16, s + 0x18) = 0;
    GV(u16, s + 0x1E) = 0;
    GV(u16, s + 0x1C) = 0;
    GV(u32, s + 0x20) = 0;
    V0 = 0x80;
}

/* 8008F1F0: clear VRAM, load the opening lines' text image (file 0x51)
 * and set up a textured quad per buffer (0x800BBBC0, POLY_FT4) at
 * (80..336, 180..220) on screen. */
void n_opening_SetupText(void) {
    FRAME(0x30);
    GCALL4(F_VRAM_CLEAR, 0, 0, 0x140, 0x200);
    GS(u32, sp + 0x10) = 0x80150000u;
    GCALL4(F_FILE_LOAD, 0x8006C6A8u, 0x8005855Cu, ENEMY_FILES, 0x51);
    GCALL1(F_TIM_LOAD, 0x80150000u);
    for (u32 q = 0x800BBBC0u; q < 0x800BBBC0u + 0x50; q += 0x28) {
        GCALL1(F_SET_POLY_FT4, q);
        GV(u8, q + 4) = 0x80;
        GV(u8, q + 5) = 0x80;
        GV(u8, q + 6) = 0x80;
        GV(u16, q + 0x08) = (u16)(OFF_X + 0x50);
        GV(u16, q + 0x0A) = (u16)(OFF_Y + 0xB4);
        GV(u16, q + 0x10) = (u16)(OFF_X + 0x150);
        GV(u16, q + 0x12) = (u16)(OFF_Y + 0xB4);
        GV(u16, q + 0x18) = (u16)(OFF_X + 0x50);
        GV(u16, q + 0x1A) = (u16)(OFF_Y + 0xDC);
        GV(u16, q + 0x20) = (u16)(OFF_X + 0x150);
        GV(u8, q + 0x1D) = 0x28;
        GV(u8, q + 0x25) = 0x28;
        GV(u8, q + 0x0C) = 0;
        GV(u8, q + 0x0D) = 0;
        GV(u8, q + 0x14) = 0xFF;
        GV(u8, q + 0x15) = 0;
        GV(u8, q + 0x1C) = 0;
        GV(u8, q + 0x24) = 0xFF;
        GV(u16, q + 0x22) = (u16)(OFF_Y + 0xDC);
        if (BUF_INDEX) GCALL4(F_GS_SET_DRAW_OFFSETS, OFF_X, OFF_Y, 0, 0x100);
        else GCALL4(F_GS_SET_DRAW_OFFSETS, 0, 0, OFF_X, (u16)(OFF_Y + 0x100));
        GV(u16, q + 0xE) = (u16)GCALL2(F_GET_CLUT, 0x140, 0x1F1);
        GV(u16, q + 0x16) = (u16)GCALL4(F_GET_TPAGE, 0, 0, 0x200, 0);
    }
}

/* 8008F1A0: load the button hint icons' image (file 0x52). */
void n_hint_LoadImage(void) {
    FRAME(0x20);
    const u32 buf = 0x800C3E50u;
    GS(u32, sp + 0x10) = buf;
    GCALL4(F_FILE_LOAD, 0x8006C6A8u, 0x8005855Cu, ENEMY_FILES, 0x52);
    GCALL1(F_TIM_LOAD, buf);
}

/* 8008F3BC (line, frames): one of the opening's lines shown: the text
 * strip's row `line` (40 pixels a row) in two sprites (0x800BBBC0, one a
 * buffer) at the screen offset (0x80062E18) + (0x50..0x150, 0xB4..0xDC);
 * drawn into both buffers (the ordering table 0x800AFC88 by the buffer,
 * 0x80062D1C), then held for the rest of `frames`. Its frame waits are
 * save-state points (the caller uses gcall_ss): every call is gcall_ss
 * with the frame and the s registers as the original keeps them. */
void n_opening_ShowLine(void) {
    FRAME(0x30);
    static const u8 save_at[8] = { 0x10, 0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0 };
    for (int i = 0; i < 7; i++) MEM_W32(sp + save_at[i], R[16 + i]);
    MEM_W32(sp + 0x2C, R[31]);
    u32 in_s[7];
    for (int i = 0; i < 7; i++) in_s[i] = R[16 + i];
    const u32 row = A0 * 40;
    const u32 spr = 0x800BBBC0u, ot = 0x800AFC88u, off = 0x80062E18u;
    for (s32 k = 0;;) {
        const u32 v = spr + (u32)k * 0x28;
        GV(u16, v + 0x08) = (u16)(GV(u16, off) + 0x50);
        GV(u16, v + 0x0A) = (u16)(GV(u16, off + 2) + 0xB4);
        GV(u16, v + 0x10) = (u16)(GV(u16, off) + 0x150);
        GV(u16, v + 0x12) = (u16)(GV(u16, off + 2) + 0xB4);
        GV(u16, v + 0x18) = (u16)(GV(u16, off) + 0x50);
        GV(u16, v + 0x1A) = (u16)(GV(u16, off + 2) + 0xDC);
        GV(u16, v + 0x20) = (u16)(GV(u16, off) + 0x150);
        GV(u8, v + 0x0C) = 0;
        GV(u8, v + 0x0D) = (u8)row;
        GV(u8, v + 0x14) = 0xFF;
        GV(u8, v + 0x15) = (u8)row;
        GV(u8, v + 0x1C) = 0;
        GV(u8, v + 0x1D) = (u8)(row + 40);
        GV(u8, v + 0x24) = 0xFF;
        GV(u8, v + 0x25) = (u8)(row + 40);
        GV(u16, v + 0x22) = (u16)(GV(u16, off + 2) + 0xDC);
        if (!(++k < 2)) break;
        LOOP_POLL(0x8008F4B0u);
    }
    R[16] = 1;
    R[17] = 0x80060000u;
    R[18] = A1;                                /* frames */
    R[19] = 0x80060000u;
    R[20] = ot;
    R[21] = 0x800C0000u;
    R[22] = spr;
    for (;;) {
        gcall_ss(0x8008F4E0u, 0x8006D068u, A0, A1, A2, A3);
        u32 b = GV(u8, 0x80062D1C);
        gcall_ss(0x8008F508u, 0x800381E8u, GV(u32, ot + b * 20 + 0x10), spr + b * 40, A2, A3);
        GV(u32, 0x800BBC10) = 1;
        gcall_ss(0x8008F514u, 0x8002CDA8u, A0, A1, A2, A3);
        u32 a0, a1, a2, a3;
        if (GV(u8, 0x80062D1C) == 0) {
            a0 = GV(u16, off); a1 = GV(u16, off + 2); a2 = 0; a3 = 0x100;
        } else {
            a0 = 0; a1 = 0; a2 = GV(u16, off); a3 = (GV(u16, off + 2) + 0x100) & 0xFFFF;
        }
        R[16] -= 1;
        gcall_ss(0x8008F558u, 0x8002E218u, a0, a1, a2, a3);
        b = GV(u8, 0x80062D1C);
        gcall_ss(0x8008F57Cu, 0x8002CA50u, 0, 0, 0, ot + b * 20);
        b = GV(u8, 0x80062D1C);
        gcall_ss(0x8008F598u, 0x8002DEA8u, ot + b * 20, A1, A2, A3);
        GV(u8, 0x80062D1C) = (u8)gcall_ss(0x8008F5A0u, 0x8002CB88u, A0, A1, A2, A3);
        GV(u32, 0x800BBC10) = 0;
        if (R[16] == 0xFFFFFFFFu) break;
        LOOP_POLL(0x8008F5A8u);
    }
    R[18] -= 1;
    while (R[18] != 0xFFFFFFFFu) {
        gcall_ss(0x8008F5C4u, 0x800255F8u, 0, A1, A2, A3);   /* VSync */
        R[18] -= 1;
        if (R[18] == 0xFFFFFFFFu) break;
        LOOP_POLL(0x8008F5C8u);
    }
    for (int i = 0; i < 7; i++) R[16 + i] = in_s[i];
}

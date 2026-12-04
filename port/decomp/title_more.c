/* More of the TITLE overlay: the LOAD GAME screen's and the save
 * screen's smaller steps and sprite updates, reached by the playthroughs.
 * See title.h for the overlay's layout.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "title.h"
#include "libgs.h"

#define T_LOAD_DONE    GV(u32, 0x80080ED0)

/* 8006F498: the screen fading out 4 a frame; at black, screen 8 with
 * the message window at full brightness. */
void n_title_FadeOut4(void) {
    const s32 f = T_FADE - 4;
    T_FADE = f;
    V0 = (u32)f;
    if (f <= 0) {
        T_SCREEN = 8;
        T_TEXT_FADE = 0x80;
        V0 = 0x80;
    }
}

/* 8006F4D0: the LOAD GAME screen's step (800740DC). */
void n_title_LoadStep(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x8006F4E0u, 0x800740DCu, A0, A1, A2, A3);
}

/* 8006F65C: the save screen's fade: none while the flash runs; once
 * faded, its step (80073CD8); else the fade down by one every other
 * frame, marking it done at black. */
void n_title_SaveFade(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (T_FLASH != 0) { V0 = (u32)T_FLASH; return; }
    if (T_LOAD_DONE != 0) { V0 = gcall_ra(0x8006F6C0u, 0x80073CD8u, A0, A1, A2, A3); return; }
    if (T_FRAMES & 1) { V0 = 1; return; }
    const s32 f = T_FADE - 1;
    T_FADE = f;
    V0 = (u32)f;
    if (f <= 0) { T_LOAD_DONE = 1; V0 = 1; }
}

/* 80073DAC: start the save screen's card check: sound step 1, step 0,
 * the text cleared, its three counters zeroed. */
void n_save_CheckStart(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    GV(u32, 0x80082474u) = 1;
    T_STATE = 0;
    gcall_ra(0x80073DCCu, F_TEXT_CLEAR, A0, A1, A2, A3);
    GV(u32, 0x800823C0u) = 0;
    GV(u32, 0x800823C4u) = 0;
    GV(u32, 0x800823F8u) = 0;
    V0 = 0x80080000u;
}

/* 8007A7D0 (sprite update): freed once the screen is black. */
void n_title_FreeAtBlack(void) {
    if (T_FADE != 0) { V0 = 0x80080000u; return; }
    MEM_W16(T_CUR + 0x20, 1);
    V0 = 1;
}

/* 8007A958 (sprite update): freed once the screen is black; else CLUT
 * row 1 for the slot chosen (0x80082494, the sprite's +0x24), 3 for the
 * others. */
void n_title_SlotHighlight(void) {
    if (T_FADE == 0) { MEM_W16(T_CUR + 0x20, 1); V0 = 1; return; }
    const u32 s = T_CUR;
    V0 = MEM_R16(s + 0x24) != GV(u32, 0x80082494u) ? 3 : 1;
    MEM_W16(s + 0xE, V0);
}

/* 8007E570 (port): is a card in the port (card_Present with the port
 * as the card's channel). */
void n_save_CardIn(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x8007E584u, 0x8007E594u, (A0 << 4) & 0xF0, A1, A2, A3);
}

/* 8007E9B0 (directory entries, count): the card's free blocks: 15 less
 * each entry's size (+0x18) in 8 KB blocks, rounded up. */
void n_save_FreeBlocks(void) {
    u32 e = A0;
    s32 used = 0;
    const s32 n = (s32)A1;
    for (s32 i = 0; i < n;) {
        const s32 sz = (s32)MEM_R32(e + 0x18);
        used += (sz + 0x1FFF >= 0) ? (sz + 0x1FFF) >> 13 : (sz + 0x3FFE) >> 13;
        i++;
        e += 0x28;
        if (i < n) LOOP_POLL(0x8007E9E4u);
    }
    V0 = (u32)(15 - used);
}

#define T_MOUSE_SAVE   GV(u32, 0x800824BCu)
#define T_SLOT_CHOSEN  GV(u32, 0x80082494u)

static void free_cur(void) { MEM_W16(T_CUR + 0x20, 1); V0 = 1; }
static void show_cur(int on) {
    const u32 s = T_CUR;
    V0 = on ? (MEM_R16(s + 0x20) | 2u) : (MEM_R16(s + 0x20) & 0xFFFDu);
    MEM_W16(s + 0x20, V0);
}

/* 80073E98 (sprite update): the save screen's mouse pointer: freed when
 * the screen is done (0x800823F8 0), shown only with a mouse. */
void n_save_PointerUpdate(void) {
    if (GV(u32, 0x800823F8u) == 0) { free_cur(); return; }
    show_cur(GV(u32, 0x80062E38u) == 0x200000u);
}

/* 8007A7F8 (sprite update): the load screen's mouse pointer: freed at
 * black, shown only with a mouse (0x800824BC). */
void n_load_PointerUpdate(void) {
    if (T_FADE == 0) { free_cur(); return; }
    show_cur(T_MOUSE_SAVE == 0x200000u);
}

/* 8007A8C4 (sprite update): a slot's frame: freed at black; the
 * texture row +0x26, lowered by 0x20 for the chosen slot while the step
 * (0x8008247C) is 3 and 0x8008248C is 3 or more. */
void n_load_SlotFrame(void) {
    if (T_FADE == 0) { free_cur(); return; }
    const u32 s = T_CUR;
    if (GV(u32, 0x8008247Cu) == 3 && MEM_R16(s + 0x24) == T_SLOT_CHOSEN
        && !((s32)GV(u32, 0x8008248Cu) < 3)) {
        V0 = MEM_R16(s + 0x26) + 0x20;
    } else {
        V0 = MEM_R16(s + 0x26);
    }
    MEM_W16(s + 6, V0);
}

/* 80076120 (sprite update): a slot's text: freed at black; shown, CLUT
 * row 1 for the chosen slot (3 else), x from +0x26, 0x40 further left
 * when the text starts with glyph 0xD. */
void n_load_SlotText(void) {
    if (T_FADE == 0) { free_cur(); return; }
    u32 s = T_CUR;
    MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 2u);
    MEM_W16(s + 0xE, MEM_R16(s + 0x24) != T_SLOT_CHOSEN ? 3 : 1);
    s = T_CUR;
    V0 = MEM_R8(MEM_R32(s + 0x30)) == 0xD ? MEM_R16(s + 0x26) - 0x40u : MEM_R16(s + 0x26);
    MEM_W16(s + 0x10, V0);
}

/* 80073E38: which ports hold a card (2 if so, else 0) into 0x800823B0
 * and 0x800823B4. */
void n_save_CardsIn(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    GV(u32, 0x800823B0u) = gcall_ra(0x80073E48u, 0x8007E570u, 0, A1, A2, A3) ? 2 : 0;
    V0 = gcall_ra(0x80073E6Cu, 0x8007E570u, 1, A1, A2, A3);
    GV(u32, 0x800823B4u) = V0 ? 2 : 0;
    V0 = V0 ? 2 : 0x80080000u;
}

/* 8007E8A4 (device, entries): read the card's directory into entries
 * (0x28 bytes each: firstfile / nextfile on the device name with the
 * pattern at 0x8006C22C); the number of files. */
void n_save_ReadDir(void) {
    FRAME(0xA0);
    MEM_W32(sp + 0x90, R[16]);
    MEM_W32(sp + 0x98, R[31]);
    MEM_W32(sp + 0x94, R[17]);
    const u32 s0v = R[16], s1v = R[17];
    const u32 dev = A0;
    R[16] = A1;
    gcall_ra(0x8007E8C8u, 0x80039848u, sp + 0x10, dev, R[6], R[7]);
    gcall_ra(0x8007E8D8u, 0x80039828u, sp + 0x10, 0x8006C22Cu, R[6], R[7]);
    R[17] = 0;
    if (gcall_ra(0x8007E8E8u, 0x80039C58u, sp + 0x10, R[16], R[6], R[7]) == R[16]) {
        R[17] = 1;
        for (;;) {
            R[16] += 0x28;
            const u32 r = gcall_ra(0x8007E900u, 0x80039A88u, R[16], R[5], R[6], R[7]);
            R[17]++;
            if (r != R[16]) break;
            LOOP_POLL(0x8007E900u);
        }
        R[17]--;
    }
    V0 = (u32)(s32)(s16)R[17];
    R[16] = s0v;
    R[17] = s1v;
}

/* 8007E928 (count): how many of the directory's entries (0x80084628)
 * are the game's files (their first 12 bytes match 0x8006C230). */
void n_save_CountOurs(void) {
    FRAME(0x28);
    MEM_W32(sp + 0x1C, R[19]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x20, R[20]);
    MEM_W32(sp + 0x10, R[16]);
    u32 sv[5];
    for (int k = 0; k < 5; k++) sv[k] = R[16 + k];
    R[19] = A0;
    R[17] = 0;
    R[18] = 0;
    if ((s32)R[19] > 0) {
        R[20] = 0x80070000u;
        R[16] = 0x80084628u;
        for (;;) {
            if (gcall_ra(0x8007E970u, 0x80039838u, 0x8006C230u, R[16], 0xC, R[7]) == 0) R[18]++;
            R[17]++;
            R[16] += 0x28;
            if (!((s32)R[17] < (s32)R[19])) break;
            LOOP_POLL(0x8007E984u);
        }
    }
    V0 = R[18];
    for (int k = 0; k < 5; k++) R[16 + k] = sv[k];
}

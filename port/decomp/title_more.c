/* More of the TITLE overlay: the LOAD GAME screen's and the save
 * screen's smaller steps and sprite updates, reached by the playthroughs.
 * See title.h for the overlay's layout.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "title.h"
#include "menu_mouse.h"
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

/* 800751A4 (sprite update): a part placed on its parent sprite (+0x24):
 * freed at black; shown, at the parent's position plus the offsets
 * (+0x26, +0x28) scaled by the parent's scale, one slot in front of it,
 * with its scale and the parent's red as all three colours. */
void n_load_PartUpdate(void) {
    if (T_FADE == 0) { free_cur(); return; }
    const u32 s = T_CUR;
    MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 2u);
    const u32 p = SPR(MEM_R16(s + 0x24));
    MEM_W16(s + 0x10, MEM_R16(p + 0x10) + (u32)((s32)(MEM_R16(s + 0x26) * MEM_R16(p + 0x22)) >> 4));
    MEM_W16(s + 0x12, MEM_R16(p + 0x12) + (u32)((s32)(MEM_R16(s + 0x28) * MEM_R16(p + 0x22)) >> 4));
    MEM_W16(s + 0x18, MEM_R16(p + 0x18) - 2u);
    MEM_W16(s + 0x22, MEM_R16(p + 0x22));
    V0 = MEM_R16(p + 0x1A);
    MEM_W16(s + 0x1E, V0);
    MEM_W16(s + 0x1C, V0);
    MEM_W16(s + 0x1A, V0);
}

/* 80077F3C (sprite update): the mouse arrow on the load screen: freed
 * at black; shown at the mouse (0x80062DDC / DE0) relative to the
 * window (0x800824D0 / D2 against 0x800824DC / DE, less 6 / 7) while
 * the mouse is in use (0x80082484) and on screen; hidden otherwise. */
void n_load_MouseArrow(void) {
    if (T_FADE == 0) { free_cur(); return; }
    if (GV(u32, 0x80082484u) != 0 && (s32)GV(u32, 0x80062DDCu) >= 0 && (s32)GV(u32, 0x80062DE0u) >= 0) {
        const u32 s = T_CUR;
        MEM_W16(s + 0x10, (GV(u16, 0x80062DDCu) + (GV(u16, 0x800824DCu) - 6u) - GV(u16, 0x800824D0u)) << 4);
        MEM_W16(s + 0x18, 0);
        MEM_W16(s + 0x12, (GV(u16, 0x80062DE0u) + (GV(u16, 0x800824DEu) - 7u) - GV(u16, 0x800824D2u)) << 4);
        V0 = MEM_R16(s + 0x20) | 2u;
        MEM_W16(s + 0x20, V0);
        return;
    }
    show_cur(0);
}

/* 80073CD8: the save screen's step: with a port being watched
 * (0x800823C4 negative, port in bit 0), a card newly put in (its state
 * at 0x800823B0 not yet 2) is read again (80073DF0) and marked 2; no
 * card marks it 0. Then the step of the table at 0x8007F6F0 by
 * 0x80082474. */
void n_save_Step(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x14, R[17]);
    const u32 s0v = R[16], s1v = R[17], s2v = R[18];
    R[16] = 0x80080000u;
    const u32 w = GV(u32, 0x800823C4u);
    if ((s32)w < 0) {
        if (gcall_ra(0x80073D00u, 0x8007E570u, w & 1, R[5], R[6], R[7]) != 0) {
            R[18] = 0x800823B0u;
            R[17] = 2;
            if (GV(u32, 0x800823B0u + ((GV(u32, 0x800823C4u) & 1) << 2)) != 2)
                gcall_ra(0x80073D34u, 0x80073DF0u, R[4], R[5], R[6], R[7]);
            GV(u32, 0x800823B0u + ((GV(u32, 0x800823C4u) & 1) << 2)) = 2;
        } else {
            GV(u32, 0x800823B0u + ((GV(u32, 0x800823C4u) & 1) << 2)) = 0;
        }
    }
    V0 = gcall_ra(0x80073D94u, GV(u32, 0x8007F6F0u + (GV(u32, 0x80082474u) << 2)), R[4], R[5], R[6], R[7]);
    R[16] = s0v; R[17] = s1v; R[18] = s2v;
}

#define SV_STEP  GV(u32, 0x80082474u)
#define SV_PORTS GV(u32, 0x800823C4u)

/* 800719C0: the save screen's first card check (80073E38): with cards
 * in both ports, step 3 (0x800823C8 from 0x8007F6C0); otherwise the
 * watched port is the one with a card (bit 0 of 0x800823C4), step 6
 * (0x800823CC that port) with one card, 5 with none. */
void n_save_FirstCheck(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x800719D0u, 0x80073E38u, R[4], R[5], R[6], R[7]);
    const u32 a = GV(u32, 0x800823B0u), b = GV(u32, 0x800823B4u);
    if (a == 2 && b == 2) {
        SV_STEP = 3;
        T_STATE = 0;
        V0 = GV(u32, 0x8007F6C0u);
        GV(u32, 0x800823C8u) = V0;
        return;
    }
    if (a == 0) SV_PORTS &= 0xFFFFFFFEu;
    else SV_PORTS |= 1;
    if (GV(u32, 0x800823B0u) == 2 || GV(u32, 0x800823B4u) == 2) {
        SV_STEP = 6;
        GV(u32, 0x800823CCu) = SV_PORTS & 1;
    } else {
        SV_STEP = 5;
    }
    T_STATE = 0;
    V0 = 0x80080000u;
}

/* 800718A4: the save screen's opening: fade out 8 a frame; at black
 * (T_FLAGS bit 0 set) wait three frames, then unpack images 6..8 and
 * 10, clear a 2 x 4 block at (0x17E, 0x1E3), and fade back in 8 a frame
 * to step 2. */
void n_save_Open(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x18, R[31]);
    if (T_STATE == 0) {
        const s32 f = T_FADE - 8;
        T_FADE = f;
        if (f <= 0) {
            T_STATE = 1;
            T_FADE = 0;
            T_STATE2 = 0;
            T_FLAGS |= 1;
        }
        return;
    }
    const s32 s = T_STATE2;
    if (s < 3) {
        T_STATE2 = s + 1;
        if (s + 1 != 3) return;
        gcall_ra(0x80071928u, F_T_LOAD_IMAGES, 6, 3, R[6], R[7]);
        gcall_ra(0x80071934u, F_T_LOAD_IMAGES, 10, 1, R[6], R[7]);
        T_PICS = 6;
        MEM_W16(sp + 0x10, 0x17E);
        MEM_W16(sp + 0x12, 0x1E3);
        MEM_W16(sp + 0x14, 2);
        MEM_W16(sp + 0x16, 4);
        V0 = gcall_ra(0x80071974u, F_CLEAR_IMAGE, sp + 0x10, 0, 0, 0);
        return;
    }
    const s32 f = T_FADE + 8;
    T_FADE = f;
    if (f < 128) return;
    T_FADE = 0x80;
    SV_STEP = 2;
    T_STATE = 0;
}

/* 800742A4: the LOAD GAME screen's fade out 8 a frame; at black, the
 * images and text dropped and its two slot sprites made (update
 * 800743E8, x 0 and 0xFF0, slot 5, numbers 0 and 1), and its state set
 * up: the pad type (0x800824BC, a DualShock's analogue modes counted as
 * 0x400000) kept twice. */
void n_load_Open(void) {
    FRAME(0x28);
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x1C, R[19]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    u32 sv[4];
    for (int k = 0; k < 4; k++) sv[k] = R[16 + k];
    const s32 f = T_FADE - 8;
    T_FADE = f;
    if (f <= 0) {
        R[16] = 0;
        R[19] = 0xFFFFFFFFu;
        T_FADE = 0;
        T_PICS = -1;
        T_FLAGS |= 1;
        gcall_ra(0x800742FCu, F_TEXT_CLEAR, R[4], R[5], R[6], R[7]);
        R[18] = SPRITES;
        R[17] = 0x800743E8u;
        for (;;) {
            const u32 i = gcall_ra(0x80074314u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != 0xFFFFFFFFu) {
                const u32 s = SPR(i);
                MEM_W16(s + 0x10, R[16] != 0 ? 0xFF0 : 0);
                MEM_W16(s + 0x18, 5);
                MEM_W16(s + 0x12, 0);
                MEM_W16(s + 0x24, 0xFFFF);
                MEM_W16(s + 0x26, R[16]);
                MEM_W32(s + 0x34, 0x800743E8u);
            }
            R[16]++;
            if (!((s32)R[16] < 2)) break;
            LOOP_POLL(0x80074364u);
        }
        GV(u32, 0x800824A4u) = 0xFFFFFFFEu;
        GV(u32, 0x80082478u) = 1;
        GV(u32, 0x8008247Cu) = 0;
        GV(u32, 0x80082480u) = 0;
        GV(u32, 0x800824BCu) = GV(u32, 0x80062E38u);
        if (GV(u32, 0x80062ED0u) & 0x3000) GV(u32, 0x800824BCu) = 0x400000u;
        GV(u32, 0x800824C4u) = 0;
        GV(u32, 0x800824C0u) = GV(u32, 0x800824BCu);
    }
    for (int k = 0; k < 4; k++) R[16 + k] = sv[k];
}

/* 80075040 (sprite update): a LOAD GAME wheel item: freed at black;
 * shown, placed on the wheel by its angle (the wheel's 0x80082494 plus
 * its +0x24, plus 0x400): height, slot and scale from the sine, x from
 * the cosine less half its scaled width, dimmed to 2/3 away from the
 * front. */
void n_load_WheelItem(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    const u32 s0v = R[16], s1v = R[17];
    if (T_FADE == 0) { free_cur(); return; }
    R[17] = 0x80080000u;
    u32 s = T_CUR;
    const u32 a = (T_SLOT_CHOSEN + (MEM_R16(s + 0x24) + 0x400u)) & 0xFFF;
    R[16] = a;
    MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 2u);
    const u32 sn = gcall_ra(0x800750A4u, 0x80029FF8u, a, R[5], R[6], R[7]);
    R[16] = (u32)((s32)(sn * 12) >> 12);
    const u32 cs = gcall_ra(0x800750BCu, 0x8002A0C8u, a, R[5], R[6], R[7]);
    const s32 t = (s32)((R[16] + 0xC) << 6);
    const s32 hi = (s32)(((s64)t * 0x2AAAAAAB) >> 32);
    const s32 scale = (hi >> 3) - (t >> 31) + 0xC0;
    const u32 y = R[16] + 0x5E;
    const u32 slot = 0x6C - y;
    s = T_CUR;
    MEM_W16(s + 0x12, y << 4);
    MEM_W16(s + 0x18, slot);
    MEM_W16(s + 0x22, (u32)scale);
    const s32 prod = (s32)((MEM_R16(s + 8) + 0x1C) * ((u32)scale & 0xFFFF));
    const s32 half = ((prod >> 8) + (s32)((u32)prod >> 31)) >> 1;
    MEM_W16(s + 0x10, (u32)(((s32)(cs * 120) >> 12) + 0xA0 - half) << 4);
    s32 b = 0x80 - ((s32)(s16)slot - 2) * 3;
    if (b != 0x80) {
        const s32 b2 = b * 2;
        b = (s32)(((s64)b2 * 0x55555556) >> 32) - (b2 >> 31);
    }
    MEM_W16(s + 0x1E, (u32)b);
    MEM_W16(s + 0x1C, (u32)b);
    MEM_W16(s + 0x1A, (u32)b);
    V0 = (u32)b;
    R[16] = s0v;
    R[17] = s1v;
}

#define T_PRESSED 0x8006EC1Cu

/* 80071AC4: the save screen's question: first its text (0x800823C8, x
 * 0x20 for the message at 0x8007F6CC, else 0x30; y 0xA8); then a newly
 * pressed confirm button (0x20) or any other button (0x7FF) goes to step
 * 4 with a sound (0, 3, 0x7F, 0x7F) and the port watch's top bit
 * cleared; while it asks for a card (0x8007F6C0) and either port is
 * empty, back to step 2. */
void n_save_Question(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    const u32 s0v = R[16], s1v = R[17];
    if (T_STATE == 0) {
        const u32 m = GV(u32, 0x800823C8u);
        gcall_ra(0x80071B10u, F_TEXT_SET, m, 0, m == GV(u32, 0x8007F6CCu) ? 0x20 : 0x30, 0xA8);
        T_STATE = T_STATE + 1;
        return;
    }
    R[17] = 0x80080000u;
    R[16] = 0x80080000u;
#define PRESSED(ra, cur, b) ((gcall_ra((ra), T_PRESSED, (cur) ? (u32)(s32)(s16)GV(u16, 0x800805CCu) \
        : (u32)(s32)(s16)GV(u16, 0x80080E48u), (cur) ? T_PAD2 : T_PAD2_PREV, (b), R[7]) << 16) != 0)
    int go = 0;
    if (PRESSED(0x80071B40u, 1, 0x20) && !PRESSED(0x80071B60u, 0, 0x20)) go = 1;
    else if (PRESSED(0x80071B7Cu, 1, 0x7FF) && !PRESSED(0x80071B9Cu, 0, 0x7FF)) go = 1;
#undef PRESSED
    if (go) {
        SV_STEP = 4;
        T_STATE = 0;
        gcall_ra(0x80071BD0u, F_T_SOUND, 0, 3, 0x7F, 0x7F);
        SV_PORTS &= 0x7FFFFFFFu;
    } else if (GV(u32, 0x800823C8u) == GV(u32, 0x8007F6C0u)) {
        if (gcall_ra(0x80071C10u, 0x8007E570u, 0, R[5], R[6], R[7]) == 0
            || gcall_ra(0x80071C20u, 0x8007E570u, 1, R[5], R[6], R[7]) == 0)
            SV_STEP = 2;
    }
    R[16] = s0v;
    R[17] = s1v;
}

#define LD_IMAGE   GV(u32, 0x800824A4u)
#define LD_STEP    GV(u32, 0x80082478u)
#define LD_PAD     GV(u32, 0x800824C0u)
#define LD_PAD_CNT GV(u32, 0x800824C4u)

/* 800743E8 (sprite update): the LOAD GAME screen's two backdrop halves
 * (+0x26 which): freed when the image is -1, hidden at -2; on a new
 * image (0x800824A4) its descriptor (0x8007F728, 20 bytes each) set and
 * the half's width and position fixed up for the image's colour mode;
 * images 7 (without a mouse) and 11 shifted one texel, image 4 a line
 * shorter. */
void n_load_Backdrop(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, R[17]);
    const u32 s0v = R[16], s1v = R[17];
    R[16] = 0x80080000u;
    const u32 v = LD_IMAGE;
    if (v == 0xFFFFFFFFu) { free_cur(); goto out; }
    R[17] = 0x80080000u;
    if (v == 0xFFFFFFFEu) {
        const u32 s = T_CUR;
        MEM_W16(s + 0x24, 0xFFFE);
        V0 = MEM_R16(s + 0x20) & 0xFFFDu;
        MEM_W16(s + 0x20, V0);
        goto out;
    }
    {
        u32 s = T_CUR;
        if (MEM_R16(s + 0x24) == v) goto out;
        MEM_W16(s + 0x24, GV(u16, 0x800824A4u));
        MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 2u);
        gcall_ra(0x80074494u, F_SPRITE_SET_IMAGE, s, 0x8007F728u + MEM_R16(s + 0x24) * 20, R[6], R[7]);
        s = T_CUR;
        if (MEM_R16(s + 0x26) == 0) {
            const u32 wd = MEM_R16(s) == 2 ? 0x100 : 0xFF;
            MEM_W16(s + 8, wd);
            MEM_W16(s + 0x14, wd);
            goto out;
        }
        if (MEM_R16(s) == 2) {
            MEM_W16(s + 0x14, 0x3F);
            MEM_W16(s + 8, 0x3F);
            MEM_W16(s + 0x10, 0x1000);
            MEM_W16(s + 2, MEM_R16(s + 2) + 4u);
            goto out;
        }
        MEM_W16(s + 0x14, 0x40);
        MEM_W16(s + 8, 0x40);
        MEM_W16(s + 0x10, 0xFF0);
        MEM_W16(s + 2, MEM_R16(s + 2) + 2u);
        const u32 im = LD_IMAGE;
        if ((im == 7 && T_MOUSE_SAVE != 0x200000u) || im == 0xB) {
            const u32 c = T_CUR;
            MEM_W16(c + 4, MEM_R16(c + 4) + 1u);
        }
        if (LD_IMAGE == 4) {
            const u32 c = T_CUR;
            MEM_W16(c + 0x16, MEM_R16(c + 0x16) - 1u);
        }
    }
out:
    R[16] = s0v;
    R[17] = s1v;
}

/* 800740DC: the LOAD GAME screen's frame: on entering (screen 8) its
 * step 5 (sub-step 0 when black), the window position kept
 * (0x80080618 to 0x800824DC) and the pad type taken; while shown at full
 * brightness, a change of pad type (a DualShock's analogue modes counted
 * as 0x400000) counted for 16 frames (none when going from 0x400000 to
 * a digital pad) and then, if it differs from the screen's, the screen
 * rebuilt (step 1, sub-step 4). Then the step of the table at 0x8007FE8C
 * and the frame count (0x800824B8). */
void n_load_Frame(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
#define PAD_TYPE() ((GV(u32, 0x80062ED0u) & 0x3000) ? 0x400000u : GV(u32, 0x80062E38u))
    if (T_SCREEN == 8) {
        LD_STEP = 5;
        if (T_FADE == 0) GV(u32, 0x8008247Cu) = 0;
        GV(u32, 0x800824DCu) = GV(u32, 0x80080618u);
        LD_PAD_CNT = 0;
        T_MOUSE_SAVE = PAD_TYPE();
        GV(u32, 0x800824C8u) = 0xFFFFFFFFu;
        LD_PAD = T_MOUSE_SAVE;
    }
    if (LD_STEP != 0 && !(T_FADE < 128)) {
        const u32 pad = PAD_TYPE();
        if (pad != LD_PAD) {
            LD_PAD = pad;
            LD_PAD_CNT = (T_MOUSE_SAVE == 0x400000u && pad == 0x80000u) ? 0 : 0x10;
        }
        if (!((s32)LD_PAD_CNT < 16) && T_MOUSE_SAVE != LD_PAD) {
            LD_STEP = 1;
            GV(u32, 0x8008247Cu) = 4;
            GV(u32, 0x80082480u) = 0;
            GV(u32, 0x800824B0u) = 0;
        }
    }
#undef PAD_TYPE
    gcall_ra(0x80074288u, GV(u32, 0x8007FE8Cu + (LD_STEP << 2)), R[4], R[5], R[6], R[7]);
    V0 = GV(u32, 0x800824B8u) + 1;
    GV(u32, 0x800824B8u) = V0;
}

#define SV_PRESSED 0x8007D590u

/* 8007CEF0: the save screen's yes / no: first the text (0x8007D70C, with
 * the message 0x80080268) and the cursor on the second answer; then
 * cancel (any of 0x7FF newly, or confirm on "no") restores the answer
 * kept in 0x8008255C and goes to step 8, confirm on "yes" to step 10,
 * each with its sound; up / down (0x800 / 0x40, newly) swap the answer
 * with a sound. 0x800825A0 is cleared unless both are held. */
void n_save_YesNo(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, R[16]);
    const u32 s0v = R[16], s1v = R[17];
    R[17] = 0x80080000u;
    if (GV(u32, 0x80082538u) == 0) {
        GV(u32, 0x8008257Cu) = 0x80080268u;
        gcall_ra(0x8007CF20u, 0x8007D70Cu, R[4], R[5], R[6], R[7]);
        R[16] = 1;
        GV(u32, 0x80082558u) = 1;
        gcall_ra(0x8007CF3Cu, F_TEXT_CURSOR, 1, 0, 1, R[7]);
        GV(u32, 0x800825A0u) = 1;
        GV(u32, 0x80082538u) = GV(u32, 0x80082538u) + 1;
        goto out;
    }
    R[16] = 0x80080000u;
#define P(ra, b) ((gcall_ra((ra), SV_PRESSED, (u32)(s32)(s16)GV(u16, 0x800805CCu), (b), R[6], R[7]) << 16) != 0)
#define Q(ra, b) ((gcall_ra((ra), SV_PRESSED, (u32)(s32)(s16)GV(u16, 0x80080E48u), (b), R[6], R[7]) << 16) != 0)
    {
        int cancel = 0, yes = 0, swap = 0;
        if (P(0x8007CF64u, 0x7FF) && !Q(0x8007CF7Cu, 0x7FF)) cancel = 1;
        else if (P(0x8007CF94u, 0x20) && !Q(0x8007CFACu, 0x20)) {
            if (GV(u32, 0x80082558u) != 0) cancel = 1;
            else yes = 1;
        } else {
            R[16] = 0x80080000u;
            if (P(0x8007D038u, 0x800) && !Q(0x8007D050u, 0x800)) swap = 1;
            else if (P(0x8007D068u, 0x40) && !Q(0x8007D080u, 0x40)) swap = 1;
        }
        if (cancel) {
            gcall_ra(0x8007D000u, F_T_SOUND, 0, 3, 0x7F, 0x7F);
            GV(u32, 0x80082534u) = 8;
            GV(u32, 0x80082538u) = 0;
            GV(u32, 0x80082558u) = GV(u32, 0x8008255Cu);
        } else if (yes) {
            gcall_ra(0x8007CFDCu, F_T_SOUND, 0, 2, 0x7F, 0x7F);
            GV(u32, 0x80082534u) = 0xA;
            GV(u32, 0x80082538u) = 0;
        } else if (swap) {
            gcall_ra(0x8007D0A0u, F_T_SOUND, 0, 1, 0x7F, 0x7F);
            const u32 a = GV(u32, 0x80082558u) ^ 1;
            GV(u32, 0x80082558u) = a;
            gcall_ra(0x8007D0BCu, F_TEXT_CURSOR, a, 0, 1, R[7]);
        }
    }
    R[16] = 0x80080000u;
    if (!(P(0x8007D0CCu, 0x800) && P(0x8007D0E4u, 0x40))) GV(u32, 0x800825A0u) = 0;
#undef P
#undef Q
out:
    R[16] = s0v;
    R[17] = s1v;
}

/* 800707C0 (text, x, y, packet pointer, ordering-table slot, size): a
 * line of large glyphs as textured quads (size * 8 / 256 pixels square,
 * glyph c at u (c & 31) * 8, v (c >> 5) * 8 - 0x38 of tpage 0x16, CLUT
 * row 0x1E3 + the text colour), offset by the screen offset doubled,
 * shaded by the fade below full brightness; up to an 0xFF or 0xFE. */
void n_title_BigText(void) {
    FRAME(0x40);
    MEM_W32(sp + 0x34, R[23]);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x18, R[16]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x2C, R[21]);
    MEM_W32(sp + 0x30, R[22]);
    MEM_W32(sp + 0x38, R[31]);
    MEM_W32(sp + 0x20, R[18]);
    MEM_W32(sp + 0x1C, R[17]);
    u32 sv[8];
    for (int k = 0; k < 8; k++) sv[k] = R[16 + k];
    R[23] = MEM_R32(sp + 0x50);
    const u32 size = MEM_R32(sp + 0x54);
    R[20] = A0;
    R[16] = A3;
    R[19] = 0x80080000u;
    R[21] = 0x80080610u;
    R[22] = 0x80080000u;
    MEM_W16(sp + 0x12, A2);
    MEM_W16(sp + 0x10, A1);
    R[18] = (u32)((s32)(size << 3) >> 8);
    const u32 st = R[18];
    for (;;) {
        const u32 c = MEM_R8(R[20]);
        R[17] = c;
        R[20]++;
        if (c == 0xFF || c == 0xFE) break;
        gcall_ra(0x8007083Cu, F_SET_POLY_FT4, MEM_R32(R[16]), R[5], R[6], R[7]);
        const u32 p = MEM_R32(R[16]);
        MEM_W16(p + 0xE, ((GV(u16, 0x80080EF8u) + 0x1E3u) << 6) | 0x17);
        const u32 x = MEM_R16(sp + 0x10) + ((u32)(s32)T_OFS_X << 1);
        const u32 y = MEM_R16(sp + 0x12) + ((u32)(s32)T_OFS_Y << 1);
        MEM_W16(p + 8, x);
        MEM_W16(p + 0xA, y);
        MEM_W16(p + 0x10, x + st);
        MEM_W16(p + 0x12, y);
        MEM_W16(p + 0x18, x);
        MEM_W16(p + 0x1A, y + st);
        MEM_W16(p + 0x20, x + st);
        MEM_W16(p + 0x22, y + st);
        const u32 u = (c & 0x1F) << 3, v = (c >> 5) << 3;
        MEM_W8(p + 0xC, u);
        MEM_W8(p + 0xD, v - 0x38);
        MEM_W8(p + 0x14, u + 8);
        MEM_W8(p + 0x15, v - 0x38);
        MEM_W8(p + 0x1C, u);
        MEM_W8(p + 0x1D, v - 0x30);
        MEM_W8(p + 0x24, u + 8);
        MEM_W8(p + 0x25, v - 0x30);
        MEM_W16(p + 0x16, 0x16);
        gcall_ra(0x800709ACu, F_SET_SEMI, p, 0, R[6], R[7]);
        if (T_FADE == 0x80) {
            gcall_ra(0x800709C8u, F_SET_SHADE_TEX, MEM_R32(R[16]), 1, R[6], R[7]);
        } else {
            gcall_ra(0x800709DCu, F_SET_SHADE_TEX, MEM_R32(R[16]), 0, R[6], R[7]);
            const u32 f = (u32)T_FADE;
            MEM_W8(MEM_R32(R[16]) + 4, f);
            MEM_W8(MEM_R32(R[16]) + 5, f);
            MEM_W8(MEM_R32(R[16]) + 6, f);
        }
        gcall_ra(0x80070A2Cu, F_ADD_PRIM, ((u32)BUF << 10) + OT_PRIMS + (R[23] << 2),
                 MEM_R32(R[16]), R[6], R[7]);
        MEM_W32(R[16], MEM_R32(R[16]) + 0x28);
        MEM_W16(sp + 0x10, MEM_R16(sp + 0x10) + st);
        LOOP_POLL(0x80070A48u);
    }
    for (int k = 0; k < 8; k++) R[16 + k] = sv[k];
}

#define SV_PORT   GV(u32, 0x800823CCu)
#define SV_TRIES(p) GV(u32, 0x800823A8u + ((p) << 2))
#define SV_CARD(p)  GV(u32, 0x800823B0u + ((p) << 2))
#define SV_MSG    GV(u32, 0x800823C8u)

/* 80072430: the save screen reading the card in the chosen port
 * (0x800823CC): first its message (0x8007F6BC); after two frames, the
 * card's state (0x8007AE08) until it reads the same five times; then:
 * 1 or 2, or 3, step 3 or 3 with their messages (0x8007F6D4, 0x8007F6C0,
 * 0x8007F6CC); 0 (a formatted card) reads its directory: with none of
 * the game's files, step 3 (0x8007F6C8); else the slot list is built
 * (80073F08, 8007E9F8 into 0x800823D8), as many empty slots (0xFF) as
 * there are free blocks marked 0, the rest 1, and step 7. */
void n_save_ReadCard(void) {
    FRAME(0x38);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x2C, R[21]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x20, R[18]);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x18, R[16]);
    u32 sv[6];
    for (int k = 0; k < 6; k++) sv[k] = R[16 + k];
    R[20] = 0x80080000u;
    if (T_STATE == 0) {
        gcall_ra(0x80072474u, F_TEXT_SET, GV(u32, 0x8007F6BCu), 0, 0x30, 0xA8);
        T_LINE_H = 0xF;
        T_STATE2 = 0;
        T_STATE = T_STATE + 1;
        const u32 p = SV_PORT;
        SV_TRIES(p) = 0;
        SV_CARD(p) = 0xFFFFFFFFu;
        goto out;
    }
    if (T_STATE2 < 2) { T_STATE2 = T_STATE2 + 1; goto out; }
    R[21] = 0x80080000u;
    {
        const u32 p = SV_PORT;
        R[16] = 0x800823A8u;
        if ((s32)SV_TRIES(p) < 5) {
            const s32 r = (s16)gcall_ra(0x8007251Cu, 0x8007AE08u, p, R[5], R[6], R[7]);
            if (r == -1) goto out;
            const u32 q = SV_PORT;
            if ((u32)r != SV_CARD(q)) { SV_TRIES(q) = 0; SV_CARD(q) = (u32)r; }
            SV_TRIES(SV_PORT) = SV_TRIES(SV_PORT) + 1;
            goto out;
        }
        R[17] = SV_CARD(p);
        const s32 st = (s32)R[17];
        if (st == 1) { SV_STEP = 3; T_STATE = 0; SV_MSG = GV(u32, 0x8007F6D4u); goto out; }
        if (st == 2) { SV_STEP = 3; T_STATE = 0; SV_MSG = GV(u32, 0x8007F6C0u); goto out; }
        if (st == 3) { SV_STEP = 3; T_STATE = 0; SV_MSG = GV(u32, 0x8007F6CCu); goto out; }
        if (st != 0) goto out;
        R[19] = 0x80084628u;
        R[16] = (u32)(s32)(s16)gcall_ra(0x800725E4u, 0x8007E8A4u, GV(u32, 0x8007F720u + (p << 2)), R[19], R[6], R[7]);
        R[18] = gcall_ra(0x800725F8u, 0x8007E9B0u, R[19], R[16], R[6], R[7]);
        if (gcall_ra(0x80072604u, 0x8007E928u, R[16], R[5], R[6], R[7]) == 0) {
            SV_STEP = 3;
            T_STATE = 0;
            SV_MSG = GV(u32, 0x8007F6C8u);
        } else {
            gcall_ra(0x80072634u, 0x80073F08u, R[16], R[5], R[6], R[7]);
            const u32 n = R[16];
            R[16] = 0x800823D8u;
            MEM_W32(sp + 0x10, R[16]);
            gcall_ra(0x80072658u, 0x8007E9F8u, 0x80082408u, R[19], n, SV_PORT);
            const u32 slots = 0x800823D8u;
            s32 used = 0, i = 0;
            const s32 fr = (s32)R[18];
            if (0 < fr) {
                for (;;) {
                    i = 0;
                    int done = 0;
                    for (;;) {
                        if (MEM_R8(slots + (u32)i) == 0xFF) {
                            used++;
                            MEM_W8(slots + (u32)i, 0);
                            if (!(used < fr)) { done = 1; break; }
                        }
                        i++;
                        if (!(i < 15)) break;
                        LOOP_POLL(0x800726A0u);
                    }
                    if (done || !(used < fr)) break;
                    LOOP_POLL(0x800726A8u);
                }
            }
            if (i < 15) {
                for (;;) {
                    if (MEM_R8(slots + (u32)i) == 0xFF) MEM_W8(slots + (u32)i, 1);
                    i++;
                    if (!(i < 15)) break;
                    LOOP_POLL(0x800726E8u);
                }
            }
            GV(u8, 0x800823E7u) = 0xFF;
            SV_PORT = 0;
            GV(u32, 0x800823D0u) = 0xF;
            SV_STEP = 7;
            T_STATE = 0;
        }
        SV_PORTS |= 0x80000000u;
    }
out:
    for (int k = 0; k < 6; k++) R[16 + k] = sv[k];
}

#define SV_SEL     GV(u32, 0x800823CCu)
#define SV_TOP     GV(u32, 0x800823D0u)
#define SV_REPEAT  GV(u32, 0x800823E8u)
#define SV_RATE    GV(u32, 0x800823ECu)

/* 800727AC: the save screen's slot list (15 slots and "cancel", four
 * shown from 0x800823D0): first the text (0x80072CF8, page 0xA) and the
 * two scroll arrows (image 0x8007F1F8, update 80073E98); then cancel
 * (0x7FF newly, or confirm on the 16th entry) goes back to the card
 * check (step 4 with a card in, else 5); up / down (0x800 / 0x40, held,
 * repeating every 0x800823EC frames) move the choice with a sound,
 * scrolling the list; confirm on a slot that can be written (0, 1 or
 * 0xFE) goes to step 0xA (page 0xB over a save, 0xC on an empty slot),
 * on another to step 8, each with its sound. 0x800823F0 is cleared
 * unless both directions are held. */
void n_save_SlotList(void) {
    menu_mouse_savelist((int)GV(u32, 0x800823CCu), (int)GV(u32, 0x800823D0u));
    FRAME(0x28);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x1C, R[19]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x14, R[17]);
    u32 sv[4];
    for (int k = 0; k < 4; k++) sv[k] = R[16 + k];
    R[16] = 0x80080000u;
    if (T_STATE == 0) {
        GV(u32, 0x800823F4u) = 0xA;
        gcall_ra(0x800727E0u, 0x80072CF8u, R[4], R[5], R[6], R[7]);
        R[17] = 0;
        R[19] = SPRITES;
        R[18] = 0x80073E98u;
        SV_REPEAT = 8;
        GV(u32, 0x800823F0u) = 1;
        GV(u16, 0x800813D8u) = 0x10;
        GV(u16, 0x800813DAu) = 0x1C;
        T_STATE = T_STATE + 1;
        for (;;) {
            const u32 i = gcall_ra(0x80072838u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != 0xFFFFFFFFu) {
                const u32 s = SPR(i);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6u);
                gcall_ra(0x80072870u, F_SPRITE_SET_IMAGE, s, 0x8007F1F8u, R[6], R[7]);
                MEM_W16(s + 0x10, 0xE0);
                MEM_W16(s + 0xE, MEM_R16(s + 0xE) + 1u);
                if (R[17] == 0) { MEM_W16(s + 0x12, 0x180); MEM_W16(s + 4, MEM_R16(s + 4) + 8u); }
                else { MEM_W16(s + 0x12, 0xC20); MEM_W16(s + 4, MEM_R16(s + 4) + 0x10u); }
                const u32 v6 = MEM_R16(s + 6);
                MEM_W16(s + 0x14, 9);
                MEM_W16(s + 8, 9);
                MEM_W16(s + 0x16, 8);
                MEM_W16(s + 0xA, 8);
                MEM_W16(s + 0x18, 1);
                MEM_W32(s + 0x34, 0x80073E98u);
                MEM_W16(s + 6, v6 + 0xD0);
            }
            R[17]++;
            if (!((s32)R[17] < 2)) break;
            LOOP_POLL(0x800728E8u);
        }
        GV(u32, 0x800823F8u) = 1;
        SV_RATE = 8;
        goto out;
    }
    R[17] = 0x80080000u;
    R[16] = 0x80080000u;
#define P(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x800805CCu), T_PAD2, (b), R[7]) << 16) != 0)
#define Q(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x80080E48u), T_PAD2_PREV, (b), R[7]) << 16) != 0)
    {
        int cancel = 0;
        if (P(0x80072920u, 0x7FF) && !Q(0x80072940u, 0x7FF)) cancel = 1;
        else if (P(0x8007295Cu, 0x800) || P(0x80072978u, 0x40)) {
            if (SV_REPEAT != 0) {
                SV_REPEAT = SV_REPEAT - 1;
            } else {
                const u32 r = SV_RATE;
                SV_REPEAT = r;
                if (!((s32)r < 2) || (T_FRAMES & 1) != 0)
                    gcall_ra(0x80072AC4u, F_T_SOUND, 0, 1, 0x7F, 0x7F);
                if (P(0x80072ADCu, 0x800)) {
                    s32 sel = (s32)SV_SEL - 1;
                    SV_SEL = (u32)sel;
                    if (sel < 0) SV_SEL = 0xF;
                    const u32 c = SV_SEL;
                    s32 d = (s32)(c - SV_TOP);
                    if (d < 0) d += 0x10;
                    if (!(d < 5)) SV_TOP = c;
                } else {
                    const s32 sel = (s32)SV_SEL + 1;
                    SV_SEL = (u32)sel;
                    if (!(sel < 16)) SV_SEL = 0;
                    const u32 c = SV_SEL;
                    s32 d = (s32)(c - SV_TOP);
                    if (d < 0) d += 0x10;
                    if (!(d < 5)) {
                        const s32 t = (s32)c - 4;
                        SV_TOP = (u32)t;
                        if (t < 0) SV_TOP = c + 0xC;
                    }
                }
                R[17] = 0x80080000u;
                gcall_ra(0x80072B98u, 0x80072CF8u, R[4], R[5], R[6], R[7]);
            }
        } else {
            SV_REPEAT = 0;
            R[18] = 8;
            SV_RATE = 8;
            if (P(0x80072BC4u, 0x20) && !Q(0x80072BE4u, 0x20)) {
                R[17] = 0x80080000u;
                const u32 sel = SV_SEL;
                if (sel == 15) {
                    LOOP_POLL(0x80072BFCu);
                    cancel = 1;
                } else {
                    R[16] = 0x800823D8u;
                    const u32 b = MEM_R8(0x800823D8u + sel);
                    if (b < 2 || b == 0xFE) {
                        gcall_ra(0x80072C40u, F_T_SOUND, 0, 4, 0x7F, 0x7F);
                        SV_STEP = 0xA;
                        GV(u32, 0x800823F4u) = MEM_R8(0x800823D8u + SV_SEL) != 0 ? 0xB : 0xC;
                    } else {
                        gcall_ra(0x80072C88u, F_T_SOUND, 0, 2, 0x7F, 0x7F);
                        SV_STEP = R[18];
                    }
                    T_STATE = 0;
                }
            }
        }
        if (cancel) {
            gcall_ra(0x800729A0u, F_T_SOUND, 0, 3, 0x7F, 0x7F);
            GV(u32, 0x800823B0u) = gcall_ra(0x800729A8u, 0x8007E570u, 0, R[5], R[6], R[7]) ? 2 : 0;
            GV(u32, 0x800823B4u) = gcall_ra(0x800729CCu, 0x8007E570u, 1, R[5], R[6], R[7]) ? 2 : 0;
            if (GV(u32, 0x800823B0u) == 2 || GV(u32, 0x800823B4u) == 2) {
                SV_STEP = 4;
                SV_PORTS &= 0x7FFFFFFFu;
            } else {
                SV_STEP = 5;
            }
            T_STATE = 0;
            GV(u32, 0x800823F8u) = 0;
            SV_SEL = SV_PORTS & 1;
            goto out;
        }
    }
    R[17] = 0x80080000u;
    R[16] = 0x80080000u;
    if (!(P(0x80072CB0u, 0x800) && P(0x80072CCCu, 0x40))) GV(u32, 0x800823F0u) = 0;
#undef P
#undef Q
out:
    for (int k = 0; k < 4; k++) R[16 + k] = sv[k];
}

/* 80070254 (text, brightness, x, y; on the stack: packet pointer,
 * ordering-table slot, mode, size): the save and load screens' text,
 * 16-bit codes: 0xFFFF end, 0xFFFE new line (the line height times the
 * size / 256), 0xFF00 nothing, 0xFCnn colour, 0xFAnn x move, 0xF9nn
 * brightness, 0xF8nn line height, 0xF7nn y move (signed); other codes
 * with the top bit a space, else a 14 x 14 glyph (18 a row; from 0x120
 * the second texture page) as a textured quad of size * 14 / 256: CLUT
 * row 0x1E3 + colour (mode 1: 0x3FD4), semi-transparent unless at full
 * brightness or mode 2 (mode 0 additive, else subtractive), shaded by
 * brightness * fade * the code's brightness. Returns past the end. */
void n_title_CodeText(void) {
    FRAME(0x48);
    MEM_W32(sp + 0x24, R[17]);
    MEM_W32(sp + 0x40, R[30]);
    MEM_W32(sp + 0x28, R[18]);
    MEM_W32(sp + 0x30, R[20]);
    MEM_W32(sp + 0x34, R[21]);
    MEM_W32(sp + 0x38, R[22]);
    MEM_W32(sp + 0x3C, R[23]);
    MEM_W32(sp + 0x44, R[31]);
    MEM_W32(sp + 0x2C, R[19]);
    MEM_W32(sp + 0x20, R[16]);
    u32 sv[8];
    for (int k = 0; k < 8; k++) sv[k] = R[16 + k];
    const u32 sfp = R[30];
    R[17] = MEM_R32(sp + 0x58);
    R[30] = MEM_R32(sp + 0x60);
    const u32 size = MEM_R32(sp + 0x64);
    R[18] = A0;
    R[20] = A1;
    R[21] = 0x80;
    R[22] = 0x80080000u;
    R[23] = 0x80080610u;
    MEM_W32(sp + 0x50, A2);
    MEM_W16(sp + 0x12, A3);
    MEM_W32(sp + 0x18, size << 3);
    const u32 mode = R[30], br = R[20];
    for (;;) {
        if (MEM_R16(R[18]) == 0xFFFF) { V0 = R[18] + 2; goto out; }
        MEM_W16(sp + 0x10, MEM_R16(sp + 0x50));
        R[19] = (u32)((s32)((MEM_R32(sp + 0x18) - MEM_R32(sp + 0x64)) << 1) >> 8);
        const u32 st = R[19];
        for (;;) {
            const u32 c = MEM_R16(R[18]);
            R[16] = c;
            R[18] += 2;
            if (c == 0xFFFF) { V0 = R[18]; goto out; }
            if (c == 0xFFFE) {
                MEM_W16(sp + 0x12, MEM_R16(sp + 0x12)
                        + (u32)((s32)((u32)T_LINE_H * MEM_R32(sp + 0x64)) >> 8));
                LOOP_POLL(0x80070784u);
                break;
            }
            if (c == 0xFF00) { LOOP_POLL(0x80070300u); continue; }
            const u32 hi = c & 0xFF00, lo = c & 0xFF;
            if (hi == 0xFC00) { GV(u32, 0x80080EF8u) = lo; LOOP_POLL(0x8007031Cu); continue; }
            if (hi == 0xFA00) { MEM_W16(sp + 0x10, MEM_R16(sp + 0x10) + lo); LOOP_POLL(0x80070338u); continue; }
            if (hi == 0xF900) { R[21] = lo; LOOP_POLL(0x80070348u); continue; }
            if (hi == 0xF800) { GV(u32, 0x800823A4u) = lo; LOOP_POLL(0x80070360u); continue; }
            if (hi == 0xF700) {
                MEM_W16(sp + 0x12, MEM_R16(sp + 0x12) + (lo < 0x80 ? lo : lo + 0xFF00u));
                LOOP_POLL(0x80070398u);
                continue;
            }
            if (!(c & 0x8000)) {
                gcall_ra(0x800703B4u, F_SET_POLY_FT4, MEM_R32(R[17]), R[5], R[6], R[7]);
                const u32 p = MEM_R32(R[17]);
                MEM_W16(p + 0xE, mode == 1 ? 0x3FD4u : (((GV(u16, 0x80080EF8u) + 0x1E3u) << 6) | 0x17));
                const u32 x = MEM_R16(sp + 0x10) + ((u32)(s32)T_OFS_X << 1);
                const u32 y = MEM_R16(sp + 0x12) + ((u32)(s32)T_OFS_Y << 1);
                MEM_W16(p + 8, x);
                MEM_W16(p + 0xA, y);
                MEM_W16(p + 0x10, x + st);
                MEM_W16(p + 0x12, y);
                MEM_W16(p + 0x18, x);
                MEM_W16(p + 0x1A, y + st);
                MEM_W16(p + 0x20, x + st);
                MEM_W16(p + 0x22, y + st);
                const u32 g = c < 0x120 ? c : ((c - 0x120) & 0xFFFF);
                const u32 tx = c < 0x120 ? 0x140 : 0x180;
                const u32 q = g / 18, r = (g - q * 18) & 0xFFFF;
                const u32 u = r * 14, v = (q & 0xFFFF) * 14;
                MEM_W8(p + 0xC, u);
                MEM_W8(p + 0xD, v);
                MEM_W8(p + 0x14, u + 14);
                MEM_W8(p + 0x15, v);
                MEM_W8(p + 0x1C, u);
                MEM_W8(p + 0x1D, v + 14);
                MEM_W8(p + 0x24, u + 14);
                MEM_W8(p + 0x25, v + 14);
                u32 semi;
                if (br == 0x80 || mode == 2) {
                    MEM_W16(p + 0x16, (tx >> 6) | 0x10);
                    semi = 0;
                } else {
                    MEM_W16(p + 0x16, (tx >> 6) | (mode != 0 ? 0x50 : 0x30));
                    semi = 1;
                }
                gcall_ra(0x8007065Cu, F_SET_SEMI, MEM_R32(R[17]), semi, R[6], R[7]);
                if (br == 0x80 && (u32)T_FADE == br && R[21] == br) {
                    gcall_ra(0x8007068Cu, F_SET_SHADE_TEX, MEM_R32(R[17]), 1, R[6], R[7]);
                } else {
                    gcall_ra(0x800706A0u, F_SET_SHADE_TEX, MEM_R32(R[17]), 0, R[6], R[7]);
                    const u32 col = (u32)((s32)(br * (u32)T_FADE * R[21]) >> 14);
                    MEM_W8(MEM_R32(R[17]) + 4, col);
                    MEM_W8(MEM_R32(R[17]) + 5, col);
                    MEM_W8(MEM_R32(R[17]) + 6, col);
                }
                gcall_ra(0x8007073Cu, F_ADD_PRIM, ((u32)BUF << 10) + (MEM_R32(sp + 0x5C) << 2) + OT_PRIMS,
                         MEM_R32(R[17]), R[6], R[7]);
                MEM_W32(R[17], MEM_R32(R[17]) + 0x28);
            }
            MEM_W16(sp + 0x10, MEM_R16(sp + 0x10) + st);
            LOOP_POLL(0x80070758u);
        }
    }
out:
    for (int k = 0; k < 8; k++) R[16 + k] = sv[k];
    R[30] = sfp;
}

#define LD_SUB     GV(u32, 0x8008247Cu)
#define LD_MSG     GV(u32, 0x80082480u)
#define LD_AIMED   GV(u32, 0x800824CCu)
#define MOUSE_X    GV(u32, 0x80062DDCu)
#define MOUSE_Y    GV(u32, 0x80062DE0u)

/* 80077824: the mouse set-up screen (LOAD GAME's step for a mouse):
 * 0: on the third frame load its pictures (file 0x2B to 0x800F8000 once,
 * each TIM uploaded), its texts, a white block and a CLUT (0x8006C1C8),
 * two backdrop sprites (update 8007A7D0); 1: fade in, the arrow sprite
 * (8007F750, update 80077F3C); 2: without a mouse, or with up and down
 * held, done (sound 3); a click within 32 of the target (the window at
 * 0x800824D0 doubled, against the mouse less 0xA0 / 0x84) keeps the
 * window's position from it (0x800824DC, 0x80080618); 3: fade out, to
 * screen 9 or back to the LOAD GAME menu. Each frame, once aimed, a
 * line says whether the mouse is on screen. */
void n_load_MouseSetup(void) {
    FRAME(0x60);
    MEM_W32(sp + 0x48, R[18]);
    MEM_W32(sp + 0x40, R[16]);
    MEM_W32(sp + 0x58, R[31]);
    MEM_W32(sp + 0x54, R[21]);
    MEM_W32(sp + 0x50, R[20]);
    MEM_W32(sp + 0x4C, R[19]);
    MEM_W32(sp + 0x44, R[17]);
    u32 sv[6];
    for (int k = 0; k < 6; k++) sv[k] = R[16 + k];
    R[18] = 0x80080000u;
    const u32 sub = LD_SUB;
    R[16] = sub;
#define P(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x800805CCu), T_PAD2, (b), R[7]) << 16) != 0)
#define Q(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x80080E48u), T_PAD2_PREV, (b), R[7]) << 16) != 0)
    if (sub == 0) {
        const u32 c = LD_MSG + 1;
        LD_MSG = c;
        if (c != 3) goto tail;
        if (GV(u32, 0x800824C8u) != 7) {
            GV(u32, 0x800824C8u) = 7;
            MEM_W32(sp + 0x10, 0x800F8000u);
            gcall_ra(0x800778B0u, F_LOAD_FILE, 0x8006C1B4u, 0x8005854Cu, 0x8007FDCCu, 0x2B);
            R[19] = 0x800F8000u;
            R[18] = GV(u32, 0x800F8000u);
            R[17] = 0;
            if ((s32)R[16] < (s32)R[18]) {
                R[16] = 0x800F8000u;
                for (;;) {
                    const u32 off = MEM_R32(R[16] + 4);
                    R[16] += 4;
                    R[17]++;
                    gcall_ra(0x800778F0u, F_T_UPLOAD_TIM, R[19] + off, 0, R[6], R[7]);
                    if (!((s32)R[17] < (s32)R[18])) break;
                    LOOP_POLL(0x800778F4u);
                }
            }
        }
        LD_IMAGE = 0xA;
        gcall_ra(0x80077920u, F_TEXT_SET, 0x8007FB0Cu, 0, 0x10, 0xB8);
        R[17] = 0;
        LD_MSG = 0xFFFFFFFFu;
        T_FADE = T_FADE + 8;
        gcall_ra(0x80077958u, F_TEXT_SET, 0x8007FC04u, 1, 0xC, 0x30);
        R[16] = 0x140;
        for (u32 k = 0; k < 0x20; k++) MEM_W8(sp + 0x20 + k, GV(u8, 0x8006C1C8u + k));
        MEM_W16(sp + 0x1A, 0x18C);
        MEM_W16(sp + 0x1C, 0x40);
        MEM_W16(sp + 0x18, 0x140);
        MEM_W16(sp + 0x1E, 0x2C);
        gcall_ra(0x80077A14u, F_CLEAR_IMAGE, sp + 0x18, 0xFF, 0xFF, 0xFF);
        MEM_W16(sp + 0x1A, 0x1B8);
        MEM_W16(sp + 0x1C, 0x10);
        MEM_W16(sp + 0x18, 0x140);
        MEM_W16(sp + 0x1E, 1);
        gcall_ra(0x80077A3Cu, F_LOAD_IMAGE, sp + 0x18, sp + 0x20, R[6], R[7]);
        gcall_ra(0x80077A44u, F_DRAW_SYNC, 0, R[5], R[6], R[7]);
        R[19] = SPRITES;
        R[18] = 0x8007A7D0u;
        for (;;) {
            const u32 i = gcall_ra(0x80077A5Cu, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != 0xFFFFFFFFu) {
                const u32 s = SPR(i);
                R[16] = s;
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 2, 0x15);
                MEM_W16(s + 6, 0x8C);
                MEM_W16(s + 8, 0x100);
                MEM_W16(s + 0, 0);
                MEM_W16(s + 4, 0);
                MEM_W16(s + 0x14, 0x12C);
                MEM_W16(s + 0x20, f | 0xE);
                if (R[17] == 0) { MEM_W16(s + 0x16, 0x2C); MEM_W16(s + 0xA, 0x2C); MEM_W16(s + 0x12, 0xB40); }
                else { MEM_W16(s + 0x16, 0x22); MEM_W16(s + 0xA, 0x22); MEM_W16(s + 0x12, 0x2C0); }
                MEM_W16(s + 0xC, 0x140);
                MEM_W16(s + 0xE, 0x1B8);
                MEM_W16(s + 0x10, 0xA0);
                MEM_W16(s + 0x18, 3);
                MEM_W32(s + 0x34, 0x8007A7D0u);
            }
            R[17]++;
            if (!((s32)R[17] < 2)) break;
            LOOP_POLL(0x80077B04u);
        }
        GV(u32, 0x80082484u) = 0;
        MEM_W16(sp + 0x18, 0x17E);
        MEM_W16(sp + 0x1A, 0x1E3);
        MEM_W16(sp + 0x1C, 2);
        MEM_W16(sp + 0x1E, 4);
        LD_SUB = LD_SUB + 1;
        gcall_ra(0x80077B54u, F_CLEAR_IMAGE, sp + 0x18, 0, 0, 0);
        GV(u8, 0x80062DECu) = 1;
        LD_AIMED = 0;
        goto tail;
    }
    R[17] = 1;
    if (sub == 1) {
        const s32 f = T_FADE + 8;
        T_FADE = f;
        if (f < 128) goto tail;
        T_FADE = 0x80;
        const u32 i = gcall_ra(0x80077BA4u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
        if (i != 0xFFFFFFFFu) {
            const u32 s = SPR(i);
            R[16] = s;
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4u);
            gcall_ra(0x80077BE4u, F_SPRITE_SET_IMAGE, s, 0x8007F750u, R[6], R[7]);
            MEM_W16(s + 0x14, 0xE);
            MEM_W16(s + 8, 0xE);
            MEM_W16(s + 0x16, 0xE);
            MEM_W16(s + 0xA, 0xE);
            MEM_W32(s + 0x34, 0x80077F3Cu);
            const u32 a = MEM_R16(s + 4), b = MEM_R16(s + 0xE);
            MEM_W16(s + 4, a + 0xB6);
            MEM_W16(s + 0xE, b + 1);
        }
        LD_SUB = LD_SUB + 1;
        goto tail;
    }
    if (sub == 2) {
        int quit = 0;
        if (GV(u32, 0x80062E38u) != 0x200000u) quit = 1;
        else {
            R[17] = 0x80080000u;
            R[16] = 0x80080000u;
            if (P(0x80077C64u, 0x800)) {
                R[19] = 0x80060000u;
                if (P(0x80077C80u, 0x40)) quit = 1;
            }
        }
        if (quit) {
            GV(u8, 0x80062DECu) = 0;
            LD_SUB = LD_SUB + 1;
            gcall_ra(0x80077CB0u, F_T_SOUND, 0, 3, 0x7F, 0x7F);
            goto out;
        }
        R[19] = 0x80060000u;
        if ((s32)MOUSE_X < 0) goto tail;
        R[20] = 0x80060000u;
        if ((s32)MOUSE_Y < 0) goto tail;
        if (!P(0x80077CF0u, 0x20)) goto tail;
        if (Q(0x80077D10u, 0x20)) goto tail;
        R[18] = 0x80080000u;
        R[21] = 0x800824D0u;
        R[17] = ((u32)(s32)GV(s16, 0x800824D0u) << 1) - (MOUSE_X - 0xA0);
        R[16] = ((u32)(s32)GV(s16, 0x800824D2u) << 1) - (MOUSE_Y - 0x84);
        gcall_ra(0x80077D60u, F_T_SOUND, 0, 0xC, 0x7F, 0x7F);
        const u32 d = gcall_ra(0x80077D80u, 0x8002A3D8u, R[17] * R[17] + R[16] * R[16], R[5], R[6], R[7]);
        if (!((s32)d < 32)) goto tail;
        gcall_ra(0x80077DA0u, F_TEXT_SET, 0x8007FB84u, 0, 0x10, 0xB8);
        LD_AIMED = 1;
        GV(u32, 0x80082484u) = 1;
        GV(u16, 0x800824DCu) = GV(u16, 0x800824D0u) - (GV(u16, 0x80062DDCu) - 0xA0u);
        GV(u16, 0x800824DEu) = GV(u16, 0x800824D2u) - (GV(u16, 0x80062DE0u) - 0x70u);
        GV(u32, 0x80080618u) = GV(u32, 0x800824DCu);
        goto tail;
    }
    {
        const s32 f = T_FADE - 8;
        T_FADE = f;
        if (f > 0) goto tail;
        T_FADE = 0;
        if (T_SCREEN == 8) {
            T_SCREEN = 9;
            T_STATE2 = 0;
            T_STATE = 0;
        } else {
            gcall_ra(0x80077E58u, F_TEXT_CLEAR, R[4], R[5], R[6], R[7]);
            LD_MSG = 0;
            LD_SUB = 0;
            LD_STEP = R[17];
        }
    }
tail:
    if (T_FADE == 0 || LD_SUB == 3 || LD_AIMED == 0) goto out;
    if ((s32)MOUSE_X < 0 || (s32)MOUSE_Y < 0) {
        R[17] = 0x80080000u;
        if (LD_MSG == 1) goto out;
        R[16] = 1;
        gcall_ra(0x80077EE8u, F_TEXT_SET, 0x8007FAB8u, 1, 0x20, 0x30);
        LD_MSG = 1;
    } else {
        R[16] = 0x80080000u;
        if (LD_MSG == 0) goto out;
        gcall_ra(0x80077F14u, F_TEXT_SET, 0x8007FA8Cu, 1, 0x4C, 0x30);
        LD_MSG = 0;
    }
#undef P
#undef Q
out:
    for (int k = 0; k < 6; k++) R[16 + k] = sv[k];
}

#define LD_ANGLE   GV(u32, 0x80082494u)
#define LD_TARGET  GV(u32, 0x80082498u)
#define LD_TURN    GV(u32, 0x800824A0u)
#define LD_REPEAT  GV(u32, 0x80082484u)
#define LD_CHOICE  GV(u32, 0x800824B0u)

/* 800745B4: the LOAD GAME menu wheel: 0: after 16 frames load its
 * pictures (file 0x27 to 0x800F8000 once), take the pad type, make the
 * title (0x8007FEB0), the wheel's items (6, one a turn of 0x333, or 0x2AA
 * with a mouse or DualShock when the fifth is shown: image 0x8007F764,
 * update 80075040; their one or two lines of text from 0x8007FD34,
 * update 800751A4, centred), the four arrows, and turn the wheel to the
 * last choice; 1: fade in; 2: cancel picks the first item; left / right
 * (0x800 / 0x40) turn it a step with a sound, repeating after 16 frames
 * then every 0x80082484; confirm picks the item in front; while turning
 * the wheel moves 0x80 a frame; 3: fade out to the item's step
 * (0x8007FEC0; the fifth with a DualShock goes to 7); 4: fade out back. */
void n_load_Wheel(void) {
    FRAME(0x48);
    MEM_W32(sp + 0x24, R[17]);
    MEM_W32(sp + 0x20, R[16]);
    MEM_W32(sp + 0x44, R[31]);
    MEM_W32(sp + 0x40, R[30]);
    MEM_W32(sp + 0x3C, R[23]);
    MEM_W32(sp + 0x38, R[22]);
    MEM_W32(sp + 0x34, R[21]);
    MEM_W32(sp + 0x30, R[20]);
    MEM_W32(sp + 0x2C, R[19]);
    MEM_W32(sp + 0x28, R[18]);
    u32 sv[8];
    for (int k = 0; k < 8; k++) sv[k] = R[16 + k];
    const u32 sfp = R[30];
    R[17] = 0x80080000u;
    const u32 sub = LD_SUB;
    R[16] = sub;
#define P(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x800805CCu), T_PAD2, (b), R[7]) << 16) != 0)
#define Q(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x80080E48u), T_PAD2_PREV, (b), R[7]) << 16) != 0)
#define WIDE() (T_MOUSE_SAVE == 0x400000u || T_MOUSE_SAVE == 0x200000u)
    if (sub == 0) {
        const u32 c = LD_MSG + 1;
        LD_MSG = c;
        if (c != 0x10) goto out;
        if (GV(u32, 0x800824C8u) != 3) {
            GV(u32, 0x800824C8u) = 3;
            MEM_W32(sp + 0x10, 0x800F8000u);
            gcall_ra(0x80074648u, F_LOAD_FILE, 0x8006C1B4u, 0x8005854Cu, 0x8007FDCCu, 0x27);
            R[19] = 0x800F8000u;
            R[18] = GV(u32, 0x800F8000u);
            R[17] = 0;
            if ((s32)R[16] < (s32)R[18]) {
                R[16] = 0x800F8000u;
                for (;;) {
                    const u32 off = MEM_R32(R[16] + 4);
                    R[16] += 4;
                    R[17]++;
                    gcall_ra(0x80074688u, F_T_UPLOAD_TIM, R[19] + off, 0, R[6], R[7]);
                    if (!((s32)R[17] < (s32)R[18])) break;
                    LOOP_POLL(0x8007468Cu);
                }
            }
        }
        LD_IMAGE = 0xFFFFFFFEu;
        R[17] = 0x80080000u;
        T_MOUSE_SAVE = GV(u32, 0x80062E38u);
        if (GV(u32, 0x80062ED0u) & 0x3000) T_MOUSE_SAVE = 0x400000u;
        LD_PAD_CNT = 0;
        LD_PAD = T_MOUSE_SAVE;
        R[18] = gcall_ra(0x800746E0u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
        if (R[18] != 0xFFFFFFFFu) {
            const u32 s = SPR(R[18]);
            R[16] = s;
            MEM_W16(s + 0x10, 0x760);
            MEM_W16(s + 0x12, 0x200);
            MEM_W16(s + 0x18, 1);
            MEM_W32(s + 0x30, 0x8007FEB0u);
            MEM_W32(s + 0x34, 0x8007A7D0u);
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x22u);
        }
        R[20] = 0;
        R[30] = WIDE() ? 0x2AA : 0x333;
        R[18] = 0;
        R[23] = 0xFFFFFFFFu;
        R[22] = SPRITES;
        R[21] = 0x8007FD34u;
        for (;;) {
            const u32 i = R[18];
            if (i == 4 && !WIDE()) goto next_item;
            R[17] = gcall_ra(0x800747A4u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (R[17] != R[23]) {
                const u32 s = SPR(R[17]);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4u);
                gcall_ra(0x800747D8u, F_SPRITE_SET_IMAGE, s, 0x8007F764u, R[6], R[7]);
                const u32 w = MEM_R16(s + 0x14);
                MEM_W16(s + 0x24, R[20]);
                MEM_W16(s + 0x26, i);
                MEM_W32(s + 0x34, 0x80075040u);
                MEM_W16(s + 0x14, w + 0x1C);
            }
            if (GV(u32, 0x8007FD34u + (i << 3)) != 0) {
                const u32 j = gcall_ra(0x80074818u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
                if (j != R[23]) {
                    const u32 s = SPR(j);
                    R[16] = s;
                    u32 e = i;
                    const u32 f = MEM_R16(s + 0x20);
                    MEM_W16(s + 0xE, 1);
                    MEM_W16(s + 0x24, R[17]);
                    MEM_W16(s + 0x20, f | 0x20u);
                    if (i == 4 && T_MOUSE_SAVE == 0x400000u) e = 6;
                    const u32 txt = GV(u32, 0x8007FD34u + (e << 3));
                    MEM_W32(s + 0x30, txt);
                    u32 n = 0;
                    if (MEM_R16(txt) != 0xFFFF) {
                        u32 t = txt + 2;
                        for (;;) {
                            n++;
                            const u32 c2 = MEM_R16(t);
                            t += 2;
                            if (c2 == 0xFFFF) break;
                            LOOP_POLL(0x800748A4u);
                        }
                    }
                    MEM_W16(s + 0x26, (u32)((s32)(0x8C - n * 14) >> 1));
                    MEM_W16(s + 0x28, GV(u32, 0x8007FD34u + (e << 3) + 4) != 0 ? 9 : 0x11);
                    R[19] = 0x8007FD34u + (e << 3);
                    MEM_W32(s + 0x34, 0x800751A4u);
                    if (MEM_R32(R[19] + 4) != 0) {
                        const u32 k2 = gcall_ra(0x80074914u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
                        if (k2 != R[23]) {
                            const u32 s2 = SPR(k2);
                            R[16] = s2;
                            const u32 f2 = MEM_R16(s2 + 0x20);
                            MEM_W16(s2 + 0xE, 1);
                            MEM_W16(s2 + 0x24, R[17]);
                            MEM_W16(s2 + 0x20, f2 | 0x20u);
                            const u32 t2 = MEM_R32(R[19] + 4);
                            MEM_W32(s2 + 0x30, t2);
                            u32 m = 0;
                            if (MEM_R16(t2) != 0xFFFF) {
                                u32 t = t2 + 2;
                                for (;;) {
                                    m++;
                                    const u32 c2 = MEM_R16(t);
                                    t += 2;
                                    if (c2 == 0xFFFF) break;
                                    LOOP_POLL(0x80074974u);
                                }
                            }
                            const u32 x = (u32)((s32)(0x8C - m * 14) >> 1);
                            MEM_W16(s2 + 0x26, x);
                            if (i == 3) MEM_W16(s2 + 0x26, x + 6);
                            MEM_W16(s2 + 0x28, 0x1C);
                            MEM_W32(s2 + 0x34, 0x800751A4u);
                        }
                    }
                }
            }
            R[20] += R[30];
        next_item:
            R[18]++;
            if (!((s32)R[18] < 6)) break;
            LOOP_POLL(0x800749C8u);
        }
        R[18] = 0;
        R[21] = 0xFFFFFFFFu;
        R[20] = SPRITES;
        R[19] = 8;
        for (;;) {
            R[17] = gcall_ra(0x800749ECu, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (R[17] != R[21]) {
                const u32 s = SPR(R[17]);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6u);
                gcall_ra(0x80074A20u, F_SPRITE_SET_IMAGE, s, 0x8007F750u, R[6], R[7]);
                MEM_W16(s + 0x14, 0xE);
                MEM_W16(s + 8, 0xE);
                MEM_W16(s + 0x16, 0xE);
                MEM_W16(s + 0xA, 0xE);
                const u32 v6 = MEM_R16(s + 6), ve = MEM_R16(s + 0xE);
                MEM_W16(s + 6, v6 + 0x1C);
                MEM_W16(s + 0xE, ve + 1);
                if (R[18] == 0) { MEM_W16(s + 0x10, 0x600); MEM_W16(s + 4, MEM_R16(s + 4) + 0xA8u); }
                else { MEM_W16(s + 0x10, 0xD00); MEM_W16(s + 4, MEM_R16(s + 4) + 0xB6u); }
                MEM_W16(s + 0x12, 0xA00);
                MEM_W16(s + 0x18, 0);
                MEM_W32(s + 0x34, 0x8007A7D0u);
            }
            R[17] = gcall_ra(0x80074A98u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (R[17] != R[21]) {
                const u32 s = SPR(R[17]);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6u);
                gcall_ra(0x80074ACCu, F_SPRITE_SET_IMAGE, s, 0x8007F750u, R[6], R[7]);
                if (R[18] == 0) { MEM_W16(s + 4, 8); MEM_W16(s + 0x10, 0x640); }
                else { MEM_W16(s + 4, 0x10); MEM_W16(s + 0x10, 0xD40); }
                MEM_W16(s + 6, 0xD0);
                MEM_W16(s + 0x12, 0x940);
                const u32 ve = MEM_R16(s + 0xE);
                MEM_W16(s + 0x14, 8);
                MEM_W16(s + 8, 8);
                MEM_W16(s + 0x16, 8);
                MEM_W16(s + 0xA, 8);
                MEM_W16(s + 0x18, 0);
                MEM_W32(s + 0x34, 0x8007A7F8u);
                MEM_W16(s + 0xE, ve + 1);
            }
            R[18]++;
            R[16] = 0x80080000u;
            if (!((s32)R[18] < 2)) break;
            LOOP_POLL(0x80074B30u);
        }
        R[17] = 0x200000u;
        if (T_MOUSE_SAVE == 0x200000u)
            gcall_ra(0x80074B60u, F_TEXT_SET, 0x8007FC44u, 0, 0x10, 0xB8);
        u32 a = LD_CHOICE;
        if (!((s32)a < 3) && T_MOUSE_SAVE != 0x400000u && T_MOUSE_SAVE != 0x200000u) a = a - 1;
        else a = LD_CHOICE;
        LD_ANGLE = a * R[30];
        LD_SUB = LD_SUB + 1;
        T_FADE = T_FADE + 8;
        goto out;
    }
    if (sub == 1) {
        const s32 f = T_FADE + 0x40;
        T_FADE = f;
        if (f < 128) goto out;
        T_FADE = 0x80;
        LD_SUB = 2;
        LD_MSG = 0;
        LD_REPEAT = 0x10;
        GV(u32, 0x80082488u) = R[16];
        goto out;
    }
    if (sub == 2) {
        if (WIDE()) { R[20] = 0x2AA; R[18] = 0xFFC; }
        else { R[20] = 0x333; R[18] = 0xFFF; }
        const s32 step = (s32)R[20], full = (s32)R[18];
        R[17] = 0x80080000u;
        R[16] = 0x80080000u;
        if (P(0x80074C74u, 0x7FF) && !Q(0x80074C94u, 0x7FF)) {
            LD_TARGET = 0;
            goto pick;
        }
        R[19] = 0x80080000u;
        {
            const u32 ang = LD_ANGLE;
            if ((s32)ang % step != 0) {
                const u32 na = (ang + LD_TURN) & 0xFFF;
                const u32 tgt = LD_TARGET;
                LD_ANGLE = na;
                if ((s32)((tgt - na + 0x40) & 0xFFF) < 129) LD_ANGLE = tgt;
                goto out;
            }
        }
        if (P(0x80074CD0u, 0x800) || P(0x80074CECu, 0x40)) {
            const s32 m = (s32)LD_MSG;
            if (m > 0) { LD_MSG = (u32)(m - 1); goto out; }
            R[17] = 0x80080000u;
            R[16] = 0x80080000u;
            if (P(0x80074D38u, 0x800) && P(0x80074D54u, 0x40)) goto out;
            if (P(0x80074D70u, 0x800)) {
                LD_TURN = 0x80;
                const s32 t = (s32)LD_ANGLE + step;
                LD_TARGET = (u32)t;
                if (!(t < full)) LD_TARGET = 0;
            } else {
                LD_TURN = 0xFFFFFF80u;
                const s32 t = (s32)LD_ANGLE - step;
                LD_TARGET = (u32)t;
                if (t < 0) LD_TARGET = (u32)(full - step);
            }
            R[16] = 0x80080000u;
            if (LD_TURN != 0) gcall_ra(0x80074DF8u, F_T_SOUND, 0, 1, 0x7F, 0x7F);
            LD_ANGLE = (LD_ANGLE + LD_TURN) & 0xFFF;
            LD_MSG = LD_REPEAT;
            goto out;
        }
        LD_MSG = 0;
        LD_REPEAT = 0x10;
        GV(u32, 0x80082488u) = 0;
        if (!P(0x80074E54u, 0x20)) goto out;
        if (Q(0x80074E74u, 0x20)) goto out;
        {
            const s32 q = (s32)LD_ANGLE / step;
            LD_TARGET = (u32)q;
            if (!(q < 2) && !WIDE()) LD_TARGET = (u32)(q + 1);
        }
    pick:
        LD_SUB = LD_SUB + 1;
        gcall_ra(0x80074EFCu, F_T_SOUND, 0, LD_TARGET != 0 ? 2 : 3, 0x7F, 0x7F);
        goto out;
    }
    if (sub == 3) {
        const s32 f = T_FADE - 0x40;
        T_FADE = f;
        if (f > 0) goto out;
        T_FADE = 0;
        gcall_ra(0x80074F60u, F_TEXT_CLEAR, R[4], R[5], R[6], R[7]);
        if (GV(s16, 0x8007FEC0u + (LD_TARGET << 1)) == 5 && T_MOUSE_SAVE == 0x400000u) LD_STEP = 7;
        else LD_STEP = (u32)(s32)GV(s16, 0x8007FEC0u + (LD_TARGET << 1));
        LD_MSG = 0;
        LD_SUB = 0;
        LD_CHOICE = LD_TARGET;
        goto out;
    }
    {
        const s32 f = T_FADE - 8;
        T_FADE = f;
        if (f > 0) goto out;
        T_FADE = 0;
        gcall_ra(0x8007500Cu, F_TEXT_CLEAR, R[4], R[5], R[6], R[7]);
        LD_SUB = 0;
    }
#undef P
#undef Q
#undef WIDE
out:
    for (int k = 0; k < 8; k++) R[16 + k] = sv[k];
    R[30] = sfp;
}

#define AD_SEL     GV(u32, 0x80082494u)
#define AD_WAIT    GV(u32, 0x8008248Cu)
#define AD_KEEP    GV(u32, 0x80082488u)
#define AD_SHOW    0x8007A9ACu   /* (offset, text): the offset's number into the text */

/* 80075508: the screen-position set-up (LOAD GAME's step 2): 0: load its
 * pictures (file 0x28 to 0x800F8000 once), make the four frames (image
 * 0x8007F78C, update 8007A8C4), the four labels (0x8007F890, update
 * 8007A958), each offset's number and arrows (0x800824AC / A8 from the
 * window position 0x800824D0 / D2, 8007A9AC; updates 80076120, 8007A958)
 * and, with a mouse, its pointer; 1: fade in; 2: up / down choose one of
 * the four entries (repeating, with a sound every other frame once
 * fast), cancel or "exit" leave, "reset" zeroes both offsets, x or y
 * starts editing it (keeping the old value in 0x80082488); 3: while
 * editing, up / down move the offset (-8..7), cancel restores it,
 * confirm keeps it; on leaving, a few frames' wait then 4: fade out to
 * the LOAD GAME menu. */
void n_load_ScreenAdjust(void) {
    FRAME(0x68);
    MEM_W32(sp + 0x44, R[17]);
    MEM_W32(sp + 0x40, R[16]);
    MEM_W32(sp + 0x64, R[31]);
    MEM_W32(sp + 0x60, R[30]);
    MEM_W32(sp + 0x5C, R[23]);
    MEM_W32(sp + 0x58, R[22]);
    MEM_W32(sp + 0x54, R[21]);
    MEM_W32(sp + 0x50, R[20]);
    MEM_W32(sp + 0x4C, R[19]);
    MEM_W32(sp + 0x48, R[18]);
    u32 sv[8];
    for (int k = 0; k < 8; k++) sv[k] = R[16 + k];
    const u32 sfp = R[30];
    R[17] = 0x80080000u;
    const u32 sub = LD_SUB;
    R[16] = sub;
#define P(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x800805CCu), T_PAD2, (b), R[7]) << 16) != 0)
#define Q(ra, b) ((gcall_ra((ra), T_PRESSED, (u32)(s32)(s16)GV(u16, 0x80080E48u), T_PAD2_PREV, (b), R[7]) << 16) != 0)
#define BEEP(ra, n) gcall_ra((ra), F_T_SOUND, 0, (n), 0x7F, 0x7F)
#define MOUSE_TEXT(ra) gcall_ra((ra), F_TEXT_SET, 0x8007F8A0u, 0, 0x10, 0xB8)
    if (sub == 0) {
        const u32 c = LD_MSG + 1;
        LD_MSG = c;
        if (c != 3) goto out;
        if (GV(u32, 0x800824C8u) != 4) {
            GV(u32, 0x800824C8u) = 4;
            MEM_W32(sp + 0x10, 0x800F8000u);
            gcall_ra(0x8007559Cu, F_LOAD_FILE, 0x8006C1B4u, 0x8005854Cu, 0x8007FDCCu, 0x28);
            R[19] = 0x800F8000u;
            R[18] = GV(u32, 0x800F8000u);
            R[17] = 0;
            if ((s32)R[16] < (s32)R[18]) {
                R[16] = 0x800F8000u;
                for (;;) {
                    const u32 off = MEM_R32(R[16] + 4);
                    R[16] += 4;
                    R[17]++;
                    gcall_ra(0x800755DCu, F_T_UPLOAD_TIM, R[19] + off, 0, R[6], R[7]);
                    if (!((s32)R[17] < (s32)R[18])) break;
                    LOOP_POLL(0x800755E0u);
                }
            }
        }
        LD_IMAGE = 4;
        R[18] = 0x8007FECCu;
        R[17] = 0;
        R[21] = SPRITES;
        R[19] = 0x20;
        R[20] = 0x8007A8C4u;
        for (;;) {
            const u32 i = gcall_ra(0x8007561Cu, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != 0xFFFFFFFFu) {
                const u32 s = SPR(i);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6u);
                gcall_ra(0x80075654u, F_SPRITE_SET_IMAGE, s, 0x8007F78Cu, R[6], R[7]);
                const u32 v6 = MEM_R16(s + 6);
                MEM_W16(s + 0x14, 0x58);
                MEM_W16(s + 0x16, 0x20);
                MEM_W16(s + 0xA, 0x20);
                MEM_W16(s + 0x24, R[17]);
                MEM_W16(s + 0x26, v6);
                MEM_W16(s + 0x10, MEM_R16(R[18]));
                const u32 y = MEM_R16(R[18] + 2);
                MEM_W16(s + 0x18, 3);
                MEM_W32(s + 0x34, 0x8007A8C4u);
                MEM_W16(s + 0x12, y);
            }
            R[17]++;
            R[18] += 4;
            if (!((s32)R[17] < 4)) break;
            LOOP_POLL(0x80075698u);
        }
        R[18] = 0x8007FEDCu;
        R[17] = 0;
        R[21] = SPRITES;
        R[20] = 0x8007A958u;
        R[19] = 0x8007F890u;
        for (;;) {
            const u32 i = gcall_ra(0x800756CCu, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != 0xFFFFFFFFu) {
                const u32 s = SPR(i);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | (R[17] != 0 ? 0x42u : 0x22u));
                MEM_W16(s + 0xE, 0);
                MEM_W16(s + 0x10, MEM_R16(R[18]));
                const u32 y = MEM_R16(R[18] + 2);
                MEM_W16(s + 0x18, 2);
                MEM_W16(s + 0x12, y);
                const u32 t = MEM_R32(R[19]);
                MEM_W16(s + 0x24, R[17]);
                MEM_W32(s + 0x34, 0x8007A958u);
                MEM_W32(s + 0x30, t);
            }
            R[18] += 4;
            R[17]++;
            R[19] += 4;
            if (!((s32)R[17] < 4)) break;
            LOOP_POLL(0x80075744u);
        }
        R[17] = 0;
        R[23] = 0xFFFFFFFFu;
        R[22] = 2;
        R[30] = 0x800824ACu;
        R[20] = 1;
        R[16] = 0x800824D0u;
        gcall_ra(0x80075778u, AD_SHOW, (u32)(s32)GV(s16, 0x800824D0u), 0x800824ACu, R[6], R[7]);
        gcall_ra(0x80075788u, AD_SHOW, (u32)(s32)GV(s16, 0x800824D2u), 0x800824A8u, R[6], R[7]);
        R[18] = 0x8007FEECu;
        R[21] = SPRITES;
        R[19] = R[18] + 2;
        for (;;) {
            u32 i = gcall_ra(0x800757A4u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != R[23]) {
                const u32 s = SPR(i);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x40u);
                const u32 x = MEM_R16(R[18]);
                MEM_W16(s + 0x26, x);
                MEM_W16(s + 0x10, x);
                const u32 y = MEM_R16(R[19]);
                MEM_W16(s + 0x18, R[22]);
                MEM_W16(s + 0x24, R[20]);
                MEM_W16(s + 0x12, y);
                MEM_W32(s + 0x30, R[17] != 0 ? 0x800824A8u : R[30]);
                MEM_W32(s + 0x34, 0x80076120u);
            }
            i = gcall_ra(0x80075818u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (i != R[23]) {
                const u32 s = SPR(i);
                R[16] = s;
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x22u);
                const u32 x = MEM_R16(R[18]) - 0x1F0u;
                MEM_W16(s + 0x26, x);
                MEM_W16(s + 0x10, x);
                const u32 y = MEM_R16(R[19]);
                MEM_W32(s + 0x30, 0x8007F994u);
                MEM_W16(s + 0x18, R[22]);
                MEM_W16(s + 0x24, R[20]);
                MEM_W32(s + 0x34, 0x8007A958u);
                MEM_W16(s + 0x12, y - 0x30u);
            }
            R[19] += 4;
            R[18] += 4;
            R[17]++;
            R[20]++;
            if (!((s32)R[17] < 2)) break;
            LOOP_POLL(0x80075890u);
        }
        if (GV(u32, 0x80062E38u) == 0x200000u) {
            R[19] = 0x140;
            for (u32 k = 0; k < 0x20; k++) MEM_W8(sp + 0x20 + k, GV(u8, 0x8006C1C8u + k));
            MEM_W16(sp + 0x1A, 0x18C);
            R[18] = 0x2C;
            MEM_W16(sp + 0x18, 0x140);
            MEM_W16(sp + 0x1C, 0x40);
            MEM_W16(sp + 0x1E, 0x2C);
            gcall_ra(0x80075968u, F_CLEAR_IMAGE, sp + 0x18, 0xFF, 0xFF, 0xFF);
            R[20] = 0x1B8;
            MEM_W16(sp + 0x1C, 0x10);
            MEM_W16(sp + 0x18, 0x140);
            MEM_W16(sp + 0x1A, 0x1B8);
            MEM_W16(sp + 0x1E, 1);
            gcall_ra(0x80075990u, F_LOAD_IMAGE, sp + 0x18, sp + 0x20, R[6], R[7]);
            gcall_ra(0x80075998u, F_DRAW_SYNC, 0, R[5], R[6], R[7]);
            R[17] = gcall_ra(0x800759A0u, F_SPRITE_ALLOC, R[4], R[5], R[6], R[7]);
            if (R[17] != 0xFFFFFFFFu) {
                const u32 s = SPR(R[17]);
                R[16] = s;
                MEM_W16(s + 2, 0x15);
                MEM_W16(s + 6, 0x8C);
                MEM_W16(s + 8, 0x100);
                MEM_W16(s + 0x14, 0x12C);
                MEM_W16(s + 0x12, 0xB40);
                MEM_W16(s + 0x10, 0xA0);
                MEM_W16(s + 0x18, 3);
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 0, 0);
                MEM_W16(s + 4, 0);
                MEM_W16(s + 0x16, 0x2C);
                MEM_W16(s + 0xA, 0x2C);
                MEM_W16(s + 0xC, 0x140);
                MEM_W16(s + 0xE, 0x1B8);
                MEM_W32(s + 0x34, 0x8007A7D0u);
                MEM_W16(s + 0x20, f | 0xEu);
            }
        }
        AD_SEL = 0;
        if (T_MOUSE_SAVE == 0x200000u) MOUSE_TEXT(0x80075A60u);
        LD_MSG = 0;
        LD_REPEAT = 0x10;
        T_FADE = T_FADE + 8;
        LD_SUB = LD_SUB + 1;
        goto out;
    }
    R[19] = 1;
    R[20] = 2;
    if (sub == 1) {
        const s32 f = T_FADE + 8;
        T_FADE = f;
        if (f < 128) goto out;
        T_FADE = 0x80;
        LD_SUB = 2;
        goto out;
    }
    if (sub == 2) {
        R[17] = 0x80080000u;
        R[16] = 0x80080000u;
        int leave = 0;
        if (P(0x80075AF4u, 0x7FF) && !Q(0x80075B14u, 0x7FF)) leave = 1;
        else {
            int move = 1;
            if (!P(0x80075B30u, 0x800)) {
                R[18] = gcall_ra(0x80075B4Cu, T_PRESSED, (u32)(s32)(s16)GV(u16, 0x800805CCu), T_PAD2, 0x40, R[7]) << 16;
                if (R[18] == 0) move = 0;
            }
            if (move) {
                const u32 m = LD_MSG;
                if (m != 0) { LD_MSG = m - 1; goto out; }
                LD_MSG = LD_REPEAT;
                const u32 s = P(0x80075BD8u, 0x800) ? AD_SEL + 1 : AD_SEL - 1;
                AD_SEL = s & 3;
                if ((s32)LD_REPEAT > 0 || (GV(u32, 0x800824B8u) & 1) != 0) BEEP(0x8007600Cu, 2);
                goto out;
            }
            LD_MSG = 0;
            LD_REPEAT = 0x10;
            AD_WAIT = 0;
            if (!P(0x80075C50u, 0x20)) goto out;
            if (Q(0x80075C70u, 0x20)) goto out;
            const u32 s = AD_SEL;
            if (s == 0) { LOOP_POLL(0x80075C84u); leave = 1; }
            else {
                if (s == 2) AD_KEEP = (u32)(s32)GV(s16, 0x800824D2u);
                else if (s == 1) AD_KEEP = (u32)(s32)GV(s16, 0x800824D0u);
                else if (s == 3) {
                    GV(u16, 0x800824D2u) = 0;
                    GV(u16, 0x800824D0u) = 0;
                    R[16] = 0x800824D0u;
                    gcall_ra(0x80075D00u, AD_SHOW, (u32)((s32)R[18] >> 31), 0x800824ACu, R[6], R[7]);
                    gcall_ra(0x80075D10u, AD_SHOW, (u32)(s32)GV(s16, 0x800824D2u), 0x800824A8u, R[6], R[7]);
                }
                if (T_MOUSE_SAVE == 0x200000u && AD_SEL - 1 < 2)
                    gcall_ra(0x80075D54u, F_TEXT_SET, 0x8007F920u, 0, 0x10, 0xB8);
                LD_REPEAT = 0x10;
                LD_MSG = 0x10;
                AD_WAIT = 6;
                LD_SUB = LD_SUB + 1;
                BEEP(0x80075F18u, 2);
                goto out;
            }
        }
        if (leave) {
            AD_SEL = 0;
            AD_WAIT = 6;
            LD_SUB = LD_SUB + 1;
            BEEP(0x80075B94u, 3);
        }
        goto out;
    }
    if (sub == 3) {
        const u32 s = AD_SEL;
        if (s == 0 || s == 3) {
            const s32 w = (s32)AD_WAIT - 1;
            AD_WAIT = (u32)w;
            if (w > 0) goto out;
            LD_SUB = s != 0 ? R[20] : 4;
            AD_WAIT = 1;
            goto out;
        }
        if (s == 1) { R[18] = 0x800824D0u; R[19] = 0x800824ACu; }
        else { R[18] = 0x800824D2u; R[19] = 0x800824A8u; }
        R[17] = 0x80080000u;
        R[16] = 0x80080000u;
        if (P(0x80075E30u, 0x7FF) && !Q(0x80075E50u, 0x7FF)) {
            const u32 v = GV(u16, 0x80082488u);
            MEM_W16(R[18], v);
            gcall_ra(0x80075EB4u, AD_SHOW, (u32)(s32)(s16)v, R[19], R[6], R[7]);
            if (T_MOUSE_SAVE == 0x200000u) MOUSE_TEXT(0x80075EE0u);
            LD_REPEAT = 0x10;
            LD_MSG = 0x10;
            LD_SUB = LD_SUB - 1;
            BEEP(0x80075F18u, 3);
            goto out;
        }
        if (P(0x80075E6Cu, 0x800) || P(0x80075E88u, 0x40)) {
            const u32 m = LD_MSG;
            if (m != 0) { LD_MSG = m - 1; goto out; }
            const u32 r = LD_REPEAT;
            LD_MSG = r;
            LD_REPEAT = r - 1;
            if ((s32)(r - 1) < 0) LD_REPEAT = 0;
            R[17] = (u32)(s32)(s16)MEM_R16(R[18]);
            if (P(0x80075F74u, 0x800)) {
                if (!((s32)(s16)MEM_R16(R[18]) < -7)) MEM_W16(R[18], MEM_R16(R[18]) - 1u);
            } else {
                if ((s32)(s16)MEM_R16(R[18]) < 8) MEM_W16(R[18], MEM_R16(R[18]) + 1u);
            }
            const u32 v = (u32)(s32)(s16)MEM_R16(R[18]);
            if (v == R[17]) goto out;
            gcall_ra(0x80075FCCu, AD_SHOW, v, R[19], R[6], R[7]);
            if (!((s32)LD_REPEAT < 2) || (GV(u32, 0x800824B8u) & 1) != 0) BEEP(0x8007600Cu, 2);
            goto out;
        }
        R[18] = 0x80080000u;
        R[17] = 0x80080000u;
        R[16] = 0x10;
        LD_MSG = 0;
        LD_REPEAT = 0x10;
        if (!P(0x80076038u, 0x20)) goto out;
        if (Q(0x80076058u, 0x20)) goto out;
        if (T_MOUSE_SAVE == 0x200000u) MOUSE_TEXT(0x8007608Cu);
        LD_REPEAT = 0x10;
        LD_MSG = 0x10;
        LD_SUB = LD_SUB - 1;
        BEEP(0x800760B8u, 2);
        goto out;
    }
    {
        const s32 f = T_FADE - 8;
        T_FADE = f;
        if (f > 0) goto out;
        T_FADE = 0;
        gcall_ra(0x800760DCu, F_TEXT_CLEAR, R[4], R[5], R[6], R[7]);
        LD_MSG = 0;
        LD_SUB = 0;
        LD_STEP = R[19];
    }
#undef P
#undef Q
#undef BEEP
#undef MOUSE_TEXT
out:
    for (int k = 0; k < 8; k++) R[16 + k] = sv[k];
    R[30] = sfp;
}

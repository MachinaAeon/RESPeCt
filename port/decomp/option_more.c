/* The in-game Option menu's remaining functions: its thread, applying
 * the settings on the way out, the ADJUST GUN and VIBRATION screens and
 * their sprites' updates, the two help lines, the two-byte glyphs.
 * (See option.c for the menu's variables and its sprite records.)
 *
 * Decompiled from the game's code; RAM-identical to the originals
 * (checked with tools/eq: recordings with a light gun and a DualShock). */
#include "libgs.h"
#include "poll.h"

#define OM_SCREEN   0x800CCBD0u   /* the screen's step */
#define OM_CNT      0x800CCBD4u
#define OM_RPT      0x800CCBD8u
#define OM_SLIDE    0x800CCBDCu
#define OM_OPEN     0x800CCBE0u
#define OM_SEL      0x800CCBE8u
#define OM_VAL      0x800CCBECu
#define OM_CUR      MEM_R32(0x800CCE58u)          /* the sprite being updated */
#define OM_SPRITE(i) (0x800EDA50u + (u32)(i) * 0x38)
#define OM_ALLOC    0x800CB248u
#define OM_IMAGE    0x800CBCB0u
#define OM_SOUND    0x800805F4u
#define OM_PRESSED  0x800CB924u
#define OM_CLOSING  ((s16)MEM_R16(0x800A55A2u))   /* 4: the menu is closing */
#define OM_VIBRATION MEM_R32(0x80062DA4u)
#define OM_PADTYPE  MEM_R32(0x80062E38u)
/* button b down now / the frame before */
#define OM_P(ra, b) ((gcall_ra((ra), OM_PRESSED, (u32)(s32)(s16)MEM_R16(0x800B4B94u), MEM_R32(0x800A8840u), (b), R[7]) << 16) != 0)
#define OM_Q(ra, b) ((gcall_ra((ra), OM_PRESSED, (u32)(s32)(s16)MEM_R16(0x800B3CC4u), MEM_R32(0x800B3DF4u), (b), R[7]) << 16) != 0)

/* a sprite's update while the menu closes: hidden */
static int om_closing(void) {
    if (OM_CLOSING != 4) return 0;
    MEM_W16(OM_CUR + 0x20, 1);
    return 1;
}
static void om_show(u32 s, int on) {
    const u32 f = MEM_R16(s + 0x20);
    MEM_W16(s + 0x20, on ? (f | 2) : (f & 0xFFFD));
}
static u32 om_sprite(u32 ra) {
    const u32 r = gcall_ra(ra, OM_ALLOC, R[4], R[5], R[6], R[7]);
    return r == 0xFFFFFFFFu ? 0 : OM_SPRITE(r);
}

/* 800CBD60 (text, which, x, y): a help line (0 or 1) set: the text
 * copied (to its 0xFF) and its place noted. */
void n_option_HelpLine(void) {
    u32 src = A0;
    const u32 which = A1;
    u32 dst = which ? 0x800CCD5Cu : 0x800CCC6Cu;
    for (;;) {
        const u32 b = MEM_R8(src++);
        MEM_W8(dst++, b);
        if (b == 0xFF) break;
        if (src != A0 + 1) LOOP_POLL(0x800CBDA8u);
    }
    MEM_W16(0x800CCC64u + (which << 2), R[6]);
    MEM_W16(0x800CCC66u + (which << 2), R[7]);
    MEM_W32(0x800CCE54u, 0xF);
    MEM_W32(0x800CCE50u, 0xE);
    V0 = 0xE;
}

/* 800CC264: the two help lines drawn. */
void n_option_DrawHelp(void) {
    FRAME(0x48);
    MEM_W32(sp + 0x30, R[18]);
    MEM_W32(sp + 0x28, R[16]);
    MEM_W32(sp + 0x3C, R[21]);
    MEM_W32(sp + 0x38, R[20]);
    MEM_W32(sp + 0x34, R[19]);
    MEM_W32(sp + 0x40, R[31]);
    MEM_W32(sp + 0x2C, R[17]);
    for (u32 k = 0; k < 2; k++) {
        if (k == 0) MEM_W32(sp + 0x20, MEM_R8(0x80062D1Cu) * 0x3000 + 0x800E5A50u);
        MEM_W32(0x800CCE4Cu, 0);
        MEM_W32(sp + 0x10, sp + 0x20);
        MEM_W32(sp + 0x14, 1);
        MEM_W32(sp + 0x18, 0x100);
        gcall_ra(k ? 0x800CC310u : 0x800CC2ECu, 0x800CAAD8u, 0x800CCC6Cu + k * 0xF0, 0x80,
                 (u32)(s32)(s16)MEM_R16(0x800CCC64u + k * 4), (u32)(s32)(s16)MEM_R16(0x800CCC66u + k * 4));
    }
}

/* 800CAF9C (glyph, shade, x, y, primitives, depth, scale): a two-byte
 * glyph: a 14x14 cell (18 to a row; the second sheet from 0x120) drawn
 * scale/256 times as large, shaded unless shade is 0x80. */
void n_option_DrawGlyph(void) {
    FRAME(0x30);
    const u32 glyph = A0, shade = A1, x = R[6], y = R[7];
    const u32 pp = MEM_R32(sp + 0x40), depth_at = sp + 0x44, scale = MEM_R32(sp + 0x48);
    MEM_W32(sp + 0x1C, R[19]);
    MEM_W32(sp + 0x20, R[20]);
    MEM_W32(sp + 0x24, R[21]);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x18, R[18]);
    u32 p = MEM_R32(pp);
    gcall_ra(0x800CAFDCu, 0x800382C8u, p, R[5], R[6], R[7]);
    p = MEM_R32(pp);
    MEM_W16(p + 0xE, ((MEM_R16(0x800CCE4Cu) + 0x1E3) << 6) | 0x17);
    const u32 w = (u32)((s32)(scale * 14) >> 8);
    const u32 x0 = MEM_R16(0x800CCC24u) + x - 0xA0, y0 = MEM_R16(0x800CCC26u) + y - 0x78;
    MEM_W16(p + 8, x0);       MEM_W16(p + 0xA, y0);
    MEM_W16(p + 0x10, x0 + w); MEM_W16(p + 0x12, y0);
    MEM_W16(p + 0x18, x0);    MEM_W16(p + 0x1A, y0 + w);
    MEM_W16(p + 0x20, x0 + w); MEM_W16(p + 0x22, y0 + w);
    u32 sheet = 0x140, g = glyph & 0xFFFF;
    if (!(g < 0x120)) { sheet = 0x180; g = (glyph - 0x120) & 0xFFFF; }
    const u32 u = (g % 18) * 14, v = (g / 18) * 14;
    MEM_W8(p + 0xC, u);        MEM_W8(p + 0xD, v);
    MEM_W8(p + 0x14, u + 0xE); MEM_W8(p + 0x15, v);
    MEM_W8(p + 0x1C, u);       MEM_W8(p + 0x1D, v + 0xE);
    MEM_W8(p + 0x24, u + 0xE); MEM_W8(p + 0x25, v + 0xE);
    MEM_W16(p + 0x16, (sheet >> 6) | 0x10);
    gcall_ra(0x800CB198u, 0x80038248u, p, 0, R[6], R[7]);
    if (shade == 0x80) gcall_ra(0x800CB1B0u, 0x80038278u, MEM_R32(pp), 1, R[6], R[7]);
    else {
        gcall_ra(0x800CB1C4u, 0x80038278u, MEM_R32(pp), 0, R[6], R[7]);
        p = MEM_R32(pp);
        MEM_W8(p + 4, shade); MEM_W8(p + 5, shade); MEM_W8(p + 6, shade);
    }
    gcall_ra(0x800CB214u, 0x800381E8u, (MEM_R8(0x80062D1Cu) << 13) + (MEM_R32(depth_at) << 2) + 0x800AFCB8u, MEM_R32(pp), R[6], R[7]);
    MEM_W32(pp, MEM_R32(pp) + 0x28);
}

/* ---- sprite updates ---- */

/* 800CC1D8: the value box's arrow: shown while the box is slid in, as
 * wide as it is. */
void n_option_VibArrow(void) {
    if (om_closing()) return;
    const u32 s = OM_CUR;
    s32 v = (s32)MEM_R32(OM_SLIDE);
    if (v == 0) { om_show(s, 0); return; }
    om_show(s, 1);
    if (v < 0) v = -v;
    MEM_W16(s + 4, 0xE0 - (u32)v);
    MEM_W16(s + 0x14, (u32)v);
    MEM_W16(s + 8, (u32)v);
}

/* 800CC130: the vibration row's value: its colour by the row being the
 * current one, its place and text by the setting. */
void n_option_VibValue(void) {
    if (om_closing()) return;
    MEM_W16(OM_CUR + 0xE, MEM_R32(OM_SEL) != 0 ? 3 : 1);
    MEM_W16(OM_CUR + 0x10, OM_VIBRATION != 0 ? 0x500 : 0x4C0);
    MEM_W32(OM_CUR + 0x30, MEM_R32(0x800CC9BCu + (OM_VIBRATION << 2)));
}

/* 800CA358: a choice's word: with its frame (the sprite +0x26), bright
 * when it is the choice. */
void n_option_VibWord(void) {
    if (om_closing()) return;
    const u32 s = OM_CUR;
    const u32 frame = OM_SPRITE(MEM_R16(s + 0x26));
    if (!(MEM_R16(frame + 0x20) & 2)) { om_show(s, 0); return; }
    om_show(s, 1);
    MEM_W16(s + 0xE, (MEM_R32(OM_VAL) ^ 1) == MEM_R16(s + 0x24) ? 1 : 3);
    MEM_W16(OM_CUR + 0x10, MEM_R16(frame + 0x10) + MEM_R16(OM_CUR + 0x28));
}

/* 800CA240: a choice's frame: only while the first row's value is being
 * changed; lit when it is the choice, and sliding in with the box. */
void n_option_VibFrame(void) {
    if (om_closing()) return;
    if (!(MEM_R32(OM_SCREEN) == 3 && MEM_R32(OM_SEL) == 0)) { om_show(OM_CUR, 0); return; }
    {
        const u32 s = OM_CUR;
        if (MEM_R32(OM_OPEN) != 0 && (MEM_R32(OM_VAL) ^ 1) == MEM_R16(s + 0x24)) MEM_W16(s + 6, MEM_R16(s + 0x28));
        else MEM_W16(OM_CUR + 6, MEM_R16(OM_CUR + 0x28) + 0x10);
    }
    const u32 s = OM_CUR;
    s32 a = (s32)MEM_R32(OM_SLIDE);
    if (a < 0) a = -a;
    const u32 x = MEM_R16(s + 0x26) - 0x97 + (u32)a;
    if ((s32)x < 48) { om_show(s, 0); return; }
    const u32 f = MEM_R16(s + 0x20);
    MEM_W16(s + 0x10, x << 4);
    MEM_W16(s + 0x20, f | 2);
}

/* 800C7CB4: ADJUST GUN's mark: where the gun points (0x80062DDC,
 * 0x80062DE0) once a shot has been taken (0x800CCBD8), if on screen. */
void n_option_GunMark(void) {
    if (om_closing()) return;
    if (MEM_R32(0x800CCBD8u) != 0 && (s32)MEM_R32(0x80062DDCu) >= 0 && (s32)MEM_R32(0x80062DE0u) >= 0) {
        const u32 s = OM_CUR;
        MEM_W16(s + 0x10, (MEM_R16(0x80062DDCu) - (MEM_R16(0x800CCC24u) + 6)) << 4);
        const u32 y = MEM_R16(0x80062DE0u) - (MEM_R16(0x800CCC26u) + 7);
        MEM_W16(s + 0x18, 0);
        const u32 f = MEM_R16(s + 0x20);
        MEM_W16(s + 0x12, y << 4);
        MEM_W16(s + 0x20, f | 2);
    } else om_show(OM_CUR, 0);
}

/* ---- ADJUST GUN ---- */

/* 800C75F8: the ADJUST GUN screen (step 0x800CCBD0). 0, on the third
 * frame: picture set 7 (file 0x2B), the two help lines, the palette row
 * 0x800C3E60 to 0x140,0x1B8 and two bars made from it; 1, once the menu
 * is open: the mark's sprite; 2: A and B together (or no light gun)
 * leaves (sound 3); a shot (the trigger) within 32 dots of the target
 * moves the gun's offsets (0x80062DAC) so that it hits, noted in
 * 0x800CCC30; 3: closing, back to the carousel. While open and a shot
 * has been taken, help line 1 says whether the gun is on the screen. */
void n_option_AdjustGun(void) {
    FRAME(0x68);
    MEM_W32(sp + 0x48, R[18]);
    MEM_W32(sp + 0x60, R[31]);
    MEM_W32(sp + 0x5C, R[23]);
    MEM_W32(sp + 0x58, R[22]);
    MEM_W32(sp + 0x54, R[21]);
    MEM_W32(sp + 0x50, R[20]);
    MEM_W32(sp + 0x4C, R[19]);
    MEM_W32(sp + 0x44, R[17]);
    MEM_W32(sp + 0x40, R[16]);
    const u32 step = MEM_R32(OM_SCREEN);
    if (step == 0) {
        const u32 n = MEM_R32(OM_CNT) + 1;
        MEM_W32(OM_CNT, n);
        if (n == 3) {
            if (MEM_R32(0x800CCC1Cu) != 7) {
                MEM_W32(0x800CCC1Cu, 7);
                MEM_W32(sp + 0x10, 0x800CDA50u);
                gcall_ss(0x800C7684u, 0x800115C0u, 0x800C3E4Cu, 0x8005854Cu, 0x800CC9FCu, 0x2B);
                gcall_ss(0x800C7690u, 0x800927D8u, 0x800CDA50u, 0xFFFFFFFFu, R[6], R[7]);
            }
            MEM_W32(0x800CCBF8u, 0xA);
            gcall_ra(0x800C76B4u, 0x800CBD60u, 0x800CC718u, 0, 0x10, 0xB8);
            gcall_ra(0x800C76C0u, 0x80090B90u, 0, 0x10, R[6], R[7]);
            MEM_W32(OM_CNT, 0xFFFFFFFFu);
            gcall_ra(0x800C76E0u, 0x800CBD60u, 0x800CC810u, 1, 0xC, 0x30);
            for (u32 o = 0; o < 0x20; o += 4) MEM_W32(sp + 0x20 + o, MEM_R32(0x800C3E60u + o));
            MEM_W16(sp + 0x1A, 0x18C); MEM_W16(sp + 0x1C, 0x40); MEM_W16(sp + 0x18, 0x140); MEM_W16(sp + 0x1E, 0x2C);
            gcall_ss(0x800C779Cu, 0x800354F8u, sp + 0x18, 0xFF, 0xFF, 0xFF);
            MEM_W16(sp + 0x1A, 0x1B8); MEM_W16(sp + 0x1C, 0x10); MEM_W16(sp + 0x18, 0x140); MEM_W16(sp + 0x1E, 1);
            gcall_ss(0x800C77C4u, 0x80035620u, sp + 0x18, sp + 0x20, R[6], R[7]);
            gcall_ss(0x800C77CCu, 0x80035374u, 0, R[5], R[6], R[7]);
            for (u32 i = 0; i < 2; i++) {
                const u32 s = om_sprite(0x800C77E8u);
                if (s) {
                    const u32 f = MEM_R16(s + 0x20);
                    MEM_W16(s + 2, 0x15); MEM_W16(s + 6, 0x8C); MEM_W16(s + 8, 0x100);
                    MEM_W16(s, 0); MEM_W16(s + 4, 0); MEM_W16(s + 0x14, 0x12C);
                    MEM_W16(s + 0x20, f | 0xE);
                    MEM_W16(s + 0x16, i == 0 ? 0x2C : 0x22);
                    MEM_W16(s + 0xA, i == 0 ? 0x2C : 0x22);
                    MEM_W16(s + 0x12, i == 0 ? 0xB40 : 0x2C0);
                    MEM_W16(s + 0xC, 0x140); MEM_W16(s + 0xE, 0x1B8); MEM_W16(s + 0x10, 0xA0); MEM_W16(s + 0x18, 3);
                    MEM_W32(s + 0x34, 0x800CBEA8u);
                }
                if (i + 1 < 2) LOOP_POLL(0x800C7890u);
            }
            MEM_W32(0x800CCBD8u, 0);
            MEM_W16(sp + 0x18, 0x17E); MEM_W16(sp + 0x1A, 0x1E3); MEM_W16(sp + 0x1C, 2); MEM_W16(sp + 0x1E, 4);
            MEM_W32(OM_SCREEN, MEM_R32(OM_SCREEN) + 1);
            gcall_ss(0x800C78E0u, 0x800354F8u, sp + 0x18, 0, 0, 0);
            MEM_W8(0x80062DECu, 0);
            MEM_W32(0x800CCC20u, 0);
        }
        gcall_ra(0x800C78F8u, 0x80090C90u, R[4], R[5], R[6], R[7]);
    } else if (step == 1) {
        gcall_ra(0x800C7914u, 0x80090C90u, R[4], R[5], R[6], R[7]);
        if (OM_CLOSING != 0) return;
        const u32 s = om_sprite(0x800C7930u);
        if (s) {
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
            gcall_ra(0x800C7970u, OM_IMAGE, s, 0x800CC35Cu, R[6], R[7]);
            MEM_W16(s + 0x14, 0xE); MEM_W16(s + 8, 0xE); MEM_W16(s + 0x16, 0xE); MEM_W16(s + 0xA, 0xE);
            MEM_W32(s + 0x34, 0x800C7CB4u);
            const u32 x = MEM_R16(s + 4), e = MEM_R16(s + 0xE);
            MEM_W16(s + 4, x + 0xB6);
            MEM_W16(s + 0xE, e + 1);
        }
        MEM_W32(OM_SCREEN, MEM_R32(OM_SCREEN) + 1);
    } else if (step == 2) {
        if (OM_PADTYPE != 0x200000 || (OM_P(0x800C79ECu, 0x800) && OM_P(0x800C7A08u, 0x40))) {
            MEM_W8(0x80062DECu, 0);
            MEM_W32(OM_SCREEN, MEM_R32(OM_SCREEN) + 1);
            gcall_ra(0x800C7A38u, OM_SOUND, 0, 3, 0x7F, 0x7F);
            gcall_ra(0x800C7A44u, 0x80090BF0u, 0, 0x10, R[6], R[7]);
            return;
        }
        if ((s32)MEM_R32(0x80062DDCu) >= 0 && (s32)MEM_R32(0x80062DE0u) >= 0
            && OM_P(0x800C7A84u, 0x20) && !OM_Q(0x800C7AA4u, 0x20)) {
            const s32 dx = (s32)(s16)MEM_R16(0x800CCC24u) - ((s32)MEM_R32(0x80062DDCu) - (s32)(s16)MEM_R16(0x80062DACu) - 0xA0);
            const s32 dy = (s32)(s16)MEM_R16(0x800CCC26u) - ((s32)MEM_R32(0x80062DE0u) - (s32)(s16)MEM_R16(0x80062DAEu) - 0x84);
            gcall_ra(0x800C7B04u, OM_SOUND, 0, 0xC, 0x7F, 0x7F);
            if ((s32)gcall_ra(0x800C7B24u, 0x8002A3D8u, (u32)(dx * dx + dy * dy), R[5], R[6], R[7]) < 32) {
                gcall_ra(0x800C7B44u, 0x800CBD60u, 0x800CC790u, 0, 0x10, 0xB8);
                const u32 gx = MEM_R16(0x80062DDCu), ox = MEM_R16(0x80062DACu);
                MEM_W32(0x800CCC20u, 1);
                MEM_W32(0x800CCBD8u, 1);
                const u32 nx = MEM_R16(0x800CCC24u) - (gx - ox - 0xA0);
                MEM_W16(0x80062DACu, nx);
                const u32 oy = MEM_R16(0x80062DAEu);
                MEM_W16(0x800CCC30u, nx);
                const u32 ny = MEM_R16(0x800CCC26u) - (MEM_R16(0x80062DE0u) - oy - 0x70);
                MEM_W16(0x80062DAEu, ny);
                MEM_W16(0x800CCC32u, ny);
            }
        }
    } else {
        gcall_ra(0x800C7BACu, 0x80090C90u, R[4], R[5], R[6], R[7]);
        if (OM_CLOSING == 4) {
            gcall_ra(0x800C7BC8u, 0x800CBD48u, R[4], R[5], R[6], R[7]);
            MEM_W32(OM_CNT, 0);
            MEM_W32(OM_SCREEN, 0);
            MEM_W32(0x800CCBCCu, 1);
        }
    }
    if (OM_CLOSING != 0 || MEM_R32(OM_SCREEN) == 3 || MEM_R32(0x800CCC20u) == 0) return;
    if ((s32)MEM_R32(0x80062DDCu) < 0 || (s32)MEM_R32(0x80062DE0u) < 0) {
        if (MEM_R32(OM_CNT) == 1) return;
        gcall_ra(0x800C7C58u, 0x800CBD60u, 0x800CC6C4u, 1, 0x20, 0x30);
        MEM_W32(OM_CNT, 1);
    } else {
        if (MEM_R32(OM_CNT) == 0) return;
        gcall_ra(0x800C7C84u, 0x800CBD60u, 0x800CC698u, 1, 0x4C, 0x30);
        MEM_W32(OM_CNT, 0);
    }
}

/* ---- VIBRATION ---- */

static int om_repeat_faster(int positive_only) {
    const u32 c = MEM_R32(OM_CNT);
    if (positive_only ? (s32)c > 0 : c != 0) { MEM_W32(OM_CNT, c - 1); return 0; }
    const u32 r = MEM_R32(OM_RPT);
    MEM_W32(OM_CNT, r);
    MEM_W32(OM_RPT, r - 1);
    if ((s32)(r - 1) < 0) MEM_W32(OM_RPT, 0);
    return 1;
}
static void om_tick(void) {
    if (!((s32)MEM_R32(OM_RPT) < 2) || (MEM_R32(0x800CCC0Cu) & 1)) gcall_ra(0x800CA0ECu, OM_SOUND, 0, 1, 0x7F, 0x7F);
}

/* 800C976C: the VIBRATION screen (0x80062DA4: on), the title's
 * (title_OptionsVibration) with the menu's own sprites. Step 0, from the
 * third frame: picture set 6 (file 0x2A), the heading, two rows (the
 * choice and "back") of a bar and a label, the value's text and its
 * arrow, the two choices' frames, words and marks; 1 waits for the menu
 * to open; 2 the rows (a direction flips the row; choose on the first
 * opens the value, on the second leaves; back leaves); 3 the value (the
 * row slides out to 147 and back; a direction flips it, choose stores it
 * and switches the pad's motors, with two short pulses when on); 4
 * closes, back to the carousel. */
void n_option_Vibration(void) {
    FRAME(0x40);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, R[30]);
    MEM_W32(sp + 0x34, R[23]);
    MEM_W32(sp + 0x30, R[22]);
    MEM_W32(sp + 0x2C, R[21]);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x20, R[18]);
    MEM_W32(sp + 0x18, R[16]);
    const u32 step = MEM_R32(OM_SCREEN);
    if (step == 0) {
        const u32 n = MEM_R32(OM_CNT) + 1;
        MEM_W32(OM_CNT, n);
        if ((s32)n < 3) return;
        if (MEM_R32(0x800CCC1Cu) != 6) {
            MEM_W32(0x800CCC1Cu, 6);
            MEM_W32(sp + 0x10, 0x800CDA50u);
            gcall_ss(0x800C9800u, 0x800115C0u, 0x800C3E4Cu, 0x8005854Cu, 0x800CC9FCu, 0x2A);
            gcall_ss(0x800C980Cu, 0x800927D8u, 0x800CDA50u, 0xFFFFFFFFu, R[6], R[7]);
        }
        u32 s = om_sprite(0x800C9814u);
        if (s) {
            MEM_W16(s + 0x10, 0x680); MEM_W16(s + 0x12, 0x200); MEM_W16(s + 0x18, 1);
            MEM_W32(s + 0x30, 0x800CC918u);
            const u32 f = MEM_R16(s + 0x20);
            MEM_W32(s + 0x34, 0x800CBEA8u);
            MEM_W16(s + 0x20, f | 0x22);
        }
        for (u32 i = 0; i < 2; i++) {
            s = om_sprite(0x800C98A4u);
            if (s) {
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x800C98D8u, OM_IMAGE, s, 0x800CC3E8u, R[6], R[7]);
                MEM_W16(s + 8, 0x4D); MEM_W16(s + 0x14, 0x51); MEM_W16(s + 0x10, 0x300);
                MEM_W16(s + 0x12, 0x500 + i * 0x200);
                MEM_W16(s + 0x18, 3);
                MEM_W32(s + 0x34, 0x800CBEA8u);
            }
            s = om_sprite(0x800C9908u);
            if (s) {
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 0x10, i == 0 ? 0x340 : 0x3C0);
                MEM_W16(s + 0x20, f | (i == 0 ? 0x42 : 0x22));
                MEM_W16(s + 0x18, 2);
                MEM_W16(s + 0x12, 0x580 + i * 0x200);
                MEM_W16(s + 0x24, i);
                MEM_W32(s + 0x34, 0x800CC0DCu);
                MEM_W32(s + 0x30, MEM_R32(0x800CC9B0u + i * 4));
            }
            if (i + 1 < 2) LOOP_POLL(0x800C9980u);
        }
        s = om_sprite(0x800C9990u);
        if (s) {
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x42);
            MEM_W16(s + 0x10, OM_VIBRATION != 0 ? 0x500 : 0x4C0);
            MEM_W16(s + 0x12, 0x640); MEM_W16(s + 0x18, 2);
            MEM_W32(s + 0x34, 0x800CC130u);
            MEM_W32(s + 0x30, MEM_R32(0x800CC9BCu + (OM_VIBRATION << 2)));
        }
        s = om_sprite(0x800C9A20u);
        if (s) {
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
            gcall_ra(0x800C9A60u, OM_IMAGE, s, 0x800CC3E8u, R[6], R[7]);
            MEM_W16(s + 0x10, 0x810); MEM_W16(s + 0x12, 0x500); MEM_W16(s + 0x18, 6);
            MEM_W32(s + 0x34, 0x800CC1D8u);
        }
        for (u32 k = 0; k < 2; k++) {
            const u32 a = gcall_ra(0x800C9A9Cu, OM_ALLOC, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                s = OM_SPRITE(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
                gcall_ra(0x800C9AD0u, OM_IMAGE, s, 0x800CC3ACu, R[6], R[7]);
                MEM_W16(s + 8, 0x54); MEM_W16(s + 0x14, 0x45); MEM_W16(s + 0x16, 0x10); MEM_W16(s + 0xA, 0x10);
                MEM_W16(s + 0x10, k ? 0xCF0 : 0x890);
                MEM_W16(s + 0x12, 0x580); MEM_W16(s + 0x18, 5);
                const u32 x = MEM_R16(s + 0x10);
                MEM_W32(s + 0x34, 0x800CA240u);
                const u32 v = MEM_R16(s + 6);
                MEM_W16(s + 0x24, k);
                MEM_W16(s + 0x26, (u32)((s32)(s16)x >> 4));
                MEM_W16(s + 0x28, v);
            }
            s = om_sprite(0x800C9B40u);
            if (s) {
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 0x24, k); MEM_W16(s + 0x26, a);
                MEM_W16(s + 0x20, f | 0x40);
                if (k == 0) { MEM_W32(s + 0x30, 0x800CC9B8u); MEM_W16(s + 0x28, 0x1A0); }
                else { MEM_W32(s + 0x30, 0x800CC998u); MEM_W16(s + 0x28, 0x160); }
                MEM_W16(s + 0x12, 0x5C0); MEM_W16(s + 0x18, 4);
                MEM_W32(s + 0x34, 0x800CA358u);
            }
            s = om_sprite(0x800C9BBCu);
            if (s) {
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x800C9BF0u, OM_IMAGE, s, 0x800CC3D4u, R[6], R[7]);
                if (k == 0) {
                    MEM_W16(s + 0x12, 0x460);
                    const u32 x = MEM_R16(s + 4), y = MEM_R16(s + 6);
                    MEM_W16(s + 4, x + 0xA8); MEM_W16(s + 6, y + 0x70);
                } else {
                    const u32 x = MEM_R16(s + 4);
                    MEM_W16(s + 0x12, 0x8C0); MEM_W16(s + 4, x + 0x9A);
                }
                MEM_W16(s + 0x14, 0xE); MEM_W16(s + 8, 0xE); MEM_W16(s + 0x16, 0xE); MEM_W16(s + 0xA, 0xE);
                MEM_W16(s + 0x10, 0x200); MEM_W16(s + 0x18, 1);
                const u32 e = MEM_R16(s + 0xE);
                MEM_W32(s + 0x34, 0x800CBEA8u);
                MEM_W16(s + 0xE, e + 1);
            }
            if (k + 1 < 2) LOOP_POLL(0x800C9C70u);
        }
        if (MEM_R32(0x800CCC10u) == 0x200000) gcall_ra(0x800C9CA0u, 0x800CBD60u, 0x800CC4ACu, 0, 0x10, 0xB8);
        MEM_W32(OM_SEL, 0);
        gcall_ra(0x800C9CB4u, 0x80090B90u, 0, 0x10, R[6], R[7]);
        MEM_W32(OM_SCREEN, MEM_R32(OM_SCREEN) + 1);
        gcall_ra(0x800C9CCCu, 0x80090C90u, R[4], R[5], R[6], R[7]);
        return;
    }
    if (step == 1) {
        gcall_ra(0x800C9CE8u, 0x80090C90u, R[4], R[5], R[6], R[7]);
        if (OM_CLOSING != 0) return;
        MEM_W32(OM_CNT, 0);
        MEM_W32(OM_RPT, 0x10);
        MEM_W32(OM_SLIDE, 0);
        MEM_W32(OM_OPEN, 0);
        MEM_W32(OM_SCREEN, MEM_R32(OM_SCREEN) + 1);
        return;
    }
    if (step == 2) {
        if (OM_PADTYPE != 0x200000) {
            u32 b = MEM_R32(0x800B4B94u);
            b = (b & 0x1000) ? (b | 0x8000) : (b & 0xFFFF7FFFu);
            MEM_W32(0x800B4B94u, b);
            b = MEM_R32(0x800B4B94u);
            b = (b & 0x4000) ? (b | 0x2000) : (b & 0xFFFFDFFFu);
            MEM_W32(0x800B4B94u, b);
        }
        if (OM_P(0x800C9DA8u, 0x800) || OM_P(0x800C9DC4u, 0x40)) {
            if (!om_repeat_faster(1)) return;
            MEM_W32(OM_SEL, MEM_R32(OM_SEL) ^ 1);
            om_tick();
            return;
        }
        if (OM_P(0x800C9E2Cu, 0x7FF) && !OM_Q(0x800C9E4Cu, 0x7FF)) goto leave;
        if (OM_P(0x800C9E68u, 0x20) && !OM_Q(0x800C9E88u, 0x20)) {
            if (MEM_R32(OM_SEL) != 0) goto leave;
            MEM_W32(OM_OPEN, 0);
            MEM_W32(OM_VAL, OM_VIBRATION);
            MEM_W32(OM_SCREEN, MEM_R32(OM_SCREEN) + 1);
            gcall_ra(0x800C9EE0u, OM_SOUND, 0, 2, 0x7F, 0x7F);
        }
        goto rest;
    leave:
        MEM_W32(OM_SEL, 1);
        gcall_ra(0x800C9F04u, OM_SOUND, 0, 3, 0x7F, 0x7F);
        MEM_W32(OM_SCREEN, 4);
        gcall_ra(0x800C9F1Cu, 0x80090BF0u, 0, 0x10, R[6], R[7]);
        goto rest;
    }
    if (step != 3) {
        gcall_ra(0x800CA1E0u, 0x80090C90u, R[4], R[5], R[6], R[7]);
        if (OM_CLOSING != 4) return;
        gcall_ra(0x800CA1FCu, 0x800CBD48u, R[4], R[5], R[6], R[7]);
        MEM_W32(OM_CNT, 0);
        MEM_W32(OM_SCREEN, 0);
        MEM_W32(0x800CCBCCu, 1);
        return;
    }
    {
        const u32 sl = MEM_R32(OM_SLIDE);
        if ((s32)sl < 0) {
            const u32 wait = MEM_R32(OM_OPEN);
            u32 d = 0u - sl;
            MEM_W32(OM_SLIDE, d);
            if (wait != 0) MEM_W32(OM_OPEN, wait - 1);
            else {
                d -= 0x40;
                MEM_W32(OM_SLIDE, d);
                if (!((s32)d > 0)) {
                    MEM_W32(OM_CNT, 0);
                    MEM_W32(OM_SLIDE, 0);
                    MEM_W32(OM_SCREEN, 2);
                    MEM_W32(OM_RPT, 0x10);
                    MEM_W32(OM_OPEN, 1);
                }
            }
            MEM_W32(OM_SLIDE, 0u - MEM_R32(OM_SLIDE));
            return;
        }
        if ((s32)sl < 147) {
            MEM_W32(OM_SLIDE, sl + 0x40);
            if (!((s32)(sl + 0x40) < 147)) MEM_W32(OM_SLIDE, 0x93);
            return;
        }
    }
    if (OM_P(0x800C9FD8u, 0x7FF) && !OM_Q(0x800C9FF8u, 0x7FF)) {
        MEM_W32(OM_SLIDE, 0u - MEM_R32(OM_SLIDE));
        gcall_ra(0x800CA024u, OM_SOUND, 0, 3, 0x7F, 0x7F);
        return;
    }
    if (OM_P(0x800CA044u, 0x800) || OM_P(0x800CA060u, 0x40)) {
        if (!om_repeat_faster(0)) return;
        MEM_W32(OM_VAL, MEM_R32(OM_VAL) ^ 1);
        om_tick();
        return;
    }
    if (OM_P(0x800CA104u, 0x20) && !OM_Q(0x800CA124u, 0x20)) {
        MEM_W32(OM_OPEN, 4);
        MEM_W32(0x80062DA4u, MEM_R32(OM_VAL));
        MEM_W32(OM_SLIDE, 0u - MEM_R32(OM_SLIDE));
        gcall_ra(0x800CA170u, OM_SOUND, 0, 2, 0x7F, 0x7F);
        if (OM_VIBRATION != 0) {
            gcall_ra(0x800CA188u, 0x8001367Cu, 0, R[5], R[6], R[7]);
            gcall_ra(0x800CA19Cu, 0x800135A8u, 0, 0, 8, 0xFF);
            gcall_ra(0x800CA1B0u, 0x800135A8u, 0, 1, 8, 0xFF);
        } else gcall_ra(0x800CA1C0u, 0x80013698u, 0, R[5], R[6], R[7]);
    }
rest:
    MEM_W32(OM_CNT, 0);
    MEM_W32(OM_RPT, 0x10);
}

/* ---- the menu's thread ---- */

/* 800C6060: leaving the menu: the settings taken from the menu's copies
 * (the screen's place, the key layouts, the sound mode and volumes), two
 * blank frames, the game's sprites and frame callback put back, the
 * game's thread released and this one ended. Runs in the menu's thread:
 * the frame, registers and return addresses are the original's, as the
 * thread is switched away in it. */
void n_option_Leave(void) {
    FRAME(0x28);
    const u32 in_s0 = R[16], in_s1 = R[17], in_s2 = R[18], in_s3 = R[19];
    MEM_W32(sp + 0x1C, R[19]); R[19] = 0x80060000u;
    MEM_W32(sp + 0x18, R[18]); R[18] = 0x800AFC88u;
    const u32 ot = MEM_R8(0x80062D1Cu) * 20 + 0x800AFC88u;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W16(0x80062E18u, MEM_R16(0x800CCC24u));
    MEM_W16(0x80062E1Au, MEM_R16(0x800CCC26u));
    MEM_W16(0x80062DD4u, MEM_R16(0x800CCC28u));
    MEM_W16(0x80062DD6u, MEM_R16(0x800CCC2Cu));
    MEM_W32(0x80062E20u, MEM_R32(0x800CCC34u));
    MEM_W16(0x80062DB4u, MEM_R16(0x800CCC38u));
    MEM_W16(0x80062DB6u, MEM_R16(0x800CCC3Cu));
    MEM_W8(0x800BBD10u, MEM_R8(0x800CCC40u));
    gcall_ra(0x800C6124u, 0x8002DED8u, 0, 0, ot, R[7]);
    R[17] = 0x80060000u; R[16] = 1;
    MEM_W32(0x80062DF0u, 1);
    gcall_ra(0x800C6138u, 0x8001306Cu, 1, R[5], R[6], R[7]);
    gcall_ra(0x800C6158u, 0x8002DED8u, 0, 0, MEM_R8(0x80062D1Cu) * 20 + 0x800AFC88u, R[7]);
    MEM_W32(0x80062DF0u, R[16]);
    gcall_ra(0x800C6164u, 0x8001306Cu, 1, R[5], R[6], R[7]);
    gcall_ra(0x800C6174u, 0x8007CC74u, 0x800CDA50u, 0, R[6], R[7]);
    gcall_ra(0x800C6180u, 0x80011558u, 0x8006F1E4u, R[5], R[6], R[7]);
    gcall_ra(0x800C6188u, 0x800255F8u, 0, R[5], R[6], R[7]);
    MEM_W8(0x80062E1Cu, 2);
    MEM_W16(0x800A55A2u, 0);
    gcall_ra(0x800C61A4u, 0x800131C8u, 0, R[5], R[6], R[7]);
    gcall_ra(0x800C61ACu, 0x800130B4u, R[4], R[5], R[6], R[7]);
    R[16] = in_s0; R[17] = in_s1; R[18] = in_s2; R[19] = in_s3;
}

/* 800CB7A4: the menu's thread: the game's thread held and its frame
 * callback off, the sprites all freed, sound 2, the menu opened and its
 * own frame callback (0x800CBDE4) set; then every frame: the pad read
 * (0x80071584; a DualShock's stick as the d-pad), the menu's frame, its
 * sprites and drawing, and a vertical blank by a mode switch. Never
 * returns (800C6060 ends the thread). The frame, registers and return
 * addresses are the original's. */
void n_option_Thread(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, R[18]);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    gcall_ra(0x800CB7C0u, 0x800131A4u, 0, R[5], R[6], R[7]);
    gcall_ra(0x800CB7C8u, 0x80011558u, 0, R[5], R[6], R[7]);
    R[16] = 0x800D0000u;
    MEM_W8(0x800CCD5Cu, 0xFF);
    MEM_W8(0x800CCC6Cu, 0xFF);
    MEM_W32(0x800CCE58u, 0x800EDA50u);
    gcall_ra(0x800CB7F8u, 0x80039898u, 0x800EDA50u, 0, 4, 0x800D0000u);
    for (u32 i = 0; i < 72; i++) {
        const u32 p = MEM_R32(0x800CCE58u);
        MEM_W16(p + 0x20, 1);
        MEM_W32(0x800CCE58u, p + 0x38);
        if (i + 1 < 72) LOOP_POLL(0x800CB818u);
    }
    gcall_ra(0x800CB830u, OM_SOUND, 0, 2, 0x7F, 0x7F);
    R[18] = 0x800B0000u;
    gcall_ss(0x800CB838u, 0x800C3E80u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CB844u, 0x80011558u, 0x800CBDE4u, R[5], R[6], R[7]);
    R[17] = 0x800A8840u;
    R[16] = 0x800B0000u;
    for (;;) {
        gcall_ra(0x800CB854u, 0x80071584u, R[4], R[5], R[6], R[7]);
        if ((MEM_R32(0x80062ED0u) & 0x400030u) == 0x400000u) {
            if (!(MEM_R8(0x800A8841u) < 0xB1)) MEM_W32(0x800B4B94u, MEM_R32(0x800B4B94u) | 0x2000);
            if (MEM_R8(0x800A8841u) < 0x50) MEM_W32(0x800B4B94u, MEM_R32(0x800B4B94u) | 0x8000);
            const u32 x = MEM_R8(0x800A8840u);
            if (!(x < 0xB1)) MEM_W32(0x800B4B94u, MEM_R32(0x800B4B94u) | 0x4000);
            if (x < 0x50) MEM_W32(0x800B4B94u, MEM_R32(0x800B4B94u) | 0x1000);
        }
        gcall_ss(0x800CB904u, 0x800C3F9Cu, R[4], R[5], R[6], R[7]);
        gcall_ra(0x800CB90Cu, 0x800CBC28u, R[4], R[5], R[6], R[7]);
        gcall_ra(0x800CB914u, 0x800CBA8Cu, R[4], R[5], R[6], R[7]);
        gcall_ra(0x800CB91Cu, 0x8001306Cu, 1, R[5], R[6], R[7]);
        LOOP_POLL(0x800CB91Cu);
    }
}

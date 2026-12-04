/* Small pause-screen ("conpau_e") functions not reached by the eq
 * scenarios. Each is checked on its own against the translation on a save
 * with the module loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

/* 800CDBA8: the file viewer's base (0x800B3D54) and its page table (+0x900) */
void n_cpl_800CDBA8(void) {
    V0 = MEM_R32(0x800B3D54u);
    R[3] = 0x800D0000u;
    MEM_W32(0x800CFE20u, V0);
    V0 += 0x900;
    MEM_W32(0x800CFE1Cu, V0);
}
/* 800C9084 / 800C7840: a sound (0x800805F4(0, 3, 0x7F, 0x7F)), then the
 * menu reset, or the 0x800CF668 state 3 and the HUD sprite's flag */
static void cpl_beep(u32 ra) {
    gcall_ra(ra, 0x800805F4u, 0, 3, 0x7F, 0x7F);
}
void n_cpl_800C9084(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    cpl_beep(0x800C90A0u);
    V0 = gcall_ra(0x800C90A8u, 0x800C90B8u, R[4], R[5], R[6], R[7]);
}
void n_cpl_800C7840(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    cpl_beep(0x800C785Cu);
    R[3] = 0x800D0000u;
    V0 = 3;
    MEM_W8(0x800CF668u, V0);
    R[3] = MEM_R32(0x800C39A8u);
    V0 = 1;
    MEM_W16(R[3] + 0x1C, V0);
}
/* 800CE6F8: the map's rooms shaded (the current map 0x800B3D14 +4, 0x10) */
void n_cpl_800CE6F8(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = MEM_R32(0x800B3D14u) | 0x80000000u;
    R[3] = 0x80000000u;
    V0 = gcall_ra(0x800CE71Cu, 0x800CC570u, MEM_R32(V0 + 4), 0x10, A2, A3);
}
/* 800CD860: a file reader set to the start of the file list */
void n_cpl_800CD860(void) {
    R[5] = 0x800D0000u;
    V0 = MEM_R32(0x800CFE78u + 4) + 1;
    MEM_W32(A0 + 0x10, V0);
    R[3] = MEM_R32(0x800B3D54u);
    V0 = MEM_R32(0x800CFE78u);
    MEM_W32(A0 + 4, 0);
    MEM_W32(A0 + 8, 0);
    MEM_W32(A0 + 0xC, 0);
    V0++;
    MEM_W32(A0, R[3]);
    MEM_W32(A0 + 0x14, V0);
}
/* 800CB060: the menu reset when cancel (0x20) is pressed on pad 1 and
 * not on pad 2 */
void n_cpl_800CB060(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x800CB078u, 0x800CBF10u, (u32)(s32)(s16)MEM_R16(0x800B4B94u), 0x20, A2, A3) << 16;
    if (V0 == 0) { V0 = 0x800B0000u; return; }
    V0 = gcall_ra(0x800CB090u, 0x800CBF10u, (u32)(s32)(s16)MEM_R16(0x800B3CC4u), 0x20, R[6], R[7]) << 16;
    if (V0 != 0) return;
    V0 = gcall_ra(0x800CB0A4u, 0x800C90B8u, R[4], R[5], R[6], R[7]);
}
/* 800CD4C0: every sprite of the 180 at 0x800C09D8 (0x44 bytes) with flag
 * 0x1000 set back to 1 */
void n_cpl_800CD4C0(void) {
    R[4] = 0; R[5] = 1;
    R[3] = 0x800C09D8u + 0x1C;
    for (;;) {
        V0 = MEM_R16(R[3]) & 0x1000;
        if (V0 != 0) MEM_W16(R[3], R[5]);
        V0 = R[4] + 1;
        R[4] = V0;
        V0 = (s32)(s16)V0 < 180;
        R[3] += 0x44;
        if (!V0) break;
        LOOP_POLL(0x800CD4FCu);
    }
}
/* 800CD80C: a file reader set to the current page (four bytes of the
 * page header at +4) */
void n_cpl_800CD80C(void) {
    R[5] = MEM_R32(0x800CFE20u) + 8;
    V0 = MEM_R32(0x800CFE1Cu) + 4;
    R[3] = MEM_R8(V0); V0++;
    MEM_W32(A0, R[3]);
    R[3] = MEM_R8(V0); V0++;
    MEM_W32(A0 + 4, R[3]);
    R[3] = MEM_R8(V0); V0++;
    MEM_W32(A0 + 8, R[3]);
    R[3] = MEM_R8(V0); V0++;
    MEM_W32(A0 + 0x10, R[5]);
    MEM_W32(A0 + 0x14, V0);
    MEM_W32(A0 + 0xC, R[3]);
}
/* 800CE148: the file screen left: 800CE0A4, sprite level 0x40, the HUD
 * sprite's flag 0x1000 cleared, sprites reset, its handler 0x800C50A8 */
void n_cpl_800CE148(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    MEM_W16(0x800CFE00u, 0);
    gcall_ra(0x800CE160u, 0x800CE0A4u, A0, A1, A2, A3);
    R[16] = 0x800C0000u;
    R[5] = MEM_R32(0x800C39A8u);
    R[4] = 0x800C0000u;
    V0 = MEM_R16(R[5] + 0x1C);
    R[3] = 0x40;
    MEM_W16(0x800C09D4u, R[3]);
    V0 &= 0xEFFF;
    MEM_W16(R[5] + 0x1C, V0);
    gcall_ra(0x800CE184u, 0x800CD4C0u, R[4], R[5], R[6], R[7]);
    R[3] = MEM_R32(0x800C39A8u);
    V0 = 0x800C50A8u;
    MEM_W32(R[3] + 0x3C, V0);
    R[16] = s0;
}
/* 800CD78C: a 3D view set up for the file viewer (320x240, depth 5000,
 * scratchpad work area, buffers at 0x800D28B0 / 0x800E2A80) */
void n_cpl_800CD78C(void) {
    MEM_W32(A0 + 0x1C, 0x140);
    MEM_W32(A0 + 0x24, 0xF0);
    MEM_W32(A0 + 0x2C, 0x1388);
    MEM_W32(A0 + 0x30, 0x1F800000u);
    MEM_W32(A0 + 0x64, 0x200);
    MEM_W32(A0 + 0x7C, 0x800D28B0u);
    MEM_W32(A0 + 0x80, 0x800E2A80u);
    MEM_W32(A0 + 0x84, 0x40);
    V0 = 1;
    R[3] = 0x800D0000u;
    MEM_W32(A0 + 0x88, V0);
    V0 = 0xA;
    MEM_W32(A0 + 0x18, 0); MEM_W32(A0 + 0x20, 0); MEM_W32(A0 + 0x5C, 0); MEM_W32(A0 + 0x60, 0);
    MEM_W16(A0 + 0x58, 0); MEM_W16(A0 + 0x56, 0); MEM_W16(A0 + 0x54, 0);
    MEM_W32(A0 + 0x8C, 0);
    MEM_W16(0x800CFE14u, V0);
}
/* 800C650C: the 16 listed sprites (0x800CF998, -1 for none) set back to
 * 1; the HUD sprite's handler 0x800C50A8 */
void n_cpl_800C650C(void) {
    R[4] = 0; R[8] = 0x800CF998u; R[7] = 0xFFFFFFFFu; R[6] = 0x800C09D8u; R[5] = 1;
    V0 = R[4] << 16;
    for (;;) {
        V0 = (u32)((s32)V0 >> 15) + R[8];
        R[3] = (u32)(s32)(s16)MEM_R16(V0);
        if (R[3] != R[7]) MEM_W16(R[3] * 0x44u + R[6] + 0x1C, R[5]);
        V0 = R[4] + 1;
        R[4] = V0;
        V0 = (s32)(s16)V0 < 16;
        if (!V0) break;
        LOOP_POLL(0x800C656Cu);
        V0 = R[4] << 16;
    }
    R[3] = 0x800C0000u;
    MEM_W32(0x800CF8BCu, 0);
    R[3] = MEM_R32(0x800C39A8u);
    V0 = 0x800C50A8u;
    MEM_W32(R[3] + 0x3C, V0);
}
/* 800CC250: the HUD sprite's map (0x800B3D14) noted; +0x22 set to the
 * index of the map page whose room list holds the current room */
void n_cpl_800CC250(void) {
    R[5] = MEM_R32(0x800B3D14u);
    R[4] = MEM_R32(0x800C39A8u);
    MEM_W32(R[4] + 0x38, R[5]);
    R[3] = MEM_R32(R[5]);
    V0 = 0xFFFFFFFFu;
    R[6] = 0;
    if (R[3] == V0) return;
    R[10] = V0;
    R[8] = MEM_R32(0x800B3F08u);
    R[9] = R[4];
    for (;;) {
        R[4] = MEM_R32(R[5]);
        V0 = (u32)(s32)(s16)MEM_R16(R[4]);
        R[3] = MEM_R16(R[4]);
        if (V0 != R[10]) {
            V0 = R[3] << 16;
            R[7] = 0xFFFFFFFFu;
            for (;;) {
                V0 = (u32)((s32)V0 >> 16);
                R[4] += 0xE;
                if (R[8] == V0) { MEM_W16(R[9] + 0x22, R[6]); return; }
                V0 = (u32)(s32)(s16)MEM_R16(R[4]);
                R[3] = MEM_R16(R[4]);
                if (V0 == R[7]) break;
                V0 = R[3] << 16;
                LOOP_POLL(0x800CC2C0u);
            }
        }
        R[5] += 0xC;
        V0 = MEM_R32(R[5]);
        R[6]++;
        if (V0 == R[10]) return;
        LOOP_POLL(0x800CC2D4u);
    }
}
/* 800CD8A0: a grid of (cols+1) x (rows+1) points 16 apart, centred, at the
 * file viewer's base (0x800B3D54) */
void n_cpl_800CD8A0(void) {
    V0 = 0x800CFE78u;
    R[14] = MEM_R32(0x800B3D54u);
    R[9] = MEM_R32(0x800CFE78u + 4);
    R[8] = MEM_R32(0x800CFE78u);
    R[5] = 0;
    if ((s32)R[9] < 0) return;
    R[13] = (s32)R[8] < (s32)R[5];
    R[12] = R[8] + 1;
    R[10] = R[8] << 3;
    R[11] = R[9] << 3;
    R[7] = 0;
    for (;;) {
        R[4] = 0;
        if (R[13] == 0) {
            R[6] = (R[5] << 4) - R[11];
            R[3] = (R[7] << 3) + R[14];
            for (;;) {
                V0 = (R[4] << 4) - R[10];
                MEM_W16(R[3], V0);
                MEM_W16(R[3] + 2, R[6]);
                MEM_W16(R[3] + 4, 0);
                R[4]++;
                V0 = (s32)R[8] < (s32)R[4];
                R[3] += 8;
                if (V0) break;
                LOOP_POLL(0x800CD908u);
            }
        }
        R[5]++;
        V0 = (s32)R[9] < (s32)R[5];
        R[7] += R[12];
        if (V0) break;
        LOOP_POLL(0x800CD918u);
    }
}
/* 800CE0A4: the screen reset for the file viewer: display off, VRAM
 * corner cleared (rect at 0x800C3F3C), geometry and screen set up,
 * 0x8006DC24, display on */
void n_cpl_800CE0A4(void) {
    FRAME(0x28);
    MEM_W32(sp + 0x20, R[31]);
    R[10] = 0x800C3F3Cu;
    R[3] = rt_lwr(rt_lwl(R[3], R[10] + 3), R[10]);
    R[8] = rt_lwr(rt_lwl(R[8], R[10] + 7), R[10] + 4);
    rt_swl(sp + 0x1B, R[3]); rt_swr(sp + 0x18, R[3]);
    rt_swl(sp + 0x1F, R[8]); rt_swr(sp + 0x1C, R[8]);
    gcall_ra(0x800CE0DCu, 0x800352DCu, 0, A1, A2, A3);
    gcall_ra(0x800CE0F0u, 0x800354F8u, sp + 0x18, 0, 0, 0);
    gcall_ra(0x800CE0F8u, 0x80035374u, 0, R[5], R[6], R[7]);
    gcall_ra(0x800CE100u, 0x8002A350u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CE108u, 0x8002D818u, 0x10E, R[5], R[6], R[7]);
    MEM_W32(sp + 0x10, 0);
    gcall_ra(0x800CE120u, 0x8002C7C8u, 0x140, 0xF0, 4, 1);
    gcall_ra(0x800CE128u, 0x8002D798u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800CE130u, 0x8006DC24u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x800CE138u, 0x800352DCu, 1, R[5], R[6], R[7]);
}
/* 800CE438: the file viewer's scroll: the view moved by the step
 * (0x800CFE0C / 0x800CFE10) and the step counts for the zoom noted */
void n_cpl_800CE438(void) {
    R[4] = 0x800CFE90u;
    V0 = (u32)(s32)(s16)MEM_R16(R[4] + 0x90) - 0x200;
    R[3] = MEM_R32(R[4] + 0x84);
    rt_div(V0, R[3]);
    V0 = LO;
    R[3] = 0x800D0000u;
    R[8] = MEM_R32(0x800CFE0Cu);
    R[6] = (s32)R[8] >= 0 ? R[8] : 0u - R[8];
    V0 = (u32)(s32)(s16)V0;
    rt_div(R[6], V0);
    R[6] = LO;
    R[7] = MEM_R32(0x800CFE10u);
    R[5] = (s32)R[7] >= 0 ? R[7] : 0u - R[7];
    rt_div(R[5], V0);
    R[5] = LO;
    R[3] = MEM_R32(R[4] + 0x60) - R[7];
    V0 = MEM_R32(R[4] + 0x5C);
    MEM_W32(R[4] + 0x60, R[3]);
    MEM_W32(R[4] + 0x70, R[3]);
    R[3] = 0x800D0000u;
    V0 -= R[8];
    MEM_W32(R[4] + 0x5C, V0);
    MEM_W32(R[4] + 0x6C, V0);
    V0 = 0x800D0000u;
    MEM_W16(0x800CFE08u, R[6]);
    R[6]++;
    MEM_W16(0x800CFE08u, R[6]);
    MEM_W16(0x800CFE0Au, R[5]);
    R[5]++;
    MEM_W16(0x800CFE0Au, R[5]);
}
/* 800CDFE4 / 800CDF20: a zoom step out / in (the depth +0x64 by +0x84,
 * kept between 0x200 and +0x90); the end ends the zoom (+0x8C) and, for
 * code 4, sets the HUD sprite's handler 0x800CE200 */
static void cpl_zoom(int in, u32 ra, u32 fn) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    const u32 code = gcall_ra(ra, fn, A0, A1, A2, A3);
    R[3] = 0x800CFE90u;
    R[4] = MEM_R32(R[3] + 0x64);
    R[5] = code;
    int more;
    if (in) { R[6] = code; R[4] = (u32)(s32)(s16)MEM_R16(R[3] + 0x90); R[5] = MEM_R32(R[3] + 0x64); more = (s32)R[5] < (s32)R[4]; }
    else more = !((s32)R[4] < 513);
    if (more) {
        V0 = in ? R[5] + MEM_R32(R[3] + 0x84) : R[4] - MEM_R32(R[3] + 0x84);
        MEM_W32(R[3] + 0x64, V0);
    } else {
        if (in) { MEM_W32(R[3] + 0x8C, 1); MEM_W32(R[3] + 0x64, R[4]); }
        else { MEM_W32(R[3] + 0x64, 0x200); MEM_W32(R[3] + 0x8C, 0); }
        V0 = (u32)(s32)(s16)(in ? R[6] : R[5]);
        R[3] = 4;
        if (V0 == R[3]) {
            V0 = MEM_R32(0x800C39A8u);
            R[3] = 0x800CE200u;
            MEM_W32(V0 + 0x3C, R[3]);
        }
    }
    R[5] = 0x800CFE90u;
    R[3] = MEM_R32(R[5] + 0x64);
    V0 = (s32)R[3] < 512;
    if (V0) R[3] = 0x200;
    else {
        R[4] = (u32)(s32)(s16)MEM_R16(R[5] + 0x90);
        V0 = (s32)R[4] < (s32)R[3];
        if (V0) R[3] = R[4];
    }
    MEM_W32(R[5] + 0x64, R[3]);
}
void n_cpl_800CDFE4(void) { cpl_zoom(0, 0x800CDFF4u, 0x800CE5D0u); }
void n_cpl_800CDF20(void) { cpl_zoom(1, 0x800CDF30u, 0x800CE4E0u); }

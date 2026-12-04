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

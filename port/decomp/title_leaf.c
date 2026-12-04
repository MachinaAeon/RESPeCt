/* Small title-module functions not reached by the eq scenarios. Each is
 * checked on its own against the translation on a save with the title
 * module loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

/* 8006CF00: the frame count (VSync(1)) kept in 0x80080560 */
void n_til_8006CF00(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x8006CF10u, 0x800255F8u, 1, A1, A2, A3);
    R[3] = 0x80080000u;
    MEM_W32(0x80080560u, V0);
}
/* 8007EB10: a percentage (a * 100 / b, at most 100; 0 when b is 0) */
void n_til_8007EB10(void) {
    if (A1 == 0) { V0 = 0; return; }
    V0 = A0 * 100u;
    rt_div(V0, A1);
    R[5] = LO;
    if (!((s32)R[5] < 101)) R[5] = 0x64;
    V0 = R[5];
}
/* 8006F528: a countdown (0x80080ED8) by 8; at 0, state 10 / 8 */
void n_til_8006F528(void) {
    R[3] = 0x80080000u;
    V0 = MEM_R32(0x80080ED8u) - 8;
    MEM_W32(0x80080ED8u, V0);
    if ((s32)V0 > 0) return;
    MEM_W32(0x80080ED8u, 0);
    V0 = 0xA;
    MEM_W32(0x800805D4u, V0);
    MEM_W32(0x80080EE4u, 0);
    V0 = 8;
    MEM_W32(0x80080EE8u, V0);
}
/* menu item updates on the current item (0x80080E50): hidden (+0x20 = 1)
 * when 0x80080634 is clear */
static int til_item_hidden(void) {
    V0 = MEM_R32(0x80080634u);
    if (V0 != 0) { V0 = 0x80080000u; return 0; }
    R[3] = MEM_R32(0x80080E50u);
    V0 = 1;
    MEM_W16(R[3] + 0x20, V0);
    return 1;
}
/* 8007AACC: style 1 when the item is the selected one (0x80082494), else 3 */
void n_til_8007AACC(void) {
    if (til_item_hidden()) return;
    R[4] = MEM_R32(0x80080E50u);
    V0 = MEM_R32(0x80082494u);
    R[3] = MEM_R16(R[4] + 0x24);
    V0 = V0 != R[3] ? 3 : 1;
    MEM_W16(R[4] + 0xE, V0);
}
/* 8007A868: style 3 when bit 4 of 0x800824B8 is set, else 1 */
void n_til_8007A868(void) {
    if (til_item_hidden()) return;
    V0 = MEM_R32(0x800824B8u) & 0x10;
    const u32 c = V0 != 0;
    V0 = 0x80080000u;
    R[3] = MEM_R32(0x80080E50u);
    V0 = c ? 3 : 1;
    MEM_W16(R[3] + 0xE, V0);
}
/* 8007ABC8: a bar shown (bit 1, width |v|, x 0xE0 - |v|) from 0x80082488 */
void n_til_8007ABC8(void) {
    if (til_item_hidden()) return;
    R[3] = MEM_R32(0x80082488u);
    V0 = 0x80080000u;
    if (R[3] == 0) {
        R[3] = MEM_R32(0x80080E50u);
        V0 = MEM_R16(R[3] + 0x20) & 0xFFFD;
        MEM_W16(R[3] + 0x20, V0);
        return;
    }
    R[4] = MEM_R32(0x80080E50u);
    V0 = MEM_R16(R[4] + 0x20) | 2;
    MEM_W16(R[4] + 0x20, V0);
    if ((s32)R[3] < 0) R[3] = 0u - R[3];
    V0 = 0xE0 - R[3];
    MEM_W16(R[4] + 4, V0);
    MEM_W16(R[4] + 0x14, R[3]);
    MEM_W16(R[4] + 8, R[3]);
}
/* 8007A9AC: a signed number's text codes (0xD for minus, digit + 0x10,
 * 0xFF end); the 0x800824D0 word copied to 0x80080610 */
void n_til_8007A9AC(void) {
    V0 = A0 + 0x10;
    if ((s32)A0 < 0) {
        MEM_W8(A1, 0xD);
        R[5] = A1 + 1;
        R[4] = 0u - A0;
        V0 = R[4] + 0x10;
    }
    MEM_W8(R[5], V0);
    V0 = 0xFF;
    R[3] = 0x80080000u;
    MEM_W8(R[5] + 1, V0);
    V0 = 0x80080000u;
    R[9] = 0x800824D0u; R[8] = 0x80080610u;
    R[6] = rt_lwr(rt_lwl(R[6], R[9] + 3), R[9]);
    rt_swl(R[8] + 3, R[6]); rt_swr(R[8], R[6]);
}
/* 80073DF0: state 3; counters cleared; 0x80080000-0x940 copied to
 * 0x800823C8; bit 31 of 0x800823C4 cleared */
void n_til_80073DF0(void) {
    R[6] = 0x7FFFFFFFu;
    R[3] = 0x80080000u;
    V0 = 3;
    MEM_W32(0x80082474u, V0);
    MEM_W32(0x80080ED8u, 0);
    MEM_W32(0x800823F8u, 0);
    R[5] = 0x80080000u;
    R[4] = MEM_R32(0x8007F6C0u);
    V0 = MEM_R32(0x800823C4u) & R[6];
    MEM_W32(0x800823C8u, R[4]);
    MEM_W32(0x800823C4u, V0);
}
/* 80079478: the bar (as 8007ABC8) shown only in page 3 on the selected
 * item */
void n_til_80079478(void) {
    if (til_item_hidden()) return;
    R[3] = MEM_R32(0x8008247Cu);
    V0 = 0x80080000u;
    int show = 0;
    if (R[3] == 3) {
        R[4] = MEM_R32(0x80080E50u);
        V0 = MEM_R32(0x80082494u);
        R[3] = MEM_R16(R[4] + 0x24);
        if (V0 == R[3]) {
            R[3] = MEM_R32(0x80082488u);
            show = R[3] != 0;
        }
        V0 = 0x80080000u;
    }
    if (!show) {
        R[3] = MEM_R32(0x80080E50u);
        V0 = MEM_R16(R[3] + 0x20) & 0xFFFD;
        MEM_W16(R[3] + 0x20, V0);
        return;
    }
    V0 = MEM_R16(R[4] + 0x20) | 2;
    MEM_W16(R[4] + 0x20, V0);
    if ((s32)R[3] < 0) R[3] = 0u - R[3];
    V0 = 0xE0 - R[3];
    MEM_W16(R[4] + 4, V0);
    MEM_W16(R[4] + 0x14, R[3]);
    MEM_W16(R[4] + 8, R[3]);
}
/* 8007AB20: style by 0x80082494, the y (0x4C0 / 0x500) and text by the
 * language (0x80062DA4, table 0x8007FDC4) */
void n_til_8007AB20(void) {
    if (til_item_hidden()) return;
    V0 = MEM_R32(0x80082494u);
    R[3] = MEM_R32(0x80080E50u);
    V0 = V0 != 0 ? 3 : 1;
    MEM_W16(R[3] + 0xE, V0);
    V0 = MEM_R32(0x80062DA4u);
    R[3] = MEM_R32(0x80080E50u);
    V0 = V0 != 0 ? 0x500 : 0x4C0;
    MEM_W16(R[3] + 0x10, V0);
    R[4] = 0x80080000u;
    R[3] = 0x8007FDC4u;
    V0 = (MEM_R32(0x80062DA4u) << 2) + R[3];
    R[3] = MEM_R32(0x80080E50u);
    V0 = MEM_R32(V0);
    MEM_W32(R[3] + 0x30, V0);
}
/* 80079640: an item linked to a record (+0x26, 56-byte records at
 * 0x800813E0): shown with bit 1 when the record's is, styled by the
 * selection (0x80082498), its y offset by the record's */
void n_til_80079640(void) {
    if (til_item_hidden()) return;
    R[5] = MEM_R32(0x80080E50u);
    V0 = MEM_R16(R[5] + 0x26);
    R[6] = V0 * 56u + 0x800813E0u;
    V0 = MEM_R16(R[6] + 0x20) & 2;
    R[3] = 0x80080000u;
    if (V0 == 0) {
        V0 = MEM_R16(R[5] + 0x20) & 0xFFFD;
        MEM_W16(R[5] + 0x20, V0);
        return;
    }
    V0 = MEM_R16(R[5] + 0x20);
    R[4] = MEM_R16(R[5] + 0x24);
    R[3] = MEM_R32(0x80082498u);
    V0 |= 2;
    MEM_W16(R[5] + 0x20, V0);
    V0 = R[3] != R[4] ? 3 : 1;
    MEM_W16(R[5] + 0xE, V0);
    R[4] = MEM_R32(0x80080E50u);
    V0 = MEM_R16(R[6] + 0x10);
    R[3] = MEM_R16(R[4] + 0x28);
    V0 += R[3];
    MEM_W16(R[4] + 0x10, V0);
}

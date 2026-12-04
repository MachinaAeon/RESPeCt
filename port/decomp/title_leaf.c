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
/* 8007A654: as 80079640, with the selection test inverted (0x80082498 ^ 1) */
void n_til_8007A654(void) {
    if (til_item_hidden()) return;
    R[4] = MEM_R32(0x80080E50u);
    V0 = MEM_R16(R[4] + 0x26);
    R[5] = V0 * 56u + 0x800813E0u;
    V0 = MEM_R16(R[5] + 0x20) & 2;
    if (V0 == 0) {
        V0 = MEM_R16(R[4] + 0x20) & 0xFFFD;
        MEM_W16(R[4] + 0x20, V0);
        return;
    }
    V0 = MEM_R16(R[4] + 0x20) | 2;
    MEM_W16(R[4] + 0x20, V0);
    V0 = MEM_R32(0x80082498u) ^ 1;
    R[3] = MEM_R16(R[4] + 0x24);
    V0 = V0 != R[3] ? 3 : 1;
    MEM_W16(R[4] + 0xE, V0);
    R[4] = MEM_R32(0x80080E50u);
    V0 = MEM_R16(R[5] + 0x10);
    R[3] = MEM_R16(R[4] + 0x28);
    V0 += R[3];
    MEM_W16(R[4] + 0x10, V0);
}
/* 8007D4CC: the save screen's text built once; back to state 8 when
 * cancel (0x20) is pressed on either pad and no other button (0x7FF) */
void n_til_8007D4CC(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0); R[16] = 0x80080000u;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R32(0x80082538u) == 0) {
        MEM_W32(0x8008257Cu, 0x80080388u);
        R[3] = 0x80080388u;
        gcall_ra(0x8007D4FCu, 0x8007D70Cu, A0, A1, A2, A3);
        MEM_W32(0x80082538u, MEM_R32(0x80082538u) + 1);
    }
    R[16] = 0x80080000u;
    int set = 0;
    if ((gcall_ra(0x8007D51Cu, 0x8007D590u, (u32)(s32)(s16)MEM_R16(0x800805CCu), 0x20, R[6], R[7]) << 16) != 0 &&
        (gcall_ra(0x8007D534u, 0x8007D590u, (u32)(s32)(s16)MEM_R16(0x80080E48u), 0x20, R[6], R[7]) << 16) == 0)
        set = 1;
    else if ((gcall_ra(0x8007D54Cu, 0x8007D590u, (u32)(s32)(s16)MEM_R16(0x800805CCu), 0x7FF, R[6], R[7]) << 16) != 0 &&
             (gcall_ra(0x8007D564u, 0x8007D590u, (u32)(s32)(s16)MEM_R16(0x80080E48u), 0x7FF, R[6], R[7]) << 16) == 0)
        set = 1;
    V0 = 0x80080000u;
    if (set) {
        R[3] = 8;
        MEM_W32(0x80082534u, R[3]);
        MEM_W32(0x80082538u, 0);
    }
    R[16] = s0;
}
/* 8007EC2C: the card format step: a message first, then after three
 * frames the card formatted (kc 80039408); state 3 on success, else the
 * error text and state 4 */
void n_til_8007EC2C(void) {
    V0 = MEM_R32(0x80082538u);
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    if (V0 == 0) {
        gcall_ra(0x8007EC5Cu, 0x8007154Cu, 0x800801C0u, 0, 0x30, 0xA8);
    } else if ((s32)V0 >= 4) {
        R[16] = 0x80080000u;
        V0 = gcall_ra(0x8007EC88u, 0x80039408u, (MEM_R32(0x80082574u) & 1) << 4, A1, A2, A3);
        R[3] = 0x80080000u;
        if (V0 != 0) {
            V0 = 3;
            MEM_W32(0x80082534u, V0);
            V0 = MEM_R32(0x80082574u) & 1;
            R[3] = 0x80080000u;
            MEM_W32(0x80082558u, V0);
        } else {
            R[3] = 0x80080000u;
            MEM_W32(0x8008257Cu, 0x800801FCu);
            V0 = 4;
            MEM_W32(0x80082534u, V0);
        }
        V0 = 0x80080000u;
        MEM_W32(0x80082538u, 0);
        goto out;
    }
    R[3] = 0x80080000u;
    V0 = MEM_R32(0x80082538u) + 1;
    MEM_W32(0x80082538u, V0);
out:
    R[16] = s0;
}
/* 800716E0: up to three 0xFC markers in a text record (0x26C-byte records
 * at 0x80080F00) set from the two argument words (2 -> 0, else 1) */
void n_til_800716E0(void) {
    FRAME(8);
    R[3] = A2 * 0x26Cu + 0x80080F00u;
    MEM_W32(sp, A0);
    MEM_W32(sp + 4, A1);
    R[4] = MEM_R8(R[3]);
    V0 = 0xFF;
    R[7] = 0;
    if (R[4] == V0) return;
    R[6] = 0xFC; R[11] = 2; R[10] = 1; R[8] = V0; R[9] = 3; R[5] = sp;
    for (;;) {
        if (R[4] == R[6]) {
            V0 = MEM_R32(R[5]);
            R[3]++;
            MEM_W8(R[3], V0 != R[11] ? R[10] : 0);
            R[5] += 4;
            R[3]++;
            V0 = MEM_R8(R[3]);
            R[7]++;
            if (V0 != R[8]) {
                R[4] = 0xFF;
                for (;;) {
                    if (V0 == R[6]) { LOOP_POLL(0x8007177Cu); R[3]++; break; }
                    R[3]++;
                    V0 = MEM_R8(R[3]);
                    if (V0 == R[4]) break;
                    LOOP_POLL(0x80071790u);
                }
            }
        }
        if (R[7] == R[9]) return;
        R[3]++;
        R[4] = MEM_R8(R[3]);
        if (R[4] == R[8]) return;
        LOOP_POLL(0x800717ACu);
    }
}

/* Small functions of the main game module ("test") not reached by the eq
 * scenarios: stubs, constant returns, getters and comparators. Each is
 * checked on its own against the translation on a save with the module
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "decomp.h"
#include "poll.h"

/* stubs returning -1, 0 or 1, or nothing */
void n_tl_8006E97C(void) { V0 = 0xFFFFFFFFu; }
void n_tl_8006EB70(void) { V0 = 0xFFFFFFFFu; }
void n_tl_80087930(void) { V0 = 0; }
void n_tl_80087A00(void) { V0 = 0; }
void n_tl_80087A08(void) { V0 = 1; }
void n_tl_80087A10(void) { V0 = 1; }
void n_tl_80087A18(void) { V0 = 1; }
void n_tl_80088348(void) { V0 = 1; }
void n_tl_800885EC(void) { V0 = 1; }
void n_tl_800885F4(void) { V0 = 1; }
void n_tl_800885FC(void) { V0 = 0; }
void n_tl_80088604(void) { V0 = 0; }
void n_tl_8008860C(void) { V0 = 0; }
void n_tl_80088F54(void) { V0 = 1; }
void n_tl_8008D934(void) { V0 = 0; }
void n_tl_8008DC8C(void) { }
void n_tl_8009FE1C(void) { }
/* the addresses of four kernel tables */
void n_tl_8006EB40(void) { V0 = 0x8002EC58u; }
void n_tl_8006EB4C(void) { V0 = 0x8002EEC8u; }
void n_tl_8006EB58(void) { V0 = 0x8002F0F8u; }
void n_tl_8006EB64(void) { V0 = 0x8002F548u; }
/* 8007EF44: a flag (0x800BAAA0) cleared */
void n_tl_8007EF44(void) { V0 = 0x800C0000u; MEM_W16(0x800BAAA0u, 0); }
/* 8007C0C4: qsort comparator, words *b - *a */
void n_tl_8007C0C4(void) { R[3] = MEM_R32(A1); V0 = R[3] - MEM_R32(A0); }
/* 8008214C: 1 when a's angle (+0x1C6) is within half a turn ahead of b's
 * ((a - b + 0x400) & 0xFFF < 0x800) */
void n_tl_8008214C(void) {
    V0 = (u32)(s32)(s16)MEM_R16(A0 + 0x1C6);
    R[3] = (u32)(s32)(s16)MEM_R16(A1 + 0x1C6);
    V0 = ((V0 - R[3] + 0x400) & 0xFFF) < 2048;
}

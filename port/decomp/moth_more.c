/* More of the moth program (ENEMPROG 59, slot B; ENEMPROG 43 is the same
 * code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* empty handlers */
void n_e59_801020EC(void) { }
void n_e59_80102130(void) { }
void n_e59_801021F8(void) { }

/* 80102138: set the action phase (+0x316) to 1 */
void n_e59_80102138(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80102180 / 801021BC: the handler for the move (+0x318) from the table
 * at 0x80102674 */
static void e59_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x80102674u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_e59_80102180(void) { e59_dispatch(0x801021ACu); }
void n_e59_801021BC(void) { e59_dispatch(0x801021E8u); }

/* 80102098: off its floor (+0x1D8), with the work block's (0x80102748)
 * +0x10 clear, start clip 8 (0x8008127C) */
void n_e59_80102098(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = MEM_R32(A0 + 0x1D8);
    R[3] = MEM_R16(V0 + 0x14);
    V0 = MEM_R16(V0 + 0xE);
    if (R[3] == V0) { V0 = 0x80100000u; return; }
    V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(0x80102748u) + 0x10);
    R[5] = 8;
    if (V0 != 0) return;
    V0 = gcall_ra(0x801020DCu, 0x8008127Cu, A0, 8, 1, A3);
}

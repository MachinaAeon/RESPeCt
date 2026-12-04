/* More of the zombie program (ENEMPROG 50, slot B; ENEMPROG 34 is the
 * same code for slot A): small functions not reached by the eq scenarios,
 * each checked on its own against the translation on a save with the
 * program loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* animation / sound ids */
void n_e50_80101274(void) { V0 = 0x10; }
void n_e50_80101298(void) { V0 = 0x2F; }
void n_e50_801012A0(void) { V0 = 0x11; }
void n_e50_801012A8(void) { V0 = 0x800E; }
void n_e50_801012B0(void) { V0 = 0xF; }
void n_e50_801012B8(void) { V0 = 0xE; }
/* returns its second argument */
void n_e50_80101D3C(void) { V0 = A1; }
void n_e50_801012C0(void) { V0 = A1; }
/* empty */
void n_e50_80103498(void) { }
void n_e50_80103F6C(void) { }
/* the zombie's +0x85E short */
void n_e50_80101268(void) { V0 = (u32)(s32)(s16)MEM_R16(A0 + 0x85E); }
/* +0x316 set to 1 */
void n_e50_801040FC(void) { V0 = 1; MEM_W16(A0 + 0x316, V0); }
/* 0x2F when +0x320 has bit 7, else 0x8010 */
void n_e50_8010127C(void) {
    R[3] = MEM_R32(A0 + 0x320) & 0x80;
    V0 = 0x2F;
    if (R[3] != 0) { LOOP_POLL(0x80101288u); return; }
    V0 = 0x8010;
}
/* 80103F74: a sound (0x8008035C with 4, 4, 4) */
void n_e50_80103F74(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80103F8Cu, 0x8008035Cu, A0, 4, 4, 4);
}
/* 80102770: past a wall (zombie_CrossedWall against the player) the
 * zombie turns back (0x8007F210), else it avoids walls */
void n_e50_80102770(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    V0 = gcall_ra(0x80102790u, 0x80100AE8u, e + 0x198, 0x800A85D8u, A2, A3);
    if ((s32)V0 < 0) V0 = gcall_ra(0x801027B0u, 0x8007F210u, e, R[5], R[6], R[7]);
    else V0 = gcall_ra(0x801027A0u, 0x80100E24u, e, R[5], R[6], R[7]);
    R[16] = s0;
}

/* More of the crow program (ENEMPROG 52, slot B; ENEMPROG 36 is the same
 * code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define CWM_WORK  0x80104580u   /* the current crow's work block (crow.c: CW) */

/* 80103794 (e): the clip's bookkeeping in the work block: +0x10 counts
 * the frames a clip frame (+0x1D8's +0x14) has been held (0 past the
 * clip's end), +0x12 the count before, +0x14 the frames left to the
 * current segment's end, +1 the event bit (bit 31) of the model's
 * (+0x88C) frame record */
void n_cwm_80103794(void) {
    const u32 e = A0;
    u32 clip = MEM_R32(e + 0x1D8);
    if (MEM_R16(clip + 0x16) < MEM_R16(clip + 0x14)) {
        MEM_W16(MEM_R32(CWM_WORK) + 0x10, 0);
    } else {
        const u32 w = MEM_R32(CWM_WORK);
        const u32 held = MEM_R16(w + 0x10);
        MEM_W16(w + 0x12, held);
        if ((u32)(s32)(s16)held != MEM_R16(MEM_R32(e + 0x1D8) + 0x14))
            MEM_W16(w + 0x10, MEM_R16(w + 0x10) + 1);
    }
    clip = MEM_R32(e + 0x1D8);
    const u32 last = MEM_R16(clip + 0x16) - 1;
    const u32 seg = MEM_R16(clip + (MEM_R8(clip + 0xC) << 2) + 0x14);
    MEM_W16(MEM_R32(CWM_WORK) + 0x14, last - seg);
    const u32 model = MEM_R32(e + 0x88C);
    clip = MEM_R32(e + 0x1D8);
    const u32 frames = MEM_R32(model + 8) + 4;
    u32 rec;
    if ((s8)MEM_R8(clip + 0xD) < 0) rec = MEM_R32(frames + (MEM_R16(clip + 0x14) << 2) - 4);
    else rec = MEM_R32(frames + (MEM_R16(clip + 0x16) << 2) + 4);
    V0 = MEM_R32(CWM_WORK);
    MEM_W8(V0 + 1, rec >> 31);
}

/* 80103E24: set the action phase (+0x316) to 1 */
void n_cwm_80103E24(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80103E6C / 80103EA8: the handler for the move (+0x318) from the table
 * at 0x801043D0 */
static void cwm_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x801043D0u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_cwm_80103E6C(void) { cwm_dispatch(0x80103E98u); }
void n_cwm_80103EA8(void) { cwm_dispatch(0x80103ED4u); }

/* empty handler */
void n_cwm_80103EE4(void) { }

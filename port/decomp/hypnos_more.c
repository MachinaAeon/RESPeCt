/* More of the Hypnos program (ENEMPROG 48, slot A; ENEMPROG 64 is the
 * same code for slot B): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define HYM_WORK       0x800FC8F0u   /* the current Hypnos's work block (hypnos.c: HY) */
#define HYM_ANIMEVENT  0x800F8A98u   /* (e, part, k) */
#define HYM_ANIM       0x800F8C34u   /* (e, anim, blend) */

/* 800F95A4 (e): with flag 0x40 (+0x320) start action 0xB */
void n_hym_800F95A4(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = MEM_R32(A0 + 0x320) & 0x40;
    if (V0) V0 = gcall_ra(0x800F95C8u, HYM_ANIM, A0, 0xB, 0x80, A3);
}

/* 800F95D8 (e): on part 1's event bit: mode 1 and action 2 */
void n_hym_800F95D8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    V0 = gcall_ra(0x800F95F4u, HYM_ANIMEVENT, e, 1, 1, A3);
    if (V0) {
        MEM_W8(MEM_R32(HYM_WORK) + 1, 1);
        V0 = gcall_ra(0x800F9618u, HYM_ANIM, e, 2, 0x80, R[7]);
    }
    R[16] = s0;
}

/* empty handler */
void n_hym_800FB6F8(void) { }

/* 800FBFD8 (e, k): in the sixth 20 of k - 1 (100..119) add the player's
 * (0x800AB518) +0x364 to the enemy's +0x46 */
void n_hym_800FBFD8(void) {
    if ((u32)(((unsigned long long)(A1 - 1) * 0xCCCCCCCDull) >> 32) >> 4 == 5)
        MEM_W16(A0 + 0x46, MEM_R16(A0 + 0x46) + MEM_R16(MEM_R32(0x800AB518u) + 0x364));
    V0 = 0;
}

/* 800FC098: set the action phase (+0x316) to 1 */
void n_hym_800FC098(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 800FC0E0 / 800FC11C: the handler for the move (+0x318) from the table
 * at 0x800FC828 */
static void hym_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x800FC828u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_hym_800FC0E0(void) { hym_dispatch(0x800FC10Cu); }
void n_hym_800FC11C(void) { hym_dispatch(0x800FC148u); }

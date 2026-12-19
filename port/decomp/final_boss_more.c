/* More of the final boss program (ENEMPROG 63, slot B; ENEMPROG 47 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* what a lui of an address's high half leaves (the same in both slots) */
#define LUI_OF(a) ((u32)((((a) + 0x8000u) >> 16) << 16))
#define FBM_WORK       0x80103478u   /* the current boss's work block (final_boss.c: FB) */
#define FBM_ANIMEVENT  0x80100AECu   /* (e, part, k) */
#define FBM_ANIM       0x80100C48u   /* (e, anim, blend) */
#define FBM_SWIPE      0x80100D0Cu   /* (e): close enough to swipe? */
#define FBM_DODGE      0x8010115Cu   /* (e) */

/* empty handlers */
void n_fbm_801017D8(void) { }
void n_fbm_80102840(void) { }

/* 801024D0: at the end of the clip (+0x1D8: frame +0x14 past the last
 * +0x16) and with part 1's event bit: in mode 4 dodge, else when close
 * enough swipe: mode 1 and action 2 */
void n_fbm_801024D0(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    const u32 clip = MEM_R32(e + 0x1D8);
    V0 = MEM_R16(clip + 0x16) < MEM_R16(clip + 0x14);
    if (V0) goto out;
    V0 = gcall_ra(0x8010250Cu, FBM_ANIMEVENT, e, 1, 1, A3);
    R[17] = LUI_OF(FBM_WORK);
    if (!V0) goto out;
    if (MEM_R8(MEM_R32(FBM_WORK) + 1) == 4) {
        V0 = gcall_ra(0x80102534u, FBM_DODGE, e, R[5], R[6], R[7]);
        goto out;
    }
    V0 = gcall_ra(0x80102544u, FBM_SWIPE, e, R[5], R[6], R[7]);
    if (!V0) goto out;
    MEM_W8(MEM_R32(FBM_WORK) + 1, 1);
    V0 = gcall_ra(0x80102564u, FBM_ANIM, e, 2, 0x10, R[7]);
out:
    R[16] = s0; R[17] = s1;
}

/* 80102C7C (e, k): in the sixth 20 of k - 1 (100..119) add the player's
 * (0x800AB518) +0x364 to the enemy's +0x46 */
void n_fbm_80102C7C(void) {
    if ((u32)(((unsigned long long)(A1 - 1) * 0xCCCCCCCDull) >> 32) >> 4 == 5)
        MEM_W16(A0 + 0x46, MEM_R16(A0 + 0x46) + MEM_R16(MEM_R32(0x800AB518u) + 0x364));
    V0 = 0;
}

/* 80102CC8: set the action phase (+0x316) to 1 */
void n_fbm_80102CC8(void) {
    V0 = 1;
    MEM_W16(A0 + 0x316, V0);
}

/* 80102D10 / 80102D4C: the handler for the move (+0x318) from the table
 * at 0x801033E4 */
static void fbm_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x801033E4u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_fbm_80102D10(void) { fbm_dispatch(0x80102D3Cu); }
void n_fbm_80102D4C(void) { fbm_dispatch(0x80102D78u); }

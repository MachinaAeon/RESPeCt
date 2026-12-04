/* Small functions of the main game module ("test") not reached by the eq
 * scenarios: stubs, constant returns, getters and comparators. Each is
 * checked on its own against the translation on a save with the module
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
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

/* 80092C90: the 0x800A0CC0 flag cleared unless 0x800B3E40 is set */
void n_tl_80092C90(void) {
    V0 = MEM_R32(0x800B3E40u);
    const u32 c = V0 != 0;
    V0 = 0x800A0000u;
    if (!c) MEM_W32(0x800A0CC0u, 0);
}
/* 800840F4 / 8008443C: empty functions with a frame pointer */
static void tl_fp_stub(void) { FRAME(8); MEM_W32(sp, R[30]); }
void n_tl_800840F4(void) { tl_fp_stub(); }
void n_tl_8008443C(void) { tl_fp_stub(); }
/* 80084598: mode 5 with a value (0x800BB19C, 0x800BB198) */
void n_tl_80084598(void) {
    FRAME(8);
    MEM_W32(sp, R[30]);
    MEM_W32(sp + 8, A0);
    V0 = 5;
    MEM_W32(0x800BB19Cu, V0);
    V0 = MEM_R32(sp + 8);
    MEM_W32(0x800BB198u, V0);
}
/* 800895E8: a stream's bit 0 of +8 cleared, its pointer past a short; 0 */
void n_tl_800895E8(void) {
    V0 = MEM_R16(A0 + 8) & 0xFFFE;
    R[3] = MEM_R32(A0) + 2;
    MEM_W16(A0 + 8, V0);
    V0 = 0;
    MEM_W32(A0, R[3]);
}
/* 8006F1C0: the frame count (VSync(1)) kept in 0x800A8508 */
void n_tl_8006F1C0(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x8006F1D0u, 0x800255F8u, 1, A1, A2, A3);
    R[3] = 0x800B0000u;
    MEM_W32(0x800A8508u, V0);
}
/* 8007652C: state 0x12, the 0x800B4DBC pointer advanced by 0x18; 0 */
void n_tl_8007652C(void) {
    R[5] = 0x800B0000u; R[4] = 0x800A0000u;
    V0 = MEM_R32(0x800B4DBCu);
    R[3] = 0x12;
    MEM_W32(0x800A0CBCu, R[3]);
    MEM_W32(0x800B4DBCu, V0 + 0x18);
    V0 = 0;
}
/* 80080F74: a sound fade at rate 0x100 */
void n_tl_80080F74(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80080F8Cu, 0x80011EC4u, (u32)(s32)(s16)A0, 0x100, A2, A3);
}
/* 80092AF0: a CD request (kc 80015144 on 0x80058510); the 0x800A0CC0 flag
 * cleared */
void n_tl_80092AF0(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x80092B04u, 0x80015144u, 0x80058510u, A1, A2, A3);
    V0 = 0x800A0000u;
    MEM_W32(0x800A0CC0u, 0);
}
/* 8007804C: in mode 3, 0x800BB194 set to 1 */
void n_tl_8007804C(void) {
    R[3] = MEM_R32(0x800B3E20u);
    V0 = 3;
    const u32 c = R[3] != V0;
    R[3] = 0x800C0000u;
    if (c) { LOOP_POLL(0x80078058u); return; }
    V0 = 1;
    LOOP_POLL(0x80078060u);
    MEM_W32(0x800BB194u, V0);
}
/* 80090C2C / 80090C5C: the fade tiles set up, fade mode 5 (level 0) or 6
 * (level 0xFF) */
void n_tl_80090C2C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x80090C3Cu, 0x80090AB8u, A0, A1, A2, A3);
    R[3] = 5;
    MEM_W16(0x800A55A2u, R[3]);
    V0 = 0x800C0000u;
    MEM_W16(0x800BBCE0u, 0);
}
void n_tl_80090C5C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x80090C6Cu, 0x80090AB8u, A0, A1, A2, A3);
    V0 = 6;
    MEM_W16(0x800A55A2u, V0);
    R[3] = 0x800C0000u;
    V0 = 0xFF;
    MEM_W16(0x800BBCE0u, V0);
}
/* 80077968: the height (0x800B3D48) stored to 0x800B4DFC, resetting
 * 0x800B4DE4 when it crosses -140 */
void n_tl_80077968(void) {
    V0 = MEM_R32(0x800B3D48u);
    R[1] = (s32)0xFFFFFF74u < (s32)V0;
    R[3] = 0x800B0000u;
    R[4] = (s32)(s16)MEM_R16(0x800B4DFCu) < -139;
    R[1] = R[4] ^ R[1];
    if (R[1] == 0) MEM_W32(0x800B4DE4u, 0);
    MEM_W16(0x800B4DFCu, V0);
}
/* 80077690: 1 when the 0x80062E38 word is 0x80000 and 0x80062ED4's bits
 * 0x7F8000 are 0x10000 */
void n_tl_80077690(void) {
    R[1] = (MEM_R32(0x80062E38u) ^ 0x00080000u) < 1;
    R[3] = MEM_R32(0x80062ED4u);
    V0 = ((R[3] & 0x007F8000u) ^ 0x00010000u) < 1;
    V0 &= R[1];
}
/* 8007D6A4: a message from the table at 0x800A1680 shown; 0x800BA9F4 set */
void n_tl_8007D6A4(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x8007D6C8u, 0x8007D6E0u, MEM_R32(0x800A1680u + (A0 << 2)), 0, A2, A3);
    R[3] = 0x800C0000u;
    V0 = 1;
    MEM_W32(0x800BA9F4u, V0);
}

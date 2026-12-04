/* More of the cerberus program (ENEMPROG 51, slot B; ENEMPROG 35 is the
 * same code for slot A): functions not reached by the eq scenarios, each
 * checked on its own against the translation on a save with the program
 * loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

/* empty handlers */
void n_e51_801038FC(void) { }
void n_e51_801039F0(void) { }
void n_e51_80103B60(void) { }
void n_e51_80103B68(void) { }
void n_e51_80103B70(void) { }
void n_e51_80103B78(void) { }
void n_e51_80103BC4(void) { }
void n_e51_80103C80(void) { }
/* 80103C08 / 80103C44: the handler for the dog's move (+0x318) from the
 * table at 0x80104190 */
static void e51_dispatch(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    R[3] = 0x80104190u;
    V0 = ((u32)(s32)(s16)MEM_R16(A0 + 0x318) << 2) + R[3];
    V0 = MEM_R32(V0);
    V0 = gcall_ra(ra, V0, A0, A1, A2, A3);
}
void n_e51_80103C08(void) { e51_dispatch(0x80103C34u); }
void n_e51_80103C44(void) { e51_dispatch(0x80103C70u); }
/* 801039F8 / 80103AAC: steering toward the player; once roughly facing
 * them (within a quarter turn) the dog switches to move 2; its turn
 * stepped (0x8006F7A8 by 0x80104188) */
static void e51_face(u32 ra1, u32 ra2) {
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x14, R[31]);
    gcall_ra(ra1, 0x80100870u, e, 1, 0, 0x30);
    V0 = (u32)(s32)(s16)MEM_R16(0x800A8606u) - (u32)(s32)(s16)MEM_R16(e + 0x1C6);
    if ((s32)V0 < 0) V0 = 0u - V0;
    V0 = (((V0 + 0xFFFFFBFFu) & 0xFFFF) < 0x7FF) ^ 1;
    if (V0 == 0) {
        R[4] = 0xFFFF7FF3u;
        MEM_W8(e, 1);
        V0 = 2;
        MEM_W16(e + 0x31A, V0);
        MEM_W16(e + 0x860, V0);
        V0 = 1;
        MEM_W16(e + 0x85C, V0);
        V0 = MEM_R32(e + 0x320);
        R[3] = 0x10;
        MEM_W32(e + 0x8B0, R[3]);
        V0 &= R[4];
        MEM_W32(e + 0x320, V0);
    }
    V0 = gcall_ra(ra2, 0x8006F7A8u, e + 0x1C4, e + 0x87C, MEM_R32(0x80104188u), R[7]);
    R[16] = s0;
}
void n_e51_801039F8(void) { e51_face(0x80103A18u, 0x80103A9Cu); }
void n_e51_80103AAC(void) { e51_face(0x80103ACCu, 0x80103B50u); }
/* the dog switched to a move (state byte 1, +0x31A / +0x860 = move,
 * +0x85C = 1, +0x8B0 = 0x10, flags 0x800C cleared) */
static void e51_set_move(u32 e, u32 mv) {
    R[4] = 0xFFFF7FF3u;
    MEM_W8(e, 1);
    V0 = mv;
    MEM_W16(e + 0x31A, V0);
    MEM_W16(e + 0x860, V0);
    V0 = 1;
    MEM_W16(e + 0x85C, V0);
    V0 = MEM_R32(e + 0x320);
    R[3] = 0x10;
    MEM_W32(e + 0x8B0, R[3]);
    V0 &= R[4];
    MEM_W32(e + 0x320, V0);
}
/* 80102070: the idle dog's checks: a sound at its 0x3C animation frame;
 * unless paused or the player is dead, a near player (under 15000) with
 * a noise bit (0x800B6080) or within 6000, or a gun aimed on screen,
 * makes it react (moves 1 / 2) */
void n_e51_80102070(void) {
    V0 = MEM_R32(0x801043BCu);
    FRAME(0x18);
    const u32 s0 = R[16], e = A0;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x14, R[31]);
    R[3] = (u32)(s32)(s16)MEM_R16(V0 + 0x10);
    R[16] = e;
    if (R[3] == 0x3C) gcall_ra(0x8010209Cu, 0x80080718u, e, 6, A2, A3);
    R[3] = MEM_R32(0x800BB19Cu);
    V0 = 0x800B0000u;
    if (R[3] == 3) goto out;
    V0 = (u32)(s32)(s16)MEM_R16(0x800A8584u);
    if ((s32)V0 <= 0) goto out;
    R[3] = 0;
    if (MEM_R32(e + 0x868) < 0x3A99) {
        V0 = MEM_R32(0x800B6080u);
        R[3] = (V0 & 1) | ((V0 >> 1) & 1);
    }
    if (R[3] != 0) e51_set_move(e, 1);
    if (MEM_R8(0x80062E40u) != 0 && (s32)MEM_R32(0x80062DDCu) >= 0 && (s32)MEM_R32(0x80062DE0u) >= 0) V0 = 1;
    else V0 = MEM_R32(e + 0x868) < 0x1771;
    if (V0 != 0) e51_set_move(e, 2);
out:
    R[16] = s0;
}
/* 80100EA4: 1 when an object lies inside the wedge behind the player
 * (two rays 100 long at +-angle from the player's back, by
 * geom_SideOfLine) */
void n_e51_80100EA4(void) {
    FRAME(0x50);
    const u32 sv[5] = { R[16], R[17], R[18], R[19], R[20] };
    const u32 o = A0, ang = A1;
    MEM_W32(sp + 0x48, sv[4]); R[20] = o;
    MEM_W32(sp + 0x3C, sv[1]); R[17] = ang;
    MEM_W32(sp + 0x40, sv[2]); R[18] = sp + 0x30;
    MEM_W32(sp + 0x44, sv[3]); R[19] = sp + 0x20;
    MEM_W32(sp + 0x38, sv[0]); R[16] = 0x800A85C0u;
    MEM_W32(sp + 0x4C, R[31]);
    MEM_W16(sp + 0x30, MEM_R16(0x800A85C0u + 0x44));
    V0 = MEM_R16(0x800A85C0u + 0x46) + 0x800;
    R[3] = MEM_R16(0x800A85C0u + 0x48);
    MEM_W16(sp + 0x32, V0);
    V0 = (V0 + ang) & 0xFFF;
    MEM_W16(sp + 0x34, R[3]);
    MEM_W16(sp + 0x32, V0);
    gcall_ra(0x80100F10u, 0x8006F7A8u, sp + 0x30, sp + 0x20, 0x64, A3);
    R[17] = (u32)((s32)(ang << 16) >> 15);
    R[7] = MEM_R32(0x800A85C0u + 0x18);
    R[8] = MEM_R32(0x800A85C0u + 0x20);
    MEM_W32(sp + 0x20, MEM_R32(sp + 0x20) + R[7]);
    MEM_W32(sp + 0x28, MEM_R32(sp + 0x28) + R[8]);
    MEM_W16(sp + 0x32, MEM_R16(sp + 0x32) - R[17]);
    gcall_ra(0x80100F54u, 0x8006F7A8u, sp + 0x30, sp + 0x10, 0x64, R[7]);
    R[17] = 0x800A85D8u;
    MEM_W32(sp + 0x10, MEM_R32(sp + 0x10) + MEM_R32(0x800A85C0u + 0x18));
    MEM_W32(sp + 0x18, MEM_R32(sp + 0x18) + MEM_R32(0x800A85C0u + 0x20));
    V0 = gcall_ra(0x80100F8Cu, 0x8007C04Cu, 0x800A85D8u, sp + 0x20, MEM_R32(o + 0x198), MEM_R32(o + 0x1A0));
    if ((s32)V0 <= 0) V0 = 0;
    else {
        R[3] = gcall_ra(0x80100FA4u, 0x8007C04Cu, 0x800A85D8u, sp + 0x10, MEM_R32(o + 0x198), MEM_R32(o + 0x1A0));
        V0 = (s32)R[3] < 0 ? 1 : 0;
    }
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4];
}

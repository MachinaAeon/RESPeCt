/* The kernel's last small functions: CD hardware resets and drive
 * commands, a mode's thread and the idle thread, libetc's interrupt
 * set-up with the point interrupts come back to, the vector normalizing
 * core with its register interface.
 *
 * Decompiled from the game's code; RAM-identical to the originals
 * (function tests, the eq suite and save states made across builds). */
#include "libgs.h"
#include "poll.h"

/* ---- CD ---- */

#define CD_REG0   MEM_R32(0x8005B6B8u)     /* pointers to the drive's registers */
#define CD_REG3   MEM_R32(0x8005B6C4u)

/* 80027988: the drive's interrupts acknowledged until none is pending,
 * its state cleared, the CD's bus timing set (0x1325). */
void n_libcd_HwInit(void) {
    MEM_W8(CD_REG0, 1);
    if (MEM_R8(CD_REG3) & 7) {
        for (;;) {
            MEM_W8(CD_REG0, 1);
            MEM_W8(CD_REG3, 7);
            MEM_W8(MEM_R32(0x8005B6C0u), 7);
            if (!(MEM_R8(CD_REG3) & 7)) break;
            LOOP_POLL(0x80027A04u);
        }
    }
    const u32 t = 0x8005B6D0u;
    MEM_W8(t + 2, 0);
    MEM_W8(t + 1, MEM_R8(t + 2));
    const u32 r0 = CD_REG0;
    MEM_W8(t, 2);
    MEM_W8(r0, 0);
    MEM_W8(CD_REG3, 0);
    V0 = 0x1325;
    MEM_W32(MEM_R32(0x8005B6C8u), V0);
}
/* 800264E0: its caller. */
void n_libcd_HwInitCall(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x800264F0u, 0x80027988u, A0, A1, R[6], R[7]);
}

/* 80027FE0 (address, words): a read of the drive's data by DMA started:
 * the sector buffer requested, the DMA channel set (0x11400100) once the
 * drive has data. Returns 0. */
void n_libcd_DmaRead(void) {
    const u32 a0 = A0, a1 = A1;
    MEM_W8(CD_REG0, 0);
    MEM_W8(CD_REG3, 0x80);
    MEM_W32(MEM_R32(0x8005B6ECu), 0x21020843u);
    MEM_W32(MEM_R32(0x8005B6C8u), 0x1325);
    const u32 p = MEM_R32(0x8005B6F0u);
    MEM_W32(p, MEM_R32(p) | 0x8000);
    MEM_W32(MEM_R32(0x8005B6F4u), a0);
    MEM_W32(MEM_R32(0x8005B6F8u), a1 | 0x10000);
    const u32 r0 = CD_REG0;
    FRAME(8);
    if (!(MEM_R8(r0) & 0x40)) {
        for (;;) {
            if (MEM_R8(r0) & 0x40) break;
            LOOP_POLL(0x8002808Cu);
        }
    }
    MEM_W32(MEM_R32(0x8005B6FCu), 0x11400100u);
    MEM_W32(sp, MEM_R32(MEM_R32(0x8005B6FCu)));
    V0 = 0;
}
/* 800269E0: its caller: 1 when it returned 0. */
void n_libcd_DmaReadCall(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x800269F0u, 0x80027FE0u, A0, A1, R[6], R[7]) < 1;
}
/* 80026A24: 0x80027D78's caller. */
void n_libcd_Call27D78(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x80026A34u, 0x80027D78u, A0, A1, R[6], R[7]);
}

/* 800153CC / 80015428 (result): once the drive is idle (not CdSync's 5),
 * the command 0x10 / 0x11 with its result to `result`. 0, or -1. */
static void cd_command_when_idle(u32 ra, u32 com) {
    FRAME(0x18);
    const u32 in_s0 = R[16];
    MEM_W32(sp + 0x10, R[16]);
    R[16] = A0;
    MEM_W32(sp + 0x14, R[31]);
    if (gcall_ra(ra, 0x8002657Cu, 0, R[16], R[6], R[7]) == 5) V0 = 0xFFFFFFFFu;
    else V0 = gcall_ra(ra + 0x18, 0x80026854u, com, 0, R[16], R[7]) == 0 ? 0xFFFFFFFFu : 0;
    R[16] = in_s0;
}
void n_cd_GetLocL(void) { cd_command_when_idle(0x800153E8u, 0x10); }
void n_cd_GetLocP(void) { cd_command_when_idle(0x80015444u, 0x11); }

/* ---- modes and threads ---- */

/* 80012F8C (thread, mode): the mode's overlay read (the table at
 * 0x80059618) and the thread set to its entry point. Returns 0. */
void n_kernel_ModeLoadFor(void) {
    FRAME(0x20);
    const u32 in_s0 = R[16], in_s1 = R[17];
    MEM_W32(sp + 0x14, R[17]);
    R[17] = A0;
    MEM_W32(sp + 0x10, R[16]);
    R[16] = 0x80059618u + A1 * 12;
    MEM_W32(sp + 0x18, R[31]);
    gcall_ra(0x80012FD0u, 0x80013208u, MEM_R32(R[16]), MEM_R32(R[16] + 4), MEM_R32(0x80010040u), R[7]);
    gcall_ra(0x80012FDCu, 0x8001304Cu, R[17], MEM_R32(R[16] + 8), R[6], R[7]);
    R[16] = in_s0; R[17] = in_s1;
    V0 = 0;
}

/* 80010E30: a mode's thread: the projection reset, a vertical blank,
 * then mode 3 loaded. */
void n_kernel_ModeThread3(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x80010E40u, 0x8002A350u, A0, A1, R[6], R[7]);
    gcall_ra(0x80010E48u, 0x8001306Cu, 1, A1, R[6], R[7]);
    V0 = gcall_ra(0x80010E50u, 0x80012FF4u, 3, A1, R[6], R[7]);
}

/* 80010FF4: a thread that calls the function at gp+0xF8 over and over;
 * with none set it spins (on the value it read, as the original does),
 * so a save state must be possible in the spin. */
void n_kernel_CallbackThread(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    for (;;) {
        V0 = MEM_R32(R[28] + 0xF8);
        while (V0 == 0) SAVE_POLL(0x80011004u);
        gcall_ss(0x80011014u, V0, A0, A1, R[6], R[7]);
        SAVE_POLL(0x80011014u);
    }
}

/* ---- libetc's interrupt set-up ---- */

/* from where its setjmp returns (0x80025A04): a second return is an
 * interrupt, which the handler takes and never comes back from */
static void intr_after_setjmp(u32 sp) {
    if (V0 != 0) gcall_ra(0x80025A14u, 0x80025A74u, A0, A1, R[6], R[7]);
    R[16] = 0x8005A270u;
    MEM_W32(R[16], R[16] + 0xFDC);
    gcall_ra(0x80025A2Cu, 0x800399F8u, R[16] - 4, A1, R[6], R[7]);
    MEM_W16(R[16] - 0x3C, 1);
    u32 r = gcall_ra(0x80025A38u, 0x80025EC8u, A0, A1, R[6], R[7]);
    MEM_W32(MEM_R32(0x8005B2BCu) + 0x14, r);
    r = gcall_ra(0x80025A48u, 0x80025FE8u, A0, A1, R[6], R[7]);
    const u32 q = MEM_R32(0x8005B2BCu);
    MEM_W32(q + 4, r);
    gcall_ra(0x80025A58u, 0x80039910u, q, A1, R[6], R[7]);
    R[16] -= 0x3C;
    gcall_ra(0x80025A60u, 0x80039A18u, A0, A1, R[6], R[7]);
    V0 = R[16];
    R[31] = MEM_R32(sp + 0x14);
    R[16] = MEM_R32(sp + 0x10);
}

/* 8002599C: libetc's ResetCallback, once: interrupts masked, the state
 * (0x8005A234, 0x41A words) cleared, the point to come back to saved
 * (the BIOS's setjmp, into +0x38), the handler's stack and hook set, the
 * DMA and counter callbacks made. Returns the state, or 0 when done
 * before. */
void n_libetc_InitIntr(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[16]);
    R[16] = 0x8005A234u;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R16(R[16]) != 0) {
        V0 = 0;
        R[31] = MEM_R32(sp + 0x14);
        R[16] = MEM_R32(sp + 0x10);
        return;
    }
    const u32 p1 = MEM_R32(0x8005B2C0u), p2 = MEM_R32(0x8005B2C4u);
    MEM_W16(p2, 0);
    MEM_W16(p1, MEM_R16(p2));
    MEM_W32(MEM_R32(0x8005B2C8u), 0x33333333u);
    gcall_ra(0x800259FCu, 0x80025EA4u, R[16], 0x41A, R[6], R[7]);
    V0 = gcall_ra(0x80025A04u, 0x80039818u, R[16] + 0x38, A1, R[6], R[7]);
    intr_after_setjmp(sp);
}
/* 80025A04: where an interrupt comes back to (the frame and registers
 * are the saved ones). */
void n_libetc_IntrEntry(void) {
    intr_after_setjmp(R[29]);
    R[29] += 0x18;
}

/* ---- libgs ---- */

/* 8002FD9C (block): the block's runs copied (0x80033150); returns the
 * address after the block's header (its length in words its first
 * half-word). */
void n_gs_CopyRunsBlock(void) {
    FRAME(0x18);
    const u32 in_s0 = R[16];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, R[16]);
    const u32 a0 = A0;
    R[16] = MEM_R32(a0);
    gcall_ra(0x8002FDC0u, 0x80033150u, R[16], MEM_R32(a0 + 0x18), MEM_R32(a0 + 0x1C), MEM_R32(a0 + 0x24));
    V0 = R[16] + (MEM_R16(R[16]) << 2);
    R[16] = in_s0;
}

/* ---- vector normalizing, the driver file's register interface ---- */

/* 80041C98: t0,t1,t2 = the vector; normalized in place (to 4096). v0 =
 * its squared length. Uses at, v1, t3-t6. */
void n_gte_NormalCore(void) {
    gte_write_data(9, R[8]);
    gte_write_data(10, R[9]);
    gte_write_data(11, R[10]);
    gte_command(0x0A00428u);
    R[11] = gte_read_data(25);
    R[12] = gte_read_data(26);
    R[13] = gte_read_data(27);
    R[11] += R[12];
    V0 = R[11] + R[13];
    gte_write_data(30, V0);
    R[3] = gte_read_data(31);
    R[1] = 0xFFFFFFFEu;
    R[3] &= R[1];
    R[14] = (u32)((s32)(0x1F - R[3]) >> 1);
    R[11] = R[3] - 0x18;
    if ((s32)R[11] < 0) {
        R[11] = 0x18 - R[3];
        R[12] = (u32)((s32)V0 >> (R[11] & 31));
    } else R[12] = V0 << (R[11] & 31);
    R[12] = (R[12] - 0x40) << 1;
    R[13] = 0x80060000u + R[12];
    R[13] = (u32)(s32)(s16)MEM_R16(R[13] + 0x2B90);
    gte_write_data(8, R[13]);
    gte_write_data(9, R[8]);
    gte_write_data(10, R[9]);
    gte_write_data(11, R[10]);
    gte_command(0x190003Du);
    R[8] = (u32)((s32)gte_read_data(25) >> (R[14] & 31));
    R[9] = (u32)((s32)gte_read_data(26) >> (R[14] & 31));
    R[10] = (u32)((s32)gte_read_data(27) >> (R[14] & 31));
}

/* 80041C24 (in, out): a 32-bit vector normalized to 16-bit components. */
void n_gte_VectorNormalSD(void) {
    R[8] = MEM_R32(A0);
    R[9] = MEM_R32(A0 + 4);
    R[10] = MEM_R32(A0 + 8);
    R[7] = R[31];
    gcall_ra(0x80041C80u, 0x80041C98u, A0, A1, R[6], R[7]);
    MEM_W16(A1, R[8]);
    MEM_W16(A1 + 2, R[9]);
    MEM_W16(A1 + 4, R[10]);
    R[31] = R[7];
}

/* 80041D58 (in, out): a matrix made orthonormal from its first two rows
 * (16-bit): the third is their cross product (two OPs), then the second
 * is the cross of the third and the first, and all three are
 * normalized. */
void n_gte_MatrixNormalD(void) {
    const u32 a0 = A0;
    R[8] = (u32)(s32)(s16)MEM_R16(a0);
    R[9] = (u32)(s32)(s16)MEM_R16(a0 + 2);
    R[10] = (u32)(s32)(s16)MEM_R16(a0 + 4);
    R[11] = (u32)(s32)(s16)MEM_R16(a0 + 6);
    R[12] = (u32)(s32)(s16)MEM_R16(a0 + 8);
    R[13] = (u32)(s32)(s16)MEM_R16(a0 + 0xA);
    V0 = gte_read_ctrl(0);
    R[3] = gte_read_ctrl(2);
    R[6] = gte_read_ctrl(4);
    gte_write_ctrl(0, R[8]);
    gte_write_ctrl(2, R[9]);
    gte_write_ctrl(4, R[10]);
    gte_write_data(11, R[13]);
    gte_write_data(9, R[11]);
    gte_write_data(10, R[12]);
    gte_command(0x178000Cu);
    R[15] = gte_read_data(25);
    R[24] = gte_read_data(26);
    R[25] = gte_read_data(27);
    gte_write_ctrl(0, R[11]);
    gte_write_ctrl(2, R[12]);
    gte_write_ctrl(4, R[13]);
    gte_command(0x178000Cu);
    gte_write_data(0, R[11]);
    gte_write_data(1, R[12]);
    gte_write_data(2, R[13]);
    R[8] = gte_read_data(25);
    R[9] = gte_read_data(26);
    R[10] = gte_read_data(27);
    gte_write_ctrl(0, V0);
    gte_write_ctrl(2, R[3]);
    gte_write_ctrl(4, R[6]);
    R[7] = R[31];
    gcall_ra(0x80041DECu, 0x80041C98u, A0, A1, R[6], R[7]);
    MEM_W16(A1, R[8]);
    MEM_W16(A1 + 2, R[9]);
    MEM_W16(A1 + 4, R[10]);
    R[8] = gte_read_data(0);
    R[9] = gte_read_data(1);
    R[10] = gte_read_data(2);
    gcall_ra(0x80041E0Cu, 0x80041C98u, A0, A1, R[6], R[7]);
    MEM_W16(A1 + 6, R[8]);
    MEM_W16(A1 + 8, R[9]);
    MEM_W16(A1 + 0xA, R[10]);
    R[8] = R[15];
    R[9] = R[24];
    R[10] = R[25];
    gcall_ra(0x80041E28u, 0x80041C98u, A0, A1, R[6], R[7]);
    MEM_W16(A1 + 0xC, R[8]);
    MEM_W16(A1 + 0xE, R[9]);
    MEM_W16(A1 + 0x10, R[10]);
    R[31] = R[7];
}

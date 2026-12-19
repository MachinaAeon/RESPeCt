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

/* ---- libcd's CdRead (the game reads the disc its own way: none of
 * these is called) ---- */

#define RD        0x8005B70Cu   /* the read's state: +0 sectors, +4 buffer, +8 where the next
                                 * sector goes, +0xC mode, +0x10 a sector's words, +0x14 sectors
                                 * left (-1 an error), +0x18 the last sector's time, +0x1C the
                                 * read's start, +0x20 the next sector's number, +0x24 idle,
                                 * +0x28 / +0x2C / +0x30 the callbacks set aside, +0x34 result */
#define CD_DMA    (MEM_R32(0x8005B360u) & 1)
#define F_VSYNC   0x800255F8u
#define F_SETSYNC 0x800265BCu   /* the command-done callback; the old one */
#define F_SETREADY 0x800265D0u  /* the data-ready callback; the old one */
#define F_SETDMA  0x80026A00u
#define F_CONTROL 0x800265E4u
#define F_CONTROLF 0x80026720u
#define F_PRINTF  0x80039800u

/* 80028530 (again): start the read, or after an error start it again:
 * the callbacks off; with the lid open (status 0x10) only the status is
 * asked for and the read marked failed; else (again: a pause and a seek
 * back to the last position first) the mode set if it isn't the read's,
 * the data-ready callback set to 800281EC and ReadN sent. The sectors
 * left, -1 if a command failed. */
void n_libcd_ReadStart(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    MEM_W32(sp + 0x20, s2);
    R[18] = A0;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x1C, s1);
    MEM_W32(sp + 0x18, s0);
    gcall_ra(0x80028550u, F_SETSYNC, 0, A1, A2, A3);
    gcall_ra(0x80028558u, F_SETREADY, 0, A1, A2, A3);
    if (CD_DMA) gcall_ra(0x80028578u, F_SETDMA, 0, A1, A2, A3);
    if (gcall_ra(0x80028580u, 0x80026438u, A0, A1, A2, A3) & 0x10) {
        if ((gcall_ra(0x80028594u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3) & 0x3F) == 0)
            gcall_ra(0x800285ACu, F_PRINTF, 0x80010648u, A1, A2, A3);
        gcall_ra(0x800285B8u, F_CONTROLF, 1, 0, A2, A3);
        MEM_W32(RD + 0x1C, gcall_ra(0x800285C0u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3));
        MEM_W32(RD + 0x14, 0xFFFFFFFFu);
        V0 = MEM_R32(RD + 0x14);
        goto out;
    }
    if (R[18] != 0) {
        gcall_ra(0x800285F4u, F_PRINTF, 0x80010660u, A1, A2, A3);
        gcall_ra(0x80028604u, F_CONTROL, 9, 0, 0, A3);
        const u32 pos = gcall_ra(0x8002860Cu, 0x80026468u, A0, A1, A2, A3);
        if (gcall_ra(0x8002861Cu, F_CONTROL, 2, pos, 0, A3) == 0) goto fail;
    }
    gcall_ra(0x8002862Cu, 0x800264E0u, A0, A1, A2, A3);
    R[17] = RD + 0xC;
    R[16] = MEM_R32(RD + 0xC);
    MEM_W8(sp + 0x10, (u8)R[16]);
    R[16] &= 0xFF;
    {
        const int set = R[16] != gcall_ra(0x80028648u, 0x80026448u, A0, A1, A2, A3) || R[18] != 0;
        R[4] = 0xE;
        if (set && gcall_ra(0x80028664u, F_CONTROL, 0xE, sp + 0x10, 0, A3) == 0) goto fail;
    }
    {
        const u32 pos = gcall_ra(0x80028690u, 0x80026468u, A0, A1, A2, A3);
        const u32 n = gcall_ra(0x80028698u, 0x80029F0Cu, pos, A1, A2, A3);
        R[16] = RD;
        MEM_W32(RD + 0x20, n);
        gcall_ra(0x800286B0u, F_SETREADY, 0x800281ECu, A1, A2, A3);
        if (CD_DMA) gcall_ra(0x800286D4u, F_SETDMA, 0x80028460u, A1, A2, A3);
        MEM_W32(RD + 8, MEM_R32(RD + 4));
        gcall_ra(0x800286E8u, F_CONTROLF, 6, 0, A2, A3);
        MEM_W32(RD + 0x14, MEM_R32(RD));
        MEM_W32(RD + 0x18, gcall_ra(0x800286F8u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3));
        V0 = MEM_R32(RD + 0x14);
        goto out;
    }
fail:
    MEM_W32(RD + 0x14, 0xFFFFFFFFu);
    V0 = MEM_R32(RD + 0x14);
out:
    R[18] = MEM_R32(sp + 0x20);
    R[17] = MEM_R32(sp + 0x1C);
    R[16] = MEM_R32(sp + 0x18);
}

/* 800281EC (interrupt, result): the read's data-ready callback. A
 * sector is ready (1): with whole sectors asked for, its header is
 * read first and checked against the number expected; then the data is
 * taken to the buffer (by DMA, whose callback moves on; or straight,
 * moving on here). Anything else is an error. An error starts the read
 * again (80028530); twenty seconds from the start give it up. When
 * nothing is left, or on giving up: the callbacks put back, the drive
 * paused, the read idle, and the program's callback (0x8005B35C) told
 * (2 done, 5 failed). */
void n_libcd_ReadReady(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x24, s1);
    R[17] = A1;
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x20, s0);
    MEM_W32(RD + 0x34, R[17]);
    if ((A0 & 0xFF) != 1) {
        MEM_W32(RD + 0x14, 0xFFFFFFFFu);
    } else if ((s32)MEM_R32(RD + 0x14) > 0) {
        if (MEM_R32(RD + 0x10) == 0x200) {
            if (CD_DMA) {
                gcall_ra(0x8002825Cu, F_SETDMA, 0, A1, A2, A3);
                gcall_ra(0x80028268u, 0x800269E0u, sp + 0x10, 3, A2, A3);
                gcall_ra(0x80028270u, 0x80026A24u, 0, A1, A2, A3);
                gcall_ra(0x8002827Cu, F_SETDMA, 0x80028460u, A1, A2, A3);
            } else {
                gcall_ra(0x8002828Cu, 0x800269C0u, sp + 0x10, 3, A2, A3);
            }
            const u32 n = gcall_ra(0x80028294u, 0x80029F0Cu, sp + 0x10, A1, A2, A3);
            R[16] = RD + 0x20;
            if (n != MEM_R32(RD + 0x20)) {
                gcall_ra(0x800282B8u, F_PRINTF, 0x80010630u, A1, A2, A3);
                MEM_W32(RD + 0x14, 0xFFFFFFFFu);
            }
        }
        if (CD_DMA) {
            gcall_ra(0x800282F4u, 0x800269E0u, MEM_R32(RD + 8), MEM_R32(RD + 0x10), A2, A3);
        } else {
            R[16] = RD + 8;
            gcall_ra(0x80028314u, 0x800269C0u, MEM_R32(RD + 8), MEM_R32(RD + 0x10), A2, A3);
            MEM_W32(RD + 8, MEM_R32(RD + 8) + (MEM_R32(RD + 0x10) << 2));
            MEM_W32(RD + 0x14, MEM_R32(RD + 0x14) - 1);
            MEM_W32(RD + 0x20, MEM_R32(RD + 0x20) + 1);
        }
    }
    {
        const u32 now = gcall_ra(0x8002835Cu, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3);
        R[16] = RD;
        MEM_W32(RD + 0x18, now);
    }
    if ((s32)MEM_R32(RD + 0x14) < 0) gcall_ra(0x80028380u, 0x80028530u, 1, A1, A2, A3);
    if ((s32)(MEM_R32(RD + 0x1C) + 0x4B0) < (s32)gcall_ra(0x80028388u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3))
        MEM_W32(RD + 0x14, 0xFFFFFFFFu);
    if (MEM_R32(RD + 0x14) != 0) {
        V0 = gcall_ra(0x800283BCu, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3);
        if (!((s32)(MEM_R32(RD + 0x1C) + 0x4B0) < (s32)V0)) goto out;
    }
    gcall_ra(0x800283E0u, F_SETREADY, MEM_R32(RD + 0x2C), A1, A2, A3);
    if (CD_DMA) gcall_ra(0x80028404u, F_SETDMA, MEM_R32(RD + 0x30), A1, A2, A3);
    gcall_ra(0x80028410u, F_SETSYNC, 0x800281B8u, A1, A2, A3);
    gcall_ra(0x8002841Cu, F_CONTROLF, 9, 0, A2, A3);
    {
        const u32 cb = MEM_R32(0x8005B35Cu);
        V0 = 1;
        MEM_W32(RD + 0x24, 1);
        if (cb != 0) {
            V0 = MEM_R32(RD + 0x14);
            R[3] = cb;
            V0 = gcall_ra(0x8002844Cu, cb, V0 != 0 ? 5 : 2, R[17], A2, A3);
        }
    }
out:
    R[17] = MEM_R32(sp + 0x24);
    R[16] = MEM_R32(sp + 0x20);
}

/* The drive told to stop reading: the callbacks put back, a pause sent,
 * the read idle again. */
static void cd_read_stop(u32 ra_ready, u32 ra_dma, u32 ra_sync, u32 ra_pause) {
    gcall_ra(ra_ready, F_SETREADY, MEM_R32(RD + 0x2C), A1, A2, A3);
    if (CD_DMA) gcall_ra(ra_dma, F_SETDMA, MEM_R32(RD + 0x30), A1, A2, A3);
    gcall_ra(ra_sync, F_SETSYNC, 0x800281B8u, A1, A2, A3);
    gcall_ra(ra_pause, F_CONTROLF, 9, 0, A2, A3);
    MEM_W32(RD + 0x24, 1);
}

/* 80028718: break the read off. Nothing left to read; a stop still
 * going (not idle) is waited for, two seconds at most; then, unless
 * that stop came through, the drive is stopped here and that waited for
 * the same way. A wait that runs out puts the command callback back and
 * calls the read not idle. */
void n_libcd_ReadBreak(void) {
    const u32 dma = CD_DMA;
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    if (dma) gcall_ra(0x80028740u, 0x80026A24u, 0, A1, A2, A3);
    R[16] = RD;
    MEM_W32(RD + 0x14, 0);
    V0 = 1;
    if (MEM_R32(RD + 0x24) != 0) {
        R[17] = gcall_ra(0x800287ACu, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3);
        V0 = 0;
        if (MEM_R32(RD + 0x24) != 0) {
            R[16] = RD + 0x24;
            for (;;) {
                if (!(gcall_ra(0x800287C8u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3) - R[17] < 0x79)) {
                    LOOP_POLL(0x800287D0u);
                    R[16] = RD;
                    gcall_ra(0x80028778u, F_SETSYNC, MEM_R32(RD + 0x28), A1, A2, A3);
                    MEM_W32(RD + 0x24, 0);
                    V0 = 0xFFFFFFFFu;
                    break;
                }
                V0 = MEM_R32(R[16]);
                if (V0 == 0) break;
                LOOP_POLL(0x800287E0u);
            }
        }
    }
    if (V0 != 0) {
        R[17] = RD + 0x2C;
        cd_read_stop(0x80028808u, 0x8002882Cu, 0x80028838u, 0x80028844u);
        V0 = MEM_R32(RD + 0x24);
        if (V0 != 0) {
            R[16] = V0 = gcall_ra(0x80028868u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3);
            if (MEM_R32(RD + 0x24) != 0) {
                R[17] = RD + 0x24;
                for (;;) {
                    V0 = gcall_ra(0x80028884u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3) - R[16];
                    if (!(V0 < 0x79)) {
                        LOOP_POLL(0x8002888Cu);
                        R[16] = RD;
                        gcall_ra(0x80028798u, F_SETSYNC, MEM_R32(RD + 0x28), A1, A2, A3);
                        MEM_W32(RD + 0x24, 0);
                        break;
                    }
                    V0 = MEM_R32(R[17]);
                    if (V0 == 0) break;
                    LOOP_POLL(0x8002889Cu);
                }
            }
        }
    }
    R[17] = MEM_R32(sp + 0x14);
    R[16] = MEM_R32(sp + 0x10);
}

/* 800288B8 (sectors, buffer, mode): CdRead. A read still stopping is
 * waited for (two seconds); the mode decides a sector's size (0x200
 * words of data, or the whole sector: 0x249, with the 0x10 bit 0x246);
 * the callbacks are set aside, a drive that is busy is paused, and the
 * read started. 1 when it started. */
void n_libcd_CdRead(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    MEM_W32(sp + 0x20, s4);
    R[20] = A0;
    MEM_W32(sp + 0x1C, s3);
    R[19] = A1;
    MEM_W32(sp + 0x10, s0);
    R[16] = RD + 0x24;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    R[18] = A2;
    if (MEM_R32(RD + 0x24) != 0) {
        R[17] = gcall_ra(0x800288FCu, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3);
        if (MEM_R32(RD + 0x24) != 0) {
            for (;;) {
                if (!(gcall_ra(0x80028914u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3) - R[17] < 0x79)) {
                    R[16] = RD;
                    gcall_ra(0x80028978u, F_SETSYNC, MEM_R32(RD + 0x28), A1, A2, A3);
                    MEM_W32(RD + 0x24, 0);
                    LOOP_POLL(0x8002897Cu);
                    break;
                }
                if (MEM_R32(R[16]) == 0) break;
                LOOP_POLL(0x8002892Cu);
            }
        }
    }
    MEM_W32(RD + 0xC, R[18]);
    {
        const u32 m = MEM_R32(RD + 0xC) & 0x30;
        MEM_W32(RD + 0x10, m == 0 ? 0x200 : m == 0x20 ? 0x249 : 0x246);
    }
    R[16] = RD;
    MEM_W32(RD + 0xC, MEM_R32(RD + 0xC) | 0x20);
    MEM_W32(RD + 4, R[19]);
    MEM_W32(RD, R[20]);
    MEM_W32(RD + 0x28, gcall_ra(0x800289CCu, F_SETSYNC, 0, A1, A2, A3));
    MEM_W32(RD + 0x2C, gcall_ra(0x800289D8u, F_SETREADY, 0, A1, A2, A3));
    if (CD_DMA) MEM_W32(RD + 0x30, gcall_ra(0x800289F8u, F_SETDMA, 0, A1, A2, A3));
    MEM_W32(RD + 0x1C, gcall_ra(0x80028A04u, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3));
    if (gcall_ra(0x80028A10u, 0x80026438u, A0, A1, A2, A3) & 0xE0)
        gcall_ra(0x80028A28u, 0x80026854u, 9, 0, 0, A3);
    V0 = 0 < (s32)gcall_ra(0x80028A30u, 0x80028530u, 0, A1, A2, A3);
    R[20] = MEM_R32(sp + 0x20);
    R[19] = MEM_R32(sp + 0x1C);
    R[18] = MEM_R32(sp + 0x18);
    R[17] = MEM_R32(sp + 0x14);
    R[16] = MEM_R32(sp + 0x10);
}

/* 80028A54 (don't wait, result): CdReadSync: the sectors left, waiting
 * for none unless told not to. Twenty seconds from the start give -1;
 * an error, or a second without a sector, starts the read again. The
 * drive's result goes to result. With the read idle and nothing left, 1
 * (as the original has it). */
void n_libcd_CdReadSync(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    MEM_W32(sp + 0x1C, s3);
    R[19] = A0;
    MEM_W32(sp + 0x20, s4);
    R[20] = A1;
    MEM_W32(sp + 0x14, s1);
    R[17] = RD + 0x1C;
    MEM_W32(sp + 0x18, s2);
    R[18] = RD + 0x24;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x10, s0);
    for (;;) {
        V0 = gcall_ra(0x80028A8Cu, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3);
        R[16] = 0xFFFFFFFFu;
        if (!((s32)(MEM_R32(RD + 0x1C) + 0x4B0) < (s32)V0)) {
            if ((s32)MEM_R32(RD + 0x14) < 0
                || (s32)(MEM_R32(RD + 0x18) + 0x3C) < (s32)gcall_ra(0x80028ABCu, F_VSYNC, 0xFFFFFFFFu, A1, A2, A3)) {
                gcall_ra(0x80028ADCu, 0x80028530u, 1, A1, A2, A3);
                R[16] = MEM_R32(RD);
            } else {
                R[16] = MEM_R32(RD + 0x14);
            }
        }
        if (R[19] != 0) break;
        if (MEM_R32(R[18]) != 0 && R[16] == 0) { LOOP_POLL(0x80028B04u); continue; }
        if ((s32)R[16] > 0) { LOOP_POLL(0x80028B0Cu); continue; }
        break;
    }
    gcall_ra(0x80028B1Cu, 0x8002659Cu, 1, R[20], A2, A3);
    V0 = R[16];
    if (MEM_R32(R[18]) != 0 && R[16] == 0) V0 = 1;
    R[20] = MEM_R32(sp + 0x20);
    R[19] = MEM_R32(sp + 0x1C);
    R[18] = MEM_R32(sp + 0x18);
    R[17] = MEM_R32(sp + 0x14);
    R[16] = MEM_R32(sp + 0x10);
}

/* 80028D74: what kind of disc is in: 0x10 the lid is open; else sector
 * 16 is read in whole-sector mode (ten tries): 2 a data disc with the
 * "CD001" volume descriptor, 1 without it or an audio disc (status 1
 * with the 0x40 error); else whether the motor runs. */
void n_libcd_DiskType(void) {
    FRAME(0x838);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x830, R[31]);
    MEM_W32(sp + 0x82C, s1);
    MEM_W32(sp + 0x828, s0);
    MEM_W8(sp + 0x820, 0x80);
    gcall_ra(0x80028D9Cu, F_CONTROL, 1, 0, sp + 0x818, A3);
    if (MEM_R8(sp + 0x818) & 0x10) { V0 = 0x10; goto out; }
    gcall_ra(0x80028DBCu, 0x80029E08u, 0x10, sp + 0x10, A2, A3);
    gcall_ra(0x80028DCCu, F_CONTROL, 0xE, sp + 0x820, 0, A3);
    gcall_ra(0x80028DD4u, F_VSYNC, 3, A1, A2, A3);
    gcall_ra(0x80028DE4u, F_CONTROL, 0x1B, sp + 0x10, 0, A3);
    R[16] = 0;
    R[17] = 1;
    u32 got;
    for (;;) {
        got = gcall_ra(0x80028DF8u, 0x8002659Cu, 0, sp + 0x818, A2, A3);
        R[16]++;
        if (got == R[17] || !((s32)R[16] < 10)) break;
        gcall_ra(0x80028E1Cu, F_CONTROL, 0x1B, sp + 0x10, 0, A3);
        LOOP_POLL(0x80028E1Cu);
    }
    if (got == 1) {
        gcall_ra(0x80028E98u, F_CONTROL, 9, 0, 0, A3);
        gcall_ra(0x80028EA4u, 0x800269C0u, sp + 0x18, 0x200, A2, A3);
        V0 = gcall_ra(0x80028EB8u, 0x80039838u, sp + 0x19, 0x80010690u, 5, A3) != 0 ? 1 : 2;
    } else {
        const u32 st = MEM_R8(sp + 0x818);
        if (st & 0x10) V0 = 0x10;
        else if ((st & 1) && (MEM_R8(sp + 0x819) & 0x40)) {
            gcall_ra(0x80028E70u, 0x800398C8u, 0x80010680u, A1, A2, A3);
            V0 = 1;
        } else V0 = (MEM_R8(sp + 0x818) & 2) != 0;
    }
out:
    R[17] = MEM_R32(sp + 0x82C);
    R[16] = MEM_R32(sp + 0x828);
}

/* ---- the light gun's interrupt ---- */

/* 8003DCFC: an interrupt handler for a light gun on the controller port
 * (interrupt 10, the port's light pen line): for each pulse it takes the
 * two root counters (the beam's column, and its line read until two
 * reads agree) into the tables at 0x8006C038 and 0x8006C098 (count
 * 0x8006C0F8, at most 0x8006C104), with the DMA control set aside, then
 * goes back into the interrupted program the way the BIOS does: its
 * registers from the thread block (0x108) and rfe. Nothing in the port
 * raises that interrupt. */
void n_gun_Interrupt(void) {
    const u32 io = 0x1F800000u;
    R[3] = io;
    V0 = MEM_R32(0x8006C0FCu);
    if (V0 != 1) {
        V0 = MEM_R32(io + 0x2030) & 2;
        if (V0 == 0) { LOOP_POLL(0x8003DD20u); return; }
        V0 = 2;
        MEM_W32(io + 0x2030, 2);
    }
    V0 = MEM_R32(io + 0x1070) & 0x400;
    if (V0 == 0) { LOOP_POLL(0x8003DD3Cu); return; }
    MEM_W32(io + 0x1070, 0xFFFFFBFFu);
    V0 = MEM_R32(io + 0x1074) & 0x400;
    if (V0 == 0) { LOOP_POLL(0x8003DD58u); return; }
    MEM_W32(0x8006C108u, MEM_R32(io + 0x10F0));
    MEM_W32(io + 0x10F0, 0);
    for (;;) {
        u32 left = 0x200;
        int pulse = 0;
        for (;;) {
            V0 = MEM_R32(io + 0x1070) & 0x400;
            if (left == 0) break;
            left--;
            if (V0 != 0) { pulse = 1; break; }
            LOOP_POLL(0x8003DD84u);
        }
        if (!pulse) break;
        const u32 at = (u32)((s32)MEM_R32(0x8006C0F8u) * 2);
        MEM_W16(0x8006C038u + at, MEM_R16(io + 0x1100));
        u32 y;
        for (;;) {
            y = (u32)(s32)(s16)MEM_R16(io + 0x1110);
            if (y == (u32)(s32)(s16)MEM_R16(io + 0x1110)) break;
            LOOP_POLL(0x8003DDBCu);
        }
        MEM_W16(0x8006C098u + at, (u16)y);
        MEM_W32(io + 0x2030, 2);
        MEM_W32(io + 0x1070, 0xFFFFFBFFu);
        V0 = MEM_R32(0x8006C0F8u) + 1;
        MEM_W32(0x8006C0F8u, V0);
        if (!((s32)V0 < (s32)MEM_R32(0x8006C104u))) break;
        LOOP_POLL(0x8003DE08u);
    }
    MEM_W32(io + 0x1074, MEM_R32(io + 0x1074) & 0xFFFFFBFFu);
    MEM_W32(io + 0x10F0, MEM_R32(0x8006C108u));
    {
        const u32 regs = MEM_R32(MEM_R32(0x108u)) + 8;
        V0 = MEM_R32(regs + 8);
        R[3] = MEM_R32(regs + 0xC);
        R[31] = MEM_R32(regs + 0x7C);
        R[1] = MEM_R32(regs + 4);
        R[26] = MEM_R32(regs + 0x80);
        rt_rfe();
        rt_call(R[26]);
    }
}

/* ---- the port's own code in the kernel ---- */

/* 800110E0 (rotation): player_Update's walking step, which the port's
 * mods put where the GunCon's frame was (src/mods/kernel): the step
 * along the rotation at the player's speed (8006F7A8), the walk
 * animation's next height (its table at 0x800B4DE4; at its end the cycle
 * starts again, a backstep counted, the footstep 80084B04), the
 * animation's own offset added (80081C80), then the move through the
 * room's collision (8007CB9C: 0 leaves the step to add to the player's
 * position, else the step is the position), and the player's updates. */
void n_player_MoveStep(void) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, s1);
    MEM_W32(sp + 0x34, s0);
    R[16] = A0;
    gcall_ra(0x800110F8u, 0x80077F68u, A0, A1, A2, A3);
    R[17] = 0x800B0000u;
    gcall_ra(0x8001110Cu, 0x8006F7A8u, R[16], sp + 0x24, MEM_R32(0x800B3D48u), A3);
    {
        const u32 i = MEM_R32(0x800B4DE8u);
        const u32 tab = MEM_R32(0x800B4DE4u);
        MEM_W32(0x800B4DE8u, i + 1);
        MEM_W32(0x800A8634u, (u32)((s32)(s16)MEM_R16(tab + (i << 1)) - 0x640));
        if (MEM_R16(tab + ((i + 1) << 1)) == 0xFFFF) {
            MEM_W32(0x800B4DE8u, 0);
            if ((s32)MEM_R32(0x800B3D48u) < 0) {
                const s32 n = (s16)MEM_R16(0x800B4DF8u);
                MEM_W16(0x800B4DF8u, (u16)(n < 3 ? n + 1 : 0x64));
            }
            gcall_ra(0x8001119Cu, 0x80084B04u, A0, A1, A2, A3);
        }
    }
    R[16] = sp + 0x24;
    gcall_ra(0x800111ACu, 0x80081C80u, sp + 0x14, sp + 0x24, A2, A3);
    MEM_W32(sp + 0x24, MEM_R32(sp + 0x24) + MEM_R32(sp + 0x14));
    MEM_W32(sp + 0x28, MEM_R32(sp + 0x28) + MEM_R32(sp + 0x18));
    MEM_W32(sp + 0x2C, MEM_R32(sp + 0x2C) + MEM_R32(sp + 0x1C));
    R[17] = 0x800A85C0u;
    {
        const u32 pl = 0x800A85C0u;
        u32 x, z;
        if (gcall_ra(0x80011200u, 0x8007CB9Cu, pl + 0x18, sp + 0x24, 0, A3) != 0) {
            x = MEM_R32(sp + 0x24);
            z = MEM_R32(sp + 0x2C);
        } else {
            x = MEM_R32(sp + 0x24);
            z = MEM_R32(pl + 0x20) + MEM_R32(sp + 0x2C);
            x = MEM_R32(pl + 0x18) + x;
        }
        MEM_W32(pl + 0x20, z);
        MEM_W32(pl + 0x18, x);
        V0 = z;
        R[3] = x;
    }
    gcall_ra(0x80011244u, 0x800780E4u, A0, A1, A2, A3);
    gcall_ra(0x8001124Cu, 0x80078208u, A0, A1, A2, A3);
    if (MEM_R16(0x800A865Cu) != 0) gcall_ra(0x80011268u, 0x800789F8u, A0, A1, A2, A3);
    R[16] = MEM_R32(sp + 0x34);
    R[17] = MEM_R32(sp + 0x38);
}

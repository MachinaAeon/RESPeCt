/* The SCEA anti-modchip check's own CD-ROM driver (kernel, 0x800170B8-
 * 0x800183D4): it talks to the drive's registers directly, polled from a
 * state machine run every frame while the check is going on.
 *
 *   0x800596E4  pointer to the index/status register (0x1F801800)
 *   0x800596E8  pointer to the response FIFO (0x1F801801)
 *   0x800596EC  pointer to the interrupt enable register (0x1F801802)
 *   0x800596F0  pointer to the interrupt flag register (0x1F801803)
 *   0x800596AC  per command (4 bytes each): +2 response length, +3 how
 *               many interrupt polls to wait
 *   0x800596FC  the response
 *   0x80059708  the polls waited so far
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "poll.h"

void n_modchk_CdPoll(void);
void n_modchk_CdSend(void);

#define MC_IDX   GV(u32, 0x800596E4u)
#define MC_RESP  GV(u32, 0x800596E8u)
#define MC_IEN   GV(u32, 0x800596ECu)
#define MC_IFLG  GV(u32, 0x800596F0u)
#define MC_WAIT  GV(u32, 0x80059708u)

/* 80017A5C (command): poll for the drive's answer to a command. 0 while
 * there is none (or not for long enough); once there is, the response
 * read and the interrupt acknowledged: -1 / -2 for an error interrupt
 * (-2 if the status says the shell is open), else 1 (-2 if the shell is
 * open, unless the command is 10). */
void n_modchk_CdPoll(void) {
    u32 cmd = A0;
    u32 need = GV(u8, 0x800596AFu + cmd * 4);
    MEM_W8(MC_IDX, 1);
    u32 x = MEM_R8(MC_IFLG), y = MEM_R8(MC_IFLG);
    u32 intr = x & 7;
    if (intr != (y & 7) || intr == 0) { V0 = 0; return; }
    MC_WAIT += intr;
    MEM_W8(MC_IDX, 1);
    MEM_W8(MC_IFLG, 7);
    for (u32 k = 0;;) {                         /* a delay, writing address 0 */
        GV(u32, 0) = k;
        k++;
        if (!((s32)k < 4)) break;
        LOOP_POLL(0x80017AECu);
    }
    if ((s32)MC_WAIT < (s32)need) { V0 = 0; return; }
    MC_WAIT = 0;
    if (intr == 5) {
        GV(u8, 0x800596FCu) = (u8)MEM_R8(MC_RESP);
        GV(u8, 0x800596FDu) = (u8)MEM_R8(MC_RESP);
        MEM_W8(MC_IDX, 1);
        MEM_W8(MC_IEN, 0x1F);
        V0 = (GV(u8, 0x800596FCu) & 0x10) ? 0xFFFFFFFEu : 0xFFFFFFFFu;
        return;
    }
    if (GV(u8, 0x800596AEu + cmd * 4) != 0) {
        for (u32 k = 0;;) {
            GV(u8, 0x800596FCu + k) = (u8)MEM_R8(MC_RESP);
            k++;
            if (!((s32)k < (s32)GV(u8, 0x800596AEu + cmd * 4))) break;
            LOOP_POLL(0x80017BD0u);
        }
    }
    MEM_W8(MC_IDX, 1);
    MEM_W8(MC_IEN, 0x1F);
    if (cmd == 10) { V0 = 1; return; }
    V0 = (GV(u8, 0x800596FCu) & 0x10) ? 0xFFFFFFFEu : 1;
}

/* 80017C30 (command): send a CD command: the interrupts acknowledged
 * (index 1, flags 7), the parameter FIFO cleared (0x18), the command's
 * parameters (0x800596AD + cmd * 4 of them, from 0x800596F4) written and
 * the command byte (0x800596AC + cmd * 4) issued. The short waits store
 * to address 0, as the original does. */
void n_modchk_CdSend(void) {
    const u32 cmd = A0;
    MEM_W8(GV(u32, 0x800596E4u), 1);
    MEM_W8(GV(u32, 0x800596F0u), 7);
    for (u32 i = 0;;) {
        MEM_W32(0, i);
        i++;
        if (!((s32)i < 4)) break;
        LOOP_POLL(0x80017C64u);
    }
    MEM_W8(GV(u32, 0x800596E4u), 1);
    MEM_W8(GV(u32, 0x800596ECu), 0x18);
    MEM_W8(GV(u32, 0x800596E4u), 0);
    const u32 np = 0x800596ADu + (cmd << 2);
    if (MEM_R8(np)) {
        for (s32 i = 0;;) {
            MEM_W8(GV(u32, 0x800596ECu), MEM_R8(0x800596F4u + (u32)i));
            i++;
            if (!(i < (s32)MEM_R8(np))) break;
            LOOP_POLL(0x80017CE4u);
        }
    }
    MEM_W8(GV(u32, 0x800596E4u), 0);
    const u32 c = MEM_R8(0x800596ACu + (cmd << 2));
    MEM_W8(GV(u32, 0x800596E8u), (u8)c);
    V0 = c;
}

/* ---- the check's state machine ---- */

#include "kernel.h"

#define MC_STATE GV(u32, 0x80059704u)
#define MC_ARG(i) GV(u8, 0x800596F4u + (i))
#define MC_TIMER GV(u32, 0x800645A8u)

/* 80017124 (once): step the check's state machine (state in 0x80059704,
 * 20 states: send a command to the drive, then poll for its answer and
 * move on). Returns the state just handled (-1 after an error, which
 * goes to state 17, or when the drive needs to be reset, state 1); with
 * once 0 it steps until that is 0. Every call is made with $s0 as the
 * last result and $s1 the argument, as the original has them. */
void n_modchk_Step(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x14, R[17]);
    MEM_W32(sp + 0x10, R[16]);
    MEM_W32(sp + 0x18, R[31]);
    const u32 s0v = R[16], s1v = R[17];
    R[17] = A0;
    R[16] = 0;
#define SEND(ra, c) JAL((ra), 0x80017C30u, (c), R[5], R[6], R[7])
#define POLL(ra, c) (R[16] = JAL((ra), 0x80017A5Cu, (c), R[5], R[6], R[7]))
#define VSYNC(ra) JAL((ra), 0x800255F8u, 0xFFFFFFFFu, R[5], R[6], R[7])
/* the common answer handling: -1 drive reset (state 1, result -1), -2
 * error (CMD 0, state 17, result -1), else result k; on 1, ok */
#define ANSWER(k) do { \
        if ((s32)R[16] == -1) { MC_STATE = 1; goto next; } \
        if ((s32)R[16] < 0) { \
            const u32 r_ = R[16]; R[16] = (k); \
            if ((s32)r_ == -2) goto fail; \
            goto next; } \
        ok = R[16] == 1; R[16] = (k); \
    } while (0)
    for (;;) {
        const u32 st = MC_STATE;
        int ok;
        if (st >= 0x14) goto next;
        LOOP_POLL(0x80017164u);
        switch (st) {
        case 0:
            R[16] = 0;
            break;
        case 1:
            SEND(0x80017174u, 1);
            MC_STATE = 2;
            R[16] = 1;
            break;
        case 2:
            POLL(0x80017190u, 1);
            if ((s32)R[16] == -1) { SEND(0x8001721Cu, 1); R[16] = 2; break; }
            if ((s32)R[16] < 0) {
                const u32 r = R[16];
                R[16] = 2;
                if ((s32)r == -2) { SEND(0x800171D8u, 0); MC_STATE = 0x11; }
                break;
            }
            ok = R[16] == 1;
            R[16] = 2;
            if (ok) {
                GV(u32, 0x800645ACu) = GV(u8, 0x800596FEu);
                SEND(0x80017204u, 6);
                MC_STATE = 3;
            }
            break;
        case 3:
            POLL(0x8001722Cu, 6);
            ANSWER(3);
            if (ok) {
                MC_ARG(0) = (u8)(((s32)GV(u32, 0x800645ACu) < 2 ? 0 : 1) << 1);
                SEND(0x8001728Cu, 2);
                MC_STATE = 4;
            }
            break;
        case 4: {
            POLL(0x800172A8u, 2);
            ANSWER(7);
            if (!ok) break;
            /* the disc's length (BCD minutes:seconds in the answer) halved,
             * back to BCD into 0x800645B0 / B1; the seconds' low digit is
             * taken from the minutes' BCD, as the original has it */
            const u32 b0 = GV(u8, 0x800596FDu), b1 = GV(u8, 0x800596FEu);
            const s32 m = (s32)((b0 >> 4) * 10 + (b0 & 15));
            const s32 s = (s32)((b1 >> 4) * 10 + (b1 & 15));
            const s32 t = m * 60 + s;
            const s32 h = t >> 1;
            const s32 hi = (s32)(((s64)h * (s32)0x88888889u) >> 32);
            const s32 q = ((hi + h) >> 5) - (t >> 31);
            const u8 q8 = (u8)q;
            const u8 r8 = (u8)(h - q * 60);
            const u8 qb = (u8)(((q8 / 10) << 4) | (q8 % 10));
            GV(u8, 0x800645B0u) = qb;
            GV(u8, 0x800645B1u) = (u8)(((r8 / 10) << 4) | (qb % 10));
            SEND(0x80017408u, 0xC);
            MC_STATE = 5;
            break;
        }
        case 5:
            POLL(0x80017418u, 0xC);
            if ((s32)R[16] == -1) {
                if (!(GV(u8, 0x800596FCu) & 1)) { MC_STATE = 1; break; }
                if (!(GV(u8, 0x800596FDu) & 0x40)) break;
                R[16] = 5;
                MC_ARG(2) = 0;
                MC_ARG(0) = GV(u8, 0x800645B0u);
                MC_ARG(1) = GV(u8, 0x800645B1u);
                SEND(0x800174B4u, 3);
                MC_STATE = 7;
                break;
            }
            ANSWER(5);
            if (ok) { SEND(0x800174CCu, 0xD); MC_STATE = 6; }
            break;
        case 6:
            POLL(0x800174E8u, 0xD);
            if ((s32)R[16] == -1) { JAL(0x80017530u, 0x80017D20u, 0xD, R[5], R[6], R[7]); break; }
            ANSWER(6);
            if (ok) {
                MC_ARG(2) = 0;
                MC_ARG(0) = GV(u8, 0x800645B0u);
                MC_ARG(1) = GV(u8, 0x800645B1u);
                SEND(0x80017564u, 3);
                MC_STATE = 7;
            }
            break;
        case 7:
            POLL(0x80017580u, 3);
            if ((s32)R[16] == -1) { MC_STATE = 1; break; }
            if ((s32)R[16] < 0) {
                LOOP_POLL(0x80017590u);
                const u32 r = R[16];
                R[16] = 7;
                if ((s32)r == -2) goto fail;
                break;
            }
            if (R[16] == 1) {
                MC_ARG(0) = 1;
                SEND(0x800175B8u, 5);
                MC_STATE = 8;
            }
            R[16] = 7;
            break;
        case 8:
            POLL(0x800175D4u, 5);
            ANSWER(8);
            if (ok) { MC_TIMER = VSYNC(0x80017614u); MC_STATE = 9; }
            break;
        case 9: {
            const u32 t = VSYNC(0x80017638u);
            const int due = (s32)(MC_TIMER + 3) < (s32)t;
            R[16] = 9;
            if (due) { SEND(0x8001765Cu, 4); MC_STATE = 10; }
            break;
        }
        case 10:
            POLL(0x80017678u, 4);
            ANSWER(10);
            if (ok) { SEND(0x800176B8u, 7); MC_STATE = 11; }
            break;
        case 11:
            POLL(0x800176D4u, 7);
            ANSWER(11);
            if (ok) { SEND(0x80017714u, 8); MC_STATE = 12; }
            break;
        case 12:
            POLL(0x80017730u, 8);
            ANSWER(12);
            if (ok) { MC_ARG(0) = 4; SEND(0x8001777Cu, 9); MC_STATE = 13; }
            break;
        case 13:
            POLL(0x80017798u, 9);
            ANSWER(13);
            if (ok) { MC_TIMER = VSYNC(0x800177D8u); MC_STATE = 14; }
            break;
        case 14: {
            const u32 t = VSYNC(0x800177FCu);
            if ((s32)(MC_TIMER + 200) < (s32)t) {
                MC_ARG(0) = 5;
                SEND(0x80017828u, 0xA);
                MC_STATE = 15;
            }
            R[16] = 14;
            break;
        }
        case 15:
            POLL(0x80017844u, 0xA);
            ANSWER(15);
            if (ok) {
                if (GV(u8, 0x800596FDu) != 0) { SEND(0x80017898u, 0); MC_STATE = 0x10; }
                else { MC_TIMER = VSYNC(0x800178A8u); MC_STATE = 0x13; }
            }
            break;
        case 16:
            POLL(0x800178CCu, 0);
            ANSWER(16);
            if (ok) JAL(0x8001790Cu, 0x80017D20u, 0, R[5], R[6], R[7]);
            break;
        case 17:
            POLL(0x8001791Cu, 0);
            if ((s32)R[16] == -1) { MC_STATE = 1; break; }
            if ((s32)R[16] < 0) {
                const u32 r = R[16];
                R[16] = 16;
                if ((s32)r == -2) SEND(0x8001796Cu, 0);
                break;
            }
            if (R[16] == 1) MC_STATE = 1;
            R[16] = 16;
            break;
        case 18:
            POLL(0x8001797Cu, 0xB);
            ANSWER(18);
            if (ok) MC_STATE = 0;
            break;
        case 19: {
            const u32 t = VSYNC(0x800179FCu);
            const int due = (s32)(MC_TIMER + 10) < (s32)t;
            R[16] = 0x13;
            if (due) { SEND(0x80017A20u, 0xB); MC_STATE = 0x12; }
            break;
        }
        }
        goto next;
    fail:
        SEND(0x800179C4u, 0);
        MC_STATE = 0x11;
        R[16] = 0xFFFFFFFFu;
    next:
        if (R[17] != 0 || R[16] == 0) break;
        LOOP_POLL(0x80017A40u);
    }
#undef SEND
#undef POLL
#undef VSYNC
#undef ANSWER
    V0 = R[16];
    R[16] = s0v;
    R[17] = s1v;
}

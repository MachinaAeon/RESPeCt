/* The rest of the TITLE overlay: the functions the playthroughs reach
 * least or not at all (the confirm prompts, the memory card screens'
 * rarer steps, the option pages). Those the eq scenarios reach are
 * checked with tools/eq; the others each on their own against the
 * translation on a save with the title module loaded (function tests).
 * See title.h for the overlay's layout.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "title.h"
#include "libgs.h"
#include "poll.h"

#define TR_HI          0x80080000u            /* what the overlay's lui leaves */
#define TR_PRESSED     0x8006EC1Cu            /* (buttons, the ones before, mask) */
#define TR_SOUND       0x8006CC78u            /* (0, sound, 0x7F, 0x7F) */
#define TR_TEXT_SET    0x8007154Cu
#define TR_TEXT_CURSOR 0x80071604u
#define TR_CUR         ((u32)(s32)(s16)MEM_R16(0x800805CCu))
#define TR_OLD         ((u32)(s32)(s16)MEM_R16(0x80080E48u))
/* button b down on port 2 now / the frame before */
#define TR_P(ra, b) ((gcall_ra((ra), TR_PRESSED, TR_CUR, MEM_R32(0x80080608u), (b), R[7]) << 16) != 0)
#define TR_Q(ra, b) ((gcall_ra((ra), TR_PRESSED, TR_OLD, MEM_R32(0x800805C0u), (b), R[7]) << 16) != 0)

/* The yes/no prompts' frame after the first: left/right moves the
 * cursor (the variable at cur; sound 1); the confirm button on "yes"
 * goes to step `yes` of the screen (0x80082474, sound 2), on "no" or
 * cancel to step `no` (sound 3), and the prompt's own step
 * (0x80080ED8) goes back to 0; 0x800823F0 says the directions are held.
 * b: the address the copies' return addresses count from. */
static void tr_prompt(u32 b, u32 cur, u32 a2, u32 yes, u32 no) {
    R[17] = TR_HI; R[16] = TR_HI;
    u32 to;
    if (TR_P(b + 0x78, 0x7FF) && !TR_Q(b + 0x98, 0x7FF)) { to = no; goto leave; }
    if (TR_P(b + 0xB4, 0x800) && !TR_Q(b + 0xD4, 0x800)) goto move;
    if (TR_P(b + 0xF0, 0x40) && !TR_Q(b + 0x110, 0x40)) goto move;
    if (!TR_P(b + 0x16C, 0x20) || TR_Q(b + 0x18C, 0x20)) goto held;
    if (MEM_R32(cur) != 0) { to = no; goto leave; }
    gcall_ra(b + 0x1BC, TR_SOUND, 0, 2, 0x7F, 0x7F);
    to = yes;
    goto set;
move:
    gcall_ra(b + 0x130, TR_SOUND, 0, 1, 0x7F, 0x7F);
    {
        const u32 at = MEM_R32(cur) ^ 1;
        MEM_W32(cur, at);
        gcall_ra(b + 0x14C, TR_TEXT_CURSOR, at, 0, a2, R[7]);
    }
    goto held;
leave:
    gcall_ra(b + 0x1D8, TR_SOUND, 0, 3, 0x7F, 0x7F);
set:
    MEM_W32(0x80082474u, to);
    MEM_W32(0x80080ED8u, 0);
held:
    R[17] = TR_HI; R[16] = TR_HI;
    if (!(TR_P(b + 0x204, 0x800) && TR_P(b + 0x220, 0x40))) MEM_W32(0x800823F0u, 0);
    V0 = TR_HI;
}

/* 80071C44: a yes/no prompt (step 0x80080ED8). First the question (text
 * 0x8007F6D0 at 0x30,0x94) with the cursor on "no" (0x800823CC = 1);
 * then yes goes to the screen's step 0xB and no to 2. */
void n_title_YesNo(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x14, s1); R[17] = TR_HI;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    if (MEM_R32(0x80080ED8u) == 0) {
        V0 = TR_HI;
        gcall_ra(0x80071C78u, TR_TEXT_SET, MEM_R32(0x8007F6D0u), 0, 0x30, 0x94);
        R[16] = 1;
        MEM_W32(0x800823CCu, 1);
        V0 = TR_HI;
        gcall_ra(0x80071C94u, TR_TEXT_CURSOR, 1, 0, 0, R[7]);
        V0 = MEM_R32(0x80080ED8u);
        MEM_W32(0x800823F0u, 1);
        V0 += 1;
        MEM_W32(0x80080ED8u, V0);
    } else {
        tr_prompt(0x80071C4Cu, 0x800823CCu, 0, 0xB, 2);
    }
    R[16] = s0; R[17] = s1;
}

/* 800734A0: the load screen's yes/no prompt: first its text
 * (load_BuildText with 0x800823F4 = 7) with the cursor on "yes"
 * (0x800823D4 = 0); then yes goes to the screen's step 9 and no to 7. */
void n_title_LoadYesNo(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x10, s0); R[16] = TR_HI;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    if (MEM_R32(0x80080ED8u) == 0) {
        V0 = 7;
        MEM_W32(0x800823F4u, 7);
        gcall_ra(0x800734CCu, 0x80072CF8u, A0, A1, A2, A3);
        V0 = TR_HI;
        MEM_W32(0x800823D4u, 0);
        gcall_ra(0x800734E4u, TR_TEXT_CURSOR, 0, 0, 1, R[7]);
        V0 = MEM_R32(0x80080ED8u);
        MEM_W32(0x800823F0u, 1);
        V0 += 1;
        MEM_W32(0x80080ED8u, V0);
    } else {
        tr_prompt(0x800734A0u, 0x800823D4u, 1, 9, 7);
    }
    R[16] = s0; R[17] = s1;
}

/* 80073FD8: start the load screen: its step (0x80082478) and 0x800824B0
 * to 0, 0x800824C8 to -1, 0x8007A718 with 1, a 2x4 block of the frame
 * buffer at 0x17E,0x1E3 cleared to black, and seven words of the
 * screen's defaults (0x80080610..) copied to its state (0x800824D0..) */
void n_title_LoadStart(void) {
    FRAME(0x20);
    MEM_W32(0x80082478u, 0);
    MEM_W32(0x800824B0u, 0);
    V0 = 0xFFFFFFFFu;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(0x800824C8u, 0xFFFFFFFFu);
    gcall_ra(0x80074004u, 0x8007A718u, 1, A1, A2, A3);
    MEM_W16(sp + 0x10, 0x17E);
    MEM_W16(sp + 0x12, 0x1E3);
    MEM_W16(sp + 0x14, 2);
    V0 = 4;
    MEM_W16(sp + 0x16, 4);
    gcall_ra(0x80074038u, 0x800354F8u, sp + 0x10, 0, 0, 0);
    MEM_W32(0x800824D0u, MEM_R32(0x80080610u));
    MEM_W32(0x800824DCu, MEM_R32(0x80080618u));
    MEM_W32(0x800824D4u, MEM_R32(0x80080624u));
    MEM_W32(0x800824D8u, MEM_R32(0x80080628u));
    MEM_W32(0x800824E0u, MEM_R32(0x80080614u));
    MEM_W32(0x800824E4u, MEM_R32(0x8008062Cu));
    MEM_W32(0x800824E8u, MEM_R32(0x8008061Cu));
    V0 = TR_HI;
}

/* 8007398C (port, n): read save file n from the memory card in a port:
 * the name is the port's device (the strings at 0x80080520), the two
 * name parts at 0x8006C1A0 and 0x8006C1B0 and n as two digits. Up to 5
 * times: open (5 tries), seek to 0x200 (5 tries), read 0x1E00 bytes to
 * 0x80082628, and check its two sums (the byte after the first 0x7F
 * bytes, and after the next 0x1D7F). A good file is copied out to the
 * game's settings and progress (0x80062D3C.., 0x80063498.., the vibration
 * setting applied, 61 bytes to 0x80063770, 0x94 bytes to 0x800634B0 and
 * 546 to 0x80063548). 0 when loaded, 1 when not. */
void n_title_ReadSave(void) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    const u32 n = A1, buf = 0x80082628u;
    MEM_W32(sp + 0x28, s0); R[16] = n;
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, s4);
    MEM_W32(sp + 0x34, s3);
    MEM_W32(sp + 0x30, s2);
    MEM_W32(sp + 0x2C, s1);
    gcall_ra(0x800739C8u, 0x80039848u, sp + 0x10, MEM_R32(0x80080520u + (A0 << 2)), A2, A3);
    gcall_ra(0x800739D8u, 0x80039828u, sp + 0x10, 0x8006C1A0u, R[6], R[7]);
    gcall_ra(0x800739E8u, 0x80039828u, sp + 0x10, 0x8006C1B0u, R[6], R[7]);
    R[17] = 0; R[19] = 0xFFFFFFFFu; R[20] = buf;
    MEM_W8(sp + 0x24, 0);
    const u32 tens = (u32)((s32)(((long long)(s32)n * 0x66666667ll) >> 32) >> 2) - (u32)((s32)n >> 31);
    MEM_W8(sp + 0x22, tens + 0x30);
    MEM_W8(sp + 0x23, n - tens * 10 + 0x30);
    u32 fd = 0;
    for (;;) {
        u32 i;
        for (i = 0;;) {
            R[16] = i;
            fd = gcall_ra(0x80073A48u, 0x80039A38u, sp + 0x10, 1, R[6], R[7]);
            R[18] = fd;
            if (fd != 0xFFFFFFFFu) break;
            i++;
            R[16] = i;
            if (!((s32)i < 5)) break;
            LOOP_POLL(0x80073A5Cu);
        }
        if (i == 5) { R[16] = 0; goto fail; }
        for (i = 0;;) {
            R[16] = i;
            if (gcall_ra(0x80073A80u, 0x80039A48u, fd, 0x200, 0, R[7]) != 0xFFFFFFFFu) break;
            i++;
            R[16] = i;
            if (!((s32)i < 5)) break;
            LOOP_POLL(0x80073A90u);
        }
        if (i != 5 && gcall_ra(0x80073AB0u, 0x80039A58u, fd, buf, 0x1E00, R[7]) == 0x1E00) {
            u32 p = buf, sum = 0;
            for (s32 k = 0x7E;;) {
                sum += MEM_R8(p); p++; k--;
                R[16] = (u32)k;
                if (k < 0) break;
                LOOP_POLL(0x80073AD0u);
            }
            if ((sum & 0xFF) == MEM_R8(p)) {
                p++; sum = 0;
                for (s32 k = 0x1D7E;;) {
                    sum += MEM_R8(p); p++; k--;
                    R[16] = (u32)k;
                    if (k < 0) break;
                    LOOP_POLL(0x80073AFCu);
                }
                if ((sum & 0xFF) == MEM_R8(p)) break;
            }
        }
        gcall_ra(0x80073B1Cu, 0x80039A78u, fd, R[5], R[6], R[7]);
        R[17] += 1;
        R[16] = 0;
        if (!((s32)R[17] < 5)) goto fail;
        LOOP_POLL(0x80073B24u);
    }
    gcall_ra(0x80073B3Cu, 0x80039A78u, fd, R[5], R[6], R[7]);
    R[16] = buf + 0x30;
    MEM_W8(0x80062D3Cu, MEM_R8(buf + 2));
    MEM_W32(0x80062DF8u, MEM_R8(buf + 3));
    MEM_W32(0x80063498u, MEM_R32(buf + 4));
    {
        const u32 a = MEM_R32(buf + 8), b = MEM_R32(buf + 0xC), c = MEM_R32(buf + 0x10), d = MEM_R32(buf + 0x14);
        MEM_W32(0x8006349Cu, a); MEM_W32(0x800634A0u, b); MEM_W32(0x800634A4u, c); MEM_W32(0x800634A8u, d);
        R[5] = b; R[6] = c; R[7] = d;
    }
    MEM_W32(0x80062E18u, MEM_R32(buf + 0x18));
    MEM_W32(0x80062DD4u, MEM_R32(buf + 0x1C));
    MEM_W32(0x80062DACu, MEM_R32(buf + 0x20));
    MEM_W32(0x80062E20u, MEM_R32(buf + 0x24));
    MEM_W32(0x80062DB4u, MEM_R32(buf + 0x28));
    const u32 vib = MEM_R32(buf + 0x2C);
    MEM_W32(0x80062DA4u, vib);
    if (vib) gcall_ra(0x80073BE4u, 0x8001367Cu, 0, R[5], R[6], R[7]);
    else gcall_ra(0x80073BF4u, 0x80013698u, 0, R[5], R[6], R[7]);
    for (u32 k = 0;;) {
        MEM_W8(0x80063770u + k, MEM_R8(buf + 0x30 + k));
        k++;
        R[17] = k;
        if (!((s32)k < 61)) break;
        LOOP_POLL(0x80073C18u);
    }
    MEM_W8(0x80062E30u, MEM_R8(buf + 0x6D));
    MEM_W8(0x80062DE4u, MEM_R8(buf + 0x6E));
    for (u32 k = 0;;) {
        const u32 a = MEM_R32(0x800826A8u + k), b = MEM_R32(0x800826A8u + k + 4), c = MEM_R32(0x800826A8u + k + 8), d = MEM_R32(0x800826A8u + k + 0xC);
        MEM_W32(0x800634B0u + k, a); MEM_W32(0x800634B0u + k + 4, b); MEM_W32(0x800634B0u + k + 8, c); MEM_W32(0x800634B0u + k + 0xC, d);
        k += 0x10;
        if (k == 0x90) break;
        LOOP_POLL(0x80073C74u);
    }
    MEM_W32(0x800634B0u + 0x90, MEM_R32(0x800826A8u + 0x90));
    for (u32 k = 0;;) {
        MEM_W8(0x80063548u + k, MEM_R8(0x800826A8u + 0x94 + k));
        k++;
        R[17] = k;
        if (!((s32)k < 546)) break;
        LOOP_POLL(0x80073CACu);
    }
    V0 = 0;
    goto out;
fail:
    V0 = 1;
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

/* 8006CC18: the title's main function with 1; returns 0 (nothing calls
 * it) */
void n_title_Main1(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ss(0x8006CC28u, 0x8006C244u, 1, A1, A2, A3);
    V0 = 0;
}

/* 8006CEB0 (to): load file 0x70 of the archive named at 0x8006C130 to
 * `to` (kernel_LoadFile) and upload it as a TIM */
void n_title_LoadTim(void) {
    FRAME(0x20);
    const u32 s0 = R[16], to = A0;
    MEM_W32(sp + 0x18, s0); R[16] = to;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x10, to);
    gcall_ss(0x8006CEE4u, 0x800115C0u, 0x8006C130u, 0x80058530u, 0x8007EF90u, 0x70);
    gcall_ss(0x8006CEF0u, 0x8006F56Cu, to, 0, R[6], R[7]);
    R[16] = s0;
}

/* 8006CD74 (-, pos, table, i, to): read entry i of a file table (sector
 * offsets, 4 bytes each) from the disc position `pos` to `to`, waiting
 * for the read queue (0x80014B14) a frame at a time; the size in words */
void n_title_ReadEntry(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    const u32 e = (A3 << 2) + A2;
    MEM_W32(sp + 0x10, s0); R[16] = e;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    const u32 to = MEM_R32(sp + 0x30);
    R[17] = to;
    const u32 words = (u32)((s32)((MEM_R32(e + 4) - MEM_R32(e)) << 11) >> 2);
    R[18] = words;
    V0 = gcall_ss(0x8006CDB0u, 0x80029F0Cu, A1, A1, A2, A3);
    V0 = gcall_ss(0x8006CDC4u, 0x80029E08u, V0 + MEM_R32(e), 0x80062F44u, R[6], R[7]);
    gcall_ss(0x8006CDDCu, 0x80015D44u, to, MEM_R32(e + 4) - MEM_R32(e), V0, R[7]);
    for (;;) {
        if (!gcall_ss(0x8006CDE4u, 0x80014B14u, 0x40, R[5], R[6], R[7])) break;
        gcall_ss(0x8006CDF4u, 0x800255F8u, 0, R[5], R[6], R[7]);
        LOOP_POLL(0x8006CDF4u);
    }
    gcall_ss(0x8006CE04u, 0x80015AE8u, 0, R[5], R[6], R[7]);
    V0 = words;
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 8007E62C: wait for one of the four memory card events (0x80082510..:
 * TestEvent): its number, 0..3 */
void n_title_CardEvent(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x14, s1); R[17] = TR_HI;
    MEM_W32(sp + 0x10, s0); R[16] = 1;
    MEM_W32(sp + 0x18, R[31]);
    for (;;) {
        V0 = 0;
        if (gcall_ss(0x8007E650u, 0x80039978u, MEM_R32(0x80082510u), R[5], R[6], R[7]) == 1) { V0 = 0; break; }
        if (gcall_ss(0x8007E66Cu, 0x80039978u, MEM_R32(0x80082514u), R[5], R[6], R[7]) == 1) { V0 = 1; break; }
        if (gcall_ss(0x8007E688u, 0x80039978u, MEM_R32(0x80082518u), R[5], R[6], R[7]) == 1) { V0 = 2; break; }
        if (gcall_ss(0x8007E69Cu, 0x80039978u, MEM_R32(0x8008251Cu), R[5], R[6], R[7]) == 1) { V0 = 3; break; }
        LOOP_POLL(0x8007E69Cu);
    }
    R[16] = s0; R[17] = s1;
}

/* 8007A718 (n): the load screen's picture set n (0x800824C8 is the one
 * loaded): file n + 0x24 of the archive named at 0x8006C1B4 to
 * 0x800F8000, and each of its TIMs (count, then offsets) uploaded */
void n_title_LoadPictures(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], n = A0;
    V0 = MEM_R32(0x800824C8u);
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x24, s3);
    MEM_W32(sp + 0x20, s2);
    MEM_W32(sp + 0x1C, s1);
    MEM_W32(sp + 0x18, s0);
    if (n != V0) {
        V0 = 0x800F8000u;
        MEM_W32(0x800824C8u, n);
        MEM_W32(sp + 0x10, 0x800F8000u);
        gcall_ss(0x8007A770u, 0x800115C0u, 0x8006C1B4u, 0x8005854Cu, 0x8007FDCCu, n + 0x24);
        R[19] = 0x800F8000u;
        const s32 count = (s32)MEM_R32(0x800F8000u);
        R[18] = (u32)count; R[16] = 0;
        if (count > 0) {
            R[17] = 0x800F8000u;
            for (;;) {
                const u32 off = MEM_R32(R[17] + 4);
                R[17] += 4; R[16] += 1;
                gcall_ss(0x8007A7A8u, 0x8006F56Cu, 0x800F8000u + off, 0, R[6], R[7]);
                V0 = (s32)R[16] < count;
                if (!V0) break;
                LOOP_POLL(0x8007A7ACu);
            }
        }
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 8007AA00: back from the load screen to the title: its images
 * (title_LoadImages 1, 3), screen 9 (0x800805D4) at step 3, no picture
 * (0x800824A4 = -1), bit 0 of 0x80080ED4 off, and the load screen's
 * state (0x800824D0..) copied back to the defaults (0x80080610..) */
void n_title_LoadLeave(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ss(0x8007AA14u, 0x8006F2CCu, 1, 3, A2, A3);
    MEM_W32(0x800805D4u, 9);
    MEM_W32(0x80080ED8u, 3);
    MEM_W32(0x800824A4u, 0xFFFFFFFFu);
    MEM_W32(0x80080610u, MEM_R32(0x800824D0u));
    MEM_W32(0x80080ED4u, MEM_R32(0x80080ED4u) & 0xFFFFFFFEu);
    MEM_W32(0x80080624u, MEM_R32(0x800824D4u));
    MEM_W32(0x80080628u, MEM_R32(0x800824D8u));
    MEM_W32(0x80080614u, MEM_R32(0x800824E0u));
    MEM_W32(0x8008062Cu, MEM_R32(0x800824E4u));
    MEM_W32(0x8008061Cu, MEM_R32(0x800824E8u));
    V0 = TR_HI;
}

/* 800738A0: the fade between two title screens (level 0x80080634, 8 a
 * frame). Step 0 (0x80080ED8) fades out; at black the images change
 * (title_LoadImages 1, 2), 0x80080EDC is 0x200, bits 0 and 1 of
 * 0x80080ED4 go off, the text is cleared and, with a light gun pad, the
 * line at 0x8007F2F4 set; 0x800823C0 = 1. Step 1 fades in to 0x80, then
 * screen 0xA (0x800805D4) with 0x80080EF0 clear. */
void n_title_FadeToLoad(void) {
    const u32 step = MEM_R32(0x80080ED8u);
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    if (step == 0) {
        V0 = MEM_R32(0x80080634u) - 8;
        MEM_W32(0x80080634u, V0);
        if ((s32)V0 <= 0) {
            R[16] = 1;
            MEM_W32(0x80080634u, 0);
            MEM_W32(0x80080ED8u, 1);
            gcall_ss(0x800738E8u, 0x8006F2CCu, 1, 2, TR_HI, A3);
            MEM_W32(0x80080EDCu, 0x200);
            V0 = MEM_R32(0x80080ED4u) & 0xFFFFFFFCu;
            MEM_W32(0x80080ED4u, V0);
            gcall_ra(0x8007390Cu, 0x80071528u, TR_HI, R[5], R[6], R[7]);
            if (MEM_R32(0x80062E38u) == 0x200000) gcall_ra(0x80073938u, TR_TEXT_SET, 0x8007F2F4u, 0, 0x10, 0x94);
            V0 = TR_HI;
            MEM_W32(0x800823C0u, 1);
        }
    } else {
        const u32 level = MEM_R32(0x80080634u) + 8;
        MEM_W32(0x80080634u, level);
        V0 = 0x80;
        if (!((s32)level < 128)) {
            MEM_W32(0x80080634u, 0x80);
            MEM_W32(0x800805D4u, 0xA);
            V0 = TR_HI;
            MEM_W32(0x80080EF0u, 0);
        }
    }
    R[16] = s0;
}

/* 8007C430: a message on the save screen (step 0x80082538): first its
 * text (0x8008257C at 0x30,0xA8); then the confirm button or cancel goes
 * to the screen's step 5 (0x80082534); and while the message is the one
 * at 0x80080030, a card missing from either slot (card_Present 0, 0x10)
 * goes to step 1. */
void n_title_SaveMessage(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0); R[16] = TR_HI;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R32(0x80082538u) == 0) {
        V0 = TR_HI;
        gcall_ra(0x8007C464u, TR_TEXT_SET, MEM_R32(0x8008257Cu), 0, 0x30, 0xA8);
        V0 = MEM_R32(0x80082538u) + 1;
        MEM_W32(0x80082538u, V0);
    } else {
#define SP_(ra, b) ((gcall_ra((ra), 0x8007D590u, TR_CUR, (b), R[6], R[7]) << 16) != 0)
#define SQ_(ra, b) ((gcall_ra((ra), 0x8007D590u, TR_OLD, (b), R[6], R[7]) << 16) != 0)
        if ((SP_(0x8007C488u, 0x20) && !SQ_(0x8007C4A0u, 0x20)) || (SP_(0x8007C4B8u, 0x7FF) && !SQ_(0x8007C4D0u, 0x7FF))) {
            MEM_W32(0x80082534u, 5);
            V0 = TR_HI;
            MEM_W32(0x80082538u, 0);
        } else {
            V0 = 0x80080030u;
            if (MEM_R32(0x8008257Cu) == 0x80080030u) {
                V0 = gcall_ra(0x8007C514u, 0x8007E594u, 0, R[5], R[6], R[7]);
                if (V0) V0 = gcall_ra(0x8007C524u, 0x8007E594u, 0x10, R[5], R[6], R[7]);
                if (!V0) { V0 = 1; MEM_W32(0x80082534u, 1); }
            }
        }
#undef SP_
#undef SQ_
    }
    R[16] = s0;
}

/* 8007E9F8 (out, -, count, port, bad): go through a card's directory
 * (40-byte entries at 0x80084628) for this game's files (the 12-letter
 * name at 0x8006C230; the two digits after it the file's number n).
 * Each is read (0x8007B178 into the locals): a file that fails (2) gets
 * 0xFE in bad[n]; else out gets, at n, three 16-bit fields (+0, +0x1E,
 * +0x3C: the header's byte +1, 0x8007EB10 of its +8 and +4, its +0xC)
 * and a byte (+0x5A: its byte +3). */
void n_title_ScanSaves(void) {
    FRAME(0xB8);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], s5 = R[21], s6 = R[22], s7 = R[23];
    const u32 out = A0, port = A3;
    const s32 count = (s32)A2;
    MEM_W32(sp + 0xA8, s6); R[22] = MEM_R32(sp + 0xC8);
    MEM_W32(sp + 0xA0, s4); R[20] = out;
    MEM_W32(sp + 0xA4, s5); R[21] = (u32)count;
    MEM_W32(sp + 0xAC, s7); R[23] = port;
    MEM_W32(sp + 0x9C, s3); R[19] = 0;
    MEM_W32(sp + 0xB0, R[31]);
    MEM_W32(sp + 0x98, s2);
    MEM_W32(sp + 0x94, s1);
    MEM_W32(sp + 0x90, s0);
    if (count > 0) {
        const u32 bad = R[22];
        R[18] = 0x80084628u;
        for (;;) {
            const u32 ent = R[18];
            if (gcall_ra(0x8007EA54u, 0x80039838u, 0x8006C230u, ent, 0xC, R[7]) == 0) {
                const u32 n = (MEM_R8(ent + 0xD) - 0x30) * 10 - 0x30 + MEM_R8(ent + 0xE);
                R[17] = n;
                V0 = gcall_ra(0x8007EA88u, 0x8007B178u, port, n, sp + 0x10, R[7]);
                R[16] = n << 1;
                if (V0 == 2) {
                    MEM_W8(bad + n, 0xFE);
                } else {
                    const u32 a = MEM_R32(sp + 0x18), b = MEM_R32(sp + 0x14);
                    V0 = MEM_R8(sp + 0x11);
                    const u32 o = out + (n << 1);
                    R[16] = o;
                    MEM_W16(o, V0);
                    V0 = gcall_ra(0x8007EABCu, 0x8007EB10u, a, b, R[6], R[7]);
                    const u32 w = MEM_R16(sp + 0x1C);
                    MEM_W16(o + 0x1E, V0);
                    MEM_W16(o + 0x3C, w);
                    MEM_W8(out + n + 0x5A, MEM_R8(sp + 0x13));
                }
            }
            R[19] += 1;
            V0 = (s32)R[19] < count;
            R[18] += 0x28;
            if (!V0) break;
            LOOP_POLL(0x8007EADCu);
        }
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4; R[21] = s5; R[22] = s6; R[23] = s7;
}

/* ---- the load screen's sprite updates (the sprite at 0x80080E50: +6 y,
 * +0xE its picture, +0x12, +0x20 flags (1 off, 2 shown), +0x24 its row,
 * +0x26 its rest y, +0x28 its kind) ---- */
#define LS_SPR      MEM_R32(0x80080E50u)
#define LS_FADE     MEM_R32(0x80080634u)
#define LS_STEP     MEM_R32(0x80082490u)
#define LS_ROW      MEM_R32(0x8008248Cu)   /* the row chosen */
#define LS_COUNT    MEM_R32(0x80082488u)
#define LS_PAD      MEM_R32(0x800824BCu)

/* in steps 3, 4 and 6 the sprite is hidden */
static int ls_hidden_step(void) {
    const u32 step = LS_STEP;
    return step - 3 < 2 || step == 6;
}
static void ls_hide(void) {
    const u32 s = LS_SPR;
    V0 = MEM_R16(s + 0x20) & 0xFFFD;
    MEM_W16(s + 0x20, V0);
}
/* the chosen row, with 3 or more rows */
static int ls_chosen(u32 s) { return LS_ROW == MEM_R16(s + 0x24) && !((s32)LS_COUNT < 3); }

/* 8007738C: an arrow beside the list: off while the screen is black;
 * hidden in steps 3, 4 and 6 (kind 0) or, for the others, on row 2 with
 * a light gun pad; on the chosen row it is 16 below (kind 0) or above
 * its rest place */
void n_title_LoadArrow(void) {
    if (LS_FADE == 0) { V0 = 1; MEM_W16(LS_SPR + 0x20, 1); return; }
    const u32 s = LS_SPR;
    const u32 kind = MEM_R16(s + 0x28);
    if (kind == 0 ? ls_hidden_step() : (LS_PAD == 0x200000 && MEM_R16(s + 0x24) == 2)) {
        if (kind != 0) LOOP_POLL(0x80077468u);
        ls_hide();
        return;
    }
    if (ls_chosen(s)) {
        MEM_W16(s + 6, MEM_R16(s + 0x26) + (kind == 0 ? 0x10 : 0xFFF0));
    } else {
        const u32 t = LS_SPR;
        MEM_W16(t + 6, MEM_R16(t + 0x26));
    }
    const u32 t = LS_SPR;
    V0 = MEM_R16(t + 0x20) | 2;
    MEM_W16(t + 0x20, V0);
}

/* 800774E4: a row's marker: off while the screen is black; hidden like
 * the arrows (kinds 0 and 1); its picture (+0xE) says whether its row is
 * the one kept at 0x80082494 (kind 0) or 0x80082498 (kind 1): 1 or 3
 * with any of flags 0xE0, else 0x1FC or 0x1FD; kind 2 is only shown. On
 * the chosen row +0x12 is 16 below its rest place. */
void n_title_LoadMarker(void) {
    if (LS_FADE == 0) { V0 = 1; MEM_W16(LS_SPR + 0x20, 1); return; }
    u32 mine = 0;
    {
        const u32 s = LS_SPR;
        const u32 kind = MEM_R16(s + 0x28);
        if (kind == 0) {
            if (ls_hidden_step()) { ls_hide(); return; }
            mine = MEM_R32(0x80082494u);
        } else if (kind == 1) {
            if (LS_PAD == 0x200000 && MEM_R16(s + 0x24) == 2) { LOOP_POLL(0x800775A0u); ls_hide(); return; }
            mine = MEM_R32(0x80082498u);
        }
    }
    u32 s = LS_SPR;
    const u32 flags = MEM_R16(s + 0x20) | 2;
    const u32 kind = MEM_R16(s + 0x28);
    MEM_W16(s + 0x20, flags);
    V0 = 2;
    if (kind == 2) return;
    if (flags & 0xE0) V0 = mine != MEM_R16(s + 0x24) ? 3 : 1;
    else V0 = mine != MEM_R16(s + 0x24) ? 0x1FD : 0x1FC;
    MEM_W16(s + 0xE, V0);
    s = LS_SPR;
    if (ls_chosen(s)) {
        V0 = MEM_R16(s + 0x26) + 0x10;
        MEM_W16(s + 0x12, V0);
    } else {
        const u32 t = LS_SPR;
        V0 = MEM_R16(t + 0x26);
        MEM_W16(t + 0x12, V0);
    }
}

/* 80077674: a slot's icon on the load screen: its picture number comes
 * from the table at 0x8007FF3C (8 bytes a page, 2 a row; the page is
 * 0x80082498, 3 on with a light gun pad, or on page 3 the setting
 * 0x800824D4 / 0x800824D8 + 3); none (0 or less) hides it. Else it is
 * placed by the picture's offsets (6 bytes each at 0x8007FF1C) from its
 * rest place (+0x26, +0x28) with the row's texture corner (4 bytes each
 * at 0x8007FF64; rows 4 on with a light gun pad), 0x40 square, or for
 * pictures 3 on 0x48 square from 0x40 further left */
void n_title_LoadIcon(void) {
    if (LS_FADE == 0) { V0 = 1; MEM_W16(LS_SPR + 0x20, 1); return; }
    const u32 pad = LS_PAD;
    u32 page = MEM_R32(0x80082498u);
    if (pad == 0x200000) page += 3;
    u32 at;
    if (MEM_R32(0x80082498u) == 3) at = (pad != 0x200000 ? MEM_R32(0x800824D4u) : MEM_R32(0x800824D8u) + 3) << 3;
    else at = page << 3;
    const u32 pic = (u32)(s32)(s16)MEM_R16((MEM_R16(LS_SPR + 0x24) << 1) + at + 0x8007FF3Cu);
    if ((s32)pic <= 0) { ls_hide(); return; }
    const u32 s = LS_SPR;
    u32 row = MEM_R16(s + 0x24);
    if (LS_PAD == 0x200000) row += 4;
    MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 2);
    const u32 off = pic * 6 + 0x8007FF1Cu;
    MEM_W16(s + 4, MEM_R16(s + 0x26) + MEM_R16(off));
    MEM_W16(s + 6, MEM_R16(s + 0x28) + MEM_R16(off + 2));
    const u32 tex = (row << 2) + 0x8007FF64u;
    MEM_W16(s + 0x10, MEM_R16(tex));
    MEM_W16(s + 0x12, MEM_R16(tex + 2));
    if ((s32)pic < 3) {
        V0 = 0x40;
        MEM_W16(s + 0x14, 0x40);
        MEM_W16(s + 8, 0x40);
    } else {
        V0 = MEM_R16(s + 0x10);
        MEM_W16(s + 0x14, 0x48);
        MEM_W16(s + 8, 0x48);
        V0 -= 0x40;
        MEM_W16(s + 0x10, V0);
    }
}

/* 800792A0: a setting's value on the options page: its picture (+0xE) 1
 * on the row kept at 0x80082494, else 3; when the value (through the
 * pointers at 0x8007FF90, by row) differs from the one shown (+0x26) its
 * text is made again: row 0 one of two strings (off 0x8007FD8C at 0x400,
 * on 0x8007FD94 at 0x380); the other rows, at 0x4C0, the 4 bytes at
 * 0x8007FDA0 for 0, else the number in the font's digits (0x10 on) with
 * a leading 0x11 for the hundred, ended by 0xFF, 0x40 further left for
 * each leading place it doesn't have */
void n_title_OptionValue(void) {
    if (LS_FADE == 0) { V0 = 1; MEM_W16(LS_SPR + 0x20, 1); return; }
    u32 s = LS_SPR;
    V0 = MEM_R32(0x80082494u) != MEM_R16(s + 0x24) ? 3 : 1;
    MEM_W16(s + 0xE, V0);
    s = LS_SPR;
    const u32 pv = MEM_R32((MEM_R16(s + 0x24) << 2) + 0x8007FF90u);
    V0 = MEM_R32(pv);
    if (V0 == MEM_R16(s + 0x26)) return;
    const u32 row = MEM_R16(s + 0x24);
    MEM_W16(s + 0x26, MEM_R16(pv));
    if (row == 0) {
        if (MEM_R32(pv) == 0) { MEM_W32(s + 0x30, 0x8007FD8Cu); V0 = 0x400; }
        else { MEM_W32(s + 0x30, 0x8007FD94u); V0 = 0x380; }
        MEM_W16(s + 0x10, V0);
        return;
    }
    MEM_W16(s + 0x10, 0x4C0);
    u32 v = MEM_R32(pv);
    u32 text = MEM_R32(s + 0x30);
    if (v == 0) {
        for (u32 i = 0;;) {
            MEM_W8(text + i, MEM_R8(0x8007FDA0u + i));
            i++;
            V0 = (s32)i < 4;
            if (!V0) break;
            LOOP_POLL(0x800793A8u);
        }
        return;
    }
    if ((s32)v < 100) {
        MEM_W8(text, 0);
        const u32 t = LS_SPR;
        MEM_W16(t + 0x10, MEM_R16(t + 0x10) - 0x40);
    } else {
        MEM_W8(text, 0x11);
        v -= 100;
    }
    if (MEM_R8(text) != 0 || !((s32)v < 10)) {
        const u32 tens = (u32)((s32)(((long long)(s32)v * 0x66666667ll) >> 32) >> 2) - (u32)((s32)v >> 31);
        MEM_W8(text + 1, tens + 0x10);
        v -= tens * 10;
    } else {
        MEM_W8(text + 1, 0);
        const u32 t = LS_SPR;
        MEM_W16(t + 0x10, MEM_R16(t + 0x10) - 0x40);
    }
    MEM_W8(text + 2, v + 0x10);
    V0 = 0xFF;
    MEM_W8(text + 3, 0xFF);
}

/* 800796FC: the number beside the chosen option (sub-screen 3,
 * 0x8008247C): hidden unless on the chosen row (0x80082494) and slid in
 * far enough (0x80082488); it shows the value 0x80082498 (the string at
 * 0x8007FDA4 for 0) as up to three 16-bit glyphs at 0x80082500 (digits
 * from 0xC, 0xD for the hundred), 0x70 further left for each leading
 * place it lacks */
void n_title_OptionNumber(void) {
    if (LS_FADE == 0) { V0 = 1; MEM_W16(LS_SPR + 0x20, 1); return; }
    const u32 s = LS_SPR;
    if (!(MEM_R32(0x8008247Cu) == 3 && MEM_R32(0x80082494u) == MEM_R16(s + 0x24))) { ls_hide(); return; }
    const u32 flags = MEM_R16(s + 0x20) | 2;
    s32 slide = (s32)LS_COUNT;
    MEM_W16(s + 0x20, flags);
    if (slide < 0) slide = -slide;
    slide += 0x1E;
    if (slide < 48) { V0 = flags & 0xFFFD; MEM_W16(s + 0x20, V0); return; }
    u32 v = MEM_R32(0x80082498u);
    MEM_W16(s + 0x10, (u32)slide << 4);
    if (v == 0) { V0 = 0x8007FDA4u; MEM_W32(s + 0x30, V0); return; }
    const u32 buf = 0x80082500u;
    if (!((s32)v < 100)) {
        MEM_W16(buf, 0xD);
        const u32 h = (u32)((s32)(((long long)(s32)v * 0x51EB851Fll) >> 32) >> 5) - (u32)((s32)v >> 31);
        v -= h * 100;
    } else {
        MEM_W16(buf, 0);
    }
    if (MEM_R16(buf) != 0 || !((s32)v < 10)) {
        const u32 tens = (u32)((s32)(((long long)(s32)v * 0x66666667ll) >> 32) >> 2) - (u32)((s32)v >> 31);
        MEM_W16(buf + 2, tens + 0xC);
        v -= tens * 10;
    } else {
        MEM_W16(buf + 2, 0);
    }
    MEM_W16(buf + 4, v + 0xC);
    const u32 t = LS_SPR;
    MEM_W16(buf + 6, 0xFFFF);
    MEM_W32(t + 0x30, buf);
    for (u32 i = 0;;) {
        if (MEM_R16(buf + i * 2) == 0) MEM_W16(t + 0x10, MEM_R16(t + 0x10) - 0x70);
        i++;
        V0 = (s32)i < 2;
        if (!V0) break;
        LOOP_POLL(0x800798C8u);
    }
}

/* 800798D8: an arrow either side of that number (rows 1 and 2 chosen
 * only): slid in with it from its own place (+0x26), at 0x590 on row 1
 * and 0x780 on row 2, lit (picture +0x28 + 1, else + 3) while its
 * direction is held (0x40 for the arrow of row 1, else 0x800) */
void n_title_OptionArrow(void) {
    const u32 fade = LS_FADE;
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    if (fade == 0) { V0 = 1; MEM_W16(LS_SPR + 0x20, 1); return; }
    const u32 row = MEM_R32(0x80082494u);
    if (!(MEM_R32(0x8008247Cu) == 3 && row - 1 < 2)) { ls_hide(); return; }
    s32 slide = (s32)LS_COUNT;
    if (slide < 0) slide = -slide;
    u32 s = LS_SPR;
    const u32 x = (u32)slide + MEM_R16(s + 0x26) + 0xFFFFFF6Du;
    if ((s32)x < 48) { V0 = MEM_R16(s + 0x20) & 0xFFFD; MEM_W16(s + 0x20, V0); return; }
    const u32 flags = MEM_R16(s + 0x20);
    MEM_W16(s + 0x10, x << 4);
    MEM_W16(s + 0x20, flags | 2);
    MEM_W16(s + 0x12, row == 1 ? 0x590 : 0x780);
    R[16] = TR_HI;
    const u32 mask = MEM_R16(LS_SPR + 0x24) == 1 ? 0x40 : 0x800;
    const u32 held = gcall_ra(0x800799FCu, TR_PRESSED, TR_CUR, MEM_R32(0x80080608u), mask, A3) << 16;
    s = LS_SPR;
    V0 = MEM_R16(s + 0x28) + (held ? 1 : 3);
    MEM_W16(s + 0xE, V0);
    R[16] = s0;
}

/* 8007B178 (port, n, buf): read the header (0x80 bytes) of save file n
 * on a card, like title_ReadSave: 0 when read with a good sum (the byte
 * after its first 0x7F), 2 when it doesn't start with 0xE, 1 after 5
 * failed tries */
void n_title_ReadSaveHeader(void) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    const u32 n = A1, buf = A2;
    MEM_W32(sp + 0x28, s0); R[16] = n;
    MEM_W32(sp + 0x34, s3); R[19] = buf;
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, s4);
    MEM_W32(sp + 0x30, s2);
    MEM_W32(sp + 0x2C, s1);
    gcall_ra(0x8007B1B8u, 0x80039848u, sp + 0x10, MEM_R32(0x80080520u + (A0 << 2)), A2, A3);
    gcall_ra(0x8007B1C8u, 0x80039828u, sp + 0x10, 0x8006C230u, R[6], R[7]);
    gcall_ra(0x8007B1D8u, 0x80039828u, sp + 0x10, 0x8006C240u, R[6], R[7]);
    R[18] = 0; R[20] = 0xFFFFFFFFu;
    MEM_W8(sp + 0x24, 0);
    const u32 tens = (u32)((s32)(((long long)(s32)n * 0x66666667ll) >> 32) >> 2) - (u32)((s32)n >> 31);
    MEM_W8(sp + 0x22, tens + 0x30);
    MEM_W8(sp + 0x23, n - tens * 10 + 0x30);
    for (;;) {
        u32 i, fd = 0;
        for (i = 0;;) {
            R[16] = i;
            fd = gcall_ra(0x8007B230u, 0x80039A38u, sp + 0x10, 1, R[6], R[7]);
            R[17] = fd;
            if (fd != 0xFFFFFFFFu) break;
            i++;
            R[16] = i;
            if (!((s32)i < 5)) break;
            LOOP_POLL(0x8007B244u);
        }
        if (i != 5) {
            for (i = 0;;) {
                R[16] = i;
                if (gcall_ra(0x8007B268u, 0x80039A48u, fd, 0x200, 0, R[7]) != 0xFFFFFFFFu) break;
                i++;
                R[16] = i;
                if (!((s32)i < 5)) break;
                LOOP_POLL(0x8007B278u);
            }
            if (i != 5 && gcall_ra(0x8007B298u, 0x80039A58u, fd, buf, 0x80, R[7]) == 0x80) {
                if (MEM_R8(buf) != 0xE) {
                    gcall_ra(0x8007B2BCu, 0x80039A78u, fd, R[5], R[6], R[7]);
                    V0 = 2;
                    goto out;
                }
                u32 sum = 0;
                for (u32 k = 0;;) {
                    sum += MEM_R8(buf + k);
                    k++;
                    if (!((s32)k < 127)) break;
                    LOOP_POLL(0x8007B2DCu);
                }
                if ((sum & 0xFF) == MEM_R8(buf + 0x7F)) {
                    gcall_ra(0x8007B2FCu, 0x80039A78u, fd, R[5], R[6], R[7]);
                    V0 = 0;
                    goto out;
                }
            }
            gcall_ra(0x8007B30Cu, 0x80039A78u, fd, R[5], R[6], R[7]);
        }
        R[18] += 1;
        R[16] = 0;
        if (!((s32)R[18] < 5)) break;
        LOOP_POLL(0x8007B314u);
    }
    V0 = 1;
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

#define SVP(ra, b) ((gcall_ra((ra), 0x8007D590u, TR_CUR, (b), R[6], R[7]) << 16) != 0)
#define SVQ(ra, b) ((gcall_ra((ra), 0x8007D590u, TR_OLD, (b), R[6], R[7]) << 16) != 0)

/* The save screen's yes/no prompts (step 0x80082538, cursor 0x80082558,
 * 0x800825A0 the directions held): first the question at 0x20,0xA8 with
 * the cursor on "no"; then cancel, or confirm on "no", goes to the
 * screen's step `no` (0x80082534, sound 3), confirm on "yes" to `yes`
 * (sound 2), and left/right moves the cursor (sound 1). b: where the
 * copy's return addresses count from. */
static void sv_prompt(u32 b, u32 text, u32 yes, u32 no) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x14, s1); R[17] = TR_HI;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    if (MEM_R32(0x80082538u) == 0) {
        gcall_ra(b + 0x34, TR_TEXT_SET, text, 0, 0x20, 0xA8);
        R[16] = 1;
        MEM_W32(0x80082558u, 1);
        gcall_ra(b + 0x50, TR_TEXT_CURSOR, 1, 0, 0, R[7]);
        V0 = MEM_R32(0x80082538u);
        MEM_W32(0x800825A0u, 1);
        V0 += 1;
        MEM_W32(0x80082538u, V0);
        goto out;
    }
    R[16] = TR_HI;
    if (SVP(b + 0x78, 0x7FF) && !SVQ(b + 0x90, 0x7FF)) goto leave;
    if (SVP(b + 0xA8, 0x20)) {
        if (!SVQ(b + 0xC0, 0x20)) {
            if (MEM_R32(0x80082558u) != 0) goto leave;
            gcall_ra(b + 0xF0, TR_SOUND, 0, 2, 0x7F, 0x7F);
            V0 = yes;
            MEM_W32(0x80082534u, yes);
            MEM_W32(0x80082538u, 0);
            goto out;
        }
    }
    R[16] = TR_HI;
    if ((SVP(b + 0x13C, 0x800) && !SVQ(b + 0x154, 0x800)) || (SVP(b + 0x16C, 0x40) && !SVQ(b + 0x184, 0x40))) {
        gcall_ra(b + 0x1A4, TR_SOUND, 0, 1, 0x7F, 0x7F);
        const u32 at = MEM_R32(0x80082558u) ^ 1;
        MEM_W32(0x80082558u, at);
        gcall_ra(b + 0x1C0, TR_TEXT_CURSOR, at, 0, 0, R[7]);
    }
    R[16] = TR_HI;
    if (!(SVP(b + 0x1D0, 0x800) && SVP(b + 0x1E8, 0x40))) MEM_W32(0x800825A0u, 0);
    V0 = TR_HI;
    goto out;
leave:
    gcall_ra(b + 0x114, TR_SOUND, 0, 3, 0x7F, 0x7F);
    MEM_W32(0x80082534u, no);
    V0 = TR_HI;
    MEM_W32(0x80082538u, 0);
out:
    R[16] = s0; R[17] = s1;
}

/* 8007C7B0: "overwrite?" (text 0x80080120): yes to step 7, no to 5 */
void n_title_SaveOverwrite(void) { sv_prompt(0x8007C7B0u, 0x80080120u, 7, 5); }

/* 8007C544: "format the card?" (text 0x80080188 at 0x30,0xA8;
 * 0x800823A4 = 0xE, bit 31 of 0x80082574 off). Step 1 waits 15 frames
 * (0x8008253C) before the buttons count. Then cancel, or confirm on
 * "no", goes to the screen's step 1 (sound 3); confirm on "yes" to step
 * 0xD (sound 2); left/right moves the cursor. */
void n_title_SaveFormat(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    MEM_W32(sp + 0x14, s1); R[17] = TR_HI;
    const u32 step = MEM_R32(0x80082538u);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x10, s0);
    if (step == 0) {
        gcall_ra(0x8007C57Cu, TR_TEXT_SET, 0x80080188u, 0, 0x30, 0xA8);
        MEM_W32(0x800823A4u, 0xE);
        R[16] = 1;
        MEM_W32(0x80082558u, 1);
        gcall_ra(0x8007C5A4u, TR_TEXT_CURSOR, 1, 0, 0, R[7]);
        MEM_W32(0x8008253Cu, 0);
        MEM_W32(0x800825A0u, 1);
        V0 = MEM_R32(0x80082538u) + 1;
        const u32 f = MEM_R32(0x80082574u) & 0x7FFFFFFFu;
        MEM_W32(0x80082538u, V0);
        MEM_W32(0x80082574u, f);
        goto out;
    }
    R[18] = 1; R[16] = TR_HI;
    if (step == 1) {
        const u32 n = MEM_R32(0x8008253Cu) + 1;
        MEM_W32(0x8008253Cu, n);
        V0 = 2;
        if (!((s32)n < 15)) MEM_W32(0x80082538u, 2);
        goto out;
    }
    if (SVP(0x8007C61Cu, 0x7FF) && !SVQ(0x8007C634u, 0x7FF)) goto leave;
    if (SVP(0x8007C64Cu, 0x20)) {
        if (!SVQ(0x8007C664u, 0x20)) {
            if (MEM_R32(0x80082558u) == 1) goto leave;
            gcall_ra(0x8007C6BCu, TR_SOUND, 0, 2, 0x7F, 0x7F);
            MEM_W32(0x80082534u, 0xD);
            MEM_W32(0x80082538u, 0);
        }
    }
    R[16] = TR_HI;
    if ((SVP(0x8007C6DCu, 0x800) && !SVQ(0x8007C6F4u, 0x800)) || (SVP(0x8007C70Cu, 0x40) && !SVQ(0x8007C724u, 0x40))) {
        gcall_ra(0x8007C744u, TR_SOUND, 0, 1, 0x7F, 0x7F);
        const u32 at = MEM_R32(0x80082558u) ^ 1;
        MEM_W32(0x80082558u, at);
        gcall_ra(0x8007C760u, TR_TEXT_CURSOR, at, 0, 0, R[7]);
    }
    R[16] = TR_HI;
    if (!(SVP(0x8007C770u, 0x800) && SVP(0x8007C788u, 0x40))) MEM_W32(0x800825A0u, 0);
    V0 = TR_HI;
    goto out;
leave:
    gcall_ra(0x8007C694u, TR_SOUND, 0, 3, 0x7F, 0x7F);
    MEM_W32(0x80082534u, 1);
    V0 = TR_HI;
    MEM_W32(0x80082538u, 0);
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

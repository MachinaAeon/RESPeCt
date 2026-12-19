/* The rest of the TITLE overlay: the functions the playthroughs reach
 * least or not at all (the confirm prompts, the memory card screens'
 * rarer steps, the option pages). Those the eq scenarios reach are
 * checked with tools/eq; the others each on their own against the
 * translation on a save with the title module loaded (function tests).
 * See title.h for the overlay's layout.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "title.h"
#include "menu_mouse.h"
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
    menu_mouse_yesno((int)MEM_R32(cur));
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
    menu_mouse_yesno((int)MEM_R32(0x80082558u));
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

/* ---- the options' pages (0x8008247C: 0 while a page sets up, then
 * running) ---- */
#define OP_SUB      0x8008247Cu
#define OP_CNT      0x80082480u   /* frames to the next repeat of a held direction */
#define OP_RPT      0x80082484u   /* the repeat's length */
#define OP_SLIDE    0x80082488u   /* frames left of a row sliding */
#define OP_ROW      0x8008248Cu
#define OP_STEP     0x80082490u
#define OP_SEL      0x80082494u
#define OP_VAL      0x80082498u
#define OP_PIC      0x800824A4u
#define OP_SET      0x800824C8u   /* the picture set loaded */
#define OP_PADTYPE  MEM_R32(0x80062E38u)
#define OP_SPR(i)   (0x800813E0u + (i) * 56)

/* the picture set `set` (file `file` of the archive named at 0x8006C1B4,
 * to 0x800F8000, each of its TIMs uploaded) unless it is the one loaded */
static void op_pictures_d(u32 sp, u32 set, u32 file, u32 ra, u32 d) {
    if (MEM_R32(OP_SET) == set) return;
    MEM_W32(OP_SET, set);
    MEM_W32(sp + 0x10, 0x800F8000u);
    gcall_ss(ra, 0x800115C0u, 0x8006C1B4u, 0x8005854Cu, 0x8007FDCCu, file);
    const s32 count = (s32)MEM_R32(0x800F8000u);
    for (s32 i = 0; i < count; i++) {
        gcall_ss(ra + d, 0x8006F56Cu, 0x800F8000u + MEM_R32(0x800F8000u + 4 + (u32)i * 4), 0, R[6], R[7]);
        if (i + 1 < count) LOOP_POLL(ra + d + 4);
    }
}
static void op_pictures(u32 sp, u32 set, u32 file, u32 ra) { op_pictures_d(sp, set, file, ra, 0x3C); }
/* the controller page's pictures for the pad in use (a light gun 8,
 * 0x400000 pads 0xA, others 9), and the picture number that goes with
 * them */
static void op_pad_pictures(u32 sp, int gun_too, u32 ra_gun, u32 ra_a, u32 ra_9) {
    const u32 pad = OP_PADTYPE;
    if (gun_too && pad == 0x200000) { op_pictures(sp, 8, 0x2C, ra_gun); MEM_W32(OP_PIC, 7); }
    else if (pad == 0x400000) { op_pictures(sp, 0xA, 0x2E, ra_a); MEM_W32(OP_PIC, 0xB); }
    else { op_pictures(sp, 9, 0x2D, ra_9); MEM_W32(OP_PIC, 7); }
}
/* a held direction counts once, then every OP_RPT frames: 1 when it
 * counts this frame */
static int op_repeat(void) {
    const u32 c = MEM_R32(OP_CNT);
    if (c != 0) { MEM_W32(OP_CNT, c - 1); return 0; }
    MEM_W32(OP_CNT, MEM_R32(OP_RPT));
    return 1;
}
static void op_tick(u32 ra) {
    if (!((s32)MEM_R32(OP_RPT) < 2) || (MEM_R32(0x800824B8u) & 1)) gcall_ra(ra, TR_SOUND, 0, 1, 0x7F, 0x7F);
}
/* the glyph of the value shown beside the list's last row */
static void op_show(u32 v) { MEM_W16(0x8007FF0Cu, v + 0x1D); }

/* 800761B8: the options' KEY CONFIG page. Setting up (on the third
 * frame): the 16x2 block at 0x170,0x1E3 of the frame buffer is kept over
 * the pictures' load (set 5, then the pad's), a light gun gets a line of
 * text, and the sprites are made: four rows of a frame (handler
 * 0x8007738C) and a label (0x800774E4), the value's sprite, and four
 * more frames (0x80077674). Running, by step (0x80082490): 1 fades in,
 * to 4 with a light gun and 3 without; 2 a list of three rows
 * (next/previous, choose: row 0 the gun's choices, row 1 the pad's,
 * row 2 leaves; back leaves) - nothing in this function goes to it;
 * 3 and 4 the pad's and the gun's choice of four (choose stores it,
 * 0x80062DD4 / 0x80062DD6; the last is "back", and the gun has no
 * third); 5 slides and fades out to the screen's step 1; 6 loads the
 * pad's pictures when the gun's are the ones loaded. */
void n_title_OptionsKey(void) {
    FRAME(0x80);
    MEM_W32(sp + 0x70, R[20]);
    MEM_W32(sp + 0x78, R[31]);
    MEM_W32(sp + 0x74, R[21]);
    MEM_W32(sp + 0x6C, R[19]);
    MEM_W32(sp + 0x68, R[18]);
    MEM_W32(sp + 0x64, R[17]);
    MEM_W32(sp + 0x60, R[16]);
    if (MEM_R32(OP_SUB) == 0) {
        const u32 n = MEM_R32(OP_CNT) + 1;
        MEM_W32(OP_CNT, n);
        if (n != 3) return;
        MEM_W16(sp + 0x58, 0x170); MEM_W16(sp + 0x5A, 0x1E3); MEM_W16(sp + 0x5C, 0x10); MEM_W16(sp + 0x5E, 2);
        gcall_ss(0x8007622Cu, 0x80035680u, sp + 0x58, sp + 0x18, A2, A3);
        gcall_ss(0x80076234u, 0x80035374u, 0, R[5], R[6], R[7]);
        op_pictures(sp, 5, 0x29, 0x80076274u);
        gcall_ss(0x800762C8u, 0x80035620u, sp + 0x58, sp + 0x18, R[6], R[7]);
        MEM_W32(OP_PIC, 7);
        op_pad_pictures(sp, 1, 0x80076328u, 0x800763BCu, 0x8007644Cu);
        if (MEM_R32(0x800824BCu) == 0x200000) gcall_ra(0x800764CCu, TR_TEXT_SET, 0x8007FA20u, 0, 0x10, 0xB8);
        for (u32 i = 0; i < 4; i++) {
            const u32 x = 0x100 + i * 0x480;
            u32 a = gcall_ra(0x800764ECu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x80076520u, 0x80071490u, s, 0x8007F7A0u, R[6], R[7]);
                MEM_W16(s + 8, 0x54); MEM_W16(s + 0x14, 0x48); MEM_W16(s + 0x16, 0x10); MEM_W16(s + 0xA, 0x10);
                MEM_W16(s + 0x12, 0x300); MEM_W16(s + 0x18, 3); MEM_W16(s + 0x28, 1);
                const u32 y = MEM_R16(s + 6) + 0x10;
                MEM_W16(s + 0x10, x); MEM_W16(s + 0x24, i);
                MEM_W32(s + 0x34, 0x8007738Cu);
                MEM_W16(s + 6, y); MEM_W16(s + 0x26, y);
            }
            a = gcall_ra(0x80076580u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                u32 f;
                if (i == 3) {
                    MEM_W16(s + 0x10, x + 0x80); MEM_W16(s + 0x12, 0x310);
                    f = MEM_R16(s + 0x20);
                    MEM_W32(s + 0x30, 0x8007F868u);
                    f |= 0x22;
                } else {
                    MEM_W16(s + 0x10, x + 0xC0); MEM_W16(s + 0x12, 0x340);
                    f = MEM_R16(s + 0x20);
                    MEM_W32(s + 0x30, 0x8007FEF4u + i * 7);
                    f |= 0x42;
                }
                MEM_W16(s + 0x20, f); MEM_W16(s + 0xE, 3); MEM_W16(s + 0x18, 2); MEM_W16(s + 0x28, 1);
                const u32 y = MEM_R16(s + 0x12);
                MEM_W16(s + 0x24, i);
                MEM_W32(s + 0x34, 0x800774E4u);
                MEM_W16(s + 0x26, y);
            }
            if (i + 1 < 4) LOOP_POLL(0x80076630u);
        }
        {
            const u32 a = gcall_ra(0x80076640u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x10, 0xC40); MEM_W16(s + 0x12, 0x190); MEM_W16(s + 0x18, 2); MEM_W16(s + 0x28, 2);
                MEM_W32(s + 0x30, 0x8007FF0Cu);
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 0xE, 0);
                MEM_W32(s + 0x34, 0x800774E4u);
                MEM_W16(s + 0x20, f | 0x22);
            }
        }
        for (u32 i = 0; i < 4; i++) {
            const u32 a = gcall_ra(0x800766CCu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x80076704u, 0x80071490u, s, 0x8007F7A0u, R[6], R[7]);
                const u32 x = MEM_R16(s + 4), y = MEM_R16(s + 6);
                MEM_W16(s + 0x14, 0x40); MEM_W16(s + 8, 0x40); MEM_W16(s + 0x16, 0x10); MEM_W16(s + 0xA, 0x10);
                MEM_W16(s + 0x18, 1); MEM_W16(s + 0x24, i);
                MEM_W32(s + 0x34, 0x80077674u);
                MEM_W16(s + 0x26, x); MEM_W16(s + 0x28, y);
            }
            if (i + 1 < 4) LOOP_POLL(0x8007673Cu);
        }
        if (OP_PADTYPE == 0x200000) { MEM_W32(OP_SEL, 0); op_show(MEM_R16(0x800824D8u)); }
        else { MEM_W32(OP_SEL, 1); op_show(MEM_R16(0x800824D4u)); }
        MEM_W32(OP_CNT, 0x10);
        MEM_W32(OP_RPT, 0x10);
        MEM_W32(OP_ROW, 0);
        MEM_W32(OP_RPT, 0);
        MEM_W32(OP_STEP, 1);
        MEM_W32(0x80080634u, MEM_R32(0x80080634u) + 8);
        MEM_W32(OP_SUB, MEM_R32(OP_SUB) + 1);
        return;
    }
    const u32 step = MEM_R32(OP_STEP);
    if (step == 1) {
        const u32 f = MEM_R32(0x80080634u) + 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f < 128) return;
        MEM_W32(0x80080634u, 0x80);
        MEM_W32(OP_STEP, OP_PADTYPE == 0x200000 ? 4 : 3);
        MEM_W32(OP_RPT, 0x10);
    } else if (step == 2) {
        u32 sl = MEM_R32(OP_SLIDE);
        if (sl != 0) {
            sl--;
            MEM_W32(OP_SLIDE, sl);
            if (sl != 0) return;
            if (MEM_R32(OP_SEL) == 0) { MEM_W32(OP_STEP, 4); MEM_W32(OP_VAL, MEM_R32(0x800824D8u)); }
            else { MEM_W32(OP_STEP, 3); MEM_W32(OP_VAL, MEM_R32(0x800824D4u)); }
            op_show(MEM_R16(OP_VAL));
            if (MEM_R32(0x800824BCu) == 0x200000) gcall_ra(0x800768DCu, TR_TEXT_SET, 0x8007FA20u, 0, 0x10, 0xB8);
            return;
        }
        if (TR_P(0x800768FCu, 0x7FF) && !TR_Q(0x8007691Cu, 0x7FF)) {
            MEM_W32(OP_SEL, 2);
            goto pick;
        }
        if (TR_P(0x80076948u, 0x800) || TR_P(0x80076964u, 0x40)) {
            if (!op_repeat()) return;
            if (TR_P(0x8007699Cu, 0x800)) {
                const u32 s = MEM_R32(OP_SEL) - 1;
                MEM_W32(OP_SEL, s);
                if ((s32)s < 0) MEM_W32(OP_SEL, 2);
            } else {
                const u32 s = MEM_R32(OP_SEL) + 1;
                MEM_W32(OP_SEL, s);
                if (!((s32)s < 3)) MEM_W32(OP_SEL, 0);
            }
            op_tick(0x80076A28u);
            goto shown;
        }
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_RPT, 0x10);
        MEM_W32(OP_ROW, 0);
        if (!TR_P(0x80076A5Cu, 0x20) || TR_Q(0x80076A7Cu, 0x20)) goto shown;
    pick:
        MEM_W32(OP_SLIDE, 6);
        {
            const u32 s = MEM_R32(OP_SEL);
            MEM_W32(OP_ROW, s);
            if (s == 2) {
                MEM_W32(OP_STEP, 5);
                gcall_ra(0x800770E4u, TR_SOUND, 0, 3, 0x7F, 0x7F);
                return;
            }
        }
        gcall_ra(0x80076AD4u, TR_SOUND, 0, 2, 0x7F, 0x7F);
        if (MEM_R32(OP_SEL) == 0) { op_pictures(sp, 8, 0x2C, 0x80076B24u); MEM_W32(OP_PIC, 7); }
        else op_pad_pictures(sp, 0, 0, 0x80076BC0u, 0x80076C50u);
    shown:
        op_show(MEM_R32(OP_SEL) == 0 ? MEM_R16(0x800824D8u) : MEM_R16(0x800824D4u));
    } else if (step == 3 || step == 4) {
        const int gun = step == 4;
        if (!gun && MEM_R32(OP_SET) != (OP_PADTYPE == 0x400000 ? 0xAu : 9u)) { MEM_W32(OP_STEP, 6); return; }
        u32 sl = MEM_R32(OP_SLIDE);
        if (sl != 0) {
            sl--;
            MEM_W32(OP_SLIDE, sl);
            if (sl != 0) return;
            if (MEM_R32(OP_VAL) != 3) return;
            MEM_W32(OP_RPT, 0x10);
            MEM_W32(OP_CNT, 0x10);
            MEM_W32(OP_STEP, 5);
            MEM_W32(OP_ROW, 1);
            return;
        }
        if (TR_P(gun ? 0x80076F98u : 0x80076D68u, 0x7FF) && !TR_Q(gun ? 0x80076FB8u : 0x80076D88u, 0x7FF)) goto back;
        if (TR_P(gun ? 0x80076FD4u : 0x80076DA4u, 0x800) || TR_P(gun ? 0x80076FF0u : 0x80076DC0u, 0x40)) {
            if (!op_repeat()) return;
            if (TR_P(gun ? 0x80077030u : 0x80076DF8u, 0x800)) {
                const u32 v = MEM_R32(OP_VAL) - 1;
                MEM_W32(OP_VAL, v);
                if ((s32)v < 0) MEM_W32(OP_VAL, 3);
                if (gun && MEM_R32(OP_VAL) == 2) MEM_W32(OP_VAL, 1);      /* the gun has no choice 2 */
            } else {
                const u32 v = MEM_R32(OP_VAL) + 1;
                MEM_W32(OP_VAL, v);
                if (!((s32)v < 4)) MEM_W32(OP_VAL, 0);
                if (gun && MEM_R32(OP_VAL) == 2) MEM_W32(OP_VAL, 3);
            }
            op_tick(0x800770E4u);
            return;
        }
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_RPT, 0x10);
        if (!TR_P(gun ? 0x80077110u : 0x80076E68u, 0x20) || TR_Q(gun ? 0x80077130u : 0x80076E88u, 0x20)) return;
        if (MEM_R32(OP_VAL) != 3) {
            const u32 v = MEM_R16(OP_VAL);
            if (gun) { MEM_W16(0x80062DD6u, v); MEM_W32(0x800824D8u, (u32)(s32)(s16)v); }
            else { MEM_W16(0x80062DD4u, v); MEM_W32(0x800824D4u, (u32)(s32)(s16)v); }
            op_show(v);
            gcall_ra(gun ? 0x800771B8u : 0x80076F14u, TR_SOUND, 0, 2, 0x7F, 0x7F);
            const u32 now = MEM_R32(OP_VAL);
            MEM_W32(OP_SLIDE, 6);
            MEM_W32(OP_ROW, now);
            return;
        }
    back:
        if (gun) {
            MEM_W32(OP_VAL, 3);
            gcall_ra(0x80077168u, TR_SOUND, 0, 3, 0x7F, 0x7F);
            MEM_W32(OP_SLIDE, 6);
            MEM_W32(OP_ROW, MEM_R32(OP_VAL));
        } else {
            MEM_W32(OP_VAL, 3);
            MEM_W32(OP_SLIDE, 6);
            MEM_W32(OP_ROW, 3);
            gcall_ra(0x80076ED4u, TR_SOUND, 0, 3, 0x7F, 0x7F);
        }
    } else if (step == 5) {
        const u32 sl = MEM_R32(OP_SLIDE);
        if (sl != 0) { MEM_W32(OP_SLIDE, sl - 1); return; }
        const u32 f = MEM_R32(0x80080634u) - 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f > 0) return;
        MEM_W32(0x80080634u, 0);
        gcall_ra(0x8007720Cu, 0x80071528u, R[4], R[5], R[6], R[7]);
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_SUB, 0);
        MEM_W32(0x80082478u, 1);
    } else {
        op_pad_pictures(sp, 0, 0, 0x80077278u, 0x80077308u);
        MEM_W32(OP_STEP, 3);
    }
}

/* the music's two volumes (0x800824F8 left, 0x800824FA right) at v
 * percent, for the sequence playing, if one is */
static void op_music_volume(u32 v, u32 ra) {
    const u32 seq = (u32)(s32)(s16)MEM_R16(0x80062E70u + ((u32)(s32)(s16)MEM_R16(0x80062E78u) << 1));
    if (seq == 0xFFFFFFFFu) return;
    const s32 l = (s32)(s16)MEM_R16(0x800824F8u) * (s32)v;
    const s32 r = (s32)(s16)MEM_R16(0x800824FAu) * (s32)v;
    gcall_ra(ra, 0x8001DDA8u, seq, (u32)(s32)(s16)(l / 100), (u32)(s32)(s16)(r / 100), R[7]);
}
/* a value's page is left: the row slides back */
static void op_value_leave(void) {
    MEM_W32(OP_CNT, 1);
    MEM_W32(OP_RPT, 0x10);
    MEM_W32(OP_SLIDE, 0u - MEM_R32(OP_SLIDE));
}

/* 80078020: the options' sound page. Setting up (on the third frame):
 * picture set 6, the heading, and for each of the four rows (stereo /
 * music / effects / back) its bar, its label (centred by its length),
 * for the first three the value's text and an arrow, for the first the
 * two choices' frames and words, for the two volumes a slider; then two
 * groups of three small sprites. Running (0x8008247C): 1 fades in; 2 the
 * list (on a pad that is not a light gun the buttons 0x1000 and 0x4000
 * count as 0x8000 and 0x2000; up/down, confirm opens the row's value or
 * leaves from the last, cancel leaves); 3 the value (the row slides out
 * to 147 and back; stereo/mono flips with a direction and confirm sets
 * the sound hardware; a volume counts 0..100 with a direction, the music
 * following at once, confirm stores it, cancel puts the old one back);
 * 4 fades out to the screen's step 1. */
void n_title_OptionsSound(void) {
    FRAME(0x40);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x18, R[16]);
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, R[30]);
    MEM_W32(sp + 0x34, R[23]);
    MEM_W32(sp + 0x30, R[22]);
    MEM_W32(sp + 0x2C, R[21]);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x20, R[18]);
    const u32 sub = MEM_R32(OP_SUB);
    if (sub == 0) {
        const u32 n = MEM_R32(OP_CNT) + 1;
        MEM_W32(OP_CNT, n);
        if (n != 3) return;
        op_pictures_d(sp, 6, 0x2A, 0x800780B4u, 0x40);
        u32 a = gcall_ra(0x80078108u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
        if (a != 0xFFFFFFFFu) {
            const u32 s = OP_SPR(a);
            MEM_W16(s + 0x10, 0x810); MEM_W16(s + 0x12, 0x180); MEM_W16(s + 0x18, 1);
            MEM_W32(s + 0x30, 0x8007FCB4u);
            const u32 f = MEM_R16(s + 0x20);
            MEM_W32(s + 0x34, 0x8007A7D0u);
            MEM_W16(s + 0x20, f | 0x22);
        }
        for (u32 i = 0; i < 4; i++) {
            const u32 y = 0x300 + i * 0x200;
            const u32 name = 0x8007FD7Cu + i * 4;
            a = gcall_ra(0x80078190u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x800781C4u, 0x80071490u, s, 0x8007F7DCu, R[6], R[7]);
                MEM_W16(s + 0x14, 0x4D); MEM_W16(s + 8, 0x4D); MEM_W16(s + 0x10, 0x300); MEM_W16(s + 0x18, 3);
                MEM_W16(s + 0x12, y);
                MEM_W32(s + 0x34, 0x8007A7D0u);
            }
            a = gcall_ra(0x800781F8u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x22);
                u32 p = MEM_R32(name);
                s32 len = 0;
                if (MEM_R16(p) != 0xFFFF) {
                    p += 2;
                    for (;;) {
                        len++;
                        const u32 c = MEM_R16(p);
                        p += 2;
                        if (c == 0xFFFF) break;
                        LOOP_POLL(0x80078248u);
                    }
                }
                MEM_W16(s + 0x10, (u32)(((0x4D - len * 14) / 2 + 0x32) << 4));
                MEM_W16(s + 0x12, y + 0x40);
                if (i == 3) MEM_W16(s + 0x12, y + 0x80);
                MEM_W16(s + 0x18, 2);
                MEM_W16(s + 0x24, i);
                MEM_W32(s + 0x34, 0x8007AACCu);
                MEM_W32(s + 0x30, MEM_R32(name));
            }
            if (i != 3) {
                a = gcall_ra(0x800782CCu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
                if (a != 0xFFFFFFFFu) {
                    const u32 s = OP_SPR(a);
                    MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x42);
                    MEM_W16(s + 0x10, i == 0 ? 0x400 : 0x4C0);
                    MEM_W16(s + 0x12, y + 0x140);
                    MEM_W16(s + 0x18, 2);
                    const u32 text = MEM_R32(0x8007FF84u + i * 4);
                    MEM_W32(s + 0x30, text);
                    MEM_W8(text, 0xFF);
                    MEM_W16(s + 0x26, 0xFFFF);
                    MEM_W16(s + 0x24, i);
                    MEM_W32(s + 0x34, 0x800792A0u);
                }
                a = gcall_ra(0x80078360u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
                if (a != 0xFFFFFFFFu) {
                    const u32 s = OP_SPR(a);
                    MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
                    gcall_ra(0x80078394u, 0x80071490u, s, 0x8007F7DCu, R[6], R[7]);
                    MEM_W16(s + 0x10, 0x7D0); MEM_W16(s + 0x18, 6);
                    MEM_W16(s + 0x12, y); MEM_W16(s + 0x24, i);
                    MEM_W32(s + 0x34, 0x80079478u);
                }
            }
            if (i == 0) {
                for (u32 k = 0; k < 2; k++) {
                    a = gcall_ra(0x800783CCu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
                    if (a != 0xFFFFFFFFu) {
                        const u32 s = OP_SPR(a);
                        MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
                        gcall_ra(0x80078400u, 0x80071490u, s, 0x8007F7A0u, R[6], R[7]);
                        MEM_W16(s + 8, 0x54); MEM_W16(s + 0x14, 0x45); MEM_W16(s + 0x16, 0x10); MEM_W16(s + 0xA, 0x10);
                        MEM_W16(s + 0x10, k ? 0xC70 : 0x810);
                        MEM_W16(s + 0x12, 0x380); MEM_W16(s + 0x18, 5);
                        const u32 x = MEM_R16(s + 0x10);
                        MEM_W32(s + 0x34, 0x8007952Cu);
                        const u32 v = MEM_R16(s + 6);
                        MEM_W16(s + 0x24, k);
                        MEM_W16(s + 0x26, (u32)((s32)(s16)x >> 4));
                        MEM_W16(s + 0x28, v);
                    }
                    /* the word's sprite notes the frame's (or the last one made, when none was) */
                    const u32 b = gcall_ra(0x80078470u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
                    if (b != 0xFFFFFFFFu) {
                        const u32 s = OP_SPR(b);
                        const u32 f = MEM_R16(s + 0x20);
                        MEM_W16(s + 0x12, 0x3C0); MEM_W16(s + 0x24, k); MEM_W16(s + 0x26, a);
                        MEM_W16(s + 0x20, f | 0x40);
                        if (k == 0) { MEM_W32(s + 0x30, 0x8007FD8Cu); MEM_W16(s + 0x28, 0xA0); }
                        else { MEM_W32(s + 0x30, 0x8007FD94u); MEM_W16(s + 0x28, 0x30); }
                        MEM_W16(s + 0x18, 4);
                        MEM_W32(s + 0x34, 0x80079640u);
                    }
                    if (k + 1 < 2) LOOP_POLL(0x800784ECu);
                }
            }
            if (i - 1 < 2) {
                a = gcall_ra(0x80078508u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
                if (a != 0xFFFFFFFFu) {
                    const u32 s = OP_SPR(a);
                    MEM_W16(s + 0xE, 1); MEM_W16(s + 0x12, y + 0x90); MEM_W16(s + 0x18, 5);
                    const u32 f = MEM_R16(s + 0x20);
                    MEM_W16(s + 0x24, i);
                    MEM_W32(s + 0x34, 0x800796FCu);
                    MEM_W16(s + 0x20, f | 0x20);
                }
            }
            if (i + 1 < 4) LOOP_POLL(0x80078564u);
        }
        for (u32 j = 0; j < 2; j++) {
            a = gcall_ra(0x80078588u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
                gcall_ra(0x800785BCu, 0x80071490u, s, 0x8007F750u, R[6], R[7]);
                if (j == 0) { const u32 x = MEM_R16(s + 4); MEM_W16(s + 0x10, 0x900); MEM_W16(s + 4, x + 0xA8); }
                else { const u32 x = MEM_R16(s + 4); MEM_W16(s + 0x10, 0xF00); MEM_W16(s + 4, x + 0xB6); }
                MEM_W16(s + 0x18, 5);
                MEM_W32(s + 0x34, 0x800798D8u);
                const u32 y = MEM_R16(s + 6), x = MEM_R16(s + 0x10);
                MEM_W16(s + 0x16, 0xE); MEM_W16(s + 0x14, 0xE); MEM_W16(s + 0xA, 0xE); MEM_W16(s + 8, 0xE);
                MEM_W16(s + 0x24, j);
                MEM_W16(s + 6, y + 0x1C);
                const u32 e = MEM_R16(s + 0xE);
                MEM_W16(s + 0x26, (u32)((s32)(s16)x >> 4));
                MEM_W16(s + 0x28, e);
            }
            a = gcall_ra(0x8007863Cu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x80078670u, 0x80071490u, s, 0x8007F7C8u, R[6], R[7]);
                if (j == 0) {
                    MEM_W16(s + 0x12, 0x280);
                    const u32 x = MEM_R16(s + 4), y = MEM_R16(s + 6);
                    MEM_W16(s + 4, x + 0xA8); MEM_W16(s + 6, y + 0x70);
                } else {
                    const u32 x = MEM_R16(s + 4);
                    MEM_W16(s + 0x12, 0xA80); MEM_W16(s + 4, x + 0x9A);
                }
                MEM_W16(s + 0x10, 0x200); MEM_W16(s + 0x18, 1);
                const u32 e = MEM_R16(s + 0xE);
                MEM_W16(s + 0x14, 0xE); MEM_W16(s + 8, 0xE); MEM_W16(s + 0x16, 0xE); MEM_W16(s + 0xA, 0xE);
                MEM_W32(s + 0x34, 0x8007A7D0u);
                MEM_W16(s + 0xE, e + 1);
            }
            a = gcall_ra(0x800786ECu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x80078720u, 0x80071490u, s, 0x8007F750u, R[6], R[7]);
                if (j == 0) { const u32 x = MEM_R16(s + 4); MEM_W16(s + 0x12, 0x290); MEM_W16(s + 4, x + 8); }
                else { const u32 x = MEM_R16(s + 4); MEM_W16(s + 0x12, 0xAD0); MEM_W16(s + 4, x + 0x10); }
                MEM_W16(s + 0x14, 8); MEM_W16(s + 8, 8); MEM_W16(s + 0x16, 8); MEM_W16(s + 0xA, 8);
                MEM_W16(s + 0x10, 0x180); MEM_W16(s + 0x18, 1);
                MEM_W32(s + 0x34, 0x8007A7F8u);
                const u32 y = MEM_R16(s + 6), e = MEM_R16(s + 0xE);
                MEM_W16(s + 6, y + 0xD0);
                MEM_W16(s + 0xE, e + 1);
            }
            if (j + 1 < 2) LOOP_POLL(0x8007879Cu);
        }
        if (MEM_R32(0x800824BCu) == 0x200000) gcall_ra(0x800787CCu, TR_TEXT_SET, 0x8007F8A0u, 0, 0x10, 0xB8);
        MEM_W32(0x80080634u, MEM_R32(0x80080634u) + 8);
        MEM_W32(OP_SUB, MEM_R32(OP_SUB) + 1);
        return;
    }
    if (sub == 1) {
        const u32 f = MEM_R32(0x80080634u) + 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f < 128) return;
        MEM_W32(0x80080634u, 0x80);
        MEM_W32(OP_SUB, 2);
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_RPT, 0x10);
        MEM_W32(OP_ROW, 0);
        MEM_W32(OP_SEL, 0);
        return;
    }
    if (sub == 2) {
        if (OP_PADTYPE != 0x200000) {
            u32 b = MEM_R32(0x800805CCu);
            b = (b & 0x1000) ? (b | 0x8000) : (b & 0xFFFF7FFFu);
            MEM_W32(0x800805CCu, b);
            b = MEM_R32(0x800805CCu);
            b = (b & 0x4000) ? (b | 0x2000) : (b & 0xFFFFDFFFu);
            MEM_W32(0x800805CCu, b);
        }
        if (TR_P(0x800788CCu, 0x7FF) && !TR_Q(0x800788ECu, 0x7FF)) goto leave;
        if (TR_P(0x80078908u, 0x800) || TR_P(0x80078924u, 0x40)) {
            const u32 c = MEM_R32(OP_CNT);
            if ((s32)c > 0) { MEM_W32(OP_CNT, c - 1); return; }
            MEM_W32(OP_CNT, MEM_R32(OP_RPT));
            if (TR_P(0x800789A0u, 0x800)) {
                const u32 s = MEM_R32(OP_SEL) - 1;
                MEM_W32(OP_SEL, s);
                if ((s32)s < 0) MEM_W32(OP_SEL, 3);
            } else {
                const u32 s = MEM_R32(OP_SEL) + 1;
                MEM_W32(OP_SEL, s);
                if (!((s32)s < 4)) MEM_W32(OP_SEL, 0);
            }
            op_tick(0x80078E64u);
            return;
        }
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_RPT, 0x10);
        MEM_W32(OP_ROW, 0);
        if (!TR_P(0x80078A38u, 0x20) || TR_Q(0x80078A58u, 0x20)) return;
        {
            const u32 sel = MEM_R32(OP_SEL);
            if (sel == 3) { LOOP_POLL(0x80078A6Cu); goto leave; }
            const u32 next = MEM_R32(OP_SUB) + 1;
            MEM_W32(OP_SLIDE, 0);
            MEM_W32(OP_ROW, 0);
            MEM_W32(OP_SUB, next);
            if (sel == 0) MEM_W32(OP_VAL, MEM_R32(0x800824E0u));
            else if (sel == 1) {
                MEM_W32(OP_VAL, MEM_R32(0x800824E4u));
                /* the music's volumes as they would be at 100 */
                const u32 idx = (u32)(s32)(s16)MEM_R16(0x80062E78u);
                if ((u32)(s32)(s16)MEM_R16(0x80062E70u + (idx << 1)) != 0xFFFFFFFFu)
                    gcall_ra(0x80078AFCu, 0x8001DEA0u, idx, 0, 0x800824F8u, 0x800824FAu);
                const u32 d = MEM_R32(0x800824E4u);
                rt_div((u32)(s32)(s16)MEM_R16(0x800824F8u) * 100, d);
                const u32 l = LO;
                rt_div((u32)(s32)(s16)MEM_R16(0x800824FAu) * 100, d);
                const u32 r = LO;
                MEM_W16(0x800824F8u, l);
                MEM_W16(0x800824FAu, r);
            } else {
                const u32 v = MEM_R32(0x800824E8u);
                MEM_W32(OP_VAL, v);
                MEM_W32(0x800824B4u, v);
            }
        }
        gcall_ra(0x80078E64u, TR_SOUND, 0, 2, 0x7F, 0x7F);
        return;
    leave:
        MEM_W32(OP_SEL, 3);
        MEM_W32(OP_SUB, 4);
        gcall_ra(0x80078964u, TR_SOUND, 0, 3, 0x7F, 0x7F);
        return;
    }
    if (sub != 3) {
        const u32 f = MEM_R32(0x80080634u) - 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f > 0) return;
        MEM_W32(0x80080634u, 0);
        gcall_ra(0x8007925Cu, 0x80071528u, R[4], R[5], R[6], R[7]);
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_SUB, 0);
        MEM_W32(0x80082478u, 1);
        return;
    }
    /* the value: the slide's distance is negative on the way back */
    const u32 sl = MEM_R32(OP_SLIDE);
    if ((s32)sl < 0) {
        const u32 wait = MEM_R32(OP_ROW);
        u32 d = 0u - sl;
        MEM_W32(OP_SLIDE, d);
        if (wait != 0) MEM_W32(OP_ROW, wait - 1);
        else {
            d -= 0x40;
            MEM_W32(OP_SLIDE, d);
            if (!((s32)d > 0)) {
                MEM_W32(OP_CNT, 0);
                MEM_W32(OP_SLIDE, 0);
                MEM_W32(OP_SUB, 2);
                MEM_W32(OP_RPT, 0x10);
                MEM_W32(OP_ROW, 1);
            }
        }
        MEM_W32(OP_SLIDE, 0u - MEM_R32(OP_SLIDE));
        return;
    }
    if ((s32)sl < 147) {
        MEM_W32(OP_SLIDE, sl + 0x40);
        if (!((s32)(sl + 0x40) < 147)) MEM_W32(OP_SLIDE, 0x93);
        return;
    }
    if (TR_P(0x80078C30u, 0x7FF) && !TR_Q(0x80078C50u, 0x7FF)) {
        const u32 sel = MEM_R32(OP_SEL);
        if (sel == 2) {
            const u32 v = MEM_R32(0x800824B4u);
            MEM_W32(0x800824E8u, v);
            MEM_W32(0x8008061Cu, v);
        } else if (sel == 1) op_music_volume(MEM_R32(0x800824E4u), 0x80078D38u);
        gcall_ra(0x80078D50u, TR_SOUND, 0, 3, 0x7F, 0x7F);
        op_value_leave();
        return;
    }
    {
        const u32 wait = MEM_R32(OP_ROW);
        if (wait != 0) MEM_W32(OP_ROW, wait - 1);
    }
    if (MEM_R32(OP_SEL) == 0) {
        if (TR_P(0x80078DBCu, 0x800) || TR_P(0x80078DD8u, 0x40)) {
            const u32 c = MEM_R32(OP_CNT);
            if (c != 0) { MEM_W32(OP_CNT, c - 1); return; }
            const u32 r = MEM_R32(OP_RPT);
            MEM_W32(OP_CNT, r);
            MEM_W32(OP_RPT, r - 1);
            if ((s32)(r - 1) < 0) MEM_W32(OP_RPT, 0);
            MEM_W32(OP_VAL, MEM_R32(OP_VAL) ^ 1);
            op_tick(0x80078E64u);
            return;
        }
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_RPT, 0x10);
        if (!TR_P(0x80078E90u, 0x20) || TR_Q(0x80078EB0u, 0x20)) return;
        const u32 v = MEM_R32(OP_VAL);
        MEM_W32(0x800824E0u, v);
        if (v == 0) {
            gcall_ra(0x80078ED4u, 0x80024048u, R[4], R[5], R[6], R[7]);
            MEM_W8(0x80062D35u, 1);
            MEM_W8(0x800824FCu, 0x7F); MEM_W8(0x800824FDu, 0); MEM_W8(0x800824FEu, 0x7F); MEM_W8(0x800824FFu, 0);
        } else {
            gcall_ra(0x80078F08u, 0x80024038u, R[4], R[5], R[6], R[7]);
            MEM_W8(0x80062D35u, 0);
            const s32 on = (s32)(s16)gcall_ra(0x80078F14u, 0x80012DD0u, R[4], R[5], R[6], R[7]);
            for (u32 k = 0; k < 3; k++) {
                if ((on >> k) & 1) gcall_ra(0x80078F38u, 0x80012A48u, k, R[5], R[6], R[7]);
                if (k + 1 < 3) LOOP_POLL(0x80078F40u);
            }
            MEM_W8(0x800824FCu, 0x3F); MEM_W8(0x800824FDu, 0x3F); MEM_W8(0x800824FEu, 0x3F); MEM_W8(0x800824FFu, 0x3F);
        }
        gcall_ra(0x80078F70u, 0x800269A0u, 0x800824FCu, R[5], R[6], R[7]);
        MEM_W32(OP_ROW, 4);
        MEM_W32(0x8008249Cu, MEM_R32(OP_VAL));
        LOOP_POLL(0x80078F98u);
        gcall_ra(0x80078D50u, TR_SOUND, 0, 2, 0x7F, 0x7F);
        op_value_leave();
        return;
    }
    if (TR_P(0x80078FB4u, 0x800) || TR_P(0x80078FD0u, 0x40)) {
        const u32 old = MEM_R32(OP_VAL);
        const u32 c = MEM_R32(OP_CNT);
        if (c != 0) MEM_W32(OP_CNT, c - 1);
        else {
            const u32 r = MEM_R32(OP_RPT);
            MEM_W32(OP_CNT, r);
            MEM_W32(OP_RPT, r - 1);
            if ((s32)(r - 1) < 0) MEM_W32(OP_RPT, 0);
            if (TR_P(0x8007902Cu, 0x800)) {
                const u32 v = MEM_R32(OP_VAL) + 1;
                MEM_W32(OP_VAL, v);
                if (!((s32)v < 101)) MEM_W32(OP_VAL, 100);
            } else {
                const u32 v = MEM_R32(OP_VAL) - 1;
                MEM_W32(OP_VAL, v);
                if ((s32)v < 0) MEM_W32(OP_VAL, 0);
            }
            /* (the tick's frame test is the other way round here) */
            if (old != MEM_R32(OP_VAL) && (!((s32)MEM_R32(OP_RPT) < 2) || !(MEM_R32(0x800824B8u) & 1)))
                gcall_ra(0x800790C8u, TR_SOUND, 0, 1, 0x7F, 0x7F);
        }
        if (MEM_R32(OP_SEL) == 2) { MEM_W32(0x8008061Cu, MEM_R32(OP_VAL)); return; }
        const u32 now = MEM_R32(OP_VAL);
        if (old != now) op_music_volume(now, 0x80079194u);
        return;
    }
    MEM_W32(OP_CNT, 0);
    MEM_W32(OP_RPT, 8);
    if (!TR_P(0x800791BCu, 0x20) || TR_Q(0x800791DCu, 0x20)) return;
    MEM_W32(MEM_R32(0x8007FF90u + (MEM_R32(OP_SEL) << 2)), MEM_R32(OP_VAL));
    gcall_ra(0x8007921Cu, TR_SOUND, 0, 2, 0x7F, 0x7F);
    if (MEM_R32(OP_SEL) != 1) LOOP_POLL(0x80079224u);
    else { MEM_W16(0x80062DB4u, MEM_R16(0x800824E4u)); LOOP_POLL(0x80079238u); }
    op_value_leave();
}

/* 80075274: the options' MONITOR page: picture set 2 (file 0x26) and one
 * sprite of text (0x8007F868, handler 0x8007A868); it fades in, waits
 * for choose or back (sound 3), and fades out to the screen's step 1. */
void n_title_OptionsMonitor(void) {
    FRAME(0x30);
    MEM_W32(sp + 0x18, R[16]);
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x20, R[18]);
    MEM_W32(sp + 0x1C, R[17]);
    const u32 sub = MEM_R32(OP_SUB);
    if (sub == 0) {
        const u32 n = MEM_R32(OP_CNT) + 1;
        MEM_W32(OP_CNT, n);
        if (n != 3) return;
        op_pictures_d(sp, 2, 0x26, 0x800752F4u, 0x40);
        MEM_W32(OP_PIC, 0);
        const u32 a = gcall_ra(0x8007534Cu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
        if (a != 0xFFFFFFFFu) {
            const u32 s = OP_SPR(a);
            MEM_W32(s + 0x30, 0x8007F868u);
            MEM_W16(s + 0x12, 0xC80); MEM_W16(s + 0x10, 0xF40); MEM_W16(s + 0xE, 1); MEM_W16(s + 0x18, 1);
            const u32 f = MEM_R16(s + 0x20);
            MEM_W32(s + 0x34, 0x8007A868u);
            MEM_W16(s + 0x20, f | 0x22);
        }
        MEM_W32(0x80080634u, MEM_R32(0x80080634u) + 8);
        MEM_W32(OP_SUB, MEM_R32(OP_SUB) + 1);
    } else if (sub == 1) {
        const u32 f = MEM_R32(0x80080634u) + 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f < 128) return;
        MEM_W32(0x80080634u, 0x80);
        MEM_W32(OP_SUB, 2);
    } else if (sub == 2) {
        if (!(TR_P(0x80075430u, 0x20) && !TR_Q(0x80075450u, 0x20))
            && !(TR_P(0x8007546Cu, 0x7FF) && !TR_Q(0x8007548Cu, 0x7FF))) return;
        gcall_ra(0x800754A8u, TR_SOUND, 0, 3, 0x7F, 0x7F);
        MEM_W32(OP_SUB, MEM_R32(OP_SUB) + 1);
    } else {
        const u32 f = MEM_R32(0x80080634u) - 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f > 0) return;
        MEM_W32(0x80082478u, 1);
        MEM_W32(0x80080634u, 0);
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_SUB, 0);
    }
}

/* the card slots' choice, shared by the load screen (b 0x800823A8) and
 * the save screen (b 0x80082548): b: the two slots' counts of checks
 * with a card in, b+8 their states (2: nothing to choose there), b+0x10
 * the states shown, cur the cursor (0, 1, or 2 for "back"). */
/* the cursor up a row, past a slot in state 2, wrapping to "back" */
static void slot_up(u32 state, u32 cur) {
    const u32 c = MEM_R32(cur);
    const u32 n = c - 1;
    MEM_W32(cur, n);
    if ((s32)n >= 0 && MEM_R32(state + (n << 2)) == 2) MEM_W32(cur, c - 2);
    if ((s32)MEM_R32(cur) < 0) MEM_W32(cur, 2);
}
static void slot_down(u32 state, u32 cur) {
    const u32 n = MEM_R32(cur) + 1;
    MEM_W32(cur, n);
    if (!((s32)n < 3)) MEM_W32(cur, 0);
    const u32 c = MEM_R32(cur);
    if ((s32)c < 2 && MEM_R32(state + (c << 2)) == 2) MEM_W32(cur, c + 1);
}

/* 80071E90: the load screen's slot choice (step 0x80080ED8; the screen's
 * step 0x80082474). First frame: the cursor on the slot used last (bit 0
 * of 0x800823C4), the text (0x8007F6C4) and the slots' lines. Then,
 * every eighth frame (0x80080630), one slot's card is looked for, the
 * slots in turn (state 2 from the second look with a card in, 0 with
 * none): both in goes to step 3, one in to step 6 with it chosen, and
 * the lines are drawn again when the cards have gone. Back (not while it
 * is still held from before, 0x80080EDC), or choose on "back": step 4,
 * sound 3; up/down moves the cursor (sound 1); choose on a slot: step 6
 * (sound 2), the slot to 0x800823C4. */
void n_title_LoadSlots(void) {
    menu_mouse_slots();
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    if (MEM_R32(0x80080ED8u) == 0) {
        MEM_W32(0x800823CCu, (MEM_R32(0x800823C4u) & 1) ? 1 : 0);
        gcall_ra(0x80071EF0u, TR_TEXT_SET, MEM_R32(0x8007F6C4u), 0, 0x30, 0x35);
        MEM_W32(0x800823A4u, 0x10);
        gcall_ra(0x80071F10u, TR_TEXT_CURSOR, MEM_R32(0x800823CCu), 0, 0, R[7]);
        R[16] = TR_HI; R[17] = 0x800823B0u;
        gcall_ra(0x80071F28u, 0x800716E0u, MEM_R32(0x800823B0u), MEM_R32(0x800823B4u), 0, R[7]);
        MEM_W32(0x80080EDCu, 1);
        MEM_W32(0x800823F0u, 1);
        MEM_W32(0x800823ACu, 0);
        MEM_W32(0x800823A8u, 0);
        MEM_W32(0x800823C4u, MEM_R32(0x800823C4u) & 0x7FFFFFFFu);
        MEM_W32(0x80080ED8u, MEM_R32(0x80080ED8u) + 1);
        MEM_W32(0x800823B8u, MEM_R32(0x800823B0u));
        MEM_W32(0x800823BCu, MEM_R32(0x800823B4u));
        V0 = 0x800823B8u;
        goto out;
    }
    {
        const u32 t = MEM_R32(0x80080630u);
        if ((t & 7) == 0) {
            const u32 k = (t & 8) ? 1 : 0;
            if (gcall_ra(k ? 0x80072004u : 0x80071FBCu, 0x8007E570u, k, R[5], R[6], R[7]) != 0) {
                const u32 n = MEM_R32(0x800823A8u + k * 4);
                if ((s32)n > 0) MEM_W32(0x800823B0u + k * 4, 2);
                MEM_W32(0x800823A8u + k * 4, n + 1);
            } else {
                MEM_W32(0x800823B0u + k * 4, 0);
                MEM_W32(0x800823A8u + k * 4, 0);
            }
            R[17] = TR_HI; R[16] = 0x800823B0u;
            if (MEM_R32(0x800823B0u) != 0) {
                if (MEM_R32(0x800823B4u) != 0) {
                    MEM_W32(0x80082474u, 3);
                    MEM_W32(0x80080ED8u, 0);
                    MEM_W32(0x800823F8u, 0);
                    V0 = MEM_R32(0x800823C4u) & 0x7FFFFFFFu;
                    MEM_W32(0x800823C8u, MEM_R32(0x8007F6C0u));
                    MEM_W32(0x800823C4u, V0);
                    goto out;
                }
                MEM_W32(0x800823CCu, 1);
                goto chosen;
            }
            if (MEM_R32(0x800823B4u) != 0) { MEM_W32(0x800823CCu, 0); goto chosen; }
            if (MEM_R32(0x800823B8u) != 0 || MEM_R32(0x800823BCu) != 0) {
                const u32 c = MEM_R32(0x800823CCu);
                MEM_W32(0x800823B8u, 0);
                MEM_W32(0x800823BCu, 0);
                gcall_ra(0x8007211Cu, TR_TEXT_CURSOR, c, 0, 0, R[7]);
                gcall_ra(0x8007212Cu, 0x800716E0u, MEM_R32(0x800823B0u), MEM_R32(0x800823B4u), 0, R[7]);
            }
        }
    }
    if (TR_P(0x80072144u, 0x7FF) && !TR_Q(0x80072164u, 0x7FF)) {
        R[17] = TR_HI;
        if (MEM_R32(0x80080EDCu) == 0) goto back;
        R[16] = TR_HI;
    } else {
        MEM_W32(0x80080EDCu, 0);
        R[17] = TR_HI; R[16] = TR_HI;
    }
    if (!(TR_P(0x800721A8u, 0x800) && TR_P(0x800721C4u, 0x40))) MEM_W32(0x800823F0u, 0);
    R[16] = TR_HI;
    R[17] = MEM_R32(0x800823CCu);
    {
        const u32 old = R[17];
        if (TR_P(0x800721F8u, 0x800) && !TR_Q(0x80072218u, 0x800)) {
            gcall_ra(0x80072238u, TR_SOUND, 0, 1, 0x7F, 0x7F);
            slot_up(0x800823B0u, 0x800823CCu);
        } else if (TR_P(0x800722ACu, 0x40) && !TR_Q(0x800722CCu, 0x40)) {
            gcall_ra(0x800722ECu, TR_SOUND, 0, 1, 0x7F, 0x7F);
            slot_down(0x800823B0u, 0x800823CCu);
        }
        const u32 now = MEM_R32(0x800823CCu);
        if (now != old) gcall_ra(0x80072364u, TR_TEXT_CURSOR, now, 0, 0, R[7]);
    }
    V0 = gcall_ra(0x8007237Cu, TR_PRESSED, TR_CUR, MEM_R32(0x80080608u), 0x20, R[7]) << 16;
    if (V0 == 0) { V0 = TR_HI; goto out; }
    V0 = gcall_ra(0x8007239Cu, TR_PRESSED, TR_OLD, MEM_R32(0x800805C0u), 0x20, R[7]) << 16;
    if (V0 != 0) goto out;
    if (!((s32)MEM_R32(0x800823CCu) < 2)) goto back;
    gcall_ra(0x800723CCu, TR_SOUND, 0, 2, 0x7F, 0x7F);
chosen:
    MEM_W32(0x80082474u, 6);
    MEM_W32(0x80080ED8u, 0);
    MEM_W32(0x800823C4u, MEM_R32(0x800823CCu));
    V0 = TR_HI;
    goto out;
back:
    gcall_ra(0x80072408u, TR_SOUND, 0, 3, 0x7F, 0x7F);
    MEM_W32(0x80082474u, 4);
    MEM_W32(0x80080ED8u, 0);
    V0 = TR_HI;
out:
    R[16] = s0; R[17] = s1;
}

/* 8007BADC: the save screen's slot choice (step 0x80082538; the screen's
 * step 0x80082534), as the load screen's: the text 0x80080064, the
 * slots' lines drawn by 0x8007ED38; every eighth frame (0x8008253C) one
 * slot's card is looked for (state 2 from the second look with a card
 * in): both in state 2 goes to step 4 with the message 0x80080030, one
 * to step 3 with the cursor on the other. Back, or choose on "back":
 * step 5 (sound 3) - and the frame goes on; choose on a slot: step 3
 * (sound 2); up/down moves the cursor (sound 1); 0x800825A0 is cleared
 * once neither direction is down. */
void n_title_SaveSlots(void) {
    menu_mouse_slots();
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    MEM_W32(sp + 0x18, s0); R[16] = TR_HI;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W32(sp + 0x20, s2);
    MEM_W32(sp + 0x1C, s1);
    if (MEM_R32(0x80082538u) == 0) {
        gcall_ra(0x8007BB14u, TR_TEXT_SET, 0x80080064u, 0, 0x30, 0x35);
        MEM_W32(0x800823A4u, 0x10);
        gcall_ra(0x8007BB24u, 0x8007ED38u, R[4], R[5], R[6], R[7]);
        MEM_W32(0x800825A0u, 1);
        MEM_W32(0x8008254Cu, 0);
        MEM_W32(0x80082548u, 0);
        MEM_W32(0x80082538u, MEM_R32(0x80082538u) + 1);
        V0 = 0x80082548u;
        goto out;
    }
    R[17] = 0x80082550u;
    {
        const u32 old0 = MEM_R32(0x80082550u), old1 = MEM_R32(0x80082554u);
        const u32 t = MEM_R32(0x8008253Cu) + 1;
        MEM_W32(sp + 0x10, old0);
        R[18] = MEM_R32(0x80082558u);
        MEM_W32(sp + 0x14, old1);
        MEM_W32(0x8008253Cu, t);
        if ((t & 7) == 0) {
            const u32 k = (t & 8) ? 1 : 0;
            if (gcall_ra(k ? 0x8007BBDCu : 0x8007BB9Cu, 0x8007E594u, k ? 0x10 : 0, R[5], R[6], R[7]) != 0) {
                const u32 n = MEM_R32(0x80082548u + k * 4);
                if ((s32)n > 0) MEM_W32(0x80082550u + k * 4, 2);
                MEM_W32(0x80082548u + k * 4, n + 1);
            } else {
                MEM_W32(0x80082550u + k * 4, 0);
                MEM_W32(0x80082548u + k * 4, 0);
            }
            const u32 a = MEM_R32(0x80082550u), b = MEM_R32(0x80082554u);
            if (a == 2) {
                if (b == 2) {
                    MEM_W32(0x8008257Cu, 0x80080030u);
                    MEM_W32(0x80082534u, 4);
                    goto leave;
                }
                MEM_W32(0x80082558u, 1);
                goto step3;
            }
            if (b == 2) { MEM_W32(0x80082558u, 0); goto step3; }
            if (!(old0 == a && old1 == b)) gcall_ra(0x8007BCA8u, 0x8007ED38u, R[4], R[5], R[6], R[7]);
        }
    }
    if (SVP(0x8007BCB8u, 0x7FF) && !SVQ(0x8007BCD0u, 0x7FF)) goto back;
    if (SVP(0x8007BCE8u, 0x20) && !SVQ(0x8007BD00u, 0x20)) {
        if ((s32)MEM_R32(0x80082558u) < 2) {
            gcall_ra(0x8007BD34u, TR_SOUND, 0, 2, 0x7F, 0x7F);
        step3:
            MEM_W32(0x80082534u, 3);
        leave:
            MEM_W32(0x80082538u, 0);
            V0 = TR_HI;
            goto out;
        }
    back:
        gcall_ra(0x8007BD5Cu, TR_SOUND, 0, 3, 0x7F, 0x7F);
        MEM_W32(0x80082534u, 5);
        MEM_W32(0x80082538u, 0);
    }
    if (SVP(0x8007BD80u, 0x800) && !SVQ(0x8007BD98u, 0x800)) {
        gcall_ra(0x8007BDB8u, TR_SOUND, 0, 1, 0x7F, 0x7F);
        slot_up(0x80082550u, 0x80082558u);
    }
    if (SVP(0x8007BE20u, 0x40) && !SVQ(0x8007BE38u, 0x40)) {
        gcall_ra(0x8007BE58u, TR_SOUND, 0, 1, 0x7F, 0x7F);
        slot_down(0x80082550u, 0x80082558u);
    }
    if (MEM_R32(0x80082558u) != R[18]) gcall_ra(0x8007BED0u, 0x8007ED38u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x8007BEDCu, 0x8007D590u, TR_CUR, 0x800, R[6], R[7]) << 16;
    if (V0 != 0) goto out;
    V0 = TR_HI;
    if ((gcall_ra(0x8007BEF4u, 0x8007D590u, TR_CUR, 0x40, R[6], R[7]) << 16) == 0) MEM_W32(0x800825A0u, 0);
    V0 = TR_HI;
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* a held direction on a two-way choice: 1 when it counts this frame, the
 * repeat a frame shorter each time */
static int op_repeat_faster(int positive_only) {
    const u32 c = MEM_R32(OP_CNT);
    if (positive_only ? (s32)c > 0 : c != 0) { MEM_W32(OP_CNT, c - 1); return 0; }
    const u32 r = MEM_R32(OP_RPT);
    MEM_W32(OP_CNT, r);
    MEM_W32(OP_RPT, r - 1);
    if ((s32)(r - 1) < 0) MEM_W32(OP_RPT, 0);
    return 1;
}

/* 80079A44: the options' vibration page (0x80062DA4: on). Setting up
 * (from the third frame): picture set 6, the heading, two rows (the
 * choice and "back") of a bar and a label, the value's text and its
 * arrow, the two choices' frames, words and marks. Running (0x8008247C):
 * 1 fades in; 2 the two rows (a direction flips the row; choose on the
 * first opens the value, on the second leaves; back leaves); 3 the value
 * (the row slides out to 147 and back; a direction flips it, choose
 * stores it and switches the pad's motors, with two short pulses when
 * on); 4 fades out to the screen's step 1. */
void n_title_OptionsVibration(void) {
    FRAME(0x40);
    MEM_W32(sp + 0x1C, R[17]);
    MEM_W32(sp + 0x18, R[16]);
    MEM_W32(sp + 0x3C, R[31]);
    MEM_W32(sp + 0x38, R[30]);
    MEM_W32(sp + 0x34, R[23]);
    MEM_W32(sp + 0x30, R[22]);
    MEM_W32(sp + 0x2C, R[21]);
    MEM_W32(sp + 0x28, R[20]);
    MEM_W32(sp + 0x24, R[19]);
    MEM_W32(sp + 0x20, R[18]);
    const u32 sub = MEM_R32(OP_SUB);
    if (sub == 0) {
        const u32 n = MEM_R32(OP_CNT) + 1;
        MEM_W32(OP_CNT, n);
        if ((s32)n < 3) return;
        op_pictures_d(sp, 6, 0x2A, 0x80079AD8u, 0x40);
        u32 a = gcall_ra(0x80079B2Cu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
        if (a != 0xFFFFFFFFu) {
            const u32 s = OP_SPR(a);
            MEM_W16(s + 0x10, 0x680); MEM_W16(s + 0x12, 0x200); MEM_W16(s + 0x18, 1);
            MEM_W32(s + 0x30, 0x8007FD20u);
            const u32 f = MEM_R16(s + 0x20);
            MEM_W32(s + 0x34, 0x8007A7D0u);
            MEM_W16(s + 0x20, f | 0x22);
        }
        for (u32 i = 0; i < 2; i++) {
            a = gcall_ra(0x80079BBCu, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x80079BF0u, 0x80071490u, s, 0x8007F7DCu, R[6], R[7]);
                MEM_W16(s + 8, 0x4D); MEM_W16(s + 0x14, 0x51); MEM_W16(s + 0x10, 0x300);
                MEM_W16(s + 0x12, 0x500 + i * 0x200);
                MEM_W16(s + 0x18, 3);
                MEM_W32(s + 0x34, 0x8007A7D0u);
            }
            a = gcall_ra(0x80079C20u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 0x10, i == 0 ? 0x340 : 0x3C0);
                MEM_W16(s + 0x20, f | (i == 0 ? 0x42 : 0x22));
                MEM_W16(s + 0x18, 2);
                MEM_W16(s + 0x12, 0x580 + i * 0x200);
                MEM_W16(s + 0x24, i);
                MEM_W32(s + 0x34, 0x8007AACCu);
                MEM_W32(s + 0x30, MEM_R32(0x8007FDB8u + i * 4));
            }
            if (i + 1 < 2) LOOP_POLL(0x80079C98u);
        }
        a = gcall_ra(0x80079CA8u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
        if (a != 0xFFFFFFFFu) {
            const u32 s = OP_SPR(a);
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 0x42);
            MEM_W16(s + 0x10, MEM_R32(0x80062DA4u) != 0 ? 0x500 : 0x4C0);
            MEM_W16(s + 0x12, 0x640); MEM_W16(s + 0x18, 2);
            MEM_W32(s + 0x34, 0x8007AB20u);
            MEM_W32(s + 0x30, MEM_R32(0x8007FDC4u + (MEM_R32(0x80062DA4u) << 2)));
        }
        a = gcall_ra(0x80079D38u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
        if (a != 0xFFFFFFFFu) {
            const u32 s = OP_SPR(a);
            MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
            gcall_ra(0x80079D78u, 0x80071490u, s, 0x8007F7DCu, R[6], R[7]);
            MEM_W16(s + 0x10, 0x810); MEM_W16(s + 0x12, 0x500); MEM_W16(s + 0x18, 6);
            MEM_W32(s + 0x34, 0x8007ABC8u);
        }
        for (u32 k = 0; k < 2; k++) {
            a = gcall_ra(0x80079DB4u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 4);
                gcall_ra(0x80079DE8u, 0x80071490u, s, 0x8007F7A0u, R[6], R[7]);
                MEM_W16(s + 8, 0x54); MEM_W16(s + 0x14, 0x45); MEM_W16(s + 0x16, 0x10); MEM_W16(s + 0xA, 0x10);
                MEM_W16(s + 0x10, k ? 0xCF0 : 0x890);
                MEM_W16(s + 0x12, 0x580); MEM_W16(s + 0x18, 5);
                const u32 x = MEM_R16(s + 0x10);
                MEM_W32(s + 0x34, 0x8007A53Cu);
                const u32 v = MEM_R16(s + 6);
                MEM_W16(s + 0x24, k);
                MEM_W16(s + 0x26, (u32)((s32)(s16)x >> 4));
                MEM_W16(s + 0x28, v);
            }
            const u32 b = gcall_ra(0x80079E58u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (b != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(b);
                const u32 f = MEM_R16(s + 0x20);
                MEM_W16(s + 0x24, k); MEM_W16(s + 0x26, a);
                MEM_W16(s + 0x20, f | 0x40);
                if (k == 0) { MEM_W32(s + 0x30, 0x8007FDC0u); MEM_W16(s + 0x28, 0x1A0); }
                else { MEM_W32(s + 0x30, 0x8007FDA0u); MEM_W16(s + 0x28, 0x160); }
                MEM_W16(s + 0x12, 0x5C0); MEM_W16(s + 0x18, 4);
                MEM_W32(s + 0x34, 0x8007A654u);
            }
            a = gcall_ra(0x80079ED4u, 0x8006FB00u, R[4], R[5], R[6], R[7]);
            if (a != 0xFFFFFFFFu) {
                const u32 s = OP_SPR(a);
                MEM_W16(s + 0x20, MEM_R16(s + 0x20) | 6);
                gcall_ra(0x80079F08u, 0x80071490u, s, 0x8007F7C8u, R[6], R[7]);
                if (k == 0) {
                    MEM_W16(s + 0x12, 0x460);
                    const u32 x = MEM_R16(s + 4), y = MEM_R16(s + 6);
                    MEM_W16(s + 4, x + 0xA8); MEM_W16(s + 6, y + 0x70);
                } else {
                    const u32 x = MEM_R16(s + 4);
                    MEM_W16(s + 0x12, 0x8C0); MEM_W16(s + 4, x + 0x9A);
                }
                MEM_W16(s + 0x14, 0xE); MEM_W16(s + 8, 0xE); MEM_W16(s + 0x16, 0xE); MEM_W16(s + 0xA, 0xE);
                MEM_W16(s + 0x10, 0x200); MEM_W16(s + 0x18, 1);
                const u32 e = MEM_R16(s + 0xE);
                MEM_W32(s + 0x34, 0x8007A7D0u);
                MEM_W16(s + 0xE, e + 1);
            }
            if (k + 1 < 2) LOOP_POLL(0x80079F88u);
        }
        if (MEM_R32(0x800824BCu) == 0x200000) gcall_ra(0x80079FB8u, TR_TEXT_SET, 0x8007F8A0u, 0, 0x10, 0xB8);
        MEM_W32(OP_SEL, 0);
        MEM_W32(0x80080634u, MEM_R32(0x80080634u) + 8);
        MEM_W32(OP_SUB, MEM_R32(OP_SUB) + 1);
        return;
    }
    if (sub == 1) {
        const u32 f = MEM_R32(0x80080634u) + 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f < 128) return;
        MEM_W32(OP_SUB, 2);
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_RPT, 0x10);
        MEM_W32(OP_SLIDE, 0);
        MEM_W32(OP_ROW, 0);
        return;
    }
    if (sub == 2) {
        if (OP_PADTYPE != 0x200000) {
            u32 b = MEM_R32(0x800805CCu);
            b = (b & 0x1000) ? (b | 0x8000) : (b & 0xFFFF7FFFu);
            MEM_W32(0x800805CCu, b);
            b = MEM_R32(0x800805CCu);
            b = (b & 0x4000) ? (b | 0x2000) : (b & 0xFFFFDFFFu);
            MEM_W32(0x800805CCu, b);
        }
        if (TR_P(0x8007A0B8u, 0x800) || TR_P(0x8007A0D4u, 0x40)) {
            if (!op_repeat_faster(1)) return;
            MEM_W32(OP_SEL, MEM_R32(OP_SEL) ^ 1);
            op_tick(0x8007A3F0u);
            return;
        }
        if (TR_P(0x8007A13Cu, 0x7FF) && !TR_Q(0x8007A15Cu, 0x7FF)) goto leave;
        if (TR_P(0x8007A178u, 0x20) && !TR_Q(0x8007A198u, 0x20)) {
            if (MEM_R32(OP_SEL) != 0) goto leave;
            MEM_W32(OP_ROW, 0);
            MEM_W32(OP_VAL, MEM_R32(0x80062DA4u));
            MEM_W32(OP_SUB, MEM_R32(OP_SUB) + 1);
            gcall_ra(0x8007A1F0u, TR_SOUND, 0, 2, 0x7F, 0x7F);
        }
        goto rest;
    leave:
        MEM_W32(OP_SEL, 1);
        gcall_ra(0x8007A214u, TR_SOUND, 0, 3, 0x7F, 0x7F);
        MEM_W32(OP_SUB, 4);
        goto rest;
    }
    if (sub != 3) {
        const u32 f = MEM_R32(0x80080634u) - 8;
        MEM_W32(0x80080634u, f);
        if ((s32)f > 0) return;
        MEM_W32(0x80080634u, 0);
        gcall_ra(0x8007A4F8u, 0x80071528u, R[4], R[5], R[6], R[7]);
        MEM_W32(OP_CNT, 0);
        MEM_W32(OP_SUB, 0);
        MEM_W32(0x80082478u, 1);
        return;
    }
    {
        const u32 sl = MEM_R32(OP_SLIDE);
        if ((s32)sl < 0) {
            const u32 wait = MEM_R32(OP_ROW);
            u32 d = 0u - sl;
            MEM_W32(OP_SLIDE, d);
            if (wait != 0) MEM_W32(OP_ROW, wait - 1);
            else {
                d -= 0x40;
                MEM_W32(OP_SLIDE, d);
                if (!((s32)d > 0)) {
                    MEM_W32(OP_CNT, 0);
                    MEM_W32(OP_SLIDE, 0);
                    MEM_W32(OP_SUB, 2);
                    MEM_W32(OP_RPT, 0x10);
                    MEM_W32(OP_ROW, 1);
                }
            }
            MEM_W32(OP_SLIDE, 0u - MEM_R32(OP_SLIDE));
            return;
        }
        if ((s32)sl < 147) {
            MEM_W32(OP_SLIDE, sl + 0x40);
            if (!((s32)(sl + 0x40) < 147)) MEM_W32(OP_SLIDE, 0x93);
            return;
        }
    }
    if (TR_P(0x8007A2DCu, 0x7FF) && !TR_Q(0x8007A2FCu, 0x7FF)) {
        MEM_W32(OP_SLIDE, 0u - MEM_R32(OP_SLIDE));
        gcall_ra(0x8007A328u, TR_SOUND, 0, 3, 0x7F, 0x7F);
        return;
    }
    if (TR_P(0x8007A348u, 0x800) || TR_P(0x8007A364u, 0x40)) {
        if (!op_repeat_faster(0)) return;
        MEM_W32(OP_VAL, MEM_R32(OP_VAL) ^ 1);
        op_tick(0x8007A3F0u);
        return;
    }
    if (TR_P(0x8007A408u, 0x20) && !TR_Q(0x8007A428u, 0x20)) {
        MEM_W32(OP_ROW, 4);
        MEM_W32(0x80062DA4u, MEM_R32(OP_VAL));
        MEM_W32(OP_SLIDE, 0u - MEM_R32(OP_SLIDE));
        gcall_ra(0x8007A474u, TR_SOUND, 0, 2, 0x7F, 0x7F);
        if (MEM_R32(0x80062DA4u) != 0) {
            gcall_ra(0x8007A48Cu, 0x8001367Cu, 0, R[5], R[6], R[7]);
            gcall_ra(0x8007A4A0u, 0x800135A8u, 0, 0, 8, 0xFF);
            gcall_ra(0x8007A4B4u, 0x800135A8u, 0, 1, 8, 0xFF);
        } else gcall_ra(0x8007A4C4u, 0x80013698u, 0, R[5], R[6], R[7]);
    }
rest:
    MEM_W32(OP_CNT, 0);
    MEM_W32(OP_RPT, 0x10);
}

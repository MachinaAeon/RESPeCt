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

/* 8006F44C: all of VRAM (1024x512) cleared to black (ClearImage, queued) */
void n_tl_8006F44C(void) {
    FRAME(0x20);
    MEM_W16(sp + 0x14, 0x400);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W16(sp + 0x10, 0);
    MEM_W16(sp + 0x12, 0);
    MEM_W16(sp + 0x16, 0x200);
    V0 = gcall_ra(0x8006F480u, 0x800354F8u, sp + 0x10, 0, 0, 0x80);
}
/* 8007C4C4 / 8007C50C: byte +0xD of each of an object's parts (count
 * +0x1D0, list +0x1D4) set to 0 / 0x10 */
static void tl_parts_set(u32 val, u32 pc) {
    V0 = (u32)(s32)(s16)MEM_R16(A0 + 0x1D0);
    R[5] = 0;
    if ((s32)V0 <= 0) return;
    R[7] = val;
    R[6] = V0;
    for (;;) {
        V0 = A0 + (u32)((s32)(R[5] << 16) >> 14);
        R[3] = R[5] + 1;
        R[5] = R[3];
        R[3] = (s32)(s16)R[3] < (s32)R[6];
        V0 = MEM_R32(V0 + 0x1D4);
        MEM_W8(V0 + 0xD, val);
        if (!R[3]) break;
        LOOP_POLL(pc);
    }
}
void n_tl_8007C4C4(void) { tl_parts_set(0, 0x8007C4FCu); }
void n_tl_8007C50C(void) { tl_parts_set(0x10, 0x8007C548u); }
/* 80073228: the debug font loaded at (0x200, 0) and a full-screen text
 * stream opened and selected */
void n_tl_80073228(void) {
    FRAME(0x20);
    MEM_W32(sp + 0x18, R[31]);
    gcall_ra(0x8007323Cu, 0x800345B8u, 0x200, 0, A2, A3);
    MEM_W32(sp + 0x10, 0);
    MEM_W32(sp + 0x14, 0x100);
    V0 = gcall_ra(0x8007325Cu, 0x80034658u, 0xFFFFFF60u, 0xFFFFFFA0u, 0x140, 0xF0);
    V0 = gcall_ra(0x80073264u, 0x80034578u, V0, R[5], R[6], R[7]);
}
/* 800844FC / 80084544: mode 2 with a value (7 into 0x800A28CC, or bit 0
 * of 0x800BB070 set) */
void n_tl_800844FC(void) {
    FRAME(8);
    MEM_W32(sp, R[30]);
    MEM_W32(sp + 8, A0);
    MEM_W32(0x800BB19Cu, 2);
    V0 = 7;
    MEM_W32(0x800A28CCu, V0);
    V0 = MEM_R32(sp + 8);
    MEM_W32(0x800BB198u, V0);
}
void n_tl_80084544(void) {
    FRAME(8);
    MEM_W32(sp, R[30]);
    MEM_W32(sp + 8, A0);
    MEM_W32(0x800BB19Cu, 2);
    V0 = MEM_R32(0x800BB070u);
    R[3] = V0 | 1;
    MEM_W32(0x800BB070u, R[3]);
    V0 = MEM_R32(sp + 8);
    MEM_W32(0x800BB198u, V0);
}
/* 8008A0E4: the player's position and angle copied into a script
 * object; its stream past a short; 2 */
void n_tl_8008A0E4(void) {
    R[3] = 0x800A85C0u;
    MEM_W16(A0 + 0x2C, MEM_R16(R[3] + 0x18));
    MEM_W16(A0 + 0x2E, MEM_R16(R[3] + 0x1C));
    MEM_W16(A0 + 0x30, MEM_R16(R[3] + 0x20));
    MEM_W16(A0 + 0x34, MEM_R16(0x800A865Cu));
    V0 = MEM_R32(A0);
    R[3] = MEM_R16(R[3] + 0x46);
    MEM_W32(A0, V0 + 2);
    V0 = 2;
    MEM_W16(A0 + 0x36, R[3]);
}
/* 800826B0: a free slot (-1) of the five at 0x800B3EA8 claimed for an
 * object (its +0x198 and +0x1A0); the slot, or -1 */
void n_tl_800826B0(void) {
    R[6] = 0; R[3] = 0xFFFFFFFFu; R[5] = 0x800B3EA8u;
    for (;;) {
        V0 = (u32)(s32)(s16)MEM_R16(R[5]);
        if (V0 == R[3]) {
            MEM_W16(R[5], 0);
            MEM_W16(R[5] + 2, MEM_R16(A0 + 0x198));
            R[3] = MEM_R16(A0 + 0x1A0);
            V0 = R[6];
            MEM_W16(R[5] + 6, R[3]);
            return;
        }
        R[6]++;
        V0 = (s32)R[6] < 5;
        R[5] += 0xC;
        if (!V0) break;
        LOOP_POLL(0x800826F8u);
    }
    V0 = 0xFFFFFFFFu;
}
/* 8007CF84 / 8007CFDC: for each enemy (count 0x800AF530, records of 0x8C4
 * at 0x800AB510) whose flag byte is 1, a short restored from its saved
 * copy */
static void tl_enemy_restore(u32 off, u32 flag, u32 src, u32 pc) {
    R[3] = 0x800B0000u;
    V0 = MEM_R32(0x800AF530u);
    R[3] = MEM_R32(0x800AB510u);
    R[4] = 0;
    if ((s32)V0 <= 0) return;
    R[6] = 1; R[5] = V0; R[3] += off;
    for (;;) {
        V0 = MEM_R8(R[3] + flag);
        if (V0 == R[6]) { V0 = MEM_R16(R[3] + src); MEM_W16(R[3], V0); }
        R[4]++;
        V0 = (s32)R[4] < (s32)R[5];
        R[3] += 0x8C4;
        if (!V0) break;
        LOOP_POLL(pc);
    }
}
void n_tl_8007CF84(void) { tl_enemy_restore(0x858, 0xFFFFF7D2u, 0xFFFFFABEu, 0x8007CFCCu); }
void n_tl_8007CFDC(void) { tl_enemy_restore(0x316, 0xFFFFFD14u, 0x542, 0x8007D024u); }
/* 80089270: script op: when its short is 0, 0x800BBB64 set to -1 if the
 * key is found (door_FindKey(0)); stream past six bytes; 0 */
void n_tl_80089270(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x10, s0); R[16] = o;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(o) + 2);
    R[17] = 0x800C0000u;
    MEM_W32(0x800BBB64u, 0);
    if (V0 == 0) {
        V0 = gcall_ra(0x800892A4u, 0x80087A20u, 0, A1, A2, A3);
        const u32 c = (s32)V0 < 0;
        V0 = 0xFFFFFFFFu;
        if (!c) MEM_W32(0x800BBB64u, V0);
    }
    R[3] = MEM_R32(o) + 6;
    MEM_W32(o, R[3]);
    V0 = 0;
    R[16] = s0; R[17] = s1;
}
/* 800776D0: 1 when not in mode 3, state 2 in room 0xC and flag 0xF5 of
 * 0x80062F60 clear; else 0 */
void n_tl_800776D0(void) {
    R[1] = MEM_R32(0x800BB19Cu);
    R[3] = 3;
    V0 = 0;
    if (R[1] == R[3]) return;
    R[1] = MEM_R32(0x800A866Cu);
    R[3] = 2;
    if (R[1] != R[3]) return;
    R[1] = MEM_R32(0x800B3F08u);
    R[3] = 0xC;
    if (R[1] != R[3]) return;
    FRAME(0x18);
    MEM_W32(sp + 0x14, R[31]);
    R[1] = 0x80060000u;
    V0 = gcall_ra(0x80077724u, 0x8008F64Cu, 0x80062F60u, 0xF5, A2, A3);
    V0 = V0 < 1;
}

/* 80086B50: script op: fade out (0) or in (1); stream past a word; 0 */
void n_tl_80086B50(void) {
    FRAME(0x18);
    const u32 s0 = R[16], o = A0;
    MEM_W32(sp + 0x10, s0); R[16] = o;
    MEM_W32(sp + 0x14, R[31]);
    R[3] = (u32)(s32)(s16)MEM_R16(MEM_R32(o) + 2);
    V0 = 1;
    if (R[3] == 0) gcall_ra(0x80086B90u, 0x80090C2Cu, 0, A1, A2, A3);
    else if (R[3] == V0) gcall_ra(0x80086BA0u, 0x80090C5Cu, 0, A1, A2, A3);
    R[3] = MEM_R32(o) + 4;
    V0 = 0;
    MEM_W32(o, R[3]);
    R[16] = s0;
}
/* 80078004: by mode (0x800B3E20): 4 sets 0x800BB194 to 2; 6, 9, 13, 16
 * set it to 1 */
void n_tl_80078004(void) {
    R[3] = MEM_R32(0x800B3E20u) - 4;
    V0 = R[3] < 0xD;
    const u32 c = V0 == 0;
    V0 = 0x80070000u;
    if (c) { LOOP_POLL(0x80078018u); return; }
    V0 = MEM_R32(0x8006C2C8u + (R[3] << 2));
    LOOP_POLL(0x80078034u);
    switch (R[3]) {
    case 0: R[3] = 0x800C0000u; V0 = 2; MEM_W32(0x800BB194u, V0); break;
    case 2: case 5: case 9: case 12: R[3] = 0x800C0000u; V0 = 1; MEM_W32(0x800BB194u, V0); break;
    default: break;
    }
}
/* 8007FCCC: the number of live enemies (flag 1, health above 0) of types
 * 0x16 and 0x17 */
void n_tl_8007FCCC(void) {
    R[4] = 0;
    R[6] = MEM_R32(0x800AF530u);
    V0 = MEM_R32(0x800AB510u);
    R[5] = 0;
    if ((s32)R[6] > 0) {
        R[7] = 1; R[3] = V0 + 0x315;
        for (;;) {
            V0 = MEM_R8(R[3] + 0xFFFFFD15u);
            if (V0 == R[7]) {
                V0 = (u32)(s32)(s16)MEM_R16(R[3] + 9);
                if ((s32)V0 > 0) {
                    V0 = MEM_R8(R[3]) - 0x16;
                    V0 = V0 < 2;
                    if (V0) R[5]++;
                }
            }
            R[4]++;
            V0 = (s32)R[4] < (s32)R[6];
            R[3] += 0x8C4;
            if (!V0) break;
            LOOP_POLL(0x8007FD34u);
        }
    }
    V0 = R[5];
}
/* 8009D3F4: the HUD's 0x800C39A8 sprite set (0x800A7038) and animated
 * (0x800A7B00), flags 0x40C, its handler 0x8009D460 */
void n_tl_8009D3F4(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0); R[16] = 0x800C0000u;
    MEM_W32(sp + 0x14, R[31]);
    gcall_ra(0x8009D414u, 0x800945B4u, MEM_R32(0x800C39A8u), 0x800A7038u, A2, A3);
    R[3] = MEM_R32(0x800C39A8u);
    MEM_W16(R[3] + 0x1C, MEM_R16(R[3] + 0x1C) | 0x40C);
    gcall_ra(0x8009D430u, 0x800947D4u, 0x800A7B00u, R[5], R[6], R[7]);
    R[3] = MEM_R32(0x800C39A8u);
    V0 = 0x8009D460u;
    MEM_W32(R[3] + 0x3C, V0);
    V0 = 0x100;
    MEM_W16(R[3] + 0x34, V0);
    MEM_W16(R[3] + 0x30, 0);
    MEM_W16(R[3] + 0x2C, 0);
    R[16] = s0;
}
/* 8007C44C: a word as "0x" and eight upper-case hex digits (12 bytes
 * cleared first) */
void n_tl_8007C44C(void) {
    R[8] = 0xB;
    V0 = A1 + R[8];
    for (;;) {
        MEM_W8(V0, 0);
        R[8]--;
        V0--;
        if ((s32)R[8] < 0) break;
        LOOP_POLL(0x8007C45Cu);
    }
    R[8] = 0; R[9] = 0xFFFFFFF9u;
    MEM_W8(A1, 0x30);
    MEM_W8(A1 + 1, 0x78);
    for (;;) {
        R[6] = A0 & 0xF;
        R[4] = (A0 - R[6]) >> 4;
        R[7] = R[6];
        R[3] = A1 - R[9];
        V0 = R[6] < 0xA ? R[6] + 0x30 : R[7] + 0x37;
        MEM_W8(R[3] + 2, V0);
        R[8]++;
        V0 = (s32)R[8] < 8;
        R[9]++;
        if (!V0) break;
        LOOP_POLL(0x8007C4B4u);
    }
}
/* 80086270: script op: a thread restarted at an entry of the script
 * table (0x800BBB6C) */
void n_tl_80086270(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x14, s1); R[17] = o;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[16] = (u32)MEM_R16(MEM_R32(o) + 2) << 16;
    gcall_ra(0x80086298u, 0x8008D024u, A0, A1, A2, A3);
    R[4] = MEM_R32(0x800BBB6Cu);
    R[16] = (u32)((s32)R[16] >> 14) + R[4];
    R[3] = MEM_R16(R[16] + 4);
    MEM_W16(o + 8, 1);
    R[3] <<= 16;
    V0 = (u32)((s32)R[3] >> 16);
    R[3] >>= 31;
    V0 = (u32)((s32)(V0 + R[3]) >> 1) << 1;
    R[4] += V0;
    MEM_W32(o, R[4]);
    V0 = 0;
    R[16] = s0; R[17] = s1;
}
/* 8008B53C: script op: an actor's (script_FindActor) +0x8B4 word set;
 * stream past six bytes; 2 */
void n_tl_8008B53C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x14, s1); R[17] = o;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[4] = (u32)(s32)(s16)MEM_R16(MEM_R32(o) + 2);
    R[16] = MEM_R32(0x800AB510u);
    R[3] = gcall_ra(0x8008B568u, 0x800892D8u, R[4], A1, A2, A3);
    if ((s32)R[3] >= 0) {
        R[16] += R[3] * 0x8C4u;
        R[3] = (u32)(s32)(s16)MEM_R16(MEM_R32(o) + 4);
        MEM_W32(R[16] + 0x8B4, R[3]);
    }
    R[3] = MEM_R32(o) + 6;
    MEM_W32(o, R[3]);
    V0 = 2;
    R[16] = s0; R[17] = s1;
}
/* 800942E4: the HUD sprite's frame timer; at 0, the next frame of its
 * chain (hud_SetFrameChain), restarting at the end */
void n_tl_800942E4(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0); R[16] = 0x800C0000u;
    R[3] = MEM_R32(0x800C39A8u);
    MEM_W32(sp + 0x14, R[31]);
    V0 = MEM_R16(R[3] + 0x1A) - 1;
    MEM_W16(R[3] + 0x1A, V0);
    V0 <<= 16;
    if (!((s32)V0 > 0)) {
        V0 = MEM_R32(R[3] + 0x38);
        R[4] = MEM_R16(R[3] + 0x1E) + 1;
        R[5] = MEM_R32(V0);
        R[6] = MEM_R32(V0 + 4);
        MEM_W16(R[3] + 0x1E, R[4]);
        V0 = gcall_ra(0x80094338u, 0x80093BBCu, (u32)(s32)(s16)R[4], R[5], R[6], R[7]);
        V0 <<= 16;
        R[3] = (u32)((s32)V0 >> 16);
        V0 = 0xFFFFFFFFu;
        if (R[3] == V0) {
            V0 = MEM_R32(0x800C39A8u);
            MEM_W16(V0 + 0x1E, 0);
            MEM_W16(V0 + 0x20, R[3]);
        }
    }
    R[16] = s0;
}
/* 800A0568: the HUD sprite animated once and moved by an accelerating
 * step (+0x30 grows by 4) until past 0x800A8258; then bit 0 set */
void n_tl_800A0568(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x800A0578u, 0x8009414Cu, A0, A1, A2, A3);
    R[6] = MEM_R32(0x800C39A8u);
    V0 = MEM_R16(R[6] + 0x1C) & 1;
    if (V0 != 0) return;
    R[3] = MEM_R16(R[6] + 0x30);
    R[4] = (u32)(s32)(s16)MEM_R16(R[6] + 0x12);
    V0 = MEM_R16(R[6] + 0x28);
    R[5] = (u32)(s32)(s16)MEM_R16(R[6] + 0x28);
    R[3] += 4;
    V0 += R[3];
    R[4] -= R[5];
    MEM_W16(R[6] + 0x28, V0);
    V0 += R[4];
    MEM_W16(R[6] + 0x12, V0);
    V0 <<= 16;
    MEM_W16(R[6] + 0x30, R[3]);
    R[3] = MEM_R32(0x800A8258u);
    V0 = (s32)V0 >> 16 < (s32)R[3];
    const u32 c = V0;
    V0 = 1;
    if (!c) MEM_W16(R[6] + 0x1C, V0);
}
/* 800796A8: 1 when a point 0x50 ahead of the player is on the near side of
 * an object's line (geom_SideOfLine) */
void n_tl_800796A8(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x24, s1); R[17] = o;
    MEM_W32(sp + 0x20, s0); R[16] = 0x800A8604u;
    MEM_W32(sp + 0x28, R[31]);
    gcall_ra(0x800796D4u, 0x8006F7A8u, 0x800A8604u, sp + 0x10, 0xFFFFFFB0u, A3);
    R[16] = 0x800A85C0u;
    V0 = MEM_R32(sp + 0x10) + MEM_R32(R[16] + 0x18);
    R[3] = MEM_R32(sp + 0x18) + MEM_R32(R[16] + 0x20);
    MEM_W32(sp + 0x10, V0);
    MEM_W32(sp + 0x18, R[3]);
    V0 = gcall_ra(0x8007970Cu, 0x8007C04Cu, 0x800A85D8u, sp + 0x10, MEM_R32(o + 0x1B8), MEM_R32(o + 0x1C0));
    V0 = (~V0) >> 31;
    R[16] = s0; R[17] = s1;
}
/* 80091D08 / 80091D8C: the index of the lowest (below 1000) / highest
 * (above -1) of the room's distance entries (6-byte records at
 * 0x800BCFC8, count at +6 of 0x800A89B0's record), last first */
static void tl_room_extreme(int hi, u32 pc) {
    V0 = MEM_R8(MEM_R32(0x800A89B0u) + 6) - 1;
    R[6] = hi ? 0xFFFFFFFFu : 0x3E8;
    R[5] = V0; R[7] = V0;
    if ((s32)V0 >= 0) {
        R[8] = 0x800BCFC8u;
        for (;;) {
            const u32 i = (u32)(s32)(s16)R[5];
            R[3] = i * 6 + R[8];
            V0 = (u32)(s32)(s16)R[6];
            R[4] = (u32)(s32)(s16)MEM_R16(R[3]);
            R[3] = MEM_R16(R[3]);
            if (hi ? (s32)V0 < (s32)R[4] : (s32)R[4] < (s32)V0) { R[7] = R[5]; R[6] = R[3]; }
            V0 = R[5] - 1;
            R[5] = V0;
            V0 <<= 16;
            if (!((s32)V0 >= 0)) break;
            LOOP_POLL(pc);
        }
    }
    V0 = (u32)(s32)(s16)R[7];
}
void n_tl_80091D08(void) { tl_room_extreme(0, 0x80091D78u); }
void n_tl_80091D8C(void) { tl_room_extreme(1, 0x80091DFCu); }
/* script ops on an actor (script_FindActor on the stream's short;
 * records of 0x8C4 at 0x800AB510) */
static u32 tl_actor(u32 o, u32 ra) {
    R[4] = (u32)(s32)(s16)MEM_R16(MEM_R32(o) + 2);
    R[16] = MEM_R32(0x800AB510u);
    return gcall_ra(ra, 0x800892D8u, R[4], A1, A2, A3);
}
/* 80089510: wait while the actor's +0x320 has bit 2 without bit 3 (1);
 * else stream past a word, 2 */
void n_tl_80089510(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x14, s1); R[17] = o;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[3] = tl_actor(o, 0x8008953Cu);
    if ((s32)R[3] >= 0) {
        R[16] += R[3] * 0x8C4u;
        R[3] = MEM_R32(R[16] + 0x320);
        if ((R[3] & 4) && !(R[3] & 8)) { V0 = 1; goto out; }
    }
    R[3] = MEM_R32(o) + 4;
    V0 = 2;
    MEM_W32(o, R[3]);
out:
    R[16] = s0; R[17] = s1;
}
/* 8008C35C: the actor's model (+0x8BC) +0xD4 set to the stream's flag
 * inverted; stream past six bytes; 2 */
void n_tl_8008C35C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x14, s1); R[17] = o;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[3] = tl_actor(o, 0x8008C388u);
    if ((s32)R[3] >= 0) {
        V0 = R[3] * 0x8C4u;
        R[3] = MEM_R32(o);
        R[16] += V0;
        V0 = MEM_R16(R[3] + 4) ^ 1;
        R[3] = MEM_R32(R[16] + 0x8BC);
        MEM_W16(R[3] + 0xD4, V0);
    }
    R[3] = MEM_R32(o) + 6;
    MEM_W32(o, R[3]);
    V0 = 2;
    R[16] = s0; R[17] = s1;
}
/* 80092654: an object's parts reset (bounds -1, frame copied back one,
 * colour from +0x1A, alpha 0xF0); each part's +0x18 noted in the
 * object's list at +0x274 */
void n_tl_80092654(void) {
    R[6] = 0;
    R[7] = MEM_R32(A0 + 0x1D0);
    V0 = A0 + 0x1D4;
    if ((s32)R[7] <= 0) return;
    R[8] = 0xFFFF; R[9] = 0xFFFFFFF0u; R[5] = V0;
    for (;;) {
        MEM_W32(R[4] + 0x274, MEM_R32(R[5]) + 0x18);
        MEM_W16(MEM_R32(R[5]) + 8, R[8]);
        MEM_W16(MEM_R32(R[5]) + 0xA, R[8]);
        R[3] = MEM_R32(R[5]);
        MEM_W16(R[3] + 0x16, MEM_R16(R[3] + 0x14));
        R[3] = MEM_R32(R[5]);
        MEM_W16(R[3] + 0x14, MEM_R16(R[3] + 0x14) - 1);
        R[3] = MEM_R32(R[5]);
        R[6]++;
        V0 = MEM_R8(R[3] + 0x1A);
        R[4] += 4;
        MEM_W8(R[3] + 0xC, V0);
        MEM_W8(MEM_R32(R[5]) + 0xD, R[9]);
        V0 = (s32)R[6] < (s32)R[7];
        R[5] += 4;
        if (!V0) break;
        LOOP_POLL(0x800926ECu);
    }
}
/* 8006C9FC: the music volume set: in room 2 of area 7 on both sequences
 * that are playing (kl_8001AD28), else on the current one (0x80062E78);
 * nothing in sound mode 8 */
void n_tl_8006C9FC(void) {
    FRAME(0x18);
    const u32 s0 = R[16], v = A0;
    MEM_W32(sp + 0x10, s0); R[16] = v;
    R[3] = (u32)(s32)(s16)MEM_R16(0x80062E7Cu);
    V0 = 8;
    MEM_W32(sp + 0x14, R[31]);
    if (R[3] == V0) goto out;
    if (MEM_R32(0x800A866Cu) != 7 || MEM_R32(0x800B3F08u) != 2) {
        V0 = 0x80060000u;
        V0 = gcall_ra(0x8006CA90u, 0x80011FF8u, (u32)(s32)(s16)MEM_R16(0x80062E78u), v, A2, A3);
        goto out;
    }
    V0 = gcall_ra(0x8006CA50u, 0x8001AD28u, 0, 0, A2, A3) << 16;
    if (V0 != 0) gcall_ra(0x8006CA64u, 0x80011FF8u, 0, v, R[6], R[7]);
    V0 = gcall_ra(0x8006CA70u, 0x8001AD28u, 1, 0, R[6], R[7]) << 16;
    if (V0 == 0) goto out;
    V0 = gcall_ra(0x8006CA90u, 0x80011FF8u, 1, v, R[6], R[7]);
out:
    R[16] = s0;
}
/* 8008D420: a script thread started (script_AllocThread) at an entry of
 * the script table with an argument; 1, or 0 when none is free */
void n_tl_8008D420(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], idx = A1, arg = A2;
    MEM_W32(sp + 0x10, s0); R[16] = idx;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = arg;
    R[7] = gcall_ra(0x8008D43Cu, 0x8008D588u, A0, A1, A2, A3);
    V0 = 1;
    if ((s32)R[7] < 0) { V0 = 0; goto out; }
    R[6] = MEM_R32(0x800BBB6Cu);
    R[4] = R[7] * 0x58u + 0x800BB7E0u;
    R[5] = MEM_R16((idx << 2) + R[6] + 4);
    MEM_W32(R[4] + 0x1C, arg);
    R[5] <<= 16;
    R[3] = (u32)((s32)R[5] >> 16);
    R[5] >>= 31;
    R[3] = (u32)((s32)(R[3] + R[5]) >> 1) << 1;
    R[6] += R[3];
    MEM_W32(R[4], R[6]);
out:
    R[16] = s0; R[17] = s1;
}
/* 8008A924: script op: the camera turned by the stream's angles each
 * frame for its count (set on the first call); 1 while running, then
 * stream past eight bytes and 2 */
void n_tl_8008A924(void) {
    R[5] = A0;
    R[3] = (u32)(s32)(s16)MEM_R16(R[5] + 4);
    V0 = 1;
    if (R[3] == 0) {
        V0 = MEM_R32(R[5]);
        R[3] = MEM_R16(R[5] + 4) + 1;
        V0 = MEM_R16(V0 + 6);
        MEM_W16(R[5] + 4, R[3]);
        MEM_W16(R[5] + 0xA, V0);
    } else if (R[3] != V0) goto done;
    R[4] = 0x800BB520u;
    MEM_W16(R[4] + 0x44, (MEM_R16(R[4] + 0x44) + MEM_R16(MEM_R32(R[5]) + 2)) & 0xFFF);
    R[4] = 0x800BB4D0u;
    R[3] = MEM_R16(MEM_R32(R[5]) + 4);
    V0 = (MEM_R16(R[4] + 0x46) + R[3]) & 0xFFF;
    MEM_W16(R[4] + 0x46, V0);
    V0 = MEM_R16(R[5] + 0xA) - 1;
    MEM_W16(R[5] + 0xA, V0);
    V0 <<= 16;
    if ((s32)V0 > 0) { V0 = 1; return; }
done:
    R[3] = MEM_R32(R[5]) + 8;
    V0 = 2;
    MEM_W32(R[5], R[3]);
}
/* 80082200: which side of the player's sideways line (0x50 to each side)
 * an object stands on (geom_SideOfLine) */
void n_tl_80082200(void) {
    FRAME(0x58);
    const u32 s0 = R[16], s1 = R[17], o = A0;
    MEM_W32(sp + 0x4C, s1); R[17] = o;
    MEM_W32(sp + 0x48, s0); R[16] = 0x800A85C0u;
    MEM_W32(sp + 0x50, R[31]);
    V0 = MEM_R16(0x800A85C0u + 0x46);
    R[3] = MEM_R16(0x800A85C0u + 0x44);
    MEM_W16(sp + 0x10, R[3]);
    R[3] = MEM_R16(0x800A85C0u + 0x48);
    MEM_W16(sp + 0x12, (V0 - 0x400) & 0xFFF);
    MEM_W16(sp + 0x14, R[3]);
    gcall_ra(0x8008224Cu, 0x8006F7A8u, sp + 0x10, sp + 0x18, 0xFFFFFFB0u, A3);
    R[6] = MEM_R32(0x800A85C0u + 0x18);
    R[9] = MEM_R32(sp + 0x18); R[7] = MEM_R32(sp + 0x1C); R[8] = MEM_R32(sp + 0x20);
    MEM_W32(sp + 0x28, R[6] + R[9]);
    R[3] = MEM_R32(0x800A85C0u + 0x1C);
    R[5] = MEM_R32(0x800A85C0u + 0x20);
    MEM_W32(sp + 0x38, R[6] - R[9]);
    MEM_W32(sp + 0x2C, R[3] + R[7]);
    MEM_W32(sp + 0x30, R[5] + R[8]);
    MEM_W32(sp + 0x3C, R[3] - R[7]);
    MEM_W32(sp + 0x40, R[5] - R[8]);
    V0 = gcall_ra(0x800822A8u, 0x8007C04Cu, sp + 0x28, sp + 0x38, MEM_R32(o + 0x198), MEM_R32(o + 0x1A0));
    R[16] = s0; R[17] = s1;
}
/* 80071C0C: a sound command written to a byte stream: the entry of the
 * area's sound list (0x800A8880, count +0x40; 8-byte records at
 * 0x800AF800) matching the id, or the special id 8 (0xF, 1, then 0xB or
 * 5 by the 0x80062DF8 mode); returns the stream's end */
void n_tl_80071C0C(void) {
    R[3] = 0;
    R[7] = (u32)(s32)(s16)MEM_R16(0x800A88C0u);
    R[11] = A1;
    if ((s32)R[7] > 0) {
        R[10] = 0x800A8880u; R[9] = 0x800AF800u;
        R[8] = (u32)(s32)(s16)A1;
        R[5] = R[7];
        V0 = R[3] + R[10];
        for (;;) {
            V0 = MEM_R8(V0) << 3;
            R[6] = V0 + R[9];
            V0 = (u32)(s32)(s16)MEM_R16(R[6]);
            const u32 hit = V0 == R[8];
            R[3]++;
            if (hit) break;
            V0 = (s32)R[3] < (s32)R[5];
            if (!V0) break;
            LOOP_POLL(0x80071C68u);
            V0 = R[3] + R[10];
        }
    }
    V0 = MEM_R8(R[6]);
    R[3] = 8;
    MEM_W8(A0, V0);
    V0 = (u32)(s32)(s16)R[11];
    R[4] = A0 + 1;
    if (V0 != R[3]) {
        MEM_W8(R[4], MEM_R8(R[6] + 4));
        V0 = MEM_R16(R[6] + 2);
        R[4]++;
        MEM_W16(R[4], V0);
        V0 = MEM_R16(R[6] + 6);
        R[4] += 2;
    } else {
        MEM_W8(R[4], 0xF);
        R[4]++;
        MEM_W16(R[4], 1);
        R[3] = MEM_R32(0x80062DF8u);
        R[4] += 2;
        V0 = R[3] != 1 ? 5 : 0xB;
    }
    MEM_W16(R[4], V0);
    R[4] += 2;
    V0 = R[4];
}
static inline void tl_mul(u32 a, u32 b) { const int64_t p = (int64_t)(int32_t)a * (int32_t)b; LO = (u32)p; HI = (u32)(p >> 32); }
/* 8007BEF4: where two lines (p1-p2, p3-p4, x/z words at +0 and +8)
 * cross; nothing when parallel */
void n_tl_8007BEF4(void) {
    const u32 p1 = A0, p2 = A1, p3 = A2, p4 = A3;
    R[3] = MEM_R32(p2);
    R[13] = MEM_R32(p1);
    R[9] = MEM_R32(p4 + 8);
    V0 = MEM_R32(p3 + 8);
    R[14] = R[3] - R[13];
    R[10] = R[9] - V0;
    tl_mul(R[14], R[10]);
    R[4] = MEM_R32(p1 + 8);
    R[12] = MEM_R32(p3);
    V0 = MEM_R32(p2 + 8);
    R[3] = MEM_R32(p4);
    R[8] = LO;
    R[11] = V0 - R[4];
    R[5] = R[3] - R[12];
    tl_mul(R[11], R[5]);
    V0 = LO;
    R[8] -= V0;
    R[4] -= R[9];
    if (R[8] == 0) return;
    tl_mul(R[4], R[5]);
    V0 = LO;
    R[3] = R[13] - R[3];
    tl_mul(R[3], R[10]);
    R[9] = LO;
    V0 -= R[9];
    tl_mul(R[5], V0);
    V0 = LO << 12;
    rt_div(V0, R[8]);
    V0 = LO;
    tl_mul(R[4], R[14]);
    R[4] = LO;
    tl_mul(R[3], R[11]);
    R[3] = R[12] << 12;
    R[9] = LO;
    V0 += R[3];
    R[3] = MEM_R32(R[29] + 0x10);
    V0 = (u32)((s32)V0 >> 12);
    MEM_W32(R[3], V0);
    V0 = MEM_R32(p4 + 8);
    R[3] = MEM_R32(p3 + 8);
    R[4] -= R[9];
    V0 -= R[3];
    tl_mul(V0, R[4]);
    V0 = LO << 12;
    rt_div(V0, R[8]);
    V0 = LO;
    R[3] <<= 12;
    V0 += R[3];
    R[3] = MEM_R32(R[29] + 0x14);
    V0 = (u32)((s32)V0 >> 12);
    MEM_W32(R[3], V0);
}

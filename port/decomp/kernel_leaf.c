/* Small self-contained kernel functions (no calls, no hardware): getters,
 * setters and GTE register loads. None is reached by the eq scenarios;
 * each is checked on its own against the translation (function tests:
 * the same calls, with varied arguments and memory, on a loaded save,
 * comparing RAM, the return value, the callee-saved and GTE registers).
 * $gp-relative globals are read through R[28], as the original does.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "decomp.h"
#include "poll.h"

/* empty functions (stubs the game links but does nothing in) */
void n_kl_800110D8(void) {}
void n_kl_80022024(void) {}
void n_kl_8003DCF4(void) {}

/* 80024860 (a, b): b */
void n_kl_80024860(void) { V0 = A1; }

/* $gp globals */
void n_kl_8001333C(void) { MEM_W32(R[28] + 0x1BC, A0); }
void n_kl_80014BBC(void) { V0 = MEM_R16(R[28] + 0x1E2); }
void n_kl_80014C44(void) { V0 = MEM_R8(R[28] + 0x1E4); }
void n_kl_80011FE8(void) {
    V0 = (u32)((s32)(s16)MEM_R16(R[28] + 0x144) + (s32)(s16)MEM_R16(R[28] + 0x146));
}
void n_kl_80014F40(void) { V0 = MEM_R32(R[28] + 0x210); MEM_W32(R[28] + 0x210, A0); }

/* fixed globals: addresses, getters, setters */
void n_kl_80026468(void) { V0 = 0x8005B40Cu; }
void n_kl_8003DCDC(void) { V0 = 0x8006C098u; }
void n_kl_8003DCE8(void) { V0 = 0x8006C038u; }
void n_kl_800280CC(void) { MEM_W32(0x8005B69Cu, A0); }
void n_kl_8003D4C0(void) { MEM_W8(0x80062B54u, A0); }
void n_kl_8003DCAC(void) { MEM_W32(0x8006C0F8u, 0); }
void n_kl_80011548(void) { MEM_W8(0x80062E2Cu, 0); }
void n_kl_8001E104(void) { V0 = MEM_R32(0x80059874u); }
void n_kl_80020234(void) { V0 = (u32)(s32)(s16)MEM_R16(0x80065644u); }
void n_kl_80020BE8(void) { V0 = 2; MEM_W16(0x800656D8u, 2); }
void n_kl_80024038(void) { V0 = 1; MEM_W16(0x80065720u, 1); }
void n_kl_80026438(void) { V0 = MEM_R8(0x8005B400u); }
void n_kl_80026448(void) { V0 = MEM_R8(0x8005B410u); }
void n_kl_80026458(void) { V0 = MEM_R8(0x8005B411u); }
void n_kl_8003526C(void) { V0 = MEM_R8(0x8006194Eu); }
void n_kl_8003DC9C(void) { V0 = MEM_R32(0x8006C0F8u); }
void n_kl_8002596C(void) { V0 = MEM_R16(MEM_R32(0x8005B2C4u)); }
void n_kl_80026288(void) { V0 = MEM_R32(0x8005B33Cu); MEM_W32(0x8005B33Cu, A0); }

/* 8003B624 (p, a, b, c): p+0x37 = a, p+0x2C = b, p+0x36 = c */
void n_kl_8003B624(void) { MEM_W8(A0 + 0x37, A1); MEM_W32(A0 + 0x2C, A2); MEM_W8(A0 + 0x36, A3); }

/* GTE loads */
void n_kl_8002A840(void) { gte_write_data(8, A0); }
void n_kl_8002A8B4(void) { gte_write_data(30, A0); }
void n_kl_8002A7C8(void) { gte_write_data(0, MEM_R32(A0)); gte_write_data(1, MEM_R32(A0 + 4)); }
void n_kl_8002A7D8(void) { gte_write_data(2, MEM_R32(A0)); gte_write_data(3, MEM_R32(A0 + 4)); }
void n_kl_8002A7E8(void) { gte_write_data(4, MEM_R32(A0)); gte_write_data(5, MEM_R32(A0 + 4)); }
/* 8004203C (x): leading zeros / ones of x (LZCS / LZCR) */
void n_kl_8004203C(void) { gte_write_data(30, A0); V0 = gte_read_data(31); }

/* ---- batch 2 ---- */

/* swap a global for the argument, returning the old value */
void n_kl_80028B6C(void) { V0 = MEM_R32(0x8005B360u); MEM_W32(0x8005B360u, A0); }
void n_kl_80029F98(void) { V0 = MEM_R32(0x800659B8u); MEM_W32(0x800659B8u, A0); }
void n_kl_80029FAC(void) { V0 = MEM_R32(0x800659BCu); MEM_W32(0x800659BCu, A0); }
void n_kl_80029FC0(void) { V0 = MEM_R32(0x800659C0u); MEM_W32(0x800659C0u, A0); }

/* GTE register loads */
void n_kl_8002A818(void) {
    gte_write_data(20, MEM_R32(A0)); gte_write_data(21, MEM_R32(A1)); gte_write_data(22, MEM_R32(A2));
}
void n_kl_8002A82C(void) { gte_write_data(9, A0); gte_write_data(10, A1); gte_write_data(11, A2); }
void n_kl_8002A84C(void) { gte_write_data(17, A0); gte_write_data(18, A1); gte_write_data(19, A2); }
void n_kl_8002A878(void) { gte_write_data(12, A0); gte_write_data(13, A1); gte_write_data(14, A2); }
void n_kl_8002A88C(void) { gte_write_ctrl(0, A0); gte_write_ctrl(2, A1); gte_write_ctrl(4, A2); }
void n_kl_8002A8A0(void) { gte_write_data(25, A0); gte_write_data(26, A1); gte_write_data(27, A2); }
void n_kl_8002A860(void) {
    gte_write_data(16, A0); gte_write_data(17, A1); gte_write_data(18, A2); gte_write_data(19, A3);
}
void n_kl_8002A7F8(void) {
    gte_write_data(0, MEM_R32(A0)); gte_write_data(1, MEM_R32(A0 + 4));
    gte_write_data(2, MEM_R32(A1)); gte_write_data(3, MEM_R32(A1 + 4));
    gte_write_data(4, MEM_R32(A2)); gte_write_data(5, MEM_R32(A2 + 4));
}
/* 80041F48 (sz1, sz2, sz3): AVSZ3, the ordering-table depth */
void n_kl_80041F48(void) {
    gte_write_data(17, A0); gte_write_data(18, A1); gte_write_data(19, A2);
    gte_command(0x158002Du);
    V0 = gte_read_data(7);
}
/* 80041F68 (sz0..sz3): AVSZ4 */
void n_kl_80041F68(void) {
    gte_write_data(16, A0); gte_write_data(17, A1); gte_write_data(18, A2); gte_write_data(19, A3);
    gte_command(0x168002Eu);
    V0 = gte_read_data(7);
}
/* 80041ED4 (colour, ir0, out): DPCS of the colour vector toward the far
 * colour, the result stored */
void n_kl_80041ED4(void) {
    gte_write_data(9, MEM_R32(A0)); gte_write_data(10, MEM_R32(A0 + 4)); gte_write_data(11, MEM_R32(A0 + 8));
    gte_write_data(8, A1);
    gte_command(0x0980011u);
    gte_swc2(A2, 22);
}

/* pointers in globals, read through */
void n_kl_80036814(void) { V0 = MEM_R32(MEM_R32(0x80061A54u)); }
void n_kl_80038A70(void) { V0 = MEM_R32(MEM_R32(0x80061BE0u)); }
void n_kl_8003701C(void) { V0 = MEM_R8(0x8006A108u + A0); }
void n_kl_800131EC(void) { V0 = MEM_R16(0x80063AD8u + (A0 << 7) + 4); }
void n_kl_80014BC8(void) {
    V0 = (u32)(s32)(s16)MEM_R16(((u32)MEM_R16(R[28] + 0x1E6) << 4) + MEM_R32(R[28] + 0x58));
}
void n_kl_80013A3C(void) { V0 = MEM_R32(R[28] + ((A0 & 0xFF) ? 0x1B8 : 0x1B4)); }
/* 80013348 (bits): clear the bits from the $gp+0x1B0 byte, returning the rest */
void n_kl_80013348(void) {
    const u32 b = MEM_R8(R[28] + 0x1B0);
    const u32 v = b & (b ^ A0);
    MEM_W8(R[28] + 0x1B0, v);
    V0 = v & 0xFF;
}
void n_kl_8001131C(void) { V0 = MEM_R8(0x80062E2Cu) + 1; MEM_W8(0x80062E2Cu, V0); }

/* libgpu primitive set-ups (length +3, code +7) and draw-mode records */
void n_kl_80038308(void) { MEM_W8(A0 + 3, 3); MEM_W8(A0 + 7, 0x74); V0 = 0x74; }
void n_kl_80038228(void) { V0 = MEM_R32(A0) | 0xFFFFFF; MEM_W32(A0, V0); }
void n_kl_8003C200(void) { MEM_W8(A0 + 0x37, 0x4B); MEM_W32(A0 + 0x2C, 0); MEM_W8(A0 + 0x36, 0); V0 = 0x4B; }
void n_kl_8003BF3C(void) {
    const u32 p = MEM_R32(A0 + 0x20);
    MEM_W8(A0 + 0x37, 0x4D); MEM_W8(A0 + 0x36, 6); MEM_W32(A0 + 0x2C, p); V0 = 6;
}
static void kl_set24(u32 code) {
    MEM_W8(A0 + 0x37, code); MEM_W32(A0 + 0x2C, A0 + 0x24); MEM_W8(A0 + 0x24, A1); MEM_W8(A0 + 0x36, 1); V0 = 1;
}
void n_kl_8003C1A0(void) { kl_set24(0x4C); }
void n_kl_8003C1C0(void) { kl_set24(0x46); }
void n_kl_8003C1E0(void) { kl_set24(0x47); }

/* ---- batch 3 ---- */

void n_kl_8003D330(void) {
    if (MEM_R16(A0 + 0xE6) == 0) V0 = 1;
    else V0 = MEM_R8(A0 + 0x46) == 0xFF ? 0 : 1;
}
/* 80041E48 (v, out): the rotation matrix times v (MVMVA), IR1-3 stored */
void n_kl_80041E48(void) {
    gte_write_data(9, MEM_R32(A0)); gte_write_data(10, MEM_R32(A0 + 4)); gte_write_data(11, MEM_R32(A0 + 8));
    gte_command(0x04DA412u);
    gte_swc2(A1, 9); gte_swc2(A1 + 4, 10); gte_swc2(A1 + 8, 11);
}
/* 80041E70 (ir, colour, ir0, out): DPCL */
void n_kl_80041E70(void) {
    gte_write_data(9, MEM_R32(A0)); gte_write_data(10, MEM_R32(A0 + 4)); gte_write_data(11, MEM_R32(A0 + 8));
    gte_write_data(6, MEM_R32(A1));
    gte_write_data(8, A2);
    gte_command(0x0680029u);
    gte_swc2(A3, 22);
}
/* 80041EF8 / 80041F20 (v, out): v squared (SQR, shifted / not), out */
static void kl_sqr(u32 cmd) {
    gte_write_data(9, MEM_R32(A0)); gte_write_data(10, MEM_R32(A0 + 4)); gte_write_data(11, MEM_R32(A0 + 8));
    gte_command(cmd);
    gte_swc2(A1, 25); gte_swc2(A1 + 4, 26); gte_swc2(A1 + 8, 27);
    V0 = A1;
}
void n_kl_80041EF8(void) { kl_sqr(0x0A80428u); }
void n_kl_80041F20(void) { kl_sqr(0x0A00428u); }
/* 80041E98 (c0, c1, c2, ir0; out0, out1, out2 on the stack): DPCT */
void n_kl_80041E98(void) {
    gte_write_data(20, MEM_R32(A0)); gte_write_data(21, MEM_R32(A1)); gte_write_data(22, MEM_R32(A2));
    gte_write_data(6, MEM_R32(A2));
    gte_write_data(8, A3);
    gte_command(0x0F8002Au);
    gte_swc2(MEM_R32(R[29] + 0x10), 20);
    gte_swc2(MEM_R32(R[29] + 0x14), 21);
    gte_swc2(MEM_R32(R[29] + 0x18), 22);
}

void n_kl_80019048(void) {
    const u32 p = MEM_R32(0x80059768u);
    V0 = (MEM_R32(p) & 0xF0FFFFFFu) | 0x22000000u;
    MEM_W32(p, V0);
}
void n_kl_80013BB4(void) {
    if (MEM_R8(A0) != 0) { V0 = 0xFFFF; return; }
    V0 = ((MEM_R8(A0 + 4) << 24) | 0xFFFF) | (MEM_R8(A0 + 5) << 16);
}
void n_kl_80013BE8(void) {
    if (MEM_R8(A0) != 0) { V0 = 0x80000000u; return; }
    V0 = (MEM_R8(A0 + 4) << 24) | (MEM_R8(A0 + 5) << 16) | (MEM_R8(A0 + 6) << 8) | MEM_R8(A0 + 7);
}
/* 80029C34 (dst, src, words): copy */
void n_kl_80029C34(void) {
    u32 d = A0, s = A1;
    const u32 n = A2;
    if (n == 0) return;
    for (u32 i = 0;;) {
        MEM_W32(d, MEM_R32(s));
        s += 4; d += 4; i++;
        if (!(i < n)) break;
        LOOP_POLL(0x80029C50u);
    }
    V0 = 0;
}
/* 8002CEE8 (m): an identity matrix (no translation) */
void n_kl_8002CEE8(void) {
    MEM_W16(A0 + 0x14, 0); MEM_W16(A0 + 0x12, 0); MEM_W16(A0 + 0x10, 0);
    MEM_W32(A0 + 8, 0x1000); MEM_W32(A0 + 4, 0x1000); MEM_W32(A0, 0x1000);
    MEM_W32(A0 + 0x20, 0); MEM_W32(A0 + 0x1C, 0); MEM_W32(A0 + 0x18, 0);
    V0 = 0x1000;
}
void n_kl_80038B08(void) {
    V0 = MEM_R32(0x80061BECu);
    MEM_W32(0x80061BECu, (s32)(A0 - 1) <= 0 ? 0xFFFFFFu : A0 << 1);
}
/* libcard / event bits */
void n_kl_80039BBC(void) {
    const u32 i = A0 & 0xFFFF;
    const u32 p = MEM_R32(0x80062A3Cu);
    MEM_W32(p + 4, MEM_R32(p + 4) | MEM_R32(0x80062A44u + (i << 2)));
    V0 = (s32)i < 3;
}
void n_kl_80039BEC(void) {
    const u32 i = A0 & 0xFFFF;
    const u32 p = MEM_R32(0x80062A3Cu);
    MEM_W32(p + 4, MEM_R32(p + 4) & ~MEM_R32(0x80062A44u + (i << 2)));
    V0 = 1;
}
void n_kl_80039B84(void) {
    const u32 i = A0 & 0xFFFF;
    V0 = (s32)i < 3 ? MEM_R16(MEM_R32(0x80062A40u) + (i << 4)) : 0;
}
void n_kl_80039C20(void) {
    const u32 i = A0 & 0xFFFF;
    if ((s32)i < 3) { MEM_W16(MEM_R32(0x80062A40u) + (i << 4), 0); V0 = 1; }
    else V0 = 0;
}
void n_kl_8003A1D4(void) {
    const u32 p = MEM_R32(0x80062A64u);
    V0 = (MEM_R32(p + 4) & 1) && (MEM_R32(p) & 1) ? 1 : 0;
}
void n_kl_80026514(void) { const u32 i = A0 & 0xFF; V0 = i < 0x1C ? MEM_R32(0x8005B418u + (i << 2)) : 0x800103C0u; }
void n_kl_80026548(void) { const u32 i = A0 & 0xFF; V0 = i < 7 ? MEM_R32(0x8005B498u + (i << 2)) : 0x800103C0u; }
void n_kl_8003D5DC(void) {
    const u32 v = MEM_R32(0x80062B50u);
    V0 = 2;
    if (v != 2) return;
    const u32 q = MEM_R32(0x80062B64u);
    MEM_W16(q, v);
    V0 = MEM_R16(q + 2) | 2;
    MEM_W16(q + 2, V0);
}
void n_kl_80034578(void) {
    if ((s32)A0 < 0) return;
    if ((s32)MEM_R32(0x80060EECu) < (s32)A0) { V0 = 1; return; }
    MEM_W32(0x80060EF0u, A0);
    MEM_W32(0x80061948u, 0x80034C2Cu);
    V0 = 0x80034C2Cu;
}
void n_kl_8003B928(void) {
    const u32 a = MEM_R8(A0 + 0xE3), b = MEM_R8(A0 + 0xE9), c = MEM_R16(A0 + 0xEC);
    V0 = ((u32)((s32)(a + 1) >> 1) << 2) + (((b * 5 + 3) & 0xFFC) + 4) + c;
}
void n_kl_8003CE4C(void) {
    u32 r6 = 0x10, q = 0x8006BE10u;
    for (s32 i = 0;;) {
        if (A0 == q) { V0 = r6; return; }
        r6 += 0x10; i++; q += 0xF0;
        if (!(i < 2)) break;
        LOOP_POLL(0x8003CE70u);
    }
    V0 = 0xFF;
}
void n_kl_80018F8C(void) {
    const u32 v = MEM_R16(MEM_R32(0x80059754u) + (A0 << 1));
    V0 = A1 == 0xFFFFFFFFu ? v : v << (MEM_R32(0x8005977Cu) & 31);
}
/* 8001ACE8 (seq, sep, n): the sequence's play count (+0x20) set, plays (+0x21) cleared */
void n_kl_8001ACE8(void) {
    const u32 p = MEM_R32(0x80064678u + (u32)((s32)(s16)A0 << 2)) + (u32)((s32)(s16)A1 * 0xB0);
    MEM_W8(p + 0x20, A2);
    MEM_W8(p + 0x21, 0);
    V0 = (u32)((s32)(s16)A1 * 0xB0);
}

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

/* ---- batch 4 ---- */

#define SND_SEQ(seq, sep) (MEM_R32(0x80064678u + (u32)((s32)(s16)(seq) << 2)) + (u32)((s32)(s16)(sep) * 0xB0))

void n_kl_8001AD28(void) { V0 = MEM_R8(SND_SEQ(A0, A1) + 0x14); }
void n_kl_8001A658(void) {
    const u32 off = (u32)((s32)(s16)A1 * 0xB0), t = 0x80064678u + (u32)((s32)(s16)A0 << 2);
    MEM_W8(MEM_R32(t) + off + 0x14, 1);
    V0 = off + MEM_R32(t);
    MEM_W32(V0 + 0x98, MEM_R32(V0 + 0x98) & 0xFFFFFFF7u);
}
static void kl_seq_field(u32 o) {
    MEM_W16(0x80065754u, A0);
    const u32 sep = (u32)((s32)(A0 & 0xFF00) >> 8);
    V0 = (u32)(s32)(s16)MEM_R16(MEM_R32(0x80064678u + ((A0 & 0xFF) << 2)) + sep * 0xB0 + o);
}
void n_kl_800237C8(void) { kl_seq_field(0x58); }
void n_kl_80023810(void) { kl_seq_field(0x5A); }

/* 80031BE8 (args): the far colour from the model's colour table (+0x14,
 * index +6 of the header) into GTE RFC/GFC/BFC; the header + 8 */
void n_kl_80031BE8(void) {
    const u32 h = MEM_R32(A0);
    const u32 c = MEM_R32(A0 + 0x14) + ((u32)MEM_R16(h + 6) << 2);
    gte_write_ctrl(13, MEM_R8(c) << 4);
    gte_write_ctrl(14, MEM_R8(c + 1) << 4);
    gte_write_ctrl(15, MEM_R8(c + 2) << 4);
    V0 = h + 8;
}
static void kl_rgba_or(u32 none) {
    if (MEM_R8(A0) != 0) { V0 = none; return; }
    V0 = (MEM_R8(A0 + 4) << 24) | (MEM_R8(A0 + 5) << 16) | (MEM_R8(A0 + 6) << 8) | MEM_R8(A0 + 7);
}
void n_kl_80013C38(void) { kl_rgba_or(0x80808080u); }
void n_kl_80013CCC(void) { kl_rgba_or(0x80808080u); }

void n_kl_80022788(void) {
    const u32 v = (s32)A0 < 0 ? 0 : ((s32)A0 < 64 ? A0 : 0x3F);
    const u32 p = MEM_R32(0x80059754u);
    MEM_W16(p + 0x1AA, (MEM_R16(p + 0x1AA) & 0xC0FF) | ((v & 0x3F) << 8));
    V0 = v;
}
void n_kl_8003A3E8(void) {
    if (MEM_R32(0x80062AC0u) == 0) { V0 = 0; return; }
    const u32 i = (u32)((s32)A0 >> 4);
    V0 = (MEM_R8(i * 240 + MEM_R32(0x80062AA8u) + 0xE8) ^ 8) < 1;
}
void n_kl_80018FC8(void) {
    const u32 p = MEM_R32(0x80059764u);
    MEM_W32(p, MEM_R32(p) & 0xFFF8FFFFu);
    V0 = MEM_R32(0x80059764u);
    MEM_W32(V0, MEM_R32(V0) | (A0 ? 0x30000u : 0x50000u));
}
void n_kl_8003C0B8(void) {
    const u32 c = MEM_R8(A0 + 0x46);
    if (c == 2) {
        MEM_W8(A0 + 0x37, 0x44); MEM_W32(A0 + 0x2C, A0 + 0x51); MEM_W8(A0 + 0x36, 2); V0 = A0 + 0x51;
    } else if (c == 3) {
        MEM_W8(A0 + 0x37, 0x4D); MEM_W32(A0 + 0x2C, A0 + 0x5D); MEM_W8(A0 + 0x36, 6); V0 = 6;
    } else V0 = 0x4D;
}
/* 80041F8C (matrix, v, out): v by the matrix's first column words
 * (OP with the rotation matrix's diagonal loaded from it), the rotation
 * matrix's words 0, 2, 4 restored */
void n_kl_80041F8C(void) {
    const u32 r0 = gte_read_ctrl(0), r2 = gte_read_ctrl(2), r4 = gte_read_ctrl(4);
    gte_write_ctrl(0, MEM_R32(A0)); gte_write_ctrl(2, MEM_R32(A0 + 4)); gte_write_ctrl(4, MEM_R32(A0 + 8));
    gte_write_data(11, MEM_R32(A1 + 8)); gte_write_data(9, MEM_R32(A1)); gte_write_data(10, MEM_R32(A1 + 4));
    gte_command(0x178000Cu);
    gte_swc2(A2, 25); gte_swc2(A2 + 4, 26); gte_swc2(A2 + 8, 27);
    gte_write_ctrl(0, r0); gte_write_ctrl(2, r2); gte_write_ctrl(4, r4);
}
/* (out, a, b): the midpoint of two s16 vectors (five copies) */
static void kl_mid(void) {
    for (u32 k = 0; k < 6; k += 2) {
        const s32 s = (s32)(s16)MEM_R16(A1 + k) + (s32)(s16)MEM_R16(A2 + k);
        V0 = (u32)((s + (s32)((u32)s >> 31)) >> 1);
        MEM_W16(A0 + k, V0);
    }
}
void n_kl_8003FC00(void) { kl_mid(); }
void n_kl_80040604(void) { kl_mid(); }
void n_kl_8004CEB4(void) { kl_mid(); }
void n_kl_8004D88C(void) { kl_mid(); }
void n_kl_80051228(void) { kl_mid(); }
/* 8001BEC8 (adsr1, adsr2, out): an SPU envelope's fields */
void n_kl_8001BEC8(void) {
    const u32 a = A0, b = A1, o = A2;
    MEM_W16(o + 0xA, a & 0x8000);
    MEM_W16(o + 0xC, b & 0x8000);
    MEM_W16(o + 0x10, b & 0x4000);
    MEM_W16(o + 0xE, b & 0x20);
    MEM_W16(o + 0, ((a & 0xFFFF) >> 8) & 0x7F);
    MEM_W16(o + 2, ((a & 0xFFFF) >> 4) & 0xF);
    MEM_W16(o + 4, a & 0xF);
    V0 = (b >> 6) & 0x7F;
    MEM_W16(o + 6, V0);
    MEM_W16(o + 8, b & 0x1F);
}
/* 8003A16C: clear the card's +0xA, then a short count-down delay (kept
 * in the frame) */
void n_kl_8003A16C(void) {
    FRAME(0x10);
    MEM_W16(MEM_R32(0x80062A60u) + 0xA, 0);
    MEM_W32(sp, 0xA);
    MEM_W32(sp, MEM_R32(sp) - 1);
    V0 = 0;
    if (MEM_R32(sp) == 0xFFFFFFFFu) return;
    for (;;) {
        MEM_W32(sp, MEM_R32(sp) - 1);
        if (MEM_R32(sp) == 0xFFFFFFFFu) break;
        LOOP_POLL(0x8003A1C0u);
    }
}
static u32 kl_s14(u32 v) { v &= 0xFFFF; return v < 0x4000 ? v : v - 0x8000; }
void n_kl_80020738(void) {
    const u32 p = MEM_R32(0x80059754u) + (A0 << 4);
    const u32 a = MEM_R16(p), b = MEM_R16(p + 2);
    MEM_W16(A1, kl_s14(a));
    MEM_W16(A2, kl_s14(b));
    V0 = b < 0x4000 ? 0x8000 : b - 0x8000;
}
void n_kl_800205A4(void) {
    if ((A0 & 0xFFFF) >= 0x18) { V0 = 0xFFFFFFFFu; return; }
    const u32 s = (u32)(s32)(s16)A0;
    MEM_W16(0x80065472u + (s << 4), A2);
    const u32 f = MEM_R8(0x80065450u + s);
    MEM_W16(0x80065470u + (s << 4), A1);
    MEM_W8(0x80065450u + s, f | 3);
    V0 = 0;
}
void n_kl_80025580(void) {
    V0 = 0xFFFFFFFFu;
    if (A0 >= 0x18) return;
    const u32 o = A0 * 56;
    if ((u32)(s32)(s16)MEM_R16(0x80064F28u + o) != (u32)((s32)A1 >> 8)) return;
    if ((u32)(s32)(s16)MEM_R16(0x80064F24u + o) != (A1 & 0xFF)) return;
    if ((s16)MEM_R16(0x80064F1Eu + o) == (s16)A2) V0 = 0;
}

/* ---- batch 5 ---- */

/* 8001ABD8 (addr): is addr inside one of the blocks of the list at
 * 0x8005983C (8 bytes each: start | flags, size; 0x80000000 skip,
 * 0x40000000 end) */
void n_kl_8001ABD8(void) {
    u32 p = MEM_R32(0x8005983Cu);
    if (p == 0) { V0 = 0; return; }
    for (;;) {
        const u32 w = MEM_R32(p);
        if (!(w & 0x80000000u)) {
            if (w & 0x40000000u) { V0 = 0; return; }
            const u32 s = w & 0x0FFFFFFFu;
            V0 = 1;
            if (!(s < A0)) return;
            if (A0 < s + MEM_R32(p + 4)) return;
        }
        p += 8;
        LOOP_POLL(0x8001AC44u);
    }
}
/* 8002CE78 (parent, coord): a coordinate system set up from the default
 * matrix (0x80065B90), linked to its parent (unless that is 0 or 1) */
void n_kl_8002CE78(void) {
    const u32 c = A1;
    for (u32 k = 0; k < 0x20; k += 4) MEM_W32(c + 4 + k, MEM_R32(0x80065B90u + k));
    MEM_W32(c + 0x48, A0);
    MEM_W32(c, 0);
    V0 = MEM_R32(0x80065BA8u);
    if (!(A0 < 2)) { V0 = MEM_R32(c + 0x48); MEM_W32(V0 + 0x4C, c); }
}
/* 80011298: the pad lock count down; at 0 with the mouse button newly
 * pressed (0x80062DC4 bit 5 not held before), the mouse reset */
void n_kl_80011298(void) {
    const u32 h = MEM_R16(0x80062DBCu);
    if (h & 0x7FFF) { V0 = h - 1; MEM_W16(0x80062DBCu, V0); return; }
    V0 = MEM_R32(0x80062DC4u) & 0x20;
    if (V0 == 0) return;
    if (MEM_R32(0x80062DA0u) & 0x20) { V0 = 0xFFFFFFFFu; return; }
    MEM_W32(0x80062DDCu, 0xFFFFFFFFu);
    MEM_W32(0x80062DE0u, 0xFFFFFFFFu);
    MEM_W8(0x80062E2Cu, 1);
    MEM_W16(0x80062E2Eu, 0);
    V0 = 1;
}
/* 800181B4 (bitmap): over 15 bytes, the highest and lowest set bit
 * positions within a byte (low half, high half) */
void n_kl_800181B4(void) {
    u32 p = A0, r7 = 0, r3 = 7;
    for (s32 r8 = 14;;) {
        u32 r6 = 1;
        const u32 b = MEM_R8(p);
        for (s32 r5 = 7;;) {
            if ((u32)((s32)b >> (r5 & 31)) & 1) {
                if (r6 == 0) {
                    if (r5 < (s32)(r3 & 0xFFFF)) r3 = (u32)r5;
                } else {
                    if ((s32)(r7 & 0xFFFF) < r5) r7 = (u32)r5;
                    r6 = 0;
                    if (r5 < (s32)(r3 & 0xFFFF)) r3 = (u32)r5;
                }
            }
            r5--;
            if (r5 < 0) break;
            LOOP_POLL(0x80018224u);
        }
        r8--; p++;
        if (r8 < 0) break;
        LOOP_POLL(0x80018230u);
    }
    V0 = (r3 << 16) | (r7 & 0xFFFF);
}
/* 80041B98 (x, out mantissa, out shift): x normalised for the square
 * root table (0x80062B90) */
void n_kl_80041B98(void) {
    gte_write_data(30, A0);
    const u32 lz = gte_read_data(31);
    if (lz == 0x20 || lz == 0) { V0 = 0xFFFFFFFFu; return; }
    const u32 e = lz & 0xFFFFFFFEu;
    const u32 sh = (u32)((s32)(0x1F - e) >> 1);
    const s32 d = (s32)e - 24;
    const u32 m = d >= 0 ? A0 << (d & 31) : (u32)((s32)A0 >> ((24 - e) & 31));
    const u32 t = (u32)(s32)(s16)MEM_R16(0x80062B90u + ((m - 0x40) << 1));
    MEM_W32(A2, sh);
    MEM_W32(A1, t);
    V0 = 1;
}
/* 800384BC (dst): copy the three libgpu tables (16, 16, 32 words) */
void n_kl_800384BC(void) {
    static const u32 src[3] = { 0x80061AA0u, 0x80061AE0u, 0x80061B24u };
    static const u32 off[3] = { 0, 0x40, 0x80 }, cnt[3] = { 16, 16, 32 }, pc[3] = { 0x800384E0u, 0x8003850Cu, 0x80038538u };
    for (int t = 0; t < 3; t++)
        for (u32 i = 0;;) {
            MEM_W32(A0 + off[t] + i * 4, MEM_R32(src[t] + i * 4));
            if (++i == cnt[t]) break;
            LOOP_POLL(pc[t]);
        }
    V0 = A0;
}
/* 80039AE8 (port, value, flags): a card port's mode word */
void n_kl_80039AE8(void) {
    const u32 i = A0 & 0xFFFF;
    if (!((s32)i < 3)) { V0 = 0; return; }
    const u32 q = MEM_R32(0x80062A40u) + (i << 4);
    MEM_W16(q + 4, 0);
    MEM_W16(q + 8, A1);
    u32 m = 0x48;
    if (i < 2) {
        if (A2 & 0x10) m = 0x49;
        if (!(A2 & 1)) m |= 0x100;
    } else if (!(A2 & 1)) m = 0x248;
    if (A2 & 0x1000) m |= 0x10;
    MEM_W16(MEM_R32(0x80062A40u) + (i << 4) + 4, m);
    V0 = 1;
}
/* (out, a, b): the midpoint of two vertices with colours */
static void kl_mid_col(void) {
    for (u32 k = 0; k < 6; k += 2) {
        const s32 s = (s32)(s16)MEM_R16(A1 + k) + (s32)(s16)MEM_R16(A2 + k);
        MEM_W16(A0 + k, (u32)((s + (s32)((u32)s >> 31)) >> 1));
    }
    for (u32 k = 8; k < 0xB; k++) MEM_W8(A0 + k, (MEM_R8(A1 + k) + MEM_R8(A2 + k)) >> 1);
    V0 = MEM_R8(A1 + 0xB);
    MEM_W8(A0 + 0xB, V0);
}
void n_kl_8003190C(void) { kl_mid_col(); }
void n_kl_800538C4(void) { kl_mid_col(); }
/* 80013364 (port, slot): a pad's mode bytes into its buffer */
void n_kl_80013364(void) {
    const u32 p = A0 & 0xFF;
    const u32 buf = MEM_R32(R[28] + (p ? 0x1AC : 0x1A8));
    if (MEM_R32(R[28] + 0x1B4 + (p << 2)) & 0x40) {
        const u32 s = A1 & 0xFF;
        MEM_W8(buf + s, s ? MEM_R16(0x80063C60u + (p << 3) + (s << 2) + 2) : 1);
        V0 = 2;
        return;
    }
    for (u32 k = 0;;) {
        MEM_W8(buf + k, MEM_R8(R[28] + 0x40 + k));
        if (++k == 4) break;
        LOOP_POLL(0x800133FCu);
    }
    V0 = 1;
}
/* 8001BF24 (fields, out adsr1, out adsr2): an SPU envelope from fields */
void n_kl_8001BF24(void) {
    const u32 e = A0;
    const u32 r5 = MEM_R16(e + 0xC) ? 0xFFFF8000u : 0;
    const u32 r4 = MEM_R16(e + 0xA) ? 0xFFFF8000u : 0;
    u32 r8 = r5;
    if (MEM_R16(e + 0x10)) r8 = r5 | 0x4000;
    if (MEM_R16(e + 0xE)) r8 |= 0x20;
    const u32 a = r4 | ((MEM_R16(e) << 8) & 0x7F00) | ((MEM_R16(e + 2) << 4) & 0xF0) | (MEM_R16(e + 4) & 0xF);
    V0 = r8 | ((MEM_R16(e + 6) << 6) & 0x1FC0) | (MEM_R16(e + 8) & 0x1F);
    MEM_W16(A1, a);
    MEM_W16(A2, V0);
}

/* ---- batch 6: subdivision emit helpers ---- */

/* (v0, v1, v2, work): project a flat triangle (RTPT; flags into work
 * + fo, give up if negative; with nclip, also if facing edge-on) and
 * emit it as a POLY_F3 (colour work + cs) linked into the ordering table
 * (the entry kept in work + to) at SZ3 / 4 shifted */
static void kl_emit_f3(u32 cs, u32 fo, u32 to, int nclip) {
    const u32 w = A3;
    gte_write_data(0, MEM_R32(A0)); gte_write_data(1, MEM_R32(A0 + 4));
    gte_write_data(2, MEM_R32(A1)); gte_write_data(3, MEM_R32(A1 + 4));
    gte_write_data(4, MEM_R32(A2)); gte_write_data(5, MEM_R32(A2 + 4));
    gte_command(0x0280030u);
    const u32 p = MEM_R32(w + 0x14);
    MEM_W32(p + 4, MEM_R32(w + cs));
    MEM_W8(p + 3, 4);
    MEM_W8(p + 7, 0x20);
    MEM_W32(w + fo, gte_read_ctrl(31));
    V0 = MEM_R32(w + fo);
    if ((s32)V0 < 0) return;
    if (nclip) {
        gte_command(0x1400006u);
        if (gte_read_data(24) == 0) return;
    }
    gte_command(0x158002Du);
    gte_swc2(p + 8, 12); gte_swc2(p + 0xC, 13); gte_swc2(p + 0x10, 14);
    gte_swc2(w + 0x18, 7);
    const u32 tag = MEM_R32(w + 0x10) + ((u32)((s32)MEM_R32(w + 0x18) >> (MEM_R32(w + 0xC) & 31)) << 2);
    MEM_W32(w + to, tag);
    MEM_W32(p, (MEM_R32(tag) & 0xFFFFFFu) | 0x04000000u);
    MEM_W32(MEM_R32(w + to), p & 0xFFFFFFu);
    V0 = MEM_R32(w + 0x14) + 0x14;
    MEM_W32(w + 0x14, V0);
}
void n_kl_8003FB04(void) { kl_emit_f3(0x40, 0x28, 0x38, 1); }
void n_kl_8004CDB8(void) { kl_emit_f3(0x40, 0x28, 0x38, 1); }
void n_kl_8005112C(void) { kl_emit_f3(0x40, 0x28, 0x38, 1); }
void n_kl_80040508(void) { kl_emit_f3(0x3C, 0x24, 0x34, 1); }
void n_kl_8004D790(void) { kl_emit_f3(0x3C, 0x24, 0x34, 1); }

/* the same for a Gouraud triangle (POLY_G3, each vertex's colour at +8) */
static void kl_emit_g3(u32 fo, u32 to, int nclip) {
    const u32 w = A3;
    gte_write_data(0, MEM_R32(A0)); gte_write_data(1, MEM_R32(A0 + 4));
    gte_write_data(2, MEM_R32(A1)); gte_write_data(3, MEM_R32(A1 + 4));
    gte_write_data(4, MEM_R32(A2)); gte_write_data(5, MEM_R32(A2 + 4));
    gte_command(0x0280030u);
    const u32 p = MEM_R32(w + 0x14);
    MEM_W32(p + 4, MEM_R32(A0 + 8));
    MEM_W8(p + 3, 6);
    MEM_W8(p + 7, 0x30);
    MEM_W32(w + fo, gte_read_ctrl(31));
    V0 = MEM_R32(w + fo);
    if ((s32)V0 < 0) return;
    if (nclip) {
        gte_command(0x1400006u);
        if (gte_read_data(24) == 0) return;
    }
    gte_command(0x158002Du);
    gte_swc2(p + 8, 12); gte_swc2(p + 0x10, 13); gte_swc2(p + 0x18, 14);
    gte_swc2(w + 0x18, 7);
    MEM_W32(p + 0xC, MEM_R32(A1 + 8));
    MEM_W32(p + 0x14, MEM_R32(A2 + 8));
    const u32 tag = MEM_R32(w + 0x10) + ((u32)((s32)MEM_R32(w + 0x18) >> (MEM_R32(w + 0xC) & 31)) << 2);
    MEM_W32(w + to, tag);
    MEM_W32(p, (MEM_R32(tag) & 0xFFFFFFu) | 0x06000000u);
    MEM_W32(MEM_R32(w + to), p & 0xFFFFFFu);
    V0 = MEM_R32(w + 0x14) + 0x1C;
    MEM_W32(w + 0x14, V0);
}
void n_kl_800316CC(void) { kl_emit_g3(0x24, 0x34, 0); }
void n_kl_800537B4(void) { kl_emit_g3(0x28, 0x38, 1); }

/* 800301FC (m): the largest magnitude of the words at +8..+0x1C */
void n_kl_800301FC(void) {
    u32 r = MEM_R32(A0 + 8);
    if ((s32)r < 0) r = 0u - r;
    for (u32 o = 0xC; o <= 0x1C; o += 4) {
        u32 v = MEM_R32(A0 + o);
        if ((s32)v < 0) v = 0u - v;
        if ((s32)r < (s32)v) r = v;
    }
    V0 = r;
}

/* ---- batch 7 ---- */

/* 8003BF58 (p): per group (+0xE9 of them), the slots of the 6 at +0x20
 * that belong to it marked 0xFF up to the group's limit (+4 table, +2,
 * 0 counting as 1) and the rest given the group number, into +0x5D */
void n_kl_8003BF58(void) {
    const u32 p = A0;
    u32 i = 0, r10 = 0;
    if (MEM_R8(p + 0xE9) != 0) {
        for (;;) {
            u32 s = MEM_R32(p + 0x20);
            s32 cnt = 0;
            for (s32 k = 5;;) {
                if (MEM_R8(s) == i) cnt++;
                s++; k--;
                if (k < 0) break;
                LOOP_POLL(0x8003BF94u);
            }
            s32 lim = (s32)MEM_R8(MEM_R32(p + 4) + r10 + 2);
            if (lim == 0) lim = 1;
            s = MEM_R32(p + 0x20);
            for (s32 j = 0;;) {
                if (MEM_R8(s) == i) {
                    if (cnt < lim) { MEM_W8(p + 0x5D + (u32)j, 0xFF); cnt--; }
                    else MEM_W8(p + 0x5D + (u32)j, i);
                }
                s++; j++;
                if (!(j < 6)) break;
                LOOP_POLL(0x8003BFF4u);
            }
            i++; r10 += 5;
            if (!((s32)i < (s32)MEM_R8(p + 0xE9))) break;
            LOOP_POLL(0x8003C008u);
        }
    }
    MEM_W8(p + 0x46, 0xFE);
    V0 = 0;
}
/* 8001E868 (centre note, note, centre fine?, fine): an SPU pitch from
 * the octave / semitone tables (0x80059CC4, 0x80059CDC) */
void n_kl_8001E868(void) {
    const u32 r3a = (A3 + A1) & 0xFFFF;
    const u32 r6 = (A2 + (r3a >> 7) - A0) << 16;
    const s32 n = (s32)r6 >> 16;
    const s32 hi = (s32)(((s64)n * 0x2AAAAAAB) >> 32);
    const s32 oct = (hi >> 1) - ((s32)r6 >> 31);
    s32 sh = oct - 2;
    s32 semi = n - oct * 12;
    s32 r3 = semi;
    if ((s32)((u32)semi << 16) < 0) { r3 = semi + 12; sh = oct - 3; }
    const u32 t1 = MEM_R16(0x80059CC4u + (u32)((s32)((u32)r3 << 16) >> 15));
    const u32 t2 = MEM_R16(0x80059CDCu + ((r3a & 0x7F) << 1));
    u32 r5 = (u32)((s32)(t1 * t2) >> 16);
    const s32 s = (s16)sh;
    if (s < 0) {
        const u32 k = (u32)-s;
        r5 = (r5 + (1u << ((k - 1) & 31))) >> (k & 31);
    } else r5 = 0x3FFF;
    V0 = r5 & 0xFFFF;
}
/* 8001A558 (seq, sep): a sequence back to its start: one play, the play,
 * pause, mute and stop flags cleared (0x100, 8, 2, 4, 0x200), the read
 * pointer at the start, playing (1) */
void n_kl_8001A558(void) {
    const u32 t = 0x80064678u + (u32)((s32)(s16)A0 << 2), off = (u32)((s32)(s16)A1 * 0xB0);
    const u32 s = MEM_R32(t) + off;
    MEM_W8(s + 0x20, 1);
    MEM_W8(s + 0x21, 0);
    static const u32 clr[5] = { 0xFFFFFEFFu, 0xFFFFFFF7u, 0xFFFFFFFDu, 0xFFFFFFFBu, 0xFFFFFDFFu };
    for (int k = 0; k < 5; k++) { const u32 f = MEM_R32(t) + off + 0x98; MEM_W32(f, MEM_R32(f) & clr[k]); }
    const u32 st = MEM_R32(s + 4);
    MEM_W8(s + 0x14, 1);
    MEM_W32(s, st);
    const u32 f = off + MEM_R32(t) + 0x98;
    V0 = MEM_R32(f) | 1;
    MEM_W32(f, V0);
}
/* 8002D238 (m, v, out): out = m times the 3x3 s16 matrix v, column by
 * column (MVMVA with the rotation matrix set from m) */
void n_kl_8002D238(void) {
    for (int k = 0; k < 5; k++) gte_write_ctrl(k, MEM_R32(A0 + (u32)k * 4));
    const u32 v = A1, o = A2;
    gte_write_data(0, MEM_R16(v) | (MEM_R32(v + 4) & 0xFFFF0000u));
    gte_write_data(1, MEM_R32(v + 0xC));
    gte_command(0x0486012u);
    const u32 c0x = gte_read_data(9), c0y = gte_read_data(10), c0z = gte_read_data(11);
    gte_write_data(0, MEM_R16(v + 2) | (MEM_R32(v + 8) << 16));
    gte_write_data(1, (u32)(s32)(s16)MEM_R16(v + 0xE));
    gte_command(0x0486012u);
    const u32 c1x = gte_read_data(9), c1y = gte_read_data(10), c1z = gte_read_data(11);
    gte_write_data(0, MEM_R16(v + 4) | (MEM_R32(v + 8) & 0xFFFF0000u));
    gte_write_data(1, MEM_R32(v + 0x10));
    gte_command(0x0486012u);
    MEM_W32(o, (c1x << 16) | (c0x & 0xFFFF));
    MEM_W32(o + 0xC, (c1z << 16) | (c0z & 0xFFFF));
    const u32 c2x = gte_read_data(9), c2y = gte_read_data(10);
    MEM_W32(o + 4, (c2x & 0xFFFF) | (c0y << 16));
    MEM_W32(o + 8, (c1y & 0xFFFF) | (c2y << 16));
    gte_swc2(o + 0x10, 11);
    V0 = o;
}

/* ---- batch 8: off-screen tests ---- */

/* (verts, work): the screen bounding box of n projected vertices (x at
 * +8 + k*stride, y 2 bytes on) into work (x min / max at mnx / mnx + 4,
 * y at mnx + 2 / mnx + 6), outside the limits (work + lim, + lim + 2,
 * each +-) -> 1. The y tests' early-outs are backward branches in some
 * copies (polled at pcy1 / pcy2). */
static int kl_span(u32 v, u32 w, u32 o, u32 stride, int n, u32 mn, u32 lim) {
    const u32 a = MEM_R16(v + o), b = MEM_R16(v + o + stride);
    if ((s16)b < (s16)a) { MEM_W16(w + mn + 4, a); MEM_W16(w + mn, b); }
    else { MEM_W16(w + mn, a); MEM_W16(w + mn + 4, b); }
    for (int k = 2; k < n; k++) {
        const u32 c = MEM_R16(v + o + stride * (u32)k);
        if ((s16)MEM_R16(w + mn + 4) < (s16)c) MEM_W16(w + mn + 4, c);
        else if ((s16)c < (s16)MEM_R16(w + mn)) MEM_W16(w + mn, c);
    }
    const s32 l = (s16)MEM_R16(w + lim);
    if ((s16)MEM_R16(w + mn + 4) < -l) return 1;
    if (l < (s16)MEM_R16(w + mn)) return 2;
    return 0;
}
static void kl_offscreen(u32 stride, int n, u32 mn, u32 lim, u32 pcy1, u32 pcy2) {
    if (kl_span(A0, A1, 8, stride, n, mn, lim)) { V0 = 1; return; }
    const int r = kl_span(A0, A1, 0xA, stride, n, mn + 2, lim + 2);
    if (r && pcy1) LOOP_POLL(r == 1 ? pcy1 : pcy2);
    V0 = r ? 1 : 0;
}
void n_kl_800403B8(void) { kl_offscreen(4, 3, 0x28, 0x30, 0x800404E4u, 0x800404F8u); }
void n_kl_8004D640(void) { kl_offscreen(4, 3, 0x28, 0x30, 0x8004D76Cu, 0x8004D780u); }
void n_kl_8003F944(void) { kl_offscreen(4, 4, 0x2C, 0x34, 0x8003FAE0u, 0x8003FAF4u); }
void n_kl_8004CBF8(void) { kl_offscreen(4, 4, 0x2C, 0x34, 0x8004CD94u, 0x8004CDA8u); }
void n_kl_80050F6C(void) { kl_offscreen(4, 4, 0x2C, 0x34, 0x80051108u, 0x8005111Cu); }
void n_kl_800317C0(void) { kl_offscreen(8, 3, 0x28, 0x30, 0, 0); }

/* ---- batch 9: lit triangle drivers (GsSortObject's, an older layout:
 * args +0 the header (count << 16, list offset in words), +4 the ordering
 * table, +8 shift, +0xC depth offset, +0x10 packets, +0x14 list base,
 * +0x18 vertices, +0x1C normals; the header is not advanced) ---- */

/* 8002E7B8: flat triangles lit by one normal (records of 0xC: colour,
 * vertex 0 / normal, vertices 1 / 2), semi-transparent colour code */
void n_kl_8002E7B8(void) {
    const u32 a = A0, hdr = MEM_R32(a);
    u32 n = MEM_R32(hdr) >> 16;
    u32 rec = MEM_R32(a + 0x14) + (MEM_R32(hdr + 4) << 2);
    u32 pk = MEM_R32(a + 0x10);
    if (n != 0) {
        const u32 base = MEM_R32(MEM_R32(a + 4) + 4), zoff = MEM_R32(a + 0xC), sh = MEM_R32(a + 8);
        const u32 verts = MEM_R32(a + 0x18), norms = MEM_R32(a + 0x1C);
        u32 w0 = MEM_R32(rec + 4), w1 = MEM_R32(rec + 8);
        for (;;) {
            const u32 p0 = verts + ((w0 >> 16) << 3), p1 = verts + ((w1 & 0xFFFF) << 3), p2 = verts + ((w1 >> 16) << 3);
            gte_write_data(0, MEM_R32(p0)); gte_write_data(1, MEM_R32(p0 + 4));
            gte_write_data(2, MEM_R32(p1)); gte_write_data(3, MEM_R32(p1 + 4));
            gte_write_data(4, MEM_R32(p2)); gte_write_data(5, MEM_R32(p2 + 4));
            const u32 pn = norms + ((w0 & 0xFFFF) << 3);
            gte_command(0x0280030u);
            gte_write_data(6, MEM_R32(rec) | 0x02000000u);
            rec += 0xC;
            w0 = MEM_R32(rec + 4); w1 = MEM_R32(rec + 8);
            if ((s32)gte_read_ctrl(31) >= 0) {
                gte_command(0x1400006u);
                if ((s32)gte_read_data(24) > 0) {
                    gte_command(0x158002Du);
                    gte_write_data(0, MEM_R32(pn)); gte_write_data(1, MEM_R32(pn + 4));
                    const u32 z = gte_read_data(7);
                    gte_command(0x108041Bu);
                    const u32 tag = ((((z - zoff) >> (sh & 31)) & 0xFFFF) << 2) + base;
                    const u32 old = MEM_R32(tag);
                    MEM_W32(pk, 0x04000000u | ((old << 8) >> 8));
                    MEM_W32(tag, (((pk ^ old) << 8) >> 8) ^ old);
                    gte_swc2(pk + 8, 12); gte_swc2(pk + 0xC, 13); gte_swc2(pk + 0x10, 14);
                    gte_swc2(pk + 4, 22);
                    pk += 0x14;
                }
            }
            if (--n == 0) break;
            LOOP_POLL(0x8002E920u);
        }
    }
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 8;
}

/* 8002E298: Gouraud triangles, one normal lighting three colours
 * (records of 0x14: colours 0-2, vertex 0 / normal, vertices 1 / 2) */
void n_kl_8002E298(void) {
    const u32 a = A0, hdr = MEM_R32(a);
    u32 n = MEM_R32(hdr) >> 16;
    u32 rec = MEM_R32(a + 0x14) + (MEM_R32(hdr + 4) << 2);
    u32 pk = MEM_R32(a + 0x10);
    if (n != 0) {
        const u32 base = MEM_R32(MEM_R32(a + 4) + 4), zoff = MEM_R32(a + 0xC), sh = MEM_R32(a + 8);
        const u32 verts = MEM_R32(a + 0x18), norms = MEM_R32(a + 0x1C);
        u32 w0 = MEM_R32(rec + 0xC), w1 = MEM_R32(rec + 0x10);
        for (;;) {
            const u32 p0 = verts + ((w0 >> 16) << 3), p1 = verts + ((w1 & 0xFFFF) << 3), p2 = verts + ((w1 >> 16) << 3);
            gte_write_data(0, MEM_R32(p0)); gte_write_data(1, MEM_R32(p0 + 4));
            gte_write_data(2, MEM_R32(p1)); gte_write_data(3, MEM_R32(p1 + 4));
            gte_write_data(4, MEM_R32(p2)); gte_write_data(5, MEM_R32(p2 + 4));
            const u32 pn = norms + ((w0 & 0xFFFF) << 3);
            gte_command(0x0280030u);
            const u32 c0 = MEM_R32(rec), c1 = MEM_R32(rec + 4), c2 = MEM_R32(rec + 8);
            gte_write_data(6, c0);
            rec += 0x14;
            w0 = MEM_R32(rec + 0xC);
            if ((s32)gte_read_ctrl(31) >= 0) {
                gte_command(0x1400006u);
                if ((s32)gte_read_data(24) > 0) {
                    gte_command(0x158002Du);
                    gte_write_data(0, MEM_R32(pn)); gte_write_data(1, MEM_R32(pn + 4));
                    const u32 z = gte_read_data(7);
                    gte_command(0x108041Bu);
                    const u32 tag = ((((z - zoff) >> (sh & 31)) & 0xFFFF) << 2) + base;
                    const u32 old = MEM_R32(tag);
                    MEM_W32(pk, 0x06000000u | ((old << 8) >> 8));
                    MEM_W32(tag, (((pk ^ old) << 8) >> 8) ^ old);
                    gte_swc2(pk + 8, 12); gte_swc2(pk + 4, 22);
                    gte_write_data(6, c1);
                    gte_command(0x108041Bu);
                    gte_swc2(pk + 0x10, 13); gte_swc2(pk + 0xC, 22);
                    gte_write_data(6, c2);
                    gte_command(0x108041Bu);
                    gte_swc2(pk + 0x18, 14); gte_swc2(pk + 0x14, 22);
                    pk += 0x1C;
                }
            }
            w1 = MEM_R32(rec + 0x10);
            if (--n == 0) break;
            LOOP_POLL(0x8002E420u);
        }
    }
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 8;
}

/* 8002E948: textured quads lit by one normal (records of 0x18: four
 * UV / CLUT / tpage words, vertices 0 / 1, vertices 2 / 3; the normal
 * index in the high half of the fourth word), NCDS on grey 0x2E808080 */
void n_kl_8002E948(void) {
    const u32 a = A0, hdr = MEM_R32(a);
    u32 n = MEM_R32(hdr) >> 16;
    u32 rec = MEM_R32(a + 0x14) + (MEM_R32(hdr + 4) << 2);
    u32 pk = MEM_R32(a + 0x10);
    if (n != 0) {
        const u32 base = MEM_R32(MEM_R32(a + 4) + 4);
        gte_write_data(6, 0x2E808080u);
        const u32 zoff = MEM_R32(a + 0xC), sh = MEM_R32(a + 8);
        const u32 verts = MEM_R32(a + 0x18), norms = MEM_R32(a + 0x1C);
        u32 w0 = MEM_R32(rec + 0x10), w1 = MEM_R32(rec + 0x14);
        for (;;) {
            const u32 p0 = verts + ((w0 & 0xFFFF) << 3), p1 = verts + ((w0 >> 16) << 3), p2 = verts + ((w1 & 0xFFFF) << 3);
            gte_write_data(0, MEM_R32(p0)); gte_write_data(1, MEM_R32(p0 + 4));
            gte_write_data(2, MEM_R32(p1)); gte_write_data(3, MEM_R32(p1 + 4));
            gte_write_data(4, MEM_R32(p2)); gte_write_data(5, MEM_R32(p2 + 4));
            gte_command(0x0280030u);
            const u32 p3 = verts + ((w1 >> 16) << 3);
            rec += 0x18;
            w0 = MEM_R32(rec + 0x10); w1 = MEM_R32(rec + 0x14);
            if ((s32)gte_read_ctrl(31) < 0) goto next;
            gte_command(0x1400006u);
            gte_write_data(0, MEM_R32(p3)); gte_write_data(1, MEM_R32(p3 + 4));
            if ((s32)gte_read_data(24) <= 0) goto next;
            gte_swc2(pk + 8, 12); gte_swc2(pk + 0x10, 13); gte_swc2(pk + 0x18, 14);
            gte_command(0x0180001u);
            {
                const u32 r = rec - 0x18;
                const u32 t3 = MEM_R32(r + 0xC);
                const u32 pn = norms + ((t3 >> 16) << 3);
                MEM_W32(pk + 0x24, t3);
                MEM_W32(pk + 0xC, MEM_R32(r));
                MEM_W32(pk + 0x1C, MEM_R32(r + 8));
                MEM_W32(pk + 0x14, MEM_R32(r + 4));
                if ((s32)gte_read_ctrl(31) < 0) goto next;
                gte_command(0x168002Eu);
                gte_write_data(0, MEM_R32(pn)); gte_write_data(1, MEM_R32(pn + 4));
                const u32 z = gte_read_data(7);
                gte_command(0x108041Bu);
                const u32 tag = ((((z - zoff) >> (sh & 31)) & 0xFFFF) << 2) + base;
                const u32 old = MEM_R32(tag);
                MEM_W32(pk, 0x09000000u | ((old << 8) >> 8));
                MEM_W32(tag, (((pk ^ old) << 8) >> 8) ^ old);
                gte_swc2(pk + 0x20, 14); gte_swc2(pk + 4, 22);
                pk += 0x28;
            }
        next:
            if (--n == 0) break;
            LOOP_POLL(0x8002EAFCu);
        }
    }
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 8;
}

/* 8002EC48 (args): Gouraud triangles from vertices already projected
 * (args+0x1C: screen xy, then SZ; -1 = not visible) lit per vertex: each
 * normal (args+0x24) through a diagonal matrix of the triangle's colour
 * bytes (MVMVA), clamped to 255 (records of 0x10: colour, then three
 * words of vertex << 16 | normal) */
void n_kl_8002EC48(void) {
    const u32 a = A0, hdr = MEM_R32(a);
    u32 pk = MEM_R32(a + 0x10);
    u32 n = MEM_R16(hdr + 2);
    u32 rec = MEM_R32(a + 0x14) + (MEM_R32(hdr + 4) << 2);
    const u32 pv = MEM_R32(a + 0x1C), norms = MEM_R32(a + 0x24);
    if (n != 0) {
        for (;;) {
            const u32 w[3] = { MEM_R32(rec + 4), MEM_R32(rec + 8), MEM_R32(rec + 0xC) };
            u32 v[3];
            int ok = 1;
            for (int k = 0; k < 3 && ok; k++) {
                v[k] = pv + ((w[k] >> 16) << 3);
                const u32 sz = MEM_R32(v[k] + 4);
                if (sz == 0xFFFFFFFFu) ok = 0;
                else gte_write_data(17 + k, sz);
            }
            if (ok) {
                const u32 s0 = MEM_R32(v[0]), s1 = MEM_R32(v[1]), s2 = MEM_R32(v[2]);
                gte_write_data(12, s0); gte_write_data(13, s1); gte_write_data(14, s2);
                gte_command(0x1400006u);
                MEM_W32(pk + 8, s0); MEM_W32(pk + 0x10, s1); MEM_W32(pk + 0x18, s2);
                if ((s32)gte_read_data(24) > 0) {
                    const u32 c = MEM_R32(rec);
                    gte_write_ctrl(0, c & 0xFF); gte_write_ctrl(1, 0);
                    gte_write_ctrl(2, (c >> 8) & 0xFF); gte_write_ctrl(3, 0);
                    gte_write_ctrl(4, (c >> 16) & 0xFF);
                    static const u32 out[3] = { 4, 0xC, 0x14 };
                    for (int k = 0; k < 3; k++) {
                        const u32 p = norms + ((w[k] & 0xFFFF) << 3);
                        const u32 x = MEM_R32(p);
                        gte_write_data(9, x & 0xFFFF); gte_write_data(10, x >> 16); gte_write_data(11, MEM_R32(p + 4));
                        gte_command(0x049E012u);
                        u32 r = gte_read_data(9), g = gte_read_data(10), b = gte_read_data(11);
                        if (!((s32)r < 255)) r = 0xFF;
                        if (!((s32)g < 255)) g = 0xFF;
                        if (!((s32)b < 255)) b = 0xFF;
                        u32 col = r | (g << 8) | (b << 16);
                        if (k == 0) col |= 0x30000000u;
                        MEM_W32(pk + out[k], col);
                        if (k == 0) LOOP_POLL(0x8002EE30u);
                        else if (k == 1) LOOP_POLL(0x8002EE38u);
                    }
                    gte_command(0x158002Du);
                    const u32 base = MEM_R32(MEM_R32(a + 4) + 4);
                    const u32 tag = ((((gte_read_data(7) - MEM_R32(a + 0xC)) >> (MEM_R32(a + 8) & 31)) & 0xFFFF) << 2) + base;
                    const u32 old = MEM_R32(tag);
                    MEM_W32(pk, 0x06000000u | ((old << 8) >> 8));
                    MEM_W32(tag, (((pk ^ old) << 8) >> 8) ^ old);
                    pk += 0x1C;
                }
            }
            rec += 0x10;
            if (--n == 0) break;
            LOOP_POLL(0x8002EEA8u);
        }
    }
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 8;
}

/* 8004AE64 (args, the newer layout as in gs_drivers.c): flat triangles
 * lit by one normal and depth-cued (NCDS then DPCS; records of 0xC:
 * colour, vertex 0 << 16 | normal, vertex 2 << 16 | vertex 1, signed),
 * vertices 1 and 2 of the next record loaded ahead */
void n_kl_8004AE64(void) {
    FRAME(8);
    MEM_W32(sp, R[16]);
    const u32 a = A0, hdr = MEM_R32(a);
    u32 pk = MEM_R32(a + 0x10);
    const u32 verts = MEM_R32(a + 0x18), norms = MEM_R32(a + 0x1C);
    const u32 n = MEM_R16(hdr + 2);
    MEM_W32(a, hdr + 4);
    u32 rec = MEM_R32(a + 0x14) + ((MEM_R32(hdr + 4) & 0xFFFFFFu) << 2);
#define LV(r, i) do { const u32 p_ = verts + ((u32)(i) << 3); gte_write_data(r, MEM_R32(p_)); gte_write_data((r) + 1, MEM_R32(p_ + 4)); } while (0)
    u32 w1 = MEM_R32(rec + 8), w0 = MEM_R32(rec + 4);
    LV(2, w1 & 0xFFFF);
    LV(4, (u32)((s32)w1 >> 16));
    const u32 base = MEM_R32(MEM_R32(a + 4) + 4), zoff = MEM_R32(a + 0xC), sh = MEM_R32(a + 8);
    for (u32 i = 0; i < n;) {
        LV(0, (u32)((s32)w0 >> 16));
        gte_command(0x0280030u);
        const u32 ni = w0 & 0xFFFF;
        w1 = MEM_R32(rec + 0x14); w0 = MEM_R32(rec + 0x10);
        LV(2, w1 & 0xFFFF);
        LV(4, (u32)((s32)w1 >> 16));
        if ((s32)gte_read_ctrl(31) >= 0) {
            gte_command(0x1400006u);
            const u32 col = MEM_R32(rec);
            if ((s32)gte_read_data(24) > 0) {
                gte_command(0x158002Du);
                const u32 pn = norms + (ni << 3);
                gte_write_data(0, MEM_R32(pn)); gte_write_data(1, MEM_R32(pn + 4));
                gte_write_data(6, col);
                const u32 z = gte_read_data(7);
                gte_command(0x108041Bu);
                const u32 tag = base + ((u32)((s32)(z - zoff) >> (sh & 31)) << 2);
                MEM_W32(pk, (MEM_R32(tag) & 0xFFFFFFu) | 0x04000000u);
                gte_command(0x0780010u);
                gte_swc2(pk + 8, 12); gte_swc2(pk + 0xC, 13); gte_swc2(pk + 0x10, 14);
                gte_swc2(pk + 4, 22);
                MEM_W32(tag, pk & 0xFFFFFFu);
                pk += 0x14;
            }
        }
        i++; rec += 0xC;
        if (!(i < n)) break;
        LOOP_POLL(0x8004B010u);
    }
#undef LV
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 4;
}

/* 8004B034 (args, newer layout): textured triangles lit by one normal
 * and depth-cued (NCDS on grey 0x24808080, then DPCS; records of 0x14:
 * three UV / CLUT / tpage words, vertex 0 << 16 | normal, vertex 2 << 16
 * | vertex 1, signed), the next record's vertices 1 and 2 loaded ahead */
void n_kl_8004B034(void) {
    FRAME(0x10);
    MEM_W32(sp + 8, R[18]);
    MEM_W32(sp + 4, R[17]);
    MEM_W32(sp + 0, R[16]);
    const u32 a = A0, hdr = MEM_R32(a);
    u32 pk = MEM_R32(a + 0x10);
    const u32 verts = MEM_R32(a + 0x18), norms = MEM_R32(a + 0x1C);
    const u32 n = MEM_R16(hdr + 2);
    MEM_W32(a, hdr + 4);
    u32 rec = MEM_R32(a + 0x14) + ((MEM_R32(hdr + 4) & 0xFFFFFFu) << 2);
#define LV(r, i) do { const u32 p_ = verts + ((u32)(i) << 3); gte_write_data(r, MEM_R32(p_)); gte_write_data((r) + 1, MEM_R32(p_ + 4)); } while (0)
    gte_write_data(6, 0x24808080u);
    u32 w1 = MEM_R32(rec + 0x10), w0 = MEM_R32(rec + 0xC);
    LV(2, w1 & 0xFFFF);
    LV(4, (u32)((s32)w1 >> 16));
    const u32 base = MEM_R32(MEM_R32(a + 4) + 4), zoff = MEM_R32(a + 0xC), sh = MEM_R32(a + 8);
    for (u32 i = 0; i < n;) {
        LV(0, (u32)((s32)w0 >> 16));
        gte_command(0x0280030u);
        const u32 ni = w0 & 0xFFFF;
        w1 = MEM_R32(rec + 0x24); w0 = MEM_R32(rec + 0x20);
        LV(2, w1 & 0xFFFF);
        LV(4, (u32)((s32)w1 >> 16));
        if ((s32)gte_read_ctrl(31) >= 0) {
            gte_command(0x1400006u);
            MEM_W32(pk + 0xC, MEM_R32(rec));
            if ((s32)gte_read_data(24) > 0) {
                gte_command(0x158002Du);
                const u32 pn = norms + (ni << 3);
                gte_write_data(0, MEM_R32(pn)); gte_write_data(1, MEM_R32(pn + 4));
                MEM_W32(pk + 0x14, MEM_R32(rec + 4));
                MEM_W32(pk + 0x1C, MEM_R32(rec + 8));
                const u32 z = gte_read_data(7);
                gte_command(0x108041Bu);
                const u32 tag = base + ((u32)((s32)(z - zoff) >> (sh & 31)) << 2);
                MEM_W32(pk, (MEM_R32(tag) & 0xFFFFFFu) | 0x07000000u);
                gte_command(0x0780010u);
                gte_swc2(pk + 8, 12); gte_swc2(pk + 0x10, 13); gte_swc2(pk + 0x18, 14);
                gte_swc2(pk + 4, 22);
                MEM_W32(tag, pk & 0xFFFFFFu);
                pk += 0x20;
            }
        }
        i++; rec += 0x14;
        if (!(i < n)) break;
        LOOP_POLL(0x8004B220u);
    }
#undef LV
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 4;
}

/* 8004B810 (args, newer layout): flat quads lit by one normal and
 * depth-cued (records of 0x10: colour, vertex 0 << 16 | normal, vertex
 * 2 << 16 | vertex 1, vertex 3), the fourth vertex by RTPS after the
 * three, NCDS then DPCS on the result */
void n_kl_8004B810(void) {
    FRAME(0x10);
    MEM_W32(sp + 8, R[18]);
    MEM_W32(sp + 4, R[17]);
    MEM_W32(sp + 0, R[16]);
    const u32 a = A0, hdr = MEM_R32(a);
    u32 pk = MEM_R32(a + 0x10);
    const u32 verts = MEM_R32(a + 0x18), norms = MEM_R32(a + 0x1C);
    const u32 n = MEM_R16(hdr + 2);
    MEM_W32(a, hdr + 4);
    u32 rec = MEM_R32(a + 0x14) + ((MEM_R32(hdr + 4) & 0xFFFFFFu) << 2);
#define LV(r, i) do { const u32 p_ = verts + ((u32)(i) << 3); gte_write_data(r, MEM_R32(p_)); gte_write_data((r) + 1, MEM_R32(p_ + 4)); } while (0)
    u32 w1 = MEM_R32(rec + 8), w0 = MEM_R32(rec + 4);
    LV(2, w1 & 0xFFFF);
    LV(4, (u32)((s32)w1 >> 16));
    const u32 base = MEM_R32(MEM_R32(a + 4) + 4), zoff = MEM_R32(a + 0xC), sh = MEM_R32(a + 8);
    for (u32 i = 0; i < n;) {
        LV(0, (u32)((s32)w0 >> 16));
        gte_command(0x0280030u);
        const u32 ni = w0 & 0xFFFF;
        w1 = MEM_R32(rec + 0x18); w0 = MEM_R32(rec + 0x14);
        LV(2, w1 & 0xFFFF);
        LV(4, (u32)((s32)w1 >> 16));
        if ((s32)gte_read_ctrl(31) >= 0) {
            gte_command(0x1400006u);
            if ((s32)gte_read_data(24) > 0) {
                LV(0, MEM_R16(rec + 0xC));
                gte_swc2(pk + 8, 12); gte_swc2(pk + 0xC, 13); gte_swc2(pk + 0x10, 14);
                gte_command(0x0180001u);
                gte_write_data(6, MEM_R32(rec));
                (void)gte_read_ctrl(31);
                gte_command(0x168002Eu);
                const u32 pn = norms + (ni << 3);
                gte_write_data(0, MEM_R32(pn)); gte_write_data(1, MEM_R32(pn + 4));
                const u32 z = gte_read_data(7);
                gte_command(0x108041Bu);
                const u32 tag = base + ((u32)((s32)(z - zoff) >> (sh & 31)) << 2);
                gte_write_data(6, gte_read_data(22));
                gte_command(0x0780010u);
                MEM_W32(pk, (MEM_R32(tag) & 0xFFFFFFu) | 0x05000000u);
                gte_swc2(pk + 0x14, 14);
                gte_swc2(pk + 4, 22);
                MEM_W32(tag, pk & 0xFFFFFFu);
                pk += 0x18;
            }
        }
        i++; rec += 0x10;
        if (!(i < n)) break;
        LOOP_POLL(0x8004BA00u);
    }
#undef LV
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 4;
}

/* 8003BADC (p): a memory card exchange's answer step by state (+0x46):
 * 2 collects a directory word per frame (+0x47 of +0xE3) into +0, until
 * two reads agree (+0xEE); 3 checks / stores five-byte entries into +4
 * (+0xE9 of them); 4 copies a frame's data bytes (+0x48 left) to the
 * buffer at 0x8006BD70, chaining frames in the +8 table (+0xEA of them)
 * and then ends (+0x49 6, state 0xFE). 1 when a state's last item is in. */
void n_kl_8003BADC(void) {
    const u32 p = A0;
    const u32 st = MEM_R8(p + 0x46);
    if (st == 2) {
        const u32 q = MEM_R32(p + 0x3C);
        V0 = 0;
        if (MEM_R8(q + 2) != 0 || MEM_R8(q + 3) != 0) return;
        MEM_W16(MEM_R32(p) + (MEM_R8(p + 0x47) << 1), (MEM_R8(q + 4) << 8) + MEM_R8(q + 5));
        const u32 v = MEM_R16(MEM_R32(p) + (MEM_R8(p + 0x47) << 1));
        if (MEM_R16(p + 0xEE) != v) { MEM_W16(p + 0xEE, v); return; }
        MEM_W16(p + 0xEE, 0);
        MEM_W8(p + 0xEB, 0);
        const u32 c = MEM_R8(p + 0x47) + 1;
        MEM_W8(p + 0x47, c);
        if ((c & 0xFF) < MEM_R8(p + 0xE3)) return;
        MEM_W8(p + 0x47, 0);
        V0 = 1;
        return;
    }
    if (st == 3) {
        const u32 q = MEM_R32(p + 0x3C);
        V0 = 0;
        if (MEM_R8(q + 2) != 0 || MEM_R8(q + 3) != 0) return;
        const u32 e = MEM_R32(p + 4) + MEM_R8(p + 0x47) * 5;
        const int same = MEM_R8(e) == MEM_R8(q + 4) && MEM_R8(e + 1) == (MEM_R8(q + 5) & 0x7F)
            && MEM_R8(e + 2) == MEM_R8(q + 6) && MEM_R8(e + 3) == MEM_R8(q + 7)
            && MEM_R8(e + 4) == (MEM_R8(q + 5) >> 7);
        MEM_W16(p + 0xEE, same ? 0 : 0xFFFF);
        MEM_W8(e, MEM_R8(MEM_R32(p + 0x3C) + 4));
        MEM_W8(e + 1, MEM_R8(MEM_R32(p + 0x3C) + 5) & 0x7F);
        MEM_W8(e + 2, MEM_R8(MEM_R32(p + 0x3C) + 6));
        MEM_W8(e + 3, MEM_R8(MEM_R32(p + 0x3C) + 7));
        MEM_W8(e + 4, MEM_R8(MEM_R32(p + 0x3C) + 5) >> 7);
        if (MEM_R16(p + 0xEE) != 0) return;
        MEM_W8(p + 0xEB, 0);
        const u32 c = MEM_R8(p + 0x47) + 1;
        MEM_W8(p + 0x47, c);
        if ((c & 0xFF) < MEM_R8(p + 0xE9)) return;
        MEM_W8(p + 0x47, 0);
        MEM_W8(p + 0x48, 0);
        V0 = 1;
        return;
    }
    if (st != 4) { V0 = 1; return; }
    {
        const u32 q = MEM_R32(p + 0x3C);
        V0 = 0;
        if (MEM_R8(q + 2) != 0) { MEM_W8(p + 0x48, 0); LOOP_POLL(0x8003BD38u); return; }
        const u32 f = MEM_R32(p + 8) + (MEM_R8(p + 0x47) << 3);
        s32 k;
        u32 src;
        if (MEM_R8(p + 0x48) == 0) {
            const u32 b = MEM_R8(q + 4);
            MEM_W8(p + 0x48, b);
            MEM_W8(f, b);
            src = MEM_R32(p + 0x3C) + 5;
            u32 d;
            if (MEM_R8(p + 0x47) != 0) d = MEM_R32(f - 4) + ((MEM_R8(f - 8) + 3) & 0x1FC);
            else d = MEM_R32(p + 8) + (MEM_R8(p + 0xEA) << 3);
            MEM_W32(f + 4, d);
            MEM_W32(0x8006BD70u, d);
            k = 2;
        } else {
            src = q + 3;
            k = 4;
        }
        if (k != -1) {
            for (;;) {
                if (MEM_R8(p + 0x48) == 0) goto done;
                const u32 dst = MEM_R32(0x8006BD70u);
                if (!(dst < p + 0xE3)) { MEM_W8(p + 0x47, 0); MEM_W8(p + 0x48, 0); return; }
                if (MEM_R8(dst) != MEM_R8(src)) MEM_W16(p + 0xEE, 0xFFFF);
                MEM_W8(dst, MEM_R8(src));
                src++;
                MEM_W32(0x8006BD70u, dst + 1);
                MEM_W8(p + 0x48, MEM_R8(p + 0x48) - 1);
                k--;
                if (k == -1) break;
                LOOP_POLL(0x8003BE44u);
            }
        }
        if (MEM_R8(p + 0x48) != 0) return;
    done:
        if (MEM_R16(p + 0xEE) != 0) { MEM_W16(p + 0xEE, 0); MEM_W8(p + 0x48, 0); return; }
        const u32 c = MEM_R8(p + 0x47) + 1;
        MEM_W8(p + 0x47, c);
        if ((c & 0xFF) < MEM_R8(p + 0xEA)) { MEM_W8(p + 0x48, 0); MEM_W8(p + 0xEB, 0); return; }
        MEM_W8(p + 0x49, 6);
        MEM_W8(p + 0x46, 0xFE);
        MEM_W8(p + 0xEB, 0);
    }
}

/* 8003D750: the pad ports' frame step: restore the two card handlers
 * borrowed last frame (+0x28, +0x34 saved at 0x8006BFF8 / 0x8006C008),
 * collect which ports / multitap slots hold a card device (type 3; a
 * multitap is type 8) into 0x80062B56, reset each slot's wait when that
 * set (masked by 0x80062B54) changes, then for each slot whose wait has
 * run out borrow its handler for the card callback 0x80062B60 */
void n_kl_8003D750(void) {
    FRAME(8);
    MEM_W32(sp + 4, R[17]);
    MEM_W32(sp + 0, R[16]);
    for (u32 k = 0; k < 8; k += 4) {
        if (MEM_R32(0x8006C000u + k) != 0) {
            MEM_W32(MEM_R32(0x8006C000u + k) + 0x28, MEM_R32(0x8006BFF8u + k));
            MEM_W8(MEM_R32(0x8006C000u + k) + 0x34, MEM_R8(0x8006C008u + k));
            MEM_W32(0x8006C000u + k, 0);
            MEM_W32(0x8006BFF8u + k, 0);
        }
    }
    MEM_W8(0x80062B56u, 0);
    u32 pt = MEM_R32(0x80062AA8u);
    for (u32 i = 0;;) {
        const u32 t = MEM_R8(pt + 0xE8);
        if (t == 8) {
            u32 s = MEM_R32(pt + 0xC);
            for (u32 j = 0;;) {
                if (MEM_R8(s + 0xE8) == 3) MEM_W8(0x80062B56u, MEM_R8(0x80062B56u) | (1u << ((j + (i << 2)) & 31)));
                j++; s += 0xF0;
                if (!(j < 4)) break;
                LOOP_POLL(0x8003D864u);
            }
        } else if (t == 3) {
            MEM_W8(0x80062B56u, MEM_R8(0x80062B56u) | (i ? 0x10 : 1));
        }
        pt += 0xF0;
        i++;
        if (!(i < 2)) break;
        LOOP_POLL(0x8003D8ACu);
    }
    const u32 m = MEM_R8(0x80062B56u) & MEM_R8(0x80062B54u);
    if (m != (MEM_R8(0x80062B57u) & MEM_R8(0x80062B55u))) {
        MEM_W32(0x8006C010u, 0);
        u32 bit = 1;
        for (u32 i = 0;;) {
            for (u32 j = 0;;) {
                if (m & bit) {
                    u32 c = MEM_R8(0x8006C010u);
                    if (MEM_R8(MEM_R32(0x80062AA8u) + i * 0xF0 + 0xE8) == 8) c++;
                    MEM_W8(0x8006BFF0u + (i << 2) + j, c);
                    MEM_W32(0x8006C010u, MEM_R32(0x8006C010u) + 1);
                }
                j++; bit <<= 1;
                if (!(j < 4)) break;
                LOOP_POLL(0x8003D968u);
            }
            i++;
            if (!(i < 2)) break;
            LOOP_POLL(0x8003D97Cu);
        }
        MEM_W8(0x80062B57u, MEM_R8(0x80062B56u));
        MEM_W8(0x80062B55u, MEM_R8(0x80062B54u));
    }
    u32 bit = 1;
    for (u32 i = 0;;) {
        u32 w = 0x8006BFF0u + (i << 2), slot = i << 4, off = 0;
        for (u32 j = 0;;) {
            if (m & bit) {
                const u32 b = MEM_R8(w);
                if (b != 0) MEM_W8(w, b - 1);
                else {
                    const u32 r3 = MEM_R32(0x80062AA8u);
                    u32 h;
                    if (MEM_R8(i * 0xF0 + r3 + 0xE8) == 8) {
                        const u32 v = MEM_R32((i ? r3 + 0xF0 : r3) + 0xC);
                        MEM_W32(0x80062B5Cu, slot);
                        h = v + off;
                        MEM_W32(0x8006C000u + (i << 2), h);
                    } else {
                        h = i ? r3 + 0xF0 : r3;
                        MEM_W32(0x8006C000u + (i << 2), h);
                        MEM_W32(0x80062B58u, slot);
                    }
                    MEM_W8(w, MEM_R8(0x8006C010u) - 1);
                    MEM_W32(0x8006BFF8u + (i << 2), MEM_R32(h + 0x28));
                    MEM_W32(0x8006C008u + (i << 2), MEM_R8(h + 0x34));
                    MEM_W32(h + 0x28, 0x80062B60u);
                    MEM_W8(h + 0x34, 1);
                }
            }
            bit <<= 1; w++; slot++; off += 0xF0;
            j++;
            if (!(j < 4)) break;
            LOOP_POLL(0x8003DABCu);
        }
        i++;
        if (!(i < 2)) break;
        LOOP_POLL(0x8003DADCu);
    }
    V0 = 0;
}

/* 8002F0F8 (args): the quad version of 8002EC48: Gouraud quads from
 * pre-projected vertices lit per vertex through the colour's diagonal
 * matrix (records of 0x14: colour, four vertex << 16 | normal words). A
 * quad facing away is tried as the triangle (3, 1, 2), drawn only when
 * that faces away too. $s0 / $s1 are kept in args +0x18 / +0x20. */
static u32 kl_lit_vertex(u32 norms, u32 w) {
    const u32 p = norms + ((w & 0xFFFF) << 3);
    const u32 x = MEM_R32(p);
    gte_write_data(9, x & 0xFFFF); gte_write_data(10, x >> 16); gte_write_data(11, MEM_R32(p + 4));
    gte_command(0x049E012u);
    u32 r = gte_read_data(9), g = gte_read_data(10), b = gte_read_data(11);
    if (!((s32)r < 255)) r = 0xFF;
    if (!((s32)g < 255)) g = 0xFF;
    if (!((s32)b < 255)) b = 0xFF;
    return r | (g << 8) | (b << 16);
}
static void kl_link(u32 a, u32 pk, u32 code) {
    const u32 base = MEM_R32(MEM_R32(a + 4) + 4);
    const u32 tag = ((((gte_read_data(7) - MEM_R32(a + 0xC)) >> (MEM_R32(a + 8) & 31)) & 0xFFFF) << 2) + base;
    const u32 old = MEM_R32(tag);
    MEM_W32(pk, code | ((old << 8) >> 8));
    MEM_W32(tag, (((pk ^ old) << 8) >> 8) ^ old);
}
void n_kl_8002F0F8(void) {
    const u32 a = A0;
    MEM_W32(a + 0x18, R[16]);
    MEM_W32(a + 0x20, R[17]);
    const u32 hdr = MEM_R32(a);
    u32 pk = MEM_R32(a + 0x10);
    u32 n = MEM_R16(hdr + 2);
    u32 rec = MEM_R32(a + 0x14) + (MEM_R32(hdr + 4) << 2);
    const u32 pv = MEM_R32(a + 0x1C), norms = MEM_R32(a + 0x24);
    if (n != 0) {
        for (;;) {
            const u32 w[4] = { MEM_R32(rec + 4), MEM_R32(rec + 8), MEM_R32(rec + 0xC), MEM_R32(rec + 0x10) };
            u32 v[4];
            int ok = 1;
            for (int k = 0; k < 4 && ok; k++) {
                v[k] = pv + ((w[k] >> 16) << 3);
                const u32 sz = MEM_R32(v[k] + 4);
                if (sz == 0xFFFFFFFFu) ok = 0;
                else gte_write_data(16 + k, sz);
            }
            if (ok) {
                const u32 s0 = MEM_R32(v[0]), s1 = MEM_R32(v[1]), s2 = MEM_R32(v[2]);
                gte_write_data(12, s0); gte_write_data(13, s1); gte_write_data(14, s2);
                const u32 s3 = MEM_R32(v[3]);
                gte_command(0x1400006u);
                MEM_W32(pk + 8, s0); MEM_W32(pk + 0x10, s1); MEM_W32(pk + 0x18, s2); MEM_W32(pk + 0x20, s3);
                const u32 c = MEM_R32(rec);
                if ((s32)gte_read_data(24) > 0) {
                    gte_write_ctrl(0, c & 0xFF); gte_write_ctrl(1, 0);
                    gte_write_ctrl(2, (c >> 8) & 0xFF); gte_write_ctrl(3, 0);
                    gte_write_ctrl(4, (c >> 16) & 0xFF);
                    MEM_W32(pk + 4, kl_lit_vertex(norms, w[0]) | 0x38000000u);
                    LOOP_POLL(0x8002F484u);
                    MEM_W32(pk + 0xC, kl_lit_vertex(norms, w[1]));
                    LOOP_POLL(0x8002F494u);
                    MEM_W32(pk + 0x14, kl_lit_vertex(norms, w[2]));
                    LOOP_POLL(0x8002F4A4u);
                    MEM_W32(pk + 0x1C, kl_lit_vertex(norms, w[3]));
                    gte_command(0x168002Eu);
                    kl_link(a, pk, 0x08000000u);
                    pk += 0x24;
                } else {
                    gte_write_data(12, s3);
                    gte_command(0x1400006u);
                    MEM_W32(pk + 8, s3);
                    if (!((s32)gte_read_data(24) > 0)) {
                        gte_write_ctrl(0, c & 0xFF); gte_write_ctrl(1, 0);
                        gte_write_ctrl(2, (c >> 8) & 0xFF); gte_write_ctrl(3, 0);
                        gte_write_ctrl(4, (c >> 16) & 0xFF);
                        MEM_W32(pk + 4, kl_lit_vertex(norms, w[3]) | 0x30000000u);
                        LOOP_POLL(0x8002F314u);
                        MEM_W32(pk + 0xC, kl_lit_vertex(norms, w[1]));
                        LOOP_POLL(0x8002F324u);
                        MEM_W32(pk + 0x14, kl_lit_vertex(norms, w[2]));
                        gte_command(0x158002Du);
                        kl_link(a, pk, 0x06000000u);
                        pk += 0x1C;
                    }
                }
            }
            rec += 0x14;
            if (--n == 0) break;
            LOOP_POLL(0x8002F514u);
        }
    }
    GV(u32, 0x80065C08u) = pk;
    V0 = MEM_R32(a) + 8;
}

/* 8002FB0C (header, model): copy the model's shared vertices: for each
 * of the header's groups (+6 count, word offsets from +8) into the
 * model's table (+8), each run (count at +2, runs of 0xC from +4: source
 * index, destination index, +0xA length) copies 8-byte vertices from
 * +0x14's array to +0xC's. $s0 kept in the frame. */
void n_kl_8002FB0C(void) {
    FRAME(8);
    MEM_W32(sp, R[16]);
    const u32 h = A0 + 4;
    const u32 tab = MEM_R32(A1 + 8), dst = MEM_R32(A1 + 0xC), src = MEM_R32(A1 + 0x14);
    const u32 n = MEM_R16(h + 2);
    if (n == 0) return;
    u32 e = h;
    for (u32 i = 0;;) {
        const u32 g = tab + (MEM_R32(e + 4) << 2);
        if ((s32)(s16)MEM_R16(g + 2) > 0) {
            u32 off = 4;
            for (s32 j = 0;;) {
                const u32 r = g + off;
                if ((s32)(s16)MEM_R16(r + 0xA) > 0) {
                    for (s32 k = 0;;) {
                        const u32 d = ((MEM_R32(r + 4) + (u32)k) << 3) + dst, s = ((MEM_R32(r) + (u32)k) << 3) + src;
                        for (u32 b = 0; b < 8; b++) MEM_W8(d + b, MEM_R8(s + b));
                        k++;
                        if (!(k < (s32)(s16)MEM_R16(r + 0xA))) break;
                        LOOP_POLL(0x8002FBB8u);
                    }
                }
                j++; off += 0xC;
                if (!(j < (s32)(s16)MEM_R16(g + 2))) break;
                LOOP_POLL(0x8002FBCCu);
            }
        }
        i++; e += 4;
        if (!(i < n)) break;
        LOOP_POLL(0x8002FBDCu);
    }
    V0 = 0;
}

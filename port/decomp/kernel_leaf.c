/* Small self-contained kernel functions (no calls, no hardware): getters,
 * setters and GTE register loads. None is reached by the eq scenarios;
 * each is checked on its own against the translation (function tests:
 * the same calls, with varied arguments and memory, on a loaded save,
 * comparing RAM, the return value, the callee-saved and GTE registers).
 * $gp-relative globals are read through R[28], as the original does.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "decomp.h"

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

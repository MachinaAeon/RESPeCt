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

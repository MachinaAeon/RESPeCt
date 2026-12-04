/* Small kernel functions that call other code: wrappers and tail calls.
 * None is reached by the eq scenarios; each is checked on its own against
 * the translation (function tests, as kernel_leaf.c). Calls keep the
 * original's return address (gcall_ra) and frame.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

#define WRAP(ra, f, a, b, c, d) do { FRAME(0x18); MEM_W32(sp + 0x10, R[31]); \
        V0 = gcall_ra((ra), (f), (a), (b), (c), (d)); } while (0)

/* tail calls through pointers / BIOS RAM */
void n_kc_8003921C(void) { V0 = 0xA000DFACu; rt_call(0xA000DFACu); }
void n_kc_8003A278(void) { R[9] = MEM_R32(0x8006BD38u); rt_call(R[9]); }
void n_kc_8003A28C(void) { R[9] = MEM_R32(0x8006BD3Cu); rt_call(R[9]); }
/* 8003DCB8: the card driver's set-up (8003DCFC; $ra left at the return
 * point, as the original does), then its state's address */
void n_kc_8003DCB8(void) { R[31] = 0x8003DCC8u; rt_call(0x8003DCFCu); V0 = 0x8006C098u; }

/* one-call wrappers */
void n_kc_8001331C(void) { WRAP(0x8001332Cu, 0x8003A3C8u, A0, A1, A2, A3); }
void n_kc_8001D198(void) { WRAP(0x8001D1A8u, 0x8001D1B8u, A0, A1, A2, A3); }
void n_kc_8001D5F8(void) { WRAP(0x8001D608u, 0x8001D3A8u, 0, A1, A2, A3); }
void n_kc_8003A3C8(void) { WRAP(0x8003A3D8u, 0x8003AC64u, A0, A1, A2, A3); }
void n_kc_8001A858(void) { WRAP(0x8001A86Cu, 0x8001A6B8u, (u32)(s32)(s16)A0, A1, A2, A3); }
void n_kc_80029FD4(void) { WRAP(0x80029FE8u, 0x80025868u, 3, A0, A2, A3); }
void n_kc_800386F4(void) { WRAP(0x80038708u, 0x80025868u, 0, A0, A2, A3); }
void n_kc_80031BC4(void) { WRAP(0x80031BD8u, 0x800319C8u, A0, MEM_R32(A0 + 0x2C), A2, A3); }
void n_kc_800370E8(void) { WRAP(0x800370FCu, 0x8003710Cu, A0, A1, 0, A2); }
/* 8001C6D8: the reverb type from the caller's sixth argument word
 * (its fourth argument's home slot written first) */
void n_kc_8001C6D8(void) {
    FRAME(0x18);
    const u32 t = MEM_R8(sp + 0x48);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W32(sp + 0x24, A3);
    V0 = gcall_ra(0x8001C6ECu, 0x80020198u, t, A1, A2, A3);
}

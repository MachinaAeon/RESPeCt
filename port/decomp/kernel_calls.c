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

/* sound effect wrappers taking the effect number from the caller's sixth
 * argument word (fourth argument's home slot written first) */
static void kc_from_arg6(u32 ra, u32 f) {
    FRAME(0x18);
    const u32 t = MEM_R8(sp + 0x48);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W32(sp + 0x24, A3);
    V0 = gcall_ra(ra, f, t, A1, A2, A3);
}
void n_kc_8001C738(void) { kc_from_arg6(0x8001C74Cu, 0x80020318u); }
void n_kc_8001C768(void) { kc_from_arg6(0x8001C77Cu, 0x8001F718u); }
void n_kc_8001C798(void) { kc_from_arg6(0x8001C7ACu, 0x8001F718u); }

/* event enables (B0 07, class 0xF0000003) */
void n_kc_800263B4(void) { WRAP(0x800263CCu, 0x80039938u, 0xF0000003u, 0x20, A2, A3); }
void n_kc_800263DC(void) { WRAP(0x800263F4u, 0x80039938u, 0xF0000003u, 0x40, A2, A3); }
void n_kc_80026404(void) { WRAP(0x8002641Cu, 0x80039938u, 0xF0000003u, 0x40, A2, A3); }
/* 80037ED8: the GPU DMA callback (channel 2) set to 800373BC */
void n_kc_80037ED8(void) { WRAP(0x80037EF0u, 0x80025868u, 2, 0x800373BCu, A2, A3); }
/* 8001D860 (seq, sep): stop a sequence */
void n_kc_8001D860(void) { WRAP(0x8001D87Cu, 0x8001D6B8u, (u32)(s32)(s16)A0, (u32)(s32)(s16)A1, A2, A3); }
/* 80039110: two card calls, then 0 */
void n_kc_80039110(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x80039120u, 0x80039158u, A0, A1, A2, A3);
    gcall_ra(0x80039128u, 0x80039388u, R[4], R[5], R[6], R[7]);
    V0 = 0;
}
/* libetc's interrupt-table hooks (0x8005B2BC: +0x10, +0x14, +0x18) and
 * libgpu's (0x80061944 +0x38, the sign bit of its result) */
static void kc_hook(u32 ra, u32 tab, u32 o) {
    const u32 f = MEM_R32(MEM_R32(tab) + o);
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(ra, f, A0, A1, A2, A3);
}
void n_kc_800258CC(void) { kc_hook(0x800258ECu, 0x8005B2BCu, 0x14); }
void n_kc_800258FC(void) { kc_hook(0x8002591Cu, 0x8005B2BCu, 0x10); }
void n_kc_8002592C(void) { kc_hook(0x8002594Cu, 0x8005B2BCu, 0x18); }
void n_kc_800360D0(void) { kc_hook(0x800360F0u, 0x80061944u, 0x38); V0 >>= 31; }

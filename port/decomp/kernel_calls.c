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

/* 8003D618: 2 when the BIOS version word is 0x2000, else 1 */
void n_kc_8003D618(void) { R[3] = MEM_R32(0xBFC00104u); V0 = R[3] == 0x2000u ? 2u : 1u; }
/* 8002CFD4: the light matrix from a product with 0x80065B30 */
void n_kc_8002CFD4(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    const u32 m = gcall_ra(0x8002CFECu, 0x8002D5B8u, 0x80065B30u, A0, A2, A3);
    V0 = gcall_ra(0x8002CFF4u, 0x8002D6C8u, m, R[5], R[6], R[7]);
}
/* 8002D204: printf of three words of a record */
void n_kc_8002D204(void) {
    WRAP(0x8002D224u, 0x800398C8u, 0x80010714u, MEM_R32(A0 + 0x14), MEM_R32(A0 + 0x18), MEM_R32(A0 + 0x1C));
}
/* 8003A054: card start: B0 13, B0 5B(0), the BD38 hook; 1 */
void n_kc_8003A054(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x8003A064u, 0x8003A228u, A0, A1, A2, A3);
    gcall_ra(0x8003A06Cu, 0x80039AA8u, 0, R[5], R[6], R[7]);
    gcall_ra(0x8003A074u, 0x8003A278u, R[4], R[5], R[6], R[7]);
    V0 = 1;
}
/* 80021FF0: note off on voice set 0x21 */
void n_kc_80021FF0(void) {
    WRAP(0x80022014u, 0x80021DA4u, 0x21, (u32)(s32)(s16)A0, (u32)(s32)(s16)A1, A2 & 0xFFFFu);
}
/* 800247F8 / 8002482C: VabOpenHead with the 80024860 callback, result
 * to a short */
static void kc_vab(u32 ra) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = (u32)(s32)(s16)gcall_ra(ra, 0x80024868u, A0, (u32)(s32)(s16)A1, 0x80024860u, A2);
}
void n_kc_800247F8(void) { kc_vab(0x80024818u); }
void n_kc_8002482C(void) { kc_vab(0x8002484Cu); }
/* 800281B8: the CD ready callback set back to the saved one */
void n_kc_800281B8(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0);
    R[16] = 0x8005B70Cu;
    MEM_W32(sp + 0x14, R[31]);
    V0 = gcall_ra(0x800281D8u, 0x800265BCu, MEM_R32(0x8005B734u), A1, A2, A3);
    MEM_W32(0x8005B730u, 0);
    R[16] = s0;
}
/* 80035B70 / 8003609C: copy a default block (memcpy), return the target */
static void kc_copydef(u32 ra, u32 src, u32 n) {
    FRAME(0x18);
    const u32 s0 = R[16], d = A0;
    MEM_W32(sp + 0x10, s0);
    R[16] = d;
    MEM_W32(sp + 0x14, R[31]);
    gcall_ra(ra, 0x80039888u, d, src, n, A3);
    V0 = d;
    R[16] = s0;
}
void n_kc_80035B70(void) { kc_copydef(0x80035B90u, 0x8006195Cu, 0x5C); }
void n_kc_8003609C(void) { kc_copydef(0x800360BCu, 0x800619B8u, 0x14); }
/* 80038FD8: B0 50, then B0 4E(fd, 0x3F, 0) */
void n_kc_80038FD8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], a = A0;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x14, R[31]);
    R[16] = a;
    gcall_ra(0x80038FECu, 0x80039028u, a, A1, A2, A3);
    V0 = gcall_ra(0x80038FFCu, 0x80039018u, a, 0x3F, 0, R[7]);
    R[16] = s0;
}
/* 8003A084: card stop: the BD3C hook, B0 14, 8003A134; clear 0x80062A5C */
void n_kc_8003A084(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x8003A094u, 0x8003A28Cu, A0, A1, A2, A3);
    gcall_ra(0x8003A09Cu, 0x8003A238u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x8003A0A4u, 0x8003A134u, R[4], R[5], R[6], R[7]);
    MEM_W32(0x80062A5Cu, 0);
}
/* 8003A134 / 8003AC64: C0 03 (and C0 0A) inside a critical section */
void n_kc_8003A134(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x8003A144u, 0x80039A08u, A0, A1, A2, A3);
    gcall_ra(0x8003A154u, 0x8003A268u, 1, 0x8006BD20u, R[6], R[7]);
    gcall_ra(0x8003A15Cu, 0x80039A18u, R[4], R[5], R[6], R[7]);
    V0 = 1;
}
void n_kc_8003AC64(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x8003AC74u, 0x80039A08u, A0, A1, A2, A3);
    gcall_ra(0x8003AC80u, 0x80039AD8u, 3, 1, R[6], R[7]);
    gcall_ra(0x8003AC90u, 0x8003A268u, 2, 0x8006BD50u, R[6], R[7]);
    V0 = gcall_ra(0x8003AC98u, 0x80039A18u, R[4], R[5], R[6], R[7]);
}
/* 8003A774 / 8003A7AC: the card port from the 0x80062A88 hook, then a
 * card call */
void n_kc_8003A774(void) {
    FRAME(0x18);
    const u32 s0 = R[16], b = A1;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x14, R[31]);
    R[16] = b;
    const u32 p = gcall_ra(0x8003A790u, MEM_R32(0x80062A88u), A0, A1, A2, A3);
    V0 = gcall_ra(0x8003A79Cu, 0x8003BED4u, p, b, R[6], R[7]);
    R[16] = s0;
}
void n_kc_8003A7AC(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], b = A1, c = A2;
    MEM_W32(sp + 0x10, s0);
    R[16] = b;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = c;
    const u32 p = gcall_ra(0x8003A7D0u, MEM_R32(0x80062A88u), A0, A1, A2, A3);
    V0 = gcall_ra(0x8003A7E0u, 0x8003C020u, p, b & 0xFF, c & 0xFF, R[7]);
    R[16] = s0; R[17] = s1;
}
/* 8001D150: SeqPlay with short/char arguments */
void n_kc_8001D150(void) {
    WRAP(0x8001D17Cu, 0x8001D238u, (u32)(s32)(s16)A0, (u32)(s32)(s16)A1, (u32)(s32)(s8)A2, (u32)(s32)(s16)A3);
}
/* 8001F718 / 80020318: one reverb parameter (depth L / R... mask 8 / 0x10) */
static void kc_rvb(u32 ra, u32 mask, u32 off, u32 v) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W32(0x80065640u + off, (u32)(s32)(s16)v);
    MEM_W32(0x80065640u, mask);
    R[3] = 0x80065640u;
    V0 = gcall_ra(ra, 0x8001F758u, 0x80065640u, A1, A2, A3);
}
void n_kc_8001F718(void) { kc_rvb(0x8001F744u, 8, 0xC, A0); }
void n_kc_80020318(void) { kc_rvb(0x80020344u, 0x10, 0x10, A0); }
/* 80020568: reverb type (below 0x18) set; 0, or -1 */
void n_kc_80020568(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if ((A0 & 0xFFFFu) >= 0x18) { V0 = 0xFFFFFFFFu; return; }
    gcall_ra(0x80020590u, 0x80020738u, (u32)(s32)(s16)A0, A1, A2, A3);
    V0 = 0;
}
/* 8003867C / 800386B8: MDEC out/in sync, or a status bit */
static void kc_mdec(u32 ra0, u32 f0, u32 ra1, u32 sh) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (A0 == 0) { V0 = gcall_ra(ra0, f0, A0, A1, A2, A3); return; }
    V0 = (gcall_ra(ra1, 0x80038A70u, A0, A1, A2, A3) >> sh) & 1;
}
void n_kc_8003867C(void) { kc_mdec(0x80038690u, 0x80038948u, 0x800386A0u, 29); }
void n_kc_800386B8(void) { kc_mdec(0x800386CCu, 0x800389DCu, 0x800386DCu, 24); }
/* 8001D618: the two sound hooks at 0x80059CB0 (if set) and 0x80059CAC */
void n_kc_8001D618(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0);
    R[16] = 0x80059CB0u;
    MEM_W32(sp + 0x14, R[31]);
    V0 = MEM_R32(0x80059CB0u);
    if (V0 != 0) V0 = gcall_ra(0x8001D644u, V0, A0, A1, A2, A3);
    V0 = gcall_ra(0x8001D654u, MEM_R32(0x80059CACu), R[4], R[5], R[6], R[7]);
    R[16] = s0;
}
/* 8001D664: every other call, the 0x80059CAC hook */
void n_kc_8001D664(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (MEM_R32(0x80059CB8u) == 0) { V0 = 1; MEM_W32(0x80059CB8u, 1); return; }
    V0 = MEM_R32(0x80059CACu);
    MEM_W32(0x80059CB8u, 0);
    V0 = gcall_ra(0x8001D69Cu, V0, A0, A1, A2, A3);
}
/* 8002FD9C: copy runs, then the address past the block's index table */
void n_kc_8002FD9C(void) {
    FRAME(0x18);
    const u32 s0 = R[16], b = MEM_R32(A0);
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[16] = b;
    gcall_ra(0x8002FDC0u, 0x80033150u, b, MEM_R32(A0 + 0x18), MEM_R32(A0 + 0x1C), MEM_R32(A0 + 0x24));
    V0 = b + ((u32)MEM_R16(b) << 2);
    R[16] = s0;
}
/* 80036180: a drawing-offset packet */
void n_kc_80036180(void) {
    FRAME(0x18);
    const u32 s0 = R[16], p = A0;
    MEM_W32(sp + 0x10, s0);
    R[16] = p;
    MEM_W32(sp + 0x14, R[31]);
    MEM_W8(p + 3, 2);
    V0 = gcall_ra(0x800361A8u, 0x80036778u, (u32)(s32)(s16)MEM_R16(A1), (u32)(s32)(s16)MEM_R16(A1 + 2), A2, A3);
    MEM_W32(p + 4, V0);
    MEM_W32(p + 8, 0);
    R[16] = s0;
}
/* 80027B4C: the CD state cleared, callbacks reset, VSync callback 2 */
void n_kc_80027B4C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W32(0x8005B3F8u, 0); MEM_W32(0x8005B3F4u, 0);
    MEM_W32(0x8005B404u, 0); MEM_W32(0x8005B400u, 0);
    gcall_ra(0x80027B78u, 0x80025808u, A0, A1, A2, A3);
    V0 = gcall_ra(0x80027B88u, 0x80025838u, 2, 0x800280D8u, R[6], R[7]);
}
/* 8001101C: in mode 1 with the flag set, reset the GPU and clear the
 * buffer */
void n_kc_8001101C(void) {
    FRAME(0x18);
    const u32 gp = R[28];
    R[3] = MEM_R8(gp + 0x110);
    V0 = 1;
    MEM_W32(sp + 0x10, R[31]);
    if (R[3] != 1) return;
    V0 = MEM_R8(gp + 0xD0);
    if (V0 == 0) return;
    gcall_ra(0x80011048u, 0x80034FF8u, 1, A1, A2, A3);
    V0 = gcall_ra(0x8001106Cu, 0x800354F8u, 0x800637B0u + ((u32)MEM_R8(gp) << 3), 0xE0, 0xE0, 0xE0);
}
/* 80014A3C: the saved CD callbacks restored; 0, or -1 if none saved */
void n_kc_80014A3C(void) {
    FRAME(0x18);
    const u32 gp = R[28];
    MEM_W32(sp + 0x10, R[31]);
    if (MEM_R32(gp + 0x58) == 0) { V0 = 0xFFFFFFFFu; return; }
    gcall_ra(0x80014A58u, 0x800265BCu, MEM_R32(gp + 0x204), A1, A2, A3);
    gcall_ra(0x80014A64u, 0x80028B58u, MEM_R32(gp + 0x20C), R[5], R[6], R[7]);
    gcall_ra(0x80014A70u, 0x800265D0u, MEM_R32(gp + 0x208), R[5], R[6], R[7]);
    MEM_W32(gp + 0x58, 0);
    V0 = 0;
}

/* 800230E8 / 800231A8: a byte of the selected program's record (+1 / +4),
 * or -1 */
static void kc_prog(u32 ra, u32 off) {
    FRAME(0x18);
    const u32 s0 = R[16], p = (u32)(s32)(s16)A1;
    MEM_W32(sp + 0x10, s0);
    R[16] = p;
    MEM_W32(sp + 0x14, R[31]);
    if (gcall_ra(ra, 0x80023F78u, (u32)(s32)(s16)A0, p, A2, A3) != 0) V0 = 0xFFFFFFFFu;
    else { R[3] = MEM_R32(0x80065724u); V0 = MEM_R8((p << 4) + R[3] + off); }
    R[16] = s0;
}
void n_kc_800230E8(void) { kc_prog(0x8002310Cu, 1); }
void n_kc_800231A8(void) { kc_prog(0x800231CCu, 4); }
/* 8003C10C: card port state check */
void n_kc_8003C10C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (MEM_R8(A0 + 0x53) == 0) {
        gcall_ra(0x8003C158u, MEM_R32(0x80062A78u), A0, A1, A2, A3);
        V0 = 0;
        return;
    }
    R[3] = MEM_R8(A0 + 0x46);
    if (R[3] == 2) { V0 = 1; return; }
    MEM_W8(A0 + 0x46, 0xFE);
    V0 = 0;
}
/* 80013D7C: a handler from the 0x80059684 table, on the 0x1A0 (type 0) or
 * 0x1A4 (type 0x10) object; -1 for other types */
void n_kc_80013D7C(void) {
    FRAME(0x18);
    const u32 t = A0 & 0xFF;
    MEM_W32(sp + 0x10, R[31]);
    u32 o;
    if (t == 0) o = MEM_R32(R[28] + 0x1A0);
    else if (t == 0x10) o = MEM_R32(R[28] + 0x1A4);
    else { V0 = 0xFFFFFFFFu; return; }
    R[3] = 0x80059684u;
    V0 = gcall_ra(0x80013DCCu, MEM_R32(0x80059684u + ((A1 & 0xFF) << 2)), o, A1, A2, A3);
}
/* 80029054: the CD position after the last one read; -1 while busy */
void n_kc_80029054(void) {
    FRAME(0x18);
    const u32 s0 = R[16], p = A0;
    MEM_W32(sp + 0x10, s0);
    R[16] = p;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R32(0x80065988u) != 0) { V0 = 0xFFFFFFFFu; R[16] = s0; return; }
    const u32 n = gcall_ra(0x8002907Cu, 0x80029F0Cu, 0x80065990u, A1, A2, A3);
    gcall_ra(0x80029088u, 0x80029E08u, n + 1, p, R[6], R[7]);
    V0 = MEM_R32(0x80065994u);
    R[16] = s0;
}
/* 8003527C: libgpu's debug value set (printed at level 2+); the old one */
void n_kc_8003527C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], v = A0;
    MEM_W32(sp + 0x10, s0);
    R[16] = 0x8006194Eu;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    R[17] = v;
    if (MEM_R8(0x8006194Eu) >= 2) gcall_ra(0x800352C0u, MEM_R32(0x80061948u), 0x8001091Cu, v, A2, A3);
    V0 = MEM_R32(0x80061958u);
    MEM_W32(0x80061958u, v);
    R[16] = s0; R[17] = s1;
}
/* 80014BE4: queue a CD request (ring of 16-byte entries) */
void n_kc_80014BE4(void) {
    const u32 gp = R[28];
    R[5] = MEM_R16(gp + 0x1E2);
    R[3] = R[5] + 1;
    rt_div(R[3], MEM_R16(gp + 0x1E0) + 1u);
    R[6] = HI;
    const u32 e = (R[5] << 4) + MEM_R32(gp + 0x58);
    R[5] = e;
    MEM_W16(e, 0x200);
    MEM_W32(e + 4, A0);
    MEM_W16(gp + 0x1E2, R[6]);
    V0 = R[6] & 0xFFFFu;
}
/* 8003516C: libgpu's debug level set (reported when nonzero); the old one */
void n_kc_8003516C(void) {
    FRAME(0x18);
    const u32 s0 = R[16], old = MEM_R8(0x8006194Eu);
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[16] = old;
    MEM_W8(0x8006194Eu, A0);
    if ((A0 & 0xFF) != 0)
        gcall_ra(0x800351B4u, MEM_R32(0x80061948u), 0x800108DCu, MEM_R8(0x8006194Eu), MEM_R8(0x8006194Cu), MEM_R8(0x8006194Fu));
    V0 = old;
    R[16] = s0;
}
/* 8002D194: printf of nine shorts of a record */
void n_kc_8002D194(void) {
    FRAME(0x30);
    const u32 a = A0;
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x10, (u32)(s32)(s16)MEM_R16(a + 6));
    MEM_W32(sp + 0x14, (u32)(s32)(s16)MEM_R16(a + 8));
    MEM_W32(sp + 0x18, (u32)(s32)(s16)MEM_R16(a + 0xA));
    MEM_W32(sp + 0x1C, (u32)(s32)(s16)MEM_R16(a + 0xC));
    MEM_W32(sp + 0x20, (u32)(s32)(s16)MEM_R16(a + 0xE));
    V0 = (u32)(s32)(s16)MEM_R16(a + 0x10);
    MEM_W32(sp + 0x24, V0);
    V0 = gcall_ra(0x8002D1F4u, 0x800398C8u, 0x800106F0u, (u32)(s32)(s16)MEM_R16(a),
                  (u32)(s32)(s16)MEM_R16(a + 2), (u32)(s32)(s16)MEM_R16(a + 4));
}
/* 8003A318: the BIOS card state words cleared (B0 57's table + 0x16C,
 * + 0x62C), caches flushed; $ra kept in 0x8006BD40 */
void n_kc_8003A318(void) {
    MEM_W32(0x8006BD40u, R[31]);
    gcall_ra(0x8003A328u, 0x80039A08u, A0, A1, A2, A3);
    R[9] = 0x57; R[10] = 0xB0;
    R[31] = 0x8003A338u;
    rt_call(0xB0u);
    R[10] = 9;
    R[2] = MEM_R32(V0 + 0x16C);
    R[3] = R[2] + 0x62C;
    for (;;) {
        MEM_W32(R[3], 0);
        R[3] += 4;
        if (--R[10] == 0) break;
        LOOP_POLL(0x8003A354u);
    }
    gcall_ra(0x8003A364u, 0x800398E8u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x8003A36Cu, 0x80039A18u, R[4], R[5], R[6], R[7]);
    R[31] = MEM_R32(0x8006BD40u);
}
/* 80018E40: SPU transfer: start address, mode 0, then write */
void n_kc_80018E40(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], src = A0, n = A1;
    MEM_W32(sp + 0x14, s1);
    R[17] = src;
    MEM_W32(sp + 0x10, s0);
    R[16] = n;
    MEM_W32(sp + 0x18, R[31]);
    gcall_ra(0x80018E74u, 0x80018B3Cu, 2, (u32)MEM_R16(0x8005976Cu) << (MEM_R32(0x8005977Cu) & 31), A2, A3);
    gcall_ra(0x80018E7Cu, 0x80018B3Cu, 0, R[5], R[6], R[7]);
    gcall_ra(0x80018E8Cu, 0x80018B3Cu, 3, src, n, R[7]);
    V0 = n;
    R[16] = s0; R[17] = s1;
}
/* 80038018: a 16x1 CLUT loaded at (x, y); its id */
void n_kc_80038018(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], src = A0, x = A1, y = A2;
    MEM_W32(sp + 0x18, s0);
    R[16] = x;
    MEM_W32(sp + 0x1C, s1);
    R[17] = y;
    MEM_W16(sp + 0x14, 0x10);
    MEM_W32(sp + 0x20, R[31]);
    MEM_W16(sp + 0x10, x);
    MEM_W16(sp + 0x12, y);
    MEM_W16(sp + 0x16, 1);
    gcall_ra(0x80038058u, 0x80035620u, sp + 0x10, src, y, A3);
    V0 = gcall_ra(0x80038064u, 0x800381C8u, x, y, R[6], R[7]) & 0xFFFFu;
    R[16] = s0; R[17] = s1;
}

/* 80039388 / 8003DBB8 / 8003A2A0: patches to the BIOS's C0 / B0 tables
 * (from B0 56 / B0 57) inside a critical section; $ra kept in a global */
static u32 kc_bios_table(u32 ra, u32 fn) {
    R[9] = fn; R[10] = 0xB0;
    R[31] = ra;
    rt_call(0xB0u);
    return V0;
}
static void kc_copy_code(u32 t, u32 off, u32 from, u32 to, u32 pc) {
    R[10] = from; R[9] = to; R[2] = t;
    for (;;) {
        R[3] = MEM_R32(R[10]);
        MEM_W32(R[2] + off, R[3]);
        R[10] += 4;
        R[2] += 4;
        if (R[10] == R[9]) break;
        LOOP_POLL(pc);
    }
}
/* 80039388: three words of 800393F8 into the C0 table's handler (+0x70) */
void n_kc_80039388(void) {
    MEM_W32(0x8006BA20u, R[31]);
    gcall_ra(0x80039398u, 0x80039A08u, A0, A1, A2, A3);
    const u32 t = MEM_R32(kc_bios_table(0x800393A8u, 0x56) + 0x18);
    kc_copy_code(t, 0x70, 0x800393F8u, 0x80039404u, 0x800393CCu);
    gcall_ra(0x800393DCu, 0x800398E8u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x800393E4u, 0x80039A18u, R[4], R[5], R[6], R[7]);
    R[31] = MEM_R32(0x8006BA20u);
}
/* 8003DBB8: four words of 8003DCB8 (+0x80), arguments kept */
void n_kc_8003DBB8(void) {
    MEM_W32(0x8006C100u, R[31]);
    MEM_W32(0x8006C0FCu, A0);
    MEM_W32(0x8006C104u, A1);
    gcall_ra(0x8003DBD4u, 0x80039A08u, A0, A1, A2, A3);
    const u32 t = MEM_R32(kc_bios_table(0x8003DBE4u, 0x56) + 0x18);
    kc_copy_code(t, 0x80, 0x8003DCB8u, 0x8003DCC8u, 0x8003DC08u);
    gcall_ra(0x8003DC18u, 0x800398E8u, R[4], R[5], R[6], R[7]);
    R[31] = MEM_R32(0x8006C100u);
}
/* 8003A2A0: the card hooks (B0 table + 0x16C: +0x884, +0x894) found and
 * eleven state words (+0x594) cleared */
void n_kc_8003A2A0(void) {
    MEM_W32(0x8006BD30u, R[31]);
    gcall_ra(0x8003A2B0u, 0x80039A08u, A0, A1, A2, A3);
    R[2] = MEM_R32(kc_bios_table(0x8003A2C0u, 0x57) + 0x16C);
    R[9] = 0xB;
    R[3] = R[2] + 0x884; MEM_W32(0x8006BD38u, R[3]);
    R[3] = R[2] + 0x894; MEM_W32(0x8006BD3Cu, R[3]);
    for (;;) {
        MEM_W32(R[2] + 0x594, 0);
        R[2] += 4;
        if (--R[9] == 0) break;
        LOOP_POLL(0x8003A2ECu);
    }
    gcall_ra(0x8003A2FCu, 0x800398E8u, R[4], R[5], R[6], R[7]);
    R[31] = MEM_R32(0x8006BD30u);
}
/* 8003BED4: a card port started (when the 0x80062A90 hook accepts) */
void n_kc_8003BED4(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], p = A0, b = A1;
    MEM_W32(sp + 0x10, s0);
    R[16] = p;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = b;
    if (gcall_ra(0x8003BEF8u, MEM_R32(0x80062A90u), A0, A1, A2, A3) != 0) V0 = 0;
    else {
        V0 = 1;
        MEM_W8(p + 0x46, 1);
        MEM_W32(p + 0x14, 0x8003BF3Cu);
        MEM_W32(p + 0x20, b);
        MEM_W32(p + 0x18, 0x8003BF58u);
    }
    R[16] = s0; R[17] = s1;
}
/* 8001BA08 / 8001BA78: a sequence's left / right volume byte, then the
 * delta recomputed */
static void kc_seqvol(u32 ra, u32 off) {
    FRAME(0x18);
    const u32 s0 = R[16], a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1;
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    const u32 q = MEM_R32(0x80064678u + (a << 2)) + b * 0xB0u;
    R[16] = q;
    const u32 n = MEM_R8(q + 0x1E);
    MEM_W8(q + off, A2);
    MEM_W8(q + 0x1E, n + 1);
    V0 = gcall_ra(ra, 0x8001A4A8u, a, b, A2, A3);
    MEM_W32(q + 0x90, V0);
    R[16] = s0;
}
void n_kc_8001BA08(void) { kc_seqvol(0x8001BA60u, 0x18); }
void n_kc_8001BA78(void) { kc_seqvol(0x8001BAD0u, 0x19); }
/* 80023078 / 80023138: a byte of the selected program's record set (+1 /
 * +4); its new value, or -1 */
static void kc_progset(u32 ra, u32 off) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], v = A2, p = (u32)(s32)(s16)A1;
    MEM_W32(sp + 0x14, s1);
    R[17] = v;
    MEM_W32(sp + 0x10, s0);
    R[16] = p;
    MEM_W32(sp + 0x18, R[31]);
    if (gcall_ra(ra, 0x80023F78u, (u32)(s32)(s16)A0, p, A2, A3) != 0) V0 = 0xFFFFFFFFu;
    else {
        MEM_W8((p << 4) + MEM_R32(0x80065724u) + off, v);
        R[3] = (p << 4) + MEM_R32(0x80065724u);
        V0 = MEM_R8(R[3] + off);
    }
    R[16] = s0; R[17] = s1;
}
void n_kc_80023078(void) { kc_progset(0x800230A4u, 1); }
void n_kc_80023138(void) { kc_progset(0x80023164u, 4); }
/* 8001133C: with the flag set, reset the GPU, clear the buffer to the
 * background colour and count the frame */
void n_kc_8001133C(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    if (MEM_R32(0x80062DF0u) == 0) { V0 = 0; return; }
    gcall_ra(0x80011358u, 0x80034FF8u, 1, A1, A2, A3);
    gcall_ra(0x8001138Cu, 0x800354F8u, 0x800637B0u + ((u32)MEM_R8(0x80062D1Cu) << 3),
             MEM_R8(0x80062D36u), MEM_R8(0x80062D38u), MEM_R8(0x80062D3Au));
    V0 = MEM_R8(0x80062E2Cu) + 1;
    MEM_W8(0x80062E2Cu, V0);
}

/* 8001AFF8: a sequence's next byte read into +0x26, then the delta */
void n_kc_8001AFF8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1;
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    const u32 q = MEM_R32(0x80064678u + (a << 2)) + b * 0xB0u;
    R[16] = q;
    const u32 p = MEM_R32(q);
    R[3] = MEM_R8(p);
    MEM_W32(q, p + 1);
    MEM_W8(q + 0x26, R[3]);
    V0 = gcall_ra(0x8001B058u, 0x8001A4A8u, a, b, A2, A3);
    MEM_W32(q + 0x90, V0);
    R[16] = s0;
}
/* 8001D1B8: SPU transfer events closed (once) */
void n_kc_8001D1B8(void) {
    FRAME(0x18);
    R[3] = MEM_R32(0x80059824u);
    V0 = 1;
    MEM_W32(sp + 0x10, R[31]);
    if (R[3] != 1) return;
    MEM_W32(0x80059824u, 0);
    gcall_ra(0x8001D1DCu, 0x80039A08u, A0, A1, A2, A3);
    MEM_W32(0x8005978Cu, 0);
    MEM_W32(0x80059790u, 0);
    gcall_ra(0x8001D1F4u, 0x80019238u, 0, R[5], R[6], R[7]);
    gcall_ra(0x8001D204u, 0x80039958u, MEM_R32(0x800597BCu), R[5], R[6], R[7]);
    gcall_ra(0x8001D214u, 0x80039998u, MEM_R32(0x800597BCu), R[5], R[6], R[7]);
    V0 = gcall_ra(0x8001D21Cu, 0x80039A18u, R[4], R[5], R[6], R[7]);
}
/* 80025E2C: libetc's interrupt state restored once (B0 19); its address,
 * or 0 if already done */
void n_kc_80025E2C(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0);
    R[16] = 0x8005A234u;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R16(0x8005A234u) != 0) { V0 = 0; R[16] = s0; return; }
    gcall_ra(0x80025E58u, 0x800399F8u, 0x8005A26Cu, A1, A2, A3);
    const u32 m = MEM_R32(0x8005B2C4u);
    R[3] = MEM_R16(0x8005A266u);
    MEM_W16(0x8005A234u, 1);
    MEM_W16(m, R[3]);
    R[3] = MEM_R32(0x8005B2C8u);
    MEM_W32(R[3], MEM_R32(0x8005A268u));
    gcall_ra(0x80025E88u, 0x80039A18u, R[4], R[5], R[6], R[7]);
    V0 = 0x8005A234u;
    R[16] = s0;
}
/* 80038A88: MDEC reset (message printed) */
void n_kc_80038A88(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x80038AA4u, 0x800398C8u, 0x80010ACCu, A0, A2, A3);
    MEM_W32(MEM_R32(0x80061BE0u), 0x80000000u);
    MEM_W32(MEM_R32(0x80061BB4u), 0);
    MEM_W32(MEM_R32(0x80061BC0u), 0);
    R[3] = MEM_R32(0x80061BC0u);
    R[4] = MEM_R32(0x80061BE0u);
    (void)MEM_R32(R[3]);
    R[3] = 0x60000000u;
    MEM_W32(R[4], R[3]);
    V0 = 0;
}
/* 8003A0BC: the card's two event handlers (8003A16C, 8003A1D4) installed
 * with C0 03 and C0 02 */
void n_kc_8003A0BC(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    gcall_ra(0x8003A0CCu, 0x80039A08u, A0, A1, A2, A3);
    R[3] = 0x8006BD24u;
    R[16] = 0x8006BD20u;
    MEM_W32(0x8006BD24u, 0x8003A16Cu);
    MEM_W32(0x8006BD28u, 0x8003A1D4u);
    MEM_W32(0x8006BD20u, 0);
    MEM_W32(0x8006BD2Cu, 0);
    gcall_ra(0x8003A10Cu, 0x8003A268u, 1, 0x8006BD20u, R[6], R[7]);
    gcall_ra(0x8003A118u, 0x8003A258u, 1, 0x8006BD20u, R[6], R[7]);
    gcall_ra(0x8003A120u, 0x80039A18u, R[4], R[5], R[6], R[7]);
    V0 = 1;
    R[16] = s0;
}
/* 80014A90: the CD request ring emptied; with 1, the drive reset and its
 * mode set (0x28) */
void n_kc_80014A90(void) {
    FRAME(0x18);
    const u32 gp = R[28];
    R[6] = MEM_R16(gp + 0x1E0);
    R[5] = 0;
    MEM_W32(sp + 0x10, R[31]);
    if ((s32)R[6] >= 0) {
        R[7] = 0xFFFFFFFFu;
        R[3] = ((u32)MEM_R16(gp + 0x1E2) << 4) + MEM_R32(gp + 0x58);
        for (;;) {
            R[5]++;
            MEM_W16(R[3], R[7]);
            if ((s32)R[6] < (s32)R[5]) break;
            LOOP_POLL(0x80014AC4u);
        }
    }
    V0 = 1;
    MEM_W16(gp + 0x1E6, 0);
    MEM_W16(gp + 0x1E2, 0);
    MEM_W32(gp + 0x1FC, 0);
    if (A0 != 1) return;
    gcall_ra(0x80014AECu, 0x800264E0u, A0, R[5], R[6], R[7]);
    MEM_W8(gp + 0x1E4, 0x28);
    V0 = gcall_ra(0x80014B04u, 0x800265E4u, 0xE, gp + 0x1E4, 0, R[7]);
}
/* 80014EB8: queue a CD read request (0x104); the ring index, or -1 when
 * full */
void n_kc_80014EB8(void) {
    FRAME(0x18);
    const u32 gp = R[28];
    MEM_W32(sp + 0x10, R[31]);
    if (gcall_ra(0x80014EC8u, 0x80014B14u, 1, A1, A2, A3) != 0) { V0 = 0xFFFFFFFFu; return; }
    R[4] = MEM_R16(gp + 0x1E2);
    R[3] = R[4] + 1;
    rt_div(R[3], MEM_R16(gp + 0x1E0) + 1u);
    R[5] = HI;
    R[4] = (R[4] << 4) + MEM_R32(gp + 0x58);
    MEM_W16(R[4], 0x104);
    MEM_W16(gp + 0x1E2, R[5]);
    V0 = R[5] & 0xFFFFu;
}
/* 80036100: a drawing-area packet from a RECT */
void n_kc_80036100(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], p = A0, r = A1;
    MEM_W32(sp + 0x14, s1);
    R[17] = p;
    MEM_W32(sp + 0x10, s0);
    R[16] = r;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W8(p + 3, 2);
    V0 = gcall_ra(0x80036130u, 0x80036648u, (u32)(s32)(s16)MEM_R16(r), (u32)(s32)(s16)MEM_R16(r + 2), A2, A3);
    MEM_W32(p + 4, V0);
    const u32 x = (u32)(s32)(s16)(MEM_R16(r) + MEM_R16(r + 4) - 1);
    const u32 y = (u32)(s32)(s16)(MEM_R16(r + 2) + MEM_R16(r + 6) - 1);
    V0 = gcall_ra(0x80036168u, 0x800366E0u, x, y, R[6], R[7]);
    MEM_W32(p + 8, V0);
    R[16] = s0; R[17] = s1;
}
/* 8001B738: reverb depth set, then the sequence's delta */
void n_kc_8001B738(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    const u32 a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1, d = A2 & 0xFF;
    MEM_W32(sp + 0x18, s2);
    R[18] = a;
    MEM_W32(sp + 0x14, s1);
    R[17] = b;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x10, s0);
    const u32 q = MEM_R32(0x80064678u + (a << 2)) + b * 0xB0u;
    R[16] = q;
    gcall_ra(0x8001B794u, 0x80020108u, d, d, d, A3);
    V0 = gcall_ra(0x8001B7A0u, 0x8001A4A8u, a, b, R[6], R[7]);
    MEM_W32(q + 0x90, V0);
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 8002D004: compose two transforms (rotation via 8002D238, translation
 * rotated then added) */
void n_kc_8002D004(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], a = A0, b = A1, c = A2;
    MEM_W32(sp + 0x14, s1);
    R[17] = a;
    MEM_W32(sp + 0x18, s2);
    R[18] = b;
    MEM_W32(sp + 0x10, s0);
    R[16] = c;
    MEM_W32(sp + 0x1C, R[31]);
    gcall_ra(0x8002D030u, 0x8002D348u, a, b + 0x14, c + 0x14, A3);
    gcall_ra(0x8002D040u, 0x8002D238u, a, b, c, R[7]);
    for (u32 o = 0x14; o <= 0x1C; o += 4) {
        R[2] = MEM_R32(c + o);
        R[3] = MEM_R32(a + o);
        R[2] += R[3];
        MEM_W32(c + o, R[2]);
    }
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 8001BBA8 / 8001BCF8 / 8001BD88: one byte of a VAG's attributes (+0,
 * +6, +7) set from the ninth argument word; read, change, write back
 * (8001EB78 / 80020398) in the caller's fourth-argument slot */
static void kc_vagatr(u32 ra1, u32 ra2, u32 off) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    const u32 a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1, c = (u32)(s32)(s16)A2;
    MEM_W32(sp + 0x18, s2); R[18] = a;
    MEM_W32(sp + 0x14, s1); R[17] = b;
    MEM_W32(sp + 0x10, s0); R[16] = c;
    MEM_W32(sp + 0x20, s4);
    const u32 v = MEM_R32(sp + 0x58);
    R[20] = v;
    MEM_W32(sp + 0x1C, s3);
    const u32 at = sp + 0x34;
    R[19] = at;
    MEM_W32(at, A3);
    MEM_W32(sp + 0x24, R[31]);
    gcall_ra(ra1, 0x8001EB78u, a, b, c, at);
    MEM_W8(at + off, v);
    V0 = gcall_ra(ra2, 0x80020398u, a, b, c, at);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}
void n_kc_8001BBA8(void) { kc_vagatr(0x8001BBFCu, 0x8001BC14u, 0); }
void n_kc_8001BCF8(void) { kc_vagatr(0x8001BD4Cu, 0x8001BD64u, 6); }
void n_kc_8001BD88(void) { kc_vagatr(0x8001BDDCu, 0x8001BDF4u, 7); }
/* 8001DD18 / 8001DE10: a sequence's volume: kept for later (+0x58, +0x5A)
 * unless it's playing (+0x98 == 1), then set */
static void kc_seqvolset(u32 ra) {
    FRAME(0x18);
    R[8] = A0; R[9] = A2; R[10] = A3;
    const u32 q = MEM_R32(0x80064678u + ((u32)(s32)(s16)A0 << 2)) + (u32)(s32)(s16)A1 * 0xB0u;
    MEM_W32(sp + 0x10, R[31]);
    R[3] = MEM_R32(q + 0x98);
    V0 = 1;
    if (R[3] != 1) { MEM_W16(q + 0x58, A2); MEM_W16(q + 0x5A, A3); R[4] = q; return; }
    V0 = gcall_ra(ra, 0x800231F8u, (u32)(s32)(s16)(A0 | (A1 << 8)), A2 & 0xFFFFu, A3 & 0xFFFFu, 1);
}
void n_kc_8001DD18(void) { kc_seqvolset(0x8001DD98u); }
void n_kc_8001DE10(void) { kc_seqvolset(0x8001DE90u); }
/* 800351C8: libgpu's mode byte (0x8006194D) set; on a change the GPU is
 * reset through its driver (+0x34) and the DMA callback cleared; the old
 * mode */
void n_kc_800351C8(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], m = A0;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x14, s1);
    R[17] = 0x8006194Du;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    const u32 old = MEM_R8(0x8006194Du);
    R[18] = old;
    R[16] = m;
    if (MEM_R8(0x8006194Eu) >= 2) gcall_ra(0x80035214u, MEM_R32(0x80061948u), 0x80010908u, m, A2, A3);
    if (m != MEM_R8(0x8006194Du)) {
        gcall_ra(0x80035240u, MEM_R32(MEM_R32(0x80061944u) + 0x34), 1, R[5], R[6], R[7]);
        MEM_W8(0x8006194Du, m);
        gcall_ra(0x80035250u, 0x80025868u, 2, 0, R[6], R[7]);
    }
    V0 = old;
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80039F34 / 80039FC4: card start with the BIOS hooks reset, then B0 15
 * / B0 12 with the four arguments; 1 */
static void kc_cardstart(u32 base, u32 f) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 a = A0, b = A1, c = A2, d = A3;
    MEM_W32(sp + 0x10, s0); R[16] = a;
    MEM_W32(sp + 0x14, s1); R[17] = b;
    MEM_W32(sp + 0x18, s2); R[18] = c;
    MEM_W32(sp + 0x1C, s3);
    MEM_W32(sp + 0x20, R[31]);
    R[19] = d;
    gcall_ra(base + 0x2C, 0x8003A318u, a, b, c, d);
    gcall_ra(base + 0x34, 0x80039A08u, R[4], R[5], R[6], R[7]);
    gcall_ra(base + 0x3C, 0x8003A2A0u, R[4], R[5], R[6], R[7]);
    gcall_ra(base + 0x44, 0x80039A18u, R[4], R[5], R[6], R[7]);
    gcall_ra(base + 0x4C, 0x80039AA8u, 0, R[5], R[6], R[7]);
    gcall_ra(base + 0x54, 0x8003A0BCu, R[4], R[5], R[6], R[7]);
    gcall_ra(base + 0x68, f, a, b, c, d);
    V0 = 1;
    MEM_W32(0x80062A5Cu, 1);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}
void n_kc_80039F34(void) { kc_cardstart(0x80039F34u, 0x8003A248u); }
void n_kc_80039FC4(void) { kc_cardstart(0x80039FC4u, 0x8003A218u); }
/* 8003A6CC: card directory lookups from the 0x80062A88 hook's state: the
 * count (A1 < 0), an entry's count (A2 < 0), or a byte; 0 out of range */
void n_kc_8003A6CC(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], i = A1, j = A2;
    MEM_W32(sp + 0x10, s0); R[16] = i;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = j;
    const u32 p = gcall_ra(0x8003A6F0u, MEM_R32(0x80062A88u), A0, A1, A2, A3);
    R[3] = p;
    if ((s32)i < 0) V0 = MEM_R8(p + 0xEA);
    else if (!((s32)i < (s32)MEM_R8(p + 0xEA))) V0 = 0;
    else {
        R[3] = MEM_R32(p + 8) + (i << 3);
        if ((s32)j < 0) V0 = MEM_R8(R[3]);
        else if (!((s32)j < (s32)MEM_R8(R[3]))) V0 = 0;
        else V0 = MEM_R8(MEM_R32(R[3] + 4) + j);
    }
    R[16] = s0; R[17] = s1;
}

/* 8003BA34: a card port's state step (+0x46: 2, 3, 4) */
void n_kc_8003BA34(void) {
    FRAME(0x18);
    const u32 p = A0;
    MEM_W32(sp + 0x10, R[31]);
    R[3] = MEM_R8(p + 0x46);
    if (R[3] == 3) { R[5] = MEM_R8(p + 0x47); gcall_ra(0x8003BA98u, 0x8003C1C0u, p, R[5], A2, A3); return; }
    if ((s32)R[3] < 4) {
        V0 = 2;
        if (R[3] == 2) { R[5] = MEM_R8(p + 0x47); gcall_ra(0x8003BA84u, 0x8003C1A0u, p, R[5], A2, A3); }
        return;
    }
    V0 = 4;
    if (R[3] != 4) return;
    V0 = MEM_R8(p + 0x48);
    if (V0 == 0) { R[5] = MEM_R8(p + 0x47); gcall_ra(0x8003BABCu, 0x8003C1E0u, p, R[5], A2, A3); }
    else gcall_ra(0x8003BACCu, 0x8003C200u, p, A1, A2, A3);
}
/* 80019CE8: a sequence's voices off; its +0x14 byte and +0x98 bit 1
 * cleared */
void n_kc_80019CE8(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    const u32 t = 0x80064678u + ((u32)(s32)(s16)A0 << 2), o = (u32)(s32)(s16)A1 * 0xB0u;
    MEM_W32(sp + 0x18, s2); R[18] = t;
    MEM_W32(sp + 0x10, s0); R[16] = o;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x14, s1);
    const u32 q = MEM_R32(t) + o;
    R[17] = q;
    gcall_ra(0x80019D48u, 0x80023858u, (u32)(s32)(s16)(A0 | (A1 << 8)), A1 << 8, A2, A3);
    MEM_W8(q + 0x14, 0);
    const u32 q2 = MEM_R32(t) + o;
    R[3] = 0xFFFFFFFDu;
    V0 = MEM_R32(q2 + 0x98) & R[3];
    MEM_W32(q2 + 0x98, V0);
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80025D8C: libetc's interrupt state saved and all masked (B0 18); its
 * address, or 0 if not set up */
void n_kc_80025D8C(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0);
    R[16] = 0x8005A234u;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R16(0x8005A234u) == 0) { V0 = 0; R[16] = s0; return; }
    gcall_ra(0x80025DB8u, 0x80039A08u, A0, A1, A2, A3);
    const u32 m = MEM_R32(0x8005B2C4u), n = MEM_R32(0x8005B2C8u);
    MEM_W16(0x8005A266u, MEM_R16(m));
    R[3] = MEM_R32(n);
    const u32 o = MEM_R32(0x8005B2C0u);
    MEM_W32(0x8005A268u, R[3]);
    MEM_W16(m, 0);
    MEM_W16(o, MEM_R16(m));
    R[4] = MEM_R32(0x8005B2C8u);
    R[3] = 0x77777777u;
    V0 = MEM_R32(R[4]) & R[3];
    MEM_W32(R[4], V0);
    gcall_ra(0x80025E14u, 0x800399E8u, R[4], R[5], R[6], R[7]);
    V0 = 0x8005A234u;
    MEM_W16(0x8005A234u, 0);
    R[16] = s0;
}
/* 80035588: ClearImage: a VRAM fill (rect checked) through the GPU
 * driver (+8), colour command 0x02 */
void n_kc_80035588(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 r = A0, c0 = A1, c1 = A2, c2 = A3;
    MEM_W32(sp + 0x1C, s3); R[19] = r;
    MEM_W32(sp + 0x18, s2); R[18] = c0;
    MEM_W32(sp + 0x10, s0); R[16] = c1;
    MEM_W32(sp + 0x14, s1); R[17] = c2;
    MEM_W32(sp + 0x20, R[31]);
    gcall_ra(0x800355C0u, 0x800353DCu, 0x80010990u, r, A2, A3);
    R[16] = ((c1 & 0xFF) << 8) | 0x80000000u;
    R[17] = ((c2 & 0xFF) << 16) | R[16];
    R[18] = c0 & 0xFF;
    const u32 cmd = R[17] | R[18];
    R[3] = MEM_R32(0x80061944u);
    V0 = gcall_ra(0x80035604u, MEM_R32(R[3] + 8), MEM_R32(R[3] + 0xC), r, 8, cmd);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}
/* CD request ring entries (gp+0x58, 16 bytes; index gp+0x1E2 modulo
 * gp+0x1E0 + 1) */
static u32 kc_cdring_next(void) {
    const u32 gp = R[28];
    R[4] = MEM_R16(gp + 0x1E2);
    R[3] = R[4] + 1;
    rt_div(R[3], MEM_R16(gp + 0x1E0) + 1u);
    R[5] = HI;
    R[4] = (R[4] << 4) + MEM_R32(gp + 0x58);
    return R[4];
}
/* 80014F50: queue a 0x202 request (when allowed by gp+0x210); index, -1
 * when full, -2 when not allowed */
void n_kc_80014F50(void) {
    FRAME(0x18);
    const u32 s0 = R[16], a = A0, gp = R[28];
    MEM_W32(sp + 0x10, s0); R[16] = a;
    MEM_W32(sp + 0x14, R[31]);
    if (gcall_ra(0x80014F68u, 0x80014B14u, 1, A1, A2, A3) != 0) V0 = 0xFFFFFFFFu;
    else if (MEM_R32(gp + 0x210) == 0) V0 = 0xFFFFFFFEu;
    else {
        const u32 e = kc_cdring_next();
        MEM_W16(e, 0x202);
        MEM_W32(e + 4, a);
        MEM_W16(gp + 0x1E2, R[5]);
        V0 = R[5] & 0xFFFFu;
    }
    R[16] = s0;
}
/* 80014C50: queue a 0x100 request (a count above 0); index or -1 */
void n_kc_80014C50(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], a = A0, n = A1, gp = R[28];
    MEM_W32(sp + 0x14, s1); R[17] = a;
    MEM_W32(sp + 0x10, s0); R[16] = n;
    MEM_W32(sp + 0x18, R[31]);
    V0 = 0xFFFFFFFFu;
    if (gcall_ra(0x80014C70u, 0x80014B14u, 1, A1, A2, A3) == 0 && (s32)n > 0) {
        const u32 e = kc_cdring_next();
        MEM_W16(e, 0x100);
        MEM_W32(e + 0xC, a);
        MEM_W32(e + 4, n);
        MEM_W16(gp + 0x1E2, R[5]);
        V0 = R[5] & 0xFFFFu;
    } else V0 = 0xFFFFFFFFu;
    R[16] = s0; R[17] = s1;
}
/* 80038548: MDEC quantisation tables (two 64-byte blocks) sent */
void n_kc_80038548(void) {
    FRAME(0x18);
    const u32 s0 = R[16], t = A0;
    MEM_W32(sp + 0x10, s0); R[16] = t;
    MEM_W32(sp + 0x14, R[31]);
    R[6] = 0xFFFFFFFFu;
    for (u32 k = 0; k < 2; k++) {
        R[4] = t + k * 0x40; R[5] = 0x80061AA0u + k * 0x40; R[3] = 0xF;
        for (;;) {
            R[2] = MEM_R32(R[4]);
            R[4] += 4;
            R[3]--;
            MEM_W32(R[5], R[2]);
            R[5] += 4;
            if (R[3] == R[6]) break;
            LOOP_POLL(k ? 0x800385A4u : 0x80038578u);
        }
    }
    gcall_ra(0x800385BCu, 0x8003882Cu, 0x80061A9Cu, 0x20, R[6], R[7]);
    gcall_ra(0x800385CCu, 0x8003882Cu, 0x80061B20u, 0x20, R[6], R[7]);
    V0 = t;
    R[16] = s0;
}
/* 8003C020: a card port's read/write started (when the 0x80062A90 hook
 * accepts) */
void n_kc_8003C020(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], p = A0, b = A1, c = A2;
    MEM_W32(sp + 0x10, s0); R[16] = p;
    MEM_W32(sp + 0x14, s1); R[17] = b;
    MEM_W32(sp + 0x18, s2); R[18] = c;
    MEM_W32(sp + 0x1C, s3);
    MEM_W32(sp + 0x20, R[31]);
    R[19] = b;
    if (gcall_ra(0x8003C054u, MEM_R32(0x80062A90u), A0, A1, A2, A3) != 0) V0 = 0;
    else {
        V0 = 1;
        R[4] = MEM_R8(p + 0xE4);
        MEM_W8(p + 0x46, 1);
        MEM_W32(p + 0x14, 0x8003C0B8u);
        MEM_W32(p + 0x18, 0x8003C10Cu);
        MEM_W8(p + 0x51, b);
        MEM_W8(p + 0x52, c);
        R[3] = (b & 0xFF) == R[4];
        MEM_W8(p + 0x53, R[3]);
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 80018A94: SPU DMA write started (address, the block count in the high
 * half, channel 4 control 0x01000200) */
void n_kc_80018A94(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], a = A0, n = A2;
    MEM_W32(sp + 0x14, s1); R[17] = a;
    MEM_W32(sp + 0x10, s0);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W16(MEM_R32(0x80059754u) + 0x1A6, A1);
    R[16] = n;
    gcall_ra(0x80018ABCu, 0x80019070u, A0, A1, A2, A3);
    R[3] = MEM_R32(0x80059754u);
    MEM_W16(R[3] + 0x1AA, MEM_R16(R[3] + 0x1AA) | 0x30);
    R[16] = n << 16;
    gcall_ra(0x80018AE0u, 0x80019070u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x80018AE8u, 0x80019048u, R[4], R[5], R[6], R[7]);
    MEM_W32(MEM_R32(0x80059758u), a);
    R[16] |= 0x10;
    MEM_W32(MEM_R32(0x8005975Cu), R[16]);
    R[3] = MEM_R32(0x80059760u);
    V0 = 1;
    MEM_W32(0x800597A4u, 1);
    MEM_W32(R[3], 0x01000200u);
    R[16] = s0; R[17] = s1;
}
/* 8001C408 / 8001C598 / 8001C638: a VAG's attribute set from the ninth
 * argument (a short at +8 with +0xE = 1, or a byte at +5 / +6), through
 * 8001BF24's conversion */
static void kc_vagatr2(u32 base, u32 kind) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    const u32 a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1, c = (u32)(s32)(s16)A2;
    MEM_W32(sp + 0x30, s2); R[18] = a;
    MEM_W32(sp + 0x2C, s1); R[17] = b;
    MEM_W32(sp + 0x28, s0); R[16] = c;
    MEM_W32(sp + 0x34, s3);
    const u32 v = kind == 0 ? MEM_R8(sp + 0x70) : MEM_R32(sp + 0x70);
    R[19] = v;
    MEM_W32(sp + 0x38, s4);
    const u32 at = sp + 0x4C;
    R[20] = at;
    MEM_W32(at, A3);
    MEM_W32(sp + 0x3C, R[31]);
    gcall_ra(base + 0x54, 0x8001EB78u, a, b, c, at);
    if (kind == 0) { V0 = 1; MEM_W16(sp + 0x1E, 1); MEM_W16(sp + 0x18, v); }
    else MEM_W8(sp + 0x54 + kind, v);
    gcall_ra(base + (kind == 0 ? 0x70 : 0x68), 0x8001BF24u, sp + 0x10, sp + 0x5C, sp + 0x5E, R[7]);
    V0 = gcall_ra(base + (kind == 0 ? 0x84 : 0x7C), 0x80020398u, a, b, c, at);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}
void n_kc_8001C408(void) { kc_vagatr2(0x8001C408u, 0); }
void n_kc_8001C598(void) { kc_vagatr2(0x8001C598u, 1); }
void n_kc_8001C638(void) { kc_vagatr2(0x8001C638u, 2); }
/* 800345B8: the debug font: its CLUT and texture page loaded, the text
 * stream cleared */
void n_kc_800345B8(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], x = A0, y = A1;
    MEM_W32(sp + 0x28, s2); R[18] = x;
    MEM_W32(sp + 0x24, s1); R[17] = y;
    MEM_W32(sp + 0x20, s0); R[16] = 0x80060EF4u;
    MEM_W32(sp + 0x2C, R[31]);
    V0 = gcall_ra(0x800345ECu, 0x80038018u, 0x80060EF4u, x, y + 0x80, A3);
    MEM_W16(0x8006A0B2u, V0);
    MEM_W32(sp + 0x14, 0x80);
    MEM_W32(sp + 0x10, y);
    MEM_W32(sp + 0x18, 0x20);
    V0 = gcall_ra(0x8003461Cu, 0x80037F28u, 0x800610F4u, 0, 0, x);
    MEM_W16(0x8006A0B0u, V0);
    MEM_W32(0x80060EECu, 0);
    V0 = gcall_ra(0x80034640u, 0x80039898u, 0x80060D6Cu, 0, 0x180, R[7]);
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80016D00: a run of TIMs (type 0x10) loaded to VRAM: CLUT (flag 8),
 * then pixels */
void n_kc_80016D00(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    MEM_W32(sp + 0x10, s0); R[16] = A0;
    MEM_W32(sp + 0x18, s2); R[18] = A1;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x14, s1);
    for (;;) {
        R[3] = MEM_R8(R[16]);
        V0 = 0x10;
        R[16] += 8;
        if (R[3] != 0x10) break;
        R[3] = MEM_R32(R[16]);
        V0 = R[3] - 12;
        if (R[3] & 8) {
            R[17] = V0 >> 2;
            R[16] += 4;
            const u32 r = R[16];
            R[16] += 8;
            gcall_ra(0x80016D58u, 0x80035620u, r, R[16], A2, A3);
            R[16] += R[17] << 2;
        }
        V0 = MEM_R32(R[16]);
        R[16] += 4;
        const u32 r = R[16];
        R[16] += 8;
        R[17] = (V0 - 9) >> 2;
        gcall_ra(0x80016D80u, 0x80035620u, r, R[16], R[6], R[7]);
        V0 = R[17] << 2;
        R[18]--;
        R[16] += V0;
        if (R[18] == 0) break;
        LOOP_POLL(0x80016D88u);
    }
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 8001B688: a sequence's reverb on (depth below 0x40: 80020BD8) or off
 * (80020BE8), then the delta */
void n_kc_8001B688(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], a = A0, b = A1;
    MEM_W32(sp + 0x14, s1); R[17] = a;
    MEM_W32(sp + 0x18, s2); R[18] = b;
    const u32 a4 = (u32)((s32)(a << 16) >> 14), bs = (u32)(s32)(s16)b;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x10, s0);
    const u32 q = MEM_R32(0x80064678u + a4) + bs * 0xB0u;
    R[16] = q;
    const u32 on = (A2 & 0xFF) < 0x40;
    if (on) gcall_ra(0x8001B6ECu, 0x80020BD8u, a4, bs, 1, A3);
    else gcall_ra(0x8001B6FCu, 0x80020BE8u, a4, bs, 0, A3);
    V0 = gcall_ra(0x8001B710u, 0x8001A4A8u, (u32)(s32)(s16)a, bs, R[6], R[7]);
    MEM_W32(q + 0x90, V0);
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 8001BE18 / 8001BFC8 / 8001C088 / 8001C138 / 8001C1E8 / 8001C298 /
 * 8001C358: a VAG's ADSR field set from
 * the ninth argument: attributes read, the envelope unpacked (8001BEC8),
 * one field (+0x10 to +0x18; with its mode field, +0x1A to +0x1E, set to
 * 0 or 1 first where given) changed, packed back (8001BF24) and written */
static void kc_vagadsr(u32 base, u32 fld, u32 zero, u32 one) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    const u32 a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1, c = (u32)(s32)(s16)A2;
    MEM_W32(sp + 0x30, s2); R[18] = a;
    MEM_W32(sp + 0x2C, s1); R[17] = b;
    MEM_W32(sp + 0x28, s0); R[16] = c;
    MEM_W32(sp + 0x34, s3);
    const u32 v = MEM_R8(sp + 0x70);
    R[19] = v;
    MEM_W32(sp + 0x38, s4);
    const u32 at = sp + 0x4C;
    R[20] = at;
    MEM_W32(at, A3);
    MEM_W32(sp + 0x3C, R[31]);
    gcall_ra(base + 0x54, 0x8001EB78u, a, b, c, at);
    gcall_ra(base + 0x64, 0x8001BEC8u, MEM_R16(sp + 0x5C), MEM_R16(sp + 0x5E), sp + 0x10, R[7]);
    const u32 d = one ? 8 : zero ? 4 : 0;
    if (zero) MEM_W16(sp + zero, 0);
    if (one) { V0 = 1; MEM_W16(sp + one, 1); }
    MEM_W16(sp + fld, v);
    gcall_ra(base + 0x78 + d, 0x8001BF24u, sp + 0x10, sp + 0x5C, sp + 0x5E, R[7]);
    V0 = gcall_ra(base + 0x8C + d, 0x80020398u, a, b, c, at);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}
void n_kc_8001BE18(void) { kc_vagadsr(0x8001BE18u, 0x10, 0x1A, 0); }
void n_kc_8001C088(void) { kc_vagadsr(0x8001C088u, 0x12, 0, 0); }
void n_kc_8001C138(void) { kc_vagadsr(0x8001C138u, 0x14, 0, 0); }
void n_kc_8001C1E8(void) { kc_vagadsr(0x8001C1E8u, 0x16, 0x1C, 0); }
void n_kc_8001C358(void) { kc_vagadsr(0x8001C358u, 0x18, 0x1E, 0); }
void n_kc_8001BFC8(void) { kc_vagadsr(0x8001BFC8u, 0x10, 0, 0x1A); }
void n_kc_8001C298(void) { kc_vagadsr(0x8001C298u, 0x16, 0, 0x1C); }
/* 8001BC38: a VAG's mode byte (+1) set, then reverb on (0) or off (4) */
void n_kc_8001BC38(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20];
    const u32 a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1, c = (u32)(s32)(s16)A2;
    MEM_W32(sp + 0x1C, s3); R[19] = a;
    MEM_W32(sp + 0x18, s2); R[18] = b;
    MEM_W32(sp + 0x10, s0); R[16] = c;
    MEM_W32(sp + 0x14, s1);
    u32 m = MEM_R32(sp + 0x58);
    R[17] = m;
    MEM_W32(sp + 0x20, s4);
    const u32 at = sp + 0x34;
    R[20] = at;
    MEM_W32(at, A3);
    MEM_W32(sp + 0x24, R[31]);
    gcall_ra(0x8001BC8Cu, 0x8001EB78u, a, b, c, at);
    MEM_W8(sp + 0x35, m);
    gcall_ra(0x8001BCA4u, 0x80020398u, a, b, c, at);
    m &= 0xFF;
    R[17] = m;
    V0 = 4;
    if (m == 0) gcall_ra(0x8001BCB8u, 0x80020358u, R[4], R[5], R[6], R[7]);
    else if (m == 4) gcall_ra(0x8001BCD0u, 0x80020378u, R[4], R[5], R[6], R[7]);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}
/* 80020608: a reverb type's depths (from 80020738) scaled 0x7FFF to 0x7F
 * into two shorts; 0, or -1 for a type above 0x17 */
void n_kc_80020608(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], l = A1, r = A2;
    MEM_W32(sp + 0x18, s0); R[16] = l;
    MEM_W32(sp + 0x1C, s1); R[17] = r;
    MEM_W32(sp + 0x20, R[31]);
    if ((A0 & 0xFFFFu) >= 0x18) { V0 = 0xFFFFFFFFu; R[16] = s0; R[17] = s1; return; }
    gcall_ra(0x80020648u, 0x80020738u, (u32)(s32)(s16)A0, sp + 0x10, sp + 0x12, A3);
    R[5] = 0x0FE03F81u;
    for (u32 k = 0; k < 2; k++) {
        const s32 x = (s16)MEM_R16(sp + 0x10 + 2 * k);
        const int64_t p = (int64_t)x * (int32_t)R[5];
        LO = (uint32_t)p; HI = (uint32_t)(p >> 32);
        R[7] = HI;
        const u32 v = (u32)((s32)R[7] >> 3) - (u32)(x >> 31);
        MEM_W16(k ? r : l, v);
        if (k) { R[3] = v; R[4] = (u32)(x >> 31); } else R[3] = (u32)(x >> 31);
    }
    V0 = 0;
    R[16] = s0; R[17] = s1;
}
/* 80028460: a CD read's sector done (0x8005B70C state: buffer advanced,
 * count down); at the end the callbacks restored, the drive paused (9)
 * and the user's callback (0x8005B35C) told (2) */
void n_kc_80028460(void) {
    FRAME(0x18);
    const u32 s0 = R[16], st = 0x8005B70Cu;
    MEM_W32(sp + 0x10, s0); R[16] = st;
    MEM_W32(sp + 0x14, R[31]);
    R[3] = MEM_R32(st + 8) + (MEM_R32(st + 0x10) << 2);
    MEM_W32(st + 8, R[3]);
    MEM_W32(st + 0x14, MEM_R32(st + 0x14) - 1);
    MEM_W32(st + 0x20, MEM_R32(st + 0x20) + 1);
    V0 = MEM_R32(st + 0x14);
    if (V0 != 0) { R[16] = s0; return; }
    gcall_ra(0x800284C4u, 0x800265D0u, MEM_R32(st + 0x2C), A1, A2, A3);
    if (MEM_R32(0x8005B360u) & 1) gcall_ra(0x800284E8u, 0x80026A00u, MEM_R32(st + 0x30), R[5], R[6], R[7]);
    gcall_ra(0x800284F4u, 0x800265BCu, 0x800281B8u, R[5], R[6], R[7]);
    gcall_ra(0x80028500u, 0x80026720u, 9, 0, R[6], R[7]);
    R[3] = MEM_R32(0x8005B35Cu);
    V0 = 1;
    MEM_W32(st + 0x24, 1);
    if (R[3] != 0) V0 = gcall_ra(0x80028520u, R[3], 2, MEM_R32(st + 0x34), R[6], R[7]);
    R[16] = s0;
}
/* 8001BAE8: a sequence's reverb off and its channel state reset (volume
 * 0x7F, pan 0x40) before the delta */
void n_kc_8001BAE8(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    const u32 a = (u32)(s32)(s16)A0, b = (u32)(s32)(s16)A1;
    MEM_W32(sp + 0x18, s2); R[18] = a;
    MEM_W32(sp + 0x14, s1); R[17] = b;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x10, s0);
    const u32 q = MEM_R32(0x80064678u + (a << 2)) + b * 0xB0u;
    R[16] = q;
    gcall_ra(0x8001BB38u, 0x80020358u, A0, A1, A2, A3);
    gcall_ra(0x8001BB40u, 0x80020BD8u, R[4], R[5], R[6], R[7]);
    u32 c = MEM_R8(q + 0x17);
    MEM_W8(q + c + 0x37, c);
    c = MEM_R8(q + 0x17);
    MEM_W8(q + 0x18, 0);
    MEM_W8(q + 0x19, 0);
    MEM_W16(q + (c << 1) + 0x60, 0x7F);
    c = MEM_R8(q + 0x17);
    R[3] = 0x40;
    MEM_W8(q + c + 0x27, 0x40);
    V0 = gcall_ra(0x8001BB84u, 0x8001A4A8u, a, b, R[6], R[7]);
    MEM_W32(q + 0x90, V0);
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80014CF4: queue a 0x101 request with an 8-byte parameter (copied
 * unaligned); index or -1 */
void n_kc_80014CF4(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], a = A0, prm = A1, gp = R[28];
    MEM_W32(sp + 0x10, s0); R[16] = a;
    MEM_W32(sp + 0x14, s1); R[17] = prm;
    MEM_W32(sp + 0x18, R[31]);
    if (gcall_ra(0x80014D14u, 0x80014B14u, 1, A1, A2, A3) != 0) V0 = 0xFFFFFFFFu;
    else {
        R[3] = MEM_R16(gp + 0x1E2) + 1u;
        rt_div(R[3], MEM_R16(gp + 0x1E0) + 1u);
        R[4] = HI;
        const u32 e = ((u32)MEM_R16(gp + 0x1E2) << 4) + MEM_R32(gp + 0x58);
        R[3] = 0x101;
        MEM_W16(e, 0x101);
        MEM_W32(e + 0xC, a);
        R[6] = rt_lwr(rt_lwl(R[6], prm + 3), prm);
        R[7] = rt_lwr(rt_lwl(R[7], prm + 7), prm + 4);
        rt_swl(e + 7, R[6]); rt_swr(e + 4, R[6]);
        rt_swl(e + 0xB, R[7]); rt_swr(e + 8, R[7]);
        MEM_W16(gp + 0x1E2, R[4]);
        V0 = R[4] & 0xFFFFu;
    }
    R[16] = s0; R[17] = s1;
}
/* 80030110: a matrix's six words (+8..+0x1C) copied, scaled down to fit
 * 15 bits */
void n_kc_80030110(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], m = A0, o = A1;
    MEM_W32(sp + 0x10, s0); R[16] = m;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = o;
    const u32 v = gcall_ra(0x8003012Cu, 0x800301FCu, A0, A1, A2, A3);
    const u32 w = gcall_ra(0x80030134u, 0x800302C4u, v, R[5], R[6], R[7]);
    R[3] = w - 15;
    for (u32 k = 0; k < 6; k++) {
        V0 = MEM_R32(m + 8 + 4 * k);
        if (!((s32)w < 16)) V0 = (u32)((s32)V0 >> (R[3] & 31));
        MEM_W32(o + 4 * k, V0);
    }
    R[16] = s0; R[17] = s1;
}
/* 80035798: ClearOTag: an ordering table of n entries linked in order,
 * the last to the terminator packet (0x80061A0C); returns its address */
void n_kc_80035798(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x10, s0); R[16] = A0;
    MEM_W32(sp + 0x14, s1); R[17] = A1;
    MEM_W32(sp + 0x18, R[31]);
    if (MEM_R8(0x8006194Eu) >= 2) gcall_ra(0x800357DCu, MEM_R32(0x80061948u), 0x800109C0u, A0, A1, A3);
    R[17]--;
    R[5] = 0x00FF0000u;
    if (R[17] != 0) {
        R[5] = 0x00FFFFFFu; R[6] = 0xFF000000u;
        for (;;) {
            R[17]--;
            R[4] = R[16] + 4;
            MEM_W8(R[16] + 3, 0);
            R[2] = MEM_R32(R[16]);
            R[3] = R[4] & R[5];
            MEM_W32(R[16], (R[2] & R[6]) | R[3]);
            R[16] = R[4];
            if (R[17] == 0) break;
            LOOP_POLL(0x80035810u);
        }
    }
    R[6] = 0x00FFFFFFu;
    V0 = R[16];
    R[3] = (0x800619F8u & R[6]) | 0x04000000u;
    MEM_W32(0x80061A0Cu, R[3]);
    R[4] = 0x04000000u;
    R[5] = 0x80061A0Cu & R[6];
    MEM_W32(V0, R[5]);
    R[16] = s0; R[17] = s1;
}
/* 8003A5F8: card file lookups from the 0x80062A88 hook's state: the count
 * (A1 < 0), or byte A2 - 1 (0..4) of a 5-byte entry; 0 out of range */
void n_kc_8003A5F8(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], i = A1, j = A2;
    MEM_W32(sp + 0x10, s0); R[16] = i;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = j;
    const u32 p = gcall_ra(0x8003A61Cu, MEM_R32(0x80062A88u), A0, A1, A2, A3);
    R[3] = p;
    if ((s32)i < 0) V0 = MEM_R8(p + 0xE9);
    else if (!((s32)i < (s32)MEM_R8(p + 0xE9))) V0 = 0;
    else {
        R[3] = MEM_R32(p + 4) + i * 5;
        R[6] = j - 1;
        V0 = R[6] < 5 ? MEM_R8(R[3] + R[6]) : 0;
    }
    R[16] = s0; R[17] = s1;
}
/* 80035A98: PutDrawEnv: the environment's packet built (SetDrawEnv),
 * linked to the given address and sent through the GPU driver (+8); the
 * environment kept (0x8006195C) */
void n_kc_80035A98(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], nx = A0, env = A1;
    MEM_W32(sp + 0x18, s2); R[18] = nx;
    MEM_W32(sp + 0x1C, s3); R[19] = 0x8006194Eu;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    R[17] = env;
    if (MEM_R8(0x8006194Eu) >= 2) gcall_ra(0x80035AF0u, MEM_R32(0x80061948u), 0x80010A1Cu, nx, env, A3);
    const u32 pk = env + 0x1C;
    R[16] = pk;
    gcall_ra(0x80035B00u, 0x800363B8u, pk, env, R[6], R[7]);
    MEM_W32(pk, (MEM_R32(pk) & 0xFF000000u) | (nx & 0x00FFFFFFu));
    R[3] = MEM_R32(0x80061944u);
    gcall_ra(0x80035B44u, MEM_R32(R[3] + 8), MEM_R32(R[3] + 0x18), pk, 0x40, 0);
    V0 = gcall_ra(0x80035B54u, 0x80039888u, 0x8006195Cu, env, 0x5C, R[7]);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}
/* 8003B960: a card port's write of n bytes started (when idle and the
 * 0x80062A90 hook accepts): the sizes of the header, directory and data
 * parts set */
void n_kc_8003B960(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], p = A0, n = A1;
    MEM_W32(sp + 0x10, s0); R[16] = p;
    MEM_W32(sp + 0x14, s1); R[17] = n;
    MEM_W32(sp + 0x18, R[31]);
    if (n == 0 || MEM_R32(p + 4) != 0 ||
        gcall_ra(0x8003B9A0u, MEM_R32(0x80062A90u), A0, A1, A2, A3) != 0) V0 = 0;
    else {
        V0 = 1;
        R[5] = (u32)((s32)(n + 3) >> 2) << 2;
        MEM_W8(p + 0x49, 4);
        MEM_W8(p + 0x46, 1);
        MEM_W32(p + 0x14, 0x8003BA34u);
        R[3] = MEM_R8(p + 0xE3);
        MEM_W32(p + 0x18, 0x8003BADCu);
        R[4] = MEM_R8(p + 0xE9);
        MEM_W32(p, R[5]);
        MEM_W8(p + 0x47, 0);
        R[5] += (u32)((s32)(R[3] + 1) >> 1) << 2;
        R[3] = (R[4] * 5 + 3) & 0xFFCu;
        MEM_W32(p + 4, R[5]);
        R[5] += R[3];
        MEM_W32(p + 8, R[5]);
    }
    R[16] = s0; R[17] = s1;
}
/* 800154B8: queue a 0x204 request with four shorts; index or -1 */
void n_kc_800154B8(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], gp = R[28];
    const u32 a = A0, b = A1, c = A2, d = A3;
    MEM_W32(sp + 0x10, s0); R[16] = a;
    MEM_W32(sp + 0x1C, s3); R[19] = c;
    MEM_W32(sp + 0x14, s1); R[17] = b;
    MEM_W32(sp + 0x18, s2); R[18] = d;
    MEM_W32(sp + 0x20, R[31]);
    if (gcall_ra(0x800154E8u, 0x80014B14u, 1, A1, A2, A3) != 0) V0 = 0xFFFFFFFFu;
    else {
        const u32 e = kc_cdring_next();
        MEM_W16(e, 0x204);
        MEM_W32(e + 4, (a << 16) | (b & 0xFFFF));
        R[3] = d & 0xFFFF;
        MEM_W32(e + 0xC, (c << 16) | R[3]);
        MEM_W16(gp + 0x1E2, R[5]);
        V0 = R[5] & 0xFFFFu;
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

/* 8001C4B8: a VAG's attack mode (+0x20 of the unpacked envelope: 0 for
 * 1..0x3F, 1 for 0x40..0x7F, else unchanged) from the ninth argument */
void n_kc_8001C4B8(void) {
    FRAME(0x40);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 a = A0, b = A1, c = A2;
    MEM_W32(sp + 0x28, s0);
    const u32 v = MEM_R32(sp + 0x70);
    R[16] = v;
    const u32 at = sp + 0x4C;
    MEM_W32(at, A3);
    MEM_W32(sp + 0x2C, s1); R[17] = a;
    MEM_W32(sp + 0x30, s2); R[18] = b;
    MEM_W32(sp + 0x34, s3);
    MEM_W32(sp + 0x38, R[31]);
    R[19] = c;
    gcall_ra(0x8001C510u, 0x8001EB78u, (u32)(s32)(s16)a, (u32)(s32)(s16)b, (u32)(s32)(s16)c, at);
    if (((v - 1) & 0xFF) < 0x3F) MEM_W16(sp + 0x20, 0);
    else if (((v - 0x40) & 0xFF) < 0x40) MEM_W16(sp + 0x20, 1);
    R[16] = at;
    gcall_ra(0x8001C554u, 0x8001BF24u, sp + 0x10, sp + 0x5C, sp + 0x5E, R[7]);
    V0 = gcall_ra(0x8001C574u, 0x80020398u, (u32)(s32)(s16)a, (u32)(s32)(s16)b, (u32)(s32)(s16)c, at);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}
/* 8003A500: a card port's field by number: 1 +0xE8, 2 +0xE6, 3 +0xE4, 4 the
 * block count (+0xE3) or a block's short, 0x64 +0x4C; else 0 */
void n_kc_8003A500(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], k = A1, j = A2;
    MEM_W32(sp + 0x10, s0); R[16] = k;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = j;
    const u32 p = gcall_ra(0x8003A524u, MEM_R32(0x80062A88u), A0, A1, A2, A3);
    R[3] = p;
    switch (k) {
    case 1: V0 = MEM_R8(p + 0xE8); break;
    case 2: V0 = MEM_R16(p + 0xE6); break;
    case 3: V0 = MEM_R8(p + 0xE4); break;
    case 4:
        if ((s32)j < 0) V0 = MEM_R8(p + 0xE3);
        else if ((s32)j < (s32)MEM_R8(p + 0xE3)) { R[3] = MEM_R32(p); V0 = MEM_R16((j << 1) + R[3]); }
        else V0 = 0;
        break;
    case 0x64: V0 = MEM_R32(p + 0x4C); break;
    default: V0 = 0; break;
    }
    R[16] = s0; R[17] = s1;
}
/* libgpu: wait (with timeout) for the GPU to take a DMA transfer: 1 when
 * ready, 0 (V0 = -1) on timeout */
static int kc_gpu_ready(u32 ra_vs, u32 ra_to, u32 p1, u32 p2) {
    V0 = gcall_ra(ra_vs, 0x800255F8u, 0xFFFFFFFFu, R[5], R[6], R[7]);
    R[3] = MEM_R32(0x80061A60u);
    MEM_W32(0x80061A88u, V0 + 0xF0);
    MEM_W32(0x80061A8Cu, 0);
    V0 = MEM_R32(R[3]);
    R[3] = 0x01000000u;
    for (;;) {
        V0 &= R[3];
        if (V0 != 0) LOOP_POLL(p1);
        else {
            V0 = MEM_R32(MEM_R32(0x80061A54u));
            R[3] = 0x04000000u;
            V0 &= R[3];
            if (V0 != 0) return 1;
            LOOP_POLL(p2);
        }
        if (gcall_ra(ra_to, 0x800378DCu, R[4], R[5], R[6], R[7]) != 0) { V0 = 0xFFFFFFFFu; return 0; }
        V0 = MEM_R32(MEM_R32(0x80061A60u));
        R[3] = 0x01000000u;
    }
}
/* 80037AC0 / 80037BAC: StoreImage / LoadImage: rect checked, the GPU
 * waited for, then the driver's +0x20 / +0x1C; 0 or -1 */
static void kc_gpu_image(u32 base, u32 msg, u32 fn) {
    FRAME(0x20);
    const u32 r = A0, p = A1;
    MEM_W32(sp + 0x10, R[16]); R[16] = r;
    MEM_W32(sp + 0x14, R[17]); R[17] = p;
    MEM_W32(sp + 0x18, R[31]);
    gcall_ra(base + 0x28, 0x800353DCu, msg, r, A2, A3);
    if (kc_gpu_ready(base + 0x30, base + 0x60, base + 0x80, base + 0xA0)) {
        gcall_ra(base + 0xB8, 0x80025868u, 2, 0x80037ED8u, R[6], R[7]);
        R[2] = MEM_R32(0x80061944u);
        gcall_ra(base + 0xD4, MEM_R32(R[2] + fn), r, p, R[6], R[7]);
        V0 = 0;
    }
    /* restored from the frame, as the original does (the transfer can
     * overwrite it) */
    R[16] = MEM_R32(sp + 0x10); R[17] = MEM_R32(sp + 0x14);
}
void n_kc_80037AC0(void) { kc_gpu_image(0x80037AC0u, 0x80010A84u, 0x20); }
void n_kc_80037BAC(void) { kc_gpu_image(0x80037BACu, 0x800109A8u, 0x1C); }
/* 80037DDC: DrawOTag: the GPU waited for, then the driver's +0x18 */
void n_kc_80037DDC(void) {
    FRAME(0x18);
    const u32 s0 = R[16], ot = A0;
    MEM_W32(sp + 0x10, s0); R[16] = ot;
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R8(0x8006194Eu) >= 2) gcall_ra(0x80037E18u, MEM_R32(0x80061948u), 0x800109F0u, ot, A2, A3);
    if (kc_gpu_ready(0x80037E20u, 0x80037E50u, 0x80037E70u, 0x80037E90u)) {
        gcall_ra(0x80037EA8u, 0x80025868u, 2, 0x80037ED8u, R[6], R[7]);
        R[2] = MEM_R32(0x80061944u);
        gcall_ra(0x80037EC4u, MEM_R32(R[2] + 0x18), ot, R[5], R[6], R[7]);
        V0 = 0;
    }
    R[16] = s0;
}
/* 80021F04: a note on (voice set 0x21) with left and right volumes turned
 * into a volume and pan */
void n_kc_80021F04(void) {
    FRAME(0x20);
    const u32 a = A0, b = A1, c = A2;
    const u32 l = MEM_R32(sp + 0x30), r = MEM_R32(sp + 0x34);
    R[8] = r; R[9] = b;
    R[5] = l & 0xFFFF;
    R[3] = r & 0xFFFF;
    MEM_W32(sp + 0x18, R[31]);
    if (R[5] == R[3]) { R[3] = 0x40; R[5] = l; }
    else if (R[3] < R[5]) { rt_div(R[3] << 6, R[5]); R[3] = LO; R[5] = l; }
    else { rt_div(R[5] << 6, R[3]); R[5] = r; R[3] = 0x7F - LO; }
    MEM_W32(sp + 0x10, R[5] & 0xFFFF);
    MEM_W32(sp + 0x14, R[3] & 0xFFFF);
    V0 = gcall_ra(0x80021FE0u, 0x80021888u, 0x21, (u32)(s32)(s16)a, (u32)(s32)(s16)b, c & 0xFFFF);
}
/* 80037F28: LoadTPage: an image loaded at (x, y) with its width in
 * 16-bit units for the depth; its texture page */
void n_kc_80037F28(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19];
    const u32 src = A0, tp = A1, abr = A2, x = A3;
    const u32 y = MEM_R32(sp + 0x40), w = MEM_R32(sp + 0x44), h = MEM_R32(sp + 0x48);
    MEM_W32(sp + 0x24, s3); R[19] = y;
    R[8] = src;
    MEM_W32(sp + 0x18, s0); R[16] = tp;
    MEM_W32(sp + 0x20, s2); R[18] = abr;
    MEM_W32(sp + 0x1C, s1); R[17] = x;
    MEM_W32(sp + 0x28, R[31]);
    MEM_W16(sp + 0x10, x);
    MEM_W16(sp + 0x16, h);
    MEM_W16(sp + 0x12, y);
    if (tp == 1) MEM_W16(sp + 0x14, (u32)((s32)(w + (w >> 31)) >> 1));
    else if (tp == 0) MEM_W16(sp + 0x14, (u32)((s32)((s32)w < 0 ? w + 3 : w) >> 2));
    else if (tp == 2) MEM_W16(sp + 0x14, w);
    R[3] = w;
    gcall_ra(0x80037FDCu, 0x80035620u, sp + 0x10, src, A2, A3);
    V0 = gcall_ra(0x80037FF0u, 0x80038188u, tp, abr, x, y) & 0xFFFFu;
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}
/* 8001B598: a sequence channel's program volume set, then the tone's
 * volume and the delta */
void n_kc_8001B598(void) {
    FRAME(0x38);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], s5 = R[21], s6 = R[22];
    const u32 a = A0, b = A1;
    MEM_W32(sp + 0x20, s2); R[18] = a;
    MEM_W32(sp + 0x28, s4); R[20] = b;
    MEM_W32(sp + 0x30, s6);
    const u32 as = (u32)(s32)(s16)a, bs = (u32)(s32)(s16)b;
    R[22] = as;
    MEM_W32(sp + 0x2C, s5); R[21] = bs;
    MEM_W32(sp + 0x34, R[31]);
    MEM_W32(sp + 0x24, s3);
    MEM_W32(sp + 0x1C, s1);
    MEM_W32(sp + 0x18, s0);
    const u32 q = MEM_R32(0x80064678u + (as << 2)) + bs * 0xB0u;
    R[16] = q;
    const u32 ch = MEM_R8(q + 0x17);
    R[17] = ch;
    const u32 c = q + ch;
    R[19] = c;
    gcall_ra(0x8001B614u, 0x80023078u, (u32)(s32)(s8)MEM_R8(q + 0x26), MEM_R8(c + 0x37), A2 & 0xFF, A3);
    R[20] = b << 8;
    R[18] = (a | R[20]) << 16;
    R[17] = (ch << 1) + q;
    MEM_W32(sp + 0x10, MEM_R8(c + 0x27));
    gcall_ra(0x8001B644u, 0x800239D8u, (u32)((s32)R[18] >> 16), (u32)(s32)(s8)MEM_R8(q + 0x26),
             MEM_R8(c + 0x37), MEM_R16(R[17] + 0x60));
    V0 = gcall_ra(0x8001B650u, 0x8001A4A8u, as, bs, R[6], R[7]);
    MEM_W32(q + 0x90, V0);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4; R[21] = s5; R[22] = s6;
}
/* 80014DB8: queue a 0x102 / 0x103 request pair (two ring entries); the
 * index, or -1 */
void n_kc_80014DB8(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], gp = R[28];
    const u32 a = A0, b = A1, n = A2;
    MEM_W32(sp + 0x18, s2); R[18] = a;
    MEM_W32(sp + 0x14, s1); R[17] = b;
    MEM_W32(sp + 0x10, s0); R[16] = n;
    MEM_W32(sp + 0x1C, R[31]);
    if (gcall_ra(0x80014DE0u, 0x80014B14u, 2, A1, A2, A3) != 0 || (s32)n <= 0) V0 = 0xFFFFFFFFu;
    else {
        R[5] = MEM_R16(gp + 0x1E2);
        R[3] = MEM_R16(gp + 0x1E0) + 1u;
        rt_div(R[5] + 1, R[3]);
        R[4] = HI;
        MEM_W16(gp + 0x1E2, R[4]);
        R[4] &= 0xFFFF;
        rt_div(R[4] + 1, R[3]);
        R[6] = HI;
        const u32 base = MEM_R32(gp + 0x58);
        R[5] = (R[5] << 4) + base;
        R[4] = (R[4] << 4) + base;
        MEM_W16(R[5], 0x102);
        MEM_W32(R[5] + 0xC, b);
        MEM_W16(R[4], 0x103);
        MEM_W32(R[4] + 4, n);
        MEM_W32(R[4] + 0xC, a);
        MEM_W16(gp + 0x1E2, R[6]);
        V0 = R[6] & 0xFFFFu;
    }
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80039DF4: a BIOS device's (name at 0x8006BCF8) function pointer (+0x34)
 * replaced with 0x8006BCF0's, then that function called; the flag word
 * set to 1 first if clear */
void n_kc_80039DF4(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], s5 = R[21];
    const u32 a = A0, b = A1, c = A2;
    MEM_W32(sp + 0x18, s2); R[18] = a;
    MEM_W32(sp + 0x20, s4); R[20] = b;
    MEM_W32(sp + 0x28, R[31]);
    MEM_W32(sp + 0x24, s5);
    MEM_W32(sp + 0x1C, s3);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    R[21] = c;
    if (MEM_R32(a) == 0) MEM_W32(a, 1);
    R[3] = MEM_R32(0x154);
    const uint64_t pr = (uint64_t)R[3] * 0xCCCCCCCDu;
    LO = (u32)pr; HI = (u32)(pr >> 32);
    R[16] = MEM_R32(0x150);
    R[19] = MEM_R32(0x8006BCF0u);
    R[7] = HI;
    R[3] = R[16] + (R[7] >> 6) * 0x50u;
    if (R[16] < R[3]) {
        R[17] = R[3];
        for (;;) {
            R[4] = MEM_R32(R[16]);
            if (R[4] != 0 && gcall_ra(0x80039E94u, 0x80039978u, R[4], 0x8006BCF8u, R[6], R[7]) == 0) {
                MEM_W32(R[16] + 0x34, R[19]);
                break;
            }
            R[16] += 0x50;
            if (!(R[16] < R[17])) break;
            LOOP_POLL(0x80039EACu);
        }
    }
    V0 = gcall_ra(0x80039ED0u, MEM_R32(0x8006BCF0u), a, b, c, R[7]);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4; R[21] = s5;
}
/* 8003D638: the controller port's receive step: last byte stored, the
 * reply read (8003DC9C), each slot's shorts copied less the base, then
 * 8003DCAC and the interrupt mask bits reset */
void n_kc_8003D638(void) {
    FRAME(0x18);
    R[3] = MEM_R32(0x80062B48u);
    MEM_W8(R[3], MEM_R8(0x80062B58u));
    R[3] = MEM_R32(0x80062B5Cu);
    MEM_W32(sp + 0x10, R[31]);
    MEM_W32(0x80062B5Cu, 0xFF);
    MEM_W32(0x80062B58u, R[3]);
    V0 = gcall_ra(0x8003D674u, 0x8003DC9Cu, A0, A1, A2, A3);
    MEM_W8(MEM_R32(0x80062B4Cu), V0);
    if ((V0 & 0xFF) != 0) {
        R[7] = MEM_R32(0x80062B4Cu);
        R[4] = 0;
        if (MEM_R8(R[7]) != 0) {
            R[8] = MEM_R16(0x80062B44u);
            R[6] = MEM_R32(0x80062B40u);
            R[3] = MEM_R32(0x8006C014u);
            R[5] = MEM_R32(0x80062B3Cu);
            for (;;) {
                V0 = MEM_R16(R[5]) - R[8];
                R[5] += 2;
                R[4]++;
                MEM_W16(R[3], V0);
                MEM_W16(R[3] + 2, MEM_R16(R[6]));
                R[6] += 2;
                V0 = (s32)R[4] < (s32)MEM_R8(R[7]);
                R[3] += 4;
                if (!V0) break;
                LOOP_POLL(0x8003D6FCu);
            }
        }
        gcall_ra(0x8003D70Cu, 0x8003DCACu, R[4], R[5], R[6], R[7]);
    }
    R[4] = MEM_R32(MEM_R32(0x80062B38u));
    R[3] = MEM_R32(0x80062B2Cu);
    MEM_W32(R[3], 0xFFFFFBFFu);
    V0 = MEM_R32(R[3] + 4) | 0x400;
    MEM_W16(0x80062B44u, R[4]);
    MEM_W32(R[3] + 4, V0);
}

/* 8001558C: CD mode set: 80015288's preparation, then a 4 (mode byte,
 * speed bit from A1) and 8 request pair; index or -1 */
void n_kc_8001558C(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], gp = R[28];
    MEM_W32(sp + 0x14, s1); R[17] = A0;
    MEM_W32(sp + 0x10, s0); R[16] = A1;
    MEM_W32(sp + 0x18, R[31]);
    if (gcall_ra(0x800155ACu, 0x80014B14u, 5, A1, A2, A3) != 0) V0 = 0xFFFFFFFFu;
    else {
        gcall_ra(0x800155BCu, 0x80015288u, R[17], R[5], R[6], R[7]);
        R[5] = MEM_R16(gp + 0x1E2);
        R[3] = MEM_R16(gp + 0x1E0) + 1u;
        rt_div(R[5] + 1, R[3]);
        R[4] = HI;
        MEM_W16(gp + 0x1E2, R[4]);
        R[4] &= 0xFFFF;
        rt_div(R[4] + 1, R[3]);
        R[7] = HI;
        R[6] = MEM_R32(gp + 0x58);
        R[5] = (R[5] << 4) + R[6];
        R[3] = R[16] & 1;
        R[16] = R[3] << 1;
        R[4] = (R[4] << 4) + R[6];
        V0 = (MEM_R8(gp + 0x1E4) & 0xB1) | R[16];
        MEM_W8(gp + 0x1E4, V0);
        R[3] = V0 & 0xFF;
        MEM_W16(R[5], 4);
        MEM_W32(R[5] + 4, R[3]);
        MEM_W16(R[4], 8);
        MEM_W16(gp + 0x1E2, R[7]);
        V0 = R[7] & 0xFFFFu;
    }
    R[16] = s0; R[17] = s1;
}
/* 8003A848: the card ports' enable bits set (bit 0 port 1, bit 1 port 2);
 * a port turned off after 150+ errors is reported through the 0x80062A78
 * hook; returns the previous bits */
void n_kc_8003A848(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], m = A0;
    MEM_W32(sp + 0x10, s0); R[16] = m;
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, s2);
    MEM_W32(sp + 0x14, s1);
    const u32 old = (MEM_R32(0x80062AC8u) << 1) | (MEM_R32(0x80062AC4u) < 1);
    R[17] = old;
    if (old != m) {
        MEM_W32(0x80062AACu, 0);
        if (m & 1) {
            R[18] = 0x8006BD60u;
            V0 = MEM_R32(0x8006BD60u);
            MEM_W32(0x80062AC4u, 0);
            if (!((s32)V0 < 150)) gcall_ra(0x8003A8D0u, MEM_R32(0x80062A78u), MEM_R32(0x80062AA8u), A1, A2, A3);
            MEM_W32(0x8006BD60u, 0);
        } else MEM_W32(0x80062AC4u, 1);
        if (m & 2) {
            R[16] = 0x8006BD64u;
            V0 = MEM_R32(0x8006BD64u);
            MEM_W32(0x80062AC8u, 1);
            if (!((s32)V0 < 150)) gcall_ra(0x8003A928u, MEM_R32(0x80062A78u), MEM_R32(0x80062AA8u) + 0xF0, R[5], R[6], R[7]);
            MEM_W32(0x8006BD64u, 0);
        } else MEM_W32(0x80062AC8u, 0);
        MEM_W32(0x80062AACu, 1);
    }
    V0 = old;
    R[16] = s0; R[17] = s1; R[18] = s2;
}
/* 80037C98: MoveImage: rect checked, the GPU waited for, a VRAM copy
 * packet (0x800619E4) sent through the driver's +0x18; 0, or -1 for an
 * empty rect or a timeout */
void n_kc_80037C98(void) {
    FRAME(0x20);
    const u32 r = A0, x = A1, y = A2;
    MEM_W32(sp + 0x10, R[16]); R[16] = r;
    MEM_W32(sp + 0x18, R[18]); R[18] = x;
    MEM_W32(sp + 0x14, R[17]); R[17] = y;
    MEM_W32(sp + 0x1C, R[31]);
    gcall_ra(0x80037CC8u, 0x800353DCu, 0x800109B4u, r, A2, A3);
    if (kc_gpu_ready(0x80037CD0u, 0x80037D00u, 0x80037D20u, 0x80037D40u)) {
        gcall_ra(0x80037D58u, 0x80025868u, 2, 0x80037ED8u, R[6], R[7]);
        if ((s16)MEM_R16(r + 4) == 0 || (s16)MEM_R16(r + 6) == 0) V0 = 0xFFFFFFFFu;
        else {
            R[3] = x & 0xFFFF;
            const u32 pos = (y << 16) | R[3];
            R[5] = MEM_R32(r);
            R[3] = MEM_R32(0x80061944u);
            MEM_W32(0x800619F0u, pos);
            MEM_W32(0x800619ECu, R[5]);
            MEM_W32(0x800619F4u, MEM_R32(r + 4));
            gcall_ra(0x80037DC0u, MEM_R32(R[3] + 0x18), 0x800619E4u, R[5], R[6], R[7]);
            V0 = 0;
        }
    }
    R[16] = MEM_R32(sp + 0x10); R[17] = MEM_R32(sp + 0x14); R[18] = MEM_R32(sp + 0x18);
}
/* 8001E938: a pitch word from a note and a fine value: the top bit of the
 * sample rate (A2, at most 0x3FFF) found, the normalised rate looked up in
 * the semitone (0x80059CDA) and fine (0x80059DDA) tables */
void n_kc_8001E938(void) {
    R[11] = 0;
    if (!((A2 & 0xFFFFu) < 0x4000)) R[6] = 0x3FFF;
    R[3] = R[6] & 0xFFFF;
    for (R[7] = 0;;) {
        if (((s32)R[3] >> (R[7] & 31)) & 1) R[11] = R[7];
        R[7]++;
        R[2] = (u32)((s32)R[3] >> (R[7] & 31));
        if (!((s32)R[7] < 14)) break;
        LOOP_POLL(0x8001E970u);
    }
    R[3] = R[6] & 0xFFFF;
    R[6] = R[3] << ((15 - R[11]) & 31);
    R[7] = 11;
    R[3] = R[6] & 0xFFFF;
    R[8] = 0x80059CDAu;
    for (;;) {
        if (!(R[3] < MEM_R16(R[8]))) { R[10] = R[7]; break; }
        R[7]--;
        R[8] -= 2;
        if (!((s32)R[7] >= 0)) break;
        LOOP_POLL(0x8001E9B8u);
    }
    R[3] = R[6] & 0xFFFF;
    R[2] = MEM_R16(0x80059CC4u + ((R[10] & 0xFFFF) << 1));
    R[3] <<= 15;
    rt_divu(R[3], R[2]);
    if (R[2] == 0) rt_break(0x8001E9E8u, 7168);
    R[3] = LO & 0xFFFF;
    R[7] = 0x7F;
    R[6] = 0x80059DDAu;
    for (;;) {
        if (!(R[3] < MEM_R16(R[6]))) { R[9] = R[7]; break; }
        R[7]--;
        R[6] -= 2;
        if (!((s32)R[7] >= 0)) break;
        LOOP_POLL(0x8001EA20u);
    }
    R[9] = A1 + R[9] + 1;
    R[3] = R[11] - 12;
    R[2] = A0 + R[3] * 12 + R[10];
    R[4] = R[9] & 0xFFFF;
    R[3] = R[4] >> 7;
    R[10] = R[2] + R[3];
    R[4] &= 0x7E;
    V0 = ((R[10] & 0xFFFF) << 8) | R[4];
}
/* 8001F200: a voice released: cleared outright when it still holds the
 * given VAB, program, tone and note (and +0x10 is 0xFF), else keyed off;
 * its two state shorts cleared. 0, or -1 when busy or out of range */
void n_kc_8001F200(void) {
    FRAME(0x18);
    const u32 s0 = R[16], v = A0;
    MEM_W32(sp + 0x10, s0); R[16] = v;
    R[8] = MEM_R32(sp + 0x28);
    MEM_W32(sp + 0x14, R[31]);
    if (MEM_R32(0x8006466Cu) == 1) { V0 = 0xFFFFFFFFu; R[16] = s0; return; }
    MEM_W32(0x8006466Cu, 1);
    if (!((v & 0xFFFF) < 0x18)) { MEM_W32(0x8006466Cu, 0); V0 = 0xFFFFFFFFu; R[16] = s0; return; }
    const u32 o = (u32)(s32)(s16)v * 56u;
    if ((u32)(s32)(s16)MEM_R16(0x80064F28u + o) == (u32)(s32)(s16)A1 &&
        (u32)(s32)(s16)MEM_R16(0x80064F24u + o) == (u32)(s32)(s16)A2 &&
        (u32)(s32)(s16)MEM_R16(0x80064F26u + o) == (u32)(s32)(s16)A3 &&
        (u32)(s32)(s16)MEM_R16(0x80064F1Eu + o) == (u32)(s32)(s16)R[8] &&
        (u32)(s32)(s16)MEM_R16(0x80064F10u + o) == 0xFFu)
        gcall_ra(0x8001F2D0u, 0x800227D8u, v & 0xFF, A1, A2, A3);
    else {
        MEM_W16(0x80065758u, v);
        gcall_ra(0x8001F2E8u, 0x80022818u, 0, A1, A2, A3);
    }
    V0 = 0;
    MEM_W16(0x80064F3Au + o, 0);
    MEM_W16(0x80064F2Eu + o, 0);
    MEM_W32(0x8006466Cu, 0);
    R[16] = s0;
}
/* 80015144 / 80015288: queue a 0 / 3 (with a 4-byte parameter,
 * unaligned) / 6 or 7 request triple; index or -1 */
static void kc_cdtriple(u32 ra, u32 last) {
    FRAME(0x18);
    const u32 s0 = R[16], prm = A0, gp = R[28];
    MEM_W32(sp + 0x10, s0); R[16] = prm;
    MEM_W32(sp + 0x14, R[31]);
    if (gcall_ra(ra, 0x80014B14u, 3, A1, A2, A3) != 0) { V0 = 0xFFFFFFFFu; R[16] = s0; return; }
    R[6] = MEM_R16(gp + 0x1E2);
    rt_div(R[6] + 1, MEM_R16(gp + 0x1E0) + 1u);
    V0 = HI;
    R[3] = MEM_R16(gp + 0x1E0) + 1u;
    MEM_W16(gp + 0x1E2, V0);
    rt_div((V0 & 0xFFFF) + 1, R[3]);
    R[5] = HI;
    R[4] = MEM_R16(gp + 0x1E2);
    MEM_W16(gp + 0x1E2, R[5]);
    R[5] &= 0xFFFF;
    rt_div(R[5] + 1, R[3]);
    R[3] = HI;
    V0 = MEM_R32(gp + 0x58);
    R[6] = (R[6] << 4) + V0;
    R[4] = (R[4] << 4) + V0;
    MEM_W16(R[6], 0);
    MEM_W16(R[4], 3);
    V0 = MEM_R32(gp + 0x58);
    R[5] <<= 4;
    R[7] = rt_lwr(rt_lwl(R[7], prm + 3), prm);
    rt_swl(R[4] + 0xB, R[7]);
    rt_swr(R[4] + 8, R[7]);
    R[5] += V0;
    MEM_W16(R[5], last);
    MEM_W16(gp + 0x1E2, R[3]);
    V0 = R[3] & 0xFFFFu;
    R[16] = s0;
}
void n_kc_80015144(void) { kc_cdtriple(0x8001515Cu, 6); }
void n_kc_80015288(void) { kc_cdtriple(0x800152A0u, 7); }
/* 8003D368: the controller driver started on a buffer pair: handlers set,
 * port buffers found, the port interrupt unmasked, state cleared, the
 * BIOS hook installed (8003DBB8) and the port timer started */
void n_kc_8003D368(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], buf = A0;
    MEM_W32(sp + 0x10, s0); R[16] = buf;
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x18, R[31]);
    R[17] = A1;
    gcall_ra(0x8003D384u, 0x80039A08u, A0, A1, A2, A3);
    MEM_W32(0x80062A9Cu, 0x8003D5DCu);
    MEM_W32(0x80062AA0u, 0x8003D750u);
    MEM_W32(0x80062AB0u, 0);
    MEM_W32(0x80062AA4u, 0x8003D638u);
    V0 = gcall_ra(0x8003D3C0u, 0x8003DCE8u, R[4], R[5], R[6], R[7]);
    MEM_W32(0x80062B40u, V0);
    V0 = gcall_ra(0x8003D3CCu, 0x8003DCDCu, R[4], R[5], R[6], R[7]);
    R[3] = MEM_R32(0x80062B2Cu);
    MEM_W32(0x80062B3Cu, V0);
    MEM_W32(0x8006C014u, buf + 2);
    V0 = MEM_R32(R[3] + 4);
    R[4] = 0xFFFFFBFFu;
    MEM_W32(0x80062B48u, buf);
    MEM_W32(R[3] + 4, V0 & R[4]);
    V0 = MEM_R32(R[3]);
    R[16] = buf + 1;
    MEM_W32(0x80062B4Cu, R[16]);
    MEM_W32(R[3], V0 & R[4]);
    gcall_ra(0x8003D41Cu, 0x8003DCACu, R[4], R[5], R[6], R[7]);
    MEM_W32(0x8006BFFCu, 0); MEM_W32(0x8006BFF8u, 0);
    MEM_W32(0x8006C004u, 0); MEM_W32(0x8006C000u, 0);
    MEM_W16(0x80062B44u, 0);
    MEM_W32(0x8006C00Cu, 0); MEM_W32(0x8006C008u, 0);
    V0 = gcall_ra(0x8003D458u, 0x8003D618u, R[4], R[5], R[6], R[7]);
    MEM_W32(0x80062B50u, V0);
    gcall_ra(0x8003D46Cu, 0x8003DBB8u, V0, R[17], R[6], R[7]);
    R[3] = MEM_R32(0x80062B34u);
    MEM_W32(0x80062AB0u, 1);
    MEM_W32(R[3], 0x3E8);
    MEM_W32(MEM_R32(0x80062B30u), 0);
    R[3] = MEM_R32(0x80062B30u);
    V0 = 0x43;
    MEM_W32(R[3], V0);
    gcall_ra(0x8003D4ACu, 0x80039A18u, R[4], R[5], R[6], R[7]);
    R[16] = s0; R[17] = s1;
}
/* 80015970: queue a 0 / 0xA / 0 / 4 (mode byte with bits 0 and 6
 * cleared) request run; index or -1 */
void n_kc_80015970(void) {
    FRAME(0x18);
    const u32 gp = R[28];
    MEM_W32(sp + 0x10, R[31]);
    if (gcall_ra(0x80015980u, 0x80014B14u, 4, A1, A2, A3) != 0) { V0 = 0xFFFFFFFFu; return; }
    R[6] = MEM_R16(gp + 0x1E2);
    R[3] = MEM_R16(gp + 0x1E0) + 1u;
    rt_div(R[6] + 1, R[3]);
    R[4] = HI; MEM_W16(gp + 0x1E2, R[4]); R[7] = R[4] & 0xFFFF;
    rt_div(R[7] + 1, R[3]);
    R[4] = HI; MEM_W16(gp + 0x1E2, R[4]); R[5] = R[4] & 0xFFFF;
    rt_div(R[5] + 1, R[3]);
    R[4] = HI; MEM_W16(gp + 0x1E2, R[4]); R[4] &= 0xFFFF;
    rt_div(R[4] + 1, R[3]);
    R[8] = HI;
    R[3] = MEM_R32(gp + 0x58);
    V0 = MEM_R8(gp + 0x1E4) & 0xBE;
    R[6] = (R[6] << 4) + R[3];
    R[7] = (R[7] << 4) + R[3];
    R[5] = (R[5] << 4) + R[3];
    R[4] = (R[4] << 4) + R[3];
    MEM_W8(gp + 0x1E4, V0);
    R[3] = MEM_R8(gp + 0x1E4);
    MEM_W16(R[6], 0);
    MEM_W16(R[7], 0xA);
    MEM_W16(R[5], 0);
    MEM_W16(R[4], 4);
    MEM_W32(R[4] + 4, R[3]);
    MEM_W16(gp + 0x1E2, R[8]);
    V0 = R[8] & 0xFFFFu;
}
/* 80027D78: CdSync-style wait for the drive (0x3C0 frames or 0x3C0000
 * polls, then a message and the reset at 80027988); mode 0 waits for
 * the busy bit to clear, else checks once. 0 idle, 1 busy, -1 timeout */
void n_kc_80027D78(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], mode = A0;
    MEM_W32(sp + 0x20, s2); R[18] = mode;
    MEM_W32(sp + 0x2C, R[31]);
    MEM_W32(sp + 0x28, s4);
    MEM_W32(sp + 0x24, s3);
    MEM_W32(sp + 0x1C, s1);
    MEM_W32(sp + 0x18, s0);
    V0 = gcall_ra(0x80027DA0u, 0x800255F8u, 0xFFFFFFFFu, A1, A2, A3);
    R[20] = 0x003C0000u; R[19] = 0x8005B418u; R[17] = 0x8005B6D0u; R[16] = 0x8005B498u;
    MEM_W32(0x80065970u, V0 + 0x3C0);
    MEM_W32(0x80065974u, 0);
    MEM_W32(0x80065978u, 0x80010618u);
    for (;;) {
        V0 = gcall_ra(0x80027DE8u, 0x800255F8u, 0xFFFFFFFFu, R[5], R[6], R[7]);
        int to = (s32)MEM_R32(0x80065970u) < (s32)V0;
        if (!to) {
            R[3] = MEM_R32(0x80065974u);
            MEM_W32(0x80065974u, R[3] + 1);
            to = (s32)0x003C0000 < (s32)R[3];
        }
        if (to) {
            gcall_ra(0x80027E30u, 0x80039800u, 0x8001050Cu, R[5], R[6], R[7]);
            R[4] = MEM_R8(0x8005B6D0u);
            MEM_W32(sp + 0x10, MEM_R32((MEM_R8(0x8005B6D1u) << 2) + 0x8005B498u));
            gcall_ra(0x80027E7Cu, 0x800398C8u, 0x8001051Cu, MEM_R32(0x80065978u),
                     MEM_R32((MEM_R8(0x8005B411u) << 2) + 0x8005B418u), MEM_R32((R[4] << 2) + 0x8005B498u));
            gcall_ra(0x80027E84u, 0x80027988u, R[4], R[5], R[6], R[7]);
            V0 = 0xFFFFFFFFu;
            break;
        }
        R[3] = 0x01000000u;
        if ((MEM_R32(MEM_R32(0x8005B6FCu)) & R[3]) == 0) { V0 = 0; break; }
        V0 = 1;
        if (mode != 0) break;
        LOOP_POLL(0x80027EB8u);
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}
/* 80017E8C: a string drawn with the BIOS ROM font: newline (back to the
 * start column, 0x12 down), Shift-JIS through B0 51 (language 0), else
 * space (8 wide) or an ASCII glyph (15-byte entries at 0xBFC7F8DE) */
void n_kc_80017E8C(void) {
    FRAME(0x30);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], s5 = R[21], s6 = R[22];
    const u32 str = A0, pos = A1, col = A2;
    MEM_W32(sp + 0x18, s2); R[18] = str;
    MEM_W32(sp + 0x14, s1); R[17] = pos;
    MEM_W32(sp + 0x1C, s3); R[19] = col;
    MEM_W32(sp + 0x2C, R[31]);
    MEM_W32(sp + 0x28, s6);
    MEM_W32(sp + 0x24, s5);
    MEM_W32(sp + 0x20, s4);
    MEM_W32(sp + 0x10, s0);
    const u32 n = gcall_ra(0x80017EC0u, 0x80039858u, A0, A1, A2, A3);
    R[20] = n;
    R[21] = (u32)(s32)(s16)MEM_R16(pos);
    R[22] = str;
    V0 = str < str + n;
    while (V0) {
        R[3] = MEM_R8(R[18]);
        if (R[3] == 0xA) {
            V0 = MEM_R16(pos + 2);
            MEM_W16(pos, R[21]);
            MEM_W16(pos + 2, V0 + 0x12);
        } else if (MEM_R32(0x800645B4u) == 0) {
            R[4] = MEM_R8(R[18]);
            R[18]++;
            R[4] = MEM_R8(R[18]) | (R[4] << 8);
            V0 = gcall_ra(0x80017F28u, 0x80039A98u, R[4], R[5], R[6], R[7]);
            gcall_ra(0x80017F3Cu, 0x80018000u, pos, V0, col, 7);
            V0 = MEM_R16(pos) + 1;
            R[3] = MEM_R16(pos + 4);
            MEM_W16(pos, R[3] + V0);
        } else if (R[3] == 0x20) {
            MEM_W16(pos, MEM_R16(pos) + 8);
        } else {
            R[3] = MEM_R8(R[18]) - 0x21;
            R[16] = R[3] * 15 + 0xBFC7F8DEu;
            const u32 w = gcall_ra(0x80017F8Cu, 0x800181B4u, R[16], R[5], R[6], R[7]);
            MEM_W16(pos + 4, w - (w >> 16) + 1);
            gcall_ra(0x80017FB0u, 0x80018000u, pos, R[16], col, w);
            V0 = MEM_R16(pos) + 2;
            R[3] = MEM_R16(pos + 4);
            MEM_W16(pos, R[3] + V0);
        }
        R[18]++;
        V0 = R[18] < R[22] + R[20];
        if (!V0) break;
        LOOP_POLL(0x80017FD0u);
    }
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4; R[21] = s5; R[22] = s6;
}
/* 80017D20: the boot message screen: GPU reset, a 320x240 environment,
 * the screen cleared, two lines from the language's table (0x8005970C)
 * drawn with 80017E8C, 80018248, display on */
void n_kc_80017D20(void) {
    FRAME(0xF8);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0xF0, R[31]);
    MEM_W32(sp + 0xEC, s1);
    MEM_W32(sp + 0xE8, s0);
    gcall_ra(0x80017D38u, 0x80034FF8u, 1, A1, A2, A3);
    R[16] = 0xF0;
    gcall_ra(0x80017D40u, 0x800258FCu, R[4], R[5], R[6], R[7]);
    gcall_ra(0x80017D48u, 0x80034FF8u, 5, R[5], R[6], R[7]);
    MEM_W16(0x1F801DAAu, 0);
    MEM_W32(sp + 0x10, R[16]);
    gcall_ra(0x80017D68u, 0x80038088u, sp + 0x18, 0, 0, 0x140);
    R[17] = sp + 0x78;
    MEM_W32(sp + 0x10, R[16]);
    gcall_ra(0x80017D84u, 0x80038148u, sp + 0x78, 0, 0, 0x140);
    R[16] = sp + 0x90;
    MEM_W8(sp + 0x30, 1);
    gcall_ra(0x80017D9Cu, 0x800361C0u, sp + 0x90, sp + 0x18, R[6], R[7]);
    gcall_ra(0x80017DA4u, 0x8003590Cu, sp + 0x90, R[5], R[6], R[7]);
    gcall_ra(0x80017DACu, 0x80035BA4u, sp + 0x78, R[5], R[6], R[7]);
    MEM_W32(sp + 0xD0, 0x02000000u);
    MEM_W32(sp + 0xD4, 0xE6000002u);
    MEM_W32(sp + 0xD8, 0);
    gcall_ra(0x80017DCCu, 0x8003590Cu, sp + 0xD0, R[5], R[6], R[7]);
    R[6] = 0xFFFF;
    R[3] = MEM_R32(0x800645B4u);
    R[16] = 0;
    MEM_W16(sp + 0xE6, 1);
    MEM_W16(sp + 0xE4, MEM_R8(0x8005970Eu + R[3] * 12));
    for (;;) {
        R[3] = MEM_R32(0x800645B4u) * 12;
        const u32 k = R[16];
        MEM_W16(sp + 0xE0, MEM_R16(0x80059710u + R[3]) + k);
        MEM_W16(sp + 0xE2, MEM_R16(0x80059712u + R[3]) + k);
        R[16] = k + 1;
        gcall_ra(0x80017E54u, 0x80017E8Cu, MEM_R32(0x80059714u + R[3]), sp + 0xE0, R[6], R[7]);
        R[6] = 0x8000;
        if (!((s32)R[16] < 2)) break;
        LOOP_POLL(0x80017E58u);
    }
    gcall_ra(0x80017E68u, 0x80018248u, R[4], R[5], R[6], R[7]);
    gcall_ra(0x80017E70u, 0x800352DCu, 1, R[5], R[6], R[7]);
    V0 = gcall_ra(0x80017E78u, 0x800397E8u, R[4], R[5], R[6], R[7]);
    R[16] = s0; R[17] = s1;
}

/* 80018248: the boot logo: sixteen rings of four-point polygons from the
 * radius table (0x80059724) and the direction bytes at 0x80010180, then
 * the centre quad */
void n_kc_80018248(void) {
    FRAME(0x50);
    const u32 sv[7] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22] };
    MEM_W32(sp + 0x38, sv[2]); R[18] = 0;
    MEM_W32(sp + 0x40, sv[4]); R[20] = sp + 0x10;
    MEM_W32(sp + 0x48, sv[6]); R[22] = sp + 0x28;
    MEM_W32(sp + 0x44, sv[5]); R[21] = 0x10;
    MEM_W32(sp + 0x3C, sv[3]); R[19] = 0x80059724u;
    MEM_W32(sp + 0x4C, R[31]);
    MEM_W32(sp + 0x34, sv[1]);
    MEM_W32(sp + 0x30, sv[0]);
    MEM_W32(sp + 0x10, 0x05000000u);
    MEM_W32(sp + 0x14, 0x280000FFu);
    for (;;) {
        R[17] = 0;
        R[16] = R[22];
        for (;;) {
            R[5] = 0x80010180u;
            R[2] = rt_lwr(rt_lwl(R[2], R[5] + 3), R[5]);
            R[3] = rt_lwr(rt_lwl(R[3], R[5] + 7), R[5] + 4);
            rt_swl(sp + 0x2B, R[2]); rt_swr(sp + 0x28, R[2]);
            rt_swl(sp + 0x2F, R[3]); rt_swr(sp + 0x2C, R[3]);
            R[6] = 0; R[9] = R[16]; R[8] = R[20];
            for (;;) {
                R[5] = (u32)((s32)(R[6] + 2) >> 2);
                R[3] = R[18] + (R[6] & 1);
                R[2] = MEM_R8(((R[21] - R[3]) << 1) + R[19] + R[5]);
                R[4] = (u32)(s32)(s8)MEM_R8(R[9] + 1);
                int64_t p = (int64_t)(int32_t)R[4] * (int32_t)R[2];
                LO = (u32)p; HI = (u32)(p >> 32);
                R[3] = (R[3] << 1) + R[19] + R[5];
                R[4] = (u32)(s32)(s8)MEM_R8(R[9]);
                R[7] = LO;
                R[2] = MEM_R8(R[3]);
                p = (int64_t)(int32_t)R[4] * (int32_t)R[2];
                LO = (u32)p; HI = (u32)(p >> 32);
                R[6]++;
                R[2] = (R[7] + 0x78) << 16;
                R[3] = LO + 0xA0;
                R[2] |= R[3];
                MEM_W32(R[8] + 8, R[2]);
                R[2] = (s32)R[6] < 4;
                R[8] += 4;
                if (!R[2]) break;
                LOOP_POLL(0x80018344u);
            }
            gcall_ra(0x80018354u, 0x8003590Cu, sp + 0x10, R[5], R[6], R[7]);
            R[17]++;
            R[16] += 2;
            if (!((s32)R[17] < 4)) break;
            LOOP_POLL(0x8001835Cu);
        }
        R[18]++;
        R[6] = 0x00500000u;
        if (!((s32)R[18] < 16)) break;
        LOOP_POLL(0x8001836Cu);
    }
    R[6] = 0x00500070u;
    R[5] = 0x00480078u;
    R[3] = 0x00A800C8u;
    R[2] = 0x00A000D0u;
    MEM_W32(sp + 0x18, R[6]);
    MEM_W32(sp + 0x1C, R[5]);
    MEM_W32(sp + 0x20, R[3]);
    MEM_W32(sp + 0x24, R[2]);
    V0 = gcall_ra(0x800183A8u, 0x8003590Cu, sp + 0x10, R[5], R[6], R[7]);
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6];
}
/* one axis of 800113B4: the raw value less its origin; small moves (under
 * 20 from the last) are cut to a third */
static void kc_axis(u32 v, u32 org, u32 cen, u32 cur, u32 out) {
    R[4] = v;
    if ((s32)R[4] < 0) { MEM_W32(cur, R[4]); MEM_W32(out, R[4]); return; }
    R[3] = (u32)(s32)(s16)MEM_R16(org);
    R[6] = (u32)(s32)(s16)MEM_R16(cen);
    R[4] -= R[3];
    R[5] = MEM_R32(cur) - R[6];
    R[3] = R[4] - R[5];
    V0 = (s32)R[3] >= 0 ? R[3] : 0u - R[3];
    if ((s32)V0 < 20) {
        const int64_t p = (int64_t)(int32_t)R[3] * 0x55555556;
        LO = (u32)p; HI = (u32)(p >> 32);
        R[7] = HI;
        R[4] = R[5] + (R[7] - (u32)((s32)R[3] >> 31));
    }
    V0 = R[4] + R[6];
    MEM_W32(cur, V0);
    MEM_W32(out, V0);
}
/* 800113B4: the gun's position from port 1 (pad_GetAxes): x scaled to
 * 320 wide less 0x40, y less 0x10; frame counted */
void n_kc_800113B4(void) {
    FRAME(0x18);
    const u32 gp = R[28];
    MEM_W32(sp + 0x10, R[31]);
    const u32 v = gcall_ra(0x800113C4u, 0x80013D18u, 0, A1, A2, A3);
    R[5] = 0x057619F1u;
    R[4] = ((v >> 8) & 0xFF00u) | (v >> 24);
    R[3] = R[4] * 320u;
    const uint64_t p = (uint64_t)R[3] * R[5];
    LO = (u32)p; HI = (u32)(p >> 32);
    MEM_W32(0x80062DD8u, v);
    R[7] = HI;
    kc_axis((R[7] >> 3) - 0x40, 0x80062E18u, 0x80062DACu, gp + 0x134, 0x80062DDCu);
    V0 = MEM_R32(0x80062DD8u);
    R[3] = ((V0 & 0xFF) << 8) | ((V0 & 0xFF00) >> 8);
    kc_axis(R[3] - 0x10, 0x80062E1Au, 0x80062DAEu, gp + 0x138, 0x80062DE0u);
    V0 = MEM_R8(0x80062E2Cu) + 1;
    R[3] = 1;
    MEM_W8(0x80062E40u, 1);
    MEM_W8(0x80062E2Cu, V0);
}
/* 80018000: a 15-row ROM-font glyph drawn as 1-pixel-high images: each
 * row's bits (A3 high / low halves give the bit range) become 16-bit
 * pixels (colour or 0), sent twice (x and x+1) */
void n_kc_80018000(void) {
    FRAME(0x70);
    const u32 sv[9] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23], R[30] };
    const u32 pos = A0, col = A2, bits = A3;
    MEM_W32(sp + 0x4C, sv[1]); R[17] = pos;
    MEM_W32(sp + 0x50, sv[2]); R[18] = A1;
    MEM_W32(sp + 0x60, sv[6]); R[22] = col;
    MEM_W32(sp + 0x64, sv[7]); R[23] = bits;
    MEM_W32(sp + 0x58, sv[4]); R[20] = bits >> 16;
    MEM_W32(sp + 0x6C, R[31]);
    MEM_W32(sp + 0x68, sv[8]);
    MEM_W32(sp + 0x5C, sv[5]);
    MEM_W32(sp + 0x54, sv[3]);
    MEM_W32(sp + 0x48, sv[0]);
    R[30] = (u32)(s32)(s16)MEM_R16(pos);
    R[8] = (u32)(s32)(s16)MEM_R16(pos + 2);
    R[19] = 0;
    MEM_W32(sp + 0x40, R[8]);
    V0 = (u32)(s32)(s16)MEM_R16(pos + 4);
    MEM_W32(sp + 0x14, 0xA0000000u);
    MEM_W32(sp + 0x10, ((u32)((s32)(V0 + 1) >> 1) + 3) << 24);
    V0 = MEM_R32(pos + 4);
    R[21] = R[20] & 0xFFFF;
    MEM_W32(sp + 0x1C, V0);
    for (;;) {
        R[7] = sp + 0x20;
        R[16] = 0;
        if (MEM_R8(0x8005970Cu + MEM_R32(0x800645B4u) * 12) != 0) {
            for (;;) {
                R[4] = bits & 0xFFFF;
                if (!((s32)R[4] < (s32)R[21])) {
                    R[6] = R[20] & 0xFFFF;
                    for (;;) {
                        R[5] = R[7];
                        R[7] = R[5] + 2;
                        R[3] = ((u32)((s32)MEM_R8(R[18]) >> (R[4] & 31)) & 1) ? col : 0;
                        R[4]--;
                        MEM_W16(R[5], R[3]);
                        if ((s32)R[4] < (s32)R[6]) break;
                        LOOP_POLL(0x800180ECu);
                    }
                }
                R[16]++;
                R[18]++;
                if (!((s32)R[16] < (s32)MEM_R8(0x8005970Cu + MEM_R32(0x800645B4u) * 12))) break;
                LOOP_POLL(0x80018120u);
            }
        }
        R[16] = 0;
        for (;;) {
            MEM_W32(sp + 0x18, MEM_R32(pos));
            gcall_ra(0x8001813Cu, 0x8003590Cu, sp + 0x10, R[5], R[6], R[7]);
            R[16]++;
            MEM_W16(pos, MEM_R16(pos) + 1);
            if (!((s32)R[16] < 2)) break;
            LOOP_POLL(0x80018150u);
        }
        V0 = MEM_R16(pos + 2);
        R[19]++;
        MEM_W16(pos, R[30]);
        MEM_W16(pos + 2, V0 + 1);
        V0 = (s32)R[19] < 15;
        if (!V0) break;
        LOOP_POLL(0x80018170u);
    }
    R[8] = MEM_R16(sp + 0x40);
    MEM_W16(pos + 2, R[8]);
    /* restored from the frame, as the original does (a wide bit range
     * writes past the row buffer into it) */
    R[30] = MEM_R32(sp + 0x68); R[23] = MEM_R32(sp + 0x64); R[22] = MEM_R32(sp + 0x60);
    R[21] = MEM_R32(sp + 0x5C); R[20] = MEM_R32(sp + 0x58); R[19] = MEM_R32(sp + 0x54);
    R[18] = MEM_R32(sp + 0x50); R[17] = MEM_R32(sp + 0x4C); R[16] = MEM_R32(sp + 0x48);
}
/* 80020398: a VAG's attributes written back to the VAB's tone table (32
 * bytes a tone, 16 tones a program); -1 when the VAB isn't open */
void n_kc_80020398(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], tone = A2, at = A3;
    MEM_W32(sp + 0x14, s1); R[17] = tone;
    MEM_W32(sp + 0x10, s0);
    const u32 a = (u32)(s32)(s16)A0;
    MEM_W32(sp + 0x18, R[31]);
    R[3] = MEM_R8(0x80065760u + a);
    R[16] = at;
    if (R[3] != 1) { V0 = 0xFFFFFFFFu; R[16] = s0; R[17] = s1; return; }
    gcall_ra(0x800203E0u, 0x80023F78u, a, (u32)(s32)(s16)A1, A2, A3);
    R[3] = (u32)(s32)(s8)MEM_R8(0x80065747u);
    R[3] = (u32)((s32)((tone + (R[3] << 4)) << 16) >> 11);
    static const u8 order[14] = { 0, 1, 2, 3, 4, 5, 7, 6, 8, 9, 0xA, 0xB, 0xC, 0xD };
    for (int i = 0; i < 14; i++) {
        R[4] = MEM_R8(at + order[i]);
        MEM_W8(R[3] + MEM_R32(0x80065730u) + order[i], R[4]);
    }
    R[3] += MEM_R32(0x80065730u);
    for (u32 o = 0x10; o <= 0x16; o += 2) { R[4] = MEM_R16(at + o); MEM_W16(R[3] + o, R[4]); }
    V0 = 0;
    R[16] = s0; R[17] = s1;
}
/* 800361C0: a draw environment's packet: clip area, offset, mode, texture
 * window, and (when +0x18 is set) a fill of the area clipped to the
 * screen in the environment's colour; its length in the tag byte */
void n_kc_800361C0(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], pk = A0, e = A1;
    MEM_W32(sp + 0x18, s0); R[16] = e;
    MEM_W32(sp + 0x1C, s1); R[17] = pk;
    MEM_W32(sp + 0x20, R[31]);
    V0 = gcall_ra(0x800361E8u, 0x80036648u, (u32)(s32)(s16)MEM_R16(e), (u32)(s32)(s16)MEM_R16(e + 2), A2, A3);
    MEM_W32(pk + 4, V0);
    R[4] = (u32)(s32)(s16)(MEM_R16(e + 4) + MEM_R16(e) - 1);
    R[5] = (u32)(s32)(s16)(MEM_R16(e + 2) + MEM_R16(e + 6) - 1);
    V0 = gcall_ra(0x80036220u, 0x800366E0u, R[4], R[5], R[6], R[7]);
    MEM_W32(pk + 8, V0);
    V0 = gcall_ra(0x80036234u, 0x80036778u, (u32)(s32)(s16)MEM_R16(e + 8), (u32)(s32)(s16)MEM_R16(e + 0xA), R[6], R[7]);
    MEM_W32(pk + 0xC, V0);
    V0 = gcall_ra(0x8003624Cu, 0x80036628u, MEM_R8(e + 0x17), MEM_R8(e + 0x16), MEM_R16(e + 0x14), R[7]);
    MEM_W32(pk + 0x10, V0);
    V0 = gcall_ra(0x80036258u, 0x80036794u, e + 0xC, R[5], R[6], R[7]);
    MEM_W32(pk + 0x14, V0);
    MEM_W32(pk + 0x18, 0xE6000000u);
    R[8] = 7;
    if (MEM_R8(e + 0x18) != 0) {
        MEM_W16(sp + 0x10, MEM_R16(e));
        MEM_W16(sp + 0x12, MEM_R16(e + 2));
        R[4] = MEM_R16(e + 4);
        MEM_W16(sp + 0x14, R[4]);
        MEM_W16(sp + 0x16, MEM_R16(e + 6));
        R[3] = (u32)(s32)(s16)R[4];
        if ((s32)R[3] < 0) V0 = 0;
        else if ((s32)((u32)(s32)(s16)MEM_R16(0x80061950u) - 1) < (s32)R[3]) V0 = MEM_R16(0x80061950u) - 1;
        else V0 = R[4];
        R[3] = (u32)(s32)(s16)MEM_R16(sp + 0x16);
        R[4] = MEM_R16(sp + 0x16);
        MEM_W16(sp + 0x14, V0);
        if ((s32)R[3] < 0) V0 = 0;
        else if ((s32)((u32)(s32)(s16)MEM_R16(0x80061952u) - 1) < (s32)R[3]) V0 = MEM_R16(0x80061952u) - 1;
        else V0 = R[4];
        R[6] = 7 << 2; R[7] = 8 << 2; R[5] = 9 << 2; R[8] = 10;
        MEM_W16(sp + 0x16, V0);
        MEM_W16(sp + 0x10, MEM_R16(sp + 0x10) - MEM_R16(e + 8));
        MEM_W16(sp + 0x12, MEM_R16(sp + 0x12) - MEM_R16(e + 0xA));
        R[6] += pk;
        R[4] = 0x60000000u;
        V0 = (MEM_R8(e + 0x1B) << 16) | (MEM_R8(e + 0x1A) << 8) | R[4] | MEM_R8(e + 0x19);
        MEM_W32(R[6], V0);
        R[7] += pk;
        MEM_W32(R[7], MEM_R32(sp + 0x10));
        R[5] += pk;
        MEM_W32(R[5], MEM_R32(sp + 0x14));
    }
    V0 = R[8] - 1;
    MEM_W8(pk + 3, V0);
    R[16] = s0; R[17] = s1;
}
/* 8001DED8: a sequence's volume fade step (+0x94 toward +0xAC every
 * +0x4E ticks, or by -(+0x4E) a tick); tempo-scaled volume to +0x54, the
 * fading bits (0x40, 0x80) cleared when done */
void n_kc_8001DED8(void) {
    R[9] = 0x80064678u + (u32)((s32)(A0 << 16) >> 14);
    R[3] = (u32)(s32)(s16)A1;
    R[8] = R[3] * 0xB0u;
    R[6] = A0;
    R[7] = MEM_R32(R[9]) + R[8];
    V0 = MEM_R32(R[7] + 0xA8) - 1;
    MEM_W32(R[7] + 0xA8, V0);
    if ((s32)V0 < 0) {
        R[3] = MEM_R32(R[9]) + R[8];
        R[4] = 0xFFFFFFBFu;
        MEM_W32(R[3] + 0x98, MEM_R32(R[3] + 0x98) & R[4]);
        R[3] = MEM_R32(R[9]) + R[8];
    } else {
        R[4] = (u32)(s32)(s16)MEM_R16(R[7] + 0x4E);
        if ((s32)R[4] > 0) {
            rt_div(V0, R[4]);
            V0 = HI;
            if (V0 != 0) return;
            R[3] = MEM_R32(R[7] + 0x94);
            R[4] = MEM_R32(R[7] + 0xAC);
            if (R[4] < R[3]) MEM_W32(R[7] + 0x94, R[3] - 1);
            else if (R[3] < R[4]) MEM_W32(R[7] + 0x94, R[3] + 1);
        } else {
            R[3] = MEM_R32(R[7] + 0x94);
            R[8] = MEM_R32(R[7] + 0xAC);
            int clamp = 0;
            if (R[8] < R[3]) {
                V0 = R[3] + R[4];
                MEM_W32(R[7] + 0x94, V0);
                clamp = V0 < R[8];
            } else if (R[3] < R[8]) {
                V0 = R[3] - R[4];
                R[8] = MEM_R32(R[7] + 0xAC);
                MEM_W32(R[7] + 0x94, V0);
                clamp = R[8] < V0;
            }
            if (clamp) MEM_W32(R[7] + 0x94, R[8]);
        }
        V0 = (u32)(s32)(s16)MEM_R16(R[7] + 0x50);
        R[3] = MEM_R32(R[7] + 0x94);
        int64_t p = (int64_t)(int32_t)V0 * (int32_t)R[3];
        LO = (u32)p; HI = (u32)(p >> 32);
        R[4] = MEM_R32(0x80064674u);
        R[3] = LO * 10u;
        V0 = R[4] * 60u;
        rt_divu(R[3], V0);
        if (V0 == 0) rt_break(0x8001E048u, 7168);
        R[3] = LO;
        MEM_W16(R[7] + 0x54, R[3]);
        R[3] <<= 16;
        if (!((s32)R[3] > 0)) MEM_W16(R[7] + 0x54, 1);
        V0 = MEM_R32(R[7] + 0xA8);
        if (V0 != 0) {
            R[3] = MEM_R32(R[7] + 0x94);
            V0 = MEM_R32(R[7] + 0xAC);
            if (R[3] != V0) return;
        }
        R[6] = 0x80064678u + (u32)((s32)(R[6] << 16) >> 14);
        R[3] = (u32)(s32)(s16)A1 * 0xB0u;
        R[5] = R[3] + MEM_R32(R[6]);
        R[4] = 0xFFFFFFBFu;
        MEM_W32(R[5] + 0x98, MEM_R32(R[5] + 0x98) & R[4]);
        R[3] += MEM_R32(R[6]);
    }
    R[4] = 0xFFFFFF7Fu;
    V0 = MEM_R32(R[3] + 0x98) & R[4];
    MEM_W32(R[3] + 0x98, V0);
}
/* 80019AD8: a sequence's crescendo / decrescendo step: the volume change
 * due by now (+0x48 over +0x9C ticks) applied to both channels (0..127);
 * the fading bit (0x10) cleared at the end or at a limit; volumes kept in
 * +0x5C / +0x5E */
void n_kc_80019AD8(void) {
    FRAME(0x38);
    const u32 sv[6] = { R[16], R[17], R[18], R[19], R[20], R[21] };
    const u32 a = A0, b = A1;
    R[8] = 0x80064678u + (u32)((s32)(a << 16) >> 14);
    R[7] = (u32)(s32)(s16)b * 0xB0u;
    MEM_W32(sp + 0x2C, sv[5]); R[21] = a;
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x28, sv[4]);
    MEM_W32(sp + 0x24, sv[3]);
    MEM_W32(sp + 0x20, sv[2]);
    MEM_W32(sp + 0x1C, sv[1]);
    MEM_W32(sp + 0x18, sv[0]);
    R[20] = b;
    const u32 q = MEM_R32(R[8]) + R[7];
    R[18] = q;
    R[6] = MEM_R32(q + 0xA0) + 1;
    R[3] = MEM_R32(q + 0x9C);
    MEM_W32(q + 0xA0, R[6]);
    const u32 id = (u32)(s32)(s16)(a | (b << 8));
    int clear = 0;
    if ((s32)R[3] < (s32)R[6]) clear = 1;
    else {
        int64_t p = (int64_t)(int32_t)(u32)(s32)(s16)MEM_R16(q + 0x48) * (int32_t)R[6];
        LO = (u32)p; HI = (u32)(p >> 32);
        rt_div(LO, R[3]);
        R[16] = LO - (u32)(s32)(s16)MEM_R16(q + 0x4A);
        R[3] = MEM_R16(q + 0x4A);
        if (R[16] != 0) {
            R[19] = id;
            MEM_W16(q + 0x4A, R[3] + R[16]);
            gcall_ra(0x80019BD8u, 0x80023764u, id, sp + 0x10, sp + 0x12, R[7]);
            R[17] = MEM_R16(sp + 0x10) + R[16];
            if (!((s32)R[17] < 128)) R[17] = 0x7F;
            if ((s32)R[17] < 0) R[17] = 0;
            R[16] = MEM_R16(sp + 0x12) + R[16];
            if (!((s32)R[16] < 128)) R[16] = 0x7F;
            if ((s32)R[16] < 0) R[16] = 0;
            gcall_ra(0x80019C38u, 0x800231F8u, id, R[17] & 0xFFFF, R[16] & 0xFFFF, 1);
            if ((R[17] == 0x7F && R[16] == R[17]) || (R[17] == 0 && R[16] == 0)) {
                R[2] = (u32)(s32)(s16)b * 0xB0u + MEM_R32(0x80064678u + (u32)((s32)(a << 16) >> 14));
                clear = 2;
            }
        }
    }
    if (clear) {
        if (clear == 1) R[2] = MEM_R32(R[8]) + R[7];
        R[4] = 0xFFFFFFEFu;
        R[3] = MEM_R32(R[2] + 0x98) & R[4];
        MEM_W32(R[2] + 0x98, R[3]);
    }
    V0 = gcall_ra(0x80019CBCu, 0x80023764u, id, q + 0x5C, q + 0x5E, R[7]);
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5];
}
/* 8003B6B8: a card port's reply check by state (2: directory header,
 * 3: file size, 4: a data block; the last block runs the checksum
 * (8003B928) and starts the write-back (8003B960) or reports an error
 * through the 0x80062A78 hook); 1 when a stage is complete, else 0 */
void n_kc_8003B6B8(void) {
    FRAME(0x18);
    const u32 s0 = R[16], p = A0;
    MEM_W32(sp + 0x10, s0); R[16] = p;
    MEM_W32(sp + 0x14, R[31]);
    R[3] = MEM_R8(p + 0x46);
    V0 = 1;
    if (R[3] == 2) {
        R[4] = MEM_R32(p + 0x3C);
        if (MEM_R8(R[4] + 7) != 0) V0 = 0;
        else {
            if (MEM_R8(p + 0xE3) != MEM_R8(R[4] + 3) || MEM_R8(p + 0xE4) != MEM_R8(R[4] + 4) ||
                MEM_R8(p + 0xE9) != MEM_R8(R[4] + 5) || MEM_R8(p + 0xEA) != MEM_R8(R[4] + 6))
                MEM_W16(p + 0xEE, 0xFFFF);
            else MEM_W16(p + 0xEE, 0);
            R[3] = MEM_R32(p + 0x3C);
            MEM_W8(p + 0xE3, MEM_R8(MEM_R32(p + 0x3C) + 3));
            MEM_W16(p + 0xE6, 0);
            MEM_W8(p + 0xE4, MEM_R8(R[3] + 4));
            MEM_W8(p + 0xE9, MEM_R8(MEM_R32(p + 0x3C) + 5));
            R[2] = MEM_R8(MEM_R32(p + 0x3C) + 6);
            R[3] = MEM_R16(p + 0xEE);
            MEM_W16(p + 0xEC, 0);
            MEM_W8(p + 0xEA, R[2]);
            if (R[3] != 0) V0 = 0;
            else { MEM_W8(p + 0xEB, 0); V0 = 1; }
        }
    } else if (R[3] == 3) {
        R[3] = MEM_R32(p + 0x3C);
        if (MEM_R8(R[3] + 2) != 0 || MEM_R8(R[3] + 3) != 0) V0 = 0;
        else {
            R[4] = MEM_R8(R[3] + 5) + (MEM_R8(R[3] + 4) << 8);
            R[3] = MEM_R16(p + 0xEE);
            MEM_W16(p + 0xE6, R[4]);
            if (R[3] == (R[4] & 0xFFFF)) {
                MEM_W16(p + 0xEE, 0xFFFF);
                MEM_W8(p + 0xEB, 0);
                MEM_W8(p + 0x47, 0);
                V0 = 1;
            } else { MEM_W16(p + 0xEE, R[4]); V0 = 0; }
        }
    } else if (R[3] == 4) {
        R[3] = MEM_R32(p + 0x3C);
        if (MEM_R8(R[3] + 2) != 0 || MEM_R8(R[3] + 3) != 0) V0 = 0;
        else {
            R[4] = MEM_R16(p + 0xEC) + 8 + ((MEM_R8(R[3] + 4) + 3) & 0x1FC);
            R[3] = MEM_R8(p + 0xEA);
            R[2] = MEM_R8(p + 0x47) + 1;
            MEM_W8(p + 0x47, R[2]);
            MEM_W16(p + 0xEC, R[4]);
            V0 = 0;
            if (!((R[2] & 0xFF) < R[3])) {
                if (!((s32)gcall_ra(0x8003B894u, 0x8003B928u, p, R[5], R[6], R[7]) < 129)) {
                    gcall_ra(0x8003B8B4u, MEM_R32(0x80062A78u), p, R[5], R[6], R[7]);
                    MEM_W8(p + 0x46, 0xFE);
                    MEM_W8(p + 0x49, 2);
                } else {
                    R[3] = MEM_R16(p + 0xEC);
                    if (MEM_R16(p + 0xEE) != R[3]) {
                        MEM_W16(p + 0xEE, R[3]);
                        MEM_W8(p + 0x47, 0);
                        MEM_W16(p + 0xEC, 0);
                    } else {
                        MEM_W16(p + 0xEE, 0);
                        MEM_W8(p + 0xEB, 0);
                        MEM_W8(p + 0x46, 0xFF);
                        gcall_ra(0x8003B908u, 0x8003B960u, p, p + 0x63, R[6], R[7]);
                        MEM_W8(p + 0x46, 2);
                    }
                }
                V0 = 0;
            }
        }
    }
    R[16] = s0;
}

/* signed divide with the original's break checks */
static void kc_divchk(u32 n, u32 d, u32 pc0, u32 pc1) {
    rt_div(n, d);
    if (d == 0) rt_break(pc0, 7168);
    if (d == 0xFFFFFFFFu && n == 0x80000000u) rt_break(pc1, 6144);
}
/* a light from a direction (three words at v) of length len: the GTE's
 * light and colour registers saved to buf, the unit direction (x4096) to
 * the light table (0x80065B30, slot n), the colour bytes at col (x16)
 * into the light colour matrix, rows 16..20 written back */
static void kc_light_set(u32 n, u32 v, u32 len, u32 col, u32 buf, const u32 *pcs) {
    R[12] = gte_read_ctrl(16); R[13] = gte_read_ctrl(17);
    MEM_W32(buf, R[12]); MEM_W32(buf + 4, R[13]);
    R[12] = gte_read_ctrl(18); R[13] = gte_read_ctrl(19); R[14] = gte_read_ctrl(20);
    MEM_W32(buf + 8, R[12]); MEM_W32(buf + 0xC, R[13]); MEM_W32(buf + 0x10, R[14]);
    R[12] = gte_read_ctrl(21); R[13] = gte_read_ctrl(22); R[14] = gte_read_ctrl(23);
    MEM_W32(buf + 0x14, R[12]); MEM_W32(buf + 0x18, R[13]); MEM_W32(buf + 0x1C, R[14]);
    kc_divchk(MEM_R32(v) << 12, len, pcs[0], pcs[1]);
    R[5] = n << 1;
    R[3] = 0x80065B30u + (R[5] + n) * 2;
    MEM_W16(R[3], LO);
    kc_divchk(MEM_R32(v + 4) << 12, len, pcs[2], pcs[3]);
    MEM_W16(R[3] + 2, LO);
    kc_divchk(MEM_R32(v + 8) << 12, len, pcs[4], pcs[5]);
    MEM_W16(R[3] + 4, LO);
    R[5] += buf;
    MEM_W16(R[5], MEM_R8(col) << 4);
    MEM_W16(R[5] + 6, MEM_R8(col + 1) << 4);
    V0 = MEM_R8(col + 2) << 4;
    MEM_W16(R[5] + 0xC, V0);
    R[12] = MEM_R32(buf); R[13] = MEM_R32(buf + 4);
    gte_write_ctrl(16, R[12]); gte_write_ctrl(17, R[13]);
    R[12] = MEM_R32(buf + 8); R[13] = MEM_R32(buf + 0xC); R[14] = MEM_R32(buf + 0x10);
    gte_write_ctrl(18, R[12]); gte_write_ctrl(19, R[13]); gte_write_ctrl(20, R[14]);
}
static u32 kc_sqsum(u32 v) {
    u32 s = 0;
    for (u32 o = 0; o < 0xC; o += 4) {
        const int64_t p = (int64_t)(int32_t)MEM_R32(v + o) * (int32_t)MEM_R32(v + o);
        LO = (u32)p; HI = (u32)(p >> 32);
        s += LO;
    }
    return s;
}
/* 80031EB8: a point light's direction in the object's local space (its
 * world matrix from GsGetLw) set as a light */
void n_kc_80031EB8(void) {
    FRAME(0x88);
    const u32 sv[4] = { R[16], R[17], R[18], R[19] };
    const u32 o = A0;
    MEM_W32(sp + 0x70, sv[0]); R[16] = sp + 0x30;
    MEM_W32(sp + 0x7C, sv[3]); R[19] = o;
    MEM_W32(sp + 0x80, R[31]);
    MEM_W32(sp + 0x78, sv[2]);
    MEM_W32(sp + 0x74, sv[1]);
    R[6] = MEM_R32(MEM_R32(o) + 4);
    const u32 l = MEM_R32(o + 0x14) + ((R[6] >> 16) << 2);
    R[17] = l;
    R[18] = R[6] & 0xFFFF;
    gcall_ra(0x80031F04u, 0x80033728u, MEM_R32(o + 0x18), sp + 0x30, R[6], A3);
    MEM_W32(sp + 0x60, MEM_R32(l + 4) - MEM_R32(l + 0x10));
    MEM_W32(sp + 0x64, MEM_R32(l + 8) - MEM_R32(l + 0x14));
    MEM_W32(sp + 0x68, MEM_R32(l + 0xC) - MEM_R32(l + 0x18));
    gcall_ra(0x80031F44u, 0x8002D348u, sp + 0x30, sp + 0x60, sp + 0x50, R[7]);
    R[4] = kc_sqsum(sp + 0x50);
    R[7] = LO;
    const u32 len = gcall_ra(0x80031F80u, 0x8002A3D8u, R[4], R[5], R[6], R[7]);
    R[7] = len;
    R[6] = sp + 0x10;
    if (len != 0) {
        static const u32 pcs[6] = { 0x80031FE4u, 0x80031FFCu, 0x80032038u, 0x80032050u, 0x80032074u, 0x8003208Cu };
        kc_light_set(R[18], sp + 0x50, len, l, sp + 0x10, pcs);
    }
    V0 = MEM_R32(o) + 8;
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3];
}
/* 80031C38: a list of directional lights (count at +2 of the stream),
 * each set from its two points */
void n_kc_80031C38(void) {
    FRAME(0x60);
    const u32 sv[7] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22] };
    const u32 o = A0;
    MEM_W32(sp + 0x48, sv[2]); R[18] = o;
    MEM_W32(sp + 0x4C, sv[3]); R[19] = 0;
    MEM_W32(sp + 0x5C, R[31]);
    MEM_W32(sp + 0x58, sv[6]);
    MEM_W32(sp + 0x54, sv[5]);
    MEM_W32(sp + 0x50, sv[4]);
    MEM_W32(sp + 0x44, sv[1]);
    MEM_W32(sp + 0x40, sv[0]);
    V0 = MEM_R32(o);
    R[22] = 0x80065B30u;
    R[21] = MEM_R16(V0 + 2);
    MEM_W32(o, V0 + 4);
    if (R[21] != 0) {
        R[20] = sp + 0x10;
        for (;;) {
            R[4] = MEM_R32(MEM_R32(o));
            const u32 l = MEM_R32(o + 0x14) + ((R[4] >> 16) << 2);
            R[16] = l;
            MEM_W32(sp + 0x30, MEM_R32(l + 4) - MEM_R32(l + 0x10));
            MEM_W32(sp + 0x34, MEM_R32(l + 8) - MEM_R32(l + 0x14));
            R[17] = R[4] & 0xFFFF;
            MEM_W32(sp + 0x38, MEM_R32(l + 0xC) - MEM_R32(l + 0x18));
            R[4] = kc_sqsum(sp + 0x30);
            const u32 len = gcall_ra(0x80031D04u, 0x8002A3D8u, R[4], R[5], R[6], R[7]);
            R[6] = len;
            if (len != 0) {
                static const u32 pcs[6] = { 0x80031D68u, 0x80031D80u, 0x80031DB4u, 0x80031DCCu, 0x80031DF0u, 0x80031E08u };
                kc_light_set(R[17], sp + 0x30, len, l, sp + 0x10, pcs);
            }
            MEM_W32(o, MEM_R32(o) + 4);
            R[19]++;
            V0 = (s32)R[19] < (s32)R[21];
            if (!V0) break;
            LOOP_POLL(0x80031E80u);
        }
    }
    V0 = MEM_R32(o);
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6];
}
/* 80034658: FntOpen: a debug text stream (at most 8; 48-byte records at
 * 0x80060D6C) on the given area with n characters of the shared 0x400
 * (clamped); an optional background tile (2: semi-transparent); the
 * stream's sprites prepared; its number, or -1 */
void n_kc_80034658(void) {
    FRAME(0x48);
    const u32 sv[8] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23] };
    const u32 x = A0, y = A1, w = A2, h = A3;
    R[3] = MEM_R32(0x80060EECu);
    MEM_W32(sp + 0x28, sv[2]);
    u32 n = MEM_R32(sp + 0x5C);
    const u32 bg = MEM_R32(sp + 0x58);
    MEM_W32(sp + 0x34, sv[5]); R[21] = bg;
    MEM_W32(sp + 0x30, sv[4]); R[20] = x;
    MEM_W32(sp + 0x38, sv[6]); R[22] = y;
    MEM_W32(sp + 0x2C, sv[3]); R[19] = w;
    MEM_W32(sp + 0x3C, sv[7]); R[23] = h;
    MEM_W32(sp + 0x40, R[31]);
    MEM_W32(sp + 0x24, sv[1]);
    MEM_W32(sp + 0x20, sv[0]);
    if (!((s32)R[3] < 8)) V0 = 0xFFFFFFFFu;
    else {
        if (R[3] == 0) MEM_W32(0x800618F4u, 0);
        u32 r4 = R[3] * 48u;
        R[3] = MEM_R32(0x800618F4u);
        MEM_W32(0x80060D98u + r4, w < 1);
        if (!((s32)(R[3] + n) < 1025)) n = 0x400 - R[3];
        R[18] = n;
        R[17] = 0x80060D7Cu;
        MEM_W16(sp + 0x1C, 0x100);
        MEM_W16(sp + 0x1E, 0x100);
        MEM_W16(sp + 0x18, 0);
        MEM_W16(sp + 0x1A, 0);
        MEM_W32(sp + 0x10, sp + 0x18);
        gcall_ra(0x80034730u, 0x800383E8u, r4 + 0x80060D7Cu, 0, 0, MEM_R16(0x8006A0B0u));
        R[16] = 0x80060D6Cu;
        if (bg != 0) {
            gcall_ra(0x80034758u, 0x80038348u, MEM_R32(0x80060EECu) * 48u + 0x80060D6Cu, R[5], R[6], R[7]);
            MEM_W8(MEM_R32(0x80060EECu) * 48u + 0x80060D6Cu + 4, 0);
            MEM_W8(MEM_R32(0x80060EECu) * 48u + 0x80060D6Cu + 5, 0);
            MEM_W8(MEM_R32(0x80060EECu) * 48u + 0x80060D6Cu + 6, 0);
            gcall_ra(0x800347D8u, 0x80038248u, MEM_R32(0x80060EECu) * 48u + 0x80060D6Cu, (bg ^ 2) < 1, R[6], R[7]);
        }
        R[3] = MEM_R32(0x80060EECu) * 48u;
        R[4] = MEM_R32(0x800618F4u);
        const u32 rec = R[3] + 0x80060D6Cu;
        MEM_W16(rec + 8, x);
        MEM_W16(rec + 0xA, y);
        MEM_W16(rec + 0xC, w);
        MEM_W16(rec + 0xE, h);
        MEM_W32(0x80060D88u + R[3], n);
        MEM_W32(0x80060D94u + R[3], 0);
        MEM_W32(0x80060D90u + R[3], R[4] + 0x80065CB0u);
        MEM_W32(0x80060D8Cu + R[3], (R[4] << 4) + 0x800660B0u);
        MEM_W8(MEM_R32(0x80060D90u + R[3]), 0);
        R[16] = MEM_R32(0x80060D8Cu + MEM_R32(0x80060EECu) * 48u);
        R[17] = 0;
        if ((s32)n > 0) {
            for (;;) {
                gcall_ra(0x8003489Cu, 0x80038308u, R[16], R[5], R[6], R[7]);
                R[17]++;
                MEM_W16(R[16] + 0xE, MEM_R16(0x8006A0B2u));
                R[16] += 0x10;
                if (!((s32)R[17] < (s32)n)) break;
                LOOP_POLL(0x800348B0u);
            }
        }
        R[4] = MEM_R32(0x80060EECu);
        V0 = R[4];
        MEM_W32(0x800618F4u, MEM_R32(0x800618F4u) + n);
        MEM_W32(0x80060EECu, R[4] + 1);
    }
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6]; R[23] = sv[7];
}
/* 8002FE28: the view matrix (0x80065BB0) from a reference view: identity
 * (0x80065BD0) rolled by -rz, then pitched and turned toward the target
 * (axis matrices 0x78 and 0x79), the eye's negated position rotated as
 * the translation; the stream advanced */
void n_kc_8002FE28(void) {
    FRAME(0xC0);
    const u32 sv[6] = { R[16], R[17], R[18], R[19], R[20], R[21] };
    const u32 o = A0;
    MEM_W32(sp + 0xB4, sv[5]); R[21] = o;
    MEM_W32(sp + 0xB0, sv[4]); R[20] = 0x80065BB0u;
    MEM_W32(sp + 0xB8, R[31]);
    MEM_W32(sp + 0xAC, sv[3]);
    MEM_W32(sp + 0xA8, sv[2]);
    MEM_W32(sp + 0xA4, sv[1]);
    MEM_W32(sp + 0xA0, sv[0]);
    const u32 v = MEM_R32(o + 0x14);
    R[19] = v;
    for (u32 k = 0; k < 0x20; k += 4) MEM_W32(0x80065BB0u + k, MEM_R32(0x80065BD0u + k));
    gcall_ra(0x8002FEB0u, 0x800302E8u, 0x80065BB0u, 0u - MEM_R32(v + 4), A2, A3);
    gcall_ra(0x8002FEBCu, 0x80030110u, v, sp + 0x10, R[6], R[7]);
    int64_t p;
#define KC_SQ(x) (p = (int64_t)(int32_t)(x) * (int32_t)(x), LO = (u32)p, HI = (u32)(p >> 32), LO)
    R[5] = KC_SQ(MEM_R32(sp + 0x1C) - MEM_R32(sp + 0x10));
    R[4] = KC_SQ(MEM_R32(sp + 0x20) - MEM_R32(sp + 0x14));
    R[3] = KC_SQ(MEM_R32(sp + 0x24) - MEM_R32(sp + 0x18));
    const u32 len = gcall_ra(0x8002FF10u, 0x8002A3D8u, R[5] + R[4] + R[3], R[5], R[6], R[7]);
    R[18] = len;
    if (len != 0) {
        R[17] = MEM_R32(sp + 0x14) - MEM_R32(sp + 0x20);
        R[16] = R[17] << 12;
        kc_divchk(R[16], len, 0x8002FF3Cu, 0x8002FF54u);
        R[16] = LO;
        R[4] = KC_SQ(MEM_R32(sp + 0x1C) - MEM_R32(sp + 0x10));
        R[3] = KC_SQ(MEM_R32(sp + 0x24) - MEM_R32(sp + 0x18));
        R[16] = 0u - R[16];
        const u32 h = gcall_ra(0x8002FF98u, 0x8002A3D8u, R[4] + R[3], R[5], R[6], R[7]);
        R[17] = h;
        kc_divchk(h << 12, len, 0x8002FFACu, 0x8002FFC4u);
        R[6] = LO;
        R[18] = sp + 0x30;
        R[16] <<= 16;
        gcall_ra(0x8002FFECu, 0x8002E138u, sp + 0x30, (u32)((s32)R[16] >> 16), (u32)(s32)(s16)R[6], 0x78);
        R[16] = h;
        gcall_ra(0x8002FFFCu, 0x8002D4A8u, 0x80065BB0u, sp + 0x30, R[6], R[7]);
        if (h != 0) {
            R[17] = MEM_R32(sp + 0x1C) - MEM_R32(sp + 0x10);
            kc_divchk(R[17] << 12, h, 0x80030024u, 0x8003003Cu);
            R[5] = LO;
            R[17] = MEM_R32(sp + 0x24) - MEM_R32(sp + 0x18);
            kc_divchk(R[17] << 12, h, 0x80030064u, 0x8003007Cu);
            R[6] = LO;
            gcall_ra(0x800300A0u, 0x8002E138u, sp + 0x30, (u32)(s32)(s16)(0u - R[5]), (u32)(s32)(s16)R[6], 0x79);
            gcall_ra(0x800300ACu, 0x8002D4A8u, 0x80065BB0u, sp + 0x30, R[6], R[7]);
        }
        MEM_W32(sp + 0x90, 0u - MEM_R32(v + 8));
        MEM_W32(sp + 0x94, 0u - MEM_R32(v + 0xC));
        MEM_W32(sp + 0x98, 0u - MEM_R32(v + 0x10));
        gcall_ra(0x800300E0u, 0x8002D348u, 0x80065BB0u, sp + 0x90, 0x80065BB0u + 0x14, R[7]);
    }
#undef KC_SQ
    V0 = MEM_R32(o) + 4;
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5];
}
/* 80024DD0: n SPU voices allocated at a priority: for each, a free voice
 * (+0x1D == 0 and no envelope) or else the lowest-priority, quietest,
 * oldest one; the chosen ones claimed (age, priority, cleared state,
 * noise off), the others aged by n. The voice mask, or -1 if none */
void n_kc_80024DD0(void) {
    FRAME(0x38);
    const u32 sv[8] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23] };
    MEM_W32(sp + 0x1C, sv[3]); R[19] = 0;
    MEM_W32(sp + 0x18, sv[2]); R[18] = 0;
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x2C, sv[7]);
    MEM_W32(sp + 0x28, sv[6]);
    MEM_W32(sp + 0x24, sv[5]);
    MEM_W32(sp + 0x20, sv[4]);
    MEM_W32(sp + 0x14, sv[1]);
    MEM_W32(sp + 0x10, sv[0]);
    const u32 n = A0, pri = A1;
#define VB(o) (0x80064F00u + (o))
    if ((n & 0xFF) != 0) {
        R[16] = 1;
        R[20] = 0 < (s32)(u32)(s32)(s8)MEM_R8(0x80065734u);
        R[12] = 0xFFFF;
        for (;;) {
            R[13] = pri & 0xFF; R[10] = 0; R[11] = 0x63; R[14] = 0x63; R[17] = 0;
            if (R[20]) {
                R[15] = (u32)(s32)(s8)MEM_R8(0x80065734u);
                R[3] = 0;
                for (;;) {
                    if (((1u << (R[3] & 31)) & R[18]) == 0) {
                        R[9] = R[3] * 56u;
                        R[8] = R[9];
                        if ((s8)MEM_R8(VB(0x2D) + R[9]) == 0 && MEM_R16(VB(0x16) + R[9]) == 0) { R[14] = R[17]; break; }
                        R[6] = R[13] & 0xFFFF;
                        R[7] = (u32)(s32)(s16)MEM_R16(VB(0x2A) + R[8]);
                        R[3] = MEM_R16(VB(0x2A) + R[8]);
                        if ((s32)R[7] < (s32)R[6]) {
                            R[13] = R[3];
                            R[12] = MEM_R16(VB(0x16) + R[8]);
                            R[10] = MEM_R16(VB(0x12) + R[8]);
                            R[11] = R[17];
                        } else if (R[7] == R[6]) {
                            R[7] = MEM_R16(VB(0x16) + R[8]);
                            R[6] = R[7] & 0xFFFF;
                            R[3] = R[12] & 0xFFFF;
                            if (R[6] < R[3]) {
                                R[10] = MEM_R16(VB(0x12) + R[8]);
                                R[12] = R[7];
                                R[11] = R[17];
                            } else if (R[6] == R[3]) {
                                if ((s32)R[10] < (s32)(u32)(s32)(s16)MEM_R16(VB(0x12) + R[9])) {
                                    R[10] = MEM_R16(VB(0x12) + R[9]);
                                    R[11] = R[17];
                                }
                            }
                        } else R[3] = R[12] & 0xFFFF;
                    }
                    R[17]++;
                    R[3] = R[17] & 0xFF;
                    if (!((s32)R[3] < (s32)R[15])) break;
                    LOOP_POLL(0x80024F50u);
                }
            }
            R[3] = R[14] & 0xFF;
            if (R[3] != 0x63) V0 = R[16] << (R[3] & 31);
            else if ((R[11] & 0xFF) != 0x63) V0 = R[16] << (R[11] & 31);
            else { V0 = 0xFFFFFFFFu; goto out; }
            R[18] |= V0;
            R[19]++;
            R[12] = 0xFFFF;
            if (!((R[19] & 0xFF) < (n & 0xFF))) break;
            LOOP_POLL(0x80024F98u);
        }
    }
    R[19] = n;
    R[17] = 0;
    if ((s32)(u32)(s32)(s8)MEM_R8(0x80065734u) > 0) {
        R[20] = 1; R[22] = n & 0xFF; R[21] = pri & 0xFF; R[23] = 2;
        for (;;) {
            R[4] = R[17] & 0xFF;
            R[5] = 1u << (R[4] & 31);
            if ((R[5] & R[18]) == 0) {
                R[3] = R[4] * 56u;
                MEM_W16(VB(0x12) + R[3], MEM_R16(VB(0x12) + R[3]) + R[22]);
            } else {
                R[19]--;
                R[16] = R[4] * 56u;
                MEM_W16(VB(0x12) + R[16], R[19] & 0xFF);
                MEM_W16(VB(0x2A) + R[16], R[21]);
                MEM_W16(VB(0x2E) + R[16], 0);
                MEM_W16(VB(0x3A) + R[16], 0);
                if ((u32)(s32)(s8)MEM_R8(VB(0x2D) + R[16]) == R[23]) gcall_ra(0x80025070u, 0x800210C8u, 0, R[5], R[6], R[7]);
                MEM_W8(VB(0x2D) + R[16], R[20]);
            }
            R[17]++;
            if (!((s32)(R[17] & 0xFF) < (s32)(u32)(s32)(s8)MEM_R8(0x80065734u))) break;
            LOOP_POLL(0x80025090u);
        }
    }
    V0 = R[18];
out:
#undef VB
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6]; R[23] = sv[7];
}
/* 80034910: FntFlush: a debug text stream's characters (tab 32, newline,
 * ~cRGB colour, wrap at the right edge unless auto-sized) laid out as
 * 8x8 sprites, with its background tile (sized to the text when +0x2C
 * is set) drawn; the stream emptied. Its OT, or 0 when not open */
void n_kc_80034910(void) {
    FRAME(0x50);
    const u32 sv[9] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23], R[30] };
    MEM_W32(sp + 0x1C, 0x80); MEM_W32(sp + 0x20, 0x80);
    MEM_W32(sp + 0x4C, R[31]);
    MEM_W32(sp + 0x48, sv[8]); MEM_W32(sp + 0x44, sv[7]); MEM_W32(sp + 0x40, sv[6]);
    MEM_W32(sp + 0x3C, sv[5]); MEM_W32(sp + 0x38, sv[4]); MEM_W32(sp + 0x34, sv[3]);
    MEM_W32(sp + 0x30, sv[2]); MEM_W32(sp + 0x2C, sv[1]); MEM_W32(sp + 0x28, sv[0]);
    MEM_W32(sp + 0x14, 0);
    MEM_W32(sp + 0x24, 0x80);
    u32 id = A0;
    if ((s32)id < 0 || !((s32)id < (s32)MEM_R32(0x80060EECu))) {
        id = MEM_R32(0x80060EF0u);
        if (MEM_R32(0x80060D90u + id * 48u) == 0) { V0 = 0; goto out; }
    }
    {
        const u32 st = id * 48u + 0x80060D6Cu;
        R[19] = st;
        R[6] = st + 0x10;
        MEM_W32(sp + 0x10, R[6]);
        R[16] = MEM_R32(st + 0x24);
        R[30] = MEM_R32(st + 0x1C);
        R[17] = (u32)(s32)(s16)MEM_R16(st + 8);
        R[21] = (u32)(s32)(s16)MEM_R16(st + 0xA);
        R[2] = (u32)(s32)(s16)MEM_R16(st + 0xC);
        MEM_W32(sp + 0x18, R[21] + (u32)(s32)(s16)MEM_R16(st + 0xE));
        R[18] = MEM_R32(st + 0x20);
        R[22] = MEM_R32(st + 0x2C);
        R[23] = R[17] + R[2];
        gcall_ra(0x800349F8u, 0x80038228u, MEM_R32(sp + 0x10), A1, R[6], A3);
        for (;;) {
            if ((s8)MEM_R8(R[16]) == 0) break;
            R[3] = MEM_R8(R[16]);
            if (R[30] == 0) break;
            const s32 c = (s8)R[3];
            R[20] = 0;
            int glyph = 0, adv8 = 0;
            if (c == 0x20) adv8 = 1;
            else if (c < 33) {
                if (c == 9) { R[17] += 0x20; goto wrapchk; }
                else if (c == 0xA) { R[20] = 1; goto newline; }
                else glyph = 1;
            } else if (c != 0x7E) glyph = 1;
            else {
                R[16]++;
                if ((s8)MEM_R8(R[16]) == 0x63) {
                    R[16]++; const s32 r = (s8)MEM_R8(R[16]);
                    R[16]++; const s32 g = (s8)MEM_R8(R[16]);
                    R[16]++;
                    MEM_W32(sp + 0x1C, (u32)(r - 0x30) << 4);
                    const s32 b = (s8)MEM_R8(R[16]);
                    MEM_W32(sp + 0x20, (u32)(g - 0x30) << 4);
                    MEM_W32(sp + 0x24, (u32)(b - 0x30) << 4);
                }
                goto newline;
            }
            if (glyph) {
                R[3] = MEM_R8(R[16]);
                if (R[3] - 0x61 < 0x1A) R[3] = (u32)((s32)(s8)R[3] - 0x40);
                else R[3] = (u32)((s32)(s8)R[3] - 0x20);
                R[4] = (u32)((s32)((s32)R[3] >= 0 ? R[3] : R[3] + 0xF) >> 4);
                MEM_W8(R[18] + 0xC, (R[3] - (R[4] << 4)) << 3);
                MEM_W8(R[18] + 0xD, R[4] << 3);
                MEM_W16(R[18] + 8, R[17]);
                MEM_W16(R[18] + 0xA, R[21]);
                MEM_W8(R[18] + 4, MEM_R8(sp + 0x1C));
                MEM_W8(R[18] + 5, MEM_R8(sp + 0x20));
                R[6] = MEM_R8(sp + 0x24);
                MEM_W8(R[18] + 6, R[6]);
                const u32 pr = R[18];
                R[18] += 0x10;
                gcall_ra(0x80034B30u, 0x800381E8u, MEM_R32(sp + 0x10), pr, R[6], R[7]);
                adv8 = 1;
            }
            if (adv8) R[17] += 8;
        wrapchk:
            if (!((s32)R[17] < (s32)R[23]) && R[22] == 0) R[20] = 1;
        newline:
            if (R[20] != 0) {
                if ((s32)MEM_R32(sp + 0x14) < (s32)R[17]) MEM_W32(sp + 0x14, R[17]);
                R[21] += 8;
                R[17] = (u32)(s32)(s16)MEM_R16(st + 8);
                if (!((s32)R[21] < (s32)MEM_R32(sp + 0x18))) break;
            }
            R[16]++;
            R[30]--;
            if ((s8)MEM_R8(R[16]) == 0) break;
            LOOP_POLL(0x80034B94u);
        }
        if (MEM_R8(st + 7) != 0) {
            gcall_ra(0x80034BB8u, 0x800381E8u, MEM_R32(sp + 0x10), st, R[6], R[7]);
            if (R[22] != 0) {
                MEM_W16(st + 0xC, MEM_R32(sp + 0x14) - MEM_R16(st + 8));
                MEM_W16(st + 0xE, R[21] - (MEM_R16(st + 0xA) - 8));
            }
        }
        gcall_ra(0x80034BECu, 0x80035968u, MEM_R32(sp + 0x10), R[5], R[6], R[7]);
        R[3] = MEM_R32(st + 0x24);
        V0 = MEM_R32(sp + 0x10);
        MEM_W32(st + 0x28, 0);
        MEM_W8(R[3], 0);
    }
out:
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6]; R[23] = sv[7]; R[30] = sv[8];
}
/* FntPrint's character store: the stream's next byte; 1 when the stream
 * has overflowed (count past +0x1C) */
static int kc_fnt_put(u32 st, u32 c) {
    V0 = MEM_R32(st + 0x28);
    R[3] = MEM_R32(st + 0x24) + V0;
    MEM_W8(R[3], c);
    R[3] = MEM_R32(st + 0x1C);
    V0++;
    MEM_W32(st + 0x28, V0);
    return (s32)R[3] < (s32)V0;
}
/* 80034C2C: FntPrint: formatted text (%d, %x/%X, %c, %s with a width, 0
 * padding for numbers) added to a debug text stream (the given one, or
 * the current one when the first argument isn't a stream number). The
 * stream's length, or -1 when it's full or not open */
void n_kc_80034C2C(void) {
    const u32 csp = R[29];
    MEM_W32(csp, A0); MEM_W32(csp + 4, A1); MEM_W32(csp + 8, A2); MEM_W32(csp + 0xC, A3);
    FRAME(0x238);
    const u32 sv[6] = { R[16], R[17], R[18], R[19], R[20], R[21] };
    MEM_W32(sp + 0x230, R[31]);
    MEM_W32(sp + 0x22C, sv[5]); MEM_W32(sp + 0x228, sv[4]); MEM_W32(sp + 0x224, sv[3]);
    MEM_W32(sp + 0x220, sv[2]); MEM_W32(sp + 0x21C, sv[1]); MEM_W32(sp + 0x218, sv[0]);
    MEM_W32(sp + 0x238, A0);
    MEM_W32(sp + 0x210, sp + 0x23C);
    if ((s32)A0 < 0 || !((s32)A0 < (s32)MEM_R32(0x80060EECu))) {
        V0 = MEM_R32(0x80060EF0u);
        R[3] = MEM_R32(0x80060D90u + V0 * 48u);
        R[19] = A0;
        MEM_W32(sp + 0x238, V0);
        if (R[3] == 0) goto fail;
    } else {
        R[19] = MEM_R32(sp + 0x23C);
        MEM_W32(sp + 0x210, sp + 0x240);
    }
    {
        const u32 st = MEM_R32(sp + 0x238) * 48u + 0x80060D6Cu;
        R[17] = st;
        if ((s32)MEM_R32(st + 0x1C) < (s32)MEM_R32(st + 0x28)) { LOOP_POLL(0x80034CF4u); goto fail; }
        R[4] = (u32)(s32)(s8)MEM_R8(R[19]);
        if (R[4] == 0) goto end;
        R[20] = 0x25; R[21] = 0xCCCCCCCDu;
        for (;;) {
            if (R[4] == 0x25) {
                R[19]++;
                R[4] = (u32)(s32)(s8)MEM_R8(R[19]);
                R[18] = 0;
                if (R[4] != 0x25) goto spec;
            }
            if (kc_fnt_put(st, R[4])) goto fail;
            goto next;
        spec:
            R[6] = R[4] == 0x30;
            while (R[4] - 0x30 < 10) {
                LOOP_POLL(0x80034D98u);
                R[18] = R[18] * 10 - 0x30 + R[4];
                R[19]++;
                R[4] = (u32)(s32)(s8)MEM_R8(R[19]);
            }
            if (!((s32)R[18] > 0)) R[18] = 1;
            R[3] = R[4] - 0x58;
            R[16] = sp + 0x210;
            if (R[3] < 0x21) {
                LOOP_POLL(0x80034DCCu);
                switch (R[4]) {
                case 'd':
                    V0 = MEM_R32(sp + 0x210);
                    R[4] = MEM_R32(V0);
                    MEM_W32(sp + 0x210, V0 + 4);
                    if ((s32)R[4] < 0) { R[4] = 0u - R[4]; R[6] = 0x2D; } else R[6] = 0;
                    R[5] = 0;
                    for (;;) {
                        const uint64_t p = (uint64_t)R[4] * R[21];
                        LO = (u32)p; HI = (u32)(p >> 32);
                        R[16]--;
                        R[5]++;
                        R[7] = HI;
                        R[3] = R[7] >> 3;
                        MEM_W8(R[16], R[4] - R[3] * 10 + 0x30);
                        R[4] = R[3];
                        if (R[5] == 0) { LOOP_POLL(0x80034E2Cu); continue; }
                        if (R[4] != 0) { LOOP_POLL(0x80034E34u); continue; }
                        break;
                    }
                    V0 = (s32)R[5] < (s32)R[18];
                    if (R[6] == 0) goto f10;
                    R[16]--;
                    MEM_W8(R[16], R[6]);
                    R[5]++;
                    goto f0c;
                case 'X': case 'x':
                    V0 = MEM_R32(sp + 0x210);
                    R[5] = 0;
                    R[4] = MEM_R32(V0);
                    MEM_W32(sp + 0x210, V0 + 4);
                    R[16]--;
                    for (;;) {
                        R[3] = MEM_R32(0x800618F8u) + (R[4] & 0xF);
                        R[4] >>= 4;
                        R[5]++;
                        MEM_W8(R[16], MEM_R8(R[3]));
                        if (R[5] == 0) { LOOP_POLL(0x80034E88u); R[16]--; continue; }
                        R[16]--;
                        if (R[4] != 0) { LOOP_POLL(0x80034E90u); continue; }
                        break;
                    }
                    R[16]++;
                    if (R[6] == 0) goto f0c;
                    if (!((s32)R[5] < (s32)R[18])) goto f50;
                    R[3] = 0x30;
                    for (;;) {
                        R[16]--;
                        R[5]++;
                        MEM_W8(R[16], R[3]);
                        if (!((s32)R[5] < (s32)R[18])) break;
                        LOOP_POLL(0x80034EBCu);
                    }
                    V0 = 0;
                    goto f10;
                case 'c':
                    R[16]--;
                    V0 = MEM_R32(sp + 0x210);
                    R[5] = 1;
                    MEM_W8(R[16], MEM_R8(V0));
                    MEM_W32(sp + 0x210, V0 + 4);
                    goto f0c;
                case 's':
                    V0 = MEM_R32(sp + 0x210);
                    R[16] = MEM_R32(V0);
                    MEM_W32(sp + 0x210, V0 + 4);
                    R[5] = gcall_ra(0x80034F08u, 0x80039858u, R[16], R[5], R[6], R[7]);
                    goto f0c;
                default: goto f0c;
                }
            }
        f0c:
            V0 = (s32)R[5] < (s32)R[18];
        f10:
            if (V0 != 0) {
                for (;;) {
                    if (kc_fnt_put(st, 0x20)) { LOOP_POLL(0x80034F38u); goto fail; }
                    R[18]--;
                    if (!((s32)R[5] < (s32)R[18])) break;
                    LOOP_POLL(0x80034F48u);
                }
            }
        f50:
            R[5]--;
            if (R[5] != 0xFFFFFFFFu) {
                R[6] = 0xFFFFFFFFu;
                for (;;) {
                    R[4] = MEM_R8(R[16]);
                    R[16]++;
                    if (kc_fnt_put(st, R[4])) { LOOP_POLL(0x80034F88u); goto fail; }
                    R[5]--;
                    if (R[5] == R[6]) break;
                    LOOP_POLL(0x80034F94u);
                }
            }
        next:
            R[19]++;
            R[4] = (u32)(s32)(s8)MEM_R8(R[19]);
            if (R[4] == 0) break;
            LOOP_POLL(0x80034FA8u);
        }
    end:
        MEM_W8(MEM_R32(st + 0x24) + MEM_R32(st + 0x28), 0);
        V0 = MEM_R32(st + 0x28);
        goto out;
    }
fail:
    V0 = 0xFFFFFFFFu;
out:
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5];
}
/* memory card helpers for 80039408: B0 5C polled until the port's done
 * bit; the 127-byte XOR checksum of a frame stored at +0x7F */
static void kc_card_done(u32 port, u32 ra, u32 pc) {
    for (;;) {
        V0 = gcall_ra(ra, 0x800397D8u, (u32)((s32)port >> 4), R[5], R[6], R[7]) & 1;
        if (V0 != 0) break;
        LOOP_POLL(pc);
    }
    V0 = 1;
}
static void kc_card_sum(u32 p, u32 pc) {
    R[4] = p; R[5] = 0; R[3] = 0x7E;
    for (;;) {
        V0 = MEM_R8(R[4]);
        R[4]++;
        R[3]--;
        V0 ^= R[5];
        R[5] = V0;
        if (!((s32)R[3] >= 0)) break;
        LOOP_POLL(pc);
    }
    MEM_W8(R[4], V0);
}
/* 80039408: a memory card formatted: the 15 directory frames (free,
 * 0xA0), the 20 broken-sector frames (-1), then the "MC" header written,
 * read back and the card's state checked (A0 AC); 1 on success, else 0 */
void n_kc_80039408(void) {
    FRAME(0x38);
    const u32 sv[8] = { R[16], R[17], R[18], R[19], R[20], R[21], R[22], R[23] };
    const u32 port = A0, buf = 0x8006BC70u;
    MEM_W32(sp + 0x1C, sv[3]); R[19] = port;
    MEM_W32(sp + 0x10, sv[0]); R[16] = 0;
    MEM_W32(sp + 0x20, sv[4]); R[20] = buf;
    MEM_W32(sp + 0x28, sv[6]); R[22] = 1;
    MEM_W32(sp + 0x24, sv[5]); R[21] = 1;
    MEM_W32(sp + 0x18, sv[2]); R[18] = 0x8006BA30u;
    MEM_W32(sp + 0x30, R[31]);
    MEM_W32(sp + 0x2C, sv[7]);
    MEM_W32(sp + 0x14, sv[1]);
    for (;;) {
        gcall_ra(0x8003945Cu, 0x80039878u, buf, 0x80, A2, A3);
        gcall_ra(0x80039468u, 0x80039878u, R[18], 0x20, R[6], R[7]);
        R[3] = R[16] << 5;
        MEM_W32(0x8006BA30u + R[3], 0xA0);
        MEM_W32(0x8006BA34u + R[3], 0);
        MEM_W16(0x8006BA38u + R[3], 0xFFFF);
        for (u32 k = 0; k < 0x20; k += 4) MEM_W32(buf + k, MEM_R32(R[18] + k));
        R[2] = MEM_R32(R[18] + 0x10); R[3] = MEM_R32(R[18] + 0x14); R[5] = MEM_R32(R[18] + 0x1C);
        R[17] = R[16] + 1;
        kc_card_sum(buf, 0x80039538u);
        gcall_ra(0x80039550u, 0x80039028u, R[4], R[5], R[6], R[7]);
        V0 = gcall_ra(0x80039564u, 0x80039018u, port, R[17], buf, R[7]);
        if (V0 == 1) kc_card_done(port, 0x80039574u, 0x80039578u); else V0 = 0;
        R[16]++;
        if (V0 != 1) { V0 = 0; goto out; }
        R[18] += 0x20;
        if (!((s32)R[16] < 15)) break;
        LOOP_POLL(0x8003959Cu);
    }
    R[16] = 0; R[23] = 0xFFFFFFFFu; R[20] = buf; R[22] = 1; R[21] = 1; R[17] = 0x8006BC10u;
    for (;;) {
        MEM_W32(R[17], R[23]);
        gcall_ra(0x800395D4u, 0x80039878u, buf, 0x80, R[6], R[7]);
        R[2] = MEM_R32(R[17]);
        MEM_W32(buf, R[2]);
        R[18] = R[16] + 0x10;
        kc_card_sum(buf, 0x80039608u);
        gcall_ra(0x80039620u, 0x80039028u, R[4], R[5], R[6], R[7]);
        V0 = gcall_ra(0x80039634u, 0x80039018u, port, R[18], buf, R[7]);
        if (V0 == 1) kc_card_done(port, 0x80039644u, 0x80039648u); else V0 = 0;
        R[16]++;
        if (V0 != 1) { V0 = 0; goto out; }
        R[17] += 4;
        if (!((s32)R[16] < 20)) break;
        LOOP_POLL(0x8003966Cu);
    }
    R[16] = buf;
    gcall_ra(0x80039688u, 0x80039878u, buf, 0x80, R[6], R[7]);
    R[5] = 0; R[4] = 0; R[3] = 0x7E;
    MEM_W8(buf, 0x4D);
    MEM_W8(buf + 1, 0x43);
    for (;;) {
        V0 = MEM_R8(R[16]);
        R[16]++;
        R[3]--;
        V0 ^= R[4];
        R[4] = V0;
        if (!((s32)R[3] >= 0)) break;
        LOOP_POLL(0x800396B4u);
    }
    MEM_W8(R[16], V0);
    R[16] = 0;
    gcall_ra(0x800396D4u, 0x80039028u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x800396E8u, 0x80039018u, port, 0, buf, R[7]);
    R[3] = 1;
    R[16] = 0;
    if (V0 == 1) { kc_card_done(port, 0x800396FCu, 0x80039700u); R[16] = 1; }
    if (R[16] != 1) { V0 = 0; goto out; }
    gcall_ra(0x80039724u, 0x80039878u, buf, 0x80, R[6], R[7]);
    gcall_ra(0x8003972Cu, 0x80039028u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x80039740u, 0x800397C8u, port, 0, buf, R[7]);
    if (V0 == R[16]) { kc_card_done(port, 0x80039750u, 0x80039754u); R[16] = 1; } else R[16] = 0;
    if (R[16] != 1) { V0 = 0; goto out; }
    gcall_ra(0x80039770u, 0x80039028u, R[4], R[5], R[6], R[7]);
    V0 = gcall_ra(0x80039778u, 0x80038FA8u, port, R[5], R[6], R[7]);
    if (V0 != R[16]) { V0 = 0; goto out; }
    kc_card_done(port, 0x80039788u, 0x8003978Cu);
out:
    R[16] = sv[0]; R[17] = sv[1]; R[18] = sv[2]; R[19] = sv[3]; R[20] = sv[4]; R[21] = sv[5]; R[22] = sv[6]; R[23] = sv[7];
}
/* 80015ED4: the disc check state machine (gp+0x1C4), one step a call
 * (0 resets it): speed and mode requests queued, the drive's status
 * polled (lid open, spinning), the disc checked (cd_CheckDisc) and the
 * drive reset on a bad read. Returns 0 busy, 1 open / no disc, 2 waiting,
 * 3 ok, 4 retrying */
void n_kc_80015ED4(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17], gp = R[28];
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    if (A0 == 0) { MEM_W32(gp + 0x1C4, 0); V0 = 0; goto out; }
    R[3] = MEM_R32(gp + 0x1C4);
    R[16] = 0;
    if (!(R[3] < 7)) goto r16;
    LOOP_POLL(0x80015F20u);
    switch (R[3]) {
    case 0:
        gcall_ra(0x80015F30u, 0x80014FF4u, 0, A1, A2, A3);
        gcall_ra(0x80015F38u, 0x80015970u, R[4], R[5], R[6], R[7]);
        V0 = MEM_R32(gp + 0x1C4) + 1;
        goto setst;
    case 1:
        if (gcall_ra(0x80015F50u, 0x80014B14u, MEM_R16(gp + 0x1E0) + 1u, A1, A2, A3) != 0) goto r16;
        V0 = MEM_R32(gp + 0x1C4) + 1;
        goto setst;
    case 2: case 3: case 4:
        R[17] = gcall_ra(0x80015F70u, 0x8002657Cu, 1, 0, A2, A3);
        if (R[17] != 2) goto r16;
        gcall_ra(0x80015F90u, 0x800265E4u, 1, 0, gp + 0x1F4, R[7]);
        R[3] = MEM_R32(gp + 0x1C4);
        R[4] = 3;
        if (R[3] == 3) {
            R[16] = 1;
            if ((MEM_R8(gp + 0x1F4) & 0x10) == 0) MEM_W32(gp + 0x1C4, 4);
            goto r16;
        }
        if ((s32)R[3] < 4) {
            if (R[3] != R[17]) goto r16;
            R[16] = 1;
            if (MEM_R8(gp + 0x1F4) & 0x10) MEM_W32(gp + 0x1C4, R[4]);
            goto r16;
        }
        if (R[3] != 4) goto r16;
        R[3] = MEM_R8(gp + 0x1F4);
        if (R[3] & 2) MEM_W32(gp + 0x1C4, 5);
        R[16] = 2;
        if (R[3] & 0x10) MEM_W32(gp + 0x1C4, MEM_R32(gp + 0x1C4) - 1);
        goto r16;
    case 5:
        R[16] = 2;
        if (gcall_ra(0x80016058u, 0x8002657Cu, 1, 0, A2, A3) != R[16]) goto r16;
        if (gcall_ra(0x80016070u, 0x80026854u, 0x13, 0, gp + 0x1F4, R[7]) != 1) goto r16;
        R[3] = MEM_R8(gp + 0x1F4);
        if ((R[3] & 1) == 0) {
            gcall_ra(0x80016098u, 0x8001614Cu, 0, R[5], R[6], R[7]);
            V0 = MEM_R32(gp + 0x1C4) + 1;
            goto setst;
        }
        if (R[3] & 2) goto r16;
        V0 = 3;
        goto setst;
    default: /* 6 */
        R[16] = 2;
        R[3] = gcall_ra(0x800160C4u, 0x8001614Cu, 1, A1, A2, A3);
        if (R[3] == 1) { R[16] = 3; goto r16; }
        if ((s32)R[3] < (s32)R[16]) {
            if (R[3] != 0) goto r16;
            R[16] = 1; V0 = 2;
            goto setst;
        }
        if (R[3] == R[16]) {
            gcall_ra(0x80016120u, 0x800265E4u, 0xE, gp + 0x1E4, 0, R[7]);
            R[16] = 4;
            goto r16;
        }
        if (R[3] != 0x10) goto r16;
        R[16] = 1; V0 = 3;
        goto setst;
    }
setst:
    MEM_W32(gp + 0x1C4, V0);
r16:
    V0 = R[16];
out:
    R[16] = s0; R[17] = s1;
}
static inline void kc_mul(u32 a, u32 b) { const int64_t p = (int64_t)(int32_t)a * (int32_t)b; LO = (u32)p; HI = (u32)(p >> 32); }
static inline void kc_mulu(u32 a, u32 b) { const uint64_t p = (uint64_t)a * b; LO = (u32)p; HI = (u32)(p >> 32); }
/* x * k / 127 (the compiler's multiply-high form) */
static inline u32 kc_div127(u32 x) { kc_mulu(x, 0x04104105u); return (HI + ((x - HI) >> 1)) >> 5; }
/* 80022218: a voice keyed on: its volume from the master, sequence, VAB,
 * program and tone volumes (sequences other than 0x21 scaled by their own
 * left / right), panned by the program, tone and channel pans, mono when
 * set, squared unless 0x21; pitch through 80022788; the voice's
 * registers and key-on / reverb masks updated */
void n_kc_80022218(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], v = A0;
    MEM_W32(sp + 0x1C, s3); R[19] = v;
    R[8] = 0x80065754u;
    MEM_W32(sp + 0x20, R[31]);
    MEM_W32(sp + 0x18, s2); MEM_W32(sp + 0x14, s1); MEM_W32(sp + 0x10, s0);
    R[4] = MEM_R8(MEM_R32(0x8006572Cu) + 0x18);
    R[3] = (u32)(s32)(s8)MEM_R8(0x80065744u);
    kc_mul(R[3], (R[4] << 14) - R[4]);
    R[3] = LO;
    kc_mul(R[3], 0x82061029u);
    R[4] = (u32)(s32)(s8)MEM_R8(0x8006574Au);
    R[5] = HI;
    R[7] = (u32)((s32)(R[5] + R[3]) >> 13) - (u32)((s32)R[3] >> 31);
    kc_mul(R[7], R[4]);
    R[3] = LO;
    kc_mul(R[3], (u32)(s32)(s8)MEM_R8(0x8006574Du));
    R[2] = LO;
    kc_mulu(R[2], 0x040C2051u);
    R[4] = MEM_R16(R[8]);
    R[5] = (R[4] & 0xFF) << 2;
    R[4] = (u32)(s32)(s16)R[4];
    R[3] = HI;
    R[3] += (R[2] - R[3]) >> 1;
    R[6] = R[3] >> 13;
    R[3] = (u32)((s32)(R[4] & 0xFF00) >> 8);
    R[3] = MEM_R32(0x80064678u + R[5]) + R[3] * 0xB0u;
    R[7] = R[6];
    if (R[4] != 0x21) {
        kc_mul(R[6], MEM_R16(R[3] + 0x58)); R[2] = LO;
        kc_mul(R[6], MEM_R16(R[3] + 0x5A)); R[3] = LO;
        R[4] = 0x02040811u;
        kc_mulu(R[2], R[4]); R[5] = HI;
        kc_mulu(R[3], R[4]);
        R[5] += (R[2] - R[5]) >> 1;
        R[7] = R[5] >> 6;
        R[4] = HI;
        R[4] += (R[3] - R[4]) >> 1;
        R[6] = R[4] >> 6;
    }
    /* program pan (0x8006574E), tone pan (0x8006574B), channel pan (0x80065745) */
    R[4] = (u32)(s32)(s8)MEM_R8(0x8006574Eu);
    kc_mul(R[6], R[4]);
    if (R[4] < 0x40) { R[2] = LO; R[18] = R[7]; R[17] = kc_div127(R[2]); }
    else { kc_mul(R[7], 0x7F - R[4]); R[2] = LO; R[17] = R[6]; R[18] = kc_div127(R[2]); }
    R[4] = (u32)(s32)(s8)MEM_R8(0x8006574Bu);
    kc_mul(R[17], R[4]);
    if (R[4] < 0x40) { R[2] = LO; R[17] = kc_div127(R[2]); }
    else { kc_mul(R[18], 0x7F - R[4]); R[2] = LO; R[18] = kc_div127(R[2]); }
    R[4] = (u32)(s32)(s8)MEM_R8(0x80065745u);
    kc_mul(R[4], R[17]);
    if (R[4] < 0x40) { R[2] = LO; R[17] = kc_div127(R[2]); }
    else { kc_mul(R[18], 0x7F - R[4]); R[2] = LO; R[18] = kc_div127(R[2]); }
    R[3] = (u32)(s32)(s16)MEM_R16(0x80065720u);
    R[2] = R[18] < R[17];
    if (R[3] == 1) { if (R[2]) R[18] = R[17]; else R[17] = R[18]; }
    R[6] = 0x80065754u;
    R[3] = (u32)(s32)(s16)MEM_R16(R[6]);
    kc_mul(R[18], R[18]);
    if (R[3] != 0x21) {
        R[4] = LO;
        kc_mul(R[17], R[17]); R[5] = LO;
        R[2] = 0x00040011u;
        kc_mulu(R[4], R[2]); R[3] = HI;
        kc_mulu(R[5], R[2]);
        R[3] += (R[4] - R[3]) >> 1;
        R[18] = R[3] >> 13;
        R[2] = HI;
        R[2] += (R[5] - R[2]) >> 1;
        R[17] = R[2] >> 13;
    }
    R[4] = ((u32)(s32)(s8)MEM_R8(0x80065742u) - (u32)(s32)(s8)MEM_R8(0x80065750u)) & 0x3F;
    gcall_ra(0x80022568u, 0x80022788u, R[4], R[5], R[6], R[7]);
    R[16] = v & 0xFF;
    R[3] = R[16] << 4;
    MEM_W16(0x80065472u + R[3], R[17]);
    R[2] = MEM_R8(0x80065450u + R[16]);
    MEM_W16(0x80065470u + R[3], R[18]);
    MEM_W8(0x80065450u + R[16], R[2] | 3);
    if (R[16] < 0x10) { R[7] = 1u << (R[16] & 31); R[6] = 0; }
    else { R[7] = 0; R[3] = R[16] - 0x10; R[6] = 1u << (R[3] & 31); }
    R[2] = (v & 0xFF) * 56u;
    R[4] = (u32)(s32)(s8)MEM_R8(0x80065734u);
    MEM_W16(0x80064F14u + R[2], 0xA);
    R[5] = 0;
    if ((s32)R[4] > 0) {
        R[8] = 1;
        for (;;) {
            R[4] = (u32)(s32)(s16)R[5];
            if ((MEM_R32(0x80059874u) & (R[8] << (R[4] & 31))) == 0) {
                R[3] = R[4] * 56u;
                MEM_W8(0x80064F2Du + R[3], MEM_R8(0x80064F2Du + R[3]) & 1);
            }
            R[5]++;
            if (!((s32)(s16)R[5] < (s32)(s8)MEM_R8(0x80065734u))) break;
            LOOP_POLL(0x80022664u);
        }
    }
    MEM_W8(0x80064F2Du + (v & 0xFF) * 56u, 2);
    R[3] = MEM_R16(0x80064F00u) | R[7];
    R[4] = MEM_R16(0x80064F02u) | R[6];
    R[2] = MEM_R16(0x80065638u);
    MEM_W16(0x80064F00u, R[3]);
    R[2] &= ~R[3];
    MEM_W16(0x80064F02u, R[4]);
    MEM_W16(0x80065638u, R[2]);
    R[2] = MEM_R16(0x8006563Au) & ~R[4];
    R[3] = MEM_R8(0x80065752u) & 4;
    MEM_W16(0x8006563Au, R[2]);
    if (R[3] != 0) {
        R[2] = MEM_R16(0x80064F04u) | R[7];
        R[3] = MEM_R16(0x80064F06u) | R[6];
        MEM_W16(0x80064F04u, R[2]);
        MEM_W16(0x80064F06u, R[3]);
    } else {
        R[3] = ~R[7];
        MEM_W16(0x80064F04u, MEM_R16(0x80064F04u) & R[3]);
        R[3] = ~R[6];
        R[2] = MEM_R16(0x80064F06u) & R[3];
        MEM_W16(0x80064F06u, R[2]);
    }
    MEM_W16(0x80064F08u, R[7]);
    MEM_W16(0x80064F0Au, R[6]);
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3;
}

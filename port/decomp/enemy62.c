/* Enemy program ENEMPROG 62 (loaded in enemy slot B at 0x80100000).
 * Unlike the other enemy programs it was built without optimisation:
 * every argument and local lives in the stack frame, and the helpers
 * the others share (the animation start and event bit, the wall test)
 * are its own copies.
 *
 * Decompiled from the game's code; RAM-identical to the originals
 * (checked with tools/eq). */
#include "enemprog.h"
#include "poll.h"

void n_e62_StartAnim(void);
void n_e62_AnimEvent(void);
void n_e62_CrossedWall(void);
void n_e62_Advance(void);
void n_e62_WallsAround(void);
void n_e62_WallToPlayer(void);
void n_e62_PlayerBetween(void);
void n_e62_NotFacing(void);

/* 80100004 (e, anim, blend): start animation `anim`: shown, wanted
 * (+0x860), +0x85C = 1, the blend frames, +0x320 bits 2, 3, 15 cleared. */
void n_e62_StartAnim(void) {
    const u32 e = A0;
    GV(u8, e) = 1;
    EN_FLAGS(e) &= 0xFFFF7FF3u;
    GV(u16, e + 0x860) = (u16)A1;
    GV(u16, e + 0x85C) = 1;
    GV(u32, e + 0x8B0) = A2;
}

/* 80100088 (e, part, k): the animation event bit of part `part`, k
 * frames ahead (back when playing backwards). */
void n_e62_AnimEvent(void) {
    V0 = en_anim_event(A0, A1, A2);
}

/* 80100108's caller: the sign the original takes of a side test (0 counts
 * as negative). */
static s32 e62_sign(s32 v) { return v == 0 ? -1 : v / (v < 0 ? -v : v); }

/* 801001B0 (from, to): the first wall the path from -> to crosses from
 * its front, or -1. */
void n_e62_CrossedWall(void) {
    FRAME(0x60);
    const u32 from = A0, to = A1;
    u32 w = GV(u32, 0x800B60CC);
    const s32 n = GV(u8, 0x800B60C8);
    for (s32 i = 0;; ) {
        if (!(i < n)) break;
        GS(u32, sp + 0x10) = GV(u32, w + 0);
        GS(u32, sp + 0x18) = GV(u32, w + 4);
        GS(u32, sp + 0x20) = GV(u32, w + 8);
        GS(u32, sp + 0x28) = GV(u32, w + 0xC);
        s32 a = (s32)GCALL4(0x8007C04Cu, sp + 0x10, sp + 0x20, MEM_R32(from), MEM_R32(from + 8));
        if (a <= 0) {
            s32 b = (s32)GCALL4(0x8007C04Cu, sp + 0x10, sp + 0x20, MEM_R32(to), MEM_R32(to + 8));
            a = e62_sign(a);
            b = e62_sign(b);
            if ((s32)((u32)a * (u32)b) < 0) {
                s32 c = (s32)GCALL4(0x8007C04Cu, from, to, GS(u32, sp + 0x10), GS(u32, sp + 0x18));
                s32 d = (s32)GCALL4(0x8007C04Cu, from, to, GS(u32, sp + 0x20), GS(u32, sp + 0x28));
                c = e62_sign(c);
                d = e62_sign(d);
                if ((s32)((u32)c * (u32)d) < 0) { V0 = (u32)i; return; }
            }
        }
        w += 0x10;
        i++;
        LOOP_POLL(0x801004C0u);
    }
    V0 = (u32)-1;
}

/* 80100640 (rot, out, dist): the step dist ahead along rot (the GTE's
 * rotation from template 0x80065B90), rounded to 1/32. */
void n_e62_Advance(void) {
    FRAME(0x48);
    const u32 rot = A0, out = A1;
    const u32 m = sp + 0x10, v = sp + 0x30;
    for (u32 k = 0; k < 0x20; k += 4) GS(u32, m + k) = GV(u32, 0x80065B90 + k);
    GS(u16, v + 0) = 0;
    GS(u16, v + 2) = 0;
    GS(u16, v + 4) = (u16)(A2 << 5);
    GCALL2(0x8002AA68u, rot, m);
    GCALL1(0x8002A778u, m);
    GCALL1(0x8002A7A8u, m);
    GCALL3(0x8002A958u, v, out, sp + 0x38);
    for (u32 k = 0; k < 3; k++) GS(u16, v + k * 2) = (u16)(((s32)MEM_R32(out + k * 4) >> 4) & 1);
    for (u32 k = 0; k < 3; k++) MEM_W32(out + k * 4, (u32)((s32)MEM_R32(out + k * 4) >> 5));
    for (u32 k = 0; k < 3; k++) MEM_W32(out + k * 4, MEM_R32(out + k * 4) + (u32)(s32)GS(s16, v + k * 2));
}

/* 80100824 (e): pushed off the walls round it: looking 400 out in four
 * directions (from 45 degrees round), each one that crosses a wall moves
 * it 30 back the other way. */
void n_e62_WallsAround(void) {
    FRAME(0x38);
    const u32 e = A0;
    const s16 keep = GV(s16, e + 0x1C6);
    GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + 0x200) & 0xFFF);
    for (s32 i = 0;; ) {
        if (!(i < 4)) break;
        const u32 v = sp + 0x18;
        A0 = EN_ROT(e); A1 = v; A2 = (u32)-400;
        n_e62_Advance();
        GS(s32, v + 0) += GV(s32, e + 0x1B8);
        GS(s32, v + 8) += GV(s32, e + 0x1C0);
        A0 = EN_POS(e); A1 = v;
        n_e62_CrossedWall();
        if (V0 != (u32)-1) {
            GCALL3(F_ROT_STEP, EN_ROT(e), v, 0x1E);
            GV(s32, e + 0x87C) += GS(s32, v + 0);
            GV(s32, e + 0x884) += GS(s32, v + 8);
        }
        GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + 0x400) & 0xFFF);
        i++;
        LOOP_POLL(0x801009A8u);
    }
    GV(u16, e + 0x1C6) = (u16)keep;
}

/* 80100B1C (e): is there a wall between it and the player? */
void n_e62_WallToPlayer(void) {
    FRAME(0x20);
    A0 = EN_POS(A0); A1 = PLAYER_POS_ADDR;
    n_e62_CrossedWall();
    V0 = V0 != (u32)-1;
}

/* 80100BA0 (e, k): is the player between two lines out of it 100 long,
 * spread by k (0 narrow, 1 wide, else very narrow)? */
void n_e62_PlayerBetween(void) {
    FRAME(0x40);
    const u32 e = A0, k = A1;
    const u32 r = sp + 0x30;
    GS(u16, r + 4) = 0;
    GS(u16, r + 0) = 0;
    GS(u16, r + 2) = GV(u16, e + 0x1C6);
    GS(u16, r + 2) = (u16)(GS(u16, r + 2) + (k == 0 ? 0x71u : k == 1 ? 0x3F9u : 0x22u));
    GCALL3(F_ROT_STEP, r, sp + 0x20, 0x64);
    GS(s32, sp + 0x20) += GV(s32, e + 0x198);
    GS(s32, sp + 0x28) += GV(s32, e + 0x1A0);
    GS(u16, r + 2) = (u16)(GS(u16, r + 2) + (k == 0 ? 0xFF1Eu : k == 1 ? 0xF80Eu : 0xFFBCu));
    GCALL3(F_ROT_STEP, r, sp + 0x10, 0x64);
    GS(s32, sp + 0x10) += GV(s32, e + 0x198);
    GS(s32, sp + 0x18) += GV(s32, e + 0x1A0);
    if ((s32)GCALL4(0x8007C04Cu, EN_POS(e), sp + 0x20, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z) <= 0) { V0 = 0; return; }
    if ((s32)GCALL4(0x8007C04Cu, EN_POS(e), sp + 0x10, (u32)EP_PLAYER_X, (u32)EP_PLAYER_Z) >= 0) { V0 = 0; return; }
    V0 = 1;
}

/* 80100DC4 (e): 1 unless it and the player face each other (their yaws
 * 0x47D..0xB83 apart). */
void n_e62_NotFacing(void) {
    const u32 e = A0;
    s32 d = (s32)GV(s16, 0x800A8606) - (s32)GV(s16, e + 0x1C6);
    if (d < 0) d = -d;
    const u16 a = (u16)d;
    V0 = (a < 0x47D || !(a < 0xB84)) ? 1 : 0;
}

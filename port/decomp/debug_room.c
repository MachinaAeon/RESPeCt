/* The developers' room select, left in the game's main module: nothing
 * calls it (0x80073578 and 0x800845D4 have no callers, and 0x80073274 is
 * only called by the first). With a light gun pad the d-pad picked a
 * stage (0x800B4BA0, 0..17) and a room (0x800B3E20, up to the stage's
 * count in the table at 0x800A0CC4), shown with a debug print, and Start
 * went there. 0x8009087C loaded the door animations from the
 * development PC.
 *
 * Checked against the translations as far as dead code can be: function
 * tests of every path that returns, and for the waits (the room load,
 * the 180 frames, the PC file that isn't there) that both builds are in
 * the same state when the run ends.
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "libgs.h"
#include "poll.h"

#define LUI_OF(a) ((u32)((((a) + 0x8000u) >> 16) << 16))
#define DR_STAGE    0x800B4BA0u
#define DR_ROOM     0x800B3E20u
#define DR_ROOMS    0x800A0CC4u   /* rooms per stage (bytes) */
#define DR_GO       0x800B3E18u
#define DR_SCRIPT   0x800A8614u   /* the script to start in */
#define DR_PLAYER   0x800A85C0u   /* g_player: position at +0x18 */

/* the start script and place for the picked stage */
static void dr_place(void) {
    MEM_W32(DR_PLAYER + 0x18, 0x2AF8);
    MEM_W32(DR_PLAYER + 0x1C, 0xFFFFD120u);
    MEM_W16(0x800B4D6Au, 0xD120);
    MEM_W32(DR_PLAYER + 0x20, 0x14820);
    MEM_W32(DR_SCRIPT, 0);
}
static const u32 dr_scripts[5] = {0, 0xC, 0x11, 0x12, 0x13};

/* 80073274: the menu, once a frame */
void n_debug_RoomSelect(void) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    const u32 pad = MEM_R32(0x80062E38u);
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x14, s1);
    MEM_W32(sp + 0x10, s0);
    V0 = 0x400000;
    if (pad != 0x200000 && pad != 0x400000) goto out;
    {
        const u32 held = 0x800B4B98u, prev = 0x800B3CE0u;
        if ((MEM_R32(held) & 0x10) && !(MEM_R32(prev) & 0x10)) {
            const u32 n = MEM_R32(DR_STAGE) + 1;
            MEM_W32(DR_STAGE, n);
            if (!((s32)n < 0x12)) MEM_W32(DR_STAGE, 0);
        } else if ((MEM_R32(held) & 0x40) && !(MEM_R32(prev) & 0x40)) {
            const u32 n = MEM_R32(DR_STAGE) - 1;
            MEM_W32(DR_STAGE, n);
            if ((s32)n < 0) MEM_W32(DR_STAGE, 0x11);
        } else if ((MEM_R32(held) & 0x20) && !(MEM_R32(prev) & 0x20)) {
            MEM_W32(DR_ROOM, MEM_R32(DR_ROOM) + 1);
        } else if ((MEM_R32(held) & 0x80) && !(MEM_R32(prev) & 0x80)) {
            MEM_W32(DR_ROOM, MEM_R32(DR_ROOM) - 1);
        }
    }
    R[16] = LUI_OF(DR_ROOM);
    if ((s32)MEM_R32(DR_ROOM) < 0) MEM_W32(DR_ROOM, MEM_R8(MEM_R32(DR_STAGE) + DR_ROOMS));
    R[17] = LUI_OF(DR_STAGE);
    const u32 stage = MEM_R32(DR_STAGE);
    V0 = (s32)MEM_R8(stage + DR_ROOMS) < (s32)MEM_R32(DR_ROOM);
    if (V0) MEM_W32(DR_ROOM, 0);
    gcall_ra(0x80073430u, 0x80034C2Cu, 0x8006C1F0u, stage, MEM_R32(DR_ROOM), A3);
    V0 = LUI_OF(DR_GO);
    if (!(MEM_R32(0x800B4B98u) & 0x800)) goto out;
    MEM_W32(DR_SCRIPT, 0);
    MEM_W32(DR_GO, MEM_R32(DR_GO) + 1);
    const u32 st = MEM_R32(DR_STAGE);
    if (st == 5) {
        MEM_W32(DR_SCRIPT, 2);
    } else if (st == 6) {
        dr_place();
    } else if (st == 1) {
        const u32 room = MEM_R32(DR_ROOM);
        if (room < 5) {
            LOOP_POLL(0x800734E4u);
            MEM_W32(DR_SCRIPT, dr_scripts[room]);
        }
    }
    gcall_ss(0x80073530u, 0x800809B4u, R[4], R[5], R[6], R[7]);
    MEM_W16(0x80062E7Cu, 0xFFFF);
    V0 = LUI_OF(0x80062DE5u);
    MEM_W8(0x80062DE5u, 0);
    gcall_ss(0x80073548u, 0x8008DAD0u, R[4], R[5], R[6], R[7]);
    gcall_ss(0x80073554u, 0x8007428Cu, 0x800C3E50u, R[5], R[6], R[7]);
    gcall_ss(0x8007355Cu, 0x8009250Cu, R[4], R[5], R[6], R[7]);
    gcall_ss(0x80073564u, 0x80092248u, R[4], R[5], R[6], R[7]);
out:
    R[16] = s0; R[17] = s1;
}

/* 80073578: a breakpoint, mode 3 (0x80062DD4) and the menu */
void n_debug_RoomSelectBreak(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    rt_break(0x80073580u, 1);
    V0 = 3;
    MEM_W16(0x80062DD4u, 3);
    gcall_ss(0x80073594u, 0x80073274u, A0, A1, A2, A3);
}

/* 800845D4: go to the picked room at once: the player to the origin,
 * the stage's start script and place, the screen off and the GPU reset,
 * 180 frames' wait, then the room's load */
void n_debug_RoomWarp(void) {
    FRAME(0x20);
    const u32 fp0 = R[30];
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x18, fp0);
    R[30] = sp;
    MEM_W32(DR_PLAYER + 0x20, 0);
    MEM_W32(DR_PLAYER + 0x1C, 0);
    MEM_W32(DR_PLAYER + 0x18, 0);
    if (MEM_R32(DR_STAGE) == 6) dr_place();
    if (MEM_R32(DR_STAGE) == 5) MEM_W32(DR_SCRIPT, 2);
    if (MEM_R32(DR_STAGE) == 1 && MEM_R32(DR_ROOM) < 5) {
        const u32 room = MEM_R32(DR_ROOM);
        LOOP_POLL(0x800846C0u);
        MEM_W32(DR_SCRIPT, dr_scripts[room]);
    }
    V0 = 1;
    MEM_W32(DR_GO, 1);
    gcall_ss(0x80084740u, 0x800352DCu, 0, R[5], R[6], R[7]);
    gcall_ss(0x8008474Cu, 0x80034FF8u, 1, R[5], R[6], R[7]);
    gcall_ss(0x80084758u, 0x80035374u, 0, R[5], R[6], R[7]);
    gcall_ss(0x80084760u, 0x800809B4u, R[4], R[5], R[6], R[7]);
    MEM_W16(0x80062E7Cu, 0xFFFF);
    V0 = 0xFFFFFFFFu;
    MEM_W16(0x80062E78u, 0xFFFF);
    MEM_W8(0x80062DE5u, 0);
    gcall_ss(0x80084788u, 0x8009453Cu, R[4], R[5], R[6], R[7]);
    gcall_ss(0x80084790u, 0x8008DAD0u, R[4], R[5], R[6], R[7]);
    MEM_W32(sp + 0x10, 0);
    for (;;) {
        V0 = MEM_R32(sp + 0x10);
        R[3] = (s32)V0 < 0xB4;
        if (!R[3]) break;
        gcall_ss(0x800847BCu, 0x800255F8u, 0, R[5], R[6], R[7]);
        V0 = MEM_R32(sp + 0x10);
        R[3] = V0 + 1;
        MEM_W32(sp + 0x10, R[3]);
        LOOP_POLL(0x800847CCu);
    }
    gcall_ss(0x800847E4u, 0x8007428Cu, 0x800C3E50u, R[5], R[6], R[7]);
    gcall_ss(0x800847ECu, 0x8009250Cu, R[4], R[5], R[6], R[7]);
    gcall_ss(0x800847F4u, 0x80092248u, R[4], R[5], R[6], R[7]);
    R[30] = fp0;
}

/* 8009087C: load DOORANM.BIN from the development PC's CD folder
 * (0x800115C0: name, mode string, to 0x800A42F4, with the room's number
 * 0x800B3D2E doubled and 1) and set it up at 0x800C3E50 (0x800927D8) */
void n_debug_LoadDoorAnims(void) {
    FRAME(0x20);
    const u32 s0 = R[16];
    V0 = LUI_OF(0x800B3D2Eu);
    MEM_W32(sp + 0x18, s0);
    R[16] = 0x800C3E50u;
    const u32 n = (u32)(s32)(s16)MEM_R16(0x800B3D2Eu);
    MEM_W32(sp + 0x1C, R[31]);
    MEM_W32(sp + 0x10, 0x800C3E50u);
    gcall_ss(0x800908C0u, 0x800115C0u, 0x8006C934u, 0x8005857Cu, 0x800A42F4u, (n << 1) | 1);
    gcall_ss(0x800908CCu, 0x800927D8u, 0x800C3E50u, 0xFFFFFFFFu, R[6], R[7]);
    R[16] = s0;
}

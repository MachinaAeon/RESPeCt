/* Small functions from several stage overlays (20, 26, 30, 31) that the
 * eq scenarios don't reach, each checked on its own against the
 * translation on a save with its stage loaded (function tests).
 *
 * Decompiled from the game's code; RAM-identical to the originals. */
#include "enemprog.h"
#include "libgs.h"
#include "poll.h"

#define SEQ_PLAY  0x8001209Cu
#define SEQ_STOP  0x8001215Cu
#define MUSIC_ON  0x80062E78u   /* s16: the stage music is to be (re)started */
#define CLEAR_IMAGE_Q 0x800354F8u

/* the stage music check shared by stages 20 and 26: when the music flag
 * is set, or the sequence playing (0x8008FB40 on 0x800B3D4C / 0x800B3CB8)
 * isn't the stage's (0x80062E7C), set the flag to `flag` and play
 * sequence `seq` */
static void stage_music(u32 ra1, u32 ra2, u32 flag, u32 seq) {
    FRAME(0x20);
    const u32 s0 = R[16], s1 = R[17];
    MEM_W32(sp + 0x14, s1); R[17] = 0x80060000u;
    MEM_W32(sp + 0x18, R[31]);
    MEM_W32(sp + 0x10, s0);
    V0 = (u32)(s32)(s16)MEM_R16(MUSIC_ON);
    if (V0 == 0) {
        R[16] = (u32)(s32)(s16)MEM_R16(0x80062E7Cu);
        V0 = gcall_ra(ra1, 0x8008FB40u, MEM_R32(0x800B3D4Cu), MEM_R32(0x800B3CB8u), A2, A3);
        if (R[16] == V0) goto out;
    }
    V0 = flag;
    MEM_W16(MUSIC_ON, V0);
    V0 = gcall_ra(ra2, SEQ_PLAY, seq, R[5], R[6], R[7]);
out:
    R[16] = s0; R[17] = s1;
}

void n_s26_800F350C(void) { stage_music(0x800F3548u, 0x800F355Cu, 0, 0); }
void n_s20_800F2D60(void) { stage_music(0x800F2D9Cu, 0x800F2DB4u, 1, 1); }

/* 800F2D40 (stage 20): the music check, answering 0 */
void n_s20_800F2D40(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    gcall_ra(0x800F2D50u, 0x800F2D60u, A0, A1, A2, A3);
    V0 = 0;
}

/* 800F4DCC (stage 26): start an effect in a free slot (0x80092E3C) of
 * the 68-byte table at 0x800C09D8 at (0x73, 0, -0x170), rate 8, run by
 * 0x800F4E3C */
void n_s26_800F4DCC(void) {
    FRAME(0x18);
    MEM_W32(sp + 0x10, R[31]);
    V0 = gcall_ra(0x800F4DDCu, 0x80092E3Cu, A0, A1, A2, A3);
    R[4] = (u32)(s32)(s16)V0;
    R[3] = R[4] << 4;
    V0 = 0xFFFFFFFFu;
    if (R[4] == V0) return;
    R[3] = 0x800C09D8u + R[4] * 68;
    MEM_W16(R[3] + 0x10, 0x73);
    MEM_W16(R[3] + 0x18, 0xFFFFFE90u);
    MEM_W16(R[3] + 0x22, 8);
    MEM_W16(R[3] + 0x12, 0);
    V0 = 0x800F4E3Cu;
    MEM_W32(R[3] + 0x3C, V0);
}

/* 800F43CC (stage 31): a script step: unless +4 is set, a sound
 * (0x80092D44: 0x200, 0x1E0, 2) and the script pointer (+0) moves on a
 * word; 1 if it was set */
void n_s31_800F43CC(void) {
    FRAME(0x18);
    const u32 s0 = R[16], p = A0;
    MEM_W32(sp + 0x14, R[31]);
    MEM_W32(sp + 0x10, s0);
    R[16] = p;
    if ((s16)MEM_R16(p + 4) != 0) {
        V0 = 1;
    } else {
        gcall_ra(0x800F4400u, 0x80092D44u, 0x200, 0x1E0, 2, A3);
        MEM_W32(p, MEM_R32(p) + 4);
        V0 = 0;
    }
    R[16] = s0;
}

/* 800F3B18 (stage 30): once (0x800F4CC0): mark the player's object
 * (0x800AB510 +0x29), a sound (0x800805F4: 6, 5, 0x7F, 0x7F), a screen
 * fade (0x800731BC: 0xFF, 0xFF, 0x16, 9) and restart the music on
 * sequence 1 */
void n_s30_800F3B18(void) {
    FRAME(0x18);
    const u32 s0 = R[16];
    MEM_W32(sp + 0x10, s0);
    R[16] = 0x800F0000u;
    V0 = MEM_R32(0x800F4CC0u);
    MEM_W32(sp + 0x14, R[31]);
    if (V0 == 0) {
        MEM_W8(MEM_R32(0x800AB510u) + 0x29, 1);
        gcall_ra(0x800F3B58u, 0x800805F4u, 6, 5, 0x7F, 0x7F);
        gcall_ra(0x800F3B6Cu, 0x800731BCu, 0xFF, 0xFF, 0x16, 9);
        gcall_ra(0x800F3B74u, SEQ_STOP, 0, R[5], R[6], R[7]);
        MEM_W16(MUSIC_ON, 1);
        gcall_ra(0x800F3B88u, SEQ_PLAY, 1, R[5], R[6], R[7]);
        R[3] = 0x800F0000u;
        MEM_W32(0x800F4B38u, 0);
        V0 = MEM_R32(0x800F4CC0u) + 1;
        MEM_W32(0x800F4CC0u, V0);
    }
    R[16] = s0;
}

/* 800F454C (stage 28): clear three VRAM strips (libgpu_ClearImageQ to
 * black): 16x1 at (0x170, 0x1E0), (0x190, 0x1E0) and (0x150, 0x1E1) */
void n_s28_800F454C(void) {
    FRAME(0x28);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18];
    MEM_W32(sp + 0x20, s2); R[18] = 0x1E0;
    MEM_W32(sp + 0x1C, s1); R[17] = 0x10;
    MEM_W32(sp + 0x18, s0); R[16] = 1;
    MEM_W32(sp + 0x24, R[31]);
    MEM_W16(sp + 0x10, 0x170);
    MEM_W16(sp + 0x12, R[18]);
    MEM_W16(sp + 0x14, R[17]);
    MEM_W16(sp + 0x16, R[16]);
    gcall_ra(0x800F4594u, CLEAR_IMAGE_Q, sp + 0x10, 0, 0, 0);
    MEM_W16(sp + 0x10, 0x190);
    MEM_W16(sp + 0x12, R[18]);
    MEM_W16(sp + 0x14, R[17]);
    MEM_W16(sp + 0x16, R[16]);
    gcall_ra(0x800F45BCu, CLEAR_IMAGE_Q, sp + 0x10, 0, 0, 0);
    MEM_W16(sp + 0x10, 0x150);
    MEM_W16(sp + 0x12, 0x1E1);
    MEM_W16(sp + 0x14, R[17]);
    MEM_W16(sp + 0x16, R[16]);
    V0 = gcall_ra(0x800F45E8u, CLEAR_IMAGE_Q, sp + 0x10, 0, 0, 0);
    R[16] = s0; R[17] = s1; R[18] = s2;
}

/* 800F49E4 (stage 15): a script step that sounds an alarm (0x800805F4:
 * 6, 1, 0x7F, 0x7F) three times, 90 frames apart, by its phase (+4):
 * 0 starts, 1 counts (+0xA frames, +0xC rings), 2 moves the script on
 * (+0, answering 0); 1 otherwise */
void n_s15_800F49E4(void) {
    FRAME(0x18);
    const u32 s0 = R[16], p = A0;
    MEM_W32(sp + 0x10, s0); R[16] = p;
    MEM_W32(sp + 0x14, R[31]);
    const s32 st = (s16)MEM_R16(p + 4);
    V0 = 1;
    if (st == 0) {
        MEM_W16(p + 0xC, 0);
        MEM_W16(p + 0xA, 0);
        gcall_ra(0x800F4A48u, 0x800805F4u, 6, 1, 0x7F, 0x7F);
        goto next;
    }
    if (st == 1) {
        V0 = MEM_R16(p + 0xA) + 1;
        MEM_W16(p + 0xA, V0);
        V0 = 1;
        if ((s16)MEM_R16(p + 0xA) < 90) goto out;
        MEM_W16(p + 0xC, MEM_R16(p + 0xC) + 1);
        if ((s16)MEM_R16(p + 0xC) < 3) {
            MEM_W16(p + 0xA, 0);
            gcall_ra(0x800F4AACu, 0x800805F4u, 6, 1, 0x7F, 0x7F);
            V0 = 1;
            goto out;
        }
        goto next;
    }
    if (st == 2) {
        R[3] = MEM_R32(p) + 4;
        V0 = 0;
        MEM_W32(p, R[3]);
    }
    goto out;
next:
    MEM_W16(p + 4, MEM_R16(p + 4) + 1);
    V0 = 1;
out:
    R[16] = s0;
}

/* 800F34E0 (stage 23): whether the player's view wedge (two rays 100 out
 * from 0x800A85D8 at +0x155 and -0x155 off their facing) touches the
 * segment at A0 ((x0, z0) at +0, +4 and (x1, z1) at +8, +0xC): either ray
 * crossing it (0x8007C290), or the ends lying across the rays
 * (0x8007C04C) */
void n_s23_800F34E0(void) {
    FRAME(0x70);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], s3 = R[19], s4 = R[20], a = A0;
    MEM_W32(sp + 0x60, s2); R[18] = a;
    MEM_W32(sp + 0x5C, s1); R[17] = sp + 0x50;
    MEM_W32(sp + 0x68, s4); R[20] = sp + 0x20;
    MEM_W32(sp + 0x58, s0); R[16] = 0x800A85C0u;
    MEM_W32(sp + 0x6C, R[31]);
    MEM_W32(sp + 0x64, s3);
    MEM_W16(sp + 0x54, 0);
    MEM_W16(sp + 0x50, 0);
    MEM_W16(sp + 0x52, MEM_R16(0x800A8606u) + 0x155);
    gcall_ra(0x800F3534u, 0x8006F7A8u, sp + 0x50, sp + 0x20, 0xFFFFFF9Cu, A3);
    {
        const u32 x = MEM_R32(sp + 0x20), z = MEM_R32(sp + 0x28);
        MEM_W32(sp + 0x20, MEM_R32(0x800A85D8u) + x * 100);
        R[7] = MEM_R16(sp + 0x52) + 0xFFFFFD56u;
        MEM_W32(sp + 0x28, MEM_R32(0x800A85E0u) + z * 100);
        MEM_W16(sp + 0x52, R[7]);
    }
    gcall_ra(0x800F3598u, 0x8006F7A8u, sp + 0x50, sp + 0x10, 0xFFFFFF9Cu, R[7]);
    R[19] = 0x800A85D8u;
    R[17] = sp + 0x40;
    {
        const u32 x = MEM_R32(sp + 0x10), z = MEM_R32(sp + 0x18);
        MEM_W32(sp + 0x10, MEM_R32(0x800A85D8u) + x * 100);
        MEM_W32(sp + 0x18, MEM_R32(0x800A85E0u) + z * 100);
    }
    const u32 x0 = (u32)(s32)(s16)MEM_R16(a), z0 = (u32)(s32)(s16)MEM_R16(a + 4);
    const u32 x1 = (u32)(s32)(s16)MEM_R16(a + 8), z1 = (u32)(s32)(s16)MEM_R16(a + 0xC);
    MEM_W32(sp + 0x34, 0);
    MEM_W32(sp + 0x30, x0);
    MEM_W32(sp + 0x38, z0);
    R[16] = sp + 0x30;
    MEM_W32(sp + 0x44, 0);
    MEM_W32(sp + 0x40, x1);
    MEM_W32(sp + 0x48, z1);
    V0 = gcall_ra(0x800F3628u, 0x8007C290u, R[19], R[20], R[16], R[17]);
    if (V0 != 0) { V0 = 1; goto out; }
    V0 = gcall_ra(0x800F3644u, 0x8007C290u, R[19], sp + 0x10, R[16], R[17]);
    if (V0 != 0) { V0 = 1; goto out; }
    V0 = gcall_ra(0x800F3660u, 0x8007C04Cu, R[19], R[20], (u32)(s32)(s16)MEM_R16(a), (u32)(s32)(s16)MEM_R16(a + 4));
    if ((s32)V0 < 0) {
        V0 = gcall_ra(0x800F367Cu, 0x8007C04Cu, R[19], sp + 0x10, (u32)(s32)(s16)MEM_R16(a), (u32)(s32)(s16)MEM_R16(a + 4));
        if ((s32)V0 > 0) { V0 = 1; goto out; }
    }
    R[16] = 0x800A85D8u;
    V0 = gcall_ra(0x800F36A0u, 0x8007C04Cu, R[16], sp + 0x20, (u32)(s32)(s16)MEM_R16(a + 8), (u32)(s32)(s16)MEM_R16(a + 0xC));
    if ((s32)V0 >= 0) { V0 = 0; goto out; }
    V0 = gcall_ra(0x800F36B8u, 0x8007C04Cu, R[16], sp + 0x10, (u32)(s32)(s16)MEM_R16(a + 8), (u32)(s32)(s16)MEM_R16(a + 0xC));
    R[3] = V0;
    V0 = (s32)R[3] > 0 ? 1 : 0;
out:
    R[16] = s0; R[17] = s1; R[18] = s2; R[19] = s3; R[20] = s4;
}

/* 800F4228 (stage 15): the script step for the three enemies that drop
 * in (the enemy array at 0x800AB510, 0x8C4 bytes each), by its phase
 * (+4, table at 0x800F2C54): 0 wakes them, sets up the sound and the
 * screen and starts two of the room's sound emitters (0x80099068) by the
 * player's facing; 1 waits for voice 16 to end and drops its volume;
 * 2 restarts the music; 3 waits until they're all past frame 0x402 of
 * their clip; 4 starts each one's landing (clip 0x11) at frame 0x40F,
 * moving on once all three have (the bits at 0x800F51F8); 5 drops them
 * 0x4B a frame while their clip is past frame 0x1F40; 6 moves the script
 * on (+0, answering 0) */
#define S15_DONE 0x800F51F8u
void n_s15_800F4228(void) {
    FRAME(0x80);
    const u32 s0 = R[16], s1 = R[17], s2 = R[18], p = A0;
    MEM_W32(sp + 0x78, s2); R[18] = p;
    MEM_W32(sp + 0x7C, R[31]);
    MEM_W32(sp + 0x74, s1);
    MEM_W32(sp + 0x70, s0);
    const u32 st = (u32)(s32)(s16)MEM_R16(p + 4);
    const u32 E = MEM_R32(0x800AB510u);
    R[6] = E;
    V0 = 1;
    if (st >= 7) goto out;
    LOOP_POLL(0x800F426Cu);
    switch (st) {
    case 0:
        MEM_W32(S15_DONE, 0);
        MEM_W32(E + 0x8B4, 1);
        MEM_W32(E + 0x1178, 1);
        MEM_W32(E + 0x1A3C, 1);
        gcall_ra(0x800F4298u, 0x8008D390u, 0, 2, E, A3);
        gcall_ra(0x800F42A8u, 0x800206B4u, 0x10, 0x7F, 0x7F, R[7]);
        MEM_W16(sp + 0x18, 0x3E0);
        MEM_W16(sp + 0x1A, 0x80);
        MEM_W16(sp + 0x1C, 0x1F);
        MEM_W16(sp + 0x1E, 0x7F);
        gcall_ra(0x800F42D8u, 0x800356E0u, sp + 0x18, 0x3A0, 0x80, R[7]);
        gcall_ra(0x800F42E0u, 0x80035374u, 0, R[5], R[6], R[7]);
        for (u32 i = 0; i < 0x20; i += 4) MEM_W32(sp + 0x24 + i, MEM_R32(0x80065B90u + i));
        R[8] = MEM_R32(0x80065BA8u); R[9] = MEM_R32(0x80065BACu); R[10] = MEM_R32(0x80065BA0u);
        R[11] = 0x80065B90u;
        MEM_W32(sp + 0x38, 0xFFFFF63Cu);
        MEM_W32(sp + 0x3C, 0xFFFFF8F8u);
        R[3] = 0xFFFFF8F8u;
        if (MEM_R16(0x800A8606u) + 0xFFFFFC00u < 0x801) {
            MEM_W32(sp + 0x40, 0x1388);
            MEM_W32(sp + 0x10, 8);
            gcall_ra(0x800F43BCu, 0x80099068u, sp + 0x20, 0, 1, 0);
        } else {
            R[17] = sp + 0x20;
            R[16] = 8;
            MEM_W32(sp + 0x40, 0xFFFFEFFCu);
            MEM_W32(sp + 0x10, R[16]);
            gcall_ra(0x800F4398u, 0x80099068u, R[17], 0, 0xFFFFFFFFu, 0);
            MEM_W32(sp + 0x40, 0xFFFFDE68u);
            MEM_W32(sp + 0x10, R[16]);
            gcall_ra(0x800F43BCu, 0x80099068u, R[17], 0, 0xFFFFFFFFu, 0);
        }
        goto inc;
    case 1:
        V0 = gcall_ra(0x800F43D0u, 0x80019268u, 0x10000, A1, R[6], A3);
        if (V0 != 3) { V0 = 1; goto out; }
        gcall_ra(0x800F43E4u, 0x8001F6A4u, 0x10, R[5], R[6], R[7]);
        gcall_ra(0x800F43F4u, 0x800206B4u, 0x10, 0x64, 0x64, R[7]);
        goto inc;
    case 2:
        gcall_ra(0x800F4408u, SEQ_STOP, 0, A1, R[6], A3);
        MEM_W16(MUSIC_ON, 1);
        gcall_ra(0x800F441Cu, SEQ_PLAY, 1, R[5], R[6], R[7]);
        goto inc;
    case 3:
        for (u32 o = 0; o <= 0x1188; o += 0x8C4)
            if (!(MEM_R16(MEM_R32(E + 0x1D8 + o) + 0x16) < 0x403)) MEM_W32(E + 0x8B4 + o, 0);
        V0 = 1;
        if (MEM_R32(E + 0x8B4) != 0 || MEM_R32(E + 0x1178) != 0 || MEM_R32(E + 0x1A3C) != 0) goto out;
        goto inc;
    case 4:
        for (u32 k = 0; k < 3; k++) {
            const u32 o = k * 0x8C4, bit = 1u << k;
            if (MEM_R16(MEM_R32(E + 0x1D8 + o) + 0x16) == 0x40F && !(MEM_R32(S15_DONE) & bit)) {
                MEM_W32(S15_DONE, MEM_R32(S15_DONE) | bit);
                MEM_W16(E + 0x860 + o, 0x11);
                MEM_W16(E + 0x85C + o, 1);
                MEM_W32(E + 0x8B0 + o, 0x100);
                MEM_W32(E + 0x320 + o, MEM_R32(E + 0x320 + o) & 0xFFFF7FF3u);
            }
        }
        if (MEM_R32(S15_DONE) == 7) {
            V0 = MEM_R16(p + 4);
            MEM_W32(S15_DONE, 0);
            MEM_W16(p + 4, V0 + 1);
        }
        /* fall through */
    case 5:
        for (u32 k = 0; k < 3; k++) {
            const u32 o = k * 0x8C4;
            if (!(MEM_R16(MEM_R32(E + 0x1D8 + o) + 0x14) < 0x1F41)) {
                MEM_W32(E + 0x198 + o, MEM_R32(E + 0x198 + o) + 0x4B);
            } else if ((s16)MEM_R16(p + 4) == 5) {
                MEM_W32(S15_DONE, MEM_R32(S15_DONE) | (1u << k));
            }
        }
        V0 = 1;
        if (MEM_R32(S15_DONE) != 7) goto out;
        V0 = MEM_R16(p + 4);
        MEM_W32(S15_DONE, 0);
        goto inc;
    case 6:
        V0 = 0;
        MEM_W32(S15_DONE, 0xFFFFFFFFu);
        MEM_W32(p, MEM_R32(p) + 4);
        goto out;
    }
inc:
    MEM_W16(p + 4, MEM_R16(p + 4) + 1);
    V0 = 1;
out:
    R[16] = s0; R[17] = s1; R[18] = s2;
}

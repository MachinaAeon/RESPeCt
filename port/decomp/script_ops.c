/* The room script's ops (TEST overlay): the event scripts that run the
 * game's scenes (messages, sounds, flags, characters, the camera).
 *
 * Up to 10 script threads run at 0x800BB7E0 (0x58 bytes each):
 *   +0x00 u32 pc (the script: s16 codes, an op and its operands)
 *   +0x04 s16 step (an op's progress; 0 when an op starts)
 *   +0x08 u16 flags (bit 0: running)
 *   +0x0A.. s16 work for the op (counters, steps per frame)
 *   +0x1C the op's object (an address, or not negative for none)
 *   +0x54 skippable (the scene can be skipped with the confirm button)
 * Every frame each running thread runs ops from the table at 0x800A2B8C,
 * by the code at pc, until one returns 1 (wait, run it again next frame):
 * 0 moves on to the next thread, 2 runs the next op at once (the op moves
 * pc past itself when it's done). 0x800BBB58 counts the running threads.
 *
 * "Actors" are the enemy records (0x8C4 bytes at 0x800AB510) the scripts
 * move, found by their s16 id at +0x850.
 *
 * Decompiled from the game's code; RAM-identical to the originals (checked
 * with tools/eq). */
#include "game_vars.h"
#include "poll.h"
#include "libgs.h"
#include "modio.h"
#include "rt.h"
void n_op_ScreenRect(void);

void n_op_CutsceneStart(void);
void n_op_ThreadEnd(void);
void n_op_Message(void);
void n_op_Sound(void);
void n_op_SoundNext(void);
void n_op_Wait(void);
void n_op_FlagOp(void);
void n_script_BlockLength(void);
void n_script_FindActor(void);
void n_op_Nop(void);
void n_op_ActorHold(void);
void n_op_ActorRelease(void);
void n_op_ActorAnim(void);
void n_op_StartThread(void);
void n_op_ActorSetPos(void);
void n_op_ActorSetRot(void);
void n_op_ActorShow(void);
void n_op_ActorMove(void);
void n_op_ActorTurnTo(void);
void n_op_ActorMoveTurn(void);
void n_camera_AimAt(void);
void n_op_CameraDetach(void);
void n_op_CameraRestore(void);
void n_op_CameraPan(void);
void n_op_LoadImage(void);
void n_op_SceneStart(void);
void n_op_SceneEnd(void);
void n_op_LoadFontPage(void);
void n_op_DimStart(void);
void n_op_ActorRemove(void);
void n_op_SkipOn(void);
void n_op_SkipOff(void);
void n_op_Sparks(void);
void n_op_StreamPlay(void);
void n_op_IfFlag(void);
void n_op_SceneSeq(void);
void n_op_CameraPlace(void);
void n_op_CameraMoveAim(void);
void n_op_CameraMoveTurn(void);
void n_op_CameraWalk(void);
void n_op_DimHold(void);
void n_op_SoundFade(void);
void n_door_FindKey(void);
void n_op_DoorState(void);
void n_op_ActorWalk(void);
void n_op_PlayerRestore(void);
void n_op_DoorEnter1(void);
void n_op_DoorEnter2(void);
void n_op_Else(void);
void n_op_EndIf(void);
void n_op_VramCopy(void);
void n_op_EnemyAim(void);
void n_op_CameraSet(void);
void n_op_CameraPlayer(void);
void n_op_PlayerRestore2(void);
void n_op_ViewSet(void);
void n_op_ActorSparks(void);
void n_op_ActorDebris(void);
void n_op_ActorFlags(void);
void n_op_ActorVanish(void);
void n_script_FindActor(void);
void n_fx_Hit(void);
void n_op_ActorFaceCamera(void);
void n_op_CameraWalkStep(void);
void n_op_ActorGlow(void);
void n_camera_AimAt(void);
void n_snd_Cue(void);
void n_flag_Set(void);
void n_libgpu_MoveImage(void);
void n_libgpu_DrawSync(void);
void n_enemy_UpdateDistance(void);
void n_qs_Target(void);

#define PC(th)          GV(u32, (th))
#define STEP(th)        GV(s16, (th) + 4)
#define STEP_U(th)      GV(u16, (th) + 4)
#define W(th, o)        GV(s16, (th) + (o))   /* op work */
#define W_U(th, o)      GV(u16, (th) + (o))
#define ARG(pc, i)      GV(s16, (pc) + (u32)(i) * 2)
#define ARG_U(pc, i)    GV(u16, (pc) + (u32)(i) * 2)
/* a 32-bit operand from two s16 halves (the low one sign-extended, as the
 * original ORs them) */
#define ARG32(pc, i)    ((u32)(s32)ARG(pc, i) | ((u32)ARG(pc, (i) + 1) << 16))

#define THREADS         0x800BB7E0u   /* 10 x 0x58 */
#define g_threads       GV(s32, 0x800BBB58)
#define g_menuInputOff  GV(u32, 0x800BBB60)
#define g_cameraMode    GV(u32, 0x800BBB70)   /* 1 script camera, 2 scene */
#define SCRIPT_TEXTS    GV(u32, 0x800BBB7C)   /* s16 count, then offsets */
#define g_hudFlags      GV(u16, 0x800C09D4)
#define g_msgState      GV(s32, 0x800BA9F4)
#define g_activeCamera  GV(u32, 0x800B3F04)
#define CAM_SCRIPT      0x800BB520u           /* the script camera (object) */
#define CAM_TARGET      0x800BB4D0u           /* its parent (at the player) */
#define CAM_AIM         0x800BB4C8u           /* s16 pitch, s16 yaw to a point */
#define SCENE_MODELS    0x800A89C0u           /* 0x318 bytes each */
#define g_imageBuf      GV(u32, 0x800B3D54)
#define OPLEN           0x800A2FC8u           /* u8 per op: its length in s16 */

#define IDENTITY_MATRIX_ADDR 0x80065B90u   /* GsIDMATRIX */
#define D_800A8610      GV(u32, 0x800A8610)   /* 3D scene on */
#define ENEMIES_A       GV(u32, 0x800AB510)
#define ENEMY_N         GV(s32, 0x800AF530)

#define F_MSG_SHOW      0x8007D6E0u
#define F_SND_CUE       0x800805F4u   /* (slot, sound, left, right) -> voice */
#define F_SND_CUE_NOTE  0x80080670u
#define F_STREAM_STOP   0x8001F6A4u
#define F_OP_SOUND      0x800863C8u
#define F_BLOCK_LEN     0x80088350u
#define F_FIND_ACTOR    0x800892D8u
#define F_SET_ANIM_BLEND 0x80080334u  /* (enemy, anim, blend) */
#define F_START_THREAD  0x8008D390u
#define F_RATAN2        0x8002BB48u
#define F_ISQRT         0x8002A3D8u
#define F_CAMERA_AIM    0x80089E6Cu
#define F_FILE_LOAD     0x800115C0u
#define F_TEXTURE_UPLOAD 0x8006F370u
#define F_SCENE_START   0x800925C4u
#define F_SCENE_END     0x80092D98u
#define F_GS_SET_PROJECTION 0x8002D818u
#define F_FONT_LOAD     0x8007CC74u
#define F_SPARKS_A      0x800A0158u   /* (x, y, z) */
#define F_SPARKS_B      0x800A0268u
#define F_PAD_VIBRATE   0x800135A8u   /* (port, motor, frames, level): pad_Vibrate */
#define F_FLAG_TEST_    0x8008F64Cu   /* flag_Test (flags, bit) */
#define F_SEQ_REWIND    0x800925C4u   /* (sequence player) */
#define F_SEQ_RESTART   0x80092654u   /* (sequence player): rewind, one step back */
#define F_CAMERA_MOVE_TURN 0x8008A6A4u

/* 800861C8 (thread): the scene starts: the player can't act, no menu. */
void n_op_CutsceneStart(void) {
    u32 th = A0;
    D_80062DEC = 0;
    g_menuInputOff = 1;
    GV(s32, 0x800BBB68) = -1;
    GV(u32, 0x800A2B68) = 0;
    PC(th) += 2;
    V0 = 0;
}

/* 80086204 (thread): end this thread; the last one gives the player back
 * control. */
void n_op_ThreadEnd(void) {
    u32 th = A0;
    if (STEP(th) != 0) { V0 = 1; return; }
    GV(u32, th + 0x54) = 0;
    GV(u16, th + 8) = (u16)(GV(u16, th + 8) & 0xFFFE);
    g_threads = g_threads - 1;
    if (g_threads == 0) {
        g_hudFlags = 2;
        D_80062DEC = 1;
        g_menuInputOff = 0;
        GV(u32, 0x800A8954) = 0;
    }
    V0 = 0;
}

/* A text of the room's text table. */
static u32 script_text(s16 idx) {
    u32 tab = SCRIPT_TEXTS;
    return tab + (u32)((s32)GV(s16, tab + (u32)(s32)idx * 4 + 4) / 2 * 2);
}

/* 800862EC (thread): show text pc[2] in a message box of kind pc[1] and
 * wait until it's closed. */
void n_op_Message(void) {
    FRAME(0x18);
    u32 th = A0;
    s16 step = STEP(th);
    if (step == 0) {
        u32 pc = PC(th);
        if (GV(s16, SCRIPT_TEXTS) < ARG(pc, 2)) { PC(th) = pc + 6; V0 = 0; return; }
        GCALL2(F_MSG_SHOW, script_text(ARG(pc, 2)), (s32)ARG(pc, 1));
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        V0 = 1;
        return;
    }
    if (step == 1 && g_msgState == 0) { PC(th) += 6; V0 = 0; return; }
    V0 = 1;
}

/* 800863C8 (thread): a sound: pc[1] how, pc[2] the sound. 0 a sound of
 * bank 0, 2 of bank 6 (its voice kept in 0x800BB420[sound]), 4 stop
 * stream pc[2], 5 a note of bank 6, 6 of bank 2 if loaded; with bit 15,
 * the voice of the actor of kind 1 numbered pc[1] & 0x7FFF. */
void n_op_Sound(void) {
    FRAME(0x20);
    u32 th = A0;
    s16 how = ARG(PC(th), 1);
    if (how & 0x8000) {
        s32 n = ENEMY_N;
        u32 e = ENEMIES_A;
        if (n > 0) {
            for (s32 i = 0;; i++, e += 0x8C4) {
                if (GV(u8, e + 0x2A) == 1 && GV(u8, e + 0x315) < 0x32) {
                    u32 pc = PC(th);
                    if (GV(u8, e + 0x315) == (u32)(ARG_U(pc, 1) & 0x7FFF)) {
                        LOOP_POLL(0x80086578);
                        int port_bank(u32 e);                 /* src/banks.c */
                        GCALL4(F_SND_CUE, port_bank(e) * 2 + 3, (s32)ARG(pc, 2), 0x7F, 0x7F);
                        break;
                    }
                }
                if (!(i + 1 < n)) break;
                LOOP_POLL(0x8008658C);
            }
        }
    } else if ((u32)(s32)how < 7) {
        LOOP_POLL(0x80086414);
        switch (how) {
        case 0:
            GCALL4(F_SND_CUE, 0, (s32)ARG(PC(th), 2), 0x7F, 0x7F);
            break;
        case 2: {
            u32 v = GCALL4(F_SND_CUE, 6, (s32)ARG(PC(th), 2), 0x7F, 0x7F);
            GV(s32, 0x800BB420u + (u32)(s32)ARG(PC(th), 2) * 4) = (s16)v;
            break;
        }
        case 4:
            GS(s32, sp + 0x10) = ARG(PC(th), 2);
            GCALL4(F_SND_CUE_NOTE, 6, 0, 0, 0);
            GCALL1(F_STREAM_STOP, (s32)ARG(PC(th), 2));
            break;
        case 5:
            GS(s32, sp + 0x10) = 0x10;
            GCALL4(F_SND_CUE_NOTE, 6, (s32)ARG(PC(th), 2), 0x7F, 0x7F);
            break;
        case 6:
            if (GV(s16, 0x800637E0) >= 0)
                GCALL4(F_SND_CUE, 2, (s32)ARG(PC(th), 2), 0x7F, 0x7F);
            break;
        }
    }
    PC(th) += 6;
    V0 = 0;
}

/* 800865B8 (thread): the same, going straight on to the next op. */
void n_op_SoundNext(void) {
    FRAME(0x18);
    GCALL1(F_OP_SOUND, A0);
    V0 = 2;
}

/* 80086BC0 (thread): wait pc[1] frames (counted in the step). */
void n_op_Wait(void) {
    u32 th = A0;
    u32 pc = PC(th);
    if (STEP(th) != ARG(pc, 1)) {
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        V0 = 1;
        return;
    }
    PC(th) = pc + 4;
    V0 = 0;
}

/* 80087938 (thread): flag pc[2] of flag array pc[1] (0x800A2B6C): pc[3]
 * 0 set, 1 clear, 2 toggle. Bits count from the top of each word. */
void n_op_FlagOp(void) {
    u32 th = A0;
    u32 pc = PC(th);
    u16 bit = ARG_U(pc, 2);
    u32 w = GV(u32, 0x800A2B6Cu + (u32)(s32)ARG(pc, 1) * 4) + (u32)(((s32)(s16)bit >> 5) * 4);
    u32 m = 1u << (~bit & 0x1F);
    switch (ARG(pc, 3)) {
    case 0: GV(u32, w) |= m; break;
    case 1: GV(u32, w) &= ~m; break;
    case 2: GV(u32, w) ^= m; break;
    }
    PC(th) = pc + 8;
    V0 = 0;
}

/* 80088510 (thread): if flag pc[2] of flag array pc[1] (0x800A2B6C) is
 * set, go on (the block that follows runs); if not, skip to after the
 * else / end. */
void n_op_IfFlag(void) {
    FRAME(0x18);
    u32 th = A0;
    u32 pc = PC(th);
    if (GCALL2(F_FLAG_TEST_, GV(u32, 0x800A2B6Cu + (u32)(s32)ARG(pc, 1) * 4), (u32)(s32)ARG(pc, 2))) {
        PC(th) += 6;
    } else {
        u32 n = GCALL2(F_BLOCK_LEN, PC(th), 0x18);
        PC(th) += n * 2;
    }
    V0 = 0;
}

/* 80088350 (pc, end): length (in s16) of the ops from pc up to and
 * including the first op end. For end 0x18 / 0x19 (else / end of an if)
 * the op at pc is skipped first and nested ifs (0x17) are skipped whole. */
void n_script_BlockLength(void) {
    FRAME(0x28);
    u32 p = A0;
    s32 end = (s32)A1;
    u32 n = 0;
    if (end == 0x18 || end == 0x19) {
        u32 pcl = end == 0x18 ? 0x80088408 : 0x80088488;
        n = GV(u8, OPLEN + (u32)(s32)GV(s16, p));
        p += n * 2;
        if (GV(s16, p) != end) {
            for (;;) {
                s16 op = GV(s16, p);
                u32 add;
                if (op == 0x17) add = GCALL2(F_BLOCK_LEN, p, 0x19);
                else add = GV(u8, OPLEN + (u32)(s32)op);
                n += add;
                p += add * 2;
                if (GV(s16, p) == end) break;
                LOOP_POLL(pcl);
            }
        }
    } else if (GV(s16, p) != end) {
        for (;;) {
            u32 add = GV(u8, OPLEN + (u32)(s32)GV(s16, p));
            n += add;
            p += add * 2;
            if (GV(s16, p) == end) break;
            LOOP_POLL(0x800884D4);
        }
    }
    V0 = n + GV(u8, OPLEN + (u32)end);
}

/* 800892D8 (id): the index of the actor with this id, or -1. */
void n_script_FindActor(void) {
    s32 id = (s32)A0;
    u32 e = ENEMIES_A;
    s32 n = ENEMY_N, i = 0;
    if (n > 0) {
        for (;;) {
            if (GV(s16, e + 0x850) == id) break;
            i++;
            e += 0x8C4;
            if (!(i < n)) break;
            LOOP_POLL(0x8008930C);
        }
    }
    V0 = i == ENEMY_N ? (u32)-1 : (u32)i;
}

/* 80089334 (thread): nothing. */
void n_op_Nop(void) {
    PC(A0) += 2;
    V0 = 0;
}

/* The actor of id pc[1] (address), or 0 if there's none. */
static u32 actor(u32 th) {
    u32 base = ENEMIES_A;
    s32 i = (s32)GCALL1(F_FIND_ACTOR, (s32)ARG(PC(th), 1));
    return i < 0 ? 0 : base + (u32)i * 0x8C4;
}

/* 8008934C (thread): hold actor pc[1]: its state (+0x316) saved in
 * +0x858 and set to 4. */
void n_op_ActorHold(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        u16 s = GV(u16, e + 0x316);
        GV(u16, e + 0x316) = 4;
        GV(u16, e + 0x858) = s;
    }
    PC(th) += 4;
    V0 = 2;
}

/* 800893D0 (thread): give actor pc[1] its state back. */
void n_op_ActorRelease(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) GV(u16, e + 0x316) = GV(u16, e + 0x858);
    PC(th) += 4;
    V0 = 2;
}

/* 80089450 (thread): actor pc[1] on, animation pc[2] blended over pc[4];
 * pc[3] 0 sets bit 2 of its flags (+0x320). */
void n_op_ActorAnim(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        GV(u8, e) = 1;
        u32 pc = PC(th);
        GCALL3(F_SET_ANIM_BLEND, e, (s32)ARG(pc, 2), (s32)ARG(pc, 4));
        if (ARG(PC(th), 3) == 0) GV(u32, e + 0x320) |= 4;
    }
    PC(th) += 0xA;
    V0 = 2;
}

/* 8008959C (thread): start script pc[1] in thread pc[2]. */
void n_op_StartThread(void) {
    FRAME(0x18);
    u32 th = A0, pc = PC(th);
    GCALL2(F_START_THREAD, (s32)ARG(pc, 1), (s32)ARG(pc, 2));
    PC(th) += 6;
    V0 = 2;
}

/* 80089608 (thread): actor pc[1]'s position (x, y, z: 32 bits each). */
void n_op_ActorSetPos(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        u32 pc = PC(th);
        GV(u32, e + 0x198) = ARG32(pc, 2);
        GV(u32, e + 0x19C) = ARG32(pc, 4);
        GV(u32, e + 0x1A0) = ARG32(pc, 6);
    }
    PC(th) += 0x10;
    V0 = 2;
}

/* 800896DC (thread): actor pc[1]'s rotation. */
void n_op_ActorSetRot(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        GV(u16, e + 0x1C4) = ARG_U(PC(th), 2);
        GV(u16, e + 0x1C6) = ARG_U(PC(th), 3);
        GV(u16, e + 0x1C8) = ARG_U(PC(th), 4);
    }
    PC(th) += 0xA;
    V0 = 2;
}

/* 80089784 (thread): show (pc[2] = 1) or hide actor pc[1]. */
void n_op_ActorShow(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        GV(u8, e + 0x29) = GV(u8, PC(th) + 4);
        GV(u16, GV(u32, e + 0x8BC) + 0xD4) = (u16)(ARG_U(PC(th), 2) ^ 1);
    }
    PC(th) += 6;
    V0 = 2;
}

/* Spread the rest of a move (thread +o, over +0xA frames) by a step. */
static s32 part(u32 th, u32 o) { return mips_div(W(th, o), W(th, 0xA)); }
static int count_down(u32 th) {
    u16 n = (u16)(W_U(th, 0xA) - 1);
    W_U(th, 0xA) = n;
    return (s16)n > 0;
}

/* 8008981C (thread): move actor pc[1] by (pc[2], pc[3], pc[4]) over
 * pc[5] frames. */
void n_op_ActorMove(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        s16 step = STEP(th);
        if (step == 0) {
            u32 pc = PC(th);
            W_U(th, 0xC) = ARG_U(pc, 2);
            W_U(th, 0xE) = ARG_U(pc, 3);
            W_U(th, 0x10) = ARG_U(pc, 4);
            STEP_U(th) = (u16)(STEP_U(th) + 1);
            W_U(th, 0xA) = ARG_U(pc, 5);
        }
        if (step == 0 || step == 1) {
            GV(s32, e + 0x198) += part(th, 0xC);
            GV(s32, e + 0x19C) += part(th, 0xE);
            GV(s32, e + 0x1A0) += part(th, 0x10);
            s32 dx = part(th, 0xC), dy = part(th, 0xE), dz = part(th, 0x10);
            int more = count_down(th);
            W_U(th, 0xC) = (u16)(W_U(th, 0xC) - dx);
            W_U(th, 0xE) = (u16)(W_U(th, 0xE) - dy);
            W_U(th, 0x10) = (u16)(W_U(th, 0x10) - dz);
            if (more) { V0 = 1; return; }
        }
    }
    PC(th) += 0xC;
    V0 = 2;
}

/* 800899D8 (thread): turn actor pc[1] to face direction (pc[2], pc[3])
 * over pc[4] frames, pc[5] 0 turning one way, else the other. */
void n_op_ActorTurnTo(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        s16 step = STEP(th);
        if (step == 0) {
            u32 pc = PC(th);
            u16 a = (u16)((GCALL2(F_RATAN2, (s32)ARG(pc, 2), (s32)ARG(pc, 3)) + 0x800) & 0xFFF);
            W_U(th, 0xC) = a;
            u16 d = (u16)(a - (GV(u16, e + 0x1C6) & 0xFFF));
            W_U(th, 0xC) = d;
            if (ARG(PC(th), 5) == 0) {
                if ((s16)d < 0) W_U(th, 0xC) = (u16)(d + 0x1000);
            } else {
                if ((s16)d > 0) W_U(th, 0xC) = (u16)(d - 0x1000);
            }
            STEP_U(th) = (u16)(STEP_U(th) + 1);
            W_U(th, 0xA) = ARG_U(PC(th), 4);
        }
        if (step == 0 || step == 1) {
            GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + part(th, 0xC)) & 0xFFF);
            s32 d = part(th, 0xC);
            int more = count_down(th);
            W_U(th, 0xC) = (u16)(W_U(th, 0xC) - d);
            if (more) { V0 = 1; return; }
        }
    }
    PC(th) += 0xC;
    V0 = 2;
}

/* 80089C98 (thread): move actor pc[1] by (pc[3], pc[4], pc[5]) over
 * pc[6] frames, turning by pc[2] a frame. */
void n_op_ActorMoveTurn(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) {
        s16 step = STEP(th);
        if (step == 0) {
            u32 pc = PC(th);
            W_U(th, 0xA) = ARG_U(pc, 6);
            W_U(th, 0xC) = ARG_U(pc, 3);
            W_U(th, 0xE) = ARG_U(pc, 4);
            STEP_U(th) = (u16)(STEP_U(th) + 1);
            W_U(th, 0x10) = ARG_U(pc, 5);
        }
        if (step == 0 || step == 1) {
            GV(u16, e + 0x1C6) = (u16)(GV(u16, e + 0x1C6) + ARG_U(PC(th), 2));
            GV(s32, e + 0x198) += part(th, 0xC);
            GV(s32, e + 0x19C) += part(th, 0xE);
            GV(s32, e + 0x1A0) += part(th, 0x10);
            s32 dx = part(th, 0xC), dy = part(th, 0xE), dz = part(th, 0x10);
            int more = count_down(th);
            W_U(th, 0xC) = (u16)(W_U(th, 0xC) - dx);
            W_U(th, 0xE) = (u16)(W_U(th, 0xE) - dy);
            W_U(th, 0x10) = (u16)(W_U(th, 0x10) - dz);
            if (more) { V0 = 1; return; }
        }
    }
    PC(th) += 0xE;
    V0 = 2;
}

/* 80089E6C (x, y, z): the yaw and pitch from the script camera's parent
 * (at the player) to a point, into 0x800BB4CA / 0x800BB4C8; returns the
 * pitch. */
void n_camera_AimAt(void) {
    FRAME(0x20);
    s32 dx = (s32)(A0 - GV(u32, CAM_TARGET + 0x18));
    s32 dy = (s32)(A1 - GV(u32, CAM_TARGET + 0x1C));
    s32 dz = (s32)(A2 - GV(u32, CAM_TARGET + 0x20));
    u32 yaw = GCALL2(F_RATAN2, dx, dz);
    u32 sq = (u32)dx * (u32)dx + (u32)dz * (u32)dz;
    GV(u16, CAM_AIM + 2) = (u16)((yaw + 0x800) & 0xFFF);
    u32 r = GCALL1(F_ISQRT, sq);
    u32 pitch = GCALL2(F_RATAN2, dy, r) & 0xFFF;
    GV(u16, CAM_AIM) = (u16)pitch;
    V0 = pitch;
}

/* 80089F10 (thread): switch to the script camera: it starts where the
 * game's camera is, its parent at the player. */
void n_op_CameraDetach(void) {
    u32 th = A0;
    GV(u32, CAM_SCRIPT + 0x4C) = CAM_TARGET;
    g_activeCamera = CAM_SCRIPT;
    for (u32 i = 0; i < 5; i++) GV(u32, CAM_TARGET + 4 + i * 4) = GV(u32, IDENTITY_MATRIX_ADDR + i * 4);
    GV(u32, CAM_TARGET + 0x4C) = 0;
    for (u32 i = 0; i < 3; i++) {
        GV(u32, CAM_SCRIPT + 0x18 + i * 4) = GV(u32, CAMERA_OBJ + 0x18 + i * 4);
        GV(u32, CAM_TARGET + 0x18 + i * 4) = GV(u32, g_player + 0x18 + i * 4);
    }
    for (u32 i = 0; i < 3; i++) {
        GV(u16, CAM_SCRIPT + 0x44 + i * 2) = GV(u16, CAMERA_OBJ + 0x44 + i * 2);
        GV(u16, CAM_TARGET + 0x44 + i * 2) = GV(u16, g_player + 0x44 + i * 2);
    }
    g_cameraMode = 1;
    PC(th) += 2;
    V0 = 2;
}

/* 8008A040 (thread): back to the game's camera, which (and the player)
 * takes the script camera's place. */
void n_op_CameraRestore(void) {
    u32 th = A0;
    g_activeCamera = CAMERA_OBJ;
    for (u32 i = 0; i < 3; i++) {
        GV(u32, CAMERA_OBJ + 0x18 + i * 4) = GV(u32, CAM_SCRIPT + 0x18 + i * 4);
        GV(u32, g_player + 0x18 + i * 4) = GV(u32, CAM_TARGET + 0x18 + i * 4);
    }
    for (u32 i = 0; i < 3; i++) {
        GV(u16, CAMERA_OBJ + 0x44 + i * 2) = GV(u16, CAM_SCRIPT + 0x44 + i * 2);
        GV(u16, g_player + 0x44 + i * 2) = GV(u16, CAM_TARGET + 0x44 + i * 2);
    }
    g_cameraMode = 0;
    PC(th) += 2;
    V0 = 2;
}

/* A turn by d (0-0xFFF) the short way round. */
static u16 short_turn(u16 d) { return d < 0x800 ? d : (u16)(d - 0x1000); }

/* 8008A4E4 (thread): turn the script camera to look at point (pc[1..6],
 * 32-bit x, y, z) over pc[7] frames. */
void n_op_CameraPan(void) {
    FRAME(0x18);
    u32 th = A0;
    s16 step = STEP(th);
    if (step == 0) {
        u32 pc = PC(th);
        GCALL3(F_CAMERA_AIM, ARG32(pc, 1), ARG32(pc, 3), ARG32(pc, 5));
        W_U(th, 0xC) = short_turn((u16)((GV(u16, CAM_AIM) - GV(u16, CAM_SCRIPT + 0x44)) & 0xFFF));
        W_U(th, 0xE) = short_turn((u16)((GV(u16, CAM_AIM + 2) - GV(u16, CAM_TARGET + 0x46)) & 0xFFF));
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = ARG_U(PC(th), 7);
    }
    if (step == 0 || step == 1) {
        GV(u16, CAM_SCRIPT + 0x44) = (u16)((GV(u16, CAM_SCRIPT + 0x44) + part(th, 0xC)) & 0xFFF);
        GV(u16, CAM_TARGET + 0x46) = (u16)((GV(u16, CAM_TARGET + 0x46) + part(th, 0xE)) & 0xFFF);
        s32 dp = part(th, 0xC), dy = part(th, 0xE);
        int more = count_down(th);
        W_U(th, 0xC) = (u16)(W_U(th, 0xC) - dp);
        W_U(th, 0xE) = (u16)(W_U(th, 0xE) - dy);
        if (more) { V0 = 1; return; }
    }
    PC(th) += 0x10;
    V0 = 2;
}

/* The camera's place (CAM_TARGET) and its aim at a point: pc[7..12]
 * (32-bit x, y, z) through camera_AimAt, given to the script camera's
 * pitch and the target's yaw. */
static void camera_aim_pc(u32 pc) {
    GCALL3(F_CAMERA_AIM, ARG32(pc, 7), ARG32(pc, 9), ARG32(pc, 11));
    GV(u16, CAM_SCRIPT + 0x44) = GV(u16, CAM_AIM);
    GV(u16, CAM_TARGET + 0x46) = GV(u16, CAM_AIM + 2);
}

/* Move the camera target a frame's share (the rest over the frames left,
 * +0xA) of what is left of the move (+0xC/+0xE/+0x10). */
static void camera_move_step(u32 th) {
    GV(u32, CAM_TARGET + 0x18) += (u32)part(th, 0xC);
    GV(u32, CAM_TARGET + 0x1C) += (u32)part(th, 0xE);
    GV(u32, CAM_TARGET + 0x20) += (u32)part(th, 0x10);
    s32 dx = part(th, 0xC), dy = part(th, 0xE), dz = part(th, 0x10);
    W_U(th, 0xC) = (u16)(W_U(th, 0xC) - dx);
    W_U(th, 0xE) = (u16)(W_U(th, 0xE) - dy);
    W_U(th, 0x10) = (u16)(W_U(th, 0x10) - dz);
}

/* The move still to make to pc[1], pc[3], pc[5] (low halves). */
static void camera_move_start(u32 th) {
    u32 pc = PC(th);
    W_U(th, 0xC) = (u16)(ARG_U(pc, 1) - GV(u16, CAM_TARGET + 0x18));
    W_U(th, 0xE) = (u16)(ARG_U(pc, 3) - GV(u16, CAM_TARGET + 0x1C));
    W_U(th, 0x10) = (u16)(ARG_U(pc, 5) - GV(u16, CAM_TARGET + 0x20));
}

/* 8008A194 (thread): put the script camera's target at pc[1..6] (32-bit
 * x, y, z), aimed at pc[7..12]. */
void n_op_CameraPlace(void) {
    FRAME(0x20);
    u32 th = A0;
    u32 pc = PC(th);
    GV(u32, CAM_TARGET + 0x18) = ARG32(pc, 1);
    GV(u32, CAM_TARGET + 0x1C) = ARG32(pc, 3);
    GV(u32, CAM_TARGET + 0x20) = ARG32(pc, 5);
    camera_aim_pc(PC(th));
    PC(th) += 0x1A;
    V0 = 2;
}

/* 8008A2E4 (thread): move the script camera's target to pc[1], pc[3],
 * pc[5] over pc[13] frames, aimed at pc[7..12] all the way. */
void n_op_CameraMoveAim(void) {
    FRAME(0x20);
    u32 th = A0;
    s16 step = STEP(th);
    if (step == 0) {
        camera_move_start(th);
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = GV(u16, PC(th) + 0x1A);
    }
    if (step == 0 || step == 1) {
        camera_move_step(th);
        camera_aim_pc(PC(th));
        if (count_down(th)) { V0 = 1; return; }
    }
    PC(th) += 0x1C;
    V0 = 2;
}

/* A turn (0-0xFFF) the short way round, signed. */
static s32 turn_short(s32 d) {
    d &= 0xFFF;
    return d < 0x800 ? d : d - 0x1000;
}

/* 8008A6A4 (thread): move the script camera's target to pc[1], pc[3],
 * pc[5] over pc[13] frames, turning it a frame's share towards pc[7..12]
 * each frame. The whole move stays in +0x12/+0x14 (x, z; for
 * op_CameraWalk) and +0x16 counts its steps. */
void n_op_CameraMoveTurn(void) {
    FRAME(0x20);
    u32 th = A0;
    s16 step = STEP(th);
    if (step == 0) {
        camera_move_start(th);
        W_U(th, 0x12) = W_U(th, 0xC);
        W_U(th, 0x14) = W_U(th, 0x10);
        W_U(th, 0x16) = 0;
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = GV(u16, PC(th) + 0x1A);
    }
    if (step == 0 || step == 1) {
        camera_move_step(th);
        u32 pc = PC(th);
        GCALL3(F_CAMERA_AIM, ARG32(pc, 7), ARG32(pc, 9), ARG32(pc, 11));
        u16 pitch = GV(u16, CAM_SCRIPT + 0x44), yaw = GV(u16, CAM_TARGET + 0x46);
        s32 dp = turn_short((s16)GV(u16, CAM_AIM) - (s16)pitch);
        s32 dy = turn_short((s16)GV(u16, CAM_AIM + 2) - (s16)yaw);
        GV(u16, CAM_SCRIPT + 0x44) = (u16)((pitch + mips_div(dp, W(th, 0xA))) & 0xFFF);
        GV(u16, CAM_TARGET + 0x46) = (u16)((yaw + mips_div(dy, W(th, 0xA))) & 0xFFF);
        if (count_down(th)) { V0 = 1; return; }
    }
    PC(th) += 0x1C;
    V0 = 2;
}

/* 8008BFB8 (thread): op_CameraMoveTurn as a walk: a footstep sound every
 * 1000 units of the way and the camera bobbing with each step (its
 * height -0x640 less up to 50); at the end it settles and a last step
 * sounds. */
void n_op_CameraWalk(void) {
    FRAME(0x28);
    u32 th = A0;
    s32 r = (s32)GCALL1(F_CAMERA_MOVE_TURN, th);
    if (r == 1) {
        s32 dx = W(th, 0x12) - W(th, 0xC), dz = W(th, 0x14) - W(th, 0x10);
        s32 d = (s32)GCALL1(F_ISQRT, (u32)dx * (u32)dx + (u32)dz * (u32)dz);
        s32 steps = d / 1000;
        if (W(th, 0x16) < steps) {
            GCALL4(F_SND_CUE, 6, 0, 0x7F, 0x7F);
            W_U(th, 0x16) = (u16)(W_U(th, 0x16) + 1);
        }
        s32 rem = (s32)((u32)d - (u32)steps * 1000);
        s32 bob = rem < 600 ? rem / 12 : (1000 - rem) / 8;
        GV(s32, CAM_SCRIPT + 0x1C) = -0x640 - bob;
    } else {
        GV(s32, CAM_SCRIPT + 0x1C) = -0x640;
        GCALL4(F_SND_CUE, 6, 0, 0x7F, 0x7F);
    }
    V0 = (u32)r;
}

/* 8008B078 (thread): load image file pc[1] to 0x800B3D54's buffer and
 * upload it. */
void n_op_LoadImage(void) {
    FRAME(0x28);
    u32 th = A0;
    u32 file=(u32)(s32)ARG(PC(th),1),dest=g_imageBuf;
    int lease=modio_acquire(0x800A2B3Cu,file,dest,&dest);
    if(!lease)rt_fatal("mods: grown image staging is already in use");
    GS(u32, sp + 0x10) = dest;
    GCALL4(F_FILE_LOAD, 0x8006C664u, 0x80058538u, 0x800A2B3Cu, file);
    GCALL1(F_TEXTURE_UPLOAD, dest);
    if(lease==2 && !modio_release(0x800A2B3Cu,file))rt_fatal("mods: image staging ownership changed during upload");
    PC(th) += 4;
    V0 = 0;
}

/* 8008B0F0 (thread): start scene model pc[1] (0x800A89C0, 0x318 bytes
 * each) with the 3D scene off. */
void n_op_SceneStart(void) {
    FRAME(0x20);
    u32 th = A0;
    u32 m = SCENE_MODELS + (u32)(s32)ARG(PC(th), 1) * 0x318;
    D_800A8610 = 0;
    GCALL1(F_SCENE_START, m);
    GV(u32, 0x800BB2D0) = GV(u32, m + 0x16C) + GV(u32, m + 0x1D0) * 0x50 - 0x50;
    g_cameraMode = 2;
    PC(th) += 4;
    V0 = 0;
}

/* 8008B194 (thread): end scene pc[1]: the 3D scene back on. */
void n_op_SceneEnd(void) {
    FRAME(0x18);
    u32 th = A0;
    D_800A8610 = 1;
    GCALL1(F_SCENE_END, (s32)ARG(PC(th), 1));
    g_cameraMode = 0;
    GCALL1(F_GS_SET_PROJECTION, 0x10E);
    PC(th) += 4;
    V0 = 0;
}

/* 8008B1F0 (thread): load font page 2 into 0x800B3D54's buffer. */
void n_op_LoadFontPage(void) {
    FRAME(0x18);
    u32 th = A0;
    GCALL2(F_FONT_LOAD, g_imageBuf, 2);
    PC(th) += 2;
    V0 = 0;
}

/* 8008B234 (thread): the screen dimmer holds the picture (state 2). */
void n_op_DimHold(void) {
    u32 th = A0;
    GV(s32, 0x800A0CB0) = 1;
    GV(s32, 0x800A0CB4) = 2;
    PC(th) += 2;
    V0 = 2;
}

/* 8008B260 (thread): start the screen dimmer (gameflow.c). */
void n_op_DimStart(void) {
    u32 th = A0;
    GV(s32, 0x800A0CB0) = 0;
    GV(s32, 0x800A0CB4) = 1;
    PC(th) += 2;
    V0 = 2;
}

/* 800891C0 (thread): scene model pc[1]'s sequence player: pc[2] 0
 * rewind, 1 restart. */
void n_op_SceneSeq(void) {
    FRAME(0x18);
    u32 th = A0;
    u32 pc = PC(th);
    u32 m = SCENE_MODELS + (u32)(s32)ARG(pc, 1) * 0x318;
    if (ARG(pc, 2) == 0) GCALL1(F_SEQ_REWIND, m);
    else if (ARG(pc, 2) == 1) GCALL1(F_SEQ_RESTART, m);
    PC(th) += 6;
    V0 = 0;
}

/* 8008B934 (thread): actor pc[1] off. */
void n_op_ActorRemove(void) {
    FRAME(0x20);
    u32 th = A0, e = actor(th);
    if (e) GV(u8, e) = 0;
    PC(th) += 4;
    V0 = 0;
}

/* 8008BC14 (thread): every running thread can be skipped from here. */
void n_op_SkipOn(void) {
    u32 th = A0;
    u32 t = THREADS;
    for (s32 i = 0;; i++, t += 0x58) {
        if (GV(u16, t + 8) & 1) GV(u32, t + 0x54) = 1;
        if (!(i + 1 < 10)) break;
        LOOP_POLL(0x8008BC44);
    }
    PC(th) += 2;
    V0 = 2;
}

/* 8008BC64 (thread): this thread can't be skipped. */
void n_op_SkipOff(void) {
    u32 th = A0;
    GV(u32, th + 0x54) = 0;
    PC(th) += 2;
    V0 = 2;
}

/* 8008BC7C (thread): for pc[7] frames, every 10th frame an effect at
 * (pc[1..6]: 32-bit x, y, z). */
void n_op_Sparks(void) {
    FRAME(0x28);
    u32 th = A0;
    s16 step = STEP(th);
    if (step == 0) {
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = ARG_U(PC(th), 7);
    }
    if (step == 0 || step == 1) {
        s32 k = (s32)W(th, 0xA) - 1;
        if (k % 10 == 0) {
            u32 pc = PC(th);
            u32 x = ARG32(pc, 1), y = ARG32(pc, 3), z = ARG32(pc, 5);
            GCALL3(F_SPARKS_A, x, y, z);
            GCALL3(F_SPARKS_B, x, y, z);
        }
        if (count_down(th)) { V0 = 1; return; }
    }
    PC(th) += 0x10;
    V0 = 0;
}

/* 8008BDA8 (thread): vibrate the DualShock: motor 0 (pc[1] >= 0: pc[3]
 * frames at pc[1]'s low byte) and motor 1 (pc[2]: pc[4] frames, level pc[4]'s
 * byte). */
void n_op_StreamPlay(void) {
    FRAME(0x18);
    u32 th = A0;
    u32 pc = PC(th);
    if (ARG(pc, 1) >= 0) {
        GCALL4(F_PAD_VIBRATE, 0, 0, ARG_U(pc, 3), GV(u8, pc + 2));
        pc = PC(th);
    }
    if (ARG(pc, 2) >= 0) GCALL4(F_PAD_VIBRATE, 0, 1, ARG_U(pc, 4), GV(u8, pc + 4));
    PC(th) += 0xA;
    V0 = 2;
}

#define SOUND_VOICES    0x800BB420u   /* s32 per sound slot: its voice, -1 none */
#define F_SOUND_VOLUME  0x800206B4u   /* (voice, left, right) */
#define g_masterVolume  GV(s16, 0x80062DB6)

/* 800865D8 (thread): fade sound slot pc[1] (playing) over pc[3] frames:
 * in (pc[2] 0: volume 127 - level) or out (then stopped); the level
 * (work +0xC, from 127) loses level / frames left each frame (work +0xA).
 * 1 while fading, then on (2: pc + 8). */
void n_op_SoundFade(void) {
    FRAME(0x20);
    u32 th = A0;
    u32 pc = PC(th);
    if (GV(s32, SOUND_VOICES + (u32)(s32)ARG(pc, 1) * 4) >= 0) {
        s16 step = STEP(th);
        if (step == 0) {
            W_U(th, 0xC) = 0x7F;
            W_U(th, 0xA) = ARG_U(pc, 3);
            STEP_U(th) = (u16)(step + 1);
        }
        if (step == 0 || step == 1) {
            s32 q = mips_div(W(th, 0xC), W(th, 0xA));
            W_U(th, 0xC) = (u16)(W_U(th, 0xC) - (u32)q);
            s32 lv = W(th, 0xC);
            if (ARG(PC(th), 2) == 0) lv = 0x7F - lv;
            s16 vol = (s16)((s32)((u32)lv * (u32)(s32)g_masterVolume) / 100);
            u32 voice = (u32)(s32)GV(s16, SOUND_VOICES + (u32)(s32)ARG(PC(th), 1) * 4);
            gcall(F_SOUND_VOLUME, voice, (u32)(s32)vol, (u32)(s32)vol, 0);
            W_U(th, 0xA) = (u16)(W_U(th, 0xA) - 1);
            if (W(th, 0xA) > 0) { V0 = 1; return; }
            if (ARG(PC(th), 2) != 0)
                GCALL1(F_STREAM_STOP, (s32)GV(s16, SOUND_VOICES + (u32)(s32)ARG(PC(th), 1) * 4));
        }
    }
    PC(th) += 8;
    V0 = 2;
}

/* 80087A20 (door flags): the carried key (0x800B4BE8: u8 slots, s16
 * count at +0x50) for a door: an item of kind 4 (0x800A09C8, 8 bytes an
 * item) whose value matches the door's bits 24-29; used up (0x8008D7F0)
 * unless kind bit 2 says it's kept. Returns the item, or -1. */
void n_door_FindKey(void) {
    FRAME(0x18);
    u32 key = A0 & 0x3F000000u;
    u32 base = 0x800B4BE8u;
    for (s32 i = 0; i < GV(s16, base + 0x50); i++) {
        if (i) LOOP_POLL(0x80087AD4u);
        u32 slot = 0x800AFA00u + (u32)GV(u8, base + (u32)i) * 8;
        s16 item = GV(s16, slot);
        u8 kind = GV(u8, 0x800A09C8u + (u32)(s32)item * 8 + 6);
        if (!(kind & 4)) continue;
        if (GV(u32, slot + 4) != key) continue;
        if (!(kind & 2)) gcall(0x8008D7F0u, (u32)(s32)(s16)i, slot, base, key);
        V0 = (u32)(s32)item;
        return;
    }
    V0 = (u32)-1;
}

/* 80088030 (thread): door pc[1]'s state (doors at 0x800B3D30, 24 bytes)
 * into flags 0x800BBB54: bit 2 open (not locked, or its lock flag set),
 * bit 1 locked but the key is carried, none locked. */
void n_op_DoorState(void) {
    FRAME(0x20);
    u32 th = A0;
    u32 door = GV(u32, 0x800B3D30) + (u32)(s32)ARG(PC(th), 1) * 24;
    if (STEP(th) != 0) { V0 = 0; return; }
    GV(u32, 0x800BBB54) = 0;
    s32 lock = GV(s32, door + 0x10);
    u32 bit;
    if (lock < 0) {
        if (GCALL2(F_FLAG_TEST_, 0x80062FE0u, (u32)lock & 0xFFFFFF) != 0) bit = 2;
        else bit = (s32)GCALL1(0x80087A20u, GV(u32, door + 0x10)) >= 0 ? 1 : 0;
    } else {
        GCALL2(F_FLAG_TEST_, 0x80062FE0u, (u32)lock & 0xFFFFFF);
        bit = 2;
    }
    GCALL2(0x8008F5F8u, 0x800BBB54u, bit);
    PC(th) += 4;
    V0 = 0;
}

/* 80089B68 (thread): actor pc[1] walks: turning by pc[2] and moving
 * pc[3] along its facing each frame for pc[4] frames. 1 while walking,
 * then on (2: pc + 0xA). */
void n_op_ActorWalk(void) {
    FRAME(0x30);
    u32 th = A0;
    u32 e = ENEMIES_A;
    s32 k = (s32)GCALL1(F_FIND_ACTOR, (s32)ARG(PC(th), 1));
    if (k >= 0) {
        e += (u32)k * 0x8C4;
        s16 step = STEP(th);
        if (step == 0) {
            STEP_U(th) = (u16)(step + 1);
            W_U(th, 0xA) = ARG_U(PC(th), 4);
        }
        if (step == 0 || step == 1) {
            GV(u16, e + 0x1C6) += ARG_U(PC(th), 2);
            gcall(0x8006F7A8u, e + 0x1C4, sp + 0x10, (u32)(s32)ARG(PC(th), 3), 0);
            GV(u32, e + 0x198) += GS(u32, sp + 0x10);
            GV(u32, e + 0x19C) += GS(u32, sp + 0x14);
            GV(u32, e + 0x1A0) += GS(u32, sp + 0x18);
            W_U(th, 0xA) = (u16)(W_U(th, 0xA) - 1);
            if (W(th, 0xA) > 0) { V0 = 1; return; }
        }
    }
    PC(th) += 0xA;
    V0 = 2;
}

void n_op_Nop0(void);
void n_op_Music(void);
void n_door_Sound(void);
void n_scene_TakeSlot(void);
void n_scene_Alloc(void);
void n_scene_FrameHook(void);
void n_scene_Buffers(void);
void n_op_Movie(void);
void n_item_TakeKept(void);
void n_item_Take(void);
void n_op_IfItem(void);
void n_op_ViewAngle(void);
void n_op_CameraTrack(void);

/* 80086054 (thread): op 0, nothing. */
void n_op_Nop0(void) {
    PC(A0) += 2;
    V0 = 0;
}

/* 80088828 (thread): op 0x22, the music: stop track pc[1], then play
 * track pc[2] (the one playing, 0x80062E78); either skipped if negative. */
void n_op_Music(void) {
    FRAME(0x18);
    u32 th = A0;
    s16 stop = ARG(PC(th), 1);
    if (stop >= 0) GCALL1(0x8001215Cu, (u32)(s32)stop);
    s16 play = ARG(PC(th), 2);
    if (play >= 0) {
        GV(u16, 0x80062E78) = (u16)play;
        GCALL1(0x8001209Cu, (u32)(s32)play);
    }
    PC(th) += 6;
    V0 = 0;
}

/* A door's sound table (s16 pairs: stage << 8 | door byte, sound; -1
 * ends): the sound for this stage (0x800A866C) and door, or -1. The loop
 * polls at pc. */
static s32 door_sound_find(u32 tbl, u32 door, u32 poll_pc) {
    if (GV(s16, tbl) == -1) return -1;
    const s32 stage = GV(s32, 0x800A866C);
    for (s32 i = 0;;) {
        const u32 e = tbl + (u32)i * 4;
        if (((GV(s16, e) & 0xFF00) >> 8) == stage && (GV(u16, e) & 0xFF) == GV(u8, door))
            return GV(s16, e + 2);
        i++;
        if (GV(s16, tbl + (u32)i * 4) == -1) return -1;
        LOOP_POLL(poll_pc);
    }
}

/* 80087AF0 (door, kind): a door's sound: 0 opening (0x800A2F4C; none if
 * the stage's door isn't listed), 1 locked (0x800A2FBC; sound 0xB of bank
 * 0 if not listed). */
void n_door_Sound(void) {
    FRAME(0x18);
    if (A1 == 0) {
        s32 snd = door_sound_find(0x800A2F4Cu, A0, 0x80087B6Cu);
        if (snd == -1) return;
        GCALL4(0x800805F4u, 6, (u32)snd, 0x7F, 0x7F);
    } else if (A1 == 1) {
        s32 snd = door_sound_find(0x800A2FBCu, A0, 0x80087BFCu);
        if (snd == -1) GCALL4(0x800805F4u, 0, 0xB, 0x7F, 0x7F);
        else GCALL4(0x800805F4u, 6, (u32)snd, 0x7F, 0x7F);
    }
}

#define TYPE_SLOTS      0x800BB020u           /* the enemy program slots: {s16 type, s16 used} */

/* 80088D4C: a movie takes an enemy program slot's memory: slot A's
 * (0x80010048) if no type uses it, else slot B's (0x8001004C) if that's
 * free; 0x800BB4C0 its address, 0x800BB4C4 its size (0x8000, 0x10000 with
 * both free); the slots taken (-1). */
void n_scene_TakeSlot(void) {
    const u32 s = TYPE_SLOTS;
    if (GV(s16, s + 2) == 0) {
        GV(u32, 0x800BB4C4) = 0x8000;
        GV(u16, s) = 0xFFFF;
        GV(u32, 0x800BB4C0) = GV(u32, 0x80010048);
        if (GV(s16, s + 6) != 0) return;
        GV(u32, 0x800BB4C4) = 0x10000;
        GV(u16, s + 4) = 0xFFFF;
    } else if (GV(s16, s + 6) == 0) {
        GV(u32, 0x800BB4C4) = 0x8000;
        GV(u16, s + 4) = 0xFFFF;
        GV(u32, 0x800BB4C0) = GV(u32, 0x8001004C);
    }
}

/* 80088DD4 (out, size): size bytes for a movie, after the room's file
 * (0x800B3D54, up to the end of the rooms' memory: g_room_win_end, the
 * PS1's 0x80150000 unless mods moved it), else from the heap (heap_Top,
 * heap_Alloc) if it fits below the objects (0x800AB510); the address at
 * out. 0, or 1 if there's no room. */
void n_scene_Alloc(void) {
    FRAME(0x20);
    const u32 out = A0;
    const s32 size = (s32)A1;
    const u32 cur = GV(u32, 0x800B3D54);
    if (!(g_room_win_end - cur < (u32)size)) {
        GV(u32, out) = cur;
        GV(u32, 0x800B3D54) += (u32)(size / 4 * 4);
        V0 = 0;
        return;
    }
    if (GV(u32, 0x800AB510) - GCALL0(0x800735A4u) < (u32)size) { V0 = 1; return; }
    GV(u32, out) = GCALL0(0x800735A4u);
    GCALL1(0x800735B4u, (u32)(size / 4));
    V0 = 0;
}

/* 80088E90: the frame callback while a movie plays: the pad read. */
void n_scene_FrameHook(void) {
    FRAME(0x18);
    GCALL0(0x80071584u);                       /* input_SampleFrame */
    V0 = 0;
}

/* 80088EB0: a movie's memory: an enemy slot (scene_TakeSlot), two frame
 * buffers (0x800C3E50, 0x800DB550), then 0x3000, 0x3000, 0xC000 and
 * 0x11000 bytes (scene_Alloc) into 0x800BB4A8, 0x800BB4AC, 0x800BB4B0,
 * 0x800BB49C. 0, or 1 if one doesn't fit. */
void n_scene_Buffers(void) {
    FRAME(0x18);
    GCALL0(0x80088D4Cu);
    GV(u32, 0x800BB4A0) = 0x800C3E50u;
    GV(u32, 0x800BB4A4) = 0x800DB550u;
    if (GCALL2(0x80088DD4u, 0x800BB4A8u, 0x3000)) { V0 = 1; return; }
    if (GCALL2(0x80088DD4u, 0x800BB4ACu, 0x3000)) { V0 = 1; return; }
    if (GCALL2(0x80088DD4u, 0x800BB4B0u, 0xC000)) { V0 = 1; return; }
    V0 = GCALL2(0x80088DD4u, 0x800BB49Cu, 0x11000) != 0;
}

#define MOVIE_REC       0x800BB460u           /* movie_Play's record */
#define MOVIES          0x800A3034u           /* 12 bytes each: sector, frames, ? */
#define MOVIE_RECT      0x800BB1D0u

/* 800889BC (thread): script op: a movie (pc[1] from the table at
 * 0x800A3034; pc[2] the script block run with it, or negative): unless one
 * is running (0x80014B14), the room's memory end and the heap's top kept,
 * the movie's memory taken (scene_Buffers; if it doesn't fit, nothing);
 * two blank frames, the volume (full, or half with 0x80062E20), the frame
 * buffer cleared, the pad read every frame (scene_FrameHook), the movie
 * played (movie_Play; skippable with 0x80062D1C clear), the display set
 * back, the memory given back. Op done (pc + 6). The script runner (a
 * native) calls it, so no save state can be made during the movie. */
void n_op_Movie(void) {
    FRAME(0x48);
    const u32 th = A0;
    const u32 pc = PC(th);
    const u16 blk = GV(u16, pc + 4);
    if (STEP(th) != 0) { V0 = 1; return; }
    if (gcall_ra(0x80088A00u, 0x80014B14u, 0x40, A1, A2, A3) != 0) { V0 = 1; return; }
    GV(u32, 0x800BB4B4) = GV(u32, 0x800B3D54);
    GV(u32, 0x800BB4B8) = gcall_ra(0x80088A1Cu, 0x800735A4u, A0, A1, A2, A3);
    if (gcall_ra(0x80088A28u, 0x80088EB0u, A0, A1, A2, A3) != 0) {
        GV(u32, 0x800B3D54) = GV(u32, 0x800BB4B4);
    } else {
        for (int k = 0; k < 2; k++) {
            gcall_ra(k ? 0x80088A68u : 0x80088A48u, 0x80035374u, 0, A1, A2, A3);   /* DrawSync */
            gcall_ra(k ? 0x80088A70u : 0x80088A50u, 0x8006D068u, A0, A1, A2, A3);
            GV(u32, 0x80062DF0) = 1;
            gcall_ra(k ? 0x80088A7Cu : 0x80088A60u, 0x800255F8u, 0, A1, A2, A3);   /* VSync */
        }
        GV(u32, 0x800BB4BC) = 0;
        if ((s16)blk >= 0) {
            const u32 base = GV(u32, 0x800BBB6C);
            const s32 h = GV(s16, base + (u32)((s32)(s16)blk * 4) + 4);
            GV(u32, th + 0x1C) = base + (u32)(h / 2 * 2);
        }
        GV(u16, th + 0xA) = 0;
        if (GV(u32, 0x80062E20) == 0) gcall_ra(0x80088B08u, 0x80015484u, 0xFF, 0, 0xFF, 0);
        else gcall_ra(0x80088B08u, 0x80015484u, 0x80, 0x80, 0x80, 0x80);
        const u32 r = MOVIE_RECT;
        GV(u16, r) = 0;
        GV(u16, r + 4) = 0x140;
        GV(u16, r + 2) = 0;
        GV(u16, r + 6) = 0x200;
        gcall_ra(0x80088B38u, 0x800354F8u, r, 0, 0, 0);                     /* ClearImage */
        gcall_ra(0x80088B44u, 0x80014124u, 0x80088E90u, A1, A2, A3);
        gcall_ra(0x80088B54u, 0x80038E88u, GV(u32, 0x800BB49C), A1, A2, A3);
        GV(u16, r) = 0;
        GV(u16, r + 2) = 0;
        GV(u16, r + 4) = 0;
        GV(u16, r + 6) = 0x100;
        for (u32 o = 0x10; o <= 0x20; o += 4) GS(u32, sp + o) = 0;
        GS(u32, sp + 0x24) = 2;
        gcall_ra(0x80088B94u, 0x80013DDCu, 0x140, 0xF0, r, 0);
        const u32 m = MOVIE_REC;
        u32 ent = MOVIES + (u32)((s32)ARG(PC(th), 1) * 12);
        GV(u32, m + 8) = 1;
        GV(u32, m) = GV(u32, ent);
        GV(u16, m + 0x12) = 0x18;
        GV(u32, m + 4) = 0x1C0;
        GV(u32, m + 0x1C) = GV(u32, 0x800BB4B0);
        GV(u16, m + 0x10) = 0;
        GV(u32, m + 0x14) = 0;
        GV(u32, m + 0x18) = 0x18;
        GV(u32, m + 0x20) = GV(u32, 0x800BB49C);
        GV(u32, m + 0x2C) = GV(u32, 0x800BB4A8);
        GV(u32, m + 0x30) = GV(u32, 0x800BB4AC);
        GV(u32, m + 0x24) = GV(u32, 0x800BB4A0);
        GV(u32, m + 0xC) = GV(u32, MOVIES + (u32)((s32)ARG(PC(th), 1) * 12) + 4);
        GV(u32, m + 0x28) = GV(u32, 0x800BB4A4);
        gcall_ra(0x80088C60u, 0x8001D898u, 0, 0x7F, 0x7F, GV(u32, 0x800BB4A8));   /* CD input volume, full */
        const u32 idx = (th - 0x800BB7E0u) / 0x58;
        ent = MOVIES + (u32)((s32)ARG(PC(th), 1) * 12);
        gcall_ra(0x80088CB0u, 0x80014134u, m, GV(u32, ent + 8), GV(u8, 0x80062D1C) == 0, idx);   /* movie_Play */
        GV(u16, r) = 0;
        GV(u16, r + 2) = 0;
        GV(u16, r + 4) = 0;
        GV(u16, r + 6) = 0x100;
        for (u32 o = 0x10; o <= 0x20; o += 4) GS(u32, sp + o) = 0;
        GS(u32, sp + 0x24) = GV(u8, 0x80062D1C) == 0;
        gcall_ra(0x80088CF4u, 0x80013DDCu, 0x140, 0xF0, r, 0);
        GV(u32, 0x800B3D54) = GV(u32, 0x800BB4B4);
    }
    gcall_ra(0x80088D14u, 0x800735E8u, GV(u32, 0x800BB4B8), A1, A2, A3);   /* heap_SetTop */
    PC(th) += 6;
    V0 = 0;
}

/* Is the item `item` carried (the inventory 0x800B4BE8: u8 slots of the
 * item table 0x800AFA00, s16 count at +0x50)? Its slot, or -1. The loop
 * polls at pc. */
static s32 item_find(s32 item, u32 poll_pc) {
    const u32 inv = 0x800B4BE8u;
    if (GV(s16, inv + 0x50) <= 0) return -1;
    for (s32 i = 0;;) {
        if (GV(s16, 0x800AFA00u + (u32)GV(u8, inv + (u32)i) * 8) == item) return i;
        i++;
        if (!(i < GV(s16, inv + 0x50))) return -1;
        LOOP_POLL(poll_pc);
    }
}

/* 80088F5C (item): if it's carried, used up (item_RemoveC) unless its
 * kind (0x800A09C8) has bit 2 (kept); 1, else 0. */
void n_item_TakeKept(void) {
    FRAME(0x18);
    const s32 item = (s32)A0;
    const s32 i = item_find(item, 0x80088FF4u);
    if (i < 0) { V0 = 0; return; }
    if (!(GV(u8, 0x800A09C8u + (u32)item * 8 + 6) & 4))
        gcall(0x8008D7F0u, (u32)(s32)(s16)i, 0x800B4BE8u, (u32)item, 0x800AFA00u);
    V0 = 1;
}

/* 80089010 (item): if it's carried, used up (item_RemoveC); 1, else 0. */
void n_item_Take(void) {
    FRAME(0x18);
    const s32 item = (s32)A0;
    const s32 i = item_find(item, 0x80089080u);
    if (i < 0) { V0 = 0; return; }
    gcall(0x8008D7F0u, (u32)(s32)(s16)i, 0x800AFA00u, (u32)item, A3);
    V0 = 1;
}

/* 8008909C (thread): script op: if item pc[1] is carried (and used up
 * unless kept, item_TakeKept), go to the block pc[2] (0x80086270); else
 * on past the op (pc + 6). */
void n_op_IfItem(void) {
    FRAME(0x18);
    const u32 th = A0;
    if (GCALL1(0x80088F5Cu, (u32)(s32)ARG(PC(th), 1)) == 0) {
        PC(th) += 6;
        V0 = 0;
        return;
    }
    PC(th) += 2;
    GCALL1(0x80086270u, th);
    V0 = 0;
}

/* 8008A2B8 (thread): script op: the view's angle (0x800BB564) from pc[1]. */
void n_op_ViewAngle(void) {
    const u32 th = A0;
    GV(u16, 0x800BB564) = GV(u16, PC(th) + 2);
    PC(th) += 4;
    V0 = 2;
}

/* 8008C80C (thread): script op: the camera turns toward actor pc[1] for
 * pc[2] frames, an eighth of the way a frame (its aim, 0x80089E6C into
 * 0x800BB4C8, against the view's angles 0x800BB564 and 0x800BB516). On
 * at once if there's no such actor. */
void n_op_CameraTrack(void) {
    FRAME(0x20);
    const u32 th = A0;
    const u32 objs = GV(u32, 0x800AB510);
    const s32 i = (s32)GCALL1(0x800892D8u, (u32)(s32)ARG(PC(th), 1));
    if (i >= 0) {
        const u32 e = objs + (u32)i * 0x8C4;
        const s16 step = STEP(th);
        if (step == 0 || step == 1) {
            if (step == 0) {
                STEP_U(th) = (u16)(STEP_U(th) + 1);
                GV(u16, th + 0xA) = GV(u16, PC(th) + 4);
            }
            GCALL3(0x80089E6Cu, GV(u32, e + 0x198), GV(u32, e + 0x19C), GV(u32, e + 0x1A0));
            s32 d1 = (GV(s16, 0x800BB4C8) - GV(s16, 0x800BB564)) & 0xFFF;
            if (d1 >= 0x800) d1 -= 0x1000;
            s32 d2 = (GV(s16, 0x800BB4CA) - GV(s16, 0x800BB516)) & 0xFFF;
            if (d2 >= 0x800) d2 -= 0x1000;
            GV(u16, 0x800BB564) = (u16)((GV(u16, 0x800BB564) + d1 / 8) & 0xFFF);
            GV(u16, 0x800BB516) = (u16)((GV(u16, 0x800BB516) + d2 / 8) & 0xFFF);
            GV(u16, th + 0xA) = (u16)(GV(u16, th + 0xA) - 1);
            if ((s16)GV(u16, th + 0xA) > 0) { V0 = 1; return; }
        }
    }
    PC(th) += 6;
    V0 = 2;
}

#define PLAYER_REC      0x800A85C0u
#define CAM_FIXED       0x800BB790u           /* a fixed camera record */
#define PLAYER_CAM      0x800A8618u

/* 80086994 (th): the player put back where the thread saved them (+0x2C
 * place, +0x34 rotation) and the camera's state (+0x3C, 24 bytes into
 * 0x800B3EE8). */
void n_op_PlayerRestore(void) {
    const u32 th = A0, pl = PLAYER_REC;
    GV(s32, pl + 0x18) = GV(s16, th + 0x2C);
    GV(s32, pl + 0x1C) = GV(s16, th + 0x2E);
    GV(s32, pl + 0x20) = GV(s16, th + 0x30);
    GV(u16, pl + 0x44) = GV(u16, th + 0x34);
    GV(u16, pl + 0x46) = GV(u16, th + 0x36);
    GV(u16, pl + 0x48) = GV(u16, th + 0x38);
    for (u32 k = 0; k < 0x18; k += 4) GV(u32, 0x800B3EE8 + k) = GV(u32, th + 0x3C + k);
    PC(th) += 2;
    V0 = 0;
}

/* 80088128 / 80088238 (th): through door pc[1] (0x800B3D30, 24 bytes
 * each) the first or second way: the HUD off, the five tracking records
 * cleared, the door's flag (+0x10) set, the room change (0x800B3D28)
 * asked for, the thread ended. */
static void op_door_enter(u32 kind, u32 poll_pc) {
    const u32 th = A0;
    const u32 d = GV(u32, 0x800B3D30) + (u32)ARG(PC(th), 1) * 24;
    if (STEP(th) != 0) { V0 = 0; return; }
    g_hudFlags = 2;
    for (s32 k = 4;; ) {
        GV(u16, 0x800B3EA8 + (u32)k * 12) = 0xFFFF;
        k--;
        if (k < 0) break;
        LOOP_POLL(poll_pc);
    }
    const u32 f = GV(u32, d + 0x10) & 0xFFFFFF;
    if (f) { A0 = 0x80062FE0u; A1 = f; n_flag_Set(); }
    const u32 r = 0x800B3D28u;
    GV(u16, r + 4) = (u16)kind;
    GV(u16, r + 6) = GV(u16, d + 4);
    const u16 v = GV(u16, d + 2);
    GV(u16, r + 0xC) = v;
    if ((s16)v < 0) GV(u16, r + 0xC) = (u16)((0u - v) & 0xFF);
    GV(u32, r + 8) = d;
    GV(u16, th + 8) &= 0xFFFE;
    g_threads -= 1;
    V0 = 0;
}
void n_op_DoorEnter1(void) { FRAME(0x20); op_door_enter(1, 0x80088194u); }
void n_op_DoorEnter2(void) { FRAME(0x20); op_door_enter(2, 0x800882A4u); }

/* 80088594 (th): else: on past the end of the if. */
void n_op_Else(void) {
    FRAME(0x18);
    const u32 th = A0;
    const u32 n = GCALL2(F_BLOCK_LEN, PC(th), 0x19);
    PC(th) += n * 2;
    V0 = 0;
}

/* 800885D4 (th): end of an if. */
void n_op_EndIf(void) {
    PC(A0) += 2;
    V0 = 0;
}

/* 8008870C (th): a VRAM rect (pc[1..4]) copied to (pc[5], pc[6]). */
void n_op_VramCopy(void) {
    FRAME(0x30);
    const u32 th = A0;
    for (u32 k = 0; k < 6; k++) GS(u16, sp + 0x18 + k * 2) = ARG_U(PC(th), 1 + k);
    for (u32 k = 0; k < 4; k++) GS(u16, sp + 0x10 + k * 2) = ARG_U(PC(th), 1 + k);
    const u32 pc = PC(th);
    A0 = sp + 0x10; A1 = (u32)(s32)ARG(pc, 5); A2 = (u32)(s32)ARG(pc, 6);
    n_libgpu_MoveImage();
    A0 = 0;
    n_libgpu_DrawSync();
    PC(th) += 0xE;
    V0 = 0;
}

/* 8008889C (th): actor pc[1] aims at the player (qs_Target), then the
 * thread waits for 0x800A8670 to clear; no such actor, on at once. */
void n_op_EnemyAim(void) {
    FRAME(0x28);
    const u32 th = A0;
    u32 e = ENEMIES_A;
    const s16 st = STEP(th);
    if (st == 0) {
        s32 k = 0;
        const s32 n = ENEMY_N;
        W_U(th, 0xA) = 0xFFFF;
        if (n > 0) {
            const s32 id = ARG(PC(th), 1);
            for (;; ) {
                if (GV(s16, e + 0x850) == id) { LOOP_POLL(0x80088908u); W_U(th, 0xA) = (u16)k; break; }
                k++;
                if (!(k < n)) { e += 0x8C4; break; }
                e += 0x8C4;
                LOOP_POLL(0x80088918u);
            }
        }
        if (W(th, 0xA) == -1) { PC(th) += 4; V0 = 0; return; }
        A0 = e;
        n_enemy_UpdateDistance();
        GS(u32, sp + 0x10) = 1;
        A0 = e; A1 = GV(u8, e + 0x2A) == 1 ? 0 : (u32)ENEMY_N; A2 = GV(u32, e + 0x868); A3 = 2;
        n_qs_Target();
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        V0 = 1;
        return;
    }
    if (st == 1) {
        if (GV(u32, 0x800A8670) != 0) { V0 = 1; return; }
        PC(th) += 4;
        V0 = 0;
        return;
    }
    V0 = 1;
}

/* 80089104 (th): the fixed camera put at pc[1..3] turned pc[4..6], and
 * made the active one. */
void n_op_CameraSet(void) {
    const u32 th = A0, c = CAM_FIXED;
    GV(s32, c + 0x18) = ARG(PC(th), 1);
    GV(s32, c + 0x1C) = ARG(PC(th), 2);
    GV(s32, c + 0x20) = ARG(PC(th), 3);
    GV(u16, c + 0x44) = ARG_U(PC(th), 4);
    GV(u16, c + 0x46) = ARG_U(PC(th), 5);
    const u16 z = ARG_U(PC(th), 6);
    g_activeCamera = c;
    GV(u16, c + 0x48) = z;
    PC(th) += 0xE;
    V0 = 0;
}

/* 80089198 (th): back to the player's camera. */
void n_op_CameraPlayer(void) {
    g_activeCamera = PLAYER_CAM;
    PC(A0) += 2;
    V0 = 0;
}

/* 8008A13C (th): the player back at the thread's saved place (+0x2C)
 * and facing (+0x36; +0x34 into 0x800A865C); on at once (2). */
void n_op_PlayerRestore2(void) {
    const u32 th = A0, pl = PLAYER_REC;
    GV(s32, pl + 0x18) = GV(s16, th + 0x2C);
    GV(s32, pl + 0x1C) = GV(s16, th + 0x2E);
    GV(s32, pl + 0x20) = GV(s16, th + 0x30);
    GV(u16, 0x800A865C) = GV(u16, th + 0x34);
    GV(u16, pl + 0x46) = GV(u16, th + 0x36);
    PC(th) += 2;
    V0 = 2;
}

/* 8008A278 (th): the view's two settings (0x800BB564, 0x800BB516) from
 * pc[1], pc[2]; on at once (2). */
void n_op_ViewSet(void) {
    const u32 th = A0;
    GV(u16, 0x800BB564) = ARG_U(PC(th), 1);
    GV(u16, 0x800BB516) = ARG_U(PC(th), 2);
    PC(th) += 6;
    V0 = 2;
}

static s32 op_find_actor(s32 id) { A0 = (u32)id; n_script_FindActor(); return (s32)V0; }

/* An offset (pc[a..a+2]) from actor e, turned by its facing: into out. */
static void op_actor_offset(u32 sp_rot, u32 sp_mat, u32 sp_out, u32 e, u32 pc, u32 a) {
    GS(u16, sp_rot + 4) = 0;
    GS(u16, sp_rot + 0) = 0;
    GS(u16, sp_rot + 2) = GV(u16, e + 0x1C6);
    GCALL2(0x8002AA68u, sp_rot, sp_mat);
    GS(u16, sp_rot + 0) = ARG_U(pc, a);
    GS(u16, sp_rot + 2) = ARG_U(pc, a + 1);
    GS(u16, sp_rot + 4) = ARG_U(pc, a + 2);
    GCALL3(0x8002A5B8u, sp_mat, sp_rot, sp_out);
}

/* 8008B5BC (th): for pc[6] frames, every 5th a hit effect (object pc[2]
 * at 0x800BB2E0, 80 bytes each) at actor pc[1]'s offset pc[3..5]. */
void n_op_ActorSparks(void) {
    FRAME(0x68);
    const u32 th = A0;
    const s16 st = STEP(th);
    if (st == 0) {
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = ARG_U(PC(th), 6);
    } else if (st != 1) {
        PC(th) += 0xE; V0 = 0; return;
    }
    if ((W(th, 0xA) - 1) % 5 == 0) {
        const s32 i = op_find_actor(ARG(PC(th), 1));
        if (i >= 0) {
            const u32 e = ENEMIES_A + (u32)i * 0x8C4;
            const u32 obj = 0x800BB2E0u + (u32)(s32)ARG(PC(th), 2) * 80;
            op_actor_offset(sp + 0x18, sp + 0x30, sp + 0x20, e, PC(th), 3);
            GV(s32, obj + 0x18) = GV(s32, e + 0x198) + GS(s32, sp + 0x20);
            GV(s32, obj + 0x1C) = GV(s32, e + 0x19C) + GS(s32, sp + 0x24);
            GV(s32, obj + 0x20) = GV(s32, e + 0x1A0) + GS(s32, sp + 0x28);
            GS(u32, sp + 0x10) = 0x1F;
            A0 = obj; A1 = e; A2 = 0; A3 = 0;
            n_fx_Hit();
        }
    }
    const u16 c = (u16)(W_U(th, 0xA) - 1);
    W_U(th, 0xA) = c;
    if ((s16)c > 0) { V0 = 1; return; }
    PC(th) += 0xE;
    V0 = 0;
}

/* 8008B794 (th): for pc[5] frames, every 10th debris (0x8009FE2C) at
 * actor pc[1]'s offset pc[2..4]. */
void n_op_ActorDebris(void) {
    FRAME(0x58);
    const u32 th = A0;
    const s16 st = STEP(th);
    if (st == 0) {
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = ARG_U(PC(th), 5);
    } else if (st != 1) {
        PC(th) += 0xC; V0 = 0; return;
    }
    if ((W(th, 0xA) - 1) % 10 == 0) {
        const s32 i = op_find_actor(ARG(PC(th), 1));
        if (i >= 0) {
            const u32 e = ENEMIES_A + (u32)i * 0x8C4;
            op_actor_offset(sp + 0x10, sp + 0x28, sp + 0x18, e, PC(th), 2);
            const s32 x = GS(s32, sp + 0x18) + GV(s32, e + 0x198);
            GS(s32, sp + 0x18) = x;
            const s32 y = GS(s32, sp + 0x1C) + GV(s32, e + 0x19C);
            GS(s32, sp + 0x1C) = y;
            const s32 z = GS(s32, sp + 0x20) + GV(s32, e + 0x1A0);
            GS(s32, sp + 0x20) = z;
            GCALL3(0x8009FE2Cu, (u32)x, (u32)y, (u32)z);
        }
    }
    const u16 c = (u16)(W_U(th, 0xA) - 1);
    W_U(th, 0xA) = c;
    if ((s16)c > 0) { V0 = 1; return; }
    PC(th) += 0xC;
    V0 = 0;
}

/* 8008B9AC (th): actor pc[1] flagged done (+0x320 | 1) and, by pc[2],
 * 0x10000 (1) or 0x4000 (else). */
void n_op_ActorFlags(void) {
    FRAME(0x20);
    const u32 th = A0;
    const s32 i = op_find_actor(ARG(PC(th), 1));
    if (i >= 0) {
        const u32 e = ENEMIES_A + (u32)i * 0x8C4;
        GV(u32, e + 0x320) |= 1;
        GV(u32, e + 0x320) |= ARG(PC(th), 2) == 1 ? 0x10000u : 0x4000u;
    }
    PC(th) += 6;
    V0 = 0;
}

/* 8008BA64 (th): actor pc[1] vanishes: shrinking (its height scale by
 * 0x400 a frame to 65), then flickering 21 frames (with sparks,
 * 0x8009FF90, from the 3rd to the 20th), then hidden. */
void n_op_ActorVanish(void) {
    FRAME(0x18);
    const u32 th = A0;
    switch (STEP(th)) {
    case 0: {
        const s32 i = op_find_actor(ARG(PC(th), 1));
        if (i < 0) break;
        W_U(th, 0xA) = (u16)i;
        W_U(th, 0xC) = 0;
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        V0 = 1;
        return;
    }
    case 1: {
        const u32 e = ENEMIES_A + (u32)(s32)W(th, 0xA) * 0x8C4;
        const s32 sc = GV(s32, e + 0x174);
        if (sc < 66) {
            GV(s32, e + 0x174) = 0x41;
            STEP_U(th) = (u16)(STEP_U(th) + 1);
        } else {
            GV(s32, e + 0x174) = sc - 0x400;
        }
        V0 = 1;
        return;
    }
    case 2: {
        const u32 e = ENEMIES_A + (u32)(s32)W(th, 0xA) * 0x8C4;
        const s32 c = W(th, 0xC);
        const u32 m = GV(u32, e + 0x8BC);
        GV(u8, e + 0x29) = (u8)(c & 1);
        GV(u16, m + 0xD4) = (u16)((c & 1) ^ 1);
        if ((u32)(c - 3) < 0x12u) GCALL1(0x8009FF90u, e);
        const u16 n = (u16)(W_U(th, 0xC) + 1);
        W_U(th, 0xC) = n;
        if (!((s16)n < 21)) STEP_U(th) = (u16)(STEP_U(th) + 1);
        V0 = 1;
        return;
    }
    case 3: {
        const u32 e = ENEMIES_A + (u32)(s32)W(th, 0xA) * 0x8C4;
        const u32 m = GV(u32, e + 0x8BC);
        GV(u8, e + 0x29) = 0;
        GV(u16, m + 0xD4) = 1;
        break;
    }
    }
    PC(th) += 4;
    V0 = 0;
}

/* 8008BE2C (th): actor pc[1] turns to face the camera's aim (from the
 * player) over 15 frames, if within 90 degrees; on at once (2). */
void n_op_ActorFaceCamera(void) {
    FRAME(0x20);
    const u32 th = A0;
    const s32 i = op_find_actor(ARG(PC(th), 1));
    if (i >= 0) {
        const u32 e = ENEMIES_A + (u32)i * 0x8C4;
        const s16 st = STEP(th);
        int turn = 0;
        if (st == 0) {
            const u32 pl = PLAYER_REC, t = CAM_TARGET;
            GV(u32, t + 0x18) = GV(u32, e + 0x198);
            GV(u32, t + 0x1C) = GV(u32, e + 0x19C);
            GV(u32, t + 0x20) = GV(u32, e + 0x1A0);
            A0 = GV(u32, pl + 0x18); A1 = GV(u32, pl + 0x1C); A2 = GV(u32, pl + 0x20);
            n_camera_AimAt();
            const u32 d = (u32)(GV(u16, 0x800BB4CA) - GV(u16, e + 0x1C6)) & 0xFFF;
            W_U(th, 0xE) = (u16)d;
            if (!((s32)d < 2048)) W_U(th, 0xE) = (u16)(d - 0x1000);
            if ((u16)(W_U(th, 0xE) + 0x1FF) < 0x3FF) {
                W_U(th, 0xA) = 0xF;
                STEP_U(th) = (u16)(STEP_U(th) + 1);
                turn = 1;
            }
        } else if (st == 1) {
            turn = 1;
        }
        if (turn) {
            const s32 q = W(th, 0xE) / W(th, 0xA);
            GV(u16, e + 0x1C6) = (u16)((GV(u16, e + 0x1C6) + (u32)q) & 0xFFF);
            const s32 q2 = W(th, 0xE) / W(th, 0xA);
            const u16 a = (u16)(W_U(th, 0xA) - 1);
            W_U(th, 0xA) = a;
            W_U(th, 0xE) = (u16)(W_U(th, 0xE) - (u32)q2);
            if ((s16)a > 0) { V0 = 1; return; }
        }
    }
    PC(th) += 4;
    V0 = 2;
}

/* 8008C118 (th): the camera walk with footsteps: one every 300 along the
 * way, the camera bobbing (0x800BB53C) with the step; when done, back
 * level with a last step. Returns the walk's result. */
void n_op_CameraWalkStep(void) {
    FRAME(0x28);
    const u32 th = A0;
    n_op_CameraMoveTurn();
    const u32 r = V0;
    if (r == 1) {
        const s32 dx = (s32)W(th, 0x12) - (s32)W(th, 0xC);
        const s32 dz = (s32)W(th, 0x14) - (s32)W(th, 0x10);
        s32 d = (s32)GCALL1(F_ISQRT, (u32)dx * (u32)dx + (u32)dz * (u32)dz);
        const s32 k = d / 300;
        if (W(th, 0x16) < k) {
            A0 = 6; A1 = 0; A2 = 0x7F; A3 = 0x7F;
            n_snd_Cue();
            W_U(th, 0x16) = (u16)(W_U(th, 0x16) + 1);
        }
        d -= k * 300;
        if (!(d < 200)) d = (300 - d) * 2;
        GV(s32, 0x800BB53C) = -0x640 - d;
    } else {
        GV(s32, 0x800BB53C) = -0x640;
        A0 = 6; A1 = 0; A2 = 0x7F; A3 = 0x7F;
        n_snd_Cue();
    }
    V0 = r;
}

/* 8008C24C (th): for pc[3] frames, every 10th a glow (0x800A05F4, kind
 * pc[1]) on actor pc[1]'s object. */
void n_op_ActorGlow(void) {
    FRAME(0x20);
    const u32 th = A0;
    const s16 st = STEP(th);
    if (st == 0) {
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = ARG_U(PC(th), 3);
    } else if (st != 1) {
        PC(th) += 8; V0 = 0; return;
    }
    if ((W(th, 0xA) - 1) % 10 == 0) {
        const s32 i = op_find_actor(ARG(PC(th), 1));
        if (i >= 0) {
            const u32 e = ENEMIES_A + (u32)i * 0x8C4;
            GCALL2(0x800A05F4u, e + 0x180, (u32)(s32)ARG(PC(th), 1));
        }
    }
    const u16 c = (u16)(W_U(th, 0xA) - 1);
    W_U(th, 0xA) = c;
    if ((s16)c > 0) { V0 = 1; return; }
    PC(th) += 8;
    V0 = 0;
}

/* 8008CE60 (th): a screen rectangle (0x800BB1E0) for pc[10] frames:
 * blend mode by pc[2] (2: half, 0/1 and 3 with a size), colour from
 * pc[1] / pc[7], place pc[3..4], size pc[5..6], moving by pc[8..9] a
 * frame. */
void n_op_ScreenRect(void) {
    const u32 th = A0, S = 0x800BB1E0u;
    const s16 st = STEP(th);
    if (st == 0) {
        const u32 pc = PC(th);
        const s32 mode = ARG(pc, 2);
        s32 m = mode;
        if (mode == 2) {
            GV(u16, S + 0xC8) = 2;
            m = 0;
            GV(u16, S + 0xC0) = 0x80;
            GV(u16, S + 0xC2) = 0x80;
        } else if (mode < 2) {
            if (mode >= 0) {
                GV(u16, S + 0xC0) = 0x100;
                GV(u16, S + 0xC2) = 0xC0;
                GV(u16, S + 0xC8) = 2;
            }
        } else if (mode == 3) {
            m = 1;
            GV(u16, S + 0xC0) = 0x100;
            GV(u16, S + 0xC2) = 0xC0;
            GV(u16, S + 0xC8) = 4;
        }
        GV(u32, S + 0xCC) = (u32)(s32)ARG(pc, 7) | ((u32)(s32)ARG(pc, 1) << 5) | ((u32)m << 7);
        GV(u16, S + 0xBC) = ARG_U(PC(th), 3);
        GV(u16, S + 0xBE) = ARG_U(PC(th), 4);
        GV(u16, S + 0xC4) = ARG_U(PC(th), 5);
        GV(u16, S + 0xC6) = ARG_U(PC(th), 6);
        STEP_U(th) = (u16)(STEP_U(th) + 1);
        W_U(th, 0xA) = ARG_U(PC(th), 0xA);
    } else if (st != 1) {
        PC(th) += 0x16; V0 = 0; return;
    }
    GV(u16, S + 0xBC) = (u16)(GV(u16, S + 0xBC) + ARG_U(PC(th), 8));
    GV(u32, S) |= 2;
    GV(u16, S + 0xBE) = (u16)(GV(u16, S + 0xBE) + ARG_U(PC(th), 9));
    const u16 c = (u16)(W_U(th, 0xA) - 1);
    W_U(th, 0xA) = c;
    if ((s16)c > 0) { V0 = 1; return; }
    PC(th) += 0x16;
    V0 = 0;
}

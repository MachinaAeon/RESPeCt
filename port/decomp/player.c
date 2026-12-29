/* Player control: decompiled to native C (TEST.BIN 0x800771AC, 0x800779DC,
 * 0x800785C0), with the PC port's FPS controls built in.
 *
 *   n_player_Update   per frame: control, heading, walking step, camera
 *   n_player_Control  pad input -> movement flags, speed, turn
 *   n_player_AimMode  aiming: reticle, firing per weapon
 *
 * Original behaviour for a digital pad or a DualShock; FPS mode when a
 * PlayStation Mouse is in port 2 (the PC port always provides one): the
 * mouse turns and tilts the view, left click fires, W/S move, A/D strafe,
 * sprint is Cross. This replaces the MIPS versions in src/mods (which the
 * DuckStation patch still uses). */
#include "game_vars.h"
#include "savegame.h"
#include "savestate.h"
#include <stdlib.h>

extern int16_t g_fps_pitch_limit;          /* port/src/rt.c, from resurv.ini */
void input_take_look(int *dx, int *dy);    /* port/src/sio.c: mouse motion since the last game frame */

#define SPEED_WALK  (-0x50)
#define SPEED_RUN   (-0x96)
#define SPEED_BACK  0x3C
#define RUN_LIMIT   (-0x8B)                 /* speeds below this use the run animation */
#define PAD_CROSS   0x40                    /* raw pad buffer [3] bit */

void n_player_AimMode(void);
void n_player_Control(void);

/* ------------------------------------------------------------ aiming */

#define RET_CENTRE_X 0xA0
#define RET_CENTRE_Y 0x78
#define RET_MIN_X    0x40
#define RET_MAX_X    0x100
#define RET_MIN_Y    0x10
#define RET_MAX_Y    0xDF

/* Reticle pushed past the right/left limit: clamp and turn the view. */
static void push_right(void) { g_reticleX = RET_MAX_X; D_800B4E01 = 0xFF; g_playerMoveFlags |= MOVE_TURN_RIGHT; }
static void push_left(void) { g_reticleX = RET_MIN_X; D_800B4E01 = 0; g_playerMoveFlags |= MOVE_TURN_LEFT; }

static void stick_moves_reticle(void) {
    s32 v = g_inputAxes[0];                 /* vertical */
    if (v >= 0xB1) {
        g_reticleY += (v - 0x80) / 10;
        if (g_reticleY > RET_MAX_Y) g_reticleY = RET_MAX_Y;
    } else if (v < 0x50) {
        g_reticleY -= (0x80 - v) / 10;
        if (g_reticleY < RET_MIN_Y) g_reticleY = RET_MIN_Y;
    }
    v = g_inputAxes[1];                     /* horizontal */
    if (v >= 0xB1) {
        g_reticleX += (v - 0x80) / 8;
        if (g_reticleX > RET_MAX_X) push_right();
    } else if (v < 0x50) {
        g_reticleX -= (0x80 - v) / 8;
        if (g_reticleX < RET_MIN_X) push_left();
    }
}

static void dpad_moves_reticle(void) {
    s32 b = g_buttons;
    if (b & BTN_RIGHT) { g_reticleX += 8; if (g_reticleX > RET_MAX_X) push_right(); }
    if (b & BTN_LEFT) { g_reticleX -= 8; if (g_reticleX < RET_MIN_X) push_left(); }
    if (b & BTN_DOWN) { g_reticleY += 8; if (g_reticleY > RET_MAX_Y) g_reticleY = RET_MAX_Y; }
    if (b & BTN_UP) { g_reticleY -= 8; if (g_reticleY < RET_MIN_Y) g_reticleY = RET_MIN_Y; }
}

static void draw_reticle(void) {
    s32 x = (u16)g_reticleX, y = (u16)g_reticleY;
    D_800B3E28[4] = (s16)(x - 0xA2);  D_800B3E28[5] = (s16)(y - 0x7A);
    D_800B3E28[6] = (s16)(x - 0x9E);  D_800B3E28[7] = (s16)(y - 0x7A);
    D_800B3E28[8] = (s16)(x - 0xA2);  D_800B3E28[9] = (s16)(y - 0x76);
    D_800B3E28[10] = (s16)(x - 0x9E); D_800B3E28[11] = (s16)(y - 0x76);
    D_800BBB98[2] = (s16)(x - 0xA8);
    D_800BBB98[3] = (s16)(y - 0x80);
}

static s32 shot_allowed(u16 cooldown) { return !(cooldown & 0x8000) || (D_800AFCB0 & 8); }

#define WEAPON_HOLD_A 13
#define WEAPON_HOLD_B 14

void n_player_AimMode(void) {
    if (!(g_buttonsPrev & BTN_AIM)) {       /* just started aiming */
        g_reticleX = RET_CENTRE_X;
        g_reticleY = RET_CENTRE_Y;
    }
    D_800A0CB8 = 1;

    if (g_padTypeBit == 0x400000) {          /* DualShock, analog mode */
        if (D_80062DF4 != 3) stick_moves_reticle();
        dpad_moves_reticle();
    } else if (g_padTypeBit == 0x80000) {    /* digital pad */
        dpad_moves_reticle();
    }
    draw_reticle();

    u16 cooldown = g_fireCooldown;
    if (cooldown & 0x7FFF) {
        g_fireCooldown = (u16)(cooldown - 2);
        return;
    }
    s32 fire = g_buttons & BTN_FIRE, fire_prev = g_buttonsPrev & BTN_FIRE;
    switch (GV(s16, g_currentWeaponAddr)) {
    case WEAPON_HOLD_A:
        if (!fire) {
            g_weaponState = 8;
        } else if (!fire_prev) {
            if (shot_allowed(cooldown)) { g_fireRequest = 1; g_weaponState = 9; }
        } else if (g_weaponState == 4 && shot_allowed(cooldown)) {
            g_fireRequest = 1;
        }
        break;
    case WEAPON_HOLD_B:
        if (fire && !fire_prev) {
            g_weaponState = g_weaponState == 6 ? 7 : 1;
        } else if (g_weaponState == 4) {
            if (fire && shot_allowed(cooldown)) {
                g_fireRequest = 1;
            } else {
                GCALL4(F_SOUND_CUE, 1, 3, 0x7F, 0x7F);
                g_weaponState = 5;
            }
        }
        break;
    default:
        if (fire && !fire_prev && shot_allowed(cooldown)) {
            s32 x = (u16)g_reticleX, y = (u16)g_reticleY;
            g_fireRequest = 1;
            g_weaponState = 0;
            GCALL4(F_FIRE_AT_SCREEN, y - 0x80, cooldown, x - 0x9E, x - 0xA2);
        }
        break;
    }
}

/* ------------------------------------------------------------ control */

/* Switching between running and not running restarts the animation. */
static void track_run_change(void) {
    if ((D_800B4DFC < RUN_LIMIT) != (g_playerMoveSpeed < RUN_LIMIT)) D_800B4DE4 = 0;
    D_800B4DFC = (s16)g_playerMoveSpeed;
}

/* Releasing aim while one of the hold-to-fire weapons is charged. */
static void aim_released_with_charge(void) {
    u16 w = (u16)GV(s16, g_currentWeaponAddr);
    if ((u16)(w - 13) < 2 && (g_buttonsPrev & BTN_AIM) && g_weaponState == 4) {
        if ((s16)w == 14) {
            GCALL4(F_SOUND_CUE, 1, 3, 0x7F, 0x7F);
            g_weaponState = 5;
        } else {
            g_weaponState = 8;
        }
    }
}

/* Digital pad; also runs after the analog stick on a DualShock. */
static void digital_section(void) {
    if (!(g_playerMoveFlags & MOVE_AIM)) {
        if (g_buttons & BTN_AIM) {
            n_player_AimMode();
        } else {
            aim_released_with_charge();
            if (!(g_playerMoveFlags & (MOVE_TURN_RIGHT | MOVE_TURN_LEFT))) {
                if (g_buttons & BTN_RIGHT) { g_playerMoveFlags |= MOVE_TURN_RIGHT; D_800B4E01 = 0xFF; }
                else if (g_buttons & BTN_LEFT) { g_playerMoveFlags |= MOVE_TURN_LEFT; D_800B4E01 = 0; }
            }
            u16 cooldown = g_fireCooldown;
            if (cooldown & 0x7FFF) {
                g_fireCooldown = (u16)(cooldown - 2);
                g_playerMoveFlags &= ~(MOVE_FWD | MOVE_BACK);
            }
            if (!(g_playerMoveFlags & (MOVE_FWD | MOVE_BACK))) {
                g_playerMoveFlags |= MOVE_WALK;
                g_playerMoveSpeed = SPEED_WALK;
                if (g_buttons & BTN_UP) {
                    g_playerMoveFlags |= MOVE_FWD;
                    if (g_buttons & BTN_RUN) g_playerMoveSpeed = SPEED_RUN;
                }
                if (g_buttons & BTN_DOWN) {
                    g_playerMoveSpeed = SPEED_BACK;
                    g_playerMoveFlags |= MOVE_BACK;
                }
            }
        }
    }
    if ((g_buttons & BTN_QUICKSEARCH) && !(g_buttonsPrev & BTN_QUICKSEARCH)) {
        D_800A8670 = 0;
        D_800A85B8 |= 0x100;
    }
    track_run_change();
}

static void dualshock_section(void) {
    if (g_buttons & BTN_AIM) {
        g_playerMoveFlags |= MOVE_AIM;
        n_player_AimMode();
        return;
    }
    g_playerMoveFlags |= MOVE_WALK;
    g_playerStick = (s32)GCALL1(F_PAD_GET_AXES, 0);
    u8 v = (u8)g_playerStick;               /* forward / back */
    if (v >= 0xB1) {
        g_playerMoveSpeed = SPEED_BACK;
        g_playerMoveFlags |= MOVE_BACK;
    } else if (v < 0x50) {
        g_playerMoveFlags |= MOVE_FWD;
        g_playerMoveSpeed = v - 0x96;
    }
    v = D_800B4E01;                          /* turn */
    if (v >= 0xB1) g_playerMoveFlags |= MOVE_TURN_RIGHT;
    else if (v < 0x50) g_playerMoveFlags |= MOVE_TURN_LEFT;
}

/* RT_PAD_LOOK=1: turn by the pad buffer's last vblank of motion, as the
 * original build does, so comparison runs with recorded mouse motion match
 * it (tools/eq sets it). */
static int pad_look(void) {
    static int v = -1;
    if (v < 0) v = getenv("RT_PAD_LOOK") != NULL;
    return v;
}

static s32 fps_pitch;                       /* this frame's look up/down (fps_section) */

/* FPS mode: digital pad in port 1 and a PlayStation Mouse in port 2. */
static s32 fps_active(void) {
    if (D_80062DF4 == 3) return 0;           /* the title's demo: its recording is of the original controls (it couldn't shoot) */
    return g_padTypeBit == 0x80000 && (g_padState2 & PADSTATE_TYPE_MASK) == PADTYPE_MOUSE;
}

static void fps_section(void) {
    const u8 *m = gp(g_padBuf2Addr);        /* mouse receive buffer */
    const u8 *p = gp(g_padBuf1Addr);        /* pad receive buffer */
    s32 ok = m[0] == 0;
    s32 b = g_buttons;
    s32 sprint = p[0] == 0 && !(p[3] & PAD_CROSS);

    /* Only the mouse fires; Cross is sprint. A held click stays in
     * g_buttons for the frame, so it counts once. */
    b &= ~BTN_FIRE;
    if (ok && !(m[3] & MOUSE_LEFT)) b |= BTN_FIRE;

    /* the mouse's whole motion since the last game frame (the PC side
     * scales it by sensitivity), not the pad buffer's last vblank */
    int dx, dy;
    input_take_look(&dx, &dy);
    if (pad_look()) { dx = (s8)m[4]; dy = (s8)m[5]; }   /* RT_PAD_LOOK: the old way, for comparisons */
    g_playerYawVel = (s16)(ok ? dx : 0);
    fps_pitch = ok ? dy : 0;

    /* W forward (sprint with Shift), S back, A/D alone strafe; player_Update
     * turns the step for strafes and diagonals. */
    g_playerMoveFlags |= MOVE_WALK;
    g_playerMoveSpeed = SPEED_WALK;
    if (b & BTN_UP) {
        g_playerMoveFlags |= MOVE_FWD;
        if (sprint) g_playerMoveSpeed = SPEED_RUN;
    } else if (b & BTN_DOWN) {
        g_playerMoveFlags |= MOVE_BACK;
        g_playerMoveSpeed = SPEED_BACK;
    } else if (b & (BTN_LEFT | BTN_RIGHT)) {
        g_playerMoveFlags |= MOVE_FWD;
    }

    /* Crosshair always centred; the aim code draws it and fires. It would
     * move the reticle with the d-pad (WASD), so hide those from it. */
    g_reticleX = RET_CENTRE_X;
    g_reticleY = RET_CENTRE_Y;
    g_buttons = b & ~(BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
    n_player_AimMode();
    g_buttons = b;

    /* quick search (right click by default), as digital_section has it */
    if ((g_buttons & BTN_QUICKSEARCH) && !(g_buttonsPrev & BTN_QUICKSEARCH)) {
        D_800A8670 = 0;
        D_800A85B8 |= 0x100;
    }
    track_run_change();
}

int port_light_gun(void);                   /* port/src/sio.c */
/* Area-specific rule: forward/back blocked here and the heading pinned. */
static s32 movement_locked_area(void) {
    return D_800BB19C != 3 && D_800A866C == 2 && D_800B3F08 == 0xC &&
           GCALL2(F_AREA_CHECK, D_80062F60_ADDR, 0xF5) == 0;
}

static void update_turn_speed(void) {
    if (g_playerMoveFlags & (MOVE_TURN_RIGHT | MOVE_TURN_LEFT)) {
        s32 a = D_800B4E01 - 0x80;
        if (a < 0) a = -a;
        a >>= 1;
        if (!(g_playerMoveFlags & MOVE_TURN_RIGHT)) a = -a;
        s32 q = (s16)((s16)a * 7 / 10);
        g_playerYawVel = (s16)(q * g_playerTurnRamp / 10);
        if (g_playerTurnRamp < 10) g_playerTurnRamp++;
    } else if (g_playerYawVel >= 7) {
        g_playerYawVel = 6;
    } else if (g_playerYawVel < -6) {
        g_playerYawVel = -6;
    } else if (g_playerYawVel > 0) {
        g_playerYawVel--;
    } else if (g_playerYawVel < 0) {
        g_playerYawVel++;
    } else {
        g_playerTurnRamp = 0;
    }
    /* Reversing direction stops the turn at once. */
    if ((D_800B4DFE > 0 && g_playerYawVel < 0) || (D_800B4DFE < 0 && g_playerYawVel > 0)) {
        g_playerYawVel = 0;
        g_playerTurnRamp = 0;
    }
    D_800B4DFE = g_playerYawVel;
}

#define GUN_TRIGGER 0x20                    /* g_gunButtons */
#define GUN_A       0x800                   /* g_buttons, through the configuration */
#define GUN_B       0x40
#define g_gunButtons GV(u32, 0x80062DC4)
#define g_gunShotPhase GV(u8, 0x80062E2C)   /* KERNEL 0x800110D8: 0 waiting for the trigger */
#define g_gunShotRead  GV(u8, 0x80062E40)   /* a shot's position has been read */

/* GunCon (the original's, which the NA build never reaches; the port's
 * light gun does): A turns left, B right (both held: the one pressed
 * last, or the turn kept); the trigger pulled with the gun off screen
 * walks (field_input.c times running and stepping back). turn: the turn
 * flags of the frame before. */
int port_gun_move(void);                    /* port/src/sio.c: keys or d-pad, 0 unless that setting */
#define GK_UP    0x0010                     /* (PS1 button bits) */
#define GK_RIGHT 0x0020
#define GK_DOWN  0x0040
#define GK_LEFT  0x0080
#define GK_STRAFE 0x0100                    /* (L2's bit) held: left and right strafe */
#define GK_RUN   0x4000                     /* Cross: sprint */
static s32 gun_strafe;                      /* the step's heading offset while strafing (n_player_Update); 0: none */

/* The port's light gun with movement (#26): the keys or d-pad walk (sprint
 * runs) and turn while the gun aims and fires, which the GunCon alone
 * can't do. 1 if they moved or turned. */
static s32 gun_keys(u32 *f) {
    u32 k = (u32)port_gun_move();
    gun_strafe = 0;
    if (!(k & (GK_UP | GK_DOWN | GK_LEFT | GK_RIGHT))) return 0;
    if ((k & GK_STRAFE) && (k & (GK_LEFT | GK_RIGHT))) {   /* as the first-person mode's A and D (fps_step_turn) */
        s32 side = k & GK_RIGHT ? 0x200 : -0x200;
        *f |= MOVE_WALK;
        if (k & GK_DOWN) { *f |= MOVE_BACK; g_playerMoveSpeed = SPEED_BACK; gun_strafe = -side; }
        else {
            *f |= MOVE_FWD;
            g_playerMoveSpeed = (k & GK_RUN) ? SPEED_RUN : SPEED_WALK;
            gun_strafe = k & GK_UP ? side : side * 2;
        }
        return 1;
    }
    if (k & GK_RIGHT) { *f |= MOVE_TURN_RIGHT; D_800B4E01 = 0xFF; }
    else if (k & GK_LEFT) { *f |= MOVE_TURN_LEFT; D_800B4E01 = 0; }
    if (k & GK_UP) { *f |= MOVE_WALK | MOVE_FWD; g_playerMoveSpeed = (k & GK_RUN) ? SPEED_RUN : SPEED_WALK; }
    else if (k & GK_DOWN) { *f |= MOVE_WALK | MOVE_BACK; g_playerMoveSpeed = SPEED_BACK; }
    return 1;
}

static void guncon_section(u32 turn) {
    {   u32 f = g_playerMoveFlags & ~(MOVE_TURN_RIGHT | MOVE_TURN_LEFT);
        if (gun_keys(&f)) { g_playerMoveFlags = f; return; } }
    u32 ab = g_buttons & (GUN_A | GUN_B);
    u32 f = g_playerMoveFlags & ~(MOVE_TURN_RIGHT | MOVE_TURN_LEFT);
    if (ab == GUN_A) f |= MOVE_TURN_LEFT;
    else if (ab == GUN_B) f |= MOVE_TURN_RIGHT;
    else if (ab) {
        if ((g_buttons & GUN_A) && !(g_buttonsPrev & GUN_A)) f |= MOVE_TURN_LEFT;
        else if ((g_buttons & GUN_B) && !(g_buttonsPrev & GUN_B)) f |= MOVE_TURN_RIGHT;
        else f |= turn;
    }
    g_playerMoveFlags = f;
    if (f & MOVE_TURN_LEFT) D_800B4E01 = 0;
    if (f & MOVE_TURN_RIGHT) D_800B4E01 = 0xFF;
    if (!g_gunShotRead && g_gunShotPhase) return;
    if (g_reticleX >= 0 && g_reticleY >= 0) return;
    g_playerMoveFlags |= MOVE_WALK;
    if ((g_gunButtons & GUN_TRIGGER) && D_80062DEC && g_weaponState < 4) g_playerMoveFlags |= MOVE_FWD;
}

void n_player_Control(void) {
    s32 fps = fps_active();
    u32 turn = g_playerMoveFlags & (MOVE_TURN_RIGHT | MOVE_TURN_LEFT);
    g_playerMoveFlags = 0;
    GCALL0(F_CONTROL_PRE);
    switch (g_padTypeBit) {
    case 0x200000:                           /* GunCon */
        if (D_80062DEC) guncon_section(turn);
        break;
    case 0x400000:                           /* DualShock, analog mode */
        if (D_80062DEC) {
            dualshock_section();
            if (D_80062DEC) digital_section();
        }
        break;
    case 0x80000:                            /* digital pad */
        if (D_80062DEC) {
            if (fps) fps_section();
            else digital_section();
        } else if (fps) {
            g_playerYawVel = 0;              /* no control (e.g. cutscene) */
            int dx, dy;
            input_take_look(&dx, &dy);       /* motion meanwhile doesn't turn you afterwards */
            fps_pitch = 0;
        }
        break;
    }
    if (movement_locked_area()) g_playerMoveFlags &= ~(MOVE_FWD | MOVE_BACK);
    if (fps) {
        g_playerTurnRamp = 0;                /* the mouse sets the turn directly */
        D_800B4DFE = g_playerYawVel;
    } else {
        update_turn_speed();
    }
}

/* ------------------------------------------------------------ update */

/* Move the player by step (a game address) through collision: if clear add
 * it, otherwise move_Collide put the corrected position in step x/z. */
static void apply_step(u32 step) {
    s32 *s = gp(step);
    if (GCALL3(F_MOVE_COLLIDE, PLAYER_POS_ADDR, step, 0) == 0) {
        PLAYER_POS[0] += s[0];
        PLAYER_POS[2] += s[2];
    } else {
        PLAYER_POS[0] = s[0];
        PLAYER_POS[2] = s[2];
    }
}

/* The walking step along rot (a game address of a rotation vector): step at
 * the move speed, advance the walk/run/backstep animation (bob and
 * footsteps), add the animation's offset, move through collision. */
static void move_step(u32 rot) {
    GameStack gs;
    u32 frame = gstack_alloc(&gs, 32);
    u32 step = frame, adjust = frame + 16;
    s32 *st = gp(step), *ad = gp(adjust);

    GCALL0(F_MOVE_PRE);
    GCALL3(F_ROT_STEP, rot, step, g_playerMoveSpeed);
    {   /* the port's modifier (settings, Game & cheats): the player's speed,
         * percent. Only the step: the speed itself stays as it is for the
         * enemies that listen for running, and the game's sums hold no more
         * than 256 of it (twice the run went backwards). */
        extern int g_mod_player_speed;
        if (g_mod_player_speed != 100)
            for (int k = 0; k < 3; k++) st[k] = st[k] * g_mod_player_speed / 100;
    }

    const s16 *tbl = gp(D_800B4DE4);
    s32 i = D_800B4DE8;
    D_800B4DE8 = i + 1;
    D_800A8634 = tbl[i] - 0x640;
    if (tbl[i + 1] == -1) {                  /* end of the animation cycle */
        D_800B4DE8 = 0;
        if (g_playerMoveSpeed < 0) D_800B4DF8 = (s16)(D_800B4DF8 < 3 ? D_800B4DF8 + 1 : 0x64);
        GCALL0(F_STEP_SOUND);
    }
    GCALL2(F_ANIM_OFFSET, adjust, step);
    st[0] += ad[0];
    st[1] += ad[1];
    st[2] += ad[2];
    apply_step(step);

    GCALL0(F_MOVE_POST);
    GCALL0(F_MOVE_ANIM_END);
    if (D_800A865C) GCALL0(F_PITCH_LEVEL);
    gstack_free(&gs);
}

/* FPS: heading offset for the step from the held direction keys
 * (positive = right; a back step moves against its heading). */
static s32 fps_step_turn(void) {
    s32 b = g_buttons;
    s32 side = b & BTN_RIGHT ? 0x200 : b & BTN_LEFT ? -0x200 : 0;
    if (g_playerMoveFlags & MOVE_BACK) return -side;
    if (b & BTN_UP) return side;
    return side * 2;                         /* pure strafe */
}

static s32 qs_pressed;                      /* quick search started by the key */
static s32 qt_left;                         /* quick turn: frames of it left */
static s32 qt_held;                         /* run was held last frame */

void decomp_state(StateIO *io) {
    ss_module(io, "decomp");
    SS(io, qs_pressed);
    SS(io, qt_left);
    SS(io, qt_held);
}

/* Quick turn (port; the quick_turn setting): run pressed while stepping
 * back, or both pressed together, turns you around, as in Resident Evil 3:
 * half a turn in QT_FRAMES frames, standing still meanwhile. Run already
 * held when back is pressed doesn't (a step back while sprinting in a
 * fight). With the light gun (quick_turn_gun): Move while aiming's keys. */
#define QT_FRAMES 8
int port_quick_turn(void);                  /* port/src/sio.c */
static void quick_turn_check(void) {
    if (D_80062DF4 == 3) return;             /* the demo's recording knows no quick turn */
    /* run: the pad's run button; with the mouse and keys (fps_section)
     * sprint, the pad's Cross, which the game's buttons don't carry */
    s32 run, back;
    u32 gk = (u32)port_gun_move();
    if (gk) { run = (gk & GK_RUN) != 0; back = (gk & GK_DOWN) != 0; }
    else {
        if (fps_active()) { const u8 *p = gp(g_padBuf1Addr); run = p[0] == 0 && !(p[3] & PAD_CROSS); }
        else run = (g_buttons & BTN_RUN) != 0;
        back = (g_buttons & BTN_DOWN) || (g_playerMoveFlags & MOVE_BACK);   /* (the analog stick sets only the flag) */
    }
    if (gk ? (gk & GK_UP) != 0 : (g_buttons & BTN_UP) != 0) back = 0;   /* (forward pressed with it, going from one to the other) */
    if (run && !qt_held && back && !qt_left && port_quick_turn() && D_80062DEC && !(g_playerMoveFlags & MOVE_AIM)) qt_left = QT_FRAMES;
    qt_held = run;
}

void port_weapon_frame(void);                /* cheats.c */

void n_player_Update(void) {
    port_weapon_frame();
    if (g_playerFrozen && fps_active()) {
        int dx, dy;
        input_take_look(&dx, &dy);           /* frozen: motion meanwhile doesn't turn you afterwards */
    }
    if (!g_playerFrozen) {
        n_player_Control();
        quick_turn_check();
        if (qt_left) {                       /* turning round: no walking or turning of your own */
            g_playerMoveFlags &= ~(MOVE_FWD | MOVE_BACK | MOVE_TURN_LEFT | MOVE_TURN_RIGHT | MOVE_WALK);
            g_playerYawVel = 0;
            D_800B4DFE = 0;
            g_playerTurnRamp = 0;
        }
        s32 fps = fps_active() && D_80062DEC;
        s32 pitch = D_800A865C;
        if (fps) {
            /* mouse Y tilts the view (mouse down = look down) */
            s32 limit = g_fps_pitch_limit;
            pitch += fps_pitch;
            fps_pitch = 0;
            if (pitch > limit) pitch = limit;
            else if (pitch < -limit) pitch = -limit;
            D_800A865C = (s16)pitch;
        }

        s32 since = D_800B4DF0 < 0 ? -D_800B4DF0 : D_800B4DF0;
        if (D_800A12E8 == 0 || (D_800A85B8 == 0 && D_800A865C != 0 && since >= 0x1F4))
            GCALL0(F_PITCH_LEVEL);

        s16 yv = g_playerYawVel;
        if (yv) {
            PLAYER_YAW = (s16)(PLAYER_YAW + yv);
            if (D_800A865C) {
                D_800B4DF0 += yv;
                if (*(s16 *)gp(D_800B4DEC + 0x31E) <= 0) GCALL0(F_PITCH_LEVEL);
            }
        }
        if (qt_left) {
            qt_left--;
            PLAYER_YAW = (s16)(PLAYER_YAW + 0x800 / QT_FRAMES);
        }
        PLAYER_YAW &= 0xFFF;

        /* The game turns the view onto a target when your shot hits one
         * (and in a few other cases) through the quick-search turn. A
         * pressed quick search starts with a request (0x100); in FPS mode
         * turns that didn't are cancelled, so the aim stays yours. */
        if (D_800A85B8 & 0x100) qs_pressed = 1;
        else if (D_800A85B8 == 0) qs_pressed = 0;
        if (fps && D_800A85B8 && !qs_pressed) D_800A85B8 = 0;
        if (D_800A85B8) GCALL1(F_QUICK_SEARCH, D_800A85B8);
        GCALL0(F_UPDATE_PRE);

        if (g_playerMoveFlags & MOVE_WALK) {
            if (!D_800B4DE4) {
                D_800B4DE8 = 0;
                D_800B4DE4 = g_playerMoveSpeed > 0 ? ANIM_BACK : g_playerMoveSpeed >= RUN_LIMIT ? ANIM_WALK : ANIM_RUN;
            }
            if (D_800B6084) {
                GCALL0(F_MOVE_ANIM_END);
            } else if (g_playerMoveFlags & (MOVE_FWD | MOVE_BACK)) {
                s32 gst = port_gun_move() ? gun_strafe : 0;   /* the light gun's strafe (gun_keys) */
                if (fps || gst) {            /* strafe / diagonal: a turned copy of the heading */
                    GameStack gs;
                    u32 rot = gstack_alloc(&gs, 8);
                    s16 *r = gp(rot);
                    r[0] = PLAYER_ROT[0];
                    r[1] = (s16)(PLAYER_ROT[1] + (fps ? fps_step_turn() : gst));
                    r[2] = PLAYER_ROT[2];
                    r[3] = 0;
                    move_step(rot);
                    gstack_free(&gs);
                } else {
                    move_step(PLAYER_ROT_ADDR);
                }
            } else {
                D_800B4DE4 = 0;
                D_800B4DF8 = 0;
            }
        } else {
            D_800B4DF8 = 0;
            D_800B4DE4 = 0;
        }

        if (g_playerMoveFlags & MOVE_FWD) GCALL0(F_TRIGGERS);

        /* keep the mouse pitch, except while quick search turns the view */
        if (fps && !D_800A85B8) D_800A865C = (s16)pitch;
    }

    /* heading kept between 0x400 and 0x800: the port keeps that only for
     * the light gun, which points anywhere on the screen; aimed any other
     * way the Hunter that comes round from beyond it couldn't be shot */
    if (movement_locked_area() && port_light_gun()) {
        if (PLAYER_YAW < 0x401) PLAYER_YAW = 0x400;
        else if (PLAYER_YAW >= 0x800) PLAYER_YAW = 0x800;
    }

    GCALL2(F_OBJ_MATRIX, g_player, 0);
    GCALL2(F_OBJ_MATRIX, CAMERA_OBJ, 0);
    GCALL2(F_UPDATE_TAIL1, D_800BB790_ADDR, 0);
    GCALL1(F_UPDATE_TAIL2, D_800B3EE8_ADDR);
}

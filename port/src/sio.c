/* SIO0: the controller/memory card port, for code that talks to pads
 * directly (libpad) rather than through the BIOS. Port 1 answers as a
 * digital pad, port 2 as a PlayStation Mouse when one is enabled. Memory
 * cards don't answer here (saves go through the BIOS card functions). */
#include <stdlib.h>
#include <stdio.h>
#include "rt.h"
#include "savestate.h"
#include "config.h"

InputState g_input;

/* FPS turning takes the mouse's motion once per game frame, all of it. The
 * pad buffer the game would read it from is refilled at every vblank, so at
 * 30 frames a second every other vblank's motion was overwritten before
 * the game saw it: half of every movement lost, unevenly. */
void input_take_look(int *dx, int *dy) {
    plat_poll_look();                       /* up to the moment the game takes it */
    *dx = g_input.look_dx;
    *dy = g_input.look_dy;
    g_input.look_dx = g_input.look_dy = 0;
}

/* Vibration (kernel_input.c): the game's DualShock vibrations, timed in its
 * vertical blanks as the game times them (pad_VibrationTick), for the PC's
 * controller (plat_rumble). Motor 0 is the DualShock's small one (on or off),
 * motor 1 the large one (a level). */
static struct { uint32_t frames; int level; } rum[2];

void port_rumble_start(int motor, uint32_t frames, int level) {
    int m = motor != 0;
    rum[m].frames = frames;
    rum[m].level = level;
    plat_rumble(m, level);
}

void port_rumble_stop(int motor) {
    int m = motor != 0;
    if (!rum[m].level) return;
    rum[m].level = 0;
    plat_rumble(m, 0);
}

void port_rumble_tick(void) {
    for (int m = 0; m < 2; m++) {
        if (!rum[m].level || rum[m].frames == 0xFFFF) continue;   /* 0xFFFF: until stopped */
        if (rum[m].frames) rum[m].frames--;
        else port_rumble_stop(m);
    }
}

/* Light gun: a GunCon's answer. It gives the beam's position as the TV
 * timed it (X in 8 MHz dots from the line's start, Y in lines), which the
 * game turns into its picture's pixels (KERNEL 0x800110D8 and 0x800113B4):
 * x = X * 320 / 375 - 64 - calibration + offset, y = Y - 16 - calibration +
 * offset. So the point asked for is turned back into the X and Y that give
 * it. Off screen, the gun sees no picture: 0, 0. The game reads the
 * point a few frames after the trigger (the shot's step, 0x80062E2C:
 * 0 waiting for it); the point the trigger was pulled at is kept until
 * then, or a moving cursor's shot would land ahead of it. */
#define GUN_CAL_X  0x80062E18u
#define GUN_CAL_Y  0x80062E1Au
#define GUN_OFS_X  0x80062DACu
#define GUN_OFS_Y  0x80062DAEu
#define GUN_SHOT   0x80062E2Cu

int port_light_gun(void) { return g_input.gun; }
int port_gun_move(void) { return g_input.gun ? g_input.gun_move : 0; }
int port_skip_cutscenes(void) { return g_cfg.skip_cutscenes; }          /* script_runner.c */
int port_quick_turn(void) { return g_cfg.quick_turn && (!g_input.gun || g_cfg.quick_turn_gun); }  /* player.c (the light gun: its own setting) */   /* player.c: guncon_section */

static int gun_x_seen(uint32_t raw) { return (int)(((uint64_t)(raw * 320u) * 0x057619F1u) >> 35); }

void input_guncon(uint8_t out[8]) {
    uint16_t b = 0xFFFF;
    if (g_input.gun_trigger) b &= ~0x2000;
    if (g_input.gun_a) b &= ~0x0008;
    if (g_input.gun_b) b &= ~0x4000;
    static int px, py;
    if (MEM_R8(GUN_SHOT) == 0) { px = g_input.gun_x; py = g_input.gun_y; }
    uint32_t x = 0, y = 0;
    if (px >= 0 && py >= 0) {
        int want = px + 64 + (int16_t)MEM_R16(GUN_CAL_X) - (int16_t)MEM_R16(GUN_OFS_X);
        int wy = py + 16 + (int16_t)MEM_R16(GUN_CAL_Y) - (int16_t)MEM_R16(GUN_OFS_Y);
        if (want > 0 && wy > 0) {
            x = (uint32_t)want * 375 / 320;
            while (gun_x_seen(x) < want) x++;
            y = (uint32_t)wy;
        }
    }
    uint8_t r[8] = {0x63, 0x5A, (uint8_t)b, (uint8_t)(b >> 8), (uint8_t)x, (uint8_t)(x >> 8), (uint8_t)y, (uint8_t)(y >> 8)};
    memcpy(out, r, 8);
}

static struct {
    uint8_t rx[8];
    int rxn;
    uint16_t ctrl, mode, baud;
    int irq;
    int ack_level;
    int step;                  /* byte index in the current exchange */
    int device;                /* 0 none, 1 pad, 2 mouse, 3 GunCon, -1 not answering */
    int32_t ack_delay;
    uint8_t reply[8];
    int replyn;
} s;

static uint8_t gun[8];         /* the GunCon's answer after its first byte */

static void reset_exchange(void) { s.step = 0; s.device = 0; }

static void exchange(uint8_t tx) {
    uint8_t out = 0xFF;
    int ack = 0;
    int port = (s.ctrl >> 13) & 1;
    if (!(s.ctrl & 2)) { s.rx[s.rxn < 8 ? s.rxn++ : 7] = 0xFF; return; }
    if (s.step == 0) {
        if (tx == 0x01) {
            if (port == 0) s.device = 1;
            else s.device = g_input.mouse_present ? 2 : -1;
            if (port != 0 && getenv("RT_PAD2")) {   /* LOCAL TEST HOOK: a digital pad in port 2; RT_PAD2=frame:mask,frame:mask (hex), each from its frame on */
                extern uint32_t g_frame;
                unsigned held = 0, f, m; const char *q = getenv("RT_PAD2");
                while (q && sscanf(q, "%u:%x", &f, &m) == 2) { if (g_frame >= f) held = m; q = strchr(q, ','); if (q) q++; }
                uint16_t b = (uint16_t)~held;
                uint8_t r[5] = {0xFF, 0x41, 0x5A, (uint8_t)b, (uint8_t)(b >> 8)};
                memcpy(s.reply, r, 5); s.replyn = 5; s.device = 4; ack = 1;
            }
        } else {
            s.device = -1;                          /* memory card (0x81): absent */
        }
        if (s.device > 0 && s.device != 4) {
            ack = 1;
            if (s.device == 1 && g_input.gun) {
                s.device = 3;                       /* a GunCon: its answer is longer than reply */
                s.reply[0] = 0xFF;
                input_guncon(gun);
                s.replyn = 9;
            } else if (s.device == 1 && getenv("RT_DUALSHOCK")) {   /* LOCAL TEST HOOK: a DualShock in analog mode, sticks centred */
                uint16_t b = (uint16_t)~g_input.buttons;
                uint8_t r[8] = {0x73, 0x5A, (uint8_t)b, (uint8_t)(b >> 8), 0x80, 0x80, 0x80, 0x80};
                s.device = 3;                       /* the long answer, as the GunCon's */
                s.reply[0] = 0xFF;
                memcpy(gun, r, 8);
                s.replyn = 9;
            } else if (s.device == 1) {
                uint16_t b = (uint16_t)~g_input.buttons;
                uint8_t r[5] = {0xFF, 0x41, 0x5A, (uint8_t)b, (uint8_t)(b >> 8)};
                memcpy(s.reply, r, 5);
                s.replyn = 5;
            } else {
                uint16_t b = 0xFFFF;
                if (g_input.mouse_left) b &= ~0x0800;
                if (g_input.mouse_right) b &= ~0x0400;
                int dx = g_input.mouse_dx, dy = g_input.mouse_dy;
                dx = dx < -128 ? -128 : dx > 127 ? 127 : dx;
                dy = dy < -128 ? -128 : dy > 127 ? 127 : dy;
                g_input.mouse_dx -= dx;
                g_input.mouse_dy -= dy;
                uint8_t r[7] = {0xFF, 0x12, 0x5A, (uint8_t)b, (uint8_t)(b >> 8), (uint8_t)dx, (uint8_t)dy};
                memcpy(s.reply, r, 7);
                s.replyn = 7;
            }
        }
    } else if (s.device > 0) {
        ack = s.step + 1 < s.replyn;
    }
    if (s.device == 3 && s.step >= 1 && s.step < s.replyn) out = gun[s.step - 1];
    else if (s.device > 0 && s.step < s.replyn) out = s.reply[s.step];
    s.step++;
    if (s.rxn < 8) s.rx[s.rxn++] = out;
    if (ack) s.ack_delay = 400;               /* the device pulls /ACK a little later */
    else if (s.device > 0 && s.step >= s.replyn) s.device = -1;
}

uint32_t sio_read(uint32_t a, int size) {
    (void)size;
    switch (a & 0xF) {
    case 0x0: {
        if (!s.rxn) return 0xFF;
        uint8_t v = s.rx[0];
        memmove(s.rx, s.rx + 1, 7);
        s.rxn--;
        return v;
    }
    case 0x4: {
        uint32_t st = 0x5;                    /* TX ready */
        if (s.rxn) st |= 0x2;
        if (s.ack_level) st |= 0x80;
        if (s.irq) st |= 0x200;
        return st;
    }
    case 0x8: return s.mode;
    case 0xA: return s.ctrl;
    case 0xE: return s.baud;
    }
    return 0;
}

void sio_write(uint32_t a, uint32_t v, int size) {
    (void)size;
    switch (a & 0xF) {
    case 0x0: exchange((uint8_t)v); break;
    case 0x8: s.mode = (uint16_t)v; break;
    case 0xA:
        if (v & 0x40) { s.rxn = 0; s.irq = 0; reset_exchange(); }
        if (v & 0x10) s.irq = 0;               /* acknowledge */
        if (!(v & 2)) reset_exchange();
        s.ctrl = (uint16_t)(v & ~0x50u);
        break;
    case 0xE: s.baud = (uint16_t)v; break;
    }
}

void sio_advance(uint32_t cycles) {
    if (s.ack_delay > 0) {
        s.ack_delay -= (int32_t)cycles;
        if (s.ack_delay <= 0) {
            s.ack_level = 0;
            if (s.ctrl & 0x1000) { s.irq = 1; irq_raise(IRQ_SIO0); }
        }
    }
}

void sio_state(StateIO *io) {
    ss_module(io, "sio");
    SS(io, s);
    port_rumble_stop(0);                         /* (not kept: a load starts still) */
    port_rumble_stop(1);
}

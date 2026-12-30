/* Linux (and any SDL2 system) front end: window, keyboard, mouse and
 * controller, sound, frame pacing. The same settings file as the Windows
 * version (resurv.ini next to the program: config.c), the same keys:
 *
 * The game sees a digital pad in port 1 and a PlayStation Mouse in port 2.
 * While the player is in control the mouse aims (left click fires); in
 * menus, the inventory, the title and cutscenes it moves the cursor
 * instead (left click = OK, right click = cancel).
 * Esc releases the mouse; F11 or Alt+Enter toggles fullscreen; F2 turns HD
 * textures on and off; F5 saves the game to the current slot, F9 loads it,
 * F6/F7 pick the slot (saves/ next to the program); F12 takes a screenshot.
 *
 * F1 opens the settings panel (the game pauses), as on Windows.
 *
 * The graphics card draws through OpenGL 4.3 compute shaders (render_gl.c)
 * when it can; the picture comes back made at the window's size. */
#include <SDL.h>
#include <SDL_ttf.h>
#include <curl/curl.h>

#include "rt.h"
#include "logbook.h"
#include "config.h"
#include "lang.h"
#include "shell.h"
#include "inv.h"
#include "render.h"
#include "render_gpu.h"
#include "smooth.h"
#include "audio_out.h"
#include "texpack.h"
#include "savestate.h"
#include "capture.h"
#include "captions.h"
#include "ra_popup.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

int rt_boot(const char *disc_path);
void rt_set_log(FILE *f);
void coro_init(void);
extern volatile int g_reload_request, g_weapon_request, g_give_all_request;   /* decomp/cheats.c */
extern int g_cheat_god, g_cheat_infinite_ammo, g_cheat_no_reload;
extern int g_opt_fov;                                                       /* gte.c */
extern int g_hd_textures;
extern size_t g_hd_budget;
extern int g_depth_buffer, g_gap_fill;

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int tex_w, tex_h;
static TTF_Font *font_cache[64];            /* by pixel size */
static char font_path[1024];
static uint32_t *frame_buf;                 /* up to 2560 x 1920 */
static int frame_w = 320, frame_h = 240;
static int captured, fullscreen, quit;
static char base_dir[1024];                 /* the program's folder, with a trailing / */
static char ini_path[1100];
static int cutscene_frames;
#define SAVE_SLOTS 99
static int save_slot = 1;
static char toast[400];
static uint32_t toast_until;
static int any_key_pressed, suppress_keys, menu_open;
static long pending_dx, pending_dy;

static void show_toast(const char *msg) {
    snprintf(toast, sizeof toast, "%s", tr(msg));
    toast_until = SDL_GetTicks() + 2500;
    rt_log("message: %s", msg);
}

static void save_settings(void) {
    if (!config_save(ini_path, "")) rt_log("settings: couldn't write %s", ini_path);
}

/* ------------------------------------------------------------ keys
 * resurv.ini names keys as the Windows version does; here those are
 * Windows virtual-key codes too, read from SDL's state. */
enum {
    VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_MBUTTON = 0x04, VK_XBUTTON1 = 0x05, VK_XBUTTON2 = 0x06,
    VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D, VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12,
    VK_CAPITAL = 0x14, VK_ESCAPE = 0x1B, VK_SPACE = 0x20, VK_PRIOR = 0x21, VK_NEXT = 0x22, VK_END = 0x23,
    VK_HOME = 0x24, VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28, VK_INSERT = 0x2D,
    VK_DELETE = 0x2E, VK_NUMPAD0 = 0x60, VK_F1 = 0x70, VK_LSHIFT = 0xA0, VK_RSHIFT = 0xA1, VK_LCONTROL = 0xA2,
    VK_RCONTROL = 0xA3, VK_LMENU = 0xA4, VK_RMENU = 0xA5,
};

/* PS1 pad bits (1 = pressed) */
enum {
    PS_SELECT = 0x0001, PS_START = 0x0008, PS_UP = 0x0010, PS_RIGHT = 0x0020, PS_DOWN = 0x0040,
    PS_LEFT = 0x0080, PS_L2 = 0x0100, PS_R2 = 0x0200, PS_L1 = 0x0400, PS_R1 = 0x0800,
    PS_TRIANGLE = 0x1000, PS_CIRCLE = 0x2000, PS_CROSS = 0x4000, PS_SQUARE = 0x8000
};

static int bind_vk[ACT_COUNT][MAX_KEYS_PER_ACTION];

static const struct { const char *name; int vk; } key_names[] = {
    {"Space", VK_SPACE}, {"Enter", VK_RETURN}, {"Return", VK_RETURN}, {"Tab", VK_TAB},
    {"Backspace", VK_BACK}, {"LShift", VK_LSHIFT}, {"RShift", VK_RSHIFT}, {"Shift", VK_SHIFT},
    {"LCtrl", VK_LCONTROL}, {"RCtrl", VK_RCONTROL}, {"Ctrl", VK_CONTROL}, {"LAlt", VK_LMENU},
    {"RAlt", VK_RMENU}, {"Alt", VK_MENU}, {"Up", VK_UP}, {"Down", VK_DOWN}, {"Left", VK_LEFT},
    {"Right", VK_RIGHT}, {"Insert", VK_INSERT}, {"Delete", VK_DELETE}, {"Home", VK_HOME},
    {"End", VK_END}, {"PageUp", VK_PRIOR}, {"PageDown", VK_NEXT}, {"CapsLock", VK_CAPITAL},
    {"Mouse2", VK_RBUTTON}, {"Mouse3", VK_MBUTTON}, {"Mouse4", VK_XBUTTON1}, {"Mouse5", VK_XBUTTON2},
};

static int vk_from_name(const char *n) {
    char low[16];
    int i = 0;
    for (; n[i] && i < 15; i++) low[i] = (char)tolower((unsigned char)n[i]);
    low[i] = 0;
    if (!low[1] && isalnum((unsigned char)low[0])) return toupper((unsigned char)low[0]);
    if (low[0] == 'f' && isdigit((unsigned char)low[1])) {
        int f = atoi(low + 1);
        if (f >= 1 && f <= 12) return VK_F1 + f - 1;
    }
    if (!strncmp(low, "numpad", 6) && isdigit((unsigned char)low[6])) return VK_NUMPAD0 + low[6] - '0';
    for (size_t k = 0; k < sizeof key_names / sizeof key_names[0]; k++) {
        const char *a = key_names[k].name;
        size_t j = 0;
        while (a[j] && tolower((unsigned char)a[j]) == low[j]) j++;
        if (!a[j] && !low[j]) return key_names[k].vk;
    }
    rt_log("settings: unknown key name '%s'", n);
    return 0;
}

static void load_bindings(void) {
    for (int a = 0; a < ACT_COUNT; a++)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++)
            bind_vk[a][k] = k < g_cfg.nkeys[a] ? vk_from_name(g_cfg.keys[a][k]) : 0;
}

static int is_mouse_vk(int vk) {
    return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
}

static int key_down(int vk) {
    if (!vk) return 0;
    if (is_mouse_vk(vk)) {
        uint32_t m = SDL_GetMouseState(NULL, NULL);
        int b = vk == VK_LBUTTON ? SDL_BUTTON_LEFT : vk == VK_RBUTTON ? SDL_BUTTON_RIGHT : vk == VK_MBUTTON ? SDL_BUTTON_MIDDLE
              : vk == VK_XBUTTON1 ? SDL_BUTTON_X1 : SDL_BUTTON_X2;
        return (m & SDL_BUTTON(b)) != 0;
    }
    const uint8_t *k = SDL_GetKeyboardState(NULL);
    if (vk >= 'A' && vk <= 'Z') return k[SDL_SCANCODE_A + vk - 'A'];
    if (vk == '0') return k[SDL_SCANCODE_0];
    if (vk >= '1' && vk <= '9') return k[SDL_SCANCODE_1 + vk - '1'];
    if (vk >= VK_F1 && vk < VK_F1 + 12) return k[SDL_SCANCODE_F1 + vk - VK_F1];
    if (vk == VK_NUMPAD0) return k[SDL_SCANCODE_KP_0];
    if (vk > VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9) return k[SDL_SCANCODE_KP_1 + vk - VK_NUMPAD0 - 1];
    switch (vk) {
    case VK_SPACE: return k[SDL_SCANCODE_SPACE];
    case VK_RETURN: return k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER];
    case VK_TAB: return k[SDL_SCANCODE_TAB];
    case VK_BACK: return k[SDL_SCANCODE_BACKSPACE];
    case VK_LSHIFT: return k[SDL_SCANCODE_LSHIFT];
    case VK_RSHIFT: return k[SDL_SCANCODE_RSHIFT];
    case VK_SHIFT: return k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT];
    case VK_LCONTROL: return k[SDL_SCANCODE_LCTRL];
    case VK_RCONTROL: return k[SDL_SCANCODE_RCTRL];
    case VK_CONTROL: return k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL];
    case VK_LMENU: return k[SDL_SCANCODE_LALT];
    case VK_RMENU: return k[SDL_SCANCODE_RALT];
    case VK_MENU: return k[SDL_SCANCODE_LALT] || k[SDL_SCANCODE_RALT];
    case VK_UP: return k[SDL_SCANCODE_UP];
    case VK_DOWN: return k[SDL_SCANCODE_DOWN];
    case VK_LEFT: return k[SDL_SCANCODE_LEFT];
    case VK_RIGHT: return k[SDL_SCANCODE_RIGHT];
    case VK_INSERT: return k[SDL_SCANCODE_INSERT];
    case VK_DELETE: return k[SDL_SCANCODE_DELETE];
    case VK_HOME: return k[SDL_SCANCODE_HOME];
    case VK_END: return k[SDL_SCANCODE_END];
    case VK_PRIOR: return k[SDL_SCANCODE_PAGEUP];
    case VK_NEXT: return k[SDL_SCANCODE_PAGEDOWN];
    case VK_CAPITAL: return k[SDL_SCANCODE_CAPSLOCK];
    }
    return 0;
}

static const char *vk_name(int vk) {
    static char buf[16];
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) { buf[0] = (char)vk; buf[1] = 0; return buf; }
    if (vk >= VK_F1 && vk < VK_F1 + 12) { snprintf(buf, sizeof buf, "F%d", vk - VK_F1 + 1); return buf; }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9) { snprintf(buf, sizeof buf, "Numpad%d", vk - VK_NUMPAD0); return buf; }
    for (size_t k = 0; k < sizeof key_names / sizeof key_names[0]; k++)
        if (key_names[k].vk == vk) return key_names[k].name;
    return NULL;
}

/* A key pressed, as resurv.ini's Windows key code (0: one it doesn't name). */
static int vk_from_scancode(SDL_Scancode c) {
    if (c >= SDL_SCANCODE_A && c <= SDL_SCANCODE_Z) return 'A' + (c - SDL_SCANCODE_A);
    if (c >= SDL_SCANCODE_1 && c <= SDL_SCANCODE_9) return '1' + (c - SDL_SCANCODE_1);
    if (c == SDL_SCANCODE_0) return '0';
    if (c >= SDL_SCANCODE_F1 && c <= SDL_SCANCODE_F12) return VK_F1 + (c - SDL_SCANCODE_F1);
    if (c == SDL_SCANCODE_KP_0) return VK_NUMPAD0;
    if (c >= SDL_SCANCODE_KP_1 && c <= SDL_SCANCODE_KP_9) return VK_NUMPAD0 + 1 + (c - SDL_SCANCODE_KP_1);
    switch (c) {
    case SDL_SCANCODE_SPACE: return VK_SPACE;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return VK_RETURN;
    case SDL_SCANCODE_TAB: return VK_TAB;
    case SDL_SCANCODE_BACKSPACE: return VK_BACK;
    case SDL_SCANCODE_LSHIFT: return VK_LSHIFT;
    case SDL_SCANCODE_RSHIFT: return VK_RSHIFT;
    case SDL_SCANCODE_LCTRL: return VK_LCONTROL;
    case SDL_SCANCODE_RCTRL: return VK_RCONTROL;
    case SDL_SCANCODE_LALT: return VK_LMENU;
    case SDL_SCANCODE_RALT: return VK_RMENU;
    case SDL_SCANCODE_UP: return VK_UP;
    case SDL_SCANCODE_DOWN: return VK_DOWN;
    case SDL_SCANCODE_LEFT: return VK_LEFT;
    case SDL_SCANCODE_RIGHT: return VK_RIGHT;
    case SDL_SCANCODE_INSERT: return VK_INSERT;
    case SDL_SCANCODE_DELETE: return VK_DELETE;
    case SDL_SCANCODE_HOME: return VK_HOME;
    case SDL_SCANCODE_END: return VK_END;
    case SDL_SCANCODE_PAGEUP: return VK_PRIOR;
    case SDL_SCANCODE_PAGEDOWN: return VK_NEXT;
    case SDL_SCANCODE_CAPSLOCK: return VK_CAPITAL;
    case SDL_SCANCODE_ESCAPE: return VK_ESCAPE;
    default: return 0;
    }
}

/* The game has the keyboard: its window, or the graphics card's hidden
 * one (render_gl.c), which some window managers hand the focus to. */
static int focused(void) { return win && SDL_GetKeyboardFocus() != NULL; }

/* Captured: the mouse turns you (relative motion, no cursor), or with the
 * light gun aims (the cursor kept in the window, a cross if the sight is
 * on). */
static SDL_Cursor *cross;
static void set_capture(int on) {
    if (on == captured) return;
    captured = on;
    if (on && g_cfg.light_gun) {
        SDL_SetRelativeMouseMode(SDL_FALSE);
        SDL_SetWindowGrab(win, SDL_TRUE);
        if (!cross) cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
        if (cross) SDL_SetCursor(cross);
        SDL_ShowCursor(g_cfg.light_gun_sight ? SDL_ENABLE : SDL_DISABLE);
    } else if (on) {
        SDL_SetWindowGrab(win, SDL_FALSE);
        SDL_SetRelativeMouseMode(SDL_TRUE);
    } else {
        SDL_SetRelativeMouseMode(SDL_FALSE);
        SDL_SetWindowGrab(win, SDL_FALSE);
        SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_ShowCursor(SDL_ENABLE);
    }
    pending_dx = pending_dy = 0;
}

static void toggle_fullscreen(void) {
    fullscreen = !fullscreen;
    SDL_SetWindowFullscreen(win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    g_cfg.fullscreen = fullscreen;
}

/* ------------------------------------------------------------ quick saves */
static void slot_path(int n, char *out, size_t size) {
    char sub[1100];
    snprintf(sub, sizeof sub, "%ssaves", base_dir);
    mkdir(sub, 0755);
    snprintf(out, size, "%s/slot%d.sav", sub, n);
}

static void slot_when(int n, char *out, size_t size) {
    char path[1200];
    struct stat st;
    slot_path(n, path, sizeof path);
    if (stat(path, &st)) { snprintf(out, size, "%s", tr("empty")); return; }
    struct tm tm;
    localtime_r(&st.st_mtime, &tm);
    static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (lang_now() != LANG_EN) snprintf(out, size, "%d %s, %d:%02d", tm.tm_mday, tr(mon[tm.tm_mon % 12]), tm.tm_hour, tm.tm_min);
    else strftime(out, size, "%b %d, %H:%M", &tm);
}

static void pick_latest_slot(void) {
    time_t best = 0;
    for (int n = 1; n <= SAVE_SLOTS; n++) {
        char path[1200];
        struct stat st;
        slot_path(n, path, sizeof path);
        if (!stat(path, &st) && st.st_mtime > best) { best = st.st_mtime; save_slot = n; }
    }
}

static void step_slot(int dir) {
    save_slot = (save_slot - 1 + dir + SAVE_SLOTS) % SAVE_SLOTS + 1;
    char w[48], m[96];
    slot_when(save_slot, w, sizeof w);
    snprintf(m, sizeof m, tr("Slot %d  (%s)"), save_slot, w);
    show_toast(m);
}

static void quick_save(void) {
    char path[1200];
    slot_path(save_slot, path, sizeof path);
    ss_request_save(path);
}

/* F8 (a build that keeps the last seconds, capture.c): save them. */
static void capture_key(void) {
    char path[1100];
    if (!capture_on()) return;
    slot_path(save_slot, path, sizeof path);     /* (makes the saves folder) */
    char *sl = strrchr(path, '/');
    if (sl) sl[1] = 0;
    show_toast(capture_save(path) ? "Saved the last few seconds" : "Still saving the last one");
}

static void quick_load(void) {
    char path[1200];
    struct stat st;
    slot_path(save_slot, path, sizeof path);
    if (stat(path, &st)) {
        char m[64];
        snprintf(m, sizeof m, tr("Slot %d is empty"), save_slot);
        show_toast(m);
        return;
    }
    ss_request_load(path);
}

static uint64_t next_frame;
static int ss_quiet;                             /* the title's snapshot: saved or loaded without a word */
void plat_ss_done(int ok, int was_load, const char *msg) {
    char m[160];
    if (ss_quiet) {                              /* (the title's snapshot) */
        ss_quiet = 0;
        if (ok && was_load) next_frame = 0;
        if (ok) return;
    }
    if (ok) snprintf(m, sizeof m, tr(was_load ? "Loaded slot %d" : "Saved to slot %d"), save_slot);
    else snprintf(m, sizeof m, tr(was_load ? "Loading failed: %s" : "Saving failed: %s"), tr(msg));
    show_toast(m);
    if (was_load && ok) next_frame = 0;
}

/* ------------------------------------------------------------ sound
 * 44.1 kHz stereo. The game's sound goes into audio_out.c's buffer every
 * frame; SDL's sound thread takes it from there, so it can slow down or
 * fade when the game stops, not break off. About AUDIO_TARGET blocks wait
 * in all, the device's own included. */
#define AUDIO_BLOCK 512
#define AUDIO_TARGET 12
static SDL_AudioDeviceID audio_dev;
static int dev_blocks = 1;

static void SDLCALL audio_wanted(void *u, Uint8 *s, int bytes) { (void)u; aout_pull((int16_t *)s, bytes / 4); }

static void audio_init(void) {
    SDL_AudioSpec want = {0}, have;
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = AUDIO_BLOCK;
    want.callback = audio_wanted;
    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!audio_dev) { rt_log("audio: no sound device opened (%s)", SDL_GetError()); return; }
    dev_blocks = have.samples > AUDIO_BLOCK ? have.samples / AUDIO_BLOCK : 1;
    SDL_PauseAudioDevice(audio_dev, 0);
    rt_log("audio: %s, %d samples at a time", SDL_GetCurrentAudioDriver(), have.samples);
}

static int audio_queued(void) { return audio_dev ? dev_blocks + aout_level() / AUDIO_BLOCK : 0; }   /* in blocks */

static int audio_silent;              /* what goes to the device is silence (a skip by a setting) */
/* Silence comes and goes over a few milliseconds (a sudden cut clicks). */
static void audio_fade(int16_t *s, int n) {
    static int gain = 256;                     /* 0-256 */
    int target = audio_silent ? 0 : 256;
    if (gain == target) { if (!gain) memset(s, 0, (size_t)n * 4); return; }
    for (int i = 0; i < n; i++) {
        if (gain < target) gain++;
        else if (gain > target) gain--;
        s[i * 2] = (int16_t)(s[i * 2] * gain / 256);
        s[i * 2 + 1] = (int16_t)(s[i * 2 + 1] * gain / 256);
    }
}
static void audio_pump_to(int limit) {
    int16_t buf[AUDIO_BLOCK * 2];
    if (!audio_dev) {
        while (spu_take_samples(buf, AUDIO_BLOCK) > 0) {}
        return;
    }
    static unsigned none;                        /* (SDL doesn't say when the device itself runs dry) */
    aout_report(&none);
    for (;;) {
        if (limit && audio_queued() >= limit) return;
        int got = spu_take_samples(buf, AUDIO_BLOCK);
        if (got <= 0) return;
        audio_fade(buf, got);
        aout_push(buf, got);
    }
}

/* ------------------------------------------------------------ controller */
static SDL_GameController *pad;
static int pad_ok, pad_sprint;
static uint32_t pad_prev;
static uint64_t pad_last;
static double pad_fx, pad_fy;
static int rumble_level[2], rumble_held[2];
static uint64_t rumble_until[2];
#define RUMBLE_MIN_MS 90

static int pad_button(int i) {      /* PADB_ i held */
    if (!pad) return 0;
    static const int sb[PADB_COUNT] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X,
                                       SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
                                       SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, -1, -1, SDL_CONTROLLER_BUTTON_BACK,
                                       SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK,
                                       SDL_CONTROLLER_BUTTON_RIGHTSTICK};
    if (i == PADB_LT) return SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 64 * 128;
    if (i == PADB_RT) return SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 64 * 128;
    return sb[i] >= 0 && SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)sb[i]);
}

static void pad_open_any(void) {
    if (pad || !g_cfg.pad_enabled) return;
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) {
            rt_log("controller: %s", SDL_GameControllerName(pad));
            show_toast("Controller connected");
            return;
        }
}

void plat_rumble(int motor, int level) {
    int m = motor != 0;
    uint64_t now = SDL_GetTicks64();
    if (level) {
        if (!rumble_level[m] || level > rumble_held[m]) rumble_held[m] = level;
        if (!rumble_level[m]) rumble_until[m] = now + RUMBLE_MIN_MS;
    }
    rumble_level[m] = level;
}

static void rumble_apply(void) {
    static uint16_t sent_l, sent_r;
    uint64_t now = SDL_GetTicks64();
    int lv[2];
    for (int m = 0; m < 2; m++) {
        lv[m] = rumble_level[m] ? rumble_level[m] : now < rumble_until[m] ? rumble_held[m] : 0;
        if (!lv[m]) rumble_held[m] = 0;
    }
    uint16_t l = 0, r = 0;
    if (pad_ok && !quit && !menu_open && g_cfg.pad_vibration > 0) {
        r = lv[0] ? (uint16_t)(65535 * g_cfg.pad_vibration / 100) : 0;
        l = (uint16_t)(lv[1] * 257 * g_cfg.pad_vibration / 100);
    }
    if (!pad || (l == sent_l && r == sent_r && !l && !r)) return;
    SDL_GameControllerRumble(pad, l, r, 200);    /* (renewed every frame while on) */
    sent_l = l;
    sent_r = r;
}

static void pad_update(void) {
    pad_open_any();
    pad_ok = pad && focused() && SDL_GameControllerGetAttached(pad);
    rumble_apply();
}

static int ff_held(void) {
    if (focused() && key_down(VK_SPACE)) return 1;
    if (!pad_ok) return 0;
    for (int i = 0; i < PADB_COUNT; i++)
        if (!strcmp(g_cfg.pad_bind[i], "fast_forward") && pad_button(i)) return 1;
    return 0;
}

static const char *ff_button_label(void) {
    static const char *label[PADB_COUNT] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back", "Start", "L3", "R3"};
    for (int i = 0; i < PADB_COUNT; i++)
        if (!strcmp(g_cfg.pad_bind[i], "fast_forward")) return label[i];
    return "";
}

static void pad_stick(int sx, int sy, double *ox, double *oy, int curve) {
    double x = sx / 32767.0, y = sy / 32767.0;
    double m = sqrt(x * x + y * y), dz = g_cfg.pad_deadzone / 100.0;
    if (m <= dz) { *ox = *oy = 0; return; }
    double k = (m > 1 ? 1 : m) - dz;
    k /= 1 - dz;
    if (curve) k = k * k;
    *ox = x / m * k;
    *oy = y / m * k;
}

static int strafe_pad, strafe_key;          /* the strafe button held (#26: the light gun's left and right strafe) */
static uint16_t pad_input(int playing, int *fire, double *look_dx, double *look_dy) {
    *fire = 0;
    *look_dx = *look_dy = 0;
    uint64_t now = SDL_GetPerformanceCounter();
    double dt = pad_last ? (double)(now - pad_last) / (double)SDL_GetPerformanceFrequency() : 0;
    pad_last = now;
    if (dt > 0.05) dt = 0.05;
    if (!pad_ok) { pad_prev = 0; pad_sprint = 0; return 0; }
    uint32_t down = 0;
    for (int i = 0; i < PADB_COUNT; i++)
        if (pad_button(i)) down |= 1u << i;
    uint32_t pressed = down & ~pad_prev;
    pad_prev = down;
    uint16_t b = 0;
    if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP)) b |= PS_UP;
    if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= PS_DOWN;
    if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= PS_LEFT;
    if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= PS_RIGHT;
    double lx, ly, rx, ry;
    /* (SDL's sticks: y grows downwards; XInput's upwards) */
    pad_stick(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX), -SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY), &lx, &ly, 0);
    if (ly > 0.45) b |= PS_UP;
    if (ly < -0.45) b |= PS_DOWN;
    if (lx < -0.45) b |= PS_LEFT;
    if (lx > 0.45) b |= PS_RIGHT;
    for (int i = 0; i < PADB_COUNT; i++) {
        if (!(down & (1u << i))) continue;
        const char *a = g_cfg.pad_bind[i];
        int press = (pressed >> i) & 1;
        if (!strcmp(a, "cross")) b |= PS_CROSS;
        else if (!strcmp(a, "square")) b |= PS_SQUARE;
        else if (!strcmp(a, "circle")) b |= PS_CIRCLE;
        else if (!strcmp(a, "triangle")) b |= PS_TRIANGLE;
        else if (!strcmp(a, "start")) b |= PS_START;
        else if (!strcmp(a, "select")) b |= PS_SELECT;
        else if (!strcmp(a, "r1")) b |= PS_R1;
        else if (!strcmp(a, "l2")) b |= PS_L2;
        else if (!strcmp(a, "r2")) b |= PS_R2;
        else if (!strcmp(a, "quick_search")) b |= g_action_bits[ACT_QUICK_SEARCH];
        else if (!strcmp(a, "sprint")) { if (press) pad_sprint = !pad_sprint; }
        else if (!strcmp(a, "fire")) *fire = 1;
        else if (!strcmp(a, "reload")) { if (press && playing) g_reload_request = 1; }
        else if (!strcmp(a, "next_weapon")) { if (press && playing) g_weapon_request = 10; }
        else if (!strcmp(a, "prev_weapon")) { if (press && playing) g_weapon_request = 11; }
        else if (!strcmp(a, "strafe")) strafe_pad = 1;
    }
    {
        static int moved;
        if (!pad_sprint) moved = 0;
        else if (b & (PS_UP | PS_DOWN | PS_LEFT | PS_RIGHT)) { b |= g_action_bits[ACT_SPRINT]; moved = 1; }
        else if (moved) pad_sprint = 0;
    }
    if (playing) {
        pad_stick(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX), -SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY), &rx, &ry, 1);
        double units = 4096.0 / 360.0 * dt;
        *look_dx = rx * g_cfg.pad_look_speed * units;
        *look_dy = -ry * g_cfg.pad_look_speed_y * units * (g_cfg.pad_invert_y ? -1 : 1);
    }
    if (b || down) any_key_pressed = 1;
    return b;
}

/* ------------------------------------------------------------ input */
static double frac_x, frac_y;
static int scaled(double *frac, double v) {
    *frac += v;
    double w = floor(*frac);
    *frac -= w;
    return (int)w;
}

static int menu_acc_x, menu_acc_y, menu_tap_x, menu_tap_y;
static uint16_t menu_bits_x, menu_bits_y;
static uint16_t menu_taps(int dx, int dy) {
    int step = g_cfg.menu_mouse_step;
    menu_acc_x += dx;
    menu_acc_y += dy;
    if (menu_acc_x > 3 * step) menu_acc_x = 3 * step;
    if (menu_acc_x < -3 * step) menu_acc_x = -3 * step;
    if (menu_acc_y > 3 * step) menu_acc_y = 3 * step;
    if (menu_acc_y < -3 * step) menu_acc_y = -3 * step;
    if (menu_tap_x == 0 && (menu_acc_x >= step || menu_acc_x <= -step)) {
        menu_bits_x = menu_acc_x > 0 ? PS_RIGHT : PS_LEFT;
        menu_acc_x += menu_acc_x > 0 ? -step : step;
        menu_tap_x = 4;
    }
    if (menu_tap_y == 0 && (menu_acc_y >= step || menu_acc_y <= -step)) {
        menu_bits_y = menu_acc_y > 0 ? PS_DOWN : PS_UP;
        menu_acc_y += menu_acc_y > 0 ? -step : step;
        menu_tap_y = 4;
    }
    uint16_t b = 0;
    if (menu_tap_x) { if (menu_tap_x > 2) b |= menu_bits_x; menu_tap_x--; }
    if (menu_tap_y) { if (menu_tap_y > 2) b |= menu_bits_y; menu_tap_y--; }
    return b;
}

static int reload_was_down, digit_was_down[10];
static int digit_bound(int d) {
    for (int a = 0; a < ACT_COUNT; a++)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++)
            if (bind_vk[a][k] == '0' + d) return 1;
    return 0;
}

static void picture_area(int *x, int *y, int *w, int *h);

/* The mouse in renderer pixels (the window's coordinates differ on HiDPI). */
static void mouse_in_renderer(int *x, int *y) {
    int mx, my, ww, wh, rw, rh;
    SDL_GetMouseState(&mx, &my);
    SDL_GetWindowSize(win, &ww, &wh);
    SDL_GetRendererOutputSize(ren, &rw, &rh);
    *x = ww > 0 ? mx * rw / ww : mx;
    *y = wh > 0 ? my * rh / wh : my;
}

/* The mouse as a GunCon (light gun): where it points on the game's 320 x
 * 240, the trigger, A and B; right click or forward walks (the trigger
 * off screen). */
static void gun_input(uint16_t b) {
    int on = captured && !suppress_keys && !menu_open;
    int x = -1, y = -1;
    if (on) {
        int mx, my, px, py, pw, ph;
        mouse_in_renderer(&mx, &my);
        picture_area(&px, &py, &pw, &ph);
        if (mx >= px && mx < px + pw && my >= py && my < py + ph) {
            x = (mx - px) * 320 / pw;
            y = (my - py) * 240 / ph;
        }
    }
    /* Move while aiming (#26): in play the directions (and sprint) walk and
     * turn (player.c) instead of being the trigger off screen, A and B. */
    int moving = on && g_cfg.light_gun_move && game_player_in_control();
    g_input.gun_move = moving ? (uint16_t)((b & (PS_UP | PS_DOWN | PS_LEFT | PS_RIGHT | PS_CROSS)) |
                                           (strafe_key || strafe_pad ? 0x0100 : 0)) : 0;   /* (L2's bit: strafe) */
    if (moving) b &= (uint16_t)~(PS_UP | PS_LEFT | PS_RIGHT);
    int walk = on && ((g_cfg.light_gun_right_walk && key_down(VK_RBUTTON)) || (b & (PS_UP | PS_SELECT)));
    g_input.gun_trigger = (on && key_down(VK_LBUTTON)) || walk;
    g_input.gun_x = walk ? -1 : x;
    g_input.gun_y = walk ? -1 : y;
    g_input.gun_a = on && (b & (PS_LEFT | PS_START | PS_SELECT));
    g_input.gun_b = on && (b & (PS_RIGHT | PS_START | PS_SELECT));
}

static void picture_area(int *x, int *y, int *w, int *h);
static double ptr_x = 160, ptr_y = 120;      /* the menu pointer, in the game's 320x240 picture */
static void window_size(int *w, int *h) { SDL_GetRendererOutputSize(ren, w, h); }
static int ptr_show, menu_wheel;
static int shell_hover_at(double x, double y);
static int shell_title_hover(void);
static void shell_do(int a);
static void shell_draw_title(void);
static void menu_toggle(void);
static int shell_inject, shell_inject_bits;     /* a button held for the game a few frames (the status screen, the options) */
static int inv_wheel;                           /* the wheel's notches this frame, for the inventory */
static void read_input(void) {
    uint16_t b = 0;
    int foc = focused();
    int playing = game_player_in_control();
    int menu = g_cfg.menu_mouse && !playing && !g_cfg.light_gun;
    long dx = pending_dx, dy = pending_dy;
    pending_dx = pending_dy = 0;
    if (foc)
        for (int a = 0; a < ACT_COUNT; a++)
            for (int k = 0; k < MAX_KEYS_PER_ACTION; k++) {
                int vk = bind_vk[a][k];
                if (!vk || (menu && is_mouse_vk(vk)) || (is_mouse_vk(vk) && !captured) || !key_down(vk)) continue;
                b |= g_action_bits[a];
            }
    int reload_down = 0;
    if (foc)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++)
            if (bind_vk[ACT_RELOAD][k] && key_down(bind_vk[ACT_RELOAD][k])) reload_down = 1;
    if (reload_down && !reload_was_down && playing && !suppress_keys) g_reload_request = 1;
    strafe_key = strafe_pad = 0;
    if (foc && !suppress_keys)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++) {
            int vk = bind_vk[ACT_STRAFE][k];
            if (vk && (!is_mouse_vk(vk) || captured) && key_down(vk)) strafe_key = 1;
        }
    reload_was_down = reload_down;
    for (int d = 1; d <= 9; d++) {
        int down = foc && key_down('0' + d) && !digit_bound(d);
        if (down && !digit_was_down[d] && playing && !suppress_keys) g_weapon_request = d;
        digit_was_down[d] = down;
    }
    if (suppress_keys) {                     /* keys (or buttons) still held from the settings panel */
        int held = b || key_down(VK_LBUTTON) || key_down(VK_RBUTTON);
        for (int i = 0; i < PADB_COUNT && !held && pad_ok; i++) held = pad_button(i);
        if (held) { b = 0; dx = dy = 0; }
        else suppress_keys = 0;
    }
    int pad_fire = 0;
    double pad_dx = 0, pad_dy = 0;
    if (foc && !suppress_keys) b |= pad_input(playing, &pad_fire, &pad_dx, &pad_dy);
    if (b) any_key_pressed = 1;
    g_input.gun = g_cfg.light_gun;
    if (g_input.gun) gun_input(b);
    g_input.mouse_present = 1;
    if (menu) {
        ptr_show = 0;
        if (captured) {
            /* a screen with a layout (decomp/menu_mouse.c): a pointer, the
             * game's cursor follows it; elsewhere movement taps the d-pad */
            extern int menu_mouse(int x, int y, int left, int right, int wheel, uint16_t *bits);
            int ax, ay, aw, ah;
            uint16_t mb = 0;
            picture_area(&ax, &ay, &aw, &ah);
            if (aw > 0 && ah > 0) { ptr_x += dx * 320.0 / aw; ptr_y += dy * 240.0 / ah; }
            double lx = 0, hx = 319, ly = 0, hy = 239;
            int wcw, wch, mx0, my0, mw0, mh0;
            window_size(&wcw, &wch);
            int map_page = aw > 0 && ah > 0 && inv_map_area(wcw, wch, g_widescreen, &mx0, &my0, &mw0, &mh0);
            if (map_page) {                      /* (the map in RESPeCt's page: the pointer goes out to its tabs) */
                lx = -ax * 320.0 / aw; hx = (wcw - ax) * 320.0 / aw - 1;
                ly = -ay * 240.0 / ah; hy = (wch - ay) * 240.0 / ah - 1;
            }
            if (ptr_x < lx) ptr_x = lx;
            if (ptr_x > hx) ptr_x = hx;
            if (ptr_y < ly) ptr_y = ly;
            if (ptr_y > hy) ptr_y = hy;
            static int map_left_was;
            int map_out = map_page && (ptr_x < 0 || ptr_x > 319 || ptr_y < 0 || ptr_y > 239);
            if (map_page) {
                int l = key_down(VK_LBUTTON);
                if (inv_map_pointer(ax + (int)(ptr_x * aw / 320.0), ay + (int)(ptr_y * ah / 240.0), map_out && l && !map_left_was)) {
                    shell_inject = 4; shell_inject_bits = PS_SQUARE; inv_page_back();   /* (a tab: the game's back, then that page) */
                }
                map_left_was = l;
            }
            if (map_out) ptr_show = 1;               /* (outside the game's picture: nothing of the game's there) */
            else if (shell_mode() == SH_TITLE) ptr_show = !shell_title_leaving();   /* (the port's title menu: below; fading out, no pointer) */
            else if (inv_shown()) ptr_show = 1;                                /* (RESPeCt's inventory: below) */
            else if (menu_mouse((int)ptr_x, (int)ptr_y, key_down(VK_LBUTTON), key_down(VK_RBUTTON), menu_wheel, &mb)) {
                b |= mb;
                ptr_show = 1;
                menu_acc_x = menu_acc_y = 0;
            } else {
                b |= menu_taps((int)dx, (int)dy);
                /* (Capcom's debug menu: its A and B, the pad's Circle and Cross) */
                extern int debug_menu_up(void);                 /* decomp/cheats.c */
                if (key_down(VK_LBUTTON)) b |= debug_menu_up() ? PS_CIRCLE : PS_CROSS;
                if (key_down(VK_RBUTTON)) b |= debug_menu_up() ? PS_CROSS : PS_SQUARE;
            }
        }
        inv_wheel = menu_wheel;
        menu_wheel = 0;
        g_input.mouse_left = g_input.mouse_right = 0;
        g_input.mouse_dx = g_input.mouse_dy = 0;
        g_input.look_dx = g_input.look_dy = 0;
        frac_x = frac_y = 0;
    } else {
        menu_acc_x = menu_acc_y = 0;
        ptr_show = menu_wheel = 0;
        g_input.mouse_left = (captured && !suppress_keys && !g_cfg.light_gun && key_down(VK_LBUTTON)) || pad_fire;
        g_input.mouse_right = 0;
        int mx = scaled(&frac_x, dx * 2.0 * g_cfg.sens_x) + scaled(&pad_fx, pad_dx);
        int my = scaled(&frac_y, dy * 2.0 * g_cfg.sens_y * (g_cfg.invert_y ? -1 : 1)) + scaled(&pad_fy, pad_dy);
        g_input.mouse_dx += mx;
        g_input.mouse_dy += my;
        g_input.look_dx += mx;
        g_input.look_dy += my;
    }
    if (shell_inject > 0) { b |= (uint16_t)shell_inject_bits; shell_inject--; }
    if (inv_shown()) {                       /* RESPeCt's inventory (inv.c): it takes the input; the game what it lets through */
        uint16_t ib = b;
        if (foc && (key_down(VK_RETURN) || key_down(VK_SPACE))) ib = (uint16_t)((ib & ~PS_START) | PS_CROSS);   /* (Enter: use / equip here; Tab still closes) */
        if (foc && key_down('C')) ib |= PS_SQUARE;   /* combine */
        if (foc && key_down('X')) ib |= PS_TRIANGLE; /* check */
        InvInput in = {(uint16_t)(suppress_keys ? 0 : ib), -1, -1, 0, 0, inv_wheel};
        if (captured) {
            int dx2, dy2, dw2, dh2;
            picture_area(&dx2, &dy2, &dw2, &dh2);
            in.x = dx2 + (int)(ptr_x * dw2 / 320.0);
            in.y = dy2 + (int)(ptr_y * dh2 / 240.0);
            in.left = key_down(VK_LBUTTON);
            in.right = key_down(VK_RBUTTON);
        }
        inv_input(&in);
        b = inv_game_pad(b);
    }
    b = inv_pad_latch(b);
    inv_wheel = 0;
    if (shell_mode() == SH_TITLE) {          /* the port's title menu (shell.c): it takes the input, the game none */
        static int left_was;
        int left = captured && key_down(VK_LBUTTON);
        int a = shell_input(suppress_keys ? 0 : b, captured ? shell_title_hover() : -1, left && !left_was && !suppress_keys);
        left_was = left;
        b = 0;
        if (a != SA_NONE) suppress_keys = 1;
        shell_do(a);
    }
    {   /* the in-game options: the key that opens them closes them too (decomp/menu_mouse.c) */
        extern void option_close_request(void);
        extern uint16_t option_close_pad(void);
        static int sel_was;
        int sel = (b & PS_SELECT) != 0;
        if (sel && !sel_was) option_close_request();
        sel_was = sel;
        b |= option_close_pad();
    }
    g_input.buttons = b;
    if (g_input.mouse_dx > 512) g_input.mouse_dx = 512;
    if (g_input.mouse_dx < -512) g_input.mouse_dx = -512;
    if (g_input.mouse_dy > 512) g_input.mouse_dy = 512;
    if (g_input.mouse_dy < -512) g_input.mouse_dy = -512;
    if (g_input.look_dx > 1024) g_input.look_dx = 1024;
    if (g_input.look_dx < -1024) g_input.look_dx = -1024;
    if (g_input.look_dy > 1024) g_input.look_dy = 1024;
    if (g_input.look_dy < -1024) g_input.look_dy = -1024;
}

/* ------------------------------------------------------------ picture */
static void picture_area(int *x, int *y, int *w, int *h) {
    int cw, ch;
    SDL_GetRendererOutputSize(ren, &cw, &ch);
    int an = g_widescreen ? 16 : 4, ad = g_widescreen ? 9 : 3;
    *w = cw;
    *h = cw * ad / an;
    if (*h > ch) { *h = ch; *w = ch * an / ad; }
    *x = (cw - *w) / 2;
    *y = (ch - *h) / 2;
    inv_map_area(cw, ch, g_widescreen, x, y, w, h);   /* (the game's map in RESPeCt's page: its picture in a box there) */
}

/* The picture: made on the card and copied into SDL's texture there
 * (render_gl.c, rgpu_gl_show) when it can be, else into frame_buf. */
static int picture_on_tex, gl_show_failed;
int rgpu_gl_show(SDL_Texture *t, int pw, int ph);

static int make_tex(void) {
    if (tex && tex_w == frame_w && tex_h == frame_h) return 0;
    if (tex) SDL_DestroyTexture(tex);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, g_cfg.smooth_scaling ? "linear" : "nearest");
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, frame_w, frame_h);
    tex_w = frame_w;
    tex_h = frame_h;
    return 1;
}

static void grab_frame(void) {
    extern int g_display_w, g_display_h, g_display_smooth, g_display_keep_gpu, g_display_kept;
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    g_display_w = dw > 0 ? dw : 0;
    g_display_h = dh > 0 ? dh : 0;
    g_display_smooth = g_cfg.smooth_scaling;
    g_display_keep_gpu = !gl_show_failed && render_gpu_active() && rgpu_present_active();
    display_grab_bgrx(frame_buf, &frame_w, &frame_h);
    picture_on_tex = 0;
    if (g_display_kept) {
        make_tex();
        if (tex && rgpu_gl_show(tex, frame_w, frame_h)) picture_on_tex = 1;
        else {                                   /* through the processor from now on */
            gl_show_failed = 1;
            rt_log("gpu: the picture couldn't go to SDL's texture on the card: it goes through the processor");
            g_display_keep_gpu = 0;
            display_grab_bgrx(frame_buf, &frame_w, &frame_h);
        }
    }
    g_display_keep_gpu = 0;
}

static char font_path_regular[1024];          /* the same family's regular weight, if there is one */
static TTF_Font *font_regular(int px) {
    static TTF_Font *cache[64];
    if (px < 8) px = 8;
    if (px > 63) px = 63;
    if (!font_path_regular[0]) return NULL;
    if (!cache[px]) cache[px] = TTF_OpenFont(font_path_regular, px);
    return cache[px];
}

static TTF_Font *font(int px) {
    if (px < 8) px = 8;
    if (px > 63) px = 63;
    if (!font_path[0]) return NULL;
    if (!font_cache[px]) font_cache[px] = TTF_OpenFont(font_path, px);
    return font_cache[px];
}

/* Text, centred in the box or from its top left; a shadow first. */
static void text_at(const char *s, int px, SDL_Rect box, int centre, SDL_Color col, int wrap) {
    TTF_Font *f = font(px);
    if (!f || !*s) return;
    s = tr(s);
    SDL_Color black = {0, 0, 0, 255};
    for (int pass = 0; pass < 2; pass++) {
        SDL_Surface *surf = wrap ? TTF_RenderUTF8_Blended_Wrapped(f, s, pass ? col : black, (uint32_t)box.w)
                                 : TTF_RenderUTF8_Blended(f, s, pass ? col : black);
        if (!surf) return;
        SDL_Texture *t = SDL_CreateTextureFromSurface(ren, surf);
        SDL_Rect d = {box.x, box.y, surf->w, surf->h};
        if (centre) { d.x = box.x + (box.w - surf->w) / 2; d.y = box.y + (box.h - surf->h) / 2; }
        if (!pass) { d.x += 2; d.y += 2; }
        if (t) { SDL_RenderCopy(ren, t, NULL, &d); SDL_DestroyTexture(t); }
        SDL_FreeSurface(surf);
    }
}

/* The frame rate for the corner (Display > Show frame rate): pictures in
 * the last half second, those between the game's frames (smooth_extra)
 * included, the game's own frames, and the longest of them. */
#define FPS_RING 120
static double fps_now, fps_shown, fps_worst_ms;
static int fps_extra;                            /* extra pictures so far in this half second */
static float fps_ring[FPS_RING];                 /* the last frames' times, ms */
static int fps_ring_at;
static void fps_frame(uint64_t t, uint64_t freq) {
    static uint64_t from, last, worst;
    static int n;
    if (last && t - last > worst) worst = t - last;
    if (last) {
        fps_ring[fps_ring_at] = (float)((double)(t - last) * 1000.0 / (double)freq);
        fps_ring_at = (fps_ring_at + 1) % FPS_RING;
    }
    last = t;
    if (!from) { from = t; return; }
    n++;
    if (t - from >= freq / 2) {
        fps_now = (double)n * (double)freq / (double)(t - from);
        fps_shown = (double)(n + fps_extra) * (double)freq / (double)(t - from);
        fps_worst_ms = (double)worst * 1000.0 / (double)freq;
        from = t; n = 0; worst = 0; fps_extra = 0;
    }
}

static int cut_bars;                     /* a cutscene in widescreen: shown 4:3 */
static int cut_by_player;                /* the cutscene began with the player's button (picking up, checking): its messages are the player's */
static void draw_overlays(void) {
    int cw, ch;
    SDL_GetRendererOutputSize(ren, &cw, &ch);
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    if (shell_mode() == SH_TITLE && !menu_open) shell_draw_title();
    if (cut_bars && !menu_open) {            /* the game's cutscenes are made for 4:3: black at the sides */
        int bw = dw / 8;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderFillRect(ren, &(SDL_Rect){dx, dy, bw, dh});
        SDL_RenderFillRect(ren, &(SDL_Rect){dx + dw - bw, dy, bw, dh});
    }
    {   /* Capcom's debug menu asks for a gun's A and B: what does that here */
        extern int debug_menu_up(void);                         /* decomp/cheats.c */
        if (debug_menu_up() && !g_cfg.light_gun && !menu_open) {
            char l1[160], l2[160];
            const char *click = g_cfg.menu_mouse ? tr(" or left click") : "", *rclick = g_cfg.menu_mouse ? tr(" or right click") : "";
            snprintf(l1, sizeof l1, "A: %s%s      B: %s%s", tr(vk_name(bind_vk[ACT_CIRCLE][0])), click, tr(vk_name(bind_vk[ACT_CROSS][0])), rclick);
            snprintf(l2, sizeof l2, tr("Movies: %s      Any stage and room: hold %s, then the arrows"),
                     tr(vk_name(bind_vk[ACT_START][0])), tr(vk_name(bind_vk[ACT_R1][0])));
            int fh = ch / 30 < 13 ? 13 : ch / 30;
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);          /* (over the picture's own "PUSH A B button") */
            SDL_RenderFillRect(ren, &(SDL_Rect){dx, dy + dh - fh * 5 - fh / 2, dw, fh * 5 + fh / 2});
            text_at(l1, fh, (SDL_Rect){dx, dy + dh - fh * 5, dw, fh * 2}, 1, (SDL_Color){235, 235, 235, 255}, 0);
            text_at(l2, fh, (SDL_Rect){dx, dy + dh - fh * 3, dw, fh * 2}, 1, (SDL_Color){200, 200, 200, 255}, 0);
        }
    }
    if (ptr_show && !menu_open) {                /* the menu pointer: what can be clicked, then an arrow */
        extern int menu_mouse_zone(int i, int *x, int *y, int *w, int *h, int *label, int *hot);
        int zx, zy, zw, zh, lab, hot;
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        for (int i = 0; !inv_shown() && menu_mouse_zone(i, &zx, &zy, &zw, &zh, &lab, &hot); i++) {   /* (not over RESPeCt's inventory) */
            SDL_Rect r = {dx + zx * dw / 320, dy + zy * dh / 240, zw * dw / 320, zh * dh / 240};
            if (!lab) continue;                      /* the game's own arrows and words: nothing drawn over them */
            if (lab) {
                SDL_SetRenderDrawColor(ren, 16, 20, 16, 215);
                SDL_RenderFillRect(ren, &r);
            }
            SDL_SetRenderDrawColor(ren, hot ? 110 : 130, hot ? 255 : 140, hot ? 110 : 130, hot ? 255 : 200);
            SDL_RenderDrawRect(ren, &r);
            if (hot) SDL_RenderDrawRect(ren, &(SDL_Rect){r.x + 1, r.y + 1, r.w - 2, r.h - 2});
            int cx = r.x + r.w / 2, cy = r.y + r.h / 2, t = r.h * 3 / 10;
            SDL_SetRenderDrawColor(ren, hot ? 140 : 90, 255, hot ? 140 : 90, 255);
            for (int j = 0; j <= 2 * t; j++) {       /* an arrow: a triangle, line by line */
                int half = j / 2;
                if (lab == 'L') SDL_RenderDrawLine(ren, cx - t + j, cy - half, cx - t + j, cy + half);
                else if (lab == 'R') SDL_RenderDrawLine(ren, cx + t - j, cy - half, cx + t - j, cy + half);
                else if (lab == 'U') SDL_RenderDrawLine(ren, cx - half, cy - t + j, cx + half, cy - t + j);
                else if (lab == 'D') SDL_RenderDrawLine(ren, cx - half, cy + t - j, cx + half, cy + t - j);
            }
            if (lab == 'O' || lab == 'B')
                text_at(lab == 'O' ? "OK" : "Back", r.h * 6 / 10, r, 1, (SDL_Color){hot ? 170 : 120, 255, hot ? 170 : 120, 255}, 0);
        }
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
        int px = dx + (int)(ptr_x * dw / 320.0), py = dy + (int)(ptr_y * dh / 240.0);
        int n = dh / 22 < 14 ? 14 : dh / 22;
        for (int pass = 0; pass < 2; pass++) {   /* black under, white on top */
            int o = pass ? 0 : 1;
            SDL_SetRenderDrawColor(ren, pass ? 255 : 0, pass ? 255 : 0, pass ? 255 : 0, 255);
            for (int i = -o; i < n + o; i++) {
                int w = i < n * 7 / 10 ? i * 7 / 10 : (n - i) * 7 * 7 / 30;   /* widening, then closing */
                if (w < 0) w = 0;
                SDL_RenderDrawLine(ren, px - o, py + i, px + w + o, py + i);
            }
        }
    }
    if (g_cfg.show_fps && fps_now > 0) {
        char s[80];
        if (fps_shown > fps_now + 1) snprintf(s, sizeof s, "%.0f fps  (%s %.0f, %.1f ms)", fps_shown, tr("game"), fps_now, fps_worst_ms);
        else snprintf(s, sizeof s, "%.0f fps  %.1f ms", fps_now, fps_worst_ms);
        int fh = ch / 36 < 12 ? 12 : ch / 36;
        text_at(s, fh, (SDL_Rect){dx + dw - fh * 11, dy + fh / 2, fh * 11, fh * 2}, 0, (SDL_Color){235, 235, 235, 255}, 0);
        if (g_cfg.frame_graph) {
            /* the graph: a bar a frame, 50 ms the full height, a line at
             * full speed (16.7 ms) */
            int gw = fh * 10, gh = fh * 3, gx = dx + dw - fh * 11, gy = dy + fh * 2;
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 140);
            SDL_RenderFillRect(ren, &(SDL_Rect){gx, gy, gw, gh});
            for (int i = 0; i < FPS_RING; i++) {
                float ms = fps_ring[(fps_ring_at + i) % FPS_RING];
                int h = (int)(ms * (float)gh / 50.0f);
                if (h > gh) h = gh;
                if (h < 1) continue;
                int x0 = gx + i * gw / FPS_RING, x1 = gx + (i + 1) * gw / FPS_RING;
                if (ms > 25.0f) SDL_SetRenderDrawColor(ren, 235, 90, 70, 255);
                else if (ms > 18.5f) SDL_SetRenderDrawColor(ren, 235, 200, 80, 255);
                else SDL_SetRenderDrawColor(ren, 110, 210, 120, 255);
                SDL_RenderFillRect(ren, &(SDL_Rect){x0, gy + gh - h, x1 - x0 > 0 ? x1 - x0 : 1, h});
            }
            SDL_SetRenderDrawColor(ren, 235, 235, 235, 200);
            int ly = gy + gh - (int)(16.7f * (float)gh / 50.0f);
            SDL_RenderDrawLine(ren, gx, ly, gx + gw - 1, ly);
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
        }
    }
    if (g_cfg.fast_forward_hint && !g_cfg.skip_cutscenes && !menu_open && cutscene_frames > 90 && !ff_held()) {
        char hint[64];
        if (pad_ok && *ff_button_label()) snprintf(hint, sizeof hint, tr("Hold %s to fast-forward"), ff_button_label());
        else snprintf(hint, sizeof hint, "Hold Space to fast-forward");
        int fh = ch / 26 < 14 ? 14 : ch / 26;
        text_at(hint, fh, (SDL_Rect){dx, dy + dh - fh * 3, dw, fh * 2}, 1, (SDL_Color){240, 220, 160, 255}, 0);
    }
    {   /* the mods' captions over the game's picture words (captions.c) */
        GpuDisplay gd;
        gpu_display(&gd);
        const Caption *cs;
        int n = caption_shown(gd.x, gd.y, &cs);
        for (int i = 0; i < n; i++) {
            const Caption *c = &cs[i];
            int a = c->bright > 128 ? 128 : c->bright;
            if (a < 40) continue;
            SDL_Rect box = {dx + (int)(c->x * dw) - 1, dy + (int)(c->y * dh) - 1, (int)(c->w * dw) + 2, (int)(c->h * dh) + 2};
            if (box.w <= 0 || box.h <= 0) continue;
            SDL_SetRenderDrawColor(ren, (uint8_t)(c->r * a / 128), (uint8_t)(c->g * a / 128), (uint8_t)(c->b * a / 128), 255);
            SDL_RenderFillRect(ren, &box);
            int fh = box.h * 9 / 10;
            for (; fh >= 6; fh -= fh / 10 + 1) {
                int tw = 0, th = 0;
                if (font(fh) && !TTF_SizeUTF8(font(fh), c->text, &tw, &th) && tw <= box.w) break;
            }
            SDL_Color col = {(uint8_t)(c->tr * a / 128), (uint8_t)(c->tg * a / 128), (uint8_t)(c->tb * a / 128), 255};
            TTF_Font *f = font(fh);
            SDL_Surface *s = f ? TTF_RenderUTF8_Blended(f, c->text, col) : NULL;
            if (s) {
                SDL_Texture *t = SDL_CreateTextureFromSurface(ren, s);
                SDL_Rect d = {box.x + (box.w - s->w) / 2, box.y + (box.h - s->h) / 2, s->w, s->h};
                if (t) { SDL_RenderCopy(ren, t, NULL, &d); SDL_DestroyTexture(t); }
                SDL_FreeSurface(s);
            }
        }
    }
    if (toast[0] && SDL_GetTicks() < toast_until) {
        int fh = ch / 28 < 14 ? 14 : ch / 28;
        text_at(toast, fh, (SDL_Rect){dx + fh, dy + fh, dw - 2 * fh, fh * 4}, 0, (SDL_Color){235, 235, 235, 255}, 1);
    }
}

static int shot_pending;
static uint64_t present_wait;                 /* the last picture's SDL_RenderPresent (the refresh, with vsync) */
static void screenshot(void);
static void draw_popup(void);
/* ------------------------------------------------------------ the port's title and pause menus
 * (shell.c has the entries; here they're drawn and carried out) */
static double sh_scale(int *ox, int *oy) {      /* the 640 x 480 layout on the picture: one scale, centred */
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    double s = dh / 480.0;
    *ox = dx + dw / 2 - (int)(320 * s);
    *oy = dy;
    return s;
}

/* RESPeCt's title picture (title_art.c), behind the port's title menu
 * (respect_title): it fills the window, cut to fit; the menu's layout
 * then runs from the window's left edge, 480 high. */
unsigned char *port_decode_image(const void *data, size_t n, int *w, int *h);
const uint8_t *title_art_data(size_t *n);
static SDL_Texture *art_tex, *mark_tex;
static int art_w, art_h, art_failed, mark_w, mark_h;
static int title_art_on(void) { return g_cfg.respect_title && shell_mode() == SH_TITLE && !art_failed; }   /* (behind the settings too) */
int title_video_frame(double seconds, int bgr, const uint8_t **px, int *w, int *h);
static void draw_title_art(void) {
    static SDL_Texture *vtex;
    static Uint32 vlast;
    static int vgone;
    if (!vgone && g_cfg.title_video) {           /* the moving picture, when it plays */
        Uint32 now = SDL_GetTicks();
        const uint8_t *px;
        int w, h, r = title_video_frame(vlast ? (now - vlast) / 1000.0 : 0, 0, &px, &w, &h);
        vlast = now;
        if (r < 0) vgone = 1;
        else {
            if (!vtex) {
                vtex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, w, h);
                if (vtex) SDL_SetTextureScaleMode(vtex, SDL_ScaleModeLinear);
                r = 1;
            }
            if (!vtex) vgone = 1;
            else {
                if (r) SDL_UpdateTexture(vtex, NULL, px, w * 4);
                int cw, ch;
                SDL_GetRendererOutputSize(ren, &cw, &ch);
                double k = (double)cw / w > (double)ch / h ? (double)cw / w : (double)ch / h;
                int dw = (int)(w * k + 0.5), dh = (int)(h * k + 0.5);
                SDL_RenderCopy(ren, vtex, NULL, &(SDL_Rect){dw - cw > 0 ? -(dw - cw) * 3 / 4 : 0, (ch - dh) / 2, dw, dh});
                return;
            }
        }
    }
    if (!art_tex && !art_failed) {
        size_t n;
        const uint8_t *d = title_art_data(&n);
        unsigned char *px = port_decode_image(d, n, &art_w, &art_h);
        if (px) art_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, art_w, art_h);
        if (art_tex) { SDL_SetTextureScaleMode(art_tex, SDL_ScaleModeLinear); SDL_UpdateTexture(art_tex, NULL, px, art_w * 4); }
        else art_failed = 1;
        free(px);
        if (art_failed) { rt_log("title: the title picture didn't load"); return; }
    }
    int cw, ch;
    SDL_GetRendererOutputSize(ren, &cw, &ch);
    double k = (double)cw / art_w > (double)ch / art_h ? (double)cw / art_w : (double)ch / art_h;
    int w = (int)(art_w * k + 0.5), h = (int)(art_h * k + 0.5);
    /* cut mostly from the left (the dark street): the scene on the right is kept */
    int x = w - cw > 0 ? -(w - cw) * 3 / 4 : 0;
    SDL_RenderCopy(ren, art_tex, NULL, &(SDL_Rect){x, (ch - h) / 2, w, h});
}
/* The title menu's 640 x 480 layout: from the left of the window (the
 * port's picture) or of the game's 4:3 picture. */
static double sh_title_origin(int *ox, int *oy) {
    int x, y, w, h;
    if (title_art_on()) { SDL_GetRendererOutputSize(ren, &w, &h); x = 0; y = 0; }
    else picture_area(&x, &y, &w, &h);
    *ox = x;
    *oy = y;
    return h / 480.0;
}
static int shell_title_hover(void) {             /* the menu pointer (the game's 320 x 240) on the title menu */
    int dx, dy, dw, dh, ox, oy;
    picture_area(&dx, &dy, &dw, &dh);
    double s = sh_title_origin(&ox, &oy);
    return shell_hover_at((dx + ptr_x * dw / 320.0 - ox) / s, (dy + ptr_y * dh / 240.0 - oy) / s);
}

static int shell_hover_at(double x, double y) {   /* x, y: the 640 x 480 layout */
    for (int i = 0; i < shell_count(); i++) {
        int lx, ly, lw, lh;
        shell_layout(i, &lx, &ly, &lw, &lh);
        if (x >= lx && x < lx + lw && y >= ly && y < ly + lh) return i;
    }
    return -1;
}

static void sh_items(int ox, int oy, double s, int centred) {
    int sel = shell_sel();
    for (int i = 0; i < shell_count(); i++) {
        const ShellItem *it = shell_item(i);
        int lx, ly, lw, lh;
        shell_layout(i, &lx, &ly, &lw, &lh);
        SDL_Rect r = {ox + (int)(lx * s), oy + (int)(ly * s), (int)(lw * s), (int)(lh * s)};
        int px = (int)(lh * s * 0.62);
        SDL_Color col = !it->enabled ? (SDL_Color){90, 90, 96, 255} : i == sel ? (SDL_Color){255, 255, 255, 255} : (SDL_Color){178, 178, 186, 255};
        if (i == sel && it->enabled) {
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 22);
            SDL_RenderFillRect(ren, &r);
            SDL_SetRenderDrawColor(ren, 200, 30, 42, 255);
            SDL_RenderFillRect(ren, &(SDL_Rect){r.x, r.y, (int)(4 * s) > 2 ? (int)(4 * s) : 2, r.h});
        }
        if (centred) text_at(it->label, px, r, 1, col, 0);
        else {
            SDL_Rect t = {r.x + (int)(16 * s), r.y, r.w, r.h};
            TTF_Font *f = font(px);
            int tw = 0, th = px;
            if (f) TTF_SizeUTF8(f, tr(it->label), &tw, &th);
            t.y = r.y + (r.h - th) / 2;
            text_at(it->label, px, t, 0, col, 0);
        }
    }
}

/* The title's lettering (Anton, built in: title_art.c). */
const uint8_t *title_font_data(size_t *n);
static TTF_Font *title_font(void) {
    static TTF_Font *f;
    static int tried;
    if (!f && !tried) {
        tried = 1;
        size_t n;
        const uint8_t *d = title_font_data(&n);
        f = TTF_OpenFontRW(SDL_RWFromConstMem(d, (int)n), 1, 120);
    }
    return f ? f : font(63);
}
/* Text drawn big: made large and scaled to h pixels high (the title font, or the panel's). */
static int text_big_f(TTF_Font *f, const char *str, int x, int y, int h, SDL_Color col, int shadow);
static void text_big(const char *str, int x, int y, int h, SDL_Color col, int shadow) { text_big_f(font(63), str, x, y, h, col, shadow); }
static int text_big_f(TTF_Font *f, const char *str, int x, int y, int h, SDL_Color col, int shadow) {
    int drawn = 0;
    if (!f) return 0;
    SDL_Surface *surf = TTF_RenderUTF8_Blended(f, tr(str), (SDL_Color){255, 255, 255, 255});
    if (!surf) return 0;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, surf);
    if (t) {
        int w = surf->w * h / surf->h;
        SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
        if (shadow) {
            SDL_SetTextureColorMod(t, 0, 0, 0);
            SDL_SetTextureAlphaMod(t, 170);
            SDL_RenderCopy(ren, t, NULL, &(SDL_Rect){x + shadow, y + shadow, w, h});
            SDL_SetTextureAlphaMod(t, 255);
        }
        SDL_SetTextureColorMod(t, col.r, col.g, col.b);
        SDL_RenderCopy(ren, t, NULL, &(SDL_Rect){x, y, w, h});
        SDL_DestroyTexture(t);
        drawn = w;
    }
    SDL_FreeSurface(surf);
    return drawn;
}
static void draw_title_words(int ox, int oy, double s) {
    int x = ox + (int)(60 * s);
    TTF_Font *tf = title_font();
    int w = text_big_f(tf, "RESPeCt", x, oy + (int)(46 * s), (int)(118 * s), (SDL_Color){214, 18, 22, 255}, (int)(4 * s));
    text_big_f(tf, "RESIDENT EVIL SURVIVOR", x + (int)(3 * s), oy + (int)(162 * s), (int)(32 * s), (SDL_Color){206, 206, 212, 255}, (int)(2 * s));
    (void)w;
    int cw, ch;
    SDL_GetRendererOutputSize(ren, &cw, &ch);
    text_big("Resident Evil Survivor \xC2\xA9 CAPCOM CO., LTD. 2000. RESPeCt is an unofficial fan-made PC port.",
             x, ch - (int)(26 * s), (int)(12 * s), (SDL_Color){150, 150, 158, 255}, 1);
}

static void shell_draw_title(void) {
    int ox, oy;
    double s = sh_title_origin(&ox, &oy);
    int dh = (int)(480 * s), sw = (int)(330 * s);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    for (int x = 0; x < sw; x++) {               /* a shade down the left, for the words to stand on */
        int a = 170 - 170 * x / sw;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, (Uint8)a);
        SDL_RenderDrawLine(ren, ox + x, oy, ox + x, oy + dh - 1);
    }
    if (title_art_on()) draw_title_words(ox, oy, s);
    sh_items(ox, oy, s, 0);
    int bright = shell_title_bright();
    if (bright < 255) {                          /* leaving: fading out with the game's title */
        SDL_SetRenderDrawColor(ren, 0, 0, 0, (Uint8)(255 - bright));
        SDL_RenderFillRect(ren, NULL);
    }
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
}

static void shell_draw_pause(void) {
    int ox, oy;
    double s = sh_scale(&ox, &oy);
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 150);
    SDL_RenderFillRect(ren, &(SDL_Rect){dx, dy, dw, dh});
    int x0, y0, w0, h0, xn, yn, wn, hn;
    shell_layout(0, &x0, &y0, &w0, &h0);
    shell_layout(shell_count() - 1, &xn, &yn, &wn, &hn);
    SDL_Rect panel = {ox + (int)((x0 - 30) * s), oy + (int)((y0 - 70) * s), (int)((w0 + 60) * s), (int)((yn + hn - y0 + 96) * s)};
    SDL_SetRenderDrawColor(ren, 14, 14, 18, 235);
    SDL_RenderFillRect(ren, &panel);
    SDL_SetRenderDrawColor(ren, 200, 30, 42, 255);
    SDL_RenderFillRect(ren, &(SDL_Rect){panel.x, panel.y, panel.w, (int)(3 * s) > 2 ? (int)(3 * s) : 2});
    text_at("PAUSED", (int)(26 * s), (SDL_Rect){panel.x, panel.y + (int)(14 * s), panel.w, (int)(40 * s)}, 1, (SDL_Color){255, 255, 255, 255}, 0);
    sh_items(ox, oy, s, 1);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
}

static void title_snap_path(char *out, size_t n) {
    char sub[1100];
    snprintf(sub, sizeof sub, "%ssaves", base_dir);
    mkdir(sub, 0755);
    snprintf(out, n, "%s/title-screen.sav", sub);
}

/* Each frame: the title kept to go back to (once a session, the first time
 * its main menu is up), and what the menus can offer. */
static void shell_tick(void) {
    static int snap_taken;
    static uint32_t checked;
    if (!snap_taken && shell_title_up() && g_frame > 400) {
        char p[1200];
        title_snap_path(p, sizeof p);
        ss_quiet = 1;
        ss_request_save(p);
        snap_taken = 1;
    }
    if (g_frame - checked >= 30 || shell_mode() == SH_PAUSE) {
        checked = g_frame;
        int any = 0;
        for (int n = 1; n <= SAVE_SLOTS && !any; n++) {
            char path[1200];
            struct stat st;
            slot_path(n, path, sizeof path);
            any = !stat(path, &st);
        }
        shell_set_have(any, snap_taken);
    }
}

static void shell_do(int a) {
    switch (a) {
    case SA_CONTINUE: pick_latest_slot(); quick_load(); break;
    case SA_SETTINGS: shell_close(); menu_toggle(); break;
    case SA_QUIT: quit = 1; break;
    case SA_RESUME: shell_close(); break;
    case SA_STATUS: shell_close(); shell_inject = 4; shell_inject_bits = PS_START; break;
    case SA_GAME_OPTIONS: shell_close(); shell_inject = 4; shell_inject_bits = PS_SELECT; break;
    case SA_QUICK_SAVE: shell_close(); quick_save(); break;
    case SA_QUICK_LOAD: shell_close(); quick_load(); break;
    case SA_TO_TITLE: {
        char p[1200];
        title_snap_path(p, sizeof p);
        shell_close();
        ss_quiet = 1;
        ss_request_load(p);
        break;
    }
    default: break;
    }
}

static void paint_with(void (*over)(void)) {
    int fresh = make_tex();
    if (picture_on_tex && fresh && tex && !rgpu_gl_show(tex, frame_w, frame_h)) picture_on_tex = 0;   /* (a new texture: the card's picture again) */
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (tex) {
        if (!picture_on_tex) SDL_UpdateTexture(tex, NULL, frame_buf, frame_w * 4);
        int dx, dy, dw, dh;
        picture_area(&dx, &dy, &dw, &dh);
        SDL_Rect d = {dx, dy, dw, dh};
        if (title_art_on()) draw_title_art();    /* the port's picture in place of the game's */
        if (!title_art_on() && !inv_shown()) SDL_RenderCopy(ren, tex, NULL, &d);
    }
    if (!inv_shown() && shell_mode() != SH_TITLE) {   /* RESPeCt's HUD (inv.c): its blocks over the picture */
        static SDL_Texture *ht[HUD_BLOCKS];
        static int htw[HUD_BLOCKS], hth[HUD_BLOCKS];
        int dx, dy, dw, dh;
        picture_area(&dx, &dy, &dw, &dh);
        for (int i = 0; i < HUD_BLOCKS; i++) {
            int x, y, w, h;
            const uint32_t *c = inv_hud_block(i, dw, dh, &x, &y, &w, &h);
            if (!c) continue;
            if (!ht[i] || htw[i] != w || hth[i] != h) {
                if (ht[i]) SDL_DestroyTexture(ht[i]);
                ht[i] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
                if (ht[i]) SDL_SetTextureBlendMode(ht[i], SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                                                                                    SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD));
                htw[i] = w;
                hth[i] = h;
            }
            if (!ht[i]) continue;
            SDL_UpdateTexture(ht[i], NULL, c, w * 4);
            SDL_Rect r = {dx + x, dy + y, w, h};
            SDL_RenderCopy(ren, ht[i], NULL, &r);
        }
    }
    if (inv_shown()) {                           /* RESPeCt's inventory (inv.c): its canvas over the whole window */
        static SDL_Texture *itex;
        static int iw, ih;
        int cw2, ch2, dirty;
        SDL_GetRendererOutputSize(ren, &cw2, &ch2);
        const uint32_t *c = inv_render(cw2, ch2, &dirty);
        if (c) {
            if (!itex || iw != cw2 || ih != ch2) {
                if (itex) SDL_DestroyTexture(itex);
                itex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, cw2, ch2);
                iw = cw2;
                ih = ch2;
            }
            if (itex) {
                SDL_UpdateTexture(itex, NULL, c, cw2 * 4);
                SDL_RenderCopy(ren, itex, NULL, NULL);
            }
        }
    } else {                                     /* the game's map in RESPeCt's page: the page round its picture */
        static SDL_Texture *mtex;
        static int mw, mh;
        int cw2, ch2, hx, hy, hw, hh;
        SDL_GetRendererOutputSize(ren, &cw2, &ch2);
        const uint32_t *c = inv_map_render(cw2, ch2, g_widescreen, &hx, &hy, &hw, &hh);
        if (c) {
            if (!mtex || mw != cw2 || mh != ch2) {
                if (mtex) SDL_DestroyTexture(mtex);
                mtex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, cw2, ch2);
                if (mtex) SDL_SetTextureBlendMode(mtex, SDL_BLENDMODE_BLEND);
                mw = cw2;
                mh = ch2;
            }
            if (mtex) {
                SDL_UpdateTexture(mtex, NULL, c, cw2 * 4);
                SDL_RenderCopy(ren, mtex, NULL, NULL);
            }
        }
    }
    if (shot_pending) { shot_pending = 0; screenshot(); }
    draw_overlays();
    draw_popup();
    if (over) over();
    uint64_t t = SDL_GetPerformanceCounter();
    SDL_RenderPresent(ren);
    present_wait = SDL_GetPerformanceCounter() - t;
}
static void paint(void) { paint_with(NULL); }

/* F12: the picture as shown (without the messages over it), as
 * screenshots/RESPeCt_<date>_<time>.bmp: taken in paint, before the
 * picture goes to the screen. */
static void screenshot(void) {
    int w, h;
    SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return;
    char path[1200];
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    snprintf(path, sizeof path, "%sscreenshots", base_dir);
    mkdir(path, 0755);
    size_t l = strlen(path);
    strftime(path + l, sizeof path - l, "/RESPeCt_%Y-%m-%d_%H-%M-%S.bmp", &tm);
    int ok = !SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) && !SDL_SaveBMP(s, path);
    SDL_FreeSurface(s);
    rt_log("screenshot: %s %s", path, ok ? "saved" : "couldn't be written");
    log_spot("screenshot");                      /* (and to mark something seen, in a report) */
    show_toast(ok ? "Screenshot saved in the screenshots folder" : "Couldn't save the screenshot");
}

static void toggle_hd_textures(void) {
    if (!texpack_loaded()) { show_toast("No HD texture pack found next to the game"); return; }
    g_cfg.hd_textures = !g_cfg.hd_textures;
    g_hd_textures = g_cfg.hd_textures;
    save_settings();
    show_toast(g_hd_textures ? "HD textures on" : "HD textures off");
}

/* ------------------------------------------------------------ settings panel
 * F1 (or L3 + R3 on a controller): the Windows version's settings, page
 * for page; the game pauses while it's open. */
enum { IT_FLOAT, IT_INT, IT_BOOL, IT_SCALE, IT_KEY, IT_SLOT, IT_ACTION, IT_FOV, IT_PADBIND, IT_GAMETYPE, IT_LANG };   /* IT_GAMETYPE: the game's own setting (a halfword in its memory, val = the address), Type A, B... */
typedef struct {
    int page, type;
    const char *section;         /* the heading it's under on its page */
    const char *label;
    void *val;
    double lo, hi, step;
    const char *hint;
} MenuItem;

static const char *page_names[] = {"Controls", "Controller", "Display", "Graphics", "Audio", "Keys", "Saves", "Game & cheats", "Mods", "Achievements", "Quit", "BioRand characters"};
#define NPAGES 11
#define QUIT_PAGE 10                              /* back to the title, or close RESPeCt */
#define ACH_PAGE 9                                /* the achievement list: no settings, a list to scroll */
static int ach_scroll, ach_count;
static int ach_src;                               /* the list shown: 0 RetroAchievements, 1 Recomp Launcher */
static SDL_Rect ach_src_rect[2];
#define MAX_ITEMS 3400
static MenuItem items[MAX_ITEMS];
static int nitems;
static int menu_page, menu_sel, menu_binding = -1, menu_bind_armed, menu_pad_fresh;
static int was_captured;
static SDL_Rect item_rect[MAX_ITEMS], ctrl_rect[MAX_ITEMS], tab_rect[NPAGES];
static int menu_scroll;                         /* the first line shown of a long page */
static int menu_follow = 1;                     /* the page scrolls to the chosen setting (not after the wheel or the bar) */
static SDL_Rect sb_track, sb_thumb;             /* the page's scroll bar (w 0: none) */
static int slide_drag = -1;                    /* the slider being dragged: only that one moves, whatever the mouse passes over */
static int sb_drag = -1, sb_range, sb_vis;      /* dragging its thumb (where it was grabbed); lines it scrolls over, lines shown */
static void menu_toggle(void);

static const char *action_labels[ACT_COUNT] = {
    "Move forward", "Move back", "Strafe left", "Strafe right", "Sprint", "Quick search",
    "OK / examine (Cross)", "OK (Triangle)", "Cancel (Square)", "Circle (unused by the game)", "Status screen (Start)",
    "Map (Select)", "Target (R1)", "L2", "R2", "Reload", "Strafe (hold, light gun)"};

static const char *cur_section = "";
static void sect(const char *name) { cur_section = name; }
static void add_item(int page, int type, const char *label, void *val, double lo, double hi, double step,
                     const char *hint) {
    if (nitems >= MAX_ITEMS) { rt_log("settings: too many entries (%s left out)", label); return; }
    items[nitems++] = (MenuItem){page, type, cur_section, label, val, lo, hi, step, hint};
}

/* The Mods page: each mod folder on or off (mods/disabled.txt, read on
 * the next start), the mods' options and the language builders. */
#define MAX_MENU_MODS 24
static char mod_names[MAX_MENU_MODS][96];
static int mod_on[MAX_MENU_MODS], mod_on_was[MAX_MENU_MODS], nmenu_mods;

static int mod_disabled(const char *name) {
    extern char g_mods_dir[1024];
    char p[1100], line[256];
    snprintf(p, sizeof p, "%s/disabled.txt", g_mods_dir);
    FILE *f = fopen(p, "r");
    int off = 0;
    while (f && !off && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        off = !strcasecmp(line, name);
    }
    if (f) fclose(f);
    return off;
}

static void mods_list(void) {
    extern char g_mods_dir[1024];
    nmenu_mods = 0;
    DIR *d = opendir(g_mods_dir);
    struct dirent *de;
    while (d && (de = readdir(d)) && nmenu_mods < MAX_MENU_MODS) {
        char p[1400];
        struct stat st;
        if (de->d_name[0] == '.' || de->d_name[0] == '_') continue;
        snprintf(p, sizeof p, "%s/%s", g_mods_dir, de->d_name);
        if (stat(p, &st) || !S_ISDIR(st.st_mode)) continue;
        snprintf(mod_names[nmenu_mods], sizeof mod_names[0], "%s", de->d_name);
        mod_on[nmenu_mods] = mod_on_was[nmenu_mods] = !mod_disabled(de->d_name);
        nmenu_mods++;
    }
    if (d) closedir(d);
}

static void mods_save(void) {
    extern char g_mods_dir[1024];
    int changed = 0;
    for (int i = 0; i < nmenu_mods; i++) changed |= mod_on[i] != mod_on_was[i];
    if (!changed) return;
    char p[1100];
    snprintf(p, sizeof p, "%s/disabled.txt", g_mods_dir);
    FILE *f = fopen(p, "w");
    if (!f) { show_toast("Couldn't write mods/disabled.txt"); return; }
    fputs("# Mods switched off (one folder name a line), from the Mods page of the settings.\n", f);
    for (int i = 0; i < nmenu_mods; i++) if (!mod_on[i]) fprintf(f, "%s\n", mod_names[i]);
    fclose(f);
    for (int i = 0; i < nmenu_mods; i++) mod_on_was[i] = mod_on[i];
    show_toast("Mods: the change applies when RESPeCt starts again");
}

static int first_on_page(int page);
#include "biomenu.inc"

static void menu_build(void) {
    if (nitems) return;
    sect("Mouse");
    add_item(0, IT_FLOAT, "Turn sensitivity", &g_cfg.sens_x, 0.1, 5.0, 0.1, "How fast the mouse turns you.");
    add_item(0, IT_FLOAT, "Look sensitivity", &g_cfg.sens_y, 0.1, 5.0, 0.1, "How fast the mouse looks up and down.");
    add_item(0, IT_BOOL, "Invert look", &g_cfg.invert_y, 0, 1, 1, "On: pushing the mouse forward looks down.");
    add_item(0, IT_INT, "Look up/down limit", &g_cfg.look_limit, 10, 85, 5, "How far you can look up or down, in degrees.");
    sect("Menus");
    add_item(0, IT_BOOL, "Mouse in menus", &g_cfg.menu_mouse, 0, 1, 1,
             "A pointer in the game's menus: click to choose, right click to go back, the wheel scrolls.");
    add_item(0, IT_INT, "Menu cursor distance", &g_cfg.menu_mouse_step, 40, 800, 20,
             "On the few screens without a pointer: mouse movement per menu step. Lower = faster cursor.");
    sect("Light gun");
    add_item(0, IT_BOOL, "Light gun", &g_cfg.light_gun, 0, 1, 1,
             "The mouse is a GunCon, as on the European release: aim and left click to shoot. Right click or forward walks, left/right turn, Start opens the status screen.");
    add_item(0, IT_BOOL, "Light gun sight", &g_cfg.light_gun_sight, 0, 1, 1,
             "The cursor shown as a cross while the light gun aims. Off: no sight, as on the console.");
    add_item(0, IT_BOOL, "Move while aiming", &g_cfg.light_gun_move, 0, 1, 1,
             "With the light gun, the movement keys or d-pad walk, sprint and turn while you aim and shoot; hold the Strafe key (Left Alt) and left and right strafe. Off: as on the console, you walk by shooting off screen.");
    add_item(0, IT_BOOL, "Right button walks", &g_cfg.light_gun_right_walk, 0, 1, 1,
             "With the light gun, the right mouse button walks forward (hold to run, twice quickly to step back). Off: it does what the Keys page binds it to.");
    sect("Controller");
    add_item(1, IT_BOOL, "Controller", &g_cfg.pad_enabled, 0, 1, 1,
             "Game controllers (Xbox, PlayStation and others SDL knows). Buttons can be changed in resurv.ini, [controller].");
    add_item(1, IT_INT, "Controller turn speed", &g_cfg.pad_look_speed, 50, 1000, 25, "Degrees per second with the right stick all the way over.");
    add_item(1, IT_INT, "Controller look speed", &g_cfg.pad_look_speed_y, 50, 1000, 25, "Up and down, degrees per second at full tilt.");
    add_item(1, IT_BOOL, "Controller invert look", &g_cfg.pad_invert_y, 0, 1, 1, "On: pushing the right stick up looks down.");
    add_item(1, IT_INT, "Controller vibration (%)", &g_cfg.pad_vibration, 0, 100, 10,
             "How strongly the controller vibrates when the game shakes it (firing, attacks, events), as a DualShock would. 0 turns it off.");
    add_item(1, IT_INT, "Controller dead zone", &g_cfg.pad_deadzone, 0, 50, 1, "How much stick movement around the centre is ignored, in %.");
    sect("The game's button layout");
    add_item(1, IT_GAMETYPE, "Button layout", (void *)(uintptr_t)0x80062DD4u, 0, 2, 1,
             "The game's own layouts (its Options > Key Config): which buttons walk, turn and run. Your keys and controller buttons go through it. Kept in the game's save.");
    add_item(1, IT_GAMETYPE, "Light gun button layout", (void *)(uintptr_t)0x80062DD6u, 0, 1, 1,
             "The game's layouts for the light gun: B swaps its two side buttons. Kept in the game's save.");
    sect("Buttons");
    for (int b = 0; b < PADB_COUNT; b++)
        add_item(1, IT_PADBIND, g_pad_button_labels[b], (void *)(intptr_t)b, 0, PAD_ACTION_COUNT - 1, 1,
                 "What this controller button does. Left/Right or click: choose. Saved in resurv.ini, [controller].");
    sect("Language");
    add_item(2, IT_LANG, "Language", &g_cfg.language, 0, LANG_COUNT - 1, 1,
             "RESPeCt's own menus and messages. Automatic: the game's own language (its disc's, or a language mod's), else English.");
    sect("Window");
    add_item(2, IT_BOOL, "Fullscreen", &g_cfg.fullscreen, 0, 1, 1, "F11 or Alt+Enter also switches.");
    add_item(2, IT_BOOL, "Vsync", &g_cfg.vsync, 0, 1, 1,
             "Show each picture at the screen's refresh: no tearing. Applies on the next start.");
    add_item(2, IT_BOOL, "Smooth scaling", &g_cfg.smooth_scaling, 0, 1, 1, "Smooth the picture when scaling it to the window.");
    sect("Picture");
    add_item(2, IT_BOOL, "Graphics card", &g_cfg.graphics_card, 0, 1, 1,
             "Draw with the graphics card (OpenGL 4.3): much faster, and resolutions up to 8x. HD texture packs are supported.");
    add_item(2, IT_SCALE, "Resolution", &g_cfg.resolution_scale, 1, 8, 1,
             "Internal rendering resolution. Higher is sharper and needs a faster PC (above 4x: graphics card).");
    add_item(2, IT_BOOL, "Auto resolution", &g_cfg.auto_resolution, 0, 1, 1,
             "Lower the resolution by itself when this PC can't keep the game at full speed (it's drawn by the processor, not the graphics card).");
    add_item(2, IT_BOOL, "Widescreen (experimental)", &g_cfg.widescreen, 0, 1, 1,
             "16:9: a wider view of the 3D scene; the HUD keeps its shape. Some full-screen menus are stretched.");
    add_item(2, IT_FOV, "Field of view", &g_cfg.field_of_view, 60, 110, 5,
             "How wide you see, across a 4:3 screen (widescreen adds more). Original is about 61 degrees.");
    add_item(2, IT_INT, "Brightness (%)", &g_cfg.brightness, 50, 200, 5,
             "100 is as the PlayStation shows it. Higher lifts the dark parts of the picture.");
    add_item(2, IT_BOOL, "Show frame rate", &g_cfg.show_fps, 0, 1, 1,
             "Pictures a second in the corner, Smooth camera's extra ones included. In brackets, the game's own speed: 60 is full speed, with the slowest frame of the last half second.");
    add_item(2, IT_BOOL, "Frame-time graph", &g_cfg.frame_graph, 0, 1, 1,
             "With the frame rate: how long each of the last two seconds' frames took. The line is full speed; bars above it are slow frames.");
    sect("3D");
    add_item(3, IT_BOOL, "Perspective-correct textures", &g_cfg.perspective, 0, 1, 1,
             "Textures stay straight on big walls and floors instead of bending and swimming as you move (the PlayStation can't do this). At 2x and higher, close floors and walls also stay whole instead of jumping as the game splits them.");
    add_item(3, IT_BOOL, "Steady 3D", &g_cfg.subpixel, 0, 1, 1, "Smoother geometry without the PlayStation wobble.");
    add_item(3, IT_BOOL, "Depth fix", &g_cfg.depth_buffer, 0, 1, 1,
             "Keeps the back of a model from showing through its front (faces, legs), which shows at higher resolutions.");
    add_item(3, IT_BOOL, "Close model gaps", &g_cfg.gap_fill, 0, 1, 1,
             "Close the hair-thin gaps between models' parts and where walls meet, which flicker as things move at higher resolutions. Outlines stay as they are.");
    add_item(3, IT_BOOL, "Smooth camera", &g_cfg.smooth_camera, 0, 1, 1,
             "With the graphics card, on a screen faster than 60 Hz: turning and walking are drawn at the screen's refresh rate, not the game's 30 frames a second.");
    add_item(3, IT_BOOL, "Smooth movement (experimental)", &g_cfg.smooth_motion, 0, 1, 1,
             "With the graphics card and Steady 3D: enemies, people, doors, smoke, blood and screen fades move at your screen's refresh rate too, between the game's own frames. Best with Smooth camera on.");
    sect("Colour and textures");
    add_item(3, IT_BOOL, "Smooth textures", &g_cfg.smooth_textures, 0, 1, 1,
             "Smooth the game's own textures on 3D surfaces at 2x and higher, as the PC version draws them, instead of square texels.");
    add_item(3, IT_BOOL, "24-bit colour", &g_cfg.true_color, 0, 1, 1,
             "Shade and blend the picture in 24-bit colour at 2x and higher, as the PC version does, instead of the PlayStation's 15 bits: smooth gradients, no banding in the dark.");
    if (texpack_loaded())
    add_item(3, IT_BOOL, "HD textures", &g_cfg.hd_textures, 0, 1, 1,
                 "Draw the game's textures from the HD texture pack next to the game (shows at resolution 2x and up). F2 also switches.");
    add_item(3, IT_BOOL, "Upscale movies", &g_cfg.movie_upscaling, 0, 1, 1,
             "Movies are only 320x240: scale them up to the internal resolution smoothly, softening the compression blocks.");
    sect("Volume");
    add_item(4, IT_INT, "Master volume (%)", &g_cfg.volume, 0, 100, 5, "Everything: sound effects, voices and music.");
    add_item(4, IT_INT, "Music & voices (%)", &g_cfg.music_volume, 0, 100, 5, "Music and speech streamed from the disc.");
    add_item(4, IT_INT, "Sound effects (%)", &g_cfg.sfx_volume, 0, 100, 5, "Guns, footsteps, zombies, everything else.");
    sect("Mixing");
    add_item(4, IT_BOOL, "Limiter", &g_cfg.limiter, 0, 1, 1,
             "Turns loud moments down smoothly instead of letting them distort (clip). Recommended.");
    add_item(4, IT_INT, "Same sound at once", &g_cfg.same_sound_limit, 0, 8, 1,
             "How many copies of one sound effect may play together (a swarm of bugs starts dozens). 0 = no limit, as on the PlayStation.");
    add_item(4, IT_BOOL, "Mono", &g_cfg.audio_mono, 0, 1, 1, "Both speakers play the same sound (the game's Monaural). Off: stereo.");
    for (int a = 0; a < ACT_COUNT; a++) {
        sect(a < 5 ? "Movement" : "Actions");
    add_item(5, IT_KEY, action_labels[a], (void *)(intptr_t)a, 0, 0, 0,
                 "Enter or click: choose a new key (it replaces the first one). Delete: drop the extra keys.");
    }
    sect("Quick save");
    add_item(6, IT_SLOT, "Slot", &save_slot, 1, SAVE_SLOTS, 1,
             "Pick a slot with Left/Right (Shift: 10 at a time), or F6/F7 at any time. F5 saves to it and F9 loads it, even without this panel.");
    add_item(6, IT_ACTION, "Save here", (void *)1, 0, 0, 0, "Save the game exactly as it is now into this slot.");
    add_item(6, IT_ACTION, "Load this slot", (void *)2, 0, 0, 0, "Go back to the moment this slot was saved.");
    sect("Startup");
    add_item(7, IT_BOOL, "Skip intro", &g_cfg.skip_intro, 0, 1, 1, "Fast-forward the logos and warnings at startup.");
    add_item(7, IT_BOOL, "Fast-forward hint", &g_cfg.fast_forward_hint, 0, 1, 1, "Show \"Hold Space to fast-forward\" (Y on a controller) during cutscenes.");
    add_item(7, IT_BOOL, "Skip door transitions", &g_cfg.skip_doors, 0, 1, 1, "Room changes go by on their own, without being shown.");
    add_item(7, IT_BOOL, "Skip cutscenes", &g_cfg.skip_cutscenes, 0, 1, 1,
             "Cuts cutscenes the game lets you skip at once, as pressing Start does; the others pass without being shown.");
    add_item(7, IT_BOOL, "Quick turn", &g_cfg.quick_turn, 0, 1, 1, "Sprint pressed while stepping back (or both together) turns you around, as in Resident Evil 3. Sprint held first doesn't.");
    add_item(7, IT_BOOL, "Quick turn with the light gun", &g_cfg.quick_turn_gun, 0, 1, 1, "The same with the light gun (its Move while aiming keys).");
    add_item(7, IT_BOOL, "Exploding heads", &g_cfg.exploding_heads, 0, 1, 1, "A zombie's head bursts when a shot at it kills. Off: heads stay on, as the game was sold.");
    add_item(7, IT_BOOL, "Zombies lose arms", &g_cfg.arms_off, 0, 1, 1,
             "Shots can take a zombie's arm off, at the elbow or the shoulder: Capcom's own code, left unused in the game. Each whole arm gone makes it take more damage. Off: as the game was sold.");
    sect("Leave the game");
    add_item(QUIT_PAGE, IT_ACTION, "Quit to title", (void *)11, 0, 0, 0, "Leave the game and go back to the title screen. Anything not saved is lost.");
    add_item(QUIT_PAGE, IT_ACTION, "Close RESPeCt", (void *)10, 0, 0, 0, "Close the game. Anything not saved is lost.");
    sect("Cheats");
    add_item(7, IT_BOOL, "God mode", &g_cfg.god_mode, 0, 1, 1, "Your health stays full.");
    add_item(7, IT_BOOL, "Infinite ammo", &g_cfg.infinite_ammo, 0, 1, 1,
             "The magazine never runs down and no ammo is used. Overrides No reload.");
    add_item(7, IT_BOOL, "No reload", &g_cfg.no_reload, 0, 1, 1,
             "The magazine is refilled from your spare ammo as you fire, so you never reload. Ammo is still used up.");
    add_item(7, IT_ACTION, "Give all weapons", (void *)3, 0, 0, 0,
             "Adds every weapon to your inventory, loaded, with plenty of ammo for each.");
    sect("Modifiers");
    add_item(7, IT_INT, "Enemy health (%)", &g_cfg.enemy_health, 25, 400, 25,
             "How much damage enemies and bosses take before they go down. 100 is the game as Capcom made it.");
    add_item(7, IT_INT, "Enemy damage (%)", &g_cfg.enemy_damage, 25, 400, 25,
             "How hard enemies hit you. 100 is the game as Capcom made it.");
    add_item(7, IT_INT, "Ammo found (%)", &g_cfg.ammo_found, 25, 400, 25,
             "How many rounds a box of ammunition holds when you pick it up. 100 is the game as Capcom made it.");
    add_item(7, IT_INT, "Player speed (%)", &g_cfg.player_speed, 50, 200, 10,
             "How fast you walk and run. 100 is the game as Capcom made it.");
    add_item(7, IT_ACTION, "Debug menu", (void *)9, 0, 0, 0,
             "From the title screen: opens the debug menu Capcom left on the disc. Circle or Cross picks a stage; hold R1 "
             "and use the d-pad for any stage and room; Start plays the movies. It and the modifiers put achievements in casual mode.");
    sect("RESPeCt's own screens");
    add_item(8, IT_BOOL, "RESPeCt title menu", &g_cfg.respect_menu, 0, 1, 1,
             "RESPeCt's own menu on the title screen (Continue, New Game, Load Game, Settings, Quit). Off: the game's own wheel.");
    add_item(8, IT_BOOL, "RESPeCt title picture", &g_cfg.respect_title, 0, 1, 1,
             "RESPeCt's own widescreen picture behind its title menu. Off: RESPeCt's menu over the game's original title picture.");
    add_item(8, IT_BOOL, "Moving title picture", &g_cfg.title_video, 0, 1, 1,
             "The title picture moves (rain, fire, smoke). Off: a still picture.");
    add_item(8, IT_BOOL, "RESPeCt inventory", &g_cfg.respect_inventory, 0, 1, 1,
             "RESPeCt's own inventory screen: the items in a grid, double-click to use or equip, drag one onto another to combine. Off: the game's own.");
    add_item(8, IT_BOOL, "RESPeCt HUD", &g_cfg.respect_hud, 0, 1, 1,
             "RESPeCt's own HUD: the condition's trace and word bottom left, the weapon and its rounds bottom right. Off: the game's own.");
    add_item(8, IT_BOOL, "RESPeCt reticle", &g_cfg.respect_reticle, 0, 1, 1,
             "RESPeCt's own aiming reticle: a dot and four fine arms. Off: the game's yellow cross.");
    bio_section();
    mods_list();
    sect("Installed mods");
    for (int i = 0; i < nmenu_mods; i++)
    add_item(8, IT_BOOL, mod_names[i], &mod_on[i], 0, 1, 1,
                 "This mod's files (folder mods/...). PC version mods go in as they are. Applies on the next start; what each file did is in resurv.log.");
    sect("Options");
    add_item(8, IT_BOOL, "Bigger enemy models (experimental)", &g_cfg.dynamic_mod_buffers, 0, 1, 1,
             "Enemy models and animations bigger than the PS1's memory takes, in the extra memory. Next start.");
    sect("Tools");
    add_item(8, IT_ACTION, "Open the mods folder", (void *)4, 0, 0, 0, "Opens the mods folder: one folder per mod.");
    add_item(8, IT_ACTION, "Build the Spanish mod from a PAL disc", (void *)6, 0, 0, 0,
             "Have the Spanish PAL disc (SLES-02732)? Pick its .cue, .bin or .chd and its Spanish text is made into mods/espanol, from your own disc. Next start.");
    add_item(8, IT_ACTION, "Build the French mod from a PAL disc", (void *)7, 0, 0, 0,
             "Have the French PAL disc (SLES-02744)? Pick its .cue, .bin or .chd and its French text and subtitled movies are made into mods/francais, from your own disc. Next start.");
    add_item(8, IT_ACTION, "Build the Portuguese mod", (void *)8, 0, 0, 0,
             "RESPeCt's own Portuguese translation: pick your USA disc's .cue, .bin or .chd and it is made into mods/portugues, from your own disc. Next start.");
    add_item(8, IT_ACTION, "Write the originals", (void *)5, 0, 0, 0,
             "Makes an extract folder; on the next start every file a mod can replace is written there, named as a mod names it.");
}

static int first_on_page(int page) {
    for (int i = 0; i < nitems; i++) if (items[i].page == page) return i;
    return 0;
}

static void apply_settings(void) {
    extern int g_audio_master, g_audio_music, g_audio_sfx, g_audio_limiter, g_audio_same_sample;
    extern int g_opt_movie_upscale, g_brightness, g_persp, g_smooth_tex, g_true_color;
    g_audio_same_sample = g_cfg.same_sound_limit;
    g_audio_master = g_cfg.volume;
    g_audio_music = g_cfg.music_volume;
    g_audio_sfx = g_cfg.sfx_volume;
    g_audio_limiter = g_cfg.limiter;
    { extern int g_audio_mono; g_audio_mono = g_cfg.audio_mono; }
    g_opt_fov = g_cfg.field_of_view;
    g_opt_movie_upscale = g_cfg.movie_upscaling;
    g_depth_buffer = g_cfg.depth_buffer;
    g_gap_fill = g_cfg.gap_fill;
    g_brightness = g_cfg.brightness;
    g_persp = g_cfg.perspective;
    g_smooth_tex = g_cfg.smooth_textures;
    g_true_color = g_cfg.true_color;
    g_hd_textures = g_cfg.hd_textures;
    g_hd_budget = (size_t)g_cfg.hd_texture_memory << 20;
    { extern int g_smooth_camera, g_smooth_motion; g_smooth_camera = g_cfg.smooth_camera; g_smooth_motion = g_cfg.smooth_motion; }
    rt_set_look_limit(g_cfg.look_limit);
    g_cheat_god = g_cfg.god_mode;
    { extern int g_exploding_heads, g_arms_off; g_exploding_heads = g_cfg.exploding_heads; g_arms_off = g_cfg.arms_off; }
    g_cheat_infinite_ammo = g_cfg.infinite_ammo;
    g_cheat_no_reload = g_cfg.no_reload;
    {   /* the modifiers and the debug menu (decomp/cheats.c) */
        extern int g_mod_enemy_health, g_mod_enemy_damage, g_mod_ammo, g_mod_player_speed;
        g_mod_enemy_health = g_cfg.enemy_health;
        g_mod_enemy_damage = g_cfg.enemy_damage;
        g_mod_ammo = g_cfg.ammo_found;
        g_mod_player_speed = g_cfg.player_speed;
    }
    g_opt_widescreen = g_cfg.widescreen;
    g_subpixel = g_cfg.subpixel;
    if (!!g_cfg.fullscreen != !!fullscreen) toggle_fullscreen();
    static int card_failed;                      /* (this time only: the setting stays on, for the next start) */
    if (!g_cfg.graphics_card) card_failed = 0;
    if (!card_failed && !!g_cfg.graphics_card != render_on_gpu() && !render_set_gpu(g_cfg.graphics_card)) {
        card_failed = 1;
        show_toast("No graphics card with OpenGL 4.3 and double precision here: drawing with the processor");
    }
    if (!render_on_gpu() && g_cfg.resolution_scale > 4) g_cfg.resolution_scale = 4;
    if (render_scale() != g_cfg.resolution_scale) {
        render_set_scale(g_cfg.resolution_scale);
        grab_frame();
    }
    if (tex) { SDL_DestroyTexture(tex); tex = NULL; }    /* (smooth scaling: made again) */
    load_bindings();
}

static void value_text(const MenuItem *it, char *out, size_t n) {
    switch (it->type) {
    case IT_FLOAT: snprintf(out, n, "%.1f", *(float *)it->val); break;
    case IT_INT: snprintf(out, n, "%d", *(int *)it->val); break;
    case IT_BOOL: snprintf(out, n, "%s", *(int *)it->val ? "On" : "Off"); break;
    case IT_SCALE: { int s = *(int *)it->val; snprintf(out, n, "%dx  (%dx%d)", s, 320 * s, 240 * s); break; }
    case IT_SLOT: {
        char w[48];
        slot_when(*(int *)it->val, w, sizeof w);
        snprintf(out, n, "%d  (%s)", *(int *)it->val, w);
        break;
    }
    case IT_ACTION: out[0] = 0; break;
    case IT_LANG: snprintf(out, n, "%s", choice_name(it->val, *(int *)it->val)); break;
    case IT_PADBIND: {
        const char *cur = g_cfg.pad_bind[(intptr_t)it->val];
        snprintf(out, n, "%s", cur);
        for (int k = 0; k < PAD_ACTION_COUNT; k++)
            if (!strcmp(cur, g_pad_actions[k])) snprintf(out, n, "%s", g_pad_action_labels[k]);
        break;
    }
    case IT_FOV: {
        int v = *(int *)it->val;
        if (v) snprintf(out, n, "%d degrees", v);
        else snprintf(out, n, "Original (61 degrees)");
        break;
    }
    case IT_KEY: {
        int a = (int)(intptr_t)it->val;
        out[0] = 0;
        for (int k = 0; k < g_cfg.nkeys[a]; k++) {
            if (k) strncat(out, ", ", n - strlen(out) - 1);
            strncat(out, g_cfg.keys[a][k], n - strlen(out) - 1);
        }
        if (!g_cfg.nkeys[a]) snprintf(out, n, "(none)");
        break;
    }
    }
}

/* A file picked in the desktop's own dialog (zenity or kdialog); 0 if
 * neither is there or nothing was picked. */
static int pick_with(const char *const *forms, const char *title, char *out, size_t n);
static int pick_file(const char *title, char *out, size_t n) {
    static const char *const forms[2] = {
        "zenity --file-selection --title=\"%s\" --file-filter=\"Disc images | *.cue *.bin *.chd\" 2>/dev/null",
        "kdialog --title \"%s\" --getopenfilename ~ \"*.cue *.bin *.chd\" 2>/dev/null"};
    return pick_with(forms, title, out, n);
}
static int bio_folder(char *out, size_t n) {
    static const char *const forms[2] = {"zenity --file-selection --directory --title=\"%s\" 2>/dev/null", "kdialog --title \"%s\" --getexistingdirectory ~ 2>/dev/null"};
    return pick_with(forms, "The folder your BioRand packs are in", out, n);
}
static int pick_with(const char *const *forms, const char *title, char *out, size_t n) {
    static const char *tools[2] = {"zenity", "kdialog"};
    for (int t = 0; t < 2; t++) {
        char cmd[600];
        snprintf(cmd, sizeof cmd, "command -v %s >/dev/null 2>&1", tools[t]);
        if (system(cmd) != 0) continue;
        snprintf(cmd, sizeof cmd, forms[t], title);
        FILE *p = popen(cmd, "r");
        if (!p) continue;
        if (!fgets(out, (int)n, p)) out[0] = 0;
        pclose(p);
        out[strcspn(out, "\r\n")] = 0;
        return out[0] != 0;
    }
    return -1;
}

typedef int (*LanguageBuilder)(const char *disc, const char *out_dir, char *why, size_t wn);
int pal_spanish_build(const char *disc, const char *out_dir, char *why, size_t wn);
int pal_french_build(const char *disc, const char *out_dir, char *why, size_t wn);
int pal_portuguese_build(const char *disc, const char *out_dir, char *why, size_t wn);
static void build_language_mod(LanguageBuilder build, const char *language, const char *disc_name, const char *folder) {
    extern char g_mods_dir[1024];
    char disc[1024], out[1100], title[160], why[256], m[400];
    snprintf(title, sizeof title, tr("Choose your Resident Evil Survivor (%s) disc image"), disc_name);
    if (fullscreen) toggle_fullscreen();         /* (the dialog over the game) */
    int r = pick_file(title, disc, sizeof disc);
    if (r < 0) {
        show_toast("No file dialog here (install zenity or kdialog), or run: ./RESPeCt --build-mod spanish|french|portuguese /path/to/disc.cue");
        return;
    }
    if (!r) return;
    mkdir(g_mods_dir, 0755);
    snprintf(out, sizeof out, "%s/%s", g_mods_dir, folder);
    if (build(disc, out, why, sizeof why))
        snprintf(m, sizeof m, tr("%s mod made in mods/%s: it applies on the next start"), tr(language), folder);
    else
        snprintf(m, sizeof m, tr("Couldn't make the %s mod: %s"), tr(language), why);
    show_toast(m);
}

static void open_folder(const char *dir) {
    char cmd[1200];
    snprintf(cmd, sizeof cmd, "xdg-open \"%s\" >/dev/null 2>&1 &", dir);
    if (system(cmd) != 0) show_toast(dir);
}

static void change(int i, int dir) {
    MenuItem *it = &items[i];
    switch (it->type) {
    case IT_FLOAT: {
        float *f = it->val;
        double v = floor(*f / it->step + 0.5) * it->step + dir * it->step;
        if (v < it->lo) v = it->lo;
        if (v > it->hi) v = it->hi;
        *f = (float)v;
        break;
    }
    case IT_ACTION: {
        if (dir < 0) return;
        intptr_t a = (intptr_t)it->val;
        if (a == 10) {                       /* quit: as closing the window does */
            SDL_Event q = {.type = SDL_QUIT};
            SDL_PushEvent(&q);
            return;
        }
        if (bio_action((int)a)) return;
        menu_toggle();                       /* close the panel; the game runs on */
        if (a == 11) shell_do(SA_TO_TITLE);  /* (the title as it was first shown) */
        else if (a == 1) quick_save();
        else if (a == 2) quick_load();
        else if (a == 4) {
            extern char g_mods_dir[1024];
            mkdir(g_mods_dir, 0755);
            open_folder(g_mods_dir);
        } else if (a == 5) {
            char p[1100];
            snprintf(p, sizeof p, "%sextract", base_dir);
            mkdir(p, 0755);
            show_toast("The originals will be written to the extract folder on the next start");
        } else if (a == 6) build_language_mod(pal_spanish_build, "Spanish", "Spain, SLES-02732", "espanol");
        else if (a == 7) build_language_mod(pal_french_build, "French", "France, SLES-02744", "francais");
        else if (a == 8) build_language_mod(pal_portuguese_build, "Portuguese", "USA, SLUS-01087", "portugues");
        else if (a == 9) {
            extern int debug_menu_request(void);                /* decomp/cheats.c */
            if (debug_menu_request()) show_toast("Opening the debug menu");
            else show_toast("The debug menu opens from the title screen");
        }
        else if (game_player_in_control()) { g_give_all_request = 1; show_toast("All weapons added"); }
        else show_toast("Weapons can be given while you're playing");
        return;
    }
    case IT_LANG: { int *v = it->val, all = (int)it->hi + 1; *v = (*v + dir + all) % all; break; }
    case IT_FOV: {
        int *v = it->val, cur = *v ? *v : 60;
        cur += dir * 5;
        if (cur <= 60) *v = 0;
        else *v = cur > 110 ? 110 : cur;
        break;
    }
    case IT_SLOT: {
        int *v = it->val, n = (int)it->hi, d = (SDL_GetModState() & KMOD_SHIFT) ? dir * 10 : dir;
        *v = ((*v - 1 + d) % n + n) % n + 1;
        break;
    }
    case IT_INT: case IT_SCALE: {
        int *v = it->val, hi = it->type == IT_SCALE && !render_on_gpu() ? 4 : (int)it->hi;
        *v += dir * (int)it->step;
        if (*v < it->lo) *v = (int)it->lo;
        if (*v > hi) *v = hi;
        break;
    }
    case IT_BOOL: *(int *)it->val = !*(int *)it->val; break;
    case IT_GAMETYPE: {                          /* the game's own: it reads it as it goes */
        uint32_t a = (uint32_t)(uintptr_t)it->val;
        int v = (int16_t)MEM_R16(a), n = (int)it->hi + 1;
        if (v < 0 || v >= n) v = 0;
        MEM_W16(a, (uint16_t)((v + dir + n) % n));
        /* (on the title it keeps its own copy, put back when a new game starts) */
        if (shell_title_up()) MEM_W16(a == 0x80062DD4u ? 0x80080624u : 0x80080628u, MEM_R16(a));
        break;
    }
    case IT_PADBIND: {                           /* the next (or the last) thing a button can do */
        int b = (int)(intptr_t)it->val, k = 0;
        while (k < PAD_ACTION_COUNT && strcmp(g_cfg.pad_bind[b], g_pad_actions[k])) k++;
        if (k == PAD_ACTION_COUNT) k = 0;
        k = (k + dir + PAD_ACTION_COUNT) % PAD_ACTION_COUNT;
        snprintf(g_cfg.pad_bind[b], sizeof g_cfg.pad_bind[b], "%s", g_pad_actions[k]);
        break;
    }
    case IT_KEY:
        menu_binding = i;
        menu_bind_armed = 0;
        return;
    }
    apply_settings();
}

static void menu_toggle(void) {
    if (!menu_open) {
        menu_build();
        bio_opened();
        menu_open = 1;
        menu_pad_fresh = 1;
        menu_sel = first_on_page(menu_page);
        menu_binding = -1;
        was_captured = captured;
        set_capture(0);
        if (audio_dev) SDL_PauseAudioDevice(audio_dev, 1);
        rumble_apply();
    } else {
        menu_open = 0;
        menu_binding = -1;
        save_settings();
        mods_save();
        bio_closed();
        suppress_keys = 1;
        pending_dx = pending_dy = 0;
        if (was_captured) set_capture(1);
        if (audio_dev) SDL_PauseAudioDevice(audio_dev, 0);
        next_frame = 0;
    }
}

/* Waiting for a new key: the first key or mouse button (not the left one)
 * pressed. */
static void bind_to(int vk) {
    const char *name = vk_name(vk);
    if (!name) return;
    int a = (int)(intptr_t)items[menu_binding].val;
    if (!g_cfg.nkeys[a]) g_cfg.nkeys[a] = 1;
    snprintf(g_cfg.keys[a][0], sizeof g_cfg.keys[a][0], "%s", name);
    for (int k = 1; k < g_cfg.nkeys[a]; k++)
        if (!strcmp(g_cfg.keys[a][k], name)) {
            memmove(g_cfg.keys[a][k], g_cfg.keys[a][k + 1], (size_t)(g_cfg.nkeys[a] - k - 1) * sizeof g_cfg.keys[a][0]);
            g_cfg.nkeys[a]--;
            k--;
        }
    load_bindings();
    menu_binding = -1;
}

static void menu_move(int dir) {
    int i = menu_sel;
    do { i = (i + dir + nitems) % nitems; } while (items[i].page != menu_page);
    menu_sel = i;
    menu_follow = 1;
}

static void menu_set_page(int p) {
    menu_page = menu_page == WHO_PAGE ? 8 : (p + NPAGES) % NPAGES;          /* (from the BioRand list: back to Mods) */
    menu_scroll = 0;
    menu_follow = 1;
    sb_track.w = 0;
    menu_sel = first_on_page(menu_page);
}

static int in_rect(const SDL_Rect *r, int x, int y) {
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static void to_renderer(int *x, int *y) {
    int ww, wh, rw, rh;
    SDL_GetWindowSize(win, &ww, &wh);
    SDL_GetRendererOutputSize(ren, &rw, &rh);
    if (ww > 0) *x = *x * rw / ww;
    if (wh > 0) *y = *y * rh / wh;
}

/* A slider dragged or clicked: the value under x, in steps. */
static void apply_settings(void);
static void menu_drag_slider(int x) {
    MenuItem *it = &items[menu_sel];
    if (it->type != IT_INT && it->type != IT_FLOAT) return;
    SDL_Rect r = ctrl_rect[menu_sel];
    if (r.w <= 0) return;
    double f = (double)(x - r.x) / (double)(r.w > 1 ? r.w : 1);
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    double v = it->lo + f * (it->hi - it->lo);
    v = it->lo + floor((v - it->lo) / it->step + 0.5) * it->step;
    if (it->type == IT_FLOAT) *(float *)it->val = (float)v;
    else *(int *)it->val = (int)v;
    apply_settings();
}

/* Events while the panel is open. */
static void menu_event(const SDL_Event *e) {
    int adjustable = items[menu_sel].type != IT_KEY && items[menu_sel].type != IT_ACTION;
    if (menu_binding >= 0) {
        if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            SDL_Scancode c = e->key.keysym.scancode;
            if (c == SDL_SCANCODE_ESCAPE || c == SDL_SCANCODE_F1) { menu_binding = -1; return; }
            bind_to(vk_from_scancode(c));
        } else if (e->type == SDL_MOUSEBUTTONDOWN) {
            int b = e->button.button;
            if (b == SDL_BUTTON_RIGHT) bind_to(VK_RBUTTON);
            else if (b == SDL_BUTTON_MIDDLE) bind_to(VK_MBUTTON);
            else if (b == SDL_BUTTON_X1) bind_to(VK_XBUTTON1);
            else if (b == SDL_BUTTON_X2) bind_to(VK_XBUTTON2);
        }
        return;
    }
    if (menu_page == ACH_PAGE) {                 /* the list: up and down scroll it */
        if (e->type == SDL_KEYDOWN) {
            switch (e->key.keysym.scancode) {
            case SDL_SCANCODE_UP: case SDL_SCANCODE_W: ach_scroll--; return;
            case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: ach_scroll++; return;
            case SDL_SCANCODE_HOME: ach_scroll = 0; return;
            case SDL_SCANCODE_END: ach_scroll = 1 << 20; return;
            case SDL_SCANCODE_F3: if (!e->key.repeat) menu_toggle(); return;
            case SDL_SCANCODE_LEFT: case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_A: case SDL_SCANCODE_D:   /* the other list */
                ach_src = !ach_src; ach_scroll = 0; return;
            case SDL_SCANCODE_RETURN: case SDL_SCANCODE_SPACE: case SDL_SCANCODE_DELETE: case SDL_SCANCODE_BACKSPACE: return;
            default: break;
            }
        } else if (e->type == SDL_MOUSEWHEEL) { ach_scroll -= e->wheel.y * 2; return; }
        else if (e->type == SDL_MOUSEMOTION) return;
        else if (e->type == SDL_MOUSEBUTTONDOWN) {
            int x = e->button.x, y = e->button.y;
            to_renderer(&x, &y);
            for (int pg = 0; pg < NPAGES; pg++)
                if (in_rect(&tab_rect[pg], x, y)) { menu_set_page(pg); return; }
            for (int s = 0; s < 2; s++)
                if (in_rect(&ach_src_rect[s], x, y)) { ach_src = s; ach_scroll = 0; return; }
            return;
        }
    }
    switch (e->type) {
    case SDL_KEYDOWN:
        switch (e->key.keysym.scancode) {
        case SDL_SCANCODE_F1: case SDL_SCANCODE_ESCAPE: if (!e->key.repeat) menu_toggle(); break;
        case SDL_SCANCODE_UP: case SDL_SCANCODE_W: menu_move(-1); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: menu_move(1); break;
        case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: if (adjustable) change(menu_sel, -1); break;
        case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: if (adjustable) change(menu_sel, 1); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE:
            if (e->key.keysym.mod & KMOD_ALT) toggle_fullscreen();
            else if (!e->key.repeat) change(menu_sel, 1);
            break;
        case SDL_SCANCODE_TAB: menu_set_page(menu_page + ((e->key.keysym.mod & KMOD_SHIFT) ? -1 : 1)); break;
        case SDL_SCANCODE_PAGEUP: menu_set_page(menu_page - 1); break;
        case SDL_SCANCODE_PAGEDOWN: menu_set_page(menu_page + 1); break;
        case SDL_SCANCODE_DELETE: case SDL_SCANCODE_BACKSPACE:
            if (items[menu_sel].type == IT_KEY) {
                int a = (int)(intptr_t)items[menu_sel].val;
                if (g_cfg.nkeys[a] > 1) g_cfg.nkeys[a] = 1;
                load_bindings();
            }
            break;
        case SDL_SCANCODE_F11: toggle_fullscreen(); break;
        case SDL_SCANCODE_F5: menu_toggle(); quick_save(); break;
        case SDL_SCANCODE_F9: menu_toggle(); quick_load(); break;
        case SDL_SCANCODE_F2: toggle_hd_textures(); break;
        default: break;
        }
        break;
    case SDL_MOUSEMOTION: {
        int x = e->motion.x, y = e->motion.y;
        to_renderer(&x, &y);
        if (sb_drag >= 0) {                      /* the scroll bar's thumb, dragged */
            if (!(e->motion.state & SDL_BUTTON_LMASK)) { sb_drag = -1; break; }
            int room = sb_track.h - sb_thumb.h;
            if (room > 0) menu_scroll = ((y - sb_drag - sb_track.y) * sb_range + room / 2) / room;
            menu_follow = 0;
            break;
        }
        if (slide_drag >= 0) {
            if ((e->motion.state & SDL_BUTTON_LMASK) && slide_drag < nitems && items[slide_drag].page == menu_page) {
                menu_sel = slide_drag;
                menu_drag_slider(x);
                break;
            }
            slide_drag = -1;
        }
        for (int i = 0; i < nitems; i++)
            if (items[i].page == menu_page && in_rect(&item_rect[i], x, y)) menu_sel = i;
        break;
    }
    case SDL_MOUSEBUTTONDOWN: {
        if (e->button.button != SDL_BUTTON_LEFT && e->button.button != SDL_BUTTON_RIGHT) break;
        int x = e->button.x, y = e->button.y;
        to_renderer(&x, &y);
        for (int p = 0; p < NPAGES; p++)
            if (in_rect(&tab_rect[p], x, y)) { menu_set_page(p); return; }
        if (sb_track.w && e->button.button == SDL_BUTTON_LEFT && x >= sb_track.x - sb_track.w && x < sb_track.x + sb_track.w * 2 &&
            y >= sb_track.y && y < sb_track.y + sb_track.h) {   /* the scroll bar: drag its thumb, or a page at a time */
            if (y >= sb_thumb.y && y < sb_thumb.y + sb_thumb.h) sb_drag = y - sb_thumb.y;
            else menu_scroll += (y < sb_thumb.y ? -1 : 1) * (sb_vis > 1 ? sb_vis - 1 : 1);
            menu_follow = 0;
            return;
        }
        for (int i = 0; i < nitems; i++)
            if (items[i].page == menu_page && in_rect(&item_rect[i], x, y)) {
                menu_sel = i;
                MenuItem *it = &items[i];
                int right = e->button.button == SDL_BUTTON_RIGHT;
                if (in_rect(&ctrl_rect[i], x, y) && !right) {
                    if (it->type == IT_INT || it->type == IT_FLOAT) { slide_drag = i; menu_drag_slider(x); return; }
                    if (it->type == IT_SCALE || it->type == IT_SLOT || it->type == IT_FOV || it->type == IT_PADBIND || it->type == IT_GAMETYPE || it->type == IT_LANG) {   /* arrows: the left half goes down */
                        change(i, x < ctrl_rect[i].x + ctrl_rect[i].w / 2 ? -1 : 1);
                        return;
                    }
                }
                if ((it->type == IT_INT || it->type == IT_FLOAT) && !right) return;   /* (a slider's name: only selects it) */
                change(i, right ? -1 : 1);
                return;
            }
        break;
    }
    case SDL_MOUSEWHEEL:
        if (e->wheel.y) { menu_scroll -= e->wheel.y * 2; if (menu_scroll < 0) menu_scroll = 0; menu_follow = 0; }
        break;
    case SDL_MOUSEBUTTONUP:
        if (e->button.button == SDL_BUTTON_LEFT) sb_drag = -1;
        break;
    }
}

static void fill(SDL_Rect r, int cr, int cg, int cb) {
    SDL_SetRenderDrawColor(ren, (uint8_t)cr, (uint8_t)cg, (uint8_t)cb, 255);
    SDL_RenderFillRect(ren, &r);
}

/* One line of text in the box: left, right or centred, cut to fit. */
static void line_in(const char *s, int px, SDL_Rect box, int align, SDL_Color col) {
    TTF_Font *f = font(px);
    if (!f || !*s) return;
    s = tr(s);
    SDL_Surface *surf = TTF_RenderUTF8_Blended(f, s, col);
    if (!surf) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, surf);
    int w = surf->w < box.w ? surf->w : box.w;
    SDL_Rect src = {0, 0, w, surf->h};
    SDL_Rect d = {align == 0 ? box.x : align == 1 ? box.x + box.w - w : box.x + (box.w - w) / 2,
                  box.y + (box.h - surf->h) / 2, w, surf->h};
    if (t) { SDL_RenderCopy(ren, t, &src, &d); SDL_DestroyTexture(t); }
    SDL_FreeSurface(surf);
}

static const char *fit_text(TTF_Font *f, const char *s, int w, char *out, size_t n, const char **next);

/* The Achievements page: ra.c's list, each with its badge, a line of
 * description and its progress, grouped as RetroAchievements groups them. */
static void fill_round(SDL_Rect r, int rad, int cr, int cg, int cb, int ca);
static void draw_ach_list(SDL_Rect area, int fh, int row) {
    static RaEntry list[96];
    static struct { const uint8_t *px; SDL_Texture *t; } tex[96];
    {   /* the two lists, as tabs: RetroAchievements, Recomp Launcher */
        static const char *names[2] = {"RetroAchievements", "Recomp Launcher"};
        int x = area.x;
        for (int s = 0; s < 2; s++) {
            int tw = 0, th = 0;
            if (font(fh)) TTF_SizeUTF8(font(fh), names[s], &tw, &th);
            SDL_Rect r = {x, area.y, tw + fh * 2, row};
            ach_src_rect[s] = r;
            if (s == ach_src) fill_round(r, fh / 3, 200, 30, 42, 255);
            else fill_round(r, fh / 3, 255, 255, 255, 16);
            line_in(names[s], fh, r, 2, s == ach_src ? (SDL_Color){255, 255, 255, 255} : (SDL_Color){170, 170, 176, 255});
            x += r.w + fh / 2;
        }
        area.y += row + row / 2;
        area.h -= row + row / 2;
    }
    char summary[200];
    int n = ach_src ? rl_list(list, 96, summary, sizeof summary) : ra_list(list, 96, summary, sizeof summary);
    ach_count = n;
    int f = fh * 4 / 5;
    TTF_Font *reg = font_regular(f) ? font_regular(f) : font(f);
    if (!n) {
        line_in(g_cfg.achievements ? "RetroAchievements isn't logged in yet (resurv.log says why)"
                                   : "Achievements are off: [achievements] in resurv.ini (your RetroAchievements account)",
                fh, (SDL_Rect){area.x, area.y, area.w, row}, 0, (SDL_Color){200, 200, 200, 255});
        return;
    }
    line_in(summary, fh, (SDL_Rect){area.x, area.y, area.w, row}, 0, (SDL_Color){230, 190, 90, 255});
    /* rows: a section's name takes one, an achievement two */
    int ey = area.y + row + row / 2, bottom = area.y + area.h;
    int per = row * 2 + row / 4;
    int fit = (bottom - ey) / per;
    int lines = 0;
    const char *sec = NULL;
    for (int i = 0; i < n; i++) { if (list[i].section != sec) { sec = list[i].section; lines++; } lines += 2; }
    int max_scroll = n - fit + 2;
    if (max_scroll < 0) max_scroll = 0;
    if (ach_scroll > max_scroll) ach_scroll = max_scroll;
    if (ach_scroll < 0) ach_scroll = 0;
    sec = NULL;                                   /* (the group's name at the top, scrolled or not) */
    for (int i = ach_scroll; i < n; i++) {
        const RaEntry *e = &list[i];
        if (e->section != sec) {
            sec = e->section;
            if (ey + row > bottom) break;
            line_in(sec ? sec : "", f, (SDL_Rect){area.x, ey, area.w, row}, 0, (SDL_Color){150, 150, 160, 255});
            ey += row;
        }
        if (ey + per > bottom) break;
        int bs = row * 2 - 4;
        SDL_Rect br = {area.x, ey, bs, bs};
        SDL_Texture *bt = NULL;
        if (e->badge) {
            int k = 0;
            while (k < 96 && tex[k].px && tex[k].px != e->badge) k++;
            if (k < 96) {
                if (!tex[k].px) {
                    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom((void *)e->badge, e->bw, e->bh, 32, e->bw * 4, SDL_PIXELFORMAT_ABGR8888);
                    if (sf) { SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear"); tex[k].t = SDL_CreateTextureFromSurface(ren, sf); SDL_FreeSurface(sf); }
                    tex[k].px = e->badge;
                }
                bt = tex[k].t;
            }
        }
        if (bt) {
            if (!e->unlocked) SDL_SetTextureColorMod(bt, 150, 150, 150);
            SDL_RenderCopy(ren, bt, NULL, &br);
        } else fill(br, 40, 40, 46);
        int tx = area.x + bs + row / 2, tw = area.w - (tx - area.x);
        char t[160], pts[32];
        snprintf(pts, sizeof pts, tr(e->points == 1 ? "%u point" : "%u points"), e->points);
        int pw = 0, ph = 0;
        if (font(f)) TTF_SizeUTF8(font(f), pts, &pw, &ph);
        fit_text(font(fh), e->title, tw - pw - row, t, sizeof t, NULL);
        line_in(t, fh, (SDL_Rect){tx, ey, tw, row}, 0, e->unlocked ? (SDL_Color){255, 255, 255, 255} : (SDL_Color){200, 200, 205, 255});
        line_in(pts, f, (SDL_Rect){tx, ey, tw, row}, 1, e->unlocked ? (SDL_Color){230, 190, 90, 255} : (SDL_Color){140, 140, 145, 255});
        int bar = !e->unlocked && e->progress[0] ? tw / 4 : 0;
        char d[300];
        fit_text(reg, e->text, tw - (bar ? bar + row : 0), d, sizeof d, NULL);
        if (reg && d[0]) {
            SDL_Surface *sf = TTF_RenderUTF8_Blended(reg, d, (SDL_Color){165, 165, 170, 255});
            if (sf) {
                SDL_Texture *tt = SDL_CreateTextureFromSurface(ren, sf);
                SDL_Rect dr = {tx, ey + row + (row - sf->h) / 2, sf->w, sf->h};
                if (tt) { SDL_RenderCopy(ren, tt, NULL, &dr); SDL_DestroyTexture(tt); }
                SDL_FreeSurface(sf);
            }
        }
        if (bar) {                               /* progress: a bar with the count on it */
            int bx = area.x + area.w - bar, by = ey + row + row / 4, bh = row / 2;
            fill((SDL_Rect){bx, by, bar, bh}, 50, 50, 56);
            fill((SDL_Rect){bx, by, (int)(bar * (e->percent > 100 ? 100 : e->percent) / 100), bh}, 200, 160, 60);
            line_in(e->progress, f * 9 / 10, (SDL_Rect){bx, ey + row, bar, row}, 2, (SDL_Color){255, 255, 255, 255});
        }
        ey += per;
    }
    if (ach_scroll > 0) line_in("\xE2\x96\xB2", f, (SDL_Rect){area.x, area.y + row, area.w, row / 2}, 1, (SDL_Color){180, 180, 180, 255});
    if (ey + per > bottom && ach_scroll < max_scroll)
        line_in("\xE2\x96\xBC", f, (SDL_Rect){area.x, bottom - row / 2, area.w, row / 2}, 1, (SDL_Color){180, 180, 180, 255});
    (void)lines;
}

/* ---- the panel's look: a sidebar of pages, sections, switches, sliders, key caps */
static void fill_a(SDL_Rect r, int cr, int cg, int cb, int ca) {
    SDL_SetRenderDrawBlendMode(ren, ca < 255 ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(ren, (uint8_t)cr, (uint8_t)cg, (uint8_t)cb, (uint8_t)ca);
    SDL_RenderFillRect(ren, &r);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
}

/* a rectangle with round ends (radius rad), line by line */
static void fill_round(SDL_Rect r, int rad, int cr, int cg, int cb, int ca) {
    if (rad * 2 > r.h) rad = r.h / 2;
    if (rad * 2 > r.w) rad = r.w / 2;
    SDL_SetRenderDrawBlendMode(ren, ca < 255 ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(ren, (uint8_t)cr, (uint8_t)cg, (uint8_t)cb, (uint8_t)ca);
    for (int y = 0; y < r.h; y++) {
        int in = 0;
        int dy = y < rad ? rad - y : y >= r.h - rad ? y - (r.h - rad) + 1 : 0;
        if (dy) {
            double d = rad - sqrt((double)rad * rad - (double)(dy - 0.5) * (dy - 0.5));
            in = (int)(d + 0.5);
        }
        SDL_RenderFillRect(ren, &(SDL_Rect){r.x + in, r.y + y, r.w - 2 * in, 1});
    }
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
}

/* one line in the font's regular weight (the bold one if there's none) */
static void line_reg(const char *s, int px, SDL_Rect box, int align, SDL_Color col) {
    TTF_Font *f = font_regular(px) ? font_regular(px) : font(px);
    if (!f || !*s) return;
    s = tr(s);
    char cut[300];
    fit_text(f, s, box.w, cut, sizeof cut, NULL);
    SDL_Surface *sf = TTF_RenderUTF8_Blended(f, cut, col);
    if (!sf) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
    SDL_Rect d = {align == 0 ? box.x : align == 1 ? box.x + box.w - sf->w : box.x + (box.w - sf->w) / 2,
                  box.y + (box.h - sf->h) / 2, sf->w, sf->h};
    if (t) { SDL_RenderCopy(ren, t, NULL, &d); SDL_DestroyTexture(t); }
    SDL_FreeSurface(sf);
}

static int text_w(TTF_Font *f, const char *s) {
    int w = 0, h = 0;
    if (f && *s) TTF_SizeUTF8(f, tr(s), &w, &h);
    return w;
}

/* a label without its "(%)": the value says it */
static void bare_label(const char *l, char *out, size_t n) {
    if (!strncmp(l, "Controller ", 11)) {        /* (under the Controller heading already) */
        snprintf(out, n, "%s", l + 11);
        out[0] = (char)toupper((unsigned char)out[0]);
    } else snprintf(out, n, "%s", l);
    char *u = strstr(out, " (%)");
    if (u) *u = 0;
}

/* the value as shown in a control */
static void shown_value(const MenuItem *it, char *out, size_t n) {
    int pct = strstr(it->label, "(%)") != NULL;
    switch (it->type) {
    case IT_FLOAT: snprintf(out, n, "%.1f", *(float *)it->val); break;
    case IT_INT: snprintf(out, n, "%d%s", *(int *)it->val, pct ? "%" : !strcmp(it->label, "Look up/down limit") ? "\xC2\xB0" : ""); break;
    case IT_SCALE: { int v = *(int *)it->val; snprintf(out, n, "%dx  \xC2\xB7  %d\xC3\x97%d", v, 320 * v, 240 * v); break; }
    case IT_GAMETYPE: { int v = (int16_t)MEM_R16((uint32_t)(uintptr_t)it->val); snprintf(out, n, tr("Type %c"), 'A' + (v >= 0 && v <= (int)it->hi ? v : 0)); break; }
    case IT_FOV: { int v = *(int *)it->val; if (v) snprintf(out, n, "%d\xC2\xB0", v); else snprintf(out, n, "Original (61\xC2\xB0)"); break; }
    case IT_SLOT: { char w[48]; slot_when(*(int *)it->val, w, sizeof w); snprintf(out, n, tr("Slot %d  \xC2\xB7  %s"), *(int *)it->val, w); break; }
    default: value_text(it, out, n); break;
    }
}

static const char *action_word(const MenuItem *it) {
    switch ((intptr_t)it->val) {
    case 1: return tr("Save"); case 2: return tr("Load"); case 3: return tr("Give"); case 4: case 9: return tr("Open"); case 10: return tr("Close"); case 11: return tr("Quit");
    case 5: return tr("Write"); case 12: return tr("Choose"); case 13: return tr("Browse"); case 14: return tr("Roll"); case 15: return tr("Back"); case 16: case 17: return tr("Set");
    default: return tr("Build");
    }
}

/* the control at the right of a row (r), its clickable part into ctrl_rect */
static void draw_control(int i, SDL_Rect r, int fh, int sel) {
    MenuItem *it = &items[i];
    SDL_Color val = sel ? (SDL_Color){255, 255, 255, 255} : (SDL_Color){205, 205, 210, 255};
    SDL_Color dim = {120, 120, 128, 255};
    ctrl_rect[i] = (SDL_Rect){0, 0, 0, 0};
    char v[160];
    switch (it->type) {
    case IT_BOOL: {                              /* a switch */
        int on = *(int *)it->val, sh = fh * 5 / 4, sw = sh * 2;
        SDL_Rect t = {r.x + r.w - sw, r.y + (r.h - sh) / 2, sw, sh};
        fill_round(t, sh / 2, on ? 168 : 58, on ? 34 : 58, on ? 34 : 64, 255);
        int k = sh - 6;
        fill_round((SDL_Rect){on ? t.x + t.w - k - 3 : t.x + 3, t.y + 3, k, k}, k / 2, 240, 240, 240, 255);
        line_reg(on ? "On" : "Off", fh * 9 / 10, (SDL_Rect){t.x - fh * 4, r.y, fh * 4 - fh / 2, r.h}, 1, on ? val : dim);
        ctrl_rect[i] = t;
        break;
    }
    case IT_INT: case IT_FLOAT: {                /* a slider and its value */
        shown_value(it, v, sizeof v);
        int vw = fh * 4, tw = r.w - vw - fh / 2;
        if (tw > fh * 14) tw = fh * 14;
        double cur = it->type == IT_FLOAT ? *(float *)it->val : *(int *)it->val;
        double f = it->hi > it->lo ? (cur - it->lo) / (it->hi - it->lo) : 0;
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        int th = fh / 3 < 4 ? 4 : fh / 3;
        SDL_Rect t = {r.x + r.w - vw - fh / 2 - tw, r.y + (r.h - th) / 2, tw, th};
        fill_round(t, th / 2, 58, 58, 64, 255);
        fill_round((SDL_Rect){t.x, t.y, (int)(tw * f) > th ? (int)(tw * f) : th, th}, th / 2, 168, 34, 34, 255);
        int k = fh;
        fill_round((SDL_Rect){t.x + (int)(tw * f) - k / 2, r.y + (r.h - k) / 2, k, k}, k / 2, sel ? 255 : 220, sel ? 255 : 220, sel ? 255 : 225, 255);
        line_reg(v, fh, (SDL_Rect){r.x + r.w - vw, r.y, vw, r.h}, 1, val);
        ctrl_rect[i] = t;
        break;
    }
    case IT_SCALE: case IT_FOV: case IT_SLOT: case IT_PADBIND: case IT_GAMETYPE: case IT_LANG: {   /* a choice between arrows */
        shown_value(it, v, sizeof v);
        int cw = r.w * 9 / 10;
        if (cw > fh * 20) cw = fh * 20;
        SDL_Rect c = {r.x + r.w - cw, r.y + 2, cw, r.h - 4};
        fill_round(c, fh / 3, 34, 34, 40, 255);
        line_in("\xE2\x80\xB9", fh * 5 / 4, (SDL_Rect){c.x + fh / 2, c.y, fh, c.h}, 2, sel ? (SDL_Color){230, 190, 90, 255} : dim);
        line_in("\xE2\x80\xBA", fh * 5 / 4, (SDL_Rect){c.x + c.w - fh * 3 / 2, c.y, fh, c.h}, 2, sel ? (SDL_Color){230, 190, 90, 255} : dim);
        line_reg(v, fh, (SDL_Rect){c.x + fh * 2, c.y, c.w - fh * 4, c.h}, 2, val);
        ctrl_rect[i] = c;
        break;
    }
    case IT_KEY: {                               /* key caps */
        int a = (int)(intptr_t)it->val, x = r.x + r.w;
        if (i == menu_binding) {
            line_in((SDL_GetTicks() / 400) % 2 ? "Press a key or button\xE2\x80\xA6" : "", fh, r, 1, (SDL_Color){255, 200, 80, 255});
            break;
        }
        if (!g_cfg.nkeys[a]) { line_reg("(none)", fh, r, 1, dim); break; }
        for (int k = g_cfg.nkeys[a] - 1; k >= 0; k--) {
            int w = text_w(font(fh * 9 / 10), g_cfg.keys[a][k]) + fh;
            if (w < fh * 2) w = fh * 2;
            SDL_Rect c = {x - w, r.y + 3, w, r.h - 6};
            fill_round(c, fh / 4, 70, 70, 78, 255);
            fill_round((SDL_Rect){c.x + 1, c.y + 1, c.w - 2, c.h - 4}, fh / 4, sel ? 50 : 40, sel ? 50 : 40, sel ? 58 : 46, 255);
            line_in(g_cfg.keys[a][k], fh * 9 / 10, (SDL_Rect){c.x, c.y, c.w, c.h - 2}, 2, val);
            x -= w + fh / 3;
        }
        break;
    }
    case IT_ACTION: {                            /* a button */
        const char *w = action_word(it);
        int bw = text_w(font(fh), w) + fh * 3;
        SDL_Rect c = {r.x + r.w - bw, r.y + 3, bw, r.h - 6};
        fill_round(c, c.h / 2, sel ? 168 : 90, sel ? 34 : 30, sel ? 34 : 30, 255);
        char lab[40];
        snprintf(lab, sizeof lab, "%s \xE2\x80\xBA", w);
        line_in(lab, fh, c, 2, (SDL_Color){255, 255, 255, 255});
        ctrl_rect[i] = c;
        break;
    }
    }
}

static void menu_draw(void) {
    int cw, ch;
    SDL_GetRendererOutputSize(ren, &cw, &ch);
    if (cw < 64 || ch < 64) return;
    int fh = ch / 44;
    if (fh < 12) fh = 12;
    int m = fh;
    int pw = fh * 64, ph = fh * 38;
    if (pw > cw - 2 * m) pw = cw - 2 * m;
    if (ph > ch - 2 * m) ph = ch - 2 * m;
    int px = (cw - pw) / 2, py = (ch - ph) / 2;
    SDL_Color white = {235, 235, 240, 255}, grey = {140, 140, 148, 255}, gold = {230, 190, 90, 255};

    fill_a((SDL_Rect){0, 0, cw, ch}, 0, 0, 0, 150);                 /* the game dimmed behind */
    fill_round((SDL_Rect){px, py, pw, ph}, fh / 2, 15, 15, 19, 248);
    int head = fh * 3;
    if (font(fh * 6 / 5)) TTF_SetFontStyle(font(fh * 6 / 5), TTF_STYLE_NORMAL);
    line_in("SETTINGS", fh * 6 / 5, (SDL_Rect){px + fh * 3 / 2, py, pw / 2, head}, 0, white);
    char paused[80];
    snprintf(paused, sizeof paused, tr("Game paused  \xC2\xB7  RESPeCt %s"), RESPECT_VERSION);
    line_reg(paused, fh * 4 / 5, (SDL_Rect){px + pw / 2, py, pw / 2 - fh * 3 / 2, head}, 1, grey);
    fill_a((SDL_Rect){px, py + head, pw, 1}, 255, 255, 255, 24);

    /* the sidebar */
    int sw = fh * 12, sy = py + head + fh / 2, srow = fh * 2;
    fill_a((SDL_Rect){px + sw, py + head, 1, ph - head - fh * 2}, 255, 255, 255, 24);
    for (int p = 0; p < NPAGES; p++) {
        SDL_Rect r = {px + fh / 2, sy + p * srow, sw - fh, srow - 4};
        tab_rect[p] = r;
        if (p == (menu_page == WHO_PAGE ? 8 : menu_page)) {
            fill_round(r, fh / 3, 255, 255, 255, 18);
            fill_round((SDL_Rect){r.x, r.y + r.h / 4, fh / 4, r.h / 2}, fh / 8, 196, 40, 40, 255);
        }
        line_in(page_names[p], fh, (SDL_Rect){r.x + fh, r.y, r.w - fh, r.h}, 0, p == menu_page ? white : grey);
    }

    /* the page */
    int cx = px + sw + fh * 3 / 2, cwid = pw - sw - fh * 3;
    int foot = fh * 2, help = fh * 4;
    int cy = py + head + fh / 2, cbottom = py + ph - foot - help - fh / 2;
    line_in(page_names[menu_page], fh * 6 / 5, (SDL_Rect){cx, cy, cwid, fh * 2}, 0, white);
    cy += fh * 5 / 2;
    if (menu_page == ACH_PAGE) {
        draw_ach_list((SDL_Rect){cx, cy, cwid, py + ph - foot - cy}, fh, fh * 3 / 2);
    } else {
        /* the page's lines: a section's heading, then its settings */
        int row = fh * 2, nl = 0; static int lines[MAX_ITEMS * 2];               /* item index, or -1 - the item a heading comes before */
        const char *sec = NULL;
        for (int i = 0; i < nitems && nl < MAX_ITEMS * 2 - 2; i++) {
            if (items[i].page != menu_page) { item_rect[i] = (SDL_Rect){0, 0, 0, 0}; continue; }
            if (items[i].section != sec) { sec = items[i].section; lines[nl++] = -1 - i; }
            lines[nl++] = i;
        }
        int vis = (cbottom - cy) / row, sel_line = 0;
        for (int l = 0; l < nl; l++) if (lines[l] == menu_sel) sel_line = l;
        if (menu_follow) {                       /* (the keys, a controller: the chosen one in sight) */
            if (sel_line < menu_scroll + 1) menu_scroll = sel_line > 0 && lines[sel_line - 1] < 0 ? sel_line - 1 : sel_line;
            if (sel_line >= menu_scroll + vis) menu_scroll = sel_line - vis + 1;
        }
        if (menu_scroll > nl - vis) menu_scroll = nl - vis;
        if (menu_scroll < 0) menu_scroll = 0;
        int full = cwid;
        sb_track.w = 0;
        if (nl > vis) {                          /* a scroll bar down the right */
            int bw = fh / 3 > 4 ? fh / 3 : 4;
            sb_range = nl - vis;
            sb_vis = vis;
            sb_track = (SDL_Rect){cx + cwid - bw, cy, bw, vis * row - 2};
            int th = sb_track.h * vis / nl;
            if (th < fh * 2) th = fh * 2;
            sb_thumb = (SDL_Rect){sb_track.x, sb_track.y + (sb_track.h - th) * menu_scroll / sb_range, bw, th};
            fill_round(sb_track, bw / 2, 255, 255, 255, 14);
            int hot = sb_drag >= 0;
            fill_round(sb_thumb, bw / 2, 255, 255, 255, hot ? 120 : 70);
            cwid -= bw + fh / 2;
        }
        int y = cy;
        for (int l = menu_scroll; l < nl && l < menu_scroll + vis; l++, y += row) {
            if (lines[l] < 0) {
                const MenuItem *it = &items[-1 - lines[l]];
                char up[64];
                tr_upper(up, sizeof up, it->section);
                line_in(up, fh * 4 / 5, (SDL_Rect){cx, y + row / 3, cwid, row * 2 / 3}, 0, gold);
                continue;
            }
            int i = lines[l];
            SDL_Rect r = {cx, y, cwid, row - 2};
            item_rect[i] = r;
            int sel = i == menu_sel;
            if (sel) fill_round(r, fh / 3, 255, 255, 255, 16);
            char lab[96];
            bare_label(items[i].label, lab, sizeof lab);
            line_reg(lab, fh, (SDL_Rect){r.x + fh * 3 / 4, r.y, r.w * 45 / 100, r.h}, 0, sel ? white : (SDL_Color){200, 200, 206, 255});
            draw_control(i, (SDL_Rect){r.x + r.w * 45 / 100, r.y, r.w * 55 / 100 - fh * 3 / 4, r.h}, fh, sel);
        }
        for (int l = 0; l < nl; l++)             /* (the ones scrolled away can't be clicked) */
            if ((l < menu_scroll || l >= menu_scroll + vis) && lines[l] >= 0) item_rect[lines[l]] = (SDL_Rect){0, 0, 0, 0};
        cwid = full;

        /* what the chosen one does */
        int hy = py + ph - foot - help;
        fill_a((SDL_Rect){cx, hy, cwid, 1}, 255, 255, 255, 24);
        if (items[menu_sel].page == menu_page) {
            TTF_Font *f = font_regular(fh * 9 / 10) ? font_regular(fh * 9 / 10) : font(fh * 9 / 10);
            SDL_Surface *sf = f ? TTF_RenderUTF8_Blended_Wrapped(f, tr(items[menu_sel].hint), (SDL_Color){175, 175, 182, 255}, (uint32_t)cwid) : NULL;
            if (sf) {
                SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
                int h = sf->h < help - fh ? sf->h : help - fh;
                SDL_Rect src = {0, 0, sf->w, h}, d = {cx, hy + fh / 2, sf->w, h};
                if (t) { SDL_RenderCopy(ren, t, &src, &d); SDL_DestroyTexture(t); }
                SDL_FreeSurface(sf);
            }
        }
    }

    /* the keys (a controller's buttons when one is there) */
    int fy = py + ph - foot;
    fill_a((SDL_Rect){px, fy, pw, 1}, 255, 255, 255, 24);
    static const char *keys[][2] = {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"\xE2\x86\x90\xE2\x86\x92", "Change"}, {"Enter", "Select"},
                                    {"Tab", "Page"}, {"Esc", "Close"}};
    static const char *pads[][2] = {{"D-pad", "Choose / change"}, {"A", "Select"}, {"LB RB", "Page"}, {"B", "Close"}};
    int n = pad_ok ? 4 : 5, x = px + fh * 3 / 2, f = fh * 4 / 5;
    for (int k = 0; k < n; k++) {
        const char *cap = pad_ok ? pads[k][0] : keys[k][0], *what = pad_ok ? pads[k][1] : keys[k][1];
        if (menu_page == ACH_PAGE && !pad_ok && (k == 1 || k == 2)) continue;
        int w = text_w(font(f), cap) + fh;
        SDL_Rect c = {x, fy + (foot - fh * 3 / 2) / 2, w, fh * 3 / 2};
        fill_round(c, fh / 4, 52, 52, 60, 255);
        line_in(cap, f, c, 2, white);
        x += w + fh / 2;
        line_reg(what, f, (SDL_Rect){x, fy, text_w(font_regular(f) ? font_regular(f) : font(f), what) + 2, foot}, 0, grey);
        x += text_w(font_regular(f) ? font_regular(f) : font(f), what) + fh * 3 / 2;
    }
}

/* The controller in the panel: d-pad or left stick, A changes, B closes,
 * the bumpers turn pages. */
static void menu_pad(void) {
    static uint32_t prev;
    static uint32_t repeat_at;
    enum { MU = 1, MD = 2, ML = 4, MR = 8, MA = 16, MB = 32, MLB = 64, MRB = 128, MST = 256, ML3 = 512, MR3 = 1024 };
    pad_update();
    uint32_t w = 0;
    if (pad_ok) {
        SDL_GameController *g = pad;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_DPAD_UP)) w |= MU;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) w |= MD;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) w |= ML;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) w |= MR;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_A)) w |= MA;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_B)) w |= MB;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) w |= MLB;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) w |= MRB;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_START)) w |= MST;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_LEFTSTICK)) w |= ML3;
        if (SDL_GameControllerGetButton(g, SDL_CONTROLLER_BUTTON_RIGHTSTICK)) w |= MR3;
        double lx, ly;
        pad_stick(SDL_GameControllerGetAxis(g, SDL_CONTROLLER_AXIS_LEFTX), -SDL_GameControllerGetAxis(g, SDL_CONTROLLER_AXIS_LEFTY), &lx, &ly, 0);
        if (ly > 0.5) w |= MU;
        if (ly < -0.5) w |= MD;
        if (lx < -0.5) w |= ML;
        if (lx > 0.5) w |= MR;
    }
    if (menu_pad_fresh) { prev = w; menu_pad_fresh = 0; return; }
    uint32_t press = w & ~prev;
    const uint32_t dirs = MU | MD | ML | MR;
    uint32_t now = SDL_GetTicks();
    if (press & dirs) repeat_at = now + 350;
    else if ((w & dirs) && (int32_t)(now - repeat_at) >= 0) { press |= w & dirs; repeat_at = now + 90; }
    prev = w;
    if (!press) return;
    if (menu_binding >= 0) {
        if (press & MB) menu_binding = -1;
        return;
    }
    if (menu_page == ACH_PAGE) {
        if (press & MU) ach_scroll--;
        if (press & MD) ach_scroll++;
        if (press & MLB) menu_set_page(menu_page - 1);
        if (press & MRB) menu_set_page(menu_page + 1);
        if ((press & (MB | MST)) || ((press & (ML3 | MR3)) && (w & ML3) && (w & MR3))) menu_toggle();
        return;
    }
    int adjustable = items[menu_sel].type != IT_KEY && items[menu_sel].type != IT_ACTION;
    if (press & MU) menu_move(-1);
    if (press & MD) menu_move(1);
    if ((press & ML) && adjustable) change(menu_sel, -1);
    if ((press & MR) && adjustable) change(menu_sel, 1);
    if (press & MA) change(menu_sel, 1);
    if (!menu_open) return;
    if (press & MLB) menu_set_page(menu_page - 1);
    if (press & MRB) menu_set_page(menu_page + 1);
    if ((press & (MB | MST)) || ((press & (ML3 | MR3)) && (w & ML3) && (w & MR3))) menu_toggle();
}

/* The pause menu: the game waits in here, the last picture under it. */
static void shell_run(void) {
    int was = captured;
    set_capture(0);
    if (audio_dev) SDL_PauseAudioDevice(audio_dev, 1);
    int hover = -1;
    Uint32 opened = SDL_GetTicks();
    while (shell_mode() == SH_PAUSE && !quit && !menu_open) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            uint16_t padb = 0;
            int click = 0;
            if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) quit = 1;
            else if ((e.type == SDL_MOUSEMOTION && (e.motion.xrel || e.motion.yrel) && SDL_GetTicks() - opened > 150) || e.type == SDL_MOUSEBUTTONDOWN) {
                int ox, oy, mx = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, my = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
                double s = sh_scale(&ox, &oy);
                int wx = mx, wy = my;
                {   /* window to renderer coordinates (the renderer may be bigger: high-DPI) */
                    int ww, wh, rw, rh;
                    SDL_GetWindowSize(win, &ww, &wh);
                    SDL_GetRendererOutputSize(ren, &rw, &rh);
                    if (ww > 0 && wh > 0) { wx = mx * rw / ww; wy = my * rh / wh; }
                }
                hover = shell_hover_at((wx - ox) / s, (wy - oy) / s);
                if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) click = 1;
                if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_RIGHT) { shell_close(); break; }
            } else if (e.type == SDL_KEYDOWN) {
                switch (e.key.keysym.scancode) {
                case SDL_SCANCODE_UP: case SDL_SCANCODE_W: padb = 0x10; break;
                case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: padb = 0x40; break;
                case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: case SDL_SCANCODE_F: padb = 0x4000; break;
                case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: shell_close(); break;
                default: break;
                }
                hover = -1;
            } else if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (e.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_UP: padb = 0x10; break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: padb = 0x40; break;
                case SDL_CONTROLLER_BUTTON_A: padb = 0x4000; break;
                case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_START: shell_close(); break;
                default: break;
                }
                hover = -1;
            }
            if (shell_mode() != SH_PAUSE || quit) break;
            int a = shell_input(padb, hover, click);
            shell_input(0, hover, 0);            /* (the next press counts afresh) */
            if (a != SA_NONE) shell_do(a);
            if (shell_mode() != SH_PAUSE || quit || menu_open) break;
        }
        if (shell_mode() != SH_PAUSE || quit || menu_open) break;
        {
            void ra_frame(int paused);
            ra_frame(1);
        }
        paint_with(shell_draw_pause);
        SDL_Delay(g_cfg.vsync ? 1 : 16);
    }
    shell_close();
    if (menu_open) return;                       /* (Settings: the panel takes over, then the game) */
    suppress_keys = 1;
    pending_dx = pending_dy = 0;
    if (was) set_capture(1);
    if (audio_dev) SDL_PauseAudioDevice(audio_dev, 0);
    next_frame = 0;
}

/* The game waits in here while the panel is open: the last picture, the
 * panel over it. */
static void menu_run(void) {
    while (menu_open && !quit) {
        log_beat();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) quit = 1;
            else if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad &&
                     e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                SDL_GameControllerClose(pad);
                pad = NULL;
            } else menu_event(&e);
            if (!menu_open) break;
        }
        if (!menu_open || quit) break;
        menu_pad();
        if (!menu_open) break;
        {
            void ra_frame(int paused);
            ra_frame(1);
        }
        paint_with(menu_draw);
        SDL_Delay(g_cfg.vsync ? 1 : 16);
    }
}

/* ------------------------------------------------------------ achievement pop-ups
 * ra.c's pop-up (an unlock, the game's summary): a panel at the top right
 * of the picture with the badge, sliding in and out. */
/* As much of s as fits in w pixels, into out. With next: whole words, and
 * *next where the rest starts (returned too). Without: the rest cut with an
 * ellipsis if it doesn't fit. */
static const char *fit_text(TTF_Font *f, const char *s, int w, char *out, size_t n, const char **next) {
    int tw = 0, th = 0;
    snprintf(out, n, "%s", s);
    if (!f || (!TTF_SizeUTF8(f, out, &tw, &th) && tw <= w)) return s + strlen(s);
    if (next) {                                  /* whole words */
        size_t best = 0;
        for (size_t i = 1; s[i - 1] && i < n; i++)
            if (s[i] == ' ' || !s[i]) {
                memcpy(out, s, i); out[i] = 0;
                if (!TTF_SizeUTF8(f, out, &tw, &th) && tw <= w) best = i; else break;
            }
        if (!best) { for (best = 1; best < n - 1 && s[best]; best++) { memcpy(out, s, best + 1); out[best + 1] = 0; if (TTF_SizeUTF8(f, out, &tw, &th) || tw > w) break; } }
        memcpy(out, s, best); out[best] = 0;
        const char *r = s + best;
        while (*r == ' ') r++;
        *next = r;
        return r;
    }
    size_t l = strlen(out);                      /* cut, with "..." */
    while (l > 0) {
        do l--; while (l > 0 && ((unsigned char)out[l] & 0xC0) == 0x80);
        snprintf(out + l, n - l, "\xE2\x80\xA6");
        if (!TTF_SizeUTF8(f, out, &tw, &th) && tw <= w) break;
    }
    return s + strlen(s);
}

static void draw_popup(void) {
    float t;
    const RaPopup *p = ra_popup_current(SDL_GetTicks(), &t);
    if (!p) return;
    static SDL_Texture *badge;
    static unsigned badge_serial;
    if (badge_serial != p->serial) {
        if (badge) SDL_DestroyTexture(badge);
        badge = NULL;
        badge_serial = p->serial;
    }
    if (!badge && p->badge && p->bw > 0 && p->bh > 0) {
        SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom((void *)p->badge, p->bw, p->bh, 32, p->bw * 4, SDL_PIXELFORMAT_ABGR8888);
        if (sf) {
            SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
            badge = SDL_CreateTextureFromSurface(ren, sf);
            SDL_FreeSurface(sf);
        }
    }
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    int h = dh / 6 < 90 ? 90 : dh / 6, pad = h / 9, bs = h - 2 * pad;
    int w = dw / 2;
    if (w < h * 4) w = h * 4;
    if (w > dw - 2 * pad) w = dw - 2 * pad;
    /* slide in over the first 6%, out over the last 6% */
    float k = t < 0.06f ? t / 0.06f : t > 0.94f ? (1 - t) / 0.06f : 1;
    if (k < 0) k = 0;
    k = 1 - (1 - k) * (1 - k);                   /* (eased) */
    int x = dx + dw - pad - (int)((w + pad) * k), y = dy + pad;
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 200, 160, 60, 240);
    SDL_RenderFillRect(ren, &(SDL_Rect){x, y, w, h});
    SDL_SetRenderDrawColor(ren, 14, 14, 18, 240);
    SDL_RenderFillRect(ren, &(SDL_Rect){x + 2, y + 2, w - 4, h - 4});
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
    SDL_Rect br = {x + pad, y + pad, bs, bs};
    if (badge) SDL_RenderCopy(ren, badge, NULL, &br);
    else {
        SDL_SetRenderDrawColor(ren, 60, 50, 30, 255);
        SDL_RenderFillRect(ren, &br);
    }
    int tx = x + pad * 2 + bs, tw = w - (tx - x) - pad, row = (h - 2 * pad) / 4;
    int f1 = row * 8 / 10, f2 = row * 9 / 10, f3 = row * 8 / 10;
    line_in(p->header, f1, (SDL_Rect){tx, y + pad, tw, row}, 0, (SDL_Color){230, 190, 90, 255});
    if (p->points[0]) line_in(p->points, f1, (SDL_Rect){tx, y + pad, tw, row}, 1, (SDL_Color){230, 190, 90, 255});
    char title[160];
    fit_text(font(f2), p->title, tw, title, sizeof title, NULL);
    line_in(title, f2, (SDL_Rect){tx, y + pad + row, tw, row}, 0, (SDL_Color){255, 255, 255, 255});
    {   /* the description: two lines, cut with an ellipsis */
        TTF_Font *f = font_regular(f3) ? font_regular(f3) : font(f3);
        const char *rest = tr(p->text);
        for (int l = 0; l < 2 && f && *rest; l++) {
            char ln[300];
            rest = fit_text(f, rest, tw, ln, sizeof ln, l == 1 ? NULL : &rest);
            SDL_Surface *sf = TTF_RenderUTF8_Blended(f, ln, (SDL_Color){185, 185, 190, 255});
            if (!sf) break;
            SDL_Texture *tt = SDL_CreateTextureFromSurface(ren, sf);
            SDL_Rect d = {tx, y + pad + row * (2 + l) + (row - sf->h) / 2, sf->w < tw ? sf->w : tw, sf->h};
            SDL_Rect src = {0, 0, d.w, sf->h};
            if (tt) { SDL_RenderCopy(ren, tt, &src, &d); SDL_DestroyTexture(tt); }
            SDL_FreeSurface(sf);
        }
    }
}

/* ------------------------------------------------------------ events */
static void pump(void) {
    log_beat();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: quit = 1; break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_CLOSE) quit = 1;   /* (no SDL_QUIT while the card's hidden window is open) */
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && !focused()) set_capture(0);
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (!captured && e.button.button == SDL_BUTTON_LEFT) set_capture(1);
            break;
        case SDL_MOUSEMOTION:
            if (captured) { pending_dx += e.motion.xrel; pending_dy += e.motion.yrel; }
            break;
        case SDL_MOUSEWHEEL:
            if (captured && game_player_in_control() && e.wheel.y) g_weapon_request = e.wheel.y > 0 ? 11 : 10;
            else if (captured && e.wheel.y) menu_wheel += e.wheel.y > 0 ? 1 : -1;   /* a list in the menus */
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (pad && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                SDL_GameControllerClose(pad);
                pad = NULL;
                show_toast("Controller disconnected");
            }
            break;
        case SDL_KEYDOWN:
            if (e.key.repeat) break;
            switch (e.key.keysym.scancode) {
            case SDL_SCANCODE_ESCAPE:                 /* playing: the pause menu; otherwise the settings (the mouse is let go there) */
                if (inv_shown()) { inv_back(); return; } /* (RESPeCt's inventory: back, or close it) */
                if (inv_status_page()) { shell_inject = 4; shell_inject_bits = PS_SQUARE; inv_page_back(); return; }   /* (its File or Map page: the game's back) */
                if (MEM_R32(0x8006C118) == 6 && shell_mode() == SH_OFF) { shell_open_pause(); return; }
                if (shell_back()) return;                /* (the title: back from New Game's difficulty) */
                menu_toggle(); return;
            case SDL_SCANCODE_F11: toggle_fullscreen(); break;
            case SDL_SCANCODE_RETURN: if (e.key.keysym.mod & KMOD_ALT) toggle_fullscreen(); break;
            case SDL_SCANCODE_F1: menu_toggle(); return;
            case SDL_SCANCODE_F3: menu_page = ACH_PAGE; ach_scroll = 0; menu_toggle(); return;
            case SDL_SCANCODE_F2: toggle_hd_textures(); break;
            case SDL_SCANCODE_F5: quick_save(); break;
            case SDL_SCANCODE_F6: step_slot(-1); break;
            case SDL_SCANCODE_F7: step_slot(1); break;
            case SDL_SCANCODE_F9: quick_load(); break;
            case SDL_SCANCODE_F12: shot_pending = 1; break;
            case SDL_SCANCODE_F8: capture_key(); break;
            default: break;
            }
            break;
        }
    }
}

/* Smooth camera on a screen faster than 60 Hz: between the game's own
 * frames, a picture for every refresh of the screen (smooth.c draws the
 * camera as it is by then). With vsync each waits for its refresh in
 * SDL_RenderPresent; without, they're spaced by the clock. */
static int screen_hz;
static unsigned extra_sum;                      /* extra pictures, this log period */
static int extra_made;                          /* extra pictures since the game's last frame */
static int smooth_extra(uint64_t left) {
    extern double g_smooth_lead;
    if ((!g_cfg.smooth_camera && !g_cfg.smooth_motion) || menu_open || !render_gpu_active()) return 0;
    static uint32_t checked;
    int hz = screen_hz;
    if (!checked || SDL_GetTicks() - checked > 2000) {
        checked = SDL_GetTicks();
        SDL_DisplayMode m;
        int d = SDL_GetWindowDisplayIndex(win);
        hz = d >= 0 && !SDL_GetCurrentDisplayMode(d, &m) && m.refresh_rate > 1 ? m.refresh_rate : 60;
        screen_hz = hz;
    }
    if (extra_made >= smooth_pace_cap()) return 0;   /* the card's busy enough (smooth.c) */
    if (hz < 65) return 0;                       /* 60 Hz: the game's own pictures are every refresh there is */
    uint64_t freq = SDL_GetPerformanceFrequency(), rp = freq / (uint64_t)hz;
    static double cost = 1;                      /* what making one takes (ms), without the wait for the screen */
    if ((double)left < (double)rp + cost * (double)freq / 1000.0) return 0;   /* the game's next frame first */
    static uint64_t last;
    uint64_t now = SDL_GetPerformanceCounter();
    if (!g_cfg.vsync && now - last < rp) return 0;
    last = now;
    smooth_even((double)now * 1000.0 / (double)freq);
    extra_sum++;
    g_smooth_lead = 1.0 / hz;                    /* seen at the next refresh */
    grab_frame();
    paint();
    g_smooth_lead = 0;
    {
        double c = ((double)(SDL_GetPerformanceCounter() - now) - (double)present_wait) * 1000.0 / (double)freq;
        cost += ((c < 0 ? 0 : c > 20 ? 20 : c) - cost) / 8;
    }
    extra_made++;
    fps_extra++;
    return 1;
}

void plat_poll_look(void) {
    if (!captured || menu_open || suppress_keys) return;
    SDL_PumpEvents();
    SDL_Event e;
    while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_MOUSEMOTION, SDL_MOUSEMOTION) > 0) {
        pending_dx += e.motion.xrel;
        pending_dy += e.motion.yrel;
    }
    long dx = pending_dx, dy = pending_dy;
    if (!dx && !dy) return;
    pending_dx = pending_dy = 0;
    int mx = scaled(&frac_x, dx * 2.0 * g_cfg.sens_x);
    int my = scaled(&frac_y, dy * 2.0 * g_cfg.sens_y * (g_cfg.invert_y ? -1 : 1));
    g_input.mouse_dx += mx;
    g_input.mouse_dy += my;
    g_input.look_dx += mx;
    g_input.look_dy += my;
}

static int in_cutscene(void) {
    return g_frame - g_mdec_frame < 8 ||
           (MEM_R32(0x8006C118) == 6 && MEM_R8(0x80062DEC) == 0 && MEM_R16(0x80063B5C) == 0 &&
            MEM_R32(0x800BB19C) != 3 && (MEM_R32(0x800BBB58) || MEM_R32(0x800BBB60)));
}

/* Auto resolution: the game falling behind at a resolution above 1x: one
 * step lower, with a message. */
static void auto_resolution(int late) {
    static int frames, lates, quiet = 300;
    int card = render_gpu_active();              /* (by the card's own work, with no extra pictures made: see main_win32.c) */
    if (card) late = !extra_made && smooth_pace_card() > 1000.0 / 59.83 * 0.9;
    if (!g_cfg.auto_resolution || render_scale() <= (card ? 2 : 1)) { frames = lates = 0; return; }
    if (quiet > 0) { quiet--; return; }
    frames++;
    lates += late;
    if (frames < 120) return;
    int drop = lates * 10 >= frames * 6;
    if (drop || !card) rt_log("auto resolution: %d of %d frames late at %dx", lates, frames, render_scale());
    frames = lates = 0;
    if (!drop) return;
    int s = render_scale() - 1;
    g_cfg.resolution_scale = s;
    render_set_scale(s);
    grab_frame();
    save_settings();
    char m[160];
    snprintf(m, sizeof m, tr("Resolution lowered to %dx to keep the game at full speed (resolution_scale in resurv.ini)"), s);
    show_toast(m);
    quiet = 180;                                        /* (then looks again: 4x to 1x in seconds, not most of a minute) */
}

/* The window and the screen it's on, when they change. */
static void log_display(void) {
    static int ww, wh, full = -1, n;
    if (n++ % 120) return;
    int w, h, d = SDL_GetWindowDisplayIndex(win);
    SDL_DisplayMode m;
    SDL_GetRendererOutputSize(ren, &w, &h);
    if ((w == ww && h == wh && full == g_cfg.fullscreen) || d < 0 || SDL_GetCurrentDisplayMode(d, &m)) return;
    ww = w; wh = h; full = g_cfg.fullscreen;
    rt_log("display: the picture %dx%d, %s; the screen %dx%d at %d Hz, %d connected", w, h, full ? "fullscreen" : "in a window", m.w, m.h, m.refresh_rate, SDL_GetNumVideoDisplays());
}

void plat_frame(void) {
    log_frame();
    log_display();
    if (g_frame == 1 || g_frame % 300 == 0) rt_log("frame %u (last loop %08X)", g_frame, g_poll_pc);
    { const char *cast_said(void); const char *c = g_frame > 1650 ? cast_said() : NULL; if (c) show_toast(c); }   /* (at the title: the BioRand folder's characters) */
    if (g_frame == 120) {
        int modfs_used(void), modfs_mods(void), modfs_skipped(void), modfs_extracted(void);
        char m[192] = "";
        size_t l = 0;
        if (modfs_extracted()) l += (size_t)snprintf(m, sizeof m, tr("%d originals written to the extract folder. "), modfs_extracted());
        if (modfs_skipped())
            snprintf(m + l, sizeof m - l, tr("Mods: %d files from %d mods; %d not used (why: resurv.log)"), modfs_used(), modfs_mods(), modfs_skipped());
        else if (modfs_used())
            snprintf(m + l, sizeof m - l, tr("Mods: %d files from %d mods (details in resurv.log)"), modfs_used(), modfs_mods());
        if (m[0]) show_toast(m);
    }
    pad_update();
    {   /* L3 + R3: the settings panel */
        static int was;
        int both = pad_ok && SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSTICK) &&
                   SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSTICK);
        if (both && !was && !menu_open) { menu_toggle(); pad_sprint = 0; }
        was = both;
    }
    int fast = g_cfg.skip_intro && g_frame < 1560 && !any_key_pressed;
    int blind = fast;                            /* skipped by a setting: not drawn or shown at all, so a slow machine is through it as soon as it can be */
    {
        int16_t step = (int16_t)MEM_R16(0x800B3D2C);
        if (step >= 1 && step <= 14 && ff_held()) fast = 1;
        /* Skip door transitions (the setting): the same by itself, but in
         * the last step (14, the fade in) only briefly: a room's opening
         * cutscene plays during it, and that's the other setting's. */
        static int in14;
        in14 = step == 14 ? in14 + 1 : 0;
        if (g_cfg.skip_doors && step >= 1 && (step <= 13 || in14 <= 30)) fast = blind = 1;
    }
    cutscene_frames = in_cutscene() ? cutscene_frames + 1 : 0;
    int skippable;
    {   /* An event the player started (picking up an item, checking
         * something: a button pressed just before it) isn't a cutscene to
         * skip: it waits for the player, who wants to see it. Unless the
         * camera then moves (GsWSMATRIX, the view): a scene the check
         * started, which is skipped from there. */
        extern uint32_t g_pickup_frame;               /* item_pickup.c */
        int picking = g_pickup_frame && g_frame - g_pickup_frame < 90;
        static uint32_t act_frame;
        static int player_event;
        static uint32_t view0[8];
        uint32_t view[8];
        for (int i = 0; i < 8; i++) view[i] = MEM_R32(0x80065BB0u + 4u * (uint32_t)i);
        if (game_player_in_control() && ((g_input.buttons & (PS_CROSS | PS_CIRCLE | PS_SQUARE | PS_TRIANGLE)) || g_input.mouse_left || g_input.gun_trigger)) act_frame = g_frame;   /* (the mouse or the gun: the game's OK, which picks things up) */
        if (cutscene_frames == 1) {
            player_event = g_frame - act_frame < 15 || game_item_at_hand(); memcpy(view0, view, sizeof view); cut_by_player = player_event;
            if (g_cfg.skip_cutscenes) rt_log("skip: a cutscene starts (a button %u frames before: %s)", (unsigned)(g_frame - act_frame), player_event ? "the player's, shown" : "skipped");
        }
        { static int was; if (was && !cutscene_frames && g_cfg.skip_cutscenes) rt_log("skip: the cutscene ends after %d frames", was); was = cutscene_frames; }
        if (!cutscene_frames) player_event = cut_by_player = 0;
        if (player_event) {
            int moved = 0;
            for (int i = 0; i < 9; i++) {                 /* the rotation (4096 = 1.0) */
                int d = (int16_t)(view[i / 2] >> (i % 2 * 16)) - (int16_t)(view0[i / 2] >> (i % 2 * 16));
                if (d > 40 || d < -40) moved = 1;
            }
            for (int i = 5; i < 8; i++) {                 /* the translation */
                int d = (int32_t)view[i] - (int32_t)view0[i];
                if (d > 300 || d < -300) moved = 1;
            }
            /* An item being picked up turns the camera to it and back: never
             * skipped (the screen went black for a moment, twice), so the
             * view a scene is told by is the one after that. The turn comes
             * first, up to 70 frames or so before the pick-up itself: only
             * what goes on for longer without one is a scene. */
            static int moved_for;
            if (picking) { memcpy(view0, view, sizeof view); moved = 0; }
            moved_for = !moved ? 0 : cutscene_frames == 1 ? 1 : moved_for + 1;
            if (moved_for >= 90) { player_event = 0; moved_for = 0; if (g_cfg.skip_cutscenes) rt_log("skip: the camera moved: skipped from here"); }
        }
        skippable = cutscene_frames && !player_event && !picking;
        cut_bars = g_widescreen && skippable;       /* draw_overlays: a cutscene is 4:3 */
    }
    if (cutscene_frames && (ff_held() || (g_cfg.skip_cutscenes && skippable))) fast = 1;   /* (the ones the game can't skip, with the setting) */
    if (skippable && g_cfg.skip_cutscenes) blind = 1;
    {   /* A message box waits for the player's button (an item's "you got",
         * a question, a line of a scene): it's shown, never run past or
         * blacked out, even in a cutscene being skipped (picking up the
         * key from the body: the walk up to it starts the scene, no button). */
        static uint32_t in_control_frame;
        static int msg_was, msg_player;
        int msg = MEM_R32(0x800BA9F4u) != 0;
        if (game_player_in_control()) in_control_frame = g_frame;
        if (msg && !msg_was) {
            msg_player = g_frame - in_control_frame < 30 || cut_by_player;
            if (g_cfg.skip_cutscenes && cutscene_frames)
                rt_log("skip: a message (control %u frames before, cutscene %s): shown", (unsigned)(g_frame - in_control_frame), cut_by_player ? "the player's" : "not the player's");
        }
        msg_was = msg;
        (void)msg_player;
        if (msg) { if (cutscene_frames && !ff_held()) fast = 0; blind = 0; }
        {   /* the 4:3 bars: none in a scene with the player's messages; and only
             * once the want has held for a moment (a scripted event's flags
             * come and go: the bars flickered) */
            static int msg_in_cut, bars_on, bars_count;
            if (!cutscene_frames) msg_in_cut = bars_on = bars_count = 0;
            else if (msg || (MEM_R32(0x800BBB64u) == 0 && MEM_R32(0x8006C118) == 6)) msg_in_cut = 1;   /* (an item being picked up: its message comes 50 frames later) */
            int want = cut_bars && !msg_in_cut && !blind;   /* (skipped: the screen is black, and what's shown next isn't a cutscene) */
            if (msg_in_cut || blind) bars_on = bars_count = 0;   /* (off at once: they'd stand over the message a moment) */
            else if (want != bars_on) { if (++bars_count >= (want ? 60 : 12)) { bars_on = want; bars_count = 0; } }   /* (on after 1 s: a scene's message can come that late) */
            else bars_count = 0;
            cut_bars = bars_on;
            { static int was; if (was != cut_bars) rt_log("bars: %s, %d frames into the cutscene", cut_bars ? "on" : "off", cutscene_frames); was = cut_bars; }
        }
        static int black_run;                    /* (a long skip, the screen black: a note that it's not frozen) */
        black_run = blind && cutscene_frames && skippable ? black_run + 1 : 0;
        if (black_run == 150) show_toast("Skipping the cutscene...");
    }
    if (inv_busy()) fast = 1;                    /* RESPeCt's inventory: the game carrying out a choice, as fast as it goes */
    if (ff_held() || !fast) blind = 0;           /* (held: fast-forward, to watch) */
    { extern int g_gpu_skip; g_gpu_skip = blind; }                          /* gpu.c */
    audio_silent = blind || inv_busy();          /* and not heard: scraps of every sound in it, run together, are no good to anyone (the inventory's quick work too) */
    uint64_t freq = SDL_GetPerformanceFrequency(), t0 = SDL_GetPerformanceCounter();
    /* timing, every 10 s in the log: the game (and its drawing) between
     * frames, making the picture, showing it */
    static uint64_t last_end, sum_game, sum_grab, sum_show, sum_wait, worst_game, frame_wait;
    static int nt;
    if (last_end) {
        uint64_t g = t0 - last_end;
        sum_game += g;
        if (g > worst_game) worst_game = g;
    }
    int behind_now = last_end > next_frame && last_end - next_frame > freq / 250;   /* (this frame began late, not: the game took a while in it) */
    uint64_t phase_wait = 0;
    if (last_end && !fast && !blind && !menu_open && (g_cfg.smooth_camera || g_cfg.smooth_motion) && render_gpu_active() &&
        (!smooth_pace_cap() || screen_hz < 65) && (!g_cfg.vsync || screen_hz >= 65)) {
        /* the picture at the same moment of every frame (smooth_pace.c); with
         * vsync on a 60 Hz screen, the screen sees to that */
        uint64_t was = t0, at = last_end + (uint64_t)(smooth_phase((double)(t0 - last_end) * 1000.0 / (double)freq) * (double)freq / 1000.0);
        while (t0 < at) {
            if (at - t0 > freq / 500) SDL_Delay(1);
            t0 = SDL_GetPerformanceCounter();
        }
        phase_wait = t0 - was;
    }
    fps_frame(t0, freq);
    static uint64_t last_paint;
    /* The sound's queue is running low and the game is behind: a picture now
     * and then isn't shown. Waiting for the screen with each one (vsync), the
     * game could never go faster than the screen to make up for a hitch:
     * every one took a little more off the queue, until it ran dry. */
    static int since_skip;
    int late = !fast && !blind && audio_dev && next_frame && ++since_skip >= 4
        && aout_low() && behind_now;
    if (late) since_skip = 0;
    /* (a skip by a setting: only a few pictures a second, which are the
     * black: gpu.c gives the display as off, in place of the last frame standing still) */
    if (late) frame_wait = 0;
    else if (blind ? t0 - last_paint >= freq / 8 : (!fast || t0 - last_paint >= freq / 60)) {
        last_paint = t0;
        if (!fast) smooth_even((double)t0 * 1000.0 / (double)freq);
        grab_frame();
        uint64_t t1 = SDL_GetPerformanceCounter();
        paint();
        uint64_t t2 = SDL_GetPerformanceCounter();
        sum_grab += t1 - t0;
        sum_show += t2 - t1 - present_wait;
        sum_wait += present_wait;
        frame_wait = present_wait;
    } else frame_wait = 0;
    if (render_gpu_active()) rgpu_frame_tick();
    if (++nt >= 600) {
        double ms = 1000.0 / (double)freq;
        if (render_gpu_active()) {
            double ca, cm, pa, pm;
            rgpu_timing(&ca, &cm, &pa, &pm);
            if (ca >= 0) rt_log("timing: the graphics card %.1f ms a frame (slowest %.1f)", ca, cm);
        }
        rt_log("timing: a frame on average: the game %.1f ms (slowest %.1f), the picture %.1f ms, showing it %.1f ms, "
               "waiting for the screen %.1f ms (%dx, %s, vsync %s)",
               sum_game * ms / nt, worst_game * ms, sum_grab * ms / nt, sum_show * ms / nt, sum_wait * ms / nt, render_scale(),
               fast ? "fast-forward" : "normal speed", g_cfg.vsync ? "on" : "off");
        char even[160];
        smooth_even_text(even, sizeof even);
        rt_log("timing: %s; Smooth camera %s, Smooth movement %s; screen %d Hz, %.1f extra pictures a frame (up to %d)", even,
               g_cfg.smooth_camera ? "on" : "off", g_cfg.smooth_motion ? "on" : "off", screen_hz, (double)extra_sum / nt, smooth_pace_cap());
        smooth_log_turns();
        texpack_log_pops();
        extra_sum = 0;
        sum_game = sum_grab = sum_show = sum_wait = worst_game = 0;
        nt = 0;
    }
    uint64_t shown = SDL_GetPerformanceCounter();
    pump();
    {   /* RetroAchievements (ra.c): this vertical blank's checks; a new login token kept */
        void ra_frame(int paused);
        int ra_settings_changed(void);
        ra_frame(0);
        if (ra_settings_changed()) save_settings();
    }
    shell_tick();
    if (shell_mode() == SH_PAUSE) {              /* the pause menu */
        shell_run();
        last_end = 0;
        last_paint = 0;
    }
    if (menu_open) {                             /* the game waits while the settings are open */
        menu_run();
        last_end = 0;
        last_paint = 0;
    }
    if (quit) {
        set_capture(0);
        if (pad) SDL_GameControllerRumble(pad, 0, 0, 0);
        save_settings();
        SDL_Quit();
        exit(0);
    }
    read_input();
    if (blind) aout_quiet();
    if (fast) {
        audio_pump_to(AUDIO_TARGET);
        int16_t junk[1024 * 2];
        while (spu_take_samples(junk, 1024) > 0) {}
        next_frame = 0;
        last_end = SDL_GetPerformanceCounter();
        return;
    }
    audio_pump_to(0);
    /* Pace to the PS1's frame rate (263 lines of 2152 cycles at 33.8688 MHz,
     * about 59.83 Hz), nudged by the sound queue so sound never drifts. */
    uint64_t now = SDL_GetPerformanceCounter();
    uint64_t period = freq * (263ULL * 2152) / CPU_HZ;
    {   /* too slow: this frame's own work (the game, the picture, showing it) took most of a frame */
        uint64_t work = last_end ? now - last_end : 0;
        work = work > frame_wait + phase_wait ? work - frame_wait - phase_wait : 0;
        auto_resolution(work > period * 95 / 100);
    }
    uint64_t worked = now;
    int q = audio_queued();
    if (audio_dev && q > AUDIO_TARGET + 2) period += period / 50;
    else if (audio_dev && aout_low()) period -= period / 20;      /* (nearly dry: refill sooner) */
    else if (audio_dev && q < AUDIO_TARGET - 2) period -= period / 50;
    /* (next_frame: still when this one began, so its end is a period on) */
    smooth_pace(rgpu_last_ms(), extra_made, next_frame ? ((double)now - (double)next_frame - (double)period) * 1000.0 / (double)freq : 0);
    if (screen_hz >= 65 && (g_cfg.smooth_camera || g_cfg.smooth_motion) && !menu_open && !in_cutscene()) {
        int s = smooth_pace_advice(render_scale());
        if (s) { char m[240]; snprintf(m, sizeof m, tr("At %dx the graphics card has no time for more than 60 pictures a second. %dx: more, as smooth as your screen (Resolution, Esc > Display)"), render_scale(), s); show_toast(m); }
    }
    extra_made = 0;
    if (!next_frame || (now > next_frame && now - next_frame > period * 4)) next_frame = now;
    next_frame += period;
    for (;;) {
        now = SDL_GetPerformanceCounter();
        if (now >= next_frame) break;
        uint64_t left = next_frame - now;
        if (smooth_extra(left)) continue;
        if (left > freq / 500) SDL_Delay(1);
    }
    now = SDL_GetPerformanceCounter();
    if (last_end) {                              /* (audio_out.c's log: where a long frame's time went) */
        double k = 1000.0 / (double)freq;
        aout_frame((double)(t0 - last_end - phase_wait) * k, (double)(shown - t0) * k, (double)(worked - shown) * k, (double)(now - last_end) * k);
    }
    last_end = now;
}

int plat_quit(void) { return quit; }

void plat_fatal(const char *msg) {
    rt_log("fatal: %s", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "RESPeCt", msg, win);
}

/* ------------------------------------------------------------ RetroAchievements' web requests
 * (ra.c, on its threads): libcurl. The answer's HTTP status, or -1. */
typedef struct { char *p; size_t n, cap; } HttpBuf;
static size_t http_write(char *data, size_t size, size_t nmemb, void *u) {
    HttpBuf *b = u;
    size_t n = size * nmemb;
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2;
        b->p = realloc(b->p, b->cap);
    }
    memcpy(b->p + b->n, data, n);
    b->n += n;
    b->p[b->n] = 0;
    return n;
}
static int curl_http(const char *url, const char *post, const char *ctype, const char *ua, char **body, size_t *len) {
    HttpBuf b = {0};
    CURL *c = curl_easy_init();
    if (!c) return -1;
    struct curl_slist *h = NULL;
    char ct[160];
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, ua);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, http_write);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &b);
    if (post) {
        snprintf(ct, sizeof ct, "Content-Type: %s", ctype ? ctype : "application/x-www-form-urlencoded");
        h = curl_slist_append(h, ct);
        curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, post);
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)strlen(post));
    }
    long status = -1;
    if (curl_easy_perform(c) == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(h);
    curl_easy_cleanup(c);
    *body = b.p;
    *len = b.n;
    return (int)status;
}

/* ------------------------------------------------------------ start */
int disc_image_open(const char *path, char *err, size_t n);
int disc_verify(char *err, size_t n);

static int disc_ok(const char *path) {
    char err[512];
    if (!disc_image_open(path, err, sizeof err) || !disc_verify(err, sizeof err)) {
        rt_log("disc: %s: %s", path, err);
        return 0;
    }
    return 1;
}

/* The disc: the one given, data/disc.bin, or a .cue, .chd or .bin next to
 * the program (or in its data folder). */
static int find_disc(const char *arg, char *path, size_t n) {
    if (arg && *arg) {
        if (disc_ok(arg)) { snprintf(path, n, "%s", arg); return 1; }
        return 0;
    }
    snprintf(path, n, "%sdata/disc.bin", base_dir);
    if (!access(path, R_OK) && disc_ok(path)) return 1;
    static const char *const exts[] = {".cue", ".chd", ".bin"};
    const char *subs[] = {"", "data/"};
    for (int s = 0; s < 2; s++)
        for (int e = 0; e < 3; e++) {
            char dir[1200];
            snprintf(dir, sizeof dir, "%s%s", base_dir, subs[s]);
            DIR *d = opendir(dir);
            if (!d) continue;
            struct dirent *de;
            while ((de = readdir(d))) {
                size_t l = strlen(de->d_name), el = strlen(exts[e]);
                if (l <= el || strcasecmp(de->d_name + l - el, exts[e])) continue;
                snprintf(path, n, "%s%s", dir, de->d_name);
                if (disc_ok(path)) { closedir(d); return 1; }
            }
            closedir(d);
        }
    return 0;
}

/* A folder of HD textures: the one resurv.ini names, or textures/ next to
 * the program. */
/* ------------------------------------------------------------ HD texture pack
 * As on Windows (setup_win32.c): the pack set in resurv.ini (a folder or an
 * archive), or a folder of pack images anywhere next to the program (a few
 * levels down), or an archive next to it (.zip, .rar, .7z), unpacked once
 * into "textures" with whatever unpacker the system has. */
static int pack_image_name(const char *name) {
    unsigned h, p;
    int n = 0;
    if (sscanf(name, "%x-%x.%n", &h, &p, &n) != 2 || !n)
        if (sscanf(name, "%x-index.%n", &h, &n) != 1 || !n)      /* (palette indices: texpack.c) */
            if (sscanf(name, "%x.%n", &h, &n) != 1 || !n) return 0;
    const char *e = name + n;
    return !strcasecmp(e, "png") || !strcasecmp(e, "jpg") || !strcasecmp(e, "jpeg") || !strcasecmp(e, "bmp") || !strcasecmp(e, "tga");
}

static int is_dir(const char *p) { struct stat st; return !stat(p, &st) && S_ISDIR(st.st_mode); }

static int pack_images_in(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *de;
    int n = 0;
    while (d && (de = readdir(d))) n += pack_image_name(de->d_name);
    if (d) closedir(d);
    return n;
}

static int not_pack_folder(const char *name) {
    return !strcasecmp(name, "data") || !strcasecmp(name, "saves") || !strcasecmp(name, "disc") || !strcasecmp(name, "mods") ||
           !strcasecmp(name, "screenshots") || !strcasecmp(name, "extract") || !strcasecmp(name, "fonts");
}

/* A mod's HD add-on, "<name>-hd/textures" (JasonHababou's HD text, one per
 * language): it goes in mods, over the pack, and is never the pack. */
static int addon_path(const char *p) {
    const char *t = strcasestr(p, "-hd/textures");
    return t && (t[12] == 0 || t[12] == '/');
}

/* The folder of a pack's images: the one with the most of them (at least 20)
 * in dir or a few levels down; archives often hold a folder or two around
 * the images, and an add-on unpacked next to the pack has fewer. */
static void best_pack_dir(const char *dir, int depth, int *best, char *out, size_t n) {
    if (addon_path(dir)) return;
    int here = pack_images_in(dir);
    if (here >= 20 && here > *best) { *best = here; snprintf(out, n, "%s", dir); }
    if (depth >= 4) return;
    DIR *d = opendir(dir);
    struct dirent *de;
    while (d && (de = readdir(d))) {
        if (de->d_name[0] == '.' || (depth == 0 && not_pack_folder(de->d_name))) continue;
        if (!strcasecmp(de->d_name, "PICTURES")) continue;   /* the game's own pictures (extract's folder, whatever it's been renamed) or a mod's: not a pack */
        char sub[1400];
        snprintf(sub, sizeof sub, "%s/%s", dir, de->d_name);
        if (is_dir(sub)) best_pack_dir(sub, depth + 1, best, out, n);
    }
    if (d) closedir(d);
}

static int find_pack_dir(const char *dir, int depth, char *out, size_t n) {
    int best = 0;
    best_pack_dir(dir, depth, &best, out, n);
    return best > 0;
}

static int is_archive(const char *name) {
    const char *e = strrchr(name, '.');
    return e && (!strcasecmp(e, ".zip") || !strcasecmp(e, ".rar") || !strcasecmp(e, ".7z"));
}

static int have_tool(const char *t) {
    char c[128];
    snprintf(c, sizeof c, "command -v %s >/dev/null 2>&1", t);
    return system(c) == 0;
}

/* a message on a black window while something takes a while */
static void busy_screen(const char *msg) {
    if (!ren) return;
    SDL_Event e;
    while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) quit = 1;
    int cw, ch;
    SDL_GetRendererOutputSize(ren, &cw, &ch);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    int fh = ch / 26 < 14 ? 14 : ch / 26;
    text_at(msg, fh, (SDL_Rect){fh * 2, ch / 2 - fh * 2, cw - fh * 4, fh * 6}, 0, (SDL_Color){235, 235, 235, 255}, 1);
    SDL_RenderPresent(ren);
}

/* The command that lists (dest NULL) or unpacks the archive into dest, with
 * the first unpacker the system has; 0: none. */
static int archive_cmd(const char *archive, const char *dest, char *cmd, size_t n) {
    const char *e = strrchr(archive, '.');
    int zip = !strcasecmp(e, ".zip"), rar = !strcasecmp(e, ".rar");
    cmd[0] = 0;
    if (rar && have_tool("unrar")) {             /* (Debian's and Ubuntu's 7z reads .rar only with 7zip-rar) */
        if (dest) snprintf(cmd, n, "unrar x -o+ \"%s\" \"%s/\" 2>&1", archive, dest);
        else snprintf(cmd, n, "unrar lb \"%s\" 2>&1", archive);
    } else if (have_tool("7z") || have_tool("7zz")) {
        const char *t = have_tool("7z") ? "7z" : "7zz";
        if (dest) snprintf(cmd, n, "%s x -y -bb1 -o\"%s\" \"%s\" 2>&1", t, dest, archive);
        else snprintf(cmd, n, "%s l -ba \"%s\" 2>&1", t, archive);
    } else if (have_tool("bsdtar")) {
        if (dest) snprintf(cmd, n, "bsdtar -xvf \"%s\" -C \"%s\" 2>&1", archive, dest);
        else snprintf(cmd, n, "bsdtar -tf \"%s\" 2>&1", archive);
    } else if (rar && have_tool("unrar")) {
        if (dest) snprintf(cmd, n, "unrar x -o+ \"%s\" \"%s/\" 2>&1", archive, dest);
        else snprintf(cmd, n, "unrar lb \"%s\" 2>&1", archive);
    } else if (zip && have_tool("unzip")) {
        if (dest) snprintf(cmd, n, "unzip -o \"%s\" -d \"%s\" 2>&1", archive, dest);
        else snprintf(cmd, n, "unzip -Z1 \"%s\" 2>&1", archive);
    } else if (zip && have_tool("python3")) {
        if (dest)
            snprintf(cmd, n, "python3 -c 'import sys,zipfile;z=zipfile.ZipFile(sys.argv[1]);[print(m) or z.extract(m,sys.argv[2]) for m in z.namelist()]' \"%s\" \"%s\" 2>&1",
                     archive, dest);
        else snprintf(cmd, n, "python3 -c 'import sys,zipfile;print(\"\\n\".join(zipfile.ZipFile(sys.argv[1]).namelist()))' \"%s\" 2>&1", archive);
    }
    return cmd[0] != 0;
}

/* Pack images named in the command's output (a listing or an unpacker's
 * progress), the screen kept up to date if msg. */
static int addon_images;                       /* of those, in a mod's HD add-on (addon_path) */
static int quiet_total;                        /* >0: RecompLauncher's setup step: progress lines, not the screen */
void prepare_progress(double f, const char *text);   /* prepare.c */
static int run_counting(const char *cmd, const char *msg, int *exit_code) {
    FILE *p = popen(cmd, "r");
    if (!p) { *exit_code = -1; return 0; }
    char line[1024], m[300];
    int n = 0;
    uint32_t shown = 0;
    while (fgets(line, sizeof line, p)) {
        size_t l = strcspn(line, "\r\n");
        while (l && (line[l - 1] == ' ' || line[l - 1] == '\t')) l--;
        line[l] = 0;
        const char *b = strrchr(line, '/');
        if (!b) b = strrchr(line, ' ');
        b = b ? b + 1 : line;
        if (pack_image_name(b)) { n++; if (addon_path(line)) addon_images++; }
        if (msg && quiet_total) {
            if (n % 25 == 0) prepare_progress((double)n / quiet_total, "Unpacking the HD texture pack");
        } else if (msg && SDL_GetTicks() - shown > 100) {
            shown = SDL_GetTicks();
            snprintf(m, sizeof m, "%s\n%d images", msg, n);
            busy_screen(m);
        }
    }
    *exit_code = pclose(p);
    return n;
}

/* Unpack the archive into dest if it holds a pack. 1: done; 0: not a pack,
 * or why says why it couldn't be. */
static int unpack_archive(const char *archive, const char *dest, char *why, size_t wn) {
    char cmd[3000];
    const char *e = strrchr(archive, '.');
    if (!archive_cmd(archive, NULL, cmd, sizeof cmd)) {
        snprintf(why, wn, "this system has nothing that opens %s files (on Mint: sudo apt install 7zip)", e);
        return 0;
    }
    addon_images = 0;
    int r, listed = run_counting(cmd, NULL, &r);
    rt_log("texpack: %s lists %d pack images, %d of them in mods' HD add-ons (exit %d)", archive, listed, addon_images, r);
    if (listed < 20) {
        if (r != 0) snprintf(why, wn, "it couldn't be read (resurv.log has the command)");
        return 0;
    }
    if (listed - addon_images < 20) {               /* (not a pack's worth outside the add-ons) */
        const char *b = strrchr(archive, '/');
        snprintf(why, wn, "%s holds HD add-ons for mods, not a texture pack: copy your language's folder from it "
                 "(english-hd, say) into the mods folder; they go over Leigiboy's pack", b ? b + 1 : archive);
        rt_log("texpack: %s", why);
        return -1;
    }
    if (quiet_total) quiet_total = listed;
    archive_cmd(archive, dest, cmd, sizeof cmd);
    mkdir(dest, 0755);
    rt_log("texpack: unpacking: %s", cmd);
    int n = run_counting(cmd, "Unpacking the HD texture pack (one time only)...", &r);
    rt_log("texpack: unpacked %d images (exit %d)", n, r);
    if (r != 0) {
        if (!strcasecmp(e, ".rar") && cmd[0] == '7')
            snprintf(why, wn, "7-Zip here can't unpack .rar files (on Mint: sudo apt install 7zip-rar, or unrar)");
        else snprintf(why, wn, "unpacking it failed (is the disk full? resurv.log has the command)");
        return 0;
    }
    return 1;
}

/* RecompLauncher's setup step (prepare.c): the HD pack the player picked,
 * into base/textures, with no window. 2: a pack is there already. */
static int prepare_unpack_hd(const char *base, const char *archive, char *why, size_t wn) {
    char tex[1300], tmp[1300], out[1400];
    snprintf(tex, sizeof tex, "%stextures", base);
    snprintf(tmp, sizeof tmp, "%stextures.unpacking", base);
    if (find_pack_dir(tex, 1, out, sizeof out)) return 2;
    quiet_total = 1;
    int r = unpack_archive(archive, tmp, why, wn);
    quiet_total = 0;
    if (r <= 0) {
        if (!r && !why[0]) snprintf(why, wn, "it isn't an HD texture pack");
        char cmd[1400];
        snprintf(cmd, sizeof cmd, "rm -rf '%s'", tmp);
        if (system(cmd)) {}
        return r;
    }
    if (rename(tmp, tex)) { snprintf(why, wn, "the textures folder couldn't be made (one is in the way?)"); return 0; }
    if (!find_pack_dir(tex, 1, out, sizeof out)) { snprintf(why, wn, "no pack images ended up in the textures folder"); return 0; }
    return 1;
}

/* A pack unpacked badly (an unpacker that couldn't read the archive leaves
 * empty or cut-off images): say so, once. */
static void check_pack(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *de;
    int total = 0, bad = 0;
    while (d && (de = readdir(d))) {
        if (!pack_image_name(de->d_name)) continue;
        const char *x = strrchr(de->d_name, '.');
        if (!x || strcasecmp(x, ".png")) continue;
        char p[1500];
        snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
        unsigned char h[8] = {0};
        FILE *f = fopen(p, "rb");
        size_t got = f ? fread(h, 1, 8, f) : 0;
        if (f) fclose(f);
        total++;
        bad += got < 8 || memcmp(h, "\x89PNG\r\n\x1a\n", 8) != 0;
    }
    if (d) closedir(d);
    if (bad && bad * 20 > total) {
        rt_log("texpack: %d of %d images in %s aren't readable PNGs: the pack didn't unpack properly", bad, total, dir);
        show_toast("The HD texture pack didn't unpack properly: delete the \"textures\" folder and start again (a .rar needs: sudo apt install 7zip-rar)");
    }
}

static void open_texture_pack(void) {
    char out[1400], why[300] = "", path[1200], tex[1200];
    snprintf(tex, sizeof tex, "%stextures", base_dir);
    if (g_cfg.texture_pack[0]) {
        if (g_cfg.texture_pack[0] == '/') snprintf(path, sizeof path, "%s", g_cfg.texture_pack);
        else snprintf(path, sizeof path, "%s%s", base_dir, g_cfg.texture_pack);
        size_t l = strlen(path);
        while (l > 1 && path[l - 1] == '/') path[--l] = 0;
        if (is_dir(path) && find_pack_dir(path, 1, out, sizeof out)) { texpack_open(out), check_pack(out); return; }
        if (!is_dir(path) && access(path, R_OK) == 0 && is_archive(path)) {
            if (find_pack_dir(tex, 1, out, sizeof out)) { texpack_open(out), check_pack(out); return; }
            if (unpack_archive(path, tex, why, sizeof why) > 0 && find_pack_dir(tex, 1, out, sizeof out)) { texpack_open(out), check_pack(out); return; }
        }
        rt_log("texpack: texture_pack = %s wasn't found or holds no HD textures%s%s; looking next to the program", g_cfg.texture_pack,
               why[0] ? ": " : "", why);
    }
    {   /* a folder of images anywhere next to the program */
        char d[1200];
        snprintf(d, sizeof d, "%s", base_dir);
        if (strlen(d) > 1) d[strlen(d) - 1] = 0;
        if (find_pack_dir(d, 0, out, sizeof out) && strcmp(out, d)) { texpack_open(out), check_pack(out); return; }
    }
    /* an archive next to it, unpacked once (packs before a .zip of the disc) */
    DIR *dd = opendir(base_dir);
    struct dirent *de;
    char cand[16][1200];
    int nc = 0;
    while (dd && nc < 16 && (de = readdir(dd))) {
        char p[1400];
        struct stat st;
        snprintf(p, sizeof p, "%s%s", base_dir, de->d_name);
        if (!is_archive(de->d_name) || stat(p, &st) || !S_ISREG(st.st_mode) || st.st_size < (1 << 20)) continue;
        snprintf(cand[nc++], sizeof cand[0], "%s", p);
        if (strcasestr(de->d_name, "textur") && nc > 1) {
            char t[1200];
            memcpy(t, cand[0], sizeof t); memcpy(cand[0], cand[nc - 1], sizeof t); memcpy(cand[nc - 1], t, sizeof t);
        }
    }
    if (dd) closedir(dd);
    for (int i = 0; i < nc; i++) {
        /* only what holds pack images: a look at its listing would need the
         * same tools, so it's unpacked and checked (a disc's .zip has none) */
        char tmp[1300];
        snprintf(tmp, sizeof tmp, "%s.unpacking", tex);
        why[0] = 0;
        int u = unpack_archive(cand[i], tmp, why, sizeof why);
        if (u < 0) { show_toast(why); continue; }
        if (!u) {
            char cmd[1400];
            snprintf(cmd, sizeof cmd, "rm -rf \"%s\"", tmp);
            if (system(cmd) != 0) {}
            if (strcasestr(cand[i], "textur") && why[0]) {
                char m[400];
                snprintf(m, sizeof m, "The HD texture pack can't be unpacked here: %s. Or unpack it into this folder yourself.", why);
                show_toast(m);
                rt_log("texpack: %s: %s", cand[i], why);
            }
            continue;
        }
        if (find_pack_dir(tmp, 1, out, sizeof out)) {
            if (!is_dir(tex) && rename(tmp, tex) == 0) {
                if (find_pack_dir(tex, 1, out, sizeof out)) {
                    rt_log("texpack: %s unpacked into textures/ (it can be deleted now)", cand[i]);
                    show_toast("HD texture pack installed (the \"textures\" folder); the archive can be deleted now");
                    texpack_open(out), check_pack(out);
                    return;
                }
            } else { texpack_open(out), check_pack(out); return; }
        } else {
            char cmd[1400];
            snprintf(cmd, sizeof cmd, "rm -rf \"%s\"", tmp);
            if (system(cmd) != 0) {}
        }
    }
    if (!nc) rt_log("texpack: no HD texture pack next to the program");
}

static void find_font(void) {
    static const char *const fonts[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf", "/usr/share/fonts/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/DejaVuSans-Bold.ttf", "/usr/share/fonts/google-noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf", "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
    };
    char own[1200];
    snprintf(own, sizeof own, "%sfont.ttf", base_dir);         /* one of the player's own, if they want */
    if (!access(own, R_OK)) { snprintf(font_path, sizeof font_path, "%s", own); return; }
    snprintf(own, sizeof own, "%sfonts/DejaVuSans-Bold.ttf", base_dir);   /* the one that comes with it */
    if (!access(own, R_OK)) {
        snprintf(font_path, sizeof font_path, "%s", own);
        snprintf(own, sizeof own, "%sfonts/DejaVuSans.ttf", base_dir);
        if (!access(own, R_OK)) snprintf(font_path_regular, sizeof font_path_regular, "%s", own);
        return;
    }
    for (size_t i = 0; i < sizeof fonts / sizeof fonts[0]; i++)
        if (!access(fonts[i], R_OK)) {
            snprintf(font_path, sizeof font_path, "%s", fonts[i]);
            char r[1024];                         /* DejaVuSans-Bold.ttf -> DejaVuSans.ttf, -Regular */
            snprintf(r, sizeof r, "%s", fonts[i]);
            char *b = strstr(r, "-Bold");
            if (b) {
                memmove(b, b + 5, strlen(b + 5) + 1);
                if (!access(r, R_OK)) { snprintf(font_path_regular, sizeof font_path_regular, "%s", r); return; }
                snprintf(r, sizeof r, "%s", fonts[i]);
                b = strstr(r, "-Bold");
                char tail[64];
                snprintf(tail, sizeof tail, "%s", b + 5);
                snprintf(b, sizeof r - (size_t)(b - r), "-Regular%s", tail);
                if (!access(r, R_OK)) snprintf(font_path_regular, sizeof font_path_regular, "%s", r);
            }
            return;
        }
    FILE *fc = popen("fc-match -f '%{file}' 'sans:bold' 2>/dev/null", "r");    /* fontconfig knows the rest */
    if (fc) {
        char f[1024] = {0};
        if (fgets(f, sizeof f, fc) && f[0] == '/' && !access(f, R_OK)) snprintf(font_path, sizeof font_path, "%s", f);
        pclose(fc);
        if (font_path[0]) {
            if ((fc = popen("fc-match -f '%{file}' 'sans' 2>/dev/null", "r"))) {
                char r[1024] = {0};
                if (fgets(r, sizeof r, fc) && r[0] == '/' && !access(r, R_OK))
                    snprintf(font_path_regular, sizeof font_path_regular, "%s", r);
                pclose(fc);
            }
            return;
        }
    }
    rt_log("text: no font found (messages show in resurv.log only)");
}

int main(int argc, char **argv) {
    {
        char *b = SDL_GetBasePath();
        snprintf(base_dir, sizeof base_dir, "%s", b ? b : "./");
        SDL_free(b);
    }
    if (argc > 1 && !strcmp(argv[1], "--prepare")) {        /* RecompLauncher's setup step: no window (prepare.c) */
        int prepare_main(const char *base, int argc, char **argv,
                         int (*unpack)(const char *base, const char *archive, char *why, size_t wn));
        return prepare_main(base_dir, argc, argv, prepare_unpack_hd);
    }
    char logpath[1200];
    snprintf(logpath, sizeof logpath, "%sresurv.log", base_dir);
    log_open(logpath);
    snprintf(ini_path, sizeof ini_path, "%sresurv.ini", base_dir);
    int fresh = access(ini_path, F_OK) != 0;
    config_load(ini_path);
    if (argc >= 4 && !strcmp(argv[1], "--build-mod")) {   /* a language mod from a disc, without the window */
        static const struct { const char *name, *folder; LanguageBuilder build; } langs[] = {
            {"spanish", "espanol", pal_spanish_build}, {"french", "francais", pal_french_build},
            {"portuguese", "portugues", pal_portuguese_build}};
        for (size_t i = 0; i < sizeof langs / sizeof langs[0]; i++) {
            if (strcasecmp(argv[2], langs[i].name)) continue;
            char out[1200], why[256];
            snprintf(out, sizeof out, "%smods", base_dir);
            mkdir(out, 0755);
            snprintf(out, sizeof out, "%smods/%s", base_dir, langs[i].folder);
            if (langs[i].build(argv[3], out, why, sizeof why)) { printf("Made mods/%s: it applies on the next start.\n", langs[i].folder); return 0; }
            fprintf(stderr, "Couldn't make the mod: %s\n", why);
            return 1;
        }
        fprintf(stderr, "usage: %s --build-mod spanish|french|portuguese /path/to/disc.cue\n", argv[0]);
        return 1;
    }
    if (fresh) save_settings();                 /* (4x as on Windows: the processor's auto resolution lowers it if need be) */
    config_log(1);
    load_bindings();
    rt_set_look_limit(g_cfg.look_limit);
    g_cheat_god = g_cfg.god_mode;
    { extern int g_exploding_heads, g_arms_off; g_exploding_heads = g_cfg.exploding_heads; g_arms_off = g_cfg.arms_off; }
    g_cheat_infinite_ammo = g_cfg.infinite_ammo;
    g_cheat_no_reload = g_cfg.no_reload;
    {   /* the modifiers and the debug menu (decomp/cheats.c) */
        extern int g_mod_enemy_health, g_mod_enemy_damage, g_mod_ammo, g_mod_player_speed;
        g_mod_enemy_health = g_cfg.enemy_health;
        g_mod_enemy_damage = g_cfg.enemy_damage;
        g_mod_ammo = g_cfg.ammo_found;
        g_mod_player_speed = g_cfg.player_speed;
    }
    g_opt_fov = g_cfg.field_of_view;
    {
        extern int g_opt_movie_upscale, g_smooth_camera, g_brightness, g_persp, g_smooth_tex, g_true_color;
        g_opt_movie_upscale = g_cfg.movie_upscaling;
        g_depth_buffer = g_cfg.depth_buffer;
        g_gap_fill = g_cfg.gap_fill;
        g_smooth_camera = g_cfg.smooth_camera;
        { extern int g_smooth_motion; g_smooth_motion = g_cfg.smooth_motion; }
        g_brightness = g_cfg.brightness;
        g_persp = g_cfg.perspective;
        g_smooth_tex = g_cfg.smooth_textures;
        g_true_color = g_cfg.true_color;
        g_hd_textures = g_cfg.hd_textures;
        g_hd_budget = (size_t)g_cfg.hd_texture_memory << 20;
    }
    {
        extern int g_audio_master, g_audio_music, g_audio_sfx, g_audio_limiter, g_audio_same_sample;
        g_audio_same_sample = g_cfg.same_sound_limit;
        g_audio_master = g_cfg.volume;
        g_audio_music = g_cfg.music_volume;
        g_audio_sfx = g_cfg.sfx_volume;
        g_audio_limiter = g_cfg.limiter;
    { extern int g_audio_mono; g_audio_mono = g_cfg.audio_mono; }
    }
    pick_latest_slot();
    {
        extern int g_opt_scale, g_opt_threads, g_gpu;
        g_opt_scale = g_cfg.resolution_scale;
        g_gpu = g_cfg.graphics_card;              /* OpenGL 4.3 (render_gl.c); none: the processor, up to 4x */
        g_opt_threads = SDL_GetCPUCount();
    }
    g_opt_widescreen = g_cfg.widescreen;
    g_subpixel = g_cfg.subpixel;
    frame_buf = calloc((size_t)2560 * 1920, sizeof *frame_buf);
    coro_init();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        rt_log("SDL: %s", SDL_GetError());
        fprintf(stderr, "RESPeCt: couldn't start SDL: %s\n", SDL_GetError());
        return 1;
    }
    if (TTF_Init() == 0) {
        find_font();
        if (font_path[0]) rt_log("text: %s%s%s", font_path, font_path_regular[0] ? " and " : "", font_path_regular);
    } else rt_log("text: SDL_ttf didn't start (%s)", TTF_GetError());
    win = SDL_CreateWindow("RESPeCt - Resident Evil Survivor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 960,
                           SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) { fprintf(stderr, "RESPeCt: no window: %s\n", SDL_GetError()); return 1; }
    /* vsync: each picture shown at the screen's refresh (no tearing). The
     * pacing stays the game's own; the time spent waiting for the refresh
     * doesn't count as the frame's work (auto resolution). */
    SDL_SetHint(SDL_HINT_RENDER_VSYNC, g_cfg.vsync ? "1" : "0");
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "RESPeCt: no renderer: %s\n", SDL_GetError()); return 1; }
    {
        SDL_RendererInfo ri;
        if (!SDL_GetRendererInfo(ren, &ri)) rt_log("display: SDL %s renderer, video %s", ri.name, SDL_GetCurrentVideoDriver());
    }
    if (g_cfg.fullscreen) toggle_fullscreen();

    char disc[1200];
    const char *arg = argc > 1 ? argv[1] : NULL;
    if (!find_disc(arg, disc, sizeof disc)) {
        char msg[1600];
        snprintf(msg, sizeof msg,
                 "This needs your copy of Resident Evil Survivor (USA or European).\n\n"
                 "Put your disc image (a .bin/.cue pair or a .chd) in this folder:\n%s\n\n"
                 "or start the program with its path: ./RESPeCt /path/to/disc.cue%s",
                 base_dir, arg ? "\n\n(The one given can't be used: resurv.log says why.)" : "");
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "RESPeCt", msg, win);
        return 1;
    }
    card_set_dir(base_dir);
    {
        extern char g_mods_dir[1024], g_movie_dump[1024], g_extract_dir[1024];
        snprintf(g_mods_dir, sizeof g_mods_dir, "%smods", base_dir);
        mkdir(g_mods_dir, 0755);
        snprintf(g_movie_dump, sizeof g_movie_dump, "%smovie_dump", base_dir);
        struct stat st;
        if (stat(g_movie_dump, &st) || !S_ISDIR(st.st_mode)) g_movie_dump[0] = 0;
        snprintf(g_extract_dir, sizeof g_extract_dir, "%sextract", base_dir);
        DIR *d = opendir(g_extract_dir);              /* only into an empty one */
        int empty = d != NULL;
        struct dirent *de;
        while (d && (de = readdir(d)))
            if (strcmp(de->d_name, ".") && strcmp(de->d_name, "..")) empty = 0;
        if (d) closedir(d);
        if (!empty) g_extract_dir[0] = 0;
    }
    open_texture_pack();
    audio_init();
    {
        void ra_set_http(int (*fn)(const char *, const char *, const char *, const char *, char **, size_t *), const char *platform);
        void ra_set_toast(void (*fn)(const char *msg));
        curl_global_init(CURL_GLOBAL_DEFAULT);
        ra_set_http(curl_http, "Linux");
        ra_set_toast(show_toast);
    }
    log_watch(NULL);
    if (!rt_boot(disc)) {
        char msg[1400];
        snprintf(msg, sizeof msg, "Couldn't start the game from\n%s", disc);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "RESPeCt", msg, win);
        return 1;
    }
    return 0;
}

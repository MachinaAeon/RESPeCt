/* resurv.ini: player settings. Read at start; a commented default file is
 * written if there isn't one. Simple "key = value" lines in [sections];
 * ';' or '#' start a comment. */
#include "config.h"
#include "logbook.h"

void rt_log(const char *fmt, ...);
#include "lang.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Config g_cfg;

static const char *default_ini =
    "; Resident Evil Survivor PC port settings.\n"
    "; Delete this file to get the defaults back.\n"
    "\n"
    "[mouse]\n"
    "; Turn speed and look up/down speed (1.0 = the default).\n"
    "sensitivity_x = 1.0\n"
    "sensitivity_y = 1.0\n"
    "; 1 = moving the mouse forward looks down.\n"
    "invert_y = 0\n"
    "; How far you can look up or down, in degrees (10-85).\n"
    "look_limit = 67\n"
    "; In menus, the inventory and the title screen the mouse moves the cursor:\n"
    "; left click = OK, right click = cancel. 0 turns this off.\n"
    "menu_mouse = 1\n"
    "; Mouse movement needed per cursor step in menus.\n"
    "menu_mouse_step = 240\n"
    "; 1 = light gun: the mouse is a GunCon, as on the European release. Aim\n"
    "; and left click to shoot; right click (or forward) walks, as pulling the\n"
    "; trigger off screen does; left/right are A and B (turn, menus); Start\n"
    "; is A+B (the status screen).\n"
    "light_gun = 0\n"
    "; 1 = the light gun's sight: a cross for the cursor. 0 hides it, as on\n"
    "; the console (or with a light gun that sets the cursor itself).\n"
    "light_gun_sight = 1\n"
    "; 1 = with the light gun, the movement keys (or d-pad) walk, sprint and\n"
    "; turn while you aim and shoot, which the original can't do. 0: as on\n"
    "; the console, you walk by pulling the trigger off screen.\n"
    "light_gun_move = 0\n"
    "; 1 = with the light gun, the right mouse button walks forward (hold to\n"
    "; run, twice quickly to step back). 0: it does what [keys] binds it to.\n"
    "light_gun_right_walk = 1\n"
    "\n"
    "[keys]\n"
    "; Each action takes one or more keys separated by commas.\n"
    "; Letters and digits, Space, Enter, Tab, Backspace, LShift, RShift, LCtrl,\n"
    "; RCtrl, LAlt, RAlt, Up, Down, Left, Right, F1-F12, Insert, Delete, Home,\n"
    "; End, PageUp, PageDown, Numpad0-Numpad9, Mouse2 (right), Mouse3 (middle),\n"
    "; Mouse4, Mouse5. The left mouse button always fires; 1-9 and the mouse\n"
    "; wheel pick weapons (a number key bound here does that action instead).\n"
    "forward = W, Up\n"
    "back = S, Down\n"
    "left = A, Left\n"
    "right = D, Right\n"
    "sprint = LShift\n"
    "; Reloads the gun you're holding (when it isn't full and you have ammo).\n"
    "reload = R\n"
    "quick_search = Mouse2\n"
    "; Held with the light gun's Move while aiming: left and right strafe.\n"
    "strafe = LAlt\n"
    "cross = Space\n"
    "triangle = E\n"
    "square = Q\n"
    "circle = F\n"
    "; Start: the status screen (items, files, map); Select: the options.\n"
    "start = Enter, Tab\n"
    "select = Backspace\n"
    "r1 = V\n"
    "l2 = Z\n"
    "r2 = C\n"
    "\n"
    "[video]\n"
    "; Start in fullscreen (F11 or Alt+Enter switches at any time).\n"
    "fullscreen = 1\n"
    "; Internal rendering resolution: 1 = original (320x240), 2-4 = sharper;\n"
    "; 5-8 with graphics_card = 1.\n"
    "resolution_scale = 4\n"
    "; Draw the sharper picture with the graphics card (Direct3D 11) instead of\n"
    "; the processor: much faster, and resolutions up to 8x (2560x1920). Without\n"
    "; a usable card the processor draws.\n"
    "graphics_card = 1\n"
    "; Widescreen 16:9: wider view of the 3D scene (the HUD keeps its shape).\n"
    "; Experimental: some full-screen menus are stretched.\n"
    "widescreen = 0\n"
    "; Field of view in degrees across a 4:3 screen (widescreen adds to it).\n"
    "; 0 = the game's own, about 61. Wider shows more but makes things smaller.\n"
    "field_of_view = 0\n"
    "; Brightness in % (50-200; 100 = as on the PlayStation). Higher lifts dark areas.\n"
    "brightness = 100\n"
    "; 1 = show the frame rate in the corner of the picture (the game's\n"
    "; own is 60 at full speed; Smooth camera's extra pictures come on top).\n"
    "show_fps = 0\n"
    "; 1 = under it, a graph of the last two seconds' frame times (the line: full speed).\n"
    "frame_graph = 0\n"
    "; Perspective-correct textures: no bending or swimming across big polygons. At\n"
    "; 2x and higher, close floors and walls also stay whole as you approach instead\n"
    "; of being split into smaller pieces (which made them jump).\n"
    "perspective = 1\n"
    "; Smooth the game's own textures on 3D surfaces at 2x and higher (as the PC\n"
    "; version draws them) instead of the PlayStation's square texels.\n"
    "smooth_textures = 1\n"
    "; Shade and blend the picture in 24-bit colour at 2x and higher (as the PC\n"
    "; version does) instead of the PlayStation's 15 bits: no banding in the dark.\n"
    "true_color = 1\n"
    "; Lower the resolution by itself when this PC can't keep the game at full speed.\n"
    "auto_resolution = 1\n"
    "; Smoother, steadier 3D geometry (less PlayStation wobble).\n"
    "subpixel = 1\n"
    "; Smooth the picture when scaling it to the window (0 = sharp pixels).\n"
    "smooth_scaling = 1\n"
    "; Linux: show each picture at the screen's refresh, so it doesn't tear (1), or\n"
    "; as soon as it's made (0)\n"
    "vsync = 1\n"
    "; Upscale movies to the internal resolution (smoothed, compression blocks softened).\n"
    "movie_upscaling = 1\n"
    "; Draw 3D models front to back properly at higher resolutions (the PS1 has no\n"
    "; depth buffer: models show their insides through their faces up close).\n"
    "depth_buffer = 1\n"
    "; Close the hair-thin gaps between models' parts and where walls meet, which\n"
    "; open and shut as things move at higher resolutions (outlines stay as they are).\n"
    "gap_fill = 1\n"
    "; Smooth camera: with the graphics card, turning and walking are drawn at\n"
    "; your screen's refresh rate (the game itself runs at 30 frames a second).\n"
    "smooth_camera = 1\n"
    "; Smooth movement: the same for enemies, people, doors, smoke and blood.\n"
    "smooth_motion = 0\n"
    "; HD texture pack (Beetle PSX HW format: <hash>-<hash>.png images): use it if\n"
    "; there is one. Put the pack's folder, or the .rar/.zip/.7z it came in, next to\n"
    "; the exe (an archive is unpacked into a \"textures\" folder the first time).\n"
    "hd_textures = 1\n"
    "; Where the pack is, if it's somewhere else: a folder (such as RetroArch's copy)\n"
    "; or an archive. Empty = look next to the exe.\n"
    "texture_pack =\n"
    "; BioRand: characters from your own BioRand packs in the enemies' places. The\n"
    "; folder the packs are in (zips too; looked through whole), or empty: a\n"
    "; \"biorand\" folder next to the exe, or else BioRand's own data packs.\n"
    "biorand_on = 0\n"
    "biorand =\n"
    "; Another seed: other characters. The same packs and seed: the same ones.\n"
    "biorand_seed = 1\n"
    "; Who may turn up, and 1 = anyone built like a person in any such enemy's place\n"
    "; (zombies as soldiers, Leon as a Hunter...).\n"
    "biorand_people = 1\n"
    "biorand_zombies = 1\n"
    "biorand_monsters = 1\n"
    "biorand_any = 0\n"
    "; 1 = they stand, walk, attack and die as in their own games; 0 = as the enemy.\n"
    "biorand_moves = 1\n"
    "; Random encounters: 1 = every room has other enemies, as many and where the\n"
    "; seed says, each with its own ways. random_level: 0 fair, 1 hard, 2 chaos.\n"
    "; random_when: 0 = rolled once a new game, 1 = every time you enter a room.\n"
    "; random_seed: 0 = another one each new game; a number: always that game.\n"
    "random_on = 0\n"
    "random_level = 0\n"
    "random_when = 0\n"
    "random_seed = 0\n"
    "; Shuffled items: 1 = in a new game every pickup may be another: weapons,\n"
    "; ammunition, herbs, files and the keys too. It can always be finished.\n"
    "random_items = 0\n"
    "; Memory kept for HD textures, in MB.\n"
    "hd_texture_memory = 1536\n"
    "\n"
    "[achievements]\n"
    "; RetroAchievements (retroachievements.org): the achievement set made for the\n"
    "; original game, earned in casual mode. Put your username and password here\n"
    "; once: after it logs in, the password is replaced by a login token.\n"
    "achievements = 0\n"
    "ra_user =\n"
    "ra_password =\n"
    "ra_token =\n"
    "; Recomp Launcher's achievements earned here (their numbers), for the list.\n"
    "recomp_launcher_unlocked =\n"
    "\n"
    "[audio]\n"
    "; Volumes, 0-100 (%): everything, music and speech from the disc, sound effects.\n"
    "volume = 100\n"
    "music_volume = 100\n"
    "sfx_volume = 100\n"
    "; Turn loud moments down smoothly instead of letting them distort.\n"
    "limiter = 1\n"
    "; At most this many copies of one sound effect at a time (0 = no limit).\n"
    "same_sound_limit = 3\n"
    "\n"
    "[controller]\n"
    "; Xbox-style controllers (and others through Steam Input). Left stick or\n"
    "; d-pad: move and strafe (menus: move the cursor); right stick: look.\n"
    "controller = 1\n"
    "; Turning and looking speed at full tilt, in degrees per second.\n"
    "look_speed = 400\n"
    "look_speed_y = 280\n"
    "; 1 = pushing the right stick up looks down.\n"
    "pad_invert_y = 0\n"
    "; How much of the sticks' travel is ignored around the centre, in %.\n"
    "deadzone = 20\n"
    "; Vibration strength, %: the game's DualShock vibrations (firing, attacks,\n"
    "; events) on the controller. 0 turns it off.\n"
    "vibration = 100\n"
    "; L3 + R3 opens the settings (LB/RB: pages, d-pad: choose and change,\n"
    "; A: change, B: close).\n"
    "; What each button does: cross (OK, run), square (cancel), circle, triangle,\n"
    "; start, select, r1, l2, r2, quick_search, sprint, reload, fire,\n"
    "; next_weapon, prev_weapon, fast_forward (hold it: cutscenes and doors\n"
    "; go by quickly), or none. sprint is a toggle: it stays on until you\n"
    "; stop moving.\n"
    "button_a = cross\n"
    "button_b = square\n"
    "button_x = reload\n"
    "button_y = fast_forward\n"
    "button_lb = prev_weapon\n"
    "button_rb = next_weapon\n"
    "button_lt = quick_search\n"
    "button_rt = fire\n"
    "button_back = select\n"
    "button_start = start\n"
    "button_l3 = sprint\n"
    "button_r3 = circle\n"
    "\n"
    "[game]\n"
    "; Fast-forward the logos, warnings and disc check at startup.\n"
    "skip_intro = 0\n"
    "; Show \"Hold Space to fast-forward\" during cutscenes.\n"
    "fast_forward_hint = 0\n"
    "; 1 = door transitions (room changes) go by on their own, at full speed.\n"
    "skip_doors = 0\n"
    "; 1 = cutscenes are skipped: the ones the game lets you skip are cut at\n"
    "; once, as pressing Start does; the rest run at full speed.\n"
    "skip_cutscenes = 0\n"
    "; 1 = sprint while stepping back (or both at once) turns you around, as\n"
    "; in Resident Evil 3.\n"
    "quick_turn = 1\n"
    "; 1 = the quick turn works with the light gun too (Move while aiming).\n"
    "quick_turn_gun = 0\n"
    "; 1 = a zombie's head bursts when a shot at it kills; 0 = as the game was sold.\n"
    "exploding_heads = 0\n"
    "; 1 = shots can take a zombie's arm off, as the code Capcom left unused has it; 0 = as sold.\n"
    "arms_off = 0\n"
    "; 1 = RESPeCt's menu on the title screen; 0 = the game's own (its wheel).\n"
    "respect_menu = 1\n"
    "; 1 = RESPeCt's own picture behind the title menu (16:9); 0 = the game's.\n"
    "respect_title = 1\n"
    "; 1 = that picture moves (rain, fire, smoke); 0 = a still one.\n"
    "title_video = 1\n"
    "; 1 = RESPeCt's own inventory screen (items); 0 = the game's.\n"
    "respect_inventory = 1\n"
    "; 1 = RESPeCt's own HUD (condition, weapon, rounds); 0 = the game's.\n"
    "respect_hud = 1\n"
    "; 1 = RESPeCt's own aiming reticle; 0 = the game's.\n"
    "respect_reticle = 1\n"
    "; RESPeCt's own menus and messages: auto (the game's own language, else\n"
    "; English), english, spanish, french or portuguese.\n"
    "language = auto\n"
    "\n"
    "[mods]\n"
    "; Experimental: model/animation room arena in the extra RAM. Restart required.\n"
    "dynamic_mod_buffers = 0\n"
    "; Run the plugins mods bring (their plugins folder: native code, like the\n"
    "; PC version's DLL mods). Only switch this on for mods you trust.\n"
    "mod_plugins = 0\n"
    "\n"
    "[cheats]\n"
    "; Health stays full.\n"
    "god_mode = 0\n"
    "; The magazine never runs down; no ammo is used.\n"
    "infinite_ammo = 0\n"
    "; The magazine is refilled from your spare ammo as you fire, so you\n"
    "; never have to reload (ammo is still used up).\n"
    "no_reload = 0\n"
    "\n"
    "[modifiers]\n"
    "; Percent; 100 is the game as Capcom made it. With any of them changed,\n"
    "; achievements are earned in casual mode.\n"
    "; How much damage enemies take before they go down.\n"
    "enemy_health = 100\n"
    "; How hard enemies hit you.\n"
    "enemy_damage = 100\n"
    "; How many rounds a box of ammunition holds when you pick it up.\n"
    "ammo_found = 100\n"
    "; How fast you walk and run.\n"
    "player_speed = 100\n"
    "\n"
    "[file]\n"
    "; Which RESPeCt wrote this file (settings from older ones are updated).\n"
    "settings_version = 6\n";

static const char *action_names[ACT_COUNT] = {
    "forward", "back", "left", "right", "sprint", "quick_search", "cross", "triangle",
    "square", "circle", "start", "select", "r1", "l2", "r2", "reload", "strafe"};

static void set_defaults(void) {
    memset(&g_cfg, 0, sizeof g_cfg);
    g_cfg.sens_x = g_cfg.sens_y = 1.0f;
    g_cfg.brightness = 100;
    g_cfg.show_fps = 0;
    g_cfg.enemy_health = g_cfg.enemy_damage = g_cfg.ammo_found = g_cfg.player_speed = 100;
    g_cfg.frame_graph = 0;
    g_cfg.perspective = 1;
    g_cfg.smooth_textures = 1;
    g_cfg.true_color = 1;
    g_cfg.auto_resolution = 1;
    g_cfg.look_limit = 67;
    g_cfg.menu_mouse = 1;
    g_cfg.menu_mouse_step = 240;
    g_cfg.light_gun_sight = 1;
    g_cfg.resolution_scale = 4;
    g_cfg.graphics_card = 1;
    g_cfg.subpixel = 1;
    g_cfg.fullscreen = 1;
    g_cfg.smooth_scaling = 1;
    g_cfg.vsync = 1;
    g_cfg.movie_upscaling = 1;
    g_cfg.depth_buffer = 1;
    g_cfg.gap_fill = 1;
    g_cfg.smooth_camera = 1;
    g_cfg.smooth_motion = 0;
    g_cfg.hd_textures = 1;
    g_cfg.hd_texture_memory = 1536;
    g_cfg.skip_intro = 0;
    g_cfg.fast_forward_hint = 0;
    g_cfg.skip_doors = 0;
    g_cfg.skip_cutscenes = 0;
    g_cfg.quick_turn = 1;
    g_cfg.respect_title = 1;
    g_cfg.title_video = 1;
    g_cfg.respect_inventory = 1;
    g_cfg.respect_hud = 1;
    g_cfg.respect_reticle = 1;
    g_cfg.language = LANG_AUTO;
    g_cfg.respect_menu = 1;
    g_cfg.volume = 100;
    g_cfg.music_volume = 100;
    g_cfg.sfx_volume = 100;
    g_cfg.limiter = 1;
    g_cfg.same_sound_limit = 3;
    g_cfg.pad_enabled = 1;
    g_cfg.pad_look_speed = 400;
    g_cfg.pad_look_speed_y = 280;
    g_cfg.pad_deadzone = 20;
    g_cfg.pad_vibration = 100;
    g_cfg.light_gun_right_walk = 1;
    static const char *def[PADB_COUNT] = {"cross", "square", "reload", "fast_forward", "prev_weapon", "next_weapon",
                                          "quick_search", "fire", "select", "start", "sprint", "circle"};
    for (int i = 0; i < PADB_COUNT; i++) snprintf(g_cfg.pad_bind[i], sizeof g_cfg.pad_bind[i], "%s", def[i]);
}

const char *g_pad_button_names[PADB_COUNT] = {"button_a", "button_b", "button_x", "button_y", "button_lb", "button_rb",
                                              "button_lt", "button_rt", "button_back", "button_start", "button_l3", "button_r3"};
const char *g_pad_button_labels[PADB_COUNT] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back / View", "Start / Menu",
                                               "L3 (left stick)", "R3 (right stick)"};
/* The game's own buttons as its default layout (Type A, kernel_input.c)
 * uses them: Cross and Triangle confirm, Square cancels, Circle is cleared
 * before the game sees it, R1 targets, Start and Select open the status
 * screen and the map. L2 and R2: no use found. */
const char *g_pad_actions[PAD_ACTION_COUNT] = {"none", "fire", "cross", "square", "triangle", "circle", "start", "select",
                                               "r1", "l2", "r2", "quick_search", "sprint", "reload", "next_weapon",
                                               "prev_weapon", "fast_forward", "strafe"};
const char *g_pad_action_labels[PAD_ACTION_COUNT] = {"Nothing", "Fire", "OK / examine (Cross)", "Cancel (Square)", "OK (Triangle)",
                                                     "Circle (unused by the game)", "Status screen (Start)", "Map (Select)",
                                                     "Target (R1)", "L2", "R2", "Quick search", "Sprint (on / off)", "Reload",
                                                     "Next weapon", "Previous weapon", "Fast-forward (hold)",
                                                     "Strafe (hold, light gun)"};

/* Split off the next piece of *s up to sep (portable strtok_r). */
static char *next_tok(char **s, char sep) {
    if (!*s) return NULL;
    char *start = *s, *e = strchr(start, sep);
    if (e) { *e = 0; *s = e + 1; }
    else *s = NULL;
    return start;
}

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static void parse_line(const char *section, char *key, char *val) {
    if (!strcmp(section, "keys")) {
        for (int a = 0; a < ACT_COUNT; a++) {
            if (strcmp(key, action_names[a])) continue;
            g_cfg.nkeys[a] = 0;
            char *rest = val;
            for (char *tok; (tok = next_tok(&rest, ',')) != NULL;) {
                tok = trim(tok);
                if (*tok && g_cfg.nkeys[a] < MAX_KEYS_PER_ACTION)
                    snprintf(g_cfg.keys[a][g_cfg.nkeys[a]++], sizeof g_cfg.keys[0][0], "%s", tok);
            }
            return;
        }
        return;
    }
    {   /* the RetroAchievements account's words */
        char *dst = !strcmp(key, "ra_user") ? g_cfg.ra_user : !strcmp(key, "ra_token") ? g_cfg.ra_token
                  : !strcmp(key, "ra_password") ? g_cfg.ra_password : NULL;
        size_t dn = !strcmp(key, "ra_password") ? sizeof g_cfg.ra_password : sizeof g_cfg.ra_user;
        if (dst) { snprintf(dst, dn, "%s", trim(val)); return; }
        if (!strcmp(key, "recomp_launcher_unlocked")) { snprintf(g_cfg.rl_unlocked, sizeof g_cfg.rl_unlocked, "%s", trim(val)); return; }
    }
    if (!strcmp(key, "biorand")) {
        char *v = trim(val);
        size_t n = strlen(v);
        if (n >= 2 && v[0] == '"' && v[n - 1] == '"') { v[n - 1] = 0; v++; }
        snprintf(g_cfg.biorand, sizeof g_cfg.biorand, "%s", v);
        return;
    }
    {
        static const struct { const char *k; int *v; } bk[] = {{"biorand_on", &g_cfg.biorand_on}, {"biorand_seed", &g_cfg.biorand_seed}, {"biorand_people", &g_cfg.biorand_people},
            {"biorand_zombies", &g_cfg.biorand_zombies}, {"biorand_monsters", &g_cfg.biorand_monsters}, {"biorand_any", &g_cfg.biorand_any}, {"biorand_moves", &g_cfg.biorand_moves},
            {"random_on", &g_cfg.random_on}, {"random_items", &g_cfg.random_items}, {"random_level", &g_cfg.random_level}, {"random_when", &g_cfg.random_when}, {"random_seed", &g_cfg.random_seed}};
        for (size_t b = 0; b < sizeof bk / sizeof *bk; b++) if (!strcmp(key, bk[b].k)) { *bk[b].v = atoi(val); return; }
    }
    if (!strcmp(key, "texture_pack")) {
        char *v = trim(val);
        size_t n = strlen(v);
        if (n >= 2 && v[0] == '"' && v[n - 1] == '"') { v[n - 1] = 0; v++; }
        snprintf(g_cfg.texture_pack, sizeof g_cfg.texture_pack, "%s", v);
        return;
    }
    double d = atof(val);
    int i = atoi(val);
    for (int b = 0; b < PADB_COUNT; b++)
        if (!strcmp(key, g_pad_button_names[b])) { snprintf(g_cfg.pad_bind[b], sizeof g_cfg.pad_bind[b], "%s", trim(val)); return; }
    if (!strcmp(key, "controller")) g_cfg.pad_enabled = i;
    else if (!strcmp(key, "look_speed")) g_cfg.pad_look_speed = i == 200 ? 400 : i;      /* 200/140: the first test build's */
    else if (!strcmp(key, "look_speed_y")) g_cfg.pad_look_speed_y = i == 140 ? 280 : i;
    else if (!strcmp(key, "pad_invert_y")) g_cfg.pad_invert_y = i;
    else if (!strcmp(key, "deadzone")) g_cfg.pad_deadzone = i < 0 ? 0 : i > 90 ? 90 : i;
    else if (!strcmp(key, "vibration")) g_cfg.pad_vibration = i < 0 ? 0 : i > 100 ? 100 : i;
    else if (!strcmp(key, "sensitivity_x")) g_cfg.sens_x = (float)d;
    else if (!strcmp(key, "sensitivity_y")) g_cfg.sens_y = (float)d;
    else if (!strcmp(key, "invert_y")) g_cfg.invert_y = i;
    else if (!strcmp(key, "look_limit")) g_cfg.look_limit = i;
    else if (!strcmp(key, "menu_mouse")) g_cfg.menu_mouse = i;
    else if (!strcmp(key, "menu_mouse_step")) g_cfg.menu_mouse_step = i;
    else if (!strcmp(key, "light_gun")) g_cfg.light_gun = i;
    else if (!strcmp(key, "light_gun_sight")) g_cfg.light_gun_sight = i;
    else if (!strcmp(key, "light_gun_move")) g_cfg.light_gun_move = i;
    else if (!strcmp(key, "light_gun_right_walk")) g_cfg.light_gun_right_walk = i;
    else if (!strcmp(key, "fullscreen")) g_cfg.fullscreen = i;
    else if (!strcmp(key, "resolution_scale")) g_cfg.resolution_scale = i;
    else if (!strcmp(key, "graphics_card")) g_cfg.graphics_card = i;
    else if (!strcmp(key, "widescreen")) g_cfg.widescreen = i;
    else if (!strcmp(key, "subpixel")) g_cfg.subpixel = i;
    else if (!strcmp(key, "smooth_scaling")) g_cfg.smooth_scaling = i;
    else if (!strcmp(key, "vsync")) g_cfg.vsync = i != 0;
    else if (!strcmp(key, "movie_upscaling")) g_cfg.movie_upscaling = i;
    else if (!strcmp(key, "depth_buffer")) g_cfg.depth_buffer = i;
    else if (!strcmp(key, "gap_fill")) g_cfg.gap_fill = i;
    else if (!strcmp(key, "smooth_camera")) g_cfg.smooth_camera = i;
    else if (!strcmp(key, "smooth_motion")) g_cfg.smooth_motion = i;
    else if (!strcmp(key, "hd_textures")) g_cfg.hd_textures = i;
    else if (!strcmp(key, "hd_texture_memory")) g_cfg.hd_texture_memory = i < 256 ? 256 : i;
    else if (!strcmp(key, "dynamic_mod_buffers")) g_cfg.dynamic_mod_buffers = i == 1;
    else if (!strcmp(key, "mod_plugins")) g_cfg.mod_plugins = i == 1;
    else if (!strcmp(key, "achievements")) g_cfg.achievements = i == 1;
    else if (!strcmp(key, "skip_intro")) g_cfg.skip_intro = i;
    else if (!strcmp(key, "fast_forward_hint")) g_cfg.fast_forward_hint = i;
    else if (!strcmp(key, "skip_doors")) g_cfg.skip_doors = i;
    else if (!strcmp(key, "skip_cutscenes")) g_cfg.skip_cutscenes = i;
    else if (!strcmp(key, "quick_turn")) g_cfg.quick_turn = i;
    else if (!strcmp(key, "quick_turn_gun")) g_cfg.quick_turn_gun = i;
    else if (!strcmp(key, "exploding_heads")) g_cfg.exploding_heads = i != 0;
    else if (!strcmp(key, "arms_off")) g_cfg.arms_off = i != 0;
    else if (!strcmp(key, "respect_menu")) g_cfg.respect_menu = i;
    else if (!strcmp(key, "respect_title")) g_cfg.respect_title = i;
    else if (!strcmp(key, "title_video")) g_cfg.title_video = i;
    else if (!strcmp(key, "respect_inventory")) g_cfg.respect_inventory = i;
    else if (!strcmp(key, "respect_hud")) g_cfg.respect_hud = i;
    else if (!strcmp(key, "respect_reticle")) g_cfg.respect_reticle = i != 0;
    else if (!strcmp(key, "language")) g_cfg.language = lang_from_key(trim(val));
    else if (!strcmp(key, "mono")) g_cfg.audio_mono = i;
    else if (!strcmp(key, "god_mode")) g_cfg.god_mode = i;
    else if (!strcmp(key, "infinite_ammo")) g_cfg.infinite_ammo = i;
    else if (!strcmp(key, "no_reload")) g_cfg.no_reload = i;
    else if (!strcmp(key, "enemy_health")) g_cfg.enemy_health = i < 25 ? 25 : i > 400 ? 400 : i;
    else if (!strcmp(key, "enemy_damage")) g_cfg.enemy_damage = i < 25 ? 25 : i > 400 ? 400 : i;
    else if (!strcmp(key, "ammo_found")) g_cfg.ammo_found = i < 25 ? 25 : i > 400 ? 400 : i;
    else if (!strcmp(key, "player_speed")) g_cfg.player_speed = i < 50 ? 50 : i > 200 ? 200 : i;
    else if (!strcmp(key, "field_of_view")) g_cfg.field_of_view = i;
    else if (!strcmp(key, "perspective")) g_cfg.perspective = i;
    else if (!strcmp(key, "smooth_textures")) g_cfg.smooth_textures = i;
    else if (!strcmp(key, "true_color")) g_cfg.true_color = i;
    else if (!strcmp(key, "auto_resolution")) g_cfg.auto_resolution = i;
    else if (!strcmp(key, "brightness")) g_cfg.brightness = i < 50 ? 50 : i > 200 ? 200 : i;
    else if (!strcmp(key, "show_fps")) g_cfg.show_fps = i == 1;
    else if (!strcmp(key, "frame_graph")) g_cfg.frame_graph = i == 1;
    else if (!strcmp(key, "volume")) g_cfg.volume = i;
    else if (!strcmp(key, "music_volume")) g_cfg.music_volume = i;
    else if (!strcmp(key, "sfx_volume")) g_cfg.sfx_volume = i;
    else if (!strcmp(key, "limiter")) g_cfg.limiter = i;
    else if (!strcmp(key, "same_sound_limit")) g_cfg.same_sound_limit = i;
}

static void parse(char *text) {
    char section[32] = "";
    char *rest = text;
    for (char *line; (line = next_tok(&rest, '\n')) != NULL;) {
        char *c = strpbrk(line, ";#");
        if (c) *c = 0;
        line = trim(line);
        if (!*line) continue;
        if (*line == '[') {
            char *e = strchr(line, ']');
            if (e) *e = 0;
            snprintf(section, sizeof section, "%s", trim(line + 1));
            for (char *p = section; *p; p++) *p = (char)tolower((unsigned char)*p);
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = trim(line), *v = trim(eq + 1);
        for (char *p = k; *p; p++) *p = (char)tolower((unsigned char)*p);
        parse_line(section, k, v);
    }
}

static void clamp(void) {
    if (g_cfg.sens_x <= 0) g_cfg.sens_x = 1;
    if (g_cfg.sens_y <= 0) g_cfg.sens_y = 1;
    if (g_cfg.look_limit < 10) g_cfg.look_limit = 10;
    if (g_cfg.look_limit > 85) g_cfg.look_limit = 85;
    if (g_cfg.menu_mouse_step < 5) g_cfg.menu_mouse_step = 5;
    if (g_cfg.resolution_scale < 1) g_cfg.resolution_scale = 1;
    if (g_cfg.resolution_scale > 8) g_cfg.resolution_scale = 8;
    if (g_cfg.field_of_view && g_cfg.field_of_view < 50) g_cfg.field_of_view = 50;
    if (g_cfg.field_of_view > 120) g_cfg.field_of_view = 120;
    if (g_cfg.volume < 0) g_cfg.volume = 0;
    if (g_cfg.volume > 100) g_cfg.volume = 100;
    int *vols[2] = {&g_cfg.music_volume, &g_cfg.sfx_volume};
    for (int k = 0; k < 2; k++) { if (*vols[k] < 0) *vols[k] = 0; if (*vols[k] > 100) *vols[k] = 100; }
}

void config_load(const char *path) {
    set_defaults();
    /* defaults for keys come from the default file itself */
    char *def = strdup(default_ini);
    parse(def);
    free(def);
    FILE *f = fopen(path, "rb");
    if (!f) {
        f = fopen(path, "wb");
        if (f) { fputs(default_ini, f); fclose(f); }
        clamp();
        return;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    size_t got = fread(buf, 1, (size_t)n, f);
    buf[got] = 0;
    fclose(f);
    int had_reload = strstr(buf, "reload") != NULL && strstr(buf, "\nreload") != NULL;
    int had_strafe = strstr(buf, "\nstrafe") != NULL;
    /* Settings from before v0.3.1 have graphics_card = 0 written in only
     * because it was the default then: the card draws now, once. */
    const char *sv = strstr(buf, "\nsettings_version");
    int version = 0;
    if (sv && (sv = strchr(sv, '='))) version = atoi(sv + 1);
    parse(buf);
    /* And before v0.8 one failure to switch it on was saved as off, for good. */
    if (version < 6) g_cfg.graphics_card = 1;
    /* Before v0.3.2 fast-forward was the controller's A (also OK, so held
     * after picking something up it skipped on): it's Y's now, in place of
     * triangle, which the game doesn't use. */
    if (version < 3 && !strcmp(g_cfg.pad_bind[PADB_Y], "triangle"))
        snprintf(g_cfg.pad_bind[PADB_Y], sizeof g_cfg.pad_bind[PADB_Y], "fast_forward");
    /* Before v0.6.1 Tab was Select (the options): it's Start's now (the
     * status screen), and Select moves to Backspace, if both were still
     * as they came. */
    if (version < 4 && g_cfg.nkeys[ACT_SELECT] == 1 && !strcmp(g_cfg.keys[ACT_SELECT][0], "Tab") &&
        g_cfg.nkeys[ACT_START] == 1 && !strcmp(g_cfg.keys[ACT_START][0], "Enter")) {
        g_cfg.nkeys[ACT_START] = 2;
        snprintf(g_cfg.keys[ACT_START][1], sizeof g_cfg.keys[0][0], "Tab");
        snprintf(g_cfg.keys[ACT_SELECT][0], sizeof g_cfg.keys[0][0], "Backspace");
    }
    /* Before v0.6.5.1 Smooth camera was off, and written as 0 only because
     * that was the default: on now, once (0 from here on is the player's). */
    if (version < 5) g_cfg.smooth_camera = 1;
    free(buf);
    if (!had_reload) {
        /* Settings from before the reload key: R moves from quick search to
         * reload (if it was there), reload gets R. */
        int a = ACT_QUICK_SEARCH, k2 = 0;
        for (int k = 0; k < g_cfg.nkeys[a]; k++)
            if (strcmp(g_cfg.keys[a][k], "R") && strcmp(g_cfg.keys[a][k], "r"))
                memcpy(g_cfg.keys[a][k2++], g_cfg.keys[a][k], sizeof g_cfg.keys[a][k]);
        g_cfg.nkeys[a] = k2;
        g_cfg.nkeys[ACT_RELOAD] = 1;
        snprintf(g_cfg.keys[ACT_RELOAD][0], sizeof g_cfg.keys[0][0], "R");
    }
    if (!had_strafe) {                       /* settings from before the strafe key */
        g_cfg.nkeys[ACT_STRAFE] = 1;
        snprintf(g_cfg.keys[ACT_STRAFE][0], sizeof g_cfg.keys[0][0], "LAlt");
    }
    /* R1 used to default to 3, which now picks weapon 3. */
    if (g_cfg.nkeys[ACT_R1] == 1 && !strcmp(g_cfg.keys[ACT_R1][0], "3"))
        snprintf(g_cfg.keys[ACT_R1][0], sizeof g_cfg.keys[0][0], "V");
    clamp();
}

/* PS1 pad bits for each action. */
const uint16_t g_action_bits[ACT_COUNT] = {
    0x0010, 0x0040, 0x0080, 0x0020, 0x4000, 0x0400, 0x4000, 0x1000,
    0x8000, 0x2000, 0x0008, 0x0001, 0x0800, 0x0100, 0x0200, 0, 0};

/* ------------------------------------------------------------ saving */

static int format_value(const char *section, const char *key, char *out, size_t n) {
    if (!strcmp(section, "keys")) {
        for (int a = 0; a < ACT_COUNT; a++) {
            if (strcmp(key, action_names[a])) continue;
            out[0] = 0;
            for (int k = 0; k < g_cfg.nkeys[a]; k++) {
                if (k) strncat(out, ", ", n - strlen(out) - 1);
                strncat(out, g_cfg.keys[a][k], n - strlen(out) - 1);
            }
            return 1;
        }
        return 0;
    }
    for (int b = 0; b < PADB_COUNT; b++)
        if (!strcmp(key, g_pad_button_names[b])) { snprintf(out, n, "%s", g_cfg.pad_bind[b]); return 1; }
    if (!strcmp(key, "texture_pack")) snprintf(out, n, "%s", g_cfg.texture_pack);
    else if (!strcmp(key, "biorand")) snprintf(out, n, "%s", g_cfg.biorand);
    else if (!strcmp(key, "biorand_on")) snprintf(out, n, "%d", g_cfg.biorand_on);
    else if (!strcmp(key, "biorand_seed")) snprintf(out, n, "%d", g_cfg.biorand_seed);
    else if (!strcmp(key, "biorand_people")) snprintf(out, n, "%d", g_cfg.biorand_people);
    else if (!strcmp(key, "biorand_zombies")) snprintf(out, n, "%d", g_cfg.biorand_zombies);
    else if (!strcmp(key, "biorand_monsters")) snprintf(out, n, "%d", g_cfg.biorand_monsters);
    else if (!strcmp(key, "random_on")) snprintf(out, n, "%d", g_cfg.random_on);
    else if (!strcmp(key, "random_items")) snprintf(out, n, "%d", g_cfg.random_items);
    else if (!strcmp(key, "random_level")) snprintf(out, n, "%d", g_cfg.random_level);
    else if (!strcmp(key, "random_when")) snprintf(out, n, "%d", g_cfg.random_when);
    else if (!strcmp(key, "random_seed")) snprintf(out, n, "%d", g_cfg.random_seed);
    else if (!strcmp(key, "biorand_moves")) snprintf(out, n, "%d", g_cfg.biorand_moves);
    else if (!strcmp(key, "biorand_any")) snprintf(out, n, "%d", g_cfg.biorand_any);
    else if (!strcmp(key, "achievements")) snprintf(out, n, "%d", g_cfg.achievements);
    else if (!strcmp(key, "ra_user")) snprintf(out, n, "%s", g_cfg.ra_user);
    else if (!strcmp(key, "ra_token")) snprintf(out, n, "%s", g_cfg.ra_token);
    else if (!strcmp(key, "recomp_launcher_unlocked")) snprintf(out, n, "%s", g_cfg.rl_unlocked);
    else if (!strcmp(key, "ra_password")) snprintf(out, n, "%s", g_cfg.ra_password);
    else if (!strcmp(key, "controller")) snprintf(out, n, "%d", g_cfg.pad_enabled);
    else if (!strcmp(key, "look_speed")) snprintf(out, n, "%d", g_cfg.pad_look_speed);
    else if (!strcmp(key, "look_speed_y")) snprintf(out, n, "%d", g_cfg.pad_look_speed_y);
    else if (!strcmp(key, "pad_invert_y")) snprintf(out, n, "%d", g_cfg.pad_invert_y);
    else if (!strcmp(key, "deadzone")) snprintf(out, n, "%d", g_cfg.pad_deadzone);
    else if (!strcmp(key, "vibration")) snprintf(out, n, "%d", g_cfg.pad_vibration);
    else if (!strcmp(key, "sensitivity_x")) snprintf(out, n, "%.2f", g_cfg.sens_x);
    else if (!strcmp(key, "sensitivity_y")) snprintf(out, n, "%.2f", g_cfg.sens_y);
    else if (!strcmp(key, "invert_y")) snprintf(out, n, "%d", g_cfg.invert_y);
    else if (!strcmp(key, "look_limit")) snprintf(out, n, "%d", g_cfg.look_limit);
    else if (!strcmp(key, "menu_mouse")) snprintf(out, n, "%d", g_cfg.menu_mouse);
    else if (!strcmp(key, "menu_mouse_step")) snprintf(out, n, "%d", g_cfg.menu_mouse_step);
    else if (!strcmp(key, "light_gun")) snprintf(out, n, "%d", g_cfg.light_gun);
    else if (!strcmp(key, "light_gun_sight")) snprintf(out, n, "%d", g_cfg.light_gun_sight);
    else if (!strcmp(key, "light_gun_move")) snprintf(out, n, "%d", g_cfg.light_gun_move);
    else if (!strcmp(key, "light_gun_right_walk")) snprintf(out, n, "%d", g_cfg.light_gun_right_walk);
    else if (!strcmp(key, "fullscreen")) snprintf(out, n, "%d", g_cfg.fullscreen);
    else if (!strcmp(key, "resolution_scale")) snprintf(out, n, "%d", g_cfg.resolution_scale);
    else if (!strcmp(key, "graphics_card")) snprintf(out, n, "%d", g_cfg.graphics_card);
    else if (!strcmp(key, "settings_version")) snprintf(out, n, "6");
    else if (!strcmp(key, "widescreen")) snprintf(out, n, "%d", g_cfg.widescreen);
    else if (!strcmp(key, "subpixel")) snprintf(out, n, "%d", g_cfg.subpixel);
    else if (!strcmp(key, "smooth_scaling")) snprintf(out, n, "%d", g_cfg.smooth_scaling);
    else if (!strcmp(key, "vsync")) snprintf(out, n, "%d", g_cfg.vsync);
    else if (!strcmp(key, "movie_upscaling")) snprintf(out, n, "%d", g_cfg.movie_upscaling);
    else if (!strcmp(key, "depth_buffer")) snprintf(out, n, "%d", g_cfg.depth_buffer);
    else if (!strcmp(key, "gap_fill")) snprintf(out, n, "%d", g_cfg.gap_fill);
    else if (!strcmp(key, "smooth_camera")) snprintf(out, n, "%d", g_cfg.smooth_camera);
    else if (!strcmp(key, "smooth_motion")) snprintf(out, n, "%d", g_cfg.smooth_motion);
    else if (!strcmp(key, "hd_textures")) snprintf(out, n, "%d", g_cfg.hd_textures);
    else if (!strcmp(key, "hd_texture_memory")) snprintf(out, n, "%d", g_cfg.hd_texture_memory);
    else if (!strcmp(key, "skip_intro")) snprintf(out, n, "%d", g_cfg.skip_intro);
    else if (!strcmp(key, "fast_forward_hint")) snprintf(out, n, "%d", g_cfg.fast_forward_hint);
    else if (!strcmp(key, "skip_doors")) snprintf(out, n, "%d", g_cfg.skip_doors);
    else if (!strcmp(key, "skip_cutscenes")) snprintf(out, n, "%d", g_cfg.skip_cutscenes);
    else if (!strcmp(key, "quick_turn")) snprintf(out, n, "%d", g_cfg.quick_turn);
    else if (!strcmp(key, "quick_turn_gun")) snprintf(out, n, "%d", g_cfg.quick_turn_gun);
    else if (!strcmp(key, "exploding_heads")) snprintf(out, n, "%d", g_cfg.exploding_heads);
    else if (!strcmp(key, "arms_off")) snprintf(out, n, "%d", g_cfg.arms_off);
    else if (!strcmp(key, "respect_menu")) snprintf(out, n, "%d", g_cfg.respect_menu);
    else if (!strcmp(key, "respect_title")) snprintf(out, n, "%d", g_cfg.respect_title);
    else if (!strcmp(key, "title_video")) snprintf(out, n, "%d", g_cfg.title_video);
    else if (!strcmp(key, "respect_inventory")) snprintf(out, n, "%d", g_cfg.respect_inventory);
    else if (!strcmp(key, "respect_hud")) snprintf(out, n, "%d", g_cfg.respect_hud);
    else if (!strcmp(key, "respect_reticle")) snprintf(out, n, "%d", g_cfg.respect_reticle);
    else if (!strcmp(key, "language")) snprintf(out, n, "%s", g_lang_keys[g_cfg.language]);
    else if (!strcmp(key, "mono")) snprintf(out, n, "%d", g_cfg.audio_mono);
    else if (!strcmp(key, "dynamic_mod_buffers")) snprintf(out, n, "%d", g_cfg.dynamic_mod_buffers);
    else if (!strcmp(key, "mod_plugins")) snprintf(out, n, "%d", g_cfg.mod_plugins);
    else if (!strcmp(key, "god_mode")) snprintf(out, n, "%d", g_cfg.god_mode);
    else if (!strcmp(key, "infinite_ammo")) snprintf(out, n, "%d", g_cfg.infinite_ammo);
    else if (!strcmp(key, "no_reload")) snprintf(out, n, "%d", g_cfg.no_reload);
    else if (!strcmp(key, "enemy_health")) snprintf(out, n, "%d", g_cfg.enemy_health);
    else if (!strcmp(key, "enemy_damage")) snprintf(out, n, "%d", g_cfg.enemy_damage);
    else if (!strcmp(key, "ammo_found")) snprintf(out, n, "%d", g_cfg.ammo_found);
    else if (!strcmp(key, "player_speed")) snprintf(out, n, "%d", g_cfg.player_speed);
    else if (!strcmp(key, "field_of_view")) snprintf(out, n, "%d", g_cfg.field_of_view);
    else if (!strcmp(key, "brightness")) snprintf(out, n, "%d", g_cfg.brightness);
    else if (!strcmp(key, "show_fps")) snprintf(out, n, "%d", g_cfg.show_fps);
    else if (!strcmp(key, "frame_graph")) snprintf(out, n, "%d", g_cfg.frame_graph);
    else if (!strcmp(key, "perspective")) snprintf(out, n, "%d", g_cfg.perspective);
    else if (!strcmp(key, "smooth_textures")) snprintf(out, n, "%d", g_cfg.smooth_textures);
    else if (!strcmp(key, "true_color")) snprintf(out, n, "%d", g_cfg.true_color);
    else if (!strcmp(key, "auto_resolution")) snprintf(out, n, "%d", g_cfg.auto_resolution);
    else if (!strcmp(key, "volume")) snprintf(out, n, "%d", g_cfg.volume);
    else if (!strcmp(key, "music_volume")) snprintf(out, n, "%d", g_cfg.music_volume);
    else if (!strcmp(key, "sfx_volume")) snprintf(out, n, "%d", g_cfg.sfx_volume);
    else if (!strcmp(key, "limiter")) snprintf(out, n, "%d", g_cfg.limiter);
    else if (!strcmp(key, "same_sound_limit")) snprintf(out, n, "%d", g_cfg.same_sound_limit);
    else return 0;
    return 1;
}

/* For the log: the settings that aren't the default (all), or those changed
 * since the last time. (Not the account's, nor where files are.) */
#define SETTINGS 200
void config_log(int all) {
    static char was[SETTINGS][48];
    static int known;
    char section[32] = "", text[1500] = "";
    const char *p = default_ini;
    size_t l = 0;
    if (!all && !known) return;
    for (int i = 0; *p;) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char line[256], val[128];
        if (len >= sizeof line) len = sizeof line - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p += len + (e ? 1 : 0);
        char *eq = strchr(line, '=');
        if (line[0] == '[') { snprintf(section, sizeof section, "%.*s", (int)strcspn(line + 1, "]"), line + 1); continue; }
        if (line[0] == ';' || !eq) continue;
        *eq = 0;
        char *key = trim(line), *def = trim(eq + 1);
        if (!strncmp(key, "ra_", 3) || !strcmp(key, "recomp_launcher_unlocked") || !strcmp(key, "texture_pack") || !strcmp(key, "biorand") || !strcmp(key, "settings_version")) continue;
        if (!format_value(section, key, val, sizeof val) || i >= SETTINGS) continue;
        val[sizeof was[0] - 1] = 0;
        char *end;
        double d = strtod(def, &end);
        int number = end != def && !*end;
        int same = all ? (number ? atof(val) == d : !strcasecmp(val, def)) : !strcmp(val, was[i]);
        snprintf(was[i++], sizeof was[0], "%s", val);
        if (!same && l < sizeof text) l += (size_t)snprintf(text + l, sizeof text - l, "%s%s = %s", l ? "; " : "", key, *val ? val : "nothing");
    }
    known = 1;
    if (all) rt_log("settings: %s", l ? text : "all as they come");
    else if (l) rt_log("settings: changed to %s", text);
}

/* Write the settings: the default file's layout and comments with the
 * current values. extra is appended as-is (e.g. the disc path section). */
int config_save(const char *path, const char *extra) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    char section[32] = "";
    const char *p = default_ini;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char line[256];
        if (len >= sizeof line) len = sizeof line - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p += len + (e ? 1 : 0);
        char *eq = strchr(line, '=');
        if (line[0] == '[') {
            char *rb = strchr(line, ']');
            size_t sl = rb ? (size_t)(rb - line - 1) : 0;
            if (sl >= sizeof section) sl = sizeof section - 1;
            memcpy(section, line + 1, sl);
            section[sl] = 0;
        } else if (line[0] != ';' && eq) {
            char key[64];
            size_t kl = (size_t)(eq - line);
            while (kl && line[kl - 1] == ' ') kl--;
            if (kl >= sizeof key) kl = sizeof key - 1;
            memcpy(key, line, kl);
            key[kl] = 0;
            char val[128];
            if (format_value(section, key, val, sizeof val)) {
                fprintf(f, "%s = %s\n", key, val);
                continue;
            }
        }
        fprintf(f, "%s\n", line);
    }
    if (extra && *extra) fprintf(f, "\n%s", extra);
    fclose(f);
    config_log(0);
    return 1;
}

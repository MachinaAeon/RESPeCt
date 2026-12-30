/* Player settings from resurv.ini (see config.c for the file's contents). */
#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

enum {
    ACT_FORWARD, ACT_BACK, ACT_LEFT, ACT_RIGHT, ACT_SPRINT, ACT_QUICK_SEARCH, ACT_CROSS,
    ACT_TRIANGLE, ACT_SQUARE, ACT_CIRCLE, ACT_START, ACT_SELECT, ACT_R1, ACT_L2, ACT_R2,
    ACT_RELOAD,                /* not a pad button: the port reloads the gun */
    ACT_STRAFE,                /* held, with the light gun: left and right strafe (#26) */
    ACT_COUNT
};
#define MAX_KEYS_PER_ACTION 4

/* Controller buttons (Xbox layout, through XInput). */
enum { PADB_A, PADB_B, PADB_X, PADB_Y, PADB_LB, PADB_RB, PADB_LT, PADB_RT, PADB_BACK, PADB_START,
       PADB_L3, PADB_R3, PADB_COUNT };
extern const char *g_pad_button_names[PADB_COUNT];
/* What a controller button can do (resurv.ini's names), and how the
 * settings panel says it. */
#define PAD_ACTION_COUNT 18
extern const char *g_pad_actions[PAD_ACTION_COUNT];
extern const char *g_pad_action_labels[PAD_ACTION_COUNT];
extern const char *g_pad_button_labels[PADB_COUNT];

typedef struct {
    float sens_x, sens_y;
    int invert_y;
    int look_limit;            /* degrees */
    int menu_mouse, menu_mouse_step;
    int light_gun;             /* the mouse as a GunCon */
    int light_gun_sight;       /* its cursor shown (a cross) */
    int light_gun_move;        /* keys and d-pad walk and turn while it aims (#26) */
    int light_gun_right_walk;  /* its right button walks, as the trigger off screen */
    char keys[ACT_COUNT][MAX_KEYS_PER_ACTION][16];
    int nkeys[ACT_COUNT];
    int fullscreen;
    int resolution_scale;
    int graphics_card;
    int widescreen;
    int subpixel;
    int smooth_scaling;
    int vsync;                     /* Linux: show each picture at the screen's refresh (no tearing) */
    int movie_upscaling;
    int gap_fill;                  /* close gaps in distant models at high resolution */
    int smooth_camera;             /* draw the camera's motion at the screen's rate (smooth.c) */
    int smooth_motion;             /* ... and what moves in the world: enemies, people, doors */
    int hd_textures;               /* use an HD texture pack if there is one */
    int hd_texture_memory;         /* MB of decoded HD textures kept */
    int depth_buffer;              /* depth-test 3D at high resolution */           /* bicubic, deblocked movies at the internal resolution */
    int skip_intro;
    int fast_forward_hint;     /* "Hold Space to fast-forward" in cutscenes */
    int skip_doors;            /* room changes run flat out by themselves */
    int skip_cutscenes;        /* the game's own skip, by itself; the rest flat out */
    int quick_turn;            /* run + back turns you around (as in RE3) */
    int quick_turn_gun;        /* ... with the light gun too (Move while aiming's keys) */
    int respect_title;         /* RESPeCt's own picture behind its title menu */
    int title_video;           /* ... moving */
    int respect_inventory;     /* the port's inventory screen (inv.c), not the game's */
    int respect_hud;           /* the port's HUD (inv.c), not the game's */
    int language;              /* of the port's own menus: lang.h */
    int exploding_heads, arms_off;   /* decomp/gore.c */
    int respect_reticle;       /* the port's aiming reticle (inv.c), not the game's */
    int audio_mono;            /* both speakers the same */
    int respect_menu;          /* the port's menu on the title, not the game's own wheel */
    int god_mode, infinite_ammo, no_reload;
    int enemy_health, enemy_damage, ammo_found, player_speed;   /* percent, 100 = the game's own */
    int auto_resolution;       /* lower the resolution when falling behind */
    int perspective;           /* perspective-correct textures */
    int smooth_textures;       /* bilinear filtering of the game's 3D textures at 2x and higher */
    int true_color;            /* 24-bit colour at 2x and higher */
    int brightness;            /* %, 100 = the PlayStation's */
    int show_fps;              /* the frame rate in the picture's corner */
    int frame_graph;           /* with it, the last frames' times as a graph */
    int field_of_view;         /* degrees across 4:3; 0 = the game's own (61) */
    int volume;                /* master, 0-100 % */
    int music_volume, sfx_volume;  /* 0-100 % */
    int limiter;
    int same_sound_limit;          /* copies of one sound effect at a time, 0 = any */
    int pad_enabled;               /* use a controller */
    int pad_look_speed, pad_look_speed_y;   /* degrees per second at full tilt */
    int pad_invert_y;
    int pad_deadzone;              /* % of the stick's travel ignored */
    int pad_vibration;             /* % strength of the game's vibrations (0: off) */
    char biorand[512];             /* the player's BioRand folder; empty = look for it */
    int random_on, random_items, random_level, random_when, random_seed;      /* random encounters (encounters.c) */
    int biorand_on, biorand_any, biorand_people, biorand_zombies, biorand_monsters, biorand_moves;
    int biorand_seed;              /* who plays which enemy */
    char texture_pack[512];        /* HD pack folder or archive; empty = look next to the exe */
    char pad_bind[PADB_COUNT][16]; /* action per button (config.c lists them) */
    int dynamic_mod_buffers;       /* experimental model and synchronous TIM buffers, default off */
    int mod_plugins;               /* mods' plugins (native code, modplug.c), default off */
    int achievements;              /* RetroAchievements (ra.c), casual mode */
    char ra_user[64], ra_token[64], ra_password[128];   /* the account; the password only until it logs in */
    char rl_unlocked[256];             /* Recomp Launcher's achievements earned here: "1,5,12" */
} Config;

extern Config g_cfg;
extern const uint16_t g_action_bits[ACT_COUNT];
void config_load(const char *path);
int config_save(const char *path, const char *extra);

#endif

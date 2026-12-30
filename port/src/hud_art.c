/* RESPeCt's own HUD's pictures (art/hud: made for the port by Machina Aeon
 * Productions, nothing of Capcom's) and its light lettering (Inter Light,
 * SIL Open Font License, art/Inter-OFL.txt), built into the program. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

__asm__(".section .rodata\n"
        ".balign 16\n"
        ".globl respect_hud_handgun_a\n"
        "respect_hud_handgun_a:\n"
        ".incbin \"art/hud/handgun_a.png\"\n"
        ".globl respect_hud_handgun_a_end\n"
        "respect_hud_handgun_a_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_handgun_b\n"
        "respect_hud_handgun_b:\n"
        ".incbin \"art/hud/handgun_b.png\"\n"
        ".globl respect_hud_handgun_b_end\n"
        "respect_hud_handgun_b_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_handgun_c\n"
        "respect_hud_handgun_c:\n"
        ".incbin \"art/hud/handgun_c.png\"\n"
        ".globl respect_hud_handgun_c_end\n"
        "respect_hud_handgun_c_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_handgun_d\n"
        "respect_hud_handgun_d:\n"
        ".incbin \"art/hud/handgun_d.png\"\n"
        ".globl respect_hud_handgun_d_end\n"
        "respect_hud_handgun_d_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_shotgun\n"
        "respect_hud_shotgun:\n"
        ".incbin \"art/hud/shotgun.png\"\n"
        ".globl respect_hud_shotgun_end\n"
        "respect_hud_shotgun_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_magnum\n"
        "respect_hud_magnum:\n"
        ".incbin \"art/hud/magnum.png\"\n"
        ".globl respect_hud_magnum_end\n"
        "respect_hud_magnum_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_custom_magnum\n"
        "respect_hud_custom_magnum:\n"
        ".incbin \"art/hud/custom_magnum.png\"\n"
        ".globl respect_hud_custom_magnum_end\n"
        "respect_hud_custom_magnum_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_bazooka\n"
        "respect_hud_bazooka:\n"
        ".incbin \"art/hud/bazooka.png\"\n"
        ".globl respect_hud_bazooka_end\n"
        "respect_hud_bazooka_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_grenade_launcher\n"
        "respect_hud_grenade_launcher:\n"
        ".incbin \"art/hud/grenade_launcher.png\"\n"
        ".globl respect_hud_grenade_launcher_end\n"
        "respect_hud_grenade_launcher_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_grenade_round\n"
        "respect_hud_grenade_round:\n"
        ".incbin \"art/hud/grenade_round.png\"\n"
        ".globl respect_hud_grenade_round_end\n"
        "respect_hud_grenade_round_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_fire_round\n"
        "respect_hud_fire_round:\n"
        ".incbin \"art/hud/fire_round.png\"\n"
        ".globl respect_hud_fire_round_end\n"
        "respect_hud_fire_round_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_acid_round\n"
        "respect_hud_acid_round:\n"
        ".incbin \"art/hud/acid_round.png\"\n"
        ".globl respect_hud_acid_round_end\n"
        "respect_hud_acid_round_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_hud_font\n"
        "respect_hud_font:\n"
        ".incbin \"art/Inter-Light.otf\"\n"
        ".globl respect_hud_font_end\n"
        "respect_hud_font_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_cyrillic_font\n"
        "respect_cyrillic_font:\n"
        ".incbin \"art/Oswald-Bold-Cyrillic.ttf\"\n"
        ".globl respect_cyrillic_font_end\n"
        "respect_cyrillic_font_end:\n"
        ".byte 0\n"
        ".text\n");

extern const uint8_t respect_hud_handgun_a[], respect_hud_handgun_a_end[];
extern const uint8_t respect_hud_handgun_b[], respect_hud_handgun_b_end[];
extern const uint8_t respect_hud_handgun_c[], respect_hud_handgun_c_end[];
extern const uint8_t respect_hud_handgun_d[], respect_hud_handgun_d_end[];
extern const uint8_t respect_hud_shotgun[], respect_hud_shotgun_end[];
extern const uint8_t respect_hud_magnum[], respect_hud_magnum_end[];
extern const uint8_t respect_hud_custom_magnum[], respect_hud_custom_magnum_end[];
extern const uint8_t respect_hud_bazooka[], respect_hud_bazooka_end[];
extern const uint8_t respect_hud_grenade_launcher[], respect_hud_grenade_launcher_end[];
extern const uint8_t respect_hud_grenade_round[], respect_hud_grenade_round_end[];
extern const uint8_t respect_hud_fire_round[], respect_hud_fire_round_end[];
extern const uint8_t respect_hud_acid_round[], respect_hud_acid_round_end[];
extern const uint8_t respect_hud_font[], respect_hud_font_end[];
extern const uint8_t respect_cyrillic_font[], respect_cyrillic_font_end[];

/* A picture by name (its PNG), NULL if there's none. */
const uint8_t *hud_art_data(const char *name, size_t *n) {
    static const struct { const char *name; const uint8_t *a, *b; } t[] = {
        {"handgun_a", respect_hud_handgun_a, respect_hud_handgun_a_end},
        {"handgun_b", respect_hud_handgun_b, respect_hud_handgun_b_end},
        {"handgun_c", respect_hud_handgun_c, respect_hud_handgun_c_end},
        {"handgun_d", respect_hud_handgun_d, respect_hud_handgun_d_end},
        {"shotgun", respect_hud_shotgun, respect_hud_shotgun_end},
        {"magnum", respect_hud_magnum, respect_hud_magnum_end},
        {"custom_magnum", respect_hud_custom_magnum, respect_hud_custom_magnum_end},
        {"bazooka", respect_hud_bazooka, respect_hud_bazooka_end},
        {"grenade_launcher", respect_hud_grenade_launcher, respect_hud_grenade_launcher_end},
        {"grenade_round", respect_hud_grenade_round, respect_hud_grenade_round_end},
        {"fire_round", respect_hud_fire_round, respect_hud_fire_round_end},
        {"acid_round", respect_hud_acid_round, respect_hud_acid_round_end},
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (!strcmp(t[i].name, name)) { *n = (size_t)(t[i].b - t[i].a); return t[i].a; }
    *n = 0;
    return NULL;
}

const uint8_t *hud_font_data(size_t *n) {
    *n = (size_t)(respect_hud_font_end - respect_hud_font);
    return respect_hud_font;
}

/* Anton's stand-in for Russian letters: Oswald Bold (SIL Open Font License, art/Oswald-OFL.txt). */
const uint8_t *cyrillic_font_data(size_t *n) {
    *n = (size_t)(respect_cyrillic_font_end - respect_cyrillic_font);
    return respect_cyrillic_font;
}

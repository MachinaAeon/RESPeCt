/* Build the Portuguese mod (RESPeCt's own translation) from the player's
 * USA disc (SLUS-01087): its files (res/portugues.bin, tools/lang_bundle.py)
 * put onto the disc's own (pal_bundle.c): the texts and the movies'
 * subtitles whole; the menus' pictures and fonts, the font pages' accented
 * letters, the continue screen, the opening's lines and the typewriter's
 * letters as their differences from the disc's. Nothing from the game is in
 * RESPeCt. */
#include <stdio.h>

#include "pal_bundle.h"

int pal_portuguese_build(const char *disc, const char *out_dir, char *why, size_t wn) {
    Disc d;
    why[0] = 0;
    if (!pal_disc_open(&d, disc, "SLUS_010.87", "USA, SLUS-01087", why, wn)) return 0;
    int ok = pal_bundle_apply(2, "RT_PT_BUNDLE", &d, out_dir, why, wn);
    pal_disc_close(&d);
    return ok;
}

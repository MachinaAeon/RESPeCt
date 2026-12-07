/* Build a French-text mod from the player's own French PAL disc (SLES-02744).
 *
 * The French release draws its text with the USA font (its accents are the
 * USA font's own) but lays its files out otherwise. Its room messages are
 * packed tighter in ROOMENV.DAT, so they go into the mod as text
 * (text/ROOMS.txt, block by block, through the French TEST.BIN's table of
 * blocks); its item names, in TEST.BIN (code that can't be swapped), as
 * text/GAME.txt in the USA entries' order; its doors' messages and the
 * results' labels as text/SCREENS.txt. The data files it changed in place
 * (the items' descriptions, the diaries, the maps) go in whole, by disc
 * name, and so do the movies whose pictures carry its subtitles, as raw
 * sectors (modfs.c streams). The option and title menus' words, laid out
 * otherwise on that disc, and the menu words that are pictures (left in
 * English there too) are RESPeCt's own French, in the release's terms.
 *
 * Nothing from the game is here: everything is copied from the disc the
 * player picks (.cue/.bin or .chd), into their own mods folder. (Same as
 * tools/pal_french.py.) */
#include <stdlib.h>
#include <string.h>

#include "pal_disc.h"

/* Disc name -> the name the mod gives it (same size and layout as the USA files). */
static const char *const data_files[][2] = {
    {"AEX.DAT", "AEX.DAT"}, {"B/BIGTIM.BIN", "B/BIGTIM.BIN"}, {"B/MAPTIM_F.BIN", "B/MAPTIM.BIN"},
    {"CONFFILE.BIN", "CONFFILE.BIN"}, {"CONPAU.BIN", "CONPAU.BIN"},
};

/* The movies whose pictures have its subtitles (their sound is the USA one's). */
static const char *const movies[] = {
    "M/DEMO11.STR", "M/DEMO27_1.STR", "M/DEMO4142.STR", "M/DEMO43_1.STR", "M/DEMOHANK.STR", "M/ENDING.STR", "M/OPENING.STR",
};

/* The USA font's 128 cells (UTF-8), as modfs_texts.inc names them. */
static const char *const glyph[128] = {
    " ", "{_}", "▸", "{L2}", "{R2}", "{L1}", "{R1}", "△", "○", "×", "□", "▾",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ":", ";", ",", "\"", "!", "?", "⁉",
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R",
    "S", "T", "U", "V", "W", "X", "Y", "Z", "(", "/", ")", "'", "-", "·",
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r",
    "s", "t", "u", "v", "w", "x", "y", "z",
    "Ä", "ä", "Ö", "ö", "Ü", "ü", "ß", "À", "à", "Â", "â", "È", "è", "É", "é", "Ê", "ê", "Ï", "ï",
    "Î", "î", "Ô", "ô", "Ù", "ù", "Û", "û", "Ç", "ç", "{S.}", "{T.}", "{A.}", "{R.}",
    "“", ".", "…", "{dash1}", "{dash2}", "+", "=", "&",
};

#define FR_ROOMENV_TABLE 0x373C8u   /* French TEST.BIN: ROOMENV.DAT's blocks (sector of each) */
#define FR_NAME_PTRS 0x3B0B8u       /* French TEST.BIN: the item names' pointers */
/* USA GAME.txt entry -> the pointer slot that uses it (as pal_spanish.c's). */
static const uint8_t entry_slot[][2] = {
    {1, 0}, {2, 1}, {3, 2}, {4, 3}, {5, 4}, {6, 5}, {7, 6}, {8, 7}, {9, 8}, {10, 10}, {11, 11}, {12, 12},
    {13, 13}, {14, 14}, {15, 15}, {16, 16}, {17, 20}, {18, 21}, {19, 22}, {20, 23}, {21, 24}, {22, 30},
    {23, 31}, {24, 32}, {25, 33}, {26, 34}, {27, 35}, {28, 36}, {29, 37}, {30, 38}, {31, 39}, {33, 41},
    {34, 43}, {35, 44}, {36, 45}, {37, 46}, {38, 47}, {39, 48}, {40, 49}, {41, 52}, {42, 53}, {43, 54},
    {44, 55}, {45, 64}, {46, 65}, {47, 66}, {48, 67}, {49, 68}, {50, 69}, {51, 70}, {52, 71}, {53, 72},
    {54, 73}, {55, 74}, {56, 75}, {57, 76}, {58, 108}, {59, 111},
};

/* The menus' strings read from the disc: the doors' messages, the
 * results' labels, the title's messages and its memory card screens' (and
 * their slot list's words: save_screen.c n_save_BuildText) (file,
 * USA address, its address on the French disc; TITLE.BIN's strings are
 * 8-bit codes, the others 16-bit). */
static const struct { const char *file; uint32_t usa, fr; } screens_disc[] = {
    {"TEST.BIN", 0x800A2ECCu, 0x800A3098u}, {"TEST.BIN", 0x800A2E84u, 0x800A3054u},
    {"TEST.BIN", 0x800A2EF4u, 0x800A30C8u}, {"TEST.BIN", 0x800A2F14u, 0x800A30F0u},
    {"SCORE.BIN", 0x8006D92Cu, 0x8006D908u}, {"SCORE.BIN", 0x8006D93Cu, 0x8006D920u},
    {"SCORE.BIN", 0x8006D948u, 0x8006D92Cu}, {"SCORE.BIN", 0x8006D960u, 0x8006D948u},
    {"SCORE.BIN", 0x8006D978u, 0x8006D95Cu}, {"SCORE.BIN", 0x8006D998u, 0x8006D980u},
    {"SCORE.BIN", 0x8006D9ACu, 0x8006D994u},
    {"TITLE.BIN", 0x8007F248u, 0x8007F0FCu}, {"TITLE.BIN", 0x8007F284u, 0x8007F15Cu},
    {"TITLE.BIN", 0x8007F2F4u, 0x8007F1D0u}, {"TITLE.BIN", 0x8007F334u, 0x8007F21Cu},
    {"TITLE.BIN", 0x8007F3E4u, 0x8007F2E4u}, {"TITLE.BIN", 0x8007F41Cu, 0x8007F31Cu},
    {"TITLE.BIN", 0x8007F450u, 0x8007F338u}, {"TITLE.BIN", 0x8007F4E0u, 0x8007F3D8u},
    {"TITLE.BIN", 0x8007F510u, 0x8007F408u}, {"TITLE.BIN", 0x8007F534u, 0x8007F434u},
    {"TITLE.BIN", 0x8007F574u, 0x8007F46Cu}, {"TITLE.BIN", 0x8007F5A0u, 0x8007F48Cu},
    {"TITLE.BIN", 0x8007F5DCu, 0x8007F4C8u}, {"TITLE.BIN", 0x8007F614u, 0x8007F500u},
    {"TITLE.BIN", 0x8007F63Cu, 0x8007F518u}, {"TITLE.BIN", 0x8007F660u, 0x8007F544u},
    {"TITLE.BIN", 0x8007F690u, 0x8007F56Cu}, {"TITLE.BIN", 0x8007FF9Cu, 0x8007FE64u},
    {"TITLE.BIN", 0x8007FFF4u, 0x8007FEC8u}, {"TITLE.BIN", 0x80080030u, 0x8007FF00u},
    {"TITLE.BIN", 0x80080064u, 0x8007FF20u}, {"TITLE.BIN", 0x800800F0u, 0x8007FFBCu},
    {"TITLE.BIN", 0x80080120u, 0x8007FFDCu}, {"TITLE.BIN", 0x80080188u, 0x80080044u},
    {"TITLE.BIN", 0x800801C0u, 0x80080080u}, {"TITLE.BIN", 0x800801FCu, 0x800800B8u},
    {"TITLE.BIN", 0x80080224u, 0x800800CCu}, {"TITLE.BIN", 0x80080268u, 0x800800E8u},
    {"TITLE.BIN", 0x800802B4u, 0x8008012Cu}, {"TITLE.BIN", 0x800802ECu, 0x80080164u},
    {"TITLE.BIN", 0x80080318u, 0x8008017Cu}, {"TITLE.BIN", 0x80080350u, 0x800801B8u},
    {"TITLE.BIN", 0x80080388u, 0x800801E0u}, {"TITLE.BIN", 0x80080480u, 0x800802C8u},
    {"TITLE.BIN", 0x80080490u, 0x800802D8u}, {"TITLE.BIN", 0x800804A8u, 0x800802ECu},
    {"TITLE.BIN", 0x800804CCu, 0x80080310u}, {"TITLE.BIN", 0x800804D8u, 0x80080318u},
    {"TITLE.BIN", 0x800804E4u, 0x80080320u}, {"TITLE.BIN", 0x800804F0u, 0x80080328u},
};
/* The file viewer's strings (CONPAU_E: packed in STAGPROG.BIN at 0x21800
 * on both discs, the French one unpacked at 0x800C41E8): the header of
 * the text after reading a file, and the files' names, the USA ones'
 * addresses in their table's order (11 in TEST.BIN, 2 in CONPAU_E). */
#define CONPAU_E_PACKED   0x21800u
#define FR_CONPAU_E_BASE  0x800C41E8u
#define FR_FILE_HEADER    0x800CF70Cu
#define FR_FILE_NAMES     0x800CF7E4u
static const uint32_t usa_file_names[13] = {
    0x800A6ACCu, 0x800A6A9Cu, 0x800A6B00u, 0x800A6BE0u, 0x800A6B20u, 0x800A6BA0u, 0x800A6C7Cu,
    0x800A6B4Cu, 0x800A6B6Cu, 0x800A6BC4u, 0x800A6C14u, 0x800CF3A0u, 0x800CF3DCu,
};
/* The option and title menus' words: RESPeCt's own, in the French release's
 * terms. Kinds: 'w' 16-bit codes (letters, {color n}), 'n' the small font's
 * 8-bit codes, 'b' blank (the word before it holds the whole label), 'g'
 * the light gun's messages (the big font's 8-bit codes, its glyph's number
 * + 0x10: its letters have the accents the small one lacks; 13-pixel
 * lines, three to a box), 'x' bytes as given (the slot list's QUITTER, as
 * the French release's code writes it: keyed by the USA code's address). */
static const struct { uint32_t usa; char kind; const char *text; } screens_own[] = {
    {0x800CC480u, 'n', "GAUCHE&DROITE"}, {0x800CC48Cu, 'n', "HAUT&BAS"}, {0x800CC494u, 'n', "DEFAUT"},
    {0x800CC984u, 'n', "STEREO"}, {0x800CCB24u, 'n', "TYPE A"}, {0x800CCB2Bu, 'n', "TYPE B"},
    {0x800CCB32u, 'n', "TYPE C"}, {0x800CC8C0u, 'w', " SON"}, {0x800CC8CCu, 'w', "LES"},
    {0x800CC8D4u, 'w', "TOUCHES"}, {0x800CC8E4u, 'w', "REGLAGE"}, {0x800CC8FCu, 'w', "ECRAN"},
    {0x800CC90Cu, 'w', "QUITTER"}, {0x800CC9C4u, 'w', "QUITTER"}, {0x800CC9D0u, 'w', "QUITTER LA PARTIE ?"},
    {0x800CC9E8u, 'w', "{color 1}OUI{color 0}/{color 1}NON"}, {0x800CCAE0u, 'w', "OPTIONS"},
    {0x8007FCB4u, 'w', " SON"}, {0x8007FCC0u, 'w', "LUMIERE"}, {0x8007FCD0u, 'w', "REGLAGE"},
    {0x8007FCE0u, 'w', "LES"}, {0x8007FCE8u, 'w', "TOUCHES"}, {0x8007FCF8u, 'w', "REGLAGE"},
    {0x8007FD08u, 'w', "G-CON"},
    {0x8007FD10u, 'w', "ECRAN"}, {0x8007FEB0u, 'w', "OPTIONS"}, {0x8007F874u, 'n', "HORIZONTAL"},
    {0x8007F880u, 'n', "VERTICAL"}, {0x8007F888u, 'n', "DEFAUT"},
    {0x8007FD8Cu, 'n', "STEREO"}, {0x8007FEF4u, 'n', "TYPE A"}, {0x8007FEFBu, 'n', "TYPE B"},
    {0x8007FF02u, 'n', "TYPE C"}, {0x800CC474u, 'w', " OK"}, {0x8007F868u, 'w', " OK"},
    {0x8007D8ECu, 'x', "fa2e002d00310025003000300021002efe"},
    {0x8007F8A0u, 'g', "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour finir le réglage."},
    {0x8007F920u, 'g', "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour annuler."},
    {0x8007F9A0u, 'g', "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour finir le réglage."},
    {0x8007FA20u, 'g', "Sélectionnez un type de commandes\navec A ou B. Pressez A et B\nsimultanément pour finir le réglage."},
    {0x8007FA8Cu, 'g', "Le viseur apparaît-il\nà l'endroit visé ?"},
    {0x8007FAB8u, 'g', "Vérifiez que le G-Con 45 est bien\nbranché, puis pointez-le vers\nl'écran."},
    {0x8007FB0Cu, 'g', "Tirez sur la croix pour régler le\npistolet. Pressez A et B\nsimultanément pour finir le réglage."},
    {0x8007FB84u, 'g', "Tirez de nouveau sur la croix pour\naffiner le réglage. Pressez A et B\nsimultanément pour finir le réglage."},
    {0x8007FC04u, 'g', "Visez la croix au centre de l'écran\net pressez la gâchette."},
    {0x8007FC44u, 'g', "Sélectionnez avec A ou B, validez en\npressant la gâchette. Pressez A et B\nsimultanément pour quitter."},
};

/* ------------------------------------------------------------ writing */

/* Codes from p to the end code (or end) as RESPeCt's text tags. */
static void put_text(FILE *f, const uint8_t *b, uint32_t p, uint32_t end) {
    for (; p + 1 < end; p += 2) {
        uint16_t c = rd16(b + p), next = p + 3 < end ? rd16(b + p + 2) : 0xFFFF;
        if (c == 0xFFFF) { fputc('\n', f); return; }
        if (c == 0xFFFE) fputs(next == 0xFFFF ? "{n}" : "\n", f);
        else if (c == 0 && (next == 0xFFFE || next == 0xFFFF)) fputs("{sp}", f);
        else if (c < 128) fputs(glyph[c], f);
        else if (c < 0x8000) fprintf(f, "{g%u}", c);
        else if (c == 0xFF00) fputs("{more}", f);
        else if (c == 0xFF01) fputs("{more2}", f);
        else if (c == 0xFE00) fputs("{stop}", f);
        else if (c >> 8 == 0xFE) fprintf(f, "{wait %u}", c & 0xFF);
        else if (c >> 8 == 0xFC) fprintf(f, "{color %u}", c & 0xFF);
        else if (c >> 8 == 0xFB) fprintf(f, "{speed %u}", c & 0xFF);
        else if (c >= 0xFD00 && c <= 0xFD02) fputs(c == 0xFD00 ? "{choice1}" : c == 0xFD01 ? "{choice2}" : "{choiced}", f);
        else fprintf(f, "{x%04X}", c);
    }
    fputs("{noend}\n", f);
}

/* text/ROOMS.txt: each block's messages (its text part, part 5), as modfs_texts.inc reads them. */
static int write_rooms(FILE *f, const uint8_t *test, uint32_t tsize, const uint8_t *env, uint32_t esize) {
    uint32_t nsec = esize / 2048, v[1024], nb = 0;
    for (; nb < 1023 && FR_ROOMENV_TABLE + 4 * nb + 4 <= tsize; nb++) {
        v[nb] = rd32(test + FR_ROOMENV_TABLE + 4 * nb);
        if (nb && v[nb] < v[nb - 1]) return 0;
        if (nb && v[nb] == nsec) break;
    }
    if (nb == 0 || v[nb] != nsec) return 0;
    fprintf(f, "# The rooms' messages, from the French disc's ROOMENV.DAT (block = stage * 30 + room).\n");
    for (uint32_t b = 0; b < nb; b++) {
        uint32_t at = v[b] * 2048, len = (v[b + 1] - v[b]) * 2048;
        if (len < 28 || rd32(env + at) != 6) continue;
        uint32_t a = rd32(env + at + 4 + 16), e = rd32(env + at + 4 + 20);
        if (a < 28 || e < a || e > len || e - a < 4) continue;
        const uint8_t *part = env + at + a;
        uint32_t pl = e - a, cnt = rd16(part);
        if (!cnt || cnt > 255 || 4 + 4 * cnt > pl) continue;
        for (uint32_t x = 0; x < cnt; x++) {
            uint32_t o = (uint32_t)((int16_t)rd16(part + 4 + 4 * x) / 2 * 2), end = pl;
            for (uint32_t k = 0; k < cnt; k++) {
                uint32_t ok = (uint32_t)((int16_t)rd16(part + 4 + 4 * k) / 2 * 2);
                if (ok > o && ok < end) end = ok;
            }
            fprintf(f, "@%u.%u\n", b, x);
            if (o <= pl) put_text(f, part, o, end);
            else fputc('\n', f);
        }
    }
    return 1;
}

/* A string of 16-bit codes at o (to its 0xFFFF) as text/SCREENS.txt's
 * entry for the USA address usa. */
static void put_wide(FILE *f, uint32_t usa, const uint8_t *b, uint32_t n, uint32_t o) {
    if (o >= n) return;
    uint32_t e = o;
    while (e + 1 < n && rd16(b + e) != 0xFFFF) e += 2;
    fprintf(f, "@%08X\n", (unsigned)usa);
    for (uint32_t k = o; k <= e + 1 && k < n; k++) fprintf(f, "%02x", b[k]);
    fprintf(f, "\n");
}

/* The game's packing (as KERNEL's unpacker): a u32 size, then flag bytes,
 * each bit a byte as it is (1) or a u16 back-reference (0): distance in
 * the high 11 bits, length - 3 in the low 5. */
static uint8_t *lz_unpack(const uint8_t *s, uint32_t n, uint32_t at, uint32_t *out_n) {
    if (at + 4 > n) return NULL;
    uint32_t size = rd32(s + at), i = at + 4, o = 0, flags = 0;
    if (size < 0x100 || size > 0x80000) return NULL;
    uint8_t *d = malloc(size);
    if (!d) return NULL;
    while (o < size) {
        if (!(flags & 0x100)) {
            if (i >= n) goto bad;
            flags = s[i++] | 0xFF00u;
        }
        if (flags & 1) {
            if (i >= n) goto bad;
            d[o++] = s[i++];
        } else {
            if (i + 2 > n) goto bad;
            uint32_t w = s[i] | s[i + 1] << 8, dist = w >> 5, len = (w & 31) + 3;
            i += 2;
            if (!dist) goto bad;
            for (uint32_t k = 0; k < len && o < size; k++, o++) d[o] = dist <= o ? d[o - dist] : 0;
        }
        flags >>= 1;
    }
    *out_n = size;
    return d;
bad:
    free(d);
    return NULL;
}

/* A word as the bytes the game reads (kind as screens_own's). */
static void put_word(FILE *f, char kind, const char *s) {
    if (kind == 'b') { fprintf(f, "0000ffff\n"); return; }
    if (kind == 'n') {
        for (; *s; s++) fprintf(f, "%02x", (unsigned)(*s - 0x20));
        fprintf(f, "ff\n");
        return;
    }
    if (kind == 'x') {
        fprintf(f, "%sff\n", s);
        return;
    }
    if (kind == 'g') {
        fprintf(f, "f80d");
        while (*s) {
            if (*s == '\n') { fprintf(f, "fe"); s++; continue; }
            size_t len = (*s & 0xE0) == 0xC0 ? 2 : (*s & 0xF0) == 0xE0 ? 3 : 1;   /* (UTF-8) */
            int g = 0;
            while (g < 128 && (!glyph[g] || strlen(glyph[g]) != len || strncmp(s, glyph[g], len))) g++;
            fprintf(f, "%02x", g + 0x10);
            s += len;
        }
        fprintf(f, "ff\n");
        return;
    }
    while (*s) {
        unsigned c = 0;
        if (!strncmp(s, "{color ", 7)) {
            c = 0xFC00 | (unsigned)atoi(s + 7);
            s = strchr(s, '}') + 1;
        } else {
            for (int g = 0; g < 128; g++)
                if (glyph[g][0] == *s && !glyph[g][1]) { c = (unsigned)g; break; }
            s++;
        }
        fprintf(f, "%02x%02x", c & 0xFF, c >> 8);
    }
    fprintf(f, "ffff\n");
}

/* Writes the mod into out_dir (made if needed); 1, or 0 and why. */
int pal_french_build(const char *disc_path, const char *out_dir, char *why, size_t wn) {
    Disc d;
    int ok = 0;
    uint8_t *test = NULL, *env = NULL, *score = NULL, *title = NULL;
    uint32_t tsize = 0, esize = 0, ssize = 0, lsize = 0;
    char path[1100];
    FILE *f;
    if (!pal_disc_open(&d, disc_path, "SLES_027.44", "French (SLES-02744)", why, wn)) goto done;
    test = pal_disc_read(&d, "TEST.BIN", &tsize);
    env = pal_disc_read(&d, "ROOMENV.DAT", &esize);
    score = pal_disc_read(&d, "SCORE.BIN", &ssize);
    title = pal_disc_read(&d, "TITLE.BIN", &lsize);
    if (!test || !env || !score || !title || tsize < FR_NAME_PTRS + 112 * 4) { snprintf(why, wn, "couldn't read its TEST.BIN, ROOMENV.DAT, SCORE.BIN or TITLE.BIN"); goto done; }

    for (size_t i = 0; i < sizeof data_files / sizeof *data_files; i++) {
        uint32_t n;
        uint8_t *b = pal_disc_read(&d, data_files[i][0], &n);
        snprintf(path, sizeof path, "%s/%s", out_dir, data_files[i][1]);
        int w = b && pal_write(path, b, n);
        free(b);
        if (!w) { snprintf(why, wn, "couldn't copy %s", data_files[i][0]); goto done; }
    }
    for (size_t i = 0; i < sizeof movies / sizeof *movies; i++) {   /* raw sectors, as the disc has them */
        const DFile *m = pal_disc_file(&d, movies[i]);
        snprintf(path, sizeof path, "%s/%s", out_dir, movies[i]);
        f = m ? pal_create(path) : NULL;
        int w = f != NULL;
        uint8_t raw[2352];
        for (uint32_t k = 0; w && m && k < (m->size + 2047) / 2048; k++)
            w = pal_disc_sector(&d, m->lba + k, raw) && fwrite(raw, 1, 2352, f) == 2352;
        if (f && fclose(f)) w = 0;
        if (!w) { snprintf(why, wn, "couldn't copy %s", movies[i]); goto done; }
    }

    snprintf(path, sizeof path, "%s/text/ROOMS.txt", out_dir);
    if (!(f = pal_create(path))) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    int rooms = write_rooms(f, test, tsize, env, esize);
    fclose(f);
    if (!rooms) { snprintf(why, wn, "its ROOMENV.DAT's table of blocks wasn't where it should be"); goto done; }

    snprintf(path, sizeof path, "%s/text/GAME.txt", out_dir);
    if (!(f = pal_create(path))) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# Item names, from the French disc's TEST.BIN, in the USA order.\n");
    for (size_t i = 0; i < sizeof entry_slot / sizeof *entry_slot; i++) {
        uint32_t o = rd32(test + FR_NAME_PTRS + 4 * entry_slot[i][1]) - PAL_TEST_BASE;
        fprintf(f, "@%d\n", entry_slot[i][0]);
        if (o < tsize) put_text(f, test, o, tsize); else fputc('\n', f);
    }
    fclose(f);

    snprintf(path, sizeof path, "%s/text/SCREENS.txt", out_dir);
    if (!(f = pal_create(path))) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# The menus' strings: @address (USA), then the bytes the game reads.\n");
    for (size_t i = 0; i < sizeof screens_disc / sizeof *screens_disc; i++) {
        const char *file = screens_disc[i].file;
        const uint8_t *b = !strcmp(file, "TEST.BIN") ? test : !strcmp(file, "SCORE.BIN") ? score : title;
        const int wide = b != title;   /* 16-bit codes, ending 0xFFFF; TITLE.BIN's 8-bit, ending 0xFF */
        uint32_t n = b == test ? tsize : b == score ? ssize : lsize, o = screens_disc[i].fr - PAL_TEST_BASE, e = o;
        if (o >= n) continue;
        if (wide) while (e + 1 < n && rd16(b + e) != 0xFFFF) e += 2;
        else while (e < n && b[e] != 0xFF) e++;
        fprintf(f, "@%08X\n", (unsigned)screens_disc[i].usa);
        for (uint32_t k = o; k <= e + wide && k < n; k++) fprintf(f, "%02x", b[k]);
        fprintf(f, "\n");
    }
    {   /* the file viewer's */
        uint32_t cn = 0, sn = 0;
        uint8_t *stag = pal_disc_read(&d, "STAGPROG.BIN", &sn);
        uint8_t *conpau = stag ? lz_unpack(stag, sn, CONPAU_E_PACKED, &cn) : NULL;
        free(stag);
        if (!conpau || FR_FILE_NAMES - FR_CONPAU_E_BASE + 4 * 13 > cn) {
            free(conpau);
            snprintf(why, wn, "couldn't read its file viewer (in STAGPROG.BIN)");
            fclose(f);
            goto done;
        }
        put_wide(f, 0x800CF380u, conpau, cn, FR_FILE_HEADER - FR_CONPAU_E_BASE);
        for (int k = 0; k < 13; k++) {
            uint32_t at = rd32(conpau + FR_FILE_NAMES - FR_CONPAU_E_BASE + 4 * k);
            if (at >= FR_CONPAU_E_BASE) put_wide(f, usa_file_names[k], conpau, cn, at - FR_CONPAU_E_BASE);
            else put_wide(f, usa_file_names[k], test, tsize, at - PAL_TEST_BASE);
        }
        free(conpau);
    }
    for (size_t i = 0; i < sizeof screens_own / sizeof *screens_own; i++) {
        fprintf(f, "@%08X\n", (unsigned)screens_own[i].usa);
        put_word(f, screens_own[i].kind, screens_own[i].text);
    }
    fclose(f);

    snprintf(path, sizeof path, "%s/text/UI.txt", out_dir);   /* the inventory's own labels: RESPeCt's words */
    if (!(f = pal_create(path))) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# The inventory's labels, in RESPeCt's own French.\n"
               "@RETURN\n{color 2}Retour{color 0}\n@NO_ITEM\nVIDE\n@FULLY_LOADED\nD\xC3\xA9j\xC3\xA0 charg\xC3\xA9" "e.\n");
    fclose(f);

    snprintf(path, sizeof path, "%s/text/LANGUAGE.txt", out_dir);   /* the French pictures the USA disc has: the story, menus, files, YOU DIED */
    if (!(f = pal_create(path))) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# Show the French pictures the disc has: the story before a new game, the title and option menus, the files and YOU DIED.\nfrench\n");
    fclose(f);

    ok = 1;
done:
    free(test);
    free(env);
    free(score);
    free(title);
    pal_disc_close(&d);
    return ok;
}

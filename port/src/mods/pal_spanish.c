/* Build a Spanish-text mod from the player's own Spanish PAL disc (SLES-02732).
 *
 * The Spanish release has the USA data layout, so its changed data files
 * (room messages, item descriptions, the font, translated pictures) go
 * into the mod whole, by disc name. The item names are in TEST.BIN, game
 * code that can't be swapped, so they're read out of it into
 * text/GAME.txt in the USA entries' order. The Spanish font keeps its
 * letters where the USA font has German and French ones; text/CHARS.txt
 * maps them.
 *
 * Nothing from the game is here: everything is copied from the disc the
 * player picks, into their own mods folder. (Same as tools/pal_spanish.py.) */
#include <stdlib.h>
#include <string.h>

#include "pal_bundle.h"

static const char *const data_files[] = {
    "AEX.DAT", "B/BIGTIM.BIN", "B/MAPTIM.BIN", "B/STGBG2.BIN", "B/STGBG10.BIN",
    "CONFFILE.BIN", "EV_OBJ.DAT", "ITEMDAT.DAT", "OBJ.DAT", "OPTTIM.BIN",
    "ROOMENV.DAT", "SCR_TIM.BIN", "TITTIM.BIN", "TYPE_TIM.BIN",
};

/* The font's 128 cells as the Spanish font draws them (UTF-8). */
static const char *const es_glyph[128] = {
    " ", "{_}", "▸", "{L2}", "{R2}", "{L1}", "{R1}", "△", "○", "×", "□", "▾",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ":", ";", ",", "\"", "!", "?", "⁉",
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R",
    "S", "T", "U", "V", "W", "X", "Y", "Z", "(", "/", ")", "'", "-", "·",
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r",
    "s", "t", "u", "v", "w", "x", "y", "z",
    "Á", "á", "Í", "í", "Ó", "ó", "Ú", "ú", "¿", "¡", "Ñ", "ñ", "è", "É", "é", "º", "ª",
    "«", "»", "Ü", "ü", "Ô", "ô", "Ù", "ù", "Û", "û", "Ç", "ç", "{S.}", "{T.}", "{A.}", "{R.}",
    "“", ".", "…", "{dash1}", "{dash2}", "+", "=", "&",
};
static const struct { const char *ch; int g; } es_chars[] = {
    {"Á", 87}, {"á", 88}, {"Í", 89}, {"í", 90}, {"Ó", 91}, {"ó", 92}, {"Ú", 93}, {"ú", 94}, {"¿", 95},
    {"¡", 96}, {"Ñ", 97}, {"ñ", 98}, {"º", 102}, {"ª", 103}, {"«", 104}, {"»", 105}, {"Ü", 106}, {"ü", 107},
};

#define PAL_NAME_PTRS 0x3AE04u      /* its item names' pointers */
/* USA GAME.txt entry -> the pointer slot that uses it (the same slots on both discs). */
static const uint8_t entry_slot[][2] = {
    {1, 0}, {2, 1}, {3, 2}, {4, 3}, {5, 4}, {6, 5}, {7, 6}, {8, 7}, {9, 8}, {10, 10}, {11, 11}, {12, 12},
    {13, 13}, {14, 14}, {15, 15}, {16, 16}, {17, 20}, {18, 21}, {19, 22}, {20, 23}, {21, 24}, {22, 30},
    {23, 31}, {24, 32}, {25, 33}, {26, 34}, {27, 35}, {28, 36}, {29, 37}, {30, 38}, {31, 39}, {33, 41},
    {34, 43}, {35, 44}, {36, 45}, {37, 46}, {38, 47}, {39, 48}, {40, 49}, {41, 52}, {42, 53}, {43, 54},
    {44, 55}, {45, 64}, {46, 65}, {47, 66}, {48, 67}, {49, 68}, {50, 69}, {51, 70}, {52, 71}, {53, 72},
    {54, 73}, {55, 74}, {56, 75}, {57, 76}, {58, 108}, {59, 111},
};

/* The menus' strings the Spanish disc changed, which live in its code
 * files: (file, USA address, Spanish disc's address, kind). Kinds: 'w' a
 * 16-bit text, copied; 'a' the same with its accents dropped (a screen
 * whose font is the USA one); 'n' an 8-bit small-font text, its codes turned into
 * the USA small font's (which has no accents); 'b' a line the Spanish disc
 * merged into the one before it, left blank; 't' an 8-bit text of the
 * title's (its warnings and menu, the light gun's messages, the memory
 * card screens), copied. Found by lining up the two discs' code; written
 * to text/SCREENS.txt. */
static const struct { const char *file; uint32_t usa, es; char kind; } screens[] = {
    {"OPTION.BIN", 0x800CC480u, 0x800CC610u, 'n'}, {"OPTION.BIN", 0x800CC48Cu, 0x800CC61Cu, 'n'},
    {"OPTION.BIN", 0x800CC494u, 0x800CC71Cu, 'n'}, {"OPTION.BIN", 0x800CC984u, 0x800CCA9Cu, 'n'},
    {"OPTION.BIN", 0x800CCB24u, 0x800CCC3Cu, 'n'}, {"OPTION.BIN", 0x800CCB2Bu, 0x800CCC43u, 'n'},
    {"OPTION.BIN", 0x800CCB32u, 0x800CCC4Au, 'n'}, {"OPTION.BIN", 0x800CC8C0u, 0x800CC9B0u, 'w'},
    {"OPTION.BIN", 0x800CC8CCu, 0x800CC9D4u, 'w'}, {"OPTION.BIN", 0x800CC8D4u, 0x800CC9DCu, 'b'},
    {"OPTION.BIN", 0x800CC8E4u, 0x800CC9E8u, 'w'}, {"OPTION.BIN", 0x800CC8FCu, 0x800CCA1Cu, 'w'},
    {"OPTION.BIN", 0x800CC90Cu, 0x800CC9C0u, 'w'}, {"OPTION.BIN", 0x800CC9C4u, 0x800CCAC4u, 'w'},
    {"OPTION.BIN", 0x800CC9D0u, 0x800CCADCu, 'w'}, {"OPTION.BIN", 0x800CC9E8u, 0x800CCAF4u, 'w'},
    {"OPTION.BIN", 0x800CCAE0u, 0x800CC998u, 'w'}, {"OPTION.BIN", 0x800CCB3Cu, 0x800CCC54u, 'w'},
    {"TEST.BIN", 0x800A2ECCu, 0x800A3078u, 'w'}, {"TEST.BIN", 0x800A2E84u, 0x800A3038u, 'w'},   /* the doors' messages */
    {"TEST.BIN", 0x800A2EF4u, 0x800A30D8u, 'w'}, {"TEST.BIN", 0x800A2F14u, 0x800A30A4u, 'w'},
    {"SCORE.BIN", 0x8006D92Cu, 0x8006D90Cu, 'a'}, {"SCORE.BIN", 0x8006D93Cu, 0x8006D924u, 'a'},   /* the results' labels */
    {"SCORE.BIN", 0x8006D948u, 0x8006D930u, 'a'}, {"SCORE.BIN", 0x8006D960u, 0x8006D940u, 'a'},
    {"SCORE.BIN", 0x8006D978u, 0x8006D954u, 'a'}, {"SCORE.BIN", 0x8006D998u, 0x8006D964u, 'a'},
    {"SCORE.BIN", 0x8006D9ACu, 0x8006D984u, 'a'},
    {"TITLE.BIN", 0x8007FCB4u, 0x8007FDC0u, 'w'}, {"TITLE.BIN", 0x8007FCC0u, 0x8007FDCCu, 'b'},   /* the title screen's options */
    {"TITLE.BIN", 0x8007FCD0u, 0x8007FDD0u, 'w'}, {"TITLE.BIN", 0x8007FCE0u, 0x8007FDE0u, 'w'},
    {"TITLE.BIN", 0x8007FCE8u, 0x8007FDE8u, 'b'}, {"TITLE.BIN", 0x8007FCF8u, 0x8007FDF4u, 'w'},
    {"TITLE.BIN", 0x8007FD10u, 0x8007FE28u, 'w'}, {"TITLE.BIN", 0x8007FEB0u, 0x8007F828u, 'w'},
    {"TITLE.BIN", 0x8007FF0Cu, 0x80080020u, 'w'}, {"TITLE.BIN", 0x8007FD8Cu, 0x8007FEA0u, 'n'},
    {"TITLE.BIN", 0x8007FEF4u, 0x80080008u, 'n'}, {"TITLE.BIN", 0x8007FEFBu, 0x8008000Fu, 'n'},
    {"TITLE.BIN", 0x8007FF02u, 0x80080016u, 'n'},
    {"TITLE.BIN", 0x8007F248u, 0x8007F3D4u, 't'}, {"TITLE.BIN", 0x8007F284u, 0x8007F414u, 't'},
    {"TITLE.BIN", 0x8007F2F4u, 0x8007F480u, 't'}, {"TITLE.BIN", 0x8007F334u, 0x8007F4C0u, 't'},
    {"TITLE.BIN", 0x8007F3E4u, 0x8007F570u, 't'}, {"TITLE.BIN", 0x8007F41Cu, 0x8007F59Cu, 't'},
    {"TITLE.BIN", 0x8007F450u, 0x8007F5C0u, 't'}, {"TITLE.BIN", 0x8007F4E0u, 0x8007F650u, 't'},
    {"TITLE.BIN", 0x8007F510u, 0x8007F680u, 't'}, {"TITLE.BIN", 0x8007F534u, 0x8007F6A8u, 't'},
    {"TITLE.BIN", 0x8007F574u, 0x8007F6E4u, 't'}, {"TITLE.BIN", 0x8007F5A0u, 0x8007F6FCu, 't'},
    {"TITLE.BIN", 0x8007F5DCu, 0x8007F73Cu, 't'}, {"TITLE.BIN", 0x8007F614u, 0x8007F768u, 't'},
    {"TITLE.BIN", 0x8007F63Cu, 0x8007F77Cu, 't'}, {"TITLE.BIN", 0x8007F660u, 0x8007F79Cu, 't'},
    {"TITLE.BIN", 0x8007F690u, 0x8007F7C0u, 't'}, {"TITLE.BIN", 0x8007FF9Cu, 0x800800B0u, 't'},
    {"TITLE.BIN", 0x8007FFF4u, 0x80080100u, 't'}, {"TITLE.BIN", 0x80080030u, 0x8008012Cu, 't'},
    {"TITLE.BIN", 0x80080064u, 0x80080150u, 't'}, {"TITLE.BIN", 0x800800F0u, 0x80080240u, 't'},
    {"TITLE.BIN", 0x80080120u, 0x800801E4u, 't'}, {"TITLE.BIN", 0x80080188u, 0x80080258u, 't'},
    {"TITLE.BIN", 0x800801C0u, 0x80080294u, 't'}, {"TITLE.BIN", 0x800801FCu, 0x800802C0u, 't'},
    {"TITLE.BIN", 0x80080224u, 0x800802D4u, 't'}, {"TITLE.BIN", 0x80080268u, 0x800802F0u, 't'},
    {"TITLE.BIN", 0x800802B4u, 0x8008032Cu, 't'}, {"TITLE.BIN", 0x800802ECu, 0x80080358u, 't'},
    {"TITLE.BIN", 0x80080318u, 0x80080258u, 't'}, {"TITLE.BIN", 0x80080350u, 0x8008036Cu, 't'},
    {"TITLE.BIN", 0x80080388u, 0x8008039Cu, 't'}, {"TITLE.BIN", 0x80080480u, 0x80080574u, 't'},
    {"TITLE.BIN", 0x80080490u, 0x80080591u, 't'}, {"TITLE.BIN", 0x800804A8u, 0x80080591u, 't'},
    {"TITLE.BIN", 0x800804CCu, 0x800803E8u, 't'}, {"TITLE.BIN", 0x800804F0u, 0x800805C0u, 't'},
    {"TITLE.BIN", 0x8007F8A0u, 0x8007FA2Cu, 't'}, {"TITLE.BIN", 0x8007F920u, 0x8007FAA4u, 't'},
    {"TITLE.BIN", 0x8007F9A0u, 0x8007FA2Cu, 't'}, {"TITLE.BIN", 0x8007FA20u, 0x8007FB2Cu, 't'},
    {"TITLE.BIN", 0x8007FAB8u, 0x8007FBB8u, 't'},
    {"TITLE.BIN", 0x8007FB0Cu, 0x8007FC08u, 't'}, {"TITLE.BIN", 0x8007FB84u, 0x8007FC7Cu, 't'},
    {"TITLE.BIN", 0x8007FC04u, 0x8007FCF8u, 't'}, {"TITLE.BIN", 0x8007FC44u, 0x8007FD24u, 't'},
};

/* RESPeCt's own words: the slot lists' words the Spanish disc draws as
 * pictures of its own font, which the memory card screens' font hasn't got
 * (SALIR, and its words for Hit and Kill), in letters ("back" keyed by the
 * USA code's address that writes it, save_screen.c); the light gun's
 * question, shorter (the disc's runs past its box). */
static const struct { uint32_t usa; const char *hex; } own_words[] = {
    {0x8007D8ECu, "fa2e002f001d00280025002efe"},   /* SALIR */
    {0x800804D8u, "00300045004e004b0016"},         /* Tiro: */
    {0x800804E4u, "001e003d0046003d004f"},         /* Bajas (Kill: one letter more) */
    {0x8007FA8Cu, "f80af5086e3c51105d596251105563644b10545f5e5455105160655e6451632f"},   /* ¿La mira está donde apuntas? */
};
#define PAL_OPTION_BASE 0x800C4008u   /* where the Spanish OPTION.BIN loads */

/* OPTTIM.BIN holds the menus' font three times (TIMs at 384,312, 64x126,
 * 4-bit: their texels here), and TITTIM.BIN four more, packed (the memory
 * card screens draw those); the translation put its letters (cells 87 to
 * 107, the font's rows 56 to 83, 128 bytes a row) in OPTTIM's first only. */
static const uint32_t opttim_fonts[] = {0xD3130u, 0x19C930u, 0x266130u};
static const uint32_t tittim_fonts[] = {0x12B84u, 0xA09FCu, 0xD57D8u, 0x10A1FCu};   /* packed TIMs */
#define FONT_TIM 16192u       /* a font's TIM: its header, then its texels */
#define FONT_HEAD 64u
#define ES_ROWS_FROM 56
#define ES_ROWS_TO 84
#define ES_ROWS_BYTES ((ES_ROWS_TO - ES_ROWS_FROM) * 128)

/* The title files' LZ: a u32 size, then groups of 8 items behind a flags
 * byte (bit set: a literal byte; clear: a u16, distance << 5 | length - 3).
 * Unpacks size bytes at s + at into d: the bytes it took, or 0. */
static uint32_t lz_unpack(const uint8_t *s, uint32_t n, uint32_t at, uint8_t *d, uint32_t size) {
    uint32_t i = at + 4, k = 0, flags = 0;
    if (at + 4 > n || rd32(s + at) != size) return 0;
    while (k < size) {
        if (!(flags & 0x100)) {
            if (i >= n) return 0;
            flags = s[i++] | 0xFF00u;
        }
        if (flags & 1) {
            if (i >= n) return 0;
            d[k++] = s[i++];
        } else {
            if (i + 2 > n) return 0;
            uint32_t w = s[i] | s[i + 1] << 8, dist = w >> 5, len = (w & 31) + 3;
            i += 2;
            if (!dist) return 0;
            for (uint32_t m = 0; m < len && k < size; m++, k++) d[k] = dist > k ? 0 : d[k - dist];   /* (before the start: zeros) */
        }
        flags >>= 1;
    }
    return i - at;
}

/* d packed (greedy: the longest match, the nearest of those) into out
 * (n + n / 8 + 5 bytes of room): its length. Same as tools/pal_spanish.py. */
static uint32_t lz_pack(const uint8_t *d, uint32_t n, uint8_t *out) {
    uint32_t o = 4, i = 0;
    for (int b = 0; b < 4; b++) out[b] = (uint8_t)(n >> (8 * b));
    while (i < n) {
        uint32_t fpos = o++;
        uint8_t flags = 0;
        for (int bit = 0; bit < 8 && i < n; bit++) {
            uint32_t best = 0, bdist = 0;
            for (uint32_t dist = 1; dist <= (i < 2047 ? i : 2047); dist++) {
                uint32_t m = 0;
                while (m < 34 && i + m < n && d[i + m] == d[i + m - dist]) m++;
                if (m > best) {
                    best = m;
                    bdist = dist;
                    if (m == 34) break;
                }
            }
            if (best >= 3) {
                out[o++] = (uint8_t)(bdist << 5 | (best - 3));
                out[o++] = (uint8_t)(bdist >> 3);
                i += best;
            } else {
                flags |= (uint8_t)(1 << bit);
                out[o++] = d[i++];
            }
        }
        out[fpos] = flags;
    }
    return o;
}

/* OPTTIM.BIN's last two pictures (the pad screens of the US set, the one
 * RESPeCt shows) as the USA code reads them: the PAL disc keeps each alone
 * (38 sectors); the USA one has each with a strip of its own last 66
 * columns for the next texture page (46 sectors). Made so from the disc's:
 * b grows from 1572 sectors to 1588. */
#define PAD_FIRST 1496u                                /* the first pad screen's sector on both */
#define PAD_PAL 38u
#define PAD_USA 46u
static int usa_layout(uint8_t **b, uint32_t *n) {
    if (*n != (PAD_FIRST + 2 * PAD_PAL) * 2048u) return 0;
    uint8_t *out = calloc(1, (PAD_FIRST + 2 * PAD_USA) * 2048u);
    if (!out) return 0;
    memcpy(out, *b, PAD_FIRST * 2048u);
    for (uint32_t k = 0; k < 2; k++) {
        const uint8_t *part = *b + (PAD_FIRST + k * PAD_PAL) * 2048u, *tim = part + 8;
        uint32_t cl = rd32(tim + 8), w = rd16(tim + 8 + cl + 8), h = rd16(tim + 8 + cl + 10);
        uint32_t tl = 8 + cl + rd32(tim + 8 + cl);
        if (rd32(part) != 1 || rd32(part + 4) != 8 || rd32(tim) != 0x10 || w * 2 < 320 || 12 + tl + 8 + cl + 12 + 66 * h > PAD_USA * 2048u) {
            free(out);
            return 0;
        }
        uint8_t *o = out + (PAD_FIRST + k * PAD_USA) * 2048u, *s = o + 12 + tl;
        wr32(o, 2);
        wr32(o + 4, 12);
        wr32(o + 8, 12 + tl);
        memcpy(o + 12, tim, tl);
        memcpy(s, tim, 8 + cl);                        /* the strip: the same header and palette, */
        s += 8 + cl;
        wr32(s, 12 + 66 * h);                          /* its texels at 832,256: the picture's columns 254-319 */
        wr16(s + 4, 832); wr16(s + 6, 256); wr16(s + 8, 33); wr16(s + 10, (uint16_t)h);
        for (uint32_t y = 0; y < h; y++) memcpy(s + 12 + 66 * y, tim + 8 + cl + 12 + (size_t)y * w * 2 + 254, 66);
    }
    free(*b);
    *b = out;
    *n = (PAD_FIRST + 2 * PAD_USA) * 2048u;
    return 1;
}

/* The translation's letters (OPTTIM's first font's rows) put in the other
 * fonts of OPTTIM.BIN or TITTIM.BIN (b, n bytes): a packed one, packed
 * again where it was, if it still ends in the sector it ended in and only
 * over its zeros after it. */
static void put_letters(const char *name, uint8_t *b, uint32_t n, const uint8_t *letters) {
    if (!strcmp(name, "OPTTIM.BIN") && n >= opttim_fonts[2] + ES_ROWS_TO * 128)
        for (int k = 1; k < 3; k++) memcpy(b + opttim_fonts[k] + ES_ROWS_FROM * 128, letters, ES_ROWS_BYTES);
    if (strcmp(name, "TITTIM.BIN")) return;
    static uint8_t font[FONT_TIM], packed[FONT_TIM + FONT_TIM / 8 + 5];
    for (size_t k = 0; k < sizeof tittim_fonts / sizeof *tittim_fonts; k++) {
        uint32_t at = tittim_fonts[k], used = lz_unpack(b, n, at, font, FONT_TIM);
        if (!used) continue;
        memcpy(font + FONT_HEAD + ES_ROWS_FROM * 128, letters, ES_ROWS_BYTES);
        uint32_t len = lz_pack(font, FONT_TIM, packed), room = ((at + used + 2047) & ~2047u) - at;
        int clear = len <= room && at + len <= n;
        for (uint32_t i = at + used; clear && i < at + len; i++) clear = !b[i];
        if (clear) memcpy(b + at, packed, len);
    }
}

/* A Spanish font cell with its accent dropped, as a font cell. */
static uint16_t plain_glyph(uint16_t g) {
    static const char accents[] = "AaIiOoUu?!Nn" "eEe" "oa\"\"Uu" "OoUuUuCc";   /* cells 87..114 */
    if (g < 87 || g > 114) return g;
    char c = accents[g - 87];
    return c >= 'A' && c <= 'Z' ? (uint16_t)(29 + c - 'A') : c >= 'a' && c <= 'z' ? (uint16_t)(61 + c - 'a') :
           c == '?' ? 27 : c == '!' ? 26 : 25;
}

/* A Spanish font cell as the USA small font's code (ASCII - 0x20), accents dropped. */
static uint8_t narrow_code(uint8_t g) {
    static const char accents[] = "AaIiOoUu?!Nn" "eEe" "oa\"\"Uu" "OoUuUuCc";   /* cells 87..114 */
    char c = ' ';
    if (g >= 87 && g <= 114) c = accents[g - 87];
    else if (g == 120) c = '"';
    else if (g == 60 || g == 121 || g == 122) c = '.';
    else if (g < 128 && es_glyph[g][0] && !es_glyph[g][1] && es_glyph[g][0] != '{') c = es_glyph[g][0];
    return (uint8_t)(c - 0x20);
}


static void put_name(FILE *f, const uint8_t *t, uint32_t tsize, uint32_t o) {
    char line[512];
    size_t n = 0;
    line[0] = 0;
    for (; o + 1 < tsize && n < sizeof line - 32; o += 2) {
        uint16_t c = rd16(t + o), next = o + 3 < tsize ? rd16(t + o + 2) : 0xFFFF;
        if (c == 0xFFFF) break;
        if (c == 0xFFFE) n += (size_t)snprintf(line + n, sizeof line - n, "%s", next == 0xFFFF ? "{n}" : "\n");
        else if (c == 0 && (next == 0xFFFE || next == 0xFFFF)) n += (size_t)snprintf(line + n, sizeof line - n, "{sp}");
        else if (c < 128) n += (size_t)snprintf(line + n, sizeof line - n, "%s", es_glyph[c]);
        else if (c >> 8 == 0xFC) n += (size_t)snprintf(line + n, sizeof line - n, "{color %u}", c & 0xFF);
        else if (c == 0xFF00) n += (size_t)snprintf(line + n, sizeof line - n, "{more}");
        else n += (size_t)snprintf(line + n, sizeof line - n, "{x%04X}", c);
    }
    char *s = line, *e = line + strlen(line);   /* the padding spaces off both ends */
    while (*s == ' ') s++;
    while (e > s && e[-1] == ' ') e--;
    fprintf(f, "%.*s\n", (int)(e - s), s);
}

/* Writes the mod into out_dir (made if needed); 1, or 0 and why. */
int pal_spanish_build(const char *disc_path, const char *out_dir, char *why, size_t wn) {
    Disc d;
    int ok = 0;
    uint8_t *test = NULL;
    if (!pal_disc_open(&d, disc_path, "SLES_027.32", "Spanish (SLES-02732)", why, wn)) goto done;
    uint32_t tsize;
    test = pal_disc_read(&d, "TEST.BIN", &tsize);
    if (!test || tsize < PAL_NAME_PTRS + 112 * 4) { snprintf(why, wn, "couldn't read TEST.BIN"); goto done; }
    {   /* the translated disc's, not the English PAL one's */
        uint64_t h = 0xCBF29CE484222325ull;
        for (uint32_t k = 0; k < tsize; k++) h = (h ^ test[k]) * 0x100000001B3ull;
        if (h != 0x4DAF01E260EF3EA0ull) {
            snprintf(why, wn, "this PAL disc doesn't have the Tio Victor Spanish translation (v1.0.1) applied");
            goto done;
        }
    }
    char path[1100];
    uint8_t letters[ES_ROWS_BYTES];
    {
        uint32_t n;
        uint8_t *b = pal_disc_read(&d, "OPTTIM.BIN", &n);
        int ok_font = b && n >= opttim_fonts[2] + ES_ROWS_TO * 128;
        if (ok_font) memcpy(letters, b + opttim_fonts[0] + ES_ROWS_FROM * 128, ES_ROWS_BYTES);
        free(b);
        if (!ok_font) { snprintf(why, wn, "couldn't read OPTTIM.BIN"); goto done; }
    }
    for (size_t i = 0; i < sizeof data_files / sizeof *data_files; i++) {
        uint32_t n;
        uint8_t *b = pal_disc_read(&d, data_files[i], &n);
        /* the title screen's pictures: four sets; the PAL release shows the
         * second (the translated words are there), the USA one the last */
        if (b && !strcmp(data_files[i], "TITTIM.BIN") && n >= 0xD7000 + 0x34800) memcpy(b + 0xD7000, b + 0x6D800, 0x34800);
        if (b) put_letters(data_files[i], b, n, letters);
        int ok_layout = !b || strcmp(data_files[i], "OPTTIM.BIN") || usa_layout(&b, &n);
        snprintf(path, sizeof path, "%s/%s", out_dir, data_files[i]);
        int w = b && ok_layout && pal_write(path, b, n);
        free(b);
        if (!w) { snprintf(why, wn, "couldn't copy %s", data_files[i]); goto done; }
    }
    snprintf(path, sizeof path, "%s/text/GAME.txt", out_dir);
    FILE *f = pal_create(path);
    if (!f) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# Item names, from the Spanish disc's TEST.BIN, in the USA order.\n");
    for (size_t i = 0; i < sizeof entry_slot / sizeof *entry_slot; i++) {
        uint32_t o = rd32(test + PAL_NAME_PTRS + 4 * entry_slot[i][1]) - PAL_TEST_BASE;
        fprintf(f, "@%d\n", entry_slot[i][0]);
        if (o < tsize) put_name(f, test, tsize, o); else fprintf(f, "\n");
    }
    fclose(f);
    {   /* the menus' strings */
        uint32_t osize, ssize, tlsize;
        uint8_t *opt = pal_disc_read(&d, "OPTION.BIN", &osize), *score = pal_disc_read(&d, "SCORE.BIN", &ssize),
                *title = pal_disc_read(&d, "TITLE.BIN", &tlsize);
        snprintf(path, sizeof path, "%s/text/SCREENS.txt", out_dir);
        f = opt ? fopen(path, "wb") : NULL;
        if (!f || !score || !title) { if (f) fclose(f); free(opt); free(score); free(title); snprintf(why, wn, "couldn't write %s", path); goto done; }
        fprintf(f, "# The menus' strings from the Spanish disc: @address (USA), then the bytes the game reads.\n");
        for (size_t i = 0; i < sizeof screens / sizeof *screens; i++) {
            const char *fn = screens[i].file;
            int is_opt = !strcmp(fn, "OPTION.BIN"), is_score = !strcmp(fn, "SCORE.BIN"), is_title = !strcmp(fn, "TITLE.BIN");
            const uint8_t *b = is_opt ? opt : is_score ? score : is_title ? title : test;
            uint32_t n = is_opt ? osize : is_score ? ssize : is_title ? tlsize : tsize;
            uint32_t o = screens[i].es - (is_opt ? PAL_OPTION_BASE : PAL_TEST_BASE), e = o;   /* (SCORE and TITLE load where TEST does) */
            if (o >= n) continue;
            fprintf(f, "@%08X\n", screens[i].usa);
            if (screens[i].kind == 'b') { fprintf(f, "0000ffff\n"); continue; }
            if (screens[i].kind == 'n' || screens[i].kind == 't') {
                while (e < n && b[e] != 0xFF) e++;
                for (uint32_t k = o; k < e; k++) {
                    uint8_t c = b[k];
                    if (c < 0xF0 && screens[i].kind == 'n') c = narrow_code(c);
                    fprintf(f, "%02x", c);
                }
                fprintf(f, "ff\n");
            } else {
                while (e + 1 < n && rd16(b + e) != 0xFFFF) e += 2;
                for (uint32_t k = o; k + 1 < e + 2 && k + 1 < n; k += 2) {
                    uint16_t c = rd16(b + k);
                    if (screens[i].kind == 'a') c = plain_glyph(c);
                    fprintf(f, "%02x%02x", c & 0xFF, c >> 8);
                }
                fprintf(f, "\n");
            }
        }
        for (size_t i = 0; i < sizeof own_words / sizeof *own_words; i++)
            fprintf(f, "@%08X\n%sff\n", (unsigned)own_words[i].usa, own_words[i].hex);
        fclose(f);
        free(opt);
        free(score);
        free(title);
    }
    snprintf(path, sizeof path, "%s/text/UI.txt", out_dir);   /* the inventory's own labels: RESPeCt's words (the disc has none) */
    f = fopen(path, "wb");
    if (!f) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# The inventory's labels, in RESPeCt's own Spanish (the Spanish disc's are in a packed file).\n"
               "@RETURN\n{color 2}Volver{color 0}\n@NO_ITEM\nVAC\xC3\x8DO\n@FULLY_LOADED\nYa est\xC3\xA1 cargada.\n");
    fclose(f);
    snprintf(path, sizeof path, "%s/text/CHARS.txt", out_dir);
    f = fopen(path, "wb");
    if (!f) { snprintf(why, wn, "couldn't write %s", path); goto done; }
    fprintf(f, "# The Spanish font's letters (they sit where the USA font has German and French ones).\n");
    for (size_t i = 0; i < sizeof es_chars / sizeof *es_chars; i++) fprintf(f, "%s %d\n", es_chars[i].ch, es_chars[i].g);
    fclose(f);
    ok = pal_bundle_apply(3, "RT_ES_BUNDLE", &d, out_dir, why, wn);   /* RESPeCt's own additions (res/espanol.bin) */
done:
    free(test);
    pal_disc_close(&d);
    return ok;
}

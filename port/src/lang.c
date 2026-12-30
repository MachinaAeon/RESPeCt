/* RESPeCt's own menus and messages, translated.
 *
 * The program's words are in English where they're used; tr() gives them in
 * the language in use, from a table a language (lang_es.inc, _fr, _pt, _pl, _ru: UTF-8). What
 * isn't in it stays English. The language follows the game's own text
 * (a disc with a translation, or a language mod) unless
 * "language" in resurv.ini (Display > Language) says which. */
#include "lang.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "disc_eur.h"

int modfs_spanish(void);                             /* mods/modfs_texts.inc: that language's mod is in use */
int modfs_french(void);
int modfs_portuguese(void);

const char *const g_lang_keys[LANG_COUNT] = {"auto", "english", "spanish", "french", "portuguese", "polish", "russian"};

typedef struct { const char *en, *to; } Word;
static const Word es[] = {
#include "lang_es.inc"
};
static const Word fr[] = {
#include "lang_fr.inc"
};
static const Word pt[] = {
#include "lang_pt.inc"
};
static const Word pl[] = {
#include "lang_pl.inc"
};
static const Word ru[] = {
#include "lang_ru.inc"
};
#define N(t) ((int)(sizeof t / sizeof t[0]))
#define SLOTS 2048                                   /* (a power of two, well over the words) */
_Static_assert(N(es) < SLOTS / 2 && N(fr) < SLOTS / 2 && N(pt) < SLOTS / 2 && N(pl) < SLOTS / 2 && N(ru) < SLOTS / 2, "lang.c: SLOTS too small");
static struct { const Word *w; int n; int ready; uint16_t slot[SLOTS]; } table[LANG_COUNT] = {   /* slot: a word's place + 1 */
    [LANG_ES] = {es, N(es), 0, {0}}, [LANG_FR] = {fr, N(fr), 0, {0}}, [LANG_PT] = {pt, N(pt), 0, {0}},
    [LANG_PL] = {pl, N(pl), 0, {0}}, [LANG_RU] = {ru, N(ru), 0, {0}},
};

static uint32_t hash(const char *s) {
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (unsigned char)*s++) * 16777619u;
    return h ^ h >> 15;
}

int lang_from_key(const char *key) {
    for (int i = 0; i < LANG_COUNT; i++) if (!strcmp(key, g_lang_keys[i])) return i;
    return LANG_AUTO;
}
int lang_now(void) {
    if (g_cfg.language != LANG_AUTO) return g_cfg.language;
    if (modfs_french()) return LANG_FR;
    if (modfs_portuguese()) return LANG_PT;
    if (modfs_spanish()) return LANG_ES;
    switch (eur_disc_translation()) {
    case EUR_SPANISH: return LANG_ES;
    case EUR_POLISH: return LANG_PL;
    case EUR_RUSSIAN: return LANG_RU;
    }
    return LANG_EN;
}
const char *lang_name(int lang) {
    static const char *const names[LANG_COUNT] = {"Automatic", "English", "Español", "Français", "Português", "Polski", "Русский"};
    return names[lang >= 0 && lang < LANG_COUNT ? lang : 0];
}

const char *tr(const char *s) {
    if (!s || !*s) return s;
    int l = lang_now();
    const Word *w = table[l].w;
    uint16_t *slot = table[l].slot;
    if (!w) return s;
    if (!table[l].ready) {
        for (int i = 0; i < table[l].n; i++) {
            uint32_t h = hash(w[i].en) & (SLOTS - 1);
            while (slot[h]) h = (h + 1) & (SLOTS - 1);
            slot[h] = (uint16_t)(i + 1);
        }
        table[l].ready = 1;
    }
    for (uint32_t h = hash(s) & (SLOTS - 1); slot[h]; h = (h + 1) & (SLOTS - 1))
        if (!strcmp(w[slot[h] - 1].en, s)) return w[slot[h] - 1].to;
    return s;
}

/* Capitals: plain letters, Latin-1's accented ones (UTF-8 C3 A0..BE),
 * Polish and Russian ones. */
void tr_upper(char *out, size_t n, const char *s) {
    snprintf(out, n, "%s", tr(s));
    for (unsigned char *q = (unsigned char *)out; *q; q++) {
        if (*q >= 'a' && *q <= 'z') *q -= 32;
        else if (*q == 0xC3 && q[1] >= 0xA0 && q[1] <= 0xBE && q[1] != 0xB7) { q[1] -= 32; q++; }
        else if ((*q == 0xC4 && (q[1] == 0x85 || q[1] == 0x87 || q[1] == 0x99)) || (*q == 0xC5 && (q[1] == 0x82 || q[1] == 0x84 || q[1] == 0x9B || q[1] == 0xBA || q[1] == 0xBC))) { q[1]--; q++; }
        else if (*q == 0xD0 && q[1] >= 0xB0) { q[1] -= 32; q++; }
        else if (*q == 0xD1 && q[1] >= 0x80 && q[1] <= 0x8F) { *q++ = 0xD0; *q += 32; }
        else if (*q == 0xD1 && q[1] == 0x91) { *q++ = 0xD0; *q = 0x81; }
        else if (*q >= 0xC0) while ((q[1] & 0xC0) == 0x80) q++;
    }
}

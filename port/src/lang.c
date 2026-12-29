/* RESPeCt's own menus and messages, translated.
 *
 * The program's words are in English where they're used; tr() gives them in
 * the language in use, from a table a language (lang_es.inc: UTF-8). What
 * isn't in it stays English. The language follows the game's own text
 * (a disc with the Spanish translation, or the Spanish mod) unless
 * "language" in resurv.ini (Display > Language) says which. */
#include "lang.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "disc_eur.h"

int modfs_spanish(void);                             /* mods/modfs.c: the Spanish mod is in use */

const char *const g_lang_keys[LANG_COUNT] = {"auto", "english", "spanish"};

typedef struct { const char *en, *to; } Word;
static const Word es[] = {
#include "lang_es.inc"
};
#define NES ((int)(sizeof es / sizeof es[0]))
#define SLOTS 2048                                   /* (a power of two, well over the words) */
_Static_assert(sizeof es / sizeof es[0] < SLOTS / 2, "lang.c: SLOTS too small");
static uint16_t slot[SLOTS];                         /* a word's place + 1 */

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
    return eur_disc_spanish() || modfs_spanish() ? LANG_ES : LANG_EN;
}
const char *lang_name(int lang) {
    return lang == LANG_EN ? "English" : lang == LANG_ES ? "Espa\xC3\xB1ol" : "Automatic";
}

const char *tr(const char *s) {
    static int ready;
    if (!s || !*s || lang_now() != LANG_ES) return s;
    if (!ready) {
        for (int i = 0; i < NES; i++) {
            uint32_t h = hash(es[i].en) & (SLOTS - 1);
            while (slot[h]) h = (h + 1) & (SLOTS - 1);
            slot[h] = (uint16_t)(i + 1);
        }
        ready = 1;
    }
    for (uint32_t h = hash(s) & (SLOTS - 1); slot[h]; h = (h + 1) & (SLOTS - 1))
        if (!strcmp(es[slot[h] - 1].en, s)) return es[slot[h] - 1].to;
    return s;
}

/* Capitals: plain letters, and Latin-1's accented ones (UTF-8 C3 A0..BE). */
void tr_upper(char *out, size_t n, const char *s) {
    snprintf(out, n, "%s", tr(s));
    for (unsigned char *q = (unsigned char *)out; *q; q++) {
        if (*q >= 'a' && *q <= 'z') *q -= 32;
        else if (*q == 0xC3 && q[1] >= 0xA0 && q[1] <= 0xBE && q[1] != 0xB7) { q[1] -= 32; q++; }
    }
}

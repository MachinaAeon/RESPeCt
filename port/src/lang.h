/* RESPeCt's own menus and messages in the game's language: see lang.c. */
#ifndef LANG_H
#define LANG_H
#include <stddef.h>
enum { LANG_AUTO, LANG_EN, LANG_ES, LANG_FR, LANG_PT, LANG_PL, LANG_RU, LANG_COUNT };
extern const char *const g_lang_keys[LANG_COUNT];    /* as resurv.ini has them */
int lang_from_key(const char *key);                  /* LANG_AUTO if it isn't one */
int lang_now(void);                                  /* the one in use: not LANG_AUTO */
const char *lang_name(int lang);                     /* for the settings ("Automatic" in English) */
const char *tr(const char *s);                       /* s in the language in use, s itself if there's nothing for it */
void tr_upper(char *out, size_t n, const char *s);   /* that, in capitals */
#endif

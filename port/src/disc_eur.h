/* The European disc, laid out as the USA one: see disc_eur.c. */
#ifndef DISC_EUR_H
#define DISC_EUR_H
#include <stddef.h>
#include <stdint.h>

typedef int (*EurReader)(uint32_t lba, uint8_t out[2352]);
int eur_disc_layout(EurReader read, const char *boot, char *err, size_t n);   /* 1: done; 0 and why */
enum { EUR_ENGLISH, EUR_SPANISH, EUR_POLISH, EUR_RUSSIAN, EUR_OTHER };
int eur_disc_translation(void);                              /* whose words are on it (EUR_OTHER: letters the port doesn't know) */
int eur_disc_spanish(void);                                  /* with the Spanish translation on it */
int eur_disc_on(void);                                       /* the disc in use is one */
int eur_disc_sector_at(uint32_t lba, uint8_t out[2352]);     /* a sector, by the USA disc's place */
const char *eur_disc_texts(size_t *n);                       /* its texts longer than their places (as text/SCREENS.txt), or NULL */
void eur_disc_close(void);

#endif

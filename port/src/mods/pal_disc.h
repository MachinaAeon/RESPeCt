/* The player's PAL disc, for the language builders (pal_spanish.c,
 * pal_french.c): a .bin (or the .cue naming it) or a .chd, and the files
 * on it. */
#ifndef PAL_DISC_H
#define PAL_DISC_H
#include <stdint.h>
#include <stdio.h>

#define PAL_TEST_BASE 0x8006C108u   /* where the PAL TEST.BIN (and SCORE.BIN, TITLE.BIN) loads: 16 bytes below the USA one */

typedef struct { char name[64]; uint32_t lba, size; } DFile;
typedef struct {
    FILE *f;                                     /* a .bin */
    struct _chd_file *chd;                       /* or a .chd: its hunks of CD frames */
    uint8_t *hunk;
    uint32_t per_hunk, cached;
    DFile *files;
    int n, cap;
} Disc;

/* Opens the image and lists its files; 0 and why if it can't, or if it
 * isn't the disc whose boot file is `boot` (SLES_027.32, say). */
int pal_disc_open(Disc *d, const char *path, const char *boot, const char *disc_name, char *why, size_t wn);
void pal_disc_close(Disc *d);
int pal_disc_sector(Disc *d, uint32_t lba, uint8_t out[2352]);   /* a sector's 2352 bytes */
const DFile *pal_disc_file(const Disc *d, const char *name);
uint8_t *pal_disc_read(Disc *d, const char *name, uint32_t *size);   /* a whole file (malloc'd; 4 bytes of 0xFF after it) */
FILE *pal_create(const char *path);                                   /* the folders on the way made */
int pal_write(const char *path, const void *data, size_t n);         /* a whole file, so; 1 if written */
int pal_write_png(const char *path, const uint8_t *rgba, uint32_t w, uint32_t h);   /* an RGBA picture, as a PNG */

static inline uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void wr32(uint8_t *p, uint32_t v) { wr16(p, (uint16_t)v); wr16(p + 2, (uint16_t)(v >> 16)); }

#endif

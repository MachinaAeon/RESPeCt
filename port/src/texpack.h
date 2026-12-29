/* HD texture packs (texpack.c). */
#ifndef TEXPACK_H
#define TEXPACK_H

#include <stddef.h>
#include <stdint.h>

typedef struct HdImg {
    int w, h; uint32_t *px;                  /* RGBA, 8 bits each */
    uint32_t gpu_off, gpu_gen;               /* where render_gpu.c keeps it on the card, and for which upload round */
} HdImg;
unsigned texpack_generation(void);           /* changes whenever an image is freed */

struct RPrim;
int texpack_open(const char *dir);                        /* a pack folder: 1 if it has images */
int texpack_open_listing(const char *list, const char *dir);
void texpack_add_folder(const char *dir);                  /* a mod's textures/: over the open pack (modfs.c) */
int texpack_loaded(void);
void texpack_no_gap_fill(int x, int y, int w, int h);      /* pictures of uploads there: never gap-filled (the files' pages) */
void texpack_add_image(uint32_t hash, uint32_t pal, int w, int h, uint32_t *px);   /* a mod's picture (modfs.c) */
/* A mod's picture can be drawn through palettes it wasn't made for (ones the
 * game sets as it plays). Each palette it was made through: the image it
 * has (base_key), and whether that palette goes with the disc's original
 * indices (orig) or the uploaded ones; both tw x th. */
typedef struct { uint32_t base_key; int orig; uint16_t pal[256]; } RecolourPal;
void texpack_add_recolour(uint32_t hash, int colors, int tw, int th, const uint8_t *ni, const uint8_t *ni_orig, int npal, const RecolourPal *pals);
void texpack_upload(int x, int y, int w, int h);          /* VRAM written by the CPU */
void texpack_fill(int x, int y, int w, int h);
void texpack_copy(int sx, int sy, int dx, int dy, int w, int h);
void texpack_frame(void);
void texpack_log_pops(void);                     /* what came in late since the last time, if anything did */                                 /* nothing queued for drawing */
void texpack_wait(void);
void texpack_reload(void);
extern int g_hd_textures;                                 /* setting */
extern size_t g_hd_budget;

#endif

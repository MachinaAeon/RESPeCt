/* The Linux version's lettering, by stb_truetype: what main_sdl.c used of
 * SDL2_ttf (a Steam Deck and other systems come without that library). A
 * size is the em's height in pixels; a surface is ARGB, in the colour. */
#ifndef SDL_TEXT_H
#define SDL_TEXT_H
#include <SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb/stb_truetype.h"
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

typedef struct { stbtt_fontinfo f; uint8_t *data; float scale; int ascent, height; } TextFont;

static TextFont *text_font_of(uint8_t *data, int px) {      /* (takes data) */
    TextFont *t = data ? calloc(1, sizeof *t) : NULL;
    int at = data ? stbtt_GetFontOffsetForIndex(data, 0) : -1, a, d, g;
    if (!t || at < 0 || !stbtt_InitFont(&t->f, data, at)) { free(t); free(data); return NULL; }
    t->data = data;
    t->scale = stbtt_ScaleForMappingEmToPixels(&t->f, (float)px);
    stbtt_GetFontVMetrics(&t->f, &a, &d, &g);
    t->ascent = (int)ceilf((float)a * t->scale);
    t->height = t->ascent - (int)floorf((float)d * t->scale) + 1;
    return t;
}
static TextFont *text_font_open(const char *path, int px) {
    size_t n = 0;
    uint8_t *file = SDL_LoadFile(path, &n), *d = file && n > 12 ? malloc(n) : NULL;
    if (d) memcpy(d, file, n);
    SDL_free(file);
    return text_font_of(d, px);
}
static TextFont *text_font_open_mem(const void *p, size_t n, int px) {
    uint8_t *d = malloc(n);
    if (d) memcpy(d, p, n);
    return text_font_of(d, px);
}
/* the next character of a UTF-8 text; what isn't one: itself */
static int text_next(const char **s) {
    const uint8_t *p = (const uint8_t *)*s;
    int c = *p, n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0, v = n == 3 ? c & 7 : n == 2 ? c & 15 : n ? c & 31 : c;
    for (int i = 1; i <= n; i++) { if ((p[i] & 0xC0) != 0x80) { *s += 1; return c; } v = v << 6 | (p[i] & 63); }
    *s += n + 1;
    return v;
}
/* n bytes of a line: its width, and drawn into argb if there's one */
static int text_line(const TextFont *t, const char *s, size_t n, uint32_t *argb, int w, int h, int top, uint32_t rgb) {
    const char *end = s + n;
    float x = 0;
    int last = 0, right = 0;
    while (s < end && *s) {
        int g = stbtt_FindGlyphIndex(&t->f, text_next(&s)), adv, lsb, x0, y0, x1, y1;
        if (last) x += (float)stbtt_GetGlyphKernAdvance(&t->f, last, g) * t->scale;
        last = g;
        stbtt_GetGlyphHMetrics(&t->f, g, &adv, &lsb);
        float sub = x - floorf(x);
        int ix = (int)floorf(x);
        stbtt_GetGlyphBitmapBoxSubpixel(&t->f, g, t->scale, t->scale, sub, 0, &x0, &y0, &x1, &y1);
        int gw = x1 - x0, gh = y1 - y0;
        if (ix + x1 > right) right = ix + x1;
        if (argb && gw > 0 && gh > 0) {
            uint8_t *a = calloc(1, (size_t)gw * (size_t)gh);
            if (a) stbtt_MakeGlyphBitmapSubpixel(&t->f, a, gw, gh, gw, t->scale, t->scale, sub, 0, g);
            for (int j = 0; a && j < gh; j++)
                for (int i = 0; i < gw; i++) {
                    int px = ix + x0 + i, py = top + t->ascent + y0 + j;
                    if (px < 0 || px >= w || py < 0 || py >= h || !a[j * gw + i]) continue;
                    uint32_t *o = argb + (size_t)py * (size_t)w + px, was = *o >> 24, now = a[j * gw + i];
                    *o = rgb | (was + now - was * now / 255) << 24;
                }
            free(a);
        }
        x += (float)adv * t->scale;
    }
    int adv = (int)ceilf(x);
    return adv > right ? adv : right;
}
static int text_size(const TextFont *t, const char *s, int *w, int *h) {
    if (w) *w = t ? text_line(t, s, strlen(s), NULL, 0, 0, 0, 0) : 0;
    if (h) *h = t ? t->height : 0;
    return t ? 0 : -1;
}
/* in lines no wider than wrap (0: one line), broken at spaces */
static SDL_Surface *text_draw(const TextFont *t, const char *s, SDL_Color c, int wrap) {
    enum { LINES = 128 };
    size_t from[LINES], len[LINES], all = strlen(s), at = 0;
    int n = 0, w = 1;
    if (!t || !all) return NULL;
    while (at < all && n < LINES) {
        size_t e = at, good = 0;
        if (!wrap) e = all;
        else for (;;) {                          /* word by word */
            size_t q = e;
            while (q < all && s[q] == ' ') q++;
            while (q < all && s[q] != ' ' && s[q] != '\n') q++;
            if (good && text_line(t, s + at, q - at, NULL, 0, 0, 0, 0) > wrap) break;
            e = good = q;
            if (q >= all || s[q] == '\n') break;
        }
        if (wrap && e == at && s[e] != '\n') e++;
        from[n] = at; len[n] = e - at;
        int lw = text_line(t, s + at, e - at, NULL, 0, 0, 0, 0);
        if (lw > w) w = lw;
        n++;
        at = e;
        if (wrap) { if (at < all && s[at] == '\n') at++; else while (at < all && s[at] == ' ') at++; }
    }
    int h = t->height * n;
    SDL_Surface *o = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    uint32_t *px = o ? calloc((size_t)w * (size_t)h, 4) : NULL, rgb = (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b;
    if (!px) { SDL_FreeSurface(o); return NULL; }
    for (int i = 0; i < w * h; i++) px[i] = rgb;
    for (int i = 0; i < n; i++) text_line(t, s + from[i], len[i], px, w, h, i * t->height, rgb);
    for (int y = 0; y < h; y++) memcpy((uint8_t *)o->pixels + (size_t)y * (size_t)o->pitch, px + (size_t)y * (size_t)w, (size_t)w * 4);
    free(px);
    SDL_SetSurfaceBlendMode(o, SDL_BLENDMODE_BLEND);
    return o;
}
#endif

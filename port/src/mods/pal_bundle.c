/* A language mod's files of RESPeCt's own, put onto the ones a builder made
 * from the player's disc (pal_portuguese.c, pal_spanish.c). The bundle is a
 * resource of the exe (res/<language>.bin, made by tools/lang_bundle.py), or a file
 * named by an environment variable (testing). After its header ('RBN1',
 * its size unpacked), zlib-packed, entries:
 *
 *   T path data               a file of the mod's own
 *   P path src size runs      a file with runs of bytes changed: src is
 *                             "disc:NAME" (a file of the disc) or "mod:PATH"
 *                             (one the builder wrote); size, the new one's
 *   I path src crc w h runs   a picture: the TIM in the disc file src whose
 *                             pixels have that crc32, through its first
 *                             palette (opaque, as the extract writes it),
 *                             with runs of RGBA pixels changed; a PNG
 *
 * Names: a u16 length then the bytes. Numbers: u32. Runs: their count, then
 * each its start, its length (in bytes, or pixels) and that data. */
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "miniz.h"
#include "pal_bundle.h"

static uint8_t *load_file(const char *path, uint32_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = sz > 0 ? malloc((size_t)sz) : NULL;
    if (d && fread(d, 1, (size_t)sz, f) != (size_t)sz) { free(d); d = NULL; }
    fclose(f);
    *n = d ? (uint32_t)sz : 0;
    return d;
}

#ifndef _WIN32                                       /* (elsewhere: built in, as respect.rc has them) */
__asm__(".section .rodata\n.balign 16\n"
        "respect_bundle2:\n.incbin \"res/portugues.bin\"\nrespect_bundle2_end:\n.balign 16\n"
        "respect_bundle3:\n.incbin \"res/espanol.bin\"\nrespect_bundle3_end:\n.previous\n");
extern const uint8_t respect_bundle2[], respect_bundle2_end[], respect_bundle3[], respect_bundle3_end[];
#endif

/* The bundle unpacked (malloc'd), or NULL. */
static uint8_t *bundle_load(int resource, const char *env, uint32_t *n) {
    uint32_t sn = 0;
    uint8_t *file = getenv(env) ? load_file(getenv(env), &sn) : NULL;
    const uint8_t *src = file;
#ifdef _WIN32
    if (!src) {
        HRSRC r = FindResourceA(NULL, MAKEINTRESOURCEA(resource), MAKEINTRESOURCEA(10));   /* RT_RCDATA */
        HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
        if (g) { src = LockResource(g); sn = SizeofResource(NULL, r); }
    }
#else
    if (!src) {
        src = resource == 2 ? respect_bundle2 : respect_bundle3;
        sn = (uint32_t)(resource == 2 ? respect_bundle2_end - respect_bundle2 : respect_bundle3_end - respect_bundle3);
    }
#endif
    uint8_t *out = NULL;
    if (src && sn > 8 && !memcmp(src, "RBN1", 4)) {
        mz_ulong size = rd32(src + 4);
        out = malloc(size ? size : 1);
        if (out && mz_uncompress(out, &size, src + 8, sn - 8) != MZ_OK) { free(out); out = NULL; }
        *n = (uint32_t)size;
    }
    free(file);
    return out;
}

typedef struct { const uint8_t *p, *end; int bad; } Cur;
static uint32_t u32(Cur *c) {
    if (c->end - c->p < 4) { c->bad = 1; return 0; }
    c->p += 4;
    return rd32(c->p - 4);
}
static const uint8_t *bytes(Cur *c, uint64_t n) {
    if ((uint64_t)(c->end - c->p) < n) { c->bad = 1; return NULL; }
    c->p += n;
    return c->p - n;
}
static void str(Cur *c, char *out, size_t on) {
    const uint8_t *s = NULL;
    uint32_t n = c->end - c->p >= 2 ? rd16(c->p) : 0xFFFF;
    if (n < on) { c->p += 2; s = bytes(c, n); }
    if (!s) { c->bad = 1; n = 0; }
    else memcpy(out, s, n);
    out[n] = 0;
}

/* Runs onto out (n units of unit bytes). */
static int apply_runs(Cur *c, uint8_t *out, uint32_t n, uint32_t unit) {
    uint32_t k = u32(c);
    for (uint32_t i = 0; i < k && !c->bad; i++) {
        uint32_t s = u32(c), cnt = u32(c);
        const uint8_t *b = bytes(c, (uint64_t)cnt * unit);
        if (!b || s > n || cnt > n - s) return 0;
        memcpy(out + (size_t)s * unit, b, (size_t)cnt * unit);
    }
    return !c->bad;
}

/* The TIM in d whose pixel data has crc, as RGBA through its first palette;
 * clear: colour 0 see-through (as PICTURES are extracted; FONT opaque). */
static uint8_t *tim_rgba(const uint8_t *d, uint32_t n, uint32_t crc, uint32_t w, uint32_t h, int clear) {
    for (uint32_t p = 0; p + 20 <= n; p += 4) {
        uint32_t fl = rd32(d + p + 4), q = p + 8;
        if (rd32(d + p) != 0x10 || (fl & ~0xBu) || (fl & 3) == 3) continue;
        uint32_t bpp = (uint32_t[]){4, 8, 16}[fl & 3];
        const uint8_t *clut = fl & 8 ? d + q + 12 : NULL;
        if (clut) q += rd32(d + q);
        if (q > n - 12 || (bpp < 16 && !clut)) continue;
        uint32_t ww = rd16(d + q + 8), len = ww * 2 * h;
        if (ww * 16 / bpp != w || rd16(d + q + 10) != h || len > n - q - 12) continue;
        const uint8_t *px = d + q + 12;
        if ((uint32_t)mz_crc32(0, px, len) != crc) continue;
        uint8_t *o = malloc((size_t)w * h * 4);
        for (uint32_t k = 0; o && k < w * h; k++) {
            uint32_t v = bpp == 16 ? rd16(px + 2 * k) : bpp == 8 ? rd16(clut + 2 * px[k]) : rd16(clut + 2 * ((px[k / 2] >> (k & 1) * 4) & 15));
            for (int ch = 0; ch < 3; ch++) {
                uint32_t c5 = (v >> 5 * ch & 31) << 3;
                o[4 * k + ch] = (uint8_t)(c5 | c5 >> 5);
            }
            o[4 * k + 3] = v || !clear ? 255 : 0;
        }
        return o;
    }
    return NULL;
}

/* A source's bytes: a file of the disc (kept for the next entries) or of
 * the mod being made (malloc'd: *own set). */
typedef struct { char name[64]; uint8_t *data; uint32_t n; } Read;

static const uint8_t *source(Disc *d, Read *cache, int *nc, const char *out_dir, const char *src, uint32_t *n, uint8_t **own) {
    *own = NULL;
    if (!strncmp(src, "mod:", 4)) {
        char path[1200];
        snprintf(path, sizeof path, "%s/%s", out_dir, src + 4);
        return *own = load_file(path, n);
    }
    if (strncmp(src, "disc:", 5) || !d) return NULL;
    for (int i = 0; i < *nc; i++)
        if (!strcmp(cache[i].name, src + 5)) { *n = cache[i].n; return cache[i].data; }
    if (*nc == 8) return NULL;
    Read *r = &cache[*nc];
    snprintf(r->name, sizeof r->name, "%s", src + 5);
    if (!(r->data = pal_disc_read(d, r->name, &r->n))) return NULL;
    ++*nc;
    *n = r->n;
    return r->data;
}

int pal_bundle_apply(int resource, const char *env, Disc *d, const char *out_dir, char *why, size_t wn) {
    uint32_t bn = 0;
    uint8_t *b = bundle_load(resource, env, &bn);
    why[0] = 0;
    if (!b) { snprintf(why, wn, "the translation's files aren't in this RESPeCt"); return 0; }
    Read cache[8];
    int nc = 0, ok = 1;
    Cur c = {b, b + bn, 0};
    char path[1200], rel[256], src[300];
    while (ok && c.p < c.end) {
        char kind = (char)*c.p++;
        str(&c, rel, sizeof rel);
        if (c.bad || strstr(rel, "..")) { c.bad = 1; break; }
        snprintf(path, sizeof path, "%s/%s", out_dir, rel);
        if (kind == 'T') {
            uint32_t n = u32(&c);
            const uint8_t *data = bytes(&c, n);
            ok = data && pal_write(path, data, n);
        } else {
            str(&c, src, sizeof src);
            uint32_t n = 0;
            uint8_t *own, *out = NULL;
            const uint8_t *s = c.bad ? NULL : source(d, cache, &nc, out_dir, src, &n, &own);
            if (!s) { snprintf(why, wn, "%s: no %s", rel, src); ok = 0; break; }
            if (kind == 'P') {
                uint32_t size = u32(&c);
                if ((out = calloc(1, size ? size : 1))) memcpy(out, s, n < size ? n : size);
                ok = out && apply_runs(&c, out, size, 1) && pal_write(path, out, size);
            } else if (kind == 'I') {
                uint32_t crc = u32(&c), w = u32(&c), h = u32(&c);
                out = c.bad ? NULL : tim_rgba(s, n, crc, w, h, !strncmp(rel, "PICTURES/", 9));
                if (!out) snprintf(why, wn, "%s: its picture isn't on this disc", rel);
                ok = out && apply_runs(&c, out, w * h, 4) && pal_write_png(path, out, w, h);
            } else c.bad = 1;
            free(out);
            free(own);
        }
        if (!ok && !why[0]) snprintf(why, wn, "couldn't write %s", path);
    }
    if (c.bad) { snprintf(why, wn, "the translation's files are damaged"); ok = 0; }
    for (int i = 0; i < nc; i++) free(cache[i].data);
    free(b);
    return ok;
}
